# -*- coding: utf-8 -*-
"""끼움 시험 조각 설계 ↔ 실측 비교 그림 (가공용 아님, DXF 없음).

2026-12-12 사용자: "가공공차 도면을 바탕으로, 설계 길이와 실측 길이를 표시한 도면" → 설계와 가공 차이 비교 자료.
실행: python docs/gen_fit_coupon_measured.py
  입력: 형상 = gen_fit_coupon.py (도면 fit-coupon.dxf, 커밋 0d49b2a와 같은 값), 실측 = docs/measurements/fit-coupon-measured.csv
  출력: docs/draft/fit-coupon-measured.svg (+ -preview.png, resvg_py가 있을 때만)
실측값이 새로 오면 CSV의 measured 칸만 채우고 다시 실행. 그림·표에는 실측값이 있는 곳만 나옴 (2026-12-12 사용자 "안 잰 곳은 따로 표기 하지 않고"),
빈칸 = 아직 안 잼 → CSV가 다음 측정 목록.
차이 색: 넓음 (+) 주황 · 좁음 (−) 파랑 · 같음 (±0.02 안) 초록 · 안 잼 회색.
"""
import csv
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_fit_coupon as C        # noqa: E402  (형상만 가져옴, 파일은 안 씀)
import gen_fold_case_draft as G   # noqa: E402

CSV_PATH = os.path.join(HERE, "measurements", "fit-coupon-measured.csv")
DRAWING = "fit-coupon.dxf 0d49b2a"
SAME_TOL = 0.02
COL = {"+": "#d84315", "-": "#1565c0", "0": "#2e7d32", None: "#9e9e9e"}

# ---------------------------------------------------------------- 측정 위치: key → (이름, 설계값 | None)
DESIGN = {"thick": ("원판 두께", G.TW_REAL)}
for i, c in enumerate(C.CS):
    DESIGN[f"A_s{i + 1}"] = (f"A 슬롯 한 장 c {c:.2f}", C.T1 + 2 * c)
    DESIGN[f"A_d{i + 1}"] = (f"A 슬롯 두 장 c {c:.2f}", C.T2 + 2 * c)
    DESIGN[f"B_n{i + 1}"] = (f"B 노치 한 장 c {c:.2f}", C.T1 + 2 * c)
    DESIGN[f"B_m{i + 1}"] = (f"B 노치 두 장 c {c:.2f}", C.T2 + 2 * c)
for i, d in enumerate(C.INS_TRY):
    DESIGN[f"A_ins{i + 1}"] = (f"A 인서트 구멍 Ø{d:.1f}", d)
for i, c in enumerate(C.CS_FJ):
    DESIGN[f"C_e{i + 1}"] = (f"C 핑거 노치 폭 c {c:.2f} ({('아래', '오른', '위', '왼')[i]} 변)", C.FJ_W + 2 * c)
