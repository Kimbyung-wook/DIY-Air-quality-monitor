#!/usr/bin/env python3
"""한글 글꼴 서브셋 생성 (리팩토링 2단계, DEC-UI-34).

LovyanGFX 1.3.0의 efontKR(u8g2 글꼴 형식, 약 8,300자)에서 펌웨어가 실제로 쓰는 글자만 뽑아
같은 u8g2 형식으로 다시 만든다. 글리프 비트열은 원본 그대로 복사하므로 픽셀은 원본과 같다.

글자 목록 = ASCII 출력 가능 전체(0x20~0x7E)
          + firmware/src (src/bringup 제외)·firmware/lib 소스의 문자열·문자 리터럴에 나오는 ASCII 밖 글자
            (주석은 빼고, raw 문자열 R"(...)"은 포함. 시험 test/test_font가 같은 규칙으로 다시 검사)
없는 글자: 글리프 코드 0번에 '?' 모양을 넣어 둔다. LovyanGFX는 글꼴에 없는 글자(와 U+FFFF 넘는 글자)를
          코드 0으로 바꿔 그리므로, 서브셋 밖 글자(외국어 SSID 등)는 상자 대신 '?'로 보인다.

만드는 파일 (직접 고치지 말 것, 이 스크립트로 재생성):
  src/display/fonts/aq_font_kr.h / aq_font_kr.cpp   글꼴 데이터 5종 + lgfx::U8g2font 객체 (aqfont::kr12 …)
  lib/ui/font_charset.h                            글꼴에 든 코드 포인트 표 (native 시험·ui::fontSafeText용)

사용 (firmware 폴더에서):
  python tools/font_subset.py            # 재생성
  python tools/font_subset.py --check    # 생성 파일이 소스와 맞는지만 확인 (다르면 종료 코드 1)
  옵션: --efont PATH  (lgfx_efont_kr.c 경로. 없으면 .pio/libdeps/*/LovyanGFX 에서 찾음 → pio run -e esp32 한 번 필요)
빌드 전 자동 확인: platformio.ini env:esp32·esp32s3(와 이를 extends 하는 env)의 extra_scripts = pre:tools/pio_font_check.py 가
  빌드마다 --check 를 돌려, 새 글자가 있으면 자동 재생성(바뀐 글꼴 파일은 커밋할 것), 원본에도 없는 글자면 빌드 중단.
bring-up 프로그램(src/bringup/)은 원본 efontKR을 그대로 쓴다 (진단용, 서브셋 대상 아님).
"""
import argparse
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FW = os.path.dirname(HERE)

# 서브셋으로 만드는 글꼴 (원본 이름 접미사 → 생성 이름). 펌웨어가 쓰는 것만 (draw_util.h, screens.cpp, main.cpp)
FONTS = ["12", "14", "16"]  # 10은 2026-12-05 뺌, 굵게(12_b·14_b)도 같은 날 뺌 (DEC-UI-41)
SCAN_DIRS = ["src", "lib"]
# src/st: exp/st-sdk24 SmartThings 직접 연결의 시리얼 전용 문구 (화면에 안 나옴 → 글꼴에 넣지 않음, 기존 env 크기 그대로)
SCAN_EXCLUDE = [os.path.join("src", "bringup"), os.path.join("src", "st"), os.path.join("src", "display", "fonts"),
                os.path.join("lib", "ui", "font_charset.h")]
SCAN_EXT = (".cpp", ".h", ".c", ".hpp", ".inl")
OUT_H = os.path.join(FW, "src", "display", "fonts", "aq_font_kr.h")
OUT_CPP = os.path.join(FW, "src", "display", "fonts", "aq_font_kr.cpp")
OUT_CHARSET = os.path.join(FW, "lib", "ui", "font_charset.h")
LUT_BLOCK = 32  # 유니코드 찾기 표 한 칸에 넣는 글리프 수 (찾기 속도용)
BS = "\\"


# --- 소스에서 글자 모으기 ---------------------------------------------------------

