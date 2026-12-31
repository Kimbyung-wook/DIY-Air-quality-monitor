#include "app/evlog_ctl.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <stdlib.h>

#include "net/net.h"
#include "storage/evlog_store.h"

namespace app {

// 화면(lib/ui)과 기록(lib/evlog)은 서로 모름 → 같은 값인지 여기서 확인
static_assert(static_cast<int>(ui::LogState::Off) == static_cast<int>(evlog::LogState::Off), "LogState");
static_assert(static_cast<int>(ui::LogState::Running) == static_cast<int>(evlog::LogState::Running), "LogState");
static_assert(static_cast<int>(ui::LogState::Paused) == static_cast<int>(evlog::LogState::Paused), "LogState");
static_assert(static_cast<int>(ui::LogFilter::All) == static_cast<int>(evlog::Filter::All), "LogFilter");
static_assert(static_cast<int>(ui::LogFilter::Sensor) == static_cast<int>(evlog::Filter::Sensor), "LogFilter");
static_assert(static_cast<int>(ui::LogFilter::I2c) == static_cast<int>(evlog::Filter::Line), "LogFilter");
static_assert(static_cast<int>(ui::LogFilter::Device) == static_cast<int>(evlog::Filter::Device), "LogFilter");
#define AQ_KIND_SAME(u, e) \
  static_assert(static_cast<int>(ui::LogKind::u) == static_cast<int>(evlog::Kind::e), "LogKind " #u)
AQ_KIND_SAME(Scan, Scan);
AQ_KIND_SAME(Err, Err);
AQ_KIND_SAME(Recover, Recover);
AQ_KIND_SAME(Co2, Co2);
AQ_KIND_SAME(Fan, Fan);
AQ_KIND_SAME(Status, Status);
AQ_KIND_SAME(Mode, Mode);
AQ_KIND_SAME(Restart, Restart);
AQ_KIND_SAME(State, State);
AQ_KIND_SAME(Line, Line);
AQ_KIND_SAME(Boot, Boot);
AQ_KIND_SAME(Action, Action);
AQ_KIND_SAME(Remote, Remote);
AQ_KIND_SAME(Wifi, Wifi);
AQ_KIND_SAME(Hub, Hub);
AQ_KIND_SAME(Heap, Heap);
AQ_KIND_SAME(Clock, Clock);
AQ_KIND_SAME(Start, LogStart);
AQ_KIND_SAME(Stop, LogStop);
AQ_KIND_SAME(Lost, Lost);
AQ_KIND_SAME(Pause, LogPause);
AQ_KIND_SAME(Resume, LogResume);
AQ_KIND_SAME(I2cSpeed, I2cSpeed);
AQ_KIND_SAME(Ota, Ota);
AQ_KIND_SAME(Direct, Direct);
#undef AQ_KIND_SAME

namespace {
constexpr uint32_t kHeap8 = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;  // Snapshot free_heap과 같은 힙
constexpr uint32_t kSlowQueryUs = 30000;                            // 이보다 오래 걸린 읽기는 시리얼에 남김
}  // namespace

void EvlogCtl::begin(uint32_t boot_count) {
  lg_.begin(storage::evlogIo(), storage::evlogStore(), storage::fsMounted(), boot_count);
  const evlog::View v = lg_.view(millis());
  Serial.printf("[evlog] %s, 회차 %u, %lu건 %lu/%lu B%s\n", evlog::stateName(v.state), static_cast<unsigned>(v.session),
                static_cast<unsigned long>(v.records), static_cast<unsigned long>(v.bytes),
                static_cast<unsigned long>(v.cap_bytes), v.fs_ok ? "" : " (저장 공간 없음)");
}

void EvlogCtl::tick(uint32_t now_ms, const sensors::SensorHub& hub, bool wifi_up, int rssi, bool hub_online,
                    evlog::DirectRun direct) {
  // I2C 사건은 꺼짐이어도 읽은 자리를 따라감 (켤 때 옛 사건이 한꺼번에 들어오지 않게. Logger가 버림)
  bridge::pumpI2c(hub.i2cLog(), &pump_, lg_, now_ms);
  if (want_states_) {
    bridge::addSensorStates(hub.readings().state, lg_, now_ms, false);
    want_states_ = false;
  }
  if (!boot_checked_ && now_ms >= kBootCheckMs) {
    boot_checked_ = true;
    bridge::addSensorStates(hub.readings().state, lg_, now_ms, true);
  }
  // 직결은 매번 봄 (1초 안에 끊겼다 붙는 것도 놓치지 않게)
  uint32_t dd = 0;
  const evlog::DirectEv de = direct_.update(now_ms, direct, &dd);
  if (de != evlog::DirectEv::None) lg_.add(now_ms, evlog::Kind::Direct, static_cast<uint8_t>(de), dd);
  if (now_ms - watch_ms_ >= kWatchMs) {
    watch_ms_ = now_ms;
    const net::Edge w = wifi_.update(wifi_up);
    if (w != net::Edge::None)
      lg_.add(now_ms, evlog::Kind::Wifi, w == net::Edge::Up ? 1 : 0, w == net::Edge::Up ? static_cast<uint32_t>(rssi) : 0);
    const net::Edge h = hub_.update(hub_online);
    if (h != net::Edge::None) lg_.add(now_ms, evlog::Kind::Hub, h == net::Edge::Up ? 1 : 0, 0);
    const uint32_t free8 = heap_caps_get_free_size(kHeap8);
    if (heap_.note(free8)) lg_.add(now_ms, evlog::Kind::Heap, 0, free8);
  }
  lg_.tick(now_ms, netio::epochNow());
}

void EvlogCtl::onClockSet(uint32_t before, uint32_t after, net::ClockSource src, uint32_t now_ms) {
  lg_.tick(now_ms, after);  // 줄의 epoch = 맞춘 뒤 (Logger는 tick으로 받은 시각에서 셈)
  const uint8_t arg = src == net::ClockSource::Hub         ? 0
                      : src == net::ClockSource::Estimated ? 2   // 추정 복원
                      : src == net::ClockSource::Cloud     ? 3   // SmartThings 서버 (exp/st-server-time)
                      : src == net::ClockSource::Ntp       ? 4   // NTP (exp/st-ntp)
                                                           : 1;
  lg_.add(now_ms, evlog::Kind::Clock, arg, before);
}

bool EvlogCtl::erase(uint32_t now_ms) {
  const bool ok = lg_.erase(now_ms);
  cache_ok_ = false;
  return ok;
}

void EvlogCtl::fill(ui::Snapshot* s, uint32_t now_ms) const {
  const evlog::View v = lg_.view(now_ms);
  s->log_state = static_cast<ui::LogState>(v.state);
  s->log_session = v.session;
  s->log_fs_ok = v.fs_ok;
  s->log_records = v.records;
  s->log_bytes = v.bytes;
  s->log_cap_bytes = v.cap_bytes;
  s->log_started_epoch = v.started_epoch;
  s->log_run_s = v.run_s;
  s->log_last_epoch = lg_.lastAlive().epoch;
}

bool EvlogCtl::covers(const ui::LogRowsRequest& req) const {
  if (!cache_ok_ || req.generation != cache_gen_ || req.offset < cache_start_) return false;
  const uint32_t want_end = req.offset + req.count;
  const uint32_t have_end = cache_start_ + static_cast<uint32_t>(cache_n_);
  return want_end <= have_end || have_end >= cache_total_;  // 목록 끝까지 들어 있으면 모자라도 됨
}

bool EvlogCtl::load(const ui::LogRowsRequest& req, uint32_t start) {
  if (cache_ == nullptr) cache_ = static_cast<evlog::Record*>(malloc(sizeof(evlog::Record) * kCacheRows));
  if (cache_ == nullptr) return false;
  const bool fresh = !cache_ok_ || req.generation != cache_gen_;
  evlog::Query q;
  q.filter = static_cast<evlog::Filter>(req.filter);
  q.newest_first = req.newest_first;
  q.offset = start;
  q.end_seq = fresh ? 0 : cache_end_seq_;  // 같은 보기 동안은 들어올 때의 끝으로 고정
  const uint32_t t0 = micros();
  const evlog::QueryResult r = lg_.query(q, cache_, kCacheRows);
  const uint32_t us = micros() - t0;
  if (us >= kSlowQueryUs)
    Serial.printf("[evlog] 기록 보기 읽기 %lu ms (%lu B, 시작 %lu)\n", static_cast<unsigned long>(us / 1000),
                  static_cast<unsigned long>(r.bytes_read), static_cast<unsigned long>(start));
  cache_ok_ = true;
  cache_gen_ = req.generation;
  cache_start_ = start;
  cache_n_ = r.n;
  cache_end_seq_ = r.end_seq;
  cache_total_ = r.total;
  return true;
}

bool EvlogCtl::fillRows(const ui::LogRowsRequest& req, ui::LogRows* rows, bool pressed) {
  bool read = false;
  const uint32_t margin = static_cast<uint32_t>(kCacheRows - (req.count < kCacheRows ? req.count : kCacheRows)) / 2;
  if (!covers(req)) {
    read = load(req, req.offset > margin ? req.offset - margin : 0);
  } else if (!pressed) {
    // 손을 뗀 동안 가장자리 가까이면 미리 (다음 끌기 때 플래시를 안 읽게)
    const uint32_t have_end = cache_start_ + static_cast<uint32_t>(cache_n_);
    const bool near_top = cache_start_ > 0 && req.offset < cache_start_ + kPrefetchEdge;
    const bool near_end = have_end < cache_total_ && req.offset + req.count + kPrefetchEdge > have_end;
    if (near_top || near_end) read = load(req, req.offset > margin ? req.offset - margin : 0);
  }
  rows->generation = req.generation;
  rows->offset = req.offset;
  rows->n = 0;
  if (!cache_ok_ || cache_gen_ != req.generation) {  // 메모리가 없어 못 읽음: 빈 쪽
    rows->end_seq = 0;
    rows->total = 0;
    return read;
  }
  rows->end_seq = cache_end_seq_;
  rows->total = cache_total_;
  const int max = req.count < ui::kLogRowsMax ? req.count : ui::kLogRowsMax;
  for (int i = 0; i < max; ++i) {
    const uint32_t k = req.offset + static_cast<uint32_t>(i);
    if (k < cache_start_ || k >= cache_start_ + static_cast<uint32_t>(cache_n_)) break;
    const evlog::Record& r = cache_[k - cache_start_];
    ui::LogRow& o = rows->rows[rows->n++];
    o.seq = r.seq;
    o.epoch = r.epoch;
    o.uptime_ms = r.uptime_ms;
    o.data = r.data;
    o.boot = r.boot;
    o.session = r.session;
    o.count = r.count;
    o.kind = static_cast<ui::LogKind>(r.kind);
    o.arg = r.arg;
  }
  return read;
}

void EvlogCtl::leaveView() {
  free(cache_);
  cache_ = nullptr;
  cache_ok_ = false;
}

}  // namespace app
