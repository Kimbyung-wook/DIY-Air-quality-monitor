// 메뉴 동작. 리팩토링 2단계에서 main.cpp에서 옮기는 중
#pragma once

#include "display/screens.h"

namespace app {

void updateHeatFallback();  // 가열 건조 안내: SHT45를 '없음'으로 놓고 대표 온습도를 골라 봄
screen::I2cView& i2cView();  // I2C 상태 화면 값 (스캔이 채움, 화면은 고른 속도 khz만)

}  // namespace app
