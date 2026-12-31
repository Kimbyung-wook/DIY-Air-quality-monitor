// test_ui 공용
#pragma once

#include <unity.h>

#include "font_text.h"

using namespace ui;

// 주제별 시험 모음 (각 .cpp 끝에 있음). test_main.cpp가 차례로 부름
void runBeatTests();
void runAlertTests();
void runScreenTests();
void runFormatTests();
void runLinkTests();
void runGraphScaleTests();
void runClockLogTests();
