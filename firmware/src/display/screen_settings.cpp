// 설정 화면: 경고 기준·편집 (UI_DESIGN.md §3.4), 화면·취침 모드·메인 화면 구성, CO2 보정·설치 고도 (§3.3)
#include "screen_pages.h"

#include "font_text.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ui_logic.h"

namespace screen {

namespace L = ui::layout;
using lgfx::middle_center;
using lgfx::middle_left;
using lgfx::middle_right;

namespace {

void bigNumber(lgfx::LGFX_Sprite& c, int value, int y, const TouchView& t) {
  ButtonStyle st;
  st.font = &fonts::FreeSansBold18pt7b;  // "-" "+"만 (efontKR_24는 플래시를 많이 씀)
  drawButton(c, L::kBigMinus, "-", t, st);
  drawButton(c, L::kBigPlus, "+", t, st);
  char buf[12];
  snprintf(buf, sizeof buf, "%d", value);
  text(c, fontBigNum(), kText, middle_center, kWidth / 2, y, buf);
}

void footer(lgfx::LGFX_Sprite& c, const char* right, const TouchView& t) {
  drawButton(c, L::kFooterLeft, "취소", t);
  drawButton(c, L::kFooterRight, right, t, selectedStyle(true));
}

}  // namespace

// --- 경고 기준 (§3.4, REQ-UI-10·12·11·08) -------------------------------------------------

void drawThresholds(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  // 표 (DEC-UI-38, 2026-12-05 사용자 결정 "표 형식이 보기 좋은데"): 항목·단위·경고·위험 4열, 머리줄·값·단위 14 (DEC-UI-41).
  // 조건 열은 없음 (편집 화면에). 범위 조건은 "18~28", 기본값과 다르면(조건 포함) 값 뒤 '*'
  drawHeader(c, "경고 기준", "메뉴", ctx.touch);
  const int hy = L::kThrHeadY + L::kThrHeadH / 2;
  c.fillRect(0, L::kThrHeadY, kWidth, L::kThrHeadH, kTableHead);
  text(c, fontLabel(), kDim, middle_left, L::kThrColLabelX, hy, "항목");
  text(c, fontLabel(), kDim, middle_left, L::kThrColUnitX, hy, "단위");
  text(c, fontLabel(), kWarn, middle_center, L::kThrColWarnX, hy, "경고");
  text(c, fontLabel(), kDanger, middle_center, L::kThrColDangerX, hy, "위험");
  for (int r = 0; r < ui::kThresholdRows; ++r) {
    const int k = ui::thresholdRowItem(r);
    const ui::Rect row = L::thresholdRow(r);
    const ui::Threshold& t = ctx.menu->settings().thr[k];
    const ui::Threshold& d = ui::defaultThreshold(k);
    if (ctx.touch.on(row)) c.fillRect(row.x, row.y, row.w, row.h, kTilePress);
    const int y = row.y + row.h / 2;
    char w[24], dd[24];
    const int dec = ui::thresholdDecimals(t.warn[0]) | ui::thresholdDecimals(t.warn[1]) |
                    ui::thresholdDecimals(t.danger[0]) | ui::thresholdDecimals(t.danger[1]);
    ui::formatThresholdValues(w, sizeof w - 1, t, false, dec);
    ui::formatThresholdValues(dd, sizeof dd - 1, t, true, dec);
    if (!ui::sameThresholdValues(t, d, false)) strcat(w, "*");
    if (!ui::sameThresholdValues(t, d, true)) strcat(dd, "*");
    text(c, fontLabel(), kText, middle_left, L::kThrColLabelX, y, ui::itemInfo(k).label);
    text(c, fontLabel(), kDim, middle_left, L::kThrColUnitX, y, ui::itemInfo(k).unit);
    text(c, fontLabel(), kWarn, middle_center, L::kThrColWarnX, y, w);
    text(c, fontLabel(), kDanger, middle_center, L::kThrColDangerX, y, dd);
    c.drawFastHLine(0, row.y + row.h - 1, kWidth, kGrid);
  }
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 306, "* 바꾼 값 · 줄 누르면 편집");
}

