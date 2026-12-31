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

// 색: 화면 버퍼는 4비트 16색 팔레트 (240×320/2 = 38.4KB, 전에는 8비트 76.8KB. 사용자 2026-12-29 "16색으로 제한해주고")
// - 버퍼(스프라이트)에 그릴 때 색 인자 = 아래 팔레트 번호. LovyanGFX 1.3.0은 팔레트 스프라이트에서 565 값도 번호로 읽음
//   (get_fp_convert_src → convert_uint32_to_palette4 = 아래 4비트만) → 565 값을 버퍼에 바로 쓰면 엉뚱한 색
// - LCD(g_lcd)에 바로 그릴 때(값 갱신 점, OTA 상자)는 lcd565()로 바꿔서 씀
// - 섞은 색(가장자리 다듬기, 투명)은 팔레트에 없음 → drawWideLine·drawSmooth… 쓰지 말 것
// - 거의 같은 색은 한 칸을 같이 씀. 원래 설계 값(시뮬레이터 docs/ui/simulator.html의 C.*)은 오른쪽 주석
enum Ink : uint8_t {
  kBg = 0,                                // 0x0000. 0이라 ButtonStyle::fill의 "채우지 않음"과 같은 값
  kTile = 1, kBar = 1, kTableHead = 1,    // 칸 0x10A2 · 상태바·제목줄 0x18E3 · 표 머리줄 0x0841
  kTilePress = 2, kGrid = 2,              // 누른 칸 0x2945 · 그래프 눈금 0x2124
  kLine = 3, kBeatIdle = 3,               // 테두리 0x39C7 · 기다리는 점(어두운 회색) 0x4208
  kFaint = 4,
  kDim = 5,
  kText = 6,
  kOk = 7,
  kWarn = 8,                              // 경고 주황
  kDanger = 9,                            // 위험 빨강
  kAccent = 10,                           // 선택·버튼 파랑
  kAvg = 11,                              // 그래프 평균선
  kBand = 12, kSelFill = 12,              // 그래프 최소~최대 띠 0x11CC · 고른 입력 칸 배경 0x19EE
  kHoldWarn = 13,                         // 2초 버튼 진행 막대: 어두운 주황 (설정 모드·토큰 재생성)
  kHoldAccent = 14,                       // 2초 버튼 진행 막대·대기 채움: 진한 파랑 (허브 연결)
  kBeatWarm = 15,                         // 예열 기다리는 점: 어두운 파랑 (kAccent의 절반쯤)
};
constexpr int kInkCount = 16;  // 4비트 버퍼의 한계

constexpr uint16_t kPalette565[] = {
    0x0000, 0x10A2, 0x2945, 0x4208, 0x630C, 0x8C71, 0xF79E, 0x5E8B,
    0xFCE3, 0xFA07, 0x2BFF, 0x7DBF, 0x11CC, 0x6A02, 0x1A6F, 0x11F0,
};
static_assert(sizeof(kPalette565) / sizeof(kPalette565[0]) == kInkCount, "palette must have 16 colors (4-bit canvas)");

// LCD에 바로 그릴 때의 색 (버퍼를 거쳐 나온 색과 같음)
inline uint16_t lcd565(Ink i) { return kPalette565[i & (kInkCount - 1)]; }

// 화면 칩 확인 화면의 순수 빨강·초록·파랑: 그 화면에서 안 쓰는 칸 셋을 빌림 (drawPage가 그릴 때마다 팔레트를 다시 정함)
constexpr Ink kPureRed = kAvg, kPureGreen = kBand, kPureBlue = kHoldWarn;
void setPalette(lgfx::LGFX_Sprite& c, bool pure_rgb);

// 화면 버퍼 만들기 (240×320, 4비트 팔레트). 메모리가 모자라면 false (버퍼 없음)
bool createCanvas(lgfx::LGFX_Sprite& c);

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

inline void text(lgfx::LGFX_Sprite& c, const lgfx::IFont* f, Ink color, lgfx::textdatum_t d, int x,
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
  Ink fill = kBg;             // kBg = 채우지 않음
  Ink stroke = kLine;
  Ink color = kText;
  const lgfx::IFont* font = nullptr;  // nullptr = fontMid (버튼 글자 16, 2026-12-05)
  bool hold = false;                  // 2초 버튼: 진행 막대
  Ink hold_color = kDanger;
  Ink press_fill = kBg;  // 눌린 동안 채움 색. kBg = kTilePress (I2C [다시 스캔]은 파랑, 사용자 2026-12-05)
};

// 알약 반전 글자 (DEC-UI-42): 양 끝 반원 상자를 box 색으로 채우고 글자는 검정. 옛 굵은 글자 자리
// 높이 = 글꼴 높이 + 4 (14 → 18), 반지름 = 높이/2, 좌우 여백 = 반지름 − 2 (글자가 반원 안쪽까지 와도 안 닿음)
// d: 상자 기준점 (left·center·right × top·middle). 반환: 상자 폭
int pillText(lgfx::LGFX_Sprite& c, const lgfx::IFont* f, Ink box, lgfx::textdatum_t d, int x, int y,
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
inline ButtonStyle holdStyle(Ink color, Ink hold_color, const lgfx::IFont* font = nullptr) {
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
                  Ink right_color, const TouchView& t);

}  // namespace screen
