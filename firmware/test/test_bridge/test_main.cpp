// sensors::Readings → ui::Snapshot, 센서 허브 → /api/info·FRC 응답 (native): pio test -e native -f test_bridge
#include <unity.h>

#include <ArduinoJson.h>

#include "font_text.h"
#include "sensor_functions.h"

#include <cmath>
#include <cstring>

#include "fake_bus.h"
#include "info_bridge.h"
#include "offset_bridge.h"
#include "config_offsets.h"
#include "offset_view.h"
#include "remote_view_bridge.h"
#include "items.h"
#include "power_monitor.h"
#include "readings_bridge.h"

void setUp() {}
void tearDown() {}

// 보정 오프셋 (0.4.2): 한 번 더하면 스냅샷(화면·API·그래프·허브·경고)이 모두 같은 값. NAN 그대로, 농도 ≥ 0, 습도 0~100,
// SEN68 온도는 센서가 이미 (더하지 않음), VOC·NOx 없음, 보정 전 값은 따로
// 보정 편집 화면 값: 자리마다 맞는 값, 무시는 보임, 없음·오류·예열은 숨김. 화면 계산(ui::offsetApplied) = 실제 적용 값
void test_offset_view() {
  sensors::Readings r;
  r.temp_c = 23; r.rh = 95; r.pm1 = 1; r.pm25 = 2; r.pm4 = 3; r.pm10 = 4;
  r.sen68_temp_c = 24; r.sen68_rh = 41; r.hcho_ppb = 5; r.co2_ppm = 600;
  r.scd41_temp_c = 25; r.scd41_rh = 42; r.co_ppm = 1;
  cfg::Config c;
  c.sht45_temp_offset_c = -0.5f; c.sht45_rh_offset = 20; c.pm_offset_ugm3 = -3; c.sen68_temp_offset_c = -1;
  c.sen68_rh_offset = 2; c.hcho_offset_ppb = 7; c.co2_offset_ppm = -40; c.scd41_temp_offset_c = 1; c.scd41_rh_offset = -2;
  c.co_offset_ppm = 0.5f;
  bridge::Uncorrected u;
  bridge::applyOffsets(&r, bridge::offsetsOf(c), &u);
  u.v5 = 4.7f; u.v3v3_sensor = 3.3f;
  ui::Snapshot s;
  for (auto& st : s.sensors) st = ui::SensorState::Ok;
  s.ignored = ui::kIgnoreAll;
  float v[ui::kOffsetItems];
  bridge::offsetRawView(u, s, v);
  const float raw[ui::kOffsetItems] = {4.7f, 3.3f, 23, 95, 2, 25, 41, 5, 600, 25, 42, 1};
  const float done[ui::kOffsetItems] = {4.7f, 3.3f, r.temp_c, r.rh, r.pm25, r.sen68_temp_c, r.sen68_rh,
                                        r.hcho_ppb, r.co2_ppm, r.scd41_temp_c, r.scd41_rh, r.co_ppm};
  const ui::Offsets o = cfg::offsetsOf(c);
  for (int i = 0; i < ui::kOffsetItems; ++i) {
    TEST_ASSERT_EQUAL_FLOAT(raw[i], v[i]);
    TEST_ASSERT_EQUAL_FLOAT(done[i], ui::offsetApplied(i, v[i], o.v[i]));
  }
  s.sensors[ui::kSht45] = ui::SensorState::Missing;
  s.sensors[ui::kScd41] = ui::SensorState::Error;
  s.sensors[ui::kSen68] = ui::SensorState::Warmup;
  s.warm_left_s[ui::kWarmHcho] = 30;
  bridge::offsetRawView(u, s, v);
  const bool shown[ui::kOffsetItems] = {true, true, false, false, true, true, true, false, false, false, false, true};
  for (int i = 0; i < ui::kOffsetItems; ++i) TEST_ASSERT_EQUAL(shown[i], !std::isnan(v[i]));
}

void test_apply_offsets() {
  cfg::Config c;
  c.sht45_temp_offset_c = -0.5f;
  c.scd41_temp_offset_c = -2.0f;
  c.sen68_temp_offset_c = -1.5f;
  c.sht45_rh_offset = 3.0f;
  c.sen68_rh_offset = 10.0f;
  c.scd41_rh_offset = -20.0f;
  c.co2_offset_ppm = -40;
  c.pm_offset_ugm3 = -2.0f;
  c.hcho_offset_ppb = 12;
  c.co_offset_ppm = -0.5f;
  sensors::Readings r;
  r.pm1 = 1.0f;
  r.pm25 = 5.0f;
  r.pm4 = NAN;
  r.pm10 = 8.0f;
  r.voc_index = 100;
  r.nox_index = 1;
  r.hcho_ppb = 20.0f;
  r.co2_ppm = 30.0f;  // 이상한 값이라도 0 아래로 안 나감
  r.co_ppm = 0.3f;
  r.temp_c = 24.0f;
  r.rh = 98.5f;
  r.sen68_temp_c = 25.0f;  // 센서가 이미 -1.5 넣은 값
  r.sen68_rh = 95.0f;
  r.scd41_temp_c = 27.0f;
  r.scd41_rh = 15.0f;
  bridge::Uncorrected u;
  bridge::applyOffsets(&r, bridge::offsetsOf(c), &u);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, r.pm1);
  TEST_ASSERT_EQUAL_FLOAT(3.0f, r.pm25);
  TEST_ASSERT_TRUE(std::isnan(r.pm4));
  TEST_ASSERT_EQUAL_FLOAT(6.0f, r.pm10);
  TEST_ASSERT_EQUAL_FLOAT(100, r.voc_index);
  TEST_ASSERT_EQUAL_FLOAT(1, r.nox_index);
  TEST_ASSERT_EQUAL_FLOAT(32.0f, r.hcho_ppb);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, r.co2_ppm);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, r.co_ppm);
  TEST_ASSERT_EQUAL_FLOAT(23.5f, r.temp_c);
  TEST_ASSERT_EQUAL_FLOAT(100.0f, r.rh);
  TEST_ASSERT_EQUAL_FLOAT(25.0f, r.sen68_temp_c);  // 이중 적용 없음
  TEST_ASSERT_EQUAL_FLOAT(100.0f, r.sen68_rh);
  TEST_ASSERT_EQUAL_FLOAT(25.0f, r.scd41_temp_c);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, r.scd41_rh);
  // 보정 전
  TEST_ASSERT_EQUAL_FLOAT(1.0f, u.pm1);
  TEST_ASSERT_TRUE(std::isnan(u.pm4));
  TEST_ASSERT_EQUAL_FLOAT(30.0f, u.co2_ppm);
  TEST_ASSERT_EQUAL_FLOAT(0.3f, u.co_ppm);
  TEST_ASSERT_EQUAL_FLOAT(24.0f, u.sht45_temp_c);
  TEST_ASSERT_EQUAL_FLOAT(26.5f, u.sen68_temp_c);  // 센서 값 − 센서에 보낸 오프셋
  TEST_ASSERT_EQUAL_FLOAT(15.0f, u.scd41_rh);
  // 모두 0이면 그대로 (기본)
  sensors::Readings z;
  z.co2_ppm = 612;
  z.rh = 42.25f;
  bridge::applyOffsets(&z, bridge::offsetsOf(cfg::Config()), nullptr);
  TEST_ASSERT_EQUAL_FLOAT(612, z.co2_ppm);
  TEST_ASSERT_EQUAL_FLOAT(42.25f, z.rh);
  TEST_ASSERT_TRUE(std::isnan(z.temp_c));
}

