// 실제 펌웨어 그리기 코드(src/display)를 PC에서 그려 검사하고 PNG로 저장: pio test -e render
//
//  - '버퍼' = 기기와 같은 240×320 4비트 16색 팔레트 스프라이트 (screen::createCanvas), 'LCD' = 240×320 16비트 스프라이트 (패널 메모리 흉내)
//  - 그리는 순서는 main.cpp updateScreen과 같음: drawPage(버퍼) → LCD로 전송 → 상태 바뀜 → beatRefresh(LCD에 바로)
//  - 바로 그리는 길은 전체 그리기와 색 형식이 달라 따로 틀릴 수 있음 (abe1bef: 붉은 X가 초록, 3d5f682에서 고침)
//  - 그림: .pio/render/<이름>.png (LCD에 보이는 색, 2배), 한 장 모음 .pio/render/all.png
//  - 패널 자체 설정(반전·BGR·회전, lgfx_config.h)과 센서·통신은 여기서 안 봄. 센서 값은 아래 makeScene의 가짜 값
#include <sys/stat.h>
#include <unity.h>
#ifdef _WIN32
#include <io.h>
#endif
// (Unity가 실패 문구의 UTF-8을 이스케이프하므로 문구는 ASCII)

#include <stdio.h>
#include <string.h>

#include <string>

#include "i2c_text.h"
#include "panel_id.h"
#include "remote_view_bridge.h"
#include "readings_bridge.h"
#include <algorithm>
#include <vector>

#include "../../src/display/ota_box.h"
#include "../../src/display/screens.h"
#include "Arduino.h"
#include "SPI.h"

uint32_t stub_ms = 1000000;  // 지금 시각 (millis)
SPIClass SPI;

void setUp() {}
void tearDown() {}

namespace {

namespace L = ui::layout;
using ui::Beat;
constexpr int W = screen::kWidth, H = screen::kHeight;
constexpr Beat kBeats[] = {Beat::Idle, Beat::Flash, Beat::Warm, Beat::WarmFlash, Beat::Missing, Beat::Fault};
const char* const kBeatNames[] = {"Idle", "Flash", "Warm", "WarmFlash", "Missing", "Fault"};

struct States {
  Beat b[ui::kSensorCount];
};
States all(Beat b) { return States{{b, b, b, b}}; }

// --- 가짜 기기 ---------------------------------------------------------------------------

struct Device {
  lgfx::LGFX_Sprite canvas, lcd;
  ui::Menu menu;
  ui::Snapshot snap;
  ui::LevelTracker levels;
  hist::Recorder history;
  screen::I2cView i2c;
  screen::InfoView info;
  uint32_t updated[ui::kSensorCount];
  float v5 = 4.97f, v33 = 3.30f;
  power::VoltageHistory volts;
  bool remote_stop[ui::kSensorCount] = {};  // 원격으로 멈춘 센서

  explicit Device(const ui::Settings& s = ui::Settings()) : menu(s) {
    TEST_ASSERT_TRUE(screen::createCanvas(canvas));
    lcd.setColorDepth(16);
    lcd.createSprite(W, H);
    menu.setScrollContentHeight(screen::sensorsContentHeight());
    sensors::FunctionsView fn;
    for (bool& a : fn.available) a = true;
    fn.sen68_present = fn.sht45_present = fn.scd41_present = true;
    fn.fan = sensors::FanState::Ok;
    menu.setFunctions(fn);
    menu.setHeatFallback(ui::TempSource::Sen68, true);
  }

  // 센서 상태(신호 모양)에 맞는 값. 없음·오류면 값 없음, 온습도는 다음 출처로 (REQ-SEN-03)
  void makeScene(const States& st) {
    ui::Snapshot s;
    bool ok[ui::kSensorCount];
    for (int i = 0; i < ui::kSensorCount; ++i) {
      const Beat b = st.b[i];
      ok[i] = b != Beat::Missing && b != Beat::Fault;
      s.raw_valid[i] = ok[i];
      s.sensors[i] = b == Beat::Missing ? ui::SensorState::Missing
                     : b == Beat::Fault ? ui::SensorState::Error
                     : (b == Beat::Warm || b == Beat::WarmFlash) ? ui::SensorState::Warmup
                                                                  : ui::SensorState::Ok;
      s.fault[i] = b == Beat::Fault ? (i == ui::kZe07 ? ui::FaultKind::NoSignal : ui::FaultKind::Crc) : ui::FaultKind::None;
      updated[i] = b == Beat::Missing ? 0 : stub_ms - ((b == Beat::Flash || b == Beat::WarmFlash) ? 100 : 1000);
    }
    const bool warm68 = s.sensors[ui::kSen68] == ui::SensorState::Warmup;
    if (ok[ui::kSen68]) {
      s.pm1 = 3.2f; s.pm25 = 5.1f; s.pm4 = 6.0f; s.pm10 = 6.8f;
      s.voc_index = 102;
      s.learning[ui::kWarmVoc] = warm68;
      if (warm68) { s.warm_left_s[ui::kWarmNox] = 170; s.warm_left_s[ui::kWarmHcho] = 470; }
      else { s.nox_index = 1; s.hcho_ppb = 12.0f; }
      s.sen68_temp_c = 24.2f; s.sen68_rh = 40.3f;
      const uint16_t raw[9] = {32, 51, 60, 68, 4030, 4840, 1020, 10, 120};
      memcpy(s.raw_sen68, raw, sizeof raw);
      s.voc_raw_mean = 30039; s.voc_raw_now = 30043;
    }
    if (ok[ui::kScd41]) {
      if (s.sensors[ui::kScd41] == ui::SensorState::Warmup) s.warm_left_s[ui::kWarmCo2] = 8;
      else s.co2_ppm = 612;
      s.scd41_temp_c = 23.9f; s.scd41_rh = 41.3f;
      strcpy(s.scd41_variant, "SCD41");
      s.raw_scd41[0] = 612; s.raw_scd41[1] = 25802; s.raw_scd41[2] = 27066;
    }
    if (ok[ui::kSht45]) {
      s.sht45_temp_c = 23.4f; s.sht45_rh = 42.3f;
      s.raw_sht45[0] = 25615; s.raw_sht45[1] = 25323;
    }
    if (ok[ui::kZe07]) {
      if (s.sensors[ui::kZe07] == ui::SensorState::Warmup) s.warm_left_s[ui::kWarmCo] = 50;
      else s.co_ppm = 0.4f;
      s.raw_ze07 = 4;
    }
    // 센서 값 무시: 메뉴 설정 그대로 (기본 = 전압 둘만 무시, main.cpp collect와 같은 자리에서 가림)
    const uint8_t ignore = menu.settings().ignore_mask;
    for (int i = 0; i < ui::kSensorCount; ++i)
      if ((ignore >> i) & 1u) ok[i] = false;  // 대표 온습도에서 건너뜀
    if (ok[ui::kSht45]) { s.temp_source = ui::TempSource::Sht45; s.temp_c = s.sht45_temp_c; s.rh = s.sht45_rh; }
    else if (ok[ui::kSen68]) { s.temp_source = ui::TempSource::Sen68; s.temp_c = s.sen68_temp_c; s.rh = s.sen68_rh; }
    else if (ok[ui::kScd41]) { s.temp_source = ui::TempSource::Scd41; s.temp_c = s.scd41_temp_c; s.rh = s.scd41_rh; }
    s.v5 = s.v5_min = s.v5_max = v5;
    s.v3v3_sensor = s.v3v3_min = s.v3v3_max = v33;
    s.v5_pin_mv = v5 * 500; s.v3v3_pin_mv = v33 * 500;
    bridge::applyIgnore(ignore, &s);
    s.wifi_connected = s.hub_online = s.time_synced = true;
    s.wifi_rssi = -58;
    s.epoch = 1798160000;
    s.time_from_hub = true;
    s.log_fs_ok = true;
    s.log_cap_bytes = 96 * 1024;
    snprintf(s.ssid, sizeof s.ssid, "HomeWiFi");
    snprintf(s.ip, sizeof s.ip, "192.168.0.10");
    snprintf(s.mac, sizeof s.mac, "00:11:22:33:44:55");
    s.panel = "ST7789";
    s.fw_version = "0.0.0";
    s.uptime_s = stub_ms / 1000;
    s.free_heap = 120000; s.heap_total = 280000;
    s.free_heap_min_24h = 100000; s.free_heap_max_24h = 140000;
    snap = s;
    for (int i = 0; i < ui::kItemCount; ++i) levels.update(i, ui::itemValue(snap, i));

    i2c = screen::I2cView();
    i2c.done = i2c.driver = true;
    const struct { uint8_t addr; const char* name; int sensor; const char* model; const char* serial; } d[3] = {
        {0x44, "SHT45", ui::kSht45, "", "1A2B3C4D"},
        {0x62, "SCD41", ui::kScd41, "SCD41", "586DD9073BA9"},
        {0x6B, "SEN68", ui::kSen68, "SEN68", "0123456789ABCDEF"}};
    for (int k = 0; k < 3; ++k) {
      i2c.dev[k].addr = d[k].addr;
      i2c.dev[k].name = d[k].name;
      i2c.dev[k].found = st.b[d[k].sensor] != Beat::Missing;
      snprintf(i2c.dev[k].model, sizeof i2c.dev[k].model, "%s", d[k].model);
      snprintf(i2c.dev[k].serial, sizeof i2c.dev[k].serial, "%s", d[k].serial);
    }
    i2c.sda = i2c.scl = sensors::LineState::PulledUp;
    i2c.scans = 1;
    i2c.scan_ms = stub_ms;
  }

