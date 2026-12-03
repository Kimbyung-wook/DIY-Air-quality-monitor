// 그래프 기록 10분 / 1시간 / 24시간 / 30일 (REQ-UI-16·17, REQ-DATA-01~03, DEC-UI-31). 하드웨어 무관, native 테스트: test/test_history
//
// - 1초마다 항목 10개 값을 넣으면 1분 구간의 평균·최소·최대를 만든다 (NaN은 빼고, 구간이 모두 NaN이면 점도 NaN)
// - 10초 점 60개 = 10분 (RAM만, DEC-UI-31), 1분 점 60개 = 1시간 (RAM만), 1분 점 10개 → 10분 점 144개 = 24시간, 10분 점 24개 → 4시간 점 180개 = 30일
// - 구간은 가동시간(millis) 기준으로 끊는다. 10분·4시간 점이 닫히면 그 점을 Record로 내보내 플래시에 덧붙인다
// - 시각(epoch, 허브가 준 시각 DEC-NET-02)은 Record에 같이 적는다. 다시 읽을 때 두 점의 시각 차이만큼 빈 점(NaN)을 넣어
//   꺼져 있던 시간을 그래프에 비워 둔다. 시각을 모르면 (0) 부팅 경계에 빈 점 하나만 넣고 이어 붙인다
#pragma once

#include <math.h>
#include <stddef.h>
#include <stdint.h>

namespace hist {

constexpr int kItems = 10;  // ui::kItemCount와 같음 (메인 순서)

enum Period : uint8_t { k10m, k1h, k24h, k30d, kPeriodCount };

struct PeriodInfo {
  uint32_t seconds;  // 한 점의 길이
  uint16_t points;   // 점 개수 (그래프 폭)
};
const PeriodInfo& periodInfo(int p);

struct Point {
  float avg, min, max;
  Point() : avg(NAN), min(NAN), max(NAN) {}
  Point(float a, float lo, float hi) : avg(a), min(lo), max(hi) {}
  bool valid() const { return !isnan(avg); }
};

// 구간 누적 (평균은 값 개수로 가중)
class Acc {
 public:
  void add(float v);
  void add(const Point& p, uint32_t weight);
  Point result() const;
  void reset() { *this = Acc(); }
  uint32_t count() const { return n_; }

 private:
  double sum_ = 0;
  uint32_t n_ = 0;
  float mn_ = NAN, mx_ = NAN;
};

template <size_t N>
class Ring {
 public:
  void push(const Point& p) {
    buf_[head_] = p;
    head_ = (head_ + 1) % N;
    if (size_ < N) ++size_;
  }
  size_t size() const { return size_; }
  static constexpr size_t capacity() { return N; }
  // 0 = 가장 오래된 점, size()-1 = 가장 최근
  const Point& at(size_t i) const { return buf_[(head_ + N - size_ + i) % N]; }
  void clear() { head_ = size_ = 0; }

 private:
  Point buf_[N];
  size_t head_ = 0, size_ = 0;
};

// 플래시에 덧붙이는 한 줄 (10분 점 또는 4시간 점, 항목 10개)
struct Record {
  uint32_t epoch = 0;        // 구간이 끝난 시각 (UTC 초), 0 = 모름
  bool boot_first = false;   // 부팅 후 첫 기록 (시각을 모를 때 부팅 경계 표시)
  Point p[kItems];
};

constexpr size_t kRecordSize = 132;  // magic 2 + 버전 1 + 플래그 1 + epoch 4 + float 30개 120 + CRC32 4
constexpr uint16_t kRecordMagic = 0x4851;  // "QH" (리틀 엔디언으로 'Q','H')
constexpr uint8_t kRecordVersion = 1;

void encodeRecord(const Record& r, uint8_t out[kRecordSize]);
// magic·버전·CRC가 맞으면 true
bool decodeRecord(const uint8_t* in, Record* out);

uint32_t crc32(const uint8_t* data, size_t len);

// 시각이 유효한지 (2024-01-01 이후)
inline bool epochValid(uint32_t t) { return t >= 1704067200u; }

class Recorder {
 public:
  Recorder();

  // 1초마다 (더 자주 불러도 됨). v = 항목 10개 (NaN 가능), epoch = 지금 시각 (모르면 0).
  // 닫힌 점이 있으면 비트로 알림: bit k24h = 10분 점, bit k30d = 4시간 점 → record(p)를 저장
  uint8_t add(const float* v, uint32_t now_ms, uint32_t epoch);

  const Record& lastRecord(int period) const { return last_rec_[period == k30d ? 1 : 0]; }

  // 플래시에서 읽은 기록을 순서대로 넣는다 (부팅 직후, add 전에). period = k24h 또는 k30d
  void restore(int period, const Record& r);
  // 복원이 끝나면 한 번: 다음 새 점 앞에 부팅 경계를 둔다
  void finishRestore();

  size_t size(int period) const;
  // i = 0 가장 오래된 점
  Point at(int period, int item, size_t i) const;
  static size_t capacity(int period) { return periodInfo(period).points; }

 private:
  struct TierState {
    uint32_t last_epoch = 0;
    bool any = false;            // 점이 하나라도 있었는지
    bool boundary_pending = false;
  };
  template <size_t N>
  void pushTier(Ring<N>* rings, TierState& st, uint32_t period_s, const Point* pts, uint32_t epoch, bool boot_first);

  Ring<60> m10_[kItems];   // 10초 점 (10분 그래프)
  Ring<60> h1_[kItems];
  Ring<144> h24_[kItems];
  Ring<180> d30_[kItems];
  TierState st24_, st30_;

  bool started_ = false;
  uint32_t bucket_start_ms_ = 0;
  uint32_t s10_start_ms_ = 0;
  Acc s10_acc_[kItems];     // 지금 10초 구간 (1초 값)
  Acc min_acc_[kItems];     // 지금 1분 구간 (1초 값)
  Acc ten_acc_[kItems];     // 지금 10분 구간 (1분 점)
  Acc four_acc_[kItems];    // 지금 4시간 구간 (10분 점)
  uint16_t ten_n_ = 0, four_n_ = 0;  // 들어간 자식 점 개수 (빈 점 포함)
  bool first_after_boot_[2] = {true, true};
  Record last_rec_[2];
};

}  // namespace hist
