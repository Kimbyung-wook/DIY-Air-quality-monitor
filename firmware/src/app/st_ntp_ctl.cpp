// st_ntp_ctl.h 설명. 서버 이름은 이 파일에만 (직결 빌드 AQ_ST_DIRECT에서만 들어감)
#include "app/st_ntp_ctl.h"

#if defined(AQ_ST_DIRECT) && AQ_ST_DIRECT

#include <Arduino.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/netdb.h>
#include <lwip/sockets.h>
#include <string.h>

#include "st_ntp.h"

namespace app {
namespace stntpio {

namespace {
const char* const kServers[] = {"time.kriss.re.kr", "pool.ntp.org"};  // 한국표준과학연구원 → 공용 풀
constexpr uint32_t kTaskStack = 4096;  // getaddrinfo + UDP

portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;
volatile bool g_busy = false;
int g_result = 0;  // 1 성공, -1 실패, 0 없음
uint32_t g_epoch = 0;
uint32_t g_at_ms = 0;
int g_server = -1;
uint32_t g_build = 0;
double g_mono_s = 0, g_ref_s = 0;  // 밀림 학습 표본
bool g_sample = false;

struct Sample {
  bool ok = false;
  double mono_s = 0, ref_s = 0;
};

uint32_t nowMs() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }

// 서버 하나: DNS → UDP 보냄 → kReplyTimeoutMs 안에 같은 주소·포트에서 온 48바이트 검사
bool askOne(const char* host, uint32_t build, uint32_t* epoch, Sample* sample) {
  struct addrinfo hints;
  memset(&hints, 0, sizeof hints);
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_DGRAM;
  struct addrinfo* res = nullptr;
  if (lwip_getaddrinfo(host, "123", &hints, &res) != 0 || res == nullptr) {
    Serial.printf("[ntp] %s 이름 못 찾음\n", host);
    return false;
  }
  struct sockaddr_in to;
  memcpy(&to, res->ai_addr, sizeof to);
  lwip_freeaddrinfo(res);
  const int s = lwip_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (s < 0) return false;
  struct timeval tv;
  tv.tv_sec = stntp::kReplyTimeoutMs / 1000;
  tv.tv_usec = (stntp::kReplyTimeoutMs % 1000) * 1000;
  lwip_setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  const uint32_t hi = esp_random(), lo = esp_random();
  uint8_t pkt[stntp::kPacketLen];
  stntp::buildRequest(pkt, hi, lo);
  bool ok = false;
  const int64_t sent_us = esp_timer_get_time();
  if (lwip_sendto(s, pkt, sizeof pkt, 0, reinterpret_cast<struct sockaddr*>(&to), sizeof to) == sizeof pkt) {
    const uint32_t t0 = nowMs();
    while (nowMs() - t0 < stntp::kReplyTimeoutMs) {
      struct sockaddr_in from;
      socklen_t fl = sizeof from;
      const int n = lwip_recvfrom(s, pkt, sizeof pkt, 0, reinterpret_cast<struct sockaddr*>(&from), &fl);
      const int64_t got_us = esp_timer_get_time();
      if (n < 0) break;  // 시간 초과
      if (from.sin_addr.s_addr != to.sin_addr.s_addr || from.sin_port != to.sin_port) continue;  // 다른 곳에서 온 것
      double frac = 0;
      const stntp::Check c = stntp::parse(pkt, static_cast<size_t>(n), hi, lo, build, epoch, &frac);
      if (c == stntp::Check::Ok) {
        ok = true;
        sample->mono_s = got_us / 1e6;
        sample->ok = stntp::driftRef(*epoch, frac, static_cast<uint32_t>(got_us - sent_us), &sample->ref_s);
      } else {
        Serial.printf("[ntp] %s 응답 버림: %s\n", host, stntp::checkKey(c));
      }
      break;
    }
  }
  lwip_close(s);
  if (!ok) Serial.printf("[ntp] %s 실패\n", host);
  return ok;
}

void task(void*) {
  uint32_t build;
  portENTER_CRITICAL(&g_mux);
  build = g_build;
  portEXIT_CRITICAL(&g_mux);
  int result = -1, server = -1;
  uint32_t epoch = 0, at = 0;
  Sample sample;
  for (int i = 0; i < static_cast<int>(sizeof kServers / sizeof kServers[0]); ++i) {
    if (askOne(kServers[i], build, &epoch, &sample)) {
      at = nowMs();
      result = 1;
      server = i;
      break;
    }
  }
  portENTER_CRITICAL(&g_mux);
  g_result = result;
  g_epoch = epoch;
  g_at_ms = at;
  g_server = server;
  g_sample = result > 0 && sample.ok;
  g_mono_s = sample.mono_s;
  g_ref_s = sample.ref_s;
  g_busy = false;
  portEXIT_CRITICAL(&g_mux);
  vTaskDelete(nullptr);
}
}  // namespace

bool begin(uint32_t build_epoch) {
  portENTER_CRITICAL(&g_mux);
  if (g_busy) {
    portEXIT_CRITICAL(&g_mux);
    return false;
  }
  g_busy = true;
  g_result = 0;
  g_build = build_epoch;
  portEXIT_CRITICAL(&g_mux);
  if (xTaskCreate(task, "aq_ntp", kTaskStack, nullptr, tskIDLE_PRIORITY + 1, nullptr) != pdPASS) {
    portENTER_CRITICAL(&g_mux);
    g_busy = false;
    g_result = -1;  // 메모리 없음 = 실패로 침 (간격을 늘려 다시)
    portEXIT_CRITICAL(&g_mux);
  }
  return true;
}

int poll(uint32_t now_ms, uint32_t* epoch_now) {
  (void)now_ms;
  portENTER_CRITICAL(&g_mux);
  const bool busy = g_busy;
  const int r = g_result;
  const uint32_t e = g_epoch, at = g_at_ms;
  if (!busy && r != 0) g_result = 0;  // 한 번만 꺼냄
  portEXIT_CRITICAL(&g_mux);
  if (busy || r == 0) return 0;
  if (r > 0 && epoch_now != nullptr) *epoch_now = e + (nowMs() - at) / 1000u;
  return r;
}

bool driftSample(double* mono_s, double* ref_s) {
  portENTER_CRITICAL(&g_mux);
  const bool ok = g_sample;
  g_sample = false;  // 한 번만
  *mono_s = g_mono_s;
  *ref_s = g_ref_s;
  portEXIT_CRITICAL(&g_mux);
  return ok;
}

const char* lastServer() { return g_server >= 0 ? kServers[g_server] : ""; }

}  // namespace stntpio
}  // namespace app

#endif  // AQ_ST_DIRECT
