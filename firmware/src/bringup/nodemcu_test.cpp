// NodeMCU v3 (ESP8266) 임시 시험 펌웨어: 2.4" 터치 TFT + SCD41 + SEN68 + ZE07-CO, USB 전원만.
// 배선: docs/old/wiring/wiring-nodemcu-esp8266.svg (TFT VCC는 VU 5V, LED·RESET은 3V).
//
// 화면 (아래 탭을 눌러 이동)
//   측정 : CO2·PM2.5 큰 글씨 + 등급, PM1/4/10, HCHO, VOC/NOx 지수, CO, 온습도 (SEN68·SCD41), 센서 상태
//   I2C  : 버스 점검·주소 스캔·장치 식별 (SCD41 시리얼·변종, SEN68 제품명·시리얼). 누르면 다시 스캔
//   터치 : 점 찍기, raw 값, 4점 보정 (EEPROM 저장)
//   패널 : ILI9341/ST7789 판별 결과, 색 막대·계조
// 시리얼 (115200): 1~4 화면, r 다시 스캔, c 터치 보정, x 보정값 지움, v<전압> A0 보정, o A0 보정 지움.
//   5초마다 측정값 한 줄
//
// A0 전원 전압 기록 (USB 5V 순간 강하 확인용)
//   배선: VU(5V) → 초록 LED 애노드, 캐소드 → A0 (보드 안 220k+100k가 전류를 약 10µA로 제한).
//         또는 VU → 270kΩ → A0 (분압, 범위 약 5.9V → -DAQ_A0_FULL_SCALE_V=5.9).
//   먼저 전원을 뺀 채 A0–GND 저항이 약 320kΩ인지 확인 (없으면 칩 A0 한계 1.0V를 넘어 위험).
//   1ms 간격으로 읽어 5초마다 [vbus] 평균·최저·최고 기록 (I2C 읽는 수십 ms 동안은 빈틈).
//   보정: 멀티미터로 VU를 재서 시리얼에 v4.98 처럼 입력 → 그 순간 평균과의 차이(LED 순방향 전압)를 오프셋으로 EEPROM 저장.
//
// 측정 방식 (시험용)
//   센서 읽기는 lib/sensors SensorHub (메인 펌웨어와 같은 드라이버, 막지 않음). 어댑터 src/sensors/
//   SCD41: 기본 주기 측정 (5초, HubConfig.scd41_low_power = false). 메인 펌웨어는 저전력 30초 주기
//   SEN68: 연속 측정 (끄지 않음, DEC-SEN-04. 자동 팬 세정은 7일 주기라 이 시험에선 사실상 없음). 1초마다 data ready 확인 후 읽기, 10초마다 상태 레지스터
//   SHT45: 2초 고정밀 측정 (연결했을 때만)
//   ZE07-CO: D4 SoftwareSerial 9600 수신 → lib/ze07 파서. 5초 동안 프레임 없으면 '끊김'
// 되돌리기 어려운 명령(FRC, 공장 초기화, 자체 보정 등)은 보내지 않는다.
#include <Arduino.h>
#include <EEPROM.h>
#include <ESP8266WiFi.h>
#include <SoftwareSerial.h>
#include <Wire.h>
#include <math.h>

#include "display/lgfx_config.h"
#include "i2c_probe.h"
#include "sensor_hub.h"
#include "sensors/arduino_sensors.h"
#include "ui_logic.h"

