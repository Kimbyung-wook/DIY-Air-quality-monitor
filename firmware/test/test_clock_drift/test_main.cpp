// lib/clock_drift: 시계 밀림 학습 (사용자 2026-12-28 "자동 자체 보정")
// 흉내: 실제 시각 t, 단조 시계는 (1 + ppm) 속도로 감. 허브는 약 1시간마다 정수 초(내림)를 보내고, 기기는 지연(0~600ms) 뒤에 받음
#include <math.h>
#include <stdio.h>
#include <unity.h>

#include "clock_drift.h"

using namespace drift;

void setUp() {}
void tearDown() {}

namespace {
uint32_t g_rng = 12345;
double rnd() {  // 0~1
  g_rng = g_rng * 1103515245u + 12345u;
  return ((g_rng >> 8) & 0xFFFFFF) / 16777216.0;
}

struct Sim {
  Learner L;
  double t = 1.8e9;     // 실제 시각 (UTC 초)
  double mono = 0;      // 단조 시계 (부팅마다 0부터)
  double ppm = -12.8;   // 진동자 오차
  double hub_jump = 0;  // 허브 시계가 갑자기 어긋난 양
  int changes = 0;

  void advance(double dt) {  // 실제 시간 dt 동안
    t += dt;
    mono += dt * (1 + ppm * 1e-6);
  }
  void hubSample(double max_lat = 0.6) {
    const double ref = floor(t + hub_jump);  // 허브 os.time()
    const double lat = rnd() * max_lat;
    advance(lat);
    if (L.add(Source::Hub, mono, ref, kHubPrecisionS)) ++changes;
  }
  // hours 동안 1시간(± 몇 분)마다 표본
  void run(double hours, double max_lat = 0.6) {
    const double end = t + hours * 3600;
    while (t < end) {
      advance(3600 + (rnd() - 0.5) * 120);
      hubSample(max_lat);
    }
  }
  void reboot() {
    advance(30);
    mono = 0.5;
  }
  // 기기 흉내 (clock_drift_ctl): 표본마다 saveDue면 NVS에 씀, 전원 끊김 = 저장 값으로 새 Learner
  Learned nvs;
  int writes = 0;
  void deviceRun(double hours) {
    const double end = t + hours * 3600;
    while (t < end) {
      advance(3600 + (rnd() - 0.5) * 120);
      hubSample();
      if (L.saveDue(mono)) {
        nvs = L.learned();
        L.saved(mono);
        ++writes;
      }
    }
  }
  void powerCut() {
    advance(600);
    mono = 0.5;
    L = Learner();
    L.begin(nvs);
    L.saved(mono);
  }
};
}  // namespace

void test_short_span_not_learned() {
  Sim s;
  s.run(5);
  TEST_ASSERT_FALSE(s.L.close());
  TEST_ASSERT_FALSE(s.L.learned().valid);
}

void test_learns_from_one_second_samples() {
  Sim s;
  s.run(49);  // 48시간 지나면 스스로 배움
  TEST_ASSERT_TRUE(s.L.learned().valid);
  TEST_ASSERT_FLOAT_WITHIN(2.0, -12.8, s.L.learned().ppm);
  s.run(24 * 6);
  TEST_ASSERT_FLOAT_WITHIN(1.5, -12.8, s.L.learned().ppm);  // 진행 중 구간도 들어가 ±1ppm 안팎 흔들림
  TEST_ASSERT_TRUE(s.L.learned().learned_h > 140);
}

void test_big_latency_jitter_still_converges() {
  Sim s;
  s.ppm = 23.0;
  s.run(24 * 8, 1.5);  // 지연 0~1.5초
  TEST_ASSERT_TRUE(s.L.learned().valid);
  TEST_ASSERT_FLOAT_WITHIN(2.0, 23.0, s.L.learned().ppm);
}

void test_reboot_splits_segments() {
  Sim s;
  for (int i = 0; i < 6; ++i) {  // 20시간마다 재부팅: 구간마다 따로 배움 (불확도 5ppm 안이면)
    s.run(20);
    s.reboot();
  }
  s.run(20);
  s.L.close();
  TEST_ASSERT_TRUE(s.L.learned().valid);
  TEST_ASSERT_FLOAT_WITHIN(3.0, -12.8, s.L.learned().ppm);
}

