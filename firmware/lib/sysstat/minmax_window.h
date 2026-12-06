// 최근 24시간 최소·최대 (B9 0.3.1: 여유 힙 free_heap_min_24h·free_heap_max_24h). 하드웨어 무관, native 테스트: test/test_sysstat
//
// - 가동시간 1시간 칸 24개 고리. 칸마다 그 시간에 넣은 값의 최소·최대
// - min()/max() = 지금 칸 + 앞 23칸 → 최근 23~24시간 (칸 경계에 따라). 켠 지 24시간 전이면 켠 뒤 값 전부
// - 시각(허브 시각)과 무관하게 millis 기준. millis 넘침(49.7일)에도 경과만 더하므로 안전 (49일 안에 한 번 이상 add)
#pragma once

#include <stdint.h>

namespace sysstat {

class MinMaxWindow {
 public:
  static const uint32_t kSlotMs = 3600UL * 1000UL;  // 1시간
  static const int kSlots = 24;

  void add(uint32_t value, uint32_t now_ms);
  bool empty() const;
  // 값이 없으면 0
  uint32_t min() const;
  uint32_t max() const;

 private:
  struct Slot {
    uint32_t mn = 0, mx = 0;
    bool used = false;
  };
  void advance(uint32_t now_ms);

  Slot slots_[kSlots];
  bool started_ = false;
  uint32_t last_ms_ = 0;
  uint64_t uptime_ms_ = 0;  // 첫 add부터 경과
  uint32_t hour_ = 0;       // 지금 칸 번호 (uptime_ms_ / kSlotMs)
};

}  // namespace sysstat
