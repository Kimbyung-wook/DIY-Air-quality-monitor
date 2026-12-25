"""PCB판 시험 배치 (배선 전). ⚠ 시험용, 주문 금지 (치수 실측 전).

실행 (KiCad의 파이썬): "C:/Program Files/KiCad/10.0/bin/python.exe" docs/pcb/kicad/gen_pcb.py [출력.kicad_pcb] [--layers 4] [--plain]
→ aqmon-pcb.kicad_pcb를 새로 만듦 (배선은 지워짐), aqmon-pcb.kicad_pro에 설계 규칙

- 좌표는 ../gen_concept.py와 같음: 앞에서 본 X → 오른쪽, Y → 위 (mm). KiCad 좌표 = (OX + X, OY - Y)
- 자리는 gen_concept.py 상수에서 계산하고, 바꾼 곳은 MOVED에 이유를 적음
- 실측하면 바꿀 치수는 gen_footprints.py DIMS
"""
import json
import math
from itertools import pairwise
import os
import random
import re
import subprocess
import sys
import tempfile
from pathlib import Path

import pcbnew

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]
import gen_concept as g  # noqa: E402
import pcb_silk  # noqa: E402
from gen_footprints import DIMS  # noqa: E402

KICAD = Path(os.environ.get("KICAD10_DIR", r"C:\Program Files\KiCad\10.0"))
OX, OY = 50.0, 140.0
mm = pcbnew.FromMM
V = lambda x, y: pcbnew.VECTOR2I(mm(OX + x), mm(OY - y))  # noqa: E731

# ── 설계 규칙 ────────────────────────────────────────
# PCBWay 표준 (https://www.pcbway.com/capabilities.html, 2026-12-16 읽음): 선·간격 최소 0.1, 구멍 0.2~6.0, 둘레 구리 0.15,
# 구리 ↔ 외곽 0.2, 부품 구멍끼리 0.41, 비아 구멍끼리 0.28, 외곽 ±0.2. 비용을 줄이려면 선·간격 0.15 이상 권장
# (https://www.pcbway.com/pcb_prototype/PCB_Design_Rule_Check.html). 여기서는 그보다 넉넉히
RULES = dict(min_clearance=0.15, min_track_width=0.15, min_via_annular_width=0.13, min_via_diameter=0.5, min_through_hole_diameter=0.3,
             min_hole_to_hole=0.45, min_hole_clearance=0.25, min_copper_edge_clearance=0.3, min_silk_clearance=0.0, min_text_height=0.8, min_text_thickness=0.15, min_resolved_spokes=1)
# 전류 (concept.md 어림): 5V 최대 0.72 A, 레일 A·C 각 0.2 A, MCU 3.3V 0.34 A. 외층 1 oz 0.3 mm ≈ 1 A (10 °C 오름, IPC-2221)이라
# 발열은 넉넉하고 폭은 전압 강하로 정함: 5V 0.8 mm × 100 mm ≈ 61 mΩ, 0.72 A에서 약 45 mV
CLASSES = {"Default": (0.2, 0.15), "RAIL": (0.4, 0.15), "P5V": (0.8, 0.15), "GND": (0.3, 0.15)}
VIA = (0.6, 0.3)


def net_class(n):
    if n == "GND":
        return "GND"
    if n in ("+5V", "+5V_MCU"):
        return "P5V"
    return "RAIL" if n.startswith("+3V3") or "LDO_" in n else "Default"


# ── 부품 자리: ref: (면, 중심 X, Y, 패드 a, 패드 b, a → b 방향 (도, 앞에서 본 0 = 오른쪽, 90 = 위)) ───────────
# 중심 = 패드 전체를 싼 상자의 가운데. 방향의 패드 "S" = 신호 패드들, "MP" = 고정 패드들의 가운데
P, MOVED = {}, []


def put(ref, side, x, y, a="1", b="2", d=0):
    assert ref not in P, ref
    P[ref] = (side, x, y, str(a), str(b), d)


def moved(refs, why, case=False):
    MOVED.append((refs, why, case))


