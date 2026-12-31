#include "sensor_hub.h"

// I2C 점검·복구·주소 스캔은 sensor_hub_i2c.cpp

namespace sensors {

SensorHub::SensorHub(I2cBus& i2c, ByteStream* ze07, const HubConfig& cfg)
    : i2c_(i2c), cfg_(cfg), sen68_(i2c, r_), scd41_(i2c, r_), sht45_(i2c, r_), ze07_(ze07, r_) {}

void SensorHub::begin(uint32_t now) {
  r_ = Readings();
  // 부팅 때 버스 복구 한 번 (2026-12-23 사용자 "고쳐 주세요": 전원 켤 때 SDA가 종종 GND에 붙음).
  // ESP32만 다시 시작돼 센서가 전송 도중 SDA를 잡고 있으면 SCL 9펄스 + STOP으로 풂.
  // 화면의 "버스 복구 N회"(recoveries_)에는 세지 않음 (매 부팅 경고색 방지)
  log_.clear();
  log_.add(now, I2cEv::Boot, cfg_.boot_reason, static_cast<uint16_t>(cfg_.boot_count & 0xFFFF));
  recoverBus(now, 0, false, true);
  scd41_.setAltitude(cfg_.altitude_m);
  scd41_.setAsc(cfg_.scd41_asc);
  sen68_.setTempOffset(cfg_.sen68_temp_offset_c);
  sen68_.begin(now);
  scd41_.begin(now, cfg_.scd41_low_power);
  sht45_.setPeriodMs(now, cfg_.sht45_period_ms);
  sht45_.begin(now);
  scd41_.setQuickRecover(cfg_.scd41_recover);
  ze07_.begin(now, cfg_.ze07_preheat_ms);
  fan_.begin(cfg_.fan_clean, cfg_.fan_clean_days, now);
  patrol_ = I2cPatrol();
  patrol_.interval_ms = cfg_.i2c_patrol_ms;
  patrol_due_ = now + cfg_.i2c_patrol_ms;  // 첫 주기 점검은 켠 뒤 한 간격 (초기화 명령과 겹치지 않게, 최소 10초)
  last_problem_ms_ = now;
  problem_fast_ = fan_tail_ = false;
  line_low_[0] = line_low_[1] = false;
  for (DriverStats& s : seen_stats_) s = DriverStats();
  seen_co2_ms_ = 0;
  seen_fan_ = false;
  seen_status_ = 0;
  fan_done_ = fan_failed_ = 0;
  action_ = ActionStatus();
  now_ms_ = now;
  for (int i = 0; i < kCount; ++i) r_.state[i] = State::Missing;
}

State SensorHub::current(Id id) const {
  switch (id) {
    case kSen68: return sen68_.state();
    case kScd41: return scd41_.state();
    case kSht45: return sht45_.state();
    default: return ze07_.state();
  }
}

void SensorHub::poll(uint32_t now) {
  sen68_.poll(now);
  // 센서 기능(SHT45 가열·SEN68 재부팅 등) 중에는 SCD41 빠른 복구를 미룸 (의도된 멈춤, 0.4.2)
  if (action_.state == ActionState::Running) scd41_.holdQuick(now);
  scd41_.poll(now);
  sht45_.poll(now);
  ze07_.poll(now);
  now_ms_ = now;

  // 자동 팬 세정: 주기가 됐고 SEN68이 정상 측정 중이면 시작. 결과로 기록 갱신.
  // 메뉴 '팬 청소 지금'도 같은 기록 (청소했으니 주기를 처음부터)
  fan_.tick(now);
  const bool manual_clean = action_.state == ActionState::Running && action_.action == Action::Sen68FanClean;
  switch (sen68_.takeCleanResult()) {
    // fan 사건 (시작은 watchEvents)·빠른 점검 구간은 자동·메뉴 청소 똑같이
    case Sen68Driver::CleanResult::Done:
      fan_.onCleaned();
      ++fan_done_;
      log_.add(now, I2cEv::Fan, 0, kFanDone);
      if (manual_clean) finishAction(true, 0, now);
      break;
    case Sen68Driver::CleanResult::Failed:
      if (manual_clean) finishAction(false, 0, now);
      else fan_.onFailed();  // 자동만 1시간 뒤 다시
      ++fan_failed_;
      log_.add(now, I2cEv::Fan, 0, kFanFailed);
      break;
    default: break;
  }
  pollAction(now);
  // 메뉴 동작 중에는 자동 청소를 미룸 (한 번에 하나)
  if (fan_.due() && action_.state != ActionState::Running && !sen68_.fanCleaning()) sen68_.startFanCleaning(now);

  serviceRecovery(now);

  watchEvents(now);
  watchLines(now);
  patrolI2c(now);

  for (int i = 0; i < kCount; ++i) {
    const State s = current(static_cast<Id>(i));
    if (s != r_.state[i]) {
      const State from = r_.state[i];
      r_.state[i] = s;
      log_.add(now, I2cEv::State, static_cast<uint8_t>(i), static_cast<uint16_t>(s));
      if (listener_) listener_(static_cast<Id>(i), from, s, listener_ctx_);
    }
  }
  // Error 원인 (화면 오류 종류). ZE07은 Error = 프레임 끊김
  r_.fault[kSen68] = sen68_.errorCause();
  r_.fault[kScd41] = scd41_.errorCause();
  r_.fault[kSht45] = sht45_.errorCause();
  if (ze07_.bytes() != ze07_bytes_seen_) {
    ze07_bytes_seen_ = ze07_.bytes();
    ze07_bytes_ms_ = now ? now : 1;
  }
  const bool ze07_bytes_recent = ze07_bytes_ms_ != 0 && now - ze07_bytes_ms_ < 3000;
  r_.fault[kZe07] = ze07_.state() != State::Error ? FailKind::None
                    : ze07_bytes_recent          ? FailKind::BadData
                                                 : FailKind::NoSignal;
}

// ---- 센서 기능 (sensor_actions.h) ----

bool SensorHub::pauseSensor(Id id, uint32_t now) {
  if (action_.state == ActionState::Running || sen68_.fanCleaning()) return false;
  if (scd41_.frcResult().status == FrcResult::Running) return false;
  switch (id) {
    case kSen68: return sen68_.startPause(now);
    case kScd41: return scd41_.startPause(now);
    case kSht45: return sht45_.startPause(now);
    default: return false;
  }
}

void SensorHub::resumeSensor(Id id, uint32_t now) {
  switch (id) {
    case kSen68: sen68_.resume(now); break;
    case kScd41: scd41_.resume(now); break;
    case kSht45: sht45_.resume(now); break;
    default: break;
  }
}

bool SensorHub::sensorPaused(Id id) const {
  switch (id) {
    case kSen68: return sen68_.paused();
    case kScd41: return scd41_.paused();
    case kSht45: return sht45_.paused();
    default: return false;
  }
}

bool SensorHub::actionAvailable(Action a) const {
  if (action_.state == ActionState::Running) return false;
  if (sen68_.fanCleaning()) return false;  // 자동 팬 청소 중
  const FrcResult::Status frc = scd41_.frcResult().status;
  if (frc == FrcResult::Running) return false;  // FRC 진행 중 (요청 대기 포함: Running으로 표시됨)
  switch (a) {
    case Action::Sen68FanClean:
    case Action::Sen68Reset: return sen68_.canStartOp();
    case Action::Sht45Heat: return sht45_.canHeat(now_ms_);
    case Action::Scd41SelfTest:
    case Action::Scd41FactoryReset: return scd41_.canStartOp();
    default: return false;
  }
}

bool SensorHub::startAction(Action a, uint32_t now) {
  now_ms_ = now;
  if (!actionAvailable(a)) return false;
  bool ok = false;
  switch (a) {
    case Action::Sen68FanClean: ok = sen68_.startFanCleaning(now, /*manual=*/true); break;
    case Action::Sen68Reset: ok = sen68_.startReset(now); break;
    case Action::Sht45Heat: ok = sht45_.startHeat(now); break;
    case Action::Scd41SelfTest: ok = scd41_.startOp(Scd41Driver::Op::SelfTest, now); break;
    case Action::Scd41FactoryReset: ok = scd41_.startOp(Scd41Driver::Op::FactoryReset, now); break;
    default: break;
  }
  if (!ok) return false;
  action_ = ActionStatus();
  action_.action = a;
  action_.state = ActionState::Running;
  action_.started_ms = now;
  log_.add(now, I2cEv::Action, static_cast<uint8_t>(a), kActStart);
  // SHT45 가열 명령이 바로 NACK이면 startHeat 안에서 끝남 → 아래 pollAction이 Failed로
  pollAction(now);
  return true;
}

void SensorHub::finishAction(bool ok, uint16_t detail, uint32_t now) {
  action_.state = ok ? ActionState::Done : ActionState::Failed;
  action_.finished_ms = now ? now : 1;
  action_.detail = detail;
  log_.add(now, I2cEv::Action, static_cast<uint8_t>(action_.action), ok ? kActDone : kActFailed);
}

void SensorHub::pollAction(uint32_t now) {
  if (action_.state != ActionState::Running) return;
  switch (action_.action) {
    case Action::Sen68Reset:
      switch (sen68_.takeResetResult()) {
        case Sen68Driver::CleanResult::Done: finishAction(true, 0, now); break;
        case Sen68Driver::CleanResult::Failed: finishAction(false, 0, now); break;
        default: break;
      }
      break;
    case Action::Sht45Heat:
      switch (sht45_.takeHeatResult()) {
        case Sht45Driver::HeatResult::Done: finishAction(true, 0, now); break;
        case Sht45Driver::HeatResult::Failed: finishAction(false, 0, now); break;
        default: break;
      }
      break;
    case Action::Scd41SelfTest:
    case Action::Scd41FactoryReset: {
      uint16_t detail = 0;
      switch (scd41_.takeOpResult(&detail)) {
        case Scd41Driver::OpResult::Done: finishAction(true, detail, now); break;
        case Scd41Driver::OpResult::Failed: finishAction(false, detail, now); break;
        default: break;
      }
      break;
    }
    default: break;  // Sen68FanClean은 poll에서 (자동 청소와 같은 결과)
  }
}

FanState SensorHub::fanState() const {
  if (sen68_.fanCleaning()) return FanState::Cleaning;
  const State s = sen68_.state();
  if (s == State::Missing || !sen68_.statusKnown()) return FanState::Unknown;
  const uint32_t st = r_.sen68_status;
  if (st & (1ul << 4)) return FanState::Stopped;  // 팬 오류 (0 RPM)
  if (st & Sen68Driver::kStatusFanSpeedWarning) return FanState::SpeedWarn;
  return FanState::Ok;
}

void SensorHub::setScd41Fast(bool fast) {
  cfg_.scd41_low_power = !fast;
  scd41_.setLowPower(!fast);
}

void SensorHub::setSht45PeriodMs(uint32_t ms, uint32_t now) {
  if (ms == 0) return;
  cfg_.sht45_period_ms = ms;
  sht45_.setPeriodMs(now, ms);
}

void SensorHub::setI2cPatrol(uint32_t normal_ms, uint32_t fast_ms, uint32_t now) {
  if (normal_ms) cfg_.i2c_patrol_ms = normal_ms;
  if (fast_ms) cfg_.i2c_patrol_fast_ms = fast_ms;
  updateInterval(now);  // 간격이 바뀌면 기록 (Mode 사건) + 다음 점검을 새 간격 안으로
}

void SensorHub::setScd41Asc(bool on) {
  cfg_.scd41_asc = on;
  scd41_.setAsc(on);
}

FunctionsView SensorHub::functionsView(uint32_t now) const {
  FunctionsView v;
  for (int i = 1; i < kActionCount; ++i) v.available[i] = actionAvailable(static_cast<Action>(i));
  v.sen68_present = sen68_.state() != State::Missing;
  v.sht45_present = sht45_.state() != State::Missing;
  v.scd41_present = scd41_.state() != State::Missing;
  v.status = action_;
  v.fan = fanState();
  v.fan_last_epoch = fan_.record().last_epoch;
  v.sht45_hold_left_s = (sht45_.holdLeftMs(now) + 999) / 1000;
  return v;
}

void SensorHub::setAltitude(uint16_t m) {
  cfg_.altitude_m = m;
  scd41_.setAltitude(m);
}

void SensorHub::setSen68TempOffset(float c) {
  cfg_.sen68_temp_offset_c = c;
  sen68_.setTempOffset(c);
}

FanCleanInfo SensorHub::fanClean() const {
  FanCleanInfo f;
  const FanCleanRecord rec = fan_.record();
  f.last_epoch = rec.last_epoch;
  f.since_s = rec.since_s;
  f.ever = rec.ever;
  f.days = fan_.days();
  f.running = sen68_.fanCleaning();
  f.done = fan_done_;
  f.failed = fan_failed_;
  return f;
}

bool SensorHub::takeFanCleanSave(FanCleanRecord* out) {
  if (!fan_.takeDirty()) return false;
  if (out) *out = fan_.record();
  return true;
}

FrcRequest SensorHub::forceRecalibration(uint16_t ref_ppm, uint32_t now) {
  if (action_.state == ActionState::Running) return FrcRequest::Busy;  // 센서 기능과 겹치지 않음
  return scd41_.forceRecalibration(ref_ppm, now);
}

}  // namespace sensors
