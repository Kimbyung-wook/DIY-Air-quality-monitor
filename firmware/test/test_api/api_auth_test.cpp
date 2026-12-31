// 경로·토큰·잠금·페어링·본문 제한·응답 머리 (test_main.cpp에서 나눔, 리팩토링 4단계)
#include "api_fixture.h"

void test_routes_and_methods() {
  TEST_ASSERT_EQUAL(Route::Status, match("GET", "/api/status"));
  TEST_ASSERT_EQUAL(Route::MethodNotAllowed, match("POST", "/api/status"));
  TEST_ASSERT_EQUAL(Route::SettingsPost, match("POST", "/api/settings"));
  TEST_ASSERT_EQUAL(Route::Unsubscribe, match("DELETE", "/api/subscribe"));
  TEST_ASSERT_EQUAL(Route::CalibrateCo2, match("POST", "/api/calibrate/co2"));
  TEST_ASSERT_EQUAL(Route::NotFound, match("GET", "/api/statusx"));
  TEST_ASSERT_FALSE(needsAuth(Route::Status));
  TEST_ASSERT_FALSE(needsAuth(Route::SettingsGet));
  TEST_ASSERT_TRUE(needsAuth(Route::SettingsPost));
  TEST_ASSERT_TRUE(needsAuth(Route::Unsubscribe));
}

void test_token_compare() {
  TEST_ASSERT_TRUE(authorized(kTok, kTok));
  TEST_ASSERT_FALSE(authorized("0123456789abcdef0123456789abcdee", kTok));
  TEST_ASSERT_FALSE(authorized("0123456789abcdef", kTok));
  TEST_ASSERT_FALSE(authorized(nullptr, kTok));
  TEST_ASSERT_FALSE(authorized("", ""));  // 토큰이 아직 없으면 항상 거부
}

void test_protected_routes_need_token() {
  FakeBackend b;
  Service s(&b);
  TEST_ASSERT_EQUAL(401, s.handle(req("POST", "/api/settings", "{\"altitude_m\":100}")).status);
  TEST_ASSERT_EQUAL(401, s.handle(req("POST", "/api/settings", "{}", "wrong")).status);
  TEST_ASSERT_EQUAL(0, b.applied);
  TEST_ASSERT_EQUAL(401, s.handle(req("POST", "/api/calibrate/co2", "{\"ppm\":420}")).status);
  TEST_ASSERT_EQUAL(0, b.frc_ppm);
  TEST_ASSERT_EQUAL(404, s.handle(req("GET", "/nope")).status);
  TEST_ASSERT_EQUAL(405, s.handle(req("PUT", "/api/settings")).status);
}

// B11: 허브 연결 끔 → 허브(구독 주소)의 요청·구독·허브 연결은 503 hub_disabled, 다른 주소는 그대로
void test_hub_disabled_blocks_hub_requests() {
  FakeBackend b;
  Service s(&b);
  TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/subscribe", "{\"host\":\"192.168.0.10\",\"port\":39500}", kTok)).status);
  b.cfg_.ui.hub_enabled = false;
  Response r = s.handle(req("GET", "/api/status"));  // req()의 주소 = 192.168.0.10 = 구독 주소
  TEST_ASSERT_EQUAL(503, r.status);
  JsonDocument d;
  deserializeJson(d, r.body);
  TEST_ASSERT_EQUAL_STRING("hub_disabled", d["error"]);
  TEST_ASSERT_EQUAL(503, s.handle(req("POST", "/api/settings", "{\"hub_enabled\":true}", kTok)).status);
  TEST_ASSERT_FALSE(b.cfg_.ui.hub_enabled);  // 허브가 스스로 다시 켜지 못함
  Request q = req("GET", "/api/status");
  q.remote_ip = "192.168.0.20";  // 대시보드
  TEST_ASSERT_EQUAL(200, s.handle(q).status);
  q = req("POST", "/api/subscribe", "{\"host\":\"192.168.0.20\",\"port\":39500}", kTok);
  q.remote_ip = "192.168.0.20";
  TEST_ASSERT_EQUAL(503, s.handle(q).status);  // 구독은 누가 보내든 거부
  q = req("DELETE", "/api/subscribe", "", kTok);
  q.remote_ip = "192.168.0.20";
  TEST_ASSERT_EQUAL(503, s.handle(q).status);
  TEST_ASSERT_EQUAL_STRING("192.168.0.10", b.cfg_.hub_host);  // 구독 주소는 남김
  // 틀린 토큰으로 두드려도 잠금 카운트에 안 들어감 (토큰 검사 전에 거부)
  for (int i = 0; i < 20; ++i) TEST_ASSERT_EQUAL(503, s.handle(req("POST", "/api/settings", "{}", "wrong")).status);
  q = req("POST", "/api/settings", "{\"hub_enabled\":true}", kTok);
  q.remote_ip = "192.168.0.20";
  TEST_ASSERT_EQUAL(200, s.handle(q).status);  // 다른 주소에서 토큰으로 다시 켬
  TEST_ASSERT_EQUAL(200, s.handle(req("GET", "/api/status")).status);
}

