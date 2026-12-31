// HTTP API: 경로, 토큰, JSON 스키마, 설정 검사 (native): pio test -e native -f test_api
#include <unity.h>

#include <ArduinoJson.h>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "api.h"
#include "readings_bridge.h"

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
    s->temp_source = temp_source;
    s->wifi_connected = true; s->wifi_rssi = -58; s->uptime_s = 12345;
    s->sensors[ui::kSen68] = ui::SensorState::Ok;
    s->sensors[ui::kScd41] = ui::SensorState::Ok;
    s->sensors[ui::kSht45] = ui::SensorState::Ok;
    s->sensors[ui::kZe07] = ui::SensorState::Error;
    s->v5 = 4.97f; s->v5_min = 4.81f;
    s->fw_version = "1.0";
    strcpy(s->scd41_variant, "SCD41");
    s->free_heap = 61000; s->free_heap_min_24h = 48500; s->free_heap_max_24h = 70200;
  }
  void info(InfoExtra* x) override {
    x->reset_reason = "brownout";
    x->ota_slot = "app1";
    x->ota_pending = true;
    x->ota_previous = "0.4.1-b130";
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
    x->free_heap_min_boot = 9000;
    x->heap_max_block = 11000;
    x->hist_iram_bytes = 69120;
    x->http_ok = 120;
    x->http_fail = 3;
    x->push_ok = 7;
    x->push_fail = 1;
  }
  FanCleanInfo fan;
  ui::TempSource temp_source = ui::TempSource::Sht45;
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
  bool want_time = false;  // 시계 밀림 빨리 배우기
  bool wantHubTime(const char* ip) override { return want_time && strcmp(ip, cfg_.hub_host) == 0; }
  bool onHubTime(uint32_t e) override {
    hub_time = e;
    return true;
  }
  uint32_t hub_time = 0;
  bool i2cLog(bool has, uint32_t since, uint32_t now_ms, I2cLogPage* p) override {
    log_has = has;
    log_since = since;
    p->now_ms = now_ms;
    p->cap = 512;
    p->first = 10;
    p->end = 13;
    p->from = 10;
    p->n = 3;
    p->ev[0] = {1000, I2cLogKind::Scan, 7, 3};
    p->ev[1] = {1200, I2cLogKind::Err, 2, 1};
    p->ev[2] = {1500, I2cLogKind::Status, 0, (1ul << 21) | 0x10};
    return true;
  }
  bool log_has = false;
  uint32_t log_since = 0;
  // 원격 제어 (0.4.2): 규칙은 실제 remote::plan·Controller, 하드웨어 대신 busy 흉내
  ControlResult control(const remote::Request& r, uint32_t now_ms, ControlReply* out) override {
    ++control_calls;
    remote::Effect e;
    if (remote::plan(r, rc.activeMask(), &e) != remote::Check::Ok) return ControlResult::BadValue;
    if (control_busy) {
      out->reason = "sensor_action_running";
      return ControlResult::Busy;
    }
    rc.commit(e, now_ms);
    out->active = rc.activeMask();
    out->left_s = rc.leftS(now_ms);
    return ControlResult::Ok;
  }
  remote::Controller rc;
  bool control_busy = false;
  int control_calls = 0;
  bool voltage(bool has, uint32_t since, uint32_t now_ms, VoltagePage* p) override {
    volt_has = has;
    volt_since = since;
    p->boot_count = 71;
    p->now_ms = now_ms;
    p->cap = 160;
    p->first = 10;
    p->from = 10;
    p->end = 12;
    p->n = 2;
    p->pt[0] = {11000, {{4704, 4650, 4720}, {3301, 3298, 3305}}};
    p->pt[1] = {12001, {{4703, 4699, 4710}, {0, 0, 0}}};
    return true;
  }
  bool voltageRaw(uint32_t since, uint32_t now_ms, VoltageRawPage* p) override {
    volt_raw = since;
    p->boot_count = 71;
    p->now_ms = now_ms;
    p->from = since;
    p->end = since + 2;
    p->ms0 = 9000;
    p->n = 2;
    p->pt[0] = {100, {4704, 3301}};
    p->pt[1] = {131, {4650, 0}};
    return true;
  }
  uint32_t volt_raw = 0;
  bool volt_has = false;
  uint32_t volt_since = 0;
  bool evLog(bool has, uint32_t from, EvLogPage* p) override {
    ev_has = has;
    ev_from = from;
    p->state = "paused";
    p->session = 3;
    p->first = 5;
    p->end = 9;
    p->alive_epoch = 1800000000u;
    p->alive_uptime_s = 600;
    p->alive_boot = 42;
    p->n = 2;
    p->rec[0] = {5, 1000, 1800000001u, 3, 2000, 42, 2, 3, 7, "err"};
    p->rec[1] = {6, 3000, 0, 0, 3000, 42, 1, 3, 0, "log_start"};
    return true;
  }
  bool ev_has = false;
  uint32_t ev_from = 0;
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
                        "temp_c", "rh", "temp_source", "wifi_rssi", "status", "ignored", "warmup_s", "learning", "uptime_s",
                        "hub_registered", "time_synced", "time_estimated"};
  JsonObject o = d.as<JsonObject>();
  TEST_ASSERT_EQUAL(21, o.size());
  TEST_ASSERT_EQUAL(0, d["ignored"].as<JsonArray>().size());
  TEST_ASSERT_EQUAL(0, d["warmup_s"].as<JsonObject>().size());  // 예열 없으면 빈 객체·빈 배열
  TEST_ASSERT_EQUAL(0, d["learning"].as<JsonArray>().size());
  TEST_ASSERT_EQUAL_STRING("sht45", d["temp_source"]);
  // 드라이버 다시 구독 판단용 (REQ-ST-18): 구독 주소가 없으면 false
  TEST_ASSERT_TRUE(d["hub_registered"].is<bool>());
  TEST_ASSERT_FALSE(d["hub_registered"].as<bool>());
  TEST_ASSERT_FALSE(d["time_synced"].as<bool>());
  TEST_ASSERT_FALSE(d["time_estimated"].as<bool>());
  for (const char* k : keys) {
    bool found = false;
    for (JsonPair kv : o) found |= strcmp(kv.key().c_str(), k) == 0;
    TEST_ASSERT_TRUE_MESSAGE(found, k);
  }
  TEST_ASSERT_EQUAL_STRING("192.168.0.10", b.polled_by);
  // 웹 화면(?view=1)은 같은 응답이지만 허브 폴링으로 세지 않음 (허브 아이콘이 휴대폰 때문에 켜지지 않게)
  b.polled_by[0] = '\0';
  Request view;
  view.path = "/api/status";
  view.remote_ip = "192.168.0.77";
  view.viewer = true;
  TEST_ASSERT_EQUAL(200, s.handle(view).status);
  TEST_ASSERT_EQUAL_STRING("", b.polled_by);
  TEST_ASSERT_NULL(strstr(r.body, "NaN"));
}

// 예열 (REQ-SEN-17, DEC-SEN-10): 남은 초는 예열 중인 것만, 학습 중 목록
void test_status_warmup_fields() {
  ui::Snapshot s;
  s.warm_left_s[ui::kWarmPm] = 25;
  s.warm_left_s[ui::kWarmHcho] = 540;
  s.learning[ui::kWarmVoc] = true;
  static char buf[Service::kBufSize];
  TEST_ASSERT_TRUE(buildStatus(s, false, buf, sizeof buf) > 0);
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL(2, d["warmup_s"].as<JsonObject>().size());
  TEST_ASSERT_EQUAL(25, d["warmup_s"]["pm"].as<int>());
  TEST_ASSERT_EQUAL(540, d["warmup_s"]["hcho"].as<int>());
  TEST_ASSERT_EQUAL(1, d["learning"].as<JsonArray>().size());
  TEST_ASSERT_EQUAL_STRING("voc", d["learning"][0]);
}

// 센서 값 무시 (사용자 2026-12-27): 값·상태는 null (키는 있음), 이름은 ignored. info는 드라이버 상태 그대로, 전압·VOC 원시값은 null
void test_ignored_values_are_null() {
  sensors::Readings r;
  r.pm25 = 5; r.co2_ppm = 700; r.co_ppm = 1;
  for (auto& st : r.state) st = sensors::State::Error;
  ui::Snapshot s;
  const uint8_t mask = ui::kIgnoreSen68 | ui::kIgnoreZe07 | ui::kIgnoreDefault;
  bridge::fillSnapshot(r, &s, ui::kTempAuto, mask);
  s.v5 = s.v5_min = s.v5_max = 3.123f;
  s.v3v3_sensor = s.v3v3_min = s.v3v3_max = 3.123f;
  bridge::applyIgnore(mask, &s);
  static char buf[Service::kBufSize];
  TEST_ASSERT_TRUE(buildStatus(s, false, buf, sizeof buf) > 0);
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
  TEST_ASSERT_TRUE(d["pm25"].isNull() && d["co_ppm"].isNull());
  TEST_ASSERT_EQUAL(700, d["co2_ppm"].as<int>());
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"sen68\":null"));
  TEST_ASSERT_NOT_NULL(strstr(buf, "\"ze07\":null"));
  TEST_ASSERT_EQUAL_STRING("error", d["status"]["scd41"]);
  const char* const want[] = {"sen68", "ze07", "v5", "v3v3_sensor"};
  TEST_ASSERT_EQUAL(4, d["ignored"].as<JsonArray>().size());
  for (int i = 0; i < 4; ++i) TEST_ASSERT_EQUAL_STRING(want[i], d["ignored"][i]);
  InfoExtra x;
  x.voc_debug.has_raw = x.voc_debug.has_state = true;
  x.voc_debug.raw_voc = 30123;
  TEST_ASSERT_TRUE(buildInfo(s, x, buf, sizeof buf) > 0);
  TEST_ASSERT_NULL(strstr(buf, "3.12"));  // 떠 있는 핀 값이 어디에도 없음
  TEST_ASSERT_NULL(strstr(buf, "30123"));
  JsonDocument i;
  TEST_ASSERT_TRUE(deserializeJson(i, buf) == DeserializationError::Ok);
  for (const char* k : {"v5", "v5_min", "v5_max", "v3v3_sensor", "v3v3_sensor_min", "v3v3_sensor_max"})
    TEST_ASSERT_TRUE_MESSAGE(i["supply"][k].isNull(), k);
  TEST_ASSERT_EQUAL_STRING("error", i["sensors"]["sen68"]);
  TEST_ASSERT_EQUAL(4, i["ignored"].as<JsonArray>().size());
}

