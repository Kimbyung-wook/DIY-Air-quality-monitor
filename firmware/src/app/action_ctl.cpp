#include "app/action_ctl.h"

#include <Arduino.h>
#include <Wire.h>

#include "app/clock_save_ctl.h"
#include "app/input_ctl.h"
#include "app/parts.h"
#include "app/remote_ctl.h"
#include "app/screen_ctl.h"
#include "app/snapshot_ctl.h"
#include "app/tft_ctl.h"
#include "config_offsets.h"
#include "config_tuning.h"
#include "display/screens.h"
#include "net/net.h"
#include "pins.h"
#include "sensors/arduino_sensors.h"
#include "storage/storage.h"
#include "temp_select.h"

namespace app {

namespace {

bool g_ota_running = false;  // OTA 받는 중 (Start ~ Done/Failed): 메뉴 재부팅을 막음
screen::I2cView g_i2c;

void regenerateToken() {
  part::settings().regenerateToken();
  netio::tokenChanged();
  netio::closePairing();  // 열린 허브 연결 창은 옛 토큰 기준이라 닫음 (DEC-SEC-06)
  Serial.println("[api] 토큰 재생성 → 허브 연결([허브 연결] 2초)을 다시 하거나 Edge 드라이버 설정에 다시 입력");
}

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
  const sensors::I2cScanResult r = part::hub().scanI2c();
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
  part::lcd().fillScreen(TFT_BLACK);
  part::lcd().setTextColor(TFT_WHITE);
  part::lcd().setFont(screen::fontLabel());
  part::lcd().setTextDatum(lgfx::middle_center);
  part::lcd().drawString("공장 초기화 중...", screen::kWidth / 2, screen::kHeight / 2);
  storage::factoryReset(part::settings().config().v5_offset_mv, part::settings().config().v33_offset_mv);
  delay(300);
  ESP.restart();
}

// 센서 기능 시작: 메뉴의 2초 누름에서만 부를 것 (REQ-SYS-05). 결과는 part::hub().functionsView()의 status
void startSensorAction(sensors::Action a) {
  const bool ok = part::hub().startAction(a, millis());
  Serial.printf("[func] action %d %s\n", static_cast<int>(a), ok ? "start" : "refused");
  screenMarkDirty();
}

// 점검 기록 메뉴 동작 뒤: 로그, 메뉴 상태를 바로 새로 (setDeviceStatus)
void logAction(const char* what, bool ok) {
  Serial.printf("[evlog] %s %s\n", what, ok ? "" : "(안 됨)");
  refreshSnapshot(millis(), true);
}

}  // namespace

void setOtaRunning(bool on) { g_ota_running = on; }
screen::I2cView& i2cView() { return g_i2c; }

// 메뉴 재부팅 (사용자 2026-12-25): [재부팅] 2초 누름에서만 옴. 설정은 바로 NVS에 저장하고 다시 시작
// (reset_reason "software" → 비정상 재시작으로 세지 않음: 워치독 수는 task_wdt·int_wdt·wdt만, storage::recordBoot).
// 그래프 기록은 구간이 끝날 때마다 이미 저장됨 (1분 점은 10개 묶음이라 아직 안 찬 묶음은 OTA·재시작 때처럼 빠짐)
void reboot() {
  if (g_ota_running) return;  // OTA 중에는 막음 (OTA 동안 loop가 막혀 보통 여기 안 옴)
  Serial.println("[reset] 메뉴 재부팅");
  part::lcd().fillScreen(TFT_BLACK);
  part::lcd().setTextColor(TFT_WHITE);
  part::lcd().setFont(screen::fontLabel());
  part::lcd().setTextDatum(lgfx::middle_center);
  part::lcd().drawString("재부팅 중...", screen::kWidth / 2, screen::kHeight / 2);
  part::settings().saveNow();
  part::evlog().flush(millis());
  saveClockNow();
  delay(300);
  ESP.restart();
}

void updateHeatFallback() {
  sensors::Readings r = part::hub().readings();
  r.state[sensors::kSht45] = sensors::State::Missing;
  const bridge::TempPick p =
      bridge::pickTemperature(r, part::settings().config().ui.temp_source_mode, part::settings().config().ui.ignore_mask);
  part::menu().setHeatFallback(p.source, !isnan(p.temp_c) && !isnan(p.rh));
}

