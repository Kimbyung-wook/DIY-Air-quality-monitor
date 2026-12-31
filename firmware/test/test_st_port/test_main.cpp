// lib/st_port: SmartThings SDK 2.4 port 층의 판정 (exp/st24-port, SW PM 개발 2/2 2026-12-28)
#include <string.h>
#include <unity.h>

#include <initializer_list>

#include "st_port.h"

static const uint32_t kBuild = 1798416000u;  // 2026-12-28 00:00 UTC 근처 (시험용)

void setUp() { aq_st_port_reset(); }
void tearDown() {}

static aq_st_snapshot ready() {
  aq_st_snapshot s;
  memset(&s, 0, sizeof s);
  s.valid = 1;
  s.wifi_enabled = 1;
  s.sta_connected = 1;
  s.rssi = -60;
  s.clock_src = AQ_ST_CLOCK_HUB;
  s.epoch = kBuild + 3600;
  s.build_epoch = kBuild;
  return s;
}

static void test_time_judge() {
  TEST_ASSERT_EQUAL(AQ_ST_TIME_OK, aq_st_judge_time(AQ_ST_CLOCK_HUB, kBuild + 1, kBuild));
  TEST_ASSERT_EQUAL(AQ_ST_TIME_OK, aq_st_judge_time(AQ_ST_CLOCK_MANUAL, kBuild + 1, kBuild));
  TEST_ASSERT_EQUAL(AQ_ST_TIME_UNKNOWN, aq_st_judge_time(AQ_ST_CLOCK_NONE, kBuild + 1, kBuild));
  TEST_ASSERT_EQUAL(AQ_ST_TIME_UNKNOWN, aq_st_judge_time(AQ_ST_CLOCK_HUB, 0, kBuild));
  TEST_ASSERT_EQUAL(AQ_ST_TIME_UNKNOWN, aq_st_judge_time(9, kBuild + 1, kBuild));
  // 추정 시각(전원을 껐다 켜서 저장값으로 시작)은 시각이 그럴듯해도 안 됨
  TEST_ASSERT_EQUAL(AQ_ST_TIME_ESTIMATED, aq_st_judge_time(AQ_ST_CLOCK_ESTIMATED, kBuild + 99999, kBuild));
  TEST_ASSERT_EQUAL(AQ_ST_TIME_BAD, aq_st_judge_time(AQ_ST_CLOCK_HUB, kBuild - 1, kBuild));
  TEST_ASSERT_EQUAL(AQ_ST_TIME_OK, aq_st_judge_time(AQ_ST_CLOCK_HUB, 1, 0));  // 빌드 날짜 모르면 출처만 봄
}

