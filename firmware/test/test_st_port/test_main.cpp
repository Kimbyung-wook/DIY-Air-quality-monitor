// lib/st_port: SmartThings SDK 2.4 port 층의 판정 (exp/st24-port, SW PM 개발 2/2 2026-12-28)
#include <string.h>
#include <unity.h>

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

  // 시각 문제는 공유기 연결 뒤에 판정 → SDK에는 "IP 아직" (접속 시도 안 하고 다시 확인)
  s = ready();
  s.clock_src = AQ_ST_CLOCK_ESTIMATED;
  TEST_ASSERT_EQUAL(AQ_ST_WAIT_TIME_ESTIMATED, aq_st_judge(&s));
  TEST_ASSERT_EQUAL(AQ_ST_LINK_NO_IP, aq_st_link_of(&s, aq_st_judge(&s)));
  s.clock_src = AQ_ST_CLOCK_NONE;
  TEST_ASSERT_EQUAL(AQ_ST_WAIT_TIME_UNKNOWN, aq_st_judge(&s));
  s.clock_src = AQ_ST_CLOCK_HUB;
  s.epoch = kBuild - 10;
  TEST_ASSERT_EQUAL(AQ_ST_WAIT_TIME_BAD, aq_st_judge(&s));
  TEST_ASSERT_EQUAL(AQ_ST_LINK_NO_IP, aq_st_link_of(&s, aq_st_judge(&s)));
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
  RUN_TEST(test_reboot_request);
  RUN_TEST(test_crypto_hooks);
  return UNITY_END();
}