namespace {

constexpr int kW = 240;
constexpr int kH = 320;
constexpr int kTabY = 284;
constexpr int kTabH = kH - kTabY;

constexpr uint16_t kBg = TFT_BLACK;
constexpr uint16_t kText = TFT_WHITE;
constexpr uint16_t kDim = 0x8410;
constexpr uint16_t kOk = 0x2DE6;
constexpr uint16_t kBad = 0xF9A6;
constexpr uint16_t kWarn = 0xFD20;
constexpr uint16_t kBar = 0x18E3;
constexpr uint16_t kAccent = 0x4D7F;

// 한글 글꼴은 플래시를 많이 차지해 두 크기만 (ESP8266 프로그램 영역 약 1MB)
const lgfx::IFont* const kF12 = &fonts::efontKR_12;
const lgfx::IFont* const kF16 = &fonts::efontKR_16;
const lgfx::IFont* const kBig = &fonts::Font4;  // 숫자용 (26px)

#ifndef AQ_A0_FULL_SCALE_V
#define AQ_A0_FULL_SCALE_V 3.2f  // NodeMCU A0 핀 기준 1023 눈금 전압 (칩 1.0V × (220k+100k)/100k)
#endif

enum Page : int { kPageMeasure, kPageI2c, kPageTouch, kPagePanel, kPageCount };
const char* const kTabNames[kPageCount] = {"측정", "I2C", "터치", "패널"};

AqDisplay g_lcd;
SoftwareSerial g_ze;

Page g_page = kPageMeasure;
bool g_redraw = true;

// --- 측정값 --------------------------------------------------------------------

sensors::HubConfig hubConfig() {
  sensors::HubConfig c;
  c.scd41_low_power = false;  // 시험용 5초 주기
  return c;
}
sensors::WireBus g_bus(Wire, PIN_I2C_SDA, PIN_I2C_SCL);
sensors::StreamPort g_ze_port(g_ze);
sensors::SensorHub g_hub(g_bus, &g_ze_port, hubConfig());

uint32_t g_last_log_ms = 0;
uint32_t g_last_measure_draw_ms = 0;

// --- A0 전원 전압 ------------------------------------------------------------------

constexpr int kA0EepromAt = 20;  // 터치 보정(0~17) 뒤
constexpr uint16_t kA0Magic = 0xB0A0;

struct A0Window {
  uint32_t n = 0;
  uint32_t sum = 0;
  uint16_t lo = 1023, hi = 0;
  void add(uint16_t r) {
    ++n;
    sum += r;
    if (r < lo) lo = r;
    if (r > hi) hi = r;
  }
  float mean() const { return n ? static_cast<float>(sum) / n : NAN; }
};

A0Window g_a0_log;    // 5초 로그 구간
A0Window g_a0_disp;   // 화면 1초 구간
A0Window g_a0_shown;  // 화면에 그리는 직전 1초 결과
uint16_t g_a0_all_lo = 1023;  // 부팅 후 최저 (raw)
float g_a0_offset = 0.0f;     // 보정 오프셋 (V). LED 방식이면 순방향 전압
bool g_a0_cal = false;
uint32_t g_a0_last_us = 0;

float a0Volts(float raw) { return raw * AQ_A0_FULL_SCALE_V / 1023.0f + g_a0_offset; }

void sampleA0() {
  const uint32_t us = micros();
  if (us - g_a0_last_us < 1000) return;
  g_a0_last_us = us;
  const uint16_t r = static_cast<uint16_t>(analogRead(A0));
  g_a0_log.add(r);
  g_a0_disp.add(r);
  if (r < g_a0_all_lo) g_a0_all_lo = r;
}

// 다른 작업 사이사이 기다릴 때 A0를 계속 읽음
void waitSampling(uint32_t ms) {
  const uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    sampleA0();
    yield();
  }
}

void loadA0Cal() {
  uint16_t magic = 0;
  EEPROM.get(kA0EepromAt, magic);
  if (magic == kA0Magic) {
    EEPROM.get(kA0EepromAt + 2, g_a0_offset);
    g_a0_cal = isfinite(g_a0_offset);
    if (!g_a0_cal) g_a0_offset = 0;
  }
  Serial.printf("[vbus] A0 눈금 %.2fV, 보정 %s (오프셋 %+.3fV)\n", AQ_A0_FULL_SCALE_V,
                g_a0_cal ? "있음" : "없음 → 멀티미터로 VU를 재서 v4.98 처럼 입력", g_a0_offset);
}

void calibrateA0(float measured) {
  const float m = g_a0_disp.n ? g_a0_disp.mean() : g_a0_shown.mean();
  if (!(measured > 2.0f && measured < 7.0f) || !isfinite(m)) {
    Serial.println("[vbus] 보정 실패: v 다음에 2~7 V 사이 값 (예: v4.98), A0 값이 있어야 함");
    return;
  }
  g_a0_offset = measured - m * AQ_A0_FULL_SCALE_V / 1023.0f;
  g_a0_cal = true;
  EEPROM.put(kA0EepromAt, kA0Magic);
  EEPROM.put(kA0EepromAt + 2, g_a0_offset);
  EEPROM.commit();
  g_a0_all_lo = 1023;
  Serial.printf("[vbus] 보정 저장: 오프셋 %+.3fV (A0 평균 raw %.1f = %.3fV)\n", g_a0_offset, m, measured);
}

void clearA0Cal() {
  g_a0_offset = 0;
  g_a0_cal = false;
  EEPROM.put(kA0EepromAt, static_cast<uint16_t>(0));
  EEPROM.commit();
  Serial.println("[vbus] A0 보정 지움 (A0 핀 전압 그대로 표시)");
}

// --- I2C 스캔 ----------------------------------------------------------------------

probe::ScanReport g_scan;
uint32_t g_scan_count = 0;
bool g_scan_now = false;

// --- 터치 ---------------------------------------------------------------------------