// 스냅샷까지: 대표 온습도·화면 값이 보정 값, 예열 중은 NAN 그대로
void test_offsets_reach_snapshot() {
  cfg::Config c;
  c.sht45_temp_offset_c = -1.0f;
  c.pm_offset_ugm3 = 2.0f;
  sensors::Readings r;
  r.state[sensors::kSht45] = sensors::State::Ok;
  r.state[sensors::kSen68] = sensors::State::Ok;
  r.temp_c = 24.0f;
  r.rh = 40.0f;
  r.pm25 = 5.0f;
  r.warm_until_ms[sensors::kWarmPm] = 10000;  // PM 예열 중
  bridge::applyOffsets(&r, bridge::offsetsOf(c), nullptr);
  ui::Snapshot s;
  bridge::fillSnapshot(r, &s);
  TEST_ASSERT_EQUAL_FLOAT(23.0f, s.temp_c);
  TEST_ASSERT_EQUAL_FLOAT(23.0f, s.sht45_temp_c);
  bridge::applyWarmup(r, &s, 5000);
  TEST_ASSERT_TRUE(std::isnan(s.pm25));
  bridge::applyWarmup(r, &s, 20000);
  ui::Snapshot s2;
  bridge::fillSnapshot(r, &s2);
  bridge::applyWarmup(r, &s2, 20000);
  TEST_ASSERT_EQUAL_FLOAT(7.0f, s2.pm25);
}

// CO 경고: 음의 오프셋이어도 보정 전 값으로 판정 (높은 쪽), 값 없음·예열은 NAN
void test_co_alert_uses_higher_value() {
  cfg::Config c;
  c.co_offset_ppm = -5.0f;
  sensors::Readings r;
  r.co_ppm = 12.0f;
  bridge::Uncorrected u;
  bridge::applyOffsets(&r, bridge::offsetsOf(c), &u);
  TEST_ASSERT_EQUAL_FLOAT(7.0f, r.co_ppm);
  TEST_ASSERT_EQUAL_FLOAT(12.0f, bridge::coAlertValue(r.co_ppm, u));
  TEST_ASSERT_TRUE(std::isnan(bridge::coAlertValue(NAN, u)));  // 예열·무시로 스냅샷 값이 없으면 경고 없음
  c.co_offset_ppm = 2.0f;
  sensors::Readings p;
  p.co_ppm = 12.0f;
  bridge::applyOffsets(&p, bridge::offsetsOf(c), &u);
  TEST_ASSERT_EQUAL_FLOAT(14.0f, bridge::coAlertValue(p.co_ppm, u));
  bridge::Uncorrected none;
  TEST_ASSERT_EQUAL_FLOAT(0.4f, bridge::coAlertValue(0.4f, none));  // 데모 값 (보정 전 없음)
}

// SEN68 VOC 기록용 (사용자 2026-12-25): 없으면 has_* false, 경과 초는 millis 차이
void test_fill_voc_debug() {
  sensors::Readings r;
  api::VocDebug v;
  bridge::fillVocDebug(r, 5000, &v);
  TEST_ASSERT_FALSE(v.has_raw);
  TEST_ASSERT_FALSE(v.has_state);
  r.sen68_raw_voc = 30123;
  r.sen68_raw_nox = 16456;
  r.sen68_raw_ms = 1000;
  r.sen68_voc_state[0] = 0xAB;
  r.sen68_voc_state_ms = 2000;
  bridge::fillVocDebug(r, 63500, &v);
  TEST_ASSERT_TRUE(v.has_raw);
  TEST_ASSERT_EQUAL_UINT16(30123, v.raw_voc);
  TEST_ASSERT_EQUAL_UINT16(16456, v.raw_nox);
  TEST_ASSERT_EQUAL_UINT32(62, v.raw_age_s);
  TEST_ASSERT_TRUE(v.has_state);
  TEST_ASSERT_EQUAL_HEX8(0xAB, v.state[0]);
  TEST_ASSERT_EQUAL_UINT32(61, v.state_age_s);
}

void test_values_states_and_raw_are_copied() {
  sensors::Readings r;
  r.pm25 = 5.1f;
  r.co2_ppm = 612;
  r.temp_c = 23.4f;
  r.state[sensors::kScd41] = sensors::State::Ok;
  r.state[sensors::kZe07] = sensors::State::Warmup;
  strcpy(r.scd41_variant, "SCD41");
  r.raw.sen68[1] = 51;
  r.raw.scd41[0] = 612;
  r.raw.ze07 = 4;
  r.raw.updated_ms[sensors::kScd41] = 1000;

  ui::Snapshot s;
  s.uptime_s = 77;
  bridge::fillSnapshot(r, &s);
  TEST_ASSERT_EQUAL_FLOAT(5.1f, s.pm25);
  TEST_ASSERT_EQUAL_FLOAT(612, s.co2_ppm);
  TEST_ASSERT_TRUE(std::isnan(s.co_ppm));
  TEST_ASSERT_EQUAL(ui::SensorState::Ok, s.sensors[ui::kScd41]);
  TEST_ASSERT_EQUAL(ui::SensorState::Warmup, s.sensors[ui::kZe07]);
  TEST_ASSERT_EQUAL(ui::SensorState::Missing, s.sensors[ui::kSen68]);
  TEST_ASSERT_EQUAL_STRING("SCD41", s.scd41_variant);
  // 원본을 지워도 스냅샷의 이름은 그대로 (main collect는 지역 복사본을 넘김, 0.4.1 2026-12-27)
  memset(r.scd41_variant, 0xFB, sizeof r.scd41_variant);
  TEST_ASSERT_EQUAL_STRING("SCD41", s.scd41_variant);
  TEST_ASSERT_EQUAL(51, s.raw_sen68[1]);
  TEST_ASSERT_EQUAL(612, s.raw_scd41[0]);
  TEST_ASSERT_EQUAL(4, s.raw_ze07);
  TEST_ASSERT_TRUE(s.raw_valid[ui::kScd41]);
  TEST_ASSERT_FALSE(s.raw_valid[ui::kSen68]);
  TEST_ASSERT_EQUAL(77, s.uptime_s);  // 센서 밖 값은 그대로
}

// --- 대표 온습도 (REQ-SEN-03) ---------------------------------------------------------------

