#include "sen68_driver.h"

#include <math.h>
#include <string.h>

#include "sensirion_data.h"

namespace sensors {

namespace {
const uint16_t kCmdProductName = 0xD014;
const uint16_t kCmdSerial = 0xD033;
const uint16_t kCmdTempOffset = 0x60B2;
const uint16_t kCmdStart = 0x0021;
const uint16_t kCmdDataReady = 0x0202;
const uint16_t kCmdReadValues = 0x0467;
const uint16_t kCmdStop = 0x0104;        // 자동 팬 세정 때만
const uint16_t kCmdFanCleaning = 0x5607;  // idle에서만
const uint16_t kCmdReadClearStatus = 0xD210;  // 읽고 지움: 오류가 계속되면 다음 읽기에도 다시 보임
const uint32_t kCmdWaitMs = 20;
const uint32_t kStartWaitMs = 50;
const uint32_t kFirstDataMs = 1100;
}  // namespace

void Sen68Driver::begin(uint32_t now) {
  restart();
  waitMs(now, 100);  // 전원 후 I2C 통신 가능까지 typ 100ms (데이터시트 v1.0 Table 1). 그 전엔 NACK → 재시도
}

void Sen68Driver::restart() {
  step_ = kName;
  if (cleaning_) {  // 세정 도중 초기화부터 다시 (실패·reinit) → 초기화 순서가 측정을 다시 시작함
    cleaning_ = false;
    clean_result_ = CleanResult::Failed;
  }
}

bool Sen68Driver::startFanCleaning(uint32_t now) {
  if (cleaning_ || state_ != State::Ok || step_ != kIdle) return false;
  cleaning_ = true;
  fails_ = 0;
  enter(State::Warmup);
  step_ = kCleanStop;
  due_ = now;
  return true;
}

void Sen68Driver::cleanFail(uint32_t now, Xfer x) {
  count(x);
  failRun(now);  // 3번까지 같은 단계 재시도, 넘으면 restart()가 실패로 기록
}

void Sen68Driver::setTempOffset(float c) {
  offset_c_ = c;
  offset_pending_ = true;
}

bool Sen68Driver::sendOffset() {
  float scaled = offset_c_ * 200.0f;
  if (scaled > 32767.0f) scaled = 32767.0f;
  if (scaled < -32768.0f) scaled = -32768.0f;
  const int16_t off = static_cast<int16_t>(scaled < 0 ? scaled - 0.5f : scaled + 0.5f);
  // offset, slope 0, time constant 0 (바로 적용), slot 0
  const uint16_t args[4] = {static_cast<uint16_t>(off), 0, 0, 0};
  offset_pending_ = false;
  return sendCommand(bus_, kAddr, kCmdTempOffset, args, 4);
}

void Sen68Driver::clearValues() {
  out_.pm1 = out_.pm25 = out_.pm4 = out_.pm10 = NAN;
  out_.voc_index = out_.nox_index = out_.hcho_ppb = NAN;
  out_.sen68_temp_c = out_.sen68_rh = NAN;
}

void Sen68Driver::measureFail(uint32_t now, Xfer x) {
  count(x);
  if (failRun(now)) step_ = kIdle;
}

void Sen68Driver::readValues(uint32_t now) {
  uint16_t w[9];
  uint8_t raw[sensirion_data::kSen68Bytes];
  const Xfer x = readWords(bus_, kAddr, w, 9, raw);
  if (x != Xfer::Ok) return measureFail(now, x);
  sensirion_data::Sen68Values v;
  sensirion_data::parseSen68(raw, &v);
  out_.pm1 = v.pm1;
  out_.pm25 = v.pm25;
  out_.pm4 = v.pm4;
  out_.pm10 = v.pm10;
  out_.sen68_rh = v.rh;
  out_.sen68_temp_c = v.temp_c;
  out_.voc_index = v.voc_index;
  out_.nox_index = v.nox_index;
  out_.hcho_ppb = v.hcho_ppb;
  for (int i = 0; i < 9; ++i) out_.raw.sen68[i] = w[i];
  out_.raw.updated_ms[kSen68] = now ? now : 1;
  noteOk();
  last_data_ms_ = now;
  const bool warm = (!isnan(v.nox_index) && !isnan(v.hcho_ppb)) || timeReached(now, start_ms_ + kWarmupMaxMs);
  const bool status_err = (out_.sen68_status & kStatusErrorMask) != 0;
  enter(status_err ? State::Error : (warm ? State::Ok : State::Warmup));
  // 상태 레지스터 오류는 값을 지우지 않는다 (enter(Error)가 지운 값을 다시 채움)
  if (status_err) {
    out_.pm1 = v.pm1; out_.pm25 = v.pm25; out_.pm4 = v.pm4; out_.pm10 = v.pm10;
    out_.sen68_rh = v.rh; out_.sen68_temp_c = v.temp_c;
    out_.voc_index = v.voc_index; out_.nox_index = v.nox_index; out_.hcho_ppb = v.hcho_ppb;
  }
  step_ = kIdle;
  waitMs(now, kPollMs);
}

void Sen68Driver::poll(uint32_t now) {
  if (!due(now)) return;
  Xfer x;
  switch (step_) {
    case kName:
      if (!sendCommand(bus_, kAddr, kCmdProductName)) return count(Xfer::Nack), failInit(now);
      step_ = kNameRead;
      return waitMs(now, kCmdWaitMs);
    case kNameRead:
      x = readString(bus_, kAddr, 16, out_.sen68_product, sizeof out_.sen68_product);
      if (x != Xfer::Ok) return count(x), failInit(now);
      step_ = kSerial;
      return;
    case kSerial:
      if (!sendCommand(bus_, kAddr, kCmdSerial)) return count(Xfer::Nack), failInit(now);
      step_ = kSerialRead;
      return waitMs(now, kCmdWaitMs);
    case kSerialRead:
      x = readString(bus_, kAddr, 16, out_.sen68_serial, sizeof out_.sen68_serial);
      if (x != Xfer::Ok) return count(x), failInit(now);
      step_ = kOffset;
      return;
    case kOffset:
      if (!sendOffset()) return count(Xfer::Nack), failInit(now);
      step_ = kStart;
      return waitMs(now, kCmdWaitMs);
    case kStart:
      // 이미 측정 중이면 '효과 없음'(ACK) 또는 NACK일 수 있음 → NACK이어도 진행하고 data_ready로 판단
      if (!sendCommand(bus_, kAddr, kCmdStart)) count(Xfer::Nack);
      step_ = kStarted;
      return waitMs(now, kStartWaitMs);
    case kStarted:
      start_ms_ = now;
      last_data_ms_ = now;
      next_status_ms_ = now + kStatusEveryMs;
      out_.sen68_status = 0;
      ever_ok_ = true;
      enter(State::Warmup);
      step_ = kIdle;
      return waitMs(now, kFirstDataMs);
    case kIdle:
      if (timeReached(now, last_data_ms_ + kDataTimeoutMs)) {
        ++stats_.timeout;
        last_data_ms_ = now;
        return measureFail(now, Xfer::Ok);
      }
      if (offset_pending_) {
        if (!sendOffset()) return measureFail(now, Xfer::Nack);
        step_ = kOffsetDone;
        return waitMs(now, kCmdWaitMs);
      }
      if (timeReached(now, next_status_ms_)) {
        if (!sendCommand(bus_, kAddr, kCmdReadClearStatus)) return measureFail(now, Xfer::Nack);
        step_ = kStatusRead;
        return waitMs(now, kCmdWaitMs);
      }
      if (!sendCommand(bus_, kAddr, kCmdDataReady)) return measureFail(now, Xfer::Nack);
      step_ = kReadyRead;
      return waitMs(now, kCmdWaitMs);
    case kOffsetDone:
      step_ = kIdle;
      return;
    case kReadyRead: {
      uint16_t w;
      x = readWords(bus_, kAddr, &w, 1);
      if (x != Xfer::Ok) return measureFail(now, x);
      if ((w & 0x00FF) == 0) {
        step_ = kIdle;
        return waitMs(now, kNotReadyMs);
      }
      step_ = kValues;
      return;
    }
    case kValues:
      if (!sendCommand(bus_, kAddr, kCmdReadValues)) return measureFail(now, Xfer::Nack);
      step_ = kValuesRead;
      return waitMs(now, kCmdWaitMs);
    case kValuesRead:
      return readValues(now);
    case kCleanStop:
      if (!sendCommand(bus_, kAddr, kCmdStop)) return cleanFail(now, Xfer::Nack);
      fails_ = 0;
      step_ = kCleanFan;
      return waitMs(now, kStopWaitMs);
    case kCleanFan:
      if (!sendCommand(bus_, kAddr, kCmdFanCleaning)) return cleanFail(now, Xfer::Nack);
      fails_ = 0;
      step_ = kCleanStart;
      return waitMs(now, kFanCleanWaitMs);
    case kCleanStart:
      if (!sendCommand(bus_, kAddr, kCmdStart)) return cleanFail(now, Xfer::Nack);
      fails_ = 0;
      cleaning_ = false;
      clean_result_ = CleanResult::Done;
      step_ = kStarted;  // 평소 시작과 같음: Warmup → NOx·HCHO 나오면 Ok
      return waitMs(now, kStartWaitMs);
    case kStatusRead: {
      uint16_t w[2];
      x = readWords(bus_, kAddr, w, 2);
      if (x != Xfer::Ok) return measureFail(now, x);
      out_.sen68_status = (static_cast<uint32_t>(w[0]) << 16) | w[1];
      next_status_ms_ = now + kStatusEveryMs;
      if (out_.sen68_status & kStatusErrorMask) {
        state_ = State::Error;  // 값은 유지 (센서 자체가 알린 오류)
      } else if (state_ == State::Error) {
        state_ = State::Warmup;  // 다음 값 읽기에서 Ok로
      }
      step_ = kIdle;
      return;
    }
  }
}

}  // namespace sensors