constexpr int kEepromSize = 32;
constexpr uint16_t kCalMagic = 0xA5C3;
uint16_t g_cal[8];
bool g_cal_loaded = false;
bool g_was_touched = false;
int32_t g_last_x = -1, g_last_y = -1;

// --- 그리기 도우미 ------------------------------------------------------------------

void text(const lgfx::IFont* f, uint16_t color, textdatum_t d, int x, int y, const char* s) {
  g_lcd.setFont(f);
  g_lcd.setTextColor(color);
  g_lcd.setTextDatum(d);
  g_lcd.drawString(s, x, y);
}

void header(const char* title, const char* right) {
  g_lcd.fillRect(0, 0, kW, 24, kBar);
  text(kF16, kText, top_left, 6, 4, title);
  if (right) text(kF12, kDim, top_right, kW - 6, 6, right);
}

void drawTabs() {
  const int w = kW / kPageCount;
  for (int i = 0; i < kPageCount; ++i) {
    const bool sel = i == g_page;
    g_lcd.fillRect(i * w, kTabY, w, kTabH, sel ? kAccent : kBar);
    g_lcd.drawFastVLine(i * w, kTabY, kTabH, kBg);
    text(kF16, sel ? TFT_WHITE : kDim, middle_center, i * w + w / 2, kTabY + kTabH / 2, kTabNames[i]);
  }
}

struct Button {
  int x, y, w, h;
  const char* label;
  bool hit(int32_t tx, int32_t ty) const { return tx >= x && tx < x + w && ty >= y && ty < y + h; }
  void draw(uint16_t color) const {
    g_lcd.fillRoundRect(x, y, w, h, 6, color);
    text(kF16, TFT_WHITE, middle_center, x + w / 2, y + h / 2, label);
  }
};

constexpr int kCanvasTop = 70;
constexpr int kCanvasBottom = 238;
const Button kBtnClear{4, 244, 114, 34, "지우기"};
const Button kBtnCal{122, 244, 114, 34, "터치 보정"};

void fmt(char* buf, size_t n, float v, int dec) { ui::formatFixed(buf, n, v, dec); }

// --- 측정 화면 ----------------------------------------------------------------------

// 큰 값 한 줄: 이름(왼쪽) / 값+단위(가운데 오른쪽 정렬) / 등급(오른쪽)
void bigRow(int y, const char* name, const char* value, const char* unit, ui::Grade g) {
  g_lcd.fillRect(0, y, kW, 40, kBg);
  text(kF16, kDim, top_left, 6, y + 2, name);
  text(kF12, kDim, top_left, 6, y + 22, unit);
  text(kBig, ui::gradeColor565(g), top_right, 168, y + 6, value);
  text(kF16, ui::gradeColor565(g), top_right, kW - 6, y + 10, ui::gradeLabel(g));
}

void row(int y, const char* s, uint16_t color = kText) {
  g_lcd.fillRect(0, y, kW, 17, kBg);
  text(kF16, color, top_left, 6, y, s);
}

// 센서 상태 한 칸: 이름 + OK / 예열 / 없음 / 오류 (+ CRC 오류 수)
void statusCell(int x, int y, const char* name, sensors::State st, uint32_t n_crc) {
  const char* s;
  uint16_t c;
  switch (st) {
    case sensors::State::Ok: s = "OK"; c = kOk; break;
    case sensors::State::Warmup: s = "예열"; c = kWarn; break;
    case sensors::State::Error: s = "오류"; c = kBad; break;
    default: s = "없음"; c = kBad; break;
  }
  char buf[24];
  if (n_crc > 0 && st != sensors::State::Missing)
    snprintf(buf, sizeof buf, "%s %s c%lu", name, s, static_cast<unsigned long>(n_crc));
  else
    snprintf(buf, sizeof buf, "%s %s", name, s);
  text(kF12, c, top_left, x, y, buf);
}

