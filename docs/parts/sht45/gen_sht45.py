# -*- coding: utf-8 -*-
"""sht45 부품 기계 도면 (선만 쓰는 흑백 도면: 정면도·측면도 2·등각도·치수·출처 표) + README.md.

실행: python docs/parts/sht45/gen_sht45.py
  → docs/parts/sht45/sht45.svg, docs/parts/sht45/README.md

자급식: 다른 생성기·공용 모듈을 import하지 않음 (SVG·치수선 도우미를 이 파일에 복사해 둠).
한 부품을 고쳐도 다른 부품 도면은 바뀌지 않게 하려는 것. 도우미를 고칠 때는 필요한 부품 파일만 고칠 것.

치수 원칙 (docs/parts/README.md):
- 데이터시트·매뉴얼·공식 도면 값이 있으면 그 값만 씀 (실측 병기 안 함)
- 공식 값이 없는 치수만 실측
- 일반 공차 ±0.2 (실물 편차). 케이스 자리·창·구멍은 공식 값 + 여유 0.2
실측이 바뀌면 아래 "치수" 상수만 고쳐 다시 실행.

좌표 (mm): x = 정면도 왼쪽 → 오른쪽 (긴 변), y = 정면도 위 → 아래, z = 아랫면 → 위 (두께).
선: 굵은 실선 = 외형, 가는 실선 = 디테일, 파선 = 숨은선, 일점쇄선 = 중심선, 이점쇄선 = 가정한 외곽.
치수 글자 오른쪽 각주 번호 = 출처 (표기 없음 = 실측 또는 자료(데이터시트·공식 도면), 1) 그림 추정, 2) 사진 추정, 3) 가정 (확인 필요), 4) 해석 (사용자 설명을 치수로), 5) 계산).
"""
import math
import os

# ================================================================ 치수 (상수만 고치면 됨)
PCB_T = 1.6          # 일반 PCB 두께 (부품마다 출처 따로 표시)
TOL = "±0.2"         # 일반 공차 (실물 편차 반영)

# Adafruit SEN6x 브레이크아웃 #6331 / SHT45 #5665 — Adafruit EAGLE 원본 + 판매 사진
BO_L, BO_W, BO_R = 25.4, 17.78, 2.54
BO_HOLE_EDGE, BO_HOLE_D = 2.54, 2.5
BO_QT, BO_QT_IN = (4.95, 6.0, 2.96), 0.7   # STEMMA QT 깊이 × 폭 × 높이, 짧은 변에서 안쪽 (공식 STEP 2026-12-29, ~~4.25 × 7.0, 변에 붙음~~)
BO_GH, BO_GH_IN = (10.75, 4.05), 0.7      # GH 6핀 폭 × 깊이, 긴 변에서 안쪽 (공식 STEP, ~~11 × 4.5, 변에 붙음~~)
BO_HDR_Y, BO_HDR_NAMES = 15.24, ("VIN", "3Vo", "GND", "SCL", "SDA")   # 핀 구멍 줄 y = 반대쪽 변에서 2.54 (공식 STEP 2026-12-29, ~~14.4~~)
SEN6X_T, SHT45_T = 5.9, 4.8
SHT_CHIP, SHT_CHIP_T, SHT_HOLE = 1.5, 0.54, 0.6   # SHT4x DFN (SHT4x 데이터시트 v7.3 p15)
SHT_KEEP = (4.6, 4.4)                     # 열차단 홈 (EAGLE)
SHT_AIR_HOLE = 5.5                        # 보드 공기구멍 약 5.5 (실측 2026-12-05 사용자)

PHOTO = {
    "tft": "lcdwiki.com/2.4inch_SPI_Module_ILI9341_SKU:MSP2402 (MSP2402-009.jpg 뒷면, MSP2402-010.jpg 앞면)",
    "mcu": "mischianti.org/esp32-nodemcu-32s-esp-32s-kit-high-resolution-pinout-datasheet-and-specs (Micro USB 원판 사진, USB-C 판과 다를 수 있음)",
    "sen6x": "cdn-shop.adafruit.com/970x728/6331-04.jpg (adafruit.com/product/6331)",
    "sht45": "cdn-shop.adafruit.com/970x728/5665-01.jpg (adafruit.com/product/5665)",
}


# ================================================================ 선 스타일
K = "#111111"
LW_OUT, LW_DET, LW_THIN = 1.6, 0.9, 0.55
HID = 'stroke-dasharray="4 2.5"'
CEN = 'stroke-dasharray="12 3 2 3"'
PHA = 'stroke-dasharray="12 3 2 3 2 3"'
SUF = {"실측": "", "자료": "", "그림": " 1)", "사진": " 2)", "가정": " 3)", "해석": " 4)", "계산": " 5)", "": ""}
ISO_C = math.cos(math.radians(30))


def tw(s, size):
    return sum(size * (0.95 if ord(ch) > 0x2000 else 0.58) for ch in s)


def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def rrect_d(x, y, w, h, r):
    """모서리 반지름이 각각 다른 사각형 path (r = (왼위, 오위, 오아래, 왼아래))."""
    a, b, c, d = r
    return (f"M{x + a:.2f},{y:.2f} L{x + w - b:.2f},{y:.2f} " + (f"A{b:.2f},{b:.2f} 0 0 1 {x + w:.2f},{y + b:.2f} " if b else "")
            + f"L{x + w:.2f},{y + h - c:.2f} " + (f"A{c:.2f},{c:.2f} 0 0 1 {x + w - c:.2f},{y + h:.2f} " if c else "")
            + f"L{x + d:.2f},{y + h:.2f} " + (f"A{d:.2f},{d:.2f} 0 0 1 {x:.2f},{y + h - d:.2f} " if d else "")
            + f"L{x:.2f},{y + a:.2f} " + (f"A{a:.2f},{a:.2f} 0 0 1 {x + a:.2f},{y:.2f} " if a else "") + "Z")


