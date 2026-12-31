// Wi-Fi 설정 모드·재연결, 이벤트 푸시, 토큰, 리셋 이유, 포털 페이지 (native): pio test -e native -f test_net
#include <unity.h>

#include <cstdio>
#include <cstring>

#include "net_logic.h"

using namespace net;

void setUp() {}
void tearDown() {}

void test_no_credentials_opens_ap_and_keeps_it() {
  WifiLogic w;
  TEST_ASSERT_EQUAL(kCmdStartAp, w.begin(false, 0));
  TEST_ASSERT_TRUE(w.setupActive());
  TEST_ASSERT_EQUAL(-1, w.apSecondsLeft(false, 0));
  // 설정이 없으면 10분이 지나도 닫지 않음, 연결 시도도 없음
  TEST_ASSERT_EQUAL(kCmdNone, w.poll(false, false, 30UL * 60 * 1000));
  TEST_ASSERT_TRUE(w.setupActive());
}

void test_setup_mode_closes_after_10_idle_minutes_with_credentials() {
  WifiLogic w;
  TEST_ASSERT_EQUAL(kCmdConnect, w.begin(true, 0));
  TEST_ASSERT_FALSE(w.setupActive());
  TEST_ASSERT_EQUAL(kCmdStartAp, w.requestSetup(1000));
  TEST_ASSERT_EQUAL(kCmdNone, w.requestSetup(1000));  // 이미 열림
  TEST_ASSERT_EQUAL(600, w.apSecondsLeft(true, 1000));
  w.onPortalActivity(300000);  // 폰이 접속 → 다시 10분
  TEST_ASSERT_EQUAL(0, w.poll(true, true, 600000) & kCmdStopAp);
  TEST_ASSERT_EQUAL(kCmdStopAp, w.poll(true, true, 900000) & kCmdStopAp);
  TEST_ASSERT_FALSE(w.setupActive());
}

void test_stop_setup_by_button() {
  WifiLogic w;
  w.begin(true, 0);
  TEST_ASSERT_EQUAL(kCmdNone, w.requestStopSetup());
  w.requestSetup(0);
  TEST_ASSERT_EQUAL(kCmdStopAp, w.requestStopSetup());
  TEST_ASSERT_FALSE(w.setupActive());
}

void test_reconnect_backoff_doubles_to_two_minutes() {
  WifiLogic w;
  w.begin(true, 0);  // 다음 시도 10초 뒤
  TEST_ASSERT_EQUAL(kCmdNone, w.poll(true, false, 9999));
  TEST_ASSERT_EQUAL(kCmdConnect, w.poll(true, false, 10000));
  TEST_ASSERT_EQUAL(kCmdNone, w.poll(true, false, 19999));
  TEST_ASSERT_EQUAL(kCmdConnect, w.poll(true, false, 20000));  // 10초 뒤
  TEST_ASSERT_EQUAL(kCmdConnect, w.poll(true, false, 40000));  // 20초 뒤
  TEST_ASSERT_EQUAL(kCmdNone, w.poll(true, false, 79999));
  TEST_ASSERT_EQUAL(kCmdConnect, w.poll(true, false, 80000));  // 40초 뒤
  uint32_t t = 80000;
  for (int i = 0; i < 6; ++i) {
    t += w.retryDelayMs();
    w.poll(true, false, t);
  }
  TEST_ASSERT_EQUAL(WifiLogic::kRetryMaxMs, w.retryDelayMs());
  // 연결되면 간격 초기화, 끊기면 10초는 자동 재연결에 맡김
  w.poll(true, true, t + 1);
  TEST_ASSERT_EQUAL(WifiLogic::kRetryMinMs, w.retryDelayMs());
  TEST_ASSERT_EQUAL(kCmdNone, w.poll(true, false, t + 2));
  TEST_ASSERT_EQUAL(kCmdNone, w.poll(true, false, t + 9000));
  TEST_ASSERT_EQUAL(kCmdConnect, w.poll(true, false, t + 10002));
  // [다시 연결]
  TEST_ASSERT_EQUAL(kCmdConnect, w.requestReconnect(t + 10500));
}

void test_credentials_erased_reopens_setup() {
  WifiLogic w;
  w.begin(true, 0);
  TEST_ASSERT_EQUAL(kCmdStartAp, w.poll(false, false, 5000) & kCmdStartAp);
}

void test_push_retries_once_then_drops() {
  PushQueue q;
  TEST_ASSERT_NULL(q.due(0));
  q.push("sensor_error", "scd41", 123, 1000);
  const PushEvent* e = q.due(1000);
  TEST_ASSERT_NOT_NULL(e);
  TEST_ASSERT_EQUAL_STRING("scd41", e->value);
  q.result(false, 1000);
  TEST_ASSERT_NULL(q.due(5999));
  TEST_ASSERT_NOT_NULL(q.due(6000));
  q.result(false, 6000);
  TEST_ASSERT_EQUAL(0, q.size());  // 두 번 실패 → 버림
  q.push("sensor_error", "sen68", 1, 0);
  q.result(true, 0);
  TEST_ASSERT_EQUAL(0, q.size());
}

void test_push_queue_drops_oldest_when_full() {
  PushQueue q;
  char v[8];
  for (int i = 0; i < PushQueue::kCap + 2; ++i) {
    snprintf(v, sizeof v, "s%d", i);
    q.push("sensor_error", v, i, 0);
  }
  TEST_ASSERT_EQUAL(PushQueue::kCap, q.size());
  TEST_ASSERT_EQUAL_STRING("s2", q.due(0)->value);
}

