// 화면·메뉴 상태 머신(터치), 그래프 이력 단위 테스트 (native): pio test -e native -f test_menu
#include <unity.h>

#include <cmath>
#include <initializer_list>

#include "config_offsets.h"
#include "config_tuning.h"
#include "font_text.h"
#include "graph_history.h"
#include "menu.h"
#include "voltage_history.h"

using namespace ui;
using touch::Event;
using touch::EventType;

void setUp() {}
void tearDown() {}

namespace {

Event ev(EventType t, Rect r, int repeat = 0) {
  Event e;
  e.type = t;
  e.x = r.x + r.w / 2;
  e.y = r.y + r.h / 2;
  e.repeat_count = repeat;
  return e;
}
Action tap(Menu& m, Rect r) { return m.onTouch(ev(EventType::Tap, r)); }
Action hold(Menu& m, Rect r) { return m.onTouch(ev(EventType::LongPress, r)); }
Action rep(Menu& m, Rect r, int n) { return m.onTouch(ev(EventType::Repeat, r, n)); }
Rect row(MenuItem i) { return layout::menuRow(static_cast<int>(i)); }  // 내용 좌표 (스크롤 0)

void drag(Menu& m, int dy) {
  Event e;
  e.type = EventType::Drag;
  e.x = 120;
  e.y = 200;
  e.dy = dy;
  m.onTouch(e);
}

// 그 줄이 있는 메뉴(일반·개발자)로 바꾸고 끌어서 보이게 한 뒤 화면 좌표의 줄
Rect visibleRow(Menu& m, MenuItem i) {
  if (layout::menuRowDev(static_cast<int>(i)) != m.devMenu()) tap(m, layout::kMenuTitle);
  Rect r = layout::menuRow(static_cast<int>(i), m.stAvailable());
  const int top = layout::kMenuTop, bottom = layout::kHeight;
  int y = r.y - m.scroll();
  if (y < top || y + r.h > bottom) {
    drag(m, y < top ? top - y : bottom - (y + r.h));  // 위로 끌면(dy<0) 아래 내용이 보임
  }
  r.y -= m.scroll();
  return r;
}
Action tapItem(Menu& m, MenuItem i) { return tap(m, visibleRow(m, i)); }

Menu inMenu() {
  Menu m;
  tap(m, layout::kMenuButton);
  return m;
}
Menu at(MenuItem item) {
  Menu m = inMenu();
  tapItem(m, item);
  return m;
}

}  // namespace

// --- 메인·그래프 ------------------------------------------------------------

void test_tile_opens_graph_of_that_item() {
  Menu m;
  TEST_ASSERT_EQUAL(Page::Main, m.page());
  tap(m, layout::tileRect(kCo2));
  TEST_ASSERT_EQUAL(Page::Graph, m.page());
  TEST_ASSERT_EQUAL(kCo2, m.graphItem());
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Main, m.page());
  tap(m, layout::tileRect(kHcho));
  TEST_ASSERT_EQUAL(kHcho, m.graphItem());
}

void test_tile_grid_matches_main_order() {
  // 1행 온도·습도, 왼쪽 열 PM1→PM2.5→PM10→NOx, 오른쪽 열 CO2→CO→VOC→HCHO
  TEST_ASSERT_TRUE(layout::tileRect(kTemp).x < layout::tileRect(kRh).x);
  TEST_ASSERT_EQUAL(layout::tileRect(kPm1).x, layout::tileRect(kNox).x);
  TEST_ASSERT_EQUAL(layout::tileRect(kCo2).x, layout::tileRect(kHcho).x);
  TEST_ASSERT_TRUE(layout::tileRect(kPm25).y < layout::tileRect(kPm10).y);
  const Rect last = layout::tileRect(kHcho);
  TEST_ASSERT_TRUE(last.y + last.h <= layout::kMainBottom);
  // 메뉴로 가는 시계 영역은 상태바 안, 타일과 겹치지 않음 (DEC-UI-28)
  TEST_ASSERT_TRUE(layout::kMenuButton.y + layout::kMenuButton.h <= layout::tileRect(0).y);
  // 타일 사이 틈을 누르면 아무 일 없음
  Menu m;
  Event e;
  e.type = EventType::Tap;
  e.x = layout::kTileX0 + layout::kTileW + 1;
  e.y = 40;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(Page::Main, m.page());
}

// 위로 밀면 다음 항목, 아래로 밀면 이전 (REQ-UI-46)
void test_graph_swipe_cycles_items_both_ways() {
  Menu m;
  tap(m, layout::tileRect(kTemp));
  Event e;
  e.type = EventType::SwipeUp;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(kRh, m.graphItem());
  e.type = EventType::SwipeDown;
  m.onTouch(e);
  m.onTouch(e);
  TEST_ASSERT_EQUAL(kHcho, m.graphItem());  // 처음에서 뒤로 → 마지막
  TEST_ASSERT_EQUAL(Page::Graph, m.page());
}

void test_swipe_on_main_does_nothing() {
  Menu m;
  Event e;
  e.type = EventType::SwipeLeft;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(Page::Main, m.page());
}

void test_main_ignores_long_press_and_repeat() {
  Menu m;
  TEST_ASSERT_EQUAL(ActionType::None, hold(m, layout::tileRect(kCo2)).type);
  TEST_ASSERT_EQUAL(ActionType::None, rep(m, layout::kMenuButton, 3).type);
  TEST_ASSERT_EQUAL(Page::Main, m.page());
}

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

// --- 측정 설정·화면 칩 (사용자 2026-12-27) ---------------------------------------------------------

Rect tuneShown(Menu& m, Rect r) {  // 내용 좌표 → 끌어서 보이게 한 화면 좌표
  const int y = r.y - m.scroll();
  if (y < layout::kMenuTop) drag(m, layout::kMenuTop - y);
  if (y + r.h > layout::kHeight) drag(m, layout::kHeight - (y + r.h));
  r.y -= m.scroll();
  return r;
}
Action tapTune(Menu& m, TuneRow r) { return tap(m, tuneShown(m, layout::tuneRow(static_cast<int>(r)))); }

void test_tuning_rows_cycle_and_save() {
  Menu m = at(MenuItem::Tuning);
  TEST_ASSERT_EQUAL(0, tuneChangedCount(m.tuning(), m.settings().scd41_fast));
  TEST_ASSERT_EQUAL(ActionType::TuningChanged, tapTune(m, TuneRow::Scd41Interval).type);
  TEST_ASSERT_TRUE(m.settings().scd41_fast);  // 센서 기능과 같은 값
  TEST_ASSERT_EQUAL(ActionType::TuningChanged, tapTune(m, TuneRow::Scd41Recover).type);
  TEST_ASSERT_FALSE(m.tuning().scd41_recover);
  const struct { TuneRow r; std::initializer_list<int> next; } rows[] = {  // 기본값 다음부터 한 바퀴
      {TuneRow::Sht45Period, {5, 10, 30, 1, 2}},
      {TuneRow::VoltSample, {200, 500, 1000, 100}},
      {TuneRow::Patrol, {300, 10, 30, 60}},
      {TuneRow::PatrolFast, {1000, 5000, 500}}};
  for (const auto& t : rows)
    for (int want : t.next) {
      TEST_ASSERT_EQUAL(ActionType::TuningChanged, tapTune(m, t.r).type);
      TEST_ASSERT_EQUAL(want, m.tuning().*tuneField(t.r));
    }
  TEST_ASSERT_EQUAL(2, tuneChangedCount(m.tuning(), m.settings().scd41_fast));
  // 고정 줄은 누름 없음
  TEST_ASSERT_EQUAL(ActionType::None, tapTune(m, TuneRow::Sen68Period).type);
  TEST_ASSERT_EQUAL(ActionType::None, tapTune(m, TuneRow::Ze07Period).type);
  TEST_ASSERT_EQUAL(30, nextChoice(TuneRow::Patrol, 17));  // 목록에 없는 값
}

void test_tuning_voltage_limits() {
  Menu m = at(MenuItem::Tuning);
  const int i5 = static_cast<int>(TuneRow::V5Low), lo = static_cast<int>(TuneRow::V33Low), hi = static_cast<int>(TuneRow::V33High);
  TEST_ASSERT_EQUAL(ActionType::TuningChanged, tap(m, tuneShown(m, layout::tuneMinus(i5))).type);
  TEST_ASSERT_EQUAL(4590, m.tuning().v5_low_mv);
  TEST_ASSERT_EQUAL(ActionType::TuningChanged, rep(m, tuneShown(m, layout::tunePlus(i5)), kRepeatFastAfter + 1).type);
  TEST_ASSERT_EQUAL(4640, m.tuning().v5_low_mv);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, tuneShown(m, Rect{20, layout::tuneRow(i5).y, 60, 28})).type);  // 이름은 안 눌림
  for (int k = 0; k < 100; ++k) rep(m, tuneShown(m, layout::tunePlus(lo)), kRepeatFastAfter + 1);
  for (int k = 0; k < 100; ++k) rep(m, tuneShown(m, layout::tuneMinus(hi)), kRepeatFastAfter + 1);
  TEST_ASSERT_TRUE(m.tuning().v33_low_mv + kVoltLimitStep <= m.tuning().v33_high_mv);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, tuneShown(m, layout::tuneMinus(hi))).type);  // 끝이면 저장 안 함
}

void test_tuning_matches_config() {
  cfg::Config c;  // 기본값이 양쪽 같음
  TEST_ASSERT_EQUAL(0, tuneChangedCount(cfg::tuningOf(c), c.ui.scd41_fast));
  TEST_ASSERT_TRUE(cfg::panelOf(c) == PanelChoice());
  const struct { TuneRow r; const cfg::IntChoices* k; } lists[] = {
      {TuneRow::Sht45Period, &cfg::kSht45PeriodChoices}, {TuneRow::VoltSample, &cfg::kVoltSampleChoices},
      {TuneRow::Patrol, &cfg::kPatrolChoices}, {TuneRow::PatrolFast, &cfg::kPatrolFastChoices}};
  for (const auto& l : lists) {
    const int* k = nullptr;
    TEST_ASSERT_EQUAL(l.k->n, tuneChoices(l.r, &k));
    for (int i = 0; i < l.k->n; ++i) TEST_ASSERT_EQUAL(l.k->v[i], k[i]);
  }
  Tuning t;
  t.scd41_recover = false;
  t.sht45_period_s = 30;
  t.volt_sample_ms = 500;
  t.i2c_patrol_s = 300;
  t.i2c_patrol_fast_ms = 5000;
  t.v5_low_mv = 4700;
  t.v33_low_mv = 3100;
  t.v33_high_mv = 3500;
  cfg::setTuning(c, t);
  TEST_ASSERT_FALSE(cfg::sanitize(&c));
  const Tuning b = cfg::tuningOf(c);
  TEST_ASSERT_EQUAL(8, tuneChangedCount(b, false));
  TEST_ASSERT_FALSE(b.scd41_recover);
  for (int i = 0; i < kTuneRows; ++i)
    if (int Tuning::*f = tuneField(static_cast<TuneRow>(i))) TEST_ASSERT_EQUAL(t.*f, b.*f);
}

void test_tuning_reset_only_by_hold() {
  Menu m = at(MenuItem::Tuning);
  tapTune(m, TuneRow::Scd41Interval);
  tapTune(m, TuneRow::Sht45Period);
  const Rect r = tuneShown(m, layout::kTuneReset);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, r).type);
  TEST_ASSERT_EQUAL(2, tuneChangedCount(m.tuning(), m.settings().scd41_fast));
  TEST_ASSERT_TRUE(m.isHoldButton(r.x + 5, r.y + 5));
  TEST_ASSERT_EQUAL(ActionType::TuningChanged, hold(m, r).type);
  TEST_ASSERT_EQUAL(0, tuneChangedCount(m.tuning(), m.settings().scd41_fast));
  drag(m, 5000);
  TEST_ASSERT_FALSE(m.isHoldButton(r.x + 5, r.y + 5));  // 스크롤하면 그 자리는 다른 줄
}

void test_tuning_layout() {
  using namespace layout;
  int prev = kMenuTop;
  for (int i = 0; i < kTuneRows; ++i) {
    const Rect r = tuneRow(i);
    TEST_ASSERT_TRUE(r.y >= prev);
    prev = r.y + r.h;
    const TuneRow row = static_cast<TuneRow>(i);
    char v[24];
    formatTuneValue(v, sizeof v, Tuning(), false, row);
    const int left = tuneStepper(row) ? tuneMinus(i).x : kWidth - 12 - textWidthPx(v, 14);
    TEST_ASSERT_TRUE_MESSAGE(12 + textWidthPx(tuneRowLabel(i), 14) + 6 <= left, tuneRowLabel(i));
    if (tuneStepper(row)) TEST_ASSERT_TRUE(tuneMinus(i).x + tuneMinus(i).w + textWidthPx("4.60V", 14) + 4 <= tunePlus(i).x);
  }
  for (int g = 0; g < kTuneGroupCount; ++g) TEST_ASSERT_EQUAL(tuneHeadY(g) + kMenuHeadH, tuneRow(kTuneGroupFirst[g]).y);
  TEST_ASSERT_TRUE(kTuneReset.y >= prev);
  const Rect chip[] = {kBack, panelButton(0), panelButton(1), panelButton(2), invertButton(0), invertButton(1), invertButton(2), kPanelApply};
  for (const Rect& a : chip) {
    TEST_ASSERT_TRUE(a.x + a.w <= kWidth && a.y + a.h <= kHeight);
    for (const Rect& b : chip)
      if (&a != &b) TEST_ASSERT_TRUE(a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y);
  }
}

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

