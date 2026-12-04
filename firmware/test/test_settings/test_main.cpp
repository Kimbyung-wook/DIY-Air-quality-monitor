// 설정 직렬화·범위 검사·쓰기 지연 (native): pio test -e native -f test_settings
#include <unity.h>

#include <cmath>
#include <cstring>

#include "config.h"
#include "graph_history.h"

using namespace cfg;

void setUp() {}
void tearDown() {}

namespace {

Config sample() {
  Config c;
  c.ui.always_on = true;
  c.ui.brightness_pct = 80;
  c.ui.screen_timeout_s = 120;
  c.ui.altitude_m = 150;
  c.ui.thr[ui::kCo2] = ui::Threshold{ui::Cond::Over, {900, 0}, {1500, 0}};
  c.sen68_temp_offset_c = -1.5f;
  strcpy(c.hub_host, "192.168.0.10");
  c.hub_port = 39500;
  strcpy(c.token, "0123456789abcdef0123456789abcdef");
  strcpy(c.wifi_ssid, "home-2.4G");
  strcpy(c.wifi_pass, "password123");
  c.v5_scale = 1.02f;
  c.ui.sleep_enabled = true;
  c.ui.sleep_start_min = 22 * 60 + 30;
  c.ui.sleep_end_min = 6 * 60 + 50;
  c.ui.sleep_brightness_pct = 15;
  c.tz_offset_min = -300;  // 음수도 저장 (UTC-5)
  c.fan_clean_days = 14;
  c.ui.main_layout = ui::kLayoutSelect;
  c.ui.main_rows[0] = ui::kPm1;
  c.ui.main_rows[3] = ui::kPm1;  // 같은 항목 두 줄도 허용
  return c;
}

}  // namespace

void test_roundtrip_keeps_every_field() {
  uint8_t buf[kMaxBlob];
  const size_t n = serialize(sample(), buf, sizeof buf);
  TEST_ASSERT_TRUE(n > 0 && n < kMaxBlob);
  Config c;
  TEST_ASSERT_TRUE(deserialize(buf, n, &c));
  TEST_ASSERT_TRUE(c.ui.always_on);
  TEST_ASSERT_EQUAL(80, c.ui.brightness_pct);
  TEST_ASSERT_EQUAL(120, c.ui.screen_timeout_s);
  TEST_ASSERT_EQUAL(150, c.ui.altitude_m);
  TEST_ASSERT_EQUAL_FLOAT(900, c.ui.thr[ui::kCo2].warn[0]);
  TEST_ASSERT_EQUAL_FLOAT(1500, c.ui.thr[ui::kCo2].danger[0]);
  TEST_ASSERT_TRUE(ui::sameThreshold(c.ui.thr[ui::kTemp], ui::defaultThreshold(ui::kTemp)));
  TEST_ASSERT_EQUAL_FLOAT(-1.5f, c.sen68_temp_offset_c);
  TEST_ASSERT_EQUAL_STRING("192.168.0.10", c.hub_host);
  TEST_ASSERT_EQUAL(39500, c.hub_port);
  TEST_ASSERT_EQUAL_STRING("0123456789abcdef0123456789abcdef", c.token);
  TEST_ASSERT_EQUAL_STRING("home-2.4G", c.wifi_ssid);
  TEST_ASSERT_EQUAL_STRING("password123", c.wifi_pass);
  TEST_ASSERT_EQUAL_FLOAT(1.02f, c.v5_scale);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, c.v33_scale);
  TEST_ASSERT_TRUE(c.ui.sleep_enabled);
  TEST_ASSERT_EQUAL(22 * 60 + 30, c.ui.sleep_start_min);
  TEST_ASSERT_EQUAL(6 * 60 + 50, c.ui.sleep_end_min);
  TEST_ASSERT_EQUAL(15, c.ui.sleep_brightness_pct);
  TEST_ASSERT_EQUAL(-300, c.tz_offset_min);
  TEST_ASSERT_EQUAL(14, c.fan_clean_days);
  TEST_ASSERT_EQUAL(ui::kLayoutSelect, c.ui.main_layout);
  const uint8_t rows[4] = {ui::kPm1, ui::kPm25, ui::kVoc, ui::kPm1};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(rows, c.ui.main_rows, 4);
}

void test_corrupt_blob_gives_defaults() {
  uint8_t buf[kMaxBlob];
  const size_t n = serialize(sample(), buf, sizeof buf);
  buf[20] ^= 0x40;  // CRC가 깨짐
  Config c;
  TEST_ASSERT_FALSE(deserialize(buf, n, &c));
  TEST_ASSERT_EQUAL(60, c.ui.brightness_pct);
  TEST_ASSERT_EQUAL_STRING("", c.token);
  TEST_ASSERT_FALSE(deserialize(buf, 5, &c));
  TEST_ASSERT_FALSE(deserialize(nullptr, 0, &c));
  buf[0] = 'X';
  TEST_ASSERT_FALSE(deserialize(buf, n, &c));
}

