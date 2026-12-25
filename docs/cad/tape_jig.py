# -*- coding: utf-8 -*-
"""테이프 힌지 지그 (생성기 3df69bc jig_pieces, 2026-12-13 사용자): 판1·판2·판3을 부품면 위로 펼친 상태 + 지그 4개.

- 펼침 = 접힌 상태에서 테이프 힌지 1 (판1 오른쪽 옆면 ↔ 판2)·테이프 힌지 2 (판2 왼쪽 옆면 ↔ 판3)를 Y축으로 180° 돌림 (곧은 축 근사).
  펼친 간격 (판 실제 옆면 사이) = 생성기 JIG_G1 (2 × TP)·JIG_G2 (GAP2) → 세 판이 판1 면 (Z_P1 … Z_P1 + TP)에 나란히, 부품면 = −Z.
- 지그 = 생성기 자를 선 → 바깥선 −OUT_SHRINK (실제). 지그 x = 왼쪽 판 실제 옆면 (기준면), y = 케이스 Y (생성기 tape-jig.svg와 같음).
- 판 옆면 실제 = IW − 보정 (실제 모양 OUT_SHRINK, 완성 크기 0).
"""
import build123d as bd
import shapely
from shapely.geometry import Polygon

import case_model as cm

P2_FIX = {"판2", "ZE07-CO", "SCD41", "SCD41 받침 (3T × 4)"}
P3_FIX = {"판3", "SEN68", "SHT45", "SEN6x 브레이크아웃", "QT① 플러그", "QT② 플러그", "GH 플러그·선"}


def fold_side(it, g):
    """패널 어셈블리 부품이 어느 판에 붙나: None (판1·격벽·레인 …) | "p2" | "p3" | "hinge" (테이프 힌지 천 테이프)."""
    n = it.name
    if it.group != "bundle":
        return None
    if n.startswith("테이프 힌지"):
        return "hinge"
    if n in P2_FIX or n.startswith("ZE07 "):
        return "p2"
    if n in P3_FIX or cm.on_p3(n):
        return "p3"
    ks = {p[7]: p[0] for p in g.PARTS}
    if n in ks:
        return {"P2": "p2", "P3": "p3"}.get(ks[n])
    if it.kind == "tape":
        bb = it.shape.bounding_box()
        zc = (bb.min.Z + bb.max.Z) / 2
        if g.Z_P2B - 0.01 <= zc <= g.Z_P2B + 2:
            return "p2"
        if g.Z_P3 - 2 <= zc <= g.Z_P3 + 0.01:
            return "p3"
    return None


def frame(g, mode="real"):
    """펼침 축·지그 자리 → dict. xc·zc = 돌리는 축 (Y 방향), j1·j2 = 지그 x 0 의 X (왼쪽 판 실제 옆면)."""
    s = g.OUT_SHRINK if mode == "real" else 0.0
    g1, g2 = g.JIG_G1, g.JIG_G2
    xr1 = g.IW - s                    # 판1 오른쪽 옆면 (실제)
    xc1, zc1 = xr1 + g1 / 2, g.Z_P1 + g.TP
    xc2, zc2 = s - g2 / 2, (g.Z_P2B + g.Z_P3) / 2   # 판3 왼쪽 옆면 (s) → 판2 왼쪽 옆면 − g2 (접힌 판2 좌표)
    return {"xc1": xc1, "zc1": zc1, "xc2": xc2, "zc2": zc2, "j1": xr1, "j2": 2 * xc1 - s,
            "z0": g.Z_P1, "t": g.TP, "g1": g1, "g2": g2, "s": s,
            "x_max": 2 * xc1 - 2 * xc2 + g.IW - s}   # 펼친 판3 오른쪽 옆면


def jig_polys(g):
    """→ [(이름, 실제 모양 shapely, "J1"|"J2")] 지그 좌표."""
    out = []
    for n, pth, _h, _w in g.jig_pieces():
        p = Polygon(g.path_flat(pth)).buffer(-g.OUT_SHRINK, join_style=2)
        out.append((n, p, "J1" if "J1" in n else "J2"))
    return out


def rot_y(xc, zc):
    return bd.Pos(xc, 0, zc) * bd.Rot(0, 180, 0) * bd.Pos(-xc, 0, -zc)


def flat_items(items, g, mode="real"):
    """펼친 상태 [(이름, 모양, 쪽)] (테이프 힌지 뺌) + 지그 [(이름, 모양)]."""
    f = frame(g, mode)
    l1, l2 = rot_y(f["xc1"], f["zc1"]), rot_y(f["xc2"], f["zc2"])
    out = []
    for it in items:
        sd = fold_side(it, g)
        if it.group != "bundle" or sd == "hinge":
            continue
        loc = l1 if sd == "p2" else (l1 * l2 if sd == "p3" else None)
        out.append((it.name, loc * it.shape if loc else it.shape, sd))
    jigs = []
    for n, p, h in jig_polys(g):
        ox = f["j1"] if h == "J1" else f["j2"]
        jigs.append((n, cm.extrude_poly(p, f["t"], bd.Plane((ox, 0, f["z0"]), x_dir=(1, 0, 0), z_dir=(0, 0, 1)))))
    return out, jigs


def check(items, g, mode, overlap):
    """지그 ↔ 펼친 패널 어셈블리: 겹침 (overlap 함수 = check_assembly.overlap) + 판까지 거리 (기준면 맞닿음 확인).
    → {"hits": {(지그, 부품): overlap}, "dist": {(지그, 판): 거리}}"""
    flat, jigs = flat_items(items, g, mode)
    hits, dist = {}, {}
    for jn, js in jigs:
        jb = js.bounding_box()
        for n, s, _sd in flat:
            sb = s.bounding_box()
            if (jb.min.X > sb.max.X + 0.5 or sb.min.X > jb.max.X + 0.5 or jb.min.Y > sb.max.Y + 0.5 or sb.min.Y > jb.max.Y + 0.5
                    or jb.min.Z > sb.max.Z + 0.5 or sb.min.Z > jb.max.Z + 0.5):
                continue
            o = overlap(js, s)
            if o:
                hits[(jn, n)] = o
            if n in ("판1", "판2", "판3"):
                dist[(jn, n)] = js.distance_to(s)
    return {"hits": hits, "dist": dist}