class Svg:
    def __init__(self):
        self.o = []
        self.w = self.h = 0

    def e(self, s):
        self.o.append(s)

    def text(self, x, y, s, size=12, weight=400, anchor="start", extra="", fill=K):
        self.e(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" font-weight="{weight}" fill="{fill}" '
               f'text-anchor="{anchor}" {extra}>{esc(s)}</text>')

    def rect(self, x, y, w, h, fill="#ffffff", stroke=K, sw=LW_DET, rx=0, extra=""):
        self.e(f'<rect x="{x:.2f}" y="{y:.2f}" width="{w:.2f}" height="{h:.2f}" rx="{rx:.2f}" fill="{fill}" '
               f'stroke="{stroke}" stroke-width="{sw}" {extra}/>')

    def path(self, d, fill="#ffffff", stroke=K, sw=LW_DET, extra=""):
        self.e(f'<path d="{d}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}" stroke-linejoin="round" {extra}/>')

    def line(self, x1, y1, x2, y2, sw=LW_THIN, extra="", stroke=K):
        self.e(f'<line x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}" stroke="{stroke}" stroke-width="{sw}" {extra}/>')

    def circle(self, x, y, r, fill="#ffffff", sw=LW_DET, extra=""):
        self.e(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="{r:.2f}" fill="{fill}" stroke="{K}" stroke-width="{sw}" {extra}/>')

    def ellipse(self, x, y, rx, ry, fill="#ffffff", sw=LW_DET, extra=""):
        self.e(f'<ellipse cx="{x:.2f}" cy="{y:.2f}" rx="{rx:.2f}" ry="{ry:.2f}" fill="{fill}" stroke="{K}" stroke-width="{sw}" {extra}/>')

    def poly(self, pts, fill="#ffffff", sw=LW_DET, extra="", close=True):
        d = " ".join(f"{x:.2f},{y:.2f}" for x, y in pts)
        tag = "polygon" if close else "polyline"
        self.e(f'<{tag} points="{d}" fill="{fill if close else "none"}" stroke="{K}" stroke-width="{sw}" stroke-linejoin="round" {extra}/>')

    def save(self, path):
        head = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{self.w:.0f}" height="{self.h:.0f}" '
                f'viewBox="0 0 {self.w:.0f} {self.h:.0f}">')
        defs = ('<defs><marker id="arr" viewBox="0 0 10 10" refX="9.5" refY="5" markerWidth="8" markerHeight="8" '
                'markerUnits="userSpaceOnUse" orient="auto-start-reverse"><path d="M0,1.5 L10,5 L0,8.5 z" fill="#111"/></marker></defs>'
                '<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}</style>'
                f'<rect x="0" y="0" width="{self.w:.0f}" height="{self.h:.0f}" fill="#ffffff"/>'
                f'<rect x="12" y="12" width="{self.w - 24:.0f}" height="{self.h - 24:.0f}" fill="none" stroke="#111" stroke-width="1.2"/>')
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join([head, defs] + self.o + ["</svg>"]))
        print("wrote", path)


# ---------------------------------------------------------------- 형상
def box(x0, y0, z0, x1, y1, z1, src="실측", lab="", r=0.0, face="top", ls=10, body=False):
    return dict(k="box", x0=x0, y0=y0, z0=z0, x1=x1, y1=y1, z1=z1, src=src, lab=lab, r=r,
                face=face, ls=ls, body=body)


def cyl(cx, cy, r, z0, z1, src="실측", lab="", face="top", ls=10):
    return dict(k="cyl", x0=cx - r, y0=cy - r, x1=cx + r, y1=cy + r, z0=z0, z1=z1, cx=cx, cy=cy, rad=r,
                src=src, lab=lab, face=face, ls=ls)


def hole(cx, cy, r, z0, z1, src="실측", side=True, cl=True):
    return dict(k="hole", cx=cx, cy=cy, rad=r, x0=cx - r, x1=cx + r, y0=cy - r, y1=cy + r, z0=z0, z1=z1,
                src=src, face="top", side=side, cl=cl)


def vent(cx, cy, size, z, face, shape="circle", src="실측"):
    r = size / 2
    return dict(k="vent", cx=cx, cy=cy, rad=r, shape=shape, x0=cx - r, x1=cx + r, y0=cy - r, y1=cy + r,
                z0=z, z1=z, face=face, src=src)


def pins(pts, z0, z1, src="가정", face="top", sq=0.64):
    return dict(k="pins", pts=pts, z0=z0, z1=z1, src=src, face=face, sq=sq,
                x0=min(p[0] for p in pts) - sq / 2, x1=max(p[0] for p in pts) + sq / 2,
                y0=min(p[1] for p in pts) - sq / 2, y1=max(p[1] for p in pts) + sq / 2)


def dash_of(src):
    return PHA if src in ("가정", "해석") else ""


