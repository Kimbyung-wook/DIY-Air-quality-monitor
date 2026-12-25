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
  i2c_.recover();
  scd41_.setAltitude(cfg_.altitude_m);
  scd41_.setAsc(cfg_.scd41_asc);
  sen68_.setTempOffset(cfg_.sen68_temp_offset_c);
  sen68_.begin(now);
  scd41_.begin(now, cfg_.scd41_low_power);
  sht45_.begin(now);
  ze07_.begin(now, cfg_.ze07_preheat_ms);
  fan_.begin(cfg_.fan_clean, cfg_.fan_clean_days, now);
  patrol_ = I2cPatrol();
  patrol_due_ = now + kI2cPatrolMs;  // 첫 주기 점검은 켠 뒤 60초 (초기화 명령과 겹치지 않게)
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
  scd41_.poll(now);
  sht45_.poll(now);
  ze07_.poll(now);
  now_ms_ = now;

  // 자동 팬 세정: 주기가 됐고 SEN68이 정상 측정 중이면 시작. 결과로 기록 갱신.
  // 메뉴 '팬 청소 지금'도 같은 기록 (청소했으니 주기를 처음부터)
  fan_.tick(now);
  const bool manual_clean = action_.state == ActionState::Running && action_.action == Action::Sen68FanClean;
  switch (sen68_.takeCleanResult()) {
    case Sen68Driver::CleanResult::Done:
      fan_.onCleaned();
      ++fan_done_;
      if (manual_clean) finishAction(true, 0, now);
      break;
    case Sen68Driver::CleanResult::Failed:
      if (manual_clean) finishAction(false, 0, now);
      else fan_.onFailed();  // 자동만 1시간 뒤 다시
      ++fan_failed_;
      break;
    default: break;
  }
  pollAction(now);
  // 메뉴 동작 중에는 자동 청소를 미룸 (한 번에 하나)
  if (fan_.due() && action_.state != ActionState::Running && !sen68_.fanCleaning()) sen68_.startFanCleaning(now);

  // 응답하던 장치가 실패하면 버스 복구 (SDA 붙잡힘 대비). 너무 자주 하지 않음
  const bool want = sen68_.takeRecoveryRequest() | scd41_.takeRecoveryRequest() | sht45_.takeRecoveryRequest();
  if (want && (!recovered_once_ || timeReached(now, last_recovery_ms_ + cfg_.recovery_min_interval_ms))) {
    i2c_.recover();
    ++recoveries_;
    recovered_once_ = true;
    last_recovery_ms_ = now;
  }

  patrolI2c(now);

  for (int i = 0; i < kCount; ++i) {
    const State s = current(static_cast<Id>(i));
    if (s != r_.state[i]) {
      const State from = r_.state[i];
      r_.state[i] = s;
      if (listener_) listener_(static_cast<Id>(i), from, s, listener_ctx_);
    }
  }
}

void SensorHub::patrolI2c(uint32_t now) {
  if (!timeReached(now, patrol_due_)) return;
  // 드라이버가 명령을 보내고 응답을 기다리는 중이면 다음 poll로 미룸 (SHT45 측정 중 NACK은 정상, SEN68 팬 세정 포함)
  if (!sen68_.quiet() || !scd41_.quiet() || !sht45_.quiet()) {
    ++patrol_.deferred;
    return;
  }
  bool sda = false, scl = false;
  patrol_.lines_known = i2c_.readLines(&sda, &scl);
  if (patrol_.lines_known) {
    patrol_.last_sda_high = sda;
    patrol_.last_scl_high = scl;
    if (!sda) ++patrol_.sda_low;
    if (!scl) ++patrol_.scl_low;
  }
  for (int i = 0; i < kExpectedI2cCount; ++i) {
    const bool ack = i2c_.write(kExpectedI2cAddrs[i], nullptr, 0);  // 주소만 (센서에 명령 없음)
    patrol_.last_ack[i] = ack;
    ++(ack ? patrol_.ack[i] : patrol_.nack[i]);
  }
  ++patrol_.runs;
  patrol_.last_ms = now;
  patrol_due_ = now + kI2cPatrolMs;
}

// ---- 센서 기능 (sensor_actions.h) ----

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
  // SHT45 가열 명령이 바로 NACK이면 startHeat 안에서 끝남 → 아래 pollAction이 Failed로
  pollAction(now);
  return true;
}

void SensorHub::finishAction(bool ok, uint16_t detail, uint32_t now) {
  action_.state = ok ? ActionState::Done : ActionState::Failed;
  action_.finished_ms = now ? now : 1;
  action_.detail = detail;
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
    snprintf(sht.id, sizeof sht.id, "시리얼 %08lX", static_cast<unsigned long>(r_.sht45_serial & 0xFFFFFFFFul));
  I2cDeviceInfo& scd = res.expected[1];
  if (r_.scd41_serial)
    snprintf(scd.id, sizeof scd.id, "%s 시리얼 %04X%08lX", r_.scd41_variant,
             static_cast<unsigned>((r_.scd41_serial >> 32) & 0xFFFF),
             static_cast<unsigned long>(r_.scd41_serial & 0xFFFFFFFFul));
  I2cDeviceInfo& sen = res.expected[2];
  if (r_.sen68_product[0])
    snprintf(sen.id, sizeof sen.id, "%.15s 시리얼 %.20s", r_.sen68_product, r_.sen68_serial);
  res.recoveries = recoveries_;
  return res;
}

}  // namespace sensors
