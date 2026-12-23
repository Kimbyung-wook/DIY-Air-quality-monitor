"""가공 보정 표시 도면 (검토용, 업체에 안 보냄) — 2026-12-13 사용자:
"도그본이나 0.75mm를 더 깎은 부분을 별도로 도면에 표시해줄 수 있어? 그래서 외주 나갈 도면과 별도 가공공차를 처리한 부분을 표기한 도면을 보고 싶고".

- 원판 배치 (gen_fold_case_draft.SHEET, 같은 자리·같은 축척 1:1)에 자를 선 (검정) + 공구 Ø{TOOL_REAL} 모의 실제 모양 (회색 가는 선)을 겹치고
  보정 종류별 색: 도그본 (빨강), 판 끝 SEAT_OVER (주황), 포켓 +0.3 보정 (파랑, 한쪽 −0.15), 공구 한 번 홈 2.7 (보라), 보정 없음 (회색)
- 범례 + 규칙 표 + 조각별 개수 + 작은 자리 확대 6칸 (끼우는 판은 초록 점선)
- 출력: draft/<G.VERSION>/case-sheet-compensation.svg + -preview.png. 업체용 DXF·미리보기는 그대로 (gen_fold_case_draft.py가 만듦)
실행: python -X utf8 gen_case_compensation.py  (gen_fold_case_draft를 불러 약 30초)
"""
import contextlib
import io
import math
import os

with contextlib.redirect_stdout(io.StringIO()):
    import gen_fold_case_draft as G

from shapely.geometry import LineString, MultiLineString, Point, Polygon, box
from shapely.ops import unary_union

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "draft", G.VERSION, "case-sheet-compensation")   # v2 = 주문본 동결 (2026-12-14)
RD, RR = G.TOOL_D / 2, G.TOOL_REAL / 2
COL = {"db": "#d32f2f", "seat": "#ef6c00", "pocket": "#1565c0", "pass": "#7b1fa2", "none": "#757575",
       "cut": "#000000", "real": "#9e9e9e", "mate": "#2e7d32"}
FILL = {"seat": "#ffb74d", "pocket": "#90caf9", "pass": "#ce93d8", "none": "#e0e0e0"}
SEAT_D = G.SEAT_OVER - G.PASS_GROW / 2          # 공구 한 번 홈 자를 선이 판 끝 너머로 나간 길이 (0.6 → 실제 0.75)
EPS = 1e-6


