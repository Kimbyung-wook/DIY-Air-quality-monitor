#include "power_monitor.h"

namespace power {

void Channel::addPinMv(int mv) {
  if (mv < 0) return;
  if (n_ == 0 || mv < win_min_) win_min_ = mv;
  if (n_ == 0 || mv > win_max_) win_max_ = mv;
  sum_ += mv;
  ++n_;
}

uint16_t Channel::railMv(int pin_mv) const {
  const float v = static_cast<float>(pin_mv) * c_.divider * scale_;
  if (v < c_.valid_min * 1000.0f || v > c_.valid_max * 1000.0f) return 0;
  return static_cast<uint16_t>(v + 0.5f);
}

bool Channel::update(uint32_t now_ms) {
  if (!started_) {
    started_ = true;
    last_ms_ = now_ms;
    return false;
  }
  if (now_ms - last_ms_ < 1000) return false;
  last_ms_ = now_ms;
  second_ = VoltPoint();
  if (n_ == 0) {
    value_ = pin_mv_ = NAN;
    return true;
  }
  pin_mv_ = static_cast<float>(sum_) / n_;
  sum_ = 0;
  n_ = 0;
  const float v = pin_mv_ / 1000.0f * c_.divider * scale_;
  if (v < c_.valid_min || v > c_.valid_max) {
    value_ = NAN;
    return true;
  }
  value_ = v;
  auto rail = [this](float pin_mv) {
    const float mv = pin_mv * c_.divider * scale_ + 0.5f;
    return static_cast<uint16_t>(mv > 65535.0f ? 65535.0f : mv);
  };
  second_ = VoltPoint(rail(pin_mv_), rail(static_cast<float>(win_min_)), rail(static_cast<float>(win_max_)));
  if (isnan(min_) || v < min_) min_ = v;
  if (isnan(max_) || v > max_) max_ = v;
  return true;
}

bool Channel::calibrateTo(float measured_v) {
  if (isnan(pin_mv_) || pin_mv_ <= 0 || !(measured_v > 0)) return false;
  const float s = measured_v / (pin_mv_ / 1000.0f * c_.divider);
  if (s < 0.8f || s > 1.2f) return false;
  scale_ = s;
  return true;
}

}  // namespace power
