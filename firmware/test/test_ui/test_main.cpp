// 화면 표시 로직 단위 테스트 (native): pio test -e native
#include <initializer_list>
#include <unity.h>

#include <cmath>
#include <cstdio>
#include <cstring>

#include "aq_util.h"
#include "clock_edit.h"
#include "alert.h"
#include "backlight_ramp.h"
#include "font_text.h"
#include "graph_scale.h"
#include "heartbeat.h"
#include "i2c_log.h"
#include "i2c_text.h"
#include "log_view.h"
#include "panel_id.h"
#include "readings.h"
#include "sensor_actions.h"
#include "settings_model.h"
#include "ui_logic.h"

using namespace ui;

void setUp() {}
void tearDown() {}

// --- 등급 ------------------------------------------------------------------

void test_pm25_grade_boundaries() {
  TEST_ASSERT_EQUAL(Grade::Good, gradePm25(0.0f));
  TEST_ASSERT_EQUAL(Grade::Good, gradePm25(15.0f));
  TEST_ASSERT_EQUAL(Grade::Good, gradePm25(15.4f));      // 반올림 15
  TEST_ASSERT_EQUAL(Grade::Moderate, gradePm25(15.5f));  // 반올림 16
  TEST_ASSERT_EQUAL(Grade::Moderate, gradePm25(35.0f));
  TEST_ASSERT_EQUAL(Grade::Bad, gradePm25(36.0f));
  TEST_ASSERT_EQUAL(Grade::Bad, gradePm25(75.0f));
  TEST_ASSERT_EQUAL(Grade::VeryBad, gradePm25(76.0f));
  TEST_ASSERT_EQUAL(Grade::Unknown, gradePm25(NAN));
  TEST_ASSERT_EQUAL(Grade::Unknown, gradePm25(-1.0f));
}

void test_pm10_grade_boundaries() {
  TEST_ASSERT_EQUAL(Grade::Good, gradePm10(30.0f));
  TEST_ASSERT_EQUAL(Grade::Moderate, gradePm10(31.0f));
  TEST_ASSERT_EQUAL(Grade::Moderate, gradePm10(80.0f));
  TEST_ASSERT_EQUAL(Grade::Bad, gradePm10(150.0f));
  TEST_ASSERT_EQUAL(Grade::VeryBad, gradePm10(151.0f));
}

void test_co2_grade_boundaries() {
  TEST_ASSERT_EQUAL(Grade::Good, gradeCo2(420.0f));
  TEST_ASSERT_EQUAL(Grade::Good, gradeCo2(1000.0f));
  TEST_ASSERT_EQUAL(Grade::Moderate, gradeCo2(1001.0f));
  TEST_ASSERT_EQUAL(Grade::Bad, gradeCo2(2001.0f));
  TEST_ASSERT_EQUAL(Grade::VeryBad, gradeCo2(5001.0f));
  TEST_ASSERT_EQUAL(Grade::Unknown, gradeCo2(NAN));
}

void test_grade_labels_and_colors_distinct() {
  TEST_ASSERT_EQUAL_STRING("좋음", gradeLabel(Grade::Good));
  TEST_ASSERT_EQUAL_STRING("매우나쁨", gradeLabel(Grade::VeryBad));
  TEST_ASSERT_EQUAL_STRING("--", gradeLabel(Grade::Unknown));
  const Grade all[] = {Grade::Unknown, Grade::Good, Grade::Moderate, Grade::Bad, Grade::VeryBad};
  for (int i = 0; i < 5; ++i)
    for (int j = i + 1; j < 5; ++j) TEST_ASSERT_NOT_EQUAL(gradeColor565(all[i]), gradeColor565(all[j]));
}

// --- 밝기 ------------------------------------------------------------------

void test_brightness_to_duty() {
  TEST_ASSERT_EQUAL_UINT32(0, brightnessToDuty(0.0f));
  TEST_ASSERT_EQUAL_UINT32(1023, brightnessToDuty(1.0f));
  TEST_ASSERT_EQUAL_UINT32(1023, brightnessToDuty(2.0f));
  TEST_ASSERT_EQUAL_UINT32(512, brightnessToDuty(0.5f));
  TEST_ASSERT_EQUAL_UINT32(255, brightnessToDuty(1.0f, 8));
  TEST_ASSERT_EQUAL_UINT32(0, brightnessToDuty(-0.1f));
}

// --- 화면 켜짐 -----------------------------------------------------------

void test_screen_starts_off_and_touch_turns_on_for_timeout() {
  ScreenPower s;
  TEST_ASSERT_FALSE(s.isOn());
  s.onUserInput(1000);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(1000 + 29999);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(1000 + 30000);
  TEST_ASSERT_FALSE(s.isOn());
}

void test_touch_extends_timer() {
  ScreenPower s;
  s.onUserInput(0);
  s.onUserInput(20000);
  s.update(45000);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(50000);
  TEST_ASSERT_FALSE(s.isOn());
}

void test_first_user_input_only_wakes() {
  ScreenPower s;
  TEST_ASSERT_TRUE(s.onUserInput(0));    // 꺼져 있었음 → 켜기만
  TEST_ASSERT_TRUE(s.isOn());
  TEST_ASSERT_FALSE(s.onUserInput(10));  // 켜진 뒤로는 화면 조작에 사용
  s.update(10 + 30000);
  TEST_ASSERT_FALSE(s.isOn());
}

void test_always_on() {
  ScreenPolicy p;
  p.always_on = true;
  ScreenPower s(p);
  s.update(0);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(100000);
  TEST_ASSERT_TRUE(s.isOn());
  p.always_on = false;  // 설정에서 끔 → 그때부터 30초
  s.setPolicy(p);
  s.update(100001);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(100001 + 30000);
  TEST_ASSERT_FALSE(s.isOn());
}

// 취침 시간대에는 상시 켜기여도 유지 시간 뒤 꺼짐, 터치로는 켜짐 (DEC-UI-25)
void test_always_on_ignored_while_sleeping() {
  ScreenPolicy p;
  p.always_on = true;
  ScreenPower s(p);
  s.update(0, false);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(10000, true);   // 취침 시작: 상시 켜기가 멈추고 마지막 활동(0)부터 유지 시간
  TEST_ASSERT_TRUE(s.isOn());
  s.update(40000, true);
  TEST_ASSERT_FALSE(s.isOn());
  TEST_ASSERT_TRUE(s.onUserInput(50000));  // 취침 중에도 터치는 켬
  s.update(79999, true);
  TEST_ASSERT_TRUE(s.isOn());
  s.update(80000, true);
  TEST_ASSERT_FALSE(s.isOn());
  s.update(90000, false);  // 취침 끝 → 상시 켜기
  TEST_ASSERT_TRUE(s.isOn());
}

void test_screen_timer_survives_millis_wrap() {
  ScreenPower s;
  s.onUserInput(0xFFFFFFFFu - 1000);
  s.update(5000);  // 넘침 후 약 6초
  TEST_ASSERT_TRUE(s.isOn());
  s.update(30000);
  TEST_ASSERT_FALSE(s.isOn());
}

// --- 취침 시간대 (REQ-UI-38·39) -----------------------------------------------

// 2026-12-03 00:00:00 UTC = 1796256000
static const uint32_t kMidnightUtc = 1796256000u;
static uint32_t utcAtKst(int h, int m) {  // KST h:m 의 UTC epoch (같은 날)
  return kMidnightUtc + static_cast<uint32_t>(((h * 60 + m) - 540 + 1440) % 1440) * 60u;
}

void test_local_minute_of_day_and_tz() {
  TEST_ASSERT_EQUAL(-1, localMinuteOfDay(0, 540));
  TEST_ASSERT_EQUAL(540, localMinuteOfDay(kMidnightUtc, 540));        // KST 09:00
  TEST_ASSERT_EQUAL(0, localMinuteOfDay(kMidnightUtc, 0));
  TEST_ASSERT_EQUAL(1440 - 300, localMinuteOfDay(kMidnightUtc, -300));  // UTC-5 전날 19:00
  TEST_ASSERT_EQUAL(23 * 60 + 30, localMinuteOfDay(utcAtKst(23, 30), 540));
}

void test_sleep_window_overnight_and_same_day() {
  SleepSchedule s;
  s.enabled = true;
  s.start_min = 23 * 60;
  s.end_min = 7 * 60;  // 자정 넘김
  TEST_ASSERT_TRUE(inSleepWindow(s, utcAtKst(23, 0), 540));
  TEST_ASSERT_TRUE(inSleepWindow(s, utcAtKst(2, 30), 540));
  TEST_ASSERT_TRUE(inSleepWindow(s, utcAtKst(6, 50), 540));
  TEST_ASSERT_FALSE(inSleepWindow(s, utcAtKst(7, 0), 540));  // 끝은 포함 안 함
  TEST_ASSERT_FALSE(inSleepWindow(s, utcAtKst(22, 50), 540));
  TEST_ASSERT_FALSE(inSleepWindow(s, utcAtKst(12, 0), 540));
  s.start_min = 13 * 60;
  s.end_min = 15 * 60;  // 낮잠
  TEST_ASSERT_TRUE(inSleepWindow(s, utcAtKst(14, 0), 540));
  TEST_ASSERT_FALSE(inSleepWindow(s, utcAtKst(15, 0), 540));
  TEST_ASSERT_FALSE(inSleepWindow(s, utcAtKst(12, 50), 540));
}

