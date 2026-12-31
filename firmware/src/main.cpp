// 메인 펌웨어: 센서(SensorHub) + 2.4" TFT·터치 UI + 설정 NVS + 그래프 기록(LittleFS) + 전압 ADC
// + Wi-Fi(설정 모드 AP)·mDNS·HTTP API·이벤트 푸시·허브 시각·OTA(AQ_HAS_OTA, 본 보드 NodeMCU-32S는 partitions_aq_4mb.csv로 있음 DEC-NET-07). 판단 로직은 lib/ (native 테스트), 여기는 연결만.
// 여기는 객체 만들기·setup·loop 순서만 (R8). 일은 src/app/: 설정 settings_ctl, API api_backend·net_host,
// 스냅샷·그래프 기록 snapshot_ctl, 화면 screen_ctl, 입력(터치·BOOT·시리얼) input_ctl, 메뉴 동작 action_ctl, 마지막 시각 clock_save_ctl.
//
// 되돌리기 어려운 동작(FRC, 토큰 재생성, Wi-Fi 설정 모드)은 메뉴 2초 누름 또는 🔒 API 호출로만.
//
// 빌드 옵션 (platformio.ini build_flags, 보드 기능 플래그·기본값은 include/board.h):
//   AQ_DEMO_VALUES=1        응답 없는(Missing) 센서 자리에 예시 값을 화면에만 표시 (API·기록에는 안 들어감)
//   AQ_BRINGUP_ALWAYS_ON=1  저장된 설정과 상관없이 '화면 상시 켜기'로 시작
//   AQ_BACKLIGHT_PWM=0      백라이트 3.3V 고정 배선 (밝기 메뉴 숨김)
//   AQ_HAS_VSENSE=0         전압 핀(PIN_ADC_5V·PIN_ADC_3V3_SENSOR, NodeMCU-32S GPIO 34·35)을 읽지 않음. 기본 1 = 늘 읽고,
//                           분압기가 없으면 개발자 메뉴 › 센서 값 무시로 가림 (기본 무시, 사용자 2026-12-27)
// 시리얼 명령은 app/input_ctl.h 머리말
#include "st/st_direct.h"  // SmartThings 직결 (DEC-NET-15): 직결 빌드 AQ_ST_DIRECT에서만 내용 있음
#include <Arduino.h>
#include <WiFi.h>
#include <esp_system.h>

#include "app/clock_drift_ctl.h"
#include "app/clock_save_ctl.h"
#include "app/ota_guard_ctl.h"
#include "app/api_backend.h"
#include "app/evlog_ctl.h"
#include "app/remote_ctl.h"
#include "app/st_mode_glue.h"
#include "app/st_mode_ctl.h"   // SmartThings 연결 방식 (사용자 2026-12-28)
#include "app/st_port_glue.h"  // SDK port 층: 직결 빌드 AQ_ST_DIRECT에서만 내용 있음
#include "app/net_host.h"
#include "app/parts.h"
#include "app/settings_ctl.h"
#include "app/screen_ctl.h"
#include "app/snapshot_ctl.h"
#include "app/action_ctl.h"
#include "app/input_ctl.h"
#include "app/tft_ctl.h"
#include "board.h"
#include "config.h"
#include "config_offsets.h"
#include "config_tuning.h"
#include "display/lgfx_config.h"
#include "display/screens.h"
#include "menu.h"
#include "net/net.h"
#include "net_logic.h"
#include "pins.h"
#include "power/voltage.h"
#include "power_monitor.h"
#include "sensors/arduino_sensors.h"
#include "storage/storage.h"
#include "ui_logic.h"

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

AqDisplay g_lcd;
lgfx::LGFX_Sprite g_canvas(&g_lcd);

void onConfigChanged(const cfg::Config& c, const cfg::Config* old);
app::SettingsCtl g_settings(onConfigChanged);  // 설정의 유일한 주인 (src/app/settings_ctl.h)
storage::BootInfo g_boot;

ui::Menu g_menu;
ui::ScreenPower g_screen;

