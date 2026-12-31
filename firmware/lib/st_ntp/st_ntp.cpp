// st_ntp.h 설명
#include "st_ntp.h"

#include <string.h>

namespace stntp {

namespace {
uint32_t be32(const uint8_t* p) {
  return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
         (static_cast<uint32_t>(p[2]) << 8) | p[3];
}
void put32(uint8_t* p, uint32_t v) {
  p[0] = static_cast<uint8_t>(v >> 24);
  p[1] = static_cast<uint8_t>(v >> 16);
  p[2] = static_cast<uint8_t>(v >> 8);
  p[3] = static_cast<uint8_t>(v);
}
}  // namespace

void buildRequest(uint8_t out[kPacketLen], uint32_t nonce_hi, uint32_t nonce_lo) {
  memset(out, 0, kPacketLen);
  out[0] = (0u << 6) | (4u << 3) | 3u;  // LI 0, VN 4, client
  put32(out + 40, nonce_hi);            // transmit timestamp = nonce (서버가 originate로 돌려줌)
  put32(out + 44, nonce_lo);
}

bool epochInRange(uint64_t unix_epoch, uint32_t build_epoch) {
  const uint64_t lo = build_epoch != 0 ? build_epoch : kFallbackFloor;
  return unix_epoch >= lo && unix_epoch <= lo + kSpanS && unix_epoch <= 0xFFFFFFFFull;
}

Check parse(const uint8_t* p, size_t n, uint32_t nonce_hi, uint32_t nonce_lo, uint32_t build_epoch,
            uint32_t* unix_epoch, double* frac_s) {
  if (p == nullptr || n < static_cast<size_t>(kPacketLen)) return Check::Short;
  const uint8_t li = p[0] >> 6, vn = (p[0] >> 3) & 7, mode = p[0] & 7, stratum = p[1];
  if (mode != 4) return Check::NotServer;
  if (vn != 3 && vn != 4) return Check::BadVersion;
  if (stratum == 0) return Check::KissOfDeath;
  if (stratum >= 16) return Check::BadStratum;
  if (li == 3) return Check::Unsynced;
  if (be32(p + 24) != nonce_hi || be32(p + 28) != nonce_lo) return Check::OriginMismatch;
  const uint32_t sec = be32(p + 40);
  // 2036-02-07에 32비트가 넘어감: 위 비트가 0이면 다음 시대 (이 기기가 쓰일 동안 1968년 이전 값은 없음)
  const uint64_t ntp = (sec & 0x80000000u) ? static_cast<uint64_t>(sec) : static_cast<uint64_t>(sec) + 0x100000000ull;
  const uint64_t unix = ntp - kUnixFromNtp;
  if (!epochInRange(unix, build_epoch)) return Check::OutOfRange;
  if (unix_epoch != nullptr) *unix_epoch = static_cast<uint32_t>(unix);
  if (frac_s != nullptr) *frac_s = be32(p + 44) / 4294967296.0;
  return Check::Ok;
}

bool driftRef(uint32_t unix_epoch, double frac_s, uint32_t rtt_us, double* ref_s) {
  if (rtt_us > kSampleMaxRttUs) return false;
  *ref_s = unix_epoch + frac_s + rtt_us * 0.5e-6;
  return true;
}

const char* checkKey(Check c) {
  switch (c) {
    case Check::Ok: return "ok";
    case Check::Short: return "short";
    case Check::NotServer: return "not_server";
    case Check::BadVersion: return "bad_version";
    case Check::Unsynced: return "unsynced";
    case Check::KissOfDeath: return "kiss_of_death";
    case Check::BadStratum: return "bad_stratum";
    case Check::OriginMismatch: return "origin_mismatch";
    default: return "out_of_range";
  }
}

bool Plan::due(uint32_t now_ms, bool in_use) const {
  if (!in_use || busy_) return false;
  if (!tried_) return true;
  return static_cast<int32_t>(next_at_ms_ - now_ms) <= 0;
}

void Plan::finished(uint32_t now_ms, bool ok, bool learning) {
  busy_ = false;
  tried_ = true;
  last_ok_ = ok;
  if (ok) {
    gap_ms_ = 0;
    next_at_ms_ = now_ms + (learning ? kLearnPeriodMs : kPeriodMs);
    return;
  }
  gap_ms_ = gap_ms_ == 0 ? kRetryFirstMs : (gap_ms_ >= kRetryMaxMs / 2 ? kRetryMaxMs : gap_ms_ * 2);
  next_at_ms_ = now_ms + gap_ms_;
}

uint32_t Plan::nextInMs(uint32_t now_ms) const {
  if (!tried_ || static_cast<int32_t>(next_at_ms_ - now_ms) <= 0) return 0;
  return next_at_ms_ - now_ms;
}

bool Fake::take(bool time_confirmed, uint32_t our_epoch, uint32_t build_epoch, uint32_t now_ms, uint32_t* fake_epoch) {
  if (used_ || time_confirmed) return false;
  const uint32_t floor = build_epoch != 0 ? build_epoch : kFallbackFloor;
  const uint32_t known = our_epoch >= floor ? our_epoch : floor;
  used_ = true;
  at_ms_ = now_ms;
  if (fake_epoch != nullptr) *fake_epoch = known - kFakeBackS;
  return true;
}

bool Fake::expired(bool still_active, uint32_t now_ms) const {
  return used_ && still_active && now_ms - at_ms_ >= kFakeMaxMs;
}

}  // namespace stntp
