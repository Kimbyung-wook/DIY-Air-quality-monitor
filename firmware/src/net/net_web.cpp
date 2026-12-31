// 웹 서버 (API·실시간 웹 화면·설정 모드 포털 경로)·제한 시간 송신·허브 푸시 송신 (net.cpp에서 나눔, 리팩토링 3단계)
#include <Arduino.h>
#include <WiFi.h>
#include <errno.h>
#include <lwip/sockets.h>  // send·select (제한 시간 송신, 0.3.2)

#include "net/net_shared.h"
#include "view_page.h"  // 실시간 웹 화면 (web/view.html, tools/web_gen.py)

namespace netio {

namespace detail {

Server g_server(80);

}  // namespace detail

using namespace detail;

namespace {

// 송신 통계·로그 줄이기 (0.3.2, /api/info "net")
net::SendStats g_http_stats, g_push_stats;
net::LogThrottle g_http_log, g_push_log;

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

// 허브 푸시 타임아웃 (D1): 허브와 측정기는 같은 LAN(같은 공유기)이라 TCP 연결은 보통 수 ms, 허브 Edge 드라이버의
// cosock 서버 응답도 수십 ms 안. 모뎀 절전(WiFi.setSleep(true))의 비컨 간격 지연(약 100~300ms)까지 넣어 연결 300ms,
// 응답 800ms였음. 0.3.2: loop가 막히는 시간을 1초 안으로 (연결 250 + 송신 250 + 응답 450 ms).
// HTTPClient 대신 WiFiClient에 직접: HTTPClient·WiFiClient::write는 EAGAIN이면 최대 10초 막힘 (8비트 힙 부족 때).
// 응답이 늦어 실패로 셌어도 PushQueue가 5초 뒤 한 번 더 보내고 (허브는 같은 이벤트를 두 번 받아도 같은 값),
// 그래도 안 되면 허브의 30초 폴링이 보정 (DES-NET-04)
constexpr int32_t kPushConnectTimeoutMs = 250;
constexpr uint32_t kPushSendBudgetMs = 250;
constexpr uint32_t kPushReplyTimeoutMs = 450;

}  // namespace

namespace detail {

void startServer() {
  static const char* kHeaders[] = {"X-Auth-Token"};
  g_server.collectHeaders(kHeaders, 1);
  // 모든 요청을 handleAll로. onNotFound만 쓰면 WebServer가 요청마다 "request handler not found" 오류 로그를 남김
  // (WebServer::_handleRequest는 등록된 핸들러가 없으면 log_e 뒤 notFound를 부름)
  g_server.addHandler(&g_all_handler);
  g_server.onNotFound(handleAll);
  g_server.begin();
}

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

}  // namespace detail

const net::SendStats& httpStats() { return g_http_stats; }

const net::SendStats& pushStats() { return g_push_stats; }

}  // namespace netio
