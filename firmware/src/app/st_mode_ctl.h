// SmartThings 연결 방식: loop 쪽 (main.cpp만 부름). 화면은 st_mode_glue.h의 stStatus()만
#pragma once

#include <stdint.h>

#include "st_mode.h"

namespace app {

void stSetStatus(const st_mode::Status& s);

}  // namespace app
