// 센서 보정 오프셋 (0.4.2 사용자 2026-12-27 "센서 별 오프셋 보정 기능", 일반 메뉴 '보정'에서 편집).
// 하드웨어 무관, native 테스트: test/test_bridge
//
// 한 곳에서만 더한다: main collect()가 hub().readings() 사본에 applyOffsets → fillSnapshot.
// 스냅샷 하나를 화면·API·그래프·허브·경고가 같이 쓰므로 모두 같은 보정 값 (센서 드라이버·hub().readings()는 보정 전 그대로).
//   - NAN(값 없음)은 그대로. 농도(PM·HCHO·CO2·CO)는 0 아래로, 습도는 0 아래·100 위로 안 나감. 온도는 자르지 않음
//   - SEN68 온도는 더하지 않음: sen68_temp_offset_c를 센서에 명령으로 보냄 (Sen68Driver::setTempOffset, 이중 적용 금지)
//   - VOC·NOx 지수는 오프셋 없음
//   - 보정 전 값은 Uncorrected로 따로 (메뉴 '센서 값 → 보정 값' 표시용). SEN68 온도 보정 전 = 센서 값 − 센서에 보낸 오프셋
//     (SEN68은 오프셋을 넣은 온도로 습도도 다시 계산하므로 SEN68 습도의 '보정 전'은 센서 오프셋 뒤의 값)
// CO 경고 (안전): 음의 오프셋이 CO 경고를 늦추지 않게 경고 판정은 보정 전·후 중 높은 값 (coAlertValue)
#pragma once

#include <math.h>

#include "config.h"
#include "readings.h"

namespace bridge {

struct Offsets {
  float sht45_temp_c = 0, scd41_temp_c = 0;
  float sht45_rh = 0, sen68_rh = 0, scd41_rh = 0;
  float co2_ppm = 0, pm_ugm3 = 0, hcho_ppb = 0, co_ppm = 0;
  float sen68_sensor_temp_c = 0;  // SEN68이 이미 넣은 오프셋 (보정 전 값 계산에만)
};

inline Offsets offsetsOf(const cfg::Config& c) {
  Offsets o;
  o.sht45_temp_c = c.sht45_temp_offset_c;
  o.scd41_temp_c = c.scd41_temp_offset_c;
  o.sht45_rh = c.sht45_rh_offset;
  o.sen68_rh = c.sen68_rh_offset;
  o.scd41_rh = c.scd41_rh_offset;
  o.co2_ppm = static_cast<float>(c.co2_offset_ppm);
  o.pm_ugm3 = c.pm_offset_ugm3;
  o.hcho_ppb = static_cast<float>(c.hcho_offset_ppb);
  o.co_ppm = c.co_offset_ppm;
  o.sen68_sensor_temp_c = c.sen68_temp_offset_c;
  return o;
}

// 보정 전 값 (센서가 준 값, NAN = 없음). 이름은 sensors::Readings·ui::Snapshot과 같음 (sht45_* = Readings temp_c·rh)
struct Uncorrected {
  float pm1 = NAN, pm25 = NAN, pm4 = NAN, pm10 = NAN;
  float hcho_ppb = NAN, co2_ppm = NAN, co_ppm = NAN;
  float sht45_temp_c = NAN, sht45_rh = NAN;
  float sen68_temp_c = NAN, sen68_rh = NAN;
  float scd41_temp_c = NAN, scd41_rh = NAN;
  float v5 = NAN, v3v3_sensor = NAN;  // 전압 보정 전 (power::Channel::rawValue, main이 채움)
};

inline float addConc(float v, float off) {  // 농도: 0 아래로 안 나감
  if (isnan(v)) return v;
  const float x = v + off;
  return x < 0 ? 0.0f : x;
}
inline float addRh(float v, float off) {  // 습도: 0~100
  if (isnan(v)) return v;
  const float x = v + off;
  return x < 0 ? 0.0f : x > 100.0f ? 100.0f : x;
}
inline float addTemp(float v, float off) { return isnan(v) ? v : v + off; }

// r의 값에 오프셋을 더하고, 더하기 전 값을 *before에 (nullptr이면 생략)
inline void applyOffsets(sensors::Readings* r, const Offsets& o, Uncorrected* before) {
  if (before != nullptr) {
    before->pm1 = r->pm1;
    before->pm25 = r->pm25;
    before->pm4 = r->pm4;
    before->pm10 = r->pm10;
    before->hcho_ppb = r->hcho_ppb;
    before->co2_ppm = r->co2_ppm;
    before->co_ppm = r->co_ppm;
    before->sht45_temp_c = r->temp_c;
    before->sht45_rh = r->rh;
    before->sen68_temp_c = isnan(r->sen68_temp_c) ? NAN : r->sen68_temp_c - o.sen68_sensor_temp_c;
    before->sen68_rh = r->sen68_rh;
    before->scd41_temp_c = r->scd41_temp_c;
    before->scd41_rh = r->scd41_rh;
  }
  r->pm1 = addConc(r->pm1, o.pm_ugm3);
  r->pm25 = addConc(r->pm25, o.pm_ugm3);
  r->pm4 = addConc(r->pm4, o.pm_ugm3);
  r->pm10 = addConc(r->pm10, o.pm_ugm3);
  r->hcho_ppb = addConc(r->hcho_ppb, o.hcho_ppb);
  r->co2_ppm = addConc(r->co2_ppm, o.co2_ppm);
  r->co_ppm = addConc(r->co_ppm, o.co_ppm);
  r->temp_c = addTemp(r->temp_c, o.sht45_temp_c);
  r->rh = addRh(r->rh, o.sht45_rh);
  r->sen68_rh = addRh(r->sen68_rh, o.sen68_rh);  // SEN68 온도는 센서가 이미 (더하지 않음)
  r->scd41_temp_c = addTemp(r->scd41_temp_c, o.scd41_temp_c);
  r->scd41_rh = addRh(r->scd41_rh, o.scd41_rh);
}

// CO 경고 판정 값: 스냅샷 값(보정, 예열·무시면 NAN)이 있으면 보정 전·후 중 높은 값. 없으면 NAN (경고 없음)
inline float coAlertValue(float shown_co, const Uncorrected& before) {
  if (isnan(shown_co)) return shown_co;
  return !isnan(before.co_ppm) && before.co_ppm > shown_co ? before.co_ppm : shown_co;
}

}  // namespace bridge
