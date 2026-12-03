#include "i2c_check.h"

namespace i2c_check {

namespace {

const ExpectedDevice kExpected[] = {
    {0x10, "VEML7700", "조도 센서. STEMMA QT 선, 3.3V 확인"},
    {0x36, "MAX17048", "연료게이지. 배터리 단자에 셀이 연결돼야 응답하는 보드도 있음"},
    {0x44, "SHT45", "0x45로 보이면 주소 B형(SHT45-BD1B). 펌웨어 주소만 바꾸면 됨"},
    {0x62, "SCD41", "전원 3.3~5V, SDA·SCL 뒤바뀜 확인. 응답이 이상하면 가품 의심"},
    {0x6B, "SEN68", "3.3V 전용(5V 금지), VDD 2개·GND 2개 모두 연결, JST-GH 케이블 핀 순서 1:1 확인"},
};
constexpr size_t kExpectedCount = sizeof(kExpected) / sizeof(kExpected[0]);

struct Guess {
  uint8_t addr;
  const char* text;
};

const Guess kGuesses[] = {
    {0x45, "SHT4x 주소 B형일 가능성"},
    {0x46, "SHT4x 주소 C형일 가능성"},
    {0x69, "SEN5x 또는 구형 Sensirion 모듈 주소 (SEN68은 0x6B)"},
    {0x59, "SGP40/SGP41 (VOC 센서) 가능성"},
    {0x5A, "CCS811 가능성 (eCO2 추정 센서 → 이 프로젝트에선 안 씀)"},
    {0x58, "SGP30 가능성 (eCO2 추정 센서)"},
    {0x76, "BME280/BMP280 가능성"},
    {0x77, "BME280/BMP280 가능성"},
    {0x48, "ADS1115 등 ADC 가능성"},
    {0x3C, "SSD1306 OLED 가능성"},
    {0x0B, "배터리 게이지(BQ 계열) 가능성"},
};

}  // namespace

const ExpectedDevice* expectedDevices(size_t* count) {
  if (count) *count = kExpectedCount;
  return kExpected;
}

const char* expectedName(uint8_t addr) {
  for (size_t i = 0; i < kExpectedCount; ++i)
    if (kExpected[i].addr == addr) return kExpected[i].name;
  return nullptr;
}

const char* guessUnexpected(uint8_t addr) {
  if (expectedName(addr)) return nullptr;
  for (const Guess& g : kGuesses)
    if (g.addr == addr) return g.text;
  return nullptr;
}

uint8_t sensirionCrc8(const uint8_t* data, size_t len) {
  uint8_t crc = 0xFF;
  for (size_t i = 0; i < len; ++i) {
    crc ^= data[i];
    for (int b = 0; b < 8; ++b) crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x31) : static_cast<uint8_t>(crc << 1);
  }
  return crc;
}

bool sensirionWords(const uint8_t* buf, size_t words, uint16_t* out) {
  for (size_t i = 0; i < words; ++i) {
    const uint8_t* p = buf + i * 3;
    if (sensirionCrc8(p, 2) != p[2]) return false;
    out[i] = static_cast<uint16_t>((p[0] << 8) | p[1]);
  }
  return true;
}

const char* scd4xVariantName(uint16_t word) {
  switch (word >> 12) {
    case 0x0: return "SCD40";
    case 0x1: return "SCD41";
    case 0x5: return "SCD43";
    default: return nullptr;
  }
}

uint64_t scd4xSerial(const uint16_t words[3]) {
  return (static_cast<uint64_t>(words[0]) << 32) | (static_cast<uint64_t>(words[1]) << 16) | words[2];
}

bool sensirionString(const uint8_t* buf, size_t words, char* out, size_t out_len) {
  if (out_len == 0) return false;
  size_t n = 0;
  bool ended = false;
  for (size_t i = 0; i < words; ++i) {
    const uint8_t* p = buf + i * 3;
    if (sensirionCrc8(p, 2) != p[2]) return false;
    for (int k = 0; k < 2; ++k) {
      if (ended) continue;
      if (p[k] == 0) { ended = true; continue; }
      if (n + 1 < out_len) out[n++] = static_cast<char>(p[k]);
    }
  }
  out[n] = '\0';
  return true;
}

bool veml7700IdOk(uint8_t lsb, uint8_t /*msb*/) { return lsb == 0x81; }

bool max17048VersionOk(uint16_t version) { return (version & 0xFFF0) == 0x0010; }

float max17048Volts(uint16_t vcell) { return static_cast<float>(vcell) * 78.125e-6f; }

}  // namespace i2c_check
