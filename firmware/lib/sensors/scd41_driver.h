// SCD41 (I2C 0x62) 드라이버: CO2, 온습도
//
// 명령·대기 시간 출처: SCD4x 데이터시트 v1.7 (2025-04) §3.5 Table 9 (명령 목록)
//   stop_periodic_measurement 0x3F86  500ms (측정 중 가능)
//   set_sensor_altitude 0x2427  1ms, [고도 m] (대기 상태에서만)
//   set_automatic_self_calibration_enabled 0x2416  1ms, [1/0]
//   get_serial_number 0x3682  1ms, 3워드 / get_sensor_variant 0x202F  1ms, 1워드 (최신 펌웨어만)
//   start_low_power_periodic_measurement 0x21AC (약 30초 주기) / start_periodic_measurement 0x21B1 (5초)
//   get_data_ready_status 0xE4B8  1ms (하위 11비트 ≠ 0 이면 준비) / read_measurement 0xEC05  1ms, 3워드
//   perform_forced_recalibration 0x362F  400ms, [기준 ppm] → 응답 1워드: 보정량 = word − 0x8000,
//     0xFFFF = 실패. 조건(§3.8.1): 평소 쓰는 모드로 3분 이상 측정한 뒤 stop(500ms) → FRC
//
// ASC 기간 (§3.8, §3.11.5~8): 기본 초기 44시간 / 표준 156시간. 저전력 주기 모드(30초)도 '측정 모드로
// 누적한 시간'으로 세므로 기본값 그대로 맞음. 측정 횟수로 세서 비율 조정이 필요한 것은 single shot
// 모드뿐 (5분 간격 기준) → 이 드라이버는 ASC 기간을 바꾸지 않고 ASC 켜기만 보낸다.
// persist_settings(EEPROM)는 쓰지 않음: 고도·ASC 켜기/끄기는 부팅·재초기화 때마다 다시 보냄.
//
// 측정 간격 (메뉴 › 센서 기능, 0.4.1): 30초 저전력 0x21AC / 5초 0x21B1. 바꾸면 stop → 설정 다시 → 새 명령으로 시작
// ASC (같은 메뉴): set_automatic_self_calibration_enabled 0x2416 [1/0] (idle에서만, 1ms §3.8.3). 바꾸면 같은 재시작
//
// 센서 기능 (2초 누름으로만, FRC와 겹치지 않음):
//   자가 진단: stop 0x3F86 → 500ms → perform_self_test 0x3639 → 10초 (막지 않음, §3.10.3) → 1워드 읽기
//     (0 = 이상 없음 → Done, 그 밖 Failed + 값) → 설정 다시 보내고 측정 시작
//   공장 초기화: stop → 500ms → perform_factory_reset 0x3632 → 1200ms (§3.10.4: EEPROM 설정과 FRC·ASC 기록 지움)
//     → 고도·ASC 다시 보내고 측정 시작. ASC는 처음부터 다시 배움 (초기 44시간)
//   명령 NACK은 평소처럼 초기화부터 다시 (측정은 언제나 다시 시작), 결과 Failed. 결과는 측정을 다시 시작한 뒤
//
// 빠른 복구 (0.4.2 사용자 2026-12-27 "SCD41 빠른 복구"): 2026-12-27 기록에서 마지막 정상 측정 뒤 측정 전류가 사라지고
// timeout만 2번, 3분 30초 동안 재시작이 없었음 (연속 3번 실패 = 2주기 + 10초 × 3을 기다림).
//   새 값이 예정 시각(마지막으로 읽은 때 + 간격) + 여유까지 준비되지 않으면 (get_data_ready가 '아님'일 때만 판단:
//   loop가 멈췄다 돌아와도 준비된 값이 있으면 그냥 읽음) 첫 timeout에 바로 측정을 멈추고 초기화 순서로 다시 시작
//   (stop → 고도·ASC → start, 값·상태·예열은 그대로, 점검 기록에 restart data 1).
//   여유 근거: 준비 확인 간격만큼 읽기가 늦어질 수 있음 (30초 모드 5초, 5초 모드 1초) + 센서 내부 시계 오차 (데이터시트에
//   주기 오차 값이 없음 → 간격의 몇 % 수준으로 어림, 30초면 1초 안팎) → 30초 모드 10초 / 5초 모드 5초
//   다시 시작한 뒤에도 같은 기한까지 값이 없으면 지금처럼 Error + 버스 복구 (failInit).
//   빠른 재시작 사이는 kQuickGapMs 이상 (그 안의 멈춤은 예전 규칙: 2주기 + 10초 timeout 3번)
//   의도된 멈춤(FRC·자가 진단·공장 초기화·간격·고도·ASC 바꿈)은 측정 루프 밖이라 해당 없음 (다시 시작하면 기한도 새로).
//   다른 센서 기능(SHT45 가열 등) 중에는 SensorHub가 holdQuick으로 미룸
//
// 원격 제어 멈춤 (0.4.2 사용자 2026-12-27, 전원 변동 시험, POST /api/control scd41_stop/start, 최대 300초):
//   측정 순서 안(kIdle)에서 stop_periodic_measurement 0x3F86 → 대기 (센서 idle, 측정 전류 없음)
//   → 다시 시작은 초기화 순서 처음부터 (stop → 고도·ASC → start → 예열 두 값). 멈춘 동안 상태 Warmup(의도된 멈춤),
//   CO2는 예열로 가림. 빠른 복구·timeout은 측정 루프 밖이라 해당 없음
#pragma once

