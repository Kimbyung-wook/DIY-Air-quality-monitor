// 메뉴·터치 보정 화면과 drawPage (UI_DESIGN.md §3.3). 다른 화면은 screen_pages.h의 파일별로. 좌표는 touch_layout.h = 시뮬레이터와 같음
#include "screens.h"

#include <math.h>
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

// 메뉴 줄 오른쪽에 보일 온습도 출처 이름
const char* tempModeName(int m) {
  static const char* const k[ui::kTempModeCount] = {"자동", "SHT45", "SEN68", "SCD41"};
  return ui::tempModeValid(m) ? k[m] : "자동";
}

// 메뉴 제목줄: 제목을 누르면 일반 ↔ 개발자 (사용자 2026-12-26). 개발자 메뉴는 제목줄이 진한 파랑.
// 바꿀 수 있다는 표시(양쪽 화살표)는 글꼴에 없어 선으로 그림
void drawMenuHeader(lgfx::LGFX_Sprite& c, bool dev, const TouchView& t) {
  drawHeader(c, "", "메인", t);
  if (dev) {
    c.fillRect(0, 0, kWidth, L::kBarH, kSelFill);
    text(c, fontLabel(), t.on(L::kBack) ? kAccent : kText, middle_left, 5, 10, "< 메인");
  }
  const char* title = dev ? "개발자 메뉴" : "메뉴";
  c.setFont(fontMid());
  const int half = c.textWidth(title) / 2, ax = kWidth / 2 + half + 8;  // 화살표 왼쪽 끝
  if (t.on(L::kMenuTitle)) c.fillRoundRect(kWidth / 2 - half - 6, 1, 2 * half + 32, L::kBarH - 2, 4, kAccent);
  text(c, fontMid(), kText, middle_center, kWidth / 2, 10, title);
  c.drawFastHLine(ax, 7, 12, kText);  // 위 → , 아래 ←
  c.drawFastHLine(ax, 13, 12, kText);
  for (int i = 1; i <= 3; ++i) {
    c.drawFastVLine(ax + 11 - i, 7 - i, 2 * i + 1, kText);
    c.drawFastVLine(ax + i, 13 - i, 2 * i + 1, kText);
  }
}

