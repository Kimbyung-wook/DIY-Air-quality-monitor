// 메뉴 이동: 메뉴 목록·분류·스크롤, 뒤로, 빈 곳 누름, 메인 복귀, 메인 쪽 넘기기
#include "font_text.h"
#include "menu_test_util.h"

// --- 메뉴 ------------------------------------------------------------------

void test_menu_rows_open_pages_and_back_returns() {
  struct { MenuItem item; Page page; } cases[] = {
      {MenuItem::Sensors, Page::Sensors}, {MenuItem::Wifi, Page::Wifi},       {MenuItem::Display, Page::Display},
      {MenuItem::MainLayout, Page::MainLayout},
      {MenuItem::Co2Calibration, Page::Co2Set}, {MenuItem::Altitude, Page::Altitude},
      {MenuItem::Token, Page::Token},     {MenuItem::Info, Page::Info},
      {MenuItem::I2cScan, Page::I2cScan}, {MenuItem::Thresholds, Page::Thresholds}, {MenuItem::Offsets, Page::Offsets},
      {MenuItem::Tuning, Page::Tuning}, {MenuItem::PanelChip, Page::PanelChip}, {MenuItem::Remote, Page::Remote},
      {MenuItem::TouchCal, Page::TouchCal}, {MenuItem::TempSource, Page::TempSource},
      {MenuItem::FontSizes, Page::FontSizes}, {MenuItem::Reboot, Page::Reboot},
      {MenuItem::SensorFn, Page::SensorFn}, {MenuItem::IgnoreValues, Page::IgnoreValues},
      {MenuItem::Clock, Page::Clock},     {MenuItem::EventLog, Page::EventLog},
  };
  for (const auto& c : cases) {
    Menu m = at(c.item);
    TEST_ASSERT_EQUAL(c.page, m.page());
    tap(m, layout::kBack);
    TEST_ASSERT_EQUAL(Page::Menu, m.page());
  }
  Menu m = inMenu();
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Main, m.page());
}

void test_all_menu_items_have_labels_and_fit_one_screen() {
  for (int i = 0; i < static_cast<int>(MenuItem::kCount); ++i) {
    TEST_ASSERT_NOT_NULL(menuLabel(static_cast<MenuItem>(i)));
  }
  const MenuItem ends[2] = {MenuItem::Clock, MenuItem::Reboot}, firsts[2] = {MenuItem::Wifi, MenuItem::Sensors};
  for (int dev = 0; dev < 2; ++dev) {
    const Rect last = row(ends[dev]);
    TEST_ASSERT_EQUAL(last.y + last.h + 4 - layout::kMenuTop, layout::menuContentH(dev));  // 스크롤 한계 = 마지막 줄 끝
    TEST_ASSERT_TRUE(row(firsts[dev]).y >= layout::kBack.y + layout::kBack.h);  // 첫 줄이 [< 메인]과 안 겹침
    TEST_ASSERT_TRUE(row(firsts[dev]).y >= layout::kMenuTitle.y + layout::kMenuTitle.h);
  }
  TEST_ASSERT_EQUAL(366, layout::menuContentH(false));
  TEST_ASSERT_EQUAL(394, layout::menuContentH(true));
}

