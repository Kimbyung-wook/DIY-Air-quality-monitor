// 16색 팔레트, 화면 돌리기, I2C 줄 글자 폭, 되돌림 안내 상자
#include "render_test_util.h"

namespace {

int channelDiff(uint16_t a, uint16_t b) {  // 565 두 색의 가장 큰 채널 차이 (0~255)
  const int r = abs((a >> 11) - (b >> 11)) * 255 / 31, g = abs((a >> 5 & 63) - (b >> 5 & 63)) * 255 / 63,
            l = abs((a & 31) - (b & 31)) * 255 / 31;
  return std::max(r, std::max(g, l));
}

// LovyanGFX 1.3.0의 진짜 좌표 변환(setCalibrate·setRotation·convertRawXY)에 가짜 터치 칩만 끼움
struct FakeTouch : lgfx::ITouch {
  bool init() override { return true; }
  void wakeup() override {}
  void sleep() override {}
  uint_fast8_t getTouchRaw(lgfx::touch_point_t*, uint_fast8_t) override { return 0; }
};

}  // namespace

// 색 상수가 모두 16칸 안이고, 칸을 같이 쓰는 색도 원래 설계 값과 거의 같음. 버퍼를 거친 색 = LCD에 바로 그리는 색
void test_palette_fits_16() {
  using namespace screen;
  const struct { const char* name; Ink ink; uint16_t design; } k[] = {
      {"kBg", kBg, 0x0000}, {"kBar", kBar, 0x18E3}, {"kText", kText, 0xF79E}, {"kDim", kDim, 0x8C71}, {"kFaint", kFaint, 0x630C},
      {"kLine", kLine, 0x39C7}, {"kGrid", kGrid, 0x2124}, {"kTile", kTile, 0x10A2}, {"kTilePress", kTilePress, 0x2945},
      {"kOk", kOk, 0x5E8B}, {"kWarn", kWarn, 0xFCE3}, {"kDanger", kDanger, 0xFA07}, {"kAccent", kAccent, 0x2BFF},
      {"kAvg", kAvg, 0x7DBF}, {"kBand", kBand, 0x11CC}, {"kTableHead", kTableHead, 0x0841}, {"kSelFill", kSelFill, 0x19EE},
      {"kHoldWarn", kHoldWarn, 0x6A02}, {"kHoldAccent", kHoldAccent, 0x1A6F}, {"kBeatIdle", kBeatIdle, 0x4208},
      {"kBeatWarm", kBeatWarm, 0x11F0}};
  TEST_ASSERT_EQUAL(16, kInkCount);
  std::vector<bool> used(kInkCount, false);
  for (const auto& e : k) {
    TEST_ASSERT_LESS_THAN_MESSAGE(kInkCount, static_cast<int>(e.ink), e.name);
    used[e.ink] = true;
    TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(17, channelDiff(kPalette565[e.ink], e.design), e.name);
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(lcd565(e.ink), onLcd(e.ink), e.name);
  }
  for (int i = 0; i < kInkCount; ++i) {
    TEST_ASSERT_TRUE_MESSAGE(used[i], "unused palette slot");
    for (int j = 0; j < i; ++j) TEST_ASSERT_TRUE_MESSAGE(kPalette565[i] != kPalette565[j], "duplicate palette color");
  }
  Device d;
  TEST_ASSERT_EQUAL(4, d.canvas.getColorDepth() & 0xFF);
  TEST_ASSERT_EQUAL(16, d.canvas.getPaletteCount());
  TEST_ASSERT_EQUAL(W * H / 2, d.canvas.bufferLength());
}

// 화면 칩 확인 화면: 네모 셋이 순수 빨강·초록·파랑. 나가면 빌린 칸(평균선·띠·진행 막대)이 원래 색
void test_pure_rgb_only_on_panel_confirm() {
  Device d;
  d.fillVolts(70);
  d.openVolt(0);
  d.drawFull(all(Beat::Idle));
  const auto before = d.pixels();
  TEST_ASSERT_TRUE(std::count(before.begin(), before.end(), screen::lcd565(screen::kAvg)) > 100);
  Device p;
  p.menu.setPanelConfirm(27);
  TEST_ASSERT_TRUE(p.menu.page() == ui::Page::PanelConfirm);
  p.drawFull(all(Beat::Idle));
  const uint16_t want[3] = {0xF800, 0x07E0, 0x001F};
  for (int i = 0; i < 3; ++i) TEST_ASSERT_EQUAL_HEX16(want[i], p.lcd.readPixel(52 + i * 68, 100));
  p.tap(L::kPanelKeep.x + 10, L::kPanelKeep.y + 10);
  p.menu.setPanelConfirm(0);
  TEST_ASSERT_TRUE(p.menu.page() != ui::Page::PanelConfirm);
  p.drawFull(all(Beat::Idle));
  for (int i = 0; i < screen::kInkCount; ++i) {
    p.canvas.fillScreen(static_cast<uint8_t>(i));
    p.canvas.pushSprite(&p.lcd, 0, 0);
    TEST_ASSERT_EQUAL_HEX16(screen::kPalette565[i], p.lcd.readPixel(5, 5));
  }
}