void test_short_boots_never_learn() {
  Sim s;
  for (int i = 0; i < 20; ++i) {
    s.run(4);
    s.reboot();
  }
  TEST_ASSERT_FALSE(s.L.learned().valid);
}

void test_hub_time_jump_is_cut_out() {
  Sim s;
  s.run(30);
  s.hub_jump = 40;  // 허브 시계가 40초 뜀
  s.run(30);
  s.hub_jump = 20;  // 다시 20초 뒤로
  s.run(60);
  s.L.close();
  TEST_ASSERT_TRUE(s.L.learned().valid);
  TEST_ASSERT_FLOAT_WITHIN(2.5, -12.8, s.L.learned().ppm);
}

void test_out_of_range_rejected() {
  Sim s;
  s.ppm = 180;  // 진동자로 있을 수 없는 값 (출처 문제)
  s.run(24 * 4);
  s.L.close();
  TEST_ASSERT_FALSE(s.L.learned().valid);
}

void test_source_change_starts_new_segment() {
  Sim s;
  s.run(10);
  // 다른 출처 (나중 NTP): 앞 허브 구간은 10시간에서 닫힘 → 불확도가 커서 안 배움, 섞이지 않음
  s.advance(3600);
  s.L.add(Source::Ntp, s.mono, s.t, 0.05);
  TEST_ASSERT_TRUE(s.L.segment().src == Source::Ntp);
  TEST_ASSERT_EQUAL(1, s.L.segment().n);
}

// 직결 NTP (사용자 2026-12-29 "동일하게 해줘"): 배우는 동안 1시간, 그 뒤 12시간 간격. 답의 치우침은 ±왕복/2
void test_ntp_hourly_learns_same_way() {
  double worst = 0;
  for (uint32_t seed = 1; seed <= 200; ++seed) {
    g_rng = seed * 7919u;
    Sim s;
    s.ppm = -30 + rnd() * 60;
    double learned_h = 0;
    int n = 0;
    while (s.mono < 30 * 3600) {
      s.L.add(Source::Ntp, s.mono, s.t + (rnd() - 0.5) * 0.1, 0.05);  // 치우침 ±50ms (왕복 100ms)
      ++n;
      if (learned_h == 0 && s.L.learned().valid) learned_h = s.mono / 3600;
      s.advance(s.L.fastWanted(s.mono) ? 3600 : 12 * 3600);
    }
    TEST_ASSERT_TRUE(s.L.learned().valid);
    TEST_ASSERT_TRUE(learned_h <= 8.1);
    TEST_ASSERT_TRUE(n <= 13);  // 하루 남짓에 요청 13번 이하
    const double e = fabs(s.L.learned().ppm - s.ppm);
    if (e > worst) worst = e;
  }
  printf("NTP 1시간 간격 200번: 가장 큰 오차 %.2f ppm\n", worst);
  TEST_ASSERT_TRUE(worst < 4.0);
}

// 배운 뒤 12시간 간격이어도 48시간 구간이 닫히며 계속 배움 (표본 5개)
void test_ntp_12h_keeps_learning() {
  Sim s;
  Learned old;
  old.valid = true;
  old.ppm = 0;
  old.weight = 0.25f;  // 전에 배운 값 (σ 2ppm)
  s.L.begin(old);
  TEST_ASSERT_FALSE(s.L.fastWanted(0));
  for (int i = 0; i < 9; ++i) {
    s.L.add(Source::Ntp, s.mono, s.t, 0.05);
    s.advance(12 * 3600);
  }
  TEST_ASSERT_FLOAT_WITHIN(1.0, -12.8, s.L.committed().ppm);
}

void test_slow_temperature_change_is_followed() {
  Sim s;
  s.ppm = -10;
  s.run(24 * 6);
  TEST_ASSERT_FLOAT_WITHIN(1.5, -10, s.L.learned().ppm);
  // 계절이 바뀌어 천천히 −16ppm으로 (20일)
  for (int d = 0; d < 20; ++d) {
    s.ppm = -10 - 6.0 * (d + 1) / 20;
    s.run(24);
  }
  s.run(24 * 10);
  TEST_ASSERT_FLOAT_WITHIN(1.5, -16, s.L.learned().ppm);
}