void test_sensor_error_watcher_reports_transitions_only() {
  SensorErrorWatcher w;
  ui::SensorState st[ui::kSensorCount] = {ui::SensorState::Error, ui::SensorState::Ok, ui::SensorState::Ok,
                                          ui::SensorState::Warmup};
  TEST_ASSERT_EQUAL(0, w.update(st));  // 처음은 기준만
  st[ui::kScd41] = ui::SensorState::Error;
  TEST_ASSERT_EQUAL(1u << ui::kScd41, w.update(st));
  TEST_ASSERT_EQUAL(0, w.update(st));  // 계속 오류면 다시 안 보냄
  st[ui::kScd41] = ui::SensorState::Ok;
  w.update(st);
  st[ui::kScd41] = ui::SensorState::Error;
  st[ui::kZe07] = ui::SensorState::Error;
  TEST_ASSERT_EQUAL((1u << ui::kScd41) | (1u << ui::kZe07), w.update(st));
  TEST_ASSERT_EQUAL_STRING("ze07", sensorKey(ui::kZe07));
  TEST_ASSERT_EQUAL_STRING("warmup", sensorStateKey(ui::SensorState::Warmup));
}

void test_token_reset_reason_ap_name() {
  const uint8_t rnd[16] = {0x00, 0x01, 0xab, 0xff, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xa0, 0xb0, 0xc0};
  char tok[33];
  makeToken(rnd, tok);
  TEST_ASSERT_EQUAL_STRING("0001abff102030405060708090a0b0c0", tok);
  TEST_ASSERT_EQUAL_STRING("brownout", resetReasonKey(9));
  TEST_ASSERT_EQUAL_STRING("poweron", resetReasonKey(1));
  TEST_ASSERT_EQUAL_STRING("unknown", resetReasonKey(99));
  TEST_ASSERT_TRUE(isBrownout(9));
  TEST_ASSERT_TRUE(isWatchdog(6));
  TEST_ASSERT_FALSE(isWatchdog(1));
  const uint8_t mac[6] = {1, 2, 3, 4, 0x1a, 0x2b};
  char ap[12];
  apName(mac, ap);
  TEST_ASSERT_EQUAL_STRING("AQMON-1A2B", ap);
  char id[5], host[11];
  deviceId(mac, id);
  deviceHostname(mac, host);
  TEST_ASSERT_EQUAL_STRING("1a2b", id);
  TEST_ASSERT_EQUAL_STRING("aqmon-1a2b", host);
}

void test_html_escape_and_portal_page() {
  char out[64];
  htmlEscape("<a href=\"x\">&'", out, sizeof out);
  TEST_ASSERT_EQUAL_STRING("&lt;a href=&quot;x&quot;&gt;&amp;&#39;", out);
  htmlEscape("abcdef", out, 4);
  TEST_ASSERT_EQUAL_STRING("abc", out);

  static char page[4096];
  const ScanEntry nets[] = {{"home-2.4G", -58, false}, {"<evil>", -80, true}};
  const size_t n = buildPortalPage(nets, 2, "AQMON-1A2B", "old-ssid", "비밀번호가 짧음", page, sizeof page);
  TEST_ASSERT_TRUE(n > 0 && n < sizeof page);
  TEST_ASSERT_NOT_NULL(strstr(page, "home-2.4G (-58 dBm)"));
  TEST_ASSERT_NOT_NULL(strstr(page, "&lt;evil&gt;"));
  TEST_ASSERT_NULL(strstr(page, "<evil>"));
  TEST_ASSERT_NOT_NULL(strstr(page, "old-ssid"));
  TEST_ASSERT_NOT_NULL(strstr(page, "action=/save"));
  TEST_ASSERT_NOT_NULL(strstr(page, "<a href=/view>측정값 보기</a>"));
  TEST_ASSERT_NOT_NULL(strstr(page, "비밀번호가 짧음"));
  // 버퍼가 작아도 넘치지 않음
  char tiny[100];
  TEST_ASSERT_TRUE(buildPortalPage(nets, 2, "AQMON-1A2B", "", nullptr, tiny, sizeof tiny) < sizeof tiny);
  TEST_ASSERT_EQUAL(0, strlen(tiny));  // 머리·꼬리도 안 들어가면 빈 페이지 (잘린 HTML을 보내지 않음)
  // 목록 없이 머리·꼬리만 들어가는 크기면 목록만 빠짐
  char mid[1024];
  const size_t nm = buildPortalPage(nets, 2, "AQMON-1A2B", "", nullptr, mid, sizeof mid);
  TEST_ASSERT_TRUE(nm > 0);
  TEST_ASSERT_NOT_NULL(strstr(mid, "</form></body></html>"));
}

// 긴 SSID 30개 (32자, 이스케이프로 늘어나는 글자 포함): 기기 버퍼 6KB를 넘으면 목록만 줄고 꼬리는 남음 (D5)
void test_drop_idle_conn_only_when_silent_and_others_wait() {
  TEST_ASSERT_FALSE(dropIdleConn(0, false, true));
  TEST_ASSERT_FALSE(dropIdleConn(999, false, true));      // 모뎀 절전으로 늦은 요청 (0.3초쯤)
  TEST_ASSERT_TRUE(dropIdleConn(1000, false, true));      // 브라우저가 미리 연 빈 연결
  TEST_ASSERT_FALSE(dropIdleConn(4000, false, false));    // 기다리는 연결이 없으면 원래대로 5초
  TEST_ASSERT_FALSE(dropIdleConn(4000, true, true));      // 허브 폴링·구독: 요청이 조금이라도 왔으면 안 놓음
}

