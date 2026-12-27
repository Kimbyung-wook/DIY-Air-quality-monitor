// 원격 제어 (개발자 메뉴 › 기타, 사용자 2026-12-27, UI_DESIGN.md §3.3)
#include "screen_pages.h"

#include "font_text.h"

namespace screen {

namespace L = ui::layout;
using lgfx::middle_center;
using lgfx::middle_left;
using lgfx::middle_right;

uint16_t remoteColor(const ui::Menu& m) { return m.remote().n > 0 ? kOk : (m.remoteAllowed() ? kAccent : kDim); }

void drawRemote(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Menu& m = *ctx.menu;
  const ui::RemoteView& v = m.remote();
  drawHeader(c, "원격 제어", "메뉴", ctx.touch);
  drawButton(c, L::kRemoteDeny, "금지", ctx.touch, selectedStyle(!m.remoteAllowed()));
  drawButton(c, L::kRemoteAllow, "허용", ctx.touch, selectedStyle(m.remoteAllowed()));
  int y = 84;
  for (const char* s : ui::kRemoteNote) {
    text(c, fontLabel(), kDim, middle_left, 8, y, s);
    y += 16;
  }
  c.drawFastHLine(8, L::kRemoteListY - 22, kWidth - 16, kGrid);
  text(c, fontLabel(), kDim, middle_left, 8, L::kRemoteListY - 10, "지금 동작");
  if (v.n <= 0) {
    text(c, fontLabel(), kDim, middle_right, kWidth - 8, L::kRemoteListY - 10, "없음");
    return;
  }
  for (int i = 0; i < v.n; ++i) {
    const int ry = L::kRemoteListY + i * L::kRemoteListH + L::kRemoteListH / 2;
    char buf[24];
    text(c, fontLabel(), kOk, middle_left, 8, ry, v.item[i].name);
    ui::formatRemoteLeft(buf, sizeof buf, v.item[i].left_s);
    text(c, fontLabel(), kText, middle_right, kWidth - 8, ry, buf);
  }
  drawButton(c, L::kRemoteStop, "지금 멈추기", ctx.touch, selectedStyle(true));
}

}  // namespace screen
