# -*- coding: utf-8 -*-
"""Z접기 판 전개 평면도 + 케이스 끼움 초안 (DEC-HW-13).

실행: python docs/gen_fold_case_draft.py
  → docs/fold-panel-top.svg     (1) Z접기 판을 펼친 평면도, 부품면(위)에서 봄
  → docs/case-fold-assembly.svg (2) 부품을 뺀 케이스 + 접은 판의 끼움 (평면·정면·측면 단면, 귀 상세, 바닥판)

좌표 (mm): X = 앞에서 봤을 때 왼쪽→오른쪽 (케이스 안쪽 0~IW), Y = 안쪽 바닥 0 → 뚜껑 아래면 IH,
Z = 앞벽 안쪽 0 → 뒤. 판 안 좌표 u = 펼친 판 왼쪽→오른쪽 (몸통 0~BW), v = 판 위 혀 끝 0 → 아래.

2026-12-04 사용자 결정 (초안 2·3판):
- 포크 = 옆벽 위 끝 노치. 귀 길이 10, 귀 끝은 옆벽 바깥면과 맞춤
- 판 ↔ 옆벽 틈 0.25. 바닥·뚜껑 슬롯 혀 끝도 케이스 바깥면과 맞춤
- 바닥·뚜껑 슬롯(혀) 길이는 판 폭의 절반 이하 (긴 슬롯은 뚜껑·바닥이 휨)
- 뒷벽 없음: 판 3이 뒷면. 옆벽·바닥·뚜껑은 판 3 뒤로 조금 더 길게 (슬라이드 홈이 잡을 살)
- 판 사이 선 구멍은 판 외곽보다 살짝 안쪽, 작게 (전선이 벽에 쓸리지 않게). 플랫 케이블처럼 세로로 길고 얇은 홈
- 포맥스 2T (Z판·케이스 판 모두)
- 초안 3: 혀 끝 0.2 들어감, 틈 0.25, 바닥 아래 양 다리(옆벽을 늘림) + USB 앵글 플러그 구멍, 선 홈은 핀헤더가 지나가게 넓고 길게
- 초안 4: MCU를 NodeMCU-32S(Ai-Thinker, 25.4 × 48.26, Micro USB 1개)로. 보드를 판1 왼쪽 아래에 붙여 USB가 바닥을 향하게
모든 치수는 초안: 부품 실측 후 아래 상수만 고쳐 다시 실행.
"""
import os

# ---------------------------------------------------------------- 치수 (초안)
TP = 2.0            # Z접기 판 포맥스 두께
TW = 2.0            # 케이스 판(앞벽·옆벽·바닥·뚜껑) 포맥스 두께
IW, IH = 50.0, 86.0  # 케이스 안쪽 폭·높이 (초안 5)
CLR_SIDE = 0.25     # 판 몸통 ↔ 옆벽 틈
BW = IW - 2 * CLR_SIDE          # 판 몸통 폭 49.5
EAR_W = CLR_SIDE + TW           # 귀 돌출 = 틈 + 벽 두께 → 귀 끝 = 옆벽 바깥면
EAR_H = 10.0        # 귀 길이 (= 옆벽 위 노치 깊이)
TONGUE_RECESS = 0.2  # 혀 끝을 케이스 바깥면보다 들어가게 (공차로 튀어나와 바닥에서 흔들리지 않게)
TONGUE = TW - TONGUE_RECESS     # 혀 길이 (바닥·뚜껑 두께 − 0.2)
TONGUE_L = 20.0     # 혀 폭 (판 폭의 절반 이하)
SLOT_CLR = 0.25     # 슬롯·노치 한쪽 틈 (두께 방향)
SLOT_END = 0.25     # 바닥·뚜껑 슬롯 길이 방향 한쪽 틈
# 혀 위치 (케이스 X): 위 = 가운데, 아래 = 오른쪽 (왼쪽은 바닥 USB 구멍 자리)
TOP_TX = (IW / 2 - TONGUE_L / 2, IW / 2 + TONGUE_L / 2)
BOT_TX = (27.0, 27.0 + TONGUE_L)
PH = IH + 2 * TONGUE            # 혀 포함 판 높이 (몸통 86)
V_TOP = TONGUE                  # 몸통 위 끝 v (= 뚜껑 아래면)
V_BOT = TONGUE + IH             # 몸통 아래 끝 v (= 바닥 윗면)
EXT = 3.0                       # 옆벽·바닥·뚜껑이 판 3 뒷면보다 뒤로 더 나온 길이
# 경첩 1 (판1|판2 산접기): 펼쳤을 때 마주 보는 귀 둘 + 0.5. 접으면 남는 테이프가 판 가장자리를 감싸므로 그 구간을 RELIEF만큼 파냄
GAP1 = 2 * EAR_W + 0.5
RELIEF = 0.75
TAPE_V = (34.0, 84.0)           # 경첩 테이프 세로 구간 (선 홈·귀·혀를 피함)
# 판 사이 선 홈 (판1·판2를 같이 관통, 경첩 1 쪽 가장자리에서 살짝 안쪽), 세로로 길게.
# 핀헤더·듀폰 하우징(2.54 피치, 단면 ≈2.5)이 지나가게: 폭 3, 길이 22 (1×8 ≈20.3 + 여유)
# 홈은 판 가장자리에서 3 띄움 (판 살 확보). 판2에서 SEN68 옆에는 3 + 3 자리가 안 나와(판3 SHT45와 겹침)
# ZE07 옆 한 곳에 길게 하나만 두고, 두 다발(SEN68·ZE07 / SCD41·SHT45)의 커넥터를 차례로 통과시킴
HOLE_W, HOLE_L = 3.0, 26.0      # 홈 폭(가로) × 길이(세로)
HOLE_EDGE = 3.0                 # 판 가장자리 ↔ 홈
HOLE_U2 = HOLE_EDGE + HOLE_W / 2  # 판2 왼쪽(경첩 1) 가장자리에서 홈 중심까지 → 판1에서는 BW − 4.5
HOLES = [(16.0, "A: 센서 선 전부 (커넥터 차례로)")]
# 바닥: 옆벽을 아래로 늘인 양 다리 + USB 앵글(ㄱ자) 플러그 구멍 (NodeMCU-32S Micro USB, 위치·크기 실측 필요)
LEG = 15.0                      # 다리 높이 (바닥 아랫면 → 땅). 앵글 플러그가 꽂힌 채 놓이게
MCU_W, MCU_L = 25.4, 48.26      # NodeMCU-32S PCB (Ai-Thinker 규격서), 안테나는 PCB 위쪽 끝 안
USB_X = CLR_SIDE + 0.0 + MCU_W / 2   # Micro USB 중심 X (보드 가운데, 보드 왼쪽 끝 u = 0)
USB_Y = 2.0                     # Micro USB 입구 높이 (바닥 윗면 위, 보드 아래 끝 ≈ 바닥 + 2)
USB_HOLE = (12.0, 8.0)          # 바닥 구멍 X × Z (Micro USB 앵글 플러그 몸통 ≈11 × 7 + 여유)
# 깊이 쌓기: TFT 5.8, 선 1, 판1 부품 8, 판1, 판2, 판2 센서 21.3, 개스킷 1, 판3
Z_P1 = 5.8 + 1.0 + 8.0          # 판1 앞면 14.8
Z_P2 = Z_P1 + TP                # 판2 앞면 (판1 뒷면과 맞닿음)
Z_P2B = Z_P2 + TP               # 판2 뒷면 = 센서 쪽
Z_P3 = Z_P2B + 21.3 + 1.0       # 판3 앞면
Z_P3B = Z_P3 + TP               # 판3 뒷면 = 장치 뒷면
ID = Z_P3B + EXT                # 옆벽 안쪽 길이 (앞벽 안쪽 → 옆벽 뒤 끝)
USB_Z = Z_P1 - 2.9              # Micro USB 중심 Z (판1 앞면 − PCB 1.6 − 리셉터클 반 높이 ≈1.3)
GAP2 = Z_P3 - Z_P2B             # 경첩 2 펼친 틈 = 마주 보는 부품면 사이 22.3
OW, OH, OD = IW + 2 * TW, IH + 2 * TW, ID + TW  # OH = 뚜껑 윗면 ~ 바닥 아랫면 (다리 제외)
SLOTS = [("판1+판2", Z_P1, Z_P2B), ("판3", Z_P3, Z_P3B)]   # 판1·판2는 등을 맞대어 한 슬롯·한 노치

