// 0.1초 전압 표본 그대로 (사용자 2026-12-27 "0.1 초로 계측하고 이렇게 빠른 주기를 로깅해서 전압 분석에 활용"). 하드웨어 무관, test_power
// 표본 하나 = 핀 16회 평균 × 분압비 + 보정 오프셋 (레일 mV, 0 = 값 없음) + 앞 표본과의 실제 간격 ms. RAM만, 최근 약 65초
#pragma once

#include <stdint.h>

#include "power_monitor.h"

namespace power {

constexpr uint32_t kSampleMs = 100;      // 재는 간격
constexpr uint32_t kSampleLateMs = 150;  // 간격이 이 이상이면 늦은 표본

// 재는 때: 100ms 눈금을 지킴. 50ms 이상 밀리면 밀린 때부터 다시 100ms (밀린 만큼 몰아서 재지 않음, 간격은 늘 50ms 넘음)
class SampleClock {
 public:
  bool due(uint32_t now_ms);

 private:
  bool started_ = false;
  uint32_t next_ms_ = 0;
};

class VoltageRaw {
 public:
  static constexpr int kCap = 650;  // 6B × 650 = 3,900B

  // ms = 실제로 잰 가동 ms
  void add(uint32_t ms, uint16_t v5_mv, uint16_t v33_mv);

  // 번호 first() ≤ seq < end()
  uint32_t first() const { return end_ - base_ < kCap ? base_ : end_ - kCap; }
  uint32_t end() const { return end_; }
  uint16_t mv(uint32_t seq, int ch) const { return s_[seq % kCap].mv[ch]; }
  uint16_t gapMs(uint32_t seq) const { return s_[seq % kCap].gap; }  // 앞 표본과의 간격 (앞이 없으면 0)
  uint32_t msOf(uint32_t seq) const;

  uint32_t maxGapMs() const { return max_gap_; }  // 부팅 뒤 가장 긴 간격
  uint32_t late() const { return late_; }         // 부팅 뒤 늦은 표본 수

 private:
  struct Sample {
    uint16_t mv[2], gap;
  };
  Sample s_[kCap] = {};
  uint32_t end_ = 0, base_ = 0;  // base_: 간격이 16비트를 넘게 멈췄으면 여기부터 새로 이어짐
  uint32_t last_ms_ = 0, max_gap_ = 0, late_ = 0;
};

}  // namespace power
