// test_sensors: 센서 기능
#include "sensor_test_util.h"

// ---- 센서 기능 (sensor_actions.h, 0.4.1) -------------------------------------------

static int idx(const std::vector<uint16_t>& c, uint16_t code, size_t from = 0) {
  for (size_t i = from; i < c.size(); ++i)
    if (c[i] == code) return static_cast<int>(i);
  return -1;
}

// 자동 팬 청소 주기 0 = 끔: 7일로 바뀌지 않고, 계속 청소하지도 않음. 시험용 requestNow는 그래도 됨
void test_fan_clean_days_zero_is_off() {
  FanCleanSchedule f;
  FanCleanRecord rec;
  rec.since_s = 100u * 86400u;  // 오래 안 함
  f.begin(rec, 0, 0);
  TEST_ASSERT_EQUAL(0, f.days());
  TEST_ASSERT_FALSE(f.due());
  f.tick(3600000u);
  TEST_ASSERT_FALSE(f.due());
  f.requestNow();
  TEST_ASSERT_TRUE(f.due());
  f.onCleaned();
  TEST_ASSERT_FALSE(f.due());
  f.setDays(7);
  TEST_ASSERT_EQUAL(7, f.days());
  f.setDays(0);
  TEST_ASSERT_EQUAL(0, f.days());
}

// 팬 청소 지금 (메뉴): stop → 1.4초 → 0x5607 → 10초 → start, 기록 갱신, 자동 청소 0(끔)과 별개
void test_hub_fan_clean_now() {
  FakeI2c bus;
  fakeSen68(bus);
  HubConfig cfg;
  cfg.fan_clean_days = 0;
  cfg.fan_clean.since_s = 100u * 86400u;
  SensorHub hub(bus, nullptr, cfg);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 20000; t += 10) hub.poll(t);
  const FakeI2c::Device& dev = bus.device(Sen68Driver::kAddr);
  TEST_ASSERT_EQUAL(0, dev.countCommand(0x5607));  // 0 = 끔: 오래됐어도 자동 청소 없음
  TEST_ASSERT_TRUE(hub.actionAvailable(Action::Sen68FanClean));
  TEST_ASSERT_TRUE(hub.startAction(Action::Sen68FanClean, t));
  const uint32_t t0 = t;
  TEST_ASSERT_EQUAL(static_cast<int>(ActionState::Running), static_cast<int>(hub.actionStatus().state));
  TEST_ASSERT_EQUAL(static_cast<int>(FanState::Cleaning), static_cast<int>(hub.fanState()));
  TEST_ASSERT_FALSE(hub.actionAvailable(Action::Sen68Reset));  // 한 번에 하나
  TEST_ASSERT_FALSE(hub.sen68().quiet());
  for (; t < t0 + 1300; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x0104));
  TEST_ASSERT_EQUAL(0, dev.countCommand(0x5607));
  for (; t < t0 + 13000; t += 10) hub.poll(t);
  const std::vector<uint16_t> seq = after(dev.commands(), 0x0104);
  TEST_ASSERT_EQUAL_HEX16(0x5607, seq[1]);
  TEST_ASSERT_EQUAL_HEX16(0x0021, seq[2]);
  TEST_ASSERT_EQUAL(static_cast<int>(ActionState::Done), static_cast<int>(hub.actionStatus().state));
  TEST_ASSERT_TRUE(hub.actionStatus().finished_ms - hub.actionStatus().started_ms >= 11900);
  const FanCleanInfo f = hub.fanClean();
  TEST_ASSERT_EQUAL_UINT32(1, f.done);
  TEST_ASSERT_TRUE(f.ever);
  TEST_ASSERT_TRUE(f.since_s < 5);
  for (; t < t0 + 60000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x5607));  // 계속 청소하지 않음
  TEST_ASSERT_EQUAL(static_cast<int>(ActionState::Done), static_cast<int>(hub.actionStatus().state));  // 다음 동작까지 남음
}

