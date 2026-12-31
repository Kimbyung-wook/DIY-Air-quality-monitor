// 점검 기록 (장치 안 특이사항 로그, 사용자 2026-12-26 "특이사항만 로깅하면 될 것 같은데"
// "로깅 메뉴에 시작/중지/재시작/종료/삭제 … 로깅 보기도"). 하드웨어 무관, native 시험: test/test_evlog
//
// - 측정값·주기 요약은 저장 안 함. 정상 스캔·Co2도 저장 안 함 (pumpI2c가 거름)
// - 같은 (kind, arg, data)가 10초 안에 되풀이되면 한 줄로 묶음 (count, last_ms)
// - 상태 셋 Off / Running / Paused는 StateStore(NVS)에: 전원을 껐다 켜도 유지
//     시작 Off → Running (새 회차 session+1, 앞 회차는 남김) · 중지 Running → Paused · 재시작 Paused → Running (같은 회차)
//     종료 Running·Paused → Off · 삭제 Off에서만 (모든 회차). 네 전환은 각각 한 줄로 남김
//   Running이 아니면 사건·마지막 동작 시각 모두 안 씀 (플래시 쓰기 0)
// - 기록 중 10분마다 '마지막 동작 시각' 하나만 덮어씀 (StateStore, 줄을 늘리지 않음)
// - 파일 2개 번갈아 (각 kFileBytes, 합 96KB). 가득 차면 오래된 파일을 비우고 새로 씀
// - 플래시 쓰기는 10초에 한 번 이하로 묶어서 (부팅 줄·전환 줄은 바로)
// - 삭제는 메뉴 2초 누름에서만 (REQ-SYS-05), API로는 읽기만. 공장 초기화는 wipe()
// - 기록 보기: query()가 플래시에서 필터·정렬해 한 쪽씩 (전체를 RAM에 올리지 않음)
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
  Remote,     // 원격 제어 임시 상태 (0.4.2): arg = remote::Hold, data = sensors::I2cRemoteEv. 분류 기기
  Wifi = 32,  // arg 1 연결 / 0 끊김, data = RSSI(연결, 부호 있는 값을 uint32로) 또는 끊김 이유
  Hub,        // arg 1 연결(구독 받음) / 0 끊김(push 실패·구독 만료)
  Heap,       // 여유 힙이 새 최저로 kHeapStep 이상 내려감: data = 여유 힙 바이트
  Clock,      // 시각 맞춤: arg 0 허브 / 1 화면 / 2 추정 복원 / 3 SmartThings 서버 / 4 NTP, data = 맞추기 전 epoch (0 = 모름), 줄의 epoch = 맞춘 뒤
              //   arg 2 "추정 시각으로 시작" (사용자 2026-12-26): 전원을 껐다 켜서 NVS의 마지막 시각으로 시작. 이 줄부터
              //   다음 허브·화면 맞춤 줄(arg 0·1)까지의 epoch는 추정 (꺼져 있던 시간만큼 늦음). 그 줄의 (줄 epoch − data)
              //   = 늦은 만큼 → PC에서 추정 구간 epoch에 더해 보정 (tools/soak_log.py pull이 구간 표시)
  LogStart,   // 시작 (새 회차)
  LogStop,    // 종료
  Lost,       // I2C 사건 고리 버퍼에서 못 읽고 지나간 개수: data = 개수
  LogPause,   // 중지
  LogResume,  // 재시작
  I2cSpeed,   // I2C 속도 바꿈 (메뉴, 사용자 2026-12-26): arg = 전 kHz, data = 새 kHz. 분류 I2C 선
  Ota,        // OTA 자동 복구 (사용자 2026-12-28): arg 0 = 새 펌웨어를 확정 못 해 이전 펌웨어로 돌아옴 (그 부팅에 한 줄). 분류 기기
  Direct,     // SmartThings 직결 (사용자 2026-12-31 "직결 끊김도 기록하게 추가해줘"): arg = DirectEv,
              // data = 다시 연결까지 끊겨 있던 초 (arg 1, 처음 연결은 0). 분류 기기
};
const char* kindName(Kind k);  // "scan" … "action", "wifi" "hub" "heap" "clock" "log_start" "log_stop" "lost"
                               // "log_pause" "log_resume" "i2c_speed" "ota" "direct", 모르면 "?"

