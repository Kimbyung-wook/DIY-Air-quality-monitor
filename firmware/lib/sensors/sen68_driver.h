// SEN68 (I2C 0x6B) 드라이버: PM1/2.5/4/10, 온습도, VOC·NOx 지수, HCHO
//
// 명령·대기 시간 출처: Sensirion 공식 python-i2c-sen68 1.5.1 (commands.py, SEN6x 데이터시트에서 생성)
//   get_product_name 0xD014 / get_serial_number 0xD033  20ms, 32바이트 ASCII (16워드)
//   set_temperature_offset_parameters 0x60B2  20ms, [offset int16 /200 °C, slope int16 /10000,
//                                             time_constant uint16 s, slot uint16 0..4], 측정 중에도 가능
//   start_continuous_measurement 0x0021  50ms, 측정 중이면 "효과 없음". 첫 값 약 1.1초 뒤
//   get_data_ready 0x0202  20ms, 1워드 (하위 바이트 = 준비됨)
//   read_measured_values (SEN68) 0x0467  20ms, 9워드 (sensirion_data::parseSen68)
//   read_device_status 0xD206  20ms, uint32 (2워드). 오류 비트는 읽어도 안 지워짐(sticky)
//     bit 4 팬 오류, 6 RH/T 오류, 7 가스(VOC/NOx) 오류, 10 HCHO 오류, 11 PM 오류 → 오류
//     bit 21 팬 속도 경고 → 경고만 (상태는 Ok 유지)
//   NOx 지수: 시작 후 10~11초 0x7FFF / HCHO: 전원 후 첫 측정 시작부터 60초 0xFFFF → Warmup
//
// 측정은 끄지 않는다 (CLAUDE.md: VOC/NOx 알고리즘은 연속 측정 전제). stop_measurement(0x0104)는 보내지 않음.
// 팬 세정: SEN6x에는 자동 세정 주기 설정 명령이 없고 start_fan_cleaning(0x5607)은 대기(idle) 모드에서만
// 동작한다 → 측정을 멈춰야 하므로 팬 세정은 하지 않는다 (2026-12-03 사용자 결정, requirements HW-07).
#pragma once

#include "driver_base.h"

namespace sensors {

class Sen68Driver : public DriverBase {
 public:
  static const uint8_t kAddr = 0x6B;
  static const uint32_t kStatusErrorMask = (1ul << 4) | (1ul << 6) | (1ul << 7) | (1ul << 10) | (1ul << 11);
  static const uint32_t kStatusFanSpeedWarning = 1ul << 21;
  static const uint32_t kPollMs = 1000;        // 측정 읽기 주기 (센서 갱신 1초)
  static const uint32_t kNotReadyMs = 250;     // 준비 안 됐을 때 다시 묻기
  static const uint32_t kDataTimeoutMs = 5000; // 이 시간 동안 새 값 없으면 실패 1회
  static const uint32_t kStatusEveryMs = 10000;
  static const uint32_t kWarmupMaxMs = 120000; // NOx·HCHO가 이때까지 안 나와도 Ok로 (값은 NAN)

  Sen68Driver(I2cBus& bus, Readings& out) : bus_(bus), out_(out) {}

  void begin(uint32_t now);
  void poll(uint32_t now);

  // 온도 오프셋 (°C). 측정 중에도 적용됨. 다음 poll에서 전송
  void setTempOffset(float c);
  float tempOffset() const { return offset_c_; }
  bool fanSpeedWarning() const { return (out_.sen68_status & kStatusFanSpeedWarning) != 0; }

 private:
  enum Step : uint8_t {
    kName, kNameRead, kSerial, kSerialRead, kOffset, kStart, kStarted,
    kIdle, kReadyRead, kValues, kValuesRead, kStatusRead, kOffsetDone
  };
  void clearValues() override;
  void restart() override { step_ = kName; }
  void readValues(uint32_t now);
  void measureFail(uint32_t now, Xfer x);
  bool sendOffset();

  I2cBus& bus_;
  Readings& out_;
  Step step_ = kName;
  float offset_c_ = 0.0f;
  bool offset_pending_ = false;
  uint32_t start_ms_ = 0;      // 측정 시작 명령 시각
  uint32_t last_data_ms_ = 0;  // 마지막 새 값 (또는 시작) 시각
  uint32_t next_status_ms_ = 0;
};

}  // namespace sensors
