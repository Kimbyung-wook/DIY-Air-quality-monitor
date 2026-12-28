// 화면별 그리기 함수 (src/display 안에서만 씀). drawPage(screens.cpp)가 현재 페이지에 맞춰 고름
//   screen_graph.cpp    그래프 (UI_DESIGN.md §3.2)
//   screen_sensors.cpp  센서 값 확인·I2C ID 스캔 (§3.5, §3.3)
//   screen_settings.cpp 경고 기준·화면·취침 모드·메인 화면 구성·CO2 보정·설치 고도 (§3.4, §3.3)
//   screen_net.cpp      Wi-Fi·허브 연결 (§3.6)
//   screen_st.cpp       스마트싱스 연결 방식·직결 상태·API 토큰 (직결 SDK 빌드)
//   screen_info.cpp     기기 정보
//   screen_functions.cpp 센서 기능 목록과 하위 화면 (§3.3, 0.4.1)
//   screen_log.cpp      시각 설정·점검 기록 ·기록 보기 (§3.3)
//   screens.cpp         메뉴·터치 보정·drawPage
#pragma once

#include "screens.h"
#include "sensor_functions.h"
#include "ui_logic.h"

namespace screen {

void drawGraph(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawVoltageGraph(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawSensors(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawI2c(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawThresholds(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawThrEdit(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawTuning(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawRemote(lgfx::LGFX_Sprite& c, const PageContext& ctx);
uint16_t remoteColor(const ui::Menu& m);  // 메뉴 줄: 금지 회색 / 허용 파랑 / 제어 중 초록
void drawPanelChip(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawPanelConfirm(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawOffsets(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawOffsetEdit(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawDisplay(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawMainLayout(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawSleep(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawCo2Set(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawCo2Confirm(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawAltitude(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawWifi(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawToken(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawStMode(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawStDirect(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawApiToken(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawInfo(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawFontSizes(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawReboot(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawRevertNotice(lgfx::LGFX_Sprite& c, const char* version);  // OTA 되돌림 안내 상자 (drawPage 마지막)
void drawClock(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawEventLog(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawEventLogView(lgfx::LGFX_Sprite& c, const PageContext& ctx);
uint16_t logStateColor(ui::LogState s);  // 꺼짐 회색 · 기록 중 초록 · 중지됨 파랑
void drawFunctionList(lgfx::LGFX_Sprite& c, const PageContext& ctx);  // 센서 기능 목록
void drawFunctionPage(lgfx::LGFX_Sprite& c, const PageContext& ctx);  // 그 아래 화면 7개 (ui::isFnPage)

// 메뉴 통신 두 줄·Wi-Fi 화면·허브 연결 화면이 같이 쓰는 연결 상태 (사용자 2026-12-25). drawPage가 그릴 때마다 대기 시간을 갱신
ui::LinkStatus wifiLink(const PageContext& ctx);
ui::LinkStatus hubLink(const PageContext& ctx);
// 상태 색: 꺼짐 회색(kDim) · 켜짐 파랑(kAccent) · 설정 필요·연결 안 됨 빨강(kDanger) · 연결됨 초록(kOk)
uint16_t linkColor(ui::LinkStatus st);

}  // namespace screen
