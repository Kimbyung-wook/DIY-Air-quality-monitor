// netio::Host 구현: 네트워크 쪽(포털·OTA·푸시)이 설정을 읽고, 포털 저장만 정해진 함수로 바꾼다 (리팩토링 C9)
#pragma once

#include "app/settings_ctl.h"
#include "net/net.h"

namespace app {

class NetHost : public netio::Host {
 public:
  explicit NetHost(SettingsCtl& settings) : settings_(settings) {}
  const cfg::Config& config() override { return settings_.config(); }
  void setWifiCredentials(const char* ssid, const char* pass) override;
  bool ensureToken() override { return settings_.ensureToken(); }

 private:
  SettingsCtl& settings_;
};

}  // namespace app
