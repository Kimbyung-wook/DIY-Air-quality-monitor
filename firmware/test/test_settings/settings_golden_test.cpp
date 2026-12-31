// 저장 형식 골든 바이트·옛 형식 읽기 (test_main.cpp에서 나눔, 리팩토링 4단계)
#include "settings_fixture.h"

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
  TEST_ASSERT_EQUAL(e.ui.fan_clean_days, c.ui.fan_clean_days);
  TEST_ASSERT_EQUAL(e.ui.temp_source_mode, c.ui.temp_source_mode);
  TEST_ASSERT_EQUAL(e.ui.menu_timeout_s, c.ui.menu_timeout_s);
  TEST_ASSERT_FALSE(c.ui.wifi_enabled);
  TEST_ASSERT_FALSE(c.ui.hub_enabled);
  TEST_ASSERT_TRUE(c.ui.scd41_fast);
  TEST_ASSERT_FALSE(c.ui.scd41_asc);
  TEST_ASSERT_EQUAL_UINT8(25, c.ui.i2c_khz);
  TEST_ASSERT_EQUAL_HEX8(e.ui.ignore_mask, c.ui.ignore_mask);
  TEST_ASSERT_EQUAL(e.v5_offset_mv, c.v5_offset_mv);
  TEST_ASSERT_EQUAL(e.v33_offset_mv, c.v33_offset_mv);
  TEST_ASSERT_EQUAL_FLOAT(e.sht45_temp_offset_c, c.sht45_temp_offset_c);
  TEST_ASSERT_EQUAL_FLOAT(e.scd41_temp_offset_c, c.scd41_temp_offset_c);
  TEST_ASSERT_EQUAL_FLOAT(e.sht45_rh_offset, c.sht45_rh_offset);
  TEST_ASSERT_EQUAL_FLOAT(e.sen68_rh_offset, c.sen68_rh_offset);
  TEST_ASSERT_EQUAL_FLOAT(e.scd41_rh_offset, c.scd41_rh_offset);
  TEST_ASSERT_EQUAL(e.co2_offset_ppm, c.co2_offset_ppm);
  TEST_ASSERT_EQUAL_FLOAT(e.pm_offset_ugm3, c.pm_offset_ugm3);
  TEST_ASSERT_EQUAL(e.hcho_offset_ppb, c.hcho_offset_ppb);
  TEST_ASSERT_EQUAL_FLOAT(e.co_offset_ppm, c.co_offset_ppm);
  TEST_ASSERT_EQUAL(e.volt_sample_ms, c.volt_sample_ms);
  TEST_ASSERT_EQUAL(e.v33_high_mv, c.v33_high_mv);
  TEST_ASSERT_EQUAL(e.sht45_period_s, c.sht45_period_s);
  TEST_ASSERT_EQUAL(e.i2c_patrol_fast_ms, c.i2c_patrol_fast_ms);
  TEST_ASSERT_FALSE(c.scd41_recover);
  TEST_ASSERT_EQUAL(e.tft_panel, c.tft_panel);
  TEST_ASSERT_EQUAL(e.tft_try, c.tft_try);
  TEST_ASSERT_EQUAL(e.tft_prev_invert, c.tft_prev_invert);
  TEST_ASSERT_EQUAL(kRemoteAllow, c.remote_mode);
  TEST_ASSERT_TRUE(c.ui.screen_flip);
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

// 태그 26·27이 없는 0.4.0 저장값: 다른 필드는 그대로, SCD41은 30초·자동 보정 켬
void test_v4_golden_bytes_load_with_scd41_defaults() {
  Config c;
  TEST_ASSERT_TRUE(deserialize(kGoldenChangedV4, sizeof kGoldenChangedV4, &c));
  TEST_ASSERT_FALSE(c.ui.scd41_fast);
  TEST_ASSERT_TRUE(c.ui.scd41_asc);
  TEST_ASSERT_EQUAL(allChanged().ui.fan_clean_days, c.ui.fan_clean_days);
  TEST_ASSERT_EQUAL_STRING(allChanged().token, c.token);
}