void drawMeasure(bool full) {
  const uint32_t now = millis();
  char buf[64], a[16], b[16], c[16];
  if (full) g_lcd.fillRect(0, 0, kW, kTabY, kBg);
  ui::formatUptime(a, sizeof a, now / 1000);
  snprintf(buf, sizeof buf, "up %s", a);
  header("측정값 (NodeMCU)", buf);

  const sensors::Readings& r = g_hub.readings();
  // CO2 (SCD41)
  const float co2 = r.co2_ppm;
  fmt(a, sizeof a, co2, 0);
  bigRow(28, "CO2", a, "ppm", ui::gradeCo2(co2));
  // PM2.5 (SEN68)
  fmt(a, sizeof a, r.pm25, 1);
  bigRow(70, "PM2.5", a, "ug/m3", ui::gradePm25(r.pm25));

  int y = 114;
  fmt(a, sizeof a, r.pm1, 1);
  fmt(b, sizeof b, r.pm4, 1);
  fmt(c, sizeof c, r.pm10, 1);
  snprintf(buf, sizeof buf, "PM1 %s  PM4 %s  PM10 %s", a, b, c);
  row(y, buf);
  y += 20;
  fmt(a, sizeof a, r.hcho_ppb, 1);
  fmt(b, sizeof b, r.co_ppm, 1);
  snprintf(buf, sizeof buf, "HCHO %s ppb   CO %s ppm", a, b);
  row(y, buf);
  y += 20;
  fmt(a, sizeof a, r.voc_index, 0);
  fmt(b, sizeof b, r.nox_index, 0);
  snprintf(buf, sizeof buf, "VOC 지수 %s   NOx 지수 %s", a, b);
  row(y, buf);
  y += 24;
  fmt(a, sizeof a, r.sen68_temp_c, 1);
  fmt(b, sizeof b, r.sen68_rh, 1);
  snprintf(buf, sizeof buf, "SEN68  %s°C  %s%%RH", a, b);
  row(y, buf, kDim);
  y += 20;
  fmt(a, sizeof a, r.scd41_temp_c, 1);
  fmt(b, sizeof b, r.scd41_rh, 1);
  snprintf(buf, sizeof buf, "SCD41  %s°C  %s%%RH", a, b);
  row(y, buf, kDim);
  y += 22;

  g_lcd.fillRect(0, y, kW, kTabY - y, kBg);
  statusCell(6, y, "SEN68", r.state[sensors::kSen68], g_hub.sen68().stats().crc);
  statusCell(88, y, "SCD41", r.state[sensors::kScd41], g_hub.scd41().stats().crc);
  statusCell(170, y, "ZE07", r.state[sensors::kZe07], g_hub.ze07().badFrames());
  y += 16;
  {
    const A0Window& w = g_a0_shown;
    if (w.n == 0) {
      snprintf(buf, sizeof buf, "전원 A0 -");
    } else if (w.hi < 10) {
      snprintf(buf, sizeof buf, "전원 A0 미연결? (raw %u)", w.hi);
    } else {
      fmt(a, sizeof a, a0Volts(w.mean()), 2);
      fmt(b, sizeof b, a0Volts(w.lo), 2);
      fmt(c, sizeof c, a0Volts(g_a0_all_lo), 2);
      // 직전 1초 평균, 직전 1초 최저 / 부팅 후 최저
      snprintf(buf, sizeof buf, "%s %sV 최저 %s / %s%s", g_a0_cal ? "USB" : "A0", a, b, c,
               g_a0_cal ? "" : " (보정 전)");
    }
    g_lcd.fillRect(0, y, kW, 14, kBg);
    text(kF12, (w.n && w.hi >= 10) ? kText : kDim, top_left, 6, y, buf);
  }
  y += 14;
  text(kF12, kDim, top_left, 6, y, "CO는 예열 몇 분 필요. 경보기 대용 아님");
}

// --- I2C 화면 ---------------------------------------------------------------------

