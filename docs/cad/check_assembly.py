# -*- coding: utf-8 -*-
"""케이스 3D 조립 + 조립 경로 간섭 검사.

실행 (docs/cad 에서):  uv run python check_assembly.py [--rev HEAD | --gen 경로] [--drawn] [--no-render] [--jumper]
  --rev   생성기를 꺼낼 git 커밋 (기본 HEAD). --gen 경로 = 그 파일을 그대로 (작업 트리 판 확인용)
  --drawn 가공 보정 없이 자를 선 그대로 (기본은 보정 후 실제 모양)
  --master 판 = case_master.py 완성 크기 (설계 의도, 가공 보정 없음; master 전환 확인용)
  --jumper TFT 핀헤더에 듀폰 점퍼 (긴 핀 + 하우징·선 PCB 뒤 JUMPER_Z) 를 꽂는 조립으로 검사 (기본 = 생성기 TFT_JUMPER 값)
출력: case_v2.step (조립, 부품 이름·색), stl/*.stl (부품별, git 안 올림), render/*.png, 결과 → result.md, 표준 출력
"""
import argparse
import itertools
import math
import os
import sys
import time

import build123d as bd

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import case_model as cm   # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
VOL_TOL = 0.01      # mm³ 이하 = 맞닿음 (겹침 아님)
DEPTH_TOL = 0.02    # 겹친 덩어리 가장 얇은 치수 이하 = 맞닿음
CORNER = 0.8        # 모서리 눌림 판정: 조각 두 치수 ≤ 이 값
FACE = 0.3          # 면 끼임 판정: 가장 얇은 치수 ≤ 이 값
STEP = 0.5          # 경로 나눔 (mm)
HOLDS = {"bundle": [1]}   # 뷰어 애니메이션이 잠깐 멈추는 경로 점 (패널 어셈블리: 걸림 탭이 옆벽 위 끝에 얹힌 자리 = 손으로 멈추는 곳, PM 2026-12-12)
BUNDLE_BACK = 0.5   # 패널 어셈블리를 뒤로 띄워 내리는 최소 거리 (실제 = 막는 부품이 핀 끝을 0.5 넘게 피하는 계산값, 사용자 2026-12-12)


def bbox(s):
    b = s.bounding_box()
    return (b.min.X, b.min.Y, b.min.Z, b.max.X, b.max.Y, b.max.Z)


def bb_hit(a, b, d=(0, 0, 0), tol=0.01):
    return all(a[i] + d[i] < b[i + 3] + tol and b[i] < a[i + 3] + d[i] + tol for i in range(3))


def _obb(s):
    b = s.bounding_box(optimal=True)
    return b


def overlap(sa, sb):
    """두 모양 교차 → (부피, 가장 얇은 치수, 가운데 점, 자리 글, 종류) 또는 None.
    종류: "모서리" = 덩어리마다 두 치수 ≤ CORNER (모서리 선을 따라 가는 가는 조각: 끼우는 판 모서리가 둥근 홈 끝·구멍 모서리를 누름),
          "면" = 한 치수만 얇음 (≤ FACE, 면끼리 끼임), "부피" = 그보다 두꺼움 (실제 간섭)."""
    try:
        x = sa.intersect(sb)
    except Exception as e:   # OCC 불리언 실패
        return (-1.0, 0.0, None, f"불리언 실패 {e}", "오류")
    if x is None:
        return None
    sols = [s for s in (x.solids() if hasattr(x, "solids") else []) if s.volume > 1e-6]
    if not sols:
        return None
    v = sum(s.volume for s in sols)
    if v <= VOL_TOL:
        return None
    dims = []
    for s in sols:
        b = _obb(s)
        dims.append(sorted((b.size.X, b.size.Y, b.size.Z)))
    depth = max(d[0] for d in dims)
    if depth <= DEPTH_TOL:
        return None
    kind = "모서리" if all(d[1] <= CORNER for d in dims) else ("면" if depth <= FACE else "부피")
    b = bd.Compound(sols).bounding_box(optimal=True)
    return (v, depth, (b.center().X, b.center().Y, b.center().Z),
            f"X {b.min.X:.2f}~{b.max.X:.2f} Y {b.min.Y:.2f}~{b.max.Y:.2f} Z {b.min.Z:.2f}~{b.max.Z:.2f}", kind)


def final_check(items):
    res = []
    bbs = [bbox(i.shape) for i in items]
    for (i, a), (j, b) in itertools.combinations(enumerate(items), 2):
        if not bb_hit(bbs[i], bbs[j]):
            continue
        o = overlap(a.shape, b.shape)
        if o:
            res.append((a, b, o, cm.intended(a, b)))
    return res


def samples(path):
    """path = [벡터, ...] (꺾은선) → STEP 간격 점."""
    pts = [path[0]]
    for p, q in zip(path, path[1:]):
        L = math.dist(p, q)
        n = max(1, math.ceil(L / STEP))
        pts += [tuple(p[k] + (q[k] - p[k]) * i / n for k in range(3)) for i in range(1, n + 1)]
    return pts


def path_check(moving, static, path):
    """움직이는 덩어리를 path 따라 STEP 간격으로 옮기며 이미 있는 것과 교차. → {(움직, 고정): (최대 부피, 깊이, 첫 위치, 최악 위치, 자리)}"""
    sb = [bbox(s.shape) for s in static]
    mb = [bbox(m.shape) for m in moving]
    hits = {}
    for d in samples(path):
        for mi, m in enumerate(moving):
            moved = None
            for si, s in enumerate(static):
                if not bb_hit(mb[mi], sb[si], d):
                    continue
                if moved is None:
                    moved = bd.Pos(*d) * m.shape
                o = overlap(moved, s.shape)
                if not o:
                    continue
                if cm.intended(m, s):
                    continue
                k = (m.name, s.name)
                if k not in hits:
                    hits[k] = [o[0], o[1], d, d, o[3], o[4]]
                elif o[0] > hits[k][0]:
                    hits[k][0], hits[k][1], hits[k][3], hits[k][4], hits[k][5] = o[0], max(o[1], hits[k][1]), d, o[3], o[4]
    return hits


