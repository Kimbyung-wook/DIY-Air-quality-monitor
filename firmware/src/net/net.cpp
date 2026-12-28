#include "net/net.h"

#include <Arduino.h>
#include <ArduinoOTA.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <errno.h>
#include <esp_attr.h>  // RTC_NOINIT_ATTR
#include <esp_heap_caps.h>
#include <esp_random.h>
#include <lwip/sockets.h>  // send·select (제한 시간 송신, 0.3.2)
#include <sys/time.h>
#include <time.h>

#include "board.h"          // AQ_HAS_OTA: 본 보드 NodeMCU-32S는 partitions_aq_4mb.csv 앱 칸 두 개로 1 (DEC-NET-07)
#include "aq_util.h"  // epochValid
#include "view_page.h"  // 실시간 웹 화면 (web/view.html, tools/web_gen.py)

// 시각 출처를 소프트 재시작 뒤에도 이어 가려고 RTC 메모리에 (전원을 끄면 지워짐 = 시계도 없어짐). 위 24비트 표시 + 출처
RTC_NOINIT_ATTR static uint32_t g_rtc_clock_src;
constexpr uint32_t kRtcClockMagic = 0xC10C4B00u;

namespace netio {

namespace {

char g_id[5] = "";
char g_host_name[11] = "aqmon";

Host* g_host = nullptr;
api::Service* g_api = nullptr;
const char* g_fw = "?";

// WebServer는 연결을 하나씩만 잡고, 요청을 안 보내는 연결을 5초(HTTP_MAX_DATA_WAIT) 기다림. 브라우저는 안 쓸 연결을 미리
// 여는 일이 있어 그동안 허브(제한 시간 5초)와 다른 휴대폰이 밀림 → 기다리는 연결이 또 있으면 1초 뒤 놓아 줌.
// 판정과 허브 폴링·구독에 영향 없는 근거는 net::dropIdleConn (test_net). OTA는 다른 소켓(UDP 3232 + 기기가 여는 TCP)이라 무관
class Server : public WebServer {
 public:
  explicit Server(int port) : WebServer(port) {}
  void dropIdle() {
    if (_currentStatus != HC_WAIT_READ) return;
    const uint32_t waited = millis() - _statusChange;
    if (waited < net::kIdleConnMs) return;  // 대부분 여기서 끝남 (소켓 호출 없음)
    if (!net::dropIdleConn(waited, _currentClient.available() > 0, _server.hasClient())) return;
    _currentClient = WiFiClient();  // 닫힘
    _currentStatus = HC_NONE;
  }
};
Server g_server(80);
DNSServer g_dns;
net::WifiLogic g_logic;
net::PushQueue g_push;
net::SecretReveal g_reveal;  // AP 비밀번호·QR 1분 표시
Status g_st;
bool g_services_up = false;  // mDNS·OTA (연결되면 시작, Wi-Fi 끔이면 멈춤 B11)
bool g_ota_advertised = false;  // mDNS _arduino._tcp 광고 (mDNS를 다시 시작하면 다시)
// ArduinoOTA는 begin 뒤나 비밀번호를 한 번 정한 뒤에는 setPassword가 무시됨 → 토큰이 바뀌면 객체를 새로 만든다
ArduinoOTAClass* g_ota = nullptr;
// OTA 중 loop 워치독을 우리가 껐는지 (0.3.2). ArduinoOTA는 Update.begin 실패(메모리 부족 등) 때 onStart 없이
// onError를 부름 → 끄지 않은 워치독을 다시 켜면 esp_task_wdt_add 실패 ("Failed to add loop task to WDT")
bool g_ota_wdt_off = false;
net::ClockKeeper g_clock;  // 시각 출처 (허브 우선)
ClockListener g_clock_listener = nullptr;
RestartHook g_before_restart = nullptr;  // 포털 저장 재시작 직전 (마지막 시각 저장)
OtaListener g_ota_listener = nullptr;  // B10 (0.3.4): 화면 안내 상자 (main.cpp가 이어 줌)
// 8비트 힙 = malloc·Wi-Fi·lwIP·OTA가 쓰는 내부 RAM (IRAM 32비트 전용 힙 제외, 0.3.2)
constexpr uint32_t kHeap8 = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
// 송신 통계·로그 줄이기 (0.3.2, /api/info "net")
net::SendStats g_http_stats, g_push_stats;
net::LogThrottle g_http_log, g_push_log;
bool g_restart_pending = false;
bool g_quiet = false;  // 원격 제어 wifi_quiet (무선 잠깐 끔)
uint32_t g_restart_at = 0;
uint32_t g_last_scan_ms = 0;
char g_portal_msg[96] = "";
constexpr uint32_t kStatusRefreshMs = 1000;
uint32_t g_status_ms = 0;    // Status의 느린 칸(IP·RSSI·SSID)을 마지막으로 채운 시각 (D2)
bool g_status_init = false;
// 포털 페이지 버퍼 6KB: 설정 모드에 들어갈 때 malloc, 나갈 때 free (평소에는 RAM을 차지하지 않음, D5)
constexpr size_t kPortalPageSize = 6144;
char* g_page = nullptr;

bool hasCreds() { return g_host->config().wifi_ssid[0] != '\0'; }

const char* methodName(HTTPMethod m) {
  switch (m) {
    case HTTP_GET: return "GET";
    case HTTP_POST: return "POST";
    case HTTP_DELETE: return "DELETE";
    case HTTP_PUT: return "PUT";
    case HTTP_PATCH: return "PATCH";
    default: return "OTHER";
  }
}

void connectSta() {
  const cfg::Config& c = g_host->config();
  if (c.wifi_ssid[0] == '\0') return;
  Serial.printf("[wifi] %s 연결 시도\n", c.wifi_ssid);
  WiFi.disconnect(false, false);
  WiFi.begin(c.wifi_ssid, c.wifi_pass[0] ? c.wifi_pass : nullptr);  // 무선이 꺼져 있었으면 STA를 다시 켬 (B11)
  WiFi.setSleep(true);  // 모뎀 절전 (WIFI_OFF 뒤에도 같게)
}

uint32_t hwRandom() { return esp_random(); }

void startAp() {
  // WPA2 + 열 때마다 새 무작위 숫자 8자리 (DEC-SEC-01). NVS에 저장하지 않음
  net::makeApPassword(hwRandom, g_st.ap_pass);
  g_reveal.show(millis());
  // 기존 STA 연결은 유지. Wi-Fi 끔(B11)이면 AP만 (설정 모드 동안만 무선 켬)
  WiFi.mode(g_logic.enabled() ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(g_st.ap_name, g_st.ap_pass);  // 접속이 없으면 10분 뒤 닫힘 (설정이 있을 때)
  g_dns.start(53, "*", WiFi.softAPIP());
  WiFi.scanNetworks(true);
  g_last_scan_ms = millis();
  if (g_page == nullptr) g_page = static_cast<char*>(malloc(kPortalPageSize));
  if (g_page == nullptr) Serial.println("[wifi] 설정 모드 HTML 버퍼 malloc 실패 → 다음 요청에 다시");
  g_st.ap_active = true;
  Serial.printf("[wifi] 설정 모드 %s, http://%s\n", g_st.ap_name, WiFi.softAPIP().toString().c_str());
}

void stopAp() {
  g_dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  g_st.ap_active = false;
  free(g_page);
  g_page = nullptr;
  g_reveal.hide();
  memset(g_st.ap_pass, 0, sizeof g_st.ap_pass);
  Serial.println("[wifi] 설정 모드 닫음");
}

void stopServices();

void apply(uint8_t cmd) {
  if (cmd & net::kCmdStartAp) startAp();
  if (cmd & net::kCmdStopAp) stopAp();
  if (cmd & net::kCmdConnect) connectSta();
  if (cmd & (net::kCmdStaOff | net::kCmdRadioOff)) {  // Wi-Fi 끔 (B11): 서비스 멈추고 STA 끊기
    stopServices();
    WiFi.disconnect(false, false);
  }
  if (cmd & net::kCmdRadioOff) {
    WiFi.mode(WIFI_OFF);
    Serial.println("[wifi] 끔 (설정)");
  } else if (cmd & net::kCmdStaOff) {
    Serial.println("[wifi] 끔 (설정), 설정 모드 끝나면 무선도 끔");
  }
}

void servePortal() {
  g_logic.onPortalActivity(millis());
  const int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED || (n >= 0 && millis() - g_last_scan_ms > 30000)) {
    WiFi.scanDelete();
    WiFi.scanNetworks(true);
    g_last_scan_ms = millis();
  }
  // 스캔 결과는 IDF 기록(wifi_ap_record_t)에서 SSID를 char[33]로 한 번만 복사 (WiFi.SSID(i) String 없음, D5)
  constexpr int kMaxNets = 20;
  net::ScanEntry nets[kMaxNets];
  static char names[kMaxNets][33];
  int k = 0;
  for (int i = 0; i < n && k < kMaxNets; ++i) {
    const auto* rec = static_cast<const wifi_ap_record_t*>(WiFi.getScanInfoByIndex(i));
    if (rec == nullptr || rec->ssid[0] == 0) continue;  // 숨은 SSID
    memcpy(names[k], rec->ssid, sizeof names[k] - 1);
    names[k][sizeof names[k] - 1] = '\0';
    nets[k].ssid = names[k];
    nets[k].rssi = rec->rssi;
    nets[k].open = rec->authmode == WIFI_AUTH_OPEN;
    ++k;
  }
  if (g_page == nullptr) g_page = static_cast<char*>(malloc(kPortalPageSize));
  if (g_page == nullptr) {
    g_server.send(503, "text/plain; charset=utf-8", "memory low, retry");
    Serial.println("[wifi] 설정 모드 HTML 버퍼 없음 → 503");
    return;
  }
  const size_t len = net::buildPortalPage(nets, k, g_st.ap_name, g_host->config().wifi_ssid,
                                          n == WIFI_SCAN_RUNNING ? "공유기 찾는 중… 잠시 뒤 새로고침" : g_portal_msg,
                                          g_page, kPortalPageSize);
  g_server.send_P(200, "text/html; charset=utf-8", g_page, len);  // 버퍼 그대로 (String 복사 없음)
}

void handleSave() {
  g_logic.onPortalActivity(millis());
  const String ssid = g_server.arg("ssid"), pass = g_server.arg("pass");
  if (!cfg::validSsid(ssid.c_str()) || !cfg::validPass(pass.c_str())) {
    snprintf(g_portal_msg, sizeof g_portal_msg, "SSID는 1~32자, 비밀번호는 없음 또는 8~63자");
    servePortal();
    return;
  }
  g_host->ensureToken();  // API 토큰은 최초 설정 때 생성, Wi-Fi만 바꿀 때는 유지
  g_host->setWifiCredentials(ssid.c_str(), pass.c_str());  // 토큰과 함께 바로 NVS에 저장
  g_server.send(200, "text/html; charset=utf-8",
                "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'>"
                "<p>저장했습니다. 측정기가 다시 시작해 새 Wi-Fi에 연결합니다.</p>");
  Serial.printf("[wifi] 새 설정 저장 (%s) → 2초 뒤 재시작\n", g_host->config().wifi_ssid);
  g_restart_pending = true;
  g_restart_at = millis() + 2000;
}

// 제한 시간 송신 (0.3.2): 머리 + 본문을 소켓에 MSG_DONTWAIT로 직접, 전체 BoundedSend::kBudgetMs까지.
// WiFiClient::write는 EAGAIN이면 select 1초 × 10번까지 loop를 막아 워치독 재부팅을 부름 (0.3.1 기기, 8비트 힙 부족 때).
// 결과: Done 또는 GiveUp*. 포기 처리(연결 닫기·통계·로그)는 부른 쪽
net::BoundedSend::Next writeBounded(WiFiClient& cl, const char* head, size_t hn, const char* body, size_t bn,
                                    uint32_t budget_ms, size_t* sent) {
  const int fd = cl.fd();
  net::BoundedSend b;
  net::BoundedSend::Next nx = fd < 0 ? net::BoundedSend::Next::GiveUpError : b.begin(hn + bn, millis(), budget_ms);
  while (nx == net::BoundedSend::Next::Write || nx == net::BoundedSend::Next::Wait) {
    if (nx == net::BoundedSend::Next::Wait) {
      fd_set ws;
      FD_ZERO(&ws);
      FD_SET(fd, &ws);
      timeval tv;
      tv.tv_sec = 0;
      tv.tv_usec = static_cast<long>(b.waitMs(millis())) * 1000L;
      select(fd + 1, nullptr, &ws, nullptr, &tv);  // 쓸 수 있거나 시간이 되면 다시 send (결과는 onResult가 판단)
    }
    const size_t off = b.sent();
    const char* p = off < hn ? head + off : body + (off - hn);
    const size_t n = off < hn ? hn - off : bn - (off - hn);
    const ssize_t r = send(fd, p, n, MSG_DONTWAIT);
    const int err = errno;
    const bool would_block = r < 0 ? (err == EAGAIN || err == EWOULDBLOCK) : r == 0;
    nx = b.onResult(static_cast<long>(r), would_block, millis());
  }
  if (sent != nullptr) *sent = b.sent();
  return nx;
}

// API 응답 (상태 줄·Content-Length·Connection: close, 429면 Retry-After). WebServer send_P 대신 직접 써서 막히는 시간을 제한.
// 핸들러가 send하지 않으면 WebServer는 응답을 더 쓰지 않음 (_finalizeResponse는 chunked일 때만)
void sendBounded(const char* head, size_t h, const char* body, size_t len) {
  WiFiClient cl = g_server.client();
  if (h == 0) {  // 머리가 안 들어감 (일어나지 않음): 연결만 닫음
    cl.stop();
    return;
  }
  size_t sent = 0;
  const net::BoundedSend::Next nx = writeBounded(cl, head, h, body, len, net::BoundedSend::kBudgetMs, &sent);
  g_http_stats.count(nx);
  if (nx == net::BoundedSend::Next::Done) return;
  uint32_t skipped = 0;
  if (g_http_log.allow(millis(), &skipped))
    Serial.printf("[net] HTTP 응답 송신 포기 (%s, %u/%u B, 8비트 힙 %u B, 실패 누적 %lu, 줄인 로그 %lu)\n",
                  nx == net::BoundedSend::Next::GiveUpTimeout ? "시간 초과" : "연결 오류", static_cast<unsigned>(sent),
                  static_cast<unsigned>(h + len), static_cast<unsigned>(heap_caps_get_free_size(kHeap8)),
                  static_cast<unsigned long>(g_http_stats.failures()), static_cast<unsigned long>(skipped));
  cl.stop();
}

void sendApiResponse(const api::Response& r) {
  const size_t len = strlen(r.body);
  char head[192];
  sendBounded(head, api::buildResponseHead(r, len, head, sizeof head), r.body, len);
}

// 실시간 웹 화면 (보기 전용): 플래시의 gzip을 그대로 소켓에 (우리 쪽 힙 복사 없음). 값은 페이지가 /api/status로 가져감
void sendView() {
  char head[640];
  sendBounded(head, net::buildViewHead(web::kViewGzLen, web::kViewCsp, head, sizeof head),
              reinterpret_cast<const char*>(web::kViewGz), web::kViewGzLen);
}

void handleAll() {
  const String uri = g_server.uri();
  if (uri.startsWith("/api/")) {
    api::Request q;
    q.method = methodName(g_server.method());
    q.path = uri.c_str();
    const String body = g_server.hasArg("plain") ? g_server.arg("plain") : String();
    q.body = body.c_str();
    const String tok = g_server.header("X-Auth-Token");
    q.token = g_server.hasHeader("X-Auth-Token") ? tok.c_str() : nullptr;
    const IPAddress a = g_server.client().remoteIP();
    char ip[16];
    snprintf(ip, sizeof ip, "%u.%u.%u.%u", static_cast<unsigned>(a[0]), static_cast<unsigned>(a[1]),
             static_cast<unsigned>(a[2]), static_cast<unsigned>(a[3]));
    q.remote_ip = ip;
    q.now_ms = millis();
    const String since = g_server.arg("since");  // GET /api/i2c_log?since=N
    if (g_server.hasArg("since")) q.since = since.c_str();
    const String raw = g_server.arg("raw");  // GET /api/voltage?raw=N
    if (g_server.hasArg("raw")) q.raw = raw.c_str();
    const String from = g_server.arg("from");  // GET /api/log?from=N
    if (g_server.hasArg("from")) q.from = from.c_str();
    q.viewer = g_server.hasArg("view");  // 웹 화면: 허브 폴링으로 세지 않음
    sendApiResponse(g_api->handle(q));
    return;
  }
  const HTTPMethod m = g_server.method();
  switch (net::pageFor(g_st.ap_active, m == HTTP_GET, m == HTTP_POST, uri.c_str())) {
    case net::Page::View:
      // 설정 모드 10분은 페이지를 열 때만 다시 셈 (자동 갱신은 세지 않음 → 켜 둔 화면이 AP를 계속 열어 두지 않게)
      if (g_st.ap_active) g_logic.onPortalActivity(millis());
      sendView();
      return;
    case net::Page::Portal: servePortal(); return;
    case net::Page::Save: handleSave(); return;
    case net::Page::Redirect:  // 캡티브 포털: 폰의 연결 확인 요청을 설정 페이지로
      g_server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/");
      g_server.send(302, "text/plain", "");
      return;
    default: break;
  }
  // 모르는 경로: 누가 부르는지 볼 수 있게 시리얼에 (예: favicon, 옛 경로)
  Serial.printf("[http] 404 %s %s (%s)\n", methodName(g_server.method()), uri.c_str(),
                g_server.client().remoteIP().toString().c_str());
  api::Response r;
  r.status = 404;
  r.body = "{\"error\":\"not found\"}";
  sendApiResponse(r);
}

// 모든 경로·메서드를 handleAll로 보내는 핸들러 (본문 "plain"은 WebServer가 그대로 읽음)
class AllHandler : public RequestHandler {
 public:
  bool canHandle(HTTPMethod, String) override { return true; }
  bool handle(WebServer&, HTTPMethod, String) override {
    handleAll();
    return true;
  }
};
AllHandler g_all_handler;

// OTA (REQ-NET-14·SEC-04, DEC-SEC-04·NET-07): 비밀번호 = API 토큰, 토큰이 없으면 열지 않음.
// 업로드 동안 loop가 막혀 화면·센서 읽기·HTTP가 멈춤 (SEN68·SCD41은 센서 쪽에서 계속 측정), loop 워치독은 끔
void otaRestoreWdt() {
  if (!g_ota_wdt_off) return;
  g_ota_wdt_off = false;
  enableLoopWDT();
}

void startOta() {
  if (!AQ_HAS_OTA) return;
  if (g_ota != nullptr) {
    g_ota->end();
    delete g_ota;
    g_ota = nullptr;
  }
  const char* tok = g_host->config().token;
  if (tok[0] == '\0') {
    Serial.println("[ota] API 토큰이 없어 OTA를 열지 않음");
    return;
  }
  g_ota = new ArduinoOTAClass();
  g_ota->setHostname(g_host_name);
  g_ota->setMdnsEnabled(false);  // mDNS는 startServices에서 시작함
  g_ota->setPassword(tok);
  g_ota->onStart([]() {
    disableLoopWDT();  // 업로드 동안 loop가 막힘
    g_ota_wdt_off = true;
    Serial.println("[ota] 시작");
    if (g_ota_listener != nullptr) g_ota_listener(OtaEvent::Start, 0, 0);
  });
  g_ota->onProgress([](unsigned int done, unsigned int total) {
    static unsigned last = 101;
    const unsigned pct = total ? static_cast<unsigned>(static_cast<uint64_t>(done) * 100 / total) : 0;
    if (pct / 10 != last / 10 || done == 0) Serial.printf("[ota] %u%%\n", pct);
    last = pct;
    if (g_ota_listener != nullptr) g_ota_listener(OtaEvent::Progress, static_cast<int>(pct), 0);
  });
  g_ota->onEnd([]() {
    otaRestoreWdt();
    Serial.println("[ota] 끝, 재부팅");
    if (g_ota_listener != nullptr) g_ota_listener(OtaEvent::Done, 100, 0);
  });
  g_ota->onError([](ota_error_t e) {
    otaRestoreWdt();
    if (e == OTA_AUTH_ERROR) {
      // 인증 실패 (틀린 토큰): 화면 상자 안 띄움 — 같은 LAN 다른 기기가 두드리기만 해도 화면이 깜빡이지 않게. 로그·횟수만
      static uint32_t auth_fails = 0;
      ++auth_fails;
      Serial.printf("[ota] 인증 실패 (부팅 뒤 %lu번)\n", static_cast<unsigned long>(auth_fails));
      return;
    }
    if (g_ota_listener != nullptr) g_ota_listener(OtaEvent::Failed, 0, static_cast<int>(e));
    // 1 시작 = Update.begin 실패: 대개 4KB 버퍼 malloc 실패 (일반 RAM 부족). 그때 8비트 힙을 같이 남김
    Serial.printf("[ota] 오류 %d (0 인증, 1 시작, 2 연결, 3 수신, 4 끝), 8비트 힙 %u B, 가장 큰 블록 %u B\n",
                  static_cast<int>(e), static_cast<unsigned>(heap_caps_get_free_size(kHeap8)),
                  static_cast<unsigned>(heap_caps_get_largest_free_block(kHeap8)));
  });
  g_ota->begin();
  if (!g_ota_advertised) {  // _arduino._tcp 광고 (비밀번호 있음), mDNS를 시작할 때마다 한 번
    MDNS.enableArduino(3232, true);
    g_ota_advertised = true;
  }
  Serial.println("[ota] 준비 (포트 3232, 비밀번호 = API 토큰)");
}

void startServices() {
  g_services_up = true;
  // 시각은 인터넷 NTP를 쓰지 않고 허브가 /api/subscribe로 준다 (DEC-NET-02, setClockFromHub)
  if (MDNS.begin(g_host_name)) {
    MDNS.setInstanceName(g_host_name);  // 서비스 인스턴스 이름도 aqmon-xxxx (DEC-NET-04)
    MDNS.addService("aqmon", "tcp", 80);
    MDNS.addServiceTxt("aqmon", "tcp", "id", static_cast<const char*>(g_id));
    MDNS.addServiceTxt("aqmon", "tcp", "fw", g_fw);
    MDNS.addServiceTxt("aqmon", "tcp", "api", "/api/status");
    Serial.printf("[net] mDNS %s.local, _aqmon._tcp id=%s\n", g_host_name, g_id);
  }
  if (!AQ_HAS_OTA) {
    Serial.println("[ota] 이 빌드는 OTA 없음 (앱 칸 하나)");
  } else {
    startOta();
  }
}

// Wi-Fi 끔 (B11): OTA·mDNS 멈춤 (HTTP 서버는 그대로: 무선이 꺼지면 요청이 안 오고, 설정 모드 AP에서는 포털).
// 다시 연결되면 loop가 startServices로 다시 시작. OTA 중에는 loop가 막혀 여기에 오지 않음
void stopServices() {
  if (!g_services_up) return;
  g_services_up = false;
  if (g_ota != nullptr) {
    g_ota->end();
    delete g_ota;
    g_ota = nullptr;
  }
  MDNS.end();
  g_ota_advertised = false;
  Serial.println("[net] mDNS·OTA 끔");
}

// 허브 푸시 타임아웃 (D1): 허브와 측정기는 같은 LAN(같은 공유기)이라 TCP 연결은 보통 수 ms, 허브 Edge 드라이버의
// cosock 서버 응답도 수십 ms 안. 모뎀 절전(WiFi.setSleep(true))의 비컨 간격 지연(약 100~300ms)까지 넣어 연결 300ms,
// 응답 800ms였음. 0.3.2: loop가 막히는 시간을 1초 안으로 (연결 250 + 송신 250 + 응답 450 ms).
// HTTPClient 대신 WiFiClient에 직접: HTTPClient·WiFiClient::write는 EAGAIN이면 최대 10초 막힘 (8비트 힙 부족 때).
// 응답이 늦어 실패로 셌어도 PushQueue가 5초 뒤 한 번 더 보내고 (허브는 같은 이벤트를 두 번 받아도 같은 값),
// 그래도 안 되면 허브의 30초 폴링이 보정 (DES-NET-04)
constexpr int32_t kPushConnectTimeoutMs = 250;
constexpr uint32_t kPushSendBudgetMs = 250;
constexpr uint32_t kPushReplyTimeoutMs = 450;

bool sendPush(const net::PushEvent& e) {
  const cfg::Config& c = g_host->config();
  if (c.hub_host[0] == '\0' || !g_st.connected) return false;
  char body[128];
  const size_t bn = api::buildPush(e.event, e.value, e.ts, body, sizeof body);
  if (bn == 0) return false;
  char head[160];
  const size_t hn = net::buildPushHead(c.hub_host, static_cast<uint16_t>(c.hub_port), bn, head, sizeof head);
  if (hn == 0) return false;
  WiFiClient cl;
  if (!cl.connect(c.hub_host, static_cast<uint16_t>(c.hub_port), kPushConnectTimeoutMs)) {
    g_push_stats.count(net::BoundedSend::Next::GiveUpError);
    uint32_t skipped = 0;
    if (g_push_log.allow(millis(), &skipped))
      Serial.printf("[push] %s:%d 연결 실패 (실패 누적 %lu, 줄인 로그 %lu)\n", c.hub_host, c.hub_port,
                    static_cast<unsigned long>(g_push_stats.failures()), static_cast<unsigned long>(skipped));
    return false;
  }
  size_t sent = 0;
  net::BoundedSend::Next nx = writeBounded(cl, head, hn, body, bn, kPushSendBudgetMs, &sent);
  int code = -1;
  if (nx == net::BoundedSend::Next::Done) {
    // 상태 줄 한 줄만 읽음 (본문은 버림)
    char line[48];
    size_t k = 0;
    const uint32_t t0 = millis();
    while (millis() - t0 < kPushReplyTimeoutMs) {
      if (cl.available() > 0) {
        const int ch = cl.read();
        if (ch < 0 || ch == '\n') break;
        if (k < sizeof line - 1) line[k++] = static_cast<char>(ch);
      } else if (!cl.connected()) {
        break;
      } else {
        delay(2);
      }
    }
    line[k] = '\0';
    code = net::parseHttpStatus(line);
    if (code < 0) nx = net::BoundedSend::Next::GiveUpTimeout;  // 응답이 없거나 늦음
  }
  cl.stop();
  const bool ok = code >= 200 && code < 300;
  g_push_stats.count(ok ? net::BoundedSend::Next::Done
                        : (nx == net::BoundedSend::Next::GiveUpError ? nx : net::BoundedSend::Next::GiveUpTimeout));
  uint32_t skipped = 0;
  if (ok || g_push_log.allow(millis(), &skipped))
    Serial.printf("[push] %s %s → %d\n", e.event, e.value, code);
  return ok;
}

}  // namespace

void begin(Host* host, api::Backend* backend, const char* fw_version) {
  g_host = host;
  static api::Service service(backend);
  g_api = &service;
  g_fw = fw_version;
  uint8_t mac[6];
  WiFi.macAddress(mac);
  net::apName(mac, g_st.ap_name);
  net::deviceId(mac, g_id);
  net::deviceHostname(mac, g_host_name);
  snprintf(g_st.mac, sizeof g_st.mac, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4],
           mac[5]);

