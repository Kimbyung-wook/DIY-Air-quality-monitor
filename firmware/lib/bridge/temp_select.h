// 대표 온습도 고르기 (REQ-SEN-03). 하드웨어 무관, native 테스트: test/test_bridge
//   1. SHT45가 있으면 (정상·예열 중) SHT45. 예열 중이라 값이 아직 없어도 다른 센서로 넘기지 않음
//   2. SHT45가 없음·오류면 SEN68 (상태 정상·예열 중이고 온도·습도 둘 다 있을 때). 온도 오프셋은 센서 안에서 적용됨
//   3. 그것도 못 쓰면 SCD41 (같은 조건)
//   4. 셋 다 못 쓰면 없음 (NAN)
// 센서 값 무시 (ui::Settings::ignore_mask, 사용자 2026-12-27): 무시한 센서는 '없음'과 같게 봄 (자동이면 건너뜀, 고정이면 값 없음).
// SHT45가 다시 정상이 되면 다음 스냅샷(1초)에서 바로 SHT45로 돌아온다 (따로 기다리지 않음).
// 위는 '자동'(기본). 메뉴 › 온습도 출처에서 센서를 고정하면 그 센서만: 없음·오류면 값 없음(NAN), 출처는 그 센서.
// SHT45 가열 뒤 5분 보류 (Readings::sht45_held, 메뉴 › 센서 기능): SHT45를 못 쓰는 것으로 봄 → 자동이면 SEN68 → SCD41,
// SHT45 고정이면 값 없음. 예열(1번의 '넘기지 않음')과 다름. 보류가 끝나면 다음 스냅샷에서 SHT45로 돌아옴
#pragma once

#include <math.h>

#include "readings.h"
#include "settings_model.h"  // ui::TempSourceMode
#include "snapshot.h"

namespace bridge {

struct TempPick {
  float temp_c = NAN, rh = NAN;
  ui::TempSource source = ui::TempSource::None;
};

inline bool tempStateUsable(sensors::State st) { return st == sensors::State::Ok || st == sensors::State::Warmup; }

inline TempPick pickTemperature(const sensors::Readings& r, uint8_t mode = ui::kTempAuto, uint8_t ignore_mask = 0) {
  TempPick p;
  auto usable = [&r, ignore_mask](sensors::Id id) {
    return ((ignore_mask >> id) & 1u) == 0 && tempStateUsable(r.state[id]) && !(id == sensors::kSht45 && r.sht45_held);
  };
  if (mode != ui::kTempAuto && ui::tempModeValid(mode)) {  // 고정
    static const sensors::Id kId[] = {sensors::kSht45, sensors::kSht45, sensors::kSen68, sensors::kScd41};
    static const ui::TempSource kSrc[] = {ui::TempSource::Sht45, ui::TempSource::Sht45, ui::TempSource::Sen68,
                                          ui::TempSource::Scd41};
    p.source = kSrc[mode];
    if (usable(kId[mode])) {
      p.temp_c = mode == ui::kTempSht45 ? r.temp_c : mode == ui::kTempSen68 ? r.sen68_temp_c : r.scd41_temp_c;
      p.rh = mode == ui::kTempSht45 ? r.rh : mode == ui::kTempSen68 ? r.sen68_rh : r.scd41_rh;
    }
    return p;
  }
  if (usable(sensors::kSht45)) {
    p.temp_c = r.temp_c;
    p.rh = r.rh;
    p.source = ui::TempSource::Sht45;
    return p;
  }
  struct Cand {
    sensors::Id id;
    float t, h;
    ui::TempSource src;
  };
  const Cand cands[] = {{sensors::kSen68, r.sen68_temp_c, r.sen68_rh, ui::TempSource::Sen68},
                        {sensors::kScd41, r.scd41_temp_c, r.scd41_rh, ui::TempSource::Scd41}};
  for (const Cand& c : cands) {
    if (!usable(c.id) || isnan(c.t) || isnan(c.h)) continue;
    p.temp_c = c.t;
    p.rh = c.h;
    p.source = c.src;
    return p;
  }
  return p;
}

}  // namespace bridge