  screen::BeatView beat() const {
    screen::BeatView v;
    v.updated_ms = updated;
    v.now_ms = stub_ms;
    v.ignored = menu.settings().ignore_mask;
    for (int i = 0; i < ui::kSensorCount; ++i) v.held[i] = v.remote[i] = remote_stop[i];
    for (int i = 0; i < ui::kSensorCount; ++i) v.state[i] = snap.sensors[i];
    return v;
  }

  // 전체 그리기 (updateScreen: drawPage → pushSprite)
  void drawFull(const States& st) {
    makeScene(st);
    drawSnap();
  }
  // makeScene 뒤 snap을 고쳤을 때 (시각·점검 기록 화면)
  const ui::LogRows* log_rows = nullptr;  // 기록 보기에 줄 쪽
  const char* revert_notice = nullptr;    // OTA 되돌림 안내 (사용자 2026-12-28)
  screen::TouchView touch_view;           // 누르는 중 표시
  // 보정 전 값 (ui::OffsetItem 순서)
  float offset_raw[ui::kOffsetItems] = {4.71f, 3.31f, 23.4f, 42.3f, 12.3f, 24.6f, 38.2f, 18.5f, 612, 25.1f, 40.2f, 0.4f};
  void drawSnap() {
    menu.setDeviceStatus(snap, info.tz_offset_min);
    screen::PageContext ctx{&snap, &menu, &history, &levels, "0123456789abcdef0123456789abcdef", &i2c, &info, touch_view};
    ctx.pair_seconds = 0;
    ctx.pair_done = false;
    ctx.hub_registered = true;
    ctx.log_rows = log_rows;
    ctx.revert_notice = revert_notice;
    ctx.beat = beat();
    ctx.voltage = &volts;
    ctx.offset_raw = offset_raw;
    screen::drawPage(canvas, ctx);
    canvas.pushSprite(&lcd, 0, 0);
  }
  // 전체 그리기 사이: 신호만 LCD에 바로 (updateScreen: beatRefresh)
  void refresh(const States& st) {
    makeScene(st);
    screen::beatRefresh(lcd, beat());
  }

  void tap(int x, int y) { event(touch::EventType::Tap, x, y, 0); }
  void event(touch::EventType t, int x, int y, int dy) {
    touch::Event e;
    e.type = t;
    e.x = x;
    e.y = y;
    e.dy = dy;
    e.first = true;
    menu.onTouch(e);
  }
  // 전압 기록 채우기: 5V는 base 둘레 수십 mV + 가끔 처짐 (팬·Wi-Fi), 3.3V는 거의 그대로
  void fillVolts(int seconds, int base = 4710, bool has33 = true) {
    for (int i = 0; i < seconds; ++i) {
      const int dip = i % 23 < 4 ? 30 : 0, v = base - dip + (i * 7) % 9;
      const auto u = [](int x) { return static_cast<uint16_t>(x); };
      volts.addSecond(1000u * (i + 1), {u(v), u(v - 12 - dip), u(v + 9)},
                      has33 ? power::VoltPoint(u(3302 + i % 3), u(3297), u(3308)) : power::VoltPoint());
    }
    for (int p = 0; p < 3; ++p) menu.setVoltAvailable(p, volts.size(p), volts.pushed(p));
  }
  ui::Rect voltRowOnScreen(int ch) const {
    ui::Rect r = L::voltRow(ch, screen::sensorsContentHeight());
    r.y += L::kListTop - menu.scroll();
    return r;
  }
  void openVolt(int ch) {
    open(ui::MenuItem::Sensors);
    event(touch::EventType::Drag, 120, 200, -2000);
    const ui::Rect r = voltRowOnScreen(ch);
    tap(120, r.y + r.h / 2);
    TEST_ASSERT_TRUE(menu.page() == ui::Page::VoltageGraph);
  }
  void openMenu(bool dev = false) {
    tap(L::kMenuButton.x + 60, 10);
    if (dev) tap(L::kMenuTitle.x + 50, 10);  // 제목 = 일반 ↔ 개발자
  }
  void open(ui::MenuItem item) {
    openMenu(L::menuRowDev(static_cast<int>(item)));
    const ui::Rect r = L::menuRow(static_cast<int>(item), menu.stAvailable());
    if (r.y + r.h > H) event(touch::EventType::Drag, 120, 200, H - r.y - r.h - 4);
    tap(120, r.y + r.h / 2 - menu.scroll());
  }
  std::vector<uint16_t> pixels() {
    std::vector<uint16_t> p(W * H);
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x) p[y * W + x] = static_cast<uint16_t>(lcd.readPixel(x, y));
    return p;
  }
};

ui::Settings selectSettings() {
  ui::Settings s;
  s.main_layout = ui::kLayoutSelect;
  return s;
}

// --- 신호 칸 ------------------------------------------------------------------------------

