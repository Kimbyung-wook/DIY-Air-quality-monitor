# -*- coding: utf-8 -*-
"""케이스 3D 조립 모델 (build123d). 2D 생성기 docs/gen_fold_case_draft.py 를 **읽기만** 함.

- 생성기는 git 커밋(기본 HEAD)에서 꺼내 임시 파일로 import (작업 트리에서 다른 세션이 고치는 중이어도 커밋된 판 기준).
  생성기 main 은 `if __name__ == "__main__"` 안이라 import 해도 파일을 쓰지 않음.
- 케이스 판 9장 + 보강판: 생성기 sheet_pieces()/doubler_pieces() 의 자를 선(도그본 포함)을 그대로 쓰고,
  가공 보정 후 실제 모양으로 바꿔 (real_2d) 판 두께로 밀어 올림.
- 부품: 생성기 상수 (docs/parts 값을 옮겨 적은 것)로 외곽 상자·원통 (부품 외곽 = 보수적 상자).

좌표 = 생성기와 같음 (mm): X 왼→오른 (안쪽 0~IW), Y 안쪽 바닥 0 → 뚜껑 아래면 IH, Z 앞벽 안쪽 0 → 뒤.
"""
import importlib.util
import os
import subprocess
import sys
import tempfile

import shapely
from shapely.geometry import Point, Polygon, box as sbox
from shapely.ops import unary_union

import build123d as bd

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", ".."))
GEN_REL = "docs/gen_fold_case_draft.py"

# ---------------------------------------------------------------- 가공 보정 모델 (생성기 2026-12-12 규칙을 3D 모양으로)
# 실제 공구 Ø3.0 (R 1.5), 업체 경로는 명목 Ø2.7 보정. 자를 선 → 실제 = "빈 곳"을 공구 중심 영역(침식 E)으로 줄였다가 실제 공구 R로 넓힘.
#  - 공구 한 번 홈 (도면 폭 ≤ 2.7): E 1.349 → 폭 3.0, 길이 +0.3 (생성기 PASS_GROW)
#  - 그보다 넓은 구멍·홈: E = 1.5 − POCKET_GROW/2 (생성기 POCKET_GROW: 0.40 → 2026-12-13 사용자 "0.3mm 으로 통일" 0.30)
#  - 바깥선 (곧은 변): E 1.349 → 한쪽 0.15 깎임 (생성기 OUT_SHRINK 모델값, 실측 평균 약 0.1)
#  - 바깥선에서 열린 노치·톱니 사이 (폭 8 미만, 2.7 초과): 포켓과 같음 (+POCKET_GROW)
#  - 안쪽 모서리는 공구 R 1.5로 둥글어짐 (도그본은 그 자리를 비움), 재료 쪽 볼록 모서리는 날카롭게 남음
#  - TFT 개구부: 사용자가 칼로 모서리를 직각으로 → 도면 사각 + 한쪽 0.2 (직각)
R_REAL = 1.5
E_PASS = 1.349
E_POCKET = 1.30   # 옛 기본 (+0.40). real_2d는 생성기 POCKET_GROW로 계산
TOOL_D = 2.7
OPEN_R = 4.0   # 바깥선 오목한 곳 (노치·톱니 사이·컷아웃) 가려내는 반지름: 폭 8 미만
QS = 12   # 원·호 나눔 (shapely quad_segs)
SIMPLIFY = 0.01   # 3D로 올리기 전 꼭짓점 줄임 (10 µm 이내 한 줄 위 점) → STEP 크기


_GEN_CACHE = {}


P3_NAMES = {"판3", "SEN68", "SHT45", "SEN6x 브레이크아웃", "GH 플러그·선"}


def on_p3(name):
    """판3에 붙는 부품 (테이프 제외): 판3·SEN68·SHT45·SEN6x 보드·GH·QT 커넥터·플러그."""
    return name in P3_NAMES or name.startswith("QT")


def load_gen(rev="HEAD", path=None):
    """생성기 모듈 읽기 (한 프로세스에서 rev·path마다 한 번만: 생성기 실행 약 6분, run_all.py가 여러 도구를 한 번에 돌림).
    rev = git 커밋 (기본 HEAD), path = 파일 경로 (작업 트리 판을 보려면)."""
    key = (rev, path)
    if key not in _GEN_CACHE:
        _GEN_CACHE[key] = _load_gen(rev, path)
    return _GEN_CACHE[key]