void drawI2c(bool scanning) {
  char buf[64];
  g_lcd.fillRect(0, 0, kW, kTabY, kBg);
  snprintf(buf, sizeof buf, scanning ? "스캔 중..." : "#%lu  %lums", static_cast<unsigned long>(g_scan_count),
           static_cast<unsigned long>(g_scan.took_ms));
  header("I2C (SDA D2, SCL D1)", buf);
  if (g_scan_count == 0) {
    text(kF16, kDim, top_left, 6, 34, scanning ? "스캔 중..." : "화면을 누르면 스캔");
    return;
  }
  int y = 30;
  snprintf(buf, sizeof buf, "풀업  SDA %s   SCL %s%s", g_scan.sda_high ? "O" : "X", g_scan.scl_high ? "O" : "X",
           g_scan.recovered ? "  (복구함)" : "");
  text(kF16, (g_scan.sda_high && g_scan.scl_high) ? kOk : kBad, top_left, 6, y, buf);
  y += 20;
  if (!g_scan.bus_ok) {
    text(kF16, kBad, top_left, 6, y, "버스 이상: 스캔 안 함");
    text(kF12, kText, top_left, 6, y + 22, "센서 보드 3V·G 연결 확인");
    text(kF12, kText, top_left, 6, y + 38, "SDA = D2, SCL = D1 (바뀌었는지)");
    text(kF12, kDim, top_left, 6, y + 54, "시리얼 로그에 자세한 내용");
    return;
  }
  for (int i = 0; i < g_scan.n_dev; ++i) {
    const probe::DeviceReport& d = g_scan.dev[i];
    const bool used = d.addr == sensors::Scd41Driver::kAddr || d.addr == sensors::Sen68Driver::kAddr ||
                      d.addr == sensors::Sht45Driver::kAddr;  // 이 시험에 연결한 것
    if (!used && !d.found) continue;                          // 나머지는 아직 미연결
    const uint16_t c = d.found ? (d.warn ? kWarn : kOk) : kBad;
    snprintf(buf, sizeof buf, "%s 0x%02X %s%s", d.found ? "O" : "X", d.addr, d.name, d.found ? "" : "  없음");
    text(kF16, c, top_left, 6, y, buf);
    y += 19;
    if (!d.found) {
      text(kF12, kDim, top_left, 22, y, d.note);
      y += 16;
    }
    for (int k = 0; k < probe::kIdLines; ++k) {
      if (!d.found || d.id[k][0] == '\0') continue;
      text(kF12, d.warn ? kWarn : kText, top_left, 22, y, d.id[k]);
      y += 15;
    }
    y += 4;
  }
  text(kF12, kDim, top_left, 6, y, "SHT45는 이 시험에서 미연결");
  y += 16;
  int extra = 0;
  char line[64] = "기타:";
  for (int k = 0; k < g_scan.n_found && k < probe::kMaxFound; ++k) {
    bool expected = false;
    for (int i = 0; i < g_scan.n_dev; ++i) expected |= g_scan.found[k] == g_scan.dev[i].addr;
    if (expected) continue;
    ++extra;
    const size_t len = strlen(line);
    snprintf(line + len, sizeof line - len, " 0x%02X", g_scan.found[k]);
  }
  if (extra > 0) text(kF12, kWarn, top_left, 6, y, line);
  if (g_scan.n_found == 0) text(kF12, kBad, top_left, 6, y, "응답 없음: SDA/SCL 뒤바뀜·전원 확인");
}

void scanNow() {
  drawI2c(true);
  drawTabs();
  probe::run(&g_scan, &Serial);
  ++g_scan_count;
  // probe가 SCD41 주기 측정을 멈췄으므로 드라이버가 처음부터 다시 시작 (SEN68은 측정을 멈추지 않음)
  g_hub.scd41().reinit(millis());
  g_redraw = true;
}

// --- 터치 화면 ----------------------------------------------------------------------

void drawTouchFrame() {
  g_lcd.fillRect(0, 0, kW, kTabY, kBg);
  header("터치 테스트", g_cal_loaded ? "보정값 사용 중" : "보정 전 (기본값)");
  g_lcd.drawRect(0, kCanvasTop, kW, kCanvasBottom - kCanvasTop, kDim);
  text(kF12, kDim, middle_center, kW / 2, (kCanvasTop + kCanvasBottom) / 2, "여기를 눌러 보세요");
  kBtnClear.draw(kBar);
  kBtnCal.draw(kAccent);
}

void drawTouchStatus(bool touched, int32_t x, int32_t y, uint16_t rx, uint16_t ry) {
  char buf[64];
  g_lcd.fillRect(0, 26, kW, kCanvasTop - 27, kBg);
  if (touched) snprintf(buf, sizeof buf, "화면 x %ld  y %ld", static_cast<long>(x), static_cast<long>(y));
  else snprintf(buf, sizeof buf, "화면 -");
  text(kF16, touched ? kOk : kDim, top_left, 6, 28, buf);
  snprintf(buf, sizeof buf, "raw %u, %u   (T_IRQ 미연결)", rx, ry);
  text(kF12, kDim, top_left, 6, 50, buf);
}

void loadCalibration() {
  uint16_t magic = 0;
  EEPROM.get(0, magic);
  if (magic == kCalMagic) {
    EEPROM.get(2, g_cal);
    g_lcd.setTouchCalibrate(g_cal);
    g_cal_loaded = true;
    Serial.print("[touch] EEPROM 보정값 불러옴:");
    for (uint16_t v : g_cal) Serial.printf(" %u", v);
    Serial.println();
  } else {
    Serial.println("[touch] 저장된 보정값 없음 → 터치 탭 [터치 보정] 또는 시리얼 'c'");
  }
}

