# -*- coding: utf-8 -*-
"""케이스 판 모양 master 정의 (완성 크기, 설계 의도). 3D를 기준(master)으로 바꿀 때 쓸 판 모양.

원칙 (사용자 2026-12-12 "문서용 그림 제작 시에는 3D 도면 치수를 그대로 쓰고."):
- 여기 판 모양 = **완성품 치수**. 설계상 일부러 둔 클리어런스만 넣고 가공 공차·보정(자를 선 −0.2, SEAT_OVER, 도그본,
  공구 한 번 홈 2.7)은 넣지 않음. 안쪽 모서리는 직각 (공구 R은 가공 결과라 DXF 단계 몫).
- 문서용 그림(조립도·3면도·아이소메트릭·조립 순서·검토 그림)은 이 치수 그대로. 가공 보정은 업체용 DXF(자를 선)에만.

파라미터 이름 = 2D 생성기 docs/gen_fold_case_draft.py 상수 이름 (CaseParams.from_gen 이 같은 이름으로 복사).
- "모양 규칙" 상수 (TW, IH, EAR_H, TONGUE_L, FJ_MIN …): 판 모양을 정하는 값. master가 되면 이 파일이 기준.
- "배치 입력" 값 (Z_P1, USB_Y, WINDOWS, PIN_SLOT …): 부품 배치에서 나오는 값. 지금은 생성기에서 받음
  (master 전환 때 부품 배치 계산을 어디 둘지는 설계안 docs/cad/master-plan.md).
- 핑거 조인트 나눔(_odd_n·_div·_side_lid_tabs)은 생성기 규칙을 다시 구현하되 **실제 폭 기준** (생성기는 자를 선 폭 2.7 기준).

판 좌표 = 생성기 sheet_pieces() 판 좌표와 같음 (비교·DXF 전달이 그대로 되게):
  앞벽 (X, Y) · 옆벽 왼 (Z, Y) · 옆벽 오른 (−Z, Y) · 바닥·뚜껑 (X, Z) · 판1·판3 (u, b) = (X − CLR_SIDE, Y + TONGUE)
  · 판2 (BW − (X − CLR_SIDE), Y + TONGUE) (거울) · TFT 지지판 (X, Y)
용어: docs/spec/glossary.md (탭·걸림 탭·핑거 조인트·컷아웃·릴리프·지지판·패널 어셈블리·테이프 힌지·개구부·스탠드).
"""
import math
from dataclasses import dataclass, field, fields

from shapely.affinity import scale as s_scale, translate as s_translate
from shapely.geometry import Point, Polygon, box as sbox
from shapely.ops import unary_union

QS = 12


