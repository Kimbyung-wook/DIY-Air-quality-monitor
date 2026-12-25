# -*- coding: utf-8 -*-
"""케이스 아이소메트릭 그림 (DES-HW-01): 총조립 + 끼움 부품(Z접기 패널 어셈블리·TFT 지지판·뚜껑)을 위로 빼낸 그림을 나란히.

실행: python docs/gen_case_isometric.py → docs/draft/<VERSION>/case-isometric.svg (v2 = 주문본 동결)
- 판 모양·구멍·치수는 gen_fold_case_draft.py의 자를 선 (sheet_pieces·doubler_pieces, 도그본 포함)과 부품 자리 (PARTS)를
  그대로 가져와 3D로 놓음 → 생성기 상수를 바꾸면 이 그림도 같이 바뀜
- 좌표 (생성기와 같음): X 왼→오른 (안쪽 0~IW), Y 바닥 안쪽 0 → 위, Z 앞벽 안쪽 0 → 뒤
- 보는 방향: 앞·왼쪽·위에서 (앞면 TFT 개구부·왼쪽 옆벽 USB-C 구멍·뚜껑 통기구·앞 스탠드가 보임). 숨은 면은 뒤에서부터 칠해 가림 (화가 알고리즘)
- 안 부품 (TFT·NodeMCU·센서 등)은 단순 상자 (PARTS 크기·높이)
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_fold_case_draft as G   # noqa: E402

S = 4.2                                    # 1 mm = S px
R = (1 / math.sqrt(2), 0.0, -1 / math.sqrt(2))      # 화면 오른쪽
U = (1 / math.sqrt(6), 2 / math.sqrt(6), 1 / math.sqrt(6))   # 화면 위
D = (1 / math.sqrt(3), -1 / math.sqrt(3), 1 / math.sqrt(3))  # 보는 방향 (멀수록 +)
LIGHT = (-0.45, 0.8, -0.4)                 # 빛 (왼쪽 위 앞)
dot = lambda a, b: a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
add = lambda a, b: (a[0] + b[0], a[1] + b[1], a[2] + b[2])
mul = lambda a, k: (a[0] * k, a[1] * k, a[2] * k)

FORMEX = "#f3f2ee"


def shade(hexc, n):
    L = math.sqrt(dot(LIGHT, LIGHT))
    k = 0.62 + 0.38 * max(0.0, dot(n, LIGHT) / L)
    c = [int(hexc[i:i + 2], 16) for i in (1, 3, 5)]
    return "#" + "".join(f"{max(0, min(255, int(v * k))):02x}" for v in c)


class Solid:
    """평판 (2D 바깥선 + 구멍)을 두께 t로 민 것. 점 = O + a·A + b·B + s·N (s = 0..t)."""

    def __init__(self, name, outline, holes, O, A, B, N, t, color=FORMEX, group=None):
        self.name, self.O, self.A, self.B, self.N, self.t, self.color, self.group = name, O, A, B, N, t, color, group
        self.loops = [outline] + holes          # 2D 꼭짓점 목록
        self.off = (0.0, 0.0, 0.0)

    def p3(self, a, b, s):
        return add(add(add(add(self.O, mul(self.A, a)), mul(self.B, b)), mul(self.N, s)), self.off)

    def centroid(self):
        o = self.loops[0]
        a = sum(p[0] for p in o) / len(o)
        b = sum(p[1] for p in o) / len(o)
        return self.p3(a, b, self.t / 2)

    def faces(self):
        """[(깊이, 화면 점들 목록[루프], 색)] — 보이는 면만."""
        out = []
        cross = (self.A[1] * self.B[2] - self.A[2] * self.B[1], self.A[2] * self.B[0] - self.A[0] * self.B[2], self.A[0] * self.B[1] - self.A[1] * self.B[0])
        sgn = 1 if dot(cross, self.N) > 0 else -1   # 2D 반시계가 N 쪽에서 보아 반시계인지
        for s, nrm in ((0.0, mul(self.N, -1)), (self.t, self.N)):
            if dot(nrm, D) < 0:
                loops = [[proj(self.p3(a, b, s)) for a, b in lp] for lp in self.loops]
                out.append((dot(self.p3(*self._mid(), s), D), loops, shade(self.color, nrm), True))
        for li, lp in enumerate(self.loops):
            area = sum(lp[i - 1][0] * lp[i][1] - lp[i][0] * lp[i - 1][1] for i in range(len(lp))) / 2
            ccw = (area > 0) == (li == 0)          # 재료가 왼쪽이면 바깥 법선 = (dy, -dx)
            for i in range(len(lp)):
                (a0, b0), (a1, b1) = lp[i - 1], lp[i]
                da, db = a1 - a0, b1 - b0
                L = math.hypot(da, db)
                if L < 1e-9:
                    continue
                na, nb = (db / L, -da / L) if ccw else (-db / L, da / L)
                n3 = add(mul(self.A, na), mul(self.B, nb))
                if dot(n3, D) >= -1e-9:
                    continue
                q = [self.p3(a0, b0, 0), self.p3(a1, b1, 0), self.p3(a1, b1, self.t), self.p3(a0, b0, self.t)]
                dep = sum(dot(x, D) for x in q) / 4
                out.append((dep, [[proj(x) for x in q]], shade(self.color, n3), False))
        return out

    def _mid(self):
        o = self.loops[0]
        return sum(p[0] for p in o) / len(o), sum(p[1] for p in o) / len(o)


def proj(p):
    return dot(p, R) * S, -dot(p, U) * S


def box(name, x0, x1, y0, y1, z0, z1, color, group=None):
    return Solid(name, [(x0, y0), (x1, y0), (x1, y1), (x0, y1)], [], (0.0, 0.0, z0), (1, 0, 0), (0, 1, 0), (0, 0, 1), z1 - z0, color, group)


# ---------------------------------------------------------------- 장면
def scene():
    pcs = {n: (G.path_flat(o, 15.0), [G.path_flat(h[1], 15.0) if h[0] == "p" else circle(h[1], h[2], h[3]) for h in hs])
           for n, o, hs, _w in G.sheet_pieces() + G.doubler_pieces()}
    yoff = G.V_TOP + G.IH - G.PH
    C, TW, TP = G.CLR_SIDE, G.TW, G.TP
    place = {
        "앞벽": ((0, 0, -TW), (1, 0, 0), (0, 1, 0), (0, 0, 1), TW, "box"),
        "옆벽 왼 (USB)": ((-TW, 0, 0), (0, 0, 1), (0, 1, 0), (1, 0, 0), TW, "box"),
        "옆벽 오른": ((G.IW, 0, 0), (0, 0, -1), (0, 1, 0), (1, 0, 0), TW, "box"),
        "바닥": ((0, -TW, 0), (1, 0, 0), (0, 0, 1), (0, 1, 0), TW, "box"),
        "뚜껑": ((0, G.IH, 0), (1, 0, 0), (0, 0, 1), (0, 1, 0), TW, "lid"),
        "TFT 지지판": ((0, 0, G.Z_PLATE_F), (1, 0, 0), (0, 1, 0), (0, 0, 1), TP, "tft"),
        "판1": ((C, yoff, G.Z_P1), (1, 0, 0), (0, 1, 0), (0, 0, 1), TP, "P1"),
        "판2": ((G.BW + C, yoff, G.Z_P2), (-1, 0, 0), (0, 1, 0), (0, 0, 1), TP, "P2"),
        "판3": ((C, yoff, G.Z_P3), (1, 0, 0), (0, 1, 0), (0, 0, 1), TP, "P3"),
    }
    out = []
    for n, (o, hs) in pcs.items():
        if n.startswith("보강판"):
            out.append(Solid(n, o, hs, (0, 0, G.Z_PLATE_B), (1, 0, 0), (0, 1, 0), (0, 0, 1), G.DBL_T, FORMEX, "tft"))
            continue
        O, A, B, N, t, grp = place[n]
        out.append(Solid(n, o, hs, O, A, B, N, t, FORMEX, grp))
    # TFT 모듈 두 겹 (2026-12-12 사용자: 화면 유리가 앞벽 창 안으로, TFT는 앞벽 안쪽에 양면 테이프 → 상자에 남음):
    # PCB 77 × 43 + SD 슬롯 (초록), 화면 유리 60.5 × 43 두께 4 (검정, 핀 쪽 10 띄움, 앞면 = 앞벽 바깥면)
    out.append(box("TFT", G.TFT_X0, G.TFT_X0 + G.TFT_W, G.TFT_Y0, G.TFT_Y0 + G.TFT_L, G.Z_TFT_PCB, G.Z_SD_B, "#66bb6a", "box"))   # 상자와 같이 (앞벽에 붙음)
    out.append(box("TFT", G.LCD_R[0], G.LCD_R[1], G.LCD_R[2], G.LCD_R[3], G.Z_LCD_F, G.Z_TFT_PCB, "#263238", "box"))
    out.append(box("TFT 유리", G.LCD_R[0], G.LCD_R[1], G.LCD_R[2], G.LCD_R[3], G.Z_LCD_F, G.Z_LCD_F + 0.01, "#263238", "box"))   # 유리 앞면만 (앞벽 뒤에 그려 창 안쪽 옆면을 가림)
    # 판 위 부품 (PARTS: 판1·판3은 앞면에서 앞으로, 판2는 뒷면에서 뒤로)
    for pnl, col, x0, x1, y0, y1, h, nm, _note in G.PARTS:
        c = col if isinstance(col, str) and col.startswith("#") else "#78909c"   # 생성기 부품 색 (MCU·전원·센서·기판)
        z0, z1 = G.part_body_z((pnl, col, x0, x1, y0, y1, h, nm, _note))   # 몸통 (양면 테이프·받침 뺌)
        out.append(box(nm, x0, x1, y0, y1, z0, z1, c, pnl))
    # SCD41 받침 (포맥스 3T × 4) + 양면 폼 테이프 1T (2026-12-12 사용자: 조립 순서도에 테이프를 꼭)
    rx0, rx1, ry0, ry1 = G.RISER_R
    out.append(box("SCD41 받침", rx0, rx1, ry0, ry1, G.Z_P2B + G.TAPE_T, G.Z_P2B + G.TAPE_T + G.RISER_H, "#e0e0e0", "P2"))
    for nm, x0, x1, y0, y1, za, zb in G.foam_tapes():
        grp = "box" if nm.startswith("TFT") else ("P1" if zb == G.Z_P1 else ("P3" if zb == G.Z_P3 else "P2"))
        out.append(box("양면 테이프 " + nm, x0, x1, y0, y1, za, zb, G.FOAM_COL, grp))
    return out


def circle(cx, cy, r, n=24):
    return [(cx + r * math.cos(2 * math.pi * k / n), cy + r * math.sin(2 * math.pi * k / n)) for k in range(n)]


# ---------------------------------------------------------------- SVG
class Doc:
    def __init__(self):
        self.o = []

    def poly(self, loops, ox, oy, fill, sw=0.8, stroke="#37474f", op=1.0):
        d = " ".join("M" + " L".join(f"{ox + x:.1f},{oy + y:.1f}" for x, y in lp) + " Z" for lp in loops)
        self.o.append(f'<path d="{d}" fill="{fill}" fill-rule="evenodd" stroke="{stroke}" stroke-width="{sw}" stroke-linejoin="round" opacity="{op}"/>')

    def text(self, x, y, s, size=15, fill="#222", anchor="start", weight=400):
        s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
        self.o.append(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" fill="{fill}" text-anchor="{anchor}" font-weight="{weight}">{s}</text>')

    def line(self, x1, y1, x2, y2, c="#455a64", sw=1.0, extra=""):
        self.o.append(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{c}" stroke-width="{sw}" {extra}/>')


def fit(solids, region, extra=()):
    """조각들의 화면 범위 (S = 1)를 region (x0, y0, x1, y1) 안에 맞추는 배율·원점. extra = 더 넣을 3D 점."""
    global S
    S = 1.0
    pts = [proj(so.p3(a, b, s)) for so in solids for a, b in so.loops[0] for s in (0.0, so.t)] + [proj(p) for p in extra]
    x0, x1 = min(p[0] for p in pts), max(p[0] for p in pts)
    y0, y1 = min(p[1] for p in pts), max(p[1] for p in pts)
    k = min((region[2] - region[0]) / (x1 - x0), (region[3] - region[1]) / (y1 - y0))
    S = k
    ox = (region[0] + region[2]) / 2 - (x0 + x1) / 2 * k
    oy = (region[1] + region[3]) / 2 - (y0 + y1) / 2 * k
    return ox, oy


# 그리는 층 (먼 것 → 가까운 것). 중심점 깊이만으로 정렬하면 큰 판과 작은 조각 사이에서 틀림
# (2026-12-08 사용자 지적: 받침판 뒤 덧판 왼위가 앞벽·받침판 위에 그려짐). 판들이 Z로 쌓였으므로 층을 먼저 정하고,
# 같은 층 안에서만 중심점 깊이로 정렬. 보는 쪽 = 앞(−Z)·왼(−X)·위(+Y) → 옆벽 오른·바닥은 가장 먼저, 앞벽·옆벽 왼·뚜껑은 가장 나중.
FAR_WALLS, NEAR_WALLS = ("옆벽 오른", "바닥"), ("앞벽", "옆벽 왼 (USB)", "뚜껑")
INNER_RANK = {"판3": 0, "P3": 1, "P2": 1, "판2": 2, "판1": 3, "P1": 4, "보강판": 5, "TFT 지지판": 6, "TFT": 7}


def layer(so, exploded):
    if so.name == "TFT 유리":   # 유리가 앞벽 창을 채움 (앞면 평평) → 앞벽 창 안쪽 옆면을 가림
        return 9.5 if not exploded else INNER_RANK["TFT"]
    if so.name in FAR_WALLS:
        return -1
    if so.name in NEAR_WALLS:
        return 9 if so.group == "lid" or not exploded else -1   # 빼낸 그림: 상자는 흐리게 맨 먼저, 뚜껑은 맨 나중
    if so.name.startswith("보강판"):
        return INNER_RANK["보강판"]
    if exploded and so.group in ("P1", "P2", "P3", "tape"):     # 펼친 판 묶음: 판 → 경첩 테이프 → 부품 (모두 앞면 쪽)
        return 0 if so.name in ("판1", "판2", "판3") else (0.5 if so.group == "tape" else 1)
    return INNER_RANK.get(so.name, INNER_RANK.get(so.group, 1))


def draw(doc, solids, ox, oy, faded=(), exploded=False):
    for so in sorted(solids, key=lambda s: (layer(s, exploded), -dot(s.centroid(), D))):   # 먼 층부터, 층 안에서는 먼 조각부터
        fs = sorted(so.faces(), key=lambda f: (f[3], -f[0]))             # 옆면 → 앞면
        op = 0.3 if so.group in faded else 1.0
        for _d, loops, col, _main in fs:
            doc.poly(loops, ox, oy, col, 0.7, "#455a64", op)


def labels(doc, ox, oy, items, x_left, x_right, y_min, y_max, gap=40):
    """이름표 자동 배치: items = [(3D 점, 글, "L"|"R")]. 쪽마다 점의 화면 y 순으로 세우고 겹치지 않게 gap 이상 띄움."""
    for side in ("L", "R"):
        rows = sorted(((proj(p), t) for p, t, sd in items if sd == side), key=lambda r: r[0][1])
        ys, last = [], y_min - gap
        for (x, y), _t in rows:
            yy = max(oy + y, last + gap)
            ys.append(yy)
            last = yy
        over = last - y_max
        if over > 0:                         # 아래로 넘치면 위로 밀어 올림
            ys = [max(y_min + k * gap, yy - over) for k, yy in enumerate(ys)]
        for ((x, y), t), ty in zip(rows, ys):
            tx = x_left if side == "L" else x_right
            ax, ay = ox + x, oy + y
            doc.o.append(f'<circle cx="{ax:.1f}" cy="{ay:.1f}" r="3" fill="#d84315"/>')
            ex = tx + (12 if side == "L" else -12)
            doc.line(ax, ay, ex, ty - 5, "#d84315", 1.1)
            doc.line(ex, ty - 5, tx, ty - 5, "#d84315", 1.1)
            lines = t.split("\n")
            for k, ln in enumerate(lines):
                doc.text(tx + (-6 if side == "L" else 6), ty + k * 19, ln, 15 if k == 0 else 13,
                         "#bf360c" if k == 0 else "#6d4c41", "end" if side == "L" else "start", 700 if k == 0 else 400)


def dim(doc, ox, oy, p0, p1, off, label, at=0.5):
    """3D 두 점 사이 치수: 화면에서 off (px 벡터)만큼 띄운 선 + 글자."""
    a, b = proj(p0), proj(p1)
    ax, ay, bx, by = ox + a[0] + off[0], oy + a[1] + off[1], ox + b[0] + off[0], oy + b[1] + off[1]
    doc.line(ox + a[0], oy + a[1], ax, ay, "#90a4ae", 0.8)
    doc.line(ox + b[0], oy + b[1], bx, by, "#90a4ae", 0.8)
    doc.line(ax, ay, bx, by, "#1565c0", 1.3, 'marker-start="url(#ar)" marker-end="url(#ar)"')
    mx, my = ax + (bx - ax) * at, ay + (by - ay) * at
    n = math.hypot(*off) or 1
    doc.text(mx + off[0] / n * 16, my + off[1] / n * 16 + 5, label, 15, "#0d47a1", "middle", 700)


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    W, H = 1900, 1150
    doc = Doc()
    IW, IH, ID, TW = G.IW, G.IH, G.ID, G.TW
    FH = G.FOOT_H
    TOP = 135
    # ---------------- 왼쪽: 총조립
    sol = scene()
    ox, oy = fit(sol, (235, TOP + 40, 600, H - 130))
    draw(doc, sol, ox, oy)
    dim(doc, ox, oy, (-TW, -TW - FH, -TW), (IW + TW, -TW - FH, -TW), (14, 26), f"폭 {G.OW:g}")
    dim(doc, ox, oy, (-TW, -TW - FH, -TW), (-TW, -TW - FH, ID), (-14, 26), f"깊이 {G.OD:.1f}")
    dim(doc, ox, oy, (IW + TW, -TW - FH, -TW), (IW + TW, IH + TW, -TW), (30, 0), f"높이 {G.OH_T:g}", 0.85)
    acx = G.TFT_X0 + G.TFT_W / 2
    labels(doc, ox, oy, [
        ((IW * 0.25, IH + TW, ID * 0.6), "뚜껑 · 통기구\n끼움, 뒤에서 밀어 올려 뺌", "L"),
        ((-TW, IH - G.EAR_H / 2, G.Z_P1 + 1), "옆벽 걸림 탭 노치\n판 걸림 탭을 걸어 높이를 맞춤", "L"),
        ((-TW, G.USB_Y, G.USB_Z), "USB-C 구멍 (왼쪽 옆벽)\n12.8 × 6.9, 앵글 플러그", "L"),
        ((-TW, 20, ID * 0.45), "옆벽 바닥 탭 구멍\n바닥 탭이 끼움 (접착)", "L"),
        ((acx, G.LCD_C[1] + 20, -TW), "앞벽 TFT 개구부 = 화면 유리 크기\n유리 앞면 = 앞벽 바깥면 (평평)", "R"),
        ((IW + TW, IH * 0.55, -TW), "핑거 조인트 (ㄹ자)\n앞벽·옆벽·바닥 접착", "R"),
        ((IW / 2, -TW - FH * 0.4, -TW), f"스탠드 {FH:g} (앞벽·옆벽 연장)\n앞 사다리꼴 컷아웃 = 바닥 흡기", "R"),
    ], 225, 690, TOP + 30, H - 120, 52)
    doc.text(40, 60, "① 총조립 (앞·왼쪽·위에서 봄)", 24, "#111", "start", 700)
    doc.text(40, 88, f"바깥 {G.OW:g} × {G.OH_T:g} × {G.OD:.1f} (폭 × 높이 × 깊이, 스탠드 {FH:g} 포함) · 안 {IW:g} × {IH:g} × {ID:.1f}", 15, "#444")
    doc.text(40, 110, f"포맥스 {G.TW:g}T · {G.TOOL_NOTE}", 15, "#444")
    doc.text(40, 132, "뒷벽 없음: 판3이 장치 뒷면 (옆벽·바닥·뚜껑은 판3보다 조금 더 뒤로)", 15, "#444")

    # ---------------- 오른쪽 ②: 위 = Z접기 판 묶음을 펼친 모양, 아래 = 상자 + 받침판·뚜껑을 위로 빼냄
    # 2026-12-08 사용자 "부품들을 다 판에 붙여줘": 판을 Z로만 벌리면 판2 뒷면 부품 (ZE07·SCD41)이 보이지 않는 면에 붙어
    # 공중에 뜬 것처럼 보임 → 경첩대로 펼쳐 세 판의 부품 면이 모두 앞을 보게 그림 (부품은 판과 같은 변환으로 움직임)
    GAP = 10.0                                      # 펼친 판 사이 (귀 2 + 2 보다 넓게)
    C = G.CLR_SIDE
    xh, zh = (IW - C) + GAP / 2, (G.Z_P1 + G.Z_P2B) / 2   # 경첩 1 축: 판1 오른 가장자리, 판1 앞면 ↔ 판2 뒷면 가운데
    dx3, dz3 = 2 * xh - 2 * C + GAP, G.Z_P1 - G.Z_P3      # 판3: 판2 (뒤집힘) 오른쪽으로, 판1 앞면과 같은 면

    def unfold_pt(g, q):
        x, y, z = q
        if g == "P2":                               # 경첩 1 축 둘레로 180° (뒷면이 앞으로)
            return (2 * xh - x, y, 2 * zh - z)
        if g == "P3":
            return (x + dx3, y, z + dz3)
        return q

    strip, lower = [], []
    for so in scene():
        if so.group in ("P1", "P2", "P3"):
            if so.group == "P2":
                so.O = unfold_pt("P2", so.O)
                so.A, so.B, so.N = [(-v[0], v[1], -v[2]) for v in (so.A, so.B, so.N)]
            elif so.group == "P3":
                so.O = unfold_pt("P3", so.O)
            strip.append(so)
        else:
            lower.append(so)
    # 경첩 테이프 (펼친 틈을 덮는 띠, 판 앞면에 그림)
    T1, T2 = G.TAPE1_Y, G.TAPE2_Y
    x2r = 2 * xh - C                                # 판2 (뒤집힘) 오른 가장자리 = 경첩 2 자리
    # 2026-12-12 사용자: 경첩마다 위·아래 두 곳 (G.TAPES1·TAPES2)
    tapes = [box("테이프 힌지 1", IW - C - 3, IW - C + GAP + 3, t[0], t[1], G.Z_P1 - 0.4, G.Z_P1, G.TAPE, "tape") for t in G.TAPES1]
    tapes += [box("테이프 힌지 2", x2r - 3, x2r + GAP + 3, t[0], t[1], G.Z_P1 - 0.4, G.Z_P1, G.TAPE, "tape") for t in G.TAPES2]
    strip += tapes
    LY = 16.0
    lift = {"lid": (0, LY + 52, 22), "tft": (0, LY, -48)}
    for so in lower:
        if so.group in lift:
            so.off = lift[so.group]
    # 위·아래 그림은 각자 배율 (같은 배율이면 긴 판 묶음이 너무 작아짐)
    R1, R2 = (1090, TOP + 15, 1620, 520), (1170, 580, 1530, H - 90)
    o1 = fit(strip, R1)
    draw(doc, strip, *o1, exploded=True)
    U = unfold_pt
    labels(doc, *o1, [
        ((G.MCU_X0 + 10, G.MCU_Y0 + G.MCU_W * 0.5, G.Z_P1 - 6), "판1 앞면: NodeMCU-32S\n레인 5단 · 1000µF ×2 · AMS1117", "L"),
        ((IW - C + GAP / 2, sum(T1) / 2, G.Z_P1 - 0.4), "테이프 힌지 1 (천 테이프)\n조립: 판1·판2 등을 맞댐", "L"),
        (U("P2", (17.3, 70.7, G.Z_P2B + G.ZE_H)), f"판2 뒷면: ZE07-CO · SCD41\n(SCD41은 받침 {G.TP:g}T × {G.RISER_N} 위)", "L"),
        (U("P3", (36, 30, G.Z_P3 - 22)), "판3 앞면: SEN68\n(판3 = 장치 뒷면, 센서 개구부)", "R"),
        (U("P3", (12, 52, G.Z_P3 - 13.5)), "판3 앞면: SHT45\n(SEN6x 보드는 SEN68 옆면)", "R"),
        ((x2r + GAP / 2, sum(T2) / 2, G.Z_P1 - 0.4), "테이프 힌지 2 (천 테이프)\n조립: 판2 ↔ 판3, 선이 건넘", "R"),
    ], 1070, 1650, TOP + 30, 520, 50)
    o2 = fit(lower, R2)
    draw(doc, lower, *o2, faded=("box",), exploded=True)
    for q0, q1 in (((IW / 2, IH + LY + 52 + 30, ID / 2 + 22), (IW / 2, IH + 8, ID / 2 + 22)),
                   ((IW + 10, LY + 40, -48), (IW + 10, 10, -48))):
        a, b = proj(q0), proj(q1)
        doc.line(o2[0] + a[0], o2[1] + a[1], o2[0] + b[0], o2[1] + b[1], "#2e7d32", 2.4, 'marker-end="url(#ag)"')
    labels(doc, *o2, [
        (add((IW * 0.3, IH + TW, ID * 0.5), lift["lid"]), "뚜껑 (끼움)\n걸림 탭을 눌러 판 높이를 고정", "L"),
        ((-TW, IH * 0.35, ID * 0.5), "접착한 상자\n앞벽 · 옆벽 2 · 바닥", "L"),
        ((G.TFT_X0, G.TFT_Y0 + G.TFT_L * 0.2, G.Z_SD_B), f"TFT (상자에 남음)\n유리 → 앞벽 개구부, PCB 끝 띠 양면 테이프 {G.TFT_TAPE_T:g}", "L"),
        (add((G.TFT_X0 + G.TFT_W, G.TFT_Y0 + G.TFT_L * 0.8, G.Z_PLATE_F), lift["tft"]), f"TFT 지지판: 걸림 탭을 옆벽 위 끝에 걸침\n→ 앞으로 당김 → {G.PLATE_DROP:g} 내림\n보강판 {G.DBL_T:g}T ×{len(G.PLATE_HOLES)}, 인서트 구멍만", "R"),
        ((IW, IH * 0.75, ID * 0.5), "패널 어셈블리 자리\n(위 그림을 접어 넣음)", "R"),
    ], 1150, 1560, 580, H - 100, 60)
    doc.text(870, 60, "② 끼움 부품", 24, "#111", "start", 700)
    doc.text(870, 88, "위: Z접기 패널 어셈블리 (판1·판2·판3)를 테이프 힌지대로 펼친 모양. 판2는 뒤집혀 뒷면 부품이 보임. 부품은 실제 붙는 면에 그대로", 15, "#444")
    doc.text(870, 110, "아래: 끼우는 순서 (바꿀 수 없음) TFT (유리를 앞벽 개구부에, 양면 테이프) → TFT 지지판 (걸침 → 당김 → 내림) → 패널 어셈블리 (접어서, 지지판 뒤에만, 1.5 뒤로 물려 내림 → 걸림 탭이 옆벽 위에서 앞으로) → TFT 점퍼 (판1+판2 위 컷아웃으로) → 뚜껑 (초록 화살표)", 15, "#444")
    doc.line(900, 550, W - 40, 550, "#eceff1", 1.2)
    doc.poly([[(870, 122), (892, 122), (892, 132), (870, 132)]], 0, 0, G.FOAM_COL, 0.8, G.FOAM_EDGE)
    doc.text(898, 132, f"양면 폼 테이프 {G.TAPE_T:g}T (부품 ↔ 판, SCD41 받침 위아래, TFT PCB 띠 ↔ 앞벽)", 13, "#5d4037", "start", 700)
    doc.poly([[(1420, 122), (1442, 122), (1442, 132), (1420, 132)]], 0, 0, G.TAPE, 0.8, "#8d6e63")
    doc.text(1448, 132, f"테이프 힌지 (천 테이프) {G.HINGE_TAPE_T:g} (tesa)", 13, "#5d4037", "start", 700)
    doc.text(W - 40, 30, G.VERSION_NOTE, 15, "#c62828", "end", 700)
    doc.text(40, H - 30, "gen_case_isometric.py ← gen_fold_case_draft.py 값 그대로 (판 모양·구멍·도그본·부품 자리). 안 부품은 단순 상자, 배선은 생략", 13, "#777")

    svg = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
           '<defs><marker id="ar" viewBox="0 0 10 10" refX="5" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">'
           '<path d="M0,1 L10,5 L0,9 z" fill="#1565c0"/></marker>'
           '<marker id="ag" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="8" markerHeight="8" orient="auto">'
           '<path d="M0,0 L10,5 L0,10 z" fill="#2e7d32"/></marker></defs>',
           '<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}</style>',
           f'<rect width="{W}" height="{H}" fill="#ffffff"/>',
           f'<line x1="850" y1="30" x2="850" y2="{H - 60}" stroke="#cfd8dc" stroke-width="1.5"/>'] + doc.o + ["</svg>"]
    path = G.case_path("case-isometric.svg")
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(svg))
    print("wrote", path)


if __name__ == "__main__":
    main()
