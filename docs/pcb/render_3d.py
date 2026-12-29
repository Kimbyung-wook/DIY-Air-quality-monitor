"""PCB 개념 3D 그림 (build123d 상자 모형 + pyvista 렌더). 치수는 gen_concept.py 상수를 그대로 씀.

실행: cd docs/cad; uv run python ../pcb/render_3d.py   →  docs/pcb/render-*.png
  (docs/cad의 uv 환경에 build123d·pyvista·pillow가 있음)

- 개념 단계라 부품은 상자·원기둥. 가정 치수인 부품은 이름 뒤에 * 표시
- 좌표: gen_concept과 같은 X (앞에서 봐 왼쪽 0), Y (위), Z (앞벽 안쪽 0 → 뒤). 3D에서는 오른손 좌표가 되게 z = -Z
- 케이스 바깥은 개념: 벽 3, 뒷벽 안쪽 WALL_IN. 실제 케이스는 pcb-v1에서 case-cad가 만듦
"""
from pathlib import Path

import build123d as bd
import numpy as np
import pyvista as pv
from PIL import Image, ImageDraw, ImageFont

import gen_concept as g

OUT = Path(__file__).resolve().parent
FONT = r"C:\Windows\Fonts\malgun.ttf"
pv.OFF_SCREEN = True
W, H, MARGIN = 1100, 1300, 540          # 그림 폭·높이, 양옆 이름 자리
F, B = g.PCB_FRONT, g.PCB_BACK
WALL = 3.0
C = dict(pcb="#1f7a3d", bo="#24407a", sock="#2b2b2b", metal="#b9bec4", chip="#4a4a4a", white="#efe9dc",
         nylon="#f3f3f3", case="#d9d4c8", sen="#39424e", can="#c9b37a", wire="#d0312d", plate="#e8e2d2")


def box(x, y, z0, w, h, d):
    return bd.Pos(x + w / 2, y + h / 2, -(z0 + d / 2)) * bd.Box(w, h, d)


def cq_lying(x, y, z, dia, length):
    """X 방향으로 누운 원기둥 (x = 왼쪽 끝)."""
    return bd.Pos(x + length / 2, y, -z) * bd.Rot(0, 90, 0) * bd.Cylinder(dia / 2, length)


def cyl(x, y, z0, dia, d):
    return bd.Pos(x, y, -(z0 + d / 2)) * bd.Cylinder(dia / 2, d)


class Scene:
    def __init__(self):
        self.parts, self.labels = [], []

    def add(self, shape, color, op=1.0):
        self.parts.append((shape, color, op))

    def label(self, name, x, y, z, side):
        self.labels.append((name, (x, y, -z), side))


def wire(s, pts, color, dia=0.9):
    """케이블: 점을 잇는 부드러운 관."""
    line = pv.Spline(np.array([(x, y, -z) for x, y, z in pts], float), 60)
    s.parts.append((line.tube(radius=dia / 2), color, 1.0))


def cable(s, a, b, lift, via=()):
    """QT 4가닥 케이블 a → b. lift = a 커넥터에서 곧게 뽑는 길이."""
    cols = ("#d0312d", "#222222", "#e0b400", "#2a62c9")
    for i, c in enumerate(cols):
        k = (i - 1.5) * 0.9
        p = [(a[0] + k, a[1], a[2]), (a[0] + k, a[1], a[2] + lift)]
        p += [(v[0] + k, v[1], v[2]) for v in via] + [(b[0] + k, b[1], b[2])]
        wire(s, p, c)


def pcb(s):
    body = box(g.PCB_X[0], g.PCB_Y[0], F, g.PCB_X[1] - g.PCB_X[0], g.PCB_Y[1] - g.PCB_Y[0], g.PCB_T)
    for x, y in g.BOLTS_BO + g.BOLTS_SCD + g.BOLTS_SEN + g.BOLTS_ZE08:
        body -= cyl(x, y, F - 1, g.BOLT_HOLE, g.PCB_T + 2)
    cx, cy = g.SHT_XY[0] + g.BO_W / 2, g.SHT_XY[1] + g.BO_H / 2       # SHT45 칩 둘레 ㄷ자 열 차단 홈
    for q in ((cx - 4, cy - 4, 8, 1), (cx - 4, cy + 3, 8, 1), (cx - 4, cy - 4, 1, 8)):
        body -= box(q[0], q[1], F - 1, q[2], q[3], g.PCB_T + 2)
    s.add(body, C["pcb"])
    for _, x0, y0, *_ in g.SWS:                           # 커넥터마다 SDA↔SCL 바꿈 자리
        for j in range(2):
            for i in range(3):
                s.add(box(x0 + 0.1 + i * 1.4, y0 + 0.1 + j * 1.7, B, 1.0, 1.3, 0.06), "#c8a84e")
    fix_pads(s)


def fix_pads(s):
    for _, x0, y0, *_ in g.UART_SW:                       # ZE07·ZE08의 TXD↔RXD
        for i in range(3):
            s.add(box(x0 + 0.1 + i * 1.4, y0 + 0.25, B, 1.0, 1.3, 0.06), "#c8a84e")
    _, x0, y0, w, h = g.PADS                              # 시험 패드·점퍼 (배치는 예시)
    for i in range(6):
        for j in range(2):
            s.add(box(x0 + 0.8 + i * 2.9, y0 + 0.8 + j * 3.1, B, 1.5, 1.5, 0.06), "#c8a84e")