namespace {
using sensors::State;
using ui::TempSource;

// 세 센서 모두 값이 있고 상태를 정해 줌
sensors::Readings climate(State sht, State sen, State scd) {
  sensors::Readings r;
  r.temp_c = 22.0f; r.rh = 40.0f;
  r.sen68_temp_c = 23.0f; r.sen68_rh = 41.0f;
  r.scd41_temp_c = 24.0f; r.scd41_rh = 42.0f;
  r.state[sensors::kSht45] = sht;
  r.state[sensors::kSen68] = sen;
  r.state[sensors::kScd41] = scd;
  return r;
}

void expectPick(const sensors::Readings& r, TempSource src, float t, float h) {
  const bridge::TempPick p = bridge::pickTemperature(r);
  TEST_ASSERT_EQUAL(static_cast<int>(src), static_cast<int>(p.source));
  if (std::isnan(t)) TEST_ASSERT_TRUE(std::isnan(p.temp_c));
  else TEST_ASSERT_EQUAL_FLOAT(t, p.temp_c);
  if (std::isnan(h)) TEST_ASSERT_TRUE(std::isnan(p.rh));
  else TEST_ASSERT_EQUAL_FLOAT(h, p.rh);
}
}  // namespace

void test_temp_prefers_sht45_when_ok_or_warming() {
  expectPick(climate(State::Ok, State::Ok, State::Ok), TempSource::Sht45, 22.0f, 40.0f);
  // 예열 중(첫 측정 전, 값 NAN)이어도 다른 센서로 넘기지 않음
  sensors::Readings r = climate(State::Warmup, State::Ok, State::Ok);
  r.temp_c = r.rh = NAN;
  expectPick(r, TempSource::Sht45, NAN, NAN);
}

void test_temp_falls_back_to_sen68_when_sht45_missing_or_error() {
  expectPick(climate(State::Missing, State::Ok, State::Ok), TempSource::Sen68, 23.0f, 41.0f);
  expectPick(climate(State::Error, State::Ok, State::Ok), TempSource::Sen68, 23.0f, 41.0f);
  // SEN68 예열 중(NOx·HCHO 대기, 세정)이라도 온습도 값이 있으면 씀
  expectPick(climate(State::Missing, State::Warmup, State::Ok), TempSource::Sen68, 23.0f, 41.0f);
}

void test_temp_falls_back_to_scd41_then_none() {
  expectPick(climate(State::Error, State::Error, State::Ok), TempSource::Scd41, 24.0f, 42.0f);  // SEN68 상태 오류(값 유지)도 건너뜀
  expectPick(climate(State::Missing, State::Missing, State::Warmup), TempSource::Scd41, 24.0f, 42.0f);
  // SEN68 값이 NAN이면 (온도나 습도 하나라도) SCD41
  sensors::Readings r = climate(State::Missing, State::Ok, State::Ok);
  r.sen68_rh = NAN;
  expectPick(r, TempSource::Scd41, 24.0f, 42.0f);
  r.scd41_temp_c = NAN;  // SCD41도 값 없음 → 없음
  expectPick(r, TempSource::None, NAN, NAN);
  expectPick(climate(State::Error, State::Missing, State::Error), TempSource::None, NAN, NAN);
  expectPick(sensors::Readings(), TempSource::None, NAN, NAN);  // 부팅 직후 모두 없음
}

void test_temp_returns_to_sht45_immediately() {
  sensors::Readings r = climate(State::Error, State::Ok, State::Ok);
  expectPick(r, TempSource::Sen68, 23.0f, 41.0f);
  r.state[sensors::kSht45] = State::Ok;  // 복구 → 다음 스냅샷에서 바로
  expectPick(r, TempSource::Sht45, 22.0f, 40.0f);
}

// 온습도 출처 고정 (메뉴 › 온습도 출처): 그 센서만, 없음·오류면 값 없음이고 출처는 그 센서
void test_temp_fixed_mode_uses_only_that_sensor() {
  sensors::Readings r = climate(State::Ok, State::Ok, State::Ok);
  bridge::TempPick p = bridge::pickTemperature(r, ui::kTempSen68);
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::Sen68), static_cast<int>(p.source));
  TEST_ASSERT_EQUAL_FLOAT(23.0f, p.temp_c);
  p = bridge::pickTemperature(r, ui::kTempScd41);
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::Scd41), static_cast<int>(p.source));
  TEST_ASSERT_EQUAL_FLOAT(42.0f, p.rh);
  p = bridge::pickTemperature(r, ui::kTempSht45);
  TEST_ASSERT_EQUAL_FLOAT(22.0f, p.temp_c);
  // 고정한 센서가 없음·오류 → NAN (다른 센서로 넘기지 않음)
  r.state[sensors::kSen68] = State::Error;  // SEN68 오류는 값이 남아 있어도 안 씀
  p = bridge::pickTemperature(r, ui::kTempSen68);
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::Sen68), static_cast<int>(p.source));
  TEST_ASSERT_TRUE(std::isnan(p.temp_c) && std::isnan(p.rh));
  r.state[sensors::kSht45] = State::Missing;
  p = bridge::pickTemperature(r, ui::kTempSht45);
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::Sht45), static_cast<int>(p.source));
  TEST_ASSERT_TRUE(std::isnan(p.temp_c));
  // 자동이면 같은 상태에서 SCD41로 넘어감
  p = bridge::pickTemperature(r, ui::kTempAuto);
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::Scd41), static_cast<int>(p.source));
  // 모르는 값(저장 오류)은 자동처럼
  p = bridge::pickTemperature(r, 7);
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::Scd41), static_cast<int>(p.source));
  // fillSnapshot에 모드 전달
  ui::Snapshot s;
  bridge::fillSnapshot(climate(State::Ok, State::Ok, State::Ok), &s, ui::kTempScd41);
  TEST_ASSERT_EQUAL_FLOAT(24.0f, s.temp_c);
  TEST_ASSERT_EQUAL_FLOAT(22.0f, s.sht45_temp_c);
}

// 센서 값 무시 (사용자 2026-12-27): 자동은 무시한 센서를 건너뜀, 고정한 센서가 무시면 값 없음 (없음·오류와 같은 규칙)
void test_temp_skips_ignored_sensors() {
  const sensors::Readings r = climate(State::Ok, State::Ok, State::Ok);
  bridge::TempPick p = bridge::pickTemperature(r, ui::kTempAuto, ui::kIgnoreSht45);
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::Sen68), static_cast<int>(p.source));
  p = bridge::pickTemperature(r, ui::kTempAuto, ui::kIgnoreSht45 | ui::kIgnoreSen68);
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::Scd41), static_cast<int>(p.source));
  TEST_ASSERT_EQUAL_FLOAT(24.0f, p.temp_c);
  p = bridge::pickTemperature(r, ui::kTempAuto, ui::kIgnoreAll);
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::None), static_cast<int>(p.source));
  TEST_ASSERT_TRUE(std::isnan(p.temp_c) && std::isnan(p.rh));
  p = bridge::pickTemperature(r, ui::kTempSen68, ui::kIgnoreSen68);
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::Sen68), static_cast<int>(p.source));
  TEST_ASSERT_TRUE(std::isnan(p.temp_c) && std::isnan(p.rh));
  // 가열 건조 안내: SHT45 없음 + SEN68 고정·무시 → "가용센서 없음."
  TEST_ASSERT_EQUAL_STRING("가용센서 없음.", ui::heatDryNote(ui::kTempSen68, p.source, false).line1);
  p = bridge::pickTemperature(r, ui::kTempAuto, ui::kIgnoreV5 | ui::kIgnoreV33);  // 전압 비트는 상관없음
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::Sht45), static_cast<int>(p.source));
}

