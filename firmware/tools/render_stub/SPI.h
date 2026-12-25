// PC 화면 그리기(env:render)용 빈 SPI (LovyanGFX가 컴파일되는 데만 필요, 실제 전송 없음)
#pragma once
#include "Arduino.h"

#define SPI_MODE0 0
#define SPI_MODE1 1
#define SPI_MODE2 2
#define SPI_MODE3 3

struct SPISettings {
  SPISettings() {}
  SPISettings(uint32_t, int, int) {}
};
struct SPIClass {
  void begin() {}
  void end() {}
  void beginTransaction(const SPISettings&) {}
  void endTransaction() {}
  uint8_t transfer(uint8_t v) { return v; }
  uint16_t transfer16(uint16_t v) { return v; }
  void transfer(void*, size_t) {}
};
extern SPIClass SPI;