// SEN68 재부팅: stop → 1400ms → 0xD304 → 1200ms → 초기화 순서 (온도 오프셋 다시) → 측정 시작
void test_sen68_reset_sequence() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  Sen68Driver d(bus, r);
  d.setTempOffset(-1.5f);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  TEST_ASSERT_TRUE(d.canStartOp());
  TEST_ASSERT_TRUE(d.startReset(t));
  const uint32_t t0 = t;
  TEST_ASSERT_FALSE(d.startReset(t));
  TEST_ASSERT_FALSE(d.startFanCleaning(t, true));
  const FakeI2c::Device& dev = bus.device(Sen68Driver::kAddr);
  run(d, t, t0 + 1300);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x0104));
  TEST_ASSERT_EQUAL(0, dev.countCommand(0xD304));
  TEST_ASSERT_FALSE(d.quiet());
  run(d, t, t0 + 1600);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0xD304));
  const size_t n = dev.writes.size();
  run(d, t, t0 + 2550);
  TEST_ASSERT_EQUAL(n, dev.writes.size());  // 리셋 1200ms 동안 아무 명령 없음
  TEST_ASSERT_FALSE(d.quiet());
  TEST_ASSERT_TRUE(d.resetting());
  run(d, t, t0 + 6000);
  const std::vector<uint16_t> seq = after(dev.commands(), 0xD304);
  TEST_ASSERT_TRUE(seq.size() >= 6);
  TEST_ASSERT_EQUAL_HEX16(0xD014, seq[1]);
  TEST_ASSERT_EQUAL_HEX16(0xD033, seq[2]);
  TEST_ASSERT_EQUAL_HEX16(0x60B2, seq[3]);
  TEST_ASSERT_TRUE(idx(seq, 0x0021) > 3);
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x60B2));  // 온도 오프셋 다시
  TEST_ASSERT_EQUAL(static_cast<uint16_t>(-300), dev.lastArg(0x60B2));
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x0021));
  TEST_ASSERT_FALSE(d.resetting());
  TEST_ASSERT_EQUAL(static_cast<int>(Sen68Driver::CleanResult::Done), static_cast<int>(d.takeResetResult()));
  run(d, t, t0 + 10000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
}

// 재부팅 명령 NACK → 실패, 그래도 측정은 다시 시작
void test_sen68_reset_failure_resumes() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  TEST_ASSERT_TRUE(d.startReset(t));
  const uint32_t t0 = t;
  run(d, t, t0 + 1000);
  TEST_ASSERT_EQUAL(1, bus.device(Sen68Driver::kAddr).countCommand(0x0104));
  bus.device(Sen68Driver::kAddr).nack_writes = 3;
  run(d, t, t0 + 2500);
  TEST_ASSERT_EQUAL(0, bus.device(Sen68Driver::kAddr).countCommand(0xD304));
  TEST_ASSERT_FALSE(d.resetting());
  TEST_ASSERT_EQUAL(static_cast<int>(Sen68Driver::CleanResult::Failed), static_cast<int>(d.takeResetResult()));
  run(d, t, t0 + 12000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_EQUAL(2, bus.device(Sen68Driver::kAddr).countCommand(0x0021));
}

