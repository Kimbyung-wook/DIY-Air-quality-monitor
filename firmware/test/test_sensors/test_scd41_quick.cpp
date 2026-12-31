// test_sensors: SCD41 빠른 복구
#include "sensor_test_util.h"

// ---- SCD41 빠른 복구 (0.4.2) ----------------------------------------------------
// 실제 주기를 흉내 내는 SCD41: 측정 시작 명령 뒤 interval마다 새 값 (밀리면 period_ms를 늘림).
// hang_from 뒤로는 값이 안 나옴 (센서 멈춤). fix_on_restart면 그 뒤 측정 시작 명령으로 풀림
struct Scd41Sim {
  FakeI2c& bus;
  uint32_t period_ms;
  uint32_t start_ms = 0;
  int starts = 0, reads = 0, consumed = 0;
  bool running = false;
  uint32_t hang_from = 0xFFFFFFFFu;
  bool hung = false, fix_on_restart = true;
  Scd41Sim(FakeI2c& b, uint32_t p) : bus(b), period_ms(p) {}
  void step(uint32_t t) {
    FakeI2c::Device& d = bus.device(Scd41Driver::kAddr);
    const int s = d.countCommand(0x21AC) + d.countCommand(0x21B1);
    if (s != starts) {
      starts = s;
      running = true;
      start_ms = t;
      consumed = 0;
      if (hung && fix_on_restart) hung = false;
    }
    if (d.countCommand(0x3F86) && !running) running = false;
    const int r = d.countCommand(0xEC05);
    if (r != reads) {
      consumed += r - reads;
      reads = r;
    }
    if (t >= hang_from && !hung) {
      hung = true;
      hang_from = 0xFFFFFFFFu;
    }
    const int produced = running && !hung ? static_cast<int>((t - start_ms) / period_ms) : consumed;
    d.respondWords(0xE4B8, {static_cast<uint16_t>(produced > consumed ? 0x8006 : 0x8000)});
  }
};

static void runSim(Scd41Driver& d, Scd41Sim& sim, uint32_t& t, uint32_t to) {
  for (; t < to; t += 10) {
    sim.step(t);
    d.poll(t);
  }
}

// 정상 30초 주기 (센서가 3% 느려도)·5초 주기: 부팅 뒤 첫 값, 10분 동안 헛재시작 없음
void test_scd41_quick_no_false_restart() {
  for (uint32_t period : {30000u, 30900u}) {
    FakeI2c bus;
    fakeScd41(bus);
    Readings r;
    Scd41Driver d(bus, r);
    Scd41Sim sim(bus, period);
    uint32_t t = 0;
    d.begin(t);
    runSim(d, sim, t, 29000);
    TEST_ASSERT_EQUAL(static_cast<int>(State::Warmup), static_cast<int>(d.state()));  // 첫 값은 약 30초 뒤
    runSim(d, sim, t, 40000);
    TEST_ASSERT_FALSE(isnan(r.co2_ppm));
    runSim(d, sim, t, 600000);
    TEST_ASSERT_EQUAL_UINT32(0, d.quickRestarts());
    TEST_ASSERT_EQUAL_UINT32(0, d.stats().restarts);
    TEST_ASSERT_EQUAL_UINT32(0, d.stats().timeout);
    TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
    TEST_ASSERT_TRUE(d.stats().ok >= 18);
    TEST_ASSERT_FALSE(d.takeRecoveryRequest());
  }
  FakeI2c bus;
  fakeScd41(bus);
  Readings r;
  Scd41Driver d(bus, r);
  Scd41Sim sim(bus, 5150);
  uint32_t t = 0;
  d.begin(t, false);
  runSim(d, sim, t, 300000);
  TEST_ASSERT_EQUAL_UINT32(0, d.quickRestarts());
  TEST_ASSERT_EQUAL_UINT32(0, d.stats().timeout);
  TEST_ASSERT_TRUE(d.stats().ok >= 50);
}

