// 네트워크 어댑터: Wi-Fi STA·설정 모드 AP(포털), mDNS _aqmon._tcp, HTTP API, 이벤트 푸시, 허브 시각 맞춤, OTA.
// 판단은 lib/net_logic (WifiLogic, PushQueue), API 처리는 lib/api (Service). 여기서는 Arduino 라이브러리만 부른다.
#pragma once

#include <stdint.h>

#include "api.h"
#include "config.h"
#include "net_logic.h"

namespace netio {

// 설정의 주인(main.cpp → app::NetHost). 네트워크 쪽은 설정을 읽기만 하고, 바꾸는 길은 아래 둘뿐
class Host {
 public:
  virtual ~Host() {}
  virtual const cfg::Config& config() = 0;
  // 설정 모드 포털 저장: Wi-Fi 이름·비밀번호를 바꾸고 바로 NVS에 저장 (곧 재시작)
  virtual void setWifiCredentials(const char* ssid, const char* pass) = 0;
  // API 토큰이 없으면 만든다 (최초 설정). 있으면 유지 (REQ-SEC-03). 만들었으면 true
  virtual bool ensureToken() = 0;
};

struct Status {
  bool connected = false;
  int rssi = 0;
  char ip[16] = "--";
  char ssid[33] = "";
  char mac[18] = "--";            // STA MAC 대문자 "48:AF:F3:6F:F9:D0" (Wi-Fi 화면)
  bool ap_active = false;
  char ap_name[12] = "";
  char ap_pass[9] = "";           // 설정 모드 AP 비밀번호 (DEC-SEC-01, 저장 안 함)
  bool ap_secret_visible = false; // 비밀번호·QR 표시 중
  int ap_secret_seconds = 0;
  int ap_seconds_left = -1;
  bool time_synced = false;      // 확정 시각 (허브·화면). 추정이면 false
  bool time_estimated = false;   // 저장된 마지막 시각으로 시작한 추정 (꺼져 있던 시간만큼 늦음)
  uint32_t epoch = 0;            // 추정이어도 채움
  net::ClockSource clock_source = net::ClockSource::None;  // 화면 [시각 설정] 안내
  // 허브 연결 창 (REQ-SEC-11·12, DEC-SEC-06): 남은 초 (닫혀 있으면 0), 방금 토큰을 건넴 (30초)
  int pair_seconds_left = 0;
  bool pair_done = false;
};

void begin(Host* host, api::Backend* backend, const char* fw_version);
void loop(uint32_t now_ms);

void requestSetup(uint32_t now_ms);
void stopSetup();
void showSecret(uint32_t now_ms);  // 설정 모드 화면 탭 → 비밀번호·QR 다시 1분
void reconnect(uint32_t now_ms);  // Wi-Fi 끔(B11)이면 아무것도 안 함
// 원격 제어 wifi_quiet (0.4.2, 전원 시험): 무선을 잠깐 완전히 끔 (mDNS·OTA·STA 멈춤, 설정은 그대로) → false로 다시 켜고 연결.
// 켤 수 없으면 false (Wi-Fi 끔 설정·설정 모드 AP 중). 끈 동안 loop는 재시작 대기만 (푸시는 쌓아 둠)
bool canRadioQuiet();
bool setRadioQuiet(bool on);
bool radioQuiet();
// Wi-Fi 켬·끔·허브 연결 켬·끔 (B11)은 config().ui.wifi_enabled·hub_enabled를 loop가 보고 따라감 (따로 부를 것 없음).
// Wi-Fi 끔: 무선 끔, 재연결 없음, mDNS·OTA 멈춤. 설정 모드는 열 수 있음 (그동안만 AP).
// 허브 연결 끔: push 안 함 (대기 중인 것도 버림), 허브 요청은 API가 503 hub_disabled (net::hubRequestBlocked)
void tokenChanged();  // OTA 비밀번호 갱신

// OTA 진행 알림 (B10, 0.3.4): OTA 동안 loop가 ArduinoOTA.handle() 안에서 막히므로 화면은 이 콜백 안에서 바로 그려야 함.
// net은 화면을 모름 → main.cpp가 screen::drawOtaBox에 이어 줌.
// Progress는 ArduinoOTA가 부를 때마다 (수 KB마다) 그대로 넘김, 10% 거르기는 받는 쪽.
// Failed는 Update.begin 실패(시작 전, Start 없이)·연결·수신·끝 오류. error = ota_error_t 값.
// 인증 실패(틀린 토큰)는 알리지 않음 (LAN의 다른 기기가 두드려도 화면이 깜빡이지 않게, 로그·횟수만)
enum class OtaEvent : uint8_t { Start, Progress, Done, Failed };
using OtaListener = void (*)(OtaEvent ev, int percent, int error);
void setOtaListener(OtaListener fn);  // nullptr = 알림 없음

// 허브 연결 창 (REQ-SEC-11·12, DEC-SEC-06, DES-SEC-05): [허브 연결] 2초 → 2분 열기.
// 토큰 화면을 떠나거나 토큰을 재생성하면 닫음 (main.cpp)
void openPairing(uint32_t now_ms);
void closePairing();

// 허브에 이벤트 (등록된 주소가 있을 때만)
void push(const char* event, const char* value, uint32_t ts_s, uint32_t now_ms);

const Status& status();
// HTTP 응답·허브 푸시 송신 통계 (0.3.2, /api/info "net")
const net::SendStats& httpStats();
const net::SendStats& pushStats();
uint32_t epochNow();  // 허브가 시각을 주기 전이면 0 (DEC-NET-02). 추정 시각이어도 그 값
uint32_t epochConfirmed();  // 추정이면 0 (그래프 기록: 추정 시각으로 빈 칸을 세지 않게)
// 허브 시각 (UTC epoch). 장치 시각이 없거나 5초 넘게 어긋날 때만 맞춤. 맞췄으면 true
bool setClockFromHub(uint32_t hub_epoch);
// 화면 [시각 설정] 저장 (UTC epoch). epochValid면 settimeofday → 내부 타이머로 이어 감. 맞췄으면 true.
// 다음 허브 시각이 5초 넘게 다르면 허브로 덮음 (허브 우선, DEC-NET-02). 인터넷 NTP 안 씀
bool setClockManual(uint32_t utc_epoch);
// SmartThings 서버 시각 (exp/st-server-time, 직결 접속이 expired.jwt로 거절될 때 한 번). 맞췄으면 true
bool setClockFromCloud(uint32_t cloud_epoch);
// NTP 시각 (exp/st-ntp, 직결을 쓰는 동안만 app/st_ntp가 부름). 허브 출처면 안 바꿈. 맞췄으면 true
bool setClockFromNtp(uint32_t ntp_epoch);
net::ClockSource clockSource();
// 부팅 때 한 번 (setClockListener 뒤): 시계가 없으면(전원 껐다 켬) 저장된 마지막 시각으로 추정 시작 → true.
// 시계가 살아 있으면(소프트 재시작) RTC 메모리의 출처를 이어 감. 저장값이 빌드 날짜 앞이면 안 씀
bool restoreClock(uint32_t saved_epoch, uint32_t build_epoch);
using RestartHook = void (*)();
void setBeforeRestart(RestartHook fn);  // 포털 저장 뒤 재시작 직전 (마지막 시각 저장)
// 시각을 맞출 때마다 (점검 기록 '시각 맞춤' 사건: 전·후 epoch, 출처). nullptr = 알림 없음
using ClockListener = void (*)(uint32_t before, uint32_t after, net::ClockSource src);
void setClockListener(ClockListener fn);
const char* deviceId();   // "1a2b" (DEC-NET-04)
const char* hostname();   // "aqmon-1a2b"

}  // namespace netio
