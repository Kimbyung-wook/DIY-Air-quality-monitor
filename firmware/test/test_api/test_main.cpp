// HTTP API: 경로, 토큰, JSON 스키마, 설정 검사 (native): pio test -e native -f test_api
#include <unity.h>

#include <ArduinoJson.h>
#include <cmath>
#include <cstring>

#include "api.h"

using namespace api;

void setUp() {}
void tearDown() {}

namespace {

const char* kTok = "0123456789abcdef0123456789abcdef";

class FakeBackend : public Backend {
 public:
  FakeBackend() { strcpy(cfg_.token, kTok); }
  void snapshot(ui::Snapshot* s) override {
    s->pm1 = 3.2f; s->pm25 = 5.1f; s->pm4 = 6.0f; s->pm10 = 6.8f;
    s->voc_index = 102; s->nox_index = 1; s->hcho_ppb = 12.5f;
    s->co2_ppm = 612; s->co_ppm = NAN; s->temp_c = 23.414f; s->rh = 42.3f;
    s->wifi_connected = true; s->wifi_rssi = -58; s->uptime_s = 12345;
    s->sensors[ui::kSen68] = ui::SensorState::Ok;
    s->sensors[ui::kScd41] = ui::SensorState::Ok;
    s->sensors[ui::kSht45] = ui::SensorState::Ok;
    s->sensors[ui::kZe07] = ui::SensorState::Error;
    s->v5 = 4.97f; s->v5_min = 4.81f;
    s->fw_version = "1.0";
    s->scd41_variant = "SCD41";
  }
  void info(InfoExtra* x) override {
    x->reset_reason = "brownout";
    x->boot_count = 3;
    x->brownout_count = 1;
    x->frc_status = "done";
    x->frc_correction_ppm = -12;
    x->device_id = "1a2b";
    x->hostname = "aqmon-1a2b";
    x->fan_clean = fan;
    x->link[0].ok = 7;
    x->link[1].crc = 2;
    x->i2c_recoveries = 1;
    x->ze07_bad_frames = 9;
  }
  FanCleanInfo fan;
  const cfg::Config& config() override { return cfg_; }
  void applyConfig(const cfg::Config& c, bool flush) override {
    cfg_ = c;
    ++applied;
    last_flush = flush;
  }
  FrcStart runFrc(int ppm) override {
    frc_ppm = ppm;
    return frc;
  }
  void onStatusPolled(const char* ip) override { strcpy(polled_by, ip); }
  bool onHubTime(uint32_t e) override {
    hub_time = e;
    return true;
  }
  uint32_t hub_time = 0;
  void onPaired(const char* ip) override {
    ++paired;
    strcpy(paired_by, ip);
  }
  int paired = 0;
  char paired_by[16] = "";

  cfg::Config cfg_;
  int applied = 0, frc_ppm = 0;
  bool last_flush = false;
  FrcStart frc = FrcStart::Accepted;
  char polled_by[16] = "";
};

Request req(const char* m, const char* p, const char* body = "", const char* tok = nullptr) {
  Request r;
  r.method = m;
  r.path = p;
  r.body = body;
  r.token = tok;
  r.remote_ip = "192.168.0.10";
  return r;
}

}  // namespace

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

