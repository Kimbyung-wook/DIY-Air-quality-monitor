// Wi-Fi 화면 (UI_DESIGN.md §3.6)·API 토큰 화면 (REQ-SEC-11·12)
#include "screen_pages.h"

#include <stdio.h>
#include <string.h>

#include "font_text.h"
#include "net_logic.h"

namespace screen {

namespace L = ui::layout;
using lgfx::middle_center;
using lgfx::middle_left;
using lgfx::middle_right;

// --- Wi-Fi (§3.6) ------------------------------------------------------------------

void drawWifi(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  char buf[48];
  if (s.ap_active) {
    // DEC-SEC-01: WPA2 + 무작위 숫자 8자리. 비밀번호·QR은 1분만 보이고, 화면을 탭하면 다시 1분
    drawHeader(c, "Wi-Fi 설정 모드", ctx.menu->backToMain() ? "메인" : "메뉴", ctx.touch);
    text(c, fontLabel(), kDim, middle_center, kWidth / 2, 33, "QR을 찍거나 아래 Wi-Fi에 접속");
    constexpr int kQr = 116, kQrX = (kWidth - kQr) / 2, kQrY = 44;
    if (s.ap_secret_visible && s.ap_pass[0]) {
      char qr[80];
      if (net::wifiQrString(s.ap_name, s.ap_pass, qr, sizeof qr) > 0) c.qrcode(qr, kQrX, kQrY, kQr);
    } else {
      c.fillRoundRect(kQrX, kQrY, kQr, kQr, 6, kTile);
      c.drawRoundRect(kQrX, kQrY, kQr, kQr, 6, kLine);
      text(c, fontLabel(), kDim, middle_center, kWidth / 2, kQrY + kQr / 2 - 10, "가려짐");
      text(c, fontLabel(), kAccent, middle_center, kWidth / 2, kQrY + kQr / 2 + 12, "탭하면 1분 표시");
    }
    text(c, fontLabel(), kDim, middle_left, 12, 180, "Wi-Fi");
    text(c, &fonts::FreeSansBold12pt7b, kText, middle_left, 72, 180, s.ap_name);
    text(c, fontLabel(), kDim, middle_left, 12, 206, "비밀번호");
    if (s.ap_secret_visible && s.ap_pass[0]) {
      text(c, &fonts::FreeSansBold12pt7b, kAccent, middle_left, 72, 206, s.ap_pass);
      snprintf(buf, sizeof buf, "%d초", s.ap_secret_seconds);
      text(c, fontLabel(), kDim, middle_right, kWidth - 12, 206, buf);
    } else {
      text(c, &fonts::FreeSansBold12pt7b, kDim, middle_left, 72, 206, "********");
    }
    if (s.ap_seconds_left >= 0) {
      snprintf(buf, sizeof buf, "192.168.4.1 / %d:%02d 뒤 닫힘", s.ap_seconds_left / 60,
               s.ap_seconds_left % 60);
    } else {
      snprintf(buf, sizeof buf, "192.168.4.1 / 계속 열어 둠");
    }
    text(c, fontLabel(), kDim, middle_center, kWidth / 2, 234, buf);
    drawButton(c, L::kApStop, "설정 모드 끝내기", ctx.touch);
    return;
  }
  drawHeader(c, "Wi-Fi", ctx.menu->backToMain() ? "메인" : "메뉴", ctx.touch);
  // 공유기 이름은 아무 UTF-8 → 글꼴에 없는 글자는 '?' (DEC-UI-34). 값 칸(x 60~232, 172px)을 넘으면 "…" (24자쯤부터)
  char safe[sizeof s.ssid], ssid[sizeof s.ssid + 4];
  ui::fontSafeText(safe, sizeof safe, s.ssid);
  ui::fitText(ssid, sizeof ssid, safe, 14, kWidth - 8 - 60);
  // 상태 값은 [켬/끔] 버튼(x 168~) 앞 104px 안 (B11)
  const bool on = ctx.menu->settings().wifi_enabled;
  const char* state = !on ? "꺼짐" : s.wifi_connected ? "연결됨" : (s.ssid[0] ? "끊김 · 재시도 중" : "설정 없음");
  const struct { const char* k; const char* v; uint16_t col; } rows[] = {
      {"상태", state, !on ? kDim : s.wifi_connected ? kOk : kDanger},
      {"SSID", ssid[0] ? ssid : "--", kText},
      {"IP", s.ip, kText},
  };
  for (int i = 0; i < 3; ++i) {
    text(c, fontLabel(), kDim, middle_left, 12, 38 + i * 22, rows[i].k);
    text(c, fontLabel(), rows[i].col, middle_left, 60, 38 + i * 22, rows[i].v);
  }
  if (s.wifi_connected) snprintf(buf, sizeof buf, "%d dBm", s.wifi_rssi);
  else snprintf(buf, sizeof buf, "--");
  text(c, fontLabel(), kDim, middle_left, 12, 104, "신호");
  text(c, fontLabel(), kText, middle_left, 60, 104, buf);
  text(c, fontLabel(), kDim, middle_left, 12, 126, "MAC");  // STA MAC (REQ-UI-43)
  text(c, fontLabel(), kText, middle_left, 60, 126, s.mac);
  c.drawRoundRect(12, 144, kWidth - 24, 66, 5, kLine);
  snprintf(buf, sizeof buf, "%s 에 접속해", s.ap_name);
  // 안내 4줄 모두 14 (2026-12-05: 아래 "2초 누르기"가 다른 글자보다 작다는 지적)
  text(c, fontLabel(), kText, middle_left, 20, 158, "설정 모드를 켜면 폰으로");
  text(c, fontLabel(), kText, middle_left, 20, 177, buf);
  text(c, fontLabel(), kText, middle_left, 20, 196, "공유기를 고르고 비밀번호 입력");
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 232, "설정 모드는 2초 누르기");
  // Wi-Fi 켬/끔 (B11, 취침 모드 켬/끔과 같은 모양). 끔이어도 [설정 모드]는 씀 (그동안만 무선 켬)
  drawButton(c, L::kWifiToggle, on ? "켬" : "끔", ctx.touch, selectedStyle(on));
  ButtonStyle rec;
  if (!on) rec.color = kFaint;  // 끔: [다시 연결] 흐리게 (눌러도 아무 일 없음)
  drawButton(c, L::kWifiReconnect, "다시 연결", on ? ctx.touch : TouchView{}, rec);
  drawButton(c, L::kWifiSetupMode, "설정 모드", ctx.touch, holdStyle(kWarn, kHoldWarn));
}

