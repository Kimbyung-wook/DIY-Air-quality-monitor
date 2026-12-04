// 설정 직렬화·범위 검사·쓰기 지연 (native): pio test -e native -f test_settings
#include <unity.h>

#include <cmath>
#include <cstring>

#include "config.h"
#include "aq_util.h"  // crc32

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

// 모든 필드를 기본값과 다르게 (골든 바이트용, 모두 범위 안이라 sanitize가 고치지 않음)
Config allChanged() {
  Config c;
  c.ui.always_on = true;
  c.ui.brightness_pct = 80;
  c.ui.screen_timeout_s = 120;
  c.ui.altitude_m = 150;
  c.ui.sleep_enabled = true;
  c.ui.sleep_start_min = 22 * 60 + 30;
  c.ui.sleep_end_min = 6 * 60 + 50;
  c.ui.sleep_brightness_pct = 15;
  c.ui.thr[ui::kTemp] = ui::Threshold{ui::Cond::Out, {19, 27}, {15, 33}};
  c.ui.thr[ui::kRh] = ui::Threshold{ui::Cond::In, {35, 65}, {40, 60}};
  c.ui.thr[ui::kPm1] = ui::Threshold{ui::Cond::Over, {40, 0}, {70, 0}};
  c.ui.thr[ui::kCo2] = ui::Threshold{ui::Cond::Over, {900, 0}, {1500, 0}};
  c.ui.thr[ui::kPm25] = ui::Threshold{ui::Cond::Over, {35, 0}, {76, 0}};
  c.ui.thr[ui::kCo] = ui::Threshold{ui::Cond::Over, {9, 0}, {30, 0}};
  c.ui.thr[ui::kPm10] = ui::Threshold{ui::Cond::Over, {80, 0}, {151, 0}};
  c.ui.thr[ui::kVoc] = ui::Threshold{ui::Cond::Under, {100, 0}, {50, 0}};
  c.ui.thr[ui::kNox] = ui::Threshold{ui::Cond::Over, {25, 0}, {155, 0}};
  c.ui.thr[ui::kHcho] = ui::Threshold{ui::Cond::Over, {60.5f, 0}, {100, 0}};
  c.ui.main_layout = ui::kLayoutSelect;
  c.ui.main_rows[0] = ui::kPm1;
  c.ui.main_rows[1] = ui::kCo;
  c.ui.main_rows[2] = ui::kNox;
  c.ui.main_rows[3] = ui::kPm10;
  c.sen68_temp_offset_c = -1.5f;
  strcpy(c.hub_host, "192.168.0.10");
  c.hub_port = 39500;
  strcpy(c.token, "0123456789abcdef0123456789abcdef");
  strcpy(c.wifi_ssid, "home-2.4G");
  strcpy(c.wifi_pass, "password123");
  c.v5_scale = 1.02f;
  c.v33_scale = 0.97f;
  c.tz_offset_min = -300;
  c.fan_clean_days = 14;
  return c;
}

