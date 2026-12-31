// 범위 검사·되돌리기 (test_main.cpp에서 나눔, 리팩토링 4단계)
#include "settings_fixture.h"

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
  c.ui.fan_clean_days = -1;
  c.ui.menu_timeout_s = 125;     // 10초 단위 아님 (B1)
  TEST_ASSERT_TRUE(sanitize(&c));
  TEST_ASSERT_EQUAL(30, c.ui.menu_timeout_s);
  TEST_ASSERT_EQUAL(23 * 60, c.ui.sleep_start_min);
  TEST_ASSERT_EQUAL(7 * 60, c.ui.sleep_end_min);
  TEST_ASSERT_EQUAL(10, c.ui.sleep_brightness_pct);
  TEST_ASSERT_EQUAL(540, c.tz_offset_min);
  TEST_ASSERT_EQUAL(7, c.ui.fan_clean_days);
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

// 보정 오프셋 범위: 끝값은 그대로, 밖이면 그 필드만 0. API 키 = 필드 이름
void test_offset_ranges() {
  Config c;
  c.v5_offset_mv = -500;
  c.v33_offset_mv = 500;
  c.sht45_temp_offset_c = 10.0f;
  c.scd41_temp_offset_c = -10.0f;
  c.sht45_rh_offset = 20.0f;
  c.sen68_rh_offset = -20.0f;
  c.co2_offset_ppm = 500;
  c.pm_offset_ugm3 = -50.0f;
  c.hcho_offset_ppb = 100;
  c.co_offset_ppm = -10.0f;
  TEST_ASSERT_FALSE(sanitize(&c));
  c.v5_offset_mv = 501;
  c.v33_offset_mv = -501;
  c.sht45_temp_offset_c = 10.5f;
  c.scd41_rh_offset = NAN;
  c.co2_offset_ppm = -501;
  c.pm_offset_ugm3 = 50.5f;
  c.hcho_offset_ppb = 101;
  c.co_offset_ppm = 11.0f;
  TEST_ASSERT_TRUE(sanitize(&c));
  TEST_ASSERT_EQUAL(0, c.v5_offset_mv);
  TEST_ASSERT_EQUAL(0, c.v33_offset_mv);
  TEST_ASSERT_EQUAL_FLOAT(0, c.sht45_temp_offset_c);
  TEST_ASSERT_EQUAL_FLOAT(-10.0f, c.scd41_temp_offset_c);
  TEST_ASSERT_EQUAL_FLOAT(0, c.scd41_rh_offset);
  TEST_ASSERT_EQUAL_FLOAT(-20.0f, c.sen68_rh_offset);
  TEST_ASSERT_EQUAL(0, c.co2_offset_ppm);
  TEST_ASSERT_EQUAL_FLOAT(0, c.pm_offset_ugm3);
  TEST_ASSERT_EQUAL(0, c.hcho_offset_ppb);
  TEST_ASSERT_EQUAL_FLOAT(0, c.co_offset_ppm);
  for (const char* k : {"v5_offset_mv", "v33_offset_mv", "sht45_temp_offset_c", "scd41_temp_offset_c", "sht45_rh_offset",
                        "sen68_rh_offset", "scd41_rh_offset", "co2_offset_ppm", "pm_offset_ugm3", "hcho_offset_ppb",
                        "co_offset_ppm"})
    TEST_ASSERT_NOT_NULL(findField(k));
}