# ---------------------------------------------------------------- 그림 기본 (SVG + matplotlib 같이)
class Canvas:
    def __init__(self, W, H):
        self.W, self.H, self.items = W, H, []

    def poly(self, pts, stroke="#000", sw=0.2, fill="none", closed=True, dash=None, op=1.0):
        if len(pts) >= 2:
            self.items.append(("poly", [tuple(p) for p in pts], stroke, sw, fill, closed, dash, op))

    def circle(self, x, y, r, stroke="#000", sw=0.2, fill="none", op=1.0):
        self.items.append(("circle", x, y, r, stroke, sw, fill, op))

    def text(self, x, y, s, size=3.0, fill="#222", anchor="start", weight=400):
        self.items.append(("text", x, y, str(s), size, fill, anchor, weight))

    def svg(self, path):
        f = lambda v: f"{v:.3f}"
        o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{f(self.W)}mm" height="{f(self.H)}mm" viewBox="0 0 {f(self.W)} {f(self.H)}">',
             '<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}</style>',
             f'<rect x="0" y="0" width="{f(self.W)}" height="{f(self.H)}" fill="#ffffff"/>']
        for it in self.items:
            if it[0] == "poly":
                _, pts, st, sw, fi, cl, da, op = it
                tag = "polygon" if cl else "polyline"
                d = f' stroke-dasharray="{da}"' if da else ""
                o.append(f'<{tag} points="{" ".join(f"{f(x)},{f(y)}" for x, y in pts)}" fill="{fi}" stroke="{st}" '
                         f'stroke-width="{f(sw)}" stroke-linejoin="round" opacity="{op:g}"{d}/>')
            elif it[0] == "circle":
                _, x, y, r, st, sw, fi, op = it
                o.append(f'<circle cx="{f(x)}" cy="{f(y)}" r="{f(r)}" fill="{fi}" stroke="{st}" stroke-width="{f(sw)}" opacity="{op:g}"/>')
            else:
                _, x, y, s, sz, fi, an, w = it
                s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
                an = {"start": "start", "middle": "middle", "end": "end"}[an]
                o.append(f'<text x="{f(x)}" y="{f(y)}" font-size="{f(sz)}" font-weight="{w}" fill="{fi}" text-anchor="{an}">{s}</text>')
        o.append("</svg>")
        with open(path, "w", encoding="utf-8", newline="\n") as fh:
            fh.write("\n".join(o) + "\n")

    def png(self, path, px=3000):
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        from matplotlib.patches import Circle as MCircle
        from matplotlib.patches import Polygon as MPoly
        import logging
        logging.getLogger("matplotlib.font_manager").setLevel(logging.ERROR)
        plt.rcParams["font.family"] = ["Malgun Gothic", "DejaVu Sans"]
        win, hin = self.W / 25.4, self.H / 25.4
        fig = plt.figure(figsize=(win, hin), dpi=px / win)
        ax = fig.add_axes([0, 0, 1, 1])
        ax.set_xlim(0, self.W)
        ax.set_ylim(self.H, 0)
        ax.axis("off")
        pt = 72 / 25.4
        for it in self.items:
            if it[0] == "poly":
                _, pts, st, sw, fi, cl, da, op = it
                ls = (0, [float(v) * 1.0 for v in da.split()]) if da else "solid"
                ax.add_patch(MPoly(pts, closed=cl, facecolor=("none" if fi == "none" else fi), edgecolor=st, lw=sw * pt,
                                   linestyle=ls, alpha=op, joinstyle="round"))
            elif it[0] == "circle":
                _, x, y, r, st, sw, fi, op = it
                ax.add_patch(MCircle((x, y), r, facecolor=("none" if fi == "none" else fi), edgecolor=st, lw=sw * pt, alpha=op))
            else:
                _, x, y, s, sz, fi, an, w = it
                ax.text(x, y, s, fontsize=sz * pt, color=fi, ha={"start": "left", "middle": "center", "end": "right"}[an],
                        va="baseline", fontweight=("bold" if w >= 700 else "normal"))
        fig.savefig(path, dpi=px / win, facecolor="white")
        plt.close(fig)


# ---------------------------------------------------------------- 조각 (판 자체 좌표) · 배치 변환
LOCAL = {n: (o, h) for n, o, h, _w in G.sheet_pieces()}
LOCAL.update({n: (o, h) for n, o, h, _w in G.doubler_pieces()})
LOCAL.update({n: (o, h) for n, o, h, _w in G.jig_pieces()})   # 테이프 힌지 지그 (2026-12-13)


def find_tf(entry):
    """배치된 조각 → 판 자체 좌표에서 시트로 가는 변환 (_place의 세 가지 중 맞는 것)."""
    n, outP, _h, bb = entry
    key = n if n in LOCAL else (n.rsplit(" ", 1)[0] if n.rsplit(" ", 1)[0] in LOCAL else None)
    if key is None:
        return None, None
    o, h = LOCAL[key]
    fo = G.path_flat(o)
    a0, a1 = min(p[0] for p in fo), max(p[0] for p in fo)
    b0, b1 = min(p[1] for p in fo), max(p[1] for p in fo)
    x, y = bb[0], bb[1]
    tfs = [lambda a, b: (x + b1 - b, y + a1 - a), lambda a, b: (x + b - b0, y + a - a0), lambda a, b: (x + a - a0, y + b1 - b)]
    tgt = outP[0][:2]
    best = min(tfs, key=lambda t: math.hypot(t(*o[0][:2])[0] - tgt[0], t(*o[0][:2])[1] - tgt[1]))
    return key, best