def literals(text):
    """C/C++ 소스에서 주석을 빼고 문자열·문자 리터럴 본문을 돌려줌. test/test_font와 같은 규칙."""
    out = []
    i, n = 0, len(text)
    while i < n:
        if text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
            continue
        if text.startswith("/*", i):
            j = text.find("*/", i + 2)
            i = n if j < 0 else j + 2
            continue
        c = text[i]
        if c == "R" and text.startswith('R"', i):
            m = re.match(r'R"([^()\\\s]{0,16})\(', text[i:])
            if m:
                close = ")" + m.group(1) + '"'
                j = text.find(close, i + m.end())
                j = n if j < 0 else j
                out.append(text[i + m.end():j])
                i = j + len(close)
                continue
        if c == '"' or c == "'":
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == BS else 1
            out.append(text[i + 1:j])
            i = j + 1
            continue
        i += 1
    return out


def source_files():
    files = []
    for d in SCAN_DIRS:
        for dp, _, fn in os.walk(os.path.join(FW, d)):
            for f in fn:
                p = os.path.join(dp, f)
                rel = os.path.relpath(p, FW)
                if f.endswith(SCAN_EXT) and not any(rel == x or rel.startswith(x + os.sep) for x in SCAN_EXCLUDE):
                    files.append(p)
    return sorted(files)


def collect():
    """{코드 포인트: 처음 나온 파일} (ASCII 출력 가능 전체 포함)."""
    cps = {cp: "(ASCII)" for cp in range(0x20, 0x7F)}
    for p in source_files():
        with open(p, encoding="utf-8") as f:
            text = f.read()
        for lit in literals(text):
            for ch in lit:
                cp = ord(ch)
                if cp > 0x7E and cp not in cps:
                    cps[cp] = os.path.relpath(p, FW).replace(os.sep, "/")
    return cps


# --- u8g2 글꼴 읽기·쓰기 ----------------------------------------------------------

def c_string_bytes(body):
    out = bytearray()
    for lit in re.findall(r'"((?:[^"\\]|\\.)*)"', body):
        i = 0
        while i < len(lit):
            ch = lit[i]
            if ch != BS:
                out.append(ord(ch))
                i += 1
                continue
            nx = lit[i + 1]
            if nx in "01234567":
                m = re.match(r"[0-7]{1,3}", lit[i + 1:]).group()
                out.append(int(m, 8) & 255)
                i += 1 + len(m)
            elif nx == "x":
                m = re.match(r"[0-9a-fA-F]+", lit[i + 2:]).group()
                out.append(int(m, 16) & 255)
                i += 2 + len(m)
            else:
                out.append({"n": 10, "t": 9, "r": 13, "a": 7, "b": 8, "f": 12, "v": 11}.get(nx, ord(nx)))
                i += 2
    return bytes(out)


def find_efont(arg):
    if arg:
        return arg
    pats = [os.path.join(FW, ".pio", "libdeps", "*", "LovyanGFX", "src", "lgfx", "Fonts", "efont", "lgfx_efont_kr.c")]
    for pat in pats:
        hits = sorted(glob.glob(pat))
        if hits:
            return hits[0]
    sys.exit("lgfx_efont_kr.c 없음: pio run -e esp32 를 한 번 실행해 LovyanGFX 1.3.0을 받거나 --efont 로 경로를 주세요")


def load_fonts(path):
    with open(path, encoding="latin-1") as f:
        src = f.read()
    fonts = {}
    for name in FONTS:
        m = re.search(r"lgfx_efont_kr_%s\[(\d+)\]\s*=\s*((?:\s*\"(?:[^\"\\]|\\.)*\")+)\s*;" % name, src)
        if not m:
            sys.exit("원본에 lgfx_efont_kr_%s 없음" % name)
        data = c_string_bytes(m.group(2)) + b"\0"  # 배열 끝 NUL (선언 크기에 포함)
        if len(data) != int(m.group(1)):
            sys.exit("lgfx_efont_kr_%s 크기 불일치 %d != %s" % (name, len(data), m.group(1)))
        fonts[name] = data
    return fonts


