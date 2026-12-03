// 2.4" TFT + XPT2046 터치 + I2C 스캔 bring-up 펌웨어 (env:tfttest). 메인 펌웨어와 따로 빌드됨
//
//   pio run -e tfttest -t upload
//   pio device monitor -e tfttest
//
// 배선: docs/wiring-bringup.svg (USB만으로 동작, 배터리·충전 모듈 없이)
//
// 화면 (아래 탭을 누르거나, 보드의 BOOT 버튼을 짧게 눌러 넘김):
//   I2C  : 5초마다 스캔. 기대 장치 O/X, SCD41 시리얼·변종, SEN68 제품명·시리얼
//   터치 : 누른 곳에 점 찍기, raw 값·화면 좌표·T_IRQ 상태 표시. [지우기] [보정]
//   패널 : 판별된 컨트롤러(ILI9341/ST7789), RDDID, 색 막대(색 반전·RGB 순서 확인), 백라이트 밝기
//
// 터치 보정: [보정] 버튼, BOOT 버튼 2초, 또는 시리얼 'c'. 결과는 NVS에 저장(재부팅 후 유지)하고 시리얼에 출력.
// 시리얼 명령: 1/2/3 화면 선택, r 다시 스캔, c 터치 보정, x 저장된 보정값 지우기
#include <Arduino.h>
#include <Preferences.h>

#include "display/lgfx_config.h"
#include "i2c_probe.h"
#include "panel_id.h"
#include "pins.h"

namespace {

constexpr int kW = 240;
constexpr int kH = 320;
constexpr int kTabY = 284;      // 아래 탭 막대
constexpr int kTabH = kH - kTabY;
constexpr int kBootPin = 0;     // DevKitC-1 BOOT 버튼 (부팅 후에는 일반 입력으로 읽어도 됨)
constexpr uint32_t kScanEveryMs = 5000;

constexpr uint16_t kBg = TFT_BLACK;
constexpr uint16_t kText = TFT_WHITE;
constexpr uint16_t kDim = 0x8410;
constexpr uint16_t kOk = 0x2DE6;     // 초록
constexpr uint16_t kBad = 0xF9A6;    // 빨강
constexpr uint16_t kWarn = 0xFD20;   // 주황
constexpr uint16_t kBar = 0x18E3;
constexpr uint16_t kAccent = 0x4D7F; // 파랑

const lgfx::IFont* const kF12 = &fonts::efontKR_12;
const lgfx::IFont* const kF14 = &fonts::efontKR_14;
const lgfx::IFont* const kF16 = &fonts::efontKR_16;

enum Page { kPageI2c, kPageTouch, kPagePanel, kPageCount };
const char* const kTabNames[kPageCount] = {"I2C", "터치", "패널"};

AqDisplay g_lcd;
Preferences g_prefs;
Page g_page = kPageI2c;
bool g_redraw = true;

probe::ScanReport g_scan;
uint32_t g_scan_count = 0;
uint32_t g_last_scan_ms = 0;
bool g_scan_now = true;

uint16_t g_cal[8];
bool g_cal_loaded = false;
bool g_was_touched = false;
int32_t g_last_x = -1, g_last_y = -1;

const uint8_t kBrightSteps[] = {255, 128, 48, 12};
int g_bright_idx = 0;

bool g_boot_down = false;
uint32_t g_boot_since = 0;
bool g_boot_long_done = false;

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
    text(kF14, TFT_WHITE, middle_center, x + w / 2, y + h / 2, label);
  }
};

constexpr int kCanvasTop = 70;
constexpr int kCanvasBottom = 238;
const Button kBtnClear{4, 244, 114, 34, "지우기"};
const Button kBtnCal{122, 244, 114, 34, "터치 보정"};
const Button kBtnBright{4, 244, 232, 34, "백라이트 밝기 바꾸기"};

// --- I2C 화면 ---------------------------------------------------------------------

