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

KNOWN = set()       # 자리가 정해져 기준을 못 맞추는 짝 (이름 순). 목록에는 그대로 나옴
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
# ── 1. 실물 틈 (MIN 이상): 부품 몸체·납땜 패드·관통 다리 끝·볼트 머리·서포트·격벽·옆벽. 여유가 든 외곽선 (courtyard)은 안 씀
MIN = 0.5
# 같이 달지 않는 묶음: 묶음끼리는 기준에서 빼고 따로 적음
GROUP = {**dict.fromkeys(("U5", "R32", "R33", "R34", "C18"), "SHT45 칩"), **dict.fromkeys(("U6", "R35", "R36", "R37", "C19", "C20"), "SCD41 칩"),
         **dict.fromkeys(("J11", "R28", "R29", "R30", "R31"), "SCD41 모듈"), "J9": "SCD41 보드", "J14": "ZE08", "J12": "SEN6x 보드", **dict.fromkeys(("Q3", "Q4", "R26", "R27"), "SEN6x 보드"),
         **dict.fromkeys(("J10", "C17"), "SEN6x 직결"), "C1": "5V 캡 SMD", "C2": "5V 캡 1000", **dict.fromkeys(("C3", "C4", "C5"), "칩 세라믹"), **dict.fromkeys(("C6", "C7", "C8"), "칩 출력 캡"),
         **dict.fromkeys(("C9", "C10", "C11"), "470"), **{f"U{k}": "레귤레이터 칩" for k in (2, 3, 4)}, **{f"모듈 U{k}": "레귤레이터 모듈" for k in (2, 3, 4)}, "J8": "SHT45 보드"}
NOT_WITH = [{"SHT45 칩", "SHT45 보드"}, {"SCD41 칩", "SCD41 보드"}, {"SCD41 칩", "SCD41 모듈"}, {"SCD41 보드", "SCD41 모듈"}, {"ZE08", "SCD41 칩"}, {"ZE08", "SCD41 보드"}, {"ZE08", "SCD41 모듈"},
            {"SEN6x 보드", "SEN6x 직결"}, {"5V 캡 SMD", "5V 캡 1000"}, {"칩 세라믹", "레귤레이터 모듈"}, {"칩 출력 캡", "레귤레이터 모듈"}, {"칩 출력 캡", "470"}, {"레귤레이터 칩", "레귤레이터 모듈"}]


def box_(x, y, w, h):
    return ("상자", x - w / 2, y - h / 2, x + w / 2, y + h / 2)


def dist(a, c):     # 상자·원 사이 거리. 겹치면 0 이하
    if a[0] == "원" and c[0] == "원":
        return math.hypot(a[1] - c[1], a[2] - c[2]) - a[3] - c[3]
    if a[0] == "원":
        return cgap(a[1:3], a[3], c[1:])
    return cgap(c[1:3], c[3], a[1:]) if c[0] == "원" else gap(a[1:], c[1:])


S = {}      # 이름 → {면: [(무엇, 모양)]}
for f in b.GetFootprints():
    r = f.GetReference()
    if r.startswith("H"):
        continue
    s = "F" if f.GetLayer() == pcbnew.F_Cu else "B"
    d = S[r] = {"F": [], "B": []}
    th = []
    for p in f.Pads():
        q = bb(p.GetBoundingBox())
        c = ((q[0] + q[2]) / 2, (q[1] + q[3]) / 2)
        a = ("원", *c, (q[2] - q[0]) / 2) if p.GetShape() == pcbnew.PAD_SHAPE_CIRCLE else ("상자", *q)
        if p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH:
            th.append(c)
            d["F"].append(("다리", a)), d["B"].append(("다리", a))
        elif p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
            d["F"].append(("타이", a)), d["B"].append(("타이", a))
        else:
            d[s].append(("패드", a))
    fab = [bb(i.GetBoundingBox()) for i in f.GraphicalItems() if i.GetLayer() == (pcbnew.F_Fab if s == "F" else pcbnew.B_Fab) and i.GetClass() != "PCB_TEXT"]
    xs, ys = [c[0] for c in th], [c[1] for c in th]
    ROWS = {"J5": 2.54, "J6": 2.54, "J11": 2.54, "J1": 2.54, "J2": 2.54, "J3": 2.54, "J4": 2.54, "U1": 2.54, "J13": 2.0}     # 소켓·핀헤더 플라스틱
    if r in ("C9", "C10", "C11"):
        d[s].append(("몸체", ("원", sum(xs) / 2, sum(ys) / 2, g.CAP_D / 2)))
    elif r[0] == "R" and th:        # 세운 저항 Ø2.5 (가정): 어느 쪽 구멍 위에 서도 되게 둘 다
        d[s] += [("몸체", ("원", *c, 1.25)) for c in th]
    elif r in ROWS:
        w = ROWS[r]
        for y in sorted({round(y, 1) for y in ys}) if r in ("U1", "J13", "J5", "J6", "J11") else [None]:
            X, Y = zip(*[c for c in th if y is None or abs(c[1] - y) < 0.2])
            m = g.J4_PLAY if r == "J6" else 0
            d[s].append(("몸체", ("상자", min(X) - w / 2, min(Y) - w / 2 - m, max(X) + w / 2, max(Y) + w / 2 + m)))
    elif fab:
        d[s].append(("몸체", ("상자", min(q[0] for q in fab), min(q[1] for q in fab), max(q[2] for q in fab), max(q[3] for q in fab))))