void calibrate() {
  Serial.println("[touch] 보정 시작: 화면 네 귀퉁이 화살표 끝을 차례로 누르세요");
  g_lcd.fillScreen(kBg);
  text(kF16, kText, middle_center, kW / 2, kH / 2 - 12, "터치 보정");
  text(kF12, kDim, middle_center, kW / 2, kH / 2 + 12, "화살표 끝을 차례로 누르세요");
  g_lcd.calibrateTouch(g_cal, static_cast<uint16_t>(TFT_WHITE), kBg, 20);  // 네 점을 다 누를 때까지 기다림
  g_lcd.setTouchCalibrate(g_cal);
  EEPROM.put(0, kCalMagic);
  EEPROM.put(2, g_cal);
  EEPROM.commit();
  g_cal_loaded = true;
  Serial.print("[touch] 보정 완료, EEPROM 저장:");
  for (uint16_t v : g_cal) Serial.printf(" %u", v);
  Serial.println("\n[touch] ESP32-S3로 옮겨도 같은 모듈이면 비슷한 값. 8개 값을 기록해 두세요");
  g_page = kPageTouch;
  g_redraw = true;
  g_was_touched = true;  // 보정 마지막 누름이 버튼으로 읽히지 않게
}

void clearCalibration() {
  EEPROM.put(0, static_cast<uint16_t>(0));
  EEPROM.commit();
  Serial.println("[touch] 저장된 보정값 지움 (재부팅하면 기본값)");
}

// --- 패널 화면 ----------------------------------------------------------------------

void drawPanel() {
  char buf[64];
  g_lcd.fillRect(0, 0, kW, kTabY, kBg);
  header("패널 확인", nullptr);
  snprintf(buf, sizeof buf, "판별 %s → 사용 %s", ui::panelName(g_lcd.detectedPanel()),
           ui::panelName(g_lcd.selectedPanel()));
  text(kF16, kText, top_left, 6, 30, buf);
  snprintf(buf, sizeof buf, "RDDID %08lX  RDDST %08lX", static_cast<unsigned long>(g_lcd.rddid()),
           static_cast<unsigned long>(g_lcd.rddst()));
  text(kF12, kDim, top_left, 6, 52, buf);

  struct Bar { uint16_t color; const char* name; uint16_t ink; };
  const Bar bars[] = {{TFT_RED, "빨강", TFT_WHITE}, {TFT_GREEN, "초록", TFT_BLACK},
                      {TFT_BLUE, "파랑", TFT_WHITE}, {TFT_WHITE, "흰색", TFT_BLACK}};
  int y = 72;
  for (const Bar& b : bars) {
    g_lcd.fillRect(6, y, kW - 12, 24, b.color);
    text(kF16, b.ink, middle_left, 12, y + 12, b.name);
    y += 26;
  }
  for (int x = 0; x < kW - 12; ++x) {
    const uint8_t v = static_cast<uint8_t>(x * 255 / (kW - 13));
    g_lcd.drawFastVLine(6 + x, y, 14, g_lcd.color565(v, v, v));
  }
  y += 20;
  text(kF12, kDim, top_left, 6, y, "글자 이름과 막대 색이 같아야 정상");
  text(kF12, kDim, top_left, 6, y + 16, "배경이 흰색 → -DAQ_TFT_INVERT_FLIP=1");
  text(kF12, kDim, top_left, 6, y + 32, "빨강↔파랑 바뀜 → -DAQ_TFT_BGR=1");
  text(kF12, kDim, top_left, 6, y + 48, "판별 실패(Unknown) → SDO가 D6인지 확인");
  text(kF12, kDim, top_left, 6, y + 64, "백라이트는 LED → 3V 고정 (밝기 조절 없음)");
}

// --- 입력 ---------------------------------------------------------------------------

void setPage(int p) {
  g_page = static_cast<Page>((p + kPageCount) % kPageCount);
  g_redraw = true;
  if (g_page == kPageI2c && g_scan_count == 0) g_scan_now = true;
}

void onTap(int32_t x, int32_t y) {
  if (y >= kTabY) {
    setPage(x * kPageCount / kW);
    return;
  }
  if (g_page == kPageTouch) {
    if (kBtnClear.hit(x, y)) g_redraw = true;
    else if (kBtnCal.hit(x, y)) calibrate();
  } else if (g_page == kPageI2c) {
    g_scan_now = true;  // I2C 화면은 아무 데나 누르면 다시 스캔
  }
}

void pollTouch() {
  int32_t x = -1, y = -1;
  uint16_t rx = 0, ry = 0;
  const bool touched = g_lcd.getTouch(&x, &y) > 0;
  if (touched) g_lcd.getTouchRaw(&rx, &ry);

  if (g_page == kPageTouch) {
    static uint32_t last_status = 0;
    if (touched || millis() - last_status > 300) {
      last_status = millis();
      drawTouchStatus(touched, x, y, rx, ry);
    }
    if (touched && y > kCanvasTop && y < kCanvasBottom) {
      if (g_was_touched && g_last_y > kCanvasTop && g_last_y < kCanvasBottom)
        g_lcd.drawLine(g_last_x, g_last_y, x, y, TFT_YELLOW);
      g_lcd.fillCircle(x, y, 2, TFT_YELLOW);
    }
  }
  if (touched && !g_was_touched) {
    Serial.printf("[touch] 누름 화면 (%ld, %ld) raw (%u, %u)\n", static_cast<long>(x), static_cast<long>(y), rx, ry);
    onTap(x, y);
  }
  g_was_touched = touched;
  g_last_x = x;
  g_last_y = y;
}

