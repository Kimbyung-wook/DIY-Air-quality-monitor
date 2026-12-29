"""models.py의 3D 모델을 정투영해 치수 도면 (A3 PDF, 부품마다 한 장)과 STEP을 만듦.

실행 (docs/parts/models3d에서): ../../cad/.venv/Scripts/python.exe gen_drawings.py [부품 ...]
  → pages/<부품>.pdf, step/<부품>.step
"""
import concurrent.futures as cf
import hashlib
import inspect
import pathlib
import pickle
import sys
from types import SimpleNamespace

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from build123d import GeomType, export_step
from matplotlib.collections import LineCollection

import models
from models import PARTS
from sheets import SHEETS

HERE = pathlib.Path(__file__).parent
plt.rcParams["font.family"] = "Malgun Gothic"
plt.rcParams["axes.unicode_minus"] = False
plt.rcParams["pdf.fonttype"] = 42
COL = dict(D="#111111", M="#0b57b0", P="#c05a00", A="#d00000")
VIEWS = dict(F=((0, 0, 1000), (0, 1, 0)), R=((1000, 0, 0), (0, 1, 0)), B=((0, 0, -1000), (0, 1, 0)), S=((0, -1000, 0), (0, 0, 1)))
ISO = ((700, -800, 700), (0, 0, 1))
GAP = 40.0
STEP_D = 8.0
BAD = []


def polylines(edges):
    out = []
    for e in edges:
        try:
            n = 2 if e.geom_type == GeomType.LINE else 60
            out.append(np.array([(p.X, p.Y) for p in e.positions(list(np.linspace(0, 1, n)))]))
        except Exception:                           # 길이 0인 투영선 (점으로 보이는 모서리)
            BAD.append(1)
    return out


def project(shape, view):
    for tilt in (0, 0.2, -0.3, 0.5):               # 정확한 방향에서 계산이 실패하는 모양이 있어 아주 조금 기울여 다시 (차이 0.02 안)
        try:
            vis, hid = shape.project_to_viewport(tuple(c + tilt for c in view[0]), view[1], (0, 0, 0))
            return polylines(vis), polylines(hid)
        except Exception as e:
            err = e
    raise err


def cache(name, key):
    src = "".join(inspect.getsource(f) for f in (PARTS[name], models.comp, models.pcb, models.cap, polylines, project)) + str(VIEWS) + str(ISO)
    return HERE / ".cache" / f"{name}-{key}-{hashlib.sha1(src.encode()).hexdigest()[:12]}.pkl"


def work(job):
    """한 부품의 한 방향 투영 → .cache/ (방향마다 따로 돌려 SEN68도 1분 안에 끝남). models.py가 그대로면 건너뜀."""
    name, key = job
    f = cache(name, key)
    if f.exists():
        return
    part = PARTS[name]()
    if key == "box":
        part.label = name
        (HERE / "step").mkdir(exist_ok=True)
        export_step(part, str(HERE / "step" / f"{name}.step"))
        b = part.bounding_box()
        r = (*b.min, *b.max)
    else:
        r = project(part, {**VIEWS, "I": ISO}[key])
    f.parent.mkdir(exist_ok=True)
    f.write_bytes(pickle.dumps(r))


def shapes(name):
    get = lambda k: pickle.loads(cache(name, k).read_bytes())
    return get("box"), {k: get(k) for k in "FRBSI"}


def hsign(v):
    return -1.0 if v in ("R", "B") else 1.0


