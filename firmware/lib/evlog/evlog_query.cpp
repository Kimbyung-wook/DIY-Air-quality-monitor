// 점검 기록 읽기 (evlog.h): GET /api/log 이어 읽기, 기록 보기 한 쪽 (필터·정렬, 파일을 작은 버퍼로 차례로)
#include "evlog.h"

namespace evlog {

int Logger::read(uint32_t from, Record* out, int max, uint32_t* first, uint32_t* end) const {
  const int old = cur_ ^ 1;
  uint32_t lo = next_seq_;
  if (f_[old].any) lo = f_[old].first;
  else if (f_[cur_].any) lo = f_[cur_].first;
  else if (npend_) lo = pend_[0].seq;
  if (first) *first = lo;
  if (end) *end = next_seq_;
  int n = 0;
  uint8_t b[kRecordBytes];
  const int order[2] = {old, cur_};
  for (int oi = 0; oi < 2 && n < max; ++oi) {
    const int i = order[oi];
    if (!f_[i].any || f_[i].last < from || !io_) continue;
    const size_t slots = f_[i].size / kRecordBytes;
    for (size_t k = 0; k < slots && n < max; ++k) {
      Record r;
      if (io_->readAt(kFiles[i], k * kRecordBytes, b, kRecordBytes) != kRecordBytes || !decode(b, &r)) continue;
      if (r.seq >= from) out[n++] = r;
    }
  }
  for (int k = 0; k < npend_ && n < max; ++k)
    if (pend_[k].seq >= from) out[n++] = pend_[k];
  return n;
}

// 기록 보기 한 쪽. 줄은 번호 순으로 오래된 파일 → 쓰는 파일 → RAM. 최신순이면 그 반대로 뒤에서부터.
// 파일은 kChunk줄씩 읽고 쪽 범위(offset ~ offset+max)의 맞는 줄만 out에. 최신순은 범위를 다 채우면 멈춤
QueryResult Logger::query(const Query& q, Record* out, int max) const {
  QueryResult res;
  const uint32_t end = (q.end_seq == 0 || q.end_seq > next_seq_) ? next_seq_ : q.end_seq;
  res.end_seq = end;
  // 전체 건수 = 파일 캐시 + RAM - end 뒤의 줄 (end 뒤 줄은 쓰는 파일 끝과 RAM에만 있음)
  uint32_t total = 0;
  for (int i = 0; i < 2; ++i)
    for (int c = 0; c < 3; ++c)
      if (q.filter == Filter::All || static_cast<int>(q.filter) == c + 1) total += f_[i].cat[c];
  for (int k = 0; k < npend_; ++k)
    if (pend_[k].seq < end && matches(q.filter, pend_[k].kind)) ++total;
  uint8_t b[kRecordBytes * kChunk];
  // 파일 끝(쓰는 파일, 회전했으면 오래된 파일 끝까지)에서 end 이상인 줄을 빼기 (보통 몇 줄)
  bool past = false;
  for (int oi = 0; oi < 2 && !past; ++oi) {
    const int fi = oi == 0 ? cur_ : (cur_ ^ 1);
    if (!f_[fi].any || f_[fi].last < end || !io_) {
      if (f_[fi].any) past = true;
      continue;
    }
    const size_t slots = f_[fi].size / kRecordBytes;
    for (size_t hi = slots; hi > 0 && !past;) {
      const size_t lo = hi > kChunk ? hi - kChunk : 0;
      const size_t got = io_->readAt(kFiles[fi], lo * kRecordBytes, b, (hi - lo) * kRecordBytes) / kRecordBytes;
      res.bytes_read += static_cast<uint32_t>(got * kRecordBytes);
      for (size_t j = got; j-- > 0;) {
        Record r;
        if (!decode(b + j * kRecordBytes, &r)) continue;
        if (r.seq < end) {
          past = true;
          break;
        }
        if (matches(q.filter, r.kind) && total) --total;
      }
      hi = lo;
    }
  }
  res.total = total;
  if (max <= 0 || q.offset >= total) return res;

  uint32_t idx = 0;  // 맞는 줄 순번
  const uint32_t want_end = q.offset + static_cast<uint32_t>(max);
  auto take = [&](const Record& r) -> bool {  // false = 쪽을 다 채움
    if (r.seq >= end || !matches(q.filter, r.kind)) return true;
    if (idx >= q.offset && idx < want_end) out[res.n++] = r;
    ++idx;
    return idx < want_end;
  };
  const int old = cur_ ^ 1;
  if (q.newest_first) {
    for (int k = npend_; k-- > 0;)
      if (!take(pend_[k])) return res;
    const int order[2] = {cur_, old};
    for (int oi = 0; oi < 2; ++oi) {
      const int i = order[oi];
      if (!f_[i].any || !io_) continue;
      for (size_t hi = f_[i].size / kRecordBytes; hi > 0;) {
        const size_t lo = hi > kChunk ? hi - kChunk : 0;
        const size_t got = io_->readAt(kFiles[i], lo * kRecordBytes, b, (hi - lo) * kRecordBytes) / kRecordBytes;
        res.bytes_read += static_cast<uint32_t>(got * kRecordBytes);
        for (size_t j = got; j-- > 0;) {
          Record r;
          if (decode(b + j * kRecordBytes, &r) && !take(r)) return res;
        }
        hi = lo;
      }
    }
  } else {
    const int order[2] = {old, cur_};
    for (int oi = 0; oi < 2; ++oi) {
      const int i = order[oi];
      if (!f_[i].any || !io_) continue;
      const size_t slots = f_[i].size / kRecordBytes;
      for (size_t lo = 0; lo < slots; lo += kChunk) {
        const size_t m = slots - lo < kChunk ? slots - lo : kChunk;
        const size_t got = io_->readAt(kFiles[i], lo * kRecordBytes, b, m * kRecordBytes) / kRecordBytes;
        res.bytes_read += static_cast<uint32_t>(got * kRecordBytes);
        for (size_t j = 0; j < got; ++j) {
          Record r;
          if (decode(b + j * kRecordBytes, &r) && !take(r)) return res;
        }
      }
    }
    for (int k = 0; k < npend_; ++k)
      if (!take(pend_[k])) return res;
  }
  return res;
}

}  // namespace evlog
