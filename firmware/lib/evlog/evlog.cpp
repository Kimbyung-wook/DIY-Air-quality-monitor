#include "evlog.h"

#include <string.h>

#include "aq_util.h"

// 플래시 수명 (REQ-DATA-05 10년):
//   LittleFS 384KB = 4KB 블록 96개, 그래프 기록과 점검 기록이 나눠 씀. 덧붙이기 한 번 ≈ 블록 지우기 1~2번
//   (마지막 블록 복사 + 메타데이터), 블록 지우기 수명 약 10만 번, littlefs가 빈 블록에 고르게 나눔 (약 50개 가정).
//   - 평소 (특이사항 시간당 몇 개): 쓰기 하루 수십 번 → 블록당 하루 1번 미만 → 수백 년
//   - 사건이 끊이지 않을 때: 쓰기는 kFlushGapMs(10초)마다 최대 1번 → 하루 8640번 × 2 / 50블록 ≈ 블록당 하루 350번
//     → 10만 / 350 ≈ 0.8년. 그래서 평균 시간당 쓰기를 kFlushPerHour(60)로 더 묶음 (몫 통, 몫이 없으면 RAM 줄이 반 찰 때만)
//     → 하루 1440번 × 2 / 50 ≈ 58번 → 약 4.7년 내내 폭주해야 닳음. 폭주는 같은 사건 묶기로 줄이 거의 안 늘어
//     실제로는 이보다 훨씬 적음. 끔 상태는 쓰기 0
//   - 마지막 동작 시각: NVS에 10분마다 (하루 144번, NVS 4KB 페이지 마모 분산, 약 40바이트) → 수명 문제 없음
namespace evlog {

namespace {
const uint32_t kFlushPerHour = 60;
const uint32_t kHourMs = 3600000ul;
const uint32_t kFlushCostMs = kHourMs / kFlushPerHour;   // 쓰기 한 번 = 1분 몫
const uint32_t kCreditMaxMs = 30 * kFlushCostMs;         // 몰아 쓸 수 있는 최대 30번
const size_t kChunk = 16;                                // 읽기 버퍼 16줄 = 512B (스택)

void put16(uint8_t* p, uint16_t v) {
  p[0] = static_cast<uint8_t>(v);
  p[1] = static_cast<uint8_t>(v >> 8);
}
void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}
uint16_t get16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
uint32_t get32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) |
         (static_cast<uint32_t>(p[3]) << 24);
}
bool sameEvent(const Record& r, Kind k, uint8_t arg, uint32_t data) {
  return r.kind == k && r.arg == arg && r.data == data;
}
}  // namespace

const char* kindName(Kind k) {
  switch (k) {
    case Kind::Scan: return "scan";
    case Kind::Err: return "err";
    case Kind::Recover: return "recover";
    case Kind::Co2: return "co2";
    case Kind::Fan: return "fan";
    case Kind::Status: return "status";
    case Kind::Mode: return "mode";
    case Kind::Restart: return "restart";
    case Kind::State: return "state";
    case Kind::Line: return "line";
    case Kind::Boot: return "boot";
    case Kind::Action: return "action";
    case Kind::Remote: return "remote";
    case Kind::Wifi: return "wifi";
    case Kind::Hub: return "hub";
    case Kind::Heap: return "heap";
    case Kind::Clock: return "clock";
    case Kind::LogStart: return "log_start";
    case Kind::LogStop: return "log_stop";
    case Kind::Lost: return "lost";
    case Kind::LogPause: return "log_pause";
    case Kind::LogResume: return "log_resume";
    case Kind::I2cSpeed: return "i2c_speed";
    case Kind::Ota: return "ota";
    case Kind::Direct: return "direct";
  }
  return "?";
}

Filter category(Kind k) {
  switch (k) {
    case Kind::Err:
    case Kind::Restart:
    case Kind::State:
    case Kind::Status:
    case Kind::Fan:
    case Kind::Action:
    case Kind::Co2: return Filter::Sensor;
    case Kind::Line:
    case Kind::Recover:
    case Kind::Scan:
    case Kind::Mode:
    case Kind::I2cSpeed:
    case Kind::Lost: return Filter::Line;
    default: return Filter::Device;  // Boot·Wifi·Hub·Heap·Clock·LogStart·LogStop·LogPause·LogResume·Ota·Direct
  }
}

const char* stateName(LogState s) {
  switch (s) {
    case LogState::Running: return "running";
    case LogState::Paused: return "paused";
    default: return "off";
  }
}

