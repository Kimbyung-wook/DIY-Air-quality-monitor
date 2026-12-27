#include "sht45_driver.h"

#include <math.h>

#include "i2c_check.h"

namespace sensors {

namespace {
const uint8_t kCmdReset = 0x94;
const uint8_t kCmdSerial = 0x89;
const uint8_t kCmdMeasureHigh = 0xFD;
const uint8_t kCmdHeat200mW1s = 0x39;  // 메뉴 '가열'만
const uint32_t kResetMs = 2;
const uint32_t kSerialMs = 2;
const uint32_t kMeasureMs = 15;  // 고정밀 측정 데이터시트 최대 8.3ms (v7.3) + 호환 부품 여유: 0.2.0 실물에서 10ms면 첫 읽기 NACK 1회 (Wire 263)

Xfer read2(I2cBus& bus, uint16_t* w) {
  uint8_t b[6];
  if (!bus.read(Sht45Driver::kAddr, b, 6)) return Xfer::Nack;
  return i2c_check::sensirionWords(b, 2, w) ? Xfer::Ok : Xfer::Crc;
}
}  // namespace

float Sht45Driver::rhPct(uint16_t raw) {
  const float rh = -6.0f + 125.0f * static_cast<float>(raw) / 65535.0f;
  return rh < 0.0f ? 0.0f : (rh > 100.0f ? 100.0f : rh);
}

void Sht45Driver::begin(uint32_t now) {
  restart();
  waitMs(now, 2);  // power-up tPU 최대 1ms (v7.3 Table 5)
}

bool Sht45Driver::sendByte(uint8_t cmd) { return bus_.write(kAddr, &cmd, 1); }

void Sht45Driver::clearValues() { out_.temp_c = out_.rh = NAN; }

void Sht45Driver::restart() {
  step_ = kReset;
  // 가열 도중 초기화부터 다시: 가열은 실패로 (보류 시간은 그대로: 센서가 이미 데워졌을 수 있음)
  if (heat_ == HeatPhase::Running) heat_result_ = HeatResult::Failed;
  if (heat_ == HeatPhase::Pending) heat_result_ = HeatResult::Failed;
  heat_ = HeatPhase::None;
}

bool Sht45Driver::startPause(uint32_t now) {
  (void)now;
  if (paused_ || heat_ != HeatPhase::None || !(step_ == kIdle || step_ == kMeasureRead)) return false;
  paused_ = true;
  out_.sht45_held = true;  // 대표 온습도는 다른 센서로 (가열 보류와 같은 길)
  out_.temp_c = out_.rh = NAN;
  return true;
}

void Sht45Driver::resume(uint32_t now) {
  if (!paused_) return;
  paused_ = false;
  out_.sht45_held = holding_;
  if (step_ == kIdle) due_ = now;  // 바로 측정 (값은 그 측정에서)
}

bool Sht45Driver::canHeat(uint32_t now) const {
  if (heat_ != HeatPhase::None || paused_) return false;
  if (!(step_ == kIdle || step_ == kMeasureRead)) return false;  // 측정 순서 안 (초기화·실패 대기 중이 아님)
  return !heated_ || timeReached(now, heat_ms_ + kHeatMinGapMs);
}

bool Sht45Driver::startHeat(uint32_t now) {
  if (!canHeat(now)) return false;
  heat_ = HeatPhase::Pending;
  if (step_ == kIdle) sendHeat(now);  // 측정 중(15ms)이면 끝난 뒤 바로
  return true;
}

void Sht45Driver::sendHeat(uint32_t now) {
  if (!sendByte(kCmdHeat200mW1s)) {  // 명령을 안 받음 → 가열 안 됨: 보류 없이 실패, 측정은 그대로
    count(Xfer::Nack);
    heat_ = HeatPhase::None;
    heat_result_ = HeatResult::Failed;
    step_ = kIdle;
    return waitMs(now, period_ms_);
  }
  heat_ = HeatPhase::Running;
  heated_ = true;
  heat_ms_ = now;
  holding_ = true;
  out_.sht45_held = true;
  out_.temp_c = out_.rh = NAN;  // 지금부터 5분 값 안 냄
  heat_tries_ = 0;
  step_ = kHeatRead;
  waitMs(now, kHeatMs);
}

void Sht45Driver::setPeriodMs(uint32_t now, uint32_t ms) {
  if (ms == 0) return;
  period_ms_ = ms;
  if (step_ == kIdle) shortenWait(now, ms);  // 측정 중·초기화 중의 짧은 대기는 그대로
}

uint32_t Sht45Driver::holdLeftMs(uint32_t now) const {
  if (!holding_) return 0;
  const uint32_t until = heat_ms_ + kSht45HoldMs;
  return timeReached(now, until) ? 0 : until - now;
}

void Sht45Driver::measureFail(uint32_t now, Xfer x) {
  count(x);
  if (failRun(now)) step_ = kIdle;
}

void Sht45Driver::poll(uint32_t now) {
  if (heat_ == HeatPhase::Pending && step_ == kIdle) return sendHeat(now);
  if (!due(now)) return;
  switch (step_) {
    case kReset:
      if (!sendByte(kCmdReset)) return count(Xfer::Nack), failInit(now);
      step_ = kSerial;
      return waitMs(now, kResetMs);
    case kSerial:
      if (!sendByte(kCmdSerial)) return count(Xfer::Nack), failInit(now);
      step_ = kSerialRead;
      return waitMs(now, kSerialMs);
    case kSerialRead: {
      uint16_t w[2];
      const Xfer x = read2(bus_, w);
      if (x != Xfer::Ok) return count(x), failInit(now);
      out_.sht45_serial = (static_cast<uint64_t>(w[0]) << 16) | w[1];
      ever_ok_ = true;
      enter(State::Warmup);  // 첫 측정 전까지 (2초 이내)
      step_ = kIdle;
      return;
    }
    case kIdle:
      if (paused_) return waitMs(now, 100);  // 원격 제어 멈춤: 측정 명령 안 보냄
      if (!sendByte(kCmdMeasureHigh)) return measureFail(now, Xfer::Nack);
      meas_ms_ = now;
      step_ = kMeasureRead;
      return waitMs(now, kMeasureMs);
    case kMeasureRead: {
      uint16_t w[2];
      const Xfer x = read2(bus_, w);
      if (x != Xfer::Ok) return measureFail(now, x);
      if (holding_ && timeReached(now, heat_ms_ + kSht45HoldMs)) holding_ = false;
      out_.sht45_held = holding_ || paused_;  // 멈추기 직전에 보낸 측정은 raw만
      out_.temp_c = out_.sht45_held ? NAN : tempC(w[0]);  // 가열 뒤 5분: 읽기는 계속 (raw·통계), 값은 안 냄
      out_.rh = out_.sht45_held ? NAN : rhPct(w[1]);
      out_.raw.sht45[0] = w[0];
      out_.raw.sht45[1] = w[1];
      out_.raw.updated_ms[kSht45] = now ? now : 1;
      noteOk();
      enter(State::Ok);
      step_ = kIdle;
      // 다음 측정은 이번 측정 명령 + 간격 (측정 시간만큼 밀리지 않게: 1초 간격이면 1% 넘게 차이)
      return waitMs(now, now - meas_ms_ < period_ms_ ? period_ms_ - (now - meas_ms_) : 0);
    }
    case kHeatRead: {
      // 가열 끝의 고정밀 측정 (뜨거운 값이라 버림). 아직 바쁘면 NACK → 잠깐 뒤 다시.
      // 못 읽어도 센서 상태·재시도·버스 복구에는 넣지 않음 (평소 측정이 판단). 결과만 실패
      uint16_t w[2];
      const Xfer x = read2(bus_, w);
      if (x != Xfer::Ok) {
        count(x);
        if (++heat_tries_ < kHeatReadTries) return waitMs(now, kFailRetryMs);
      } else {
        out_.raw.sht45[0] = w[0];
        out_.raw.sht45[1] = w[1];
      }
      heat_ = HeatPhase::None;
      heat_result_ = x == Xfer::Ok ? HeatResult::Done : HeatResult::Failed;
      step_ = kIdle;
      return waitMs(now, period_ms_);
    }
  }
}

}  // namespace sensors
