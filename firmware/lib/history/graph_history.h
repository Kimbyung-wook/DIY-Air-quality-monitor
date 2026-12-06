// 그래프 기록 10분 / 1시간 / 24시간 / 30일 (REQ-UI-16·17, REQ-DATA-01~03, DEC-UI-31). 하드웨어 무관, native 테스트: test/test_history
//
// - 1초마다 항목 10개 값을 넣으면 1분 구간의 평균·최소·최대를 만든다 (NaN은 빼고, 구간이 모두 NaN이면 점도 NaN)
// - 한 화면 = 10초 점 60개 (10분), 1분 점 60개 (1시간), 10분 점 144개 (24시간), 4시간 점 180개 (30일)
// - 보관 (그래프 시간 이동, REQ-UI-51, DEC-UI-40, B8 0.3.1): 10초 점 360개 = 60분 (RAM만), 1분 점 360개 = 6시간,
//   10분 점 432개 = 3일, 4시간 점 180개 = 30일 (1분·10분·4시간은 플래시에도. 1분 점은 10개씩 묶어 10분마다, DEC-DATA-02). 1분 점 10개 → 10분 점
// - 1분·10분 구간은 가동시간(millis) 기준으로 끊는다. 10분·4시간 점이 닫히면 그 점을 Record로 내보내 플래시에 덧붙인다
// - 4시간 점 (B5, 0.3.0): 시각 기준 고정 칸 ((epoch + kFourTzOffset) / 14400 = 한국 시각 00·04·08·12·16·20시, 사용자 결정
//   2026-12-06). 10분 점(끝난 시각)이 속한 칸에 모으고,
//   칸이 24개로 차거나 다음 칸의 10분 점이 오면 닫는다. 10분 점이 kMinTenPerFour개(1시간) 이상이면 4시간 점, 모자라면 버림
//   (10분 점은 24시간 기록에 남음). 4시간 점 시각 = 칸 끝. 재부팅이 잦아도 같은 칸의 조각이 모임 (복원 경로·실시간 경로 같은 상태)
//   시각을 모르면 (허브 시각 없음): 이번 부팅의 연속 10분 점 24개 → 시각 0인 4시간 점 (예전 방식). 시각을 알게 되면 그 조각은 버림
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
  uint32_t seconds;   // 한 점의 길이
  uint16_t points;    // 한 화면 점 개수 (그래프 폭)
  uint16_t capacity;  // 보관하는 점 개수 (시간 이동으로 볼 수 있는 범위, points의 배수)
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

// RAM 저장형: 값 하나를 uint16로 줄여 담는다 (내부 구현. 플래시 Record·at()의 Point는 float 그대로).
//   값 = (q - zero) / div. q는 0~0xFFFE로 자르고(범위 밖은 끝값), 0xFFFF = NaN(빈 점).
//   오차는 1/(2·div) 이하. 항목별 범위는 센서 데이터시트·드라이버 출력 범위를 덮게 잡았다 (graph_history.cpp kQuant).
struct Quant {
  uint16_t div;   // 1 / 해상도 (예: 100 → 0.01)
  uint16_t zero;  // 0에 해당하는 q (음수 온도용)
};
const Quant& quant(int item);
constexpr uint16_t kQNan = 0xFFFF;
constexpr uint16_t kQMax = 0xFFFE;
uint16_t quantize(int item, float v);
float dequantize(int item, uint16_t q);
// 표현할 수 있는 가장 작은·큰 값 (자르기 경계)
inline float quantMin(int item) { return dequantize(item, 0); }
inline float quantMax(int item) { return dequantize(item, kQMax); }

// 단 버퍼 할당 (0.3.2): 펌웨어는 IRAM(32비트 접근 전용 힙)을 먼저 쓰고 모자라면 일반 RAM (main.cpp).
// 기본은 malloc/free. 실패(nullptr)하면 그 단은 비어 있는 채로 동작 (점을 넣어도 size 0, at은 빈 점)
using TierAllocFn = void* (*)(size_t bytes);
using TierFreeFn = void (*)(void* p);
void setTierAllocator(TierAllocFn alloc, TierFreeFn free_fn);  // nullptr이면 기본
void* tierAlloc(size_t bytes);
void tierFree(void* p);