power::Channel g_v5(power::kV5Channel), g_v33(power::kV33Channel);
power::VoltageHistory g_volts;  // 전압 그래프 (약 4.1KB, RAM만). 무시 설정과 상관없이 모음
power::VoltageRaw g_volt_raw;   // 0.1초 표본 최근 65초 (약 3.9KB, RAM만), GET /api/voltage?raw=N

app::EvlogCtl g_evlog;  // 점검 기록 (src/app/evlog_ctl.h, 사용자 2026-12-26)
ui::HubLink g_hub_link;  // 허브 연결 = 최근 폴링이 max(간격×2, 120초) 안 (DES-NET-07, DEC-NET-05)

// app 모듈이 쓰는 객체 묶음 (app/parts.h). 센서 허브는 setup이 맨 먼저 만든다 (sensors::setupSensors의 정적 객체,
// 다시 바뀌지 않음). loop·API·화면 그리기는 모두 setup 뒤에만 돌므로 hub()는 항상 유효 → null 검사 없음
app::Parts g_parts{&g_lcd,    &g_canvas, &g_settings, nullptr, &g_menu, &g_screen,     &g_evlog,
                   &g_hub_link, &g_v5,  &g_v33,      &g_volts, &g_volt_raw, &g_boot, AQ_FW_VERSION};
sensors::SensorHub& hub() { return *g_parts.hub; }

// --- 설정 ------------------------------------------------------------------------------

// 화면 돌리기 (사용자 2026-12-29): 재부팅 없이 바로. LCD에 바로 그리는 곳(값 갱신 점·OTA 상자·재부팅 안내)과 터치 좌표도 같이 돌아감.
// 화면에 남은 옛 그림은 onConfigChanged의 screenMarkDirty로 다시 그림. 누르고 있던 손가락은 좌표 기준이 바뀌므로 뗄 때까지 무시
void applyScreenFlip(bool flip) {
  const uint8_t rot = ui::screenRotation(AQ_TFT_ROTATION, flip);
  if (g_lcd.getRotation() == rot) return;
  g_lcd.setRotation(rot);
  app::inputIgnoreUntilRelease(millis());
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
  app::screenMarkDirty();
}

// --- HTTP API·네트워크 (src/app/api_backend·net_host) ------------------------------------------

app::NetHost g_net_host(g_settings);

// OTA 알림: 받는 중 표시·펌웨어 확정·기록·시각은 여기, 안내 상자는 app::screenOta (OTA 동안 loop가 막혀 콜백 안에서 바로 그림).
// 인증 실패(틀린 토큰)는 net이 알리지 않음 (화면 안 깜빡이게)
void onOtaEvent(netio::OtaEvent ev, int percent, int error) {
  switch (ev) {
    case netio::OtaEvent::Start:
      app::setOtaRunning(true);
      app::otaGuardConfirm();  // 이전 칸을 덮어쓰기 시작함 → 되돌릴 곳이 없으므로 지금 펌웨어를 확정
      g_evlog.flush(millis());  // 끝나면 바로 재부팅 → 모아 둔 줄을 먼저 씀
      break;
    case netio::OtaEvent::Done:
      app::saveClockNow();  // 재부팅 직전 마지막 시각
      break;
    case netio::OtaEvent::Failed:
      app::setOtaRunning(false);
      break;
    default:
      break;
  }
  app::screenOta(ev, percent, error);
}

void onSensorState(sensors::Id id, sensors::State from, sensors::State to, void*) {
  Serial.printf("[sensor] %s: %d → %d\n", net::sensorKey(id), static_cast<int>(from), static_cast<int>(to));
  if ((g_settings.config().ui.ignore_mask >> id) & 1u) {
    // 값을 무시한 센서: 허브에 오류·복구를 안 알림 (앱에 고장으로 보이지 않게). 점검 기록은 그대로 남음
  } else if (to == sensors::State::Error && from != sensors::State::Error)
    netio::push("sensor_error", net::sensorKey(id), millis() / 1000, millis());
  else if (from == sensors::State::Error && to == sensors::State::Ok)  // 복구도 알려 허브가 바로 다시 폴링
    netio::push("sensor_ok", net::sensorKey(id), millis() / 1000, millis());
  app::screenMarkDirty();
}

}  // namespace

