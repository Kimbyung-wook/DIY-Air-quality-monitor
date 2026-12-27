// 장비 드라이버의 sensors::Readings → 화면·API용 ui::Snapshot (docs/dev-split.md §2)
// 하드웨어 무관, native 테스트: test/test_bridge
#pragma once

#include <stdio.h>
#include <string.h>

#include "readings.h"
#include "sensirion_data.h"
#include "snapshot.h"
#include "temp_select.h"

namespace bridge {

// 측정값·센서 상태·raw만 옮긴다 (Wi-Fi·전압·가동시간은 그대로 둠). temp_mode = 온습도 출처 설정 (ui::TempSourceMode),
// ignore_mask = 대표 온습도에서 건너뛸 센서 (다른 값은 맨 끝 applyIgnore가 가림)
inline void fillSnapshot(const sensors::Readings& r, ui::Snapshot* s, uint8_t temp_mode = ui::kTempAuto,
                         uint8_t ignore_mask = 0) {
  s->pm1 = r.pm1;
  s->pm25 = r.pm25;
  s->pm4 = r.pm4;
  s->pm10 = r.pm10;
  s->voc_index = r.voc_index;
  s->nox_index = r.nox_index;
  s->hcho_ppb = r.hcho_ppb;
  s->co2_ppm = r.co2_ppm;
  s->co_ppm = r.co_ppm;
  const TempPick t = pickTemperature(r, temp_mode, ignore_mask);  // 대표 온습도 (REQ-SEN-03: SHT45, 없음·오류면 SEN68 → SCD41)
  s->temp_c = t.temp_c;
  s->rh = t.rh;
  s->temp_source = t.source;
  s->sht45_temp_c = r.temp_c;
  s->sht45_rh = r.rh;
  s->sen68_temp_c = r.sen68_temp_c;
  s->sen68_rh = r.sen68_rh;
  s->scd41_temp_c = r.scd41_temp_c;
  s->scd41_rh = r.scd41_rh;
  s->sen68_status = r.sen68_status;
  for (int i = 0; i < ui::kSensorCount && i < sensors::kCount; ++i) {
    s->sensors[i] = static_cast<ui::SensorState>(r.state[i]);
    s->fault[i] = static_cast<ui::FaultKind>(r.fault[i]);
    static_assert(static_cast<int>(ui::FaultKind::BadData) == static_cast<int>(sensors::FailKind::BadData), "오류 원인 순서");
    s->raw_valid[i] = r.raw.updated_ms[i] != 0;
  }
  snprintf(s->scd41_variant, sizeof s->scd41_variant, "%s", r.scd41_variant);
  snprintf(s->sen68_product, sizeof s->sen68_product, "%s", r.sen68_product);
  memcpy(s->raw_sen68, r.raw.sen68, sizeof s->raw_sen68);
  memcpy(s->raw_scd41, r.raw.scd41, sizeof s->raw_scd41);
  memcpy(s->raw_sht45, r.raw.sht45, sizeof s->raw_sht45);
  s->raw_ze07 = r.raw.ze07;
}

// 예열 (REQ-SEN-17, DEC-SEN-10): 예열 중인 값은 NAN으로 (화면 "예열", API null, 기록·경고 없음),
// 남은 초·학습 중 표시를 채우고, 정상인 센서라도 값 하나가 예열 중이면 상태를 예열로 (API "warmup").
// fillSnapshot 뒤에 부름. 대표 온습도 고르기(pickTemperature)는 드라이버 상태 그대로 씀
inline void applyWarmup(const sensors::Readings& r, ui::Snapshot* s, uint32_t now_ms) {
  static const uint8_t kOwner[ui::kWarmCount] = {ui::kSen68, ui::kSen68, ui::kSen68, ui::kSen68, ui::kScd41, ui::kZe07};
  for (int w = 0; w < ui::kWarmCount; ++w) {
    const uint32_t until = r.warm_until_ms[w], learn = r.learn_until_ms[w];
    const int32_t left_ms = until ? static_cast<int32_t>(until - now_ms) : 0;
    const bool warm = left_ms > 0;
    const uint32_t left_s = warm ? (static_cast<uint32_t>(left_ms) + 999) / 1000 : 0;
    s->warm_left_s[w] = static_cast<uint16_t>(left_s > 65535 ? 65535 : left_s);
    s->learning[w] = !warm && learn != 0 && static_cast<int32_t>(learn - now_ms) > 0;
    ui::SensorState& st = s->sensors[kOwner[w]];
    if (!warm) continue;
    if (st == ui::SensorState::Missing || st == ui::SensorState::Error) {
      s->warm_left_s[w] = 0;  // 없음·오류가 먼저 (값은 드라이버가 이미 NAN 또는 마지막 값)
      continue;
    }
    st = ui::SensorState::Warmup;
    switch (w) {
      case ui::kWarmPm: s->pm1 = s->pm25 = s->pm4 = s->pm10 = NAN; break;
      case ui::kWarmVoc: s->voc_index = NAN; break;
      case ui::kWarmNox: s->nox_index = NAN; break;
      case ui::kWarmHcho: s->hcho_ppb = NAN; break;
      case ui::kWarmCo2: s->co2_ppm = NAN; break;
      case ui::kWarmCo: s->co_ppm = NAN; break;
      default: break;
    }
  }
}

// 두 쪽 enum·배열이 같은 배치여야 static_cast·memcpy가 맞다 (어긋나면 컴파일 오류)
static_assert(static_cast<int>(sensors::State::Missing) == static_cast<int>(ui::SensorState::Missing) &&
                  static_cast<int>(sensors::State::Warmup) == static_cast<int>(ui::SensorState::Warmup) &&
                  static_cast<int>(sensors::State::Ok) == static_cast<int>(ui::SensorState::Ok) &&
                  static_cast<int>(sensors::State::Error) == static_cast<int>(ui::SensorState::Error),
              "상태 순서");
static_assert(sizeof(sensors::State) == sizeof(ui::SensorState), "상태 크기");
static_assert(static_cast<int>(sensors::kSen68) == static_cast<int>(ui::kSen68) &&
                  static_cast<int>(sensors::kScd41) == static_cast<int>(ui::kScd41) &&
                  static_cast<int>(sensors::kSht45) == static_cast<int>(ui::kSht45) &&
                  static_cast<int>(sensors::kZe07) == static_cast<int>(ui::kZe07),
              "센서 순서");
static_assert(static_cast<int>(sensors::kCount) == static_cast<int>(ui::kSensorCount), "센서 개수");
static_assert(static_cast<int>(sensors::kWarmPm) == static_cast<int>(ui::kWarmPm) &&
                  static_cast<int>(sensors::kWarmCo2) == static_cast<int>(ui::kWarmCo2) &&
                  static_cast<int>(sensors::kWarmCo) == static_cast<int>(ui::kWarmCo) &&
                  static_cast<int>(sensors::kWarmCount) == static_cast<int>(ui::kWarmCount),
              "예열 순서");
static_assert(sizeof(sensors::Raw::sen68) == sizeof(ui::Snapshot::raw_sen68) &&
                  sizeof(sensors::Raw::scd41) == sizeof(ui::Snapshot::raw_scd41) &&
                  sizeof(sensors::Raw::sht45) == sizeof(ui::Snapshot::raw_sht45) &&
                  sizeof(sensors::Raw::ze07) == sizeof(ui::Snapshot::raw_ze07),
              "raw 배치 (memcpy 크기)");

// SEN68 VOC 원시값 이동평균 (센서 값 화면, 사용자 2026-12-25): 60초마다 읽는 VOC 알고리즘 상태에서 풂
// (sensirion_data::vocStateMean, 형식은 추정). 못 읽었거나 kVocMeanStaleMs 넘게 갱신이 없으면 NAN·-1
constexpr uint32_t kVocMeanStaleMs = 180000;
inline void applyVocMean(const sensors::Readings& r, ui::Snapshot* s, uint32_t now_ms) {
  s->voc_raw_mean = NAN;
  s->voc_raw_now = -1;
  float m = 0;
  if (r.sen68_voc_state_ms != 0 && now_ms - r.sen68_voc_state_ms <= kVocMeanStaleMs &&
      sensirion_data::vocStateMean(r.sen68_voc_state, &m, nullptr))
    s->voc_raw_mean = m;
  if (r.sen68_raw_ms != 0 && now_ms - r.sen68_raw_ms <= kVocMeanStaleMs && r.sen68_raw_voc != 0xFFFF)
    s->voc_raw_now = r.sen68_raw_voc;
}

// 센서 값 무시 (사용자 2026-12-27): 스냅샷을 다 채운 뒤 맨 끝에 부름 (예열·VOC 평균·전압까지 가림).
// 화면·경고·그래프 기록·API가 모두 이 스냅샷만 보므로 여기 한 곳에서 막음. 센서 상태는 그대로 두고 s->ignored로 표시
inline void applyIgnore(uint8_t mask, ui::Snapshot* s) {
  s->ignored = mask & ui::kIgnoreAll;
  for (int i = 0; i < ui::kSensorCount; ++i)
    if (s->sensorIgnored(i)) s->raw_valid[i] = false;  // 센서 값 화면 raw 열 "--"
  auto unwarm = [s](int w) {
    s->warm_left_s[w] = 0;
    s->learning[w] = false;
  };
  if (mask & ui::kIgnoreSen68) {
    s->pm1 = s->pm25 = s->pm4 = s->pm10 = s->voc_index = s->nox_index = s->hcho_ppb = NAN;
    s->sen68_temp_c = s->sen68_rh = s->voc_raw_mean = NAN;
    s->voc_raw_now = -1;
    memset(s->raw_sen68, 0, sizeof s->raw_sen68);
    for (int w : {ui::kWarmPm, ui::kWarmVoc, ui::kWarmNox, ui::kWarmHcho}) unwarm(w);
  }
  if (mask & ui::kIgnoreScd41) {
    s->co2_ppm = s->scd41_temp_c = s->scd41_rh = NAN;
    memset(s->raw_scd41, 0, sizeof s->raw_scd41);
    unwarm(ui::kWarmCo2);
  }
  if (mask & ui::kIgnoreSht45) {
    s->sht45_temp_c = s->sht45_rh = NAN;
    memset(s->raw_sht45, 0, sizeof s->raw_sht45);
  }
  if (mask & ui::kIgnoreZe07) {
    s->co_ppm = NAN;
    s->raw_ze07 = 0;
    unwarm(ui::kWarmCo);
  }
  if (mask & ui::kIgnoreV5) s->v5 = s->v5_min = s->v5_max = s->v5_pin_mv = NAN;
  if (mask & ui::kIgnoreV33) s->v3v3_sensor = s->v3v3_min = s->v3v3_max = s->v3v3_pin_mv = NAN;
}

}  // namespace bridge
