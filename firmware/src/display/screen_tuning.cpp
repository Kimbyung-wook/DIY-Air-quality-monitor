// 측정 설정·화면 칩 (개발자 메뉴, 사용자 2026-12-27, UI_DESIGN.md §3.3)
#include "screen_pages.h"

#include <stdio.h>

#include "font_text.h"

namespace screen {

namespace L = ui::layout;
using lgfx::middle_center;
using lgfx::middle_left;
using lgfx::middle_right;

namespace {

ui::Rect shifted(ui::Rect r, int scroll) {
  r.y -= scroll;
  return r;
}

}  // namespace

void drawTuning(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const int top = L::kMenuTop, view = kHeight - top, scroll = ctx.menu->scroll();
  const ui::Tuning& t = ctx.menu->tuning();
  const bool fast = ctx.menu->settings().scd41_fast;
  // 제목줄 밑으로 들어간 줄이 뒤로 버튼과 같이 눌려 보이지 않게
  const TouchView none, touch = ctx.touch.y >= top ? ctx.touch : none;
  c.setClipRect(0, top, kWidth, view);
  for (int g = 0; g < L::kTuneGroupCount; ++g) {
    const int y = L::tuneHeadY(g) - scroll + L::kMenuHeadH / 2, x = 14 + ui::textWidthPx(ui::tuneGroupLabel(g), 14);
    text(c, fontLabel(), kDim, middle_left, 8, y, ui::tuneGroupLabel(g));
    c.drawFastHLine(x, y, kWidth - 8 - x, kGrid);
  }
  for (int i = 0; i < ui::kTuneRows; ++i) {
    const ui::TuneRow row = static_cast<ui::TuneRow>(i);
    const ui::Rect r = shifted(L::tuneRow(i), scroll);
    if (r.y + r.h <= top || r.y >= kHeight) continue;
    const bool fixed = ui::tuneFixed(row), stepper = ui::tuneStepper(row);
    c.fillRoundRect(r.x, r.y, r.w, r.h, 4, !fixed && !stepper && touch.on(r) ? kTilePress : kTile);
    text(c, fontLabel(), fixed ? kFaint : kText, middle_left, 12, r.y + r.h / 2, ui::tuneRowLabel(i));
    char v[24];
    ui::formatTuneValue(v, sizeof v, t, fast, row);
    const uint16_t col = fixed ? kFaint : (ui::tuneChanged(t, fast, row) ? kAccent : kText);  // 바꾼 값은 파랑
    if (stepper) {
      const ui::Rect minus = shifted(L::tuneMinus(i), scroll), plus = shifted(L::tunePlus(i), scroll);
      drawButton(c, minus, "-", touch);
      drawButton(c, plus, "+", touch);
      text(c, fontLabel(), col, middle_center, (minus.x + minus.w + plus.x) / 2, r.y + r.h / 2, v);
    } else {
      text(c, fontLabel(), col, middle_right, kWidth - 12, r.y + r.h / 2, v);
    }
  }
  drawButton(c, shifted(L::kTuneReset, scroll), "모두 기본값 (2초)", touch, holdStyle(kWarn, kHoldWarn));
  c.clearClipRect();
  drawHeader(c, "측정 설정", "메뉴", ctx.touch);
  const int bh = view * view / L::kTuneContentH;
  c.fillRect(kWidth - 3, top + (view - bh) * scroll / (L::kTuneContentH - view), 3, bh, kFaint);
}

void drawPanelChip(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::PanelChoice& e = ctx.menu->panelEdit();
  drawHeader(c, "화면 칩", "메뉴", ctx.touch);
  text(c, fontLabel(), kDim, middle_left, 8, 34, "칩");
  text(c, fontLabel(), kDim, middle_left, 8, 100, "색 반전");
  char now[40];
  snprintf(now, sizeof now, "지금 %s", ctx.snapshot->panel);
  text(c, fontLabel(), kDim, middle_right, kWidth - 8, 34, now);
  // 빌드가 정한 것은 버튼 대신 "빌드에서 고정"
  const bool lp = ctx.menu->panelLocked(), li = ctx.menu->invertLocked();
  for (int i = 0; i < ui::kPanelChoices; ++i) {
    if (!lp) drawButton(c, L::panelButton(i), ui::panelChoiceLabel(i), ctx.touch, selectedStyle(e.panel == i));
    if (!li) drawButton(c, L::invertButton(i), ui::invertChoiceLabel(i), ctx.touch, selectedStyle(e.invert == i));
  }
  if (lp) text(c, fontLabel(), kFaint, middle_left, 8, L::panelButton(0).y + 17, "빌드에서 고정");
  if (li) text(c, fontLabel(), kFaint, middle_left, 8, L::invertButton(0).y + 17, "빌드에서 고정");
  if (lp && li) return;
  text(c, fontLabel(), kText, middle_center, kWidth / 2, 172, "다시 켜진 뒤 [유지]를 누르세요");
  text(c, fontLabel(), kText, middle_center, kWidth / 2, 192, "30초 안에 안 누르면");
  text(c, fontLabel(), kText, middle_center, kWidth / 2, 210, "이전 설정으로 돌아갑니다");
  if (ctx.menu->panelCanApply()) {
    drawButton(c, L::kPanelApply, "재부팅해서 적용 (2초)", ctx.touch, holdStyle(kAccent, kHoldAccent, fontMid()));
  } else {
    text(c, fontLabel(), kDim, middle_center, kWidth / 2, L::kPanelApply.y + L::kPanelApply.h / 2, "바꾼 것 없음");
  }
}

void drawPanelConfirm(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "화면 칩", nullptr, ctx.touch);
  pillText(c, fontMid(), kText, middle_center, kWidth / 2, 56, "이 화면이 잘 보이나요?");
  // 색으로 확인: 반전이 틀리면 바탕이 희고 네모 색이 다름
  static const struct { uint16_t col; const char* name; } k[3] = {{0xF800, "빨강"}, {0x07E0, "초록"}, {0x001F, "파랑"}};
  for (int i = 0; i < 3; ++i) {
    c.fillRect(24 + i * 68, 84, 56, 34, k[i].col);
    text(c, fontLabel(), kText, middle_center, 52 + i * 68, 130, k[i].name);
  }
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 156, "바탕은 검정이어야 합니다");
  drawButton(c, L::kPanelKeep, "유지", ctx.touch, selectedStyle(true));
  char buf[48];
  snprintf(buf, sizeof buf, "%d초 뒤 이전 설정으로 돌아갑니다", ctx.menu->panelConfirmSeconds());
  text(c, fontLabel(), kWarn, middle_center, kWidth / 2, 276, buf);
}

}  // namespace screen
