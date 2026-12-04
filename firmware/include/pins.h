// 핀 배정. 기준은 docs/spec/design.md DES-HW-03 — 바꾸면 그 표도 같이 수정할 것.
#pragma once

#if defined(ARDUINO_ARCH_ESP8266)
// NodeMCU v3 임시 시험 (env:nodemcu, docs/wiring-nodemcu.svg). 아래 ESP32-S3 표와 별개
#include "pins_nodemcu.h"
#elif defined(AQ_BOARD_NODEMCU32S) && AQ_BOARD_NODEMCU32S
// 본 보드 NodeMCU-32S (클래식 ESP32, env:esp32, docs/wiring-nodemcu32s.svg, DEC-HW-14). 아래 옛 ESP32-S3 표와 별개
#include "pins_nodemcu32s.h"
#else
// 옛 ESP32-S3-DevKitC-1-N8R8 (env:esp32s3, DEC-HW-14로 대체). 빌드 확인용으로 남김

// I2C: SEN68 0x6B, SCD41 0x62, SHT45 0x44 (VEML7700·MAX17048은 2026-12-02 제외)
constexpr int PIN_I2C_SDA = 1;
constexpr int PIN_I2C_SCL = 2;

// 전압 측정 (ADC1, 100kΩ/100kΩ 분압 + 100nF, 2026-12-02)
constexpr int PIN_ADC_5V = 4;          // 5V 레인 (ADC1_CH3)
constexpr int PIN_ADC_3V3_SENSOR = 5;  // 센서 3.3V 레일, AMS1117 모듈 출력 (ADC1_CH4)

// GPIO 15·18 (엔코더 A·B였음)는 비움. 엔코더·PIR은 2026-12-02 제외, 입력은 터치만

// ZE07-CO (UART1, 9600 8N1, 3V TTL)
constexpr int PIN_ZE07_RX = 16; // ESP32 RX ← ZE07 TX
// ZE07 RXD(핀 7)는 연결하지 않음 (DEC-HW-09): 입력 0~3.0V라 ESP32 TX 3.3V High가 넘고, 펌웨어는 보낼 것이 없음.
// GPIO 17은 비움. Serial1 TX = -1 (핀 배정 안 함)

// 2.4" SPI TFT (기본 ILI9341, 도착 후 확인) + XPT2046 터치. SPI2 버스 공유, CS로 구분
constexpr int PIN_TFT_DC = 9;
constexpr int PIN_TFT_CS = 10;
constexpr int PIN_TFT_MOSI = 11;
constexpr int PIN_TFT_SCK = 12;
constexpr int PIN_TFT_BL = 13;  // LEDC PWM
constexpr int PIN_TFT_RST = 14;
constexpr int PIN_SPI_MISO = 8;     // TFT SDO + 터치 T_DO (터치 쓸 때만 필요)
constexpr int PIN_TOUCH_CS = 21;    // XPT2046 T_CS
constexpr int PIN_TOUCH_IRQ = 39;   // XPT2046 T_IRQ (눌리면 LOW)

// 보드 BOOT 버튼 (누르면 LOW). 부팅 뒤에는 입력으로 읽음: 2초 누르면 터치 보정
constexpr int PIN_BOOT_BUTTON = 0;

// 사용 금지: 0, 3, 45, 46 (스트래핑), 19, 20 (USB), 35~37 (Octal PSRAM),
//          38 (DevKitC-1 v1.1 RGB LED), 48 (v1.0 RGB LED)

#endif  // ARDUINO_ARCH_ESP8266
