#include "remote.h"

#include <stdio.h>
#include <string.h>

namespace remote {

namespace {
const char* const kCmdNames[kCmdCount] = {
    "", "sen68_stop", "sen68_start", "scd41_stop", "scd41_start", "sht45_stop", "sht45_start",
    "sen68_fan_clean", "sht45_heat", "scd41_self_test", "screen_on", "screen_off", "brightness", "wifi_quiet", "release",
};
const char* const kHoldNames[kHoldCount] = {"sen68_stop", "scd41_stop", "sht45_stop", "screen", "brightness", "wifi_quiet"};

bool timeReached(uint32_t now, uint32_t t) { return static_cast<int32_t>(now - t) >= 0; }

// 멈춤·화면·밝기 시간 (0 = 기본)
bool holdMs(uint32_t s, uint32_t def, uint32_t max, uint32_t* ms) {
  if (s == 0) s = def;
  if (s > max) return false;
  *ms = s * 1000;
  return true;
}
}  // namespace

const char* cmdName(Cmd c) {
  const int i = static_cast<int>(c);
  return i >= 0 && i < kCmdCount ? kCmdNames[i] : "";
}

bool cmdFromName(const char* s, Cmd* out) {
  if (s == nullptr || s[0] == '\0') return false;
  for (int i = 1; i < kCmdCount; ++i) {
    if (strcmp(s, kCmdNames[i]) == 0) {
      *out = static_cast<Cmd>(i);
      return true;
    }
  }
  return false;
}

const char* holdName(Hold h) { return h < kHoldCount ? kHoldNames[h] : ""; }

Check plan(const Request& r, uint8_t active_mask, Effect* out) {
  Effect e;
  auto begin = [&](Hold h, uint32_t def, uint32_t max) {
    e.begin = holdBit(h);
    return holdMs(r.hold_s, def, max, &e.hold_ms);
  };
  auto end = [&](Hold h) { e.end = static_cast<uint8_t>(active_mask & holdBit(h)); };
  bool ok = true;
  switch (r.cmd) {
    case Cmd::Sen68Stop: ok = begin(kSen68Stop, kDefaultHoldS, kMaxHoldS); break;
    case Cmd::Scd41Stop: ok = begin(kScd41Stop, kDefaultHoldS, kMaxHoldS); break;
    case Cmd::Sht45Stop: ok = begin(kSht45Stop, kDefaultHoldS, kMaxHoldS); break;
    case Cmd::Sen68Start: end(kSen68Stop); break;
    case Cmd::Scd41Start: end(kScd41Stop); break;
    case Cmd::Sht45Start: end(kSht45Stop); break;
    case Cmd::Sen68FanClean:
    case Cmd::Sht45Heat:
    case Cmd::Scd41SelfTest: e.oneshot = r.cmd; break;
    case Cmd::ScreenOn:
    case Cmd::ScreenOff:
      ok = begin(kScreen, kDefaultHoldS, kMaxHoldS);
      e.value = r.cmd == Cmd::ScreenOn ? 1 : 0;
      break;
    case Cmd::Brightness:
      ok = begin(kBrightness, kDefaultHoldS, kMaxHoldS) && r.value >= 0 && r.value <= 100;
      e.value = r.value;
      break;
    case Cmd::WifiQuiet: ok = begin(kWifiQuiet, kDefaultWifiQuietS, kMaxWifiQuietS); break;
    case Cmd::Release: e.end = active_mask; break;
    default: ok = false; break;
  }
  if (!ok) return Check::BadValue;
  *out = e;
  return Check::Ok;
}

void Controller::commit(const Effect& e, uint32_t now_ms) {
  mask_ = static_cast<uint8_t>(mask_ & ~e.end);
  for (int h = 0; h < kHoldCount; ++h) {
    if (!(e.begin & (1u << h))) continue;
    mask_ = static_cast<uint8_t>(mask_ | (1u << h));
    until_ms_[h] = now_ms + e.hold_ms;
    value_[h] = e.value;
  }
}

uint8_t Controller::expire(uint32_t now_ms) {
  uint8_t done = 0;
  for (int h = 0; h < kHoldCount; ++h)
    if ((mask_ & (1u << h)) && timeReached(now_ms, until_ms_[h])) done = static_cast<uint8_t>(done | (1u << h));
  mask_ = static_cast<uint8_t>(mask_ & ~done);
  return done;
}

uint8_t Controller::releaseAll() {
  const uint8_t m = mask_;
  mask_ = 0;
  return m;
}

uint32_t Controller::leftMs(Hold h, uint32_t now_ms) const {
  if (!active(h) || timeReached(now_ms, until_ms_[h])) return 0;
  return until_ms_[h] - now_ms;
}

uint32_t Controller::leftS(uint32_t now_ms) const {
  uint32_t m = 0;
  for (int h = 0; h < kHoldCount; ++h) {
    const uint32_t l = leftMs(static_cast<Hold>(h), now_ms);
    if (l > m) m = l;
  }
  return (m + 999) / 1000;
}

size_t Controller::activeNames(char* out, size_t cap) const {
  if (cap == 0) return 0;
  out[0] = '\0';
  size_t n = 0;
  for (int h = 0; h < kHoldCount; ++h) {
    if (!(mask_ & (1u << h))) continue;
    const int k = snprintf(out + n, cap - n, "%s%s", n ? "," : "", kHoldNames[h]);
    if (k < 0 || static_cast<size_t>(k) >= cap - n) {
      out[n] = '\0';  // 잘린 이름은 남기지 않음
      break;
    }
    n += static_cast<size_t>(k);
  }
  return n;
}

}  // namespace remote
