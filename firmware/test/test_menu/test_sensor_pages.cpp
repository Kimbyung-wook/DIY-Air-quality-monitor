// 센서 화면: 센서 기능, 값 무시, 온습도 출처, I2C, CO2 보정, 고도
#include "font_text.h"
#include "menu_test_util.h"

// 센서 값 무시 (사용자 2026-12-27): 줄 탭 = 바로 사용 ↔ 무시·저장. 기본은 전압 둘만 무시
void test_ignore_values_rows_toggle() {
  TEST_ASSERT_EQUAL_STRING("센서 값 무시", menuLabel(MenuItem::IgnoreValues));
  const char* const names[kIgnoreRows] = {"전체 5V", "센서 3.3V", "SEN68", "SCD41", "SHT45", "ZE07-CO"};
  Menu m = at(MenuItem::IgnoreValues);
  TEST_ASSERT_EQUAL_HEX8(kIgnoreV5 | kIgnoreV33, m.settings().ignore_mask);
  uint8_t want = kIgnoreDefault;
  int bottom = layout::kMenuTop;
  for (int i = 0; i < kIgnoreRows; ++i) {
    const Rect r = layout::ignoreRow(i);
    TEST_ASSERT_EQUAL_STRING(names[i], ignoreRowLabel(i));
    TEST_ASSERT_TRUE(r.y >= bottom && r.y + r.h <= 240);
    bottom = r.y + r.h;
    hold(m, r);  // 길게 누름은 아무 일 없음
    TEST_ASSERT_EQUAL_HEX8(want, m.settings().ignore_mask);
    for (int k = 0; k < 2; ++k) {
      TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, r).type);
      want ^= kIgnoreRowBit[i];
      TEST_ASSERT_EQUAL_HEX8(want, m.settings().ignore_mask);
    }
    TEST_ASSERT_EQUAL(Page::IgnoreValues, m.page());
  }
  for (int g = 0; g < layout::kIgnoreGroupCount; ++g) {  // 머리줄은 안 눌림
    TEST_ASSERT_EQUAL(layout::ignoreRow(layout::kIgnoreGroupFirst[g]).y, layout::ignoreHeadY(g) + layout::kMenuHeadH);
    TEST_ASSERT_EQUAL(ActionType::None, tap(m, Rect{4, layout::ignoreHeadY(g), 232, layout::kMenuHeadH}).type);
  }
  TEST_ASSERT_EQUAL(2, ignoreCount(kIgnoreDefault));
  TEST_ASSERT_EQUAL(0, ignoreCount(0));
  TEST_ASSERT_EQUAL(6, ignoreCount(kIgnoreAll));
}

// 온습도 출처 (REQ-SEN-03): 줄을 누르면 바로 저장, 같은 줄은 동작 없음, 뒤로 → 메뉴
void test_temp_source_page() {
  Menu m = at(MenuItem::TempSource);
  TEST_ASSERT_EQUAL(Page::TempSource, m.page());
  TEST_ASSERT_EQUAL(kTempAuto, m.settings().temp_source_mode);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::tempModeRow(kTempAuto)).type);
  for (int k = kTempSht45; k < kTempModeCount; ++k) {
    TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::tempModeRow(k)).type);
    TEST_ASSERT_EQUAL(k, m.settings().temp_source_mode);
  }
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::tempModeRow(kTempAuto)).type);
  TEST_ASSERT_EQUAL(kTempAuto, m.settings().temp_source_mode);
  const Rect last = layout::tempModeRow(kTempModeCount - 1);
  TEST_ASSERT_TRUE(last.y + last.h <= layout::kHeight);
  TEST_ASSERT_TRUE(layout::tempModeRow(0).y >= layout::kBack.h);
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Menu, m.page());
}

// --- CO2 보정 (되돌리기 어려움 → 2초 누름) ----------------------------------