@dataclass
class CaseParams:
    # ---------------- 모양 규칙 (판 두께·안쪽 크기·탭·걸림 탭·핑거 조인트·스탠드)
    TW: float = 3.0            # 케이스 판(앞벽·옆벽·바닥·뚜껑) 두께
    TP: float = 3.0            # Z접기 판·지지판 두께
    TW_REAL: float = 3.0       # 실두께 (슬롯·노치 폭 = 판 실두께, 클리어런스 0)
    IW: float = 51.0           # 안쪽 폭
    IH: float = 86.0           # 안쪽 높이 (바닥 윗면 → 뚜껑 아랫면)
    ID: float = 59.6           # 안쪽 깊이 (앞벽 안쪽 → 뒤 끝)
    CLR_SIDE: float = 0.0      # 판 몸통 ↔ 옆벽 클리어런스
    EAR_H: float = 10.0        # 걸림 탭 높이 = 옆벽 위 노치 깊이 (지지판·판3)
    EAR_H_P12: float = 10.0    # 판1·판2 걸림 탭 높이 (생성기 7291ee0부터 13.5, 없으면 EAR_H)
    TONGUE: float = 3.0        # 위·아래 탭 길이 (탭 끝 = 바깥면)
    TONGUE_L: float = 20.0     # 탭 폭 (가운데)
    FOOT_H: float = 8.0        # 스탠드 높이
    FOOT_END: float = 12.0     # 앞벽 스탠드 끝 책상 닿는 폭
    FOOT_RUN: float = 8.0      # 앞벽 스탠드 컷아웃 비탈 가로 길이 (45°)
    FIT_LEN: float = 0.2       # 바닥 앞 탭을 앞벽 컷아웃 윗변보다 한쪽 넓힘 (생성기 FJ_FLOOR_FRONT, 설계 값으로 봄)
    FJ_MARGIN: float = 2.5     # 핑거 조인트 ↔ 걸림 탭 노치 거리
    FJ_MIN: float = 6.0        # 핑거 최소 폭
    # ---------------- 테이프 힌지·컷아웃·릴리프
    HOLE_W: float = 2.0        # 테이프 힌지 1·선 컷아웃 깊이 (판 가장자리에서)
    HOLE_Y: tuple = (0.0, 0.0)     # 테이프 힌지 1 위 컷아웃 Y 구간
    HOLE_B_Y: tuple = (2.0, 10.7)  # 테이프 힌지 1 아래 컷아웃 Y 구간
    EDGE_REC: float = 0.5      # 테이프 힌지 2 릴리프 깊이
    REC2_Y: tuple = (0.0, 0.0)     # 테이프 힌지 2 릴리프 Y 구간
    # ---------------- 배치 입력 (부품 배치에서 나옴, 지금은 생성기에서 받음)
    Z_PLATE_F: float = 9.0     # TFT 지지판 앞면
    Z_P1: float = 23.8         # 판1 앞면 (판2 = 판1 뒤에 붙음)
    Z_P3: float = 53.1         # 판3 앞면
    PLATE_START_Z: float = 11.6    # 지지판 넣기 시작 자리 (그 뒤부터 옆벽 뚜껑 핑거)
    P12_NOTCH: tuple = None    # 판1+판2 위 컷아웃 (X0, X1, 아래 Y), 점퍼 안 B
    PIN_SLOT: tuple = (0, 0, 0, 0)  # 지지판 핀헤더 홈 (X0, X1, 바닥 Y, IH), 위로 열림
    PIN_WIN_H: float = 2.8     # 홈 바닥 모서리 = 반지름 PIN_WIN_H / 2
    PLATE_HOLES: list = field(default_factory=list)   # 지지판 인서트 구멍 중심
    INS_HOLE_FIN: float = 4.6  # 인서트 구멍 완성 지름 (생성기 INS_HOLE 4.2 = 자를 선, 시험 조각 A 실측 4.5~4.6)
    TFT_GLASS: tuple = (60.5, 43.0)  # 화면 유리 (길이, 폭)
    TFT_WIN_M: float = 0.2     # 앞벽 개구부 = 유리 + 0.2/쪽 (완성)
    GLASS_C: tuple = (25.5, 40.0)    # 유리 가운데 (X, Y)
    USB_Y: float = 0.0
    USB_Z: float = 0.0
    USB_HOLE: tuple = (9.4, 3.6)     # USB 구멍 설계값 (Y, Z) = 플러그 + 0.2/쪽. 완성 = + NOFIT_GROW
    VENT_X: list = field(default_factory=list)       # 통기구 가운데 X
    VENT_ZS_FIN: list = field(default_factory=list)  # 통기구 Z 구간 (완성, 자를 선 + PASS_GROW/2 양 끝)
    VENT_W_FIN: float = 3.0    # 통기구 완성 폭 (공구 한 번 = 실제 공구 지름)
    WINDOWS: list = field(default_factory=list)      # 판3 센서 개구부 (생성기 형식: ("c", x, y, Ø, …) | ("r", x0, x1, y0, y1, …))
    TFT_HEADER_UP: bool = True
    # ---------------- 끼우지 않는 구멍·컷아웃 (사용자 2026-12-12 "끼우지 않는 구멍은 보정 없이 두자. 크게 상관 없는 부위이겠어.")
    # DXF는 설계값 그대로 자르고, master(완성)에는 실제 = 설계값 + 가공으로 커지는 양을 기록 (master-plan 메모 3 (나))
    NOFIT_GROW: float = 0.4    # 닫힌 구멍 (판3 센서 개구부·USB 구멍): 폭·지름 +POCKET_GROW
    SEAT_OVER: float = 0.75    # 판 끝이 앉는 닫힌 홈 끝 더 깎음 (생성기 같은 이름)
    WALL_R: tuple = None       # 판1 격벽 (X0, X1, Y0, Y1), 생성기 09f7601부터
    WALL_TABS: tuple = ()      # 격벽 ㄷ자 탭 Y 구간 (아래 · 위) → 판1 닫힌 슬롯 (폭 = 격벽 두께, 길이 = 탭 + SEAT_OVER 양끝)
    TEST_HOLE: tuple = None    # 지지판 Ø2 시험 구멍 (X, Y, 반지름), 생성기 e71963b: 보정 없이 자를 선 그대로 (공구 지름 확인용)
    PEN_XZ: tuple = None       # 뚜껑 터치펜 구멍 가운데 (X, Z), 생성기 0dd6a2a
    PEN_SPOTS: tuple = None    # 터치펜 구멍 ((이름, (X, Z)), …), 생성기 e7a01e3부터 오른쪽 + 왼쪽
    PEN_HOLE: float = 3.6      # 터치펜 구멍 완성 지름 (자를 선 PEN_CUT + POCKET_GROW)
    NOFIT_OPEN: float = 0.15   # 열린 컷아웃 (테이프 힌지 컷아웃·릴리프·지지판 핀헤더 홈): 한쪽 +OUT_SHRINK (보정 모델)

    # ---------------- 생성기에서 받기
    @classmethod
    def from_gen(cls, g):
        """생성기 모듈 g의 같은 이름 상수로 채움. 자를 선 값(VENT·INS_HOLE)은 완성 크기로 바꿔 받음."""
        kw = {}
        for f in fields(cls):
            if hasattr(g, f.name):
                kw[f.name] = getattr(g, f.name)
        kw.setdefault("EAR_H_P12", g.EAR_H)
        kw["GLASS_C"] = (g.TFT_X0 + g.TFT_W / 2, g.LCD_C[1])
        kw["INS_HOLE_FIN"] = g.INS_HOLE + g.POCKET_GROW
        kw["NOFIT_GROW"] = g.POCKET_GROW
        kw["NOFIT_OPEN"] = g.OUT_SHRINK
        pg = g.PASS_GROW
        kw["VENT_W_FIN"] = g.VENT_W + pg
        kw["VENT_ZS_FIN"] = [(a - pg / 2, b + pg / 2) for a, b in g.VENT_ZS]
        return cls(**kw)

    # ---------------- 파생 값 (생성기 같은 이름)
    @property
    def BW(self):
        return self.IW - 2 * self.CLR_SIDE

    @property
    def EAR_W(self):
        return self.CLR_SIDE + self.TW

    @property
    def TOP_TX(self):
        return (self.IW / 2 - self.TONGUE_L / 2, self.IW / 2 + self.TONGUE_L / 2)

    @property
    def FT0(self):
        return -self.TW + self.FOOT_END + self.FOOT_RUN

    @property
    def FT1(self):
        return self.IW + self.TW - self.FOOT_END - self.FOOT_RUN

    @property
    def FJ_FLOOR_FRONT(self):
        return [(self.FT0 - self.FIT_LEN, self.FT1 + self.FIT_LEN)]

    # 판이 두께 방향으로 차지하는 Z 구간 (완성 = 슬롯·노치 구간, 클리어런스 0)
    @property
    def PLATE_SLOT(self):
        return ("TFT 지지판", self.Z_PLATE_F, self.Z_PLATE_F + self.TW_REAL)

    @property
    def PANEL_SLOTS(self):
        return [("판1+판2", self.Z_P1, self.Z_P1 + 2 * self.TW_REAL), ("판3", self.Z_P3, self.Z_P3 + self.TW_REAL)]

    @property
    def SLOTS(self):
        return [self.PLATE_SLOT] + self.PANEL_SLOTS

    @property
    def FLOOR_SLOTS(self):
        return ([self.PLATE_SLOT] if self.TFT_HEADER_UP else []) + self.PANEL_SLOTS

    @property
    def LID_SLOTS(self):
        return ([] if self.TFT_HEADER_UP else [self.PLATE_SLOT]) + [s for s in self.PANEL_SLOTS if not (self.P12_NOTCH and s[0] == "판1+판2")]