// 태그 22(온습도 출처)가 없는 옛 저장값(2026-12-05 전 기기 NVS)은 다른 필드는 그대로, 온습도 출처는 '자동'
void test_v1_golden_bytes_load_with_auto_temp_source() {
  Config c;
  c.ui.temp_source_mode = ui::kTempScd41;
  TEST_ASSERT_TRUE(deserialize(kGoldenChangedV1, sizeof kGoldenChangedV1, &c));
  const Config e = allChanged();
  TEST_ASSERT_EQUAL(ui::kTempAuto, c.ui.temp_source_mode);
  TEST_ASSERT_EQUAL(e.ui.fan_clean_days, c.ui.fan_clean_days);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(e.ui.main_rows, c.ui.main_rows, ui::kMainRows);
  TEST_ASSERT_EQUAL_STRING(e.token, c.token);
  // 다시 쓰면 지금 형식 (모드만 자동인 allChanged)
  Config want = e;
  want.ui.scd41_fast = false;  // 옛 저장값에는 없음 → 기본
  want.ui.scd41_asc = true;
  want.ui.i2c_khz = 0;  // 옛 저장값엔 I2C 속도도 없음 (빌드 기본)
  want.ui.ignore_mask = ui::kIgnoreDefault;
  zeroOffsets(&want);  // 0x40~ 보정 오프셋도 없음 (0)
  want.ui.temp_source_mode = ui::kTempAuto;
  want.ui.menu_timeout_s = 30;  // V1에는 메인 복귀도 없음
  want.ui.wifi_enabled = want.ui.hub_enabled = true;  // V1에는 B11 칸도 없음 (켬)
  uint8_t a[kMaxBlob], b[kMaxBlob];
  const size_t na = serialize(c, a, sizeof a), nb = serialize(want, b, sizeof b);
  TEST_ASSERT_EQUAL(nb, na);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(b, a, na);
  Config d;
  TEST_ASSERT_TRUE(deserialize(kGoldenDefaultV1, sizeof kGoldenDefaultV1, &d));
  TEST_ASSERT_EQUAL(ui::kTempAuto, d.ui.temp_source_mode);
}

// 태그 23(메인 복귀 초)이 없는 0.2.x 저장값: 다른 필드는 그대로, 메인 복귀는 기본 30초 (B1)
void test_v2_golden_bytes_load_with_default_menu_timeout() {
  Config c;
  c.ui.menu_timeout_s = 200;
  TEST_ASSERT_TRUE(deserialize(kGoldenChangedV2, sizeof kGoldenChangedV2, &c));
  const Config e = allChanged();
  TEST_ASSERT_EQUAL(30, c.ui.menu_timeout_s);
  TEST_ASSERT_EQUAL(e.ui.temp_source_mode, c.ui.temp_source_mode);
  TEST_ASSERT_EQUAL(e.ui.screen_timeout_s, c.ui.screen_timeout_s);
  TEST_ASSERT_EQUAL_STRING(e.token, c.token);
  Config want = e;
  want.ui.scd41_fast = false;  // 옛 저장값에는 없음 → 기본
  want.ui.scd41_asc = true;
  want.ui.i2c_khz = 0;  // 옛 저장값엔 I2C 속도도 없음 (빌드 기본)
  want.ui.ignore_mask = ui::kIgnoreDefault;
  zeroOffsets(&want);  // 0x40~ 보정 오프셋도 없음 (0)
  want.ui.menu_timeout_s = 30;
  want.ui.wifi_enabled = want.ui.hub_enabled = true;  // V2에는 B11 칸 없음 (켬)
  uint8_t a[kMaxBlob], b[kMaxBlob];
  const size_t na = serialize(c, a, sizeof a), nb = serialize(want, b, sizeof b);
  TEST_ASSERT_EQUAL(nb, na);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(b, a, na);
  Config d;
  TEST_ASSERT_TRUE(deserialize(kGoldenDefaultV2, sizeof kGoldenDefaultV2, &d));
  TEST_ASSERT_EQUAL(30, d.ui.menu_timeout_s);
}

