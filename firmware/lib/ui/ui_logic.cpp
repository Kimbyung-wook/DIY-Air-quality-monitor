#include "ui_logic.h"

#include <math.h>
#include <stdio.h>

namespace ui {

namespace {

Grade byThresholds(float v, float good, float moderate, float bad) {
  if (isnan(v) || v < 0.0f) return Grade::Unknown;
  const float r = roundf(v);  // 기준표가 정수 구간이라 반올림 후 비교
  if (r <= good) return Grade::Good;
  if (r <= moderate) return Grade::Moderate;
  if (r <= bad) return Grade::Bad;
  return Grade::VeryBad;
}

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

}  // namespace

Grade gradePm25(float v) { return byThresholds(v, 15, 35, 75); }
Grade gradePm10(float v) { return byThresholds(v, 30, 80, 150); }
Grade gradeCo2(float v) { return byThresholds(v, 1000, 2000, 5000); }

const char* gradeLabel(Grade g) {
  switch (g) {
    case Grade::Good: return "좋음";
    case Grade::Moderate: return "보통";
    case Grade::Bad: return "나쁨";
    case Grade::VeryBad: return "매우나쁨";
    default: return "--";
  }
}

uint16_t gradeColor565(Grade g) {
  switch (g) {
    case Grade::Good: return 0x1C9F;      // 파랑 (30,144,255)
    case Grade::Moderate: return 0x064A;  // 초록 (0,200,83)
    case Grade::Bad: return 0xFD00;       // 주황 (255,160,0)
    case Grade::VeryBad: return 0xE145;   // 빨강 (230,40,40)
    default: return 0x8410;               // 회색
  }
}

float luxToBrightness(float lux, float offset) {
  float b;
  if (isnan(lux)) {
    b = kDefaultBrightness;
  } else if (lux <= 1.0f) {
    b = kMinBrightness;
  } else {
    // log10(lux) 꺾은선
    static const float kX[] = {0.0f, 1.0f, 2.0f, 2.69897f, 3.0f};
    static const float kY[] = {0.05f, 0.10f, 0.40f, 0.70f, 1.00f};
    const float x = log10f(lux);
    b = 1.0f;
    for (int i = 0; i < 4; ++i) {
      if (x <= kX[i + 1]) {
        b = kY[i] + (kY[i + 1] - kY[i]) * (x - kX[i]) / (kX[i + 1] - kX[i]);
        break;
      }
    }
  }
  return clampf(b + offset, kMinBrightness, 1.0f);
}

float BrightnessSmoother::update(float target, uint32_t now_ms) {
  if (!started_) {
    started_ = true;
    value_ = target;
  } else {
    const uint32_t dt = now_ms - last_ms_;
    const float a = 1.0f - expf(-static_cast<float>(dt) / static_cast<float>(tau_ms_));
    value_ += (target - value_) * a;
  }
  last_ms_ = now_ms;
  return value_;
}

uint32_t brightnessToDuty(float brightness, uint8_t bits) {
  const uint32_t max = (1u << bits) - 1;
  if (!(brightness > 0.0f)) return 0;
  if (brightness >= 1.0f) return max;
  return static_cast<uint32_t>(lroundf(brightness * max));
}

void ScreenPower::wake(uint32_t now_ms) {
  on_ = true;
  last_activity_ms_ = now_ms;
}

void ScreenPower::onMotion(uint32_t now_ms, float lux) {
  if (!on_ && p_.sleep_mode && !isnan(lux) && lux < p_.sleep_lux) return;
  wake(now_ms);
}

bool ScreenPower::onUserInput(uint32_t now_ms) {
  const bool was_off = !on_;
  wake(now_ms);
  return was_off;
}

void ScreenPower::update(uint32_t now_ms) {
  if (p_.always_on) {
    wake(now_ms);  // 상시 켜기를 끄면 그 순간부터 유지 시간이 흐른다
    return;
  }
  if (on_ && now_ms - last_activity_ms_ >= p_.timeout_ms) on_ = false;
}

void formatFixed(char* buf, size_t n, float v, int decimals) {
  if (n == 0) return;
  if (!isfinite(v)) {
    snprintf(buf, n, "--");
    return;
  }
  snprintf(buf, n, "%.*f", decimals, static_cast<double>(v));
}

void formatUptime(char* buf, size_t n, uint32_t s) {
  if (n == 0) return;
  const unsigned long d = s / 86400, h = (s % 86400) / 3600, m = (s % 3600) / 60;
  if (s < 60) snprintf(buf, n, "%lus", static_cast<unsigned long>(s));
  else if (s < 3600) snprintf(buf, n, "%lum", m);
  else if (s < 86400) snprintf(buf, n, "%luh%lum", h, m);
  else snprintf(buf, n, "%lud%luh", d, h);
}

bool hubOnline(uint32_t now_ms, bool ever_polled, uint32_t last_poll_ms, uint32_t window_ms) {
  return ever_polled && now_ms - last_poll_ms <= window_ms;
}

}  // namespace ui