// 값이 다 있는 스냅샷을 무시 마스크 64가지로: 무시한 것은 하나도 안 남고, 무시 안 한 것은 그대로
void test_apply_ignore_hides_every_value() {
  sensors::Readings r = climate(State::Ok, State::Error, State::Warmup);
  r.pm1 = r.pm25 = r.pm4 = r.pm10 = r.voc_index = r.nox_index = r.hcho_ppb = 500;
  r.co2_ppm = 9000;
  r.co_ppm = 99;
  for (int i = 0; i < sensors::kCount; ++i) r.raw.updated_ms[i] = 1000;
  for (uint16_t& v : r.raw.sen68) v = 7;
  for (uint16_t& v : r.raw.scd41) v = 7;
  for (uint16_t& v : r.raw.sht45) v = 7;
  r.raw.ze07 = 7;
  for (int m = 0; m <= ui::kIgnoreAll; ++m) {
    ui::Snapshot s;
    bridge::fillSnapshot(r, &s, ui::kTempAuto, static_cast<uint8_t>(m));
    s.v5 = s.v5_min = s.v5_max = 3.1f;  // 떠 있는 핀이 우연히 유효 범위 (경고 기준 밖)
    s.v3v3_sensor = s.v3v3_min = s.v3v3_max = 1.9f;
    s.v5_pin_mv = s.v3v3_pin_mv = 1550;
    s.voc_raw_mean = 30000;
    s.voc_raw_now = 30001;
    for (int w = 0; w < ui::kWarmCount; ++w) { s.warm_left_s[w] = 9; s.learning[w] = true; }
    bridge::applyIgnore(static_cast<uint8_t>(m), &s);
    TEST_ASSERT_EQUAL_HEX8(m, s.ignored);
    const bool sen = m & ui::kIgnoreSen68, scd = m & ui::kIgnoreScd41, sht = m & ui::kIgnoreSht45, ze = m & ui::kIgnoreZe07;
    const bool v5 = m & ui::kIgnoreV5, v33 = m & ui::kIgnoreV33;
    for (float v : {s.pm1, s.pm25, s.pm4, s.pm10, s.voc_index, s.nox_index, s.hcho_ppb, s.sen68_temp_c, s.sen68_rh, s.voc_raw_mean})
      TEST_ASSERT_EQUAL(sen, std::isnan(v));
    for (float v : {s.co2_ppm, s.scd41_temp_c, s.scd41_rh}) TEST_ASSERT_EQUAL(scd, std::isnan(v));
    for (float v : {s.sht45_temp_c, s.sht45_rh}) TEST_ASSERT_EQUAL(sht, std::isnan(v));
    TEST_ASSERT_EQUAL(ze, std::isnan(s.co_ppm));
    for (float v : {s.v5, s.v5_min, s.v5_max, s.v5_pin_mv}) TEST_ASSERT_EQUAL(v5, std::isnan(v));
    for (float v : {s.v3v3_sensor, s.v3v3_min, s.v3v3_max, s.v3v3_pin_mv}) TEST_ASSERT_EQUAL(v33, std::isnan(v));
    const bool off[ui::kSensorCount] = {sen, scd, sht, ze};
    for (int i = 0; i < ui::kSensorCount; ++i) {
      TEST_ASSERT_EQUAL(off[i], s.sensorIgnored(i));
      TEST_ASSERT_EQUAL(!off[i], s.raw_valid[i]);
    }
    TEST_ASSERT_EQUAL(sen ? 0 : 7, s.raw_sen68[0]);
    TEST_ASSERT_EQUAL(scd ? 0 : 7, s.raw_scd41[0]);
    TEST_ASSERT_EQUAL(sht ? 0 : 7, s.raw_sht45[0]);
    TEST_ASSERT_EQUAL(ze ? 0 : 7, s.raw_ze07);
    TEST_ASSERT_EQUAL(sen ? -1 : 30001, s.voc_raw_now);
    const bool warm_off[ui::kWarmCount] = {sen, sen, sen, sen, scd, ze};
    for (int w = 0; w < ui::kWarmCount; ++w) {
      TEST_ASSERT_EQUAL(warm_off[w] ? 0 : 9, s.warm_left_s[w]);
      TEST_ASSERT_EQUAL(!warm_off[w], s.learning[w]);
    }
    // 대표 온습도: SHT45, 무시면 (SEN68은 오류라) SCD41, 둘 다면 없음
    TEST_ASSERT_EQUAL(sht && scd, std::isnan(s.temp_c));
    // 그래프 기록·경고가 쓰는 값: 무시한 항목은 NAN이라 경고 없음 (전에 위험이었어도 풀림)
    ui::LevelTracker lv;
    lv.update(ui::kCo2, 9000, ui::defaultThreshold(ui::kCo2));
    lv.update(ui::kCo2, ui::itemValue(s, ui::kCo2), ui::defaultThreshold(ui::kCo2));
    TEST_ASSERT_EQUAL(scd ? ui::kLevelNormal : ui::kLevelDanger, lv.level(ui::kCo2));
    TEST_ASSERT_EQUAL(!v5, power::v5Low(s.v5));  // 상태바 전압 색
    TEST_ASSERT_EQUAL(!v33, power::v33OutOfRange(s.v3v3_sensor));
    // 센서 상태는 드라이버 그대로 (통신 점검용)
    TEST_ASSERT_EQUAL(static_cast<int>(ui::SensorState::Error), static_cast<int>(s.sensors[ui::kSen68]));
  }
}

