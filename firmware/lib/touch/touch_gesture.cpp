#include "touch_gesture.h"

namespace touch {

namespace {
int absi(int v) { return v < 0 ? -v : v; }
}  // namespace

void GestureDetector::reset() { *this = GestureDetector(); }

void GestureDetector::ignoreUntilRelease(uint32_t now) {
  reset();
  ignoring_ = true;
  last_touch_ms_ = now;
}

Event GestureDetector::update(bool touched, int x, int y, uint32_t now) {
  Event ev;

  if (ignoring_) {
    if (touched) last_touch_ms_ = now;
    else if (now - last_touch_ms_ >= kReleaseMs) ignoring_ = false;
    return ev;
  }

  if (!pressed_) {
    if (!touched) {
      candidate_ = false;
      return ev;
    }
    if (!candidate_) {
      candidate_ = true;
      candidate_ms_ = now;
      x0_ = x_ = drag_x_ = x;
      y0_ = y_ = drag_y_ = y;
      return ev;
    }
    if (now - candidate_ms_ < kPressDebounceMs) return ev;
    // 누름 인정. 시간은 처음 닿은 순간부터
    candidate_ = false;
    pressed_ = true;
    press_ms_ = candidate_ms_;
    last_touch_ms_ = now;
    moved_ = false;
    dragged_ = false;
    long_fired_ = false;
    repeats_ = 0;
    next_repeat_ms_ = press_ms_ + kRepeatDelayMs;
  }

  if (touched) {
    last_touch_ms_ = now;
    x_ = x;
    y_ = y;
    if (absi(x - x0_) > kMoveTolerancePx || absi(y - y0_) > kMoveTolerancePx) moved_ = true;
    if (moved_ && (x != drag_x_ || y != drag_y_)) {
      ev.type = EventType::Drag;
      ev.x = x0_;
      ev.y = y0_;
      ev.dx = x - drag_x_;
      ev.dy = y - drag_y_;
      ev.first = !dragged_;
      dragged_ = true;
      drag_x_ = x;
      drag_y_ = y;
      return ev;
    }
  } else if (now - last_touch_ms_ >= kReleaseMs) {
    // 뗌: 마지막 위치 기준으로 판정
    pressed_ = false;
    ev.x = x0_;
    ev.y = y0_;
    const int dx = x_ - x0_, dy = y_ - y0_;
    if (moved_) {
      if (absi(dx) >= kSwipeMinPx && absi(dx) * 2 > absi(dy) * 3)
        ev.type = dx < 0 ? EventType::SwipeLeft : EventType::SwipeRight;
      else if (absi(dy) >= kSwipeMinPx && absi(dy) * 2 > absi(dx) * 3)
        ev.type = dy < 0 ? EventType::SwipeUp : EventType::SwipeDown;
      else
        ev.type = EventType::DragEnd;
    } else if (repeats_ == 0 && !long_fired_) {
      ev.type = EventType::Tap;
    }
    return ev;
  }

  if (moved_) return ev;  // 끌고 있는 중: 반복·길게 누름 없음
  ev.x = x0_;
  ev.y = y0_;
  if (!long_fired_ && now - press_ms_ >= kLongPressMs) {
    long_fired_ = true;
    ev.type = EventType::LongPress;
    return ev;
  }
  if (static_cast<int32_t>(now - next_repeat_ms_) >= 0) {
    ++repeats_;
    next_repeat_ms_ += kRepeatIntervalMs;
    if (static_cast<int32_t>(now - next_repeat_ms_) >= 0) next_repeat_ms_ = now + kRepeatIntervalMs;  // 폴링이 늦으면 몰아서 내지 않음
    ev.type = EventType::Repeat;
    ev.repeat_count = repeats_;
  }
  return ev;
}

}  // namespace touch