class View:
    """정사영 그림 하나. kind: top / bottom(위에서 비춰 본 아랫면) / front / right / left."""

    def __init__(self, part, kind, ox, oy):
        self.p, self.kind, self.ox, self.oy, self.S = part, kind, ox, oy, part["S"]
        self.xmin, self.xmax, self.ymin, self.ymax, self.zmin, self.zmax = part["bb"]
        S = self.S
        if kind in ("top", "bottom"):
            self.w, self.h = (self.xmax - self.xmin) * S, (self.ymax - self.ymin) * S
        elif kind == "front":
            self.w, self.h = (self.xmax - self.xmin) * S, (self.zmax - self.zmin) * S
        else:
            self.w, self.h = (self.ymax - self.ymin) * S, (self.zmax - self.zmin) * S

    def P(self, x=0.0, y=0.0, z=0.0):
        S = self.S
        if self.kind in ("top", "bottom"):
            return self.ox + (x - self.xmin) * S, self.oy + (y - self.ymin) * S
        if self.kind == "front":
            return self.ox + (x - self.xmin) * S, self.oy + (self.zmax - z) * S
        if self.kind == "right":
            return self.ox + (self.ymax - y) * S, self.oy + (self.zmax - z) * S
        return self.ox + (y - self.ymin) * S, self.oy + (self.zmax - z) * S

    def rect_of(self, f):
        a = self.P(f["x0"], f["y0"], f["z0"])
        b = self.P(f["x1"], f["y1"], f["z1"])
        return min(a[0], b[0]), min(a[1], b[1]), abs(a[0] - b[0]), abs(a[1] - b[1])

    # 세부 그리기 도우미 (mm 좌표)
    def ln(self, sv, a, b, sw=LW_THIN, extra=""):
        p, q = self.P(*a), self.P(*b)
        sv.line(p[0], p[1], q[0], q[1], sw, extra)

    def pl(self, sv, pts, sw=LW_DET, extra="", close=False, fill="#ffffff"):
        sv.poly([self.P(*p) for p in pts], fill, sw, extra, close)

    def rc(self, sv, a, b, sw=LW_DET, extra="", fill="#ffffff", r=0.0):
        p, q = self.P(*a), self.P(*b)
        sv.rect(min(p[0], q[0]), min(p[1], q[1]), abs(p[0] - q[0]), abs(p[1] - q[1]), fill, K, sw, r * self.S, extra)

    def ci(self, sv, c, r, sw=LW_DET, extra="", fill="#ffffff"):
        p = self.P(*c)
        sv.circle(p[0], p[1], r * self.S, fill, sw, extra)

    def tx(self, sv, c, s, size=9, anchor="middle", weight=400, extra=""):
        p = self.P(*c)
        sv.text(p[0], p[1] + size * 0.35, s, size, weight, anchor, extra)

    def cl(self, sv, c, r):
        """중심선 십자 (r = 반지름 mm)."""
        p = self.P(*c)
        e = r * self.S + 4
        sv.line(p[0] - e, p[1], p[0] + e, p[1], 0.45, CEN)
        sv.line(p[0], p[1] - e, p[0], p[1] + e, 0.45, CEN)


def body_path(v, f):
    x, y, w, h = v.rect_of(f)
    r = f["r"]
    if isinstance(r, (tuple, list)):
        rr = tuple(min(q * v.S, w / 2, h / 2) for q in r)
        return rrect_d(x, y, w, h, rr)
    q = min(r * v.S, w / 2, h / 2)
    return rrect_d(x, y, w, h, (q, q, q, q))


def draw_ortho(sv, v, feats, title, hidden_bottom):
    if v.kind in ("top", "bottom"):
        if v.kind == "top":
            items = [f for f in feats if f["face"] != "bottom"]
            items.sort(key=lambda f: (f["z1"], 0 if f["k"] in ("box", "cyl") else 1))
        else:
            items = [f for f in feats if f.get("body")] + [f for f in feats if f["face"] == "bottom" and not f.get("body")]
        for f in items:
            dash = dash_of(f["src"])
            sw = LW_OUT if f.get("body") else LW_DET
            if f["k"] == "box":
                sv.path(body_path(v, f), "#ffffff", K, sw, dash)
            elif f["k"] == "cyl":
                v.ci(sv, (f["cx"], f["cy"]), f["rad"], sw, dash)
                v.cl(sv, (f["cx"], f["cy"]), f["rad"])
            elif f["k"] == "hole":
                v.ci(sv, (f["cx"], f["cy"]), f["rad"], LW_DET, dash)
                if f.get("cl", True):
                    v.cl(sv, (f["cx"], f["cy"]), f["rad"])
            elif f["k"] == "vent":
                r = f["rad"]
                if f["shape"] == "circle":
                    v.ci(sv, (f["cx"], f["cy"]), r, LW_DET, dash)
                else:
                    v.rc(sv, (f["cx"] - r, f["cy"] - r), (f["cx"] + r, f["cy"] + r), LW_DET, dash)
                    v.rc(sv, (f["cx"] - r + 0.6, f["cy"] - r + 0.6), (f["cx"] + r - 0.6, f["cy"] + r - 0.6), LW_THIN, dash)
                v.cl(sv, (f["cx"], f["cy"]), r)
            elif f["k"] == "pins":
                q = f["sq"] / 2
                for px, py in f["pts"]:
                    v.rc(sv, (px - q, py - q), (px + q, py + q), LW_THIN, dash)
            if f.get("lab") and (v.kind == "top" or (v.kind == "bottom" and not f.get("body"))):
                cx, cy = v.P((f["x0"] + f["x1"]) / 2, (f["y0"] + f["y1"]) / 2)
                lines = f["lab"].split("\n")
                for i, s in enumerate(lines):
                    sv.text(cx, cy + 4 + (i - (len(lines) - 1) / 2) * (f["ls"] + 2), s, f["ls"], 400, "middle")
        if v.kind == "top" and hidden_bottom:
            for f in feats:
                if f["face"] == "bottom" and f["k"] in ("box", "cyl"):
                    if f["k"] == "cyl":
                        v.ci(sv, (f["cx"], f["cy"]), f["rad"], LW_THIN, HID, "none")
                    else:
                        x, y, w, h = v.rect_of(f)
                        sv.rect(x, y, w, h, "none", K, LW_THIN, 0, HID)
    else:
        solids = [f for f in feats if f["k"] in ("box", "cyl", "pins")]
        if v.kind == "front":
            solids.sort(key=lambda f: f["y1"])
        elif v.kind == "right":
            solids.sort(key=lambda f: f["x1"])
        else:
            solids.sort(key=lambda f: -f["x0"])
        for f in solids:
            dash = dash_of(f["src"])
            if f["k"] == "pins":
                q = f["sq"] / 2
                for px, py in f["pts"]:
                    g = dict(x0=px - q, x1=px + q, y0=py - q, y1=py + q, z0=f["z0"], z1=f["z1"])
                    x, y, w, h = v.rect_of(g)
                    sv.rect(x, y, w, h, "#ffffff", K, LW_THIN, 0, dash)
                continue
            x, y, w, h = v.rect_of(f)
            sv.rect(x, y, w, h, "#ffffff", K, LW_OUT if f.get("body") else LW_DET, 0, dash)
            if f["k"] == "cyl":
                cx = v.P(f["cx"], f["cy"], 0)[0]
                sv.line(cx, y - 5, cx, y + h + 5, 0.45, CEN)
        for f in feats:
            if f["k"] == "hole" and f.get("side", True):
                for a in (-1, 1):
                    if v.kind == "front":
                        p1, p2 = v.P(f["cx"] + a * f["rad"], 0, f["z0"]), v.P(f["cx"] + a * f["rad"], 0, f["z1"])
                    else:
                        p1, p2 = v.P(0, f["cy"] + a * f["rad"], f["z0"]), v.P(0, f["cy"] + a * f["rad"], f["z1"])
                    sv.line(p1[0], p1[1], p2[0], p2[1], LW_THIN, HID)
                c, c2 = v.P(f["cx"], f["cy"], f["z0"]), v.P(f["cx"], f["cy"], f["z1"])
                sv.line(c[0], c[1] + 4, c2[0], c2[1] - 4, 0.4, CEN)
            if f["k"] == "vent":
                c = v.P(f["cx"], f["cy"], f["z0"])
                sg = 1 if f["face"] == "bottom" else -1
                sv.line(c[0], c[1] - 6 * sg, c[0], c[1] + 10 * sg, 0.45, CEN)
    sv.text(v.ox, cap_y(v), title, 13, 700)


