// 원격 제어 임시 상태(remote::Hold 비트) → 원격 제어 화면 줄 (ui::RemoteView). native 시험: test/test_bridge
#pragma once

#include "remote.h"
#include "remote_view.h"

namespace bridge {

// screen_on: kScreen 상태가 켬인지 끔인지
inline const char* remoteHoldLabel(remote::Hold h, bool screen_on) {
  switch (h) {
    case remote::kSen68Stop: return "SEN68 멈춤";
    case remote::kScd41Stop: return "SCD41 멈춤";
    case remote::kSht45Stop: return "SHT45 멈춤";
    case remote::kScreen: return screen_on ? "화면 켬" : "화면 끔";
    case remote::kBrightness: return "밝기 바꿈";
    case remote::kWifiQuiet: return "Wi-Fi 멈춤";
    default: return "?";
  }
}

// left_s[i] = Hold i의 남은 초
inline ui::RemoteView remoteViewOf(uint8_t mask, const uint32_t left_s[remote::kHoldCount], bool screen_on) {
  static_assert(remote::kHoldCount <= ui::kRemoteItems, "원격 제어 화면 줄 수");
  ui::RemoteView v;
  for (int i = 0; i < remote::kHoldCount; ++i) {
    const remote::Hold h = static_cast<remote::Hold>(i);
    if (!(mask & remote::holdBit(h))) continue;
    v.item[v.n].name = remoteHoldLabel(h, screen_on);
    v.item[v.n].left_s = static_cast<int>(left_s[i]);
    ++v.n;
  }
  return v;
}

}  // namespace bridge
