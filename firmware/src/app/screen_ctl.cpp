#include "app/screen_ctl.h"

#include <Arduino.h>

#include "app/action_ctl.h"
#include "app/input_ctl.h"
#include "app/ota_guard_ctl.h"
#include "app/parts.h"
#include "app/remote_ctl.h"
#include "app/snapshot_ctl.h"
#include "app/st_mode_glue.h"
#include "app/tft_ctl.h"
#include "app/uncorrected.h"
#include "backlight_ramp.h"
#include "config.h"
#include "display/ota_box.h"
#include "display/screens.h"
#include "offset_bridge.h"
#include "offset_view.h"
#include "remote_view_bridge.h"
#include "sensors/arduino_sensors.h"
#include "ui_logic.h"

namespace app {

namespace {

constexpr uint32_t kRedrawMs = 1000;
constexpr uint32_t kPressedRedrawMs = 50;  // 누르는 중: 눌림 색·2초 진행 막대
bool g_canvas_ok = false;
// OTA 되돌림 안내 (사용자 2026-12-28): 되돌아온 뒤 첫 부팅에 한 번, 누르면 닫힘. nullptr = 없음
const char* g_revert_notice = nullptr;
screen::InfoView g_info;

bool g_panel_awake = true;
ui::BacklightRamp g_ramp;  // 켤 때 새 화면을 보낸 뒤 백라이트 (번쩍임 없게, 사용자 2026-12-25)
int g_backlight = -1;  // 마지막으로 보낸 백라이트 값 (-1 = 아직 없음). 같은 값이면 다시 보내지 않음 (D7)
bool g_dirty = true;
uint32_t g_last_draw_ms = 0;
// OTA 실패 상자 (B10, 0.3.4): onError에서 그린 "업데이트 실패"를 이만큼 둔 뒤 원래 화면으로 (updateScreen이 기다림)
constexpr uint32_t kOtaFailHoldMs = 1500;
bool g_ota_fail_hold = false;
uint32_t g_ota_fail_ms = 0;

// 백라이트: 값이 바뀔 때만 보냄 (D7, 화면을 그릴 때마다 PWM을 다시 쓰지 않음)
void setBacklight(uint8_t v) {
  if (g_backlight == v) return;
  part::lcd().setBrightness(v);
  g_backlight = v;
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
  const sensors::Readings& r = part::hub().readings();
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
  held[ui::kSen68] = part::hub().fanClean().running || part::hub().sen68().resetting() || part::hub().sensorPaused(sensors::kSen68);
  held[ui::kSht45] = part::hub().sht45().heating() || part::hub().sht45HoldLeftMs(now) > 0 || part::hub().sensorPaused(sensors::kSht45);
  held[ui::kScd41] = r.state[sensors::kScd41] != sensors::State::Missing &&
                     r.state[sensors::kScd41] != sensors::State::Error && !part::hub().scd41().measuring();
  static ui::BeatHold hold;
  held[ui::kScd41] = held[ui::kScd41] || part::hub().sensorPaused(sensors::kScd41);  // 오류 상태에서 멈춰도
  hold.update(held, now);
  for (int i = 0; i < ui::kSensorCount; ++i) {
    v.remote[i] = part::hub().sensorPaused(static_cast<sensors::Id>(i));
    v.held[i] = held[i];
    v.held_end_ms[i] = hold.end_ms[i];
  }
  v.ignored = part::settings().config().ui.ignore_mask;
  v.sht45_period_ms = static_cast<uint32_t>(part::settings().config().sht45_period_s) * 1000;  // 측정 설정
  v.scd41_low_power = !part::hub().scd41Fast();  // 갱신 점 주기·멈춤 기준: 지금 쓰는 SCD41 간격 (30초/5초)
  return v;
}

// 기록 보기 쪽 (lib/ui/log_view.h 머리말 순서). 캐시는 점검 기록 EvlogCtl (넓게 읽어 두고 그 안이면 플래시 안 읽음)
ui::LogRows g_log_rows;
bool g_log_view_open = false;
const ui::LogRows* logRowsFor(uint32_t now) {
  (void)now;
  if (part::menu().page() != ui::Page::EventLogView) {
    if (g_log_view_open) part::evlog().leaveView();  // 캐시 약 3KB 돌려줌
    g_log_view_open = false;
    return nullptr;
  }
  g_log_view_open = true;
  const bool pressed = inputPressed();
  for (int i = 0; i < 2; ++i) {  // 전체 건수가 바뀌면 요청 offset이 바뀔 수 있어 한 번 더
    if (part::menu().logRowsWanted(g_log_rows) || (i == 0 && !pressed)) part::evlog().fillRows(part::menu().logRequest(), &g_log_rows, pressed);
    if (!part::menu().setLogRows(g_log_rows)) break;
  }
  return &g_log_rows;
}

// 그리기 전에 메뉴가 알아야 할 것: 원격 제어·직결·Wi-Fi 설정 모드·센서 기능·허브 연결 창
void syncMenu(uint32_t now) {
  uint32_t remote_left[remote::kHoldCount] = {};
  for (int i = 0; i < remote::kHoldCount; ++i) remote_left[i] = remoteHoldLeftS(static_cast<remote::Hold>(i), now);
  if (part::menu().setRemote(bridge::remoteViewOf(remoteActiveMask(), remote_left, remoteScreen() == 1))) g_dirty = true;
  if (part::menu().setStDirect(cfg::kStSdkBuilt, stStatus())) g_dirty = true;  // 스마트싱스 연결 방식 (사용자 2026-12-28)
  part::menu().setWifiSetupActive(netio::status().ap_active);
  if (part::menu().setFunctions(part::hub().functionsView(now))) g_dirty = true;  // 센서 기능 화면 (0.4.1)
  if (part::menu().page() == ui::Page::FnSht45Heat) updateHeatFallback();
  part::menu().setPairingActive(netio::status().pair_seconds_left > 0);  // 허브 연결 창 열린 토큰 화면은 메인 복귀 안 함 (B1)
  // 허브 연결 창은 토큰 화면에서만 (화면이 꺼지면 메인으로 가므로 같이 닫힘, DEC-SEC-06)
  if (part::menu().page() != ui::Page::Token) netio::closePairing();
}

// 화면 칩을 바꾸고 재부팅한 뒤: 확인 화면을 띄우고 [유지]나 되돌림까지 화면을 켜 둠 (0.4.2)
void holdPanelConfirm(uint32_t now) {
  part::menu().setPanelLocked(tftPanelLocked(), tftInvertLocked());
  const bool panel_wait = tftConfirmWaiting();
  if (panel_wait) part::screenPower().onUserInput(now);
  if (part::menu().setPanelConfirm(panel_wait ? static_cast<int>(tftConfirmLeftS(now)) : 0)) g_dirty = true;
}

// OTA 실패 상자를 잠깐 보여 줌 (B10). 그동안 끄기·다시 그리기 안 함, 지나면 원래 화면 (꺼질 때면 꺼짐). true = 아직 보여 주는 중
bool otaFailShowing(uint32_t now) {
  if (!g_ota_fail_hold) return false;
  if (now - g_ota_fail_ms < kOtaFailHoldMs) return true;
  g_ota_fail_hold = false;
  g_backlight = -1;  // 밝기를 설정 값으로 다시 보냄
  g_dirty = true;
  return false;
}

void panelOff() {
  if (g_panel_awake) {
    part::menu().onScreenOff();
    setBacklight(0);  // 끌 때는 백라이트 먼저
    part::lcd().sleep();
    g_panel_awake = false;
    g_ramp.panelOff();
  }
}

void panelOn() {
  if (g_panel_awake) return;
  // 켤 때: 백라이트 0인 채로 깨우고 새 화면을 보낸 뒤 120ms 기다렸다 서서히 (g_ramp, 번쩍임 없게)
  setBacklight(0);
  part::lcd().wakeup();
  g_panel_awake = true;
  g_ramp.panelWoken();
  g_dirty = true;  // 켜지자마자 새로 그림
}

// 밝기: 메뉴 › 화면의 값, 취침 중이면 취침 밝기 (조도 센서 없음). 3.3V 고정 배선이면 아무 일 없음
void applyBrightness(const cfg::Config& conf, const ui::SleepSchedule& sched, bool sleeping, uint32_t now) {
  int pct = ui::effectiveBrightnessPct(conf.ui.brightness_pct, sched, sleeping);
  if (remoteBrightnessPct() >= 0) pct = remoteBrightnessPct();  // 원격 제어 brightness (0.4.2, 저장 안 함)
  const uint8_t duty = static_cast<uint8_t>(ui::brightnessToDuty(pct / 100.0f, 8));
  setBacklight(g_ramp.level(now, duty));  // 켜는 중이면 0 → 서서히, 다 켜졌으면 설정 밝기
  g_ramp.settle(now);
}

// 기기 정보 화면의 값
void fillInfo(const cfg::Config& conf) {
  g_info.reset_reason = net::resetReasonKey(part::boot().reason);
  g_info.boot_count = part::boot().boot_count;
  g_info.brownout_count = part::boot().brownout_count;
  g_info.tz_offset_min = conf.tz_offset_min;
  const sensors::FanCleanInfo f = part::hub().fanClean();
  g_info.fan_known = true;
  g_info.fan_ever = f.ever;
  g_info.fan_running = f.running;
  g_info.fan_since_s = f.since_s;
  g_info.fan_days = f.days;
  g_info.ota_previous = otaRecord().previous;
  g_info.ota_reverted = otaRecord().reverted;
}

// 화면 전체를 그려 LCD로 보냄. force = 스냅샷도 새로
void drawFrame(const cfg::Config& conf, uint32_t now, bool force) {
  ui::Snapshot s;
  screenSnapshot(refreshSnapshot(now, force), &s);
  fillInfo(conf);
  if (g_canvas_ok && recorder() != nullptr) {
    screen::PageContext ctx{&s,     &part::menu(), recorder(), &levels(), conf.token[0] ? conf.token : nullptr,
                            &i2cView(), &g_info, inputTouchView(now)};
    ctx.pair_seconds = netio::status().pair_seconds_left;
    ctx.pair_done = netio::status().pair_done;
    ctx.hub_registered = conf.hub_host[0] != '\0';  // 허브 연결 메뉴 "설정 필요" 판정 (구독 주소 저장됨)
    ctx.beat = beatView(now);
    ctx.voltage = &part::volts();
    static float offset_raw[ui::kOffsetItems];
    bridge::offsetRawView(uncorrected(), s, offset_raw);  // 보정 편집 화면의 센서 값
    ctx.offset_raw = offset_raw;
    ctx.log_rows = logRowsFor(now);
    ctx.revert_notice = g_revert_notice;
    i2cView().khz = static_cast<uint16_t>(sensors::i2cHz() / 1000);  // I2C 상태/설정 고른 속도
    const uint32_t t0 = micros();
    screen::drawPage(part::canvas(), ctx);
    const uint32_t t1 = micros();
    part::canvas().pushSprite(0, 0);
    if (part::menu().onGraphPage()) logGraphFrame(now, t1 - t0, micros() - t1);
  }
}

}  // namespace

void screenBegin() {
  g_canvas_ok = screen::createCanvas(part::canvas());
  Serial.printf("[tft] 4비트 16색 화면 버퍼 %s\n", g_canvas_ok ? "사용" : "실패 (화면 안 그림)");
}

void screenMarkDirty() { g_dirty = true; }
void screenSetBacklight(uint8_t v) { setBacklight(v); }
void screenSetRevertNotice(const char* version) { g_revert_notice = version; }
const char* screenRevertNotice() { return g_revert_notice; }

bool screenWakeForBlocking() {
  const bool was_off = !g_panel_awake;
  if (was_off) {
    setBacklight(0);
    part::lcd().wakeup();
    g_panel_awake = true;
  }
  return was_off;
}

void screenShowAfterBlocking(bool was_off) {
  if (was_off) delay(ui::BacklightRamp::kSettleMs);
  setBacklight(255);
  g_ramp.panelWoken();
  g_ramp.framePushed(0);
  g_ramp.settle(ui::BacklightRamp::kSettleMs + ui::BacklightRamp::kFadeMs);  // 바로 다 켜진 것으로
}

void screenOta(netio::OtaEvent ev, int percent, int error) {
  switch (ev) {
    case netio::OtaEvent::Start:
      // 화면이 꺼져 있으면 깨움 (상자를 그린 뒤 백라이트). 꺼짐 시간은 평소 규칙대로 (마지막 입력 기준)
      g_ota_fail_hold = false;
      screenWakeAndShowBlocking([] { screen::drawOtaBox(part::lcd(), screen::OtaPhase::Start, 0); });
      break;
    case netio::OtaEvent::Progress:
      screen::drawOtaBox(part::lcd(), screen::OtaPhase::Progress, percent);  // 10% 거르기는 함수 안
      break;
    case netio::OtaEvent::Done:
      screen::drawOtaBox(part::lcd(), screen::OtaPhase::Done, 100);  // 곧 재부팅
      break;
    case netio::OtaEvent::Failed:
      // Update.begin 실패는 Start 없이 옴 → 화면이 꺼져 있었으면 여기서 깨움
      screenWakeAndShowBlocking([error] { screen::drawOtaBox(part::lcd(), screen::OtaPhase::Failed, 0, error); });  // "오류 3 · 수신" (ota_error_t)
      g_ota_fail_hold = true;  // 1.5초 뒤 screenUpdate가 원래 화면을 다시 그림
      g_ota_fail_ms = millis();
      break;
  }
}

void screenUpdate(uint32_t now) {
  syncMenu(now);
  // 취침 모드 (REQ-UI-38·39): 허브 시각을 알 때만. 취침 중에는 항상 켜기 무시, 밝기는 취침 밝기
  const cfg::Config& conf = part::settings().config();
  const ui::SleepSchedule sched = ui::sleepScheduleOf(conf.ui);
  const bool sleeping = ui::inSleepWindow(sched, netio::epochNow(), conf.tz_offset_min);
  holdPanelConfirm(now);
  part::screenPower().update(now, sleeping);
  if (otaFailShowing(now)) return;

  // 원격 제어 screen_off (0.4.2): 정해진 시간 동안 패널·백라이트 끔 (화면을 누르면 끝)
  if (!part::screenPower().isOn() || remoteScreen() == 0) {
    panelOff();
    return;
  }
  panelOn();
  applyBrightness(conf, sched, sleeping, now);

  const uint32_t interval = inputPressed() ? kPressedRedrawMs : kRedrawMs;
  if (g_dirty || now - g_last_draw_ms >= interval) {
    // 상태가 바뀌어 다시 그리면 스냅샷도 새로, 누르는 중(50ms마다)·1초 주기는 1초 안 스냅샷을 그대로 (D7)
    const bool force = g_dirty && !inputPressed();
    g_dirty = false;
    g_last_draw_ms = now;
    drawFrame(conf, now, force);
    g_ramp.framePushed(millis());  // 깨운 뒤 첫 화면을 보냄 → 이제부터 안정 시간 (버퍼가 없어도 백라이트는 켬)
  } else if (g_canvas_ok) {
    // 전체 그리기 사이: 값 갱신 점만 (상태가 바뀐 점만 LCD에 바로, 사용자 2026-12-25)
    screen::beatRefresh(part::lcd(), beatView(millis()));
  }
}

}  // namespace app
