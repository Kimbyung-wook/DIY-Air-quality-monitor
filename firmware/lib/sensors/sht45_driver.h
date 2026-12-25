// SHT45 (I2C 0x44) 드라이버: 기준 온습도
//
// 출처: SHT4x 데이터시트 v7.3 (2026-06). 1바이트 명령 (§4.5 Table 8), 시간은 Table 5 최대값보다 조금 길게
//   0x94 soft reset (tSR 최대 1ms → 2ms 대기)
//   0x89 read serial number → 2워드 + 각 CRC (§4.7). 처리 시간은 데이터시트에 없음 → 2ms 대기,
//     아직 바쁘면 센서가 read 헤더에 NACK (§4.1) → failInit 재시도
//   0xFD 고정밀 측정 (tMEAS,h 최대 8.3ms → 10ms 대기) → [T hi, lo, CRC, RH hi, lo, CRC] (§4.3)
//   T = −45 + 175·raw/65535 °C, RH = −6 + 125·raw/65535 %RH, 0~100으로 자르기 권장 (§4.6)
//   CRC-8 다항식 0x31, 초기값 0xFF (§4.4, Sensirion 공통). 클록 스트레칭 없음 (§4.1)
//   히터 명령은 쓰지 않음 (자체 발열로 기준 온도가 틀어짐)
#pragma once

#include "driver_base.h"

namespace sensors {

class Sht45Driver : public DriverBase {
 public:
  static const uint8_t kAddr = 0x44;
  static const uint32_t kPollMs = 2000;
  // 보낸 명령의 응답을 기다리는 중이 아님 (측정 중이면 false: 측정 중 NACK이 정상이라 주기 점검을 미룸)
  bool quiet() const { return step_ == kIdle || step_ == kReset; }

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
