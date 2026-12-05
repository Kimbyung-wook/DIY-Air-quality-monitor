// 화면 한글 글꼴 서브셋에 맞춘 글자 처리 (DEC-UI-34). 하드웨어 무관, native 시험 test_font
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ui {

// 글꼴 서브셋(font_charset.h, tools/font_subset.py가 생성)에 cp 글리프가 있는지
bool fontHasGlyph(uint32_t cp);

// 밖에서 들어온 문자열(SSID, 센서가 보낸 이름 등)을 그리기 전에 다듬음:
//   올바른 UTF-8이고 글꼴에 있는 글자는 그대로, 글꼴에 없는 글자·깨진 UTF-8 바이트·제어 문자는 '?' 하나로.
//   out에 들어가지 않는 글자는 통째로 뺌 (UTF-8 중간에서 끊지 않음 → LovyanGFX 디코더 상태가 다음 문자열로 새지 않음).
// 반환: out에 쓴 바이트 수 (NUL 제외). out_size 0이면 아무것도 안 씀.
size_t fontSafeText(char* out, size_t out_size, const char* in);

// 한글 글꼴(efontKR 서브셋) px 크기에서 글자 폭 합 (px). efont는 고정폭: 한글·한자(U+1100~11FF, U+2E80~)는 px,
// 그 밖(ASCII, '·' '°' '³' '…' 등)은 px/2. 깨진 바이트는 '?'(px/2)로 셈
int textWidthPx(const char* utf8, int px);

// in이 max_w(px)를 넘으면 글자 경계에서 잘라 끝에 "…"를 붙임 (결과 폭 ≤ max_w). 들어가면 그대로 복사.
// 반환: out에 쓴 바이트 수. 밖에서 온 문자열은 먼저 fontSafeText로 다듬을 것
size_t fitText(char* out, size_t out_size, const char* in, int px, int max_w);

}  // namespace ui