void test_sleep_window_off_unknown_time_or_empty() {
  SleepSchedule s;
  s.enabled = true;
  TEST_ASSERT_FALSE(inSleepWindow(s, 0, 540));  // 허브 시각 전에는 적용 안 함
  s.enabled = false;
  TEST_ASSERT_FALSE(inSleepWindow(s, utcAtKst(2, 0), 540));
  s.enabled = true;
  s.start_min = s.end_min = 600;  // 빈 구간
  TEST_ASSERT_FALSE(inSleepWindow(s, utcAtKst(10, 0), 540));
  SleepSchedule d;
  TEST_ASSERT_EQUAL(10, effectiveBrightnessPct(80, d, true));
  TEST_ASSERT_EQUAL(80, effectiveBrightnessPct(80, d, false));
}

// --- 값 표시 형식 ------------------------------------------------------

void test_format_fixed() {
  char b[16];
  formatFixed(b, sizeof b, 5.06f, 1);
  TEST_ASSERT_EQUAL_STRING("5.1", b);
  formatFixed(b, sizeof b, 612.4f, 0);
  TEST_ASSERT_EQUAL_STRING("612", b);
  formatFixed(b, sizeof b, -3.25f, 2);
  TEST_ASSERT_EQUAL_STRING("-3.25", b);
  formatFixed(b, sizeof b, NAN, 1);
  TEST_ASSERT_EQUAL_STRING("--", b);
  formatFixed(b, sizeof b, INFINITY, 1);
  TEST_ASSERT_EQUAL_STRING("--", b);
}

void test_format_fixed_truncates_small_buffer() {
  char b[4];
  formatFixed(b, sizeof b, 12345.0f, 0);
  TEST_ASSERT_EQUAL_STRING("123", b);
}

void test_format_uptime() {
  char b[16];
  formatUptime(b, sizeof b, 45);
  TEST_ASSERT_EQUAL_STRING("45s", b);
  formatUptime(b, sizeof b, 12 * 60 + 5);
  TEST_ASSERT_EQUAL_STRING("12m", b);
  formatUptime(b, sizeof b, 3 * 3600 + 12 * 60);
  TEST_ASSERT_EQUAL_STRING("3h12m", b);
  formatUptime(b, sizeof b, 2 * 86400 + 3 * 3600 + 59);
  TEST_ASSERT_EQUAL_STRING("2d3h", b);
}

// OTA 안내 상자 (B10): 10% 단위, 범위 밖은 자름
void test_ota_decile() {
  TEST_ASSERT_EQUAL(0, otaDecile(-5));
  TEST_ASSERT_EQUAL(0, otaDecile(9));
  TEST_ASSERT_EQUAL(1, otaDecile(10));
  TEST_ASSERT_EQUAL(5, otaDecile(59));
  TEST_ASSERT_EQUAL(9, otaDecile(99));
  TEST_ASSERT_EQUAL(10, otaDecile(100));
  TEST_ASSERT_EQUAL(10, otaDecile(250));
  TEST_ASSERT_EQUAL_STRING("인증", otaErrorName(0));
  TEST_ASSERT_EQUAL_STRING("수신", otaErrorName(3));
  TEST_ASSERT_EQUAL_STRING("마무리", otaErrorName(4));
  TEST_ASSERT_EQUAL_STRING("알 수 없음", otaErrorName(7));
  TEST_ASSERT_EQUAL_STRING("알 수 없음", otaErrorName(-1));
}

void test_format_warm_left() {
  char b[20];
  formatWarmLeft(b, sizeof b, 150);
  TEST_ASSERT_EQUAL_STRING("예열 2:30", b);
  formatWarmLeft(b, sizeof b, 600);
  TEST_ASSERT_EQUAL_STRING("예열 10:00", b);
  formatWarmLeft(b, sizeof b, 0);
  TEST_ASSERT_EQUAL_STRING("", b);
}

void test_format_clock() {
  char b[16];
  formatClock(b, sizeof b, false, 1700000000u, 540);
  TEST_ASSERT_EQUAL_STRING("--:--:--", b);
  formatClock(b, sizeof b, true, 0, 540);
  TEST_ASSERT_EQUAL_STRING("--:--:--", b);
  // 2023-11-14 22:13:20 UTC → KST(+9) 07:13:20
  formatClock(b, sizeof b, true, 1700000000u, 540);
  TEST_ASSERT_EQUAL_STRING("07:13:20", b);
  formatClock(b, sizeof b, true, 1700000000u, 0);
  TEST_ASSERT_EQUAL_STRING("22:13:20", b);
  formatClock(b, sizeof b, true, 1700000000u, -600);  // 음수 시간대도 하루 안으로
  TEST_ASSERT_EQUAL_STRING("12:13:20", b);
}

void test_format_date_clock() {
  char b[20];
  formatDateClock(b, sizeof b, false, 1700000000u, 540);
  TEST_ASSERT_EQUAL_STRING("", b);
  formatDateClock(b, sizeof b, true, 0, 540);
  TEST_ASSERT_EQUAL_STRING("", b);
  formatDateClock(b, sizeof b, true, 1700000000u, 540);  // 2023-11-15 07:13:20 KST
  TEST_ASSERT_EQUAL_STRING("23.11.15/07:13:20", b);
  formatDateClock(b, sizeof b, true, 1798729445u, 540);  // 한 자리 0 채움, 해 넘김 (UTC 2026-12-31 15:04:05)
  TEST_ASSERT_EQUAL_STRING("27.01.01/00:04:05", b);
}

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

// VOC·NOx 단계 말 (사용자 2026-12-25): 경고 기준 + 히스테리시스 등급 그대로
void test_index_level_word() {
  auto word = [](LevelTracker& t, int item, float v, const Threshold& th, bool s = false) {
    return indexLevelWord(item, v, false, false, t.update(item, v, th), s);
  };
  const Threshold& voc = defaultThreshold(kVoc);
  const Threshold& nox = defaultThreshold(kNox);
  LevelTracker t;
  TEST_ASSERT_EQUAL_STRING("평소 수준", word(t, kVoc, 150, voc));
  TEST_ASSERT_EQUAL_STRING("평소보다 높음", word(t, kVoc, 151, voc));
  TEST_ASSERT_EQUAL_STRING("평소보다 높음", word(t, kVoc, 250, voc));
  TEST_ASSERT_EQUAL_STRING("매우 높음 · 환기", word(t, kVoc, 251, voc));
  TEST_ASSERT_EQUAL_STRING("매우 높음", word(t, kVoc, 251, voc, true));
  TEST_ASSERT_EQUAL_STRING("매우 높음 · 환기", word(t, kVoc, 248, voc));  // 히스테리시스 2%: 245 이하여야 내려감
  TEST_ASSERT_EQUAL_STRING("평소보다 높음", word(t, kVoc, 240, voc));
  TEST_ASSERT_EQUAL_STRING("평소 수준", word(t, kNox, 20, nox));
  TEST_ASSERT_EQUAL_STRING("평소보다 높음", word(t, kNox, 21, nox));
  TEST_ASSERT_EQUAL_STRING("높음", word(t, kNox, 21, nox, true));
  TEST_ASSERT_EQUAL_STRING("평소보다 높음", word(t, kNox, 150, nox));
  TEST_ASSERT_EQUAL_STRING("매우 높음 · 환기", word(t, kNox, 151, nox));
  // 사용자가 기준을 바꾸면 같이 바뀜
  Threshold mine = voc;
  mine.warn[0] = 100;
  LevelTracker t2;
  TEST_ASSERT_EQUAL_STRING("평소 수준", word(t2, kVoc, 100, mine));
  TEST_ASSERT_EQUAL_STRING("평소보다 높음", word(t2, kVoc, 101, mine, false));
  TEST_ASSERT_EQUAL_STRING("평소", indexLevelWord(kVoc, 90, false, false, kLevelNormal, true));
  // 값 없음·예열·학습·다른 항목은 표시 안 함
  TEST_ASSERT_NULL(indexLevelWord(kVoc, NAN, false, false, kLevelNormal, false));
  TEST_ASSERT_NULL(indexLevelWord(kNox, 30, true, false, kLevelWarn, false));
  TEST_ASSERT_NULL(indexLevelWord(kVoc, 30, false, true, kLevelNormal, false));
  TEST_ASSERT_NULL(indexLevelWord(kCo2, 1500, false, false, kLevelWarn, false));
  // 자리: 메인 타일 윗줄 이름 "VOC"(kr14) 뒤 4px ~ 타일 오른쪽 5px 안 (말이 있으면 단위 뺌), 선택 줄 x 103 ~ 단위 앞 4px
  TEST_ASSERT_LESS_OR_EQUAL(115 - 5, 5 + textWidthPx("VOC", 14) + 4 + textWidthPx("매우 높음", 12));
  TEST_ASSERT_LESS_OR_EQUAL(237 - 6 - textWidthPx("지수", 12) - 4, 3 + 100 + textWidthPx("매우 높음 · 환기", 12));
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

// --- 패널 판별 -------------------------------------------------------------

void test_panel_st7789_by_rddid() {
  TEST_ASSERT_EQUAL(PanelKind::ST7789, classifyPanel(0x00528585u, 0));  // 85 85 52
  TEST_ASSERT_EQUAL_STRING("ST7789", panelName(PanelKind::ST7789));
  TEST_ASSERT_TRUE(st7789NeedsInvert(0x00528585u));
  // 손 케이스 모듈 (aqmon-2d70) 실측값
  TEST_ASSERT_EQUAL(PanelKind::ST7789, classifyPanel(0xFFB38181u, 0x00006100u));
  TEST_ASSERT_FALSE(st7789NeedsInvert(0xFFB38181u));
}

void test_panel_ili9341_needs_nonzero_status() {
  TEST_ASSERT_EQUAL(PanelKind::ILI9341, classifyPanel(0, 0x00006100u));
  TEST_ASSERT_EQUAL_STRING("ILI9341", panelName(PanelKind::ILI9341));
}

void test_panel_unknown_when_miso_floats() {
  TEST_ASSERT_EQUAL(PanelKind::Unknown, classifyPanel(0, 0));                    // 모두 0
  TEST_ASSERT_EQUAL(PanelKind::Unknown, classifyPanel(0xFFFFFFFFu, 0xFFFFFFFFu));  // 모두 1
  TEST_ASSERT_EQUAL(PanelKind::Unknown, classifyPanel(0, 0xFFFFFFFFu));
  TEST_ASSERT_EQUAL(PanelKind::Unknown, classifyPanel(0x81, 0x6100));             // 한 바이트만 같음
  TEST_ASSERT_EQUAL(PanelKind::Unknown, classifyPanel(0x93, 0x1234));           // 다른 컨트롤러
  TEST_ASSERT_EQUAL_STRING("unknown", panelName(PanelKind::Unknown));
}

// --- 경고·위험 (UI_DESIGN §4, 히스테리시스 2%) -------------------------------

void test_alert_over_levels_and_hysteresis() {
  LevelTracker t;
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo2, 1000));  // 1000 '초과'가 경고
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kCo2, 1001));
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kCo2, 990));     // 980 넘으면 유지
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo2, 980));
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kCo2, 2500));  // 오를 때는 바로
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kCo2, 1980));  // 위험 2000 - 40 = 1960 넘으면 유지
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kCo2, 1500));
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo2, 500));   // 한 번에 정상까지
}

