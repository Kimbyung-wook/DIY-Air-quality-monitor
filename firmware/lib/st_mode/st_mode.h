// SmartThings 연결 방식 고르기 (사용자 2026-12-28 "스싱 연결은 자동이면 허브 연결을 기본으로 하고, 직결은 차순위로 하자.
// 그리고 둘 중 하나를 고를 수 있도록 해줘"). 하드웨어 무관, native 시험: test/test_st_mode
//   설정 ui.st_mode (lib/ui/settings_model.h kStModeAuto·Hub·Direct), 허브 길 켬 여부는 cfg::hubActive
//   화면은 Status 한 벌만 읽음 (app::stStatus())
#pragma once

#include <stdint.h>

namespace st_mode {

// 지금 쓰는 길
enum class Path : uint8_t {
  None,    // 둘 다 안 됨 (Wi-Fi 없음, 허브 폴링 없음·직결 안 됨)
  Hub,     // 허브가 폴링 중 (지금과 같은 길)
  Direct,  // SmartThings 서버로 직접 보내는 중
};

// 직결 상태 (화면 문구는 directLabel)
enum class Direct : uint8_t {
  Off,         // 꺼짐: 허브만 고름, 또는 자동에서 허브가 잘 되어 시작 안 함
  NoSdk,       // 이 펌웨어엔 직결 기능 없음 (SDK 없는 빌드)
  NeedCred,    // 등록 필요: 등록 값 없음·빠짐 (PC 도구로 등록 → 시리얼 st set)
  NoWifi,      // Wi-Fi 없음 (무선 끔·연결 전·설정 모드·wifi_quiet)
  NoMemory,    // 메모리 부족: 8비트 힙이 모자라 시작 안 함 (기준 kMinHeap*, 실측 전)
  Connecting,  // 연결 중 (시작함, 서버 접속 기다림)
  Connected,   // 연결됨 (보내는 중)
  Paused,      // 연결됐지만 보내기 멈춤 (자동에서 허브로 돌아감. 실제 끊김은 다음 재부팅)
  Error,       // 오류: 시작 실패·앱에서 기기 삭제 등 (간격을 늘리며 다시 시도)
  Disabled,    // 직결 끔 (설정 ui.st_direct_enabled = false): 시작 안 함·보내기 멈춤
  OtaPending,  // 새 펌웨어 확인 전 (OTA 자동 복구): 확인될 때까지 시작 안 함
};
constexpr int kDirectCount = 11;  // NeedTime은 DEC-NET-17에서 지움 (시각이 없어도 접속, 값은 저장·전송 안 함)

// 우리 시계 상태 (화면용)
enum class Time : uint8_t {
  Unknown,    // 모름
  Estimated,  // 추정 (저장해 둔 마지막 시각으로 시작)
  Confirmed,  // 확정 (허브·화면·SmartThings 서버·NTP)
};
// 지금 시각을 어디서 받았나 (화면용, net::ClockSource를 줄인 것)
enum class TimeFrom : uint8_t { None, Hub, Manual, Saved, Server, Ntp };
inline const char* timeFromLabel(TimeFrom f) {
  switch (f) {
    case TimeFrom::Hub: return "허브";
    case TimeFrom::Manual: return "화면";
    case TimeFrom::Saved: return "저장값";
    case TimeFrom::Server: return "서버";
    case TimeFrom::Ntp: return "NTP";
    default: return "없음";
  }
}
inline const char* timeLabel(Time t) {
  switch (t) {
    case Time::Confirmed: return "확정";
    case Time::Estimated: return "추정";
    default: return "모름";
  }
}

struct Status {
  uint8_t mode = 0;           // 고른 방식 (ui::kStModeAuto·Hub·Direct)
  Path path = Path::None;     // 지금 쓰는 길
  Direct direct = Direct::Off;
  uint32_t retry_in_s = 0;    // Error·NoMemory: 다음 시도까지 초 (0 = 없음)
  Time time = Time::Unknown;  // 우리 시계
  bool time_from_server = false;  // 지금 시각이 SmartThings 서버에서 받은 것 (출처 Cloud, 허브가 오면 false)
  TimeFrom time_from = TimeFrom::None;  // 출처 (DEC-NET-17: NTP 구별)
  bool time_error = false;    // 같은 접속 시도에서 서버가 또 시각 문제로 거절 (다시 맞추지 않음 → direct = Error)
};

// 화면 문구 (짧게, 한글)
inline const char* modeLabel(uint8_t mode) {
  switch (mode) {
    case 1: return "허브";
    case 2: return "직결";
    default: return "자동";
  }
}
inline const char* pathLabel(Path p) {
  switch (p) {
    case Path::Hub: return "허브";
    case Path::Direct: return "직결";
    default: return "없음";
  }
}
inline const char* directLabel(Direct d) {
  switch (d) {
    case Direct::NoSdk: return "기능 없음";
    case Direct::NeedCred: return "등록 필요";
    case Direct::NoWifi: return "Wi-Fi 없음";
    case Direct::NoMemory: return "메모리 적음";  // "부족"의 "족"은 글꼴에 없음
    case Direct::Connecting: return "연결 중";
    case Direct::Connected: return "연결됨";
    case Direct::Paused: return "멈춤";
    case Direct::Error: return "오류";
    case Direct::Disabled: return "직결 끔";
    case Direct::OtaPending: return "업데이트 확인 중";
    default: return "꺼짐";
  }
}
// 로그·API용 영문 키
inline const char* directKey(Direct d) {
  static const char* const k[kDirectCount] = {"off",       "no_sdk",     "need_cred", "no_wifi",  "no_memory",
                                              "connecting", "connected", "paused",    "error",     "disabled", "ota_pending"};
  const int i = static_cast<int>(d);
  return i >= 0 && i < kDirectCount ? k[i] : "off";
}

}  // namespace st_mode
