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
// 측정은 끄지 않는다 (DEC-SEN-04: VOC/NOx 알고리즘은 연속 측정 전제). stop_measurement(0x0104)는
// 아래 자동 팬 세정 동안에만 보낸다 (DEC-SEN-04의 정해진 예외).
//
// 자동 팬 세정 (REQ-SEN-13, DEC-SEN-07). 주기 판단은 SensorHub의 FanCleanSchedule, 여기는 순서만:
//   stop_measurement 0x0104 → 1400ms (데이터시트 v1.0 2026-10 §4.8.2: 실행 1400ms, 새 측정까지 1400ms 이상)
//   → start_fan_cleaning 0x5607 (idle에서만, 20ms. 팬 최대 속도 10초 뒤 자동 정지, 10초 이상 기다린 뒤 측정 시작 §4.8.23)
//   → kFanCleanWaitMs → start_continuous_measurement 0x0021 → 평소 Warmup 규칙 (NOx 0x7FFF 구간은 전원·리셋 뒤 최대 11초로만 명시, Table 35)
//   그동안 상태 Warmup, 값은 마지막 값 유지 (새로 읽지 않음). 실패는 평소처럼 3번 재시도 → 초기화부터
//   (초기화 순서가 측정을 다시 시작함). VOC 알고리즘 상태는 stop/start 사이에 유지됨 (v1.0 §4.8.28).
//   v1.0 확인(2026-12-03): NOx 알고리즘 상태 유지와 권장 세정 주기는 데이터시트에 문구 없음 → 실물 관찰.
#pragma once

#include "driver_base.h"
#include "sensirion_data.h"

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

  // 자동 팬 세정 시작 (SensorHub가 주기에 맞춰 부름). 측정 중(Ok)이고 단계가 비어 있을 때만 true
  bool startFanCleaning(uint32_t now);
  bool fanCleaning() const { return cleaning_; }
  enum class CleanResult : uint8_t { None, Done, Failed };
  // 세정이 끝났으면 결과 한 번 (읽고 지움)
  CleanResult takeCleanResult() {
    const CleanResult r = clean_result_;
    clean_result_ = CleanResult::None;
    return r;
  }
  static const uint32_t kStopWaitMs = 1400;  // v1.0 §4.8.2
  static const uint32_t kFanCleanWaitMs = 10500;  // 10초 + 여유

 private:
  enum Step : uint8_t {
    kName, kNameRead, kSerial, kSerialRead, kOffset, kStart, kStarted,
    kIdle, kReadyRead, kValues, kValuesRead, kStatusRead, kOffsetDone,
    kCleanStop, kCleanFan, kCleanStart
  };
  void clearValues() override;
  void restart() override;
  void readValues(uint32_t now);
  void apply(const sensirion_data::Sen68Values& v);
  void measureFail(uint32_t now, Xfer x);
  void cleanFail(uint32_t now, Xfer x);
  bool sendOffset();

  I2cBus& bus_;
  Readings& out_;
  Step step_ = kName;
  float offset_c_ = 0.0f;
  bool offset_pending_ = false;
  uint32_t start_ms_ = 0;      // 측정 시작 명령 시각
  uint32_t last_data_ms_ = 0;  // 마지막 새 값 (또는 시작) 시각
  uint32_t next_status_ms_ = 0;
  bool cleaning_ = false;
  CleanResult clean_result_ = CleanResult::None;
};

}  // namespace sensors
