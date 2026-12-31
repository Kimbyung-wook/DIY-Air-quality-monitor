// 기기 이름·토큰·리셋 이유·센서 키·남은 시간 글자 (net_logic.h 중 주제별 파일에 안 든 것, 리팩토링 3단계에서 나눔)
#include "net_logic.h"

#include <stdio.h>

namespace net {

void makeToken(const uint8_t rnd[16], char out[33]) {
  static const char kHex[] = "0123456789abcdef";
  for (int i = 0; i < 16; ++i) {
    out[2 * i] = kHex[rnd[i] >> 4];
    out[2 * i + 1] = kHex[rnd[i] & 15];
  }
  out[32] = '\0';
}

const char* resetReasonKey(int r) {
  static const char* const k[] = {"unknown", "poweron", "external", "software", "panic", "int_wdt",
                                  "task_wdt", "wdt", "deepsleep", "brownout", "sdio"};
  return (r >= 0 && r < static_cast<int>(sizeof k / sizeof k[0])) ? k[r] : "unknown";
}

bool isBrownout(int r) { return r == 9; }
bool isWatchdog(int r) { return r == 5 || r == 6 || r == 7; }

void apName(const uint8_t mac[6], char out[12]) { snprintf(out, 12, "AQMON-%02X%02X", mac[4], mac[5]); }
void deviceId(const uint8_t mac[6], char out[5]) { snprintf(out, 5, "%02x%02x", mac[4], mac[5]); }
void deviceHostname(const uint8_t mac[6], char out[11]) { snprintf(out, 11, "aqmon-%02x%02x", mac[4], mac[5]); }

const char* sensorKey(int id) {
  static const char* const k[ui::kSensorCount] = {"sen68", "scd41", "sht45", "ze07"};
  return (id >= 0 && id < ui::kSensorCount) ? k[id] : "?";
}

const char* sensorStateKey(ui::SensorState s) {
  switch (s) {
    case ui::SensorState::Ok: return "ok";
    case ui::SensorState::Warmup: return "warmup";
    case ui::SensorState::Error: return "error";
    default: return "missing";
  }
}

void formatMinSec(char* out, size_t cap, int32_t seconds) {
  if (cap == 0) return;
  if (seconds < 0) seconds = 0;
  snprintf(out, cap, "%ld:%02ld", static_cast<long>(seconds / 60), static_cast<long>(seconds % 60));
}

}  // namespace net
