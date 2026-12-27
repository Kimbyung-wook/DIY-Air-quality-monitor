#include "app/tft_ctl.h"

#include <Arduino.h>

#include "app/settings_ctl.h"
#include "tft_choice.h"

#ifndef AQ_TFT_INVERT_FLIP
#define AQ_TFT_INVERT_FLIP 0
#endif

namespace app {

namespace {
SettingsCtl* g_s = nullptr;
void (*g_reboot)() = nullptr;
bool g_waiting = false;
uint32_t g_start_ms = 0;

void saveAndReboot(const cfg::Config& c, const char* why) {
  g_s->change(c, true);
  g_s->saveNow();
  Serial.printf("[tft] %s → 화면 칩 %d, invert %d, 재부팅\n", why, c.tft_panel, c.tft_invert);
  if (g_reboot != nullptr) g_reboot();
}
}  // namespace

void tftBegin(SettingsCtl* settings, void (*reboot)(), uint32_t now_ms) {
  g_s = settings;
  g_reboot = reboot;
  g_waiting = settings->config().tft_try == 2;  // SettingsCtl::load의 cfg::tftBoot가 Trying이면 2
  g_start_ms = now_ms;
  if (g_waiting) Serial.printf("[tft] 새 화면 설정 시험: %lu초 안에 [유지]가 없으면 되돌림\n",
                               static_cast<unsigned long>(cfg::kTftConfirmMs / 1000));
}

bool tftRequestChange(int panel, int invert) {
  if (g_s == nullptr) return false;
  cfg::Config c = g_s->config();
  if (!cfg::tftRequest(&c, panel, invert)) return false;
  saveAndReboot(c, "화면 설정 바꿈");
  return true;
}

bool tftConfirmWaiting() { return g_waiting; }

uint32_t tftConfirmLeftS(uint32_t now_ms) { return g_waiting ? cfg::tftConfirmLeftS(g_start_ms, now_ms) : 0; }

void tftConfirm() {
  if (!g_waiting || g_s == nullptr) return;
  g_waiting = false;
  cfg::Config c = g_s->config();
  cfg::tftConfirm(&c);
  g_s->change(c, true);
  g_s->saveNow();
  Serial.println("[tft] 새 화면 설정 유지");
}

void tftPoll(uint32_t now_ms) {
  if (!g_waiting || g_s == nullptr || cfg::tftConfirmLeftS(g_start_ms, now_ms) > 0) return;
  g_waiting = false;
  cfg::Config c = g_s->config();
  cfg::tftRevert(&c);
  saveAndReboot(c, "확인 없음 (30초) → 되돌림");
}

void tftResetAuto() {
  if (g_s == nullptr) return;
  cfg::Config c = g_s->config();
  g_waiting = false;
  if (!cfg::tftResetAuto(&c)) {
    Serial.println("[tft] 이미 자동");
    return;
  }
  saveAndReboot(c, "시리얼 tft auto");
}

bool tftPanelLocked() {
#if defined(AQ_TFT_FORCE_ST7789) || defined(AQ_TFT_FORCE_ILI9341)
  return true;
#else
  return false;
#endif
}

bool tftInvertLocked() { return AQ_TFT_INVERT_FLIP != 0; }

}  // namespace app
