// test_sensors: 원격 제어 멈춤·허브 동작 배타
#include "sensor_test_util.h"

// ---- 원격 제어 멈춤 (0.4.2) --------------------------------------------------------
// SEN68: stop 0x0104를 실제로 보내고 멈춘 동안 측정 명령 없음 (전류 비교), 오류·재시도·timeout 없음,
// start 0x0021 뒤 PM만 30초 예열, 그 밖엔 stop 없음
void test_sen68_remote_pause() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  const FakeI2c::Device& dev = bus.device(Sen68Driver::kAddr);
  while (!d.startPause(t)) { d.poll(t); t += 10; }
  TEST_ASSERT_TRUE(d.paused());
  TEST_ASSERT_FALSE(d.startPause(t));
  TEST_ASSERT_FALSE(d.startFanCleaning(t, true));  // 멈춘 중 다른 동작 없음
  run(d, t, t + 2000);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x0104));
  TEST_ASSERT_TRUE(d.stopped());
  TEST_ASSERT_TRUE(d.quiet());  // 주기 I2C 점검은 계속
  const int reads = dev.countCommand(0x0467), ready = dev.countCommand(0x0202);
  const DriverStats s0 = d.stats();
  run(d, t, t + 120000);  // 2분 멈춤
  TEST_ASSERT_EQUAL(reads, dev.countCommand(0x0467));
  TEST_ASSERT_EQUAL(ready, dev.countCommand(0x0202));
  TEST_ASSERT_EQUAL(static_cast<int>(State::Warmup), static_cast<int>(d.state()));  // 의도된 멈춤
  TEST_ASSERT_EQUAL_UINT32(s0.timeout, d.stats().timeout);
  TEST_ASSERT_EQUAL_UINT32(s0.restarts, d.stats().restarts);
  TEST_ASSERT_FALSE(d.takeRecoveryRequest());
  TEST_ASSERT_TRUE(r.warm_until_ms[kWarmPm] != 0 && timeReached(r.warm_until_ms[kWarmPm], t));  // PM 가림
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 102.0f, r.voc_index);  // 가스 값은 마지막 값
  const uint32_t voc_warm = r.warm_until_ms[kWarmVoc];
  d.resume(t);
  const uint32_t t1 = t;
  run(d, t, t + 300);
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x0021));
  TEST_ASSERT_FALSE(d.paused());
  TEST_ASSERT_EQUAL_UINT32(voc_warm, r.warm_until_ms[kWarmVoc]);  // VOC 예열 다시 안 함 (상태 유지 §4.8.28)
  TEST_ASSERT_TRUE(r.warm_until_ms[kWarmPm] - t1 <= Sen68Driver::kPmWarmMs + 400);
  run(d, t, t + 5000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(dev.countCommand(0x0467) > reads);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x0104));
  // 멈추기 전에 다시 시작하면 취소 (stop 안 보냄)
  while (!d.startPause(t)) { d.poll(t); t += 10; }
  d.resume(t);
  run(d, t, t + 3000);
  TEST_ASSERT_TRUE(dev.countCommand(0x0104) <= 2);
  TEST_ASSERT_FALSE(d.paused());
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
}

// SCD41: stop 0x3F86 뒤 준비 확인·읽기 없음, 10분 멈춰도 timeout·빠른 복구 없음, 다시 시작은 초기화 순서 + 예열
void test_scd41_remote_pause() {
  FakeI2c bus;
  fakeScd41(bus);
  Readings r;
  Scd41Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 70000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  const FakeI2c::Device& dev = bus.device(Scd41Driver::kAddr);
  const int stops = dev.countCommand(0x3F86), starts = dev.countCommand(0x21AC);
  TEST_ASSERT_TRUE(d.startPause(t));
  TEST_ASSERT_FALSE(d.canStartOp());
  run(d, t, t + 6000);
  TEST_ASSERT_EQUAL(stops + 1, dev.countCommand(0x3F86));
  TEST_ASSERT_TRUE(d.stopped());
  const int ready = dev.countCommand(0xE4B8), reads = dev.countCommand(0xEC05);
  const DriverStats s0 = d.stats();
  run(d, t, t + 600000);
  TEST_ASSERT_EQUAL(ready, dev.countCommand(0xE4B8));
  TEST_ASSERT_EQUAL(reads, dev.countCommand(0xEC05));
  TEST_ASSERT_EQUAL(static_cast<int>(State::Warmup), static_cast<int>(d.state()));
  TEST_ASSERT_EQUAL_UINT32(s0.timeout, d.stats().timeout);
  TEST_ASSERT_EQUAL_UINT32(0, d.quickRestarts());
  TEST_ASSERT_FALSE(d.takeRecoveryRequest());
  TEST_ASSERT_FALSE(isnan(r.co2_ppm));  // 값은 지우지 않음 (예열로 가림)
  TEST_ASSERT_TRUE(timeReached(r.warm_until_ms[kWarmCo2], t));  // 예열 끝이 아직 앞 (CO2 가림)
  d.resume(t);
  run(d, t, t + 100);
  TEST_ASSERT_EQUAL(starts + 1, dev.countCommand(0x21AC));
  TEST_ASSERT_FALSE(d.paused());
  TEST_ASSERT_TRUE(d.measuring());
  run(d, t, t + 70000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(dev.countCommand(0xEC05) > reads);
}

// SHT45: 멈춘 동안 측정 명령 없음, 온습도 NAN + sht45_held (대표 온습도는 다른 센서), 다시 시작하면 바로 측정
void test_sht45_remote_pause() {
  FakeI2c bus;
  fakeSht45(bus);
  Readings r;
  Sht45Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  const FakeI2c::Device& dev = bus.device(Sht45Driver::kAddr);
  TEST_ASSERT_TRUE(d.startPause(t));
  TEST_ASSERT_FALSE(d.startPause(t));
  TEST_ASSERT_FALSE(d.canHeat(t + 60000));
  TEST_ASSERT_TRUE(r.sht45_held);
  TEST_ASSERT_TRUE(isnan(r.temp_c));
  run(d, t, t + 100);
  const int n = dev.countCommand(0xFD);
  run(d, t, t + 60000);
  TEST_ASSERT_EQUAL(n, dev.countCommand(0xFD));
  TEST_ASSERT_TRUE(isnan(r.temp_c));
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  d.resume(t);
  run(d, t, t + 100);
  TEST_ASSERT_EQUAL(n + 1, dev.countCommand(0xFD));
  TEST_ASSERT_FALSE(r.sht45_held);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.0f, r.temp_c);
}

