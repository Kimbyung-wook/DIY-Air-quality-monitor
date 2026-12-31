// SmartThings Device SDK 2.4.2 직접 연결 (DEC-NET-15, 블루투스 뺀 판). 직결 빌드(AQ_ST_DIRECT)에서만 내용이 있음.
// 시작은 연결 방식 판단(app/st_mode_ctl, DEC-NET-16)이 start()로, 또는 시리얼 'st start'. 접속은 st_device_init (등록 값이 있을 때만)
#pragma once
#include <stdint.h>

#include "st_select.h"  // st_mode::Run·StartResult

namespace ui { struct Snapshot; }

namespace st_direct {
#if defined(AQ_ST_DIRECT) && AQ_ST_DIRECT
// 시리얼 'st ...' 줄 (앞의 "st "를 뗀 나머지). set·show·clear·start·stop·status
void command(const char* args);
// 연결돼 있으면 바뀐 값만 보냄 (항목마다 최소 60초, 분당 40개 안, lib/st_cloud)
void publish(const ui::Snapshot& s, uint32_t now);
// 연결 방식 고르기 (app/st_mode_ctl, 사용자 2026-12-28)
bool credReady();                    // 등록 값이 다 있는지 (저장값을 한 번 읽어 기억, st set·clear 때 다시)
st_mode::StartResult start();        // 시작 시도 (Wi-Fi·등록 값 확인 → st_device_init → st_conn_start). 이미 시작했으면 Ok
st_mode::Run run();                  // SDK 실행 상태
void setAutoSend(bool on);           // 연결 방식 판단이 보내기를 켬·끔 ('st stop'은 따로: 둘 다 켜져야 보냄)
#endif
}  // namespace st_direct