# ---------------------------------------------------------------- 핑거 조인트 나눔 (생성기 규칙, 실제 폭 기준)
def _div(a, b, n):
    w = (b - a) / n
    return [(a + i * w, a + (i + 1) * w) for i in range(n)]


def _odd_n(L, fj_min, target=8.0):
    n = max(1, round(L / target))
    return n if n % 2 else n + (1 if L / (n + 1) >= fj_min else -1)


def fj_side_front(P):
    """앞벽 ↔ 옆벽 (Y −TW..IH): 홀수 칸 = 옆벽 탭."""
    return _div(-P.TW, P.IH, _odd_n(P.IH + P.TW, P.FJ_MIN))[1::2]


def fj_floor_side(P):
    """바닥 ↔ 옆벽 (Z 0..ID): 홀수 칸 = 바닥 탭."""
    return _div(0.0, P.ID, _odd_n(P.ID, P.FJ_MIN))[1::2]


def fj_front_lid(P):
    """뚜껑 ↔ 앞벽 (X 0..IW): 홀수 칸 = 앞벽 탭."""
    return _div(0.0, P.IW, _odd_n(P.IW, P.FJ_MIN))[1::2]


def fj_side_lid(P):
    """뚜껑 ↔ 옆벽: 걸림 탭 노치 사이 빈 구간마다 홀수 나눔, 양 끝 칸 = 옆벽 탭. 노치 = 실제 판 자리 (생성기는 자를 선 2.7 폭)."""
    cuts = sorted((z0, z1) for _, z0, z1 in P.SLOTS)
    free, a = [], P.FJ_MARGIN
    for c0, c1 in cuts:
        free.append((a, c0 - P.FJ_MARGIN))
        a = c1 + P.FJ_MARGIN
        if c0 < P.Z_PLATE_F + P.TP and P.Z_PLATE_F < c1:
            a = max(a, P.PLATE_START_Z + P.TP + 0.1)
    free.append((a, P.ID - P.FJ_MARGIN))
    tabs = []
    for a, b in free:
        L = b - a
        if L < P.FJ_MIN:
            continue
        n = 1
        while L / (n + 2) >= P.FJ_MIN and L / n > 10.0:
            n += 2
        tabs += _div(a, b, n)[0::2]
    return tabs


