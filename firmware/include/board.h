// 보드 기능 플래그와 기본값 (한 곳에서). 펌웨어(src/)와 bring-up 전용, native 시험은 쓰지 않음.
//
// 보드는 NodeMCU-32S 하나 (클래식 ESP32, 4MB, PSRAM 없음, DEC-HW-14). platformio.ini [aq] flags가 AQ_BOARD_NODEMCU32S=1을 줌.
// 옛 ESP32-S3-DevKitC-1·ESP8266 NodeMCU v3 시험 코드는 2027-01-01 리팩토링 1단계에서 지움 (git 기록 2891528에 있음)
//
// 여기서 정하는 것 (보드가 정하는 값은 고정, 배선 선택은 build_flags로 덮어쓸 수 있는 기본값):
//   AQ_HAS_OTA        OTA 업데이트 (앱 칸 두 개 파티션일 때만, REQ-NET-14·DEC-NET-07). build_flags로 덮어쓸 수 있음
//   AQ_SPI_HOST       TFT·터치 SPI 호스트
//   AQ_BACKLIGHT_PWM  1 = 백라이트 PIN_TFT_BL PWM, 0 = LED 핀 3.3V 고정 (밝기 메뉴 숨김). 배선 선택 → 덮어쓸 수 있음
//   AQ_TFT_HAS_LIGHT  LovyanGFX Light_PWM 사용 = AQ_BACKLIGHT_PWM
//   AQ_HAS_VSENSE     전압 핀(PIN_ADC_5V·PIN_ADC_3V3_SENSOR)을 읽음, 기본 1. 분압기가 없으면 '센서 값 무시' 설정으로 가림 (기본 무시)
//   PIN_BOOT_BUTTON   보드 BOOT 버튼 (누르면 LOW)
// 빌드 스위치 (platformio.ini가 줌, 여기서는 설명만):
//   AQ_ST_DIRECT      SmartThings 직결 (DEC-NET-15): 제품 env:esp32·esp32_ota만 1. SDK·port 층·NTP·등록 값 저장이 같이 켜짐
// 핀 표는 pins.h → pins_nodemcu32s.h.
#pragma once

#ifndef AQ_BOARD_NODEMCU32S
#define AQ_BOARD_NODEMCU32S 0
#endif

#if !AQ_BOARD_NODEMCU32S
#error "보드 매크로가 없음: platformio.ini build_flags에 -DAQ_BOARD_NODEMCU32S=1"
#endif

// 보드 매크로와 실제 칩이 맞는지
#include <sdkconfig.h>
#if !defined(CONFIG_IDF_TARGET_ESP32)
#error "AQ_BOARD_NODEMCU32S는 클래식 ESP32 (board = nodemcu-32s)"
#endif

// 4MB 플래시, partitions_aq_4mb.csv 앱 칸 1.75MB × 2 → OTA 있음 (REQ-NET-14, DEC-NET-07).
// huge_app.csv(앱 칸 하나)로 되돌리면 -DAQ_HAS_OTA=0 (ota_1 칸이 없어 OTA 업로드가 실패함)
#ifndef AQ_HAS_OTA
#define AQ_HAS_OTA 1
#endif
#define AQ_SPI_HOST VSPI_HOST  // VSPI 기본 핀 SCK 18·MOSI 23·MISO 19
#ifndef AQ_BACKLIGHT_PWM
#define AQ_BACKLIGHT_PWM 1
#endif
#define AQ_TFT_HAS_LIGHT (AQ_BACKLIGHT_PWM != 0)
#ifndef AQ_HAS_VSENSE
#define AQ_HAS_VSENSE 1
#endif
constexpr int PIN_BOOT_BUTTON = 0;  // 부팅 뒤 입력으로 읽음: 2초 누르면 터치 보정
