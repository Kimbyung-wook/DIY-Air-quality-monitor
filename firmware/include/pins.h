// 핀 배정: 보드 매크로(board.h)에 맞는 표를 고른다. 본 보드 기준은 docs/spec/design.md DES-HW-03 —
// pins_nodemcu32s.h를 바꾸면 그 표도 같이 수정할 것. 보드 매크로가 없으면 board.h가 #error.
#pragma once

#include "board.h"

#if AQ_BOARD_NODEMCU32S
// 본 보드 NodeMCU-32S (클래식 ESP32, env:esp32, docs/wiring-nodemcu32s.svg, DEC-HW-14)
#include "pins_nodemcu32s.h"
#elif AQ_BOARD_ESP32S3
// 옛 ESP32-S3-DevKitC-1-N8R8 (env:esp32s3, DEC-HW-14로 대체). 빌드 확인용
#include "pins_esp32s3.h"
#elif AQ_BOARD_ESP8266
// NodeMCU v3 임시 시험 (env:nodemcu, docs/old/wiring/wiring-nodemcu-esp8266.svg)
#include "pins_nodemcu.h"
#endif
