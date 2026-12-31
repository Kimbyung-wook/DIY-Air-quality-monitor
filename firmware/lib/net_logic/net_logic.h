// 네트워크 쪽 판단 로직 (하드웨어 무관, native 테스트: test/test_net)
//   - WifiLogic: 설정 모드(AP) 열고 닫기, STA 재연결 간격 (REQ-NET-01, UI_DESIGN §3.6)
//   - PushQueue: 이벤트 푸시 1회 재시도 (docs/spec/design.md DES-NET-04)
//   - SensorErrorWatcher: 센서 상태가 오류로 바뀌는 순간 찾기 (dev-split §5: 감지는 드라이버, 전송은 통합)
//   - PairWindow: 허브 연결(페어링) 2분 창, 한 번만 (REQ-SEC-11·12, DES-SEC-05)
//   - makeToken, resetReasonKey, buildPortalPage, apName
//   - hubRequestBlocked: 허브 연결 끔 때 거부할 요청 (B11)
//   - ClockKeeper: 시각 맞춤 출처 (허브·화면, 허브 우선), EdgeWatch: 점검 기록 연결 사건 감지 (힙 최저는 evlog::HeapWatch)
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "snapshot.h"

namespace net {

// --- Wi-Fi ---------------------------------------------------------------------------

enum WifiCmd : uint8_t {
  kCmdNone = 0,
  kCmdConnect = 1,   // WiFi.begin(저장된 SSID)
  kCmdStartAp = 2,   // 설정 모드 AP + 포털 열기 (STA는 그대로)
  kCmdStopAp = 4,    // 설정 모드 닫기
  kCmdStaOff = 8,    // Wi-Fi 끔 (B11): STA 연결 끊기, 다시 연결 안 함 (설정 모드 AP는 그대로)
  kCmdRadioOff = 16, // Wi-Fi 끔 (B11): 무선 끔 (WIFI_OFF). 설정 모드가 열려 있으면 닫힐 때 같이 나옴
};

class WifiLogic {
 public:
  static constexpr uint32_t kApIdleMs = 10UL * 60 * 1000;  // 10분 동안 접속이 없으면 닫음 (설정이 있을 때만)
  static constexpr uint32_t kRetryMinMs = 10000;
  static constexpr uint32_t kRetryMaxMs = 120000;

  // 부팅: 저장된 설정이 없으면 설정 모드. enabled = 설정의 Wi-Fi 켬 (B11): 끔이면 무선 끔 (설정이 없어도 AP 안 엶)
  uint8_t begin(bool has_creds, uint32_t now_ms, bool enabled = true);
  // 주기적으로. link_up = STA 연결됨
  uint8_t poll(bool has_creds, bool link_up, uint32_t now_ms);

  uint8_t requestSetup(uint32_t now_ms);      // 메뉴 [설정 모드] 2초
  uint8_t requestStopSetup();                 // [설정 모드 끝내기]
  uint8_t requestReconnect(uint32_t now_ms);  // [다시 연결] (Wi-Fi 끔이면 아무것도 안 함)
  // Wi-Fi 켬·끔 (B11, 설정이 바뀌면 부름. 같은 값이면 kCmdNone).
  // 끔: 설정 모드가 열려 있으면 STA만 끊고 AP는 닫힐 때까지 (닫힐 때 kCmdRadioOff), 아니면 무선 끔. 재연결 시도 없음
  // 켬: 바로 연결 시도 (재시도 간격 처음부터). 설정 모드(AP)는 Wi-Fi 끔이어도 메뉴로 열 수 있음
  uint8_t setEnabled(bool enabled, uint32_t now_ms);
  bool enabled() const { return enabled_; }
  void onPortalActivity(uint32_t now_ms) { ap_activity_ms_ = now_ms; }  // 폰이 포털 페이지를 열 때

