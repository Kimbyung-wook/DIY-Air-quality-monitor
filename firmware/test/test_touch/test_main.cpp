// 터치 제스처 판별 단위 테스트 (native): pio test -e native -f test_touch
#include <unity.h>

#include "touch_gesture.h"

using namespace touch;

void setUp() {}
void tearDown() {}

namespace {

// t부터 t_end 직전까지 step ms마다 같은 상태를 넣고, None이 아닌 이벤트를 모은다
struct Run {
  Event ev[64];
  int n = 0;
};

void feed(GestureDetector& g, Run& r, bool touched, int x, int y, uint32_t t, uint32_t t_end, uint32_t step = 10) {
  for (; t < t_end; t += step) {
    const Event e = g.update(touched, x, y, t);
    if (e.type != EventType::None && r.n < 64) r.ev[r.n++] = e;
  }
}

int count(const Run& r, EventType t) {
  int c = 0;
  for (int i = 0; i < r.n; ++i) c += r.ev[i].type == t;
  return c;
}

}  // namespace

void test_short_tap() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 100, 200, 0, 150);
  TEST_ASSERT_TRUE(g.isPressed());
  feed(g, r, false, 0, 0, 150, 300);
  TEST_ASSERT_EQUAL(1, r.n);
  TEST_ASSERT_EQUAL(EventType::Tap, r.ev[0].type);
  TEST_ASSERT_EQUAL(100, r.ev[0].x);
  TEST_ASSERT_EQUAL(200, r.ev[0].y);
  TEST_ASSERT_FALSE(g.isPressed());
}

void test_glitch_shorter_than_debounce_is_ignored() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 50, 50, 0, 20);  // 20ms만 닿음 (< 30ms)
  feed(g, r, false, 0, 0, 20, 300);
  TEST_ASSERT_EQUAL(0, r.n);
  TEST_ASSERT_FALSE(g.isPressed());
}

void test_dropped_samples_while_pressed_do_not_release() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 80, 80, 0, 100);
  feed(g, r, false, 0, 0, 100, 140);  // 40ms 빠짐 (< 60ms)
  feed(g, r, true, 82, 79, 140, 300);
  TEST_ASSERT_TRUE(g.isPressed());
  TEST_ASSERT_EQUAL(0, r.n);
  feed(g, r, false, 0, 0, 300, 450);
  TEST_ASSERT_EQUAL(1, r.n);
  TEST_ASSERT_EQUAL(EventType::Tap, r.ev[0].type);
}

void test_jitter_within_tolerance_is_still_tap() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 100, 100, 0, 100);
  feed(g, r, true, 115, 88, 100, 200);  // 20px 안
  feed(g, r, false, 0, 0, 200, 300);
  TEST_ASSERT_EQUAL(1, r.n);
  TEST_ASSERT_EQUAL(EventType::Tap, r.ev[0].type);
  TEST_ASSERT_EQUAL(0, count(r, EventType::Drag));
}

void test_swipe_left_and_right() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 200, 150, 0, 60);
  feed(g, r, true, 120, 160, 60, 120);
  feed(g, r, false, 0, 0, 120, 250);
  TEST_ASSERT_EQUAL(1, count(r, EventType::SwipeLeft));
  TEST_ASSERT_EQUAL(0, count(r, EventType::Tap));

  Run r2;
  feed(g, r2, true, 40, 150, 1000, 1060);
  feed(g, r2, true, 130, 140, 1060, 1120);
  feed(g, r2, false, 0, 0, 1120, 1250);
  TEST_ASSERT_EQUAL(1, count(r2, EventType::SwipeRight));
}

void test_mostly_vertical_move_is_drag_not_swipe() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 120, 100, 0, 60);
  feed(g, r, true, 180, 180, 60, 120);  // dx 60, dy 80 → 세로가 큼
  feed(g, r, false, 0, 0, 120, 250);
  TEST_ASSERT_EQUAL(0, count(r, EventType::SwipeLeft) + count(r, EventType::SwipeRight));
  TEST_ASSERT_EQUAL(0, count(r, EventType::SwipeUp) + count(r, EventType::SwipeDown));  // 대각선은 어느 쪽도 아님 (80 < 60×1.5)
  TEST_ASSERT_EQUAL(0, count(r, EventType::Tap));
  TEST_ASSERT_EQUAL(1, count(r, EventType::Drag));
}