def front(s, lab=True, tft=False, module=True):
    """module: 레귤레이터 자리에 보유 모듈 (기본). False면 예비 안 (칩 TLV1117LV33 + 세라믹, 470µF 없음)"""
    for x, y, _ in g.TPS:                        # 시험 핀 구멍 (핀헤더는 필요할 때)
        s.add(cyl(x, y, F - 0.06, 1.8, 0.06), "#c8a84e")
        s.add(cyl(x, y, F - 0.08, 1.0, 0.08), "#333333")
    for n, x0, y0, w, h in g.R_ZONES:            # 2.54 구멍 2개짜리 저항 자리. 전압 측정 4곳만 리드 저항 (나머지는 배치 예시)
        meas = "전압" in n
        for i in range(1 if meas else 3):
            for j in range(4):
                x, y = x0 + 2.6 + i * 7.0, y0 + 1.3 + j * (3.3 if meas else 3.6)
                for dx in (-1.27, 1.27):
                    s.add(box(x + dx - 0.77, y - 0.75, F - 0.06, 1.54, 1.5, 0.06), "#c8a84e")
                    s.add(cyl(x + dx, y, F - 0.08, 0.8, 0.08), "#333333")
                if meas:
                    s.add(cyl(x - 1.27, y, F - 8.0, 2.4, 6.5), "#7fb2d9")
                    s.add(box(x + 1.0, y - 0.25, F - 9.0, 0.5, 0.5, 9.0), C["metal"])
                    s.add(box(x - 1.5, y - 0.25, F - 9.0, 3.0, 0.5, 0.5), C["metal"])
    x0, y0 = g.MOD_XY
    zs = F - g.MCU_SOCKET                        # 소켓 앞 끝
    for y in g.MCU_ROWS:
        s.add(box(g.MCU_PIN0 - 1.27, y - 1.25, zs, 48.26, 2.5, g.MCU_SOCKET), C["sock"])
        s.add(box(g.MCU_PIN0 - 1.27, y - 1.25, zs - 2.5, 48.26, 2.5, 2.5), C["sock"])
        for i in range(19):                      # 뒷면 납땜 끝
            s.add(cyl(g.MCU_PIN0 + i * 2.54, y, B, 1.5, 1.4), C["metal"])
    zb = zs - 2.5 - g.BOARD_T
    cy = y0 + g.MOD_H / 2
    s.add(box(x0, y0, zb, g.MOD_W, g.MOD_H, g.BOARD_T), "#222a38")
    s.add(box(x0 - 1.5, cy - 4.5, zb - 3.2, 7.3, 9.0, 3.2), C["metal"])
    for yy in (cy - 9, cy + 6):
        s.add(box(x0 + 1.5, yy, zb - 1.8, 4, 3, 1.8), C["white"])
    s.add(box(x0 + 12, cy - 3, zb - 1.0, 6, 6, 1.0), C["chip"])
    s.add(box(x0 + 23, cy - 9, zb - 0.8, 25.5, 18, 0.8), "#1b1b1b")
    s.add(box(x0 + 24, cy - 8, zb - 3.2, 17, 16, 2.4), C["metal"])
    for i in range(4):
        s.add(box(x0 + 43, cy - 8 + i * 4.4, zb - 0.95, 4.5, 1.0, 0.15), "#c8a84e")
    q = next(i for i in g.FRONT if i[0].startswith("3.3V 예비"))     # JP16~18 (시프터 자리는 평소 비움)
    for i in range(3):
        for dx in (0.1, 2.0):
            s.add(box(23.0 + i * 4.8 + dx, q[2] + 0.2, F - 0.06, 1.5, 2.0, 0.06), "#c8a84e")
    for cx, y, n in ((g.J2_X, g.J2_Y, 14), (g.J4_X, g.J4_Y, 4)):      # 화면 14핀, 아래쪽 4핀 (받침)
        s.add(box(cx - n * 1.27, y - 1.25, F - g.TFT_SOCKET, n * 2.54, 2.5, g.TFT_SOCKET), C["sock"])
    for x, y in g.LDO_C:                         # 안 B3: 3행, 90° 돌림 (구멍 줄 세로, 탭이 오른쪽 = 안테나 쪽, 칩용 캡은 왼쪽)
        def rb(dx, dy, w, h, z, t, c):           # 옛 세로 배치 (dx, dy, w, h) → 돌린 자리
            s.add(box(x + dy, y - dx - w, z, h, w, t), c)
        if module:                               # 보유 모듈 (HW-764), 칩 면이 왼쪽
            for k in (-2.54, 0, 2.54):
                rb(k - 0.32, -1.72, 0.64, 0.64, F - 3.5, 3.5, "#c8a84e")
            rb(-3.9, -2.7, 7.8, 2.5, F - 3.2, 2.5, C["sock"])
            rb(-4.15, -4.3, 8.3, 1.6, F - g.MODL_H, 12.5, "#1f3f8f")
            rb(-3.25, -5.9, 6.5, 1.6, F - g.MODL_H + 2.5, 3.5, C["chip"])
            continue
        rb(-3.25, -1.85, 6.5, 3.5, F - 1.7, 1.7, C["chip"])       # SOT-223 (탭이 오른쪽)
        rb(-1.5, 1.65, 3.0, 1.75, F - 0.3, 0.3, C["metal"])
        for k in (-2.3, 0, 2.3):
            rb(k - 0.35, -3.6, 0.7, 1.75, F - 0.3, 0.3, C["metal"])
        rb(-3.8, -7.45, 3.5, 2.7, F - 1.9, 1.9, "#b08d57")
        rb(1.4, -6.75, 2.0, 1.25, F - 1.0, 1.0, "#b08d57")
    for x, y in g.CAPS_RAIL if module else ():
        s.add(cyl(x, y, F - g.CAP_H, g.CAP_D, g.CAP_H), "#2b3550")
    bx = cq_lying(g.BIG_X + 2.0, g.BIG_Y, F - 0.3 - g.BIG_D / 2, g.BIG_D, g.BIG_L)
    s.add(bx, "#2b3550")
    for d in (-2.5, 2.5):
        s.add(box(g.BIG_X - 0.3, g.BIG_Y + d - 0.3, F - 5.8, 0.6, 0.6, 5.8), C["metal"])
        s.add(box(g.BIG_X, g.BIG_Y + d - 0.3, F - 5.8, 2.2, 0.6, 0.6), C["metal"])
    for x in (15.35, 19.15):                     # 전압 측정 100nF
        s.add(box(x - 1.0, 48.8, F - 0.9, 2.0, 1.25, 0.9), "#b08d57")
    if lab:
        s.label("TFT 14핀 긴 암 소켓 (화면을 바로 꽂음)", 30, g.J2_Y, F - g.TFT_SOCKET, "R")
        s.label("화면 받침 1×4 소켓 (SD 핀 자리)", g.J4_X, g.J4_Y, F - g.TFT_SOCKET, "R")
        s.label("저항 자리: 구멍 2개\n(리드 저항, 0805도 됨)", 40, 20, F - 0.5, "R")
        s.label("시험 핀 구멍: 5V·3.3V·GND\n(점퍼 핀을 꽂음)", 49, 30.48, F, "R")
        s.label("시험 핀 구멍: EN·BOOT·SDA·SCL", 1.85, 17.8, F, "L")
        s.label("NodeMCU-32S\n(소켓 두 줄에 꽂음)", 30, 67, zb - 3, "R")
        s.label("USB-C: 전원·업로드\n(왼쪽 옆벽)", 2, cy, zb - 3, "L")
        s.label("안테나", 47, 61, zb - 1, "R")
        s.label("EN·BOOT 버튼 *", 5, cy - 8, zb - 1.8, "L")
        s.label("전압 측정 저항 4개\n(100kΩ, 세움)", 18, 40, F - 0.5, "R")
        s.label("보유 모듈 HW-764 3개\n(세워 납땜)" if module else "3.3V 레귤레이터 칩 3개\n(예비 안)", g.LDO_C[0][0] + 4, g.LDO_C[0][1], F - (13 if module else 1.7), "R")
        if module:
            s.label("보유 470µF 3개 (세움)\n레일마다 하나", *g.CAPS_RAIL[2], F - g.CAP_H, "R")
        s.label("보유 1000µF (눕힘, 5V)\n케이블 타이로 고정", 10, g.BIG_Y, F - 10.8, "L")


