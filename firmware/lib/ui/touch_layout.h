// 터치 영역 배치 (240×320 세로). 메뉴(누른 위치 판정)와 화면 그리기가 같은 값을 쓴다.
// 좌표는 픽셀 UI 시뮬레이터 docs/ui/simulator.html과 같음 (UI_DESIGN.md §3).
#pragma once

namespace ui {

struct Rect {
  int x, y, w, h;
  bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

namespace layout {

constexpr int kWidth = 240;
constexpr int kHeight = 320;

// 공통: 위 20px 상태바·제목줄, 왼쪽 "< 뒤로" (누르는 곳은 22px까지)
constexpr int kBarH = 20;
constexpr Rect kBack{0, 0, 70, 22};

// 메인: 타일 2열 5행 (items.h 순서)이 상태바 아래 화면 끝까지. 아래 [메뉴] 줄 없음 (DEC-UI-28)
constexpr int kTileX0 = 3, kTileW = 115, kTileGap = 4, kTileY0 = 23, kTileH = 57, kTileRowGap = 2;
inline Rect tileRect(int i) {
  return Rect{kTileX0 + (i % 2) * (kTileW + kTileGap), kTileY0 + (i / 2) * (kTileH + kTileRowGap), kTileW, kTileH};
}
constexpr int kMainBottom = kHeight;
// 메인 '선택' 구성 (REQ-UI-41, DEC-UI-32): 1행 온도·습도 타일은 그대로, 2~5행 자리에 가로 전체 줄 4개
// (x 3~237, 높이 57, 간격 2 = 타일 행과 같은 y: 82, 141, 200, 259 → 아래 끝 316)
constexpr int kSelRowX = 3, kSelRowW = kWidth - 2 * kSelRowX;
inline Rect selectRowRect(int k) {
  return Rect{kSelRowX, kTileY0 + (k + 1) * (kTileH + kTileRowGap), kSelRowW, kTileH};
}
// 상태바 가운데 시계 HH:MM:SS를 누르면 메뉴 (DEC-UI-28). 손가락 크기를 생각해 시계 글자보다 넓게
constexpr Rect kMenuButton{60, 0, 120, 22};
// 상태바 왼쪽 아이콘 바로 가기 (REQ-UI-42, DEC-UI-33): Wi-Fi 아이콘 → Wi-Fi 화면, 허브(집) 아이콘 → 허브 연결 화면.
// 아이콘: Wi-Fi x 3 (너비 약 18), 허브 x 38 (너비 15) → 각자 칸 안. 시계 칸(60~)과 겹치지 않음
constexpr Rect kWifiIconButton{0, 0, 30, 22};
constexpr Rect kHubIconButton{30, 0, 30, 22};
constexpr int kWifiIconX = 3, kHubIconX = 38;

// 그래프 기간 버튼 10분 / 1시간 / 24시간 (REQ-UI-16, DEC-UI-31). 3개라 폭 74, 간격 4 (0.3.2)
inline Rect periodButton(int i) { return Rect{4 + i * 78, 24, 74, 22}; }
// 그래프 그리는 칸 (screen_graph.cpp): x 36~236, y 62~296. 점이 놓이는 폭 = 236 − 36 − 2
constexpr int kGraphX0 = 36, kGraphX1 = 236, kGraphY0 = 62, kGraphY1 = 296;
constexpr int kGraphPlotW = kGraphX1 - kGraphX0 - 2;  // 198

// 메뉴 목록 (UI_DESIGN §3.3): 일반 메뉴와 개발자 메뉴 (사용자 2026-12-26), 제목을 누르면 서로 바뀜 (kMenuTitle).
// 분류 머리줄 (16px, 누름 없음) + 줄 (28px, 30px 간격). 분류마다 첫 줄 번호 kMenuGroupFirst (마지막 칸 = 줄 수).
// 분류 0~3 (통신·화면·센서·기타) = 일반 10줄, 4~6 (통신·센서·기타) = 개발자 14줄. 좌표는 스크롤 0 기준 (내용 좌표)이고 두 메뉴가 같은 자리를 씀.
// 개발자 통신 분류(연결 방식·API 토큰)는 직결 SDK가 든 빌드(st = true)에만 있고, 없으면 그 아래 분류가 맨 위부터 (예전 자리 그대로).
// 내용이 제목줄 아래 칸(298px)보다 길면 위아래로 끌어 스크롤 (Menu::scroll()): 일반 366px (68px 스크롤), 개발자 394px (96px), st면 470px (172px)
constexpr int kMenuTop = 22, kMenuHeadH = 16, kMenuPitch = 30, kMenuRowH = 28;
constexpr int kMenuGroupCount = 7;
constexpr int kMenuGroupFirst[kMenuGroupCount + 1] = {0, 2, 5, 9, 10, 12, 18, 24};
constexpr int kMenuDevGroup = 4;  // 이 분류부터 개발자 메뉴
// 메뉴 제목: 탭 = 일반 ↔ 개발자. 왼쪽 [< 메인](x 0~69)과 겹치지 않게 그 오른쪽 끝부터
constexpr Rect kMenuTitle{70, 0, kWidth - 70, 22};
constexpr int menuFirstGroup(bool dev, bool st = false) { return dev ? (st ? kMenuDevGroup : kMenuDevGroup + 1) : 0; }
constexpr int menuEndGroup(bool dev) { return dev ? kMenuGroupCount : kMenuDevGroup; }  // 마지막 분류 다음
constexpr bool menuRowDev(int i) { return i >= kMenuGroupFirst[kMenuDevGroup]; }
// 지금 메뉴에 보이는 줄인지
constexpr bool menuRowShown(int i, bool dev, bool st) {
  return menuRowDev(i) == dev && i >= kMenuGroupFirst[menuFirstGroup(dev, st)];
}
inline int menuGroupOfRow(int i) {
  int g = 0;
  while (g + 1 < kMenuGroupCount && i >= kMenuGroupFirst[g + 1]) ++g;
  return g;
}
inline int menuHeadY(int g, bool st = false) {
  const int g0 = menuFirstGroup(g >= kMenuDevGroup, st);
  return kMenuTop + (g - g0) * kMenuHeadH + (kMenuGroupFirst[g] - kMenuGroupFirst[g0]) * kMenuPitch;
}
inline Rect menuRow(int i, bool st = false) {
  const int g = menuGroupOfRow(i);
  return Rect{4, menuHeadY(g, st) + kMenuHeadH + (i - kMenuGroupFirst[g]) * kMenuPitch, kWidth - 8, kMenuRowH};
}
// 스크롤 한계 계산용: 목록 내용 높이 (제목줄 아래부터 마지막 줄 끝 + 여백 4)
constexpr int menuContentH(bool dev, bool st = false) {
  return (menuEndGroup(dev) - menuFirstGroup(dev, st)) * kMenuHeadH +
         (kMenuGroupFirst[menuEndGroup(dev)] - kMenuGroupFirst[menuFirstGroup(dev, st)]) * kMenuPitch - (kMenuPitch - kMenuRowH) + 4;
}

// 글자 크기 보기 (REQ-UI-47): 크기마다 한 덩어리 (설명 14px 한 줄 + 예시 글자), 센서 값처럼 위아래 끌어 스크롤.
// 순서: 12 (메뉴 밖만) · 14 · 16 · 숫자 12pt · 숫자 18pt · 숫자 24pt (굵게 없음, DEC-UI-41). 높이 = 설명 18 + 예시 칸 + 여백
constexpr int kFontRowCount = 6;
constexpr int kFontRowH[kFontRowCount] = {38, 40, 42, 42, 50, 62};
constexpr int kFontContentH = 38 + 40 + 42 + 42 + 50 + 62 + 4;  // 278 (test_menu가 합을 확인)

// 온습도 출처 (REQ-SEN-03): 자동·SHT45·SEN68·SCD41 네 줄 (이름 14px + 정확도 12px 두 줄)
constexpr int kTempModeY0 = 26, kTempModePitch = 56, kTempModeH = 52;
inline Rect tempModeRow(int i) { return Rect{4, kTempModeY0 + i * kTempModePitch, kWidth - 8, kTempModeH}; }

// 센서 기능 목록 (0.4.1): 센서별 머리줄 3개(SEN68·SHT45·SCD41) + 줄 7개. 메뉴와 같은 간격, 한 화면에 들어감 (끝 y 278)
constexpr int kFnGroupCount = 3;
constexpr int kFnGroupFirst[kFnGroupCount + 1] = {0, 2, 3, 7};
inline int fnGroupOfRow(int i) { return i >= kFnGroupFirst[2] ? 2 : (i >= kFnGroupFirst[1] ? 1 : 0); }
inline int fnHeadY(int g) { return kMenuTop + g * kMenuHeadH + kFnGroupFirst[g] * kMenuPitch; }
inline Rect fnRow(int i) {
  return Rect{4, kMenuTop + (fnGroupOfRow(i) + 1) * kMenuHeadH + i * kMenuPitch, kWidth - 8, kMenuRowH};
}
// 센서 값 무시 (사용자 2026-12-27): 전압 2줄 + 센서 4줄 (ui::kIgnoreRowBit 순서). 메뉴와 같은 머리줄·줄, 끝 y 232
constexpr int kIgnoreGroupCount = 2;
constexpr int kIgnoreGroupFirst[kIgnoreGroupCount + 1] = {0, 2, 6};
inline int ignoreHeadY(int g) { return kMenuTop + g * kMenuHeadH + kIgnoreGroupFirst[g] * kMenuPitch; }
inline Rect ignoreRow(int i) {
  return Rect{4, kMenuTop + (i >= kIgnoreGroupFirst[1] ? 2 : 1) * kMenuHeadH + i * kMenuPitch, kWidth - 8, kMenuRowH};
}
// 보정 목록 (사용자 2026-12-27): 분류 5개 (전압·SHT45·SEN68·SCD41·ZE07-CO) + 줄 12개 (ui::OffsetItem 순서).
// 메뉴와 같은 머리줄·줄, 끌어 스크롤. 좌표는 스크롤 0 기준
constexpr int kOffsetGroupCount = 5;
constexpr int kOffsetGroupFirst[kOffsetGroupCount + 1] = {0, 2, 4, 8, 11, 12};
inline int offsetGroupOfRow(int i) {
  int g = 0;
  while (g + 1 < kOffsetGroupCount && i >= kOffsetGroupFirst[g + 1]) ++g;
  return g;
}
inline int offsetHeadY(int g) { return kMenuTop + g * kMenuHeadH + kOffsetGroupFirst[g] * kMenuPitch; }
inline Rect offsetRow(int i) {
  return Rect{4, kMenuTop + (offsetGroupOfRow(i) + 1) * kMenuHeadH + i * kMenuPitch, kWidth - 8, kMenuRowH};
}
constexpr int kOffsetContentH = kOffsetGroupCount * kMenuHeadH + kOffsetGroupFirst[kOffsetGroupCount] * kMenuPitch -
                                (kMenuPitch - kMenuRowH) + 4;  // 442
// 보정 편집: 센서 값 → 보정 값 칸, 그 아래 −/+ (큰 숫자 편집과 같은 크기)와 오프셋. [0으로]·[저장]은 kThrDefault·kThrSave 자리
constexpr Rect kOffsetValues{4, 26, kWidth - 8, 76};
constexpr Rect kOffsetMinus{12, 114, 56, 48};
constexpr Rect kOffsetPlus{172, 114, 56, 48};
// 측정 설정 (사용자 2026-12-27): 분류 3개 (센서·전압·I2C 점검) + 줄 11개 (ui::TuneRow 순서) + [모두 기본값] 2초.
// 메뉴와 같은 머리줄·줄, 끌어 스크롤. 좌표는 스크롤 0 기준
constexpr int kTuneGroupCount = 3;
constexpr int kTuneGroupFirst[kTuneGroupCount + 1] = {0, 5, 9, 11};
inline int tuneHeadY(int g) { return kMenuTop + g * kMenuHeadH + kTuneGroupFirst[g] * kMenuPitch; }
inline Rect tuneRow(int i) {
  const int g = i >= kTuneGroupFirst[2] ? 2 : (i >= kTuneGroupFirst[1] ? 1 : 0);
  return Rect{4, kMenuTop + (g + 1) * kMenuHeadH + i * kMenuPitch, kWidth - 8, kMenuRowH};
}
inline Rect tuneMinus(int i) { return Rect{112, tuneRow(i).y + 1, 40, 26}; }  // 전압 경고 줄의 −/+
inline Rect tunePlus(int i) { return Rect{196, tuneRow(i).y + 1, 40, 26}; }
constexpr Rect kTuneReset{30, kMenuTop + kTuneGroupCount * kMenuHeadH + kTuneGroupFirst[kTuneGroupCount] * kMenuPitch + 8, 180, 40};
constexpr int kTuneContentH = kTuneReset.y + kTuneReset.h + 8 - kMenuTop;  // 434

// 화면 칩 (사용자 2026-12-27): 칩·색 반전 세 칸씩, [재부팅해서 적용] 2초. 재부팅 뒤 확인 화면 [유지]
inline Rect panelButton(int i) { return Rect{8 + i * 76, 46, 72, 34}; }
inline Rect invertButton(int i) { return Rect{8 + i * 76, 112, 72, 34}; }
constexpr Rect kPanelApply{20, 250, 200, 44};
constexpr Rect kPanelKeep{40, 196, 160, 52};

// 원격 제어 (사용자 2026-12-27): [금지] [허용] 바로 저장, 진행 중인 동작 줄, [지금 멈추기] (동작이 있을 때만)
constexpr Rect kRemoteDeny{8, 32, 108, 38}, kRemoteAllow{124, 32, 108, 38};
constexpr int kRemoteListY = 180, kRemoteListH = 16;
constexpr Rect kRemoteStop{30, 280, 180, 36};

// 센서 기능 하위 화면: [실행] 2초 (재부팅 화면과 같은 자리·크기), 팬 자동 청소 −/+, 고르는 줄 2개 (측정 간격·CO2 자동 보정)
constexpr Rect kFnRun{40, 200, 160, 44};
constexpr Rect kFanDaysMinus{100, 31, 36, 26};
constexpr Rect kFanDaysPlus{192, 31, 36, 26};
inline Rect fnChoiceRow(int i) { return tempModeRow(i); }

// 센서 값 (위아래 끌어 스크롤): 제목줄 아래 열 머리줄(21~37) 고정, 목록은 38부터
constexpr int kListTop = 38;
// 센서 값 줄 (screen_sensors.cpp): 머리줄 22, 줄 21, 끝 여백 4. 맨 끝 구역이 전압 두 줄 (전체 5V, 센서 3.3V):
// 누르면 전압 그래프 (사용자 2026-12-27). 내용 좌표 = 화면 y − kListTop + 스크롤
constexpr int kSensorHeadH = 22, kSensorRowH = 21, kSensorsPad = 4, kVoltRows = 2;
inline Rect voltRow(int i, int content_h) {
  return Rect{0, content_h - kSensorsPad - (kVoltRows - i) * kSensorRowH, kWidth, kSensorRowH};
}

// 화면 설정: 상시 켜기 토글 + 숫자 −/+ 두 줄
constexpr Rect kAlwaysOnToggle{160, 31, 68, 26};
constexpr Rect kBrightMinus{100, 77, 36, 26};
constexpr Rect kBrightPlus{192, 77, 36, 26};
constexpr Rect kTimeoutMinus{100, 123, 36, 26};
constexpr Rect kTimeoutPlus{192, 123, 36, 26};
// 메인 쪽 점 (B2): 상태바 y 10, 허브 아이콘(x 38~52)과 시계(약 x 92~) 사이
constexpr int kPageDotX = 64, kPageDotPitch = 9;
// 메인 복귀 (B1): 메인 밖 화면에서 터치 없이 이 시간 뒤 메인으로
constexpr Rect kMenuTimeoutMinus{100, 169, 36, 26};
constexpr Rect kMenuTimeoutPlus{192, 169, 36, 26};
// 화면 › [취침 모드] 줄 → 취침 화면 (DES-UI-06)
constexpr Rect kSleepEntry{0, 206, 240, 36};
// 화면 › "화면 돌리기 (180°)" 켬/끔 (사용자 2026-12-29)
constexpr Rect kFlipToggle{168, 251, 60, 26};

// 메인 화면 구성: [전체]/[선택] 두 버튼, 1줄~4줄 항목 </> (−/+와 같은 36×26)
constexpr Rect kLayoutAllBtn{100, 31, 62, 26};
constexpr Rect kLayoutSelBtn{166, 31, 62, 26};
constexpr int kLayoutRowY0 = 77, kLayoutRowPitch = 46;
inline Rect layoutRowPrev(int k) { return Rect{100, kLayoutRowY0 + k * kLayoutRowPitch, 36, 26}; }
inline Rect layoutRowNext(int k) { return Rect{192, kLayoutRowY0 + k * kLayoutRowPitch, 36, 26}; }

// 취침 화면: 켜기 토글, 시작·끝(10분 단위), 취침 밝기
constexpr Rect kSleepToggle{160, 31, 68, 26};
constexpr Rect kSleepStartMinus{100, 77, 36, 26};
constexpr Rect kSleepStartPlus{192, 77, 36, 26};
constexpr Rect kSleepEndMinus{100, 123, 36, 26};
constexpr Rect kSleepEndPlus{192, 123, 36, 26};
constexpr Rect kSleepBrMinus{100, 169, 36, 26};
constexpr Rect kSleepBrPlus{192, 169, 36, 26};

// 큰 숫자 편집 (CO2 보정 기준값, 설치 고도)
constexpr Rect kBigMinus{12, 112, 56, 48};
constexpr Rect kBigPlus{172, 112, 56, 48};
constexpr Rect kFooterLeft{16, 262, 96, 36};   // 취소
constexpr Rect kFooterRight{128, 262, 96, 36}; // 다음 / 저장

// 확인 화면 (CO2 보정 실행): '실행'은 2초 누르고 있어야 함
constexpr Rect kConfirmCancel{16, 190, 96, 44};
constexpr Rect kConfirmRun{128, 190, 96, 44};

// 허브 연결 화면: 아래 줄 [허브 연결] 2초 (왼쪽, 넓게) + [재생성] 2초 (오른쪽). 높이 44 (REQ-SEC-11, DEC-SEC-06)
constexpr Rect kTokenPair{12, 262, 120, 44};
constexpr Rect kTokenRegen{140, 262, 88, 44};
// 허브 [켬/끔] (B11, 0.4.0): 토큰 화면 맨 위 줄 오른쪽 (취침 모드 켬/끔과 같은 모양). 탭으로 바뀜 (되돌릴 수 있음)
constexpr Rect kHubToggle{168, 26, 60, 24};

// 스마트싱스 연결 방식 (사용자 2026-12-28): 자동·허브·직결 세 줄 (온습도 출처와 같은 줄)
inline Rect stModeRow(int i) { return tempModeRow(i); }
// 자동일 때 허브 연결 화면의 직결 상태 줄 (누르면 직결 상태 화면). 그 아래 안내는 kTokenAutoShift만큼 내려감
constexpr Rect kTokenDirect{8, 142, 224, 24};
constexpr int kTokenAutoShift = 24;
// 직결 상태 화면: 시각이 모자랄 때만 [시각 설정]
constexpr Rect kStToggle = kHubToggle;  // 직결 [켬/끔]: 허브 연결 화면과 같은 자리
constexpr Rect kStClock{40, 224, 160, 40};
// API 토큰 화면: [재생성] 2초
constexpr Rect kApiTokenRegen{40, 200, 160, 44};

// 기기 정보 [공장 초기화] 2초 (REQ-UI-37, DEC-UI-24)
constexpr Rect kFactoryReset{40, 266, 160, 34};
// 메뉴 재부팅 [재부팅] 2초 (사용자 2026-12-25, REQ-SYS-05와 같은 2초 누름)
constexpr Rect kRebootRun{40, 200, 160, 44};

// 시각 설정 (사용자 2026-12-26): 연·월·일·시·분 −/+ 다섯 줄. 연도 네 자리가 들어가게 두 버튼 사이 72px. 아래는 kFooterLeft·Right
inline Rect clockMinus(int i) { return Rect{84, 28 + i * 40, 36, 26}; }
inline Rect clockPlus(int i) { return Rect{192, 28 + i * 40, 36, 26}; }

// 점검 기록 (사용자 2026-12-26). 꺼짐: [시작][기록 보기][삭제 2초], 기록 중: [중지][종료][기록 보기], 중지됨: [재시작][종료][기록 보기]
constexpr Rect kLogStart{16, 184, 208, 38};
constexpr Rect kLogPause{16, 184, 100, 38};  // [중지] / [재시작]
constexpr Rect kLogStop{124, 184, 100, 38};
constexpr Rect kLogOpen{16, 230, 208, 38};
constexpr Rect kLogErase{40, 280, 160, 34};

// 기록 보기: 종류 4칸, 그 아래 정렬 2칸·건수·한 쪽 위/아래, 목록은 끌어 스크롤 (한 건 두 줄 36px)
constexpr Rect kLogFilterBtn[4] = {{4, 24, 42, 24}, {50, 24, 72, 24}, {126, 24, 60, 24}, {190, 24, 46, 24}};
constexpr Rect kLogNewest{4, 52, 50, 24};
constexpr Rect kLogOldest{58, 52, 62, 24};
constexpr Rect kLogPageUp{172, 52, 30, 24};
constexpr Rect kLogPageDown{206, 52, 30, 24};
constexpr int kLogTop = 80, kLogRowH = 36;
constexpr int kLogPageRows = (kHeight - kLogTop) / kLogRowH;  // 6

// Wi-Fi [다시 연결], [설정 모드] 2초. 설정 모드(AP) 화면은 [설정 모드 끝내기]
constexpr Rect kWifiReconnect{12, 262, 100, 36};
constexpr Rect kWifiSetupMode{120, 262, 108, 36};
constexpr Rect kApStop{50, 262, 140, 36};
// Wi-Fi [켬/끔] (B11, 0.4.0): Wi-Fi 화면 "상태" 줄 오른쪽. 설정 모드 화면엔 없음
constexpr Rect kWifiToggle{168, 26, 60, 24};

// I2C 상태/설정 (사용자 2026-12-26, 옛 I2C ID 스캔): 아래 줄 = 속도 [25][50][100] kHz + [다시 스캔].
// 위 "통신 속도 (kHz)" 글자 y 261, 아래 "n번째 스캔" y 313. 장치 칸 끝 220·장치 줄 230·예상 밖 246과 안 겹침
constexpr int kI2cSpeedY = 272, kI2cSpeedH = 32;
inline Rect i2cSpeedButton(int i) { return Rect{8 + i * 50, kI2cSpeedY, 46, kI2cSpeedH}; }  // 8~54, 58~104, 108~154
constexpr Rect kRescan{162, kI2cSpeedY, 70, kI2cSpeedH};

// 터치 보정 [시작]
constexpr Rect kTouchCalStart{70, 230, 100, 40};

// 경고 기준 표 (REQ-UI-11, DEC-UI-38): 머리줄 22~42, 줄 43부터 한 줄 25px, 10줄 → 293. 아래 안내 1줄
// 열 4개 (항목·단위·경고·위험, 조건 열 없음): 값 열이 76px라 범위 값 "4950~5000*"(70px)도 14px로 들어감
constexpr int kThrHeadY = 22, kThrHeadH = 20;
constexpr int kThrTop = 43, kThrRowH = 25;
constexpr int kThrColLabelX = 6, kThrColUnitX = 48;      // 왼쪽 맞춤
constexpr int kThrColWarnX = 124, kThrColDangerX = 200;  // 가운데 맞춤 (각 열 76px)
constexpr int kThrValueColW = 76;
inline Rect thresholdRow(int i) { return Rect{0, kThrTop + i * kThrRowH, kWidth, kThrRowH}; }

// 경고 기준 편집: 조건 4개, 값 상자(경고 y 62, 위험 y 122), −/+, [기본값으로], [저장]
inline Rect condButton(int i) { return Rect{4 + i * 58, 26, 56, 24}; }
constexpr int kThrWarnY = 62, kThrDangerY = 122;
// box: 0 = 경고 아래(또는 하나), 1 = 경고 위, 2 = 위험 아래(또는 하나), 3 = 위험 위
inline Rect thresholdBox(int box, bool range) {
  const int y = box < 2 ? kThrWarnY : kThrDangerY;
  if (!range) return Rect{90, y, 80, 30};
  return (box % 2 == 0) ? Rect{56, y, 70, 30} : Rect{150, y, 70, 30};
}
constexpr Rect kThrMinus{12, 206, 64, 40};
constexpr Rect kThrPlus{164, 206, 64, 40};
constexpr Rect kThrDefault{12, 270, 104, 36};
constexpr Rect kThrSave{124, 270, 104, 36};

}  // namespace layout
}  // namespace ui
