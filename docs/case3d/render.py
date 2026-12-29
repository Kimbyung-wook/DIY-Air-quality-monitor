"""out/*.stl → 그림 (pyvista). 실행: layout.py 다음에 docs/cad/.venv/Scripts/python.exe docs/case3d/render.py"""
import pathlib

import numpy as np
import pyvista as pv

pv.OFF_SCREEN = True
OUT = pathlib.Path(__file__).parent / "out"
COL = {"화면": "#263238", "NodeMCU": "#1e88e5", "PCB": "#2e7d32", "소켓": "#616161", "PCB 부품": "#ef6c00", "SEN68": "#78909c",
       "SHT45": "#8e24aa", "SEN6x 보드": "#5e35b1", "SCD41": "#00897b", "ZE07": "#1565c0", "펜": "#424242"}
SHELL = "#e9e4da"
from layout import FILE  # noqa: E402
MESH = {f.stem: pv.read(f) for f in OUT.glob("*.stl")}


def cut(m, n, o):
    c = m.clip_closed_surface(normal=n, origin=o) if m.is_manifold else m.clip(n, o, invert=False)
    return c


def shot(name, d, items, dist=300, center=(25.5, 40, -22), size=(1300, 1400), zoom=1.0, half=None):
    p = pv.Plotter(off_screen=True, window_size=size)
    p.set_background("white")
    for m, c, op, off in items:
        if m.n_points == 0:
            continue
        m = m.translate(off) if any(off) else m
        p.add_mesh(m, color=c, opacity=op, smooth_shading=False, specular=0.15, diffuse=0.75, ambient=0.3)
        e = m.extract_feature_edges(35, boundary_edges=False, non_manifold_edges=False, manifold_edges=False)
        if e.n_points and op > 0.5:
            p.add_mesh(e, color="#444444", line_width=1.2)
    d = np.array(d, float) / np.linalg.norm(d)
    p.camera.position = tuple(np.array(center) + d * dist)
    p.camera.focal_point = center
    p.camera.up = (0, 1, 0)
    p.camera.view_angle = 26 / zoom
    if half:
        p.camera.parallel_projection = True
        p.camera.parallel_scale = half
    p.enable_anti_aliasing("ssaa")
    p.screenshot(OUT / f"{name}.png")
    p.close()


def parts(off=None, skip=()):
    return [(MESH[f"part-{FILE[k]}"], c, 1.0, (off or {}).get(k, (0, 0, 0))) for k, c in COL.items() if k not in skip]


if __name__ == "__main__":
    fr, re = MESH["front"], MESH["rear"]
    LEAF = "#7a9a6b"
    lf = MESH["leaf"]
    sh = [(fr, SHELL, 1.0, (0, 0, 0)), (re, SHELL, 1.0, (0, 0, 0)), (lf, LEAF, 1.0, (0, 0, 0))]
    shot("v-front", (-0.55, 0.35, 1), sh + parts())
    shot("v-back", (0.55, 0.35, -1), sh + parts())
    shot("v-back0", (0, 0, -1), sh + parts(), half=60)
    shot("v-plain", (0.55, 0.35, -1), sh[:2] + parts())
    # 출력할 때 놓는 모습: 앞 껍데기는 앞면, 뒤 껍데기는 뒷면이 바닥 (Y축이 위로 가게 돌림)
    def lay(m, up, dx):
        m = m.copy()
        x, y, z = m.points.T.copy()
        h = z * up - (z * up).min()
        m.points = np.c_[(x if up > 0 else -x) + dx, h, -y]
        return m if up > 0 else m
    its = [(lay(fr, -1, 0), SHELL), (lay(re, 1, 25), SHELL), (lay(lf, 1, 95), LEAF)]
    bed = pv.Plane(center=(48, -0.3, -40), direction=(0, 1, 0), i_size=125, j_size=235).triangulate()
    shot("v-print", (0.0, 1.0, 1.1), [(bed, "#cfd8dc", 1.0, (0, 0, 0))] + [(m, c, 1.0, (0, 0, 0)) for m, c in its], center=(45, 8, -40), dist=430, size=(2000, 1200))
    shot("v-bottom", (-0.4, -0.8, 0.9), sh + parts())
    # 뒤 껍데기를 떼고 뒤에서
    shot("v-open", (0.45, 0.3, -1), [(fr, SHELL, 1.0, (0, 0, 0))] + parts())
    # 펼친 그림
    z = {"화면": 42, "NodeMCU": 22, "소켓": 8, "PCB 부품": 8, "PCB": 0, "ZE07": -22, "SCD41": -45, "SEN68": -45, "SHT45": -45, "SEN6x 보드": -45, "펜": 70}
    shot("v-explode", (-1, 0.45, 0.75), [(fr, SHELL, 1.0, (0, 0, 75)), (re, SHELL, 1.0, (0, 0, -85)), (lf, LEAF, 1.0, (0, 0, -105))] + parts({k: (0, 0, v) for k, v in z.items()}),
         dist=520, size=(2000, 1300), center=(25.5, 40, -25))
    # 옆 단면: SEN68 가운데 (X 37), 왼쪽 센서 (X 9.2~13)
    for nm, x in (("v-cut-sen68", 37.0), ("v-cut-left", 12.0)):
        it = [(m.clip((1, 0, 0), (x, 0, 0), invert=False), c, 1.0, (0, 0, 0)) for m, c in [(fr, SHELL), (re, SHELL), (lf, LEAF)] + [(MESH[f"part-{FILE[k]}"], c) for k, c in COL.items()]]
        shot(nm, (-1, 0, 0), it, size=(1000, 1500), half=60)
