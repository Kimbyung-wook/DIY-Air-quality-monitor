// 통신 화면: Wi-Fi, 허브 연결, 직결, 상태바 아이콘
#include "font_text.h"
#include "menu_test_util.h"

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

void runNetTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_st_mode_hidden_without_sdk);
  RUN_TEST(test_st_mode_dev_menu_with_sdk);
  RUN_TEST(test_st_mode_choice_saves);
  RUN_TEST(test_st_mode_hub_row_and_return);
  RUN_TEST(test_st_direct_and_token_buttons);
  RUN_TEST(test_st_direct_view_change_redraws);
  RUN_TEST(test_st_direct_status_rules);
  RUN_TEST(test_st_direct_toggle);
  RUN_TEST(test_st_text_and_touch_fit);
  RUN_TEST(test_token_regenerate_needs_long_press);
  RUN_TEST(test_token_pairing_needs_long_press);
  RUN_TEST(test_status_bar_icon_shortcuts);
  RUN_TEST(test_wifi_buttons);
  RUN_TEST(test_wifi_hub_toggles);
  RUN_TEST(test_wifi_setup_active_shows_stop_button);
}