// 0 버전 | 1 kind | 2 arg | 3 예약 0 | 4 seq | 8 boot | 10 count | 12 uptime | 16 epoch | 20 data | 24 last | 28 session
// | 30 CRC (0~29의 CRC-32 아래 16비트: 반쪽 줄·0 칸을 가려내기엔 충분)
void encode(const Record& r, uint8_t out[kRecordBytes]) {
  memset(out, 0, kRecordBytes);
  out[0] = kVersion;
  out[1] = static_cast<uint8_t>(r.kind);
  out[2] = r.arg;
  put32(out + 4, r.seq);
  put16(out + 8, r.boot);
  put16(out + 10, r.count);
  put32(out + 12, r.uptime_ms);
  put32(out + 16, r.epoch);
  put32(out + 20, r.data);
  put32(out + 24, r.last_ms);
  put16(out + 28, r.session);
  put16(out + 30, static_cast<uint16_t>(util::crc32(out, 30)));
}

bool decode(const uint8_t in[kRecordBytes], Record* r) {
  if (in[0] != kVersion || in[3] != 0) return false;
  if (get16(in + 30) != static_cast<uint16_t>(util::crc32(in, 30))) return false;
  r->kind = static_cast<Kind>(in[1]);
  r->arg = in[2];
  r->seq = get32(in + 4);
  r->boot = get16(in + 8);
  r->count = get16(in + 10);
  r->uptime_ms = get32(in + 12);
  r->epoch = get32(in + 16);
  r->data = get32(in + 20);
  r->last_ms = get32(in + 24);
  r->session = get16(in + 28);
  return true;
}

// 파일 전체를 16줄씩 읽어 처음·마지막 번호와 종류별 개수 (부팅 때 한 번, 최대 96KB)
void Logger::scanFile(int i) {
  FileInfo& f = f_[i];
  f = FileInfo();
  if (!fs_ok_ || !io_->size(kFiles[i], &f.size)) return;
  const size_t slots = f.size / kRecordBytes;
  uint8_t b[kRecordBytes * kChunk];
  for (size_t k = 0; k < slots; k += kChunk) {
    const size_t m = slots - k < kChunk ? slots - k : kChunk;
    const size_t got = io_->readAt(kFiles[i], k * kRecordBytes, b, m * kRecordBytes) / kRecordBytes;
    for (size_t j = 0; j < got; ++j) {
      Record r;
      if (!decode(b + j * kRecordBytes, &r)) continue;
      if (!f.any) f.first = r.seq;
      f.any = true;
      f.last = r.seq;
      ++f.cat[static_cast<int>(category(r.kind)) - 1];
    }
  }
}

void Logger::begin(FileIo* io, StateStore* store, bool fs_ok, uint32_t boot_count) {
  io_ = io;
  store_ = store;
  fs_ok_ = fs_ok && io != nullptr;
  boot_ = static_cast<uint16_t>(boot_count);
  p_ = Persist();
  if (store_ && !store_->load(&p_)) p_ = Persist();
  npend_ = 0;
  aligned_ = false;
  flushed_once_ = false;
  seg_ms_ = 0;    // Running을 이어 가면 이번 구간은 부팅(uptime 0)부터
  alive_ms_ = 0;
  clock_epoch_ = clock_ms_ = 0;
  credit_ms_ = kCreditMaxMs;
  credit_at_ms_ = 0;
  scanFile(0);
  scanFile(1);
  // 쓰는 파일 = 마지막 번호가 큰 쪽
  if (f_[0].any && f_[1].any) cur_ = f_[1].last > f_[0].last ? 1 : 0;
  else cur_ = f_[1].any ? 1 : 0;
  next_seq_ = f_[cur_].any ? f_[cur_].last + 1 : 0;
}

uint32_t Logger::epochAt(uint32_t ms) const {
  if (clock_epoch_ == 0) return 0;
  const int32_t d = static_cast<int32_t>(ms - clock_ms_);
  const int64_t e = static_cast<int64_t>(clock_epoch_) + d / 1000;
  return e > 0 ? static_cast<uint32_t>(e) : 0;
}

// 이번 구간이 지난 시간. 화면은 loop 처음에 잡은 now로 그려서 방금 누른 [시작]·[재시작]보다 몇 ms 앞설 수 있음 → 0
// (사용자 2026-12-26 "재시작 누르면 잠깐 기록 시간이 49d17h 가 나와"). 구간은 10분마다 저장돼 24일을 넘지 않음
static uint32_t segMs(uint32_t now_ms, uint32_t seg_ms) {
  const int32_t d = static_cast<int32_t>(now_ms - seg_ms);
  return d > 0 ? static_cast<uint32_t>(d) : 0;
}

