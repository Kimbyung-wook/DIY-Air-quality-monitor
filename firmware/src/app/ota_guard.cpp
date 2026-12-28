// ota_guard.h 설명
#if defined(AQ_OTA_GUARD) && AQ_OTA_GUARD

#include "app/ota_guard.h"

#include <Arduino.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>

// Arduino 코어(esp32-hal-misc.c, C)의 weak 함수: true면 부팅하자마자 확인 처리하지 않음
extern "C" bool verifyRollbackLater() { return true; }

namespace app {
namespace {
constexpr uint32_t kMinUpMs = 90000;
constexpr uint32_t kWifiHoldMs = 60000;
constexpr uint64_t kGiveUpUs = 300ULL * 1000000ULL;
bool g_pending = false;
uint32_t g_wifi_since = 0;  // 0 = 끊김
esp_timer_handle_t g_timer = nullptr;

void giveUp(void*) { esp_restart(); }  // 확인 전 재시작 → 부트로더가 이전 앱으로
}  // namespace

void otaGuardBegin() {
  esp_ota_img_states_t st;
  const esp_partition_t* run = esp_ota_get_running_partition();
  g_pending = esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY;
  if (!g_pending) return;
  Serial.printf("[ota-guard] %s: 확인 전. 문제가 있으면 이전 펌웨어로 돌아감\n", run->label);
  esp_timer_create_args_t a = {};
  a.callback = giveUp;
  a.name = "ota-guard";
  if (esp_timer_create(&a, &g_timer) == ESP_OK) esp_timer_start_once(g_timer, kGiveUpUs);
}

bool otaPending() { return g_pending; }

void otaGuardPoll(uint32_t now_ms, bool wifi_connected) {
  if (!g_pending) return;
  if (!wifi_connected) {
    g_wifi_since = 0;
    return;
  }
  if (g_wifi_since == 0) g_wifi_since = now_ms | 1;
  if (now_ms < kMinUpMs || now_ms - g_wifi_since < kWifiHoldMs) return;
  if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return;
  g_pending = false;
  if (g_timer != nullptr) {
    esp_timer_stop(g_timer);
    esp_timer_delete(g_timer);
    g_timer = nullptr;
  }
  Serial.println("[ota-guard] 새 펌웨어 확인됨");
}
}  // namespace app

#endif  // AQ_OTA_GUARD
