// test_sensors: I2C 주기 점검·선 상태
#include "sensor_test_util.h"

void test_classify_line() {
  TEST_ASSERT_EQUAL(static_cast<int>(sensors::LineState::PulledUp), static_cast<int>(sensors::classifyLine(true, true)));
  TEST_ASSERT_EQUAL(static_cast<int>(sensors::LineState::Floating), static_cast<int>(sensors::classifyLine(true, false)));
  TEST_ASSERT_EQUAL(static_cast<int>(sensors::LineState::Stuck), static_cast<int>(sensors::classifyLine(false, false)));
  TEST_ASSERT_EQUAL(static_cast<int>(sensors::LineState::Stuck), static_cast<int>(sensors::classifyLine(false, true)));
}

void test_hub_i2c_patrol() {
  PatrolBus bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  SensorHub hub(bus, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 59000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL_UINT32(0, hub.i2cPatrol().runs);  // 켠 뒤 60초 전에는 안 함
  for (; t <= 185000; t += 10) hub.poll(t);
  const I2cPatrol& p = hub.i2cPatrol();
  TEST_ASSERT_EQUAL_UINT32(3, p.runs);  // 60·120·180초 (드라이버가 바쁘면 조금 밀림)
  TEST_ASSERT_TRUE(p.last_ms >= 180000 && p.last_ms < 185000);
  TEST_ASSERT_EQUAL(0, bus.interleaved);
  TEST_ASSERT_EQUAL(9, bus.pings);  // 주소 3개 × 3번, 전체 주소 훑기 없음
  for (int i = 0; i < kExpectedI2cCount; ++i) {
    TEST_ASSERT_EQUAL_UINT32(3, p.ack[i]);
    TEST_ASSERT_EQUAL_UINT32(0, p.nack[i]);
    TEST_ASSERT_TRUE(p.last_ack[i]);
  }
  TEST_ASSERT_TRUE(p.lines_known);
  TEST_ASSERT_EQUAL_UINT32(0, p.sda_low);
  TEST_ASSERT_TRUE(p.last_sda_high && p.last_scl_high);
  // 미룸(deferred)은 시점에 따라 0일 수 있음. 끼어들지 않았는지는 위 interleaved로 확인
  // poll을 드물게(1.5초) 부르면 매번 드라이버가 명령을 보내고 응답 대기로 끝나는 때가 많음 → 미뤘다가 조용할 때 함
  const uint32_t d0 = p.deferred, r0 = p.runs;
  for (; t <= 400000; t += 1500) hub.poll(t);
  TEST_ASSERT_TRUE(p.deferred > d0);
  TEST_ASSERT_TRUE(p.runs > r0);
  TEST_ASSERT_EQUAL(0, bus.interleaved);
}

void test_hub_i2c_patrol_failure_is_log_only() {
  PatrolBus bus;
  fakeSen68(bus);
  fakeScd41(bus);
  // SHT45 없음 → 0x44 ping NACK은 기록만, 문제로도 안 셈 (부팅 뒤 한 번도 응답 안 함)
  SensorHub hub(bus, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 50000; t += 10) hub.poll(t);
  const DriverStats sen_before = hub.sen68().stats();
  const int rec_before = bus.recover_count;
  const uint32_t hub_rec_before = hub.recoveries();
  bus.nack_ping_addr = Sen68Driver::kAddr;  // SEN68은 ping만 NACK, 측정은 정상 → 문제 → 0.5초 점검
  for (; t <= 125000; t += 10) hub.poll(t);
  const I2cPatrol& p = hub.i2cPatrol();
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolFastMs, p.interval_ms);
  TEST_ASSERT_EQUAL_UINT32(1, p.fast_entries);
  TEST_ASSERT_TRUE(p.runs > 120);  // 60초에 첫 점검, 그 뒤 0.5초마다 (65초 ≈ 130번)
  TEST_ASSERT_EQUAL_UINT32(p.runs, p.nack[0]);  // 0x44 없음
  TEST_ASSERT_EQUAL_UINT32(p.runs, p.ack[1]);   // 0x62
  TEST_ASSERT_EQUAL_UINT32(p.runs, p.nack[2]);  // 0x6B ping NACK
  TEST_ASSERT_FALSE(p.last_ack[2]);
  // 센서 상태·통신 통계·버스 복구는 그대로
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(hub.readings().state[kSen68]));
  TEST_ASSERT_EQUAL(static_cast<int>(State::Missing), static_cast<int>(hub.readings().state[kSht45]));
  TEST_ASSERT_EQUAL_UINT32(sen_before.nack, hub.sen68().stats().nack);
  TEST_ASSERT_EQUAL_UINT32(sen_before.restarts, hub.sen68().stats().restarts);
  TEST_ASSERT_TRUE(hub.sen68().stats().ok > sen_before.ok);
  TEST_ASSERT_EQUAL_UINT32(hub_rec_before, hub.recoveries());
  TEST_ASSERT_EQUAL(rec_before, bus.recover_count);
  TEST_ASSERT_EQUAL(0, bus.interleaved);
  // 다시 정상 → 30초 동안 문제 없으면 60초 간격
  bus.nack_ping_addr = -1;
  const uint32_t ok_from = t;
  for (; t < ok_from + kI2cPatrolCalmMs - 1000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolFastMs, p.interval_ms);
  for (; t < ok_from + kI2cPatrolCalmMs + 1000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolMs, p.interval_ms);
  const uint32_t runs = p.runs;
  for (; t < ok_from + kI2cPatrolCalmMs + 50000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL_UINT32(runs, p.runs);  // 60초 간격이라 50초 동안 없음
  // 사건 기록: 간격 바뀜 두 번 (500 → 60000)
  const I2cEventLog& log = hub.i2cLog();
  int modes = 0;
  uint16_t last_mode = 0;
  for (uint32_t s = log.first(); s < log.end(); ++s)
    if (log.at(s).kind == I2cEv::Mode) {
      ++modes;
      last_mode = log.at(s).data;
    }
  TEST_ASSERT_EQUAL(2, modes);
  TEST_ASSERT_EQUAL_UINT16(60000, last_mode);
}