mcu_y = g.MOD_XY[1] + g.MOD_H / 2
tft_y, tft_x = g.J2_Y, g.J2_X
put("U1", "F", g.MCU_PIN0 + 22.86, mcu_y, 19, 1, 0)
put("J5", "F", tft_x, tft_y, 1, 14, 180)
put("J6", "F", tft_x + DIMS["tft_shift"], tft_y - DIMS["tft_rows"], 1, 4, 180)
for i, x in enumerate(g.LDO_X):
    put(f"U{2 + i}", "F", x, g.LDO_Y, 1, 3, 0)
    put(f"C{6 + i}", "F", x - 2.0, 40.9, 2, 1, 0)
    put(f"C{3 + i}", "F", x + 2.4, 40.9, 2, 1, 0)
    put(f"C{9 + i}", "F", *g.CAPS_RAIL[i], 2, 1, 0)
    put(f"JP{16 + i}", "F", 29.0 + 4.8 * i, 56.2, 1, 2, 0)
moved("JP16·JP17·JP18 (3.3V 예비)", "안테나 둘레 비움: 간격 5.4 → 4.8, JP18이 왼쪽으로 1.2")
moved("C9·C10·C11 (470µF)", "틈 0.5: 가운데 (레일 B)를 1.8 내려 세모꼴로. 서로 0.30 → 0.59, 5V 시험 핀과 0.28 → 0.5 이상")
moved("U2·U3·U4 (레귤레이터)와 C3~C8", "틈 0.5: 간격 8.6 → 8.9 (모듈 사이 0.30 → 0.60), 0.1 위로")
put("C1", "F", g.CAP5_C[0], g.CAP5_C[1] + 0.6, 2, 1, 180)
put("C2", "F", g.BIG_X + 6.7, g.BIG_Y, 2, 1, 90)
# 전압 측정 네 곳 (DEC-PCB-17): 부저가 있던 자리에 회로 순서대로
for r, x, y in (("C12", 15.35, 49.4), ("C13", 19.15, 49.4)):
    put(r, "F", x, y)
for i, r in enumerate(("R9", "R11", "R12", "R13")):
    put(r, "F", 16.5, 46.3 - 3.3 * i)
moved("R9·R11·R12·R13 (전압 측정)", "아래 저항 구역 → 부저가 있던 자리 (16.5, 36.4~46.3)")
# 백라이트 (전 안에 자리 없음), 5V 입력 패드
put("Q1", "F", 21.2, 71.2, "1", "3", 0)
put("R25", "F", 20.4, 68.0)
put("JP1", "F", 20.4, 65.72)
put("TP1", "F", 10.0, 23.0)
moved("Q1·R25·JP1·TP1·C17·R38", "전 안에 자리가 없던 부품. Q1·R25·JP1은 NodeMCU 밑 (앞), TP1은 1000µF 위 (앞), C17은 GH 옆 (뒤), R38은 SGP40 캡 위 (뒤)")
put("Q3", "F", 20.2, 59.8, "1", "3", 90)
put("Q4", "F", 23.85, 59.8, "1", "3", 90)
put("R26", "F", 27.75, 59.6)
put("R27", "F", 22.9, 63.45)
moved("R26 (QT4용 풀업, 비움)", "볼트 머리에 닿아 Q4 오른쪽 (27.75, 59.6)으로. R27·J9·J10·J12·J14·JP8·JP9·R35~R37은 볼트를 피해 0.05~0.6")
tx, ty = g.TP_X, g.TP_Y0
put("J1", "F", tx[0], ty + 2.5 * 2.54, 1, 6, 90)
put("J2", "F", tx[1], ty, 1, 1)
put("J3", "F", tx[1], ty + 3.5 * 2.54, 1, 4, 90)
put("J4", "F", tx[1], ty + 7 * 2.54, 1, 1)
# 나머지 저항 자리 12곳 (4 줄 × 3 칸). 어느 저항이 어느 자리인지는 assign()이 배선이 짧게 정함
SITES = [(28.8 + 7.0 * i, 26.1 - 3.6 * j) for j in range(4) for i in range(3)]
SITE_REFS = [f"R{k}" for k in (*range(1, 9), 18, 19, 20, 21)]
moved("저항 자리 12곳", "22곳이 4.2 간격으로 차 있던 X 25~46 · Y 3.6~30 → Y 14~27.5만 씀. 아래쪽이 빔")
# 뒷면
put("J13", "B", 0.8 + 11.2 + 0.4, 44.7, 8, 15, 180)
moved("J13 (ZE07 소켓)", "자리는 같음. 방향을 정함: 10핀 줄이 아래 (Y 33.3), 5V (15번)가 왼쪽")
put("J7", "B", 4.4, 29.2, "S", "MP", 270)
put("J8", "B", 17.4, 29.2, "S", "MP", 270)
put("J9", "B", 34.15, 83.4, "S", "MP", 90)
put("J10", "B", 8.77, 67.0, "S", "MP", 0)
put("J12", "B", 21.08, 83.1, "S", "MP", 90)
put("J14", "B", 21.58, 64.0, "S", "MP", 0)
moved("J14 (ZE08 커넥터) ↔ J12 (QT4)", "실제 JST GH 7핀은 12.2 × 5.6 (전 안은 11.6 × 4.4 가정)이라 위 변과 화면 소켓 사이 5.35에 안 들어감. 둘의 자리를 맞바꿈: J14 = (21.6, 64.0) 세로, J12 = (21.4, 83.1) 가로")