def heads(s, pts, z=None):
    for x, y in pts:
        s.add(cyl(x, y, F - 1.6, 4.5, 1.6), C["nylon"])


def ze07(s, lab=True, side="R"):
    x, y = g.ZE_XY
    for yy in (y + 1.3, y + 24.1):
        s.add(box(x, yy - 1, B, 22.4, 2, g.ZE_SOCKET), C["sock"])
    z = B + g.ZE_SOCKET
    s.add(box(x, y, z, 22.4, 25.4, g.ZE_PCB), "#1c5d99")
    s.add(cyl(x + 11.2, y + 12.7, z + g.ZE_PCB, 20, g.ZE_CAN), C["can"])
    s.add(cyl(x + 11.2, y + 12.7, z + g.ZE_PCB + g.ZE_CAN - 0.05, 6, 0.1), C["white"])
    if lab:
        s.label("ZE07-CO (일산화탄소)", x + 14, y + 12, z + 18, side)


def conn(s, c, z=B, h=None, color=None):
    s.add(box(c[1] + 0.4, c[2] + 0.75, z, 6.0, 2.9, h or g.BM_H), color or C["white"])


def empty_chip_pads(s, sites):
    for c in sites:
        s.add(box(c[1], c[2], B, c[3], c[4], 0.05), "#c8a84e")


def back_smt(s, lab=True):
    cx, cy = g.SHT_XY[0] + g.BO_W / 2, g.SHT_XY[1] + g.BO_H / 2
    s.add(box(cx - 0.75, cy - 0.75, B, 1.5, 1.5, 0.54), C["chip"])
    s.add(cyl(cx, cy, B + 0.5, 0.7, 0.1), C["white"])
    for site in (g.SHT_0R, g.SCD_0R):
        for i in range(3):
            s.add(box(site[1] + 0.8, site[2] + 0.2 + i * 1.6, B, 1.6, 0.8, 0.5), C["chip"])
    x, y = g.SCD_CHIP
    s.add(box(x - 5.05, y - 5.05, B, 10.1, 10.1, 0.8), C["white"])
    s.add(box(x - 4.25, y - 4.25, B + 0.8, 8.5, 8.5, 5.5), C["metal"])
    s.add(box(x - 2.5, y - 2.5, B + 6.3, 5, 5, 0.1), "#ffffff")
    gh = g.GH_SITE
    s.add(box(gh[1], gh[2], B, gh[3], gh[4], 4.3), C["white"])
    if lab:
        s.label("SHT45 칩 (온습도)\n둘레 ㄷ자 홈 = 열 차단", cx, cy, B + 0.6, "R")
        s.label("0Ω 3개 (칩 분리용)", g.SHT_0R[1] + 1.6, g.SHT_0R[2] + 2, B + 0.5, "L")
        s.label("SCD41 칩 (CO2)", x, y, B + 6.3, "L")
        s.label("0Ω 3개 (칩 분리용)", g.SCD_0R[1] + 1.6, g.SCD_0R[2] + 2, B + 0.5, "L")
        s.label("SDA↔SCL 바꿈 자리\n(커넥터마다)", g.SWS[3][1] + 1.8, g.SWS[3][2] + 2, B, "R")
        s.label("SEN68 케이블 커넥터\n(JST GH 6핀)", gh[1] + 2, gh[2] + 6, B + 4.3, "R")
        s.label("빈 볼트 구멍 Ø2.7\n(브레이크아웃용, 11개)", *g.BOLTS_BO[1], B, "R")


