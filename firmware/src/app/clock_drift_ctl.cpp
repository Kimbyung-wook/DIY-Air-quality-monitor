#include "app/clock_drift_ctl.h"

#include <Arduino.h>
#include <Preferences.h>
#include <esp_timer.h>
#include <sys/time.h>

#include "aq_util.h"  // epochValid
#include "clock_drift.h"
#include "net/net.h"  // epochNow

namespace app {
namespace {
drift::Learner g_learn;
int64_t g_last_us = 0;     // 마지막 보정 때 단조 시계
double g_pending_s = 0;    // 아직 안 넘긴 보정 (1ms 미만)
uint32_t g_last_ms = 0;
bool g_fast = true;  // 빨리 배우기 끝 알림 한 번
constexpr uint32_t kPollMs = 60000;

double monoS() { return esp_timer_get_time() / 1e6; }

void save() {
  const drift::Learned l = g_learn.learned();  // 확정 + 진행 중 구간 (다음 부팅은 새 구간만 더함)
  Preferences p;
  if (!p.begin("aqdrift", false)) return;
  p.putBool("valid", l.valid);
  p.putFloat("ppm", l.ppm);
  p.putFloat("w", l.weight);
  p.putFloat("h", l.learned_h);
  p.end();
  g_learn.saved(monoS());
  Serial.printf("[time] 시계 밀림 저장: %.1f ppm (배운 %.0f시간)\n", l.ppm, l.learned_h);
}

void addSample(drift::Source src, double mono_s, double ref_s, double precision_s) {
  const bool was = g_learn.learned().valid;
  g_learn.add(src, mono_s, ref_s, precision_s);
  const drift::Learned l = g_learn.learned();
  if (l.valid && !was) Serial.printf("[time] 시계 밀림 처음 배움: %.1f ppm\n", l.ppm);  // 표본마다 줄을 쌓지 않음
  if (g_fast && !g_learn.fastWanted(monoS())) {
    g_fast = false;
    Serial.printf("[time] 시계 밀림 빨리 배우기 끝: %.1f ppm\n", l.ppm);
  }
}
}  // namespace

void clockDriftBegin() {
  drift::Learned l;
  Preferences p;
  if (p.begin("aqdrift", true)) {  // 한 번도 안 썼으면 이름공간이 없어 실패 → 배운 값 없음
    l.valid = p.getBool("valid", false);
    l.ppm = p.getFloat("ppm", 0);
    l.weight = p.getFloat("w", 0);
    l.learned_h = p.getFloat("h", 0);
    p.end();
  }
  if (!(l.ppm >= -drift::kMaxPpm && l.ppm <= drift::kMaxPpm)) l = drift::Learned();  // 깨진 값
  g_learn.begin(l);
  g_learn.saved(monoS());
  g_last_us = esp_timer_get_time();
  if (l.valid) Serial.printf("[time] 시계 밀림 %.1f ppm 보정 (배운 %.0f시간)\n", l.ppm, l.learned_h);
}

void clockDriftHubSample(uint32_t epoch) {
  if (!util::epochValid(epoch)) return;
  // 허브 os.time()은 내림한 정수 초 → 가운데 +0.5 (기울기에는 상관없음)
  addSample(drift::Source::Hub, monoS(), epoch + 0.5, drift::kHubPrecisionS);
}

void clockDriftNtpSample(double mono_s, double ref_s, double precision_s) {
  addSample(drift::Source::Ntp, mono_s, ref_s, precision_s);
}

void clockDriftPoll(uint32_t now_ms) {
  if (now_ms - g_last_ms < kPollMs) return;
  g_last_ms = now_ms;
  const int64_t us = esp_timer_get_time();
  const double dt = (us - g_last_us) / 1e6;
  g_last_us = us;
  const drift::Learned l = g_learn.learned();
  if (l.valid && netio::epochNow() != 0) {  // 시각을 모르면 고칠 것도 없음 (꺼져 있던 시간은 대상 아님)
    g_pending_s += drift::correctionS(l.ppm, dt);
    if (g_pending_s >= 0.001 || g_pending_s <= -0.001) {
      // 아직 덜 넘긴 보정에 더해서 (adjtime은 새 값으로 바꿈). IDF는 1/64 속도로 천천히 → 뒤로 가거나 뛰지 않음
      timeval left = {0, 0};
      adjtime(nullptr, &left);
      const int64_t add_us = static_cast<int64_t>(g_pending_s * 1e6);
      const int64_t total = static_cast<int64_t>(left.tv_sec) * 1000000 + left.tv_usec + add_us;
      timeval d;
      d.tv_sec = static_cast<time_t>(total / 1000000);
      d.tv_usec = static_cast<suseconds_t>(total % 1000000);
      if (adjtime(&d, nullptr) == 0) g_pending_s -= add_us / 1e6;
    }
  } else {
    g_pending_s = 0;
  }
  if (g_learn.saveDue(us / 1e6)) save();
}

bool clockDriftWantHubTime() { return g_learn.fastWanted(monoS()); }

void clockDriftSaveNow() {
  if (g_learn.changedSinceSave()) save();
}

void clockDriftInfo(api::InfoExtra* x) {
  const drift::Learned l = g_learn.learned();
  const drift::SegmentView v = g_learn.segment();
  x->clock_segment_known = v.n >= 3;  // 불확도는 표본 3개부터
  x->clock_segment_ppm = static_cast<float>(v.ppm);
  x->clock_segment_err_ppm = static_cast<float>(v.sigma_ppm);
  x->clock_drift_valid = l.valid;
  x->clock_drift_ppm = l.ppm;
  x->clock_learned_h = l.learned_h;
  x->clock_segment_h = static_cast<float>(v.span_s / 3600.0);
  x->clock_samples = static_cast<uint16_t>(v.n > 65535 ? 65535 : v.n);
}

}  // namespace app
