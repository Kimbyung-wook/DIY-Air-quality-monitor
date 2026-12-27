# -*- coding: utf-8 -*-
"""렌더 PNG (pyvista 화면 밖 그리기 + pillow 한글 제목). check_assembly.py 가 부름.

모델 좌표 = 생성기 (X 오른쪽, Y 위, Z 앞벽 → 뒤) = 왼손 좌표. 그대로 그리면 좌우가 뒤집힘 (HW PM 2026-12-27) →
그릴 때만 Z를 뒤집어 (Z' = −Z) 오른손 좌표로, 뷰어 world.scale (1, 1, −1)과 같음. draw()의 d·offset·red는 생성기 좌표로 받음."""
import os

import numpy as np
import pyvista as pv
from PIL import Image, ImageDraw, ImageFont

import build123d as bd

pv.OFF_SCREEN = True
FONT = r"C:\Windows\Fonts\malgun.ttf"
SIZE = (1600, 1200)
_MESH = {}


def mesh(it):
    if it.name not in _MESH:
        v, t = it.shape.tessellate(0.05, 0.3)
        pts = np.array([(p.X, p.Y, -p.Z) for p in v])                       # Z 거울 (오른손 좌표)
        faces = np.hstack([[3, tri[0], tri[2], tri[1]] for tri in t]).astype(np.int64)   # 거울이라 감는 방향도 뒤집음
        _MESH[it.name] = pv.PolyData(pts, faces)
    return _MESH[it.name]


def caption(path, lines):
    im = Image.open(path).convert("RGB")
    w, h = im.size
    try:
        font = ImageFont.truetype(FONT, 30)
        small = ImageFont.truetype(FONT, 22)
    except OSError:
        font = small = ImageFont.load_default()
    band = 16 + 40 + 30 * (len(lines) - 1)
    new = Image.new("RGB", (w, h + band), "white")
    new.paste(im, (0, band))
    d = ImageDraw.Draw(new)
    d.text((16, 10), lines[0], fill="black", font=font)
    for k, s in enumerate(lines[1:]):
        d.text((16, 52 + 30 * k), s, fill="#444", font=small)
    new.save(path)


def view(p, center, d=(1.0, 0.85, -1.5), dist=210.0):
    d = np.array(d, float)
    d /= np.linalg.norm(d)
    p.camera.position = tuple(np.array(center) + d * dist)
    p.camera.focal_point = tuple(center)
    p.camera.up = (0, 1, 0)


def draw(items, out, lines, *, d=(1.0, 0.85, -1.5), moving=(), offset=(0, 0, 0), ghost=("box", "lid"), hide=(), red=(), clip_x=None, dist=210.0):
    d = (d[0], d[1], -d[2])                                   # 생성기 좌표 → 그리는 좌표 (Z 거울)
    flip = lambda o: (o[0], o[1], -o[2])
    offset = {k: flip(v) for k, v in offset.items()} if isinstance(offset, dict) else flip(offset)
    p = pv.Plotter(off_screen=True, window_size=SIZE)
    p.set_background("white")
    for it in items:
        if it.group in hide or it.name in hide:
            continue
        m = mesh(it)
        if it.group in moving:
            off = offset.get(it.name, (0, 0, 0)) if isinstance(offset, dict) else offset
            m = m.translate(off, inplace=False)
        if clip_x is not None:
            m = m.clip(normal=(1, 0, 0), origin=(clip_x, 0, 0), invert=False)
            if m.n_points == 0:
                continue
        op = 0.25 if it.group in ghost and it.group not in moving else 1.0
        col = "#ff6f00" if it.group in moving and it.kind == "panel" else it.color
        p.add_mesh(m, color=col, opacity=op, show_edges=False, smooth_shading=False,
                   edge_color="#555555", line_width=0.5)
        if op == 1.0:
            p.add_mesh(m.extract_feature_edges(30), color="#333333", line_width=1)
    for r in red:
        p.add_mesh(r, color="red", opacity=1.0)
    view(p, (25.5, 43, -30), d, dist)
    p.enable_parallel_projection()
    p.camera.parallel_scale = 62
    p.screenshot(out)
    p.close()
    caption(out, lines)