// 일반·개발자 메뉴 (사용자 2026-12-26): 두 목록을 합치면 전체 항목과 같고 겹침·빠짐 없음, 분류 순서와 머리줄
void test_menu_groups_order_and_headers() {
  const MenuItem normal[] = {MenuItem::Wifi, MenuItem::Token, MenuItem::Display, MenuItem::MainLayout, MenuItem::TouchCal,
                             MenuItem::Thresholds, MenuItem::Offsets, MenuItem::Co2Calibration, MenuItem::Altitude, MenuItem::Clock};
  const int normal_group[] = {0, 0, 1, 1, 1, 2, 2, 2, 2, 3};
  const MenuItem dev[] = {MenuItem::Sensors, MenuItem::SensorFn, MenuItem::IgnoreValues, MenuItem::Tuning, MenuItem::TempSource, MenuItem::I2cScan,
                          MenuItem::Remote, MenuItem::EventLog, MenuItem::Info, MenuItem::FontSizes, MenuItem::PanelChip, MenuItem::Reboot};
  const int dev_group[] = {5, 5, 5, 5, 5, 5, 6, 6, 6, 6, 6, 6};
  const int nn = sizeof normal / sizeof normal[0], nd = sizeof dev / sizeof dev[0];
  TEST_ASSERT_EQUAL(static_cast<int>(MenuItem::kCount), nn + nd + 2);  // + 직결 SDK 빌드에만 있는 연결 방식·API 토큰
  int seen[static_cast<int>(MenuItem::kCount)] = {};
  for (int side = 0; side < 2; ++side) {
    int prev_bottom = layout::kMenuTop;
    for (int k = 0; k < (side ? nd : nn); ++k) {
      const MenuItem item = side ? dev[k] : normal[k];
      const int i = static_cast<int>(item), group = side ? dev_group[k] : normal_group[k];
      ++seen[i];
      TEST_ASSERT_EQUAL(side == 1, layout::menuRowDev(i));
      TEST_ASSERT_EQUAL(group, layout::menuGroupOfRow(i));
      const Rect r = row(item);
      TEST_ASSERT_TRUE(r.y >= prev_bottom);  // 위에서 아래 순서, 줄끼리 겹치지 않음
      if (i == layout::kMenuGroupFirst[group]) {  // 분류 첫 줄이면 바로 위에 머리줄
        TEST_ASSERT_EQUAL(r.y, layout::menuHeadY(group) + layout::kMenuHeadH);
        TEST_ASSERT_TRUE(layout::menuHeadY(group) >= prev_bottom);
      }
      prev_bottom = r.y + r.h;
      // 실제로 그 메뉴에서만 눌림
      Menu m = at(item);
      TEST_ASSERT_TRUE(m.page() != Page::Menu);
      TEST_ASSERT_EQUAL(side == 1, m.devMenu());
    }
  }
  for (int i = 0; i < static_cast<int>(MenuItem::kCount); ++i)
    TEST_ASSERT_EQUAL(i == static_cast<int>(MenuItem::StMode) || i == static_cast<int>(MenuItem::ApiToken) ? 0 : 1, seen[i]);
  const char* const names[layout::kMenuGroupCount] = {"통신", "화면", "센서", "기타", "통신", "센서", "기타"};
  for (int g = 0; g < layout::kMenuGroupCount; ++g) {
    TEST_ASSERT_EQUAL_STRING(names[g], menuGroupLabel(g));
    if (g == layout::kMenuDevGroup) continue;  // 직결 SDK 빌드에만 있음 (test_st_mode_…)
    // 머리줄을 눌러도 아무 화면도 안 열림
    Menu m = inMenu();
    if (g >= layout::kMenuDevGroup) tap(m, layout::kMenuTitle);
    const Rect head{4, layout::menuHeadY(g), layout::kWidth - 8, layout::kMenuHeadH};
    TEST_ASSERT_EQUAL(ActionType::None, tap(m, head).type);
    TEST_ASSERT_EQUAL(Page::Menu, m.page());
  }
}

