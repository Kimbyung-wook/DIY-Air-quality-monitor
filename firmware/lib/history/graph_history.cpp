#include "graph_history.h"

#include <stdlib.h>

#include "aq_util.h"  // crc32·epochValid

#include <string.h>

namespace hist {

namespace {

void put16(uint8_t* p, uint16_t v) {
  p[0] = static_cast<uint8_t>(v);
  p[1] = static_cast<uint8_t>(v >> 8);
}
void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}
uint16_t get16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
uint32_t get32(const uint8_t* p) {
  uint32_t v = 0;
  for (int i = 3; i >= 0; --i) v = (v << 8) | p[i];
  return v;
}
void putf(uint8_t* p, float f) {
  uint32_t u;
  memcpy(&u, &f, 4);
  put32(p, u);
}
float getf(const uint8_t* p) {
  const uint32_t u = get32(p);
  float f;
  memcpy(&f, &u, 4);
  return f;
}

constexpr uint16_t kMinPerTen = 10;   // 1분 점 10개 = 10분

}  // namespace

// 항목별 양자화 (ui::ItemId 순서). 값 = (q - zero) / div, q 0~65534
//   온도   0.01°C, −50~605°C   SHT45 −45~130°C (T = −45 + 175·raw/65535), SEN68 int16/200
//   습도   0.01%RH, 0~655      0~100 (SHT45 −6~119를 드라이버가 0~100으로 자름)
//   PM1·2.5·10  0.1ug/m³, 0~6553  SEN68 uint16/10 (측정 범위 0~1000)
//   CO2    1ppm, 0~65534       SCD41 uint16 (측정 범위 0~40000)
//   CO     0.01ppm, 0~655      ZE07-CO 0~500ppm, 해상도 0.1
//   VOC·NOx 지수 0.01, 0~655   SEN68 int16/10, 지수 1~500
//   HCHO   0.1ppb, 0~6553      SEN68 uint16/10 (측정 범위 0~1000ppb)
const Quant& quant(int item) {
  static const Quant kQuant[kItems] = {
      {100, 5000},  // 온도
      {100, 0},     // 습도
      {10, 0},      // PM1
      {1, 0},       // CO2
      {10, 0},      // PM2.5
      {100, 0},     // CO
      {10, 0},      // PM10
      {100, 0},     // VOC
      {100, 0},     // NOx
      {10, 0},      // HCHO
  };
  static const Quant kOne = {1, 0};
  return (item >= 0 && item < kItems) ? kQuant[item] : kOne;
}

uint16_t quantize(int item, float v) {
  if (isnan(v)) return kQNan;
  const Quant& q = quant(item);
  const double x = static_cast<double>(v) * q.div + q.zero;  // ±inf도 아래에서 끝값으로
  if (!(x > 0.0)) return 0;
  if (x >= kQMax) return kQMax;
  return static_cast<uint16_t>(x + 0.5);
}

float dequantize(int item, uint16_t q) {
  if (q == kQNan) return NAN;
  const Quant& z = quant(item);
  return static_cast<float>(static_cast<int32_t>(q) - z.zero) / static_cast<float>(z.div);
}

namespace {
void* defaultAlloc(size_t bytes) { return malloc(bytes); }
void defaultFree(void* p) { free(p); }
TierAllocFn g_alloc = defaultAlloc;
TierFreeFn g_free = defaultFree;
}  // namespace

void setTierAllocator(TierAllocFn alloc, TierFreeFn free_fn) {
  g_alloc = alloc != nullptr ? alloc : defaultAlloc;
  g_free = free_fn != nullptr ? free_fn : defaultFree;
}
void* tierAlloc(size_t bytes) { return g_alloc(bytes); }
void tierFree(void* p) {
  if (p != nullptr) g_free(p);
}

const PeriodInfo& periodInfo(int p) {
  static const PeriodInfo kInfo[kPeriodCount] = {{10, 60, 360}, {60, 60, 360}, {600, 144, 432}, {14400, 180, 180}};  // B8 (0.3.1): 10분 60분·1시간 6시간
  return kInfo[(p >= 0 && p < kPeriodCount) ? p : 0];
}

void Acc::add(float v) {
  if (isnan(v)) return;
  sum_ += v;
  ++n_;
  if (isnan(mn_) || v < mn_) mn_ = v;
  if (isnan(mx_) || v > mx_) mx_ = v;
}

void Acc::add(const Point& p, uint32_t weight) {
  if (!p.valid() || weight == 0) return;
  sum_ += static_cast<double>(p.avg) * weight;
  n_ += weight;
  const float lo = isnan(p.min) ? p.avg : p.min, hi = isnan(p.max) ? p.avg : p.max;
  if (isnan(mn_) || lo < mn_) mn_ = lo;
  if (isnan(mx_) || hi > mx_) mx_ = hi;
}

Point Acc::result() const {
  Point p;
  if (n_ == 0) return p;
  p.avg = static_cast<float>(sum_ / n_);
  p.min = mn_;
  p.max = mx_;
  return p;
}