struct Cell {
  int x, y, r, sensor;
};

struct Screen {
  const char* name;
  ui::Settings settings;
  ui::Page page;
  std::vector<Cell> cells;
};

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

// --- 검사 ---------------------------------------------------------------------------------

// 전체 그리기: 상태마다 칸 색·모양
void test_full_draw_colors() {
  for (const Screen& s : beatScreens()) {
      Device d(s.settings);
      openScreen(d, s);
      for (Beat b : kBeats) {
        d.drawFull(all(b));
        // 온습도 칸은 SHT45가 없으면 다른 출처를 따름: 모두 같은 상태라 모양은 같음
        checkCells(d.pixels(), s, all(b), "full");
      }
    }
}

// 상태 a로 전체 그리기 → 상태 b로 부분 갱신: 칸 색·모양이 전체 그리기와 같고(이전 모양 안 남음), 칸 밖은 그대로
void test_partial_refresh_matches_full_draw() {
  for (const Screen& s : beatScreens()) {
      Device d(s.settings);
      openScreen(d, s);
      std::vector<uint16_t> full[6];
      for (int b = 0; b < 6; ++b) {
        d.drawFull(all(kBeats[b]));
        full[b] = d.pixels();
      }
      for (int a = 0; a < 6; ++a)
        for (int b = 0; b < 6; ++b) {
          if (a == b) continue;
          d.drawFull(all(kBeats[a]));
          d.refresh(all(kBeats[b]));
          const std::vector<uint16_t> p = d.pixels();
          char path[40];
          snprintf(path, sizeof path, "refresh %s->", kBeatNames[a]);
          checkCells(p, s, all(kBeats[b]), path);
          std::vector<bool> in(W * H, false);
          for (const Cell& c : s.cells)
            for (int y = c.y - c.r; y <= c.y + c.r; ++y)
              for (int x = c.x - c.r; x <= c.x + c.r; ++x) in[y * W + x] = true;
          for (int i = 0; i < W * H; ++i) {
            // 센서 값 화면은 아래 머리줄도 보일 수 있어, 칸 밖에서 바뀐 점은 새 전체 그리기와 같으면 됨
            const bool ok = in[i] ? p[i] == full[b][i] : (p[i] == full[a][i] || p[i] == full[b][i]);
            if (ok) continue;
            char msg[160];
            snprintf(msg, sizeof msg, "%s %s->%s pixel (%d,%d): refresh 0x%04X, full draw 0x%04X", s.name, kBeatNames[a],
                     kBeatNames[b], i % W, i / W, p[i], full[b][i]);
            TEST_FAIL_MESSAGE(msg);
          }
        }
    }
}

// 센서 값 화면을 어디까지 스크롤해도: 부분 갱신이 바꾼 점은 모두 새 전체 그리기와 같음 (머리줄에 덮인 칸·잘린 칸에 안 그림)
void test_sensors_scroll_refresh() {
  Device d;
  d.open(ui::MenuItem::Sensors);
  int last = -1, steps = 0;
  while (d.menu.scroll() != last) {
    last = d.menu.scroll();
    d.drawFull(all(Beat::Missing));
    const std::vector<uint16_t> full = d.pixels();
    d.drawFull(all(Beat::Flash));
    const std::vector<uint16_t> before = d.pixels();
    d.refresh(all(Beat::Missing));
    const std::vector<uint16_t> p = d.pixels();
    int changed = 0;
    for (int i = 0; i < W * H; ++i) {
      if (p[i] == before[i]) continue;
      ++changed;
      if (p[i] == full[i]) continue;
      char msg[120];
      snprintf(msg, sizeof msg, "scroll %d pixel (%d,%d): refresh 0x%04X, full draw 0x%04X", last, i % W, i / W, p[i], full[i]);
      TEST_FAIL_MESSAGE(msg);
    }
    if (last == 0) TEST_ASSERT_GREATER_THAN(20, changed);
    d.event(touch::EventType::Drag, 120, 200, -5);
    ++steps;
  }
  TEST_ASSERT_GREATER_THAN(20, steps);
}

// 센서마다 상태가 달라도 자기 센서 칸만 바뀜 (SCD41만 없음)
void test_only_changed_sensor_is_redrawn() {
  for (const Screen& s : beatScreens()) {
    Device d(s.settings);
    openScreen(d, s);
    States st = all(Beat::Idle);
    d.drawFull(st);
    st.b[ui::kScd41] = Beat::Missing;
    st.b[ui::kSen68] = Beat::Flash;
    d.refresh(st);
    checkCells(d.pixels(), s, st, "mixed");
  }
}

// 센서 값 무시 (사용자 2026-12-27): 없음·오류여도 점은 회색, 부분 갱신으로도 안 바뀜, 화면에 붉은색 없음
void test_ignored_sensors_are_gray() {
  const uint16_t red = onLcd(screen::kDanger);
  for (Screen s : beatScreens()) {
    s.settings.ignore_mask = ui::kIgnoreAll;
    Device d(s.settings);
    openScreen(d, s);
    for (Beat b : {Beat::Missing, Beat::Fault, Beat::WarmFlash, Beat::Flash}) {
      d.drawFull(all(b));
      const auto p = d.pixels();
      checkCells(p, s, all(Beat::Idle), "ignored");
      // I2C 화면의 스캔 응답("응답 없음")은 통신 점검이라 그대로 붉음
      if (s.page != ui::Page::I2cScan) TEST_ASSERT_TRUE_MESSAGE(std::find(p.begin(), p.end(), red) == p.end(), s.name);
      d.refresh(all(Beat::Missing));
      TEST_ASSERT_TRUE_MESSAGE(p == d.pixels(), s.name);
    }
  }
}

// 떠 있는 전압 핀 값이 무시 상태에서 화면 어디에도 안 보임: 값이 달라도 모든 화면이 같은 그림. '사용'이면 달라짐
void test_ignored_voltage_never_shows() {
  const ui::MenuItem items[] = {ui::MenuItem::Sensors, ui::MenuItem::Info, ui::MenuItem::TempSource, ui::MenuItem::IgnoreValues,
                                ui::MenuItem::I2cScan, ui::MenuItem::kCount};
  for (ui::MenuItem it : items)
    for (uint8_t mask : {static_cast<uint8_t>(ui::kIgnoreDefault), static_cast<uint8_t>(0)}) {
      std::vector<uint16_t> p[2];
      for (int k = 0; k < 2; ++k) {
        ui::Settings st;
        st.ignore_mask = mask;
        Device d(st);
        if (k) { d.v5 = 2.61f; d.v33 = 4.4f; }  // 유효 범위 안, 경고 기준 밖
        if (it != ui::MenuItem::kCount) d.open(it);
        if (it == ui::MenuItem::Sensors) d.event(touch::EventType::Drag, 120, 200, -1000);
        d.drawFull(all(Beat::Idle));
        p[k] = d.pixels();
      }
      const bool shows = mask == 0 && (it == ui::MenuItem::Sensors || it == ui::MenuItem::Info || it == ui::MenuItem::kCount);
      TEST_ASSERT_EQUAL_MESSAGE(shows, p[0] != p[1], ui::menuLabel(it));
    }
}

