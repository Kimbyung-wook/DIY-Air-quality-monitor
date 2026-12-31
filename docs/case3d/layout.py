"""3D 프린터용 곡면 케이스 배치안 (PCB판). 사용자 2026-12-29.

좌표는 PCB 도면과 같음: X 앞에서 본 오른쪽, Y 위 (PCB 아래 변 0), Z 뒤쪽 (옛 앞벽 안쪽 0). 모델 안에서는 z = -Z (오른손 좌표).
실행: docs/cad/.venv/Scripts/python.exe docs/case3d/layout.py  → 간섭·틈·개구부 넓이 검사, out/*.stl·*.step
"""
import math
import pathlib
import sys

from build123d import Align, Axis, Box, Compound, Cylinder, Location, Plane, Polyline, Pos, Rot, chamfer, export_step, export_stl, extrude, fillet, make_face

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.dont_write_bytecode = True
sys.path[:0] = [str(ROOT / "docs/parts/models3d"), str(ROOT / "docs/pcb")]
import gen_concept as C  # noqa: E402  (PCB 부품 자리의 기준)
import models as M  # noqa: E402

OUT = pathlib.Path(__file__).parent / "out"
MIN = (Align.MIN,) * 3
CEN = (Align.CENTER,) * 3

# ── 겉모양 ──────────────────────────────────────────
T = 2.4                                   # 벽 두께
X0, X1 = -5.4, 56.4                       # 바깥 폭 61.8
Z0, Z1 = -6.0, C.WALL_IN + T              # 앞면, 뒷면
Y0, Y1 = -6.4, 91.0                       # 몸통 아래·위 (발 제외)
FOOT = 5.0                                # 발: 바닥 통기구와 책상 사이
FOOT_W, FOOT_D, FOOT_R = 10.0, 16.0, 1.2    # 다리 폭 (X), 깊이 (Z), 끝 모서리 둥글기
RT, RD = 10.0, 5.0                        # 앞에서 본 위·아래 모서리 둥글기 (출력 때는 세로 벽이라 커도 됨)
FR = 1.5                                  # 앞면·뒷면 둘레 (출력 바닥에 닿는 모서리)는 작게 (사용자 2026-12-29)
SPLIT = C.PCB_FRONT                       # 앞 껍데기 / 뒤 껍데기를 나누는 면 (PCB 앞면)
# ── 화면 (TFT 모델: 14핀이 위) ───────────────────────
GLASS_F = C.TFT_PCB_BACK - 1.6 - 4.0      # 유리 앞면 Z
LCD_X = 25.5
ACT = (LCD_X - 19.0, C.TFT_TOP - 68.26, LCD_X + 19.0, C.TFT_TOP - 18.26)        # 빛나는 부분 50 x 38 (사용자 실측 2026-12-31), 가운데 자리는 같은 계열 도면
WIN = 0.5                                 # 창 = 표시 영역 + 한쪽 0.5
LIP_GAP = 0.5                             # 창 테두리 ↔ 유리 (닿으면 터치가 눌림)
TFT_HOLES = [(LCD_X + s * 18.75, C.TFT_TOP - t) for s in (-1, 1) for t in (6.75, 74.25)]
# ── 뒤 칸 센서 ───────────────────────────────────────
SEN_X, SEN_Y = 24.2, 0.5                  # SEN68: 입구가 아래, 팬 출구가 위
SEN_FA = C.WALL_IN - 1.0                  # 면 A (폼 1.0을 사이에 두고 뒷벽)
FAN = (SEN_X + 12.8, SEN_Y + 42.4)
IN_SQ = (SEN_X + 19.3, SEN_Y + 6.7)       # □7
IN_RD = (SEN_X + 7.4, SEN_Y + 6.7)        # Ø6
SHT_X, SHT_Y = 0.3, 0.9
SHT_FACE = C.WALL_IN - 2.2                # SHT45 보드 부품면 (칩이 뒷벽을 봄). QT 커넥터 2.96은 뒷벽을 1.0 파낸 자리에
SHT_C = (SHT_X + 8.89, SHT_Y + 12.7)
BRK_Z = 27.5                              # SEN6x 보드 GH 변
SCD_C = C.SCD_C
SCD_TOP = C.WALL_IN - 0.5                 # SCD41 센서 면 (폼 0.5)
ZE_C = (C.ZE_XY[0] + 11.48, C.ZE_XY[1] + 12.77)
FILE = {"화면": "tft", "NodeMCU": "mcu", "PCB": "pcb", "소켓": "sockets", "PCB 부품": "tall", "SEN68": "sen68", "SHT45": "sht45", "SEN6x 보드": "sen6x",
        "SCD41": "scd41", "ZE07": "ze07", "펜": "pen"}
SCREW_X, SCREW_Y = (2.2, 48.8), -3.7       # M2.5 나사 두 개 (뒤에서). 위쪽은 걸침 턱
PEN_D = 5.0                               # 펜 3.5 + 한쪽 0.75 (펜 굵기 오차·출력 찌꺼기, 사용자 2026-12-29)
PEN = [(0.0, 2.0), (51.0, 2.0)]           # 터치펜 (X, Z)