// 제목 탭 = 일반 ↔ 개발자. 메인에서 열면 늘 일반, 하위 화면에서 뒤로 가면 들어온 쪽
void test_menu_title_switches_dev_menu() {
  TEST_ASSERT_EQUAL(layout::kBack.x + layout::kBack.w, layout::kMenuTitle.x);  // [< 메인]과 겹치지 않음
  Menu m = inMenu();
  TEST_ASSERT_FALSE(m.devMenu());
  drag(m, -1000);
  TEST_ASSERT_TRUE(m.scroll() > 0);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kMenuTitle).type);
  TEST_ASSERT_TRUE(m.devMenu());
  TEST_ASSERT_EQUAL(Page::Menu, m.page());
  TEST_ASSERT_EQUAL(0, m.scroll());
  hold(m, layout::kMenuTitle);  // 길게 누름·밀기로는 안 바뀜
  rep(m, layout::kMenuTitle, 3);
  m.onTouch(ev(EventType::SwipeLeft, layout::kMenuTitle));
  TEST_ASSERT_TRUE(m.devMenu());
  tap(m, layout::kMenuTitle);
  TEST_ASSERT_FALSE(m.devMenu());

  // 개발자 → 하위 → 더 하위 → 뒤로 두 번 = 개발자
  tap(m, layout::kMenuTitle);
  tapItem(m, MenuItem::EventLog);
  TEST_ASSERT_EQUAL(Page::EventLog, m.page());
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Menu, m.page());
  TEST_ASSERT_TRUE(m.devMenu());
  // 일반 › 시각 설정에서 [취소]로 나오면 일반
  tapItem(m, MenuItem::Clock);
  tap(m, layout::kFooterLeft);
  TEST_ASSERT_FALSE(m.devMenu());
  tap(m, layout::kMenuTitle);

  // 메인에 갔다 다시 열면 일반
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Main, m.page());
  tap(m, layout::kMenuButton);
  TEST_ASSERT_EQUAL(Page::Menu, m.page());
  TEST_ASSERT_FALSE(m.devMenu());

  // 화면 꺼짐: 메뉴에서도, 하위 화면에서도
  tap(m, layout::kMenuTitle);
  m.onScreenOff();
  TEST_ASSERT_FALSE(m.devMenu());
  m = at(MenuItem::Info);
  m.onScreenOff();
  tap(m, layout::kMenuButton);
  TEST_ASSERT_FALSE(m.devMenu());

  // 메인 복귀 시간
  Menu t = inMenu();
  t.tick(1000, false);
  tap(t, layout::kMenuTitle);
  TEST_ASSERT_TRUE(t.tick(1000 + 30000, false));
  TEST_ASSERT_EQUAL(Page::Main, t.page());
  TEST_ASSERT_FALSE(t.devMenu());

  // 상태바 바로 가기는 그대로 메인으로
  Menu w;
  tap(w, layout::kWifiIconButton);
  TEST_ASSERT_EQUAL(Page::Wifi, w.page());
  tap(w, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Main, w.page());
}

// 메뉴 목록 스크롤: 끌면 따라가고 한계에서 멈춤, 하위 화면에서 돌아오면 유지, 메인에서 열면 맨 위
void test_menu_scrolls_and_keeps_position() {
  Menu m = inMenu();
  TEST_ASSERT_EQUAL(0, m.scroll());
  const int view = layout::kHeight - layout::kMenuTop, max = layout::menuContentH(false) - view;
  TEST_ASSERT_EQUAL(68, max);
  drag(m, -1000);  // 위로 크게 끌기
  TEST_ASSERT_EQUAL(max, m.scroll());
  Rect last = row(MenuItem::Clock);
  last.y -= m.scroll();
  TEST_ASSERT_EQUAL(layout::kHeight - 4, last.y + last.h);  // 맨 아래 줄이 보임
  tap(m, last);
  TEST_ASSERT_EQUAL(Page::Clock, m.page());
  TEST_ASSERT_EQUAL(0, m.scroll());  // 하위 화면은 자기 스크롤
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Menu, m.page());
  TEST_ASSERT_EQUAL(max, m.scroll());  // 돌아오면 그 자리
  tap(m, layout::kBack);  // 메인
  TEST_ASSERT_EQUAL(Page::Main, m.page());
  tap(m, layout::kMenuButton);
  TEST_ASSERT_EQUAL(0, m.scroll());
  drag(m, 500);  // 아래로 끌어도 0 밑으로 안 감
  TEST_ASSERT_EQUAL(0, m.scroll());
  // 개발자 메뉴 (12줄, 394px)는 96px 움직임. 끝 줄(재부팅)이 눌림
  tap(m, layout::kMenuTitle);
  drag(m, -1000);
  TEST_ASSERT_EQUAL(96, m.scroll());
  const Rect reboot = row(MenuItem::Reboot);
  TEST_ASSERT_EQUAL(layout::kHeight - 4, reboot.y + reboot.h - m.scroll());
  tap(m, Rect{reboot.x, reboot.y - m.scroll(), reboot.w, reboot.h});
  TEST_ASSERT_EQUAL(Page::Reboot, m.page());
}

void test_hold_buttons_only_on_their_pages() {
  Menu m;
  TEST_ASSERT_FALSE(m.isHoldButton(layout::kConfirmRun.x + 5, layout::kConfirmRun.y + 5));
  TEST_ASSERT_EQUAL(ActionType::None, hold(m, layout::kTokenRegen).type);
  TEST_ASSERT_EQUAL(ActionType::None, hold(m, layout::kTokenPair).type);
}