// 스마트싱스 연결 방식 (사용자 2026-12-28)
st_mode::Status stStatus(uint8_t mode, StDirect d = StDirect::Off, StPath p = StPath::None) {
  st_mode::Status v;
  v.mode = mode;
  v.direct = d;
  v.path = p;
  if (d == StDirect::Error) v.retry_in_s = 30;
  return v;
}
Menu withSt(uint8_t mode, StDirect d = StDirect::Off) {
  Settings s;
  s.st_mode = mode;
  Menu m(s);
  m.setStDirect(true, stStatus(mode, d));
  return m;
}

// 직결 SDK가 없는 빌드: 저장된 값이 무엇이든 허브 방식, 메뉴 줄·자리·이름이 예전 그대로
void test_st_mode_hidden_without_sdk() {
  for (uint8_t mode = 0; mode < kStModeCount; ++mode) {
    Settings s;
    s.st_mode = mode;
    Menu m(s);
    TEST_ASSERT_FALSE(m.stAvailable());
    TEST_ASSERT_EQUAL(kStModeHub, m.stMode());
    TEST_ASSERT_EQUAL_STRING("허브 연결", m.itemLabel(MenuItem::Token));
    tap(m, layout::kHubIconButton);
    TEST_ASSERT_EQUAL(Page::Token, m.page());
    TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kTokenDirect).type);
    TEST_ASSERT_EQUAL(Page::Token, m.page());
    tap(m, layout::kBack);
    // 개발자 메뉴 어디를 눌러도 새 화면은 안 열림, 맨 위 줄은 센서 값 확인
    for (int y = layout::kMenuTop; y < layout::kHeight; y += 5) {
      Menu d(s);
      tap(d, layout::kMenuButton);
      tap(d, layout::kMenuTitle);
      tap(d, Rect{118, y, 4, 2});
      TEST_ASSERT_TRUE(d.page() != Page::StMode && d.page() != Page::ApiToken && d.page() != Page::StDirect);
    }
  }
  TEST_ASSERT_EQUAL(layout::kMenuTop + layout::kMenuHeadH, row(MenuItem::Sensors).y);
}

void test_st_mode_dev_menu_with_sdk() {
  const int first = static_cast<int>(MenuItem::StMode), n = static_cast<int>(MenuItem::kCount);
  int bottom = layout::kMenuTop;
  for (int i = first; i < n; ++i) {  // 겹침 없이 위에서 아래로, 모두 눌림
    const Rect r = layout::menuRow(i, true);
    TEST_ASSERT_TRUE(layout::menuRowShown(i, true, true));
    TEST_ASSERT_TRUE(r.y >= bottom);
    bottom = r.y + r.h;
    Menu m = withSt(kStModeAuto);
    tap(m, layout::kMenuButton);
    tapItem(m, static_cast<MenuItem>(i));
    TEST_ASSERT_TRUE(m.page() != Page::Menu);
    tap(m, layout::kBack);
    TEST_ASSERT_EQUAL(Page::Menu, m.page());
    TEST_ASSERT_TRUE(m.devMenu());
  }
  TEST_ASSERT_EQUAL(bottom + 4 - layout::kMenuTop, layout::menuContentH(true, true));
  TEST_ASSERT_EQUAL(366, layout::menuContentH(false, true));  // 일반 메뉴는 그대로
}

void test_st_mode_choice_saves() {
  Menu m = withSt(kStModeAuto);
  tap(m, layout::kMenuButton);
  tapItem(m, MenuItem::StMode);
  TEST_ASSERT_EQUAL(Page::StMode, m.page());
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::stModeRow(kStModeAuto)).type);  // 같은 것
  for (uint8_t mode : {kStModeDirect, kStModeHub, kStModeAuto}) {
    TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::stModeRow(mode)).type);
    TEST_ASSERT_EQUAL(mode, m.settings().st_mode);
    TEST_ASSERT_EQUAL(mode, m.stMode());
    TEST_ASSERT_EQUAL(Page::StMode, m.page());
  }
}

// 허브 연결 줄: 이름과 열리는 화면이 방식에 따라 다름. 뒤로는 연 곳으로
void test_st_mode_hub_row_and_return() {
  const struct { uint8_t mode; const char* label; Page page; } cases[] = {
      {kStModeHub, "허브 연결", Page::Token}, {kStModeAuto, "스마트싱스 연결", Page::Token}, {kStModeDirect, "스마트싱스 직결", Page::StDirect}};
  for (const auto& k : cases) {
    Menu m = withSt(k.mode);
    TEST_ASSERT_EQUAL_STRING(k.label, m.itemLabel(MenuItem::Token));
    TEST_ASSERT_EQUAL_STRING("Wi-Fi 연결", m.itemLabel(MenuItem::Wifi));
    tap(m, layout::kMenuButton);
    tapItem(m, MenuItem::Token);
    TEST_ASSERT_EQUAL(k.page, m.page());
    TEST_ASSERT_EQUAL_STRING("메뉴", m.backLabel());
    tap(m, layout::kBack);
    TEST_ASSERT_EQUAL(Page::Menu, m.page());
    tap(m, layout::kBack);
    tap(m, layout::kHubIconButton);  // 상태바 아이콘
    TEST_ASSERT_EQUAL(k.page, m.page());
    TEST_ASSERT_EQUAL_STRING("메인", m.backLabel());
    tap(m, layout::kTokenDirect);
    TEST_ASSERT_EQUAL(k.mode == kStModeHub ? Page::Token : Page::StDirect, m.page());
  }
  // 상태바 → 허브 연결(자동) → 직결 상태 → 시각 설정 → 되돌아오기
  Menu m = withSt(kStModeAuto, StDirect::Error);
  Snapshot now;
  now.epoch = 1798160000;
  m.setDeviceStatus(now, 540);
  tap(m, layout::kHubIconButton);
  tap(m, layout::kTokenDirect);
  TEST_ASSERT_EQUAL_STRING("연결", m.backLabel());
  tap(m, layout::kStClock);
  TEST_ASSERT_EQUAL(Page::Clock, m.page());
  TEST_ASSERT_EQUAL(2026, m.clockEdit().year);
  TEST_ASSERT_EQUAL(ActionType::SetClock, tap(m, layout::kFooterRight).type);
  TEST_ASSERT_EQUAL(Page::StDirect, m.page());
  tap(m, layout::kStClock);
  tap(m, layout::kFooterLeft);  // 취소도 같은 곳으로
  TEST_ASSERT_EQUAL(Page::StDirect, m.page());
  tap(m, layout::kStClock);
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::StDirect, m.page());
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Token, m.page());
  TEST_ASSERT_EQUAL_STRING("메인", m.backLabel());
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Main, m.page());
  // 화면이 꺼지면 돌아갈 곳도 잊음: 메뉴에서 연 시각 설정은 메뉴로
  tap(m, layout::kHubIconButton);
  tap(m, layout::kTokenDirect);
  m.onScreenOff();
  tap(m, layout::kMenuButton);
  tapItem(m, MenuItem::Clock);
  tap(m, layout::kFooterLeft);
  TEST_ASSERT_EQUAL(Page::Menu, m.page());
}

// [시각 설정]은 손으로 맞추면 나을 수 있는 오류일 때만. 직결 화면엔 2초 버튼(페어링·재생성)이 없음, 토큰 재생성은 API 토큰 화면에
void test_st_direct_and_token_buttons() {
  for (int k = 0; k < st_mode::kDirectCount; ++k) {
    const StDirect d = static_cast<StDirect>(k);
    Menu m = withSt(kStModeDirect, d);
    tap(m, layout::kHubIconButton);
    for (int y = 0; y < layout::kHeight; y += 4)
      for (int x = 0; x < layout::kWidth; x += 4) TEST_ASSERT_FALSE(m.isHoldButton(x, y));
    tap(m, layout::kStClock);
    TEST_ASSERT_EQUAL(d == StDirect::Error ? Page::Clock : Page::StDirect, m.page());
    Snapshot synced;
    synced.time_synced = true;
    Menu t = withSt(kStModeDirect, d);
    t.setDeviceStatus(synced, 540);
    TEST_ASSERT_FALSE(t.stNeedsClock());
  }
  for (uint8_t mode : {kStModeAuto, kStModeHub, kStModeDirect}) {
    Menu m = withSt(mode);
    tap(m, layout::kMenuButton);
    tapItem(m, MenuItem::ApiToken);
    TEST_ASSERT_EQUAL(Page::ApiToken, m.page());
    TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kApiTokenRegen).type);
    TEST_ASSERT_EQUAL(ActionType::RegenerateToken, hold(m, layout::kApiTokenRegen).type);
    TEST_ASSERT_EQUAL(Page::ApiToken, m.page());
  }
}

void test_st_direct_view_change_redraws() {
  Menu m;
  TEST_ASSERT_FALSE(m.setStDirect(false, stStatus(kStModeAuto)));
  TEST_ASSERT_TRUE(m.setStDirect(true, stStatus(kStModeAuto)));
  TEST_ASSERT_FALSE(m.setStDirect(true, stStatus(kStModeAuto)));
  TEST_ASSERT_TRUE(m.setStDirect(true, stStatus(kStModeAuto, StDirect::Error)));
  TEST_ASSERT_TRUE(m.setStDirect(true, stStatus(kStModeAuto, StDirect::Error, StPath::Hub)));
  st_mode::Status te = stStatus(kStModeAuto, StDirect::Error, StPath::Hub);
  te.time_error = true;
  TEST_ASSERT_TRUE(m.setStDirect(true, te));
  // 남은 초는 직결 상태 화면에서만 다시 그림
  st_mode::Status v = stStatus(kStModeDirect, StDirect::Error);
  Menu d = withSt(kStModeDirect, StDirect::Error);
  v.retry_in_s = 9;
  TEST_ASSERT_FALSE(d.setStDirect(true, v));
  TEST_ASSERT_EQUAL(9, d.stDirect().retry_in_s);
  tap(d, layout::kHubIconButton);
  v.retry_in_s = 8;
  TEST_ASSERT_TRUE(d.setStDirect(true, v));
}

