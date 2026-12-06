// 화면 그리기 공통 도구 (색, 글꼴, 글자 출력, 제목줄, 버튼). 기준: UI_DESIGN.md §2
#pragma once

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include "fonts/aq_font_kr.h"
#include "snapshot.h"
#include "touch_layout.h"

namespace screen {

constexpr int kWidth = 240;
constexpr int kHeight = 320;

// 색 (RGB565). 시뮬레이터 docs/ui/simulator.html의 C.* 값을 변환
constexpr uint16_t kBg = 0x0000;
constexpr uint16_t kBar = 0x18E3;
constexpr uint16_t kText = 0xF79E;
constexpr uint16_t kDim = 0x8C71;
constexpr uint16_t kFaint = 0x630C;
constexpr uint16_t kLine = 0x39C7;
constexpr uint16_t kGrid = 0x2124;
constexpr uint16_t kTile = 0x10A2;
constexpr uint16_t kTilePress = 0x2945;
constexpr uint16_t kOk = 0x5E8B;
constexpr uint16_t kWarn = 0xFCE3;    // 경고 주황
constexpr uint16_t kDanger = 0xFA07;  // 위험 빨강
constexpr uint16_t kAccent = 0x2BFF;  // 선택·버튼 파랑
constexpr uint16_t kAvg = 0x7DBF;    // 그래프 평균선
constexpr uint16_t kBand = 0x11CC;    // 그래프 최소~최대 띠
constexpr uint16_t kTableHead = 0x0841;   // 표 머리줄 배경 (센서 값·경고 기준)
constexpr uint16_t kSelFill = 0x19EE;     // 고른 입력 칸 배경 (경고 기준 편집)
constexpr uint16_t kHoldWarn = 0x6A02;    // 2초 버튼 진행 막대: 어두운 주황 (설정 모드·토큰 재생성)
constexpr uint16_t kHoldAccent = 0x1A6F;  // 2초 버튼 진행 막대·대기 채움: 진한 파랑 (허브 연결)

// 한글 글꼴은 efontKR에서 쓰는 글자만 뽑은 서브셋 (DEC-UI-34, fonts/aq_font_kr.*, tools/font_subset.py로 재생성).
// 서브셋에 없는 글자는 '?'로 그려짐. 밖에서 들어온 문자열(SSID 등)은 ui::fontSafeText로 다듬어 그림
// 한글 글자 크기는 세 가지 (2026-12-05 사용자 결정, UI_DESIGN §2 글자 크기 표):
//   12 보조 (그래프 눈금, raw 열, 상태바, 표 머리, 작은 안내) · 14 본문 (목록·표·값·설명) · 16 제목·버튼·강조
//   10(kr10)은 쓰지 않음 (작아서 실물에서 읽기 어려움)
// 글자 규칙 (DEC-UI-41): 굵은 글꼴 없음 (강조는 알약 반전 pillText, DEC-UI-42), 메뉴와 메뉴 안 화면은 14 이상. 12는 메뉴 밖(메인 단위·상태바·그래프 눈금)만
inline const lgfx::IFont* fontSmall() { return &aqfont::kr12; }  // 메뉴 밖에서만
inline const lgfx::IFont* fontLabel() { return &aqfont::kr14; }
inline const lgfx::IFont* fontMid() { return &aqfont::kr16; }
inline const lgfx::IFont* fontNum() { return &fonts::FreeSansBold18pt7b; }   // 메인 값 (DEC-UI-16)
inline const lgfx::IFont* fontBigNum() { return &fonts::FreeSansBold24pt7b; } // 보정·고도 큰 숫자

// 단위는 글꼴에 있는 글자로 (DEC-UI-15: µ 대신 u)
constexpr const char* kUnitPm = "ug/m³";

inline void text(lgfx::LGFX_Sprite& c, const lgfx::IFont* f, uint16_t color, lgfx::textdatum_t d, int x,
                 int y, const char* s) {
  c.setFont(f);
  c.setTextColor(color);
  c.setTextDatum(d);
  c.drawString(s, x, y);
}

// 지금 손가락 상태 (눌린 버튼 색·2초 진행 막대)
struct TouchView {
  bool down = false;    // 누름 인정됨, 움직이지 않음, 화면 깨우기용 누름 아님
  int x = 0, y = 0;     // 누르기 시작한 위치
  float hold = 0.0f;    // 2초 누름 진행 0~1 (2초 버튼 위일 때만)

