// 입력 (터치·BOOT 버튼·시리얼 명령). 리팩토링 2단계에서 main.cpp에서 옮기는 중
#pragma once

#include <stdint.h>

#include "display/draw_util.h"

namespace app {

bool inputPressed();  // 지금 누르는 중
screen::TouchView inputTouchView(uint32_t now);  // 눌림 색·2초 진행 막대
void inputRunTouchCalibration();  // 4점 보정 (메뉴·BOOT 2초)

}  // namespace app