def adafruit(s, z, kind, xy=None, bolts=None):
    """25.4 × 17.78 보드를 세로로 (구멍 4, QT 커넥터 위·아래)."""
    x, y = xy or g.SHT_XY
    b = box(x, y, z, g.BO_W, g.BO_H, g.BO_T)
    for hx, hy in [(x + i, y + j) for i in (2.54, 15.24) for j in (2.54, 22.86)]:
        b -= cyl(hx, hy, z - 1, 2.5, 4)
    s.add(b, {"sht": C["bo"], "sgp": "#2f6b4f"}.get(kind, "#7a2454"))
    zt = z + g.BO_T
    mx = x + g.BO_W - 8.89
    for yy in (y + g.QT_IN, y + g.BO_H - g.QT_IN - g.QT_D):                                # QT: 짧은 변에서 0.7 안쪽, 6.0 × 4.95 (공식 STEP)
        s.add(box(mx - g.QT_W / 2, yy, zt, g.QT_W, g.QT_D, g.QT_H), C["white"])
    if kind == "sht":
        s.add(box(mx - 0.75, y + 11.95, zt, 1.5, 1.5, 0.54), C["chip"])
        s.add(box(mx - 4.2, y + 16, zt, 2.9, 1.6, 1.1), C["chip"])
    elif kind == "sgp":
        s.add(box(mx - 1.22, y + 11.48, zt, 2.44, 2.44, 0.85), C["chip"])
    else:
        s.add(box(x + g.BO_W - 5.0, y + 7.2, zt, 4.5, 11, 4.3), C["white"])
    return mx, zt


def scd_sensor(s, x, y, z):
    s.add(box(x - 5.05, y - 5.05, z, 10.1, 10.1, 0.8), C["white"])
    s.add(box(x - 4.25, y - 4.25, z + 0.8, 8.5, 8.5, 5.5), C["metal"])
    s.add(box(x - 2.5, y - 2.5, z + 6.3, 5, 5, 0.1), "#ffffff")


def scd_board(s, x, y):
    """1순위: Adafruit SCD-41 (5190), 볼트 4개 + QT 케이블."""
    a, z = g.AD_SCD, g.SCD_BZ
    b = box(a[0], a[1], z, a[2], a[3], g.BO_T)
    for hx, hy in g.BOLTS_SCD:
        b -= cyl(hx, hy, z - 1, 3.0, 4)
        s.add(cyl(hx, hy, B, 4.5, g.SPACER_SCD), C["nylon"])
        s.add(cyl(hx, hy, z + g.BO_T, 4.5, 1.6), C["nylon"])
    s.add(b, "#2f2f7a")
    zt = z + g.BO_T
    for xx in (a[0], a[0] + a[2] - 4.25):
        s.add(box(xx, a[1] + 11.43 - 3, zt, 4.25, 6, g.QT_H), C["white"])
    scd_sensor(s, x, y, zt)
    q = g.QT3
    cx, cy = q[1] + 3.4, q[2] + 2.2
    s.add(box(cx - 2.5, q[2] + 1.0, B + 3.2, 5, 2.4, 3.2), C["white"])
    for i, c in enumerate(("#d0312d", "#222222", "#e0b400", "#2a62c9")):
        k = (i - 1.5) * 0.9
        wire(s, [(cx + k, cy, B + 6), (cx + k, cy, B + 9.5), (29.0, a[1] + 11.43 + k, zt + 1.5),     # 안 B3: 보드 오른쪽 QT로
                 (a[0] + a[2] - 0.5, a[1] + 11.43 + k, zt + 1.5)], c)


def scd_module(s, x, y):
    """2순위: 보유 4핀 모듈을 1×4 암 소켓에 꽂음 (볼트·케이블 없음)."""
    k, (mx, my) = g.SCD_SOCK, g.SCD_XY
    s.add(box(*k[1:3], B, *k[3:], g.SCD_SOCKET), C["sock"])
    s.add(box(*k[1:3], B + g.SCD_SOCKET, *k[3:], g.HDR_PLASTIC), C["sock"])
    s.add(box(mx, my, g.SCD_Z, g.SCD_W, g.SCD_H, 1.55), "#2f2f7a")
    s.add(box(mx + 2, my + g.SCD_H - 5, B + 1.5, g.SCD_W - 4, 4, g.SCD_Z - B - 1.5), "#777777")       # 받침 폼
    for i in range(4):
        s.add(cyl(x - 3.81 + i * 2.54, my + 1.5, g.SCD_Z + 1.55, 1.7, 0.8), C["metal"])
    scd_sensor(s, x, y, g.SCD_Z + 1.55)


def ze08(s, lab=True):
    """기본안: ZE08-CH2O (볼트 2 + 7핀 케이블)."""
    x, y, z = *g.ZE08_XY, g.ZE08_Z
    b = box(x, y, z, g.ZE08_W, g.ZE08_H, g.ZE08_PCB)
    for hx, hy in g.BOLTS_ZE08:
        b -= cyl(hx, hy, z - 1, 2.2, 4)
        s.add(cyl(hx, hy, B, 4, g.SPACER_ZE08), C["nylon"])
        s.add(cyl(hx, hy, z + g.ZE08_PCB, 3.8, 1.4), C["nylon"])
    s.add(b, "#1c5d99")
    cx, cy = g.ZE08_C
    zt = z + g.ZE08_PCB
    s.add(box(cx - 7, cy - 7.5, zt, 14, 15, g.ZE08_CAN), C["sock"])
    s.add(cyl(cx, cy, zt + g.ZE08_CAN, 11, 0.1), C["white"])
    s.add(box(x, cy - 5.3, zt, 4.5, 10.6, 3.4), C["white"])
    s.add(box(42, y + 2, B, 6, 11, g.SPACER_ZE08), "#777777")          # 반대쪽 받침 폼
    q = g.ZE08_CN
    s.add(box(q[1], q[2], B, q[3], q[4], 5.0), C["white"])
    for i in range(7):
        k = (i - 3) * 1.25
        wire(s, [(q[1] + 5.8 + k, q[2] + 2, B + 5), (q[1] + 5.8 + k, q[2] + 2, B + 11), (17.5 + k * 0.6, 80, z + 1),
                 (19 + k * 0.4, cy + 1 + k, zt + 1.7), (x + 0.4, cy + k, zt + 1.7)], "#333333" if i % 2 else "#c0392b", 0.7)
    if lab:
        s.label("ZE08-CH2O (포름알데히드)\n볼트 2개 + 7핀 케이블", cx, cy - 4, zt + 4, "L")
        s.label("ZE08 7핀 커넥터 *", q[1] + 3, q[2] + 2, B + 5, "R")


