// exp/st-sdk24 SmartThings 직접 연결: 등록 값 검사·직렬화, 보내기 규칙 (native): pio test -e native -f test_st_cloud
#include <unity.h>

#include <math.h>
#include <string.h>

#include "st_cloud.h"

using namespace stc;

namespace {
// 형식만 맞춘 가짜 값 (진짜 키 아님)
const char* kUuid = "12345678-1234-1234-1234-123456789012";
const char* kKey = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=";
const char* kUrl = "ssl://mqtt-regional-apnortheast2.api.smartthings.com:8883";

Cred full() {
  Cred c;
  setField(c, kDeviceId, kUuid);
  setField(c, kServerUrl, kUrl);
  setField(c, kSn, "STDKTEST01");
  setField(c, kPubkey, kKey);
  setField(c, kPrikey, kKey);
  setField(c, kMnid, "ABCD");
  setField(c, kDipId, kUuid);
  setField(c, kDipMajor, "0");
  setField(c, kDipMinor, "1");
  return c;
}
}  // namespace

void setUp() {}
void tearDown() {}

void test_custom_items() {
  TEST_ASSERT_EQUAL_STRING("towerbrook05775.vocIndex", itemCapability(kVoc));
  TEST_ASSERT_EQUAL_STRING("vocIndex", itemAttribute(kVoc));
  TEST_ASSERT_EQUAL_STRING("towerbrook05775.noxIndex", itemCapability(kNox));
  TEST_ASSERT_NULL(itemUnit(kNox));
  // dustSensor는 칸이 둘 (dustLevel, fineDustLevel): 하나라도 안 보내면 앱에 빈 값
  TEST_ASSERT_EQUAL_STRING("dustSensor", itemCapability(kPm25Dust));
  TEST_ASSERT_EQUAL_STRING("fineDustLevel", itemAttribute(kPm25Dust));
  TEST_ASSERT_FALSE(itemCustom(kPm25Dust));
  int custom = 0;
  for (int i = 0; i < kItemCount; ++i) custom += itemCustom(i);
  TEST_ASSERT_EQUAL(2, custom);
}

