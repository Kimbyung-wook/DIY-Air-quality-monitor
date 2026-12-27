// 원격 제어 (개발자 메뉴 › 기타, 사용자 2026-12-27 "'원격 제어' (허용/금지) 메뉴를 만들어서 … 런타임에서 막는 기능").
// 화면이 보여 줄 진행 중인 동작 (main이 채움, 규칙·시간은 로직 쪽). 하드웨어 무관, native 시험: test/test_menu
#pragma once

#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace ui {

constexpr int kRemoteItems = 6;  // 줄 수 = 임시 상태 종류 (lib/bridge/remote_view_bridge.h에서 확인)
struct RemoteItem {
  const char* name = "";  // 고정 문구
  int left_s = 0;         // 남은 초 (올림)
};
struct RemoteView {
  int n = 0;  // 진행 중인 동작 수 (0 = 없음)
  RemoteItem item[kRemoteItems];
};

inline bool sameRemote(const RemoteView& a, const RemoteView& b) {
  if (a.n != b.n) return false;
  for (int i = 0; i < a.n; ++i)
    if (a.item[i].left_s != b.item[i].left_s || strcmp(a.item[i].name, b.item[i].name) != 0) return false;
  return true;
}

// 안내 (화면 폭 안에 들어가는지는 test_menu)
constexpr const char* kRemoteNote[] = {"토큰을 아는 기기가 센서와", "화면을 잠시 멈추거나", "켤 수 있습니다", "CO2 보정·초기화는", "원격으로 못 합니다"};

// 메뉴 줄 오른쪽 글자
inline const char* remoteStateLabel(bool allowed, const RemoteView& v) {
  return v.n > 0 ? "제어 중" : (allowed ? "허용" : "금지");
}

// 남은 시간: 60초부터 "2분 5초", 아래면 "45초"
inline void formatRemoteLeft(char* buf, size_t n, int s) {
  if (s < 0) s = 0;
  if (s >= 60 && s % 60 == 0) snprintf(buf, n, "%d분", s / 60);
  else if (s >= 60) snprintf(buf, n, "%d분 %d초", s / 60, s % 60);
  else snprintf(buf, n, "%d초", s);
}

}  // namespace ui