void test_status_json_matches_schema() {
  FakeBackend b;
  Service s(&b);
  const Response r = s.handle(req("GET", "/api/status"));
  TEST_ASSERT_EQUAL(200, r.status);
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, r.body) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL_FLOAT(5.1f, d["pm25"].as<float>());
  TEST_ASSERT_EQUAL(612, d["co2_ppm"].as<int>());
  TEST_ASSERT_TRUE(d["co2_ppm"].is<int>());
  TEST_ASSERT_TRUE(d["co_ppm"].isNull());  // NaN → null
  TEST_ASSERT_EQUAL_FLOAT(23.41f, d["temp_c"].as<float>());
  TEST_ASSERT_EQUAL(-58, d["wifi_rssi"].as<int>());
  TEST_ASSERT_EQUAL_STRING("ok", d["status"]["sen68"]);
  TEST_ASSERT_EQUAL_STRING("error", d["status"]["ze07"]);
  TEST_ASSERT_EQUAL(12345, d["uptime_s"].as<int>());
  const char* keys[] = {"pm1", "pm25", "pm4", "pm10", "voc_index", "nox_index", "hcho_ppb", "co2_ppm", "co_ppm",
                        "temp_c", "rh", "wifi_rssi", "status", "uptime_s", "hub_registered", "time_synced"};
  JsonObject o = d.as<JsonObject>();
  TEST_ASSERT_EQUAL(16, o.size());
  // 드라이버 다시 구독 판단용 (REQ-ST-18): 구독 주소가 없으면 false
  TEST_ASSERT_TRUE(d["hub_registered"].is<bool>());
  TEST_ASSERT_FALSE(d["hub_registered"].as<bool>());
  TEST_ASSERT_FALSE(d["time_synced"].as<bool>());
  for (const char* k : keys) {
    bool found = false;
    for (JsonPair kv : o) found |= strcmp(kv.key().c_str(), k) == 0;
    TEST_ASSERT_TRUE_MESSAGE(found, k);
  }
  TEST_ASSERT_EQUAL_STRING("192.168.0.10", b.polled_by);
  TEST_ASSERT_NULL(strstr(r.body, "NaN"));
}

void test_info_has_supply_and_reset_reason() {
  FakeBackend b;
  Service s(&b);
  const Response r = s.handle(req("GET", "/api/info"));
  JsonDocument d;
  deserializeJson(d, r.body);
  TEST_ASSERT_EQUAL_FLOAT(4.97f, d["supply"]["v5"].as<float>());
  TEST_ASSERT_EQUAL_FLOAT(4.81f, d["supply"]["v5_min"].as<float>());
  TEST_ASSERT_TRUE(d["supply"]["v3v3_sensor"].isNull());
  TEST_ASSERT_EQUAL_STRING("brownout", d["reset_reason"]);
  TEST_ASSERT_EQUAL_STRING("1a2b", d["device_id"]);
  TEST_ASSERT_EQUAL_STRING("aqmon-1a2b", d["hostname"]);
  TEST_ASSERT_EQUAL_STRING("SCD41", d["scd41_variant"]);
  TEST_ASSERT_TRUE(d["epoch"].isNull());
  TEST_ASSERT_EQUAL_STRING("done", d["frc"]["status"]);
  TEST_ASSERT_EQUAL(-12, d["frc"]["correction_ppm"].as<int>());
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

void test_settings_partial_update() {
  FakeBackend b;
  Service s(&b);
  const Response r = s.handle(req("POST", "/api/settings",
                                  "{\"altitude_m\":120,\"always_on\":true,\"sen68_temp_offset_c\":-1.25,"
                                  "\"thresholds\":{\"co2\":{\"warn\":[900],\"danger\":[1500]},"
                                  "\"pm25\":{\"cond\":\"out\",\"warn\":[5,50],\"danger\":[0,75]}}}",
                                  kTok));
  TEST_ASSERT_EQUAL(200, r.status);
  TEST_ASSERT_EQUAL(1, b.applied);
  TEST_ASSERT_EQUAL(120, b.cfg_.ui.altitude_m);
  TEST_ASSERT_TRUE(b.cfg_.ui.always_on);
  TEST_ASSERT_EQUAL_FLOAT(-1.25f, b.cfg_.sen68_temp_offset_c);
  TEST_ASSERT_EQUAL_FLOAT(900, b.cfg_.ui.thr[ui::kCo2].warn[0]);
  TEST_ASSERT_EQUAL(ui::Cond::Out, b.cfg_.ui.thr[ui::kPm25].cond);
  TEST_ASSERT_EQUAL(30, b.cfg_.ui.screen_timeout_s);  // 안 보낸 키는 그대로
  JsonDocument d;
  deserializeJson(d, r.body);
  TEST_ASSERT_EQUAL(900, d["thresholds"]["co2"]["warn"][0].as<int>());
  TEST_ASSERT_EQUAL_STRING("out", d["thresholds"]["pm25"]["cond"]);
  TEST_ASSERT_EQUAL(2, d["thresholds"]["temp"]["warn"].size());
  TEST_ASSERT_NULL(strstr(r.body, kTok));  // 토큰은 내보내지 않음
}

void test_settings_reject_is_atomic() {
  FakeBackend b;
  Service s(&b);
  const char* bad[] = {
      "{\"altitude_m\":120,\"brightness_pct\":55}",       // 10 단위 아님
      "{\"screen_timeout_s\":\"30\"}",                    // 문자열
      "{\"nope\":1}",                                     // 모르는 키
      "{\"thresholds\":{\"co2\":{\"warn\":[2500]}}}",     // 위험(2000)보다 경고가 큼
      "{\"thresholds\":{\"co2\":{\"cond\":\"in\"}}}",     // 조건만 바꾸고 값 없음
      "{\"thresholds\":{\"xyz\":{}}}",
      "{\"thresholds\":{\"temp\":{\"warn\":[18]}}}",      // 범위 조건인데 값 1개
      "[1,2]",
      "not json",
  };
  for (const char* body : bad) {
    const Response r = s.handle(req("POST", "/api/settings", body, kTok));
    TEST_ASSERT_EQUAL_MESSAGE(400, r.status, body);
  }
  TEST_ASSERT_EQUAL(0, b.applied);
  TEST_ASSERT_EQUAL(0, b.cfg_.ui.altitude_m);
}

void test_subscribe_and_unsubscribe_flush_immediately() {
  FakeBackend b;
  Service s(&b);
  TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/subscribe", "{\"host\":\"hub\",\"port\":39500}", kTok)).status);
  TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/subscribe", "{\"host\":\"192.168.0.10\",\"port\":0}", kTok)).status);
  TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/subscribe", "{\"host\":\"192.168.0.10\",\"port\":39500}", kTok)).status);
  TEST_ASSERT_EQUAL_STRING("192.168.0.10", b.cfg_.hub_host);
  TEST_ASSERT_EQUAL(39500, b.cfg_.hub_port);
  TEST_ASSERT_TRUE(b.last_flush);
  TEST_ASSERT_EQUAL(200, s.handle(req("DELETE", "/api/subscribe", "", kTok)).status);
  TEST_ASSERT_EQUAL_STRING("", b.cfg_.hub_host);
  TEST_ASSERT_EQUAL(0, b.cfg_.hub_port);
}