// 대표 온습도 출처 (REQ-SEN-03): 대체 센서 이름, 셋 다 못 쓰면 null
void test_status_temp_source_values() {
  const struct { ui::TempSource src; const char* key; } cases[] = {
      {ui::TempSource::Sen68, "sen68"}, {ui::TempSource::Scd41, "scd41"}, {ui::TempSource::None, nullptr}};
  for (const auto& c : cases) {
    FakeBackend b;
    b.temp_source = c.src;
    Service s(&b);
    const Response r = s.handle(req("GET", "/api/status"));
    JsonDocument d;
    TEST_ASSERT_TRUE(deserializeJson(d, r.body) == DeserializationError::Ok);
    TEST_ASSERT_TRUE(d["temp_source"].is<const char*>() || d["temp_source"].isNull());
    if (c.key) TEST_ASSERT_EQUAL_STRING(c.key, d["temp_source"]);
    else TEST_ASSERT_TRUE(d["temp_source"].isNull());
    TEST_ASSERT_NOT_NULL(strstr(r.body, "\"temp_source\""));  // null이어도 키는 있음
  }
}

// 시계 밀림 학습 (사용자 2026-12-28): "clock":{"drift_ppm","learned_h","segment_h","samples"}
void test_info_clock_drift() {
  ui::Snapshot s;
  InfoExtra x;
  x.clock_drift_valid = true;
  x.clock_drift_ppm = -12.84f;
  x.clock_learned_h = 96.04f;
  x.clock_segment_h = 5.26f;
  x.clock_samples = 6;
  static char buf[Service::kBufSize];
  TEST_ASSERT_TRUE(buildInfo(s, x, buf, sizeof buf) > 0);
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL_FLOAT(-12.8f, d["clock"]["drift_ppm"].as<float>());
  TEST_ASSERT_EQUAL_FLOAT(96.0f, d["clock"]["learned_h"].as<float>());
  TEST_ASSERT_EQUAL_FLOAT(5.3f, d["clock"]["segment_h"].as<float>());
  TEST_ASSERT_EQUAL(6, d["clock"]["samples"].as<int>());
  TEST_ASSERT_TRUE(d["clock"]["segment_ppm"].isNull());  // 표본 3개 전
  x.clock_segment_known = true;
  x.clock_segment_ppm = -12.66f;
  x.clock_segment_err_ppm = 2.04f;
  TEST_ASSERT_TRUE(buildInfo(s, x, buf, sizeof buf) > 0);
  TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL_FLOAT(-12.7f, d["clock"]["segment_ppm"].as<float>());
  TEST_ASSERT_EQUAL_FLOAT(2.0f, d["clock"]["segment_err_ppm"].as<float>());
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
  TEST_ASSERT_EQUAL_STRING("app1", d["ota"]["slot"]);
  TEST_ASSERT_TRUE(d["ota"]["pending"].as<bool>());
  TEST_ASSERT_EQUAL_STRING("0.4.1-b130", d["ota"]["previous"]);
  TEST_ASSERT_EQUAL_STRING("", d["ota"]["reverted"]);
  TEST_ASSERT_TRUE(d["clock"]["drift_ppm"].isNull());  // 배운 값 없음
  TEST_ASSERT_EQUAL_FLOAT(0, d["clock"]["learned_h"].as<float>());
  TEST_ASSERT_TRUE(d["clock"]["segment_err_ppm"].isNull());
  TEST_ASSERT_EQUAL_STRING("1a2b", d["device_id"]);
  TEST_ASSERT_EQUAL_STRING("aqmon-1a2b", d["hostname"]);
  TEST_ASSERT_EQUAL_STRING("SCD41", d["scd41_variant"]);
  TEST_ASSERT_TRUE(d["epoch"].isNull());
  TEST_ASSERT_FALSE(d["time_estimated"].as<bool>());
  TEST_ASSERT_EQUAL_STRING("done", d["frc"]["status"]);
  TEST_ASSERT_EQUAL(-12, d["frc"]["correction_ppm"].as<int>());
}

// 추정 시각 (사용자 2026-12-26): time_synced는 확정만 (드라이버가 시각을 다시 주게), epoch는 넣고 time_estimated로 구별
void test_estimated_time_in_status_and_info() {
  ui::Snapshot s;
  s.time_estimated = true;
  s.epoch = 1798243300u;
  char out[4096];
  JsonDocument d;
  TEST_ASSERT_TRUE(buildStatus(s, false, out, sizeof out) > 0);
  deserializeJson(d, out);
  TEST_ASSERT_FALSE(d["time_synced"].as<bool>());
  TEST_ASSERT_TRUE(d["time_estimated"].as<bool>());
  InfoExtra x;
  TEST_ASSERT_TRUE(buildInfo(s, x, out, sizeof out) > 0);
  deserializeJson(d, out);
  TEST_ASSERT_FALSE(d["time_synced"].as<bool>());
  TEST_ASSERT_TRUE(d["time_estimated"].as<bool>());
  TEST_ASSERT_EQUAL_UINT32(1798243300u, d["epoch"].as<uint32_t>());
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

// B11 (0.4.0): Wi-Fi·허브 연결 켬/끔은 설정 키 (GET에 나오고 토큰 POST로 바꿈)
void test_settings_wifi_hub_enabled() {
  FakeBackend b;
  Service s(&b);
  Response r = s.handle(req("GET", "/api/settings"));
  JsonDocument d;
  deserializeJson(d, r.body);
  TEST_ASSERT_TRUE(d["wifi_enabled"].as<bool>());
  TEST_ASSERT_TRUE(d["hub_enabled"].as<bool>());
  TEST_ASSERT_EQUAL(401, s.handle(req("POST", "/api/settings", "{\"hub_enabled\":false}")).status);
  TEST_ASSERT_TRUE(b.cfg_.ui.hub_enabled);
  r = s.handle(req("POST", "/api/settings", "{\"hub_enabled\":false,\"wifi_enabled\":false}", kTok));
  TEST_ASSERT_EQUAL(200, r.status);
  TEST_ASSERT_FALSE(b.cfg_.ui.hub_enabled);
  TEST_ASSERT_FALSE(b.cfg_.ui.wifi_enabled);
  deserializeJson(d, r.body);
  TEST_ASSERT_FALSE(d["hub_enabled"].as<bool>());
  TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/settings", "{\"hub_enabled\":1}", kTok)).status);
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

// 시계 밀림 빨리 배우기 (사용자 2026-12-28): 허브 주소에만 hub_registered=false, 같은 주소 다시 구독은 설정을 안 건드림
void test_fast_hub_time_status_and_resubscribe() {
  FakeBackend b;
  Service s(&b);
  TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/subscribe", "{\"host\":\"192.168.0.10\",\"port\":39500,\"time\":1798160000}", kTok)).status);
  TEST_ASSERT_EQUAL(1, b.applied);
  b.want_time = true;
  JsonDocument d;
  Response r = s.handle(req("GET", "/api/status"));
  TEST_ASSERT_TRUE(deserializeJson(d, r.body) == DeserializationError::Ok);
  TEST_ASSERT_FALSE(d["hub_registered"].as<bool>());  // 허브에게만
  Request other = req("GET", "/api/status");
  other.remote_ip = "192.168.0.77";  // PC
  r = s.handle(other);
  deserializeJson(d, r.body);
  TEST_ASSERT_TRUE(d["hub_registered"].as<bool>());
  // 드라이버가 같은 주소로 다시 구독: 시각은 받고 설정(NVS)은 그대로
  for (int i = 0; i < 3; ++i) {
    TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/subscribe", "{\"host\":\"192.168.0.10\",\"port\":39500,\"time\":1798160060}", kTok)).status);
  }
  TEST_ASSERT_EQUAL(1, b.applied);
  TEST_ASSERT_EQUAL_UINT32(1798160060, b.hub_time);
  TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/subscribe", "{\"host\":\"192.168.0.10\",\"port\":39501}", kTok)).status);
  TEST_ASSERT_EQUAL(2, b.applied);  // 주소가 바뀌면 저장
  b.want_time = false;
  r = s.handle(req("GET", "/api/status"));
  deserializeJson(d, r.body);
  TEST_ASSERT_TRUE(d["hub_registered"].as<bool>());  // 다 배우면 사실대로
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
  TEST_ASSERT_EQUAL(14, b.cfg_.ui.fan_clean_days);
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
  TEST_ASSERT_EQUAL(14, b.cfg_.ui.fan_clean_days);
}