void test_alert_danger_drops_straight_to_normal() {
  LevelTracker t;
  t.update(kPm25, 90);
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kPm25, 10));
  t.update(kPm25, 90);
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kPm25, 49.5f));  // 경고 50의 2% 안 → 경고에 머묾
}

void test_alert_range_out_both_sides() {
  LevelTracker t;
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kTemp, 23));
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kTemp, 17.9f));
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kTemp, 18.2f));    // 18 + 0.36 미만이면 유지
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kTemp, 18.5f));
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kTemp, 33));
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kTemp, 30));
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kRh, 15));
  TEST_ASSERT_EQUAL(kLevelDanger, t.update(kRh, 20.2f));    // 20 + 0.4 미만
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(kRh, 25));
}

void test_alert_under_and_in_conditions() {
  const Threshold under = {Cond::Under, {10, 0}, {5, 0}};
  TEST_ASSERT_EQUAL(kLevelNormal, rawLevel(under, 10));
  TEST_ASSERT_EQUAL(kLevelWarn, rawLevel(under, 9));
  TEST_ASSERT_EQUAL(kLevelDanger, rawLevel(under, 4));
  const Threshold in = {Cond::In, {40, 60}, {45, 55}};
  TEST_ASSERT_EQUAL(kLevelNormal, rawLevel(in, 30));
  TEST_ASSERT_EQUAL(kLevelWarn, rawLevel(in, 42));
  TEST_ASSERT_EQUAL(kLevelDanger, rawLevel(in, 50));
  LevelTracker t;
  t.update(0, 9, under);
  TEST_ASSERT_EQUAL(kLevelWarn, t.update(0, 10.1f, under));  // 10 + 0.2 미만 유지
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(0, 10.3f, under));
}

void test_alert_nan_resets_and_defaults_sane() {
  LevelTracker t;
  t.update(kCo, 30);
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo, NAN));
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kCo, 9.9f));
  for (int i = 0; i < kItemCount; ++i) {
    const Threshold& th = defaultThreshold(i);
    if (th.cond == Cond::Over) TEST_ASSERT_TRUE(th.danger[0] >= th.warn[0]);
    if (th.cond == Cond::Out) TEST_ASSERT_TRUE(th.danger[0] <= th.warn[0] && th.danger[1] >= th.warn[1]);
    TEST_ASSERT_NOT_NULL(itemInfo(i).label);
  }
  TEST_ASSERT_EQUAL(kLevelNormal, t.update(kItemCount, 1e9f));  // 범위 밖 항목
}

// --- 그래프 축 (C4: screens.cpp → ui::graphScale, REQ-UI-20, DEC-UI-31) ---------------------------

static bool isNiceStep(float step) {
  const float mag = powf(10.0f, floorf(log10f(step) + 1e-6f));
  const float f = step / mag;
  return fabsf(f - 1) < 1e-3f || fabsf(f - 2) < 1e-3f || fabsf(f - 2.5f) < 1e-3f || fabsf(f - 5) < 1e-3f ||
         fabsf(f - 10) < 1e-3f;
}

void test_graph_scale_co2_with_warning_line() {
  const float warn[1] = {1000};
  const GraphScale g = graphScale(400, 800, warn, 1, 100, false);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 200, g.lo);   // 370 → 200 (눈금에 맞춤)
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 1200, g.hi);  // 1030 → 1200
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 200, g.step);
  TEST_ASSERT_EQUAL(0, g.decimals);
}

void test_graph_scale_temperature_range_marks_and_2_5_step() {
  const float warn[2] = {18, 28};  // 온도 기본 범위 외 기준
  const GraphScale g = graphScale(21.0f, 21.4f, warn, 2, 1.0f, true);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 2.5f, g.step);  // (28.5−17.5)/5 = 2.2 → 2.5
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 17.5f, g.lo);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 30.0f, g.hi);
  TEST_ASSERT_EQUAL(1, g.decimals);               // 2.5는 정수가 아님
}

void test_graph_scale_min_span_centers_flat_data() {
  // 값이 거의 같으면 최소 폭 1을 가운데 기준으로: 20.7~21.7 → 여유 → 20.65~21.75, 간격 0.25
  const GraphScale g = graphScale(21.0f, 21.4f, nullptr, 0, 1.0f, true);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.25f, g.step);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 20.5f, g.lo);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 21.75f, g.hi);
  TEST_ASSERT_EQUAL(1, g.decimals);
  // 완전히 같은 값 하나도 폭이 생김
  const GraphScale one = graphScale(5, 5, nullptr, 0, 10, false);
  TEST_ASSERT_TRUE(one.hi - one.lo >= 10);
  TEST_ASSERT_TRUE(one.lo <= 5 && one.hi >= 5);
}

void test_graph_scale_clamps_at_zero_except_temperature() {
  const GraphScale pm = graphScale(0, 2, nullptr, 0, 10, false);  // −4.5~6.5 → 0~6.5
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0, pm.lo);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 2, pm.step);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 8, pm.hi);
  TEST_ASSERT_EQUAL(0, pm.decimals);
  const GraphScale t = graphScale(-5, -3, nullptr, 0, 1, true);  // 영하 온도는 그대로
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.5f, t.step);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, -5.5f, t.lo);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, -2.5f, t.hi);
}

void test_graph_scale_invariants_over_many_ranges() {
  // 데이터·경고선을 포함하고, 끝이 눈금 배수이고, 1·2·2.5·5 × 10^n 간격으로 4~6칸 안팎
  const float los[] = {0, 0.3f, 12, 400, 415, 950, -12, 21.1f, 0.01f, 35000};
  const float spans[] = {0, 0.05f, 1, 3.7f, 55, 600, 4000};
  const float mins[] = {1, 5, 10, 20, 100};
  int cases = 0;
  for (float lo : los)
    for (float sp : spans)
      for (float ms : mins) {
        const float hi = lo + sp;
        const bool neg = lo < 0;
        const float warn[1] = {lo + sp * 0.5f + 7};
        const GraphScale g = graphScale(lo, hi, warn, 1, ms, neg);
        TEST_ASSERT_TRUE(g.step > 0);
        TEST_ASSERT_TRUE(isNiceStep(g.step));
        TEST_ASSERT_TRUE(g.lo <= lo + 1e-3f * fabsf(lo) + 1e-4f);
        TEST_ASSERT_TRUE(g.hi >= hi - 1e-3f * fabsf(hi) - 1e-4f);
        TEST_ASSERT_TRUE(g.hi >= warn[0] - 1e-3f * fabsf(warn[0]));
        TEST_ASSERT_TRUE(g.hi - g.lo >= ms * 0.999f || (!neg && g.lo == 0));  // 0에서 자르면 폭이 줄 수 있음
        if (!neg) TEST_ASSERT_TRUE(g.lo >= 0);
        const float divs = (g.hi - g.lo) / g.step;
        TEST_ASSERT_FLOAT_WITHIN(1e-2f, roundf(divs), divs);  // 끝이 눈금에 맞음
        TEST_ASSERT_TRUE(divs >= 3 - 1e-3f && divs <= 12 + 1e-3f);
        TEST_ASSERT_FLOAT_WITHIN(1e-2f, roundf(g.lo / g.step), g.lo / g.step);
        TEST_ASSERT_EQUAL(fmodf(g.step, 1.0f) != 0 || g.step < 1 ? 1 : 0, g.decimals);
        ++cases;
      }
  TEST_ASSERT_EQUAL(350, cases);
}

