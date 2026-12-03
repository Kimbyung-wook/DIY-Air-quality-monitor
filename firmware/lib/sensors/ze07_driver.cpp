#include "ze07_driver.h"

#include <math.h>

#include "sensirion_i2c.h"

namespace sensors {

void Ze07Driver::begin(uint32_t now, uint32_t preheat_ms) {
  begin_ms_ = now;
  preheat_ms_ = preheat_ms;
  parser_.reset();
  ever_ = false;
  state_ = State::Missing;
}

void Ze07Driver::poll(uint32_t now) {
  if (in_) {
    // 한 번에 최대 64바이트 (9600bps = 약 1바이트/ms라 10ms마다 불리면 충분)
    for (int i = 0; i < 64; ++i) {
      const int c = in_->read();
      if (c < 0) break;
      ++bytes_;
      ze07::Reading r;
      if (parser_.feed(static_cast<uint8_t>(c), &r)) {
        ever_ = true;
        last_frame_ms_ = now;
        out_.co_ppm = r.ppm;
        out_.raw.ze07 = static_cast<uint16_t>(r.ppm * 10.0f + 0.5f);  // ZE07-CO는 소수점 1자리
        out_.raw.updated_ms[kZe07] = now ? now : 1;
      }
    }
  }
  State s;
  if (!ever_) {
    s = State::Missing;
  } else if (timeReached(now, last_frame_ms_ + kTimeoutMs)) {
    s = State::Error;
  } else if (!timeReached(now, begin_ms_ + preheat_ms_)) {
    s = State::Warmup;
  } else {
    s = State::Ok;
  }
  if (s == State::Error || s == State::Missing) out_.co_ppm = NAN;
  state_ = s;
}

}  // namespace sensors