// POST /api/control (0.4.2): 토큰 없음 401 → 금지 403 → 허용 200, 범위 밖 400, busy 409, 모르는 명령·키 400, GET 405
void test_control_auth_and_permission() {
  FakeBackend b;
  Service s(&b);
  const char* stop = "{\"cmd\":\"sen68_stop\",\"hold_s\":60}";
  TEST_ASSERT_EQUAL(401, s.handle(req("POST", "/api/control", stop)).status);
  TEST_ASSERT_EQUAL(401, s.handle(req("POST", "/api/control", stop, "wrong")).status);
  Response r = s.handle(req("POST", "/api/control", stop, kTok));
  TEST_ASSERT_EQUAL(403, r.status);
  TEST_ASSERT_NOT_NULL(strstr(r.body, "\"remote_disabled\""));
  TEST_ASSERT_EQUAL(0, b.control_calls);
  TEST_ASSERT_EQUAL(405, s.handle(req("GET", "/api/control")).status);
  b.cfg_.remote_mode = cfg::kRemoteAllow;  // 기기 메뉴에서 허용
  r = s.handle(req("POST", "/api/control", stop, kTok));
  TEST_ASSERT_EQUAL_MESSAGE(200, r.status, r.body);
  JsonDocument d;
  deserializeJson(d, r.body);
  TEST_ASSERT_TRUE(d["ok"].as<bool>());
  TEST_ASSERT_EQUAL_STRING("sen68_stop", d["cmd"]);
  TEST_ASSERT_EQUAL_STRING("sen68_stop", d["active"][0]);
  TEST_ASSERT_EQUAL(60, d["left_s"].as<int>());
  r = s.handle(req("POST", "/api/control", "{\"cmd\":\"brightness\",\"value\":30,\"hold_s\":120}", kTok));
  TEST_ASSERT_EQUAL(200, r.status);
  deserializeJson(d, r.body);
  TEST_ASSERT_EQUAL(2, d["active"].size());
  TEST_ASSERT_EQUAL(120, d["left_s"].as<int>());
  r = s.handle(req("POST", "/api/control", "{\"cmd\":\"release\"}", kTok));
  deserializeJson(d, r.body);
  TEST_ASSERT_EQUAL(0, d["active"].size());
  TEST_ASSERT_EQUAL(0, d["left_s"].as<int>());
  const char* bad[] = {"{\"cmd\":\"sen68_stop\",\"hold_s\":301}", "{\"cmd\":\"wifi_quiet\",\"hold_s\":21}",
                       "{\"cmd\":\"brightness\",\"value\":101}", "{\"cmd\":\"brightness\"}",
                       "{\"cmd\":\"scd41_frc\"}", "{\"cmd\":\"factory_reset\"}", "{\"cmd\":\"reboot\"}",
                       "{\"hold_s\":10}", "{\"cmd\":\"sen68_stop\",\"hold_s\":-1}",
                       "{\"cmd\":\"sen68_stop\",\"hold_s\":1.5}", "{\"cmd\":\"sen68_stop\",\"x\":1}", "[]"};
  for (const char* body : bad) TEST_ASSERT_EQUAL_MESSAGE(400, s.handle(req("POST", "/api/control", body, kTok)).status, body);
  b.control_busy = true;
  r = s.handle(req("POST", "/api/control", "{\"cmd\":\"sht45_heat\"}", kTok));
  TEST_ASSERT_EQUAL(409, r.status);
  TEST_ASSERT_NOT_NULL(strstr(r.body, "\"busy\""));
  // 금지로 다시 바꾸면 이 API만 403 (설정·구독은 그대로)
  b.cfg_.remote_mode = cfg::kRemoteDeny;
  TEST_ASSERT_EQUAL(403, s.handle(req("POST", "/api/control", stop, kTok)).status);
  TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/settings", "{\"altitude_m\":10}", kTok)).status);
  TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/subscribe", "{\"host\":\"192.168.0.10\",\"port\":39500}", kTok)).status);
  // /api/info "remote"
  b.cfg_.remote_mode = cfg::kRemoteAllow;
  deserializeJson(d, s.handle(req("GET", "/api/info")).body);
  TEST_ASSERT_TRUE(d["remote"].is<JsonObject>());
  TEST_ASSERT_TRUE(d["remote"]["active"].is<JsonArray>());
}

