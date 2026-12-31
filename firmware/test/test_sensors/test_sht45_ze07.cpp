// test_sensors: SHT45·ZE07 드라이버
#include "sensor_test_util.h"

// ---- SHT45 -------------------------------------------------------------------

void test_sht45_normal() {
  FakeI2c bus;
  fakeSht45(bus);
  Readings r;
  Sht45Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 100);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.0f, r.temp_c);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 56.5f, r.rh);
  TEST_ASSERT_TRUE(r.sht45_serial == 0x12345678ull);
  const std::vector<uint16_t> c = bus.device(Sht45Driver::kAddr).commands();
  TEST_ASSERT_EQUAL_HEX16(0x94, c[0]);
  TEST_ASSERT_EQUAL_HEX16(0x89, c[1]);
  TEST_ASSERT_EQUAL_HEX16(0xFD, c[2]);
  run(d, t, 4100);
  TEST_ASSERT_EQUAL(3, bus.device(Sht45Driver::kAddr).countCommand(0xFD));  // 2초 주기
}

// 측정 간격 설정 (0.4.2): 1·2·5·10·30초 모두 그 간격으로 측정, 길게 기다리는 중 짧게 바꾸면 바로
void test_sht45_period_setting() {
  for (uint32_t s : {1u, 2u, 5u, 10u, 30u}) {
    FakeI2c bus;
    fakeSht45(bus);
    Readings r;
    Sht45Driver d(bus, r);
    uint32_t t = 0;
    d.setPeriodMs(t, s * 1000);
    d.begin(t);
    run(d, t, 100);
    const int first = bus.device(Sht45Driver::kAddr).countCommand(0xFD);
    TEST_ASSERT_EQUAL(1, first);
    run(d, t, 100 + 120000);
    TEST_ASSERT_EQUAL(1 + static_cast<int>(120 / s), bus.device(Sht45Driver::kAddr).countCommand(0xFD));
    TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  }
  FakeI2c bus;
  fakeSht45(bus);
  Readings r;
  Sht45Driver d(bus, r);
  uint32_t t = 0;
  d.setPeriodMs(t, 30000);
  d.begin(t);
  run(d, t, 1000);  // 첫 측정 뒤 30초 대기 중
  const int n = bus.device(Sht45Driver::kAddr).countCommand(0xFD);
  d.setPeriodMs(t, 1000);
  TEST_ASSERT_EQUAL_UINT32(1000, d.periodMs());
  run(d, t, 2100);
  TEST_ASSERT_TRUE(bus.device(Sht45Driver::kAddr).countCommand(0xFD) >= n + 1);
  d.setPeriodMs(t, 0);  // 0은 무시
  TEST_ASSERT_EQUAL_UINT32(1000, d.periodMs());
}

// 멈춤 판정이 설정 간격을 따름 (0.4.2): SHT45 30초 간격이면 측정 사이에 '멈춤' 없음 (기준 = 간격 × 3).
// 화면은 hub.sht45PeriodMs()를 ui::beatJudge에 넘김. 옛 고정 2초로 보면 멈춤으로 잘못 봄 (이 시험이 그 차이를 보임)
void test_sht45_stale_follows_period() {
  for (uint32_t s : {1u, 2u, 5u, 10u, 30u}) {
    FakeI2c bus;
    fakeSen68(bus);
    fakeScd41(bus);
    fakeSht45(bus);
    HubConfig hc;
    hc.sht45_period_ms = s * 1000;
    SensorHub hub(bus, nullptr, hc);
    uint32_t t = 0;
    hub.begin(t);
    int stale = 0, stale_fixed = 0;
    for (; t < 300000; t += 10) {
      hub.poll(t);
      const uint32_t up = hub.readings().raw.updated_ms[kSht45];
      if (t < 15000 || up == 0) continue;
      ui::BeatIn in;
      in.updated_ms = up;
      stale += ui::beatStale(in, t, hub.sht45PeriodMs());
      stale_fixed += ui::beatStale(in, t, 2000);
    }
    TEST_ASSERT_EQUAL_MESSAGE(0, stale, "설정 간격으로는 멈춤 없음");
    if (s >= 10) TEST_ASSERT_TRUE(stale_fixed > 0);  // 5초는 옛 기준(최소 6초)보다 짧아 차이 없음
    // 정말 멈추면 간격 × 3 (최소 5초) 뒤 멈춤
    bus.device(Sht45Driver::kAddr).present = false;
    const uint32_t up = hub.readings().raw.updated_ms[kSht45];
    for (; t < up + ui::beatStaleMs(s * 1000) + 2000; t += 10) hub.poll(t);
    ui::BeatIn in;
    in.updated_ms = hub.readings().raw.updated_ms[kSht45];
    TEST_ASSERT_EQUAL_UINT32(up, in.updated_ms);
    TEST_ASSERT_TRUE(ui::beatStale(in, t, hub.sht45PeriodMs()));
  }
}

