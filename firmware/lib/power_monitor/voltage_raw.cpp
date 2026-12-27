#include "voltage_raw.h"

namespace power {

bool SampleClock::due(uint32_t now_ms) {
  if (!started_) {
    started_ = true;
    next_ms_ = now_ms + period_;
    return true;
  }
  const int32_t late = static_cast<int32_t>(now_ms - next_ms_);
  if (late < 0) return false;
  next_ms_ = (late < static_cast<int32_t>(period_ / 2) ? next_ms_ : now_ms) + period_;
  return true;
}

void SampleClock::setPeriodMs(uint32_t ms, uint32_t now_ms) {
  if (ms == 0 || ms == period_) return;
  period_ = ms;
  if (started_ && static_cast<int32_t>(next_ms_ - (now_ms + ms)) > 0) next_ms_ = now_ms + ms;
}

void VoltageRaw::add(uint32_t ms, uint16_t v5_mv, uint16_t v33_mv) {
  uint32_t gap = end_ != 0 ? ms - last_ms_ : 0;
  if (gap > max_gap_) max_gap_ = gap;
  if (gap >= lateMsFor(sample_ms_)) ++late_;
  if (gap > 65535) {  // 시각을 못 되살림 → 앞 표본을 버림 (번호는 이어짐, 읽는 쪽에는 lost로 보임)
    base_ = end_;
    gap = 0;
  }
  Sample& s = s_[end_ % kCap];
  s.mv[0] = v5_mv;
  s.mv[1] = v33_mv;
  s.gap = static_cast<uint16_t>(gap);
  last_ms_ = ms;
  ++end_;
}

uint32_t VoltageRaw::msOf(uint32_t seq) const {
  uint32_t ms = last_ms_;
  for (uint32_t s = end_ - 1; s != seq && s != first(); --s) ms -= gapMs(s);
  return ms;
}

}  // namespace power