// 한 단(tier)의 원형 버퍼: 점 N개 × 항목 10개 × (평균·최소·최대) uint16. head/size는 단마다 하나
// 저장은 uint16 두 개를 uint32 하나에 묶어 32비트 읽기·쓰기만 한다 (ESP32 IRAM 힙은 8·16비트 접근이 예외, 0.3.2).
// volatile: 컴파일러가 16비트 읽기로 줄이지 못하게
template <size_t N>
class Tier {
 public:
  static constexpr size_t kHalves = kItems * 3;            // 점 하나 uint16 30개
  static constexpr size_t kWords = (kHalves + 1) / 2;      // = uint32 15개 (60B)
  static constexpr size_t kBytes = N * kWords * sizeof(uint32_t);

  Tier() : w_(static_cast<uint32_t*>(tierAlloc(kBytes))) {}
  ~Tier() { tierFree(w_); }
  Tier(const Tier&) = delete;
  Tier& operator=(const Tier&) = delete;
  bool ok() const { return w_ != nullptr; }

  // pts = 항목 kItems개
  void push(const Point* pts) {
    uint16_t h[kWords * 2];
    for (int k = 0; k < kItems; ++k) {
      h[k * 3] = quantize(k, pts[k].avg);
      h[k * 3 + 1] = quantize(k, pts[k].min);
      h[k * 3 + 2] = quantize(k, pts[k].max);
    }
    for (size_t j = kHalves; j < kWords * 2; ++j) h[j] = kQNan;
    store(h);
  }
  void pushEmpty() {
    uint16_t h[kWords * 2];
    for (size_t j = 0; j < kWords * 2; ++j) h[j] = kQNan;
    store(h);
  }
  size_t size() const { return size_; }
  // 지금까지 넣은 점 수 (보관분이 차도 계속 늚). 그래프 끌기 중 새 점 보정 (DEC-UI-43)
  uint32_t pushed() const { return pushed_; }
  static constexpr size_t capacity() { return N; }
  // 0 = 가장 오래된 점, size()-1 = 가장 최근
  Point at(int item, size_t i) const {
    if (w_ == nullptr || i >= size_) return Point();
    const volatile uint32_t* p = w_ + ((head_ + N - size_ + i) % N) * kWords;
    const uint16_t a = half(p, item * 3);
    if (a == kQNan) return Point();
    return Point(dequantize(item, a), dequantize(item, half(p, item * 3 + 1)), dequantize(item, half(p, item * 3 + 2)));
  }
  void clear() { head_ = size_ = 0; }

 private:
  static_assert(N < 0xFFFF, "head/size uint16");
  static uint16_t half(const volatile uint32_t* p, size_t idx) {
    const uint32_t w = p[idx >> 1];
    return static_cast<uint16_t>((idx & 1) ? (w >> 16) : (w & 0xFFFF));
  }
  void store(const uint16_t* h) {
    ++pushed_;
    if (w_ == nullptr) return;
    volatile uint32_t* p = w_ + head_ * kWords;
    for (size_t j = 0; j < kWords; ++j) p[j] = static_cast<uint32_t>(h[2 * j]) | (static_cast<uint32_t>(h[2 * j + 1]) << 16);
    head_ = static_cast<uint16_t>((head_ + 1) % N);
    if (size_ < N) ++size_;
  }

  uint32_t* w_;
  uint16_t head_ = 0, size_ = 0;
  uint32_t pushed_ = 0;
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

class Recorder {
 public:
  Recorder();

  // 1초마다 (더 자주 불러도 됨). v = 항목 10개 (NaN 가능), epoch = 지금 시각 (모르면 0).
  // 닫힌 점이 있으면 비트로 알림: bit k24h = 10분 점, bit k30d = 4시간 점 → lastRecord(p)를 저장.
  // bit k1h = 1분 점 10개 묶음 (10분 점과 같은 때) → minuteBatch()를 저장 (DEC-DATA-02)
  uint8_t add(const float* v, uint32_t now_ms, uint32_t epoch);

  const Record& lastRecord(int period) const { return last_rec_[period == k30d ? 1 : 0]; }
  // 지난 10분의 1분 점 Record (n = 10, 시각 = 그 1분이 끝난 시각). add가 bit k1h를 돌려준 직후에만 유효
  const Record* minuteBatch(int* n) const {
    *n = min_rec_n_;
    return min_recs_;
  }