#include "driver_base.h"

namespace sensors {

struct FrcResult {
  enum Status : uint8_t { None, Running, Done, Failed };
  Status status = None;
  uint16_t target_ppm = 0;
  int16_t correction_ppm = 0;  // Done일 때: 센서가 적용한 보정량
};

enum class FrcRequest : uint8_t {
  Accepted,
  NotRunning,  // 센서가 측정 중(Ok)이 아님
  TooSoon,     // 측정 시작 후 3분이 안 됨 (데이터시트 조건)
  Busy,        // 이미 FRC 진행 중
  BadValue,    // 기준값 범위 밖 (kFrcMinPpm~kFrcMaxPpm = 400~2000ppm만 받음, 실외 공기 약 420ppm 용도)
};

class Scd41Driver : public DriverBase {
 public:
  static const uint8_t kAddr = 0x62;
  // 보낸 명령의 응답·대기 중이 아님 (주기 I2C 점검이 끼어들지 않게)
  bool quiet() const { return step_ == kIdle || step_ == kStop || step_ == kPaused; }
  static const uint32_t kSelfTestMs = 10000;     // §3.10.3 최대 실행 시간
  static const uint32_t kFactoryResetMs = 1200;  // §3.10.4
  static const uint16_t kSelfTestNoAnswer = 0xFFFF;  // 자가 진단 결과를 못 읽음 (detail)
  static const uint32_t kFrcMinMeasureMs = 180000;
  // FRC 기준값 범위 (ppm). 메뉴 ui::kFrcRange·API /api/calibrate/co2와 같은 400~2000 (CLAUDE.md 보정 절)
  static const uint16_t kFrcMinPpm = 400;
  static const uint16_t kFrcMaxPpm = 2000;

  Scd41Driver(I2cBus& bus, Readings& out) : bus_(bus), out_(out) {}

  // low_power: true = 30초 주기 (평균 3.2mA, 본 펌웨어), false = 5초 주기 (bring-up 시험용)
  void begin(uint32_t now, bool low_power = true);
  void poll(uint32_t now);

  // 고도 바꾸기: 측정을 멈추고 고도 설정 후 다시 시작 (Warmup으로 돌아감)
  void setAltitude(uint16_t m);
  uint16_t altitude() const { return altitude_m_; }
  // 측정 간격: true = 30초 저전력 / false = 5초. 측정 중에 바뀌면 멈추고 다시 시작
  void setLowPower(bool low_power);
  bool lowPower() const { return low_power_; }
  uint32_t intervalMs() const { return low_power_ ? 30000 : 5000; }
  // ASC 켬/끔. 측정 중에 바뀌면 멈추고 다시 보낸 뒤 시작
  void setAsc(bool on);
  bool asc() const { return asc_; }

  // 센서 기능: 자가 진단·공장 초기화
  enum class Op : uint8_t { None, SelfTest, FactoryReset };
  // 측정 중이고 FRC·다른 동작이 없을 때만
  bool canStartOp() const {
    return op_ == Op::None && measuring() && !frc_pending_ && frc_.status != FrcResult::Running && !pause_req_;
  }
  bool startOp(Op op, uint32_t now);
  Op op() const { return op_; }
  enum class OpResult : uint8_t { None, Done, Failed };
  // 끝났으면 결과 한 번 (읽고 지움). detail: 자가 진단 값 (0 = 이상 없음)
  OpResult takeOpResult(uint16_t* detail) {
    const OpResult r = op_result_;
    if (detail) *detail = op_detail_;
    op_result_ = OpResult::None;
    return r;
  }

  FrcRequest forceRecalibration(uint16_t ref_ppm, uint32_t now);
  const FrcResult& frcResult() const { return frc_; }
  uint32_t measuringSinceMs() const { return measure_start_ms_; }

