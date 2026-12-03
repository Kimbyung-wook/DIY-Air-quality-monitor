// 화면 표시 로직 단위 테스트 (native): pio test -e native
#include <unity.h>

#include <cmath>
#include <cstring>

#include "alert.h"
#include "panel_id.h"
#include "ui_logic.h"

using namespace ui;

void setUp() {}
void tearDown() {}

// --- 등급 ------------------------------------------------------------------

void test_pm25_grade_boundaries() {
  TEST_ASSERT_EQUAL(Grade::Good, gradePm25(0.0f));
  TEST_ASSERT_EQUAL(Grade::Good, gradePm25(15.0f));
  TEST_ASSERT_EQUAL(Grade::Good, gradePm25(15.4f));      // 반올림 15
  TEST_ASSERT_EQUAL(Grade::Moderate, gradePm25(15.5f));  // 반올림 16
  TEST_ASSERT_EQUAL(Grade::Moderate, gradePm25(35.0f));
  TEST_ASSERT_EQUAL(Grade::Bad, gradePm25(36.0f));
  TEST_ASSERT_EQUAL(Grade::Bad, gradePm25(75.0f));
  TEST_ASSERT_EQUAL(Grade::VeryBad, gradePm25(76.0f));
  TEST_ASSERT_EQUAL(Grade::Unknown, gradePm25(NAN));
  TEST_ASSERT_EQUAL(Grade::Unknown, gradePm25(-1.0f));
}

void test_pm10_grade_boundaries() {
  TEST_ASSERT_EQUAL(Grade::Good, gradePm10(30.0f));
  TEST_ASSERT_EQUAL(Grade::Moderate, gradePm10(31.0f));
  TEST_ASSERT_EQUAL(Grade::Moderate, gradePm10(80.0f));
  TEST_ASSERT_EQUAL(Grade::Bad, gradePm10(150.0f));
  TEST_ASSERT_EQUAL(Grade::VeryBad, gradePm10(151.0f));
}

void test_co2_grade_boundaries() {
  TEST_ASSERT_EQUAL(Grade::Good, gradeCo2(420.0f));
  TEST_ASSERT_EQUAL(Grade::Good, gradeCo2(1000.0f));
  TEST_ASSERT_EQUAL(Grade::Moderate, gradeCo2(1001.0f));
  TEST_ASSERT_EQUAL(Grade::Bad, gradeCo2(2001.0f));
  TEST_ASSERT_EQUAL(Grade::VeryBad, gradeCo2(5001.0f));
  TEST_ASSERT_EQUAL(Grade::Unknown, gradeCo2(NAN));
}

void test_grade_labels_and_colors_distinct() {
  TEST_ASSERT_EQUAL_STRING("좋음", gradeLabel(Grade::Good));
  TEST_ASSERT_EQUAL_STRING("매우나쁨", gradeLabel(Grade::VeryBad));
  TEST_ASSERT_EQUAL_STRING("--", gradeLabel(Grade::Unknown));
  const Grade all[] = {Grade::Unknown, Grade::Good, Grade::Moderate, Grade::Bad, Grade::VeryBad};
  for (int i = 0; i < 5; ++i)
    for (int j = i + 1; j < 5; ++j) TEST_ASSERT_NOT_EQUAL(gradeColor565(all[i]), gradeColor565(all[j]));
}

// --- 밝기 ------------------------------------------------------------------

void test_lux_to_brightness_anchor_points() {
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.05f, luxToBrightness(0.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.05f, luxToBrightness(1.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.10f, luxToBrightness(10.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.40f, luxToBrightness(100.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.70f, luxToBrightness(500.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.00f, luxToBrightness(1000.0f));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.00f, luxToBrightness(120000.0f));
}

void test_lux_to_brightness_monotonic_and_in_spec_ranges() {
  float prev = 0.0f;
  for (float lux = 0.5f; lux < 5000.0f; lux *= 1.3f) {
    float b = luxToBrightness(lux);
    TEST_ASSERT_TRUE(b >= prev);
    prev = b;
  }
  // CLAUDE.md: 10 lux 미만 5~10%, 100~500 lux 40~70%
  TEST_ASSERT_TRUE(luxToBrightness(5.0f) >= 0.05f && luxToBrightness(5.0f) <= 0.10f);
  TEST_ASSERT_TRUE(luxToBrightness(250.0f) >= 0.40f && luxToBrightness(250.0f) <= 0.70f);
}

void test_lux_to_brightness_nan_offset_and_clamp() {
  TEST_ASSERT_FLOAT_WITHIN(0.001f, kDefaultBrightness, luxToBrightness(NAN));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.50f, luxToBrightness(100.0f, 0.10f));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.00f, luxToBrightness(1000.0f, 0.3f));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, kMinBrightness, luxToBrightness(1.0f, -0.3f));
}

