// 메인 펌웨어: 센서(SensorHub) + 2.4" TFT·터치 UI + 설정 NVS + 그래프 기록(LittleFS) + 전압 ADC
// + Wi-Fi(설정 모드 AP)·mDNS·HTTP API·이벤트 푸시·허브 시각·OTA(AQ_HAS_OTA, 본 보드 NodeMCU-32S는 partitions_aq_4mb.csv로 있음 DEC-NET-07). 판단 로직은 lib/ (native 테스트), 여기는 연결만.
// 설정 주인·API 백엔드·네트워크 Host는 src/app/ (settings_ctl, api_backend, net_host).
//
// 입력은 터치만. 화면이 꺼져 있으면 첫 터치는 화면만 켠다 (REQ-UI-28).
// 보드 BOOT 버튼(PIN_BOOT_BUTTON = GPIO 0)을 2초 누르면 터치 보정 (터치가 어긋나 메뉴를 못 쓸 때 복구용).
// 되돌리기 어려운 동작(FRC, 토큰 재생성, Wi-Fi 설정 모드)은 메뉴 2초 누름 또는 🔒 API 호출로만.
//
// 빌드 옵션 (platformio.ini build_flags, 보드 기능 플래그·기본값은 include/board.h):
//   AQ_DEMO_VALUES=1        응답 없는(Missing) 센서 자리에 예시 값을 화면에만 표시 (API·기록에는 안 들어감)
//   AQ_BRINGUP_ALWAYS_ON=1  저장된 설정과 상관없이 '화면 상시 켜기'로 시작
//   AQ_BACKLIGHT_PWM=0      백라이트 3.3V 고정 배선 (밝기 메뉴 숨김)
//   AQ_HAS_VSENSE=0         전압 핀(PIN_ADC_5V·PIN_ADC_3V3_SENSOR, NodeMCU-32S GPIO 34·35)을 읽지 않음. 기본 1 = 늘 읽고,
//                           분압기가 없으면 개발자 메뉴 › 센서 값 무시로 가림 (기본 무시, 사용자 2026-12-27)
//
// 시리얼 명령 (115200, 줄 끝 Enter): "v5 4.98" / "v33 3.30" = 멀티미터 값으로 전압 보정, "hist-erase" = 그래프 기록 지움,
//   "tft auto" = 화면 칩·색 반전 설정을 자동으로 (저장 뒤 재부팅, 화면이 안 보일 때)
#include "st/st_direct.h"  // exp/st-sdk24: AQ_ST_SDK 빌드에서만 내용 있음
#include <Arduino.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <soc/soc_memory_layout.h>  // esp_ptr_executable (그래프 점 버퍼가 IRAM에 잡혔는지)
#include <new>

#include "alert.h"
#include "backlight_ramp.h"
#include "app/clock_drift_ctl.h"
#include "app/ota_guard_ctl.h"
#include "app/api_backend.h"
#include "app/evlog_ctl.h"
#include "app/remote_ctl.h"
#include "app/st_mode_glue.h"
#include "app/st_mode_ctl.h"   // SmartThings 연결 방식 (사용자 2026-12-28)
#include "app/st_port_glue.h"  // exp/st24-port: AQ_ST_PORT 빌드에서만 내용 있음
#include "app/net_host.h"
#include "app/settings_ctl.h"
#include "app/tft_ctl.h"
#include "app/uncorrected.h"
#include "board.h"
#include "config.h"
#include "config_offsets.h"
#include "config_tuning.h"
#include "remote_view_bridge.h"
#include "display/lgfx_config.h"
#include "display/ota_box.h"
#include "display/screens.h"
#include "graph_history.h"
#include "offset_bridge.h"
#include "offset_view.h"
#include "minmax_window.h"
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
#include "temp_select.h"
#include "touch_gesture.h"
#include "ui_logic.h"

#ifndef AQ_DEMO_VALUES
#define AQ_DEMO_VALUES 0
#endif
#ifndef AQ_BRINGUP_ALWAYS_ON
#define AQ_BRINGUP_ALWAYS_ON 0
#endif
// 펌웨어 버전 (사용자 2026-12-25): 번호는 firmware/VERSION 한 곳, 빌드 때 tools/pio_fw_version.py가 fw_version.h를 만듦
// (개발 0.4.1-2b97, 커밋 안 된 변경 있으면 끝에 +, 배포 0.4.1). 스크립트 없이 빌드하면 아래 값
#if defined(__has_include)
#if __has_include("fw_version.h")
#include "fw_version.h"
#endif
#endif
#ifndef AQ_FW_VERSION
#define AQ_FW_VERSION "?-????"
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
constexpr uint32_t kSnapshotMs = 1000;  // 스냅샷을 새로 만드는 주기 (기록 표본·화면 갱신과 같은 1초, D7)

AqDisplay g_lcd;
lgfx::LGFX_Sprite g_canvas(&g_lcd);
bool g_canvas_ok = false;
// OTA 되돌림 안내 (사용자 2026-12-28): 되돌아온 뒤 첫 부팅에 한 번, 누르면 닫힘. nullptr = 없음
const char* g_revert_notice = nullptr;

// 센서 허브: setup()이 맨 먼저 만든다 (sensors::setupSensors의 정적 객체, 다시 바뀌지 않음).
// loop·API·화면 그리기는 모두 setup 뒤에만 돌므로 hub()는 항상 유효 → null 검사 없음
sensors::SensorHub* g_hub_ptr = nullptr;
sensors::SensorHub& hub() { return *g_hub_ptr; }

void onConfigChanged(const cfg::Config& c, const cfg::Config* old);
app::SettingsCtl g_settings(onConfigChanged);  // 설정의 유일한 주인 (src/app/settings_ctl.h)
storage::BootInfo g_boot;

touch::GestureDetector g_gesture;
uint32_t g_last_touch_poll_ms = 0;
bool g_swallow = false;  // 화면을 켜는 데 쓴 누름: 손을 뗄 때까지 메뉴에 넘기지 않음

ui::Menu g_menu;
ui::ScreenPower g_screen;
ui::LevelTracker g_levels;
hist::Recorder* g_rec = nullptr;

// 그래프 점 버퍼 할당 (0.3.2, OTA 실패 원인): ESP32(클래식)는 IRAM 남는 곳이 32비트 접근 전용 힙으로 잡힘.
// ESP.getFreeHeap()(MALLOC_CAP_INTERNAL)은 이 IRAM까지 세므로 여유가 커 보이지만 malloc(8비트)은 못 씀.
// 0.3.1은 점 버퍼 80KB가 일반 RAM에 있어 8비트 힙이 모자라 Updater 4KB malloc·lwIP 송신이 실패함
// → 점 버퍼(Tier는 uint32 읽기·쓰기만)를 MALLOC_CAP_32BIT로 잡아 IRAM 먼저, 없으면 일반 RAM
size_t g_tier_iram_bytes = 0, g_tier_dram_bytes = 0, g_tier_fail = 0;
void* tierAllocIramFirst(size_t bytes) {
  void* p = heap_caps_malloc(bytes, MALLOC_CAP_32BIT);
  if (p == nullptr) p = heap_caps_malloc(bytes, MALLOC_CAP_8BIT);
  if (p == nullptr) {
    ++g_tier_fail;
  } else if (esp_ptr_executable(p)) {  // IRAM 주소
    g_tier_iram_bytes += bytes;
  } else {
    g_tier_dram_bytes += bytes;
  }
  return p;
}
uint32_t g_last_sample_ms = 0;

power::Channel g_v5(power::kV5Channel), g_v33(power::kV33Channel);
power::VoltageHistory g_volts;  // 전압 그래프 (약 4.1KB, RAM만). 무시 설정과 상관없이 모음
power::VoltageRaw g_volt_raw;   // 0.1초 표본 최근 65초 (약 3.9KB, RAM만), GET /api/voltage?raw=N

screen::I2cView g_i2c;
screen::InfoView g_info;

app::EvlogCtl g_evlog;  // 점검 기록 (src/app/evlog_ctl.h, 사용자 2026-12-26)
ui::HubLink g_hub_link;  // 허브 연결 = 최근 폴링이 max(간격×2, 120초) 안 (DES-NET-07, DEC-NET-05)
bool g_frc_seen_running = false;

