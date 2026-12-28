#include "app/ota_guard_ctl.h"

#include <Arduino.h>

#include "board.h"

#if AQ_HAS_OTA
#include <Preferences.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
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
bool g_reverted_now = false;
const char* g_version = "";
const char* g_slot = "";
char g_notice[otag::kVerLen] = "";

#if AQ_HAS_OTA
constexpr uint32_t kHeap8 = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;  // net.cpp·Snapshot free_heap과 같은 힙
esp_timer_handle_t g_timer = nullptr;
wifi_event_id_t g_ev_id = 0;
volatile bool g_wifi_seen = false;  // Wi-Fi 이벤트 작업에서 씀 → loop에서 Gate로 옮김
bool g_own_scan = false;            // 우리가 시작한 검색 (끝나면 결과를 지움)
uint32_t g_scan_ms = 0;
bool g_scan_tried = false;
uint32_t g_last_log_ms = 0;

void giveUp(void*) { esp_restart(); }  // 확인 전 재시작 → 부트로더가 이전 칸으로

void onWifiEvent(arduino_event_id_t id, arduino_event_info_t info) {
  otag::WifiEv ev = otag::WifiEv::Other;
  uint32_t x = 0;
  switch (id) {
    case ARDUINO_EVENT_WIFI_STA_CONNECTED: ev = otag::WifiEv::Connected; break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP: ev = otag::WifiEv::GotIp; break;
    case ARDUINO_EVENT_WIFI_SCAN_DONE:
      ev = otag::WifiEv::ScanDone;
      x = info.wifi_scan_done.status;
      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      ev = otag::WifiEv::Disconnected;
      x = info.wifi_sta_disconnected.reason;
      break;
    default: return;
  }
  if (otag::wifiEvidence(ev, x)) g_wifi_seen = true;
}

void load() {
  Preferences p;
  if (!p.begin("aqota", true)) return;
  p.getString("cur", g_rec.current, sizeof g_rec.current);
  p.getString("prev", g_rec.previous, sizeof g_rec.previous);
  p.getString("trial", g_rec.trial, sizeof g_rec.trial);
  p.getString("rev", g_rec.reverted, sizeof g_rec.reverted);
  g_rec.notice = p.getBool("note", false);
  p.end();
}
void save() {
  Preferences p;
  if (!p.begin("aqota", false)) return;
  p.putString("cur", g_rec.current);
  p.putString("prev", g_rec.previous);
  p.putString("trial", g_rec.trial);
  p.putString("rev", g_rec.reverted);
  p.putBool("note", g_rec.notice);
  p.end();
}

// 3분 타이머. 못 만들면 한 번 더, 그래도 안 되면 바로 재시작 → 이전 펌웨어 (지켜 줄 장치 없이 확인 전 펌웨어를 돌리지 않음.
// setup 맨 앞이라 메모리가 가장 넉넉할 때 = 여기서 실패하면 펌웨어나 코어가 잘못된 것)
void startGiveUpTimer() {
  esp_timer_create_args_t a = {};
  a.callback = giveUp;
  a.name = "ota-guard";
  for (int i = 0; i < 2; ++i) {
    if (g_timer == nullptr && esp_timer_create(&a, &g_timer) != ESP_OK) g_timer = nullptr;
    if (g_timer != nullptr && esp_timer_start_once(g_timer, otag::kGiveUpMs * 1000ULL) == ESP_OK) return;
  }
  Serial.println("[ota-guard] 타이머를 못 만듦 → 이전 펌웨어로 재시작");
  Serial.flush();
  esp_restart();
}