// 점검 간격 설정 (0.4.2): 평소 10·30·60·300초, 빠른 0.5·1·5초. 실행 중 바꾸면 다음 점검이 새 간격 안에
void test_hub_i2c_patrol_settings() {
  for (uint32_t normal : {10000u, 30000u, 300000u}) {
    PatrolBus bus;
    fakeSen68(bus);
    fakeScd41(bus);
    fakeSht45(bus);
    HubConfig hc;
    hc.i2c_patrol_ms = normal;
    SensorHub hub(bus, nullptr, hc);
    uint32_t t = 0;
    hub.begin(t);
    for (; t <= 3 * normal + 5000; t += 10) hub.poll(t);
    TEST_ASSERT_EQUAL_UINT32(normal, hub.i2cPatrol().interval_ms);
    TEST_ASSERT_FALSE(hub.i2cPatrol().fast);
    TEST_ASSERT_EQUAL_UINT32(3, hub.i2cPatrol().runs);
    TEST_ASSERT_EQUAL(0, bus.interleaved);
  }
  for (uint32_t fast : {1000u, 5000u}) {
    PatrolBus bus;
    fakeSen68(bus);
    fakeScd41(bus);
    HubConfig hc;
    hc.i2c_patrol_ms = 10000;
    hc.i2c_patrol_fast_ms = fast;
    SensorHub hub(bus, nullptr, hc);
    uint32_t t = 0;
    hub.begin(t);
    for (; t < 15000; t += 10) hub.poll(t);
    bus.nack_ping_addr = Sen68Driver::kAddr;  // 문제 → 빠른 점검
    for (; t < 25000; t += 10) hub.poll(t);
    const I2cPatrol& p = hub.i2cPatrol();
    TEST_ASSERT_TRUE(p.fast);
    TEST_ASSERT_EQUAL_UINT32(fast, p.interval_ms);
    const uint32_t r0 = p.runs;
    for (; t < 45000; t += 10) hub.poll(t);
    const uint32_t want = 20000 / fast;
    TEST_ASSERT_TRUE(p.runs - r0 >= want - 1 && p.runs - r0 <= want + 1);
  }
  // 실행 중 바꿈: 300초 → 10초면 다음 점검이 10초 안에, 사건 기록 Mode data = 새 간격
  PatrolBus bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  HubConfig hc;
  hc.i2c_patrol_ms = 300000;
  SensorHub hub(bus, nullptr, hc);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 20000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL_UINT32(0, hub.i2cPatrol().runs);
  hub.setI2cPatrol(10000, 0, t);
  for (; t < 31000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL_UINT32(1, hub.i2cPatrol().runs);
  TEST_ASSERT_EQUAL_UINT32(10000, hub.i2cPatrol().interval_ms);
  const I2cEventLog& log = hub.i2cLog();
  uint16_t last_mode = 0;
  for (uint32_t s = log.first(); s < log.end(); ++s)
    if (log.at(s).kind == I2cEv::Mode) last_mode = log.at(s).data;
  TEST_ASSERT_EQUAL_UINT16(10000, last_mode);
  // 길게 바꾸면 다음 점검도 늦어짐 (이미 정한 때가 새 간격보다 빠르면 그대로)
  hub.setI2cPatrol(60000, 0, t);
  const uint32_t r1 = hub.i2cPatrol().runs;
  for (; t < 31000 + 50000; t += 10) hub.poll(t);
  TEST_ASSERT_TRUE(hub.i2cPatrol().runs <= r1 + 1);
  // SHT45 간격·SCD41 빠른 복구도 허브로
  hub.setSht45PeriodMs(30000, t);
  TEST_ASSERT_EQUAL_UINT32(30000, hub.sht45PeriodMs());
  hub.setScd41Recover(false);
  TEST_ASSERT_FALSE(hub.scd41().quickRecover());
}

// 미연결 센서(부팅 뒤 응답 없음)만 있으면 계속 60초
void test_hub_i2c_patrol_missing_sensor_not_problem() {
  PatrolBus bus;
  fakeSen68(bus);
  fakeSht45(bus);  // SCD41 없음 (지금 기기와 같음)
  SensorHub hub(bus, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t <= 185000; t += 10) hub.poll(t);
  const I2cPatrol& p = hub.i2cPatrol();
  TEST_ASSERT_EQUAL_UINT32(3, p.runs);
  TEST_ASSERT_EQUAL_UINT32(3, p.nack[1]);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolMs, p.interval_ms);
  TEST_ASSERT_EQUAL_UINT32(0, p.fast_entries);
  TEST_ASSERT_EQUAL_UINT32(0, p.problems);
  for (uint32_t s = hub.i2cLog().first(); s < hub.i2cLog().end(); ++s)
    TEST_ASSERT_TRUE(hub.i2cLog().at(s).kind != I2cEv::Err);  // SCD41 초기화 재시도 NACK은 기록 안 함
}