def bx(x0, x1, y0, y1, z0, z1):
    """케이스 좌표 상자 → 모델 (z = -Z)."""
    return Pos(x0, y0, -z1) * Box(x1 - x0, y1 - y0, z1 - z0, align=MIN)


def cz(x, y, z0, z1, d):
    return Pos(x, y, -(z0 + z1) / 2) * Cylinder(d / 2, z1 - z0, align=CEN)


def cy(x, z, y0, y1, d):
    return Pos(x, (y0 + y1) / 2, -z) * (Rot(90, 0, 0) * Cylinder(d / 2, y1 - y0, align=CEN))


def rim(b):
    """앞면·뒷면 둘레 모서리를 FR 만큼만 둥글게. 두 면은 평면 (출력 바닥)."""
    f = b.faces().sort_by(Axis.Z)
    return fillet(f[0].edges() + f[-1].edges(), FR)


def body(o=0.0):
    """겉모양을 안으로 o 만큼 줄인 덩어리. 앞뒤가 평면인 둥근 네모 기둥."""
    b = bx(X0 + o, X1 - o, Y0 + o, Y1 - o, Z0 + o, Z1 - o)
    e = b.edges().filter_by(Axis.Z)
    b = fillet([x for x in e if x.center().Y > 40], RT - o)
    b = fillet([x for x in b.edges().filter_by(Axis.Z) if x.center().Y < Y0 + o + 0.1], RD - o)
    return rim(b) if o == 0 else b


def outline(y0, y1):
    """몸통과 같은 평면 윤곽의 기둥 (다리)."""
    b = bx(X0, X1, y0, y1, Z0, Z1)
    return fillet(b.edges().filter_by(Axis.Y), FR)


def prof(axis, pts, a0, a1):
    """(가로, 케이스 Z) 다각형을 a0~a1로 민 기둥. axis: 'x' = 가로가 X, 'y' = 가로가 Y."""
    pl = Plane(origin=(0, a1, 0), x_dir=(1, 0, 0), z_dir=(0, -1, 0)) if axis == "x" else Plane(origin=(a0, 0, 0), x_dir=(0, 1, 0), z_dir=(1, 0, 0))
    f = pl * make_face(Polyline(*[(u, -z) for u, z in pts], close=True))
    return extrude(f, a1 - a0)


def bracket(axis, w, tip, z, d, thick, a0, a1):
    """벽 w에서 tip까지 나온 턱. z = PCB에 닿는 면, d = 출력 바닥 쪽 (+1 뒤, -1 앞), 밑은 45도라 받침 없이 뽑힘."""
    n = abs(tip - w)
    return prof(axis, [(w, z), (tip, z), (tip, z + d * thick), (w, z + d * (thick + n))], a0, a1)


def feet():
    """네 다리: 바깥면은 몸통 벽면과 한 면, 사이는 둥근 아치, 끝 모서리도 둥글게 (사용자 2026-12-29)."""
    b = outline(Y0 - FOOT, Y0 + RD)
    void = bx(X0 + FOOT_W, X1 - FOOT_W, Y0 - FOOT - 9, Y0, Z0 - 9, Z1 + 9) + bx(X0 - 9, X1 + 9, Y0 - FOOT - 9, Y0, Z0 + FOOT_D, Z1 - FOOT_D)
    inner = [e for e in void.edges().filter_by(Axis.Y) if X0 < e.center().X < X1 and -Z1 < e.center().Z < -Z0]
    void = fillet(inner, 5.0)                                             # 다리 안쪽 모서리
    void = fillet(void.faces().sort_by(Axis.Y)[-1].edges().filter_by(lambda e: X0 - 8 < e.center().X < X1 + 8 and -Z1 - 8 < e.center().Z < -Z0 + 8), 3.5)   # 아치
    b = b - void
    low = [e for e in b.edges() if e.bounding_box().max.Y < Y0 + 0.01]
    b = fillet(low, FOOT_R)
    return b - body(T)


# ── 뒷면 무늬: 잎맥 (줄기 + 비스듬한 짧은 줄). 벽에 붙여도 LEAF_H 만큼 떠서 공기가 통함 ──
LEAF_H, LEAF_W, LEAF_IN, LEAF_C = 3.0, 2.4, 0.6, 0.15    # 벽에서 띄우는 높이, 줄 폭, 뒷면 홈 깊이, 홈 한쪽 틈
VEIN = 14.0                               # SEN68 쪽 다른 줄의 길이 (팬에서 나온 공기가 옆으로 빠지게 짧게)
STEM_X, SLOPE, PITCH, SOLID_Y0 = 22.4, 30.0, 10.0, 12.0    # 줄기 X, 기울기, 세로 간격, 이어진 줄 (SEN68 입구 ↔ 출구)
HOLES = [(*FAN, 10.75), (*IN_RD, 3.7), (*IN_SQ, 5.4), (*SHT_C, 6.2), (*ZE_C, 6.0), (*SCD_C, 5.0)]


def on_back(x, y, m=1.8):
    """뒷면 평면 안 (둘레에서 m 안쪽)인지."""
    if not (X0 + m < x < X1 - m and Y0 + m < y < Y1 - m):
        return False
    for cx, s in ((X0 + RT, -1), (X1 - RT, 1)):
        if s * (x - cx) > 0 and y > Y1 - RT and math.hypot(x - cx, y - Y1 + RT) > RT - m:
            return False
    return True