// 값이 멈춤 → 예정 + 10초에 바로 다시 시작 (예전: 3분 30초), 값·상태 유지, 복구 요청 없음, 그 뒤 정상
void test_scd41_quick_restart_on_stall() {
  FakeI2c bus;
  fakeScd41(bus);
  Readings r;
  Scd41Driver d(bus, r);
  Scd41Sim sim(bus, 30000);
  uint32_t t = 0;
  d.begin(t);
  runSim(d, sim, t, 125000);
  const uint32_t ok_before = d.stats().ok;
  sim.hang_from = t;  // 마지막 값은 약 120초
  const FakeI2c::Device& dev = bus.device(Scd41Driver::kAddr);
  const int starts = dev.countCommand(0x21AC);
  uint32_t restarted_at = 0;
  for (; t < 220000; t += 10) {
    sim.step(t);
    d.poll(t);
    if (!restarted_at && d.quickRestarts() == 1) restarted_at = t;
    if (restarted_at) TEST_ASSERT_FALSE(isnan(r.co2_ppm));  // 다시 시작하는 동안 값 유지
  }
  TEST_ASSERT_TRUE_MESSAGE(restarted_at > 150000 && restarted_at <= 166000, "예정(150초) + 여유 10초 + 확인 간격 5초 안");
  TEST_ASSERT_EQUAL(starts + 1, dev.countCommand(0x21AC));
  TEST_ASSERT_EQUAL_UINT32(1, d.stats().restarts);
  TEST_ASSERT_EQUAL_UINT32(1, d.stats().timeout);
  TEST_ASSERT_FALSE(d.takeRecoveryRequest());
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(d.stats().ok >= ok_before + 1);  // 다시 시작 뒤 새 값
  TEST_ASSERT_EQUAL_UINT32(0, r.warm_until_ms[kWarmCo2]);  // 예열로 돌아가지 않음
}

// 빠른 복구 끔 (설정 scd41_recover, 0.4.2): 값이 멈춰도 빠른 재시작 없음 (예전 규칙)
void test_scd41_quick_recover_off() {
  FakeI2c bus;
  fakeScd41(bus);
  Readings r;
  Scd41Driver d(bus, r);
  d.setQuickRecover(false);
  TEST_ASSERT_FALSE(d.quickRecover());
  Scd41Sim sim(bus, 30000);
  uint32_t t = 0;
  d.begin(t);
  runSim(d, sim, t, 125000);
  sim.hang_from = t;
  runSim(d, sim, t, 220000);
  TEST_ASSERT_EQUAL_UINT32(0, d.quickRestarts());
  d.setQuickRecover(true);  // 다시 켜면 바로 기한 판정
  runSim(d, sim, t, 240000);
  TEST_ASSERT_EQUAL_UINT32(1, d.quickRestarts());
}

// 다시 시작해도 값이 없으면 지금처럼 Error + 버스 복구 요청
void test_scd41_quick_restart_then_error() {
  FakeI2c bus;
  fakeScd41(bus);
  Readings r;
  Scd41Driver d(bus, r);
  Scd41Sim sim(bus, 30000);
  sim.fix_on_restart = false;
  uint32_t t = 0;
  d.begin(t);
  runSim(d, sim, t, 125000);
  sim.hang_from = t;
  uint32_t err_at = 0;
  for (; t < 260000 && !err_at; t += 10) {
    sim.step(t);
    d.poll(t);
    if (d.state() == State::Error) err_at = t;
  }
  TEST_ASSERT_EQUAL_UINT32(1, d.quickRestarts());
  TEST_ASSERT_TRUE_MESSAGE(err_at > 190000 && err_at <= 215000, "빠른 재시작 + 40초 + 확인 간격 안에 Error");
  TEST_ASSERT_TRUE(d.takeRecoveryRequest());
  TEST_ASSERT_TRUE(isnan(r.co2_ppm));
  TEST_ASSERT_EQUAL_UINT32(2, d.stats().timeout);
  TEST_ASSERT_EQUAL(static_cast<int>(FailKind::Timeout), static_cast<int>(d.errorCause()));
}

// 빠른 재시작 사이 5분: 그 안의 멈춤은 예전 규칙 (2주기 + 10초 timeout), 5분 뒤에는 다시 빠르게
void test_scd41_quick_restart_gap() {
  FakeI2c bus;
  fakeScd41(bus);
  Readings r;
  Scd41Driver d(bus, r);
  Scd41Sim sim(bus, 30000);
  uint32_t t = 0;
  d.begin(t);
  runSim(d, sim, t, 125000);
  sim.hang_from = t;
  runSim(d, sim, t, 230000);
  TEST_ASSERT_EQUAL_UINT32(1, d.quickRestarts());
  const uint32_t first = t;
  sim.hang_from = t;  // 곧 다시 멈춤 (마지막 값 약 215초)
  runSim(d, sim, t, first + 50000);
  TEST_ASSERT_EQUAL_UINT32(1, d.quickRestarts());  // 5분 안: 예정 + 10초가 지나도 빠른 재시작 없음
  TEST_ASSERT_EQUAL_UINT32(1, d.stats().timeout);
  runSim(d, sim, t, first + 65000);
  TEST_ASSERT_EQUAL_UINT32(2, d.stats().timeout);  // 예전 규칙: 마지막 값 + 2주기 + 10초 (재시작 없음)
  TEST_ASSERT_EQUAL_UINT32(1, d.quickRestarts());
  TEST_ASSERT_EQUAL_UINT32(1, d.stats().restarts);
  // 예전 규칙으로 3번 실패하면 Error·초기화 → 다시 측정 → 5분이 지난 뒤 멈춤은 다시 빠르게
  runSim(d, sim, t, first + 400000);
  const uint32_t q = d.quickRestarts();
  sim.fix_on_restart = true;
  sim.hang_from = t;
  runSim(d, sim, t, t + 50000);
  TEST_ASSERT_EQUAL_UINT32(q + 1, d.quickRestarts());
}