CAP_DEF = {"top": 60, "bottom": 60, "front": 44, "right": 48, "left": 48}


def cap_y(v):
    """그림 제목 y (아래 치수선 아래)."""
    return v.oy + v.h + 30 + CAP_DEF[v.kind] + v.p.get("cap_pad", {}).get(v.kind, 0)


def iso_draw(sv, part, ox, oy, Si):
    def Q(x, y, z):
        return ox + (x - y) * ISO_C * Si, oy + ((x + y) * 0.5 - z) * Si

    def key(f):
        if f["k"] in ("box", "cyl", "pins"):
            return (f["z0"], f["x0"] + f["y0"], 0)
        return (f["z1"] - 0.001, f["x0"] + f["y0"], 1)

    for f in sorted(part["feats"], key=key):
        dash = dash_of(f["src"])
        sw = 1.1 if f.get("body") else 0.8
        if f["face"] == "bottom" and f["k"] in ("vent", "hole"):
            continue
        if f["k"] == "box":
            x0, y0, z0, x1, y1, z1 = (f[k] for k in ("x0", "y0", "z0", "x1", "y1", "z1"))
            sv.poly([Q(x1, y0, z0), Q(x1, y1, z0), Q(x1, y1, z1), Q(x1, y0, z1)], "#ffffff", sw, dash)
            sv.poly([Q(x0, y1, z0), Q(x1, y1, z0), Q(x1, y1, z1), Q(x0, y1, z1)], "#ffffff", sw, dash)
            sv.poly([Q(x0, y0, z1), Q(x1, y0, z1), Q(x1, y1, z1), Q(x0, y1, z1)], "#ffffff", sw, dash)
        elif f["k"] == "cyl":
            a, b = f["rad"] * math.sqrt(2) * ISO_C * Si, f["rad"] * math.sqrt(2) * 0.5 * Si
            cb, ct = Q(f["cx"], f["cy"], f["z0"]), Q(f["cx"], f["cy"], f["z1"])
            sv.ellipse(cb[0], cb[1], a, b, "#ffffff", sw, dash)
            sv.rect(ct[0] - a, ct[1], 2 * a, cb[1] - ct[1], "#ffffff", "none", 0)
            sv.line(ct[0] - a, ct[1], cb[0] - a, cb[1], sw, dash)
            sv.line(ct[0] + a, ct[1], cb[0] + a, cb[1], sw, dash)
            sv.ellipse(ct[0], ct[1], a, b, "#ffffff", sw, dash)
        elif f["k"] in ("hole", "vent"):
            if f["k"] == "vent" and f["shape"] == "square":
                r, z = f["rad"], f["z1"]
                sv.poly([Q(f["cx"] - r, f["cy"] - r, z), Q(f["cx"] + r, f["cy"] - r, z), Q(f["cx"] + r, f["cy"] + r, z),
                         Q(f["cx"] - r, f["cy"] + r, z)], "#ffffff", 0.7, dash)
            else:
                c = Q(f["cx"], f["cy"], f["z1"])
                a, b = f["rad"] * math.sqrt(2) * ISO_C * Si, f["rad"] * math.sqrt(2) * 0.5 * Si
                sv.ellipse(c[0], c[1], a, b, "#ffffff", 0.7, dash)
        elif f["k"] == "pins":
            for px, py in f["pts"]:
                a, b = Q(px, py, f["z0"]), Q(px, py, f["z1"])
                sv.line(a[0], a[1], b[0], b[1], 1.2)


def iso_bounds(part, Si):
    pts = []
    for f in part["feats"]:
        for x in (f["x0"], f["x1"]):
            for y in (f["y0"], f["y1"]):
                for z in (f["z0"], f["z1"]):
                    pts.append(((x - y) * ISO_C * Si, ((x + y) * 0.5 - z) * Si))
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    return min(xs), min(ys), max(xs), max(ys)


# ---------------------------------------------------------------- 치수선 (가는 검은 선, 출처는 글자 괄호)
def _lab(label, src):
    return label + SUF.get(src, f" ({src})")


def hdim(sv, v, p1, p2, off, label, src="실측", size=11, out=None):
    """가로 치수. off < 0 = 위쪽, > 0 = 아래쪽 (px). out = 'l'/'r' 글자를 바깥으로."""
    label = _lab(label, src)
    x1, y1 = v.P(*p1)
    x2, y2 = v.P(*p2)
    if x1 > x2:
        x1, y1, x2, y2 = x2, y2, x1, y1
    base = min(y1, y2) if off < 0 else max(y1, y2)
    y = base + off
    sg = -1 if off < 0 else 1
    for x, yy in ((x1, y1), (x2, y2)):
        sv.line(x, yy + 3 * sg, x, y + 4 * sg, 0.5)
    sv.line(x1, y, x2, y, 0.6, 'marker-start="url(#arr)" marker-end="url(#arr)"')
    wl = tw(label, size)
    if out is None and wl + 10 < x2 - x1:
        sv.text((x1 + x2) / 2, y - 4, label, size, 400, "middle")
    elif out == "l":
        sv.line(x1 - 14, y, x1, y, 0.6)
        sv.text(x1 - 16, y + 4, label, size, 400, "end")
    else:
        sv.line(x2, y, x2 + 14, y, 0.6)
        sv.text(x2 + 16, y + 4, label, size, 400, "start")