def fold_check(items, g, angles=range(5, 176, 5)):
    """테이프 힌지 2 (판2–판3) 접기 근사: 판3 + 판3 부품을 판 왼쪽 가장자리 (X 0, Z 판2 뒷면~판3 앞면 가운데) Y축으로 돌림.
    0° = 접힌 상태, 180° = 펼침. 판2 + 판2 부품과 교차. 천 테이프 힌지이라 실제 회전축은 움직임 → 근사."""
    p3 = [i for i in items if cm.on_p3(i.name) or (i.kind == "tape" and ("SEN68" in i.name or "SHT45" in i.name))]
    p2_names = {"판2", "ZE07-CO", "SCD41", "SCD41 받침 (3T × 4)"}
    p2 = [i for i in items if i.name in p2_names or i.name.startswith("ZE07 ") or (i.kind == "tape" and "SCD41" in i.name)]
    zc = (g.Z_P2B + g.Z_P3) / 2
    hits = {}
    for a in angles:
        # Y축 기준 회전: 판3 이 −X 쪽으로 펼쳐지게 (오른손 법칙 +Y 축, +a 는 Z → X 방향) → −a
        loc = bd.Pos(0, 0, zc) * bd.Rot(0, -a, 0) * bd.Pos(0, 0, -zc)
        for m in p3:
            ms = loc * m.shape
            mbb = bbox(ms)
            for s in p2:
                if m.kind == "panel" and s.kind == "panel":   # 판3 ↔ 판2 는 테이프 힌지 클리어런스라 근사 회전축에서 뺌
                    continue
                if not bb_hit(mbb, bbox(s.shape)):
                    continue
                o = overlap(ms, s.shape)
                if o:
                    k = (m.name, s.name)
                    if k not in hits or o[0] > hits[k][0]:
                        hits[k] = (o[0], o[1], a, o[3], o[4])
    return hits


def p1_real_clear(items, g):
    """판1 실물 (생성기 a48b5cd: 브레드보드·HW-764·470µF) 거리·겹침 부피. 브레드보드 ↔ 지지판·격벽은 0 (사용자 받아들임 / 사진 ±2)."""
    by = {i.name: i for i in items}
    out = {}
    pairs = [("레인 브레드보드", n) for n in ("TFT", "보강판", "격벽", "NodeMCU-32S", "AMS1117 (세움)")] + \
            [(f"{g.CAP_UF}µF 3.3V", n) for n in ("TFT", "보강판", "AMS1117 (세움)", "판2", "격벽")] + [("AMS1117 (세움)", "TFT"), ("AMS1117 (세움)", "보강판")]
    for a, b in pairs:
        A = by.get(a)
        Bs = [i for i in items if i.name == b or (b in ("TFT", "보강판") and i.group == "plate" and i.kind == "panel" and b in i.name)]
        for B in Bs:
            if A is None:
                continue
            d = A.shape.distance_to(B.shape)
            x = A.shape.intersect(B.shape) if d < 1e-6 else None
            v = 0.0 if x is None else (sum(q.volume for q in x) if isinstance(x, (list, tuple)) or hasattr(x, "__iter__") and not hasattr(x, "volume") else x.volume)
            out[f"{a} ↔ {B.name}"] = (d, f"겹침 부피 {v:.3f} mm³")
    return out


def pen_offsets(g):
    """[(이름, 오른쪽 펜에서 옮길 X)]: 펜은 하나 (오른쪽 PEN_XZ에 그림), 왼쪽 구멍은 X만 옮김 (생성기 PEN_XZ_L = 거울 자리, Z 같음)."""
    if not hasattr(g, "PEN_XZ"):
        return []
    spots = getattr(g, "PEN_SPOTS", (("오른쪽", g.PEN_XZ),))
    return [(nm, xz[0] - g.PEN_XZ[0], xz[1] - g.PEN_XZ[1]) for nm, xz in spots]


def pen_steps(g):
    """조립 8 (왼쪽 구멍, 참고 '*') · 9 (오른쪽 구멍 = 그림의 자리). 구멍이 하나면 8만."""
    sp = pen_offsets(g)
    if not sp:
        return []
    memo = "몸통 Ø3.5가 구멍 Ø3.6을 지나 화면 {s} 틈으로, 돌기 (+0.25)는 구멍을 살짝 눌러 지남, 머리가 뚜껑 윗면에 걸림"
    if len(sp) == 1:
        return [("8 터치펜: 뚜껑 구멍으로 위에서 꽂음", "pen", [(0, 80, 0), (0, 0, 0)], memo.format(s="오른쪽"))]
    out = []
    for k, (nm, dx, dz) in enumerate(sorted(sp, key=lambda t: t[0] == "오른쪽")):
        last = nm == "오른쪽"
        out.append((f"{8 + k} 터치펜: {nm} 구멍으로 위에서 꽂음" + ("" if last else " (펜은 하나, 양쪽 다 꽂히는지)"), "pen" if last else "pen*",
                    [(dx, 80, dz), (dx, 0, dz)], memo.format(s=nm)))
    return out


def pen_clear(items, g):
    """터치펜 몸통 ↔ 둘레 부품 거리 (최종, 생성기 pen_check 틈과 비교) + 머리 ↔ 뚜껑. {이름: (거리, 메모)}"""
    by = {i.name: i for i in items}
    out = {}
    for nm, dx, dz in pen_offsets(g):
        body = bd.Pos(dx, 0, dz) * by["터치펜 몸통"].shape
        near = []
        for i in items:
            if i.group == "pen":
                continue
            d = body.distance_to(i.shape)
            if d < 3.0:
                near.append((d, i.name))
        out.update({f"{nm} 몸통 ↔ {n}": (d, "3D 최소 거리") for d, n in sorted(near)[:8]})
    out["촉 Y"] = (g.IH + g.TW - g.PEN_HEAD[1], "바닥 윗면 Y 0부터")
    for k, (ok, txt) in enumerate(g.pen_check() if hasattr(g, "pen_check") else []):
        out[f"생성기 pen_check {k + 1}"] = (1.0 if ok else 0.0, txt)
    out["머리 ↔ 뚜껑 윗면"] = (by["터치펜 머리"].shape.distance_to(by["뚜껑"].shape), "0 = 걸림")
    return out


