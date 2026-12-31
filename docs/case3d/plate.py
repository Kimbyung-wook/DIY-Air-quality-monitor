"""out/*.stl → print/*.stl: 출력 방향으로 눕혀 바닥 z = 0. 실행: layout.py, testpieces.py 다음"""
import pathlib

import pyvista as pv

HERE = pathlib.Path(__file__).parent
(HERE / "print").mkdir(exist_ok=True)
for src, dst, flip in (("test-pieces", "0-test-pieces", 0), ("front", "1-front", 1), ("rear", "2-rear", 0), ("leaf", "3-leaf", 0)):
    m = pv.read(HERE / "out" / f"{src}.stl")
    m = m.rotate_x(180) if flip else m
    b = m.bounds
    m = m.translate((-b[0], -b[2], -b[4]))
    m.save(HERE / "print" / f"{dst}.stl")
    print(dst, [round(v, 1) for v in m.bounds[1::2]], "mm", round(m.volume / 1000, 1), "cm3, 막힘", m.is_manifold)