// 허브 시각 (DEC-NET-02): subscribe 본문 "time"(epoch 초, 선택)
void test_subscribe_carries_hub_time() {
  FakeBackend b;
  Service s(&b);
  Response r = s.handle(req("POST", "/api/subscribe", "{\"host\":\"192.168.0.10\",\"port\":39500}", kTok));
  TEST_ASSERT_EQUAL(200, r.status);
  TEST_ASSERT_EQUAL(0u, b.hub_time);  // 없으면 안 건드림
  TEST_ASSERT_NOT_NULL(strstr(r.body, "\"time_set\":false"));
  r = s.handle(req("POST", "/api/subscribe", "{\"host\":\"192.168.0.10\",\"port\":39500,\"time\":1796256000}", kTok));
  TEST_ASSERT_EQUAL(200, r.status);
  TEST_ASSERT_EQUAL(1796256000u, b.hub_time);
  TEST_ASSERT_NOT_NULL(strstr(r.body, "\"time_set\":true"));
  b.hub_time = 0;
  TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/subscribe", "{\"host\":\"192.168.0.10\",\"port\":39500,\"time\":12345}", kTok)).status);
  TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/subscribe", "{\"host\":\"192.168.0.10\",\"port\":39500,\"time\":\"now\"}", kTok)).status);
  TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/subscribe", "{\"host\":\"192.168.0.10\",\"port\":39500,\"time\":-5}", kTok)).status);
  TEST_ASSERT_EQUAL(0u, b.hub_time);
}

