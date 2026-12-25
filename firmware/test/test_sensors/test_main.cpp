// 센서 드라이버·SensorHub 테스트 (가짜 I2C 버스·UART, 시간은 10ms씩 진행)
// 센서별: 정상, CRC 오류, NACK(없음·끊김), 타임아웃, 예열
#include <math.h>
#include <string.h>
#include <unity.h>

#include <vector>

#include "fake_bus.h"
#include "sensor_hub.h"
#include "ze07.h"

using namespace sensors;

// ---- 가짜 센서 응답 -----------------------------------------------------------

static void fakeSen68(FakeI2c& bus) {
  FakeI2c::Device& d = bus.device(Sen68Driver::kAddr);
  d.respondString(0xD014, "SEN68", 16);
  d.respondString(0xD033, "0123456789ABCDEF", 16);
  d.respondWords(0x0202, {0x0001});
  // PM 3.2 / 5.1 / 6.0 / 6.8, RH 42.30, T 23.41, VOC 102, NOx 1, HCHO 12.5
  d.respondWords(0x0467, {32, 51, 60, 68, 4230, 4682, 1020, 10, 125});
  d.respondWords(0xD210, {0, 0});
  d.respondWords(0x0455, {4230, 4682, 30123, 16456});  // 원시값: RH, T, Raw VOC, Raw NOx
  d.respondWords(0x6181, {0x0102, 0x0304, 0x0506, 0x0708});  // VOC 알고리즘 상태 8바이트
}

static void fakeScd41(FakeI2c& bus) {
  FakeI2c::Device& d = bus.device(Scd41Driver::kAddr);
  d.respondWords(0x3682, {0xF896, 0x9F07, 0x3BB7});
  d.respondWords(0x202F, {0x1440});              // SCD41
  d.respondWords(0xE4B8, {0x8006});              // 준비됨
  d.respondWords(0xEC05, {500, 0x6667, 0x5EB9});  // 데이터시트 예: 500ppm, 25°C, 37%
  d.respondWords(0x362F, {0x7FCE});              // FRC 보정량 −50ppm
}

static void fakeSht45(FakeI2c& bus) {
  FakeI2c::Device& d = bus.device(Sht45Driver::kAddr);
  d.cmd_len = 1;
  d.respondWords(0x89, {0x1234, 0x5678});
  d.respondWords(0xFD, {0x6666, 0x8000});  // 25.0°C, 56.5%
}

static std::vector<uint8_t> ze07Frame(uint16_t tenth_ppm) {
  std::vector<uint8_t> f = {0xFF, 0x04, 0x03, 0x01, static_cast<uint8_t>(tenth_ppm >> 8),
                            static_cast<uint8_t>(tenth_ppm & 0xFF), 0x13, 0x88, 0};
  f[8] = ze07::checksum(f.data());
  return f;
}

// t를 to까지 10ms씩 진행하며 poll
template <class D>
static void run(D& drv, uint32_t& t, uint32_t to) {
  for (; t < to; t += 10) drv.poll(t);
}