// 보정 오프셋 (0.4.2): GET 기본 0, POST는 토큰 필요, 범위 밖·소수 칸(정수 필드) 거부, 옛 배율 키는 없음
void test_settings_offsets() {
  FakeBackend b;
  Service s(&b);
  JsonDocument d;
  deserializeJson(d, s.handle(req("GET", "/api/settings")).body);
  for (const char* k : {"v5_offset_mv", "v33_offset_mv", "sht45_temp_offset_c", "scd41_temp_offset_c", "sht45_rh_offset",
                        "sen68_rh_offset", "scd41_rh_offset", "co2_offset_ppm", "pm_offset_ugm3", "hcho_offset_ppb",
                        "co_offset_ppm"}) {
    TEST_ASSERT_TRUE_MESSAGE(d[k].is<float>() || d[k].is<int>(), k);
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(0, d[k].as<float>(), k);
  }
  TEST_ASSERT_TRUE(d["v5_scale"].isNull());
  TEST_ASSERT_EQUAL(401, s.handle(req("POST", "/api/settings", "{\"co2_offset_ppm\":-40}")).status);
  TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/settings",
                                      "{\"co2_offset_ppm\":-40,\"v5_offset_mv\":-72,\"pm_offset_ugm3\":1.5,"
                                      "\"sht45_rh_offset\":-20,\"co_offset_ppm\":-0.5}", kTok)).status);
  TEST_ASSERT_EQUAL(-40, b.cfg_.co2_offset_ppm);
  TEST_ASSERT_EQUAL(-72, b.cfg_.v5_offset_mv);
  TEST_ASSERT_EQUAL_FLOAT(1.5f, b.cfg_.pm_offset_ugm3);
  TEST_ASSERT_EQUAL_FLOAT(-20.0f, b.cfg_.sht45_rh_offset);
  TEST_ASSERT_EQUAL_FLOAT(-0.5f, b.cfg_.co_offset_ppm);
  const char* bad[] = {"{\"co2_offset_ppm\":501}", "{\"v33_offset_mv\":-501}", "{\"hcho_offset_ppb\":1.5}",
                       "{\"scd41_rh_offset\":20.5}", "{\"sht45_temp_offset_c\":-10.5}", "{\"pm_offset_ugm3\":\"1\"}",
                       "{\"co_offset_ppm\":11}"};
  for (const char* body : bad) TEST_ASSERT_EQUAL_MESSAGE(400, s.handle(req("POST", "/api/settings", body, kTok)).status, body);
  TEST_ASSERT_EQUAL(-40, b.cfg_.co2_offset_ppm);
}

// 측정 설정 (0.4.2): GET 기본값, 목록 안 값만, 3.3V 아래 < 위 (하나만 바꿔도 저장된 쪽과 비교), 확인 상태 키 없음
void test_settings_runtime() {
  FakeBackend b;
  Service s(&b);
  JsonDocument d;
  deserializeJson(d, s.handle(req("GET", "/api/settings")).body);
  TEST_ASSERT_EQUAL(100, d["volt_sample_ms"].as<int>());
  TEST_ASSERT_EQUAL(4600, d["v5_low_mv"].as<int>());
  TEST_ASSERT_EQUAL(3200, d["v33_low_mv"].as<int>());
  TEST_ASSERT_EQUAL(3400, d["v33_high_mv"].as<int>());
  TEST_ASSERT_EQUAL(2, d["sht45_period_s"].as<int>());
  TEST_ASSERT_EQUAL(60, d["i2c_patrol_s"].as<int>());
  TEST_ASSERT_EQUAL(500, d["i2c_patrol_fast_ms"].as<int>());
  TEST_ASSERT_TRUE(d["scd41_recover"].as<bool>());
  TEST_ASSERT_EQUAL(0, d["tft_panel"].as<int>());
  TEST_ASSERT_EQUAL(0, d["tft_invert"].as<int>());
  TEST_ASSERT_TRUE(d["tft_try"].isNull());
  TEST_ASSERT_EQUAL(401, s.handle(req("POST", "/api/settings", "{\"volt_sample_ms\":200}")).status);
  TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/settings",
                                      "{\"volt_sample_ms\":1000,\"sht45_period_s\":30,\"i2c_patrol_s\":10,"
                                      "\"i2c_patrol_fast_ms\":5000,\"scd41_recover\":false,\"v5_low_mv\":4400,"
                                      "\"v33_low_mv\":3300,\"v33_high_mv\":3310,\"tft_panel\":2,\"tft_invert\":1}", kTok)).status);
  TEST_ASSERT_EQUAL(1000, b.cfg_.volt_sample_ms);
  TEST_ASSERT_EQUAL(30, b.cfg_.sht45_period_s);
  TEST_ASSERT_EQUAL(10, b.cfg_.i2c_patrol_s);
  TEST_ASSERT_EQUAL(5000, b.cfg_.i2c_patrol_fast_ms);
  TEST_ASSERT_FALSE(b.cfg_.scd41_recover);
  TEST_ASSERT_EQUAL(3310, b.cfg_.v33_high_mv);
  TEST_ASSERT_EQUAL(2, b.cfg_.tft_panel);
  const char* bad[] = {"{\"volt_sample_ms\":300}", "{\"sht45_period_s\":3}", "{\"i2c_patrol_s\":60.5}",
                       "{\"i2c_patrol_fast_ms\":\"500\"}", "{\"v5_low_mv\":5010}", "{\"v5_low_mv\":4405}",
                       "{\"v33_high_mv\":3300}",  // 저장된 아래 3300과 같음
                       "{\"v33_low_mv\":3200,\"v33_high_mv\":3200}", "{\"tft_panel\":3}", "{\"tft_try\":1}",
                       "{\"scd41_recover\":1}"};
  for (const char* body : bad) TEST_ASSERT_EQUAL_MESSAGE(400, s.handle(req("POST", "/api/settings", body, kTok)).status, body);
  TEST_ASSERT_EQUAL(1000, b.cfg_.volt_sample_ms);
  TEST_ASSERT_EQUAL(3310, b.cfg_.v33_high_mv);
}

// 원격 제어 허용 (0.4.2): GET에 remote_mode(0 안 정함·1 금지·2 허용), POST로는 못 바꿈 (토큰이 있어도 400, 다른 키와 같이 보내도 전체 거부)
void test_settings_remote_allowed_read_only() {
  FakeBackend b;
  Service s(&b);
  JsonDocument d;
  deserializeJson(d, s.handle(req("GET", "/api/settings")).body);
  TEST_ASSERT_TRUE(d["remote_mode"].is<int>());
  TEST_ASSERT_EQUAL(cfg::kRemoteUnset, d["remote_mode"].as<int>());
  for (const char* body : {"{\"remote_mode\":2}", "{\"remote_allowed\":true}", "{\"altitude_m\":100,\"remote_mode\":2}"})
    TEST_ASSERT_EQUAL_MESSAGE(400, s.handle(req("POST", "/api/settings", body, kTok)).status, body);
  TEST_ASSERT_EQUAL(cfg::kRemoteUnset, b.cfg_.remote_mode);
  TEST_ASSERT_EQUAL(0, b.cfg_.ui.altitude_m);
  b.cfg_.remote_mode = cfg::kRemoteAllow;  // 기기 메뉴에서 허용
  TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/settings", "{\"remote_mode\":1}", kTok)).status);
  deserializeJson(d, s.handle(req("GET", "/api/settings")).body);
  TEST_ASSERT_EQUAL(cfg::kRemoteAllow, d["remote_mode"].as<int>());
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

// i2c_log의 원격 제어 줄 (0.4.2): 시작·끝·시간 초과·해제 시각 (전압 표본과 맞춤)
void test_i2c_log_remote_lines() {
  static I2cLogPage p;
  p = I2cLogPage();
  p.n = 4;
  p.end = 4;
  p.ev[0] = {1000, I2cLogKind::Remote, remote::kSen68Stop, 1};
  p.ev[1] = {61000, I2cLogKind::Remote, remote::kSen68Stop, 2};
  p.ev[2] = {62000, I2cLogKind::Remote, remote::kWifiQuiet, 0};
  p.ev[3] = {63000, I2cLogKind::Remote, remote::kBrightness, 3};
  static char buf[2048];
  TEST_ASSERT_TRUE(buildI2cLog(p, buf, sizeof buf) > 0);
  TEST_ASSERT_NOT_NULL(strstr(buf, "[1000,\"remote\",\"sen68_stop\",\"start\"]"));
  TEST_ASSERT_NOT_NULL(strstr(buf, "[61000,\"remote\",\"sen68_stop\",\"timeout\"]"));
  TEST_ASSERT_NOT_NULL(strstr(buf, "[62000,\"remote\",\"wifi_quiet\",\"end\"]"));
  TEST_ASSERT_NOT_NULL(strstr(buf, "[63000,\"remote\",\"brightness\",\"release\"]"));
}

// 메인 복귀 시간 (B1): 10~300초, 10초 단위, 토큰 필요
void test_settings_menu_timeout() {
  FakeBackend b;
  Service s(&b);
  JsonDocument d;
  deserializeJson(d, s.handle(req("GET", "/api/settings")).body);
  TEST_ASSERT_EQUAL(30, d["menu_timeout_s"].as<int>());
  TEST_ASSERT_EQUAL(401, s.handle(req("POST", "/api/settings", "{\"menu_timeout_s\":60}")).status);
  TEST_ASSERT_EQUAL(30, b.cfg_.ui.menu_timeout_s);
  TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/settings", "{\"menu_timeout_s\":300}", kTok)).status);
  TEST_ASSERT_EQUAL(300, b.cfg_.ui.menu_timeout_s);
  TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/settings", "{\"menu_timeout_s\":10}", kTok)).status);
  deserializeJson(d, s.handle(req("GET", "/api/settings")).body);
  TEST_ASSERT_EQUAL(10, d["menu_timeout_s"].as<int>());
  const char* bad[] = {"{\"menu_timeout_s\":0}", "{\"menu_timeout_s\":310}", "{\"menu_timeout_s\":125}",
                       "{\"menu_timeout_s\":\"60\"}", "{\"menu_timeout_s\":60.5}", "{\"menu_timeout_s\":true}"};
  for (const char* body : bad) TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/settings", body, kTok)).status);
  TEST_ASSERT_EQUAL(10, b.cfg_.ui.menu_timeout_s);
}

