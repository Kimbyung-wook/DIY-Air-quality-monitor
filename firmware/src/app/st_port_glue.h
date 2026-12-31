// SmartThings SDK 2.4 port 층과 우리 펌웨어 잇기 (직결 빌드 AQ_ST_DIRECT에서만 내용 있음, DEC-NET-15)
//   stPortBegin(): 비밀 항목 감싸기 훅 등록 (SDK 시작 = st_conn_init 전에)
//   stPortPoll(): loop마다. 우리 Wi-Fi·시계 상태를 SDK 쪽에 넘기고, SDK가 재부팅을 요청했으면 true
//                 → 부르는 쪽이 우리 reboot() (설정·점검 기록·시각 저장 뒤 재시작)
#pragma once

#include <stdint.h>

namespace app {

#if defined(AQ_ST_DIRECT) && AQ_ST_DIRECT
void stPortBegin();
bool stPortPoll(uint32_t now_ms, bool wifi_enabled);
#endif

}  // namespace app
