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

void test_brightness_to_duty() {
  TEST_ASSERT_EQUAL_UINT32(0, brightnessToDuty(0.0f));
  TEST_ASSERT_EQUAL_UINT32(1023, brightnessToDuty(1.0f));
  TEST_ASSERT_EQUAL_UINT32(1023, brightnessToDuty(2.0f));
  TEST_ASSERT_EQUAL_UINT32(512, brightnessToDuty(0.5f));
  TEST_ASSERT_EQUAL_UINT32(255, brightnessToDuty(1.0f, 8));
  TEST_ASSERT_EQUAL_UINT32(0, brightnessToDuty(-0.1f));
}

// --- 화면 켜짐 -----------------------------------------------------------

void test_screen_starts_off_and_touch_turns_on_for_timeout() {
  ScreenPower s;
  TEST_ASSERT_FALSE(s.isOn());
  s.onUserInput(1000);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(1000 + 29999);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(1000 + 30000);
  TEST_ASSERT_FALSE(s.isOn());
}

void test_touch_extends_timer() {
  ScreenPower s;
  s.onUserInput(0);
  s.onUserInput(20000);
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

// 취침 시간대에는 상시 켜기여도 유지 시간 뒤 꺼짐, 터치로는 켜짐 (DEC-UI-25)
void test_always_on_ignored_while_sleeping() {
  ScreenPolicy p;
  p.always_on = true;
  ScreenPower s(p);
  s.update(0, false);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(10000, true);   // 취침 시작: 상시 켜기가 멈추고 마지막 활동(0)부터 유지 시간
  TEST_ASSERT_TRUE(s.isOn());
  s.update(40000, true);
  TEST_ASSERT_FALSE(s.isOn());
  TEST_ASSERT_TRUE(s.onUserInput(50000));  // 취침 중에도 터치는 켬
  s.update(79999, true);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(80000, true);
  TEST_ASSERT_FALSE(s.isOn());
  s.update(90000, false);  // 취침 끝 → 상시 켜기
  TEST_ASSERT_TRUE(s.isOn());
}

void test_screen_timer_survives_millis_wrap() {
  ScreenPower s;
  s.onUserInput(0xFFFFFFFFu - 1000);
  s.update(5000);  // 넘침 후 약 6초
  TEST_ASSERT_TRUE(s.isOn());
  s.update(30000);
  TEST_ASSERT_FALSE(s.isOn());
}

// --- 취침 시간대 (REQ-UI-38·39) -----------------------------------------------

// 2026-12-03 00:00:00 UTC = 1796256000
static const uint32_t kMidnightUtc = 1796256000u;
static uint32_t utcAtKst(int h, int m) {  // KST h:m 의 UTC epoch (같은 날)
  return kMidnightUtc + static_cast<uint32_t>(((h * 60 + m) - 540 + 1440) % 1440) * 60u;
}

void test_local_minute_of_day_and_tz() {
  TEST_ASSERT_EQUAL(-1, localMinuteOfDay(0, 540));
  TEST_ASSERT_EQUAL(540, localMinuteOfDay(kMidnightUtc, 540));        // KST 09:00
  TEST_ASSERT_EQUAL(0, localMinuteOfDay(kMidnightUtc, 0));
  TEST_ASSERT_EQUAL(1440 - 300, localMinuteOfDay(kMidnightUtc, -300));  // UTC-5 전날 19:00
  TEST_ASSERT_EQUAL(23 * 60 + 30, localMinuteOfDay(utcAtKst(23, 30), 540));
}

void test_sleep_window_overnight_and_same_day() {
  SleepSchedule s;
  s.enabled = true;
  s.start_min = 23 * 60;
  s.end_min = 7 * 60;  // 자정 넘김
  TEST_ASSERT_TRUE(inSleepWindow(s, utcAtKst(23, 0), 540));
  TEST_ASSERT_TRUE(inSleepWindow(s, utcAtKst(2, 30), 540));
  TEST_ASSERT_TRUE(inSleepWindow(s, utcAtKst(6, 50), 540));
  TEST_ASSERT_FALSE(inSleepWindow(s, utcAtKst(7, 0), 540));  // 끝은 포함 안 함
  TEST_ASSERT_FALSE(inSleepWindow(s, utcAtKst(22, 50), 540));
  TEST_ASSERT_FALSE(inSleepWindow(s, utcAtKst(12, 0), 540));
  s.start_min = 13 * 60;
  s.end_min = 15 * 60;  // 낮잠
  TEST_ASSERT_TRUE(inSleepWindow(s, utcAtKst(14, 0), 540));
  TEST_ASSERT_FALSE(inSleepWindow(s, utcAtKst(15, 0), 540));
  TEST_ASSERT_FALSE(inSleepWindow(s, utcAtKst(12, 50), 540));
}

void test_sleep_window_off_unknown_time_or_empty() {
  SleepSchedule s;
  s.enabled = true;
  TEST_ASSERT_FALSE(inSleepWindow(s, 0, 540));  // 허브 시각 전에는 적용 안 함
  s.enabled = false;
  TEST_ASSERT_FALSE(inSleepWindow(s, utcAtKst(2, 0), 540));
  s.enabled = true;
  s.start_min = s.end_min = 600;  // 빈 구간
  TEST_ASSERT_FALSE(inSleepWindow(s, utcAtKst(10, 0), 540));
  SleepSchedule d;
  TEST_ASSERT_EQUAL(10, effectiveBrightnessPct(80, d, true));
  TEST_ASSERT_EQUAL(80, effectiveBrightnessPct(80, d, false));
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

void test_format_clock() {
  char b[16];
  formatClock(b, sizeof b, false, 1700000000u, 540);
  TEST_ASSERT_EQUAL_STRING("--:--:--", b);
  formatClock(b, sizeof b, true, 0, 540);
  TEST_ASSERT_EQUAL_STRING("--:--:--", b);
  // 2023-11-14 22:13:20 UTC → KST(+9) 07:13:20
  formatClock(b, sizeof b, true, 1700000000u, 540);
  TEST_ASSERT_EQUAL_STRING("07:13:20", b);
  formatClock(b, sizeof b, true, 1700000000u, 0);
  TEST_ASSERT_EQUAL_STRING("22:13:20", b);
  formatClock(b, sizeof b, true, 1700000000u, -600);  // 음수 시간대도 하루 안으로
  TEST_ASSERT_EQUAL_STRING("12:13:20", b);
}

void test_wifi_bars() {
  TEST_ASSERT_EQUAL(-1, wifiBars(false, -40));
  TEST_ASSERT_EQUAL(3, wifiBars(true, -55));
  TEST_ASSERT_EQUAL(3, wifiBars(true, -60));
  TEST_ASSERT_EQUAL(2, wifiBars(true, -61));
  TEST_ASSERT_EQUAL(1, wifiBars(true, -75));
  TEST_ASSERT_EQUAL(0, wifiBars(true, -90));
}

void test_hub_online() {
  TEST_ASSERT_FALSE(hubOnline(5000, false, 0));
  TEST_ASSERT_TRUE(hubOnline(100000, true, 0));
  TEST_ASSERT_TRUE(hubOnline(120000, true, 0));
  TEST_ASSERT_FALSE(hubOnline(120001, true, 0));
  TEST_ASSERT_TRUE(hubOnline(1000, true, 0xFFFFFFFFu - 1000));  // millis 넘침
}

// 허브 연결 창 = max(최근 폴링 간격 × 2, 120초) (DES-NET-07, DEC-NET-05)
void test_hub_link_adaptive_window() {
  HubLink h;
  TEST_ASSERT_FALSE(h.online(1000));
  h.onPoll(0);
  TEST_ASSERT_EQUAL_UINT32(120000, h.windowMs());  // 간격 모름 → 최소 2분
  TEST_ASSERT_TRUE(h.online(120000));
  TEST_ASSERT_FALSE(h.online(120001));
  h.onPoll(30000);  // 30초 주기 → 창 2분 그대로
  TEST_ASSERT_EQUAL_UINT32(120000, h.windowMs());
  h.onPoll(330000);  // 5분 주기 → 창 10분
  TEST_ASSERT_EQUAL_UINT32(600000, h.windowMs());
  TEST_ASSERT_TRUE(h.online(330000 + 599000));
  TEST_ASSERT_FALSE(h.online(330000 + 600001));
  h.onPoll(340000);  // 다시 짧아지면 창도 줄어듦 (최소 2분)
  TEST_ASSERT_EQUAL_UINT32(120000, h.windowMs());
}

void test_hub_link_millis_wrap() {
  HubLink h;
  h.onPoll(0xFFFFFFFFu - 100000);
  h.onPoll(199999);  // 넘침을 건너 30만 ms 간격
  TEST_ASSERT_EQUAL_UINT32(600000, h.windowMs());
  TEST_ASSERT_TRUE(h.online(500000));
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
  RUN_TEST(test_brightness_to_duty);
  RUN_TEST(test_screen_starts_off_and_touch_turns_on_for_timeout);
  RUN_TEST(test_touch_extends_timer);
  RUN_TEST(test_first_user_input_only_wakes);
  RUN_TEST(test_always_on);
  RUN_TEST(test_always_on_ignored_while_sleeping);
  RUN_TEST(test_screen_timer_survives_millis_wrap);
  RUN_TEST(test_local_minute_of_day_and_tz);
  RUN_TEST(test_sleep_window_overnight_and_same_day);
  RUN_TEST(test_sleep_window_off_unknown_time_or_empty);
  RUN_TEST(test_format_fixed);
  RUN_TEST(test_format_fixed_truncates_small_buffer);
  RUN_TEST(test_format_uptime);
  RUN_TEST(test_format_clock);
  RUN_TEST(test_wifi_bars);
  RUN_TEST(test_hub_online);
  RUN_TEST(test_hub_link_adaptive_window);
  RUN_TEST(test_hub_link_millis_wrap);
  RUN_TEST(test_alert_over_levels_and_hysteresis);
  RUN_TEST(test_alert_danger_drops_straight_to_normal);
  RUN_TEST(test_alert_range_out_both_sides);
  RUN_TEST(test_alert_under_and_in_conditions);
  RUN_TEST(test_alert_nan_resets_and_defaults_sane);
  return UNITY_END();
}