// 전압 줄 누름 자리 = 그린 자리: 누르는 중 색이 그 줄 안에서만 바뀜
void test_voltage_row_press_matches_drawing() {
  for (int ch = 0; ch < 2; ++ch) {
    Device d;
    d.open(ui::MenuItem::Sensors);
    d.event(touch::EventType::Drag, 120, 200, -2000);
    d.drawFull(all(Beat::Idle));
    const auto a = d.pixels();
    const ui::Rect r = d.voltRowOnScreen(ch);
    d.touch_view.down = true;
    d.touch_view.x = 120;
    d.touch_view.y = r.y + r.h / 2;
    d.drawFull(all(Beat::Idle));
    const auto b = d.pixels();
    int y0 = H, y1 = -1;
    for (int i = 0; i < W * H; ++i)
      if (a[i] != b[i]) { y0 = std::min(y0, i / W); y1 = std::max(y1, i / W); }
    TEST_ASSERT_EQUAL(r.y, y0);
    TEST_ASSERT_EQUAL(r.y + r.h - 2, y1);  // 맨 아래는 줄 사이 선
  }
}

// 무시로 두어도 그래프에 값·선이 나오고, 기준 밑이면 '사용'일 때만 숫자가 주황
void test_voltage_graph_shows_when_ignored() {
  const uint16_t warn = onLcd(screen::kWarn), avg = onLcd(screen::kAvg);
  for (int used = 0; used < 2; ++used) {
    ui::Settings st;
    st.ignore_mask = used ? 0 : ui::kIgnoreDefault;
    Device d(st);
    d.fillVolts(70, 4540);
    d.openVolt(0);
    d.drawFull(all(Beat::Idle));
    const auto p = d.pixels();
    TEST_ASSERT_TRUE(std::count(p.begin(), p.end(), avg) > 100);
    // 숫자 줄 (y 47~60)
    TEST_ASSERT_EQUAL(used == 1, std::find(p.begin() + 47 * W, p.begin() + 60 * W, warn) != p.begin() + 60 * W);
  }
}

// --- 16색 팔레트 (사용자 2026-12-29 "16색으로 제한해주고") ----------------------------------

int channelDiff(uint16_t a, uint16_t b) {  // 565 두 색의 가장 큰 채널 차이 (0~255)
  const int r = abs((a >> 11) - (b >> 11)) * 255 / 31, g = abs((a >> 5 & 63) - (b >> 5 & 63)) * 255 / 63,
            l = abs((a & 31) - (b & 31)) * 255 / 31;
  return std::max(r, std::max(g, l));
}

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

// --- 화면 돌리기 (사용자 2026-12-29) ---------------------------------------------------------

// LovyanGFX 1.3.0의 진짜 좌표 변환(setCalibrate·setRotation·convertRawXY)에 가짜 터치 칩만 끼움
struct FakeTouch : lgfx::ITouch {
  bool init() override { return true; }
  void wakeup() override {}
  void sleep() override {}
  uint_fast8_t getTouchRaw(lgfx::touch_point_t*, uint_fast8_t) override { return 0; }
};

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

// --- PNG ----------------------------------------------------------------------------------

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

