// 공통 도구(버튼·제목줄·상태바)와 메인 화면 (UI_DESIGN.md §2, §3.1)
#include <stdio.h>

#include "screens.h"
#include "ui_logic.h"

namespace screen {

namespace L = ui::layout;

void drawButton(lgfx::LGFX_Sprite& c, const ui::Rect& r, const char* label, const TouchView& t,
                const ButtonStyle& st) {
  const bool on = t.on(r);
  const uint16_t fill = on ? kTilePress : st.fill;
  if (fill != 0) c.fillRoundRect(r.x, r.y, r.w, r.h, 5, fill);
  c.drawRoundRect(r.x, r.y, r.w, r.h, 5, st.stroke);
  if (st.hold && on && t.hold > 0.0f) {  // 2초 누름 진행 막대 (버튼 안을 왼쪽부터 채움)
    const int w = static_cast<int>((r.w - 2) * (t.hold > 1.0f ? 1.0f : t.hold));
    c.fillRect(r.x + 1, r.y + 1, w, r.h - 2, st.hold_color);
  }
  text(c, st.font ? st.font : fontLabel(), st.color, lgfx::middle_center, r.x + r.w / 2, r.y + r.h / 2 + 1, label);
}

void drawHeader(lgfx::LGFX_Sprite& c, const char* title, const char* back_label, const TouchView& t) {
  c.fillRect(0, 0, kWidth, L::kBarH, kBar);
  if (back_label != nullptr) {
    char buf[24];
    snprintf(buf, sizeof buf, "< %s", back_label);
    text(c, fontSmall(), t.on(L::kBack) ? kAccent : kText, lgfx::middle_left, 5, 10, buf);
  }
  text(c, &fonts::efontKR_12_b, kText, lgfx::middle_center, kWidth / 2, 10, title);
}

// 상태바: Wi-Fi RSSI(dBm), 허브 연결, 5V 전압 (REQ-UI-01)
void drawStatusBar(lgfx::LGFX_Sprite& c, const ui::Snapshot& s) {
  c.fillRect(0, 0, kWidth, L::kBarH, kBar);
  char buf[24];
  if (s.wifi_connected) snprintf(buf, sizeof buf, "Wi-Fi %d dBm", s.wifi_rssi);
  else snprintf(buf, sizeof buf, "Wi-Fi 끊김");
  text(c, fontSmall(), s.wifi_connected ? kText : kDanger, lgfx::middle_left, 4, 10, buf);

  text(c, fontSmall(), s.hub_online ? kOk : kDim, lgfx::middle_center, 128, 10,
       s.hub_online ? "허브 OK" : (s.demo ? "데모" : "허브 --"));

  char v[12];
  ui::formatFixed(v, sizeof v, s.v5, 2);
  snprintf(buf, sizeof buf, "5V %sV", v);
  const bool bad = !isnan(s.v5) && (s.v5 < 4.75f || s.v3v3_sensor < 3.2f || s.v3v3_sensor > 3.4f);
  text(c, fontSmall(), isnan(s.v5) ? kDim : (bad ? kWarn : kText), lgfx::middle_right, kWidth - 4, 10, buf);
}

namespace {

uint16_t levelColor(ui::Level l) {
  switch (l) {
    case ui::kLevelDanger: return kDanger;
    case ui::kLevelWarn: return kWarn;
    default: return kText;
  }
}

}  // namespace

// 메인: 타일 2열 5행 (값 크게, 이름·단위는 오른쪽 위에 작게) + 아래 가동시간·[메뉴]
void drawMain(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  c.fillScreen(kBg);
  drawStatusBar(c, s);

  for (int i = 0; i < ui::kItemCount; ++i) {
    const ui::Rect r = L::tileRect(i);
    const ui::ItemInfo& info = ui::itemInfo(i);
    const float v = ui::itemValue(s, i);
    c.fillRoundRect(r.x, r.y, r.w, r.h, 4, ctx.touch.on(r) ? kTilePress : kTile);

    char num[16];
    ui::formatFixed(num, sizeof num, v, info.decimals);
    const uint16_t col = isnan(v) ? kFaint : levelColor(ctx.levels->level(i));
    text(c, fontNum(), col, lgfx::middle_left, r.x + 6, r.y + r.h / 2 + 2, num);
    text(c, fontSmall(), kDim, lgfx::middle_right, r.x + r.w - 5, r.y + 16, info.label);
    text(c, fontTiny(), kFaint, lgfx::middle_right, r.x + r.w - 5, r.y + 36, info.unit);
  }

  c.fillRect(0, L::kMainFooterY, kWidth, kHeight - L::kMainFooterY, kBar);
  char up[16], buf[24];
  ui::formatUptime(up, sizeof up, s.uptime_s);
  snprintf(buf, sizeof buf, "up %s", up);
  text(c, fontSmall(), kDim, lgfx::middle_left, 6, 307, buf);
  text(c, fontSmall(), ctx.touch.on(L::kMenuButton) ? kAccent : kText, lgfx::middle_right, 234, 307, "메뉴 ≡");
}

}  // namespace screen