// 화면 돌리기 (사용자 2026-12-29): 기본 끔, bool만, 토큰 필요
void test_settings_screen_flip() {
  FakeBackend b;
  Service s(&b);
  JsonDocument d;
  deserializeJson(d, s.handle(req("GET", "/api/settings")).body);
  TEST_ASSERT_TRUE(d["screen_flip"].is<bool>());
  TEST_ASSERT_FALSE(d["screen_flip"].as<bool>());
  TEST_ASSERT_EQUAL(401, s.handle(req("POST", "/api/settings", "{\"screen_flip\":true}")).status);
  TEST_ASSERT_FALSE(b.cfg_.ui.screen_flip);
  TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/settings", "{\"screen_flip\":true}", kTok)).status);
  TEST_ASSERT_TRUE(b.cfg_.ui.screen_flip);
  deserializeJson(d, s.handle(req("GET", "/api/settings")).body);
  TEST_ASSERT_TRUE(d["screen_flip"].as<bool>());
  for (const char* body : {"{\"screen_flip\":1}", "{\"screen_flip\":\"on\"}", "{\"screen_flip\":null}"})
    TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/settings", body, kTok)).status);
  TEST_ASSERT_TRUE(b.cfg_.ui.screen_flip);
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

// 온습도 출처 설정 (REQ-SEN-03): GET 기본 "auto", POST로 고정·되돌리기, 다른 값은 400
void test_settings_temp_source_mode() {
  FakeBackend b;
  Service s(&b);
  JsonDocument d;
  deserializeJson(d, s.handle(req("GET", "/api/settings")).body);
  TEST_ASSERT_EQUAL_STRING("auto", d["temp_source_mode"]);
  const struct { const char* key; int mode; } ok[] = {
      {"sht45", ui::kTempSht45}, {"sen68", ui::kTempSen68}, {"scd41", ui::kTempScd41}, {"auto", ui::kTempAuto}};
  for (const auto& c : ok) {
    char body[64];
    snprintf(body, sizeof body, "{\"temp_source_mode\":\"%s\"}", c.key);
    TEST_ASSERT_EQUAL(200, s.handle(req("POST", "/api/settings", body, kTok)).status);
    TEST_ASSERT_EQUAL(c.mode, b.cfg_.ui.temp_source_mode);
    deserializeJson(d, s.handle(req("GET", "/api/settings")).body);
    TEST_ASSERT_EQUAL_STRING(c.key, d["temp_source_mode"]);
  }
  b.cfg_.ui.temp_source_mode = ui::kTempSen68;
  const char* bad[] = {"{\"temp_source_mode\":\"SHT45\"}", "{\"temp_source_mode\":2}",
                       "{\"temp_source_mode\":\"sht40\"}", "{\"temp_source_mode\":null}"};
  for (const char* body : bad) TEST_ASSERT_EQUAL(400, s.handle(req("POST", "/api/settings", body, kTok)).status);
  TEST_ASSERT_EQUAL(ui::kTempSen68, b.cfg_.ui.temp_source_mode);
  TEST_ASSERT_EQUAL(401, s.handle(req("POST", "/api/settings", "{\"temp_source_mode\":\"auto\"}")).status);
}

// 여유 힙 24시간 최소·최대 (B9 0.3.1)
void test_info_free_heap_24h() {
  FakeBackend b;
  Service s(&b);
  JsonDocument d;
  deserializeJson(d, s.handle(req("GET", "/api/info")).body);
  TEST_ASSERT_EQUAL_UINT32(61000, d["free_heap"].as<uint32_t>());
  TEST_ASSERT_EQUAL_UINT32(48500, d["free_heap_min_24h"].as<uint32_t>());
  TEST_ASSERT_EQUAL_UINT32(70200, d["free_heap_max_24h"].as<uint32_t>());
  // 0.3.2 8비트 힙 (free_heap과 같은 기준)·송신 통계
  TEST_ASSERT_EQUAL_UINT32(9000, d["free_heap_min_boot"].as<uint32_t>());
  TEST_ASSERT_EQUAL_UINT32(11000, d["heap_max_block"].as<uint32_t>());
  TEST_ASSERT_EQUAL_UINT32(69120, d["hist_iram_bytes"].as<uint32_t>());
  TEST_ASSERT_TRUE(d["heap8_free"].isNull());  // 0.3.2 개발 중 이름은 없앰 (free_heap과 같음)
  TEST_ASSERT_EQUAL_UINT32(120, d["net"]["http_ok"].as<uint32_t>());
  TEST_ASSERT_EQUAL_UINT32(3, d["net"]["http_fail"].as<uint32_t>());
  TEST_ASSERT_EQUAL_UINT32(7, d["net"]["push_ok"].as<uint32_t>());
  TEST_ASSERT_EQUAL_UINT32(1, d["net"]["push_fail"].as<uint32_t>());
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
  TEST_ASSERT_EQUAL_STRING("unknown", d["fan_state"].as<const char*>());  // 0.4.1 SEN68 팬 상태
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

namespace {

// 모든 설정을 기본값과 다르게 (API 범위 안, 소수는 GET 반올림 자릿수 안)
cfg::Config changedConfig() {
  cfg::Config c;
  c.ui.screen_flip = true;
  c.ui.always_on = true;
  c.ui.brightness_pct = 80;
  c.ui.screen_timeout_s = 120;
  c.ui.altitude_m = 150;
  c.ui.sleep_enabled = true;
  c.ui.sleep_start_min = 22 * 60 + 30;
  c.ui.sleep_end_min = 6 * 60 + 50;
  c.ui.sleep_brightness_pct = 15;
  c.ui.thr[ui::kTemp] = ui::Threshold{ui::Cond::Out, {19, 27}, {15, 33}};
  c.ui.thr[ui::kRh] = ui::Threshold{ui::Cond::In, {35, 65}, {40, 60}};
  c.ui.thr[ui::kCo2] = ui::Threshold{ui::Cond::Over, {900, 0}, {1500, 0}};
  c.ui.thr[ui::kVoc] = ui::Threshold{ui::Cond::Under, {100, 0}, {50, 0}};
  c.ui.thr[ui::kHcho] = ui::Threshold{ui::Cond::Over, {60.5f, 0}, {100, 0}};
  c.ui.main_layout = ui::kLayoutSelect;
  c.ui.main_rows[0] = ui::kPm1;
  c.ui.main_rows[1] = ui::kCo;
  c.ui.main_rows[2] = ui::kNox;
  c.ui.main_rows[3] = ui::kPm10;
  c.sen68_temp_offset_c = -1.5f;
  strcpy(c.hub_host, "192.168.0.10");
  c.hub_port = 39500;
  strcpy(c.token, kTok);
  strcpy(c.wifi_ssid, "home-2.4G");
  strcpy(c.wifi_pass, "password123");
  c.v5_offset_mv = -72;  // 0.4.2 보정 오프셋 (배율 v5_scale·v33_scale은 API에서 뺌)
  c.v33_offset_mv = 118;
  c.sht45_temp_offset_c = -0.75f;
  c.scd41_temp_offset_c = 1.25f;
  c.sht45_rh_offset = 2.5f;
  c.sen68_rh_offset = -3.0f;
  c.scd41_rh_offset = 19.5f;
  c.co2_offset_ppm = -40;
  c.pm_offset_ugm3 = 1.5f;
  c.hcho_offset_ppb = 12;
  c.co_offset_ppm = -0.5f;
  c.tz_offset_min = -300;
  c.ui.fan_clean_days = 14;
  return c;
}

}  // namespace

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

// GET /api/settings → POST 왕복 (DES-NET-03). GET에만 있는 "subscribe"·"wifi_ssid"는 POST에서 모르는 키(400)라
// 그대로 되돌려 보내면 거부되고 (지금 동작을 의도로 고정), 이 둘을 빼면 기본 설정 기기가 같은 설정이 된다
void test_settings_get_post_roundtrip() {
  FakeBackend src;
  src.cfg_ = changedConfig();
  Service s1(&src);
  const Response g = s1.handle(req("GET", "/api/settings"));
  TEST_ASSERT_EQUAL(200, g.status);
  std::string get_body(g.body);
  TEST_ASSERT_NULL(strstr(g.body, kTok));            // 토큰·비밀번호는 내보내지 않음
  TEST_ASSERT_NULL(strstr(g.body, "password123"));

  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, get_body) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL_STRING("192.168.0.10", d["subscribe"]["host"]);
  TEST_ASSERT_EQUAL_STRING("home-2.4G", d["wifi_ssid"]);
  // 원격 제어 허용(0.4.2)도 GET에만 (POST는 400, test_settings_remote_allowed_read_only) → 이 왕복 시험에서는 뺌
  TEST_ASSERT_TRUE(d["remote_mode"].is<int>());
  d.remove("remote_mode");
  get_body.clear();
  serializeJson(d, get_body);

  // 1) GET 본문 그대로: subscribe가 먼저 걸려 400, 아무것도 안 바뀜
  FakeBackend dst;
  Service s2(&dst);
  Response p = s2.handle(req("POST", "/api/settings", get_body.c_str(), kTok));
  TEST_ASSERT_EQUAL(400, p.status);
  TEST_ASSERT_NOT_NULL(strstr(p.body, "subscribe"));
  TEST_ASSERT_EQUAL(0, dst.applied);
  // wifi_ssid만 남겨도 400
  JsonDocument only_ssid;
  only_ssid["wifi_ssid"] = "home-2.4G";
  std::string b1;
  serializeJson(only_ssid, b1);
  p = s2.handle(req("POST", "/api/settings", b1.c_str(), kTok));
  TEST_ASSERT_EQUAL(400, p.status);
  TEST_ASSERT_NOT_NULL(strstr(p.body, "wifi_ssid"));
  TEST_ASSERT_EQUAL(0, dst.applied);

  // 2) 읽기 전용 두 키를 빼고 보내면 200, 결과 GET이 원래 GET과 (두 키 빼고) 같다
  d.remove("subscribe");
  d.remove("wifi_ssid");
  std::string post_body;
  serializeJson(d, post_body);
  p = s2.handle(req("POST", "/api/settings", post_body.c_str(), kTok));
  TEST_ASSERT_EQUAL_MESSAGE(200, p.status, p.body);
  TEST_ASSERT_EQUAL(1, dst.applied);
  JsonDocument after;
  deserializeJson(after, p.body);
  after.remove("subscribe");
  after.remove("wifi_ssid");
  after.remove("remote_mode");
  std::string after_body;
  serializeJson(after, after_body);
  TEST_ASSERT_EQUAL_STRING(post_body.c_str(), after_body.c_str());

  // 설정 값도 필드마다 같음 (허브 주소·Wi-Fi·토큰은 POST로 안 바뀜)
  const cfg::Config& e = src.cfg_;
  const cfg::Config& c = dst.cfg_;
  TEST_ASSERT_EQUAL(e.ui.always_on, c.ui.always_on);
  TEST_ASSERT_EQUAL(e.ui.screen_flip, c.ui.screen_flip);
  TEST_ASSERT_EQUAL(e.ui.brightness_pct, c.ui.brightness_pct);
  TEST_ASSERT_EQUAL(e.ui.screen_timeout_s, c.ui.screen_timeout_s);
  TEST_ASSERT_EQUAL(e.ui.altitude_m, c.ui.altitude_m);
  TEST_ASSERT_EQUAL(e.ui.sleep_enabled, c.ui.sleep_enabled);
  TEST_ASSERT_EQUAL(e.ui.sleep_start_min, c.ui.sleep_start_min);
  TEST_ASSERT_EQUAL(e.ui.sleep_end_min, c.ui.sleep_end_min);
  TEST_ASSERT_EQUAL(e.ui.sleep_brightness_pct, c.ui.sleep_brightness_pct);
  for (int i = 0; i < ui::kItemCount; ++i) TEST_ASSERT_TRUE_MESSAGE(ui::sameThreshold(e.ui.thr[i], c.ui.thr[i]), itemKey(i));
  TEST_ASSERT_EQUAL(e.ui.main_layout, c.ui.main_layout);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(e.ui.main_rows, c.ui.main_rows, ui::kMainRows);
  TEST_ASSERT_EQUAL_FLOAT(e.sen68_temp_offset_c, c.sen68_temp_offset_c);
  TEST_ASSERT_EQUAL(e.v5_offset_mv, c.v5_offset_mv);
  TEST_ASSERT_EQUAL(e.v33_offset_mv, c.v33_offset_mv);
  TEST_ASSERT_EQUAL_FLOAT(e.sht45_temp_offset_c, c.sht45_temp_offset_c);
  TEST_ASSERT_EQUAL_FLOAT(e.scd41_temp_offset_c, c.scd41_temp_offset_c);
  TEST_ASSERT_EQUAL_FLOAT(e.sht45_rh_offset, c.sht45_rh_offset);
  TEST_ASSERT_EQUAL_FLOAT(e.sen68_rh_offset, c.sen68_rh_offset);
  TEST_ASSERT_EQUAL_FLOAT(e.scd41_rh_offset, c.scd41_rh_offset);
  TEST_ASSERT_EQUAL(e.co2_offset_ppm, c.co2_offset_ppm);
  TEST_ASSERT_EQUAL_FLOAT(e.pm_offset_ugm3, c.pm_offset_ugm3);
  TEST_ASSERT_EQUAL(e.hcho_offset_ppb, c.hcho_offset_ppb);
  TEST_ASSERT_EQUAL_FLOAT(e.co_offset_ppm, c.co_offset_ppm);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, c.v5_scale);  // 배율은 API로 안 옮겨짐
  TEST_ASSERT_EQUAL(e.tz_offset_min, c.tz_offset_min);
  TEST_ASSERT_EQUAL(e.ui.fan_clean_days, c.ui.fan_clean_days);
  TEST_ASSERT_EQUAL_STRING("", c.hub_host);
  TEST_ASSERT_EQUAL(0, c.hub_port);
  TEST_ASSERT_EQUAL_STRING("", c.wifi_ssid);
  TEST_ASSERT_EQUAL_STRING(kTok, c.token);
}