// 0.3.x 저장값 (태그 24·25 없음) → Wi-Fi·허브 연결 둘 다 켬 (B11). 나머지는 그대로
void test_v3_golden_bytes_load_with_wifi_hub_enabled() {
  Config c;
  c.ui.wifi_enabled = false;
  c.ui.hub_enabled = false;
  TEST_ASSERT_TRUE(deserialize(kGoldenChangedV3, sizeof kGoldenChangedV3, &c));
  const Config e = allChanged();
  TEST_ASSERT_TRUE(c.ui.wifi_enabled);
  TEST_ASSERT_TRUE(c.ui.hub_enabled);
  TEST_ASSERT_EQUAL(e.ui.menu_timeout_s, c.ui.menu_timeout_s);
  TEST_ASSERT_EQUAL_STRING(e.hub_host, c.hub_host);
  Config want = e;
  want.ui.scd41_fast = false;  // 옛 저장값에는 없음 → 기본
  want.ui.scd41_asc = true;
  want.ui.i2c_khz = 0;  // 옛 저장값엔 I2C 속도도 없음 (빌드 기본)
  want.ui.ignore_mask = ui::kIgnoreDefault;
  zeroOffsets(&want);  // 0x40~ 보정 오프셋도 없음 (0)
  want.ui.wifi_enabled = want.ui.hub_enabled = true;
  uint8_t a[kMaxBlob], b[kMaxBlob];
  const size_t na = serialize(c, a, sizeof a), nb = serialize(want, b, sizeof b);
  TEST_ASSERT_EQUAL(nb, na);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(b, a, na);
  Config d;
  d.ui.wifi_enabled = false;
  TEST_ASSERT_TRUE(deserialize(kGoldenDefaultV3, sizeof kGoldenDefaultV3, &d));
  TEST_ASSERT_TRUE(d.ui.wifi_enabled);
  TEST_ASSERT_TRUE(d.ui.hub_enabled);
}

// 태그 28(I2C 속도)이 없는 저장값: 0 = 빌드 기본, 나머지 그대로. 다시 쓰면 태그 28 = 0
void test_v5_golden_bytes_load_with_default_i2c_speed() {
  Config c;
  c.ui.i2c_khz = 100;
  TEST_ASSERT_TRUE(deserialize(kGoldenChangedV5, sizeof kGoldenChangedV5, &c));
  TEST_ASSERT_EQUAL_UINT8(0, c.ui.i2c_khz);
  TEST_ASSERT_FALSE(c.ui.scd41_asc);
  TEST_ASSERT_EQUAL_STRING(allChanged().token, c.token);
  Config want = allChanged();
  want.ui.i2c_khz = 0;
  want.ui.ignore_mask = ui::kIgnoreDefault;
  zeroOffsets(&want);  // 0x40~ 보정 오프셋도 없음 (0)
  uint8_t a[kMaxBlob], b[kMaxBlob];
  const size_t na = serialize(c, a, sizeof a), nb = serialize(want, b, sizeof b);
  TEST_ASSERT_EQUAL(nb, na);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(b, a, na);
  Config d;
  TEST_ASSERT_TRUE(deserialize(kGoldenDefaultV5, sizeof kGoldenDefaultV5, &d));
  TEST_ASSERT_EQUAL_UINT8(0, d.ui.i2c_khz);
}

// 태그 29(센서 값 무시)가 없는 저장값: 전압 둘만 무시, 센서 넷은 사용, 나머지 그대로
void test_v6_golden_bytes_load_with_default_ignore() {
  TEST_ASSERT_EQUAL_HEX8(ui::kIgnoreV5 | ui::kIgnoreV33, Config().ui.ignore_mask);
  Config c;
  c.ui.ignore_mask = 0;
  TEST_ASSERT_TRUE(deserialize(kGoldenChangedV6, sizeof kGoldenChangedV6, &c));
  TEST_ASSERT_EQUAL_HEX8(ui::kIgnoreDefault, c.ui.ignore_mask);
  TEST_ASSERT_EQUAL_UINT8(25, c.ui.i2c_khz);
  TEST_ASSERT_EQUAL_STRING(allChanged().token, c.token);
  Config d;
  TEST_ASSERT_TRUE(deserialize(kGoldenDefaultV6, sizeof kGoldenDefaultV6, &d));
  TEST_ASSERT_EQUAL_HEX8(ui::kIgnoreDefault, d.ui.ignore_mask);
}

