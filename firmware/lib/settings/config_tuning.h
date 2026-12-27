// 측정 설정·화면 칩: 저장 설정(cfg::Config 필드) ↔ 화면(ui::Tuning·ui::PanelChoice). native 시험: test/test_menu
#pragma once

#include "config.h"
#include "tuning.h"

namespace cfg {

// 화면의 기본값·번호가 저장 쪽과 같은지 (고를 값 목록은 시험에서)
static_assert(kTftAuto == 0 && kTftIli9341 == 1 && kTftSt7789 == 2 && kTftInvertOff == 1 && kTftInvertOn == 2, "ui::PanelChoice 번호");
static_assert(ui::kV5LowRange.min == kV5LowRange.min && ui::kV5LowRange.max == kV5LowRange.max &&
              ui::kV33LowRange.min == kV33LowRange.min && ui::kV33LowRange.max == kV33LowRange.max &&
              ui::kV33HighRange.min == kV33HighRange.min && ui::kV33HighRange.max == kV33HighRange.max, "전압 경고 범위");

inline ui::Tuning tuningOf(const Config& c) {
  ui::Tuning t;
  t.scd41_recover = c.scd41_recover;
  t.sht45_period_s = c.sht45_period_s;
  t.volt_sample_ms = c.volt_sample_ms;
  t.i2c_patrol_s = c.i2c_patrol_s;
  t.i2c_patrol_fast_ms = c.i2c_patrol_fast_ms;
  t.v5_low_mv = c.v5_low_mv;
  t.v33_low_mv = c.v33_low_mv;
  t.v33_high_mv = c.v33_high_mv;
  return t;
}

inline void setTuning(Config& c, const ui::Tuning& t) {
  c.scd41_recover = t.scd41_recover;
  c.sht45_period_s = t.sht45_period_s;
  c.volt_sample_ms = t.volt_sample_ms;
  c.i2c_patrol_s = t.i2c_patrol_s;
  c.i2c_patrol_fast_ms = t.i2c_patrol_fast_ms;
  c.v5_low_mv = t.v5_low_mv;
  c.v33_low_mv = t.v33_low_mv;
  c.v33_high_mv = t.v33_high_mv;
}

inline ui::PanelChoice panelOf(const Config& c) {
  return ui::PanelChoice(static_cast<uint8_t>(c.tft_panel), static_cast<uint8_t>(c.tft_invert));
}

}  // namespace cfg