void Logger::saveState(uint32_t now_ms) {
  if (p_.state == LogState::Running) {
    const uint32_t e = segMs(now_ms, seg_ms_);
    p_.run_s += e / 1000;
    seg_ms_ += e / 1000 * 1000;
    p_.alive.epoch = epochAt(now_ms);
    p_.alive.uptime_s = now_ms / 1000;
    p_.alive.boot = boot_;
  }
  if (store_) store_->save(p_);
  alive_ms_ = now_ms;
}

// 전환 줄은 바로 씀 (Running일 때만 add가 받으므로 상태를 바꾸기 전·후에 맞춰 부름)
void Logger::addTransition(uint32_t now_ms, Kind k) {
  add(now_ms, k, 0, p_.session);
  writeOut(now_ms, true);
}

bool Logger::start(uint32_t now_ms) {
  if (p_.state != LogState::Off) return false;
  p_.state = LogState::Running;
  ++p_.session;
  p_.started_epoch = epochAt(now_ms);
  p_.run_s = 0;
  seg_ms_ = now_ms;
  saveState(now_ms);
  addTransition(now_ms, Kind::LogStart);
  return true;
}

bool Logger::pause(uint32_t now_ms) {
  if (p_.state != LogState::Running) return false;
  addTransition(now_ms, Kind::LogPause);
  saveState(now_ms);  // run_s를 여기까지
  p_.state = LogState::Paused;
  if (store_) store_->save(p_);
  return true;
}

bool Logger::resume(uint32_t now_ms) {
  if (p_.state != LogState::Paused) return false;
  p_.state = LogState::Running;
  seg_ms_ = now_ms;
  saveState(now_ms);
  addTransition(now_ms, Kind::LogResume);
  return true;
}

bool Logger::stop(uint32_t now_ms) {
  if (p_.state == LogState::Off) return false;
  if (p_.state == LogState::Paused) {  // 종료 줄은 남김 (잠깐 Running으로 쳐서 add가 받게, 시간은 안 셈)
    p_.state = LogState::Running;
    seg_ms_ = now_ms;
  }
  addTransition(now_ms, Kind::LogStop);
  saveState(now_ms);
  p_.state = LogState::Off;
  if (store_) store_->save(p_);
  return true;
}

bool Logger::erase(uint32_t now_ms) {
  (void)now_ms;
  if (p_.state != LogState::Off) return false;
  if (io_) {
    io_->remove(kFiles[0]);
    io_->remove(kFiles[1]);
  }
  f_[0] = f_[1] = FileInfo();
  cur_ = 0;
  next_seq_ = 0;
  npend_ = 0;
  aligned_ = true;  // 새 파일
  return true;
}

void Logger::wipe(FileIo* io, StateStore* store) {
  if (io) {
    io->remove(kFiles[0]);
    io->remove(kFiles[1]);
  }
  if (store) store->clear();
}

void Logger::tick(uint32_t now_ms, uint32_t epoch) {
  if (epoch != 0) {
    clock_epoch_ = epoch;
    clock_ms_ = now_ms;
  } else {
    clock_epoch_ = 0;
  }
  if (p_.state != LogState::Running) return;
  writeOut(now_ms, false);
  if (now_ms - alive_ms_ >= kAliveEveryMs) saveState(now_ms);
}

void Logger::add(uint32_t ms, Kind kind, uint8_t arg, uint32_t data) {
  if (p_.state != LogState::Running) return;
  // 같은 사건이 kMergeMs 안에 되풀이 → 그 줄에 묶음 (아직 안 쓴 줄 중 최근 것부터)
  for (int i = npend_ - 1; i >= 0; --i) {
    Record& r = pend_[i];
    if (sameEvent(r, kind, arg, data) && ms - r.last_ms < kMergeMs && r.count < 0xFFFF) {
      ++r.count;
      r.last_ms = ms;
      return;
    }
  }
  if (npend_ == kPending) writeOut(ms, true);  // 가득: 시간 간격과 상관없이 씀
  if (npend_ == kPending) {
    // 쓰기 실패 (파일 시스템 없음 등): 가장 오래된 줄을 버림
    memmove(pend_, pend_ + 1, sizeof(Record) * (kPending - 1));
    --npend_;
  }
  Record& r = pend_[npend_++];
  r = Record();
  r.seq = next_seq_++;
  r.session = p_.session;
  r.boot = boot_;
  r.uptime_ms = ms;
  r.last_ms = ms;
  r.epoch = epochAt(ms);
  r.kind = kind;
  r.arg = arg;
  r.data = data;
  r.count = 1;
  if (kind == Kind::Boot) writeOut(ms, true);  // 부팅 줄은 바로
}