void setUp() {}
void tearDown() {}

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
  bus.device(Sen68Driver::kAddr).respondWords(0xD210, {0x0000, 0x0000});
  run(d, t, 34000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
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
  run(d, t, 11000);  // 5초 뒤 초기화부터 다시 → 복구
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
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

// ---- SensorHub ---------------------------------------------------------------

struct Change {
  Id id;
  State from, to;
};
static std::vector<Change> g_changes;
static void onChange(Id id, State from, State to, void*) { g_changes.push_back(Change{id, from, to}); }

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
  TEST_ASSERT_EQUAL_STRING("SCD41 시리얼 F8969F073BB7", res.expected[1].id);
  TEST_ASSERT_EQUAL_STRING("SEN68 시리얼 0123456789ABCDEF", res.expected[2].id);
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

// ---- SEN68 자동 팬 세정 (REQ-SEN-13·15) ------------------------------------------

// 명령 목록에서 첫 cmd 이후 순서
static std::vector<uint16_t> after(const std::vector<uint16_t>& c, uint16_t first) {
  for (size_t i = 0; i < c.size(); ++i)
    if (c[i] == first) return std::vector<uint16_t>(c.begin() + i, c.end());
  return std::vector<uint16_t>();
}

void test_fan_clean_schedule() {
  FanCleanSchedule f;
  FanCleanRecord rec;
  f.begin(rec, 0, 0);
  TEST_ASSERT_FALSE(f.record().ever);
  TEST_ASSERT_EQUAL(1, f.days());  // 1~30으로
  f.setDays(31);
  TEST_ASSERT_EQUAL(30, f.days());
  f.setDays(1);
  f.tick(86399000u);
  TEST_ASSERT_FALSE(f.due());
  f.tick(86400000u);
  TEST_ASSERT_TRUE(f.due());
  f.takeDirty();
  // 시각 모를 때 세정 → 0, 같은 부팅에서 시각 받으면 거꾸로 계산
  f.onCleaned();
  TEST_ASSERT_TRUE(f.takeDirty());
  TEST_ASSERT_TRUE(f.record().ever);
  TEST_ASSERT_EQUAL_UINT32(0, f.record().last_epoch);
  TEST_ASSERT_EQUAL_UINT32(0, f.record().since_s);
  f.tick(86400000u + 125500u);
  f.setClock(1800000000u, 86400000u + 125500u);
  TEST_ASSERT_EQUAL_UINT32(125, f.record().since_s);
  TEST_ASSERT_EQUAL_UINT32(1800000000u - 125, f.record().last_epoch);
  TEST_ASSERT_TRUE(f.takeDirty());
  // 시각을 아는 동안 세정 → 그 시각
  f.tick(86400000u + 225500u);
  f.onCleaned();
  TEST_ASSERT_EQUAL_UINT32(1800000100u, f.record().last_epoch);
  // 실패 → 1시간 뒤 다시
  f.requestNow();
  TEST_ASSERT_TRUE(f.due());
  f.onFailed();
  TEST_ASSERT_FALSE(f.due());
  f.requestNow();
  TEST_ASSERT_FALSE(f.due());  // 실패 대기 중
  f.tick(86400000u + 225500u + 3600000u);
  TEST_ASSERT_TRUE(f.due());
}

void test_fan_clean_record_restored_unknown_epoch() {
  // 시각 전에 세정하고 재부팅 → 일시 '모름' 유지, 경과는 이어 셈
  FanCleanSchedule f;
  FanCleanRecord rec;
  rec.last_epoch = 0;
  rec.since_s = 5000;
  rec.ever = true;
  f.begin(rec, 7, 4294900000u);  // millis 넘침 근처에서 시작
  f.tick(4294900000u + 400000u);  // 넘침 지나 400초 뒤
  TEST_ASSERT_EQUAL_UINT32(5400, f.record().since_s);
  f.setClock(1800000000u, 4294900000u + 400000u);
  TEST_ASSERT_EQUAL_UINT32(0, f.record().last_epoch);
  TEST_ASSERT_TRUE(f.record().ever);  // 일시는 '모름'이지만 기록은 있음
  TEST_ASSERT_FALSE(f.takeDirty());
  // 가동 1시간마다 저장 요청
  f.tick(4294900000u + 400000u + 3600000u);
  TEST_ASSERT_TRUE(f.takeDirty());
}

void test_sen68_fan_cleaning_sequence() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  // 단계 중간이면 거절될 수 있으니 받아 줄 때까지
  while (!d.startFanCleaning(t)) { d.poll(t); t += 10; }
  const uint32_t t0 = t;
  TEST_ASSERT_TRUE(d.fanCleaning());
  TEST_ASSERT_FALSE(d.startFanCleaning(t));  // 이미 세정 중
  TEST_ASSERT_EQUAL(static_cast<int>(State::Warmup), static_cast<int>(d.state()));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 5.1f, r.pm25);  // 값 유지
  const FakeI2c::Device& dev = bus.device(Sen68Driver::kAddr);
  run(d, t, t0 + 1300);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x0104));
  TEST_ASSERT_EQUAL(0, dev.countCommand(0x5607));  // stop 뒤 1.4초 기다림 (데이터시트 v1.0 §4.8.2)
  run(d, t, t0 + 1500);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x5607));
  run(d, t, t0 + 11400);
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x0021));  // 세정 10초 동안 측정 시작 안 함
  TEST_ASSERT_EQUAL(static_cast<int>(State::Warmup), static_cast<int>(d.state()));
  run(d, t, t0 + 12500);
  TEST_ASSERT_EQUAL(2, dev.countCommand(0x0021));
  TEST_ASSERT_FALSE(d.fanCleaning());
  TEST_ASSERT_EQUAL(static_cast<int>(Sen68Driver::CleanResult::Done), static_cast<int>(d.takeCleanResult()));
  TEST_ASSERT_EQUAL(static_cast<int>(Sen68Driver::CleanResult::None), static_cast<int>(d.takeCleanResult()));
  // 명령 순서: stop → fan cleaning → start, 그 사이 다른 명령 없음
  const std::vector<uint16_t> seq = after(dev.commands(), 0x0104);
  TEST_ASSERT_TRUE(seq.size() >= 3);
  TEST_ASSERT_EQUAL_HEX16(0x0104, seq[0]);
  TEST_ASSERT_EQUAL_HEX16(0x5607, seq[1]);
  TEST_ASSERT_EQUAL_HEX16(0x0021, seq[2]);
  run(d, t, t0 + 16000);
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_EQUAL(1, dev.countCommand(0x0104));  // 세정 밖에서는 stop 없음
}