void drawI2c(bool scanning) {
  char buf[64];
  g_lcd.fillRect(0, 0, kW, kTabY, kBg);
  snprintf(buf, sizeof buf, scanning ? "스캔 중..." : "#%lu  %lums", static_cast<unsigned long>(g_scan_count),
           static_cast<unsigned long>(g_scan.took_ms));
  header("I2C 스캔 (SDA 1, SCL 2)", buf);

  if (g_scan_count == 0) {
    text(kF14, kDim, top_left, 6, 34, "첫 스캔 중...");
    return;
  }
  int y = 30;
  snprintf(buf, sizeof buf, "풀업  SDA %s   SCL %s%s", g_scan.sda_high ? "O" : "X", g_scan.scl_high ? "O" : "X",
           g_scan.recovered ? "  (복구함)" : "");
  text(kF14, (g_scan.sda_high && g_scan.scl_high) ? kOk : kBad, top_left, 6, y, buf);
  y += 18;
  if (!g_scan.bus_ok) {
    text(kF14, kBad, top_left, 6, y, "버스 이상: 스캔 안 함");
    text(kF12, kText, top_left, 6, y + 20, "센서 보드 3.3V·GND 연결 확인");
    text(kF12, kText, top_left, 6, y + 36, "보드에 풀업이 없으면 4.7kΩ → 3.3V");
    text(kF12, kDim, top_left, 6, y + 52, "시리얼 로그에 자세한 내용");
    return;
  }

  for (int i = 0; i < g_scan.n_dev; ++i) {
    const probe::DeviceReport& d = g_scan.dev[i];
    const bool later = (d.addr == 0x10 || d.addr == 0x36 || d.addr == 0x44) && !d.found;  // 아직 안 산 것·미연결
    const uint16_t c = d.found ? (d.warn ? kWarn : kOk) : (later ? kDim : kBad);
    snprintf(buf, sizeof buf, "%s 0x%02X %s%s", d.found ? "O" : "X", d.addr, d.name,
             d.found ? "" : (later ? "  (미연결)" : "  없음"));
    text(kF14, c, top_left, 6, y, buf);
    y += 17;
    for (int k = 0; k < probe::kIdLines; ++k) {
      if (!d.found || d.id[k][0] == '\0') continue;
      text(kF12, d.warn ? kWarn : kText, top_left, 22, y, d.id[k]);
      y += 14;
    }
    y += 2;
  }

  // 기대 목록에 없는 주소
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
  if (extra > 0) text(kF12, kWarn, top_left, 6, y + 2, line);
  if (g_scan.n_found == 0) text(kF12, kBad, top_left, 6, y + 2, "응답 없음: SDA/SCL 뒤바뀜·전원 확인");
}

void scanNow() {
  drawI2c(true);
  drawTabs();
  probe::run(&g_scan, &Serial);
  ++g_scan_count;
  g_last_scan_ms = millis();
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
  text(kF14, touched ? kOk : kDim, top_left, 6, 28, buf);
  snprintf(buf, sizeof buf, "raw %u, %u   T_IRQ %s", rx, ry, digitalRead(PIN_TOUCH_IRQ) == LOW ? "LOW(눌림)" : "HIGH");
  text(kF12, kDim, top_left, 6, 48, buf);
}

void loadCalibration() {
  g_prefs.begin("aqtouch", true);
  g_cal_loaded = g_prefs.getBytes("cal", g_cal, sizeof g_cal) == sizeof g_cal;
  g_prefs.end();
  if (g_cal_loaded) {
    g_lcd.setTouchCalibrate(g_cal);
    Serial.print("[touch] NVS 보정값 불러옴:");
    for (uint16_t v : g_cal) Serial.printf(" %u", v);
    Serial.println();
  } else {
    Serial.println("[touch] 저장된 보정값 없음 → [터치 보정] 버튼, BOOT 2초, 또는 시리얼 'c'");
  }
}

