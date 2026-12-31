// 시각 출처 고르기 (ClockKeeper)·저장 주기·빌드 날짜 (net_logic.cpp에서 나눔, 리팩토링 3단계)
#include "net_logic.h"

#include <stdlib.h>
#include <string.h>

#include "aq_util.h"  // epochValid

namespace net {

bool shouldSetClock(uint32_t device_epoch, uint32_t hub_epoch) {
  if (hub_epoch == 0) return false;
  if (device_epoch == 0) return true;
  const uint32_t d = device_epoch > hub_epoch ? device_epoch - hub_epoch : hub_epoch - device_epoch;
  return d > kClockToleranceS;
}

const char* clockSourceKey(ClockSource s) {
  switch (s) {
    case ClockSource::Manual: return "manual";
    case ClockSource::Hub: return "hub";
    case ClockSource::Estimated: return "estimated";
    case ClockSource::Cloud: return "cloud";
    case ClockSource::Ntp: return "ntp";
    default: return "none";
  }
}

bool savedEpochUsable(uint32_t saved_epoch, uint32_t build_epoch) {
  return util::epochValid(saved_epoch) && saved_epoch >= build_epoch;
}

uint32_t buildDateEpoch(const char* date) {
  if (date == nullptr || strlen(date) < 11) return 0;
  static const char kMon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  int mon = -1;
  for (int i = 0; i < 12; ++i)
    if (strncmp(date, kMon + i * 3, 3) == 0) mon = i;
  const int day = (date[4] == ' ' ? 0 : date[4] - '0') * 10 + (date[5] - '0');
  const int year = atoi(date + 7);
  if (mon < 0 || day < 1 || day > 31 || year < 1970) return 0;
  // 날짜 → 1970-01-01부터 날 수 (그레고리력)
  static const int kCum[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
  const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  const int y = year - 1;
  long days = 365L * (year - 1970) + (y / 4 - y / 100 + y / 400) - (1969 / 4 - 1969 / 100 + 1969 / 400);
  days += kCum[mon] + (leap && mon >= 2 ? 1 : 0) + day - 1;
  return static_cast<uint32_t>(days) * 86400u;
}

bool ClockKeeper::fromSaved(uint32_t device_epoch, uint32_t saved_epoch, uint32_t build_epoch, uint32_t* after) {
  if (util::epochValid(device_epoch)) return false;  // 시계가 살아 있음 (소프트 재시작): 저장값 안 씀
  if (!savedEpochUsable(saved_epoch, build_epoch)) return false;
  src_ = ClockSource::Estimated;
  if (after) *after = saved_epoch;
  return true;
}

bool ClockSaver::due(uint32_t epoch, uint32_t now_ms) const {
  if (!util::epochValid(epoch) || (any_ && epoch == last_epoch_)) return false;
  return !any_ || force_ || now_ms - last_ms_ >= kClockSaveMs;
}

bool ClockKeeper::fromHub(uint32_t device_epoch, uint32_t hub_epoch, uint32_t* before, uint32_t* after) {
  if (!util::epochValid(hub_epoch)) return false;
  const bool was_estimated = estimated();
  src_ = ClockSource::Hub;
  hub_seen_ = hub_epoch;  // 맞추지 않아도 (5초 안) 허브가 확인한 시각
  if (!was_estimated && !shouldSetClock(device_epoch, hub_epoch)) return false;  // 추정이면 차이와 상관없이
  if (before) *before = device_epoch;
  if (after) *after = hub_epoch;
  return true;
}

bool ClockKeeper::fromCloud(uint32_t device_epoch, uint32_t cloud_epoch, uint32_t* before, uint32_t* after) {
  if (!util::epochValid(cloud_epoch)) return false;
  const bool loose = src_ == ClockSource::None || src_ == ClockSource::Estimated;
  src_ = ClockSource::Cloud;
  if (!loose && !shouldSetClock(device_epoch, cloud_epoch)) return false;
  if (before) *before = device_epoch;
  if (after) *after = cloud_epoch;
  return true;
}

bool ClockKeeper::fromNtp(uint32_t device_epoch, uint32_t ntp_epoch, uint32_t* before, uint32_t* after) {
  if (!util::epochValid(ntp_epoch)) return false;
  if (hub_seen_ != 0 && ntp_epoch >= hub_seen_ && ntp_epoch - hub_seen_ < kNtpHubFreshS) return false;  // 허브 우선
  const bool loose = src_ == ClockSource::None || src_ == ClockSource::Estimated;
  src_ = ClockSource::Ntp;
  if (!loose && !shouldSetClock(device_epoch, ntp_epoch)) return false;
  if (before) *before = device_epoch;
  if (after) *after = ntp_epoch;
  return true;
}

bool ClockKeeper::fromManual(uint32_t device_epoch, uint32_t utc_epoch, uint32_t* before, uint32_t* after) {
  if (!util::epochValid(utc_epoch)) return false;
  src_ = ClockSource::Manual;
  if (before) *before = device_epoch;
  if (after) *after = utc_epoch;
  return true;
}

}  // namespace net