def flat(path):
    return G.path_flat(path, 6.0)


def hole_poly(h):
    return Point(h[1], h[2]).buffer(h[3], 32) if h[0] == "c" else Polygon(flat(h[1]))


def simulate(o, holes):
    """공구 Ø TOOL_REAL 모의 실제 모양 (판 자체 좌표): 바깥선은 공구 중심이 자를 선 바깥 RD, 구멍은 안쪽 RD → 실제 반지름 RR로 깎임."""
    mat = Polygon(flat(o)).buffer(RD, 24).buffer(-RR, 24)
    cuts = []
    for h in holes:
        P = hole_poly(h)
        c = P.buffer(-(RD - 1e-3), 24, join_style=2)
        cuts.append(c.buffer(RR - 1e-3 + 1e-3, 24) if not c.is_empty else P.centroid.buffer(RR, 32))
    return mat.difference(unary_union(cuts)) if cuts else mat


def dogbones(path):
    """path의 호 중 도그본 (반지름 DOGBONE_R) 중심 목록."""
    out = set()
    for x, y, a in path:
        if a is not None and abs(math.hypot(x - a[0], y - a[1]) - G.DOGBONE_R) < 1e-3:
            out.add((round(a[0], 4), round(a[1], 4)))
    return sorted(out)


def rect(x0, y0, x1, y1):
    return [(min(x0, x1), min(y0, y1)), (max(x0, x1), min(y0, y1)), (max(x0, x1), max(y0, y1)), (min(x0, x1), max(y0, y1))]