void test_sensor_summary() {
  char b[kStatusCap_B];
  const char* ok[4] = {"ok", "ok", "ok", "ok"};
  sensorSummary(ok, b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("정상", b);
  const char* bad[4] = {"warmup", "ok", "error", "missing"};
  sensorSummary(bad, b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("sen68: 예열 중, sht45: 오류, ze07: 없음", b);
  const char* ign[4] = {"ok", "ok", "ok", nullptr};  // 무시한 센서는 이상으로 안 봄
  sensorSummary(ign, b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("정상", b);
  const char* all[4] = {"warmup", "warmup", "warmup", "warmup"};
  sensorSummary(all, b, sizeof b);
  TEST_ASSERT_NOT_NULL(strstr(b, "ze07: 예열 중"));  // 가장 긴 글도 다 들어감
  char small[20];
  sensorSummary(bad, small, sizeof small);
  TEST_ASSERT_EQUAL_STRING("sen68: 예열 중", small);
}

void test_status_text_rate() {
  TextPublisher p;
  TEST_ASSERT_TRUE(p.due("정상", 0));
  TEST_ASSERT_TRUE(p.due("정상", 10));  // 못 보냈으면 다시
  p.sent("정상", 1000);
  TEST_ASSERT_FALSE(p.due("정상", 900000));
  TEST_ASSERT_FALSE(p.due("ze07: 없음", 2000));
  TEST_ASSERT_TRUE(p.due("ze07: 없음", 61000));
  p.reset();
  TEST_ASSERT_TRUE(p.due("정상", 61001));
}

void test_field_names() {
  TEST_ASSERT_EQUAL(kPrikey, fieldByName("prikey"));
  TEST_ASSERT_EQUAL(-1, fieldByName("password"));
  TEST_ASSERT_TRUE(isSecret(kPrikey));
  TEST_ASSERT_FALSE(isSecret(kPubkey));
}

void test_validation() {
  Cred c;
  TEST_ASSERT_EQUAL(kDeviceId, firstMissing(c));
  TEST_ASSERT_TRUE(setField(c, kDeviceId, "1234") == SetResult::BadValue);
  TEST_ASSERT_TRUE(setField(c, kDeviceId, "12345678-1234-1234-1234-12345678901g") == SetResult::BadValue);
  TEST_ASSERT_TRUE(setField(c, kServerUrl, "tcp://x:1883") == SetResult::BadValue);  // TLS만
  TEST_ASSERT_TRUE(setField(c, kServerUrl, "ssl://host") == SetResult::BadValue);    // 포트 없음
  TEST_ASSERT_TRUE(setField(c, kServerUrl, "ssl://host:70000") == SetResult::BadValue);
  TEST_ASSERT_TRUE(setField(c, kPubkey, "short=") == SetResult::BadValue);
  TEST_ASSERT_TRUE(setField(c, kPrikey, "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA") == SetResult::BadValue);  // 끝 '=' 없음
  TEST_ASSERT_TRUE(setField(c, kSn, "has space") == SetResult::BadValue);
  TEST_ASSERT_TRUE(setField(c, kMnid, "TOOLONGMNID") == SetResult::BadValue);
  TEST_ASSERT_TRUE(setField(c, kDipMajor, "-1") == SetResult::BadValue);
  TEST_ASSERT_TRUE(setField(c, 99, "x") == SetResult::UnknownField);
  TEST_ASSERT_EQUAL(kDeviceId, firstMissing(c));  // 틀린 값은 아무것도 안 바꿈
  Cred f = full();
  TEST_ASSERT_EQUAL(-1, firstMissing(f));
}

void test_roundtrip_and_wipe() {
  Cred c = full();
  char buf[512];
  const size_t n = serialize(c, buf, sizeof buf);
  TEST_ASSERT_TRUE(n > 0);
  Cred r;
  TEST_ASSERT_TRUE(parse(buf, n, &r));
  TEST_ASSERT_EQUAL_STRING(kUrl, r.server_url);
  TEST_ASSERT_EQUAL_STRING(kKey, r.prikey);
  TEST_ASSERT_EQUAL(1, r.dip_minor);
  TEST_ASSERT_EQUAL(-1, firstMissing(r));
  wipe(&r);
  TEST_ASSERT_EQUAL(0, r.prikey[0]);
  TEST_ASSERT_EQUAL(-1, r.dip_major);
  TEST_ASSERT_EQUAL(kDeviceId, firstMissing(r));
  TEST_ASSERT_EQUAL(0u, serialize(c, buf, 20));  // 넘치면 0
}

void test_parse_rejects_bad() {
  Cred r;
  const char bad1[] = "device_id=nope\n";
  TEST_ASSERT_FALSE(parse(bad1, strlen(bad1), &r));
  const char bad2[] = "unknown=1\n";
  TEST_ASSERT_FALSE(parse(bad2, strlen(bad2), &r));
  const char bad3[] = "sn\n";
  TEST_ASSERT_FALSE(parse(bad3, strlen(bad3), &r));
  TEST_ASSERT_EQUAL(kDeviceId, firstMissing(r));
}

void test_publish_changed_only_and_interval() {
  Publisher p;
  float v[kItemCount];
  bool ok[kItemCount];
  for (int i = 0; i < kItemCount; ++i) { v[i] = 10.0f; ok[i] = true; }
  bool out[kItemCount];
  float r[kItemCount];
  TEST_ASSERT_EQUAL(kItemCount, p.pick(v, ok, 1000, out, r));  // 처음엔 다
  p.sent(out, r, 1000);
  TEST_ASSERT_EQUAL(0, p.pick(v, ok, 70000, out, r));  // 안 바뀜
  v[kCo2] = 11.0f;
  TEST_ASSERT_EQUAL(0, p.pick(v, ok, 30000, out, r));  // 바뀌었지만 60초 전
  TEST_ASSERT_EQUAL(1, p.pick(v, ok, 61000, out, r));
  TEST_ASSERT_TRUE(out[kCo2]);
  v[kTemp] = 10.04f;  // 0.1 단위로 같음
  TEST_ASSERT_FALSE(p.pick(v, ok, 61000, out, r) > 0 && out[kTemp]);
  v[kTemp] = 10.06f;
  p.pick(v, ok, 61000, out, r);
  TEST_ASSERT_TRUE(out[kTemp]);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 10.1f, r[kTemp]);
}

void test_publish_skips_invalid() {
  Publisher p;
  float v[kItemCount];
  bool ok[kItemCount];
  for (int i = 0; i < kItemCount; ++i) { v[i] = 5.0f; ok[i] = true; }
  ok[kCo] = false;   // 예열·무시·없음
  v[kHcho] = NAN;    // 값 없음
  bool out[kItemCount];
  float r[kItemCount];
  TEST_ASSERT_EQUAL(kItemCount - 2, p.pick(v, ok, 0, out, r));
  TEST_ASSERT_FALSE(out[kCo]);
  TEST_ASSERT_FALSE(out[kHcho]);
}

// 단위·반올림: HCHO는 표준 capability가 ppm만 받음, CO 0.5가 1로 올라가지 않게 0.1 단위 (Edge 드라이버와 같음)
void test_publish_units_and_steps() {
  TEST_ASSERT_EQUAL_STRING("ppm", itemUnit(kHcho));
  Publisher p;
  float v[kItemCount];
  bool ok[kItemCount];
  for (int i = 0; i < kItemCount; ++i) { v[i] = 0.0f; ok[i] = true; }
  v[kCo] = 0.5f;
  v[kHcho] = 11.4f / 1000.0f;
  bool out[kItemCount];
  float r[kItemCount];
  p.pick(v, ok, 0, out, r);
  TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.5f, r[kCo]);
  TEST_ASSERT_FLOAT_WITHIN(0.00001f, 0.011f, r[kHcho]);
  p.sent(out, r, 0);
  v[kHcho] = 12.0f / 1000.0f;  // 1ppb 바뀌면 보냄
  p.pick(v, ok, 61000, out, r);
  TEST_ASSERT_TRUE(out[kHcho]);
}

void test_publish_failed_send_retries() {
  Publisher p;
  float v[kItemCount];
  bool ok[kItemCount];
  for (int i = 0; i < kItemCount; ++i) { v[i] = 1.0f; ok[i] = true; }
  bool out[kItemCount];
  float r[kItemCount];
  TEST_ASSERT_EQUAL(kItemCount, p.pick(v, ok, 0, out, r));
  // sent()를 안 부름 = 실패 → 다음에 다시
  TEST_ASSERT_EQUAL(kItemCount, p.pick(v, ok, 5000, out, r));
}

void test_window_cap_below_sdk_limit() {
  TEST_ASSERT_TRUE(kMaxPerWindow < 50);
  Publisher p;
  float v[kItemCount];
  bool ok[kItemCount];
  bool out[kItemCount];
  float r[kItemCount];
  int total = 0;
  // 항목 8개 × 60초 간격이라 한 창에 많아야 8개 (+ 창 경계에서 한 번 더)
  for (uint32_t t = 0; t < 600000; t += 1000) {
    for (int i = 0; i < kItemCount; ++i) { v[i] = static_cast<float>(t / 1000); ok[i] = true; }
    const int n = p.pick(v, ok, t, out, r);
    p.sent(out, r, t);
    if (t < 60000) total += n;
  }
  TEST_ASSERT_TRUE(total <= kItemCount);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_custom_items);
  RUN_TEST(test_sensor_summary);
  RUN_TEST(test_status_text_rate);
  RUN_TEST(test_field_names);
  RUN_TEST(test_validation);
  RUN_TEST(test_roundtrip_and_wipe);
  RUN_TEST(test_parse_rejects_bad);
  RUN_TEST(test_publish_changed_only_and_interval);
  RUN_TEST(test_publish_skips_invalid);
  RUN_TEST(test_publish_units_and_steps);
  RUN_TEST(test_publish_failed_send_retries);
  RUN_TEST(test_window_cap_below_sdk_limit);
  return UNITY_END();
}
