// 점검 기록 (장치 안 특이사항 로그, 사용자 2026-12-26 "특이사항만 로깅하면 될 것 같은데"
// "메뉴의 버튼을 만들어서 로깅 시작/종료/삭제"). 하드웨어 무관, native 시험: test/test_evlog
//
// - 측정값·주기 요약은 저장 안 함. 정상 스캔·Co2도 저장 안 함 (pumpI2c가 거름)
// - 같은 (kind, arg, data)가 10초 안에 되풀이되면 한 줄로 묶음 (count, last_ms)
// - 켬 상태는 StateStore(NVS)에: 전원을 껐다 켜도 [종료]까지 이어짐. 끔 상태면 플래시에 아무것도 안 씀
// - 기록 중 10분마다 '마지막 동작 시각' 하나만 덮어씀 (StateStore, 줄을 늘리지 않음)
// - 파일 2개 번갈아 (각 kFileBytes, 합 96KB). 가득 차면 오래된 파일을 비우고 새로 씀
// - 플래시 쓰기는 10초에 한 번 이하로 묶어서 (부팅 줄은 바로)
// - 삭제는 메뉴 2초 누름에서만 (REQ-SYS-05), API로는 읽기만. 공장 초기화는 wipe()
//
// 한 줄 = 고정 32바이트 (버전·CRC 포함). 쓰다가 전원이 끊긴 반쪽 줄은 begin 뒤 첫 쓰기 때
// 0으로 채워 칸을 맞추고(CRC가 틀려 읽을 때 건너뜀) 그 뒤에 이어 씀 (자르기 없이 덧붙이기만)
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace evlog {

// 사건 종류. 0~11은 sensors::I2cEv와 같은 값·순서 (bridge가 static_assert), 이름은 /api/i2c_log와 같은 글자
enum class Kind : uint8_t {
  Scan, Err, Recover, Co2, Fan, Status, Mode, Restart, State, Line, Boot, Action,
  Wifi = 32,  // arg 1 연결 / 0 끊김, data = RSSI(연결, 부호 있는 값을 uint32로) 또는 끊김 이유
  Hub,        // arg 1 연결(구독 받음) / 0 끊김(push 실패·구독 만료)
  Heap,       // 여유 힙이 새 최저로 kHeapStep 이상 내려감: data = 여유 힙 바이트
  Clock,      // 시각 맞춤: arg 0 허브 / 1 화면, data = 맞추기 전 epoch (0 = 모름), 줄의 epoch = 맞춘 뒤
  LogStart,   // 기록 시작 (메뉴)
  LogStop,    // 기록 종료 (메뉴)
  Lost,       // I2C 사건 고리 버퍼에서 못 읽고 지나간 개수: data = 개수
};
const char* kindName(Kind k);  // "scan" … "action", "wifi" "hub" "heap" "clock" "log_start" "log_stop" "lost", 모르면 "?"

struct Record {
  uint32_t seq = 0;        // 기록 번호 (파일을 지우기 전까지 계속 늘어남)
  uint16_t boot = 0;       // 부팅 횟수 하위 16비트
  uint32_t uptime_ms = 0;  // 첫 발생
  uint32_t epoch = 0;      // 첫 발생 UTC, 0 = 모름
  Kind kind = Kind::Scan;
  uint8_t arg = 0;
  uint32_t data = 0;
  uint16_t count = 1;      // 묶인 개수 (1 = 한 번)
  uint32_t last_ms = 0;    // 마지막 발생 uptime
};
static const size_t kRecordBytes = 32;
static const uint8_t kVersion = 1;
// 직렬화 (시험·어댑터 공용). decode는 버전·CRC가 맞을 때만 true
void encode(const Record& r, uint8_t out[kRecordBytes]);
bool decode(const uint8_t in[kRecordBytes], Record* r);

// 파일 접근 (기기: LittleFS, 시험: 메모리). 덧붙이기·읽기·지우기만
class FileIo {
 public:
  virtual ~FileIo() {}
  virtual bool size(const char* path, size_t* n) = 0;                               // 없으면 false
  virtual size_t readAt(const char* path, size_t pos, uint8_t* buf, size_t n) = 0;  // 읽은 바이트
  virtual bool append(const char* path, const uint8_t* buf, size_t n) = 0;          // 없으면 만듦
  virtual bool remove(const char* path) = 0;                                        // 없어도 true
};

// 켬 상태·마지막 동작 시각 (기기: NVS "aqevlog")
struct Alive {
  uint32_t epoch = 0;     // 0 = 모름
  uint32_t uptime_s = 0;
  uint32_t boot = 0;
};
struct Persist {
  bool on = false;
  uint32_t started_epoch = 0;  // [시작] 누른 시각, 0 = 모름
  uint32_t run_s = 0;          // 켬 상태로 지낸 시간 (마지막 저장까지, 부팅을 넘어 합침)
  Alive alive;
};
class StateStore {
 public:
  virtual ~StateStore() {}
  virtual bool load(Persist* p) = 0;  // 없거나 깨졌으면 false (*p 기본값 = 끔)
  virtual bool save(const Persist& p) = 0;
  virtual void clear() = 0;
};

// 화면용 (Snapshot의 log_* 값과 같은 필드)
struct View {
  bool on = false;
  uint32_t records = 0;        // 저장된 줄 + 아직 안 쓴 줄
  uint32_t bytes = 0, cap_bytes = 0;
  uint32_t started_epoch = 0;
  uint32_t run_s = 0;
  bool fs_ok = false;
};

static const char* const kFiles[2] = {"/ev0.bin", "/ev1.bin"};
static const uint32_t kFileBytes = 48 * 1024;                       // 한 파일, 1536줄
static const uint32_t kCapBytes = 2 * kFileBytes;                   // 96KB (그래프 기록과 합쳐 LittleFS 384KB 안)
static const uint32_t kMergeMs = 10000;                             // 같은 사건 묶는 간격
static const uint32_t kMaxHoldMs = 60000;                           // 묶는 중인 줄도 이 시간 지나면 씀
static const uint32_t kFlushGapMs = 10000;                          // 플래시 쓰기 최소 간격
static const uint32_t kAliveEveryMs = 10 * 60 * 1000ul;             // 마지막 동작 시각 저장 간격
static const int kPending = 16;                                     // RAM에 모아 두는 줄 (약 0.6KB)
static const uint32_t kHeapStep = 4096;

class Logger {
 public:
  // 부팅 때 한 번. 저장된 켬 상태를 읽고 (켬이면 이어서 기록), 파일 끝 번호를 찾음. 끔이면 아무것도 안 씀
  void begin(FileIo* io, StateStore* store, bool fs_ok, uint32_t boot_count);
  void start(uint32_t now_ms);  // 메뉴 [시작]: 켬 저장 + LogStart 줄
  void stop(uint32_t now_ms);   // 메뉴 [종료]: LogStop 줄 + 바로 쓰기 + 끔 저장
  void erase(uint32_t now_ms);  // 메뉴 [삭제] (2초 누름): 파일 지움. 켬이면 기록은 계속 (시작 시각·기록 시간 새로)
  // loop마다: 시각(0 = 모름)을 알려 주고, 때가 되면 묶음 쓰기·마지막 동작 시각 저장
  void tick(uint32_t now_ms, uint32_t epoch);
  // 사건 하나 (끔이면 버림). Boot는 바로 씀
  void add(uint32_t ms, Kind kind, uint8_t arg, uint32_t data);
  void flush(uint32_t now_ms);  // 남은 줄 모두 씀 (재부팅·OTA 전)
  bool on() const { return p_.on; }
  View view(uint32_t now_ms) const;
  Alive lastAlive() const { return p_.alive; }  // 이번 부팅에서 저장한 값 (begin 직후엔 지난 부팅의 마지막)

  // GET /api/log: 번호 from 이상을 최대 max개. *first = 남은 가장 오래된 번호, *end = 다음에 쓸 번호
  int read(uint32_t from, Record* out, int max, uint32_t* first, uint32_t* end) const;

  // 공장 초기화: 파일·켬 상태 모두 지움 (Logger 없이 storage에서도 부름)
  static void wipe(FileIo* io, StateStore* store);

 private:
  struct FileInfo {
    size_t size = 0;
    bool any = false;
    uint32_t first = 0, last = 0;
  };
  void scanFile(int i);
  bool writeOut(uint32_t now_ms, bool all);
  uint32_t epochAt(uint32_t ms) const;
  void saveState(uint32_t now_ms);
  void refill(uint32_t now_ms);

  FileIo* io_ = nullptr;
  StateStore* store_ = nullptr;
  bool fs_ok_ = false;
  uint16_t boot_ = 0;
  Persist p_;
  uint32_t seg_ms_ = 0;  // 이번 켬 구간 시작 uptime (run_s 셈)
  FileInfo f_[2];
  int cur_ = 0;          // 쓰는 파일
  bool aligned_ = false; // 반쪽 줄 정리했는지
  uint32_t next_seq_ = 0;
  Record pend_[kPending];
  int npend_ = 0;
  uint32_t last_flush_ms_ = 0;
  bool flushed_once_ = false;
  uint32_t alive_ms_ = 0;
  uint32_t clock_epoch_ = 0, clock_ms_ = 0;
  uint32_t credit_ms_ = 0, credit_at_ms_ = 0;  // 쓰기 몫 (평균 시간당 횟수 제한)
};

// 여유 힙 새 최저 (kHeapStep 이상 내려갈 때만 true → Kind::Heap)
class HeapWatch {
 public:
  bool note(uint32_t free_bytes) {
    if (min_ == 0 || free_bytes + kHeapStep <= min_) {
      const bool first = min_ == 0;
      min_ = free_bytes;
      return !first;
    }
    return false;
  }
  uint32_t min() const { return min_; }

 private:
  uint32_t min_ = 0;
};

}  // namespace evlog
