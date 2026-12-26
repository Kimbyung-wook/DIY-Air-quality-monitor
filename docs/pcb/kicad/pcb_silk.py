"""보드에 인쇄 (실크) 글자를 얹음: silk_data.py의 목록을 빈자리에 자동으로. gen_pcb.py가 부름.

- 글자 높이 0.8, 폭 0.7, 굵기 0.15 (PCBWay 최소 0.8 / 0.15). 패드·구멍에서 0.15, 글자끼리 0.13 이상
- 순서: 이름 → 극성 → 핀 이름 → 경고 → 비움 → 값. 극성·핀 이름·경고는 부품 몸체 밖에만, 비움·값은 자기 몸체 밑도 됨
- 글자가 다른 부품에 더 가까우면 헷갈리므로 그 자리는 안 씀 → 못 넣은 것은 목록으로 돌려줌
"""
import math
import numpy as np
import pcbnew

import silk_data

S = 0.1
W, H = 506, 860
LIB_PLUS = {"C1", "C9", "C10", "C11"}      # KiCad 풋프린트 그림에 +가 이미 있음
mm, T = pcbnew.FromMM, pcbnew.ToMM


class Side:
    def __init__(self, b, side, X0, OX, OY):
        self.b, self.s, self.X0, self.OX, self.OY = b, side, X0, OX, OY
        self.hard = np.zeros((H + 1, W + 1), np.int32)
        self.own = np.zeros((H + 1, W + 1), np.int32)      # 부품 자리 (외곽) 번호
        self.cy = pcbnew.F_CrtYd if side == "F" else pcbnew.B_CrtYd
        self.silk = pcbnew.F_SilkS if side == "F" else pcbnew.B_SilkS
        self.cu = pcbnew.F_Cu if side == "F" else pcbnew.B_Cu
        self.box = {}
        e = 4
        self.hard[:e] = self.hard[-e:] = 1
        self.hard[:, :e] = self.hard[:, -e:] = 1
        import gen_concept as g     # 안테나 밑 전 따냄 자리 (g.ANT_CUT)도 판 끝처럼 실크를 안 넣음 (2026-12-26 판은 직사각형)
        cx0, cy0, cx1, cy1 = g.ANT_CUT
        self.fill(self.hard, (cx0 - X0, 86 - cy1, cx1 - X0, 86 - cy0), 0.4, 1)
        for k, f in enumerate(b.GetFootprints(), 1):
            for p in f.Pads():
                npth = p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH
                if npth or p.IsOnLayer(self.cu):
                    self.fill(self.hard, self.bb(p.GetBoundingBox()), 0.2, 1)
            for it in f.GraphicalItems():
                if it.GetLayer() == self.silk and not isinstance(it, pcbnew.PCB_TEXT):
                    q = it.GetBoundingBox()
                    if isinstance(it, pcbnew.PCB_SHAPE) and it.GetShape() in (pcbnew.SHAPE_T_RECT, pcbnew.SHAPE_T_CIRCLE) and not it.IsSolidFill():
                        x0, y0, x1, y1 = self.bb(q)
                        for r in ((x0, y0, x0 + .12, y1), (x1 - .12, y0, x1, y1), (x0, y0, x1, y0 + .12), (x0, y1 - .12, x1, y1)):
                            self.fill(self.hard, r, 0.13, 1)
                    else:
                        self.fill(self.hard, self.bb(q), 0.13, 1)
            if (f.GetLayer() == pcbnew.F_Cu) == (side == "F"):
                xs = []
                for it in f.GraphicalItems():
                    if it.GetLayer() == self.cy:
                        xs.append(self.bb(it.GetBoundingBox()))
                if xs:
                    if f.GetReference() in ("U1", "J13"):        # 소켓 두 줄을 따로
                        rs = xs
                    else:
                        rs = [(min(q[0] for q in xs), min(q[1] for q in xs), max(q[2] for q in xs), max(q[3] for q in xs))]
                    self.box[f.GetReference()] = (k, rs)
                    for r in rs:
                        self.fill(self.own, r, -0.05, k)

    def bb(self, q):
        return T(q.GetLeft()) - self.OX - self.X0, T(q.GetTop()) - (self.OY - 86), T(q.GetRight()) - self.OX - self.X0, T(q.GetBottom()) - (self.OY - 86)

    @staticmethod
    def fill(a, r, m, v):
        x0, y0, x1, y1 = (int(round(t / S)) for t in (r[0] - m, r[1] - m, r[2] + m, r[3] + m))
        a[max(y0, 0):max(y1, 0) + 1, max(x0, 0):max(x1, 0) + 1] = v

    def text(self, s, x, y, rot):
        t = pcbnew.PCB_TEXT(self.b)
        t.SetText(s), t.SetLayer(self.silk), t.SetTextSize(pcbnew.VECTOR2I(mm(0.7), mm(0.8))), t.SetTextThickness(mm(0.15))
        t.SetMirrored(self.s == "B")
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_CENTER), t.SetVertJustify(pcbnew.GR_TEXT_V_ALIGN_CENTER)
        t.SetTextAngleDegrees(rot)
        t.SetPosition(pcbnew.VECTOR2I(mm(self.OX + self.X0 + x), mm(self.OY - 86 + y)))
        return t

    def put(self, s, at, k, reach, inside, near=None, rots=(0, 90), box=None):
        """at 둘레에서 가장 가까운 빈자리. k = 부품 번호, reach = 최대 거리, inside = 자기 몸체 밑도 됨"""
        bb = self.bb(self.text(s, 0, 0, 0).GetBoundingBox())
        w, h = bb[2] - bb[0], min(bb[3] - bb[1], 0.98)
        best = None
        for rot in rots:
            tw, th = (w, h) if rot == 0 else (h, w)
            hw, hh = int(tw / 2 / S + 0.999), int(th / 2 / S + 0.999)
            cx, cy = at[0] / S, at[1] / S
            R = int((reach + max(tw, th) / 2) / S)
            ys, xs = np.mgrid[max(hh, int(cy) - R):min(H - hh, int(cy) + R + 1), max(hw, int(cx) - R):min(W - hw, int(cx) + R + 1)]
            if not ys.size:
                continue
            ok = self.cnt(self.ih, ys, xs, hh, hw) == 0
            own = self.cnt(self.io, ys, xs, hh, hw)
            if inside and k:
                ok &= own == self.cnt(self.ik(k), ys, xs, hh, hw)
            else:
                ok &= own == 0
            dx, dy = np.maximum(np.abs(xs - cx) * S - tw / 2, 0), np.maximum(np.abs(ys - cy) * S - th / 2, 0)
            d = np.hypot(dx, dy) if near is None else np.hypot(dx, dy)
            ok &= d <= reach
            if near is not None:        # 이웃 핀보다 자기 핀에 가까워야 함
                for q in near:
                    ok &= np.hypot(xs * S - q[0], ys * S - q[1]) > np.hypot(xs * S - at[0], ys * S - at[1]) + 0.2
            if k and near is None:
                ok &= self.nearest(ys, xs, k)
            d = d + 0.01 * np.hypot(xs - cx, ys - cy) * S + (0.3 if rot else 0)
            d[~ok] = 1e9
            i = np.unravel_index(np.argmin(d), d.shape)
            if d[i] < 1e8 and (best is None or d[i] < best[0]):
                best = (d[i], float(xs[i] * S), float(ys[i] * S), rot, tw, th)
        if best is None:
            return False
        _, x, y, rot, tw, th = best
        self.b.Add(self.text(s, x, y, rot))
        self.fill(self.hard, (x - tw / 2, y - th / 2, x + tw / 2, y + th / 2), 0.1, 1)
        self.ih = self.integral(self.hard)
        return True

    @staticmethod
    def integral(a):
        return np.pad((a != 0).astype(np.int64).cumsum(0).cumsum(1), ((1, 0), (1, 0)))

    def prepare(self):
        self.ih, self.io, self.cache = self.integral(self.hard), self.integral(self.own), {}

    def ik(self, k):
        if k not in self.cache:
            self.cache[k] = self.integral(self.own == k)
        return self.cache[k]

    @staticmethod
    def cnt(i, ys, xs, hh, hw):
        a, b, c, d = ys - hh, np.minimum(ys + hh + 1, H + 1), xs - hw, np.minimum(xs + hw + 1, W + 1)
        return i[b, d] - i[a, d] - i[b, c] + i[a, c]

    def nearest(self, ys, xs, k):
        def dist(rs):
            return np.min([np.hypot(np.maximum(np.maximum(r[0] - xs * S, xs * S - r[2]), 0), np.maximum(np.maximum(r[1] - ys * S, ys * S - r[3]), 0)) for r in rs], axis=0)
        ok = np.ones(ys.shape, bool)
        mine = next(rs for q, rs in self.box.values() if q == k)
        me = dist(mine)
        for q, rs in self.box.values():
            if q != k:
                ok &= dist(rs) >= me
        return ok


