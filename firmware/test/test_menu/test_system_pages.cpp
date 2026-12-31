// 화면·기타 화면: 화면 설정·취침·메인 구성, 화면 칩, 원격 제어, 재부팅·초기화
#include "font_text.h"
#include "menu_test_util.h"

void test_panel_chip_applies_only_by_hold() {
  Menu m;
  m.replacePanel(PanelChoice{0, 0});
  tap(m, layout::kMenuButton);
  tapItem(m, MenuItem::PanelChip);
  const Rect r = layout::kPanelApply;
  TEST_ASSERT_FALSE(m.isHoldButton(r.x + 5, r.y + 5));  // 바꾼 것 없음
  TEST_ASSERT_EQUAL(ActionType::None, hold(m, r).type);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::panelButton(2)).type);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::invertButton(1)).type);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, r).type);
  TEST_ASSERT_TRUE(m.panelChoice() == PanelChoice());  // 저장 값은 그대로
  const Action a = hold(m, r);
  TEST_ASSERT_EQUAL(ActionType::ApplyPanel, a.type);
  TEST_ASSERT_EQUAL(2, a.panel.panel);
  TEST_ASSERT_EQUAL(1, a.panel.invert);
  tap(m, layout::kBack);  // 다시 열면 저장 값부터
  tapItem(m, MenuItem::PanelChip);
  TEST_ASSERT_TRUE(m.panelEdit() == PanelChoice());
  m.setPanelLocked(true, false);  // 빌드에서 고정한 것은 안 골라짐
  tap(m, layout::panelButton(1));
  tap(m, layout::invertButton(2));
  TEST_ASSERT_TRUE(m.panelEdit() == PanelChoice(0, 2));
}

// 원격 제어 (사용자 2026-12-27): 기본 금지, 바로 저장, [지금 멈추기]는 동작 중일 때만
void test_remote_control_page() {
  using namespace layout;
  Menu m = at(MenuItem::Remote);
  TEST_ASSERT_FALSE(m.remoteAllowed());
  TEST_ASSERT_EQUAL_STRING("금지", remoteStateLabel(m.remoteAllowed(), m.remote()));
  // 정한 적 없음: 지금과 같은 쪽도 저장 (빌드 기본값이 바뀌어도 누른 대로), 정한 뒤엔 같은 쪽은 동작 없음
  TEST_ASSERT_EQUAL(ActionType::RemoteChanged, tap(m, kRemoteDeny).type);
  TEST_ASSERT_FALSE(m.remoteAllowed());
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, kRemoteDeny).type);
  m.replaceRemoteAllowed(true, false);  // 시험 펌웨어 기본값 = 허용
  TEST_ASSERT_EQUAL(ActionType::RemoteChanged, tap(m, kRemoteAllow).type);
  TEST_ASSERT_TRUE(m.remoteAllowed());
  m.replaceRemoteAllowed(false, true);
  TEST_ASSERT_EQUAL(ActionType::RemoteChanged, tap(m, kRemoteAllow).type);
  TEST_ASSERT_TRUE(m.remoteAllowed());
  TEST_ASSERT_EQUAL_STRING("허용", remoteStateLabel(m.remoteAllowed(), m.remote()));
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, kRemoteAllow).type);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, kRemoteStop).type);  // 동작 없음
  RemoteView v;
  v.n = 1;
  v.item[0].name = "SEN68 멈춤";
  v.item[0].left_s = 125;
  TEST_ASSERT_TRUE(m.setRemote(v));
  TEST_ASSERT_FALSE(m.setRemote(v));
  v.item[0].left_s = 124;
  TEST_ASSERT_TRUE(m.setRemote(v));  // 초가 바뀌면 다시 그림
  TEST_ASSERT_EQUAL_STRING("제어 중", remoteStateLabel(m.remoteAllowed(), m.remote()));
  TEST_ASSERT_EQUAL(ActionType::RemoteStop, tap(m, kRemoteStop).type);
  TEST_ASSERT_TRUE(m.remoteAllowed());  // 멈추기는 허용을 그대로 둠
  TEST_ASSERT_EQUAL(ActionType::RemoteChanged, tap(m, kRemoteDeny).type);
  TEST_ASSERT_FALSE(m.remoteAllowed());
  char b[24];
  const struct { int s; const char* want; } left[] = {{0, "0초"}, {59, "59초"}, {60, "1분"}, {125, "2분 5초"}, {-3, "0초"}};
  for (const auto& t : left) {
    formatRemoteLeft(b, sizeof b, t.s);
    TEST_ASSERT_EQUAL_STRING(t.want, b);
  }
  // 겹침: 버튼·안내·동작 줄
  TEST_ASSERT_TRUE(kRemoteDeny.x + kRemoteDeny.w <= kRemoteAllow.x && kRemoteDeny.y >= kBack.y + kBack.h);
  TEST_ASSERT_TRUE(kRemoteListY + kRemoteItems * kRemoteListH <= kRemoteStop.y && kRemoteStop.y + kRemoteStop.h <= kHeight);
  for (const char* s : kRemoteNote) TEST_ASSERT_TRUE_MESSAGE(8 + textWidthPx(s, 14) <= kWidth, s);
}