// 첫 Drag만 first, 스와이프가 안 되는 끌기는 뗄 때 DragEnd (DEC-UI-43)
void test_first_drag_flag_and_drag_end() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 100, 150, 0, 60);
  feed(g, r, true, 125, 152, 60, 80);
  feed(g, r, true, 135, 150, 80, 100);
  feed(g, r, true, 130, 151, 100, 120);  // 다시 왼쪽: 처음 자리에서 30px (스와이프 50 안 됨)
  feed(g, r, false, 0, 0, 120, 250);
  TEST_ASSERT_TRUE(count(r, EventType::Drag) >= 3);
  int firsts = 0;
  for (int i = 0; i < r.n; ++i) firsts += r.ev[i].type == EventType::Drag && r.ev[i].first;
  TEST_ASSERT_EQUAL(1, firsts);
  TEST_ASSERT_EQUAL(EventType::Drag, r.ev[0].type);
  TEST_ASSERT_TRUE(r.ev[0].first);
  TEST_ASSERT_EQUAL(1, count(r, EventType::DragEnd));
  TEST_ASSERT_EQUAL(0, count(r, EventType::Tap));

  Run r2;  // 다음 누름은 다시 first
  feed(g, r2, true, 100, 150, 1000, 1060);
  feed(g, r2, true, 170, 150, 1060, 1100);
  feed(g, r2, false, 0, 0, 1100, 1250);
  TEST_ASSERT_TRUE(r2.ev[0].first);
  TEST_ASSERT_EQUAL(1, count(r2, EventType::SwipeRight));
  TEST_ASSERT_EQUAL(0, count(r2, EventType::DragEnd));
}

void test_drag_reports_incremental_moves() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 100, 200, 0, 50);
  feed(g, r, true, 100, 170, 50, 60);  // 30px 위로 → 움직임 인정, 첫 Drag = -30
  feed(g, r, true, 100, 160, 60, 70);  // -10
  feed(g, r, true, 100, 160, 70, 100); // 같은 위치 → Drag 없음
  feed(g, r, true, 100, 175, 100, 110);  // +15
  TEST_ASSERT_EQUAL(3, r.n);
  TEST_ASSERT_EQUAL(EventType::Drag, r.ev[0].type);
  TEST_ASSERT_EQUAL(-30, r.ev[0].dy);
  TEST_ASSERT_EQUAL(-10, r.ev[1].dy);
  TEST_ASSERT_EQUAL(15, r.ev[2].dy);
  TEST_ASSERT_EQUAL(100, r.ev[2].x);  // 좌표는 누르기 시작한 위치
  TEST_ASSERT_EQUAL(200, r.ev[2].y);
  TEST_ASSERT_TRUE(g.moved());
  TEST_ASSERT_FALSE(g.holdPending());
}

void test_drag_suppresses_repeat_and_long_press() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 100, 100, 0, 50);
  feed(g, r, true, 100, 150, 50, 3000);
  feed(g, r, false, 0, 0, 3000, 3100);
  TEST_ASSERT_EQUAL(0, count(r, EventType::Repeat));
  TEST_ASSERT_EQUAL(0, count(r, EventType::LongPress));
  TEST_ASSERT_EQUAL(0, count(r, EventType::Tap));
}

void test_repeat_starts_after_delay_and_no_tap_after() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 30, 30, 0, 1000);  // 500ms 시작, 120ms마다 → 500, 620, 740, 860, 980
  TEST_ASSERT_EQUAL(5, count(r, EventType::Repeat));
  TEST_ASSERT_EQUAL(1, r.ev[0].repeat_count);
  TEST_ASSERT_EQUAL(5, r.ev[4].repeat_count);
  feed(g, r, false, 0, 0, 1000, 1100);
  TEST_ASSERT_EQUAL(0, count(r, EventType::Tap));
}

void test_slow_polling_does_not_burst_repeats() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 30, 30, 0, 100);
  feed(g, r, true, 30, 30, 100, 1200, 500);  // 500ms마다 폴링 (늦음)
  TEST_ASSERT_TRUE(count(r, EventType::Repeat) <= 3);
}

void test_long_press_fires_once_before_release() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 160, 210, 0, 1990);
  TEST_ASSERT_EQUAL(0, count(r, EventType::LongPress));
  TEST_ASSERT_TRUE(g.holdPending());
  feed(g, r, true, 160, 210, 1990, 4000);
  TEST_ASSERT_EQUAL(1, count(r, EventType::LongPress));
  TEST_ASSERT_FALSE(g.holdPending());
  feed(g, r, false, 0, 0, 4000, 4100);
  TEST_ASSERT_EQUAL(0, count(r, EventType::Tap));
  TEST_ASSERT_EQUAL(1, count(r, EventType::LongPress));
}

void test_held_ms_counts_from_first_contact() {
  GestureDetector g;
  g.update(true, 10, 10, 1000);
  TEST_ASSERT_EQUAL(0u, g.heldMs(1010));  // 아직 누름 인정 전
  g.update(true, 10, 10, 1040);
  TEST_ASSERT_TRUE(g.isPressed());
  TEST_ASSERT_EQUAL(540u, g.heldMs(1540));
  TEST_ASSERT_EQUAL(10, g.pressX());
}

void test_reset_clears_press() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 10, 10, 0, 100);
  g.reset();
  TEST_ASSERT_FALSE(g.isPressed());
  feed(g, r, false, 0, 0, 100, 300);
  TEST_ASSERT_EQUAL(0, r.n);
}