void encodeRecord(const Record& r, uint8_t out[kRecordSize]) {
  put16(out, kRecordMagic);
  out[2] = kRecordVersion;
  out[3] = r.boot_first ? 1 : 0;
  put32(out + 4, r.epoch);
  uint8_t* p = out + 8;
  for (int i = 0; i < kItems; ++i) {
    putf(p, r.p[i].avg);
    putf(p + 4, r.p[i].min);
    putf(p + 8, r.p[i].max);
    p += 12;
  }
  put32(out + kRecordSize - 4, util::crc32(out, kRecordSize - 4));
}

bool decodeRecord(const uint8_t* in, Record* out) {
  if (get16(in) != kRecordMagic || in[2] != kRecordVersion) return false;
  if (get32(in + kRecordSize - 4) != util::crc32(in, kRecordSize - 4)) return false;
  out->boot_first = (in[3] & 1) != 0;
  out->epoch = get32(in + 4);
  const uint8_t* p = in + 8;
  for (int i = 0; i < kItems; ++i) {
    out->p[i].avg = getf(p);
    out->p[i].min = getf(p + 4);
    out->p[i].max = getf(p + 8);
    p += 12;
  }
  return true;
}

constexpr uint32_t Recorder::kFourSpan;
constexpr uint16_t Recorder::kTenPerFour;
constexpr uint16_t Recorder::kMinTenPerFour;
constexpr uint32_t Recorder::kFourTzOffset;

Recorder::Recorder() {}

template <size_t N>
void Recorder::pushTier(Tier<N>& tier, TierState& st, uint32_t period_s, const Point* pts, uint32_t epoch,
                        bool boot_first) {
  uint32_t gaps = 0;
  if (st.any) {
    const bool boundary = boot_first || st.boundary_pending;
    if (util::epochValid(epoch) && util::epochValid(st.last_epoch) && epoch > st.last_epoch) {
      const uint32_t d = (epoch - st.last_epoch + period_s / 2) / period_s;
      gaps = d > 0 ? d - 1 : 0;
    } else if (boundary) {
      gaps = 1;  // 시각을 몰라 꺼져 있던 길이를 모름: 경계 표시만
    }
  }
  if (gaps > N) gaps = N;
  for (uint32_t g = 0; g < gaps; ++g) tier.pushEmpty();
  tier.push(pts);
  st.any = true;
  st.boundary_pending = false;
  st.last_epoch = epoch;  // 모르면 0: 다음 점과의 간격을 계산하지 않음
}

uint8_t Recorder::add(const float* v, uint32_t now_ms, uint32_t epoch) {
  if (!started_) {
    started_ = true;
    bucket_start_ms_ = now_ms;
    s10_start_ms_ = now_ms;
  }
  while (now_ms - s10_start_ms_ >= 10000u) {  // 10초 점 (10분 그래프)
    s10_start_ms_ += 10000u;
    Point s[kItems];
    for (int i = 0; i < kItems; ++i) {
      s[i] = s10_acc_[i].result();
      s10_acc_[i].reset();
    }
    m10_.push(s);
  }
  uint8_t closed = 0;
  while (now_ms - bucket_start_ms_ >= 60000u) {
    bucket_start_ms_ += 60000u;
    Point m[kItems];
    for (int i = 0; i < kItems; ++i) {
      m[i] = min_acc_[i].result();
      min_acc_[i].reset();
      ten_acc_[i].add(m[i], 1);
    }
    // 1분 점: 시각과 함께 (재부팅 뒤 꺼져 있던 시간을 비우려고, DEC-DATA-02). 10개 모이면 묶어서 플래시로
    if (min_rec_n_ >= kMinPerTen) min_rec_n_ = 0;  // 지난 묶음은 이미 내보냄
    Record& mr = min_recs_[min_rec_n_++];
    mr.epoch = epoch;
    mr.boot_first = first_minute_after_boot_;
    first_minute_after_boot_ = false;
    for (int i = 0; i < kItems; ++i) mr.p[i] = m[i];
    pushTier(h1_, st1_, periodInfo(k1h).seconds, m, epoch, mr.boot_first);
    if (++ten_n_ < kMinPerTen) continue;
    ten_n_ = 0;
    closed |= 1u << k1h;

    Record& r = last_rec_[0];
    r.epoch = epoch;
    r.boot_first = first_after_boot_[0];
    first_after_boot_[0] = false;
    for (int i = 0; i < kItems; ++i) {
      r.p[i] = ten_acc_[i].result();
      ten_acc_[i].reset();
    }
    pushTier(h24_, st24_, periodInfo(k24h).seconds, r.p, r.epoch, r.boot_first);
    closed |= 1u << k24h;
    closed |= addToFour(r.p, epoch, true);
  }
  for (int i = 0; i < kItems; ++i) {
    min_acc_[i].add(v[i]);
    s10_acc_[i].add(v[i]);
  }
  return closed;
}