void test_frc_needs_long_press_on_run() {
  Menu m = at(MenuItem::Co2Calibration);
  TEST_ASSERT_EQUAL(kFrcDefaultPpm, m.frcPpm());
  tap(m, layout::kBigMinus);
  TEST_ASSERT_EQUAL(410, m.frcPpm());
  tap(m, layout::kFooterRight);  // 다음
  TEST_ASSERT_EQUAL(Page::Co2Confirm, m.page());

  // 탭으로는 실행 안 됨, 뒤로 영역도 없음
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kConfirmRun).type);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kBack).type);
  TEST_ASSERT_EQUAL(Page::Co2Confirm, m.page());
  // 취소 버튼을 2초 눌러도 실행 안 됨
  TEST_ASSERT_EQUAL(ActionType::None, hold(m, layout::kConfirmCancel).type);

  Action a = hold(m, layout::kConfirmRun);
  TEST_ASSERT_EQUAL(ActionType::RunFrc, a.type);
  TEST_ASSERT_EQUAL(410, a.frc_ppm);
  TEST_ASSERT_EQUAL(Page::Menu, m.page());
}

void test_frc_cancel_paths() {
  Menu m = at(MenuItem::Co2Calibration);
  tap(m, layout::kFooterLeft);
  TEST_ASSERT_EQUAL(Page::Menu, m.page());
  m = at(MenuItem::Co2Calibration);
  tap(m, layout::kFooterRight);
  tap(m, layout::kConfirmCancel);
  TEST_ASSERT_EQUAL(Page::Menu, m.page());
}

void test_frc_repeat_accelerates_and_clamps() {
  Menu m = at(MenuItem::Co2Calibration);
  rep(m, layout::kBigPlus, 1);
  TEST_ASSERT_EQUAL(430, m.frcPpm());
  rep(m, layout::kBigPlus, kRepeatFastAfter + 1);  // 15번 넘으면 10칸씩
  TEST_ASSERT_EQUAL(530, m.frcPpm());
  for (int i = 0; i < 50; ++i) rep(m, layout::kBigPlus, 20);
  TEST_ASSERT_EQUAL(kFrcRange.max, m.frcPpm());
  for (int i = 0; i < 50; ++i) rep(m, layout::kBigMinus, 20);
  TEST_ASSERT_EQUAL(kFrcRange.min, m.frcPpm());
}

void test_frc_resets_to_default_each_time() {
  Menu m = at(MenuItem::Co2Calibration);
  tap(m, layout::kBigPlus);
  tap(m, layout::kBack);
  tapItem(m, MenuItem::Co2Calibration);
  TEST_ASSERT_EQUAL(kFrcDefaultPpm, m.frcPpm());
}

// --- 설치 고도 -------------------------------------------------------------

void test_altitude_save_and_cancel() {
  Menu m = at(MenuItem::Altitude);
  tap(m, layout::kBigPlus);
  tap(m, layout::kBigPlus);
  TEST_ASSERT_EQUAL(20, m.altitudeEdit());
  TEST_ASSERT_EQUAL(0, m.settings().altitude_m);  // 저장 전에는 그대로
  tap(m, layout::kFooterLeft);                     // 취소
  TEST_ASSERT_EQUAL(0, m.settings().altitude_m);

  tapItem(m, MenuItem::Altitude);
  TEST_ASSERT_EQUAL(0, m.altitudeEdit());
  tap(m, layout::kBigPlus);
  Action a = tap(m, layout::kFooterRight);  // 저장
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, a.type);
  TEST_ASSERT_EQUAL(10, m.settings().altitude_m);
  TEST_ASSERT_EQUAL(Page::Menu, m.page());
  tapItem(m, MenuItem::Altitude);
  TEST_ASSERT_EQUAL(10, m.altitudeEdit());  // 다시 열면 저장된 값부터
  tap(m, layout::kBigMinus);
  tap(m, layout::kBigMinus);
  TEST_ASSERT_EQUAL(0, m.altitudeEdit());   // 0 아래로 안 내려감
}

