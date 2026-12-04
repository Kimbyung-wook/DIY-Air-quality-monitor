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

// 허브에서 FRC 결과·팬 세정 기록·센서 통신 통계를 InfoExtra에 채운다 (나머지 칸은 그대로)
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
