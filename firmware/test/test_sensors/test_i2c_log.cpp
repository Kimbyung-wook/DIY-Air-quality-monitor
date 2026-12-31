// test_sensors: I2C 사건 기록 (점검·센서 기능·팬 세정 사건)
#include "sensor_test_util.h"

// 사건 기록: SCD41 새 값·SEN68 팬 세정 시작·끝, 번호 연속
void test_hub_i2c_log_events() {
  PatrolBus bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  SensorHub hub(bus, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 40000; t += 10) hub.poll(t);
  hub.requestFanCleaning();
  for (; t < 100000; t += 10) hub.poll(t);
  const I2cEventLog& log = hub.i2cLog();
  int co2 = 0, fan_start = 0, fan_done = 0;
  uint32_t prev_ms = 0;
  for (uint32_t s = log.first(); s < log.end(); ++s) {
    const I2cEvent& e = log.at(s);
    TEST_ASSERT_TRUE(e.ms >= prev_ms);  // 시각 순서
    prev_ms = e.ms;
    if (e.kind == I2cEv::Co2) ++co2;
    if (e.kind == I2cEv::Fan && e.data == kFanStart) ++fan_start;
    if (e.kind == I2cEv::Fan && e.data == kFanDone) ++fan_done;
  }
  TEST_ASSERT_TRUE(co2 >= 2);
  TEST_ASSERT_EQUAL(1, fan_start);
  TEST_ASSERT_EQUAL(1, fan_done);
  TEST_ASSERT_EQUAL_UINT32(0, log.first());
}

void test_i2c_event_log_ring() {
  static I2cEventLog log;
  log.clear();
  for (uint32_t i = 0; i < I2cEventLog::kCap + 88; ++i) log.add(i * 500, I2cEv::Scan, 7, static_cast<uint16_t>(i));
  TEST_ASSERT_EQUAL_UINT32(I2cEventLog::kCap + 88, log.end());
  TEST_ASSERT_EQUAL_UINT32(88, log.first());
  TEST_ASSERT_EQUAL_UINT16(88, log.at(88).data);
  TEST_ASSERT_EQUAL_UINT32(599 * 500, log.at(599).ms);
  // 0.5초 점검만 쌓이면 kCap칸 = 256초 (최소 90초 요구)
  TEST_ASSERT_TRUE(I2cEventLog::kCap * kI2cPatrolFastMs / 2 >= 90000);
  TEST_ASSERT_EQUAL_UINT32(1ul << 21 | 0x10, unpackSen68Status(packSen68Status(1ul << 21 | 0x10)));
}

// 다른 구획이 남기는 사건 (logEvent): 기록 + problem이면 빠른 점검
void test_hub_log_event_public() {
  PatrolBus bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  SensorHub hub(bus, nullptr);
  hub.begin(0);
  const uint32_t e0 = hub.i2cLog().end();
  hub.logEvent(1000, I2cEv::Fan, 0, kFanStart);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolMs, hub.i2cPatrol().interval_ms);
  hub.logEvent(2000, I2cEv::Err, kScd41, kErrTimeout, true);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolFastMs, hub.i2cPatrol().interval_ms);
  TEST_ASSERT_EQUAL_UINT32(e0 + 3, hub.i2cLog().end());  // 둘 + 간격 바뀜
  TEST_ASSERT_TRUE(hub.i2cLog().at(e0 + 1).kind == I2cEv::Err);
}

// 실패한 ping 뒤 선이 LOW가 되면 남은 주소는 ping 안 함 (점검 한 번의 시간 상한)
struct DropBus : PatrolBus {
  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    const bool r = PatrolBus::write(addr, data, len);
    if (len == 0 && addr == Sht45Driver::kAddr && drop) {
      sda = false;  // 첫 ping 도중 버스가 붙잡힘
      return false;
    }
    return r;
  }
  bool drop = false;
};
void test_hub_i2c_patrol_stops_when_bus_drops() {
  DropBus bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  SensorHub hub(bus, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 50000; t += 10) hub.poll(t);
  bus.drop = true;
  const int before = bus.pings;
  while (hub.i2cPatrol().runs == 0 && t < 70000) hub.poll(t += 10);
  TEST_ASSERT_EQUAL(before + 1, bus.pings);  // 0x44 한 번만
  TEST_ASSERT_EQUAL_UINT32(1, hub.i2cPatrol().skipped);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolFastMs, hub.i2cPatrol().interval_ms);
}