void drawThrEdit(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Menu& m = *ctx.menu;
  const int k = m.thresholdEditItem();
  const ui::Threshold& e = m.thresholdEdit();
  const ui::Threshold& d = ui::defaultThreshold(k);
  const bool range = ui::isRangeCond(e.cond);
  char title[40];
  snprintf(title, sizeof title, "%s 기준 %s", ui::itemInfo(k).label, ui::itemInfo(k).unit);  // 괄호 없이: 최대 "PM2.5 기준 ug/m³" 128px, [< 취소] 14와 9px 띄움
  drawHeader(c, title, "취소", ctx.touch);
  for (int i = 0; i < 4; ++i) {
    drawButton(c, L::condButton(i), ui::condLabel(static_cast<ui::Cond>(i)), ctx.touch,
               selectedStyle(static_cast<int>(e.cond) == i, fontLabel()));  // 56px 칸: 14 ("범위 내" 49px)
  }
  const ui::ThresholdSpec& sp = ui::thresholdSpec(k);
  const int dec = (sp.step < 1.0f) ? 1 : 0;
  for (int blk = 0; blk < 2; ++blk) {
    const bool danger = blk == 1;
    const int y = danger ? L::kThrDangerY : L::kThrWarnY;
    const Ink col = danger ? kDanger : kWarn;
    pillText(c, fontLabel(), col, middle_left, 8, y + 15, danger ? "위험" : "경고");  // 단계 색 알약 (DEC-UI-42)
    if (range) text(c, fontMid(), kDim, middle_center, 138, y + 15, "~");
    for (int j = 0; j < (range ? 2 : 1); ++j) {
      const int box = blk * 2 + j;
      const ui::Rect r = L::thresholdBox(box, range);
      const bool sel = m.thresholdEditBox() == box;
      c.fillRoundRect(r.x, r.y, r.w, r.h, 4, sel ? kSelFill : kTile);
      c.drawRoundRect(r.x, r.y, r.w, r.h, 4, sel ? kAccent : kLine);
      char num[12];
      const float v = danger ? e.danger[j] : e.warn[j];
      ui::formatFixed(num, sizeof num, v, (dec || ui::thresholdDecimals(v)) ? 1 : 0);
      text(c, &fonts::FreeSansBold12pt7b, col, middle_center, r.x + r.w / 2, r.y + r.h / 2 + 1, num);
    }
    char src[64];
    if (ui::sameThresholdValues(e, d, danger)) {
      snprintf(src, sizeof src, "%s", ui::thresholdSource(k, danger));
    } else {
      char dv[24];
      ui::formatThresholdValues(dv, sizeof dv, d, danger, 0);
      snprintf(src, sizeof src, "바꿈 · 기본 %s %s", dv, ui::condLabel(d.cond));
    }
    char fit[72];
    ui::fitText(fit, sizeof fit, src, 14, kWidth - 20);  // 근거 기관 14, 220px (test_ui가 기본 문구 폭 확인)
    text(c, fontLabel(), kDim, middle_left, 10, y + 42, fit);
  }
  const int box = m.thresholdEditBox();
  char sel[48], stepb[12];
  ui::formatFixed(stepb, sizeof stepb, sp.step, dec);
  snprintf(sel, sizeof sel, "선택: %s%s · 한 칸 %s", box < 2 ? "경고" : "위험",
           range ? (box % 2 == 0 ? " 아래" : " 위") : "", stepb);
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 196, sel);
  ButtonStyle big;
  big.font = &fonts::FreeSansBold18pt7b;  // "-" "+"만 (efontKR_24는 플래시를 많이 씀)
  drawButton(c, L::kThrMinus, "-", ctx.touch, big);
  drawButton(c, L::kThrPlus, "+", ctx.touch, big);
  if (m.thresholdEditError() != ui::ThresholdError::None)
    text(c, fontLabel(), kDanger, middle_center, kWidth / 2, 256, ui::thresholdErrorText(m.thresholdEditError()));
  drawButton(c, L::kThrDefault, "기본값으로", ctx.touch);
  drawButton(c, L::kThrSave, "저장", ctx.touch, selectedStyle(true));
}

// --- 보정 (전압·센서 오프셋, 사용자 2026-12-27) --------------------------------------------------

namespace {
void formatOffset(char* buf, size_t n, float v, int decimals) {  // "+0.5", "-119", "0"
  char num[12];
  ui::formatFixed(num, sizeof num, v, v == 0.0f ? 0 : decimals);
  snprintf(buf, n, "%s%s", v > 0.0f ? "+" : "", num);
}
}  // namespace