void pollSerial() {
  while (Serial.available() > 0) {
    switch (Serial.read()) {
      case '1': setPage(kPageMeasure); break;
      case '2': setPage(kPageI2c); g_scan_now = true; break;
      case '3': setPage(kPageTouch); break;
      case '4': setPage(kPagePanel); break;
      case 'r': setPage(kPageI2c); g_scan_now = true; break;
      case 'c': calibrate(); break;
      case 'x': clearCalibration(); break;
      case 'v': calibrateA0(Serial.parseFloat()); break;
      case 'o': clearA0Cal(); break;
      default: break;
    }
  }
}

void logValues() {
  char co2[8], t1[8], h1[8], p1[8], p25[8], p4[8], p10[8], voc[8], nox[8], hcho[8], t2[8], h2[8], co[8];
  const sensors::Readings& r = g_hub.readings();
  fmt(co2, sizeof co2, r.co2_ppm, 0);
  fmt(t1, sizeof t1, r.scd41_temp_c, 1);
  fmt(h1, sizeof h1, r.scd41_rh, 1);
  fmt(p1, sizeof p1, r.pm1, 1);
  fmt(p25, sizeof p25, r.pm25, 1);
  fmt(p4, sizeof p4, r.pm4, 1);
  fmt(p10, sizeof p10, r.pm10, 1);
  fmt(voc, sizeof voc, r.voc_index, 0);
  fmt(nox, sizeof nox, r.nox_index, 0);
  fmt(hcho, sizeof hcho, r.hcho_ppb, 1);
  fmt(t2, sizeof t2, r.sen68_temp_c, 1);
  fmt(h2, sizeof h2, r.sen68_rh, 1);
  fmt(co, sizeof co, r.co_ppm, 1);
  Serial.printf("[val] CO2 %s ppm (%sC %s%%) | PM1 %s PM2.5 %s PM4 %s PM10 %s | VOC %s NOx %s HCHO %s ppb (%sC %s%%) | CO %s ppm\n",
                co2, t1, h1, p1, p25, p4, p10, voc, nox, hcho, t2, h2, co);
  static const char* const kSt[] = {"없음", "예열", "OK", "오류"};
  const sensors::DriverStats& a = g_hub.sen68().stats();
  const sensors::DriverStats& b = g_hub.scd41().stats();
  Serial.printf("[cnt] SEN68 %s ok %lu crc %lu nack %lu to %lu st 0x%08lX | SCD41 %s %s ok %lu crc %lu nack %lu to %lu | "
                "ZE07 %s frames %lu bad %lu bytes %lu | 복구 %lu | heap %u\n",
                kSt[static_cast<int>(r.state[sensors::kSen68])], static_cast<unsigned long>(a.ok),
                static_cast<unsigned long>(a.crc), static_cast<unsigned long>(a.nack), static_cast<unsigned long>(a.timeout),
                static_cast<unsigned long>(r.sen68_status), kSt[static_cast<int>(r.state[sensors::kScd41])],
                r.scd41_variant, static_cast<unsigned long>(b.ok), static_cast<unsigned long>(b.crc),
                static_cast<unsigned long>(b.nack), static_cast<unsigned long>(b.timeout),
                kSt[static_cast<int>(r.state[sensors::kZe07])], static_cast<unsigned long>(g_hub.ze07().frames()),
                static_cast<unsigned long>(g_hub.ze07().badFrames()), static_cast<unsigned long>(g_hub.ze07().bytes()),
                static_cast<unsigned long>(g_hub.recoveries()), ESP.getFreeHeap());
  const A0Window& w = g_a0_log;
  if (w.n > 0) {
    Serial.printf("[vbus] %s 평균 %.3fV 최저 %.3fV 최고 %.3fV (raw %.1f / %u / %u, %lu회) 부팅 후 최저 %.3fV%s\n",
                  g_a0_cal ? "USB 5V" : "A0 핀", a0Volts(w.mean()), a0Volts(w.lo), a0Volts(w.hi), w.mean(), w.lo,
                  w.hi, static_cast<unsigned long>(w.n), a0Volts(g_a0_all_lo), g_a0_cal ? "" : " (보정 전)");
  }
  g_a0_log = A0Window{};
}

}  // namespace

