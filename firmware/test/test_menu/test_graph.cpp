// 메인 타일과 그래프·전압 그래프: 기간, 끌기, 관성
#include "graph_history.h"
#include "voltage_history.h"
#include "menu_test_util.h"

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

namespace {

// --- 그래프 관성 (B3) -----------------------------------------------------------------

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

void runGraphTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_tile_opens_graph_of_that_item);
  RUN_TEST(test_tile_grid_matches_main_order);
  RUN_TEST(test_graph_swipe_cycles_items_both_ways);
  RUN_TEST(test_swipe_on_main_does_nothing);
  RUN_TEST(test_main_ignores_long_press_and_repeat);
  RUN_TEST(test_graph_period_buttons);
  RUN_TEST(test_graph_time_shift);
  RUN_TEST(test_graph_time_shift_partial_history);
  RUN_TEST(test_graph_drag_follows_finger);
  RUN_TEST(test_graph_drag_axis_lock);
  RUN_TEST(test_graph_drag_blocked_when_record_shorter_than_screen);
  RUN_TEST(test_graph_drag_keeps_points_when_new_point_arrives);
  RUN_TEST(test_graph_glide_after_fast_flick);
  RUN_TEST(test_voltage_rows_open_graph_and_back);
  RUN_TEST(test_voltage_graph_controls);
  RUN_TEST(test_graph_no_glide_when_finger_stopped);
}
