// exp/st-sdk24: SmartThings Device SDK 2.4.2 직접 연결 (용량 실측용, main에 합치지 않음)
// AQ_ST_SDK=1 빌드에서만 내용이 있음. 자동으로 시작하지 않음: begin()을 불러야 BLE 온보딩·MQTT 시작
#pragma once
#include <stdint.h>

namespace ui { struct Snapshot; }

namespace st_direct {
#if defined(AQ_ST_SDK) && AQ_ST_SDK
// 런타임 스위치 (기본 false, 아무도 켜지 않음). volatile이라 컴파일러가 begin() 호출을 지우지 못함 → 링크 크기가 실제와 같음
extern volatile bool g_enable;
bool begin();                                       // st_conn_init → capability 핸들 → st_conn_start
void publish(const ui::Snapshot& s, uint32_t now);  // 연결돼 있으면 60초마다 값 보내기
#endif
}  // namespace st_direct
