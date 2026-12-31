// test_menu 공용: 터치 이벤트 만들기, 메뉴 열기
#pragma once

#include <unity.h>

#include <initializer_list>

#include "menu.h"

using namespace ui;
using touch::Event;
using touch::EventType;

inline Event ev(EventType t, Rect r, int repeat = 0) {
  Event e;
  e.type = t;
  e.x = r.x + r.w / 2;
  e.y = r.y + r.h / 2;
  e.repeat_count = repeat;
  return e;
}
inline Action tap(Menu& m, Rect r) { return m.onTouch(ev(EventType::Tap, r)); }
inline Action hold(Menu& m, Rect r) { return m.onTouch(ev(EventType::LongPress, r)); }
inline Action rep(Menu& m, Rect r, int n) { return m.onTouch(ev(EventType::Repeat, r, n)); }
inline Rect row(MenuItem i) { return layout::menuRow(static_cast<int>(i)); }  // 내용 좌표 (스크롤 0)

inline void drag(Menu& m, int dy) {
  Event e;
  e.type = EventType::Drag;
  e.x = 120;
  e.y = 200;
  e.dy = dy;
  m.onTouch(e);
}

// 그 줄이 있는 메뉴(일반·개발자)로 바꾸고 끌어서 보이게 한 뒤 화면 좌표의 줄
inline Rect visibleRow(Menu& m, MenuItem i) {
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
inline Action tapItem(Menu& m, MenuItem i) { return tap(m, visibleRow(m, i)); }

inline Menu inMenu() {
  Menu m;
  tap(m, layout::kMenuButton);
  return m;
}
inline Menu at(MenuItem item) {
  Menu m = inMenu();
  tapItem(m, item);
  return m;
}

// 주제별 시험 모음 (각 .cpp 끝에 있음). test_main.cpp가 차례로 부름
void runNavigationTests();
void runGraphTests();
void runNetTests();
void runSensorPageTests();
void runAdjustPageTests();
void runSystemPageTests();
void runClockLogPageTests();