void test_portal_page_many_long_ssids_keeps_tail() {
  static char names[30][33];
  ScanEntry nets[30];
  for (int i = 0; i < 30; ++i) {
    snprintf(names[i], sizeof names[i], "%02d\"<&>'abcdefghijklmnopqrstuvwxy", i);  // 32자
    TEST_ASSERT_EQUAL(32, strlen(names[i]));
    nets[i] = {names[i], -40 - i, i % 2 == 0};
  }
  static char page[6144];  // net.cpp kPortalPageSize와 같은 크기
  memset(page, 'x', sizeof page);
  const size_t n = buildPortalPage(nets, 30, "AQMON-1A2B", names[0], "안내", page, sizeof page);
  TEST_ASSERT_TRUE(n > 0 && n < sizeof page);
  TEST_ASSERT_EQUAL(n, strlen(page));
  const char* tail = "</form></body></html>";
  TEST_ASSERT_EQUAL_STRING(tail, page + n - strlen(tail));
  TEST_ASSERT_NOT_NULL(strstr(page, "name=ssid"));  // 직접 입력 칸
  TEST_ASSERT_NOT_NULL(strstr(page, "저장 후 재시작"));
  // 들어간 줄은 온전함: 라디오 줄 시작 수 = 끝 수, 30개보다 적고 첫 줄은 들어감
  int open_tags = 0, close_tags = 0;
  for (const char* p = page; (p = strstr(p, "<label><input type=radio")) != nullptr; ++p) ++open_tags;
  for (const char* p = page; (p = strstr(p, " dBm")) != nullptr; ++p) ++close_tags;
  TEST_ASSERT_TRUE(open_tags > 0 && open_tags < 30);
  TEST_ASSERT_EQUAL(open_tags, close_tags);
  TEST_ASSERT_NOT_NULL(strstr(page, "00&quot;&lt;&amp;&gt;&#39;abc"));
  TEST_ASSERT_NULL(strstr(page, "<&>"));  // 이스케이프 안 된 글자 없음
  // 30개가 다 들어가는 큰 버퍼면 모두
  static char big[32768];
  const size_t nb = buildPortalPage(nets, 30, "AQMON-1A2B", names[0], "안내", big, sizeof big);
  TEST_ASSERT_TRUE(nb > sizeof page);
  int all = 0;
  for (const char* p = big; (p = strstr(p, "<label><input type=radio")) != nullptr; ++p) ++all;
  TEST_ASSERT_EQUAL(30, all);
  // 줄인 페이지는 큰 페이지의 앞부분 줄 + 같은 꼬리
  TEST_ASSERT_EQUAL_STRING(tail, big + nb - strlen(tail));
}

// --- 설정 모드 AP 비밀번호·QR·표시 타이머 (DEC-SEC-01) ---
static const uint32_t* g_seq = nullptr;
static int g_seq_i = 0;
static uint32_t seqRand() { return g_seq[g_seq_i++]; }

void test_ap_password_digits_and_rejects_biased_tail() {
  // 4294967290 이상은 버림 → 다음 값 사용
  static const uint32_t seq[] = {4294967295UL, 4294967290UL, 0, 11, 22, 33, 44, 55, 66, 77, 1234567899UL};
  g_seq = seq;
  g_seq_i = 0;
  char pw[kApPassLen + 1];
  makeApPassword(seqRand, pw);
  TEST_ASSERT_EQUAL_STRING("01234567", pw);
  TEST_ASSERT_EQUAL(10, g_seq_i);  // 버린 2개 + 8자리
  TEST_ASSERT_EQUAL(8, static_cast<int>(strlen(pw)));
}

void test_ap_password_each_digit_reachable() {
  static uint32_t seq[8];
  bool seen[10] = {};
  for (uint32_t base = 0; base < 10; ++base) {
    for (int i = 0; i < 8; ++i) seq[i] = base * 7919u + static_cast<uint32_t>(i) * 3u;
    g_seq = seq;
    g_seq_i = 0;
    char pw[kApPassLen + 1];
    makeApPassword(seqRand, pw);
    for (int i = 0; i < 8; ++i) {
      TEST_ASSERT_TRUE(pw[i] >= '0' && pw[i] <= '9');
      seen[pw[i] - '0'] = true;
    }
  }
  for (int d = 0; d < 10; ++d) TEST_ASSERT_TRUE(seen[d]);
}

void test_wifi_qr_string_escapes() {
  char out[96];
  TEST_ASSERT_EQUAL(36, static_cast<int>(wifiQrString("AQMON-1A2B", "12345678", out, sizeof out)));
  TEST_ASSERT_EQUAL_STRING("WIFI:T:WPA;S:AQMON-1A2B;P:12345678;;", out);
  wifiQrString("a;b,c:d\\e\"f", "p;w", out, sizeof out);
  TEST_ASSERT_EQUAL_STRING("WIFI:T:WPA;S:a\\;b\\,c\\:d\\\\e\\\"f;P:p\\;w;;", out);
  wifiQrString("open", "", out, sizeof out);
  TEST_ASSERT_EQUAL_STRING("WIFI:T:nopass;S:open;;", out);
  char small[10];
  TEST_ASSERT_EQUAL(0, static_cast<int>(wifiQrString("AQMON-1A2B", "12345678", small, sizeof small)));
  TEST_ASSERT_EQUAL_STRING("", small);
}

void test_secret_reveal_one_minute_and_tap_again() {
  SecretReveal r;
  TEST_ASSERT_FALSE(r.visible(0));
  r.show(1000);
  TEST_ASSERT_TRUE(r.visible(1000));
  TEST_ASSERT_EQUAL(60, r.secondsLeft(1000));
  TEST_ASSERT_EQUAL(1, r.secondsLeft(60999));
  TEST_ASSERT_FALSE(r.visible(61000));
  TEST_ASSERT_EQUAL(0, r.secondsLeft(61000));
  r.show(90000);  // 화면을 탭하면 다시 1분
  TEST_ASSERT_TRUE(r.visible(149999));
  r.hide();
  TEST_ASSERT_FALSE(r.visible(100000));
}

