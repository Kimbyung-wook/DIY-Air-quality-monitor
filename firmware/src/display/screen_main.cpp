// 상태바와 메인 화면 (UI_DESIGN.md §2, §3.1). 버튼·제목줄 등 공통 도구는 draw_util.cpp
#include <stdio.h>

#include "power_monitor.h"
#include "screens.h"
#include "heartbeat.h"
#include "ui_logic.h"

namespace screen {

namespace L = ui::layout;

// 연결 불능 빗금 (B11): 아이콘 위 왼쪽 아래 → 오른쪽 위 굵은 빨간 사선. 바탕색 테두리를 먼저 그려 회색 아이콘과 갈라 보이게
void drawDownSlash(lgfx::LGFX_Sprite& c, int x0, int y0, int x1, int y1) {
  // drawWideLine은 가장자리를 섞은 색으로 그려 팔레트 버퍼에 못 씀 → 원을 이어 찍음 (테두리 5px, 빨강 3px)
  const int dx = x1 - x0, dy = y1 - y0, n = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
  for (int r = 2; r >= 1; --r)
    for (int i = 0; i <= n; ++i)
      c.fillCircle(x0 + lroundf(static_cast<float>(dx) * i / n), y0 + lroundf(static_cast<float>(dy) * i / n), r,
                   r == 2 ? kBar : kDanger);
}

// Wi-Fi 아이콘: 아래 가운데 점 + 위로 퍼지는 호 3개 (B11 세 상태, 사용자 2026-12-07):
//   Off(끔·설정 모드) 회색 · Down(켬인데 공유기 연결 안 됨) 회색 + 빨간 빗금 · Up 초록, 세기는 켜진 호 개수 (bars 0~3)
void drawWifiIcon(lgfx::LGFX_Sprite& c, int x, int y, ui::LinkIcon st, int bars) {
  const int cx = x + 8, cy = y + 15;  // 16×16 상자 안 아래 가운데
  const bool up = st == ui::LinkIcon::Up;
  c.fillCircle(cx, cy - 1, 2, up ? kOk : kFaint);
  for (int k = 1; k <= 3; ++k) {
    const int r1 = 3 + k * 4;
    c.fillArc(cx, cy, r1 - 2, r1, 225, 315, up && bars >= k ? kOk : kFaint);
  }
  if (st == ui::LinkIcon::Down) drawDownSlash(c, x + 2, y + 16, x + 18, y + 1);
}

// 허브 아이콘: 작은 집 모양 (지붕 + 몸통) (REQ-UI-01, DEC-NET-05, B11):
//   Off(허브 끔·Wi-Fi 끔) 회색 · Down(켬인데 허브가 안 가져감) 회색 + 빨간 빗금 · Up(최근 폴링) 초록
void drawHubIcon(lgfx::LGFX_Sprite& c, int x, int y, ui::LinkIcon st) {
  const Ink col = st == ui::LinkIcon::Up ? kOk : kFaint;
  c.fillTriangle(x, y + 8, x + 7, y + 2, x + 14, y + 8, col);
  c.fillRect(x + 2, y + 8, 11, 8, col);
  c.fillRect(x + 6, y + 11, 3, 5, kBar);  // 문
  if (st == ui::LinkIcon::Down) drawDownSlash(c, x, y + 17, x + 15, y + 1);
}

// 직결 아이콘: 구름 (허브를 거치지 않고 서버로, 사용자 2026-12-28). 허브 집과 같은 자리·세 상태
void drawCloudIcon(lgfx::LGFX_Sprite& c, int x, int y, ui::LinkIcon st) {
  const uint16_t col = st == ui::LinkIcon::Up ? kOk : kFaint;
  c.fillCircle(x + 3, y + 11, 3, col);
  c.fillCircle(x + 7, y + 7, 4, col);
  c.fillCircle(x + 12, y + 10, 4, col);
  c.fillRect(x + 3, y + 9, 10, 6, col);
  if (st == ui::LinkIcon::Down) drawDownSlash(c, x, y + 17, x + 15, y + 1);
}

// 상태바 (REQ-UI-01, DEC-UI-28·30): 왼쪽 Wi-Fi·허브 아이콘, 가운데 시계 HH:MM:SS (누르면 메뉴), 오른쪽 "4.96V(5V)"
void drawStatusBar(lgfx::LGFX_Sprite& c, const ui::Snapshot& s, const ui::Menu& m, int tz_offset_min, const TouchView& t) {
  c.fillRect(0, 0, kWidth, L::kBarH, kBar);
  // 아이콘 누름 = Wi-Fi 화면 / 허브 연결 화면 (REQ-UI-42, DEC-UI-33), 누르는 동안 시계처럼 배경 표시
  for (const ui::Rect& r : {L::kWifiIconButton, L::kHubIconButton})
    if (t.on(r)) c.fillRoundRect(r.x + 1, 1, r.w - 2, L::kBarH - 2, 4, kTilePress);
  const ui::Settings& st = m.settings();
  drawWifiIcon(c, L::kWifiIconX, 2, ui::wifiIconState(st.wifi_enabled, s.wifi_connected, m.wifiSetupActive()),
               ui::wifiBars(s.wifi_connected, s.wifi_rssi));
  // 직결이거나 자동에서 직결을 쓰는 중이면 구름, 아니면 집
  const ui::StView d = m.stDirect();
  if (m.stMode() == ui::kStModeDirect || (m.stMode() == ui::kStModeAuto && d.enabled && d.path == ui::StPath::Direct)) {
    const bool up = d.direct == ui::StDirect::Connected;
    drawCloudIcon(c, L::kHubIconX, 2, !st.wifi_enabled || !d.enabled ? ui::LinkIcon::Off : (up ? ui::LinkIcon::Up : ui::LinkIcon::Down));
  } else {
    drawHubIcon(c, L::kHubIconX, 2, ui::hubIconState(st.hub_enabled, st.wifi_enabled, s.hub_online));
  }
  if (s.demo) text(c, fontSmall(), kWarn, lgfx::middle_left, 56, 10, "데모");

  char clock[12];
  // 추정 시각 (사용자 2026-12-26)도 보이되 흐린 색 (모를 때 "--:--:--"와 같은 색)
  ui::formatClock(clock, sizeof clock, s.time_synced || s.time_estimated, s.epoch, tz_offset_min);
  if (t.on(L::kMenuButton)) c.fillRoundRect(L::kMenuButton.x + 8, 1, L::kMenuButton.w - 16, L::kBarH - 2, 4, kTilePress);
  text(c, fontLabel(), s.time_synced ? kText : kDim, lgfx::middle_center, kWidth / 2, 10, clock);

  char v[12], buf[24];
  ui::formatFixed(v, sizeof v, s.v5, 2);
  snprintf(buf, sizeof buf, "%sV(5V)", v);  // 5V 레일 실측 (DEC-PWR-01). 예: 4.96V(5V)
  // 경고 기준은 측정 설정 값 (DES-PWR-03, 기본 5V < 4.60 또는 3.3V 3.20~3.40 밖)
  const bool bad = power::v5Low(s.v5) || power::v33OutOfRange(s.v3v3_sensor);
  text(c, fontLabel(), isnan(s.v5) ? kDim : (bad ? kWarn : kText), lgfx::middle_right, kWidth - 3, 10, buf);
}

namespace {

Ink levelColor(ui::Level l) {
  switch (l) {
    case ui::kLevelDanger: return kDanger;
    case ui::kLevelWarn: return kWarn;
    default: return kText;
  }
}

// VOC·NOx 단계 말 색 (사용자 2026-12-25): 정상 초록 · 경고 주황 · 위험 빨강 (선택 구성 알약과 같은 단계 색)
Ink wordColor(ui::Level l) { return l == ui::kLevelNormal ? kOk : levelColor(l); }

// VOC·NOx 단계 말 (없으면 nullptr). 등급은 숫자 색과 같은 LevelTracker 값
const char* indexWord(const PageContext& ctx, int id, float v, bool short_form) {
  return ui::indexLevelWord(id, v, ui::itemWarmLeft(*ctx.snapshot, id) > 0, ui::itemLearning(*ctx.snapshot, id),
                            ctx.levels->level(id), short_form);
}

}  // namespace

// 메인: 타일 2열 5행 (DEC-UI-29). 윗줄 이름(왼쪽)·단위(오른쪽), 그 아래 값을 오른쪽 정렬로 크게
// 값 기준선: 타일 아래에서 3px 위. 24pt 숫자 높이 33px → 위끝 y+21, 이름 줄(y+3~17)과 4px 띄움.
// middle 정렬은 글꼴 줄 높이 기준이라 실물에서 숫자가 위로 올라가 이름과 겹쳤음 (2026-12-03)
constexpr int kValueBaseY = 54;

namespace {

// 예열 중이면 값 자리에 "예열 2:30" (REQ-SEN-17, DEC-SEN-10). 경고 색 없이 강조색 16px. 그렸으면 true
bool drawWarm(lgfx::LGFX_Sprite& c, const ui::Snapshot& s, int id, int right, int base_y) {
  char buf[20];
  ui::formatWarmLeft(buf, sizeof buf, ui::itemWarmLeft(s, id));
  if (buf[0] == '\0') return false;
  text(c, fontMid(), kAccent, lgfx::baseline_right, right, base_y - 4, buf);
  return true;
}

void drawTile(lgfx::LGFX_Sprite& c, const PageContext& ctx, int i) {
  const ui::Rect r = L::tileRect(i);
  const ui::ItemInfo& info = ui::itemInfo(i);
  const float v = ui::itemValue(*ctx.snapshot, i);
  c.fillRoundRect(r.x, r.y, r.w, r.h, 4, ctx.touch.on(r) ? kTilePress : kTile);

  char num[16];
  ui::formatFixed(num, sizeof num, v, info.decimals);
  const Ink col = isnan(v) ? kFaint : levelColor(ctx.levels->level(i));
  // 윗줄: 이름 왼쪽, 단위 오른쪽. 아랫부분: 값 (24pt, 칸을 넘으면 18pt로)
  // 값 갱신 점 (사용자 2026-12-25): 이름 앞 (지름 7), 이름은 10px 오른쪽. 모든 칸 같은 열. 온습도는 지금 출처 센서
  const Ink bg = ctx.touch.on(r) ? kTilePress : kTile;
  const int sensor = ui::itemSensor(i, ctx.snapshot->temp_source);
  const int lx = r.x + 5 + (ctx.beat.updated_ms != nullptr && sensor >= 0 ? 10 : 0);
  beatDot(c, ctx.beat, r.x + 8, r.y + 10, 3, bg, sensor);
  text(c, fontLabel(), kDim, lgfx::top_left, lx, r.y + 3, info.label);  // 보통 글씨 (DEC-UI-42 보완: 사용자 요청으로 알약 되돌림)
  c.setFont(fontLabel());
  const int lw = c.textWidth(info.label);
  // VOC·NOx 단계 말 (짧게, 12, 사용자 2026-12-25): 이름 뒤 4px. 말이 있으면 단위 "지수"는 뺌
  // ("매우 높음" 54px → x 30~84, 단위 86~와 2px뿐이라 붙어 보임)
  const char* word = indexWord(ctx, i, v, true);
  if (word == nullptr) text(c, fontSmall(), kDim, lgfx::top_right, r.x + r.w - 5, r.y + 4, info.unit);
  // 온도·습도가 SHT45 대신 다른 센서 값이면 이름 옆에 작게 그 센서 (REQ-SEN-03, 전체·선택 구성 모두 이 타일)
  if (i == ui::kTemp || i == ui::kRh) {
    const char* src = ui::tempSourceLabel(ctx.snapshot->temp_source);
    if (src[0] != '\0') {
      text(c, fontSmall(), kAccent, lgfx::top_left, lx + lw + 4, r.y + 5, src);
    }
  }
  if (ui::itemLearning(*ctx.snapshot, i))  // VOC·NOx 학습 중: 값은 보이되 경고 판정 안 함 (DEC-SEN-10)
    text(c, fontSmall(), kAccent, lgfx::top_left, lx + lw + 4, r.y + 5, "학습");
  if (word != nullptr)
    text(c, fontSmall(), wordColor(ctx.levels->level(i)), lgfx::top_left, lx + lw + 4, r.y + 5, word);
  if (drawWarm(c, *ctx.snapshot, i, r.x + r.w - 5, r.y + kValueBaseY)) return;
  c.setFont(fontBigNum());
  const lgfx::IFont* vf = c.textWidth(num) <= r.w - 10 ? fontBigNum() : fontNum();
  text(c, vf, col, lgfx::baseline_right, r.x + r.w - 5, r.y + kValueBaseY, num);
}

// 선택 구성의 가로 줄 (REQ-UI-41, DEC-UI-32). PV28-CW처럼 왼쪽 초록 타원(알약) 안에 이름을 크게 써서
// 무슨 값인지 바로 보이게. 알약 색 = 경고 단계 (정상 초록, 경고 주황, 위험 빨강, 값 없음 회색), 값 글자색도 같은 단계 색.
// 이름 글꼴 FreeSansBold 12pt: 줄에 고를 수 있는 8개는 모두 ASCII이고 이미 링크된 글꼴 → 플래시 추가 0
// (efontKR 16_b·24는 플래시 절약으로 안 씀). 단위는 작게 오른쪽 위 (타일과 같은 자리), 값 24pt 오른쪽 정렬
constexpr int kPillX = 6, kPillW = 86, kPillH = 32;  // 줄 안 x 6~92, 세로 가운데 y+12 ~ y+44
constexpr int kRowValueBaseY = 50;                   // 24pt 높이 33 → y+17 ~ y+50, 단위(y+3~15)와 안 겹침
void drawSelectRow(lgfx::LGFX_Sprite& c, const PageContext& ctx, int k) {
  const ui::Rect r = L::selectRowRect(k);
  const int id = ui::mainRowItem(ctx.menu->settings(), ctx.menu->mainPage(), k);  // 2쪽부터 나머지 항목 (B2)
  if (id < 0) return;  // 마지막 쪽의 빈 줄
  const ui::ItemInfo& info = ui::itemInfo(id);
  const float v = ui::itemValue(*ctx.snapshot, id);
  c.fillRoundRect(r.x, r.y, r.w, r.h, 4, ctx.touch.on(r) ? kTilePress : kTile);

  const ui::Level lv = ctx.levels->level(id);
  const bool warm = ui::itemWarmLeft(*ctx.snapshot, id) > 0;
  const Ink pill = warm ? kAccent : isnan(v) ? kFaint
                        : lv == ui::kLevelDanger ? kDanger
                        : lv == ui::kLevelWarn   ? kWarn
                                                 : kOk;
  // 값 갱신 점 (사용자 2026-12-25): 줄 왼쪽 아래 구석 (알약·글자 자리는 그대로)
  beatDot(c, ctx.beat, r.x + 7, r.y + r.h - 7, 3, ctx.touch.on(r) ? kTilePress : kTile, ui::itemSensor(id, ctx.snapshot->temp_source));
  const int py = r.y + (r.h - kPillH) / 2;
  c.fillRoundRect(r.x + kPillX, py, kPillW, kPillH, kPillH / 2, pill);
  text(c, &fonts::FreeSansBold12pt7b, isnan(v) && !warm ? kText : kBg, lgfx::middle_center, r.x + kPillX + kPillW / 2,
       py + kPillH / 2 + 1, info.label);

  text(c, fontSmall(), kDim, lgfx::top_right, r.x + r.w - 6, r.y + 3, info.unit);
  // VOC·NOx 단계 말 (길게, 12): 알약 오른쪽 8px, 단위와 같은 윗줄 ("매우 높음 · 환기" 96px → x 103~199, 단위 207~)
  if (const char* w = indexWord(ctx, id, v, false))
    text(c, fontSmall(), wordColor(lv), lgfx::top_left, r.x + kPillX + kPillW + 8, r.y + 3, w);
  if (drawWarm(c, *ctx.snapshot, id, r.x + r.w - 6, r.y + kRowValueBaseY)) return;
  char num[16];
  ui::formatFixed(num, sizeof num, v, info.decimals);
  const Ink col = isnan(v) ? kFaint : levelColor(lv);
  const int room = r.w - 6 - (kPillX + kPillW + 8);  // 알약 오른쪽 8px부터 줄 끝 6px 안쪽까지
  c.setFont(fontBigNum());
  const lgfx::IFont* vf = c.textWidth(num) <= room ? fontBigNum() : fontNum();
  text(c, vf, col, lgfx::baseline_right, r.x + r.w - 6, r.y + kRowValueBaseY, num);
}

}  // namespace

void drawMain(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  c.fillScreen(kBg);
  drawStatusBar(c, *ctx.snapshot, *ctx.menu, ctx.info != nullptr ? ctx.info->tz_offset_min : ui::kTzDefaultMin, ctx.touch);
  if (ctx.menu->settings().main_layout == ui::kLayoutSelect) {
    // 선택: 1행 온도·습도 타일 + 고른 항목 4줄 (REQ-UI-41, DEC-UI-32)
    drawTile(c, ctx, ui::kTemp);
    drawTile(c, ctx, ui::kRh);
    for (int k = 0; k < ui::kMainRows; ++k) drawSelectRow(c, ctx, k);
    // 쪽 점 (B2): 상태바 허브 아이콘과 시계 사이, 지금 쪽만 밝게. 쪽이 하나면 없음
    const int n = ui::mainPageCount(ctx.menu->settings()), p = ctx.menu->mainPage();
    if (n > 1)
      for (int i = 0; i < n; ++i) c.fillCircle(L::kPageDotX + i * L::kPageDotPitch, 10, 3, i == p ? kText : kFaint);
    return;
  }
  for (int i = 0; i < ui::kItemCount; ++i) drawTile(c, ctx, i);  // 전체 (기본)
}

}  // namespace screen
