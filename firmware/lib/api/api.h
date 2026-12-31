// HTTP API (REQ-NET-08~12·REQ-SEC-01, docs/spec/design.md DES-NET-03). 하드웨어 무관, native 테스트: test/test_api
//
// 웹 서버 어댑터(src/net)는 요청을 Request로 넘기고 Response를 그대로 돌려준다.
// JSON 만들기·읽기, 토큰 확인, 경로 고르기, 값 검사는 모두 여기서. 실제 동작(FRC, 저장)은 Backend.
//
//   GET    /api/status          상태 (토큰 없음)
//   GET    /api/info            기기 정보·전압·리셋 이유 (토큰 없음)
//   GET    /api/voltage?since=N 전압 1초 점 (토큰 없음, 읽기 전용, 0.4.1)
//   GET    /api/voltage?raw=N   전압 0.1초 표본 (토큰 없음, 읽기 전용, 0.4.1)
//   GET    /api/settings        설정 (토큰 없음, 토큰·Wi-Fi 비밀번호는 내보내지 않음)
//   POST   /api/settings     🔒 일부 키만 보내도 됨. 하나라도 틀리면 아무것도 안 바꾸고 400
//                               GET에만 있는 읽기 전용 키 "subscribe"(→ /api/subscribe)·"wifi_ssid"(→ 설정 모드)는
//                               POST에서 모르는 키로 400. GET 응답을 그대로 되돌려 보내려면 이 둘을 빼야 함 (test_api 고정)
//   POST   /api/calibrate/co2 🔒 {"ppm": 420} → SCD41 FRC 시작 (400~2000). 202, 결과는 /api/info의 "frc"
//   POST   /api/subscribe    🔒 {"host": "192.168.0.10", "port": 39500}
//   DELETE /api/subscribe    🔒
//   POST   /api/pair            토큰 없음. 허브 연결 창(측정기 [허브 연결] 2초, 2분)이 열려 있을 때만
//                               {"token": "..."}를 한 번 주고 창을 닫음. 아니면 403 (오답 제한에 셈)
//                               (REQ-SEC-11·12, DEC-SEC-06, DES-SEC-05)
// 🔒 = X-Auth-Token 헤더가 API 토큰과 같아야 함 (토큰이 아직 없으면 항상 401)
// 본문이 Service::kMaxBody(2048 B)보다 길면 토큰 확인 전에 413, JSON 중첩이 4단계보다 깊으면 400 (DES-NET-03)
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config.h"
#include "net_logic.h"
#include "remote.h"
#include "snapshot.h"