// 허브 연결 창 (REQ-SEC-12, DES-SEC-05): 2분, 한 번만, 닫기·다시 열기
void test_pair_window_two_minutes_single_use() {
  PairWindow w;
  TEST_ASSERT_FALSE(w.isOpen(0));
  TEST_ASSERT_FALSE(w.take(0));
  TEST_ASSERT_EQUAL(0, w.secondsLeft(0));
  w.open(1000);
  TEST_ASSERT_EQUAL(120, w.secondsLeft(1000));
  TEST_ASSERT_EQUAL(118, w.secondsLeft(3000));
  TEST_ASSERT_EQUAL(1, w.secondsLeft(120999));
  TEST_ASSERT_FALSE(w.isOpen(121000));           // 2분 지나면 닫힘
  TEST_ASSERT_FALSE(w.take(121000));
  TEST_ASSERT_FALSE(w.recentlyPaired(121000));

  w.open(200000);
  TEST_ASSERT_TRUE(w.take(201000));              // 한 번만
  TEST_ASSERT_FALSE(w.isOpen(201000));
  TEST_ASSERT_FALSE(w.take(201001));
  TEST_ASSERT_TRUE(w.recentlyPaired(230999));    // "허브에 연결됨" 30초
  TEST_ASSERT_FALSE(w.recentlyPaired(231000));

  w.open(300000);
  w.close();                                     // 화면을 떠나면 닫음
  TEST_ASSERT_FALSE(w.isOpen(300001));
  TEST_ASSERT_FALSE(w.take(300001));
  w.open(400000);
  TEST_ASSERT_TRUE(w.take(400000));
  w.open(401000);                                // 다시 열면 "연결됨" 지움
  TEST_ASSERT_FALSE(w.recentlyPaired(401000));
  w.close();
  TEST_ASSERT_TRUE(w.take(401000) == false);
  // millis() 넘김 (49.7일)
  w.open(0xFFFFFF00u);
  TEST_ASSERT_TRUE(w.isOpen(0x00000100u));

  char buf[8];
  formatMinSec(buf, sizeof buf, 118);
  TEST_ASSERT_EQUAL_STRING("1:58", buf);
  formatMinSec(buf, sizeof buf, 120);
  TEST_ASSERT_EQUAL_STRING("2:00", buf);
  formatMinSec(buf, sizeof buf, 5);
  TEST_ASSERT_EQUAL_STRING("0:05", buf);
  formatMinSec(buf, sizeof buf, -3);
  TEST_ASSERT_EQUAL_STRING("0:00", buf);
}

// 허브 시각 맞춤 (DEC-NET-02): 장치 시각이 없거나 5초 넘게 어긋날 때만
void test_should_set_clock_from_hub() {
  TEST_ASSERT_TRUE(shouldSetClock(0, 1796256000u));
  TEST_ASSERT_FALSE(shouldSetClock(1796256000u, 0));
  TEST_ASSERT_FALSE(shouldSetClock(1796256005u, 1796256000u));
  TEST_ASSERT_FALSE(shouldSetClock(1796255995u, 1796256000u));
  TEST_ASSERT_TRUE(shouldSetClock(1796256006u, 1796256000u));
  TEST_ASSERT_TRUE(shouldSetClock(1796255994u, 1796256000u));
}

// 시각 맞춤 출처: 허브 우선, 화면 [시각 설정]은 저장할 때마다 (점검 기록 약속)
void test_clock_keeper_manual_then_hub() {
  ClockKeeper k;
  uint32_t b = 1, a = 1;
  TEST_ASSERT_EQUAL(ClockSource::None, k.source());
  TEST_ASSERT_FALSE(k.fromManual(0, 100u, &b, &a));  // 쓸 수 없는 시각
  TEST_ASSERT_EQUAL(ClockSource::None, k.source());
  TEST_ASSERT_TRUE(k.fromManual(0, 1796256000u, &b, &a));
  TEST_ASSERT_EQUAL_UINT32(0, b);
  TEST_ASSERT_EQUAL_UINT32(1796256000u, a);
  TEST_ASSERT_EQUAL(ClockSource::Manual, k.source());
  TEST_ASSERT_EQUAL_STRING("manual", clockSourceKey(k.source()));
  // 허브 시각이 3초 차이: 맞추지 않지만 출처는 허브
  TEST_ASSERT_FALSE(k.fromHub(1796256003u, 1796256000u, &b, &a));
  TEST_ASSERT_EQUAL(ClockSource::Hub, k.source());
  // 화면에서 다시 맞추면 화면, 다음 허브 시각이 크게 다르면 허브로 덮음
  TEST_ASSERT_TRUE(k.fromManual(1796256100u, 1796300000u, &b, &a));
  TEST_ASSERT_EQUAL(ClockSource::Manual, k.source());
  TEST_ASSERT_TRUE(k.fromHub(1796300010u, 1796256200u, &b, &a));
  TEST_ASSERT_EQUAL_UINT32(1796300010u, b);
  TEST_ASSERT_EQUAL_UINT32(1796256200u, a);
  TEST_ASSERT_EQUAL_STRING("hub", clockSourceKey(k.source()));
  // 허브가 0·쓸 수 없는 값을 주면 출처 그대로
  TEST_ASSERT_FALSE(k.fromHub(1796256200u, 0, &b, &a));
  TEST_ASSERT_EQUAL(ClockSource::Hub, k.source());
  TEST_ASSERT_EQUAL_STRING("none", clockSourceKey(ClockSource::None));
}