void test_unknown_tag_is_skipped_missing_tag_is_default() {
  // 직접 만든 본문: 모르는 태그 0x7F(2바이트) + 밝기 90
  uint8_t b[64] = {'A', 'Q', 'C', 'F', kFormatVersion + 1, 0, 0};
  const uint8_t body[] = {0x7F, 2, 0xAA, 0xBB, 2, 2, 90, 0};
  memcpy(b + 7, body, sizeof body);
  b[5] = sizeof body;
  const size_t n = 7 + sizeof body;
  const uint32_t crc = hist::crc32(b, n);
  for (int i = 0; i < 4; ++i) b[n + i] = static_cast<uint8_t>(crc >> (8 * i));
  Config c;
  TEST_ASSERT_TRUE(deserialize(b, n + 4, &c));
  TEST_ASSERT_EQUAL(90, c.ui.brightness_pct);
  TEST_ASSERT_EQUAL(30, c.ui.screen_timeout_s);  // 없는 태그는 기본값
  TEST_ASSERT_FALSE(c.ui.sleep_enabled);         // 예전 형식(취침 필드 없음)은 기본값
  TEST_ASSERT_EQUAL(540, c.tz_offset_min);
  TEST_ASSERT_EQUAL(7, c.fan_clean_days);
  TEST_ASSERT_EQUAL(10, c.ui.sleep_brightness_pct);
  // 메인 화면 구성 없는 예전 형식 → 전체, 줄 기본 CO2·PM2.5·VOC·HCHO (REQ-UI-41)
  TEST_ASSERT_EQUAL(ui::kLayoutAll, c.ui.main_layout);
  const uint8_t rows[4] = {ui::kCo2, ui::kPm25, ui::kVoc, ui::kHcho};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(rows, c.ui.main_rows, 4);
}

// CRC는 맞지만 마지막 TLV 길이가 본문을 넘는 blob: 거부하고, 앞 태그(밝기 90)가 반쯤 들어가지 않고 전부 기본값
void test_bad_tlv_length_gives_defaults() {
  uint8_t b[64] = {'A', 'Q', 'C', 'F', kFormatVersion, 0, 0};
  const uint8_t body[] = {2, 2, 90, 0, 3, 40, 1, 2};  // 밝기 90, 다음 태그(유지 시간)가 길이 40이라 넘침
  memcpy(b + 7, body, sizeof body);
  b[5] = sizeof body;
  const size_t n = 7 + sizeof body;
  const uint32_t crc = hist::crc32(b, n);
  for (int i = 0; i < 4; ++i) b[n + i] = static_cast<uint8_t>(crc >> (8 * i));
  Config c;
  c.ui.brightness_pct = 33;  // 호출 전 값도 남으면 안 됨
  TEST_ASSERT_FALSE(deserialize(b, n + 4, &c));
  TEST_ASSERT_EQUAL(60, c.ui.brightness_pct);
  TEST_ASSERT_EQUAL(30, c.ui.screen_timeout_s);
}

// 메인 화면 구성 범위 검사 (REQ-UI-41, DEC-UI-32): 모드 0/1, 줄은 PM1~HCHO만, 틀린 줄만 기본값
void test_main_layout_sanitize() {
  Config c;
  TEST_ASSERT_FALSE(sanitize(&c));
  c.ui.main_layout = 2;
  c.ui.main_rows[0] = ui::kTemp;   // 온도·습도는 1행 고정이라 줄에 못 씀
  c.ui.main_rows[1] = ui::kRh;
  c.ui.main_rows[2] = ui::kNox;    // 맞는 값은 그대로
  c.ui.main_rows[3] = 200;
  TEST_ASSERT_TRUE(sanitize(&c));
  TEST_ASSERT_EQUAL(ui::kLayoutAll, c.ui.main_layout);
  TEST_ASSERT_EQUAL(ui::kCo2, c.ui.main_rows[0]);
  TEST_ASSERT_EQUAL(ui::kPm25, c.ui.main_rows[1]);
  TEST_ASSERT_EQUAL(ui::kNox, c.ui.main_rows[2]);
  TEST_ASSERT_EQUAL(ui::kHcho, c.ui.main_rows[3]);
  // 저장본에 틀린 값이 있어도 읽을 때 고침
  c.ui.main_layout = ui::kLayoutSelect;
  c.ui.main_rows[1] = ui::kItemCount;
  uint8_t buf[kMaxBlob];
  const size_t n = serialize(c, buf, sizeof buf);
  Config r;
  TEST_ASSERT_TRUE(deserialize(buf, n, &r));
  TEST_ASSERT_EQUAL(ui::kLayoutSelect, r.ui.main_layout);
  TEST_ASSERT_EQUAL(ui::kPm25, r.ui.main_rows[1]);
  TEST_ASSERT_EQUAL(ui::kNox, r.ui.main_rows[2]);
}

