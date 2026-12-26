// 시각 설정·점검 기록·기록 보기 화면 (사용자 2026-12-26, UI_DESIGN.md §3.3). 날짜 계산은 lib/ui/clock_edit, 기록 문구는 lib/ui/log_view, 좌표는 touch_layout.h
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
  const bool est = !known && s.time_estimated && s.epoch != 0;  // 전원 켤 때 저장된 마지막 시각 (사용자 2026-12-26)
  const char* now = est     ? "추정 (꺼져 있던 시간만큼 늦음)"
                    : !known ? "지금 시각 모름"
                    : s.time_from_hub ? "지금은 허브 시각 (허브가 우선)"
                                      : "지금은 직접 맞춘 시각";
  text(c, fontLabel(), known ? kDim : kWarn, middle_center, kWidth / 2, 228, now);
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 247, "[저장]을 누를 때가 0초");
  drawButton(c, L::kFooterLeft, "취소", ctx.touch);
  drawButton(c, L::kFooterRight, "저장", ctx.touch, selectedStyle(true));
}

uint16_t logStateColor(ui::LogState s) {
  return s == ui::LogState::Running ? kOk : (s == ui::LogState::Paused ? kAccent : kDim);
}

void drawEventLog(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  const ui::LogState st = ctx.menu->logState();
  const bool off = st == ui::LogState::Off;
  const int tz = ctx.info != nullptr ? ctx.info->tz_offset_min : ui::kTzDefaultMin;
  drawHeader(c, "점검 기록", "메뉴", ctx.touch);
  char state[32], start[16] = "-", run[16] = "-", count[20], used[8];
  if (!s.log_fs_ok) snprintf(state, sizeof state, "저장 불가");
  else if (off) snprintf(state, sizeof state, "%s", ui::logStateLabel(st));
  else snprintf(state, sizeof state, "%s (%u회차)", ui::logStateLabel(st), s.log_session);
  if (!off || s.log_records > 0) {
    ui::formatLocalDateTime(start, sizeof start, s.log_started_epoch, tz);  // 0 = "모름"
    ui::formatUptime(run, sizeof run, s.log_run_s);
  }
  snprintf(count, sizeof count, "%lu건", static_cast<unsigned long>(s.log_records));
  snprintf(used, sizeof used, "%d%%", ui::logUsedPct(s.log_bytes, s.log_cap_bytes));
  const struct { const char* name; const char* value; uint16_t color; } rows[] = {
      {"상태", state, s.log_fs_ok ? logStateColor(st) : kDanger},
      {"시작 시각", start, kText},
      {"기록 시간", run, kText},
      {"건수", count, kText},
      {"용량", used, kText},
  };
  for (int i = 0; i < 5; ++i) {
    const int y = 36 + i * 21;
    text(c, fontLabel(), kDim, middle_left, 12, y, rows[i].name);
    text(c, fontLabel(), rows[i].color, middle_right, kWidth - 12, y, rows[i].value);
  }
  if (!s.time_synced || s.epoch == 0)
    text(c, fontLabel(), kWarn, middle_center, kWidth / 2, 146, off ? "시각 설정 필요 (시작은 됨)" : "시각 설정 필요");
  const char* note = off ? "시작하면 새 회차, 앞 기록은 남음"
                         : (st == ui::LogState::Running ? "전원을 꺼도 [종료]까지 이어짐" : "중지 동안은 기록하지 않음");
  if (s.log_fs_ok) text(c, fontLabel(), kDim, middle_center, kWidth / 2, 168, note);

  if (off) {
    if (ctx.menu->logCanStart()) drawButton(c, L::kLogStart, "시작", ctx.touch, selectedStyle(true));
  } else {
    const bool paused = st == ui::LogState::Paused;
    drawButton(c, L::kLogPause, paused ? "재시작" : "중지", ctx.touch, selectedStyle(paused));
    drawButton(c, L::kLogStop, "종료", ctx.touch);
  }
  if (ctx.menu->logCanView()) drawButton(c, L::kLogOpen, "기록 보기", ctx.touch);
  if (ctx.menu->logCanErase()) drawButton(c, L::kLogErase, "모두 삭제 (2초)", ctx.touch, holdStyle(kDanger, kDanger));
}