// 골든 바이트 (REQ-DATA-06 설정 유지: 저장 형식 고정). 리팩토링 B 시점(커밋 8afae10)의 serialize 결과를 그대로 박음.
// 이 형식은 이미 기기 NVS에 저장돼 있으므로, 여기 바이트가 바뀌면 옛 설정을 못 읽거나 다르게 읽는다.
// 형식을 바꿔야 하면 kFormatVersion을 올리고 옛 바이트를 읽는 시험을 따로 남길 것.
const uint8_t kGoldenDefault[278] = {
    0x41, 0x51, 0x43, 0x46, 0x01, 0x0B, 0x01, 0x01, 0x01, 0x00, 0x02, 0x02, 0x3C, 0x00, 0x03, 0x02,
    0x1E, 0x00, 0x04, 0x02, 0x00, 0x00, 0x05, 0x04, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0x08, 0x02,
    0x00, 0x00, 0x09, 0x00, 0x0A, 0x00, 0x0B, 0x00, 0x0C, 0x04, 0x00, 0x00, 0x80, 0x3F, 0x0D, 0x04,
    0x00, 0x00, 0x80, 0x3F, 0x0E, 0x01, 0x00, 0x0F, 0x02, 0x64, 0x05, 0x10, 0x02, 0xA4, 0x01, 0x11,
    0x02, 0x0A, 0x00, 0x12, 0x02, 0x1C, 0x02, 0x13, 0x02, 0x07, 0x00, 0x14, 0x01, 0x00, 0x15, 0x04,
    0x03, 0x04, 0x07, 0x09, 0x20, 0x11, 0x03, 0x00, 0x00, 0x90, 0x41, 0x00, 0x00, 0xE0, 0x41, 0x00,
    0x00, 0x80, 0x41, 0x00, 0x00, 0x00, 0x42, 0x21, 0x11, 0x03, 0x00, 0x00, 0xF0, 0x41, 0x00, 0x00,
    0x8C, 0x42, 0x00, 0x00, 0xA0, 0x41, 0x00, 0x00, 0xA0, 0x42, 0x22, 0x11, 0x00, 0x00, 0x00, 0x48,
    0x42, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x96, 0x42, 0x00, 0x00, 0x00, 0x00, 0x23, 0x11, 0x00,
    0x00, 0x00, 0x7A, 0x44, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFA, 0x44, 0x00, 0x00, 0x00, 0x00,
    0x24, 0x11, 0x00, 0x00, 0x00, 0x48, 0x42, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x96, 0x42, 0x00,
    0x00, 0x00, 0x00, 0x25, 0x11, 0x00, 0x00, 0x00, 0x20, 0x41, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xC8, 0x41, 0x00, 0x00, 0x00, 0x00, 0x26, 0x11, 0x00, 0x00, 0x00, 0xC8, 0x42, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x16, 0x43, 0x00, 0x00, 0x00, 0x00, 0x27, 0x11, 0x00, 0x00, 0x00, 0x16, 0x43,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7A, 0x43, 0x00, 0x00, 0x00, 0x00, 0x28, 0x11, 0x00, 0x00,
    0x00, 0xA0, 0x41, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x16, 0x43, 0x00, 0x00, 0x00, 0x00, 0x29,
    0x11, 0x00, 0x00, 0x00, 0xA2, 0x42, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x2B, 0x43, 0x00, 0x00,
    0x00, 0x00, 0x63, 0xE7, 0xD3, 0x75,
};
const uint8_t kGoldenChanged[342] = {
    0x41, 0x51, 0x43, 0x46, 0x01, 0x4B, 0x01, 0x01, 0x01, 0x01, 0x02, 0x02, 0x50, 0x00, 0x03, 0x02,
    0x78, 0x00, 0x04, 0x02, 0x96, 0x00, 0x05, 0x04, 0x00, 0x00, 0xC0, 0xBF, 0x07, 0x0C, 0x31, 0x39,
    0x32, 0x2E, 0x31, 0x36, 0x38, 0x2E, 0x30, 0x2E, 0x31, 0x30, 0x08, 0x02, 0x4C, 0x9A, 0x09, 0x20,
    0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66,
    0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66,
    0x0A, 0x09, 0x68, 0x6F, 0x6D, 0x65, 0x2D, 0x32, 0x2E, 0x34, 0x47, 0x0B, 0x0B, 0x70, 0x61, 0x73,
    0x73, 0x77, 0x6F, 0x72, 0x64, 0x31, 0x32, 0x33, 0x0C, 0x04, 0x5C, 0x8F, 0x82, 0x3F, 0x0D, 0x04,
    0xEC, 0x51, 0x78, 0x3F, 0x0E, 0x01, 0x01, 0x0F, 0x02, 0x46, 0x05, 0x10, 0x02, 0x9A, 0x01, 0x11,
    0x02, 0x0F, 0x00, 0x12, 0x02, 0xD4, 0xFE, 0x13, 0x02, 0x0E, 0x00, 0x14, 0x01, 0x01, 0x15, 0x04,
    0x02, 0x05, 0x08, 0x06, 0x20, 0x11, 0x03, 0x00, 0x00, 0x98, 0x41, 0x00, 0x00, 0xD8, 0x41, 0x00,
    0x00, 0x70, 0x41, 0x00, 0x00, 0x04, 0x42, 0x21, 0x11, 0x02, 0x00, 0x00, 0x0C, 0x42, 0x00, 0x00,
    0x82, 0x42, 0x00, 0x00, 0x20, 0x42, 0x00, 0x00, 0x70, 0x42, 0x22, 0x11, 0x00, 0x00, 0x00, 0x20,
    0x42, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x8C, 0x42, 0x00, 0x00, 0x00, 0x00, 0x23, 0x11, 0x00,
    0x00, 0x00, 0x61, 0x44, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xBB, 0x44, 0x00, 0x00, 0x00, 0x00,
    0x24, 0x11, 0x00, 0x00, 0x00, 0x0C, 0x42, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x98, 0x42, 0x00,
    0x00, 0x00, 0x00, 0x25, 0x11, 0x00, 0x00, 0x00, 0x10, 0x41, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xF0, 0x41, 0x00, 0x00, 0x00, 0x00, 0x26, 0x11, 0x00, 0x00, 0x00, 0xA0, 0x42, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x17, 0x43, 0x00, 0x00, 0x00, 0x00, 0x27, 0x11, 0x01, 0x00, 0x00, 0xC8, 0x42,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x48, 0x42, 0x00, 0x00, 0x00, 0x00, 0x28, 0x11, 0x00, 0x00,
    0x00, 0xC8, 0x41, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1B, 0x43, 0x00, 0x00, 0x00, 0x00, 0x29,
    0x11, 0x00, 0x00, 0x00, 0x72, 0x42, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC8, 0x42, 0x00, 0x00,
    0x00, 0x00, 0x17, 0x80, 0x84, 0xE4,
};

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
  const uint32_t crc = util::crc32(b, n);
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
  const uint32_t crc = util::crc32(b, n);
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