  WiFi.persistent(false);  // Wi-Fi 설정은 우리 NVS(aqcfg)에만
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(g_host_name);
  WiFi.setSleep(true);  // 모뎀 절전
  WiFi.setAutoReconnect(true);

  static const char* kHeaders[] = {"X-Auth-Token"};
  g_server.collectHeaders(kHeaders, 1);
  // 모든 요청을 handleAll로. onNotFound만 쓰면 WebServer가 요청마다 "request handler not found" 오류 로그를 남김
  // (WebServer::_handleRequest는 등록된 핸들러가 없으면 log_e 뒤 notFound를 부름)
  g_server.addHandler(&g_all_handler);
  g_server.onNotFound(handleAll);
  g_server.begin();

  apply(g_logic.begin(hasCreds(), millis(), host->config().ui.wifi_enabled));
}

bool canRadioQuiet() { return g_logic.enabled() && !g_st.ap_active; }
bool radioQuiet() { return g_quiet; }

bool setRadioQuiet(bool on) {
  if (on == g_quiet) return true;
  if (on) {
    if (!canRadioQuiet()) return false;
    stopServices();
    WiFi.disconnect(false, false);
    WiFi.mode(WIFI_OFF);
    g_quiet = true;
    g_st.connected = false;
    g_st.rssi = 0;
    snprintf(g_st.ip, sizeof g_st.ip, "--");
    Serial.println("[wifi] 원격 제어: 무선 잠깐 끔");
    return true;
  }
  g_quiet = false;
  WiFi.mode(WIFI_STA);
  connectSta();  // 연결되면 loop가 startServices
  Serial.println("[wifi] 원격 제어: 무선 다시 켬");
  return true;
}

