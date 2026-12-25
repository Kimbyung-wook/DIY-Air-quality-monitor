// 센서 기능 목록과 하위 화면 7개 (0.4.1, 사용자 2026-12-25, UI_DESIGN.md §3.3).
// 판정·문구는 lib/ui/sensor_functions, 좌표는 touch_layout.h, 2초 누름은 재부팅 화면과 같은 부품(holdStyle)
#include "screen_pages.h"

#include <stdio.h>

#include "sensor_functions.h"

namespace screen {

namespace L = ui::layout;
using lgfx::middle_center;
using lgfx::middle_left;
using lgfx::middle_right;
using ui::FnRow;

namespace {

// 뒤로 이름: "센서 기능"은 82px라 가운데 제목 "공장 초기화"(x 76~)와 겹쳐 짧게
constexpr const char* kBackLabel = "기능";

void line(lgfx::LGFX_Sprite& c, uint16_t color, int y, const char* s) {
  text(c, fontLabel(), color, middle_center, kWidth / 2, y, s);
}

uint16_t toneColor(ui::FnTone t) {
  switch (t) {
    case ui::FnTone::Good: return kOk;
    case ui::FnTone::Bad: return kDanger;
    default: return kAccent;
  }
}

uint16_t fanColor(sensors::FanState s) {
  switch (s) {
    case sensors::FanState::Ok: return kOk;
    case sensors::FanState::SpeedWarn: return kWarn;
    case sensors::FanState::Stopped: return kDanger;
    case sensors::FanState::Cleaning: return kAccent;
    default: return kDim;
  }
}

// [실행] 2초 버튼 (막혔으면 흐리게) + 아래 진행·결과 한 줄 + 막힌 까닭 한 줄
void runArea(lgfx::LGFX_Sprite& c, const PageContext& ctx, FnRow r, const char* label, bool danger = false) {
  const sensors::FunctionsView& v = ctx.menu->functions();
  line(c, kDim, 182, "실행은 2초 누르기");
  if (ui::fnCanRun(v, ui::fnRowAction(r))) {
    drawButton(c, L::kFnRun, label, ctx.touch, holdStyle(danger ? kDanger : kAccent, danger ? kDanger : kHoldAccent, fontMid()));
  } else {
    ButtonStyle off;
    off.stroke = kGrid;
    off.color = kFaint;
    drawButton(c, L::kFnRun, label, TouchView(), off);  // 눌린 색도 없음
  }
  char buf[48];
  const ui::FnTone tone = ui::formatFnStatus(buf, sizeof buf, v, r);
  if (tone != ui::FnTone::None) text(c, fontMid(), toneColor(tone), middle_center, kWidth / 2, 266, buf);
  const char* why = ui::fnBlockedText(v, r);
  if (why != nullptr) line(c, kDim, 290, why);
}

void question(lgfx::LGFX_Sprite& c, const char* s) { pillText(c, fontMid(), kText, middle_center, kWidth / 2, 60, s); }

// 고르는 줄 2개 (온습도 출처와 같은 모양): 이름 + 설명
void choice(lgfx::LGFX_Sprite& c, const PageContext& ctx, int i, bool sel, const char* name, const char* note) {
  const ui::Rect r = L::fnChoiceRow(i);
  c.fillRoundRect(r.x, r.y, r.w, r.h, 5, ctx.touch.on(r) ? kTilePress : (sel ? kSelFill : kTile));
  if (sel) c.drawRoundRect(r.x, r.y, r.w, r.h, 5, kAccent);
  text(c, fontMid(), sel ? kText : kDim, middle_left, r.x + 10, r.y + 16, name);
  text(c, fontLabel(), kDim, middle_left, r.x + 10, r.y + 37, note);
}

void drawFanClean(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const sensors::FunctionsView& v = ctx.menu->functions();
  const int days = ctx.menu->settings().fan_clean_days;
  text(c, fontMid(), kText, middle_left, 12, 44, "자동 청소");
  char buf[40], when[16];
  if (days > 0) snprintf(buf, sizeof buf, "%d일", days);
  else snprintf(buf, sizeof buf, "끔");
  stepperText(c, L::kFanDaysMinus, L::kFanDaysPlus, buf, ctx.touch);
  line(c, kDim, 70, "끔, 1~30일마다");
  ui::formatLocalDateTime(when, sizeof when, v.fan_last_epoch, ctx.info != nullptr ? ctx.info->tz_offset_min : ui::kTzDefaultMin);
  snprintf(buf, sizeof buf, "마지막 청소  %s", when);
  line(c, kText, 100, buf);
  snprintf(buf, sizeof buf, "팬 상태  %s", ui::fanStateLabel(v.fan));
  line(c, fanColor(v.fan), 122, buf);
  line(c, kDim, 160, "약 10초 동안 측정을 멈춥니다");
  runArea(c, ctx, FnRow::FanClean, "지금 청소 (2초)");
}

void drawHeat(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  question(c, "SHT45를 말릴까요?");
  line(c, kText, 92, "1초 가열한 뒤 5분 동안");
  line(c, kText, 112, "SHT45 값을 쓰지 않습니다");
  const ui::HeatNote n = ctx.menu->heatNote();
  line(c, kDim, 138, n.line1);
  if (n.line2 != nullptr) line(c, kDim, 156, n.line2);
  runArea(c, ctx, FnRow::Sht45Heat, "가열 건조 (2초)");
}

}  // namespace

void drawFunctionList(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const sensors::FunctionsView& v = ctx.menu->functions();
  const ui::Settings& st = ctx.menu->settings();
  drawHeader(c, "센서 기능", "메뉴", ctx.touch);
  for (int g = 0; g < L::kFnGroupCount; ++g) {
    const int y = L::fnHeadY(g) + L::kMenuHeadH / 2;
    text(c, fontLabel(), kDim, middle_left, 8, y, ui::fnGroupLabel(g));
    c.drawFastHLine(50, y, kWidth - 58, kGrid);
  }
  for (int i = 0; i < ui::kFnRowCount; ++i) {
    const FnRow row = static_cast<FnRow>(i);
    const ui::Rect r = L::fnRow(i);
    const bool on = ui::fnRowEnabled(v, row);
    c.fillRoundRect(r.x, r.y, r.w, r.h, 4, on && ctx.touch.on(r) ? kTilePress : kTile);
    text(c, fontLabel(), on ? kText : kFaint, middle_left, 12, r.y + r.h / 2, ui::fnRowLabel(row));
    char right[24] = ">";
    uint16_t rc = kDim;
    if (!on) {
      snprintf(right, sizeof right, "응답 없음");
      rc = kFaint;
    } else if (row == FnRow::FanClean) {
      if (st.fan_clean_days > 0) snprintf(right, sizeof right, "%d일마다 >", st.fan_clean_days);
      else snprintf(right, sizeof right, "끔 >");
    } else if (row == FnRow::Interval) {
      snprintf(right, sizeof right, "%s >", st.scd41_fast ? "5초" : "30초");
    } else if (row == FnRow::Asc) {
      snprintf(right, sizeof right, "%s >", st.scd41_asc ? "켬" : "끔");
      if (st.scd41_asc) rc = kOk;
    }
    text(c, fontLabel(), rc, middle_right, kWidth - 12, r.y + r.h / 2, right);
  }
}

void drawFunctionPage(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const FnRow row = ui::fnRowOf(ctx.menu->page());
  const ui::Settings& st = ctx.menu->settings();
  drawHeader(c, ui::fnRowLabel(row), kBackLabel, ctx.touch);
  switch (row) {
    case FnRow::FanClean: drawFanClean(c, ctx); break;
    case FnRow::Sen68Reset:
      question(c, "SEN68을 재부팅할까요?");
      line(c, kText, 98, "VOC 학습이 처음부터");
      line(c, kText, 118, "다시 시작됩니다");
      runArea(c, ctx, row, "재부팅 (2초)");
      break;
    case FnRow::Sht45Heat: drawHeat(c, ctx); break;
    case FnRow::SelfTest:
      question(c, "SCD41을 진단할까요?");
      line(c, kText, 98, "약 10초 동안");
      line(c, kText, 118, "CO2 측정을 멈춥니다");
      runArea(c, ctx, row, "자가 진단 (2초)");
      break;
    case FnRow::Interval:
      choice(c, ctx, 0, !st.scd41_fast, "30초 (기본)", "저전력 측정");
      choice(c, ctx, 1, st.scd41_fast, "5초", "CO2 값이 더 자주 바뀜");
      line(c, kWarn, 164, "5초는 전류와 발열이 늘어납니다");
      line(c, kDim, 194, "바로 적용, 몇 초 뒤 저장");
      break;
    case FnRow::Asc:
      choice(c, ctx, 0, st.scd41_asc, "켬 (기본)", "센서가 스스로 기준을 맞춤");
      choice(c, ctx, 1, !st.scd41_asc, "끔", "CO2 보정 메뉴로 직접 맞춤");
      line(c, kText, 164, "켜면 주기적으로 바깥 공기 수준");
      line(c, kText, 184, "(약 420ppm)에 닿아야 정확합니다");
      line(c, kDim, 214, "바로 적용, 몇 초 뒤 저장");
      break;
    case FnRow::FactoryReset:
      question(c, "SCD41을 초기화할까요?");
      line(c, kDanger, 98, "CO2 보정 기록이 지워집니다");
      line(c, kDanger, 118, "되돌릴 수 없습니다");
      line(c, kDim, 146, "끝나면 CO2 보정을 다시 해야 함");
      runArea(c, ctx, row, "초기화 (2초)", true);
      break;
    default: break;
  }
}

}  // namespace screen
