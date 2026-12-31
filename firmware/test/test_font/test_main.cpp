// 한글 글꼴 서브셋 시험 (native, DEC-UI-34): pio test -e native -f test_font
//  - 소스(src/ 중 bringup 제외, lib/) 문자열·문자 리터럴의 모든 글자가 생성 글꼴(lib/ui/font_charset.h)에 있는지.
//    새 한글 문구를 넣고 tools/font_subset.py 재생성을 잊으면 여기서 실패한다.
//  - ui::fontSafeText: 글꼴에 없는 글자·깨진 UTF-8을 '?'로
#include <dirent.h>
#include <sys/stat.h>
#include <unity.h>
// (Unity가 실패 문구의 UTF-8을 이스케이프하므로 문구는 ASCII)

#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "font_charset.h"
#include "font_text.h"

using namespace ui;

void setUp() {}
void tearDown() {}

namespace {

// 이 파일 위치(test/test_font/test_main.cpp)에서 firmware 폴더를 찾음
std::string firmwareRoot() {
  std::string f = __FILE__;
  for (auto& ch : f)
    if (ch == '\\') ch = '/';
  const size_t k = f.rfind("/test/test_font/");
  std::vector<std::string> cand;
  if (k != std::string::npos) cand.push_back(f.substr(0, k));
  cand.push_back(".");
  for (const auto& c : cand) {
    struct stat st;
    if (stat((c + "/lib/ui/font_charset.h").c_str(), &st) == 0) return c;
  }
  return "";
}

bool endsWith(const std::string& s, const char* e) {
  const size_t n = strlen(e);
  return s.size() >= n && s.compare(s.size() - n, n, e) == 0;
}

void listSources(const std::string& dir, const std::string& rel, std::vector<std::string>* out) {
  // tools/font_subset.py SCAN_EXCLUDE와 같게
  // src/st: exp/st-sdk24 시리얼 전용 문구 (화면에 안 나옴, tools/font_subset.py SCAN_EXCLUDE와 같게)
  if (rel == "src/bringup" || rel == "src/display/fonts" || rel == "src/st") return;
  DIR* d = opendir(dir.c_str());
  if (!d) return;
  while (dirent* e = readdir(d)) {
    const std::string name = e->d_name;
    if (name == "." || name == "..") continue;
    const std::string p = dir + "/" + name, r = rel + "/" + name;
    struct stat st;
    if (stat(p.c_str(), &st) != 0) continue;
    if (S_ISDIR(st.st_mode)) {
      listSources(p, r, out);
    } else if ((endsWith(name, ".cpp") || endsWith(name, ".h") || endsWith(name, ".c") || endsWith(name, ".hpp") ||
                endsWith(name, ".inl")) &&
               r != "lib/ui/font_charset.h") {
      out->push_back(p);
    }
  }
  closedir(d);
}

bool readFile(const std::string& p, std::string* out) {
  FILE* f = fopen(p.c_str(), "rb");
  if (!f) return false;
  char buf[4096];
  size_t n;
  out->clear();
  while ((n = fread(buf, 1, sizeof buf, f)) > 0) out->append(buf, n);
  fclose(f);
  return true;
}

// 주석을 빼고 문자열·문자 리터럴 본문만 (tools/font_subset.py literals()와 같은 규칙)
void literals(const std::string& t, std::vector<std::string>* out) {
  size_t i = 0;
  const size_t n = t.size();
  while (i < n) {
    if (t.compare(i, 2, "//") == 0) {
      const size_t j = t.find('\n', i);
      i = j == std::string::npos ? n : j;
      continue;
    }
    if (t.compare(i, 2, "/*") == 0) {
      const size_t j = t.find("*/", i + 2);
      i = j == std::string::npos ? n : j + 2;
      continue;
    }
    const char c = t[i];
    if (c == 'R' && t.compare(i, 2, "R\"") == 0) {
      const size_t open = t.find('(', i + 2);
      if (open != std::string::npos && open - (i + 2) <= 16) {
        const std::string delim = t.substr(i + 2, open - (i + 2));
        if (delim.find_first_of(" \t\n\\)\"") == std::string::npos) {
          const std::string close = ")" + delim + "\"";
          size_t j = t.find(close, open + 1);
          if (j == std::string::npos) j = n;
          out->push_back(t.substr(open + 1, j - open - 1));
          i = j + close.size();
          continue;
        }
      }
    }
    if (c == '"' || c == '\'') {
      size_t j = i + 1;
      while (j < n && t[j] != c && t[j] != '\n') j += t[j] == '\\' ? 2 : 1;
      if (j > n) j = n;
      out->push_back(t.substr(i + 1, j - i - 1));
      i = j + 1;
      continue;
    }
    ++i;
  }
}

// UTF-8 → 코드 포인트 (소스는 UTF-8. 깨진 바이트는 0xFFFFFFFF)
void codepoints(const std::string& s, std::vector<uint32_t>* out) {
  const unsigned char* p = reinterpret_cast<const unsigned char*>(s.c_str());
  while (*p) {
    uint32_t cp;
    size_t len;
    if (*p < 0x80) {
      cp = *p, len = 1;
    } else if ((*p & 0xE0) == 0xC0) {
      cp = *p & 0x1F, len = 2;
    } else if ((*p & 0xF0) == 0xE0) {
      cp = *p & 0x0F, len = 3;
    } else if ((*p & 0xF8) == 0xF0) {
      cp = *p & 0x07, len = 4;
    } else {
      out->push_back(0xFFFFFFFFu);
      ++p;
      continue;
    }
    size_t k = 1;
    for (; k < len && (p[k] & 0xC0) == 0x80; ++k) cp = (cp << 6) | (p[k] & 0x3F);
    if (k < len) cp = 0xFFFFFFFFu, len = k;
    out->push_back(cp);
    p += len;
  }
}

}  // namespace

