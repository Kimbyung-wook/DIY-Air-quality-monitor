// GET·POST /api/settings (test_main.cpp에서 나눔, 리팩토링 4단계)
#include "api_fixture.h"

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