// SmartThings 서버 시각 (exp/st-server-time, 사용자 2026-12-28): 모름·추정이면 바로 확정(Cloud), 확정 중이면 5초 넘게 다를 때만.
// 다음 허브 시각은 허브 우선 (출처 Hub). 값 검사·한 번 규칙은 lib/st_port
void test_clock_keeper_cloud() {
  ClockKeeper k;
  uint32_t b = 1, a = 1;
  TEST_ASSERT_FALSE(k.fromCloud(0, 100u, &b, &a));  // 쓸 수 없는 값
  TEST_ASSERT_EQUAL(ClockSource::None, k.source());
  TEST_ASSERT_TRUE(k.fromCloud(0, 1796256000u, &b, &a));
  TEST_ASSERT_EQUAL(ClockSource::Cloud, k.source());
  TEST_ASSERT_FALSE(k.estimated());
  TEST_ASSERT_EQUAL_STRING("cloud", clockSourceKey(k.source()));
  // 추정 중이면 차이가 작아도 바로
  ClockKeeper e;
  TEST_ASSERT_TRUE(e.fromSaved(0, 1796256000u, 1796000000u, &a));
  TEST_ASSERT_TRUE(e.fromCloud(1796256001u, 1796256003u, &b, &a));
  TEST_ASSERT_EQUAL(ClockSource::Cloud, e.source());
  // 허브가 오면 허브 우선
  TEST_ASSERT_TRUE(k.fromHub(1796256000u, 1796256100u, &b, &a));
  TEST_ASSERT_EQUAL(ClockSource::Hub, k.source());
  // 허브 확정 중 서버가 거절하며 시각을 주면 받음 (5초 넘게 다를 때만 맞춤), 다음 허브가 다시 덮음
  TEST_ASSERT_FALSE(k.fromCloud(1796256100u, 1796256103u, &b, &a));
  TEST_ASSERT_TRUE(k.fromCloud(1796256100u, 1796256200u, &b, &a));
  TEST_ASSERT_EQUAL(ClockSource::Cloud, k.source());
  TEST_ASSERT_TRUE(k.fromHub(1796256200u, 1796256300u, &b, &a));
  TEST_ASSERT_EQUAL(ClockSource::Hub, k.source());
}

// NTP 시각 (exp/st-ntp): 허브 > NTP·서버 > 추정. 24시간 안에 허브 시각을 받았으면 NTP로 안 바꿈
void test_clock_keeper_ntp() {
  const uint32_t t = 1796256000u;
  uint32_t b = 1, a = 1;
  ClockKeeper k;
  TEST_ASSERT_FALSE(k.fromNtp(0, 100u, &b, &a));
  TEST_ASSERT_TRUE(k.fromSaved(0, t, 1796000000u, &a));  // 추정
  TEST_ASSERT_TRUE(k.fromNtp(t + 1, t + 3, &b, &a));      // 추정이면 바로
  TEST_ASSERT_EQUAL(ClockSource::Ntp, k.source());
  TEST_ASSERT_FALSE(k.estimated());
  TEST_ASSERT_EQUAL_STRING("ntp", clockSourceKey(k.source()));
  TEST_ASSERT_FALSE(k.fromNtp(t + 100, t + 103, &b, &a));  // 확정 중엔 5초 넘을 때만
  // 허브 시각 → 24시간 동안 NTP가 못 바꿈
  TEST_ASSERT_TRUE(k.fromHub(t + 200, t + 300, &b, &a));
  TEST_ASSERT_FALSE(k.fromNtp(t + 300, t + 400, &b, &a));
  TEST_ASSERT_EQUAL(ClockSource::Hub, k.source());
  TEST_ASSERT_FALSE(k.fromNtp(t + 300 + kNtpHubFreshS - 100, t + 300 + kNtpHubFreshS - 1, &b, &a));
  // 허브가 24시간 넘게 없으면 NTP가 고침
  TEST_ASSERT_TRUE(k.fromNtp(t + 300 + kNtpHubFreshS, t + 300 + kNtpHubFreshS + 60, &b, &a));
  TEST_ASSERT_EQUAL(ClockSource::Ntp, k.source());
  // 재시작 뒤 이어 간 허브 출처: 이번 부팅에 받은 허브 시각이 없으니 NTP가 고침
  ClockKeeper r;
  r.resume(ClockSource::Hub);
  TEST_ASSERT_TRUE(r.fromNtp(t, t + 60, &b, &a));
  // 서버 시각 다음 NTP: 둘 다 확정, 5초 규칙
  ClockKeeper c;
  TEST_ASSERT_TRUE(c.fromCloud(0, t, &b, &a));
  TEST_ASSERT_TRUE(c.fromNtp(t, t + 30, &b, &a));
  TEST_ASSERT_EQUAL(ClockSource::Ntp, c.source());
}

