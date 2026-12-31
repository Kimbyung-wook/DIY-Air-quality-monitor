// 구독·허브 시각·FRC·푸시 본문 (test_main.cpp에서 나눔, 리팩토링 4단계)
#include "api_fixture.h"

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
