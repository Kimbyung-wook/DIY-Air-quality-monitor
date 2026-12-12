# -*- coding: utf-8 -*-
"""3D master 판 모양 (case_master, 완성 크기) ↔ 2D 생성기 실제 모양 비교.

실행 (docs/cad 에서):  uv run python compare_master.py [--rev HEAD | --gen 경로]
- 생성기 쪽: sheet_pieces() 자를 선 → case_model.real_2d (가공 보정 후 실제 모양, 3D 간섭 검사와 같은 모델)
- master 쪽: case_master.panels(CaseParams.from_gen(g)) — 생성기 상수만 받고 판 모양은 따로 그림
- 차이 = 두 모양의 대칭차 덩어리. 덩어리마다 두께(가장 큰 내접원 지름)·크기·위치·분류:
    도그본    = 생성기 도그본 원 자리 (가공용, master에 없음)
    공구 R 모서리 = master 직각 안쪽 모서리 ↔ 실제 공구 R 1.5로 둥근 모서리 (크기 ≤ R, 두께 약 0.51)
    보정 수준 = 두께 ≤ 0.45 (공구 R 1.5 안쪽 모서리, 바깥선 −0.15, 구멍 +0.2/쪽, SEAT_OVER 끝 등)
    형상 차이 = 그보다 두꺼움 → 하나씩 원인 확인
출력: compare_master.md, 표준 출력
"""
import argparse
import os
import sys

import shapely
from shapely.geometry import Point
from shapely.ops import unary_union

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import case_master as master   # noqa: E402
import case_model as cm   # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
MIN_W = 0.03       # 이보다 얇은 덩어리는 수치 오차 (원 나눔·꼭짓점 줄임)
CORR_W = 0.45      # 보정 수준 두께 한계
TOOL_R_W = 0.55    # 직각 안쪽 모서리 ↔ 공구 R 1.5 둥근 모서리 차이 덩어리 두께 (이론 0.51)
DOG_R = 1.6        # 도그본 원 중심에서 이 거리 안 = 도그본 자리
TAG = {"앞벽": "앞벽", "옆벽 왼": "옆벽 왼", "옆벽 오른": "옆벽 오른", "판1": "판1", "판2": "판2", "판3": "판3",
       "TFT 지지판": "TFT 지지판", "바닥": "바닥", "뚜껑": "뚜껑"}
FRAME = {"앞벽": "X,Y", "옆벽 왼": "Z,Y", "옆벽 오른": "−Z,Y", "판1": "u,b", "판2": "u,b (거울)", "판3": "u,b",
         "TFT 지지판": "X,Y", "바닥": "X,Z", "뚜껑": "X,Z"}


def pieces(geom):
    if geom.is_empty:
        return []
    return [p for p in getattr(geom, "geoms", [geom]) if p.geom_type == "Polygon" and not p.is_empty]


def thick(p):
    return 2 * shapely.maximum_inscribed_circle(p, 0.002).length


def compare(g, P, mode="real"):
    sp = g.sheet_pieces()
    mp = master.panels(P)
    dog = {}
    for t, _vx, _vy, cx, cy in g.DOGBONES:
        dog.setdefault(t, []).append(Point(cx, cy).buffer(cm.R_REAL + 0.05, quad_segs=cm.QS))
    rows = []
    for role, (n, o, h, _w) in zip(master.ROLE, sp):
        assert role.split()[0] in n, (role, n)
        gen = cm.real_2d(g, o, h, mode, (0,) if role == "앞벽" else ())
        mas = mp[role]
        dz = unary_union(dog.get(TAG[role], []))
        for sign, d in (("생성기에 더 있음", gen.difference(mas)), ("master에 더 있음", mas.difference(gen))):
            parts = [("도그본", d.intersection(dz)), (None, d.difference(dz))] if not dz.is_empty else [(None, d)]
            for fixed, dd in parts:
                for p in pieces(dd):
                    if p.area < 1e-4:
                        continue
                    w = thick(p)
                    if w < MIN_W:
                        continue
                    x0, y0, x1, y1 = p.bounds
                    if fixed:
                        cls = fixed
                    elif w <= TOOL_R_W and min(x1 - x0, y1 - y0) <= cm.R_REAL + 0.1:   # 모서리 하나, 또는 한 변 양 끝 모서리 둘이 가는 띠로 이어진 것
                        cls = "공구 R 모서리"
                    elif w <= CORR_W:
                        cls = "보정 수준"
                    elif any(abs(w - (g.SEAT_OVER + d)) <= 0.03 for d in (0.0, g.OUT_SHRINK, g.POCKET_GROW / 2)):
                        cls = "SEAT_OVER (규칙 3)"
                    else:
                        cls = "형상 차이"
                    rows.append(dict(role=role, sign=sign, cls=cls, w=w, area=p.area, bounds=(x0, y0, x1, y1),
                                     at=p.representative_point().coords[0]))
        rows.append(dict(role=role, sign="면적", cls="", w=0, area=(gen.area, mas.area), bounds=None, at=None))
    return rows