namespace {

void fill(char* dst, size_t cap, char ch) {  // cap-1 글자 + '\0'
  memset(dst, ch, cap - 1);
  dst[cap - 1] = '\0';
}

void reportMargin(const char* name, size_t n) {
  char msg[96];
  snprintf(msg, sizeof msg, "%s worst %u B / buffer %u B, margin %u B", name, static_cast<unsigned>(n),
           static_cast<unsigned>(Service::kBufSize), static_cast<unsigned>(Service::kBufSize - 1 - n));
  TEST_MESSAGE(msg);
}

}  // namespace

// 최악 크기: 모든 카운터 UINT32_MAX, 문자열은 고정 길이 칸을 꽉 채우고 JSON 이스케이프가 가장 긴 글자(\u0001 → 6바이트),
// 실수는 -FLT_MAX (지수 표기). 3072B 응답 버퍼(Service::kBufSize)에 들어가야 함
// 2026-12-04 native 측정: /api/info 1354 B (여유 1717 B), /api/status 404 B (여유 2667 B), /api/settings 1101 B (여유 1970 B)
// SEN68 VOC 기록용 (사용자 2026-12-25): 없으면 null, 상태는 16진수 원본
void test_info_voc_debug() {
  ui::Snapshot s;
  InfoExtra x;
  static char buf[Service::kBufSize];
  TEST_ASSERT_TRUE(buildInfo(s, x, buf, sizeof buf) > 0);
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
  TEST_ASSERT_TRUE(d["voc_debug"].is<JsonObject>());
  TEST_ASSERT_TRUE(d["voc_debug"]["raw_voc"].isNull());
  TEST_ASSERT_TRUE(d["voc_debug"]["raw_age_s"].isNull());
  TEST_ASSERT_TRUE(d["voc_debug"]["state"].isNull());
  x.voc_debug.has_raw = true;
  x.voc_debug.raw_voc = 30123;
  x.voc_debug.raw_nox = 0xFFFF;  // 센서가 값 없음
  x.voc_debug.raw_age_s = 2;
  x.voc_debug.has_state = true;
  const uint8_t st[8] = {0x00, 0x01, 0xab, 0xcd, 0x10, 0x20, 0xfe, 0xff};
  for (int i = 0; i < 8; ++i) x.voc_debug.state[i] = st[i];
  x.voc_debug.state_age_s = 45;
  TEST_ASSERT_TRUE(buildInfo(s, x, buf, sizeof buf) > 0);
  JsonDocument e;
  TEST_ASSERT_TRUE(deserializeJson(e, buf) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL(30123, e["voc_debug"]["raw_voc"].as<int>());
  TEST_ASSERT_TRUE(e["voc_debug"]["raw_nox"].isNull());
  TEST_ASSERT_EQUAL(2, e["voc_debug"]["raw_age_s"].as<int>());
  TEST_ASSERT_EQUAL_STRING("0001abcd1020feff", e["voc_debug"]["state"].as<const char*>());
  TEST_ASSERT_EQUAL(45, e["voc_debug"]["state_age_s"].as<int>());
}

// 주기 I2C 점검 기록 (사용자 2026-12-25): 아직 없으면 age_s·last null, 선 읽기 못 하면 null
void test_info_i2c_scan() {
  ui::Snapshot s;
  InfoExtra x;
  static char buf[Service::kBufSize];
  TEST_ASSERT_TRUE(buildInfo(s, x, buf, sizeof buf) > 0);
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL(0, d["i2c_scan"]["runs"].as<int>());
  TEST_ASSERT_TRUE(d["i2c_scan"]["age_s"].isNull());
  TEST_ASSERT_TRUE(d["i2c_scan"]["addr"]["0x44"]["last"].isNull());
  TEST_ASSERT_TRUE(d["i2c_scan"]["sda_low"].isNull());
  TEST_ASSERT_EQUAL(0, d["i2c_scan"]["khz"].as<int>());
  x.i2c_scan.khz = 50;  // 메뉴 I2C 상태/설정 (읽기 전용)
  x.i2c_scan.runs = 5;
  x.i2c_scan.age_s = 12;
  x.i2c_scan.ack[0] = 5;
  x.i2c_scan.ack[1] = 3;
  x.i2c_scan.nack[1] = 2;
  x.i2c_scan.last_ack[0] = true;
  x.i2c_scan.lines_known = true;
  x.i2c_scan.sda_low = 1;
  x.i2c_scan.last_sda_high = true;
  x.i2c_scan.last_scl_high = false;
  TEST_ASSERT_TRUE(buildInfo(s, x, buf, sizeof buf) > 0);
  JsonDocument e;
  TEST_ASSERT_TRUE(deserializeJson(e, buf) == DeserializationError::Ok);
  JsonObject is = e["i2c_scan"];
  TEST_ASSERT_EQUAL(50, is["khz"].as<int>());
  TEST_ASSERT_EQUAL(5, is["runs"].as<int>());
  TEST_ASSERT_EQUAL(12, is["age_s"].as<int>());
  TEST_ASSERT_EQUAL(5, is["addr"]["0x44"]["ack"].as<int>());
  TEST_ASSERT_TRUE(is["addr"]["0x44"]["last"].as<bool>());
  TEST_ASSERT_EQUAL(2, is["addr"]["0x62"]["nack"].as<int>());
  TEST_ASSERT_FALSE(is["addr"]["0x62"]["last"].as<bool>());
  TEST_ASSERT_TRUE(is["addr"]["0x6B"].is<JsonObject>());
  TEST_ASSERT_EQUAL(1, is["sda_low"].as<int>());
  TEST_ASSERT_EQUAL_STRING("high", is["sda_last"].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("low", is["scl_last"].as<const char*>());
}

void test_info_worst_case_fits_buffer() {
  static char variant[8], product[16], mac[18], ip[16], fw[33], host[11], id[5];
  fill(variant, sizeof variant, '\x01');   // sensors::Readings::scd41_variant[8] (센서 바이트 그대로)
  fill(product, sizeof product, '\x01');   // sensors::Readings::sen68_product[16]
  fill(mac, sizeof mac, 'F');
  strcpy(ip, "255.255.255.255");
  fill(fw, sizeof fw, '9');                // AQ_FW_VERSION (지금 "0.2.0-dev" 9자, 32자로 넉넉히)
  fill(host, sizeof host, 'a');            // "aqmon-xxxx"
  fill(id, sizeof id, 'f');
  ui::Snapshot s;
  float* f[] = {&s.pm1, &s.pm25, &s.pm4, &s.pm10, &s.voc_index, &s.nox_index, &s.hcho_ppb, &s.co2_ppm, &s.co_ppm,
                &s.temp_c, &s.rh, &s.v5, &s.v5_min, &s.v5_max, &s.v3v3_sensor, &s.v3v3_min, &s.v3v3_max};
  for (float* p : f) *p = -FLT_MAX;
  strcpy(s.ip, ip);
  s.uptime_s = UINT32_MAX;
  s.time_synced = true;
  s.epoch = UINT32_MAX;
  s.hub_online = true;
  for (int i = 0; i < ui::kSensorCount; ++i) s.sensors[i] = ui::SensorState::Missing;  // "missing"이 가장 긴 키
  snprintf(s.scd41_variant, sizeof s.scd41_variant, "%s", variant);
  snprintf(s.sen68_product, sizeof s.sen68_product, "%s", product);
  s.panel = "unknown";
  s.fw_version = fw;
  s.free_heap = s.free_psram = s.heap_total = UINT32_MAX;
  s.free_heap_min_24h = s.free_heap_max_24h = UINT32_MAX;
  s.wifi_connected = true;
  s.wifi_rssi = INT32_MIN;

  InfoExtra x;
  x.reset_reason = "deepsleep";
  x.boot_count = x.brownout_count = x.watchdog_count = UINT32_MAX;
  x.device_id = id;
  x.hostname = host;
  x.mac = mac;
  x.hub_registered = true;
  x.frc_status = "done";
  x.frc_correction_ppm = INT32_MIN;
  x.fan_clean.last_epoch = UINT32_MAX;
  x.fan_clean.since_s = UINT32_MAX;
  x.fan_clean.days = 30;
  x.fan_clean.running = false;
  for (LinkStats& l : x.link) l.ok = l.nack = l.crc = l.timeout = l.restarts = UINT32_MAX;
  for (LinkStats& l : x.link) l.last_error = "no_signal";
  x.i2c_recoveries = x.ze07_frames = x.ze07_bad_frames = UINT32_MAX;
  x.free_heap_min_boot = x.heap_max_block = x.hist_iram_bytes = UINT32_MAX;
  x.http_ok = x.http_fail = x.push_ok = x.push_fail = UINT32_MAX;
  x.voc_debug.has_raw = x.voc_debug.has_state = true;
  x.voc_debug.raw_voc = x.voc_debug.raw_nox = 65534;
  x.voc_debug.raw_age_s = x.voc_debug.state_age_s = UINT32_MAX;
  x.i2c_scan.runs = x.i2c_scan.age_s = x.i2c_scan.deferred = UINT32_MAX;
  x.i2c_scan.skipped = x.i2c_scan.interval_ms = x.i2c_scan.fast_entries = UINT32_MAX;
  x.i2c_scan.problems = x.i2c_scan.log_end = UINT32_MAX;
  x.i2c_scan.lines_known = true;
  x.i2c_scan.sda_low = x.i2c_scan.scl_low = UINT32_MAX;
  x.remote_allowed = true;  // 원격 제어 (0.4.2): 임시 상태 모두
  x.remote_active = (1u << remote::kHoldCount) - 1;
  x.remote_left_s = UINT32_MAX;
  x.ota_slot = "app0";
  x.ota_previous = x.ota_reverted = "12345678901234567890123";
  x.clock_drift_valid = true;  // 시계 밀림 학습: 가장 긴 숫자
  x.clock_drift_ppm = -99.95f;
  x.clock_learned_h = x.clock_segment_h = 3.4e7f;
  x.clock_samples = UINT16_MAX;
  x.clock_segment_known = true;
  x.clock_segment_ppm = -3.4e7f;  // 구간이 짧으면 기울기가 클 수 있음
  x.clock_segment_err_ppm = 3.4e7f;
  for (int i = 0; i < I2cScanLog::kAddrs; ++i) x.i2c_scan.ack[i] = x.i2c_scan.nack[i] = UINT32_MAX;

  static char buf[Service::kBufSize];
  const size_t n = buildInfo(s, x, buf, sizeof buf);
  TEST_ASSERT_TRUE_MESSAGE(n > 0, "buildInfo 최악 크기가 버퍼를 넘음");
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, d["link"]["ze07"]["restarts"].as<uint32_t>());
  reportMargin("/api/info", n);
  for (int w = 0; w < ui::kWarmCount; ++w) {
    s.warm_left_s[w] = 65535;
    s.learning[w] = true;
  }
  const size_t st = buildStatus(s, true, buf, sizeof buf);
  TEST_ASSERT_TRUE(st > 0);
  reportMargin("/api/status", st);
}

void test_settings_worst_case_fits_buffer() {
  cfg::Config c;
  c.ui.always_on = false;        // false가 true보다 김
  c.ui.wifi_enabled = c.ui.hub_enabled = false;  // B11
  c.ui.sleep_enabled = false;
  c.ui.brightness_pct = 100;
  c.ui.screen_timeout_s = 300;
  c.ui.altitude_m = 3000;
  c.ui.sleep_start_min = c.ui.sleep_end_min = 1430;
  c.ui.sleep_brightness_pct = 100;
  for (int i = 0; i < ui::kItemCount; ++i) {  // 값 2개 조건, 각 항목 최대 근처 소수 한 자리 (자릿수 최대)
    const ui::ThresholdSpec& sp = ui::thresholdSpec(i);
    const float hi = sp.max - 0.1f, lo = sp.min < 0 ? sp.min + 0.1f : hi - 1.1f;
    c.ui.thr[i] = ui::Threshold{ui::Cond::Out, {lo, hi}, {lo, hi}};
  }
  c.ui.main_layout = ui::kLayoutSelect;
  for (int k = 0; k < ui::kMainRows; ++k) c.ui.main_rows[k] = ui::kPm25;
  c.sen68_temp_offset_c = -9.99f;
  c.v5_scale = c.v33_scale = 0.8001f;
  c.v5_offset_mv = c.v33_offset_mv = -500;  // 0.4.2 보정 오프셋: 음수 끝값이 가장 김
  c.sht45_temp_offset_c = c.scd41_temp_offset_c = -9.99f;
  c.sht45_rh_offset = c.sen68_rh_offset = c.scd41_rh_offset = -19.9f;
  c.co2_offset_ppm = -500;
  c.pm_offset_ugm3 = -49.9f;
  c.hcho_offset_ppb = -100;
  c.co_offset_ppm = -9.9f;
  strcpy(c.hub_host, "255.255.255.255");
  c.hub_port = 65535;
  fill(c.wifi_ssid, sizeof c.wifi_ssid, '\x01');  // SSID는 길이만 검사 → 이스케이프 최악 6바이트 × 32
  fill(c.wifi_pass, sizeof c.wifi_pass, 'p');
  strcpy(c.token, kTok);
  c.tz_offset_min = -720;
  c.ui.fan_clean_days = 30;

  static char buf[Service::kBufSize];
  const size_t n = buildSettings(c, buf, sizeof buf);
  TEST_ASSERT_TRUE_MESSAGE(n > 0, "buildSettings 최악 크기가 버퍼를 넘음");
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL(32, strlen(d["wifi_ssid"].as<const char*>()));
  reportMargin("/api/settings", n);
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

// GET /api/voltage (사용자 2026-12-27): 토큰 없음, 읽기만, since 검사, 값 없음은 null
void test_voltage_route() {
  FakeBackend b;
  Service svc(&b);
  Request q = req("GET", "/api/voltage");
  Response r = svc.handle(q);
  TEST_ASSERT_EQUAL(200, r.status);
  TEST_ASSERT_FALSE(b.volt_has);
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, r.body) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL(71, d["boot_count"].as<int>());
  TEST_ASSERT_EQUAL(12, d["next"].as<int>());
  TEST_ASSERT_FALSE(d["more"].as<bool>());
  TEST_ASSERT_EQUAL(7, d["fields"].size());
  TEST_ASSERT_EQUAL_STRING("v5_min", d["fields"][2].as<const char*>());
  TEST_ASSERT_EQUAL(2, d["points"].size());
  const int want[7] = {11000, 4704, 4650, 4720, 3301, 3298, 3305};
  for (int i = 0; i < 7; ++i) TEST_ASSERT_EQUAL(want[i], d["points"][0][i].as<int>());
  TEST_ASSERT_EQUAL(4703, d["points"][1][1].as<int>());
  for (int i = 4; i < 7; ++i) TEST_ASSERT_TRUE(d["points"][1][i].isNull());
  q.since = "11";
  TEST_ASSERT_EQUAL(200, svc.handle(q).status);
  TEST_ASSERT_TRUE(b.volt_has);
  TEST_ASSERT_EQUAL_UINT32(11, b.volt_since);
  for (const char* bad : {"", "-1", "4294967296"}) {
    q.since = bad;
    TEST_ASSERT_EQUAL(400, svc.handle(q).status);
  }
  TEST_ASSERT_EQUAL(405, svc.handle(req("POST", "/api/voltage")).status);
}

// GET /api/voltage?raw=N: 0.1초 표본. since와 따로, 토큰 없음
void test_voltage_raw_route() {
  FakeBackend b;
  Service svc(&b);
  Request q = req("GET", "/api/voltage");
  q.raw = "4321";
  const Response r = svc.handle(q);
  TEST_ASSERT_EQUAL(200, r.status);
  TEST_ASSERT_EQUAL_UINT32(4321, b.volt_raw);
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, r.body) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL(9000, d["ms0"].as<int>());
  TEST_ASSERT_EQUAL(131, d["gap"][1].as<int>());
  TEST_ASSERT_EQUAL(4650, d["v5"][1].as<int>());
  TEST_ASSERT_EQUAL(3301, d["v33"][0].as<int>());
  TEST_ASSERT_TRUE(d["v33"][1].isNull());
  TEST_ASSERT_EQUAL(4323, d["next"].as<int>());
  TEST_ASSERT_FALSE(d["more"].as<bool>());
  for (const char* bad : {"", "-1", "4294967296"}) {
    q.raw = bad;
    TEST_ASSERT_EQUAL(400, svc.handle(q).status);
  }
}

