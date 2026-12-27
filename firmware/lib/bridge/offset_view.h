// 보정 편집 화면의 "센서 값" (ui::OffsetItem 순서, NAN = "--"). native 시험: test/test_bridge
// 없음·오류인 센서와 예열 중인 값은 다른 화면처럼 숨김. '센서 값 무시'는 숨기지 않음 (전압은 기본이 무시인데 보면서 맞춰야 함)
#pragma once

#include <math.h>

#include "offset_bridge.h"
#include "offset_items.h"
#include "snapshot.h"

namespace bridge {

inline void offsetRawView(const Uncorrected& u, const ui::Snapshot& s, float out[ui::kOffsetItems]) {
  const auto ok = [&s](int sensor, int warm) {
    const ui::SensorState st = s.sensors[sensor];
    return st != ui::SensorState::Missing && st != ui::SensorState::Error && (warm < 0 || s.warm_left_s[warm] == 0);
  };
  const auto put = [out](ui::OffsetItem i, float v, bool show) { out[static_cast<int>(i)] = show ? v : NAN; };
  using I = ui::OffsetItem;
  put(I::V5, u.v5, true);
  put(I::V33, u.v3v3_sensor, true);
  put(I::Sht45Temp, u.sht45_temp_c, ok(ui::kSht45, -1));
  put(I::Sht45Rh, u.sht45_rh, ok(ui::kSht45, -1));
  put(I::Pm, u.pm25, ok(ui::kSen68, ui::kWarmPm));
  put(I::Sen68Temp, u.sen68_temp_c, ok(ui::kSen68, -1));
  put(I::Sen68Rh, u.sen68_rh, ok(ui::kSen68, -1));
  put(I::Hcho, u.hcho_ppb, ok(ui::kSen68, ui::kWarmHcho));
  put(I::Co2, u.co2_ppm, ok(ui::kScd41, ui::kWarmCo2));
  put(I::Scd41Temp, u.scd41_temp_c, ok(ui::kScd41, -1));
  put(I::Scd41Rh, u.scd41_rh, ok(ui::kScd41, -1));
  put(I::Co, u.co_ppm, ok(ui::kZe07, ui::kWarmCo));
}

}  // namespace bridge
