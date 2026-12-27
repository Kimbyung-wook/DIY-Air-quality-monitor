// 보드별 기능 플래그와 기본값 (한 곳에서). 펌웨어(src/)와 bring-up 전용, native 시험은 쓰지 않음.
//
// platformio.ini의 env마다 보드 매크로 하나를 1로 준다:
//   AQ_BOARD_NODEMCU32S  본 보드 NodeMCU-32S (클래식 ESP32, 4MB, PSRAM 없음, DEC-HW-14): env:esp32·esp32_i2cscan·esp32_tfttest
//   AQ_BOARD_ESP32S3     옛 ESP32-S3-DevKitC-1-N8R8 (DEC-HW-14로 대체, 빌드 확인용): env:esp32s3·i2cscan·tfttest
//   AQ_BOARD_ESP8266     NodeMCU v3 임시 시험 (env:nodemcu)
//
// 여기서 정하는 것 (보드가 정하는 값은 고정, 배선 선택은 build_flags로 덮어쓸 수 있는 기본값):
//   AQ_HAS_OTA        OTA 업데이트 (앱 칸 두 개 파티션일 때만, REQ-NET-14·DEC-NET-07). build_flags로 덮어쓸 수 있음
//   AQ_HAS_PSRAM      PSRAM 있음 (보드 고정. 화면 버퍼·그래프 기록은 지금 실행 중 ps_malloc 실패 → 내부 RAM으로 판단)
//   AQ_SPI_HOST       TFT·터치 SPI 호스트 (ESP8266은 HSPI 고정이라 정의 안 함)
//   AQ_BACKLIGHT_PWM  1 = 백라이트 PIN_TFT_BL PWM, 0 = LED 핀 3.3V 고정 (밝기 메뉴 숨김). 배선 선택 → 덮어쓸 수 있음
//   AQ_TFT_HAS_LIGHT  LovyanGFX Light_PWM 사용 = AQ_BACKLIGHT_PWM (ESP8266은 백라이트 핀 없음 → 0)
//   AQ_HAS_VSENSE     전압 핀(PIN_ADC_5V·PIN_ADC_3V3_SENSOR)을 읽음, 기본 1. 분압기가 없으면 '센서 값 무시' 설정으로 가림 (기본 무시)
//   PIN_BOOT_BUTTON   보드 BOOT 버튼 (누르면 LOW, ESP32 보드만)
// 핀 표는 pins.h가 보드에 맞는 파일을 고른다 (pins_nodemcu32s.h / pins_esp32s3.h / pins_nodemcu.h).
#pragma once

#ifndef AQ_BOARD_NODEMCU32S
#define AQ_BOARD_NODEMCU32S 0
#endif
#ifndef AQ_BOARD_ESP32S3
#define AQ_BOARD_ESP32S3 0
#endif
#ifndef AQ_BOARD_ESP8266
#define AQ_BOARD_ESP8266 0
#endif

#if AQ_BOARD_NODEMCU32S + AQ_BOARD_ESP32S3 + AQ_BOARD_ESP8266 != 1
#error "보드 매크로가 없거나 둘 이상: platformio.ini build_flags에 -DAQ_BOARD_NODEMCU32S=1 / -DAQ_BOARD_ESP32S3=1 / -DAQ_BOARD_ESP8266=1 중 하나"
#endif

// 보드 매크로와 실제 칩이 맞는지
#if AQ_BOARD_ESP8266
#if !defined(ARDUINO_ARCH_ESP8266)
#error "AQ_BOARD_ESP8266인데 ESP8266 빌드가 아님"
#endif
#else
#if defined(ARDUINO_ARCH_ESP8266)
#error "ESP8266 빌드에는 AQ_BOARD_ESP8266=1"
#endif
#include <sdkconfig.h>
#if AQ_BOARD_NODEMCU32S && !defined(CONFIG_IDF_TARGET_ESP32)
#error "AQ_BOARD_NODEMCU32S는 클래식 ESP32 (board = nodemcu-32s)"
#endif
#if AQ_BOARD_ESP32S3 && !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "AQ_BOARD_ESP32S3는 ESP32-S3 (board = esp32-s3-devkitc-1)"
#endif
#endif

#if AQ_BOARD_NODEMCU32S
// 4MB 플래시, partitions_aq_4mb.csv 앱 칸 1.75MB × 2 → OTA 있음 (REQ-NET-14, DEC-NET-07).
// huge_app.csv(앱 칸 하나)로 되돌리면 -DAQ_HAS_OTA=0 (ota_1 칸이 없어 OTA 업로드가 실패함)
#ifndef AQ_HAS_OTA
#define AQ_HAS_OTA 1
#endif
#define AQ_HAS_PSRAM 0
#define AQ_SPI_HOST VSPI_HOST  // VSPI 기본 핀 SCK 18·MOSI 23·MISO 19
#ifndef AQ_BACKLIGHT_PWM
#define AQ_BACKLIGHT_PWM 1
#endif
#define AQ_TFT_HAS_LIGHT (AQ_BACKLIGHT_PWM != 0)
#ifndef AQ_HAS_VSENSE
#define AQ_HAS_VSENSE 1
#endif
constexpr int PIN_BOOT_BUTTON = 0;  // 부팅 뒤 입력으로 읽음: 2초 누르면 터치 보정

#elif AQ_BOARD_ESP32S3
// 8MB 플래시 default_8MB.csv 앱 칸 두 개 → OTA 있음
#ifndef AQ_HAS_OTA
#define AQ_HAS_OTA 1
#endif
#define AQ_HAS_PSRAM 1  // N8R8 Octal PSRAM 8MB (build_flags BOARD_HAS_PSRAM, memory_type qio_opi)
#if !defined(BOARD_HAS_PSRAM)
#error "AQ_BOARD_ESP32S3: build_flags에 -DBOARD_HAS_PSRAM 필요"
#endif
#define AQ_SPI_HOST SPI2_HOST
#ifndef AQ_BACKLIGHT_PWM
#define AQ_BACKLIGHT_PWM 1
#endif
#define AQ_TFT_HAS_LIGHT (AQ_BACKLIGHT_PWM != 0)
#ifndef AQ_HAS_VSENSE
#define AQ_HAS_VSENSE 1
#endif
constexpr int PIN_BOOT_BUTTON = 0;

#elif AQ_BOARD_ESP8266
// 임시 시험 (bringup/nodemcu_test.cpp만). OTA·PSRAM 없음, 백라이트 LED → 3V, SPI는 HSPI 고정
#define AQ_HAS_OTA 0
#define AQ_HAS_PSRAM 0
#define AQ_BACKLIGHT_PWM 0
#define AQ_TFT_HAS_LIGHT 0
#define AQ_HAS_VSENSE 0
// FLASH 버튼(GPIO 0)은 TFT DC로 써서 버튼 입력이 없음 → PIN_BOOT_BUTTON 없음
#endif
