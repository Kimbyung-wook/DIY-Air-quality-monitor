// 센서 드라이버가 쓰는 전송 인터페이스 (하드웨어 무관).
// - 보드: src/sensors/arduino_bus.h (Wire, HardwareSerial/SoftwareSerial)
// - native 테스트: lib/sensors/fake_bus.h (명령 기록, 응답 스크립트, NACK·CRC 오류 주입)
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace sensors {

// I2C 버스 속도 (SEN68·SCD41·SHT45 공용). 화면의 I2C 스캔 표시도 이 값을 씀
constexpr uint32_t kI2cHz = 100000;

class I2cBus {
 public:
  virtual ~I2cBus() {}
  // 주소 + data 쓰기 + STOP. 모든 바이트가 ACK면 true. len 0 = 주소만 보내기(ping)
  virtual bool write(uint8_t addr, const uint8_t* data, size_t len) = 0;
  // len 바이트 읽기. 장치가 NACK하거나 len보다 적게 오면 false
  virtual bool read(uint8_t addr, uint8_t* data, size_t len) = 0;
  // 장치가 SDA를 붙잡았을 때 SCL 9펄스 + STOP. 지원하지 않으면 false
  virtual bool recover() { return false; }
};

// UART 수신 (ZE07-CO). 막지 않음
class ByteStream {
 public:
  virtual ~ByteStream() {}
  virtual int read() = 0;  // 받은 바이트, 없으면 -1
};

}  // namespace sensors