# ---------------------------------------------------------------- 판 모양 (판 좌표, 완성 크기)
def _grow(geom, d, join="mitre"):
    """끼우지 않는 구멍·컷아웃의 완성 크기: 설계 모양을 한쪽 d 넓힘 (직각 모서리 유지)."""
    return geom.buffer(d, quad_segs=QS, join_style=join) if d else geom


def _u(*geoms):
    return unary_union([g for g in geoms if g is not None and not g.is_empty])


def ear_h(P, slot):
    """옆벽 노치 이름 (SLOTS) 또는 판 이름 → 걸림 탭 높이."""
    return P.EAR_H_P12 if slot in ("판1+판2", "판1", "판2") else P.EAR_H


def front_wall(P):
    """앞벽 (X, Y): 몸통 + 위 탭 → 뚜껑, 옆 노치 ← 옆벽 탭, 아래 사다리꼴 스탠드 컷아웃 + 바닥 앞 탭 노치, TFT 개구부."""
    TW, IW, IH = P.TW, P.IW, P.IH
    yb = -TW - P.FOOT_H
    body = _u(sbox(-TW, yb, IW + TW, IH), *[sbox(x0, IH, x1, IH + TW) for x0, x1 in fj_front_lid(P)])
    cut = [sbox(-TW, y0, 0, y1) for y0, y1 in fj_side_front(P)] + [sbox(IW, y0, IW + TW, y1) for y0, y1 in fj_side_front(P)]
    e0, e1 = -TW + P.FOOT_END, IW + TW - P.FOOT_END
    cut.append(Polygon([(e0, yb), (P.FT0, -TW), (P.FT1, -TW), (e1, yb)]))
    cut += [sbox(x0, -TW, x1, 0) for x0, x1 in P.FJ_FLOOR_FRONT]
    gl, gw = P.TFT_GLASS          # 유리 길이(세로 Y)·폭(가로 X): TFT 세로 장착
    cx, cy = P.GLASS_C
    m = P.TFT_WIN_M
    cut.append(sbox(cx - gw / 2 - m, cy - gl / 2 - m, cx + gw / 2 + m, cy + gl / 2 + m))
    return body.difference(_u(*cut))