def add(b, X0, OX, OY, trial=True):
    fps = {f.GetReference(): f for f in b.GetFootprints()}
    for f in fps.values():
        f.Reference().SetLayer(pcbnew.F_Fab if f.GetLayer() == pcbnew.F_Cu else pcbnew.B_Fab)
    sides = {s: Side(b, s, X0, OX, OY) for s in "FB"}
    for s in sides.values():
        s.prepare()
    miss, under, n = [], [], 0

    def go(side, s, *a, what, ref, **kw):
        nonlocal n
        n += 1
        if a[3] is None:        # 몸체 밖이 안 되면 자기 몸체 밑 (단 뒤에는 안 보임)
            a = (*a[:3], False)
            if sides[side].put(s, *a, **kw):
                return
            a = (*a[:3], True)
            if sides[side].put(s, *a, **kw):
                under.append((ref, s))
                return
        elif sides[side].put(s, *a, **kw):
            return
        miss.append((what, ref, s))

    def pos(s, p):
        q = s.bb(p.GetBoundingBox())
        return (q[0] + q[2]) / 2, (q[1] + q[3]) / 2

    info = []
    for ref, d in silk_data.D.items():
        f = fps[ref]
        side = "F" if f.GetLayer() == pcbnew.F_Cu else "B"
        s = sides[side]
        k, rs = s.box[ref]
        info.append((ref, d, f, side, s, k, ((rs[0][0] + rs[-1][2]) / 2, (rs[0][1] + rs[-1][3]) / 2), rs))
    info.sort(key=lambda t: sum((r[2] - r[0]) * (r[3] - r[1]) for r in t[7]))
    half = lambda rs: max(max(r[2] - r[0], r[3] - r[1]) for r in rs) / 2  # noqa: E731
    bodyless = ("LINKED", "OPEN", "HOLES")
    go("B", "TRIAL - DO NOT ORDER", (35, 70), 0, 40, False, what="보드", ref="-", rots=(0,))
    go("F", "TRIAL - DO NOT ORDER", (35, 18), 0, 40, False, what="보드", ref="-", rots=(0,))
    for ref, d, f, side, s, k, c, rs in info:
        pads = {}
        for p in f.Pads():
            if p.GetNumber() not in ("", "MP"):
                pads.setdefault(p.GetNumber(), pos(s, p))
        pol = d["pol"]
        if pol in ("+", "K BAR", "DOT 1", "SQ 1"):
            num, ch = {"+": ("1", "+"), "K BAR": ("1", "K"), "DOT 1": ("1", "1"), "SQ 1": ("1", "1")}[pol]
            others = [v for q, v in pads.items() if q != num]
            if ref not in LIB_PLUS and not (pol in ("DOT 1", "SQ 1") and "1=" in d["pin"]):
                go(side, ch, pads[num], k, 2.6, None, near=others, what="극성", ref=ref, rots=(0,))
    for ref, d, f, side, s, k, c, rs in info:
        go(side, ref, c, k, half(rs) + 2.0, None, what="이름", ref=ref)
    for ref, d, f, side, s, k, c, rs in info:
        pads = {}
        for p in f.Pads():
            if p.GetNumber() not in ("", "MP"):
                pads.setdefault(p.GetNumber(), pos(s, p))
        pol = d["pol"]
        for t in d["pin"].split():
            num, nm = t.split("=")
            go(side, nm, pads[num], k, 2.4, False, near=[v for q, v in pads.items() if q != num], what="핀 이름", ref=ref)
        if pol == "USB <":
            go(side, "USB <", (2, 21.5), 0, 6, False, what="극성", ref=ref, rots=(0,))
    for what, key, deep in (("경고", "warn", False), ("비움", "empty", True), ("값", "val", True)):
        for ref, d, f, side, s, k, c, rs in info:
            if d[key]:
                go(side, d[key], c, k, half(rs) + 2.0, deep or d["empty"] in bodyless, what=what, ref=ref)
    for sd, t, *_ in silk_data.BOARD:
        if "외곽선" in t:
            continue
        for q in sd.split():
            tt = t.replace("FRONT / BACK", "FRONT" if q == "F" else "BACK")
            at = {"ANTENNA - NO METAL": (46.5, 21.5), "SEN68/63C ON REAR WALL": (37, 60), "USB <": (2, 21.5)}.get(t, (25, 43))
            if t != "USB <":
                go(q, tt, at, 0, 45, False, what="보드", ref="-")
    clip(b)
    return n, miss, under


