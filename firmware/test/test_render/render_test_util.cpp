// 신호 칸·팔레트 검사 도구
#include "render_test_util.h"

ui::Settings selectSettings() {
  ui::Settings s;
  s.main_layout = ui::kLayoutSelect;
  return s;
}

void openScreen(Device& d, const Screen& s) {
  if (s.page == ui::Page::Sensors) d.open(ui::MenuItem::Sensors);
  if (s.page == ui::Page::I2cScan) d.open(ui::MenuItem::I2cScan);
  TEST_ASSERT_TRUE_MESSAGE(d.menu.page() == s.page, s.name);
}

std::vector<Screen> beatScreens() {
  std::vector<Screen> v;
  Screen m{"main", ui::Settings(), ui::Page::Main, {}};
  for (int i = 0; i < ui::kItemCount; ++i) {
    const ui::Rect r = L::tileRect(i);
    m.cells.push_back({r.x + 8, r.y + 10, 3, ui::itemSensor(i, ui::TempSource::Sht45)});
  }
  v.push_back(m);
  Screen s{"main_select", selectSettings(), ui::Page::Main, {}};
  for (int i = 0; i < 2; ++i) s.cells.push_back(m.cells[i]);
  for (int k = 0; k < 4; ++k) {
    const ui::Rect r = L::selectRowRect(k);
    s.cells.push_back({r.x + 7, r.y + r.h - 7, 3, ui::itemSensor(ui::mainRowItem(s.settings, 0, k), ui::TempSource::Sht45)});
  }
  v.push_back(s);
  v.push_back({"sensors", ui::Settings(), ui::Page::Sensors, {{8, 38 + 11, 4, ui::kSen68}}});
  Device d;
  const char* const addr[3] = {"0x44", "0x62", "0x6B"};
  const int id[3] = {ui::kSht45, ui::kScd41, ui::kSen68};
  Screen q{"i2c", ui::Settings(), ui::Page::I2cScan, {}};
  for (int k = 0; k < 3; ++k)
    q.cells.push_back({14, 80 + k * 48 + 14, 3, id[k]});  // 점 x 14 (사용자 2026-12-26 이름 앞, ID는 뒤 괄호)
  v.push_back(q);
  return v;
}

// 팔레트 번호가 버퍼를 거쳐 LCD에 나오는 색 (LCD에 바로 그리는 screen::lcd565와 따로 구함)
uint16_t onLcd(screen::Ink ink) {
  static lgfx::LGFX_Sprite a, b;
  if (a.getBuffer() == nullptr) {
    TEST_ASSERT_TRUE(screen::createCanvas(a));
    b.setColorDepth(16);
    b.createSprite(W, H);
  }
  a.fillScreen(ink);
  a.pushSprite(&b, 0, 0);
  return static_cast<uint16_t>(b.readPixel(W - 1, H - 1));
}

namespace {

screen::Ink paletteOf(Beat b) {
  switch (b) {
    case Beat::Idle: return screen::kBeatIdle;
    case Beat::Flash: return screen::kOk;
    case Beat::Warm: return screen::kBeatWarm;
    case Beat::WarmFlash: return screen::kAccent;
    default: return screen::kDanger;
  }
}

// 눈에 보이는 색 갈래. 팔레트 상수나 색 형식이 같이 틀려도 걸리게 이름으로 따로 확인
bool hueOk(Beat b, uint16_t c) {
  const int r = (c >> 11) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, bl = (c & 31) * 255 / 31;
  switch (b) {
    case Beat::Idle: return abs(r - g) < 48 && abs(g - bl) < 48 && r > 30 && r < 130;  // 어두운 회색
    case Beat::Flash: return g > r + 60 && g > bl + 60;                               // 초록
    case Beat::Warm:
    case Beat::WarmFlash: return bl > r + 60 && bl > g + 60;  // 파랑
    default: return r > g + 100 && r > bl + 100;              // 빨강
  }
}

// 칸 안 모양 (펌웨어와 따로 적은 기대 모양): 0 배경, 1 색, -1 상관없음
int expectAt(Beat b, int dx, int dy, int r) {
  const int d2 = dx * dx + dy * dy;
  const bool corner = abs(dx) == r && abs(dy) == r;
  switch (b) {
    case Beat::Idle:
    case Beat::Flash: return corner ? 0 : (d2 <= (r - 1) * (r - 1) ? 1 : -1);  // 속이 찬 원
    case Beat::Warm:
    case Beat::WarmFlash: return corner || (dx == 0 && dy == 0) ? 0 : (d2 == r * r ? 1 : -1);  // 속이 빈 원
    case Beat::Missing: return abs(dx) == abs(dy) ? 1 : ((dx == 0 && abs(dy) == r) || (dy == 0 && dx == -r) ? 0 : -1);  // X
    default: return dx < -1 || dx > 0 || dy == r - 2 ? 0 : 1;  // !: 두 줄 막대, 한 칸 띄고 점
  }
}

}  // namespace

void checkCells(const std::vector<uint16_t>& p, const Screen& s, const States& st, const char* path) {
  const uint16_t bg = onLcd(screen::kTile);
  for (const Cell& c : s.cells) {
    const Beat b = st.b[c.sensor];
    const uint16_t want = onLcd(paletteOf(b));
    char msg[160];
    snprintf(msg, sizeof msg, "%s %s %s cell(%d,%d): palette hue 0x%04X", s.name, path, kBeatNames[static_cast<int>(b)], c.x, c.y, want);
    TEST_ASSERT_TRUE_MESSAGE(hueOk(b, want), msg);
    for (int dy = -c.r; dy <= c.r; ++dy)
      for (int dx = -c.r; dx <= c.r; ++dx) {
        const uint16_t got = p[(c.y + dy) * W + c.x + dx];
        const int e = expectAt(b, dx, dy, c.r);
        const bool good = e == 1 ? got == want : e == 0 ? got == bg : (got == want || got == bg);
        if (good) continue;
        snprintf(msg, sizeof msg, "%s %s %s cell(%d,%d) at (%+d,%+d): got 0x%04X, color 0x%04X, bg 0x%04X", s.name, path,
                 kBeatNames[static_cast<int>(b)], c.x, c.y, dx, dy, got, want, bg);
        TEST_FAIL_MESSAGE(msg);
      }
  }
}

// 화면의 모든 점이 팔레트 16색 (pure: 화면 칩 확인 화면은 빌린 세 칸만 순수 빨강·초록·파랑)
void checkPalette(const std::vector<uint16_t>& p, bool pure, const char* name) {
  std::vector<uint16_t> ok(screen::kPalette565, screen::kPalette565 + screen::kInkCount);
  if (pure) {
    ok[screen::kPureRed] = 0xF800;
    ok[screen::kPureGreen] = 0x07E0;
    ok[screen::kPureBlue] = 0x001F;
  }
  for (uint16_t c : p)
    if (std::find(ok.begin(), ok.end(), c) == ok.end()) {
      char msg[120];
      snprintf(msg, sizeof msg, "%s: 0x%04X is not in the palette", name, c);
      TEST_FAIL_MESSAGE(msg);
    }
}