void test_smoother_starts_at_target_then_eases() {
  BrightnessSmoother s(1000);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.2f, s.update(0.2f, 0));
  float v = s.update(1.0f, 1000);  // 시정수 1번 → 약 63% 이동
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.2f + 0.8f * 0.632f, v);
  for (uint32_t t = 1100; t <= 10000; t += 100) v = s.update(1.0f, t);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 1.0f, v);
}

void test_smoother_same_time_does_not_move() {
  BrightnessSmoother s(1000);
  s.update(0.5f, 100);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f, s.update(1.0f, 100));
}

void test_brightness_to_duty() {
  TEST_ASSERT_EQUAL_UINT32(0, brightnessToDuty(0.0f));
  TEST_ASSERT_EQUAL_UINT32(1023, brightnessToDuty(1.0f));
  TEST_ASSERT_EQUAL_UINT32(1023, brightnessToDuty(2.0f));
  TEST_ASSERT_EQUAL_UINT32(512, brightnessToDuty(0.5f));
  TEST_ASSERT_EQUAL_UINT32(255, brightnessToDuty(1.0f, 8));
  TEST_ASSERT_EQUAL_UINT32(0, brightnessToDuty(-0.1f));
}

// --- 화면 켜짐 -----------------------------------------------------------

void test_screen_starts_off_and_motion_turns_on_for_timeout() {
  ScreenPower s;
  TEST_ASSERT_FALSE(s.isOn());
  s.onMotion(1000, 200.0f);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(1000 + 29999);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(1000 + 30000);
  TEST_ASSERT_FALSE(s.isOn());
}

void test_motion_extends_timer() {
  ScreenPower s;
  s.onMotion(0, 200.0f);
  s.onMotion(20000, 200.0f);
  s.update(45000);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(50000);
  TEST_ASSERT_FALSE(s.isOn());
}

void test_first_user_input_only_wakes() {
  ScreenPower s;
  TEST_ASSERT_TRUE(s.onUserInput(0));    // 꺼져 있었음 → 켜기만
  TEST_ASSERT_TRUE(s.isOn());
  TEST_ASSERT_FALSE(s.onUserInput(10));  // 켜진 뒤로는 화면 조작에 사용
  s.update(10 + 30000);
  TEST_ASSERT_FALSE(s.isOn());
}

void test_sleep_mode_blocks_motion_in_dark_but_not_user_input() {
  ScreenPolicy p;
  p.sleep_mode = true;
  ScreenPower s(p);
  s.onMotion(0, 1.0f);
  TEST_ASSERT_FALSE(s.isOn());
  s.onMotion(0, NAN);  // 조도 모르면 취침 판정 안 함
  TEST_ASSERT_TRUE(s.isOn());
  s.update(40000);
  s.onMotion(50000, 100.0f);  // 밝으면 켜짐
  TEST_ASSERT_TRUE(s.isOn());
  s.update(90000);
  TEST_ASSERT_TRUE(s.onUserInput(100000));  // 어두워도 엔코더는 켬
  TEST_ASSERT_TRUE(s.isOn());
}

void test_sleep_mode_motion_still_extends_when_on() {
  ScreenPolicy p;
  p.sleep_mode = true;
  ScreenPower s(p);
  s.onUserInput(0);
  s.onMotion(20000, 0.5f);  // 켜진 상태에서는 연장 (화면 빛 때문에 lux가 엉터리일 수도 있음)
  s.update(45000);
  TEST_ASSERT_TRUE(s.isOn());
}

void test_always_on() {
  ScreenPolicy p;
  p.always_on = true;
  ScreenPower s(p);
  s.update(0);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(100000);
  TEST_ASSERT_TRUE(s.isOn());
  p.always_on = false;  // 설정에서 끔 → 그때부터 30초
  s.setPolicy(p);
  s.update(100001);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(100001 + 30000);
  TEST_ASSERT_FALSE(s.isOn());
}

