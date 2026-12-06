// lib/sysstat MinMaxWindow (B9 0.3.1, 여유 힙 24시간 최소·최대)
#include <unity.h>

#include "minmax_window.h"

using sysstat::MinMaxWindow;

static const uint32_t kH = MinMaxWindow::kSlotMs;

void setUp() {}
void tearDown() {}

static void test_empty_is_zero() {
  MinMaxWindow w;
  TEST_ASSERT_TRUE(w.empty());
  TEST_ASSERT_EQUAL_UINT32(0, w.min());
  TEST_ASSERT_EQUAL_UINT32(0, w.max());
}

static void test_since_boot_before_24h() {
  MinMaxWindow w;
  w.add(70000, 0);
  w.add(50000, 5 * kH);
  w.add(90000, 23 * kH);
  TEST_ASSERT_FALSE(w.empty());
  TEST_ASSERT_EQUAL_UINT32(50000, w.min());
  TEST_ASSERT_EQUAL_UINT32(90000, w.max());
}

static void test_old_hour_drops_after_24h() {
  MinMaxWindow w;
  w.add(40000, 0);              // 0시간 칸: 낮은 값 (가동시간은 첫 add부터)
  w.add(80000, kH);             // 1시간 칸
  w.add(60000, 23 * kH + 10);   // 23시간 칸: 아직 0시간 칸 포함
  TEST_ASSERT_EQUAL_UINT32(40000, w.min());
  w.add(60000, 24 * kH);        // 24시간 칸 → 0시간 칸 빠짐
  TEST_ASSERT_EQUAL_UINT32(60000, w.min());
  TEST_ASSERT_EQUAL_UINT32(80000, w.max());
  w.add(65000, 25 * kH);        // 1시간 칸도 빠짐
  TEST_ASSERT_EQUAL_UINT32(60000, w.min());
  TEST_ASSERT_EQUAL_UINT32(65000, w.max());
}

static void test_long_gap_clears_all() {
  MinMaxWindow w;
  w.add(10000, 0);
  w.add(99000, kH);
  w.add(55000, 100 * kH);  // 100시간 동안 add 없음 → 옛 칸 모두 빠짐
  TEST_ASSERT_EQUAL_UINT32(55000, w.min());
  TEST_ASSERT_EQUAL_UINT32(55000, w.max());
}

static void test_millis_wrap() {
  MinMaxWindow w;
  const uint32_t start = 0xFFFFFFFFUL - kH / 2;  // 넘침 30분 전
  w.add(30000, start);
  w.add(70000, start + kH);  // 넘침 지나 1시간 뒤 (uint32 넘침)
  TEST_ASSERT_EQUAL_UINT32(30000, w.min());
  TEST_ASSERT_EQUAL_UINT32(70000, w.max());
  w.add(50000, start + 24 * kH);  // 첫 칸 빠짐
  TEST_ASSERT_EQUAL_UINT32(50000, w.min());
  TEST_ASSERT_EQUAL_UINT32(70000, w.max());
}

static void test_every_second_for_30h() {
  // 1초마다 넣음 (실제 쓰임): 값 = 시간 번호 × 1000 + 1000. 30시간 뒤 최근 24칸 = 7~30시간 칸
  MinMaxWindow w;
  for (uint32_t s = 0; s <= 30 * 3600; s += 1) w.add((s / 3600) * 1000 + 1000, s * 1000);
  TEST_ASSERT_EQUAL_UINT32(8000, w.min());   // 7시간 칸
  TEST_ASSERT_EQUAL_UINT32(31000, w.max());  // 30시간 칸
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_empty_is_zero);
  RUN_TEST(test_since_boot_before_24h);
  RUN_TEST(test_old_hour_drops_after_24h);
  RUN_TEST(test_long_gap_clears_all);
  RUN_TEST(test_millis_wrap);
  RUN_TEST(test_every_second_for_30h);
  return UNITY_END();
}
