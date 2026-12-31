// 시각 출처: 허브 우선, SmartThings 서버·NTP(직결 때)·화면·저장된 마지막 시각 (net.cpp에서 나눔, 리팩토링 3단계)
#include <Arduino.h>
#include <esp_attr.h>  // RTC_NOINIT_ATTR
#include <sys/time.h>
#include <time.h>

#include "aq_util.h"  // epochValid
#include "net/net_shared.h"

// 시각 출처를 소프트 재시작 뒤에도 이어 가려고 RTC 메모리에 (전원을 끄면 지워짐 = 시계도 없어짐). 위 24비트 표시 + 출처
RTC_NOINIT_ATTR static uint32_t g_rtc_clock_src;
constexpr uint32_t kRtcClockMagic = 0xC10C4B00u;

namespace netio {

namespace detail {

net::ClockKeeper g_clock;  // 시각 출처 (허브 우선)

}  // namespace detail

using namespace detail;

namespace {

ClockListener g_clock_listener = nullptr;

void noteSource() {
  g_st.clock_source = g_clock.source();
  g_rtc_clock_src = kRtcClockMagic | static_cast<uint32_t>(g_clock.source());
}

void applyClock(uint32_t before, uint32_t after, const char* why) {
  timeval tv;
  tv.tv_sec = static_cast<time_t>(after);
  tv.tv_usec = 0;
  settimeofday(&tv, nullptr);
  g_st.epoch = after;
  g_st.time_synced = !g_clock.estimated();
  g_st.time_estimated = g_clock.estimated();
  noteSource();
  Serial.printf("[time] %s 시각으로 맞춤: %lu → %lu\n", why, static_cast<unsigned long>(before),
                static_cast<unsigned long>(after));
  if (g_clock_listener != nullptr) g_clock_listener(before, after, g_clock.source());
}

}  // namespace

bool setClockFromHub(uint32_t hub_epoch) {
  uint32_t before = 0, after = 0;
  const bool set = g_clock.fromHub(epochNow(), hub_epoch, &before, &after);
  noteSource();
  if (set) applyClock(before, after, "허브");
  return set;
}

bool setClockFromCloud(uint32_t cloud_epoch) {
  uint32_t before = 0, after = 0;
  const bool set = g_clock.fromCloud(epochNow(), cloud_epoch, &before, &after);
  noteSource();
  if (set) applyClock(before, after, "SmartThings 서버");
  return set;
}

bool setClockFromNtp(uint32_t ntp_epoch) {
  uint32_t before = 0, after = 0;
  const bool set = g_clock.fromNtp(epochNow(), ntp_epoch, &before, &after);
  noteSource();
  if (set) applyClock(before, after, "NTP");
  return set;
}

bool setClockManual(uint32_t utc_epoch) {
  uint32_t before = 0, after = 0;
  if (!g_clock.fromManual(epochNow(), utc_epoch, &before, &after)) return false;
  applyClock(before, after, "화면");
  return true;
}

bool restoreClock(uint32_t saved_epoch, uint32_t build_epoch) {
  if (epochNow() != 0) {  // 소프트 재시작: 시계가 살아 있음 → 출처만 이어 감 (추정이면 추정 그대로)
    const uint32_t r = g_rtc_clock_src;
    if ((r & 0xFFFFFF00u) == kRtcClockMagic && (r & 0xFFu) <= static_cast<uint32_t>(net::ClockSource::Ntp))
      g_clock.resume(static_cast<net::ClockSource>(r & 0xFFu));
    noteSource();
    Serial.printf("[time] 재시작 뒤 시계 이어 감 (%s)\n", net::clockSourceKey(g_clock.source()));
    return false;
  }
  uint32_t after = 0;
  if (!g_clock.fromSaved(0, saved_epoch, build_epoch, &after)) {
    if (saved_epoch != 0) Serial.printf("[time] 저장된 시각 %lu 안 씀 (빌드 날짜 앞)\n", static_cast<unsigned long>(saved_epoch));
    noteSource();
    return false;
  }
  applyClock(0, after, "저장된 마지막 (추정)");
  return true;
}

net::ClockSource clockSource() { return g_clock.source(); }

void setClockListener(ClockListener fn) { g_clock_listener = fn; }

uint32_t epochConfirmed() { return g_clock.estimated() ? 0 : epochNow(); }

uint32_t epochNow() {
  const time_t t = time(nullptr);
  return util::epochValid(static_cast<uint32_t>(t)) ? static_cast<uint32_t>(t) : 0;
}

}  // namespace netio
