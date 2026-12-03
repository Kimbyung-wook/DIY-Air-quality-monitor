#include "graph_history.h"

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

constexpr uint16_t kTenPerFour = 24;  // 10분 점 24개 = 4시간
constexpr uint16_t kMinPerTen = 10;   // 1분 점 10개 = 10분

}  // namespace

const PeriodInfo& periodInfo(int p) {
  static const PeriodInfo kInfo[kPeriodCount] = {{10, 60}, {60, 60}, {600, 144}, {14400, 180}};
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

uint32_t crc32(const uint8_t* data, size_t len) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < len; ++i) {
    c ^= data[i];
    for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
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
  put32(out + kRecordSize - 4, crc32(out, kRecordSize - 4));
}

bool decodeRecord(const uint8_t* in, Record* out) {
  if (get16(in) != kRecordMagic || in[2] != kRecordVersion) return false;
  if (get32(in + kRecordSize - 4) != crc32(in, kRecordSize - 4)) return false;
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

Recorder::Recorder() {}

template <size_t N>
void Recorder::pushTier(Ring<N>* rings, TierState& st, uint32_t period_s, const Point* pts, uint32_t epoch,
                        bool boot_first) {
  uint32_t gaps = 0;
  if (st.any) {
    const bool boundary = boot_first || st.boundary_pending;
    if (epochValid(epoch) && epochValid(st.last_epoch) && epoch > st.last_epoch) {
      const uint32_t d = (epoch - st.last_epoch + period_s / 2) / period_s;
      gaps = d > 0 ? d - 1 : 0;
    } else if (boundary) {
      gaps = 1;  // 시각을 몰라 꺼져 있던 길이를 모름: 경계 표시만
    }
  }
  if (gaps > N) gaps = N;
  const Point empty;
  for (int i = 0; i < kItems; ++i) {
    for (uint32_t g = 0; g < gaps; ++g) rings[i].push(empty);
    rings[i].push(pts[i]);
  }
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
    for (int i = 0; i < kItems; ++i) {
      m10_[i].push(s10_acc_[i].result());
      s10_acc_[i].reset();
    }
  }
  uint8_t closed = 0;
  while (now_ms - bucket_start_ms_ >= 60000u) {
    bucket_start_ms_ += 60000u;
    Point m[kItems];
    for (int i = 0; i < kItems; ++i) {
      m[i] = min_acc_[i].result();
      min_acc_[i].reset();
      h1_[i].push(m[i]);
      ten_acc_[i].add(m[i], 1);
    }
    if (++ten_n_ < kMinPerTen) continue;
    ten_n_ = 0;

    Record& r = last_rec_[0];
    r.epoch = epoch;
    r.boot_first = first_after_boot_[0];
    first_after_boot_[0] = false;
    for (int i = 0; i < kItems; ++i) {
      r.p[i] = ten_acc_[i].result();
      ten_acc_[i].reset();
      four_acc_[i].add(r.p[i], 1);
    }
    pushTier(h24_, st24_, periodInfo(k24h).seconds, r.p, r.epoch, r.boot_first);
    closed |= 1u << k24h;
    if (++four_n_ < kTenPerFour) continue;
    four_n_ = 0;

    Record& q = last_rec_[1];
    q.epoch = epoch;
    q.boot_first = first_after_boot_[1];
    first_after_boot_[1] = false;
    for (int i = 0; i < kItems; ++i) {
      q.p[i] = four_acc_[i].result();
      four_acc_[i].reset();
    }
    pushTier(d30_, st30_, periodInfo(k30d).seconds, q.p, q.epoch, q.boot_first);
    closed |= 1u << k30d;
  }
  for (int i = 0; i < kItems; ++i) {
    min_acc_[i].add(v[i]);
    s10_acc_[i].add(v[i]);
  }
  return closed;
}

void Recorder::restore(int period, const Record& r) {
  if (period == k24h) pushTier(h24_, st24_, periodInfo(k24h).seconds, r.p, r.epoch, r.boot_first);
  else if (period == k30d) pushTier(d30_, st30_, periodInfo(k30d).seconds, r.p, r.epoch, r.boot_first);
}

void Recorder::finishRestore() {
  st24_.boundary_pending = st24_.any;
  st30_.boundary_pending = st30_.any;
}

size_t Recorder::size(int period) const {
  switch (period) {
    case k10m: return m10_[0].size();
    case k1h: return h1_[0].size();
    case k24h: return h24_[0].size();
    case k30d: return d30_[0].size();
    default: return 0;
  }
}

Point Recorder::at(int period, int item, size_t i) const {
  if (item < 0 || item >= kItems || i >= size(period)) return Point();
  switch (period) {
    case k10m: return m10_[item].at(i);
    case k1h: return h1_[item].at(i);
    case k24h: return h24_[item].at(i);
    case k30d: return d30_[item].at(i);
    default: return Point();
  }
}

}  // namespace hist