def solder_clear(items, g):
    """직접 납땜 TFT 거리: 지지판 홈 ↔ 위로 나간 선 (PLATE_DROP 높이로 지날 때), 판1 ↔ 선 다발 (최종), 납땜 돌기 ↔ 앞벽."""
    by = {i.name: i for i in items}
    plate = by["TFT"] if "TFT" in by else next(i for i in items if i.group == "plate" and i.kind == "panel")
    pth, _up, dz_low = solder_plate_path(g)
    riser = cm.tft_riser(g, g.IH + 30)
    out = {}
    # 지지판을 PLATE_DROP 높이로 앞으로 미는 구간 (dz_low → 0): 홈 바닥·옆 ↔ 위로 나간 선
    best = (99.0, "")
    for t in [k / 10 for k in range(11)]:
        d = bd.Pos(0, g.PLATE_DROP, dz_low * (1 - t)) * plate.shape
        dd = d.distance_to(riser)
        best = min(best, (dd, f"앞으로 미는 중 {t:.1f}"))
    out["지지판 홈 ↔ 위로 나간 선 (PLATE_DROP 높이로 미는 동안)"] = best
    d = bd.Pos(0, g.PLATE_DROP, 0) * plate.shape
    out["지지판 다 민 뒤 (내리기 전) 홈 ↔ 선 다발"] = (d.distance_to(by["TFT 선 다발"].shape), "PLATE_DROP 높이")
    x0s, x1s = g.PIN_SLOT[0], g.PIN_SLOT[1]
    xs0, xs1 = g._hc - 6.5 * 2.54, g._hc + 6.5 * 2.54
    out["지지판 홈 옆 ↔ 끝 선 (홈 도면 폭 기준)"] = (min(xs0 - g.WIRE_D / 2 - x0s, x1s - xs1 - g.WIRE_D / 2), f"홈 X {x0s:.2f}~{x1s:.2f}")
    out["지지판 홈 바닥 (PLATE_DROP 높이) ↔ 선 다발 아래 (도면 값)"] = (g.TFT_BUNDLE[0] - (g.PIN_SLOT[2] + g.PLATE_DROP), "도면 홈 바닥")
    out["최종 지지판 ↔ 선 다발"] = (plate.shape.distance_to(by["TFT 선 다발"].shape), "최종")
    p1 = [i for i in items if i.group == "bundle" and i.kind not in ("tape",)]
    out["판1 부품·판 ↔ 선 다발 (최종)"] = min((i.shape.distance_to(by["TFT 선 다발"].shape), i.name) for i in p1)
    # 패널 어셈블리를 곧게 내리는 동안 (단계 4, Y 110 → 0): 판1 앞쪽 부품 (브레드보드·꽂힌 듀폰·HW-764·캡·격벽) ↔ 선 다발 (생성기 a48b5cd 도면 0.5)
    front = [i for i in p1 if i.name.startswith(("레인", "AMS", "격벽", f"{g.CAP_UF}µF"))]
    best = (99.0, "", 0.0)
    for dy in [k * 1.0 for k in range(0, 111, 2)]:
        for i in front:
            d = (bd.Pos(0, dy, 0) * i.shape).distance_to(by["TFT 선 다발"].shape)
            if d < best[0]:
                best = (d, i.name, dy)
    out["패널 어셈블리 내리는 동안 판1 앞쪽 부품 ↔ 선 다발"] = (best[0], f"{best[1]}, 위 {best[2]:g}")
    fw = [i for i in items if i.name == "앞벽"]
    out["납땜 돌기 ↔ 앞벽"] = min((b.shape.distance_to(fw[0].shape), b.name) for b in items if b.name.startswith("TFT 납땜 돌기"))
    out["TFT PCB 앞면 ↔ 앞벽"] = (by["TFT PCB"].shape.distance_to(fw[0].shape), "테이프 두께")
    return out


def fold_min(items, g, angles=range(0, 91, 5)):
    """접는 동안 판3 부품 (판·테이프 빼고) ↔ 판2 부품 (판·테이프 빼고) 최소 거리. 0° = 접힌 상태, fold_check와 같은 근사 회전축."""
    p3 = [i for i in items if cm.on_p3(i.name) and i.kind not in ("panel", "tape")]
    p2 = [i for i in items if (i.name in ("ZE07-CO", "SCD41", "SCD41 받침 (3T × 4)") or i.name.startswith("ZE07 ")) and i.kind != "tape"]
    zc = (g.Z_P2B + g.Z_P3) / 2
    best = (99.0, "", "", 0)
    for a in angles:
        loc = bd.Pos(0, 0, zc) * bd.Rot(0, -a, 0) * bd.Pos(0, 0, -zc)
        for m in p3:
            ms = loc * m.shape
            for s_ in p2:
                d = ms.distance_to(s_.shape)
                if d < best[0]:
                    best = (d, m.name, s_.name, a)
    return best