// 팬 상태: 측정 시작 10초 안은 모름, bit 21 = 속도 경고 (상태 Ok 유지), bit 4 = 멈춤 (오류)
void test_hub_fan_state() {
  FakeI2c bus;
  fakeSen68(bus);
  SensorHub hub(bus, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 8000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(hub.readings().state[kSen68]));
  TEST_ASSERT_EQUAL(static_cast<int>(FanState::Unknown), static_cast<int>(hub.fanState()));
  for (; t < 13000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(static_cast<int>(FanState::Ok), static_cast<int>(hub.fanState()));
  bus.device(Sen68Driver::kAddr).respondWords(0xD210, {0x0020, 0x0000});  // bit 21
  for (; t < 24000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(static_cast<int>(FanState::SpeedWarn), static_cast<int>(hub.fanState()));
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(hub.readings().state[kSen68]));
  bus.device(Sen68Driver::kAddr).respondWords(0xD210, {0x0000, 0x0010});  // bit 4
  for (; t < 35000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(static_cast<int>(FanState::Stopped), static_cast<int>(hub.fanState()));
  TEST_ASSERT_EQUAL(static_cast<int>(State::Error), static_cast<int>(hub.readings().state[kSen68]));
  // 재부팅하면 다시 시작한 뒤 10초 동안은 모름
  bus.device(Sen68Driver::kAddr).respondWords(0xD210, {0x0000, 0x0000});
  TEST_ASSERT_TRUE(hub.startAction(Action::Sen68Reset, t));
  const uint32_t t0 = t;
  for (; t < t0 + 6000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(static_cast<int>(ActionState::Done), static_cast<int>(hub.actionStatus().state));
  TEST_ASSERT_EQUAL(static_cast<int>(FanState::Unknown), static_cast<int>(hub.fanState()));
  for (; t < t0 + 18000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(static_cast<int>(FanState::Ok), static_cast<int>(hub.fanState()));
  SensorHub none(bus, nullptr);
  TEST_ASSERT_EQUAL(static_cast<int>(FanState::Unknown), static_cast<int>(none.fanState()));
}

// SHT45 가열: 0x39 한 번, 가열 1.2초 동안 다른 명령 없음, 그 뒤 5분 값 안 냄 (상태는 Ok), 지나면 다시
void test_sht45_heater_hold() {
  FakeI2c bus;
  fakeSht45(bus);
  bus.device(Sht45Driver::kAddr).respondWords(0x39, {0x9000, 0x4000});  // 뜨거운 값 (버림)
  Readings r;
  Sht45Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  const FakeI2c::Device& dev = bus.device(Sht45Driver::kAddr);
  TEST_ASSERT_TRUE(d.canHeat(t));
  TEST_ASSERT_TRUE(d.startHeat(t));
  const uint32_t t0 = t;
  run(d, t, t0 + 50);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x39));
  TEST_ASSERT_TRUE(r.sht45_held);
  TEST_ASSERT_TRUE(isnan(r.temp_c));
  TEST_ASSERT_FALSE(d.quiet());
  const int fd = dev.countCommand(0xFD);
  run(d, t, t0 + 1150);
  TEST_ASSERT_EQUAL(fd, dev.countCommand(0xFD));  // 가열 중 측정 명령 없음
  TEST_ASSERT_TRUE(d.heating());
  run(d, t, t0 + 1400);
  TEST_ASSERT_FALSE(d.heating());
  TEST_ASSERT_EQUAL(static_cast<int>(Sht45Driver::HeatResult::Done), static_cast<int>(d.takeHeatResult()));
  TEST_ASSERT_FALSE(d.canHeat(t));  // 듀티 10%: 10초 안에 다시 안 됨
  run(d, t, t0 + 60000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));  // 오류 아님
  TEST_ASSERT_TRUE(dev.countCommand(0xFD) > fd + 20);                         // 읽기는 계속
  TEST_ASSERT_TRUE(isnan(r.temp_c));
  TEST_ASSERT_TRUE(isnan(r.rh));
  TEST_ASSERT_TRUE(r.sht45_held);
  TEST_ASSERT_UINT32_WITHIN(100, kSht45HoldMs - 60000, d.holdLeftMs(t));
  TEST_ASSERT_TRUE(d.canHeat(t));
  run(d, t, t0 + kSht45HoldMs - 100);
  TEST_ASSERT_TRUE(r.sht45_held);
  run(d, t, t0 + kSht45HoldMs + 2100);
  TEST_ASSERT_FALSE(r.sht45_held);
  TEST_ASSERT_EQUAL_UINT32(0, d.holdLeftMs(t));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.0f, r.temp_c);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x39));
}