def vdim(sv, v, p1, p2, off, label, src="실측", size=11):
    """세로 치수. off < 0 = 왼쪽, > 0 = 오른쪽 (px). 글자는 바깥쪽."""
    label = _lab(label, src)
    x1, y1 = v.P(*p1)
    x2, y2 = v.P(*p2)
    base = min(x1, x2) if off < 0 else max(x1, x2)
    x = base + off
    sg = -1 if off < 0 else 1
    for xx, y in ((x1, y1), (x2, y2)):
        sv.line(xx + 3 * sg, y, x + 4 * sg, y, 0.5)
    sv.line(x, y1, x, y2, 0.6, 'marker-start="url(#arr)" marker-end="url(#arr)"')
    lines = label.split("\n")
    for i, s in enumerate(lines):
        sv.text(x + 5 * sg, (y1 + y2) / 2 + 4 + (i - (len(lines) - 1) / 2) * (size + 2), s, size, 400, "end" if sg < 0 else "start")


def leader(sv, v, p, dx, dy, label, size=11):
    """지시선. 글자에 출처 괄호를 직접 적음."""
    x, y = v.P(*p)
    sv.circle(x, y, 1.4, K, 0.5)
    sv.line(x, y, x + dx, y + dy, 0.6)
    sh = 12 if dx >= 0 else -12
    sv.line(x + dx, y + dy, x + dx + sh, y + dy, 0.6)
    for i, ln in enumerate(label.split("\n")):
        sv.text(x + dx + sh + (3 if dx >= 0 else -3), y + dy + 4 + i * (size + 3), ln, size, 400, "start" if dx >= 0 else "end")


# ---------------------------------------------------------------- 도면 한 장
def sheet(part):
    S = part["S"]
    feats = part["feats"]
    xs = [f["x0"] for f in feats] + [f["x1"] for f in feats]
    ys = [f["y0"] for f in feats] + [f["y1"] for f in feats]
    zs = [f["z0"] for f in feats] + [f["z1"] for f in feats]
    part["bb"] = (min(xs), max(xs), min(ys), max(ys), min(zs), max(zs))
    pad = part.get("pad", {})
    sv = Svg()
    TX, TY = 40 + pad.get("left", 110), 130 + pad.get("top", 70)  # 각주 줄 자리 +20
    top = View(part, "top", TX, TY)
    FY = TY + top.h + pad.get("mid", 150)
    front = View(part, "front", TX, FY)
    RX = TX + top.w + pad.get("gap", 170)
    has_bot = part.get("bottom", False)
    bot = View(part, "bottom", RX, TY) if has_bot else None
    side = View(part, part.get("side", "right"), RX, FY + pad.get("side_dy", 0))
    col2 = max(side.w, bot.w if bot else 0)
    Si = S * part.get("iso_k", 0.8)
    bx0, by0, bx1, by1 = iso_bounds(part, Si)
    IX = RX + col2 + pad.get("gap2", 150)
    iox, ioy = IX - bx0, TY + 10 - by0
    views_bottom = max(front.oy + front.h, side.oy + side.h, ioy + by1, (bot.oy + bot.h) if bot else 0)
    TBY = max(views_bottom, cap_y(front), cap_y(side)) + pad.get("table", 90)

    sv.text(40, 48, part["title"], 22, 700)
    sv.text(40, 72, part["sub"], 12)
    sv.text(40, 92, "단위 mm, 일반 공차 " + TOL + ". 굵은 실선 = 외형, 가는 실선 = 디테일, 파선 = 숨은선, 일점쇄선 = 중심선, "
                    "이점쇄선 = 가정한 외곽.", 12)
    sv.text(40, 110, "각주: 표기 없음 = 실측 또는 자료(데이터시트·공식 도면), 1) 그림 추정, 2) 사진 추정, 3) 가정 (확인 필요), 4) 해석 (사용자 설명을 치수로), 5) 계산", 12)
    draw_ortho(sv, top, feats, "정면도 (위에서 봄)", not has_bot)
    if bot:
        draw_ortho(sv, bot, feats, part.get("bot_title", "아랫면 (위에서 비춰 봄, 좌우 그대로)"), False)
    draw_ortho(sv, front, feats, "측면도 1 (정면도 아래 변 쪽에서 봄)", False)
    stitle = "측면도 2 (정면도 오른쪽 변 쪽에서 봄)" if side.kind == "right" else "측면도 2 (정면도 왼쪽 변 쪽에서 봄)"
    draw_ortho(sv, side, feats, stitle, False)
    iso_draw(sv, part, iox, ioy, Si)
    sv.text(IX, ioy + by1 + 30, f"등각도 (앞 오른쪽 위에서, 축척 {Si:g}:1)", 13, 700)
    ox_, oy_ = top.P(0, 0)
    sv.circle(ox_, oy_, 3, "#ffffff", 1)
    views = dict(top=top, front=front, side=side, bot=bot)
    if part.get("tape"):
        body = [f for f in feats if f.get("body")][0]
        for v in (front, side):
            a, b = v.P(body["x0"], body["y0"], body["z0"]), v.P(body["x1"], body["y1"], body["z0"])
            x0_, x1_ = min(a[0], b[0]), max(a[0], b[0])
            sv.rect(x0_, a[1] + 1.5, x1_ - x0_, 4, "#ffffff", K, 0.6)
            k = x0_ + 3
            while k < x1_ - 2:
                sv.line(k, a[1] + 5.5, k + 4, a[1] + 1.5, 0.5)
                k += 6
        sv.text(front.ox, cap_y(front) + 22,
                "빗금 띠 = 양면 접착테이프 (판에 닿는 면). " + part["tape"], 11)
    if part.get("extra"):
        part["extra"](sv, views)
    part["dims"](sv, views)

    W = max(IX + (bx1 - bx0) + 60, 1300)
    bx = W - 50 - 10 * S
    sv.rect(bx, 34, 5 * S, 6, K, K, 0.8)
    sv.rect(bx + 5 * S, 34, 5 * S, 6, "#ffffff", K, 0.8)
    for i in range(11):
        sv.line(bx + i * S, 40, bx + i * S, 44 if i % 5 else 48, 0.8)
    sv.text(bx, 62, "0", 10, 400, "middle")
    sv.text(bx + 5 * S, 62, "5", 10, 400, "middle")
    sv.text(bx + 10 * S, 62, "10 mm", 10, 400, "middle")
    sv.text(bx - 10, 45, f"축척 {S:g} : 1", 12, 700, "end")

    rows = part["table"] + [("일반 공차", TOL + " (실물 편차 반영). 케이스 자리·창·구멍은 + 여유 0.2", "원칙")]
    cw = (250, 400, 90)
    sv.text(40, TBY - 12, "치수와 출처", 15, 700)
    sv.rect(40, TBY, sum(cw), 22, "#ffffff", K, 1)
    for i, hname in enumerate(("항목", "값", "출처")):
        sv.text(46 + sum(cw[:i]), TBY + 16, hname, 12, 700)
    for r_, (a, b, c) in enumerate(rows):
        y = TBY + 22 + r_ * 22
        sv.rect(40, y, sum(cw), 22, "#ffffff", K, 0.5)
        sv.line(40 + cw[0], y, 40 + cw[0], y + 22, 0.5)
        sv.line(40 + cw[0] + cw[1], y, 40 + cw[0] + cw[1], y + 22, 0.5)
        sv.text(46, y + 15, a, 12)
        sv.text(46 + cw[0], y + 15, b, 12)
        sv.text(46 + cw[0] + cw[1], y + 15, c, 12, 700 if c in ("가정", "확인 필요", "해석") else 400)
    tb_bottom = TBY + 22 + len(rows) * 22
    cx0 = 40 + sum(cw) + 30
    checks = part["checks"]
    cwid = W - cx0 - 40
    sv.rect(cx0, TBY - 30, cwid, 34 + len(checks) * 22 + 12, "#ffffff", K, 1, 0, 'stroke-dasharray="8 4"')
    sv.text(cx0 + 14, TBY - 8, "확인 필요 (가정·미확인)", 14, 700)
    for i, s in enumerate(checks):
        sv.text(cx0 + 14, TBY + 18 + i * 22, "• " + s, 12)
    notes = part.get("notes", [])
    ny = max(tb_bottom, TBY + len(checks) * 22 + 16) + 30
    for i, s in enumerate(notes):
        sv.text(40, ny + i * 19, s, 11.5)
    sv.w, sv.h = W, ny + len(notes) * 19 + 30
    here = os.path.dirname(os.path.abspath(__file__))
    sv.save(os.path.join(here, part["file"]))
    write_readme(part, rows, here)


