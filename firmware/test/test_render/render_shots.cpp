// PNG 저장과 그림 저장 시험 (화면별 묶음은 render_shots_*.cpp)
#include "render_shots.h"

#include <sys/stat.h>
#ifdef _WIN32
#include <io.h>
#endif

namespace {

struct Shot {
  std::string name;
  std::vector<uint16_t> px;
};

std::vector<Shot> g_shots;

void writePng(const std::string& path, lgfx::LGFX_Sprite& sp) {
  size_t n = 0;
  void* png = sp.createPng(&n, 0, 0, sp.width(), sp.height());
  TEST_ASSERT_NOT_NULL_MESSAGE(png, path.c_str());
  FILE* f = fopen(path.c_str(), "wb");
  TEST_ASSERT_NOT_NULL_MESSAGE(f, path.c_str());
  const size_t w = fwrite(png, 1, n, f);
  fclose(f);
  free(png);
  TEST_ASSERT_EQUAL_MESSAGE(n, w, path.c_str());
}

void makeDir(const char* p) {
#ifdef _WIN32
  _mkdir(p);
#else
  mkdir(p, 0755);
#endif
}

void saveBeatScreens() {
  const struct { const char* suffix; const States& st; } cases[] = {{"", kNormal}, {"_scd41_missing", kNow}, {"_warm", kWarm}, {"_fault", kCrc}};
  for (const Screen& s : beatScreens())
    for (const auto& k : cases) {
      Device d(s.settings);
      openScreen(d, s);
      if (s.page == ui::Page::Sensors) d.event(touch::EventType::Drag, 120, 200, -200);  // 머리줄 네 개가 다 보이는 자리
      d.drawFull(k.st);
      shot(d, (std::string(s.name) + k.suffix).c_str());
      // 같은 상태를 부분 갱신으로 만든 LCD (이번 버그가 보이던 길)
      if (&k.st == &kNow) {
        d.drawFull(all(Beat::Idle));
        d.refresh(kNow);
        shot(d, (std::string(s.name) + "_refresh").c_str());
      }
    }
}

void saveSheet() {
  // 한 장 모음 (한 줄 5장, 1배)
  const int cols = 5, gap = 6, n = static_cast<int>(g_shots.size()), rows = (n + cols - 1) / cols;
  lgfx::LGFX_Sprite sheet;
  sheet.setColorDepth(16);
  TEST_ASSERT_NOT_NULL(sheet.createSprite(cols * (W + gap) + gap, rows * (H + gap) + gap));
  sheet.fillScreen(static_cast<uint16_t>(0x7BEF));
  for (int k = 0; k < n; ++k)
    for (int i = 0; i < W * H; ++i)
      sheet.drawPixel(gap + k % cols * (W + gap) + i % W, gap + k / cols * (H + gap) + i / W, g_shots[k].px[i]);
  writePng(".pio/render/all.png", sheet);
  printf("%d PNG: firmware/.pio/render (all.png)\n", n);
}

}  // namespace

void shot(Device& d, const char* name) {
  g_shots.push_back({name, d.pixels()});
  checkPalette(g_shots.back().px, d.menu.page() == ui::Page::PanelConfirm, name);
  lgfx::LGFX_Sprite big;
  big.setColorDepth(16);
  TEST_ASSERT_NOT_NULL(big.createSprite(W * 2, H * 2));
  const std::vector<uint16_t>& p = g_shots.back().px;
  for (int i = 0; i < W * H; ++i) big.fillRect(i % W * 2, i / W * 2, 2, 2, p[i]);
  writePng(std::string(".pio/render/") + name + ".png", big);
}

void test_save_png() {
  makeDir(".pio");
  makeDir(".pio/render");
  saveBeatScreens();
  saveMenus();
  saveVoltGraphs();
  saveItemPages();
  saveTuning();
  saveRemote();
  saveStDirect();
  saveOffsets();
  saveIgnored();
  saveI2c();
  saveTimeEstimate();
  saveOta();
  saveSensorPages();
  saveLogPages();
  saveLogViews();
  saveSheet();
}