# ---------------------------------------------------------------- 보정 표시 (판 자체 좌표): (종류, 꼭짓점, 설명)
def marks(name):
    M = []
    IH, TW, c = G.IH, G.TW, G.FIT_LEN
    o, holes = LOCAL[name]
    vents = {tuple(round(v, 3) for v in (vx - G.VENT_W / 2, za)) for za, zb in G.VENT_ZS for vx in G.VENT_X}
    for h in holes:
        if h[0] == "c":
            d = 2 * h[3]
            what = ("Ø2 시험 구멍 (한 번 찍음)" if d < G.TOOL_D else f"인서트 Ø{d:g} (실제 약 {d + G.POCKET_GROW:.1f}, 열 압입 시험 A)"
                    if abs(d - G.INS_HOLE) < EPS else f"구멍 Ø{d:g} (끼움 없음, +{G.POCKET_GROW:g} 그대로)")
            M.append(("none", [(h[1] + h[3] * math.cos(t / 12 * math.pi), h[2] + h[3] * math.sin(t / 12 * math.pi)) for t in range(24)], what))
            continue
        fp = flat(h[1])
        xs, ys = [p[0] for p in fp], [p[1] for p in fp]
        x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
        w, l = x1 - x0, y1 - y0
        if name in ("바닥", "뚜껑") and (round(x0, 3), round(y0, 3)) in vents:
            M.append(("none", rect(x0, y0, x1, y1), "통기구 (규칙 5, 보정 없음)"))
        elif name == "옆벽 왼 (USB)" and min(w, l) > G.TOOL_D + EPS:
            M.append(("none", rect(x0, y0, x1, y1), f"USB-C (+{G.USB_CUT_ADD:g}로 실제 크기 유지)"))
        elif name == "앞벽":
            M.append(("pocket", rect(x0, y0, x1, y1), f"TFT 창 (한쪽 −{c:g}, 모서리는 칼로 직각)"))
        elif abs(min(w, l) - G.TOOL_D) < 1e-3:   # 공구 한 번 홈 = 판 끝 SEAT_OVER (바닥·뚜껑 슬롯, 옆벽 바닥 탭 구멍, 판1 격벽 슬롯)
            M.append(("pass", rect(x0, y0, x1, y1), "공구 한 번 홈 (규칙 1)"))
            if w > l:
                M += [("seat", rect(x0, y0, x0 + SEAT_D, y1), ""), ("seat", rect(x1 - SEAT_D, y0, x1, y1), "")]
            else:
                M += [("seat", rect(x0, y0, x1, y0 + SEAT_D), ""), ("seat", rect(x0, y1 - SEAT_D, x1, y1), "")]
        elif min(w, l) > G.TOOL_D + EPS and name in ("바닥", "뚜껑"):
            M.append(("pocket", rect(x0, y0, x1, y1), "두 장 슬롯 (폭·길이 −0.3, 도그본)"))
        else:
            M.append(("none", rect(x0, y0, x1, y1), "구멍 (끼움 없음)"))
    if name.startswith("옆벽"):
        sx = -1 if name == "옆벽 오른" else 1
        for n_, z0, z1 in G.SLOTS:
            a, b = G.cut_span(z0, z1)
            k = G.EAR_OF[n_] + G.seat_ext(b - a)
            if G.seat_db(b - a):
                M.append(("pocket", rect(sx * a, IH - k, sx * b, IH), f"{n_} 노치 (폭 −0.3, 바닥 도그본)"))
            else:
                M.append(("pass", rect(sx * a, IH - k, sx * b, IH), f"{n_} 노치 (공구 한 번)"))
                M.append(("seat", rect(sx * a, IH - k, sx * b, IH - G.EAR_OF[n_]), ""))
    if name == "앞벽":
        for y0, y1 in G.FJ_SIDE_FRONT:
            M += [("pocket", rect(G.IW, y0 + c, G.IW + TW, y1 - c), ""), ("pocket", rect(-TW, y0 + c, 0.0, y1 - c), "")]
        for x0, x1 in G.FJ_FLOOR_FRONT:
            M.append(("pocket", rect(x0 + c, -TW, x1 - c, 0.0), ""))
    if name == "뚜껑":
        for x0, x1 in G.FJ_FRONT_LID:
            M.append(("pocket", rect(x0 + c, -TW, x1 - c, 0.0), ""))
        for z0, z1 in G.FJ_SIDE_LID:
            M += [("pocket", rect(G.IW, z0 + c, G.IW + TW, z1 - c), ""), ("pocket", rect(-TW, z0 + c, 0.0, z1 - c), "")]
    if name == "TFT 지지판":
        p = G.PIN_SLOT
        M.append(("none", rect(p[0], p[2], p[1], p[3]), "핀헤더 홈 (끼움 없음)"))
    return M


# ---------------------------------------------------------------- 큰 그림 (원판)
M0, TOP = 10.0, 24.0
DX = 232.0                       # 오른쪽 글 열
DET_Y, DET_W, DET_N = 342.0, 66.0, 6
W, H = 430.0, DET_Y + DET_W + 34
cv = Canvas(W, H)
S = lambda p: (M0 + p[0], TOP + p[1])
cv.text(M0, 9, f"가공 보정 표시 도면 (검토용, 업체에 보내지 않음) — 원판 {G.SHEET_W:g} × {G.SHEET_H:g} 배치 그대로 1:1 · {G.VERSION}", 5.0, weight=700)
cv.text(M0, 16, "검정 = 자를 선 (업체 DXF와 같음), 회색 가는 선 = 공구 Ø3 모의 실제 모양. 색 = 보정 종류 (범례). 확대 6칸 = 아래, 초록 점선 = 끼우는 판", 3.2, "#555")
cv.poly([S(p) for p in rect(0, 0, G.SHEET_W, G.SHEET_H)], "#bdbdbd", 0.3)