def write_readme(part, rows, here):
    """같은 폴더 README.md (치수·출처·확인 필요). 생성기가 씀 — 직접 고치지 말 것."""
    name = os.path.splitext(part["file"])[0]
    out = [f"# {part['title']}", "",
           f"도면: [{part['file']}]({part['file']}) — 생성기 [`gen_{name}.py`](gen_{name}.py) "
           f"(`python docs/parts/{name}/gen_{name}.py`). 이 README도 생성기가 씀: 값은 생성기 맨 위 상수에서 고칠 것.", "",
           part["sub"], "",
           "단위 mm, 일반 공차 " + TOL + ". 출처: 실측 = 사용자 측정, 자료 = 데이터시트·공식 도면·판매처, "
           "사진 추정·그림 추정 = 사진·그림에서 읽음, 가정 = 확인 필요, 해석 = 사용자 설명을 치수로 옮김, 계산 = 다른 값에서 계산.", "",
           "## 치수와 출처", "", "| 항목 | 값 | 출처 |", "|---|---|---|"]
    out += [f"| {a} | {b} | {c} |" for a, b, c in rows]
    out += ["", "## 확인 필요", ""] + [f"- {c}" for c in part["checks"]]
    if part.get("tape"):
        out += ["", "## 고정", "", "- " + part["tape"]]
    if part.get("notes"):
        out += ["", "## 메모", ""] + [f"- {n}" for n in part["notes"]]
    with open(os.path.join(here, "README.md"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out) + "\n")
    print("wrote", os.path.join(here, "README.md"))


