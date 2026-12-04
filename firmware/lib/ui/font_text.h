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

}  // namespace ui
