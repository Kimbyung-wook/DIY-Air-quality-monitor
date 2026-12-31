// Wi-Fi 연결·설정 모드 (AP·캡티브 포털·포털 저장)·원격 제어 무선 잠깐 끔 (net.cpp에서 나눔, 리팩토링 3단계)
#include <Arduino.h>
#include <WiFi.h>
#include <esp_random.h>

#include "net/net_shared.h"

namespace netio {

namespace detail {

DNSServer g_dns;
net::WifiLogic g_logic;
net::SecretReveal g_reveal;  // AP 비밀번호·QR 1분 표시

}  // namespace detail

using namespace detail;

namespace {

uint32_t g_last_scan_ms = 0;
char g_portal_msg[96] = "";
// 포털 페이지 버퍼 6KB: 설정 모드에 들어갈 때 malloc, 나갈 때 free (평소에는 RAM을 차지하지 않음, D5)
constexpr size_t kPortalPageSize = 6144;
char* g_page = nullptr;

void connectSta() {
  const cfg::Config& c = g_host->config();
  if (c.wifi_ssid[0] == '\0') return;
  Serial.printf("[wifi] %s 연결 시도\n", c.wifi_ssid);
  WiFi.disconnect(false, false);
  WiFi.begin(c.wifi_ssid, c.wifi_pass[0] ? c.wifi_pass : nullptr);  // 무선이 꺼져 있었으면 STA를 다시 켬 (B11)
  WiFi.setSleep(true);  // 모뎀 절전 (WIFI_OFF 뒤에도 같게)
}

uint32_t hwRandom() { return esp_random(); }

void startAp() {
  // WPA2 + 열 때마다 새 무작위 숫자 8자리 (DEC-SEC-01). NVS에 저장하지 않음
  net::makeApPassword(hwRandom, g_st.ap_pass);
  g_reveal.show(millis());
  // 기존 STA 연결은 유지. Wi-Fi 끔(B11)이면 AP만 (설정 모드 동안만 무선 켬)
  WiFi.mode(g_logic.enabled() ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(g_st.ap_name, g_st.ap_pass);  // 접속이 없으면 10분 뒤 닫힘 (설정이 있을 때)
  g_dns.start(53, "*", WiFi.softAPIP());
  WiFi.scanNetworks(true);
  g_last_scan_ms = millis();
  if (g_page == nullptr) g_page = static_cast<char*>(malloc(kPortalPageSize));
  if (g_page == nullptr) Serial.println("[wifi] 설정 모드 HTML 버퍼 malloc 실패 → 다음 요청에 다시");
  g_st.ap_active = true;
  Serial.printf("[wifi] 설정 모드 %s, http://%s\n", g_st.ap_name, WiFi.softAPIP().toString().c_str());
}

void stopAp() {
  g_dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  g_st.ap_active = false;
  free(g_page);
  g_page = nullptr;
  g_reveal.hide();
  memset(g_st.ap_pass, 0, sizeof g_st.ap_pass);
  Serial.println("[wifi] 설정 모드 닫음");
}

}  // namespace

namespace detail {

void apply(uint8_t cmd) {
  if (cmd & net::kCmdStartAp) startAp();
  if (cmd & net::kCmdStopAp) stopAp();
  if (cmd & net::kCmdConnect) connectSta();
  if (cmd & (net::kCmdStaOff | net::kCmdRadioOff)) {  // Wi-Fi 끔 (B11): 서비스 멈추고 STA 끊기
    stopServices();
    WiFi.disconnect(false, false);
  }
  if (cmd & net::kCmdRadioOff) {
    WiFi.mode(WIFI_OFF);
    Serial.println("[wifi] 끔 (설정)");
  } else if (cmd & net::kCmdStaOff) {
    Serial.println("[wifi] 끔 (설정), 설정 모드 끝나면 무선도 끔");
  }
}

void servePortal() {
  g_logic.onPortalActivity(millis());
  const int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED || (n >= 0 && millis() - g_last_scan_ms > 30000)) {
    WiFi.scanDelete();
    WiFi.scanNetworks(true);
    g_last_scan_ms = millis();
  }
  // 스캔 결과는 IDF 기록(wifi_ap_record_t)에서 SSID를 char[33]로 한 번만 복사 (WiFi.SSID(i) String 없음, D5)
  constexpr int kMaxNets = 20;
  net::ScanEntry nets[kMaxNets];
  static char names[kMaxNets][33];
  int k = 0;
  for (int i = 0; i < n && k < kMaxNets; ++i) {
    const auto* rec = static_cast<const wifi_ap_record_t*>(WiFi.getScanInfoByIndex(i));
    if (rec == nullptr || rec->ssid[0] == 0) continue;  // 숨은 SSID
    memcpy(names[k], rec->ssid, sizeof names[k] - 1);
    names[k][sizeof names[k] - 1] = '\0';
    nets[k].ssid = names[k];
    nets[k].rssi = rec->rssi;
    nets[k].open = rec->authmode == WIFI_AUTH_OPEN;
    ++k;
  }
  if (g_page == nullptr) g_page = static_cast<char*>(malloc(kPortalPageSize));
  if (g_page == nullptr) {
    g_server.send(503, "text/plain; charset=utf-8", "memory low, retry");
    Serial.println("[wifi] 설정 모드 HTML 버퍼 없음 → 503");
    return;
  }
  const size_t len = net::buildPortalPage(nets, k, g_st.ap_name, g_host->config().wifi_ssid,
                                          n == WIFI_SCAN_RUNNING ? "공유기 찾는 중… 잠시 뒤 새로고침" : g_portal_msg,
                                          g_page, kPortalPageSize);
  g_server.send_P(200, "text/html; charset=utf-8", g_page, len);  // 버퍼 그대로 (String 복사 없음)
}

void handleSave() {
  g_logic.onPortalActivity(millis());
  const String ssid = g_server.arg("ssid"), pass = g_server.arg("pass");
  if (!cfg::validSsid(ssid.c_str()) || !cfg::validPass(pass.c_str())) {
    snprintf(g_portal_msg, sizeof g_portal_msg, "SSID는 1~32자, 비밀번호는 없음 또는 8~63자");
    servePortal();
    return;
  }
  g_host->ensureToken();  // API 토큰은 최초 설정 때 생성, Wi-Fi만 바꿀 때는 유지
  g_host->setWifiCredentials(ssid.c_str(), pass.c_str());  // 토큰과 함께 바로 NVS에 저장
  g_server.send(200, "text/html; charset=utf-8",
                "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'>"
                "<p>저장했습니다. 측정기가 다시 시작해 새 Wi-Fi에 연결합니다.</p>");
  Serial.printf("[wifi] 새 설정 저장 (%s) → 2초 뒤 재시작\n", g_host->config().wifi_ssid);
  g_restart_pending = true;
  g_restart_at = millis() + 2000;
}

}  // namespace detail

bool canRadioQuiet() { return g_logic.enabled() && !g_st.ap_active; }

bool radioQuiet() { return g_quiet; }

bool setRadioQuiet(bool on) {
  if (on == g_quiet) return true;
  if (on) {
    if (!canRadioQuiet()) return false;
    stopServices();
    WiFi.disconnect(false, false);
    WiFi.mode(WIFI_OFF);
    g_quiet = true;
    g_st.connected = false;
    g_st.rssi = 0;
    snprintf(g_st.ip, sizeof g_st.ip, "--");
    Serial.println("[wifi] 원격 제어: 무선 잠깐 끔");
    return true;
  }
  g_quiet = false;
  WiFi.mode(WIFI_STA);
  connectSta();  // 연결되면 loop가 startServices
  Serial.println("[wifi] 원격 제어: 무선 다시 켬");
  return true;
}

void requestSetup(uint32_t now_ms) {
  g_portal_msg[0] = '\0';
  apply(g_logic.requestSetup(now_ms));
}

void showSecret(uint32_t now_ms) {
  if (g_st.ap_active) g_reveal.show(now_ms);
}

void stopSetup() { apply(g_logic.requestStopSetup()); }

void reconnect(uint32_t now_ms) { apply(g_logic.requestReconnect(now_ms)); }

}  // namespace netio
