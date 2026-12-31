// mDNS·OTA (net.cpp에서 나눔, 리팩토링 3단계)
// OTA (REQ-NET-14·SEC-04, DEC-SEC-04·NET-07): 비밀번호 = API 토큰, 토큰이 없으면 열지 않음.
// 업로드 동안 loop가 막혀 화면·센서 읽기·HTTP가 멈춤 (SEN68·SCD41은 센서 쪽에서 계속 측정), loop 워치독은 끔
#include <Arduino.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>

#include "board.h"  // AQ_HAS_OTA: 본 보드 NodeMCU-32S는 partitions_aq_4mb.csv 앱 칸 두 개로 1 (DEC-NET-07)
#include "net/net_shared.h"

namespace netio {

namespace detail {

bool g_services_up = false;  // mDNS·OTA (연결되면 시작, Wi-Fi 끔이면 멈춤 B11)

}  // namespace detail

using namespace detail;

namespace {

bool g_ota_advertised = false;  // mDNS _arduino._tcp 광고 (mDNS를 다시 시작하면 다시)
// ArduinoOTA는 begin 뒤나 비밀번호를 한 번 정한 뒤에는 setPassword가 무시됨 → 토큰이 바뀌면 객체를 새로 만든다
ArduinoOTAClass* g_ota = nullptr;
// OTA 중 loop 워치독을 우리가 껐는지 (0.3.2). ArduinoOTA는 Update.begin 실패(메모리 부족 등) 때 onStart 없이
// onError를 부름 → 끄지 않은 워치독을 다시 켜면 esp_task_wdt_add 실패 ("Failed to add loop task to WDT")
bool g_ota_wdt_off = false;
OtaListener g_ota_listener = nullptr;  // B10 (0.3.4): 화면 안내 상자 (main.cpp가 이어 줌)

void otaRestoreWdt() {
  if (!g_ota_wdt_off) return;
  g_ota_wdt_off = false;
  enableLoopWDT();
}

void startOta() {
  if (!AQ_HAS_OTA) return;
  if (g_ota != nullptr) {
    g_ota->end();
    delete g_ota;
    g_ota = nullptr;
  }
  const char* tok = g_host->config().token;
  if (tok[0] == '\0') {
    Serial.println("[ota] API 토큰이 없어 OTA를 열지 않음");
    return;
  }
  g_ota = new ArduinoOTAClass();
  g_ota->setHostname(g_host_name);
  g_ota->setMdnsEnabled(false);  // mDNS는 startServices에서 시작함
  g_ota->setPassword(tok);
  g_ota->onStart([]() {
    disableLoopWDT();  // 업로드 동안 loop가 막힘
    g_ota_wdt_off = true;
    Serial.println("[ota] 시작");
    if (g_ota_listener != nullptr) g_ota_listener(OtaEvent::Start, 0, 0);
  });
  g_ota->onProgress([](unsigned int done, unsigned int total) {
    static unsigned last = 101;
    const unsigned pct = total ? static_cast<unsigned>(static_cast<uint64_t>(done) * 100 / total) : 0;
    if (pct / 10 != last / 10 || done == 0) Serial.printf("[ota] %u%%\n", pct);
    last = pct;
    if (g_ota_listener != nullptr) g_ota_listener(OtaEvent::Progress, static_cast<int>(pct), 0);
  });
  g_ota->onEnd([]() {
    otaRestoreWdt();
    Serial.println("[ota] 끝, 재부팅");
    if (g_ota_listener != nullptr) g_ota_listener(OtaEvent::Done, 100, 0);
  });
  g_ota->onError([](ota_error_t e) {
    otaRestoreWdt();
    if (e == OTA_AUTH_ERROR) {
      // 인증 실패 (틀린 토큰): 화면 상자 안 띄움 — 같은 LAN 다른 기기가 두드리기만 해도 화면이 깜빡이지 않게. 로그·횟수만
      static uint32_t auth_fails = 0;
      ++auth_fails;
      Serial.printf("[ota] 인증 실패 (부팅 뒤 %lu번)\n", static_cast<unsigned long>(auth_fails));
      return;
    }
    if (g_ota_listener != nullptr) g_ota_listener(OtaEvent::Failed, 0, static_cast<int>(e));
    // 1 시작 = Update.begin 실패: 대개 4KB 버퍼 malloc 실패 (일반 RAM 부족). 그때 8비트 힙을 같이 남김
    Serial.printf("[ota] 오류 %d (0 인증, 1 시작, 2 연결, 3 수신, 4 끝), 8비트 힙 %u B, 가장 큰 블록 %u B\n",
                  static_cast<int>(e), static_cast<unsigned>(heap_caps_get_free_size(kHeap8)),
                  static_cast<unsigned>(heap_caps_get_largest_free_block(kHeap8)));
  });
  g_ota->begin();
  if (!g_ota_advertised) {  // _arduino._tcp 광고 (비밀번호 있음), mDNS를 시작할 때마다 한 번
    MDNS.enableArduino(3232, true);
    g_ota_advertised = true;
  }
  Serial.println("[ota] 준비 (포트 3232, 비밀번호 = API 토큰)");
}

}  // namespace

namespace detail {

void startServices() {
  g_services_up = true;
  // 시각은 인터넷 NTP를 쓰지 않고 허브가 /api/subscribe로 준다 (DEC-NET-02, setClockFromHub)
  if (MDNS.begin(g_host_name)) {
    MDNS.setInstanceName(g_host_name);  // 서비스 인스턴스 이름도 aqmon-xxxx (DEC-NET-04)
    MDNS.addService("aqmon", "tcp", 80);
    MDNS.addServiceTxt("aqmon", "tcp", "id", static_cast<const char*>(g_id));
    MDNS.addServiceTxt("aqmon", "tcp", "fw", g_fw);
    MDNS.addServiceTxt("aqmon", "tcp", "api", "/api/status");
    Serial.printf("[net] mDNS %s.local, _aqmon._tcp id=%s\n", g_host_name, g_id);
  }
  if (!AQ_HAS_OTA) {
    Serial.println("[ota] 이 빌드는 OTA 없음 (앱 칸 하나)");
  } else {
    startOta();
  }
}

// Wi-Fi 끔 (B11): OTA·mDNS 멈춤 (HTTP 서버는 그대로: 무선이 꺼지면 요청이 안 오고, 설정 모드 AP에서는 포털).
// 다시 연결되면 loop가 startServices로 다시 시작. OTA 중에는 loop가 막혀 여기에 오지 않음
void stopServices() {
  if (!g_services_up) return;
  g_services_up = false;
  if (g_ota != nullptr) {
    g_ota->end();
    delete g_ota;
    g_ota = nullptr;
  }
  MDNS.end();
  g_ota_advertised = false;
  Serial.println("[net] mDNS·OTA 끔");
}

void otaHandle() {
  if (g_ota != nullptr) g_ota->handle();
}

}  // namespace detail

void tokenChanged() {
  // 토큰 재생성·첫 생성: 새 비밀번호로 OTA를 다시 연다 (ArduinoOTA는 한 번 정한 비밀번호를 setPassword로 못 바꿈)
  if (AQ_HAS_OTA && g_services_up) startOta();
}

void setOtaListener(OtaListener fn) { g_ota_listener = fn; }

}  // namespace netio