// 기본 Config와 모든 필드를 바꾼 Config의 serialize 결과가 골든 바이트와 같다 (NVS 형식 불변)
void test_serialize_matches_golden_bytes() {
  uint8_t buf[kMaxBlob];
  size_t n = serialize(Config(), buf, sizeof buf);
  TEST_ASSERT_EQUAL(sizeof kGoldenDefault, n);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kGoldenDefault, buf, n);
  n = serialize(allChanged(), buf, sizeof buf);
  TEST_ASSERT_EQUAL(sizeof kGoldenChanged, n);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kGoldenChanged, buf, n);
}

// 골든 바이트(기기에 이미 저장된 형식)를 읽으면 모든 필드가 그대로 나오고, 다시 쓰면 같은 바이트
void test_golden_bytes_deserialize_to_every_field() {
  Config c;
  TEST_ASSERT_TRUE(deserialize(kGoldenChanged, sizeof kGoldenChanged, &c));
  const Config e = allChanged();
  TEST_ASSERT_EQUAL(e.ui.always_on, c.ui.always_on);
  TEST_ASSERT_EQUAL(e.ui.brightness_pct, c.ui.brightness_pct);
  TEST_ASSERT_EQUAL(e.ui.screen_timeout_s, c.ui.screen_timeout_s);
  TEST_ASSERT_EQUAL(e.ui.altitude_m, c.ui.altitude_m);
  TEST_ASSERT_EQUAL(e.ui.sleep_enabled, c.ui.sleep_enabled);
  TEST_ASSERT_EQUAL(e.ui.sleep_start_min, c.ui.sleep_start_min);
  TEST_ASSERT_EQUAL(e.ui.sleep_end_min, c.ui.sleep_end_min);
  TEST_ASSERT_EQUAL(e.ui.sleep_brightness_pct, c.ui.sleep_brightness_pct);
  for (int i = 0; i < ui::kItemCount; ++i) TEST_ASSERT_TRUE(ui::sameThreshold(e.ui.thr[i], c.ui.thr[i]));
  TEST_ASSERT_EQUAL(e.ui.main_layout, c.ui.main_layout);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(e.ui.main_rows, c.ui.main_rows, ui::kMainRows);
  TEST_ASSERT_EQUAL_FLOAT(e.sen68_temp_offset_c, c.sen68_temp_offset_c);
  TEST_ASSERT_EQUAL_STRING(e.hub_host, c.hub_host);
  TEST_ASSERT_EQUAL(e.hub_port, c.hub_port);
  TEST_ASSERT_EQUAL_STRING(e.token, c.token);
  TEST_ASSERT_EQUAL_STRING(e.wifi_ssid, c.wifi_ssid);
  TEST_ASSERT_EQUAL_STRING(e.wifi_pass, c.wifi_pass);
  TEST_ASSERT_EQUAL_FLOAT(e.v5_scale, c.v5_scale);
  TEST_ASSERT_EQUAL_FLOAT(e.v33_scale, c.v33_scale);
  TEST_ASSERT_EQUAL(e.tz_offset_min, c.tz_offset_min);
  TEST_ASSERT_EQUAL(e.fan_clean_days, c.fan_clean_days);
  uint8_t buf[kMaxBlob];
  const size_t n = serialize(c, buf, sizeof buf);
  TEST_ASSERT_EQUAL(sizeof kGoldenChanged, n);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kGoldenChanged, buf, n);
  // 기본값 골든도 기본 Config로 읽힘
  Config d;
  d.ui.brightness_pct = 33;
  TEST_ASSERT_TRUE(deserialize(kGoldenDefault, sizeof kGoldenDefault, &d));
  TEST_ASSERT_EQUAL(Config().ui.brightness_pct, d.ui.brightness_pct);
  TEST_ASSERT_EQUAL_STRING("", d.token);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_serialize_matches_golden_bytes);
  RUN_TEST(test_golden_bytes_deserialize_to_every_field);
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
