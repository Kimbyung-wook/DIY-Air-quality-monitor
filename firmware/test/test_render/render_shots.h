// 그림 저장 시험의 화면별 묶음. 부르는 순서 = 모음 그림(all.png)의 순서
#pragma once

#include "render_test_util.h"

const States kNormal{{Beat::Idle, Beat::Idle, Beat::Flash, Beat::Idle}};
const States kNow{{Beat::Flash, Beat::Missing, Beat::Idle, Beat::Idle}};  // SCD41만 연결 안 됨
const States kWarm{{Beat::WarmFlash, Beat::Warm, Beat::Idle, Beat::Warm}};
const States kCrc{{Beat::Flash, Beat::Idle, Beat::Fault, Beat::Fault}};  // SHT45 CRC 오류, ZE07 신호 없음

void saveMenus();
void saveVoltGraphs();
void saveItemPages();
void saveTuning();
void saveRemote();
void saveStDirect();
void saveOffsets();
void saveIgnored();
void saveI2c();
void saveTimeEstimate();
void saveOta();
void saveSensorPages();
void saveLogPages();
void saveLogViews();