  // 플래시에서 읽은 기록을 순서대로 넣는다 (부팅 직후, add 전에). period = k1h, k24h 또는 k30d.
  // 순서: k30d → k24h → k1h. 마지막 4시간 점 뒤의 10분 점은 고정 칸으로 다시 모음 (B5):
  // 칸이 닫히면 bit k30d를 돌려줌 → lastRecord(k30d)를 저장. 열린 마지막 칸은 부팅 뒤 10분 점이 이어서 채움
  uint8_t restore(int period, const Record& r);
  // 복원이 끝나면 한 번: 다음 새 점 앞에 부팅 경계를 둔다
  void finishRestore();

  size_t size(int period) const;
  uint32_t pushed(int period) const;  // 넣은 점 수 (줄지 않음, Tier::pushed)
  // i = 0 가장 오래된 점
  Point at(int period, int item, size_t i) const;
  static size_t capacity(int period) { return periodInfo(period).capacity; }  // 보관 점 수 (플래시 정리도 이만큼 남김)

  static constexpr uint32_t kFourSpan = 14400;    // 4시간 칸 (초)
  static constexpr uint16_t kTenPerFour = 24;     // 10분 점 24개 = 꽉 찬 칸
  static constexpr uint16_t kMinTenPerFour = 6;   // 칸에 10분 점이 이만큼(1시간) 있어야 4시간 점 (B5, 사용자 확정 2026-12-06)
  static constexpr uint32_t kFourTzOffset = 9 * 3600;  // 칸 경계 시간대: KST (UTC+9, 서머타임 없음). 허브 시각은 UTC epoch

 private:
  struct TierState {
    uint32_t last_epoch = 0;
    bool any = false;            // 점이 하나라도 있었는지
    bool boundary_pending = false;
  };
  template <size_t N>
  void pushTier(Tier<N>& tier, TierState& st, uint32_t period_s, const Point* pts, uint32_t epoch, bool boot_first);
  // 10분 점 하나를 4시간 칸에 (live = 실시간 add, false = 복원). 4시간 점이 닫히면 bit k30d
  uint8_t addToFour(const Point* p, uint32_t epoch, bool live);
  uint8_t closeFour(bool live);

  // uint16 양자화 (점 하나 60B): 1332점 × 60B ≈ 78.0KB (0.3.0 1032점 61.9KB, 예전 한 화면분 444점 26.6KB, DEC-UI-40·B8).
  // 0.3.2: 점 버퍼는 단마다 따로 할당 (tierAlloc, 펌웨어는 IRAM 먼저). Recorder 객체 자체는 누적기·Record 몇 KB
 public:
  static constexpr size_t kTierBytes = 1332 * 60;  // 네 단 버퍼 합 (시험·로그용)
  bool tiersOk() const { return m10_.ok() && h1_.ok() && h24_.ok() && d30_.ok(); }
 private:
  Tier<360> m10_;  // 10초 점 (10분 그래프, 60분 보관)
  Tier<360> h1_;   // 1분 점 (6시간)
  Tier<432> h24_;  // 10분 점 (3일)
  Tier<180> d30_;  // 4시간 점 (30일)
  TierState st1_, st24_, st30_;

  bool started_ = false;
  uint32_t bucket_start_ms_ = 0;
  uint32_t s10_start_ms_ = 0;
  Acc s10_acc_[kItems];     // 지금 10초 구간 (1초 값)
  Acc min_acc_[kItems];     // 지금 1분 구간 (1초 값)
  Acc ten_acc_[kItems];     // 지금 10분 구간 (1분 점)
  Acc four_acc_[kItems];    // 지금 4시간 칸 (10분 점)
  uint16_t ten_n_ = 0, four_n_ = 0;  // 들어간 자식 점 개수 (빈 점 포함)
  uint32_t four_slot_ = 0;           // 지금 칸 번호 + 1 ((epoch + kFourTzOffset)/14400 + 1), 0 = 시각 모름 모드
  bool first_after_boot_[2] = {true, true};
  Record last_rec_[2];
  bool first_minute_after_boot_ = true;
  Record min_recs_[10];  // 이번 10분의 1분 점 (kMinPerTen, 플래시에 묶어 씀)
  uint8_t min_rec_n_ = 0;
};

}  // namespace hist