void test_sht45_rh_clamped() {
  TEST_ASSERT_EQUAL_FLOAT(0.0f, Sht45Driver::rhPct(0));
  TEST_ASSERT_EQUAL_FLOAT(100.0f, Sht45Driver::rhPct(0xFFFF));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -45.0f, Sht45Driver::tempC(0));
}

void test_sht45_crc_errors() {
  FakeI2c bus;
  fakeSht45(bus);
  Readings r;
  Sht45Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 100);
  bus.device(Sht45Driver::kAddr).corrupt_reads = 1;
  run(d, t, 2500);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  bus.device(Sht45Driver::kAddr).corrupt_reads = 3;  // 연속 3번 → Error
  run(d, t, 5000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Error), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(isnan(r.temp_c));
  TEST_ASSERT_EQUAL_UINT32(4, d.stats().crc);
  TEST_ASSERT_TRUE(d.errorCause() == FailKind::Crc);  // Error로 넘어가게 한 마지막 실패
  run(d, t, 11000);  // 5초 뒤 초기화부터 다시 → 복구
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(d.errorCause() == FailKind::None);
  // 응답 끊김 → NACK 원인
  bus.device(Sht45Driver::kAddr).present = false;
  run(d, t, 14000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Error), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(d.errorCause() == FailKind::Nack);
}

// 허브가 Readings.fault에 원인을 옮김 (화면 오류 종류), ZE07은 신호 없음
void test_hub_fault_kinds() {
  FakeI2c bus;
  fakeSen68(bus);
  fakeScd41(bus);
  fakeSht45(bus);
  SensorHub hub(bus, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 20000; t += 10) hub.poll(t);
  TEST_ASSERT_TRUE(hub.readings().fault[kSht45] == FailKind::None);
  bus.device(Sht45Driver::kAddr).corrupt_reads = 100;
  for (; t < 23000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Error), static_cast<int>(hub.readings().state[kSht45]));
  TEST_ASSERT_TRUE(hub.readings().fault[kSht45] == FailKind::Crc);
  TEST_ASSERT_TRUE(hub.readings().fault[kSen68] == FailKind::None);
  bus.device(Sht45Driver::kAddr).corrupt_reads = 0;
  for (; t < 40000; t += 10) hub.poll(t);
  TEST_ASSERT_TRUE(hub.readings().fault[kSht45] == FailKind::None);
}

void test_sht45_missing() {
  FakeI2c bus;
  Readings r;
  Sht45Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 1000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Missing), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(d.stats().nack >= 1);
}

// ---- ZE07 --------------------------------------------------------------------

void test_ze07_states() {
  FakeStream s;
  Readings r;
  Ze07Driver d(&s, r);
  uint32_t t = 0;
  d.begin(t, 3000);  // 예열 3초 (시험용)
  run(d, t, 1000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Missing), static_cast<int>(d.state()));
  s.push(ze07Frame(15));
  run(d, t, 1100);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Warmup), static_cast<int>(d.state()));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.5f, r.co_ppm);
  TEST_ASSERT_EQUAL_UINT16(15, r.raw.ze07);
  // 1초마다 프레임, 예열 끝나면 Ok
  for (int i = 0; i < 4; ++i) {
    s.push(ze07Frame(20));
    run(d, t, t + 1000);
  }
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.0f, r.co_ppm);
  // 체크섬 틀린 프레임은 버림
  std::vector<uint8_t> bad = ze07Frame(99);
  bad[8] ^= 1;
  s.push(bad);
  run(d, t, t + 100);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.0f, r.co_ppm);
  TEST_ASSERT_EQUAL_UINT32(1, d.badFrames());
  // 5초 무응답 → Error, 값 NAN
  run(d, t, t + Ze07Driver::kTimeoutMs + 100);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Error), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(isnan(r.co_ppm));
  s.push(ze07Frame(30));
  run(d, t, t + 100);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
}

void test_ze07_no_stream() {
  Readings r;
  Ze07Driver d(nullptr, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 10000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Missing), static_cast<int>(d.state()));
}
