// src/net 안에서만 쓰는 공용 상태 (net.cpp에서 나눔, 리팩토링 3단계). 바깥은 net/net.h만
//   net.cpp       시작·loop·허브 연결 창·푸시 큐·상태
//   net_wifi.cpp  Wi-Fi 연결·설정 모드(AP·포털)·무선 잠깐 끔
//   net_web.cpp   웹 서버(API·웹 화면·포털 경로)·제한 시간 송신·허브 푸시 송신
//   net_ota.cpp   mDNS·OTA
//   net_clock.cpp 시각 출처 (허브·서버·NTP·화면·저장)
#pragma once

#include <DNSServer.h>
#include <WebServer.h>
#include <esp_heap_caps.h>

#include "net/net.h"

namespace netio {
namespace detail {

// WebServer는 연결을 하나씩만 잡고, 요청을 안 보내는 연결을 5초(HTTP_MAX_DATA_WAIT) 기다림. 브라우저는 안 쓸 연결을 미리
// 여는 일이 있어 그동안 허브(제한 시간 5초)와 다른 휴대폰이 밀림 → 기다리는 연결이 또 있으면 1초 뒤 놓아 줌.
// 판정과 허브 폴링·구독에 영향 없는 근거는 net::dropIdleConn (test_net). OTA는 다른 소켓(UDP 3232 + 기기가 여는 TCP)이라 무관
class Server : public WebServer {
 public:
  explicit Server(int port) : WebServer(port) {}
  void dropIdle() {
    if (_currentStatus != HC_WAIT_READ) return;
    const uint32_t waited = millis() - _statusChange;
    if (waited < net::kIdleConnMs) return;  // 대부분 여기서 끝남 (소켓 호출 없음)
    if (!net::dropIdleConn(waited, _currentClient.available() > 0, _server.hasClient())) return;
    _currentClient = WiFiClient();  // 닫힘
    _currentStatus = HC_NONE;
  }
};

extern char g_id[5];
extern char g_host_name[11];
extern Host* g_host;
extern api::Service* g_api;
extern const char* g_fw;
extern Server g_server;
extern DNSServer g_dns;
extern net::WifiLogic g_logic;
extern net::PushQueue g_push;
extern net::SecretReveal g_reveal;
extern Status g_st;
extern bool g_services_up;
extern net::ClockKeeper g_clock;
extern bool g_restart_pending;
extern bool g_quiet;
extern uint32_t g_restart_at;
// 8비트 힙 = malloc·Wi-Fi·lwIP·OTA가 쓰는 내부 RAM (IRAM 32비트 전용 힙 제외, 0.3.2)
constexpr uint32_t kHeap8 = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;

// net_wifi.cpp
void apply(uint8_t cmd);  // WifiLogic 명령 비트 (net::kCmd*) 실행
void servePortal();
void handleSave();
// net_web.cpp
void startServer();  // 헤더 모으기·모든 경로 핸들러·서버 시작
bool sendPush(const net::PushEvent& e);
// net_ota.cpp
void startServices();
void stopServices();
void otaHandle();  // OTA가 열려 있으면 처리

}  // namespace detail
}  // namespace netio
