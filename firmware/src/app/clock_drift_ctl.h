// 시계 밀림 학습·자동 보정, 기기 쪽 (판단은 lib/clock_drift, 사용자 2026-12-28 "자동 자체 보정")
//   - 표본: 허브 시각 (ApiBackend::onHubTime, 맞추지 않은 것도) 또는 직결의 NTP 시각 (사용자 2026-12-29 "동일하게 해줘")
//     ↔ esp_timer 단조 시계. 화면에서 맞춘 시각은 안 씀
//   - 보정: 1분마다 배운 ppm만큼 adjtime (천천히 고침 → 시각이 뒤로 가거나 뛰지 않음). 값이 없으면 아무것도 안 함
//   - 저장: NVS "aqdrift", 확정 + 진행 중 구간을 합친 값. 규칙은 lib/clock_drift 머리 (전원을 갑자기 꺼도 남게).
//     공장 초기화는 지우지 않음 (보드 고유 값)
#pragma once
#include <stdint.h>

#include "api.h"

namespace app {
void clockDriftBegin();                    // setup (NVS 읽기)
void clockDriftHubSample(uint32_t epoch);  // 허브가 시각을 줄 때마다
void clockDriftNtpSample(double mono_s, double ref_s, double precision_s);  // 직결 NTP (st_mode_ctl)
void clockDriftPoll(uint32_t now_ms);      // loop
void clockDriftInfo(api::InfoExtra* x);    // /api/info "clock"
bool clockDriftWantHubTime();              // 빨리 배우기 중 (허브 시각을 약 60초마다, NTP는 1시간마다)
void clockDriftSaveNow();                  // 계획된 재시작 직전 (메뉴 재부팅·OTA 끝·포털 저장): 바뀌었으면 저장
}  // namespace app
