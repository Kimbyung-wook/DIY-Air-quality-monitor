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

void test_revert_sets_notice_once() {
  Record r;
  bool rev = true;
  onBoot(&r, "A", false, &rev);
  TEST_ASSERT_FALSE(rev);
  onBoot(&r, "B", true, &rev);
  TEST_ASSERT_FALSE(rev);
  TEST_ASSERT_FALSE(r.notice);
  onBoot(&r, "A", false, &rev);
  TEST_ASSERT_TRUE(rev);
  TEST_ASSERT_TRUE(r.notice);
  r.notice = false;  // 화면에 보임 → 저장
  TEST_ASSERT_FALSE(onBoot(&r, "A", false, &rev));  // 다시 켜도 안내·되돌림 줄 없음
  TEST_ASSERT_FALSE(rev);
  TEST_ASSERT_FALSE(r.notice);
  TEST_ASSERT_EQUAL_STRING("B", r.reverted);  // 기기 정보에는 남음
}

void test_confirm_clears_notice() {
  Record r;
  onBoot(&r, "A", false);
  onBoot(&r, "B", true);
  onBoot(&r, "A", false);
  onBoot(&r, "C", true);
  onConfirm(&r, "C");
  TEST_ASSERT_FALSE(r.notice);
  TEST_ASSERT_EQUAL_STRING("", r.reverted);
}

void test_memory_limits() {
  TEST_ASSERT_TRUE(memoryOk(kMinFreeHeap, kMinLargestBlock));
  TEST_ASSERT_FALSE(memoryOk(kMinFreeHeap - 1, kMinLargestBlock));
  TEST_ASSERT_FALSE(memoryOk(kMinFreeHeap, kMinLargestBlock - 1));
  TEST_ASSERT_EQUAL_UINT32(40u * 1024, kMinFreeHeap);
  TEST_ASSERT_EQUAL_UINT32(16u * 1024, kMinLargestBlock);
}

void test_wifi_evidence() {
  TEST_ASSERT_TRUE(wifiEvidence(WifiEv::Connected, 0));
  TEST_ASSERT_TRUE(wifiEvidence(WifiEv::GotIp, 0));
  TEST_ASSERT_TRUE(wifiEvidence(WifiEv::ScanDone, 0));    // 찾은 AP 0개도 같은 성공
  TEST_ASSERT_FALSE(wifiEvidence(WifiEv::ScanDone, 1));   // 검색 실패
  TEST_ASSERT_TRUE(wifiEvidence(WifiEv::Disconnected, 201));  // NO_AP_FOUND = 밖에 나와 공유기 없음
  TEST_ASSERT_TRUE(wifiEvidence(WifiEv::Disconnected, 202));  // 비밀번호 틀림 = 공유기와 주고받음
  TEST_ASSERT_TRUE(wifiEvidence(WifiEv::Disconnected, 15));
  TEST_ASSERT_FALSE(wifiEvidence(WifiEv::Disconnected, 8));   // 우리가 끊음 (ASSOC_LEAVE)
  TEST_ASSERT_FALSE(wifiEvidence(WifiEv::Other, 0));
}

void test_gate_needs_memory_and_wifi_for_hold() {
  Gate g;
  TEST_ASSERT_FALSE(g.ready(1000, true, true));  // Wi-Fi 기능 아직 모름
  TEST_ASSERT_FALSE(g.running());
  g.wifiProven();
  TEST_ASSERT_FALSE(g.ready(2000, true, true));
  TEST_ASSERT_FALSE(g.ready(2000 + kHoldMs - 1, true, true));
  TEST_ASSERT_TRUE(g.ready(2000 + kHoldMs, true, true));
}

void test_gate_memory_drop_restarts_count() {
  Gate g;
  g.wifiProven();
  g.ready(0, true, true);
  TEST_ASSERT_FALSE(g.ready(50000, false, true));  // 메모리 부족 → 다시 셈
  TEST_ASSERT_FALSE(g.ready(51000, true, true));
  TEST_ASSERT_FALSE(g.ready(51000 + kHoldMs - 1, true, true));
  TEST_ASSERT_TRUE(g.ready(51000 + kHoldMs, true, true));
}

void test_gate_wifi_latched_when_disconnected_later() {
  Gate g;
  g.wifiProven();  // 한 번 통과 (예: 밖에서 NO_AP_FOUND)
  g.ready(0, true, true);
  TEST_ASSERT_TRUE(g.ready(kHoldMs, true, true));  // 연결은 끝까지 없어도 됨
}

void test_gate_wifi_off_by_user() {
  Gate g;
  TEST_ASSERT_FALSE(g.ready(0, true, false));
  TEST_ASSERT_TRUE(g.ready(kHoldMs, true, false));
  Gate h;
  h.ready(0, false, false);  // 메모리는 여전히 봄
  TEST_ASSERT_FALSE(h.ready(kHoldMs, false, false));
}

void test_give_up_leaves_room() {
  // 확정은 늦어도 증거 kScanAfterMs + 검색 몇 번 + kHoldMs 안. 포기 시간이 그보다 넉넉해야 함
  TEST_ASSERT_TRUE(kScanAfterMs + 3 * kScanEveryMs + kHoldMs < kGiveUpMs);
  TEST_ASSERT_EQUAL_UINT32(180000, kGiveUpMs);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_first_boot_records_current);
  RUN_TEST(test_update_confirmed);
  RUN_TEST(test_reverted_is_recorded_until_next_confirm);
  RUN_TEST(test_long_version_is_not_seen_as_revert);
  RUN_TEST(test_revert_sets_notice_once);
  RUN_TEST(test_confirm_clears_notice);
  RUN_TEST(test_memory_limits);
  RUN_TEST(test_wifi_evidence);
  RUN_TEST(test_gate_needs_memory_and_wifi_for_hold);
  RUN_TEST(test_gate_memory_drop_restarts_count);
  RUN_TEST(test_gate_wifi_latched_when_disconnected_later);
  RUN_TEST(test_gate_wifi_off_by_user);
  RUN_TEST(test_give_up_leaves_room);
  return UNITY_END();
}