// 토큰 오답 60초에 5번 넘으면 60초 동안 429 (REQ-SEC-09, DEC-SEC-05)
void test_token_failures_lock_for_a_minute() {
  FakeBackend b;
  Service s(&b);
  auto at = [](Request r, uint32_t t) {
    r.now_ms = t;
    return r;
  };
  for (int i = 0; i < 5; ++i)
    TEST_ASSERT_EQUAL(401, s.handle(at(req("DELETE", "/api/subscribe", "", "wrong"), 1000 + i * 1000)).status);
  TEST_ASSERT_EQUAL(200, s.handle(at(req("DELETE", "/api/subscribe", "", kTok), 6000)).status);  // 5번까지는 괜찮음
  TEST_ASSERT_EQUAL(401, s.handle(at(req("DELETE", "/api/subscribe", "", "wrong"), 7000)).status);  // 6번째
  Response r = s.handle(at(req("DELETE", "/api/subscribe", "", kTok), 8000));  // 맞는 토큰도 막힘
  TEST_ASSERT_EQUAL(429, r.status);
  TEST_ASSERT_NOT_NULL(strstr(r.body, "\"retry_after_s\":59"));
  // 상태 줄 reason phrase + Retry-After 헤더 (본문 retry_after_s도 유지)
  TEST_ASSERT_EQUAL_UINT32(59, r.retry_after_s);
  char head[160];
  const size_t blen = strlen(r.body);
  TEST_ASSERT_TRUE(buildResponseHead(r, blen, head, sizeof head) > 0);
  TEST_ASSERT_EQUAL(0, strncmp(head, "HTTP/1.1 429 Too Many Requests\r\n", 32));
  TEST_ASSERT_NOT_NULL(strstr(head, "\r\nRetry-After: 59\r\n"));
  char cl[40];
  snprintf(cl, sizeof cl, "\r\nContent-Length: %u\r\n", static_cast<unsigned>(blen));
  TEST_ASSERT_NOT_NULL(strstr(head, cl));
  TEST_ASSERT_NOT_NULL(strstr(head, "\r\n\r\n"));
  TEST_ASSERT_EQUAL(200, s.handle(at(req("GET", "/api/status"), 9000)).status);  // 조회는 그대로
  TEST_ASSERT_EQUAL(429, s.handle(at(req("DELETE", "/api/subscribe", "", kTok), 66999)).status);
  TEST_ASSERT_EQUAL(200, s.handle(at(req("DELETE", "/api/subscribe", "", kTok), 67000)).status);  // 1분 뒤 풀림
}

