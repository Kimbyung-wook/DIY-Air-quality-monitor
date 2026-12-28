// SmartThings 연결 방식 판단 (순수 로직, native 시험 test/test_st_mode). loop가 tick()을 매번 부름
//   허브: 지금과 같음, 직결 시작 안 함
//   직결: 허브 길 끔 (cfg::hubActive), 등록 값·Wi-Fi·확정 시각이 갖춰지면 시작
//   자동: 허브 우선. Wi-Fi가 이어진 채 허브 폴링이 kAutoQuietMs(10분) 없으면 직결 시작. 허브 API는 계속 받음.
//         직결 중 허브 폴링이 kAutoBackMs(5분) 이어지면 허브로 돌아가고 직결은 보내기만 멈춤 (SDK에 연결만 끊는 함수 없음,
//         실제 끊김은 다음 재부팅. 자동 재부팅은 안 함: VOC 학습·기록 보호)
//   시작 실패·메모리 부족은 간격을 늘리며 다시 (kRetryFirstMs → ×2 → kRetryMaxMs)
#pragma once

#include <stdint.h>

#include "st_mode.h"

namespace st_mode {

constexpr uint32_t kAutoQuietMs = 10u * 60 * 1000;     // 자동: 이만큼 허브 폴링이 없으면 직결
constexpr uint32_t kAutoBackMs = 5u * 60 * 1000;       // 자동: 허브 폴링이 이만큼 이어지면 허브로
constexpr uint32_t kPollGapMs = 6u * 60 * 1000;        // 폴링 사이가 이보다 길면 '이어짐' 끊김 (폴링 5분 주기까지 이어짐으로 봄)
constexpr uint32_t kRetryFirstMs = 30u * 1000;
constexpr uint32_t kRetryMaxMs = 30u * 60 * 1000;
// 직결 시작 전 8비트 힙 (실측 전 추정: TLS 입출력 16.7KB ×2 + SDK 태스크 5KB ×2 + 핸드셰이크 ~10KB, 2026-12-28 st24-port 조사)
constexpr uint32_t kMinHeapFree = 60u * 1024;
constexpr uint32_t kMinHeapBlock = 20u * 1024;  // TLS 버퍼 한 개(약 16.7KB)가 한 덩어리로 들어가야 함
inline bool heapEnough(uint32_t free_bytes, uint32_t largest_block) {
  return free_bytes >= kMinHeapFree && largest_block >= kMinHeapBlock;
}

// SDK 쪽 실행 상태 (src/st가 알려 줌)
enum class Run : uint8_t { NotStarted, Connecting, Connected, Disconnected, Deleted, Failed };

// 시작 시도 결과
enum class StartResult : uint8_t { Ok, NoMemory, NoCred, Fail };

struct Inputs {
  uint8_t mode = 0;          // 설정 ui.st_mode
  bool sdk_built = false;    // 직결 기능이 있는 펌웨어
  bool wifi_up = false;      // 공유기 연결됨 (무선 켬, wifi_quiet 아님, 설정 모드 아님)
  Time time = Time::Unknown;   // 우리 시계 (시작 조건 아님: 서버가 시각을 줌, exp/st-server-time)
  bool time_from_server = false;
  TimeFrom time_from = TimeFrom::None;
  bool time_error = false;     // lib/st_port: 같은 접속 시도에서 서버 시각을 또 받으려 함 → '오류', SDK 재시도 간격을 따름
  bool cred_ok = false;      // 등록 값 다 있음
  bool direct_enabled = true;  // 설정 ui.st_direct_enabled (끔 = 시작 안 함·보내기 멈춤, 자동은 허브만)
  bool ota_pending = false;    // 새 펌웨어 확인 전 (app::otaPending): 시작 안 함
  bool hub_ever_polled = false;  // ui::HubLink
  uint32_t hub_last_poll_ms = 0;
  bool hub_online = false;       // ui::HubLink::online (허브 길이 켜져 있을 때만 의미)
  Run run = Run::NotStarted;
};

struct Action {
  bool start = false;  // 지금 시작 시도 (부르는 쪽이 힙 검사 → onStartResult)
  bool send = false;   // 직결로 값을 보내도 됨 (false면 보내기 멈춤)
};

class Selector {
 public:
  Action tick(uint32_t now_ms, const Inputs& in);
  void onStartResult(uint32_t now_ms, StartResult r);
  const Status& status() const { return st_; }
  bool autoEngaged() const { return engaged_; }  // 자동에서 직결 쪽인지 (시험·로그)
  // 직결을 쓰는 중: 직결 기능·직결 켬이고 방식이 직결이거나 자동에서 직결 쪽 (NTP는 이때만, exp/st-ntp)
  bool directWanted() const { return want_; }

 private:
  void trackHub(uint32_t now_ms, const Inputs& in);
  bool retryWaiting(uint32_t now_ms) const;

  Status st_;
  // 자동 판단
  bool engaged_ = false;
  bool want_ = false;
  bool wifi_was_up_ = false;
  uint32_t wifi_up_ms_ = 0;
  bool seen_poll_ = false;      // 이 Selector가 본 폴링 (Wi-Fi 이어진 뒤)
  uint32_t last_poll_ms_ = 0;
  bool streak_ = false;
  uint32_t streak_start_ms_ = 0;
  // 시작 재시도
  bool retry_ = false;
  uint32_t retry_at_ms_ = 0;
  uint32_t retry_gap_ms_ = 0;
  Direct retry_reason_ = Direct::Error;
};

}  // namespace st_mode
