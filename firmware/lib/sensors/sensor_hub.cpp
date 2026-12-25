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
  sen68_.setTempOffset(cfg_.sen68_temp_offset_c);
  sen68_.begin(now);
  scd41_.begin(now, cfg_.scd41_low_power);
  sht45_.begin(now);
  ze07_.begin(now, cfg_.ze07_preheat_ms);
  fan_.begin(cfg_.fan_clean, cfg_.fan_clean_days, now);
  patrol_ = I2cPatrol();
  patrol_due_ = now + kI2cPatrolMs;  // 첫 주기 점검은 켠 뒤 60초 (초기화 명령과 겹치지 않게)
  fan_done_ = fan_failed_ = 0;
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

  // 자동 팬 세정: 주기가 됐고 SEN68이 정상 측정 중이면 시작. 결과로 기록 갱신
  fan_.tick(now);
  switch (sen68_.takeCleanResult()) {
    case Sen68Driver::CleanResult::Done: fan_.onCleaned(); ++fan_done_; break;
    case Sen68Driver::CleanResult::Failed: fan_.onFailed(); ++fan_failed_; break;
    default: break;
  }
  if (fan_.due() && !sen68_.fanCleaning()) sen68_.startFanCleaning(now);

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