void test_st_direct_status_rules() {
  const struct { uint8_t mode; StDirect d; const char* text; LinkStatus color; } r[] = {
      {kStModeAuto, StDirect::Off, "준비됨", LinkStatus::Off},         {kStModeAuto, StDirect::Paused, "멈춤", LinkStatus::Off},
      {kStModeHub, StDirect::Off, "꺼짐", LinkStatus::Off},            {kStModeDirect, StDirect::Connected, "연결됨", LinkStatus::Connected},
      {kStModeDirect, StDirect::Connecting, "연결 중", LinkStatus::On}, {kStModeDirect, StDirect::NeedCred, "등록 필요", LinkStatus::NeedsSetup},
      {kStModeDirect, StDirect::Error, "오류", LinkStatus::Disconnected},
      {kStModeDirect, StDirect::NoWifi, "Wi-Fi 없음", LinkStatus::Disconnected}, {kStModeDirect, StDirect::NoMemory, "메모리 적음", LinkStatus::Disconnected},
      {kStModeDirect, StDirect::OtaPending, "확인 중", LinkStatus::On}, {kStModeDirect, StDirect::Disabled, "꺼짐", LinkStatus::Off}};
  for (const auto& k : r) {
    TEST_ASSERT_EQUAL_STRING(k.text, stDirectText(stStatus(k.mode, k.d)));
    TEST_ASSERT_TRUE_MESSAGE(stDirectStatus(stStatus(k.mode, k.d)) == k.color, k.text);
  }
  // 자동에서 허브를 쓰는 중이면 모자란 것도 회색, 허브도 없으면 빨강 (PM 2026-12-28)
  TEST_ASSERT_TRUE(stDirectStatus(stStatus(kStModeAuto, StDirect::NeedCred, StPath::Hub)) == LinkStatus::Off);
  TEST_ASSERT_TRUE(stDirectStatus(stStatus(kStModeAuto, StDirect::NeedCred)) == LinkStatus::NeedsSetup);
  // 시각 줄: 직결이 켜져 있으면 연결된 뒤 맞춰짐
  const StView on(stStatus(kStModeDirect, StDirect::Connecting)), off(stStatus(kStModeDirect, StDirect::Disabled), false);
  TEST_ASSERT_EQUAL_STRING("맞음", stTimeText(true, false, on));
  TEST_ASSERT_EQUAL_STRING("추정 (연결되면 맞춤)", stTimeText(false, true, on));
  TEST_ASSERT_EQUAL_STRING("모름 (연결되면 맞춤)", stTimeText(false, false, on));
  TEST_ASSERT_EQUAL_STRING("추정", stTimeText(false, true, off));
  TEST_ASSERT_EQUAL_STRING("추정", stTimeText(false, true, stStatus(kStModeDirect, StDirect::Connected)));  // 거절 없이 연결됨
  st_mode::Status te = stStatus(kStModeDirect, StDirect::Error);
  te.retry_in_s = 0;
  te.time_error = true;  // SDK가 다시 접속하므로 재부팅 안내가 아님
  TEST_ASSERT_EQUAL_STRING("시각을 맞추면 다시 연결합니다", stTodo(te).line[1]);
  // [시각 설정]: 서버가 시각으로 거절했거나, 확정이 아닌 채 다시 시도할 오류. 삭제·시작 실패(재부팅해야 풀림)는 아님
  TEST_ASSERT_TRUE(stClockMayHelp(te, true));
  TEST_ASSERT_EQUAL_STRING("서버와 다름", stTimeText(true, false, te));
  TEST_ASSERT_FALSE(stClockMayHelp(StView(te, false), false));
  te.time_error = false;
  TEST_ASSERT_FALSE(stClockMayHelp(te, false));
  te.retry_in_s = 30;
  TEST_ASSERT_TRUE(stClockMayHelp(te, false));
  TEST_ASSERT_FALSE(stClockMayHelp(te, true));
  TEST_ASSERT_EQUAL_STRING("등록 필요", stDirectText(stStatus(kStModeAuto, StDirect::NeedCred, StPath::Hub)));
  const struct { LinkStatus hub; StDirect d; StPath path; const char* want; LinkStatus color; } a[] = {
      {LinkStatus::Connected, StDirect::Off, StPath::Hub, "허브 연결됨", LinkStatus::Connected},
      {LinkStatus::Disconnected, StDirect::Connected, StPath::Direct, "직결 연결됨", LinkStatus::Connected},
      {LinkStatus::Disconnected, StDirect::NeedCred, StPath::None, "연결 안 됨", LinkStatus::Disconnected},
      {LinkStatus::On, StDirect::NeedCred, StPath::None, "켜짐", LinkStatus::On},
      {LinkStatus::NeedsSetup, StDirect::Connecting, StPath::None, "켜짐", LinkStatus::On},
      {LinkStatus::NeedsSetup, StDirect::Error, StPath::None, "연결 안 됨", LinkStatus::Disconnected},
      {LinkStatus::NeedsSetup, StDirect::NeedCred, StPath::None, "설정 필요", LinkStatus::NeedsSetup},
  };
  for (const auto& k : a) {
    const StAutoText t = stAutoText(k.hub, stStatus(kStModeAuto, k.d, k.path));
    TEST_ASSERT_EQUAL_STRING(k.want, t.text);
    TEST_ASSERT_TRUE(t.color == k.color);
  }
  char b[48];
  st_mode::Status v = stStatus(kStModeDirect, StDirect::Error);
  v.retry_in_s = 0;
  TEST_ASSERT_FALSE(stRetryText(b, sizeof b, v));
  TEST_ASSERT_EQUAL_STRING("기기를 재부팅해 보세요", stTodo(v).line[1]);  // 다시 시도하지 않는 오류
  v.retry_in_s = 59;
  TEST_ASSERT_TRUE(stRetryText(b, sizeof b, v));
  TEST_ASSERT_EQUAL_STRING("59초 뒤 다시 시도합니다", b);
  v.retry_in_s = 61;
  stRetryText(b, sizeof b, v);
  TEST_ASSERT_EQUAL_STRING("2분 뒤 다시 시도합니다", b);
  v.direct = StDirect::Connected;
  TEST_ASSERT_FALSE(stRetryText(b, sizeof b, v));
}

// 직결 [켬/끔] (사용자 2026-12-28): 바로 저장, 끄면 모든 상태가 회색 "꺼짐", [시각 설정] 없음
void test_st_direct_toggle() {
  Menu m = withSt(kStModeDirect, StDirect::Error);
  TEST_ASSERT_TRUE(m.settings().st_direct_enabled);
  tap(m, layout::kHubIconButton);
  TEST_ASSERT_TRUE(m.stNeedsClock());
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::kStToggle).type);
  TEST_ASSERT_FALSE(m.settings().st_direct_enabled);
  TEST_ASSERT_EQUAL(Page::StDirect, m.page());
  TEST_ASSERT_FALSE(m.stNeedsClock());
  tap(m, layout::kStClock);
  TEST_ASSERT_EQUAL(Page::StDirect, m.page());
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::kStToggle).type);
  TEST_ASSERT_TRUE(m.stDirect().enabled);
  for (int k = 0; k < st_mode::kDirectCount; ++k)
    for (uint8_t mode : {kStModeAuto, kStModeHub, kStModeDirect}) {
      const StView v(stStatus(mode, static_cast<StDirect>(k)), false);
      TEST_ASSERT_EQUAL_STRING("꺼짐", stDirectText(v));
      TEST_ASSERT_TRUE(stDirectStatus(v) == LinkStatus::Off);
      for (const char* l : stTodo(v).line) TEST_ASSERT_TRUE_MESSAGE(12 + textWidthPx(l, 14) <= layout::kWidth - 4, l);
    }
  TEST_ASSERT_EQUAL_STRING("서버 연결은 재부팅 뒤 끊깁니다", stTodo(StView(stStatus(kStModeDirect, StDirect::Disabled), false, true)).line[1]);
  // 연결된 채 껐을 때만 "재부팅 뒤 끊깁니다"
  for (StDirect d : {StDirect::Connected, StDirect::NeedCred}) {
    Menu c = withSt(kStModeDirect, d);
    tap(c, layout::kHubIconButton);
    tap(c, layout::kStToggle);
    c.setStDirect(true, stStatus(kStModeDirect, StDirect::Disabled));
    TEST_ASSERT_EQUAL(d == StDirect::Connected, c.stDirect().lingering);
  }
  // 자동 줄: 직결을 끄면 허브 상태만
  const StView off(stStatus(kStModeAuto, StDirect::Error), false);
  TEST_ASSERT_EQUAL_STRING("허브 연결됨", stAutoText(LinkStatus::Connected, off).text);
  TEST_ASSERT_EQUAL_STRING("연결 안 됨", stAutoText(LinkStatus::Disconnected, off).text);
  TEST_ASSERT_EQUAL_STRING("설정 필요", stAutoText(LinkStatus::NeedsSetup, off).text);
  TEST_ASSERT_EQUAL_STRING("꺼짐", stAutoText(LinkStatus::Off, off).text);
  TEST_ASSERT_EQUAL_STRING("준비됨", stAutoText(LinkStatus::Off, stStatus(kStModeAuto)).text);
}

// 글자·버튼 겹침: 메뉴 줄 이름과 가장 긴 상태, 자동 화면의 직결 줄, 제목, 고르기 줄, 할 일
void test_st_text_and_touch_fit() {
  using namespace layout;
  const char* right[] = {"허브 연결됨 >", "직결 연결됨 >", "연결 안 됨 >", "등록 필요 >", "메모리 적음 >"};
  for (const char* l : {"스마트싱스 연결", "스마트싱스 직결"}) {
    for (const char* r : right) TEST_ASSERT_TRUE_MESSAGE(12 + textWidthPx(l, 14) + 8 <= kWidth - 12 - textWidthPx(r, 14), r);
    TEST_ASSERT_TRUE(kWidth / 2 - textWidthPx(l, 16) / 2 >= 5 + textWidthPx("< 메뉴", 14) + 4);
  }
  for (int i = 0; i < kStModeCount; ++i) {
    TEST_ASSERT_TRUE(14 + textWidthPx(kStModeNote[i], 14) <= kWidth - 14);
    TEST_ASSERT_TRUE(stModeRow(i).y >= kBack.y + kBack.h && stModeRow(i).y + stModeRow(i).h < 202);  // 아래 "지금 쓰는 길"
  }
  for (int k = 0; k < st_mode::kDirectCount; ++k)
    for (uint8_t mode : {kStModeAuto, kStModeHub, kStModeDirect})
      for (StPath p : {StPath::None, StPath::Hub}) {
        const st_mode::Status v = stStatus(mode, static_cast<StDirect>(k), p);
        const int w = textWidthPx(stDirectText(v), 14) + 20;  // " >"까지
        TEST_ASSERT_TRUE(kTokenDirect.x + 8 + textWidthPx("직결", 14) + 8 + w <= kWidth - 16);
        TEST_ASSERT_TRUE_MESSAGE(12 + textWidthPx("스마트싱스 직결", 14) + 8 + w <= kWidth - 12, stDirectText(v));
        for (const char* l : stTodo(v).line) TEST_ASSERT_TRUE_MESSAGE(12 + textWidthPx(l, 14) <= kWidth - 4, l);
        TEST_ASSERT_TRUE(14 + textWidthPx("직결", 14) + 8 + textWidthPx(stDirectText(v), 14) <= kWidth - 14);  // 연결 방식 줄
        TEST_ASSERT_TRUE(textWidthPx(stDirectText(v), 16) <= kWidth - 24);                                       // 상태 상자
        st_mode::Status far = v;
        far.retry_in_s = 59 * 60;
        char b[48];
        if (stRetryText(b, sizeof b, far)) TEST_ASSERT_TRUE_MESSAGE(12 + textWidthPx(b, 14) <= kWidth - 4, b);
        for (LinkStatus h : {LinkStatus::Off, LinkStatus::On, LinkStatus::NeedsSetup, LinkStatus::Disconnected, LinkStatus::Connected})
          TEST_ASSERT_TRUE(12 + textWidthPx("스마트싱스 연결", 14) + 8 + textWidthPx(stAutoText(h, v).text, 14) + 20 <= kWidth - 12);
      }
  st_mode::Status te = stStatus(kStModeDirect, StDirect::Error);
  te.time_error = true;
  for (const char* l : stTodo(te).line) TEST_ASSERT_TRUE_MESSAGE(12 + textWidthPx(l, 14) <= kWidth - 4, l);
  TEST_ASSERT_TRUE(12 + textWidthPx("시각", 14) + 8 + textWidthPx("추정 (연결되면 맞춤)", 14) <= kWidth - 12);
  TEST_ASSERT_TRUE(kTokenDirect.y >= 106 + 32 && kTokenDirect.y + kTokenDirect.h <= 152 + kTokenAutoShift - 7);  // 상태 상자 ~ 안내 첫 줄
  TEST_ASSERT_TRUE(234 + kTokenAutoShift / 2 + 7 <= kTokenPair.y);
  TEST_ASSERT_TRUE(kHubToggle.y + kHubToggle.h <= kTokenDirect.y);
  TEST_ASSERT_TRUE(kStClock.y >= 190 + 20 + 7 && kStClock.y + kStClock.h <= 284 - 8 && kStClock.h >= 40);
  TEST_ASSERT_TRUE(kApiTokenRegen.y >= 168 + 8 && kApiTokenRegen.h >= 40);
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

// --- 보정 (전압·센서 오프셋, 사용자 2026-12-27) ---------------------------------------------------

Rect offsetRowShown(Menu& m, OffsetItem it) {
  Rect r = layout::offsetRow(static_cast<int>(it));
  const int y = r.y - m.scroll();
  if (y < layout::kMenuTop) drag(m, layout::kMenuTop - y);
  if (y + r.h > layout::kHeight) drag(m, layout::kHeight - (y + r.h));
  r.y -= m.scroll();
  return r;
}
Menu offsetEditor(OffsetItem it) {
  Menu m = at(MenuItem::Offsets);
  tap(m, offsetRowShown(m, it));
  TEST_ASSERT_EQUAL(Page::OffsetEdit, m.page());
  TEST_ASSERT_EQUAL(static_cast<int>(it), m.offsetEditItem());
  return m;
}

void test_offset_rows_layout_and_open() {
  int prev = layout::kMenuTop;
  for (int i = 0; i < kOffsetItems; ++i) {
    const int g = layout::offsetGroupOfRow(i);
    const Rect r = layout::offsetRow(i);
    TEST_ASSERT_TRUE(r.y >= prev);
    if (i == layout::kOffsetGroupFirst[g]) TEST_ASSERT_EQUAL(r.y, layout::offsetHeadY(g) + layout::kMenuHeadH);
    prev = r.y + r.h;
    offsetEditor(static_cast<OffsetItem>(i));  // 모든 줄이 끌어서 보이고 눌림
  }
  TEST_ASSERT_EQUAL(prev + 4 - layout::kMenuTop, layout::kOffsetContentH);
  // 머리줄은 안 눌림, 스크롤은 끝에서 멈춤
  Menu m = at(MenuItem::Offsets);
  tap(m, Rect{4, layout::offsetHeadY(1), 200, layout::kMenuHeadH});
  TEST_ASSERT_EQUAL(Page::Offsets, m.page());
  drag(m, -5000);
  TEST_ASSERT_EQUAL(layout::kOffsetContentH - (layout::kHeight - layout::kMenuTop), m.scroll());
  drag(m, 5000);
  TEST_ASSERT_EQUAL(0, m.scroll());
}

void test_offset_edit_saves_only_on_save() {
  Menu m = offsetEditor(OffsetItem::Co);
  const int scroll = [&] { tap(m, layout::kBack); return m.scroll(); }();
  TEST_ASSERT_TRUE(scroll > 0);  // 취소하면 보던 자리로
  TEST_ASSERT_EQUAL(Page::Offsets, m.page());
  tap(m, offsetRowShown(m, OffsetItem::Co));
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kOffsetMinus).type);
  TEST_ASSERT_EQUAL_FLOAT(-0.1f, m.offsetEdit());
  TEST_ASSERT_EQUAL(0, offsetCount(m.offsets()));  // 아직 저장 안 됨
  m.replaceOffsets(Offsets());                      // 바깥에서 설정이 바뀌어도 편집 값은 그대로
  TEST_ASSERT_EQUAL_FLOAT(-0.1f, m.offsetEdit());
  TEST_ASSERT_EQUAL(ActionType::OffsetsChanged, tap(m, layout::kThrSave).type);
  TEST_ASSERT_EQUAL(Page::Offsets, m.page());
  TEST_ASSERT_EQUAL(scroll, m.scroll());
  TEST_ASSERT_EQUAL_FLOAT(-0.1f, m.offsets().v[static_cast<int>(OffsetItem::Co)]);
  TEST_ASSERT_EQUAL(1, offsetCount(m.offsets()));
  // [0으로]도 [저장]해야 적용
  tap(m, offsetRowShown(m, OffsetItem::Co));
  tap(m, layout::kThrDefault);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, m.offsetEdit());
  TEST_ASSERT_EQUAL(1, offsetCount(m.offsets()));
  tap(m, layout::kThrSave);
  TEST_ASSERT_EQUAL(0, offsetCount(m.offsets()));
  // 화면 꺼짐·메인 복귀 시간: 버림
  for (int how = 0; how < 2; ++how) {
    Menu n = offsetEditor(OffsetItem::V5);
    tap(n, layout::kOffsetPlus);
    if (how == 0) n.onScreenOff();
    else n.tick(3600000u, false);
    TEST_ASSERT_EQUAL(Page::Main, n.page());
    TEST_ASSERT_EQUAL(0, offsetCount(n.offsets()));
  }
}