// 시간 눈금은 시각에 붙음 (DEC-UI-43): 간격(점)·단위·'몇 전' 글자. 점 단위로 멈추면 소수 한 자리
void test_graph_time_axis_labels() {
  TEST_ASSERT_EQUAL(12, graphTickPoints(0));  // 10초 점 × 12 = 2분
  TEST_ASSERT_EQUAL(15, graphTickPoints(1));  // 15분
  TEST_ASSERT_EQUAL(36, graphTickPoints(2));  // 10분 점 × 36 = 6시간
  TEST_ASSERT_EQUAL(12, graphTickPoints(4));  // 범위 밖
  TEST_ASSERT_EQUAL(12, graphTickPoints(9));  // 범위 밖은 10분
  TEST_ASSERT_EQUAL_STRING("", graphTimeUnit(0));  // HH:MM (사용자 2026-12-06)
  TEST_ASSERT_EQUAL_STRING("", graphTimeUnit(1));
  TEST_ASSERT_EQUAL(2, graphTickLabelEvery(0));  // 10분: 글자 4분마다
  TEST_ASSERT_EQUAL(1, graphTickLabelEvery(1));
  TEST_ASSERT_EQUAL_STRING("시간", graphTimeUnit(2));
  TEST_ASSERT_EQUAL_STRING("", graphTimeUnit(4));  // 범위 밖 = 10분
  char b[16];
  const struct { int p, d; const char* s; } cases[] = {
      // 10분·1시간 그래프는 "-HH:MM" 두 자리, 분은 반올림 (사용자 2026-12-06). 0은 "지금"
      {0, 0, "지금"}, {0, 12, "-00:02"}, {0, 48, "-00:08"}, {0, 30, "-00:05"}, {0, 7, "-00:01"}, {1, 15, "-00:15"},
      {1, 7, "-00:07"}, {1, 180, "-03:00"}, {1, 45, "-00:45"}, {1, 60, "-01:00"}, {1, 345, "-05:45"},
      {1, 359, "-05:59"}, {0, 354, "-00:59"}, {0, 359, "-01:00"}, {0, 360, "-01:00"}, {0, 370, "-01:02"},
      // 24시간("시간")은 그대로. 범위 밖(4)은 10분 그래프로
      {2, 36, "-6"}, {2, 7, "-1.2"}, {2, 288, "-48"}, {2, -3, "지금"}, {4, 12, "-00:02"},
  };
  for (const auto& c : cases) {
    graphAgoLabel(b, sizeof b, c.p, c.d);
    TEST_ASSERT_EQUAL_STRING(c.s, b);
  }
  TEST_ASSERT_EQUAL_STRING("모으는 중 (10초에 한 점)", graphWaitText(0));
  TEST_ASSERT_EQUAL_STRING("모으는 중 (10분에 한 점)", graphWaitText(2));
  TEST_ASSERT_EQUAL_STRING("모으는 중 (10초에 한 점)", graphWaitText(4));
  TEST_ASSERT_EQUAL_STRING("모으는 중 (10초에 한 점)", graphWaitText(-1));
  // 전압 그래프 1분 (점 1초)·10분·1시간
  TEST_ASSERT_EQUAL(kSpan1m, voltSpan(0));
  TEST_ASSERT_EQUAL(0, voltSpan(1));
  TEST_ASSERT_EQUAL(1, voltSpan(2));
  TEST_ASSERT_EQUAL(10, graphTickPoints(kSpan1m));
  TEST_ASSERT_EQUAL_STRING("초", graphTimeUnit(kSpan1m));
  TEST_ASSERT_EQUAL_STRING("모으는 중 (1초에 한 점)", graphWaitText(kSpan1m));
  graphAgoLabel(b, sizeof b, kSpan1m, 37);
  TEST_ASSERT_EQUAL_STRING("-37", b);
}

// 전압 세로축: 데이터를 담고 최소 폭 0.1V, 눈금은 소수 2자리로 딱 떨어짐, 7칸 안쪽
void test_volt_scale() {
  GraphScale g = voltScale(4.690f, 4.715f);  // 25mV 변화가 축의 1/6 넘게 보임
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 0.02f, g.step);
  TEST_ASSERT_TRUE(g.hi - g.lo <= 0.15f);
  for (float lo = 0.0f; lo < 6.5f; lo += 0.137f)
    for (float sp : {0.0f, 0.005f, 0.05f, 0.099f, 0.12f, 0.3f, 0.8f, 2.0f, 4.0f}) {
      g = voltScale(lo, lo + sp);
      TEST_ASSERT_EQUAL(2, g.decimals);
      TEST_ASSERT_TRUE(g.lo >= 0 && g.lo <= lo + 1e-3f && g.hi >= lo + sp - 1e-3f);
      TEST_ASSERT_TRUE(g.hi - g.lo >= 0.0999f || g.lo == 0);
      const float n = (g.hi - g.lo) / g.step, cent = g.step * 100;
      TEST_ASSERT_FLOAT_WITHIN(0.02f, roundf(n), n);
      TEST_ASSERT_FLOAT_WITHIN(1e-3f, roundf(cent), cent);
      TEST_ASSERT_TRUE(n <= 7.02f);
    }
}

// --- 경고 기준 글자 (C4: screens.cpp → alert) -------------------------------------------------

void test_threshold_text_and_same_values() {
  char b[24];
  formatThresholdValues(b, sizeof b, defaultThreshold(kCo2), false, 0);
  TEST_ASSERT_EQUAL_STRING("1000", b);
  formatThresholdValues(b, sizeof b, defaultThreshold(kTemp), false, 0);
  TEST_ASSERT_EQUAL_STRING("18~28", b);
  formatThresholdValues(b, sizeof b, defaultThreshold(kTemp), true, 1);
  TEST_ASSERT_EQUAL_STRING("16.0~32.0", b);

  Threshold t = defaultThreshold(kCo2);
  TEST_ASSERT_TRUE(sameThresholdValues(t, defaultThreshold(kCo2), false));
  t.warn[1] = 123;  // 초과 조건은 [1]을 안 씀
  TEST_ASSERT_TRUE(sameThresholdValues(t, defaultThreshold(kCo2), false));
  t.danger[0] = 2500;
  TEST_ASSERT_TRUE(sameThresholdValues(t, defaultThreshold(kCo2), false));
  TEST_ASSERT_FALSE(sameThresholdValues(t, defaultThreshold(kCo2), true));
  t = defaultThreshold(kCo2);
  t.cond = Cond::Under;
  TEST_ASSERT_FALSE(sameThresholdValues(t, defaultThreshold(kCo2), false));

  TEST_ASSERT_EQUAL(0, thresholdDecimals(18));
  TEST_ASSERT_EQUAL(1, thresholdDecimals(18.5f));
  TEST_ASSERT_EQUAL(1, thresholdDecimals(-2.5f));
  TEST_ASSERT_EQUAL(0, thresholdDecimals(0.04f));  // 0.05 이하는 정수로
  TEST_ASSERT_EQUAL(1, thresholdDecimals(0.06f));
}

// --- 시각·팬 세정·취침 일정 글자 (C4: screens.cpp·main.cpp → ui) -----------------------------

void test_format_hhmm() {
  char b[6];
  formatHhmm(b, sizeof b, 0);
  TEST_ASSERT_EQUAL_STRING("00:00", b);
  formatHhmm(b, sizeof b, 7 * 60 + 5);
  TEST_ASSERT_EQUAL_STRING("07:05", b);
  formatHhmm(b, sizeof b, 1430);
  TEST_ASSERT_EQUAL_STRING("23:50", b);
  formatHhmm(b, sizeof b, 1440);
  TEST_ASSERT_EQUAL_STRING("00:00", b);
}

void test_format_local_clock_with_tz() {
  const uint32_t t0 = 1704067200u;  // 2024-01-01 00:00 UTC
  char b[32];
  formatLocalClockTz(b, sizeof b, false, t0, 540);
  TEST_ASSERT_EQUAL_STRING("모름 (허브 시각 전)", b);
  formatLocalClockTz(b, sizeof b, true, 0, 540);
  TEST_ASSERT_EQUAL_STRING("모름 (허브 시각 전)", b);
  formatLocalClockTz(b, sizeof b, true, t0, 540);
  TEST_ASSERT_EQUAL_STRING("09:00 (UTC+9)", b);
  formatLocalClockTz(b, sizeof b, true, t0 + 59, 0);
  TEST_ASSERT_EQUAL_STRING("00:00 (UTC+0)", b);
  formatLocalClockTz(b, sizeof b, true, t0, 330);
  TEST_ASSERT_EQUAL_STRING("05:30 (UTC+5:30)", b);
  formatLocalClockTz(b, sizeof b, true, t0, -180);
  TEST_ASSERT_EQUAL_STRING("21:00 (UTC-3)", b);
  formatLocalClockTz(b, sizeof b, true, t0, -570);
  TEST_ASSERT_EQUAL_STRING("14:30 (UTC-9:30)", b);
  formatLocalClockTz(b, sizeof b, true, t0, 840);
  TEST_ASSERT_EQUAL_STRING("14:00 (UTC+14)", b);
}

