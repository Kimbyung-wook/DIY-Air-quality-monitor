#include "sen68_driver.h"

#include <math.h>
#include <string.h>

namespace sensors {

namespace {
const uint16_t kCmdProductName = 0xD014;
const uint16_t kCmdSerial = 0xD033;
const uint16_t kCmdTempOffset = 0x60B2;
const uint16_t kCmdStart = 0x0021;
const uint16_t kCmdDataReady = 0x0202;
const uint16_t kCmdReadValues = 0x0467;
const uint16_t kCmdStop = 0x0104;        // 자동 팬 세정·재부팅·원격 제어 멈춤 때만
const uint16_t kCmdFanCleaning = 0x5607;  // idle에서만
const uint16_t kCmdReadRaw = 0x0455;      // 기록용 (Raw VOC·NOx)
const uint16_t kCmdGetVocState = 0x6181;  // 기록용, 인자 없이 = Get (인자 8바이트를 붙이면 Set → 보내지 않음)
const uint16_t kCmdReadClearStatus = 0xD210;  // 읽고 지움: 오류가 계속되면 다음 읽기에도 다시 보임
const uint16_t kCmdDeviceReset = 0xD304;     // idle에서만, 1200ms (v1.0 §4.8.22). 메뉴 '재부팅'만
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
  status_known_ = false;
  // 동작 도중 초기화부터 다시 (실패·reinit) → 초기화 순서가 측정을 다시 시작함, 동작은 실패로
  if (op_ == Op::Clean) clean_result_ = CleanResult::Failed;
  if (op_ == Op::Reset) reset_result_ = CleanResult::Failed;
  op_ = Op::None;  // 멈춘 중이면 초기화 순서가 측정을 다시 시작 (원격 제어 멈춤은 끝)
  op_pending_ = false;
  resume_ = false;
}

bool Sen68Driver::startPause(uint32_t now) {
  if (!canStartOp()) return false;
  op_ = Op::Pause;
  op_pending_ = true;
  resume_ = false;
  if (step_ == kIdle) beginOp(now);
  return true;
}

void Sen68Driver::resume(uint32_t now) {
  if (op_ != Op::Pause) return;
  if (op_pending_) {  // 아직 멈추기 전: 취소
    op_ = Op::None;
    op_pending_ = false;
    return;
  }
  resume_ = true;
  if (step_ == kPaused) due_ = now;
}

bool Sen68Driver::startFanCleaning(uint32_t now, bool manual) {
  if (!canStartOp()) return false;
  if (!manual && (state_ != State::Ok || step_ != kIdle)) return false;  // 자동: 정상 측정 중, 단계가 빌 때만
  op_ = Op::Clean;
  op_pending_ = true;
  if (step_ == kIdle) beginOp(now);
  return true;
}

bool Sen68Driver::startReset(uint32_t now) {
  if (!canStartOp()) return false;
  op_ = Op::Reset;
  op_pending_ = true;
  if (step_ == kIdle) beginOp(now);
  return true;
}

void Sen68Driver::beginOp(uint32_t now) {
  op_pending_ = false;
  fails_ = 0;
  if (op_ == Op::Clean) {
    // 세정 동안(약 12초)과 다시 시작한 뒤 PM 30초: 마지막 값 대신 예열 (DEC-SEN-10)
    out_.warm_until_ms[kWarmPm] = warmStamp(now + kStopWaitMs + kFanCleanWaitMs + kStartWaitMs + kPmWarmMs);
    enter(State::Warmup);
    step_ = kCleanStop;
  } else if (op_ == Op::Pause) {
    // 멈춘 동안 PM은 예열로 가림 (다시 시작하면 kStarted가 30초로 다시 정함), 가스 값은 마지막 값
    out_.warm_until_ms[kWarmPm] = warmStamp(now + 24ul * 3600 * 1000);
    enter(State::Warmup);
    step_ = kPauseStop;
  } else {
    // 재부팅 동안: 값 유지, 다시 시작하면 새로 켠 것과 같은 예열 (kProbe가 '측정 중 아님'을 봄)
    enter(State::Warmup);
    step_ = kResetStop;
  }
  due_ = now;
}

void Sen68Driver::cleanFail(uint32_t now, Xfer x) {
  count(x);
  failRun(now);  // 3번까지 같은 단계 재시도, 넘으면 restart()가 실패로 기록
}

// 측정 시작 때 값별 예열·학습 끝 시각 (REQ-SEN-17, DEC-SEN-10)
//   새로 켠 센서: PM 30초, VOC 60초(학습 1시간), NOx 5분(학습 6시간), HCHO 10분
//   팬 세정 뒤 다시 시작: PM 30초만 (가스 알고리즘 상태 유지)
//   이미 측정 중이던 센서 (ESP만 재시작): 예열 없음
void Sen68Driver::setWarm(uint32_t now) {
  uint32_t* w = out_.warm_until_ms;
  uint32_t* l = out_.learn_until_ms;
  if (after_clean_) {
    w[kWarmPm] = warmStamp(now + kPmWarmMs);
    after_clean_ = false;
    return;
  }
  if (!fresh_) {
    w[kWarmPm] = w[kWarmVoc] = w[kWarmNox] = w[kWarmHcho] = 0;
    l[kWarmVoc] = l[kWarmNox] = 0;
    return;
  }
  w[kWarmPm] = warmStamp(now + kPmWarmMs);
  w[kWarmVoc] = warmStamp(now + kVocWarmMs);
  w[kWarmNox] = warmStamp(now + kNoxWarmMs);
  w[kWarmHcho] = warmStamp(now + kHchoWarmMs);
  l[kWarmVoc] = warmStamp(now + kVocLearnMs);
  l[kWarmNox] = warmStamp(now + kNoxLearnMs);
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

void Sen68Driver::apply(const sensirion_data::Sen68Values& v) {
  out_.pm1 = v.pm1;
  out_.pm25 = v.pm25;
  out_.pm4 = v.pm4;
  out_.pm10 = v.pm10;
  out_.sen68_rh = v.rh;
  out_.sen68_temp_c = v.temp_c;
  out_.voc_index = v.voc_index;
  out_.nox_index = v.nox_index;
  out_.hcho_ppb = v.hcho_ppb;
}

void Sen68Driver::readValues(uint32_t now) {
  uint16_t w[sensirion_data::kSen68Words];
  const Xfer x = readWords(bus_, kAddr, w, sensirion_data::kSen68Words);  // CRC 검사 포함
  if (x != Xfer::Ok) return measureFail(now, x);
  const sensirion_data::Sen68Values v = sensirion_data::sen68FromWords(w);
  apply(v);
  for (size_t i = 0; i < sensirion_data::kSen68Words; ++i) out_.raw.sen68[i] = w[i];
  out_.raw.updated_ms[kSen68] = now ? now : 1;
  noteOk();
  last_data_ms_ = now;
  const bool warm = (!isnan(v.nox_index) && !isnan(v.hcho_ppb)) || timeReached(now, start_ms_ + kWarmupMaxMs);
  const bool status_err = (out_.sen68_status & kStatusErrorMask) != 0;
  if (status_err) last_fail_ = FailKind::Status;  // 오류 원인 = 상태 레지스터 (통신은 정상)
  // 상태 레지스터 오류는 값을 지우지 않는다 (센서 자체가 알린 오류, 방금 읽은 값 유지)
  enter(status_err ? State::Error : (warm ? State::Ok : State::Warmup), /*clear_values=*/false);
  values_ms_ = now;
  step_ = kRaw;  // 기록용 원시값 (측정값을 먼저 읽었으니 준비 플래그와 상관없음)
}

void Sen68Driver::extraDone(uint32_t now) {
  step_ = kIdle;
  const uint32_t next = values_ms_ + kPollMs;
  waitMs(now, timeReached(now, next) ? 0 : next - now);
}

void Sen68Driver::poll(uint32_t now) {
  if (op_pending_ && step_ == kIdle) beginOp(now);  // 측정 한 주기가 끝나면 바로 (kIdle의 1초 대기를 기다리지 않음)
  if (!due(now)) return;
  if (step_ <= kSerialRead) return pollIdent(now);
  if (step_ <= kStarted) return pollStart(now);
  if (step_ <= kOffsetDone) return pollMeasure(now);
  if (step_ <= kVocStateRead) return pollExtra(now);
  if (step_ <= kResetWait) return pollOp(now);
  pollPause(now);
}

// 초기화 1: 제품명·시리얼
void Sen68Driver::pollIdent(uint32_t now) {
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
    default: return;
  }
}

// 초기화 2: 온도 오프셋 → 이미 측정 중인지 묻기 → 측정 시작 → 예열
void Sen68Driver::pollStart(uint32_t now) {
  switch (step_) {
    case kOffset:
      if (!sendOffset()) return count(Xfer::Nack), failInit(now);
      step_ = kProbe;
      probe_n_ = 0;
      return waitMs(now, kCmdWaitMs);
    case kProbe:
      // 이미 측정 중인지 (DEC-SEN-10): get_data_ready는 측정 중이 아니면 False (v1.0 §4.8.3 Table 30).
      // 측정 중이면 1초마다 새 값 → 1.3초 안에 True. 실패(NACK)는 "아직 모름"으로 보고 다시 물음
      if (!sendCommand(bus_, kAddr, kCmdDataReady)) {
        step_ = kProbeRead;
        return;
      }
      step_ = kProbeRead;
      return waitMs(now, kCmdWaitMs);
    case kProbeRead: {
      uint16_t w = 0;
      const bool ready = readWords(bus_, kAddr, &w, 1) == Xfer::Ok && sensirion_data::sen6xReady(w);
      if (ready || ++probe_n_ >= kProbeTries) {
        fresh_ = !ready;
        after_clean_ = false;
        step_ = kStart;
        return;
      }
      step_ = kProbe;
      return waitMs(now, kNotReadyMs);
    }
    case kStart:
      // 이미 측정 중이면 '효과 없음'(ACK) 또는 NACK일 수 있음 → NACK이어도 진행하고 data_ready로 판단
      if (!sendCommand(bus_, kAddr, kCmdStart)) count(Xfer::Nack);
      step_ = kStarted;
      return waitMs(now, kStartWaitMs);
    case kStarted:
      if (op_ == Op::Reset) {  // 재부팅 뒤 측정을 다시 시작함
        op_ = Op::None;
        reset_result_ = CleanResult::Done;
      }
      status_known_ = false;  // 팬이 도는 중: 첫 상태 읽기(10초 뒤)까지 팬 상태 모름
      setWarm(now);
      start_ms_ = now;
      last_data_ms_ = now;
      next_status_ms_ = now + kStatusEveryMs;
      next_voc_state_ms_ = now;  // 첫 측정값 다음에 한 번, 그 뒤 60초마다
      out_.sen68_status = 0;
      ever_ok_ = true;
      enter(State::Warmup);
      step_ = kIdle;
      return waitMs(now, kFirstDataMs);
    default: return;
  }
}

// 측정: data timeout, 오프셋 바꿈, 상태 레지스터(10초마다), 준비 확인 → 값 읽기
void Sen68Driver::pollMeasure(uint32_t now) {
  Xfer x;
  switch (step_) {
    case kIdle:
      if (timeReached(now, last_data_ms_ + kDataTimeoutMs)) {
        countTimeout();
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
      if (!sensirion_data::sen6xReady(w)) {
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
    case kStatusRead: {
      uint16_t w[2];
      x = readWords(bus_, kAddr, w, 2);
      if (x != Xfer::Ok) return measureFail(now, x);
      out_.sen68_status = (static_cast<uint32_t>(w[0]) << 16) | w[1];
      status_known_ = true;
      next_status_ms_ = now + kStatusEveryMs;
      if (out_.sen68_status & kStatusErrorMask) {
        last_fail_ = FailKind::Status;  // 오류 원인 = 상태 레지스터
        enter(State::Error, /*clear_values=*/false);  // 값은 유지 (센서 자체가 알린 오류)
      } else if (state_ == State::Error) {
        enter(State::Warmup);  // 다음 값 읽기에서 Ok로
      }
      step_ = kIdle;
      return;
    }
    default: return;
  }
}

// 측정값 다음 기록용 읽기 (원시값·VOC 알고리즘 상태)
void Sen68Driver::pollExtra(uint32_t now) {
  Xfer x;
  switch (step_) {
    // 기록용 읽기 (사용자 2026-12-25): 실패는 count만 (통신 통계에 보이게), failRun·상태 변경·복구 요청 없음
    case kRaw:
      if (!sendCommand(bus_, kAddr, kCmdReadRaw)) return count(Xfer::Nack), extraDone(now);
      step_ = kRawRead;
      return waitMs(now, kCmdWaitMs);
    case kRawRead: {
      uint16_t w[4];
      x = readWords(bus_, kAddr, w, 4);
      if (x == Xfer::Ok) {
        out_.sen68_raw_voc = w[2];
        out_.sen68_raw_nox = w[3];
        out_.sen68_raw_ms = now ? now : 1;
      } else {
        count(x);
      }
      if (!timeReached(now, next_voc_state_ms_)) return extraDone(now);
      step_ = kVocState;
      return;
    }
    case kVocState:
      next_voc_state_ms_ = now + kVocStateEveryMs;
      if (!sendCommand(bus_, kAddr, kCmdGetVocState)) return count(Xfer::Nack), extraDone(now);
      step_ = kVocStateRead;
      return waitMs(now, kCmdWaitMs);
    case kVocStateRead: {
      uint16_t w[4];
      x = readWords(bus_, kAddr, w, 4);
      if (x == Xfer::Ok) {
        for (int i = 0; i < 4; ++i) {
          out_.sen68_voc_state[2 * i] = static_cast<uint8_t>(w[i] >> 8);
          out_.sen68_voc_state[2 * i + 1] = static_cast<uint8_t>(w[i] & 0xFF);
        }
        out_.sen68_voc_state_ms = now ? now : 1;
      } else {
        count(x);
      }
      return extraDone(now);
    }
    default: return;
  }
}

// 동작: 팬 청소 (stop → 세정 → 시작)·재부팅 (stop → device_reset → 초기화 처음부터)
void Sen68Driver::pollOp(uint32_t now) {
  switch (step_) {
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
      op_ = Op::None;
      clean_result_ = CleanResult::Done;
      after_clean_ = true;
      step_ = kStarted;  // 평소 시작과 같음: Warmup → NOx·HCHO 나오면 Ok
      return waitMs(now, kStartWaitMs);
    case kResetStop:
      if (!sendCommand(bus_, kAddr, kCmdStop)) return cleanFail(now, Xfer::Nack);
      fails_ = 0;
      step_ = kResetCmd;
      return waitMs(now, kStopWaitMs);
    case kResetCmd:
      if (!sendCommand(bus_, kAddr, kCmdDeviceReset)) return cleanFail(now, Xfer::Nack);
      fails_ = 0;
      step_ = kResetWait;
      return waitMs(now, kResetWaitMs);
    case kResetWait:
      step_ = kName;  // 초기화 순서 처음부터 (op_ = Reset 유지 → kStarted에서 Done)
      return;
    default: return;
  }
}

// 원격 제어 멈춤: stop → 대기 → 시작 (팬 세정 뒤와 같은 예열)
void Sen68Driver::pollPause(uint32_t now) {
  switch (step_) {
    case kPauseStop:
      if (!sendCommand(bus_, kAddr, kCmdStop)) return cleanFail(now, Xfer::Nack);
      fails_ = 0;
      step_ = kPaused;
      return waitMs(now, kStopWaitMs);  // 실행 1400ms (그 전에는 시작 명령을 보내지 않음)
    case kPaused:
      if (!resume_) return waitMs(now, 100);
      resume_ = false;
      step_ = kPauseStart;
      return;
    case kPauseStart:
      if (!sendCommand(bus_, kAddr, kCmdStart)) return cleanFail(now, Xfer::Nack);
      fails_ = 0;
      op_ = Op::None;
      after_clean_ = true;  // 팬 세정 뒤와 같은 예열 (PM 30초, 가스 알고리즘 상태 유지)
      step_ = kStarted;
      return waitMs(now, kStartWaitMs);
    default: return;
  }
}

}  // namespace sensors
