#include "font_text.h"

#include "font_charset.h"

namespace ui {

bool fontHasGlyph(uint32_t cp) {
  if (cp > 0xFFFF) return false;
  int lo = 0, hi = kFontGlyphCount - 1;
  while (lo <= hi) {
    const int mid = (lo + hi) / 2;
    const uint32_t v = kFontGlyphs[mid];
    if (v == cp) return true;
    if (v < cp)
      lo = mid + 1;
    else
      hi = mid - 1;
  }
  return false;
}

namespace {

// s에서 UTF-8 글자 하나를 읽음. 반환: 읽은 바이트 수 (깨진 바이트면 1, *cp = 0xFFFFFFFF)
size_t decodeOne(const unsigned char* s, uint32_t* cp) {
  const unsigned char c = s[0];
  if (c < 0x80) {
    *cp = c;
    return 1;
  }
  size_t len;
  uint32_t v, min;
  if ((c & 0xE0) == 0xC0) {
    len = 2, v = c & 0x1F, min = 0x80;
  } else if ((c & 0xF0) == 0xE0) {
    len = 3, v = c & 0x0F, min = 0x800;
  } else if ((c & 0xF8) == 0xF0) {
    len = 4, v = c & 0x07, min = 0x10000;
  } else {
    *cp = 0xFFFFFFFFu;
    return 1;
  }
  for (size_t i = 1; i < len; ++i) {
    if ((s[i] & 0xC0) != 0x80) {  // NUL도 여기서 걸림 (끝에서 잘린 글자)
      *cp = 0xFFFFFFFFu;
      return 1;
    }
    v = (v << 6) | (s[i] & 0x3F);
  }
  // 너무 긴 표현·대리 쌍·범위 밖은 깨진 것으로
  if (v < min || v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF)) {
    *cp = 0xFFFFFFFFu;
    return 1;
  }
  *cp = v;
  return len;
}

}  // namespace

namespace {
int glyphWidth(uint32_t cp, int px) {
  const bool wide = (cp >= 0x1100 && cp <= 0x11FF) || (cp >= 0x2E80 && cp != 0xFFFFFFFFu);
  return wide ? px : px / 2;
}
}  // namespace

int textWidthPx(const char* utf8, int px) {
  int w = 0;
  const unsigned char* s = reinterpret_cast<const unsigned char*>(utf8 ? utf8 : "");
  while (*s) {
    uint32_t cp;
    s += decodeOne(s, &cp);
    w += glyphWidth(cp, px);
  }
  return w;
}

size_t fitText(char* out, size_t out_size, const char* in, int px, int max_w) {
  if (out_size == 0) return 0;
  static const char kEllipsis[] = "\xE2\x80\xA6";  // "…" (폭 px/2)
  const unsigned char* s = reinterpret_cast<const unsigned char*>(in ? in : "");
  const bool fits = textWidthPx(in, px) <= max_w;
  const int limit = fits ? max_w : max_w - px / 2;
  const size_t tail = fits ? 0 : sizeof kEllipsis - 1;
  size_t w = 0;
  int width = 0;
  while (*s) {
    uint32_t cp;
    const size_t n = decodeOne(s, &cp);
    const int g = glyphWidth(cp, px);
    if (width + g > limit || w + n + tail + 1 > out_size) break;
    for (size_t i = 0; i < n; ++i) out[w++] = static_cast<char>(s[i]);
    width += g;
    s += n;
  }
  if (*s && w + tail + 1 <= out_size) {
    for (size_t i = 0; i < tail; ++i) out[w++] = kEllipsis[i];
  }
  out[w] = '\0';
  return w;
}

size_t fontSafeText(char* out, size_t out_size, const char* in) {
  if (out_size == 0) return 0;
  size_t w = 0;
  const unsigned char* s = reinterpret_cast<const unsigned char*>(in ? in : "");
  while (*s) {
    uint32_t cp;
    const size_t n = decodeOne(s, &cp);
    const bool keep = cp >= 0x20 && cp != 0x7F && fontHasGlyph(cp);
    const size_t need = keep ? n : 1;
    if (w + need + 1 > out_size) break;
    if (keep) {
      for (size_t i = 0; i < n; ++i) out[w++] = static_cast<char>(s[i]);
    } else {
      out[w++] = '?';
    }
    s += n;
  }
  out[w] = '\0';
  return w;
}

}  // namespace ui
