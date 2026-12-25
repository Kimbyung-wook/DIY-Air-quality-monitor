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
// persist_settings(EEPROM)는 쓰지 않음: 고도·ASC 켜기는 부팅 때마다 다시 보냄.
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
  bool quiet() const { return step_ == kIdle || step_ == kStop; }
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

  FrcRequest forceRecalibration(uint16_t ref_ppm, uint32_t now);
  const FrcResult& frcResult() const { return frc_; }
  uint32_t measuringSinceMs() const { return measure_start_ms_; }
  bool measuring() const { return step_ >= kIdle && step_ <= kMeasureRead; }

 private:
  enum Step : uint8_t {
    kStop, kAltitude, kAsc, kSerial, kSerialRead, kVariant, kVariantRead, kStart, kStarted,
    kIdle, kReadyRead, kMeasure, kMeasureRead,
    kFrcStop, kFrcCmd, kFrcRead
  };
  void clearValues() override;
  void restart() override { step_ = kStop; }
  void measureFail(uint32_t now, Xfer x);
  uint32_t intervalMs() const { return low_power_ ? 30000 : 5000; }

  I2cBus& bus_;
  Readings& out_;
  Step step_ = kStop;
  bool low_power_ = true;
  uint16_t altitude_m_ = 0;
  bool reconfigure_ = false;
  bool frc_pending_ = false;
  uint32_t measure_start_ms_ = 0;
  // 측정 시작 뒤 유효한 CO2 값 개수. kWarmReads개째부터 화면·API에 냄 (REQ-SEN-16, DEC-SEN-10)
  uint8_t reads_since_start_ = 0;
  static const uint8_t kWarmReads = 2;  // 첫 값 약 30초(§3.9 p.15) + 한 주기 ≈ 응답 시간 τ63 60 s (Table 1 p.3)
  uint32_t last_data_ms_ = 0;
  FrcResult frc_;
};

}  // namespace sensors
