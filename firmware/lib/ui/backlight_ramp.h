// 화면 켤 때 백라이트 순서 (사용자 2026-12-25 "화면 Off 시에 터치 하면 백라이트 빛이 번쩍"): 패널을 깨우고(sleep out)
// 새 화면을 보낸 뒤, 패널이 안정될 때까지(kSettleMs) 백라이트 0, 그다음 kFadeMs에 걸쳐 설정 밝기까지 서서히.
// 끌 때는 백라이트 먼저 0 (main.cpp). 하드웨어 무관, test_ui
#pragma once

#include <stdint.h>

namespace ui {

class BacklightRamp {
 public:
  static constexpr uint32_t kSettleMs = 120;  // ILI9341·ST7789 sleep out 뒤 120ms (데이터시트)
  static constexpr uint32_t kFadeMs = 120;    // 서서히 밝게

  // 패널을 깨움 (아직 새 화면 안 보냄): 다시 알려 줄 때까지 백라이트 0
  void panelWoken() { state_ = kWaitPush; }
  // 깨운 뒤 첫 화면을 패널에 보냄 (pushSprite 직후). 이때부터 kSettleMs 기다림
  void framePushed(uint32_t now_ms) {
    if (state_ != kWaitPush) return;
    state_ = kRamp;
    t0_ = now_ms;
  }
  // 화면을 끔 (백라이트 0 뒤 패널 sleep)
  void panelOff() { state_ = kWaitPush; }

  // 지금 보낼 백라이트 값 (target = 설정·취침 밝기 듀티)
  uint8_t level(uint32_t now_ms, uint8_t target) const {
    if (state_ == kWaitPush) return 0;
    if (state_ == kOn) return target;
    const uint32_t dt = now_ms - t0_;
    if (dt < kSettleMs) return 0;
    const uint32_t f = dt - kSettleMs;
    if (f >= kFadeMs) return target;
    return static_cast<uint8_t>((static_cast<uint32_t>(target) * f) / kFadeMs);
  }
  // 켜는 중 (updateScreen이 이 동안 매 루프 밝기를 다시 보냄)
  bool ramping(uint32_t now_ms) const {
    return state_ == kWaitPush || (state_ == kRamp && now_ms - t0_ < kSettleMs + kFadeMs);
  }
  // 다 켜졌으면 kOn으로 (계산만 줄임)
  void settle(uint32_t now_ms) {
    if (state_ == kRamp && now_ms - t0_ >= kSettleMs + kFadeMs) state_ = kOn;
  }

 private:
  enum State : uint8_t { kWaitPush, kRamp, kOn };
  State state_ = kWaitPush;  // 부팅: 첫 화면을 보낸 뒤 켬
  uint32_t t0_ = 0;
};

}  // namespace ui
