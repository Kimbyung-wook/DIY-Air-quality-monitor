// NVS(Preferences)·LittleFS 어댑터. 형식·검사는 lib/settings, lib/history (native 테스트)
#pragma once

#include <stdint.h>

#include "config.h"
#include "graph_history.h"

namespace storage {

// --- 설정 (NVS "aqcfg"/"blob_e", AES-256-GCM, NET-03) ---
// 없거나 깨졌거나 복호화 실패면 false (*c는 기본값 → Wi-Fi 없음 → 설정 모드). 예전 평문 "blob"은 읽고 암호화로 옮김
bool loadConfig(cfg::Config* c);
bool saveConfig(const cfg::Config& c);

// --- 부팅 기록 (NVS "aqboot") ---
struct BootInfo {
  int reason = 0;               // esp_reset_reason()
  uint32_t boot_count = 0;
  uint32_t brownout_count = 0;
  uint32_t watchdog_count = 0;
};
BootInfo recordBoot(int reason);

// --- 터치 보정 (NVS "aqtouch"/"cal", env:tfttest와 같은 형식) ---
bool loadTouchCal(uint16_t cal[8]);
bool saveTouchCal(const uint16_t cal[8]);

// --- 그래프 기록 (LittleFS /h24.bin, /h30.bin, DATA-01) ---
bool historyBegin();                      // 마운트 (처음이면 포맷)
int historyRestore(hist::Recorder& r);    // 읽은 기록 수
bool historyAppend(int period, const hist::Record& rec);
void historyErase();                      // 기록 지우기 (지금은 메뉴 없음, 시리얼 명령용)

}  // namespace storage
