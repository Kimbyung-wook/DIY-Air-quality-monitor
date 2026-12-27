// 전압 측정 평균·최저최고·보정·경고 (native): pio test -e native -f test_power
#include <unity.h>

#include <cmath>

#include "power_monitor.h"

using namespace power;

void setUp() {}
void tearDown() {}

void test_one_second_average_times_divider() {
  Channel c(kV5Channel);
  c.update(0);
  c.addPinMv(2480);
  c.addPinMv(2500);
  c.addPinMv(2520);
  TEST_ASSERT_FALSE(c.update(999));
  TEST_ASSERT_TRUE(c.update(1000));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 5.0f, c.value());
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 2500.0f, c.pinMv());
}

void test_no_divider_reads_nan_and_keeps_minmax() {
  Channel c(kV5Channel);
  c.update(0);
  c.addPinMv(2400);
  c.update(1000);
  c.addPinMv(40);  // 분압기 없음 (핀이 거의 0V)
  c.update(2000);
  TEST_ASSERT_TRUE(std::isnan(c.value()));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 4.8f, c.min());
  c.update(3000);  // 샘플 없음
  TEST_ASSERT_TRUE(std::isnan(c.value()));
  TEST_ASSERT_TRUE(std::isnan(c.pinMv()));
}

void test_min_max_since_boot() {
  Channel c(kV33Channel);
  c.update(0);
  const int mv[] = {1650, 1600, 1700, 1640};
  uint32_t t = 0;
  for (int v : mv) {
    c.addPinMv(v);
    c.update(t += 1000);
  }
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 3.28f, c.value());
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 3.2f, c.min());
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 3.4f, c.max());
}

// 무시를 풀 때: 떠 있던 동안의 최저·최고를 버리고 그때부터
void test_reset_min_max() {
  Channel c(kV5Channel);
  c.update(0);
  c.addPinMv(1300);  // 떠 있는 핀이 우연히 유효 범위
  c.update(1000);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 2.6f, c.min());
  c.resetMinMax();
  TEST_ASSERT_TRUE(std::isnan(c.min()) && std::isnan(c.max()));
  c.addPinMv(2500);
  c.update(2000);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 5.0f, c.min());
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 5.0f, c.max());
}

void test_calibration_scale() {
  Channel c(kV5Channel);
  c.update(0);
  c.addPinMv(2450);  // 4.90V로 보임
  c.update(1000);
  TEST_ASSERT_TRUE(c.calibrateTo(5.00f));  // 멀티미터 5.00V
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 5.0f / 4.9f, c.scale());
  c.addPinMv(2450);
  c.update(2000);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 5.0f, c.value());
  TEST_ASSERT_FALSE(c.calibrateTo(9.0f));  // 20% 넘게 다르면 거부
  c.setScale(3.0f);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, c.scale());
}

void test_warnings() {
  TEST_ASSERT_TRUE(v5Low(4.59f));
  TEST_ASSERT_FALSE(v5Low(4.60f));
  TEST_ASSERT_FALSE(v5Low(NAN));
  TEST_ASSERT_TRUE(v33OutOfRange(3.19f));
  TEST_ASSERT_TRUE(v33OutOfRange(3.41f));
  TEST_ASSERT_FALSE(v33OutOfRange(3.30f));
  TEST_ASSERT_FALSE(v33OutOfRange(NAN));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_one_second_average_times_divider);
  RUN_TEST(test_no_divider_reads_nan_and_keeps_minmax);
  RUN_TEST(test_min_max_since_boot);
  RUN_TEST(test_calibration_scale);
  RUN_TEST(test_reset_min_max);
  RUN_TEST(test_warnings);
  return UNITY_END();
}
