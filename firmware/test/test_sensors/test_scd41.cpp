// test_sensors: SCD41 드라이버
#include "sensor_test_util.h"

// ---- SCD41 -------------------------------------------------------------------

void test_scd41_init_sequence_and_measure() {
  FakeI2c bus;
  fakeScd41(bus);
  Readings r;
  Scd41Driver d(bus, r);
  d.setAltitude(120);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 2000);
  const FakeI2c::Device& dev = bus.device(Scd41Driver::kAddr);
  const std::vector<uint16_t> c = dev.commands();
  TEST_ASSERT_TRUE(c.size() >= 6);
  TEST_ASSERT_EQUAL_HEX16(0x3F86, c[0]);
  TEST_ASSERT_EQUAL_HEX16(0x2427, c[1]);
  TEST_ASSERT_EQUAL_HEX16(0x2416, c[2]);
  TEST_ASSERT_EQUAL_HEX16(0x3682, c[3]);
  TEST_ASSERT_EQUAL_HEX16(0x202F, c[4]);
  TEST_ASSERT_EQUAL_HEX16(0x21AC, c[5]);  // 저전력 주기 측정
  TEST_ASSERT_EQUAL(120, dev.lastArg(0x2427));
  TEST_ASSERT_EQUAL(1, dev.lastArg(0x2416));
  TEST_ASSERT_EQUAL(0, dev.countCommand(0x3615));  // EEPROM 저장 안 함
  TEST_ASSERT_EQUAL(0, dev.countCommand(0x2445));  // ASC 기간은 기본값 (30초 모드도 시간 기준)
  TEST_ASSERT_EQUAL_STRING("SCD41", r.scd41_variant);
  TEST_ASSERT_TRUE(r.scd41_serial == 0xF8969F073BB7ull);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Warmup), static_cast<int>(d.state()));
  run(d, t, 8000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 500.0f, r.co2_ppm);
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 25.0f, r.scd41_temp_c);
  TEST_ASSERT_EQUAL_UINT16(500, r.raw.scd41[0]);
}

void test_scd41_warmup_until_data() {
  FakeI2c bus;
  fakeScd41(bus);
  bus.device(Scd41Driver::kAddr).respondWords(0xE4B8, {0x8000});  // 아직 준비 안 됨
  Readings r;
  Scd41Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 25000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Warmup), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(isnan(r.co2_ppm));
  bus.device(Scd41Driver::kAddr).respondWords(0xE4B8, {0x8006});
  run(d, t, 32000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
}

// CO2 예열: 두 번째 유효 값까지 (DEC-SEN-10)
void test_scd41_warmup_until_second_reading() {
  FakeI2c bus;
  fakeScd41(bus);
  Readings r;
  Scd41Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 2000);
  TEST_ASSERT_TRUE(r.warm_until_ms[kWarmCo2] > 30000);
  run(d, t, 8000);  // 첫 값 (5초 뒤)
  TEST_ASSERT_FALSE(isnan(r.co2_ppm));
  TEST_ASSERT_TRUE(r.warm_until_ms[kWarmCo2] != 0);
  run(d, t, 13000);  // 두 번째 값
  TEST_ASSERT_EQUAL_UINT32(0, r.warm_until_ms[kWarmCo2]);
}

void test_scd41_old_firmware_variant_unknown() {
  FakeI2c bus;
  fakeScd41(bus);
  bus.device(Scd41Driver::kAddr).responses.erase(0x202F);  // 명령은 받지만 응답 없음
  Readings r;
  Scd41Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 8000);
  TEST_ASSERT_EQUAL_STRING("?", r.scd41_variant);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
}

