// 화면 그리기 공통 도구: 버튼·제목줄·[-] 값 [+]·하위 화면 줄 (UI_DESIGN.md §2)
#include "draw_util.h"

#include <stdio.h>

namespace screen {

namespace L = ui::layout;

void setPalette(lgfx::LGFX_Sprite& c, bool pure_rgb) {
  for (int i = 0; i < kInkCount; ++i) c.setPaletteColor(i, kPalette565[i]);
  if (!pure_rgb) return;
  c.setPaletteColor(kPureRed, static_cast<uint16_t>(0xF800));
  c.setPaletteColor(kPureGreen, static_cast<uint16_t>(0x07E0));
  c.setPaletteColor(kPureBlue, static_cast<uint16_t>(0x001F));
}

bool createCanvas(lgfx::LGFX_Sprite& c) {
  c.setColorDepth(lgfx::palette_4bit);
  if (c.createSprite(kWidth, kHeight) == nullptr) return false;
  if (!c.hasPalette()) {  // 팔레트 48바이트를 못 잡음: 색을 못 정하므로 버퍼도 안 씀
    c.deleteSprite();
    return false;
  }
  setPalette(c, false);
  return true;
}

void drawButton(lgfx::LGFX_Sprite& c, const ui::Rect& r, const char* label, const TouchView& t,
                const ButtonStyle& st) {
  const bool on = t.on(r);
  const Ink fill = on ? (st.press_fill ? st.press_fill : kTilePress) : st.fill;
  if (fill != 0) c.fillRoundRect(r.x, r.y, r.w, r.h, 5, fill);
  c.drawRoundRect(r.x, r.y, r.w, r.h, 5, st.stroke);
  if (st.hold && on && t.hold > 0.0f) {  // 2초 누름 진행 막대 (버튼 안을 왼쪽부터 채움)
    const int w = static_cast<int>((r.w - 2) * (t.hold > 1.0f ? 1.0f : t.hold));
    c.fillRect(r.x + 1, r.y + 1, w, r.h - 2, st.hold_color);
  }
  text(c, st.font ? st.font : fontMid(), st.color, lgfx::middle_center, r.x + r.w / 2, r.y + r.h / 2 + 1, label);
}

void drawHeader(lgfx::LGFX_Sprite& c, const char* title, const char* back_label, const TouchView& t) {
  c.fillRect(0, 0, kWidth, L::kBarH, kBar);
  if (back_label != nullptr) {
    char buf[24];
    snprintf(buf, sizeof buf, "< %s", back_label);
    text(c, fontLabel(), t.on(L::kBack) ? kAccent : kText, lgfx::middle_left, 5, 10, buf);  // 14 (DEC-UI-41, 그래프 제목줄도 같음)
  }
  text(c, fontMid(), kText, lgfx::middle_center, kWidth / 2, 10, title);  // 제목 16 (2026-12-05)
}

namespace {
struct PillBox { int h, r, pad, w; };
PillBox pillBox(lgfx::LGFX_Sprite& c, const lgfx::IFont* f, const char* s) {
  c.setFont(f);
  PillBox b;
  b.h = c.fontHeight() + 4;
  b.r = b.h / 2;
  b.pad = b.r - 2;
  b.w = c.textWidth(s) + 2 * b.pad;
  return b;
}
}  // namespace

int pillWidth(lgfx::LGFX_Sprite& c, const lgfx::IFont* f, const char* s) { return pillBox(c, f, s).w; }

int pillText(lgfx::LGFX_Sprite& c, const lgfx::IFont* f, Ink box, lgfx::textdatum_t d, int x, int y,
             const char* s) {
  const PillBox b = pillBox(c, f, s);
  const int h_align = d & 3;  // 0 left, 1 center, 2 right
  const int v_align = d & 12; // 0 top, 4 middle
  const int left = h_align == 1 ? x - b.w / 2 : h_align == 2 ? x - b.w : x;
  const int top = v_align == 4 ? y - b.h / 2 : y;
  c.fillRoundRect(left, top, b.w, b.h, b.r, box);
  text(c, f, kBg, lgfx::middle_center, left + b.w / 2, top + b.h / 2, s);
  return b.w;
}

// [-] 값 [+] (화면 밝기·유지 시간·취침 시각). 값은 알약 없이 큰 글씨 (사용자 2026-12-05, DEC-UI-42 보완)
void stepperText(lgfx::LGFX_Sprite& c, const ui::Rect& minus, const ui::Rect& plus, const char* value,
                 const TouchView& t, const lgfx::IFont* font) {
  ButtonStyle st;
  st.font = fontMid();
  drawButton(c, minus, "-", t, st);
  drawButton(c, plus, "+", t, st);
  text(c, font ? font : fontMid(), kText, lgfx::middle_center, (minus.x + minus.w + plus.x) / 2, minus.y + minus.h / 2 + 1,
       value);
}

void stepper(lgfx::LGFX_Sprite& c, const ui::Rect& minus, const ui::Rect& plus, int value, const TouchView& t) {
  char buf[12];
  snprintf(buf, sizeof buf, "%d", value);
  stepperText(c, minus, plus, buf, t, &fonts::FreeSansBold12pt7b);  // 숫자만: 두 버튼 사이 56px 안 ("100" 약 40px)
}

void drawEntryRow(lgfx::LGFX_Sprite& c, const ui::Rect& r, const char* label, const char* right,
                  Ink right_color, const TouchView& t) {
  c.fillRoundRect(r.x + 4, r.y + 2, r.w - 8, r.h - 4, 4, t.on(r) ? kTilePress : kTile);
  text(c, fontMid(), kText, lgfx::middle_left, 12, r.y + r.h / 2, label);  // 16 (사용자 2026-12-05)
  text(c, fontMid(), right_color, lgfx::middle_right, kWidth - 10, r.y + r.h / 2, right);
}

}  // namespace screen