// 0x40~ 태그가 없는 0.4.1 저장값: 오프셋은 모두 0, 나머지 그대로. 다시 쓰면 0x40~ 태그가 붙음
void test_v7_golden_bytes_load_with_zero_offsets() {
  Config c;
  c.co2_offset_ppm = 7;
  c.ui.screen_flip = true;
  TEST_ASSERT_TRUE(deserialize(kGoldenChangedV7, sizeof kGoldenChangedV7, &c));
  TEST_ASSERT_FALSE(c.ui.screen_flip);  // 0x5C 없음 → 지금 방향 그대로
  TEST_ASSERT_EQUAL(0, c.v5_offset_mv);
  TEST_ASSERT_EQUAL(0, c.v33_offset_mv);
  TEST_ASSERT_EQUAL(0, c.co2_offset_ppm);
  TEST_ASSERT_EQUAL(0, c.hcho_offset_ppb);
  TEST_ASSERT_EQUAL_FLOAT(0, c.sht45_temp_offset_c);
  TEST_ASSERT_EQUAL_FLOAT(0, c.scd41_rh_offset);
  TEST_ASSERT_EQUAL_FLOAT(0, c.pm_offset_ugm3);
  TEST_ASSERT_EQUAL_FLOAT(0, c.co_offset_ppm);
  TEST_ASSERT_EQUAL_FLOAT(allChanged().v5_scale, c.v5_scale);
  TEST_ASSERT_EQUAL_STRING(allChanged().token, c.token);
  Config d;
  TEST_ASSERT_TRUE(deserialize(kGoldenDefaultV7, sizeof kGoldenDefaultV7, &d));
  uint8_t buf[kMaxBlob];
  const size_t n = serialize(d, buf, sizeof buf);
  TEST_ASSERT_EQUAL(sizeof kGoldenDefault, n);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kGoldenDefault, buf, n);
}

// 옛 전압 배율 → 오프셋 (0.4.2): f9d0 저장값 0.9857·0.9642 → -72·-118 mV, 배율 1, 두 번째는 그대로
void test_migrate_volt_scale_once() {
  Config c;
  c.v5_scale = 0.9857f;
  c.v33_scale = 0.9642f;
  TEST_ASSERT_TRUE(migrateVoltScale(&c));
  TEST_ASSERT_EQUAL(-72, c.v5_offset_mv);    // 5000 × -0.0143 = -71.5 → -72
  TEST_ASSERT_EQUAL(-118, c.v33_offset_mv);  // 3300 × -0.0358 = -118.1
  TEST_ASSERT_EQUAL_FLOAT(1.0f, c.v5_scale);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, c.v33_scale);
  c.v5_offset_mv = -60;  // 메뉴에서 고친 뒤 다시 부팅: 그대로
  TEST_ASSERT_FALSE(migrateVoltScale(&c));
  TEST_ASSERT_EQUAL(-60, c.v5_offset_mv);
  TEST_ASSERT_EQUAL(-118, c.v33_offset_mv);
  // 저장 → 읽기 → 다시 옮기기: 두 번 적용 없음
  uint8_t buf[kMaxBlob];
  const size_t n = serialize(c, buf, sizeof buf);
  Config d;
  TEST_ASSERT_TRUE(deserialize(buf, n, &d));
  TEST_ASSERT_FALSE(migrateVoltScale(&d));
  TEST_ASSERT_EQUAL(-60, d.v5_offset_mv);
  // 한 채널만, 1.02 → +100 / +66, 끝값 1.2 → 500으로 자름
  Config e;
  e.v33_scale = 1.02f;
  TEST_ASSERT_TRUE(migrateVoltScale(&e));
  TEST_ASSERT_EQUAL(0, e.v5_offset_mv);
  TEST_ASSERT_EQUAL(66, e.v33_offset_mv);
  e.v5_scale = 1.2f;
  TEST_ASSERT_TRUE(migrateVoltScale(&e));
  TEST_ASSERT_EQUAL(500, e.v5_offset_mv);
  TEST_ASSERT_EQUAL(66, e.v33_offset_mv);
  // 0.4.1 저장값(배율 1.02·0.97)도 옮겨짐
  Config f;
  TEST_ASSERT_TRUE(deserialize(kGoldenChangedV7, sizeof kGoldenChangedV7, &f));
  TEST_ASSERT_TRUE(migrateVoltScale(&f));
  TEST_ASSERT_EQUAL(100, f.v5_offset_mv);
  TEST_ASSERT_EQUAL(-99, f.v33_offset_mv);
  // 배율은 API에 없음
  TEST_ASSERT_NULL(findField("v5_scale"));
  TEST_ASSERT_NULL(findField("v33_scale"));
}
