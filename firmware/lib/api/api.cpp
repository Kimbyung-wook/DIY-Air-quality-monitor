// 요청 처리 (Service): 경로 고르기 → 확인 (허브 끔 503 → 본문 크기 413 → 페어링 → 토큰·잠금 401) → 경로별 함수.
// 응답 만들기는 api_build.cpp, 본문 읽기는 api_parse.cpp (리팩토링 3단계에서 나눔)
#include "api.h"
#include "api_internal.h"

#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "net_logic.h"

namespace api {

using detail::finish;

namespace {

// since 값: 10진 숫자만 (uint32 범위)
bool parseSince(const char* s, uint32_t* v) {
  if (s == nullptr || *s == '\0') return false;
  uint64_t x = 0;
  for (int i = 0; s[i]; ++i) {
    if (s[i] < '0' || s[i] > '9' || i >= 10) return false;
    x = x * 10 + static_cast<uint64_t>(s[i] - '0');
  }
  if (x > 0xFFFFFFFFull) return false;
  *v = static_cast<uint32_t>(x);
  return true;
}

}  // namespace

const char* itemKey(int item) {
  static const char* const k[ui::kItemCount] = {"temp", "rh", "pm1", "co2", "pm25", "co", "pm10", "voc", "nox", "hcho"};
  return (item >= 0 && item < ui::kItemCount) ? k[item] : "?";
}

Route match(const char* method, const char* path) {
  if (method == nullptr || path == nullptr) return Route::NotFound;
  const bool get = strcmp(method, "GET") == 0, post = strcmp(method, "POST") == 0,
             del = strcmp(method, "DELETE") == 0;
  if (strcmp(path, "/api/status") == 0) return get ? Route::Status : Route::MethodNotAllowed;
  if (strcmp(path, "/api/info") == 0) return get ? Route::Info : Route::MethodNotAllowed;
  if (strcmp(path, "/api/settings") == 0)
    return get ? Route::SettingsGet : post ? Route::SettingsPost : Route::MethodNotAllowed;
  if (strcmp(path, "/api/calibrate/co2") == 0) return post ? Route::CalibrateCo2 : Route::MethodNotAllowed;
  if (strcmp(path, "/api/subscribe") == 0)
    return post ? Route::Subscribe : del ? Route::Unsubscribe : Route::MethodNotAllowed;
  if (strcmp(path, "/api/pair") == 0) return post ? Route::Pair : Route::MethodNotAllowed;
  if (strcmp(path, "/api/voltage") == 0) return get ? Route::Voltage : Route::MethodNotAllowed;
  if (strcmp(path, "/api/i2c_log") == 0) return get ? Route::I2cLog : Route::MethodNotAllowed;
  if (strcmp(path, "/api/log") == 0) return get ? Route::EvLog : Route::MethodNotAllowed;
  if (strcmp(path, "/api/control") == 0) return post ? Route::Control : Route::MethodNotAllowed;
  return Route::NotFound;
}

bool needsAuth(Route r) {
  return r == Route::SettingsPost || r == Route::CalibrateCo2 || r == Route::Subscribe || r == Route::Unsubscribe ||
         r == Route::Control;
}

bool authorized(const char* header, const char* token) {
  if (token == nullptr || token[0] == '\0' || header == nullptr) return false;
  const size_t a = strlen(header), b = strlen(token);
  uint8_t diff = static_cast<uint8_t>(a != b);
  for (size_t i = 0; i < b; ++i) diff |= static_cast<uint8_t>(token[i] ^ (i < a ? header[i] : 0));
  return diff == 0;
}

Response Service::json(int status, size_t n) {
  Response r;
  if (n == 0) {
    r.status = 500;
    snprintf(buf_, sizeof buf_, "{\"error\":\"응답이 너무 김\"}");
  } else {
    r.status = status;
  }
  r.body = buf_;
  return r;
}

bool AuthLimiter::locked(uint32_t now_ms) {
  if (locked_ && now_ms - lock_start_ms_ >= kLockMs) locked_ = false;
  return locked_;
}

uint32_t AuthLimiter::retryAfterS(uint32_t now_ms) {
  if (!locked(now_ms)) return 0;
  return (kLockMs - (now_ms - lock_start_ms_) + 999) / 1000;
}

void AuthLimiter::onFail(uint32_t now_ms) {
  fails_[head_] = now_ms;
  head_ = (head_ + 1) % (kMaxFails + 1);
  if (n_ < kMaxFails + 1) ++n_;
  int recent = 0;
  for (int i = 0; i < n_; ++i)
    if (now_ms - fails_[i] < kWindowMs) ++recent;
  if (recent > kMaxFails) {
    locked_ = true;
    lock_start_ms_ = now_ms;
    n_ = head_ = 0;  // 풀린 뒤에는 새로 셈
  }
}

Response Service::error(int status, const char* msg) { return json(status, buildError(msg, buf_, sizeof buf_)); }

Response Service::lockedResponse(uint32_t now_ms) {
  JsonDocument doc;
  const uint32_t wait = limiter_.retryAfterS(now_ms);
  doc["error"] = "토큰 오답이 많아 잠시 막음";
  doc["retry_after_s"] = wait;  // 본문에도 유지 (헤더를 못 읽는 클라이언트·Edge 드라이버용)
  Response r = json(429, finish(doc, buf_, sizeof buf_));
  if (r.status == 429) r.retry_after_s = wait > 0 ? wait : 1;
  return r;
}

const char* reasonPhrase(int status) {
  switch (status) {
    case 200: return "OK";
    case 202: return "Accepted";  // FRC 시작 (0.3.2부터 모든 응답을 직접 씀)
    case 204: return "No Content";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 409: return "Conflict";
    case 413: return "Content Too Large";
    case 429: return "Too Many Requests";
    case 500: return "Internal Server Error";
    case 503: return "Service Unavailable";
    default: return "";
  }
}

size_t buildResponseHead(const Response& r, size_t body_len, char* out, size_t cap) {
  char retry[40] = "";
  if (r.retry_after_s > 0) snprintf(retry, sizeof retry, "Retry-After: %lu\r\n", static_cast<unsigned long>(r.retry_after_s));
  const int n = snprintf(out, cap,
                         "HTTP/1.1 %d %s\r\nContent-Type: application/json\r\nContent-Length: %lu\r\n%s"
                         "Connection: close\r\n\r\n",
                         r.status, reasonPhrase(r.status), static_cast<unsigned long>(body_len), retry);
  return (n > 0 && static_cast<size_t>(n) < cap) ? static_cast<size_t>(n) : 0;
}

// 허브 연결 (REQ-SEC-11·12, DEC-SEC-06): 창이 열려 있을 때 한 번만 토큰을 주고 바로 닫음.
// 창이 닫혀 있을 때 온 요청은 토큰 오답과 같이 셈 (REQ-SEC-09)
Response Service::pair(const Request& q) {
  if (limiter_.locked(q.now_ms)) return lockedResponse(q.now_ms);
  const char* tok = b_->config().token;
  if (tok[0] == '\0' || !pair_.take(q.now_ms)) {
    limiter_.onFail(q.now_ms);
    return error(403, "허브 연결 대기 중이 아님 (측정기 메뉴 허브 연결 [허브 연결] 2초)");
  }
  b_->onPaired(q.remote_ip);
  JsonDocument doc;
  doc["token"] = tok;
  return json(200, finish(doc, buf_, sizeof buf_));
}

Response Service::handle(const Request& q) {
  const Route route = match(q.method, q.path);
  if (route == Route::NotFound) return error(404, "not found");
  if (route == Route::MethodNotAllowed) return error(405, "method not allowed");
  // 허브 연결 끔 (B11): 구독·허브 연결은 누구든, 그 밖은 구독 주소(허브)에서 온 요청만 거부 → 허브 앱에서 오프라인.
  // 토큰 검사 전 (허브가 계속 두드려도 토큰 오답 잠금에 안 걸리게). 구독 주소는 지우지 않음 (허브 구분용)
  {
    const cfg::Config& c = b_->config();
    if (net::hubRequestBlocked(cfg::hubActive(c), c.hub_host, q.remote_ip, q.path)) return error(503, "hub_disabled");
  }
  // 본문 크기 제한 (D6): kMaxBody보다 길면 JSON을 읽지 않고 413 (긴 본문은 kMaxBody+1 바이트까지만 셈)
  if (q.body != nullptr) {
    size_t n = 0;
    while (n <= kMaxBody && q.body[n] != '\0') ++n;
    if (n > kMaxBody) return error(413, "본문이 너무 김");
  }
  if (route == Route::Pair) return pair(q);
  if (needsAuth(route)) {
    if (limiter_.locked(q.now_ms)) return lockedResponse(q.now_ms);
    if (!authorized(q.token, b_->config().token)) {
      limiter_.onFail(q.now_ms);
      return error(401, "X-Auth-Token 필요");
    }
  }

  switch (route) {
    case Route::Status: return status(q);
    case Route::Info: return info(q);
    case Route::SettingsGet: return json(200, buildSettings(b_->config(), buf_, sizeof buf_));
    case Route::I2cLog: return i2cLog(q);
    case Route::Voltage: return voltage(q);
    case Route::EvLog: return evLog(q);
    case Route::SettingsPost: return settingsPost(q);
    case Route::CalibrateCo2: return calibrateCo2(q);
    case Route::Control: return control(q);
    case Route::Subscribe: return subscribe(q);
    case Route::Unsubscribe: return unsubscribe(q);
    default: return error(404, "not found");
  }
}

Response Service::status(const Request& q) {
  ui::Snapshot s;
  b_->snapshot(&s);
  if (!q.viewer) b_->onStatusPolled(q.remote_ip);
  // 구독은 그대로, 허브에게만 '구독 없음'이라 답해 시각을 자주 받음 (시계 밀림 빨리 배우기)
  const bool registered = b_->config().hub_host[0] != '\0' && !(!q.viewer && b_->wantHubTime(q.remote_ip));
  return json(200, buildStatus(s, registered, buf_, sizeof buf_));
}

Response Service::info(const Request& q) {
  (void)q;
  ui::Snapshot s;
  InfoExtra x;
  b_->snapshot(&s);
  b_->info(&x);
  return json(200, buildInfo(s, x, buf_, sizeof buf_));
}

Response Service::i2cLog(const Request& q) {
  uint32_t since = 0;
  const bool has = q.since != nullptr;
  if (has && !parseSince(q.since, &since)) return error(400, "since는 0 이상의 정수");
  I2cLogPage p;  // 약 1KB (루프 태스크 스택)
  if (!b_->i2cLog(has, since, q.now_ms, &p)) return error(404, "not found");
  return json(200, buildI2cLog(p, buf_, sizeof buf_));
}

Response Service::voltage(const Request& q) {
  uint32_t since = 0;
  if (q.raw != nullptr) {
    if (!parseSince(q.raw, &since)) return error(400, "raw는 0 이상의 정수");
    VoltageRawPage p;  // 약 1.3KB (루프 태스크 스택)
    if (!b_->voltageRaw(since, q.now_ms, &p)) return error(404, "not found");
    return json(200, buildVoltageRaw(p, buf_, sizeof buf_));
  }
  const bool has = q.since != nullptr;
  if (has && !parseSince(q.since, &since)) return error(400, "since는 0 이상의 정수");
  VoltagePage p;  // 약 1KB (루프 태스크 스택)
  if (!b_->voltage(has, since, q.now_ms, &p)) return error(404, "not found");
  return json(200, buildVoltage(p, buf_, sizeof buf_));
}

Response Service::evLog(const Request& q) {
  uint32_t from = 0;
  const bool has = q.from != nullptr;
  if (has && !parseSince(q.from, &from)) return error(400, "from은 0 이상의 정수");
  EvLogPage p;  // 약 0.9KB (루프 태스크 스택)
  if (!b_->evLog(has, from, &p)) return error(404, "not found");
  return json(200, buildEvLog(p, buf_, sizeof buf_));
}

Response Service::settingsPost(const Request& q) {
  char err[96] = "";
  cfg::Config c = b_->config();
  if (!applySettings(q.body, &c, err, sizeof err)) return error(400, err);
  b_->applyConfig(c, false);
  return json(200, buildSettings(b_->config(), buf_, sizeof buf_));
}

Response Service::calibrateCo2(const Request& q) {
  char err[96] = "";
  int ppm = 0;
  if (!parseCalibrateCo2(q.body, &ppm, err, sizeof err)) return error(400, err);
  switch (b_->runFrc(ppm)) {
    case FrcStart::Accepted: break;
    case FrcStart::NotRunning: return error(409, "SCD41이 측정 중이 아님");
    case FrcStart::TooSoon: return error(409, "SCD41 측정 시작 후 3분이 지나야 함");
    case FrcStart::Busy: return error(409, "보정이 이미 진행 중");
    default: return error(400, "ppm 범위 밖");
  }
  JsonDocument doc;
  doc["ok"] = true;
  doc["ppm"] = ppm;
  doc["status"] = "running";
  return json(202, finish(doc, buf_, sizeof buf_));
}

Response Service::control(const Request& q) {
  char err[96] = "";
  // 기기 메뉴 '원격 제어'가 금지면 403 (이 API만 막음. 구독·설정·페어링·OTA는 그대로)
  if (!cfg::remoteAllowed(b_->config())) return error(403, "remote_disabled");
  remote::Request rq;
  if (!parseControl(q.body, &rq, err, sizeof err)) return error(400, err);
  ControlReply rp;
  switch (b_->control(rq, q.now_ms, &rp)) {
    case ControlResult::Ok: break;
    case ControlResult::BadValue:
      return error(400, "hold_s (1~300, wifi_quiet 1~20) 또는 value (0~100) 범위 밖");
    case ControlResult::Busy: {
      JsonDocument doc;
      doc["error"] = "busy";
      doc["reason"] = rp.reason;
      return json(409, finish(doc, buf_, sizeof buf_));
    }
    case ControlResult::Unavailable: {
      JsonDocument doc;
      doc["error"] = "unavailable";
      doc["reason"] = rp.reason;
      return json(409, finish(doc, buf_, sizeof buf_));
    }
    case ControlResult::NotSupported: return error(404, "not found");
  }
  JsonDocument doc;
  doc["ok"] = true;
  doc["cmd"] = remote::cmdName(rq.cmd);
  JsonArray a = doc["active"].to<JsonArray>();
  for (int h = 0; h < remote::kHoldCount; ++h)
    if (rp.active & (1u << h)) a.add(remote::holdName(static_cast<remote::Hold>(h)));
  doc["left_s"] = rp.left_s;
  return json(200, finish(doc, buf_, sizeof buf_));
}

Response Service::subscribe(const Request& q) {
  char err[96] = "";
  cfg::Config c = b_->config();
  uint32_t epoch = 0;
  if (!parseSubscribe(q.body, c.hub_host, &c.hub_port, &epoch, err, sizeof err)) return error(400, err);
  // 같은 주소로 다시 구독이면 설정을 안 건드림 (NVS 쓰기 없음: 빨리 배우기 동안 약 60초마다 옴)
  const cfg::Config& old = b_->config();
  if (strcmp(old.hub_host, c.hub_host) != 0 || old.hub_port != c.hub_port) b_->applyConfig(c, true);
  const bool set = epoch != 0 && b_->onHubTime(epoch);
  JsonDocument doc;
  doc["ok"] = true;
  doc["time_set"] = set;
  doc["host"] = c.hub_host;
  doc["port"] = c.hub_port;
  return json(200, finish(doc, buf_, sizeof buf_));
}

Response Service::unsubscribe(const Request& q) {
  (void)q;
  cfg::Config c = b_->config();
  c.hub_host[0] = '\0';
  c.hub_port = 0;
  b_->applyConfig(c, true);
  JsonDocument doc;
  doc["ok"] = true;
  return json(200, finish(doc, buf_, sizeof buf_));
}

}  // namespace api