// --- 센서 값 스크롤 ------------------------------------------------------------

void test_sensor_list_scroll_follows_finger_and_clamps() {
  Menu m = at(MenuItem::Sensors);
  m.setScrollContentHeight(500);  // 보이는 높이 282 → 최대 218
  Event e;
  e.type = EventType::Drag;
  e.dy = -50;  // 위로 끌기 → 아래 내용
  m.onTouch(e);
  TEST_ASSERT_EQUAL(50, m.scroll());
  e.dy = -1000;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(218, m.scroll());
  e.dy = 1000;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(0, m.scroll());
  m.setScrollContentHeight(100);  // 짧으면 스크롤 없음
  e.dy = -30;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(0, m.scroll());
}

void test_drag_elsewhere_does_not_scroll() {
  Menu m = at(MenuItem::Display);  // 스크롤 없는 화면 (메뉴 목록·센서 값만 스크롤)
  m.setScrollContentHeight(1000);
  Event e;
  e.type = EventType::Drag;
  e.dy = -40;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(0, m.scroll());
}

// 버튼·줄이 없는 곳: 어느 화면에서도 동작·이동·설정 변경 없음 (onTap을 화면별로 나누기 전에 고정, 리팩토링 R3)
void test_tap_on_empty_place_does_nothing() {
  for (int i = 0; i < static_cast<int>(MenuItem::kCount); ++i) {
    const MenuItem item = static_cast<MenuItem>(i);
    if (item == MenuItem::StMode || item == MenuItem::ApiToken) continue;  // 직결 SDK 빌드만 (아래)
    Menu m = at(item);
    const Page page = m.page();
    for (const Rect& r : {Rect{118, 8, 2, 2}, Rect{0, 318, 2, 2}}) {  // 제목 가운데, 왼쪽 아래 구석
      const Action a = tap(m, r);
      TEST_ASSERT_EQUAL_MESSAGE(ActionType::None, a.type, menuLabel(item));
      TEST_ASSERT_EQUAL_MESSAGE(page, m.page(), menuLabel(item));
    }
  }
  st_mode::Status st;
  Menu s = inMenu();
  s.setStDirect(true, st);
  for (const MenuItem item : {MenuItem::StMode, MenuItem::ApiToken}) {
    tapItem(s, item);
    const Page page = s.page();
    TEST_ASSERT_EQUAL(ActionType::None, tap(s, Rect{118, 8, 2, 2}).type);
    TEST_ASSERT_EQUAL(page, s.page());
    tap(s, layout::kBack);
  }
}

// 스크롤한 목록의 줄이 제목줄 밑으로 들어가도 제목줄을 누르면 그 줄이 눌리지 않음 (리팩토링 R3)
void test_title_bar_hides_scrolled_rows() {
  for (const MenuItem item : {MenuItem::Tuning, MenuItem::Offsets, MenuItem::Sensors}) {
    Menu m = at(item);
    m.setScrollContentHeight(1000);
    const Page page = m.page();
    for (int k = 0; k < 40; ++k) {
      TEST_ASSERT_EQUAL_MESSAGE(ActionType::None, tap(m, Rect{118, 8, 2, 2}).type, menuLabel(item));
      TEST_ASSERT_EQUAL_MESSAGE(page, m.page(), menuLabel(item));
      drag(m, -10);
    }
    TEST_ASSERT_TRUE(m.scroll() > 0);
  }
}

// --- 화면 꺼짐 ------------------------------------------------------------------

void test_screen_off_resets_to_main_and_drops_edit() {
  Menu m = at(MenuItem::Altitude);
  tap(m, layout::kBigPlus);
  m.onScreenOff();
  TEST_ASSERT_EQUAL(Page::Main, m.page());
  TEST_ASSERT_EQUAL(0, m.settings().altitude_m);
  m = at(MenuItem::Co2Calibration);
  tap(m, layout::kFooterRight);
  m.onScreenOff();
  TEST_ASSERT_EQUAL(Page::Main, m.page());
  TEST_ASSERT_EQUAL(ActionType::None, hold(m, layout::kConfirmRun).type);  // 꺼진 뒤 확인 화면이 남지 않음
}

