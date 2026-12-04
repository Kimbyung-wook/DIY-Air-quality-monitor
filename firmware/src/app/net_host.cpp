#include "app/net_host.h"

#include <stdio.h>

namespace app {

void NetHost::setWifiCredentials(const char* ssid, const char* pass) {
  cfg::Config c = settings_.config();
  snprintf(c.wifi_ssid, sizeof c.wifi_ssid, "%s", ssid);
  snprintf(c.wifi_pass, sizeof c.wifi_pass, "%s", pass);
  settings_.change(c, true);
  settings_.saveNow();  // 곧 재시작하므로 바로 NVS에
}

}  // namespace app
