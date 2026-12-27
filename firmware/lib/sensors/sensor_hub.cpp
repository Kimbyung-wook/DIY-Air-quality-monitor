#include "sensor_hub.h"

#include <stdio.h>
#include <string.h>

#include "i2c_check.h"

namespace sensors {

const char* describeI2cAddr(uint8_t addr) {
  switch (addr) {
    case Sht45Driver::kAddr: return "SHT45";
    case Scd41Driver::kAddr: return "SCD41";
    case Sen68Driver::kAddr: return "SEN68";
    default: break;
  }
  // 예상 주소 셋은 위에서 끝남 → 나머지는 짐작 목록 (SHT4x B형, 옛 설계 VEML7700·MAX17048 등)
  const char* g = i2c_check::guessUnexpected(addr);
  return g ? g : "예상 밖 장치";
}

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

  // 응답하던 장치가 실패하면 버스 복구 (SDA 붙잡힘 대비). 너무 자주 하지 않음
  const bool w_sht = sht45_.takeRecoveryRequest(), w_scd = scd41_.takeRecoveryRequest(),
             w_sen = sen68_.takeRecoveryRequest();
  if ((w_sht || w_scd || w_sen) &&
      (!recovered_once_ || timeReached(now, last_recovery_ms_ + cfg_.recovery_min_interval_ms))) {
    ++recoveries_;
    recovered_once_ = true;
    last_recovery_ms_ = now;
    // 미연결 센서(한 번도 응답 안 함)의 부팅 직후 복구 요청은 문제로 안 셈
    const bool real = (w_sht && sht45_.everOk()) || (w_scd && scd41_.everOk()) || (w_sen && sen68_.everOk());
    recoverBus(now, static_cast<uint8_t>((w_sht ? 1 : 0) | (w_scd ? 2 : 0) | (w_sen ? 4 : 0)), real, false);
  }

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

// 문제 → 빠른 점검 (이미 빠르면 조용한 시간만 다시 셈)
void SensorHub::noteProblem(uint32_t now) {
  ++patrol_.problems;
  last_problem_ms_ = now;
  problem_fast_ = true;
  updateInterval(now);
}

// 빠른 이유(문제·팬 세정 구간)가 바뀌면 간격을 바꾸고 기록
void SensorHub::updateInterval(uint32_t now) {
  if (problem_fast_ && timeReached(now, last_problem_ms_ + kI2cPatrolCalmMs)) problem_fast_ = false;
  if (fan_tail_ && timeReached(now, fan_tail_until_)) fan_tail_ = false;
  const bool fan = sen68_.fanCleaning() || fan_tail_;
  const uint8_t why = static_cast<uint8_t>((problem_fast_ ? 1 : 0) | (fan ? 2 : 0));
  const uint32_t want = why ? cfg_.i2c_patrol_fast_ms : cfg_.i2c_patrol_ms;
  if ((why != 0) == patrol_.fast && want == patrol_.interval_ms) return;
  const bool to_fast = why != 0 && !patrol_.fast;
  patrol_.fast = why != 0;
  patrol_.interval_ms = want;
  log_.add(now, I2cEv::Mode, why, static_cast<uint16_t>(want));
  if (to_fast) {
    ++patrol_.fast_entries;
    patrol_due_ = now;  // 바로 (드라이버가 조용해지는 첫 poll)
  } else if (static_cast<int32_t>(patrol_due_ - (now + want)) > 0 || !why) {
    patrol_due_ = now + want;  // 평소로 돌아감, 또는 설정을 짧게 바꿈
  }
}

// 버스 복구(9펄스) + 앞뒤 선 기록. who = 요청 센서 비트, boot = 부팅 때 한 번
void SensorHub::recoverBus(uint32_t now, uint8_t who, bool problem, bool boot) {
  bool s0 = false, c0 = false, s1 = false, c1 = false;
  const bool known = i2c_.readLines(&s0, &c0);
  const bool released = i2c_.recover();
  i2c_.readLines(&s1, &c1);
  uint16_t d = 0;
  if (problem) d |= kRecProblem;
  if (released) d |= kRecReleased;
  if (boot) d |= kRecBoot;
  if (known) {
    if (s0) d |= kRecSdaBefore;
    if (c0) d |= kRecSclBefore;
    if (s1) d |= kRecSdaAfter;
    if (c1) d |= kRecSclAfter;
  } else {
    d |= kRecLinesUnknown;
  }
  log_.add(now, I2cEv::Recover, who, d);
  if (problem) noteProblem(now);
}

// 점검해도 되는 쉬는 버스: 어느 드라이버도 응답을 기다리지 않음. 팬 세정·센서 기능(재부팅·자가 진단·공장 초기화·
// 가열) 중인 센서는 명령 사이(거래는 poll 안에서 끝남)라 됨: 그 센서 주소만 건너뜀 (sensorBusy)
bool SensorHub::busIdle() const {
  return (sen68_.quiet() || sensorBusy(kSen68)) && (scd41_.quiet() || sensorBusy(kScd41)) &&
         (sht45_.quiet() || sensorBusy(kSht45));
}

// 일부러 응답을 안 받는 구간 (팬 세정·센서 기능): 점검에서 그 주소를 건너뛰고 문제로 세지 않음
bool SensorHub::sensorBusy(Id id) const {
  switch (id) {
    case kSen68: return sen68_.fanCleaning() || sen68_.resetting();
    case kScd41: return scd41_.op() != Scd41Driver::Op::None;
    case kSht45: return sht45_.heating();
    default: return false;
  }
}

// 쉬는 버스에서 SDA·SCL LOW 시작·풀림 (전송 중 LOW는 안 봄: Wire 전송은 poll 안에서 끝나고, 응답 대기 중이면 안 읽음)
void SensorHub::watchLines(uint32_t now) {
  if (!busIdle()) return;
  bool line[2] = {true, true};
  if (!i2c_.readLines(&line[0], &line[1])) return;
  for (int i = 0; i < 2; ++i) {
    const bool low = !line[i];
    if (low == line_low_[i]) continue;
    line_low_[i] = low;
    log_.add(now, I2cEv::Line, static_cast<uint8_t>(i), low ? 1 : 0);
    if (low) noteProblem(now);
  }
}

// 드라이버 통신 실패·SCD41 새 값·SEN68 팬 세정 시작·상태 레지스터 변화 → 사건 기록
void SensorHub::watchEvents(uint32_t now) {
  const DriverBase* d[3] = {&sen68_, &scd41_, &sht45_};  // Id 순서 (kSen68, kScd41, kSht45)
  for (int i = 0; i < 3; ++i) {
    const DriverStats& s = d[i]->stats();
    DriverStats& p = seen_stats_[i];
    const uint32_t n[3] = {s.nack - p.nack, s.crc - p.crc, s.timeout - p.timeout};
    const uint32_t restarts = s.restarts - p.restarts;
    p = s;
    if (!d[i]->everOk()) continue;  // 미연결 센서의 초기화 재시도는 문제·기록 아님
    // data 1 = SCD41 빠른 복구 (새 값이 기한까지 안 나와 측정을 다시 시작, 0.4.2), 0 = 초기화부터 다시
    if (restarts) {
      const bool quick = i == kScd41 && scd41_.quickRestarts() != seen_quick_;
      seen_quick_ = scd41_.quickRestarts();
      log_.add(now, I2cEv::Restart, static_cast<uint8_t>(i), quick ? 1 : 0);
    }
    for (int k = 0; k < 3; ++k) {
      if (n[k] == 0) continue;
      noteProblem(now);
      for (uint32_t j = 0; j < n[k] && j < 4; ++j) log_.add(now, I2cEv::Err, static_cast<uint8_t>(i), static_cast<uint16_t>(k));
    }
  }
  const uint32_t co2_ms = r_.raw.updated_ms[kScd41];
  if (co2_ms != seen_co2_ms_) {
    seen_co2_ms_ = co2_ms;
    if (co2_ms) log_.add(now, I2cEv::Co2, 0, static_cast<uint16_t>(r_.raw.scd41[0]));
  }
  if (sen68_.fanCleaning() != seen_fan_) {
    seen_fan_ = sen68_.fanCleaning();
    if (seen_fan_) {
      log_.add(now, I2cEv::Fan, 0, kFanStart);  // 끝은 takeCleanResult (성공·실패)
    } else {
      fan_tail_ = true;  // 측정 재개 뒤 30초까지 빠른 점검
      fan_tail_until_ = now + kI2cPatrolCalmMs;
    }
  }
  updateInterval(now);
  const uint16_t st = packSen68Status(r_.sen68_status);
  if (st != seen_status_) {
    seen_status_ = st;
    log_.add(now, I2cEv::Status, 0, st);
  }
}

void SensorHub::patrolI2c(uint32_t now) {
  if (!timeReached(now, patrol_due_)) return;
  // 드라이버가 명령을 보내고 응답을 기다리는 중이면 다음 poll로 미룸 (SHT45 측정 중 NACK은 정상).
  // SEN68 팬 세정 중은 명령 사이(응답 대기 없음)라 점검하되 0x6B는 건너뜀
  if (!busIdle()) {
    ++patrol_.deferred;
    return;
  }
  const bool sen68_busy = sen68_.fanCleaning();
  const Id ids[kExpectedI2cCount] = {kSht45, kScd41, kSen68};  // kExpectedI2cAddrs 순서
  bool skip[kExpectedI2cCount];
  uint16_t flags = patrol_.fast ? kScanFast : 0;
  if (sen68_busy) flags |= kScanSen68Busy;
  for (int i = 0; i < kExpectedI2cCount; ++i) {
    skip[i] = sensorBusy(ids[i]);
    if (skip[i] && !(sen68_busy && ids[i] == kSen68)) flags |= kScanActionBusy;
  }
  bool sda = false, scl = false;
  patrol_.lines_known = i2c_.readLines(&sda, &scl);
  bool problem = false, held = false;
  if (patrol_.lines_known) {
    patrol_.last_sda_high = sda;
    patrol_.last_scl_high = scl;
    if (!sda) ++patrol_.sda_low;
    if (!scl) ++patrol_.scl_low;
    if (sda) flags |= kScanSdaHigh;
    if (scl) flags |= kScanSclHigh;
    held = !sda || !scl;
  } else {
    flags |= kScanLinesUnknown;
  }
  const DriverBase* owner[kExpectedI2cCount] = {&sht45_, &scd41_, &sen68_};  // kExpectedI2cAddrs 순서
  uint8_t acks = 0;
  if (held) {
    // 선이 붙잡힌 버스에 ping하면 시간 초과(장당 최대 Wire 시간 제한)만 쌓이고 더 꼬일 수 있음 → 선만 기록
    problem = true;
    flags |= kScanSkipped;
    ++patrol_.skipped;
  } else {
    for (int i = 0; i < kExpectedI2cCount; ++i) {
      if (skip[i]) continue;  // 세정·센서 기능 중 (바쁨, 누적에 안 셈)
      const bool ack = i2c_.write(kExpectedI2cAddrs[i], nullptr, 0);  // 주소만 (센서에 명령 없음)
      patrol_.last_ack[i] = ack;
      ++(ack ? patrol_.ack[i] : patrol_.nack[i]);
      if (ack) acks |= static_cast<uint8_t>(1u << i);
      else if (owner[i]->everOk()) problem = true;  // 미연결 센서의 NACK은 정상
      // 실패한 ping 뒤 선이 LOW로 바뀌었으면 남은 ping은 안 함 (시간 초과가 쌓이지 않게: 한 번 점검 상한 ≈ Wire 시간 제한 1번)
      bool s2 = true, c2 = true;
      if (!ack && i + 1 < kExpectedI2cCount && i2c_.readLines(&s2, &c2) && (!s2 || !c2)) {
        problem = true;
        flags |= kScanSkipped;
        ++patrol_.skipped;
        break;
      }
    }
  }
  ++patrol_.runs;
  patrol_.last_ms = now;
  log_.add(now, I2cEv::Scan, acks, flags);
  if (problem) noteProblem(now);
  patrol_due_ = now + patrol_.interval_ms;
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

I2cScanResult SensorHub::scanI2c() {
  I2cScanResult res;
  memset(&res, 0, sizeof res);
  const uint8_t* addrs = kExpectedI2cAddrs;
  const Id ids[kExpectedI2cCount] = {kSht45, kScd41, kSen68};
  for (int i = 0; i < kExpectedI2cCount; ++i) {
    I2cDeviceInfo& d = res.expected[i];
    d.addr = addrs[i];
    d.name = describeI2cAddr(addrs[i]);
    d.state = current(ids[i]);
  }
  for (uint8_t a = 0x08; a <= 0x77; ++a) {
    bool hit = false;
    for (int i = 0; i < kExpectedI2cCount; ++i) {
      // 동작 중인 센서에 ping하면 진행 중인 명령 응답을 망칠 수 있음 → 드라이버 상태로 대신
      const State s = res.expected[i].state;
      if (addrs[i] == a && (s == State::Ok || s == State::Warmup)) hit = true;
    }
    if (!hit) hit = i2c_.write(a, nullptr, 0);
    if (!hit) continue;
    if (res.n_found < I2cScanResult::kMaxFound) res.found[res.n_found] = a;
    ++res.n_found;
    for (int i = 0; i < kExpectedI2cCount; ++i)
      if (addrs[i] == a) res.expected[i].found = true;
  }
  // 식별 결과는 드라이버가 초기화 때 읽은 값 (새 명령을 보내지 않음)
  I2cDeviceInfo& sht = res.expected[0];
  if (r_.sht45_serial)
    snprintf(sht.serial, sizeof sht.serial, "%08lX", static_cast<unsigned long>(r_.sht45_serial & 0xFFFFFFFFul));
  I2cDeviceInfo& scd = res.expected[1];
  if (r_.scd41_serial) {
    snprintf(scd.model, sizeof scd.model, "%s", r_.scd41_variant);
    snprintf(scd.serial, sizeof scd.serial, "%04X%08lX", static_cast<unsigned>((r_.scd41_serial >> 32) & 0xFFFF),
             static_cast<unsigned long>(r_.scd41_serial & 0xFFFFFFFFul));
  }
  I2cDeviceInfo& sen = res.expected[2];
  if (r_.sen68_product[0]) {
    snprintf(sen.model, sizeof sen.model, "%.15s", r_.sen68_product);
    snprintf(sen.serial, sizeof sen.serial, "%.32s", r_.sen68_serial);
  }
  res.recoveries = recoveries_;
  return res;
}

}  // namespace sensors