void test_saved_value_mixes_slowly() {
  Learner L;
  Learned old;
  old.valid = true;
  old.ppm = -5;
  old.weight = static_cast<float>(kMaxWeight);
  L.begin(old);
  Sim s;
  s.L = L;
  s.run(49);  // 한 구간 (σ 약 1ppm) → 옛 값 쪽으로 많이 남음
  const float p = s.L.learned().ppm;
  TEST_ASSERT_TRUE(p < -5.5f && p > -10.0f);
}

void test_save_rules() {
  Learner L;
  L.saved(0);  // 부팅 때 불러온 값 없음
  TEST_ASSERT_FALSE(L.saveDue(10));
  Learned a;
  a.valid = true;
  a.ppm = -12;
  a.weight = 4;
  L.begin(a);
  TEST_ASSERT_TRUE(L.saveDue(10));  // 처음 배운 값은 바로
  L.saved(10);
  TEST_ASSERT_FALSE(L.saveDue(10 + kSaveGapS));  // 안 바뀜
  Sim s;
  s.L = L;
  s.ppm = -20;
  s.run(24 * 3);
  TEST_ASSERT_TRUE(fabs(s.L.learned().ppm - (-12)) >= kSaveChangePpm);
  TEST_ASSERT_FALSE(s.L.saveDue(10 + kSaveGapS - 1));  // 하루 안은 안 씀
  TEST_ASSERT_TRUE(s.L.saveDue(10 + kSaveGapS));
}

// 배운 값의 오차: 씨앗 30개 × (지연 0~0.6초, 1시간 표본) — 2일·4일·7일 뒤 최대 오차
void test_error_over_seeds() {
  double worst[3] = {0, 0, 0};
  for (uint32_t seed = 1; seed <= 30; ++seed) {
    g_rng = seed * 7919u;
    Sim s;
    s.ppm = -40 + 80 * rnd();
    const double days[3] = {2.05, 4.05, 7.05};
    double done = 0;
    for (int k = 0; k < 3; ++k) {
      s.run((days[k] - done) * 24);
      done = days[k];
      TEST_ASSERT_TRUE(s.L.learned().valid);
      const double e = fabs(s.L.learned().ppm - s.ppm);
      if (e > worst[k]) worst[k] = e;
    }
  }
  char msg[96];
  snprintf(msg, sizeof msg, "최대 오차 ppm: 2일 %.2f, 4일 %.2f, 7일 %.2f", worst[0], worst[1], worst[2]);
  TEST_MESSAGE(msg);
  TEST_ASSERT_TRUE(worst[0] < 3.0);
  TEST_ASSERT_TRUE(worst[2] < 1.5);
}

// 진행 중 구간도 바로 씀: 20시간 켜 두고 전원을 빼도 값이 남음 (PM 검토 2026-12-28)
void test_power_cut_after_20h_keeps_value() {
  Sim s;
  s.deviceRun(20);
  TEST_ASSERT_TRUE(s.L.learned().valid);
  TEST_ASSERT_FALSE(s.L.committed().valid);  // 아직 닫힌 구간은 없음
  TEST_ASSERT_TRUE(s.nvs.valid);             // 그래도 저장됨
  s.powerCut();
  TEST_ASSERT_TRUE(s.L.learned().valid);     // 다음 부팅에 바로 보정
  TEST_ASSERT_FLOAT_WITHIN(5.0, -12.8, s.L.learned().ppm);
  TEST_ASSERT_TRUE(s.writes <= 3);
}

void test_power_cut_after_47h() {
  Sim s;
  s.deviceRun(47);
  s.powerCut();
  TEST_ASSERT_TRUE(s.L.learned().valid);
  TEST_ASSERT_FLOAT_WITHIN(2.5, -12.8, s.L.learned().ppm);
  TEST_ASSERT_TRUE(s.L.learned().learned_h > 30);
}

