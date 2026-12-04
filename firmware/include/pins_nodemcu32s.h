// 본 보드 NodeMCU-32S (ESP-32S 모듈 = 클래식 ESP32, 4MB 플래시, PSRAM 없음, USB-C 변형) 핀 배정 (DEC-HW-14).
// env:esp32·esp32_i2cscan·esp32_tfttest (-DAQ_BOARD_NODEMCU32S=1), 배선도 docs/wiring-nodemcu32s.svg.
// 기준은 docs/spec/design.md DES-HW-03 — 이 표를 바꾸면 그 표도 같이 수정. 옛 ESP32-S3 표는 pins_esp32s3.h.
// pins.h가 AQ_BOARD_NODEMCU32S일 때 이 파일을 포함한다. 보드 기능 플래그는 board.h.
#pragma once

// I2C (기본 핀): SEN68 0x6B, SCD41 0x62, SHT45 0x44
constexpr int PIN_I2C_SDA = 21;
constexpr int PIN_I2C_SCL = 22;

// 전압 측정 (ADC1 입력 전용 핀, 100kΩ/100kΩ 분압 + 100nF). ADC2는 Wi-Fi와 충돌해 안 씀
constexpr int PIN_ADC_5V = 34;          // ADC1_CH6
constexpr int PIN_ADC_3V3_SENSOR = 35;  // ADC1_CH7

// ZE07-CO (UART1 RX만, 9600 8N1). ZE07 RXD는 연결하지 않음 (DEC-HW-09)
constexpr int PIN_ZE07_RX = 16;

// 2.4" SPI TFT + XPT2046 터치: VSPI 기본 핀(SCK 18, MOSI 23, MISO 19)을 공유, CS로 구분
constexpr int PIN_TFT_SCK = 18;
constexpr int PIN_TFT_MOSI = 23;
constexpr int PIN_SPI_MISO = 19;
constexpr int PIN_TFT_CS = 27;
constexpr int PIN_TFT_DC = 26;
constexpr int PIN_TFT_RST = 25;
constexpr int PIN_TFT_BL = 32;     // LEDC PWM
constexpr int PIN_TOUCH_CS = 33;
constexpr int PIN_TOUCH_IRQ = 4;   // 내부 풀업 가능한 핀 (34~39는 풀업 없음)

// 보드 BOOT 버튼 GPIO 0 (PIN_BOOT_BUTTON)은 board.h

// 사용 금지: 6~11 (플래시), 0·2·5·12·15 (스트래핑. 0은 BOOT 버튼으로만 읽음, 2는 보드 LED)
// 비움: 13, 14, 17, 36(VP), 39(VN)
