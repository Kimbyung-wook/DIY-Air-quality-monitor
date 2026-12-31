#include "net/net.h"

#include <Arduino.h>
#include <WiFi.h>

#include "net/net_shared.h"

namespace netio {

namespace detail {

char g_id[5] = "";
char g_host_name[11] = "aqmon";
Host* g_host = nullptr;
api::Service* g_api = nullptr;
const char* g_fw = "?";
net::PushQueue g_push;
Status g_st;
bool g_restart_pending = false;
bool g_quiet = false;  // 원격 제어 wifi_quiet (무선 잠깐 끔)
uint32_t g_restart_at = 0;

}  // namespace detail

using namespace detail;

namespace {

RestartHook g_before_restart = nullptr;  // 포털 저장 재시작 직전 (마지막 시각 저장)
constexpr uint32_t kStatusRefreshMs = 1000;
uint32_t g_status_ms = 0;    // Status의 느린 칸(IP·RSSI·SSID)을 마지막으로 채운 시각 (D2)
bool g_status_init = false;

bool hasCreds() { return g_host->config().wifi_ssid[0] != '\0'; }

}  // namespace

void begin(Host* host, api::Backend* backend, const char* fw_version) {
  g_host = host;
  static api::Service service(backend);
  g_api = &service;
  g_fw = fw_version;
  uint8_t mac[6];
  WiFi.macAddress(mac);
  net::apName(mac, g_st.ap_name);
  net::deviceId(mac, g_id);
  net::deviceHostname(mac, g_host_name);
  snprintf(g_st.mac, sizeof g_st.mac, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4],
           mac[5]);

  WiFi.persistent(false);  // Wi-Fi 설정은 우리 NVS(aqcfg)에만
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(g_host_name);
  WiFi.setSleep(true);  // 모뎀 절전
  WiFi.setAutoReconnect(true);

  startServer();

  apply(g_logic.begin(hasCreds(), millis(), host->config().ui.wifi_enabled));
}

void loop(uint32_t now_ms) {
  if (g_restart_pending && static_cast<int32_t>(now_ms - g_restart_at) >= 0) {
    if (g_before_restart != nullptr) g_before_restart();
    ESP.restart();
  }
  if (g_quiet) return;  // 원격 제어 wifi_quiet: 무선이 꺼진 동안 연결 재시도·푸시·서버 안 함 (Status는 끌 때 정함)

  // Wi-Fi 켬·끔 (B11): 설정(메뉴·API)이 바뀌면 따라감
  const cfg::Config& conf = g_host->config();
  if (conf.ui.wifi_enabled != g_logic.enabled()) apply(g_logic.setEnabled(conf.ui.wifi_enabled, now_ms));
  // Wi-Fi 끔이면 연결 안 됨 → Status connected false·ip "--"·rssi 0 (화면 Wi-Fi 줄, B11)
  const bool up = g_logic.enabled() && WiFi.status() == WL_CONNECTED;
  apply(g_logic.poll(hasCreds(), up, now_ms));
  if (g_st.ap_active) g_dns.processNextRequest();
  g_server.dropIdle();
  g_server.handleClient();

  if (up && !g_services_up) startServices();
  otaHandle();

  // Status (D2): IP·RSSI·SSID는 연결 상태가 바뀔 때와 1초마다만 (화면도 1초마다 다시 그림).
  // IP는 IPAddress 네 바이트로 바로 써서 String을 만들지 않음. 나머지 칸은 값 읽기뿐이라 매번
  if (!g_status_init || up != g_st.connected || now_ms - g_status_ms >= kStatusRefreshMs) {
    g_status_init = true;
    g_status_ms = now_ms;
    g_st.connected = up;
    g_st.rssi = up ? WiFi.RSSI() : 0;
    if (up) {
      const IPAddress a = WiFi.localIP();
      snprintf(g_st.ip, sizeof g_st.ip, "%u.%u.%u.%u", static_cast<unsigned>(a[0]), static_cast<unsigned>(a[1]),
               static_cast<unsigned>(a[2]), static_cast<unsigned>(a[3]));
    } else {
      snprintf(g_st.ip, sizeof g_st.ip, "--");
    }
    snprintf(g_st.ssid, sizeof g_st.ssid, "%s", g_host->config().wifi_ssid);
  }
  g_st.ap_active = g_logic.setupActive();
  g_st.ap_seconds_left = g_logic.apSecondsLeft(hasCreds(), now_ms);
  g_st.ap_secret_visible = g_st.ap_active && g_reveal.visible(now_ms);
  g_st.ap_secret_seconds = g_st.ap_secret_visible ? g_reveal.secondsLeft(now_ms) : 0;
  g_st.epoch = epochNow();
  g_st.time_synced = g_st.epoch != 0 && !g_clock.estimated();  // 추정은 확정 아님 (API: 드라이버가 시각을 다시 줌)
  g_st.time_estimated = g_st.epoch != 0 && g_clock.estimated();
  g_st.pair_seconds_left = g_api->pairing().secondsLeft(now_ms);
  g_st.pair_done = g_api->pairing().recentlyPaired(now_ms);

  if (!cfg::hubActive(conf)) {  // 허브 연결 끔 (B11) 또는 SmartThings 직결만 (2026-12-28): 대기 중인 이벤트도 버림, 허브 연결 창도 닫음
    if (g_push.size() > 0) g_push.clear();
    closePairing();
  } else if (const net::PushEvent* e = g_push.due(now_ms)) {
    g_push.result(sendPush(*e), now_ms);
  }
}

void openPairing(uint32_t now_ms) {
  if (!cfg::hubActive(g_host->config())) return;  // 허브 연결 끔 (B11): /api/pair도 거부되므로 열지 않음
  g_api->pairing().open(now_ms);
  g_st.pair_seconds_left = g_api->pairing().secondsLeft(now_ms);
  g_st.pair_done = false;
  Serial.println("[api] 허브 연결 대기 2분 (POST /api/pair 한 번)");
}

void closePairing() {
  if (!g_api->pairing().isOpen(millis())) return;
  g_api->pairing().close();
  g_st.pair_seconds_left = 0;
  Serial.println("[api] 허브 연결 대기 닫음");
}

void push(const char* event, const char* value, uint32_t ts_s, uint32_t now_ms) {
  const cfg::Config& c = g_host->config();
  if (c.hub_host[0] == '\0' || !cfg::hubActive(c)) return;  // 허브 연결 끔이면 보내지 않음 (B11)
  g_push.push(event, value, ts_s, now_ms);
}

const Status& status() { return g_st; }

const char* deviceId() { return g_id; }

const char* hostname() { return g_host_name; }

void setBeforeRestart(RestartHook fn) { g_before_restart = fn; }

}  // namespace netio