def _load_gen(rev="HEAD", path=None):
    if path is None:
        src = subprocess.run(["git", "-C", REPO, "show", f"{rev}:{GEN_REL}"], capture_output=True, check=True).stdout
        d = tempfile.mkdtemp(prefix="aqcad_")
        path = os.path.join(d, "gen_fold_case_draft.py")
        with open(path, "wb") as fh:
            fh.write(src)
        sha = subprocess.run(["git", "-C", REPO, "rev-parse", "--short", rev], capture_output=True, text=True, check=True).stdout.strip()
        gsha = subprocess.run(["git", "-C", REPO, "log", "-1", "--format=%h", rev, "--", GEN_REL], capture_output=True, text=True, check=True).stdout.strip()
        if gsha != sha:
            sha = f"{gsha} (검사 때 HEAD {sha})"   # 생성기를 마지막으로 바꾼 커밋
    else:
        sha = "작업 트리"
    spec = importlib.util.spec_from_file_location("gen_fold_case_draft_ro", path)
    g = importlib.util.module_from_spec(spec)
    stdout = sys.stdout
    try:
        spec.loader.exec_module(g)
    finally:
        sys.stdout = stdout
    g.CAD_SOURCE = sha
    return g


# ---------------------------------------------------------------- 2D: 자를 선 → 실제 모양
def _poly(pts):
    p = Polygon(pts)
    return p if p.is_valid else p.buffer(0)


def _hole_poly(g, h):
    if h[0] == "c":
        return Point(h[1], h[2]).buffer(h[3], quad_segs=QS)
    return _poly(g.path_flat(h[1], step_deg=5.0))


def _min_width(p):
    """구멍 최소 폭 (최소 회전 사각형 짧은 변)."""
    r = p.minimum_rotated_rectangle
    xs = list(r.exterior.coords)
    a = Point(xs[0]).distance(Point(xs[1]))
    b = Point(xs[1]).distance(Point(xs[2]))
    return min(a, b)


def _open_void(void, e):
    core = void.buffer(-e, quad_segs=QS, join_style="round")
    if core.is_empty:
        return core
    return core.buffer(R_REAL, quad_segs=QS, join_style="round")


def real_2d(g, outline_path, holes, mode="real", square_holes=()):
    """판 한 장의 2D 모양. mode = "real" (가공 보정 후 실제) | "drawn" (자를 선 그대로). square_holes = 직각으로 다듬는 구멍 index."""
    out = _poly(g.path_flat(outline_path, step_deg=5.0))
    hp = [_hole_poly(g, h) for h in holes]
    e_pocket = R_REAL - getattr(g, "POCKET_GROW", 0.40) / 2   # 생성기 POCKET_GROW (0.40 → 2026-12-13 0.30 통일)
    if mode == "drawn":
        return out.difference(unary_union(hp)) if hp else out
    # 바깥선: 재료 바깥 빈 곳을 열기 (E_PASS)
    minx, miny, maxx, maxy = out.bounds
    frame = sbox(minx - 10, miny - 10, maxx + 10, maxy + 10)
    fv = frame.difference(out)
    void_out = _open_void(fv, E_PASS)
    # 바깥선에서 열린 노치·톱니 사이 (폭 < 2 × OPEN_R): 포켓처럼 +0.40 (시험 조각 B 실측 2026-12-12: 6.10 → 6.52, 3.10 → 3.50)
    recess = fv.difference(fv.buffer(-OPEN_R, quad_segs=QS).buffer(OPEN_R, quad_segs=QS))
    # 공구 한 번 폭 (도면 ≤ 2.7, 판 한 장 노치 등)은 그대로 3.0 (E_PASS): 그보다 넓은 것만
    rw = TOOL_D / 2 + 0.01
    recess = recess.buffer(-rw, quad_segs=QS).buffer(rw, quad_segs=QS)   # 폭 2.7 이하 부분은 사라짐
    if not recess.is_empty:   # 노치 입구는 지름 8 원이 못 들어가 recess가 약 1.1 덜 옴 → 전체 빈 곳을 E_POCKET으로 연 것을 recess + 1.6 안에서만 씀
        void_out = void_out.union(_open_void(fv, e_pocket).intersection(recess.buffer(1.6, quad_segs=QS)))
    mat = out.difference(void_out)
    for i, p in enumerate(hp):
        if i in square_holes:
            minx, miny, maxx, maxy = p.bounds
            v = sbox(minx - 0.2, miny - 0.2, maxx + 0.2, maxy + 0.2)
        else:
            e = E_PASS if _min_width(p) <= TOOL_D + 1e-6 else e_pocket
            v = _open_void(p, e)
            if v.is_empty:   # 공구보다 좁은 구멍 (없어야 함)
                v = p
        mat = mat.difference(v)
    return mat


# ---------------------------------------------------------------- 2D → 3D
def _wire(coords):
    pts = list(coords)
    if pts[0] == pts[-1]:
        pts = pts[:-1]
    return bd.Wire.make_polygon([(x, y, 0) for x, y in pts], close=True)


