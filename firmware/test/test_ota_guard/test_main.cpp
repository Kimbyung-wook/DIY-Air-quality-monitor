// lib/ota_guard: OTA 자동 복구 판단과 버전 기록
#include <unity.h>

#include "ota_guard.h"

using namespace otag;

void setUp() {}
void tearDown() {}

void test_first_boot_records_current() {
  Record r;
  TEST_ASSERT_TRUE(onBoot(&r, "A", false));
  TEST_ASSERT_EQUAL_STRING("A", r.current);
  TEST_ASSERT_EQUAL_STRING("", r.previous);
  TEST_ASSERT_FALSE(onBoot(&r, "A", false));  // 같은 펌웨어 재부팅은 다시 쓰지 않음
}

void test_update_confirmed() {
  Record r;
  onBoot(&r, "A", false);
  TEST_ASSERT_TRUE(onBoot(&r, "B", true));
  TEST_ASSERT_EQUAL_STRING("A", r.current);
  TEST_ASSERT_EQUAL_STRING("B", r.trial);
  onConfirm(&r, "B");
  TEST_ASSERT_EQUAL_STRING("B", r.current);
  TEST_ASSERT_EQUAL_STRING("A", r.previous);
  TEST_ASSERT_EQUAL_STRING("", r.trial);
  TEST_ASSERT_EQUAL_STRING("", r.reverted);
}

void test_reverted_is_recorded_until_next_confirm() {
  Record r;
  onBoot(&r, "A", false);
  onBoot(&r, "B", true);
  TEST_ASSERT_TRUE(onBoot(&r, "A", false));  // 부트로더가 되돌림
  TEST_ASSERT_EQUAL_STRING("A", r.current);
  TEST_ASSERT_EQUAL_STRING("B", r.reverted);
  TEST_ASSERT_EQUAL_STRING("", r.trial);
  onBoot(&r, "A", false);
  TEST_ASSERT_EQUAL_STRING("B", r.reverted);
  onBoot(&r, "C", true);
  onConfirm(&r, "C");
  TEST_ASSERT_EQUAL_STRING("", r.reverted);
  TEST_ASSERT_EQUAL_STRING("A", r.previous);
}

void test_long_version_is_not_seen_as_revert() {
  const char* v = "0.4.1-abcd-very-long-development-name";
  Record r;
  onBoot(&r, v, true);
  onBoot(&r, v, false);
  TEST_ASSERT_EQUAL_STRING("", r.reverted);
}

void test_gate_needs_uptime_and_steady_wifi() {
  Gate g;
  TEST_ASSERT_FALSE(g.ready(5000, true, true));
  TEST_ASSERT_FALSE(g.ready(kMinUpMs - 1, true, true));
  TEST_ASSERT_TRUE(g.ready(kMinUpMs, true, true));
  TEST_ASSERT_FALSE(g.ready(100000, true, false));  // 끊기면 다시 셈
  TEST_ASSERT_FALSE(g.ready(101000, true, true));
  TEST_ASSERT_FALSE(g.ready(101000 + kWifiHoldMs - 1, true, true));
  TEST_ASSERT_TRUE(g.ready(101000 + kWifiHoldMs, true, true));
}

void test_gate_wifi_off_by_user() {
  Gate g;
  TEST_ASSERT_FALSE(g.ready(kMinUpMs - 1, false, false));
  TEST_ASSERT_TRUE(g.ready(kMinUpMs, false, false));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_first_boot_records_current);
  RUN_TEST(test_update_confirmed);
  RUN_TEST(test_reverted_is_recorded_until_next_confirm);
  RUN_TEST(test_long_version_is_not_seen_as_revert);
  RUN_TEST(test_gate_needs_uptime_and_steady_wifi);
  RUN_TEST(test_gate_wifi_off_by_user);
  return UNITY_END();
}