void test_panel_confirm_holds_the_screen() {
  Menu m;
  TEST_ASSERT_FALSE(m.setPanelConfirm(0));
  TEST_ASSERT_TRUE(m.setPanelConfirm(30));
  TEST_ASSERT_EQUAL(Page::PanelConfirm, m.page());
  TEST_ASSERT_FALSE(m.setPanelConfirm(30));
  TEST_ASSERT_TRUE(m.setPanelConfirm(29));  // 초가 바뀌면 다시 그림
  tap(m, layout::kBack);
  m.tick(3600000u, false);
  TEST_ASSERT_EQUAL(Page::PanelConfirm, m.page());
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, Rect{100, 80, 20, 20}).type);
  TEST_ASSERT_EQUAL(ActionType::KeepPanel, tap(m, layout::kPanelKeep).type);
  TEST_ASSERT_EQUAL(Page::Main, m.page());
  TEST_ASSERT_FALSE(m.setPanelConfirm(0));
  m.setPanelConfirm(5);
  TEST_ASSERT_TRUE(m.setPanelConfirm(0));  // 대기가 끝나면 메인
  TEST_ASSERT_EQUAL(Page::Main, m.page());
}

// --- 화면 설정 -------------------------------------------------------------

void test_display_toggle_and_steppers_save_immediately() {
  Menu m = at(MenuItem::Display);
  Action a = tap(m, layout::kAlwaysOnToggle);
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, a.type);
  TEST_ASSERT_TRUE(m.settings().always_on);
  a = tap(m, layout::kBrightPlus);
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, a.type);
  TEST_ASSERT_EQUAL(70, m.settings().brightness_pct);
  tap(m, layout::kTimeoutMinus);
  TEST_ASSERT_EQUAL(20, m.settings().screen_timeout_s);
}

void test_display_stepper_clamps_and_reports_no_change_at_limit() {
  Menu m = at(MenuItem::Display);
  for (int i = 1; i <= 30; ++i) rep(m, layout::kBrightPlus, i);
  TEST_ASSERT_EQUAL(100, m.settings().brightness_pct);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kBrightPlus).type);
  for (int i = 0; i < 5; ++i) tap(m, layout::kTimeoutMinus);
  TEST_ASSERT_EQUAL(10, m.settings().screen_timeout_s);
}

void test_touch_cal_start_is_a_tap() {
  Menu m = at(MenuItem::TouchCal);
  TEST_ASSERT_EQUAL(ActionType::RunTouchCal, tap(m, layout::kTouchCalStart).type);
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Menu, m.page());
}

void test_brightness_locked_when_backlight_fixed() {
  Menu m = at(MenuItem::Display);
  m.setBrightnessAdjustable(false);
  const int b = m.settings().brightness_pct;
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kBrightPlus).type);
  TEST_ASSERT_EQUAL(b, m.settings().brightness_pct);
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::kTimeoutPlus).type);
}