void drawOffsets(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const int top = L::kMenuTop, view = kHeight - top, scroll = ctx.menu->scroll();
  c.setClipRect(0, top, kWidth, view);
  for (int g = 0; g < L::kOffsetGroupCount; ++g) {
    const int y = L::offsetHeadY(g) - scroll + L::kMenuHeadH / 2;
    text(c, fontLabel(), kDim, middle_left, 8, y, ui::offsetGroupLabel(g));
    const int x = 14 + ui::textWidthPx(ui::offsetGroupLabel(g), 14);
    c.drawFastHLine(x, y, kWidth - 8 - x, kGrid);
  }
  for (int i = 0; i < ui::kOffsetItems; ++i) {
    ui::Rect r = L::offsetRow(i);
    r.y -= scroll;
    if (r.y + r.h <= top || r.y >= kHeight) continue;
    const ui::OffsetInfo& o = ui::offsetInfo(i);
    const float v = ctx.menu->offsets().v[i];
    c.fillRoundRect(r.x, r.y, r.w, r.h, 4, ctx.touch.on(r) && ctx.touch.y >= top ? kTilePress : kTile);
    text(c, fontLabel(), kText, middle_left, 12, r.y + r.h / 2, o.label);
    char num[16], right[32];
    formatOffset(num, sizeof num, v, o.off_decimals);
    snprintf(right, sizeof right, "%s %s >", num, o.off_unit);
    text(c, fontLabel(), v != 0.0f ? kAccent : kDim, middle_right, kWidth - 12, r.y + r.h / 2, right);
  }
  c.clearClipRect();
  drawHeader(c, "보정", "메뉴", ctx.touch);
  const int bh = view * view / L::kOffsetContentH;
  c.fillRect(kWidth - 3, top + (view - bh) * scroll / (L::kOffsetContentH - view), 3, bh, kFaint);
}

void drawOffsetEdit(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const int i = ctx.menu->offsetEditItem();
  const ui::OffsetInfo& o = ui::offsetInfo(i);
  const float off = ctx.menu->offsetEdit();
  drawHeader(c, o.title, "취소", ctx.touch);
  // 센서 값 → 보정 값 (편집 중인 오프셋으로 바로 계산). 값이 없으면 둘 다 "--"
  const ui::Rect& box = L::kOffsetValues;
  c.fillRoundRect(box.x, box.y, box.w, box.h, 5, kTile);
  const float raw = ctx.offset_raw != nullptr ? ctx.offset_raw[i] : NAN;
  const float v[2] = {raw, ui::offsetApplied(i, raw, off)};
  static const char* const kName[2] = {"센서 값", "보정 값"};
  for (int k = 0; k < 2; ++k) {
    const int x = k == 0 ? 60 : 180;
    char num[16];
    ui::formatFixed(num, sizeof num, v[k], o.decimals);
    text(c, fontLabel(), kDim, middle_center, x, box.y + 12, kName[k]);
    text(c, &fonts::FreeSansBold12pt7b, isnan(v[k]) ? kFaint : kText, middle_center, x, box.y + 38, num);
    text(c, fontLabel(), kDim, middle_center, x, box.y + 62, o.unit);
  }
  const int ay = box.y + 38;  // 화살표 (글꼴에 없어 선으로)
  c.drawFastHLine(112, ay, 16, kDim);
  for (int k = 1; k <= 4; ++k) c.drawFastVLine(128 - k, ay - k, 2 * k + 1, kDim);

  ButtonStyle big;
  big.font = &fonts::FreeSansBold18pt7b;
  drawButton(c, L::kOffsetMinus, "-", ctx.touch, big);
  drawButton(c, L::kOffsetPlus, "+", ctx.touch, big);
  char num[16], buf[48], step[12], lim[12];
  formatOffset(num, sizeof num, off, o.off_decimals);
  text(c, &fonts::FreeSansBold18pt7b, off != 0.0f ? kAccent : kText, middle_center, kWidth / 2, 132, num);
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 156, o.off_unit);
  ui::formatFixed(step, sizeof step, o.step, o.step < 1.0f ? 1 : 0);
  ui::formatFixed(lim, sizeof lim, o.limit, 0);
  snprintf(buf, sizeof buf, "오프셋 ±%s · 한 칸 %s", lim, step);
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 184, buf);
  for (int k = 0; k < 2; ++k)
    if (o.note[k] != nullptr) text(c, fontLabel(), kWarn, middle_center, kWidth / 2, 212 + k * 18, o.note[k]);
  drawButton(c, L::kThrDefault, "0으로", ctx.touch);
  drawButton(c, L::kThrSave, "저장", ctx.touch, selectedStyle(true));
}