// 기록 보기 종류 필터 (하나 선택)
enum class Filter : uint8_t {
  All,
  Sensor,  // 센서 통신: Err·Restart·State·Status·Fan·Action (Co2)
  Line,    // I2C 선: Line·Recover·Scan(저장된 것은 문제 스캔뿐)·Mode·Lost
  Device,  // 기기: Boot·Wi-Fi·허브·힙·시각·시작·중지·재시작·종료·원격 제어
};
Filter category(Kind k);  // Sensor·Line·Device 중 하나 (분류는 이 한 곳)
inline bool matches(Filter f, Kind k) { return f == Filter::All || category(k) == f; }

enum class LogState : uint8_t { Off, Running, Paused };
const char* stateName(LogState s);  // "off" "running" "paused"

struct Record {
  uint32_t seq = 0;        // 기록 번호 (삭제 전까지 계속 늘어남, 정렬 기준)
  uint16_t session = 0;    // 회차 (시작마다 +1)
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
static const uint8_t kVersion = 2;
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

// 상태·마지막 동작 시각 (기기: NVS "aqevlog")
struct Alive {
  uint32_t epoch = 0;     // 0 = 모름
  uint32_t uptime_s = 0;
  uint32_t boot = 0;
};
struct Persist {
  LogState state = LogState::Off;
  uint16_t session = 0;        // 지금(또는 마지막) 회차
  uint32_t started_epoch = 0;  // 이번 회차 [시작] 시각, 0 = 모름
  uint32_t run_s = 0;          // 이번 회차 Running으로 지낸 시간 (마지막 저장까지, 부팅을 넘어 합침)
  Alive alive;
};
class StateStore {
 public:
  virtual ~StateStore() {}
  virtual bool load(Persist* p) = 0;  // 없거나 깨졌으면 false (*p 기본값 = Off)
  virtual bool save(const Persist& p) = 0;
  virtual void clear() = 0;
};

// 화면용 (Snapshot의 log_* 값과 같은 필드)
struct View {
  LogState state = LogState::Off;
  uint16_t session = 0;
  uint32_t records = 0;        // 저장된 줄 + 아직 안 쓴 줄 (모든 회차)
  uint32_t bytes = 0, cap_bytes = 0;
  uint32_t started_epoch = 0;
  uint32_t run_s = 0;
  bool fs_ok = false;
};

// 기록 보기 한 쪽 요청 (ui::LogRowsRequest와 같은 뜻)
struct Query {
  Filter filter = Filter::All;
  bool newest_first = true;  // 최신순(기본) / 오래된순 (seq 기준)
  uint32_t offset = 0;       // 필터에 맞는 줄 중 몇 번째부터
  uint32_t end_seq = 0;      // 이 번호 미만만 (보기에 들어올 때의 end로 고정 → 새 줄이 와도 자리가 안 튐). 0 = 지금 end
};
struct QueryResult {
  int n = 0;                 // out에 채운 줄
  uint32_t total = 0;        // 필터에 맞는 전체 줄 (end_seq 미만)
  uint32_t end_seq = 0;      // 실제로 쓴 end (다음 쪽 요청에 그대로)
  uint32_t bytes_read = 0;   // 이번에 플래시에서 읽은 바이트 (시험·성능 확인)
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
static const size_t kChunk = 16;                                    // 파일 읽기 버퍼 16줄 = 512B (스택, 저장·읽기 공용)

class Logger {
 public:
  // 부팅 때 한 번. 저장된 상태를 읽고 (Running이면 이어서 기록), 파일 끝 번호·종류별 개수를 찾음 (파일 전체 한 번 읽음).
  // Running이 아니면 아무것도 안 씀
  void begin(FileIo* io, StateStore* store, bool fs_ok, uint32_t boot_count);
  // 메뉴 전환. 안 되는 상태에서 부르면 false (아무것도 안 함)
  bool start(uint32_t now_ms);   // Off → Running, 새 회차 + LogStart 줄
  bool pause(uint32_t now_ms);   // Running → Paused, LogPause 줄 + 바로 쓰기
  bool resume(uint32_t now_ms);  // Paused → Running, LogResume 줄
  bool stop(uint32_t now_ms);    // Running·Paused → Off, LogStop 줄 + 바로 쓰기
  bool erase(uint32_t now_ms);   // Off에서만 (2초 누름): 모든 회차 파일 지움, 번호 0부터
  // loop마다: 시각(0 = 모름)을 알려 주고, 때가 되면 묶음 쓰기·마지막 동작 시각 저장
  void tick(uint32_t now_ms, uint32_t epoch);
  // 사건 하나 (Running이 아니면 버림). Boot는 바로 씀
  void add(uint32_t ms, Kind kind, uint8_t arg, uint32_t data);
  void flush(uint32_t now_ms);  // 남은 줄 모두 씀 (재부팅·OTA 전)
  LogState state() const { return p_.state; }
  bool on() const { return p_.state == LogState::Running; }
  uint16_t session() const { return p_.session; }
  View view(uint32_t now_ms) const;
  Alive lastAlive() const { return p_.alive; }  // 이번 부팅에서 저장한 값 (begin 직후엔 지난 부팅의 마지막)
  uint32_t end() const { return next_seq_; }     // 다음에 쓸 번호

