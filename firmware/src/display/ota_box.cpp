// OTA 안내 상자 (백로그 B10, 0.3.4). 부르는 방법은 ota_box.h. 시뮬레이터 drawOtaBox와 같은 좌표 (docs/ui/ota_box.png)
#include "ota_box.h"

#include "draw_util.h"
#include "ui_logic.h"

namespace screen {

namespace {
// 상자 x 12~228, y 104~216. 막대 x 24~180, 글자 % 오른쪽 끝 x 216
constexpr int kBoxX = 12, kBoxY = 104, kBoxW = 216, kBoxH = 112;
constexpr int kBarX = 24, kBarY = 184, kBarW = 156, kBarH = 14;
constexpr int kPctX = kBoxX + kBoxW - 12;
int g_last_decile = -1;  // 마지막으로 그린 10% 단위 (-1 = 상자 없음)

void say(lgfx::LovyanGFX& d, const lgfx::IFont* f, Ink color, int y, const char* s) {
  d.setFont(f);
  d.setTextColor(lcd565(color), lcd565(kBar));  // 배경색을 같이 줘서 지우지 않고 덮어씀
  d.setTextDatum(lgfx::middle_center);
  d.drawString(s, kBoxX + kBoxW / 2, y);
}

void drawBar(lgfx::LovyanGFX& d, int decile) {
  const int fill = (kBarW - 2) * decile / 10;
  d.drawRect(kBarX, kBarY, kBarW, kBarH, lcd565(kLine));
  d.fillRect(kBarX + 1, kBarY + 1, fill, kBarH - 2, lcd565(kAccent));
  d.fillRect(kBarX + 1 + fill, kBarY + 1, kBarW - 2 - fill, kBarH - 2, lcd565(kBar));
  char pct[8];
  snprintf(pct, sizeof pct, "%d%%", decile * 10);
  d.fillRect(kBarX + kBarW + 2, kBarY - 2, kPctX - kBarX - kBarW - 2, kBarH + 4, lcd565(kBar));
  d.setFont(fontLabel());
  d.setTextColor(lcd565(kText), lcd565(kBar));
  d.setTextDatum(lgfx::middle_right);
  d.drawString(pct, kPctX, kBarY + kBarH / 2);
}

void drawFrame(lgfx::LovyanGFX& d, Ink border) {
  d.fillRect(kBoxX, kBoxY, kBoxW, kBoxH, lcd565(kBar));
  d.drawRect(kBoxX, kBoxY, kBoxW, kBoxH, lcd565(border));
  d.drawRect(kBoxX + 1, kBoxY + 1, kBoxW - 2, kBoxH - 2, lcd565(border));
}
}  // namespace

bool drawOtaBox(lgfx::LovyanGFX& d, OtaPhase phase, int percent, int err) {
  const int decile = ui::otaDecile(percent);
  if (phase == OtaPhase::Progress) {
    if (g_last_decile < 0) phase = OtaPhase::Start;    // Start 없이 진행부터 오면 상자부터
    else if (decile == g_last_decile) return false;    // 10% 단위 그대로: 그리지 않음 (OTA 속도)
  }
  d.startWrite();
  switch (phase) {
    case OtaPhase::Start:
      drawFrame(d, kAccent);
      say(d, fontMid(), kText, kBoxY + 20, "펌웨어 업데이트 중");
      say(d, fontLabel(), kDim, kBoxY + 44, "OTA 수신 중");
      say(d, fontLabel(), kWarn, kBoxY + 62, "전원을 끄지 마세요");
      drawBar(d, decile);
      g_last_decile = decile;
      break;
    case OtaPhase::Progress:
      drawBar(d, decile);
      g_last_decile = decile;
      break;
    case OtaPhase::Done:
      drawFrame(d, kOk);
      say(d, fontMid(), kText, kBoxY + 20, "업데이트 완료");
      say(d, fontLabel(), kDim, kBoxY + 44, "재부팅 중...");
      drawBar(d, 10);
      g_last_decile = -1;
      break;
    case OtaPhase::Failed: {
      char why[32];
      snprintf(why, sizeof why, "오류 %d · %s", err, ui::otaErrorName(err));
      drawFrame(d, kDanger);
      say(d, fontMid(), kDanger, kBoxY + 20, "업데이트 실패");
      say(d, fontLabel(), kText, kBoxY + 46, why);
      say(d, fontLabel(), kDim, kBoxY + 68, "지금 펌웨어 그대로 동작");
      say(d, fontLabel(), kDim, kBoxY + 88, "곧 원래 화면으로");
      g_last_decile = -1;
      break;
    }
  }
  d.endWrite();
  return true;
}

}  // namespace screen
