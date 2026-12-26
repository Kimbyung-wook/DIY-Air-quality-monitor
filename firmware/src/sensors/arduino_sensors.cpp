#include "arduino_sensors.h"

#include "pins.h"

#if !defined(ARDUINO_ARCH_ESP8266)
#include <driver/gpio.h>
#endif

namespace sensors {

void WireBus::begin(uint32_t hz) {
  hz_ = hz;
#if defined(ARDUINO_ARCH_ESP8266)
  wire_.begin(sda_, scl_);
  wire_.setClock(hz);
  wire_.setClockStretchLimit(50000);  // µs (SCD41·SEN68 클럭 스트레칭 대비)
#else
  wire_.begin(sda_, scl_, hz);
  wire_.setTimeOut(50);  // ms
#endif
}

void WireBus::setHz(uint32_t hz) {
  if (hz == hz_) return;
  hz_ = hz;
  wire_.setClock(hz);
}

// 주기 I2C 점검 (사용자 2026-12-25): 선 수준을 읽기만. 핀 모드·Wire는 건드리지 않음
// (ESP32: I2C에 붙은 핀도 GPIO 입력 레지스터로 읽힘 → gpio_get_level. digitalRead는 GPIO로 잡힌 핀만 읽음)
// LOW면 최대 2ms 동안 다시 읽음: NACK 직후에는 STOP이 끝나기 전이라 잠깐 LOW로 읽힘 (기기에서 확인 2026-12-25,
// 미연결 0x62 뒤 '붙잡힘' 오판 → 빠른 점검이 안 풀림). 진짜 붙잡힌 선은 2ms 뒤에도 LOW
bool WireBus::readLines(bool* sda_high, bool* scl_high) {
  for (int i = 0;; ++i) {
#if defined(ARDUINO_ARCH_ESP8266)
    *sda_high = digitalRead(sda_) == HIGH;
    *scl_high = digitalRead(scl_) == HIGH;
#else
    *sda_high = gpio_get_level(static_cast<gpio_num_t>(sda_)) != 0;
    *scl_high = gpio_get_level(static_cast<gpio_num_t>(scl_)) != 0;
#endif
    if ((*sda_high && *scl_high) || i >= 20) return true;
    delayMicroseconds(100);
  }
}

bool WireBus::write(uint8_t addr, const uint8_t* data, size_t len) {
  wire_.beginTransmission(addr);
  if (len) wire_.write(data, len);
  return wire_.endTransmission() == 0;
}

bool WireBus::read(uint8_t addr, uint8_t* data, size_t len) {
  if (len == 0 || len > 255) return false;
  const size_t got = wire_.requestFrom(addr, static_cast<uint8_t>(len));
  if (got != len) {
    while (wire_.available()) wire_.read();
    return false;
  }
  for (size_t i = 0; i < len; ++i) data[i] = static_cast<uint8_t>(wire_.read());
  return true;
}

// 장치가 SDA를 LOW로 붙잡고 있을 때: SCL을 최대 9번 흔들어 전송을 끝내게 한 뒤 STOP
// (src/bringup/i2c_probe.cpp의 recoverBus와 같은 방식)
bool WireBus::recover() {
#if !defined(ARDUINO_ARCH_ESP8266)
  wire_.end();
#endif
  pinMode(sda_, INPUT);
  pinMode(scl_, OUTPUT_OPEN_DRAIN);
  for (int i = 0; i < 9 && digitalRead(sda_) == LOW; ++i) {
    digitalWrite(scl_, LOW);
    delayMicroseconds(5);
    digitalWrite(scl_, HIGH);
    delayMicroseconds(5);
  }
  pinMode(sda_, OUTPUT_OPEN_DRAIN);
  digitalWrite(sda_, LOW);
  delayMicroseconds(5);
  digitalWrite(sda_, HIGH);  // SCL HIGH에서 SDA 상승 = STOP
  delayMicroseconds(5);
  pinMode(sda_, INPUT);
  pinMode(scl_, INPUT);
  const bool released = digitalRead(sda_) == HIGH;
  begin(hz_);
  return released;
}

namespace {
WireBus g_bus(Wire, PIN_I2C_SDA, PIN_I2C_SCL);
}  // namespace

uint32_t i2cHz() { return g_bus.hz(); }
void setI2cHz(uint32_t hz) { g_bus.setHz(hz); }

SensorHub& setupSensors(const HubConfig& cfg, Stream* ze07, uint32_t i2c_hz) {
  WireBus& bus = g_bus;
  bus.begin(i2c_hz);
#if !defined(ARDUINO_ARCH_ESP8266)
  if (!ze07) {
    // 수신 전용 (DEC-HW-09). arduino-esp32는 RX·TX가 모두 -1일 때만 기본 핀을 쓰므로 TX -1은 배정 안 함
    Serial1.begin(9600, SERIAL_8N1, PIN_ZE07_RX, -1);
    ze07 = &Serial1;
  }
#endif
  static StreamPort port(*(ze07 ? ze07 : static_cast<Stream*>(&Serial)));
  static SensorHub hub(bus, ze07 ? &port : nullptr, cfg);
  hub.begin(millis());
  return hub;
}

}  // namespace sensors
