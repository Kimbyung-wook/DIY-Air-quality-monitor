// 장비 드라이버의 sensors::Readings → 화면·API용 ui::Snapshot (docs/dev-split.md §2)
// 하드웨어 무관, native 테스트: test/test_bridge
#pragma once

#include <string.h>

#include "readings.h"
#include "snapshot.h"

namespace bridge {

// 측정값·센서 상태·raw만 옮긴다 (Wi-Fi·전압·가동시간은 그대로 둠)
inline void fillSnapshot(const sensors::Readings& r, ui::Snapshot* s) {
  s->pm1 = r.pm1;
  s->pm25 = r.pm25;
  s->pm4 = r.pm4;
  s->pm10 = r.pm10;
  s->voc_index = r.voc_index;
  s->nox_index = r.nox_index;
  s->hcho_ppb = r.hcho_ppb;
  s->co2_ppm = r.co2_ppm;
  s->co_ppm = r.co_ppm;
  s->temp_c = r.temp_c;
  s->rh = r.rh;
  for (int i = 0; i < ui::kSensorCount && i < sensors::kCount; ++i) {
    s->sensors[i] = static_cast<ui::SensorState>(r.state[i]);
    s->raw_valid[i] = r.raw.updated_ms[i] != 0;
  }
  s->scd41_variant = r.scd41_variant;
  s->sen68_product = r.sen68_product;
  memcpy(s->raw_sen68, r.raw.sen68, sizeof s->raw_sen68);
  memcpy(s->raw_scd41, r.raw.scd41, sizeof s->raw_scd41);
  memcpy(s->raw_sht45, r.raw.sht45, sizeof s->raw_sht45);
  s->raw_ze07 = r.raw.ze07;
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
static_assert(sizeof(sensors::Raw::sen68) == sizeof(ui::Snapshot::raw_sen68) &&
                  sizeof(sensors::Raw::scd41) == sizeof(ui::Snapshot::raw_scd41) &&
                  sizeof(sensors::Raw::sht45) == sizeof(ui::Snapshot::raw_sht45) &&
                  sizeof(sensors::Raw::ze07) == sizeof(ui::Snapshot::raw_ze07),
              "raw 배치 (memcpy 크기)");

}  // namespace bridge
