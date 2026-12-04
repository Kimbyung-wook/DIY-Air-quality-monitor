"""실물 펌웨어가 쓰는 글꼴(LovyanGFX의 efontKR, FreeSansBold12·18·24pt7b)에서 시뮬레이터에 필요한 글자만 뽑아
docs/ui/fonts.js로 저장. 시뮬레이터가 이 비트맵으로 글자를 그려 실물 TFT와 같은 픽셀이 나오게 한다.

실행: python docs/ui/gen_fonts.py   (firmware/.pio/libdeps/esp32s3/LovyanGFX 필요 → pio run -e esp32s3 한 번)
- efont: u8g2 글꼴 형식 (런 길이 압축 비트맵). 저작권 /efont/ (BSD 형식, LovyanGFX Fonts/efont/COPYRIGHT.txt)
- FreeSansBold: Adafruit GFX 글꼴 형식 (GNU FreeFont, GPL + 글꼴 예외)
- 글자 목록: ASCII 32~126 + simulator.html에 나오는 ASCII 밖 글자
- 펌웨어는 efontKR 서브셋만 넣음 (DEC-UI-34, firmware/tools/font_subset.py). 서브셋 글자 목록
  (firmware/lib/ui/font_charset.h)을 LCD_FW_CHARSET으로 넘겨, 시뮬레이터가 서브셋 밖 글자를 기기처럼 '?'로 그림
  → 펌웨어 글꼴을 재생성하면 이것도 다시 실행
"""
import json
import pathlib
import re

HERE = pathlib.Path(__file__).resolve().parent
LGFX = HERE.parent.parent / "firmware/.pio/libdeps/esp32s3/LovyanGFX/src/lgfx/Fonts"
EFONT_C = LGFX / "efont/lgfx_efont_kr.c"
GFX = {"sansb12": LGFX / "GFXFF/FreeSansBold12pt7b.h", "sansb18": LGFX / "GFXFF/FreeSansBold18pt7b.h", "sansb24": LGFX / "GFXFF/FreeSansBold24pt7b.h"}
EFONTS = ["10", "10_b", "12", "12_b", "14", "14_b", "16", "16_b", "24", "24_b"]


def c_string_bytes(body):
    """C 문자열 리터럴들("..." "...")을 바이트로."""
    out = bytearray()
    for lit in re.findall(r'"((?:[^"\\]|\\.)*)"', body, re.S):
        i = 0
        while i < len(lit):
            ch = lit[i]
            if ch != "\\":
                out += ch.encode("latin-1"); i += 1; continue
            n = lit[i + 1]
            if n in "01234567":
                m = re.match(r"[0-7]{1,3}", lit[i + 1:]).group()
                out.append(int(m, 8) & 255); i += 1 + len(m)
            elif n == "x":
                m = re.match(r"[0-9a-fA-F]+", lit[i + 2:]).group()
                out.append(int(m, 16) & 255); i += 2 + len(m)
            else:
                out.append({"n": 10, "t": 9, "r": 13, "a": 7, "b": 8, "f": 12, "v": 11}.get(n, ord(n))); i += 2
    return bytes(out)


class Bits:
    def __init__(self, data, pos):
        self.d, self.p, self.b = data, pos, 0

    def u(self, cnt):
        val = self.d[self.p] >> self.b
        end = self.b + cnt
        if end >= 8:
            self.p += 1
            val |= self.d[self.p] << (8 - self.b)
            end -= 8
        self.b = end
        return val & ((1 << cnt) - 1)

    def s(self, cnt):
        return self.u(cnt) - (1 << (cnt - 1))


def u8g2_font(data, chars):
    h = data[:23]
    info = dict(bp0=h[2], bp1=h[3], bw=h[4], bh=h[5], bx=h[6], by=h[7], bd=h[8],
                ascent=h[13] - 256 if h[13] > 127 else h[13], descent=h[14] - 256 if h[14] > 127 else h[14])
    uni_start = 23 + (h[21] << 8 | h[22])
    glyph_pos = {}
    p = 23  # ASCII 구역: [코드 1][크기 1][비트]
    while data[p + 1] != 0:
        glyph_pos[data[p]] = p + 2
        p += data[p + 1]
    p = uni_start + (data[uni_start] << 8 | data[uni_start + 1])  # 찾기 표 건너뛰기
    while True:
        e = data[p] << 8 | data[p + 1]
        if e == 0:
            break
        glyph_pos.setdefault(e, p + 3)
        p += data[p + 2]
    glyphs, missing = {}, []
    for ch in chars:
        cp = ord(ch)
        if cp not in glyph_pos:
            missing.append(ch); continue
        b = Bits(data, glyph_pos[cp])
        w, hh = b.u(info["bw"]), b.u(info["bh"])
        x, y, dx = b.s(info["bx"]), b.s(info["by"]), b.s(info["bd"])
        px = [0] * (w * hh)
        cx = cy = 0

        def run(n, v):
            nonlocal cx, cy
            for _ in range(n):
                if cy >= hh:
                    return
                if v:
                    px[cy * w + cx] = 1
                cx += 1
                if cx >= w:
                    cx = 0; cy += 1

        if w and hh:
            while cy < hh:
                a, c = b.u(info["bp0"]), b.u(info["bp1"])
                while True:
                    run(a, 0); run(c, 1)
                    if b.u(1) == 0:
                        break
        # 위치: 왼쪽 = 펜 x + x, 위 = 기준선 - (h + y)
        glyphs[ch] = [w, hh, x, -(hh + y), dx, "".join(map(str, px))]
    sb = lambda v: v - 256 if v > 127 else v
    return {"ascent": info["ascent"], "descent": info["descent"], "maxh": h[10], "yoff": sb(h[12]),
            "glyphs": glyphs}, missing


