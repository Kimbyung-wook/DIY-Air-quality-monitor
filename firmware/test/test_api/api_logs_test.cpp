// i2c_log·voltage·log 쪽 응답 (test_main.cpp에서 나눔, 리팩토링 4단계)
#include "api_fixture.h"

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
