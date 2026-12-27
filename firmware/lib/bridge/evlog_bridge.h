// 점검 기록 연결 (하드웨어 무관, native 시험: test/test_evlog·test_api)
//   pumpI2c: SensorHub의 I2C 사건 고리 버퍼에서 새 사건을 읽어 점검 기록에 넣음 (특이사항만)
//   fillEvLogPage: GET /api/log 한 쪽
#pragma once

#include "api.h"
#include "evlog.h"
#include "i2c_log.h"
#include "readings.h"

namespace bridge {

static_assert(static_cast<int>(evlog::Kind::Scan) == static_cast<int>(sensors::I2cEv::Scan), "evlog Kind = I2cEv");
static_assert(static_cast<int>(evlog::Kind::Co2) == static_cast<int>(sensors::I2cEv::Co2), "evlog Kind = I2cEv");
static_assert(static_cast<int>(evlog::Kind::Boot) == static_cast<int>(sensors::I2cEv::Boot), "evlog Kind = I2cEv");
static_assert(static_cast<int>(evlog::Kind::Action) == static_cast<int>(sensors::I2cEv::Action), "evlog Kind = I2cEv");
static_assert(static_cast<int>(evlog::Kind::Remote) == static_cast<int>(sensors::I2cEv::Remote), "evlog Kind = I2cEv");

struct I2cPump {
  uint32_t since = 0;     // 다음에 읽을 I2C 사건 번호
  uint8_t seen_acks = 0;  // 이번 부팅에 한 번이라도 응답한 주소 비트 (scan arg)
};

// 정상 스캔인지: 선이 HIGH이고(또는 모름) ping을 건너뛰지 않았고, 응답하던 주소가 모두 응답.
// 바쁜 주소(팬 세정 0x6B, 센서 기능 중인 주소)는 ping을 안 하므로 빠진 것으로 안 셈
inline bool scanNormal(const sensors::I2cEvent& e, uint8_t seen_acks) {
  const uint16_t f = e.data;
  if (f & sensors::kScanSkipped) return false;
  if (!(f & sensors::kScanLinesUnknown) && (!(f & sensors::kScanSdaHigh) || !(f & sensors::kScanSclHigh))) return false;
  if (f & sensors::kScanActionBusy) return true;  // 어느 주소를 건너뛰었는지 모름 → 선만 봄
  uint8_t want = seen_acks;
  if (f & sensors::kScanSen68Busy) want &= static_cast<uint8_t>(~4u);
  return (e.arg & want) == want;
}

// 새 I2C 사건을 점검 기록에 (끔이면 Logger가 버림). 반환 = 덮어써져 못 읽은 개수 (Lost 줄로도 남김)
inline uint32_t pumpI2c(const sensors::I2cEventLog& log, I2cPump* st, evlog::Logger& lg, uint32_t now_ms) {
  uint32_t lost = 0;
  if (st->since > log.end()) st->since = log.first();  // 고리 버퍼가 비워짐 (clear)
  if (st->since < log.first()) {
    lost = log.first() - st->since;
    st->since = log.first();
    lg.add(now_ms, evlog::Kind::Lost, 0, lost);
  }
  for (; st->since < log.end(); ++st->since) {
    const sensors::I2cEvent& e = log.at(st->since);
    if (e.kind == sensors::I2cEv::Co2) continue;
    if (e.kind == sensors::I2cEv::Scan) {
      const bool normal = scanNormal(e, st->seen_acks);
      st->seen_acks |= e.arg;
      if (normal) continue;
    }
    lg.add(e.ms, static_cast<evlog::Kind>(e.kind), e.arg, e.data);
  }
  return lost;
}

// 지금 센서 상태를 한 줄씩 (사용자 2026-12-26 "부팅 후 초기에 센서 연동 정상도 기록되도록 되어있어?").
// 상태는 바뀔 때만 사건이 생기므로 [시작]·[재시작] 때, 그리고 부팅 뒤 끝내 응답 없는 센서(only_missing)를 채움
inline void addSensorStates(const sensors::State* st, evlog::Logger& lg, uint32_t now_ms, bool only_missing) {
  for (int i = 0; i < sensors::kCount; ++i) {
    if (only_missing && st[i] != sensors::State::Missing) continue;
    lg.add(now_ms, evlog::Kind::State, static_cast<uint8_t>(i), static_cast<uint32_t>(st[i]));
  }
}

// GET /api/log 한 쪽
inline void fillEvLogPage(const evlog::Logger& lg, bool has_from, uint32_t from, api::EvLogPage* p) {
  evlog::Record r[api::EvLogPage::kMax];
  uint32_t first = 0, end = 0;
  const int n = lg.read(has_from ? from : 0, r, api::EvLogPage::kMax, &first, &end);
  p->state = evlog::stateName(lg.state());
  p->session = lg.session();
  p->first = first;
  p->end = end;
  const evlog::Alive a = lg.lastAlive();
  p->alive_epoch = a.epoch;
  p->alive_uptime_s = a.uptime_s;
  p->alive_boot = a.boot;
  p->n = n;
  for (int i = 0; i < n; ++i) {
    api::EvLogRecord& o = p->rec[i];
    o.seq = r[i].seq;
    o.session = r[i].session;
    o.boot = r[i].boot;
    o.uptime_ms = r[i].uptime_ms;
    o.epoch = r[i].epoch;
    o.kind = evlog::kindName(r[i].kind);
    o.arg = r[i].arg;
    o.data = r[i].data;
    o.count = r[i].count;
    o.last_ms = r[i].last_ms;
  }
}

}  // namespace bridge