def extrude_poly(poly, thickness, plane):
    """shapely (Multi)Polygon (로컬 XY) → plane 위에 두께만큼 (plane z 방향)."""
    geoms = list(poly.geoms) if hasattr(poly, "geoms") else [poly]
    solids = []
    for p in geoms:
        p = shapely.geometry.polygon.orient(p.simplify(SIMPLIFY), 1.0)
        f = bd.Face(_wire(p.exterior.coords), [_wire(r.coords) for r in p.interiors])
        solids.append(bd.extrude(f, thickness))
    part = solids[0] if len(solids) == 1 else bd.Compound(solids)
    return bd.Location(plane) * part


SOLDER_BUMP = 0.7   # TFT 구멍 앞면 납땜 돌기 높이 (생성기 문구 "돌기를 0.7 이하로 다듬고", 가정)


def tft_riser(g, top):
    """직접 납땜 TFT 선이 지지판을 넣는 동안 위로 나가 있는 자리 (선 다발 X·Z 그대로, 다발 아래 끝 ~ top). 검사용, 조립 모델에는 없음."""
    by0, _by1, bh = g.TFT_BUNDLE
    return box(g._hc - 6.5 * 2.54 - g.WIRE_D / 2, g._hc + 6.5 * 2.54 + g.WIRE_D / 2, by0, top, g.Z_TFT_BACK, g.Z_TFT_BACK + bh)


def box(x0, x1, y0, y1, z0, z1):
    return bd.Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * bd.Box(x1 - x0, y1 - y0, z1 - z0)


def cyl(cx, cy, cz, r, h, axis):
    """축 axis ('x' | 'y' | 'z') 방향 원통, 가운데 (cx, cy, cz), 길이 h."""
    c = bd.Cylinder(r, h)
    if axis == "x":
        c = bd.Rot(0, 90, 0) * c
    elif axis == "y":
        c = bd.Rot(90, 0, 0) * c
    return bd.Pos(cx, cy, cz) * c


# ---------------------------------------------------------------- 모델
class Item:
    def __init__(self, name, shape, group, color, kind="part"):
        self.name, self.shape, self.group, self.color, self.kind = name, shape, group, color, kind
        self.poly = self.plane = self.thick = None   # 판: 2D 모양 (판 좌표) + 놓는 면 + 두께 (뷰어가 브라우저에서 밀어 올림)


FOREX, TAPE_C, FOAM_C = "#e8eaed", "#d7a86e", "#fdd835"


