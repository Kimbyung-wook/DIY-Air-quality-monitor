// 터치 제스처 판별 (하드웨어 무관, native 단위 테스트: test/test_touch)
// 저항막 터치(XPT2046)는 누르는 동안에도 샘플이 가끔 빠지고, 누르기 시작·뗄 때 좌표가 튄다.
// → 누름은 30ms 이어져야 인정, 뗌은 60ms 동안 안 눌려야 인정, 20px 안의 흔들림은 '안 움직임'.
//
// 이벤트 (update()가 한 번에 하나씩 돌려줌)
//   Tap        : 움직이지 않고 뗌 (반복·길게 누름이 이미 나갔으면 Tap 없음). 좌표 = 누른 위치
//   SwipeLeft/Right : 가로로 50px 이상, 세로 이동의 1.5배 넘게 움직이고 뗌
//   SwipeUp/Down : 세로로 50px 이상, 가로 이동의 1.5배 넘게 움직이고 뗌 (끄는 동안 Drag도 나감: 스크롤 화면은 Drag만,
//                  그래프는 Swipe만 씀, REQ-UI-46)
//   Repeat     : 움직이지 않고 0.5초 누르면 시작, 0.12초마다 (−/+ 버튼 연속 조절). repeat_count = 1, 2, …
//   LongPress  : 움직이지 않고 2초 누르면 한 번 (손을 떼기 전에 나감)
//   Drag       : 20px 넘게 움직인 뒤 손가락이 움직일 때마다. dx, dy = 지난 Drag 이후 이동량 (스크롤용).
//                이번 누름의 첫 Drag는 first = true (그래프가 끌기 방향을 정함, DEC-UI-43)
//   DragEnd    : 움직였지만 스와이프 조건이 안 되고 뗌 (그래프 끌기 끝)
// 메뉴는 필요한 이벤트만 쓰고 나머지는 무시한다 (예: 확인 화면은 LongPress만, 숫자 편집은 Tap·Repeat).
#pragma once

#include <stdint.h>

namespace touch {

constexpr uint32_t kPressDebounceMs = 30;
constexpr uint32_t kReleaseMs = 60;
constexpr int kMoveTolerancePx = 20;
constexpr int kSwipeMinPx = 50;
constexpr uint32_t kRepeatDelayMs = 500;
constexpr uint32_t kRepeatIntervalMs = 120;
constexpr uint32_t kLongPressMs = 2000;

enum class EventType : uint8_t { None, Tap, SwipeLeft, SwipeRight, Repeat, LongPress, Drag, SwipeUp, SwipeDown, DragEnd };

struct Event {
  EventType type = EventType::None;
  int x = 0, y = 0;      // 누르기 시작한 위치 (화면 좌표)
  int repeat_count = 0;  // Repeat일 때 이번 누름에서 몇 번째인지
  int dx = 0, dy = 0;    // Drag일 때 지난 Drag 이후 이동량 (아래로 끌면 dy > 0)
  bool first = false;    // 이번 누름의 첫 Drag
};

class GestureDetector {
 public:
  // 주기적으로 (10ms 안팎) 현재 터치 상태를 넣는다. touched가 false면 x, y는 무시.
  Event update(bool touched, int x, int y, uint32_t now);
  void reset();
  // 지금 누름을 버리고 손을 뗄 때까지(kReleaseMs) 아무 이벤트도 안 냄. 화면을 돌려 좌표 기준이 바뀔 때 (누르고 있지 않으면 그만큼만 쉼)
  void ignoreUntilRelease(uint32_t now);

  bool isPressed() const { return pressed_; }
  uint32_t heldMs(uint32_t now) const { return pressed_ ? now - press_ms_ : 0; }
  int pressX() const { return x0_; }
  int pressY() const { return y0_; }
  bool moved() const { return moved_; }
  // 길게 누르는 중인지 (움직이지 않았고 LongPress가 아직 안 나감) → 화면에 진행 막대
  bool holdPending() const { return pressed_ && !moved_ && !long_fired_; }

 private:
  bool pressed_ = false;
  bool ignoring_ = false;        // 뗄 때까지 무시 (last_touch_ms_부터 kReleaseMs)
  bool candidate_ = false;       // 눌렸지만 아직 30ms 안 됨
  uint32_t candidate_ms_ = 0;
  uint32_t press_ms_ = 0;
  uint32_t last_touch_ms_ = 0;   // 마지막으로 눌린 샘플 (뗌 판정)
  int x0_ = 0, y0_ = 0, x_ = 0, y_ = 0;
  int drag_x_ = 0, drag_y_ = 0;  // 마지막 Drag를 낸 위치
  bool moved_ = false;
  bool dragged_ = false;          // 이번 누름에서 Drag를 냈는지
  bool long_fired_ = false;
  int repeats_ = 0;
  uint32_t next_repeat_ms_ = 0;
};

}  // namespace touch