UI, MCU, SEN, PWR, BRD, WIRE = "#6a1b9a", "#3949ab", "#2e7d32", "#c62828", "#8d6e63", "#455a64"
FOREX, CASE, TAPE = "#eceff1", "#cfd8dc", "#d7a86e"


class Svg:
    def __init__(self, w, h):
        self.w, self.h, self.o = w, h, []
        self.e("")  # 머리 자리 (save에서 채움)
        self.e('<defs><pattern id="hatch" width="7" height="7" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">'
               '<line x1="0" y1="0" x2="0" y2="7" stroke="#90a4ae" stroke-width="1.6"/></pattern>'
               '<pattern id="vent" width="10" height="10" patternUnits="userSpaceOnUse"><circle cx="5" cy="5" r="2.4" fill="#90a4ae"/></pattern>'
               '<marker id="arr" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">'
               '<path d="M0,0 L10,5 L0,10 z" fill="#37474f"/></marker></defs>')
        self.e('<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}</style>')
        self.e("")  # 배경 자리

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

    def circle(self, x, y, r, fill, stroke="#37474f", sw=1.2):
        self.e(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r:.1f}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}"/>')

    def poly(self, pts, fill, stroke="#455a64", sw=1.5, extra=""):
        d = " ".join(f"{x:.1f},{y:.1f}" for x, y in pts)
        self.e(f'<polygon points="{d}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}" {extra}/>')

    def dim_h(self, x1, x2, y, label, ext_from=None, size=11):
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
        self.text(x + 6 * side, (y1 + y2) / 2 + 4, label, size, "#0d47a1", 700, "end" if side < 0 else "start")

    def save(self, name):
        self.o[0] = f'<svg xmlns="http://www.w3.org/2000/svg" width="{self.w}" height="{self.h}" viewBox="0 0 {self.w} {self.h}">'
        self.o[3] = f'<rect x="0" y="0" width="{self.w}" height="{self.h}" fill="#ffffff"/>'
        self.e("</svg>")
        path = os.path.join(os.path.dirname(os.path.abspath(__file__)), name)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(self.o))
        print("wrote", path)


def tongue_u(tx, mirror):
    """케이스 X 구간 → 펼친 판 u 구간. 판2는 산접기로 뒤집혀 있어 좌우가 바뀜."""
    a, b = tx[0] - CLR_SIDE, tx[1] - CLR_SIDE
    return (BW - b, BW - a) if mirror else (a, b)


def panel_outline(ox, oy, s, relief=(False, False), mirror=False):
    """펼친 판 외곽: 몸통 + 위 귀 + 위·아래 혀 (+ 경첩 1 쪽 테이프 자리 파냄). ox,oy = (u=0, v=0) 화면 좌표."""
    p = lambda u, v: (ox + u * s, oy + v * s)
    t0, t1 = tongue_u(TOP_TX, mirror)
    b0, b1 = tongue_u(BOT_TX, mirror)
    r0, r1 = TAPE_V
    pts = [p(0, V_TOP), p(t0, V_TOP), p(t0, 0), p(t1, 0), p(t1, V_TOP), p(BW, V_TOP),
           p(BW + EAR_W, V_TOP), p(BW + EAR_W, V_TOP + EAR_H), p(BW, V_TOP + EAR_H)]
    if relief[1]:
        pts += [p(BW, r0), p(BW - RELIEF, r0), p(BW - RELIEF, r1), p(BW, r1)]
    pts += [p(BW, V_BOT), p(b1, V_BOT), p(b1, PH), p(b0, PH), p(b0, V_BOT), p(0, V_BOT)]
    if relief[0]:
        pts += [p(0, r1), p(RELIEF, r1), p(RELIEF, r0), p(0, r0)]
    pts += [p(0, V_TOP + EAR_H), p(-EAR_W, V_TOP + EAR_H), p(-EAR_W, V_TOP)]
    return pts