def pair(a, b, x, y, flip=False):       # SDA·SCL 바꿈 한 쌍. flip = 위쪽 것을 좌우로 뒤집음 (같은 신호 패드가 위아래로 마주 봄)
    put(a, "B", x, y + 1.0, 1, 3, 180 if flip else 0)
    put(b, "B", x, y - 1.0, 1, 3, 0)


pair("JP2", "JP3", 28.0, 29.2)
pair("JP4", "JP5", 23.5, 29.2)
pair("JP12", "JP13", 20.6, 72.7)
pair("JP8", "JP9", 15.2, 83.4, flip=True)
moved("JP8 (GH 바꿈 위쪽)", "배선: 왼쪽은 격벽, 오른쪽은 J12라 길이 하나뿐. 좌우로 뒤집어 SDA·SCL 패드가 위아래로 바로 이어지게 함 (자르는 다리는 오른쪽)")
pair("JP6", "JP7", 25.05, 72.7)
moved("JP6·JP7 (QT3 바꿈)", "SCD41 칩 자리 0Ω가 올 자리: 왼쪽으로 1.45")
moved("JP2~JP9·JP12·JP13 (바꿈 패턴)", "틈 0.5: 짝 사이 0.22 → 0.50")
moved("JP12·13 (QT4), JP8·9 (GH), JP6·7 (QT3)", "J14가 내려온 자리를 비움: QT4는 (20.6, 72.7), GH는 위 변 왼쪽 (15.5, 83.4), QT3는 (26.5, 72.7, SCD41 보드 밑). 앞 자리 (47.0, 78.7)는 높이가 2.9뿐이라 0.5씩 못 띄움")
put("JP14", "B", 10.8, 30.2, 1, 3, 0)
put("JP15", "B", 10.8, 28.0, 1, 3, 0)
put("J11", "B", g.SCD_MC[0], g.SCD_XY[1] + 1.5, 1, 4, 180)
for r, x, y in (("R28", 29.4, 57.95), ("R29", 29.4, 56.0), ("R30", 33.3, 57.95), ("R31", 33.3, 56.0)):
    put(r, "B", x, y)
put("JP10", "B", 37.8, 58.0, 1, 3, 0)
put("JP11", "B", 37.8, 56.0, 1, 3, 0)
moved("J11·R28~R31·JP10·JP11 (SCD41 모듈 자리)", "안테나 둘레 비움: 왼쪽으로 3 (모듈 센서 X 37.8 → 34.8). 더 가면 소켓 다리가 앞면 R26에 닿음")
put("U5", "B", 12.2, 13.7, "1", "2", 90)
for i, r in enumerate(("R32", "R33", "R34")):
    put(r, "B", 17.75, 14.8 - 1.93 * i)
put("C18", "B", 11.45, 18.15)
put("U6", "B", *g.SCD_CHIP, "1", "5", 270)
for i, r in enumerate(("R35", "R36", "R37")):
    put(r, "B", 29.05, 73.1 - 1.95 * i)
