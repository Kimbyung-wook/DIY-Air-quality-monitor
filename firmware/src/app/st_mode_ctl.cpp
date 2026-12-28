// st_mode_ctl.h 설명 (사용자 2026-12-28 "스싱 연결은 자동이면 허브 연결을 기본으로 하고, 직결은 차순위로 하자")
#include "app/st_mode_ctl.h"

#include <Arduino.h>

#include "app/ota_guard_ctl.h"
#include "net/net.h"
#include "st_select.h"
#if defined(AQ_ST_PORT) && AQ_ST_PORT
#include "st_port.h"
#endif

#if defined(AQ_ST_SDK) && AQ_ST_SDK
#include <esp_heap_caps.h>

#include "st/st_direct.h"
#endif

namespace app {

namespace {
st_mode::Selector g_sel;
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
      r = st_direct::start();
    }
    g_sel.onStartResult(now_ms, r);
  }
  st_direct::setAutoSend(a.send);
#else
  (void)a;
#endif
  stSetStatus(g_sel.status());
}

}  // namespace app
