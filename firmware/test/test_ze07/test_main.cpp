// ZE07-CO 파서 단위 테스트 (native): pio test -e native
#include <unity.h>

#include <vector>

#include "ze07.h"

using ze07::Parser;
using ze07::Reading;

namespace {

// 체크섬까지 계산한 주동 업로드 프레임을 만든다.
std::vector<uint8_t> makeFrame(uint16_t conc_raw, uint16_t full_raw = 5000, uint8_t decimals = 1,
                               uint8_t gas = ze07::kGasCO) {
  std::vector<uint8_t> f = {0xFF,
                            gas,
                            0x03,
                            decimals,
                            static_cast<uint8_t>(conc_raw >> 8),
                            static_cast<uint8_t>(conc_raw & 0xFF),
                            static_cast<uint8_t>(full_raw >> 8),
                            static_cast<uint8_t>(full_raw & 0xFF),
                            0x00};
  uint8_t sum = 0;
  for (size_t i = 1; i <= 7; ++i) sum = static_cast<uint8_t>(sum + f[i]);
  f[8] = static_cast<uint8_t>(-sum);
  return f;
}

// 바이트를 모두 넣고, 완성된 측정값을 순서대로 모은다.
std::vector<Reading> feedAll(Parser& p, const std::vector<uint8_t>& bytes) {
  std::vector<Reading> got;
  for (uint8_t b : bytes) {
    Reading r;
    if (p.feed(b, &r)) got.push_back(r);
  }
  return got;
}

std::vector<uint8_t> concat(std::vector<uint8_t> a, const std::vector<uint8_t>& b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

}  // namespace

void setUp() {}
void tearDown() {}

// --- checksum / decodeFrame ----------------------------------------------

void test_checksum_matches_hand_calculation() {
  // 04+03+01+00+25+13+88 = 0xC8 → 2의 보수 0x38
  const uint8_t f[9] = {0xFF, 0x04, 0x03, 0x01, 0x00, 0x25, 0x13, 0x88, 0x38};
  TEST_ASSERT_EQUAL_HEX8(0x38, ze07::checksum(f));
}

void test_decode_valid_frame() {
  const uint8_t f[9] = {0xFF, 0x04, 0x03, 0x01, 0x00, 0x25, 0x13, 0x88, 0x38};
  Reading r;
  TEST_ASSERT_TRUE(ze07::decodeFrame(f, &r));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.7f, r.ppm);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 500.0f, r.full_scale_ppm);
}

void test_decode_zero_and_full_scale() {
  Reading r;
  TEST_ASSERT_TRUE(ze07::decodeFrame(makeFrame(0).data(), &r));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, r.ppm);
  TEST_ASSERT_TRUE(ze07::decodeFrame(makeFrame(5000).data(), &r));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 500.0f, r.ppm);
}

void test_decode_uses_decimal_byte() {
  Reading r;
  TEST_ASSERT_TRUE(ze07::decodeFrame(makeFrame(42, 500, 0).data(), &r));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 42.0f, r.ppm);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 500.0f, r.full_scale_ppm);
  TEST_ASSERT_TRUE(ze07::decodeFrame(makeFrame(1234, 50000, 2).data(), &r));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 12.34f, r.ppm);
}

void test_decode_rejects_bad_checksum() {
  std::vector<uint8_t> f = makeFrame(37);
  f[8] ^= 0x01;
  Reading r = {-1.0f, -1.0f};
  TEST_ASSERT_FALSE(ze07::decodeFrame(f.data(), &r));
  TEST_ASSERT_EQUAL_FLOAT(-1.0f, r.ppm);  // 실패하면 out을 건드리지 않음
}

void test_decode_rejects_wrong_start_gas_or_decimals() {
  Reading r;
  std::vector<uint8_t> bad_start = makeFrame(37);
  bad_start[0] = 0xFE;
  TEST_ASSERT_FALSE(ze07::decodeFrame(bad_start.data(), &r));
  TEST_ASSERT_FALSE(ze07::decodeFrame(makeFrame(37, 5000, 1, 0x17).data(), &r));  // 다른 가스 (HCHO 등)
  TEST_ASSERT_FALSE(ze07::decodeFrame(makeFrame(37, 5000, 4).data(), &r));        // 소수점 4자리 이상
}

// --- Parser (스트리밍) -----------------------------------------------------