void test_snapshot_gets_representative_and_per_sensor_climate() {
  sensors::Readings r = climate(State::Missing, State::Ok, State::Ok);
  r.temp_c = r.rh = NAN;  // SHT45 없음 → 드라이버가 NAN
  r.sen68_status = 0x00200010u;
  ui::Snapshot s;
  bridge::fillSnapshot(r, &s);
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::Sen68), static_cast<int>(s.temp_source));
  TEST_ASSERT_EQUAL_FLOAT(23.0f, s.temp_c);
  TEST_ASSERT_EQUAL_FLOAT(41.0f, s.rh);
  TEST_ASSERT_EQUAL_FLOAT(23.0f, ui::itemValue(s, ui::kTemp));  // 기록·경고·메인이 쓰는 값
  TEST_ASSERT_TRUE(std::isnan(s.sht45_temp_c));
  TEST_ASSERT_EQUAL_FLOAT(23.0f, s.sen68_temp_c);
  TEST_ASSERT_EQUAL_FLOAT(41.0f, s.sen68_rh);
  TEST_ASSERT_EQUAL_FLOAT(24.0f, s.scd41_temp_c);
  TEST_ASSERT_EQUAL_FLOAT(42.0f, s.scd41_rh);
  TEST_ASSERT_EQUAL_UINT32(0x00200010u, s.sen68_status);
  TEST_ASSERT_EQUAL_STRING("SEN68", ui::tempSourceLabel(s.temp_source));
  TEST_ASSERT_EQUAL_STRING("sen68", ui::tempSourceKey(s.temp_source));

  r.state[sensors::kSht45] = State::Ok;
  r.temp_c = 22.0f; r.rh = 40.0f;
  bridge::fillSnapshot(r, &s);
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::Sht45), static_cast<int>(s.temp_source));
  TEST_ASSERT_EQUAL_FLOAT(22.0f, s.sht45_temp_c);
  TEST_ASSERT_EQUAL_STRING("", ui::tempSourceLabel(s.temp_source));  // SHT45면 표시 없음
  TEST_ASSERT_EQUAL_STRING("sht45", ui::tempSourceKey(s.temp_source));
  TEST_ASSERT_NULL(ui::tempSourceKey(TempSource::None));
}

void test_frc_status_and_request_mapping() {
  TEST_ASSERT_EQUAL_STRING("none", bridge::frcStatusKey(sensors::FrcResult::None));
  TEST_ASSERT_EQUAL_STRING("running", bridge::frcStatusKey(sensors::FrcResult::Running));
  TEST_ASSERT_EQUAL_STRING("done", bridge::frcStatusKey(sensors::FrcResult::Done));
  TEST_ASSERT_EQUAL_STRING("failed", bridge::frcStatusKey(sensors::FrcResult::Failed));
  TEST_ASSERT_EQUAL(static_cast<int>(api::FrcStart::Accepted),
                    static_cast<int>(bridge::toFrcStart(sensors::FrcRequest::Accepted)));
  TEST_ASSERT_EQUAL(static_cast<int>(api::FrcStart::NotRunning),
                    static_cast<int>(bridge::toFrcStart(sensors::FrcRequest::NotRunning)));
  TEST_ASSERT_EQUAL(static_cast<int>(api::FrcStart::TooSoon),
                    static_cast<int>(bridge::toFrcStart(sensors::FrcRequest::TooSoon)));
  TEST_ASSERT_EQUAL(static_cast<int>(api::FrcStart::Busy),
                    static_cast<int>(bridge::toFrcStart(sensors::FrcRequest::Busy)));
  TEST_ASSERT_EQUAL(static_cast<int>(api::FrcStart::BadValue),
                    static_cast<int>(bridge::toFrcStart(sensors::FrcRequest::BadValue)));
}

// SHT45 가열 뒤 보류 (0.4.1): 자동이면 SEN68 → SCD41로, SHT45 고정이면 값 없음. 예열과 다름
void test_temp_sht45_hold_falls_back() {
  sensors::Readings r = climate(State::Ok, State::Ok, State::Ok);
  r.sht45_held = true;  // 드라이버는 값도 NAN으로 두지만, 값이 남아 있어도 쓰지 않음
  expectPick(r, TempSource::Sen68, 23.0f, 41.0f);
  r.state[sensors::kSen68] = State::Error;
  expectPick(r, TempSource::Scd41, 24.0f, 42.0f);
  r.state[sensors::kScd41] = State::Missing;
  expectPick(r, TempSource::None, NAN, NAN);
  r = climate(State::Ok, State::Ok, State::Ok);
  r.sht45_held = true;
  bridge::TempPick p = bridge::pickTemperature(r, ui::kTempSht45);  // 고정: 넘기지 않음
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::Sht45), static_cast<int>(p.source));
  TEST_ASSERT_TRUE(std::isnan(p.temp_c));
  TEST_ASSERT_TRUE(std::isnan(p.rh));
  p = bridge::pickTemperature(r, ui::kTempSen68);  // 다른 센서 고정엔 영향 없음
  TEST_ASSERT_EQUAL_FLOAT(23.0f, p.temp_c);
  r.sht45_held = false;  // 보류 끝 → 바로 SHT45
  expectPick(r, TempSource::Sht45, 22.0f, 40.0f);
  // 스냅샷: 대표 온습도는 대체 값, SHT45 칸은 값 없음, 상태는 오류 아님
  r.sht45_held = true;
  r.temp_c = r.rh = NAN;
  ui::Snapshot s;
  bridge::fillSnapshot(r, &s);
  TEST_ASSERT_EQUAL_FLOAT(23.0f, s.temp_c);
  TEST_ASSERT_EQUAL(static_cast<int>(TempSource::Sen68), static_cast<int>(s.temp_source));
  TEST_ASSERT_TRUE(std::isnan(s.sht45_temp_c));
  TEST_ASSERT_EQUAL(static_cast<int>(ui::SensorState::Ok), static_cast<int>(s.sensors[ui::kSht45]));
}

void test_fan_state_keys() {
  TEST_ASSERT_EQUAL_STRING("unknown", bridge::fanStateKey(sensors::FanState::Unknown));
  TEST_ASSERT_EQUAL_STRING("ok", bridge::fanStateKey(sensors::FanState::Ok));
  TEST_ASSERT_EQUAL_STRING("speed_warning", bridge::fanStateKey(sensors::FanState::SpeedWarn));
  TEST_ASSERT_EQUAL_STRING("stopped", bridge::fanStateKey(sensors::FanState::Stopped));
  TEST_ASSERT_EQUAL_STRING("cleaning", bridge::fanStateKey(sensors::FanState::Cleaning));
}