def stack_wall(s, lab=True, off=0.0):
    """안 A2: SHT45 보드는 뒷벽 (부품면 PCB 쪽), SEN6x 보드는 SEN68 왼쪽 옆면에 세움 (부품면 SHT45 쪽, GH 변이 PCB 쪽).
    off = 뒷벽을 뺀 거리. 돌려줌: (SHT45 QT 끝, SEN6x QT 끝) = 케이블이 닿는 점."""
    x, y = g.STACK_XY
    zs = g.STACK_SHT_Z + off
    for tx, ty, tw, th in ((1, 1, g.BO_W - 2, 5.7), (1, 18.7, g.BO_W - 2, 5.7), (14.4, 6.7, 2.38, 12.0)):   # 폼 테이프 ㄷ자: 가운데 공기 구멍 (Ø10)·칩 둘레를 비움, 열린 쪽 = 핀 줄
        s.add(box(x + tx, y + ty, zs + g.BO_T, tw, th, g.TAPE), "#e8e2c8")
    b = box(x, y, zs, g.BO_W, g.BO_H, g.BO_T)
    for hx, hy in [(x + i, y + j) for i in (2.54, 15.24) for j in (2.54, 22.86)]:
        b -= cyl(hx, hy, zs - 1, 2.5, 4)
    s.add(b, C["bo"])
    mx = x + g.BO_W / 2
    s.add(box(mx - 0.75, y + g.BO_H / 2 - 0.75, zs - 0.54, 1.5, 1.5, 0.54), C["chip"])        # SHT45 칩 (PCB 쪽)
    for yy in (y + g.QT_IN, y + g.BO_H - g.QT_IN - g.QT_D):
        s.add(box(mx - g.QT_W / 2, yy, zs - g.QT_H, g.QT_W, g.QT_D, g.QT_H), C["white"])     # SHT45 QT (위만 씀)
    # SEN6x 보드 (세움): 판 X 21.6~23.2, 테이프 23.2~24.2
    px, z0, z1 = g.SIDE_PCB, g.SIDE_Z0 + off, g.SIDE_Z1 + off
    y0, y1 = g.SIDE_Y
    yc = (y0 + y1) / 2
    s.add(box(px + g.BO_T, y0 + 1, z0 + 1, g.TAPE, g.BO_H - 2, g.BO_W - 2), "#e8e2c8")
    s.add(box(px, y0, z0, g.BO_T, g.BO_H, g.BO_W), "#7a2454")
    s.add(box(px - g.SIDE_GH_H, yc - g.SIDE_GH_W / 2, z0, g.SIDE_GH_H, g.SIDE_GH_W, 4.5), C["white"])           # GH (PCB 쪽 변)
    zc = (z0 + z1) / 2
    for yy in (y0 + g.QT_IN, y1 - g.QT_IN - g.QT_D):
        s.add(box(px - g.QT_H, yy, zc - g.QT_W / 2, g.QT_H, g.QT_D, g.QT_W), C["white"])                 # QT (위만 씀)
    pz = g.SIDE_PIN_Z + off
    for i in range(5):                                                                      # 핀 줄 (VIN·3Vo·GND·SCL·SDA)
        s.add(box(px - 0.3, yc + (2 - i) * 2.54 - 0.32, pz - 0.32, 0.3, 0.64, 0.64), C["metal"])
    s.add(box(px - g.SIDE_CAP, yc + 3.81 - 2.55, pz - 1.3, g.SIDE_CAP - 2.5, 5.1, 2.6), "#222222")   # 점퍼 캡 VIN–3Vo
    s.add(box(px - 2.5, yc + 3.81 - 2.55, pz - 1.27, 2.5, 5.1, 2.54), "#333333")                   # 핀헤더 2핀 몸체
    if lab:
        s.label("SHT45 보드: 뒷벽에 붙음\n(테이프 ㄷ자, 공기 구멍 안 막음)", x + 3, y + 4, zs - g.QT_H, "R")
        s.label("SEN6x 보드: SEN68 옆면에 세움\n점퍼 캡 VIN–3Vo (3.3V 전용)", px - 4, y0 + 3, z0 + 8, "R")
    return (mx, y + g.BO_H, zs - g.QT_H / 2), (px - g.QT_H / 2, y1, zc)