void test_millis_wrap() {
  GestureDetector g;
  Run r;
  const uint32_t t0 = 0xFFFFFFFFu - 1000;
  feed(g, r, true, 50, 50, t0, t0 + 900);   // 넘치기 전
  for (uint32_t t = 0; t < 1200; t += 10) {  // 넘친 뒤 (누른 지 약 2.1초)
    const Event e = g.update(true, 50, 50, t);
    if (e.type != EventType::None && r.n < 64) r.ev[r.n++] = e;
  }
  TEST_ASSERT_EQUAL(1, count(r, EventType::LongPress));
}

// 세로 스와이프 (그래프 항목 바꾸기, REQ-UI-46): 끄는 동안 Drag도 나가고, 뗄 때 SwipeUp/Down
void test_swipe_up_and_down() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 120, 220, 0, 60);
  feed(g, r, true, 130, 140, 60, 120);  // 위로 80, 옆 10
  feed(g, r, false, 0, 0, 120, 250);
  TEST_ASSERT_EQUAL(1, count(r, EventType::SwipeUp));
  TEST_ASSERT_TRUE(count(r, EventType::Drag) >= 1);
  TEST_ASSERT_EQUAL(0, count(r, EventType::Tap));

  Run r2;
  feed(g, r2, true, 120, 100, 1000, 1060);
  feed(g, r2, true, 110, 160, 1060, 1120);  // 아래로 60
  feed(g, r2, false, 0, 0, 1120, 1250);
  TEST_ASSERT_EQUAL(1, count(r2, EventType::SwipeDown));

  Run r3;  // 짧은 세로 이동(40px)은 스와이프 아님
  feed(g, r3, true, 120, 100, 2000, 2060);
  feed(g, r3, true, 120, 140, 2060, 2120);
  feed(g, r3, false, 0, 0, 2120, 2250);
  TEST_ASSERT_EQUAL(0, count(r3, EventType::SwipeUp) + count(r3, EventType::SwipeDown));
}

// 화면을 돌릴 때 (사용자 2026-12-29): 누르고 있던 손가락은 좌표가 뒤집혀도 뗄 때까지 아무 이벤트 없음, 다음 누름부터 정상
void test_ignore_until_release() {
  GestureDetector g;
  Run r;
  feed(g, r, true, 200, 264, 0, 100);  // 누르는 중에 API로 돌아감
  TEST_ASSERT_TRUE(g.isPressed());
  g.ignoreUntilRelease(100);
  TEST_ASSERT_FALSE(g.isPressed());
  feed(g, r, true, 39, 55, 100, 3000);  // 계속 누름: 반복·길게 누름·끌기 없음
  feed(g, r, false, 0, 0, 3000, 3030);  // 짧게 끊긴 표본은 뗌이 아님
  feed(g, r, true, 39, 55, 3030, 3200);
  feed(g, r, false, 0, 0, 3200, 3400);
  TEST_ASSERT_EQUAL(0, r.n);
  feed(g, r, true, 50, 60, 3400, 3500);
  feed(g, r, false, 0, 0, 3500, 3650);
  TEST_ASSERT_EQUAL(1, r.n);
  TEST_ASSERT_EQUAL(1, count(r, EventType::Tap));
  TEST_ASSERT_EQUAL(50, r.ev[0].x);
  // 이미 뗀 뒤 (메뉴 버튼 Tap으로 돌림): 60ms만 쉬고 다음 누름을 받음
  Run q;
  g.ignoreUntilRelease(4000);
  feed(g, q, false, 0, 0, 4000, 4070);
  feed(g, q, true, 10, 20, 4070, 4170);
  feed(g, q, false, 0, 0, 4170, 4300);
  TEST_ASSERT_EQUAL(1, count(q, EventType::Tap));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_short_tap);
  RUN_TEST(test_glitch_shorter_than_debounce_is_ignored);
  RUN_TEST(test_dropped_samples_while_pressed_do_not_release);
  RUN_TEST(test_jitter_within_tolerance_is_still_tap);
  RUN_TEST(test_swipe_left_and_right);
  RUN_TEST(test_mostly_vertical_move_is_drag_not_swipe);
  RUN_TEST(test_drag_reports_incremental_moves);
  RUN_TEST(test_drag_suppresses_repeat_and_long_press);
  RUN_TEST(test_repeat_starts_after_delay_and_no_tap_after);
  RUN_TEST(test_slow_polling_does_not_burst_repeats);
  RUN_TEST(test_long_press_fires_once_before_release);
  RUN_TEST(test_held_ms_counts_from_first_contact);
  RUN_TEST(test_reset_clears_press);
  RUN_TEST(test_millis_wrap);
  RUN_TEST(test_swipe_up_and_down);
  RUN_TEST(test_first_drag_flag_and_drag_end);
  RUN_TEST(test_ignore_until_release);
  return UNITY_END();
}