  bool on(const ui::Rect& r) const { return down && r.contains(x, y); }
};

struct ButtonStyle {
  uint16_t fill = 0;          // 0 = 채우지 않음
  uint16_t stroke = kLine;
  uint16_t color = kText;
  const lgfx::IFont* font = nullptr;  // nullptr = fontMid (버튼 글자 16, 2026-12-05)
  bool hold = false;                  // 2초 버튼: 진행 막대
  uint16_t hold_color = kDanger;
  uint16_t press_fill = 0;  // 눌린 동안 채움 색. 0 = kTilePress (I2C [다시 스캔]은 파랑, 사용자 2026-12-05)
};

// 알약 반전 글자 (DEC-UI-42): 양 끝 반원 상자를 box 색으로 채우고 글자는 검정. 옛 굵은 글자 자리
// 높이 = 글꼴 높이 + 4 (14 → 18), 반지름 = 높이/2, 좌우 여백 = 반지름 − 2 (글자가 반원 안쪽까지 와도 안 닿음)
// d: 상자 기준점 (left·center·right × top·middle). 반환: 상자 폭
int pillText(lgfx::LGFX_Sprite& c, const lgfx::IFont* f, uint16_t box, lgfx::textdatum_t d, int x, int y,
             const char* s);
int pillWidth(lgfx::LGFX_Sprite& c, const lgfx::IFont* f, const char* s);

// 고른(켜진) 버튼은 파랑으로 채움 (기간·조건·켬/끔·저장 등). font nullptr = fontMid
inline ButtonStyle selectedStyle(bool selected, const lgfx::IFont* font = nullptr) {
  ButtonStyle st;
  st.font = font;
  if (selected) st.fill = st.stroke = kAccent;
  return st;
}

// 2초 누름 버튼: 테두리·글자 color, 진행 막대 hold_color (되돌리기 어려운 동작, REQ-SYS-05)
inline ButtonStyle holdStyle(uint16_t color, uint16_t hold_color, const lgfx::IFont* font = nullptr) {
  ButtonStyle st;
  st.stroke = color;
  st.color = color;
  st.font = font;
  st.hold = true;
  st.hold_color = hold_color;
  return st;
}

void drawButton(lgfx::LGFX_Sprite& c, const ui::Rect& r, const char* label, const TouchView& t,
                const ButtonStyle& st = ButtonStyle());

// 위 20px 제목줄: 왼쪽 "< 뒤로" (back_label nullptr면 없음), 가운데 제목
void drawHeader(lgfx::LGFX_Sprite& c, const char* title, const char* back_label, const TouchView& t);

// [-] 값 [+]: 두 버튼 사이 가운데에 값 글자 (font nullptr = fontMid 16, "23:00"처럼 글자가 길 때). 숫자는 stepper가 굵은 12pt
void stepperText(lgfx::LGFX_Sprite& c, const ui::Rect& minus, const ui::Rect& plus, const char* value,
                 const TouchView& t, const lgfx::IFont* font = nullptr);
void stepper(lgfx::LGFX_Sprite& c, const ui::Rect& minus, const ui::Rect& plus, int value, const TouchView& t);

// 누르면 하위 화면으로 가는 줄: 왼쪽 이름, 오른쪽 값 (예: "취침 모드 … 23:00~07:00  >")
void drawEntryRow(lgfx::LGFX_Sprite& c, const ui::Rect& r, const char* label, const char* right,
                  uint16_t right_color, const TouchView& t);

}  // namespace screen
