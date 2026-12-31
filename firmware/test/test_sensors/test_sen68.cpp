// test_sensors: SEN68 드라이버
#include "sensor_test_util.h"

// ---- SEN68 -------------------------------------------------------------------

void test_sen68_normal() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  Sen68Driver d(bus, r);
  d.setTempOffset(-1.5f);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_EQUAL_STRING("SEN68", r.sen68_product);
  TEST_ASSERT_EQUAL_STRING("0123456789ABCDEF", r.sen68_serial);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 5.1f, r.pm25);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 12.5f, r.hcho_ppb);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 23.41f, r.sen68_temp_c);
  TEST_ASSERT_EQUAL_UINT16(51, r.raw.sen68[1]);
  TEST_ASSERT_TRUE(r.raw.updated_ms[kSen68] > 0);
  const FakeI2c::Device& dev = bus.device(Sen68Driver::kAddr);
  TEST_ASSERT_EQUAL(static_cast<long>(static_cast<uint16_t>(-300)), dev.lastArg(0x60B2, 0));
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x0021));
  TEST_ASSERT_EQUAL(0, dev.countCommand(0x0104));  // 측정을 끄지 않음
  TEST_ASSERT_EQUAL(0, dev.countCommand(0x5607));  // 팬 세정은 주기가 됐을 때만 (DEC-SEN-07)
  TEST_ASSERT_TRUE(d.stats().ok >= 1);
}

void test_sen68_warmup_until_nox_hcho() {
  FakeI2c bus;
  fakeSen68(bus);
  bus.device(Sen68Driver::kAddr).respondWords(0x0467, {32, 51, 60, 68, 4230, 4682, 1020, 0x7FFF, 0xFFFF});
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 5000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Warmup), static_cast<int>(d.state()));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 5.1f, r.pm25);  // PM은 예열 중에도 나옴
  TEST_ASSERT_TRUE(isnan(r.nox_index));
  // NOx·HCHO가 나오면 Ok
  bus.device(Sen68Driver::kAddr).respondWords(0x0467, {32, 51, 60, 68, 4230, 4682, 1020, 10, 125});
  run(d, t, 7000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
}

// 새로 켠 SEN68 (시작 전 data ready False): 값별 예열·학습 끝 시각 (REQ-SEN-17, DEC-SEN-10)
void test_sen68_fresh_start_sets_value_warmup() {
  FakeI2c bus;
  fakeSen68(bus);
  bus.device(Sen68Driver::kAddr).respondWords(0x0202, {0x0000});  // 아직 측정 안 함
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 2500);  // 시작 전 묻기 약 1.3초 → 시작
  TEST_ASSERT_EQUAL(1, bus.device(Sen68Driver::kAddr).countCommand(0x0021));
  bus.device(Sen68Driver::kAddr).respondWords(0x0202, {0x0001});
  run(d, t, 4000);
  const uint32_t s0 = 1300, s1 = 2500;  // 시작 시각 범위
  TEST_ASSERT_UINT32_WITHIN((s1 - s0) / 2, (s0 + s1) / 2 + Sen68Driver::kPmWarmMs, r.warm_until_ms[kWarmPm]);
  TEST_ASSERT_UINT32_WITHIN((s1 - s0) / 2, (s0 + s1) / 2 + Sen68Driver::kHchoWarmMs, r.warm_until_ms[kWarmHcho]);
  TEST_ASSERT_UINT32_WITHIN((s1 - s0) / 2, (s0 + s1) / 2 + Sen68Driver::kNoxWarmMs, r.warm_until_ms[kWarmNox]);
  TEST_ASSERT_UINT32_WITHIN((s1 - s0) / 2, (s0 + s1) / 2 + Sen68Driver::kVocLearnMs, r.learn_until_ms[kWarmVoc]);
  TEST_ASSERT_EQUAL_UINT32(0, r.warm_until_ms[kWarmCo2]);
  // 팬 세정: 세정 동안 + 다시 시작 뒤 30초 PM 예열, 가스는 그대로
  const uint32_t hcho = r.warm_until_ms[kWarmHcho];
  const uint32_t t0 = t;
  TEST_ASSERT_TRUE(d.startFanCleaning(t));
  TEST_ASSERT_TRUE(r.warm_until_ms[kWarmPm] >= t0 + Sen68Driver::kFanCleanWaitMs + Sen68Driver::kPmWarmMs);
  run(d, t, t0 + 15000);
  TEST_ASSERT_EQUAL(2, bus.device(Sen68Driver::kAddr).countCommand(0x0021));
  TEST_ASSERT_TRUE(r.warm_until_ms[kWarmPm] >= t0 + Sen68Driver::kFanCleanWaitMs + Sen68Driver::kPmWarmMs);
  TEST_ASSERT_EQUAL_UINT32(hcho, r.warm_until_ms[kWarmHcho]);
}

