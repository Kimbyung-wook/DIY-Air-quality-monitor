# -*- coding: utf-8 -*-
"""scd41_module 부품 기계 도면 (선만 쓰는 흑백 도면: 정면도·측면도 2·등각도·치수·출처 표) + README.md.

실행: python docs/parts/scd41_module/gen_scd41_module.py
  → docs/parts/scd41_module/scd41_module.svg, docs/parts/scd41_module/README.md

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

# SCD41 모듈 (알리익스프레스) — PCB 실측, 센서 본체 SCD4x 데이터시트 v1.7 §4.1
SCD_L, SCD_W, SCD_T = 22.2, 13.2, 7.85    # PCB 길이 × 폭, 전체 두께 (실측)
SCD_S_EDGE = 6.6                          # 센서 중심 ↔ 가까운 짧은 변 = ↔ 긴 변 4)
SCD_BASE, SCD_BASE_T = 10.1, 0.8          # SCD41 바닥판
SCD_CAP0, SCD_CAP1, SCD_CAP_H = 8.5, 7.8, 5.5   # 덮개 아래 / 위 크기, 높이
# 4핀 2.54 실측. 이름·줄 위치는 배치가 같은 모듈의 판매 사진 (PHOTO["scd41"], 2026-12-15). 전에는 VCC·GND·SCL·SDA, 1.27 가정
SCD_PIN_NAMES, SCD_PIN_X = ("GND", "VDD", "SCL", "SDA"), 1.5

PHOTO = {
    "scd41": "electropeak.com/scd40-scd41-co2-gas-sensor-module (SEN-16-043, 판매처 표기 13.4 × 21.6)",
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


def part_scd41():
    scx, scy = SCD_L - SCD_S_EDGE, SCD_W / 2
    n = len(SCD_PIN_NAMES)
    py0 = SCD_W / 2 - (n - 1) * 2.54 / 2
    s_h = SCD_BASE_T + SCD_CAP_H
    pcb_t = SCD_T - s_h
    hb, hc = SCD_BASE / 2, SCD_CAP0 / 2
    feats = [
        box(0, 0, 0, SCD_L, SCD_W, pcb_t, "실측", body=True),
        box(scx - hb, scy - hb, pcb_t, scx + hb, scy + hb, pcb_t + SCD_BASE_T, "자료"),
        box(scx - hc, scy - hc, pcb_t + SCD_BASE_T, scx + hc, scy + hc, SCD_T, "자료"),
    ]
    for i in range(n):
        feats.append(hole(SCD_PIN_X, py0 + i * 2.54, 0.5, 0, pcb_t, "사진", side=False, cl=False))

    def extra(sv, V):
        t = V["top"]
        h1 = SCD_CAP1 / 2
        t.rc(sv, (scx - h1, scy - h1), (scx + h1, scy + h1), LW_THIN, "", "none", r=0.6)
        m = 2.4
        t.pl(sv, [(scx - m + 1.0, scy - m), (scx + m, scy - m), (scx + m, scy + m), (scx - m, scy + m), (scx - m, scy - m + 1.0)],
             LW_THIN, close=True, fill="none")
        t.ci(sv, (scx - hb + 0.7, scy - hb + 0.7), 0.35, LW_THIN)
        t.tx(sv, (scx, scy + 3.2), "SCD41", 8)
        t.tx(sv, (scx - hb - 0.4, scy - hb - 0.7), "1번", 7, "end")
        for i, nm in enumerate(SCD_PIN_NAMES):
            t.tx(sv, (SCD_PIN_X + 1.1, py0 + i * 2.54), nm, 8, "start")
        t.rc(sv, (SCD_PIN_X - 0.85, py0 - 0.85), (SCD_PIN_X + 0.85, py0 + 0.85), LW_THIN, "", "none")   # 1번 핀 = 사각 패드

    def dims(sv, V):
        t, f, s = V["top"], V["front"], V["side"]
        hdim(sv, t, (0, 0, 0), (SCD_L, 0, 0), -60, f"{SCD_L:g}")
        hdim(sv, t, (scx, 0, 0), (SCD_L, 0, 0), -30, f"{SCD_S_EDGE:g}", "해석", out="r")
        hdim(sv, t, (SCD_PIN_X, 0, 0), (scx, 0, 0), -30, f"센서 중심 {scx:g}", "계산")
        hdim(sv, t, (0, 0, 0), (SCD_PIN_X, 0, 0), -30, f"핀 줄 {SCD_PIN_X:g}", "사진", out="l")
        vdim(sv, t, (SCD_L, 0, 0), (SCD_L, SCD_W, 0), 70, f"{SCD_W:g}")
        vdim(sv, t, (SCD_L, 0, 0), (SCD_L, scy, 0), 26, f"{SCD_S_EDGE:g}", "해석")
        hdim(sv, t, (scx - hc, SCD_W, 0), (scx + hc, SCD_W, 0), 26, f"덮개 {SCD_CAP0:g} → 위 {SCD_CAP1:g}", "자료", out="l")
        hdim(sv, t, (scx - hb, SCD_W, 0), (scx + hb, SCD_W, 0), 52, f"바닥판 {SCD_BASE:g}", "자료", out="l")
        vdim(sv, t, (0, py0, 0), (0, py0 + (n - 1) * 2.54, 0), -26, f"{n}핀 × 2.54\n= {(n - 1) * 2.54:.2f}")
        vdim(sv, f, (SCD_L, 0, 0), (SCD_L, 0, SCD_T), 24, f"전체 {SCD_T:g}")
        vdim(sv, f, (SCD_L, 0, pcb_t + SCD_BASE_T), (SCD_L, 0, SCD_T), 90, f"덮개 {SCD_CAP_H:g}", "자료")
        vdim(sv, f, (SCD_L, 0, pcb_t), (SCD_L, 0, pcb_t + SCD_BASE_T), 90, f"바닥판 {SCD_BASE_T:g}", "자료")
        vdim(sv, f, (0, 0, 0), (0, 0, pcb_t), -22, f"PCB {pcb_t:.2f}", "계산")
        vdim(sv, s, (0, 0, 0), (0, 0, SCD_T), 24, f"{SCD_T:g}")
        hdim(sv, s, (0, SCD_W, 0), (0, 0, 0), 30, f"{SCD_W:g}")

    return dict(
        file="scd41_module.svg", S=10, iso_k=0.7, cap_pad=dict(front=10),
        title="SCD41 모듈 (알리익스프레스) 부품 도면",
        sub="원점(○) = 핀헤더 쪽 짧은 변·위 긴 변 모서리, PCB 아랫면. PCB는 실측 (공식 도면 없음), SCD41 본체는 SCD4x 데이터시트 v1.7 §4.1.",
        tape="고정 구멍 없음 → PCB 아랫면을 판에 붙임 (핀 납땜 돌기 피해서)",
        feats=feats, dims=dims, extra=extra, pad=dict(left=170, top=110, mid=160, gap=200, gap2=170),
        table=[
            ("PCB 길이 × 폭", f"{SCD_L:g} × {SCD_W:g}", "실측"),
            ("전체 두께", f"{SCD_T:g}", "실측"),
            ("SCD41 높이", f"{s_h:g} (바닥판 {SCD_BASE_T:g} + 덮개 {SCD_CAP_H:g})", "자료"),
            ("PCB 두께", f"{pcb_t:.2f} (= {SCD_T:g} − {s_h:g})", "계산"),
            ("SCD41 바닥판 / 덮개", f"{SCD_BASE:g} × {SCD_BASE:g} / 아래 {SCD_CAP0:g} → 위 {SCD_CAP1:g}", "자료"),
            ("센서 위치", "핀헤더 반대쪽 끝, 폭 가운데", "실측"),
            ("센서 중심 ↔ 짧은 변 = ↔ 긴 변", f"{SCD_S_EDGE:g} (\"중심과 변의 길이 동일\")", "해석"),
            ("1번 표시", "바닥판 모서리 원 + 막 모서리 잘림", "자료"),
            ("핀헤더", f"반대쪽 짧은 변, {n}핀 2.54", "실측"),
            ("핀 이름 (도면 위 → 아래)", " · ".join(SCD_PIN_NAMES) + ", 1번 = GND (사각 패드). 센서 면에서 핀 쪽을 위로 두면 왼쪽부터 SDA·SCL·VDD·GND", "사진 확인 2026-12-26"),
            ("핀 줄 위치", f"짧은 변에서 {SCD_PIN_X:g} (사진 계산 1.48~1.58), 폭 가운데", "사진 추정"),
            ("모듈 회로", "I2C 풀업 10 kΩ × 2 (R1·R2 \"103\"), 캡 1개 (C1), 앞면에 레귤레이터 없음", "사진 추정"),
            ("전원", "VDD 2.4~5.5 V, ESP32와 쓸 때는 3.3 V (풀업이 VDD에 걸림)", "해석"),
            ("케이스 연결 (v2)", "STEMMA QT 케이블 4가닥을 4핀에 납땜 (아래 메모)", "해석"),
            ("고정", "구멍 없음 → 양면 접착테이프 (PCB 아랫면)", "실측"),
            ("비슷한 판매 모듈", "SEN-16-043, 13.4 × 21.6 (배치 같음, 같은 제품인지 모름)", "자료"),
        ],
        checks=["센서 중심 ↔ 짧은 변 6.6 해석이 맞는지 (중심 x = 15.6)",
                "핀 이름 순서: 사용자 실물 사진에서 글자 확인함 (2026-12-26, GND (사각)·VDD·SCL·SDA). 전에는 실물 대조 필요",
                "핀 줄 위치 1.5, 핀 길이",
                "PCB 소켓에 꽂으려면: 지금 납땜한 QT 선 4가닥을 떼고 1×4 수 핀헤더를 단다. 플라스틱은 아랫면 (센서 반대쪽), 납땜은 센서 면. 사진의 모듈은 핀헤더 없음 (2026-12-26)",
                "뒷면 부품 높이 (테이프 자리)",
                "센서 위 흰 막(필터)을 막지 않게, 통풍구 쪽으로"],
        notes=["\"해석\" = 사용자 설명을 치수로 옮긴 값. 바닥판·덮개 모양은 docs/datasheets/SCD4x_datasheet_v1.7_2025-04.pdf p24 그림 3.",
               "흰 보호막은 떼지 말 것 (데이터시트).",
               "v2 케이스 연결: QT 케이블 한쪽 끝 4가닥을 4핀에 납땜, 다른 끝 → SHT45 아래 QT (QT③, 2026-12-26 사용자 실물 사진, ~~SEN6x 브레이크아웃 QT①~~). 선 색은 케이블마다 달라 (사진: 노랑 = SDA·파랑 = SCL, 다른 케이블은 초록 = SDA·노랑 = SCL, 2026-12-26) 모듈 글자와 QT 커넥터 자리 기준으로 이음 (전에 적은 색 빨 VDD·검 GND·노 SCL·파 SDA는 사진과 다름). PCB판은 납땜 없이 1×4 소켓에 꽂음 (2026-12-15 사용자).",
               "2026-12-15 전 값: 핀 이름 VCC · GND · SCL · SDA, 핀 줄 1.27 (둘 다 가정).",
               "사진 추정 근거 (2026-12-15): 배치가 같은 판매 모듈 " + PHOTO["scd41"] + "의 사진. 모서리 3점·핀 4점·센서 바닥판 3점을 원근 변환으로 맞춤 (평균 오차 약 0.8 px).",
               "같은 계산에서 센서 중심 ↔ 짧은 변이 6.64로 나와 사용자 설명 6.6과 맞음 → 같은 배치로 봄.",
               "KiCad 풋프린트: SCD41_Module_22.2x13.2_Socket_1x04_P2.54mm.kicad_mod (같은 폴더, 같은 생성기가 씀, 원점 = 1번 핀 GND).",
               "풋프린트는 핀헤더가 모듈 아랫면(센서 반대쪽)으로 나온 경우용. 센서 쪽으로 나와 있으면 좌우가 뒤집히니 쓰지 말 것.",
               "연결은 도면 순서가 아니라 모듈에 인쇄된 글자를 보고 할 것."],
    )


def write_kicad_mod(here):
    """KiCad 풋프린트: 모듈을 1×4 2.54 암 소켓에 꽂는 자리. 원점 = 1번 핀 (GND), 축 방향은 정면도와 같음.

    센서가 기판 바깥쪽을 보고 핀헤더가 모듈 아랫면으로 나온 경우. 핀헤더가 센서 쪽으로 나와 있으면 좌우가 뒤집힘.
    """
    n = len(SCD_PIN_NAMES)
    py0 = SCD_W / 2 - (n - 1) * 2.54 / 2
    x0, y0, x1, y1 = -SCD_PIN_X, -py0, SCD_L - SCD_PIN_X, SCD_W - py0
    sx, sy, hb = SCD_L - SCD_S_EDGE - SCD_PIN_X, SCD_W / 2 - py0, SCD_BASE / 2

    def rect(a, b, c, d, layer, w):
        return (f'  (fp_rect (start {a:.3f} {b:.3f}) (end {c:.3f} {d:.3f}) (stroke (width {w}) (type solid)) '
                f'(fill none) (layer "{layer}"))')

    def txt(kind, t, x, y, layer, size=1.0):
        return (f'  ({kind} "{t}" (at {x:.3f} {y:.3f} 0) (layer "{layer}") '
                f'(effects (font (size {size:g} {size:g}) (thickness {size * 0.15:g}))))')

    cx = (x0 + x1) / 2
    o = ['(footprint "SCD41_Module_22.2x13.2_Socket_1x04_P2.54mm"', "  (version 20240108)", '  (generator "gen_scd41_module")', '  (layer "F.Cu")',
         '  (descr "SCD41 4-pin module 22.2x13.2 in 1x04 2.54 socket. Pin order from a look-alike module photo: check the print on the real module before ordering")',
         '  (tags "SCD41 CO2 module socket")', "  (attr through_hole)",
         txt('property "Reference"', "REF**", cx, y0 - 1.5, "F.SilkS"), txt('property "Value"', "SCD41_Module", cx, y1 + 1.5, "F.Fab"),
         rect(x0, y0, x1, y1, "F.SilkS", 0.12), rect(x0, y0, x1, y1, "F.Fab", 0.1),
         rect(sx - hb, sy - hb, sx + hb, sy + hb, "F.Fab", 0.1),
         rect(x0 - 0.5, y0 - 0.5, x1 + 0.5, y1 + 0.5, "F.CrtYd", 0.05)]
    for i, nm in enumerate(SCD_PIN_NAMES):
        o.append(f'  (pad "{i + 1}" thru_hole {"rect" if i == 0 else "oval"} (at 0 {i * 2.54:.2f}) (size 1.7 1.7) (drill 1.0) '
                 '(layers "*.Cu" "*.Mask"))')
        o.append(txt("fp_text user", nm, 2.8, i * 2.54, "F.SilkS", 0.8))
    o.append(")")
    path = os.path.join(here, "SCD41_Module_22.2x13.2_Socket_1x04_P2.54mm.kicad_mod")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(o) + "\n")
    print("wrote", path)


if __name__ == "__main__":
    sheet(part_scd41())
    write_kicad_mod(os.path.dirname(os.path.abspath(__file__)))