// 마지막 시각 저장 → 전원 켤 때 추정 시각 (사용자 2026-12-26)
void test_clock_estimated_restore_and_override() {
  const uint32_t build = buildDateEpoch("Dec 26 2026");
  TEST_ASSERT_EQUAL_UINT32(1798243200u, build);  // 2026-12-26 00:00 UTC
  TEST_ASSERT_EQUAL_UINT32(0u, buildDateEpoch("Xyz 26 2026"));
  TEST_ASSERT_EQUAL_UINT32(951782400u, buildDateEpoch("Feb 29 2000"));
  TEST_ASSERT_EQUAL_UINT32(1704067200u, buildDateEpoch("Jan  1 2024"));  // __DATE__ 한 자리 날은 빈칸
  ClockKeeper k;
  uint32_t b = 1, a = 1;
  // 빌드 날짜 앞·쓸 수 없는 저장값은 안 씀
  TEST_ASSERT_FALSE(k.fromSaved(0, build - 1, build, &a));
  TEST_ASSERT_FALSE(k.fromSaved(0, 0, build, &a));
  TEST_ASSERT_EQUAL(ClockSource::None, k.source());
  // 시계가 살아 있으면 (소프트 재시작) 복원 안 함
  TEST_ASSERT_FALSE(k.fromSaved(build + 500, build + 100, build, &a));
  TEST_ASSERT_TRUE(k.fromSaved(0, build + 100, build, &a));
  TEST_ASSERT_EQUAL_UINT32(build + 100, a);
  TEST_ASSERT_TRUE(k.estimated());
  TEST_ASSERT_EQUAL_STRING("estimated", clockSourceKey(k.source()));
  // 추정 중 허브 시각: 차이가 5초 안이어도 맞춤 → 확정
  TEST_ASSERT_TRUE(k.fromHub(build + 200, build + 202, &b, &a));
  TEST_ASSERT_EQUAL_UINT32(build + 200, b);
  TEST_ASSERT_EQUAL_UINT32(build + 202, a);
  TEST_ASSERT_EQUAL(ClockSource::Hub, k.source());
  // 확정 뒤에는 5초 규칙 그대로
  TEST_ASSERT_FALSE(k.fromHub(build + 300, build + 302, &b, &a));
  // 화면 시각도 추정을 덮음 (과거로 맞춤 포함)
  ClockKeeper m;
  TEST_ASSERT_TRUE(m.fromSaved(0, build + 9000, build, &a));
  TEST_ASSERT_TRUE(m.fromManual(build + 9000, build + 10, &b, &a));
  TEST_ASSERT_EQUAL(ClockSource::Manual, m.source());
  TEST_ASSERT_FALSE(m.estimated());
}

// 소프트 재시작 뒤 RTC에 남긴 출처를 이어 감: 추정이 확정으로 바뀌지 않음
void test_clock_resume_keeps_estimated() {
  ClockKeeper k;
  k.resume(ClockSource::Estimated);
  uint32_t a = 0, b = 0;
  TEST_ASSERT_FALSE(k.fromSaved(1798243300u, 1798243200u, 1798243200u, &a));  // 시계 살아 있음
  TEST_ASSERT_TRUE(k.estimated());
  TEST_ASSERT_TRUE(k.fromHub(1798243300u, 1798243301u, &b, &a));  // 다음 허브 시각은 바로
  TEST_ASSERT_EQUAL(ClockSource::Hub, k.source());
}

void test_clock_saver() {
  ClockSaver s;
  TEST_ASSERT_FALSE(s.due(0, 0));  // 시각 모름
  TEST_ASSERT_TRUE(s.due(1798243200u, 0));  // 처음
  s.wrote(1798243200u, 0);
  TEST_ASSERT_FALSE(s.due(1798243260u, 60000));    // 10분 안
  TEST_ASSERT_TRUE(s.due(1798243800u, kClockSaveMs));  // 10분
  s.force();
  TEST_ASSERT_TRUE(s.due(1798243201u, 1000));  // 맞춘 직후·재시작 전
  TEST_ASSERT_FALSE(s.due(1798243200u, 1000));  // 같은 값이면 안 씀
  s.wrote(1798243201u, 1000);
  TEST_ASSERT_FALSE(s.due(1798243202u, 2000));  // force는 한 번
  TEST_ASSERT_TRUE(s.due(1798240000u, 1000 + kClockSaveMs));  // 과거로 맞춘 값도 저장
  TEST_ASSERT_FALSE(savedEpochUsable(1798243199u, 1798243200u));
  TEST_ASSERT_TRUE(savedEpochUsable(1798243200u, 1798243200u));
}

void test_edge_watch_wifi_hub() {
  EdgeWatch w;
  TEST_ASSERT_EQUAL(Edge::None, w.update(false));
  TEST_ASSERT_EQUAL(Edge::Up, w.update(true));  // 첫 연결도 사건
  TEST_ASSERT_EQUAL(Edge::None, w.update(true));
  TEST_ASSERT_EQUAL(Edge::Down, w.update(false));
  TEST_ASSERT_FALSE(w.on());
}

// --- 제한 시간 송신 (0.3.2) ---
void test_bounded_send_done_in_pieces() {
  net::BoundedSend b;
  TEST_ASSERT_EQUAL(net::BoundedSend::Next::Write, b.begin(100, 0));
  TEST_ASSERT_EQUAL(net::BoundedSend::Next::Write, b.onResult(60, false, 10));
  TEST_ASSERT_EQUAL(60, b.sent());
  TEST_ASSERT_EQUAL(net::BoundedSend::Next::Done, b.onResult(40, false, 20));
  TEST_ASSERT_EQUAL(net::BoundedSend::Next::Done, b.begin(0, 0));  // 보낼 것 없음
}

void test_bounded_send_waits_then_gives_up_at_budget() {
  net::BoundedSend b;
  b.begin(100, 1000);
  TEST_ASSERT_EQUAL(net::BoundedSend::Next::Wait, b.onResult(-1, true, 1000));  // EAGAIN
  TEST_ASSERT_EQUAL_UINT32(net::BoundedSend::kWaitSliceMs, b.waitMs(1000));
  TEST_ASSERT_EQUAL(net::BoundedSend::Next::Wait, b.onResult(0, true, 1500));
  TEST_ASSERT_EQUAL_UINT32(50, b.waitMs(1500));
  TEST_ASSERT_EQUAL_UINT32(20, b.waitMs(1780));  // 남은 예산 20ms
  TEST_ASSERT_EQUAL(net::BoundedSend::Next::GiveUpTimeout, b.onResult(-1, true, 1800));
  TEST_ASSERT_EQUAL_UINT32(0, b.waitMs(1900));
  // 일부만 나가고 예산이 끝나도 포기
  b.begin(100, 0);
  TEST_ASSERT_EQUAL(net::BoundedSend::Next::GiveUpTimeout, b.onResult(10, false, 800));
}