// 여러 날 켜 둔 뒤의 번호로도 한 쪽에 약 200개, 최악 값에도 올바른 JSON
void test_voltage_raw_page_fits_buffer() {
  static VoltageRawPage p;
  static char buf[Service::kBufSize];
  for (int worst = 0; worst < 2; ++worst) {
    p = VoltageRawPage();
    p.n = VoltageRawPage::kMax;
    p.cap = 650;
    p.boot_count = p.lost = p.max_gap_ms = p.late = worst ? UINT32_MAX : 123;
    p.now_ms = p.ms0 = p.first = worst ? UINT32_MAX : 604800000u;
    p.from = worst ? UINT32_MAX - 300 : 6048000u;
    p.end = p.from + 220;
    p.restart = !worst;
    for (auto& q : p.pt) q = worst ? VoltageRawPage::Point{65535, {65535, 65535}} : VoltageRawPage::Point{100, {4704, 3301}};
    for (size_t cap = 384; cap <= sizeof buf; cap += worst ? 7 : 2688) {
      const size_t n = buildVoltageRaw(p, buf, cap);
      TEST_ASSERT_TRUE(n > 0 && n < cap && buf[n] == '\0');
    }
    const size_t n = buildVoltageRaw(p, buf, sizeof buf);
    JsonDocument d;
    TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
    const uint32_t got = static_cast<uint32_t>(d["gap"].size());
    TEST_ASSERT_EQUAL(got, d["v5"].size());
    TEST_ASSERT_EQUAL(got, d["v33"].size());
    TEST_ASSERT_EQUAL_UINT32(p.from + got, d["next"].as<uint32_t>());
    TEST_ASSERT_TRUE(d["more"].as<bool>());
    TEST_ASSERT_TRUE(got >= (worst ? 140u : 190u));
    char msg[80];
    snprintf(msg, sizeof msg, "/api/voltage?raw %u samples %u B", static_cast<unsigned>(got), static_cast<unsigned>(n));
    TEST_MESSAGE(msg);
  }
}

