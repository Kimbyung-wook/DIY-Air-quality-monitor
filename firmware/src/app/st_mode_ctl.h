// SmartThings 연결 방식: loop 쪽 (main.cpp만 부름). 화면은 st_mode_glue.h의 stStatus()만
//   stModePoll(): loop마다. 설정·Wi-Fi·시각·허브 폴링을 보고 lib/st_mode Selector로 직결 시작·보내기 켬·끔을 정함
//   SDK 없는 빌드: 상태만 채움 (직결 '기능 없음', 허브 길은 cfg::hubActive가 늘 켬)
#pragma once

#include <stdint.h>

#include "config.h"
#include "st_mode.h"
#include "ui_logic.h"  // ui::HubLink

namespace app {

void stSetStatus(const st_mode::Status& s);
void stModePoll(uint32_t now_ms, const cfg::Config& c, const ui::HubLink& hub);

}  // namespace app
