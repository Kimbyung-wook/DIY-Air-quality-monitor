// 시계 밀림 학습·자동 보정, 기기 쪽 (판단은 lib/clock_drift, 사용자 2026-12-28 "자동 자체 보정")
//   - 표본: 허브 시각 (ApiBackend::onHubTime, 맞추지 않은 것도) ↔ esp_timer 단조 시계. 화면에서 맞춘 시각은 안 씀
//   - 보정: 1분마다 배운 ppm만큼 adjtime (천천히 고침 → 시각이 뒤로 가거나 뛰지 않음). 값이 없으면 아무것도 안 함
//   - 저장: NVS "aqdrift", 하루 한 번 이하·의미 있게 바뀌었을 때만. 공장 초기화는 지우지 않음 (보드 고유 값)
#pragma once
#include <stdint.h>

#include "api.h"

namespace app {
void clockDriftBegin();                    // setup (NVS 읽기)
void clockDriftHubSample(uint32_t epoch);  // 허브가 시각을 줄 때마다
void clockDriftPoll(uint32_t now_ms);      // loop
void clockDriftInfo(api::InfoExtra* x);    // /api/info "clock"
}  // namespace app
