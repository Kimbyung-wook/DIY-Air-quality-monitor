#include "power_monitor.h"

namespace power {

namespace {
Limits g_limits;
}  // namespace

void setLimits(int v5_low_mv, int v33_low_mv, int v33_high_mv) {
  if (v33_low_mv >= v33_high_mv || v5_low_mv <= 0) return;
  g_limits.v5_low_mv = v5_low_mv;
  g_limits.v33_low_mv = v33_low_mv;
  g_limits.v33_high_mv = v33_high_mv;
}

const Limits& limits() { return g_limits; }

void Channel::addPinMv(int mv) {
  if (mv < 0) return;
  if (n_ == 0 || mv < win_min_) win_min_ = mv;
  if (n_ == 0 || mv > win_max_) win_max_ = mv;
  sum_ += mv;
  ++n_;
}

uint16_t Channel::railMv(int pin_mv) const {
  const float raw = railOf(static_cast<float>(pin_mv));
  if (raw < c_.valid_min * 1000.0f || raw > c_.valid_max * 1000.0f) return 0;
  const float v = raw + static_cast<float>(offset_mv_) + 0.5f;
  return static_cast<uint16_t>(v < 1.0f ? 1.0f : v > 65535.0f ? 65535.0f : v);  // 유효하면 0(값 없음)이 되지 않게
}

bool Channel::update(uint32_t now_ms) {
  if (!started_) {
    started_ = true;
    last_ms_ = now_ms;
    return false;
  }
  if (now_ms - last_ms_ < 1000) return false;
  if (n_ == 0 && sample_ms_ >= 500 && now_ms - last_ms_ < 1000 + sample_ms_) return false;  // 곧 올 표본을 기다림
  last_ms_ = now_ms;
  second_ = VoltPoint();
  if (n_ == 0) {
    value_ = raw_value_ = pin_mv_ = NAN;
    return true;
  }
  pin_mv_ = static_cast<float>(sum_) / n_;
  sum_ = 0;
  n_ = 0;
  const float raw = railOf(pin_mv_) / 1000.0f;
  if (raw < c_.valid_min || raw > c_.valid_max) {
    value_ = raw_value_ = NAN;
    return true;
  }
  raw_value_ = raw;
  const float v = raw + static_cast<float>(offset_mv_) / 1000.0f;
  value_ = v;
  auto rail = [this](float pin_mv) {
    const float mv = railOf(pin_mv) + static_cast<float>(offset_mv_) + 0.5f;
    return static_cast<uint16_t>(mv < 1.0f ? 1.0f : mv > 65535.0f ? 65535.0f : mv);
  };
  second_ = VoltPoint(rail(pin_mv_), rail(static_cast<float>(win_min_)), rail(static_cast<float>(win_max_)));
  if (isnan(min_) || v < min_) min_ = v;
  if (isnan(max_) || v > max_) max_ = v;
  return true;
}

bool Channel::calibrateTo(float measured_v) {
  if (isnan(pin_mv_) || pin_mv_ <= 0 || !(measured_v > 0)) return false;
  const float d = measured_v * 1000.0f - railOf(pin_mv_);
  const int mv = static_cast<int>(d < 0 ? d - 0.5f : d + 0.5f);
  if (mv < -kMaxOffsetMv || mv > kMaxOffsetMv) return false;
  offset_mv_ = mv;
  return true;
}

}  // namespace power