void test_info_filled_from_hub() {
  sensors::FakeI2c bus;  // 장치 없음 → 드라이버마다 NACK 통계가 쌓임
  sensors::HubConfig cfg;
  cfg.fan_clean_days = 14;
  cfg.fan_clean.since_s = 3600;
  cfg.fan_clean.last_epoch = 1704067200u;
  cfg.fan_clean.ever = true;
  sensors::SensorHub hub(bus, nullptr, cfg);
  uint32_t t = 0;
  hub.begin(t);
  for (; t < 5000; t += 10) hub.poll(t);

  api::InfoExtra x;
  x.tz_offset_min = -180;  // 허브가 안 건드리는 칸은 그대로
  x.hub_registered = true;
  bridge::fillInfoFromHub(hub, &x);
  TEST_ASSERT_EQUAL_STRING("none", x.frc_status);
  TEST_ASSERT_EQUAL(0, x.frc_correction_ppm);
  TEST_ASSERT_EQUAL(14, x.fan_clean.days);
  TEST_ASSERT_EQUAL_UINT32(1704067200u, x.fan_clean.last_epoch);
  TEST_ASSERT_EQUAL_UINT32(hub.fanClean().since_s, x.fan_clean.since_s);
  TEST_ASSERT_FALSE(x.fan_clean.running);
  TEST_ASSERT_EQUAL_STRING("unknown", x.fan_state);  // SEN68 없음
  const sensors::DriverStats* st[3] = {&hub.sen68().stats(), &hub.scd41().stats(), &hub.sht45().stats()};
  uint32_t nack = 0;
  for (int i = 0; i < 3; ++i) {
    TEST_ASSERT_EQUAL_UINT32(st[i]->ok, x.link[i].ok);
    TEST_ASSERT_EQUAL_UINT32(st[i]->nack, x.link[i].nack);
    TEST_ASSERT_EQUAL_UINT32(st[i]->crc, x.link[i].crc);
    TEST_ASSERT_EQUAL_UINT32(st[i]->timeout, x.link[i].timeout);
    TEST_ASSERT_EQUAL_UINT32(st[i]->restarts, x.link[i].restarts);
    nack += x.link[i].nack;
  }
  TEST_ASSERT_TRUE(nack > 0);  // 시험이 빈 값만 비교하지 않게
  TEST_ASSERT_EQUAL_UINT32(0, x.link[3].ok);  // ZE07 없음
  TEST_ASSERT_EQUAL_UINT32(0, x.link[3].nack);
  TEST_ASSERT_EQUAL_UINT32(hub.recoveries(), x.i2c_recoveries);
  TEST_ASSERT_EQUAL_UINT32(0, x.ze07_frames);
  TEST_ASSERT_EQUAL(-180, x.tz_offset_min);
  TEST_ASSERT_TRUE(x.hub_registered);
}

// 예열 (REQ-SEN-17, DEC-SEN-10): 예열 값은 NAN·남은 초, 학습은 값 유지, 없음·오류 센서는 그대로
void test_warmup_hides_values_and_marks_sensor() {
  sensors::Readings r;
  r.pm25 = 5.0f; r.hcho_ppb = 900; r.voc_index = 100; r.co2_ppm = 600; r.co_ppm = 3;
  r.state[sensors::kSen68] = sensors::State::Ok;
  r.state[sensors::kScd41] = sensors::State::Ok;
  r.state[sensors::kZe07] = sensors::State::Missing;
  const uint32_t now = 0xFFFFF000u;            // millis 넘침 직전
  r.warm_until_ms[sensors::kWarmHcho] = now + 150500;  // 넘침 지나 끝남
  r.learn_until_ms[sensors::kWarmVoc] = now + 3600000;
  r.warm_until_ms[sensors::kWarmCo2] = now - 10;       // 이미 끝남
  r.warm_until_ms[sensors::kWarmCo] = now + 60000;     // 센서 없음 → 무시
  ui::Snapshot s;
  bridge::fillSnapshot(r, &s);
  bridge::applyWarmup(r, &s, now);
  TEST_ASSERT_TRUE(std::isnan(s.hcho_ppb));
  TEST_ASSERT_EQUAL(151, s.warm_left_s[ui::kWarmHcho]);
  TEST_ASSERT_EQUAL_FLOAT(5.0f, s.pm25);
  TEST_ASSERT_EQUAL(ui::SensorState::Warmup, s.sensors[ui::kSen68]);
  TEST_ASSERT_EQUAL_FLOAT(100, s.voc_index);
  TEST_ASSERT_TRUE(s.learning[ui::kWarmVoc]);
  TEST_ASSERT_EQUAL_FLOAT(600, s.co2_ppm);
  TEST_ASSERT_EQUAL(0, s.warm_left_s[ui::kWarmCo2]);
  TEST_ASSERT_EQUAL(ui::SensorState::Ok, s.sensors[ui::kScd41]);
  TEST_ASSERT_EQUAL(0, s.warm_left_s[ui::kWarmCo]);
  TEST_ASSERT_EQUAL(ui::SensorState::Missing, s.sensors[ui::kZe07]);
  TEST_ASSERT_TRUE(ui::itemWarmLeft(s, ui::kHcho) == 151);
  TEST_ASSERT_TRUE(ui::itemLearning(s, ui::kVoc));
}

// 센서 값 화면 VOC 평균 (사용자 2026-12-25): 상태 없음·3분 넘음이면 NAN, 지금 원시값도 같은 기준
void test_apply_voc_mean() {
  sensors::Readings r;
  ui::Snapshot s;
  bridge::applyVocMean(r, &s, 10000);
  TEST_ASSERT_TRUE(isnan(s.voc_raw_mean));
  TEST_ASSERT_EQUAL(-1, s.voc_raw_now);
  const uint8_t st[8] = {0x27, 0x36, 0xf3, 0x9f, 0x00, 0x31, 0x01, 0xab};
  for (int i = 0; i < 8; ++i) r.sen68_voc_state[i] = st[i];
  r.sen68_voc_state_ms = 1000;
  r.sen68_raw_voc = 30043;
  r.sen68_raw_ms = 5000;
  bridge::applyVocMean(r, &s, 6000);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 30038.95f, s.voc_raw_mean);
  TEST_ASSERT_EQUAL(30043, s.voc_raw_now);
  bridge::applyVocMean(r, &s, 1000 + bridge::kVocMeanStaleMs);  // 딱 3분: 아직 보임
  TEST_ASSERT_FALSE(isnan(s.voc_raw_mean));
  bridge::applyVocMean(r, &s, 1001 + bridge::kVocMeanStaleMs);  // 3분 넘음: "--"
  TEST_ASSERT_TRUE(isnan(s.voc_raw_mean));
  TEST_ASSERT_EQUAL(30043, s.voc_raw_now);  // 원시값은 4초 전이라 그대로
  r.sen68_raw_voc = 0xFFFF;  // 센서가 값 없음
  bridge::applyVocMean(r, &s, 6000);
  TEST_ASSERT_EQUAL(-1, s.voc_raw_now);
}