void Logger::flush(uint32_t now_ms) {
  writeOut(now_ms, true);  // 남은 줄은 Running에서 받은 것뿐
}

// 아직 안 쓴 줄을 파일에. all이 아니면: 10초 간격·시간당 횟수를 지키고, 묶는 중인 줄(마지막 발생 10초 안,
// 첫 발생 60초 안) 앞에서 멈춤 (번호 순서대로 써야 하므로)
bool Logger::writeOut(uint32_t now_ms, bool all) {
  if (npend_ == 0) return true;
  if (!fs_ok_) return false;
  int n = npend_;
  if (!all) {
    if (flushed_once_ && now_ms - last_flush_ms_ < kFlushGapMs) return false;
    // 평균 시간당 kFlushPerHour번 (몫 통: 한가할 때 쌓아 둔 몫으로 몰려도 10초마다 쓸 수 있음).
    // 몫이 없으면 RAM 줄이 반 넘게 찰 때까지 기다림
    refill(now_ms);
    if (credit_ms_ < kFlushCostMs && npend_ < kPending / 2) return false;
    n = 0;
    while (n < npend_) {
      const Record& r = pend_[n];
      const bool open = now_ms - r.last_ms < kMergeMs && now_ms - r.uptime_ms < kMaxHoldMs;
      if (open) break;
      ++n;
    }
    if (n == 0) return false;
  }
  uint8_t buf[kRecordBytes * 4];
  int done = 0;
  bool ok = true;
  while (done < n && ok) {
    // 반쪽 줄 정리 (쓰다가 전원이 끊긴 경우): 0으로 채워 칸을 맞춤
    if (!aligned_) {
      FileInfo& f = f_[cur_];
      const size_t rem = f.size % kRecordBytes;
      if (rem) {
        uint8_t z[kRecordBytes] = {0};
        if (!io_->append(kFiles[cur_], z, kRecordBytes - rem)) {
          ok = false;
          break;
        }
        f.size += kRecordBytes - rem;
      }
      aligned_ = true;
    }
    // 가득 → 다른 파일을 비우고 그쪽으로
    if (f_[cur_].size + kRecordBytes > kFileBytes) {
      cur_ ^= 1;
      io_->remove(kFiles[cur_]);
      f_[cur_] = FileInfo();  // 종류별 개수도 같이 버림
    }
    FileInfo& f = f_[cur_];
    const size_t room = (kFileBytes - f.size) / kRecordBytes;
    int k = 0;
    while (k < 4 && done + k < n && static_cast<size_t>(k) < room) {
      encode(pend_[done + k], buf + k * kRecordBytes);
      ++k;
    }
    // (append가 실패하면 아래에서 빠지므로 개수는 성공한 뒤에 셈)
    if (!io_->append(kFiles[cur_], buf, k * kRecordBytes)) {
      ok = false;  // 이미 쓴 줄만 지우고 나머지는 다음에
      break;
    }
    if (!f.any) {
      f.any = true;
      f.first = pend_[done].seq;
    }
    f.last = pend_[done + k - 1].seq;
    for (int j = 0; j < k; ++j) ++f.cat[static_cast<int>(category(pend_[done + j].kind)) - 1];
    f.size += k * kRecordBytes;
    done += k;
  }
  refill(now_ms);
  credit_ms_ = credit_ms_ > kFlushCostMs ? credit_ms_ - kFlushCostMs : 0;
  memmove(pend_, pend_ + done, sizeof(Record) * (npend_ - done));
  npend_ -= done;
  last_flush_ms_ = now_ms;
  flushed_once_ = true;
  return ok;
}

void Logger::refill(uint32_t now_ms) {
  const uint32_t d = now_ms - credit_at_ms_;
  credit_at_ms_ = now_ms;
  credit_ms_ = d >= kCreditMaxMs - credit_ms_ ? kCreditMaxMs : credit_ms_ + d;
}

View Logger::view(uint32_t now_ms) const {
  View v;
  v.state = p_.state;
  v.session = p_.session;
  v.fs_ok = fs_ok_;
  v.bytes = static_cast<uint32_t>(f_[0].size + f_[1].size);
  v.cap_bytes = kCapBytes;
  v.records = v.bytes / kRecordBytes + static_cast<uint32_t>(npend_);
  v.started_epoch = p_.started_epoch;
  v.run_s = p_.run_s + (p_.state == LogState::Running ? segMs(now_ms, seg_ms_) / 1000 : 0);
  return v;
}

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