// 48시간에 구간을 닫아도 쓰는 값이 튀지 않음
void test_no_jump_at_commit() {
  Sim s;
  s.run(47);
  double prev = s.L.learned().ppm;
  double worst = 0;
  for (int i = 0; i < 4; ++i) {
    s.run(1);
    const double now = s.L.learned().ppm;
    if (fabs(now - prev) > worst) worst = fabs(now - prev);
    prev = now;
  }
  TEST_ASSERT_TRUE(s.L.committed().valid);  // 닫힘
  TEST_ASSERT_TRUE(worst < 0.5);
}

// 같은 구간을 두 번 세지 않음: 표본을 더해도 확정 값은 그대로, 쓰는 값은 매번 확정 + 진행 중으로 다시 계산
void test_no_double_count() {
  Sim s;
  s.run(20);
  const Learned a = s.L.learned();
  const Learned c = s.L.committed();
  TEST_ASSERT_FALSE(c.valid);
  for (int i = 0; i < 5; ++i) TEST_ASSERT_EQUAL_FLOAT(a.ppm, s.L.learned().ppm);  // 같은 상태면 같은 값
  // 재부팅 뒤: 저장 값(20시간 포함) + 새 구간만. learned_h가 두 번 더해지지 않음
  s.nvs = a;
  s.powerCut();
  TEST_ASSERT_EQUAL_FLOAT(a.learned_h, s.L.learned().learned_h);
  s.run(20);
  TEST_ASSERT_FLOAT_WITHIN(1.5, a.learned_h + 20, s.L.learned().learned_h);
}

// 쓰기 횟수: 30일 연속, 30일 동안 20시간마다 전원 끊김
void test_write_count_limits() {
  Sim s;
  s.deviceRun(24 * 30);
  char msg[64];
  snprintf(msg, sizeof msg, "30일 연속 쓰기 %d번", s.writes);
  TEST_MESSAGE(msg);
  TEST_ASSERT_TRUE(s.writes <= 6 + 30);  // 불확도 좋아짐 몇 번 + 하루 한 번 이하
  Sim c;
  for (int d = 0; d < 36; ++d) {
    c.deviceRun(20);
    c.powerCut();
  }
  snprintf(msg, sizeof msg, "20시간마다 끊김 36번 쓰기 %d번", c.writes);
  TEST_MESSAGE(msg);
  TEST_ASSERT_TRUE(c.writes <= 36 * 3);
  TEST_ASSERT_FLOAT_WITHIN(2.0, -12.8, c.L.learned().ppm);
}

// 빨리 배우기 (60~90초 표본, 지연 평균 약 70ms): 불확도가 실제 오차보다 작게 나오지 않음, 약 8~10시간에 그만
namespace {
struct Fast {
  Learner L;
  double t = 1.8e9, mono = 0, ppm = 0;
  int samples = 0;
  void adv(double dt) { t += dt; mono += dt * (1 + ppm * 1e-6); }
  void sample() {
    adv(60 + rnd() * 30);
    const double ref = floor(t);
    adv(0.02 - log(1 - rnd()) * 0.05);
    L.add(Source::Hub, mono, ref + 0.5, kHubPrecisionS);
    ++samples;
  }
  void runHours(double h) {
    const double end = t + h * 3600;
    while (t < end) sample();
  }
};
}  // namespace

void test_fast_sigma_is_honest() {
  const double hours[3] = {4, 6, 8};
  for (int k = 0; k < 3; ++k) {
    double se = 0, ss = 0;
    int over3 = 0;
    const int N = 120;
    for (int seed = 1; seed <= N; ++seed) {
      g_rng = seed * 104729u;
      Fast f;
      f.ppm = -40 + 80 * rnd();
      f.t += rnd() * 1000;
      f.runHours(hours[k]);
      const SegmentView v = f.L.segment();
      const double e = v.ppm - f.ppm;
      se += e * e;
      ss += v.sigma_ppm;
      if (fabs(e) > 3 * v.sigma_ppm) ++over3;
    }
    const double rms = sqrt(se / N), sig = ss / N;
    char msg[96];
    snprintf(msg, sizeof msg, "60초 표본 %.0f시간: 실제 RMS %.2f ppm, 알린 σ 평균 %.2f ppm, 3σ 밖 %d/%d", hours[k], rms, sig, over3, N);
    TEST_MESSAGE(msg);
    TEST_ASSERT_TRUE(sig >= rms * 0.9);  // 낙관하지 않음
    TEST_ASSERT_TRUE(over3 <= N / 20);
  }
}

