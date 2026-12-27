// 전압 그래프 기록 (사용자 2026-12-27 "전압 그래프도 보여주게"). 하드웨어 무관, native 테스트: test/test_power
//
// 0.1초 표본(핀마다 16회 평균)의 평균·최저·최고를 1초 점으로 (Channel::second), 그것을 10초·1분 점으로 모음.
// RAM만 (플래시 저장 없음, lib/history와 따로): 재부팅하면 빈 그래프. '센서 값 무시'와 상관없이 늘 모음.
// 값은 레일 전압 mV (핀 × 분압비 × 보정 배율). avg 0 = 값 없음 (분압기 없음·표본 없음)
#pragma once

#include <stdint.h>

#include "power_monitor.h"

namespace power {

constexpr int kVoltChannels = 2;   // 0 = 전체 5V, 1 = 센서 3.3V
constexpr int kVoltPeriods = 3;    // 0 = 1분 (1초 점), 1 = 10분 (10초 점), 2 = 1시간 (1분 점)
constexpr int kVoltViewPoints = 60;  // 한 화면 점 수 (세 기간 모두)

class VoltageHistory {
 public:
  static constexpr int kSecCap = 160, kTenCap = 75, kMinCap = 75;  // 160초 / 12.5분 / 75분

  // Channel::update가 true일 때마다 (약 1초) 두 채널을 한 점으로. now_ms = 그 1초가 끝난 가동 ms
  void addSecond(uint32_t now_ms, const VoltPoint& v5, const VoltPoint& v33);

  static int cap(int period) { return period == 0 ? kSecCap : period == 1 ? kTenCap : kMinCap; }
  int size(int period) const;                          // 지금 있는 점 수
  uint32_t pushed(int period) const { return end_[period]; }  // 부팅 뒤 넣은 점 수 = 다음 점 번호
  VoltPoint at(int period, int ch, int i) const;       // i = 0이 가장 오래된 점. 범위 밖이면 값 없음

  // 1초 점을 번호로 (GET /api/voltage). first() ≤ seq < end()
  uint32_t first() const { return end_[0] - static_cast<uint32_t>(size(0)); }
  uint32_t end() const { return end_[0]; }
  uint32_t msOf(uint32_t seq) const;                   // 그 점이 끝난 가동 ms

 private:
  struct Acc {
    uint32_t sum = 0;
    uint16_t n = 0, min = 0, max = 0;
    void add(const VoltPoint& p);
    VoltPoint take();
  };
  VoltPoint sec_[kSecCap][kVoltChannels], ten_[kTenCap][kVoltChannels], min_[kMinCap][kVoltChannels];
  uint16_t ms16_[kSecCap] = {};  // 가동 ms 아래 16비트 (앞뒤 점 간격이 kGapMs 안이라 되살릴 수 있음)
  uint32_t end_[kVoltPeriods] = {};
  uint32_t base_ = 0;            // 1초 점: 이 번호부터 이어짐 (오래 멈췄으면 앞 점을 버림)
  uint32_t last_ms_ = 0;
  Acc acc_[2][kVoltChannels];    // [0] 10초, [1] 1분
  static constexpr uint32_t kGapMs = 60000;
};

}  // namespace power
