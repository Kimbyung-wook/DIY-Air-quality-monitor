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
  char up[16];
  ui::formatUptime(up, sizeof up, s.uptime_s);
  // RAM 두 줄 (0.3.3, 사용자 2026-12-06): 8비트 힙 기준 (malloc·Wi-Fi가 쓰는 일반 메모리, 드라이버 쪽이 snapshot에 채움).
  //   가용/전체  65 KB / 266 KB   (free_heap / heap_total)
  //   Min/Max    47 KB / 77 KB    (free_heap_min_24h / max_24h, 없으면 "- / -")   오른쪽 끝에 작게 "24시간" 또는 "켠 뒤"
  // 두 줄의 "/"가 같은 x: 앞 값은 오른쪽 맞춤, 뒤 값은 왼쪽 맞춤 (자릿수가 바뀌어도 안 흔들림)
  auto kb = [](char* buf, size_t n, uint32_t bytes, bool known) {
    if (known) snprintf(buf, n, "%lu KB", static_cast<unsigned long>(bytes / 1024));
    else snprintf(buf, n, "-");
  };
  char ram[2][2][12];
  kb(ram[0][0], sizeof ram[0][0], s.free_heap, s.free_heap > 0);
  kb(ram[0][1], sizeof ram[0][1], s.heap_total, s.heap_total > 0);
  const bool mm = s.free_heap_min_24h > 0 && s.free_heap_max_24h > 0;
  kb(ram[1][0], sizeof ram[1][0], s.free_heap_min_24h, mm);
  kb(ram[1][1], sizeof ram[1][1], s.free_heap_max_24h, mm);
  char psram[24] = "";
  if (s.free_psram > 0)  // PSRAM 있는 보드(옛 S3)만: 가용/전체 줄 오른쪽 끝에 작게
    snprintf(psram, sizeof psram, "PS %luK", static_cast<unsigned long>(s.free_psram / 1024));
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
  // 추정 (사용자 2026-12-26): "~14:05 (UTC+9)" 흐리게 + 오른쪽 끝 작게 "추정" (값 칸 158px에 긴 안내는 안 들어감)
  if (s.time_estimated && !s.time_synced) {
    char t[28];
    ui::formatLocalClockTz(t, sizeof t, true, s.epoch, tz);
    snprintf(clock, sizeof clock, "~%s", t);
  } else {
    ui::formatLocalClockTz(clock, sizeof clock, s.time_synced, s.epoch, tz);
  }
  // OTA 자동 복구 (사용자 2026-12-28): 평소 "이전" = 바로 앞에 확정됐던 버전, 되돌아왔으면 "되돌림" = 확정 못 한 새 버전 (주황).
  // 되돌림은 다음 새 펌웨어가 확정될 때까지 남음. 버전은 값 칸 154px에 맞게 자름
  const bool reverted = ctx.info != nullptr && ctx.info->ota_reverted[0] != '\0';
  char ota[32] = "-";
  if (ctx.info != nullptr) {
    const char* v = reverted ? ctx.info->ota_reverted : ctx.info->ota_previous;
    if (v[0] != '\0') ui::fitText(ota, sizeof ota, v, 14, kWidth - 86);
  }
  const char* rows2[][2] = {{"펌웨어", s.fw_version}, {"가동", up}, {"화면", s.panel}, {"가용/전체", nullptr},
                            {"Min/Max", nullptr},      {"IP", s.ip}, {"리셋", reason}, {"부팅", boot},
                            {"시각", clock},           {"팬 세정", fan}, {reverted ? "되돌림" : "이전", ota}};
  // 11줄, 16px 간격 (y 92~252): 공장 초기화 버튼(y 266~)과 겹치지 않게 (B9로 10줄 17px, OTA 줄로 11줄 16px)
  constexpr int kRows = 11;
  constexpr int kSlashX = 133;  // "/" 가운데. 앞 값 최장 "999 KB" 42px가 x 82~124에 들어감, "/" 양옆 9px
  for (int i = 0; i < kRows; ++i) {
    const int y = 92 + i * 16;
    text(c, fontLabel(), kDim, middle_left, 10, y, rows2[i][0]);
    if (rows2[i][1] != nullptr) {
      const bool est = i == 8 && s.time_estimated && !s.time_synced;  // "시각" 줄
      const uint16_t col = est ? kDim : (i == kRows - 1 && reverted) ? kWarn : kText;
      text(c, fontLabel(), col, middle_left, 82, y, rows2[i][1]);
      if (est) text(c, fontSmall(), kWarn, middle_right, kWidth - 4, y, "추정");
      continue;
    }
    const int r = i == 3 ? 0 : 1;  // RAM 줄
    text(c, fontLabel(), kText, middle_right, kSlashX - 9, y, ram[r][0]);
    text(c, fontLabel(), kDim, middle_center, kSlashX, y, "/");
    text(c, fontLabel(), kText, middle_left, kSlashX + 9, y, ram[r][1]);
    // Min/Max 기간: 켠 지 24시간 전이면 "켠 뒤" (그동안의 값), 아니면 "24시간". 작은 흐린 글자로 오른쪽 끝
    const char* note = r == 1 ? (s.uptime_s >= 86400 ? "24시간" : "켠 뒤") : psram;
    if (note[0] != '\0') text(c, fontSmall(), kDim, middle_right, kWidth - 4, y, note);
  }
  // 공장 초기화 (REQ-UI-37, DEC-UI-24): 2초 누름
  drawButton(c, L::kFactoryReset, "공장 초기화 (2초)", ctx.touch, holdStyle(kDanger, kDanger));
}

