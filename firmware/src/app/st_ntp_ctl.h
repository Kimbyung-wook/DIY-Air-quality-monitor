// 직결 NTP (DEC-NET-17, 사용자 2026-12-28 "NTP 서버 요청이 그닥 맘에 들진 않지만.. 그렇게 일단 해보자"). 판단은 lib/st_ntp
//   직결 빌드(AQ_ST_DIRECT)에서만. 직결이 없는 빌드에는 이 파일의 코드·서버 이름이 아예 안 들어감 (st_ntp_ctl.cpp 전체가 #if)
#pragma once

#include <stdint.h>

#if defined(AQ_ST_DIRECT) && AQ_ST_DIRECT
namespace app {
namespace stntpio {
// 요청 시작 (따로 태스크: DNS·UDP를 기다려도 loop는 안 멈춤). 이미 요청 중이면 false
bool begin(uint32_t build_epoch);
// 결과: 0 = 아직(또는 요청 없음), 1 = 성공 (*epoch_now = 받은 시각 + 받은 뒤 지난 초), -1 = 실패 (두 서버 다)
int poll(uint32_t now_ms, uint32_t* epoch_now);
// 방금 성공한 답의 밀림 학습 표본 (답을 받은 순간의 단조 시계 ↔ 실제 시각). 왕복이 길었으면 false
bool driftSample(double* mono_s, double* ref_s);
const char* lastServer();  // 성공한 서버 이름 (점검·로그)
}  // namespace stntpio
}  // namespace app
#endif
