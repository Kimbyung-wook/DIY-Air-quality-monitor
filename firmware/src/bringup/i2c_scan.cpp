// I2C 스캔·식별 bring-up 펌웨어 (env:esp32_i2cscan, 화면 없이 시리얼만). 메인 펌웨어와 따로 빌드됨
//
//   pio run -e esp32_i2cscan -t upload
//   pio device monitor -e esp32_i2cscan
//
// 5초마다: SDA·SCL(pins.h) 풀업 확인(붙잡힘이면 9펄스 복구) → 0x08~0x77 스캔 →
// 기대 장치 있음/없음 → ID 읽기 (SHT45 시리얼, SCD41 시리얼·변종, SEN68 제품명·시리얼,
// 옛 설계 부품 VEML7700 ID·MAX17048 버전·전압은 응답할 때만). 읽기 전용: 보정·설정 저장 명령은 보내지 않는다.
// 화면에도 결과를 보려면 env:esp32_tfttest (tft_touch_test.cpp)
#include <Arduino.h>

#include "i2c_probe.h"

void setup() {
  Serial.begin(115200);
  const uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);  // USB CDC 연결 대기 (최대 3초)
  delay(1000);  // 센서 기동 시간
  Serial.println("[i2cscan] I2C 스캔 bring-up. 5초마다 반복. 배선을 바꾸며 바로 확인 가능");
}

void loop() {
  static probe::ScanReport r;
  probe::run(&r, &Serial);
  delay(5000);
}