static void test_judge_order_and_link() {
  aq_st_snapshot s = ready();
  TEST_ASSERT_EQUAL(AQ_ST_READY, aq_st_judge(&s));
  TEST_ASSERT_EQUAL(AQ_ST_LINK_READY, aq_st_link_of(&s, aq_st_judge(&s)));

  aq_st_snapshot none;
  memset(&none, 0, sizeof none);
  TEST_ASSERT_EQUAL(AQ_ST_WAIT_NO_SNAPSHOT, aq_st_judge(&none));
  TEST_ASSERT_EQUAL(AQ_ST_WAIT_NO_SNAPSHOT, aq_st_judge(nullptr));
  TEST_ASSERT_EQUAL(AQ_ST_LINK_DOWN, aq_st_link_of(&none, AQ_ST_WAIT_NO_SNAPSHOT));

  s = ready();
  s.wifi_enabled = 0;
  TEST_ASSERT_EQUAL(AQ_ST_WAIT_WIFI_OFF, aq_st_judge(&s));
  TEST_ASSERT_EQUAL(AQ_ST_LINK_DOWN, aq_st_link_of(&s, aq_st_judge(&s)));

  s = ready();
  s.radio_quiet = 1;  // 원격 제어 wifi_quiet: SDK에는 끊김 (SDK가 다시 켜지 않음)
  TEST_ASSERT_EQUAL(AQ_ST_WAIT_RADIO_QUIET, aq_st_judge(&s));
  TEST_ASSERT_EQUAL(AQ_ST_LINK_DOWN, aq_st_link_of(&s, aq_st_judge(&s)));

  s = ready();
  s.setup_ap = 1;  // 설정 모드 AP 중: 공유기엔 붙어 있어도 접속 안 함
  TEST_ASSERT_EQUAL(AQ_ST_WAIT_SETUP_AP, aq_st_judge(&s));
  TEST_ASSERT_EQUAL(AQ_ST_LINK_NO_IP, aq_st_link_of(&s, aq_st_judge(&s)));
  s.sta_connected = 0;
  TEST_ASSERT_EQUAL(AQ_ST_LINK_DOWN, aq_st_link_of(&s, aq_st_judge(&s)));

  s = ready();
  s.sta_connected = 0;
  TEST_ASSERT_EQUAL(AQ_ST_WAIT_STA, aq_st_judge(&s));
  TEST_ASSERT_EQUAL(AQ_ST_LINK_DOWN, aq_st_link_of(&s, aq_st_judge(&s)));

  // exp/st-server-time: 시각은 막지 않음 (추정·모름·깨짐이어도 접속, 틀리면 서버가 시각을 줌)
  s = ready();
  for (uint8_t src : {AQ_ST_CLOCK_ESTIMATED, AQ_ST_CLOCK_NONE, AQ_ST_CLOCK_CLOUD}) {
    s.clock_src = src;
    TEST_ASSERT_EQUAL(AQ_ST_READY, aq_st_judge(&s));
  }
  s.clock_src = AQ_ST_CLOCK_HUB;
  s.epoch = kBuild - 10;
  TEST_ASSERT_EQUAL(AQ_ST_READY, aq_st_judge(&s));
  TEST_ASSERT_EQUAL(AQ_ST_LINK_READY, aq_st_link_of(&s, aq_st_judge(&s)));
  TEST_ASSERT_EQUAL(AQ_ST_TIME_OK, aq_st_judge_time(AQ_ST_CLOCK_CLOUD, kBuild + 1, kBuild));  // 서버 시각 = 확정
}

// 서버 시각 값 검사: 빌드 날짜 앞·20년 넘음·음수는 버림
static void test_server_time_valid() {
  TEST_ASSERT_TRUE(aq_st_server_time_valid(kBuild, kBuild));
  TEST_ASSERT_TRUE(aq_st_server_time_valid(kBuild + 86400, kBuild));
  TEST_ASSERT_FALSE(aq_st_server_time_valid(kBuild - 1, kBuild));
  TEST_ASSERT_FALSE(aq_st_server_time_valid(static_cast<int64_t>(kBuild) + AQ_ST_SERVER_TIME_SPAN_S + 1, kBuild));
  TEST_ASSERT_FALSE(aq_st_server_time_valid(-5, kBuild));
  TEST_ASSERT_FALSE(aq_st_server_time_valid(0, 0));
  TEST_ASSERT_TRUE(aq_st_server_time_valid(1800000000, 0));  // 빌드 날짜 모름: 2023-11 이후
  TEST_ASSERT_EQUAL(AQ_ST_SRV_INVALID, aq_st_port_offer_server_time(kBuild - 1, kBuild, 0));
  TEST_ASSERT_EQUAL_UINT32(0, aq_st_port_server_time_taken());
  TEST_ASSERT_EQUAL(AQ_ST_SRV_TAKEN, aq_st_port_offer_server_time(kBuild + 5, kBuild, 0));  // 이상한 값은 한 번을 안 씀
}

