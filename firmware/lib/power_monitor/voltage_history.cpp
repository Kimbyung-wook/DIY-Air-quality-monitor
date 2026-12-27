#include "voltage_history.h"

namespace power {

void VoltageHistory::Acc::add(const VoltPoint& p) {
  if (!p.valid()) return;
  if (n == 0 || p.min < min) min = p.min;
  if (n == 0 || p.max > max) max = p.max;
  sum += p.avg;
  ++n;
}

VoltPoint VoltageHistory::Acc::take() {
  VoltPoint p;
  if (n > 0) p = {static_cast<uint16_t>((sum + n / 2) / n), min, max};
  *this = Acc();
  return p;
}

void VoltageHistory::addSecond(uint32_t now_ms, const VoltPoint& v5, const VoltPoint& v33) {
  const VoltPoint p[kVoltChannels] = {v5, v33};
  // 터치 보정 등으로 1분 넘게 멈췄으면 1초 점은 새로 시작 (아래 16비트로 시각을 못 되살림, 그래프에 거짓 이어짐도 없게)
  if (end_[0] != 0 && now_ms - last_ms_ > kGapMs) base_ = end_[0];
  const int s = static_cast<int>(end_[0] % kSecCap);
  for (int ch = 0; ch < kVoltChannels; ++ch) {
    sec_[s][ch] = p[ch];
    acc_[0][ch].add(p[ch]);
    acc_[1][ch].add(p[ch]);
  }
  ms16_[s] = static_cast<uint16_t>(now_ms);
  last_ms_ = now_ms;
  ++end_[0];
  if (end_[0] % 10 == 0) {
    for (int ch = 0; ch < kVoltChannels; ++ch) ten_[end_[1] % kTenCap][ch] = acc_[0][ch].take();
    ++end_[1];
  }
  if (end_[0] % 60 == 0) {
    for (int ch = 0; ch < kVoltChannels; ++ch) min_[end_[2] % kMinCap][ch] = acc_[1][ch].take();
    ++end_[2];
  }
}

int VoltageHistory::size(int period) const {
  if (period < 0 || period >= kVoltPeriods) return 0;
  const uint32_t n = end_[period] - (period == 0 ? base_ : 0), c = static_cast<uint32_t>(cap(period));
  return static_cast<int>(n < c ? n : c);
}

VoltPoint VoltageHistory::at(int period, int ch, int i) const {
  const int n = size(period);
  if (ch < 0 || ch >= kVoltChannels || i < 0 || i >= n) return VoltPoint();
  const uint32_t k = (end_[period] - static_cast<uint32_t>(n - i)) % static_cast<uint32_t>(cap(period));
  return period == 0 ? sec_[k][ch] : period == 1 ? ten_[k][ch] : min_[k][ch];
}

uint32_t VoltageHistory::msOf(uint32_t seq) const {
  uint32_t ms = last_ms_;
  for (uint32_t s = end_[0]; s > seq + 1 && s > first() + 1; --s)
    ms -= static_cast<uint16_t>(ms16_[(s - 1) % kSecCap] - ms16_[(s - 2) % kSecCap]);
  return ms;
}

}  // namespace power