def leaf_lines():
    """무늬 선 (x0, y0, x1, y1). 모두 줄기에서 뻗어 한 조각으로 이어짐."""
    c, sn = math.cos(math.radians(SLOPE)), math.sin(math.radians(SLOPE))
    ls = [(STEM_X, Y0 + 1.8, STEM_X, Y1 - 1.8)]
    avoid = HOLES + [(x, SCREW_Y, 2.7) for x in SCREW_X]
    for side in (1, -1):
        for k in range(-3, 9):
            y0 = SOLID_Y0 + k * PITCH
            u = 0.0
            while on_back(STEM_X + side * u * c, y0 + u * sn, 1.8 + LEAF_W / 2) and all(
                    math.hypot(STEM_X + side * u * c - hx, y0 + u * sn - hy) > hr + LEAF_W / 2 + 1.4 for hx, hy, hr in avoid):
                u += 0.25
            if side == 1 and k == 0:
                print("  입구와 출구를 나누는 줄 끝 X", round(STEM_X + u * c, 1), "(바깥 끝", X1, ")")
            elif u > 14 and side == 1:
                u = min(u, VEIN)
            if u > 4:
                ls.append((STEM_X, y0, STEM_X + side * u * c, y0 + u * sn))
    return ls


def leaf(groove=False):
    """무늬 조각 (따로 출력, 뒷면 홈에 양면 테이프). groove = 뒷면에 파는 홈."""
    out = []
    w, r0 = LEAF_W + (2 * LEAF_C if groove else 0), None
    za, zb = (Z1 - LEAF_IN - 0.1, Z1 + 1) if groove else (Z1 - LEAF_IN, Z1 + LEAF_H)
    for x0, y0, x1, y1 in leaf_lines():
        L, a = math.hypot(x1 - x0, y1 - y0), math.degrees(math.atan2(y1 - y0, x1 - x0))
        s = Box(L + w, w, zb - za, align=CEN)
        s = fillet(s.edges().filter_by(Axis.Z), w / 2 - 0.01)
        out.append(Pos((x0 + x1) / 2, (y0 + y1) / 2, -(za + zb) / 2) * (Rot(0, 0, a) * s))
    if groove:
        return out
    b = out[0]
    for s in out[1:]:
        b = b + s
    return b


def wall_air():
    """벽에 딱 붙였을 때: 무늬 사이 틈으로 구멍마다 공기가 드나드는 넓이 (0.25 격자)와 서로 이어진 구멍."""
    from collections import deque
    g = 0.25
    nx, ny = int((X1 - X0) / g), int((Y1 - Y0) / g)
    ls = leaf_lines()

    def rib(x, y):
        for a, b, c, d in ls:
            q = max(0, min(1, ((x - a) * (c - a) + (y - b) * (d - b)) / ((c - a) ** 2 + (d - b) ** 2)))
            if math.hypot(x - a - q * (c - a), y - b - q * (d - b)) < LEAF_W / 2:
                return True
        return False
    free = [[not rib(X0 + (i + .5) * g, Y0 + (j + .5) * g) for j in range(ny)] for i in range(nx)]
    names = ["SEN68 출구", "SEN68 입구 Ø6", "SEN68 입구 □7", "SHT45", "ZE07", "SCD41"]
    seen_all = {}
    for n, (hx, hy, hr) in zip(names, HOLES):
        dist = {}
        dq = deque()
        for i in range(nx):
            for j in range(ny):
                if math.hypot(X0 + (i + .5) * g - hx, Y0 + (j + .5) * g - hy) < hr:
                    dist[i, j] = 0
                    dq.append((i, j))
        edge = 0
        while dq:
            i, j = dq.popleft()
            for u, v in ((i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)):
                if not (0 <= u < nx and 0 <= v < ny):
                    edge += 1
                elif free[u][v] and (u, v) not in dist:
                    dist[u, v] = 1
                    dq.append((u, v))
        ring = min(sum(1 for k in range(720) if (lambda x, y: X0 < x < X1 and Y0 < y < Y1 and not rib(x, y))(hx + q * math.cos(k * math.pi / 360), hy + q * math.sin(k * math.pi / 360))) / 720 * 2 * math.pi * q
                   for q in (hr + 1 + 0.5 * m for m in range(8)))
        seen_all[n] = dist
        near = [m for m, (a, b, _r) in zip(names, HOLES) if m != n and (int((a - X0) / g), int((b - Y0) / g)) in dist]
        print(f"  벽에 붙임: {n}: 구멍 둘레 {ring * LEAF_H:.0f} mm2, 가장자리 {edge * g * LEAF_H:.0f} mm2, 이어진 구멍 {near}")


