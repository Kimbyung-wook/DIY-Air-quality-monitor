// 메인 펌웨어: 센서(SensorHub) + 2.4" TFT·터치 UI + 설정 NVS + 그래프 기록(LittleFS) + 전압 ADC
// + Wi-Fi(설정 모드 AP)·mDNS·HTTP API·이벤트 푸시·허브 시각·OTA(AQ_HAS_OTA, 본 보드 NodeMCU-32S는 partitions_aq_4mb.csv로 있음 DEC-NET-07). 판단 로직은 lib/ (native 테스트), 여기는 연결만.
//
// 입력은 터치만. 화면이 꺼져 있으면 첫 터치는 화면만 켠다 (REQ-UI-28).
// 보드 BOOT 버튼(PIN_BOOT_BUTTON = GPIO 0)을 2초 누르면 터치 보정 (터치가 어긋나 메뉴를 못 쓸 때 복구용).
// 되돌리기 어려운 동작(FRC, 토큰 재생성, Wi-Fi 설정 모드)은 메뉴 2초 누름 또는 🔒 API 호출로만.
//
// 빌드 옵션 (platformio.ini build_flags, 보드 기능 플래그·기본값은 include/board.h):
//   AQ_DEMO_VALUES=1        응답 없는(Missing) 센서 자리에 예시 값을 화면에만 표시 (API·기록에는 안 들어감)
//   AQ_BRINGUP_ALWAYS_ON=1  저장된 설정과 상관없이 '화면 상시 켜기'로 시작
//   AQ_BACKLIGHT_PWM=0      백라이트 3.3V 고정 배선 (밝기 메뉴 숨김)
//   AQ_HAS_VSENSE=1         전압 분압기(PIN_ADC_5V·PIN_ADC_3V3_SENSOR, NodeMCU-32S GPIO 34·35)를 달았을 때
//
// 시리얼 명령 (115200, 줄 끝 Enter): "v5 4.98" / "v33 3.30" = 멀티미터 값으로 전압 보정, "hist-erase" = 그래프 기록 지움
#include <Arduino.h>
#include <WiFi.h>
#include <esp_random.h>
#include <esp_system.h>
#include <new>

#include "alert.h"
#include "board.h"
#include "config.h"
#include "display/lgfx_config.h"
#include "display/screens.h"
#include "graph_history.h"
#include "items.h"
#include "menu.h"
#include "net/net.h"
#include "net_logic.h"
#include "panel_id.h"
#include "pins.h"
#include "power/voltage.h"
#include "power_monitor.h"
#include "readings_bridge.h"
#include "sensors/arduino_sensors.h"
#include "snapshot.h"
#include "storage/storage.h"
#include "touch_gesture.h"
#include "ui_logic.h"

#ifndef AQ_DEMO_VALUES
#define AQ_DEMO_VALUES 0
#endif
#ifndef AQ_BRINGUP_ALWAYS_ON
#define AQ_BRINGUP_ALWAYS_ON 0
#endif
#ifndef AQ_FW_VERSION
#define AQ_FW_VERSION "0.2.0-dev"
#endif
#if !AQ_USE_TOUCH
#error "메인 펌웨어는 터치 입력이 필요: build_flags에 -DAQ_USE_TOUCH=1"
#endif

// FRC 기준값 범위: 메뉴(ui::kFrcRange, API도 이 값)와 SCD41 드라이버가 같아야 함
static_assert(ui::kFrcRange.min == sensors::Scd41Driver::kFrcMinPpm &&
                  ui::kFrcRange.max == sensors::Scd41Driver::kFrcMaxPpm,
              "FRC 범위가 메뉴와 드라이버에서 다름");

