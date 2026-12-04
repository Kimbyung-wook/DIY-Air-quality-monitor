# -*- coding: utf-8 -*-
"""Z접기 판 전개 평면도 + 케이스 끼움 초안 (DEC-HW-13).

실행: python docs/gen_fold_case_draft.py
  → docs/fold-panel-top.svg     (1) Z접기 판을 펼친 평면도, 부품면(위)에서 봄
  → docs/case-fold-assembly.svg (2) 부품을 뺀 케이스 + 접은 판의 끼움 (평면·정면·측면 단면, 귀 상세)

좌표 (mm): X = 앞에서 봤을 때 왼쪽→오른쪽 (케이스 안쪽 0~IW), Y = 안쪽 바닥 0 → 뚜껑 아래면 IH,
Z = 앞벽 안쪽 0 → 뒤. 판 안 좌표 u = 펼친 판 왼쪽→오른쪽 (몸통 0~BW), v = 판 위 끝 0 → 아래.
모든 치수는 초안 (≈): 포맥스 두께·부품 크기 실측 후 아래 상수만 고쳐 다시 실행.
부품 배치는 case-layout-v5 (gen_case_layout_v5.py) 표를 판 폭에 맞춰 옮긴 것.
"""
import os

# ---------------------------------------------------------------- 치수 (초안)
TP = 2.0            # Z접기 판 포맥스 두께 (2T 가정, 실측 필요)
TW = 3.0            # 케이스 판(벽·바닥·뚜껑) 포맥스 두께 (3T 가정)
IW, IH = 50.0, 86.0  # 케이스 안쪽 폭·높이 (초안 5)
CLR_SIDE = 2.0      # 판 몸통 ↔ 옆벽 틈 (경첩 테이프 고리가 들어갈 자리)
BW = IW - 2 * CLR_SIDE          # 판 몸통 폭 46
EAR_IN = 1.0        # 귀 끝이 옆벽 두께 안으로 들어가는 깊이 (벽 바깥면까지 TW-EAR_IN 남김)
EAR_W = CLR_SIDE + EAR_IN       # 귀 돌출 3
EAR_H = 4.0         # 귀 높이 = 옆벽 위 노치 깊이
TONGUE = 1.5        # 판 위·아래 끝이 뚜껑·바닥 슬롯에 들어가는 길이
SLOT_CLR = 0.2      # 슬롯·노치 한쪽 틈 (두께 방향)
SLOT_END = 0.2      # 바닥·뚜껑 슬롯 길이 방향 한쪽 틈 (좌우 위치는 이 슬롯이 정함)
PH = IH + 2 * TONGUE            # 판 전체 높이 89
EAR_V0 = TONGUE                 # 귀 위 끝 = 뚜껑 아래면 (v 좌표)
GAP1 = 2 * EAR_W + 1.0          # 경첩 1 (판1|판2 산접기) 펼친 틈: 마주 보는 귀 둘 + 1
# 깊이 쌓기 (초안 5 + 판 두께 TP): TFT 5.8, 선 1, 판1 부품 8, 판1, 판2, 판2 센서 21.3, 개스킷 1, 판3, 뒤 공기층
Z_P1 = 5.8 + 1.0 + 8.0          # 판1 앞면 14.8
Z_P2 = Z_P1 + TP                # 판2 앞면 (판1 뒷면과 맞닿음) 16.8
Z_P2B = Z_P2 + TP               # 판2 뒷면 = 센서 쪽 18.8
Z_P3 = Z_P2B + 21.3 + 1.0       # 판3 앞면 41.1
Z_P3B = Z_P3 + TP               # 43.1
REAR_AIR = 2.4                  # 판3 ↔ 뒷벽 공기층 (통풍구 개스킷 자리)
ID = Z_P3B + REAR_AIR           # 안쪽 깊이 45.5
GAP2 = Z_P3 - Z_P2B             # 경첩 2 (판2|판3 골접기) 펼친 틈 = 마주 보는 부품면 사이 22.3
OW, OH, OD = IW + 2 * TW, IH + 2 * TW, ID + 2 * TW
TAPE_V = (9.0, 80.0)            # 경첩 테이프 세로 범위 (귀·슬롯 혀를 피함)

UI, MCU, SEN, PWR, BRD, WIRE = "#6a1b9a", "#3949ab", "#2e7d32", "#c62828", "#8d6e63", "#455a64"
FOREX, CASE, TAPE = "#eceff1", "#cfd8dc", "#d7a86e"