void calibrate() {
  Serial.println("[touch] 보정 시작: 화면 네 귀퉁이 화살표 끝을 차례로 누르세요");
  g_lcd.fillScreen(kBg);
  text(kF16, kText, middle_center, kW / 2, kH / 2 - 12, "터치 보정");
  text(kF12, kDim, middle_center, kW / 2, kH / 2 + 12, "화살표 끝을 차례로 누르세요");
  g_lcd.calibrateTouch(g_cal, static_cast<uint16_t>(TFT_WHITE), kBg, 20);  // 네 점을 다 누를 때까지 기다림
  g_lcd.setTouchCalibrate(g_cal);
  g_prefs.begin("aqtouch", false);
  g_prefs.putBytes("cal", g_cal, sizeof g_cal);
  g_prefs.end();
  g_cal_loaded = true;
  Serial.print("[touch] 보정 완료, NVS 저장:");
  for (uint16_t v : g_cal) Serial.printf(" %u", v);
  Serial.println("\n[touch] 메인 펌웨어에 넣을 때 이 8개 값을 기록해 두세요");
  g_page = kPageTouch;
  g_redraw = true;
  g_was_touched = true;  // 보정 마지막 누름이 버튼으로 읽히지 않게
}

void clearCalibration() {
  g_prefs.begin("aqtouch", false);
  g_prefs.remove("cal");
  g_prefs.end();
  Serial.println("[touch] 저장된 보정값 지움 (재부팅하면 기본값)");
}

// --- 패널 화면 ----------------------------------------------------------------------

void drawPanel() {
  char buf[64];
  g_lcd.fillRect(0, 0, kW, kTabY, kBg);
  header("패널 확인", nullptr);
  snprintf(buf, sizeof buf, "판별 %s → 사용 %s", ui::panelName(g_lcd.detectedPanel()),
           ui::panelName(g_lcd.selectedPanel()));
  text(kF14, kText, top_left, 6, 30, buf);
  snprintf(buf, sizeof buf, "RDDID %08lX  RDDST %08lX", static_cast<unsigned long>(g_lcd.rddid()),
           static_cast<unsigned long>(g_lcd.rddst()));
  text(kF12, kDim, top_left, 6, 50, buf);

  struct Bar { uint16_t color; const char* name; uint16_t ink; };
  const Bar bars[] = {{TFT_RED, "빨강", TFT_WHITE}, {TFT_GREEN, "초록", TFT_BLACK},
                      {TFT_BLUE, "파랑", TFT_WHITE}, {TFT_WHITE, "흰색", TFT_BLACK}};
  int y = 70;
  for (const Bar& b : bars) {
    g_lcd.fillRect(6, y, kW - 12, 24, b.color);
    text(kF14, b.ink, middle_left, 12, y + 12, b.name);
    y += 26;
  }
  // 회색 계조: 왼쪽 검정 → 오른쪽 흰색이어야 정상
  for (int x = 0; x < kW - 12; ++x) {
    const uint8_t v = static_cast<uint8_t>(x * 255 / (kW - 13));
    g_lcd.drawFastVLine(6 + x, y, 14, g_lcd.color565(v, v, v));
  }
  y += 18;
  text(kF12, kDim, top_left, 6, y, "글자 이름과 막대 색이 같아야 정상");
  text(kF12, kDim, top_left, 6, y + 14, "배경이 흰색 → -DAQ_TFT_INVERT_FLIP=1");
  text(kF12, kDim, top_left, 6, y + 28, "빨강↔파랑 바뀜 → -DAQ_TFT_BGR=1");
  snprintf(buf, sizeof buf, "백라이트 %u/255 (GPIO 13 PWM)", kBrightSteps[g_bright_idx]);
  text(kF12, kText, top_left, 6, y + 44, buf);
  kBtnBright.draw(kAccent);
}

// --- 입력 ---------------------------------------------------------------------------

