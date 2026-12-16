"""시험 라우팅 (KiCad 파이썬으로 실행). ⚠ 시험용, 주문 금지.

"C:/Program Files/KiCad/10.0/bin/python.exe" docs/pcb/kicad/route_pcb.py 보드.kicad_pcb [--iters 300] [--seed 1] [--drop JP16,JP17] [--out 다른.kicad_pcb]
gen_pcb.py가 만든 보드를 읽어 router.c (gcc 필요)로 잇고, GND 판을 채워 저장. 같은 씨앗이면 같은 결과.
- 2층: GND 패드마다 비아 자리만 잡고 신호를 푼 뒤, 남은 틈으로 GND를 선으로 잇고 판을 채움. 4층: 안쪽 1층이 GND 판이라 GND는 비아까지만
"""
import math
import subprocess
import sys
import tempfile
from collections import defaultdict
from pathlib import Path

import pcbnew

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from gen_pcb import OX, OY, net_class  # noqa: E402
import gen_concept as g  # noqa: E402

HW = [0.1, 0.15, 0.2, 0.4]          # 선 폭 / 2
WID = {"Default": (0, 0), "GND": (1, 0), "RAIL": (2, 0), "P5V": (3, 2)}     # 기본 폭, 좁은 곳의 폭 (번호)
T = pcbnew.ToMM


def xy(p):
    return T(p.x) - OX, OY - T(p.y)


def build(b, skip=()):
    nl = b.GetCopperLayerCount()
    order = [pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu] if nl == 4 else [pcbnew.F_Cu, pcbnew.B_Cu]
    sig = [la for la in order if la != pcbnew.In1_Cu]         # 배선 층 (4층이면 앞·안쪽 2·뒤)
    nets = sorted({p.GetNetname() for f in b.GetFootprints() for p in f.Pads() if p.GetNetname()})
    ids = {n: i + 1 for i, n in enumerate(nets)}
    full = (1 << len(sig)) - 1
    out, gid = [], 0
    for f in b.GetFootprints():
        ps = list(f.Pads())
        par = list(range(len(ps)))
        boxes = [p.GetBoundingBox() for p in ps]
        for i in range(len(ps)):
            for j in range(i):
                if ps[i].GetNumber() and ps[i].GetNumber() == ps[j].GetNumber() and boxes[i].Intersects(boxes[j]):
                    a, c = par[i], par[j]
                    par = [c if q == a else q for q in par]
        for i, p in enumerate(ps):
            bb = boxes[i]
            (x0, y1), (x1, y0) = xy(pcbnew.VECTOR2I(bb.GetLeft(), bb.GetTop())), xy(pcbnew.VECTOR2I(bb.GetRight(), bb.GetBottom()))
            if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
                cx, cy = xy(p.GetPosition())
                w, h = T(p.GetSizeX()), T(p.GetSizeY())
                a = math.radians(f.GetOrientationDegrees())
                k = 8 if w != h else 1
                for q in range(k):
                    t = (q / (k - 1) - 0.5) * (w - h) if k > 1 else 0
                    X, Y = cx + t * math.cos(a), cy + t * math.sin(a)
                    out.append((0, full, 4, X, Y, X, Y, h / 2, 0.31, 0, h / 2))
                continue
            sx, sy = x1 - x0, y1 - y0
            shp = p.GetShape()
            r = min(sx, sy) / 2 if shp in (pcbnew.PAD_SHAPE_CIRCLE, pcbnew.PAD_SHAPE_OVAL) else p.GetRoundRectCornerRadius() / 1e6 if shp == pcbnew.PAD_SHAPE_ROUNDRECT else 0
            tht = p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH
            lay = full if tht else sum(1 << i for i, la in enumerate(sig) if p.IsOnLayer(la))
            n = ids.get(p.GetNetname(), 0)
            out.append((n, lay, 1 if tht else 0, x0 + r, y0 + r, x1 - r, y1 - r, r, 0.2, gid + par[i] + 1, T(p.GetDrillSizeX()) / 2 if tht else 0))
        for it in f.GraphicalItems():       # 자를 수 있는 다리
            if it.IsOnCopperLayer() and it.GetClass() != "PCB_FIELD":
                bb = it.GetBoundingBox()
                (x0, y1), (x1, y0) = xy(pcbnew.VECTOR2I(bb.GetLeft(), bb.GetTop())), xy(pcbnew.VECTOR2I(bb.GetRight(), bb.GetBottom()))
                out.append((0, 1 << sig.index(it.GetLayer()), 2, x0, y0, x1, y1, 0, 0.2, 0, 0))
        gid += len(ps)
    for z in b.Zones():
        if z.GetIsRuleArea():
            lay = sum(1 << i for i, la in enumerate(sig) if z.IsOnLayer(la))
            bb = z.GetBoundingBox()
            (x0, y1), (x1, y0) = xy(pcbnew.VECTOR2I(bb.GetLeft(), bb.GetTop())), xy(pcbnew.VECTOR2I(bb.GetRight(), bb.GetBottom()))
            r = (x1 - x0) / 2 if z.GetZoneName().startswith("볼트") else 0
            out.append((0, lay, 3, x0 + r, y0 + r, x1 - r, y1 - r, r, 0.02, 0, 0))
    X0, X1, Y0, Y1 = *g.PCB_X, *g.PCB_Y
    for q in ((X0 - 1, Y0 - 1, X0, Y1 + 1), (X1, Y0 - 1, X1 + 1, Y1 + 1), (X0 - 1, Y0 - 1, X1 + 1, Y0), (X0 - 1, Y1, X1 + 1, Y1 + 1)):
        out.append((0, full, 3, *q, 0, 0.32, 0, 0))
    W, H = int(51.2 / 0.1) + 1, int(86.2 / 0.1) + 1
    rows = [f"{W} {H} {len(sig)} {len(nets)} {len(HW)}", " ".join(map(str, HW))]
    for n in nets:
        a, c = WID[net_class(n)]
        rows.append(f"{a} {c} {0 if n != 'GND' else 1 if nl == 4 else 2}")
    rows.append(str(len(out)))
    rows += [" ".join(f"{v:.5f}" if isinstance(v, float) else str(v) for v in o) for o in out]
    return nets, sig, "\n".join(rows) + "\n"


