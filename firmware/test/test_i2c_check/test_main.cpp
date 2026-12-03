// I2C 스캔·식별 도우미 단위 테스트 (native): pio test -e native
#include <unity.h>

#include <cstring>

#include "i2c_check.h"

using namespace i2c_check;

void setUp() {}
void tearDown() {}

void test_expected_table_matches_claude_md() {
  size_t n = 0;
  const ExpectedDevice* d = expectedDevices(&n);
  TEST_ASSERT_EQUAL(5, n);
  const uint8_t addrs[] = {0x10, 0x36, 0x44, 0x62, 0x6B};
  for (size_t i = 0; i < n; ++i) {
    TEST_ASSERT_EQUAL_HEX8(addrs[i], d[i].addr);
    TEST_ASSERT_NOT_NULL(d[i].note);
  }
  TEST_ASSERT_EQUAL_STRING("SEN68", expectedName(0x6B));
  TEST_ASSERT_EQUAL_STRING("SCD41", expectedName(0x62));
  TEST_ASSERT_NULL(expectedName(0x45));
}

void test_guess_unexpected() {
  TEST_ASSERT_NOT_NULL(guessUnexpected(0x45));  // SHT4x 주소 B형
  TEST_ASSERT_NOT_NULL(guessUnexpected(0x69));  // SEN5x
  TEST_ASSERT_NULL(guessUnexpected(0x6B));      // 표에 있는 주소는 짐작 대상 아님
}

// 데이터시트 예: 0xBEEF → CRC 0x92
void test_crc8_datasheet_vector() {
  const uint8_t d[] = {0xBE, 0xEF};
  TEST_ASSERT_EQUAL_HEX8(0x92, sensirionCrc8(d, 2));
}

void test_words_ok_and_crc_fail() {
  const uint8_t buf[] = {0xBE, 0xEF, 0x92, 0x00, 0x00, 0x81};
  uint16_t w[2] = {0, 0};
  TEST_ASSERT_TRUE(sensirionWords(buf, 2, w));
  TEST_ASSERT_EQUAL_HEX16(0xBEEF, w[0]);
  TEST_ASSERT_EQUAL_HEX16(0x0000, w[1]);
  uint8_t bad[6];
  memcpy(bad, buf, 6);
  bad[5] ^= 1;
  TEST_ASSERT_FALSE(sensirionWords(bad, 2, w));
}

void test_crc_of_zero_word() {
  const uint8_t z[] = {0x00, 0x00};
  TEST_ASSERT_EQUAL_HEX8(0x81, sensirionCrc8(z, 2));
}

void test_scd4x_variant() {
  TEST_ASSERT_EQUAL_STRING("SCD40", scd4xVariantName(0x0440));
  TEST_ASSERT_EQUAL_STRING("SCD41", scd4xVariantName(0x1440));
  TEST_ASSERT_EQUAL_STRING("SCD43", scd4xVariantName(0x5440));
  TEST_ASSERT_NULL(scd4xVariantName(0x3000));
}

void test_scd4x_serial() {
  const uint16_t w[3] = {0xF896, 0x9F07, 0x3BB1};
  TEST_ASSERT_TRUE(scd4xSerial(w) == 0xF8969F073BB1ull);
}

void test_sensirion_string() {
  // "SEN68" + '\0' → 워드 'SE' 'N6' '8\0'
  uint8_t buf[9];
  const char s[] = {'S', 'E', 'N', '6', '8', 0};
  for (int i = 0; i < 3; ++i) {
    buf[i * 3] = s[i * 2];
    buf[i * 3 + 1] = s[i * 2 + 1];
    buf[i * 3 + 2] = sensirionCrc8(&buf[i * 3], 2);
  }
  char out[16];
  TEST_ASSERT_TRUE(sensirionString(buf, 3, out, sizeof out));
  TEST_ASSERT_EQUAL_STRING("SEN68", out);
  char tiny[4];
  TEST_ASSERT_TRUE(sensirionString(buf, 3, tiny, sizeof tiny));
  TEST_ASSERT_EQUAL_STRING("SEN", tiny);
  buf[2] ^= 0xFF;
  TEST_ASSERT_FALSE(sensirionString(buf, 3, out, sizeof out));
}

void test_veml7700_id() {
  TEST_ASSERT_TRUE(veml7700IdOk(0x81, 0xC4));
  TEST_ASSERT_TRUE(veml7700IdOk(0x81, 0xD4));  // 상위 바이트는 슬레이브 주소 옵션에 따라 다름
  TEST_ASSERT_FALSE(veml7700IdOk(0x00, 0x00));
}

void test_max17048() {
  TEST_ASSERT_TRUE(max17048VersionOk(0x0011));
  TEST_ASSERT_TRUE(max17048VersionOk(0x0012));
  TEST_ASSERT_FALSE(max17048VersionOk(0xFFFF));
  TEST_ASSERT_FALSE(max17048VersionOk(0x0000));
  // 3.7V = 47360 LSB
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.7f, max17048Volts(47360));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_expected_table_matches_claude_md);
  RUN_TEST(test_guess_unexpected);
  RUN_TEST(test_crc8_datasheet_vector);
  RUN_TEST(test_words_ok_and_crc_fail);
  RUN_TEST(test_crc_of_zero_word);
  RUN_TEST(test_scd4x_variant);
  RUN_TEST(test_scd4x_serial);
  RUN_TEST(test_sensirion_string);
  RUN_TEST(test_veml7700_id);
  RUN_TEST(test_max17048);
  return UNITY_END();
}
