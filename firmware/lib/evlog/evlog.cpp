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
    case Kind::Wifi: return "wifi";
    case Kind::Hub: return "hub";
    case Kind::Heap: return "heap";
    case Kind::Clock: return "clock";
    case Kind::LogStart: return "log_start";
    case Kind::LogStop: return "log_stop";
    case Kind::Lost: return "lost";
  }
  return "?";
}

// 0 버전 | 1 kind | 2 arg | 3 예약 0 | 4 seq | 8 boot | 10 count | 12 uptime | 16 epoch | 20 data | 24 last | 28 CRC(0~27)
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
  put32(out + 28, util::crc32(out, 28));
}

bool decode(const uint8_t in[kRecordBytes], Record* r) {
  if (in[0] != kVersion || in[3] != 0) return false;
  if (get32(in + 28) != util::crc32(in, 28)) return false;
  r->kind = static_cast<Kind>(in[1]);
  r->arg = in[2];
  r->seq = get32(in + 4);
  r->boot = get16(in + 8);
  r->count = get16(in + 10);
  r->uptime_ms = get32(in + 12);
  r->epoch = get32(in + 16);
  r->data = get32(in + 20);
  r->last_ms = get32(in + 24);
  return true;
}

// 파일의 처음·마지막 올바른 줄 번호 (앞에서·뒤에서 한 칸씩, 깨진 칸은 건너뜀)
void Logger::scanFile(int i) {
  FileInfo& f = f_[i];
  f = FileInfo();
  if (!fs_ok_ || !io_->size(kFiles[i], &f.size)) return;
  const size_t slots = f.size / kRecordBytes;
  uint8_t b[kRecordBytes];
  Record r;
  for (size_t k = 0; k < slots; ++k) {
    if (io_->readAt(kFiles[i], k * kRecordBytes, b, kRecordBytes) == kRecordBytes && decode(b, &r)) {
      f.any = true;
      f.first = r.seq;
      break;
    }
  }
  if (!f.any) return;
  for (size_t k = slots; k-- > 0;) {
    if (io_->readAt(kFiles[i], k * kRecordBytes, b, kRecordBytes) == kRecordBytes && decode(b, &r)) {
      f.last = r.seq;
      break;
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
  seg_ms_ = 0;    // 켬을 이어 가면 이번 구간은 부팅(uptime 0)부터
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

void Logger::saveState(uint32_t now_ms) {
  if (p_.on) {
    p_.run_s += (now_ms - seg_ms_) / 1000;
    seg_ms_ = now_ms - (now_ms - seg_ms_) % 1000;
    p_.alive.epoch = epochAt(now_ms);
    p_.alive.uptime_s = now_ms / 1000;
    p_.alive.boot = boot_;
  }
  if (store_) store_->save(p_);
  alive_ms_ = now_ms;
}

void Logger::start(uint32_t now_ms) {
  if (p_.on) return;
  p_.on = true;
  p_.started_epoch = epochAt(now_ms);
  p_.run_s = 0;
  seg_ms_ = now_ms;
  saveState(now_ms);
  add(now_ms, Kind::LogStart, 0, 0);
}

void Logger::stop(uint32_t now_ms) {
  if (!p_.on) return;
  add(now_ms, Kind::LogStop, 0, 0);
  writeOut(now_ms, true);
  saveState(now_ms);  // run_s·마지막 동작 시각 갱신
  p_.on = false;
  if (store_) store_->save(p_);
}

void Logger::erase(uint32_t now_ms) {
  if (io_) {
    io_->remove(kFiles[0]);
    io_->remove(kFiles[1]);
  }
  f_[0] = f_[1] = FileInfo();
  cur_ = 0;
  next_seq_ = 0;
  npend_ = 0;
  aligned_ = true;  // 새 파일
  if (p_.on) {
    p_.started_epoch = epochAt(now_ms);
    p_.run_s = 0;
    seg_ms_ = now_ms;
    saveState(now_ms);
  }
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
  if (!p_.on) return;
  writeOut(now_ms, false);
  if (now_ms - alive_ms_ >= kAliveEveryMs) saveState(now_ms);
}

void Logger::add(uint32_t ms, Kind kind, uint8_t arg, uint32_t data) {
  if (!p_.on) return;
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
  if (p_.on) writeOut(now_ms, true);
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
      f_[cur_] = FileInfo();
    }
    FileInfo& f = f_[cur_];
    const size_t room = (kFileBytes - f.size) / kRecordBytes;
    int k = 0;
    while (k < 4 && done + k < n && static_cast<size_t>(k) < room) {
      encode(pend_[done + k], buf + k * kRecordBytes);
      ++k;
    }
    if (!io_->append(kFiles[cur_], buf, k * kRecordBytes)) {
      ok = false;  // 이미 쓴 줄만 지우고 나머지는 다음에
      break;
    }
    if (!f.any) {
      f.any = true;
      f.first = pend_[done].seq;
    }
    f.last = pend_[done + k - 1].seq;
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
  v.on = p_.on;
  v.fs_ok = fs_ok_;
  v.bytes = static_cast<uint32_t>(f_[0].size + f_[1].size);
  v.cap_bytes = kCapBytes;
  v.records = v.bytes / kRecordBytes + static_cast<uint32_t>(npend_);
  v.started_epoch = p_.started_epoch;
  v.run_s = p_.run_s + (p_.on ? (now_ms - seg_ms_) / 1000 : 0);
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

}  // namespace evlog