for i, x in enumerate(g.LDO_X):
    S[f"모듈 U{2 + i}"] = {"F": [("몸체", ("상자", x - g.MODL_W / 2, g.LDO_PIN_Y - 6.7, x + g.MODL_W / 2, g.LDO_PIN_Y + 1.3))], "B": []}
BN = {**{(x, y): ("SHT45 보드", "SHT45 보드") for x, y in g.BOLTS_BO}, **{p: ("SCD41 보드", "SCD41 보드") for p in g.BOLTS_SCD}, **{p: ("SEN6x 보드", "SEN6x 보드") for p in g.BOLTS_SEN}, **{p: ("ZE08", "ZE08") for p in g.BOLTS_ZE08}}
for face, pts in (("F", g.HEADS), ("B", [(x, y, g.HEAD_D) for x, y in g.BOLTS_BO + g.BOLTS_SCD + g.BOLTS_SEN] + [(x, y, 4.0) for x, y in g.BOLTS_ZE08])):
    for x, y, d in pts:
        nm = f"볼트 {BN[(x, y)][0]} ({x:.1f}, {y:.1f})"
        GROUP[nm] = BN[(x, y)][1]
        S.setdefault(nm, {"F": [], "B": []})[face].append((f"{'머리' if face == 'F' else '서포트'} Ø{d}", ("원", x, y, d / 2)))
for nm, x0, x1, y0, y1 in g.RIBS:
    S[f"격벽 {nm}"] = {k: [("격벽", ("상자", x0, y0, x1, y1))] for k in "FB"}
for nm, q in (("왼쪽", (-9, -9, g.CASE_X[0], 99)), ("오른쪽", (g.CASE_X[1], -9, 60, 99)), ("뚜껑", (-9, g.CASE_H, 60, 99))):
    S[f"벽 {nm}"] = {k: [("벽", ("상자", *q))] for k in "FB"}
if "--json" in sys.argv:       # 그림용 (../gen_placement.py): 부품마다 자기 면의 실물 모양
    import json
    Path(sys.argv[sys.argv.index("--json") + 1]).write_text(json.dumps({r: d for r, d in S.items()}), encoding="utf-8")
KIND = lambda r: "격벽·벽" if r[0] in "격벽" else "볼트" if r.startswith("볼트") else "부품"  # noqa: E731
best, low, alt = {}, [], []
names = sorted(S)
for i, r in enumerate(names):
    for q in names[i + 1:]:
        if {KIND(r), KIND(q)} <= {"격벽·벽"} or (KIND(r) == KIND(q) == "볼트") or r.endswith(" " + q) or q.endswith(" " + r):
            continue
        m = min(((dist(a, c), face, wa, wc) for face in "FB" for wa, a in S[r][face] for wc, c in S[q][face]), default=None)
        if m is None:
            continue
        ex = {GROUP.get(r), GROUP.get(q)} in NOT_WITH
        t = f"{m[0]:5.2f} {'앞' if m[1] == 'F' else '뒤'} {r} {m[2]} ↔ {q} {m[3]}"
        k = "같이 안 다는 조합" if ex else " ↔ ".join(sorted({KIND(r), KIND(q)})) + (" (반대면 다리 끝)" if KIND(r) == KIND(q) and "다리" in (m[2], m[3]) and P[r.split()[-1]][0] != P[q.split()[-1]][0] else "")
        best[k] = min(best.get(k, (9, "")), (m[0], t))
        if ex:
            if m[0] < MIN - 0.005:
                alt.append((m[0], t))
        else:
            ok(m[0] >= MIN - 0.005 or (r, q) in KNOWN, f"틈 {t}")
            if m[0] < MIN - 0.005:
                low.append((m[0], t))
