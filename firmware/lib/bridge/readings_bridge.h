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

static_assert(static_cast<int>(sensors::State::Error) == static_cast<int>(ui::SensorState::Error), "상태 순서");
static_assert(static_cast<int>(sensors::kScd41) == static_cast<int>(ui::kScd41) &&
                  static_cast<int>(sensors::kZe07) == static_cast<int>(ui::kZe07),
              "센서 순서");

}  // namespace bridge