// 측정 설정 (0.4.2): 목록 밖·범위 밖 → 기본, 3.3V 아래 ≥ 위 → 둘 다 기본, 화면 칩 확인 상태 0~2
void test_runtime_settings_sanitize() {
  Config c;
  TEST_ASSERT_FALSE(sanitize(&c));
  TEST_ASSERT_EQUAL(100, c.volt_sample_ms);
  TEST_ASSERT_EQUAL(4600, c.v5_low_mv);
  TEST_ASSERT_EQUAL(3200, c.v33_low_mv);
  TEST_ASSERT_EQUAL(3400, c.v33_high_mv);
  TEST_ASSERT_EQUAL(2, c.sht45_period_s);
  TEST_ASSERT_EQUAL(60, c.i2c_patrol_s);
  TEST_ASSERT_EQUAL(500, c.i2c_patrol_fast_ms);
  TEST_ASSERT_TRUE(c.scd41_recover);
  TEST_ASSERT_EQUAL(kTftAuto, c.tft_panel);
  TEST_ASSERT_EQUAL(kTftAuto, c.tft_invert);
  for (int v : {100, 200, 500, 1000}) {
    c.volt_sample_ms = v;
    TEST_ASSERT_FALSE(sanitize(&c));
  }
  for (int v : {0, 50, 150, 300, 2000, -100}) {
    c.volt_sample_ms = v;
    TEST_ASSERT_TRUE(sanitize(&c));
    TEST_ASSERT_EQUAL(100, c.volt_sample_ms);
  }
  c.sht45_period_s = 3;
  c.i2c_patrol_s = 61;
  c.i2c_patrol_fast_ms = 100;
  c.v5_low_mv = 3990;
  c.tft_panel = 3;
  c.tft_invert = -1;
  c.tft_try = 7;
  c.tft_prev_panel = 9;
  TEST_ASSERT_TRUE(sanitize(&c));
  TEST_ASSERT_EQUAL(2, c.sht45_period_s);
  TEST_ASSERT_EQUAL(60, c.i2c_patrol_s);
  TEST_ASSERT_EQUAL(500, c.i2c_patrol_fast_ms);
  TEST_ASSERT_EQUAL(4600, c.v5_low_mv);
  TEST_ASSERT_EQUAL(kTftAuto, c.tft_panel);
  TEST_ASSERT_EQUAL(kTftAuto, c.tft_invert);
  TEST_ASSERT_EQUAL(0, c.tft_try);
  TEST_ASSERT_EQUAL(kTftAuto, c.tft_prev_panel);
  // 경계: 5V 4000·5000, 3.3V 3000~3300 / 3300~3600 (같으면 안 됨)
  c.v5_low_mv = 4000;
  c.v33_low_mv = 3290;
  c.v33_high_mv = 3300;
  TEST_ASSERT_FALSE(sanitize(&c));
  c.v5_low_mv = 5000;
  c.v33_low_mv = 3300;
  c.v33_high_mv = 3300;  // 같음 → 둘 다 기본
  TEST_ASSERT_TRUE(sanitize(&c));
  TEST_ASSERT_EQUAL(5000, c.v5_low_mv);
  TEST_ASSERT_EQUAL(3200, c.v33_low_mv);
  TEST_ASSERT_EQUAL(3400, c.v33_high_mv);
  c.v33_high_mv = 3605;
  TEST_ASSERT_TRUE(sanitize(&c));
  TEST_ASSERT_EQUAL(3400, c.v33_high_mv);
  // 이상한 저장값이 있는 blob도 읽으면 기본으로
  Config bad = c;
  bad.sht45_period_s = 4;
  bad.volt_sample_ms = 333;
  uint8_t buf[kMaxBlob];
  const size_t n = serialize(bad, buf, sizeof buf);
  Config d;
  TEST_ASSERT_TRUE(deserialize(buf, n, &d));
  TEST_ASSERT_EQUAL(2, d.sht45_period_s);
  TEST_ASSERT_EQUAL(100, d.volt_sample_ms);
  // API 키: 확인 상태·되돌릴 값은 없음
  TEST_ASSERT_NOT_NULL(findField("volt_sample_ms"));
  TEST_ASSERT_NOT_NULL(findField("tft_panel"));
  TEST_ASSERT_NULL(findField("tft_try"));
  TEST_ASSERT_NULL(findField("tft_prev_panel"));
  TEST_ASSERT_EQUAL(kRemoteUnset, Config().remote_mode);  // 원격 제어 기본 안 정함 (일반 빌드 = 금지)
  TEST_ASSERT_FALSE(remoteAllowed(Config()));
  TEST_ASSERT_NOT_NULL(findField("remote_mode"));
  TEST_ASSERT_NULL(findField("remote_allowed"));
}

// 저장·읽기 (모두 사용 = 0 포함), 모르는 비트는 버림, API 키 없음
void test_ignore_mask_sanitize_and_roundtrip() {
  for (int m = 0; m <= 0xFF; ++m) {
    Config c;
    c.ui.ignore_mask = static_cast<uint8_t>(m);
    TEST_ASSERT_EQUAL(m > ui::kIgnoreAll, sanitize(&c));
    uint8_t buf[kMaxBlob];
    const size_t n = serialize(c, buf, sizeof buf);
    Config d;
    TEST_ASSERT_TRUE(deserialize(buf, n, &d));
    TEST_ASSERT_EQUAL_HEX8(m & ui::kIgnoreAll, d.ui.ignore_mask);
  }
  for (size_t i = 0; i < kFieldCount; ++i)
    if (kFields[i].key != nullptr) TEST_ASSERT_TRUE(strstr(kFields[i].key, "ignore") == nullptr);
}

// I2C 속도: 25·50·100과 0(빌드 기본)만. 목록 밖 → 0
void test_i2c_khz_sanitize_and_roundtrip() {
  for (uint8_t k : {0, 25, 50, 100}) {
    Config c;
    c.ui.i2c_khz = k;
    TEST_ASSERT_FALSE(sanitize(&c));
    uint8_t buf[kMaxBlob];
    const size_t n = serialize(c, buf, sizeof buf);
    Config d;
    TEST_ASSERT_TRUE(deserialize(buf, n, &d));
    TEST_ASSERT_EQUAL_UINT8(k, d.ui.i2c_khz);
  }
  for (uint8_t k : {1, 10, 75, 200, 255}) {
    Config c;
    c.ui.i2c_khz = k;
    TEST_ASSERT_TRUE(sanitize(&c));
    TEST_ASSERT_EQUAL_UINT8(0, c.ui.i2c_khz);
  }
  // API 키 없음 (메뉴에서만 바꿈). i2c_patrol_*은 0.4.2 측정 설정 (API에 있음)
  for (size_t i = 0; i < kFieldCount; ++i)
    if (kFields[i].key != nullptr) TEST_ASSERT_TRUE(strstr(kFields[i].key, "khz") == nullptr);
}

// 범위 밖 저장값 → 자동
void test_temp_source_mode_sanitize() {
  Config c;
  c.ui.temp_source_mode = 9;
  TEST_ASSERT_TRUE(sanitize(&c));
  TEST_ASSERT_EQUAL(ui::kTempAuto, c.ui.temp_source_mode);
  c.ui.temp_source_mode = ui::kTempScd41;
  TEST_ASSERT_FALSE(sanitize(&c));
  TEST_ASSERT_EQUAL(ui::kTempScd41, c.ui.temp_source_mode);
}
