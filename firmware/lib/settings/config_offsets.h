// 보정 오프셋: 저장 설정(cfg::Config 필드) ↔ 보정 화면(ui::Offsets, ui::OffsetItem 순서). native 시험: test/test_menu
#pragma once

#include <math.h>

#include "config.h"
#include "offset_items.h"

namespace cfg {

inline ui::Offsets offsetsOf(const Config& c) {
  ui::Offsets o;
  const float v[ui::kOffsetItems] = {
      static_cast<float>(c.v5_offset_mv), static_cast<float>(c.v33_offset_mv),
      c.sht45_temp_offset_c, c.sht45_rh_offset,
      c.pm_offset_ugm3, c.sen68_temp_offset_c, c.sen68_rh_offset, static_cast<float>(c.hcho_offset_ppb),
      static_cast<float>(c.co2_offset_ppm), c.scd41_temp_offset_c, c.scd41_rh_offset,
      c.co_offset_ppm};
  for (int i = 0; i < ui::kOffsetItems; ++i) o.v[i] = v[i];
  return o;
}

inline void setOffsets(Config& c, const ui::Offsets& o) {
  const auto f = [&o](ui::OffsetItem i) { return o.v[static_cast<int>(i)]; };
  const auto n = [&f](ui::OffsetItem i) { return static_cast<int>(lroundf(f(i))); };
  c.v5_offset_mv = n(ui::OffsetItem::V5);
  c.v33_offset_mv = n(ui::OffsetItem::V33);
  c.sht45_temp_offset_c = f(ui::OffsetItem::Sht45Temp);
  c.sht45_rh_offset = f(ui::OffsetItem::Sht45Rh);
  c.pm_offset_ugm3 = f(ui::OffsetItem::Pm);
  c.sen68_temp_offset_c = f(ui::OffsetItem::Sen68Temp);
  c.sen68_rh_offset = f(ui::OffsetItem::Sen68Rh);
  c.hcho_offset_ppb = n(ui::OffsetItem::Hcho);
  c.co2_offset_ppm = n(ui::OffsetItem::Co2);
  c.scd41_temp_offset_c = f(ui::OffsetItem::Scd41Temp);
  c.scd41_rh_offset = f(ui::OffsetItem::Scd41Rh);
  c.co_offset_ppm = f(ui::OffsetItem::Co);
}

}  // namespace cfg