void test_fast_mode_stops_and_skips_next_boot() {
  g_rng = 4242;
  Fast f;
  f.ppm = -12.8;
  TEST_ASSERT_TRUE(f.L.fastWanted(f.mono));
  double stop_h = -1;
  while (f.t - 1.8e9 < 24 * 3600 && stop_h < 0) {
    f.sample();
    if (!f.L.fastWanted(f.mono)) stop_h = (f.t - 1.8e9) / 3600;
  }
  char msg[64];
  snprintf(msg, sizeof msg, "빨리 배우기 끝 %.1f시간, %.1f ppm", stop_h, f.L.learned().ppm);
  TEST_MESSAGE(msg);
  TEST_ASSERT_TRUE(stop_h > 4 && stop_h < 12);
  TEST_ASSERT_FLOAT_WITHIN(4.0, -12.8, f.L.learned().ppm);
  // 저장 → 다음 부팅: 이미 좋은 값이면 요청 안 함
  Learner n;
  n.begin(f.L.learned());
  TEST_ASSERT_FALSE(n.fastWanted(1));
  // 상한: 24시간
  Learner m;
  TEST_ASSERT_TRUE(m.fastWanted(kFastMaxS - 1));
  TEST_ASSERT_FALSE(m.fastWanted(kFastMaxS));
}

// 60초 표본 3000개 (약 62시간): 뜀 판정이 잘못 걸리지 않고, double 누적 정밀도로 값이 맞음
void test_many_samples_no_false_jump() {
  g_rng = 777;
  Fast f;
  f.ppm = 31.7;
  for (int i = 0; i < 3000; ++i) {
    f.sample();
    if (f.L.segment().n == 1 && i > 0) {
      // 48시간에 닫힌 것만 새 구간 (그 밖이면 뜀 판정이 잘못 걸림)
      TEST_ASSERT_TRUE(f.mono > 47.9 * 3600);
    }
  }
  TEST_ASSERT_TRUE(f.L.committed().valid);
  TEST_ASSERT_FLOAT_WITHIN(1.0, 31.7, f.L.learned().ppm);
  TEST_ASSERT_FLOAT_WITHIN(1.0, 48, f.L.committed().learned_h);
}

void test_correction_sign() {
  // 단조 시계가 −12.8ppm (느림) → 하루에 약 +1.106초 더해야 함
  TEST_ASSERT_FLOAT_WITHIN(0.001, 1.106, correctionS(-12.8, 86400));
  TEST_ASSERT_FLOAT_WITHIN(0.001, -0.864, correctionS(10, 86400));
  TEST_ASSERT_EQUAL_FLOAT(0, correctionS(0, 1000));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_short_span_not_learned);
  RUN_TEST(test_learns_from_one_second_samples);
  RUN_TEST(test_big_latency_jitter_still_converges);
  RUN_TEST(test_reboot_splits_segments);
  RUN_TEST(test_short_boots_never_learn);
  RUN_TEST(test_hub_time_jump_is_cut_out);
  RUN_TEST(test_out_of_range_rejected);
  RUN_TEST(test_source_change_starts_new_segment);
  RUN_TEST(test_ntp_hourly_learns_same_way);
  RUN_TEST(test_ntp_12h_keeps_learning);
  RUN_TEST(test_slow_temperature_change_is_followed);
  RUN_TEST(test_saved_value_mixes_slowly);
  RUN_TEST(test_save_rules);
  RUN_TEST(test_error_over_seeds);
  RUN_TEST(test_power_cut_after_20h_keeps_value);
  RUN_TEST(test_power_cut_after_47h);
  RUN_TEST(test_no_jump_at_commit);
  RUN_TEST(test_no_double_count);
  RUN_TEST(test_write_count_limits);
  RUN_TEST(test_fast_sigma_is_honest);
  RUN_TEST(test_fast_mode_stops_and_skips_next_boot);
  RUN_TEST(test_many_samples_no_false_jump);
  RUN_TEST(test_correction_sign);
  return UNITY_END();
}
