// st_port_glue.h 설명
#if defined(AQ_ST_DIRECT) && AQ_ST_DIRECT

#include "app/st_port_glue.h"

#include <Arduino.h>
#include <WiFi.h>
#include <string.h>

#include "net/net.h"
#include "net_logic.h"
#include "st_port.h"
#include "storage/storage.h"

static_assert(static_cast<uint8_t>(net::ClockSource::Manual) == AQ_ST_CLOCK_MANUAL &&
                  static_cast<uint8_t>(net::ClockSource::Hub) == AQ_ST_CLOCK_HUB &&
                  static_cast<uint8_t>(net::ClockSource::Estimated) == AQ_ST_CLOCK_ESTIMATED &&
                  static_cast<uint8_t>(net::ClockSource::Cloud) == AQ_ST_CLOCK_CLOUD &&
                  static_cast<uint8_t>(net::ClockSource::Ntp) == AQ_ST_CLOCK_NTP,
              "net::ClockSource and aq_st_clock_src order");

namespace app {

void stPortBegin() { aq_st_port_set_crypto(storage::sealSt, storage::openSt); }

bool stPortPoll(uint32_t now_ms, bool wifi_enabled) {
  static const uint32_t kBuildEpoch = net::buildDateEpoch(__DATE__);
  const netio::Status& ns = netio::status();
  aq_st_snapshot s;
  memset(&s, 0, sizeof s);
  s.valid = 1;
  s.wifi_enabled = wifi_enabled ? 1 : 0;
  s.radio_quiet = netio::radioQuiet() ? 1 : 0;
  s.setup_ap = ns.ap_active ? 1 : 0;
  s.sta_connected = ns.connected ? 1 : 0;
  if (ns.connected) {
    s.rssi = static_cast<int8_t>(ns.rssi);
    strncpy(s.ssid, ns.ssid, sizeof s.ssid - 1);
    const uint8_t* b = WiFi.BSSID();
    if (b != nullptr) memcpy(s.bssid, b, sizeof s.bssid);
    s.ip = static_cast<uint32_t>(WiFi.localIP());
  }
  WiFi.macAddress(s.mac);
  s.clock_src = static_cast<uint8_t>(ns.clock_source);
  s.epoch = ns.epoch;
  s.build_epoch = kBuildEpoch;
  aq_st_port_publish(&s);
  // 서버 시각 (접속 시도마다 한 번만 받음, lib/st_port): 우리 시계에 넣고 (출처 Cloud, 허브가 오면 허브 우선) 비움
  uint32_t srv = 0;
  if (aq_st_port_peek_server_time(now_ms, &srv)) {
    netio::setClockFromCloud(srv);
    aq_st_port_clear_server_time();
  }
  return aq_st_port_take_reboot() != 0;
}

}  // namespace app

#endif  // AQ_ST_DIRECT