def back_bo(s, lab=True, module=False, scd=True):
    """scd=False면 기본안 (SHT45 아래에 SGP40). SEN6x는 PCB GH에 바로."""
    if scd:
        empty_chip_pads(s, [g.SCD_CHIP_SITE])
    if scd:                                          # 안 A2: SHT45는 뒷벽, SEN6x 보드는 SEN68 옆면 (PCB 볼트 구멍은 선택, 비워 둠)
        e_sht, e_sen = stack_wall(s, lab)
    else:
        mx, z2 = adafruit(s, g.SHT_BO_Z, "sht")
        z1 = adafruit(s, g.SEN_BO_Z, "sgp")[1]
        for x, y in g.BOLTS_BO:
            s.add(cyl(x, y, B, 4.5, g.SPACER_SEN), C["nylon"])
            s.add(cyl(x, y, z1, 4.5, g.SPACER_SHT), C["nylon"])
            s.add(cyl(x, y, z2, 4.5, 1.6), C["nylon"])
        top = g.SHT_XY[1] + g.BO_H
    for c in (g.QT1, g.QT2) + ((g.QT3,) if scd else ()):
        conn(s, c)
    if scd:                                          # QT1 ← SHT45 보드, QT2 ← SEN6x 보드 (보드끼리는 안 이음)
        ends = ((g.QT1, e_sht), (g.QT2, e_sen))
    else:
        ends = ((g.QT2, (mx, top - 0.5, z2 + 1.5)), (g.QT1, (mx, top - 0.5, z1 + 1.5)))
    for c, (ex, ey, ez) in ends:
        cx = c[1] + 3.4
        s.add(box(cx - 2.5, c[2] + 1.0, B + 3.2, 5, 2.4, 3.2), C["white"])
        cable(s, (cx, c[2] + 2.2, B + 6), (ex, ey + 0.5, ez), 2.0, [(0.5 * (cx + ex), ey + 3.8, 0.5 * (B + 6 + ez))])
    if not scd:                                      # PCB GH (J10): 기본안만. 안 A2는 SEN6x 보드 GH로 (J10 비움)
        gh = g.GH_SITE
        s.add(box(gh[1], gh[2], B, gh[3], gh[4], 4.3), C["white"])
    x, y = g.SCD_C
    if scd:
        (scd_module if module else scd_board)(s, x, y)
    w = g.SWAP
    if module:                                       # 바꿈 자리 (1x4 소켓 아래)
        for i in range(6):
            s.add(box(w[1] + 1 + i * 1.2, w[2] + 1.2, B, 0.9, 1.8, 0.06), "#c8a84e")
        for i in range(2):
            s.add(box(w[1] + 9.5, w[2] + 0.6 + i * 1.8, B, 1.6, 0.8, 0.5), C["chip"])
    if lab:
        if not scd:
            s.label("SHT45 보드 (Adafruit 5665)\n볼트 4개 + 4핀 케이블", mx - 4, 8, z2, "R")
        if not scd:
            s.label("SGP40 보드 (VOC, Adafruit 4829)\n그 아래 겹침, 같은 볼트 4개", g.SHT_XY[0] + 1, 26.2, z1 - 0.8, "R")
        s.label("센서 보드용 4핀 커넥터\n(STEMMA QT, 3.3V)", g.QT2[1] + 4, g.QT2[2] + 2.2, B + 6, "R")
        if not scd:
            s.label("SEN63C 케이블 커넥터\n(JST GH 6핀)", gh[1] + 2, gh[2] + 6, B + 4.3, "R")
        if module:
            s.label("보유 SCD41 모듈 (4핀)\n1×4 소켓에 꽂음", x - 4, y + 2, g.SCD_Z + 1.6, "L")
            s.label("핀 순서 바꿈 자리", w[1] + 10, w[2] + 2, B + 0.5, "L")
        elif scd:
            s.label("SCD41 보드 (Adafruit 5190, 새로 삼)\n볼트 + 4핀 케이블", x + 9, y - 7, g.SCD_BZ + 1.6, "L")


SEN = (24.2, 0.5, 25.6, 55.2)


def sen_xy(x, y):
    return SEN[0] + SEN[2] - y, SEN[1] + x


def sen68(s, lab=True, gh=None, side="L"):
    z = B + g.SEN68_GAP
    s.add(box(*SEN[:2], z, *SEN[2:], g.SEN68_T), C["sen"])
    fx, fy = sen_xy(42.4, 12.8)
    s.add(cyl(fx, fy, z + g.SEN68_T - 0.02, 20.5, 0.1), "#11151a")
    s.add(cyl(*sen_xy(6.7, 18.2), z + g.SEN68_T - 0.02, 6, 0.1), "#11151a")
    if lab:
        s.label("SEN68 (미세먼지·VOC·NOx·HCHO)\n실제로는 뒷벽에 붙음", SEN[0] + 12, 18, z + g.SEN68_T, side)


def sen_cable(s, smt=True):
    z = B + g.SEN68_GAP + 4
    if not smt:                                     # 안 A2: SEN68 면 B 커넥터 → PCB 쪽 틈 3.2 → SEN6x 보드 GH (옆은 SEN6x 보드가 막음)
        yc = (g.SIDE_Y[0] + g.SIDE_Y[1]) / 2
        gx = g.SIDE_PCB - g.SIDE_GH_H / 2
        zt = B + g.SEN68_GAP - 0.8
        pts = [(gx, yc, g.SIDE_Z0 + 1), (gx, yc, g.SIDE_Z0 - 1.5), (gx + 1.5, yc + 2, zt), (25.0, yc + 4, zt), (29.5, 21.0, zt), (30.0, 22.5, B + g.SEN68_GAP + 0.5)]
        for i in range(6):
            k = (i - 2.5) * 0.7
            wire(s, [(x, y + k, zz) for x, y, zz in pts], "#333333" if i % 2 else "#c0392b", 0.7)
        return
    gh = g.GH_SITE
    cx, cy = gh[1] + gh[3] / 2, gh[2] + gh[4] / 2      # 위 입구 (BM06B): 케이블이 판에서 곧게 나옴
    pts = [(cx, cy, B + 4.3), (cx, cy, B + 8), (cx - 2, 57.5, B + 9), (23.7, 45, z), (24.4, 30, z)]
    for i in range(6):
        k = (i - 2.5) * 0.7
        wire(s, [(x, y, zz + k) for x, y, zz in pts], "#333333" if i % 2 else "#c0392b", 0.7)


