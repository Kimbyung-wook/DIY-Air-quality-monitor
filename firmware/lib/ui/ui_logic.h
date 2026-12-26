// 화면 표시 로직 (하드웨어 무관, native 단위 테스트: test/test_ui)
//
// - 등급: PM2.5·PM10 환경부 기준, CO2 (1000ppm 이하 좋음)
// - 밝기: 설정 % → 백라이트 듀티 (조도 센서 밝기 곡선은 폐기, REQ-HW-91)
// - 화면 켜짐: 터치 입력, 유지 시간, 상시 켜기, 취침 시간대 (DES-UI-06, DEC-UI-25)
// - 허브 연결 판정: 폴링 간격에 맞춘 창 (DES-NET-07, DEC-NET-05)
// - 값 표시 형식: 없는 값(NaN)은 "--"
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ui {

// --- 등급 ------------------------------------------------------------------

enum class Grade : uint8_t { Unknown, Good, Moderate, Bad, VeryBad };

// 환경부 기준은 정수 구간이라 반올림 후 판정: 좋음 0~15, 보통 16~35, 나쁨 36~75, 매우나쁨 76~
Grade gradePm25(float ugm3);
// 좋음 0~30, 보통 31~80, 나쁨 81~150, 매우나쁨 151~
Grade gradePm10(float ugm3);
// 좋음 ~1000, 보통 ~2000 (환기 필요), 나쁨 ~5000, 매우나쁨 5000 초과 (프로젝트 기준)
Grade gradeCo2(float ppm);

const char* gradeLabel(Grade g);     // "좋음" "보통" "나쁨" "매우나쁨" "--"
uint16_t gradeColor565(Grade g);     // TFT RGB565 색

// --- 밝기 ------------------------------------------------------------------

// 밝기(0~1) → LEDC 듀티 (bits 해상도). 0 이하는 0 (완전히 끔).
uint32_t brightnessToDuty(float brightness, uint8_t bits = 10);

// --- 화면 켜짐 -----------------------------------------------------------

struct ScreenPolicy {
  uint32_t timeout_ms = 30000;  // 마지막 입력 후 유지 시간
  bool always_on = false;       // 상시 켜기 (유선 USB 전원). 취침 시간대에는 무시
};

class ScreenPower {
 public:
  explicit ScreenPower(ScreenPolicy p = ScreenPolicy()) : p_(p) {}
  void setPolicy(const ScreenPolicy& p) { p_ = p; }
  const ScreenPolicy& policy() const { return p_; }

  // 터치. 화면이 꺼져 있었으면 켜기만 하고 true (= 입력을 화면 전환에 쓰지 말 것). 취침 중에도 켠다
  bool onUserInput(uint32_t now_ms);

  // 주기적으로 호출. 유지 시간이 지나면 끈다. sleeping = 취침 시간대 (상시 켜기여도 유지 시간 뒤 꺼짐)
  void update(uint32_t now_ms, bool sleeping = false);

  bool isOn() const { return on_; }

 private:
  void wake(uint32_t now_ms);

  ScreenPolicy p_;
  bool on_ = false;
  uint32_t last_activity_ms_ = 0;
};

// --- 취침 모드 (REQ-UI-38·39, DES-UI-06, DEC-UI-25) ---------------------------------------

struct SleepSchedule {
  bool enabled = false;
  uint16_t start_min = 23 * 60;  // 현지 시각 분 (0~1430, 10분 단위)
  uint16_t end_min = 7 * 60;     // start > end면 자정을 넘김. 같으면 빈 구간
  uint8_t brightness_pct = 10;   // 취침 밝기 5~100
};
constexpr int kTzDefaultMin = 540;  // UTC+9

// 지금이 취침 시간대인지. 시각을 모르면(epoch 0) 적용 안 함
bool inSleepWindow(const SleepSchedule& s, uint32_t utc_epoch, int tz_offset_min);
// 현지 시각 "분" (0~1439). epoch 0이면 -1
int localMinuteOfDay(uint32_t utc_epoch, int tz_offset_min);
// 화면 밝기 %: 취침 중이면 취침 밝기
inline int effectiveBrightnessPct(int normal_pct, const SleepSchedule& s, bool sleeping) {
  return sleeping ? s.brightness_pct : normal_pct;
}

// --- 값 표시 형식 ------------------------------------------------------

// v를 소수점 decimals자리로. NaN·무한대는 "--". 버퍼가 작으면 잘라서 끝에 '\0'.
void formatFixed(char* buf, size_t n, float v, int decimals);

// 예열 남은 시간 "예열 2:30" (REQ-SEN-17). 0 이하면 빈 문자열
void formatWarmLeft(char* buf, size_t n, int left_s);

// 가동 시간: "45s", "12m", "3h12m", "2d3h"
void formatUptime(char* buf, size_t n, uint32_t seconds);

// 상태바 시계 "HH:MM:SS" (현지 = UTC + tz_offset_min). 허브 시각을 아직 못 받았으면 "--:--:--" (DEC-NET-02, DEC-UI-28)
void formatClock(char* buf, size_t n, bool synced, uint32_t epoch, int tz_offset_min);
// 메뉴 [시각 설정] 오른쪽: "26.12.26/14:05:09" (사용자 2026-12-26 "YY.MM.DD/HH:MM:SS", 한 자리는 0을 붙임). 시각을 모르면 ""
void formatDateClock(char* buf, size_t n, bool synced, uint32_t epoch, int tz_offset_min);

// 점검 기록 용량 % (0~100, 조금이라도 있으면 1). 한도를 모르면 0
int logUsedPct(uint32_t bytes, uint32_t cap_bytes);

// 분(0~1439) → "HH:MM" (취침 시작·끝 표시). 24시간을 넘으면 돌아감
void formatHhmm(char* buf, size_t n, int minutes);

// 기기 정보 "시각" 줄: "HH:MM (UTC+9)", 30·45분 시간대는 "HH:MM (UTC+5:30)", 음수는 "(UTC-3)".
// 허브 시각을 아직 못 받았으면 "모름 (허브 시각 전)" (DEC-NET-02)
void formatLocalClockTz(char* buf, size_t n, bool synced, uint32_t epoch, int tz_offset_min);

// 기기 정보 "팬 세정" 줄 (REQ-UI-26, DES-SEN-05): 세정 뒤 누적 가동시간 기준 (꺼져 있던 시간은 안 셈)
//   known=false(드라이버 없음) "-", 세정 중 "세정 중 · 7일 주기", 기록 없음 "기록 없음 · 7일 주기",
//   days 0이면 주기 자리에 "자동 끔" (0.4.1),
//   그 밖 "3일 전 · 7일 주기" (하루 안이면 "4시간 전 · 7일 주기"). 버퍼는 kFanCleanTextLen (일수 5자리까지 안 잘림), 화면 폭 150 px 안 (kr12 최악 132 px)
constexpr size_t kFanCleanTextLen = 48;
void formatFanClean(char* buf, size_t n, bool known, bool running, bool ever, uint32_t since_s, int days);

// 상태바 Wi-Fi 아이콘 막대 수: 끊김 -1, 0~3 (−60·−70·−80 dBm 경계, DEC-UI-28)
int wifiBars(bool connected, int rssi_dbm);

// 상태바 Wi-Fi·허브 아이콘 상태 (B11, 0.4.0, 사용자 2026-12-07): 끔 = 회색, 켬인데 연결 안 됨 = 빨간 빗금, 연결 = 색
enum class LinkIcon : uint8_t { Off, Down, Up };
// Wi-Fi: 끔이면 Off (설정 모드 중에도 STA는 꺼져 있음), 설정 모드(AP) 중이면 Off (공유기 연결을 일부러 안 함),
//        켬인데 공유기 연결 안 됨 Down, 연결 Up (세기는 wifiBars)
LinkIcon wifiIconState(bool wifi_enabled, bool connected, bool setup_active);
// 허브: 허브 끔 또는 Wi-Fi 끔이면 Off, 켬인데 허브가 안 가져감(hub_online false) Down, 가져감 Up
LinkIcon hubIconState(bool hub_enabled, bool wifi_enabled, bool hub_online);

// 메뉴 통신 두 줄(Wi-Fi 연결·허브 연결)의 상태 (사용자 2026-12-25 "켜짐/설정필요/연결안됨/연결됨", 색은
// 꺼짐 회색 · 켜짐 파랑 · 설정 필요·연결 안 됨 빨강 · 연결됨 초록). 상태바 아이콘(LinkIcon)은 따로 그대로
enum class LinkStatus : uint8_t {
  Off,           // 꺼짐: 기능을 끔
  On,            // 켜짐: 켜거나 부팅한 직후, 아직 연결을 기다림 (한 번도 연결 안 됐고 대기 시간 안)
  NeedsSetup,    // 설정 필요: Wi-Fi = 저장된 공유기 없음, 허브 = 허브에 등록된 적 없음 (구독 주소 없음)
  Disconnected,  // 연결 안 됨: 설정은 있는데 연결 실패·끊김. 허브는 Wi-Fi 꺼짐도 여기
  Connected,     // 연결됨
};
// "켜짐"으로 기다리는 시간. 넘으면 "연결 안 됨" (평소 재부팅 때 빨강이 잠깐 번쩍이지 않게)
//   Wi-Fi: 첫 시도 + 재시도 한 번 (net::WifiLogic::kRetryMinMs 10초 × 2)
//   허브: 허브 연결 판정 창의 최소값 (HubLink::kMinWindowMs 120초, 아래)
constexpr uint32_t kWifiWaitMs = 20000;
constexpr uint32_t kHubWaitMs = 120000;

// 켠 뒤(또는 부팅 뒤) 아직 연결을 기다리는 중인지. 화면을 그릴 때마다 update (now = millis, 부팅 0부터)
//   처음 update 때 켬이면 부팅 때부터 켠 것으로 봄. 끔 → 켬이 되면 그때부터 다시 셈.
//   한 번 연결됐으면 끊겨도 기다리지 않음 (바로 "연결 안 됨")
class LinkWait {
 public:
  void update(uint32_t now_ms, bool on, bool connected);
  bool waiting(uint32_t now_ms, uint32_t wait_ms) const { return on_ && !ever_ && now_ms - since_ms_ < wait_ms; }

 private:
  bool seen_ = false, on_ = false, ever_ = false;
  uint32_t since_ms_ = 0;
};

// waiting = LinkWait::waiting (켜짐으로 기다리는 중)
LinkStatus wifiLinkStatus(bool wifi_enabled, bool has_ssid, bool connected, bool waiting);
// 허브: 끔 → 꺼짐, 등록 없음 → 설정 필요, Wi-Fi 끔 → 연결 안 됨, 켬 + Wi-Fi + 가져감 → 연결됨 (= hubIconState Up),
//       그 밖엔 기다리는 중이면 켜짐, 아니면 연결 안 됨
LinkStatus hubLinkStatus(bool hub_enabled, bool registered, bool wifi_enabled, bool hub_online, bool waiting);
// 메뉴 줄 오른쪽 (짧게): "꺼짐" · "켜짐" · "설정 필요" · "연결 안 됨" · "연결됨"
const char* linkStatusShort(LinkStatus st);
// Wi-Fi 화면 "상태": "꺼짐" · "켜짐" · "켜짐 / 설정 필요" · "켜짐 / 연결 안 됨" · "켜짐 / 연결됨"
const char* wifiStatusText(LinkStatus st);
// 허브 연결 화면 상태 상자 (앞에 "허브 "): 끔 "꺼짐 · 앱에서 오프라인", 그 밖은 Wi-Fi와 같고
//   Wi-Fi 끔으로 연결 안 됨이면 "켜짐 / Wi-Fi 꺼짐"
const char* hubStatusText(LinkStatus st, bool wifi_enabled);

// 허브가 window_ms 안에 /api/status를 폴링했으면 연결 OK
bool hubOnline(uint32_t now_ms, bool ever_polled, uint32_t last_poll_ms, uint32_t window_ms = 120000);

// 허브 연결 판정 (DES-NET-07, DEC-NET-05): 창 = max(최근 폴링 간격 × 2, 120초)
// 폴링 주기를 5분으로 늘려도 '끊김'으로 깜빡이지 않게
class HubLink {
 public:
  static constexpr uint32_t kMinWindowMs = 120000;
  void onPoll(uint32_t now_ms);
  bool online(uint32_t now_ms) const { return hubOnline(now_ms, polled_, last_ms_, windowMs()); }
  uint32_t windowMs() const;
  bool everPolled() const { return polled_; }
  uint32_t lastPollMs() const { return last_ms_; }

 private:
  bool polled_ = false;
  uint32_t last_ms_ = 0;
  uint32_t interval_ms_ = 0;  // 마지막 두 폴링 사이
};

// OTA 안내 상자 (B10, 0.3.4): 진행 %를 10% 단위 0~10으로 (범위 밖은 자름). 단위가 바뀔 때만 다시 그림
inline int otaDecile(int percent) { return percent <= 0 ? 0 : percent >= 100 ? 10 : percent / 10; }
// OTA 실패 이유 (ArduinoOTA ota_error_t 순서 0~4). 그 밖 번호는 "알 수 없음"
inline const char* otaErrorName(int err) {
  static const char* const kNames[] = {"인증", "시작", "연결", "수신", "마무리"};
  return (err >= 0 && err < 5) ? kNames[err] : "알 수 없음";
}

}  // namespace ui
