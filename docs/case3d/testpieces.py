"""시험 조각: 전체를 뽑기 전에 틈을 확인할 작은 조각들. 실제 껍데기 모델에서 잘라 냄.

실행: docs/cad/.venv/Scripts/python.exe docs/case3d/testpieces.py → out/test-pieces.stl (한 판), 조각별 크기 출력
"""
import sys

import layout as L
from build123d import Axis, Compound, Location, Rot, export_stl

bx, S = L.bx, L.SPLIT
uy = L.C.MOD_XY[1] + 13
fx, fy = L.FAN
W = L.C.WALL_IN
CUTS = [  # 이름, 껍데기, 상자, 앞면이 바닥이면 True
    ("1 앞 위 모서리 (펜 구멍·걸림 홈)", 0, (-9, 8, 66, 95, -20, S), True),
    ("2 뒤 위 모서리 (걸림 팔)", 1, (-9, 8, 66, 95, S - 20, S + 9), False),
    ("3 앞 아래 모서리 (나사 구멍)", 0, (-9, 9, -15, 4, -20, S), True),
    ("4 뒤 아래 모서리 (나사 머리)", 1, (-9, 9, -15, 4, S, S + 20), False),
    ("5 USB-C 구멍", 0, (-9, -2.95, uy - 11, uy + 11, -20, S), True),
    ("6 팬 구멍 Y자 살", 1, (fx - 13, fx + 13, fy - 13, fy + 13, W, W + 9), False),
]


def main():
    sh = L.shells()
    out, x = [], 0.0
    for name, k, box, front in CUTS:
        cut = sh[k] & bx(*box)
        if name.startswith("5"):                         # 얇아서 넘어지지 않게 바닥판
            cut = cut + bx(L.X0 - 5, L.X0 + 8, uy - 11, uy + 11, L.Z0, L.Z0 + 1.2)
        sol = sorted(cut.solids(), key=lambda s: -s.volume)
        p = sol[0]
        lost = sum(s.volume for s in sol[1:])
        p = Rot(180, 0, 0) * p if front else p          # 모델 z = -Z: 앞면은 위쪽이라 뒤집음, 뒤 껍데기는 그대로
        b = p.bounding_box()
        p = p.moved(Location((x - b.min.X, -b.min.Y, -b.min.Z)))
        bed = sum(f.area for f in p.faces().filter_by(Axis.Z) if abs(f.center().Z) < 0.01)
        print(f"{name}: {b.size.X:.1f} x {b.size.Y:.1f} x 높이 {b.size.Z:.1f}, {p.volume / 1000:.1f} cm3, 바닥 {bed:.0f} mm2, 떨어져 버린 조각 {lost:.1f} mm3")
        x += b.size.X + 5
        out.append(p)
    c = Compound(children=out)
    export_stl(c, str(L.OUT / "test-pieces.stl"), tolerance=0.05, angular_tolerance=0.15)
    print("한 판", [round(v, 1) for v in c.bounding_box().size], "합", round(sum(p.volume for p in out) / 1000, 1), "cm3")


if __name__ == "__main__":
    sys.dont_write_bytecode = True
    main()