void test_parser_reports_only_on_last_byte() {
  Parser p;
  std::vector<uint8_t> f = makeFrame(37);
  Reading r;
  for (size_t i = 0; i + 1 < f.size(); ++i) TEST_ASSERT_FALSE(p.feed(f[i], &r));
  TEST_ASSERT_TRUE(p.feed(f.back(), &r));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.7f, r.ppm);
  TEST_ASSERT_EQUAL_UINT32(1, p.frameCount());
  TEST_ASSERT_EQUAL_UINT32(0, p.errorCount());
}

void test_parser_accepts_null_out() {
  Parser p;
  bool done = false;
  for (uint8_t b : makeFrame(10)) done = p.feed(b, nullptr);
  TEST_ASSERT_TRUE(done);
  TEST_ASSERT_EQUAL_UINT32(1, p.frameCount());
}

void test_parser_skips_leading_garbage() {
  Parser p;
  std::vector<Reading> got = feedAll(p, concat({0x12, 0x00, 0x86, 0x04}, makeFrame(150)));
  TEST_ASSERT_EQUAL(1, got.size());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 15.0f, got[0].ppm);
  TEST_ASSERT_EQUAL_UINT32(0, p.errorCount());  // 시작 바이트 전 잡음은 오류로 세지 않음
}

void test_parser_handles_0xff_inside_data() {
  // 농도 Low 바이트가 0xFF (0x00FF = 25.5ppm)
  Parser p;
  std::vector<Reading> got = feedAll(p, makeFrame(0x00FF));
  TEST_ASSERT_EQUAL(1, got.size());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 25.5f, got[0].ppm);
}

void test_parser_resyncs_after_stray_0xff() {
  // 프레임 바로 앞에 떠도는 0xFF 하나
  Parser p;
  std::vector<Reading> got = feedAll(p, concat({0xFF}, makeFrame(37)));
  TEST_ASSERT_EQUAL(1, got.size());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.7f, got[0].ppm);
}

void test_parser_recovers_after_corrupted_frame() {
  std::vector<uint8_t> bad = makeFrame(99);
  bad[5] ^= 0x40;  // 전송 중 비트 깨짐
  Parser p;
  std::vector<Reading> got = feedAll(p, concat(bad, makeFrame(12)));
  TEST_ASSERT_EQUAL(1, got.size());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.2f, got[0].ppm);
  TEST_ASSERT_EQUAL_UINT32(1, p.errorCount());
}

void test_parser_recovers_from_truncated_frame() {
  // 앞 프레임이 5바이트에서 끊기고 바로 다음 프레임이 시작됨
  std::vector<uint8_t> partial = makeFrame(77);
  partial.resize(5);
  Parser p;
  std::vector<Reading> got = feedAll(p, concat(partial, makeFrame(3)));
  TEST_ASSERT_EQUAL(1, got.size());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.3f, got[0].ppm);
}

void test_parser_back_to_back_frames() {
  Parser p;
  std::vector<uint8_t> stream = concat(concat(makeFrame(4), makeFrame(5)), makeFrame(6));
  std::vector<Reading> got = feedAll(p, stream);
  TEST_ASSERT_EQUAL(3, got.size());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.4f, got[0].ppm);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.6f, got[2].ppm);
  TEST_ASSERT_EQUAL_UINT32(3, p.frameCount());
}

void test_parser_reset_drops_partial_frame() {
  Parser p;
  std::vector<uint8_t> f = makeFrame(37);
  for (size_t i = 0; i < 4; ++i) p.feed(f[i], nullptr);
  p.reset();
  std::vector<Reading> got = feedAll(p, makeFrame(8));
  TEST_ASSERT_EQUAL(1, got.size());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.8f, got[0].ppm);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_checksum_matches_hand_calculation);
  RUN_TEST(test_decode_valid_frame);
  RUN_TEST(test_decode_zero_and_full_scale);
  RUN_TEST(test_decode_uses_decimal_byte);
  RUN_TEST(test_decode_rejects_bad_checksum);
  RUN_TEST(test_decode_rejects_wrong_start_gas_or_decimals);
  RUN_TEST(test_parser_reports_only_on_last_byte);
  RUN_TEST(test_parser_accepts_null_out);
  RUN_TEST(test_parser_skips_leading_garbage);
  RUN_TEST(test_parser_handles_0xff_inside_data);
  RUN_TEST(test_parser_resyncs_after_stray_0xff);
  RUN_TEST(test_parser_recovers_after_corrupted_frame);
  RUN_TEST(test_parser_recovers_from_truncated_frame);
  RUN_TEST(test_parser_back_to_back_frames);
  RUN_TEST(test_parser_reset_drops_partial_frame);
  return UNITY_END();
}