COUNT = {}
SIMS = {}
for entry in G.SHEET:
    n, outP, holesP, bb = entry
    key, tf = find_tf(entry)
    cnt = COUNT.setdefault(n, {"db": 0, "seat": 0, "pocket": 0, "pass": 0, "none": 0})
    if key is not None:
        o, h = LOCAL[key]
        sim = simulate(o, h)
        SIMS[key] = sim
        geoms = [sim] if sim.geom_type == "Polygon" else list(sim.geoms)
        for g in geoms:
            for ring in [g.exterior] + list(g.interiors):
                cv.poly([S(tf(*p)) for p in ring.coords], COL["real"], 0.12, closed=False)
        for kind, pts, _t in marks(key):
            cnt[kind] += 1
            cv.poly([S(tf(*p)) for p in pts], COL[kind], 0.15, FILL[kind], op=0.75)
    for path in [outP] + [g[1] for g in holesP if g[0] == "p"]:
        cv.poly([S(p) for p in flat(path)], COL["cut"], 0.22)
        for cx, cy in dogbones(path):
            cnt["db"] += 1
            cv.circle(*S((cx, cy)), G.DOGBONE_R, COL["db"], 0.18)
            cv.circle(*S((cx, cy)), 0.35, "none", 0, COL["db"])
    for g in holesP:
        if g[0] == "c":
            cv.circle(*S((g[1], g[2])), g[3], COL["cut"], 0.22)
    lab = n.replace("보강판 ", "").replace("옆벽 왼 (USB)", "옆벽 왼")
    cx, cy = (bb[0] + bb[2]) / 2, (bb[1] + bb[3]) / 2
    cv.text(*S((cx, cy)), lab, 1.4 if n.startswith(("보강판", "받침", "격벽")) else 3.2, "#c62828", "middle", 700)

# ---------------------------------------------------------------- 범례 · 규칙 표 · 개수
y = TOP + 2
cv.text(DX, y, "범례", 4.2, weight=700)
leg = [("cut", None, "자를 선 (업체 DXF CUT 레이어 그대로)"), ("real", None, f"공구 Ø{G.TOOL_REAL:g} 모의 실제 모양 (바깥선 −{G.OUT_SHRINK:g}, 구멍 +{G.POCKET_GROW / 2:g})"),
       ("db", "db", f"도그본 R {G.DOGBONE_R:g} (도면, 실제 공구 R {RR:g}) — 원이 끼움 안쪽 모서리 점을 지남"),
       ("seat", "seat", f"판 끝 더 깎음 SEAT_OVER {G.SEAT_OVER:g} (자를 선 {SEAT_D:g}) — 공구 한 번 홈의 판 끝 자리"),
       ("pocket", "pocket", f"포켓 보정: 원하는 실제보다 한쪽 −{G.POCKET_GROW / 2:g} 작게 그림 (실제 +{G.POCKET_GROW:g})"),
       ("pass", "pass", f"공구 한 번 홈 {G.TOOL_D:g} (실제 {G.TOOL_REAL:g} = 판 두께, 틈 0)"),
       ("none", "none", "보정 없음 (통기구·USB-C·인서트·Ø2 시험 구멍·핀헤더 홈 등)"),
       ("mate", None, "끼우는 판 (확대 칸만, 초록 점선)")]
for i, (k, f_, t) in enumerate(leg):
    yy = y + 6 + i * 5.2
    if k == "db":
        cv.circle(DX + 3, yy - 1.1, 1.35, COL["db"], 0.25)
        cv.circle(DX + 3, yy - 1.1, 0.35, "none", 0, COL["db"])
    elif f_:
        cv.poly(rect(DX, yy - 2.6, DX + 6, yy + 0.4), COL[k], 0.2, FILL[k], op=0.75)
    else:
        cv.poly([(DX, yy - 1.1), (DX + 6, yy - 1.1)], COL[k], 0.35 if k != "real" else 0.2, closed=False, dash="1.2 0.8" if k == "mate" else None)
    cv.text(DX + 8, yy, t, 2.8)

