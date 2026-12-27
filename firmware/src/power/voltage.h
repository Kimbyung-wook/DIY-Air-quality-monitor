// 전압 ADC 어댑터 (PIN_ADC_5V·PIN_ADC_3V3_SENSOR, NodeMCU-32S GPIO 34·35, REQ-PWR-04). 계산·경고는 lib/power_monitor
// 분압기가 없어도 늘 읽음 (AQ_HAS_VSENSE 기본 1). 떠 있는 핀 값은 '센서 값 무시' 설정이 가림 (bridge::applyIgnore, 기본 무시)
#pragma once

#include <stdint.h>

#include "voltage_history.h"
#include "voltage_raw.h"

namespace vsense {

void begin();
// 표본 간격(기본 100ms)마다 핀마다 16번 읽어 평균 → 채널과 표본 링(raw)에 넣고, 1초마다 채널 갱신 + 전압 그래프 기록에 1초 점
void poll(uint32_t now_ms, power::Channel& v5, power::Channel& v33, power::VoltageHistory& history,
          power::VoltageRaw& raw);
bool fitted();
// 표본 간격 (설정 volt_sample_ms 100·200·500·1000, 0.4.2). 바로 적용: 시계·채널·링의 늦은 표본 기준을 같이
void setSampleMs(uint32_t ms, uint32_t now_ms, power::Channel& v5, power::Channel& v33, power::VoltageRaw& raw);

}  // namespace vsense