void test_i2c_scan_runs_on_enter_and_rescan() {
  Menu m = inMenu();
  TEST_ASSERT_EQUAL(ActionType::RunI2cScan, tapItem(m, MenuItem::I2cScan).type);
  TEST_ASSERT_EQUAL(Page::I2cScan, m.page());
  TEST_ASSERT_EQUAL(ActionType::RunI2cScan, tap(m, layout::kRescan).type);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, Rect{10, 100, 10, 10}).type);
}

// I2C 상태/설정 (사용자 2026-12-26): 이름, 속도 [25][50][100] 바로 적용 (같은 값은 아무것도 안 함)
void test_i2c_status_speed_buttons() {
  TEST_ASSERT_EQUAL_STRING("I2C 상태/설정", menuLabel(MenuItem::I2cScan));
  Menu m = inMenu();
  tapItem(m, MenuItem::I2cScan);
  TEST_ASSERT_EQUAL_UINT8(0, m.settings().i2c_khz);  // 0 = 빌드 기본
  for (int i = 0; i < kI2cKhzCount; ++i) {
    TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::i2cSpeedButton(i)).type);
    TEST_ASSERT_EQUAL_UINT8(kI2cKhzChoices[i], m.settings().i2c_khz);
    TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::i2cSpeedButton(i)).type);  // 이미 고른 값
    TEST_ASSERT_EQUAL(Page::I2cScan, m.page());
  }
  // 버튼끼리·[다시 스캔]과 안 겹치고 화면 안
  for (int i = 0; i < kI2cKhzCount; ++i) {
    const Rect a = layout::i2cSpeedButton(i);
    TEST_ASSERT_TRUE(a.x >= 0 && a.x + a.w <= layout::kWidth && a.y + a.h <= layout::kHeight);
    TEST_ASSERT_TRUE(a.x + a.w <= layout::kRescan.x);
    if (i > 0) TEST_ASSERT_TRUE(layout::i2cSpeedButton(i - 1).x + layout::i2cSpeedButton(i - 1).w < a.x);
  }
}

namespace {

// --- 센서 기능 (0.4.1, 사용자 2026-12-25) ---------------------------------------------------------

sensors::FunctionsView allPresent() {
  sensors::FunctionsView v;
  v.sen68_present = v.sht45_present = v.scd41_present = true;
  for (int i = 1; i < sensors::kActionCount; ++i) v.available[i] = true;
  return v;
}
sensors::FunctionsView withStatus(sensors::Action a, sensors::ActionState s, uint16_t detail = 0) {
  sensors::FunctionsView v = allPresent();
  v.status.action = a;
  v.status.state = s;
  v.status.detail = detail;
  if (s == sensors::ActionState::Running)
    for (int i = 0; i < sensors::kActionCount; ++i) v.available[i] = false;
  return v;
}
Rect fnListRow(FnRow r) { return layout::fnRow(static_cast<int>(r)); }
Menu atFn(FnRow r, const sensors::FunctionsView& v = allPresent()) {
  Menu m = at(MenuItem::SensorFn);
  m.setFunctions(v);
  tap(m, fnListRow(r));
  return m;
}
const FnRow kActionRows[] = {FnRow::FanClean, FnRow::Sen68Reset, FnRow::Sht45Heat, FnRow::SelfTest, FnRow::FactoryReset};
void checkStatus(const sensors::FunctionsView& v, FnRow r, FnTone tone, const char* s) {
  char b[48];
  TEST_ASSERT_EQUAL(static_cast<int>(tone), static_cast<int>(formatFnStatus(b, sizeof b, v, r)));
  TEST_ASSERT_EQUAL_STRING(s, b);
}

}  // namespace