// --- 취침 모드 화면 (REQ-UI-38·39, DES-UI-06) ------------------------------------------------
void test_sleep_page_toggle_times_and_back() {
  Menu m = at(MenuItem::Display);
  tap(m, layout::kSleepEntry);
  TEST_ASSERT_EQUAL(Page::Sleep, m.page());
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::kSleepToggle).type);
  TEST_ASSERT_TRUE(m.settings().sleep_enabled);
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::kSleepStartPlus).type);
  TEST_ASSERT_EQUAL(23 * 60 + 10, m.settings().sleep_start_min);
  for (int i = 0; i < 5; ++i) tap(m, layout::kSleepStartPlus);
  TEST_ASSERT_EQUAL(0, m.settings().sleep_start_min);  // 23:50 → 00:00
  tap(m, layout::kSleepStartMinus);
  TEST_ASSERT_EQUAL(23 * 60 + 50, m.settings().sleep_start_min);
  rep(m, layout::kSleepEndPlus, kRepeatFastAfter + 1);  // 오래 누르면 1시간씩
  TEST_ASSERT_EQUAL(8 * 60, m.settings().sleep_end_min);
  tap(m, layout::kSleepBrMinus);
  TEST_ASSERT_EQUAL(5, m.settings().sleep_brightness_pct);
  tap(m, layout::kSleepBrMinus);
  TEST_ASSERT_EQUAL(5, m.settings().sleep_brightness_pct);  // 최소 5
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Display, m.page());  // 뒤로 → 화면 설정
}

void test_sleep_brightness_locked_when_backlight_fixed() {
  Menu m = at(MenuItem::Display);
  m.setBrightnessAdjustable(false);
  tap(m, layout::kSleepEntry);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kSleepBrPlus).type);
  TEST_ASSERT_EQUAL(10, m.settings().sleep_brightness_pct);
}

// --- 메인 화면 구성 (REQ-UI-41, DEC-UI-32) -------------------------------------------------
void test_main_layout_defaults_and_geometry() {
  const Settings st;
  TEST_ASSERT_EQUAL(kLayoutAll, st.main_layout);
  const uint8_t rows[kMainRows] = {kCo2, kPm25, kVoc, kHcho};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(rows, st.main_rows, kMainRows);
  // 선택 줄 = 타일 2~5행과 같은 y·높이, 가로 3~237, 아래 끝은 화면 안
  for (int k = 0; k < kMainRows; ++k) {
    const Rect r = layout::selectRowRect(k), t = layout::tileRect(2 + 2 * k);
    TEST_ASSERT_EQUAL(t.y, r.y);
    TEST_ASSERT_EQUAL(t.h, r.h);
    TEST_ASSERT_EQUAL(3, r.x);
    TEST_ASSERT_EQUAL(237, r.x + r.w);
  }
  TEST_ASSERT_TRUE(layout::selectRowRect(3).y + layout::selectRowRect(3).h <= layout::kMainBottom);
  // 8개를 돌아감: HCHO 다음 = PM1, PM1 이전 = HCHO, 온도·습도는 고를 수 없음
  TEST_ASSERT_EQUAL(kPm1, cycleRowItem(kHcho, 1));
  TEST_ASSERT_EQUAL(kHcho, cycleRowItem(kPm1, -1));
  TEST_ASSERT_FALSE(rowItemValid(kTemp));
  TEST_ASSERT_FALSE(rowItemValid(kRh));
  int id = kPm1;
  for (int i = 0; i < kRowItemCount; ++i) id = cycleRowItem(id, 1);
  TEST_ASSERT_EQUAL(kPm1, id);
}

void test_main_layout_page_navigation_and_cycling() {
  Menu m = at(MenuItem::MainLayout);  // 메뉴 첫 단계 (B6)
  TEST_ASSERT_EQUAL(Page::MainLayout, m.page());
  // 전체 구성이면 줄 </>는 흐리게, 누름 무시
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::layoutRowNext(0)).type);
  TEST_ASSERT_EQUAL(kCo2, m.settings().main_rows[0]);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kLayoutAllBtn).type);  // 이미 전체
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::kLayoutSelBtn).type);
  TEST_ASSERT_EQUAL(kLayoutSelect, m.settings().main_layout);
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::layoutRowNext(0)).type);
  TEST_ASSERT_EQUAL(kPm25, m.settings().main_rows[0]);  // CO2 → PM2.5 (items.h 순서)
  tap(m, layout::layoutRowPrev(0));
  tap(m, layout::layoutRowPrev(0));
  TEST_ASSERT_EQUAL(kPm1, m.settings().main_rows[0]);
  tap(m, layout::layoutRowPrev(0));
  TEST_ASSERT_EQUAL(kHcho, m.settings().main_rows[0]);  // 처음에서 이전 → 마지막
  tap(m, layout::layoutRowNext(3));
  TEST_ASSERT_EQUAL(kPm1, m.settings().main_rows[3]);   // HCHO 다음 → PM1
  TEST_ASSERT_EQUAL(kPm25, m.settings().main_rows[1]);  // 다른 줄은 그대로
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::kLayoutAllBtn).type);
  TEST_ASSERT_EQUAL(kLayoutAll, m.settings().main_layout);
  TEST_ASSERT_EQUAL(kHcho, m.settings().main_rows[0]);  // 전체로 바꿔도 고른 줄은 남음
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Menu, m.page());  // 뒤로 → 메뉴 (B6)
}