// 글자 크기 보기 (REQ-UI-47): 기타 › 글자 크기 보기, 읽기 전용, 끌어 스크롤 (한계에서 멈춤), 뒤로 → 메뉴
void test_font_sizes_page_scrolls() {
  int sum = 4;
  for (int i = 0; i < layout::kFontRowCount; ++i) sum += layout::kFontRowH[i];
  TEST_ASSERT_EQUAL(sum, layout::kFontContentH);
  Menu m = at(MenuItem::FontSizes);
  TEST_ASSERT_EQUAL(Page::FontSizes, m.page());
  TEST_ASSERT_EQUAL_STRING("글자 크기 보기", menuLabel(MenuItem::FontSizes));
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, Rect{20, 150, 10, 10}).type);  // 내용을 눌러도 아무 일 없음
  TEST_ASSERT_EQUAL(Page::FontSizes, m.page());
  Event e;
  e.type = EventType::Drag;
  e.x = 120;
  e.y = 200;
  e.dy = -1000;
  m.onTouch(e);
  const int over = layout::kFontContentH - (layout::kHeight - layout::kListTop);
  const int max = over > 0 ? over : 0;  // 굵게 줄을 뺀 뒤(DEC-UI-41) 한 화면에 들어감 → 스크롤 0에서 멈춤
  TEST_ASSERT_EQUAL(max, m.scroll());
  e.dy = 1000;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(0, m.scroll());
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Menu, m.page());
}

// --- 메인 복귀 (B1) ------------------------------------------------------------------

// 메인 밖에서 menu_timeout_s 동안 누름이 없으면 메인으로. 편집 중 기준은 저장 안 하고 버림
void test_menu_timeout_returns_to_main_and_cancels_edit() {
  Menu m;
  m.tick(1000, false);
  tap(m, layout::kMenuButton);
  tapItem(m, MenuItem::Thresholds);
  tap(m, layout::thresholdRow(0));
  TEST_ASSERT_EQUAL(Page::ThrEdit, m.page());
  const Threshold before = m.settings().thr[m.thresholdEditItem()];
  rep(m, layout::kThrPlus, 1);  // 편집 중 값만 바뀜
  TEST_ASSERT_FALSE(m.tick(1000 + 29999, false));
  TEST_ASSERT_EQUAL(Page::ThrEdit, m.page());
  TEST_ASSERT_FALSE(m.tick(1000 + 40000, true));  // 누르는 동안은 안 돌아감, 시간 다시 셈
  TEST_ASSERT_FALSE(m.tick(1000 + 69000, false));
  TEST_ASSERT_TRUE(m.tick(1000 + 70000, false));
  TEST_ASSERT_EQUAL(Page::Main, m.page());
  TEST_ASSERT_EQUAL_FLOAT(before.warn[0], m.settings().thr[0].warn[0]);  // 저장 안 됨
  TEST_ASSERT_FALSE(m.tick(1000 + 200000, false));  // 메인에서는 아무 일 없음
}

// Wi-Fi 설정 모드 안내·허브 연결 창이 열린 토큰 화면은 그대로. 닫히면 시간이 지난 만큼 돌아감
void test_menu_timeout_exemptions() {
  Menu m;
  m.tick(0, false);
  tap(m, layout::kMenuButton);
  tapItem(m, MenuItem::Wifi);
  m.setWifiSetupActive(true);
  TEST_ASSERT_FALSE(m.tick(100000, false));
  TEST_ASSERT_EQUAL(Page::Wifi, m.page());
  m.setWifiSetupActive(false);
  TEST_ASSERT_TRUE(m.tick(100010, false));
  TEST_ASSERT_EQUAL(Page::Main, m.page());
  tap(m, layout::kHubIconButton);  // 토큰 화면 (바로 가기)
  TEST_ASSERT_EQUAL(Page::Token, m.page());
  m.setPairingActive(true);
  TEST_ASSERT_FALSE(m.tick(300000, false));
  m.setPairingActive(false);
  TEST_ASSERT_TRUE(m.tick(300010, false));
  TEST_ASSERT_EQUAL(Page::Main, m.page());
}