void drawEventLogView(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::LogRowsRequest& q = ctx.menu->logRequest();
  const int tz = ctx.info != nullptr ? ctx.info->tz_offset_min : ui::kTzDefaultMin;
  const ui::LogRows* v = ctx.log_rows;
  const bool ready = v != nullptr && v->generation == q.generation;
  const int top = L::kLogTop, view = kHeight - top, scroll = ctx.menu->scroll();
  drawHeader(c, "기록 보기", "뒤로", ctx.touch);
  for (int i = 0; i < ui::kLogFilterCount; ++i) {
    const ui::LogFilter f = static_cast<ui::LogFilter>(i);
    drawButton(c, L::kLogFilterBtn[i], ui::logFilterLabel(f), ctx.touch, selectedStyle(f == q.filter, fontLabel()));
  }
  drawButton(c, L::kLogNewest, "최신순", ctx.touch, selectedStyle(q.newest_first, fontLabel()));
  drawButton(c, L::kLogOldest, "오래된순", ctx.touch, selectedStyle(!q.newest_first, fontLabel()));
  drawButton(c, L::kLogPageUp, "↑", ctx.touch, selectedStyle(false, fontLabel()));
  drawButton(c, L::kLogPageDown, "↓", ctx.touch, selectedStyle(false, fontLabel()));
  c.drawFastHLine(0, top - 1, kWidth, kGrid);
  if (!ready || v->total == 0) {
    text(c, fontMid(), kDim, middle_center, kWidth / 2, top + view / 2, ready ? "해당 기록 없음" : "읽는 중");
    return;
  }
  char buf[96], line[96];
  snprintf(buf, sizeof buf, "%lu건", static_cast<unsigned long>(v->total));
  text(c, fontLabel(), kDim, middle_center, 146, 64, buf);

  c.setClipRect(0, top, kWidth, view);
  for (int i = 0; i < v->n; ++i) {
    const uint32_t idx = v->offset + i;
    const int y = top + static_cast<int>(idx) * L::kLogRowH - scroll;
    if (y + L::kLogRowH <= top || y >= kHeight) continue;
    const ui::LogRow& r = v->rows[i];
    // 회차 경계: 목록 맨 위이거나 바로 앞줄과 회차가 다름
    const bool edge = idx == 0 || (i > 0 && v->rows[i - 1].session != r.session);
    c.drawFastHLine(4, y, kWidth - 12, edge ? kAccent : kGrid);
    ui::formatLogTime(buf, sizeof buf, r, tz);
    text(c, fontLabel(), kDim, middle_left, 6, y + 10, buf);
    int right = kWidth - 10;
    if (r.count > 1) {
      snprintf(buf, sizeof buf, "×%u", r.count);
      text(c, fontLabel(), kWarn, middle_right, right, y + 10, buf);
      right -= c.textWidth(buf) + 8;
    }
    if (edge) {
      snprintf(buf, sizeof buf, "%u회차", r.session);
      text(c, fontLabel(), kAccent, middle_right, right, y + 10, buf);
    }
    ui::formatLogText(buf, sizeof buf, r, tz);
    ui::fitText(line, sizeof line, buf, 14, kWidth - 16);
    text(c, fontLabel(), kText, middle_left, 6, y + 27, line);
  }
  c.clearClipRect();
  const int total = static_cast<int>(v->total) * L::kLogRowH;
  if (total > view) {  // 스크롤 막대
    const int bh = view * view / total < 20 ? 20 : view * view / total;
    c.fillRect(kWidth - 3, top + static_cast<int>(static_cast<int64_t>(view - bh) * scroll / (total - view)), 3, bh, kFaint);
  }
}

}  // namespace screen