// 다 안 들어가면 앞쪽만 + more, next로 이어 읽을 수 있음. 평소 값이면 한 쪽이 다 들어감
void test_voltage_page_fits_buffer() {
  static VoltagePage p;
  static char buf[Service::kBufSize];
  for (int worst = 0; worst < 2; ++worst) {
    p = VoltagePage();
    p.n = VoltagePage::kMax;
    p.boot_count = p.now_ms = p.cap = p.first = p.lost = worst ? UINT32_MAX : 3999999999u;
    p.from = 100;
    p.end = 160;
    for (auto& q : p.pt) {
      q.ms = UINT32_MAX;
      for (auto& ch : q.mv)
        for (uint16_t& v : ch) v = worst ? 65535 : 4999;
    }
    const size_t n = buildVoltage(p, buf, sizeof buf);
    TEST_ASSERT_TRUE(n > 0 && n < sizeof buf);
    JsonDocument d;
    TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
    const int got = static_cast<int>(d["points"].size());
    TEST_ASSERT_EQUAL(100 + got, d["next"].as<int>());
    TEST_ASSERT_EQUAL(got < 60, d["more"].as<bool>());
    TEST_ASSERT_TRUE(got >= 50);
    char msg[80];
    snprintf(msg, sizeof msg, "/api/voltage %d points %u B / buffer %u B", got, static_cast<unsigned>(n),
             static_cast<unsigned>(sizeof buf));
    TEST_MESSAGE(msg);
  }
  char tiny[200];
  TEST_ASSERT_EQUAL(0, buildVoltage(p, tiny, sizeof tiny));
}

// GET /api/i2c_log (사용자 2026-12-25): 토큰 없음, since 검사, 사건 줄 형식
void test_i2c_log_route() {
  FakeBackend b;
  Service svc(&b);
  Request q = req("GET", "/api/i2c_log");
  Response r = svc.handle(q);
  TEST_ASSERT_EQUAL(200, r.status);  // 토큰 없이
  TEST_ASSERT_FALSE(b.log_has);
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, r.body) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL(10, d["from"].as<int>());
  TEST_ASSERT_EQUAL(13, d["next"].as<int>());
  TEST_ASSERT_FALSE(d["more"].as<bool>());
  TEST_ASSERT_EQUAL(3, d["events"].size());
  TEST_ASSERT_EQUAL_STRING("scan", d["events"][0][1].as<const char*>());
  TEST_ASSERT_EQUAL(7, d["events"][0][2].as<int>());
  TEST_ASSERT_EQUAL_STRING("sht45", d["events"][1][2].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("crc", d["events"][1][3].as<const char*>());
  TEST_ASSERT_EQUAL_UINT32((1ul << 21) | 0x10, d["events"][2][3].as<uint32_t>());
  q.since = "4294967295";
  TEST_ASSERT_EQUAL(200, svc.handle(q).status);
  TEST_ASSERT_TRUE(b.log_has);
  TEST_ASSERT_EQUAL_UINT32(4294967295u, b.log_since);
  for (const char* bad : {"", "-1", "12a", "4294967296", "99999999999"}) {
    q.since = bad;
    TEST_ASSERT_EQUAL(400, svc.handle(q).status);
  }
  TEST_ASSERT_EQUAL(405, svc.handle(req("POST", "/api/i2c_log")).status);
}

// GET /api/log (점검 기록, 2026-12-26): 토큰 없음, 읽기만, from 검사, 줄 형식
void test_ev_log_route() {
  FakeBackend b;
  Service svc(&b);
  Request q = req("GET", "/api/log");
  Response r = svc.handle(q);
  TEST_ASSERT_EQUAL(200, r.status);
  TEST_ASSERT_FALSE(b.ev_has);
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, r.body) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL_STRING("paused", d["state"].as<const char*>());
  TEST_ASSERT_EQUAL(3, d["session"].as<int>());
  TEST_ASSERT_EQUAL(5, d["first"].as<int>());
  TEST_ASSERT_EQUAL(9, d["end"].as<int>());
  TEST_ASSERT_EQUAL(7, d["next"].as<int>());
  TEST_ASSERT_TRUE(d["more"].as<bool>());
  TEST_ASSERT_EQUAL_UINT32(1800000000u, d["last_alive"]["epoch"].as<uint32_t>());
  TEST_ASSERT_EQUAL(600, d["last_alive"]["uptime_s"].as<int>());
  TEST_ASSERT_EQUAL(42, d["last_alive"]["boot"].as<int>());
  TEST_ASSERT_EQUAL(2, d["records"].size());
  JsonArray e = d["records"][0];
  TEST_ASSERT_EQUAL(5, e[0].as<int>());          // seq
  TEST_ASSERT_EQUAL(3, e[1].as<int>());          // session
  TEST_ASSERT_EQUAL(42, e[2].as<int>());         // boot
  TEST_ASSERT_EQUAL(1000, e[3].as<int>());       // uptime_ms
  TEST_ASSERT_EQUAL_UINT32(1800000001u, e[4].as<uint32_t>());
  TEST_ASSERT_EQUAL_STRING("err", e[5].as<const char*>());
  TEST_ASSERT_EQUAL(7, e[6].as<int>());          // arg
  TEST_ASSERT_EQUAL(3, e[7].as<int>());          // data
  TEST_ASSERT_EQUAL(2, e[8].as<int>());          // count
  TEST_ASSERT_EQUAL(2000, e[9].as<int>());       // last_ms
  q.from = "6";
  TEST_ASSERT_EQUAL(200, svc.handle(q).status);
  TEST_ASSERT_TRUE(b.ev_has);
  TEST_ASSERT_EQUAL_UINT32(6, b.ev_from);
  for (const char* bad : {"", "-1", "x", "4294967296"}) {
    q.from = bad;
    TEST_ASSERT_EQUAL(400, svc.handle(q).status);
  }
  // 삭제·시작·종료는 API에 없음 (메뉴에서만)
  TEST_ASSERT_EQUAL(405, svc.handle(req("POST", "/api/log")).status);
  TEST_ASSERT_EQUAL(405, svc.handle(req("DELETE", "/api/log")).status);
}

// 최악 길이 24줄도 버퍼에 들어감, 작은 버퍼면 앞쪽만 + next
void test_ev_log_worst_case() {
  static EvLogPage p;
  p.state = "running";
  p.session = 65535;
  p.first = p.end = p.alive_epoch = p.alive_uptime_s = p.alive_boot = UINT32_MAX;
  p.n = EvLogPage::kMax;
  for (int i = 0; i < p.n; ++i)
    p.rec[i] = {static_cast<uint32_t>(i), UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, 65535, 65535, 65535, 255, "log_resume"};
  static char buf[Service::kBufSize];
  const size_t n = buildEvLog(p, buf, sizeof buf);
  TEST_ASSERT_TRUE(n > 0);
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL(EvLogPage::kMax, d["records"].size());
  static char small[500];
  TEST_ASSERT_TRUE(buildEvLog(p, small, sizeof small) > 0);
  JsonDocument e;
  TEST_ASSERT_TRUE(deserializeJson(e, small) == DeserializationError::Ok);
  const int k = e["records"].size();
  TEST_ASSERT_TRUE(k > 0 && k < EvLogPage::kMax);
  TEST_ASSERT_EQUAL(k, e["next"].as<int>());
  TEST_ASSERT_TRUE(e["more"].as<bool>());
}

