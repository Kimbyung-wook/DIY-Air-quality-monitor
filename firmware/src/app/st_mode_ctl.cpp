// st_mode_ctl.h 설명 (사용자 2026-12-28 "스싱 연결은 자동이면 허브 연결을 기본으로 하고, 직결은 차순위로 하자")
#include "app/st_mode_ctl.h"

#include <Arduino.h>

#include "app/clock_drift_ctl.h"
#include "app/ota_guard_ctl.h"
#include "app/st_ntp_ctl.h"
#include "net/net.h"
#include "net_logic.h"
#include "st_select.h"
#if defined(AQ_ST_PORT) && AQ_ST_PORT
#include "st_port.h"
#endif
#if AQ_ST_NTP || (defined(AQ_ST_PORT) && AQ_ST_PORT)
#include "st_ntp.h"  // lib/st_ntp: NTP 일정·일부러 틀린 시각 한 번 (exp/st-ntp)
#endif

#if defined(AQ_ST_SDK) && AQ_ST_SDK
#include <esp_heap_caps.h>

#include "st/st_direct.h"
#endif

namespace app {

namespace {
st_mode::Selector g_sel;
#if AQ_ST_NTP
stntp::Plan g_ntp;
#endif
#if defined(AQ_ST_PORT) && AQ_ST_PORT
stntp::Fake g_fake;
#endif

st_mode::TimeFrom timeFrom(const netio::Status& ns) {
  if (ns.epoch == 0) return st_mode::TimeFrom::None;
  switch (ns.clock_source) {
    case net::ClockSource::Hub: return st_mode::TimeFrom::Hub;
    case net::ClockSource::Manual: return st_mode::TimeFrom::Manual;
    case net::ClockSource::Estimated: return st_mode::TimeFrom::Saved;
    case net::ClockSource::Cloud: return st_mode::TimeFrom::Server;
    case net::ClockSource::Ntp: return st_mode::TimeFrom::Ntp;
    default: return st_mode::TimeFrom::None;
  }
}
}  // namespace

void stModePoll(uint32_t now_ms, const cfg::Config& c, const ui::HubLink& hub) {
  const netio::Status& ns = netio::status();
  st_mode::Inputs in;
  in.mode = c.ui.st_mode;
  in.sdk_built = cfg::kStSdkBuilt;
  in.wifi_up = c.ui.wifi_enabled && ns.connected && !ns.ap_active && !netio::radioQuiet();
  // 시각은 시작 조건이 아님 (exp/st-server-time): 추정·모름이어도 시작, 틀리면 서버가 시각을 줌 (접속 시도마다 한 번)
  in.time = ns.epoch == 0 ? st_mode::Time::Unknown
            : ns.time_estimated ? st_mode::Time::Estimated
                                : st_mode::Time::Confirmed;
  in.time_from_server = ns.epoch != 0 && ns.clock_source == net::ClockSource::Cloud;
  in.time_from = timeFrom(ns);
#if defined(AQ_ST_PORT) && AQ_ST_PORT
  in.time_error = aq_st_port_server_time_again() != 0;
#endif
  in.direct_enabled = c.ui.st_direct_enabled;
  in.ota_pending = otaPending();
  in.hub_ever_polled = hub.everPolled();
  in.hub_last_poll_ms = hub.lastPollMs();
  in.hub_online = cfg::hubActive(c) && hub.online(now_ms);
#if defined(AQ_ST_SDK) && AQ_ST_SDK
  in.cred_ok = st_direct::credReady();
  in.run = st_direct::run();
#endif
  const st_mode::Action a = g_sel.tick(now_ms, in);
#if defined(AQ_ST_SDK) && AQ_ST_SDK
  static const uint32_t kBuildEpoch = net::buildDateEpoch(__DATE__);
#endif
#if AQ_ST_NTP
  // NTP (직결을 쓰는 동안만: 시작 직전 한 번 + 12시간마다, 시계 밀림을 배우는 동안 1시간마다, 실패하면 5분부터 두 배씩). 허브 방식·자동에서 허브·직결 끔은 in_use false
  {
    uint32_t ne = 0;
    const int r = stntpio::poll(now_ms, &ne);
    if (r != 0) {
      if (r > 0) {
        double mono_s = 0, ref_s = 0;  // 시계를 맞추지 않은 답도 밀림 학습에 씀 (허브 시각과 같게)
        if (stntpio::driftSample(&mono_s, &ref_s)) clockDriftNtpSample(mono_s, ref_s, stntp::kSamplePrecisionS);
      }
      g_ntp.finished(now_ms, r > 0, clockDriftWantHubTime());
      if (r > 0) {
        const bool set = netio::setClockFromNtp(ne);
        Serial.printf("[ntp] %s 시각 %lu (%s)\n", stntpio::lastServer(), static_cast<unsigned long>(ne),
                      set ? "맞춤" : "그대로");
      } else {
        Serial.printf("[ntp] 두 서버 다 실패, %lu초 뒤 다시\n", static_cast<unsigned long>(g_ntp.nextInMs(now_ms) / 1000));
      }
    }
    if (g_ntp.due(now_ms, g_sel.directWanted() && in.wifi_up) && stntpio::begin(kBuildEpoch)) g_ntp.began();
  }
#endif
#if defined(AQ_ST_SDK) && AQ_ST_SDK
#if AQ_ST_NTP
  if (a.start && g_ntp.busy()) {
    // 시작 직전 NTP를 기다림 (요청은 따로 태스크, 서버당 1.5초 + DNS). Selector는 다음 tick에 다시 start를 냄
  } else
#endif
  if (a.start) {
    const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    const uint32_t free_b = heap_caps_get_free_size(caps), block = heap_caps_get_largest_free_block(caps);
    st_mode::StartResult r;
    if (!st_mode::heapEnough(free_b, block)) {
      Serial.printf("[st] 직결 시작 안 함: 메모리 적음 (남음 %u B, 최대 블록 %u B, 기준 %u·%u B 실측 전)\n",
                    static_cast<unsigned>(free_b), static_cast<unsigned>(block),
                    static_cast<unsigned>(st_mode::kMinHeapFree), static_cast<unsigned>(st_mode::kMinHeapBlock));
      r = st_mode::StartResult::NoMemory;
    } else {
      Serial.printf("[st] 직결 시작 (방식 %s)\n", st_mode::modeLabel(in.mode));
#if defined(AQ_ST_PORT) && AQ_ST_PORT
      // NTP가 안 되고 확정 시각이 아니면 부팅마다 한 번만 일부러 오래된 시각 → 서버가 expired.jwt + currentTime을 줌
      const netio::Status& ns2 = netio::status();
      uint32_t fake = 0;
      const bool confirmed = ns2.epoch != 0 && !ns2.time_estimated;
      if (g_fake.take(confirmed, netio::epochNow(), kBuildEpoch, now_ms, &fake)) {
        aq_st_port_set_fake_time(fake);
        Serial.printf("[st] 시각 확정 전: 이번 한 번만 오래된 시각 %lu로 접속해 서버 시각을 받음\n",
                      static_cast<unsigned long>(fake));
      }
#endif
      r = st_direct::start();
#if defined(AQ_ST_PORT) && AQ_ST_PORT
      if (r != st_mode::StartResult::Ok) aq_st_port_clear_fake_time();  // 시작 실패: 다시 쓰지 않음 (한 번 규칙)
#endif
    }
    g_sel.onStartResult(now_ms, r);
  }
  st_direct::setAutoSend(a.send);
#if defined(AQ_ST_PORT) && AQ_ST_PORT
  if (g_fake.expired(aq_st_port_fake_time_active() != 0, now_ms)) {
    aq_st_port_clear_fake_time();  // 서버가 답하지 않음: 다음 접속 시도는 아는 시각 (추정)
    Serial.println("[st] 오래된 시각 거둠 (서버 응답 없음), 추정 시각으로 계속");
  }
#endif
#else
  (void)a;
#endif
  stSetStatus(g_sel.status());
}

}  // namespace app