def side_wall(P, usb=True):
    """왼쪽 옆벽 (Z, Y): 앞 탭 → 앞벽, 위 걸림 탭 노치 + 탭 → 뚜껑, 바닥 탭 구멍, 평평한 스탠드, USB 구멍 (왼쪽만)."""
    TW, IH = P.TW, P.IH
    body = _u(sbox(0, -TW - P.FOOT_H, P.ID, IH),
              *[sbox(-TW, y0, 0, y1) for y0, y1 in fj_side_front(P)],
              *[sbox(z0, IH, z1, IH + TW) for z0, z1 in fj_side_lid(P)])
    cut = [sbox(z0, IH - ear_h(P, n), z1, IH) for n, z0, z1 in P.SLOTS]
    cut += [sbox(z0, -P.TW_REAL, z1, 0) for z0, z1 in fj_floor_side(P)]
    if usb:
        uw, ut = P.USB_HOLE
        cut.append(_grow(sbox(P.USB_Z - ut / 2, P.USB_Y - uw / 2, P.USB_Z + ut / 2, P.USB_Y + uw / 2), P.NOFIT_GROW / 2))
    return body.difference(_u(*cut))


def _vents(P):
    w = P.VENT_W_FIN
    return [sbox(vx - w / 2, za, vx + w / 2, zb) for za, zb in P.VENT_ZS_FIN for vx in P.VENT_X]


def _slots(P, sl):
    t0, t1 = P.TOP_TX
    return [sbox(t0, z0, t1, z1) for _, z0, z1 in sl]


def floor(P):
    """바닥 (X, Z): 앞 탭 → 앞벽, 양옆 탭 → 옆벽 구멍, 판 슬롯, 통기구."""
    TW, IW = P.TW, P.IW
    body = _u(sbox(0, 0, IW, P.ID), *[sbox(x0, -TW, x1, 0) for x0, x1 in P.FJ_FLOOR_FRONT],
              *[sbox(IW, z0, IW + TW, z1) for z0, z1 in fj_floor_side(P)],
              *[sbox(-TW, z0, 0, z1) for z0, z1 in fj_floor_side(P)])
    return body.difference(_u(*_slots(P, P.FLOOR_SLOTS), *_vents(P)))


def lid(P):
    """뚜껑 (X, Z): 앞 노치 ← 앞벽 탭, 양옆 노치 ← 옆벽 탭 (위로 열림), 판 슬롯, 통기구."""
    TW, IW = P.TW, P.IW
    body = sbox(-TW, -TW, IW + TW, P.ID)
    cut = [sbox(x0, -TW, x1, 0) for x0, x1 in fj_front_lid(P)]
    cut += [sbox(IW, z0, IW + TW, z1) for z0, z1 in fj_side_lid(P)] + [sbox(-TW, z0, 0, z1) for z0, z1 in fj_side_lid(P)]
    spots = [xz for _n, xz in P.PEN_SPOTS] if P.PEN_SPOTS else ([P.PEN_XZ] if P.PEN_XZ else [])
    for xz in spots:   # 터치펜 구멍 (생성기 0dd6a2a 오른쪽, e7a01e3 왼쪽도, 완성 Ø PEN_HOLE)
        cut.append(Point(*xz).buffer(P.PEN_HOLE / 2, quad_segs=QS))
    return body.difference(_u(*cut, *_slots(P, P.LID_SLOTS), *_vents(P)))


RELIEF = {"판1": "right", "판2": "right", "판3": None}      # 테이프 힌지 1 컷아웃 (정면 X 쪽)
REC2 = {"판1": None, "판2": "left", "판3": "left"}         # 테이프 힌지 2 릴리프 (정면 X 쪽)


