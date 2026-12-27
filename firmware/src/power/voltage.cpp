#include "power/voltage.h"

#include <Arduino.h>

#include "board.h"  // AQ_HAS_VSENSE (기본 1)
#include "pins.h"

namespace vsense {

namespace {
power::SampleClock g_clock;

int readAvgMv(int pin) {
  uint32_t sum = 0;
  for (int i = 0; i < 16; ++i) sum += analogReadMilliVolts(pin);  // eFuse 보정 포함
  return static_cast<int>(sum / 16);
}
}  // namespace

bool fitted() { return AQ_HAS_VSENSE != 0; }

void setSampleMs(uint32_t ms, uint32_t now_ms, power::Channel& v5, power::Channel& v33, power::VoltageRaw& raw) {
  g_clock.setPeriodMs(ms, now_ms);
  v5.setSampleMs(ms);
  v33.setSampleMs(ms);
  raw.setSampleMs(ms);
}

void begin() {
#if AQ_HAS_VSENSE
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_ADC_5V, ADC_11db);  // ADC1만 (ADC2는 Wi-Fi와 충돌)
  analogSetPinAttenuation(PIN_ADC_3V3_SENSOR, ADC_11db);
#endif
}

void poll(uint32_t now_ms, power::Channel& v5, power::Channel& v33, power::VoltageHistory& history,
          power::VoltageRaw& raw) {
#if AQ_HAS_VSENSE
  const uint32_t t = millis();  // now_ms는 loop 시작 때 값이라 센서 통신만큼 늦을 수 있음 → 재기 바로 전 시각
  if (g_clock.due(t)) {
    const int a = readAvgMv(PIN_ADC_5V), b = readAvgMv(PIN_ADC_3V3_SENSOR);
    v5.addPinMv(a);
    v33.addPinMv(b);
    raw.add(t, v5.railMv(a), v33.railMv(b));
  }
#else
  (void)g_clock;
  (void)raw;
#endif
  // 두 채널은 늘 같은 now로 부르므로 같은 때 1초가 참
  const bool a = v5.update(now_ms), b = v33.update(now_ms);
  if (a && b) history.addSecond(now_ms, v5.second(), v33.second());
}

}  // namespace vsense