void test_save_png() {
  makeDir(".pio");
  makeDir(".pio/render");
  const States normal{{Beat::Idle, Beat::Idle, Beat::Flash, Beat::Idle}};
  const States now{{Beat::Flash, Beat::Missing, Beat::Idle, Beat::Idle}};  // SCD41만 연결 안 됨
  const States warm{{Beat::WarmFlash, Beat::Warm, Beat::Idle, Beat::Warm}};
  const States crc{{Beat::Flash, Beat::Idle, Beat::Fault, Beat::Fault}};  // SHT45 CRC 오류, ZE07 신호 없음
  const struct { const char* suffix; const States& st; } cases[] = {{"", normal}, {"_scd41_missing", now}, {"_warm", warm}, {"_fault", crc}};
  for (const Screen& s : beatScreens())
    for (const auto& k : cases) {
      Device d(s.settings);
      openScreen(d, s);
      if (s.page == ui::Page::Sensors) d.event(touch::EventType::Drag, 120, 200, -200);  // 머리줄 네 개가 다 보이는 자리
      d.drawFull(k.st);
      shot(d, (std::string(s.name) + k.suffix).c_str());
      // 같은 상태를 부분 갱신으로 만든 LCD (이번 버그가 보이던 길)
      if (&k.st == &now) {
        d.drawFull(all(Beat::Idle));
        d.refresh(now);
        shot(d, (std::string(s.name) + "_refresh").c_str());
      }
    }
  {
    Device d;
    d.openMenu();
    d.drawFull(normal);
    shot(d, "menu");
    d.event(touch::EventType::Drag, 120, 200, -1000);
    d.drawFull(normal);
    shot(d, "menu_scrolled");
  }
  for (const bool dev : {false, true}) {  // 개발자 메뉴, 제목을 누르는 중 (사용자 2026-12-26)
    Device d;
    d.openMenu(dev);
    TEST_ASSERT_EQUAL(dev, d.menu.devMenu());
    d.drawFull(normal);
    const auto before = d.pixels();
    if (dev) shot(d, "menu_dev");
    d.touch_view.down = true;
    d.touch_view.x = L::kMenuTitle.x + 50;
    d.touch_view.y = 10;
    d.drawFull(normal);
    shot(d, dev ? "menu_dev_title_pressed" : "menu_title_pressed");
    TEST_ASSERT_TRUE(before != d.pixels());
  }
  // 전압 그래프 (사용자 2026-12-27): 세 기간, 3.3V, 기준선이 범위 안, 과거, 값 없음, 기록 없음, 전압 줄 누르는 중
  {
    Device d;
    d.fillVolts(5000, 4710, false);
    d.openVolt(0);
    static const char* const names[] = {"volt_5v_1m", "volt_5v_10m", "volt_5v_1h"};
    for (int p = 0; p < 3; ++p) {
      const ui::Rect r = L::periodButton(p);
      d.tap(r.x + 10, r.y + 10);
      d.drawFull(normal);
      shot(d, names[p]);
    }
    d.tap(10, 30);
    d.event(touch::EventType::SwipeRight, 120, 200, 0);
    d.drawFull(normal);
    shot(d, "volt_5v_past");
    d.event(touch::EventType::SwipeUp, 120, 200, 0);
    d.drawFull(normal);
    shot(d, "volt_33_none");
  }
  {
    ui::Settings st;
    st.ignore_mask = 0;
    Device d(st);
    d.fillVolts(95, 4625);
    d.openVolt(0);
    d.drawFull(normal);
    shot(d, "volt_5v_low");
    d.event(touch::EventType::SwipeUp, 120, 200, 0);
    d.drawFull(normal);
    shot(d, "volt_33");
  }
  {
    Device d;
    d.openVolt(0);
    d.drawFull(normal);
    shot(d, "volt_empty");
    d.tap(L::kBack.x + 5, 10);
    const ui::Rect r = d.voltRowOnScreen(0);
    d.touch_view.down = true;
    d.touch_view.x = 120;
    d.touch_view.y = r.y + 10;
    d.drawFull(normal);
    shot(d, "sensors_volt_pressed");
  }
  for (const bool flip : {false, true}) {  // 메뉴 › 화면: 화면 돌리기 끔·켬 (사용자 2026-12-29)
    ui::Settings st;
    st.screen_flip = flip;
    Device d(st);
    d.open(ui::MenuItem::Display);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::Display);
    d.drawFull(normal);
    shot(d, flip ? "display_flip_on" : "display");
  }
  // 항목 그래프 (평균선·띠·기준선), 경고 기준 목록·편집
  {
    Device d;
    d.makeScene(normal);
    float v[hist::kItems];
    for (int t = 0; t < 1500; ++t) {
      for (int i = 0; i < hist::kItems; ++i) {
        const float x = ui::itemValue(d.snap, i);
        v[i] = i == ui::kCo2 ? 760 + 260 * sinf(t / 140.0f) + 25 * sinf(t * 1.7f) : x;
      }
      d.history.add(v, 1000u * (t + 1), 1798160000u + t);
    }
    for (int p = 0; p < hist::kPeriodCount; ++p) d.menu.setGraphAvailable(p, static_cast<int>(d.history.size(p)), d.history.pushed(p));
    const ui::Rect r = L::tileRect(ui::kCo2);
    d.tap(r.x + 20, r.y + 20);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::Graph);
    d.drawFull(normal);
    shot(d, "graph_co2");
  }
  {
    Device d;
    d.open(ui::MenuItem::Thresholds);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::Thresholds);
    d.drawFull(normal);
    shot(d, "thresholds");
    d.tap(120, L::thresholdRow(2).y + 10);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::ThrEdit);
    d.drawFull(normal);
    shot(d, "thr_edit");
  }
  {
    Device d;  // 연결 끊김 빗금, 2초 버튼 진행 막대 (주황·파랑)
    d.makeScene(normal);
    d.snap.wifi_connected = d.snap.hub_online = false;
    d.drawSnap();
    shot(d, "main_link_down");
    d.open(ui::MenuItem::Token);
    d.touch_view.down = true;
    d.touch_view.hold = 0.6f;
    d.touch_view.x = L::kTokenRegen.x + 5;
    d.touch_view.y = L::kTokenRegen.y + 5;
    d.drawFull(normal);
    shot(d, "token_hold");
  }
  // 측정 설정·화면 칩 (사용자 2026-12-27)
  {
    ui::Tuning tn;
    tn.sht45_period_s = 30;
    tn.v33_low_mv = 3300;
    for (int k = 0; k < 2; ++k) {
      Device d;
      if (k) d.menu.replaceTuning(tn);
      d.openMenu(true);
      d.drawFull(normal);
      if (k) shot(d, "menu_dev_tuning");
      const ui::Rect r = L::menuRow(static_cast<int>(ui::MenuItem::Tuning));
      d.tap(120, r.y + 14);
      TEST_ASSERT_TRUE(d.menu.page() == ui::Page::Tuning);
      d.drawFull(normal);
      shot(d, k ? "tuning_changed" : "tuning");
      d.event(touch::EventType::Drag, 120, 200, -1000);
      d.drawFull(normal);
      shot(d, k ? "tuning_changed_end" : "tuning_end");
    }
    Device v;
    power::setLimits(4600, 3300, 3400);
    v.fillVolts(70);
    v.openVolt(1);
    v.drawFull(normal);
    shot(v, "volt_33_limits");
    power::setLimits(4600, 3200, 3400);
    Device p;
    p.openMenu(true);
    p.event(touch::EventType::Drag, 120, 200, -1000);
    p.tap(120, L::menuRow(static_cast<int>(ui::MenuItem::PanelChip)).y + 14 - p.menu.scroll());
    TEST_ASSERT_TRUE(p.menu.page() == ui::Page::PanelChip);
    p.drawFull(normal);
    shot(p, "panel_chip");
    p.tap(L::panelButton(2).x + 5, L::panelButton(2).y + 5);
    p.drawFull(normal);
    shot(p, "panel_chip_changed");
    p.menu.setPanelLocked(true, true);
    p.drawFull(normal);
    shot(p, "panel_chip_locked");
    p.menu.setPanelConfirm(27);
    p.drawFull(normal);
    shot(p, "panel_confirm");
  }
  // 원격 제어 (사용자 2026-12-27): 메뉴 줄 세 상태, 화면 세 상태
  for (int j = 0; j < 4; ++j) {
    const bool more = j == 3;  // 여섯 줄 모두
    const int k = more ? 2 : j;
    static const char* const names[] = {"deny", "allow", "active", "all"};
    Device d;
    d.menu.replaceRemoteAllowed(k > 0, true);
    if (k == 2) {
      ui::RemoteView v;
      v.n = 2;
      v.item[0] = ui::RemoteItem();
      v.item[0].name = "SEN68 멈춤";
      v.item[0].left_s = 125;
      v.item[1].name = "화면 켬";
      v.item[1].left_s = 40;
      if (more) {
        const uint32_t left[remote::kHoldCount] = {300, 299, 61, 60, 9, 1};
        v = bridge::remoteViewOf(0x3F, left, false);
      }
      d.menu.setRemote(v);
    }
    d.openMenu(true);
    d.event(touch::EventType::Drag, 120, 200, -1000);
    d.drawFull(normal);
    shot(d, (std::string("menu_dev_remote_") + names[j]).c_str());
    d.tap(120, L::menuRow(static_cast<int>(ui::MenuItem::Remote)).y + 14 - d.menu.scroll());
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::Remote);
    d.drawFull(normal);
    shot(d, (std::string("remote_") + names[j]).c_str());
  }
  // 스마트싱스 연결 방식 (사용자 2026-12-28): 메뉴 줄, 고르기, 직결 상태, 상태바 아이콘
  {
    using P = st_mode::Path;
    using D = st_mode::Direct;
    struct St { const char* name; uint8_t mode; bool hub, time, wifi; P path; D direct; uint32_t retry; bool on; };
    const St cases[] = {
        {"hub", ui::kStModeHub, true, true, true, P::Hub, D::Off, 0, true},
        {"auto_hub", ui::kStModeAuto, true, true, true, P::Hub, D::Off, 0, true},
        {"auto_hub_enroll", ui::kStModeAuto, true, true, true, P::Hub, D::NeedCred, 0, true},
        {"auto_paused", ui::kStModeAuto, true, true, true, P::Hub, D::Paused, 0, true},
        {"auto_direct", ui::kStModeAuto, false, true, true, P::Direct, D::Connected, 0, true},
        {"auto_wait", ui::kStModeAuto, false, true, true, P::None, D::Off, 0, true},
        {"auto_none", ui::kStModeAuto, false, true, true, P::None, D::NeedCred, 0, true},
        {"direct_ok", ui::kStModeDirect, false, true, true, P::Direct, D::Connected, 0, true},
        {"direct_wait", ui::kStModeDirect, false, true, true, P::None, D::Connecting, 0, true},
        {"direct_wait_est", ui::kStModeDirect, false, false, true, P::None, D::Connecting, 0, true},
        {"direct_error", ui::kStModeDirect, false, true, true, P::None, D::Error, 95, true},
        {"direct_deleted", ui::kStModeDirect, false, true, true, P::None, D::Error, 0, true},
        {"direct_memory", ui::kStModeDirect, false, true, true, P::None, D::NoMemory, 30, true},
        {"direct_wifi", ui::kStModeDirect, false, true, false, P::None, D::NoWifi, 0, true},
        {"direct_enroll", ui::kStModeDirect, false, true, true, P::None, D::NeedCred, 0, true},
        {"direct_off", ui::kStModeDirect, false, true, true, P::None, D::Disabled, 0, false},
        {"direct_off_open", ui::kStModeDirect, false, true, true, P::Direct, D::Connected, 0, true},
        {"auto_off", ui::kStModeAuto, true, true, true, P::Hub, D::Disabled, 0, false},
        {"direct_time", ui::kStModeDirect, false, true, true, P::None, D::Error, 0, true},
    };
    stub_ms += ui::kHubWaitMs * 2;  // 허브 "켜짐"(기다림)이 아니게
    for (const St& k : cases) {
      ui::Settings st;
      st.st_mode = k.mode;
      st.st_direct_enabled = k.on;
      Device d(st);
      st_mode::Status v;
      v.mode = k.mode;
      v.path = k.path;
      v.direct = k.direct;
      v.retry_in_s = k.retry;
      v.time_error = std::string(k.name) == "direct_time";  // 서버가 시각으로 거절
      TEST_ASSERT_TRUE(d.menu.setStDirect(true, v));
      const auto draw = [&](const std::string& name) {
        d.makeScene(normal);
        d.snap.hub_online = k.hub;
        d.snap.wifi_connected = k.wifi;
        d.snap.time_synced = k.time;
        d.snap.time_estimated = !k.time;
        d.drawSnap();
        shot(d, name.c_str());
      };
      const std::string n = k.name;
      draw("st_main_" + n);
      d.openMenu();
      draw("st_menu_" + n);
      d.tap(120, L::menuRow(static_cast<int>(ui::MenuItem::Token)).y + 14);
      TEST_ASSERT_TRUE(d.menu.page() == (k.mode == ui::kStModeDirect ? ui::Page::StDirect : ui::Page::Token));
      if (n == "direct_off_open") {  // 연결된 채 끔
        d.tap(L::kStToggle.x + 10, L::kStToggle.y + 10);
        v.path = P::None;
        v.direct = D::Disabled;
        d.menu.setStDirect(true, v);
      }
      draw("st_page_" + n);
      d.tap(5, 10);
      d.tap(L::kMenuTitle.x + 50, 10);
      draw("st_dev_" + n);
      d.tap(120, L::menuRow(static_cast<int>(ui::MenuItem::StMode), true).y + 14);
      TEST_ASSERT_TRUE(d.menu.page() == ui::Page::StMode);
      draw("st_mode_" + n);
      d.tap(5, 10);
      d.tap(120, L::menuRow(static_cast<int>(ui::MenuItem::ApiToken), true).y + 14);
      TEST_ASSERT_TRUE(d.menu.page() == ui::Page::ApiToken);
      if (k.mode == ui::kStModeHub) draw("st_token");
    }
  }
  // 보정 (사용자 2026-12-27): 메뉴 줄, 목록(값 없음·있음·끝), 편집
  {
    ui::Offsets of;
    of.v[1] = -119;
    of.v[5] = -1.5f;
    for (int k = 0; k < 2; ++k) {
      Device d;
      if (k) d.menu.replaceOffsets(of);
      d.openMenu();
      d.event(touch::EventType::Drag, 120, 200, -1000);
      d.drawFull(normal);
      shot(d, k ? "menu_offsets" : "menu_offsets_none");
      const ui::Rect r = L::menuRow(static_cast<int>(ui::MenuItem::Offsets));
      d.tap(120, r.y + 14 - d.menu.scroll());
      TEST_ASSERT_TRUE(d.menu.page() == ui::Page::Offsets);
      d.drawFull(normal);
      shot(d, k ? "offsets" : "offsets_none");
      d.event(touch::EventType::Drag, 120, 200, -1000);
      d.drawFull(normal);
      if (k) shot(d, "offsets_end");
    }
    static const char* const names[ui::kOffsetItems] = {"v5", "v33", "sht45_temp", "sht45_rh", "pm", "sen68_temp",
                                                        "sen68_rh", "hcho", "co2", "scd41_temp", "scd41_rh", "co"};
    for (int i = 0; i < ui::kOffsetItems; ++i) {
      Device d;
      d.menu.replaceOffsets(of);
      d.open(ui::MenuItem::Offsets);
      const ui::Rect r = L::offsetRow(i);
      if (r.y + r.h > H) d.event(touch::EventType::Drag, 120, 200, -1000);
      d.tap(120, r.y + 14 - d.menu.scroll());
      TEST_ASSERT_EQUAL(i, d.menu.offsetEditItem());
      d.drawFull(normal);
      shot(d, (std::string("offset_edit_") + names[i]).c_str());
      if (i != 5 && i != 0) continue;
      if (i == 0) d.offset_raw[0] = NAN;  // 값 없음, 끝 값
      for (int n = 0; n < 60; ++n) d.tap(L::kOffsetMinus.x + 5, L::kOffsetMinus.y + 5);
      if (i == 5) for (int n = 0; n < 60; ++n) d.tap(L::kOffsetMinus.x + 5, L::kOffsetMinus.y + 5);
      d.drawFull(normal);
      shot(d, i == 0 ? "offset_edit_no_value" : "offset_edit_limit");
    }
  }
  // 센서 값 무시 (사용자 2026-12-27): 기본, SCD41·ZE07도 무시 (SCD41 없음·ZE07 오류인데 붉은 표시 없음)
  {
    Device d;
    d.open(ui::MenuItem::IgnoreValues);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::IgnoreValues);
    d.drawFull(normal);
    shot(d, "ignore_default");
    const ui::Rect r = L::ignoreRow(3);
    d.tap(120, r.y + 14);
    d.drawFull(normal);
    shot(d, "ignore_scd41");
  }
  {
    const States bad{{Beat::Flash, Beat::Missing, Beat::Idle, Beat::Fault}};
    ui::Settings st;
    st.ignore_mask = ui::kIgnoreDefault | ui::kIgnoreScd41 | ui::kIgnoreZe07;
    for (int k = 0; k < 6; ++k) {
      static const char* const names[] = {"main_ignored", "main_select_ignored", "sensors_ignored", "sensors_ignored_end", "i2c_ignored",
                                          "info_ignored"};
      st.main_layout = k == 1 ? ui::kLayoutSelect : ui::kLayoutAll;
      Device d(st);
      if (k == 2 || k == 3) d.open(ui::MenuItem::Sensors);
      if (k == 4) d.open(ui::MenuItem::I2cScan);
      if (k == 5) d.open(ui::MenuItem::Info);
      if (k == 2) d.event(touch::EventType::Drag, 120, 200, -200);
      if (k == 3) d.event(touch::EventType::Drag, 120, 200, -1000);
      d.drawFull(bad);
      shot(d, names[k]);
    }
  }
  // 원격으로 멈춘 센서 (사용자 2026-12-27): 없음·오류 상태여도 회색, "원격 멈춤"
  for (int k = 0; k < 4; ++k) {
    static const char* const names[] = {"main_remote_stop", "sensors_remote_stop", "sensors_remote_stop_end", "i2c_remote_stop"};
    const States bad{{Beat::Fault, Beat::Missing, Beat::Fault, Beat::Flash}};
    Device d;
    for (int i : {ui::kSen68, ui::kScd41, ui::kSht45}) d.remote_stop[i] = true;
    if (k == 1 || k == 2) d.open(ui::MenuItem::Sensors);
    if (k == 2) d.event(touch::EventType::Drag, 120, 200, -1000);
    if (k == 3) d.open(ui::MenuItem::I2cScan);
    d.drawFull(bad);
    shot(d, names[k]);
    for (int i : {ui::kSen68, ui::kScd41, ui::kSht45}) {
      const Beat b = screen::beatOf(d.beat(), i);
      TEST_ASSERT_TRUE(b == Beat::Idle || b == Beat::Flash);
    }
  }
  // I2C 상태/설정 (사용자 2026-12-26): 속도 세 가지, 가장 긴 경우 (복구·선 이상·예상 밖 주소·오류 종류)와 겹치지 않는지
  for (uint8_t k : {25, 50, 100}) {
    ui::Settings st;
    st.i2c_khz = k;
    Device d(st);
    d.open(ui::MenuItem::I2cScan);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::I2cScan);
    d.makeScene(normal);
    d.i2c.khz = k;
    d.drawSnap();
    shot(d, (std::string("i2c_speed_") + std::to_string(k)).c_str());
  }
  {
    ui::Settings st;
    st.i2c_khz = 25;
    Device d(st);
    d.open(ui::MenuItem::I2cScan);
    d.makeScene(crc);
    d.i2c.khz = 25;
    d.i2c.recoveries = 123;
    d.i2c.sda = sensors::LineState::Floating;
    d.i2c.scl = sensors::LineState::Stuck;
    d.i2c.dev[1].found = false;
    d.i2c.dev[2].serial[0] = '\0';  // 시리얼 못 읽음 (세 센서 같은 문구)
    d.i2c.extra[0] = 0x3C;
    d.i2c.extra[1] = 0x50;
    d.i2c.extra[2] = 0x77;
    d.i2c.n_extra = 3;
    d.i2c.scans = 12;
    d.drawSnap();
    shot(d, "i2c_speed_fault");
  }
  {
    Device d;  // SCD41 자리에 다른 변종 (센서가 SCD40이라고 알림) → 붉은 "SCD40 감지, 시리얼 …"
    d.open(ui::MenuItem::I2cScan);
    d.makeScene(normal);
    snprintf(d.i2c.dev[1].model, sizeof d.i2c.dev[1].model, "SCD40");
    d.drawSnap();
    shot(d, "i2c_variant");
  }
  // 추정 시각 (사용자 2026-12-26): 전원 켤 때 저장된 마지막 시각. 메인 시계 흐리게, 메뉴 "~26.12.26/…" 더 흐리게,
  // 시각 설정 "추정 (꺼져 있던 시간만큼 늦음)", 기기 정보 "~14:05 (UTC+9)" + "추정"
  {
    auto estimate = [&normal](Device& d) {
      d.makeScene(normal);
      d.snap.time_synced = false;
      d.snap.time_estimated = true;
      d.snap.time_from_hub = false;
      d.drawSnap();
    };
    {
      Device d;
      estimate(d);
      shot(d, "time_est_main");
    }
    {
      Device d;
      d.openMenu();
      d.event(touch::EventType::Drag, 120, 200, -1000);
      estimate(d);
      shot(d, "time_est_menu");
    }
    {
      Device d;
      estimate(d);  // 들어갈 때 처음 값 = 추정 시각
      d.open(ui::MenuItem::Clock);
      TEST_ASSERT_TRUE(d.menu.page() == ui::Page::Clock);
      estimate(d);
      shot(d, "time_est_clock");
    }
    {
      Device d;
      d.open(ui::MenuItem::Info);
      estimate(d);
      shot(d, "time_est_info");
    }
  }
  // OTA 안내 상자: LCD에 바로 그림 (버퍼 안 거침) → shot이 팔레트 색인지 확인
  {
    Device d;
    d.drawFull(normal);
    TEST_ASSERT_TRUE(screen::drawOtaBox(d.lcd, screen::OtaPhase::Start, 0));
    TEST_ASSERT_TRUE(screen::drawOtaBox(d.lcd, screen::OtaPhase::Progress, 40));
    shot(d, "ota_box_progress");
    TEST_ASSERT_EQUAL_HEX16(onLcd(screen::kAccent), d.lcd.readPixel(12, 150));  // 테두리
    TEST_ASSERT_TRUE(screen::drawOtaBox(d.lcd, screen::OtaPhase::Failed, 0, 3));
    shot(d, "ota_box_failed");
  }
  // OTA 자동 복구 (사용자 2026-12-28): 되돌림 안내 상자 (메인·메뉴 위), 기기 정보 "이전"·"되돌림" 줄
  {
    Device d;
    d.revert_notice = "0.4.2-1a2b";
    d.drawFull(normal);
    shot(d, "ota_revert_notice");
    d.openMenu();
    d.drawFull(normal);
    shot(d, "ota_revert_notice_menu");
  }
  for (const bool rev : {false, true}) {
    Device d;
    d.info.ota_previous = "0.4.1-3d5f";
    d.info.ota_reverted = rev ? "0.4.2-very-long-dev-name" : "";
    d.open(ui::MenuItem::Info);
    d.drawFull(normal);
    shot(d, rev ? "ota_info_reverted" : "ota_info_previous");
  }
  {
    Device d;  // 맨 위: SEN68 PM·VOC·VOC 기준선 줄
    d.open(ui::MenuItem::Sensors);
    d.event(touch::EventType::Drag, 120, 200, 1000);
    d.drawFull(normal);
    shot(d, "sensors_top");
  }
  {
    Device d;
    d.open(ui::MenuItem::SensorFn);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::SensorFn);
    d.drawFull(normal);
    shot(d, "fn_list");
  }
  const char* const fn[ui::kFnRowCount] = {"fn_fan", "fn_reset", "fn_heat", "fn_test", "fn_interval", "fn_asc", "fn_factory"};
  for (int i = 0; i < ui::kFnRowCount; ++i) {
    Device d;
    d.open(ui::MenuItem::SensorFn);
    const ui::Rect r = L::fnRow(i);
    d.tap(120, r.y + r.h / 2);
    TEST_ASSERT_TRUE_MESSAGE(d.menu.page() == ui::fnPage(static_cast<ui::FnRow>(i)), fn[i]);
    d.drawFull(normal);
    shot(d, fn[i]);
  }
  // 시각 설정·점검 기록·기록 보기 (사용자 2026-12-26). 그림 이름 = 화면_상태
  enum { kKnown, kUnknown };
  using ui::LogState;
  const auto logScene = [&](Device& d, int time, LogState st, uint32_t records, bool fs_ok) {
    d.makeScene(normal);
    d.snap.log_state = st;
    d.snap.log_session = 3;
    d.snap.log_fs_ok = fs_ok;
    d.snap.log_records = records;
    d.snap.log_bytes = records * 32;
    d.snap.log_run_s = records ? 3 * 3600 + 12 * 60 : 0;
    d.snap.log_started_epoch = time == kKnown && records ? d.snap.epoch - d.snap.log_run_s : 0;
    if (time == kUnknown) {
      d.snap.epoch = 0;
      d.snap.time_synced = d.snap.time_from_hub = false;
      d.snap.log_last_epoch = 1798160000 - 86400;
    }
    d.menu.setDeviceStatus(d.snap, d.info.tz_offset_min);
  };
  const auto logShot = [&](const char* name, ui::MenuItem item, int time, LogState st, uint32_t records, bool fs_ok) {
    Device d;
    logScene(d, time, st, records, fs_ok);
    if (item == ui::MenuItem::kCount) {  // 메뉴: 시각 줄은 일반 끝, 점검 기록 줄은 개발자
      d.openMenu(time == kKnown);
      d.event(touch::EventType::Drag, 120, 200, -1000);
    }
    else d.open(item);
    d.drawSnap();
    shot(d, name);
  };
  logShot("clock", ui::MenuItem::Clock, kKnown, LogState::Off, 0, true);
  logShot("clock_unknown", ui::MenuItem::Clock, kUnknown, LogState::Off, 0, true);
  logShot("log_off", ui::MenuItem::EventLog, kKnown, LogState::Off, 1284, true);
  logShot("log_off_empty", ui::MenuItem::EventLog, kKnown, LogState::Off, 0, true);
  logShot("log_running", ui::MenuItem::EventLog, kKnown, LogState::Running, 1284, true);
  logShot("log_paused", ui::MenuItem::EventLog, kKnown, LogState::Paused, 1284, true);
  logShot("log_running_time_unknown", ui::MenuItem::EventLog, kUnknown, LogState::Running, 7, true);
  logShot("log_no_storage", ui::MenuItem::EventLog, kKnown, LogState::Off, 0, false);
  logShot("menu_dev_log_running", ui::MenuItem::kCount, kKnown, LogState::Running, 1284, true);
  logShot("menu_dev_log_paused", ui::MenuItem::kCount, kKnown, LogState::Paused, 1284, true);
  logShot("menu_end_time_unknown", ui::MenuItem::kCount, kUnknown, LogState::Off, 0, true);

  // 기록 보기: 짧은 가짜 기록 (오래된 것부터). 필터는 여기서 흉내 (실제 분류는 lib/evlog)
  using K = ui::LogKind;
  struct Ev { K kind; uint8_t arg; uint32_t data; uint16_t session, count; uint32_t at; ui::LogFilter group; };
  const ui::LogFilter gS = ui::LogFilter::Sensor, gI = ui::LogFilter::I2c, gD = ui::LogFilter::Device;
  const Ev evs[] = {{K::Start, 0, 0, 2, 1, 0, gD}, {K::Wifi, 1, static_cast<uint32_t>(-58), 2, 1, 6, gD}, {K::Line, 0, 1, 2, 1, 400, gI},
                    {K::Recover, 2, 1 + 2 + 16, 2, 3, 402, gI}, {K::Stop, 0, 0, 2, 1, 900, gD}, {K::Start, 0, 0, 3, 1, 5000, gD},
                    {K::Err, ui::kScd41, 0, 3, 12, 5210, gS}, {K::Scan, 5, 3, 3, 4, 5211, gI}, {K::Mode, 1, 500, 3, 1, 5211, gI},
                    {K::State, ui::kScd41, 3, 3, 1, 5230, gS}, {K::Line, 0, 1, 3, 1, 5241, gI}, {K::Recover, 2, 1, 3, 65535, 5242, gI},
                    {K::Line, 0, 0, 3, 1, 5260, gI}, {K::Restart, ui::kScd41, 0, 3, 1, 5262, gS}, {K::Boot, 9, 57, 3, 1, 6000, gD},
                    {K::Clock, 0, 0, 3, 1, 6012, gD}, {K::Heap, 0, 83000, 3, 1, 6100, gD}};
  const auto viewShot = [&](const char* name, int time, int filter, bool oldest, bool empty, int drag) {
    Device d;
    logScene(d, time, LogState::Running, 1284, true);
    d.open(ui::MenuItem::EventLog);
    const auto tapRect = [&](ui::Rect r) { d.tap(r.x + r.w / 2, r.y + r.h / 2); };
    tapRect(L::kLogOpen);
    if (filter) tapRect(L::kLogFilterBtn[filter]);
    if (oldest) tapRect(L::kLogOldest);
    TEST_ASSERT_TRUE(d.menu.page() == ui::Page::EventLogView);
    std::vector<ui::LogRow> all;
    uint32_t seq = 100;
    for (const Ev& e : evs) {
      ui::LogRow r;
      r.seq = seq++;
      r.kind = e.kind; r.arg = e.arg; r.data = e.data; r.session = e.session; r.count = e.count;
      r.boot = e.session == 2 ? 56 : 57;
      r.uptime_ms = e.at * 1000;
      r.epoch = time == kKnown ? 1798160000 - 7000 + e.at : 0;
      if (!empty && (filter == 0 || static_cast<int>(e.group) == filter)) all.push_back(r);
    }
    if (!oldest) std::reverse(all.begin(), all.end());
    ui::LogRows rows;
    const auto fill = [&] {
      rows.generation = d.menu.logRequest().generation;
      rows.offset = d.menu.logRequest().offset;
      rows.total = static_cast<uint32_t>(all.size());
      rows.n = 0;
      for (size_t i = rows.offset; i < all.size() && rows.n < ui::kLogRowsMax; ++i) rows.rows[rows.n++] = all[i];
      d.menu.setLogRows(rows);
    };
    fill();
    if (drag) d.event(touch::EventType::Drag, 120, 200, -drag);
    if (d.menu.logRowsWanted(rows)) fill();
    d.log_rows = &rows;
    d.drawSnap();
    d.log_rows = nullptr;
    shot(d, name);
  };
  viewShot("logview_all_newest", kKnown, 0, false, false, 0);
  viewShot("logview_all_scrolled", kKnown, 0, false, false, 250);
  viewShot("logview_all_oldest", kKnown, 0, true, false, 0);
  viewShot("logview_i2c_only", kKnown, 2, false, false, 0);
  viewShot("logview_sensor_only", kKnown, 1, false, false, 0);
  viewShot("logview_device_only", kKnown, 3, false, false, 0);
  viewShot("logview_none", kKnown, 1, false, true, 0);
  viewShot("logview_time_unknown", kUnknown, 0, false, false, 0);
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

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_flip_touch_uses_same_calibration);
  RUN_TEST(test_palette_fits_16);
  RUN_TEST(test_pure_rgb_only_on_panel_confirm);
  RUN_TEST(test_full_draw_colors);
  RUN_TEST(test_partial_refresh_matches_full_draw);
  RUN_TEST(test_sensors_scroll_refresh);
  RUN_TEST(test_only_changed_sensor_is_redrawn);
  RUN_TEST(test_i2c_rows_fit);
  RUN_TEST(test_ignored_sensors_are_gray);
  RUN_TEST(test_ignored_voltage_never_shows);
  RUN_TEST(test_voltage_row_press_matches_drawing);
  RUN_TEST(test_voltage_graph_shows_when_ignored);
  RUN_TEST(test_revert_notice_overlay);
  RUN_TEST(test_save_png);
  return UNITY_END();
}