void test_calibrate_co2() {
  FakeBackend b;
  Service s(&b);
  TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/calibrate/co2", "{\"ppm\":300}", kTok)).status);
  // 하한 경계: 399 거부 (오류 문구는 범위 상수에서), 2001 거부
  Response e = s.handle(req("POST", "/api/calibrate/co2", "{\"ppm\":399}", kTok));
  TEST_ASSERT_EQUAL(400, e.status);
  TEST_ASSERT_NOT_NULL(strstr(e.body, "400~2000"));
  TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/calibrate/co2", "{\"ppm\":2001}", kTok)).status);
  TEST_ASSERT_EQUAL(0, b.frc_ppm);
  TEST_ASSERT_EQUAL(202, s.handle(req("POST", "/api/calibrate/co2", "{\"ppm\":400}", kTok)).status);
  TEST_ASSERT_EQUAL(400, b.frc_ppm);
  Response r = s.handle(req("POST", "/api/calibrate/co2", "{\"ppm\":420}", kTok));
  TEST_ASSERT_EQUAL(202, r.status);
  TEST_ASSERT_EQUAL(420, b.frc_ppm);
  TEST_ASSERT_NOT_NULL(strstr(r.body, "\"status\":\"running\""));
  b.frc = FrcStart::TooSoon;
  TEST_ASSERT_EQUAL(409, s.handle(req("POST", "/api/calibrate/co2", "{\"ppm\":420}", kTok)).status);
  b.frc = FrcStart::NotRunning;
  TEST_ASSERT_EQUAL(409, s.handle(req("POST", "/api/calibrate/co2", "{\"ppm\":420}", kTok)).status);
}

void test_push_json() {
  char buf[96];
  TEST_ASSERT_TRUE(buildPush("sensor_error", "scd41", 12345, buf, sizeof buf) > 0);
  TEST_ASSERT_EQUAL_STRING("{\"event\":\"sensor_error\",\"value\":\"scd41\",\"ts\":12345}", buf);
  char tiny[8];
  TEST_ASSERT_EQUAL(0, buildPush("sensor_error", "scd41", 1, tiny, sizeof tiny));
}

// 취침·시간대·세정 주기 설정 (REQ-NET-10, DES-NET-03)
void test_settings_sleep_tz_fan_clean() {
  FakeBackend b;
  Service s(&b);
  Response r = s.handle(req("POST", "/api/settings",
                            "{\"sleep_enabled\":true,\"sleep_start\":\"22:30\",\"sleep_end\":\"06:50\","
                            "\"sleep_brightness_pct\":15,\"tz_offset_min\":-300,\"fan_clean_days\":14}",
                            kTok));
  TEST_ASSERT_EQUAL(200, r.status);
  TEST_ASSERT_TRUE(b.cfg_.ui.sleep_enabled);
  TEST_ASSERT_EQUAL(22 * 60 + 30, b.cfg_.ui.sleep_start_min);
  TEST_ASSERT_EQUAL(6 * 60 + 50, b.cfg_.ui.sleep_end_min);
  TEST_ASSERT_EQUAL(15, b.cfg_.ui.sleep_brightness_pct);
  TEST_ASSERT_EQUAL(-300, b.cfg_.tz_offset_min);
  TEST_ASSERT_EQUAL(14, b.cfg_.fan_clean_days);
  JsonDocument d;
  deserializeJson(d, s.handle(req("GET", "/api/settings")).body);
  TEST_ASSERT_EQUAL_STRING("22:30", d["sleep_start"]);
  TEST_ASSERT_EQUAL_STRING("06:50", d["sleep_end"]);
  TEST_ASSERT_EQUAL(-300, d["tz_offset_min"].as<int>());
  TEST_ASSERT_EQUAL(14, d["fan_clean_days"].as<int>());
  TEST_ASSERT_TRUE(d["sleep_enabled"].as<bool>());
  // 하나라도 틀리면 아무것도 안 바꿈
  const char* bad[] = {"{\"sleep_start\":\"22:35\"}", "{\"sleep_end\":\"24:00\"}", "{\"sleep_start\":2230}",
                       "{\"sleep_brightness_pct\":3}", "{\"tz_offset_min\":541}", "{\"fan_clean_days\":31}",
                       "{\"sleep_enabled\":1}", "{\"sleep_start\":\"7:00\"}"};
  for (const char* body : bad) TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/settings", body, kTok)).status);
  TEST_ASSERT_EQUAL(22 * 60 + 30, b.cfg_.ui.sleep_start_min);
  TEST_ASSERT_EQUAL(14, b.cfg_.fan_clean_days);
}