// --- 화면 설정 -------------------------------------------------------------------------

void drawDisplay(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Settings& st = ctx.menu->settings();
  drawHeader(c, "화면", "메뉴", ctx.touch);
  // 글자 16 (사용자 2026-12-05: 값·이름을 크게)
  text(c, fontMid(), kText, middle_left, 12, 44, "화면 상시 켜기");
  drawButton(c, L::kAlwaysOnToggle, st.always_on ? "켬" : "끔", ctx.touch, selectedStyle(st.always_on));
  if (ctx.menu->brightnessAdjustable()) {
    text(c, fontMid(), kText, middle_left, 12, 90, "밝기 (%)");
    stepper(c, L::kBrightMinus, L::kBrightPlus, st.brightness_pct, ctx.touch);
  } else {
    text(c, fontMid(), kFaint, middle_left, 12, 90, "밝기: 고정 배선 (조절 불가)");
  }
  text(c, fontMid(), kText, middle_left, 12, 136, "유지 (초)");  // [-](x 100)와 겹치지 않게 짧게
  stepper(c, L::kTimeoutMinus, L::kTimeoutPlus, st.screen_timeout_s, ctx.touch);
  // 메인 복귀 (B1): 메인 밖 화면에서 터치 없이 이 시간 뒤 메인으로 (화면 꺼짐과 별개)
  text(c, fontMid(), kText, middle_left, 12, 182, "복귀 (초)");
  stepper(c, L::kMenuTimeoutMinus, L::kMenuTimeoutPlus, st.menu_timeout_s, ctx.touch);
  // 취침 모드 줄 (REQ-UI-38·39) → 누르면 취침 모드 화면
  char buf[24];
  if (st.sleep_enabled) {
    char a[6], b[6];
    ui::formatHhmm(a, sizeof a, st.sleep_start_min);
    ui::formatHhmm(b, sizeof b, st.sleep_end_min);
    snprintf(buf, sizeof buf, "%s~%s  >", a, b);
  } else {
    snprintf(buf, sizeof buf, "끔  >");
  }
  drawEntryRow(c, L::kSleepEntry, "취침 모드", buf, st.sleep_enabled ? kAccent : kDim, ctx.touch);
  // 메인 화면 구성은 메뉴 첫 단계로 옮김 (B6, 2026-12-06)
  text(c, fontMid(), kText, middle_left, 12, 264, "화면 돌리기 (180°)");  // 사용자 2026-12-29
  drawButton(c, L::kFlipToggle, st.screen_flip ? "켬" : "끔", ctx.touch, selectedStyle(st.screen_flip));
  text(c, fontMid(), kDim, middle_left, 12, 300, "복귀: 터치 없으면 메인으로");
}

// 메인 화면 구성 (REQ-UI-41, DEC-UI-32): [전체]/[선택], 선택 구성의 1줄~4줄 항목 </> (전체면 흐리게)
void drawMainLayout(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Settings& st = ctx.menu->settings();
  const bool sel = st.main_layout == ui::kLayoutSelect;
  drawHeader(c, "메인 화면 구성", "메뉴", ctx.touch);
  text(c, fontLabel(), kText, middle_left, 12, 44, "구성");
  drawButton(c, L::kLayoutAllBtn, "전체", ctx.touch, selectedStyle(!sel));
  drawButton(c, L::kLayoutSelBtn, "선택", ctx.touch, selectedStyle(sel));
  ButtonStyle arrow;
  arrow.font = fontMid();
  if (!sel) {
    arrow.stroke = kGrid;
    arrow.color = kFaint;
  }
  const TouchView none;  // 흐린 줄은 눌린 색도 없음
  for (int k = 0; k < ui::kMainRows; ++k) {
    const ui::Rect p = L::layoutRowPrev(k), n = L::layoutRowNext(k);
    char lbl[8];
    snprintf(lbl, sizeof lbl, "%d줄", k + 1);
    text(c, fontLabel(), sel ? kText : kFaint, middle_left, 12, p.y + p.h / 2, lbl);
    drawButton(c, p, "<", sel ? ctx.touch : none, arrow);
    drawButton(c, n, ">", sel ? ctx.touch : none, arrow);
    pillText(c, fontLabel(), sel ? kText : kFaint, middle_center, (p.x + p.w + n.x) / 2, p.y + p.h / 2,
         ui::itemInfo(st.main_rows[k]).label);
  }
  text(c, fontLabel(), kDim, middle_left, 12, 254, "전체: 2열 5행 타일 10개");
  text(c, fontLabel(), kDim, middle_left, 12, 272, "선택: 온도·습도 + 고른 4줄");
  text(c, fontLabel(), kDim, middle_left, 12, 290, "바로 적용, 몇 초 뒤 저장");
}

