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

bool parseSen68(const uint8_t* buf, Sen68Values* out) {
  uint16_t w[9];
  if (!i2c_check::sensirionWords(buf, 9, w)) return false;
  out->pm1 = u16(w[0], 10.0f);
  out->pm25 = u16(w[1], 10.0f);
  out->pm4 = u16(w[2], 10.0f);
  out->pm10 = u16(w[3], 10.0f);
  out->rh = i16(w[4], 100.0f);
  out->temp_c = i16(w[5], 200.0f);
  out->voc_index = i16(w[6], 10.0f);
  out->nox_index = i16(w[7], 10.0f);
  out->hcho_ppb = u16(w[8], 10.0f);
  return true;
}

bool parseScd4x(const uint8_t* buf, Scd4xValues* out) {
  uint16_t w[3];
  if (!i2c_check::sensirionWords(buf, 3, w)) return false;
  out->co2_ppm = w[0];
  out->temp_c = -45.0f + 175.0f * static_cast<float>(w[1]) / 65535.0f;
  out->rh = 100.0f * static_cast<float>(w[2]) / 65535.0f;
  return true;
}

bool sen6xDataReady(const uint8_t* buf3, bool* ready) {
  uint16_t w;
  if (!i2c_check::sensirionWords(buf3, 1, &w)) return false;
  *ready = (w & 0x00FF) != 0;
  return true;
}

bool scd4xDataReady(const uint8_t* buf3, bool* ready) {
  uint16_t w;
  if (!i2c_check::sensirionWords(buf3, 1, &w)) return false;
  *ready = (w & 0x07FF) != 0;
  return true;
}

}  // namespace sensirion_data