// 허브: 센서 기능 중엔 멈춤 거절, 멈춘 센서의 센서 기능은 불가, 다시 시작하면 가능
void test_hub_remote_pause_exclusive() {
  FakeI2c bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  bus.device(Scd41Driver::kAddr).respondWords(0x3639, {0x0000});
  SensorHub hub(bus, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 6000; t += 10) hub.poll(t);
  TEST_ASSERT_TRUE(hub.startAction(Action::Scd41SelfTest, t));
  TEST_ASSERT_FALSE(hub.pauseSensor(kSen68, t));
  TEST_ASSERT_FALSE(hub.pauseSensor(kSht45, t));
  for (; t < 25000; t += 10) hub.poll(t);
  TEST_ASSERT_FALSE(hub.actionStatus().state == ActionState::Running);
  TEST_ASSERT_TRUE(hub.pauseSensor(kSen68, t));
  TEST_ASSERT_TRUE(hub.pauseSensor(kSht45, t));
  TEST_ASSERT_FALSE(hub.pauseSensor(kZe07, t));
  TEST_ASSERT_TRUE(hub.sensorPaused(kSen68));
  TEST_ASSERT_FALSE(hub.actionAvailable(Action::Sen68FanClean));
  TEST_ASSERT_FALSE(hub.actionAvailable(Action::Sht45Heat));
  TEST_ASSERT_TRUE(hub.actionAvailable(Action::Scd41SelfTest) || !hub.scd41().measuring());
  hub.noteRemote(t, 0, kRemoteStart);
  for (; t < 40000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Warmup), static_cast<int>(hub.readings().state[kSen68]));
  hub.resumeSensor(kSen68, t);
  hub.resumeSensor(kSht45, t);
  hub.noteRemote(t, 0, kRemoteEnd);
  for (; t < 50000; t += 10) hub.poll(t);
  TEST_ASSERT_FALSE(hub.sensorPaused(kSen68));
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(hub.readings().state[kSen68]));
  TEST_ASSERT_TRUE(hub.actionAvailable(Action::Sen68FanClean));
  int remote = 0;
  const I2cEventLog& log = hub.i2cLog();
  for (uint32_t s = log.first(); s < log.end(); ++s) remote += log.at(s).kind == I2cEv::Remote;
  TEST_ASSERT_EQUAL(2, remote);
}