// 선이 LOW(붙잡힌 버스)면 ping 없이 선만 기록 (시간 상한·더 꼬이지 않게), 빠른 점검
void test_hub_i2c_patrol_held_lines_skip_pings() {
  PatrolBus bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  SensorHub hub(bus, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 50000; t += 10) hub.poll(t);
  bus.sda = false;
  for (; t < 70000; t += 10) hub.poll(t);
  const I2cPatrol& p = hub.i2cPatrol();
  TEST_ASSERT_EQUAL(0, bus.pings);
  TEST_ASSERT_TRUE(p.runs >= 19);  // 60초부터 0.5초마다
  TEST_ASSERT_EQUAL_UINT32(p.runs, p.skipped);
  TEST_ASSERT_EQUAL_UINT32(p.runs, p.sda_low);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolFastMs, p.interval_ms);
  const I2cEvent& e = hub.i2cLog().at(hub.i2cLog().end() - 1);
  TEST_ASSERT_TRUE(e.kind == I2cEv::Scan);
  TEST_ASSERT_EQUAL_UINT16(kScanSclHigh | kScanSkipped | kScanFast, e.data);
  bus.sda = true;
  for (; t < 72000; t += 10) hub.poll(t);
  TEST_ASSERT_TRUE(bus.pings >= 9);  // 다시 ping
}

// 드라이버 통신 실패(CRC)는 다음 점검을 기다리지 않고 빠른 점검으로 + 사건 기록
void test_hub_i2c_driver_error_goes_fast() {
  PatrolBus bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  SensorHub hub(bus, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 40000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolMs, hub.i2cPatrol().interval_ms);
  bus.device(Sht45Driver::kAddr).corrupt_reads = 1;
  for (; t < 45000; t += 10) hub.poll(t);
  const I2cPatrol& p = hub.i2cPatrol();
  TEST_ASSERT_EQUAL_UINT32(kI2cPatrolFastMs, p.interval_ms);
  TEST_ASSERT_TRUE(p.runs >= 5);  // 60초를 기다리지 않음
  TEST_ASSERT_EQUAL(0, bus.interleaved);
  bool err = false;
  for (uint32_t s = hub.i2cLog().first(); s < hub.i2cLog().end(); ++s) {
    const I2cEvent& e = hub.i2cLog().at(s);
    if (e.kind == I2cEv::Err && e.arg == kSht45 && e.data == kErrCrc) err = true;
  }
  TEST_ASSERT_TRUE(err);
  // SHT45 상태는 드라이버 규칙대로 (1번 실패는 재시도라 Ok 유지)
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(hub.readings().state[kSht45]));
}