# ---------------------------------------------------------------- 부품 (초안 5 표 → 판 좌표)
# 판1: u = x − 1 (오른쪽 경첩 1 가장자리에 선 구멍 자리를 남김), 판2·판3(판2 좌표로 적은 것): u = x + 2.5 (왼쪽에 선 구멍 자리)
# v = y + 4 (초안 5 패널 위 끝 = 뚜껑 아래 2mm)
PARTS = [
    # NodeMCU-32S: 아래 끝(Micro USB)이 바닥 쪽. y0 = 82 − 48.26
    ("P1", MCU, 1.0, 26.4, 33.74, 40.0, 3.3, "안테나"),
    ("P1", MCU, 1.0, 26.4, 40.0, 80.0, 5.0, "NodeMCU-32S"),
    ("P1", MCU, 9.2, 18.2, 80.0, 82.0, 2.6, "µUSB"),
    ("P1", BRD, 1.0, 18.8, 1.0, 18.8, 2.6, "레인 6×6"),
    ("P1", PWR, 1.0, 18.0, 20.5, 31.5, 3.4, "AMS1117"),
    ("P1", PWR, 19.5, 26.4, 1.0, 14.5, 3.0, "분압"),
    ("P1", PWR, 28.0, 44.0, 1.0, 13.0, 8.0, "470µF ×2"),
    ("P1", PWR, 28.0, 44.0, 66.0, 78.0, 8.0, "470µF ×2"),
    ("P2", SEN, 1.0, 23.4, 1.0, 26.4, 18.3, "ZE07-CO"),
    ("P2", SEN, 1.0, 26.6, 27.0, 82.0, 21.3, "SEN68"),
]
KEEP = [("P1", 28.0, 47.0, 30.0, 44.0, "안테나 옆 비움"), ("P2", 28.0, 46.8, 1.0, 81.0, "판3 센서가 접혀 오는 자리 (비움)")]
P3_PARTS = [  # 판2 좌표로 적음 → 판3 u3 = BW − u2
    (SEN, 30.0, 46.0, 4.0, 25.0, 8.1, "SCD41"),
    (PWR, 34.0, 42.0, 31.0, 43.0, 8.0, "470µF"),
    (SEN, 29.0, 46.8, 55.0, 80.4, 4.5, "SHT45"),
]
WINDOWS = [("SEN68 흡·배기", 3.0, 25.0, 30.0, 80.0), ("ZE07 캔", 6.0, 19.0, 7.0, 21.0),
           ("SCD41", 33.0, 43.0, 9.0, 19.0), ("SHT45", 33.0, 43.0, 62.0, 74.0)]


def uv(panel, x0, x1, y0, y1):
    du = -1.0 if panel == "P1" else 2.5
    if panel == "P2" and x0 < 5 and y1 <= 26.4:  # ZE07: 선 홈(판2 u 3~6) 옆으로 더 비킴
        du = HOLE_EDGE + HOLE_W + 0.5 - 1.0
    return x0 + du, x1 + du, y0 + 4.0, y1 + 4.0