void loop(uint32_t now_ms) {
  if (g_restart_pending && static_cast<int32_t>(now_ms - g_restart_at) >= 0) {
    if (g_before_restart != nullptr) g_before_restart();
    ESP.restart();
  }
  if (g_quiet) return;  // 원격 제어 wifi_quiet: 무선이 꺼진 동안 연결 재시도·푸시·서버 안 함 (Status는 끌 때 정함)

  // Wi-Fi 켬·끔 (B11): 설정(메뉴·API)이 바뀌면 따라감
  const cfg::Config& conf = g_host->config();
  if (conf.ui.wifi_enabled != g_logic.enabled()) apply(g_logic.setEnabled(conf.ui.wifi_enabled, now_ms));
  // Wi-Fi 끔이면 연결 안 됨 → Status connected false·ip "--"·rssi 0 (화면 Wi-Fi 줄, B11)
  const bool up = g_logic.enabled() && WiFi.status() == WL_CONNECTED;
  apply(g_logic.poll(hasCreds(), up, now_ms));
  if (g_st.ap_active) g_dns.processNextRequest();
  g_server.dropIdle();
  g_server.handleClient();

  if (up && !g_services_up) startServices();
  if (g_ota != nullptr) g_ota->handle();

  // Status (D2): IP·RSSI·SSID는 연결 상태가 바뀔 때와 1초마다만 (화면도 1초마다 다시 그림).
  // IP는 IPAddress 네 바이트로 바로 써서 String을 만들지 않음. 나머지 칸은 값 읽기뿐이라 매번
  if (!g_status_init || up != g_st.connected || now_ms - g_status_ms >= kStatusRefreshMs) {
    g_status_init = true;
    g_status_ms = now_ms;
    g_st.connected = up;
    g_st.rssi = up ? WiFi.RSSI() : 0;
    if (up) {
      const IPAddress a = WiFi.localIP();
      snprintf(g_st.ip, sizeof g_st.ip, "%u.%u.%u.%u", static_cast<unsigned>(a[0]), static_cast<unsigned>(a[1]),
               static_cast<unsigned>(a[2]), static_cast<unsigned>(a[3]));
    } else {
      snprintf(g_st.ip, sizeof g_st.ip, "--");
    }
    snprintf(g_st.ssid, sizeof g_st.ssid, "%s", g_host->config().wifi_ssid);
  }
  g_st.ap_active = g_logic.setupActive();
  g_st.ap_seconds_left = g_logic.apSecondsLeft(hasCreds(), now_ms);
  g_st.ap_secret_visible = g_st.ap_active && g_reveal.visible(now_ms);
  g_st.ap_secret_seconds = g_st.ap_secret_visible ? g_reveal.secondsLeft(now_ms) : 0;
  g_st.epoch = epochNow();
  g_st.time_synced = g_st.epoch != 0 && !g_clock.estimated();  // 추정은 확정 아님 (API: 드라이버가 시각을 다시 줌)
  g_st.time_estimated = g_st.epoch != 0 && g_clock.estimated();
  g_st.pair_seconds_left = g_api->pairing().secondsLeft(now_ms);
  g_st.pair_done = g_api->pairing().recentlyPaired(now_ms);

  if (!cfg::hubActive(conf)) {  // 허브 연결 끔 (B11) 또는 SmartThings 직결만 (2026-12-28): 대기 중인 이벤트도 버림, 허브 연결 창도 닫음
    if (g_push.size() > 0) g_push.clear();
    closePairing();
  } else if (const net::PushEvent* e = g_push.due(now_ms)) {
    g_push.result(sendPush(*e), now_ms);
  }
}