void setup() {
  // Wi-Fi는 이 시험에 필요 없음 → 꺼서 전류·발열을 줄임 (AMS1117 부담)
  WiFi.mode(WIFI_OFF);
  WiFi.forceSleepBegin();

  Serial.begin(115200);
  delay(200);
  Serial.println("\n[nodemcu] 공기질 측정기 임시 시험 (TFT + SCD41 + SEN68 + ZE07-CO)");
  EEPROM.begin(kEepromSize);
  loadA0Cal();

  g_lcd.detectPanel();
  Serial.printf("[tft] RDDID 0x%08lX, RDDST 0x%08lX → 판별 %s, 사용 %s\n",
                static_cast<unsigned long>(g_lcd.rddid()), static_cast<unsigned long>(g_lcd.rddst()),
                ui::panelName(g_lcd.detectedPanel()), ui::panelName(g_lcd.selectedPanel()));
  if (g_lcd.detectedPanel() == ui::PanelKind::Unknown)
    Serial.println("[tft] 판별 실패: SDO(MISO) → D6 배선 확인. 기본 ILI9341로 진행");
  g_lcd.init();
  g_lcd.setRotation(AQ_TFT_ROTATION);  // 세로 240×320, 기본 2 = 180° (케이스처럼 핀헤더가 위)
  Serial.printf("[tft] 회전 %d (거꾸로 보이면 -DAQ_TFT_ROTATION=%d)\n", AQ_TFT_ROTATION, AQ_TFT_ROTATION == 2 ? 0 : 2);
  g_lcd.fillScreen(kBg);
  text(kF16, kText, middle_center, kW / 2, kH / 2 - 10, "센서 시작 중...");
  loadCalibration();

  g_ze.begin(9600, SWSERIAL_8N1, PIN_ZE07_RX, -1, false, 64);
  g_bus.begin(100000);
  g_hub.begin(millis());
  Serial.println("[sensors] SensorHub 시작 (SEN68 연속 측정, SCD41 5초 주기, ZE07 D4)");

  // 보정값이 없으면 5초 동안 화면을 누르면 바로 보정 시작
  if (!g_cal_loaded) {
    g_lcd.fillScreen(kBg);
    text(kF16, kText, middle_center, kW / 2, kH / 2 - 20, "터치 보정값 없음");
    text(kF12, kDim, middle_center, kW / 2, kH / 2 + 4, "5초 안에 화면을 누르면 보정 시작");
    text(kF12, kDim, middle_center, kW / 2, kH / 2 + 22, "(나중에: 터치 탭 또는 시리얼 'c')");
    const uint32_t t0 = millis();
    while (millis() - t0 < 5000) {
      uint16_t rx, ry;
      if (g_lcd.getTouchRaw(&rx, &ry) > 0) {
        while (g_lcd.getTouchRaw(&rx, &ry) > 0) delay(10);  // 뗄 때까지
        calibrate();
        break;
      }
      delay(20);
    }
    g_page = kPageMeasure;
  }
  Serial.println("[nodemcu] 화면: 아래 탭. 시리얼: 1 측정, 2 I2C, 3 터치, 4 패널, r 스캔, c 터치 보정, x 보정값 지움, "
                 "v<전압> A0 보정 (예: v4.98), o A0 보정 지움");
  g_redraw = true;
}

void loop() {
  const uint32_t now = millis();
  sampleA0();
  pollSerial();
  pollTouch();
  g_hub.poll(now);  // 막지 않음 (명령 대기는 드라이버 안에서 시각으로)
  static uint32_t a0_rot_ms = 0;
  if (now - a0_rot_ms >= 1000) {  // 화면용 1초 구간 (어느 탭이든 돌려서 합이 넘치지 않게)
    a0_rot_ms = now;
    g_a0_shown = g_a0_disp;
    g_a0_disp = A0Window{};
  }
  if (now - g_last_log_ms >= 5000) {
    g_last_log_ms = now;
    logValues();
  }
  if (g_page == kPageI2c && g_scan_now) {
    g_scan_now = false;
    scanNow();
  }
  if (g_redraw) {
    g_redraw = false;
    switch (g_page) {
      case kPageMeasure: drawMeasure(true); g_last_measure_draw_ms = now; break;
      case kPageI2c: drawI2c(false); break;
      case kPageTouch: drawTouchFrame(); drawTouchStatus(false, 0, 0, 0, 0); break;
      case kPagePanel: drawPanel(); break;
      default: break;
    }
    drawTabs();
  } else if (g_page == kPageMeasure && now - g_last_measure_draw_ms >= 1000) {
    g_last_measure_draw_ms = now;
    drawMeasure(false);
  }
  waitSampling(5);
}
