// 화면 그리기 (UI_DESIGN.md §3). 현재 페이지는 ui::Menu가 정하고 drawPage가 골라 그린다.
#pragma once

#include "alert.h"
#include "draw_util.h"
#include "graph_history.h"
#include "items.h"
#include "menu.h"

namespace screen {

// I2C ID 스캔 화면 (UI-13). 드라이버 sensors::I2cScanResult를 main.cpp가 옮겨 담음
struct I2cView {
  bool done = false;            // 한 번이라도 스캔했는지
  bool driver = false;          // 드라이버 연결됨 (아니면 "센서 드라이버 없음")
  struct Dev {
    uint8_t addr = 0;
    const char* name = "";
    bool found = false;
    char id[48] = "";
  } dev[3];
  uint8_t extra[8] = {};        // 예상 밖 주소
  int n_extra = 0;
  uint32_t recoveries = 0;
};

// 기기 정보 화면의 추가 줄
struct InfoView {
  const char* reset_reason = "?";
  uint32_t boot_count = 0;
  uint32_t brownout_count = 0;
};

struct PageContext {
  const ui::Snapshot* snapshot;
  const ui::Menu* menu;
  const hist::Recorder* history;   // 1시간/24시간/30일 기록
  const ui::LevelTracker* levels;  // 항목별 경고·위험 (히스테리시스 적용)
  const char* token;               // API 토큰 (없으면 nullptr)
  const I2cView* i2c;
  const InfoView* info;
  TouchView touch;
};

// 센서 값 화면 내용 높이 (스크롤 한계, Menu::setScrollContentHeight)
int sensorsContentHeight();

void drawStatusBar(lgfx::LGFX_Sprite& c, const ui::Snapshot& s);
void drawMain(lgfx::LGFX_Sprite& c, const PageContext& ctx);
void drawPage(lgfx::LGFX_Sprite& c, const PageContext& ctx);

}  // namespace screen