// 가열 명령 NACK: 가열 안 됨 → 실패, 보류 없음, 상태 그대로
void test_sht45_heater_nack() {
  FakeI2c bus;
  fakeSht45(bus);
  Readings r;
  Sht45Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  bus.device(Sht45Driver::kAddr).nack_writes = 1;
  while (!d.startHeat(t)) { d.poll(t); t += 10; }
  run(d, t, t + 100);
  TEST_ASSERT_EQUAL(static_cast<int>(Sht45Driver::HeatResult::Failed), static_cast<int>(d.takeHeatResult()));
  TEST_ASSERT_FALSE(r.sht45_held);
  TEST_ASSERT_EQUAL_UINT32(0, d.holdLeftMs(t));
  run(d, t, t + 3000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.0f, r.temp_c);
}

// SCD41 자가 진단: stop → 500ms → 0x3639 → 10초 (그동안 읽지 않음, poll은 안 막힘) → 0 = Done → 설정 다시·측정 시작
void test_scd41_self_test() {
  FakeI2c bus;
  fakeScd41(bus);
  FakeI2c::Device& dev = bus.device(Scd41Driver::kAddr);
  dev.respondWords(0x3639, {0x0000});
  Readings r;
  Scd41Driver d(bus, r);
  d.setAltitude(120);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 8000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(d.canStartOp());
  TEST_ASSERT_TRUE(d.startOp(Scd41Driver::Op::SelfTest, t));
  const uint32_t t0 = t;
  TEST_ASSERT_FALSE(d.canStartOp());
  TEST_ASSERT_EQUAL(static_cast<int>(FrcRequest::Busy), static_cast<int>(d.forceRecalibration(420, t)));
  run(d, t, t0 + 400);
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x3F86));
  TEST_ASSERT_EQUAL(0, dev.countCommand(0x3639));
  run(d, t, t0 + 600);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x3639));
  const int reads = dev.reads;
  run(d, t, t0 + 10400);
  TEST_ASSERT_EQUAL(reads, dev.reads);  // 10초 동안 읽지 않음
  TEST_ASSERT_FALSE(d.quiet());
  run(d, t, t0 + 11000);
  const std::vector<uint16_t> seq = after(dev.commands(), 0x3639);
  TEST_ASSERT_TRUE(seq.size() >= 6);
  TEST_ASSERT_EQUAL_HEX16(0x2427, seq[1]);
  TEST_ASSERT_EQUAL_HEX16(0x2416, seq[2]);
  TEST_ASSERT_EQUAL_HEX16(0x3682, seq[3]);
  TEST_ASSERT_EQUAL_HEX16(0x202F, seq[4]);
  TEST_ASSERT_EQUAL_HEX16(0x21AC, seq[5]);
  uint16_t detail = 1;
  TEST_ASSERT_EQUAL(static_cast<int>(Scd41Driver::OpResult::Done), static_cast<int>(d.takeOpResult(&detail)));
  TEST_ASSERT_EQUAL_HEX16(0, detail);
  TEST_ASSERT_EQUAL(0, dev.countCommand(0x3615));
  run(d, t, t0 + 30000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
}

// 자가 진단 값 ≠ 0 → Failed + 값, 명령 NACK → Failed (초기화부터), 둘 다 측정은 다시 시작
void test_scd41_self_test_failures_resume() {
  FakeI2c bus;
  fakeScd41(bus);
  FakeI2c::Device& dev = bus.device(Scd41Driver::kAddr);
  dev.respondWords(0x3639, {0x0042});
  Readings r;
  Scd41Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 8000);
  TEST_ASSERT_TRUE(d.startOp(Scd41Driver::Op::SelfTest, t));
  run(d, t, t + 11000);
  uint16_t detail = 0;
  TEST_ASSERT_EQUAL(static_cast<int>(Scd41Driver::OpResult::Failed), static_cast<int>(d.takeOpResult(&detail)));
  TEST_ASSERT_EQUAL_HEX16(0x0042, detail);
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x21AC));
  run(d, t, t + 10000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  // 명령 NACK
  TEST_ASSERT_TRUE(d.startOp(Scd41Driver::Op::SelfTest, t));
  const uint32_t t0 = t;
  run(d, t, t0 + 300);
  dev.nack_writes = 1;
  run(d, t, t0 + 1000);
  TEST_ASSERT_EQUAL(static_cast<int>(Scd41Driver::OpResult::Failed), static_cast<int>(d.takeOpResult(&detail)));
  TEST_ASSERT_EQUAL_HEX16(Scd41Driver::kSelfTestNoAnswer, detail);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x3639));
  run(d, t, t0 + 20000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_EQUAL(3, dev.countCommand(0x21AC));
}

