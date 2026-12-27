// 보정 전 센서·전압 값 (0.4.2 사용자 2026-12-27, 메뉴 '센서 값 → 보정 값' 표시용).
// main collect()가 스냅샷을 만들 때마다 채움 (bridge::applyOffsets). 화면·API·경고는 보정 값(ui::Snapshot)을 씀
#pragma once

#include "offset_bridge.h"

namespace app {

// 마지막 collect() 때의 보정 전 값 (NAN = 없음). 예열·센서 값 무시는 반영 안 됨: 스냅샷 값이 NAN이면 같이 숨길 것
const bridge::Uncorrected& uncorrected();

}  // namespace app
