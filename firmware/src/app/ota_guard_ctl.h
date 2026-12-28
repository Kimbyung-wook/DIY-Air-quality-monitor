// OTA 자동 복구, 기기 쪽 (판단은 lib/ota_guard). AQ_HAS_OTA 빌드에서만 동작. 보드에서 되돌아오는 것 확인 2026-12-28 (aqmon-f9d0)
#pragma once
#include <stdint.h>

#include "ota_guard.h"

namespace app {
void otaGuardBegin(const char* version);  // setup 맨 앞: 확인 전이면 5분 타이머 시작 (setup·loop가 멈춰도 동작)
void otaGuardPoll(uint32_t now_ms, bool wifi_wanted, bool wifi_connected);
void otaGuardConfirm();  // 바로 확정 (새 OTA를 받기 시작함 = 통신이 되는 펌웨어)
const char* otaSlot();   // "app0" / "app1"
bool otaPending();
const otag::Record& otaRecord();
}  // namespace app