print("실물 틈, 종류마다 가장 좁은 곳:")
print("\n".join(f"  {k}: {v[1]}" for k, v in best.items()))
print(f"기준 {MIN} 아래 {len(low)}곳" + "".join("\n  " + t for _, t in sorted(low)))
print(f"같이 달지 않는 조합에서 {MIN} 아래 {len(alt)}곳" + "".join("\n  " + t for _, t in sorted(alt)))
W = min((gap(a, c), r, q) for r, (s, cy, _) in P.items() for q, (s2, cq, _) in P.items() if r < q and s == s2 for a in cy for c in cq)
print(f"(참고) 여유가 든 외곽선 (courtyard)끼리 가장 좁은 곳 {W[0]:.2f} {W[1]} ↔ {W[2]}")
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
# 5. 안테나 둘레 (g.ANT_KEEP): 선·비아·채움 없음. MCU 핀 패드와 거기서 안테나 반대쪽으로 나가는 선만 (금지 구역 사이 길)
ant, K = g.ANT, g.ANT_KEEP
inside = lambda p, q, e=0: q[0] - e < p[0] < q[2] + e and q[1] - e < p[1] < q[3] + e  # noqa: E731
rdist = lambda p, q: math.hypot(max(q[0] - p[0], p[0] - q[2], 0), max(q[1] - p[1], p[1] - q[3], 0))  # noqa: E731
az = {z.GetZoneName(): bb(z.GetBoundingBox()) for z in b.Zones() if z.GetIsRuleArea() and z.GetZoneName().startswith("안테나")}
fz = az.get("안테나 채움")
ok(fz is not None and all(abs(u - v) < 0.01 for u, v in zip(fz, K)), f"안테나 채움 금지 구역 {fz} ≠ ANT_KEEP {K}")
lanes = [q for k, q in az.items() if k not in ("안테나 채움", "안테나 안쪽 길")]
ok(az.get("안테나 안쪽 길", (0,))[0] <= g.ANT_LANE + 0.01, "안테나 안쪽 길 막음이 없음")
u1 = next(f for f in b.GetFootprints() if f.GetReference() == "U1")
pin = {p.GetNetname() for p in u1.Pads() if inside((T(p.GetPosition().x) - OX, OY - T(p.GetPosition().y)), K)}
near, stub = {}, set()
for t in b.GetTracks():
    a_, c_ = (t.GetPosition(), t.GetPosition()) if t.GetClass() == "PCB_VIA" else (t.GetStart(), t.GetEnd())
    (ax, ay), (cx, cy) = [(T(v.x) - OX, OY - T(v.y)) for v in (a_, c_)]
    k_ = max(1, int(math.hypot(cx - ax, cy - ay) / 0.05))
    hw, net = T(t.GetWidth(pcbnew.F_Cu) if t.GetClass() == "PCB_VIA" else t.GetWidth()) / 2, t.GetNetname()
    for i in range(k_ + 1):
        q = (ax + (cx - ax) * i / k_, ay + (cy - ay) * i / k_)
        ok(not inside(q, (g.ANT_LANE, K[1], K[0], K[3])), f"안테나 안쪽 길에 선·비아: {net} ({q[0]:.2f}, {q[1]:.2f})")
        if inside(q, K):        # 겹침은 DRC (금지 구역)가 봄. 여기서는 선 가운데가 들어갔는지만
            stub.add(net)
            ok(net in pin and not any(inside(q, z) for z in lanes), f"안테나 금지 구역 안 선·비아: {net} ({q[0]:.2f}, {q[1]:.2f})")
        else:
            near[net] = min(near.get(net, 1e9), rdist(q, ant) - hw)
for f in b.GetFootprints():
    if f.GetReference() != "U1":
        for p in f.Pads():
            if p.GetAttribute() != pcbnew.PAD_ATTRIB_NPTH:
                q = bb(p.GetBoundingBox())
                d = math.hypot(max(ant[0] - q[2], q[0] - ant[2], 0), max(ant[1] - q[3], q[1] - ant[3], 0))
                ok(gap(q, K) >= 0, f"안테나 금지 구역 안 패드: {f.GetReference()}.{p.GetNumber()}")
                near[p.GetNetname() or f"{f.GetReference()} 빈 패드"] = min(near.get(p.GetNetname() or f"{f.GetReference()} 빈 패드", 1e9), d)
for z in b.Zones():
    if not z.GetIsRuleArea():
        for la in (pcbnew.F_Cu, pcbnew.B_Cu):
            if z.IsOnLayer(la):
                fp = z.GetFilledPolysList(la)
                hit = [(x, y) for x in [K[0] + 0.1 + 0.25 * i for i in range(int((K[2] - K[0]) / 0.25))] for y in [K[1] + 0.1 + 0.25 * j for j in range(int((K[3] - K[1]) / 0.25))]
                       if fp.Contains(pcbnew.VECTOR2I(pcbnew.FromMM(OX + x), pcbnew.FromMM(OY - y)))]
                ok(not hit, f"안테나 금지 구역 안 채움: {z.GetNetname()} {pcbnew.LayerName(la)} {hit[:1]}")
grp = lambda m: "I2C" if m in ("SDA", "SCL") or "I2C" in m or m.startswith("Net-(J11") else "전원" if m.startswith(("+", "/1.")) or "LDO" in m else "화면" if m.startswith("TFT") else "기타"  # noqa: E731
print(f"안테나 ({ant[0]:.1f}~{ant[2]:.1f} × {ant[1]:.1f}~{ant[3]:.1f})까지 가장 가까운 구리 (금지 구역 {K[0]}~{K[2]} × {K[1]}~{K[3]} 밖, MCU 핀에서 나가는 선 = {', '.join(sorted(stub)) or '없음'}):")
for gname in ("I2C", "전원", "화면", "기타"):
    v = sorted((d, m) for m, d in near.items() if grp(m) == gname)[:4]
    print(f"  {gname}: " + ", ".join(f"{m[:14]} {d:.2f}" for d, m in v))
print(f"검사 {n}건, 걸림 {len(bad)}")
print("\n".join("  ✗ " + m for m in bad))
sys.exit(bool(bad))
