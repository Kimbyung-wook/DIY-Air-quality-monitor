// exp/st-sdk24: SmartThings Device SDK 2.4.2 직접 연결 (실험, main에 합치지 않음)
// AQ_ST_SDK=1 빌드에서만 내용이 있음. 자동으로 시작하지 않음: 시리얼 'st start'로만 (AQ_ST_NOBT 판은 st_device_init)
#pragma once
#include <stdint.h>

#include "st_select.h"  // st_mode::Run·StartResult

namespace ui { struct Snapshot; }

namespace st_direct {
#if defined(AQ_ST_SDK) && AQ_ST_SDK
#if !defined(AQ_ST_NOBT) || !AQ_ST_NOBT
// BLE 온보딩 판 (용량 측정용). 런타임 스위치 기본 false: volatile이라 begin() 호출이 링크에서 빠지지 않음
extern volatile bool g_enable;
bool begin();  // st_conn_init → capability 핸들 → st_conn_start (BLE 온보딩)
#endif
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