void requestSetup(uint32_t now_ms) {
  g_portal_msg[0] = '\0';
  apply(g_logic.requestSetup(now_ms));
}
void showSecret(uint32_t now_ms) {
  if (g_st.ap_active) g_reveal.show(now_ms);
}
void stopSetup() { apply(g_logic.requestStopSetup()); }
void reconnect(uint32_t now_ms) { apply(g_logic.requestReconnect(now_ms)); }

void tokenChanged() {
  // 토큰 재생성·첫 생성: 새 비밀번호로 OTA를 다시 연다 (ArduinoOTA는 한 번 정한 비밀번호를 setPassword로 못 바꿈)
  if (AQ_HAS_OTA && g_services_up) startOta();
}

void setOtaListener(OtaListener fn) { g_ota_listener = fn; }

void openPairing(uint32_t now_ms) {
  if (!cfg::hubActive(g_host->config())) return;  // 허브 연결 끔 (B11): /api/pair도 거부되므로 열지 않음
  g_api->pairing().open(now_ms);
  g_st.pair_seconds_left = g_api->pairing().secondsLeft(now_ms);
  g_st.pair_done = false;
  Serial.println("[api] 허브 연결 대기 2분 (POST /api/pair 한 번)");
}

void closePairing() {
  if (!g_api->pairing().isOpen(millis())) return;
  g_api->pairing().close();
  g_st.pair_seconds_left = 0;
  Serial.println("[api] 허브 연결 대기 닫음");
}

