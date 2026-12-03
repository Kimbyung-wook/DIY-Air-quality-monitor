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
  }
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
                        "temp_c", "rh", "wifi_rssi", "status", "uptime_s"};
  JsonObject o = d.as<JsonObject>();
  TEST_ASSERT_EQUAL(14, o.size());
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

// 허브 시각 (DEC-47): subscribe 본문 "time"(epoch 초, 선택)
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
  TEST_ASSERT_EQUAL(0, b.frc_ppm);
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
  RUN_TEST(test_calibrate_co2);
  RUN_TEST(test_push_json);
  return UNITY_END();
}
