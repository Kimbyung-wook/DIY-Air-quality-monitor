// test_render 공용: 가짜 기기, 신호 칸 기대 모양, 그림 저장
#pragma once

#include <stdio.h>
#include <string.h>
#include <unity.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../../src/display/ota_box.h"
#include "../../src/display/screens.h"
#include "Arduino.h"
#include "SPI.h"
#include "i2c_text.h"
#include "panel_id.h"
#include "readings_bridge.h"
#include "remote_view_bridge.h"

namespace L = ui::layout;
using ui::Beat;

constexpr int W = screen::kWidth, H = screen::kHeight;
constexpr Beat kBeats[] = {Beat::Idle, Beat::Flash, Beat::Warm, Beat::WarmFlash, Beat::Missing, Beat::Fault};
const char* const kBeatNames[] = {"Idle", "Flash", "Warm", "WarmFlash", "Missing", "Fault"};

struct States {
  Beat b[ui::kSensorCount];
};
inline States all(Beat b) { return States{{b, b, b, b}}; }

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

// 신호 칸 (render_test_util.cpp)
ui::Settings selectSettings();
void openScreen(Device& d, const Screen& s);
std::vector<Screen> beatScreens();
uint16_t onLcd(screen::Ink ink);
void checkCells(const std::vector<uint16_t>& p, const Screen& s, const States& st, const char* path);
void checkPalette(const std::vector<uint16_t>& p, bool pure, const char* name);

// 그림 저장 (render_shots.cpp): shot = LCD를 .pio/render/<이름>.png로
void shot(Device& d, const char* name);

void test_flip_touch_uses_same_calibration();
void test_palette_fits_16();
void test_pure_rgb_only_on_panel_confirm();
void test_full_draw_colors();
void test_partial_refresh_matches_full_draw();
void test_sensors_scroll_refresh();
void test_only_changed_sensor_is_redrawn();
void test_i2c_rows_fit();
void test_ignored_sensors_are_gray();
void test_ignored_voltage_never_shows();
void test_voltage_row_press_matches_drawing();
void test_voltage_graph_shows_when_ignored();
void test_revert_notice_overlay();
void test_save_png();