void test_bounded_send_error_and_millis_wrap() {
  net::BoundedSend b;
  b.begin(10, 0);
  TEST_ASSERT_EQUAL(net::BoundedSend::Next::GiveUpError, b.onResult(-1, false, 5));  // ECONNRESET 등
  b.begin(10, 0xFFFFFF00u);  // millis 넘침 직전
  TEST_ASSERT_EQUAL(net::BoundedSend::Next::Wait, b.onResult(-1, true, 0x00000100u));  // 512ms 지남
  TEST_ASSERT_EQUAL(net::BoundedSend::Next::GiveUpTimeout, b.onResult(-1, true, 0x00000300u));  // 1024ms
}

void test_send_stats_and_log_throttle() {
  net::SendStats s;
  s.count(net::BoundedSend::Next::Done);
  s.count(net::BoundedSend::Next::GiveUpTimeout);
  s.count(net::BoundedSend::Next::GiveUpTimeout);
  s.count(net::BoundedSend::Next::GiveUpError);
  s.count(net::BoundedSend::Next::Wait);  // 끝난 결과가 아니면 안 셈
  TEST_ASSERT_EQUAL_UINT32(1, s.ok);
  TEST_ASSERT_EQUAL_UINT32(3, s.failures());
  net::LogThrottle lt(60000);
  uint32_t skipped = 99;
  TEST_ASSERT_TRUE(lt.allow(5, &skipped));
  TEST_ASSERT_EQUAL_UINT32(0, skipped);
  TEST_ASSERT_FALSE(lt.allow(10000, &skipped));
  TEST_ASSERT_FALSE(lt.allow(30000, &skipped));
  TEST_ASSERT_TRUE(lt.allow(60005, &skipped));
  TEST_ASSERT_EQUAL_UINT32(2, skipped);
}

void test_push_head_and_status_line() {
  char head[200];
  const size_t n = net::buildPushHead("192.168.0.10", 39500, 57, head, sizeof head);
  TEST_ASSERT_TRUE(n > 0);
  TEST_ASSERT_EQUAL(strlen(head), n);
  TEST_ASSERT_NOT_NULL(strstr(head, "POST /push HTTP/1.1\r\n"));
  TEST_ASSERT_NOT_NULL(strstr(head, "Host: 192.168.0.10:39500\r\n"));
  TEST_ASSERT_NOT_NULL(strstr(head, "Content-Length: 57\r\n"));
  TEST_ASSERT_NOT_NULL(strstr(head, "Connection: close\r\n\r\n"));
  char tiny[20];
  TEST_ASSERT_EQUAL(0, net::buildPushHead("192.168.0.10", 39500, 57, tiny, sizeof tiny));
  TEST_ASSERT_EQUAL(204, net::parseHttpStatus("HTTP/1.1 204 No Content"));
  TEST_ASSERT_EQUAL(200, net::parseHttpStatus("HTTP/1.0 200 OK\r"));
  TEST_ASSERT_EQUAL(500, net::parseHttpStatus("HTTP/1.1 500"));
  TEST_ASSERT_EQUAL(-1, net::parseHttpStatus("HTTP/2 200"));
  TEST_ASSERT_EQUAL(-1, net::parseHttpStatus("garbage"));
  TEST_ASSERT_EQUAL(-1, net::parseHttpStatus(""));
  TEST_ASSERT_EQUAL(-1, net::parseHttpStatus(nullptr));
}

// B11: Wi-Fi 끔 → 무선 끔, 재연결 없음. 다시 켜면 바로 연결
void test_wifi_disable_enable() {
  WifiLogic w;
  TEST_ASSERT_EQUAL(kCmdConnect, w.begin(true, 0));
  TEST_ASSERT_EQUAL(kCmdNone, w.setEnabled(true, 100));  // 같은 값
  TEST_ASSERT_EQUAL(kCmdRadioOff, w.setEnabled(false, 1000));
  TEST_ASSERT_FALSE(w.enabled());
  for (uint32_t t = 2000; t < 600000; t += 5000) TEST_ASSERT_EQUAL(kCmdNone, w.poll(true, false, t));
  TEST_ASSERT_EQUAL(kCmdNone, w.requestReconnect(600000));
  TEST_ASSERT_EQUAL(kCmdConnect, w.setEnabled(true, 700000));
  TEST_ASSERT_EQUAL(kCmdNone, w.poll(true, false, 709999));
  TEST_ASSERT_EQUAL(kCmdConnect, w.poll(true, false, 710000));  // 재시도 간격은 처음부터 (10초)
}

// B11: 부팅 때 Wi-Fi 끔이면 설정이 없어도 설정 모드를 열지 않고 무선 끔
void test_wifi_disabled_at_boot() {
  WifiLogic w;
  TEST_ASSERT_EQUAL(kCmdRadioOff, w.begin(false, 0, false));
  TEST_ASSERT_FALSE(w.setupActive());
  TEST_ASSERT_EQUAL(kCmdNone, w.poll(false, false, 60000));
  TEST_ASSERT_EQUAL(kCmdRadioOff, w.begin(true, 0, false));
}