  // GET /api/log: 번호 from 이상을 오래된순으로 최대 max개. *first = 남은 가장 오래된 번호, *end = 다음에 쓸 번호
  int read(uint32_t from, Record* out, int max, uint32_t* first, uint32_t* end) const;
  // 기록 보기: 필터·정렬해 offset부터 최대 max개. 파일을 작은 버퍼(16줄)로 차례로 읽고, 쪽 범위의 줄만 out에.
  // 전체 건수(total)는 종류별 개수 캐시로 셈 (end_seq 뒤에 들어온 줄만 따로 빼므로 파일 전체를 다시 읽지 않음).
  // 읽는 양: 최신순은 (offset + max)번째 맞는 줄까지, 오래된순은 처음부터 그 줄까지. 최대 = 파일 전체 96KB
  QueryResult query(const Query& q, Record* out, int max) const;

  // 공장 초기화: 파일·상태 모두 지움 (Logger 없이 storage에서도 부름)
  static void wipe(FileIo* io, StateStore* store);

 private:
  struct FileInfo {
    size_t size = 0;
    bool any = false;
    uint32_t first = 0, last = 0;
    uint32_t cat[3] = {0, 0, 0};  // 종류별 올바른 줄 수 (Sensor·Line·Device)
  };
  void scanFile(int i);
  bool writeOut(uint32_t now_ms, bool all);
  uint32_t epochAt(uint32_t ms) const;
  void saveState(uint32_t now_ms);
  void refill(uint32_t now_ms);
  void addTransition(uint32_t now_ms, Kind k);

  FileIo* io_ = nullptr;
  StateStore* store_ = nullptr;
  bool fs_ok_ = false;
  uint16_t boot_ = 0;
  Persist p_;
  uint32_t seg_ms_ = 0;  // 이번 Running 구간 시작 uptime (run_s 셈)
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

// 직결 상태가 바뀔 때만 한 줄 (SDK 재시도마다 남기지 않음)
enum class DirectEv : uint8_t { Down = 0, Up = 1, Deleted = 2, Failed = 3, None = 255 };
enum class DirectRun : uint8_t { Other, Connected, Disconnected, Deleted, Failed };  // Other = 시작 안 함·접속 중
class DirectWatch {
 public:
  DirectEv update(uint32_t now_ms, DirectRun r, uint32_t* data) {
    *data = 0;
    if (r == DirectRun::Connected) {
      if (last_ == DirectEv::Up) return DirectEv::None;
      if (was_up_) *data = (now_ms - down_ms_) / 1000;
      was_up_ = true;
      return last_ = DirectEv::Up;
    }
    const DirectEv e = r == DirectRun::Deleted      ? DirectEv::Deleted
                       : r == DirectRun::Failed     ? DirectEv::Failed
                       : last_ == DirectEv::Up      ? DirectEv::Down  // 연결돼 있다가 끊김·다시 접속 중
                                                    : DirectEv::None;
    if (e == DirectEv::None || e == last_) return DirectEv::None;
    if (last_ == DirectEv::Up) down_ms_ = now_ms;
    return last_ = e;
  }

 private:
  DirectEv last_ = DirectEv::None;
  bool was_up_ = false;
  uint32_t down_ms_ = 0;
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