// 한 번 규칙: 접속 시도마다 최대 한 번. 같은 시도에서 또 거절되면 안 받고 오류. 접속 성공(arm) 뒤 새 시도면 다시 한 번
static void test_server_time_once_per_attempt() {
  const uint32_t srv = kBuild + 1000000;
  TEST_ASSERT_EQUAL(AQ_ST_SRV_TAKEN, aq_st_port_offer_server_time(srv, kBuild, 5000));
  uint32_t e = 0;
  TEST_ASSERT_EQUAL(1, aq_st_port_peek_server_time(8000, &e));
  TEST_ASSERT_EQUAL_UINT32(srv + 3, e);  // 받은 뒤 지난 초를 더함
  TEST_ASSERT_EQUAL_UINT32(srv + 3, aq_st_port_sdk_time(kBuild + 50, kBuild, 8000));  // loop가 넣기 전엔 SDK도 서버 값
  // 같은 시도에서 또 거절 (무한 반복 흉내 100번): 한 번도 더 안 받음
  for (int i = 0; i < 100; ++i)
    TEST_ASSERT_EQUAL(AQ_ST_SRV_AGAIN, aq_st_port_offer_server_time(srv + 60 + i, kBuild, 9000 + i));
  TEST_ASSERT_EQUAL(1, aq_st_port_server_time_again());
  TEST_ASSERT_EQUAL_UINT32(1, aq_st_port_server_time_taken());
  TEST_ASSERT_EQUAL(1, aq_st_port_peek_server_time(9000, &e));
  TEST_ASSERT_EQUAL_UINT32(srv + 4, e);  // 첫 값 그대로
  // loop가 우리 시계에 넣음
  aq_st_port_clear_server_time();
  TEST_ASSERT_EQUAL(0, aq_st_port_peek_server_time(9000, &e));
  TEST_ASSERT_EQUAL_UINT32(srv + 4, aq_st_port_sdk_time(srv + 4, kBuild, 9000));  // 이제 우리 시계
  // 접속 성공 → 다음 시도에서 다시 한 번
  aq_st_port_arm_server_time();
  TEST_ASSERT_EQUAL(0, aq_st_port_server_time_again());
  TEST_ASSERT_EQUAL(AQ_ST_SRV_TAKEN, aq_st_port_offer_server_time(srv + 7200, kBuild, 20000));
  TEST_ASSERT_EQUAL(AQ_ST_SRV_AGAIN, aq_st_port_offer_server_time(srv + 7201, kBuild, 21000));
  TEST_ASSERT_EQUAL_UINT32(2, aq_st_port_server_time_taken());
}

// 일부러 오래된 시각 (exp/st-ntp): SDK만 봄, 서버가 답하거나(offer) 접속되면(arm) 끝 → 다음 시도는 아는 시각
static void test_fake_time() {
  const uint32_t fake = kBuild - 7 * 86400;
  TEST_ASSERT_EQUAL(0, aq_st_port_fake_time_active());
  aq_st_port_set_fake_time(fake);
  TEST_ASSERT_EQUAL(1, aq_st_port_fake_time_active());
  TEST_ASSERT_EQUAL_UINT32(fake, aq_st_port_sdk_time(kBuild + 500, kBuild, 1000));  // 우리 시계보다 앞섬
  // 서버가 거절하며 시각을 줌 → 받은 시각, 가짜는 끝
  TEST_ASSERT_EQUAL(AQ_ST_SRV_TAKEN, aq_st_port_offer_server_time(kBuild + 900, kBuild, 2000));
  TEST_ASSERT_EQUAL(0, aq_st_port_fake_time_active());
  TEST_ASSERT_EQUAL_UINT32(kBuild + 901, aq_st_port_sdk_time(kBuild + 500, kBuild, 3000));
  aq_st_port_clear_server_time();
  TEST_ASSERT_EQUAL_UINT32(kBuild + 500, aq_st_port_sdk_time(kBuild + 500, kBuild, 3000));
  // 직결 시작(arm)은 가짜를 그대로 둠, 거절 없이 접속(CLOUD_CONNECTED → clear) → 끝 (추정 그대로)
  aq_st_port_set_fake_time(fake);
  aq_st_port_arm_server_time();
  TEST_ASSERT_EQUAL(1, aq_st_port_fake_time_active());
  aq_st_port_clear_fake_time();
  TEST_ASSERT_EQUAL(0, aq_st_port_fake_time_active());
  // 이상한 값으로 답해도 가짜는 끝
  aq_st_port_set_fake_time(fake);
  TEST_ASSERT_EQUAL(AQ_ST_SRV_INVALID, aq_st_port_offer_server_time(5, kBuild, 0));
  TEST_ASSERT_EQUAL(0, aq_st_port_fake_time_active());
  // loop가 시간 초과로 거둠
  aq_st_port_set_fake_time(fake);
  aq_st_port_clear_fake_time();
  TEST_ASSERT_EQUAL_UINT32(kBuild + 500, aq_st_port_sdk_time(kBuild + 500, kBuild, 3000));
  TEST_ASSERT_EQUAL(AQ_ST_TIME_OK, aq_st_judge_time(AQ_ST_CLOCK_NTP, kBuild + 1, kBuild));
}