def draw_top():
    S = 4.6
    U_P = {"P1": 0.0, "P2": BW + GAP1, "P3": 2 * BW + GAP1 + GAP2}
    total_u = U_P["P3"] + BW
    ox0, oy0 = 150.0, 210.0
    sv = Svg(int(ox0 * 2 + (total_u + 2 * EAR_W) * S + 150), 1000)
    sv.text(40, 40, "Z접기 판 — 펼친 평면도 (부품면 = 위)  초안 2", 22, weight=700)
    sv.text(40, 66, "판 3장 + 테이프 경첩 2곳. 모든 부품이 위를 봄 → 접으면 앞에서 뒤로 판1·판2·판3, 판3이 장치 뒷면", 13, "#555")
    sv.text(40, 88, f"(판1 부품 → 앞, 판2 부품 → 뒤, 판3 부품 → 앞). 포맥스 {TP:g}T, 치수 mm, 모두 실측 전 초안", 13, "#555")
    sv.text(40, 110, "부품 배치는 케이스 배치 초안 5를 옮긴 것 → 부품 실측 뒤 다시 배치", 13, "#555")
    px = lambda k: ox0 + EAR_W * S + U_P[k] * S
    titles = {"P1": "판 1: NodeMCU-32S + 레인 기판·전원 소자", "P2": "판 2: SEN68 · ZE07", "P3": "판 3 (= 뒷면): SCD41 · SHT45, 창"}

    for a, b, kind, col in (("P1", "P2", "경첩 1 · 산접기", "#1565c0"), ("P2", "P3", "경첩 2 · 골접기", "#d32f2f")):
        xa, xb = px(a) + BW * S, px(b)
        sv.rect(xa - 4 * S, oy0 + TAPE_V[0] * S, (xb - xa) + 8 * S, (TAPE_V[1] - TAPE_V[0]) * S, TAPE + "aa", TAPE, 1)
        xm = (xa + xb) / 2
        sv.line(xm, oy0 - 14, xm, oy0 + PH * S + 14, col, 2, 'stroke-dasharray="9 5"')
        sv.text(xm, oy0 - 22, kind, 12, col, 700, "middle")

    reliefs = {"P1": (False, True), "P2": (True, False), "P3": (False, False)}
    for k in ("P1", "P2", "P3"):
        mir = k == "P2"
        sv.poly(panel_outline(px(k), oy0, S, reliefs[k], mir), FOREX, "#455a64", 2)
        sv.text(px(k) + BW * S / 2, oy0 + PH * S + 30, titles[k], 13, "#263238", 700, "middle")
        for v0, tx in ((0.0, TOP_TX), (V_BOT, BOT_TX)):
            a, b = tongue_u(tx, mir)
            sv.rect(px(k) + a * S, oy0 + v0 * S, (b - a) * S, TONGUE * S, "url(#hatch)", "none")
    sv.text(px("P1") - EAR_W * S, oy0 + PH * S + 52,
            f"빗금 = 혀 {TONGUE_L:g} × {TONGUE:g} (바깥면보다 {TONGUE_RECESS:g} 안쪽). 위 혀 가운데, 아래 혀 오른쪽 (바닥 USB 구멍 피함). 귀 = 옆벽 노치에 걸려 높이 결정. 점무늬 = 판3 창", 11, "#546e7a")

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
        box(k, *uv(k, x0, x1, y0, y1), None, lab, keep=True)
    for k, col, x0, x1, y0, y1, h, lab in PARTS:
        box(k, *uv(k, x0, x1, y0, y1), col, lab, h)
    for lab, x0, x1, y0, y1 in WINDOWS:
        u0, u1, v0, v1 = uv("P2", x0, x1, y0, y1)
        sv.rect(px("P3") + (BW - u1) * S, oy0 + v0 * S, (u1 - u0) * S, (v1 - v0) * S, "url(#vent)", "#78909c", 1, 2, 'stroke-dasharray="4 3"')
    for col, x0, x1, y0, y1, h, lab in P3_PARTS:
        u0, u1, v0, v1 = uv("P2", x0, x1, y0, y1)
        box("P3", BW - u1, BW - u0, v0, v1, col, lab, h, solid=True)

    # 선 구멍 (판1 오른쪽·판2 왼쪽, 접으면 겹침)
    for v, lab in HOLES:
        for k, u in (("P1", BW - HOLE_U2), ("P2", HOLE_U2)):
            sv.rect(px(k) + (u - HOLE_W / 2) * S, oy0 + (v - HOLE_L / 2) * S, HOLE_W * S, HOLE_L * S,
                    "#ffffff", "#e65100", 1.6, HOLE_W / 2 * S)
        sv.text((px("P1") + BW * S + px("P2")) / 2, oy0 + (v - HOLE_L / 2 - 1) * S, lab[0], 11, "#e65100", 700, "middle")
    sv.text(px("P1"), oy0 + PH * S + 70,
            f"주황 = 선 홈 {HOLE_W:g} × {HOLE_L:g} (핀헤더·듀폰 1×8 통과, 센서 선 다발 둘을 차례로). 판1·판2 같이 관통, 판 가장자리에서 {HOLE_EDGE:g} 안쪽", 11, "#e65100")
    sv.text(px("P1"), oy0 + PH * S + 86, f"경첩 1 쪽 가장자리 {RELIEF:g} 파냄 = 접을 때 감기는 테이프 자리", 11, "#e65100")

    # 치수
    yb = oy0 + PH * S + 118
    ext = oy0 + PH * S + 4
    sv.dim_h(px("P1"), px("P1") + BW * S, yb, f"몸통 {BW:g}", ext_from=ext)
    sv.dim_h(px("P1") + BW * S, px("P2"), yb, f"{GAP1:g}", ext_from=ext)
    sv.dim_h(px("P2"), px("P2") + BW * S, yb, f"몸통 {BW:g}", ext_from=ext)
    sv.dim_h(px("P2") + BW * S, px("P3"), yb, f"{GAP2:.1f}", ext_from=ext)
    sv.dim_h(px("P3"), px("P3") + BW * S, yb, f"몸통 {BW:g}", ext_from=ext)
    sv.dim_h(px("P1") - EAR_W * S, px("P3") + (BW + EAR_W) * S, yb + 34,
             f"펼친 전체 ≈ {total_u + 2 * EAR_W:.1f} (귀 포함)", ext_from=oy0 + (V_TOP + EAR_H) * S)
    sv.dim_v(px("P1") - EAR_W * S - 26, oy0, oy0 + PH * S, f"혀 포함 {PH:g}", ext_from=px("P1") + (BW - TONGUE_L) / 2 * S)
    sv.dim_v(px("P1") - EAR_W * S - 120, oy0 + V_TOP * S, oy0 + V_BOT * S, f"몸통 {IH:g}", ext_from=px("P1") - EAR_W * S)
    ex = px("P3") + BW * S
    sv.dim_v(ex + EAR_W * S + 22, oy0 + V_TOP * S, oy0 + (V_TOP + EAR_H) * S, f"귀 {EAR_H:g}", ext_from=ex + EAR_W * S, side=1)
    sv.dim_h(ex, ex + EAR_W * S, oy0 - 44, f"{EAR_W:g}", ext_from=oy0 + V_TOP * S)
    c3 = px("P3") + BW / 2 * S
    sv.dim_h(c3 - TONGUE_L / 2 * S, c3 + TONGUE_L / 2 * S, oy0 - 44, f"혀 {TONGUE_L:g}", ext_from=oy0)

    ny = yb + 90
    notes = [
        f"경첩 테이프(살구색)는 모두 부품면(위)에 붙임: 경첩 1은 접으면 바깥으로 감싸고(판1·판2 뒷면끼리 맞닿음), 경첩 2는 안쪽에서 {GAP2:.1f} 다리를 놓음",
        f"경첩 1 틈 {GAP1:g} = 마주 보는 귀 둘({EAR_W:g}×2) + 0.5: 펼쳐 놓았을 때 귀끼리 부딪히지 않게. 접으면 남는 테이프는 파낸 자리({RELIEF:g})에 들어가 옆벽 틈 {CLR_SIDE:g}를 넘지 않음",
        f"테이프는 v {TAPE_V[0]:g}~{TAPE_V[1]:g} 구간만 (귀·선 구멍·혀를 피함). 천 테이프 또는 폴리이미드",
        "선: 판1 → 선 홈 (판1·판2 같이 관통) → 판2 뒷면. 판3 센서 선은 거기서 경첩 2 쪽으로 건너감. TFT 선은 판1 앞면으로 바로 (구멍 없음)",
        f"선 홈 {HOLE_W:g} × {HOLE_L:g}, 가장자리에서 {HOLE_EDGE:g}: 2.54 핀헤더·듀폰 하우징 1×8까지 세워서 통과. 판2 SEN68 옆은 자리가 없어 ZE07 옆 한 곳으로 모음",
        "판2 부품은 오른쪽으로 3.5 (ZE07은 선 홈을 피해 6.5) 옮김 → SHT45가 경첩 2 가장자리에 붙음, 실측 후 재배치",
    ]
    for i, s in enumerate(notes):
        sv.text(40, ny + i * 22, "· " + s, 12, "#333")
    sv.h = int(ny + len(notes) * 22 + 20)
    sv.save("fold-panel-top.svg")


