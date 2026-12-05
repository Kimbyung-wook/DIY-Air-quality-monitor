// 글자 크기 보기 화면: 화면에서 쓰는 글꼴 크기마다 쓰임새 + 예시 글자 (읽기 전용, 끌어 스크롤, REQ-UI-47)
#include "screen_pages.h"

namespace screen {

namespace L = ui::layout;
using lgfx::top_left;
using lgfx::top_right;
using lgfx::middle_left;

namespace {

struct FontRow {
  const char* size;     // 크기 이름
  const char* use;      // 어디서 쓰는지
  const lgfx::IFont* font;
  const char* sample;   // FreeSans(숫자 글꼴)는 ASCII만
};

}  // namespace

void drawFontSizes(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  // 순서·높이는 touch_layout.h kFontRowH (메뉴 스크롤 한계와 같은 값)
  const FontRow rows[L::kFontRowCount] = {
      {"12px", "메뉴 밖만: 단위·눈금", fontSmall(), "온도 23.5°C · PM2.5 12 ug/m³"},
      {"14px", "메뉴·목록·값·안내", fontLabel(), "온도 23.5°C"},
      {"16px", "제목줄·버튼", fontMid(), "온도 23.5°C PM2.5"},
      {"숫자 12pt", "알약 이름·기준 값·AP", &fonts::FreeSansBold12pt7b, "PM2.5 12345678"},
      {"숫자 18pt", "넘칠 때 값·큰 -/+", fontNum(), "23.5 1000 -+"},
      {"숫자 24pt", "메인 값·보정·고도", fontBigNum(), "23.5 420"},
  };
  const int top = L::kListTop, view = kHeight - top, scroll = ctx.menu->scroll();
  drawHeader(c, "글자 크기", "메뉴", ctx.touch);
  c.fillRect(0, 21, kWidth, 16, kTableHead);
  text(c, fontLabel(), kDim, middle_left, 8, 29, "화면 글자 기준 · 끌어서 보기");
  c.setClipRect(0, top, kWidth, view);
  int y = top + 2 - scroll;
  for (int i = 0; i < L::kFontRowCount; ++i) {
    const int h = L::kFontRowH[i];
    if (y + h >= top && y <= kHeight) {
      const FontRow& r = rows[i];
      text(c, fontLabel(), kAccent, top_left, 8, y + 2, r.size);  // 설명 14 (메뉴 안, DEC-UI-41)
      text(c, fontLabel(), kDim, top_right, kWidth - 8, y + 2, r.use);
      text(c, r.font, kText, top_left, 8, y + 19, r.sample);
      if (i == 1) {  // 14 줄: 옛 굵은 글자 자리의 알약 반전도 보임 (DEC-UI-42)
        c.setFont(r.font);
        pillText(c, fontLabel(), kText, top_left, 8 + c.textWidth(r.sample) + 8, y + 18, "강조 알약");
      }
      c.drawFastHLine(4, y + h - 1, kWidth - 8, kGrid);
    }
    y += h;
  }
  c.clearClipRect();
  const int total = L::kFontContentH;
  if (total > view) {
    const int bh = view * view / total < 20 ? 20 : view * view / total;
    c.fillRect(kWidth - 3, top + (view - bh) * scroll / (total - view), 3, bh, kFaint);
  }
}

}  // namespace screen