def parts():
    """이름 → 실제 모양 (그림용)."""
    p = {}
    p["화면"] = Pos(LCD_X - 21.5, C.TFT_TOP, -(GLASS_F + 8.4)) * (Rot(0, 0, -90) * M.tft())
    p["NodeMCU"] = Pos(*C.MOD_XY, -(C.PCB_FRONT - C.MCU_SOCKET - C.HDR_PLASTIC)) * M.nodemcu()
    p["PCB"] = bx(*C.PCB_X, *C.PCB_Y, C.PCB_FRONT, C.PCB_BACK)
    p["소켓"] = Compound(children=[
        bx(C.J2_X - 17.78, C.J2_X + 17.78, C.J2_Y - 1.25, C.J2_Y + 1.25, C.PCB_FRONT - C.TFT_SOCKET, C.PCB_FRONT),
        bx(C.J4_X - 5.08, C.J4_X + 5.08, C.J4_Y - 1.25, C.J4_Y + 1.25, C.PCB_FRONT - C.TFT_SOCKET, C.PCB_FRONT),
        *[bx(C.MCU_PIN0 - 1.27, C.MCU_PIN0 + 18 * 2.54 + 1.27, r - 1.25, r + 1.25, C.PCB_FRONT - C.MCU_SOCKET - C.HDR_PLASTIC, C.PCB_FRONT) for r in C.MCU_ROWS]])
    p["PCB 부품"] = Compound(children=[bx(x, x + w, y, y + h, C.PCB_FRONT - t, C.PCB_FRONT) for _n, x, y, w, h, t in C.TALL])
    p["SEN68"] = Pos(SEN_X, SEN_Y, -SEN_FA) * (Rot(0, 180, 0) * (Pos(0, 0, -21.3) * (Rot(0, 0, 90) * M.sen68())))
    p["SHT45"] = Pos(SHT_X, SHT_Y, -SHT_FACE + 0.0) * (Rot(0, 180, 0) * (Pos(0, 0, -1.57) * (Rot(0, 0, 90) * M.sht45())))
    # SEN6x 보드: 부품면이 -X, GH 변이 PCB 쪽
    pl = Plane(origin=(SEN_X - 1.0, SHT_Y + 25.4, -(BRK_Z + 17.78)), x_dir=(0, -1, 0), z_dir=(-1, 0, 0))
    p["SEN6x 보드"] = pl.location * M.sen6x_board()
    # SCD41: 센서가 뒷벽, 핀 쪽이 아래
    p["SCD41"] = Pos(SCD_C[0] + 6.6, SCD_C[1] - 15.6, -SCD_TOP) * (Rot(0, 180, 0) * (Pos(0, 0, -7.86) * (Pos(13.2, 0, 0) * (Rot(0, 0, 90) * M.scd41()))))
    ze = Rot(0, 180, 0) * (Pos(22.4, 0, 0) * (Rot(0, 0, 90) * M.ze07()))
    p["ZE07"] = Pos(C.ZE_XY[0] + 22.4, C.ZE_XY[1], -(C.PCB_BACK + C.ZE_SOCKET) + 3.45) * ze
    p["펜"] = Compound(children=[cy(x, z, Y1 - 72.4 - 0.6, Y1 - 0.6, 3.5) for x, z in PEN])
    return p


# ── 위쪽 걸림: 뒤 껍데기의 휘는 팔 끝 턱이 앞 껍데기 옆벽 홈에 딸깍 걸림 ──
ARM_Y, ARM_T, ARM_L, ARM_GAP, HOOK = (72.8, 80.0), 1.3, 14.0, 0.3, 0.9    # 턱 0.9 - 틈 0.3 = 걸리는 깊이 0.6


def snaps():
    """(팔 두 개, 앞 껍데기 옆벽에 팔 홈 두 개). 팔은 PCB 옆 틈, 턱은 양쪽 45도라 당기면 풀림."""
    arms, cuts = [], []
    for s, wall in ((1, X0 + T), (-1, X1 - T)):
        a = wall + s * ARM_GAP
        zt = SPLIT - ARM_L
        arm = [(a, SPLIT + 3), (a + s * ARM_T, SPLIT + 1.6), (a + s * ARM_T, zt), (a + s * 0.4, zt), (a, zt + 0.6),
               (a, zt + 0.8), (a - s * HOOK, zt + 0.8 + HOOK), (a - s * HOOK, zt + 1.2 + HOOK), (a, zt + 1.2 + 2 * HOOK), (a, SPLIT + 1)]
        arms.append(prof("x", arm, *ARM_Y))
        h = HOOK - ARM_GAP + 0.35
        z0, z1 = zt + 0.8 + ARM_GAP - 0.35, zt + 1.2 + 2 * HOOK - ARM_GAP + 0.35
        cuts.append(prof("x", [(wall + s * 0.01, z0), (wall - s * h, z0 + h), (wall - s * h, z1 - h), (wall + s * 0.01, z1)], ARM_Y[0] - 0.4, ARM_Y[1] + 0.4))
    return arms, cuts