void test_select_rows_open_graph_of_chosen_item() {
  Settings st;
  st.main_layout = kLayoutSelect;
  st.main_rows[0] = kNox;
  st.main_rows[1] = kCo;
  st.main_rows[2] = kNox;  // 중복 허용
  st.main_rows[3] = kPm10;
  const int expect[kMainRows] = {kNox, kCo, kNox, kPm10};
  for (int k = 0; k < kMainRows; ++k) {
    Menu m(st);
    tap(m, layout::selectRowRect(k));
    TEST_ASSERT_EQUAL(Page::Graph, m.page());
    TEST_ASSERT_EQUAL(expect[k], m.graphItem());
  }
  // 1행 온도·습도는 그대로 타일
  Menu m(st);
  tap(m, layout::tileRect(kRh));
  TEST_ASSERT_EQUAL(kRh, m.graphItem());
  // 줄의 오른쪽 끝(전체 구성이면 오른쪽 타일 자리)도 그 줄 항목
  Menu m2(st);
  Event e;
  e.type = EventType::Tap;
  e.x = 230;
  e.y = layout::selectRowRect(1).y + 10;
  m2.onTouch(e);
  TEST_ASSERT_EQUAL(kCo, m2.graphItem());
  // 전체 구성이면 같은 자리가 원래 타일 (CO)
  TEST_ASSERT_EQUAL(kCo, mainItemAt(Settings(), 230, layout::tileRect(kCo).y + 10));
  TEST_ASSERT_EQUAL(kPm25, mainItemAt(Settings(), 10, layout::tileRect(kPm25).y + 10));
  TEST_ASSERT_EQUAL(kCo, mainItemAt(st, 10, layout::selectRowRect(1).y + 10));
  TEST_ASSERT_EQUAL(-1, mainItemAt(st, 1, layout::selectRowRect(1).y + 10));  // 가장자리 틈
}

// --- 공장 초기화 (REQ-UI-37, DEC-UI-24): 기기 정보 [공장 초기화] 2초만 -------------------------
void test_factory_reset_needs_hold_on_info() {
  Menu m = at(MenuItem::Info);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kFactoryReset).type);  // 탭으로는 안 됨
  TEST_ASSERT_TRUE(m.isHoldButton(layout::kFactoryReset.x + 10, layout::kFactoryReset.y + 10));
  TEST_ASSERT_EQUAL(ActionType::FactoryReset, hold(m, layout::kFactoryReset).type);
  Menu other = at(MenuItem::Token);  // 다른 화면에서는 같은 자리를 눌러도 공장 초기화 아님
  TEST_ASSERT_TRUE(hold(other, layout::kFactoryReset).type != ActionType::FactoryReset);
}