namespace api {

enum class Route : uint8_t {
  NotFound,
  MethodNotAllowed,
  Status,
  Info,
  SettingsGet,
  SettingsPost,
  CalibrateCo2,
  Subscribe,
  Unsubscribe,
  Pair,
  I2cLog,  // GET /api/i2c_log?since=N (토큰 없음, 읽기 전용)
  Voltage,  // GET /api/voltage?since=N 전압 1초 점 (토큰 없음, 읽기 전용)
  EvLog,   // GET /api/log?from=N 점검 기록 (토큰 없음, 읽기 전용. 삭제·시작·종료는 메뉴에서만)
  Control,  // POST /api/control 원격 제어 (토큰 + 기기 메뉴 허용, 0.4.2 사용자 2026-12-27, lib/remote)
};

Route match(const char* method, const char* path);
bool needsAuth(Route r);
// 상수 시간 비교. token이 비었으면 false
bool authorized(const char* header, const char* token);

// 기기 정보 화면·/api/info에만 있는 값
// 센서 통신 통계 (REQ-SEN-16, 드라이버 DriverStats를 main이 옮겨 담음)
struct LinkStats {
  uint32_t ok = 0, nack = 0, crc = 0, timeout = 0, restarts = 0;
  // 마지막으로 Error로 넘어가게 한 실패 (0.4.1): "nack"·"crc"·"timeout"·"status"·"no_signal"·"bad_data", 없으면 null
  const char* last_error = nullptr;
};

// SEN68 팬 세정 기록 (REQ-UI-26, REQ-NET-09, DES-SEN-05)
// 드라이버 sensors::FanCleanRecord·FanCleanInfo를 main이 옮겨 담음
struct FanCleanInfo {
  uint32_t last_epoch = 0;  // 마지막 세정 UTC epoch, 모르면 0 (한 번도 안 했거나 허브 시각 전)
  uint32_t since_s = 0;     // 마지막 세정 뒤 누적 가동 초 (기록이 없으면 첫 부팅부터)
  int days = 7;             // 설정 주기
  bool running = false;     // 지금 세정 중
};

// SEN68 VOC 기록용 (사용자 2026-12-25): /api/info "voc_debug". 해석하지 않은 원본 (age_s 0xFFFFFFFF = 없음)
struct VocDebug {
  bool has_raw = false;
  uint16_t raw_voc = 0xFFFF, raw_nox = 0xFFFF;  // 0xFFFF = 센서가 값 없음
  uint32_t raw_age_s = 0;
  bool has_state = false;
  uint8_t state[8] = {};
  uint32_t state_age_s = 0;
};

// 주기 I2C 점검 기록 (사용자 2026-12-25): /api/info "i2c_scan". 주소 순서 0x44·0x62·0x6B (sensors::kExpectedI2cAddrs)
struct I2cScanLog {
  static const int kAddrs = 3;
  uint32_t runs = 0;
  uint32_t age_s = 0;  // runs 0이면 null
  uint8_t addr[kAddrs] = {0x44, 0x62, 0x6B};
  uint32_t ack[kAddrs] = {}, nack[kAddrs] = {};
  bool last_ack[kAddrs] = {};
  bool lines_known = false;
  uint32_t sda_low = 0, scl_low = 0;
  bool last_sda_high = false, last_scl_high = false;
  uint32_t deferred = 0;
  uint32_t skipped = 0;           // 선이 LOW라 ping 안 한 점검
  uint32_t interval_ms = 60000;   // 지금 간격 (60000 / 500)
  uint32_t fast_entries = 0;      // 빠른 점검으로 바뀐 횟수
  uint32_t problems = 0;          // 문제로 센 사건 수
  uint32_t log_end = 0;           // /api/i2c_log 다음 번호 (= 지금까지 기록한 사건 수)
  uint16_t khz = 0;               // 지금 I2C 속도 (메뉴 I2C 상태/설정, 읽기 전용)
};

// GET /api/i2c_log 한 쪽 (사용자 2026-12-25, 버스 이상 주기 분석). 번호 since부터 최대 kMax개.
// kind는 sensors::I2cEv 순서 (bridge가 static_assert). 응답이 버퍼에 다 안 들어가면 앞쪽만 쓰고 next로 이어 읽게 함
enum class I2cLogKind : uint8_t { Scan, Err, Recover, Co2, Fan, Status, Mode, Restart, State, Line, Boot, Action, Remote };
struct I2cLogEvent {
  uint32_t ms;
  I2cLogKind kind;
  uint8_t arg;
  uint32_t data;
};
struct I2cLogPage {
  static const int kMax = 64;
  uint32_t now_ms = 0;
  uint32_t cap = 0;      // 고리 버퍼 칸 수
  uint32_t first = 0;    // 남아 있는 가장 오래된 번호
  uint32_t end = 0;      // 다음에 쓸 번호
  uint32_t from = 0;     // ev[0]의 번호
  uint32_t lost = 0;     // since부터 first 전까지 덮어써져 못 주는 개수
  bool restart = false;  // since > end: 기기가 다시 켜져 번호가 0부터 (from = first)
  uint32_t boot_count = 0;           // PC가 기기 재시작을 알아보게 (번호가 0부터 다시)
  const char* reset_reason = "unknown";
  int n = 0;
  I2cLogEvent ev[kMax];
};
size_t buildI2cLog(const I2cLogPage& p, char* out, size_t cap);

// GET /api/voltage 한 쪽 (사용자 2026-12-27, 센서 동작별 전압 변화 분석). 1초 점 번호 since부터 최대 kMax개.
// 기기에 160초쯤 남음 → 1분에 한 번 next로 이어 읽으면 안 빠짐
struct VoltagePage {
  static const int kMax = 60, kChannels = 2;
  uint32_t boot_count = 0, now_ms = 0;
  uint32_t cap = 0, first = 0, end = 0, from = 0, lost = 0;  // 뜻은 I2cLogPage와 같음
  bool restart = false;
  int n = 0;
  struct Point {
    uint32_t ms;                  // 그 1초가 끝난 가동 ms
    uint16_t mv[kChannels][3];    // [5V, 센서 3.3V][평균, 최저, 최고] 레일 mV. 평균 0 = 값 없음 (null)
  } pt[kMax];
};
// {"boot_count":,"now_ms":,"cap":,"first":,"end":,"from":,"lost":,"restart":,
//  "fields":["ms","v5_avg","v5_min","v5_max","v33_avg","v33_min","v33_max"],"points":[[…]…],"next":,"more":}
size_t buildVoltage(const VoltagePage& p, char* out, size_t cap);

// GET /api/voltage?raw=N 한 쪽 (사용자 2026-12-27): 0.1초 표본 번호 N부터 최대 kMax개.
// 기기에 약 65초 남음 → 20초에 한 번, more가 true면 바로 이어 읽으면 안 빠짐
struct VoltageRawPage {
  static const int kMax = 210;
  uint32_t boot_count = 0, now_ms = 0;
  uint32_t cap = 0, first = 0, end = 0, from = 0, lost = 0;  // 뜻은 VoltagePage와 같음
  bool restart = false;
  uint32_t max_gap_ms = 0, late = 0;  // 부팅 뒤 가장 긴 표본 간격, 간격이 표본 간격 × 1.5 이상인 표본 수
  uint32_t sample_ms = 100;           // 지금 표본 간격 (설정 volt_sample_ms, 0.4.2)
  uint32_t ms0 = 0;                   // pt[0]을 잰 가동 ms
  int n = 0;
  struct Point {
    uint16_t gap;    // 앞 표본과의 간격 ms
    uint16_t mv[2];  // 5V, 센서 3.3V (레일 mV, 0 = 값 없음)
  } pt[kMax];
};
// {"boot_count":,"now_ms":,"cap":,"first":,"end":,"from":,"lost":,"restart":,"max_gap_ms":,"late":,"sample_ms":,"ms0":,
//  "gap":[…],"v5":[…],"v33":[…],"next":,"more":}   배열 셋은 길이가 같음. 잰 때: ms[0] = ms0, ms[i] = ms[i-1] + gap[i]
size_t buildVoltageRaw(const VoltageRawPage& p, char* out, size_t cap);

// GET /api/log 한 쪽 (점검 기록, lib/evlog). 번호 from부터 최대 kMax개. kind는 이름 글자 (bridge가 evlog::kindName으로)
struct EvLogRecord {
  uint32_t seq, uptime_ms, epoch, data, last_ms;
  uint16_t boot, count, session;
  uint8_t arg;
  const char* kind;
};
struct EvLogPage {
  static const int kMax = 24;
  const char* state = "off";  // "off" "running" "paused"
  uint16_t session = 0;       // 지금(또는 마지막) 회차
  uint32_t first = 0, end = 0;
  uint32_t alive_epoch = 0, alive_uptime_s = 0, alive_boot = 0;  // 마지막 동작 시각 (10분마다 저장)
  int n = 0;
  EvLogRecord rec[kMax];
};
// {"state":,"session":,"first":,"end":,"last_alive":{"epoch","uptime_s","boot"},
//  "records":[[seq,session,boot,uptime_ms,epoch,"kind",arg,data,count,last_ms]…],"next":,"more":}
size_t buildEvLog(const EvLogPage& p, char* out, size_t cap);

struct InfoExtra {
  const char* reset_reason = "unknown";
  uint32_t boot_count = 0;
  uint32_t brownout_count = 0;
  uint32_t watchdog_count = 0;
  const char* device_id = "";      // DEC-NET-04, 공장 MAC 끝 4자리 소문자 hex
  const char* hostname = "";       // "aqmon-xxxx"
  const char* mac = "";
  bool hub_registered = false;
  const char* frc_status = "none";  // "none" "running" "done" "failed"
  int frc_correction_ppm = 0;       // done일 때
  FanCleanInfo fan_clean;
  const char* fan_state = "unknown";  // SEN68 팬: "unknown" "ok" "speed_warning" "stopped" "cleaning" (0.4.1)
  LinkStats link[4];                // ui::SensorId 순서 (sen68, scd41, sht45, ze07)
  uint32_t i2c_recoveries = 0;      // 버스 9펄스 복구
  uint32_t ze07_frames = 0, ze07_bad_frames = 0;
  int tz_offset_min = 540;          // 기기 정보 "현지 시각" 계산용과 같은 값
  // 힙 (0.3.2): 8비트 힙 = MALLOC_CAP_INTERNAL|8BIT (malloc·Wi-Fi·lwIP·OTA가 쓰는 내부 RAM, IRAM 32비트 전용 힙 제외).
  // 여유·전체·24시간 최소·최대는 Snapshot의 free_heap·heap_total·free_heap_min/max_24h (같은 기준)
  uint32_t free_heap_min_boot = 0;  // 부팅 뒤 최저 (heap_caps_get_minimum_free_size)
  uint32_t heap_max_block = 0;      // 가장 큰 빈 블록 (OTA는 4KB 한 덩어리가 필요)
  uint32_t hist_iram_bytes = 0;     // 그래프 점 버퍼 중 IRAM에 잡힌 바이트 (나머지는 일반 RAM)
  // 송신 (0.3.2): HTTP 응답·허브 푸시. fail = 시간 초과(메모리 부족·상대가 안 받음) + 소켓 오류·연결 실패
  uint32_t http_ok = 0, http_fail = 0, push_ok = 0, push_fail = 0;
  VocDebug voc_debug;
  I2cScanLog i2c_scan;
  // 원격 제어 (0.4.2): "remote":{"allowed":,"active":["sen68_stop",…],"left_s":} (remote::holdName 이름)
  bool remote_allowed = false;
  uint8_t remote_active = 0;  // 1 << remote::Hold
  uint32_t remote_left_s = 0;
  // 시계 밀림 학습 (사용자 2026-12-28): "clock":{"drift_ppm" (배운 값 없으면 null),"learned_h","segment_h","samples",
  //   "segment_ppm","segment_err_ppm" (지금 구간, 모르면 null)}
  bool clock_drift_valid = false;
  float clock_drift_ppm = 0;    // 단조 시계 오차 (+ 빠름 / − 느림), 이만큼 보정 중
  float clock_learned_h = 0;    // 배운 구간 시간 합
  float clock_segment_h = 0;    // 지금 모으는 구간 길이
  uint16_t clock_samples = 0;   // 지금 구간 표본 수
  bool clock_segment_known = false;  // 지금 구간 기울기·불확도를 앎 (표본 3개 이상)
  float clock_segment_ppm = 0;       // 지금 구간만의 ppm (NTP 실측과 비교용)
  float clock_segment_err_ppm = 0;   // 그 불확도 (1σ)
  // OTA 자동 복구 (사용자 2026-12-28): "ota":{"slot","pending","previous","reverted"}
  const char* ota_slot = "";      // 지금 도는 앱 칸 "app0"/"app1"
  bool ota_pending = false;       // 새 펌웨어 확인 전 (문제가 있으면 이전으로 돌아감)
  const char* ota_previous = "";  // 바로 앞에 확정됐던 버전
  const char* ota_reverted = "";  // 확정 못 하고 되돌아온 버전 (다음 확정 때 지움)
};

// POST /api/control 결과 (Backend::control)
enum class ControlResult : uint8_t {
  Ok,
  BadValue,     // 400: hold_s·value 범위 밖 (remote::plan)
  Busy,         // 409 busy: 센서 기능 진행 중·멈춘 센서에 한 번 동작·센서가 측정 순서 밖 (없음·초기화 중)
  Unavailable,  // 409: 이 기기에서 못 함 (예: Wi-Fi 설정 모드 중 wifi_quiet), reason에 이유
  NotSupported, // 404
};
struct ControlReply {
  const char* reason = "";    // Busy·Unavailable 이유 (영문 짧게)
  uint8_t active = 0;         // 처리 뒤 켜진 임시 상태 (1 << remote::Hold)
  uint32_t left_s = 0;
};
// {"cmd":"sen68_stop","hold_s":60} / {"cmd":"brightness","value":30,"hold_s":120} / {"cmd":"release"}.
// 모르는 키·명령, hold_s가 0 이상의 정수가 아님, value가 정수가 아님 → false (400). 범위는 remote::plan이 봄
bool parseControl(const char* body, remote::Request* out, char* err, size_t cap);

enum class FrcStart : uint8_t { Accepted, NotRunning, TooSoon, Busy, BadValue };

// JSON 만들기. 길이 (cap이 모자라면 0)
// hub_registered·time_synced: 드라이버가 장치 재시작·구독 유실을 알아채 다시 구독하도록 (REQ-ST-18)
size_t buildStatus(const ui::Snapshot& s, bool hub_registered, char* out, size_t cap);
size_t buildInfo(const ui::Snapshot& s, const InfoExtra& x, char* out, size_t cap);
size_t buildSettings(const cfg::Config& c, char* out, size_t cap);
size_t buildPush(const char* event, const char* value, uint32_t ts, char* out, size_t cap);
size_t buildError(const char* msg, char* out, size_t cap);

// 일부 키만 있어도 됨. 성공하면 *io에 반영하고 true. 실패면 false, err에 이유 —
// 이때 *io는 일부만 바뀌어 있을 수 있으니 호출한 쪽은 사본을 넘기고 실패하면 버린다 (Service가 그렇게 함 → 원자적 400)
bool applySettings(const char* body, cfg::Config* io, char* err, size_t err_cap);
// "time"(UTC epoch 초, 선택)은 허브 시각 (DEC-NET-02). 없으면 *epoch = 0. 2024-01-01 전이거나 정수가 아니면 400
bool parseSubscribe(const char* body, char host[16], uint16_t* port, uint32_t* epoch, char* err, size_t err_cap);
bool parseCalibrateCo2(const char* body, int* ppm, char* err, size_t err_cap);

// 항목 키 (ui::ItemId 순서): "temp" "rh" "pm1" "co2" "pm25" "co" "pm10" "voc" "nox" "hcho"
const char* itemKey(int item);

struct Request {
  const char* method = "GET";
  const char* path = "/";
  const char* body = "";
  const char* token = nullptr;      // X-Auth-Token 헤더 (없으면 nullptr)
  const char* remote_ip = "";
  uint32_t now_ms = 0;              // 토큰 오답 제한용 (millis)
  const char* since = nullptr;      // GET /api/i2c_log?since=, /api/voltage?since= 값 (없으면 nullptr)
  const char* raw = nullptr;        // GET /api/voltage?raw= 값 (있으면 since보다 먼저)
  const char* from = nullptr;       // GET /api/log?from= 값 (없으면 nullptr = 처음부터)
  bool viewer = false;              // 웹 화면이 부름 (?view=1): 응답은 같고 허브 폴링으로 세지 않음
};

// 토큰 오답 제한 (REQ-SEC-09, DES-SEC-03, DEC-SEC-05): 60초 안에 5번 넘게 틀리면 60초 동안 🔒 요청 429.
// 장치 전체 하나 (IP별로 나누지 않음: 공격자가 IP를 바꿔도 같음, 허브도 잠깐 막히지만 1분 뒤 풀림)
class AuthLimiter {
 public:
  static constexpr uint32_t kWindowMs = 60000;
  static constexpr int kMaxFails = 5;
  static constexpr uint32_t kLockMs = 60000;

