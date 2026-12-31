// 스마트싱스 연결 방식의 화면 판정·문구 (사용자 2026-12-28 "자동이면 허브 연결을 기본으로 하고, 직결은 차순위로 …").
// 상태는 로직 쪽 st_mode::Status 한 벌 (lib/st_mode/st_mode.h)을 그대로 씀. 하드웨어 무관, native 시험: test/test_menu
// SDK 없는 빌드는 Menu::setStDirect(false, …) → 늘 허브 방식, 메뉴도 예전 그대로
#pragma once

#include <stdint.h>
#include <stdio.h>

#include "settings_model.h"  // kStMode…
#include "st_mode.h"
#include "ui_logic.h"

namespace ui {

using StDirect = st_mode::Direct;
using StPath = st_mode::Path;

// 화면이 보는 직결 상태 = 로직 상태 + 직결 [켬/끔] (Settings::st_direct_enabled, 사용자 2026-12-28). Menu::stDirect()가 만듦
struct StView : st_mode::Status {
  bool enabled = true;
  bool lingering = false;  // 연결된 채 껐음: 보내기만 멈추고 서버 연결은 재부팅까지 남음 (SDK에 연결만 끊는 함수가 없음)
  StView(const st_mode::Status& s, bool on = true, bool linger = false) : st_mode::Status(s), enabled(on), lingering(linger) {}
};

constexpr const char* kStModeNote[kStModeCount] = {"허브 먼저, 없으면 직결", "허브로만 보냄", "삼성 서버로 직접 보냄"};

// 자동에서 허브 차례라 직결이 쉬는 중 (고장이 아님)
inline bool stStandby(const StView& s) {
  return s.enabled && s.mode == kStModeAuto && (s.direct == StDirect::Off || s.direct == StDirect::Paused);
}
// 자동의 Off = 등록 값은 있고 쉬는 중 (없으면 로직이 NeedCred를 줌)
inline const char* stDirectText(const StView& s) {
  if (!s.enabled || s.direct == StDirect::Disabled) return "꺼짐";
  if (s.direct == StDirect::OtaPending) return "확인 중";  // directLabel은 메뉴 줄에 넘침
  return s.mode == kStModeAuto && s.direct == StDirect::Off ? "준비됨" : st_mode::directLabel(s.direct);
}
// 자동에서 허브로 잘 보내는 중: 직결에 모자란 것이 있어도 당장 문제는 아님 → 빨강 대신 회색
inline bool stHubCarries(const StView& s) { return s.mode == kStModeAuto && s.path == StPath::Hub; }
// 색은 허브·Wi-Fi와 같은 규칙 (screen::linkColor): 연결됨 초록, 연결 중 파랑, 쉬는 중·꺼짐 회색, 나머지 빨강 (stHubCarries면 등록 필요도 회색)
inline LinkStatus stDirectStatus(const StView& s) {
  if (!s.enabled) return LinkStatus::Off;
  switch (s.direct) {
    case StDirect::Connected: return LinkStatus::Connected;
    case StDirect::OtaPending:
    case StDirect::Connecting: return LinkStatus::On;
    case StDirect::Off:
    case StDirect::NoSdk:
    case StDirect::Disabled:
    case StDirect::Paused: return LinkStatus::Off;
    case StDirect::NeedCred: return stHubCarries(s) ? LinkStatus::Off : LinkStatus::NeedsSetup;
    default: return LinkStatus::Disconnected;
  }
}

// 자동일 때 메뉴 줄: 연결됐으면 쓰는 길, 아니면 두 길 가운데 나은 쪽
struct StAutoText {
  const char* text;
  LinkStatus color;
};
inline StAutoText stAutoText(LinkStatus hub, const StView& s) {
  const LinkStatus direct = stDirectStatus(s);
  if (s.enabled && s.path == StPath::Direct) return {"직결 연결됨", LinkStatus::Connected};
  if (hub == LinkStatus::Connected) return {"허브 연결됨", LinkStatus::Connected};
  if (hub == LinkStatus::On || direct == LinkStatus::On) return {"켜짐", LinkStatus::On};
  if (hub == LinkStatus::Disconnected || direct == LinkStatus::Disconnected) return {"연결 안 됨", LinkStatus::Disconnected};
  if (hub == LinkStatus::Off && direct == LinkStatus::Off) return {stDirectText(s), LinkStatus::Off};  // 허브 끔: 직결이 쉬거나 꺼짐
  return {"설정 필요", LinkStatus::NeedsSetup};
}

// 시각 (사용자 2026-12-28 "직결일 때는 삼성 서버에서 시각 받도록"): 확정이 아니어도 직결은 시작하고, 접속 때 서버가 틀렸다고 하면
// 한 번 받아 확정 → 회색. 거절 없이 연결되면 추정 그대로. 오류일 때만 손으로 맞춰 볼 만함 → [시각 설정]
inline bool stTimeRejected(const StView& s) { return s.enabled && s.direct == StDirect::Error && s.time_error; }
inline const char* stTimeText(bool synced, bool estimated, const StView& s) {
  if (stTimeRejected(s)) return "서버와 다름";
  if (synced) return "맞음";
  if (!s.enabled || s.direct == StDirect::Connected) return estimated ? "추정" : "모름";
  return estimated ? "추정 (연결되면 맞춤)" : "모름 (연결되면 맞춤)";
}
// 서버가 시각으로 거절(time_error)했으면 손으로 맞춘 시각을 SDK가 다음 재접속에 씀. 다시 시도하지 않는 오류(삭제 등)는 재부팅만 도움
inline bool stClockMayHelp(const StView& s, bool synced) {
  return s.enabled && (stTimeRejected(s) || (s.direct == StDirect::Error && !synced && s.retry_in_s > 0));
}

// 직결 상태 화면의 할 일 두 줄. 다시 시도할 때까지 초를 알면 둘째 줄은 stRetryText
struct StTodo {
  const char* line[2];
};
inline StTodo stTodo(const StView& s) {
  if (!s.enabled) {
    if (s.lingering) return {{"보내기는 바로 멈췄습니다", "서버 연결은 재부팅 뒤 끊깁니다"}};
    return {{"직결이 꺼져 있습니다", s.mode == kStModeAuto ? "허브로만 보냅니다" : "스마트싱스로 보내지 않습니다"}};
  }
  if (stStandby(s)) {
    if (s.path == StPath::Hub) return {{"지금은 허브로 보내고 있습니다", "허브가 끊기면 직결로 바꿉니다"}};
    return {{"허브를 먼저 기다립니다", "계속 없으면 직결로 바꿉니다"}};
  }
  switch (s.direct) {
    case StDirect::NeedCred: return {{"PC에 USB로 연결해", "이 기기를 등록하세요"}};
    case StDirect::NoWifi: return {{"Wi-Fi가 연결되지 않았습니다", "메뉴의 Wi-Fi 연결을 확인하세요"}};
    case StDirect::NoMemory: return {{"메모리가 적어 시작하지 못함", "자동으로 다시 시도합니다"}};
    case StDirect::OtaPending: return {{"새 펌웨어를 확인하고 있습니다", "확인되면 연결을 시작합니다"}};
    case StDirect::Connecting: return {{"삼성 서버에 연결하고 있습니다", "잠시 기다려 주세요"}};
    case StDirect::Connected: return {{"할 일이 없습니다", "허브 없이 값을 보내고 있습니다"}};
    case StDirect::Error:  // 남은 초 0 = 앱에서 삭제·시작 실패: 다시 시도 안 함 (st_select.cpp). time_error는 SDK가 스스로 다시 접속
      if (s.time_error) return {{"서버가 시각이 틀렸다고 합니다", "시각을 맞추면 다시 연결합니다"}};
      return {{"삼성 서버에 연결하지 못했습니다", s.retry_in_s ? "자동으로 다시 시도합니다" : "기기를 재부팅해 보세요"}};
    default: return {{"직결을 쓰지 않고 있습니다", ""}};
  }
}
inline bool stRetryText(char* buf, size_t n, const StView& s) {
  if (!s.enabled || s.retry_in_s == 0 || (s.direct != StDirect::Error && s.direct != StDirect::NoMemory)) return false;
  if (s.retry_in_s >= 60) snprintf(buf, n, "%lu분 뒤 다시 시도합니다", static_cast<unsigned long>((s.retry_in_s + 59) / 60));
  else snprintf(buf, n, "%lu초 뒤 다시 시도합니다", static_cast<unsigned long>(s.retry_in_s));
  return true;
}

}  // namespace ui