bool g_panel_awake = true;
ui::BacklightRamp g_ramp;  // 켤 때 새 화면을 보낸 뒤 백라이트 (번쩍임 없게, 사용자 2026-12-25)
int g_backlight = -1;  // 마지막으로 보낸 백라이트 값 (-1 = 아직 없음). 같은 값이면 다시 보내지 않음 (D7)
bool g_dirty = true;
uint32_t g_last_draw_ms = 0;
// OTA 실패 상자 (B10, 0.3.4): onError에서 그린 "업데이트 실패"를 이만큼 둔 뒤 원래 화면으로 (updateScreen이 기다림)
constexpr uint32_t kOtaFailHoldMs = 1500;
bool g_ota_fail_hold = false;
bool g_ota_running = false;  // OTA 받는 중 (Start ~ Done/Failed): 메뉴 재부팅을 막음
uint32_t g_ota_fail_ms = 0;
uint32_t g_boot_down_ms = 0;
bool g_boot_down = false;
bool g_boot_wait_release = false;  // 터치 보정 뒤 BOOT를 뗄 때까지 무시 (loop를 막지 않음)

// --- 스냅샷 ------------------------------------------------------------------------

void fillDemo(ui::Snapshot& s) {
  // 응답 없는 센서 자리에만 (화면 배치 확인용)
  if (s.sensors[ui::kSen68] == ui::SensorState::Missing && !s.sensorIgnored(ui::kSen68)) {
    s.pm1 = 3.2f; s.pm25 = 5.1f; s.pm4 = 6.0f; s.pm10 = 6.8f;
    s.voc_index = 102; s.nox_index = 1; s.hcho_ppb = 12.5f;
    s.demo = true;
  }
  if (s.sensors[ui::kScd41] == ui::SensorState::Missing && !s.sensorIgnored(ui::kScd41)) { s.co2_ppm = 612; s.demo = true; }
  // 온습도는 대표 값이 없을 때만 (SHT45가 없어도 SEN68·SCD41 대체 값이 있으면 그것을 보임, REQ-SEN-03)
  if (s.temp_source == ui::TempSource::None && !s.sensorIgnored(ui::kSht45)) { s.temp_c = 23.4f; s.rh = 42.3f; s.demo = true; }
  if (s.sensors[ui::kZe07] == ui::SensorState::Missing && !s.sensorIgnored(ui::kZe07)) { s.co_ppm = 0.4f; s.demo = true; }
}

sysstat::MinMaxWindow g_heap24;  // 여유 힙 최근 24시간 최소·최대 (B9 0.3.1, collect에서 표본)

bridge::Uncorrected g_uncorrected;  // 보정 전 값 (app::uncorrected, collect가 채움)

}  // namespace

const bridge::Uncorrected& app::uncorrected() { return g_uncorrected; }

