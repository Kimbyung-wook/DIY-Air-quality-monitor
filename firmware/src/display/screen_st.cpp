// 스마트싱스 연결 방식·직결 상태·API 토큰 (사용자 2026-12-28, 직결 SDK가 든 빌드에서만 열림)
#include <stdio.h>
#include <string.h>

#include "screen_pages.h"

namespace screen {

namespace L = ui::layout;
using lgfx::middle_center;
using lgfx::middle_left;
using lgfx::middle_right;

void drawStMode(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Menu& m = *ctx.menu;
  drawHeader(c, "연결 방식", "메뉴", ctx.touch);
  const ui::StView d = m.stDirect();
  for (int i = 0; i < ui::kStModeCount; ++i) {
    const ui::Rect r = L::stModeRow(i);
    const bool sel = i == m.stMode();
    c.fillRoundRect(r.x, r.y, r.w, r.h, 5, ctx.touch.on(r) ? kTilePress : (sel ? kSelFill : kTile));
    if (sel) c.drawRoundRect(r.x, r.y, r.w, r.h, 5, kAccent);
    text(c, fontLabel(), sel ? kText : kDim, middle_left, r.x + 10, r.y + 16, i == ui::kStModeAuto ? "자동 (기본)" : st_mode::modeLabel(static_cast<uint8_t>(i)));
    text(c, fontLabel(), kDim, middle_left, r.x + 10, r.y + 37, ui::kStModeNote[i]);
    if (i == ui::kStModeAuto) continue;
    // 오른쪽: 그 길의 지금 상태 (고르기 전에 모자란 것이 보이게)
    ui::LinkStatus st = i == ui::kStModeHub ? hubLink(ctx) : ui::stDirectStatus(d);
    const char* word = i == ui::kStModeHub ? ui::linkStatusShort(st) : ui::stDirectText(d);
    if (i == ui::kStModeHub && m.stMode() == ui::kStModeDirect && st == ui::LinkStatus::Disconnected) {  // 안 쓰는 중이라 끊긴 것
      st = ui::LinkStatus::Off;
      word = "꺼짐";
    }
    text(c, fontLabel(), linkColor(st), middle_right, r.x + r.w - 10, r.y + 16, word);
  }
  char now[32];
  snprintf(now, sizeof now, "지금 쓰는 길: %s", st_mode::pathLabel(d.path));
  text(c, fontLabel(), kText, middle_left, 8, 210, now);
  text(c, fontLabel(), kDim, middle_left, 8, 234, "줄을 누르면 바로 적용됩니다");
  text(c, fontLabel(), kDim, middle_left, 8, 252, "직결은 먼저 등록해야 합니다");
}

void drawStDirect(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  const ui::StView d = ctx.menu->stDirect();
  const uint16_t col = linkColor(ui::stDirectStatus(d));
  drawHeader(c, "스마트싱스 직결", ctx.menu->backLabel(), ctx.touch);
  // 직결 켬/끔: 허브 연결 화면과 같은 자리·모양 (사용자 2026-12-28)
  text(c, fontLabel(), kDim, middle_left, 12, 38, "직결");
  drawButton(c, L::kStToggle, d.enabled ? "켬" : "끔", ctx.touch, selectedStyle(d.enabled));
  c.drawRoundRect(8, 58, kWidth - 16, 34, 5, d.enabled ? col : kLine);
  text(c, fontMid(), col, middle_center, kWidth / 2, 76, ui::stDirectText(d));

  const bool wifi_on = ctx.menu->settings().wifi_enabled;
  // 허브만 고르거나 직결을 끄면 로직이 등록 값을 보지 않아 모름 → "--"
  const bool cred_unknown = (d.direct == ui::StDirect::Off && !ui::stStandby(d)) || d.direct == ui::StDirect::NoSdk || d.direct == ui::StDirect::Disabled || d.direct == ui::StDirect::OtaPending, need_cred = d.direct == ui::StDirect::NeedCred;
  const struct { const char* k; const char* v; bool ok; } rows[] = {
      {"등록", cred_unknown ? "--" : (need_cred ? "필요" : "됨"), !cred_unknown && !need_cred},
      {"시각", ui::stTimeText(s.time_synced, s.time_estimated, d), s.time_synced && !ui::stTimeRejected(d)},
      {"Wi-Fi", s.wifi_connected ? "연결됨" : (wifi_on ? "연결 안 됨" : "꺼짐"), s.wifi_connected},
  };
  for (int i = 0; i < 3; ++i) {
    text(c, fontLabel(), kDim, middle_left, 12, 110 + i * 22, rows[i].k);
    text(c, fontLabel(), rows[i].ok ? kOk : ((i == 1 && !ui::stTimeRejected(d)) || (i == 0 && (cred_unknown || !d.enabled || ui::stHubCarries(d))) ? kDim : kDanger), middle_right, kWidth - 12, 110 + i * 22, rows[i].v);
  }
  c.drawFastHLine(8, 172, kWidth - 16, kGrid);
  ui::StTodo todo = ui::stTodo(d);
  char retry[48];
  if (ui::stRetryText(retry, sizeof retry, d)) todo.line[1] = retry;
  for (int i = 0; i < 2; ++i) text(c, fontLabel(), kText, middle_left, 12, 190 + i * 20, todo.line[i]);
  if (ctx.menu->stNeedsClock()) drawButton(c, L::kStClock, "시각 설정", ctx.touch, selectedStyle(true));
  text(c, fontLabel(), kDim, middle_left, 12, 284, "연결 방식과 API 토큰은");
  text(c, fontLabel(), kDim, middle_left, 12, 302, "개발자 메뉴에 있습니다");
}

void drawApiToken(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "API 토큰", "메뉴", ctx.touch);
  const char* token = ctx.token;
  if (token == nullptr || token[0] == '\0') {
    text(c, fontLabel(), kDim, middle_center, kWidth / 2, 58, "Wi-Fi 설정 후 생성");
  } else {
    for (size_t i = 0, r = 0; i < strlen(token) && r < 2; i += 16, ++r) {
      char line[17];
      snprintf(line, sizeof line, "%s", token + i);  // 16자까지
      text(c, fontMid(), kText, middle_center, kWidth / 2, 46 + static_cast<int>(r) * 24, line);
    }
  }
  text(c, fontLabel(), kDim, middle_left, 12, 102, "허브, API, 펌웨어 업데이트에");
  text(c, fontLabel(), kDim, middle_left, 12, 120, "쓰는 비밀번호입니다");
  text(c, fontLabel(), kWarn, middle_left, 12, 150, "재생성하면 허브 연결과");
  text(c, fontLabel(), kWarn, middle_left, 12, 168, "업데이트 설정을 다시 해야 함");
  drawButton(c, L::kApiTokenRegen, "재생성 (2초)", ctx.touch, holdStyle(kWarn, kHoldWarn));
}

}  // namespace screen
