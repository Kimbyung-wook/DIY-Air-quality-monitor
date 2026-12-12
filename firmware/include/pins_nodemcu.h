// NodeMCU v3 (ESP8266) 임시 시험 핀 (docs/old/wiring/wiring-nodemcu-esp8266.svg). 본 보드 핀 배정(pins_nodemcu32s.h)과 별개.
// 괄호 안은 보드 실크 이름. pins.h가 AQ_BOARD_ESP8266일 때 이 파일을 포함한다.
#pragma once

// I2C (소프트웨어 I2C, 내부 풀업 없음 → 센서 보드 풀업 사용): SEN68 0x6B, SCD41 0x62
constexpr int PIN_I2C_SDA = 4;   // D2
constexpr int PIN_I2C_SCL = 5;   // D1

// ZE07-CO TXD → D4 (SoftwareSerial 수신 전용). GPIO2는 부팅 때 HIGH여야 함 → 부팅이 안 되면 잠깐 빼기
constexpr int PIN_ZE07_RX = 2;   // D4

// TFT + XPT2046 터치 (HSPI 고정 핀)
constexpr int PIN_TFT_SCK = 14;  // D5
// PIN_SPI_MISO는 ESP8266 코어(variants/generic/common.h)가 매크로 (12)로 이미 정의 → 같은 값이라 그대로 씀
#include <Arduino.h>
#ifndef PIN_SPI_MISO
constexpr int PIN_SPI_MISO = 12; // D6 (TFT SDO + T_DO)
#endif
static_assert(PIN_SPI_MISO == 12, "NodeMCU MISO = D6 (GPIO12)");
constexpr int PIN_TFT_MOSI = 13; // D7
constexpr int PIN_TFT_CS = 15;   // D8 (부팅 때 LOW여야 함, 보드 풀다운 있음)
constexpr int PIN_TFT_DC = 0;    // D3 (FLASH 버튼과 같은 핀 → 버튼 입력으로 못 씀)
constexpr int PIN_TFT_RST = -1;  // RESET → 3V
constexpr int PIN_TFT_BL = -1;   // LED → 3V (밝기 조절 없음)
constexpr int PIN_TOUCH_CS = 16; // D0
constexpr int PIN_TOUCH_IRQ = -1; // 미연결 (터치는 주기적으로 읽음)
