// SEN68·SCD41 응답 해석 테스트 (센서 응답을 흉내 낸 바이트열)
#include <math.h>
#include <unity.h>

#include "i2c_check.h"
#include "sensirion_data.h"

using namespace sensirion_data;

// 워드 배열 → [hi, lo, crc] 반복
static void pack(const uint16_t* w, size_t n, uint8_t* out) {
  for (size_t i = 0; i < n; ++i) {
    out[i * 3] = static_cast<uint8_t>(w[i] >> 8);
    out[i * 3 + 1] = static_cast<uint8_t>(w[i] & 0xFF);
    out[i * 3 + 2] = i2c_check::sensirionCrc8(&out[i * 3], 2);
  }
}

void setUp() {}
void tearDown() {}

void test_sen68_scaling() {
  // PM 3.2 / 5.1 / 6.0 / 6.8, RH 42.30, T 23.41 (4682/200), VOC 102.0, NOx 1.0, HCHO 12.5
  const uint16_t w[9] = {32, 51, 60, 68, 4230, 4682, 1020, 10, 125};
  uint8_t b[kSen68Bytes];
  pack(w, 9, b);
  Sen68Values v;
  TEST_ASSERT_TRUE(parseSen68(b, &v));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.2f, v.pm1);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 5.1f, v.pm25);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 6.0f, v.pm4);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 6.8f, v.pm10);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 42.3f, v.rh);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 23.41f, v.temp_c);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 102.0f, v.voc_index);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, v.nox_index);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 12.5f, v.hcho_ppb);
}

void test_sen68_negative_temperature() {
  const uint16_t w[9] = {0, 0, 0, 0, 0, static_cast<uint16_t>(-1000), 0, 0, 0};  // -5.00°C
  uint8_t b[kSen68Bytes];
  pack(w, 9, b);
  Sen68Values v;
  TEST_ASSERT_TRUE(parseSen68(b, &v));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, -5.0f, v.temp_c);
}

void test_sen68_invalid_values_are_nan() {
  // 시작 직후: NOx 지수·HCHO 없음, PM 없음
  const uint16_t w[9] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0x7FFF, 0x7FFF, 0x7FFF, 0x7FFF, 0xFFFF};
  uint8_t b[kSen68Bytes];
  pack(w, 9, b);
  Sen68Values v;
  TEST_ASSERT_TRUE(parseSen68(b, &v));
  TEST_ASSERT_TRUE(isnan(v.pm1));
  TEST_ASSERT_TRUE(isnan(v.pm10));
  TEST_ASSERT_TRUE(isnan(v.rh));
  TEST_ASSERT_TRUE(isnan(v.temp_c));
  TEST_ASSERT_TRUE(isnan(v.voc_index));
  TEST_ASSERT_TRUE(isnan(v.nox_index));
  TEST_ASSERT_TRUE(isnan(v.hcho_ppb));
}

void test_sen68_crc_error() {
  const uint16_t w[9] = {32, 51, 60, 68, 4230, 4682, 1020, 10, 125};
  uint8_t b[kSen68Bytes];
  pack(w, 9, b);
  b[25] ^= 0x01;  // HCHO 하위 바이트 1비트 오류
  Sen68Values v{};
  v.pm1 = 99.0f;
  TEST_ASSERT_FALSE(parseSen68(b, &v));
  TEST_ASSERT_EQUAL_FLOAT(99.0f, v.pm1);  // 그대로
}

void test_scd4x_datasheet_example() {
  // SCD4x 데이터시트 예: CO2 0x01F4 = 500ppm, T 0x6667 ≈ 25.0°C, RH 0x5EB9 ≈ 37.0%
  const uint16_t w[3] = {0x01F4, 0x6667, 0x5EB9};
  uint8_t b[kScd4xBytes];
  pack(w, 3, b);
  // CRC 자체는 데이터시트 예 (0xBEEF → 0x92)로 확인
  const uint8_t beef[2] = {0xBE, 0xEF};
  TEST_ASSERT_EQUAL_HEX8(0x92, i2c_check::sensirionCrc8(beef, 2));
  Scd4xValues v;
  TEST_ASSERT_TRUE(parseScd4x(b, &v));
  TEST_ASSERT_EQUAL_UINT16(500, v.co2_ppm);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 25.0f, v.temp_c);
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 37.0f, v.rh);
}

void test_scd4x_crc_error() {
  const uint16_t w[3] = {0x01F4, 0x6667, 0x5EB9};
  uint8_t b[kScd4xBytes];
  pack(w, 3, b);
  b[8] ^= 0xFF;
  Scd4xValues v;
  TEST_ASSERT_FALSE(parseScd4x(b, &v));
}

void test_data_ready_flags() {
  uint8_t b[3];
  bool ready = true;
  uint16_t w = 0x0000;
  pack(&w, 1, b);
  TEST_ASSERT_TRUE(sen6xDataReady(b, &ready));
  TEST_ASSERT_FALSE(ready);
  w = 0x0001;
  pack(&w, 1, b);
  TEST_ASSERT_TRUE(sen6xDataReady(b, &ready));
  TEST_ASSERT_TRUE(ready);

  w = 0x8000;  // SCD4x: 상위 비트만 있으면 준비 안 됨
  pack(&w, 1, b);
  TEST_ASSERT_TRUE(scd4xDataReady(b, &ready));
  TEST_ASSERT_FALSE(ready);
  w = 0x8006;
  pack(&w, 1, b);
  TEST_ASSERT_TRUE(scd4xDataReady(b, &ready));
  TEST_ASSERT_TRUE(ready);
  b[2] ^= 1;
  TEST_ASSERT_FALSE(scd4xDataReady(b, &ready));
}