void push(const char* event, const char* value, uint32_t ts_s, uint32_t now_ms) {
  const cfg::Config& c = g_host->config();
  if (c.hub_host[0] == '\0' || !cfg::hubActive(c)) return;  // 허브 연결 끔이면 보내지 않음 (B11)
  g_push.push(event, value, ts_s, now_ms);
}

const Status& status() { return g_st; }
const net::SendStats& httpStats() { return g_http_stats; }
const net::SendStats& pushStats() { return g_push_stats; }
const char* deviceId() { return g_id; }
const char* hostname() { return g_host_name; }

namespace {
void noteSource() {
  g_st.clock_source = g_clock.source();
  g_rtc_clock_src = kRtcClockMagic | static_cast<uint32_t>(g_clock.source());
}

void applyClock(uint32_t before, uint32_t after, const char* why) {
  timeval tv;
  tv.tv_sec = static_cast<time_t>(after);
  tv.tv_usec = 0;
  settimeofday(&tv, nullptr);
  g_st.epoch = after;
  g_st.time_synced = !g_clock.estimated();
  g_st.time_estimated = g_clock.estimated();
  noteSource();
  Serial.printf("[time] %s 시각으로 맞춤: %lu → %lu\n", why, static_cast<unsigned long>(before),
                static_cast<unsigned long>(after));
  if (g_clock_listener != nullptr) g_clock_listener(before, after, g_clock.source());
}
}  // namespace

