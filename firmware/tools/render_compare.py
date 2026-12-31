#!/usr/bin/env python3
"""화면 그림 픽셀 비교 (리팩토링 0단계, docs/refactoring-plan.md): pio test -e render가 만든 .pio/render/*.png를
기준(tools/baseline/render.json, 그림마다 크기 + 픽셀 SHA-256)과 비교.

  pio test -e render && python tools/render_compare.py           다르면 실패 (다른 그림 이름 출력)
  python tools/render_compare.py --update                         기준을 지금 그림으로 (화면을 일부러 바꿨을 때만)
  python tools/render_compare.py --against <폴더>                 다른 폴더의 PNG와 픽셀 단위로 비교 (다른 픽셀 수·범위)

PNG 해석은 표준 라이브러리만 씀 (8비트, 비월 없음: LovyanGFX createPng 출력)
"""
import argparse
import hashlib
import json
import os
import struct
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RENDER = os.path.join(ROOT, ".pio", "render")
BASELINE = os.path.join(ROOT, "tools", "baseline", "render.json")
CHANNELS = {0: 1, 2: 3, 4: 2, 6: 4}


def decode(path):
    """(가로, 세로, 채널, 픽셀 바이트)"""
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(path + ": PNG 아님")
    pos, idat, w = 8, [], None
    while pos < len(data):
        n, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        pos += 12 + n
        if kind == b"IHDR":
            w, h, depth, ctype, _, _, inter = struct.unpack(">IIBBBBB", body)
            if depth != 8 or inter != 0 or ctype not in CHANNELS:
                raise ValueError("%s: 지원 안 하는 PNG (깊이 %d, 형식 %d, 비월 %d)" % (path, depth, ctype, inter))
            ch = CHANNELS[ctype]
        elif kind == b"IDAT":
            idat.append(body)
        elif kind == b"IEND":
            break
    raw = zlib.decompress(b"".join(idat))
    stride = w * ch
    out = bytearray(stride * h)
    prev = bytearray(stride)
    p = 0
    for y in range(h):
        ft = raw[p]
        line = bytearray(raw[p + 1:p + 1 + stride])
        p += 1 + stride
        for x in range(stride):
            a = line[x - ch] if x >= ch else 0
            b = prev[x]
            c = prev[x - ch] if x >= ch else 0
            if ft == 1:
                line[x] = (line[x] + a) & 255
            elif ft == 2:
                line[x] = (line[x] + b) & 255
            elif ft == 3:
                line[x] = (line[x] + ((a + b) >> 1)) & 255
            elif ft == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        out[y * stride:(y + 1) * stride] = line
        prev = line
    return w, h, ch, bytes(out)


def shots(folder):
    return sorted(f[:-4] for f in os.listdir(folder) if f.endswith(".png") and f != "all.png")


def fingerprint(folder):
    res = {}
    for name in shots(folder):
        w, h, ch, px = decode(os.path.join(folder, name + ".png"))
        res[name] = {"w": w, "h": h, "sha256": hashlib.sha256(bytes([ch]) + px).hexdigest()}
    return res


def against(other):
    bad = same = 0
    mine, theirs = set(shots(RENDER)), set(shots(other))
    for name in sorted(mine ^ theirs):
        print("한쪽에만 있음: " + name)
        bad += 1
    for name in sorted(mine & theirs):
        a = decode(os.path.join(RENDER, name + ".png"))
        b = decode(os.path.join(other, name + ".png"))
        if a[:3] != b[:3]:
            print("%s: 크기 다름 %s / %s" % (name, a[:3], b[:3]))
            bad += 1
            continue
        if a[3] == b[3]:
            same += 1
            continue
        w, ch = a[0], a[2]
        diff = [i // ch for i in range(0, len(a[3]), ch) if a[3][i:i + ch] != b[3][i:i + ch]]
        xs, ys = [i % w for i in diff], [i // w for i in diff]
        print("%s: 다른 픽셀 %d개, x %d~%d, y %d~%d" % (name, len(diff), min(xs), max(xs), min(ys), max(ys)))
        bad += 1
    print("같음 %d장, 다름 %d" % (same, bad))
    return 1 if bad else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--update", action="store_true")
    ap.add_argument("--against")
    a = ap.parse_args()
    if not os.path.isdir(RENDER) or not shots(RENDER):
        print("그림 없음: 먼저 pio test -e render")
        return 2
    if a.against:
        return against(a.against)
    now = fingerprint(RENDER)
    if a.update:
        os.makedirs(os.path.dirname(BASELINE), exist_ok=True)
        with open(BASELINE, "w", encoding="utf-8", newline="\n") as f:
            json.dump(now, f, indent=1, sort_keys=True)
            f.write("\n")
        print("기준 저장: %d장 → %s" % (len(now), os.path.relpath(BASELINE, ROOT)))
        return 0
    with open(BASELINE, encoding="utf-8") as f:
        base = json.load(f)
    bad = [n for n in sorted(set(base) | set(now)) if base.get(n) != now.get(n)]
    for n in bad:
        print("다름: %s%s" % (n, "" if n in now else " (그림 없음)" if n in base else " (기준에 없음)"))
    print("그림 %d장, 기준 %d장, 다름 %d장" % (len(now), len(base), len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