def case(s, back=True, side_open=None, off=0.0):
    """개념 케이스. side_open: 'R'이면 오른쪽 옆벽을 뺌."""
    d = g.WALL_IN + g.WALL_T + WALL
    xl, xr = g.CASE_X
    for n, a, b, y0, y1, z0, z1 in g.ribs():         # 격벽: 아래 두 꼭지점, 뚜껑 밑면 두 곳 (앞뒤 한 쌍씩)
        s.add(box(a, y0, z0, b - a, y1 - y0, z1 - z0), "#e0b65c")
    fw = box(xl - WALL, -WALL, -WALL, xr - xl + 6, g.CASE_H + 6, WALL) - box(4, 12.7, -WALL - 1, 43.4, 60.9, WALL + 2)
    s.add(fw, C["case"])
    left = box(xl - WALL, -WALL, 0, WALL, g.CASE_H + 6, d - WALL) - box(xl - WALL - 1, 58.0, F - g.MCU_STACK - 1.6, WALL + 2, 13.0, 7.0)
    s.add(left, C["case"])
    if side_open != "R":
        s.add(box(xr, -WALL, 0, WALL, g.CASE_H + 6, d - WALL), C["case"])
    for y in (-WALL, g.CASE_H):
        p = box(xl, y, 0, xr - xl, WALL, d - WALL)
        for z0, z1 in ((7.0, 15.0), (24.0, 40.0)):
            for x in (6, 16, 26, 36):
                p -= box(x, y - 1, z0, 6, WALL + 2, z1 - z0) if z0 < 20 else box(x, y - 1, z0 + 4, 6, WALL + 2, 3)
        s.add(p, C["case"], 1.0 if y < 0 else (0.35 if side_open else 1.0))
    if back:
        z = g.WALL_IN + off
        w = box(xl, 0, z, xr - xl, g.CASE_H, g.WALL_T)
        for x, y, dia in g.HOLES:
            w -= cyl(x, y, z - 1, dia, g.WALL_T + 2)
        w -= cyl(*sen_xy(42.4, 12.8), z - 1, 21.5, g.WALL_T + 2)
        w -= cyl(*sen_xy(6.7, 18.2), z - 1, 7, g.WALL_T + 2)
        a, b = sen_xy(3.2, 2.8), sen_xy(10.2, 9.8)
        w -= box(min(a[0], b[0]) - .5, min(a[1], b[1]) - .5, z - 1, 8, 8, g.WALL_T + 2)
        s.add(w, C["case"])


def tft(s):
    s.add(box(4, 4.5, 1.0, 43, 77, 1.6), "#8c1c1c")
    s.add(box(4.2, 12.9, -3.0, 42.6, 60.5, 4.0), "#151a22")
    s.add(box(*g.TFT_SD[1:3], 2.6, *g.TFT_SD[3:5], 3.0), C["metal"])   # SD 슬롯 (앞에서 볼 때 오른쪽)
    for cx, y, n in ((g.J2_X, g.J2_Y, 14), (g.J4_X, g.J4_Y, 4)):
        s.add(box(cx - n * 1.27, y - 1.25, 2.6, n * 2.54, 2.5, g.TFT_HDR_BOT - 2.6), C["sock"])


def render(s, name, title, notes, d, center, scale, size=(W, H)):
    p = pv.Plotter(off_screen=True, window_size=size, lighting="light_kit")
    p.set_background("white")
    for sh, col, op in s.parts:
        if not isinstance(sh, pv.PolyData):
            v, t = sh.tessellate(0.05, 0.2)
            sh = pv.PolyData(np.array([(q.X, q.Y, q.Z) for q in v]),
                             np.hstack([[3, *tri] for tri in t]).astype(np.int64))
            e = sh.extract_feature_edges(30)
            if e.n_points and op == 1.0:
                p.add_mesh(e, color="#222222", line_width=1.6)
        p.add_mesh(sh, color=col, opacity=op, ambient=0.35, diffuse=0.8)
    dv = np.array(d, float) / np.linalg.norm(d)
    c = np.array((center[0], center[1], -center[2]), float)
    p.camera.position, p.camera.focal_point, p.camera.up = tuple(c + dv * 300), tuple(c), (0, 1, 0)
    p.enable_parallel_projection()
    p.camera.parallel_scale = scale
    p.enable_anti_aliasing("ssaa")
    img = Image.fromarray(p.screenshot(None, return_img=True))
    right = np.cross(-dv, (0, 1, 0))
    right /= np.linalg.norm(right)
    up = np.cross(right, -dv)
    k = size[1] / 2 / scale
    p.close()
    top = 60 + 32 * len(notes)
    im = Image.new("RGB", (size[0] + 2 * MARGIN, size[1] + top), "white")
    im.paste(img, (MARGIN, top))
    dr = ImageDraw.Draw(im)
    f1, f2, f3 = (ImageFont.truetype(FONT, n) for n in (36, 24, 26))
    dr.text((24, 12), title, fill="black", font=f1)
    for i, t in enumerate(notes):
        dr.text((24, 62 + i * 32), t, fill="#444444", font=f2)
    for side in "LR":
        items = []
        for n, q, sd in s.labels:
            if sd == side:
                r = np.array(q) - c
                items.append([n, MARGIN + size[0] / 2 + r @ right * k, top + size[1] / 2 - r @ up * k])
        items.sort(key=lambda i: i[2])
        y = top + 10
        ys = []
        for n, _, py in items:                       # 글자가 안 겹치게 아래로 밀어 냄
            h = 34 * (n.count("\n") + 1)
            y = max(y, py - h / 2)
            ys.append(y)
            y += h + 22
        over = max(0, y - (top + size[1]))
        ys = [v - over if i and v - over > top else v for i, v in enumerate(ys)] if over else ys
        for (n, px, py), y in zip(items, ys):
            h = 34 * (n.count("\n") + 1)
            wd = max(dr.textlength(t, font=f3) for t in n.split("\n"))
            x = MARGIN - 20 - wd if side == "L" else MARGIN + size[0] + 20
            dr.multiline_text((x, y), n, fill="black", font=f3, spacing=4)
            xa = MARGIN - 12 if side == "L" else MARGIN + size[0] + 12
            dr.line((xa, y + h / 2, px, py), fill="#c62828", width=3)
            dr.ellipse((px - 6, py - 6, px + 6, py + 6), fill="#c62828")
    im.save(OUT / f"render-{name}.png")
    print("wrote", f"render-{name}.png")


BOARD = (g.IN_W / 2, g.IN_H / 2, B)
STAR = "* = 크기·높이가 가정. 부품은 상자 모양, 치수는 gen_concept.py와 같음. 전선 색 순서는 실제와 다름"