void test_functions_list_navigation() {
  TEST_ASSERT_EQUAL_STRING("센서 기능", menuLabel(MenuItem::SensorFn));
  const Page pages[] = {Page::FnFanClean, Page::FnSen68Reset, Page::FnSht45Heat, Page::FnSelfTest,
                        Page::FnInterval, Page::FnAsc,        Page::FnFactoryReset};
  int prev_bottom = layout::kMenuTop;
  for (int i = 0; i < kFnRowCount; ++i) {
    const FnRow r = static_cast<FnRow>(i);
    const Rect box = layout::fnRow(i);
    TEST_ASSERT_TRUE(box.y >= prev_bottom && box.y + box.h <= layout::kHeight);  // 한 화면, 안 겹침
    prev_bottom = box.y + box.h;
    Menu m = atFn(r);
    TEST_ASSERT_EQUAL(pages[i], m.page());
    // 제목 16px이 [< 기능] 14px(x 5~)과 안 겹침
    TEST_ASSERT_LESS_THAN(120 - textWidthPx(fnRowLabel(r), 16) / 2, 5 + textWidthPx("< 기능", 14));
    tap(m, layout::kBack);
    TEST_ASSERT_EQUAL(Page::SensorFn, m.page());
    tap(m, layout::kBack);
    TEST_ASSERT_EQUAL(Page::Menu, m.page());
  }
}

void test_functions_rows_blocked_without_sensor() {
  Menu m = at(MenuItem::SensorFn);  // 아무 값도 안 받음 = 모두 응답 없음
  for (int i = 0; i < kFnRowCount; ++i) {
    tap(m, layout::fnRow(i));
    TEST_ASSERT_EQUAL(Page::SensorFn, m.page());
  }
  sensors::FunctionsView v = allPresent();
  v.scd41_present = false;
  TEST_ASSERT_TRUE(m.setFunctions(v));   // 표시가 바뀜 → 다시 그리기
  TEST_ASSERT_FALSE(m.setFunctions(v));
  for (int i = 0; i < kFnRowCount; ++i) TEST_ASSERT_EQUAL(i < 3, fnRowEnabled(v, static_cast<FnRow>(i)));
  tap(m, fnListRow(FnRow::Asc));
  TEST_ASSERT_EQUAL(Page::SensorFn, m.page());
  tap(m, fnListRow(FnRow::Sht45Heat));
  TEST_ASSERT_EQUAL(Page::FnSht45Heat, m.page());
  // 재부팅 중에는 SEN68이 잠깐 응답이 없어도 그 줄은 열려 진행을 볼 수 있음 (다른 SEN68 줄은 막힘)
  v = withStatus(sensors::Action::Sen68Reset, sensors::ActionState::Running);
  v.sen68_present = false;
  TEST_ASSERT_TRUE(fnRowEnabled(v, FnRow::Sen68Reset));
  TEST_ASSERT_FALSE(fnRowEnabled(v, FnRow::FanClean));
}