// 첫 항목 = 부팅(리셋 이유·횟수), 다음 = 부팅 때 버스 복구(앞뒤 선)
void test_hub_log_boot_first() {
  PatrolBus bus;
  fakeSen68(bus);
  HubConfig c;
  c.boot_reason = 9;  // brownout
  c.boot_count = 70001;
  SensorHub hub(bus, nullptr, c);
  hub.begin(5);
  const I2cEventLog& log = hub.i2cLog();
  TEST_ASSERT_TRUE(log.at(0).kind == I2cEv::Boot);
  TEST_ASSERT_EQUAL_UINT8(9, log.at(0).arg);
  TEST_ASSERT_EQUAL_UINT16(70001 & 0xFFFF, log.at(0).data);
  TEST_ASSERT_TRUE(log.at(1).kind == I2cEv::Recover);
  TEST_ASSERT_EQUAL_UINT16(kRecBoot | kRecSdaBefore | kRecSclBefore | kRecSdaAfter | kRecSclAfter, log.at(1).data & ~kRecReleased);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolMs, hub.i2cPatrol().interval_ms);  // 부팅 복구는 문제 아님
}

// 쉬는 버스의 선 LOW 시작·풀림, 센서 재시작·상태 (다시 Ok)
void test_hub_log_lines_restart_state() {
  PatrolBus bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  SensorHub hub(bus, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 40000; t += 10) hub.poll(t);
  const uint32_t from = hub.i2cLog().end();
  bus.scl = false;
  for (; t < 41000; t += 10) hub.poll(t);
  bus.scl = true;
  for (; t < 42000; t += 10) hub.poll(t);
  // SHT45 응답 끊김 → 실패 3번 → Error·재시작 → 다시 연결되면 Ok
  bus.device(Sht45Driver::kAddr).present = false;
  for (; t < 50000; t += 10) hub.poll(t);
  bus.device(Sht45Driver::kAddr).present = true;
  for (; t < 70000; t += 10) hub.poll(t);
  const I2cEventLog& log = hub.i2cLog();
  uint32_t low_ms = 0, high_ms = 0;
  bool restart = false, err = false, ok_again = false;
  for (uint32_t s = from; s < log.end(); ++s) {
    const I2cEvent& e = log.at(s);
    if (e.kind == I2cEv::Line && e.arg == 1 && e.data == 1 && !low_ms) low_ms = e.ms;
    if (e.kind == I2cEv::Line && e.arg == 1 && e.data == 0 && !high_ms) high_ms = e.ms;
    if (e.kind == I2cEv::Restart && e.arg == kSht45) restart = true;
    if (e.kind == I2cEv::State && e.arg == kSht45 && e.data == static_cast<uint16_t>(State::Error)) err = true;
    if (e.kind == I2cEv::State && e.arg == kSht45 && e.data == static_cast<uint16_t>(State::Ok) && err) ok_again = true;
  }
  TEST_ASSERT_TRUE(low_ms >= 40000 && low_ms < 40100);
  TEST_ASSERT_TRUE(high_ms >= 41000 && high_ms < 41100);  // 붙어 있던 시간 ≈ 1초
  TEST_ASSERT_TRUE(restart);
  TEST_ASSERT_TRUE(err);
  TEST_ASSERT_TRUE(ok_again);
  TEST_ASSERT_TRUE(hub.i2cPatrol().fast_entries >= 1);
}

