// SmartThings 연결 방식 상태 (화면이 읽음). 모든 빌드에 있음: SDK 없는 빌드는 고른 방식과 무관하게 허브 길, 직결 '기능 없음'
#pragma once

#include "st_mode.h"
#include "st_select.h"  // st_mode::Run

namespace app {

// loop가 매번 갱신한 값 (같은 loop 태스크에서 읽을 것)
const st_mode::Status& stStatus();
// 직결 SDK 실행 상태 (점검 기록용). SDK 없는 빌드는 늘 NotStarted
st_mode::Run stRun();

}  // namespace app
