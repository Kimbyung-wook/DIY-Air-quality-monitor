// sensors::Readings → ui::Snapshot, 센서 허브 → /api/info·FRC 응답 (native): pio test -e native -f test_bridge
#include <unity.h>

#include <cmath>
#include <cstring>

#include "fake_bus.h"
#include "info_bridge.h"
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

void test_frc_status_and_request_mapping() {
  TEST_ASSERT_EQUAL_STRING("none", bridge::frcStatusKey(sensors::FrcResult::None));
  TEST_ASSERT_EQUAL_STRING("running", bridge::frcStatusKey(sensors::FrcResult::Running));
  TEST_ASSERT_EQUAL_STRING("done", bridge::frcStatusKey(sensors::FrcResult::Done));
  TEST_ASSERT_EQUAL_STRING("failed", bridge::frcStatusKey(sensors::FrcResult::Failed));
  TEST_ASSERT_EQUAL(static_cast<int>(api::FrcStart::Accepted),
                    static_cast<int>(bridge::toFrcStart(sensors::FrcRequest::Accepted)));
  TEST_ASSERT_EQUAL(static_cast<int>(api::FrcStart::NotRunning),
                    static_cast<int>(bridge::toFrcStart(sensors::FrcRequest::NotRunning)));
  TEST_ASSERT_EQUAL(static_cast<int>(api::FrcStart::TooSoon),
                    static_cast<int>(bridge::toFrcStart(sensors::FrcRequest::TooSoon)));
  TEST_ASSERT_EQUAL(static_cast<int>(api::FrcStart::Busy),
                    static_cast<int>(bridge::toFrcStart(sensors::FrcRequest::Busy)));
  TEST_ASSERT_EQUAL(static_cast<int>(api::FrcStart::BadValue),
                    static_cast<int>(bridge::toFrcStart(sensors::FrcRequest::BadValue)));
}

void test_info_filled_from_hub() {
  sensors::FakeI2c bus;  // 장치 없음 → 드라이버마다 NACK 통계가 쌓임
  sensors::HubConfig cfg;
  cfg.fan_clean_days = 14;
  cfg.fan_clean.since_s = 3600;
  cfg.fan_clean.last_epoch = 1704067200u;
  cfg.fan_clean.ever = true;
  sensors::SensorHub hub(bus, nullptr, cfg);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 5000; t += 10) hub.poll(t);

  api::InfoExtra x;
  x.tz_offset_min = -180;  // 허브가 안 건드리는 칸은 그대로
  x.hub_registered = true;
  bridge::fillInfoFromHub(hub, &x);
  TEST_ASSERT_EQUAL_STRING("none", x.frc_status);
  TEST_ASSERT_EQUAL(0, x.frc_correction_ppm);
  TEST_ASSERT_EQUAL(14, x.fan_clean.days);
  TEST_ASSERT_EQUAL_UINT32(1704067200u, x.fan_clean.last_epoch);
  TEST_ASSERT_EQUAL_UINT32(hub.fanClean().since_s, x.fan_clean.since_s);
  TEST_ASSERT_FALSE(x.fan_clean.running);
  const sensors::DriverStats* st[3] = {&hub.sen68().stats(), &hub.scd41().stats(), &hub.sht45().stats()};
  uint32_t nack = 0;
  for (int i = 0; i < 3; ++i) {
    TEST_ASSERT_EQUAL_UINT32(st[i]->ok, x.link[i].ok);
    TEST_ASSERT_EQUAL_UINT32(st[i]->nack, x.link[i].nack);
    TEST_ASSERT_EQUAL_UINT32(st[i]->crc, x.link[i].crc);
    TEST_ASSERT_EQUAL_UINT32(st[i]->timeout, x.link[i].timeout);
    TEST_ASSERT_EQUAL_UINT32(st[i]->restarts, x.link[i].restarts);
    nack += x.link[i].nack;
  }
  TEST_ASSERT_TRUE(nack > 0);  // 시험이 빈 값만 비교하지 않게
  TEST_ASSERT_EQUAL_UINT32(0, x.link[3].ok);  // ZE07 없음
  TEST_ASSERT_EQUAL_UINT32(0, x.link[3].nack);
  TEST_ASSERT_EQUAL_UINT32(hub.recoveries(), x.i2c_recoveries);
  TEST_ASSERT_EQUAL_UINT32(0, x.ze07_frames);
  TEST_ASSERT_EQUAL(-180, x.tz_offset_min);
  TEST_ASSERT_TRUE(x.hub_registered);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_values_states_and_raw_are_copied);
  RUN_TEST(test_frc_status_and_request_mapping);
  RUN_TEST(test_info_filled_from_hub);
  return UNITY_END();
}