void test_screen_timer_survives_millis_wrap() {
  ScreenPower s;
  s.onMotion(0xFFFFFFFFu - 1000, 200.0f);
  s.update(5000);  // 넘침 후 약 6초
  TEST_ASSERT_TRUE(s.isOn());
  s.update(30000);
  TEST_ASSERT_FALSE(s.isOn());
}

// --- 값 표시 형식 ------------------------------------------------------

void test_format_fixed() {
  char b[16];
  formatFixed(b, sizeof b, 5.06f, 1);
  TEST_ASSERT_EQUAL_STRING("5.1", b);
  formatFixed(b, sizeof b, 612.4f, 0);
  TEST_ASSERT_EQUAL_STRING("612", b);
  formatFixed(b, sizeof b, -3.25f, 2);
  TEST_ASSERT_EQUAL_STRING("-3.25", b);
  formatFixed(b, sizeof b, NAN, 1);
  TEST_ASSERT_EQUAL_STRING("--", b);
  formatFixed(b, sizeof b, INFINITY, 1);
  TEST_ASSERT_EQUAL_STRING("--", b);
}

void test_format_fixed_truncates_small_buffer() {
  char b[4];
  formatFixed(b, sizeof b, 12345.0f, 0);
  TEST_ASSERT_EQUAL_STRING("123", b);
}

void test_format_uptime() {
  char b[16];
  formatUptime(b, sizeof b, 45);
  TEST_ASSERT_EQUAL_STRING("45s", b);
  formatUptime(b, sizeof b, 12 * 60 + 5);
  TEST_ASSERT_EQUAL_STRING("12m", b);
  formatUptime(b, sizeof b, 3 * 3600 + 12 * 60);
  TEST_ASSERT_EQUAL_STRING("3h12m", b);
  formatUptime(b, sizeof b, 2 * 86400 + 3 * 3600 + 59);
  TEST_ASSERT_EQUAL_STRING("2d3h", b);
}

void test_hub_online() {
  TEST_ASSERT_FALSE(hubOnline(5000, false, 0));
  TEST_ASSERT_TRUE(hubOnline(100000, true, 0));
  TEST_ASSERT_TRUE(hubOnline(120000, true, 0));
  TEST_ASSERT_FALSE(hubOnline(120001, true, 0));
  TEST_ASSERT_TRUE(hubOnline(1000, true, 0xFFFFFFFFu - 1000));  // millis 넘침
}

// --- 패널 판별 -------------------------------------------------------------

void test_panel_st7789_by_rddid() {
  TEST_ASSERT_EQUAL(PanelKind::ST7789, classifyPanel(0x00528585u, 0));  // 85 85 52
  TEST_ASSERT_EQUAL_STRING("ST7789", panelName(PanelKind::ST7789));
}

void test_panel_ili9341_needs_nonzero_status() {
  TEST_ASSERT_EQUAL(PanelKind::ILI9341, classifyPanel(0, 0x00006100u));
  TEST_ASSERT_EQUAL_STRING("ILI9341", panelName(PanelKind::ILI9341));
}

void test_panel_unknown_when_miso_floats() {
  TEST_ASSERT_EQUAL(PanelKind::Unknown, classifyPanel(0, 0));                    // 모두 0
  TEST_ASSERT_EQUAL(PanelKind::Unknown, classifyPanel(0xFFFFFFFFu, 0xFFFFFFFFu));  // 모두 1
  TEST_ASSERT_EQUAL(PanelKind::Unknown, classifyPanel(0, 0xFFFFFFFFu));
  TEST_ASSERT_EQUAL(PanelKind::Unknown, classifyPanel(0x93, 0x1234));           // 다른 컨트롤러
  TEST_ASSERT_EQUAL_STRING("unknown", panelName(PanelKind::Unknown));
}

// --- 경고·위험 (UI_DESIGN §4, 히스테리시스 2%) -------------------------------

void test_alert_over_levels_and_hysteresis() {
  LevelTracker t;
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo2, 1000));  // 1000 '초과'가 경고
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kCo2, 1001));
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kCo2, 990));     // 980 넘으면 유지
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo2, 980));
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kCo2, 2500));  // 오를 때는 바로
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kCo2, 1980));  // 위험 2000 - 40 = 1960 넘으면 유지
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kCo2, 1500));
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo2, 500));   // 한 번에 정상까지
}