// 저장된 보정값 하나로 두 방향 모두: 화면 버튼을 그린 자리의 유리를 누르면 그 버튼 좌표가 나옴
void test_flip_touch_uses_same_calibration() {
  TEST_ASSERT_EQUAL(2, ui::screenRotation(2, false));
  TEST_ASSERT_EQUAL(0, ui::screenRotation(2, true));
  TEST_ASSERT_EQUAL(0, ui::screenRotation(0, false));
  TEST_ASSERT_EQUAL(2, ui::screenRotation(0, true));
  // 보정값 순서 = calibrate_touch: 회전 0의 (0,0) (0,319) (239,0) (239,319)에서 읽은 raw x, y. 비뚤어진 값, 축이 뒤집힌 값
  uint16_t cals[2][8] = {{310, 220, 330, 3790, 3880, 200, 3900, 3770}, {3850, 3700, 3830, 260, 350, 3720, 330, 280}};
  for (auto& cal : cals) {
    lgfx::Panel_ILI9341 panel;
    FakeTouch touch;
    panel.setTouch(&touch);
    panel.setCalibrate(cal);
    for (const bool flip : {false, true}) {
      const uint8_t rot = ui::screenRotation(2, flip);
      panel.setRotation(rot);  // 보정 뒤에 돌림 (다시 보정하지 않음)
      for (const ui::Rect& r : {L::kFlipToggle, L::kBack, L::kAlwaysOnToggle, L::kSleepEntry, L::kThrSave, L::kBrightMinus}) {
        const int x = r.x + r.w / 2, y = r.y + r.h / 2;
        // 논리 좌표 → 유리의 자리 (회전 0 기준): 회전 2면 점대칭
        const float gx = (rot == 2 ? W - 1 - x : x) / float(W - 1), gy = (rot == 2 ? H - 1 - y : y) / float(H - 1);
        const auto raw = [&](int k) {
          return cal[k] * (1 - gx) * (1 - gy) + cal[2 + k] * (1 - gx) * gy + cal[4 + k] * gx * (1 - gy) + cal[6 + k] * gx * gy;
        };
        lgfx::touch_point_t tp;
        tp.x = static_cast<int16_t>(lroundf(raw(0)));
        tp.y = static_cast<int16_t>(lroundf(raw(1)));
        panel.convertRawXY(&tp, 1);
        TEST_ASSERT_INT_WITHIN(2, x, tp.x);
        TEST_ASSERT_INT_WITHIN(2, y, tp.y);
        TEST_ASSERT_TRUE(r.contains(tp.x, tp.y));
      }
    }
  }
}

// I2C 상태/설정 글자 겹침 (사용자 2026-12-26): 장치 연결·복구 한 줄 (0·12·123·1000회), 센서 이름과 가장 긴 오른쪽 글자
void test_i2c_rows_fit() {
  lgfx::LGFX_Sprite c;
  TEST_ASSERT_TRUE(screen::createCanvas(c));
  c.setFont(screen::fontLabel());
  for (uint32_t rec : {0u, 12u, 123u, 999u, 1000u, 54321u}) {
    for (int found = 0; found <= 3; ++found) {
      char cnt[40], r[24];
      ui::formatI2cRecover(r, sizeof r, rec);
      for (int form = 0; form < ui::kI2cCountForms; ++form) {  // 화면과 같은 고르기
        ui::formatI2cCount(cnt, sizeof cnt, found, 3, form);
        if (4 + c.textWidth(cnt) + 8 <= W - 4 - c.textWidth(r)) break;
      }
      const int gap = (W - 4 - c.textWidth(r)) - (4 + c.textWidth(cnt));
      printf("i2c row: \"%s\" | \"%s\" gap %d\n", cnt, r, gap);
      TEST_ASSERT_TRUE(gap >= 8);
    }
  }
  // 센서 줄: 이름 x 23 ~, 오른쪽 끝 228. 가장 긴 오류 글자 (ui::faultText 후보 전부)와 8px 넘게 띄움
  const char* right[] = {"응답", "응답 없음", "CRC 오류", "시간 초과", "값 멈춤", "신호 없음", "수신 오류", "오류", "팬 오류",
                         "PM 오류", "가스 오류", "HCHO 오류", "온습도 오류", "팬 속도 이상", "상태 오류"};
  const char* names[] = {"SHT45 (ID 0x44)", "SCD41 (ID 0x62)", "SEN68 (ID 0x6B)"};
  for (const char* n : names)
    for (const char* rt : right) {
      const int gap = (W - 12 - c.textWidth(rt)) - (23 + c.textWidth(n));
      if (gap < 8) printf("i2c name overlap: %s | %s gap %d\n", n, rt, gap);
      TEST_ASSERT_TRUE(gap >= 8);
    }
}

// OTA 되돌림 안내 (사용자 2026-12-28): 상자가 화면 위에 그려지고 닫으면 원래 화면과 같음
void test_revert_notice_overlay() {
  const States normal{{Beat::Idle, Beat::Idle, Beat::Flash, Beat::Idle}};
  Device d;
  d.drawFull(normal);
  const auto plain = d.pixels();
  d.revert_notice = "0.4.2-1a2b";
  d.drawFull(normal);
  const auto boxed = d.pixels();
  TEST_ASSERT_FALSE(plain == boxed);
  // 왼쪽 테두리 (x 14, 상자 가운데 높이) = 경고 주황
  TEST_ASSERT_EQUAL_HEX16(onLcd(screen::kWarn), d.lcd.readPixel(14, 92 + 75));
  // 상자가 있으면 값 갱신 점을 LCD에 바로 칠하지 않음 (beatRefresh가 상자를 덮지 않게)
  const States now{{Beat::Flash, Beat::Missing, Beat::Idle, Beat::Idle}};
  d.makeScene(now);
  d.refresh(now);
  TEST_ASSERT_TRUE(boxed == d.pixels());
  d.revert_notice = nullptr;
  d.drawFull(normal);
  TEST_ASSERT_TRUE(plain == d.pixels());
}