namespace {

// 메뉴 줄 오른쪽 글자 (지금 상태·값과 ">")와 색
Ink menuRowState(char* right, size_t n_right, ui::MenuItem item, const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  snprintf(right, n_right, ">");
  Ink rc = kDim;
  if (item == ui::MenuItem::Token && ctx.menu->stMode() != ui::kStModeHub) {
    // 자동: 지금 쓰는 길까지, 직결: 등록·시각이 모자란 것까지 (사용자 2026-12-28)
    const ui::StView d = ctx.menu->stDirect();
    const ui::StAutoText t = ctx.menu->stMode() == ui::kStModeDirect ? ui::StAutoText{ui::stDirectText(d), ui::stDirectStatus(d)}
                                                                     : ui::stAutoText(hubLink(ctx), d);
    snprintf(right, n_right, "%s >", t.text);
    rc = linkColor(t.color);
  } else if (item == ui::MenuItem::StMode) {
    snprintf(right, n_right, "%s >", st_mode::modeLabel(ctx.menu->stMode()));
  } else if (item == ui::MenuItem::Wifi || item == ui::MenuItem::Token) {
    // 통신 두 줄 (사용자 2026-12-25): 꺼짐 / 켜짐 / 설정 필요 / 연결 안 됨 / 연결됨, 같은 모양·색
    const ui::LinkStatus st = item == ui::MenuItem::Wifi ? wifiLink(ctx) : hubLink(ctx);
    snprintf(right, n_right, "%s >", ui::linkStatusShort(st));
    rc = linkColor(st);
  } else if (item == ui::MenuItem::Altitude) {
    snprintf(right, n_right, "%d m >", ctx.menu->settings().altitude_m);
  } else if (item == ui::MenuItem::TempSource) {
    snprintf(right, n_right, "%s >", tempModeName(ctx.menu->settings().temp_source_mode));
  } else if (item == ui::MenuItem::Clock) {
    char now[20];
    ui::formatDateClock(now, sizeof now, s.time_synced || s.time_estimated, s.epoch,
                        ctx.info != nullptr ? ctx.info->tz_offset_min : ui::kTzDefaultMin);
    if (now[0] != '\0') {
      // 추정 (전원 켤 때 저장된 마지막 시각, 사용자 2026-12-26): 앞에 "~", 더 흐리게
      snprintf(right, n_right, "%s%s >", s.time_synced ? "" : "~", now);
      if (!s.time_synced) rc = kFaint;
    } else {
      snprintf(right, n_right, "설정 필요 >");
      rc = kDanger;
    }
  } else if (item == ui::MenuItem::I2cScan) {  // 지금 속도 (회색, 사용자 2026-12-26)
    snprintf(right, n_right, "%lu kHz >", static_cast<unsigned long>(sensors::i2cHzFor(ctx.menu->settings().i2c_khz) / 1000));
  } else if (item == ui::MenuItem::IgnoreValues) {  // 무시하는 개수
    const int n = ui::ignoreCount(ctx.menu->settings().ignore_mask);
    if (n > 0) snprintf(right, n_right, "%d개 >", n);
    else snprintf(right, n_right, "없음 >");
  } else if (item == ui::MenuItem::Offsets) {  // 0이 아닌 오프셋 수
    const int n = ui::offsetCount(ctx.menu->offsets());
    if (n > 0) snprintf(right, n_right, "%d개 >", n);
    else snprintf(right, n_right, "없음 >");
  } else if (item == ui::MenuItem::Tuning) {  // 기본값에서 바뀐 수
    const int n = ui::tuneChangedCount(ctx.menu->tuning(), ctx.menu->settings().scd41_fast);
    if (n > 0) snprintf(right, n_right, "%d개 >", n);
    else snprintf(right, n_right, "기본 >");
  } else if (item == ui::MenuItem::Remote) {
    snprintf(right, n_right, "%s >", ui::remoteStateLabel(ctx.menu->remoteAllowed(), ctx.menu->remote()));
    rc = remoteColor(*ctx.menu);
  } else if (item == ui::MenuItem::PanelChip) {
    snprintf(right, n_right, "%s >", ui::panelChoiceLabel(ctx.menu->panelChoice().panel));
  } else if (item == ui::MenuItem::EventLog) {
    snprintf(right, n_right, "%s >", ui::logStateLabel(s.log_state));
    rc = logStateColor(s.log_state);
  }
  return rc;
}

}  // namespace

void drawMenu(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const bool dev = ctx.menu->devMenu(), st_build = ctx.menu->stAvailable();
  // 목록은 분류 머리줄(14, 회색) + 줄(14), 한 화면(298px)을 넘으면 위아래로 끌어 스크롤
  const int top = L::kMenuTop, view = kHeight - top, scroll = ctx.menu->scroll();
  c.setClipRect(0, top, kWidth, view);
  for (int g = L::menuFirstGroup(dev, st_build); g < L::menuEndGroup(dev); ++g) {
    const int y = L::menuHeadY(g, st_build) - scroll;
    text(c, fontLabel(), kDim, middle_left, 8, y + L::kMenuHeadH / 2, ui::menuGroupLabel(g));
    c.drawFastHLine(38, y + L::kMenuHeadH / 2, kWidth - 46, kGrid);
  }
  for (int i = 0; i < static_cast<int>(ui::MenuItem::kCount); ++i) {
    if (!L::menuRowShown(i, dev, st_build)) continue;
    const auto item = static_cast<ui::MenuItem>(i);
    ui::Rect r = L::menuRow(i, st_build);
    r.y -= scroll;  // 화면 좌표 (누름 표시도 화면 좌표)
    if (r.y + r.h < top || r.y > kHeight) continue;
    c.fillRoundRect(r.x, r.y, r.w, r.h, 4, ctx.touch.on(r) ? kTilePress : kTile);
    text(c, fontLabel(), kText, middle_left, 12, r.y + r.h / 2, ctx.menu->itemLabel(item));

    char right[24];
    const Ink rc = menuRowState(right, sizeof right, item, ctx);
    text(c, fontLabel(), rc, middle_right, kWidth - 12, r.y + r.h / 2, right);
  }
  c.clearClipRect();
  drawMenuHeader(c, dev, ctx.touch);  // 목록 위에 (스크롤된 줄이 제목줄을 덮지 않게)
  const int total = L::menuContentH(dev, st_build);
  if (total > view) {  // 스크롤 막대
    const int bh = view * view / total < 20 ? 20 : view * view / total;
    c.fillRect(kWidth - 3, top + (view - bh) * scroll / (total - view), 3, bh, kFaint);
  }
}