def holders():
    """뒤 껍데기 안쪽 센서 고정부. 뒷벽에서 바로 올라와 받침 없이 뽑힘."""
    w = C.WALL_IN + 0.5
    out = []
    # SEN68: 네 모서리 울타리 (높이 4, 틈 0.4). 왼쪽 아래는 SEN6x 보드 자리라 비움
    x0, x1, y0, y1, g, h = SEN_X, SEN_X + 25.6, SEN_Y, SEN_Y + 55.2, 0.4, 4.0
    out += [bx(x0 + 4, x0 + 10, y0 - g - 1.6, y0 - g, w - h, w), bx(x1 - 8, x1 - 2, y0 - g - 1.6, y0 - g, w - h, w),
            bx(x0 + 3, x0 + 11, y1 + g, y1 + g + 1.6, w - h, w), bx(x1 - 10, x1 - 2, y1 + g, y1 + g + 1.6, w - h, w),
            bx(x1 + g, x1 + g + 1.6, y0 + 3, y0 + 11, w - h, w), bx(x1 + g, x1 + g + 1.6, y1 - 12, y1 - 3, w - h, w)]
    # SHT45: 보드 구멍 (Ø2.5, 12.70 x 20.32) 네 곳에 받침 + 핀 Ø2.0
    for x in (SHT_X + 2.54, SHT_X + 15.24):
        for y in (SHT_Y + 2.54, SHT_Y + 22.86):
            out += [cz(x, y, SHT_FACE, w, 4.0), cz(x, y, SHT_FACE - 2.6, SHT_FACE + 0.5, 2.0)]
    # SCD41: 아래에서 밀어 올리면 닿는 멈춤 턱
    out.append(bx(SCD_C[0] - 6.0, SCD_C[0] + 6.0, SCD_C[1] - 15.6 + 22.2 + 0.4, SCD_C[1] + 8.6, SCD_TOP - 8.2, w))
    return out


USB_W, USB_H = 13.0, 7.8                  # USB-C 플러그 몸통 11 x 6.6 (사용자 실측 2026-12-31) + 폭 한쪽 1.0, 두께 한쪽 0.6


def fan_open(z0, z1):
    """팬 출구: SEN68 팬의 Y자 살과 같은 모양 (공식 STEP: 축 R5.98, 바깥 R10.27, 살 345·105도 폭 1.0, 225도는 전선이 지나 넓음)."""
    x, y = FAN
    p = lambda rr, a: (x + rr * math.cos(math.radians(a)), y + rr * math.sin(math.radians(a)))
    o = cz(x, y, z0, z1, 21.5) - cz(x, y, z0 - 1, z1 + 1, 11.6)
    spokes = []
    for a in (345, 105):                  # 얇은 살: 폭 1.2 (0.4 노즐 세 줄)
        dx, dy = 0.6 * math.cos(math.radians(a + 90)), 0.6 * math.sin(math.radians(a + 90))
        (ax, ay), (bx_, by_) = p(4, a), p(12.5, a)
        spokes.append([(ax + dx, ay + dy), (bx_ + dx, by_ + dy), (bx_ - dx, by_ - dy), (ax - dx, ay - dy)])
    spokes.append([p(3, 225), p(5.0, 258.7), p(10.27, 240.2), p(12.5, 236.5), p(12.5, 213.5), p(10.27, 209.8), p(5.0, 191.3)])
    for s in spokes:
        o = o - Pos(0, 0, -z1 - 1) * extrude(make_face(Polyline(*s, close=True)), z1 - z0 + 2)
    return o


