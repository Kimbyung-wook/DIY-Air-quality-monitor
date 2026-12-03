// sensors::Readings → ui::Snapshot (native): pio test -e native -f test_bridge
#include <unity.h>

#include <cmath>
#include <cstring>

#include "readings_bridge.h"

void setUp() {}
void tearDown() {}

void test_values_states_and_raw_are_copied() {
  sensors::Readings r;
  r.pm25 = 5.1f;
  r.co2_ppm = 612;
  r.temp_c = 23.4f;
  r.state[sensors::kScd41] = sensors::State::Ok;
  r.state[sensors::kZe07] = sensors::State::Warmup;
  strcpy(r.scd41_variant, "SCD41");
  r.raw.sen68[1] = 51;
  r.raw.scd41[0] = 612;
  r.raw.ze07 = 4;
  r.raw.updated_ms[sensors::kScd41] = 1000;

  ui::Snapshot s;
  s.uptime_s = 77;
  bridge::fillSnapshot(r, &s);
  TEST_ASSERT_EQUAL_FLOAT(5.1f, s.pm25);
  TEST_ASSERT_EQUAL_FLOAT(612, s.co2_ppm);
  TEST_ASSERT_TRUE(std::isnan(s.co_ppm));
  TEST_ASSERT_EQUAL(ui::SensorState::Ok, s.sensors[ui::kScd41]);
  TEST_ASSERT_EQUAL(ui::SensorState::Warmup, s.sensors[ui::kZe07]);
  TEST_ASSERT_EQUAL(ui::SensorState::Missing, s.sensors[ui::kSen68]);
  TEST_ASSERT_EQUAL_STRING("SCD41", s.scd41_variant);
  TEST_ASSERT_EQUAL(51, s.raw_sen68[1]);
  TEST_ASSERT_EQUAL(612, s.raw_scd41[0]);
  TEST_ASSERT_EQUAL(4, s.raw_ze07);
  TEST_ASSERT_TRUE(s.raw_valid[ui::kScd41]);
  TEST_ASSERT_FALSE(s.raw_valid[ui::kSen68]);
  TEST_ASSERT_EQUAL(77, s.uptime_s);  // 센서 밖 값은 그대로
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_values_states_and_raw_are_copied);
  return UNITY_END();
}