def render_all(report, groups, out_dir, tag=""):
    os.makedirs(out_dir, exist_ok=True)
    items = report["items"]
    src = f"생성기 {report['source']} · {'가공 보정 후 실제 모양' if report['mode'] == 'real' else '자를 선 그대로'} · 점퍼 {'있음' if report['jumper'] else '없음'}"
    outs = []

    def o(name):
        f = os.path.join(out_dir, f"{name}{tag}.png")
        outs.append(f)
        return f

    draw(items, o("00-iso-closed"), ["조립 완료 (뚜껑 포함), 앞·오른쪽·위에서", src], ghost=())
    draw(items, o("01-iso-open-front"), ["뚜껑 뗀 상태, 앞·오른쪽·위에서 (상자 반투명)", src], hide=("lid", "usb"))
    draw(items, o("02-iso-open-back"), ["뚜껑 뗀 상태, 뒤·왼쪽·위에서 (뒷벽 없음, 판3이 뒷면)", src], d=(-1.0, 0.9, 1.4), hide=("lid", "usb"), ghost=("box",))
    draw(items, o("03-section-x"), ["옆 단면 (X 25.5, 가운데에서 자름, 왼쪽에서 봄)", "앞 = 오른쪽 (TFT·지지판), 판1·판2 (등 맞댐), 판2–판3 사이 센서, 판3 = 뒷면 (왼쪽)", src],
         d=(-1.0, 0.0, 0.0001), hide=("usb",), ghost=(), clip_x=25.5, dist=300)
    draw(items, o("04-panel1-front"), ["판1 부품면, 앞·오른쪽·위에서 (상자·TFT·지지판·뚜껑 숨김)", "브레드보드 (레인)·꽂힌 듀폰·HW-764 (세움)·470µF·격벽·NodeMCU-32S", src],
         d=(0.7, 0.6, -1.5), hide=("lid", "usb", "box", "tft", "plate", "pen"), ghost=())
    order = ["box"]
    for k, (title, path, memo, hits, grp) in enumerate(report["steps"]):
        if path is None:
            continue
        g0 = grp.rstrip("*")
        shown = [i for i in items if i.group in order or i.group == g0]
        if isinstance(path, dict):   # 부품마다 경로 (점퍼 하우징): 앞 절반은 꽂힘, 가운데 하나는 홈 위로 내림, 나머지는 늘어진 자리
            ks = sorted(path)
            mid = {n: (0, 0, 0) if j < len(ks) // 2 else (path[n][2] if j == len(ks) // 2 else path[n][0]) for j, n in enumerate(ks)}
        else:
            mid = path[len(path) // 2] if len(path) > 2 else tuple(0.5 * (a + b) for a, b in zip(path[0], path[1]))
        bad = [(kk, h) for kk, h in hits.items() if h[5] == "부피"]
        red = []
        if bad:   # 최악 위치에 겹친 덩어리 빨강
            (mn, sn), h = max(bad, key=lambda kv: kv[1][0])
            off = h[3]
            mi = next(i for i in items if i.name == mn)
            si = next(i for i in items if i.name == sn)
            try:
                x = (bd.Pos(*off) * mi.shape).intersect(si.shape)
                v, t = x.tessellate(0.02, 0.2)
                red.append(pv.PolyData(np.array([(q.X, q.Y, -q.Z) for q in v]), np.hstack([[3, tri[0], tri[2], tri[1]] for tri in t]).astype(np.int64)))
            except Exception:
                pass
            mid = off
        nm = f"1{k}-step-{title.split()[0].replace(chr(39), 'p')}"
        draw(shown, o(nm), [f"단계 {title}", f"움직이는 것 = 주황 판 · 위치 {'하우징마다 (앞 절반 꽂힘)' if isinstance(mid, dict) else tuple(round(v, 1) for v in mid)} (경로 중간{' · 빨강 = 최악 간섭 자리' if red else ''})", memo],
             moving=(g0,), offset=mid, ghost=("box",), hide=("lid",) if g0 != "lid" else (), red=red, dist=260)
        if not grp.endswith("*"):
            order.append(g0)
    return outs