  bool setupActive() const { return ap_; }
  // 설정 모드가 닫히기까지 남은 초 (설정이 없으면 닫히지 않음: -1. Wi-Fi 끔이면 설정이 없어도 10분 뒤 닫힘)
  int32_t apSecondsLeft(bool has_creds, uint32_t now_ms) const;
  uint32_t retryDelayMs() const { return retry_ms_; }

 private:
  bool closesIdleAp(bool has_creds) const { return has_creds || !enabled_; }
  bool ap_ = false;
  bool enabled_ = true;
  bool was_up_ = false;
  uint32_t ap_activity_ms_ = 0;
  uint32_t next_try_ms_ = 0;
  uint32_t retry_ms_ = kRetryMinMs;
};

// --- 설정 모드 AP 비밀번호 (DEC-SEC-01) ------------------------------------------------
// WPA2, 설정 모드를 열 때마다 새로 만든 무작위 숫자 kApPassLen자리. NVS에 저장하지 않음.
constexpr int kApPassLen = 8;  // WPA2 최소 8자 (사용자 결정 "숫자 8자리")
using RandFn = uint32_t (*)();  // 기기: esp_random, 시험: 고정 수열
// 각 자리 0~9 편향 없음 (2^32를 10으로 나눈 나머지 구간은 버리고 다시 뽑음)
void makeApPassword(RandFn rnd, char out[kApPassLen + 1]);
// Wi-Fi QR 문자열 "WIFI:T:WPA;S:<ssid>;P:<pw>;;" (\ ; , : " 앞에 \). 길이, 모자라면 0
size_t wifiQrString(const char* ssid, const char* pass, char* out, size_t cap);

// 비밀번호·QR 표시 타이머: 설정 모드를 열거나 화면을 탭하면 1분 보이고 가림 (AP는 계속 열림)
class SecretReveal {
 public:
  static constexpr uint32_t kShowMs = 60000;
  void show(uint32_t now_ms) { on_ = true; since_ms_ = now_ms; }
  void hide() { on_ = false; }
  bool visible(uint32_t now_ms);           // 1분 지나면 스스로 가림
  int32_t secondsLeft(uint32_t now_ms);    // 가려져 있으면 0

 private:
  bool on_ = false;
  uint32_t since_ms_ = 0;
};

// --- 허브 연결 (페어링) 창 (REQ-SEC-11·12, DEC-SEC-06, DES-SEC-05) ---------------------------------
// 메뉴 '허브 연결' [허브 연결] 2초 누름 → 2분 동안 열림. 그동안 POST /api/pair 한 번만 토큰을 주고 바로 닫힘.
// 2분이 지나거나 토큰 화면을 떠나거나(main.cpp) 토큰을 재생성하면 닫힘
class PairWindow {
 public:
  static constexpr uint32_t kOpenMs = 120000;   // 2분
  static constexpr uint32_t kDoneShowMs = 30000;  // "허브에 연결됨" 표시 시간

  void open(uint32_t now_ms) {
    open_ = true;
    since_ms_ = now_ms;
    done_ = false;
  }
  void close() { open_ = false; }
  bool isOpen(uint32_t now_ms);            // 2분 지나면 스스로 닫힘
  int32_t secondsLeft(uint32_t now_ms);    // 닫혀 있으면 0
  // 열려 있으면 닫고 true (한 번만). 닫혀 있으면 false
  bool take(uint32_t now_ms);
  // take 뒤 30초 동안 true ("허브에 연결됨"). open·clearDone으로 지움
  bool recentlyPaired(uint32_t now_ms);
  void clearDone() { done_ = false; }

