"""받침 없이 못 뽑는 면 찾기: 출력 바닥 쪽을 보고 45도보다 누운 면 (out/*.stl). 앞 껍데기는 앞면, 뒤 껍데기는 뒷면, 무늬는 벽 쪽 면이 바닥."""
import pathlib

import numpy as np
import pyvista as pv

OUT = pathlib.Path(__file__).parent / "out"
for n, up in (("front", -1), ("rear", 1), ("leaf", 1)):
    m = pv.read(OUT / f"{n}.stl").compute_normals(cell_normals=True, point_normals=False, auto_orient_normals=False, consistent_normals=False)
    z = m.points[:, 2] * up
    bed = z.min()
    nz = m["Normals"][:, 2] * up
    c = m.cell_centers().points[:, 2] * up
    bad = np.where((nz < -0.73) & (c > bed + 0.05))[0]
    print(n, "높이", round(z.max() - bed, 1), "누운 면", len(bad))
    if not len(bad):
        continue
    s = m.extract_cells(bad).connectivity()
    for r in np.unique(s["RegionId"]):
        k = s.extract_cells(np.where(s["RegionId"] == r)[0]).extract_surface()
        b = k.bounds
        if k.area > 1.5:
            print(f"  {k.area:6.1f} mm2  X {b[0]:.1f}~{b[1]:.1f}  Y {b[2]:.1f}~{b[3]:.1f}  바닥에서 {min(b[4]*up,b[5]*up)-bed:.1f}")