// ESP만 재시작 (센서는 측정 중, data ready True): 예열 없음
void test_sen68_already_measuring_no_warmup() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  r.warm_until_ms[kWarmHcho] = 12345;  // 이전 값이 남아 있어도 지움
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  for (int w = 0; w < kWarmCount; ++w) TEST_ASSERT_EQUAL_UINT32(0, r.warm_until_ms[w]);
  TEST_ASSERT_EQUAL_UINT32(0, r.learn_until_ms[kWarmVoc]);
  TEST_ASSERT_EQUAL(1, bus.device(Sen68Driver::kAddr).countCommand(0x0021));  // 시작 명령은 그대로 보냄
}

void test_sen68_warmup_cap() {
  FakeI2c bus;
  fakeSen68(bus);
  bus.device(Sen68Driver::kAddr).respondWords(0x0467, {32, 51, 60, 68, 4230, 4682, 1020, 0x7FFF, 0xFFFF});
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, Sen68Driver::kWarmupMaxMs + 3000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
}

void test_sen68_crc_error_retried() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  bus.device(Sen68Driver::kAddr).corrupt_reads = 1;
  run(d, t, 6000);
  TEST_ASSERT_EQUAL_UINT32(1, d.stats().crc);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 5.1f, r.pm25);
}

void test_sen68_missing() {
  FakeI2c bus;  // 장치 없음
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 12000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Missing), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(d.stats().restarts >= 2);  // 5초마다 다시 시도
  // 한 번도 응답 안 한 장치: 처음 kInitRecoveries번 실패까지는 복구 요청 (부팅 때 SDA 붙잡힘 대비, 2026-12-23)
  TEST_ASSERT_TRUE(d.takeRecoveryRequest());
  run(d, t, 40000);  // 초기화 실패가 kInitRecoveries번을 넘김
  TEST_ASSERT_TRUE(d.stats().restarts > Sen68Driver::kInitRecoveries);
  d.takeRecoveryRequest();
  run(d, t, 60000);
  TEST_ASSERT_FALSE(d.takeRecoveryRequest());  // 그 뒤로는 아예 없는 장치 때문에 복구하지 않음
  TEST_ASSERT_EQUAL(static_cast<int>(State::Missing), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(isnan(r.pm25));
}

// 기록용 원시값·VOC 알고리즘 상태 (사용자 2026-12-25): 측정값 다음에 읽고, 측정값은 빠지지 않음
void test_sen68_raw_and_voc_state() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_EQUAL_UINT16(30123, r.sen68_raw_voc);
  TEST_ASSERT_EQUAL_UINT16(16456, r.sen68_raw_nox);
  TEST_ASSERT_TRUE(r.sen68_raw_ms > 0);
  const uint8_t want[8] = {1, 2, 3, 4, 5, 6, 7, 8};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(want, r.sen68_voc_state, 8);
  const FakeI2c::Device& dev = bus.device(Sen68Driver::kAddr);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x6181));
  // 측정값 읽기 다음에만: 0x0455 바로 앞 명령은 늘 0x0467
  const std::vector<uint16_t> c = dev.commands();
  for (size_t i = 0; i < c.size(); ++i)
    if (c[i] == 0x0455) TEST_ASSERT_EQUAL_HEX16(0x0467, c[i - 1]);
  for (size_t i = 0; i < dev.writes.size(); ++i)  // Set(인자 붙은 0x6181)은 보내지 않음
    if (dev.code(dev.writes[i]) == 0x6181) TEST_ASSERT_EQUAL(2u, dev.writes[i].size());
  const uint32_t ok0 = d.stats().ok;
  run(d, t, 63100);  // 60초: 측정값은 거의 매초, 상태는 60초에 한 번 더
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x6181));
  TEST_ASSERT_TRUE(d.stats().ok - ok0 >= 56);  // 측정 주기(1초 + 준비 확인·읽기 약 50ms)가 밀리지 않음: 60초에 57번
  TEST_ASSERT_EQUAL(dev.countCommand(0x0467), dev.countCommand(0x0455));
}