 private:
  bool open_ = false;
  uint32_t since_ms_ = 0;
  bool done_ = false;
  uint32_t done_ms_ = 0;
};

// 남은 초 → "1:58" (분:초 두 자리)
void formatMinSec(char* out, size_t cap, int32_t seconds);

// --- 시각 (DEC-NET-02: 허브가 주는 시각, 인터넷 NTP 안 씀) ---------------------------------------
constexpr uint32_t kClockToleranceS = 5;
// 장치 시각을 허브 시각으로 맞출지: 장치 시각이 없거나(0) 5초 넘게 어긋날 때만
bool shouldSetClock(uint32_t device_epoch, uint32_t hub_epoch);

// 시각 출처 (점검 기록·화면 안내). 값은 RTC 메모리에 남겨 소프트 재시작 뒤 이어 감 (바꾸지 말 것, 끝에 더함)
//   Estimated (사용자 2026-12-26 "마지막 시간을 저장해뒀다가 사용할래? 업데이트 받으면 다시 엎어씌우고."):
//   전원을 껐다 켜서 시계가 없을 때 NVS에 저장해 둔 마지막 시각으로 시작. 꺼져 있던 시간만큼 늦음
//   → API time_synced는 false (허브 드라이버가 시각을 다시 주게), 화면은 흐리게, 그래프 기록에는 시각 없음으로
//   Cloud (exp/st-server-time, 사용자 2026-12-28 "직결일 때는 삼성 서버에서 시각 받도록 바꿔줘 / 직결 연결 직후 일회성으로만"):
//   SmartThings 서버가 접속을 expired.jwt로 거절하며 준 currentTime. 확정 시각으로 침, 다음 허브 시각이 오면 허브가 덮음
//   Ntp (exp/st-ntp, 사용자 2026-12-28 "NTP 서버 요청이 그닥 맘에 들진 않지만.. 그렇게 일단 해보자"): 직결을 쓰는 동안만
//   NTP 서버 시각 (time.kriss.re.kr → pool.ntp.org, AQ_ST_NTP 빌드). 확정. 허브 시각이 이김
//   (24시간 안에 허브 시각을 받았으면 NTP로 안 바꿈. 재시작 뒤 이어 간 허브 출처·오래된 허브 시각은 NTP가 고침)
enum class ClockSource : uint8_t { None, Manual, Hub, Estimated, Cloud, Ntp };
const char* clockSourceKey(ClockSource s);  // "none"·"manual"·"hub"·"estimated"·"cloud"·"ntp"

// 저장된 마지막 시각을 쓸 수 있는지: epochValid이고 빌드 날짜(00:00 UTC) 이후 (그 앞이면 깨진 값)
bool savedEpochUsable(uint32_t saved_epoch, uint32_t build_epoch);
// __DATE__ ("Dec 26 2026") → 그날 00:00 UTC epoch. 못 읽으면 0
uint32_t buildDateEpoch(const char* date);

// 시각을 맞출지 판단 (settimeofday는 부르는 쪽). 허브가 우선:
//   - 허브: shouldSetClock 그대로 (없거나 5초 넘게 어긋날 때만 맞춤). 쓸 만한 허브 시각이 오면 출처 = Hub
//   - 화면 [시각 설정] 저장: epochValid면 항상 맞춤, 출처 = Manual (다음 허브 시각이 다르면 허브로 덮음)
//   - 추정(Estimated) 중이면 허브·화면 시각은 차이와 상관없이 (5초 규칙 없이) 바로 맞춤 → 확정
//   - fromSaved: 부팅 때 시계가 없으면(device 0) 저장값(savedEpochUsable)으로, 출처 = Estimated
//   - resume: 소프트 재시작으로 시계가 살아 있을 때 RTC 메모리에 남긴 출처를 이어 감 (추정이 확정으로 바뀌지 않게)
// 맞춰야 하면 true, before·after에 전·후 epoch (점검 기록 '시각 맞춤' 사건)
class ClockKeeper {
 public:
  bool fromHub(uint32_t device_epoch, uint32_t hub_epoch, uint32_t* before, uint32_t* after);
  bool fromManual(uint32_t device_epoch, uint32_t utc_epoch, uint32_t* before, uint32_t* after);
  // SmartThings 서버 시각 (한 번 규칙·값 검사는 lib/st_port가 먼저 함): 없음·추정이면 바로, 아니면 5초 넘게 어긋날 때만. 출처 = Cloud
  bool fromCloud(uint32_t device_epoch, uint32_t cloud_epoch, uint32_t* before, uint32_t* after);
  // NTP 시각: kNtpHubFreshS 안에 허브 시각을 받았으면 안 바꿈 (허브 > NTP·서버 > 추정).
  // 없음·추정이면 바로, 아니면 5초 넘게 어긋날 때만. 출처 = Ntp
  bool fromNtp(uint32_t device_epoch, uint32_t ntp_epoch, uint32_t* before, uint32_t* after);
  bool fromSaved(uint32_t device_epoch, uint32_t saved_epoch, uint32_t build_epoch, uint32_t* after);
  void resume(ClockSource s) { src_ = s; hub_seen_ = 0; }
  ClockSource source() const { return src_; }
  bool estimated() const { return src_ == ClockSource::Estimated; }

