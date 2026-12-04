// 공용 도구 crc32·epochValid (native): pio test -e native -f test_util
#include <unity.h>

#include <cstring>

#include "aq_util.h"

void setUp() {}
void tearDown() {}

void test_crc32_known_vectors() {
  const char* s = "123456789";
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926u, util::crc32(reinterpret_cast<const uint8_t*>(s), strlen(s)));
  TEST_ASSERT_EQUAL_HEX32(0x00000000u, util::crc32(nullptr, 0));
  const uint8_t a = 'a';
  TEST_ASSERT_EQUAL_HEX32(0xE8B7BE43u, util::crc32(&a, 1));
}

void test_crc32_detects_single_bit_flip() {
  uint8_t b[64];
  for (int i = 0; i < 64; ++i) b[i] = static_cast<uint8_t>(i * 7);
  const uint32_t c0 = util::crc32(b, sizeof b);
  b[33] ^= 0x10;
  TEST_ASSERT_NOT_EQUAL(c0, util::crc32(b, sizeof b));
}

void test_epoch_valid_boundary() {
  TEST_ASSERT_FALSE(util::epochValid(0));
  TEST_ASSERT_FALSE(util::epochValid(1704067199u));  // 2023-12-31 23:59:59 UTC
  TEST_ASSERT_TRUE(util::epochValid(1704067200u));   // 2024-01-01 00:00:00 UTC
  TEST_ASSERT_TRUE(util::epochValid(0xFFFFFFFFu));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_crc32_known_vectors);
  RUN_TEST(test_crc32_detects_single_bit_flip);
  RUN_TEST(test_epoch_valid_boundary);
  return UNITY_END();
}