void test_offset_steps_and_limits() {
  const float step[kOffsetItems] = {1, 1, 0.1f, 0.5f, 1, 0.1f, 0.5f, 1, 10, 0.1f, 0.5f, 0.1f};
  const float limit[kOffsetItems] = {500, 500, 10, 20, 50, 10, 20, 100, 500, 10, 20, 10};
  for (int i = 0; i < kOffsetItems; ++i) {
    Menu m = offsetEditor(static_cast<OffsetItem>(i));
    tap(m, layout::kOffsetPlus);
    TEST_ASSERT_EQUAL_FLOAT(step[i], m.offsetEdit());
    rep(m, layout::kOffsetPlus, kRepeatFastAfter + 1);  // 누르고 있으면 10칸씩 (전압 10mV)
    TEST_ASSERT_EQUAL_FLOAT(11 * step[i], m.offsetEdit());
    for (int k = 0; k < 200; ++k) rep(m, layout::kOffsetPlus, kRepeatFastAfter + 1);
    TEST_ASSERT_EQUAL_FLOAT(limit[i], m.offsetEdit());
    for (int k = 0; k < 200; ++k) rep(m, layout::kOffsetMinus, kRepeatFastAfter + 1);
    TEST_ASSERT_EQUAL_FLOAT(-limit[i], m.offsetEdit());
  }
  // 0.1씩 오가도 정확히 0으로 돌아옴 (개수에 안 남음)
  float v = 0;
  for (int k = 0; k < 37; ++k) v = stepOffset(static_cast<int>(OffsetItem::Sht45Temp), v, 1, 1);
  for (int k = 0; k < 37; ++k) v = stepOffset(static_cast<int>(OffsetItem::Sht45Temp), v, -1, 1);
  TEST_ASSERT_TRUE(v == 0.0f && !std::signbit(v));
}

void test_offset_applied_value() {
  const auto f = [](OffsetItem it, float raw, float off) { return offsetApplied(static_cast<int>(it), raw, off); };
  TEST_ASSERT_FLOAT_WITHIN(0.0005f, 3.191f, f(OffsetItem::V33, 3.310f, -119));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, -1.5f, f(OffsetItem::Sht45Temp, 0.5f, -2.0f));
  TEST_ASSERT_EQUAL_FLOAT(100.0f, f(OffsetItem::Scd41Rh, 95.0f, 20.0f));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, f(OffsetItem::Pm, 3.0f, -5.0f));
  TEST_ASSERT_TRUE(std::isnan(f(OffsetItem::Co2, NAN, 50)));
}

// 저장 필드와 짝: 화면의 범위 끝 값이 저장 범위 안이고(sanitize가 안 고침) 다시 읽으면 같음
void test_offset_config_round_trip() {
  for (int i = 0; i < kOffsetItems; ++i)
    for (float v : {offsetInfo(i).limit, -offsetInfo(i).limit, offsetInfo(i).step}) {
      Offsets o;
      o.v[i] = v;
      cfg::Config c;
      cfg::setOffsets(c, o);
      TEST_ASSERT_FALSE(cfg::sanitize(&c));
      const Offsets back = cfg::offsetsOf(c);
      for (int k = 0; k < kOffsetItems; ++k) TEST_ASSERT_EQUAL_FLOAT_MESSAGE(k == i ? v : 0.0f, back.v[k], offsetInfo(i).title);
    }
}

void test_offset_layout_fits() {
  using namespace layout;
  const Rect all[] = {kBack, kOffsetValues, kOffsetMinus, kOffsetPlus, kThrDefault, kThrSave};
  for (const Rect& a : all) {
    TEST_ASSERT_TRUE(a.x >= 0 && a.x + a.w <= kWidth && a.y + a.h <= kHeight);
    for (const Rect& b : all)
      if (&a != &b) TEST_ASSERT_TRUE(a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y);
  }
  for (int i = 0; i < kOffsetItems; ++i) {
    const OffsetInfo& o = offsetInfo(i);
    // 제목(16, 가운데)이 [< 취소](14, x 5~)와 안 겹침, 안내는 화면 안, 목록 이름과 가장 긴 값이 안 겹침
    TEST_ASSERT_TRUE_MESSAGE(kWidth / 2 - textWidthPx(o.title, 16) / 2 >= 5 + textWidthPx("< 취소", 14) + 4, o.title);
    for (const char* n : o.note)
      if (n != nullptr) TEST_ASSERT_TRUE_MESSAGE(textWidthPx(n, 14) <= kWidth - 8, n);
    TEST_ASSERT_TRUE_MESSAGE(12 + textWidthPx(o.label, 14) + 8 <= kWidth - 12 - textWidthPx("+10.0 ug/m³ >", 14), o.label);
  }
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

// 전압 그래프 (사용자 2026-12-27): 센서 값 확인의 전압 두 줄 → 그래프, 뒤로 → 보던 자리
Menu atSensorsEnd(int content = 560) {
  Menu m;
  m.setScrollContentHeight(content);
  tap(m, layout::kMenuButton);
  tapItem(m, MenuItem::Sensors);
  drag(m, -2000);
  return m;
}
Rect voltOnScreen(const Menu& m, int i, int content = 560) {
  Rect r = layout::voltRow(i, content);
  r.y += layout::kListTop - m.scroll();
  return r;
}

void test_voltage_rows_open_graph_and_back() {
  TEST_ASSERT_EQUAL(static_cast<int>(Page::Sensors), static_cast<int>(parentOf(Page::VoltageGraph)));
  for (int ch = 0; ch < 2; ++ch) {
    Menu m = atSensorsEnd();
    drag(m, 10);  // 맨 끝에서 조금 올라간 자리
    const int scroll = m.scroll();
    TEST_ASSERT_EQUAL(560 - (layout::kHeight - layout::kListTop) - 10, scroll);
    const Rect r = voltOnScreen(m, ch);
    TEST_ASSERT_TRUE(r.y > layout::kListTop && r.y + r.h <= layout::kHeight + 10);
    TEST_ASSERT_EQUAL(ActionType::None, tap(m, r).type);
    TEST_ASSERT_EQUAL(Page::VoltageGraph, m.page());
    TEST_ASSERT_EQUAL(ch, m.voltChannel());
    TEST_ASSERT_EQUAL(0, m.voltPeriod());
    TEST_ASSERT_EQUAL(0, m.graphOffset());
    tap(m, layout::kBack);
    TEST_ASSERT_EQUAL(Page::Sensors, m.page());
    TEST_ASSERT_EQUAL(scroll, m.scroll());
    tap(m, layout::kBack);
    TEST_ASSERT_EQUAL(Page::Menu, m.page());
    TEST_ASSERT_TRUE(m.devMenu());
  }
  // 다른 줄, 열 머리줄, 스크롤 안 한 자리는 그대로
  Menu m = atSensorsEnd();
  Rect r = voltOnScreen(m, 0);
  r.y -= layout::kSensorRowH;  // "전압" 머리줄
  tap(m, r);
  TEST_ASSERT_EQUAL(Page::Sensors, m.page());
  tap(m, Rect{100, 24, 20, 10});
  TEST_ASSERT_EQUAL(Page::Sensors, m.page());
  drag(m, 2000);
  tap(m, voltOnScreen(atSensorsEnd(), 0));
  TEST_ASSERT_EQUAL(Page::Sensors, m.page());
  // 화면이 꺼지면 메인, 다시 열면 맨 위
  Menu off = atSensorsEnd();
  tap(off, voltOnScreen(off, 1));
  off.onScreenOff();
  TEST_ASSERT_EQUAL(Page::Main, off.page());
}

void test_voltage_graph_controls() {
  TEST_ASSERT_EQUAL(power::kVoltPeriods, kVoltPeriodCount);
  TEST_ASSERT_EQUAL(power::kVoltViewPoints, kVoltView);
  TEST_ASSERT_EQUAL(power::kVoltChannels, layout::kVoltRows);
  Menu m = atSensorsEnd();
  tap(m, voltOnScreen(m, 0));
  m.setGraphAvailable(0, 432, 500);  // 다른 그래프의 점 수는 상관없음
  m.setVoltAvailable(0, 160, 1000);
  m.setVoltAvailable(1, 40, 40);
  TEST_ASSERT_EQUAL(100, m.graphMaxOffset());
  Event e;
  e.type = EventType::SwipeRight;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(30, m.graphOffset());
  // 끄는 중 새 1초 점이 들어와도 보던 자리 그대로
  e.type = EventType::Drag;
  e.first = true;
  e.dx = 25;
  m.onTouch(e);
  e.first = false;
  e.dx = 34;  // 198px = 59점
  m.onTouch(e);
  TEST_ASSERT_TRUE(m.graphDragging());
  TEST_ASSERT_EQUAL(40, m.graphOffset());
  m.setVoltAvailable(0, 160, 1001);
  TEST_ASSERT_EQUAL(41, m.graphOffset());
  e.type = EventType::DragEnd;
  m.onTouch(e);
  // 위아래로 밀면 5V ↔ 3.3V, 시간 자리는 그대로
  e.type = EventType::SwipeUp;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(1, m.voltChannel());
  TEST_ASSERT_EQUAL(41, m.graphOffset());
  e.type = EventType::SwipeDown;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(0, m.voltChannel());
  // 기간 버튼 = 지금으로. 기록이 짧으면 안 움직임
  tap(m, layout::periodButton(1));
  TEST_ASSERT_EQUAL(1, m.voltPeriod());
  TEST_ASSERT_EQUAL(0, m.graphOffset());
  TEST_ASSERT_EQUAL(0, m.graphMaxOffset());
  TEST_ASSERT_EQUAL(0, m.graphPeriod());  // 항목 그래프의 기간은 따로
  // 안 만지면 메인으로 (B1)
  m.tick(1000, true);
  m.tick(1000 + static_cast<uint32_t>(m.settings().menu_timeout_s) * 1000u, false);
  TEST_ASSERT_EQUAL(Page::Main, m.page());
}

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

// --- 토큰·Wi-Fi --------------------------------------------------------------

void test_token_regenerate_needs_long_press() {
  Menu m = at(MenuItem::Token);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kTokenRegen).type);
  TEST_ASSERT_TRUE(m.isHoldButton(layout::kTokenRegen.x + 5, layout::kTokenRegen.y + 5));
  TEST_ASSERT_EQUAL(ActionType::RegenerateToken, hold(m, layout::kTokenRegen).type);
  TEST_ASSERT_EQUAL(Page::Token, m.page());
}

