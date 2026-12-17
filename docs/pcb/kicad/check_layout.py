"""PCB 배치 간섭 검사 (배선 전). 실행: "C:/Program Files/KiCad/10.0/bin/python.exe" -X utf8 docs/pcb/kicad/check_layout.py

DRC가 안 보는 것: 반대면으로 나온 구멍·납땜 끝, 볼트 머리·서포트, 화면·NodeMCU·SEN6x까지의 깊이. 기준 치수는 ../gen_concept.py (어림 포함)
"""
import math
import sys
from pathlib import Path

import pcbnew

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent)]
import gen_concept as g  # noqa: E402

OX, OY, T = 50.0, 140.0, pcbnew.ToMM
bad, n = [], 0


def ok(c, m):
    global n
    n += 1
    if not c:
        bad.append(m)


def bb(q):      # 앞에서 본 좌표 (x0, y0, x1, y1), Y 위
    return T(q.GetLeft()) - OX, OY - T(q.GetBottom()), T(q.GetRight()) - OX, OY - T(q.GetTop())


def gap(a, b):  # 상자 사이 거리 (겹치면 음수)
    dx, dy = max(a[0] - b[2], b[0] - a[2]), max(a[1] - b[3], b[1] - a[3])
    return max(dx, dy) if dx < 0 or dy < 0 else math.hypot(dx, dy)


def cgap(c, r, a):      # 원 ↔ 상자
    return math.hypot(max(a[0] - c[0], c[0] - a[2], 0), max(a[1] - c[1], c[1] - a[3], 0)) - r


b = pcbnew.LoadBoard(str(HERE / "aqmon-pcb.kicad_pcb"))
P = {}
for f in b.GetFootprints():
    r = f.GetReference()
    if r.startswith("H"):
        continue
    side = "F" if f.GetLayer() == pcbnew.F_Cu else "B"
    cy = [bb(i.GetBoundingBox()) for i in f.GraphicalItems() if i.GetLayer() == (pcbnew.F_CrtYd if side == "F" else pcbnew.B_CrtYd)]
    if r not in ("U1", "J13"):      # 소켓 두 줄짜리는 줄마다
        cy = [(min(q[0] for q in cy), min(q[1] for q in cy), max(q[2] for q in cy), max(q[3] for q in cy))]
    P[r] = (side, cy, [bb(p.GetBoundingBox()) for p in f.Pads() if p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH])
W = 1e9
# 1. 구멍·납땜 끝 ↔ 반대면 부품
for r, (s, _, th) in P.items():
    for q, (s2, cy, _) in P.items():
        if s2 != s and not q.startswith("TP"):
            for a in th:
                for c in cy:
                    d = gap(a, c)
                    W = min(W, d)
                    ok(d >= 0, f"{r} 구멍 ↔ 반대면 {q}: {d:.2f}")
print(f"구멍 ↔ 반대면 부품: 가장 가까운 틈 {W:.2f}")
# 2. 볼트 머리 (앞), 서포트 (뒤) ↔ 같은 면 부품, 반대면에서 나온 납땜 끝
W = 1e9
SP = [(x, y, g.HEAD_D) for x, y in g.BOLTS_BO + g.BOLTS_SCD + g.BOLTS_SEN] + [(x, y, 4.0) for x, y in g.BOLTS_ZE08]
for face, pts in (("F", g.HEADS), ("B", SP)):
    for x, y, d in pts:
        for r, (s, cy, th) in P.items():
            for a in (cy if s == face else []) + th:
                q = cgap((x, y), d / 2, a)
                W = min(W, q)
                ok(q >= -0.001, f"{'볼트 머리' if face == 'F' else '서포트'} ({x:.1f}, {y:.1f}) Ø{d} ↔ {r}: {q:.2f}")
print(f"볼트 머리·서포트 ↔ 부품: 가장 가까운 틈 {W:.2f}")
# 3. 깊이: 앞면 부품 높이 ↔ 화면, NodeMCU 밑
H = {"C2": g.BIG_D + 0.5, **{f"C{k}": g.CAP_H for k in (9, 10, 11)}, "C1": 10.5, **{f"U{k}": g.MODL_H for k in (2, 3, 4)},     # C1: SMD 전해 높이 (가정)
     **{r: g.R_TALL for r in P if r[0] == "R" and P[r][2]}, **{f"J{k}": g.TP_H for k in (1, 2, 3, 4)}}
scr = (g.TFT_R - g.TFT_PCB_W, g.TFT_TOP - 77, g.TFT_R, g.TFT_TOP)
sd = (g.TFT_SD[1], g.TFT_SD[2], g.TFT_SD[1] + g.TFT_SD[3], g.TFT_SD[2] + g.TFT_SD[4])
mcu = (g.MOD_XY[0], g.MOD_XY[1], g.MOD_XY[0] + g.MOD_W, g.MOD_XY[1] + g.MOD_H)
w1 = w2 = 1e9
for r, (s, cy, _) in P.items():
    if s == "F" and r not in ("U1", "J5", "J6"):
        h, c = H.get(r, 2.0), cy[0]
        if r in ("U2", "U3", "U4"):      # 모듈이 차지하는 자리 (구멍 줄에서 아래 6.7, 위 1.3)
            x = g.LDO_X[int(r[1]) - 2]
            c = (x - g.MODL_W / 2, g.LDO_PIN_Y - 6.7, x + g.MODL_W / 2, g.LDO_PIN_Y + 1.3)
            for q in ("C9", "C10", "C11", "U1"):
                for a in P[q][1]:
                    ok(gap(c, a) >= -0.001, f"모듈 {r} ↔ {q}: {gap(c, a):.2f}")
        if gap(c, mcu) < 0:
            w2 = min(w2, g.MCU_SOCKET + g.HDR_PLASTIC - h)
            ok(h + 0.5 <= g.MCU_SOCKET + g.HDR_PLASTIC, f"{r} 높이 {h} ↔ NodeMCU 밑면")
        elif gap(c, scr) < 0:
            d = g.PCB_FRONT - h - (g.TFT_BACK if gap(c, sd) < 0 else g.TFT_PCB_BACK)
            w1 = min(w1, d)
            ok(d >= 1, f"{r} 높이 {h} ↔ 화면: {d:.2f}")
print(f"앞면 부품 ↔ 화면 {w1:.2f}, ↔ NodeMCU 밑면 {w2:.2f}")
# 4. SEN6x 밑 (틈 3.2): 납작한 패드·0805 (높이 0.6)와 1.5 이하로 자른 리드만. 커넥터·칩 없음
sen = (g.SEN_AREA[0], g.SEN_AREA[1], g.SEN_AREA[0] + g.SEN_AREA[2], g.SEN_AREA[1] + g.SEN_AREA[3])
for r, (s, cy, _) in P.items():
    if s == "B":
        for c in cy:
            if gap(c, sen) < 0:
                ok(r.startswith(("TP", "JP")) or r in ("R28", "R29", "R30", "R31"), f"{r}: SEN6x 몸체 밑")      # 0805는 높이 0.6
print(f"SEN6x 밑: 리드 끝 {g.R_TAIL} 뒤 남는 틈 {g.SEN68_GAP - g.R_TAIL:.1f}")
# 5. 화면 4핀 받침 소켓이 ±0.4 움직여도
for r, (s, cy, th) in P.items():
    if r != "J6":
        for a in (cy if s == "F" else []) + th:
            ok(gap(a, P["J6"][1][0]) >= 0, f"J6 소켓 ↔ {r}")
print(f"검사 {n}건, 걸림 {len(bad)}")
print("\n".join("  ✗ " + m for m in bad))
sys.exit(bool(bad))