def build(g, mode="real", jumper=False):
    """→ [Item]. group: box (상자: 앞벽·옆벽·바닥, 접착) | tft | plate | bundle (Z접기 패널 어셈블리 + 부품) | jumper | lid | usb."""
    items = []
    add = lambda *a, **k: items.append(Item(*a, **k))
    # sheet_pieces() 순서: 앞벽, 옆벽 왼 (USB), 옆벽 오른, 판1, 판2, 판3, TFT 지지판 (옛 지지판), 바닥, 뚜껑. 이름은 생성기 용어 그대로 씀
    sp = g.sheet_pieces()
    ROLE = ["앞벽", "옆벽 왼", "옆벽 오른", "판1", "판2", "판3", "TFT", "바닥", "뚜껑"]
    if len(sp) != len(ROLE) or not all(r in n for r, (n, *_x) in zip(ROLE, sp)):
        raise RuntimeError("sheet_pieces() 순서·이름이 바뀜: " + ", ".join(n for n, *_x in sp))
    pcs = {r: (n, o, h) for r, (n, o, h, _w) in zip(ROLE, sp)}
    TW, TP, IW, IH = g.TW, g.TP, g.IW, g.IH
    if mode == "master":   # 완성 크기 판 모양 (case_master, 가공 보정 없음). 보강판은 생성기 실제 모양 그대로
        import case_master
        mp = case_master.panels(case_master.CaseParams.from_gen(g))
        mp["TFT"] = mp["TFT 지지판"]

    def piece(role, plane, thick, group, label=None, square=()):
        n, o, h = pcs[role]
        shape = mp[role] if mode == "master" else real_2d(g, o, h, mode, square)
        add(label or n, extrude_poly(shape, thick, plane), group, FOREX, kind="panel")
        items[-1].poly, items[-1].plane, items[-1].thick = shape, plane, thick

    # 앞벽: 정면 (X, Y), Z −TW..0. TFT 개구부 = 구멍 0 (직각)
    piece("앞벽", bd.Plane((0, 0, -TW), x_dir=(1, 0, 0), z_dir=(0, 0, 1)), TW, "box", square=(0,))
    # 옆벽 왼: (Z, Y), X 0..−TW
    piece("옆벽 왼", bd.Plane((0, 0, 0), x_dir=(0, 0, 1), z_dir=(-1, 0, 0)), TW, "box", label="옆벽 왼")
    # 옆벽 오른: 생성기 판 좌표 (−Z, Y) → x_dir = −Z, y = +Y, 두께 방향 +X (X IW..IW+TW)
    piece("옆벽 오른", bd.Plane((IW, 0, 0), x_dir=(0, 0, -1), z_dir=(1, 0, 0)), TW, "box")
    # 바닥 (X, Z), Y 0..−TW / 뚜껑 Y IH+TW..IH
    piece("바닥", bd.Plane((0, 0, 0), x_dir=(1, 0, 0), z_dir=(0, -1, 0)), TW, "box")
    piece("뚜껑", bd.Plane((0, IH + TW, 0), x_dir=(1, 0, 0), z_dir=(0, -1, 0)), TW, "lid")
    # 지지판 (X, Y), Z Z_PLATE_F..+TP. 보강판 (X, Y), Z Z_PLATE_B..Z_DBL_B
    piece("TFT", bd.Plane((0, 0, g.Z_PLATE_F), x_dir=(1, 0, 0), z_dir=(0, 0, 1)), TP, "plate")
    for n, o, h, _w in g.doubler_pieces():
        dpl, dsh = bd.Plane((0, 0, g.Z_PLATE_B), x_dir=(1, 0, 0), z_dir=(0, 0, 1)), real_2d(g, o, h, "real" if mode == "master" else mode)
        add(n, extrude_poly(dsh, g.DBL_T, dpl), "plate", FOREX, kind="panel")
        items[-1].poly, items[-1].plane, items[-1].thick = dsh, dpl, g.DBL_T
    # Z접기 판: 판 좌표 (u, b), b = y + TONGUE. 판1·판3 X = u + CLR_SIDE, 판2 X = CLR_SIDE + BW − u (거울)
    c, T = g.CLR_SIDE, g.TONGUE
    piece("판1", bd.Plane((c, -T, g.Z_P1), x_dir=(1, 0, 0), z_dir=(0, 0, 1)), TP, "bundle")
    piece("판2", bd.Plane((c + g.BW, -T, g.Z_P2B), x_dir=(-1, 0, 0), z_dir=(0, 0, -1)), TP, "bundle")
    piece("판3", bd.Plane((c, -T, g.Z_P3), x_dir=(1, 0, 0), z_dir=(0, 0, 1)), TP, "bundle")

    # ---------------- TFT (앞벽에 먼저 붙음)
    lx0, lx1, ly0, ly1 = g.LCD_R
    tx0, tx1, ty0, ty1 = g.TFT_R
    add("TFT 화면 유리", box(lx0, lx1, ly0, ly1, g.Z_LCD_F, g.Z_TFT_PCB), "tft", "#263238")
    add("TFT PCB", box(tx0, tx1, ty0, ty1, g.Z_TFT_PCB, g.Z_TFT_BACK), "tft", "#1565c0")
    sx0, sx1, sy0, sy1 = g.SD_ZONE
    add("TFT SD 슬롯", box(sx0, sx1, sy0, sy1, g.Z_TFT_BACK, g.Z_SD_B), "tft", "#90a4ae")
    hx = g.TFT_X0 + g.TFT_W / 2
    half = 14 * 2.54 / 2
    pr = g._pin_row
    z_hdr = g.Z_TFT_BACK + g.TFT_HDR_H
    if getattr(g, "TFT_SOLDER", False):
        # 생성기 238e0d6 (사용자 2026-12-26 "핀헤더 다 뽑고 연선으로 다 땜해서 연결"): 핀헤더 없음. 구멍 앞면 납땜 돌기 (0.7 이하로 다듬음, 생성기 문구)
        # + PCB 뒷면 위 선 다발 TFT_BUNDLE (14가닥 4 × 4, 첫 굽힘 1.1 + 다발 4.4). 두 고정 사이 남는 선 (TFT_FREE)은 모양 없음 (늘어지는 선)
        for k in range(14):
            x = g._hc + (k - 6.5) * 2.54
            add(f"TFT 납땜 돌기 {k + 1:02d}", cyl(x, pr, g.Z_TFT_PCB - SOLDER_BUMP / 2, 0.8, SOLDER_BUMP, "z"), "tft", "#b0bec5")
        by0, by1, bh = g.TFT_BUNDLE
        add("TFT 선 다발", box(g._hc - 6.5 * 2.54 - g.WIRE_D / 2, g._hc + 6.5 * 2.54 + g.WIRE_D / 2, by0, by1, g.Z_TFT_BACK, g.Z_TFT_BACK + bh), "tft", "#455a64")
    elif True:
        add("TFT 핀헤더", box(hx - half, hx + half, pr - 1.27, pr + 1.27, g.Z_TFT_BACK, g.Z_TFT_BACK + g.TFT_HDR_H), "tft", "#212121")
    if getattr(g, "TFT_SOLDER", False):
        pass
    elif jumper:   # 핀 자르지 않음 (PIN_FULL), 점퍼 하우징이 덮음
        add("TFT 핀 (긴 핀)", box(hx - half + 0.95, hx + half - 0.95, pr - 0.32, pr + 0.32, z_hdr, z_hdr + g.PIN_FULL), "tft", "#ffd54f")
        for k in range(14):   # 하우징 하나씩 (T01~T14, ▲ 핀 1 = 왼쪽 가정): 뷰어가 차례로 꽂음 (사용자 2026-12-12)
            x0 = hx - 7 * g.DUPONT_W + k * g.DUPONT_W
            add(f"TFT 점퍼 하우징 T{k + 1:02d}", box(x0 + 0.01, x0 + g.DUPONT_W - 0.01, pr - g.DUPONT_W / 2, pr + g.DUPONT_W / 2, z_hdr, g.Z_TFT_BACK + g.JUMPER_Z), "jumper", "#6d4c41")
    else:        # 핀 2만 남기고 선 납땜 (DEC-HW-11): 핀 + 납땜 선 Ø1.1 곧은 부분 (핀 끝까지)
        add("TFT 핀·납땜 선", box(hx - (13 * 2.54 / 2 + g.WIRE_D / 2), hx + (13 * 2.54 / 2 + g.WIRE_D / 2), pr - g.WIRE_D / 2, pr + g.WIRE_D / 2, z_hdr, g.Z_PIN_B), "tft", "#ffd54f")

    # ---------------- 양면 테이프 1T (생성기 foam_tapes)
    for k, (nm, x0, x1, y0, y1, z0, z1) in enumerate(g.foam_tapes()):
        grp = "tft" if nm.startswith("TFT") else "bundle"
        add(f"테이프 {nm} #{k}", box(x0, x1, y0, y1, z0, z1), grp, FOAM_C, kind="tape")

    # ---------------- 판1 부품 (앞 = −Z)
    zp1 = g.Z_P1
    if hasattr(g, "WALL_TABS"):   # 격벽 ㄷ자 탭 → 판1 닫힌 슬롯 (판 두께만큼 들어감, 생성기 09f7601·f625da1)
        for nm, (ty0, ty1) in zip(("아래", "위"), g.WALL_TABS):
            add(f"격벽 탭 {nm}", box(g.WALL_R[0], g.WALL_R[1], ty0, ty1, zp1, zp1 + g.TP), "bundle", "#ffb300")
    for p in g.PARTS:
        k, _c, x0, x1, y0, y1, h, lab, _f = p
        za, zb = g.part_body_z(p)
        if lab == "NodeMCU-32S":
            pcb = box(x0 + (g.MCU_L - g.MCU_PCB_L), x1, y0, y1, zb - g.PCB_T, zb)
            comp = box(x0 + (g.MCU_L - g.MCU_PCB_L), x1, y0, y1, za, zb - g.PCB_T)   # 부품 외곽 (보수적: 판 전체 덮음)
            usb = box(x0, x0 + g.USB_D, g.USB_Y - g.USB_W / 2, g.USB_Y + g.USB_W / 2, g.USB_Z - g.USB_H / 2, g.USB_Z + g.USB_H / 2)
            add(lab, pcb.fuse(comp).fuse(usb), "bundle", "#3949ab")
        elif lab.startswith(f"{g.CAP_UF}µF"):
            ax = "x" if x1 - x0 > y1 - y0 else "y"   # 가로로 누운 캡 (생성기 a48b5cd 470µF: 길이 = X), 옛 1000µF도 길이 쪽이 축
            add(lab, cyl((x0 + x1) / 2, (y0 + y1) / 2, (za + zb) / 2, g.CAP_D / 2, max(x1 - x0, y1 - y0), ax), "bundle", "#c62828")
        elif lab == "ZE07-CO":
            # 생성기 a690755 (v3, 2026-12-25): 아랫면 쇠 막대 ZE_EL_H가 판2에 닿아 PCB가 ZE_LIFT 뜸, 칩·핀은 아랫면에서 (옛 판은 ZE_LIFT 없음 = 0)
            zl = g.Z_P2B + getattr(g, "ZE_LIFT", 0.0)
            pcb = box(x0, x1, y0, y1, zl, zl + g.ZE_PCB)
            can = cyl(g.ZE_C[0], g.ZE_C[1], zl + g.ZE_PCB + g.ZE_CAN_H / 2, g.ZE_CAN_D / 2, g.ZE_CAN_H, "z")
            add(lab, pcb.fuse(can), "bundle", "#2e7d32")
            if hasattr(g, "ZE_BAR_X"):
                for k, bx in enumerate(g.ZE_BAR_X):
                    cx, cy = g.ze_xy(bx, g.ZE_BAR_YB)
                    add(f"ZE07 쇠 막대 {k + 1}", cyl(cx, cy, g.Z_P2B + g.ZE_LIFT / 2, g.ZE_BAR_D / 2, g.ZE_LIFT, "z"), "bundle", "#90a4ae")
                for k, (cx0, cx1, cy0, cy1) in enumerate(g.ZE_CHIPS):
                    (ax, ay), (bx_, by) = g.ze_xy(cx0, cy0), g.ze_xy(cx1, cy1)
                    add(f"ZE07 아랫면 칩 {k + 1}", box(min(ax, bx_), max(ax, bx_), min(ay, by), max(ay, by), zl - g.ZE_CHIP_H, zl), "bundle", "#263238")
                for n, px_, py_ in g.ZE_PINS:   # 핀 0.64 □, 판2에 눌러 박음 (6번 제거 = 뿌리 받침만)
                    h = g.ze_pin_len(n)
                    add(f"ZE07 핀 {n}", box(px_ - 0.32, px_ + 0.32, py_ - 0.32, py_ + 0.32, zl - h, zl), "bundle", "#ffd54f")
        elif lab == "SEN6x 브레이크아웃" and hasattr(g, "BRK_PCB_X"):
            # 생성기 4dd5ad2 (사용자 2026-12-25 "둘 다 세우는 배치로 해줘"): SEN68 옆면에 세움. PCB (X BRK_PCB_X~BRK_X1) + GH 커넥터 몸통 (부품면, 판2 쪽 긴 변)
            # 부품 외곽 X BRK_X0은 SHT45 위로 걸치지만 판3에서 QT·GH 높이부터라 생성기처럼 PCB·GH·QT만 둠 (다른 작은 부품은 모름)
            zt, zbt = g.Z_P3 - g.BRK_TOP, g.Z_P3 - g.BRK_ZB
            pcb = box(g.BRK_PCB_X, g.BRK_X1, y0, y1, zt, zbt)
            gi = getattr(g, "BRK_GH_IN", 0.0)   # 생성기 60ead8e (공식 STEP): GH 몸통은 보드 윗변에서 0.7 안쪽 ~ 4.75 (~~변에 붙음 ~ 4.5~~)
            ghb = box(g.BRK_X0, g.BRK_PCB_X, g.GH_BOX[2], g.GH_BOX[3], zt + gi, zt + g.BRK_GH_D)
            add(lab, pcb.fuse(ghb), "bundle", "#283593")
        elif lab == "SEN68" and hasattr(g, "SEN_STEP"):
            # 생성기 60ead8e (공식 STEP 2026-12-29): 커넥터 면 B (판2 쪽 = −Z) 쪽 단 두께 SEN_STEP[0], 둘레 SEN_STEP[1] 들어감. 옆면 홈은 모양 없음
            st, si = g.SEN_STEP
            add(lab, box(x0, x1, y0, y1, za + st, zb).fuse(box(x0 + si, x1 - si, y0 + si, y1 - si, za, za + st)), "bundle", "#2e7d32")
        elif lab == "SCD41":
            rx0, rx1, ry0, ry1 = g.RISER_R
            add("SCD41 받침 (3T × 4)", box(rx0, rx1, ry0, ry1, g.Z_P2B + g.TAPE_T, g.Z_P2B + g.TAPE_T + g.RISER_H), "bundle", FOREX, kind="panel")
            add(lab, box(x0, x1, y0, y1, za, zb), "bundle", "#2e7d32")
        else:
            add(lab, box(x0, x1, y0, y1, za, zb), "bundle", {"P1": "#8d6e63", "P2": "#2e7d32", "P3": "#2e7d32"}[k])
    # 레인에 꽂힌 듀폰 (칸 × 단), AMS 칸(마지막)은 모듈 자체
    rows = g.LANE_ROWS["레인"]
    ncol = g.LANE_NCOL["레인"]
    for (blk, col), use in g.LANE_SLOTS.items():
        if col == ncol - 1:
            continue
        yc = g.LANE_COLS[blk][col]
        for r, nm in use.items():
            i = rows.index(r)
            z1 = zp1 - g.LANE_TAPE_T - getattr(g, "LANE_ROW_Z0", 0.0) - i * g.LANE_P   # 브레드보드 (a48b5cd): 구멍 줄이 높이 가운데
            add(f"레인 듀폰 {nm}", box(g.LANE_ENT_X, g.LANE_X_END, yc - g.LANE_P / 2 + 0.05, yc + g.LANE_P / 2 - 0.05, z1 - g.LANE_P + 0.05, z1 - 0.05), "bundle", "#6d4c41")
    # STEMMA QT 플러그 (브레이크아웃 부품면, 판3 쪽에서 −Z)
    if hasattr(g, "QT_PLUGS"):   # 생성기 4dd5ad2: 플러그 4곳 (이름, 커넥터 몸통, 플러그 + 곧은 선, 판3에서 깊이 Z0~Z1). SHT45 쪽 몸통은 SHT45 상자 안
        for nm, body, plug, (d0, d1) in g.QT_PLUGS:
            if (d0, d1) == tuple(g.QT_BRK_Z):
                add(f"{nm} 커넥터", box(*body, g.Z_P3 - d1, g.Z_P3 - d0), "bundle", "#eeeeee")
            add(f"{nm} 플러그", box(*plug, g.Z_P3 - d1, g.Z_P3 - d0), "bundle", "#6d4c41")
        if hasattr(g, "QT_EMPTY_BODY"):   # 생성기 b75cc98 (사용자 사진 2026-12-26): SEN6x 보드 아래 QT는 빔 → 커넥터 몸통만
            d0, d1 = g.QT_BRK_Z
            add("SEN6x 빈 QT 커넥터", box(*g.QT_EMPTY_BODY, g.Z_P3 - d1, g.Z_P3 - d0), "bundle", "#eeeeee")
        x0, x1, y0, y1 = g.GH_BOX   # GH 플러그 + 선: 보드 윗변 ~ + GH_ROOM (판2 쪽으로 꺾음, 생성기 MOVE_BOX와 같음)
        add("GH 플러그·선", box(x0, x1, y0, y1, g.Z_P3 - g.BRK_TOP - g.GH_ROOM, g.Z_P3 - g.BRK_TOP + getattr(g, "BRK_GH_IN", 0.0)), "bundle", "#6d4c41")   # 60ead8e: 입구 0.7 안쪽부터
    zq = g.Z_P3 - getattr(g, "Z_BRK_TOP", 0.0)
    if hasattr(g, "QT_PLUGS"):
        pass
    elif hasattr(g, "GH_BOX"):   # GH 플러그 + 선 자리 (생성기 ed59bdf, 사용자 실물 "약 3mm"): 브레이크아웃 부품면 ~ 판2 − WIRE_CLR (선을 판2 쪽으로 꺾음)
        x0, x1, y0, y1 = g.GH_BOX
        add("GH 플러그·선", box(x0, x1, y0, y1, g.Z_P3 - (g.GAP2 - g.WIRE_CLR), zq), "bundle", "#6d4c41")
    for nm, (x0, x1, y0, y1) in ((("QT① 플러그", g.QT1_PLUG), ("QT② 플러그", g.QT2_PLUG)) if not hasattr(g, "QT_PLUGS") else ()):
        add(nm, box(x0, x1, y0, y1, zq - g.QT_PLUG_H, zq), "bundle", "#6d4c41")
    # 테이프 힌지 천 테이프 0.3 (U자: 부품면 띠 + 판 끝 감김)
    t = g.HINGE_TAPE_T
    xa, xb = IW - c - g.TAPE1_WD, IW - c - g.HOLE_W
    for k, (y0, y1) in enumerate(g.TAPES1):
        add(f"테이프 힌지 1 #{k}", box(xa, xb, y0, y1, zp1 - t, zp1).fuse(box(xb, xb + t, y0, y1, zp1 - t, g.Z_P2B + t)).fuse(box(xa, xb, y0, y1, g.Z_P2B, g.Z_P2B + t)),
            "bundle", TAPE_C, kind="tape")
    xa, xb = c + g.EDGE_REC, c + g.EDGE_REC + g.TAPE_WD
    for k, (y0, y1) in enumerate(g.TAPES2):
        add(f"테이프 힌지 2 #{k}", box(xa, xb, y0, y1, g.Z_P2B, g.Z_P2B + t).fuse(box(xa - t, xa, y0, y1, g.Z_P2B, g.Z_P3)).fuse(box(xa, xb, y0, y1, g.Z_P3 - t, g.Z_P3)),
            "bundle", TAPE_C, kind="tape")

    # ---------------- USB-C 플러그 몸통 (왼쪽 옆벽 구멍으로, 리셉터클 입구 = 보드 왼쪽 끝)
    xm = g.MCU_X0
    add("USB-C 플러그 몸통", box(xm - g.PLUG_L, xm, g.USB_Y - g.PLUG_W / 2, g.USB_Y + g.PLUG_W / 2, g.USB_Z - g.PLUG_T / 2, g.USB_Z + g.PLUG_T / 2), "usb", "#424242")
    # ---------------- 터치펜 (생성기 0dd6a2a pen_check, 사용자 실측·사진): 뚜껑 구멍으로 위에서 꽂음, 머리 밑면이 뚜껑 윗면에 걸림
    if hasattr(g, "PEN_XZ"):   # 펜은 하나 = 오른쪽 구멍 (PEN_XZ). 왼쪽 구멍 (PEN_SPOTS, e7a01e3)은 조립 단계에서 옮겨 검사
        px, pz = g.PEN_XZ
        top = IH + TW
        tip = top - g.PEN_HEAD[1]
        r = g.PEN_D / 2
        add("터치펜 몸통", cyl(px, tip + g.PEN_HEAD[1] / 2, pz, r, g.PEN_HEAD[1], "y"), "pen", "#1e88e5")
        ring = cyl(px, tip + g.PEN_BUMP[0], pz, r + g.PEN_BUMP[1], 0.6, "y").cut(cyl(px, tip + g.PEN_BUMP[0], pz, r, 0.6, "y"))
        add("터치펜 돌기", ring, "pen", "#1565c0")   # 몸통 둘레 고리 (+0.25, 길이 0.6 가정)
        add("터치펜 머리", cyl(px, top + (g.PEN_L - g.PEN_HEAD[1]) / 2, pz, g.PEN_HEAD[0] / 2, g.PEN_L - g.PEN_HEAD[1], "y"), "pen", "#0d47a1")
    return items