// 허브 연결 (REQ-SEC-11, DEC-SEC-06): [허브 연결] 2초만, 탭은 아무것도 안 함. 두 버튼은 겹치지 않고 44px
void test_token_pairing_needs_long_press() {
  Menu m = at(MenuItem::Token);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kTokenPair).type);
  TEST_ASSERT_TRUE(m.isHoldButton(layout::kTokenPair.x + 5, layout::kTokenPair.y + 5));
  TEST_ASSERT_EQUAL(ActionType::OpenPairing, hold(m, layout::kTokenPair).type);
  TEST_ASSERT_EQUAL(Page::Token, m.page());
  TEST_ASSERT_EQUAL(ActionType::OpenPairing, hold(m, layout::kTokenPair).type);  // 다시 누르면 다시 2분
  TEST_ASSERT_TRUE(layout::kTokenPair.x + layout::kTokenPair.w <= layout::kTokenRegen.x);
  TEST_ASSERT_TRUE(layout::kTokenPair.h >= 40 && layout::kTokenRegen.h >= 40);
  TEST_ASSERT_TRUE(layout::kTokenRegen.x + layout::kTokenRegen.w <= layout::kWidth);
  TEST_ASSERT_TRUE(layout::kTokenPair.y + layout::kTokenPair.h <= layout::kHeight);
  tap(m, layout::kBack);  // 뒤로 → 메뉴 (main.cpp가 창을 닫음)
  TEST_ASSERT_EQUAL(Page::Menu, m.page());
  TEST_ASSERT_EQUAL(ActionType::None, hold(m, layout::kTokenPair).type);
}

// 상태바 아이콘 바로 가기 (REQ-UI-42, DEC-UI-33): Wi-Fi 아이콘 → Wi-Fi, 허브 아이콘 → 허브 연결, 뒤로 = 메인
void test_status_bar_icon_shortcuts() {
  TEST_ASSERT_TRUE(layout::kWifiIconButton.x + layout::kWifiIconButton.w <= layout::kHubIconButton.x);
  TEST_ASSERT_TRUE(layout::kHubIconButton.x + layout::kHubIconButton.w <= layout::kMenuButton.x);
  TEST_ASSERT_TRUE(layout::kHubIconX >= layout::kHubIconButton.x &&
                   layout::kHubIconX + 15 <= layout::kHubIconButton.x + layout::kHubIconButton.w);

  Menu m;
  tap(m, layout::kWifiIconButton);
  TEST_ASSERT_EQUAL(Page::Wifi, m.page());
  TEST_ASSERT_TRUE(m.backToMain());
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Main, m.page());
  TEST_ASSERT_FALSE(m.backToMain());

  tap(m, layout::kHubIconButton);
  TEST_ASSERT_EQUAL(Page::Token, m.page());
  TEST_ASSERT_TRUE(m.backToMain());
  TEST_ASSERT_EQUAL(ActionType::OpenPairing, hold(m, layout::kTokenPair).type);  // 바로 허브 연결
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Main, m.page());

  // 메뉴에서 연 화면은 그대로 메뉴로
  Menu w = at(MenuItem::Wifi);
  TEST_ASSERT_FALSE(w.backToMain());
  tap(w, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Menu, w.page());

  // 아이콘 자리는 메인에서만: 다른 화면에서는 뒤로 버튼 (kBack이 0~70을 덮음)
  Menu g = at(MenuItem::Token);
  tap(g, layout::kHubIconButton);
  TEST_ASSERT_EQUAL(Page::Menu, g.page());

  // 바로 가기로 연 화면에서 화면이 꺼지면 메인, 다음에 메뉴로 열면 뒤로 = 메뉴
  Menu s;
  tap(s, layout::kHubIconButton);
  s.onScreenOff();
  TEST_ASSERT_EQUAL(Page::Main, s.page());
  TEST_ASSERT_FALSE(s.backToMain());
}

void test_wifi_buttons() {
  Menu m = at(MenuItem::Wifi);
  TEST_ASSERT_EQUAL(ActionType::WifiReconnect, tap(m, layout::kWifiReconnect).type);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kWifiSetupMode).type);
  TEST_ASSERT_EQUAL(ActionType::None, hold(m, layout::kWifiReconnect).type);
  TEST_ASSERT_EQUAL(ActionType::WifiSetupMode, hold(m, layout::kWifiSetupMode).type);
}

// Wi-Fi·허브 켬/끔 (B11): 탭으로 바뀌고 저장, 끔이면 [다시 연결]·[허브 연결] 막힘, [설정 모드]는 그대로
void test_wifi_hub_toggles() {
  Menu m = at(MenuItem::Wifi);
  TEST_ASSERT_TRUE(m.settings().wifi_enabled);
  Action a = tap(m, layout::kWifiToggle);
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, a.type);
  TEST_ASSERT_FALSE(m.settings().wifi_enabled);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kWifiReconnect).type);
  TEST_ASSERT_EQUAL(ActionType::WifiSetupMode, hold(m, layout::kWifiSetupMode).type);
  m.setWifiSetupActive(true);  // 설정 모드 화면엔 켬/끔 없음
  TEST_ASSERT_NOT_EQUAL(ActionType::SettingsChanged, tap(m, layout::kWifiToggle).type);
  TEST_ASSERT_FALSE(m.settings().wifi_enabled);
  m.setWifiSetupActive(false);
  tap(m, layout::kWifiToggle);
  TEST_ASSERT_TRUE(m.settings().wifi_enabled);
  TEST_ASSERT_EQUAL(ActionType::WifiReconnect, tap(m, layout::kWifiReconnect).type);

  Menu t = at(MenuItem::Token);
  TEST_ASSERT_TRUE(t.settings().hub_enabled);
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(t, layout::kHubToggle).type);
  TEST_ASSERT_FALSE(t.settings().hub_enabled);
  TEST_ASSERT_FALSE(t.isHoldButton(layout::kTokenPair.x + 5, layout::kTokenPair.y + 5));
  TEST_ASSERT_EQUAL(ActionType::None, hold(t, layout::kTokenPair).type);       // 허브 끔: 연결 막힘
  TEST_ASSERT_EQUAL(ActionType::RegenerateToken, hold(t, layout::kTokenRegen).type);  // 재생성은 됨
  tap(t, layout::kHubToggle);
  TEST_ASSERT_TRUE(t.settings().hub_enabled);
  TEST_ASSERT_EQUAL(ActionType::OpenPairing, hold(t, layout::kTokenPair).type);
  // 켬/끔 버튼은 뒤로 버튼·제목줄과 안 겹침
  TEST_ASSERT_TRUE(layout::kWifiToggle.y >= layout::kBarH && layout::kHubToggle.y >= layout::kBarH);
  TEST_ASSERT_TRUE(layout::kWifiToggle.x + layout::kWifiToggle.w <= layout::kWidth);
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

// --- 그래프 기간, I2C 스캔, 터치 보정, Wi-Fi 설정 모드, 밝기 잠금 ---------------------------

void test_graph_period_buttons() {
  Menu m;
  tap(m, layout::tileRect(kCo2));
  TEST_ASSERT_EQUAL(0, m.graphPeriod());
  tap(m, layout::periodButton(2));
  TEST_ASSERT_EQUAL(2, m.graphPeriod());
  m.onTouch(ev(EventType::SwipeUp, layout::tileRect(4)));  // 항목을 바꿔도 기간 유지
  TEST_ASSERT_EQUAL(2, m.graphPeriod());
  TEST_ASSERT_EQUAL(kPm25, m.graphItem());
  tap(m, layout::periodButton(1));
  TEST_ASSERT_EQUAL(1, m.graphPeriod());
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Main, m.page());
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

void test_touch_cal_start_is_a_tap() {
  Menu m = at(MenuItem::TouchCal);
  TEST_ASSERT_EQUAL(ActionType::RunTouchCal, tap(m, layout::kTouchCalStart).type);
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::Menu, m.page());
}

void test_wifi_setup_active_shows_stop_button() {
  Menu m = at(MenuItem::Wifi);
  m.setWifiSetupActive(true);
  TEST_ASSERT_EQUAL(ActionType::WifiSetupStop, tap(m, layout::kApStop).type);
  // 그 밖의 곳을 탭하면 AP 비밀번호·QR 다시 1분 표시 (DEC-SEC-01)
  TEST_ASSERT_EQUAL(ActionType::WifiShowSecret, tap(m, Rect{100, 130, 40, 40}).type);
  TEST_ASSERT_EQUAL(Page::Wifi, m.page());
  TEST_ASSERT_EQUAL(ActionType::None, hold(m, layout::kWifiSetupMode).type);  // 이미 설정 모드
  TEST_ASSERT_FALSE(m.isHoldButton(layout::kWifiSetupMode.x + 50, layout::kWifiSetupMode.y + 5));
  m.setWifiSetupActive(false);
  TEST_ASSERT_EQUAL(ActionType::WifiSetupMode, hold(m, layout::kWifiSetupMode).type);
}

void test_brightness_locked_when_backlight_fixed() {
  Menu m = at(MenuItem::Display);
  m.setBrightnessAdjustable(false);
  const int b = m.settings().brightness_pct;
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kBrightPlus).type);
  TEST_ASSERT_EQUAL(b, m.settings().brightness_pct);
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, tap(m, layout::kTimeoutPlus).type);
}

// --- 경고 기준 표·편집 (REQ-UI-10·12·11·08) -----------------------------------------------

Menu editRow(int row_index) {
  Menu m = at(MenuItem::Thresholds);
  tap(m, layout::thresholdRow(row_index));
  return m;
}

void test_threshold_rows_follow_table_order() {
  TEST_ASSERT_EQUAL(kTemp, thresholdRowItem(0));
  TEST_ASSERT_EQUAL(kPm25, thresholdRowItem(3));
  TEST_ASSERT_EQUAL(kCo2, thresholdRowItem(6));
  TEST_ASSERT_EQUAL(kHcho, thresholdRowItem(9));
  Menu m = editRow(6);
  TEST_ASSERT_EQUAL(Page::ThrEdit, m.page());
  TEST_ASSERT_EQUAL(kCo2, m.thresholdEditItem());
  const Rect last = layout::thresholdRow(kThresholdRows - 1);
  TEST_ASSERT_TRUE(last.y + last.h <= layout::kHeight);
}

// 경고 기준 표 (DEC-UI-38): 머리줄 아래부터 줄, 값 열 두 개가 화면 안, 범위 값 최대 10글자(14px 글꼴 70px)가 들어감
void test_threshold_table_columns_fit() {
  TEST_ASSERT_TRUE(layout::thresholdRow(0).y >= layout::kThrHeadY + layout::kThrHeadH);
  TEST_ASSERT_TRUE(layout::kThrColWarnX + layout::kThrValueColW / 2 <= layout::kThrColDangerX - layout::kThrValueColW / 2);
  TEST_ASSERT_TRUE(layout::kThrColDangerX + layout::kThrValueColW / 2 <= layout::kWidth);
  TEST_ASSERT_TRUE(layout::kThrColWarnX - layout::kThrValueColW / 2 >= layout::kThrColUnitX + 35);  // 단위 "ug/m³" 35px
  TEST_ASSERT_TRUE(layout::kThrValueColW >= 10 * 7);  // "4950~5000*"
}

void test_threshold_edit_adjust_and_save() {
  Menu m = editRow(6);  // CO2 초과 1000 / 2000, 한 칸 50
  tap(m, layout::kThrPlus);
  TEST_ASSERT_EQUAL_FLOAT(1050, m.thresholdEdit().warn[0]);
  TEST_ASSERT_EQUAL_FLOAT(1000, m.settings().thr[kCo2].warn[0]);  // 저장 전에는 그대로
  tap(m, layout::thresholdBox(2, false));  // 위험 상자 선택
  rep(m, layout::kThrMinus, 16);           // 10칸씩: 2000 → 1500
  TEST_ASSERT_EQUAL_FLOAT(1500, m.thresholdEdit().danger[0]);
  Action a = tap(m, layout::kThrSave);
  TEST_ASSERT_EQUAL(ActionType::SettingsChanged, a.type);
  TEST_ASSERT_EQUAL(Page::Thresholds, m.page());
  TEST_ASSERT_EQUAL_FLOAT(1050, m.settings().thr[kCo2].warn[0]);
  TEST_ASSERT_EQUAL_FLOAT(1500, m.settings().thr[kCo2].danger[0]);
}

void test_threshold_save_rejects_looser_danger() {
  Menu m = editRow(6);
  tap(m, layout::thresholdBox(2, false));
  for (int i = 0; i < 25; ++i) tap(m, layout::kThrMinus);  // 위험 2000 → 750 (경고 1000보다 낮음)
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kThrSave).type);
  TEST_ASSERT_EQUAL(Page::ThrEdit, m.page());
  TEST_ASSERT_EQUAL(ThresholdError::DangerLooser, m.thresholdEditError());
  tap(m, layout::kThrPlus);  // 값을 바꾸면 오류 표시 지움
  TEST_ASSERT_EQUAL(ThresholdError::None, m.thresholdEditError());
  tap(m, layout::kThrDefault);
  TEST_ASSERT_TRUE(sameThreshold(defaultThreshold(kCo2), m.thresholdEdit()));
  tap(m, layout::kBack);  // 취소 → 표로, 저장 안 됨
  TEST_ASSERT_EQUAL(Page::Thresholds, m.page());
  TEST_ASSERT_TRUE(sameThreshold(defaultThreshold(kCo2), m.settings().thr[kCo2]));
}