void test_scd41_frc() {
  FakeI2c bus;
  fakeScd41(bus);
  Readings r;
  Scd41Driver d(bus, r);
  uint32_t t = 0;
  TEST_ASSERT_EQUAL(static_cast<int>(FrcRequest::NotRunning), static_cast<int>(d.forceRecalibration(420, t)));
  d.begin(t);
  run(d, t, 60000);
  TEST_ASSERT_EQUAL(static_cast<int>(FrcRequest::TooSoon), static_cast<int>(d.forceRecalibration(420, t)));
  TEST_ASSERT_EQUAL(static_cast<int>(FrcRequest::BadValue), static_cast<int>(d.forceRecalibration(100, t)));
  // 범위 경계 400~2000 (메뉴·API와 같음): 399·2001 거부, 400·2000은 범위 검사 통과 (여기선 아직 3분 전 → TooSoon)
  TEST_ASSERT_EQUAL(static_cast<int>(FrcRequest::BadValue), static_cast<int>(d.forceRecalibration(399, t)));
  TEST_ASSERT_EQUAL(static_cast<int>(FrcRequest::TooSoon), static_cast<int>(d.forceRecalibration(400, t)));
  TEST_ASSERT_EQUAL(static_cast<int>(FrcRequest::TooSoon), static_cast<int>(d.forceRecalibration(2000, t)));
  TEST_ASSERT_EQUAL(static_cast<int>(FrcRequest::BadValue), static_cast<int>(d.forceRecalibration(2001, t)));
  run(d, t, 200000);
  TEST_ASSERT_EQUAL(static_cast<int>(FrcRequest::Accepted), static_cast<int>(d.forceRecalibration(420, t)));
  TEST_ASSERT_EQUAL(static_cast<int>(FrcRequest::Busy), static_cast<int>(d.forceRecalibration(420, t)));
  run(d, t, 203000);
  TEST_ASSERT_EQUAL(static_cast<int>(FrcResult::Done), static_cast<int>(d.frcResult().status));
  TEST_ASSERT_EQUAL_INT16(-50, d.frcResult().correction_ppm);
  const FakeI2c::Device& dev = bus.device(Scd41Driver::kAddr);
  TEST_ASSERT_EQUAL(420, dev.lastArg(0x362F));
  // FRC 바로 앞 명령은 stop_periodic_measurement
  const std::vector<uint16_t> c = dev.commands();
  size_t i = 0;
  while (i < c.size() && c[i] != 0x362F) ++i;
  TEST_ASSERT_TRUE(i > 0 && i < c.size());
  TEST_ASSERT_EQUAL_HEX16(0x3F86, c[i - 1]);
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x21AC));  // 측정 다시 시작
  run(d, t, 215000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
}

void test_scd41_frc_failed() {
  FakeI2c bus;
  fakeScd41(bus);
  bus.device(Scd41Driver::kAddr).respondWords(0x362F, {0xFFFF});
  Readings r;
  Scd41Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 190000);
  TEST_ASSERT_EQUAL(static_cast<int>(FrcRequest::Accepted), static_cast<int>(d.forceRecalibration(420, t)));
  run(d, t, 193000);
  TEST_ASSERT_EQUAL(static_cast<int>(FrcResult::Failed), static_cast<int>(d.frcResult().status));
}

void test_scd41_crc_and_nack() {
  FakeI2c bus;
  fakeScd41(bus);
  Readings r;
  Scd41Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 8000);
  bus.device(Scd41Driver::kAddr).corrupt_reads = 1;
  run(d, t, 14000);
  TEST_ASSERT_EQUAL_UINT32(1, d.stats().crc);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  bus.device(Scd41Driver::kAddr).nack_writes = 100;
  run(d, t, 30000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Error), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(isnan(r.co2_ppm));
}

void test_scd41_timeout() {
  FakeI2c bus;
  fakeScd41(bus);
  Readings r;
  Scd41Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 8000);
  bus.device(Scd41Driver::kAddr).respondWords(0xE4B8, {0x8000});
  run(d, t, 8000 + 3 * 70000 + 1000);
  TEST_ASSERT_TRUE(d.stats().timeout >= 3);
  // 3번째 타임아웃 → Error(값 NAN) → 5초 뒤 초기화부터 다시 → 값이 올 때까지 Warmup
  TEST_ASSERT_TRUE(d.stats().restarts >= 1);
  TEST_ASSERT_TRUE(isnan(r.co2_ppm));
  TEST_ASSERT_TRUE(d.state() == State::Error || d.state() == State::Warmup);
}

void test_scd41_missing() {
  FakeI2c bus;
  Readings r;
  Scd41Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 6000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Missing), static_cast<int>(d.state()));
}

void test_scd41_altitude_change_restarts() {
  FakeI2c bus;
  fakeScd41(bus);
  Readings r;
  Scd41Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 8000);
  d.setAltitude(300);
  run(d, t, 14000);  // 다음 준비 확인 시점(최대 5초 뒤)에 측정을 멈추고 다시 설정
  const FakeI2c::Device& dev = bus.device(Scd41Driver::kAddr);
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x3F86));
  TEST_ASSERT_EQUAL(300, dev.lastArg(0x2427));
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x21AC));
}