// --- 온습도 출처 (REQ-SEN-03, UI_DESIGN §3.3) ---------------------------------------------------
// 고르는 근거 = 각 센서의 온습도 정확도 (데이터시트 typ. 값, 2026-12-05 PDF에서 확인):
//   SHT45: 온도 ±0.1 °C typ. (SHT4x 데이터시트 v7.3 p.6 Table 2, 범위별 max는 Figure 13),
//          습도 ±1.0 %RH typ. (같은 문서 p.4 Table 1, 범위별 Figure 5·9)
//   SEN68: 온도 ±0.45 °C typ. / ±0.7 max (@15~30 °C, 50 %RH), 습도 ±4.5 %RH typ. / ±6 max (@25 °C, 30~70 %RH)
//          (SEN6x 데이터시트 v1.0 p.6 Table 3). 모듈 자체 발열은 보상된 값이지만 케이스 안 발열은
//          온도 오프셋 설정(sen68_temp_offset_c, REQ-SEN-07)에 달림
//   SCD41: 온도 ±0.8 °C typ. (15~35 °C) / ±1.5 °C (-10~60 °C), 습도 ±6 %RH typ. (15~35 °C, 20~65 %RH) / ±9 %RH
//          (SCD4x 데이터시트 v1.7 p.3 Table 2·3). 자체 발열·설치 상태 영향, 온도 오프셋을 맞춰야 이 값
struct TempModeInfo {
  const char* name;
  const char* acc;  // 둘째 줄 (14px, 줄 안 212px)
};
constexpr TempModeInfo kTempModes[ui::kTempModeCount] = {
    {"자동 (권장)", "SHT45 · SEN68 · SCD41 순서"},
    {"SHT45", "±0.1°C · ±1.0%RH (typ.)"},
    {"SEN68", "±0.45°C · ±4.5%RH (오프셋)"},
    {"SCD41", "±0.8°C · ±6%RH (15~35°C)"},
};

void drawTempSource(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  drawHeader(c, "온습도 출처", "메뉴", ctx.touch);
  const int mode = ctx.menu->settings().temp_source_mode;
  const float tv[ui::kTempModeCount] = {s.temp_c, s.sht45_temp_c, s.sen68_temp_c, s.scd41_temp_c};
  const float hv[ui::kTempModeCount] = {s.rh, s.sht45_rh, s.sen68_rh, s.scd41_rh};
  for (int m = 0; m < ui::kTempModeCount; ++m) {
    const ui::Rect r = L::tempModeRow(m);
    const bool sel = m == mode;
    c.fillRoundRect(r.x, r.y, r.w, r.h, 5, ctx.touch.on(r) ? kTilePress : (sel ? kSelFill : kTile));
    if (sel) c.drawRoundRect(r.x, r.y, r.w, r.h, 5, kAccent);
    text(c, fontLabel(), sel ? kText : kDim, middle_left, r.x + 10, r.y + 16, kTempModes[m].name);
    // 오른쪽: 지금 값 (자동은 대표 값과 출처). 소수 둘째 자리까지 (사용자 2026-12-25): 드라이버가 raw에서 바꾼
    // 값 그대로 (SHT45·SCD41 약 0.003°C, SEN68 0.005°C·0.01%RH 해상도), 메인·그래프·API 자릿수는 그대로.
    // "23.40°C 42.31%RH" 약 112px → x 114~226, 이름 "자동 (권장)" x 14~91과 안 겹침
    char t[12], h[12], buf[32];
    ui::formatFixed(t, sizeof t, tv[m], 2);
    ui::formatFixed(h, sizeof h, hv[m], 2);
    snprintf(buf, sizeof buf, "%s°C %s%%RH", t, h);
    text(c, fontLabel(), isnan(tv[m]) ? kFaint : kText, middle_right, r.x + r.w - 10, r.y + 16, buf);
    text(c, fontLabel(), kDim, middle_left, r.x + 10, r.y + 37, kTempModes[m].acc);
  }
  char now[40];
  static const char* const kSrcName[] = {"없음", "SHT45", "SEN68", "SCD41"};  // ui::TempSource 순서
  snprintf(now, sizeof now, "지금 대표 값: %s", kSrcName[static_cast<int>(s.temp_source)]);
  text(c, fontLabel(), kDim, middle_left, 8, 256, now);
  text(c, fontLabel(), kDim, middle_left, 8, 274, "정확도 = 데이터시트 typ. 값");
  text(c, fontLabel(), kDim, middle_left, 8, 292, "고정하면 센서가 없을 때 --");
}