// 기록용 읽기가 실패해도 측정·상태·복구에는 영향 없음, 통신 통계에는 보임
void test_sen68_raw_failure_harmless() {
  FakeI2c bus;
  fakeSen68(bus);
  bus.device(Sen68Driver::kAddr).responses.erase(0x0455);  // 원시값 읽기 → 읽기 NACK
  bus.device(Sen68Driver::kAddr).responses.erase(0x6181);
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 20000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 5.1f, r.pm25);
  TEST_ASSERT_FALSE(d.takeRecoveryRequest());
  TEST_ASSERT_EQUAL_UINT32(0, d.stats().restarts);
  TEST_ASSERT_TRUE(d.stats().nack >= 15);  // 숨기지 않음
  TEST_ASSERT_TRUE(d.stats().ok >= 15);
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, r.sen68_raw_voc);
  TEST_ASSERT_EQUAL_UINT32(0, r.sen68_raw_ms);
  TEST_ASSERT_EQUAL_UINT32(0, r.sen68_voc_state_ms);
}

void test_sen68_nack_error_and_recover() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  bus.device(Sen68Driver::kAddr).present = false;  // 선 빠짐
  run(d, t, 5000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Error), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(isnan(r.pm25));
  TEST_ASSERT_TRUE(d.takeRecoveryRequest());
  bus.device(Sen68Driver::kAddr).present = true;
  run(d, t, 15000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 5.1f, r.pm25);
}

void test_sen68_timeout() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  bus.device(Sen68Driver::kAddr).respondWords(0x0202, {0x0000});  // 계속 준비 안 됨
  run(d, t, 3000 + 3 * Sen68Driver::kDataTimeoutMs + 1000);
  TEST_ASSERT_TRUE(d.stats().timeout >= 3);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Error), static_cast<int>(d.state()));
}

void test_sen68_status_register() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  bus.device(Sen68Driver::kAddr).respondWords(0xD210, {0x0020, 0x0000});  // bit 21 팬 속도 경고
  run(d, t, 12000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(d.fanSpeedWarning());
  bus.device(Sen68Driver::kAddr).respondWords(0xD210, {0x0000, 0x0800});  // bit 11 PM 오류
  run(d, t, 23000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Error), static_cast<int>(d.state()));
  TEST_ASSERT_EQUAL_HEX32(0x0800, r.sen68_status);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 5.1f, r.pm25);  // 센서가 알린 오류는 값 유지
  TEST_ASSERT_TRUE(d.errorCause() == FailKind::Status);  // 오류 종류: 상태 레지스터
  bus.device(Sen68Driver::kAddr).respondWords(0xD210, {0x0000, 0x0000});
  run(d, t, 34000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_TRUE(d.errorCause() == FailKind::None);  // 정상이면 사라짐
  TEST_ASSERT_TRUE(d.lastError() == FailKind::Status);  // 기록용은 남음
}

void test_sen68_offset_at_runtime() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  d.setTempOffset(2.0f);
  run(d, t, 4000);
  const FakeI2c::Device& dev = bus.device(Sen68Driver::kAddr);
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x60B2));
  TEST_ASSERT_EQUAL(400, dev.lastArg(0x60B2, 0));
  TEST_ASSERT_EQUAL(0, dev.lastArg(0x60B2, 3));  // slot 0
}
