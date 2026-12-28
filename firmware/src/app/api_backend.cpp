#include "app/api_backend.h"

#include "app/remote_ctl.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <string.h>

#include "evlog_bridge.h"
#include "info_bridge.h"
#include "app/clock_drift_ctl.h"
#include "app/ota_guard_ctl.h"
#include "net/net.h"
#include "net_logic.h"  // resetReasonKey
#include "sensors/arduino_sensors.h"  // i2cHz

namespace app {

void ApiBackend::snapshot(ui::Snapshot* s) { *s = collect_(millis()); }

void ApiBackend::info(api::InfoExtra* x) {
  const cfg::Config& c = settings_.config();
  x->reset_reason = net::resetReasonKey(boot_.reason);
  x->boot_count = boot_.boot_count;
  x->brownout_count = boot_.brownout_count;
  x->watchdog_count = boot_.watchdog_count;
  clockDriftInfo(x);
  x->ota_slot = otaSlot();
  x->ota_pending = otaPending();
  x->ota_previous = otaRecord().previous;
  x->ota_reverted = otaRecord().reverted;
  x->mac = netio::status().mac;  // netio::begin에서 한 번 만든 "48:AF:…" (D7, WiFi.macAddress() String 안 만듦)
  x->device_id = netio::deviceId();
  x->hostname = netio::hostname();
  x->hub_registered = c.hub_host[0] != '\0';
  // FRC 결과·팬 세정 기록·센서 통신 통계 (lib/bridge/info_bridge.h, REQ-NET-09·REQ-SEN-16)
  bridge::fillInfoFromHub(hub_, x);
  bridge::fillVocDebug(hub_.readings(), millis(), &x->voc_debug);  // SEN68 VOC 기록용 (사용자 2026-12-25)
  bridge::fillI2cScanLog(hub_.i2cPatrol(), millis(), &x->i2c_scan);  // 주기 I2C 점검 (사용자 2026-12-25)
  x->i2c_scan.log_end = hub_.i2cLog().end();
  x->i2c_scan.khz = static_cast<uint16_t>(sensors::i2cHz() / 1000);  // 메뉴 I2C 상태/설정 (읽기 전용)
  x->tz_offset_min = c.tz_offset_min;
  x->remote_allowed = cfg::remoteAllowed(c);  // 원격 제어 (0.4.2)
  x->remote_active = app::remoteActiveMask();
  x->remote_left_s = app::remoteLeftS(millis());
  // 8비트 힙 (0.3.2, OTA·lwIP가 실제로 쓰는 힙. free_heap·heap_total과 같은 기준)
  x->free_heap_min_boot = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  x->heap_max_block = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  x->hist_iram_bytes = hist_iram_bytes;
  const net::SendStats& hs = netio::httpStats();
  const net::SendStats& ps = netio::pushStats();
  x->http_ok = hs.ok;
  x->http_fail = hs.failures();
  x->push_ok = ps.ok;
  x->push_fail = ps.failures();
}

api::ControlResult ApiBackend::control(const remote::Request& req, uint32_t now_ms, api::ControlReply* out) {
  return app::remoteControl(req, now_ms, out);
}

api::FrcStart ApiBackend::runFrc(int ppm) {
  const api::FrcStart r = bridge::toFrcStart(hub_.forceRecalibration(static_cast<uint16_t>(ppm), millis()));
  if (r == api::FrcStart::Accepted) Serial.printf("[frc] API 요청 %d ppm 시작\n", ppm);
  return r;
}

bool ApiBackend::onHubTime(uint32_t epoch) {
  const bool set = netio::setClockFromHub(epoch);
  app::clockDriftHubSample(epoch);  // 맞추지 않은 표본(5초 안)도 시계 밀림 학습에 씀
  // 시계가 이미 맞아도 세정 기록 쪽에는 알림 (시각 전 세정의 일시를 거꾸로 채움, DES-SEN-05)
  hub_.setClock(netio::epochNow(), millis());
  return set;
}

void ApiBackend::onPaired(const char* ip) {
  Serial.printf("[api] 허브 연결: %s 에 토큰을 건넴 (창 닫음)\n", ip);
  redraw_();  // 토큰 화면에 "허브에 연결됨"
}

// GET /api/i2c_log (사용자 2026-12-25): 사건 고리 버퍼 한 쪽
bool ApiBackend::i2cLog(bool has_since, uint32_t since, uint32_t now_ms, api::I2cLogPage* p) {
  bridge::fillI2cLogPage(hub_.i2cLog(), has_since, since, now_ms, p);
  p->boot_count = boot_.boot_count;
  p->reset_reason = net::resetReasonKey(boot_.reason);
  return true;
}

// GET /api/voltage (전압 1초 점, 토큰 없음·읽기 전용). '센서 값 무시'와 상관없이 값을 줌
bool ApiBackend::voltage(bool has_since, uint32_t since, uint32_t now_ms, api::VoltagePage* p) {
  if (volts == nullptr) return false;
  bridge::fillVoltagePage(*volts, has_since, since, now_ms, p);
  p->boot_count = boot_.boot_count;
  return true;
}

bool ApiBackend::voltageRaw(uint32_t since, uint32_t now_ms, api::VoltageRawPage* p) {
  if (volt_raw == nullptr) return false;
  bridge::fillVoltageRawPage(*volt_raw, since, now_ms, p);
  p->boot_count = boot_.boot_count;
  return true;
}

// GET /api/log (점검 기록, 토큰 없음·읽기 전용)
bool ApiBackend::evLog(bool has_from, uint32_t from, api::EvLogPage* p) {
  if (ev_logger == nullptr) return false;
  bridge::fillEvLogPage(*ev_logger, has_from, from, p);
  return true;
}

bool ApiBackend::wantHubTime(const char* ip) {
  const cfg::Config& c = settings_.config();
  return c.hub_host[0] != '\0' && strcmp(ip, c.hub_host) == 0 && app::clockDriftWantHubTime();
}

void ApiBackend::onStatusPolled(const char* ip) {
  const cfg::Config& c = settings_.config();
  if (c.hub_host[0] == '\0' || strcmp(ip, c.hub_host) == 0) hub_link_.onPoll(millis());
}

}  // namespace app
