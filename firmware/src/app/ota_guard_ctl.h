// OTA 자동 복구, 기기 쪽 (판단은 lib/ota_guard). AQ_HAS_OTA 빌드에서만 동작. 보드에서 되돌아오는 것 확인 2026-12-28 (aqmon-f9d0, 초안 기준)
// 확정 기준은 lib/ota_guard/ota_guard.h 머리 (사용자 2026-12-28 확정)
#pragma once
#include <stdint.h>

#include "ota_guard.h"

namespace app {
// setup 맨 앞: 확인 전이면 3분 타이머 시작 (esp_timer, setup·loop가 멈춰도 동작). Wi-Fi 이벤트로 무선 동작 증거를 모음
void otaGuardBegin(const char* version);
// loop마다 (loop가 돈다 = setup을 마침). 메모리·Wi-Fi 기능이 정상인 채 60초면 확정
//   wifi_wanted = 사용자 Wi-Fi 켬, radio_off = 원격 제어로 무선을 잠깐 끔 (그동안 따로 검색 안 함), ap_active = 설정 모드
void otaGuardPoll(uint32_t now_ms, bool wifi_wanted, bool wifi_connected, bool radio_off, bool ap_active);
void otaGuardConfirm();  // 바로 확정 (새 OTA를 받기 시작함 = 통신이 되는 펌웨어)
const char* otaSlot();   // "app0" / "app1"
bool otaPending();
const otag::Record& otaRecord();
bool otaRevertedThisBoot();  // 이번 부팅이 되돌아온 부팅 (점검 기록 한 줄)
// 되돌림 화면 안내: 아직 안 보였으면 되돌린 버전을 돌려주고 '보임'으로 저장 (다시 켜도 안 나옴). 없으면 nullptr
const char* otaTakeRevertNotice();
}  // namespace app