y += 6 + len(leg) * 5.2 + 6
cv.text(DX, y, "보정 규칙 (DEC-HW-21, 시험 조각 실측)", 4.2, weight=700)
rules = [
    ("1", "판 한 장 홈·노치", f"자를 선 {G.TOOL_D:g} = 공구 한 번 → 실제 {G.TOOL_REAL:g}", "시험 조각 A·B 2026-12-12: 실제 절삭 약 Ø3.0, 판 3.00"),
    ("2", "넓은 구멍·홈 (폭 > 공구)", f"실제 = 자를 선 + {G.POCKET_GROW:g} (폭·길이)", "2026-12-13 헐겁게 잼 6.6 → 6.9, 슬롯 20.2 → 20.50 (이전 +0.40)"),
    ("3", "판 끝 자리: 한 장 홈", f"SEAT_OVER {G.SEAT_OVER:g} 더 깎음 (모서리 약 0.2 눌림)", "2026-12-12 사용자 (격벽 탭 0.18 허용 12-13)"),
    ("3'", "판 끝 자리: 두 장 6.0", f"도그본 R {G.DOGBONE_R:g} 대각선, 길이 규칙 4", "2026-12-13 사용자, 빈틈 7.26 → 4.39 mm²"),
    ("4", "받는 노치·창 길이", f"한쪽 −{G.FIT_LEN:g} (노치 깊이 보정 0)", "시험 조각 B 노치 깊이 10 → 10.02"),
    ("5", "통기구", "보정 없음 (실제 +0.3 그대로)", "끼움 없음"),
    ("6", "바깥선", f"보정 없음 (실제 한쪽 −{G.OUT_SHRINK:g}, 살 검사에만)", "시험 조각 평균 약 −0.1"),
    ("예외", "USB-C·인서트·Ø2", f"USB +{G.USB_CUT_ADD:g} · 인서트 Ø{G.INS_HOLE:g} · Ø2 한 번 찍음", "USB 실제 크기 유지, 인서트 시험 A, Ø2 = 공구 지름"),
]
cols = (0, 11, 47, 118)
for j, hd in enumerate(("규칙", "자리", "값", "근거")):
    cv.text(DX + cols[j], y + 6, hd, 2.8, "#37474f", weight=700)
for i, r in enumerate(rules):
    yy = y + 11 + i * 5.0
    for j, s in enumerate(r):
        cv.text(DX + cols[j], yy, s, 2.5 if j < 3 else 2.3, "#222" if j < 3 else "#555")
cv.poly([(DX, y + 7.5), (DX + 195, y + 7.5)], "#90a4ae", 0.2, closed=False)

y += 11 + len(rules) * 5.0 + 6
cv.text(DX, y, "조각별 개수 (원판 배치 기준)", 4.2, weight=700)
heads = ("조각", "도그본", "SEAT_OVER 끝", "포켓 보정", "공구 한 번 홈", "보정 없음")
cx_ = (0, 40, 62, 90, 115, 145)
for j, hd in enumerate(heads):
    cv.text(DX + cx_[j], y + 6, hd, 2.6, "#37474f", weight=700)
cv.poly([(DX, y + 7.5), (DX + 170, y + 7.5)], "#90a4ae", 0.2, closed=False)
groups = {}
for n, c_ in COUNT.items():
    _nn = lambda p_: sum(1 for q in COUNT if q.startswith(p_))
    g = next((f"{p_} ({_nn(p_)}장)" for p_ in ("보강판", "받침", "격벽") if n.startswith(p_)), n)
    acc = groups.setdefault(g, {k: 0 for k in c_})
    for k in c_:
        acc[k] += c_[k]