 private:
  ClockSource src_ = ClockSource::None;
  uint32_t hub_seen_ = 0;  // 마지막으로 받은 허브 시각 (0 = 이번 부팅에 없음)
};
constexpr uint32_t kNtpHubFreshS = 86400;

// 마지막 시각 저장 판단 (NVS 쓰기는 부르는 쪽). 시각을 알면(허브·화면·추정) 10분마다, 시각을 맞춘 직후와
// 계획된 재시작 직전은 force. 같은 값이면 안 씀.
// 플래시 마모: NVS 항목 32바이트 × 하루 144번 ≈ 4.6KB/일 ≈ 4KB 페이지 지우기 1.1번/일. nvs 칸 20KB (5페이지, 1장은
// 옮기기용)를 돌려 쓰므로 페이지마다 약 0.3번/일 → 지우기 수명 10만 번이면 약 900년 (다른 설정 쓰기는 드묾)
constexpr uint32_t kClockSaveMs = 600000;
class ClockSaver {
 public:
  bool due(uint32_t epoch, uint32_t now_ms) const;
  void force() { force_ = true; }
  void wrote(uint32_t epoch, uint32_t now_ms) {
    last_epoch_ = epoch;
    last_ms_ = now_ms;
    any_ = true;
    force_ = false;
  }

 private:
  uint32_t last_epoch_ = 0;
  uint32_t last_ms_ = 0;
  bool any_ = false;
  bool force_ = false;
};

// 켬/끔 바뀜 감지 (Wi-Fi 연결·허브 연결 사건). 처음은 끔에서 시작 → 첫 연결도 사건
enum class Edge : int8_t { None = 0, Up = 1, Down = -1 };
class EdgeWatch {
 public:
  Edge update(bool now_on) {
    if (now_on == on_) return Edge::None;
    on_ = now_on;
    return now_on ? Edge::Up : Edge::Down;
  }
  bool on() const { return on_; }

 private:
  bool on_ = false;
};

// --- 허브 연결 끔 (B11) -----------------------------------------------------------------
// 허브 연결 끔이면 거부할 요청: 구독(/api/subscribe)·허브 연결(/api/pair)은 누가 보내든, 그 밖의 API는 구독 주소(hub_host)에서
// 온 것만 (허브 앱에서 오프라인으로 보이게). 다른 주소(대시보드 등)는 그대로. 켬이면 항상 false
bool hubRequestBlocked(bool hub_enabled, const char* hub_host, const char* remote_ip, const char* path);

// --- 이벤트 푸시 ----------------------------------------------------------------------

struct PushEvent {
  char event[20] = "";
  char value[16] = "";
  uint32_t ts = 0;       // 가동 초 (docs/spec/design.md DES-NET-03 예시의 ts)
  uint8_t tries = 0;
  uint32_t next_ms = 0;
};

class PushQueue {
 public:
  static constexpr int kCap = 6;
  static constexpr uint32_t kRetryMs = 5000;