void test_hub_actions_exclusive() {
  FakeI2c bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  bus.device(Scd41Driver::kAddr).respondWords(0x3639, {0x0000});
  HubConfig cfg;
  cfg.fan_clean_days = 1;
  cfg.fan_clean.since_s = 86400 - 10;  // 10초 뒤 자동 청소 차례
  SensorHub hub(bus, nullptr, cfg);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 6000; t += 10) hub.poll(t);
  for (int a = 1; a < kActionCount; ++a) TEST_ASSERT_TRUE(hub.actionAvailable(static_cast<Action>(a)));
  TEST_ASSERT_FALSE(hub.actionAvailable(Action::None));
  FunctionsView v = hub.functionsView(t);
  TEST_ASSERT_TRUE(v.sen68_present && v.sht45_present && v.scd41_present);
  TEST_ASSERT_TRUE(v.available[static_cast<int>(Action::Scd41SelfTest)]);
  TEST_ASSERT_TRUE(hub.startAction(Action::Scd41SelfTest, t));
  const uint32_t t0 = t;
  for (int a = 1; a < kActionCount; ++a) TEST_ASSERT_FALSE(hub.actionAvailable(static_cast<Action>(a)));
  TEST_ASSERT_FALSE(hub.startAction(Action::Sen68Reset, t));
  TEST_ASSERT_FALSE(hub.startAction(Action::Scd41SelfTest, t));
  TEST_ASSERT_EQUAL(static_cast<int>(FrcRequest::Busy), static_cast<int>(hub.forceRecalibration(420, t)));
  v = hub.functionsView(t);
  TEST_ASSERT_EQUAL(static_cast<int>(ActionState::Running), static_cast<int>(v.status.state));
  TEST_ASSERT_EQUAL(static_cast<int>(Action::Scd41SelfTest), static_cast<int>(v.status.action));
  for (; t < t0 + 9000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(0, bus.device(Sen68Driver::kAddr).countCommand(0x5607));  // 자동 청소는 미룸
  for (; t < t0 + 11500; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(static_cast<int>(ActionState::Done), static_cast<int>(hub.actionStatus().state));
  TEST_ASSERT_EQUAL_UINT16(0, hub.actionStatus().detail);
  for (; t < t0 + 30000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(1, bus.device(Sen68Driver::kAddr).countCommand(0x5607));  // 끝난 뒤 자동 청소
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(hub.readings().state[kScd41]));
  // FRC 진행 중엔 동작 안 됨 (측정 3분 뒤 FRC 가능)
  for (; t < t0 + 200000; t += 10) hub.poll(t);
  TEST_ASSERT_TRUE(hub.actionAvailable(Action::Scd41FactoryReset));
  TEST_ASSERT_EQUAL(static_cast<int>(FrcRequest::Accepted), static_cast<int>(hub.forceRecalibration(420, t)));
  TEST_ASSERT_FALSE(hub.actionAvailable(Action::Scd41FactoryReset));
  TEST_ASSERT_FALSE(hub.actionAvailable(Action::Sht45Heat));
  for (; t < t0 + 220000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(static_cast<int>(FrcResult::Done), static_cast<int>(hub.frcResult().status));
  TEST_ASSERT_TRUE(hub.actionAvailable(Action::Scd41FactoryReset));
  TEST_ASSERT_EQUAL(static_cast<int>(ActionState::Done), static_cast<int>(hub.actionStatus().state));  // 앞 결과 남음
}

// 허브의 SHT45 가열: 보류 남은 시간, 상태 변화 없음 (오류 알림 없음)
void test_hub_sht45_heat_no_error() {
  FakeI2c bus;
  fakeSht45(bus);
  bus.device(Sht45Driver::kAddr).respondWords(0x39, {0x9000, 0x4000});
  SensorHub hub(bus, nullptr);
  g_changes.clear();
  hub.setStateListener(onChange, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 3000; t += 10) hub.poll(t);
  const size_t changes = g_changes.size();
  TEST_ASSERT_TRUE(hub.startAction(Action::Sht45Heat, t));
  const uint32_t t0 = t;
  for (; t < t0 + 2000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(static_cast<int>(ActionState::Done), static_cast<int>(hub.actionStatus().state));
  TEST_ASSERT_UINT32_WITHIN(20, kSht45HoldMs - 2000, hub.sht45HoldLeftMs(t));
  TEST_ASSERT_UINT32_WITHIN(1, (kSht45HoldMs - 2000) / 1000, hub.functionsView(t).sht45_hold_left_s);
  TEST_ASSERT_FALSE(hub.actionAvailable(Action::Sht45Heat));  // 10초 간격
  for (; t < t0 + 15000; t += 10) hub.poll(t);
  TEST_ASSERT_TRUE(hub.actionAvailable(Action::Sht45Heat));
  for (; t < t0 + kSht45HoldMs + 3000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(changes, g_changes.size());  // 상태 변화 없음
  TEST_ASSERT_FALSE(hub.readings().sht45_held);
  TEST_ASSERT_EQUAL_UINT32(0, hub.functionsView(t).sht45_hold_left_s);
  // 없는 센서는 동작 불가
  TEST_ASSERT_FALSE(hub.actionAvailable(Action::Sen68Reset));
  TEST_ASSERT_FALSE(hub.actionAvailable(Action::Scd41SelfTest));
  TEST_ASSERT_FALSE(hub.functionsView(t).sen68_present);
}

// 메뉴 설정: 간격·ASC를 허브로 (scd41Fast는 지금 쓰는 간격)
void test_hub_scd41_settings() {
  FakeI2c bus;
  fakeScd41(bus);
  HubConfig cfg;
  cfg.scd41_low_power = false;
  cfg.scd41_asc = false;
  SensorHub hub(bus, nullptr, cfg);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 3000; t += 10) hub.poll(t);
  const FakeI2c::Device& dev = bus.device(Scd41Driver::kAddr);
  TEST_ASSERT_TRUE(hub.scd41Fast());
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x21B1));
  TEST_ASSERT_EQUAL(0, dev.lastArg(0x2416));
  hub.setScd41Fast(false);
  hub.setScd41Asc(true);
  for (; t < 6000; t += 10) hub.poll(t);
  TEST_ASSERT_FALSE(hub.scd41Fast());
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x21AC));
  TEST_ASSERT_EQUAL(1, dev.lastArg(0x2416));
}