def sheet(name):
    sh = SHEETS[name]
    bb, proj = shapes(name)
    (HERE / "pages").mkdir(exist_ok=True)
    s = sh["scale"]
    b = SimpleNamespace(min=SimpleNamespace(X=bb[0], Y=bb[1], Z=bb[2]), max=SimpleNamespace(X=bb[3], Y=bb[4], Z=bb[5]))
    ext = dict(F=(b.min.X, b.max.X, b.min.Y, b.max.Y), R=(-b.max.Z, -b.min.Z, b.min.Y, b.max.Y),
               B=(-b.max.X, -b.min.X, b.min.Y, b.max.Y), S=(b.min.X, b.max.X, b.min.Z, b.max.Z))
    W, H, T = (b.max.X - b.min.X) * s, (b.max.Y - b.min.Y) * s, (b.max.Z - b.min.Z) * s
    fig = plt.figure(figsize=(420 / 25.4, 297 / 25.4))
    ax = fig.add_axes([0, 0, 1, 1])
    ax.set_xlim(0, 420)
    ax.set_ylim(0, 297)
    ax.axis("off")
    ax.add_patch(plt.Rectangle((7, 7), 406, 283, fill=False, lw=1.0))
    top, left = 232.0, 45.0
    org = {"F": (left, top - H), "R": (left + W + GAP, top - H), "B": (left + W + T + 2 * GAP, top - H), "S": (left, top - H - GAP - T)}
    use = [v for v in "FRBS" if v not in sh.get("skip", ())]

    def paper(v, h, y):
        x0, _x1, y0, _y1 = ext[v]
        return org[v][0] + (hsign(v) * h - x0) * s, org[v][1] + (y - y0) * s

    names = dict(F="정면", R="오른쪽에서 봄", B="뒷면", S="아래쪽 변에서 봄")
    for v in use:
        vis, hid = proj[v]
        x0, x1, y0, y1 = ext[v]
        tr = lambda ps: [np.column_stack((org[v][0] + (p[:, 0] - x0) * s, org[v][1] + (p[:, 1] - y0) * s)) for p in ps]
        allv = np.vstack(vis)                       # 투영이 모델 범위와 맞는지 확인
        assert abs(allv[:, 0].min() - x0) < .15 and abs(allv[:, 0].max() - x1) < .15, (name, v, allv.min(0), allv.max(0), ext[v])
        assert abs(allv[:, 1].min() - y0) < .15 and abs(allv[:, 1].max() - y1) < .15, (name, v, allv.min(0), allv.max(0), ext[v])
        if name not in ("sen68",):
            ax.add_collection(LineCollection(tr(hid), colors="#bbbbbb", linewidths=0.25, linestyles=(0, (4, 3))))
        ax.add_collection(LineCollection(tr(vis), colors="#222222", linewidths=0.55))
        lv = max([d[4] for d in sh["dims"] if d[0] == v and d[1] == "b"], default=-1)
        ax.text(org[v][0] + (x1 - x0) * s / 2, org[v][1] - 8 - (lv + 1) * STEP_D, names[v], ha="center", va="top", fontsize=9, color="#555555")
    # 등각도
    vis, _ = proj["I"]
    a = np.vstack(vis)
    w, h = np.ptp(a[:, 0]), np.ptp(a[:, 1])
    k = min(105 / w, 62 / h, s)
    ox, oy = 345 - w * k / 2, 96 - h * k / 2 + 6
    ax.add_collection(LineCollection([np.column_stack((ox + (p[:, 0] - a[:, 0].min()) * k, oy + (p[:, 1] - a[:, 1].min()) * k)) for p in vis],
                                     colors="#222222", linewidths=0.45))
    # 치수
    for d in sh["dims"]:
        v, side, p, q, lvl, src = d[:6]
        c, txt = COL[src], (d[6] if len(d) > 6 else f"{abs(q - p):g}")
        x0, x1, y0, y1 = ext[v]
        kw = dict(color=c, lw=0.5)
        if side in "tb":
            xa, xb = sorted((paper(v, p, y0)[0], paper(v, q, y0)[0]))
            edge = org[v][1] + (y1 - y0) * s if side == "t" else org[v][1]
            sg = 1 if side == "t" else -1
            yy = edge + sg * (7 + lvl * STEP_D)
            for x in (xa, xb):
                ax.plot([x, x], [edge + sg, yy + sg * 1.2], **kw)
            small = xb - xa < 7
            ax.annotate("", (xa, yy), (xb, yy), arrowprops=dict(arrowstyle="<->" if not small else "-", color=c, lw=0.5, shrinkA=0, shrinkB=0, mutation_scale=6))
            wide = len(txt) * 1.9 > xb - xa
            ax.text((xa + xb) / 2, yy + 0.7, txt, ha="center", va="bottom", fontsize=8 if not wide else 7.2, color=c,
                    bbox=dict(fc="white", ec="none", pad=0.2), zorder=5)
        else:
            ya, yb = sorted((paper(v, 0, p)[1], paper(v, 0, q)[1]))
            edge = org[v][0] if side == "l" else org[v][0] + (x1 - x0) * s
            sg = -1 if side == "l" else 1
            xx = edge + sg * (7 + lvl * STEP_D)
            for y in (ya, yb):
                ax.plot([edge + sg, xx + sg * 1.2], [y, y], **kw)
            small = yb - ya < 7
            ax.annotate("", (xx, ya), (xx, yb), arrowprops=dict(arrowstyle="<->" if not small else "-", color=c, lw=0.5, shrinkA=0, shrinkB=0, mutation_scale=6))
            wide = len(txt) * 1.9 > yb - ya
            ax.text(xx - 0.7, (ya + yb) / 2, txt, ha="right", va="center", rotation=90, fontsize=8 if not wide else 7.2, color=c,
                    bbox=dict(fc="white", ec="none", pad=0.2), zorder=5)
    for v, x, y, dx, dy, src, txt in sh["notes"]:
        px, py = paper(v, x, y)
        ax.annotate(txt, (px, py), (px + dx, py + dy), color=COL[src], fontsize=8, ha="center", va="center", zorder=6,
                    bbox=dict(fc="white", ec="none", pad=0.6), arrowprops=dict(arrowstyle="-|>", color=COL[src], lw=0.5, mutation_scale=6))
    # 글
    no = list(SHEETS).index(name) + 1
    ax.text(14, 281, f"{no}. {sh['title']}", fontsize=17, weight="bold", va="center")
    ax.text(14, 272, sh["base"], fontsize=9.5, va="center")
    ax.text(14, 265.5, "근거: " + sh["src"], fontsize=8.5, va="center", color="#444444")
    ax.text(406, 281, f"축척 {s:g} : 1 (A3)   단위 mm", fontsize=10, ha="right", va="center")
    for i, (kk, tt) in enumerate((("D", "공식 자료"), ("M", "사용자 실측"), ("P", "사진·그림에서 읽음"), ("A", "가정 · 다시 재야 함"))):
        ax.text(406, 273.5 - i * 5, "■ " + tt, fontsize=8.5, ha="right", va="center", color=COL[kk])
    ax.plot([7, 413], [55, 55], color="k", lw=0.8)
    ax.plot([270, 270], [7, 55], color="k", lw=0.8)
    ax.text(14, 50, "케이스 설계에 필요한 것", fontsize=10.5, weight="bold", va="center")
    for i, (a_, t_) in enumerate(sh["table"]):
        ax.text(14, 43.5 - i * 6, a_, fontsize=9, va="center", weight="bold")
        ax.text(58, 43.5 - i * 6, t_, fontsize=9, va="center")
    ax.text(276, 50, "실물에서 재볼 것", fontsize=10.5, weight="bold", va="center", color=COL["A"])
    for i, t_ in enumerate(sh["check"]):
        ax.text(276, 43.5 - i * 6, "□ " + t_, fontsize=9, va="center")
    fig.savefig(HERE / "pages" / f"{name}.pdf")
    plt.close(fig)
    return name


if __name__ == "__main__":
    todo = sys.argv[1:] or list(SHEETS)
    with cf.ProcessPoolExecutor(6) as ex:
        list(ex.map(work, [(n, k) for n in todo for k in ("R", "I", "B", "S", "F", "box")]))
        for r in ex.map(sheet, todo):
            print("완료", r, flush=True)
