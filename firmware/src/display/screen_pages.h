// 화면별 그리기 함수 (src/display 안에서만 씀). drawPage(screens.cpp)가 현재 페이지에 맞춰 고름
//   screen_graph.cpp    그래프 (UI_DESIGN.md §3.2)
//   screen_sensors.cpp  센서 값 확인·I2C ID 스캔 (§3.5, §3.3)
//   screen_settings.cpp 경고 기준·화면·취침 모드·메인 화면 구성·CO2 보정·설치 고도 (§3.4, §3.3)
//   screen_net.cpp      Wi-Fi·API 토큰 (§3.6)
//   screen_info.cpp     기기 정보
//   screens.cpp         메뉴·터치 보정·drawPage
#pragma once

#include "screens.h"

namespace screen {

void drawGraph(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawSensors(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawI2c(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawThresholds(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawThrEdit(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawDisplay(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawMainLayout(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawSleep(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawCo2Set(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawCo2Confirm(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawAltitude(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawWifi(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawToken(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawInfo(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawFontSizes(lgfx::LGFX_Sprite& c, const PageContext& ctx);

}  // namespace screen
