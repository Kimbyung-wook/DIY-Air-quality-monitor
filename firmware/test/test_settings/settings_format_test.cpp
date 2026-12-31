// 직렬화·깨진 값·쓰기 지연 (test_main.cpp에서 나눔, 리팩토링 4단계)
#include "settings_fixture.h"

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
  TEST_ASSERT_EQUAL(14, c.ui.fan_clean_days);
  TEST_ASSERT_EQUAL(120, c.ui.menu_timeout_s);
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
  TEST_ASSERT_EQUAL(30, c.ui.menu_timeout_s);    // 0.2.x 저장값 (메인 복귀 없음) → 기본 30 (B1)
  TEST_ASSERT_FALSE(c.ui.sleep_enabled);         // 예전 형식(취침 필드 없음)은 기본값
  TEST_ASSERT_EQUAL(540, c.tz_offset_min);
  TEST_ASSERT_EQUAL(7, c.ui.fan_clean_days);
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
