// 전압 ADC 어댑터 (PIN_ADC_5V·PIN_ADC_3V3_SENSOR, NodeMCU-32S GPIO 34·35, REQ-PWR-04). 계산·경고는 lib/power_monitor
// AQ_HAS_VSENSE=0 (분압기 아직 없음)이면 읽지 않고 값은 NAN
#pragma once

#include <stdint.h>

#include "power_monitor.h"

namespace vsense {

void begin();
// 100ms마다 핀마다 16번 읽어 평균 → 채널에 넣고, 1초마다 채널 갱신
void poll(uint32_t now_ms, power::Channel& v5, power::Channel& v33);
bool fitted();

}  // namespace vsense