DESIGN.update({
    "A_slotL": ("A 슬롯 길이", C.SLOT_L), "A_W": ("A 바깥 가로", C.AW), "A_H": ("A 바깥 세로", C.AH),
    "B_notchD": ("B 노치 깊이", C.NOTCH_D), "B_W": ("B 바깥 가로", C.BW_), "B_H": ("B 바깥 세로", C.BH),
    "B_usbW": ("B USB-C 구멍 가로", C.uw), "B_usbH": ("B USB-C 구멍 세로", C.uh),
    "B_ventW": ("B 통기구 폭", G.VENT_W), "B_ventL": ("B 통기구 길이", G.VENT_L),
    "vent_fit": ("통기구 끝 ↔ 끼운 판 끝", None),
    "C_depth": ("C 핑거 노치 깊이", G.TW), "C_W": ("C 바깥 가로", C.CW), "C_H": ("C 바깥 세로", C.CW),
    "D_W": ("D 가로 (톱니·혀 포함)", C.CW), "D_H": ("D 몸통 세로", 20.0), "D_Htot": ("D 전체 세로 (톱니·혀 포함)", 20.0 + G.TW + G.TONGUE), "D_tooth": ("D 톱니 폭", C.FJ_W),
    "D_tongueL": ("D 혀 길이", G.TONGUE_L), "D_tongueH": ("D 혀 높이", G.TONGUE),
})
GROUPS = [   # 요약 계산 묶음 (차이 평균)
    ("닫힌 포켓 홈 (A 슬롯 폭)", [k for k in DESIGN if k.startswith(("A_s", "A_d"))]),
    ("열린 노치 (B 노치 폭)", [k for k in DESIGN if k.startswith(("B_n", "B_m"))]),
    ("공구 한 번 지나간 홈 (B 통기구 폭·길이)", ["B_ventW", "B_ventL"]),
    ("핑거 노치 (C)", [k for k in DESIGN if k.startswith("C_e")]),
    ("구멍 (A 인서트, B USB-C)", ["A_ins1", "A_ins2", "A_ins3", "B_usbW", "B_usbH"]),
    ("바깥 윤곽·톱니·혀 (A·B·C·D)", ["A_W", "A_H", "B_W", "B_H", "C_W", "C_H", "D_W", "D_H", "D_Htot", "D_tooth", "D_tongueL", "D_tongueH"]),
]


def load():
    meas = {}
    with open(CSV_PATH, encoding="utf-8", newline="") as fh:
        rows = [r for r in fh if not r.startswith("#")]
    for r in csv.DictReader(rows):
        k = r["key"].strip()
        if k not in DESIGN:
            raise SystemExit(f"CSV key 모름: {k} (생성기 DESIGN에 없음)")
        v = r["measured"].strip()
        meas[k] = (float(v) if v else None, r["date"].strip(), r["note"].strip())
    return meas


MEAS = load()


def has(k):
    return MEAS.get(k, (None,))[0] is not None


def diff(k):
    d, m = DESIGN[k][1], MEAS.get(k, (None,))[0]
    if d is None or m is None:
        return None, None
    x = m - d
    return x, ("0" if abs(x) <= SAME_TOL else "+" if x > 0 else "-")


def f2(v):
    if v is None:
        return "—"
    return f"{v:.2f}" if v < 10 else f"{v:.2f}".rstrip("0").rstrip(".")   # 137.57, 138, 15.3


def fd(x):
    return "" if x is None else f"{x:+.2f}".replace("-", "−")


def label(k):
    """'설계 3.10 / 실측 3.50 (+0.40)'"""
    x, _s = diff(k)
    m = MEAS.get(k, (None,))[0]
    return f"설계 {f2(DESIGN[k][1])} / 실측 {f2(m)}" + (f" ({fd(x)})" if x is not None else "")


def color(k):
    return COL[diff(k)[1]]


# ---------------------------------------------------------------- 그림 좌표 (mm, 위로 +Y) → px
OFF = {"A": (0.0, 0.0), "B": (0.0, 24.0), "C": (34.0, 0.0), "D": (34.0, 24.0)}   # 조각 사이를 벌려 치수 자리
S = 7.0
XMIN, XMAX = -24.0, C.CX0 + C.CW + 34.0 + 46.0
YMIN, YMAX = -16.0, C.SHEET_H + 24.0 + 16.0
M, TOP = 30.0, 120.0
W = (XMAX - XMIN) * S + 2 * M
fx = lambda x: M + (x - XMIN) * S
fy = lambda y: TOP + (YMAX - y) * S
FONT = '<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}</style>'


def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