// 64개 최악 길이 줄이 버퍼에 들어가거나, 안 들어가면 앞쪽만 쓰고 next로 이어 읽음
void test_i2c_log_worst_case_fits_buffer() {
  static I2cLogPage p;
  p.now_ms = p.cap = p.first = p.end = p.lost = UINT32_MAX;
  p.from = 0;
  p.restart = true;
  p.boot_count = UINT32_MAX;
  p.reset_reason = "deepsleep";
  p.n = I2cLogPage::kMax;
  for (int i = 0; i < p.n; ++i) p.ev[i] = {UINT32_MAX, I2cLogKind::Status, 255, UINT32_MAX};
  static char buf[Service::kBufSize];
  const size_t n = buildI2cLog(p, buf, sizeof buf);
  TEST_ASSERT_TRUE(n > 0);
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL(I2cLogPage::kMax, d["events"].size());
  char msg[80];
  snprintf(msg, sizeof msg, "/api/i2c_log worst %u B / buffer %u B", static_cast<unsigned>(n),
           static_cast<unsigned>(sizeof buf));
  TEST_MESSAGE(msg);
  // 작은 버퍼: 앞쪽만, next = from + 쓴 개수, more
  static char small[600];
  TEST_ASSERT_TRUE(buildI2cLog(p, small, sizeof small) > 0);
  JsonDocument e;
  TEST_ASSERT_TRUE(deserializeJson(e, small) == DeserializationError::Ok);
  const int k = e["events"].size();
  TEST_ASSERT_TRUE(k > 0 && k < I2cLogPage::kMax);
  TEST_ASSERT_EQUAL(k, e["next"].as<int>());
  TEST_ASSERT_TRUE(e["more"].as<bool>());
}

// 사건 종류별 줄 (재시작·상태·선·부팅·간격·복구) + 맨 위 boot_count
void test_i2c_log_kinds() {
  static I2cLogPage p;
  p = I2cLogPage();
  p.boot_count = 71;
  p.reset_reason = "brownout";
  p.end = 6;
  p.n = 6;
  p.ev[0] = {5, I2cLogKind::Boot, 9, 71};
  p.ev[1] = {6, I2cLogKind::Recover, 0, 2 | 4 | 8 | 16 | 32 | 128};
  p.ev[2] = {900, I2cLogKind::Line, 0, 1};
  p.ev[3] = {950, I2cLogKind::Restart, 2, 0};
  p.ev[4] = {990, I2cLogKind::State, 3, 2};
  p.ev[5] = {999, I2cLogKind::Mode, 2, 500};
  static char buf[Service::kBufSize];
  TEST_ASSERT_TRUE(buildI2cLog(p, buf, sizeof buf) > 0);
  JsonDocument d;
  TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
  TEST_ASSERT_EQUAL(71, d["boot_count"].as<int>());
  TEST_ASSERT_EQUAL_STRING("brownout", d["reset_reason"].as<const char*>());
  JsonArray e = d["events"];
  TEST_ASSERT_EQUAL_STRING("boot", e[0][1].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("brownout", e[0][2].as<const char*>());
  TEST_ASSERT_EQUAL(190, e[1][3].as<int>());
  TEST_ASSERT_EQUAL_STRING("sda", e[2][2].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("low", e[2][3].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("sht45", e[3][2].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("ze07", e[4][2].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("ok", e[4][3].as<const char*>());
  TEST_ASSERT_EQUAL(2, e[5][2].as<int>());
  TEST_ASSERT_EQUAL(500, e[5][3].as<int>());
  TEST_MESSAGE(buf);
  // 센서 기능 [ms,"action",이름,결과] (0.4.1)
  p.n = 3;
  p.ev[0] = {10, I2cLogKind::Action, 1, 0};
  p.ev[1] = {20, I2cLogKind::Action, 4, 2};
  p.ev[2] = {30, I2cLogKind::Action, 5, 1};
  TEST_ASSERT_TRUE(buildI2cLog(p, buf, sizeof buf) > 0);
  TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
  e = d["events"];
  TEST_ASSERT_EQUAL_STRING("action", e[0][1].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("fan_clean", e[0][2].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("start", e[0][3].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("scd41_test", e[1][2].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("failed", e[1][3].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("scd41_reset", e[2][2].as<const char*>());
  TEST_ASSERT_EQUAL_STRING("done", e[2][3].as<const char*>());
}

// 응답 예시 고정 (리팩토링 0단계, docs/refactoring-plan.md R2): GET 응답 전체를 test/test_api/golden/*.txt와 글자 단위로 비교.
// 일부러 바꾼 응답이면 AQ_GOLDEN_WRITE=1로 한 번 돌려 다시 씀 (그때는 바뀐 이유를 커밋에 적음)
void test_golden_get_responses() {
  struct Case { const char* name; const char* path; const char* since; const char* raw; const char* from; };
  const Case cases[] = {
      {"status", "/api/status", nullptr, nullptr, nullptr},     {"info", "/api/info", nullptr, nullptr, nullptr},
      {"settings", "/api/settings", nullptr, nullptr, nullptr}, {"voltage", "/api/voltage", nullptr, nullptr, nullptr},
      {"voltage_raw", "/api/voltage", nullptr, "4321", nullptr}, {"i2c_log", "/api/i2c_log", nullptr, nullptr, nullptr},
      {"log", "/api/log", nullptr, nullptr, nullptr},
  };
  const char* w = getenv("AQ_GOLDEN_WRITE");
  const bool write = w != nullptr && strcmp(w, "1") == 0;
  for (const Case& c : cases) {
    FakeBackend b;
    Service svc(&b);
    Request q = req("GET", c.path);
    q.since = c.since;
    q.raw = c.raw;
    q.from = c.from;
    const Response r = svc.handle(q);
    char got[Service::kBufSize + 16];
    snprintf(got, sizeof got, "%d\n%s\n", r.status, r.body);
    const std::string path = std::string("test/test_api/golden/") + c.name + ".txt";
    if (write) {
      FILE* f = fopen(path.c_str(), "wb");
      TEST_ASSERT_NOT_NULL_MESSAGE(f, path.c_str());
      fputs(got, f);
      fclose(f);
      continue;
    }
    FILE* f = fopen(path.c_str(), "rb");
    TEST_ASSERT_NOT_NULL_MESSAGE(f, path.c_str());
    std::string want;
    char buf[512];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) want.append(buf, n);
    fclose(f);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(want.c_str(), got, c.name);
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_routes_and_methods);
  RUN_TEST(test_token_compare);
  RUN_TEST(test_status_json_matches_schema);
  RUN_TEST(test_status_temp_source_values);
  RUN_TEST(test_info_has_supply_and_reset_reason);
  RUN_TEST(test_info_clock_drift);
  RUN_TEST(test_fast_hub_time_status_and_resubscribe);
  RUN_TEST(test_protected_routes_need_token);
  RUN_TEST(test_settings_partial_update);
  RUN_TEST(test_settings_wifi_hub_enabled);
  RUN_TEST(test_settings_reject_is_atomic);
  RUN_TEST(test_subscribe_and_unsubscribe_flush_immediately);
  RUN_TEST(test_hub_disabled_blocks_hub_requests);
  RUN_TEST(test_subscribe_carries_hub_time);
  RUN_TEST(test_settings_sleep_tz_fan_clean);
  RUN_TEST(test_settings_menu_timeout);
  RUN_TEST(test_settings_screen_flip);
  RUN_TEST(test_settings_offsets);
  RUN_TEST(test_settings_runtime);
  RUN_TEST(test_settings_remote_allowed_read_only);
  RUN_TEST(test_control_auth_and_permission);
  RUN_TEST(test_i2c_log_remote_lines);
  RUN_TEST(test_settings_main_layout);
  RUN_TEST(test_settings_temp_source_mode);
  RUN_TEST(test_info_free_heap_24h);
  RUN_TEST(test_info_fan_clean_and_link_stats);
  RUN_TEST(test_token_failures_lock_for_a_minute);
  RUN_TEST(test_token_failures_spread_out_do_not_lock);
  RUN_TEST(test_pair_only_while_window_open_and_once);
  RUN_TEST(test_pair_without_token_or_when_locked);
  RUN_TEST(test_calibrate_co2);
  RUN_TEST(test_push_json);
  RUN_TEST(test_body_too_large_413);
  RUN_TEST(test_deep_nesting_400);
  RUN_TEST(test_settings_get_post_roundtrip);
  RUN_TEST(test_info_worst_case_fits_buffer);
  RUN_TEST(test_info_voc_debug);
  RUN_TEST(test_info_i2c_scan);
  RUN_TEST(test_voltage_route);
  RUN_TEST(test_voltage_raw_route);
  RUN_TEST(test_voltage_raw_page_fits_buffer);
  RUN_TEST(test_voltage_page_fits_buffer);
  RUN_TEST(test_i2c_log_route);
  RUN_TEST(test_i2c_log_worst_case_fits_buffer);
  RUN_TEST(test_i2c_log_kinds);
  RUN_TEST(test_ev_log_route);
  RUN_TEST(test_ev_log_worst_case);
  RUN_TEST(test_status_warmup_fields);
  RUN_TEST(test_ignored_values_are_null);
  RUN_TEST(test_settings_worst_case_fits_buffer);
  RUN_TEST(test_reason_phrase_and_head);
  RUN_TEST(test_estimated_time_in_status_and_info);
  RUN_TEST(test_golden_get_responses);
  return UNITY_END();
}
