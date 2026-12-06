// 기기 정보 화면: 전압·펌웨어·가동·메모리·리셋·시각·팬 세정, 공장 초기화 (REQ-UI-26·37)
#include "screen_pages.h"

#include <stdio.h>

#include "font_text.h"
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
  // 글자: 모두 14 (DEC-UI-41)
  text(c, fontLabel(), kText, middle_left, 10, 34, "전압");  // 보통 글씨 (DEC-UI-42 보완)
  text(c, fontLabel(), kDim, middle_right, 120, 34, "현재");
  text(c, fontLabel(), kDim, middle_right, 175, 34, "최저");
  text(c, fontLabel(), kDim, middle_right, 230, 34, "최고");
  const struct { const char* n; float v, lo, hi; bool bad; } rows[] = {
      {"전체 5V", s.v5, s.v5_min, s.v5_max, power::v5Low(s.v5)},
      {"센서 3.3V", s.v3v3_sensor, s.v3v3_min, s.v3v3_max, power::v33OutOfRange(s.v3v3_sensor)},
  };
  for (int i = 0; i < 2; ++i) {
    const int y = 54 + i * 19;
    char a[12], b[12], d[12];
    ui::formatFixed(a, sizeof a, rows[i].v, 2);
    ui::formatFixed(b, sizeof b, rows[i].lo, 2);
    ui::formatFixed(d, sizeof d, rows[i].hi, 2);
    text(c, fontLabel(), kText, middle_left, 10, y, rows[i].n);
    text(c, fontLabel(), rows[i].bad ? kWarn : kText, middle_right, 120, y, a);
    text(c, fontLabel(), kDim, middle_right, 175, y, b);
    text(c, fontLabel(), kDim, middle_right, 230, y, d);
  }
  // 아래 줄: 이름(x 10) · 값(x 82~236, 14px에서 ASCII 22자). 제일 긴 값 = 팬 세정 "49710일 전 · 30일 주기" 154px
  char up[16], mem[40];
  ui::formatUptime(up, sizeof up, s.uptime_s);
  if (s.free_psram > 0) {  // PSRAM 있는 보드(옛 S3)만
    snprintf(mem, sizeof mem, "%luK · PSRAM %luK", static_cast<unsigned long>(s.free_heap / 1024),
             static_cast<unsigned long>(s.free_psram / 1024));
  } else {
    // 여유 / 전체 = 8비트 힙 기준 (malloc·Wi-Fi가 실제로 쓰는 일반 메모리, IRAM 전용 칸 뺌. 사용자 2026-12-06 0.3.2).
    // 값은 드라이버 쪽이 snapshot free_heap·heap_total·min/max_24h에 같은 기준으로 채움. 라벨 "여유 RAM (전체 …)"은 그대로
    snprintf(mem, sizeof mem, "%luKB (전체 %luKB)", static_cast<unsigned long>(s.free_heap / 1024),
             static_cast<unsigned long>(s.heap_total / 1024));
  }
  // 여유 힙 24시간 최소·최대 (B9): "최소 48 · 최대 70KB". 켠 지 24시간 전이면 이름을 "켠 뒤"로 (그동안의 값)
  char heap24[32] = "-";
  if (s.free_heap_min_24h > 0 && s.free_heap_max_24h > 0)
    snprintf(heap24, sizeof heap24, "최소 %lu · 최대 %luKB", static_cast<unsigned long>(s.free_heap_min_24h / 1024),
             static_cast<unsigned long>(s.free_heap_max_24h / 1024));
  const char* heap24_name = s.uptime_s >= 86400 ? "24시간" : "켠 뒤";
  char reason[40] = "?", boot[32] = "?", clock[32], fan[ui::kFanCleanTextLen] = "-";
  const int tz = ctx.info != nullptr ? ctx.info->tz_offset_min : ui::kTzDefaultMin;
  if (ctx.info != nullptr) {
    // 값 칸 158px (x 82~240): 가장 긴 "deepsleep·저전압 99999" 154px (공백·가운뎃점 사이 띄움 빼서 줄임)
    char raw[40];
    snprintf(raw, sizeof raw, "%s·저전압 %lu", ctx.info->reset_reason, static_cast<unsigned long>(ctx.info->brownout_count));
    ui::fitText(reason, sizeof reason, raw, 14, kWidth - 82);
    snprintf(boot, sizeof boot, "%lu번째", static_cast<unsigned long>(ctx.info->boot_count));
    const InfoView& f = *ctx.info;  // 팬 세정 (REQ-UI-26)
    ui::formatFanClean(fan, sizeof fan, f.fan_known, f.fan_running, f.fan_ever, f.fan_since_s, f.fan_days);
  }
  ui::formatLocalClockTz(clock, sizeof clock, s.time_synced, s.epoch, tz);
  const char* rows2[][2] = {{"펌웨어", s.fw_version}, {"가동", up},     {"화면", s.panel}, {"여유 RAM", mem},
                            {heap24_name, heap24},    {"IP", s.ip},     {"리셋", reason}, {"부팅", boot},
                            {"시각", clock},          {"팬 세정", fan}};
  // 10줄, 17px 간격 (y 98~251): 공장 초기화 버튼(y 266~)과 겹치지 않게 (B9로 한 줄 늘어 18 → 17)
  for (int i = 0; i < 10; ++i) {
    text(c, fontLabel(), kDim, middle_left, 10, 98 + i * 17, rows2[i][0]);
    text(c, fontLabel(), kText, middle_left, 82, 98 + i * 17, rows2[i][1]);
  }
  // 공장 초기화 (REQ-UI-37, DEC-UI-24): 2초 누름
  drawButton(c, L::kFactoryReset, "공장 초기화 (2초)", ctx.touch, holdStyle(kDanger, kDanger));
}

}  // namespace screen
