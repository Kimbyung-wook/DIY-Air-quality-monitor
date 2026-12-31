// 밝기·백라이트, 화면 켜짐, 취침 시간대, 패널 판별
#include <initializer_list>

#include "backlight_ramp.h"
#include "panel_id.h"
#include "settings_model.h"
#include "ui_logic.h"
#include "ui_test_util.h"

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

// --- 패널 판별 -------------------------------------------------------------

void test_panel_st7789_by_rddid() {
  TEST_ASSERT_EQUAL(PanelKind::ST7789, classifyPanel(0x00528585u, 0));  // 85 85 52
  TEST_ASSERT_EQUAL_STRING("ST7789", panelName(PanelKind::ST7789));
  TEST_ASSERT_TRUE(st7789NeedsInvert(0x00528585u));
  // 손 케이스 모듈 (aqmon-2d70) 실측값
  TEST_ASSERT_EQUAL(PanelKind::ST7789, classifyPanel(0xFFB38181u, 0x00006100u));
  TEST_ASSERT_FALSE(st7789NeedsInvert(0xFFB38181u));
}

void test_panel_ili9341_needs_nonzero_status() {
  TEST_ASSERT_EQUAL(PanelKind::ILI9341, classifyPanel(0, 0x00006100u));
  TEST_ASSERT_EQUAL_STRING("ILI9341", panelName(PanelKind::ILI9341));
}

void test_panel_unknown_when_miso_floats() {
  TEST_ASSERT_EQUAL(PanelKind::Unknown, classifyPanel(0, 0));                    // 모두 0
  TEST_ASSERT_EQUAL(PanelKind::Unknown, classifyPanel(0xFFFFFFFFu, 0xFFFFFFFFu));  // 모두 1
  TEST_ASSERT_EQUAL(PanelKind::Unknown, classifyPanel(0, 0xFFFFFFFFu));
  TEST_ASSERT_EQUAL(PanelKind::Unknown, classifyPanel(0x81, 0x6100));             // 한 바이트만 같음
  TEST_ASSERT_EQUAL(PanelKind::Unknown, classifyPanel(0x93, 0x1234));           // 다른 컨트롤러
  TEST_ASSERT_EQUAL_STRING("unknown", panelName(PanelKind::Unknown));
}

void test_sleep_schedule_from_settings() {
  Settings s;
  SleepSchedule d = sleepScheduleOf(s);
  TEST_ASSERT_FALSE(d.enabled);
  TEST_ASSERT_EQUAL(23 * 60, d.start_min);
  TEST_ASSERT_EQUAL(7 * 60, d.end_min);
  TEST_ASSERT_EQUAL(10, d.brightness_pct);
  s.sleep_enabled = true;
  s.sleep_start_min = 1430;
  s.sleep_end_min = 0;
  s.sleep_brightness_pct = 100;
  d = sleepScheduleOf(s);
  TEST_ASSERT_TRUE(d.enabled);
  TEST_ASSERT_EQUAL(1430, d.start_min);
  TEST_ASSERT_EQUAL(0, d.end_min);
  TEST_ASSERT_EQUAL(100, d.brightness_pct);
  // 일정이 판정에 그대로 쓰임: 23:50~00:00
  TEST_ASSERT_TRUE(inSleepWindow(d, 1704067200u - 5 * 60, 0));
  TEST_ASSERT_FALSE(inSleepWindow(d, 1704067200u, 0));
}

// 화면 켤 때 번쩍임 없게 (사용자 2026-12-25): 깨움 → 새 화면 보냄 → 120ms 백라이트 0 → 120ms에 걸쳐 설정 밝기
void test_backlight_ramp() {
  ui::BacklightRamp r;
  TEST_ASSERT_EQUAL(0, r.level(0, 200));  // 부팅: 첫 화면을 보내기 전 0
  r.framePushed(1000);
  TEST_ASSERT_EQUAL(0, r.level(1000, 200));
  TEST_ASSERT_EQUAL(0, r.level(1119, 200));  // 패널 안정 전
  TEST_ASSERT_EQUAL(0, r.level(1120, 200));
  TEST_ASSERT_EQUAL(100, r.level(1180, 200));  // 서서히 (절반)
  TEST_ASSERT_TRUE(r.ramping(1239));
  TEST_ASSERT_EQUAL(200, r.level(1240, 200));
  TEST_ASSERT_FALSE(r.ramping(1240));
  r.settle(1240);
  TEST_ASSERT_EQUAL(37, r.level(5000, 37));  // 다 켜진 뒤는 설정·취침 밝기 그대로
  // 끄고 다시 켬: 깨우기만 하고 화면을 아직 안 보냈으면 0 (그 사이 시간이 지나도)
  r.panelOff();
  TEST_ASSERT_EQUAL(0, r.level(9000, 200));
  r.panelWoken();
  TEST_ASSERT_EQUAL(0, r.level(9500, 200));
  TEST_ASSERT_TRUE(r.ramping(9500));
  r.framePushed(9530);
  r.framePushed(9600);  // 두 번째 화면은 시작 시각을 바꾸지 않음
  TEST_ASSERT_EQUAL(200, r.level(9530 + 240, 200));
  // 터치 → 보이기 시작까지: 화면 그리기·보내기(~50ms) + 120ms < 0.4초, 다 밝아지기까지 + 240ms
  TEST_ASSERT_TRUE(50 + ui::BacklightRamp::kSettleMs + ui::BacklightRamp::kFadeMs <= 400);
  // millis 넘침
  ui::BacklightRamp w;
  w.framePushed(0xFFFFFFF0u);
  TEST_ASSERT_EQUAL(0, w.level(0x00000010u, 200));
  TEST_ASSERT_EQUAL(200, w.level(0xFFFFFFF0u + 240, 200));
}

void runScreenTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_backlight_ramp);
  RUN_TEST(test_panel_st7789_by_rddid);
  RUN_TEST(test_panel_ili9341_needs_nonzero_status);
  RUN_TEST(test_panel_unknown_when_miso_floats);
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
  RUN_TEST(test_sleep_schedule_from_settings);
}
