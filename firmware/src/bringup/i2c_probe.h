// I2C 버스 점검·주소 스캔·장치 식별 (읽기 전용). 시리얼 스캐너(i2c_scan.cpp)와
// 화면 테스트(tft_touch_test.cpp)가 같이 쓴다.
#pragma once

#include <Arduino.h>

#include "bus.h"  // sensors::kI2cHz (AQ_I2C_HZ)

namespace probe {

constexpr int kMaxFound = 16;
constexpr int kIdLines = 2;
constexpr int kIdLen = 48;

struct DeviceReport {
  uint8_t addr;
  const char* name;
  const char* note;              // 안 보일 때 확인할 것
  bool found;
  bool warn;                     // 찾았지만 ID가 이상함 (CRC 오류, SCD41 아님 등)
  char id[kIdLines][kIdLen];     // 식별 결과 (빈 문자열이면 없음)
};

struct ScanReport {
  bool sda_high, scl_high;  // 내부 풀다운을 걸고 읽은 값 (외부 풀업 있으면 HIGH)
  bool recovered;           // SDA 붙잡힘을 9펄스로 풀었음
  bool bus_ok;              // 스캔까지 진행했음
  uint8_t found[kMaxFound];
  int n_found;
  int n_expected_ok;
  DeviceReport dev[5];      // docs/spec/design.md DES-HW-04 순서 (0x10, 0x36, 0x44, 0x62, 0x6B)
  int n_dev;
  uint32_t took_ms;
};

// 버스 점검 → 스캔 → 기대 장치 식별. log가 있으면 같은 내용을 텍스트로 출력.
// 보정·설정 저장 같은 쓰기 명령은 보내지 않는다. SCD41은 시리얼을 읽으려고 stop_periodic_measurement만 보냄.
void run(ScanReport* out, Print* log, uint32_t i2c_hz = sensors::kI2cHz);

// 예상 밖 주소 설명 (모르면 "예상 밖 장치")
const char* describe(uint8_t addr);

}  // namespace probe