class Svg:
    def __init__(self, w, h):
        self.w, self.h, self.o = w, h, []
        self.e(f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">')
        self.e('<defs><pattern id="hatch" width="7" height="7" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">'
               '<line x1="0" y1="0" x2="0" y2="7" stroke="#90a4ae" stroke-width="1.6"/></pattern>'
               '<pattern id="vent" width="10" height="10" patternUnits="userSpaceOnUse"><circle cx="5" cy="5" r="2.4" fill="#90a4ae"/></pattern>'
               '<marker id="arr" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">'
               '<path d="M0,0 L10,5 L0,10 z" fill="#37474f"/></marker></defs>')
        self.e('<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}</style>')
        self.rect(0, 0, w, h, "#ffffff")

    def e(self, s):
        self.o.append(s)

    def text(self, x, y, s, size=12, fill="#222", weight=400, anchor="start", extra=""):
        s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
        self.e(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" font-weight="{weight}" fill="{fill}" '
               f'text-anchor="{anchor}" {extra}>{s}</text>')

    def rect(self, x, y, w, h, fill, stroke="none", sw=1, rx=0, extra=""):
        self.e(f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" rx="{rx}" fill="{fill}" '
               f'stroke="{stroke}" stroke-width="{sw}" {extra}/>')

    def line(self, x1, y1, x2, y2, color="#222", sw=1, extra=""):
        self.e(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{color}" stroke-width="{sw}" {extra}/>')

    def poly(self, pts, fill, stroke="#455a64", sw=1.5, extra=""):
        d = " ".join(f"{x:.1f},{y:.1f}" for x, y in pts)
        self.e(f'<polygon points="{d}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}" {extra}/>')

    def dim_h(self, x1, x2, y, label, ext_from=None, size=11):
        """가로 치수선 (y = 치수선 높이, ext_from = 치수 보조선 시작 y)."""
        if ext_from is not None:
            self.line(x1, ext_from, x1, y + 4, "#78909c", 0.8)
            self.line(x2, ext_from, x2, y + 4, "#78909c", 0.8)
        self.line(x1, y, x2, y, "#37474f", 1, 'marker-start="url(#arr)" marker-end="url(#arr)"')
        self.text((x1 + x2) / 2, y - 4, label, size, "#0d47a1", 700, "middle")

    def dim_v(self, x, y1, y2, label, ext_from=None, size=11, side=-1):
        if ext_from is not None:
            self.line(ext_from, y1, x - 4 * side, y1, "#78909c", 0.8)
            self.line(ext_from, y2, x - 4 * side, y2, "#78909c", 0.8)
        self.line(x, y1, x, y2, "#37474f", 1, 'marker-start="url(#arr)" marker-end="url(#arr)"')
        ty = (y1 + y2) / 2
        self.text(x + 6 * side, ty + 4, label, size, "#0d47a1", 700, "end" if side < 0 else "start")

    def save(self, name):
        self.e("</svg>")
        path = os.path.join(os.path.dirname(os.path.abspath(__file__)), name)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(self.o))
        print("wrote", path)


def panel_outline(ox, oy, s, ears=(True, True)):
    """펼친 판 외곽 (몸통 + 위 귀). ox,oy = 몸통 왼쪽 위 (u=0, v=0) 화면 좌표."""
    p = lambda u, v: (ox + u * s, oy + v * s)
    pts = [p(0, 0), p(BW, 0)]
    if ears[1]:
        pts += [p(BW, EAR_V0), p(BW + EAR_W, EAR_V0), p(BW + EAR_W, EAR_V0 + EAR_H), p(BW, EAR_V0 + EAR_H)]
    pts += [p(BW, PH), p(0, PH)]
    if ears[0]:
        pts += [p(0, EAR_V0 + EAR_H), p(-EAR_W, EAR_V0 + EAR_H), p(-EAR_W, EAR_V0), p(0, EAR_V0)]
    return pts


# ---------------------------------------------------------------- 부품 (초안 5 표를 판 좌표로: u = x − 1, v = y + 3.5)
# (판, 색, x0, x1, y0, y1, 높이, 라벨)   x·y는 gen_case_layout_v5.py 패널 좌표
PARTS = [
    ("P1", MCU, 1.0, 26.4, 1.0, 7.2, 3.3, "안테나"),
    ("P1", MCU, 1.0, 26.4, 7.2, 69.9, 5.0, "ESP32-S3"),
    ("P1", MCU, 2.7, 24.7, 69.9, 79.0, 3.3, "USB-C ×2"),
    ("P1", BRD, 28.6, 46.4, 10.0, 27.8, 2.6, "레인 6×6"),
    ("P1", PWR, 28.0, 39.0, 29.5, 46.5, 3.4, "AMS1117"),
    ("P1", PWR, 39.5, 47.0, 36.5, 50.0, 3.0, "분압"),
    ("P1", PWR, 28.0, 44.0, 51.5, 63.5, 8.0, "470µF ×2"),
    ("P1", PWR, 28.0, 44.0, 66.0, 78.0, 8.0, "470µF ×2"),
    ("P2", SEN, 1.0, 23.4, 1.0, 26.4, 18.3, "ZE07-CO"),
    ("P2", SEN, 1.0, 26.6, 27.0, 82.0, 21.3, "SEN68"),
]
KEEP = [("P1", 28.0, 47.0, 1.0, 9.0, "안테나 옆 비움"), ("P2", 28.0, 47.0, 1.0, 81.0, "판3 센서가 접혀 오는 자리 (비움)")]
# 판3: 초안 5에서 판2 좌표로 적은 것 → 판3 좌표 x3 = 48 − x2
P3_PARTS = [
    (SEN, 30.0, 46.0, 4.0, 25.0, 8.1, "SCD41"),
    (PWR, 34.0, 42.0, 31.0, 43.0, 8.0, "470µF"),
    (SEN, 29.0, 46.8, 55.0, 80.4, 4.5, "SHT45"),
]
WINDOWS = [("SEN68 흡·배기", 3.0, 25.0, 30.0, 80.0), ("ZE07 캔", 6.0, 19.0, 7.0, 21.0),
           ("SCD41", 33.0, 43.0, 9.0, 19.0), ("SHT45", 33.0, 43.0, 62.0, 74.0)]


def to_uv(x0, x1, y0, y1):
    return x0 - 1.0, x1 - 1.0, y0 + 3.5, y1 + 3.5


def draw_top():
    S = 4.6
    U_P = {"P1": 0.0, "P2": BW + GAP1, "P3": 2 * BW + GAP1 + GAP2}
    total_u = U_P["P3"] + BW
    ox0, oy0 = 90.0, 190.0
    W = int(ox0 * 2 + (total_u + 2 * EAR_W) * S + 200)
    sv = Svg(W, 1000)
    sv.text(40, 40, "Z접기 판 — 펼친 평면도 (부품면 = 위)  초안", 22, weight=700)
    sv.text(40, 66, f"판 3장 + 테이프 경첩 2곳. 모든 부품이 위를 봄 → 접으면 앞에서 뒤로 판1·판2·판3", 13, "#555")
    sv.text(40, 88, f"(판1 부품 → 앞, 판2 부품 → 뒤, 판3 부품 → 앞). 포맥스 판 {TP:g}T 가정, 치수 mm, 모두 실측 전 초안", 13, "#555")
    sv.text(40, 110, "부품 배치는 케이스 배치 초안 5를 그대로 옮김 → 부품 실측 뒤 판 가장자리 여유(테이프·귀 자리)를 두고 다시 배치", 13, "#555")
    px = lambda k: ox0 + EAR_W * S + U_P[k] * S
    titles = {"P1": "판 1: ESP32 + 레인 기판·전원 소자", "P2": "판 2: SEN68 · ZE07", "P3": "판 3: SCD41 · SHT45 (창 있음)"}

    # 경첩 테이프 (판 아래 깔기 전에 그림)
    for a, b, kind, col in (("P1", "P2", "경첩 1 · 산접기", "#1565c0"), ("P2", "P3", "경첩 2 · 골접기", "#d32f2f")):
        xa, xb = px(a) + BW * S, px(b)
        sv.rect(xa - 4 * S, oy0 + TAPE_V[0] * S, (xb - xa) + 8 * S, (TAPE_V[1] - TAPE_V[0]) * S, TAPE + "aa", TAPE, 1)
        xm = (xa + xb) / 2
        sv.line(xm, oy0 - 14, xm, oy0 + PH * S + 14, col, 2, 'stroke-dasharray="9 5"')
        sv.text(xm, oy0 - 22, kind, 12, col, 700, "middle")

    for k in ("P1", "P2", "P3"):
        sv.poly(panel_outline(px(k), oy0, S), FOREX, "#455a64", 2)
        sv.text(px(k) + BW * S / 2, oy0 + PH * S + 30, titles[k], 13, "#263238", 700, "middle")
        # 슬롯 혀 (위·아래 TONGUE) 표시
        for v0 in (0.0, PH - TONGUE):
            sv.rect(px(k), oy0 + v0 * S, BW * S, TONGUE * S, "url(#hatch)", "none")
    sv.text(px("P1") - EAR_W * S, oy0 + PH * S + 52, "빗금 = 뚜껑·바닥 슬롯에 들어가는 혀 (위·아래 1.5). 귀 = 옆벽 위 노치에 걸려 높이를 정함", 11, "#546e7a")

    def box(k, u0, u1, v0, v1, col, lab, h=None, solid=False, keep=False):
        x, y, w, hh = px(k) + u0 * S, oy0 + v0 * S, (u1 - u0) * S, (v1 - v0) * S
        if keep:
            sv.rect(x, y, w, hh, "url(#hatch)", "#90a4ae", 1, 3, 'stroke-dasharray="5 4"')
            sv.text(x + w / 2, y + hh / 2, lab, 10, "#546e7a", 700, "middle")
            return
        sv.rect(x, y, w, hh, col + ("cc" if solid else "33"), col, 1.5, 3)
        sv.text(x + w / 2, y + hh / 2 - 1, lab, 11 if w > 60 else 9, "#fff" if solid else col, 700, "middle")
        if h is not None:
            sv.text(x + w / 2, y + hh / 2 + 12, f"높이 {h:g}", 9, "#e8f5e9" if solid else "#555", 400, "middle")

    for k, x0, x1, y0, y1, lab in KEEP:
        u0, u1, v0, v1 = to_uv(x0, x1, y0, y1)
        box(k, u0, min(u1, BW), v0, v1, None, lab, keep=True)
    for k, col, x0, x1, y0, y1, h, lab in PARTS:
        u0, u1, v0, v1 = to_uv(x0, x1, y0, y1)
        box(k, u0, min(u1, BW), v0, v1, col, lab, h)
    for lab, x0, x1, y0, y1 in WINDOWS:
        u0, u1, v0, v1 = to_uv(48 - x1, 48 - x0, y0, y1)
        sv.rect(px("P3") + u0 * S, oy0 + v0 * S, (u1 - u0) * S, (v1 - v0) * S, "url(#vent)", "#78909c", 1, 2, 'stroke-dasharray="4 3"')
    for col, x0, x1, y0, y1, h, lab in P3_PARTS:
        u0, u1, v0, v1 = to_uv(48 - x1, 48 - x0, y0, y1)
        box("P3", max(u0, 0), u1, v0, v1, col, lab, h, solid=True)
    sv.text(px("P3") + BW * S / 2, oy0 + PH * S + 48, "점무늬 = 판3 창 (뒷벽 통풍구와 맞춤)", 11, "#546e7a", 400, "middle")

    # 치수
    yb = oy0 + PH * S + 84
    sv.dim_h(px("P1"), px("P1") + BW * S, yb, f"몸통 {BW:g}", ext_from=oy0 + PH * S + 4)
    sv.dim_h(px("P1") + BW * S, px("P2"), yb, f"{GAP1:g}", ext_from=oy0 + PH * S + 4)
    sv.dim_h(px("P2"), px("P2") + BW * S, yb, f"몸통 {BW:g}", ext_from=oy0 + PH * S + 4)
    sv.dim_h(px("P2") + BW * S, px("P3"), yb, f"{GAP2:.1f}", ext_from=oy0 + PH * S + 4)
    sv.dim_h(px("P3"), px("P3") + BW * S, yb, f"몸통 {BW:g}", ext_from=oy0 + PH * S + 4)
    sv.dim_h(px("P1") - EAR_W * S, px("P3") + (BW + EAR_W) * S, yb + 34,
             f"펼친 전체 ≈ {total_u + 2 * EAR_W:.1f} (귀 포함)", ext_from=oy0 + (EAR_V0 + EAR_H) * S)
    sv.dim_v(px("P1") - EAR_W * S - 26, oy0, oy0 + PH * S, f"판 높이 {PH:g}", ext_from=px("P1") - EAR_W * S)
    # 귀 확대 치수 (판3 오른쪽 귀)
    ex = px("P3") + BW * S
    sv.dim_v(ex + EAR_W * S + 22, oy0 + EAR_V0 * S, oy0 + (EAR_V0 + EAR_H) * S, f"귀 {EAR_H:g}", ext_from=ex + EAR_W * S, side=1)
    sv.dim_v(ex + EAR_W * S + 22, oy0, oy0 + EAR_V0 * S, f"{TONGUE:g}", ext_from=ex, side=1, size=10)
    sv.dim_h(ex, ex + EAR_W * S, oy0 - 40, f"{EAR_W:g}", ext_from=oy0 + EAR_V0 * S)

    # 메모
    ny = yb + 90
    notes = [
        f"경첩 테이프(살구색)는 모두 부품면(위)에 붙임: 경첩 1은 접으면 바깥으로 감싸고(판1·판2 뒷면끼리 맞닿음), 경첩 2는 안쪽에서 {GAP2:.1f} 다리를 놓음",
        f"경첩 1 틈 {GAP1:g} = 마주 보는 귀 둘({EAR_W:g}×2) + 1: 펼쳐 놓았을 때 귀끼리 부딪히지 않게. 접으면 남는 테이프 고리가 판 옆 틈({CLR_SIDE:g})에 들어감",
        f"테이프는 v {TAPE_V[0]:g}~{TAPE_V[1]:g} 구간만 (위 귀·혀, 아래 혀를 피함). 천 테이프 또는 폴리이미드",
        "선 다발: 판1↔판2는 경첩 1 바깥을 돌아감, 판1↔판3은 경첩 1·2를 모두 건넘 → 테이프 위에 여유 고리로 고정. 판 관통 구멍은 아직 안 그림 (실측 후)",
        "부품이 판 가장자리(테이프 4mm 겹침, 귀 뿌리)에 걸리는 곳은 실측 후 재배치: ESP32 왼쪽 끝, SEN68·ZE07 왼쪽 끝",
    ]
    for i, s in enumerate(notes):
        sv.text(40, ny + i * 22, ("· " + s), 12, "#333")
    sv.h = int(ny + len(notes) * 22 + 20)
    sv.o[0] = f'<svg xmlns="http://www.w3.org/2000/svg" width="{sv.w}" height="{sv.h}" viewBox="0 0 {sv.w} {sv.h}">'
    sv.o[3] = f'<rect x="0" y="0" width="{sv.w}" height="{sv.h}" rx="0" fill="#ffffff" stroke="none" stroke-width="1" />'
    sv.save("fold-panel-top.svg")


# ---------------------------------------------------------------- (2) 케이스 끼움 초안
SLOTS = [("판1+판2", Z_P1, Z_P2B), ("판3", Z_P3, Z_P3B)]   # 같은 홈에 판1·판2가 등을 맞대고 들어감


def draw_assembly():
    S = 5.0
    sv = Svg(1800, 1390)
    sv.text(40, 40, "케이스 + 접은 Z접기 판 끼움 — 초안 (부품 뺌)", 22, weight=700)
    sv.text(40, 66, f"뚜껑을 떼고 접은 판 묶음을 위에서 아래로 밀어 넣음 → 귀가 옆벽 위 노치에 걸려 높이 결정 → 판 아래·위 혀가 바닥·뚜껑 슬롯에 들어가 좌우·앞뒤 결정 → 뚜껑 덮음 → 앞면 TFT 볼트. "
                    f"케이스 판 {TW:g}T · Z판 {TP:g}T 가정", 13, "#555")

    # ---------- A. 평면도 (뚜껑 뗌, 위에서. 아래 = 앞)
    ax, ay = 210, 210
    sv.text(ax - 50, ay - 70, "A. 평면도 (뚜껑 뗌, 위에서 봄 · 아래쪽 = 앞면)", 16, weight=700)
    X = lambda x: ax + (x + TW) * S
    Zp = lambda z: ay + (ID + TW - z) * S     # 앞(z=0)이 아래
    sv.rect(X(-TW), Zp(ID + TW), OW * S, OD * S, CASE, "#455a64", 2)
    sv.rect(X(0), Zp(ID), IW * S, ID * S, "#ffffff", "#90a4ae", 1)
    # 바닥 슬롯
    for _, z0, z1 in SLOTS:
        sv.rect(X(CLR_SIDE - SLOT_END), Zp(z1 + SLOT_CLR), (BW + 2 * SLOT_END) * S, (z1 - z0 + 2 * SLOT_CLR) * S, "url(#hatch)", "#78909c", 1)
    # 옆벽 노치
    for _, z0, z1 in SLOTS:
        for xw in (-TW, IW):
            sv.rect(X(xw), Zp(z1 + SLOT_CLR), TW * S, (z1 - z0 + 2 * SLOT_CLR) * S, "#ffffff", "#c62828", 1.2)
    # 판 (두께) + 귀
    for z0, lab in ((Z_P1, "판1"), (Z_P2, "판2"), (Z_P3, "판3")):
        sv.rect(X(CLR_SIDE - EAR_W), Zp(z0 + TP), (BW + 2 * EAR_W) * S, TP * S, "#b0bec5", "#37474f", 1)
        sv.rect(X(CLR_SIDE), Zp(z0 + TP), BW * S, TP * S, "#78909c", "#37474f", 1.2)
        sv.text(X(IW / 2), Zp(z0 + TP) + (-4 if lab != "판1" else TP * S + 14), lab, 12, "#263238", 700, "middle")
    # 경첩 테이프: 1 = 오른쪽 (판1·판2 바깥을 감쌈), 2 = 왼쪽 (판2 뒷면 ↔ 판3 앞면)
    xr = X(CLR_SIDE + BW)
    sv.e(f'<path d="M{xr - 4 * S:.1f},{Zp(Z_P1):.1f} L{xr:.1f},{Zp(Z_P1):.1f} Q{xr + 1.6 * S:.1f},{Zp(Z_P2):.1f} {xr:.1f},{Zp(Z_P2B):.1f} '
         f'L{xr - 4 * S:.1f},{Zp(Z_P2B):.1f}" fill="none" stroke="{TAPE}" stroke-width="4"/>')
    xl = X(CLR_SIDE)
    sv.e(f'<path d="M{xl + 4 * S:.1f},{Zp(Z_P2B):.1f} L{xl + 0.6 * S:.1f},{Zp(Z_P2B):.1f} L{xl + 0.6 * S:.1f},{Zp(Z_P3):.1f} '
         f'L{xl + 4 * S:.1f},{Zp(Z_P3):.1f}" fill="none" stroke="{TAPE}" stroke-width="4"/>')
    sv.text(X(IW) + TW * S + 12, Zp(Z_P2) + 4, "← 경첩 1 (산접기)", 11, "#1565c0", 700)
    sv.text(X(-TW) - 12, (Zp(Z_P2B) + Zp(Z_P3)) / 2, "경첩 2 (골접기) →", 11, "#d32f2f", 700, "end")
    # TFT, 통풍구
    sv.rect(X(3.6), Zp(5.8), 42.7 * S, 5.8 * S, UI + "22", UI, 1, 2, 'stroke-dasharray="5 3"')
    sv.text(X(IW / 2), Zp(5.8) + 5.8 * S / 2 + 4, "TFT (앞벽에 볼트, 별도)", 10, UI, 700, "middle")
    sv.rect(X(4), Zp(ID + TW), (IW - 8) * S, TW * S, "url(#vent)", "none")
    sv.text(X(IW / 2), Zp(ID + TW) - 6, "뒷벽 통풍구", 10, "#546e7a", 700, "middle")
    sv.text(X(IW / 2), Zp(-TW) + 18, "앞 (화면)", 12, "#263238", 700, "middle")
    # 치수
    sv.dim_h(X(0), X(IW), Zp(-TW) + 40, f"안쪽 {IW:g}", ext_from=Zp(0))
    sv.dim_h(X(-TW), X(IW + TW), Zp(-TW) + 66, f"바깥 {OW:g}", ext_from=Zp(-TW))
    sv.dim_v(X(IW + TW) + 150, Zp(0), Zp(ID), f"안쪽 {ID:.1f}", ext_from=X(IW + TW), side=1)
    sv.dim_v(X(-TW) - 120, Zp(0), Zp(Z_P1), f"{Z_P1:g}", ext_from=X(-TW), size=10)
    sv.dim_v(X(-TW) - 120, Zp(Z_P2B), Zp(Z_P3), f"{GAP2:.1f}", ext_from=X(-TW), size=10)
    sv.text(ax - 50, Zp(-TW) + 96, "빗금 = 바닥 관통 슬롯 (뚜껑에도 같은 자리), 빨강 = 옆벽 위 노치 (귀가 걸림)", 11, "#546e7a")

    # ---------- B. 정면 단면 (앞벽 뗌, 판1을 앞에서)
    bx, by = 770, 210
    sv.text(bx - 30, by - 70, "B. 정면 단면 (앞벽·TFT 뗌, 판1을 앞에서 봄)", 16, weight=700)
    Xb = lambda x: bx + (x + TW) * S
    Yb = lambda y: by + (IH + TW - y) * S
    # 바닥·뚜껑·옆벽
    sv.rect(Xb(-TW), Yb(0), OW * S, TW * S, CASE, "#455a64", 1.5)
    sv.rect(Xb(-TW), Yb(IH + TW), OW * S, TW * S, CASE, "#455a64", 1.5, 0, 'stroke-dasharray="6 3"')
    for xw in (-TW, IW):
        sv.rect(Xb(xw), Yb(IH), TW * S, IH * S, CASE, "#455a64", 1.5)
    # 노치 (옆벽 위, 판 단면 위치에서 잘린 모습)
    for xw in (-TW, IW):
        sv.rect(Xb(xw), Yb(IH), TW * S, EAR_H * S, "#ffffff", "#c62828", 1.2)
    # 슬롯 (바닥·뚜껑)
    sv.rect(Xb(CLR_SIDE - SLOT_END), Yb(0), (BW + 2 * SLOT_END) * S, TW * S, "#ffffff", "#78909c", 1)
    sv.rect(Xb(CLR_SIDE - SLOT_END), Yb(IH + TW), (BW + 2 * SLOT_END) * S, TW * S, "#ffffff", "#78909c", 1)
    # 판1 외곽 (case 좌표: 몸통 X CLR_SIDE.., Y −TONGUE..IH+TONGUE)
    sv.poly(panel_outline(Xb(CLR_SIDE), Yb(IH + TONGUE), S), FOREX + "dd", "#37474f", 2)
    sv.text(Xb(IW / 2), Yb(IH / 2), "판 1 (부품 뺌)", 16, "#546e7a", 700, "middle")
    sv.text(Xb(IW / 2), Yb(IH / 2) + 22, "판2·판3도 같은 외곽", 12, "#78909c", 400, "middle")
    # 넣는 방향
    sv.line(Xb(IW * 0.25), by - 40, Xb(IW * 0.25), Yb(IH - 18), "#37474f", 2.5, 'marker-end="url(#arr)"')
    sv.text(Xb(IW * 0.25) + 8, by - 30, "위에서 아래로", 11, "#37474f", 700)
    # 치수
    sv.dim_h(Xb(CLR_SIDE), Xb(CLR_SIDE + BW), Yb(0) + TW * S + 30, f"몸통 {BW:g}", ext_from=Yb(-TONGUE))
    sv.dim_h(Xb(CLR_SIDE - EAR_W), Xb(CLR_SIDE + BW + EAR_W), Yb(IH + TW) - 12, f"귀 끝까지 {BW + 2 * EAR_W:g}", ext_from=Yb(IH - EAR_H))
    sv.dim_h(Xb(0), Xb(CLR_SIDE), Yb(IH / 2 - 14), f"{CLR_SIDE:g}", ext_from=None, size=10)
    sv.dim_v(Xb(IW + TW) + 40, Yb(-TONGUE), Yb(IH + TONGUE), f"판 {PH:g}", ext_from=Xb(CLR_SIDE + BW), side=1)
    sv.dim_v(Xb(IW + TW) + 110, Yb(0), Yb(IH), f"안쪽 {IH:g}", ext_from=Xb(IW + TW), side=1)

    # ---------- C. 측면 단면 (오른쪽에서, 가운데를 자름, 왼쪽 = 앞)
    cx, cy = 1290, 210
    sv.text(cx - 30, cy - 70, "C. 측면 단면 (가운데를 잘라 오른쪽에서 봄 · 왼쪽 = 앞)", 16, weight=700)
    Zc = lambda z: cx + (z + TW) * S
    Yc = lambda y: cy + (IH + TW - y) * S
    sv.rect(Zc(-TW), Yc(0), OD * S, TW * S, CASE, "#455a64", 1.5)
    sv.rect(Zc(-TW), Yc(IH + TW), OD * S, TW * S, CASE, "#455a64", 1.5, 0, 'stroke-dasharray="6 3"')
    sv.rect(Zc(-TW), Yc(IH), TW * S, IH * S, CASE, "#455a64", 1.5)
    sv.rect(Zc(ID), Yc(IH), TW * S, IH * S, CASE, "#455a64", 1.5)
    sv.rect(Zc(ID), Yc(IH - 6), TW * S, (IH - 12) * S, "url(#vent)", "none")
    sv.rect(Zc(-TW), Yc(IH - 12), TW * S, 62 * S, "#ffffff", UI, 1, 0, 'stroke-dasharray="4 3"')
    sv.text(Zc(-TW) - 6, Yc(IH - 12) + 31 * S, "TFT 창", 10, UI, 700, "end")
    sv.rect(Zc(0), Yc(IH - 4.8), 5.8 * S, 77 * S, UI + "22", UI, 1, 2, 'stroke-dasharray="5 3"')
    for _, z0, z1 in SLOTS:
        sv.rect(Zc(z0 - SLOT_CLR), Yc(0), (z1 - z0 + 2 * SLOT_CLR) * S, TW * S, "#ffffff", "#78909c", 1)
        sv.rect(Zc(z0 - SLOT_CLR), Yc(IH + TW), (z1 - z0 + 2 * SLOT_CLR) * S, TW * S, "#ffffff", "#78909c", 1)
    for z0, lab in ((Z_P1, "판1"), (Z_P2, "판2"), (Z_P3, "판3")):
        sv.rect(Zc(z0), Yc(IH + TONGUE), TP * S, PH * S, "#78909c", "#37474f", 1.2)
        lx, anc = (Zc(z0) - 3, "end") if lab == "판1" else (Zc(z0 + TP) + 3, "start")
        sv.text(lx, Yc(IH + TW) - 8, lab, 11, "#263238", 700, anc)
    # 판 사이 공간
    sv.text(Zc((Z_P2B + Z_P3) / 2), Yc(IH / 2), "판2 센서 · 판3 센서", 11, SEN, 700, "middle")
    sv.text(Zc((Z_P2B + Z_P3) / 2), Yc(IH / 2) + 16, f"자리 {GAP2:.1f}", 11, SEN, 400, "middle")
    sv.text(Zc((5.8 + Z_P1) / 2 + 1), Yc(IH / 2) + 120, "판1 부품", 10, PWR, 700, "middle")
    # 치수
    dz = Yc(0) + TW * S + 26
    sv.dim_h(Zc(0), Zc(Z_P1), dz, f"{Z_P1:g}", ext_from=Yc(0) + TW * S)
    sv.dim_h(Zc(Z_P1), Zc(Z_P2B), dz, f"{2 * TP:g}", ext_from=Yc(0) + TW * S, size=10)
    sv.dim_h(Zc(Z_P2B), Zc(Z_P3), dz, f"{GAP2:.1f}", ext_from=Yc(0) + TW * S)
    sv.dim_h(Zc(Z_P3B), Zc(ID), dz + 26, f"공기층 {REAR_AIR:g}", ext_from=Yc(0) + TW * S, size=10)
    sv.dim_h(Zc(-TW), Zc(ID + TW), dz + 56, f"바깥 깊이 {OD:.1f}", ext_from=Yc(0) + TW * S)
    sv.dim_v(Zc(ID + TW) + 36, Yc(-TW), Yc(IH + TW), f"바깥 {OH:g}", ext_from=Zc(ID + TW), side=1)

    # ---------- D. 귀 · 노치 상세 (×4)
    dx, dy = 120, 880
    D = 16.0
    sv.text(dx - 80, dy - 34, "D. 귀 · 옆벽 노치 상세 (×4 확대, 오른쪽 벽 위)", 16, weight=700)
    Xd = lambda x: dx + (x - (IW - 6)) * D
    Yd = lambda y: dy + (IH + TW + 1 - y) * D
    # 옆벽 (노치 포함), 뚜껑, 슬롯
    sv.rect(Xd(IW), Yd(IH - EAR_H), TW * D, (IH - EAR_H - (IH - 22)) * D, CASE, "#455a64", 1.5)
    sv.rect(Xd(IW), Yd(IH), TW * D, EAR_H * D, "#ffffff", "#c62828", 1.5, 0, 'stroke-dasharray="5 3"')
    sv.rect(Xd(IW - 6), Yd(IH + TW), (6 + TW) * D, TW * D, CASE, "#455a64", 1.5, 0, 'stroke-dasharray="6 3"')
    sv.rect(Xd(IW - 6), Yd(IH + TW), (CLR_SIDE + BW - (IW - 6) + SLOT_END) * D, TW * D, "#ffffff", "#78909c", 1)
    sv.text(Xd(IW - 3), Yd(IH + TW) - 8, "뚜껑 (슬롯)", 12, "#455a64", 700, "middle")
    # 판 + 귀
    pts = [(Xd(IW - 6), Yd(IH + TONGUE)), (Xd(CLR_SIDE + BW), Yd(IH + TONGUE)), (Xd(CLR_SIDE + BW), Yd(IH)),
           (Xd(CLR_SIDE + BW + EAR_W), Yd(IH)), (Xd(CLR_SIDE + BW + EAR_W), Yd(IH - EAR_H)),
           (Xd(CLR_SIDE + BW), Yd(IH - EAR_H)), (Xd(CLR_SIDE + BW), Yd(IH - 22)), (Xd(IW - 6), Yd(IH - 22))]
    sv.poly(pts, FOREX, "#37474f", 2)
    sv.text(Xd(IW - 4), Yd(IH - 14), "판", 14, "#546e7a", 700, "middle")
    sv.text(Xd(IW + TW) + 14, Yd(IH - EAR_H / 2) + 4, "귀가 노치 바닥에 얹혀 높이 결정", 12, "#c62828", 700)
    sv.text(Xd(IW + TW) + 14, Yd(IH - EAR_H / 2) + 22, f"뚜껑이 귀 위를 눌러 들뜸 방지", 12, "#333")
    sv.dim_h(Xd(CLR_SIDE + BW), Xd(IW), Yd(IH - 22) + 26, f"{CLR_SIDE:g}", ext_from=Yd(IH - 22))
    sv.dim_h(Xd(IW), Xd(IW + EAR_IN), Yd(IH - 22) + 26, f"{EAR_IN:g}", ext_from=Yd(IH - 22))
    sv.dim_h(Xd(IW), Xd(IW + TW), Yd(IH - 22) + 56, f"벽 {TW:g}", ext_from=Yd(IH - 22))
    sv.dim_v(Xd(IW - 6) - 20, Yd(IH), Yd(IH - EAR_H), f"노치 {EAR_H:g}", ext_from=Xd(IW - 6))
    sv.dim_v(Xd(IW - 6) - 20, Yd(IH + TONGUE), Yd(IH), f"혀 {TONGUE:g}", ext_from=Xd(IW - 6), size=10)

    # ---------- E. 판 목록 · 메모
    ex, ey = 640, 880
    sv.text(ex, ey - 34, "E. 케이스 판 목록 (초안)", 16, weight=700)
    rows = [
        ("바닥", f"{OW:g} × {OD:.1f}", "판 슬롯 2개 (관통): 판1+2용 폭 " + f"{2 * TP + 2 * SLOT_CLR:.1f}, 판3용 폭 {TP + 2 * SLOT_CLR:.1f}, 길이 {BW + 2 * SLOT_END:.1f}. USB 구멍 (실측 후)"),
        ("뚜껑", f"{OW:g} × {OD:.1f}", "바닥과 같은 자리에 슬롯 2개 (관통 또는 1.5 깊이 포켓)"),
        ("앞벽", f"{OW:g} × {IH:g}", "TFT 창 + 볼트 구멍 (TFT 실측 후)"),
        ("뒷벽", f"{OW:g} × {IH:g}", "통풍구 (판3 창과 맞춤)"),
        ("옆벽 ×2", f"{ID:.1f} × {IH:g}", f"위 끝 노치 2개씩: 폭 = 슬롯과 같음, 깊이 {EAR_H:g}"),
        ("Z판 ×3", f"{BW + 2 * EAR_W:g} × {PH:g} (귀 포함)", f"몸통 {BW:g} × {PH:g} + 위 귀 {EAR_W:g} × {EAR_H:g} 양쪽. 판3은 창 4개"),
    ]
    for i, (a, b, c) in enumerate(rows):
        y = ey + i * 30
        sv.text(ex, y, a, 13, "#222", 700)
        sv.text(ex + 80, y, b, 13, "#0d47a1", 700)
        sv.text(ex + 260, y, c, 11, "#555")
    ny = ey + len(rows) * 30 + 20
    sv.rect(ex - 12, ny - 22, 1080, 300, "#fff8e1", "#ffb300", 1.5, 8, 'stroke-dasharray="8 5"')
    notes = [
        ("결정할 것: 포크 가이드 모양", True),
        (f"· 이 초안은 '옆벽 위 끝 노치 = 포크'로 그림. 벽 판 자체를 U자로 따내 귀를 거는 것 (부품 0개, 가공은 벽 외곽선에 포함)", False),
        (f"· DEC-HW-13대로 따로 깎은 포크 조각을 벽 안쪽에 붙이면, 판 몸통이 포크 끝을 지나 내려가야 하므로", False),
        (f"   몸통 폭 = 안쪽 {IW:g} − 2×(포크 돌출 ≈4 + 틈 0.5) ≈ 41 → 판1 ESP32(25.4) + 레인 기판(17.8)이 안 들어감", False),
        ("· 위아래 여유: 판 혀 아래 끝 ↔ 바닥 아랫면 1.5, 혀 위 끝 ↔ 뚜껑 윗면 1.5 → 높이는 귀 한 곳에서만 정함 (과구속 없음)", False),
        ("· 좌우는 바닥·뚜껑 슬롯 길이 끝(틈 0.2)이 정하고, 귀 끝 ↔ 노치 바깥은 벽 안에서 멈춤 (벽 밖으로 안 보임)", False),
        ("· 판1·판2는 등을 맞대어 한 슬롯·한 노치에 같이 들어감 → 슬롯 폭 = 판 2장 + 틈", False),
        ("· 실측 필요: 포맥스 실제 두께(2T·3T 공차), CNC 슬롯 폭 공차 → 시험 조각으로 끼워 보고 SLOT_CLR 결정", False),
        ("· 아직 안 그림: 벽끼리 붙이는 방식(접착·턱), USB 구멍, TFT 창·볼트, 판 사이 배선 구멍, 받침", False),
    ]
    for i, (s, b) in enumerate(notes):
        sv.text(ex, ny + i * 28, s, 13 if b else 12, "#c62828" if b else "#222", 700 if b else 400)
    sv.save("case-fold-assembly.svg")


if __name__ == "__main__":
    draw_top()
    draw_assembly()
