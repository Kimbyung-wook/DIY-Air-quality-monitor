// Wi-Fi·허브 연결 표시
#include <initializer_list>

#include "ui_logic.h"
#include "ui_test_util.h"

void test_wifi_bars() {
  TEST_ASSERT_EQUAL(-1, wifiBars(false, -40));
  TEST_ASSERT_EQUAL(3, wifiBars(true, -55));
  TEST_ASSERT_EQUAL(3, wifiBars(true, -60));
  TEST_ASSERT_EQUAL(2, wifiBars(true, -61));
  TEST_ASSERT_EQUAL(1, wifiBars(true, -75));
  TEST_ASSERT_EQUAL(0, wifiBars(true, -90));
}

// 상태바 아이콘 세 상태 (B11): 끔 = 회색, 켬인데 연결 안 됨 = 빨간 빗금, 연결 = 색
void test_link_icon_states() {
  TEST_ASSERT_EQUAL(LinkIcon::Off, wifiIconState(false, false, false));  // Wi-Fi 끔
  TEST_ASSERT_EQUAL(LinkIcon::Off, wifiIconState(false, true, false));
  TEST_ASSERT_EQUAL(LinkIcon::Off, wifiIconState(false, false, true));   // 끔인데 설정 모드 중
  TEST_ASSERT_EQUAL(LinkIcon::Off, wifiIconState(true, false, true));    // 설정 모드(AP): 공유기 연결 일부러 안 함
  TEST_ASSERT_EQUAL(LinkIcon::Down, wifiIconState(true, false, false));  // 켬인데 끊김
  TEST_ASSERT_EQUAL(LinkIcon::Up, wifiIconState(true, true, false));
  TEST_ASSERT_EQUAL(LinkIcon::Off, hubIconState(false, true, true));     // 허브 끔
  TEST_ASSERT_EQUAL(LinkIcon::Off, hubIconState(true, false, false));    // Wi-Fi 끔이면 허브도 회색
  TEST_ASSERT_EQUAL(LinkIcon::Down, hubIconState(true, true, false));    // 허브가 안 가져감
  TEST_ASSERT_EQUAL(LinkIcon::Up, hubIconState(true, true, true));
  // 문구 (사용자 2026-12-07): "끊김" 안 씀
}

// 메뉴 통신 두 줄 상태 (사용자 2026-12-25): 꺼짐 / 켜짐 / 설정 필요 / 연결 안 됨 / 연결됨
void test_link_status() {
  using S = LinkStatus;
  // Wi-Fi: 16가지 조합 전부
  for (int m = 0; m < 16; ++m) {
    const bool on = m & 1, ssid = m & 2, conn = m & 4, wait = m & 8;
    const S want = !on ? S::Off : !ssid ? S::NeedsSetup : conn ? S::Connected : wait ? S::On : S::Disconnected;
    TEST_ASSERT_EQUAL(want, wifiLinkStatus(on, ssid, conn, wait));
  }
  // 허브: 32가지 조합 전부. "연결됨"은 등록된 경우 상태바 아이콘 Up과 같은 조건
  for (int m = 0; m < 32; ++m) {
    const bool hub = m & 1, reg = m & 2, wifi = m & 4, online = m & 8, wait = m & 16;
    const S got = hubLinkStatus(hub, reg, wifi, online, wait);
    const S want = !hub ? S::Off : !reg ? S::NeedsSetup : !wifi ? S::Disconnected
                 : online ? S::Connected : wait ? S::On : S::Disconnected;
    TEST_ASSERT_EQUAL(want, got);
    if (reg) TEST_ASSERT_EQUAL(hubIconState(hub, wifi, online) == LinkIcon::Up, got == S::Connected);
  }
  TEST_ASSERT_EQUAL_STRING("꺼짐", linkStatusShort(S::Off));
  TEST_ASSERT_EQUAL_STRING("켜짐", linkStatusShort(S::On));
  TEST_ASSERT_EQUAL_STRING("설정 필요", linkStatusShort(S::NeedsSetup));
  TEST_ASSERT_EQUAL_STRING("연결 안 됨", linkStatusShort(S::Disconnected));
  TEST_ASSERT_EQUAL_STRING("연결됨", linkStatusShort(S::Connected));
  TEST_ASSERT_EQUAL_STRING("꺼짐", wifiStatusText(S::Off));
  TEST_ASSERT_EQUAL_STRING("켜짐", wifiStatusText(S::On));
  TEST_ASSERT_EQUAL_STRING("켜짐 / 설정 필요", wifiStatusText(S::NeedsSetup));
  TEST_ASSERT_EQUAL_STRING("켜짐 / 연결 안 됨", wifiStatusText(S::Disconnected));
  TEST_ASSERT_EQUAL_STRING("켜짐 / 연결됨", wifiStatusText(S::Connected));
  TEST_ASSERT_EQUAL_STRING("꺼짐 · 앱에서 오프라인", hubStatusText(S::Off, true));
  TEST_ASSERT_EQUAL_STRING("켜짐 / Wi-Fi 꺼짐", hubStatusText(S::Disconnected, false));
  TEST_ASSERT_EQUAL_STRING("켜짐 / 연결 안 됨", hubStatusText(S::Disconnected, true));
  TEST_ASSERT_EQUAL_STRING("켜짐 / 설정 필요", hubStatusText(S::NeedsSetup, true));
  TEST_ASSERT_EQUAL_STRING("켜짐 / 연결됨", hubStatusText(S::Connected, true));
  // 240px 메뉴 줄: 이름(x 12~) 끝과 가장 긴 상태 "연결 안 됨 >"(오른쪽 끝 228) 사이 8px 이상 (kr14)
  const int right_start = 240 - 12 - textWidthPx("연결 안 됨 >", 14);
  TEST_ASSERT_LESS_THAN(right_start - 8, 12 + textWidthPx("Wi-Fi 연결", 14));
  TEST_ASSERT_LESS_THAN(right_start - 8, 12 + textWidthPx("허브 연결", 14));
  // 상태 상자 (x 8~232) 안: "허브 켜짐 / 연결 안 됨"
  TEST_ASSERT_LESS_THAN(224, textWidthPx("허브 켜짐 / 연결 안 됨", 14));
}