def main():
    s = Scene()
    pcb(s); front(s); heads(s, g.BOLTS_BO + g.BOLTS_SCD)
    s.label("나일론 볼트 머리 (브레이크아웃 고정)", *g.BOLTS_BO[2], F - 1.6, "R")
    render(s, "front", "(a) PCB 앞면 — MCU·전원·화면 연결", ["앞에서 본 모습 (화면을 뺀 상태). 기본 구성. PCB 50.6 × 86", STAR], (-0.35, 0.3, 1), BOARD, 52)
    s = Scene()
    pcb(s); front(s, module=False); heads(s, g.BOLTS_BO + g.BOLTS_SCD)
    render(s, "front-chip", "(a2) PCB 앞면 — 예비 안: 레귤레이터 자리에 칩을 단 경우", ["모듈 대신 TLV1117LV33 + 세라믹. 전해 470µF는 달지 않음", STAR], (-0.35, 0.3, 1), BOARD, 52)
    back = (0.35, 0.3, -1)
    mirror = "뒤에서 본 모습이라 좌우가 앞면 그림과 반대. 앞면과 같은 축척"
    s = Scene()
    pcb(s); front(s, False); back_smt(s); ze07(s)
    render(s, "back-smt", "(b) PCB 뒷면 — 칩을 직접 실장 (ALT_SMT)", [mirror + ". SEN68은 뒷벽에 붙으므로 뺌", STAR], back, BOARD, 52)
    s = Scene()
    pcb(s); front(s, False); heads(s, g.BOLTS_SCD); back_bo(s); ze07(s)
    render(s, "back-bo", "(c) PCB 뒷면 — 센서 보드를 4핀 케이블로 (ALT_BO, 안 A2: SHT45·SEN6x 보드는 뒷벽 자리에 그림)", [mirror + ". SEN68은 뒷벽에 붙으므로 뺌. SHT45 볼트 구멍은 선택 (비움)", STAR], back, BOARD, 52)
    s = Scene()
    pcb(s); front(s, False); back_bo(s, module=True); ze07(s)
    render(s, "back-bo-module", "(c-2) PCB 뒷면 — SCD41은 보유 4핀 모듈을 소켓에", [mirror + ". 볼트 보드 없음 (안 A2: SHT45는 뒷벽, SEN6x 보드는 SEN68 옆면)", STAR], back, BOARD, 52)
    s = Scene()
    pcb(s); front(s, False); heads(s, g.BOLTS_BO + g.BOLTS_ZE08); back_bo(s, scd=False); ze08(s); ze07(s)
    render(s, "back-base-bo", "(e) PCB 뒷면 — 기본안: SEN63C + SGP40 + SHT45 + ZE08 + ZE07 (BASE_BO)", [mirror + ". SEN63C는 뒷벽에 붙으므로 뺌", STAR], back, BOARD, 52)
    for smt in (False, True):
        tag = "smt" if smt else "bo"
        kind = "실장형 ALT_SMT" if smt else "브레이크아웃형 ALT_BO"
        s = Scene()
        case(s, back=False); pcb(s); front(s, False); tft(s); ze07(s)
        (back_smt if smt else back_bo)(s, False); sen68(s); sen_cable(s, smt)
        s.label("SHT45" if smt else "SHT45 보드 (뒷벽)", 8, 14, B + 1 if smt else g.STACK_SHT_Z - g.QT_H, "R")
        s.label("SCD41", *(g.SCD_CHIP if smt else g.SCD_C), B + 6 if smt else g.SCD_TOP, "L")
        s.label("SEN68 케이블 (6핀)" if smt else "SEN68 케이블 (6핀, PCB 쪽 틈으로)", *((14.5, 65.5, B + 4) if smt else (g.SIDE_PCB - 2, 13.6, g.SIDE_Z0 - 1.5)), "R")
        if not smt:
            s.label("SEN6x 보드 (SEN68 옆면에 세움)", g.SIDE_PCB + 0.8, 22, g.SIDE_Z0 + 6, "R")
        s.label("케이스 (개념, pcb-v1에서 설계)", g.IN_W + 1.5, 85, 45, "L")
        render(s, f"case-back-{tag}", f"(d) 케이스 안 — 뒷벽을 떼고 본 모습 ({kind})", ["뒤에서 본 모습. 실제 조립에서는 SEN68이 뒷벽에 붙어 함께 떨어짐", STAR], back, (25.5, 43, 25), 58)
    s = Scene()
    case(s, side_open="R"); pcb(s); front(s, False); tft(s); ze07(s, False); back_bo(s, False); sen68(s, False)
    s.label("화면 (TFT)", 47, 30, 1, "L")
    s.label("PCB (앞면 = 화면 쪽)", 51, 48, F + 0.8, "L")
    s.label("NodeMCU-32S", 50.2, 66, 9, "L")
    s.label("SEN68 (뒷벽에 붙음)", 49.8, 30, 35, "R")
    s.label("SCD41 보드 (Adafruit 5190)", 50.6, 72, g.SCD_BZ + 1, "R")
    s.label("뒷벽 (옛 판3, 개구부)", 51, 80, g.WALL_IN + 1.5, "R")
    render(s, "case-side-bo", "(d) 케이스 안 — 오른쪽 옆벽을 떼고 본 모습 (ALT_BO)",
           [f"왼쪽이 화면. 안쪽 깊이 {g.WALL_IN:.1f} (지금 판3 53.25). SHT45 보드와 ZE07은 SEN68 뒤에 가려짐", STAR], (1, 0.12, -0.12), (25.5, 43, 21), 52)
    s = Scene()
    case(s, off=14); pcb(s); front(s, False); tft(s); ze07(s, False); back_bo(s, False); sen68(s, False)
    s.label("공기구멍: SHT45", *g.HOLES[0][:2], g.WALL_IN + 17, "R")
    s.label("공기구멍: ZE07", *g.HOLES[2][:2], g.WALL_IN + 17, "R")
    s.label("공기구멍: SCD41", *g.HOLES[1][:2], g.WALL_IN + 17, "L")
    s.label("공기구멍: SEN68 팬", *sen_xy(42.4, 12.8), g.WALL_IN + 17, "L")
    render(s, "case-wall", "(d) 케이스 — 뒷벽을 닫기 직전 (ALT_BO)", ["뒷벽을 14 뒤로 뺀 상태. 개구부 자리·지름은 어림", STAR], (0.75, 0.45, -1), (25.5, 43, 28), 66)


if __name__ == "__main__":
    main()