// 취침 모드 (REQ-UI-38·39, DES-UI-06): 켜기·시작·끝(10분 단위, 자정 넘김 가능)·취침 밝기
void drawSleep(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Settings& st = ctx.menu->settings();
  drawHeader(c, "취침 모드", "화면", ctx.touch);
  text(c, fontMid(), kText, middle_left, 12, 44, "취침 모드");
  drawButton(c, L::kSleepToggle, st.sleep_enabled ? "켬" : "끔", ctx.touch, selectedStyle(st.sleep_enabled));
  char a[6], b[6];
  ui::formatHhmm(a, sizeof a, st.sleep_start_min);
  ui::formatHhmm(b, sizeof b, st.sleep_end_min);
  text(c, fontMid(), kText, middle_left, 12, 90, "시작");
  stepperText(c, L::kSleepStartMinus, L::kSleepStartPlus, a, ctx.touch);
  text(c, fontMid(), kText, middle_left, 12, 136, "끝");
  stepperText(c, L::kSleepEndMinus, L::kSleepEndPlus, b, ctx.touch);
  if (ctx.menu->brightnessAdjustable()) {
    text(c, fontMid(), kText, middle_left, 12, 182, "밝기 (%)");  // "취침 밝기"는 [-]에 닿아 줄임
    stepper(c, L::kSleepBrMinus, L::kSleepBrPlus, st.sleep_brightness_pct, ctx.touch);
  }
  text(c, fontMid(), kDim, middle_left, 12, 220, "허브 시각을 받은 뒤 적용");
  text(c, fontMid(), kDim, middle_left, 12, 242, "취침 중엔 상시 켜기 무시");
  text(c, fontMid(), kDim, middle_left, 12, 264, "오래 누르면 1시간씩");
}

// --- CO2 보정 · 설치 고도 ------------------------------------------------------------

void drawCo2Set(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "CO2 보정 (1/2)", "취소", ctx.touch);
  text(c, fontLabel(), kText, middle_center, kWidth / 2, 44, "기준 농도를 맞추세요");
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 64, "실외 공기는 약 420 ppm");
  bigNumber(c, ctx.menu->frcPpm(), 134, ctx.touch);
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 168, "ppm");
  text(c, fontLabel(), kWarn, middle_center, kWidth / 2, 214, "창밖 공기에 5분 이상 둔 뒤 실행");
  footer(c, "다음", ctx.touch);
}

void drawCo2Confirm(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "CO2 보정 (2/2)", nullptr, ctx.touch);
  char buf[32];
  pillText(c, fontMid(), kText, middle_center, kWidth / 2, 70, "CO2 보정을 실행할까요?");  // 16 알약 (DEC-UI-42)
  snprintf(buf, sizeof buf, "기준 %d ppm", ctx.menu->frcPpm());
  text(c, fontLabel(), kText, middle_center, kWidth / 2, 98, buf);
  text(c, fontLabel(), kWarn, middle_center, kWidth / 2, 126, "보정값이 바뀌고 되돌릴 수 없음");
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 172, "실행은 2초 누르기");
  ButtonStyle cancel;
  cancel.font = fontMid();
  drawButton(c, L::kConfirmCancel, "취소", ctx.touch, cancel);
  drawButton(c, L::kConfirmRun, "실행", ctx.touch, holdStyle(kDanger, kDanger, fontMid()));
}

void drawAltitude(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "설치 고도 (m)", "취소", ctx.touch);
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 44, "SCD41 압력 보정에 씀");
  bigNumber(c, ctx.menu->altitudeEdit(), 136, ctx.touch);
  char buf[32];
  snprintf(buf, sizeof buf, "%d ~ %d (한 칸 %d)", ui::kAltitudeRange.min, ui::kAltitudeRange.max, ui::kAltitudeRange.step);
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 190, buf);
  footer(c, "저장", ctx.touch);
}

}  // namespace screen