// 허브 연결 (REQ-SEC-11·12, DEC-SEC-06): 창이 열려 있을 때만 한 번 토큰, 닫혀 있으면 403 + 오답 제한
void test_pair_only_while_window_open_and_once() {
  FakeBackend b;
  Service s(&b);
  Request q = req("POST", "/api/pair");
  q.now_ms = 1000;
  TEST_ASSERT_EQUAL(403, s.handle(q).status);  // 창 닫힘
  TEST_ASSERT_EQUAL(0, b.paired);
  TEST_ASSERT_EQUAL(405, s.handle(req("GET", "/api/pair")).status);
  TEST_ASSERT_FALSE(needsAuth(Route::Pair));

  s.pairing().open(2000);
  q.now_ms = 3000;
  Response r = s.handle(q);
  TEST_ASSERT_EQUAL(200, r.status);
  JsonDocument d;
  TEST_ASSERT_FALSE(deserializeJson(d, r.body));
  TEST_ASSERT_EQUAL_STRING(kTok, d["token"]);
  TEST_ASSERT_EQUAL(1, b.paired);
  TEST_ASSERT_EQUAL_STRING("192.168.0.10", b.paired_by);
  TEST_ASSERT_FALSE(s.pairing().isOpen(3000));     // 한 번 주면 바로 닫힘
  TEST_ASSERT_TRUE(s.pairing().recentlyPaired(3000));
  q.now_ms = 3500;
  r = s.handle(q);
  TEST_ASSERT_EQUAL(403, r.status);                // 두 번째는 거부
  TEST_ASSERT_NULL(strstr(r.body, kTok));

  s.pairing().open(10000);                         // 2분 지나면 닫힘
  q.now_ms = 10000 + net::PairWindow::kOpenMs;
  TEST_ASSERT_EQUAL(403, s.handle(q).status);
  TEST_ASSERT_EQUAL(1, b.paired);
}

void test_pair_without_token_or_when_locked() {
  FakeBackend b;
  b.cfg_.token[0] = '\0';  // Wi-Fi 설정 전: 줄 토큰 없음
  Service s(&b);
  s.pairing().open(0);
  Request q = req("POST", "/api/pair");
  q.now_ms = 100;
  TEST_ASSERT_EQUAL(403, s.handle(q).status);

  // 닫힌 창에 6번 → 잠김. 그 뒤로는 창이 열려 있어도 429, 다른 🔒 요청도 429
  FakeBackend b2;
  Service s2(&b2);
  for (int i = 0; i < 6; ++i) {
    q.now_ms = 1000 + static_cast<uint32_t>(i) * 100;
    TEST_ASSERT_EQUAL(403, s2.handle(q).status);
  }
  s2.pairing().open(2000);
  q.now_ms = 2000;
  TEST_ASSERT_EQUAL(429, s2.handle(q).status);
  TEST_ASSERT_TRUE(s2.pairing().isOpen(2000));  // 잠긴 동안에는 창을 쓰지 않음
  Request d = req("DELETE", "/api/subscribe", "", kTok);
  d.now_ms = 2000;
  TEST_ASSERT_EQUAL(429, s2.handle(d).status);
  q.now_ms = 1600 + api::AuthLimiter::kLockMs;  // 1분 뒤 풀림
  TEST_ASSERT_EQUAL(200, s2.handle(q).status);
}

void test_token_failures_spread_out_do_not_lock() {
  FakeBackend b;
  Service s(&b);
  for (int i = 0; i < 20; ++i) {  // 15초마다 1번 = 60초에 4번
    Request q = req("DELETE", "/api/subscribe", "", "wrong");
    q.now_ms = static_cast<uint32_t>(i) * 15000u;
    TEST_ASSERT_EQUAL(401, s.handle(q).status);
  }
  Request ok = req("DELETE", "/api/subscribe", "", kTok);
  ok.now_ms = 300000;
  TEST_ASSERT_EQUAL(200, s.handle(ok).status);
}