namespace {

constexpr uint32_t kRedrawMs = 1000;
constexpr uint32_t kPressedRedrawMs = 50;  // 누르는 중: 눌림 색·2초 진행 막대
constexpr uint32_t kTouchPollMs = 10;
constexpr uint32_t kBootHoldMs = 2000;

AqDisplay g_lcd;
lgfx::LGFX_Sprite g_canvas(&g_lcd);
bool g_canvas_ok = false;

sensors::SensorHub* g_hub = nullptr;

cfg::Config g_cfg;
cfg::SaveScheduler g_save;
storage::BootInfo g_boot;

touch::GestureDetector g_gesture;
uint32_t g_last_touch_poll_ms = 0;
bool g_swallow = false;  // 화면을 켜는 데 쓴 누름: 손을 뗄 때까지 메뉴에 넘기지 않음

ui::Menu g_menu;
ui::ScreenPower g_screen;
ui::LevelTracker g_levels;
hist::Recorder* g_rec = nullptr;
uint32_t g_last_sample_ms = 0;

power::Channel g_v5(power::kV5Channel), g_v33(power::kV33Channel);

screen::I2cView g_i2c;
screen::InfoView g_info;

ui::HubLink g_hub_link;  // 허브 연결 = 최근 폴링이 max(간격×2, 120초) 안 (DES-NET-07, DEC-NET-05)
bool g_frc_seen_running = false;

bool g_panel_awake = true;
bool g_dirty = true;
uint32_t g_last_draw_ms = 0;
uint32_t g_boot_down_ms = 0;
bool g_boot_down = false;
bool g_boot_wait_release = false;  // 터치 보정 뒤 BOOT를 뗄 때까지 무시 (loop를 막지 않음)

// --- 스냅샷 ------------------------------------------------------------------------

void fillDemo(ui::Snapshot& s) {
  // 응답 없는 센서 자리에만 (화면 배치 확인용)
  if (s.sensors[ui::kSen68] == ui::SensorState::Missing) {
    s.pm1 = 3.2f; s.pm25 = 5.1f; s.pm4 = 6.0f; s.pm10 = 6.8f;
    s.voc_index = 102; s.nox_index = 1; s.hcho_ppb = 12.5f;
    s.demo = true;
  }
  if (s.sensors[ui::kScd41] == ui::SensorState::Missing) { s.co2_ppm = 612; s.demo = true; }
  if (s.sensors[ui::kSht45] == ui::SensorState::Missing) { s.temp_c = 23.4f; s.rh = 42.3f; s.demo = true; }
  if (s.sensors[ui::kZe07] == ui::SensorState::Missing) { s.co_ppm = 0.4f; s.demo = true; }
}

// for_screen = true면 데모 값을 섞는다 (API·기록에는 false)
ui::Snapshot collect(uint32_t now, bool for_screen) {
  ui::Snapshot s;
  if (g_hub != nullptr) bridge::fillSnapshot(g_hub->readings(), &s);
  if (for_screen && AQ_DEMO_VALUES) fillDemo(s);
  s.v5 = g_v5.value();
  s.v5_min = g_v5.min();
  s.v5_max = g_v5.max();
  s.v3v3_sensor = g_v33.value();
  s.v3v3_min = g_v33.min();
  s.v3v3_max = g_v33.max();
  s.v5_pin_mv = g_v5.pinMv();
  s.v3v3_pin_mv = g_v33.pinMv();
  const netio::Status& ns = netio::status();
  s.wifi_connected = ns.connected;
  s.wifi_rssi = ns.rssi;
  snprintf(s.ip, sizeof s.ip, "%s", ns.ip);
  snprintf(s.ssid, sizeof s.ssid, "%s", ns.ssid);
  snprintf(s.mac, sizeof s.mac, "%s", ns.mac);
  s.ap_active = ns.ap_active;
  snprintf(s.ap_name, sizeof s.ap_name, "%s", ns.ap_name);
  s.ap_secret_visible = ns.ap_secret_visible;
  s.ap_secret_seconds = ns.ap_secret_seconds;
  // AP 비밀번호는 화면용만 (API 응답 스냅숏에는 넣지 않음)
  if (for_screen && ns.ap_secret_visible) snprintf(s.ap_pass, sizeof s.ap_pass, "%s", ns.ap_pass);
  s.ap_seconds_left = ns.ap_seconds_left;
  s.time_synced = ns.time_synced;
  s.epoch = ns.epoch;
  s.hub_online = g_hub_link.online(now);
  s.uptime_s = now / 1000;
  s.panel = ui::panelName(g_lcd.selectedPanel());
  s.fw_version = AQ_FW_VERSION;
  s.free_heap = ESP.getFreeHeap();
  s.free_psram = ESP.getFreePsram();
  return s;
}

// --- 설정 ------------------------------------------------------------------------------

void applySettings(const cfg::Config* old) {
  const ui::Settings& st = g_cfg.ui;
  ui::ScreenPolicy p = g_screen.policy();
  p.timeout_ms = static_cast<uint32_t>(st.screen_timeout_s) * 1000;
  p.always_on = st.always_on;
  g_screen.setPolicy(p);
  g_v5.setScale(g_cfg.v5_scale);
  g_v33.setScale(g_cfg.v33_scale);
  if (g_hub != nullptr) {
    if (old == nullptr || old->ui.altitude_m != st.altitude_m) g_hub->setAltitude(static_cast<uint16_t>(st.altitude_m));
    if (old == nullptr || old->sen68_temp_offset_c != g_cfg.sen68_temp_offset_c)
      g_hub->setSen68TempOffset(g_cfg.sen68_temp_offset_c);
    if (old == nullptr || old->fan_clean_days != g_cfg.fan_clean_days)
      g_hub->setFanCleanDays(static_cast<uint8_t>(g_cfg.fan_clean_days));
  }
}

void changeConfig(const cfg::Config& c, bool flush) {
  const cfg::Config old = g_cfg;
  g_cfg = c;
  g_menu.replaceSettings(g_cfg.ui);
  applySettings(&old);
  g_save.markDirty(millis());
  if (flush) g_save.requestFlush();
  g_dirty = true;
}

void saveIfDue(uint32_t now) {
  if (!g_save.due(now)) return;
  const bool ok = storage::saveConfig(g_cfg);
  Serial.printf("[cfg] NVS 저장 %s\n", ok ? "OK" : "실패");
  g_save.saved(now);  // 실패해도 다음 변경까지 다시 쓰지 않음 (플래시 보호)
}

void regenerateToken() {
  uint8_t rnd[16];
  esp_fill_random(rnd, sizeof rnd);
  cfg::Config c = g_cfg;
  net::makeToken(rnd, c.token);
  changeConfig(c, true);
  netio::tokenChanged();
  netio::closePairing();  // 열린 허브 연결 창은 옛 토큰 기준이라 닫음 (DEC-SEC-06)
  Serial.println("[api] 토큰 재생성 → 허브 연결([허브 연결] 2초)을 다시 하거나 Edge 드라이버 설정에 다시 입력");
}

// --- HTTP API 백엔드 ----------------------------------------------------------------------

class ApiBackend : public api::Backend {
 public:
  void snapshot(ui::Snapshot* s) override { *s = collect(millis(), false); }
  void info(api::InfoExtra* x) override {
    x->reset_reason = net::resetReasonKey(g_boot.reason);
    x->boot_count = g_boot.boot_count;
    x->brownout_count = g_boot.brownout_count;
    x->watchdog_count = g_boot.watchdog_count;
    static char mac[18];
    snprintf(mac, sizeof mac, "%s", WiFi.macAddress().c_str());
    x->mac = mac;
    x->device_id = netio::deviceId();
    x->hostname = netio::hostname();
    x->hub_registered = g_cfg.hub_host[0] != '\0';
    if (g_hub != nullptr) {
      const sensors::FrcResult& r = g_hub->frcResult();
      switch (r.status) {
        case sensors::FrcResult::Running: x->frc_status = "running"; break;
        case sensors::FrcResult::Done: x->frc_status = "done"; x->frc_correction_ppm = r.correction_ppm; break;
        case sensors::FrcResult::Failed: x->frc_status = "failed"; break;
        default: x->frc_status = "none"; break;
      }
      // 팬 세정 기록 (REQ-NET-09, DES-SEN-05)
      const sensors::FanCleanInfo f = g_hub->fanClean();
      x->fan_clean.last_epoch = f.last_epoch;
      x->fan_clean.since_s = f.since_s;
      x->fan_clean.days = f.days;
      x->fan_clean.running = f.running;
      // 센서 통신 통계 (REQ-SEN-16)
      // I2C 셋은 DriverStats, ZE07(UART)은 프레임 수만: ok = 정상 프레임, crc = 체크섬 오류 프레임
      const sensors::DriverStats* st[3] = {&g_hub->sen68().stats(), &g_hub->scd41().stats(),
                                           &g_hub->sht45().stats()};
      x->link[3].ok = g_hub->ze07().frames();
      x->link[3].crc = g_hub->ze07().badFrames();
      for (int i = 0; i < 3; ++i) {
        x->link[i].ok = st[i]->ok;
        x->link[i].nack = st[i]->nack;
        x->link[i].crc = st[i]->crc;
        x->link[i].timeout = st[i]->timeout;
        x->link[i].restarts = st[i]->restarts;
      }
      x->i2c_recoveries = g_hub->recoveries();
      x->ze07_frames = g_hub->ze07().frames();
      x->ze07_bad_frames = g_hub->ze07().badFrames();
    }
    x->tz_offset_min = g_cfg.tz_offset_min;
  }
  const cfg::Config& config() override { return g_cfg; }
  void applyConfig(const cfg::Config& c, bool flush) override { changeConfig(c, flush); }
  api::FrcStart runFrc(int ppm) override {
    if (g_hub == nullptr) return api::FrcStart::NotRunning;
    switch (g_hub->forceRecalibration(static_cast<uint16_t>(ppm), millis())) {
      case sensors::FrcRequest::Accepted:
        Serial.printf("[frc] API 요청 %d ppm 시작\n", ppm);
        return api::FrcStart::Accepted;
      case sensors::FrcRequest::TooSoon: return api::FrcStart::TooSoon;
      case sensors::FrcRequest::Busy: return api::FrcStart::Busy;
      case sensors::FrcRequest::BadValue: return api::FrcStart::BadValue;
      default: return api::FrcStart::NotRunning;
    }
  }
  bool onHubTime(uint32_t epoch) override {
    const bool set = netio::setClockFromHub(epoch);
    // 시계가 이미 맞아도 세정 기록 쪽에는 알림 (시각 전 세정의 일시를 거꾸로 채움, DES-SEN-05)
    if (g_hub != nullptr) g_hub->setClock(netio::epochNow(), millis());
    return set;
  }
  void onPaired(const char* ip) override {
    Serial.printf("[api] 허브 연결: %s 에 토큰을 건넴 (창 닫음)\n", ip);
    g_dirty = true;  // 토큰 화면에 "허브에 연결됨"
  }
  void onStatusPolled(const char* ip) override {
    if (g_cfg.hub_host[0] == '\0' || strcmp(ip, g_cfg.hub_host) == 0) g_hub_link.onPoll(millis());
  }
};

class NetHost : public netio::Host {
 public:
  cfg::Config& config() override { return g_cfg; }
  void saveConfigNow() override {
    g_save.markDirty(millis());
    g_save.requestFlush();
    saveIfDue(millis());
  }
};

ApiBackend g_api_backend;
NetHost g_net_host;

void onSensorState(sensors::Id id, sensors::State from, sensors::State to, void*) {
  Serial.printf("[sensor] %s: %d → %d\n", net::sensorKey(id), static_cast<int>(from), static_cast<int>(to));
  if (to == sensors::State::Error && from != sensors::State::Error)
    netio::push("sensor_error", net::sensorKey(id), millis() / 1000, millis());
  else if (from == sensors::State::Error && to == sensors::State::Ok)  // 복구도 알려 허브가 바로 다시 폴링
    netio::push("sensor_ok", net::sensorKey(id), millis() / 1000, millis());
  g_dirty = true;
}

// --- 터치 보정 -----------------------------------------------------------------------------

void loadTouchCalibration() {
  uint16_t cal[8];
  if (storage::loadTouchCal(cal)) {
    g_lcd.setTouchCalibrate(cal);
    Serial.print("[touch] NVS 보정값 사용:");
    for (uint16_t v : cal) Serial.printf(" %u", v);
    Serial.println();
  } else {
    Serial.println("[touch] 저장된 보정값 없음 → 메뉴 > 터치 보정 또는 BOOT 2초 (지금은 기본 범위)");
  }
}

void runTouchCalibration() {
  Serial.println("[touch] 4점 보정 시작");
  disableLoopWDT();  // calibrateTouch는 사용자가 누를 때까지 막음
  if (!g_panel_awake) {
    g_lcd.wakeup();
    g_panel_awake = true;
  }
  g_lcd.setBrightness(255);
  g_lcd.fillScreen(TFT_BLACK);
  g_lcd.setTextColor(TFT_WHITE);
  g_lcd.setFont(screen::fontLabel());
  g_lcd.setTextDatum(lgfx::middle_center);
  g_lcd.drawString("화살표 끝을 차례로 누르세요", screen::kWidth / 2, screen::kHeight / 2);
  uint16_t cal[8];
  g_lcd.calibrateTouch(cal, TFT_WHITE, TFT_BLACK, 20);
  storage::saveTouchCal(cal);
  enableLoopWDT();
  Serial.print("[touch] 보정값 저장:");
  for (uint16_t v : cal) Serial.printf(" %u", v);
  Serial.println();
  g_gesture = touch::GestureDetector();
  g_screen.onUserInput(millis());
  g_dirty = true;
}

// --- 메뉴 동작 -------------------------------------------------------------------------------

void runI2cScan() {
  g_i2c.driver = g_hub != nullptr;
  if (g_hub == nullptr) return;
  const sensors::I2cScanResult r = g_hub->scanI2c();
  g_i2c.done = true;
  g_i2c.recoveries = r.recoveries;
  for (int i = 0; i < 3; ++i) {
    g_i2c.dev[i].addr = r.expected[i].addr;
    g_i2c.dev[i].name = r.expected[i].name;
    g_i2c.dev[i].found = r.expected[i].found;
    snprintf(g_i2c.dev[i].id, sizeof g_i2c.dev[i].id, "%s", r.expected[i].id);
  }
  g_i2c.n_extra = 0;
  const int n = r.n_found < sensors::I2cScanResult::kMaxFound ? r.n_found : sensors::I2cScanResult::kMaxFound;
  for (int i = 0; i < n; ++i) {
    const uint8_t a = r.found[i];
    if (a == 0x44 || a == 0x62 || a == 0x6B) continue;
    if (g_i2c.n_extra < 8) g_i2c.extra[g_i2c.n_extra++] = a;
  }
  Serial.printf("[i2c] 스캔: 응답 %d개, 예상 밖 %d개\n", r.n_found, g_i2c.n_extra);
}

// 공장 초기화 (REQ-UI-37, DEC-UI-24): 기기 정보 [공장 초기화] 2초 누름에서만 옴
void factoryReset() {
  Serial.println("[reset] 공장 초기화 → 재부팅 후 Wi-Fi 설정 모드");
  g_lcd.fillScreen(TFT_BLACK);
  g_lcd.setTextColor(TFT_WHITE);
  g_lcd.setFont(screen::fontLabel());
  g_lcd.setTextDatum(lgfx::middle_center);
  g_lcd.drawString("공장 초기화 중...", screen::kWidth / 2, screen::kHeight / 2);
  storage::factoryReset(g_cfg.v5_scale, g_cfg.v33_scale);
  delay(300);
  ESP.restart();
}

void handleAction(const ui::Action& a) {
  const uint32_t now = millis();
  switch (a.type) {
    case ui::ActionType::SettingsChanged: {
      cfg::Config c = g_cfg;
      c.ui = g_menu.settings();
      changeConfig(c, false);
      break;
    }
    case ui::ActionType::RunFrc: {
      // 확인 화면 [실행] 2초 누름에서만 옴
      if (g_hub == nullptr) break;
      const sensors::FrcRequest r = g_hub->forceRecalibration(static_cast<uint16_t>(a.frc_ppm), now);
      Serial.printf("[frc] 메뉴 요청 %d ppm → %d (0 = 시작)\n", a.frc_ppm, static_cast<int>(r));
      break;
    }
    case ui::ActionType::RegenerateToken: regenerateToken(); break;
    case ui::ActionType::OpenPairing: netio::openPairing(now); break;
    case ui::ActionType::WifiSetupMode: netio::requestSetup(now); break;
    case ui::ActionType::WifiSetupStop: netio::stopSetup(); break;
    case ui::ActionType::WifiShowSecret: netio::showSecret(now); break;
    case ui::ActionType::WifiReconnect: netio::reconnect(now); break;
    case ui::ActionType::RunI2cScan: runI2cScan(); break;
    case ui::ActionType::RunTouchCal: runTouchCalibration(); break;
    case ui::ActionType::FactoryReset: factoryReset(); break;
    default: break;
  }
}

// --- 입력 ------------------------------------------------------------------------------------

// 터치 → 화면 켜짐, 화면이 켜져 있으면 메뉴로 (10ms마다)
void pollTouch(uint32_t now) {
  if (now - g_last_touch_poll_ms < kTouchPollMs) return;
  g_last_touch_poll_ms = now;

  int32_t x = 0, y = 0;
  const bool touched = g_lcd.getTouch(&x, &y) > 0;  // T_IRQ(PIN_TOUCH_IRQ)가 HIGH면 SPI를 읽지 않음
  const bool was_pressed = g_gesture.isPressed();
  const touch::Event ev = g_gesture.update(touched, x, y, now);
  const bool pressed = g_gesture.isPressed();

  if (pressed) {
    // 첫 누름에서 화면이 꺼져 있었으면 켜기만 (REQ-UI-28). 누르는 동안 유지 타이머 연장
    if (g_screen.onUserInput(now) && !was_pressed) g_swallow = true;
  }
  if (pressed != was_pressed) g_dirty = true;  // 눌림 색 표시·해제

  if (g_swallow) {
    if (!pressed) g_swallow = false;  // 뗄 때 나온 Tap도 버림
    return;
  }
  if (ev.type != touch::EventType::None) {
    handleAction(g_menu.onTouch(ev));
    g_dirty = true;
  }
}

// BOOT(PIN_BOOT_BUTTON) 2초 → 터치 보정. 보정이 끝난 뒤에도 버튼이 눌려 있으면 뗄 때까지 무시한다.
// 예전처럼 while로 기다리면 loop가 막혀 계속 누르고 있을 때 워치독(5초)이 재부팅시킴
void pollBootButton(uint32_t now) {
  const bool down = digitalRead(PIN_BOOT_BUTTON) == LOW;
  if (g_boot_wait_release) {
    if (!down) g_boot_wait_release = false;
    g_boot_down = false;
    return;
  }
  if (down && !g_boot_down) g_boot_down_ms = now;
  if (down && g_boot_down && now - g_boot_down_ms >= kBootHoldMs) {
    g_boot_down = false;
    runTouchCalibration();
    g_boot_wait_release = true;
    return;
  }
  g_boot_down = down;
}

void pollSerial() {
  static char line[32];
  static size_t n = 0;
  while (Serial.available() > 0) {
    const char ch = static_cast<char>(Serial.read());
    if (ch != '\n' && ch != '\r') {
      if (n + 1 < sizeof line) line[n++] = ch;
      continue;
    }
    line[n] = '\0';
    n = 0;
    float v = 0;
    if (sscanf(line, "v5 %f", &v) == 1 || sscanf(line, "v33 %f", &v) == 1) {
      const bool five = line[1] == '5';
      power::Channel& ch5 = five ? g_v5 : g_v33;
      if (ch5.calibrateTo(v)) {
        cfg::Config c = g_cfg;
        (five ? c.v5_scale : c.v33_scale) = ch5.scale();
        changeConfig(c, true);
        Serial.printf("[vsense] %s 보정 배율 %.4f\n", five ? "5V" : "3.3V", static_cast<double>(ch5.scale()));
      } else {
        Serial.println("[vsense] 보정 실패 (지금 값 없음 또는 20% 넘게 다름)");
      }
    } else if (strcmp(line, "hist-erase") == 0) {
      storage::historyErase();
      Serial.println("[hist] 기록 파일 지움 (재부팅하면 빈 그래프)");
    }
  }
}

// --- 주기 작업 ----------------------------------------------------------------------------------

void sampleHistory(uint32_t now) {
  if (now - g_last_sample_ms < 1000) return;
  g_last_sample_ms = now;
  const ui::Snapshot real = collect(now, false);
  float vals[ui::kItemCount];
  for (int i = 0; i < ui::kItemCount; ++i) vals[i] = ui::itemValue(real, i);
  if (g_rec != nullptr) {
    const uint8_t closed = g_rec->add(vals, now, netio::epochNow());
    if (closed & (1u << hist::k24h)) storage::historyAppend(hist::k24h, g_rec->lastRecord(hist::k24h));
    if (closed & (1u << hist::k30d)) storage::historyAppend(hist::k30d, g_rec->lastRecord(hist::k30d));
  }
  const ui::Snapshot shown = collect(now, true);
  for (int i = 0; i < ui::kItemCount; ++i) g_levels.update(i, ui::itemValue(shown, i), g_cfg.ui.thr[i]);

  // FRC 결과 기록 (메뉴·API 공통)
  if (g_hub != nullptr) {
    const sensors::FrcResult& r = g_hub->frcResult();
    if (r.status == sensors::FrcResult::Running) g_frc_seen_running = true;
    if (g_frc_seen_running && r.status != sensors::FrcResult::Running) {
      g_frc_seen_running = false;
      Serial.printf("[frc] 끝: %s, 보정량 %d ppm\n", r.status == sensors::FrcResult::Done ? "성공" : "실패",
                    r.correction_ppm);
    }
  }
}

// 팬 세정 기록 저장 (세정 직후, 일시를 거꾸로 채웠을 때, 가동 1시간마다. REQ-SEN-15)
void saveFanCleanIfDue() {
  sensors::FanCleanRecord r;
  if (g_hub == nullptr || !g_hub->takeFanCleanSave(&r)) return;
  if (!storage::saveFanClean(r.last_epoch, r.since_s, r.ever)) Serial.println("[fan] 세정 기록 NVS 저장 실패");
}

screen::TouchView touchView(uint32_t now) {
  screen::TouchView t;
  t.down = g_gesture.isPressed() && !g_gesture.moved() && !g_swallow;
  t.x = g_gesture.pressX();
  t.y = g_gesture.pressY();
  if (t.down && g_gesture.holdPending() && g_menu.isHoldButton(t.x, t.y))
    t.hold = static_cast<float>(g_gesture.heldMs(now)) / touch::kLongPressMs;
  return t;
}

void updateScreen(uint32_t now) {
  g_menu.setWifiSetupActive(netio::status().ap_active);
  // 허브 연결 창은 토큰 화면에서만 (화면이 꺼지면 메인으로 가므로 같이 닫힘, DEC-SEC-06)
  if (g_menu.page() != ui::Page::Token) netio::closePairing();
  // 취침 모드 (REQ-UI-38·39): 허브 시각을 알 때만. 취침 중에는 항상 켜기 무시, 밝기는 취침 밝기
  ui::SleepSchedule sched;
  sched.enabled = g_cfg.ui.sleep_enabled;
  sched.start_min = static_cast<uint16_t>(g_cfg.ui.sleep_start_min);
  sched.end_min = static_cast<uint16_t>(g_cfg.ui.sleep_end_min);
  sched.brightness_pct = static_cast<uint8_t>(g_cfg.ui.sleep_brightness_pct);
  const bool sleeping = ui::inSleepWindow(sched, netio::epochNow(), g_cfg.tz_offset_min);
  g_screen.update(now, sleeping);

  if (!g_screen.isOn()) {
    if (g_panel_awake) {
      g_menu.onScreenOff();
      g_lcd.setBrightness(0);
      g_lcd.sleep();
      g_panel_awake = false;
    }
    return;
  }
  if (!g_panel_awake) {
    g_lcd.wakeup();
    g_panel_awake = true;
    g_dirty = true;  // 켜지자마자 새로 그림
  }

  // 밝기: 메뉴 › 화면의 값, 취침 중이면 취침 밝기 (조도 센서 없음). 3.3V 고정 배선이면 아무 일 없음
  const int pct = ui::effectiveBrightnessPct(g_cfg.ui.brightness_pct, sched, sleeping);
  g_lcd.setBrightness(static_cast<uint8_t>(ui::brightnessToDuty(pct / 100.0f, 8)));

  const uint32_t interval = g_gesture.isPressed() ? kPressedRedrawMs : kRedrawMs;
  if (g_dirty || now - g_last_draw_ms >= interval) {
    g_dirty = false;
    g_last_draw_ms = now;
    const ui::Snapshot s = collect(now, true);
    g_info.reset_reason = net::resetReasonKey(g_boot.reason);
    g_info.boot_count = g_boot.boot_count;
    g_info.brownout_count = g_boot.brownout_count;
    g_info.tz_offset_min = g_cfg.tz_offset_min;
    if (g_hub != nullptr) {
      const sensors::FanCleanInfo f = g_hub->fanClean();
      g_info.fan_known = true;
      g_info.fan_ever = f.ever;
      g_info.fan_running = f.running;
      g_info.fan_since_s = f.since_s;
      g_info.fan_days = f.days;
    }
    if (g_canvas_ok && g_rec != nullptr) {
      screen::PageContext ctx{&s,     &g_menu, g_rec, &g_levels, g_cfg.token[0] ? g_cfg.token : nullptr,
                              &g_i2c, &g_info, touchView(now)};
      ctx.pair_seconds = netio::status().pair_seconds_left;
      ctx.pair_done = netio::status().pair_done;
      screen::drawPage(g_canvas, ctx);
      g_canvas.pushSprite(0, 0);
    }
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  pinMode(PIN_TOUCH_IRQ, INPUT_PULLUP);  // PENIRQ 풀업이 없는 모듈 대비
  pinMode(PIN_BOOT_BUTTON, INPUT_PULLUP);  // BOOT 버튼

  // 리셋 이유 (5V 강하로 재부팅되면 brownout) → NVS 횟수, /api/info
  g_boot = storage::recordBoot(static_cast<int>(esp_reset_reason()));

  g_lcd.detectPanel();
  g_lcd.init();
  g_lcd.setRotation(AQ_TFT_ROTATION);  // 세로 240×320, 기본 180° (lgfx_config.h). 터치도 같은 회전
  g_lcd.setBrightness(0);
  g_lcd.fillScreen(TFT_BLACK);
  loadTouchCalibration();

  // 전체 화면 버퍼로 화면 깜빡임 없이 한 번에 갱신. 16비트 색(240×320×2 = 150KB)은 PSRAM 있는 보드(옛 S3)만
  g_canvas.setPsram(true);
  g_canvas.setColorDepth(16);
  g_canvas_ok = g_canvas.createSprite(screen::kWidth, screen::kHeight) != nullptr;
  if (!g_canvas_ok) {
    // PSRAM 없는 본 보드(NodeMCU-32S, DEC-HW-14): 내부 RAM에 150KB 연속 블록이 없음 → 8비트 색(77KB)으로
    g_canvas.setPsram(false);
    g_canvas.setColorDepth(8);
    g_canvas_ok = g_canvas.createSprite(screen::kWidth, screen::kHeight) != nullptr;
    Serial.printf("[tft] PSRAM 화면 버퍼 실패 → 8비트 버퍼 %s\n", g_canvas_ok ? "사용" : "도 실패 (화면 안 그림)");
  }

  delay(300);
  Serial.printf("[aqmon] %s, 리셋 %s (%lu번째 부팅, 저전압 %lu, 워치독 %lu)\n", AQ_FW_VERSION,
                net::resetReasonKey(g_boot.reason), static_cast<unsigned long>(g_boot.boot_count),
                static_cast<unsigned long>(g_boot.brownout_count), static_cast<unsigned long>(g_boot.watchdog_count));
  Serial.printf("[tft] RDDID 0x%08lX, RDDST 0x%08lX → 판별 %s, 사용 %s, 회전 %d\n",
                static_cast<unsigned long>(g_lcd.rddid()), static_cast<unsigned long>(g_lcd.rddst()),
                ui::panelName(g_lcd.detectedPanel()), ui::panelName(g_lcd.selectedPanel()), AQ_TFT_ROTATION);

  // 설정 (NVS)
  const bool loaded = storage::loadConfig(&g_cfg);
  Serial.printf("[cfg] NVS 설정 %s\n", loaded ? "읽음" : "없음 → 기본값");
  if (AQ_BRINGUP_ALWAYS_ON) g_cfg.ui.always_on = true;
  g_menu = ui::Menu(g_cfg.ui);
  g_menu.setScrollContentHeight(screen::sensorsContentHeight());
  g_menu.setBrightnessAdjustable(AQ_BACKLIGHT_PWM != 0);

  // 그래프 기록 (sizeof(hist::Recorder) 27,912B = uint16 양자화, 예전 float 54,856B. PSRAM 있으면 PSRAM, 없으면 내부 RAM) + LittleFS에서 24시간·30일 복원
  void* mem = ps_malloc(sizeof(hist::Recorder));
  if (mem == nullptr) mem = malloc(sizeof(hist::Recorder));
  if (mem != nullptr) g_rec = new (mem) hist::Recorder();
  if (storage::historyBegin() && g_rec != nullptr) storage::historyRestore(*g_rec);

  // 센서 (드라이버 세션 lib/sensors). 고도·온도 오프셋은 NVS 값
  sensors::HubConfig hc;
  hc.altitude_m = static_cast<uint16_t>(g_cfg.ui.altitude_m);
  hc.sen68_temp_offset_c = g_cfg.sen68_temp_offset_c;
  hc.fan_clean_days = static_cast<uint8_t>(g_cfg.fan_clean_days);
  storage::loadFanClean(&hc.fan_clean.last_epoch, &hc.fan_clean.since_s, &hc.fan_clean.ever);
  g_hub = &sensors::setupSensors(hc);
  g_hub->setStateListener(onSensorState, nullptr);

  vsense::begin();
  applySettings(nullptr);
  netio::begin(&g_net_host, &g_api_backend, AQ_FW_VERSION);

  g_screen.onUserInput(millis());  // 부팅 직후 유지 시간 동안 화면을 켜 둠
  enableLoopWDT();                 // loop가 5초 넘게 막히면 재부팅 (리셋 이유 task_wdt로 기록)
}

void loop() {
  const uint32_t now = millis();
  g_hub->poll(now);
  vsense::poll(now, g_v5, g_v33);
  netio::loop(now);
  pollTouch(now);
  pollBootButton(now);
  pollSerial();
  sampleHistory(now);
  saveIfDue(now);
  saveFanCleanIfDue();
  updateScreen(now);
  delay(2);
}