def shells():
    solid, cav = body(), body(T)
    sh = solid - cav
    add, cut = [], []
    # 칸막이: PCB 둘레와 벽 사이를 막음 (앞 = 열 칸, 뒤 = 센서 칸)
    ring = bx(X0, X1, Y0, Y1, SPLIT, C.PCB_BACK) & cav
    add.append(ring - bx(C.PCB_X[0] - 0.2, C.PCB_X[1] + 0.2, -0.1, 86.3, SPLIT - 1, C.PCB_BACK + 1))
    g = 0.3
    for ax, w, tip, a0, a1 in (("x", X0 + T, C.PCB_X[0] - g, Y0, Y1), ("x", X1 - T, C.PCB_X[1] + g, Y0, Y1), ("y", Y0 + T, 0.0, X0, X1), ("y", Y1 - T, 86.3, X0, X1)):
        add.append(bracket(ax, w, tip, SPLIT, 1, C.PCB_BACK - SPLIT, a0, a1) & cav)
    # PCB를 잡는 네 곳 (PCB의 부품 금지 자리)
    for (_n, a, b, y0, y1), wall in zip(C.RIBS, ("l", "r", "t", "t")):
        ax, w, tip, a0, a1 = {"l": ("x", X0 + T, b, y0, y1), "r": ("x", X1 - T, a, y0, y1), "t": ("y", Y1 - T, y0, a, b)}[wall]
        add.append(bracket(ax, w, tip, SPLIT - 0.3, -1, 1.5, a0, a1) & cav)
        a0 -= 0.5 if wall in "lr" else 0              # 아래 턱과 모서리 선만 맞닿지 않게 겹침 (메시가 막히도록)
        add.append(bracket(ax, w, tip, C.PCB_BACK, 1, 0.8, a0, a1) & cav)
    # 화면 자리: 기판 구멍 네 곳에 받침 + 위치 핀
    pcb_f = GLASS_F + 4.0
    for x, y in TFT_HOLES:
        add += [cz(x, y, Z0 + 1, pcb_f, 4.6), cz(x, y, pcb_f, pcb_f + 1.4, 2.6)]
    # 앞면 안쪽: 유리에서 LIP_GAP 떨어진 막 (창 둘레만 두껍게)
    lip = bx(LCD_X - 23.2, LCD_X + 23.2, ACT[1] - 5, ACT[3] + 11, Z0 + 1, GLASS_F - LIP_GAP) & solid
    add.append(lip)
    # 창: 바깥으로 벌어지는 45도
    w = bx(ACT[0] - WIN, ACT[2] + WIN, ACT[1] - WIN, ACT[3] + WIN, Z0 - 1, GLASS_F + 0.2)
    cut.append(w)
    d = (GLASS_F - LIP_GAP) - Z0 - 0.8
    f = bx(ACT[0] - WIN - d, ACT[2] + WIN + d, ACT[1] - WIN - d, ACT[3] + WIN + d, Z0, Z0 + d)
    cut.append(chamfer(f.faces().sort_by(Axis.Z)[0].edges(), d - 0.01))
    # 앞 칸 통기구: 바닥 → 위
    for i in range(9):
        x = 25.5 + (i - 4) * 4.4
        cut += [bx(x - 1.2, x + 1.2, Y0 - 1, Y0 + T + 1, 0.0, 16.5), bx(x - 1.2, x + 1.2, Y1 - T - 1, Y1 + 1, 4.0, 16.5)]
    # 뒤 칸 통기구 (오른쪽, SCD41·SHT45 개구부에서 먼 쪽)
    for i in range(4):
        x = 28.4 + i * 4.6
        cut += [bx(x - 1.2, x + 1.2, Y0 - 1, Y0 + T + 1, 27.0, 42.0), bx(x - 1.2, x + 1.2, Y1 - T - 1, Y1 + 1, 27.0, 40.0)]
    # 뒷벽: SEN68 (입구 둘, 출구 하나), 센서마다 따로
    zb = (C.WALL_IN - 6, Z1 + 1)
    cut += [fan_open(*zb), cz(*IN_RD, *zb, 7.4), bx(IN_SQ[0] - 4.1, IN_SQ[0] + 4.1, IN_SQ[1] - 4.1, IN_SQ[1] + 4.1, *zb)]
    w_in = C.WALL_IN
    # SHT45: 칩 둘레 고리가 보드에 닿아 안쪽 공기를 막음
    add.append(bx(SHT_C[0] - 6, SHT_C[0] + 6, SHT_C[1] - 6.4, SHT_C[1] + 6.4, SHT_FACE + 0.5, w_in + 0.5))
    cut.append(bx(SHT_C[0] - 4.5, SHT_C[0] + 4.5, SHT_C[1] - 4.9, SHT_C[1] + 4.9, *zb))
    for a in (SHT_Y, SHT_Y + 19.0):
        cut.append(bx(SHT_C[0] - 3.4, SHT_C[0] + 3.4, a - 2.6, a + 9.0 if a > 5 else a + 6.0, w_in - 1, w_in + 1.2))
    # ZE07: 고리 없이 두꺼운 폼 (핀이 소켓보다 길어 캔이 최대 1.9 더 뒤로 올 수 있음)
    cut.append(cz(*ZE_C, *zb, 12.0))
    cut.append(cz(*SCD_C, *zb, 10.0))
    # SCD41 기판을 잡는 양옆 레일
    zs = SCD_TOP - 7.86
    for s in (-1, 1):
        xa = SCD_C[0] + s * 6.9
        lo, hi = sorted((xa, xa + s * 1.6))
        add.append(bx(lo, hi, SCD_C[1] - 8, SCD_C[1] + 5, zs - 1.4, w_in + 0.5) & solid)
        lo, hi = sorted((xa - s * 1.0, xa + s * 0.1))
        add.append(bx(lo, hi, SCD_C[1] - 8, SCD_C[1] + 5, zs - 1.4, zs - 0.3))
    # USB-C (왼쪽): 케이블 플러그 몸통이 들어가는 구멍
    usb_z = C.PCB_FRONT - C.MCU_SOCKET - C.HDR_PLASTIC - 1.6 - 1.6
    usb_y = C.MOD_XY[1] + 13
    cut.append(bx(X0 - 1, 0, usb_y - USB_W / 2, usb_y + USB_W / 2, usb_z - USB_H / 2, usb_z + USB_H / 2))
    # 펜 구멍과 통
    for x, z in PEN:
        ro = PEN_D / 2 + 1.0
        add.append((cy(x, z, Y1 - 76, Y1 - 1, 2 * ro) - bx(x - 9, x + 9, usb_y - 7.5, usb_y + 7.5, z + 1.8, z + 9)) & solid)
        add.append(bx(x - ro, x + ro, Y1 - 76, Y1 - 1, Z0 + 1, z) & solid)      # 통 밑을 앞벽까지 채움 (받침 없이)
        cut.append(cy(x, z, Y1 - 74, Y1 + 5, PEN_D))
        # 통 뒤쪽 (출력 때 천장) 을 길게 틔움: 처짐·찌꺼기가 안에 안 남고 청소 가능. 폭 2.6 < 펜이라 안 빠짐
        cut.append(bx(x - 1.3, x + 1.3, Y1 - 75, Y1 - T - 3, z, z + ro + 1))
    # 나사 (아래 두 곳, 뒤에서) — 위는 걸침 턱
    for x in SCREW_X:
        add.append(cz(x, SCREW_Y, Z0 + 1, w_in + 0.5, 6.6))
        cut += [cz(x, SCREW_Y, SPLIT, Z1 + 1, 2.8), cz(x, SCREW_Y, SPLIT + 14, Z1 + 1, 5.0), cz(x, SCREW_Y, SPLIT - 9, SPLIT + 0.01, 2.1)]
    arms, notch = snaps()
    cut += notch
    add += holders()
    keep = [a for a in add if a is not None]
    s = sh
    for a in keep:
        s = s + a
    s = s & solid
    s = s + feet()
    cut += leaf(True)
    for c in cut:
        s = s - c
    big = 200
    front = s & bx(-big, big, -big, big, -big, SPLIT)
    rear = s & bx(-big, big, -big, big, SPLIT, big)
    for a in arms:
        rear = rear + a
    return front, rear


