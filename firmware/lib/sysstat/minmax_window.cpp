#include "minmax_window.h"

namespace sysstat {

void MinMaxWindow::advance(uint32_t now_ms) {
  if (!started_) {
    started_ = true;
    last_ms_ = now_ms;
    return;
  }
  uptime_ms_ += static_cast<uint32_t>(now_ms - last_ms_);  // 넘침 안전 (부호 없는 뺄셈)
  last_ms_ = now_ms;
  const uint64_t h64 = uptime_ms_ / kSlotMs;
  const uint32_t h = h64 > 0xFFFFFFFFULL ? 0xFFFFFFFFUL : static_cast<uint32_t>(h64);
  if (h == hour_) return;
  // 지나간 칸을 비움 (24칸 이상 지났으면 전부)
  const uint32_t gap = h - hour_;
  const uint32_t n = gap >= static_cast<uint32_t>(kSlots) ? static_cast<uint32_t>(kSlots) : gap;
  for (uint32_t i = 1; i <= n; ++i) slots_[(hour_ + i) % kSlots] = Slot();
  hour_ = h;
}

void MinMaxWindow::add(uint32_t value, uint32_t now_ms) {
  advance(now_ms);
  Slot& s = slots_[hour_ % kSlots];
  if (!s.used) {
    s.used = true;
    s.mn = s.mx = value;
    return;
  }
  if (value < s.mn) s.mn = value;
  if (value > s.mx) s.mx = value;
}

bool MinMaxWindow::empty() const {
  for (int i = 0; i < kSlots; ++i)
    if (slots_[i].used) return false;
  return true;
}

uint32_t MinMaxWindow::min() const {
  bool any = false;
  uint32_t m = 0;
  for (int i = 0; i < kSlots; ++i) {
    if (!slots_[i].used) continue;
    if (!any || slots_[i].mn < m) m = slots_[i].mn;
    any = true;
  }
  return m;
}

uint32_t MinMaxWindow::max() const {
  uint32_t m = 0;
  for (int i = 0; i < kSlots; ++i)
    if (slots_[i].used && slots_[i].mx > m) m = slots_[i].mx;
  return m;
}

}  // namespace sysstat
