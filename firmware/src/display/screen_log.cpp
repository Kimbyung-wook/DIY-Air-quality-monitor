// 시각 설정·점검 기록 화면 (사용자 2026-12-26, UI_DESIGN.md §3.3). 날짜 계산은 lib/ui/clock_edit, 좌표는 touch_layout.h
#include "screen_pages.h"

#include <stdio.h>

#include "font_text.h"

namespace screen {

namespace L = ui::layout;
using lgfx::middle_center;
using lgfx::middle_left;
using lgfx::middle_right;

void drawClock(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  const ui::LocalDateTime& t = ctx.menu->clockEdit();
  drawHeader(c, "시각 설정", "취소", ctx.touch);
  static const char* const kNames[ui::kClockFieldCount] = {"연", "월", "일", "시", "분"};
  const int v[ui::kClockFieldCount] = {t.year, t.month, t.day, t.hour, t.minute};
  for (int i = 0; i < ui::kClockFieldCount; ++i) {
    const ui::Rect m = L::clockMinus(i);
    char buf[8];
    snprintf(buf, sizeof buf, i < 3 ? "%d" : "%02d", v[i]);
    text(c, fontMid(), kText, middle_left, 12, m.y + m.h / 2, kNames[i]);
    stepperText(c, m, L::clockPlus(i), buf, ctx.touch, &fonts::FreeSansBold12pt7b);  // 두 버튼 사이 72px ("2099" 약 53px)
  }
  // 지금 시계의 상태 한 줄 + 저장 안내 한 줄
  const bool known = s.time_synced && s.epoch != 0;
  const char* now = !known ? "지금 시각 모름" : s.time_from_hub ? "지금은 허브 시각 (허브가 우선)" : "지금은 직접 맞춘 시각";
  text(c, fontLabel(), known ? kDim : kWarn, middle_center, kWidth / 2, 228, now);
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 247, "[저장]을 누를 때가 0초");
  drawButton(c, L::kFooterLeft, "취소", ctx.touch);
  drawButton(c, L::kFooterRight, "저장", ctx.touch, selectedStyle(true));
}

void drawEventLog(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  const int tz = ctx.info != nullptr ? ctx.info->tz_offset_min : ui::kTzDefaultMin;
  drawHeader(c, "점검 기록", "메뉴", ctx.touch);
  char start[16] = "-", run[16] = "-", count[20], used[8];
  if (s.log_on || s.log_records > 0) {
    ui::formatLocalDateTime(start, sizeof start, s.log_started_epoch, tz);  // 0 = "모름"
    ui::formatUptime(run, sizeof run, s.log_run_s);
  }
  snprintf(count, sizeof count, "%lu건", static_cast<unsigned long>(s.log_records));
  snprintf(used, sizeof used, "%d%%", ui::logUsedPct(s.log_bytes, s.log_cap_bytes));
  const struct { const char* name; const char* value; uint16_t color; } rows[] = {
      {"상태", !s.log_fs_ok ? "저장 불가" : s.log_on ? "기록 중" : "꺼짐", !s.log_fs_ok ? kDanger : s.log_on ? kOk : kDim},
      {"시작 시각", start, kText},
      {"기록 시간", run, kText},
      {"건수", count, kText},
      {"용량", used, kText},
  };
  for (int i = 0; i < 5; ++i) {
    const int y = 38 + i * 22;
    text(c, fontLabel(), kDim, middle_left, 12, y, rows[i].name);
    text(c, fontLabel(), rows[i].color, middle_right, kWidth - 12, y, rows[i].value);
  }
  if (!s.time_synced || s.epoch == 0) text(c, fontLabel(), kWarn, middle_center, kWidth / 2, 154, s.log_on ? "시각 설정 필요" : "시각 설정 필요 (시작은 됨)");
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 176, "전원을 꺼도 [종료]까지 이어짐");

  ButtonStyle off;  // 막힌 버튼: 흐리게, 눌린 색 없음 (센서 기능 화면과 같음)
  off.stroke = kGrid;
  off.color = kFaint;
  if (s.log_on) drawButton(c, L::kLogToggle, "종료", ctx.touch);
  else if (ctx.menu->logCanStart()) drawButton(c, L::kLogToggle, "시작", ctx.touch, selectedStyle(true));
  else drawButton(c, L::kLogToggle, "시작", TouchView(), off);
  if (ctx.menu->logCanErase()) drawButton(c, L::kLogErase, "삭제 (2초)", ctx.touch, holdStyle(kDanger, kDanger));
  else drawButton(c, L::kLogErase, "삭제 (2초)", TouchView(), off);
}

}  // namespace screen