tot = {k: 0 for k in ("db", "seat", "pocket", "pass", "none")}
rows = list(groups.items())
for i, (g, c_) in enumerate(rows):
    yy = y + 11.5 + i * 4.2
    vals = (g, c_["db"], c_["seat"], c_["pocket"], c_["pass"], c_["none"])
    for j, v in enumerate(vals):
        cv.text(DX + cx_[j], yy, v if j == 0 or v else "·", 2.5, "#222" if j == 0 else COL[("db", "seat", "pocket", "pass", "none")[j - 1]])
    for k in tot:
        tot[k] += c_[k]
yy = y + 11.5 + len(rows) * 4.2 + 1
for j, v in enumerate(("합계", tot["db"], tot["seat"], tot["pocket"], tot["pass"], tot["none"])):
    cv.text(DX + cx_[j], yy, v, 2.6, "#000", weight=700)
cv.text(DX, yy + 6, "SEAT_OVER 끝 = 판 끝 한 곳마다 1 (슬롯 하나 = 2), 포켓 보정 = 구멍·슬롯·받는 노치 하나마다 1", 2.3, "#555")

# ---------------------------------------------------------------- 확대 6칸 (판 자체 좌표)
def slot_of(lst, nm):
    return next(s for s in lst if s[0] == nm)


def p1y(y):
    return G.PH - G.to_v(y)