  // 빠른 복구 (위 머리말)
  static const uint32_t kQuickMarginLowPowerMs = 10000;
  static const uint32_t kQuickMarginFastMs = 5000;
  static const uint32_t kQuickGapMs = 300000;  // 빠른 재시작 사이 최소 5분
  uint32_t quickDeadlineMs() const { return intervalMs() + (low_power_ ? kQuickMarginLowPowerMs : kQuickMarginFastMs); }
  uint32_t quickRestarts() const { return quick_restarts_; }  // 부팅 뒤 횟수 (SensorHub가 restart 사건 data 1로)
  // 빠른 복구 켬/끔 (설정 scd41_recover, 기본 켬, 0.4.2). 끄면 예전 규칙 (값이 멈추면 시간 초과 → Error + 버스 복구)
  void setQuickRecover(bool on) {
    quick_on_ = on;
    if (!on) quick_waiting_ = false;  // 이미 시작한 빠른 재시작은 끝까지 하되 기한 판정은 예전 규칙으로
  }
  bool quickRecover() const { return quick_on_; }
  // 지금은 빠른 재시작하지 않음 (다른 센서 기능 중, SensorHub가 poll마다). 기한은 미룬 끝부터 다시 셈
  void holdQuick(uint32_t now) {
    hold_ms_ = now;
    held_ = true;
  }
  bool measuring() const { return step_ >= kIdle && step_ <= kMeasureRead; }
  // 원격 제어 멈춤: 측정 중이고 FRC·다른 동작이 없을 때만 true. resume = 멈춘 중이면 다시 시작 (아니면 아무 일 없음)
  bool startPause(uint32_t now);
  void resume(uint32_t now);
  bool paused() const { return pause_req_ || step_ == kPauseStop || step_ == kPaused; }
  bool stopped() const { return step_ == kPaused; }  // stop 명령을 보냄

 private:
  enum Step : uint8_t {
    kStop, kAltitude, kAsc, kSerial, kSerialRead, kVariant, kVariantRead, kStart, kStarted,
    kIdle, kReadyRead, kMeasure, kMeasureRead,
    kFrcStop, kFrcCmd, kFrcRead,
    kOpStop, kSelfTestCmd, kSelfTestRead, kFactoryResetCmd, kOpResume,
    kPauseStop, kPaused
  };
  void clearValues() override;
  void restart() override;
  void measureFail(uint32_t now, Xfer x);
  void opFail(uint32_t now);
  // poll의 단계별 몫 (명령 순서·대기는 단계 표 그대로)
  void pollConfig(uint32_t now);
  void pollIdent(uint32_t now);
  void pollStart(uint32_t now);
  void pollReady(uint32_t now);
  bool quickRestartNow(uint32_t now);
  void pollRead(uint32_t now);
  void pollFrc(uint32_t now);
  void pollOp(uint32_t now);
  void pollPause(uint32_t now);

  I2cBus& bus_;
  Readings& out_;
  Step step_ = kStop;
  bool low_power_ = true;
  bool asc_ = true;
  Op op_ = Op::None;
  bool op_pending_ = false;
  bool op_failed_ = false;  // 자가 진단 값이 0이 아님 (측정을 다시 시작한 뒤 Failed로)
  OpResult op_result_ = OpResult::None;
  uint16_t op_detail_ = 0;
  uint16_t altitude_m_ = 0;
  bool reconfigure_ = false;
  bool frc_pending_ = false;
  uint32_t measure_start_ms_ = 0;
  // 측정 시작 뒤 유효한 CO2 값 개수. kWarmReads개째부터 화면·API에 냄 (REQ-SEN-16, DEC-SEN-10)
  uint8_t reads_since_start_ = 0;
  static const uint8_t kWarmReads = 2;  // 첫 값 약 30초(§3.9 p.15) + 한 주기 ≈ 응답 시간 τ63 60 s (Table 1 p.3)
  uint32_t last_data_ms_ = 0;
  FrcResult frc_;
  // 빠른 복구
  bool quickLate(uint32_t now) const;
  uint32_t quick_restarts_ = 0;
  uint32_t last_quick_ms_ = 0;
  bool quick_restart_ = false;  // 지금 초기화 순서가 빠른 재시작 (kStarted에서 값·상태·예열 유지)
  bool quick_waiting_ = false;  // 빠른 재시작 뒤 아직 값 없음 (기한을 넘기면 Error)
  bool quick_on_ = true;  // 빠른 복구 켬 (setQuickRecover)
  bool held_ = false;
  uint32_t hold_ms_ = 0;
  bool pause_req_ = false, resume_req_ = false;
};

}  // namespace sensors