  // 꽉 차면 가장 오래된 것을 버림
  void push(const char* event, const char* value, uint32_t ts, uint32_t now_ms);
  // 지금 보낼 것 (없으면 nullptr)
  const PushEvent* due(uint32_t now_ms) const;
  // due()로 받은 것을 보낸 결과. 실패면 1회만 재시도, 그다음은 버림 (다음 폴링이 보정)
  void result(bool ok, uint32_t now_ms);
  int size() const { return n_; }
  void clear() { n_ = 0; }

 private:
  PushEvent q_[kCap];
  int n_ = 0;
};

// 상태가 오류로 바뀐 센서 (비트 = ui::SensorId). 첫 호출은 기준만 잡고 0
class SensorErrorWatcher {
 public:
  uint8_t update(const ui::SensorState* st);

 private:
  bool started_ = false;
  ui::SensorState last_[ui::kSensorCount] = {};
};

// JSON value용 센서 이름 ("sen68" "scd41" "sht45" "ze07")
const char* sensorKey(int id);
const char* sensorStateKey(ui::SensorState s);  // "ok" "warmup" "error" "missing"

// --- 기타 ---------------------------------------------------------------------------

// 무작위 16바이트 → 16진수 소문자 32자 + '\0'
void makeToken(const uint8_t rnd[16], char out[33]);

// esp_reset_reason() 값 → "poweron" "brownout" "task_wdt" ... (IDF 4.4 esp_reset_reason_t 순서)
const char* resetReasonKey(int reason);
bool isBrownout(int reason);
bool isWatchdog(int reason);

// MAC 끝 2바이트로 "AQMON-1A2B"
void apName(const uint8_t mac[6], char out[12]);
// 장비 ID (DEC-NET-04): 공장 MAC 끝 2바이트 소문자 hex "1a2b". mDNS 호스트·인스턴스 이름은 "aqmon-1a2b"
void deviceId(const uint8_t mac[6], char out[5]);
void deviceHostname(const uint8_t mac[6], char out[11]);

// HTML 특수문자 이스케이프. 결과 길이 (cap 모자라면 잘림)
size_t htmlEscape(const char* in, char* out, size_t cap);

struct ScanEntry {
  const char* ssid;
  int rssi;
  bool open;
};
// 설정 포털 페이지 (공유기 목록 + 직접 입력 + 비밀번호). msg는 위에 보여줄 안내 (nullptr 가능).
// 길이를 돌려줌. 목록이 cap을 넘으면 넘치는 줄부터 빼서 꼬리(SSID 직접 입력·저장 버튼·</form></body></html>)는
// 항상 들어감. 머리와 꼬리도 안 들어가는 작은 cap이면 0과 빈 문자열
size_t buildPortalPage(const ScanEntry* nets, int n, const char* ap, const char* current_ssid, const char* msg,
                       char* out, size_t cap);

// --- 웹 화면 주소 (0.4.1, 사용자 2026-12-26 실시간 웹 화면) ---
// /api/ 밖의 요청을 어디로 보낼지. 설정 모드(AP)에서는 "/"가 설정 페이지 그대로, "/view"만 측정값 화면.
// 평소(집 Wi-Fi·핫스팟)에는 "/"와 "/view" 둘 다 측정값 화면
enum class Page : uint8_t { View, Portal, Save, Redirect, NotFound };
Page pageFor(bool ap_active, bool is_get, bool is_post, const char* path);
// 측정값 화면 응답 머리 (gzip, CSP·nosniff, 캐시 안 함). 길이, cap이 모자라면 0
size_t buildViewHead(size_t body_len, const char* csp, char* out, size_t cap);

// 쉬는 HTTP 연결 놓기 (0.4.1): 브라우저가 미리 열고 요청을 안 보내는 연결이 WebServer를 5초 붙잡는 것을 막음.
// 한 바이트도 안 보낸 채 kIdleConnMs가 지났고, 뒤에 기다리는 연결이 있을 때만 놓음.
// 허브(edge-driver client.lua)는 연결하자마자 머리+본문을 한 번에 보내므로 폴링·구독은 걸리지 않고, 앞의 빈 연결 때문에
// 기다리는 시간만 5초(허브 제한 시간과 같음) → 1초로 줄어듦. 요청이 일부라도 왔으면 놓지 않음
constexpr uint32_t kIdleConnMs = 1000;
inline bool dropIdleConn(uint32_t waited_ms, bool has_data, bool other_waiting) {
  return waited_ms >= kIdleConnMs && !has_data && other_waiting;
}

// --- 제한 시간 송신 (0.3.2) --------------------------------------------------------------
// 메모리가 모자라 lwIP가 송신 버퍼를 못 주면 send()가 EAGAIN을 돌려줌. Arduino WiFiClient::write는 그때
// select 1초 × 최대 10번을 기다려 loop를 막고, 쌓이면 loop 워치독(5초)으로 재부팅됨 (0.3.1 기기).
// → 소켓에 MSG_DONTWAIT로 직접 쓰고 한 응답·푸시 전체에 예산(kBudgetMs)까지만. 넘거나 오류면 그 요청만 포기하고 연결을 닫음.
//   다음 요청(허브 30초 폴링·푸시 재시도)이 다시 시도
class BoundedSend {
 public:
  static constexpr uint32_t kBudgetMs = 800;     // 한 응답·푸시 전체 (loop 워치독 5초보다 충분히 짧게)
  static constexpr uint32_t kWaitSliceMs = 50;   // 쓸 수 없을 때 한 번 기다리는 길이 (select)
  enum class Next : uint8_t {
    Write,          // 바로 다음 조각을 씀
    Wait,           // 쓸 수 있을 때까지 waitMs() 기다린 뒤 다시 씀
    Done,           // 다 보냄
    GiveUpTimeout,  // 예산 다 씀 (EAGAIN이 이어짐)
    GiveUpError     // 소켓 오류 (연결 끊김 등)
  };