// 워드 해석 함수 (드라이버용, CRC는 readWords가 검사) = 바이트 해석과 같은 결과
void test_words_match_bytes() {
  const uint16_t sw[kSen68Words] = {32, 51, 60, 68, 4230, static_cast<uint16_t>(-1000), 1020, 0x7FFF, 0xFFFF};
  uint8_t sb[kSen68Bytes];
  pack(sw, kSen68Words, sb);
  Sen68Values a;
  TEST_ASSERT_TRUE(parseSen68(sb, &a));
  const Sen68Values b = sen68FromWords(sw);
  TEST_ASSERT_EQUAL_FLOAT(a.pm1, b.pm1);
  TEST_ASSERT_EQUAL_FLOAT(a.pm25, b.pm25);
  TEST_ASSERT_EQUAL_FLOAT(a.pm4, b.pm4);
  TEST_ASSERT_EQUAL_FLOAT(a.pm10, b.pm10);
  TEST_ASSERT_EQUAL_FLOAT(a.rh, b.rh);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, -5.0f, b.temp_c);
  TEST_ASSERT_EQUAL_FLOAT(a.voc_index, b.voc_index);
  TEST_ASSERT_TRUE(isnan(b.nox_index));
  TEST_ASSERT_TRUE(isnan(b.hcho_ppb));

  const uint16_t cw[kScd4xWords] = {0x01F4, 0x6667, 0x5EB9};  // 데이터시트 예: 500ppm, 25°C, 37%RH
  uint8_t cb[kScd4xBytes];
  pack(cw, kScd4xWords, cb);
  Scd4xValues c;
  TEST_ASSERT_TRUE(parseScd4x(cb, &c));
  const Scd4xValues d = scd4xFromWords(cw);
  TEST_ASSERT_EQUAL_UINT16(500, d.co2_ppm);
  TEST_ASSERT_EQUAL_FLOAT(c.temp_c, d.temp_c);
  TEST_ASSERT_EQUAL_FLOAT(c.rh, d.rh);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.0f, d.temp_c);
}

void test_ready_word_masks() {
  TEST_ASSERT_EQUAL_HEX16(0x00FF, kSen6xDataReadyMask);
  TEST_ASSERT_EQUAL_HEX16(0x07FF, kScd4xDataReadyMask);
  TEST_ASSERT_FALSE(sen6xReady(0x0000));
  TEST_ASSERT_FALSE(sen6xReady(0x0100));  // 상위 바이트만: 준비 안 됨
  TEST_ASSERT_TRUE(sen6xReady(0x0001));
  TEST_ASSERT_FALSE(scd4xReady(0x8000));
  TEST_ASSERT_FALSE(scd4xReady(0xF800));  // 하위 11비트 밖
  TEST_ASSERT_TRUE(scd4xReady(0x0400));
  TEST_ASSERT_TRUE(scd4xReady(0x8006));
}

// VOC 알고리즘 상태 → 원시값 이동평균 (사용자 2026-12-25, 형식 추정, PM 실측 예 두 개)
void test_voc_state_mean() {
  using sensirion_data::vocStateMean;
  const uint8_t a[8] = {0x27, 0x67, 0x6f, 0xe0, 0x00, 0x31, 0x04, 0xa3};
  float m = 0, s = 0;
  TEST_ASSERT_TRUE(vocStateMean(a, &m, &s));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 30087.4f, m);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 49.02f, s);
  const uint8_t b[8] = {0x27, 0x36, 0xf3, 0x9f, 0x00, 0x31, 0x01, 0xab};
  TEST_ASSERT_TRUE(vocStateMean(b, &m, &s));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 30038.95f, m);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 49.01f, s);
  const uint8_t zero[8] = {};  // 모두 0 → 평균 20000 (최솟값 그대로)
  TEST_ASSERT_TRUE(vocStateMean(zero, &m, nullptr));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 20000.0f, m);
  const uint8_t neg[8] = {0x80, 0, 0, 0, 0, 0, 0, 0};  // 큰 음수 → 0 아래
  TEST_ASSERT_FALSE(vocStateMean(neg, &m, nullptr));
  const uint8_t big[8] = {0x7f, 0xff, 0, 0, 0, 0, 0, 0};  // 16.16 최대 32767 + 20000 = 52767 (위로는 못 넘음)
  TEST_ASSERT_TRUE(vocStateMean(big, &m, nullptr));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 52767.0f, m);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_sen68_scaling);
  RUN_TEST(test_sen68_negative_temperature);
  RUN_TEST(test_sen68_invalid_values_are_nan);
  RUN_TEST(test_sen68_crc_error);
  RUN_TEST(test_scd4x_datasheet_example);
  RUN_TEST(test_scd4x_crc_error);
  RUN_TEST(test_data_ready_flags);
  RUN_TEST(test_words_match_bytes);
  RUN_TEST(test_ready_word_masks);
  RUN_TEST(test_voc_state_mean);
  return UNITY_END();
}
