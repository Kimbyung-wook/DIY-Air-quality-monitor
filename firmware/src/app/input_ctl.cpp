#include "app/input_ctl.h"

#include <Arduino.h>

#include "app/action_ctl.h"
#include "app/parts.h"
#include "app/remote_ctl.h"
#include "app/screen_ctl.h"
#include "app/snapshot_ctl.h"
#include "app/tft_ctl.h"
#include "board.h"
#include "display/screens.h"
#include "graph_history.h"
#include "st/st_direct.h"  // SmartThings 직결 (DEC-NET-15): 직결 빌드 AQ_ST_DIRECT에서만 내용 있음
#include "storage/storage.h"
#include "touch_gesture.h"

namespace app {

namespace {

constexpr uint32_t kTouchPollMs = 10;
constexpr uint32_t kBootHoldMs = 2000;

touch::GestureDetector g_gesture;
uint32_t g_last_touch_poll_ms = 0;
bool g_swallow = false;  // 화면을 켜는 데 쓴 누름: 손을 뗄 때까지 메뉴에 넘기지 않음
uint32_t g_boot_down_ms = 0;
bool g_boot_down = false;
bool g_boot_wait_release = false;  // 터치 보정 뒤 BOOT를 뗄 때까지 무시 (loop를 막지 않음)

screen::TouchView touchView(uint32_t now) {
  screen::TouchView t;
  t.down = g_gesture.isPressed() && !g_gesture.moved() && !g_swallow;
  t.x = g_gesture.pressX();
  t.y = g_gesture.pressY();
  if (t.down && g_gesture.holdPending() && part::menu().isHoldButton(t.x, t.y))
    t.hold = static_cast<float>(g_gesture.heldMs(now)) / touch::kLongPressMs;
  return t;
}

}  // namespace

void inputBegin() {
  uint16_t cal[8];
  if (storage::loadTouchCal(cal)) {
    part::lcd().setTouchCalibrate(cal);
    Serial.print("[touch] NVS 보정값 사용:");
    for (uint16_t v : cal) Serial.printf(" %u", v);
    Serial.println();
  } else {
    Serial.println("[touch] 저장된 보정값 없음 → 메뉴 > 터치 보정 또는 BOOT 2초 (지금은 기본 범위)");
  }
}

void inputRunTouchCalibration() {
  Serial.println("[touch] 4점 보정 시작");
  disableLoopWDT();  // calibrateTouch는 사용자가 누를 때까지 막음
  screenWakeAndShowBlocking([] {
    part::lcd().fillScreen(TFT_BLACK);
    part::lcd().setTextColor(TFT_WHITE);
    part::lcd().setFont(screen::fontLabel());
    part::lcd().setTextDatum(lgfx::middle_center);
    part::lcd().drawString("화살표 끝을 차례로 누르세요", screen::kWidth / 2, screen::kHeight / 2);
  });
  uint16_t cal[8];
  part::lcd().calibrateTouch(cal, TFT_WHITE, TFT_BLACK, 20);
  storage::saveTouchCal(cal);
  enableLoopWDT();
  Serial.print("[touch] 보정값 저장:");
  for (uint16_t v : cal) Serial.printf(" %u", v);
  Serial.println();
  g_gesture = touch::GestureDetector();
  part::screenPower().onUserInput(millis());
  screenMarkDirty();
}

// 터치 → 화면 켜짐, 화면이 켜져 있으면 메뉴로 (10ms마다)
void pollTouch(uint32_t now) {
  if (now - g_last_touch_poll_ms < kTouchPollMs) return;
  g_last_touch_poll_ms = now;

  int32_t x = 0, y = 0;
  const bool touched = part::lcd().getTouch(&x, &y) > 0;  // T_IRQ(PIN_TOUCH_IRQ)가 HIGH면 SPI를 읽지 않음
  const bool was_pressed = g_gesture.isPressed();
  const touch::Event ev = g_gesture.update(touched, x, y, now);
  const bool pressed = g_gesture.isPressed();

  if (pressed) {
    // 첫 누름에서 화면이 꺼져 있었으면 켜기만 (REQ-UI-28). 누르는 동안 유지 타이머 연장
    if (part::screenPower().onUserInput(now) && !was_pressed) g_swallow = true;
  }
  if (pressed != was_pressed) screenMarkDirty();  // 눌림 색 표시·해제
  if (part::menu().tick(now, pressed)) screenMarkDirty();  // 메인 복귀 (B1)·끌기 관성 (B3): onTouch보다 먼저

  if (g_swallow) {
    if (!pressed) g_swallow = false;  // 뗄 때 나온 Tap도 버림
    return;
  }
  if (screenRevertNotice() != nullptr) {  // 되돌림 안내가 떠 있으면 누름은 닫기에만 (아래 화면은 안 건드림)
    if (ev.type == touch::EventType::Tap) {
      screenSetRevertNotice(nullptr);
      screenMarkDirty();
    }
    return;
  }
  // 그래프 시간 이동 한계와 새 점 (REQ-UI-51). 끄는 중 새 점이 들어와도 그래프가 안 튀게 터치를 읽을 때마다 (DEC-UI-43)
  if (recorder() != nullptr)
    for (int p = 0; p < ui::kPeriodCount; ++p)
      part::menu().setGraphAvailable(p, static_cast<int>(recorder()->size(p)), recorder()->pushed(p));
  for (int p = 0; p < ui::kVoltPeriodCount; ++p) part::menu().setVoltAvailable(p, part::volts().size(p), part::volts().pushed(p));
  if (ev.type != touch::EventType::None) {
    // 그래프 끌기: 점 하나 못 미치게 움직인 Drag는 다시 그리지 않음 (한 장 약 45ms, 터치 읽기를 막지 않게).
    // 첫 Drag는 다시 그림: 기록이 짧아 못 움직이면 안내를 띄움 (DEC-UI-44)
    const bool graph_drag = ev.type == touch::EventType::Drag && !ev.first && part::menu().onGraphPage();
    const int off_before = part::menu().graphOffset();
    handleAction(part::menu().onTouch(ev));
    if (!graph_drag || part::menu().graphOffset() != off_before) screenMarkDirty();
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
    inputRunTouchCalibration();
    g_boot_wait_release = true;
    return;
  }
  g_boot_down = down;
}

void pollSerial() {
#if defined(AQ_ST_DIRECT) && AQ_ST_DIRECT
  static char line[160];  // 직결: 'st set server_url ssl://...' 한 줄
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
#if defined(AQ_ST_DIRECT) && AQ_ST_DIRECT
    if (strncmp(line, "st ", 3) == 0) {  // SmartThings 직결 (st set·show·clear·start·stop·status)
      st_direct::command(line + 3);
      memset(line, 0, sizeof line);  // 개인키 줄이 남지 않게
      continue;
    }
#endif
    float v = 0;
    if (sscanf(line, "v5 %f", &v) == 1 || sscanf(line, "v33 %f", &v) == 1) {
      const bool five = line[1] == '5';
      power::Channel& ch5 = five ? part::v5() : part::v33();
      if (ch5.calibrateTo(v)) {
        cfg::Config c = part::settings().config();
        (five ? c.v5_offset_mv : c.v33_offset_mv) = ch5.offsetMv();  // 잰 값 − 보정 전 값
        part::settings().change(c, true);
        Serial.printf("[vsense] %s 보정 오프셋 %+d mV\n", five ? "5V" : "3.3V", ch5.offsetMv());
      } else {
        Serial.println("[vsense] 보정 실패 (지금 값 없음 또는 500 mV 넘게 다름)");
      }
#if defined(AQ_ST_DIRECT) && AQ_ST_DIRECT
    } else if (strcmp(line, "reboot") == 0) {  // 시리얼 재부팅 (직결 등록 값을 넣은 뒤 등)
      reboot();
#endif
    } else if (strcmp(line, "tft auto") == 0) {
      tftResetAuto();
    } else if (strcmp(line, "hist-erase") == 0) {
      storage::historyErase();
      Serial.println("[hist] 기록 파일 지움 (재부팅하면 빈 그래프)");
    }
  }
}

// 원격 제어 화면 (0.4.2): screen_on 동안 꺼지지 않게, screen_off 동안 화면을 누르면 끝 (눌림은 메뉴에 안 감)
void pollRemoteScreen(uint32_t now) {
  const int s = remoteScreen();
  if (s == 1) part::screenPower().onUserInput(now);
  if (s == 0 && g_gesture.isPressed()) {
    remoteEnd(remote::kScreen, now);
    g_swallow = true;
  }
}

bool inputPressed() { return g_gesture.isPressed(); }
screen::TouchView inputTouchView(uint32_t now) { return touchView(now); }
void inputIgnoreUntilRelease(uint32_t now) { g_gesture.ignoreUntilRelease(now); }

}  // namespace app