// --- 생성 표 ----------------------------------------------------------------

void test_charset_sorted_and_has_printable_ascii() {
  for (int i = 1; i < kFontGlyphCount; ++i) TEST_ASSERT_TRUE(kFontGlyphs[i - 1] < kFontGlyphs[i]);
  for (uint32_t c = 0x20; c <= 0x7E; ++c) TEST_ASSERT_TRUE_MESSAGE(fontHasGlyph(c), "printable ASCII 0x20..0x7E");
  TEST_ASSERT_FALSE(fontHasGlyph(0x1F));
  TEST_ASSERT_FALSE(fontHasGlyph(0x7F));
  TEST_ASSERT_TRUE(fontHasGlyph(0xAC00));   // 가
  TEST_ASSERT_TRUE(fontHasGlyph(0x00B0));   // °
  TEST_ASSERT_FALSE(fontHasGlyph(0xD7A3));  // 힣 (안 씀)
  TEST_ASSERT_FALSE(fontHasGlyph(0x1F600)); // 이모지
}

// 소스 문자열의 모든 글자가 글꼴에 있어야 함 (없으면 tools/font_subset.py 재생성)
void test_all_source_literal_chars_in_font() {
  const std::string root = firmwareRoot();
  TEST_ASSERT_TRUE_MESSAGE(!root.empty(), "firmware root not found from __FILE__");
  std::vector<std::string> files;
  listSources(root + "/src", "src", &files);
  listSources(root + "/lib", "lib", &files);
  TEST_ASSERT_TRUE_MESSAGE(files.size() > 20, "too few source files");

  std::set<uint32_t> seen;
  std::string missing;
  int nonascii = 0;
  for (const auto& f : files) {
    std::string text;
    TEST_ASSERT_TRUE(readFile(f, &text));
    std::vector<std::string> lits;
    literals(text, &lits);
    for (const auto& l : lits) {
      std::vector<uint32_t> cps;
      codepoints(l, &cps);
      for (uint32_t cp : cps) {
        if (cp < 0x7F) continue;  // ASCII는 글꼴에 전부 (위 시험), 제어 문자는 이스케이프로만 나옴
        if (!seen.insert(cp).second) continue;
        ++nonascii;
        if (!fontHasGlyph(cp) && missing.size() < 300) {
          char b[96];
          snprintf(b, sizeof b, "U+%04X (%s) ", static_cast<unsigned>(cp), f.substr(root.size() + 1).c_str());
          missing += b;
        }
      }
    }
  }
  if (!missing.empty()) {
    missing = "glyphs missing from font, run: python tools/font_subset.py : " + missing;
    TEST_FAIL_MESSAGE(missing.c_str());
  }
  TEST_ASSERT_TRUE_MESSAGE(nonascii > 100, "almost no non-ASCII chars found (scanner broken?)");
}

// --- fontSafeText -------------------------------------------------------------

void test_safe_text_keeps_ascii_and_font_hangul() {
  char out[64];
  TEST_ASSERT_EQUAL(13, fontSafeText(out, sizeof out, "MyHome-2.4G_5"));
  TEST_ASSERT_EQUAL_STRING("MyHome-2.4G_5", out);
  fontSafeText(out, sizeof out, "설정 · 25°C");  // 글꼴에 있는 글자
  TEST_ASSERT_EQUAL_STRING("설정 · 25°C", out);
  fontSafeText(out, sizeof out, "");
  TEST_ASSERT_EQUAL_STRING("", out);
  fontSafeText(out, sizeof out, nullptr);
  TEST_ASSERT_EQUAL_STRING("", out);
}

void test_safe_text_replaces_missing_glyphs() {
  char out[64];
  fontSafeText(out, sizeof out, "Caf\xC3\xA9 \xE4\xB8\xAD\xE6\x96\x87");  // "Café 中文": é·中·文 없음
  TEST_ASSERT_EQUAL_STRING("Caf? ??", out);
  fontSafeText(out, sizeof out, "\xED\x9E\xA3\xEC\xA7\x91");  // "힣집": 힣은 없음, 집은 있음
  TEST_ASSERT_EQUAL_STRING("?\xEC\xA7\x91", out);
  fontSafeText(out, sizeof out, "a\xF0\x9F\x98\x80" "b");  // 이모지 (U+FFFF 넘음)
  TEST_ASSERT_EQUAL_STRING("a?b", out);
  fontSafeText(out, sizeof out, "a\tb\x7F" "c");  // 제어 문자
  TEST_ASSERT_EQUAL_STRING("a?b?c", out);
}

