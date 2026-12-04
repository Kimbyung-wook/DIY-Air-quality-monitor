#include "app/api_backend.h"

#include <Arduino.h>
#include <WiFi.h>
#include <string.h>

#include "info_bridge.h"
#include "net/net.h"
#include "net_logic.h"  // resetReasonKey

namespace app {

void ApiBackend::snapshot(ui::Snapshot* s) { *s = collect_(millis()); }

void ApiBackend::info(api::InfoExtra* x) {
  const cfg::Config& c = settings_.config();
  x->reset_reason = net::resetReasonKey(boot_.reason);
  x->boot_count = boot_.boot_count;
  x->brownout_count = boot_.brownout_count;
  x->watchdog_count = boot_.watchdog_count;
  static char mac[18];
  snprintf(mac, sizeof mac, "%s", WiFi.macAddress().c_str());
  x->mac = mac;
  x->device_id = netio::deviceId();
  x->hostname = netio::hostname();
  x->hub_registered = c.hub_host[0] != '\0';
  // FRC 결과·팬 세정 기록·센서 통신 통계 (lib/bridge/info_bridge.h, REQ-NET-09·REQ-SEN-16)
  bridge::fillInfoFromHub(hub_, x);
  x->tz_offset_min = c.tz_offset_min;
}

api::FrcStart ApiBackend::runFrc(int ppm) {
  const api::FrcStart r = bridge::toFrcStart(hub_.forceRecalibration(static_cast<uint16_t>(ppm), millis()));
  if (r == api::FrcStart::Accepted) Serial.printf("[frc] API 요청 %d ppm 시작\n", ppm);
  return r;
}

bool ApiBackend::onHubTime(uint32_t epoch) {
  const bool set = netio::setClockFromHub(epoch);
  // 시계가 이미 맞아도 세정 기록 쪽에는 알림 (시각 전 세정의 일시를 거꾸로 채움, DES-SEN-05)
  hub_.setClock(netio::epochNow(), millis());
  return set;
}

void ApiBackend::onPaired(const char* ip) {
  Serial.printf("[api] 허브 연결: %s 에 토큰을 건넴 (창 닫음)\n", ip);
  redraw_();  // 토큰 화면에 "허브에 연결됨"
}

void ApiBackend::onStatusPolled(const char* ip) {
  const cfg::Config& c = settings_.config();
  if (c.hub_host[0] == '\0' || strcmp(ip, c.hub_host) == 0) hub_link_.onPoll(millis());
}

}  // namespace app