def parse_u8g2(data):
    """(헤더 23바이트, {코드: 글리프 비트열(코드·크기 바이트 뺀 것)})."""
    header = data[:23]
    glyphs = {}
    p = 23
    while data[p + 1] != 0:  # 8비트 구역: [코드][크기][비트열]
        glyphs.setdefault(data[p], data[p + 2:p + data[p + 1]])
        p += data[p + 1]
    lut = 23 + (header[21] << 8 | header[22])
    q = lut
    while True:  # 찾기 표: [다음 칸까지 거리 2][칸의 마지막 코드 2] … 마지막 코드 0xFFFF
        e = data[q + 2] << 8 | data[q + 3]
        q += 4
        if e == 0xFFFF:
            break
    p = lut + (data[lut] << 8 | data[lut + 1])
    while True:  # 유니코드 구역: [코드 2][크기][비트열], 코드 0 = 끝
        e = data[p] << 8 | data[p + 1]
        if e == 0:
            break
        glyphs.setdefault(e, data[p + 3:p + data[p + 2]])
        p += data[p + 2]
    return header, glyphs


def build_u8g2(header, glyphs, cps):
    """cps(정렬된 코드 목록)만 넣은 u8g2 글꼴. 코드 0 = '?' 모양 (없는 글자 대신)."""
    low = [(0, glyphs[ord("?")])] + [(c, glyphs[c]) for c in cps if c < 0x100]
    high = [(c, glyphs[c]) for c in cps if c >= 0x100]
    body = bytearray()
    pos_A = pos_a = None
    for c, g in low:
        if pos_A is None and c >= ord("A"):
            pos_A = len(body)
        if pos_a is None and c >= ord("a"):
            pos_a = len(body)
        assert len(g) + 2 <= 255
        body += bytes([c, len(g) + 2]) + g
    body += b"\0\0"
    pos_uni = len(body)
    blocks = [high[i:i + LUT_BLOCK] for i in range(0, len(high), LUT_BLOCK)] or [[]]
    block_bytes = []
    for b in blocks:
        bb = bytearray()
        for c, g in b:
            assert len(g) + 3 <= 255
            bb += bytes([c >> 8, c & 255, len(g) + 3]) + g
        block_bytes.append(bb)
    lut = bytearray()
    prev = 4 * len(blocks)  # 첫 칸 거리 = 찾기 표 시작 → 첫 블록
    for k, b in enumerate(blocks):
        last = 0xFFFF if k == len(blocks) - 1 else b[-1][0]
        lut += bytes([prev >> 8, prev & 255, last >> 8, last & 255])
        prev = len(block_bytes[k])
    body += lut
    for bb in block_bytes:
        body += bb
    body += b"\0\0"  # 유니코드 구역 끝 (코드 0)
    for v in (pos_A, pos_a, pos_uni):
        assert v is not None and v < 0x10000
    h = bytearray(header)
    h[0] = min(255, len(low) + len(high))
    h[17:19] = bytes([pos_A >> 8, pos_A & 255])
    h[19:21] = bytes([pos_a >> 8, pos_a & 255])
    h[21:23] = bytes([pos_uni >> 8, pos_uni & 255])
    return bytes(h) + bytes(body)


# --- 파일 만들기 ------------------------------------------------------------------

GEN_NOTE = ("// 자동 생성 파일: firmware/tools/font_subset.py — 직접 고치지 말 것.\n"
            "// 재생성: cd firmware && python tools/font_subset.py   (확인만: --check)\n")


def chars_comment(cps):
    s = "".join(chr(c) for c in cps if c > 0x7E)
    return "\n".join("//   " + s[i:i + 60] for i in range(0, len(s), 60))