// OTA 되돌림 안내 (사용자 2026-12-28): 되돌아온 뒤 첫 부팅에 한 번, 어느 화면 위에든. 누르면 닫힘 (main.cpp pollTouch)
void drawRevertNotice(lgfx::LGFX_Sprite& c, const char* version) {
  constexpr int kX = 14, kY = 92, kW = kWidth - 2 * kX, kH = 150;
  c.fillRoundRect(kX, kY, kW, kH, 8, kTile);
  c.drawRoundRect(kX, kY, kW, kH, 8, kWarn);
  const int cx = kWidth / 2;
  text(c, fontMid(), kWarn, middle_center, cx, kY + 22, "펌웨어 되돌림");
  text(c, fontLabel(), kText, middle_center, cx, kY + 50, "새 펌웨어에 문제가 있어");
  text(c, fontLabel(), kText, middle_center, cx, kY + 68, "이전 버전으로 돌아왔습니다");
  char v[32];
  ui::fitText(v, sizeof v, version, 14, kW - 16);
  text(c, fontLabel(), kDim, middle_center, cx, kY + 94, "되돌린 버전");
  text(c, fontLabel(), kText, middle_center, cx, kY + 112, v);
  text(c, fontSmall(), kDim, middle_center, cx, kY + 136, "누르면 닫힘");
}

// 재부팅 확인 (사용자 2026-12-25): 바로 실행하지 않고 [재부팅] 2초 누름 (REQ-SYS-05와 같은 방식).
// 공장 초기화(빨강, 기기 정보 안)와 헷갈리지 않게 파랑
void drawReboot(lgfx::LGFX_Sprite& c, const PageContext& ctx) {
  drawHeader(c, "재부팅", "메뉴", ctx.touch);
  pillText(c, fontMid(), kText, middle_center, kWidth / 2, 70, "기기를 다시 켤까요?");
  text(c, fontLabel(), kText, middle_center, kWidth / 2, 104, "설정·기록은 그대로");
  text(c, fontLabel(), kText, middle_center, kWidth / 2, 124, "약 10초 뒤 다시 켜짐");
  text(c, fontLabel(), kDim, middle_center, kWidth / 2, 172, "실행은 2초 누르기");
  drawButton(c, L::kRebootRun, "재부팅 (2초)", ctx.touch, holdStyle(kAccent, kHoldAccent, fontMid()));
}

}  // namespace screen