class Svg:
    def __init__(self):
        self.o = []

    def text(self, x, y, s, size=11, fill="#333", anchor="start", weight=400, rot=None):
        tr = f' transform="rotate({rot} {x:.1f} {y:.1f})"' if rot is not None else ""
        self.o.append(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" font-weight="{weight}" fill="{fill}" text-anchor="{anchor}"{tr}>{esc(s)}</text>')

    def line(self, x0, y0, x1, y1, stroke="#555", w=1.0, extra=""):
        self.o.append(f'<line x1="{x0:.1f}" y1="{y0:.1f}" x2="{x1:.1f}" y2="{y1:.1f}" stroke="{stroke}" stroke-width="{w}" {extra}/>')

    def arrow_line(self, x0, y0, x1, y1, stroke):
        self.line(x0, y0, x1, y1, stroke, 1.0, 'marker-start="url(#ar)" marker-end="url(#ar)"')

    # 치수선 (mm 좌표). 가로: (x0, x1) 위 y_ref(모양 끝)에서 y_dim까지 보조선
    def dim_h(self, k, x0, x1, y_ref, y_dim, above=True, txt=None):
        if not has(k):
            return
        c = color(k)
        for x in (x0, x1):
            self.line(fx(x), fy(y_ref), fx(x), fy(y_dim) + (-4 if y_dim > y_ref else 4), "#999", 0.6)
        self.arrow_line(fx(x0), fy(y_dim), fx(x1), fy(y_dim), c)
        self.text((fx(x0) + fx(x1)) / 2, fy(y_dim) + (-5 if above else 14), txt or label(k), 11, c, "middle", 700 if diff(k)[0] is not None else 400)

    def dim_v(self, k, y0, y1, x_ref, x_dim, side="left", txt=None, rot=False):
        if not has(k):
            return
        c = color(k)
        for y in (y0, y1):
            self.line(fx(x_ref), fy(y), fx(x_dim) + (4 if x_dim > x_ref else -4), fy(y), "#999", 0.6)
        self.arrow_line(fx(x_dim), fy(y0), fx(x_dim), fy(y1), c)
        ym = (fy(y0) + fy(y1)) / 2
        wt = 700 if diff(k)[0] is not None else 400
        if rot:
            self.text(fx(x_dim) - 4, ym, txt or label(k), 10, c, "middle", wt, -90)
        elif side == "left":
            self.text(fx(x_dim) - 6, ym + 4, txt or label(k), 11, c, "end", wt)
        else:
            self.text(fx(x_dim) + 6, ym + 4, txt or label(k), 11, c, "start", wt)

    def stack(self, k, x, y_top, w):
        """좁은 홈 아래 세 줄: 설 / 실 / 차. (x, y_top) mm = 홈 가운데·아래 끝, w = 홈 폭 (가로 치수 표시)."""
        if not has(k):
            return
        c = color(k)
        yd = y_top - 0.9
        self.arrow_line(fx(x - w / 2), fy(yd), fx(x + w / 2), fy(yd), c)
        x_, _s = diff(k)
        px, py = fx(x), fy(yd)
        self.text(px, py + 12, f"설 {f2(DESIGN[k][1])}", 9.5, "#555", "middle")
        self.text(px, py + 23, f"실 {f2(MEAS.get(k, (None,))[0])}", 9.5, c, "middle", 700 if x_ is not None else 400)
        if x_ is not None:
            self.text(px, py + 34, fd(x_), 9.5, c, "middle", 700)


def piece_paths(sv):
    for n, out, hs, _d in C.PIECES:
        ox, oy = OFF[n]

        def pd(p):
            pts = G.path_flat(p, 5.0)
            return "M" + " L".join(f"{fx(x + ox):.2f},{fy(y + oy):.2f}" for x, y in pts) + " Z"
        d = pd(out) + " " + " ".join(pd(h[1]) for h in hs if h[0] == "p")
        sv.o.append(f'<path d="{d}" fill="#f7f7f7" fill-rule="evenodd" stroke="#222" stroke-width="1.1"/>')
        for h in hs:
            if h[0] == "c":
                sv.o.append(f'<circle cx="{fx(h[1] + ox):.2f}" cy="{fy(h[2] + oy):.2f}" r="{h[3] * S:.2f}" fill="#fff" stroke="#222" stroke-width="1.1"/>')


def draw_dims(sv):
    # ---- A 슬롯판
    ax, ay = OFF["A"]
    A0x, A0y = C.AX + ax, C.AY + ay
    for i in range(len(C.CS)):
        sv.stack(f"A_s{i + 1}", A0x + C.X_SINGLE[i], C.sy0 + ay, C.T1 + 2 * C.CS[i])
        sv.stack(f"A_d{i + 1}", A0x + C.X_DOUBLE[i], C.sy0 + ay, C.T2 + 2 * C.CS[i])
    sv.dim_h("A_W", A0x, A0x + C.AW, A0y, A0y - 6, above=False)
    sv.dim_v("A_H", A0y, A0y + C.AH, A0x, A0x - 4)
    xs = A0x + C.X_RIGHT + 1.6
    sv.dim_v("A_slotL", C.sy0 + ay, C.sy0 + ay + C.SLOT_L, A0x + C.X_DOUBLE[-1] + 3.4, xs, rot=True)
    for i, d in enumerate(C.INS_TRY):
        cx, cy = A0x + C.X_RIGHT + 9, A0y + 9 + 11 * i
        k = f"A_ins{i + 1}"
        if not has(k):
            continue
        sv.line(fx(cx + d / 2), fy(cy), fx(A0x + C.AW + 2), fy(cy), "#999", 0.6)
        sv.text(fx(A0x + C.AW + 2.5), fy(cy) + 4, f"Ø {label(k)}", 11, color(k), "start", 700 if diff(k)[0] is not None else 400)
    # ---- B 노치판
    bx, by = OFF["B"]
    B0x, B0y = C.BX + bx, C.BY + by
    top = B0y + C.BH
    for i in range(len(C.CS)):
        sv.stack(f"B_n{i + 1}", B0x + C.X_SINGLE[i], top - C.NOTCH_D, C.T1 + 2 * C.CS[i])
        sv.stack(f"B_m{i + 1}", B0x + C.X_DOUBLE[i], top - C.NOTCH_D, C.T2 + 2 * C.CS[i])
    sv.dim_v("B_notchD", top - C.NOTCH_D, top, B0x + C.X_SINGLE[0] - C.T1 / 2, B0x + 1.6, rot=True)
    vx0, vy0 = B0x + C.X_RIGHT + 2.0, B0y + 18
    sv.dim_h("B_ventL", vx0, vx0 + G.VENT_L, vy0 + G.VENT_W, top + 3.5)
    sv.dim_h("B_W", B0x, B0x + C.BW_, top, top + 10)
    sv.dim_v("B_H", B0y, top, B0x, B0x - 4)
    sv.dim_v("B_ventW", vy0, vy0 + G.VENT_W, vx0 + G.VENT_L, B0x + C.BW_ + 3, side="right")
    ux, uy = C.ucx + bx, C.ucy + by
    sv.dim_h("B_usbW", ux - C.uw / 2, ux + C.uw / 2, uy - C.uh / 2, B0y - 4, above=False)
    sv.dim_v("B_usbH", uy - C.uh / 2, uy + C.uh / 2, ux + C.uw / 2, B0x + C.BW_ + 3, side="right")
    # ---- C 핑거 받는 판 (변마다 노치 2개, 변마다 c 하나)
    cx_, cy_ = OFF["C"]
    x0, y0 = C.CX0 + cx_, C.CY0 + cy_
    x1, y1 = x0 + C.CW, y0 + C.CW
    s0, s1 = C.cells[0]
    for i, (k, pos) in enumerate((("C_e1", "bottom"), ("C_e2", "right"), ("C_e3", "top"), ("C_e4", "left"))):
        c = C.CS_FJ[i]
        w = C.FJ_W + 2 * c
        if pos == "bottom":
            sv.dim_h(k, x0 + s0 - c, x0 + s0 - c + w, y0, y0 - 3, above=False, txt=f"c {c:.2f}: " + label(k))
        elif pos == "top":
            sv.dim_h(k, x1 - s1 - c, x1 - s1 - c + w, y1, y1 + 3, txt=f"c {c:.2f}: " + label(k))
        elif pos == "right":
            sv.dim_v(k, y0 + s0 - c, y0 + s0 - c + w, x1, x1 + 3, side="right", txt=f"c {c:.2f}: " + label(k))
        else:
            sv.dim_v(k, y1 - s1 - c, y1 - s1 - c + w, x0, x0 - 3, side="left", txt=f"c {c:.2f}: " + label(k))
    xd = x0 + 20.0                       # 위 변 노치 사이, 글은 몸통 안 (노치 바닥 아래)
    if has("C_depth"):
        sv.line(fx(x0 + 16 + C.CS_FJ[2]), fy(y1 - G.TW), fx(xd) + 4, fy(y1 - G.TW), "#999", 0.6)
        sv.arrow_line(fx(xd), fy(y1 - G.TW), fx(xd), fy(y1), color("C_depth"))
        sv.text(fx(xd), fy(y1 - G.TW) + 15, "노치 깊이 " + label("C_depth"), 11, color("C_depth"), "middle", 700 if diff("C_depth")[0] is not None else 400)
    sv.dim_h("C_W", x0, x1, y0, y0 - 10, above=False)
    sv.dim_v("C_H", y0, y1, x1, x1 + (30 if has("C_e2") else 4), side="right")   # 오른 변 노치 글이 있으면 그 바깥
    # ---- D 핑거 혀 판
    dx, dy = OFF["D"]
    D0x, d0 = C.DX0 + dx, C.DY0 + dy
    d1 = d0 + 20.0
    s0, s1 = C.cells[0]
    sv.dim_h("D_tooth", D0x + s0, D0x + s1, d1 + G.TW, d1 + G.TW + 3, txt="톱니 " + label("D_tooth"))
    sv.dim_h("D_W", D0x, D0x + C.CW, d1, d1 + G.TW + 10)
    sv.dim_v("D_H", d0, d1, D0x + C.CW, D0x + C.CW + 3, side="right")
    sv.dim_v("D_Htot", d0 - G.TONGUE, d1 + G.TW, D0x + C.CW, D0x + C.CW + 3 + (12 if has("D_H") else 0), side="right")
    tl0, tl1 = D0x + (C.CW - G.TONGUE_L) / 2, D0x + (C.CW + G.TONGUE_L) / 2
    sv.dim_h("D_tongueL", tl0, tl1, d0 - G.TONGUE, d0 - G.TONGUE - 3, above=False, txt="혀 " + label("D_tongueL"))
    sv.dim_v("D_tongueH", d0 - G.TONGUE, d0, tl1, tl1 + 6, side="right", txt="혀 높이 " + label("D_tongueH"))
    # 조각 이름
    for n, x, y in (("A 슬롯판", A0x + 4, A0y + C.AH - 5), ("B 노치판", B0x + 4, B0y + 3), ("C 핑거 받는 판", x0 + 10, y0 + 20),
                    ("D 핑거 혀 판", D0x + 11, d0 + 9)):
        sv.text(fx(x), fy(y), n, 14, "#1565c0", "start", 700)


def draw_vent_detail(sv, X0, Y0):
    """통기구 반원 끝 + 끼운 3T 판 + 남은 0.75 (사용자 스케치: 검은 홈, 빨간 판, 보라 0.75). 1 mm = 40 px."""
    k = 40.0
    wm = MEAS.get("B_ventW", (None,))[0] or G.VENT_W
    tp = MEAS.get("thick", (None,))[0] or G.TW_REAL
    gap = MEAS.get("vent_fit", (None,))[0]
    r = wm / 2
    L = 7.0                                    # 보이는 홈 길이 (끝에서)
    cx = X0 + 40 + r * k                       # 반원 중심 x (홈 끝 = 왼쪽)
    cy = Y0 + 70 + r * k
    tip = cx - r * k
    sv.text(X0, Y0 + 20, "통기구 끝에 3T 판 끼움 (사용자 측정, 1 mm = 40 px)", 15, "#222", "start", 700)
    # 홈 (검정): 왼쪽 반원 + 오른쪽으로 L
    sv.o.append(f'<path d="M{cx:.1f},{cy - r * k:.1f} A{r * k:.1f},{r * k:.1f} 0 0 0 {cx:.1f},{cy + r * k:.1f} L{cx + (L - r) * k:.1f},{cy + r * k:.1f} '
                f'L{cx + (L - r) * k:.1f},{cy - r * k:.1f} Z" fill="#222"/>')
    # 설계 홈 2.7 (점선)
    rd = G.VENT_W / 2
    cxd = tip + rd * k
    sv.o.append(f'<path d="M{cx + (L - r) * k:.1f},{cy - rd * k:.1f} L{cxd:.1f},{cy - rd * k:.1f} A{rd * k:.1f},{rd * k:.1f} 0 0 0 {cxd:.1f},{cy + rd * k:.1f} '
                f'L{cx + (L - r) * k:.1f},{cy + rd * k:.1f}" fill="none" stroke="#bdbdbd" stroke-width="1.4" stroke-dasharray="5 3"/>')
    if gap is not None:
        pe = tip + gap * k                         # 판 끝
        # 판 (빨강): 홈과 폭이 같아 위아래 2px 줄여 검은 홈 가장자리가 보이게, 그림 오른쪽 끝까지 (홈·판 모두 계속됨)
        sv.o.append(f'<rect x="{pe:.1f}" y="{cy - tp / 2 * k + 2:.1f}" width="{(L - gap) * k:.1f}" height="{tp * k - 4:.1f}" fill="#e53935"/>')
        yy = cy - r * k - 26
        sv.line(tip, cy - r * k - 4, tip, yy - 6, "#999", 0.6)
        sv.line(pe, cy - tp / 2 * k - 4, pe, yy - 6, "#999", 0.6)
        sv.o.append(f'<line x1="{tip:.1f}" y1="{yy:.1f}" x2="{pe:.1f}" y2="{yy:.1f}" stroke="#7b1fa2" stroke-width="1.6" marker-start="url(#arp)" marker-end="url(#arp)"/>')
        sv.text((tip + pe) / 2, yy - 8, f"{gap:.2f}", 16, "#7b1fa2", "middle", 700)
    # 폭 치수
    xw = cx + (L - r) * k + 30
    sv.arrow_line(xw, cy - r * k, xw, cy + r * k, color("B_ventW"))
    sv.text(xw + 8, cy + 5, "홈 폭 " + label("B_ventW"), 12, color("B_ventW"), "start", 700)
    sv.text(xw + 8, cy + 24, f"판 두께 {label('thick')}", 12, color("thick"), "start", 700)
    yb = cy + r * k + 30
    notes = ["검정 = 깎인 홈 (실측 폭), 회색 점선 = 도면 홈 Ø2.7 끝, 빨강 = 끼운 3T 판, 보라 = 판 끝 ↔ 홈 맨 끝",
             f"이론: 판 폭 = 홈 지름이면 판 모서리가 반원 시작선에서 멈춰 {r:.2f} 남음 → 실측 {f2(gap)}: 모서리가 눌려 더 들어감 (사용자 \"모서리 살짝 눌림\")",
             "도면 홈 2.7로는 3T 판이 안 들어가야 함 → 들어간 것 자체가 홈이 넓게 깎였다는 증거"]
    for i, s in enumerate(notes):
        sv.text(X0, yb + 18 * i, s, 11.5, "#444")
    return yb + 18 * len(notes)


def summary():
    lines = []
    for g, keys in GROUPS:
        ds = [diff(k)[0] for k in keys if diff(k)[0] is not None]
        if ds:
            lines.append(f"{g}: 잰 {len(ds)}/{len(keys)}곳, 차이 " + (f"{fd(min(ds))} ~ {fd(max(ds))}" if max(ds) - min(ds) > 0.005 else fd(ds[0])) +
                         f" (평균 {fd(sum(ds) / len(ds))})")
    return lines


MEMO = [   # 해석 (2026-12-12, 1차 실측 기준. 값이 바뀌면 위 자동 요약을 보고 고침)
    "실제 절삭 지름 약 3.0 (공칭 Ø2.7): 공구가 한 번 지나간 통기구 폭이 3.00, 길이도 +0.30",
    "닫힌 포켓 홈 (A 슬롯) +0.40: 한쪽 +0.20씩 넓음. 공구 한 번 통과 홈 (통기구) +0.30",
    "판 두께 3.00 = 생성기 TW_REAL 3 가정 그대로",
    "바깥은 −0.08 ~ −0.43으로 고르지 않음 (A 세로만 0, 평균 약 −0.2), 구멍·홈은 +0.30 ~ +0.40 (슬롯은 +0.40으로 일정)",
    "A 가로(긴 변)만 −0.43 (138 → 137.57), 세로 0 (40.00): 원인 미정 (모따기 모서리 포함 여부·기계 축 차이 등). C 39.83 × 39.83 (−0.17), D 39.92 × 25.56 (−0.08 · −0.24)",
    "긴 변 138은 A·B 모두 −0.42~−0.43으로 같음 → 긴 방향(가로) 축 배율 약 −0.3% 가능성",
    "USB-C 구멍은 +0.30~+0.35로 슬롯(+0.40)보다 작음",
    "본 가공 규칙 (틈·공구 보정)은 바깥 윤곽을 잰 뒤 정함 (DEC-HW-19, build-manual §4.2.1)",
]


def write():
    sv = Svg()
    piece_paths(sv)
    draw_dims(sv)
    y = fy(YMIN) + 40
    y = draw_vent_detail(sv, M, y) + 30
    # 요약 표: 세 단
    order = ["thick"] + [f"A_s{i + 1}" for i in range(len(C.CS))] + [f"A_d{i + 1}" for i in range(len(C.CS))] + \
        ["A_slotL", "A_W", "A_H", "A_ins1", "A_ins2", "A_ins3"] + [f"B_n{i + 1}" for i in range(len(C.CS))] + \
        [f"B_m{i + 1}" for i in range(len(C.CS))] + ["B_notchD", "B_W", "B_H", "B_usbW", "B_usbH", "B_ventW", "B_ventL", "vent_fit"] + \
        [f"C_e{i + 1}" for i in range(len(C.CS_FJ))] + ["C_depth", "C_W", "C_H", "D_W", "D_H", "D_Htot", "D_tooth", "D_tongueL", "D_tongueH"]
    keys = [k for k in order + [k for k in DESIGN if k not in order] if has(k)]   # 실측한 곳만
    sv.text(M, y, "요약 표 (위치 · 설계 · 실측 · 차이, mm)", 15, "#222", "start", 700)
    y += 12
    ncol, rh = 3, 19
    per = -(-len(keys) // ncol)
    colw = (W - 2 * M) / ncol
    for ci in range(ncol):
        x = M + ci * colw
        sv.text(x, y + 16, "위치", 11, "#666", "start", 700)
        for t, dx in (("설계", 0.62), ("실측", 0.76), ("차이", 0.90)):
            sv.text(x + colw * dx, y + 16, t, 11, "#666", "end", 700)
        sv.line(x, y + 21, x + colw - 14, y + 21, "#bbb", 0.8)
        for ri, k in enumerate(keys[ci * per:(ci + 1) * per]):
            yy = y + 21 + rh * (ri + 1)
            m = MEAS.get(k, (None, "", ""))
            x_, _s = diff(k)
            c = color(k) if k != "vent_fit" else ("#7b1fa2" if m[0] is not None else COL[None])
            sv.text(x, yy, DESIGN[k][0] + (" (약)" if m[2].startswith("약") else ""), 11, "#333")
            sv.text(x + colw * 0.62, yy, f2(DESIGN[k][1]), 11, "#555", "end")
            sv.text(x + colw * 0.76, yy, f2(m[0]), 11, c, "end", 700 if m[0] is not None else 400)
            sv.text(x + colw * 0.90, yy, fd(x_), 11, c, "end", 700)
    y += 21 + rh * (per + 1) + 22
    sv.text(M, y, "요약 (CSV에서 자동 계산)", 15, "#222", "start", 700)
    for s in summary():
        y += 20
        sv.text(M + 10, y, "· " + s, 12, "#333")
    y += 32
    sv.text(M, y, "해석 메모 (2026-12-12 1차 실측 기준)", 15, "#222", "start", 700)
    for s in MEMO:
        y += 20
        sv.text(M + 10, y, "· " + s, 12, "#333")
    H = y + 30
    dates = sorted({v[1] for v in MEAS.values() if v[0] is not None and v[1]})
    n_m = sum(1 for k in DESIGN if MEAS.get(k, (None,))[0] is not None)
    head = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W:.0f}" height="{H:.0f}" viewBox="0 0 {W:.0f} {H:.0f}">', FONT,
            '<defs><marker id="ar" viewBox="0 0 10 10" refX="5" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">'
            '<path d="M0,1 L10,5 L0,9 z" fill="context-stroke"/></marker>'
            '<marker id="arp" viewBox="0 0 10 10" refX="5" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">'
            '<path d="M0,1 L10,5 L0,9 z" fill="#7b1fa2"/></marker></defs>',
            f'<rect width="{W:.0f}" height="{H:.0f}" fill="#fff"/>']
    t = Svg()
    t.text(M, 36, "끼움 시험 조각: 설계 ↔ 실측 비교 (가공용 아님)", 22, "#111", "start", 700)
    t.text(M, 62, f"도면 {DRAWING} (포맥스 {G.TW:g}T, {G.TOOL_NOTE}) · 측정 {', '.join(dates) or '—'} 사용자 버니어캘리퍼스, 업체 가공품 · "
                  f"잰 곳 {n_m}", 13, "#444")
    t.text(M, 84, "표기 \"설계 / 실측 (차이)\", 좁은 홈은 아래 세 줄 설 · 실 · 차. 실측한 곳만 표시 (CSV에 값을 넣으면 그 곳이 나타남). 조각 사이는 치수 자리로 벌림 (실제 배치는 fit-coupon.svg)", 12, "#555")
    lx = M
    for s, c in (("넓음 (+)", COL["+"]), ("좁음 (−)", COL["-"]), (f"같음 (±{SAME_TOL:g})", COL["0"])):
        t.o.append(f'<rect x="{lx:.0f}" y="96" width="14" height="10" fill="{c}"/>')
        t.text(lx + 20, 106, s, 12, c, "start", 700)
        lx += 120
    t.text(lx + 20, 106, f"데이터 {os.path.relpath(CSV_PATH, os.path.dirname(HERE)).replace(os.sep, '/')} · 생성기 docs/gen_fit_coupon_measured.py", 12, "#777")
    path = G.out_path("fit-coupon-measured.svg")
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(head + t.o + sv.o + ["</svg>"]))
    return path


def preview(svg_path):
    try:
        import resvg_py
    except ImportError:
        return False, "미리보기 PNG 건너뜀: resvg_py 없음 (uv run --with resvg-py python docs/gen_fit_coupon_measured.py)"
    svg = open(svg_path, encoding="utf-8").read()
    png = os.path.splitext(svg_path)[0] + "-preview.png"
    font_dirs = [d for d in (r"C:\Windows\Fonts", "/usr/share/fonts", "/System/Library/Fonts") if os.path.isdir(d)]
    with open(png, "wb") as fh:
        fh.write(bytes(resvg_py.svg_to_bytes(svg_string=svg, font_dirs=font_dirs)))
    return True, f"미리보기 {os.path.basename(png)}"


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    p = write()
    print("wrote", p)
    for s in summary():
        print("  " + s)
    ok, msg = preview(p)
    print(("ok: " if ok else "알림: ") + msg)
