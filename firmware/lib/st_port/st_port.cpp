// st_port.h 설명. 판정은 순수 함수, 공유 상태는 기기에서 FreeRTOS 임계 구역 (native는 그냥 변수)
#include "st_port.h"

#include <stdint.h>
#include <string.h>

#if defined(ARDUINO)
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
static portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;
#define AQ_LOCK() portENTER_CRITICAL(&g_mux)
#define AQ_UNLOCK() portEXIT_CRITICAL(&g_mux)
#else
#define AQ_LOCK() ((void)0)
#define AQ_UNLOCK() ((void)0)
#endif

extern "C" {

aq_st_time aq_st_judge_time(uint8_t clock_src, uint32_t epoch, uint32_t build_epoch) {
  if (clock_src == AQ_ST_CLOCK_NONE || epoch == 0) return AQ_ST_TIME_UNKNOWN;
  if (clock_src == AQ_ST_CLOCK_ESTIMATED) return AQ_ST_TIME_ESTIMATED;
  if (clock_src != AQ_ST_CLOCK_HUB && clock_src != AQ_ST_CLOCK_MANUAL && clock_src != AQ_ST_CLOCK_CLOUD &&
      clock_src != AQ_ST_CLOCK_NTP)
    return AQ_ST_TIME_UNKNOWN;
  if (build_epoch != 0 && epoch < build_epoch) return AQ_ST_TIME_BAD;
  return AQ_ST_TIME_OK;
}

aq_st_reason aq_st_judge(const aq_st_snapshot* s) {
  if (s == nullptr || !s->valid) return AQ_ST_WAIT_NO_SNAPSHOT;
  if (!s->wifi_enabled) return AQ_ST_WAIT_WIFI_OFF;
  if (s->radio_quiet) return AQ_ST_WAIT_RADIO_QUIET;
  if (s->setup_ap) return AQ_ST_WAIT_SETUP_AP;
  if (!s->sta_connected) return AQ_ST_WAIT_STA;
  return AQ_ST_READY;  // 시각은 막지 않음: SDK에는 aq_st_port_sdk_time, 틀리면 서버가 시각을 줌 (한 번 규칙)
}

aq_st_link aq_st_link_of(const aq_st_snapshot* s, aq_st_reason r) {
  if (r == AQ_ST_READY) return AQ_ST_LINK_READY;
  // 공유기에는 붙어 있지만 우리가 막는 경우 (설정 모드·시각): SDK에는 "IP 아직"으로 → SDK가 접속하지 않고 다시 시도
  if (s != nullptr && s->valid && s->wifi_enabled && !s->radio_quiet && s->sta_connected) return AQ_ST_LINK_NO_IP;
  return AQ_ST_LINK_DOWN;
}

const char* aq_st_reason_key(aq_st_reason r) {
  switch (r) {
    case AQ_ST_READY: return "ready";
    case AQ_ST_WAIT_NO_SNAPSHOT: return "no_snapshot";
    case AQ_ST_WAIT_WIFI_OFF: return "wifi_off";
    case AQ_ST_WAIT_RADIO_QUIET: return "radio_quiet";
    case AQ_ST_WAIT_SETUP_AP: return "setup_ap";
    case AQ_ST_WAIT_STA: return "wifi_disconnected";
    case AQ_ST_WAIT_TIME_UNKNOWN: return "time_unknown";
    case AQ_ST_WAIT_TIME_ESTIMATED: return "time_estimated";
    case AQ_ST_WAIT_TIME_BAD: return "time_bad";
  }
  return "?";
}

aq_st_fs_policy aq_st_fs_policy_of(const char* name) {
  if (name == nullptr) return AQ_ST_FS_DENY;
  // SDK 2.4 port/bsp/esp32/iot_bsp_nv_data_esp32.c의 이름 (IOT_NVD_*)
  static const char* const kPlain[] = {"WifiProvStatus", "IotAPSSID",  "IotAPBSSID", "IotAPAuthType", "IotAPHidden",
                                       "CloudProvStatus", "ServerURL", "ServerPort", "Label",         "MiscInfo"};
  static const char* const kDeny[] = {"PrivateKey", "PublicKey", "RootCert", "SubCert", "DeviceCert", "SerialNum"};
  if (strcmp(name, "IotAPPASS") == 0) return AQ_ST_FS_DROP;
  if (strcmp(name, "DeviceID") == 0) return AQ_ST_FS_SEALED;  // 클라우드 기기 ID: 계정과 이어지므로 감쌈
  for (const char* n : kDeny)
    if (strcmp(name, n) == 0) return AQ_ST_FS_DENY;
  for (const char* n : kPlain)
    if (strcmp(name, n) == 0) return AQ_ST_FS_PLAIN;
  return AQ_ST_FS_SEALED;  // 모르는 이름은 안전하게 감쌈
}

int aq_st_fs_name_ok(const char* name) {
  if (name == nullptr) return 0;
  const size_t n = strlen(name);
  return n >= 1 && n <= 15;
}

// ---- 공유 상태 ----
namespace {
aq_st_snapshot g_snap;
aq_st_reason g_last = AQ_ST_WAIT_NO_SNAPSHOT;
int32_t g_skew = 0;
uint32_t g_skew_n = 0;
int g_reboot = 0;
aq_st_crypt_fn g_seal = nullptr;
aq_st_crypt_fn g_open = nullptr;
}  // namespace

void aq_st_port_publish(const aq_st_snapshot* s) {
  if (s == nullptr) return;
  AQ_LOCK();
  g_snap = *s;
  g_snap.valid = 1;
  g_snap.ssid[sizeof g_snap.ssid - 1] = '\0';
  AQ_UNLOCK();
}

void aq_st_port_get(aq_st_snapshot* out) {
  if (out == nullptr) return;
  AQ_LOCK();
  *out = g_snap;
  AQ_UNLOCK();
}

aq_st_reason aq_st_port_last_reason(void) {
  AQ_LOCK();
  const aq_st_reason r = g_last;
  AQ_UNLOCK();
  return r;
}

void aq_st_port_set_last_reason(aq_st_reason r) {
  AQ_LOCK();
  g_last = r;
  AQ_UNLOCK();
}

void aq_st_port_note_server_time(int64_t server_epoch, uint32_t our_epoch) {
  int64_t d = static_cast<int64_t>(our_epoch) - server_epoch;
  if (d > INT32_MAX) d = INT32_MAX;
  if (d < INT32_MIN) d = INT32_MIN;
  AQ_LOCK();
  g_skew = static_cast<int32_t>(d);
  ++g_skew_n;
  AQ_UNLOCK();
}

int32_t aq_st_port_server_skew_s(void) {
  AQ_LOCK();
  const int32_t v = g_skew;
  AQ_UNLOCK();
  return v;
}

uint32_t aq_st_port_server_time_count(void) {
  AQ_LOCK();
  const uint32_t v = g_skew_n;
  AQ_UNLOCK();
  return v;
}

// ---- 서버 시각 한 번 규칙 ----
namespace {
constexpr uint32_t kFallbackFloor = 1700000000u;  // 2023-11-15 (빌드 날짜를 모를 때 아래 한계)
bool g_srv_armed = true;      // 이번 접속 시도에서 아직 안 받음
bool g_srv_again = false;     // 같은 시도에서 또 거절됨
bool g_srv_pending = false;   // 받았고 loop가 아직 우리 시계에 안 넣음
uint32_t g_srv_epoch = 0;
uint32_t g_srv_at_ms = 0;
uint32_t g_srv_taken = 0;
bool g_fake = false;          // 일부러 오래된 시각을 SDK에 보여 주는 중
uint32_t g_fake_epoch = 0;
}  // namespace

void aq_st_port_set_fake_time(uint32_t fake_epoch) {
  AQ_LOCK();
  g_fake = true;
  g_fake_epoch = fake_epoch;
  AQ_UNLOCK();
}

void aq_st_port_clear_fake_time(void) {
  AQ_LOCK();
  g_fake = false;
  AQ_UNLOCK();
}

int aq_st_port_fake_time_active(void) {
  AQ_LOCK();
  const bool v = g_fake;
  AQ_UNLOCK();
  return v ? 1 : 0;
}

int aq_st_server_time_valid(int64_t server_epoch, uint32_t build_epoch) {
  const int64_t lo = build_epoch != 0 ? build_epoch : kFallbackFloor;
  return server_epoch >= lo && server_epoch <= lo + static_cast<int64_t>(AQ_ST_SERVER_TIME_SPAN_S) &&
         server_epoch <= static_cast<int64_t>(UINT32_MAX);
}

aq_st_srv_result aq_st_port_offer_server_time(int64_t server_epoch, uint32_t build_epoch, uint32_t now_ms) {
  AQ_LOCK();
  g_fake = false;  // 서버가 답함 → 일부러 틀린 시각은 끝 (값이 이상해도)
  AQ_UNLOCK();
  if (!aq_st_server_time_valid(server_epoch, build_epoch)) return AQ_ST_SRV_INVALID;
  AQ_LOCK();
  aq_st_srv_result r;
  if (!g_srv_armed) {
    g_srv_again = true;
    r = AQ_ST_SRV_AGAIN;
  } else {
    g_srv_armed = false;
    g_srv_pending = true;
    g_srv_epoch = static_cast<uint32_t>(server_epoch);
    g_srv_at_ms = now_ms;
    ++g_srv_taken;
    r = AQ_ST_SRV_TAKEN;
  }
  AQ_UNLOCK();
  return r;
}

void aq_st_port_arm_server_time(void) {
  AQ_LOCK();
  g_srv_armed = true;
  g_srv_again = false;
  AQ_UNLOCK();
}

int aq_st_port_peek_server_time(uint32_t now_ms, uint32_t* epoch_now) {
  AQ_LOCK();
  const bool p = g_srv_pending;
  const uint32_t e = g_srv_epoch + (now_ms - g_srv_at_ms) / 1000u;
  AQ_UNLOCK();
  if (p && epoch_now != nullptr) *epoch_now = e;
  return p ? 1 : 0;
}

void aq_st_port_clear_server_time(void) {
  AQ_LOCK();
  g_srv_pending = false;
  AQ_UNLOCK();
}

int aq_st_port_server_time_again(void) {
  AQ_LOCK();
  const bool v = g_srv_again;
  AQ_UNLOCK();
  return v ? 1 : 0;
}

uint32_t aq_st_port_server_time_taken(void) {
  AQ_LOCK();
  const uint32_t v = g_srv_taken;
  AQ_UNLOCK();
  return v;
}

uint32_t aq_st_port_sdk_time(uint32_t our_epoch, uint32_t build_epoch, uint32_t now_ms) {
  uint32_t e = 0;
  if (aq_st_port_peek_server_time(now_ms, &e)) return e;  // 받은 서버 시각 (loop가 아직 안 넣음)
  AQ_LOCK();
  const bool fake = g_fake;
  const uint32_t fe = g_fake_epoch;
  AQ_UNLOCK();
  if (fake) return fe;                                    // 일부러 오래된 시각 (한 번만)
  const uint32_t floor = build_epoch != 0 ? build_epoch : kFallbackFloor;
  if (our_epoch >= floor) return our_epoch;               // 우리 시계 (확정·추정)
  return floor + now_ms / 1000u;                          // 모름: 빌드 날짜 + 켠 뒤 초 (JWT 시각이 앞으로 가게)
}

void aq_st_port_request_reboot(int kind) {
  AQ_LOCK();
  if (g_reboot == 0) g_reboot = kind;
  AQ_UNLOCK();
}

int aq_st_port_take_reboot(void) {
  AQ_LOCK();
  const int k = g_reboot;
  g_reboot = 0;
  AQ_UNLOCK();
  return k;
}

void aq_st_port_set_crypto(aq_st_crypt_fn seal, aq_st_crypt_fn open) {
  AQ_LOCK();
  g_seal = seal;
  g_open = open;
  AQ_UNLOCK();
}

aq_st_crypt_fn aq_st_port_seal_fn(void) {
  AQ_LOCK();
  const aq_st_crypt_fn f = g_seal;
  AQ_UNLOCK();
  return f;
}

aq_st_crypt_fn aq_st_port_open_fn(void) {
  AQ_LOCK();
  const aq_st_crypt_fn f = g_open;
  AQ_UNLOCK();
  return f;
}

void aq_st_port_reset(void) {
  AQ_LOCK();
  memset(&g_snap, 0, sizeof g_snap);
  g_last = AQ_ST_WAIT_NO_SNAPSHOT;
  g_skew = 0;
  g_skew_n = 0;
  g_reboot = 0;
  g_seal = nullptr;
  g_open = nullptr;
  g_srv_armed = true;
  g_srv_again = false;
  g_srv_pending = false;
  g_srv_epoch = 0;
  g_srv_at_ms = 0;
  g_srv_taken = 0;
  g_fake = false;
  g_fake_epoch = 0;
  AQ_UNLOCK();
}

}  // extern "C"