def panel_front(P, name):
    """판1·판2·판3 정면 (X, Y): 몸통 + 양 걸림 탭 + 아래 탭 + 위 탭 (판1·판2는 위 컷아웃) + 테이프 힌지 컷아웃·릴리프 + 판3 센서 개구부."""
    L, R, IH = P.CLR_SIDE, P.IW - P.CLR_SIDE, P.IH
    t0, t1 = P.TOP_TX
    eh = ear_h(P, name)
    parts = [sbox(L, 0, R, IH), sbox(L - P.EAR_W, IH - eh, L, IH), sbox(R, IH - eh, R + P.EAR_W, IH),
             sbox(t0, -P.TONGUE, t1, 0)]
    top = P.P12_NOTCH if name in ("판1", "판2") else None
    if not top:
        parts.append(sbox(t0, IH, t1, IH + P.TONGUE))
    body = _u(*parts)
    cut = []
    if top:
        cut.append(sbox(top[0], top[2], top[1], IH))
    if RELIEF[name] == "right":
        cut += [_grow(sbox(R - P.HOLE_W, y0, R + 1, y1), P.NOFIT_OPEN) for y0, y1 in (P.HOLE_Y, P.HOLE_B_Y)]
    if REC2[name] == "left":
        cut.append(_grow(sbox(L - 1, P.REC2_Y[0], L + P.EDGE_REC, P.REC2_Y[1]), P.NOFIT_OPEN))
    if name == "판1" and P.WALL_R:   # 격벽 탭 슬롯 (완성 = 격벽 두께 × 탭 + SEAT_OVER 양끝, 공구 한 번 홈)
        for y0, y1 in P.WALL_TABS:
            cut.append(sbox(P.WALL_R[0], y0 - P.SEAT_OVER, P.WALL_R[1], y1 + P.SEAT_OVER))
    if name == "판3":
        for w in P.WINDOWS:
            if w[0] == "c":
                cut.append(Point(w[1], w[2]).buffer(w[3] / 2 + P.NOFIT_GROW / 2, quad_segs=QS))
            else:
                cut.append(_grow(sbox(w[1], w[3], w[2], w[4]), P.NOFIT_GROW / 2))
    return body.difference(_u(*cut))


def panel_local(P, name):
    """판 정면 (X, Y) → 판 좌표 (u, b) (생성기 sheet_pieces 좌표). 판2는 거울."""
    f = s_translate(panel_front(P, name), -P.CLR_SIDE, P.TONGUE)
    if name == "판2":
        f = s_translate(s_scale(f, -1, 1, origin=(0, 0)), P.BW, 0)
    return f


def plate(P):
    """TFT 지지판 (X, Y): 몸통 + 양 걸림 탭 + 아래 탭 + 핀헤더 홈 (위로 열림, 바닥 모서리 반지름 PIN_WIN_H/2) + 인서트 구멍."""
    L, R, IH = P.CLR_SIDE, P.IW - P.CLR_SIDE, P.IH
    t0, t1 = P.TOP_TX
    body = _u(sbox(L, 0, R, IH), sbox(t0, -P.TONGUE, t1, 0),
              sbox(L - P.EAR_W, IH - P.EAR_H, L, IH), sbox(R, IH - P.EAR_H, R + P.EAR_W, IH))
    u0, u1, ub, _ = P.PIN_SLOT
    r = P.PIN_WIN_H / 2
    slot = _u(sbox(u0, ub + r, u1, IH + 1), sbox(u0 + r, ub, u1 - r, IH + 1),
              Point(u0 + r, ub + r).buffer(r, quad_segs=QS), Point(u1 - r, ub + r).buffer(r, quad_segs=QS))
    slot = _grow(slot, P.NOFIT_OPEN, "round")
    holes = [Point(hx, hy).buffer(P.INS_HOLE_FIN / 2, quad_segs=QS) for hx, hy in P.PLATE_HOLES]
    if P.TEST_HOLE:
        holes.append(Point(P.TEST_HOLE[0], P.TEST_HOLE[1]).buffer(P.TEST_HOLE[2], quad_segs=QS))
    return body.difference(_u(slot, *holes))


# ---------------------------------------------------------------- 판 목록 (생성기 sheet_pieces 순서·좌표)
ROLE = ["앞벽", "옆벽 왼", "옆벽 오른", "판1", "판2", "판3", "TFT 지지판", "바닥", "뚜껑"]


def panels(P):
    """{역할: shapely 모양 (판 좌표, 완성 크기)}."""
    sw = side_wall(P, usb=True)
    swr = s_scale(side_wall(P, usb=False), -1, 1, origin=(0, 0))
    return {"앞벽": front_wall(P), "옆벽 왼": sw, "옆벽 오른": swr,
            "판1": panel_local(P, "판1"), "판2": panel_local(P, "판2"), "판3": panel_local(P, "판3"),
            "TFT 지지판": plate(P), "바닥": floor(P), "뚜껑": lid(P)}