// 켜짐으로 기다리기 (부팅·켬 직후 빨강 번쩍임 방지)
void test_link_wait() {
  LinkWait w;
  w.update(1000, true, false);  // 부팅 뒤 처음: 부팅(0)부터 켬
  TEST_ASSERT_TRUE(w.waiting(1000, kWifiWaitMs));
  TEST_ASSERT_TRUE(w.waiting(19999, kWifiWaitMs));
  TEST_ASSERT_FALSE(w.waiting(20000, kWifiWaitMs));  // 대기 시간 지나면 연결 안 됨
  w.update(25000, true, true);   // 연결
  w.update(30000, true, false);  // 끊김 → 바로 안 기다림
  TEST_ASSERT_FALSE(w.waiting(30000, kWifiWaitMs));
  w.update(40000, false, false);  // 끔
  TEST_ASSERT_FALSE(w.waiting(40000, kWifiWaitMs));
  w.update(50000, true, false);   // 다시 켬 → 그때부터 다시 기다림
  TEST_ASSERT_TRUE(w.waiting(69999, kWifiWaitMs));
  TEST_ASSERT_FALSE(w.waiting(70000, kWifiWaitMs));
  LinkWait off;
  off.update(500000, false, false);  // 처음부터 끔
  off.update(600000, true, false);   // 켬
  TEST_ASSERT_TRUE(off.waiting(600000 + kHubWaitMs - 1, kHubWaitMs));
  TEST_ASSERT_FALSE(off.waiting(600000 + kHubWaitMs, kHubWaitMs));
  TEST_ASSERT_EQUAL_UINT32(HubLink::kMinWindowMs, kHubWaitMs);
}

void test_hub_online() {
  TEST_ASSERT_FALSE(hubOnline(5000, false, 0));
  TEST_ASSERT_TRUE(hubOnline(100000, true, 0));
  TEST_ASSERT_TRUE(hubOnline(120000, true, 0));
  TEST_ASSERT_FALSE(hubOnline(120001, true, 0));
  TEST_ASSERT_TRUE(hubOnline(1000, true, 0xFFFFFFFFu - 1000));  // millis 넘침
}

// 허브 연결 창 = max(최근 폴링 간격 × 2, 120초) (DES-NET-07, DEC-NET-05)
void test_hub_link_adaptive_window() {
  HubLink h;
  TEST_ASSERT_FALSE(h.online(1000));
  h.onPoll(0);
  TEST_ASSERT_EQUAL_UINT32(120000, h.windowMs());  // 간격 모름 → 최소 2분
  TEST_ASSERT_TRUE(h.online(120000));
  TEST_ASSERT_FALSE(h.online(120001));
  h.onPoll(30000);  // 30초 주기 → 창 2분 그대로
  TEST_ASSERT_EQUAL_UINT32(120000, h.windowMs());
  h.onPoll(330000);  // 5분 주기 → 창 10분
  TEST_ASSERT_EQUAL_UINT32(600000, h.windowMs());
  TEST_ASSERT_TRUE(h.online(330000 + 599000));
  TEST_ASSERT_FALSE(h.online(330000 + 600001));
  h.onPoll(340000);  // 다시 짧아지면 창도 줄어듦 (최소 2분)
  TEST_ASSERT_EQUAL_UINT32(120000, h.windowMs());
}

void test_hub_link_millis_wrap() {
  HubLink h;
  h.onPoll(0xFFFFFFFFu - 100000);
  h.onPoll(199999);  // 넘침을 건너 30만 ms 간격
  TEST_ASSERT_EQUAL_UINT32(600000, h.windowMs());
  TEST_ASSERT_TRUE(h.online(500000));
}

void runLinkTests() {
  UnitySetTestFile(__FILE__);
  RUN_TEST(test_link_icon_states);
  RUN_TEST(test_link_status);
  RUN_TEST(test_link_wait);
  RUN_TEST(test_wifi_bars);
  RUN_TEST(test_hub_online);
  RUN_TEST(test_hub_link_adaptive_window);
  RUN_TEST(test_hub_link_millis_wrap);
}