  // total = 보낼 바이트 (머리 + 본문). 0이면 바로 Done
  Next begin(size_t total, uint32_t now_ms, uint32_t budget_ms = kBudgetMs);
  // send() 한 번의 결과. res > 0 = 보낸 바이트. res <= 0이면 would_block(EAGAIN·EWOULDBLOCK, 또는 0)인지
  Next onResult(long res, bool would_block, uint32_t now_ms);
  uint32_t waitMs(uint32_t now_ms) const;  // 남은 예산과 kWaitSliceMs 중 작은 것
  size_t sent() const { return sent_; }
  size_t total() const { return total_; }

 private:
  size_t total_ = 0, sent_ = 0;
  uint32_t start_ms_ = 0, budget_ms_ = kBudgetMs;
};

// 송신 통계 (/api/info "net"). 실패 로그는 LogThrottle로 줄임
struct SendStats {
  uint32_t ok = 0;
  uint32_t timeout = 0;  // 예산 초과 (메모리 부족·상대가 안 받음)
  uint32_t error = 0;    // 소켓 오류·연결 실패
  void count(BoundedSend::Next n);
  uint32_t failures() const { return timeout + error; }
};

// 같은 종류 로그를 interval_ms에 한 줄만. 막힌 줄 수는 다음 줄에 붙여 보임
class LogThrottle {
 public:
  explicit LogThrottle(uint32_t interval_ms = 60000) : interval_ms_(interval_ms) {}
  // true면 지금 찍음. *skipped = 지난 줄 뒤로 건너뛴 수 (찍을 때만 의미, 그 뒤 0으로)
  bool allow(uint32_t now_ms, uint32_t* skipped);

 private:
  uint32_t interval_ms_;
  uint32_t last_ms_ = 0;
  bool any_ = false;
  uint32_t skipped_ = 0;
};

// 허브 푸시 요청 머리 "POST /push HTTP/1.1 …" (Connection: close). 안 들어가면 0
size_t buildPushHead(const char* host, uint16_t port, size_t body_len, char* out, size_t cap);
// HTTP 상태 줄 "HTTP/1.1 204 No Content" → 204. 형식이 아니면 -1
int parseHttpStatus(const char* line);

}  // namespace net