void test_format_fan_clean() {
  char b[kFanCleanTextLen];
  formatFanClean(b, sizeof b, false, true, true, 100, 7);
  TEST_ASSERT_EQUAL_STRING("-", b);
  formatFanClean(b, sizeof b, true, true, true, 100, 7);
  TEST_ASSERT_EQUAL_STRING("세정 중 · 7일 주기", b);
  formatFanClean(b, sizeof b, true, false, false, 100, 7);
  TEST_ASSERT_EQUAL_STRING("기록 없음 · 7일 주기", b);
  formatFanClean(b, sizeof b, true, false, true, 3 * 86400 + 4 * 3600 + 3599, 7);
  TEST_ASSERT_EQUAL_STRING("3일 전 · 7일 주기", b);
  formatFanClean(b, sizeof b, true, false, true, 0, 30);
  TEST_ASSERT_EQUAL_STRING("0시간 전 · 30일 주기", b);
  formatFanClean(b, sizeof b, true, false, true, 86399, 7);  // 하루 안은 시간만
  TEST_ASSERT_EQUAL_STRING("23시간 전 · 7일 주기", b);
  formatFanClean(b, sizeof b, true, false, true, 3 * 86400, 0);  // 자동 청소 끔 (0.4.1)
  TEST_ASSERT_EQUAL_STRING("3일 전 · 자동 끔", b);
  // 예전 화면 버퍼(40)는 이 길이(41바이트)에서 "주기"가 UTF-8 중간에 잘렸음
  formatFanClean(b, sizeof b, true, false, true, 12 * 86400 + 15 * 3600, 30);
  TEST_ASSERT_EQUAL_STRING("12일 전 · 30일 주기", b);
  formatFanClean(b, sizeof b, true, false, true, 0xFFFFFFFFu, 30);  // 최악 길이도 버퍼 안
  TEST_ASSERT_EQUAL_STRING("49710일 전 · 30일 주기", b);
}

void test_sleep_schedule_from_settings() {
  Settings s;
  SleepSchedule d = sleepScheduleOf(s);
  TEST_ASSERT_FALSE(d.enabled);
  TEST_ASSERT_EQUAL(23 * 60, d.start_min);
  TEST_ASSERT_EQUAL(7 * 60, d.end_min);
  TEST_ASSERT_EQUAL(10, d.brightness_pct);
  s.sleep_enabled = true;
  s.sleep_start_min = 1430;
  s.sleep_end_min = 0;
  s.sleep_brightness_pct = 100;
  d = sleepScheduleOf(s);
  TEST_ASSERT_TRUE(d.enabled);
  TEST_ASSERT_EQUAL(1430, d.start_min);
  TEST_ASSERT_EQUAL(0, d.end_min);
  TEST_ASSERT_EQUAL(100, d.brightness_pct);
  // 일정이 판정에 그대로 쓰임: 23:50~00:00
  TEST_ASSERT_TRUE(inSleepWindow(d, 1704067200u - 5 * 60, 0));
  TEST_ASSERT_FALSE(inSleepWindow(d, 1704067200u, 0));
}

// 경고 기준 편집 화면의 근거 기관 줄: 14px로 x 10~230 (220px) 안 (DEC-UI-41, 12px로 줄이지 않음)
void test_threshold_source_fits_14px() {
  for (int k = 0; k < kItemCount; ++k)
    for (int d = 0; d < 2; ++d) {
      const char* src = thresholdSource(k, d == 1);
      if (textWidthPx(src, 14) > 220) TEST_FAIL_MESSAGE(src);
    }
}

// 값 갱신 신호 (사용자 2026-12-25): 새로 읽은 순간만 0.3초 초록, 값을 못 내면 붉은 X, 기다림·예열·멈춤은 회색
namespace {
ui::BeatIn okIn(uint32_t updated, uint32_t held_end = 0, bool held = false) {
  ui::BeatIn in;
  in.updated_ms = updated;
  in.state = ui::SensorState::Ok;
  in.held = held;
  in.held_end_ms = held_end;
  return in;
}
}  // namespace

void test_beat_state() {
  using ui::Beat;
  TEST_ASSERT_EQUAL(Beat::Flash, ui::beatJudge(okIn(10000), 10000, 1000));
  TEST_ASSERT_EQUAL(Beat::Flash, ui::beatJudge(okIn(10000), 10299, 1000));
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(okIn(10000), 10300, 1000));
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(okIn(10000), 15000, 1000));   // 1초 주기: 최소 5초까지는 기다림
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(okIn(10000), 15001, 1000));  // 값 멈춤 = 붉은 !
  // SCD41 저전력 30초: 90초까지 회색
  const uint32_t scd = ui::beatPeriodMs(ui::kScd41);
  TEST_ASSERT_EQUAL(30000u, scd);
  TEST_ASSERT_EQUAL(5000u, ui::beatPeriodMs(ui::kScd41, false));
  TEST_ASSERT_EQUAL(90000u, ui::beatStaleMs(ui::beatPeriodMs(ui::kSht45, true, 30000)));  // 측정 설정 30초
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(okIn(1000), 91000, scd));
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(okIn(1000), 91001, scd));
  TEST_ASSERT_EQUAL(6000u, ui::beatStaleMs(ui::beatPeriodMs(ui::kSht45)));  // 2초 × 3
  // millis 넘침 (49.7일): 넘기 직전 읽음 → 넘은 뒤에도 방금 읽은 것으로
  TEST_ASSERT_EQUAL(Beat::Flash, ui::beatJudge(okIn(0xFFFFFF00u), 0x00000010u, 1000));
  // Ok인데 아직 값 없음: 준비 중 (파란 테두리)
  TEST_ASSERT_EQUAL(Beat::Warm, ui::beatJudge(okIn(0), 50000, 1000));
}

// 상태별 모양: 없음 X · 오류 ! · 예열·켠 직후 파란 테두리 (새 값이면 밝게)
void test_beat_down_and_wait() {
  using ui::Beat;
  ui::BeatIn in;
  in.state = ui::SensorState::Missing;
  in.settled = false;  // 부팅 뒤 10초 전: 드라이버가 아직 첫 초기화 중 → 준비 중
  TEST_ASSERT_EQUAL(Beat::Warm, ui::beatJudge(in, 3000, 1000));
  in.settled = true;   // SCD41 미연결 (지금 기기)
  TEST_ASSERT_EQUAL(Beat::Missing, ui::beatJudge(in, 12000, 30000));
  in.state = ui::SensorState::Error;  // 오류: 부팅 직후라도 !, 방금 읽은 값이 있어도 ! (SEN68 상태 비트 오류는 값 유지)
  in.settled = false;
  in.updated_ms = 2000;
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(in, 5000, 1000));
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(in, 2100, 1000));
  in.state = ui::SensorState::Warmup;  // 예열: 첫 값 전 어두운 파랑 테두리
  in.updated_ms = 0;
  TEST_ASSERT_EQUAL(Beat::Warm, ui::beatJudge(in, 40000, 30000));
  in.updated_ms = 39900;               // 예열 중 방금 새 값 → 밝은 파랑 테두리
  TEST_ASSERT_EQUAL(Beat::WarmFlash, ui::beatJudge(in, 40000, 1000));
  TEST_ASSERT_EQUAL(Beat::Warm, ui::beatJudge(in, 40300, 1000));
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(in, 39900 + 5001, 1000));  // 예열 중 읽기가 끊김 → !
  ui::BeatSettle s;
  TEST_ASSERT_FALSE(s.update(9999));
  TEST_ASSERT_TRUE(s.update(10000));
  TEST_ASSERT_TRUE(s.update(5));  // millis가 넘쳐도 그대로
  // 일부러 멈춘 동안은 예열·오류여도 회색 점 (SEN68 재부팅 중 예열로 바뀌어도)
  in.held = true;
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(in, 200000, 1000));
  in.state = ui::SensorState::Error;
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(in, 200000, 1000));
}