// SEN68 팬 세정 시작 ~ 재개 뒤 30초: 문제 없어도 0.5초 점검, 0x6B만 건너뛰고 나머지·선은 점검, 끼어들지 않음
void test_hub_i2c_patrol_fan_clean_window() {
  PatrolBus bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  SensorHub hub(bus, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 70000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolMs, hub.i2cPatrol().interval_ms);
  const uint32_t r0 = hub.i2cPatrol().runs, a0 = hub.i2cPatrol().ack[2], sht0 = hub.i2cPatrol().ack[0];
  hub.requestFanCleaning();
  uint32_t start = 0, end = 0;
  for (; t < 95000; t += 10) {
    hub.poll(t);
    if (!start && hub.sen68().fanCleaning()) start = t;
    if (start && !end && !hub.sen68().fanCleaning()) end = t;
  }
  TEST_ASSERT_TRUE(start > 0 && end > start + 10000);
  const I2cPatrol& p = hub.i2cPatrol();
  TEST_ASSERT_EQUAL(0, bus.interleaved);
  TEST_ASSERT_EQUAL_UINT32(0, p.problems);
  // 세정 동안 0.5초마다 점검 (SHT45 측정 대기로 조금 밀림)
  int busy = 0;
  for (uint32_t s = hub.i2cLog().first(); s < hub.i2cLog().end(); ++s) {
    const I2cEvent& e = hub.i2cLog().at(s);
    if (e.kind == I2cEv::Scan && (e.data & kScanSen68Busy)) {
      ++busy;
      TEST_ASSERT_EQUAL_UINT8(1 | 2, e.arg);  // 0x44·0x62는 응답, 0x6B는 안 함
    }
  }
  TEST_ASSERT_TRUE(busy >= 15);
  TEST_ASSERT_TRUE(p.ack[0] - sht0 > 30);
  TEST_ASSERT_TRUE(p.runs - r0 > 30);
  TEST_ASSERT_TRUE(p.ack[2] - a0 > 10);  // 재개 뒤 SEN68도 다시
  // 재개 뒤 30초가 지나면 60초 간격
  for (; t < end + kI2cPatrolCalmMs - 500; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolFastMs, p.interval_ms);
  for (; t < end + kI2cPatrolCalmMs + 500; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolMs, p.interval_ms);
}

// 센서 기능 사건 기록 [ms,"action",이름,결과] + 기능 중인 센서 주소만 건너뛰고 점검 (문제로 안 셈)
static int countAction(const I2cEventLog& log, Action a, uint16_t res) {
  int n = 0;
  for (uint32_t s = log.first(); s < log.end(); ++s) {
    const I2cEvent& e = log.at(s);
    n += e.kind == I2cEv::Action && e.arg == static_cast<uint8_t>(a) && e.data == res;
  }
  return n;
}