pz = slot_of(G.FLOOR_SLOTS, "판1+판2")
p3 = slot_of(G.FLOOR_SLOTS, "판3")
sz = slot_of(G.SLOTS, "판1+판2")
s3 = slot_of(G.SLOTS, "판3")
tb = next((d for d in G.DOGBONES if d[0] == "TFT 지지판"), None)
wt = G.WALL_TABS[0]
DET = [
    ("① 바닥 판1+2 슬롯 끝 (두 장, 도그본)", "바닥", (G.TOP_TX[0] + 1.0, (pz[1] + pz[2]) / 2), 5.0,
     rect(G.TOP_TX[0], pz[1], G.TOP_TX[1], pz[2]), f"탭 끝 = 실제 슬롯 끝 (자를 선 −{G.FIT_LEN:g}), 혹 약 0.4"),
    ("② 바닥 판3 슬롯 끝 (한 장, SEAT_OVER)", "바닥", (G.TOP_TX[0] + 0.5, (p3[1] + p3[2]) / 2), 4.0,
     rect(G.TOP_TX[0], p3[1], G.TOP_TX[1], p3[2]), f"반원 끝이 탭 끝보다 {G.SEAT_OVER:g} 더, 모서리 약 0.2 눌림"),
    ("③ 옆벽 판1+2 노치 바닥 (도그본)", "옆벽 왼 (USB)", ((sz[1] + sz[2]) / 2, G.IH - G.EAR_H_P12 + 1.0), 5.0,
     rect(sz[1], G.IH - G.EAR_H_P12, sz[2], G.IH + 5), f"깊이 = 걸림 탭 {G.EAR_H_P12:g} (보정 0)"),
    ("④ 옆벽 판3 노치 바닥 (SEAT_OVER)", "옆벽 왼 (USB)", ((s3[1] + s3[2]) / 2, G.IH - G.EAR_H), 4.0,
     rect(s3[1], G.IH - G.EAR_H, s3[2], G.IH + 5), f"노치 {G.EAR_CUT:g} = 걸림 탭 {G.EAR_H:g} + {G.SEAT_OVER:g}"),
    ("⑤ 판1 격벽 슬롯 끝 (한 장, SEAT_OVER)", "판1", ((G.WALL_SLOT_X[0] + G.WALL_SLOT_X[1]) / 2, p1y(wt[0]) + 0.5), 4.0,
     rect(G.WALL_R[0], p1y(wt[0]), G.WALL_R[1], p1y(wt[1])), "격벽 탭 모서리 약 0.18 눌림 (허용)"),
    ("⑥ TFT 지지판 탭 뿌리 (도그본)", "TFT 지지판", (tb[1], tb[2]) if tb else (0, 0), 4.0, None, "옆벽·바닥 판 모서리가 끝까지 들어감"),
]
cv.text(M0, DET_Y - 6, "확대 (판 자체 좌표, 칸마다 축척 다름 · 회색 칠 = 공구 Ø3 모의 실제 재료)", 4.2, weight=700)
for i, (title, nm, (cx, cy), half, mate, note) in enumerate(DET):
    ox, oy = M0 + i * (DET_W + 2.5), DET_Y
    k = DET_W / (2 * half)
    T_ = lambda p, cx=cx, cy=cy, ox=ox, oy=oy, k=k: (ox + (p[0] - cx + half) * k, oy + (cy + half - p[1]) * k)   # 위 = +y
    win = box(cx - half, cy - half, cx + half, cy + half)
    cv.poly(rect(ox, oy, ox + DET_W, oy + DET_W), "#90a4ae", 0.25)
    sim = SIMS.get(nm)
    if sim is not None:
        part = sim.intersection(win)
        for g in ([part] if part.geom_type == "Polygon" else [q for q in getattr(part, "geoms", []) if q.geom_type == "Polygon"]):
            cv.poly([T_(p) for p in g.exterior.coords], "#9e9e9e", 0.2, "#eeeeee")
            for r_ in g.interiors:
                cv.poly([T_(p) for p in r_.coords], "#9e9e9e", 0.2, "#ffffff")
    for kind, pts, _t in marks(nm):
        q = Polygon(pts).intersection(win)
        if not q.is_empty and q.geom_type == "Polygon":
            cv.poly([T_(p) for p in q.exterior.coords], COL[kind], 0.2, FILL[kind], op=0.55)
    o, holes = LOCAL[nm]
    for path in [o] + [h[1] for h in holes if h[0] == "p"]:
        ln = LineString(flat(path) + [flat(path)[0]]).intersection(win)
        for seg in ([ln] if ln.geom_type == "LineString" else [s for s in getattr(ln, "geoms", []) if s.geom_type == "LineString"]):
            cv.poly([T_(p) for p in seg.coords], COL["cut"], 0.35, closed=False)
        for dx_, dy_ in dogbones(path):
            if win.buffer(1.5).contains(Point(dx_, dy_)):
                cv.circle(*T_((dx_, dy_)), RD * k, COL["db"], 0.25)
                cv.circle(*T_((dx_, dy_)), RR * k, COL["db"], 0.15, op=0.5)
                cv.circle(*T_((dx_, dy_)), 0.6, "none", 0, COL["db"])
    if mate:
        q = Polygon(mate).intersection(win)
        if not q.is_empty:
            cv.poly([T_(p) for p in q.exterior.coords], COL["mate"], 0.4, dash="1.5 1")
    sb = 1.0 * k   # 1 mm 막대
    cv.poly([(ox + 3, oy + DET_W - 3), (ox + 3 + sb, oy + DET_W - 3)], "#000", 0.5, closed=False)
    cv.text(ox + 3, oy + DET_W - 4.5, "1 mm", 2.3)
    cv.text(ox, oy + DET_W + 5, title, 2.8, weight=700)
    cv.text(ox, oy + DET_W + 9.5, note, 2.4, "#555")
cv.text(M0, H - 4, "도그본: 진한 원 = 도면 R 1.35 (자를 선), 옅은 원 = 실제 공구 R 1.5. SEAT_OVER 주황 띠는 자를 선 0.6 (실제 0.75). "
        "판1+2 (두 장) 자리만 도그본, 공구 한 번 홈은 도그본 원이 겹쳐 끝 벽을 더 파므로 SEAT_OVER (규칙 3 나눔 2026-12-13)", 2.6, "#555")

cv.svg(OUT + ".svg")
print("wrote", OUT + ".svg")
try:
    cv.png(OUT + "-preview.png")
    print("wrote", OUT + "-preview.png")
except ImportError as e:
    print("미리보기 PNG 건너뜀:", e.name, "없음")
print("개수 합계:", tot)