def clip(b, gap=0.15, step=0.1):
    """부품 외곽 인쇄 (선·사각형·원)에서 구멍·패드·글자·다른 부품 인쇄와 겹치는 토막을 지움.
    제조사는 패드 위 인쇄를 깎아 버리므로 미리 자르고, 겹친 인쇄는 못 읽으므로 뒤에 그린 것을 끊음."""
    T, F = pcbnew.ToMM, pcbnew.FromMM
    pads = [p for f in b.GetFootprints() for p in f.Pads()]
    texts = {la: [] for la in (pcbnew.F_SilkS, pcbnew.B_SilkS)}
    for it in b.GetDrawings():
        if it.GetClass() == "PCB_TEXT" and it.GetLayer() in texts:
            texts[it.GetLayer()].append(it.GetBoundingBox())
    kept = {la: [] for la in texts}     # (부품, x0, y0, x1, y1, 반폭)
    import gen_concept as g
    nx0, ny0, nx1, ny1 = g.ANT_CUT      # 안테나 밑 전 따냄 자리 (앞에서 본 좌표) → 판 좌표. 부품 실크 선도 자름
    notch = (50 + nx0, 140 - ny1, 50 + nx1 + 1, 140 - ny0)
    cut = 0
    for f in b.GetFootprints():
        for it in list(f.GraphicalItems()):
            la = it.GetLayer()
            if la not in texts or it.GetClass() != "PCB_SHAPE":
                continue
            sh, w = it.GetShape(), T(it.GetWidth())
            if sh == pcbnew.SHAPE_T_SEGMENT:
                pts = [(it.GetStart(), it.GetEnd())]
            elif sh == pcbnew.SHAPE_T_RECTANGLE:
                c = it.GetRectCorners()
                pts = [(c[i], c[(i + 1) % 4]) for i in range(4)]
            elif sh == pcbnew.SHAPE_T_CIRCLE:
                ce, r = it.GetCenter(), it.GetRadius()
                q = [pcbnew.VECTOR2I(int(ce.x + r * math.cos(k * math.pi / 24)), int(ce.y + r * math.sin(k * math.pi / 24))) for k in range(49)]
                pts = list(zip(q, q[1:]))
            else:
                continue
            new, bad = [], False
            for a, c in pts:
                n = max(1, int(math.hypot(T(c.x - a.x), T(c.y - a.y)) / step))
                run = None
                for i in range(n + 1):
                    p = pcbnew.VECTOR2I(int(a.x + (c.x - a.x) * i / n), int(a.y + (c.y - a.y) * i / n))
                    clear = F(w / 2 + gap)
                    ok = not any(pd.GetEffectiveShape(pcbnew.F_Cu if pd.IsOnLayer(pcbnew.F_Cu) or pd.GetAttribute() != pcbnew.PAD_ATTRIB_SMD else pcbnew.B_Cu).Collide(p, clear)
                                 for pd in pads if (pd.GetAttribute() != pcbnew.PAD_ATTRIB_SMD or pd.IsOnLayer(pcbnew.F_Cu if la == pcbnew.F_SilkS else pcbnew.B_Cu)) and pd.GetBoundingBox().GetInflated(clear).Contains(p))
                    ok = ok and not any(t.GetInflated(clear).Contains(p) for t in texts[la])
                    e = w / 2 + gap
                    ok = ok and not (notch[0] - e < T(p.x) < notch[2] + e and notch[1] - e < T(p.y) < notch[3] + e)
                    ok = ok and not any(r != f.GetReference() and math.hypot(T(p.x) - x, T(p.y) - y) < w / 2 + hw + gap for r, x, y, hw in kept[la])
                    if ok:
                        run = (run[0], p) if run else (p, p)
                    else:
                        bad = True
                        if run:
                            new.append(run)
                        run = None
                if run:
                    new.append(run)
            if not bad:
                for a, c in pts:
                    for i in range(0, 11):
                        p = (a.x + (c.x - a.x) * i / 10, a.y + (c.y - a.y) * i / 10)
                        kept[la].append((f.GetReference(), T(p[0]), T(p[1]), w / 2))
                continue
            f.Remove(it)
            cut += 1
            for a, c in new:
                if a == c:
                    continue
                s = pcbnew.PCB_SHAPE(f)
                s.SetShape(pcbnew.SHAPE_T_SEGMENT), s.SetStart(a), s.SetEnd(c), s.SetLayer(la), s.SetWidth(it.GetWidth())
                f.Add(s)
                for i in range(0, 11):
                    kept[la].append((f.GetReference(), T(a.x + (c.x - a.x) * i / 10), T(a.y + (c.y - a.y) * i / 10), w / 2))
    return cut