bool setClockFromHub(uint32_t hub_epoch) {
  uint32_t before = 0, after = 0;
  const bool set = g_clock.fromHub(epochNow(), hub_epoch, &before, &after);
  noteSource();
  if (set) applyClock(before, after, "허브");
  return set;
}

bool setClockFromCloud(uint32_t cloud_epoch) {
  uint32_t before = 0, after = 0;
  const bool set = g_clock.fromCloud(epochNow(), cloud_epoch, &before, &after);
  noteSource();
  if (set) applyClock(before, after, "SmartThings 서버");
  return set;
}

bool setClockFromNtp(uint32_t ntp_epoch) {
  uint32_t before = 0, after = 0;
  const bool set = g_clock.fromNtp(epochNow(), ntp_epoch, &before, &after);
  noteSource();
  if (set) applyClock(before, after, "NTP");
  return set;
}

bool setClockManual(uint32_t utc_epoch) {
  uint32_t before = 0, after = 0;
  if (!g_clock.fromManual(epochNow(), utc_epoch, &before, &after)) return false;
  applyClock(before, after, "화면");
  return true;
}

bool restoreClock(uint32_t saved_epoch, uint32_t build_epoch) {
  if (epochNow() != 0) {  // 소프트 재시작: 시계가 살아 있음 → 출처만 이어 감 (추정이면 추정 그대로)
    const uint32_t r = g_rtc_clock_src;
    if ((r & 0xFFFFFF00u) == kRtcClockMagic && (r & 0xFFu) <= static_cast<uint32_t>(net::ClockSource::Ntp))
      g_clock.resume(static_cast<net::ClockSource>(r & 0xFFu));
    noteSource();
    Serial.printf("[time] 재시작 뒤 시계 이어 감 (%s)\n", net::clockSourceKey(g_clock.source()));
    return false;
  }
  uint32_t after = 0;
  if (!g_clock.fromSaved(0, saved_epoch, build_epoch, &after)) {
    if (saved_epoch != 0) Serial.printf("[time] 저장된 시각 %lu 안 씀 (빌드 날짜 앞)\n", static_cast<unsigned long>(saved_epoch));
    noteSource();
    return false;
  }
  applyClock(0, after, "저장된 마지막 (추정)");
  return true;
}

net::ClockSource clockSource() { return g_clock.source(); }
void setClockListener(ClockListener fn) { g_clock_listener = fn; }
void setBeforeRestart(RestartHook fn) { g_before_restart = fn; }
uint32_t epochConfirmed() { return g_clock.estimated() ? 0 : epochNow(); }

uint32_t epochNow() {
  const time_t t = time(nullptr);
  return util::epochValid(static_cast<uint32_t>(t)) ? static_cast<uint32_t>(t) : 0;
}

}  // namespace netio