// 공장 초기화: stop → 500ms → 0x3632 → 1200ms → 고도·ASC 다시 → 측정 시작
void test_scd41_factory_reset() {
  FakeI2c bus;
  fakeScd41(bus);
  FakeI2c::Device& dev = bus.device(Scd41Driver::kAddr);
  Readings r;
  Scd41Driver d(bus, r);
  d.setAltitude(250);
  d.setAsc(false);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 8000);
  TEST_ASSERT_TRUE(d.startOp(Scd41Driver::Op::FactoryReset, t));
  const uint32_t t0 = t;
  run(d, t, t0 + 600);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x3632));
  const size_t n = dev.writes.size();
  run(d, t, t0 + 1650);
  TEST_ASSERT_EQUAL(n, dev.writes.size());  // 1200ms 동안 아무 명령 없음
  run(d, t, t0 + 2500);
  const std::vector<uint16_t> seq = after(dev.commands(), 0x3632);
  TEST_ASSERT_TRUE(seq.size() >= 6);
  TEST_ASSERT_EQUAL_HEX16(0x2427, seq[1]);
  TEST_ASSERT_EQUAL_HEX16(0x2416, seq[2]);
  TEST_ASSERT_EQUAL_HEX16(0x21AC, seq[5]);
  TEST_ASSERT_EQUAL(250, dev.lastArg(0x2427));
  TEST_ASSERT_EQUAL(0, dev.lastArg(0x2416));
  uint16_t detail = 1;
  TEST_ASSERT_EQUAL(static_cast<int>(Scd41Driver::OpResult::Done), static_cast<int>(d.takeOpResult(&detail)));
  TEST_ASSERT_EQUAL(0, dev.countCommand(0x3615));
}

// 간격 5초/30초와 ASC 켬/끔: 바뀌면 stop → 설정 → 새 시작 명령. 같은 값이면 아무 일 없음
void test_scd41_interval_and_asc() {
  FakeI2c bus;
  fakeScd41(bus);
  FakeI2c::Device& dev = bus.device(Scd41Driver::kAddr);
  Readings r;
  Scd41Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t, true);
  run(d, t, 8000);
  TEST_ASSERT_EQUAL_UINT32(30000, d.intervalMs());
  d.setLowPower(true);  // 같은 값
  run(d, t, 9000);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x3F86));
  d.setLowPower(false);
  run(d, t, 15500);  // 저전력 모드는 5초마다 확인 → 늦어도 5초 안에 다시 시작
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x3F86));
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x21B1));
  TEST_ASSERT_EQUAL_UINT32(5000, d.intervalMs());
  TEST_ASSERT_TRUE(idx(dev.commands(), 0x21B1) > idx(dev.commands(), 0x3F86, 1));
  run(d, t, 25000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  d.setAsc(false);
  run(d, t, 27000);
  TEST_ASSERT_EQUAL(3, dev.countCommand(0x3F86));
  TEST_ASSERT_EQUAL(0, dev.lastArg(0x2416));
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x21B1));
  d.setAsc(true);
  d.setLowPower(true);
  run(d, t, 29000);
  TEST_ASSERT_EQUAL(4, dev.countCommand(0x3F86));  // 둘 다 바뀌어도 한 번
  TEST_ASSERT_EQUAL(1, dev.lastArg(0x2416));
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x21AC));
  TEST_ASSERT_EQUAL(0, dev.countCommand(0x3615));  // EEPROM 저장 안 함
}

// 한 번에 하나: 동작 중엔 다른 동작·FRC 안 됨, FRC 중엔 동작 안 됨, 자동 팬 청소는 미룸
