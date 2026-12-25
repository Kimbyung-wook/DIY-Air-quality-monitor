// 센서 허브 상태 → /api/info 추가 정보, FRC 요청 결과 → API 응답 (DES-NET-03, REQ-NET-09, REQ-SEN-16)
// 하드웨어 무관, native 테스트: test/test_bridge
#pragma once

#include "api.h"
#include "sensor_hub.h"

namespace bridge {

// FRC 결과 → /api/info "frc_status" ("none" "running" "done" "failed")
inline const char* frcStatusKey(sensors::FrcResult::Status s) {
  switch (s) {
    case sensors::FrcResult::Running: return "running";
    case sensors::FrcResult::Done: return "done";
    case sensors::FrcResult::Failed: return "failed";
    default: return "none";
  }
}

// SEN68 팬 상태 → /api/info "fan_state" (0.4.1): 상태 레지스터 bit 21 속도 경고, bit 4 팬 오류(0 RPM)
inline const char* fanStateKey(sensors::FanState f) {
  switch (f) {
    case sensors::FanState::Ok: return "ok";
    case sensors::FanState::SpeedWarn: return "speed_warning";
    case sensors::FanState::Stopped: return "stopped";
    case sensors::FanState::Cleaning: return "cleaning";
    default: return "unknown";
  }
}

// 허브에서 FRC 결과·팬 세정 기록·센서 통신 통계를 InfoExtra에 채운다 (나머지 칸은 그대로)
// SEN68 VOC 기록용 (사용자 2026-12-25): Readings → /api/info "voc_debug" (시각은 millis 기준 경과 초)
inline void fillVocDebug(const sensors::Readings& r, uint32_t now_ms, api::VocDebug* v) {
  v->has_raw = r.sen68_raw_ms != 0;
  v->raw_voc = r.sen68_raw_voc;
  v->raw_nox = r.sen68_raw_nox;
  v->raw_age_s = v->has_raw ? (now_ms - r.sen68_raw_ms) / 1000 : 0;
  v->has_state = r.sen68_voc_state_ms != 0;
  for (int i = 0; i < 8; ++i) v->state[i] = r.sen68_voc_state[i];
  v->state_age_s = v->has_state ? (now_ms - r.sen68_voc_state_ms) / 1000 : 0;
}

// 주기 I2C 점검 → /api/info "i2c_scan" (사용자 2026-12-25)
inline void fillI2cScanLog(const sensors::I2cPatrol& p, uint32_t now_ms, api::I2cScanLog* l) {
  static_assert(api::I2cScanLog::kAddrs == sensors::kExpectedI2cCount, "주소 수");
  l->runs = p.runs;
  l->age_s = p.runs ? (now_ms - p.last_ms) / 1000 : 0;
  for (int i = 0; i < api::I2cScanLog::kAddrs; ++i) {
    l->addr[i] = sensors::kExpectedI2cAddrs[i];
    l->ack[i] = p.ack[i];
    l->nack[i] = p.nack[i];
    l->last_ack[i] = p.last_ack[i];
  }
  l->lines_known = p.lines_known;
  l->sda_low = p.sda_low;
  l->scl_low = p.scl_low;
  l->last_sda_high = p.last_sda_high;
  l->last_scl_high = p.last_scl_high;
  l->deferred = p.deferred;
}

inline void fillInfoFromHub(sensors::SensorHub& hub, api::InfoExtra* x) {
  const sensors::FrcResult& r = hub.frcResult();
  x->frc_status = frcStatusKey(r.status);
  if (r.status == sensors::FrcResult::Done) x->frc_correction_ppm = r.correction_ppm;
  // 팬 세정 기록 (REQ-NET-09, DES-SEN-05)
  const sensors::FanCleanInfo f = hub.fanClean();
  x->fan_clean.last_epoch = f.last_epoch;
  x->fan_clean.since_s = f.since_s;
  x->fan_clean.days = f.days;
  x->fan_clean.running = f.running;
  x->fan_state = fanStateKey(hub.fanState());
  // 센서 통신 통계 (REQ-SEN-16): I2C 셋은 DriverStats, ZE07(UART)은 프레임 수만 (ok = 정상, crc = 체크섬 오류)
  const sensors::DriverStats* st[3] = {&hub.sen68().stats(), &hub.scd41().stats(), &hub.sht45().stats()};
  for (int i = 0; i < 3; ++i) {
    x->link[i].ok = st[i]->ok;
    x->link[i].nack = st[i]->nack;
    x->link[i].crc = st[i]->crc;
    x->link[i].timeout = st[i]->timeout;
    x->link[i].restarts = st[i]->restarts;
  }
  x->link[3].ok = hub.ze07().frames();
  x->link[3].crc = hub.ze07().badFrames();
  x->i2c_recoveries = hub.recoveries();
  x->ze07_frames = hub.ze07().frames();
  x->ze07_bad_frames = hub.ze07().badFrames();
}

// 드라이버 FRC 요청 결과 → API (/api/calibrate/co2 응답 코드는 api가 정함)
inline api::FrcStart toFrcStart(sensors::FrcRequest r) {
  switch (r) {
    case sensors::FrcRequest::Accepted: return api::FrcStart::Accepted;
    case sensors::FrcRequest::TooSoon: return api::FrcStart::TooSoon;
    case sensors::FrcRequest::Busy: return api::FrcStart::Busy;
    case sensors::FrcRequest::BadValue: return api::FrcStart::BadValue;
    default: return api::FrcStart::NotRunning;
  }
}

}  // namespace bridge
