# -*- coding: utf-8 -*-
"""끼움 시험 조각 (DES-HW-01 "남은 일", DEC-HW-13·17): 본 가공 전에 업체가 먼저 깎는 작은 조각 4개.

실행: python docs/gen_fit_coupon.py   (gen_fold_case_draft.py의 상수·도그본 코드를 그대로 가져옴 → TOOL_D·TW_REAL·틈을
      거기서 바꾸면 이 조각도 같이 바뀜)
  → docs/draft/fit-coupon.svg (1:1 그림 + 설명), docs/draft/fit-coupon.dxf (업체 도면, R12, 한글 글자는 코드 페이지 ANSI_949, mm, 레이어 CUT·LABEL·SHEET)

무엇을 시험하나 (본 케이스의 끼움을 그대로 옮김, 왼쪽 → 오른쪽 한쪽 틈 c = 0.05 · 0.10 · 0.15 · 0.20 · 0.25 · 0.30, C·D는 앞 4개):
  A 슬롯판 (뚜껑·바닥 슬롯): 닫힌 슬롯 한 장 폭 TW_REAL + 2c, 두 장(판1+판2) 폭 2·TW_REAL + 2c, 길이 = 혀 20 + 2 × SLOT_END.
     인서트 구멍 Ø INS_HOLE − 0.2 · INS_HOLE · + 0.2 (M3 × 8 인서트 + 에폭시)
  B 노치판 (옆벽 위 귀 노치): 가장자리로 열린 노치 깊이 EAR_H, 한 장·두 장 폭 같은 c 6가지. USB-C 구멍(본 치수), 통기구 2 × 15
  C 핑거 받는 판 (앞벽·뚜껑 쪽 노치): 네 변에 노치 2개씩 (폭 8 + 2c, 깊이 TW), 모따기 모서리에서 반시계로 c 0.05 → 0.20
  D 핑거 혀 판 (옆벽 혀): 위 톱니 8 × TW 2개 (C 네 변에 차례로 끼움), 아래 혀 20 × TONGUE (A 슬롯 길이 방향 시험)
  모든 끼움 안쪽 모서리에 도그본 R = TOOL_D / 2 (본 배치도와 같은 dogbone_path), USB·통기구는 본 배치도처럼 도그본 없음.
조각 구별: 자른 조각엔 글자가 없음 → A·B는 왼쪽 아래 모서리 모따기 3 (모따기 쪽 = c 0.05), C는 왼쪽 아래 모따기.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_fold_case_draft as G   # noqa: E402  (__main__ 아래만 파일을 씀 → import는 계산만)

# 한쪽 틈 후보 (지금 설계 0.1 = SLOT_CLR = FJ_CLR = CLR_SIDE). 2026-12-09 사용자: 업체가 가공 공차를 몰라 공차 시험을 겸함 →
# 0.25·0.30 추가 (~~0.05~0.20 네 칸~~). C 핑거 받는 판은 변이 4개라 앞 4개 (CS_FJ)
CS = (0.05, 0.10, 0.15, 0.20, 0.25, 0.30)
CS_FJ = CS[:4]
P1_X0, P1_DX = 8.0, 8.0                # 한 장 홈: 첫 중심 (조각 왼쪽 끝에서), 간격
P2_X0, P2_DX = P1_X0 + len(CS) * P1_DX + 2.0, 11.0   # 두 장 홈
X_SINGLE = [P1_X0 + P1_DX * i for i in range(len(CS))]
X_DOUBLE = [P2_X0 + P2_DX * i for i in range(len(CS))]
X_RIGHT = X_DOUBLE[-1] + 6.0           # 두 장 홈 오른쪽 끝 다음 (구멍·통기구 자리 시작)
T1 = G.TW_REAL                          # 한 장
T2 = 2 * G.TW_REAL                      # 두 장 (판1+판2)
SLOT_L = G.TONGUE_L + 2 * 0.1    # 슬롯 길이 (혀 20 + 0.2). 주문한 조각(0d49b2a) 그대로 고정: 본 생성기 SLOT_END는 2026-12-12 보정 규칙으로 없어짐
NOTCH_D = G.EAR_H                       # 귀 노치 깊이 10
FJ_W = 8.0                              # 핑거 톱니 폭 (본 케이스 앞벽↔옆벽 8.0)
CH = 3.0                                # 구별용 모따기
GAP = G.SHEET_GAP                       # 조각 사이 = 공구 지름
DB = lambda pts, hole=False, tag="": G.dogbone_path(pts, hole=hole, tag=tag)
RECT = lambda x0, y0, x1, y1: [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
PLAIN = lambda pts: [(x, y, None) for x, y in pts]

# 좌표: DXF와 같이 위로 +Y, mm. 조각마다 (이름, 바깥 path, [("p", path) | ("c", x, y, r)], 설명)
PIECES = []

# ---------------------------------------------------------------- A 슬롯판 (홈 12개 + 인서트 구멍 3)
uw, uh = G.USB_HOLE                    # Y × Z → 판에서는 가로 × 세로
PW = X_RIGHT + max(uw, G.VENT_L, 14.0) + 4.0   # A·B 같은 폭 (오른쪽: A 인서트 구멍, B USB·통기구)
AX, AY, AW, AH = GAP, GAP, PW, 40.0
a_out = [(AX + CH, AY), (AX + AW, AY), (AX + AW, AY + AH), (AX, AY + AH), (AX, AY + CH)]
a_holes, a_desc = [], []
sy0 = AY + (AH - SLOT_L) / 2
for i, c in enumerate(CS):
    cx = AX + X_SINGLE[i]
    w = T1 + 2 * c
    a_holes.append(("p", DB(RECT(cx - w / 2, sy0, cx + w / 2, sy0 + SLOT_L), True, "A")))
    a_desc.append(f"한 장 {w:.2f}")
for i, c in enumerate(CS):
    cx = AX + X_DOUBLE[i]
    w = T2 + 2 * c
    a_holes.append(("p", DB(RECT(cx - w / 2, sy0, cx + w / 2, sy0 + SLOT_L), True, "A")))
    a_desc.append(f"두 장 {w:.2f}")
INS_TRY = (4.2, 4.4, 4.6)   # 주문한 조각(0d49b2a) 그대로 고정 (본 생성기 INS_HOLE은 2026-12-12 Ø4.2로 바뀜)
for i, d in enumerate(INS_TRY):
    a_holes.append(("c", AX + X_RIGHT + 2.0 + 7.0, AY + 9 + 11 * i, d / 2))
PIECES.append(("A", DB(a_out, False, "A"), a_holes,
               f"슬롯판 {AW:g} × {AH:g}: 슬롯 길이 {SLOT_L:.1f}, 한 장 폭 " + " · ".join(f"{T1 + 2 * c:.2f}" for c in CS) +
               ", 두 장 폭 " + " · ".join(f"{T2 + 2 * c:.2f}" for c in CS) +
               f", 인서트 구멍 Ø" + " · ".join(f"{d:.1f}" for d in INS_TRY) + " (아래 → 위)"))

# ---------------------------------------------------------------- B 노치판 (위 변에서 노치 12개 + USB·통기구)
BX, BY, BW_, BH = GAP, AY + AH + GAP, PW, 25.0
top = BY + BH
b_pts = [(BX + CH, BY), (BX + BW_, BY), (BX + BW_, top)]
notches = [(BX + X_SINGLE[i], T1 + 2 * c) for i, c in enumerate(CS)] + [(BX + X_DOUBLE[i], T2 + 2 * c) for i, c in enumerate(CS)]
for cx, w in sorted(notches, reverse=True):          # 오른쪽 → 왼쪽 (위 변을 반시계로)
    b_pts += [(cx + w / 2, top), (cx + w / 2, top - NOTCH_D), (cx - w / 2, top - NOTCH_D), (cx - w / 2, top)]
b_pts += [(BX, top), (BX, BY + CH)]
ucx, ucy = BX + X_RIGHT + 2.0 + uw / 2, BY + 7
vent = RECT(BX + X_RIGHT + 2.0, BY + 18, BX + X_RIGHT + 2.0 + G.VENT_L, BY + 18 + G.VENT_W)
b_holes = [("p", PLAIN(RECT(ucx - uw / 2, ucy - uh / 2, ucx + uw / 2, ucy + uh / 2))), ("p", PLAIN(vent))]
PIECES.append(("B", DB(b_pts, False, "B"), b_holes,
               f"노치판 {BW_:g} × {BH:g}: 노치 깊이 {NOTCH_D:g}, 한 장 폭 " + " · ".join(f"{T1 + 2 * c:.2f}" for c in CS) +
               ", 두 장 폭 " + " · ".join(f"{T2 + 2 * c:.2f}" for c in CS) +
               f", USB-C 구멍 {uw:.1f} × {uh:.1f}, 통기구 {G.VENT_W:g} × {G.VENT_L:g}"))

# ---------------------------------------------------------------- C 핑거 받는 판 40 × 40 (네 변, 변마다 c 하나)
CX0, CY0, CW = AX + AW + GAP, GAP, 40.0
cells = ((8.0, 16.0), (24.0, 32.0))    # 변 40 = 8 × 5칸, 가운데 2칸이 노치


def edge_pts(p0, p1, inward, c):
    """p0 → p1 변 위에 노치 2개 (깊이 TW, 폭 8 + 2c). inward = 판 안쪽 단위 벡터."""
    ex, ey = (p1[0] - p0[0]) / CW, (p1[1] - p0[1]) / CW
    out = [p0]
    for s0, s1 in cells:
        a, b = s0 - c, s1 + c
        P = lambda s, d: (p0[0] + ex * s + inward[0] * d, p0[1] + ey * s + inward[1] * d)
        out += [P(a, 0), P(a, G.TW), P(b, G.TW), P(b, 0)]
    return out


x0, y0, x1, y1 = CX0, CY0, CX0 + CW, CY0 + CW
c_pts = [(x0 + CH, y0)] + edge_pts((x0, y0), (x1, y0), (0, 1), CS_FJ[0])[1:]
c_pts += edge_pts((x1, y0), (x1, y1), (-1, 0), CS_FJ[1])
c_pts += edge_pts((x1, y1), (x0, y1), (0, -1), CS_FJ[2])
c_pts += edge_pts((x0, y1), (x0, y0), (1, 0), CS_FJ[3]) + [(x0, y0 + CH)]
PIECES.append(("C", DB(c_pts, False, "C"), [],
               f"핑거 받는 판 {CW:g} × {CW:g}: 노치 깊이 {G.TW:g}, 폭 8 + 2c = " + " · ".join(f"{FJ_W + 2 * c:.2f}" for c in CS_FJ) +
               " (모따기 모서리부터 반시계: 아래 · 오른 · 위 · 왼)"))

# ---------------------------------------------------------------- D 핑거 혀 판 40 × 20 + 톱니·혀
DX0, DY0 = CX0, CY0 + CW + GAP + G.TONGUE   # 몸통 아래 변 (혀가 아래로 TONGUE)
d0, d1, dt = DY0, DY0 + 20.0, DY0 + 20.0
tl0, tl1 = DX0 + (CW - G.TONGUE_L) / 2, DX0 + (CW + G.TONGUE_L) / 2
d_pts = [(DX0, d0), (tl0, d0), (tl0, d0 - G.TONGUE), (tl1, d0 - G.TONGUE), (tl1, d0), (DX0 + CW, d0), (DX0 + CW, dt)]
for s0, s1 in reversed(cells):
    d_pts += [(DX0 + s1, dt), (DX0 + s1, dt + G.TW), (DX0 + s0, dt + G.TW), (DX0 + s0, dt)]
d_pts.append((DX0, dt))
PIECES.append(("D", DB(d_pts, False, "D"), [],
               f"핑거 혀 판 {CW:g} × 20: 위 톱니 {FJ_W:g} × {G.TW:g} 2개 (C 네 변에 차례로), 아래 혀 {G.TONGUE_L:g} × {G.TONGUE:g} (A 슬롯 길이 {SLOT_L:.1f})"))

SHEET_W = math.ceil(CX0 + CW + GAP)
# 홈마다 글자 (조각 기준 x는 A·B 같음): (x, 도면 폭, 한쪽 틈)
LABELS = [(AX + X_SINGLE[i], T1 + 2 * c, c) for i, c in enumerate(CS)] + [(AX + X_DOUBLE[i], T2 + 2 * c, c) for i, c in enumerate(CS)]
SHEET_H = math.ceil(max(BY + BH, d1 + G.TW) + GAP)


# ---------------------------------------------------------------- 검사
def check():
    warn, ok = [], []
    flat = {n: (G.path_flat(o, 3.0), [G.path_flat(h[1], 3.0) if h[0] == "p" else (h[1], h[2], h[3]) for h in hs]) for n, o, hs, _ in PIECES}
    bb = {n: (min(p[0] for p in f[0]), min(p[1] for p in f[0]), max(p[0] for p in f[0]), max(p[1] for p in f[0])) for n, f in flat.items()}
    names = list(bb)
    gmin = min(max(bb[b][0] - bb[a][2], bb[a][0] - bb[b][2], bb[b][1] - bb[a][3], bb[a][1] - bb[b][3])
               for i, a in enumerate(names) for b in names[i + 1:])
    (warn if gmin < GAP - 1e-9 else ok).append(f"조각 사이 최소 {gmin:.2f} ≥ 공구 {G.TOOL_D:g}")
    out = [n for n, b in bb.items() if b[0] < GAP - 1e-9 or b[1] < GAP - 1e-9 or b[2] > SHEET_W - GAP + 1e-9 or b[3] > SHEET_H - GAP + 1e-9]
    (warn if out else ok).append(f"시트 {SHEET_W} × {SHEET_H} 안: " + (", ".join(out) if out else "모두"))
    worst = []
    for n, (o, hs) in flat.items():
        ribs = G.rib_scan(o, hs, 6.0)
        m = min((r[0] for r in ribs), default=99)
        worst.append((m, n))
        if m < G.MIN_RIB - 1e-9:
            warn.append(f"{n} 살 {m:.2f} < {G.MIN_RIB:g}")
    ok.append("살 최소 " + ", ".join(f"{n} {m:.2f}" for m, n in sorted(worst, key=lambda t: t[1])) + f" (≥ {G.MIN_RIB:g})")
    nb = {t: sum(1 for d in G.DOGBONES if d[0] == t) for t in "ABCD"}
    ok.append("도그본 " + ", ".join(f"{t} {k}" for t, k in nb.items()) + f" (R {G.DOGBONE_R:g})")
    narrow = min(min(T1 + 2 * c for c in CS), G.VENT_W)
    (warn if narrow < G.TOOL_D - 1e-9 else ok).append(f"가장 좁은 절단 {narrow:.2f} ≥ 공구 {G.TOOL_D:g}")
    return warn, ok


# ---------------------------------------------------------------- DXF (본 배치도와 같은 R12 형식)
def write_dxf(path):
    L = []

    def g(code, val):
        L.append(f"{code:>3}")
        L.append(f"{val:.4f}" if isinstance(val, float) else str(val))

    def poly(p, layer):
        g(0, "POLYLINE"); g(8, layer); g(66, 1); g(10, 0.0); g(20, 0.0); g(30, 0.0); g(70, 1)
        n = len(p)
        for i, (x, y, a) in enumerate(p):
            g(0, "VERTEX"); g(8, layer); g(10, float(x)); g(20, float(y)); g(30, 0.0)
            if a is not None:
                nx, ny = p[(i + 1) % n][:2]
                g(42, float(math.tan(G._sweep(x, y, nx, ny, a) / 4)))
        g(0, "SEQEND"); g(8, layer)

    def text(x, y, h, s):
        G.dxf_text(g, x, y, h, s)

    g(999, "fit-coupon.dxf - gen_fit_coupon.py, units mm, layer CUT = cut lines only")
    g(0, "SECTION"); g(2, "HEADER")
    g(9, "$ACADVER"); g(1, "AC1009")
    g(9, "$DWGCODEPAGE"); g(3, G.DXF_CODEPAGE)
    g(9, "$INSBASE"); g(10, 0.0); g(20, 0.0); g(30, 0.0)
    g(9, "$EXTMIN"); g(10, 0.0); g(20, -24.0); g(30, 0.0)
    g(9, "$EXTMAX"); g(10, float(SHEET_W)); g(20, float(SHEET_H)); g(30, 0.0)
    g(0, "ENDSEC")
    g(0, "SECTION"); g(2, "TABLES")
    g(0, "TABLE"); g(2, "LTYPE"); g(70, 1)
    g(0, "LTYPE"); g(2, "CONTINUOUS"); g(70, 0); g(3, "Solid line"); g(72, 65); g(73, 0); g(40, 0.0)
    g(0, "ENDTAB")
    G.dxf_text_tables(g)
    layers = (("0", 7), ("CUT", 1), ("LABEL", 5), ("SHEET", 8))
    g(0, "TABLE"); g(2, "LAYER"); g(70, len(layers))
    for nm, col in layers:
        g(0, "LAYER"); g(2, nm); g(70, 0); g(62, col); g(6, "CONTINUOUS")
    g(0, "ENDTAB")
    g(0, "ENDSEC")
    g(0, "SECTION"); g(2, "ENTITIES")
    poly(PLAIN(RECT(0.0, 0.0, float(SHEET_W), float(SHEET_H))), "SHEET")
    for n, o, hs, _d in PIECES:
        poly(o, "CUT")
        for h in hs:
            if h[0] == "p":
                poly(h[1], "CUT")
            else:
                g(0, "CIRCLE"); g(8, "CUT"); g(10, float(h[1])); g(20, float(h[2])); g(30, 0.0); g(40, float(h[3]))
    text(AX + 4, AY + AH - 5, 2.5, "A 슬롯판")
    text(BX + 4, BY + 3, 2.5, "B 노치판")
    text(CX0 + 10, CY0 + 18, 2.5, "C 핑거 받는 판")
    text(DX0 + 11, DY0 + 8, 2.5, "D 핑거 혀 판")
    for x, wd, c in LABELS:        # 홈마다: 위 = 도면 폭, 아래 = 한쪽 틈 (A 슬롯 아래, B 노치 아래)
        for yb in (AY + 2.0, BY + BH - NOTCH_D - 6.0):
            G.dxf_text(g, x, yb + 2.6, 1.4, f"{wd:.2f}", center=True)
            G.dxf_text(g, x, yb + 0.6, 1.4, f"{c:.2f}", center=True)
    text(0.0, -5.0, 2.5, f"끼움 시험 조각 · 단위 mm, 1:1 · 포맥스(발포 PVC) {G.TW:g}T · CUT 레이어만 자름 (LABEL·SHEET는 안 자름)")
    text(0.0, -10.0, 2.5, f"선 = 완성 치수: 공구 보정은 바깥선은 바깥쪽, 구멍은 안쪽 ({G.TOOL_NOTE}) · "
                          f"홈 아래 숫자: 위 = 도면 폭 mm, 아래 = 한쪽 틈 (" + " · ".join(f"{c:.2f}" for c in CS) + ")")
    text(0.0, -21.5, 2.5, "가공 뒤 홈 실제 폭을 재어 위 숫자 (도면 폭)와 비교하면 가공 공차를 알 수 있음")
    G.dxf_tool_mark(g, 0.0, -15.5)   # 엔드밀 지름 실제 크기 원 (LABEL, 안 자름)
    g(0, "ENDSEC")
    g(0, "EOF")
    with open(path, "w", encoding=G.DXF_ENC, newline="\r\n") as fh:
        fh.write("\n".join(L) + "\n")


# ---------------------------------------------------------------- SVG (1:1 그림 + 설명)
def write_svg(path, warn, ok):
    S, M, TOP = 6.0, 30.0, 70.0        # 1 mm = 6 px
    W = SHEET_W * S + 2 * M
    lines = [f"끼움 시험 조각 (포맥스 {G.TW:g}T, 시트 {SHEET_W} × {SHEET_H}, 공구 TOOL_D {G.TOOL_D:g} = {G.TOOL_NOTE}, 실두께 TW_REAL {G.TW_REAL:g})",
             "한쪽 틈 c = " + " · ".join(f"{c:.2f}" for c in CS) + " (왼쪽 → 오른쪽, 모따기 쪽이 0.05). 지금 설계 값 0.1. 홈 아래 숫자: 위 = 도면 폭 mm, 아래 = 한쪽 틈",
             "공차 시험: 가공 뒤 홈 실제 폭을 재어 도면 폭과 비교 (C 핑거 받는 판은 변 4개라 c " + " · ".join(f"{c:.2f}" for c in CS_FJ) + ")"] + \
            [f"{n}: {d}" for n, _o, _h, d in PIECES] + \
            [f"끼워 볼 것: 포맥스 {G.TW:g}T 아무 조각·D를 A 슬롯·B 노치에 (한 장), 두 장 겹쳐 (판1+판2), D 톱니를 C 네 변에, D 아래 혀를 A 슬롯 길이 방향으로,",
             "M3 × 8 인서트를 A 구멍 3개에, USB-C 플러그를 B 구멍에. 손으로 밀어 들어가고 흔들리지 않는 c를 고름 → 생성기 SLOT_CLR·FJ_CLR·CLR_SIDE",
             "검사: " + ("경고 " + "; ".join(warn) if warn else "경고 0") + " · " + " · ".join(ok)]
    H = TOP + SHEET_H * S + 2 * M + 22 * len(lines)
    fy = lambda y: TOP + M + (SHEET_H - y) * S
    fx = lambda x: M + x * S
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W:.0f}" height="{H:.0f}" viewBox="0 0 {W:.0f} {H:.0f}">',
         '<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}</style>',
         f'<rect width="{W:.0f}" height="{H:.0f}" fill="#fff"/>',
         f'<text x="{M}" y="32" font-size="20" font-weight="700" fill="#222">끼움 시험 조각 (fit-coupon.dxf와 같은 배치, 1 mm = {S:g} px)</text>',
         f'<rect x="{fx(0):.1f}" y="{fy(SHEET_H):.1f}" width="{SHEET_W * S:.1f}" height="{SHEET_H * S:.1f}" fill="#f5f5f5" stroke="#9e9e9e"/>']

    def pd(p):
        pts = G.path_flat(p, 5.0)
        return "M" + " L".join(f"{fx(x):.2f},{fy(y):.2f}" for x, y in pts) + " Z"

    for n, out, hs, _d in PIECES:
        d = pd(out) + " " + " ".join(pd(h[1]) for h in hs if h[0] == "p")
        o.append(f'<path d="{d}" fill="#fff3e0" fill-rule="evenodd" stroke="#d32f2f" stroke-width="1.2"/>')
        for h in hs:
            if h[0] == "c":
                o.append(f'<circle cx="{fx(h[1]):.2f}" cy="{fy(h[2]):.2f}" r="{h[3] * S:.2f}" fill="#fff" stroke="#d32f2f" stroke-width="1.2"/>')
    for t, x, y in (("A", AX + 4, AY + AH - 6), ("B", BX + 4, BY + 3), ("C", CX0 + 18, CY0 + 18), ("D", DX0 + 18, DY0 + 8)):
        o.append(f'<text x="{fx(x):.1f}" y="{fy(y):.1f}" font-size="22" font-weight="700" fill="#1565c0">{t}</text>')
    for x, wd, c in LABELS:
        for yb in (AY + 2.0, BY + BH - NOTCH_D - 6.0):
            o.append(f'<text x="{fx(x):.1f}" y="{fy(yb + 2.6) + 4:.1f}" font-size="10" font-weight="700" fill="#333" text-anchor="middle">{wd:.2f}</text>')
            o.append(f'<text x="{fx(x):.1f}" y="{fy(yb + 0.6) + 4:.1f}" font-size="10" fill="#1565c0" text-anchor="middle">{c:.2f}</text>')
    r = G.TOOL_D / 2 * S   # 엔드밀 지름 실제 크기 원 (이 그림 배율 그대로)
    o.append(f'<circle cx="{M + r:.1f}" cy="52" r="{r:.2f}" fill="none" stroke="#d32f2f" stroke-width="1.2"/>'
             f'<text x="{M + 2 * r + 8:.1f}" y="57" font-size="14" font-weight="700" fill="#d32f2f">← {G.TOOL_NOTE} (그림과 같은 배율)</text>')
    y = TOP + SHEET_H * S + 2 * M + 10
    for s in lines:
        s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
        o.append(f'<text x="{M}" y="{y:.0f}" font-size="14" fill="#333">{s}</text>')
        y += 22
    o.append("</svg>")
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(o))


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    w, k = check()
    write_dxf(G.out_path("fit-coupon.dxf"))
    write_svg(G.out_path("fit-coupon.svg"), w, k)
    _dwg_ok, _dwg_msg = G.dxf_to_dwg(G.out_path("fit-coupon.dxf"))
    print(f"시트 {SHEET_W} × {SHEET_H}, 경고 {len(w)}건")
    for s in w:
        print("  경고:", s)
    for s in k:
        print("  ok:", s)
    for n, _o, _h, d in PIECES:
        print(f"  {n}: {d}")
    print("wrote docs/draft/fit-coupon.dxf, docs/draft/fit-coupon.svg")
    print(("ok: " if _dwg_ok else "알림: ") + _dwg_msg)
    _pv_ok, _pv_msg = G.dxf_preview(G.out_path("fit-coupon.dxf"))
    print(("ok: " if _pv_ok else "알림: ") + _pv_msg)
