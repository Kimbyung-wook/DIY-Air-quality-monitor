#include "power/voltage.h"

#include <Arduino.h>

#include "board.h"  // AQ_HAS_VSENSE (기본 1)
#include "pins.h"

namespace vsense {

namespace {
uint32_t g_last_ms = 0;

int readAvgMv(int pin) {
  uint32_t sum = 0;
  for (int i = 0; i < 16; ++i) sum += analogReadMilliVolts(pin);  // eFuse 보정 포함
  return static_cast<int>(sum / 16);
}
}  // namespace

bool fitted() { return AQ_HAS_VSENSE != 0; }

void begin() {
#if AQ_HAS_VSENSE
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_ADC_5V, ADC_11db);  // ADC1만 (ADC2는 Wi-Fi와 충돌)
  analogSetPinAttenuation(PIN_ADC_3V3_SENSOR, ADC_11db);
#endif
}

void poll(uint32_t now_ms, power::Channel& v5, power::Channel& v33, power::VoltageHistory& history) {
#if AQ_HAS_VSENSE
  if (now_ms - g_last_ms >= 100) {
    g_last_ms = now_ms;
    v5.addPinMv(readAvgMv(PIN_ADC_5V));
    v33.addPinMv(readAvgMv(PIN_ADC_3V3_SENSOR));
  }
#else
  (void)g_last_ms;
#endif
  // 두 채널은 늘 같은 now로 부르므로 같은 때 1초가 참
  const bool a = v5.update(now_ms), b = v33.update(now_ms);
  if (a && b) history.addSecond(now_ms, v5.second(), v33.second());
}

}  // namespace vsense
