#include "scd41_driver.h"

#include <math.h>
#include <string.h>

#include "i2c_check.h"
#include "sensirion_data.h"

namespace sensors {

namespace {
const uint16_t kCmdStop = 0x3F86;
const uint16_t kCmdAltitude = 0x2427;
const uint16_t kCmdAscEnable = 0x2416;
const uint16_t kCmdSerial = 0x3682;
const uint16_t kCmdVariant = 0x202F;
const uint16_t kCmdStartLowPower = 0x21AC;
const uint16_t kCmdStartPeriodic = 0x21B1;
const uint16_t kCmdDataReady = 0xE4B8;
const uint16_t kCmdRead = 0xEC05;
const uint16_t kCmdFrc = 0x362F;
const uint16_t kCmdSelfTest = 0x3639;      // 메뉴 '자가 진단'만
const uint16_t kCmdFactoryReset = 0x3632;  // 메뉴 '공장 초기화'만
const uint32_t kStopMs = 500;
const uint32_t kCmdMs = 1;
const uint32_t kFrcMs = 400;
const uint32_t kPowerUpMs = 30;  // 데이터시트 표 7 power-up time 최대 30ms
}  // namespace

void Scd41Driver::begin(uint32_t now, bool low_power) {
  low_power_ = low_power;
  restart();
  waitMs(now, kPowerUpMs);
}

void Scd41Driver::setAltitude(uint16_t m) {
  if (m == altitude_m_) return;
  altitude_m_ = m;
  if (measuring()) reconfigure_ = true;  // 초기화 중이면 kAltitude 단계에서 새 값 사용
}

void Scd41Driver::setLowPower(bool low_power) {
  if (low_power == low_power_) return;
  low_power_ = low_power;
  if (measuring()) reconfigure_ = true;  // 초기화·동작 중이면 kStart에서 새 값 사용
}

void Scd41Driver::setAsc(bool on) {
  if (on == asc_) return;
  asc_ = on;
  if (measuring()) reconfigure_ = true;  // 초기화·동작 중이면 kAsc에서 새 값 사용
}

void Scd41Driver::restart() {
  step_ = kStop;
  quick_restart_ = quick_waiting_ = false;  // 초기화부터 다시 = 보통 순서 (예열부터)
  if (op_ != Op::None) {  // 동작 도중 초기화부터 다시 → 실패 (초기화 순서가 측정을 다시 시작)
    op_result_ = OpResult::Failed;
    if (op_ == Op::SelfTest && !op_failed_) op_detail_ = kSelfTestNoAnswer;
  }
  op_ = Op::None;
  op_pending_ = false;
  pause_req_ = resume_req_ = false;  // 초기화 순서가 측정을 다시 시작 (원격 제어 멈춤은 끝)
}

bool Scd41Driver::startPause(uint32_t now) {
  if (!canStartOp() || pause_req_) return false;
  pause_req_ = true;
  resume_req_ = false;
  if (step_ == kIdle) due_ = now;  // 측정 순서 한가운데(읽기 중)면 끝난 뒤
  return true;
}

void Scd41Driver::resume(uint32_t now) {
  if (pause_req_) {  // 아직 멈추기 전: 취소
    pause_req_ = false;
    return;
  }
  if (step_ != kPauseStop && step_ != kPaused) return;
  resume_req_ = true;
  if (step_ == kPaused) due_ = now;
}

bool Scd41Driver::startOp(Op op, uint32_t now) {
  if (op == Op::None || !canStartOp()) return false;
  op_ = op;
  op_pending_ = true;
  op_failed_ = false;
  op_detail_ = 0;
  if (step_ == kIdle) {  // 측정 순서 한가운데(읽기 중)면 끝난 뒤 바로
    op_pending_ = false;
    step_ = kOpStop;
    due_ = now;
  }
  return true;
}

void Scd41Driver::opFail(uint32_t now) {
  count(Xfer::Nack);
  failInit(now);  // restart()가 결과를 Failed로, 초기화 순서가 측정을 다시 시작
}

FrcRequest Scd41Driver::forceRecalibration(uint16_t ref_ppm, uint32_t now) {
  if (ref_ppm < kFrcMinPpm || ref_ppm > kFrcMaxPpm) return FrcRequest::BadValue;
  if (frc_pending_ || frc_.status == FrcResult::Running || op_ != Op::None) return FrcRequest::Busy;
  if (!measuring() || state_ != State::Ok) return FrcRequest::NotRunning;
  if (!timeReached(now, measure_start_ms_ + kFrcMinMeasureMs)) return FrcRequest::TooSoon;
  frc_pending_ = true;
  frc_.status = FrcResult::Running;
  frc_.target_ppm = ref_ppm;
  frc_.correction_ppm = 0;
  return FrcRequest::Accepted;
}

void Scd41Driver::clearValues() {
  out_.co2_ppm = NAN;
  out_.scd41_temp_c = out_.scd41_rh = NAN;
}

// 기한: 마지막으로 읽은 때(다시 시작했으면 시작한 때) 또는 미룬 끝 중 늦은 쪽 + 간격 + 여유
bool Scd41Driver::quickLate(uint32_t now) const {
  uint32_t base = last_data_ms_;
  if (held_ && static_cast<int32_t>(hold_ms_ - base) > 0) base = hold_ms_;
  return timeReached(now, base + quickDeadlineMs());
}

void Scd41Driver::measureFail(uint32_t now, Xfer x) {
  count(x);
  if (failRun(now)) step_ = kIdle;
}

void Scd41Driver::poll(uint32_t now) {
  if (op_pending_ && step_ == kIdle) {
    op_pending_ = false;
    step_ = kOpStop;
    due_ = now;
  }
  if (!due(now)) return;
  if (step_ <= kAsc) return pollConfig(now);
  if (step_ <= kVariantRead) return pollIdent(now);
  if (step_ <= kStarted) return pollStart(now);
  if (step_ <= kReadyRead) return pollReady(now);
  if (step_ <= kMeasureRead) return pollRead(now);
  if (step_ <= kFrcRead) return pollFrc(now);
  if (step_ <= kOpResume) return pollOp(now);
  pollPause(now);
}

// 초기화 1: stop → 고도 → ASC (부팅·재초기화·설정 바꿈 공통. 동작 뒤에는 고도부터)
void Scd41Driver::pollConfig(uint32_t now) {
  switch (step_) {
    case kStop:
      // 이전 부팅에서 측정 중이었을 수 있음 (Table 9: stop은 측정 중·대기 모두 가능) → 멈춰야 설정 명령을 받음
      if (!sendCommand(bus_, kAddr, kCmdStop)) return count(Xfer::Nack), failInit(now);
      step_ = kAltitude;
      return waitMs(now, kStopMs);
    case kAltitude: {
      const uint16_t a = altitude_m_;
      if (!sendCommand(bus_, kAddr, kCmdAltitude, &a, 1)) return count(Xfer::Nack), failInit(now);
      reconfigure_ = false;
      step_ = kAsc;
      return waitMs(now, kCmdMs);
    }
    case kAsc: {
      const uint16_t on = asc_ ? 1 : 0;
      if (!sendCommand(bus_, kAddr, kCmdAscEnable, &on, 1)) return count(Xfer::Nack), failInit(now);
      step_ = kSerial;
      return waitMs(now, kCmdMs);
    }
    default: return;
  }
}

// 초기화 2: 시리얼·변종 읽기
void Scd41Driver::pollIdent(uint32_t now) {
  Xfer x;
  switch (step_) {
    case kSerial:
      if (!sendCommand(bus_, kAddr, kCmdSerial)) return count(Xfer::Nack), failInit(now);
      step_ = kSerialRead;
      return waitMs(now, kCmdMs);
    case kSerialRead: {
      uint16_t w[3];
      x = readWords(bus_, kAddr, w, 3);
      if (x != Xfer::Ok) return count(x), failInit(now);
      out_.scd41_serial = i2c_check::scd4xSerial(w);
      step_ = kVariant;
      return;
    }
    case kVariant:
      // 구형 펌웨어는 이 명령을 모름 (NACK) → 변종 "?"로 두고 계속
      if (!sendCommand(bus_, kAddr, kCmdVariant)) {
        count(Xfer::Nack);
        strcpy(out_.scd41_variant, "?");
        step_ = kStart;
        return;
      }
      step_ = kVariantRead;
      return waitMs(now, kCmdMs);
    case kVariantRead: {
      uint16_t w;
      x = readWords(bus_, kAddr, &w, 1);
      const char* name = x == Xfer::Ok ? i2c_check::scd4xVariantName(w) : nullptr;
      if (x != Xfer::Ok) count(x);
      strncpy(out_.scd41_variant, name ? name : "?", sizeof out_.scd41_variant - 1);
      out_.scd41_variant[sizeof out_.scd41_variant - 1] = '\0';
      step_ = kStart;
      return;
    }
    default: return;
  }
}

// 초기화 3: 측정 시작 → 예열 (빠른 재시작이면 값·상태 그대로)
void Scd41Driver::pollStart(uint32_t now) {
  switch (step_) {
    case kStart:
      if (!sendCommand(bus_, kAddr, low_power_ ? kCmdStartLowPower : kCmdStartPeriodic))
        return count(Xfer::Nack), failInit(now);
      step_ = kStarted;
      return waitMs(now, kCmdMs);
    case kStarted:
      if (op_ != Op::None) {  // 동작 뒤 측정을 다시 시작함
        op_result_ = op_failed_ ? OpResult::Failed : OpResult::Done;
        op_ = Op::None;
      }
      measure_start_ms_ = now;
      last_data_ms_ = now;
      if (quick_restart_) {  // 빠른 재시작: 값·상태·예열 그대로 (센서는 계속 켜져 있었음), 다음 값을 기다림
        quick_restart_ = false;
        step_ = kIdle;
        return waitMs(now, low_power_ ? 5000 : 1000);
      }
      quick_waiting_ = false;
      reads_since_start_ = 0;
      // 예열: 두 번째 유효 값까지 (저전력 약 60초). 끝 시각은 어림, 두 번째 값이 오면 바로 끝 (DEC-SEN-10)
      out_.warm_until_ms[kWarmCo2] = warmStamp(now + kWarmReads * intervalMs() + 5000);
      last_data_ms_ = now;
      ever_ok_ = true;
      enter(State::Warmup);
      step_ = kIdle;
      return waitMs(now, low_power_ ? 5000 : 1000);
    default: return;
  }
}

// 측정 1: 미뤄 둔 멈춤·FRC·설정 바꿈, data timeout, 준비 확인
void Scd41Driver::pollReady(uint32_t now) {
  Xfer x;
  switch (step_) {
    case kIdle:
      if (pause_req_) {
        pause_req_ = false;
        step_ = kPauseStop;
        return;
      }
      if (frc_pending_) {
        frc_pending_ = false;
        step_ = kFrcStop;
        return;
      }
      if (reconfigure_) {
        step_ = kStop;
        return;
      }
      // 저전력 모드 첫 값은 30초 뒤. 두 주기 + 10초 동안 새 값이 없으면 실패 1회
      if (timeReached(now, last_data_ms_ + 2 * intervalMs() + 10000)) {
        countTimeout();
        last_data_ms_ = now;
        return measureFail(now, Xfer::Ok);
      }
      if (!sendCommand(bus_, kAddr, kCmdDataReady)) return measureFail(now, Xfer::Nack);
      step_ = kReadyRead;
      return waitMs(now, kCmdMs);
    case kReadyRead: {
      uint16_t w;
      x = readWords(bus_, kAddr, &w, 1);
      if (x != Xfer::Ok) return measureFail(now, x);
      if (!sensirion_data::scd4xReady(w)) {
        if (quickRestartNow(now)) return;
        step_ = kIdle;
        return waitMs(now, low_power_ ? 5000 : 1000);
      }
      step_ = kMeasure;
      return;
    }
    default: return;
  }
}

// 준비 안 됨이 기한을 넘김 (빠른 복구, 머리말): 빠른 재시작 또는 Error. 다음 단계를 정했으면 true
bool Scd41Driver::quickRestartNow(uint32_t now) {
  if (quick_on_ && quickLate(now)) {
    if (quick_waiting_) {  // 다시 시작했는데도 값 없음 → 지금처럼 Error + 버스 복구
      quick_waiting_ = false;
      countTimeout();
      failInit(now);
      return true;
    }
    if (quick_restarts_ == 0 || timeReached(now, last_quick_ms_ + kQuickGapMs)) {
      countTimeout();
      ++stats_.restarts;
      ++quick_restarts_;
      last_quick_ms_ = now;
      quick_restart_ = quick_waiting_ = true;
      step_ = kStop;  // stop → 고도·ASC → start (초기화 순서, NACK이면 failInit)
      return true;
    }
  }
  return false;
}

// 측정 2: 값 읽기
void Scd41Driver::pollRead(uint32_t now) {
  Xfer x;
  switch (step_) {
    case kMeasure:
      if (!sendCommand(bus_, kAddr, kCmdRead)) return measureFail(now, Xfer::Nack);
      step_ = kMeasureRead;
      return waitMs(now, kCmdMs);
    case kMeasureRead: {
      uint16_t w[sensirion_data::kScd4xWords];
      x = readWords(bus_, kAddr, w, sensirion_data::kScd4xWords);  // CRC 검사 포함
      if (x != Xfer::Ok) return measureFail(now, x);
      const sensirion_data::Scd4xValues v = sensirion_data::scd4xFromWords(w);
      for (size_t i = 0; i < sensirion_data::kScd4xWords; ++i) out_.raw.scd41[i] = w[i];
      out_.raw.updated_ms[kScd41] = now ? now : 1;
      noteOk();
      last_data_ms_ = now;
      quick_waiting_ = false;
      if (v.co2_ppm != 0) {  // 0 = 아직 유효하지 않음 (첫 측정 직후)
        out_.co2_ppm = static_cast<float>(v.co2_ppm);
        if (reads_since_start_ < kWarmReads && ++reads_since_start_ >= kWarmReads) out_.warm_until_ms[kWarmCo2] = 0;
        out_.scd41_temp_c = v.temp_c;
        out_.scd41_rh = v.rh;
        enter(State::Ok);
      }
      step_ = kIdle;
      return waitMs(now, low_power_ ? 5000 : 1000);
    }
    default: return;
  }
}

// FRC: stop → 보정 명령 → 결과 읽기 → 측정 다시 시작
void Scd41Driver::pollFrc(uint32_t now) {
  Xfer x;
  switch (step_) {
    case kFrcStop:
      if (!sendCommand(bus_, kAddr, kCmdStop)) {
        frc_.status = FrcResult::Failed;
        return count(Xfer::Nack), failInit(now);
      }
      step_ = kFrcCmd;
      return waitMs(now, kStopMs);
    case kFrcCmd: {
      const uint16_t ref = frc_.target_ppm;
      if (!sendCommand(bus_, kAddr, kCmdFrc, &ref, 1)) {
        frc_.status = FrcResult::Failed;
        return count(Xfer::Nack), failInit(now);
      }
      step_ = kFrcRead;
      return waitMs(now, kFrcMs);
    }
    case kFrcRead: {
      uint16_t w;
      x = readWords(bus_, kAddr, &w, 1);
      if (x != Xfer::Ok) {
        count(x);
        frc_.status = FrcResult::Failed;
      } else if (w == 0xFFFF) {
        frc_.status = FrcResult::Failed;
      } else {
        frc_.status = FrcResult::Done;
        frc_.correction_ppm = static_cast<int16_t>(static_cast<int32_t>(w) - 0x8000);
      }
      step_ = kStart;  // 측정 다시 시작 (고도·ASC 설정은 RAM에 그대로)
      return;
    }
    default: return;
  }
}

// 센서 기능: 자가 진단·공장 초기화 (stop 뒤), 끝나면 고도부터 초기화 순서로 측정 다시 시작
void Scd41Driver::pollOp(uint32_t now) {
  Xfer x;
  switch (step_) {
    case kOpStop:
      if (!sendCommand(bus_, kAddr, kCmdStop)) return opFail(now);
      step_ = op_ == Op::SelfTest ? kSelfTestCmd : kFactoryResetCmd;
      return waitMs(now, kStopMs);
    case kSelfTestCmd:
      if (!sendCommand(bus_, kAddr, kCmdSelfTest)) return opFail(now);
      step_ = kSelfTestRead;
      return waitMs(now, kSelfTestMs);  // 10초: poll은 막지 않음 (그동안 quiet() false)
    case kSelfTestRead: {
      uint16_t w = kSelfTestNoAnswer;
      x = readWords(bus_, kAddr, &w, 1);
      if (x != Xfer::Ok) {
        count(x);
        w = kSelfTestNoAnswer;
      }
      op_detail_ = w;
      op_failed_ = w != 0;
      step_ = kOpResume;
      return;
    }
    case kFactoryResetCmd:
      if (!sendCommand(bus_, kAddr, kCmdFactoryReset)) return opFail(now);
      step_ = kOpResume;
      return waitMs(now, kFactoryResetMs);
    case kOpResume:
      // 고도·ASC 다시 보내고 (공장 초기화가 지움) 시리얼·변종 확인 뒤 측정 시작. 센서는 이미 idle
      step_ = kAltitude;
      return;
    default: return;
  }
}

// 원격 제어 멈춤: stop → 대기 → 다시 시작은 고도부터 초기화 순서
void Scd41Driver::pollPause(uint32_t now) {
  switch (step_) {
    case kPauseStop:
      if (!sendCommand(bus_, kAddr, kCmdStop)) return opFail(now);  // NACK → 초기화부터 (측정은 다시 시작)
      out_.warm_until_ms[kWarmCo2] = warmStamp(now + 24ul * 3600 * 1000);  // 멈춘 동안 CO2 가림, 다시 시작하면 kStarted가 정함
      enter(State::Warmup, /*clear_values=*/false);
      step_ = kPaused;
      return waitMs(now, kStopMs);  // 실행 500ms
    case kPaused:
      if (!resume_req_) return waitMs(now, 100);
      resume_req_ = false;
      step_ = kAltitude;  // 센서는 idle: 고도·ASC → 시작 → 예열 (kStarted)
      return;
    default: return;
  }
}

}  // namespace sensors
