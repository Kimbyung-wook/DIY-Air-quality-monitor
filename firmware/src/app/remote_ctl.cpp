#include "app/remote_ctl.h"

#include <Arduino.h>

#include "app/settings_ctl.h"
#include "net/net.h"
#include "sensor_hub.h"

namespace app {

namespace {

SettingsCtl* g_set = nullptr;
sensors::SensorHub* g_hub = nullptr;
remote::Controller g_ctl;
bool g_quiet_pending = false;  // wifi_quiet: 답을 보낸 뒤 끔
uint32_t g_quiet_at = 0;
constexpr uint32_t kQuietDelayMs = 300;

int sensorOf(remote::Hold h) {
  switch (h) {
    case remote::kSen68Stop: return sensors::kSen68;
    case remote::kScd41Stop: return sensors::kScd41;
    case remote::kSht45Stop: return sensors::kSht45;
    default: return -1;
  }
}

// 끝난 것들을 되돌리고 기록
void restore(uint8_t mask, uint16_t ev, uint32_t now) {
  for (int i = 0; i < remote::kHoldCount; ++i) {
    if (!(mask & remote::holdBit(static_cast<remote::Hold>(i)))) continue;
    const remote::Hold h = static_cast<remote::Hold>(i);
    const int s = sensorOf(h);
    if (s >= 0) g_hub->resumeSensor(static_cast<sensors::Id>(s), now);
    if (h == remote::kWifiQuiet) {
      g_quiet_pending = false;
      netio::setRadioQuiet(false);
    }
    g_hub->noteRemote(now, static_cast<uint8_t>(i), ev);
    Serial.printf("[remote] %s 끝 (%u)\n", remote::holdName(h), ev);
  }
}

bool actionBusy() {
  return g_hub->actionStatus().state == sensors::ActionState::Running || g_hub->fanClean().running ||
         g_hub->scd41().frcResult().status == sensors::FrcResult::Running;
}

void reply(api::ControlReply* out, uint32_t now, const char* reason) {
  out->reason = reason;
  out->active = g_ctl.activeMask();
  out->left_s = g_ctl.leftS(now);
}

}  // namespace

void remoteBegin(SettingsCtl* settings, sensors::SensorHub* hub) {
  g_set = settings;
  g_hub = hub;
}

api::ControlResult remoteControl(const remote::Request& req, uint32_t now, api::ControlReply* out) {
  if (g_hub == nullptr) return api::ControlResult::NotSupported;
  remote::Effect e;
  if (remote::plan(req, g_ctl.activeMask(), &e) != remote::Check::Ok) return api::ControlResult::BadValue;

  // 한 번 동작: 기존 센서 기능 길 (메뉴와 같은 배타 규칙)
  if (e.oneshot != remote::Cmd::None) {
    sensors::Action a = sensors::Action::None;
    sensors::Id s = sensors::kSen68;
    if (e.oneshot == remote::Cmd::Sen68FanClean) a = sensors::Action::Sen68FanClean;
    if (e.oneshot == remote::Cmd::Sht45Heat) a = sensors::Action::Sht45Heat, s = sensors::kSht45;
    if (e.oneshot == remote::Cmd::Scd41SelfTest) a = sensors::Action::Scd41SelfTest, s = sensors::kScd41;
    if (actionBusy()) return reply(out, now, "action_running"), api::ControlResult::Busy;
    if (g_hub->sensorPaused(s)) return reply(out, now, "sensor_stopped"), api::ControlResult::Busy;
    if (!g_hub->startAction(a, now)) return reply(out, now, "not_ready"), api::ControlResult::Unavailable;
    Serial.printf("[remote] %s 시작\n", remote::cmdName(e.oneshot));
    reply(out, now, "");
    return api::ControlResult::Ok;
  }

  // 시작하는 임시 상태: 먼저 할 수 있는지 (같은 것을 다시 보내면 시간만 새로)
  for (int i = 0; i < remote::kHoldCount; ++i) {
    const remote::Hold h = static_cast<remote::Hold>(i);
    if (!(e.begin & remote::holdBit(h)) || g_ctl.active(h)) continue;
    const int s = sensorOf(h);
    if (s >= 0) {
      if (actionBusy()) return reply(out, now, "action_running"), api::ControlResult::Busy;
      if (!g_hub->pauseSensor(static_cast<sensors::Id>(s), now))
        return reply(out, now, "not_measuring"), api::ControlResult::Unavailable;
    }
    if (h == remote::kWifiQuiet) {
      if (!netio::canRadioQuiet()) return reply(out, now, "wifi_unavailable"), api::ControlResult::Unavailable;
      g_quiet_pending = true;
      g_quiet_at = now + kQuietDelayMs;
    }
  }
  const uint8_t ended = e.end & g_ctl.activeMask();
  g_ctl.commit(e, now);
  restore(ended, req.cmd == remote::Cmd::Release ? sensors::kRemoteRelease : sensors::kRemoteEnd, now);
  for (int i = 0; i < remote::kHoldCount; ++i) {
    if (!(e.begin & remote::holdBit(static_cast<remote::Hold>(i)))) continue;
    g_hub->noteRemote(now, static_cast<uint8_t>(i), sensors::kRemoteStart);
    Serial.printf("[remote] %s 시작 %lu초\n", remote::holdName(static_cast<remote::Hold>(i)),
                  static_cast<unsigned long>(e.hold_ms / 1000));
  }
  reply(out, now, "");
  return api::ControlResult::Ok;
}

void remotePoll(uint32_t now) {
  if (g_hub == nullptr || g_ctl.activeMask() == 0) return;
  if (g_set != nullptr && !cfg::remoteAllowed(g_set->config())) {  // 금지로 바뀜 → 바로 되돌림
    restore(g_ctl.releaseAll(), sensors::kRemoteRelease, now);
    return;
  }
  restore(g_ctl.expire(now), sensors::kRemoteTimeout, now);
  // 드라이버가 스스로 멈춤을 끝냄 (통신 실패 뒤 초기화부터 등) → 상태도 끝
  for (int i = 0; i < remote::kHoldCount; ++i) {
    const remote::Hold h = static_cast<remote::Hold>(i);
    const int s = sensorOf(h);
    if (s < 0 || !g_ctl.active(h) || g_hub->sensorPaused(static_cast<sensors::Id>(s))) continue;
    remoteEnd(h, now);
  }
  if (g_quiet_pending && static_cast<int32_t>(now - g_quiet_at) >= 0) {
    g_quiet_pending = false;
    if (!netio::setRadioQuiet(true)) remoteEnd(remote::kWifiQuiet, now);
  }
}

void remoteEnd(remote::Hold h, uint32_t now) {
  if (!g_ctl.active(h)) return;
  remote::Effect e;
  e.end = remote::holdBit(h);
  g_ctl.commit(e, now);
  restore(remote::holdBit(h), sensors::kRemoteRelease, now);
}

void remoteReleaseAll(uint32_t now) {
  if (g_hub == nullptr) return;
  restore(g_ctl.releaseAll(), sensors::kRemoteRelease, now);
}

uint32_t remoteHoldLeftS(remote::Hold h, uint32_t now) { return (g_ctl.leftMs(h, now) + 999) / 1000; }

uint8_t remoteActiveMask() { return g_ctl.activeMask(); }
uint32_t remoteLeftS(uint32_t now) { return g_ctl.leftS(now); }
size_t remoteActiveNames(char* out, size_t cap) { return g_ctl.activeNames(out, cap); }
int remoteScreen() { return g_ctl.active(remote::kScreen) ? g_ctl.value(remote::kScreen) : -1; }
int remoteBrightnessPct() { return g_ctl.active(remote::kBrightness) ? g_ctl.value(remote::kBrightness) : -1; }

}  // namespace app
