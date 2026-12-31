// /api/status·/api/info (test_main.cpp에서 나눔, 리팩토링 4단계)
#include "api_fixture.h"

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