  bool locked(uint32_t now_ms);
  void onFail(uint32_t now_ms);
  uint32_t retryAfterS(uint32_t now_ms);  // 잠겨 있지 않으면 0

 private:
  uint32_t fails_[kMaxFails + 1] = {};
  int n_ = 0, head_ = 0;
  bool locked_ = false;
  uint32_t lock_start_ms_ = 0;
};

struct Response {
  int status = 200;
  const char* body = "";       // JSON (Service 안의 버퍼)
  uint32_t retry_after_s = 0;  // 0이 아니면 `Retry-After` 헤더 (429, DES-SEC-03)
};

// HTTP 상태 줄의 reason phrase (RFC 9110). Arduino WebServer는 429 등을 빈 문자열로 보내므로 직접 씀. 모르면 ""
const char* reasonPhrase(int status);

// 응답 머리 (상태 줄 + Content-Type·Content-Length·[Retry-After]·Connection: close + 빈 줄).
// WebServer::send가 reason phrase나 Retry-After를 못 넣는 응답(429)을 net.cpp가 소켓에 직접 쓸 때 씀.
// 반환: 길이 (cap이 모자라면 0)
size_t buildResponseHead(const Response& r, size_t body_len, char* out, size_t cap);

class Backend {
 public:
  virtual ~Backend() {}
  virtual void snapshot(ui::Snapshot* s) = 0;
  virtual void info(InfoExtra* x) = 0;
  virtual const cfg::Config& config() = 0;
  // 바뀐 설정을 적용하고 저장. flush = 바로 저장 (허브 주소)
  virtual void applyConfig(const cfg::Config& c, bool flush) = 0;
  // SCD41 FRC 시작 (약 1초 걸림, 결과는 info()의 frc_status)
  virtual FrcStart runFrc(int ppm) = 0;
  // /api/status를 누가 읽었는지 (허브 연결 표시)
  virtual void onStatusPolled(const char* remote_ip) { (void)remote_ip; }
  // 시계 밀림 빨리 배우기 (사용자 2026-12-28): true면 이 주소의 GET /api/status에 hub_registered=false
  //   → 드라이버가 약 60초 간격으로 다시 구독하며 허브 시각을 줌. 구독한 허브 주소에만 (웹 화면·PC는 사실대로)
  virtual bool wantHubTime(const char* remote_ip) { (void)remote_ip; return false; }
  // 허브가 /api/subscribe로 준 시각 (DEC-NET-02). 맞췄으면 true
  virtual bool onHubTime(uint32_t epoch) {
    (void)epoch;
    return false;
  }
  // /api/pair로 토큰을 건넴 (화면 "허브에 연결됨", 기록용)
  virtual void onPaired(const char* remote_ip) { (void)remote_ip; }
  // GET /api/i2c_log: has_since false면 남은 것 처음부터. 지원 안 하면 false (404)
  virtual bool i2cLog(bool has_since, uint32_t since, uint32_t now_ms, I2cLogPage* p) {
    (void)has_since;
    (void)since;
    (void)now_ms;
    (void)p;
    return false;
  }
  // GET /api/voltage: has_since false면 남은 것 처음부터. 지원 안 하면 false (404)
  virtual bool voltage(bool has_since, uint32_t since, uint32_t now_ms, VoltagePage* p) {
    (void)has_since;
    (void)since;
    (void)now_ms;
    (void)p;
    return false;
  }
  // GET /api/voltage?raw=N. 지원 안 하면 false (404)
  virtual bool voltageRaw(uint32_t since, uint32_t now_ms, VoltageRawPage* p) {
    (void)since;
    (void)now_ms;
    (void)p;
    return false;
  }
  // GET /api/log: has_from false면 남은 것 처음부터. 지원 안 하면 false (404)
  virtual bool evLog(bool has_from, uint32_t from, EvLogPage* p) {
    (void)has_from;
    (void)from;
    (void)p;
    return false;
  }
  // POST /api/control (토큰·허용은 Service가 먼저 봄). 범위 검사 remote::plan → 실제 동작. 지원 안 하면 NotSupported
  virtual ControlResult control(const remote::Request& r, uint32_t now_ms, ControlReply* out) {
    (void)r;
    (void)now_ms;
    (void)out;
    return ControlResult::NotSupported;
  }
};

class Service {
 public:
  // 응답 버퍼. buildInfo·buildSettings 최악 크기가 들어가는지 test_api가 확인 (여유 바이트를 출력)
  // 2026-12-04 최악: /api/info 1354 B (여유 1717 B), /api/settings 1101 B (여유 1970 B)
  static constexpr size_t kBufSize = 3072;
  // 요청 본문 최대 길이 (D6). 가장 큰 정상 본문 = GET /api/settings 응답 최악 1101 B (되돌려 보내기)
  static constexpr size_t kMaxBody = 2048;

  explicit Service(Backend* b) : b_(b) {}
  Response handle(const Request& r);
  // 허브 연결 창 (메뉴 [허브 연결] 2초 → open, 화면을 떠나면 close)
  net::PairWindow& pairing() { return pair_; }

 private:
  Response json(int status, size_t n);
  Response error(int status, const char* msg);
  Response lockedResponse(uint32_t now_ms);
  Response pair(const Request& q);
  // 경로별 (handle이 확인을 마친 뒤)
  Response status(const Request& q);
  Response info(const Request& q);
  Response i2cLog(const Request& q);
  Response voltage(const Request& q);
  Response evLog(const Request& q);
  Response settingsPost(const Request& q);
  Response calibrateCo2(const Request& q);
  Response control(const Request& q);
  Response subscribe(const Request& q);
  Response unsubscribe(const Request& q);

  Backend* b_;
  AuthLimiter limiter_;
  net::PairWindow pair_;
  char buf_[kBufSize];
};

}  // namespace api
