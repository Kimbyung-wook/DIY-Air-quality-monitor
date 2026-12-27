// 센서 드라이버·SensorHub 테스트 (가짜 I2C 버스·UART, 시간은 10ms씩 진행)
// 센서별: 정상, CRC 오류, NACK(없음·끊김), 타임아웃, 예열
#include <math.h>
#include <string.h>
#include <unity.h>

#include <vector>

#include "fake_bus.h"
#include "heartbeat.h"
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
  TEST_ASSERT_EQUAL(0, f.days());  // 0 = 끔 그대로 (0.4.1, 7일로 바꾸지 않음)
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
  RUN_TEST(test_scd41_quick_no_false_restart);
  RUN_TEST(test_scd41_quick_restart_on_stall);
  RUN_TEST(test_scd41_quick_recover_off);
  RUN_TEST(test_scd41_quick_restart_then_error);
  RUN_TEST(test_scd41_quick_restart_gap);
  RUN_TEST(test_scd41_quick_restart_not_on_intended_stops);
  RUN_TEST(test_hub_logs_scd41_quick_restart);
  RUN_TEST(test_sht45_normal);
  RUN_TEST(test_sht45_period_setting);
  RUN_TEST(test_sht45_stale_follows_period);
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
  RUN_TEST(test_hub_i2c_patrol_settings);
  RUN_TEST(test_hub_i2c_patrol_missing_sensor_not_problem);
  RUN_TEST(test_hub_i2c_patrol_held_lines_skip_pings);
  RUN_TEST(test_hub_i2c_driver_error_goes_fast);
  RUN_TEST(test_hub_i2c_log_events);
  RUN_TEST(test_i2c_event_log_ring);
  RUN_TEST(test_hub_fault_kinds);
  RUN_TEST(test_hub_log_event_public);
  RUN_TEST(test_hub_i2c_patrol_stops_when_bus_drops);
  RUN_TEST(test_hub_log_boot_first);
  RUN_TEST(test_hub_log_lines_restart_state);
  RUN_TEST(test_hub_i2c_patrol_fan_clean_window);
  RUN_TEST(test_fan_clean_days_zero_is_off);
  RUN_TEST(test_hub_fan_clean_now);
  RUN_TEST(test_sen68_reset_sequence);
  RUN_TEST(test_sen68_reset_failure_resumes);
  RUN_TEST(test_hub_fan_state);
  RUN_TEST(test_sht45_heater_hold);
  RUN_TEST(test_sht45_heater_nack);
  RUN_TEST(test_scd41_self_test);
  RUN_TEST(test_scd41_self_test_failures_resume);
  RUN_TEST(test_scd41_factory_reset);
  RUN_TEST(test_scd41_interval_and_asc);
  RUN_TEST(test_sen68_remote_pause);
  RUN_TEST(test_scd41_remote_pause);
  RUN_TEST(test_sht45_remote_pause);
  RUN_TEST(test_hub_remote_pause_exclusive);
  RUN_TEST(test_hub_actions_exclusive);
  RUN_TEST(test_hub_sht45_heat_no_error);
  RUN_TEST(test_hub_scd41_settings);
  RUN_TEST(test_hub_action_log_and_patrol_skip);
  RUN_TEST(test_hub_fan_clean_now_log_window);
  return UNITY_END();
}