void test_sen68_fan_cleaning_failure_recovers() {
  FakeI2c bus;
  fakeSen68(bus);
  Readings r;
  Sen68Driver d(bus, r);
  uint32_t t = 0;
  d.begin(t);
  run(d, t, 3000);
  while (!d.startFanCleaning(t)) { d.poll(t); t += 10; }
  run(d, t, t + 500);  // stop 보냄, 1초 대기 중
  TEST_ASSERT_EQUAL(1, bus.device(Sen68Driver::kAddr).countCommand(0x0104));
  bus.device(Sen68Driver::kAddr).present = false;  // 세정 명령 전에 끊김
  run(d, t, t + 1500);
  TEST_ASSERT_EQUAL(0, bus.device(Sen68Driver::kAddr).countCommand(0x5607));
  TEST_ASSERT_EQUAL(static_cast<int>(State::Error), static_cast<int>(d.state()));
  TEST_ASSERT_FALSE(d.fanCleaning());
  TEST_ASSERT_EQUAL(static_cast<int>(Sen68Driver::CleanResult::Failed), static_cast<int>(d.takeCleanResult()));
  bus.device(Sen68Driver::kAddr).present = true;
  run(d, t, t + 10000);  // 초기화 순서가 측정을 다시 시작
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(d.state()));
  TEST_ASSERT_EQUAL(2, bus.device(Sen68Driver::kAddr).countCommand(0x0021));
}