// SDK가 보는 시각: 우리 시계(빌드 날짜 이후) > 빌드 날짜 + 켠 뒤 초. 시스템 시계는 바꾸지 않음
static void test_sdk_time_fallback() {
  TEST_ASSERT_EQUAL_UINT32(kBuild + 777, aq_st_port_sdk_time(kBuild + 777, kBuild, 1000));  // 확정·추정 그대로
  TEST_ASSERT_EQUAL_UINT32(kBuild + 12, aq_st_port_sdk_time(12, kBuild, 12345));            // 모름: 빌드 날짜 + 12초
  TEST_ASSERT_EQUAL_UINT32(kBuild + 12, aq_st_port_sdk_time(kBuild - 1, kBuild, 12345));    // 깨짐도 같음
  TEST_ASSERT_EQUAL_UINT32(1700000000u + 2, aq_st_port_sdk_time(0, 0, 2000));                // 빌드 날짜도 모름
}

static void test_reason_keys() {
  for (int r = AQ_ST_READY; r <= AQ_ST_WAIT_TIME_BAD; ++r)
    TEST_ASSERT_TRUE(strcmp(aq_st_reason_key(static_cast<aq_st_reason>(r)), "?") != 0);
  TEST_ASSERT_EQUAL_STRING("time_estimated", aq_st_reason_key(AQ_ST_WAIT_TIME_ESTIMATED));
}

static void test_fs_policy() {
  TEST_ASSERT_EQUAL(AQ_ST_FS_DROP, aq_st_fs_policy_of("IotAPPASS"));  // Wi-Fi 비밀번호는 저장 안 함
  TEST_ASSERT_EQUAL(AQ_ST_FS_SEALED, aq_st_fs_policy_of("DeviceID"));
  TEST_ASSERT_EQUAL(AQ_ST_FS_DENY, aq_st_fs_policy_of("PrivateKey"));
  TEST_ASSERT_EQUAL(AQ_ST_FS_DENY, aq_st_fs_policy_of("DeviceCert"));
  TEST_ASSERT_EQUAL(AQ_ST_FS_PLAIN, aq_st_fs_policy_of("ServerURL"));
  TEST_ASSERT_EQUAL(AQ_ST_FS_PLAIN, aq_st_fs_policy_of("WifiProvStatus"));
  TEST_ASSERT_EQUAL(AQ_ST_FS_SEALED, aq_st_fs_policy_of("SomethingNew"));
  TEST_ASSERT_EQUAL(AQ_ST_FS_DENY, aq_st_fs_policy_of(nullptr));
  // SDK가 쓰는 이름은 모두 NVS 키 길이 안 (15자)
  const char* names[] = {"WifiProvStatus", "IotAPSSID", "IotAPPASS", "IotAPBSSID", "IotAPAuthType", "IotAPHidden",
                         "CloudProvStatus", "ServerURL", "ServerPort", "Label", "DeviceID", "MiscInfo"};
  for (const char* n : names) TEST_ASSERT_TRUE_MESSAGE(aq_st_fs_name_ok(n), n);
  TEST_ASSERT_FALSE(aq_st_fs_name_ok(""));
  TEST_ASSERT_FALSE(aq_st_fs_name_ok("ThisNameIsTooLong"));
  TEST_ASSERT_FALSE(aq_st_fs_name_ok(nullptr));
}

