// Sensirion I2C 명령 형식 (SEN68, SCD41 공통): 16비트 명령 + (인자 워드 + CRC)…,
// 응답은 워드마다 [hi, lo, CRC-8]. SHT45는 1바이트 명령이라 sht45_driver에서 직접 처리.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "bus.h"

namespace sensors {

enum class Xfer : uint8_t { Ok, Nack, Crc };

constexpr size_t kMaxWords = 16;  // 가장 긴 응답: SEN68 제품명·시리얼 32바이트 = 16워드

// 명령 + 인자 워드(각각 CRC 붙임) 전송. NACK이면 false
bool sendCommand(I2cBus& bus, uint8_t addr, uint16_t cmd, const uint16_t* args = nullptr, size_t nargs = 0);

// n워드 (n*3바이트) 읽기. raw가 있으면 받은 바이트 그대로 복사 (n*3바이트)
Xfer readWords(I2cBus& bus, uint8_t addr, uint16_t* words, size_t n, uint8_t* raw = nullptr);

// 문자열 응답 (워드마다 글자 2개, '\0'에서 끝)
Xfer readString(I2cBus& bus, uint8_t addr, size_t words, char* out, size_t out_len);

// 시각 비교 (millis 넘침 안전): now가 t 이후거나 같으면 true
inline bool timeReached(uint32_t now, uint32_t t) { return static_cast<int32_t>(now - t) >= 0; }

}  // namespace sensors
