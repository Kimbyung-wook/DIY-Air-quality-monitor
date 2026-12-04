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

// 한글 글꼴은 efontKR에서 쓰는 글자만 뽑은 서브셋 (DEC-UI-34, fonts/aq_font_kr.*, tools/font_subset.py로 재생성).
// 서브셋에 없는 글자는 '?'로 그려짐. 밖에서 들어온 문자열(SSID 등)은 ui::fontSafeText로 다듬어 그림
inline const lgfx::IFont* fontTiny() { return &aqfont::kr10; }
inline const lgfx::IFont* fontSmall() { return &aqfont::kr12; }
inline const lgfx::IFont* fontSmallBold() { return &aqfont::kr12_b; }
inline const lgfx::IFont* fontLabel() { return &aqfont::kr14; }
inline const lgfx::IFont* fontMid() { return &aqfont::kr16; }
inline const lgfx::IFont* fontMidBold() { return &aqfont::kr14_b; }  // 16_b·10_b·24는 안 씀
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
  const lgfx::IFont* font = nullptr;  // nullptr = fontLabel
  bool hold = false;                  // 2초 버튼: 진행 막대
  uint16_t hold_color = kDanger;
};

void drawButton(lgfx::LGFX_Sprite& c, const ui::Rect& r, const char* label, const TouchView& t,
                const ButtonStyle& st = ButtonStyle());

// 위 20px 제목줄: 왼쪽 "< 뒤로" (back_label nullptr면 없음), 가운데 제목
void drawHeader(lgfx::LGFX_Sprite& c, const char* title, const char* back_label, const TouchView& t);

}  // namespace screen