// 메인 화면 구성 (REQ-UI-41, DEC-UI-32)
void test_settings_main_layout() {
  FakeBackend b;
  Service s(&b);
  JsonDocument d;
  deserializeJson(d, s.handle(req("GET", "/api/settings")).body);
  TEST_ASSERT_EQUAL_STRING("all", d["main_layout"]);
  TEST_ASSERT_EQUAL_STRING("co2", d["main_rows"][0]);
  TEST_ASSERT_EQUAL_STRING("hcho", d["main_rows"][3]);
  Response r = s.handle(req("POST", "/api/settings",
                            "{\"main_layout\":\"select\",\"main_rows\":[\"pm1\",\"co\",\"co\",\"nox\"]}", kTok));
  TEST_ASSERT_EQUAL(200, r.status);
  TEST_ASSERT_EQUAL(ui::kLayoutSelect, b.cfg_.ui.main_layout);
  TEST_ASSERT_EQUAL(ui::kPm1, b.cfg_.ui.main_rows[0]);
  TEST_ASSERT_EQUAL(ui::kCo, b.cfg_.ui.main_rows[2]);
  TEST_ASSERT_EQUAL(ui::kNox, b.cfg_.ui.main_rows[3]);
  const char* bad[] = {"{\"main_layout\":\"grid\"}", "{\"main_layout\":1}",
                       "{\"main_rows\":[\"co2\",\"pm25\",\"voc\"]}",
                       "{\"main_rows\":[\"temp\",\"pm25\",\"voc\",\"hcho\"]}",
                       "{\"main_rows\":[\"co2\",\"pm25\",\"voc\",3]}"};
  for (const char* body : bad) TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/settings", body, kTok)).status);
  TEST_ASSERT_EQUAL(ui::kPm1, b.cfg_.ui.main_rows[0]);
}

// fan_clean·센서 통신 통계 (REQ-NET-09, REQ-SEN-16)
void test_info_fan_clean_and_link_stats() {
  FakeBackend b;
  Service s(&b);
  JsonDocument d;
  deserializeJson(d, s.handle(req("GET", "/api/info")).body);
  TEST_ASSERT_TRUE(d["fan_clean"]["last_epoch"].isNull());  // 기록 없음
  TEST_ASSERT_EQUAL(0, d["fan_clean"]["since_s"].as<int>());
  TEST_ASSERT_EQUAL(7, d["fan_clean"]["days"].as<int>());
  TEST_ASSERT_FALSE(d["fan_clean"]["running"].as<bool>());
  TEST_ASSERT_EQUAL(7, d["link"]["sen68"]["ok"].as<int>());
  TEST_ASSERT_EQUAL(2, d["link"]["scd41"]["crc"].as<int>());
  TEST_ASSERT_EQUAL(1, d["link"]["i2c_recoveries"].as<int>());
  TEST_ASSERT_EQUAL(9, d["link"]["ze07_bad_frames"].as<int>());
  b.fan.since_s = 3600;  // 허브 시각 전 세정 → 시각 모름
  deserializeJson(d, s.handle(req("GET", "/api/info")).body);
  TEST_ASSERT_TRUE(d["fan_clean"]["last_epoch"].isNull());
  TEST_ASSERT_EQUAL(3600, d["fan_clean"]["since_s"].as<int>());
  b.fan.last_epoch = 1796256000u;
  deserializeJson(d, s.handle(req("GET", "/api/info")).body);
  TEST_ASSERT_EQUAL_UINT32(1796256000u, d["fan_clean"]["last_epoch"].as<uint32_t>());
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

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_routes_and_methods);
  RUN_TEST(test_token_compare);
  RUN_TEST(test_status_json_matches_schema);
  RUN_TEST(test_info_has_supply_and_reset_reason);
  RUN_TEST(test_protected_routes_need_token);
  RUN_TEST(test_settings_partial_update);
  RUN_TEST(test_settings_reject_is_atomic);
  RUN_TEST(test_subscribe_and_unsubscribe_flush_immediately);
  RUN_TEST(test_subscribe_carries_hub_time);
  RUN_TEST(test_settings_sleep_tz_fan_clean);
  RUN_TEST(test_settings_main_layout);
  RUN_TEST(test_info_fan_clean_and_link_stats);
  RUN_TEST(test_token_failures_lock_for_a_minute);
  RUN_TEST(test_token_failures_spread_out_do_not_lock);
  RUN_TEST(test_pair_only_while_window_open_and_once);
  RUN_TEST(test_pair_without_token_or_when_locked);
  RUN_TEST(test_calibrate_co2);
  RUN_TEST(test_push_json);
  return UNITY_END();
}
