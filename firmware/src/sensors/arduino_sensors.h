// lib/sensors 인터페이스의 Arduino 어댑터 (메인 펌웨어, bring-up, NodeMCU 공용)
//
// 메인 펌웨어 (NodeMCU-32S, DEC-HW-14):
//   #include "sensors/arduino_sensors.h"
//   sensors::HubConfig cfg;  cfg.altitude_m = ...;  cfg.sen68_temp_offset_c = ...;   // NVS 값
//   sensors::SensorHub& hub = sensors::setupSensors(cfg);   // Wire kI2cHz (PIN_I2C_SDA·SCL), Serial1 9600 수신 전용 (RX16)
//   loop(): hub.poll(millis());  hub.readings() ...
//
// NodeMCU (ESP8266): ZE07은 SoftwareSerial → setupSensors(cfg, &swserial)
#pragma once

#include <Arduino.h>
#include <Wire.h>

#include "bus.h"
#include "sensor_hub.h"

namespace sensors {

// TwoWire 위의 I2cBus. recover()는 SCL 9펄스 + STOP 후 Wire를 다시 시작
class WireBus : public I2cBus {
 public:
  WireBus(TwoWire& wire, int sda, int scl) : wire_(wire), sda_(sda), scl_(scl) {}
  void begin(uint32_t hz = kI2cHz);
  bool write(uint8_t addr, const uint8_t* data, size_t len) override;
  bool read(uint8_t addr, uint8_t* data, size_t len) override;
  bool recover() override;
  bool readLines(bool* sda_high, bool* scl_high) override;
  // 속도 바꾸기 (메뉴, 사용자 2026-12-26). 드라이버 호출 밖(loop)에서만 부를 것 → 진행 중인 전송 없음.
  // 버스 복구(recover)·Wire 다시 시작도 이 값으로
  void setHz(uint32_t hz);
  uint32_t hz() const { return hz_; }

 private:
  TwoWire& wire_;
  int sda_, scl_;
  uint32_t hz_ = kI2cHz;
};

// Stream(HardwareSerial, SoftwareSerial) 위의 ByteStream
class StreamPort : public ByteStream {
 public:
  explicit StreamPort(Stream& s) : s_(s) {}
  int read() override { return s_.available() > 0 ? s_.read() : -1; }

 private:
  Stream& s_;
};

// 버스·UART를 시작하고 SensorHub를 만들어 begin()까지 부름 (한 번만 부를 것).
// ze07이 nullptr이면 ESP32는 Serial1을 9600bps, RX PIN_ZE07_RX, TX 없음(수신 전용, DEC-HW-09)으로 시작해 씀.
// ESP8266은 ze07이 없으면 ZE07 없이(Missing).
SensorHub& setupSensors(const HubConfig& cfg = HubConfig(), Stream* ze07 = nullptr, uint32_t i2c_hz = kI2cHz);
// 지금 I2C 속도 (setupSensors 전이면 kI2cHz)·바꾸기 (메뉴 I2C 상태/설정). 같은 값이면 아무것도 안 함
uint32_t i2cHz();
void setI2cHz(uint32_t hz);

}  // namespace sensors