void setPage(int p) {
  g_page = static_cast<Page>((p + kPageCount) % kPageCount);
  g_redraw = true;
  if (g_page == kPageI2c) g_scan_now = true;
}

void onTap(int32_t x, int32_t y) {
  if (y >= kTabY) {
    setPage(x * kPageCount / kW);
    return;
  }
  if (g_page == kPageTouch) {
    if (kBtnClear.hit(x, y)) g_redraw = true;
    else if (kBtnCal.hit(x, y)) calibrate();
  } else if (g_page == kPagePanel && kBtnBright.hit(x, y)) {
    g_bright_idx = (g_bright_idx + 1) % static_cast<int>(sizeof kBrightSteps);
    g_lcd.setBrightness(kBrightSteps[g_bright_idx]);
    g_redraw = true;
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

void pollBootButton() {
  const bool down = digitalRead(kBootPin) == LOW;
  const uint32_t now = millis();
  if (down && !g_boot_down) {
    g_boot_since = now;
    g_boot_long_done = false;
  }
  if (down && !g_boot_long_done && now - g_boot_since >= 2000) {
    g_boot_long_done = true;
    calibrate();
  }
  if (!down && g_boot_down && !g_boot_long_done && now - g_boot_since >= 30) setPage(g_page + 1);
  g_boot_down = down;
}

void pollSerial() {
  while (Serial.available() > 0) {
    switch (Serial.read()) {
      case '1': setPage(kPageI2c); break;
      case '2': setPage(kPageTouch); break;
      case '3': setPage(kPagePanel); break;
      case 'r': setPage(kPageI2c); g_scan_now = true; break;
      case 'c': calibrate(); break;
      case 'x': clearCalibration(); break;
      default: break;
    }
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  const uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);
  pinMode(kBootPin, INPUT_PULLUP);

  g_lcd.detectPanel();
  Serial.printf("[tft] RDDID 0x%08lX, RDDST 0x%08lX → 판별 %s, 사용 %s\n",
                static_cast<unsigned long>(g_lcd.rddid()), static_cast<unsigned long>(g_lcd.rddst()),
                ui::panelName(g_lcd.detectedPanel()), ui::panelName(g_lcd.selectedPanel()));
  if (g_lcd.detectedPanel() == ui::PanelKind::Unknown)
    Serial.println("[tft] 판별 실패: SDO(MISO) → GPIO 8 배선 확인. 기본 ILI9341로 진행");
  g_lcd.init();
  g_lcd.setRotation(AQ_TFT_ROTATION);  // 세로 240×320, 기본 2 = 180° (케이스처럼 핀헤더가 위)
  Serial.printf("[tft] 회전 %d (거꾸로 보이면 -DAQ_TFT_ROTATION=%d)\n", AQ_TFT_ROTATION, AQ_TFT_ROTATION == 2 ? 0 : 2);
  g_lcd.fillScreen(kBg);
  g_lcd.setBrightness(kBrightSteps[0]);
  pinMode(PIN_TOUCH_IRQ, INPUT_PULLUP);  // PENIRQ 풀업이 없는 모듈 대비

  loadCalibration();
  Serial.println("[tfttest] 화면: 아래 탭 또는 BOOT 버튼. 시리얼: 1/2/3 화면, r 스캔, c 터치 보정, x 보정값 지움");
}

void loop() {
  pollSerial();
  pollBootButton();
  pollTouch();

  if (g_page == kPageI2c && (g_scan_now || millis() - g_last_scan_ms >= kScanEveryMs)) {
    g_scan_now = false;
    scanNow();
  }
  if (g_redraw) {
    g_redraw = false;
    switch (g_page) {
      case kPageI2c: drawI2c(false); break;
      case kPageTouch: drawTouchFrame(); drawTouchStatus(false, 0, 0, 0, 0); break;
      case kPagePanel: drawPanel(); break;
      default: break;
    }
    drawTabs();
  }
  delay(10);
}