// --- 센서 값 무시 (사용자 2026-12-27, UI_DESIGN §3.3): 메뉴와 같은 줄, 오른쪽 사용(초록)·무시(회색) -------------------
void drawIgnoreValues(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "센서 값 무시", "메뉴", ctx.touch);
  static const char* const kGroup[L::kIgnoreGroupCount] = {"전압", "센서"};
  for (int g = 0; g < L::kIgnoreGroupCount; ++g) {
    const int y = L::ignoreHeadY(g) + L::kMenuHeadH / 2;
    text(c, fontLabel(), kDim, middle_left, 8, y, kGroup[g]);
    c.drawFastHLine(38, y, kWidth - 46, kGrid);
  }
  for (int i = 0; i < ui::kIgnoreRows; ++i) {
    const ui::Rect r = L::ignoreRow(i);
    const bool off = (ctx.menu->settings().ignore_mask & ui::kIgnoreRowBit[i]) != 0;
    c.fillRoundRect(r.x, r.y, r.w, r.h, 4, ctx.touch.on(r) ? kTilePress : kTile);
    text(c, fontLabel(), kText, middle_left, 12, r.y + r.h / 2, ui::ignoreRowLabel(i));
    text(c, fontLabel(), off ? kDim : kOk, middle_right, kWidth - 12, r.y + r.h / 2, off ? "무시" : "사용");
  }
  text(c, fontLabel(), kDim, middle_left, 8, 250, "줄을 누르면 바로 적용됩니다");
  text(c, fontLabel(), kDim, middle_left, 8, 268, "무시: 값은 --, 경고·그래프 제외");
  text(c, fontLabel(), kDim, middle_left, 8, 286, "읽기와 점검 기록은 계속합니다");
}

void drawTouchCal(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "터치 보정", "메뉴", ctx.touch);
  const char* lines[] = {"[시작]을 누르면 네 모서리에", "차례로 화살표가 나옵니다.", "화살표 끝을 펜이나 손톱으로",
                         "정확히 눌러 주세요.", "", "보정값은 바로 저장됩니다.",
                         "터치가 어긋나 메뉴를 못 쓰면", "보드의 BOOT 버튼을 2초 누르세요."};
  for (int i = 0; i < 8; ++i)
    text(c, fontLabel(), i >= 6 ? kWarn : kText, middle_center, kWidth / 2, 50 + i * 20, lines[i]);
  drawButton(c, L::kTouchCalStart, "시작", ctx.touch, selectedStyle(true));
}

}  // namespace