uint8_t Recorder::restore(int period, const Record& r) {
  if (period == k1h) pushTier(h1_, st1_, periodInfo(k1h).seconds, r.p, r.epoch, r.boot_first);
  else if (period == k30d) pushTier(d30_, st30_, periodInfo(k30d).seconds, r.p, r.epoch, r.boot_first);
  if (period != k24h) return 0;
  pushTier(h24_, st24_, periodInfo(k24h).seconds, r.p, r.epoch, r.boot_first);
  return addToFour(r.p, r.epoch, false);  // 마지막 4시간 점 뒤의 10분 점을 고정 칸으로 (B5)
}

// 4시간 칸 닫기: 10분 점이 kMinTenPerFour개 이상이면 4시간 점 (시각 = 칸 끝, 시각 모름 모드면 0)
uint8_t Recorder::closeFour(bool live) {
  const uint16_t n = four_n_;
  const uint32_t slot = four_slot_;
  four_n_ = 0;
  if (n < (slot ? kMinTenPerFour : kTenPerFour)) {
    for (Acc& a : four_acc_) a.reset();
    return 0;
  }
  Record& q = last_rec_[1];
  q.epoch = slot ? slot * kFourSpan - kFourTzOffset : 0;  // 칸 끝 (UTC epoch)
  q.boot_first = live && first_after_boot_[1];
  if (live) first_after_boot_[1] = false;
  for (int i = 0; i < kItems; ++i) {
    q.p[i] = four_acc_[i].result();
    four_acc_[i].reset();
  }
  pushTier(d30_, st30_, kFourSpan, q.p, q.epoch, q.boot_first);
  return 1u << k30d;
}

uint8_t Recorder::addToFour(const Point* p, uint32_t epoch, bool live) {
  if (!util::epochValid(epoch)) {
    // 시각 모름: 순서를 알 수 없는 옛 기록은 모으지 않고, 실시간은 이번 부팅 연속 24개로 (시각 0)
    if (!live) {
      for (Acc& a : four_acc_) a.reset();
      four_n_ = 0;
      four_slot_ = 0;
      return 0;
    }
    if (four_slot_ != 0) {  // 시각을 알던 칸에서 넘어옴 (시계를 잃는 일은 보통 없음): 그 칸은 닫음
      const uint8_t c = closeFour(live);
      four_slot_ = 0;
      for (int i = 0; i < kItems; ++i) four_acc_[i].add(p[i], 1);
      four_n_ = 1;
      return c;
    }
    for (int i = 0; i < kItems; ++i) four_acc_[i].add(p[i], 1);
    return ++four_n_ >= kTenPerFour ? closeFour(live) : 0;
  }
  // 복원: 마지막 4시간 점의 시각을 모르면 순서를 알 수 없어 모으지 않음
  if (!live && st30_.any && !util::epochValid(st30_.last_epoch)) return 0;
  const uint32_t slot = (epoch + kFourTzOffset - 1) / kFourSpan + 1;  // 10분 점 시각 = 구간 끝 → 칸 경계에 끝난 점은 앞 칸
  uint8_t closed = 0;
  if (four_n_ > 0 && four_slot_ != slot) {
    if (four_slot_ == 0) {  // 시각 모름 모드 조각: 시각을 알게 됐으니 버림 (10분 점은 24시간 기록에 남음)
      for (Acc& a : four_acc_) a.reset();
      four_n_ = 0;
    } else {
      closed = closeFour(live);
    }
  }
  // 이미 4시간 점이 있는 칸 (꽉 차서 닫힌 칸, 옛 형식의 점이 걸친 칸, 시계가 뒤로 감): 건너뜀
  const uint32_t slot_start = (slot - 1) * kFourSpan - kFourTzOffset;
  if (st30_.any && util::epochValid(st30_.last_epoch) && slot_start < st30_.last_epoch) return closed;
  four_slot_ = slot;
  for (int i = 0; i < kItems; ++i) four_acc_[i].add(p[i], 1);
  if (++four_n_ >= kTenPerFour) closed |= closeFour(live);
  return closed;
}

void Recorder::finishRestore() {
  st1_.boundary_pending = st1_.any;
  st24_.boundary_pending = st24_.any;
  st30_.boundary_pending = st30_.any;
}

size_t Recorder::size(int period) const {
  switch (period) {
    case k10m: return m10_.size();
    case k1h: return h1_.size();
    case k24h: return h24_.size();
    case k30d: return d30_.size();
    default: return 0;
  }
}

uint32_t Recorder::pushed(int period) const {
  switch (period) {
    case k10m: return m10_.pushed();
    case k1h: return h1_.pushed();
    case k24h: return h24_.pushed();
    case k30d: return d30_.pushed();
    default: return 0;
  }
}

Point Recorder::at(int period, int item, size_t i) const {
  if (item < 0 || item >= kItems || i >= size(period)) return Point();
  switch (period) {
    case k10m: return m10_.at(item, i);
    case k1h: return h1_.at(item, i);
    case k24h: return h24_.at(item, i);
    case k30d: return d30_.at(item, i);
    default: return Point();
  }
}

}  // namespace hist