namespace {

// 실제 값 스냅샷 (데모 값·AP 비밀번호 없음 = API·기록용). 만드는 곳은 refreshSnapshot 하나뿐
ui::Snapshot collect(uint32_t now) {
  ui::Snapshot s;
  const uint8_t ignore = g_settings.config().ui.ignore_mask;
  // 보정 오프셋은 여기 한 곳 (0.4.2): 이 스냅샷을 화면·API·그래프·허브·경고가 같이 씀. 드라이버 값은 보정 전 그대로
  sensors::Readings r = hub().readings();
  bridge::applyOffsets(&r, bridge::offsetsOf(g_settings.config()), &g_uncorrected);
  g_uncorrected.v5 = g_v5.rawValue();
  g_uncorrected.v3v3_sensor = g_v33.rawValue();
  bridge::fillSnapshot(r, &s, g_settings.config().ui.temp_source_mode, ignore);  // 온습도 출처 (REQ-SEN-03)
  bridge::applyWarmup(r, &s, now);  // 예열 중 값은 NAN + 남은 시간 (REQ-SEN-17)
  bridge::applyVocMean(r, &s, now);  // 센서 값 화면 VOC 원시값 이동평균 (사용자 2026-12-25)
  s.v5 = g_v5.value();
  s.v5_min = g_v5.min();
  s.v5_max = g_v5.max();
  s.v3v3_sensor = g_v33.value();
  s.v3v3_min = g_v33.min();
  s.v3v3_max = g_v33.max();
  s.v5_pin_mv = g_v5.pinMv();
  s.v3v3_pin_mv = g_v33.pinMv();
  bridge::applyIgnore(ignore, &s);  // 센서 값 무시: 측정값을 모두 채운 뒤 (화면·기록·경고·API가 이 스냅샷만 봄)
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
  s.ap_seconds_left = ns.ap_seconds_left;
  s.time_synced = ns.time_synced;
  s.time_estimated = ns.time_estimated;
  s.epoch = ns.epoch;
  s.time_from_hub = ns.epoch != 0 && netio::clockSource() == net::ClockSource::Hub;  // 시각 설정 화면 안내
  g_evlog.fill(&s, now);  // 점검 기록 log_*
  // 허브 연결 끔(B11)이면 오프라인 (허브 요청은 API가 거부하지만 마지막 폴링 뒤 120초 동안 online으로 남지 않게)
  s.hub_online = cfg::hubActive(g_settings.config()) && g_hub_link.online(now);
  s.uptime_s = now / 1000;
  s.panel = ui::panelName(g_lcd.selectedPanel());
  s.fw_version = AQ_FW_VERSION;
  // 여유 RAM = 8비트 힙 (0.3.2): malloc·Wi-Fi·lwIP·OTA가 쓰는 내부 RAM. ESP.getFreeHeap()(MALLOC_CAP_INTERNAL)은
  // IRAM 32비트 전용 힙까지 세서 실제 여유보다 큼 (0.3.1 OTA 실패 때 free_heap 49KB인데 4KB malloc 실패)
  s.free_heap = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  s.heap_total = heap_caps_get_total_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  // 여유 힙 24시간 최소·최대 (B9 0.3.1): 스냅샷마다(1초) 표본 → 1시간 칸 24개
  g_heap24.add(s.free_heap, now);
  s.free_heap_min_24h = g_heap24.min();
  s.free_heap_max_24h = g_heap24.max();
  s.free_psram = ESP.getFreePsram();
  return s;
}

// 스냅샷은 1초에 한 번만 만들어 기록·경고 단계·화면·API가 같이 쓴다 (D7).
// force = 바로 새로 (기록 표본, 누르는 중이 아닐 때 상태가 바뀌어 다시 그릴 때)
ui::Snapshot g_snap;
uint32_t g_snap_ms = 0;
bool g_snap_valid = false;

const ui::Snapshot& refreshSnapshot(uint32_t now, bool force) {
  if (force || !g_snap_valid || now - g_snap_ms >= kSnapshotMs) {
    g_snap = collect(now);
    g_snap_ms = now;
    g_snap_valid = true;
    g_menu.setDeviceStatus(g_snap, g_settings.config().tz_offset_min);  // 시각·점검 기록 메뉴 상태
  }
  return g_snap;
}

// 화면용 = 실제 값 + 데모 값(응답 없는 센서 자리, AQ_DEMO_VALUES) + 설정 모드 AP 비밀번호 (화면에만, API에는 안 나감)
void screenSnapshot(const ui::Snapshot& real, ui::Snapshot* out) {
  *out = real;
  if (AQ_DEMO_VALUES) fillDemo(*out);
  const netio::Status& ns = netio::status();
  if (ns.ap_secret_visible) snprintf(out->ap_pass, sizeof out->ap_pass, "%s", ns.ap_pass);
}

// 백라이트: 값이 바뀔 때만 보냄 (D7, 화면을 그릴 때마다 PWM을 다시 쓰지 않음)
void setBacklight(uint8_t v) {
  if (g_backlight == v) return;
  g_lcd.setBrightness(v);
  g_backlight = v;
}

// 루프가 막히는 경로(OTA 콜백·터치 보정)에서 화면 켜기: 깨움 → draw로 그림 → 패널 안정(120ms) → 백라이트.
// 이미 켜져 있으면 그리기만. 평소 화면은 updateScreen이 g_ramp로 같은 순서를 막지 않고 함
template <typename Draw>
void wakeAndShowBlocking(Draw draw) {
  const bool was_off = !g_panel_awake;
  if (was_off) {
    setBacklight(0);
    g_lcd.wakeup();
    g_panel_awake = true;
  }
  draw();
  if (was_off) delay(ui::BacklightRamp::kSettleMs);
  setBacklight(255);
  g_ramp.panelWoken();
  g_ramp.framePushed(0);
  g_ramp.settle(ui::BacklightRamp::kSettleMs + ui::BacklightRamp::kFadeMs);  // 바로 다 켜진 것으로
}

// --- 설정 ------------------------------------------------------------------------------

// 화면 돌리기 (사용자 2026-12-29): 재부팅 없이 바로. LCD에 바로 그리는 곳(값 갱신 점·OTA 상자·재부팅 안내)과 터치 좌표도 같이 돌아감.
// 화면에 남은 옛 그림은 onConfigChanged의 g_dirty로 다시 그림. 누르고 있던 손가락은 좌표 기준이 바뀌므로 뗄 때까지 무시
void applyScreenFlip(bool flip) {
  const uint8_t rot = ui::screenRotation(AQ_TFT_ROTATION, flip);
  if (g_lcd.getRotation() == rot) return;
  g_lcd.setRotation(rot);
  g_gesture.ignoreUntilRelease(millis());
  Serial.printf("[tft] 화면 돌리기 %s (회전 %u)\n", flip ? "켬" : "끔", rot);
}

// 설정이 바뀌면 (SettingsCtl이 부름): 메뉴 사본·화면 정책·전압 배율·센서, 화면 다시 그리기
void onConfigChanged(const cfg::Config& c, const cfg::Config* old) {
  const ui::Settings& st = c.ui;
  g_menu.replaceSettings(st);
  g_menu.replaceOffsets(cfg::offsetsOf(c));
  g_menu.replaceTuning(cfg::tuningOf(c));
  g_menu.replacePanel(cfg::panelOf(c));
  g_menu.replaceRemoteAllowed(cfg::remoteAllowed(c), c.remote_mode != cfg::kRemoteUnset);
  ui::ScreenPolicy p = g_screen.policy();
  p.timeout_ms = static_cast<uint32_t>(st.screen_timeout_s) * 1000;
  p.always_on = st.always_on;
  g_screen.setPolicy(p);
  if (old != nullptr) applyScreenFlip(st.screen_flip);  // 부팅 때는 화면을 켠 뒤 setup이
  g_v5.setOffsetMv(c.v5_offset_mv);  // 전압 보정 오프셋 (0.4.2, 옛 배율은 load에서 옮김)
  g_v33.setOffsetMv(c.v33_offset_mv);
  // 측정 설정 (0.4.2): 전압 경고 기준 (화면·그래프 선·메인 상태 점이 power::v5Low 등으로 씀), 표본 간격
  power::setLimits(c.v5_low_mv, c.v33_low_mv, c.v33_high_mv);
  vsense::setSampleMs(static_cast<uint32_t>(c.volt_sample_ms), millis(), g_v5, g_v33, g_volt_raw);
  if (old != nullptr) {  // 전압 무시를 풀면 최저·최고를 그때부터 다시
    const uint8_t used_now = old->ui.ignore_mask & ~st.ignore_mask;
    if (used_now & ui::kIgnoreV5) g_v5.resetMinMax();
    if (used_now & ui::kIgnoreV33) g_v33.resetMinMax();
  }
  if (old == nullptr || old->ui.altitude_m != st.altitude_m) hub().setAltitude(static_cast<uint16_t>(st.altitude_m));
  if (old == nullptr || old->sen68_temp_offset_c != c.sen68_temp_offset_c)
    hub().setSen68TempOffset(c.sen68_temp_offset_c);
  if (old == nullptr || old->ui.fan_clean_days != c.ui.fan_clean_days)
    hub().setFanCleanDays(static_cast<uint8_t>(c.ui.fan_clean_days));  // 0 = 자동 청소 끔
  // SCD41 간격·ASC: 같은 값이면 아무 일 없음 (바뀔 때만 측정을 멈추고 다시 시작)
  if (old == nullptr || old->ui.scd41_fast != st.scd41_fast) hub().setScd41Fast(st.scd41_fast);
  if (old == nullptr || old->ui.scd41_asc != st.scd41_asc) hub().setScd41Asc(st.scd41_asc);
  // 측정 설정 (0.4.2): 같은 값이면 아무 일 없음. 바꾸면 바로 (SHT45 다음 측정, 다음 I2C 점검이 새 간격 안에)
  const uint32_t now_ms = millis();
  hub().setSht45PeriodMs(static_cast<uint32_t>(c.sht45_period_s) * 1000, now_ms);
  hub().setI2cPatrol(static_cast<uint32_t>(c.i2c_patrol_s) * 1000, static_cast<uint32_t>(c.i2c_patrol_fast_ms), now_ms);
  hub().setScd41Recover(c.scd41_recover);
  // I2C 속도 (메뉴 I2C 상태/설정, 사용자 2026-12-26): loop 안이라 진행 중인 전송 없음 → 바로 Wire.setClock.
  // 버스 복구·선 점검 뒤 Wire를 다시 열 때도 이 값 (WireBus::hz)
  const uint32_t hz = sensors::i2cHzFor(st.i2c_khz), was = sensors::i2cHz();
  if (hz != was) {
    sensors::setI2cHz(hz);
    g_evlog.noteI2cSpeed(was / 1000, hz / 1000, millis());
    Serial.printf("[i2c] 속도 %lu → %lu kHz\n", static_cast<unsigned long>(was / 1000), static_cast<unsigned long>(hz / 1000));
  }
  g_dirty = true;
}

void regenerateToken() {
  g_settings.regenerateToken();
  netio::tokenChanged();
  netio::closePairing();  // 열린 허브 연결 창은 옛 토큰 기준이라 닫음 (DEC-SEC-06)
  Serial.println("[api] 토큰 재생성 → 허브 연결([허브 연결] 2초)을 다시 하거나 Edge 드라이버 설정에 다시 입력");
}

// --- HTTP API·네트워크 (src/app/api_backend·net_host) ------------------------------------------

ui::Snapshot collectForApi(uint32_t now) { return refreshSnapshot(now, false); }  // 1초 안이면 같은 스냅샷
void markDirty() { g_dirty = true; }

app::NetHost g_net_host(g_settings);

// OTA 안내 상자 (B10, 0.3.4): OTA 동안 loop가 막히므로 net의 OTA 콜백 안에서 g_lcd에 바로 그림 (screen::drawOtaBox).
// 인증 실패(틀린 토큰)는 net이 알리지 않음 (화면 안 깜빡이게)
void saveClockNow();  // 마지막 시각 저장 (아래 pollClockSave 옆)

void onOtaEvent(netio::OtaEvent ev, int percent, int error) {
  switch (ev) {
    case netio::OtaEvent::Start:
      // 화면이 꺼져 있으면 깨움 (상자를 그린 뒤 백라이트). 꺼짐 시간은 평소 규칙대로 (마지막 입력 기준)
      g_ota_fail_hold = false;
      g_ota_running = true;
      app::otaGuardConfirm();  // 이전 칸을 덮어쓰기 시작함 → 되돌릴 곳이 없으므로 지금 펌웨어를 확정
      g_evlog.flush(millis());  // 끝나면 바로 재부팅 → 모아 둔 줄을 먼저 씀
      wakeAndShowBlocking([] { screen::drawOtaBox(g_lcd, screen::OtaPhase::Start, 0); });
      break;
    case netio::OtaEvent::Progress:
      screen::drawOtaBox(g_lcd, screen::OtaPhase::Progress, percent);  // 10% 거르기는 함수 안
      break;
    case netio::OtaEvent::Done:
      saveClockNow();  // 재부팅 직전 마지막 시각
      screen::drawOtaBox(g_lcd, screen::OtaPhase::Done, 100);  // 곧 재부팅
      break;
    case netio::OtaEvent::Failed:
      // Update.begin 실패는 Start 없이 옴 → 화면이 꺼져 있었으면 여기서 깨움
      g_ota_running = false;
      wakeAndShowBlocking([error] { screen::drawOtaBox(g_lcd, screen::OtaPhase::Failed, 0, error); });  // "오류 3 · 수신" (ota_error_t)
      g_ota_fail_hold = true;  // 1.5초 뒤 updateScreen이 원래 화면을 다시 그림
      g_ota_fail_ms = millis();
      break;
  }
}

void onSensorState(sensors::Id id, sensors::State from, sensors::State to, void*) {
  Serial.printf("[sensor] %s: %d → %d\n", net::sensorKey(id), static_cast<int>(from), static_cast<int>(to));
  if ((g_settings.config().ui.ignore_mask >> id) & 1u) {
    // 값을 무시한 센서: 허브에 오류·복구를 안 알림 (앱에 고장으로 보이지 않게). 점검 기록은 그대로 남음
  } else if (to == sensors::State::Error && from != sensors::State::Error)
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
  wakeAndShowBlocking([] {
    g_lcd.fillScreen(TFT_BLACK);
    g_lcd.setTextColor(TFT_WHITE);
    g_lcd.setFont(screen::fontLabel());
    g_lcd.setTextDatum(lgfx::middle_center);
    g_lcd.drawString("화살표 끝을 차례로 누르세요", screen::kWidth / 2, screen::kHeight / 2);
  });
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

// I2C 선 점검 (스캔 직전): Wire를 잠깐 놓고 내부 풀업·풀다운으로 SDA·SCL을 읽은 뒤 Wire를 다시 시작.
// 루프 안(센서 전송 사이)에서만 불려 진행 중인 전송은 없음. 외부 풀업(센서 보드)이 있으면 선은 HIGH 그대로
sensors::LineState probeI2cLine(int pin) {
  pinMode(pin, INPUT_PULLUP);
  delay(2);
  const bool up = digitalRead(pin) == HIGH;
  pinMode(pin, INPUT_PULLDOWN);
  delay(2);
  const bool down = digitalRead(pin) == HIGH;
  pinMode(pin, INPUT);
  return sensors::classifyLine(up, down);
}

void checkI2cLines() {
  Wire.end();
  g_i2c.sda = probeI2cLine(PIN_I2C_SDA);
  g_i2c.scl = probeI2cLine(PIN_I2C_SCL);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, sensors::i2cHz());  // 메뉴에서 고른 속도 그대로
  static const char* kWord[] = {"?", "정상(외부 풀업)", "떠 있음(연결 없음)", "GND로 붙음"};
  Serial.printf("[i2c] 선: SDA %s, SCL %s\n", kWord[static_cast<int>(g_i2c.sda)], kWord[static_cast<int>(g_i2c.scl)]);
}

void runI2cScan() {
  g_i2c.driver = true;
  checkI2cLines();
  const sensors::I2cScanResult r = hub().scanI2c();
  g_i2c.done = true;
  g_i2c.recoveries = r.recoveries;
  ++g_i2c.scans;  // 화면 "n번째 스캔 · 방금" (눌렀는데 결과가 같아도 다시 했는지 보이게)
  g_i2c.scan_ms = millis();
  static_assert(static_cast<int>(sizeof g_i2c.dev / sizeof g_i2c.dev[0]) == sensors::kExpectedI2cCount, "I2C 화면 칸 = 예상 장치 수");
  for (int i = 0; i < sensors::kExpectedI2cCount; ++i) {
    g_i2c.dev[i].addr = r.expected[i].addr;
    g_i2c.dev[i].name = r.expected[i].name;
    g_i2c.dev[i].found = r.expected[i].found;
    snprintf(g_i2c.dev[i].model, sizeof g_i2c.dev[i].model, "%s", r.expected[i].model);
    snprintf(g_i2c.dev[i].serial, sizeof g_i2c.dev[i].serial, "%s", r.expected[i].serial);
  }
  g_i2c.n_extra = 0;
  const int n = r.n_found < sensors::I2cScanResult::kMaxFound ? r.n_found : sensors::I2cScanResult::kMaxFound;
  for (int i = 0; i < n; ++i) {
    const uint8_t a = r.found[i];
    if (sensors::isExpectedI2cAddr(a)) continue;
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
  storage::factoryReset(g_settings.config().v5_offset_mv, g_settings.config().v33_offset_mv);
  delay(300);
  ESP.restart();
}

// 메뉴 재부팅 (사용자 2026-12-25): [재부팅] 2초 누름에서만 옴. 설정은 바로 NVS에 저장하고 다시 시작
// (reset_reason "software" → 비정상 재시작으로 세지 않음: 워치독 수는 task_wdt·int_wdt·wdt만, storage::recordBoot).
// 그래프 기록은 구간이 끝날 때마다 이미 저장됨 (1분 점은 10개 묶음이라 아직 안 찬 묶음은 OTA·재시작 때처럼 빠짐)
void reboot() {
  if (g_ota_running) return;  // OTA 중에는 막음 (OTA 동안 loop가 막혀 보통 여기 안 옴)
  Serial.println("[reset] 메뉴 재부팅");
  g_lcd.fillScreen(TFT_BLACK);
  g_lcd.setTextColor(TFT_WHITE);
  g_lcd.setFont(screen::fontLabel());
  g_lcd.setTextDatum(lgfx::middle_center);
  g_lcd.drawString("재부팅 중...", screen::kWidth / 2, screen::kHeight / 2);
  g_settings.saveNow();
  g_evlog.flush(millis());
  saveClockNow();
  delay(300);
  ESP.restart();
}

// 센서 기능 시작: 메뉴의 2초 누름에서만 부를 것 (REQ-SYS-05). 결과는 hub().functionsView()의 status
void startSensorAction(sensors::Action a) {
  const bool ok = hub().startAction(a, millis());
  Serial.printf("[func] action %d %s\n", static_cast<int>(a), ok ? "start" : "refused");
  g_dirty = true;
}

// 가열 건조 안내: SHT45를 '없음'으로 놓고 대표 온습도를 골라 봄 (REQ-SEN-03과 같은 규칙)
void updateHeatFallback() {
  sensors::Readings r = hub().readings();
  r.state[sensors::kSht45] = sensors::State::Missing;
  const bridge::TempPick p =
      bridge::pickTemperature(r, g_settings.config().ui.temp_source_mode, g_settings.config().ui.ignore_mask);
  g_menu.setHeatFallback(p.source, !isnan(p.temp_c) && !isnan(p.rh));
}

// 점검 기록 메뉴 동작 뒤: 로그, 메뉴 상태를 바로 새로 (setDeviceStatus)
void logAction(const char* what, bool ok) {
  Serial.printf("[evlog] %s %s\n", what, ok ? "" : "(안 됨)");
  refreshSnapshot(millis(), true);
}

// 마지막 시각 저장 (사용자 2026-12-26): 시각을 알면(허브·화면·추정) 10분마다, 맞춘 직후·계획된 재시작 직전.
// 점검 기록이 꺼져 있어도 저장. 전원을 껐다 켜면 netio::restoreClock이 이 값으로 추정 시작
net::ClockSaver g_clock_saver;

void pollClockSave(uint32_t now) {
  const uint32_t e = netio::epochNow();
  if (!g_clock_saver.due(e, now)) return;
  if (!storage::saveLastEpoch(e)) Serial.println("[time] 마지막 시각 저장 실패");
  g_clock_saver.wrote(e, now);  // 실패해도 10분 뒤 다시 (매 loop 쓰기 시도 막기)
}

void saveClockNow() {  // 메뉴 재부팅·OTA 끝·포털 저장 재시작 직전
  g_clock_saver.force();
  pollClockSave(millis());
  app::clockDriftSaveNow();  // 시계 밀림 학습 값도 (바뀌었으면)
}

void onClockSet(uint32_t before, uint32_t after, net::ClockSource src) {
  g_evlog.onClockSet(before, after, src, millis());
  if (src != net::ClockSource::Estimated) g_clock_saver.force();  // 맞춘 직후 저장 (복원한 추정값은 이미 저장된 값)
}

void handleAction(const ui::Action& a) {
  const uint32_t now = millis();
  switch (a.type) {
    case ui::ActionType::SettingsChanged: {
      cfg::Config c = g_settings.config();
      c.ui = g_menu.settings();
      g_settings.change(c, false);
      break;
    }
    case ui::ActionType::OffsetsChanged: {
      cfg::Config c = g_settings.config();
      cfg::setOffsets(c, g_menu.offsets());
      g_settings.change(c, false);
      break;
    }
    case ui::ActionType::TuningChanged: {  // SCD41 간격만 ui 설정에 있음
      cfg::Config c = g_settings.config();
      c.ui = g_menu.settings();
      cfg::setTuning(c, g_menu.tuning());
      g_settings.change(c, false);
      break;
    }
    case ui::ActionType::RemoteChanged: {  // 원격 제어 허용/금지. 금지면 app::remotePoll이 다음 loop에 모두 되돌림
      cfg::Config c = g_settings.config();
      c.remote_mode = g_menu.remoteAllowed() ? cfg::kRemoteAllow : cfg::kRemoteDeny;
      g_settings.change(c, false);
      break;
    }
    case ui::ActionType::RemoteStop: app::remoteReleaseAll(now); break;
    // 화면 칩: 저장하고 재부팅 → 확인 화면 [유지]. 30초 안에 안 누르면 app/tft_ctl이 되돌림
    case ui::ActionType::ApplyPanel: app::tftRequestChange(a.panel.panel, a.panel.invert); break;
    case ui::ActionType::KeepPanel: app::tftConfirm(); break;
    case ui::ActionType::RunFrc: {
      // 확인 화면 [실행] 2초 누름에서만 옴
      const sensors::FrcRequest r = hub().forceRecalibration(static_cast<uint16_t>(a.frc_ppm), now);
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
    case ui::ActionType::Reboot: reboot(); break;
    case ui::ActionType::RunSensorAction: startSensorAction(a.sensor); break;
    // 점검 기록 (사용자 2026-12-26): 안 되는 상태면 Logger가 false (화면이 버튼을 숨겨 보통 안 옴)
    case ui::ActionType::LogStart: logAction("시작", g_evlog.start(now)); break;
    case ui::ActionType::LogPause: logAction("중지", g_evlog.pause(now)); break;
    case ui::ActionType::LogResume: logAction("재시작", g_evlog.resume(now)); break;
    case ui::ActionType::LogStop: logAction("종료", g_evlog.stop(now)); break;
    case ui::ActionType::LogErase: logAction("삭제", g_evlog.erase(now)); break;  // 꺼짐에서 2초 누름만
    case ui::ActionType::SetClock:
      // 시각 설정 [저장]: settimeofday → 내부 타이머로 이어 감. 다음 허브 시각이 5초 넘게 다르면 허브로 (허브 우선)
      if (netio::setClockManual(a.epoch)) hub().setClock(netio::epochNow(), now);  // 세정 기록 일시도 (onHubTime과 같게)
      refreshSnapshot(now, true);
      break;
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
  if (g_menu.tick(now, pressed)) g_dirty = true;  // 메인 복귀 (B1)·끌기 관성 (B3): onTouch보다 먼저

  if (g_swallow) {
    if (!pressed) g_swallow = false;  // 뗄 때 나온 Tap도 버림
    return;
  }
  if (g_revert_notice != nullptr) {  // 되돌림 안내가 떠 있으면 누름은 닫기에만 (아래 화면은 안 건드림)
    if (ev.type == touch::EventType::Tap) {
      g_revert_notice = nullptr;
      g_dirty = true;
    }
    return;
  }
  // 그래프 시간 이동 한계와 새 점 (REQ-UI-51). 끄는 중 새 점이 들어와도 그래프가 안 튀게 터치를 읽을 때마다 (DEC-UI-43)
  if (g_rec != nullptr)
    for (int p = 0; p < ui::kPeriodCount; ++p)
      g_menu.setGraphAvailable(p, static_cast<int>(g_rec->size(p)), g_rec->pushed(p));
  for (int p = 0; p < ui::kVoltPeriodCount; ++p) g_menu.setVoltAvailable(p, g_volts.size(p), g_volts.pushed(p));
  if (ev.type != touch::EventType::None) {
    // 그래프 끌기: 점 하나 못 미치게 움직인 Drag는 다시 그리지 않음 (한 장 약 45ms, 터치 읽기를 막지 않게).
    // 첫 Drag는 다시 그림: 기록이 짧아 못 움직이면 안내를 띄움 (DEC-UI-44)
    const bool graph_drag = ev.type == touch::EventType::Drag && !ev.first && g_menu.onGraphPage();
    const int off_before = g_menu.graphOffset();
    handleAction(g_menu.onTouch(ev));
    if (!graph_drag || g_menu.graphOffset() != off_before) g_dirty = true;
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
#if defined(AQ_ST_SDK) && AQ_ST_SDK
  static char line[160];  // exp/st-sdk24: 'st set server_url ssl://...' 한 줄
#else
  static char line[32];
#endif
  static size_t n = 0;
  while (Serial.available() > 0) {
    const char ch = static_cast<char>(Serial.read());
    if (ch != '\n' && ch != '\r') {
      if (n + 1 < sizeof line) line[n++] = ch;
      continue;
    }
    line[n] = '\0';
    n = 0;
#if defined(AQ_ST_SDK) && AQ_ST_SDK
    if (strncmp(line, "st ", 3) == 0) {  // exp/st-sdk24: SmartThings 직접 연결 (st set·show·clear·start·stop·status)
      st_direct::command(line + 3);
      memset(line, 0, sizeof line);  // 개인키 줄이 남지 않게
      continue;
    }
#endif
    float v = 0;
    if (sscanf(line, "v5 %f", &v) == 1 || sscanf(line, "v33 %f", &v) == 1) {
      const bool five = line[1] == '5';
      power::Channel& ch5 = five ? g_v5 : g_v33;
      if (ch5.calibrateTo(v)) {
        cfg::Config c = g_settings.config();
        (five ? c.v5_offset_mv : c.v33_offset_mv) = ch5.offsetMv();  // 잰 값 − 보정 전 값
        g_settings.change(c, true);
        Serial.printf("[vsense] %s 보정 오프셋 %+d mV\n", five ? "5V" : "3.3V", ch5.offsetMv());
      } else {
        Serial.println("[vsense] 보정 실패 (지금 값 없음 또는 500 mV 넘게 다름)");
      }
#if defined(AQ_ST_SDK) && AQ_ST_SDK
    } else if (strcmp(line, "reboot") == 0) {  // 실험: SDK는 자동 시작하지 않으므로 재부팅하면 평소 상태로
      reboot();
#endif
    } else if (strcmp(line, "tft auto") == 0) {
      app::tftResetAuto();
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
  const ui::Snapshot& real = refreshSnapshot(now, true);
  float vals[ui::kItemCount];
  for (int i = 0; i < ui::kItemCount; ++i) vals[i] = ui::itemValue(real, i);
  if (g_rec != nullptr) {
    // 추정 시각은 넘기지 않음 (0 = 모름): 꺼져 있던 길이를 모르고, 뒤의 허브 시각으로 건너뛸 때 빈 칸이 끼지 않게
    const uint8_t closed = g_rec->add(vals, now, netio::epochConfirmed());
    if (closed & (1u << hist::k1h)) {  // 1분 점 10개를 10분마다 한 번에 (DEC-DATA-02)
      int n = 0;
      const hist::Record* recs = g_rec->minuteBatch(&n);
      storage::historyAppendMany(hist::k1h, recs, n);
    }
    if (closed & (1u << hist::k24h)) storage::historyAppend(hist::k24h, g_rec->lastRecord());
  }
  // 경고 단계는 화면에 보이는 값 기준 (데모 값 포함). 데모가 없는 빌드면 실제 값 그대로
  const ui::Snapshot* lv = &real;
  ui::Snapshot shown;
  if (AQ_DEMO_VALUES) {
    screenSnapshot(real, &shown);
    lv = &shown;
  }
  // 학습 중(VOC·NOx)은 경고 판정 안 함 (DEC-SEN-10). 예열 중은 값이 NAN이라 저절로 빠짐
  // CO는 보정 전·후 중 높은 값 (음의 오프셋이 CO 경고를 늦추지 않게, 0.4.2)
  for (int i = 0; i < ui::kItemCount; ++i) {
    float v = ui::itemLearning(*lv, i) ? NAN : ui::itemValue(*lv, i);
    if (i == ui::kCo) v = bridge::coAlertValue(v, g_uncorrected);
    g_levels.update(i, v, g_settings.config().ui.thr[i]);
  }

  // FRC 결과 기록 (메뉴·API 공통)
  const sensors::FrcResult& r = hub().frcResult();
  if (r.status == sensors::FrcResult::Running) g_frc_seen_running = true;
  if (g_frc_seen_running && r.status != sensors::FrcResult::Running) {
    g_frc_seen_running = false;
    Serial.printf("[frc] 끝: %s, 보정량 %d ppm\n", r.status == sensors::FrcResult::Done ? "성공" : "실패",
                  r.correction_ppm);
  }
}

// 팬 세정 기록 저장 (세정 직후, 일시를 거꾸로 채웠을 때, 가동 1시간마다. REQ-SEN-15)
void saveFanCleanIfDue() {
  sensors::FanCleanRecord r;
  if (!hub().takeFanCleanSave(&r)) return;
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

// 그래프 한 장 그리는 시간 (DEC-UI-43 끌기 속도 확인용): 2초마다 한 줄, 그동안 평균·최대
// [gfx] graph frame 45 ms (그리기 9 + 전송 36), 최대 52 ms, 2초 동안 31장
void logGraphFrame(uint32_t now, uint32_t draw_us, uint32_t push_us) {
  static uint32_t since_ms = 0, n = 0, sum_draw = 0, sum_push = 0, max_us = 0;
  if (n == 0) since_ms = now;
  ++n;
  sum_draw += draw_us;
  sum_push += push_us;
  if (draw_us + push_us > max_us) max_us = draw_us + push_us;
  if (now - since_ms < 2000) return;
  Serial.printf("[gfx] graph frame %lu ms (그리기 %lu + 전송 %lu), 최대 %lu ms, %lu초 동안 %lu장\n",
                static_cast<unsigned long>((sum_draw + sum_push) / n / 1000), static_cast<unsigned long>(sum_draw / n / 1000),
                static_cast<unsigned long>(sum_push / n / 1000), static_cast<unsigned long>(max_us / 1000),
                static_cast<unsigned long>((now - since_ms + 500) / 1000), static_cast<unsigned long>(n));
  n = sum_draw = sum_push = max_us = 0;
}

// 값 갱신 점 판정 재료: 드라이버가 새 값을 읽은 시각 (sensors::Raw::updated_ms, 실시간)
screen::BeatView beatView(uint32_t now) {
  screen::BeatView v;
  const sensors::Readings& r = hub().readings();
  v.updated_ms = r.raw.updated_ms;
  v.now_ms = now;
  // 붉은 X는 센서가 없음·오류일 때만, 부팅 뒤 10초까지는 '없음'도 회색 (사용자 2026-12-25, PM 전달)
  static ui::BeatSettle settle;
  v.settled = settle.update(now);
  for (int i = 0; i < ui::kSensorCount; ++i) v.state[i] = static_cast<ui::SensorState>(r.state[i]);
  // 일부러 멈춘 동안 회색, 끝난 때부터 멈춤 기준을 다시 셈:
  //   SEN68 팬 청소·재부팅, SHT45 가열·가열 뒤 5분, SCD41 측정 루프 밖(자가 진단·공장 초기화·FRC·간격 바꿈·초기화)
  bool held[ui::kSensorCount] = {};
  // 원격 제어 멈춤 (0.4.2)도 일부러 멈춘 것 (SCD41은 측정 루프 밖으로 잡힘)
  held[ui::kSen68] = hub().fanClean().running || hub().sen68().resetting() || hub().sensorPaused(sensors::kSen68);
  held[ui::kSht45] = hub().sht45().heating() || hub().sht45HoldLeftMs(now) > 0 || hub().sensorPaused(sensors::kSht45);
  held[ui::kScd41] = r.state[sensors::kScd41] != sensors::State::Missing &&
                     r.state[sensors::kScd41] != sensors::State::Error && !hub().scd41().measuring();
  static ui::BeatHold hold;
  held[ui::kScd41] = held[ui::kScd41] || hub().sensorPaused(sensors::kScd41);  // 오류 상태에서 멈춰도
  hold.update(held, now);
  for (int i = 0; i < ui::kSensorCount; ++i) {
    v.remote[i] = hub().sensorPaused(static_cast<sensors::Id>(i));
    v.held[i] = held[i];
    v.held_end_ms[i] = hold.end_ms[i];
  }
  v.ignored = g_settings.config().ui.ignore_mask;
  v.sht45_period_ms = static_cast<uint32_t>(g_settings.config().sht45_period_s) * 1000;  // 측정 설정
  v.scd41_low_power = !hub().scd41Fast();  // 갱신 점 주기·멈춤 기준: 지금 쓰는 SCD41 간격 (30초/5초)
  return v;
}

// 동작 결과를 시리얼에 한 줄 (끝날 때 한 번)
void logSensorAction() {
  static sensors::ActionState last = sensors::ActionState::Idle;
  const sensors::ActionStatus& s = hub().actionStatus();
  if (s.state == last) return;
  last = s.state;
  if (s.state == sensors::ActionState::Done || s.state == sensors::ActionState::Failed) {
    Serial.printf("[func] action %d %s (%lu ms, detail 0x%04X)\n", static_cast<int>(s.action),
                  s.state == sensors::ActionState::Done ? "done" : "failed",
                  static_cast<unsigned long>(s.finished_ms - s.started_ms), static_cast<unsigned>(s.detail));
    g_dirty = true;
  }
}

// 기록 보기 쪽 (lib/ui/log_view.h 머리말 순서). 캐시는 g_evlog (넓게 읽어 두고 그 안이면 플래시 안 읽음)
ui::LogRows g_log_rows;
bool g_log_view_open = false;
const ui::LogRows* logRowsFor(uint32_t now) {
  (void)now;
  if (g_menu.page() != ui::Page::EventLogView) {
    if (g_log_view_open) g_evlog.leaveView();  // 캐시 약 3KB 돌려줌
    g_log_view_open = false;
    return nullptr;
  }
  g_log_view_open = true;
  const bool pressed = g_gesture.isPressed();
  for (int i = 0; i < 2; ++i) {  // 전체 건수가 바뀌면 요청 offset이 바뀔 수 있어 한 번 더
    if (g_menu.logRowsWanted(g_log_rows) || (i == 0 && !pressed)) g_evlog.fillRows(g_menu.logRequest(), &g_log_rows, pressed);
    if (!g_menu.setLogRows(g_log_rows)) break;
  }
  return &g_log_rows;
}

// 원격 제어 화면 (0.4.2): screen_on 동안 꺼지지 않게, screen_off 동안 화면을 누르면 끝 (눌림은 메뉴에 안 감)
void pollRemoteScreen(uint32_t now) {
  const int s = app::remoteScreen();
  if (s == 1) g_screen.onUserInput(now);
  if (s == 0 && g_gesture.isPressed()) {
    app::remoteEnd(remote::kScreen, now);
    g_swallow = true;
  }
}

void updateScreen(uint32_t now) {
  uint32_t remote_left[remote::kHoldCount] = {};
  for (int i = 0; i < remote::kHoldCount; ++i) remote_left[i] = app::remoteHoldLeftS(static_cast<remote::Hold>(i), now);
  if (g_menu.setRemote(bridge::remoteViewOf(app::remoteActiveMask(), remote_left, app::remoteScreen() == 1))) g_dirty = true;
  if (g_menu.setStDirect(cfg::kStSdkBuilt, app::stStatus())) g_dirty = true;  // 스마트싱스 연결 방식 (사용자 2026-12-28)
  g_menu.setWifiSetupActive(netio::status().ap_active);
  if (g_menu.setFunctions(hub().functionsView(now))) g_dirty = true;  // 센서 기능 화면 (0.4.1)
  if (g_menu.page() == ui::Page::FnSht45Heat) updateHeatFallback();
  g_menu.setPairingActive(netio::status().pair_seconds_left > 0);  // 허브 연결 창 열린 토큰 화면은 메인 복귀 안 함 (B1)
  // 허브 연결 창은 토큰 화면에서만 (화면이 꺼지면 메인으로 가므로 같이 닫힘, DEC-SEC-06)
  if (g_menu.page() != ui::Page::Token) netio::closePairing();
  // 취침 모드 (REQ-UI-38·39): 허브 시각을 알 때만. 취침 중에는 항상 켜기 무시, 밝기는 취침 밝기
  const cfg::Config& conf = g_settings.config();
  const ui::SleepSchedule sched = ui::sleepScheduleOf(conf.ui);
  const bool sleeping = ui::inSleepWindow(sched, netio::epochNow(), conf.tz_offset_min);
  // 화면 칩을 바꾸고 재부팅한 뒤: 확인 화면을 띄우고 [유지]나 되돌림까지 화면을 켜 둠 (0.4.2)
  g_menu.setPanelLocked(app::tftPanelLocked(), app::tftInvertLocked());
  const bool panel_wait = app::tftConfirmWaiting();
  if (panel_wait) g_screen.onUserInput(now);
  if (g_menu.setPanelConfirm(panel_wait ? static_cast<int>(app::tftConfirmLeftS(now)) : 0)) g_dirty = true;
  g_screen.update(now, sleeping);

  // OTA 실패 상자를 잠깐 보여 줌 (B10). 그동안 끄기·다시 그리기 안 함, 지나면 원래 화면 (꺼질 때면 꺼짐)
  if (g_ota_fail_hold) {
    if (now - g_ota_fail_ms < kOtaFailHoldMs) return;
    g_ota_fail_hold = false;
    g_backlight = -1;  // 밝기를 설정 값으로 다시 보냄
    g_dirty = true;
  }

  // 원격 제어 screen_off (0.4.2): 정해진 시간 동안 패널·백라이트 끔 (화면을 누르면 끝)
  if (!g_screen.isOn() || app::remoteScreen() == 0) {
    if (g_panel_awake) {
      g_menu.onScreenOff();
      setBacklight(0);  // 끌 때는 백라이트 먼저
      g_lcd.sleep();
      g_panel_awake = false;
      g_ramp.panelOff();
    }
    return;
  }
  if (!g_panel_awake) {
    // 켤 때: 백라이트 0인 채로 깨우고 새 화면을 보낸 뒤 120ms 기다렸다 서서히 (g_ramp, 번쩍임 없게)
    setBacklight(0);
    g_lcd.wakeup();
    g_panel_awake = true;
    g_ramp.panelWoken();
    g_dirty = true;  // 켜지자마자 새로 그림
  }

  // 밝기: 메뉴 › 화면의 값, 취침 중이면 취침 밝기 (조도 센서 없음). 3.3V 고정 배선이면 아무 일 없음
  int pct = ui::effectiveBrightnessPct(conf.ui.brightness_pct, sched, sleeping);
  if (app::remoteBrightnessPct() >= 0) pct = app::remoteBrightnessPct();  // 원격 제어 brightness (0.4.2, 저장 안 함)
  const uint8_t duty = static_cast<uint8_t>(ui::brightnessToDuty(pct / 100.0f, 8));
  setBacklight(g_ramp.level(now, duty));  // 켜는 중이면 0 → 서서히, 다 켜졌으면 설정 밝기
  g_ramp.settle(now);

  const uint32_t interval = g_gesture.isPressed() ? kPressedRedrawMs : kRedrawMs;
  if (g_dirty || now - g_last_draw_ms >= interval) {
    // 상태가 바뀌어 다시 그리면 스냅샷도 새로, 누르는 중(50ms마다)·1초 주기는 1초 안 스냅샷을 그대로 (D7)
    const bool force = g_dirty && !g_gesture.isPressed();
    g_dirty = false;
    g_last_draw_ms = now;
    ui::Snapshot s;
    screenSnapshot(refreshSnapshot(now, force), &s);
    g_info.reset_reason = net::resetReasonKey(g_boot.reason);
    g_info.boot_count = g_boot.boot_count;
    g_info.brownout_count = g_boot.brownout_count;
    g_info.tz_offset_min = conf.tz_offset_min;
    const sensors::FanCleanInfo f = hub().fanClean();
    g_info.fan_known = true;
    g_info.fan_ever = f.ever;
    g_info.fan_running = f.running;
    g_info.fan_since_s = f.since_s;
    g_info.fan_days = f.days;
    g_info.ota_previous = app::otaRecord().previous;
    g_info.ota_reverted = app::otaRecord().reverted;
    if (g_canvas_ok && g_rec != nullptr) {
      screen::PageContext ctx{&s,     &g_menu, g_rec, &g_levels, conf.token[0] ? conf.token : nullptr,
                              &g_i2c, &g_info, touchView(now)};
      ctx.pair_seconds = netio::status().pair_seconds_left;
      ctx.pair_done = netio::status().pair_done;
      ctx.hub_registered = conf.hub_host[0] != '\0';  // 허브 연결 메뉴 "설정 필요" 판정 (구독 주소 저장됨)
      ctx.beat = beatView(now);
      ctx.voltage = &g_volts;
      static float offset_raw[ui::kOffsetItems];
      bridge::offsetRawView(g_uncorrected, s, offset_raw);  // 보정 편집 화면의 센서 값
      ctx.offset_raw = offset_raw;
      ctx.log_rows = logRowsFor(now);
      ctx.revert_notice = g_revert_notice;
      g_i2c.khz = static_cast<uint16_t>(sensors::i2cHz() / 1000);  // I2C 상태/설정 고른 속도
      const uint32_t t0 = micros();
      screen::drawPage(g_canvas, ctx);
      const uint32_t t1 = micros();
      g_canvas.pushSprite(0, 0);
      if (g_menu.onGraphPage()) logGraphFrame(now, t1 - t0, micros() - t1);
    }
    g_ramp.framePushed(millis());  // 깨운 뒤 첫 화면을 보냄 → 이제부터 안정 시간 (버퍼가 없어도 백라이트는 켬)
  } else if (g_canvas_ok) {
    // 전체 그리기 사이: 값 갱신 점만 (상태가 바뀐 점만 LCD에 바로, 사용자 2026-12-25)
    screen::beatRefresh(g_lcd, beatView(millis()));
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  app::otaGuardBegin(AQ_FW_VERSION);  // OTA 자동 복구 (사용자 2026-12-28)
  app::clockDriftBegin();  // 시계 밀림 보정 값 (사용자 2026-12-28)
  pinMode(PIN_TOUCH_IRQ, INPUT_PULLUP);  // PENIRQ 풀업이 없는 모듈 대비
  pinMode(PIN_BOOT_BUTTON, INPUT_PULLUP);  // BOOT 버튼

  // 리셋 이유 (5V 강하로 재부팅되면 brownout) → NVS 횟수, /api/info
  g_boot = storage::recordBoot(static_cast<int>(esp_reset_reason()));

  // 설정 (NVS): 화면 칩·색 반전 설정이 있어 화면 켜기 전에 읽음 (0.4.2)
  g_settings.load(AQ_BRINGUP_ALWAYS_ON != 0);
  const cfg::Config& conf = g_settings.config();

  g_lcd.detectPanel(conf.tft_panel, conf.tft_invert);
  g_lcd.init();
  g_lcd.setRotation(ui::screenRotation(AQ_TFT_ROTATION, conf.ui.screen_flip));  // 세로 240×320, 기본 180° (lgfx_config.h). 터치도 같은 회전
  setBacklight(0);
  g_lcd.fillScreen(TFT_BLACK);
  loadTouchCalibration();

  // 전체 화면 버퍼로 화면 깜빡임 없이 한 번에 갱신. 4비트 16색 팔레트 38.4KB (사용자 2026-12-29 "16색으로 제한해주고",
  // 전에는 본 보드 8비트 76.8KB, 옛 S3 16비트 PSRAM). 색 상수가 팔레트 번호라 두 보드가 같은 버퍼를 씀 (draw_util.h)
  g_canvas_ok = screen::createCanvas(g_canvas);
  Serial.printf("[tft] 4비트 16색 화면 버퍼 %s\n", g_canvas_ok ? "사용" : "실패 (화면 안 그림)");

  delay(300);
  Serial.printf("[aqmon] %s, 리셋 %s (%lu번째 부팅, 저전압 %lu, 워치독 %lu)\n", AQ_FW_VERSION,
                net::resetReasonKey(g_boot.reason), static_cast<unsigned long>(g_boot.boot_count),
                static_cast<unsigned long>(g_boot.brownout_count), static_cast<unsigned long>(g_boot.watchdog_count));
  Serial.printf("[tft] RDDID 0x%08lX, RDDST 0x%08lX → 판별 %s, 사용 %s, 회전 %d\n",
                static_cast<unsigned long>(g_lcd.rddid()), static_cast<unsigned long>(g_lcd.rddst()),
                ui::panelName(g_lcd.detectedPanel()), ui::panelName(g_lcd.selectedPanel()), g_lcd.getRotation());

  Serial.printf("[tft] 설정 칩 %d%s, invert %d%s\n", conf.tft_panel, app::tftPanelLocked() ? " (빌드 고정, 안 씀)" : "",
                conf.tft_invert, app::tftInvertLocked() ? " (빌드 고정, 안 씀)" : "");
  g_menu = ui::Menu(conf.ui);
  g_menu.setScrollContentHeight(screen::sensorsContentHeight());
  g_menu.setBrightnessAdjustable(AQ_BACKLIGHT_PWM != 0);

  // 그래프 기록 (점 버퍼 864점 × 60B = 51,840B (B8 0.3.1, 30일 없앤 0.3.2, 24시간 보관 0.3.3), DEC-UI-40) + LittleFS에서 1시간·24시간 복원.
  // 0.3.2: 점 버퍼는 단마다 따로, IRAM(32비트 접근 전용 힙) 먼저 → 일반 RAM (Wi-Fi·lwIP·OTA가 쓰는 8비트 힙을 남김).
  // Recorder 객체(누적기·Record 몇 KB)는 PSRAM 있으면 PSRAM, 없으면 일반 RAM
  hist::setTierAllocator(tierAllocIramFirst, nullptr);
  const uint32_t heap8_before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  void* mem = ps_malloc(sizeof(hist::Recorder));
  if (mem == nullptr) mem = malloc(sizeof(hist::Recorder));
  if (mem != nullptr) g_rec = new (mem) hist::Recorder();
  // 실패하면 그 단은 비고 기록도 안 남음 (죽지는 않음)
  Serial.printf("[hist] 기록 %s: 점 버퍼 IRAM %u B + DRAM %u B (실패 %u), 객체 %u B. 8비트 힙 %lu → %lu B, 가장 큰 블록 %lu B\n",
                g_rec != nullptr && g_rec->tiersOk() ? "OK" : "할당 실패", static_cast<unsigned>(g_tier_iram_bytes),
                static_cast<unsigned>(g_tier_dram_bytes), static_cast<unsigned>(g_tier_fail),
                static_cast<unsigned>(sizeof(hist::Recorder)), static_cast<unsigned long>(heap8_before),
                static_cast<unsigned long>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                static_cast<unsigned long>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
  if (storage::historyBegin() && g_rec != nullptr) storage::historyRestore(*g_rec);
  g_evlog.begin(g_boot.boot_count);  // LittleFS 마운트 뒤. 켬 상태면 이어서 기록
  if (app::otaRevertedThisBoot()) g_evlog.noteOtaRevert(millis());  // 새 펌웨어를 확정 못 해 이전으로 돌아옴
  g_revert_notice = app::otaTakeRevertNotice();  // 보였다고 저장 → 다시 켜도 안 나옴

  // 센서 (드라이버 세션 lib/sensors). 고도·온도 오프셋은 NVS 값
  sensors::HubConfig hc;
  hc.altitude_m = static_cast<uint16_t>(conf.ui.altitude_m);
  hc.sen68_temp_offset_c = conf.sen68_temp_offset_c;
  hc.fan_clean_days = static_cast<uint8_t>(conf.ui.fan_clean_days);
  hc.scd41_low_power = !conf.ui.scd41_fast;
  hc.scd41_asc = conf.ui.scd41_asc;
  hc.sht45_period_ms = static_cast<uint32_t>(conf.sht45_period_s) * 1000;  // 측정 설정 (0.4.2)
  hc.i2c_patrol_ms = static_cast<uint32_t>(conf.i2c_patrol_s) * 1000;
  hc.i2c_patrol_fast_ms = static_cast<uint32_t>(conf.i2c_patrol_fast_ms);
  hc.scd41_recover = conf.scd41_recover;
  hc.boot_reason = static_cast<uint8_t>(g_boot.reason);  // I2C 사건 기록 첫 항목 (사용자 2026-12-25)
  hc.boot_count = g_boot.boot_count;
  storage::loadFanClean(&hc.fan_clean.last_epoch, &hc.fan_clean.since_s, &hc.fan_clean.ever);
  g_hub_ptr = &sensors::setupSensors(hc, nullptr, sensors::i2cHzFor(conf.ui.i2c_khz));  // 저장된 I2C 속도
  hub().setStateListener(onSensorState, nullptr);

  vsense::begin();
  g_settings.applyAll();
  static app::ApiBackend api_backend(g_settings, hub(), g_boot, g_hub_link, collectForApi, markDirty);
  api_backend.hist_iram_bytes = static_cast<uint32_t>(g_tier_iram_bytes);
  api_backend.volts = &g_volts;               // GET /api/voltage
  api_backend.volt_raw = &g_volt_raw;         // GET /api/voltage?raw=N
  api_backend.ev_logger = &g_evlog.logger();  // GET /api/log
  netio::setOtaListener(onOtaEvent);  // B10: OTA 안내 상자
  netio::setClockListener(onClockSet);  // 점검 기록 '시각 맞춤'
  {
    // 전원을 껐다 켜서 시계가 없으면 저장된 마지막 시각으로 추정 시작 (점검 기록 '추정 시각으로 시작')
    const uint32_t saved = storage::loadLastEpoch();
    if (saved != 0) g_clock_saver.wrote(saved, millis());  // 같은 값을 다시 쓰지 않게
    netio::restoreClock(saved, net::buildDateEpoch(__DATE__));
  }
  netio::setBeforeRestart(saveClockNow);
  netio::begin(&g_net_host, &api_backend, AQ_FW_VERSION);
#if defined(AQ_ST_PORT) && AQ_ST_PORT
  app::stPortBegin();  // SDK 시작 전에: 비밀 항목 감싸기 훅
#endif
#if defined(AQ_ST_SDK) && AQ_ST_SDK && !(defined(AQ_ST_NOBT) && AQ_ST_NOBT)
  if (st_direct::g_enable) st_direct::begin();  // exp/st-sdk24: 기본 꺼짐 (자동 시작 안 함)
#endif

  g_screen.onUserInput(millis());  // 부팅 직후 유지 시간 동안 화면을 켜 둠
  app::tftBegin(&g_settings, reboot, millis());  // 화면 설정을 바꾼 뒤 첫 부팅이면 여기부터 30초 확인 창
  app::remoteBegin(&g_settings, &hub());         // 원격 제어 (0.4.2, POST /api/control)
  enableLoopWDT();                 // loop가 5초 넘게 막히면 재부팅 (리셋 이유 task_wdt로 기록)
}

void loop() {
  const uint32_t now = millis();
  hub().poll(now);
  vsense::poll(now, g_v5, g_v33, g_volts, g_volt_raw);
  netio::loop(now);
  {
    const netio::Status& ns = netio::status();
    const st_mode::Run sr = app::stRun();
    const evlog::DirectRun dr = sr == st_mode::Run::Connected      ? evlog::DirectRun::Connected
                                : sr == st_mode::Run::Disconnected ? evlog::DirectRun::Disconnected
                                : sr == st_mode::Run::Deleted      ? evlog::DirectRun::Deleted
                                : sr == st_mode::Run::Failed       ? evlog::DirectRun::Failed
                                                                   : evlog::DirectRun::Other;
    g_evlog.tick(now, hub(), ns.connected, ns.rssi, cfg::hubActive(g_settings.config()) && g_hub_link.online(now), dr);
  }
  // SmartThings 연결 방식: 직결 시작·보내기 켬·끔, 화면 상태 (app::stStatus()). 자동 재부팅은 안 함
  app::stModePoll(now, g_settings.config(), g_hub_link);
  pollClockSave(now);
  pollTouch(now);
  pollBootButton(now);
  pollSerial();
  app::otaGuardPoll(now, g_settings.config().ui.wifi_enabled, netio::status().connected, netio::radioQuiet(),
                    netio::status().ap_active);
  app::clockDriftPoll(now);  // 배운 ppm만큼 시계를 천천히 고침, 하루 한 번 이하 저장
  app::tftPoll(now);  // 화면 설정 확인 시간이 지나면 되돌리고 재부팅
  sampleHistory(now);
#if defined(AQ_ST_PORT) && AQ_ST_PORT
  // SDK에 우리 Wi-Fi·시계 상태를 넘김. SDK가 재부팅을 요청했으면 우리 경로로 (저장 뒤 재시작)
  if (app::stPortPoll(now, g_settings.config().ui.wifi_enabled)) reboot();
#endif
#if defined(AQ_ST_SDK) && AQ_ST_SDK
  st_direct::publish(g_snap, now);  // 시작 안 했으면 바로 돌아옴
#endif
  g_settings.saveIfDue(now);
  saveFanCleanIfDue();
  logSensorAction();
  app::remotePoll(now);  // 원격 제어: 시간 지난 것·금지로 바뀐 것 되돌림, wifi_quiet 시작
  pollRemoteScreen(now);
  updateScreen(now);
  delay(2);
}