void test_functions_run_needs_hold_and_available() {
  const Rect run = layout::kFnRun;
  for (FnRow r : kActionRows) {
    Menu m = atFn(r);
    const Page page = m.page();
    TEST_ASSERT_EQUAL(ActionType::None, tap(m, run).type);  // 탭으로는 안 됨
    TEST_ASSERT_EQUAL(ActionType::None, rep(m, run, 3).type);
    TEST_ASSERT_TRUE(m.isHoldButton(run.x + 5, run.y + 5));
    TEST_ASSERT_FALSE(m.isHoldButton(run.x + 5, run.y - 5));
    const Action a = hold(m, run);
    TEST_ASSERT_EQUAL(ActionType::RunSensorAction, a.type);
    TEST_ASSERT_EQUAL(static_cast<int>(fnRowAction(r)), static_cast<int>(a.sensor));
    TEST_ASSERT_EQUAL(page, m.page());  // 진행·결과를 보도록 그대로
    // available이 아니면 막힘
    sensors::FunctionsView v = allPresent();
    v.available[static_cast<int>(fnRowAction(r))] = false;
    m.setFunctions(v);
    TEST_ASSERT_FALSE(m.isHoldButton(run.x + 5, run.y + 5));
    TEST_ASSERT_EQUAL(ActionType::None, hold(m, run).type);
    TEST_ASSERT_EQUAL_STRING("지금은 실행할 수 없음", fnBlockedText(v, r));
    // 다른 동작이 진행 중이면 available이 남아 있어도 막힘
    v = allPresent();
    v.status.action = r == FnRow::FanClean ? sensors::Action::Sht45Heat : sensors::Action::Sen68FanClean;
    v.status.state = sensors::ActionState::Running;
    m.setFunctions(v);
    TEST_ASSERT_EQUAL(ActionType::None, hold(m, run).type);
    TEST_ASSERT_EQUAL_STRING("다른 동작 진행 중", fnBlockedText(v, r));
  }
  // 설정만 바꾸는 화면에는 2초 버튼이 없음
  for (FnRow r : {FnRow::Interval, FnRow::Asc}) {
    Menu m = atFn(r);
    TEST_ASSERT_FALSE(m.isHoldButton(run.x + 5, run.y + 5));
    TEST_ASSERT_EQUAL(ActionType::None, hold(m, run).type);
  }
}

void test_functions_settings_save_on_tap() {
  Menu m = atFn(FnRow::Interval);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::fnChoiceRow(0)).type);  // 이미 30초
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::fnChoiceRow(1)).type);
  TEST_ASSERT_TRUE(m.settings().scd41_fast);
  tap(m, layout::fnChoiceRow(0));
  TEST_ASSERT_FALSE(m.settings().scd41_fast);
  TEST_ASSERT_TRUE(m.settings().scd41_asc);

  m = atFn(FnRow::Asc);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::fnChoiceRow(0)).type);  // 이미 켬
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::fnChoiceRow(1)).type);
  TEST_ASSERT_FALSE(m.settings().scd41_asc);
  TEST_ASSERT_FALSE(m.settings().scd41_fast);

  m = atFn(FnRow::FanClean);  // 0(끔) ~ 30, 끝에서 멈춤
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::kFanDaysPlus).type);
  TEST_ASSERT_EQUAL(8, m.settings().fan_clean_days);
  for (int i = 0; i < 8; ++i) tap(m, layout::kFanDaysMinus);
  TEST_ASSERT_EQUAL(0, m.settings().fan_clean_days);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kFanDaysMinus).type);
  rep(m, layout::kFanDaysPlus, 20);  // 오래 눌러도 한 칸씩
  TEST_ASSERT_EQUAL(1, m.settings().fan_clean_days);
  for (int i = 0; i < 40; ++i) rep(m, layout::kFanDaysPlus, i + 1);
  TEST_ASSERT_EQUAL(30, m.settings().fan_clean_days);
}