def summary(rows):
    out = {}
    for r in rows:
        if r["sign"] == "면적":
            out.setdefault(r["role"], {})["area"] = r["area"]
            continue
        d = out.setdefault(r["role"], {})
        k = d.setdefault(r["cls"], [0, 0.0])
        k[0] += 1
        k[1] = max(k[1], r["w"])
    return out


def write_md(g, rows, path, mode):
    S = summary(rows)
    L = [f"# 3D master ↔ 2D 생성기 같은 형상 확인 ({'가공 보정 후 실제' if mode == 'real' else '자를 선'})", "",
         f"- 생성기 {g.CAD_SOURCE}, master = `case_master.py` (완성 크기, 생성기 상수만 받음), 비교 `compare_master.py`",
         f"- 차이 덩어리 두께 = 가장 큰 내접원 지름. {MIN_W} 미만은 수치 오차로 뺌. 보정 수준 ≤ {CORR_W}", "",
         "## 판별 요약", "",
         "| 판 | 좌표 | 면적 생성기 / master (mm²) | 도그본 (개·최대 두께) | 공구 R 모서리 | 보정 수준 | SEAT_OVER | 형상 차이 |", "|---|---|---|---|---|---|---|---|"]
    for role in master.ROLE:
        d = S.get(role, {})
        a = d.get("area", (0, 0))
        f = lambda k: (f"{d[k][0]} · {d[k][1]:.2f}" if k in d else "0")
        L.append(f"| {role} | {FRAME[role]} | {a[0]:.1f} / {a[1]:.1f} | {f('도그본')} | {f('공구 R 모서리')} | {f('보정 수준')} | {f('SEAT_OVER (규칙 3)')} | {f('형상 차이')} |")
    L += ["", "## 형상 차이 (두께 > 보정 수준) 목록", "",
          "| 판 | 어느 쪽에 더 있나 | 두께 | 크기 (가로 × 세로) | 위치 (판 좌표, 범위) |", "|---|---|---|---|---|"]
    big = sorted([r for r in rows if r["cls"] == "형상 차이"], key=lambda r: (master.ROLE.index(r["role"]), -r["w"]))
    for r in big:
        x0, y0, x1, y1 = r["bounds"]
        L.append(f"| {r['role']} | {r['sign']} | {r['w']:.2f} | {x1 - x0:.2f} × {y1 - y0:.2f} | {x0:.2f}~{x1:.2f}, {y0:.2f}~{y1:.2f} |")
    if not big:
        L.append("| (없음) | | | | |")
    L += ["", "## 보정 수준 차이 (판마다 두께 큰 순 5개)", "",
          "| 판 | 어느 쪽 | 두께 | 위치 (범위) |", "|---|---|---|---|"]
    for role in master.ROLE:
        rs = sorted([r for r in rows if r["role"] == role and r["cls"] == "보정 수준"], key=lambda r: -r["w"])[:5]
        for r in rs:
            x0, y0, x1, y1 = r["bounds"]
            L.append(f"| {role} | {r['sign']} | {r['w']:.2f} | {x0:.2f}~{x1:.2f}, {y0:.2f}~{y1:.2f} |")
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("\n".join(L) + "\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rev", default="HEAD")
    ap.add_argument("--gen")
    ap.add_argument("--drawn", action="store_true", help="생성기 자를 선 그대로와 비교 (보정량 보기)")
    ap.add_argument("--out", default=os.path.join(HERE, "compare_master.md"))
    a = ap.parse_args()
    g = cm.load_gen(a.rev, a.gen)
    P = master.CaseParams.from_gen(g)
    mode = "drawn" if a.drawn else "real"
    rows = compare(g, P, mode)
    write_md(g, rows, a.out, mode)
    for role, d in summary(rows).items():
        print(role, {k: v for k, v in d.items()})
    for r in rows:
        if r["cls"] == "형상 차이":
            print("  형상 차이", r["role"], r["sign"], f"{r['w']:.2f}", [round(v, 2) for v in r["bounds"]])


if __name__ == "__main__":
    main()