def render(cps, fonts_out, origin):
    nonascii = [c for c in cps if c > 0x7E]
    h = [GEN_NOTE,
         "// LovyanGFX 1.3.0 efontKR(u8g2 형식)에서 펌웨어가 쓰는 글자 %d자(ASCII 95 + 그 밖 %d)만 뽑은 서브셋 (DEC-UI-34).\n"
         % (len(cps), len(nonascii)),
         "// 글꼴 저작권: (c) 2000-2003 /efont/ The Electronic Font Open Laboratory (BSD 형식, LovyanGFX Fonts/efont/COPYRIGHT.txt)\n",
         "// 없는 글자는 코드 0 글리프('?')로 그려짐 (LovyanGFX가 없는 글자를 코드 0으로 바꿈).\n",
         "#pragma once\n\n#include <stdint.h>\n\n#include <LovyanGFX.hpp>\n\n",
         "extern \"C\" {\n"]
    for name in FONTS:
        h.append("extern const uint8_t aq_efont_kr_sub_%s[%d];\n" % (name, len(fonts_out[name])))
    h.append("}\n\nnamespace aqfont {\n")
    for name in FONTS:
        h.append("extern const lgfx::U8g2font kr%s;  // efontKR_%s 서브셋\n" % (name, name))
    h.append("}  // namespace aqfont\n")

    c = [GEN_NOTE,
         "// 글자 목록 (ASCII 0x20~0x7E 밖):\n", chars_comment(cps), "\n",
         "#include \"aq_font_kr.h\"\n\n",
         "#if defined(ARDUINO) && !defined(PROGMEM)\n#include <pgmspace.h>\n#endif\n#ifndef PROGMEM\n#define PROGMEM\n#endif\n\n"]
    for name in FONTS:
        d = fonts_out[name]
        c.append("// efontKR_%s: 원본 %d B → %d B\n" % (name, origin[name], len(d)))
        c.append("extern \"C\" const uint8_t aq_efont_kr_sub_%s[%d] PROGMEM = {\n" % (name, len(d)))
        for i in range(0, len(d), 24):
            c.append("  " + ",".join("0x%02x" % b for b in d[i:i + 24]) + ",\n")
        c.append("};\n\n")
    c.append("namespace aqfont {\n")
    for name in FONTS:
        c.append("const lgfx::U8g2font kr%s = {aq_efont_kr_sub_%s};\n" % (name, name))
    c.append("}  // namespace aqfont\n")

    s = [GEN_NOTE,
         "// 화면 한글 글꼴(src/display/fonts/aq_font_kr.*)에 든 코드 포인트 (오름차순). 코드 0('?' 대체 글리프)은 뺌.\n",
         "// test/test_font가 소스 문자열의 모든 글자가 여기 있는지 검사하고, ui::fontSafeText가 없는 글자를 '?'로 바꿀 때 씀.\n",
         "#pragma once\n\n#include <stdint.h>\n\nnamespace ui {\n\n",
         "constexpr int kFontGlyphCount = %d;\n" % len(cps),
         "constexpr uint16_t kFontGlyphs[kFontGlyphCount] = {\n"]
    for i in range(0, len(cps), 12):
        s.append("    " + ", ".join("0x%04X" % v for v in cps[i:i + 12]) + ",\n")
    s.append("};\n\n}  // namespace ui\n")
    return {OUT_H: "".join(h), OUT_CPP: "".join(c), OUT_CHARSET: "".join(s)}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--check", action="store_true", help="생성 파일이 최신인지만 확인")
    ap.add_argument("--efont", help="lgfx_efont_kr.c 경로")
    a = ap.parse_args()

    found = collect()
    fonts = load_fonts(find_efont(a.efont))
    parsed = {n: parse_u8g2(d) for n, d in fonts.items()}
    missing = {cp: src for cp, src in found.items() if any(cp not in g for _, g in parsed.values())}
    if missing:
        for cp, src in sorted(missing.items()):
            print("efontKR에 없는 글자 U+%04X '%s' (%s): 다른 글자로 바꿀 것" % (cp, chr(cp), src), file=sys.stderr)
        return 1
    cps = sorted(found)
    out = {n: build_u8g2(h, g, cps) for n, (h, g) in parsed.items()}
    files = render(cps, out, {n: len(d) for n, d in fonts.items()})

    stale = []
    for path, text in files.items():
        old = None
        if os.path.exists(path):
            with open(path, encoding="utf-8", newline="") as f:
                old = f.read()
        if old != text:
            stale.append(path)
            if not a.check:
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, "w", encoding="utf-8", newline="\n") as f:
                    f.write(text)
    total_old = sum(len(d) for d in fonts.values())
    total_new = sum(len(d) for d in out.values())
    print("글자 %d자 (ASCII 95 + 그 밖 %d), 글꼴 %d종 %d B → %d B"
          % (len(cps), len(cps) - 95, len(FONTS), total_old, total_new))
    if a.check:
        for p in stale:
            print("최신 아님: %s → python tools/font_subset.py 로 재생성" % os.path.relpath(p, FW), file=sys.stderr)
        return 1 if stale else 0
    for p in stale:
        print("갱신:", os.path.relpath(p, FW))
    return 0


if __name__ == "__main__":
    sys.exit(main())