def jumper_park(g):
    """TFT 점퍼 하우징 T01~T14가 패널 어셈블리와 함께 내려올 때 (선 다른 끝은 NodeMCU·레인에 납땜) 늘어진 자리 → 최종 자리에서 떨어진 거리.
    격벽 왼쪽 통로 위, 상자 위 끝 위에 4개씩 모아 듦 (사용자 2026-12-12 "폴드판 어셈블리가 내려올 때 달린 채로"). → [(dx, dy, dz)] 14개"""
    hx = g.TFT_X0 + g.TFT_W / 2
    pr = g._pin_row
    dzp = g.PIN_FULL + 0.5                      # 핀 끝 + 0.5 뒤 (단계 5에서 곧게 내려 앞으로 꽂음)
    out = []
    for k in range(14):
        x = hx - 6.5 * 2.54 + k * 2.54
        px = 2.0 + (k % 4) * (g.DUPONT_W + 0.4) + g.DUPONT_W / 2
        py = g.IH + 3.0 + (k // 4) * (g.DUPONT_W + 0.6) + g.DUPONT_W / 2
        out.append((round(px - x, 3), round(py - pr, 3), dzp))
    return out


def jumper_paths(g):
    """단계 5 하우징마다 경로: 늘어진 자리 → 지지판 홈 위 (같은 높이) → 내림 → 앞으로 꽂음."""
    return [[p, (0.0, p[1], p[2]), (0.0, 0.0, p[2]), (0.0, 0.0, 0.0)] for p in jumper_park(g)]


class Moved:
    """검사용: 부품을 고정 거리 옮긴 사본 (이름에 표시)."""
    def __init__(self, it, d, tag):
        self.name, self.group, self.kind, self.color = f"{it.name} ({tag})", it.group, it.kind, it.color
        self.shape = bd.Pos(*d) * it.shape
        self.poly = self.plane = self.thick = None


def _resample(pts, step=0.5):
    out = [pts[0]]
    for p, q in zip(pts, pts[1:]):
        n = max(1, math.ceil(math.dist(p, q) / step))
        out += [[p[k] + (q[k] - p[k]) * i / n for k in range(3)] for i in range(1, n + 1)]
    return out


def wire_path_check(g, static, path, jumper):
    """패널 어셈블리에 납땜된 선 (생성기 배선, QT 케이블) + 늘어진 TFT 점퍼 선 (선 중심 꺾은선, 반지름 r)을
    path 따라 옮기며 이미 있는 것 (상자·TFT·지지판)과 닿는지. → {(선, 부품): (반지름 안 깊이, 처음 위치)}"""
    import numpy as np
    import export_viewer as ev
    W = ev.wires3d(g)
    D = np.array(samples(path))                                   # (M, 3)
    sb = [(s, np.array(bbox(s.shape)[:3]), np.array(bbox(s.shape)[3:])) for s in static]
    hits = {}
    for w in W:
        if (w.get("hid") and not jumper) or w.get("solder"):   # 직접 납땜 TFT 선은 TFT ↔ 판1 사이 늘어지는 선 → 패널 어셈블리와 같이 못 옮김
            continue
        P = np.array(_resample(w.get("park") or w["pts"]))     # (N, 3)
        r = w["r"]
        for s, lo, hi in sb:
            A = P[None, :, :] + D[:, None, :]                      # (M, N, 3)
            inb = np.all((A > lo - r) & (A < hi + r), axis=2)
            idx = np.argwhere(inb)
            if not len(idx):
                continue
            step = max(1, len(idx) // 150)
            for mi, ni in idx[::step]:
                q = bd.Vector(*A[mi, ni])
                dist = s.shape.distance_to(q)
                if dist < r - 0.05:
                    k = (w["id"], s.name)
                    if k not in hits or r - dist > hits[k][0]:
                        hits[k] = (r - dist, tuple(D[mi]))
    return hits


def solder_plate_path(g):
    """직접 납땜 TFT의 지지판 경로 (생성기 tft_solder_check ①): 열린 뒷면 뒤에서 up 들고 앞으로 → 첫 옆벽 뚜껑 탭 앞에서 PLATE_DROP 높이 → 끝까지 앞으로 → 내림."""
    up = g.TW + 0.2 + g.PLATE_DROP
    lid_tab = min(z0 for z0, _z1 in g.FJ_SIDE_LID if z0 > g.Z_PLATE_F)
    dz_low = lid_tab - 0.1 - g.TP - g.Z_PLATE_F           # 이 앞에서만 낮춤 (지지판 앞면 Z = z_low)
    dz0 = g.Z_P3 + g.TP + 5.0 - g.Z_PLATE_F               # 시작: 지지판 앞면이 뒷면 (판3 자리) 밖 5
    return [(0, up, dz0), (0, up, dz_low), (0, g.PLATE_DROP, dz_low), (0, g.PLATE_DROP, 0), (0, 0, 0)], up, dz_low


def solder_steps(g):
    """생성기 238e0d6 (사용자 2026-12-26 TFT 핀헤더 뽑고 연선 직접 납땜): TFT와 판1이 선으로 이어진 채 조립."""
    pth, up, dz_low = solder_plate_path(g)
    return [
        ("1 상자 (앞벽·옆벽·바닥 접착)", "box", None, "핑거 조인트 끼워 접착. 경로 검사 없음 (최종 겹침만)"),
        ("2 TFT (선이 판1과 이어진 채): 위에서 내려 유리를 개구부에 (앞으로 3.5)", "tft",
         [(0, 100, g.GLASS_IN + 0.5), (0, 0, g.GLASS_IN + 0.5), (0, 0, 0)], f"패널 어셈블리는 상자 위에 들고 있음. 유리 앞면을 앞벽 안쪽 0.5 뒤에서 내림 → 앞으로 {g.GLASS_IN + 0.5:g}"),
        (f"3 지지판: 열린 뒷면에서 {up:.1f} 들고 앞으로 → {g.PLATE_DROP:g} 높이로 끝까지 → 내림", "plate", pth,
         f"선 다발이 TFT에서 위로 나가 있어 위에서 못 내림 → 뒤에서. 지지판 앞면 Z {g.Z_PLATE_F + dz_low:.1f}부터 {g.PLATE_DROP:g} 높이 (생성기 tft_solder_check ①). 위로 나간 선은 홈 안"),
        ("4 패널 어셈블리: 위에서 곧게 내림", "bundle", [(0, 110, 0), (0, 0, 0)], "핀이 없어 띄우지 않고 곧게 (~~뒤로 띄워 내리다가 앞으로~~)"),
        ("5 남는 TFT 선을 격벽 왼쪽 통로에 접어 넣음", None, None, "두 고정 사이 남는 선 (생성기 TFT_FREE) — 늘어지는 선이라 모양 없음, 검사 없음"),
        ("6 뚜껑: 위에서 내림", "lid", [(0, 40, 0), (0, 0, 0)], "노치는 위로 열림, 판 탭·옆벽·앞벽 탭이 뚜껑 슬롯·노치로"),
        ("7 USB-C 플러그: 왼쪽 옆벽 구멍으로", "usb", [(-30, 0, 0), (0, 0, 0)], "몸통 앞 끝 = 리셉터클 입구 (리셉터클 안 금속판, 검사 뺌)"),
        *pen_steps(g)]


def assembly_steps(g, groups, jumper):
    """조립 순서 단계 → ([(제목, 그룹, 경로 [(dx, dy, dz) …] | None, 메모)], 패널 어셈블리 뒤로 물리는 거리).
    경로 = 움직이는 그룹의 최종 자리에서 떨어진 거리, 마지막은 (0, 0, 0). 그룹 끝 '*' = 참고 경로 (조립 순서 아님)."""
    dz_plate = g.Z_PIN_B + 0.5 - g.Z_PLATE_F
    z_hdr = g.Z_TFT_BACK + g.TFT_HDR_H
    if jumper:
        dz_plate = z_hdr + g.PIN_FULL + 0.5 - g.Z_PLATE_F
    if getattr(g, "TFT_SOLDER", False):
        return solder_steps(g), 0.0
    steps = [
        ("1 상자 (앞벽·옆벽·바닥 접착)", "box", None, "핑거 조인트 끼워 접착. 경로 검사 없음 (최종 겹침만)"),
        ("2 TFT: 위에서 내려 유리를 개구부에 (앞으로 3.5)", "tft",
         [(0, 100, g.GLASS_IN + 0.5), (0, 0, g.GLASS_IN + 0.5), (0, 0, 0)], f"유리 앞면을 앞벽 안쪽 0.5 뒤에서 내림 → 앞으로 {g.GLASS_IN + 0.5:g} (테이프 1T 눌림)"),
        ("3 지지판: 걸림 탭을 옆벽 위 끝에 → 앞으로 → 내림", "plate",
         [(0, 60, dz_plate), (0, g.PLATE_DROP, dz_plate), (0, g.PLATE_DROP, 0), (0, 0, 0)],
         f"시작 Z +{dz_plate:.1f} (핀 끝 + 0.5), 걸림 탭 아래 변 = 옆벽 위 끝 (Y +{g.PLATE_DROP:g}) → 앞으로 → {g.PLATE_DROP:g} 내림"),
    ]
    # 패널 어셈블리 (사용자 2026-12-12): "핀 끝에 닿지 않게 살짝 뒤로 띄워 내리고, 핀이 위 전해 캡 앞에 오면 앞으로 붙여 끝까지 내림"
    # - 막는 부품 = 핀 X 범위 안, 앞 끝 Z < 핀 끝 + 0.5 (레인·꽂힌 듀폰 등) → 뒤로 띄우는 거리 = 그 앞 끝이 핀 끝 + 0.5를 넘게 (계산값)
    # - 앞으로 붙이는 높이 창 = [걸림 탭이 옆벽 위 끝을 넘음 (EAR_H), 막는 부품 위 끝이 핀 아래 − 0.5를 지남]
    # - 붙인 뒤 끝까지 내리는 동안 핀 앞을 지나는 부품 (위 전해 캡 등) ↔ 핀 끝 여유 = 결과에 적음
    tip = g.Z_PIN_B
    hx = g.TFT_X0 + g.TFT_W / 2
    px0, px1 = hx - 6.5 * 2.54 - 0.32, hx + 6.5 * 2.54 + 0.32
    pin_lo = g._pin_row - 0.32
    inx = [i for i in groups["bundle"] if i.kind not in ("panel", "tape") and bbox(i.shape)[2] < g.Z_P1
           and bbox(i.shape)[0] < px1 and px0 < bbox(i.shape)[3]]
    block = [i for i in inx if bbox(i.shape)[2] < tip + 0.5 - 1e-6]   # 앞 끝 = 핀 끝 + 0.5 딱 (격벽)은 막지 않음
    plan = {"block": [(i.name, bbox(i.shape)[2], bbox(i.shape)[4]) for i in block]}
    if block:
        s_back = max(BUNDLE_BACK, math.ceil((tip + 0.5 - min(bbox(i.shape)[2] for i in block)) * 10) / 10)
        hi = min(pin_lo - 0.5 - bbox(i.shape)[4] for i in block)   # 이 높이 아래면 막는 부품이 다 핀 아래
        lo = max(g.EAR_H, getattr(g, "EAR_H_P12", g.EAR_H))          # 가장 긴 걸림 탭 아래 변이 옆벽 위 끝 위 (판1+판2 13.5)
        dy = lo                                                       # 걸림 탭이 옆벽 위 끝에 얹힌 높이 = 손으로 멈추는 자리 (PM 2026-12-12)
        # 붙인 뒤 (dy → 0) 핀 높이를 지나는 부품 ↔ 핀 끝 여유
        passers = [i for i in inx if i not in block and bbox(i.shape)[1] - 0.0 <= pin_lo + 0.64 and bbox(i.shape)[4] + dy >= pin_lo]
        pc = sorted((round(bbox(i.shape)[2] - tip, 2), i.name) for i in passers)
        clr = pc[0] if pc else None
        plan.update(back=s_back, window=(lo, hi), dy=dy, clear=clr, passers=pc)
        memo = (f"{s_back:g} 뒤로 띄워 내림 (막는 부품 앞 끝 Z {min(bbox(i.shape)[2] for i in block):.2f}, 핀 끝 Z {tip:.1f}) → "
                f"높이 +{dy:.1f}에서 앞으로 {s_back:g} → 끝까지 내림. 앞으로 붙이는 높이 창 +{lo:.1f} ~ +{hi:.1f} "
                f"({'폭 ' + format(hi - lo, '.1f') if hi >= lo else '없음: 막는 부품이 핀 아래로 다 지나기 전에 걸림 탭이 옆벽 노치에 들어감'})"
                + (", 붙인 뒤 핀 앞을 지나는 부품 ↔ 핀 끝 여유: " + ", ".join(f"{n} {c:.2f}" for c, n in pc) if pc else ""))
        steps.append(("4 패널 어셈블리: 핀 끝에 닿지 않게 살짝 뒤로 띄워 내리고, 핀이 위 전해 캡 앞에 오면 앞으로 붙여 끝까지 내림", "bundle",
                      [(0, 110, s_back), (0, dy, s_back), (0, dy, 0), (0, 0, 0)], memo))
        steps.append(("4' (참고) 패널 어셈블리를 곧게 내리면", "bundle*", [(0, 110, 0), (0, 0, 0)], "띄우지 않고 곧게 내린 경우 (참고, 조립 순서 아님)"))
    else:
        s_back = 0.0
        steps.append(("4 패널 어셈블리 (접은 판1·2·3 + 부품): 위에서 내림", "bundle", [(0, 110, 0), (0, 0, 0)], "걸림 탭 → 옆벽 노치, 탭 → 바닥 슬롯"))
    groups.setdefault("_plan", plan)
    if jumper:
        dzj = g.PIN_FULL + 0.5
        hs = sorted(groups.get("jumper", []), key=lambda i: i.name)
        paths = dict(zip([i.name for i in hs], jumper_paths(g)))
        steps.append(("5 TFT 점퍼: 늘어진 하우징을 하나씩 지지판 홈 위로 → 내려서 → 앞으로 밀어 TFT 핀에 꽂음", "jumper", paths,
                      f"T01부터 차례로: 상자 위 (격벽 통로 위)에 모아 든 하우징 → 지지판 홈 위 → 곧게 내림 (앞 끝 = 긴 핀 끝 + 0.5 뒤) → 앞으로 {dzj:g} 밀어 꽂음. "
                      "꽂히면서 선이 격벽 안쪽 통로로 정리됨. 꽂힌 하우징은 초록"))
    else:
        steps.append(("5 TFT 점퍼", None, None, "생성기 TFT_JUMPER = False → 점퍼 없음 (핀 2만 남기고 선 납땜). --jumper 로 따로 검사"))
    steps += [("6 뚜껑: 위에서 내림", "lid", [(0, 40, 0), (0, 0, 0)], "노치는 위로 열림, 판 탭·옆벽·앞벽 탭이 뚜껑 슬롯·노치로"),
              ("7 USB-C 플러그: 왼쪽 옆벽 구멍으로", "usb", [(-30, 0, 0), (0, 0, 0)], "몸통 앞 끝 = 리셉터클 입구 (리셉터클 안 금속판, 검사 뺌)"),
        *pen_steps(g)]
    return steps, s_back


def run(args):
    t0 = time.time()
    g = cm.load_gen(args.rev, args.gen)
    jumper = (g.TFT_JUMPER and not getattr(g, "TFT_SOLDER", False)) if args.jumper is None else args.jumper
    mode = "master" if args.master else ("drawn" if args.drawn else "real")
    items = cm.build(g, mode=mode, jumper=jumper)
    print(f"생성기 {g.CAD_SOURCE}, 모양 {mode}, 점퍼 {jumper}, 부품 {len(items)}개, {time.time() - t0:.1f} s")
    groups = {}
    for i in items:
        groups.setdefault(i.group, []).append(i)

    report = {"source": g.CAD_SOURCE, "mode": mode, "jumper": jumper, "g": g, "items": items}
    # (a) 최종 상태
    fin = final_check(items)
    report["final"] = fin
    finmap = {}
    for a, b, o, why in fin:
        finmap[(a.name, b.name)] = finmap[(b.name, a.name)] = o
    report["finmap"] = finmap
    print(f"(a) 최종 상태 겹침 {len(fin)}건: " + ", ".join(f"{k} {sum(1 for f in fin if verdict(f[2], f[3]) == k)}" for k in VERDICTS), f"({time.time() - t0:.1f} s)")
    for a, b, o, why in fin:
        print(f"   [{verdict(o, why)}] {a.name} ↔ {b.name}  {o[0]:.2f} mm³, 두께 {o[1]:.2f}, {o[3]}" + (f" ({why})" if why else ""))

    # (b) 조립 경로 (단계 정의는 assembly_steps 한 곳, 뷰어 export_viewer.py도 같이 씀)
    steps, s_back = assembly_steps(g, groups, jumper)
    report["bundle_back"] = s_back
    placed = list(groups["box"])
    report["steps"] = []
    for title, grp, path, memo in steps:
        if grp is None or path is None:
            report["steps"].append((title, None, memo, {}, grp))
            print(f"(b) {title}: {memo}")
            continue
        mov = groups.get(grp.rstrip("*"), [])
        stat = [i for i in placed if i.group != grp.rstrip("*")]
        if grp == "plate" and getattr(g, "TFT_SOLDER", False):   # 위로 나간 TFT 선 (판1은 상자 위) — 다발 X·Z 그대로 상자 위 끝 + 30까지
            stat = stat + [cm.Item("TFT 선 (위로 나감)", cm.tft_riser(g, g.IH + 30), "tft", "#455a64")]
        if isinstance(path, dict):          # 부품마다 경로 (단계 5 점퍼 하우징)
            hits = {}
            for m in mov:
                hits.update(path_check([m], stat, path[m.name]))
        else:
            extra = []
            if grp == "bundle" and jumper:  # 패널 어셈블리에 달려 내려오는 점퍼 하우징 (늘어진 자리)
                hs = sorted(groups.get("jumper", []), key=lambda i: i.name)
                extra = [Moved(h, d, "늘어진 자리") for h, d in zip(hs, jumper_park(g))]
            hits = path_check(mov + extra, stat, path)
            wh = wire_path_check(g, stat, path, jumper) if grp.rstrip("*") == "bundle" else None
        if isinstance(path, dict):
            wh = None
        report["steps"].append((title, path, memo, hits, grp))
        bad = [k for k, h in hits.items() if path_verdict(h, finmap.get(k), k) == "간섭"]
        print(f"(b) {title}: {'ok' if not bad else f'간섭 {len(bad)}쌍'} (닿음 기록 {len(hits)}쌍, {time.time() - t0:.1f} s)")
        for (m, s_), h in sorted(hits.items(), key=lambda kv: -kv[1][0]):
            v, d, first, worst, at, kind = h
            print(f"     [{path_verdict(h, finmap.get((m, s_)), (m, s_))}] {m} ↔ {s_}: 최대 {v:.2f} mm³ 두께 {d:.2f} ({kind}), 처음 {fmt(first)}, 최악 {fmt(worst)}, 자리 {at}")
        if wh is not None:
            report.setdefault("wire_hits", {})[title] = wh
            print(f"     선 (패널 어셈블리에 납땜된 선 + 늘어진 TFT 점퍼 선, 중심 꺾은선 근사): {'ok' if not wh else f'반지름 안 닿음 {len(wh)}쌍'}")
            for (w, s_), (dep, d) in sorted(wh.items()):
                print(f"     [선] {w} ↔ {s_}: 반지름 안으로 {dep:.2f}, 처음 {fmt(d)}")
        if not grp.endswith("*"):
            placed += mov
    # 격벽 꽂기 (패널 어셈블리 접기 전에 판1 슬롯으로, 앞에서 −Z → +Z)
    wall = [i for i in items if i.name.startswith("격벽")]
    if any(i.name.startswith("격벽 탭") for i in wall):
        others = [i for i in groups["bundle"] if i not in wall]
        wh = path_check(wall, others, [(0, 0, -(g.TP + 2)), (0, 0, 0)])
        report["wall_insert"] = wh
        bad = [k for k, h in wh.items() if path_verdict(h, finmap.get(k), k) == "간섭"]
        print(f"(b'') 격벽 탭을 판1 슬롯에 꽂음 (접기 전, 앞에서): {'ok' if not bad else f'간섭 {len(bad)}쌍'} (닿음 기록 {len(wh)}쌍)")
        for (m, s_), h in wh.items():
            print(f"     [{path_verdict(h, finmap.get((m, s_)), (m, s_))}] {m} ↔ {s_}: 최대 {h[0]:.2f} mm³ 두께 {h[1]:.2f} ({h[5]}), 자리 {h[4]}")
    # 테이프 힌지 지그 (펼친 상태, 생성기 jig_pieces 있을 때)
    if hasattr(g, "jig_pieces") and mode != "master":   # 지그 기준면 = 판 실제 면 (완성 크기 판과는 안 맞춤)
        import tape_jig
        jr = tape_jig.check(items, g, mode, overlap)
        report["jig"] = jr
        hj = jr["hits"]
        dtxt = ", ".join(f"{j.replace('지그 ', '')}↔{p} {d:.2f}" for (j, p), d in sorted(jr["dist"].items()))
        res = "ok" if not hj else f"겹침 {len(hj)}쌍"
        print(f"(b''') 테이프 힌지 지그 4개 (판 펼침, 부품면 위): {res}; 판까지 거리 {dtxt}")
        for (j, n), o in hj.items():
            vv = {"모서리": "모서리 눌림", "면": "끼임"}.get(o[4], "간섭")
            print(f"     [{vv}] {j} ↔ {n}: {o[0]:.2f} mm³ 두께 {o[1]:.2f}, 자리 {o[3]}")
    # 판3 붙이는 순서
    if any(i.name in ("QT③ (SEN6x) 플러그", "SEN6x 빈 QT 커넥터") for i in items):
        # 생성기 4dd5ad2 (사용자 2026-12-25 "둘 다 세우는 배치로 해줘"): ① SHT45 + QT②·③ → ② 판 밖에서 SEN68에 SEN6x 보드 (테이프)·GH·QT①
        # → ③ QT③ 다른 끝을 보드 아래에 → ④ SEN68 묶음을 판3으로 곧게 내림 → 접기
        tp = lambda i, w: i.kind == "tape" and w in i.name
        stay = [i for i in items if i.name in ("판3", "SHT45", "QT② 플러그", "QT③ (SHT45) 플러그", "QT③ 플러그") or tp(i, "SHT45")]
        sub0 = [i for i in items if i.name in ("SEN68", "SEN6x 브레이크아웃") or (tp(i, "SEN68") and "SEN6x" not in i.name)]
        btape = [i for i in items if tp(i, "SEN6x")]
        gh = [i for i in items if i.name == "GH 플러그·선"]
        q1 = [i for i in items if i.name.startswith("QT① ")]
        q3 = [i for i in items if i.name == "QT③ (SEN6x) 플러그"]
        q3c = [i for i in items if i.name in ("QT③ (SEN6x) 커넥터", "SEN6x 빈 QT 커넥터")]
        steps3 = [("② SEN6x 보드를 SEN68 옆면에 붙임 (옆에서, −X)", [i for i in sub0 if i.name == "SEN6x 브레이크아웃"] + btape + q1[:1] + q3c,
                   [i for i in sub0 if i.name != "SEN6x 브레이크아웃"], [(-5.0, 0, 0), (0, 0, 0)]),
                  ("② GH 플러그를 판2 쪽에서 꽂음", gh, sub0 + btape + q1 + q3c, [(0, 0, -5.0), (0, 0, 0)]),
                  ("② QT① 플러그를 위에서 꽂음", [i for i in q1 if i.name.endswith("플러그")], sub0 + btape + gh + q3c, [(0, 6.0, 0), (0, 0, 0)]),
                  ("③ QT③ 다른 끝을 보드 아래에서 꽂음", q3, sub0 + btape + gh + q1 + q3c, [(0, -6.0, 0), (0, 0, 0)]),
                  ("④ SEN68 묶음을 판3으로 곧게 내림", sub0 + btape + gh + q1 + q3 + q3c, stay, [(0, 0, -20.0), (0, 0, 0)])]
        if not q3:   # b75cc98: SEN6x 보드 아래 QT는 빔 (사용자 사진 2026-12-26)
            steps3 = [s3 for s3 in steps3 if not s3[0].startswith("③")]
        report["p3_order"] = {}
        for t3, mv, st, pth in steps3:
            h3 = path_check(mv, st, pth)
            report["p3_order"][t3] = h3
            bad = [k for k, h in h3.items() if path_verdict(h, finmap.get(k), k) == "간섭"]
            print(f"(b'''') 판3 붙이기 {t3}: {'ok' if not bad else f'간섭 {len(bad)}쌍'} (닿음 기록 {len(h3)}쌍)")
            for (m, s_), h in h3.items():
                print(f"     [{path_verdict(h, finmap.get((m, s_)), (m, s_))}] {m} ↔ {s_}: 최대 {h[0]:.2f} mm³ 두께 {h[1]:.2f} ({h[5]}), 자리 {h[4]}")
        # 곧게 내릴 때 가장 가까운 거리 = 다 내린 자리의 거리 (아래로만 움직임). 생성기 dm과 비교
        mv4, st4 = steps3[-1][1], steps3[-1][2]
        dmin = min((m.shape.distance_to(s_.shape), m.name, s_.name) for m in mv4 if m.kind != "tape" for s_ in st4 if s_.kind not in ("panel", "tape"))
        report["p3_down_min"] = dmin
        print(f"     내릴 때 최소 거리 {dmin[0]:.2f} ({dmin[1]} ↔ {dmin[2]})")
    elif any(i.name == "GH 플러그·선" for i in items):   # 생성기 ed59bdf (스택): ① SHT45 + SEN6x 묶음 → ② GH 플러그 → ③ SEN68
        p3_all = [i for i in items if i.group == "bundle" and (i.name in ("판3", "SHT45", "SEN6x 브레이크아웃", "QT① 플러그", "QT② 플러그")
                                                               or (i.kind == "tape" and "SHT45" in i.name))]
        sen = [i for i in items if i.name == "SEN68" or (i.kind == "tape" and "SEN68" in i.name)]
        gh = [i for i in items if i.name == "GH 플러그·선"]
        steps3 = [("② GH 플러그: 보드 끝에 옆으로 (+X에서) 꽂음", gh, p3_all, [(6.0, 0, 0), (0, 0, 0)]),
                  ("③ SEN68: 판3으로 곧게 내림", sen, p3_all + gh, [(0, 0, -15.0), (0, 0, 0)])]
        report["p3_order"] = {}
        for t3, mv, st, pth in steps3:
            h3 = path_check(mv, st, pth)
            report["p3_order"][t3] = h3
            bad = [k for k, h in h3.items() if path_verdict(h, finmap.get(k), k) == "간섭"]
            print(f"(b'''') 판3 붙이기 {t3}: {'ok' if not bad else f'간섭 {len(bad)}쌍'} (닿음 기록 {len(h3)}쌍)")
            for (m, s_), h in h3.items():
                print(f"     [{path_verdict(h, finmap.get((m, s_)), (m, s_))}] {m} ↔ {s_}: 최대 {h[0]:.2f} mm³ 두께 {h[1]:.2f} ({h[5]}), 자리 {h[4]}")
    if any(i.name == "레인 브레드보드" for i in items):
        report["p1_real"] = p1_real_clear(items, g)
        for k, v in report["p1_real"].items():
            print(f"     판1 실물 {k}: {v[0]:.2f} ({v[1]})")
    if any(i.name == "터치펜 몸통" for i in items):
        report["pen"] = pen_clear(items, g)
        for k, v in report["pen"].items():
            print(f"     터치펜 {k}: {v[0]:.2f} ({v[1]})")
    if getattr(g, "TFT_SOLDER", False):
        report["solder"] = solder_clear(items, g)
        for k, v in report["solder"].items():
            print(f"     직접 납땜 {k}: {v[0]:.2f} ({v[1]})")
    # 접기 (근사)
    fh = fold_check(items, g)
    report["fold"] = fh
    report["fold_min"] = fold_min(items, g)
    print(f"     접는 동안 판3 부품 ↔ 판2 부품 최소 거리 {report['fold_min'][0]:.2f} ({report['fold_min'][1]} ↔ {report['fold_min'][2]}, 접힌 상태에서 {report['fold_min'][3]}°)")
    print(f"(b') 테이프 힌지 2 접기 (근사): {'ok' if not fh else f'간섭 {len(fh)}쌍'} ({time.time() - t0:.1f} s)")
    for (m, s_), (v, d, a, at, kind) in fh.items():
        print(f"     {m} ↔ {s_}: {v:.1f} mm³ 두께 {d:.2f} ({kind}), 펼친 각 {a}°, {at}")
    report["time"] = time.time() - t0
    return report, groups


VERDICTS = ("간섭", "끼임", "모서리 눌림", "허용", "의도")


def verdict(o, why=None):
    """최종 상태 겹침 판정: 의도 (꽂힘) / 모서리 눌림 (보정 규칙 3 "판 끝 모서리 살짝 눌림"·부품 모서리) / 끼임 (면, 얇음) / 간섭 (부피)."""
    if why:
        return "허용" if why.startswith("허용") else "의도"
    return {"모서리": "모서리 눌림", "면": "끼임"}.get(o[4], "간섭")


def path_verdict(h, fin, pair=None):
    """경로 중 닿음: 최종 상태에도 같은 쌍이 같은 종류로 있고 부피가 그 이하면 그 판정 그대로 (경로가 새로 만든 간섭 아님).
    pair = (움직이는 것, 고정물) 이름: cm.path_intended()가 지나가며 눌리는 것을 의도로 둔 쌍."""
    v, _d, _f, _w, _at, kind = h
    why = cm.path_intended(*pair) if pair else None
    if why:
        return f"의도 ({why})"
    if fin is not None and v <= fin[0] * 1.05 + 1e-6:
        return verdict(fin) + " (최종과 같음)"
    return {"모서리": "모서리 눌림", "면": "끼임"}.get(kind, "간섭") if kind != "부피" else "간섭"


def fmt(d):
    return "(" + ", ".join(f"{v:+.1f}" for v in d) + ")"


# ---------------------------------------------------------------- 내보내기
def export(report, out_step, stl_dir, qs=4):
    """STEP·STL 은 보기용: 호 나눔을 줄여 (quad_segs qs, 단순화 0.03 → 모양 오차 ≤ 약 0.05) 다시 만듦 → 파일 크기 약 1/3. 검사는 QS 12 모양으로 함."""
    kids = []
    if "g" in report and qs:
        old, cm.QS, olds, cm.SIMPLIFY = cm.QS, qs, cm.SIMPLIFY, 0.03
        try:
            items = cm.build(report["g"], mode=report["mode"], jumper=report["jumper"])
        finally:
            cm.QS, cm.SIMPLIFY = old, olds
    else:
        items = report["items"]
    # 생성기 좌표 (Z 앞 → 뒤)는 왼손 좌표 → 내보낼 때 Z 거울 (Z' = −Z, 앞이 +Z인 오른손 좌표 = 실물 방향, HW PM 2026-12-27)
    mir = lambda s: bd.mirror(s, about=bd.Plane.XY)
    for it in items:
        s = mir(it.shape)
        s = s if isinstance(s, (bd.Solid, bd.Compound)) else bd.Compound([s])
        s = bd.Compound(children=[s]) if isinstance(s, bd.Solid) else s
        s.label = it.name
        s.color = bd.Color(it.color)
        kids.append(s)
    asm = bd.Compound(children=kids, label="AQ case v2 assembly")
    bd.export_step(asm, out_step, write_pcurves=False)
    if stl_dir:
        os.makedirs(stl_dir, exist_ok=True)
        names = []
        for k, it in enumerate(items):
            safe = "".join(ch if ch.isascii() and ch.isalnum() else "_" for ch in it.name).strip("_") or it.group   # OCC 는 한글 경로를 못 씀
            bd.export_stl(mir(it.shape), os.path.join(stl_dir, f"{k:02d}_{safe}.stl"), tolerance=0.02)
            names.append(f"{k:02d}_{safe}.stl\t{it.group}\t{it.name}")
        with open(os.path.join(stl_dir, "index.tsv"), "w", encoding="utf-8") as fh:
            fh.write("\n".join(names) + "\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rev", default="HEAD")
    ap.add_argument("--gen", default=None)
    ap.add_argument("--drawn", action="store_true")
    ap.add_argument("--master", action="store_true", help="판 = case_master 완성 크기 (가공 보정 없음)")
    ap.add_argument("--jumper", dest="jumper", action="store_true", default=None)
    ap.add_argument("--no-jumper", dest="jumper", action="store_false")
    ap.add_argument("--no-render", action="store_true")
    ap.add_argument("--no-export", action="store_true")
    ap.add_argument("--tag", default="", help="결과 파일 이름 꼬리 (예: -jumper)")
    args = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    report, groups = run(args)
    tag = args.tag
    if not args.no_export:
        export(report, os.path.join(HERE, f"case_v2{tag}.step"), os.path.join(HERE, "stl" + tag))
        print("STEP", f"case_v2{tag}.step")
    if not args.no_render:
        import render
        render.render_all(report, groups, os.path.join(HERE, "render"), tag)
    import result_md
    result_md.write(report, os.path.join(HERE, f"result{tag}.md"))


if __name__ == "__main__":
    main()