// --- API 토큰 · 기기 정보 ---------------------------------------------------------------

void drawToken(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "API 토큰", ctx.menu->backToMain() ? "메인" : "메뉴", ctx.touch);
  // 허브 켬/끔 (B11): 맨 위 줄. 끔이면 허브 push·구독·API 요청 거부 → 앱에서 오프라인
  const bool hub_on = ctx.menu->settings().hub_enabled;
  text(c, fontLabel(), kDim, middle_left, 12, 38, "허브 연결");
  drawButton(c, L::kHubToggle, hub_on ? "켬" : "끔", ctx.touch, selectedStyle(hub_on));
  const char* token = ctx.token;
  const bool has = token != nullptr && token[0] != '\0';
  if (!has) {
    text(c, fontLabel(), kDim, middle_center, kWidth / 2, 74, "Wi-Fi 설정 후 생성됩니다");
  } else {
    char line[17];
    const size_t len = strlen(token);
    for (size_t i = 0, r = 0; i < len && r < 2; i += 16, ++r) {
      const size_t k = len - i < 16 ? len - i : 16;
      memcpy(line, token + i, k);
      line[k] = '\0';
      text(c, fontMid(), kText, middle_center, kWidth / 2, 62 + static_cast<int>(r) * 24, line);
    }
  }
  // 허브 연결 상태 (REQ-SEC-11·12, DEC-SEC-06): 대기 중 남은 시간 또는 "허브에 연결됨" (30초)
  const ui::Rect box{8, 106, kWidth - 16, 32};
  if (!hub_on) {  // 허브 끔 (B11): 대기·연결 표시 대신
    c.drawRoundRect(box.x, box.y, box.w, box.h, 5, kLine);
    text(c, fontLabel(), kDim, middle_center, kWidth / 2, box.y + box.h / 2, "허브 끔 · 앱에서 오프라인");
  } else if (ctx.pair_seconds > 0) {
    char t[8], buf[40];
    net::formatMinSec(t, sizeof t, ctx.pair_seconds);
    snprintf(buf, sizeof buf, "허브 연결 대기 중 %s", t);
    c.drawRoundRect(box.x, box.y, box.w, box.h, 5, kAccent);
    text(c, fontLabel(), kAccent, middle_center, kWidth / 2, box.y + box.h / 2, buf);
  } else if (ctx.pair_done) {
    c.drawRoundRect(box.x, box.y, box.w, box.h, 5, kOk);
    text(c, fontLabel(), kOk, middle_center, kWidth / 2, box.y + box.h / 2, "허브에 연결됨");
  }
  // 안내 14 (DEC-UI-41): x 12부터 216px 안. 넘치던 문구는 줄을 나눔
  text(c, fontLabel(), kDim, middle_left, 12, 152, "1. SmartThings 앱: 기기 추가");
  text(c, fontLabel(), kDim, middle_left, 12, 170, "2. [허브 연결] 2초 누르기");
  text(c, fontLabel(), kDim, middle_left, 12, 188, "   2분 안에 허브가 연결함");
  text(c, fontLabel(), kDim, middle_left, 12, 206, "안 되면 드라이버에 토큰 입력");
  text(c, fontLabel(), kWarn, middle_left, 12, 234, "재생성하면 허브 연결 다시");
  // [허브 연결] 2초 (왼쪽, 파랑) · [재생성] 2초 (오른쪽, 주황). 대기 중이면 [허브 연결]을 채움
  ButtonStyle pair;
  pair.stroke = kAccent;
  pair.color = has && hub_on ? kText : kFaint;  // 허브 끔이면 흐리게, 누름 안 됨 (Menu::isHoldButton)
  pair.hold = has && hub_on;
  if (!hub_on) pair.stroke = kLine;
  pair.hold_color = kHoldAccent;
  if (ctx.pair_seconds > 0) pair.fill = kHoldAccent;
  pair.font = fontLabel();  // 토큰 화면은 그대로 (120px 칸에 16이면 꽉 참)
  drawButton(c, L::kTokenPair, "허브 연결 (2초)", ctx.touch, pair);
  drawButton(c, L::kTokenRegen, "재생성 2초", ctx.touch, holdStyle(kWarn, kHoldWarn, fontLabel()));  // 88px 칸에 14
}

}  // namespace screen