void test_out_of_range_fields_fall_back_one_by_one() {
  Config c = sample();
  c.ui.brightness_pct = 55;     // 10 단위 아님
  c.ui.screen_timeout_s = 5000;
  c.ui.thr[ui::kPm25] = ui::Threshold{ui::Cond::Over, {80, 0}, {60, 0}};  // 위험이 경고보다 느슨
  c.sen68_temp_offset_c = NAN;
  strcpy(c.hub_host, "300.1.1.1");
  strcpy(c.token, "XYZ");
  c.v33_scale = 2.0f;
  c.ui.sleep_start_min = 1445;   // 하루 넘음
  c.ui.sleep_end_min = 425;      // 10분 단위 아님
  c.ui.sleep_brightness_pct = 3;
  c.tz_offset_min = 545;         // 15분 단위 아님
  c.fan_clean_days = 0;
  TEST_ASSERT_TRUE(sanitize(&c));
  TEST_ASSERT_EQUAL(23 * 60, c.ui.sleep_start_min);
  TEST_ASSERT_EQUAL(7 * 60, c.ui.sleep_end_min);
  TEST_ASSERT_EQUAL(10, c.ui.sleep_brightness_pct);
  TEST_ASSERT_EQUAL(540, c.tz_offset_min);
  TEST_ASSERT_EQUAL(7, c.fan_clean_days);
  TEST_ASSERT_EQUAL(60, c.ui.brightness_pct);
  TEST_ASSERT_EQUAL(30, c.ui.screen_timeout_s);
  TEST_ASSERT_TRUE(ui::sameThreshold(c.ui.thr[ui::kPm25], ui::defaultThreshold(ui::kPm25)));
  TEST_ASSERT_EQUAL_FLOAT(0, c.sen68_temp_offset_c);
  TEST_ASSERT_EQUAL_STRING("", c.hub_host);
  TEST_ASSERT_EQUAL(0, c.hub_port);
  TEST_ASSERT_EQUAL_STRING("", c.token);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, c.v33_scale);
  TEST_ASSERT_EQUAL(150, c.ui.altitude_m);  // 맞는 값은 그대로
  TEST_ASSERT_EQUAL_STRING("home-2.4G", c.wifi_ssid);
  TEST_ASSERT_FALSE(sanitize(&c));          // 두 번째는 고칠 것 없음
}

void test_validators() {
  TEST_ASSERT_TRUE(isIpv4("192.168.0.10"));
  TEST_ASSERT_TRUE(isIpv4("0.0.0.0"));
  TEST_ASSERT_FALSE(isIpv4("192.168.0"));
  TEST_ASSERT_FALSE(isIpv4("192.168.0.256"));
  TEST_ASSERT_FALSE(isIpv4("1.2.3.4.5"));
  TEST_ASSERT_FALSE(isIpv4("a.b.c.d"));
  TEST_ASSERT_FALSE(isIpv4("1..2.3"));
  TEST_ASSERT_FALSE(isIpv4(""));
  TEST_ASSERT_TRUE(isToken("0123456789abcdef0123456789abcdef"));
  TEST_ASSERT_FALSE(isToken("0123456789ABCDEF0123456789abcdef"));
  TEST_ASSERT_FALSE(isToken("0123"));
  TEST_ASSERT_TRUE(validSsid("a"));
  TEST_ASSERT_FALSE(validSsid(""));
  TEST_ASSERT_FALSE(validSsid("123456789012345678901234567890123"));
  TEST_ASSERT_TRUE(validPass(""));
  TEST_ASSERT_FALSE(validPass("short"));
  TEST_ASSERT_TRUE(validPass("12345678"));
}

void test_buffer_too_small() {
  uint8_t buf[40];
  TEST_ASSERT_EQUAL(0, serialize(sample(), buf, sizeof buf));
}

void test_save_waits_for_quiet_and_min_interval() {
  SaveScheduler s;
  TEST_ASSERT_FALSE(s.due(0));
  s.markDirty(1000);
  TEST_ASSERT_FALSE(s.due(3999));  // 3초 조용해야
  TEST_ASSERT_TRUE(s.due(4000));
  s.saved(4000);
  TEST_ASSERT_FALSE(s.due(5000));
  s.markDirty(5000);
  TEST_ASSERT_FALSE(s.due(9000));   // 조용하지만 마지막 저장 후 30초 안
  TEST_ASSERT_TRUE(s.due(34000));
  s.markDirty(34000);               // −/+를 계속 누르면 미룸
  TEST_ASSERT_FALSE(s.due(36000));
  s.markDirty(36000);
  s.requestFlush();                 // 토큰·허브 주소: 바로
  TEST_ASSERT_TRUE(s.due(36000));
  s.saved(36000);
  TEST_ASSERT_FALSE(s.dirty());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_roundtrip_keeps_every_field);
  RUN_TEST(test_corrupt_blob_gives_defaults);
  RUN_TEST(test_bad_tlv_length_gives_defaults);
  RUN_TEST(test_unknown_tag_is_skipped_missing_tag_is_default);
  RUN_TEST(test_out_of_range_fields_fall_back_one_by_one);
  RUN_TEST(test_main_layout_sanitize);
  RUN_TEST(test_validators);
  RUN_TEST(test_buffer_too_small);
  RUN_TEST(test_save_waits_for_quiet_and_min_interval);
  return UNITY_END();
}