def proxies():
    """검사용 단순 모양 (실물보다 크거나 같음)."""
    q = {}
    p = parts()
    for k in ("화면", "PCB", "소켓", "PCB 부품", "ZE07", "펜"):
        q[k] = p[k]
    n = C.PCB_FRONT - C.MCU_SOCKET - C.HDR_PLASTIC
    x, y = C.MOD_XY
    q["NodeMCU"] = Compound(children=[bx(x, x + 48.5, y, y + 26, n - 1.6, n), bx(x + 0.3, x + 48, y + 2.5, y + 23.5, n - 5, n - 1.6), bx(x - 1.5, x + 6, y + 8.5, y + 17.5, n - 5, n - 1.6)])
    q["SEN68"] = bx(SEN_X, SEN_X + 25.6, SEN_Y, SEN_Y + 55.2, SEN_FA - 21.3, SEN_FA)
    sb = bx(SHT_X, SHT_X + 17.78, SHT_Y, SHT_Y + 25.4, SHT_FACE - 1.57, SHT_FACE)
    for hx in (SHT_X + 2.54, SHT_X + 15.24):          # 보드 구멍 네 곳 (Ø2.5)
        for hy in (SHT_Y + 2.54, SHT_Y + 22.86):
            sb = sb - cz(hx, hy, SHT_FACE - 2, SHT_FACE + 1, 2.5)
    q["SHT45"] = Compound(children=[sb,
                                    *[bx(SHT_C[0] - 3, SHT_C[0] + 3, a, a + 4.95, SHT_FACE, SHT_FACE + 2.96) for a in (SHT_Y + 0.7, SHT_Y + 19.75)]])
    xb = SEN_X - 1.0
    q["SEN6x 보드"] = Compound(children=[
        bx(xb - 1.57, xb, SHT_Y, SHT_Y + 25.4, BRK_Z, BRK_Z + 17.78), bx(xb - 5.82, xb - 1.57, SHT_Y + 7.3, SHT_Y + 18.1, BRK_Z - 3, BRK_Z + 4.75),
        *[bx(xb - 4.53, xb - 1.57, a, b, BRK_Z + 5.89, BRK_Z + 11.89) for a, b in ((SHT_Y - 1.2, SHT_Y + 5.65), (SHT_Y + 19.75, SHT_Y + 26.6))]])
    x, y = SCD_C[0] - 6.6, SCD_C[1] - 15.6
    q["SCD41"] = Compound(children=[bx(x, x + 13.2, y, y + 22.2, SCD_TOP - 7.86, SCD_TOP - 6.3), bx(SCD_C[0] - 5.05, SCD_C[0] + 5.05, SCD_C[1] - 5.05, SCD_C[1] + 5.05, SCD_TOP - 6.3, SCD_TOP)])
    # 그림에 없는 것: PCB 뒷면 케이블 타이 띠 (1.1), VIN-3Vo 점퍼 캡
    pz = BRK_Z + 15.24
    q["타이 띠"] = bx(16.5, 19.5, C.TIES[0][1] - 1.5, C.TIES[1][1] + 1.5, C.PCB_BACK, C.PCB_BACK + 1.1)
    q["점퍼 캡"] = bx(xb - 1.57 - 8.5, xb - 1.57, SHT_C[1] + 3.81 - 2.55, SHT_C[1] + 3.81 + 2.55, pz - 1.3, pz + 1.3)
    return q


_BB = {}


def bb(s):
    if id(s) not in _BB:
        _BB[id(s)] = (s, s.bounding_box())
    return _BB[id(s)][1]


def vol(a, b):
    """겹친 부피. 둘레 상자가 안 겹치면 바로 0 (시간 줄임)."""
    p, q = bb(a), bb(b)
    if any(getattr(p.max, k) < getattr(q.min, k) or getattr(q.max, k) < getattr(p.min, k) for k in "XYZ"):
        return 0.0
    i = a & b
    return i.volume if i else 0.0