def run(b, iters, seed, extra=()):
    nets, sig, txt = build(b)
    tmp = Path(tempfile.mkdtemp())
    (tmp / "in.txt").write_text(txt)
    subprocess.run(["gcc", "-O3", "-march=native", "-std=gnu99", "-w", "-o", str(tmp / "router.exe"), str(HERE / "router.c"), "-lm"], check=True)
    subprocess.run([str(tmp / "router.exe"), str(tmp / "in.txt"), str(tmp / "out.txt"), str(iters), str(seed), *map(str, extra)], check=True)
    return nets, sig, (tmp / "out.txt").read_text().splitlines()


def merge(segs):
    """한 칸짜리 선들을 곧은 선으로 합침: 같은 방향·폭이 이어지는 동안."""
    left, adj = set(segs), defaultdict(list)
    for s in segs:
        adj[s[1]].append(s), adj[s[2]].append(s)
    out = []
    while left:
        w, a, c = left.pop()
        d = (c[0] - a[0], c[1] - a[1])
        for end in (0, 1):
            while True:
                tip = (a, c)[end]
                nx = next((s for s in adj[tip] if s in left and s[0] == w and (lambda u, v: u[0] * d[1] == u[1] * d[0])((s[2][0] - s[1][0], s[2][1] - s[1][1]), 0)), None)
                if nx is None:
                    break
                left.discard(nx)
                o = nx[2] if nx[1] == tip else nx[1]
                a, c = (o, c) if end == 0 else (a, o)
        out.append((w, a, c))
    return out


def main(path, iters=300, seed=1, out=None, extra=()):
    b = pcbnew.LoadBoard(str(path))
    for t in list(b.GetTracks()):
        b.Delete(t)
    nets, sig, res = run(b, iters, seed, extra)
    P = lambda x, y: pcbnew.VECTOR2I(pcbnew.FromMM(OX + x * 0.1), pcbnew.FromMM(OY - y * 0.1))  # noqa: E731
    segs, vias, bad, unr = defaultdict(set), set(), defaultdict(int), {}
    for r in res:
        k, *v = r.split()
        v = list(map(int, v))
        if k == "S":
            a, c = sorted(((v[3], v[4]), (v[5], v[6])))
            segs[(v[0], v[1])].add((v[2], a, c))
        elif k == "V":
            vias.add(tuple(v))
        elif k == "X":
            bad[nets[v[0] - 1]] += 1
        elif k == "U":
            unr[nets[v[0] - 1]] = v[1]
    for (n, la), ss in segs.items():
        net = b.FindNet(nets[n - 1])
        for w, p0, p1 in merge(ss):
            t = pcbnew.PCB_TRACK(b)
            t.SetStart(P(*p0)), t.SetEnd(P(*p1)), t.SetLayer(sig[la]), t.SetWidth(pcbnew.FromMM(2 * HW[w])), t.SetNet(net)
            b.Add(t)
    for n, x, y in vias:
        q = pcbnew.PCB_VIA(b)
        q.SetPosition(P(x, y)), q.SetWidth(pcbnew.FromMM(0.6)), q.SetDrill(pcbnew.FromMM(0.3)), q.SetNet(b.FindNet(nets[n - 1]))
        b.Add(q)
    pcbnew.ZONE_FILLER(b).Fill(b.Zones())
    pcbnew.SaveBoard(str(out or path), b)
    print("비아", len(vias), "| 겹친 묶음:", dict(bad) or "없음", "| 못 이음:", unr or "없음")


if __name__ == "__main__":
    a = sys.argv[1:]
    opt = lambda k, d: a[a.index(k) + 1] if k in a else d  # noqa: E731
    main(a[0], int(opt("--iters", 300)), int(opt("--seed", 1)), opt("--out", None), [x for x in opt("--extra", "").split(",") if x])