void test_functions_status_text() {
  using sensors::Action;
  using sensors::ActionState;
  checkStatus(allPresent(), FnRow::FanClean, FnTone::None, "");
  checkStatus(withStatus(Action::Sen68FanClean, ActionState::Running), FnRow::FanClean, FnTone::Busy, "청소 중...");
  checkStatus(withStatus(Action::Sen68FanClean, ActionState::Done), FnRow::FanClean, FnTone::Good, "성공");
  checkStatus(withStatus(Action::Sen68FanClean, ActionState::Done), FnRow::Sen68Reset, FnTone::None, "");  // 남의 결과
  checkStatus(withStatus(Action::Sen68Reset, ActionState::Failed), FnRow::Sen68Reset, FnTone::Bad, "실패");
  checkStatus(withStatus(Action::Scd41SelfTest, ActionState::Running), FnRow::SelfTest, FnTone::Busy, "진단 중...");
  checkStatus(withStatus(Action::Scd41SelfTest, ActionState::Done), FnRow::SelfTest, FnTone::Good, "결과: 정상");
  checkStatus(withStatus(Action::Scd41SelfTest, ActionState::Failed, 0x12), FnRow::SelfTest, FnTone::Bad, "결과: 이상 (0x0012)");
  checkStatus(withStatus(Action::Scd41SelfTest, ActionState::Failed), FnRow::SelfTest, FnTone::Bad, "진단을 끝내지 못함");
  checkStatus(withStatus(Action::Scd41FactoryReset, ActionState::Done), FnRow::FactoryReset, FnTone::Good, "성공");
  // 가열 건조: 끝난 뒤 남은 시간, 다 지나면 성공
  sensors::FunctionsView h = withStatus(Action::Sht45Heat, ActionState::Done);
  h.sht45_hold_left_s = 272;
  checkStatus(h, FnRow::Sht45Heat, FnTone::Busy, "남은 시간 4:32");
  h.sht45_hold_left_s = 0;
  checkStatus(h, FnRow::Sht45Heat, FnTone::Good, "성공");
  // 진행 중인 자기 화면에는 막힌 까닭을 따로 안 보임, 응답이 없으면 알림
  TEST_ASSERT_NULL(fnBlockedText(withStatus(Action::Sen68Reset, ActionState::Running), FnRow::Sen68Reset));
  TEST_ASSERT_NULL(fnBlockedText(allPresent(), FnRow::Sen68Reset));
  TEST_ASSERT_EQUAL_STRING("센서 응답 없음", fnBlockedText(sensors::FunctionsView(), FnRow::SelfTest));
  TEST_ASSERT_EQUAL_STRING("속도 이상", fanStateLabel(sensors::FanState::SpeedWarn));
  TEST_ASSERT_EQUAL_STRING("모름", fanStateLabel(sensors::FanState::Unknown));
}

// 메인 복귀 (B1): 진행 중에는 안 돌아가고, 끝난 때부터 다시 셈 (결과를 볼 수 있게)
void test_functions_timeout_waits_for_result() {
  Menu m;
  m.tick(1000, false);
  tap(m, layout::kMenuButton);
  tapItem(m, MenuItem::SensorFn);
  m.setFunctions(allPresent());
  tap(m, fnListRow(FnRow::SelfTest));
  for (uint32_t t = 2000; t <= 60000; t += 1000) {
    m.tick(t, false);
    m.setFunctions(withStatus(sensors::Action::Scd41SelfTest, sensors::ActionState::Running));
  }
  TEST_ASSERT_EQUAL(Page::FnSelfTest, m.page());
  TEST_ASSERT_TRUE(m.setFunctions(withStatus(sensors::Action::Scd41SelfTest, sensors::ActionState::Done)));
  TEST_ASSERT_FALSE(m.tick(60000 + 29000, false));
  TEST_ASSERT_TRUE(m.tick(60000 + 30000, false));
  TEST_ASSERT_EQUAL(Page::Main, m.page());
}

void runSensorPageTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_ignore_values_rows_toggle);
  RUN_TEST(test_temp_source_page);
  RUN_TEST(test_frc_needs_long_press_on_run);
  RUN_TEST(test_frc_cancel_paths);
  RUN_TEST(test_frc_repeat_accelerates_and_clamps);
  RUN_TEST(test_frc_resets_to_default_each_time);
  RUN_TEST(test_altitude_save_and_cancel);
  RUN_TEST(test_i2c_scan_runs_on_enter_and_rescan);
  RUN_TEST(test_i2c_status_speed_buttons);
  RUN_TEST(test_functions_list_navigation);
  RUN_TEST(test_functions_rows_blocked_without_sensor);
  RUN_TEST(test_functions_run_needs_hold_and_available);
  RUN_TEST(test_functions_settings_save_on_tap);
  RUN_TEST(test_functions_status_text);
  RUN_TEST(test_functions_timeout_waits_for_result);
}
