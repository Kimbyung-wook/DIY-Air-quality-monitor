// SHT45 (I2C 0x44) 드라이버: 기준 온습도
//
// 명령 (SHT4x 데이터시트, 1바이트 명령. 대기 시간은 데이터시트 표 값보다 조금 길게 — 데이터시트 확인 필요)
//   0x94 soft reset (최대 1ms → 2ms 대기)
//   0x89 read serial number → 6바이트 (2워드 + CRC) (→ 2ms 대기)
//   0xFD 고정밀 측정 (최대 8.3ms → 10ms 대기) → [T hi, lo, CRC, RH hi, lo, CRC]
//   T = −45 + 175·raw/65535 °C, RH = −6 + 125·raw/65535 %RH (0~100으로 자름)
#pragma once

#include "driver_base.h"

namespace sensors {

class Sht45Driver : public DriverBase {
 public:
  static const uint8_t kAddr = 0x44;
  static const uint32_t kPollMs = 2000;

  Sht45Driver(I2cBus& bus, Readings& out) : bus_(bus), out_(out) {}

  void begin(uint32_t now);
  void poll(uint32_t now);

  static float tempC(uint16_t raw) { return -45.0f + 175.0f * static_cast<float>(raw) / 65535.0f; }
  static float rhPct(uint16_t raw);

 private:
  enum Step : uint8_t { kReset, kSerial, kSerialRead, kIdle, kMeasureRead };
  void clearValues() override;
  void restart() override { step_ = kReset; }
  bool sendByte(uint8_t cmd);
  void measureFail(uint32_t now, Xfer x);

  I2cBus& bus_;
  Readings& out_;
  Step step_ = kReset;
};

}  // namespace sensors