def part_breakout(sht):
    T = SHT45_T if sht else SEN6X_T
    feats = [box(0, 0, 0, BO_L, BO_W, PCB_T, "자료", r=BO_R, body=True)]
    for x in (BO_HOLE_EDGE, BO_L - BO_HOLE_EDGE):
        for y in (BO_HOLE_EDGE, BO_W - BO_HOLE_EDGE):
            feats.append(hole(x, y, BO_HOLE_D / 2, 0, PCB_T, "자료"))
    qd, qw, qh = BO_QT
    cy = BO_W / 2
    qi = BO_QT_IN
    feats.append(box(qi, cy - qw / 2, PCB_T, qi + qd, cy + qw / 2, PCB_T + qh, "자료"))
    feats.append(box(BO_L - qi - qd, cy - qw / 2, PCB_T, BO_L - qi, cy + qw / 2, PCB_T + qh, "자료"))
    hx0 = BO_L / 2 - 2 * 2.54
    for k in range(5):
        feats.append(hole(hx0 + k * 2.54, BO_HDR_Y, 0.5, 0, PCB_T, "자료", side=False, cl=False))
    gw, gd = BO_GH
    gi = BO_GH_IN
    if sht:
        feats.append(box(BO_L / 2 - SHT_CHIP / 2, cy - SHT_CHIP / 2, PCB_T, BO_L / 2 + SHT_CHIP / 2, cy + SHT_CHIP / 2,
                         PCB_T + SHT_CHIP_T, "자료"))
    else:
        feats.append(box(BO_L / 2 - gw / 2, gi, PCB_T, BO_L / 2 + gw / 2, gi + gd, T, "자료"))

    def extra(sv, V):
        t = V["top"]
        for side_ in (0, 1):
            x_out = 0 if side_ == 0 else BO_L
            sg = 1 if side_ == 0 else -1
            t.rc(sv, (x_out + sg * (qi + 0.3), cy - qw / 2 + 0.9), (x_out + sg * (qi + 1.3), cy + qw / 2 - 0.9), LW_THIN)
            for k in range(4):
                yy = cy - 1.5 + k * 1.0
                t.ln(sv, (x_out + sg * (qi + qd), yy), (x_out + sg * (qi + qd + 0.9), yy), LW_THIN)
            t.tx(sv, (x_out + sg * (qi + qd / 2 + 0.6), cy), "QT", 9)
            t.ln(sv, (x_out - sg * 0.5, cy), (x_out - sg * 3.5, cy), LW_THIN)   # 케이블 꽂는 방향: 입구가 짧은 변 바깥을 봄
            t.ln(sv, (x_out - sg * 0.5, cy), (x_out - sg * 1.3, cy + 0.6), LW_THIN)
            t.ln(sv, (x_out - sg * 0.5, cy), (x_out - sg * 1.3, cy - 0.6), LW_THIN)
            t.tx(sv, (x_out - sg * 2.2, cy + 1.6), "케이블", 7)
        for k, nm in enumerate(BO_HDR_NAMES):
            x = hx0 + k * 2.54
            t.tx(sv, (x, BO_HDR_Y + (1.6 if k % 2 == 0 else -1.6)), nm, 8)
        if sht:
            kw, kh = SHT_KEEP
            x0, y0, x1, y1 = BO_L / 2 - kw / 2, cy - kh / 2, BO_L / 2 + kw / 2, cy + kh / 2
            t.pl(sv, [(x0, y1), (x0, y0), (x1, y0), (x1, y1)], LW_THIN)
            t.pl(sv, [(x0 + 0.4, y1), (x0 + 0.4, y0 + 0.4), (x1 - 0.4, y0 + 0.4), (x1 - 0.4, y1)], LW_THIN)
            t.ci(sv, (BO_L / 2, cy), SHT_HOLE / 2, 0.5)
            t.tx(sv, (BO_L / 2, 1.6), "SHT45", 9)
            t.tx(sv, (BO_L / 2 + 2.0, 3.2), "Humidity & Temp", 8)
        else:
            for k in range(6):
                x = BO_L / 2 - 2.5 * 1.25 + k * 1.25
                t.ln(sv, (x, gi + gd), (x, gi + gd + 0.9), LW_THIN)
            t.rc(sv, (BO_L / 2 - gw / 2 + 0.8, gi + 0.3), (BO_L / 2 + gw / 2 - 0.8, gi + 1.4), LW_THIN)
            t.tx(sv, (BO_L / 2, gi + gd / 2 + 0.9), "GH 6핀", 9)
            t.tx(sv, (BO_L / 2, cy + 0.8), "레귤레이터·레벨 변환", 8)

    def dims(sv, V):
        t, f, s = V["top"], V["front"], V["side"]
        hdim(sv, t, (0, 0, 0), (BO_L, 0, 0), -66, f"{BO_L:g} (1.0\")", "자료")
        hdim(sv, t, (0, 0, 0), (BO_HOLE_EDGE, 0, 0), -38, f"{BO_HOLE_EDGE:g}", "자료", out="l")
        hdim(sv, t, (BO_HOLE_EDGE, 0, 0), (BO_L - BO_HOLE_EDGE, 0, 0), -38, f"{BO_L - 2 * BO_HOLE_EDGE:.2f}", "계산")
        vdim(sv, t, (BO_L, 0, 0), (BO_L, BO_W, 0), 110, f"{BO_W:g}\n(0.7\")", "자료")
        vdim(sv, t, (BO_L, BO_HOLE_EDGE, 0), (BO_L, BO_W - BO_HOLE_EDGE, 0), 24, f"{BO_W - 2 * BO_HOLE_EDGE:.2f}", "계산")
        leader(sv, t, (BO_L - BO_HOLE_EDGE + 0.9, BO_W - BO_HOLE_EDGE + 0.9, 0), 50, 84, f"Ø{BO_HOLE_D:g} × 4 (자료, 부품 이름에서 추정)\n모서리 R{BO_R:g}")
        hdim(sv, t, (qi, BO_W, 0), (qi + qd, BO_W, 0), 26, f"변에서 {qi:g}, QT {qd:g}", "자료", out="l")
        hdim(sv, t, (hx0, BO_W, 0), (hx0 + 4 * 2.54, BO_W, 0), 26, "5핀 × 2.54 = 10.16", "자료")
        hdim(sv, t, (0, BO_W, 0), (hx0, BO_W, 0), 52, f"{hx0:.2f}", "자료", out="l")
        vdim(sv, t, (0, 0, 0), (0, cy, 0), -160, f"{cy:g}", "자료")
        vdim(sv, t, (0, cy - qw / 2, 0), (0, cy + qw / 2, 0), -14, f"{qw:g}", "자료")
        vdim(sv, t, (0, BO_HDR_Y, 0), (0, BO_W, 0), -110, f"핀 줄\n{BO_W - BO_HDR_Y:.2f}", "자료")
        if sht:
            leader(sv, t, (BO_L / 2 + SHT_KEEP[0] / 2, cy - SHT_KEEP[1] / 2 + 0.6, 0), 110, -120,
                   f"칩 {SHT_CHIP:g} × {SHT_CHIP:g} × {SHT_CHIP_T:g}, 구멍 Ø{SHT_HOLE:g}\n정가운데 ({BO_L / 2:g}, {cy:g})\nㄷ자 열차단 홈 ≈{SHT_KEEP[0]:g} × {SHT_KEEP[1]:g}")
        else:
            hdim(sv, t, (BO_L / 2 - gw / 2, 0, 0), (BO_L / 2 + gw / 2, 0, 0), -94, f"GH {gw:g} (가운데)", "자료")
            vdim(sv, t, (BO_L / 2 + gw / 2, gi, 0), (BO_L / 2 + gw / 2, gi + gd, 0), (BO_L / 2 - gw / 2) * t.S + 50, f"GH 깊이 {gd:g}", "자료")
        vdim(sv, f, (BO_L, 0, 0), (BO_L, 0, T), 26, f"두께 {T:g}", "자료")
        vdim(sv, f, (0, 0, 0), (0, 0, PCB_T), -22, f"PCB {PCB_T:g}", "가정")
        vdim(sv, f, (0, 0, PCB_T), (0, 0, PCB_T + qh), -22, f"QT {qh:g}", "자료")
        hdim(sv, s, (0, BO_W, 0), (0, 0, 0), 30, f"{BO_W:g}", "자료")
        vdim(sv, s, (0, 0, 0), (0, 0, T), 26, f"{T:g}", "자료")

    name = "SHT45 모듈 (Adafruit #5665)" if sht else "SEN6x 브레이크아웃 (Adafruit #6331)"
    rows = [
        ("외형", f"{BO_L:g} × {BO_W:g} (1.0\" × 0.7\"), R{BO_R:g}", "자료"),
        ("두께 (부품 포함)", f"{T:g} (판매처)", "자료"),
        ("고정 구멍", f"Ø{BO_HOLE_D:g} × 4 (부품 이름에서 추정), 중심 ↔ 변 {BO_HOLE_EDGE:g}", "자료"),
        ("구멍 간격", f"{BO_L - 2 * BO_HOLE_EDGE:.2f} × {BO_W - 2 * BO_HOLE_EDGE:.2f}", "계산"),
        ("STEMMA QT × 2", f"좌우 짧은 변 가운데, 변에서 {qi:g} 안쪽, {qd:g} × {qw:g}, 입구는 바깥쪽", "공식 STEP"),
        ("STEMMA QT 사용", "2개 다 씀 (2026-12-25 세운 배치, ~~안 씀~~): 위 QT② ← 레인, 아래 QT③ → SCD41 (2026-12-26 실물 사진, ~~SEN6x 보드~~)", "해석"),
        ("브레이크아웃과 잇기", "직접 안 이음, 둘 다 레인에 따로 꽂음 (2026-12-26 실물 사진). ~~QT③ 50 mm~~, ~~핀헤더로 쌓음~~", "해석"),
        ("QT 높이 / PCB 두께", f"{qh:g} / {PCB_T:g} (공식 STEP은 1.57)", "자료 / 가정"),
        ("핀 구멍 5개", " · ".join(BO_HDR_NAMES) + f", 2.54, 줄 y {BO_HDR_Y:g} (아래 변에서 {BO_W - BO_HDR_Y:.2f})", "공식 STEP"),
    ]
    if sht:
        rows += [("SHT45 칩 (DFN)", f"{SHT_CHIP:g} × {SHT_CHIP:g} × {SHT_CHIP_T:g}, 구멍 Ø{SHT_HOLE:g} (SHT4x v7.3 p15)", "자료"),
                 ("칩 위치·열차단 홈", f"정가운데, ㄷ자 ≈{SHT_KEEP[0]:g} × {SHT_KEEP[1]:g} (EAGLE)", "자료"),
                 ("보드 공기구멍 (칩 둘레)", f"약 {SHT_AIR_HOLE:g} → 케이스 판3 창 □7 (2026-12-05)", "실측")]
        checks = ["실물 두께·구멍 지름 (자료값 4.8 / Ø2.5 추정)",
                  "QT 케이블 꽂는 여유",
                  "칩 쪽 면을 케이스 통풍구로 (열원에서 멀리)"]
        sub = "원점(○) = 왼쪽 위 모서리, PCB 아랫면. 외형·구멍·QT는 SEN6x 브레이크아웃과 같음. Adafruit EAGLE (SHT45.brd) + 판매 사진 + SHT4x 데이터시트."
        photo = PHOTO["sht45"]
    else:
        rows += [("JST GH 6핀 (SEN6x 케이블)", f"위 긴 변 가운데, 변에서 {gi:g} 안쪽, {gw:g} × {gd:g}", "공식 STEP"),
                 ("GH 중심 (EAGLE 기준점)", "변에서 3.175", "자료")]
        checks = ["실물 두께·구멍 지름 (자료값 5.9 / Ø2.5 추정)",
                  "GH 케이블 꽂는 방향 (바깥 변 쪽)",
                  "QT 케이블 여유"]
        sub = "원점(○) = 왼쪽 위 모서리(GH 커넥터 쪽 긴 변), PCB 아랫면. Adafruit EAGLE (Adafruit-SEN6x-Breakout-PCB) + 판매 사진."
        photo = PHOTO["sen6x"]
    return dict(
        file="sht45.svg", S=10, iso_k=0.7,
        title=f"{name} 부품 도면", sub=sub, feats=feats, dims=dims, extra=extra,
        pad=dict(left=260, top=170, mid=160, gap=240, gap2=170),
        table=rows, checks=checks,
        notes=["2026-12-29 고침 (공식 STEP): 핀 줄 y ~~14.4~~ → 15.24, QT ~~4.25 × 7, 변에 붙음~~ → 4.95 × 6, 변에서 0.7 안쪽"
               + ("." if sht else ", GH ~~11 × 4.5, 변에 붙음~~ → 10.75 × 4.05, 변에서 0.7 안쪽."),
               "QT 방향: 입구가 짧은 변 바깥을 봄, 케이블은 보드 면과 나란히 꽂음 (Adafruit 안내서 Pinouts: GH = 위 긴 변, STEMMA = 왼쪽 위 LED 아래 + 판매 사진).",
               "치수는 공개 PCB 원본(EAGLE) + 공식 STEP (docs/parts/models3d, 2026-12-29). 실물 받으면 두께·구멍만 재 보면 됨.",
               f"참고 사진: {photo}"],
    )


if __name__ == "__main__":
    sheet(part_breakout(True))
