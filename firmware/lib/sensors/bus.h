// 센서 드라이버가 쓰는 전송 인터페이스 (하드웨어 무관).
// - 보드: src/sensors/arduino_bus.h (Wire, HardwareSerial/SoftwareSerial)
// - native 테스트: lib/sensors/fake_bus.h (명령 기록, 응답 스크립트, NACK·CRC 오류 주입)
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace sensors {

// I2C 버스 속도 (SEN68·SCD41·SHT45 공용). 화면의 I2C 스캔 표시도 이 값을 씀.
// 빌드 옵션 -DAQ_I2C_HZ=50000 으로 낮출 수 있음 (2026-12-23 사용자 "통신속도 낮추는 것도 가능하면 해줘":
// 안테나 가까운 선에 Wi-Fi 잡음이 섞여 CRC·NACK 오류. 세 센서 모두 최대 100kHz 표준 모드, 더 느려도 됨)
#ifndef AQ_I2C_HZ
#define AQ_I2C_HZ 100000
#endif
constexpr uint32_t kI2cHz = AQ_I2C_HZ;
static_assert(kI2cHz >= 10000 && kI2cHz <= 100000, "I2C 속도는 10~100kHz (센서 표준 모드)");
// 메뉴에서 고른 속도 (kHz, 사용자 2026-12-26): 25·50·100만. 0·목록 밖 = 빌드 기본 kI2cHz
inline uint32_t i2cHzFor(uint8_t khz) { return (khz == 25 || khz == 50 || khz == 100) ? khz * 1000u : kI2cHz; }

// I2C 선 상태 (2026-12-23 사용자 "선 상태 추가"): Wire를 놓고 내부 풀업·풀다운을 번갈아 걸어 읽은 값으로 가림
//   PulledUp = 풀다운에도 HIGH → 외부 풀업 있음 (센서 보드가 꽂힘, 정상)
//   Floating = 풀업 HIGH·풀다운 LOW → 선이 떠 있음 (아무것도 안 꽂힘·선 끊김)
//   Stuck    = 풀업에도 LOW → GND와 닿음·납땜 브리지·장치가 선을 잡음
enum class LineState : uint8_t { Unknown, PulledUp, Floating, Stuck };
inline LineState classifyLine(bool high_with_pullup, bool high_with_pulldown) {
  if (!high_with_pullup) return LineState::Stuck;
  return high_with_pulldown ? LineState::PulledUp : LineState::Floating;
}

class I2cBus {
 public:
  virtual ~I2cBus() {}
  // 주소 + data 쓰기 + STOP. 모든 바이트가 ACK면 true. len 0 = 주소만 보내기(ping)
  virtual bool write(uint8_t addr, const uint8_t* data, size_t len) = 0;
  // len 바이트 읽기. 장치가 NACK하거나 len보다 적게 오면 false
  virtual bool read(uint8_t addr, uint8_t* data, size_t len) = 0;
  // 장치가 SDA를 붙잡았을 때 SCL 9펄스 + STOP. 지원하지 않으면 false
  virtual bool recover() { return false; }
  // 지금 SDA·SCL 선 수준을 읽기만 (핀 설정·Wire는 그대로). 쉬는 버스는 둘 다 HIGH. 지원하지 않으면 false
  virtual bool readLines(bool* sda_high, bool* scl_high) {
    (void)sda_high;
    (void)scl_high;
    return false;
  }
};

// UART 수신 (ZE07-CO). 막지 않음
class ByteStream {
 public:
  virtual ~ByteStream() {}
  virtual int read() = 0;  // 받은 바이트, 없으면 -1
};

}  // namespace sensors