static void test_shared_state() {
  aq_st_snapshot out;
  aq_st_port_get(&out);
  TEST_ASSERT_EQUAL(0, out.valid);

  aq_st_snapshot s = ready();
  s.valid = 0;  // publish가 valid를 채움
  memset(s.ssid, 'x', sizeof s.ssid);  // 끝 NUL 없음 → publish가 자름
  aq_st_port_publish(&s);
  aq_st_port_get(&out);
  TEST_ASSERT_EQUAL(1, out.valid);
  TEST_ASSERT_EQUAL(32u, strlen(out.ssid));
  TEST_ASSERT_EQUAL(-60, out.rssi);

  aq_st_port_set_last_reason(AQ_ST_WAIT_TIME_UNKNOWN);
  TEST_ASSERT_EQUAL(AQ_ST_WAIT_TIME_UNKNOWN, aq_st_port_last_reason());
}

static void test_server_time_not_applied() {
  TEST_ASSERT_EQUAL_UINT32(0, aq_st_port_server_time_count());
  aq_st_port_note_server_time(1000, 1003);
  TEST_ASSERT_EQUAL_INT32(3, aq_st_port_server_skew_s());
  aq_st_port_note_server_time(5000000000LL, 0);  // 넘치면 끝값
  TEST_ASSERT_EQUAL_INT32(INT32_MIN, aq_st_port_server_skew_s());
  TEST_ASSERT_EQUAL_UINT32(2, aq_st_port_server_time_count());
}

static void test_reboot_request() {
  TEST_ASSERT_EQUAL(0, aq_st_port_take_reboot());
  aq_st_port_request_reboot(1);
  aq_st_port_request_reboot(2);  // 먼저 온 것 유지
  TEST_ASSERT_EQUAL(1, aq_st_port_take_reboot());
  TEST_ASSERT_EQUAL(0, aq_st_port_take_reboot());
}

static size_t fakeSeal(const uint8_t* in, size_t n, uint8_t* out, size_t cap) {
  if (cap < n + AQ_ST_SEAL_OVERHEAD) return 0;
  memset(out, 0xAA, AQ_ST_SEAL_OVERHEAD);
  memcpy(out + AQ_ST_SEAL_OVERHEAD, in, n);
  return n + AQ_ST_SEAL_OVERHEAD;
}

static void test_crypto_hooks() {
  TEST_ASSERT_NULL(aq_st_port_seal_fn());
  TEST_ASSERT_NULL(aq_st_port_open_fn());
  aq_st_port_set_crypto(fakeSeal, fakeSeal);
  TEST_ASSERT_TRUE(aq_st_port_seal_fn() == fakeSeal);
  aq_st_port_reset();
  TEST_ASSERT_NULL(aq_st_port_seal_fn());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_time_judge);
  RUN_TEST(test_judge_order_and_link);
  RUN_TEST(test_reason_keys);
  RUN_TEST(test_fs_policy);
  RUN_TEST(test_shared_state);
  RUN_TEST(test_server_time_not_applied);
  RUN_TEST(test_server_time_valid);
  RUN_TEST(test_server_time_once_per_attempt);
  RUN_TEST(test_sdk_time_fallback);
  RUN_TEST(test_fake_time);
  RUN_TEST(test_reboot_request);
  RUN_TEST(test_crypto_hooks);
  return UNITY_END();
}
