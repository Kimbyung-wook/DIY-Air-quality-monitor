// 마지막 시각 저장 (main.cpp에서 분리, 리팩토링 2단계. 사용자 2026-12-26): 시각을 알면(허브·화면·추정) 10분마다,
// 맞춘 직후·계획된 재시작 직전. 점검 기록이 꺼져 있어도 저장. 전원을 껐다 켜면 netio::restoreClock이 이 값으로 추정 시작
#pragma once

#include <stdint.h>

namespace app {

// setup: 시각 맞춤 알림(점검 기록 '시각 맞춤'), 저장된 마지막 시각으로 추정 시작, 재시작 직전 저장 연결.
// build_epoch = 빌드 날짜 (main의 __DATE__, 저장값이 이보다 옛날이면 버림)
void clockSaveBegin(uint32_t build_epoch);
void pollClockSave(uint32_t now);  // loop
void saveClockNow();  // 메뉴 재부팅·OTA 끝·포털 저장 재시작 직전 (시계 밀림 학습 값도)

}  // namespace app
