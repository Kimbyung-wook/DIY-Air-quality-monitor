#include "app/ota_guard_ctl.h"

#include <Arduino.h>

#include "board.h"

#if AQ_HAS_OTA
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>

// Arduino 코어(esp32-hal-misc.c)의 weak 함수. 기본 false면 부팅하자마자 새 펌웨어를 확정해 버림
extern "C" bool verifyRollbackLater() { return true; }
#endif

namespace app {
namespace {
otag::Record g_rec;
otag::Gate g_gate;
bool g_pending = false;
const char* g_version = "";
const char* g_slot = "";

#if AQ_HAS_OTA
esp_timer_handle_t g_timer = nullptr;
void giveUp(void*) { esp_restart(); }  // 확인 전 재시작 → 부트로더가 이전 칸으로

void load() {
  Preferences p;
  if (!p.begin("aqota", true)) return;
  p.getString("cur", g_rec.current, sizeof g_rec.current);
  p.getString("prev", g_rec.previous, sizeof g_rec.previous);
  p.getString("trial", g_rec.trial, sizeof g_rec.trial);
  p.getString("rev", g_rec.reverted, sizeof g_rec.reverted);
  p.end();
}
void save() {
  Preferences p;
  if (!p.begin("aqota", false)) return;
  p.putString("cur", g_rec.current);
  p.putString("prev", g_rec.previous);
  p.putString("trial", g_rec.trial);
  p.putString("rev", g_rec.reverted);
  p.end();
}
#endif
}  // namespace

void otaGuardBegin(const char* version) {
  g_version = version;
#if AQ_HAS_OTA
  const esp_partition_t* run = esp_ota_get_running_partition();
  g_slot = run->label;
  esp_ota_img_states_t st;
  g_pending = esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY;
  if (g_pending) {
    esp_timer_create_args_t a = {};
    a.callback = giveUp;
    a.name = "ota-guard";
    if (esp_timer_create(&a, &g_timer) == ESP_OK) esp_timer_start_once(g_timer, otag::kGiveUpMs * 1000ULL);
  }
  load();
  if (otag::onBoot(&g_rec, version, g_pending)) save();
  Serial.printf("[ota-guard] %s %s%s%s%s\n", g_slot, version, g_pending ? ", 확인 전 (문제가 있으면 이전 펌웨어로)" : "",
                g_rec.reverted[0] ? ", 되돌린 펌웨어 " : "", g_rec.reverted);
#endif
}

void otaGuardConfirm() {
#if AQ_HAS_OTA
  if (!g_pending || esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return;
  g_pending = false;
  if (g_timer != nullptr) {
    esp_timer_stop(g_timer);
    esp_timer_delete(g_timer);
    g_timer = nullptr;
  }
  otag::onConfirm(&g_rec, g_version);
  save();
  Serial.println("[ota-guard] 새 펌웨어 확인됨");
#endif
}

void otaGuardPoll(uint32_t now_ms, bool wifi_wanted, bool wifi_connected) {
  if (g_pending && g_gate.ready(now_ms, wifi_wanted, wifi_connected)) otaGuardConfirm();
}

const char* otaSlot() { return g_slot; }
bool otaPending() { return g_pending; }
const otag::Record& otaRecord() { return g_rec; }

}  // namespace app