void test_safe_text_broken_utf8() {
  char out[64];
  fontSafeText(out, sizeof out, "a\x80\xBF" "b");  // 이어짐 바이트만
  TEST_ASSERT_EQUAL_STRING("a??b", out);
  fontSafeText(out, sizeof out, "ab\xEA\xB0");  // 끝에서 잘린 3바이트 글자 (SSID 32바이트 자르기)
  TEST_ASSERT_EQUAL_STRING("ab??", out);
  fontSafeText(out, sizeof out, "\xC0\xAF");  // 너무 긴 표현 ('/')
  TEST_ASSERT_EQUAL_STRING("??", out);
  fontSafeText(out, sizeof out, "\xED\xA0\x80");  // 대리 쌍 U+D800
  TEST_ASSERT_EQUAL_STRING("???", out);
  fontSafeText(out, sizeof out, "\xE9t\xE9");  // Latin-1 바이트
  TEST_ASSERT_EQUAL_STRING("?t?", out);
}

void test_safe_text_truncates_on_char_boundary() {
  char out[6];
  // "가나다" = 9바이트. 5바이트 칸이면 "가"(3)까지만, 다음 글자를 반만 넣지 않음
  TEST_ASSERT_EQUAL(3, fontSafeText(out, sizeof out, "\xEA\xB0\x80\xEB\x82\x98\xEB\x8B\xA4"));
  TEST_ASSERT_EQUAL_STRING("\xEA\xB0\x80", out);
  char one[1] = {'x'};
  TEST_ASSERT_EQUAL(0, fontSafeText(one, sizeof one, "abc"));
  TEST_ASSERT_EQUAL('\0', one[0]);
  TEST_ASSERT_EQUAL(0, fontSafeText(one, 0, "abc"));
  // SSID 최대 32바이트 → char[33]에 그대로
  char ssid[33];
  const char* s32 = "0123456789abcdef0123456789abcdef";
  TEST_ASSERT_EQUAL(32, fontSafeText(ssid, sizeof ssid, s32));
  TEST_ASSERT_EQUAL_STRING(s32, ssid);
}

// 글자 폭 (efont 고정폭: 한글 px, ASCII·기호 px/2). 문구 넘침 검사용
void test_text_width_px() {
  TEST_ASSERT_EQUAL(35, textWidthPx("PM2.5", 14));
  TEST_ASSERT_EQUAL(28, textWidthPx("\xEC\x98\xA8\xEB\x8F\x84", 14));  // "온도"
  TEST_ASSERT_EQUAL(7, textWidthPx("\xC2\xB7", 14));                   // "·"
  TEST_ASSERT_EQUAL(7, textWidthPx("\xE2\x80\xA6", 14));               // "…"
  TEST_ASSERT_EQUAL(0, textWidthPx(nullptr, 14));
}

// 긴 SSID: 칸(172px)에 맞게 자르고 "…" (Wi-Fi 화면)
void test_fit_text_ellipsis() {
  char out[40];
  fitText(out, sizeof out, "short", 14, 172);
  TEST_ASSERT_EQUAL_STRING("short", out);
  const char* ssid = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345";  // 32자 = 224px
  fitText(out, sizeof out, ssid, 14, 172);
  TEST_ASSERT_TRUE(textWidthPx(out, 14) <= 172);
  TEST_ASSERT_EQUAL_STRING("ABCDEFGHIJKLMNOPQRSTUVW\xE2\x80\xA6", out);  // 23자 + "…" = 168px
  // 한글은 글자 경계에서 자름 ("가나다라" 56px → 40px 칸: "가나" 28 + "…" 7)
  fitText(out, sizeof out, "\xEA\xB0\x80\xEB\x82\x98\xEB\x8B\xA4\xEB\x9D\xBC", 14, 40);
  TEST_ASSERT_EQUAL_STRING("\xEA\xB0\x80\xEB\x82\x98\xE2\x80\xA6", out);
  // 버퍼가 작아도 UTF-8 중간에서 끊지 않음
  char tiny[5];
  fitText(tiny, sizeof tiny, "\xEA\xB0\x80\xEB\x82\x98\xEB\x8B\xA4", 14, 20);
  TEST_ASSERT_TRUE(strlen(tiny) == 0 || strlen(tiny) == 3);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_charset_sorted_and_has_printable_ascii);
  RUN_TEST(test_all_source_literal_chars_in_font);
  RUN_TEST(test_safe_text_keeps_ascii_and_font_hangul);
  RUN_TEST(test_safe_text_replaces_missing_glyphs);
  RUN_TEST(test_safe_text_broken_utf8);
  RUN_TEST(test_safe_text_truncates_on_char_boundary);
  RUN_TEST(test_text_width_px);
  RUN_TEST(test_fit_text_ellipsis);
  return UNITY_END();
}