void test_threshold_condition_change_moves_values() {
  Menu m = editRow(0);  // 온도 범위 외 18~28 / 16~32
  TEST_ASSERT_EQUAL(Cond::Out, m.thresholdEdit().cond);
  tap(m, layout::thresholdBox(1, true));  // 경고 위
  tap(m, layout::kThrMinus);
  TEST_ASSERT_EQUAL_FLOAT(27, m.thresholdEdit().warn[1]);
  tap(m, layout::condButton(static_cast<int>(Cond::Over)));  // 범위 → 하나: 위 값을 씀
  TEST_ASSERT_EQUAL(Cond::Over, m.thresholdEdit().cond);
  TEST_ASSERT_EQUAL_FLOAT(27, m.thresholdEdit().warn[0]);
  TEST_ASSERT_EQUAL_FLOAT(32, m.thresholdEdit().danger[0]);
  TEST_ASSERT_EQUAL(0, m.thresholdEditBox());
  tap(m, layout::condButton(static_cast<int>(Cond::In)));  // 하나 → 범위: 기본값이 범위면 기본값
  TEST_ASSERT_EQUAL_FLOAT(18, m.thresholdEdit().warn[0]);
  TEST_ASSERT_EQUAL_FLOAT(28, m.thresholdEdit().warn[1]);
  // 범위 내: 위험(16~32)이 경고(18~28) 안에 있지 않음 → 저장 안 됨
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kThrSave).type);
  TEST_ASSERT_EQUAL(ThresholdError::DangerLooser, m.thresholdEditError());
}

void test_threshold_value_clamps_to_spec() {
  Menu m = editRow(1);  // 습도 0~100
  tap(m, layout::thresholdBox(3, true));  // 위험 위 80
  rep(m, layout::kThrPlus, 20);           // +10씩
  rep(m, layout::kThrPlus, 20);
  rep(m, layout::kThrPlus, 20);
  TEST_ASSERT_EQUAL_FLOAT(100, m.thresholdEdit().danger[1]);
}

void test_validate_threshold_rules() {
  TEST_ASSERT_EQUAL(ThresholdError::None, validateThreshold(kCo2, defaultThreshold(kCo2)));
  for (int i = 0; i < kItemCount; ++i)
    TEST_ASSERT_EQUAL(ThresholdError::None, validateThreshold(i, defaultThreshold(i)));
  TEST_ASSERT_EQUAL(ThresholdError::DangerLooser,
                    validateThreshold(kCo2, Threshold{Cond::Over, {1000, 0}, {900, 0}}));
  TEST_ASSERT_EQUAL(ThresholdError::None, validateThreshold(kCo, Threshold{Cond::Under, {10, 0}, {5, 0}}));
  TEST_ASSERT_EQUAL(ThresholdError::LowAboveHigh, validateThreshold(kRh, Threshold{Cond::Out, {70, 30}, {20, 80}}));
  TEST_ASSERT_EQUAL(ThresholdError::OutOfRange, validateThreshold(kCo2, Threshold{Cond::Over, {100, 0}, {2000, 0}}));
  TEST_ASSERT_EQUAL(ThresholdError::OutOfRange, validateThreshold(kCo2, Threshold{Cond::Over, {NAN, 0}, {2000, 0}}));
  TEST_ASSERT_EQUAL(ThresholdError::None, validateThreshold(kTemp, Threshold{Cond::In, {18, 28}, {20, 26}}));
  Cond c;
  TEST_ASSERT_TRUE(condFromKey("in", &c));
  TEST_ASSERT_EQUAL(Cond::In, c);
  TEST_ASSERT_FALSE(condFromKey("between", &c));
  TEST_ASSERT_EQUAL_STRING("범위 외", condLabel(Cond::Out));
  TEST_ASSERT_EQUAL_STRING("독일 연방환경청(UBA)", thresholdSource(kCo2, true));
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

// --- 시각 설정·점검 기록 (사용자 2026-12-26) ------------------------------------------------------
namespace {

// 1798261500 = 2026-12-26 05:05:00 UTC = 14:05 KST
constexpr uint32_t kNow = 1798261500u;
Snapshot logSnap(LogState st, uint32_t records, bool fs_ok = true, uint32_t epoch = kNow) {
  Snapshot s;
  s.epoch = epoch;
  s.log_state = st;
  s.log_fs_ok = fs_ok;
  s.log_records = records;
  return s;
}
Menu openWith(MenuItem item, const Snapshot& s, int tz = 540) {
  Menu m = inMenu();
  m.setDeviceStatus(s, tz);
  tapItem(m, item);
  return m;
}
void assertClock(int y, int mo, int d, int h, int mi, const LocalDateTime& t) {
  TEST_ASSERT_EQUAL(y, t.year);
  TEST_ASSERT_EQUAL(mo, t.month);
  TEST_ASSERT_EQUAL(d, t.day);
  TEST_ASSERT_EQUAL(h, t.hour);
  TEST_ASSERT_EQUAL(mi, t.minute);
}

}  // namespace

void test_clock_initial_value() {
  assertClock(2026, 12, 26, 14, 5, openWith(MenuItem::Clock, logSnap(LogState::Off, 0)).clockEdit());        // 지금 시각
  assertClock(2026, 12, 26, 0, 5, openWith(MenuItem::Clock, logSnap(LogState::Off, 0), -300).clockEdit());   // 시간대
  Snapshot s = logSnap(LogState::Off, 0, true, 0);
  assertClock(2026, 1, 1, 0, 0, openWith(MenuItem::Clock, s).clockEdit());  // 아무것도 모름
  s.log_last_epoch = kNow - 86400;
  assertClock(2026, 12, 25, 14, 5, openWith(MenuItem::Clock, s).clockEdit());  // 마지막으로 저장된 시각
}

void test_clock_applies_only_on_save() {
  Menu m = openWith(MenuItem::Clock, logSnap(LogState::Off, 0));
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::clockPlus(3)).type);  // 시
  TEST_ASSERT_EQUAL(ActionType::None, rep(m, layout::clockMinus(4), 1).type);
  assertClock(2026, 12, 26, 15, 4, m.clockEdit());
  // 편집 중 상태가 새로 와도 편집 값은 그대로
  m.setDeviceStatus(logSnap(LogState::Off, 0, true, kNow + 600), 540);
  assertClock(2026, 12, 26, 15, 4, m.clockEdit());
  const Action a = tap(m, layout::kFooterRight);
  TEST_ASSERT_EQUAL(ActionType::SetClock, a.type);
  TEST_ASSERT_EQUAL_UINT32(kNow + 3600 - 60, a.epoch);  // UTC
  TEST_ASSERT_EQUAL(Page::Menu, m.page());

  // [취소]·뒤로·화면 꺼짐·메인 복귀 시간: 아무 동작 없음, 다시 열면 지금 시각부터
  for (int how = 0; how < 4; ++how) {
    Menu n = openWith(MenuItem::Clock, logSnap(LogState::Off, 0));
    tap(n, layout::clockPlus(0));
    Action b;
    if (how == 0) b = tap(n, layout::kFooterLeft);
    if (how == 1) b = tap(n, layout::kBack);
    if (how == 2) n.onScreenOff();
    if (how == 3) n.tick(3600000u, false);
    TEST_ASSERT_EQUAL(ActionType::None, b.type);
    TEST_ASSERT_TRUE(n.page() != Page::Clock);
    if (n.page() == Page::Main) tap(n, layout::kMenuButton);
    tapItem(n, MenuItem::Clock);
    assertClock(2026, 12, 26, 14, 5, n.clockEdit());
  }
  Menu h = openWith(MenuItem::Clock, logSnap(LogState::Off, 0));
  TEST_ASSERT_EQUAL(ActionType::None, hold(h, layout::kFooterRight).type);
}

void test_clock_fast_repeat_only_for_minutes() {
  Menu m = openWith(MenuItem::Clock, logSnap(LogState::Off, 0));
  rep(m, layout::clockPlus(4), kRepeatFastAfter + 1);
  assertClock(2026, 12, 26, 14, 15, m.clockEdit());
  rep(m, layout::clockPlus(3), kRepeatFastAfter + 1);
  assertClock(2026, 12, 26, 15, 15, m.clockEdit());
}

void test_clock_buttons_do_not_overlap() {
  for (int i = 0; i < kClockFieldCount; ++i) {
    const Rect a = layout::clockMinus(i), b = layout::clockPlus(i);
    TEST_ASSERT_TRUE(a.x + a.w < b.x && b.x + b.w <= layout::kWidth);
    TEST_ASSERT_TRUE(a.y >= layout::kBack.h);
    if (i > 0) TEST_ASSERT_TRUE(layout::clockMinus(i - 1).y + a.h < a.y);
  }
  TEST_ASSERT_TRUE(layout::clockMinus(kClockFieldCount - 1).y + 26 < layout::kFooterLeft.y);
}

void test_log_buttons_by_state() {
  Menu m = openWith(MenuItem::EventLog, logSnap(LogState::Off, 0, true, 0));  // 시각을 몰라도 시작됨
  TEST_ASSERT_EQUAL(ActionType::LogStart, tap(m, layout::kLogStart).type);
  TEST_ASSERT_EQUAL(Page::EventLog, m.page());
  m.setDeviceStatus(logSnap(LogState::Running, 1), 540);
  TEST_ASSERT_EQUAL(ActionType::LogPause, tap(m, layout::kLogPause).type);
  TEST_ASSERT_EQUAL(ActionType::LogStop, tap(m, layout::kLogStop).type);
  m.setDeviceStatus(logSnap(LogState::Paused, 1), 540);
  TEST_ASSERT_EQUAL(ActionType::LogResume, tap(m, layout::kLogPause).type);
  TEST_ASSERT_EQUAL(ActionType::LogStop, tap(m, layout::kLogStop).type);
  // 저장 공간을 못 쓰면 시작·보기·삭제 없음, 중지·종료는 됨
  m.setDeviceStatus(logSnap(LogState::Off, 1, false), 540);
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, layout::kLogStart).type);
  TEST_ASSERT_FALSE(m.logCanErase());
  tap(m, layout::kLogOpen);
  TEST_ASSERT_EQUAL(Page::EventLog, m.page());
  m.setDeviceStatus(logSnap(LogState::Running, 1, false), 540);
  TEST_ASSERT_EQUAL(ActionType::LogStop, tap(m, layout::kLogStop).type);
}

void test_log_erase_only_by_hold_when_off() {
  Menu m = openWith(MenuItem::EventLog, logSnap(LogState::Off, 12));
  const Rect r = layout::kLogErase;
  TEST_ASSERT_EQUAL(ActionType::None, tap(m, r).type);
  TEST_ASSERT_EQUAL(ActionType::None, rep(m, r, 20).type);
  TEST_ASSERT_TRUE(m.isHoldButton(r.x + 5, r.y + 5));
  TEST_ASSERT_EQUAL(ActionType::LogErase, hold(m, r).type);
  TEST_ASSERT_EQUAL(Page::EventLog, m.page());
  TEST_ASSERT_EQUAL(ActionType::None, hold(m, layout::kLogStart).type);  // 시작은 누름으로 안 됨
  for (LogState st : {LogState::Running, LogState::Paused}) {  // 꺼짐에서만
    m.setDeviceStatus(logSnap(st, 12), 540);
    TEST_ASSERT_FALSE(m.isHoldButton(r.x + 5, r.y + 5));
    TEST_ASSERT_EQUAL(ActionType::None, hold(m, r).type);
  }
  m.setDeviceStatus(logSnap(LogState::Off, 0), 540);  // 지울 것 없음
  TEST_ASSERT_EQUAL(ActionType::None, hold(m, r).type);
}

namespace {

LogRows answer(const Menu& m, uint32_t total) {  // main이 읽어 준 쪽
  LogRows r;
  r.generation = m.logRequest().generation;
  r.offset = m.logRequest().offset;
  r.total = total;
  return r;
}
Menu inLogView(uint32_t total) {
  Menu m = openWith(MenuItem::EventLog, logSnap(LogState::Running, total));
  tap(m, layout::kLogOpen);
  m.setLogRows(answer(m, total));
  return m;
}
void dragBy(Menu& m, int dy) {
  Event e;
  e.type = EventType::Drag;
  e.x = 120;
  e.y = 200;
  e.dy = dy;
  m.onTouch(e);
}

}  // namespace