put("C19", "B", 35.1, 63.1)
put("C20", "B", 38.9, 63.1)
moved("U6·C19·C20·R35~R37 (SCD41 칩 자리)", "안테나 둘레 비움: 왼쪽으로 1.5. 더 가면 볼트 머리 (27.7, 65.5)·JP6·JP7에 닿음")
put("U7", "B", 22.1, 12.0, "1", "3", 270)
put("C21", "B", 21.95, 16.1)
put("C22", "B", 21.95, 18.1)
put("R38", "B", 21.95, 20.1)
put("C17", "B", 14.6, 70.3)
for i in range(11):
    put(f"TP{2 + i}", "B", 30.5 + 3 * (i % 6), 42.2 - 2.8 * (i // 6))
moved("TP2~TP12 (뒷면 시험 패드)", "1.8~2.0 아래로. 레귤레이터 구멍이 내려온 자리를 비움. 부저 패드는 없앰")

# 볼트 구멍 (비도금): (X, Y, 폭, 높이, 각도). SCD41 왼쪽과 ZE08은 1 안쪽이라 긴 구멍 하나로 합침
HOLES = [(x, y, g.BOLT_HOLE, g.BOLT_HOLE, 0) for x, y in g.BOLTS_BO + g.BOLTS_SEN + g.BOLTS_SCD[2:]]
for (x1, y1), (x2, y2) in zip(g.BOLTS_SCD[:2], g.BOLTS_ZE08):
    L = math.hypot(x1 - x2, y1 - y2)
    HOLES.append(((x1 + x2) / 2, (y1 + y2) / 2, g.BOLT_HOLE + L, g.BOLT_HOLE, math.degrees(math.atan2(y1 - y2, x1 - x2))))


def parse(t):
    st = [[]]
    for m in re.finditer(r'"((?:[^"\\]|\\.)*)"|\(|\)|[^\s()"]+', t):
        s = m[0]
        if s == "(":
            st.append([])
        elif s == ")":
            x = st.pop()
            st[-1].append(x)
        else:
            st[-1].append(m[1].replace('\\"', '"') if s[0] == '"' else s)
    return st[0][0]


def netlist():
    tmp = Path(tempfile.mkdtemp()) / "n.net"
    subprocess.run([str(KICAD / "bin/kicad-cli.exe"), "sch", "export", "netlist", "-o", str(tmp), str(HERE / "aqmon-pcb.kicad_sch")], check=True, capture_output=True)
    r = parse(tmp.read_text(encoding="utf-8"))
    kids = lambda n, k: [x for x in n if isinstance(x, list) and x[0] == k]  # noqa: E731
    one = lambda n, k, d="": (kids(n, k) or [[0, d]])[0][1]  # noqa: E731
    parts = {}
    for c in kids(kids(r, "components")[0], "comp"):
        props = {one(p, "name"): one(p, "value", None) for p in kids(c, "property")}
        fields = {one(f, "name"): (f[2] if len(f) > 2 else "") for f in kids(kids(c, "fields")[0], "field")} if kids(c, "fields") else {}
        parts[one(c, "ref")] = dict(val=one(c, "value"), fp=one(c, "footprint"), props=props, fields=fields, desc=one(c, "description"),
                                    sheet=one(kids(c, "sheetpath")[0], "tstamps"), id=kids(c, "tstamps")[0][1], sheetname=one(kids(c, "sheetpath")[0], "names"))
    nets = {}
    for n in kids(kids(r, "nets")[0], "net"):
        for x in kids(n, "node"):
            nets[(one(x, "ref"), one(x, "pin"))] = one(n, "name")
    return parts, nets


def load(fpid):
    lib, name = fpid.split(":")
    d = HERE / f"{lib}.pretty" if lib == "aqmon" else KICAD / f"share/kicad/footprints/{lib}.pretty"
    f = pcbnew.FootprintLoad(str(d), name)
    assert f, fpid
    f.SetFPID(pcbnew.LIB_ID(lib, name))
    return f


def center(f, key):
    ps = [p for p in f.Pads() if p.GetAttribute() != pcbnew.PAD_ATTRIB_NPTH and
          (p.GetNumber() == key if key not in ("S",) else p.GetNumber() not in ("", "MP"))]
    if key not in ("S", "MP"):
        ps = ps[:1]
    assert ps, (f.GetReference(), key)
    return sum(p.GetPosition().x for p in ps) / len(ps), sum(p.GetPosition().y for p in ps) / len(ps)


def place(f, side, x, y, a, b, d):
    if side == "B":
        f.Flip(f.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
    b = a if len({p.GetNumber() for p in f.Pads()}) == 1 else b
    best = None
    for rot in (0, 90, 180, 270):
        f.SetOrientationDegrees(rot)
        (ax, ay), (bx, by) = center(f, a), center(f, b)
        err = abs((math.degrees(math.atan2(-(by - ay), bx - ax)) - d + 180) % 360 - 180) if (ax, ay) != (bx, by) else rot
        if best is None or err < best[0] - 1e-6:
            best = (err, rot)
    f.SetOrientationDegrees(best[1])
    assert best[0] < 46, (f.GetReference(), best)
    bbs = [p.GetBoundingBox() for p in f.Pads() if p.GetAttribute() != pcbnew.PAD_ATTRIB_NPTH]
    x0, x1 = min(q.GetLeft() for q in bbs), max(q.GetRight() for q in bbs)
    y0, y1 = min(q.GetTop() for q in bbs), max(q.GetBottom() for q in bbs)
    if f.GetReference() == "C2":        # 다리 줄과 타이 구멍 사이의 가운데 = 개념도의 축
        p1, h = center(f, "1"), [p.GetPosition() for p in f.Pads() if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH]
        c = pcbnew.VECTOR2I(int((p1[0] + h[0].x) / 2), int((h[0].y + h[1].y) / 2))
    else:
        c = pcbnew.VECTOR2I((x0 + x1) // 2, (y0 + y1) // 2)
    f.Move(V(x, y) - c)


def keepout(b, name, pts, layers, pads=True, pour=True, tracks=True):
    z = pcbnew.ZONE(b)
    z.SetIsRuleArea(True)
    z.SetZoneName(name)
    ls = pcbnew.LSET()
    for la in layers:
        ls.AddLayer(la)
    z.SetLayerSet(ls)
    z.SetDoNotAllowTracks(tracks), z.SetDoNotAllowVias(tracks), z.SetDoNotAllowZoneFills(pour), z.SetDoNotAllowPads(pads), z.SetDoNotAllowFootprints(False)
    z.AddPolygon(pcbnew.VECTOR_VECTOR2I([V(*p) for p in pts]))
    b.Add(z)


def ant_keep(b, cu):
    """안테나 둘레 (g.ANT_KEEP): 채움은 전부 금지, 선·비아는 MCU 핀 패드에서 바깥 (안테나 반대쪽)으로 나가는 길만 남김."""
    x0, y0, x1, y1 = g.ANT_KEEP
    keepout(b, "안테나 채움", box(x0, y0, x1 - x0, y1 - y0), cu, pads=False, tracks=False)
    keepout(b, "안테나 안쪽 길", box(g.ANT_LANE, y0, x0 - g.ANT_LANE, y1 - y0), cu, pads=False)
    u = next(f for f in b.GetFootprints() if f.GetReference() == "U1")
    cols = {"lo": [], "hi": []}
    for p in u.Pads():
        q = p.GetBoundingBox()
        px0, px1 = pcbnew.ToMM(q.GetLeft()) - OX, pcbnew.ToMM(q.GetRight()) - OX
        py0, py1 = OY - pcbnew.ToMM(q.GetBottom()), OY - pcbnew.ToMM(q.GetTop())
        if px1 > x0 and p.GetNetname() and not p.GetNetname().startswith("unconnected"):
            cols["lo" if py0 < (y0 + y1) / 2 else "hi"].append((px0, px1, py0, py1))
    rows = [p for c in cols.values() for p in c]
    mid0, mid1 = max(p[3] for p in cols["lo"]), min(p[2] for p in cols["hi"])
    keepout(b, "안테나 가운데", box(x0, mid0, x1 - x0, mid1 - mid0), cu, pads=False, pour=False)
    for k, (a, c) in (("lo", (y0, mid0)), ("hi", (mid1, y1))):
        xs = sorted(cols[k])
        edges = [x0] + [v for p in xs for v in p[:2]] + [x1]
        for i in range(0, len(edges), 2):
            l, r = max(edges[i], x0), edges[i + 1]
            if r - l > 0.05:
                keepout(b, f"안테나 {'아래' if k == 'lo' else '위'} {i // 2}", box(l, a, r - l, c - a), cu, pads=False, pour=False)
    return rows


def box(x, y, w, h):
    return [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]


def pad_xy(spots, pads, nets):
    """저항 자리 배정용: 다른 부품의 패드 위치를 신호 이름으로."""
    d = {}
    for ref, f in pads.items():
        for p in f.Pads():
            n = nets.get((ref, p.GetNumber()))
            if n and n != "GND":
                d.setdefault(n, set()).add((pcbnew.ToMM(p.GetPosition().x) - OX, OY - pcbnew.ToMM(p.GetPosition().y)))
    return d


def assign(fixed, nets):
    """저항 12개 → 자리 12곳. 배선 길이 (묶음마다 최소 신장 나무)의 합이 가장 짧게, 담금질. 씨앗 고정이라 늘 같은 답."""
    rnd = random.Random(7)
    n1, n2 = ({r: nets.get((r, k)) for r in SITE_REFS} for k in "12")
    use = sorted({n for r in SITE_REFS for n in (n1[r], n2[r])} - {"GND"})
    w = {n: {"P5V": 3, "RAIL": 2}.get(net_class(n), 1) for n in use}
    w |= {n: 3 for n in use if "TFT_SCK" in n or "TFT_MOSI" in n}       # SPI는 짧게

    def mst(pts):
        pts, tot = list(pts), 0
        dist = [abs(p[0] - pts[0][0]) + abs(p[1] - pts[0][1]) for p in pts]
        left = set(range(1, len(pts)))
        while left:
            i = min(left, key=dist.__getitem__)
            tot += dist[i]
            left.discard(i)
            for j in left:
                dist[j] = min(dist[j], abs(pts[i][0] - pts[j][0]) + abs(pts[i][1] - pts[j][1]))
        return tot

    memb = {n: [r for r in SITE_REFS if n in (n1[r], n2[r])] for n in use}
    slot = dict(zip(SITE_REFS, range(len(SITES))))
    flip = dict.fromkeys(SITE_REFS, 0)

    def cost(n):
        pts = sorted(fixed.get(n, ()))
        for r in memb[n]:
            x, y = SITES[slot[r]]
            pts.append((x + (-1.2 if (n == n1[r]) != flip[r] else 1.2), y))
        return w[n] * mst(pts)

    cs = {n: cost(n) for n in use}
    T = 30.0
    while T > 0.05:
        for _ in range(250):
            a, b = rnd.sample(SITE_REFS, 2)
            fl = rnd.random() < 0.3
            if fl:
                flip[a] ^= 1
                tn = sorted({n1[a], n2[a]} - {"GND"})
            else:
                slot[a], slot[b] = slot[b], slot[a]
                tn = sorted({n1[a], n2[a], n1[b], n2[b]} - {"GND"})
            new = {n: cost(n) for n in tn}
            dl = sum(new.values()) - sum(cs[n] for n in tn)
            if dl <= 0 or rnd.random() < math.exp(-dl / T):
                cs |= new
            elif fl:
                flip[a] ^= 1
            else:
                slot[a], slot[b] = slot[b], slot[a]
        T *= 0.95
    return {r: (*SITES[slot[r]], 180 if flip[r] else 0) for r in SITE_REFS}


def write_rules(path, nets):
    f = Path(path)
    pro = json.loads(f.read_text(encoding="utf-8")) if f.exists() else {"meta": {"filename": f.name, "version": 3}}
    cls = lambda k, i: {"name": k, "clearance": CLASSES[k][1], "track_width": CLASSES[k][0], "via_diameter": VIA[0], "via_drill": VIA[1],  # noqa: E731
                        "diff_pair_gap": 0.25, "diff_pair_width": 0.2, "diff_pair_via_gap": 0.25, "microvia_diameter": 0.3, "microvia_drill": 0.1, "bus_width": 12,
                        "wire_width": 6, "line_style": 0, "pcb_color": "rgba(0, 0, 0, 0.000)", "schematic_color": "rgba(0, 0, 0, 0.000)", "priority": i}
    pro["board"] = {"design_settings": {"rules": RULES, "meta": {"version": 2}, "track_widths": [0.0, 0.2, 0.3, 0.5, 0.8], "via_dimensions": [{"diameter": 0.0, "drill": 0.0}, {"diameter": VIA[0], "drill": VIA[1]}],
                                        "rule_severities": {"lib_footprint_mismatch": "ignore", "lib_footprint_issues": "ignore"}}}
    pro["net_settings"] = {"classes": [cls(k, i if k != "Default" else 2147483647) for i, k in enumerate(CLASSES)], "meta": {"version": 4},
                           "netclass_patterns": [{"netclass": net_class(n), "pattern": n} for n in sorted(nets) if net_class(n) != "Default"]}
    f.write_text(json.dumps(pro, ensure_ascii=False, indent=2) + "\n", encoding="utf-8", newline="\n")


def main(out, layers=2):
    parts, nets = netlist()
    out = Path(out)
    write_rules(out.with_suffix(".kicad_pro"), set(nets.values()))
    out.unlink(missing_ok=True)
    b = pcbnew.NewBoard(str(out))
    b.SetCopperLayerCount(layers)
    tb = b.GetTitleBlock()
    tb.SetTitle("AQMON PCB TRIAL LAYOUT - DO NOT ORDER (시험 배치, 주문 금지)")
    tb.SetRevision("0.2 trial")
    tb.SetDate("2026-12-17")
    b.SetTitleBlock(tb)
    info = {}
    for n in sorted(set(nets.values())):
        info[n] = pcbnew.NETINFO_ITEM(b, n)
        b.Add(info[n])
    fps = {}

    def add(ref):
        q = parts[ref]
        f = load(q["fp"])
        f.SetReference(ref)
        f.SetValue(q["val"])
        for p in f.Pads():
            n = nets.get((ref, p.GetNumber()))
            if n:
                p.SetNet(info[n])
        f.SetPath(pcbnew.KIID_PATH(q["sheet"] + q["id"]))
        f.SetSheetname(q["sheetname"])
        f.SetDNP("dnp" in q["props"])
        f.SetExcludedFromBOM("exclude_from_bom" in q["props"])
        f.SetExcludedFromPosFiles("exclude_from_pos_files" in q["props"] or f.IsExcludedFromPosFiles())
        for k, v in q["fields"].items():
            if k not in ("Reference", "Value", "Footprint"):
                f.SetField(k, v)
                fd = f.GetField(k)
                if fd:
                    fd.SetVisible(False)
                    fd.SetLayer(pcbnew.F_Fab)
        b.Add(f)
        fps[ref] = f
        place(f, *P[ref])
        return f

    missing = set(parts) ^ (set(P) | set(SITE_REFS))
    assert not missing, missing
    for ref in P:
        add(ref)
    for r, (x, y, d) in assign(pad_xy(None, fps, nets), nets).items():
        put(r, "F", x, y, 1, 2, d)
        add(r)
    # 외곽
    (X0, X1), (Y0, Y1), (cx0, cy0, _, cy1) = g.PCB_X, g.PCB_Y, g.ANT_CUT     # 오른쪽 변에 안테나 밑 따냄 (g.ANT_CUT)
    for p, q in pairwise([(X0, Y0), (X1, Y0), (X1, cy0), (cx0, cy0), (cx0, cy1), (X1, cy1), (X1, Y1), (X0, Y1), (X0, Y0)]):
        sh = pcbnew.PCB_SHAPE(b, pcbnew.SHAPE_T_SEGMENT)
        sh.SetStart(V(*p)), sh.SetEnd(V(*q))
        sh.SetLayer(pcbnew.Edge_Cuts), sh.SetWidth(mm(0.05))
        b.Add(sh)
    cu = [pcbnew.F_Cu, pcbnew.B_Cu] + ([pcbnew.In1_Cu, pcbnew.In2_Cu] if layers == 4 else [])
    for n, x, y, w, h in g.KEEP:
        keepout(b, f"격벽 {n}", box(x, y, w, h), cu)
    ant_keep(b, cu)
    for i, (x, y, w, h, ang) in enumerate(HOLES, 1):
        f = pcbnew.FOOTPRINT(b)
        f.SetReference(f"H{i}"), f.SetValue("bolt")
        f.Reference().SetVisible(False), f.Value().SetVisible(False)
        f.SetAttributes(pcbnew.FP_BOARD_ONLY | pcbnew.FP_EXCLUDE_FROM_POS_FILES | pcbnew.FP_EXCLUDE_FROM_BOM)
        p = pcbnew.PAD(f)
        p.SetAttribute(pcbnew.PAD_ATTRIB_NPTH)
        p.SetShape(pcbnew.PAD_SHAPE_OVAL if w != h else pcbnew.PAD_SHAPE_CIRCLE)
        p.SetSize(pcbnew.VECTOR2I(mm(w), mm(h)))
        if w != h:
            p.SetDrillShape(pcbnew.PAD_DRILL_SHAPE_OBLONG)
        p.SetDrillSize(pcbnew.VECTOR2I(mm(w), mm(h)))
        p.SetLayerSet(pcbnew.PAD.UnplatedHoleMask())
        f.Add(p)
        f.SetPosition(V(x, y))
        f.SetOrientationDegrees(ang)
        b.Add(f)
    # 앞면 볼트 머리 밑은 배선 금지 (머리가 마스크를 긁음). 구리 판 (GND)도 뺌
    for x, y, d in g.HEADS:
        if not any(math.hypot(x - u, y - v) < 1.3 and d > 4 for u, v in g.BOLTS_ZE08) or d > 4:
            r = d / 2 + 0.1
            keepout(b, f"볼트 머리 {x:.1f}, {y:.1f}", [(x + r * math.cos(t * math.pi / 8), y + r * math.sin(t * math.pi / 8)) for t in range(16)], [pcbnew.F_Cu], pads=False)
    # GND 판: 2층이면 앞·뒤, 4층이면 안쪽 1층도
    for la in [pcbnew.F_Cu, pcbnew.B_Cu] + ([pcbnew.In1_Cu] if layers == 4 else []):
        z = pcbnew.ZONE(b)
        z.SetLayer(la)
        z.SetNet(info["GND"])
        z.SetZoneName("GND")
        z.SetLocalClearance(mm(0.2)), z.SetMinThickness(mm(0.2))
        z.SetThermalReliefGap(mm(0.25)), z.SetThermalReliefSpokeWidth(mm(0.4))
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        z.AddPolygon(pcbnew.VECTOR_VECTOR2I([V(*p) for p in box(g.PCB_X[0], g.PCB_Y[0], g.PCB_X[1] - g.PCB_X[0], g.PCB_Y[1])]))
        b.Add(z)
    if "--plain" in sys.argv:       # 배치 비교 그림용: 인쇄 글자 없이 부품 번호만
        pcbnew.SaveBoard(str(out), b)
        return b
    n, miss, under = pcb_silk.add(b, g.PCB_X[0], OX, OY)
    by = {}
    for w, r, s in miss:
        by.setdefault(w, []).append(f"{r} `{s}`" if r != "-" else f"`{s}`")
    print(f"인쇄 글자 {n - len(miss)}/{n}, 못 넣음 " + (", ".join(f"{w} {len(v)}" for w, v in by.items()) or "0"))
    if "-v" in sys.argv:
        print("  몸체 밑 (달면 안 보임):", ", ".join(f"{r} `{s}`" for r, s in under))
        print("\n".join(f"  {w}: " + ", ".join(v) for w, v in by.items()))
    pcbnew.SaveBoard(str(out), b)
    print(f"부품 {len(fps)}, 구멍 {len(HOLES)}, 층 {layers} → {out}")
    return b


if __name__ == "__main__":
    a = sys.argv[1:]
    n = int(a[a.index("--layers") + 1]) if "--layers" in a else 2
    o = [x for x in a if x.endswith(".kicad_pcb")]
    main(o[0] if o else HERE / "aqmon-pcb.kicad_pcb", n)
    for r, w, c in MOVED:
        print("-", r, ":", w)