def gfx_font(text, chars):
    bm = bytes(int(v, 16) for v in re.findall(r"0x([0-9A-Fa-f]{2})", text.split("Glyphs[]")[0]))
    rows = re.findall(r"\{\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(-?\d+),\s*(-?\d+)\s*\}", text.split("Glyphs[]")[1])
    first, last, yadv = map(lambda s: int(s, 0), re.search(r"(0x[0-9A-Fa-f]+),\s*(0x[0-9A-Fa-f]+),\s*(\d+)\s*\};", text).groups())
    glyphs = {}
    for ch in chars:
        cp = ord(ch)
        if not first <= cp <= last:
            continue
        off, w, h, adv, xo, yo = map(int, rows[cp - first])
        bits = "".join(str(bm[off + (i >> 3)] >> (7 - (i & 7)) & 1) for i in range(w * h))
        glyphs[ch] = [w, h, xo, yo, adv, bits]
    asc = -int(rows[ord("0") - first][5])  # 숫자 높이
    return {"ascent": asc, "descent": 0, "maxh": asc, "yoff": 0, "yAdvance": yadv, "glyphs": glyphs}


def pack(bits):
    """'0101…' → 16진 문자열 (앞 비트가 MSB)."""
    bits += "0" * (-len(bits) % 8)
    return "".join("%02x" % int(bits[i:i + 8], 2) for i in range(0, len(bits), 8))


def main():
    sim = (HERE / "simulator.html").read_text(encoding="utf-8")
    chars = sorted({chr(c) for c in range(32, 127)} | {c for c in sim if ord(c) > 126})
    src = EFONT_C.read_text(encoding="latin-1")
    fonts, report = {}, {}
    for name in EFONTS:
        m = re.search(r'lgfx_efont_kr_%s\[(\d+)\]\s*=\s*((?:\s*"(?:[^"\\]|\\.)*")+)\s*;' % name, src, re.S)
        data = c_string_bytes(m.group(2)) + b"\0\0"  # C 문자열 끝의 NUL = 마지막 글리프 0x0000 끝표시
        assert len(data) + 1 >= int(m.group(1)), (name, len(data), m.group(1))
        f, missing = u8g2_font(data, chars)
        fonts["kr" + name] = f
        report["kr" + name] = "".join(missing)
    for name, path in GFX.items():
        fonts[name] = gfx_font(path.read_text(encoding="latin-1"), [chr(c) for c in range(32, 127)])
    for f in fonts.values():
        for g in f["glyphs"].values():
            g[5] = pack(g[5])
    charset_h = (HERE.parent.parent / "firmware/lib/ui/font_charset.h").read_text(encoding="utf-8")
    fw_chars = "".join(chr(int(v, 16)) for v in re.findall(r"0x([0-9A-F]{4})", charset_h.split("kFontGlyphs")[-1])
                       if int(v, 16) > 126)
    out = HERE / "fonts.js"
    out.write_text("// 생성 파일: docs/ui/gen_fonts.py (LovyanGFX efontKR, FreeSansBold12/18/24pt7b 비트맵 일부)\n"
                   "// efont 저작권 (c) /efont/ The Electronic Font Open Laboratory (BSD 형식), FreeSans: GNU FreeFont\n"
                   "window.LCD_FONTS = " + json.dumps(fonts, ensure_ascii=False, separators=(",", ":")) + ";\n"
                   "window.LCD_FONTS_MISSING = " + json.dumps(report, ensure_ascii=False) + ";\n"
                   "// 펌웨어 글꼴 서브셋(DEC-UI-34)에 든 ASCII 밖 글자 (firmware/lib/ui/font_charset.h)\n"
                   "window.LCD_FW_CHARSET = " + json.dumps(fw_chars, ensure_ascii=False) + ";\n", encoding="utf-8")
    print(out.name, f"{out.stat().st_size // 1024} KB", "글자", len(chars))
    for k, v in report.items():
        print(k, "없는 글자:", v if v.strip() else "(없음)")


if __name__ == "__main__":
    main()