void test_log_view_open_and_back() {
  Menu m = openWith(MenuItem::EventLog, logSnap(LogState::Paused, 5));
  LogRows none;
  TEST_ASSERT_FALSE(m.logRowsWanted(none));  // 보기 화면이 아니면 안 읽음
  tap(m, layout::kLogOpen);
  TEST_ASSERT_EQUAL(Page::EventLogView, m.page());
  TEST_ASSERT_TRUE(m.logRowsWanted(none));
  TEST_ASSERT_EQUAL(LogFilter::All, m.logRequest().filter);
  TEST_ASSERT_TRUE(m.logRequest().newest_first);
  const LogRows r = answer(m, 5);
  TEST_ASSERT_FALSE(m.logRowsWanted(r));
  m.setLogRows(r);
  TEST_ASSERT_FALSE(m.logRowsWanted(r));
  tap(m, layout::kLogFilterBtn[2]);
  tap(m, layout::kBack);
  TEST_ASSERT_EQUAL(Page::EventLog, m.page());
  tap(m, layout::kLogOpen);  // 다시 들어오면 처음 상태로 새로 읽음
  TEST_ASSERT_TRUE(m.logRowsWanted(r));
  TEST_ASSERT_EQUAL(LogFilter::All, m.logRequest().filter);
}

void test_log_view_filter_and_order_go_to_top() {
  Menu m = inLogView(500);
  const Rect buttons[] = {layout::kLogFilterBtn[0], layout::kLogFilterBtn[1], layout::kLogFilterBtn[2], layout::kLogFilterBtn[3], layout::kLogOldest, layout::kLogNewest};
  for (const Rect& b : buttons) {
    dragBy(m, -3000);
    TEST_ASSERT_EQUAL(3000, m.scroll());
    TEST_ASSERT_TRUE(m.logRequest().offset > 0);
    const uint32_t gen = m.logRequest().generation;
    tap(m, b);
    TEST_ASSERT_EQUAL(0, m.scroll());
    TEST_ASSERT_EQUAL(0, m.logRequest().offset);
    TEST_ASSERT_EQUAL(gen + 1, m.logRequest().generation);
    m.setLogRows(answer(m, 500));
  }
  tap(m, layout::kLogFilterBtn[2]);
  TEST_ASSERT_EQUAL(LogFilter::I2c, m.logRequest().filter);
  tap(m, layout::kLogOldest);
  TEST_ASSERT_FALSE(m.logRequest().newest_first);
  TEST_ASSERT_EQUAL(LogFilter::I2c, m.logRequest().filter);  // 정렬을 바꿔도 필터 유지
}

// 보이는 줄과 그 앞줄이 늘 읽은 쪽 안에 있고, 끄는 동안 쪽을 드물게만 바꿈
void test_log_view_window_follows_scroll() {
  Menu m = inLogView(500);
  int reads = 0;
  uint32_t off = m.logRequest().offset;
  const int max = 500 * layout::kLogRowH - (layout::kHeight - layout::kLogTop);
  for (int dir : {-1, 1}) {
    for (int k = 0; k < max / 7 + 5; ++k) {
      dragBy(m, 7 * dir);
      const int first = m.scroll() / layout::kLogRowH;
      const int last = (m.scroll() + layout::kHeight - layout::kLogTop - 1) / layout::kLogRowH;
      const int o = static_cast<int>(m.logRequest().offset);
      TEST_ASSERT_TRUE(o <= (first > 0 ? first - 1 : 0) && last < o + kLogRowsMax);
      if (m.logRequest().offset != off) ++reads;
      off = m.logRequest().offset;
    }
    TEST_ASSERT_EQUAL(dir < 0 ? max : 0, m.scroll());
  }
  TEST_ASSERT_TRUE(reads < 2 * 500 / 5);
}

void test_log_view_page_buttons_and_short_list() {
  Menu m = inLogView(500);
  tap(m, layout::kLogPageDown);
  TEST_ASSERT_EQUAL(6 * layout::kLogRowH, m.scroll());
  rep(m, layout::kLogPageDown, kRepeatFastAfter + 1);
  TEST_ASSERT_EQUAL(66 * layout::kLogRowH, m.scroll());
  tap(m, layout::kLogPageUp);
  TEST_ASSERT_EQUAL(60 * layout::kLogRowH, m.scroll());
  // 다른 요청의 늦은 답은 무시
  LogRows old = answer(m, 3);
  --old.generation;
  TEST_ASSERT_FALSE(m.setLogRows(old));
  TEST_ASSERT_EQUAL(60 * layout::kLogRowH, m.scroll());
  for (uint32_t n : {0u, 1u, 6u}) {  // 한 화면 안이면 안 움직임
    Menu s = inLogView(n);
    dragBy(s, -500);
    TEST_ASSERT_EQUAL(0, s.scroll());
    TEST_ASSERT_EQUAL(0, s.logRequest().offset);
  }
}

void test_log_view_buttons_fit() {
  const Rect r[] = {layout::kLogFilterBtn[0], layout::kLogFilterBtn[1], layout::kLogFilterBtn[2], layout::kLogFilterBtn[3],
                    layout::kLogNewest, layout::kLogOldest, layout::kLogPageUp, layout::kLogPageDown};
  for (int i = 0; i < 8; ++i) {
    TEST_ASSERT_TRUE(r[i].w >= 30 && r[i].h >= 22 && r[i].y >= layout::kBack.h && r[i].x + r[i].w <= layout::kWidth);
    TEST_ASSERT_TRUE(r[i].y + r[i].h < layout::kLogTop);
    for (int j = 0; j < i; ++j) TEST_ASSERT_TRUE(r[i].y != r[j].y || r[j].x + r[j].w < r[i].x);
  }
  for (int i = 0; i < kLogFilterCount; ++i)
    TEST_ASSERT_TRUE(textWidthPx(logFilterLabel(static_cast<LogFilter>(i)), 14) <= layout::kLogFilterBtn[i].w - 6);
}

