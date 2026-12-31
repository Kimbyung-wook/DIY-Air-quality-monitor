// test_sensors: SensorHub 기본
#include "sensor_test_util.h"

// ---- SensorHub ---------------------------------------------------------------


void test_hub_all_sensors() {
  FakeI2c bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  FakeStream s;
  HubConfig cfg;
  cfg.ze07_preheat_ms = 2000;
  cfg.altitude_m = 50;
  cfg.sen68_temp_offset_c = -1.0f;
  SensorHub hub(bus, &s, cfg);
  g_changes.clear();
  hub.setStateListener(onChange, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 10000; t += 10) {
    if (t % 1000 == 0) s.push(ze07Frame(12));
    hub.poll(t);
  }
  const Readings& r = hub.readings();
  for (int i = 0; i < kCount; ++i) TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(r.state[i]));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 500.0f, r.co2_ppm);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 5.1f, r.pm25);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.0f, r.temp_c);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 1.2f, r.co_ppm);
  TEST_ASSERT_EQUAL(50, bus.device(Scd41Driver::kAddr).lastArg(0x2427));
  TEST_ASSERT_EQUAL(static_cast<long>(static_cast<uint16_t>(-200)), bus.device(Sen68Driver::kAddr).lastArg(0x60B2));
  // 상태 변화 알림: 모든 센서가 Ok에 도달했음
  int ok = 0;
  for (size_t i = 0; i < g_changes.size(); ++i) ok += g_changes[i].to == State::Ok;
  TEST_ASSERT_EQUAL(kCount, ok);
  TEST_ASSERT_EQUAL(1, bus.recover_count);  // 부팅 때 한 번 (begin)
  TEST_ASSERT_EQUAL_UINT32(0, hub.recoveries());  // 화면 "버스 복구 N회"에는 안 셈

  // SHT45 끊김 → Error 알림 + 버스 복구 1번
  g_changes.clear();
  bus.device(Sht45Driver::kAddr).present = false;
  for (; t < 20000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Error), static_cast<int>(hub.readings().state[kSht45]));
  bool saw = false;
  for (size_t i = 0; i < g_changes.size(); ++i)
    saw |= g_changes[i].id == kSht45 && g_changes[i].from == State::Ok && g_changes[i].to == State::Error;
  TEST_ASSERT_TRUE(saw);
  TEST_ASSERT_TRUE(bus.recover_count >= 2 && bus.recover_count <= 3);  // 부팅 1번 + 10초에 최대 1번
}

void test_hub_scan() {
  FakeI2c bus;
  fakeSen68(bus);
  fakeScd41(bus);
  bus.device(0x45);  // 예상 밖 장치 (SHT4x 주소 B형)
  SensorHub hub(bus, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 8000; t += 10) hub.poll(t);
  const I2cScanResult res = hub.scanI2c();
  TEST_ASSERT_EQUAL(3, res.n_found);
  TEST_ASSERT_EQUAL_HEX8(0x45, res.found[0]);
  TEST_ASSERT_EQUAL_HEX8(0x62, res.found[1]);
  TEST_ASSERT_EQUAL_HEX8(0x6B, res.found[2]);
  TEST_ASSERT_FALSE(res.expected[0].found);  // SHT45 없음
  TEST_ASSERT_EQUAL(static_cast<int>(State::Missing), static_cast<int>(res.expected[0].state));
  TEST_ASSERT_TRUE(res.expected[1].found);
  TEST_ASSERT_EQUAL_STRING("SCD41", res.expected[1].model);
  TEST_ASSERT_EQUAL_STRING("F8969F073BB7", res.expected[1].serial);
  TEST_ASSERT_EQUAL_STRING("SEN68", res.expected[2].model);
  TEST_ASSERT_EQUAL_STRING("0123456789ABCDEF", res.expected[2].serial);
  TEST_ASSERT_EQUAL_STRING("", res.expected[0].model);  // SHT45 없음
  TEST_ASSERT_EQUAL_STRING("", res.expected[0].serial);
  TEST_ASSERT_EQUAL(0, bus.device(Scd41Driver::kAddr).pings);  // 동작 중인 센서는 ping 안 함
  TEST_ASSERT_EQUAL(1, bus.device(0x45).pings);
  TEST_ASSERT_EQUAL_STRING("SEN68", describeI2cAddr(0x6B));
  TEST_ASSERT_EQUAL_STRING("SHT45", describeI2cAddr(0x44));
  TEST_ASSERT_EQUAL_STRING("SCD41", describeI2cAddr(0x62));
  TEST_ASSERT_EQUAL_STRING(i2c_check::guessUnexpected(0x45), describeI2cAddr(0x45));  // 짐작 목록
  TEST_ASSERT_EQUAL_STRING(i2c_check::guessUnexpected(0x10), describeI2cAddr(0x10));  // 옛 설계 VEML7700
  TEST_ASSERT_EQUAL_STRING("예상 밖 장치", describeI2cAddr(0x20));                    // 짐작도 없음
}

// 스캔 예상 주소 = 드라이버 주소 상수 = i2c_check 주소 표 (DES-HW-04), main.cpp 예상 밖 거르기
void test_expected_i2c_addresses_match_drivers() {
  TEST_ASSERT_EQUAL(3, kExpectedI2cCount);
  TEST_ASSERT_EQUAL_HEX8(0x44, kExpectedI2cAddrs[0]);
  TEST_ASSERT_EQUAL_HEX8(0x62, kExpectedI2cAddrs[1]);
  TEST_ASSERT_EQUAL_HEX8(0x6B, kExpectedI2cAddrs[2]);
  TEST_ASSERT_TRUE(isExpectedI2cAddr(Sht45Driver::kAddr));
  TEST_ASSERT_TRUE(isExpectedI2cAddr(Scd41Driver::kAddr));
  TEST_ASSERT_TRUE(isExpectedI2cAddr(Sen68Driver::kAddr));
  TEST_ASSERT_FALSE(isExpectedI2cAddr(0x45));
  TEST_ASSERT_FALSE(isExpectedI2cAddr(0x00));
  size_t n = 0;
  const i2c_check::ExpectedDevice* d = i2c_check::expectedDevices(&n);
  TEST_ASSERT_EQUAL(kExpectedI2cCount, static_cast<int>(n));
  for (size_t i = 0; i < n; ++i) TEST_ASSERT_TRUE(isExpectedI2cAddr(d[i].addr));
  for (int i = 0; i < kExpectedI2cCount; ++i) TEST_ASSERT_NOT_NULL(i2c_check::expectedName(kExpectedI2cAddrs[i]));
}