// B11: Wi-Fi 끔이어도 메뉴로 설정 모드는 열림. 닫힐 때(직접·10분) 무선도 끔
void test_wifi_disabled_setup_mode() {
  WifiLogic w;
  w.begin(true, 0, false);
  TEST_ASSERT_EQUAL(kCmdStartAp, w.requestSetup(1000));
  TEST_ASSERT_EQUAL(kCmdStopAp | kCmdRadioOff, w.requestStopSetup());
  // 설정이 없어도 Wi-Fi 끔이면 10분 뒤 닫힘
  WifiLogic v;
  v.begin(false, 0, false);
  TEST_ASSERT_EQUAL(kCmdStartAp, v.requestSetup(1000));
  TEST_ASSERT_EQUAL(600, v.apSecondsLeft(false, 1000));
  TEST_ASSERT_EQUAL(kCmdNone, v.poll(false, false, 600999));
  TEST_ASSERT_EQUAL(kCmdStopAp | kCmdRadioOff, v.poll(false, false, 601000));
  TEST_ASSERT_FALSE(v.setupActive());
}

// B11: 설정 모드 중 Wi-Fi 끔 → STA만 끊고 AP 유지, 켜면 연결
void test_wifi_disable_during_setup_mode() {
  WifiLogic w;
  w.begin(true, 0);
  w.requestSetup(1000);
  TEST_ASSERT_EQUAL(kCmdStaOff, w.setEnabled(false, 2000));
  TEST_ASSERT_TRUE(w.setupActive());
  TEST_ASSERT_EQUAL(kCmdConnect, w.setEnabled(true, 3000));
  TEST_ASSERT_EQUAL(kCmdStopAp, w.requestStopSetup());  // 켬이면 무선은 그대로
}

// B11: 허브 연결 끔 → 구독·허브 연결은 누구든, 나머지는 구독 주소에서 온 것만 거부
void test_hub_request_blocked() {
  const char* hub = "192.168.0.10";
  TEST_ASSERT_FALSE(hubRequestBlocked(true, hub, hub, "/api/status"));
  TEST_ASSERT_FALSE(hubRequestBlocked(true, hub, "192.168.0.20", "/api/subscribe"));
  TEST_ASSERT_TRUE(hubRequestBlocked(false, hub, hub, "/api/status"));
  TEST_ASSERT_TRUE(hubRequestBlocked(false, hub, hub, "/api/settings"));
  TEST_ASSERT_FALSE(hubRequestBlocked(false, hub, "192.168.0.20", "/api/status"));  // 대시보드 등
  TEST_ASSERT_FALSE(hubRequestBlocked(false, hub, "192.168.0.100", "/api/status"));  // 앞부분만 같은 주소
  TEST_ASSERT_TRUE(hubRequestBlocked(false, hub, "192.168.0.20", "/api/subscribe"));
  TEST_ASSERT_TRUE(hubRequestBlocked(false, "", "192.168.0.20", "/api/subscribe"));
  TEST_ASSERT_TRUE(hubRequestBlocked(false, "", "192.168.0.20", "/api/pair"));
  TEST_ASSERT_FALSE(hubRequestBlocked(false, "", "192.168.0.20", "/api/status"));  // 구독 주소 없음
  TEST_ASSERT_FALSE(hubRequestBlocked(false, nullptr, nullptr, "/api/info"));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_wifi_disable_enable);
  RUN_TEST(test_wifi_disabled_at_boot);
  RUN_TEST(test_wifi_disabled_setup_mode);
  RUN_TEST(test_wifi_disable_during_setup_mode);
  RUN_TEST(test_hub_request_blocked);
  RUN_TEST(test_bounded_send_done_in_pieces);
  RUN_TEST(test_bounded_send_waits_then_gives_up_at_budget);
  RUN_TEST(test_bounded_send_error_and_millis_wrap);
  RUN_TEST(test_send_stats_and_log_throttle);
  RUN_TEST(test_push_head_and_status_line);
  RUN_TEST(test_no_credentials_opens_ap_and_keeps_it);
  RUN_TEST(test_setup_mode_closes_after_10_idle_minutes_with_credentials);
  RUN_TEST(test_stop_setup_by_button);
  RUN_TEST(test_reconnect_backoff_doubles_to_two_minutes);
  RUN_TEST(test_credentials_erased_reopens_setup);
  RUN_TEST(test_push_retries_once_then_drops);
  RUN_TEST(test_push_queue_drops_oldest_when_full);
  RUN_TEST(test_sensor_error_watcher_reports_transitions_only);
  RUN_TEST(test_token_reset_reason_ap_name);
  RUN_TEST(test_html_escape_and_portal_page);
  RUN_TEST(test_drop_idle_conn_only_when_silent_and_others_wait);
  RUN_TEST(test_portal_page_many_long_ssids_keeps_tail);
  RUN_TEST(test_ap_password_digits_and_rejects_biased_tail);
  RUN_TEST(test_ap_password_each_digit_reachable);
  RUN_TEST(test_wifi_qr_string_escapes);
  RUN_TEST(test_secret_reveal_one_minute_and_tap_again);
  RUN_TEST(test_should_set_clock_from_hub);
  RUN_TEST(test_clock_keeper_manual_then_hub);
  RUN_TEST(test_clock_keeper_cloud);
  RUN_TEST(test_clock_keeper_ntp);
  RUN_TEST(test_clock_estimated_restore_and_override);
  RUN_TEST(test_clock_resume_keeps_estimated);
  RUN_TEST(test_clock_saver);
  RUN_TEST(test_edge_watch_wifi_hub);
  RUN_TEST(test_pair_window_two_minutes_single_use);
  return UNITY_END();
}
