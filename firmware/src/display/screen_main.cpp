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

// Wi-Fi 아이콘: 아래 가운데 점 + 위로 퍼지는 호 3개. bars 개수만큼 밝게, 끊김(-1)이면 회색 + 굵은 빨간 사선
void drawWifiIcon(lgfx::LGFX_Sprite& c, int x, int y, int bars) {
  const int cx = x + 8, cy = y + 15;  // 16×16 상자 안 아래 가운데
  const uint16_t on = bars >= 0 ? kOk : kFaint;  // 연결되면 허브 아이콘처럼 초록, 세기는 켜진 호 개수로
  c.fillCircle(cx, cy - 1, 2, bars >= 0 ? on : kFaint);
  for (int k = 1; k <= 3; ++k) {
    const int r1 = 3 + k * 4;
    c.fillArc(cx, cy, r1 - 2, r1, 225, 315, bars >= k ? on : kFaint);
  }
  if (bars < 0) c.drawWideLine(x + 2, y + 16, x + 18, y + 1, 1.5f, kDanger);  // 끊김: 굵은 빨간 사선 하나
}

// 허브 아이콘: 작은 집 모양 (지붕 + 몸통). 마지막 폴링이 최근이면 초록, 아니면 회색 (REQ-UI-01, DEC-NET-05)
void drawHubIcon(lgfx::LGFX_Sprite& c, int x, int y, bool online) {
  const uint16_t col = online ? kOk : kFaint;
  c.fillTriangle(x, y + 8, x + 7, y + 2, x + 14, y + 8, col);
  c.fillRect(x + 2, y + 8, 11, 8, col);
  c.fillRect(x + 6, y + 11, 3, 5, kBar);  // 문
}

// 상태바 (REQ-UI-01, DEC-UI-28·30): 왼쪽 Wi-Fi·허브 아이콘, 가운데 시계 HH:MM:SS (누르면 메뉴), 오른쪽 "4.96V(5V)"
void drawStatusBar(lgfx::LGFX_Sprite& c, const ui::Snapshot& s, int tz_offset_min, const TouchView& t) {
  c.fillRect(0, 0, kWidth, L::kBarH, kBar);
  drawWifiIcon(c, 3, 2, ui::wifiBars(s.wifi_connected, s.wifi_rssi));
  drawHubIcon(c, 24, 2, s.hub_online);
  if (s.demo) text(c, fontTiny(), kWarn, lgfx::middle_left, 42, 10, "데모");

  char clock[12];
  ui::formatClock(clock, sizeof clock, s.time_synced, s.epoch, tz_offset_min);
  if (t.on(L::kMenuButton)) c.fillRoundRect(L::kMenuButton.x + 8, 1, L::kMenuButton.w - 16, L::kBarH - 2, 4, kTilePress);
  text(c, fontLabel(), s.time_synced ? kText : kDim, lgfx::middle_center, kWidth / 2, 10, clock);

  char v[12], buf[24];
  ui::formatFixed(v, sizeof v, s.v5, 2);
  snprintf(buf, sizeof buf, "%sV(5V)", v);  // 5V 레일 실측 (DEC-PWR-01). 예: 4.96V(5V)
  const bool bad = !isnan(s.v5) && (s.v5 < 4.75f || s.v3v3_sensor < 3.2f || s.v3v3_sensor > 3.4f);
  text(c, fontLabel(), isnan(s.v5) ? kDim : (bad ? kWarn : kText), lgfx::middle_right, kWidth - 3, 10, buf);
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

// 메인: 타일 2열 5행 (DEC-UI-29). 윗줄 이름(왼쪽)·단위(오른쪽), 그 아래 값을 오른쪽 정렬로 크게
// 값 기준선: 타일 아래에서 3px 위. 24pt 숫자 높이 33px → 위끝 y+21, 이름 줄(y+3~17)과 4px 띄움.
// middle 정렬은 글꼴 줄 높이 기준이라 실물에서 숫자가 위로 올라가 이름과 겹쳤음 (2026-12-03)
constexpr int kValueBaseY = 54;
void drawMain(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  c.fillScreen(kBg);
  drawStatusBar(c, s, ctx.info != nullptr ? ctx.info->tz_offset_min : 540, ctx.touch);

  for (int i = 0; i < ui::kItemCount; ++i) {
    const ui::Rect r = L::tileRect(i);
    const ui::ItemInfo& info = ui::itemInfo(i);
    const float v = ui::itemValue(s, i);
    c.fillRoundRect(r.x, r.y, r.w, r.h, 4, ctx.touch.on(r) ? kTilePress : kTile);

    char num[16];
    ui::formatFixed(num, sizeof num, v, info.decimals);
    const uint16_t col = isnan(v) ? kFaint : levelColor(ctx.levels->level(i));
    // 윗줄: 이름 왼쪽, 단위 오른쪽. 아랫부분: 값 (24pt, 칸을 넘으면 18pt로)
    text(c, fontMidBold(), kDim, lgfx::top_left, r.x + 5, r.y + 3, info.label);
    text(c, fontSmall(), kDim, lgfx::top_right, r.x + r.w - 5, r.y + 4, info.unit);
    c.setFont(fontBigNum());
    const lgfx::IFont* vf = c.textWidth(num) <= r.w - 10 ? fontBigNum() : fontNum();
    text(c, vf, col, lgfx::baseline_right, r.x + r.w - 5, r.y + kValueBaseY, num);
  }
}

}  // namespace screen
