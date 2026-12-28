// 실험 펌웨어 안전장치 (AQ_OTA_GUARD=1 빌드에서만 내용 있음, 사용자 2026-12-28 "복구가 내 도움 없이도 가능한지가 궁금해")
//   OTA로 올린 새 앱은 '확인 전'으로 부팅. Wi-Fi가 60초 이어지고 켠 지 90초가 지나면 확인함.
//   확인 전에 다시 켜지면 (멈춤·오류·전원) 부트로더가 이전 앱으로 되돌림.
//   5분 안에 확인하지 못하면 타이머가 재시작시켜 되돌아가게 함 (setup이나 loop가 멈춰도 동작).
//   USB로 올린 앱은 '확인 전' 상태가 없어 아무것도 안 함.
#pragma once
#include <stdint.h>

namespace app {
#if defined(AQ_OTA_GUARD) && AQ_OTA_GUARD
void otaGuardBegin();  // setup 맨 앞
void otaGuardPoll(uint32_t now_ms, bool wifi_connected);
bool otaPending();     // OTA로 올린 새 앱이 아직 '확인 전'인지 (claude/ota-guard의 app::otaPending과 같은 이름)
#else
inline bool otaPending() { return false; }  // 자동 복구 없는 빌드: 늘 확인됨
#endif
}  // namespace app