// 다른 센서 기능(SHT45 가열 등) 중에는 미룸, 끝난 뒤 기한을 새로 셈. 간격·고도 바꿈·FRC·자가 진단은 해당 없음
void test_scd41_quick_restart_not_on_intended_stops() {
  FakeI2c bus;
  fakeScd41(bus);
  Readings r;
  Scd41Driver d(bus, r);
  Scd41Sim sim(bus, 30000);
  uint32_t t = 0;
  d.begin(t);
  runSim(d, sim, t, 125000);
  sim.hang_from = t;
  for (; t < 200000; t += 10) {
    sim.step(t);
    d.holdQuick(t);  // SensorHub: 센서 기능 중
    d.poll(t);
  }
  TEST_ASSERT_EQUAL_UINT32(0, d.quickRestarts());
  runSim(d, sim, t, 235000);
  TEST_ASSERT_EQUAL_UINT32(0, d.quickRestarts());  // 미룬 끝 + 40초 전
  runSim(d, sim, t, 250000);
  TEST_ASSERT_EQUAL_UINT32(1, d.quickRestarts());

  // 간격 바꿈·고도 바꿈·FRC·자가 진단: 측정 루프 밖이라 헛재시작 없음
  FakeI2c b2;
  fakeScd41(b2);
  b2.device(Scd41Driver::kAddr).respondWords(0x3639, {0});
  Readings r2;
  Scd41Driver e(b2, r2);
  Scd41Sim s2(b2, 30000);
  t = 0;
  e.begin(t);
  runSim(e, s2, t, 200000);
  TEST_ASSERT_EQUAL(static_cast<int>(FrcRequest::Accepted), static_cast<int>(e.forceRecalibration(420, t)));
  runSim(e, s2, t, 300000);
  e.setLowPower(false);
  s2.period_ms = 5000;
  runSim(e, s2, t, 360000);
  e.setLowPower(true);
  s2.period_ms = 30000;
  e.setAltitude(300);
  runSim(e, s2, t, 450000);
  TEST_ASSERT_TRUE(e.startOp(Scd41Driver::Op::SelfTest, t));
  runSim(e, s2, t, 600000);
  TEST_ASSERT_EQUAL_UINT32(0, e.quickRestarts());
  TEST_ASSERT_EQUAL_UINT32(0, e.stats().timeout);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(e.state()));
}

// SensorHub: 빠른 복구는 점검 기록에 restart (arg SCD41, data 1)
void test_hub_logs_scd41_quick_restart() {
  FakeI2c bus;
  fakeScd41(bus);
  SensorHub hub(bus, nullptr);
  Scd41Sim sim(bus, 30000);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 125000; t += 10) {
    sim.step(t);
    hub.poll(t);
  }
  const uint32_t from = hub.i2cLog().end();
  sim.hang_from = t;
  for (; t < 220000; t += 10) {
    sim.step(t);
    hub.poll(t);
  }
  TEST_ASSERT_EQUAL_UINT32(1, hub.scd41().quickRestarts());
  int quick = 0, timeouts = 0;
  for (uint32_t s = from; s < hub.i2cLog().end(); ++s) {
    const I2cEvent& e = hub.i2cLog().at(s);
    if (e.kind == I2cEv::Restart && e.arg == kScd41 && e.data == 1) ++quick;
    if (e.kind == I2cEv::Err && e.arg == kScd41 && e.data == kErrTimeout) ++timeouts;
  }
  TEST_ASSERT_EQUAL(1, quick);
  TEST_ASSERT_EQUAL(1, timeouts);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(hub.scd41().state()));
}
