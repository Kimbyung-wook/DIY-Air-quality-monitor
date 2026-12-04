// 기기 정보 화면: 전압·펌웨어·가동·메모리·리셋·시각·팬 세정, 공장 초기화 (REQ-UI-26·37)
#include "screen_pages.h"

#include <stdio.h>

#include "power_monitor.h"
#include "ui_logic.h"

namespace screen {

namespace L = ui::layout;
using lgfx::middle_center;
using lgfx::middle_left;
using lgfx::middle_right;

void drawInfo(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  const ui::Snapshot& s = *ctx.snapshot;
  drawHeader(c, "기기 정보", "메뉴", ctx.touch);
  text(c, fontSmallBold(), kText, middle_left, 10, 34, "전압");
  text(c, fontTiny(), kDim, middle_right, 120, 34, "현재");
  text(c, fontTiny(), kDim, middle_right, 175, 34, "최저");
  text(c, fontTiny(), kDim, middle_right, 230, 34, "최고");
  const struct { const char* n; float v, lo, hi; bool bad; } rows[] = {
      {"5V", s.v5, s.v5_min, s.v5_max, power::v5Low(s.v5)},
      {"센서 3.3V", s.v3v3_sensor, s.v3v3_min, s.v3v3_max, power::v33OutOfRange(s.v3v3_sensor)},
  };
  for (int i = 0; i < 2; ++i) {
    const int y = 54 + i * 20;
    char a[12], b[12], d[12];
    ui::formatFixed(a, sizeof a, rows[i].v, 2);
    ui::formatFixed(b, sizeof b, rows[i].lo, 2);
    ui::formatFixed(d, sizeof d, rows[i].hi, 2);
    text(c, fontSmall(), kText, middle_left, 10, y, rows[i].n);
    text(c, fontSmall(), rows[i].bad ? kWarn : kText, middle_right, 120, y, a);
    text(c, fontSmall(), kDim, middle_right, 175, y, b);
    text(c, fontSmall(), kDim, middle_right, 230, y, d);
  }
  char up[16], mem[40];
  ui::formatUptime(up, sizeof up, s.uptime_s);
  snprintf(mem, sizeof mem, "RAM %lu KB · PSRAM %lu KB", static_cast<unsigned long>(s.free_heap / 1024),
           static_cast<unsigned long>(s.free_psram / 1024));
  char boot[48] = "?", clock[32], fan[ui::kFanCleanTextLen] = "-";
  const int tz = ctx.info != nullptr ? ctx.info->tz_offset_min : ui::kTzDefaultMin;
  if (ctx.info != nullptr) {
    snprintf(boot, sizeof boot, "%s · %lu번째 · 저전압 %lu", ctx.info->reset_reason,
             static_cast<unsigned long>(ctx.info->boot_count), static_cast<unsigned long>(ctx.info->brownout_count));
    const InfoView& f = *ctx.info;  // 팬 세정 (REQ-UI-26)
    ui::formatFanClean(fan, sizeof fan, f.fan_known, f.fan_running, f.fan_ever, f.fan_since_s, f.fan_days);
  }
  ui::formatLocalClockTz(clock, sizeof clock, s.time_synced, s.epoch, tz);
  const char* rows2[][2] = {{"펌웨어", s.fw_version}, {"가동", up},   {"화면", s.panel},  {"여유 메모리", mem},
                            {"IP", s.ip},             {"리셋", boot}, {"시각", clock},    {"팬 세정", fan}};
  for (int i = 0; i < 8; ++i) {
    text(c, fontSmall(), kDim, middle_left, 10, 108 + i * 19, rows2[i][0]);
    text(c, fontSmall(), kText, middle_left, 90, 108 + i * 19, rows2[i][1]);
  }
  // 공장 초기화 (REQ-UI-37, DEC-UI-24): 2초 누름
  drawButton(c, L::kFactoryReset, "공장 초기화 (2초)", ctx.touch, holdStyle(kDanger, kDanger));
}

}  // namespace screen
