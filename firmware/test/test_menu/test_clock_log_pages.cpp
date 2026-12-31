// 시각 설정, 점검 기록, 기록 보기 화면
#include "font_text.h"
#include "menu_test_util.h"

namespace {

// --- 시각 설정·점검 기록 (사용자 2026-12-26) ------------------------------------------------------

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

void runClockLogPageTests() {
  UnitySetTestFile(__FILE__);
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
  RUN_TEST(test_format_local_date_time);
}