// 주기 I2C 점검 → /api/info (사용자 2026-12-25)
void test_fill_i2c_scan_log() {
  sensors::I2cPatrol p;
  api::I2cScanLog l;
  bridge::fillI2cScanLog(p, 5000, &l);
  TEST_ASSERT_EQUAL_UINT32(0, l.runs);
  TEST_ASSERT_EQUAL_UINT32(0, l.age_s);
  p.runs = 2;
  p.last_ms = 61000;
  p.ack[2] = 2;
  p.nack[0] = 1;
  p.last_ack[2] = true;
  p.lines_known = true;
  p.scl_low = 1;
  p.deferred = 7;
  bridge::fillI2cScanLog(p, 75500, &l);
  TEST_ASSERT_EQUAL_UINT32(2, l.runs);
  TEST_ASSERT_EQUAL_UINT32(14, l.age_s);
  TEST_ASSERT_EQUAL_HEX8(0x44, l.addr[0]);
  TEST_ASSERT_EQUAL_HEX8(0x6B, l.addr[2]);
  TEST_ASSERT_EQUAL_UINT32(2, l.ack[2]);
  TEST_ASSERT_EQUAL_UINT32(1, l.nack[0]);
  TEST_ASSERT_TRUE(l.last_ack[2]);
  TEST_ASSERT_TRUE(l.lines_known);
  TEST_ASSERT_EQUAL_UINT32(1, l.scl_low);
  TEST_ASSERT_EQUAL_UINT32(7, l.deferred);
}

// GET /api/i2c_log 한 쪽: 처음부터·이어 읽기·놓침·기기 재시작·최대 개수
void test_fill_i2c_log_page() {
  static sensors::I2cEventLog log;
  log.clear();
  static api::I2cLogPage p;
  bridge::fillI2cLogPage(log, false, 0, 100, &p);
  TEST_ASSERT_EQUAL(0, p.n);
  TEST_ASSERT_EQUAL_UINT32(0, p.end);
  for (uint32_t i = 0; i < 600; ++i) log.add(i, sensors::I2cEv::Scan, 7, 0);
  log.add(700, sensors::I2cEv::Status, 0, sensors::packSen68Status(1ul << 21));
  bridge::fillI2cLogPage(log, false, 0, 800, &p);  // since 없음 → 남은 것 처음부터
  TEST_ASSERT_EQUAL_UINT32(601 - 512, p.first);
  TEST_ASSERT_EQUAL_UINT32(p.first, p.from);
  TEST_ASSERT_EQUAL(api::I2cLogPage::kMax, p.n);
  TEST_ASSERT_EQUAL_UINT32(0, p.lost);
  bridge::fillI2cLogPage(log, true, 10, 800, &p);  // 덮어써진 번호부터 → 놓친 개수
  TEST_ASSERT_EQUAL_UINT32(89 - 10, p.lost);
  TEST_ASSERT_EQUAL_UINT32(89, p.from);
  TEST_ASSERT_FALSE(p.restart);
  bridge::fillI2cLogPage(log, true, 600, 800, &p);  // 끝 한 개
  TEST_ASSERT_EQUAL(1, p.n);
  TEST_ASSERT_TRUE(p.ev[0].kind == api::I2cLogKind::Status);
  TEST_ASSERT_EQUAL_UINT32(1ul << 21, p.ev[0].data);
  bridge::fillI2cLogPage(log, true, 601, 800, &p);  // 새 사건 없음
  TEST_ASSERT_EQUAL(0, p.n);
  TEST_ASSERT_EQUAL_UINT32(601, p.from);
  bridge::fillI2cLogPage(log, true, 5000, 800, &p);  // 기기가 다시 켜짐
  TEST_ASSERT_TRUE(p.restart);
  TEST_ASSERT_EQUAL_UINT32(p.first, p.from);
}

// 가열 건조 안내 문구 여섯 경우 (사용자 2026-12-25): SHT45를 '없음'으로 놓은 pickTemperature 결과 → ui::heatDryNote
static ui::HeatNote heatNoteFor(sensors::State sen68, sensors::State scd41, uint8_t mode) {
  sensors::Readings r;
  r.temp_c = 23.0f;  // SHT45 값이 남아 있어도 쓰지 않음
  r.rh = 40.0f;
  r.sen68_temp_c = 24.0f;
  r.sen68_rh = 41.0f;
  r.scd41_temp_c = 25.0f;
  r.scd41_rh = 42.0f;
  r.state[sensors::kSht45] = sensors::State::Missing;
  r.state[sensors::kSen68] = sen68;
  r.state[sensors::kScd41] = scd41;
  const bridge::TempPick p = bridge::pickTemperature(r, mode);
  return ui::heatDryNote(mode, p.source, !isnan(p.temp_c) && !isnan(p.rh));
}

void test_heat_dry_note_follows_pick_temperature() {
  const sensors::State ok = sensors::State::Ok, no = sensors::State::Missing, err = sensors::State::Error;
  const char* const kNone = "5분 동안 온습도 표시 안됨.";
  const struct {
    sensors::State sen68, scd41;
    uint8_t mode;
    const char* l1;
    const char* l2;
  } cases[] = {
      {ok, ok, ui::kTempAuto, "온습도는 자동(SEN68) 값으로 표시", nullptr},
      {no, ok, ui::kTempAuto, "온습도는 자동(SCD41) 값으로 표시", nullptr},
      {err, ok, ui::kTempAuto, "온습도는 자동(SCD41) 값으로 표시", nullptr},
      {ok, ok, ui::kTempSen68, "온습도는 SEN68 값으로 표시", nullptr},
      {ok, ok, ui::kTempScd41, "온습도는 SCD41 값으로 표시", nullptr},
      {no, no, ui::kTempAuto, "가용센서 없음.", kNone},
      {no, ok, ui::kTempSen68, "가용센서 없음.", kNone},   // 고정이면 다른 센서로 넘기지 않음
      {ok, err, ui::kTempScd41, "가용센서 없음.", kNone},
      {ok, ok, ui::kTempSht45, kNone, nullptr},
      {no, no, ui::kTempSht45, kNone, nullptr},
  };
  for (const auto& c : cases) {
    const ui::HeatNote n = heatNoteFor(c.sen68, c.scd41, c.mode);
    TEST_ASSERT_EQUAL_STRING(c.l1, n.line1);
    if (c.l2 == nullptr) TEST_ASSERT_NULL(n.line2);
    else TEST_ASSERT_EQUAL_STRING(c.l2, n.line2);
    TEST_ASSERT_LESS_OR_EQUAL(236, ui::textWidthPx(n.line1, 14));  // 화면 폭 안
  }
}

