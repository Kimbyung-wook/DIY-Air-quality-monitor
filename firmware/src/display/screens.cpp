// 메뉴·터치 보정 화면과 drawPage (UI_DESIGN.md §3.3). 다른 화면은 screen_pages.h의 파일별로. 좌표는 touch_layout.h = 시뮬레이터와 같음
#include "screens.h"

#include <stdio.h>

#include "screen_pages.h"
#include "ui_logic.h"

namespace screen {

namespace {

namespace L = ui::layout;
using lgfx::middle_center;
using lgfx::middle_left;
using lgfx::middle_right;

// --- 메뉴 (§3.3) ------------------------------------------------------------------

void drawMenu(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  drawHeader(c, "메뉴", "메인", ctx.touch);
  for (int i = 0; i < static_cast<int>(ui::MenuItem::kCount); ++i) {
    const auto item = static_cast<ui::MenuItem>(i);
    const ui::Rect r = L::menuRow(i);
    c.fillRoundRect(r.x, r.y, r.w, r.h, 4, ctx.touch.on(r) ? kTilePress : kTile);
    text(c, fontLabel(), kText, middle_left, 12, r.y + 14, ui::menuLabel(item));

    char right[24] = ">";
    uint16_t rc = kDim;
    if (item == ui::MenuItem::Wifi) {
      snprintf(right, sizeof right, "%s >", s.wifi_connected ? "연결됨" : "끊김");
      rc = s.wifi_connected ? kOk : kDanger;
    } else if (item == ui::MenuItem::Altitude) {
      snprintf(right, sizeof right, "%d m >", ctx.menu->settings().altitude_m);
    }
    text(c, fontSmall(), rc, middle_right, kWidth - 12, r.y + 14, right);
  }
}

void drawTouchCal(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "터치 보정", "메뉴", ctx.touch);
  const char* lines[] = {"[시작]을 누르면 네 모서리에", "차례로 화살표가 나옵니다.", "화살표 끝을 펜이나 손톱으로",
                         "정확히 눌러 주세요.", "", "보정값은 바로 저장됩니다.",
                         "터치가 어긋나 메뉴를 못 쓰면", "보드의 BOOT 버튼을 2초 누르세요."};
  for (int i = 0; i < 8; ++i)
    text(c, fontSmall(), i >= 6 ? kWarn : kText, middle_center, kWidth / 2, 50 + i * 20, lines[i]);
  drawButton(c, L::kTouchCalStart, "시작", ctx.touch, selectedStyle(true));
}

}  // namespace

void drawPage(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  if (ctx.menu->page() != ui::Page::Main) c.fillScreen(kBg);
  switch (ctx.menu->page()) {
    case ui::Page::Main: drawMain(c, ctx); break;
    case ui::Page::Graph: drawGraph(c, ctx); break;
    case ui::Page::Menu: drawMenu(c, ctx); break;
    case ui::Page::Sensors: drawSensors(c, ctx); break;
    case ui::Page::I2cScan: drawI2c(c, ctx); break;
    case ui::Page::Thresholds: drawThresholds(c, ctx); break;
    case ui::Page::ThrEdit: drawThrEdit(c, ctx); break;
    case ui::Page::TouchCal: drawTouchCal(c, ctx); break;
    case ui::Page::Wifi: drawWifi(c, ctx); break;
    case ui::Page::Display: drawDisplay(c, ctx); break;
    case ui::Page::Sleep: drawSleep(c, ctx); break;
    case ui::Page::MainLayout: drawMainLayout(c, ctx); break;
    case ui::Page::Co2Set: drawCo2Set(c, ctx); break;
    case ui::Page::Co2Confirm: drawCo2Confirm(c, ctx); break;
    case ui::Page::Altitude: drawAltitude(c, ctx); break;
    case ui::Page::Token: drawToken(c, ctx); break;
    case ui::Page::Info: drawInfo(c, ctx); break;
  }
}

}  // namespace screen
