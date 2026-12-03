// 그래프용 측정 이력 (고정 크기 링 버퍼). 하드웨어 무관, native 테스트: test/test_menu
//
// 1초마다 들어오는 값을 interval 동안 평균내어 한 점으로 저장한다 (NaN은 평균에서 제외,
// 구간 전체가 NaN이면 그 점도 NaN = 그래프에서 끊김). 기본 240점 × 1분 = 4시간.
#pragma once

#include <math.h>
#include <stddef.h>
#include <stdint.h>

namespace ui {

template <size_t N>
class History {
 public:
  explicit History(uint32_t interval_ms = 60000) : interval_ms_(interval_ms) {}

  // 측정값 하나 추가. 구간이 끝나면 평균을 한 점으로 저장하고 true.
  bool add(float v, uint32_t now_ms) {
    if (!started_) {
      started_ = true;
      bucket_start_ms_ = now_ms;
    }
    bool pushed = false;
    while (now_ms - bucket_start_ms_ >= interval_ms_) {
      push(count_ > 0 ? sum_ / count_ : NAN);
      sum_ = 0.0f;
      count_ = 0;
      bucket_start_ms_ += interval_ms_;
      pushed = true;
    }
    if (!isnan(v)) {
      sum_ += v;
      ++count_;
    }
    return pushed;
  }

  size_t size() const { return size_; }
  static constexpr size_t capacity() { return N; }

  // i = 0이 가장 오래된 점, size()-1이 가장 최근
  float at(size_t i) const { return buf_[(head_ + N - size_ + i) % N]; }

  // NaN을 뺀 최소·최대. 값이 하나도 없으면 false
  bool range(float* lo, float* hi) const {
    bool any = false;
    for (size_t i = 0; i < size_; ++i) {
      const float v = at(i);
      if (isnan(v)) continue;
      if (!any || v < *lo) *lo = v;
      if (!any || v > *hi) *hi = v;
      any = true;
    }
    return any;
  }

 private:
  void push(float v) {
    buf_[head_] = v;
    head_ = (head_ + 1) % N;
    if (size_ < N) ++size_;
  }

  float buf_[N] = {};
  size_t head_ = 0;
  size_t size_ = 0;
  uint32_t interval_ms_;
  uint32_t bucket_start_ms_ = 0;
  bool started_ = false;
  float sum_ = 0.0f;
  uint32_t count_ = 0;
};

}  // namespace ui