def draw_assembly():
    S = 5.0
    YG = -TW - LEG                       # 땅 (다리 아래 끝)
    sv = Svg(1800, 1500)
    sv.text(40, 40, "케이스 + 접은 Z접기 판 끼움 — 초안 3 (부품 뺌, 뒷벽 없음: 판 3이 뒷면, 바닥 아래 양 다리)", 22, weight=700)
    sv.text(40, 66, "뚜껑을 떼고 접은 판 묶음을 위에서 아래로 밀어 넣음 → 귀가 옆벽 위 노치에 걸려 높이 결정 → 혀가 바닥 슬롯에 들어감 → 뚜껑 덮음 (뚜껑 슬롯에 위 혀) → 앞면 TFT 볼트 "
                    f"→ Micro USB 앵글 플러그를 바닥 구멍으로 꽂음 (케이블은 다리 사이로). 포맥스 {TW:g}T", 13, "#555")

    # ---------- A. 평면도
    ax, ay = 210, 210
    sv.text(ax - 50, ay - 70, "A. 평면도 (뚜껑 뗌, 위에서 봄 · 아래쪽 = 앞면)", 16, weight=700)
    X = lambda x: ax + (x + TW) * S
    Zp = lambda z: ay + (ID - z) * S
    sv.rect(X(0), Zp(ID), IW * S, ID * S, "#ffffff", "#90a4ae", 1)  # 바닥
    sv.rect(X(-TW), Zp(0), OW * S, TW * S, CASE, "#455a64", 1.6)  # 앞벽
    for xw in (-TW, IW):
        sv.rect(X(xw), Zp(ID), TW * S, ID * S, CASE, "#455a64", 1.6)
        for _, z0, z1 in SLOTS:
            sv.rect(X(xw), Zp(z1 + SLOT_CLR), TW * S, (z1 - z0 + 2 * SLOT_CLR) * S, "#ffffff", "#c62828", 1.2)
    for _, z0, z1 in SLOTS:  # 바닥 슬롯 (판 아래, 숨은선)
        sv.rect(X(BOT_TX[0] - SLOT_END), Zp(z1 + SLOT_CLR), (TONGUE_L + 2 * SLOT_END) * S,
                (z1 - z0 + 2 * SLOT_CLR) * S, "none", "#37474f", 1, 0, 'stroke-dasharray="3 2"')
    uw, ud = USB_HOLE
    sv.rect(X(USB_X - uw / 2), Zp(USB_Z + ud / 2), uw * S, ud * S, "#fff3e0", "#e65100", 1.4, 3)
    sv.text(X(USB_X), Zp(USB_Z) + 4, "USB 구멍", 10, "#e65100", 700, "middle")
    for z0, lab in ((Z_P1, "판1"), (Z_P2, "판2"), (Z_P3, "판3 (뒷면)")):
        sv.rect(X(-TW), Zp(z0 + TP), OW * S, TP * S, "#b0bec5", "#37474f", 1)
        sv.rect(X(CLR_SIDE), Zp(z0 + TP), BW * S, TP * S, "#78909c", "#37474f", 1.2)
        sv.text(X(IW * 0.75), Zp(z0 + TP) + (-5 if lab != "판1" else TP * S + 14), lab, 12, "#263238", 700, "middle")
    xl = X(CLR_SIDE)
    sv.e(f'<path d="M{xl + 4 * S:.1f},{Zp(Z_P2B):.1f} L{xl + 0.6 * S:.1f},{Zp(Z_P2B):.1f} L{xl + 0.6 * S:.1f},{Zp(Z_P3):.1f} '
         f'L{xl + 4 * S:.1f},{Zp(Z_P3):.1f}" fill="none" stroke="{TAPE}" stroke-width="4"/>')
    sv.text(X(IW) + TW * S + 12, Zp(Z_P2) + 4, "← 경첩 1 (산접기)", 11, "#1565c0", 700)
    sv.text(X(-TW) - 12, (Zp(Z_P2B) + Zp(Z_P3)) / 2, "경첩 2 (골접기) →", 11, "#d32f2f", 700, "end")
    sv.rect(X(3.6), Zp(5.8), 42.7 * S, 5.8 * S, UI + "22", UI, 1, 2, 'stroke-dasharray="5 3"')
    sv.text(X(IW * 0.7), Zp(5.8) + 5.8 * S / 2 + 4, "TFT (앞벽 볼트)", 10, UI, 700, "middle")
    sv.text(X(IW / 2), Zp(ID) - 8, f"뒤: 벽 없음, 옆벽·바닥·뚜껑이 판3보다 {EXT:g} 더 나옴", 11, "#546e7a", 700, "middle")
    sv.text(X(IW / 2), Zp(-TW) + 18, "앞 (화면)", 12, "#263238", 700, "middle")
    sv.dim_h(X(0), X(IW), Zp(-TW) + 40, f"안쪽 {IW:g}", ext_from=Zp(0))
    sv.dim_h(X(-TW), X(IW + TW), Zp(-TW) + 66, f"바깥 {OW:g}", ext_from=Zp(-TW))
    sv.dim_v(X(IW + TW) + 150, Zp(-TW), Zp(ID), f"바깥 깊이 {OD:.1f}", ext_from=X(IW + TW), side=1)
    sv.dim_v(X(-TW) - 120, Zp(0), Zp(Z_P1), f"{Z_P1:g}", ext_from=X(-TW), size=10)
    sv.dim_v(X(-TW) - 120, Zp(Z_P2B), Zp(Z_P3), f"{GAP2:.1f}", ext_from=X(-TW), size=10)
    sv.dim_v(X(-TW) - 120, Zp(Z_P3B), Zp(ID), f"{EXT:g}", ext_from=X(-TW), size=10)
    sv.text(ax - 50, Zp(-TW) + 96, "빨강 = 옆벽 위 노치 (귀 끝 = 벽 바깥면), 점선 = 바닥 슬롯 (판 아래), 주황 = Micro USB 앵글 플러그 구멍", 11, "#546e7a")

    # ---------- B. 정면 단면
    bx, by = 770, 210
    sv.text(bx - 30, by - 70, "B. 정면 단면 (앞벽·TFT 뗌, 판1을 앞에서 봄)", 16, weight=700)
    Xb = lambda x: bx + (x + TW) * S
    Yb = lambda y: by + (IH + TW - y) * S
    # 뚜껑 (위 혀 슬롯), 바닥 (아래 혀 슬롯 + USB 구멍) — 단면 위치 Z = 판1
    t0, t1 = TOP_TX[0] - SLOT_END, TOP_TX[1] + SLOT_END
    for xa, xb_ in ((-TW, t0), (t1, IW + TW)):
        sv.rect(Xb(xa), Yb(IH + TW), (xb_ - xa) * S, TW * S, CASE, "#455a64", 1.5, 0, 'stroke-dasharray="6 3"')
    cuts = sorted([(BOT_TX[0] - SLOT_END, BOT_TX[1] + SLOT_END), (USB_X - USB_HOLE[0] / 2, USB_X + USB_HOLE[0] / 2)])
    segs, x_ = [], 0.0
    for a, b in cuts:
        if a > x_:
            segs.append((x_, a))
        x_ = max(x_, b)
    segs.append((x_, IW))
    for xa, xb_ in segs:
        sv.rect(Xb(xa), Yb(0), (xb_ - xa) * S, TW * S, CASE, "#455a64", 1.5)
    for xw in (-TW, IW):  # 옆벽 + 다리
        sv.rect(Xb(xw), Yb(IH - EAR_H), TW * S, (IH - EAR_H - YG) * S, CASE, "#455a64", 1.5)
    sv.line(Xb(-TW) - 30, Yb(YG), Xb(IW + TW) + 30, Yb(YG), "#6d4c41", 2)
    sv.text(Xb(IW + TW) + 34, Yb(YG) + 4, "땅", 11, "#6d4c41", 700)
    sv.poly(panel_outline(Xb(CLR_SIDE), Yb(IH + TONGUE), S), FOREX + "dd", "#37474f", 2)
    sv.text(Xb(IW / 2), Yb(IH / 2), "판 1 (부품 뺌)", 16, "#546e7a", 700, "middle")
    sv.text(Xb(IW / 2), Yb(IH / 2) + 22, "판3도 같은 외곽 (판2는 좌우 뒤집힘)", 12, "#78909c", 400, "middle")
    # Micro USB 앵글 플러그 (숨은선): 리셉터클 입구 Y = USB_Y → 바닥 구멍 → 다리 사이
    sv.rect(Xb(USB_X - 4.0), Yb(USB_Y + 5.0), 8 * S, 5.0 * S, MCU + "55", MCU, 1)
    sv.rect(Xb(USB_X - 3.5), Yb(USB_Y), 7 * S, 5.0 * S, "#ffffff", "#e65100", 1.2, 2, 'stroke-dasharray="4 2"')
    sv.rect(Xb(USB_X - 5.5), Yb(USB_Y - 5.0), 11 * S, 9 * S, "#fff3e0", "#e65100", 1.5, 4, 'stroke-dasharray="4 2"')
    sv.text(Xb(USB_X), Yb(USB_Y - 9.0) + 4, "앵글 플러그", 10, "#e65100", 700, "middle")
    sv.text(Xb(USB_X), Yb(USB_Y - 11.0) + 4, "케이블 → 뒤", 9, "#e65100", 400, "middle")
    sv.line(Xb(IW * 0.2), by - 40, Xb(IW * 0.2), Yb(IH - 22), "#37474f", 2.5, 'marker-end="url(#arr)"')
    sv.text(Xb(IW * 0.2) + 8, by - 30, "위에서 아래로", 11, "#37474f", 700)
    sv.dim_h(Xb(TOP_TX[0]), Xb(TOP_TX[1]), Yb(IH + TW) - 12, f"위 혀 {TONGUE_L:g}", ext_from=Yb(IH))
    sv.dim_h(Xb(BOT_TX[0]), Xb(BOT_TX[1]), Yb(YG) + 26, f"아래 혀 {TONGUE_L:g} (오른쪽)", ext_from=Yb(-TONGUE))
    sv.dim_h(Xb(-TW), Xb(IW + TW), Yb(YG) + 54, f"귀 끝 = 바깥 {OW:g}", ext_from=Yb(YG))
    sv.dim_v(Xb(IW + TW) + 40, Yb(-TW), Yb(IH + TW), f"몸체 {OH:g}", ext_from=Xb(IW + TW), side=1)
    sv.dim_v(Xb(IW + TW) + 40, Yb(YG), Yb(-TW), f"다리 {LEG:g}", ext_from=Xb(IW + TW), side=1)
    sv.dim_v(Xb(IW + TW) + 110, Yb(YG), Yb(IH + TW), f"전체 {OH + LEG:g}", ext_from=Xb(IW + TW), side=1)
    sv.dim_v(Xb(-TW) - 20, Yb(IH), Yb(IH - EAR_H), f"귀 {EAR_H:g}", ext_from=Xb(-TW))

    # ---------- C. 측면 단면 (X = 30에서 자름: 위·아래 혀를 모두 지남)
    cx, cy = 1290, 210
    XC = 30.0
    sv.text(cx - 30, cy - 70, f"C. 측면 단면 (X = {XC:g}에서 잘라 오른쪽에서 봄 · 왼쪽 = 앞)", 16, weight=700)
    Zc = lambda z: cx + (z + TW) * S
    Yc = lambda y: cy + (IH + TW - y) * S
    sv.rect(Zc(0), Yc(-TW), ID * S, LEG * S, "#eceff1", "#90a4ae", 1)  # 뒤쪽 옆벽 다리 (배경)
    sv.text(Zc(ID * 0.75), Yc(-TW) + 14, "왼쪽 다리 (배경)", 10, "#78909c", 400, "middle")
    sv.line(Zc(-TW) - 20, Yc(YG), Zc(ID) + 20, Yc(YG), "#6d4c41", 2)
    sv.rect(Zc(-TW), Yc(IH + TW), OD * S, TW * S, CASE, "#455a64", 1.5, 0, 'stroke-dasharray="6 3"')
    sv.rect(Zc(0), Yc(0), ID * S, TW * S, CASE, "#455a64", 1.5)
    for _, z0, z1 in SLOTS:
        for yy in (-TW, IH):
            sv.rect(Zc(z0 - SLOT_CLR), Yc(yy + TW), (z1 - z0 + 2 * SLOT_CLR) * S, TW * S, "#ffffff", "#78909c", 1)
    sv.rect(Zc(-TW), Yc(IH), TW * S, (IH + TW) * S, CASE, "#455a64", 1.5)
    sv.rect(Zc(-TW), Yc(IH - 12), TW * S, 62 * S, "#ffffff", UI, 1, 0, 'stroke-dasharray="4 3"')
    sv.text(Zc(-TW) - 6, Yc(IH - 12) + 31 * S, "TFT 창", 10, UI, 700, "end")
    sv.rect(Zc(0), Yc(IH - 4.8), 5.8 * S, 77 * S, UI + "22", UI, 1, 2, 'stroke-dasharray="5 3"')
    for z0, lab in ((Z_P1, "판1"), (Z_P2, "판2"), (Z_P3, "판3")):
        sv.rect(Zc(z0), Yc(IH + TONGUE), TP * S, PH * S, "#78909c", "#37474f", 1.2)
        lx, anc = (Zc(z0) - 3, "end") if lab == "판1" else (Zc(z0 + TP) + 3, "start")
        sv.text(lx, Yc(IH + TW) - 8, lab, 11, "#263238", 700, anc)
    sv.rect(Zc(Z_P3), Yc(IH - 8), TP * S, (IH - 16) * S, "url(#vent)", "none")
    sv.text(Zc(ID) + 10, Yc(IH / 2), "← 판3 창 = 뒷면 통풍", 11, "#546e7a", 700)
    sv.text(Zc((Z_P2B + Z_P3) / 2), Yc(IH / 2), "판2·판3 센서", 11, SEN, 700, "middle")
    # Micro USB 앵글 플러그 (X≈12.9, 단면 앞쪽에 있어 숨은선)
    ud2 = 7.0 / 2
    sv.e(f'<path d="M{Zc(USB_Z - ud2):.1f},{Yc(USB_Y):.1f} L{Zc(USB_Z + ud2):.1f},{Yc(USB_Y):.1f} L{Zc(USB_Z + ud2):.1f},{Yc(-7):.1f} '
         f'L{Zc(ID + 4):.1f},{Yc(-7):.1f} L{Zc(ID + 4):.1f},{Yc(-12):.1f} L{Zc(USB_Z - ud2):.1f},{Yc(-12):.1f} Z" '
         f'fill="#fff3e0" fill-opacity="0.6" stroke="#e65100" stroke-width="1.4" stroke-dasharray="4 2"/>')
    sv.text(Zc(USB_Z - ud2), Yc(-12) + 14, "Micro USB 앵글 플러그 + 케이블 → 뒤 (숨은선)", 10, "#e65100", 700)
    dz = Yc(YG) + 26
    sv.dim_h(Zc(0), Zc(Z_P1), dz, f"{Z_P1:g}", ext_from=Yc(YG))
    sv.dim_h(Zc(Z_P2B), Zc(Z_P3), dz, f"{GAP2:.1f}", ext_from=Yc(YG))
    sv.dim_h(Zc(Z_P3B), Zc(ID), dz + 26, f"{EXT:g}", ext_from=Yc(YG), size=10)
    sv.dim_h(Zc(-TW), Zc(ID), dz + 56, f"바깥 깊이 {OD:.1f}", ext_from=Yc(YG))
    sv.dim_v(Zc(ID) + 160, Yc(YG), Yc(IH + TW), f"전체 높이 {OH + LEG:g}", ext_from=Zc(ID), side=1)

    # ---------- D. 귀 · 노치 상세 (×8)
    dx, dy = 150, 900
    D = 24.0
    sv.text(dx - 110, dy - 34, "D. 귀 · 옆벽 노치 상세 (×8 확대, 오른쪽 벽 위, 앞에서 봄)", 16, weight=700)
    x0w = IW - 6
    Xd = lambda x: dx + (x - x0w) * D
    Yd = lambda y: dy + (IH + TW + 0.5 - y) * D
    ybot = IH - EAR_H - 6
    sv.rect(Xd(IW), Yd(IH - EAR_H), TW * D, (IH - EAR_H - ybot) * D, CASE, "#455a64", 1.5)
    sv.rect(Xd(x0w), Yd(IH + TW), (IW + TW - x0w) * D, TW * D, CASE, "#455a64", 1.5, 0, 'stroke-dasharray="6 3"')
    sv.text(Xd(IW - 3), Yd(IH + TW) - 8, "뚜껑", 12, "#455a64", 700, "middle")
    pts = [(Xd(x0w), Yd(IH)), (Xd(IW + TW), Yd(IH)), (Xd(IW + TW), Yd(IH - EAR_H)), (Xd(IW - CLR_SIDE), Yd(IH - EAR_H)),
           (Xd(IW - CLR_SIDE), Yd(ybot)), (Xd(x0w), Yd(ybot))]
    sv.poly(pts, FOREX, "#37474f", 2)
    sv.line(Xd(IW - CLR_SIDE), Yd(IH), Xd(IW - CLR_SIDE), Yd(IH - EAR_H), "#90a4ae", 1, 'stroke-dasharray="4 3"')
    sv.text(Xd(x0w + 2.5), Yd(IH - EAR_H - 3), "판", 14, "#546e7a", 700, "middle")
    sv.text(Xd(IW + 0.5), Yd(IH - EAR_H / 2) + 4, "귀", 14, "#c62828", 700, "middle")
    sv.text(Xd(IW + TW) + 16, Yd(IH - EAR_H) + 4, "← 귀가 노치 바닥에 얹혀 높이 결정", 12, "#c62828", 700)
    sv.text(Xd(IW + TW) + 16, Yd(IH) + 20, "뚜껑이 귀 위를 눌러 들뜸 방지", 12, "#333")
    sv.text(Xd(IW + TW) + 16, Yd(IH) + 40, "귀 끝 = 옆벽 바깥면", 12, "#333")
    sv.dim_h(Xd(IW - CLR_SIDE), Xd(IW), Yd(ybot) + 30, f"{CLR_SIDE:g}", ext_from=Yd(ybot), size=10)
    sv.dim_h(Xd(IW), Xd(IW + TW), Yd(ybot) + 30, f"벽 {TW:g}", ext_from=Yd(ybot))
    sv.dim_h(Xd(IW - CLR_SIDE), Xd(IW + TW), Yd(ybot) + 60, f"귀 {EAR_W:g}", ext_from=Yd(ybot))
    sv.dim_v(Xd(x0w) - 20, Yd(IH), Yd(IH - EAR_H), f"노치·귀 {EAR_H:g}", ext_from=Xd(x0w))

    # ---------- F. 바닥판 · 뚜껑 (위에서)
    fx, fy = 620, 920
    F = 3.6
    sv.text(fx, fy - 54, "F. 바닥판 · 뚜껑 (위에서 봄, 아래 = 앞)", 16, weight=700)
    w1, w3 = 2 * TP + 2 * SLOT_CLR, TP + 2 * SLOT_CLR
    for i, (lab, x0, x1, z1, tx, usb) in enumerate((("바닥 (옆벽 사이)", 0, IW, ID, BOT_TX, True),
                                                    ("뚜껑 (전체를 덮음)", -TW, IW + TW, ID, TOP_TX, False))):
        ox = fx + i * 260
        Xf = lambda x: ox + (x + TW) * F
        Zf = lambda z: fy + (ID - z) * F
        sv.rect(Xf(x0), Zf(z1), (x1 - x0) * F, (z1 - (0 if usb else -TW)) * F, CASE, "#455a64", 1.5)
        for _, za, zb in SLOTS:
            sv.rect(Xf(tx[0] - SLOT_END), Zf(zb + SLOT_CLR), (TONGUE_L + 2 * SLOT_END) * F, (zb - za + 2 * SLOT_CLR) * F,
                    "#ffffff", "#37474f", 1.2)
        if usb:
            sv.rect(Xf(USB_X - uw / 2), Zf(USB_Z + ud / 2), uw * F, ud * F, "#ffffff", "#e65100", 1.4, 3)
        sv.text(Xf(IW / 2), Zf(-TW) + 18, f"{lab}  {x1 - x0:g} × {z1 - (0 if usb else -TW):.1f}", 11, "#263238", 700, "middle")
    sv.text(fx, fy + ID * F + 52, f"슬롯 {TONGUE_L + 2 * SLOT_END:g} × {w1:.1f} (판1+2), {TONGUE_L + 2 * SLOT_END:g} × {w3:.1f} (판3), 관통", 11, "#0d47a1", 700)
    sv.text(fx, fy + ID * F + 70, f"바닥 슬롯은 오른쪽 X {BOT_TX[0]:g}~{BOT_TX[1]:g}, 뚜껑은 가운데. USB 구멍 {uw:g} × {ud:g} (주황)", 11, "#555")

    # ---------- E. 판 목록 · 메모
    ex, ey = 1180, 900
    sv.text(ex, ey - 34, f"E. 케이스 판 목록 (초안, {TW:g}T)", 16, weight=700)
    rows = [
        ("바닥", f"{IW:g} × {ID:.1f}", "옆벽 사이. 슬롯 2 + USB 구멍"),
        ("뚜껑", f"{OW:g} × {OD:.1f}", "슬롯 2 (관통)"),
        ("앞벽", f"{OW:g} × {IH + TW:g}", "바닥 앞 끝까지 덮음. TFT 창·볼트"),
        ("옆벽 ×2", f"{ID:.1f} × {IH + TW + LEG:g}", f"아래 {LEG:g} = 다리, 위 노치 2 (깊이 {EAR_H:g})"),
        ("뒷벽", "없음", "판 3이 뒷면"),
        ("Z판 ×3", f"{BW + 2 * EAR_W:g} × {PH:.1f}", f"몸통 {BW:g} × {IH:g} + 귀 + 혀"),
    ]
    for i, (a, b, c_) in enumerate(rows):
        y = ey + i * 28
        sv.text(ex, y, a, 13, "#222", 700)
        sv.text(ex + 80, y, b, 13, "#0d47a1", 700)
        sv.text(ex + 200, y, c_, 11, "#555")
    ny = ey + len(rows) * 28 + 24
    notes = [
        ("확인할 것", True),
        (f"· 높이는 귀(노치 바닥) 한 곳만. 혀 끝은 바깥면보다 {TONGUE_RECESS:g} 들어감", False),
        (f"· 틈: 옆벽 {CLR_SIDE:g}, 슬롯·노치 폭 {SLOT_CLR:g}/쪽, 슬롯 길이 {SLOT_END:g}/쪽", False),
        ("   → 시험 조각으로 끼워 보고 확정", False),
        (f"· 다리 {LEG:g}: Micro USB 앵글 플러그 높이 실측 후 (플러그 + 케이블 굽힘)", False),
        ("· USB 구멍 위치: NodeMCU-32S Micro USB (보드 가운데 가정) 실측 후", False),
        ("   케이블은 다리 사이로 뒤쪽 (앵글 방향에 따라 앞)", False),
        ("· 아직 안 그림: 벽 접합(접착·턱), TFT 창·볼트", False),
    ]
    sv.rect(ex - 12, ny - 22, 580, len(notes) * 26 + 20, "#fff8e1", "#ffb300", 1.5, 8, 'stroke-dasharray="8 5"')
    for i, (s, b) in enumerate(notes):
        sv.text(ex, ny + i * 26, s, 13 if b else 12, "#c62828" if b else "#222", 700 if b else 400)
    sv.save("case-fold-assembly.svg")


if __name__ == "__main__":
    draw_top()
    draw_assembly()
