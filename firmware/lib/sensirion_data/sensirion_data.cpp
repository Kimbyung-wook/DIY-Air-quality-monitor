#include "sensirion_data.h"

#include <math.h>

#include "i2c_check.h"

namespace sensirion_data {

namespace {

float u16(uint16_t w, float scale) { return w == 0xFFFF ? NAN : static_cast<float>(w) / scale; }

float i16(uint16_t w, float scale) {
  return w == 0x7FFF ? NAN : static_cast<float>(static_cast<int16_t>(w)) / scale;
}

}  // namespace

Sen68Values sen68FromWords(const uint16_t* w) {
  Sen68Values v;
  v.pm1 = u16(w[0], 10.0f);
  v.pm25 = u16(w[1], 10.0f);
  v.pm4 = u16(w[2], 10.0f);
  v.pm10 = u16(w[3], 10.0f);
  v.rh = i16(w[4], 100.0f);
  v.temp_c = i16(w[5], 200.0f);
  v.voc_index = i16(w[6], 10.0f);
  v.nox_index = i16(w[7], 10.0f);
  v.hcho_ppb = u16(w[8], 10.0f);
  return v;
}

Scd4xValues scd4xFromWords(const uint16_t* w) {
  Scd4xValues v;
  v.co2_ppm = w[0];
  v.temp_c = -45.0f + 175.0f * static_cast<float>(w[1]) / 65535.0f;
  v.rh = 100.0f * static_cast<float>(w[2]) / 65535.0f;
  return v;
}

bool parseSen68(const uint8_t* buf, Sen68Values* out) {
  uint16_t w[kSen68Words];
  if (!i2c_check::sensirionWords(buf, kSen68Words, w)) return false;
  *out = sen68FromWords(w);
  return true;
}

bool parseScd4x(const uint8_t* buf, Scd4xValues* out) {
  uint16_t w[kScd4xWords];
  if (!i2c_check::sensirionWords(buf, kScd4xWords, w)) return false;
  *out = scd4xFromWords(w);
  return true;
}

bool sen6xDataReady(const uint8_t* buf3, bool* ready) {
  uint16_t w;
  if (!i2c_check::sensirionWords(buf3, 1, &w)) return false;
  *ready = sen6xReady(w);
  return true;
}

bool scd4xDataReady(const uint8_t* buf3, bool* ready) {
  uint16_t w;
  if (!i2c_check::sensirionWords(buf3, 1, &w)) return false;
  *ready = scd4xReady(w);
  return true;
}

bool vocStateMean(const uint8_t state[8], float* mean, float* stddev) {
  auto fix1616 = [](const uint8_t* b) {
    const int32_t v = static_cast<int32_t>((static_cast<uint32_t>(b[0]) << 24) | (static_cast<uint32_t>(b[1]) << 16) |
                                           (static_cast<uint32_t>(b[2]) << 8) | b[3]);
    return static_cast<float>(v) / 65536.0f;
  };
  const float m = fix1616(state) + kVocSrawMinimum;
  const float s = fix1616(state + 4);
  if (!(m >= 0.0f && m <= 65535.0f)) return false;
  if (mean) *mean = m;
  if (stddev) *stddev = s;
  return true;
}

}  // namespace sensirion_data
