#include "power/voltage.h"

#include <Arduino.h>

#include "board.h"  // AQ_HAS_VSENSE (분압기 배선 선택, 기본 0)
#include "pins.h"

// 센서 3.3V 분압기를 안 달았으면 0: 떠 있는 IO35의 값이 전압처럼 보이지 않게 읽지 않음 ("--")
#ifndef AQ_HAS_VSENSE_3V3
#define AQ_HAS_VSENSE_3V3 AQ_HAS_VSENSE
#endif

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
#if AQ_HAS_VSENSE_3V3
  analogSetPinAttenuation(PIN_ADC_3V3_SENSOR, ADC_11db);
#endif
#endif
}

void poll(uint32_t now_ms, power::Channel& v5, power::Channel& v33) {
#if AQ_HAS_VSENSE
  if (now_ms - g_last_ms >= 100) {
    g_last_ms = now_ms;
    v5.addPinMv(readAvgMv(PIN_ADC_5V));
#if AQ_HAS_VSENSE_3V3
    v33.addPinMv(readAvgMv(PIN_ADC_3V3_SENSOR));
#endif
  }
#else
  (void)g_last_ms;
#endif
  v5.update(now_ms);
  v33.update(now_ms);
}

}  // namespace vsense
