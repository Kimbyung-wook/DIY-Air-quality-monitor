// I2C 스캔·식별용 하드웨어 무관 도우미 (native 단위 테스트: test/test_i2c_check)
//
// - 이 프로젝트의 I2C 주소 표 (docs/spec/design.md DES-HW-04)
// - Sensirion CRC-8 (SEN68, SCD41, SHT45 공통: 다항식 0x31, 초기값 0xFF, 2바이트마다 CRC 1바이트)
// - 응답 해석: SCD4x 변종, Sensirion 제품명 문자열, VEML7700 ID, MAX17048 버전·전압
//   (VEML7700·MAX17048은 2026-12-02 제외된 옛 설계 부품. 지금 장치는 0x44·0x62·0x6B만)
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace i2c_check {

struct ExpectedDevice {
  uint8_t addr;
  const char* name;
  const char* note;  // 안 보일 때 확인할 것
};

// 0x44 SHT45, 0x62 SCD41, 0x6B SEN68 (옛 설계 0x10·0x36은 추측 목록으로 옮김)
const ExpectedDevice* expectedDevices(size_t* count);
// 주소 표에 있으면 이름, 없으면 nullptr
const char* expectedName(uint8_t addr);
// 표에는 없지만 흔히 보이는 주소에 대한 짐작 (예: 0x45 = SHT4x 주소 B형). 모르면 nullptr
const char* guessUnexpected(uint8_t addr);

// --- Sensirion -----------------------------------------------------------

uint8_t sensirionCrc8(const uint8_t* data, size_t len);

// [w0_hi, w0_lo, crc, w1_hi, w1_lo, crc, ...] 를 words개 해석. CRC가 하나라도 틀리면 false
bool sensirionWords(const uint8_t* buf, size_t words, uint16_t* out);

// SCD4x get_sensor_variant(0x202F) 응답 워드 → "SCD40" / "SCD41" / "SCD43" / nullptr(모름)
const char* scd4xVariantName(uint16_t word);

// SCD4x 시리얼 넘버 3워드 → 48비트 값
uint64_t scd4xSerial(const uint16_t words[3]);

// Sensirion 문자열 응답 (SEN6x 제품명·시리얼): 워드마다 글자 2개, '\0'에서 끝.
// out에 최대 out_len-1 글자를 담는다. CRC가 틀리면 false
bool sensirionString(const uint8_t* buf, size_t words, char* out, size_t out_len);

// --- 기타 ------------------------------------------------------------------

// VEML7700 ID 레지스터(0x07) 2바이트 (LSB 먼저). 하위 바이트가 0x81이면 VEML7700
bool veml7700IdOk(uint8_t lsb, uint8_t msb);

// MAX17048 VERSION 레지스터(0x08, MSB 먼저). 0x001x 이면 MAX1704x 계열
bool max17048VersionOk(uint16_t version);
// MAX17048 VCELL 레지스터(0x02) → 셀 전압 V (78.125µV/LSB)
float max17048Volts(uint16_t vcell);

}  // namespace i2c_check