// 오류 종류 고정 문구: 원인별·SEN68 비트 우선순위·값 멈춤·정상이면 없음
void test_fault_text() {
  using ui::Beat;
  using ui::FaultKind;
  using ui::SensorState;
  TEST_ASSERT_EQUAL_STRING("응답 없음", ui::faultText(SensorState::Error, FaultKind::Nack, 0, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("CRC 오류", ui::faultText(SensorState::Error, FaultKind::Crc, 0, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("시간 초과", ui::faultText(SensorState::Error, FaultKind::Timeout, 0, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("신호 없음", ui::faultText(SensorState::Error, FaultKind::NoSignal, 0, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("수신 오류", ui::faultText(SensorState::Error, FaultKind::BadData, 0, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("오류", ui::faultText(SensorState::Error, FaultKind::None, 0, Beat::Fault));
  // SEN68 상태 비트: 팬 오류(4)가 가장 먼저, 그다음 PM(11)·가스(7)·HCHO(10)·온습도(6)·팬 속도(21)
  const uint32_t all = (1ul << 4) | (1ul << 6) | (1ul << 7) | (1ul << 10) | (1ul << 11) | (1ul << 21);
  TEST_ASSERT_EQUAL_STRING("팬 오류", ui::faultText(SensorState::Error, FaultKind::Status, all, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("PM 오류", ui::faultText(SensorState::Error, FaultKind::Status, all & ~(1ul << 4), Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("가스 오류", ui::faultText(SensorState::Error, FaultKind::Status, (1ul << 7) | (1ul << 6), Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("HCHO 오류", ui::faultText(SensorState::Error, FaultKind::Status, 1ul << 10, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("온습도 오류", ui::faultText(SensorState::Error, FaultKind::Status, 1ul << 6, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("팬 속도 이상", ui::faultText(SensorState::Error, FaultKind::Status, 1ul << 21, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("상태 오류", ui::faultText(SensorState::Error, FaultKind::Status, 1ul << 9, Beat::Fault));
  // 정상·예열인데 값 멈춤
  TEST_ASSERT_EQUAL_STRING("값 멈춤", ui::faultText(SensorState::Ok, FaultKind::None, 0, Beat::Fault));
  TEST_ASSERT_EQUAL_STRING("값 멈춤", ui::faultText(SensorState::Warmup, FaultKind::None, 0, Beat::Fault));
  // 정상으로 돌아오면 사라짐, 없음은 문구 없음 (X·"응답 없음"이 따로)
  TEST_ASSERT_NULL(ui::faultText(SensorState::Ok, FaultKind::None, 0, Beat::Idle));
  TEST_ASSERT_NULL(ui::faultText(SensorState::Missing, FaultKind::None, 0, Beat::Missing));
  // 글자 폭: I2C 스캔 오른쪽 자리 (이름 끝 약 x 115 ~ 228) 안
  for (const char* t : {"온습도 오류", "HCHO 오류", "가스 오류", "수신 오류"})
    if (textWidthPx(t, 14) > 108) TEST_FAIL_MESSAGE(t);
  // 센서 값 화면 머리줄: 점 + 알약 (x 16, 폭 = 글자 + 14) + 6 ~ 오른쪽 끝 234 안 (센서별로 나올 수 있는 문구)
  struct Head { const char* pill; std::initializer_list<const char*> texts; };
  const Head heads[] = {
      {"SEN68 · I2C 0x6B", {"팬 오류", "PM 오류", "가스 오류", "HCHO 오류", "온습도 오류", "팬 속도 이상", "상태 오류",
                            "응답 없음", "CRC 오류", "시간 초과", "값 멈춤"}},
      {"SCD41 · I2C 0x62", {"응답 없음", "CRC 오류", "시간 초과", "값 멈춤"}},
      {"SHT45 · I2C 0x44", {"응답 없음", "CRC 오류", "시간 초과", "값 멈춤"}},
      {"ZE07-CO · UART1", {"신호 없음", "수신 오류", "값 멈춤"}},
  };
  for (const Head& h : heads)
    for (const char* t : h.texts)
      if (16 + textWidthPx(h.pill, 14) + 14 + 6 + textWidthPx(t, 14) > 234) TEST_FAIL_MESSAGE(t);
}

// 일부러 멈춤 (SEN68 팬 청소·재부팅, SHT45 가열 뒤, SCD41 동작): 멈춘 동안 회색, 끝난 뒤부터 멈춤 기준을 다시 셈
void test_beat_held_fan_clean() {
  using ui::Beat;
  // 마지막 읽기 10000, 멈춤 10500~22500
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(okIn(10000, 0, true), 20000, 1000));  // 멈춤 중: 10초 지나도 회색
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(okIn(10000, 22500), 22500, 1000));    // 끝난 순간
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(okIn(10000, 22500), 27500, 1000));    // 끝난 뒤 5초까지
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(okIn(10000, 22500), 27501, 1000));
  // 멈춘 뒤 새 값이 오면 그 값부터 (예전 끝 시각은 무시)
  TEST_ASSERT_EQUAL(Beat::Flash, ui::beatJudge(okIn(23000, 22500), 23100, 1000));
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(okIn(23000, 22500), 28001, 1000));
  // 멈춤 중에도 새 값을 읽으면 깜빡임
  TEST_ASSERT_EQUAL(Beat::Flash, ui::beatJudge(okIn(20000, 0, true), 20100, 1000));
  // SHT45 가열 뒤 5분: 값을 안 쓰는 동안 회색, 끝난 뒤 6초 넘게 새 값 없으면 !
  const uint32_t sht = ui::beatPeriodMs(ui::kSht45);
  TEST_ASSERT_EQUAL(Beat::Idle, ui::beatJudge(okIn(1000, 0, true), 1000 + 300000, sht));
  TEST_ASSERT_EQUAL(Beat::Fault, ui::beatJudge(okIn(1000, 301000), 301000 + 6001, sht));
  // 멈춤 끝 기억
  ui::BeatHold h;
  bool held[ui::kSensorCount] = {};
  held[ui::kScd41] = true;
  h.update(held, 5000);
  TEST_ASSERT_EQUAL_UINT32(0, h.end_ms[ui::kScd41]);
  held[ui::kScd41] = false;
  h.update(held, 7000);
  TEST_ASSERT_EQUAL_UINT32(7000, h.end_ms[ui::kScd41]);
  h.update(held, 9000);
  TEST_ASSERT_EQUAL_UINT32(7000, h.end_ms[ui::kScd41]);
  TEST_ASSERT_EQUAL_UINT32(0, h.end_ms[ui::kSen68]);
}

void test_item_sensor() {
  TEST_ASSERT_EQUAL(ui::kSen68, ui::itemSensor(ui::kPm25, ui::TempSource::Sht45));
  TEST_ASSERT_EQUAL(ui::kSen68, ui::itemSensor(ui::kHcho, ui::TempSource::Sht45));
  TEST_ASSERT_EQUAL(ui::kScd41, ui::itemSensor(ui::kCo2, ui::TempSource::Sht45));
  TEST_ASSERT_EQUAL(ui::kZe07, ui::itemSensor(ui::kCo, ui::TempSource::Sht45));
  // 온습도는 지금 출처를 따라감
  TEST_ASSERT_EQUAL(ui::kSht45, ui::itemSensor(ui::kTemp, ui::TempSource::Sht45));
  TEST_ASSERT_EQUAL(ui::kSen68, ui::itemSensor(ui::kRh, ui::TempSource::Sen68));
  TEST_ASSERT_EQUAL(ui::kScd41, ui::itemSensor(ui::kTemp, ui::TempSource::Scd41));
  TEST_ASSERT_EQUAL(ui::kSht45, ui::itemSensor(ui::kTemp, ui::TempSource::None));
  TEST_ASSERT_EQUAL(-1, ui::itemSensor(ui::kItemCount, ui::TempSource::Sht45));
}

// 화면 켤 때 번쩍임 없게 (사용자 2026-12-25): 깨움 → 새 화면 보냄 → 120ms 백라이트 0 → 120ms에 걸쳐 설정 밝기
void test_backlight_ramp() {
  ui::BacklightRamp r;
  TEST_ASSERT_EQUAL(0, r.level(0, 200));  // 부팅: 첫 화면을 보내기 전 0
  r.framePushed(1000);
  TEST_ASSERT_EQUAL(0, r.level(1000, 200));
  TEST_ASSERT_EQUAL(0, r.level(1119, 200));  // 패널 안정 전
  TEST_ASSERT_EQUAL(0, r.level(1120, 200));
  TEST_ASSERT_EQUAL(100, r.level(1180, 200));  // 서서히 (절반)
  TEST_ASSERT_TRUE(r.ramping(1239));
  TEST_ASSERT_EQUAL(200, r.level(1240, 200));
  TEST_ASSERT_FALSE(r.ramping(1240));
  r.settle(1240);
  TEST_ASSERT_EQUAL(37, r.level(5000, 37));  // 다 켜진 뒤는 설정·취침 밝기 그대로
  // 끄고 다시 켬: 깨우기만 하고 화면을 아직 안 보냈으면 0 (그 사이 시간이 지나도)
  r.panelOff();
  TEST_ASSERT_EQUAL(0, r.level(9000, 200));
  r.panelWoken();
  TEST_ASSERT_EQUAL(0, r.level(9500, 200));
  TEST_ASSERT_TRUE(r.ramping(9500));
  r.framePushed(9530);
  r.framePushed(9600);  // 두 번째 화면은 시작 시각을 바꾸지 않음
  TEST_ASSERT_EQUAL(200, r.level(9530 + 240, 200));
  // 터치 → 보이기 시작까지: 화면 그리기·보내기(~50ms) + 120ms < 0.4초, 다 밝아지기까지 + 240ms
  TEST_ASSERT_TRUE(50 + ui::BacklightRamp::kSettleMs + ui::BacklightRamp::kFadeMs <= 400);
  // millis 넘침
  ui::BacklightRamp w;
  w.framePushed(0xFFFFFFF0u);
  TEST_ASSERT_EQUAL(0, w.level(0x00000010u, 200));
  TEST_ASSERT_EQUAL(200, w.level(0xFFFFFFF0u + 240, 200));
}

// --- 시각 설정 날짜 계산 (사용자 2026-12-26) -------------------------------------------------------
static LocalDateTime dt(int y, int mo, int d, int h = 0, int mi = 0) {
  LocalDateTime t;
  t.year = y; t.month = mo; t.day = d; t.hour = h; t.minute = mi;
  return t;
}
static void sameTime(const LocalDateTime& want, const LocalDateTime& got) {
  char a[24], b[24];
  snprintf(a, sizeof a, "%04d-%02d-%02d %02d:%02d", want.year, want.month, want.day, want.hour, want.minute);
  snprintf(b, sizeof b, "%04d-%02d-%02d %02d:%02d", got.year, got.month, got.day, got.hour, got.minute);
  TEST_ASSERT_EQUAL_STRING(a, b);
}

void test_clock_epoch_and_timezone() {
  TEST_ASSERT_EQUAL_UINT32(1709164800u, utcEpoch(dt(2024, 2, 29), 0));  // 2024-02-29 00:00 UTC
  TEST_ASSERT_EQUAL_UINT32(1798261500u, utcEpoch(dt(2026, 12, 26, 14, 5), 540));
  sameTime(dt(2026, 12, 26, 14, 5), localDateTime(1798261559u, 540));  // 초는 버림
  sameTime(dt(2027, 1, 1, 0, 0), localDateTime(utcEpoch(dt(2026, 12, 31, 15, 0), 0), 540));  // 시간대로 해가 넘어감
  sameTime(dt(2028, 2, 29, 21, 0), localDateTime(utcEpoch(dt(2028, 3, 1, 0, 0), 0), -180));
  sameTime(dt(2027, 1, 1, 5, 15), localDateTime(utcEpoch(dt(2026, 12, 31, 23, 45), 0), 330));
  for (int tz : {-720, -210, 0, 330, 540, 840})
    for (int y = kClockYearMin; y <= kClockYearMax; ++y)
      for (int m = 1; m <= 12; ++m)
        for (int d : {1, daysInMonth(y, m)}) {
          const uint32_t e = utcEpoch(dt(y, m, d, 23, 59), tz);
          TEST_ASSERT_TRUE(util::epochValid(e));
          sameTime(dt(y, m, d, 23, 59), localDateTime(e, tz));
        }
}

void test_clock_month_end_and_leap_year() {
  TEST_ASSERT_EQUAL(28, daysInMonth(2026, 2));
  TEST_ASSERT_EQUAL(29, daysInMonth(2028, 2));
  TEST_ASSERT_EQUAL(28, daysInMonth(2100, 2));
  TEST_ASSERT_EQUAL(29, daysInMonth(2000, 2));
  sameTime(dt(2026, 3, 1), stepClock(dt(2026, 2, 28), ClockField::Day, 1));
  sameTime(dt(2028, 2, 29), stepClock(dt(2028, 2, 28), ClockField::Day, 1));
  sameTime(dt(2028, 2, 29), stepClock(dt(2028, 3, 1), ClockField::Day, -1));
  sameTime(dt(2026, 2, 28, 9, 30), stepClock(dt(2026, 1, 31, 9, 30), ClockField::Month, 1));
  sameTime(dt(2028, 2, 29), stepClock(dt(2028, 3, 31), ClockField::Month, -1));
  sameTime(dt(2029, 2, 28), stepClock(dt(2028, 2, 29), ClockField::Year, 1));
  sameTime(dt(2027, 1, 31), stepClock(dt(2026, 12, 31), ClockField::Month, 1));
  sameTime(dt(2027, 1, 1, 0, 0), stepClock(dt(2026, 12, 31, 23, 59), ClockField::Minute, 1));
  sameTime(dt(2026, 12, 31, 23, 10), stepClock(dt(2027, 1, 1, 0, 10), ClockField::Hour, -1));
  sameTime(dt(2028, 2, 29, 0, 5), stepClock(dt(2028, 2, 28, 23, 55), ClockField::Minute, 10));
}

static LogRow logRow(LogKind k, uint8_t arg, uint32_t data) {
  LogRow r;
  r.kind = k;
  r.arg = arg;
  r.data = data;
  r.epoch = 1798261533u;  // 2026-12-26 14:05:33 KST
  return r;
}
static void sameText(const char* want, LogKind k, uint32_t arg, uint32_t data) {
  char buf[96];
  formatLogText(buf, sizeof buf, logRow(k, static_cast<uint8_t>(arg), data), 540);
  TEST_ASSERT_EQUAL_STRING(want, buf);
}

void test_log_time_text() {
  char buf[32];
  LogRow r = logRow(LogKind::Start, 0, 0);
  formatLogTime(buf, sizeof buf, r, 540);
  TEST_ASSERT_EQUAL_STRING("12-26 14:05:33", buf);
  formatLogTime(buf, sizeof buf, r, 600);
  TEST_ASSERT_EQUAL_STRING("12-26 15:05:33", buf);
  r.epoch = 0;
  r.boot = 12;
  r.uptime_ms = 3723900;
  formatLogTime(buf, sizeof buf, r, 540);
  TEST_ASSERT_EQUAL_STRING("부팅 12 +01:02:03", buf);
}

void test_log_row_text() {
  using namespace sensors;
  const uint32_t lines = kScanSdaHigh | kScanSclHigh;
  sameText("응답 없음: SCD41", LogKind::Scan, 5, lines);
  sameText("응답 없음: SHT45·SCD41·SEN68", LogKind::Scan, 0, kScanLinesUnknown);
  sameText("응답 없음: SCD41", LogKind::Scan, 1, lines | kScanSen68Busy);
  sameText("점검: SDA LOW", LogKind::Scan, 0, kScanSclHigh | kScanSkipped);
  sameText("점검: SDA·SCL LOW", LogKind::Scan, 0, kScanSkipped);
  sameText("SCD41 통신 오류: 응답 없음", LogKind::Err, ui::kScd41, kErrNack);
  sameText("SEN68 통신 오류: CRC", LogKind::Err, ui::kSen68, kErrCrc);
  sameText("SHT45 통신 오류: 시간 초과", LogKind::Err, ui::kSht45, kErrTimeout);
  sameText("버스 복구: SCD41, SDA 풀림", LogKind::Recover, 2, kRecProblem | kRecReleased | kRecSdaAfter);
  sameText("버스 복구: SCD41, SDA 안 풀림", LogKind::Recover, 2, kRecProblem);
  sameText("부팅 때 버스 복구: SDA 정상", LogKind::Recover, 0, kRecBoot | kRecSdaBefore | kRecSdaAfter);
  sameText("SEN68 팬 청소 끝남", LogKind::Fan, 0, kFanDone);
  sameText("SEN68 상태 정상", LogKind::Status, 0, 0);
  sameText("SEN68 이상: 팬 속도·PM", LogKind::Status, 0, 0x8800);
  sameText("점검 간격 0.5초 (문제)", LogKind::Mode, 1, 500);
  sameText("점검 간격 60초", LogKind::Mode, 0, 60000);
  sameText("SCD41 다시 초기화", LogKind::Restart, ui::kScd41, 0);
  sameText("ZE07 상태: 정상", LogKind::State, ui::kZe07, static_cast<uint32_t>(sensors::State::Ok));
  sameText("SDA LOW 시작", LogKind::Line, 0, 1);
  sameText("SCL LOW 풀림", LogKind::Line, 1, 0);
  sameText("부팅 57번째: 저전압", LogKind::Boot, 9, 57);
  TEST_ASSERT_EQUAL(static_cast<int>(sensors::I2cEv::Remote), static_cast<int>(LogKind::Remote));
  sameText("원격: SEN68 멈춤 시작", LogKind::Remote, 0, sensors::kRemoteStart);
  sameText("원격: Wi-Fi 멈춤 끝 (시간)", LogKind::Remote, 5, sensors::kRemoteTimeout);
  sameText("원격: 화면 끝 (해제)", LogKind::Remote, 3, sensors::kRemoteRelease);
  sameText("원격: 밝기 끝", LogKind::Remote, 4, sensors::kRemoteEnd);
  sameText("SHT45 가열 건조 시작", LogKind::Action, static_cast<uint32_t>(sensors::Action::Sht45Heat), kActStart);
  sameText("Wi-Fi 연결 (-58 dBm)", LogKind::Wifi, 1, static_cast<uint32_t>(-58));
  sameText("Wi-Fi 끊김 (이유 8)", LogKind::Wifi, 0, 8);
  sameText("허브 끊김", LogKind::Hub, 0, 0);
  sameText("여유 메모리 최저 81 KB", LogKind::Heap, 0, 83000);
  sameText("시각 맞춤 (허브), 전 모름", LogKind::Clock, 0, 0);
  sameText("시각 맞춤 (화면), 전 12-26 14:05", LogKind::Clock, 1, 1798261533u);
  sameText("시각 맞춤 (서버), 전 모름", LogKind::Clock, 3, 0);  // SmartThings 서버 (직결)
  sameText("시각 맞춤 (NTP), 전 12-26 14:05", LogKind::Clock, 4, 1798261533u);
  sameText("추정 시각으로 시작", LogKind::Clock, 2, 0);
  sameText("기록 중지", LogKind::Pause, 0, 0);
  sameText("기록 재시작", LogKind::Resume, 0, 0);
  sameText("못 읽은 사건 40개", LogKind::Lost, 0, 40);
  sameText("I2C 속도 50 → 100 kHz", LogKind::I2cSpeed, 50, 100);
  sameText("새 펌웨어 확정 못 함 → 이전 펌웨어", LogKind::Ota, 0, 0);
  sameText("직결 끊김", LogKind::Direct, 0, 0);
  sameText("직결 연결", LogKind::Direct, 1, 0);
  sameText("직결 연결 (72초 끊김)", LogKind::Direct, 1, 72);
  sameText("직결: 앱에서 기기 삭제됨", LogKind::Direct, 2, 0);
  sameText("직결 시작 실패", LogKind::Direct, 3, 0);
  sameText("사건 200 (1, 2)", static_cast<LogKind>(200), 1, 2);
}

void test_log_used_pct() {
  TEST_ASSERT_EQUAL(0, logUsedPct(0, 98304));
  TEST_ASSERT_EQUAL(0, logUsedPct(500, 0));
  TEST_ASSERT_EQUAL(1, logUsedPct(40, 98304));
  TEST_ASSERT_EQUAL(50, logUsedPct(49152, 98304));
  TEST_ASSERT_EQUAL(100, logUsedPct(98305, 98304));
}

void test_clock_range_ends() {
  sameTime(dt(2025, 1, 1, 0, 0), stepClock(dt(2025, 1, 1, 0, 0), ClockField::Minute, -1));
  sameTime(dt(2025, 1, 1, 0, 0), stepClock(dt(2025, 1, 1, 0, 0), ClockField::Month, -1));
  sameTime(dt(2025, 6, 1), stepClock(dt(2025, 6, 1), ClockField::Year, -1));
  sameTime(dt(2099, 12, 31, 23, 59), stepClock(dt(2099, 12, 31, 23, 59), ClockField::Day, 1));
  sameTime(dt(2099, 6, 1), stepClock(dt(2099, 6, 1), ClockField::Year, 1));
  sameTime(dt(2025, 1, 1), clampClock(dt(2024, 5, 5, 5, 5)));
}

// I2C 상태/설정 문구 (사용자 2026-12-26): 이름 뒤 괄호 ID, 시리얼 통일, 장치 연결·복구 한 줄
void test_i2c_status_text() {
  char b[80];
  ui::formatI2cName(b, sizeof b, "SHT45", 0x44);
  TEST_ASSERT_EQUAL_STRING("SHT45 (ID 0x44)", b);
  const uint8_t ex[] = {0x3C, 0x50};
  ui::formatI2cUnknown(b, sizeof b, ex, 1);
  TEST_ASSERT_EQUAL_STRING("알 수 없음 (ID 0x3C)", b);
  ui::formatI2cUnknown(b, sizeof b, ex, 2);
  TEST_ASSERT_EQUAL_STRING("알 수 없음 (ID 0x3C·0x50)", b);
  char small[12];
  ui::formatI2cUnknown(small, sizeof small, ex, 2);  // 잘려도 끝 0
  TEST_ASSERT_TRUE(strlen(small) < sizeof small);
  // 시리얼: 세 센서 같은 꼴, 기대와 다른 이름만 붉게
  TEST_ASSERT_FALSE(ui::formatI2cSerial(b, sizeof b, "SHT45", "", "1A2B3C4D"));
  TEST_ASSERT_EQUAL_STRING("시리얼 1A2B3C4D", b);
  TEST_ASSERT_FALSE(ui::formatI2cSerial(b, sizeof b, "SCD41", "SCD41", "586DD9073BA9"));
  TEST_ASSERT_EQUAL_STRING("시리얼 586DD9073BA9", b);
  TEST_ASSERT_TRUE(ui::formatI2cSerial(b, sizeof b, "SCD41", "SCD40", "586DD9073BA9"));
  TEST_ASSERT_EQUAL_STRING("SCD40 감지, 시리얼 586DD9073BA9", b);
  TEST_ASSERT_FALSE(ui::formatI2cSerial(b, sizeof b, "SEN68", "SEN68", ""));
  TEST_ASSERT_EQUAL_STRING("시리얼 못 읽음", b);
  TEST_ASSERT_FALSE(ui::formatI2cSerial(b, sizeof b, "SHT45", nullptr, nullptr));
  TEST_ASSERT_EQUAL_STRING("시리얼 못 읽음", b);
  // 장치 연결·복구
  ui::formatI2cCount(b, sizeof b, 2, 3, 0);
  TEST_ASSERT_EQUAL_STRING("장치 연결(예상) : 2(3) 개", b);
  ui::formatI2cCount(b, sizeof b, 2, 3, 2);
  TEST_ASSERT_EQUAL_STRING("장치 연결(예상):2(3)개", b);
  ui::formatI2cCount(b, sizeof b, 2, 3, 9);  // 범위 밖 → 가장 짧은 꼴
  TEST_ASSERT_EQUAL_STRING("장치 연결(예상):2(3)개", b);
  ui::formatI2cRecover(b, sizeof b, 0);
  TEST_ASSERT_EQUAL_STRING("복구 0회", b);
  ui::formatI2cRecover(b, sizeof b, 999);
  TEST_ASSERT_EQUAL_STRING("복구 999회", b);
  ui::formatI2cRecover(b, sizeof b, 1000);
  TEST_ASSERT_EQUAL_STRING("복구 999+", b);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_backlight_ramp);
  RUN_TEST(test_beat_state);
  RUN_TEST(test_beat_down_and_wait);
  RUN_TEST(test_fault_text);
  RUN_TEST(test_item_sensor);
  RUN_TEST(test_beat_held_fan_clean);
  RUN_TEST(test_panel_st7789_by_rddid);
  RUN_TEST(test_panel_ili9341_needs_nonzero_status);
  RUN_TEST(test_panel_unknown_when_miso_floats);
  RUN_TEST(test_pm25_grade_boundaries);
  RUN_TEST(test_pm10_grade_boundaries);
  RUN_TEST(test_co2_grade_boundaries);
  RUN_TEST(test_grade_labels_and_colors_distinct);
  RUN_TEST(test_brightness_to_duty);
  RUN_TEST(test_screen_starts_off_and_touch_turns_on_for_timeout);
  RUN_TEST(test_touch_extends_timer);
  RUN_TEST(test_first_user_input_only_wakes);
  RUN_TEST(test_always_on);
  RUN_TEST(test_always_on_ignored_while_sleeping);
  RUN_TEST(test_screen_timer_survives_millis_wrap);
  RUN_TEST(test_local_minute_of_day_and_tz);
  RUN_TEST(test_sleep_window_overnight_and_same_day);
  RUN_TEST(test_sleep_window_off_unknown_time_or_empty);
  RUN_TEST(test_format_fixed);
  RUN_TEST(test_format_fixed_truncates_small_buffer);
  RUN_TEST(test_format_uptime);
  RUN_TEST(test_format_warm_left);
  RUN_TEST(test_ota_decile);
  RUN_TEST(test_link_icon_states);
  RUN_TEST(test_link_status);
  RUN_TEST(test_link_wait);
  RUN_TEST(test_index_level_word);
  RUN_TEST(test_format_clock);
  RUN_TEST(test_format_date_clock);
  RUN_TEST(test_wifi_bars);
  RUN_TEST(test_hub_online);
  RUN_TEST(test_hub_link_adaptive_window);
  RUN_TEST(test_hub_link_millis_wrap);
  RUN_TEST(test_alert_over_levels_and_hysteresis);
  RUN_TEST(test_alert_danger_drops_straight_to_normal);
  RUN_TEST(test_alert_range_out_both_sides);
  RUN_TEST(test_alert_under_and_in_conditions);
  RUN_TEST(test_alert_nan_resets_and_defaults_sane);
  RUN_TEST(test_graph_scale_co2_with_warning_line);
  RUN_TEST(test_graph_scale_temperature_range_marks_and_2_5_step);
  RUN_TEST(test_graph_scale_min_span_centers_flat_data);
  RUN_TEST(test_graph_scale_clamps_at_zero_except_temperature);
  RUN_TEST(test_graph_scale_invariants_over_many_ranges);
  RUN_TEST(test_graph_time_axis_labels);
  RUN_TEST(test_volt_scale);
  RUN_TEST(test_threshold_text_and_same_values);
  RUN_TEST(test_format_hhmm);
  RUN_TEST(test_format_local_clock_with_tz);
  RUN_TEST(test_format_fan_clean);
  RUN_TEST(test_sleep_schedule_from_settings);
  RUN_TEST(test_threshold_source_fits_14px);
  RUN_TEST(test_clock_epoch_and_timezone);
  RUN_TEST(test_clock_month_end_and_leap_year);
  RUN_TEST(test_clock_range_ends);
  RUN_TEST(test_log_used_pct);
  RUN_TEST(test_log_time_text);
  RUN_TEST(test_log_row_text);
  RUN_TEST(test_i2c_status_text);
  return UNITY_END();
}