// --- 연결 상태 (메뉴 통신 두 줄·Wi-Fi·허브 연결 화면, 사용자 2026-12-25) ----------------------------
namespace {
ui::LinkWait g_wifi_wait, g_hub_wait;  // 켠 뒤 "켜짐"으로 기다리는 중인지 (화면을 그릴 때마다 갱신)
bool g_wifi_waiting = false, g_hub_waiting = false;

void updateLinkWait(const PageContext& ctx) {
  const uint32_t now = millis();
  const ui::Settings& st = ctx.menu->settings();
  const ui::Snapshot& s = *ctx.snapshot;
  g_wifi_wait.update(now, st.wifi_enabled, s.wifi_connected);
  // 허브는 허브 켬 + Wi-Fi 켬일 때만 기다림 (Wi-Fi를 다시 켜면 허브도 처음부터 기다림)
  g_hub_wait.update(now, st.hub_enabled && st.wifi_enabled, s.hub_online);
  g_wifi_waiting = g_wifi_wait.waiting(now, ui::kWifiWaitMs);
  g_hub_waiting = g_hub_wait.waiting(now, ui::kHubWaitMs);
}
}  // namespace

ui::LinkStatus wifiLink(const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  return ui::wifiLinkStatus(ctx.menu->settings().wifi_enabled, s.ssid[0] != '\0', s.wifi_connected, g_wifi_waiting);
}

ui::LinkStatus hubLink(const PageContext& ctx) {
  const ui::Settings& st = ctx.menu->settings();
  return ui::hubLinkStatus(st.hub_enabled, ctx.hub_registered, st.wifi_enabled, ctx.snapshot->hub_online, g_hub_waiting);
}

Ink linkColor(ui::LinkStatus st) {
  switch (st) {
    case ui::LinkStatus::On: return kAccent;
    case ui::LinkStatus::NeedsSetup:
    case ui::LinkStatus::Disconnected: return kDanger;
    case ui::LinkStatus::Connected: return kOk;
    default: return kDim;
  }
}

void drawPage(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  setPalette(c, ctx.menu->page() == ui::Page::PanelConfirm);  // 다른 화면으로 가면 저절로 원래 색
  updateLinkWait(ctx);
  beatReset();  // 값 갱신 점 자리 (이 그리기에서 다시 적음)
  if (ctx.menu->page() != ui::Page::Main) c.fillScreen(kBg);
  switch (ctx.menu->page()) {
    case ui::Page::Main: drawMain(c, ctx); break;
    case ui::Page::Graph: drawGraph(c, ctx); break;
    case ui::Page::VoltageGraph: drawVoltageGraph(c, ctx); break;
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
    case ui::Page::StMode: drawStMode(c, ctx); break;
    case ui::Page::StDirect: drawStDirect(c, ctx); break;
    case ui::Page::ApiToken: drawApiToken(c, ctx); break;
    case ui::Page::Info: drawInfo(c, ctx); break;
    case ui::Page::TempSource: drawTempSource(c, ctx); break;
    case ui::Page::FontSizes: drawFontSizes(c, ctx); break;
    case ui::Page::Reboot: drawReboot(c, ctx); break;
    case ui::Page::Clock: drawClock(c, ctx); break;
    case ui::Page::EventLog: drawEventLog(c, ctx); break;
    case ui::Page::EventLogView: drawEventLogView(c, ctx); break;
    case ui::Page::Offsets: drawOffsets(c, ctx); break;
    case ui::Page::OffsetEdit: drawOffsetEdit(c, ctx); break;
    case ui::Page::Tuning: drawTuning(c, ctx); break;
    case ui::Page::Remote: drawRemote(c, ctx); break;
    case ui::Page::PanelChip: drawPanelChip(c, ctx); break;
    case ui::Page::PanelConfirm: drawPanelConfirm(c, ctx); break;
    case ui::Page::IgnoreValues: drawIgnoreValues(c, ctx); break;
    case ui::Page::SensorFn: drawFunctionList(c, ctx); break;
    case ui::Page::FnFanClean:
    case ui::Page::FnSen68Reset:
    case ui::Page::FnSht45Heat:
    case ui::Page::FnSelfTest:
    case ui::Page::FnInterval:
    case ui::Page::FnAsc:
    case ui::Page::FnFactoryReset: drawFunctionPage(c, ctx); break;
  }
  if (ctx.revert_notice != nullptr) {
    beatReset();  // 상자 밑 값 갱신 점을 LCD에 바로 칠하지 않게 (beatRefresh)
    drawRevertNotice(c, ctx.revert_notice);
  }
}

}  // namespace screen