void test_hub_action_log_and_patrol_skip() {
  PatrolBus bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  bus.device(Scd41Driver::kAddr).respondWords(0x3639, {0x0000});
  bus.device(Sht45Driver::kAddr).respondWords(0x39, {0x9000, 0x4000});
  SensorHub hub(bus, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 8000; t += 10) hub.poll(t);
  hub.logEvent(t, I2cEv::Line, 0, 0, /*problem=*/true);  // 빠른 점검(0.5초)으로 (시험용)
  for (; t < 9000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolFastMs, hub.i2cPatrol().interval_ms);
  const uint32_t problems = hub.i2cPatrol().problems;
  // SCD41 자가 진단 10초: 0x62만 건너뜀, 점검은 계속
  const int scd_pings = bus.device(Scd41Driver::kAddr).pings;
  const uint32_t runs = hub.i2cPatrol().runs;
  TEST_ASSERT_TRUE(hub.startAction(Action::Scd41SelfTest, t));
  int busy = 0;
  for (; t < 20000; t += 10) {
    hub.poll(t);
    if (hub.scd41().op() != Scd41Driver::Op::None) TEST_ASSERT_EQUAL(scd_pings, bus.device(Scd41Driver::kAddr).pings);
  }
  TEST_ASSERT_EQUAL(static_cast<int>(ActionState::Done), static_cast<int>(hub.actionStatus().state));
  TEST_ASSERT_TRUE(hub.i2cPatrol().runs - runs > 10);
  for (uint32_t s = hub.i2cLog().first(); s < hub.i2cLog().end(); ++s) {
    const I2cEvent& e = hub.i2cLog().at(s);
    if (e.kind != I2cEv::Scan || !(e.data & kScanActionBusy)) continue;
    ++busy;
    TEST_ASSERT_EQUAL_UINT8(1 | 4, e.arg);  // 0x44·0x6B 응답, 0x62 안 함
  }
  TEST_ASSERT_TRUE(busy >= 10);
  TEST_ASSERT_EQUAL(1, countAction(hub.i2cLog(), Action::Scd41SelfTest, kActStart));
  TEST_ASSERT_EQUAL(1, countAction(hub.i2cLog(), Action::Scd41SelfTest, kActDone));
  // SEN68 재부팅·SHT45 가열도 같은 규칙
  hub.logEvent(t, I2cEv::Line, 0, 0, true);
  const uint32_t problems2 = hub.i2cPatrol().problems;
  TEST_ASSERT_TRUE(hub.startAction(Action::Sen68Reset, t));
  for (; t < 26000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(1, countAction(hub.i2cLog(), Action::Sen68Reset, kActDone));
  TEST_ASSERT_TRUE(hub.startAction(Action::Sht45Heat, t));
  for (; t < 29000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(1, countAction(hub.i2cLog(), Action::Sht45Heat, kActStart));
  TEST_ASSERT_EQUAL(1, countAction(hub.i2cLog(), Action::Sht45Heat, kActDone));
  TEST_ASSERT_EQUAL_UINT32(problems, problems2 - 1);  // 자가 진단 동안 문제 없음 (시험용 logEvent 한 번만)
  TEST_ASSERT_EQUAL_UINT32(problems2, hub.i2cPatrol().problems);
  // 실패도 기록
  bus.device(Scd41Driver::kAddr).respondWords(0x3639, {0x0042});
  TEST_ASSERT_TRUE(hub.startAction(Action::Scd41SelfTest, t));
  for (; t < 42000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(1, countAction(hub.i2cLog(), Action::Scd41SelfTest, kActFailed));
}

// '지금 청소'도 자동 청소와 같은 fan 사건·빠른 점검 구간 (시작 ~ 측정 재개 뒤 30초)
void test_hub_fan_clean_now_log_window() {
  PatrolBus bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  HubConfig cfg;
  cfg.fan_clean_days = 0;
  SensorHub hub(bus, nullptr, cfg);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 70000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolMs, hub.i2cPatrol().interval_ms);
  TEST_ASSERT_TRUE(hub.startAction(Action::Sen68FanClean, t));
  uint32_t end = 0;
  for (; t < 95000; t += 10) {
    hub.poll(t);
    if (!end && !hub.sen68().fanCleaning()) end = t;
  }
  TEST_ASSERT_TRUE(end > 0);
  int fan_start = 0, fan_done = 0, busy = 0;
  for (uint32_t s = hub.i2cLog().first(); s < hub.i2cLog().end(); ++s) {
    const I2cEvent& e = hub.i2cLog().at(s);
    if (e.kind == I2cEv::Fan) (e.data == kFanStart ? fan_start : fan_done) += 1;
    if (e.kind == I2cEv::Scan && (e.data & kScanSen68Busy)) ++busy;
  }
  TEST_ASSERT_EQUAL(1, fan_start);
  TEST_ASSERT_EQUAL(1, fan_done);
  TEST_ASSERT_TRUE(busy >= 15);
  TEST_ASSERT_EQUAL(1, countAction(hub.i2cLog(), Action::Sen68FanClean, kActStart));
  TEST_ASSERT_EQUAL(1, countAction(hub.i2cLog(), Action::Sen68FanClean, kActDone));
  TEST_ASSERT_EQUAL_UINT32(0, hub.i2cPatrol().problems);
  for (; t < end + kI2cPatrolCalmMs - 500; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolFastMs, hub.i2cPatrol().interval_ms);
  for (; t < end + kI2cPatrolCalmMs + 500; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolMs, hub.i2cPatrol().interval_ms);
}