void test_alert_danger_drops_straight_to_normal() {
  LevelTracker t;
  t.update(kPm25, 90);
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kPm25, 10));
  t.update(kPm25, 90);
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kPm25, 49.5f));  // 경고 50의 2% 안 → 경고에 머묾
}

void test_alert_range_out_both_sides() {
  LevelTracker t;
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kTemp, 23));
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kTemp, 17.9f));
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kTemp, 18.2f));    // 18 + 0.36 미만이면 유지
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kTemp, 18.5f));
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kTemp, 33));
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kTemp, 30));
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kRh, 15));
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kRh, 20.2f));    // 20 + 0.4 미만
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kRh, 25));
}

void test_alert_under_and_in_conditions() {
  const Threshold under = {Cond::Under, {10, 0}, {5, 0}};
  TEST_ASSERT_EQUAL(kLevelNormal, rawLevel(under, 10));
  TEST_ASSERT_EQUAL(kLevelWarn, rawLevel(under, 9));
  TEST_ASSERT_EQUAL(kLevelDanger, rawLevel(under, 4));
  const Threshold in = {Cond::In, {40, 60}, {45, 55}};
  TEST_ASSERT_EQUAL(kLevelNormal, rawLevel(in, 30));
  TEST_ASSERT_EQUAL(kLevelWarn, rawLevel(in, 42));
  TEST_ASSERT_EQUAL(kLevelDanger, rawLevel(in, 50));
  LevelTracker t;
  t.update(0, 9, under);
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(0, 10.1f, under));  // 10 + 0.2 미만 유지
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(0, 10.3f, under));
}

void test_alert_nan_resets_and_defaults_sane() {
  LevelTracker t;
  t.update(kCo, 30);
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo, NAN));
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo, 9.9f));
  for (int i = 0; i < kItemCount; ++i) {
    const Threshold& th = defaultThreshold(i);
    if (th.cond == Cond::Over) TEST_ASSERT_TRUE(th.danger[0] >= th.warn[0]);
    if (th.cond == Cond::Out) TEST_ASSERT_TRUE(th.danger[0] <= th.warn[0] && th.danger[1] >= th.warn[1]);
    TEST_ASSERT_NOT_NULL(itemInfo(i).label);
  }
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kItemCount, 1e9f));  // 범위 밖 항목
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_panel_st7789_by_rddid);
  RUN_TEST(test_panel_ili9341_needs_nonzero_status);
  RUN_TEST(test_panel_unknown_when_miso_floats);
  RUN_TEST(test_pm25_grade_boundaries);
  RUN_TEST(test_pm10_grade_boundaries);
  RUN_TEST(test_co2_grade_boundaries);
  RUN_TEST(test_grade_labels_and_colors_distinct);
  RUN_TEST(test_lux_to_brightness_anchor_points);
  RUN_TEST(test_lux_to_brightness_monotonic_and_in_spec_ranges);
  RUN_TEST(test_lux_to_brightness_nan_offset_and_clamp);
  RUN_TEST(test_smoother_starts_at_target_then_eases);
  RUN_TEST(test_smoother_same_time_does_not_move);
  RUN_TEST(test_brightness_to_duty);
  RUN_TEST(test_screen_starts_off_and_motion_turns_on_for_timeout);
  RUN_TEST(test_motion_extends_timer);
  RUN_TEST(test_first_user_input_only_wakes);
  RUN_TEST(test_sleep_mode_blocks_motion_in_dark_but_not_user_input);
  RUN_TEST(test_sleep_mode_motion_still_extends_when_on);
  RUN_TEST(test_always_on);
  RUN_TEST(test_screen_timer_survives_millis_wrap);
  RUN_TEST(test_format_fixed);
  RUN_TEST(test_format_fixed_truncates_small_buffer);
  RUN_TEST(test_format_uptime);
  RUN_TEST(test_hub_online);
  RUN_TEST(test_alert_over_levels_and_hysteresis);
  RUN_TEST(test_alert_danger_drops_straight_to_normal);
  RUN_TEST(test_alert_range_out_both_sides);
  RUN_TEST(test_alert_under_and_in_conditions);
  RUN_TEST(test_alert_nan_resets_and_defaults_sane);
  return UNITY_END();
}