void setup() {
  app::setParts(&g_parts);  // app 모듈보다 먼저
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
  app::screenSetBacklight(0);
  g_lcd.fillScreen(TFT_BLACK);
  app::inputBegin();

  // 전체 화면 버퍼로 화면 깜빡임 없이 한 번에 갱신. 4비트 16색 팔레트 38.4KB (사용자 2026-12-29 "16색으로 제한해주고",
  // 전에는 본 보드 8비트 76.8KB, 옛 S3 16비트 PSRAM). 색 상수가 팔레트 번호라 두 보드가 같은 버퍼를 씀 (draw_util.h)
  app::screenBegin();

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

  app::recorderBegin();  // 그래프 기록 + LittleFS 복원 (app/snapshot_ctl)
  g_evlog.begin(g_boot.boot_count);  // LittleFS 마운트 뒤. 켬 상태면 이어서 기록
  if (app::otaRevertedThisBoot()) g_evlog.noteOtaRevert(millis());  // 새 펌웨어를 확정 못 해 이전으로 돌아옴
  app::screenSetRevertNotice(app::otaTakeRevertNotice());  // 보였다고 저장 → 다시 켜도 안 나옴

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
  g_parts.hub = &sensors::setupSensors(hc, nullptr, sensors::i2cHzFor(conf.ui.i2c_khz));  // 저장된 I2C 속도
  hub().setStateListener(onSensorState, nullptr);

  vsense::begin();
  g_settings.applyAll();
  static app::ApiBackend api_backend(g_settings, hub(), g_boot, g_hub_link, app::collectForApi, app::screenMarkDirty);
  api_backend.hist_iram_bytes = app::recorderIramBytes();
  api_backend.volts = &g_volts;               // GET /api/voltage
  api_backend.volt_raw = &g_volt_raw;         // GET /api/voltage?raw=N
  api_backend.ev_logger = &g_evlog.logger();  // GET /api/log
  netio::setOtaListener(onOtaEvent);  // B10: OTA 안내 상자
  app::clockSaveBegin(net::buildDateEpoch(__DATE__));  // 시각 맞춤 알림·마지막 시각 복원·재시작 전 저장
  netio::begin(&g_net_host, &api_backend, AQ_FW_VERSION);
#if defined(AQ_ST_DIRECT) && AQ_ST_DIRECT
  app::stPortBegin();  // SDK 시작 전에: 비밀 항목 감싸기 훅
#endif

  g_screen.onUserInput(millis());  // 부팅 직후 유지 시간 동안 화면을 켜 둠
  app::tftBegin(&g_settings, app::reboot, millis());  // 화면 설정을 바꾼 뒤 첫 부팅이면 여기부터 30초 확인 창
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
  app::pollClockSave(now);
  app::pollTouch(now);
  app::pollBootButton(now);
  app::pollSerial();
  app::otaGuardPoll(now, g_settings.config().ui.wifi_enabled, netio::status().connected, netio::radioQuiet(),
                    netio::status().ap_active);
  app::clockDriftPoll(now);  // 배운 ppm만큼 시계를 천천히 고침, 하루 한 번 이하 저장
  app::tftPoll(now);  // 화면 설정 확인 시간이 지나면 되돌리고 재부팅
  app::sampleHistory(now);
#if defined(AQ_ST_DIRECT) && AQ_ST_DIRECT
  // SDK에 우리 Wi-Fi·시계 상태를 넘김. SDK가 재부팅을 요청했으면 우리 경로로 (저장 뒤 재시작)
  if (app::stPortPoll(now, g_settings.config().ui.wifi_enabled)) app::reboot();
  st_direct::publish(app::lastSnapshot(), now);  // 시작 안 했으면 바로 돌아옴
#endif
  g_settings.saveIfDue(now);
  app::saveFanCleanIfDue();
  app::logSensorAction();
  app::remotePoll(now);  // 원격 제어: 시간 지난 것·금지로 바뀐 것 되돌림, wifi_quiet 시작
  app::pollRemoteScreen(now);
  app::screenUpdate(now);
  delay(2);
}
