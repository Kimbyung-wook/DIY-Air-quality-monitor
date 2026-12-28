// HTTP API 백엔드 (api::Backend): 스냅숏·기기 정보·설정·FRC·허브 시각·허브 연결 (main.cpp에서 분리, 리팩토링 C9)
#pragma once

#include <stdint.h>

#include "api.h"
#include "evlog.h"
#include "app/settings_ctl.h"
#include "sensor_hub.h"
#include "snapshot.h"
#include "storage/storage.h"
#include "ui_logic.h"  // HubLink
#include "voltage_history.h"
#include "voltage_raw.h"

namespace app {

class ApiBackend : public api::Backend {
 public:
  using CollectFn = ui::Snapshot (*)(uint32_t now_ms);  // API·기록용 스냅숏 (데모 값 없음)
  using NotifyFn = void (*)();                          // 화면 다시 그리기

  ApiBackend(SettingsCtl& settings, sensors::SensorHub& hub, const storage::BootInfo& boot, ui::HubLink& hub_link,
             CollectFn collect, NotifyFn redraw)
      : settings_(settings), hub_(hub), boot_(boot), hub_link_(hub_link), collect_(collect), redraw_(redraw) {}

  void snapshot(ui::Snapshot* s) override;
  void info(api::InfoExtra* x) override;
  const cfg::Config& config() override { return settings_.config(); }
  void applyConfig(const cfg::Config& c, bool flush) override { settings_.change(c, flush); }
  bool wantHubTime(const char* remote_ip) override;
  api::FrcStart runFrc(int ppm) override;
  bool onHubTime(uint32_t epoch) override;
  void onPaired(const char* ip) override;
  bool i2cLog(bool has_since, uint32_t since, uint32_t now_ms, api::I2cLogPage* p) override;
  void onStatusPolled(const char* ip) override;
  bool voltage(bool has_since, uint32_t since, uint32_t now_ms, api::VoltagePage* p) override;
  bool voltageRaw(uint32_t since, uint32_t now_ms, api::VoltageRawPage* p) override;
  bool evLog(bool has_from, uint32_t from, api::EvLogPage* p) override;
  api::ControlResult control(const remote::Request& req, uint32_t now_ms, api::ControlReply* out) override;

  const evlog::Logger* ev_logger = nullptr;  // 점검 기록 (main이 부팅 때 이어 줌, 없으면 /api/log 404)
  const power::VoltageHistory* volts = nullptr;  // 전압 그래프 기록 (main이 이어 줌, 없으면 /api/voltage 404)
  const power::VoltageRaw* volt_raw = nullptr;  // 0.1초 표본 (없으면 ?raw= 404)
  uint32_t hist_iram_bytes = 0;  // 그래프 점 버퍼 중 IRAM에 잡힌 바이트 (main이 부팅 때 채움, 0.3.2)

 private:
  SettingsCtl& settings_;
  sensors::SensorHub& hub_;
  const storage::BootInfo& boot_;
  ui::HubLink& hub_link_;
  CollectFn collect_;
  NotifyFn redraw_;
};

}  // namespace app