void test_hub_fan_cleaning() {
  FakeI2c bus;
  fakeSen68(bus);
  HubConfig cfg;
  cfg.fan_clean_days = 1;
  cfg.fan_clean.last_epoch = 1700000000u;
  cfg.fan_clean.since_s = 86400 - 20;  // 20초 뒤 세정
  SensorHub hub(bus, nullptr, cfg);
  g_changes.clear();
  hub.setStateListener(onChange, nullptr);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 15000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(0, bus.device(Sen68Driver::kAddr).countCommand(0x5607));
  FanCleanRecord saved;
  for (; t < 40000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(1, bus.device(Sen68Driver::kAddr).countCommand(0x5607));
  FanCleanInfo f = hub.fanClean();
  TEST_ASSERT_FALSE(f.running);
  TEST_ASSERT_EQUAL_UINT32(1, f.done);
  TEST_ASSERT_EQUAL(1, f.days);
  TEST_ASSERT_EQUAL_UINT32(0, f.last_epoch);  // 시각 모름
  TEST_ASSERT_TRUE(f.since_s < 30);
  TEST_ASSERT_TRUE(hub.takeFanCleanSave(&saved));
  TEST_ASSERT_EQUAL_UINT32(0, saved.last_epoch);
  TEST_ASSERT_FALSE(hub.takeFanCleanSave(&saved));
  TEST_ASSERT_EQUAL(static_cast<int>(State::Ok), static_cast<int>(hub.readings().state[kSen68]));
  bool to_warm = false;
  for (size_t i = 0; i < g_changes.size(); ++i)
    to_warm |= g_changes[i].id == kSen68 && g_changes[i].from == State::Ok && g_changes[i].to == State::Warmup;
  TEST_ASSERT_TRUE(to_warm);
  // 허브 시각을 받으면 일시를 거꾸로 채움
  hub.setClock(1800000000u, t);
  const uint32_t since = hub.fanClean().since_s;
  TEST_ASSERT_EQUAL_UINT32(1800000000u - since, hub.fanClean().last_epoch);
  TEST_ASSERT_TRUE(hub.takeFanCleanSave(&saved));
  TEST_ASSERT_EQUAL_UINT32(1800000000u - since, saved.last_epoch);
  // 다음 주기 전에는 다시 안 함
  for (; t < 70000; t += 10) hub.poll(t);
  TEST_ASSERT_EQUAL(1, bus.device(Sen68Driver::kAddr).countCommand(0x5607));
}

void test_classify_line() {
  TEST_ASSERT_EQUAL(static_cast<int>(sensors::LineState::PulledUp), static_cast<int>(sensors::classifyLine(true, true)));
  TEST_ASSERT_EQUAL(static_cast<int>(sensors::LineState::Floating), static_cast<int>(sensors::classifyLine(true, false)));
  TEST_ASSERT_EQUAL(static_cast<int>(sensors::LineState::Stuck), static_cast<int>(sensors::classifyLine(false, false)));
  TEST_ASSERT_EQUAL(static_cast<int>(sensors::LineState::Stuck), static_cast<int>(sensors::classifyLine(false, true)));
}

// 주기 I2C 점검 (사용자 2026-12-25): 60초마다 주소만 ping, 드라이버 명령–응답 사이에 끼어들지 않음,
// 실패가 센서 상태·통계·버스 복구에 영향 없음, 누적
namespace {
struct PatrolBus : FakeI2c {
  int pings = 0, interleaved = 0;
  int nack_ping_addr = -1;  // 이 주소는 ping만 NACK (드라이버 명령은 정상)
  bool sda = true, scl = true;
  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    if (len == 0) {
      ++pings;
      // 응답을 아직 안 읽은 명령이 있으면 끼어든 것 (SHT45 측정 중 포함)
      for (uint8_t a : {Sht45Driver::kAddr, Scd41Driver::kAddr, Sen68Driver::kAddr})
        if (has(a) && !device(a).pending.empty()) ++interleaved;
      if (addr == nack_ping_addr) return false;
    }
    return FakeI2c::write(addr, data, len);
  }
  bool readLines(bool* s, bool* c) override {
    *s = sda;
    *c = scl;
    return true;
  }
};
}  // namespace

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

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_classify_line);
  RUN_TEST(test_sen68_normal);
  RUN_TEST(test_sen68_warmup_until_nox_hcho);
  RUN_TEST(test_sen68_fresh_start_sets_value_warmup);
  RUN_TEST(test_sen68_already_measuring_no_warmup);
  RUN_TEST(test_sen68_warmup_cap);
  RUN_TEST(test_scd41_warmup_until_second_reading);
  RUN_TEST(test_sen68_crc_error_retried);
  RUN_TEST(test_sen68_missing);
  RUN_TEST(test_sen68_raw_and_voc_state);
  RUN_TEST(test_sen68_raw_failure_harmless);
  RUN_TEST(test_sen68_nack_error_and_recover);
  RUN_TEST(test_sen68_timeout);
  RUN_TEST(test_sen68_status_register);
  RUN_TEST(test_sen68_offset_at_runtime);
  RUN_TEST(test_scd41_init_sequence_and_measure);
  RUN_TEST(test_scd41_warmup_until_data);
  RUN_TEST(test_scd41_old_firmware_variant_unknown);
  RUN_TEST(test_scd41_frc);
  RUN_TEST(test_scd41_frc_failed);
  RUN_TEST(test_scd41_crc_and_nack);
  RUN_TEST(test_scd41_timeout);
  RUN_TEST(test_scd41_missing);
  RUN_TEST(test_scd41_altitude_change_restarts);
  RUN_TEST(test_sht45_normal);
  RUN_TEST(test_sht45_rh_clamped);
  RUN_TEST(test_sht45_crc_errors);
  RUN_TEST(test_sht45_missing);
  RUN_TEST(test_ze07_states);
  RUN_TEST(test_ze07_no_stream);
  RUN_TEST(test_hub_all_sensors);
  RUN_TEST(test_hub_scan);
  RUN_TEST(test_expected_i2c_addresses_match_drivers);
  RUN_TEST(test_fan_clean_schedule);
  RUN_TEST(test_fan_clean_record_restored_unknown_epoch);
  RUN_TEST(test_sen68_fan_cleaning_sequence);
  RUN_TEST(test_sen68_fan_cleaning_failure_recovers);
  RUN_TEST(test_hub_fan_cleaning);
  RUN_TEST(test_hub_i2c_patrol);
  RUN_TEST(test_hub_i2c_patrol_failure_is_log_only);
  RUN_TEST(test_hub_i2c_patrol_missing_sensor_not_problem);
  RUN_TEST(test_hub_i2c_patrol_held_lines_skip_pings);
  RUN_TEST(test_hub_i2c_driver_error_goes_fast);
  RUN_TEST(test_hub_i2c_log_events);
  RUN_TEST(test_i2c_event_log_ring);
  RUN_TEST(test_hub_log_event_public);
  RUN_TEST(test_hub_i2c_patrol_stops_when_bus_drops);
  RUN_TEST(test_hub_log_boot_first);
  RUN_TEST(test_hub_log_lines_restart_state);
  RUN_TEST(test_hub_i2c_patrol_fan_clean_window);
  return UNITY_END();
}