// GET /api/voltage 쪽: since 이어 읽기, 덮어쓴 개수, 기기 재시작
void test_voltage_page() {
  static power::VoltageHistory h;
  static api::VoltagePage p;
  bridge::fillVoltagePage(h, false, 0, 50, &p);
  TEST_ASSERT_EQUAL(0, p.n);
  TEST_ASSERT_EQUAL_UINT32(0, p.end);
  for (int i = 0; i < 200; ++i)
    h.addSecond(1000u * (i + 1), {static_cast<uint16_t>(4600 + i), 4500, 4900}, power::VoltPoint());
  uint32_t next = 0, seen = 0;
  for (int k = 0; k < 3; ++k) {  // 처음부터 세 번이면 끝까지
    bridge::fillVoltagePage(h, k > 0, next, 200500, &p);
    TEST_ASSERT_EQUAL_UINT32(40, p.first);
    TEST_ASSERT_EQUAL_UINT32(0, p.lost);
    for (int i = 0; i < p.n; ++i, ++seen) {
      TEST_ASSERT_EQUAL_UINT32(1000u * (41 + seen), p.pt[i].ms);
      TEST_ASSERT_EQUAL(4640 + seen, p.pt[i].mv[0][0]);
      TEST_ASSERT_EQUAL(4500, p.pt[i].mv[0][1]);
      TEST_ASSERT_EQUAL(4900, p.pt[i].mv[0][2]);
      TEST_ASSERT_EQUAL(0, p.pt[i].mv[1][0]);
    }
    next = p.from + p.n;
  }
  TEST_ASSERT_EQUAL_UINT32(200, next);
  bridge::fillVoltagePage(h, true, 200, 0, &p);  // 새 점 없음
  TEST_ASSERT_EQUAL(0, p.n);
  TEST_ASSERT_FALSE(p.restart);
  bridge::fillVoltagePage(h, true, 10, 0, &p);
  TEST_ASSERT_EQUAL_UINT32(30, p.lost);
  bridge::fillVoltagePage(h, true, 201, 0, &p);
  TEST_ASSERT_TRUE(p.restart);
  TEST_ASSERT_EQUAL_UINT32(40, p.from);
}

// GET /api/voltage?raw=N: 응답 JSON의 next로 20초마다 이어 읽으면 빠짐·겹침 없이 잰 때까지 되살아남
void test_voltage_raw_page() {
  static power::VoltageRaw h;
  static api::VoltageRawPage p;
  static char buf[3072];
  uint32_t ms = 5000, next = 0, seen = 0, made = 0;
  static uint32_t when[3000];
  for (int poll = 0; poll < 12; ++poll) {
    for (int i = 0; i < 200; ++i) {
      ms += made % 90 == 89 ? 430 : 100;
      when[made++] = ms;
      h.add(ms, static_cast<uint16_t>(4000 + made % 900), 0);
    }
    for (bool more = true; more;) {
      bridge::fillVoltageRawPage(h, next, ms, &p);
      TEST_ASSERT_EQUAL_UINT32(0, p.lost);
      TEST_ASSERT_TRUE(api::buildVoltageRaw(p, buf, sizeof buf) > 0);
      JsonDocument d;
      TEST_ASSERT_TRUE(deserializeJson(d, buf) == DeserializationError::Ok);
      const size_t n = d["gap"].size();
      TEST_ASSERT_TRUE(n > 0 && n == d["v5"].size() && n == d["v33"].size());
      uint32_t t = d["ms0"].as<uint32_t>();
      for (size_t i = 0; i < n; ++i, ++seen) {
        if (i > 0) t += d["gap"][i].as<uint32_t>();
        TEST_ASSERT_EQUAL_UINT32(when[seen], t);
        TEST_ASSERT_EQUAL(4000 + (seen + 1) % 900, d["v5"][i].as<int>());
        TEST_ASSERT_TRUE(d["v33"][i].isNull());
      }
      next = d["next"].as<uint32_t>();
      more = d["more"].as<bool>();
    }
    TEST_ASSERT_EQUAL_UINT32(made, next);
  }
  TEST_ASSERT_EQUAL_UINT32(430, p.max_gap_ms);
  bridge::fillVoltageRawPage(h, next, ms, &p);  // 새 표본 없음
  TEST_ASSERT_EQUAL(0, p.n);
  TEST_ASSERT_TRUE(api::buildVoltageRaw(p, buf, sizeof buf) > 0);
  bridge::fillVoltageRawPage(h, 0, ms, &p);  // 덮어쓴 표본
  TEST_ASSERT_EQUAL_UINT32(made - power::VoltageRaw::kCap, p.lost);
  bridge::fillVoltageRawPage(h, made + 1, ms, &p);  // 재부팅
  TEST_ASSERT_TRUE(p.restart);
  TEST_ASSERT_EQUAL_UINT32(p.first, p.from);
  TEST_ASSERT_EQUAL_UINT32(0, p.lost);
}

void test_remote_view_names_and_left() {
  const uint32_t left[remote::kHoldCount] = {300, 0, 0, 40, 0, 7};
  const uint8_t mask = remote::holdBit(remote::kSen68Stop) | remote::holdBit(remote::kScreen) | remote::holdBit(remote::kWifiQuiet);
  const ui::RemoteView v = bridge::remoteViewOf(mask, left, false);
  TEST_ASSERT_EQUAL(3, v.n);
  TEST_ASSERT_EQUAL_STRING("SEN68 멈춤", v.item[0].name);
  TEST_ASSERT_EQUAL(300, v.item[0].left_s);
  TEST_ASSERT_EQUAL_STRING("화면 끔", v.item[1].name);
  TEST_ASSERT_EQUAL(40, v.item[1].left_s);
  TEST_ASSERT_EQUAL_STRING("Wi-Fi 멈춤", v.item[2].name);
  TEST_ASSERT_EQUAL_STRING("화면 켬", bridge::remoteViewOf(mask, left, true).item[1].name);
  TEST_ASSERT_EQUAL(0, bridge::remoteViewOf(0, left, true).n);
  for (int i = 0; i < remote::kHoldCount; ++i)
    TEST_ASSERT_TRUE(strcmp("?", bridge::remoteHoldLabel(static_cast<remote::Hold>(i), true)) != 0);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_fill_voc_debug);
  RUN_TEST(test_values_states_and_raw_are_copied);
  RUN_TEST(test_temp_prefers_sht45_when_ok_or_warming);
  RUN_TEST(test_temp_falls_back_to_sen68_when_sht45_missing_or_error);
  RUN_TEST(test_temp_falls_back_to_scd41_then_none);
  RUN_TEST(test_temp_returns_to_sht45_immediately);
  RUN_TEST(test_temp_fixed_mode_uses_only_that_sensor);
  RUN_TEST(test_temp_skips_ignored_sensors);
  RUN_TEST(test_apply_ignore_hides_every_value);
  RUN_TEST(test_temp_sht45_hold_falls_back);
  RUN_TEST(test_fan_state_keys);
  RUN_TEST(test_snapshot_gets_representative_and_per_sensor_climate);
  RUN_TEST(test_frc_status_and_request_mapping);
  RUN_TEST(test_info_filled_from_hub);
  RUN_TEST(test_warmup_hides_values_and_marks_sensor);
  RUN_TEST(test_apply_voc_mean);
  RUN_TEST(test_fill_i2c_scan_log);
  RUN_TEST(test_fill_i2c_log_page);
  RUN_TEST(test_voltage_page);
  RUN_TEST(test_voltage_raw_page);
  RUN_TEST(test_heat_dry_note_follows_pick_temperature);
  RUN_TEST(test_offset_view);
  RUN_TEST(test_remote_view_names_and_left);
  RUN_TEST(test_apply_offsets);
  RUN_TEST(test_offsets_reach_snapshot);
  RUN_TEST(test_co_alert_uses_higher_value);
  return UNITY_END();
}