def path_intended(mov, stat):
    """조립 경로에서 지나가며 눌리는 것을 의도한 쌍 → 이유, 아니면 None."""
    if mov == "터치펜 머리" and stat == "뚜껑":
        return "머리 밑면이 뚜껑 윗면에 걸림 (생성기 pen_check)"
    if mov == "터치펜 돌기" and stat == "뚜껑":
        return "돌기 (Ø4.0)가 구멍 Ø3.6을 한쪽 0.2 눌러 지나 '살짝 걸림' (생성기 pen_check)"
    return None


# 의도한 맞닿음·겹침 (검사에서 뺄 쌍): 꽂는 것끼리 등
def intended(a, b):
    s = {a.name, b.name}
    if "터치펜 머리" in s and "뚜껑" in s:
        return "머리 밑면이 뚜껑 윗면에 걸림 (생성기 pen_check)"
    if "USB-C 플러그 몸통" in s and "NodeMCU-32S" in s:
        return "플러그 ↔ 리셉터클 (꽂힘)"
    if any(n.startswith("TFT 납땜 돌기") for n in s) and any(n.startswith("테이프 TFT ↔ 앞벽") for n in s):
        return "허용: 생성기 238e0d6 문구대로 테이프는 구멍 줄을 비우고 붙임 (foam_tapes 자리는 구멍 줄을 안 비움 → 도면 쪽 확인)"
    if any(n.startswith("TFT 점퍼") for n in s) and any(n.startswith("TFT 핀") for n in s):
        return "점퍼 ↔ 핀 (꽂힘)"
    if "SHT45" in s and any(n.startswith("QT") and n.endswith("플러그") for n in s):
        return "플러그 ↔ QT 커넥터 (꽂힘): 생성기 60ead8e 입구가 보드 변에서 0.7 안쪽 (공식 STEP), SHT45 상자는 커넥터 포함 외곽"
    if any(n.startswith("ZE07 핀") for n in s) and "판2" in s:
        return "핀을 판2에 눌러 박음 (구멍 없음, 생성기 ZE_PIN_IN)"
    if any(n.startswith("ZE07 핀") for n in s) and "ZE07-CO" in s:
        return "핀 ↔ ZE07 PCB (같은 모듈)"
    if any(n.startswith("레인 듀폰") for n in s) and any(n.startswith("레인 5단") or n.startswith("레인 브레드보드") for n in s):
        return "듀폰 ↔ 레인 소켓 (꽂힘)"
    if any(n.startswith("레인 듀폰") for n in s) and any(n.startswith("테이프 힌지 1") for n in s):
        return "허용 (사용자 2026-12-12 \"그대로 둠\"): 레인 맨 아래 단 듀폰이 테이프 힌지 1 (천 테이프 0.3)을 약 0.1 누름 (레인 테이프 0.2)"
    if any(n.startswith("격벽 탭") for n in s) and "판1" in s:
        return "허용 (사용자 2026-12-13 \"눌려도 좋아. A 안으로\", 모따기 없음): 격벽 탭 직각 모서리가 판1 슬롯 끝 반원 (R 1.5)에 약 0.2 눌림"
    return None