// --- 센서 기능 (0.4.1, 사용자 2026-12-25) ---------------------------------------------------------
namespace {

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

void test_format_local_date_time() {
  char b[16];
  formatLocalDateTime(b, sizeof b, 0, 540);
  TEST_ASSERT_EQUAL_STRING("모름", b);
  formatLocalDateTime(b, sizeof b, 1704067200u, 0);  // 2024-01-01 00:00 UTC
  TEST_ASSERT_EQUAL_STRING("01-01 00:00", b);
  formatLocalDateTime(b, sizeof b, 1704067200u, -180);  // 전날로 넘어감
  TEST_ASSERT_EQUAL_STRING("12-31 21:00", b);
  formatLocalDateTime(b, sizeof b, 1704067200u + 59u * 86400u, 540);  // 윤년 2월 29일
  TEST_ASSERT_EQUAL_STRING("02-29 09:00", b);
  formatLocalDateTime(b, sizeof b, 1704067200u + 60u * 86400u, 0);
  TEST_ASSERT_EQUAL_STRING("03-01 00:00", b);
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

// 그래프 시간 이동 (REQ-UI-51): 끌기 없이 튕긴 스와이프는 반 화면씩, 끝에서 멈춤, 기간 버튼·나가기 = 지금
void test_graph_time_shift() {
  for (int p = 0; p < kPeriodCount; ++p) TEST_ASSERT_EQUAL(hist::periodInfo(p).points, kGraphViewPoints[p]);
  Menu m;
  tap(m, layout::tileRect(kCo2));
  tap(m, layout::periodButton(1));  // 1시간: 한 화면 60점, 반 화면 30
  m.setGraphAvailable(1, 240);      // 4시간분 꽉 참
  TEST_ASSERT_EQUAL(180, m.graphMaxOffset());
  Event e;
  e.type = EventType::SwipeRight;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(30, m.graphOffset());
  for (int i = 0; i < 10; ++i) m.onTouch(e);
  TEST_ASSERT_EQUAL(180, m.graphOffset());  // 맨 끝에서 멈춤
  e.type = EventType::SwipeLeft;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(150, m.graphOffset());
  e.type = EventType::SwipeUp;  // 항목을 바꿔도 시간 위치 유지
  m.onTouch(e);
  TEST_ASSERT_EQUAL(150, m.graphOffset());
  TEST_ASSERT_EQUAL(1, m.graphPeriod());
  e.type = EventType::SwipeLeft;
  for (int i = 0; i < 10; ++i) m.onTouch(e);
  TEST_ASSERT_EQUAL(0, m.graphOffset());  // 지금에서 멈춤

  e.type = EventType::SwipeRight;
  m.onTouch(e);
  tap(m, layout::periodButton(1));  // 같은 기간 버튼 = 지금으로
  TEST_ASSERT_EQUAL(0, m.graphOffset());
  m.onTouch(e);
  tap(m, layout::kBack);
  tap(m, layout::tileRect(kCo2));
  TEST_ASSERT_EQUAL(0, m.graphOffset());  // 다시 들어오면 지금
  m.onTouch(e);
  m.onScreenOff();
  TEST_ASSERT_EQUAL(0, m.graphOffset());  // 화면이 꺼지면 메인, 지금
}

// 기록이 덜 모였을 때: 한 화면 이하면 못 움직임, 넘으면 가장 오래된 점이 왼쪽 끝에 닿는 곳까지 (DEC-UI-43)
void test_graph_time_shift_partial_history() {
  Menu m;
  tap(m, layout::tileRect(kPm25));  // 10분: 한 화면 60, 반 화면 30
  m.setGraphAvailable(0, 60);
  Event e;
  e.type = EventType::SwipeRight;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(0, m.graphOffset());
  TEST_ASSERT_EQUAL(0, m.graphMaxOffset());
  m.setGraphAvailable(0, 75);  // 15점 넘음 → 15까지
  TEST_ASSERT_EQUAL(15, m.graphMaxOffset());
  m.onTouch(e);
  m.onTouch(e);
  TEST_ASSERT_EQUAL(15, m.graphOffset());
  m.setGraphAvailable(0, 50);  // 재부팅 등으로 줄면 한계로 당김
  TEST_ASSERT_EQUAL(0, m.graphOffset());
  tap(m, layout::periodButton(2));  // 24시간: 반 화면 72
  m.setGraphAvailable(2, 432);
  m.onTouch(e);
  TEST_ASSERT_EQUAL(72, m.graphOffset());
  TEST_ASSERT_EQUAL(288, m.graphMaxOffset());
  m.setGraphAvailable(3, 180);  // 30일은 0.3.2에서 뺌: 범위 밖 기간은 무시
  TEST_ASSERT_EQUAL(72, m.graphOffset());
  // 기간 버튼 3개가 화면 안 (x 4~234)
  TEST_ASSERT_TRUE(layout::periodButton(kPeriodCount - 1).x + layout::periodButton(kPeriodCount - 1).w <= 236);
}

namespace {
Event dragEv(int dx, int dy, bool first = false) {
  Event e;
  e.type = EventType::Drag;
  e.x = 120;
  e.y = 180;
  e.dx = dx;
  e.dy = dy;
  e.first = first;
  return e;
}
}  // namespace

// 가로로 끌면 손가락을 따라 점 단위로 이동 (DEC-UI-43): 1시간 = 60점 / 198px → 점 하나 약 3.36px
// 기록이 한 화면(60점)보다 짧으면 끌어도 안 움직이고, 끄는 동안 안내 (DEC-UI-44). 한 화면을 넘으면 넘는 만큼
void test_graph_drag_blocked_when_record_shorter_than_screen() {
  Menu m;
  tap(m, layout::tileRect(kCo2));
  tap(m, layout::periodButton(1));
  m.setGraphAvailable(1, 25);
  TEST_ASSERT_FALSE(m.graphDragBlocked());
  m.onTouch(dragEv(22, 0, true));
  TEST_ASSERT_TRUE(m.graphDragBlocked());
  m.onTouch(dragEv(100, 0));
  TEST_ASSERT_EQUAL(0, m.graphOffset());
  Event e;
  e.type = EventType::DragEnd;
  m.onTouch(e);
  TEST_ASSERT_FALSE(m.graphDragBlocked());
  m.setGraphAvailable(1, 70);  // 10점 넘침 → 10점까지
  m.onTouch(dragEv(22, 0, true));
  TEST_ASSERT_FALSE(m.graphDragBlocked());
  m.onTouch(dragEv(1000, 0));
  TEST_ASSERT_EQUAL(10, m.graphOffset());
}

void test_graph_drag_follows_finger() {
  Menu m;
  tap(m, layout::tileRect(kCo2));
  tap(m, layout::periodButton(1));
  m.setGraphAvailable(1, 240);
  m.onTouch(dragEv(22, 3, true));  // 첫 Drag: 방향만 정함 (20px 문턱은 버림)
  TEST_ASSERT_TRUE(m.graphDragging());
  TEST_ASSERT_EQUAL(0, m.graphOffset());
  m.onTouch(dragEv(10, 0));  // 10px × 59/198 = 2.98 → 3점
  TEST_ASSERT_EQUAL(3, m.graphOffset());
  m.onTouch(dragEv(100, 2));  // 110px → 32.8 → 33점
  TEST_ASSERT_EQUAL(33, m.graphOffset());
  m.onTouch(dragEv(-3, 0));  // 거꾸로 3px: 떨림으로 보고 안 따라감
  TEST_ASSERT_EQUAL(33, m.graphOffset());
  m.onTouch(dragEv(-3, 0));  // 거꾸로 합 6px > 4 → 따라감 (104px → 31점)
  TEST_ASSERT_EQUAL(31, m.graphOffset());
  m.onTouch(dragEv(-1000, 0));  // 지금에서 멈춤
  TEST_ASSERT_EQUAL(0, m.graphOffset());
  m.onTouch(dragEv(5000, 0));  // 가장 옛날에서 멈춤
  TEST_ASSERT_EQUAL(180, m.graphOffset());
  Event e;  // 뗄 때 스와이프가 나가도 반 화면을 더 가지 않음, 끌기 끝
  e.type = EventType::SwipeLeft;
  m.onTouch(e);
  TEST_ASSERT_EQUAL(180, m.graphOffset());
  TEST_ASSERT_FALSE(m.graphDragging());
  // 다음 끌기는 그 자리에서 시작
  m.onTouch(dragEv(-25, 0, true));
  m.onTouch(dragEv(-20, 0));  // 20px → 5.96 → 6점
  TEST_ASSERT_EQUAL(174, m.graphOffset());
  e.type = EventType::DragEnd;
  m.onTouch(e);
  TEST_ASSERT_FALSE(m.graphDragging());
  TEST_ASSERT_EQUAL(174, m.graphOffset());
}

// 처음 방향이 세로면 시간은 안 움직이고 뗄 때 항목을 바꿈. 가로 끌기 뒤 SwipeUp은 무시
void test_graph_drag_axis_lock() {
  Menu m;
  tap(m, layout::tileRect(kCo2));
  m.setGraphAvailable(0, 180);
  m.onTouch(dragEv(5, 21, true));
  TEST_ASSERT_FALSE(m.graphDragging());
  m.onTouch(dragEv(40, 30));
  TEST_ASSERT_EQUAL(0, m.graphOffset());
  Event e;
  e.type = EventType::SwipeUp;
  m.onTouch(e);
  TEST_ASSERT_EQUAL((kCo2 + 1) % kItemCount, m.graphItem());

  m.onTouch(dragEv(21, 4, true));
  m.onTouch(dragEv(30, 40));
  TEST_ASSERT_TRUE(m.graphOffset() > 0);
  m.onTouch(e);  // 가로로 정한 끌기 끝의 SwipeUp: 항목 그대로
  TEST_ASSERT_EQUAL((kCo2 + 1) % kItemCount, m.graphItem());
}

// 끄는 중 새 점이 들어오면 offset을 그만큼 늘려 보던 점이 손가락 밑에 그대로. 끌기 밖·지금(0)에서는 안 늘림
void test_graph_drag_keeps_points_when_new_point_arrives() {
  Menu m;
  tap(m, layout::tileRect(kCo2));
  m.setGraphAvailable(0, 180, 500);  // 10분: 보관 꽉 참 (size는 그대로, 넣은 수만 늚)
  m.onTouch(dragEv(21, 0, true));
  m.onTouch(dragEv(67, 0));  // 67px × 59/198 = 19.96 → 20점
  TEST_ASSERT_EQUAL(20, m.graphOffset());
  m.setGraphAvailable(0, 180, 501);
  TEST_ASSERT_EQUAL(21, m.graphOffset());
  m.onTouch(dragEv(0, 1));  // 손가락은 그대로 → 21 유지 (시작점도 같이 옮김)
  TEST_ASSERT_EQUAL(21, m.graphOffset());
  Event e;
  e.type = EventType::DragEnd;
  m.onTouch(e);
  m.setGraphAvailable(0, 180, 503);  // 끌기 밖: DEC-UI-40대로 지금에서 몇 점 전 유지
  TEST_ASSERT_EQUAL(21, m.graphOffset());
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

// --- 그래프 관성 (B3) -----------------------------------------------------------------

namespace {
// 1시간 그래프 (240점, 최대 180)에서 dt_ms마다 dx px씩 n번 끌고 뗌
Menu flick(int dx, uint32_t dt_ms, int n, uint32_t still_ms = 0) {
  Menu m;
  tap(m, layout::tileRect(kCo2));
  tap(m, layout::periodButton(1));
  m.setGraphAvailable(1, 240);
  uint32_t t = 1000;
  m.tick(t, true);
  m.onTouch(dragEv(22, 0, true));
  for (int i = 0; i < n; ++i) {
    t += dt_ms;
    m.tick(t, true);
    m.onTouch(dragEv(dx, 0));
  }
  t += still_ms + 10;
  m.tick(t, false);
  Event e;
  e.type = EventType::DragEnd;
  m.onTouch(e);
  return m;
}
}  // namespace

// 빠르게 튕기면 떼고 나서도 같은 방향으로 더 가다 멈춤. 다시 누르면 그 자리에서 멈춤
void test_graph_glide_after_fast_flick() {
  Menu m = flick(15, 10, 6);  // 1.5 px/ms, 90px → 27점
  const int at_release = m.graphOffset();
  TEST_ASSERT_EQUAL(27, at_release);
  TEST_ASSERT_TRUE(m.graphGliding());
  uint32_t t = 1100;
  for (int i = 0; i < 100 && m.graphGliding(); ++i) m.tick(t += 20, false);
  TEST_ASSERT_FALSE(m.graphGliding());
  // 1.5px/ms에서 0.004px/ms²로 멈추면 약 281px ≈ 84점 더
  TEST_ASSERT_INT_WITHIN(10, at_release + 84, m.graphOffset());
  // 기록 끝에서 멈춤
  Menu e = flick(30, 10, 6);
  t = 1100;
  for (int i = 0; i < 100 && e.graphGliding(); ++i) e.tick(t += 20, false);
  TEST_ASSERT_EQUAL(180, e.graphOffset());
  // 미끄러지는 중 누르면 멈춤
  Menu p = flick(15, 10, 6);
  p.tick(1100, false);
  p.tick(1120, true);
  TEST_ASSERT_FALSE(p.graphGliding());
}

// 손가락을 멈췄다 떼거나 천천히 끌면 관성 없음 (지금처럼 그 자리, DEC-UI-43)
void test_graph_no_glide_when_finger_stopped() {
  TEST_ASSERT_FALSE(flick(15, 10, 6, 200).graphGliding());
  TEST_ASSERT_FALSE(flick(2, 20, 10).graphGliding());  // 0.1 px/ms
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_tile_opens_graph_of_that_item);
  RUN_TEST(test_tile_grid_matches_main_order);
  RUN_TEST(test_graph_swipe_cycles_items_both_ways);
  RUN_TEST(test_swipe_on_main_does_nothing);
  RUN_TEST(test_main_ignores_long_press_and_repeat);
  RUN_TEST(test_menu_rows_open_pages_and_back_returns);
  RUN_TEST(test_tuning_rows_cycle_and_save);
  RUN_TEST(test_tuning_voltage_limits);
  RUN_TEST(test_tuning_matches_config);
  RUN_TEST(test_tuning_reset_only_by_hold);
  RUN_TEST(test_tuning_layout);
  RUN_TEST(test_panel_chip_applies_only_by_hold);
  RUN_TEST(test_remote_control_page);
  RUN_TEST(test_st_mode_hidden_without_sdk);
  RUN_TEST(test_st_mode_dev_menu_with_sdk);
  RUN_TEST(test_st_mode_choice_saves);
  RUN_TEST(test_st_mode_hub_row_and_return);
  RUN_TEST(test_st_direct_and_token_buttons);
  RUN_TEST(test_st_direct_view_change_redraws);
  RUN_TEST(test_st_direct_status_rules);
  RUN_TEST(test_st_direct_toggle);
  RUN_TEST(test_st_text_and_touch_fit);
  RUN_TEST(test_panel_confirm_holds_the_screen);
  RUN_TEST(test_offset_rows_layout_and_open);
  RUN_TEST(test_offset_edit_saves_only_on_save);
  RUN_TEST(test_offset_steps_and_limits);
  RUN_TEST(test_offset_applied_value);
  RUN_TEST(test_offset_config_round_trip);
  RUN_TEST(test_offset_layout_fits);
  RUN_TEST(test_all_menu_items_have_labels_and_fit_one_screen);
  RUN_TEST(test_clock_initial_value);
  RUN_TEST(test_clock_applies_only_on_save);
  RUN_TEST(test_clock_fast_repeat_only_for_minutes);
  RUN_TEST(test_clock_buttons_do_not_overlap);
  RUN_TEST(test_log_buttons_by_state);
  RUN_TEST(test_log_erase_only_by_hold_when_off);
  RUN_TEST(test_log_view_open_and_back);
  RUN_TEST(test_log_view_filter_and_order_go_to_top);
  RUN_TEST(test_log_view_window_follows_scroll);
  RUN_TEST(test_log_view_page_buttons_and_short_list);
  RUN_TEST(test_log_view_buttons_fit);
  RUN_TEST(test_menu_groups_order_and_headers);
  RUN_TEST(test_menu_title_switches_dev_menu);
  RUN_TEST(test_ignore_values_rows_toggle);
  RUN_TEST(test_menu_scrolls_and_keeps_position);
  RUN_TEST(test_temp_source_page);
  RUN_TEST(test_display_toggle_and_steppers_save_immediately);
  RUN_TEST(test_display_stepper_clamps_and_reports_no_change_at_limit);
  RUN_TEST(test_frc_needs_long_press_on_run);
  RUN_TEST(test_frc_cancel_paths);
  RUN_TEST(test_frc_repeat_accelerates_and_clamps);
  RUN_TEST(test_frc_resets_to_default_each_time);
  RUN_TEST(test_altitude_save_and_cancel);
  RUN_TEST(test_token_regenerate_needs_long_press);
  RUN_TEST(test_token_pairing_needs_long_press);
  RUN_TEST(test_status_bar_icon_shortcuts);
  RUN_TEST(test_wifi_buttons);
  RUN_TEST(test_wifi_hub_toggles);
  RUN_TEST(test_hold_buttons_only_on_their_pages);
  RUN_TEST(test_sensor_list_scroll_follows_finger_and_clamps);
  RUN_TEST(test_drag_elsewhere_does_not_scroll);
  RUN_TEST(test_tap_on_empty_place_does_nothing);
  RUN_TEST(test_title_bar_hides_scrolled_rows);
  RUN_TEST(test_screen_off_resets_to_main_and_drops_edit);
  RUN_TEST(test_graph_period_buttons);
  RUN_TEST(test_i2c_scan_runs_on_enter_and_rescan);
  RUN_TEST(test_i2c_status_speed_buttons);
  RUN_TEST(test_touch_cal_start_is_a_tap);
  RUN_TEST(test_wifi_setup_active_shows_stop_button);
  RUN_TEST(test_brightness_locked_when_backlight_fixed);
  RUN_TEST(test_threshold_rows_follow_table_order);
  RUN_TEST(test_threshold_table_columns_fit);
  RUN_TEST(test_threshold_edit_adjust_and_save);
  RUN_TEST(test_threshold_save_rejects_looser_danger);
  RUN_TEST(test_threshold_condition_change_moves_values);
  RUN_TEST(test_threshold_value_clamps_to_spec);
  RUN_TEST(test_validate_threshold_rules);
  RUN_TEST(test_sleep_page_toggle_times_and_back);
  RUN_TEST(test_sleep_brightness_locked_when_backlight_fixed);
  RUN_TEST(test_main_layout_defaults_and_geometry);
  RUN_TEST(test_main_layout_page_navigation_and_cycling);
  RUN_TEST(test_select_rows_open_graph_of_chosen_item);
  RUN_TEST(test_factory_reset_needs_hold_on_info);
  RUN_TEST(test_reboot_needs_hold);
  RUN_TEST(test_functions_list_navigation);
  RUN_TEST(test_functions_rows_blocked_without_sensor);
  RUN_TEST(test_functions_run_needs_hold_and_available);
  RUN_TEST(test_functions_settings_save_on_tap);
  RUN_TEST(test_functions_status_text);
  RUN_TEST(test_functions_timeout_waits_for_result);
  RUN_TEST(test_format_local_date_time);
  RUN_TEST(test_font_sizes_page_scrolls);
  RUN_TEST(test_graph_time_shift);
  RUN_TEST(test_graph_time_shift_partial_history);
  RUN_TEST(test_graph_drag_follows_finger);
  RUN_TEST(test_graph_drag_axis_lock);
  RUN_TEST(test_graph_drag_blocked_when_record_shorter_than_screen);
  RUN_TEST(test_graph_drag_keeps_points_when_new_point_arrives);
  RUN_TEST(test_menu_timeout_returns_to_main_and_cancels_edit);
  RUN_TEST(test_menu_timeout_exemptions);
  RUN_TEST(test_display_menu_timeout_stepper);
  RUN_TEST(test_display_flip_toggle);
  RUN_TEST(test_main_pages_in_select_layout);
  RUN_TEST(test_main_page_swipe_tap_and_reset);
  RUN_TEST(test_graph_glide_after_fast_flick);
  RUN_TEST(test_voltage_rows_open_graph_and_back);
  RUN_TEST(test_voltage_graph_controls);
  RUN_TEST(test_graph_no_glide_when_finger_stopped);
  return UNITY_END();
}