// 본문 크기 제한 (D6): kMaxBody(2048 B)까지는 읽고, 넘으면 토큰 확인·JSON 읽기 전에 413
void test_body_too_large_413() {
  FakeBackend b;
  Service s(&b);
  // 정확히 kMaxBody 바이트: {"altitude_m":120,"x":"aaa…"} 형태 → 크기는 통과, 모르는 키 x로 400
  std::string ok_body = "{\"altitude_m\":120,\"x\":\"";
  ok_body.append(Service::kMaxBody - ok_body.size() - 2, 'a');
  ok_body += "\"}";
  TEST_ASSERT_EQUAL(Service::kMaxBody, ok_body.size());
  Response r = s.handle(req("POST", "/api/settings", ok_body.c_str(), kTok));
  TEST_ASSERT_EQUAL(400, r.status);
  TEST_ASSERT_NOT_NULL(strstr(r.body, "모르는 키 x"));

  // 한 바이트 넘으면 413 (형식은 다른 오류와 같은 {"error": "..."})
  std::string big = ok_body;
  big.insert(big.size() - 2, "a");
  TEST_ASSERT_EQUAL(Service::kMaxBody + 1, big.size());
  r = s.handle(req("POST", "/api/settings", big.c_str(), kTok));
  TEST_ASSERT_EQUAL(413, r.status);
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, r.body) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL_STRING("본문이 너무 김", d["error"]);
  TEST_ASSERT_EQUAL(0, b.applied);

  // 토큰 없이 보낸 큰 본문도 413 (토큰 오답으로 세지 않음), 다른 POST 경로도 같음
  TEST_ASSERT_EQUAL(413, s.handle(req("POST", "/api/settings", big.c_str())).status);
  TEST_ASSERT_EQUAL(413, s.handle(req("POST", "/api/calibrate/co2", big.c_str(), kTok)).status);
  TEST_ASSERT_EQUAL(413, s.handle(req("POST", "/api/subscribe", big.c_str(), kTok)).status);
  TEST_ASSERT_EQUAL(0, b.frc_ppm);
  for (int i = 0; i < 10; ++i) s.handle(req("POST", "/api/settings", big.c_str(), "wrong"));
  TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/settings", "{\"altitude_m\":100}", kTok)).status);  // 잠기지 않음
  // 경로가 없으면 크기보다 404·405가 먼저
  TEST_ASSERT_EQUAL(404, s.handle(req("POST", "/nope", big.c_str())).status);
  TEST_ASSERT_EQUAL(405, s.handle(req("PUT", "/api/settings", big.c_str())).status);
}

// JSON 중첩 제한 (D6): 4단계(thresholds.co2.warn[])까지는 정상, 더 깊으면 400 "JSON 객체가 아님"
void test_deep_nesting_400() {
  FakeBackend b;
  Service s(&b);
  TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/settings",
                                      "{\"thresholds\":{\"co2\":{\"warn\":[900],\"danger\":[1500]}}}", kTok))
                             .status);
  TEST_ASSERT_EQUAL(1, b.applied);
  const char* deep[] = {
      "{\"thresholds\":{\"co2\":{\"warn\":[[900]]}}}",  // 5단계
      "{\"a\":{\"b\":{\"c\":{\"d\":{}}}}}",
      "{\"x\":[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]]]]]]]]]]]]]]]}",
  };
  for (const char* body : deep) {
    const Response r = s.handle(req("POST", "/api/settings", body, kTok));
    TEST_ASSERT_EQUAL_MESSAGE(400, r.status, body);
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(r.body, "JSON 객체가 아님"), body);
  }
  TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/subscribe", "{\"host\":{\"a\":{\"b\":{\"c\":{}}}}}", kTok)).status);
  TEST_ASSERT_EQUAL(1, b.applied);
}

// reason phrase·응답 머리 (DES-NET-03): 잠기지 않은 응답에는 Retry-After 없음, 버퍼가 작으면 0
void test_reason_phrase_and_head() {
  TEST_ASSERT_EQUAL_STRING("Too Many Requests", reasonPhrase(429));
  TEST_ASSERT_EQUAL_STRING("Unauthorized", reasonPhrase(401));
  TEST_ASSERT_EQUAL_STRING("Accepted", reasonPhrase(202));  // FRC 시작 (0.3.2: 모든 응답 머리를 직접 만듦)
  TEST_ASSERT_EQUAL_STRING("", reasonPhrase(299));
  Response ok;
  char head[160];
  TEST_ASSERT_TRUE(buildResponseHead(ok, 2, head, sizeof head) > 0);
  TEST_ASSERT_EQUAL(0, strncmp(head, "HTTP/1.1 200 OK\r\n", 17));
  TEST_ASSERT_NULL(strstr(head, "Retry-After"));
  char tiny[20];
  TEST_ASSERT_EQUAL(0, buildResponseHead(ok, 2, tiny, sizeof tiny));
}