void handleAction(const ui::Action& a) {
  const uint32_t now = millis();
  switch (a.type) {
    case ui::ActionType::SettingsChanged: {
      cfg::Config c = part::settings().config();
      c.ui = part::menu().settings();
      part::settings().change(c, false);
      break;
    }
    case ui::ActionType::OffsetsChanged: {
      cfg::Config c = part::settings().config();
      cfg::setOffsets(c, part::menu().offsets());
      part::settings().change(c, false);
      break;
    }
    case ui::ActionType::TuningChanged: {  // SCD41 간격만 ui 설정에 있음
      cfg::Config c = part::settings().config();
      c.ui = part::menu().settings();
      cfg::setTuning(c, part::menu().tuning());
      part::settings().change(c, false);
      break;
    }
    case ui::ActionType::RemoteChanged: {  // 원격 제어 허용/금지. 금지면 remotePoll이 다음 loop에 모두 되돌림
      cfg::Config c = part::settings().config();
      c.remote_mode = part::menu().remoteAllowed() ? cfg::kRemoteAllow : cfg::kRemoteDeny;
      part::settings().change(c, false);
      break;
    }
    case ui::ActionType::RemoteStop: remoteReleaseAll(now); break;
    // 화면 칩: 저장하고 재부팅 → 확인 화면 [유지]. 30초 안에 안 누르면 app/tft_ctl이 되돌림
    case ui::ActionType::ApplyPanel: tftRequestChange(a.panel.panel, a.panel.invert); break;
    case ui::ActionType::KeepPanel: tftConfirm(); break;
    case ui::ActionType::RunFrc: {
      // 확인 화면 [실행] 2초 누름에서만 옴
      const sensors::FrcRequest r = part::hub().forceRecalibration(static_cast<uint16_t>(a.frc_ppm), now);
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
    case ui::ActionType::RunTouchCal: inputRunTouchCalibration(); break;
    case ui::ActionType::FactoryReset: factoryReset(); break;
    case ui::ActionType::Reboot: reboot(); break;
    case ui::ActionType::RunSensorAction: startSensorAction(a.sensor); break;
    // 점검 기록 (사용자 2026-12-26): 안 되는 상태면 Logger가 false (화면이 버튼을 숨겨 보통 안 옴)
    case ui::ActionType::LogStart: logAction("시작", part::evlog().start(now)); break;
    case ui::ActionType::LogPause: logAction("중지", part::evlog().pause(now)); break;
    case ui::ActionType::LogResume: logAction("재시작", part::evlog().resume(now)); break;
    case ui::ActionType::LogStop: logAction("종료", part::evlog().stop(now)); break;
    case ui::ActionType::LogErase: logAction("삭제", part::evlog().erase(now)); break;  // 꺼짐에서 2초 누름만
    case ui::ActionType::SetClock:
      // 시각 설정 [저장]: settimeofday → 내부 타이머로 이어 감. 다음 허브 시각이 5초 넘게 다르면 허브로 (허브 우선)
      if (netio::setClockManual(a.epoch)) part::hub().setClock(netio::epochNow(), now);  // 세정 기록 일시도 (onHubTime과 같게)
      refreshSnapshot(now, true);
      break;
    default: break;
  }
}

// 동작 결과를 시리얼에 한 줄 (끝날 때 한 번)
void logSensorAction() {
  static sensors::ActionState last = sensors::ActionState::Idle;
  const sensors::ActionStatus& s = part::hub().actionStatus();
  if (s.state == last) return;
  last = s.state;
  if (s.state == sensors::ActionState::Done || s.state == sensors::ActionState::Failed) {
    Serial.printf("[func] action %d %s (%lu ms, detail 0x%04X)\n", static_cast<int>(s.action),
                  s.state == sensors::ActionState::Done ? "done" : "failed",
                  static_cast<unsigned long>(s.finished_ms - s.started_ms), static_cast<unsigned>(s.detail));
    screenMarkDirty();
  }
}

}  // namespace app