// --- 메인 쪽 넘기기 (B2) --------------------------------------------------------------

void test_main_pages_in_select_layout() {
  Settings s;
  TEST_ASSERT_EQUAL(1, mainPageCount(s));  // 전체 구성: 1쪽
  s.main_layout = kLayoutSelect;           // 기본 CO2·PM2.5·VOC·HCHO → 나머지 PM1·CO·PM10·NOx
  TEST_ASSERT_EQUAL(2, mainPageCount(s));
  const int want[] = {kPm1, kCo, kPm10, kNox};
  for (int k = 0; k < kMainRows; ++k) {
    TEST_ASSERT_EQUAL(s.main_rows[k], mainRowItem(s, 0, k));
    TEST_ASSERT_EQUAL(want[k], mainRowItem(s, 1, k));
  }
  s.main_rows[1] = kCo2;  // 중복 → 고른 것 3개, 나머지 5개 → 2쪽 4줄 + 3쪽 1줄
  TEST_ASSERT_EQUAL(3, mainPageCount(s));
  TEST_ASSERT_EQUAL(kPm25, mainRowItem(s, 1, 1));  // PM1·PM2.5·CO·PM10 | NOx
  TEST_ASSERT_EQUAL(kNox, mainRowItem(s, 2, 0));
  TEST_ASSERT_EQUAL(-1, mainRowItem(s, 2, 1));
}

void test_main_page_swipe_tap_and_reset() {
  Settings s;
  s.main_layout = kLayoutSelect;
  Menu m(s);
  m.tick(0, false);
  Event e;
  e.type = EventType::SwipeRight;  // 1쪽에서 더 오른쪽: 그대로
  m.onTouch(e);
  TEST_ASSERT_EQUAL(0, m.mainPage());
  e.type = EventType::SwipeLeft;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(1, m.mainPage());
  m.onTouch(e);  // 마지막 쪽에서 멈춤 (돌지 않음)
  TEST_ASSERT_EQUAL(1, m.mainPage());
  tap(m, layout::selectRowRect(1));  // 2쪽 둘째 줄 = CO
  TEST_ASSERT_EQUAL(Page::Graph, m.page());
  TEST_ASSERT_EQUAL(kCo, m.graphItem());
  tap(m, layout::kBack);  // 그래프에서 돌아오면 보던 쪽
  TEST_ASSERT_EQUAL(Page::Main, m.page());
  TEST_ASSERT_EQUAL(1, m.mainPage());
  TEST_ASSERT_TRUE(m.tick(30000, false));  // 복귀 시간 뒤 1쪽
  TEST_ASSERT_EQUAL(0, m.mainPage());
  m.onTouch(e);
  m.onScreenOff();  // 화면이 꺼져도 1쪽
  TEST_ASSERT_EQUAL(0, m.mainPage());
  Settings all;  // 전체 구성: 스와이프 없음
  Menu a(all);
  a.onTouch(e);
  TEST_ASSERT_EQUAL(0, a.mainPage());
}

void runNavigationTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_menu_rows_open_pages_and_back_returns);
  RUN_TEST(test_all_menu_items_have_labels_and_fit_one_screen);
  RUN_TEST(test_menu_groups_order_and_headers);
  RUN_TEST(test_menu_title_switches_dev_menu);
  RUN_TEST(test_menu_scrolls_and_keeps_position);
  RUN_TEST(test_hold_buttons_only_on_their_pages);
  RUN_TEST(test_sensor_list_scroll_follows_finger_and_clamps);
  RUN_TEST(test_drag_elsewhere_does_not_scroll);
  RUN_TEST(test_tap_on_empty_place_does_nothing);
  RUN_TEST(test_title_bar_hides_scrolled_rows);
  RUN_TEST(test_screen_off_resets_to_main_and_drops_edit);
  RUN_TEST(test_font_sizes_page_scrolls);
  RUN_TEST(test_menu_timeout_returns_to_main_and_cancels_edit);
  RUN_TEST(test_menu_timeout_exemptions);
  RUN_TEST(test_main_pages_in_select_layout);
  RUN_TEST(test_main_page_swipe_tap_and_reset);
}