// 재부팅 (사용자 2026-12-25): 기타 › 재부팅 → 확인 화면 [재부팅] 2초만 (REQ-SYS-05와 같은 방식)
void test_reboot_needs_hold() {
  TEST_ASSERT_EQUAL_STRING("재부팅", menuLabel(MenuItem::Reboot));
  TEST_ASSERT_EQUAL(6, layout::menuGroupOfRow(static_cast<int>(MenuItem::Reboot)));  // 개발자 메뉴 › 기타
  Menu m = at(MenuItem::Reboot);
  TEST_ASSERT_EQUAL(Page::Reboot, m.page());
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kRebootRun).type);  // 탭으로는 안 됨
  TEST_ASSERT_EQUAL(Page::Reboot, m.page());
  TEST_ASSERT_TRUE(m.isHoldButton(layout::kRebootRun.x + 10, layout::kRebootRun.y + 10));
  TEST_ASSERT_FALSE(m.isHoldButton(layout::kRebootRun.x + 10, layout::kRebootRun.y - 20));  // 버튼 밖
  TEST_ASSERT_EQUAL(ActionType::None, hold(m, Rect{40, 60, 160, 20}).type);
  TEST_ASSERT_EQUAL(ActionType::Reboot, hold(m, layout::kRebootRun).type);
  Menu info = at(MenuItem::Info);  // 기기 정보에서는 같은 자리여도 재부팅 아님
  TEST_ASSERT_TRUE(hold(info, layout::kRebootRun).type != ActionType::Reboot);
  Menu back = at(MenuItem::Reboot);
  tap(back, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Menu, back.page());
}

// 화면 돌리기 (사용자 2026-12-29): 켬/끔 바로 저장, 다른 버튼과 안 겹침, 돌린 자리(점대칭)에 다른 버튼이 있어도 메뉴는 그대로
void test_display_flip_toggle() {
  Menu m = at(MenuItem::Display);
  TEST_ASSERT_FALSE(m.settings().screen_flip);
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::kFlipToggle).type);
  TEST_ASSERT_TRUE(m.settings().screen_flip);
  TEST_ASSERT_EQUAL(Page::Display, m.page());
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::kFlipToggle).type);
  TEST_ASSERT_FALSE(m.settings().screen_flip);
  TEST_ASSERT_TRUE(layout::kFlipToggle.y >= layout::kSleepEntry.y + layout::kSleepEntry.h);
  TEST_ASSERT_TRUE(layout::kFlipToggle.y + layout::kFlipToggle.h <= layout::kHeight);
}

// 화면 설정 "복귀 (초)" −/+ : 10~300, 10 단위, 바로 저장
void test_display_menu_timeout_stepper() {
  Menu m = at(MenuItem::Display);
  TEST_ASSERT_EQUAL(30, m.settings().menu_timeout_s);
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::kMenuTimeoutPlus).type);
  TEST_ASSERT_EQUAL(40, m.settings().menu_timeout_s);
  for (int i = 0; i < 40; ++i) tap(m, layout::kMenuTimeoutMinus);
  TEST_ASSERT_EQUAL(10, m.settings().menu_timeout_s);
  rep(m, layout::kMenuTimeoutPlus, kRepeatFastAfter + 1);  // 빠른 반복 100초씩
  TEST_ASSERT_EQUAL(110, m.settings().menu_timeout_s);
  TEST_ASSERT_FALSE(layout::kMenuTimeoutMinus.y < layout::kTimeoutMinus.y + layout::kTimeoutMinus.h);  // 겹치지 않음
  TEST_ASSERT_TRUE(layout::kSleepEntry.y >= layout::kMenuTimeoutMinus.y + layout::kMenuTimeoutMinus.h);
}

void runSystemPageTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_panel_chip_applies_only_by_hold);
  RUN_TEST(test_remote_control_page);
  RUN_TEST(test_panel_confirm_holds_the_screen);
  RUN_TEST(test_display_toggle_and_steppers_save_immediately);
  RUN_TEST(test_display_stepper_clamps_and_reports_no_change_at_limit);
  RUN_TEST(test_touch_cal_start_is_a_tap);
  RUN_TEST(test_brightness_locked_when_backlight_fixed);
  RUN_TEST(test_sleep_page_toggle_times_and_back);
  RUN_TEST(test_sleep_brightness_locked_when_backlight_fixed);
  RUN_TEST(test_main_layout_defaults_and_geometry);
  RUN_TEST(test_main_layout_page_navigation_and_cycling);
  RUN_TEST(test_select_rows_open_graph_of_chosen_item);
  RUN_TEST(test_factory_reset_needs_hold_on_info);
  RUN_TEST(test_reboot_needs_hold);
  RUN_TEST(test_display_menu_timeout_stepper);
  RUN_TEST(test_display_flip_toggle);
}
