// 입력 (main.cpp에서 분리, 리팩토링 2단계): 터치·BOOT 버튼·시리얼 명령·원격 제어 화면.
// 입력은 터치만. 화면이 꺼져 있으면 첫 터치는 화면만 켠다 (REQ-UI-28). 그 누름은 손을 뗄 때까지 메뉴에 넘기지 않음.
// 보드 BOOT 버튼(PIN_BOOT_BUTTON = GPIO 0)을 2초 누르면 터치 보정 (터치가 어긋나 메뉴를 못 쓸 때 복구용).
// 시리얼 명령 (115200, 줄 끝 Enter): "v5 4.98" / "v33 3.30" = 멀티미터 값으로 전압 보정, "hist-erase" = 그래프 기록 지움,
//   "tft auto" = 화면 칩·색 반전 설정을 자동으로 (저장 뒤 재부팅), "reboot", "st ..." = SmartThings 직결 (AQ_ST_DIRECT)
// 이 모듈이 주인인 것: 터치 몸짓(GestureDetector), 화면 켜는 누름 버리기, BOOT 버튼 상태
#pragma once

#include <stdint.h>

#include "display/draw_util.h"

namespace app {

void inputBegin();  // setup: NVS의 터치 보정값 (없으면 기본 범위)
// loop (이 순서): 터치 10ms마다 → BOOT 버튼 → 시리얼 명령. 원격 제어 화면은 loop 끝 쪽
void pollTouch(uint32_t now);
void pollBootButton(uint32_t now);
void pollSerial();
// 원격 제어 화면 (0.4.2): screen_on 동안 꺼지지 않게, screen_off 동안 화면을 누르면 끝 (눌림은 메뉴에 안 감)
void pollRemoteScreen(uint32_t now);

bool inputPressed();  // 지금 누르는 중
screen::TouchView inputTouchView(uint32_t now);  // 눌림 색·2초 진행 막대
void inputRunTouchCalibration();  // 4점 보정 (메뉴·BOOT 2초). 사용자가 누를 때까지 loop를 막음 (워치독 끔)
void inputIgnoreUntilRelease(uint32_t now);  // 화면을 돌린 뒤: 누르고 있던 손가락은 뗄 때까지 무시

}  // namespace app