if __name__ == "__main__":
    import itertools
    import time
    if sys.argv[1:] == ["air"]:            # 벽에 붙였을 때 공기 길만 (따로 돌려 시간을 줄임)
        wall_air()
        sys.exit()
    t = time.time()
    OUT.mkdir(exist_ok=True)
    fr, re = shells()
    print("껍데기", [len(s.solids()) for s in (fr, re)], "덩어리, 부피 cm3", [round(s.volume / 1000, 1) for s in (fr, re)], round(time.time() - t), "초")
    b = (fr + re).bounding_box()
    print("바깥 크기 (폭 × 높이 × 깊이)", [round(v, 1) for v in b.size])
    pr = parts()
    q = proxies()
    for k in pr:            # 실물 모델과 검사용 모양의 자리가 같은지
        a, c = pr[k].bounding_box(), q[k].bounding_box()
        d = [round(max(c.min.X - a.min.X, a.max.X - c.max.X, c.min.Y - a.min.Y, a.max.Y - c.max.Y, c.min.Z - a.min.Z, a.max.Z - c.max.Z), 2)]
        if d[0] > 0.1:
            print("  자리 다름", k, d, [round(v, 1) for v in (*a.min, *a.max)], [round(v, 1) for v in (*c.min, *c.max)])
    if sys.argv[1:] == ["path"]:           # 조립 길만
        # 조립 길: PCB 묶음을 앞 껍데기에 뒤에서 앞으로, 센서를 붙인 뒤 껍데기를 PCB 묶음에 뒤에서 앞으로
        fg = [q[k] for k in ("화면", "NodeMCU", "PCB", "PCB 부품")]
        rg = [re] + [q[k] for k in ("SEN68", "SHT45", "SEN6x 보드", "SCD41")]
        bad = 0
        # 걸림 팔: 끝이 안쪽으로 0.75 휜 채 앞 껍데기로 들어가는 길 (팔을 통째로 0.75 옮겨 봄 = 실제보다 불리)
        arms, _n = snaps()
        for s, arm in zip((1, -1), arms):
            a = arm.moved(Location((s * 0.75, 0, 0))) & bx(-99, 99, -99, 99, -99, SPLIT - 0.2)
            hits = [(k, dz) for dz in (0, 2, 4, 6, 8, 10, 12, 14) for k, v in list(q.items()) + [("앞 껍데기", fr)]
                    if vol(a.moved(Location((0, 0, -dz))), v) > 0.02]
            print("걸림 팔 들어가는 길에 닿음", hits, "닫은 뒤 앞 껍데기와 겹침", round(vol(arm, fr), 3), "부품과 틈", round(min(arm.distance_to(v) for v in q.values()), 2))
        for dz in range(3, 46, 3):
            for a, mv in [(fr, v.moved(Location((0, 0, -dz)))) for v in fg] + [(u, v.moved(Location((0, 0, -dz)))) for u in (q["PCB"], q["ZE07"]) for v in rg]:
                v = vol(a, mv)
                if v > 0.05:
                    bad += 1
                    print("  조립 길에 걸림", dz, round(v, 2))
        print("조립 길 걸림", bad, "곳")
        print(round(time.time() - t), "초")
        sys.exit()
    for n, s in (("앞", fr), ("뒤", re)):
        for k, v in q.items():
            ov = vol(s, v)
            print(f"  {n} 껍데기 ↔ {k}: 겹침 {ov:.2f} mm3, 틈 {s.distance_to(v):.2f}")
    for (a, u), (c, v) in itertools.combinations(q.items(), 2):
        ov = vol(u, v)
        d = u.distance_to(v)
        if ov > 0.01 or d < 0.8:
            print(f"  {a} ↔ {c}: 겹침 {ov:.2f}, 틈 {d:.2f}")
    for dp in (3.5, 4.0, 4.5):
        pen = [cy(x, z, Y1 - 73, Y1 - 0.6, dp) for x, z in PEN]
        print(f"펜 Ø{dp}: 껍데기와 틈", [round(fr.distance_to(v), 2) for v in pen], "부품과", [round(min(v.distance_to(q[k]) for k in ("화면", "NodeMCU", "PCB 부품", "소켓")), 2) for v in pen])
    print("센서 입구", round(8.2 ** 2 + 3.1416 * 3.7 ** 2), "mm2 (56 이상), 출구 (Y자 살 뺀 넓이) =", round(fan_open(0, 1).volume), "mm2 (148 이상)")
    print("앞 칸 통기구 아래/위", round(9 * 2.4 * 16.5), round(9 * 2.4 * 12.5), "뒤 칸", round(4 * 2.4 * 15), round(4 * 2.4 * 13), "mm2")
    lf = leaf()
    hit = [k for k, v in list(q.items()) + [("뒤 껍데기", re)] if vol(lf, v) > 0.01]
    b = lf.bounding_box()
    print("무늬 조각", len(lf.solids()), "덩어리", [round(v, 1) for v in b.size], "겹침", hit, "나사 자리와 틈", [round(lf.distance_to(cz(x, SCREW_Y, Z1 - 2, Z1 + 9, 5.4)), 1) for x in SCREW_X])
    for nm, s, side in (("앞", fr, -1), ("뒤", re, 0)):
        f = s.faces().filter_by(Axis.Z).sort_by(Axis.Z)[side]
        print(f"출력 바닥 {nm}: 평면 {f.area:.0f} mm2, Z {-f.center().Z:.2f}")
    export_stl(lf, str(OUT / "leaf.stl"), tolerance=0.05, angular_tolerance=0.15)
    for n, s in (("front", fr), ("rear", re)):
        export_stl(s, str(OUT / f"{n}.stl"), tolerance=0.05, angular_tolerance=0.15)
        export_step(s, str(OUT / f"{n}.step"))
    for k, v in pr.items():
        export_stl(v, str(OUT / f"part-{FILE[k]}.stl"), tolerance=0.08, angular_tolerance=0.25)
    print(round(time.time() - t), "초")
