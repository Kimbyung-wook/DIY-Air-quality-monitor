// 점검 기록(lib/evlog) 어댑터: 파일 = LittleFS (/ev0.bin, /ev1.bin), 켬 상태·마지막 동작 시각 = NVS "aqevlog"
// LittleFS 마운트는 storage::historyBegin()이 함 (그 뒤에 Logger::begin)
#pragma once

#include "evlog.h"

namespace storage {

evlog::FileIo* evlogIo();
evlog::StateStore* evlogStore();
bool fsMounted();  // historyBegin 결과

}  // namespace storage
