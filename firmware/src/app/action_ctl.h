// 메뉴 동작 (main.cpp에서 분리, 리팩토링 2단계): handleAction과 거기서 부르는 재부팅·공장 초기화·I2C 스캔·센서 기능·토큰 재생성.
// 되돌리기 어려운 동작(FRC, 토큰 재생성, Wi-Fi 설정 모드, 공장 초기화, 재부팅)은 메뉴의 2초 누름에서만 옴 (REQ-SYS-05).
// 이 모듈이 주인인 것: I2C 상태 화면 값(스캔 결과), OTA 받는 중 표시(재부팅을 막음)
#pragma once

#include "display/screens.h"
#include "menu.h"

namespace app {

void handleAction(const ui::Action& a);
// 메뉴 재부팅 (사용자 2026-12-25): 설정·점검 기록·시각을 바로 저장하고 다시 시작. OTA 중이면 아무것도 안 함
void reboot();
void setOtaRunning(bool on);  // OTA 받는 중 (Start ~ Done/Failed, main의 OTA 알림)
void logSensorAction();  // loop: 센서 기능 결과를 시리얼에 한 줄 (끝날 때 한 번)
void updateHeatFallback();  // 가열 건조 안내: SHT45를 '없음'으로 놓고 대표 온습도를 골라 봄 (REQ-SEN-03과 같은 규칙)
screen::I2cView& i2cView();  // I2C 상태 화면 값 (스캔이 채움, 화면은 고른 속도 khz만)

}  // namespace app