// 증거가 아직 없을 때만 따로 무선 검색 (비동기). net.cpp와 부딪히지 않게:
//   설정 모드(포털이 검색을 직접 함)·무선 끔(원격 wifi_quiet: 검색하면 STA를 다시 켜 버림)·연결됨이면 안 함,
//   검색이 이미 돌고 있으면 안 함. 접속 시도 중이라 실패(WIFI_SCAN_FAILED)하면 다음 차례에 다시
void maybeScan(uint32_t now_ms, bool connected, bool radio_off, bool ap_active) {
  if (g_own_scan) {
    const int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;
    g_own_scan = false;
    if (!ap_active) WiFi.scanDelete();  // 결과 메모리 반환 (포털이 열렸으면 포털 것이 됨)
    return;
  }
  if (connected || radio_off || ap_active || now_ms < otag::kScanAfterMs) return;
  if (g_scan_tried && now_ms - g_scan_ms < otag::kScanEveryMs) return;
  if ((WiFi.getMode() & WIFI_MODE_STA) == 0) return;
  if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) return;
  g_scan_tried = true;
  g_scan_ms = now_ms;
  g_own_scan = WiFi.scanNetworks(true, false) == WIFI_SCAN_RUNNING;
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
    startGiveUpTimer();
    g_ev_id = WiFi.onEvent(onWifiEvent);
  }
  load();
  if (otag::onBoot(&g_rec, version, g_pending, &g_reverted_now)) save();
  if (g_rec.notice) snprintf(g_notice, sizeof g_notice, "%s", g_rec.reverted);
  Serial.printf("[ota-guard] %s %s%s%s%s\n", g_slot, version, g_pending ? ", 확인 전 (3분 안에 확정 못 하면 이전 펌웨어로)" : "",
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
  if (g_ev_id != 0) {
    WiFi.removeEvent(g_ev_id);
    g_ev_id = 0;
  }
  if (g_own_scan && WiFi.scanComplete() != WIFI_SCAN_RUNNING) WiFi.scanDelete();
  g_own_scan = false;
  otag::onConfirm(&g_rec, g_version);
  g_notice[0] = '\0';
  save();
  Serial.println("[ota-guard] 새 펌웨어 확인됨");
#endif
}

void otaGuardPoll(uint32_t now_ms, bool wifi_wanted, bool wifi_connected, bool radio_off, bool ap_active) {
#if AQ_HAS_OTA
  if (!g_pending) return;
  if (wifi_connected || g_wifi_seen) g_gate.wifiProven();
  if (wifi_wanted && !g_gate.wifiOk()) maybeScan(now_ms, wifi_connected, radio_off, ap_active);
  const uint32_t free_heap = heap_caps_get_free_size(kHeap8);
  const uint32_t largest = heap_caps_get_largest_free_block(kHeap8);
  const bool mem = otag::memoryOk(free_heap, largest);
  if (g_gate.ready(now_ms, mem, wifi_wanted)) {
    otaGuardConfirm();
    return;
  }
  if (now_ms - g_last_log_ms >= 10000) {  // 10초마다 한 줄 (확인 전 3분 동안만)
    g_last_log_ms = now_ms;
    Serial.printf("[ota-guard] 확인 중: 힙 %lu/%lu %s, Wi-Fi %s, 정상 %lu초\n", static_cast<unsigned long>(free_heap),
                  static_cast<unsigned long>(largest), mem ? "OK" : "부족",
                  !wifi_wanted ? "끔" : g_gate.wifiOk() ? "OK" : "확인 전",
                  static_cast<unsigned long>(g_gate.heldMs(now_ms) / 1000));
  }
#else
  (void)now_ms; (void)wifi_wanted; (void)wifi_connected; (void)radio_off; (void)ap_active;
#endif
}

const char* otaSlot() { return g_slot; }
bool otaPending() { return g_pending; }
const otag::Record& otaRecord() { return g_rec; }
bool otaRevertedThisBoot() { return g_reverted_now; }

const char* otaTakeRevertNotice() {
#if AQ_HAS_OTA
  if (g_notice[0] == '\0' || !g_rec.notice) return nullptr;
  g_rec.notice = false;
  save();
  return g_notice;
#else
  return nullptr;
#endif
}

}  // namespace app
