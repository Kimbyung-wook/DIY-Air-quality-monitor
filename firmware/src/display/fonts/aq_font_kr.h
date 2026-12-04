// 자동 생성 파일: firmware/tools/font_subset.py — 직접 고치지 말 것.
// 재생성: cd firmware && python tools/font_subset.py   (확인만: --check)
// LovyanGFX 1.3.0 efontKR(u8g2 형식)에서 펌웨어가 쓰는 글자 405자(ASCII 95 + 그 밖 310)만 뽑은 서브셋 (DEC-UI-34).
// 글꼴 저작권: (c) 2000-2003 /efont/ The Electronic Font Open Laboratory (BSD 형식, LovyanGFX Fonts/efont/COPYRIGHT.txt)
// 없는 글자는 코드 0 글리프('?')로 그려짐 (LovyanGFX가 없는 글자를 코드 0으로 바꿈).
#pragma once

#include <stdint.h>

#include <LovyanGFX.hpp>

extern "C" {
extern const uint8_t aq_efont_kr_sub_10[6816];
extern const uint8_t aq_efont_kr_sub_12[8838];
extern const uint8_t aq_efont_kr_sub_14[9462];
extern const uint8_t aq_efont_kr_sub_16[11704];
extern const uint8_t aq_efont_kr_sub_12_b[8844];
extern const uint8_t aq_efont_kr_sub_14_b[9560];
}

namespace aqfont {
extern const lgfx::U8g2font kr10;  // efontKR_10 서브셋
extern const lgfx::U8g2font kr12;  // efontKR_12 서브셋
extern const lgfx::U8g2font kr14;  // efontKR_14 서브셋
extern const lgfx::U8g2font kr16;  // efontKR_16 서브셋
extern const lgfx::U8g2font kr12_b;  // efontKR_12_b 서브셋
extern const lgfx::U8g2font kr14_b;  // efontKR_14_b 서브셋
}  // namespace aqfont
