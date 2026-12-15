"""PCB 개념 3D 그림 (build123d 상자 모형 + pyvista 렌더). 치수는 gen_concept.py 상수를 그대로 씀.

실행: cd docs/cad; uv run python ../pcb/render_3d.py   →  docs/pcb/render-*.png
  (docs/cad의 uv 환경에 build123d·pyvista·pillow가 있음)

- 개념 단계라 부품은 상자·원기둥. 가정 치수인 부품은 이름 뒤에 * 표시
- 좌표: gen_concept과 같은 X (앞에서 봐 왼쪽 0), Y (위), Z (앞벽 안쪽 0 → 뒤). 3D에서는 오른손 좌표가 되게 z = -Z
- 케이스 바깥은 개념: 벽 3, 뒷벽 안쪽 WALL_IN. 실제 케이스는 v3에서 case-cad가 만듦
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
    body = box(0, 0, F, g.IN_W, g.IN_H, g.PCB_T)
    for x, y in g.BOLTS_BO + g.BOLTS_SCD + g.BOLTS_ZE08:
        body -= cyl(x, y, F - 1, g.BOLT_HOLE, g.PCB_T + 2)
    cx, cy = g.SHT_XY[0] + g.BO_W / 2, g.SHT_XY[1] + g.BO_H / 2       # SHT45 칩 둘레 ㄷ자 열 차단 홈
    for q in ((cx - 4, cy - 4, 8, 1), (cx - 4, cy + 3, 8, 1), (cx - 4, cy - 4, 1, 8)):
        body -= box(q[0], q[1], F - 1, q[2], q[3], g.PCB_T + 2)
    s.add(body, C["pcb"])


def front(s, lab=True, tft=False):
    y0 = 58.0
    zs = F - g.LOW_SOCKET                        # 소켓 앞 끝
    for y in (y0 + 1.4, y0 + 16.6):
        s.add(box(0.5, y - 1.25, zs, 22.9, 2.5, g.LOW_SOCKET), C["sock"])
        s.add(box(0.5, y - 1.25, zs - 2.5, 22.9, 2.5, 2.5), C["sock"])
    zb = zs - 2.5 - g.BOARD_T
    s.add(box(0, y0, zb, g.MOD_W, g.MOD_H, g.BOARD_T), "#222a38")
    s.add(box(-1.0, y0 + 4.5, zb - 3.2, 7.4, 9.0, 3.2), C["metal"])
    s.add(box(10.5, y0 + 5.5, zb - 0.9, 7, 7, 0.9), C["chip"])
    s.add(box(20.8, y0 + 4, zb - 1.0, 1.6, 10, 1.0), C["white"])
    s.add(box(8.0, 78.75, g.TFT_HDR_BOT, 35.6, 2.5, F - g.TFT_HDR_BOT), C["sock"])
    for i in range(3):
        s.add(box(29.5 + i * 6.3, 41, F - 1.2, 2.9, 1.6, 1.2), C["chip"])
        for dx in (-0.4, 2.2):
            s.add(box(29.3 + dx + i * 6.3, 43.6, F - 0.9, 1.6, 1.2, 0.9), "#b08d57")
    s.add(cyl(8.0, 49.5, F - 7.7, 6.3, 7.7), C["metal"])
    for i in range(4):
        s.add(box(13.5 + i * 2.3, 48.5, F - 0.5, 1.0, 2.0, 0.5), C["chip"])
    b = next(i for i in g.FRONT if i[0] == "부저")
    s.add(box(b[1], b[2], F - g.BUZ_T, g.BUZ, g.BUZ, g.BUZ_T) - cyl(b[1] + 4.25, b[2] + 4.25, F - g.BUZ_T - 0.1, 2.0, 1.0), C["sock"])
    s.add(box(14.5, 39, F - 1.1, 2.9, 1.4, 1.1), C["chip"])
    s.add(box(18.8, 39, F - 1.0, 2.6, 1.5, 1.0), C["chip"])
    if lab:
        s.label("TFT 14핀 암 소켓 (화면을 바로 꽂음)", 30, 80, g.TFT_HDR_BOT, "R")
        s.label("ESP32-S3 SuperMini *\n(소켓에 꽂음)", 14, 71, zb, "L")
        s.label("USB-C: 전원·업로드", 1.5, 67, zb - 3, "L")
        s.label("안테나", 21.6, 65, zb - 1, "R")
        s.label("5V 벌크 캡 *", 8, 50, F - 7.7, "L")
        s.label("전압 측정 저항", 18, 49.5, F - 0.5, "R")
        s.label("3.3V 레귤레이터 3개\n(센서마다 따로)", 43, 42, F - 1, "R")
        s.label("부저", 7, 39, F - 3.3, "L")
        s.label("부저 구동", 20, 39.5, F - 1, "R")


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
    x, y = g.SCD_C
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
        s.label("GH 6핀 커넥터\n(SEN68 케이블)", gh[1] + 2, gh[2] + 6, B + 4.3, "R")
        s.label("빈 볼트 구멍 Ø2.7\n(브레이크아웃용, 8개)", *g.BOLTS_BO[1], B, "R")


def adafruit(s, z, kind):
    """25.4 × 17.78 보드를 세로로 (구멍 4, QT 커넥터 위·아래)."""
    x, y = g.SHT_XY
    b = box(x, y, z, g.BO_W, g.BO_H, g.BO_T)
    for hx, hy in g.BOLTS_BO:
        b -= cyl(hx, hy, z - 1, 2.5, 4)
    s.add(b, {"sht": C["bo"], "sgp": "#2f6b4f"}.get(kind, "#7a2454"))
    zt = z + g.BO_T
    mx = x + g.BO_W - 8.89
    for yy in (y, y + g.BO_H - 4.25):
        s.add(box(mx - 3, yy, zt, 6, 4.25, g.QT_H), C["white"])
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
        wire(s, [(cx + k, cy, B + 6), (cx + k, cy, B + 8.5), (20.5 + k, 76, zt + 2),
                 (20.5 + k * 0.5, a[1] + 13 + k, zt + 1.5), (a[0] + 0.5, a[1] + 11.43 + k, zt + 1.5)], c)


def scd_module(s, x, y):
    """2순위: 보유 4핀 모듈을 1×4 암 소켓에 꽂음 (볼트·케이블 없음)."""
    k, (mx, my) = g.SCD_SOCK, g.SCD_XY
    s.add(box(*k[1:3], B, *k[3:], g.SCD_SOCKET), C["sock"])
    s.add(box(*k[1:3], B + g.SCD_SOCKET, *k[3:], g.HDR_PLASTIC), C["sock"])
    s.add(box(mx, my, g.SCD_Z, g.SCD_W, g.SCD_H, 1.55), "#2f2f7a")
    s.add(box(mx + 2, my + 1, B, g.SCD_W - 4, 4, g.SCD_Z - B), "#777777")       # 받침 폼
    for i in range(4):
        s.add(cyl(x - 3.81 + i * 2.54, my + g.SCD_H - 1.5, g.SCD_Z + 1.55, 1.7, 0.8), C["metal"])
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
    s.add(box(42, y + 6, B, 6, 11, g.SPACER_ZE08), "#777777")          # 반대쪽 받침 폼
    q = g.ZE08_CN
    s.add(box(q[1], q[2], B, q[3], q[4], 5.0), C["white"])
    for i in range(7):
        k = (i - 3) * 1.25
        wire(s, [(q[1] + 5.8 + k, q[2] + 2, B + 5), (q[1] + 5.8 + k, q[2] + 2, B + 11), (18 + k * 0.6, 77, z + 1),
                 (19 + k * 0.4, cy + 2 + k, zt + 1.7), (x + 0.4, cy + k, zt + 1.7)], "#333333" if i % 2 else "#c0392b", 0.7)
    if lab:
        s.label("ZE08-CH2O (포름알데히드)\n볼트 2개 + 7핀 케이블", cx, cy - 4, zt + 4, "L")
        s.label("ZE08 7핀 커넥터 *", q[1] + 3, q[2] + 2, B + 5, "R")


def back_bo(s, lab=True, module=False, scd=True):
    if scd:
        empty_chip_pads(s, [g.SCD_CHIP_SITE])
    mx, z1 = adafruit(s, g.SEN_BO_Z, "sen" if scd else "sgp")
    _, z2 = adafruit(s, g.SHT_BO_Z, "sht")
    for x, y in g.BOLTS_BO:
        s.add(cyl(x, y, B, 4.5, g.SPACER_SEN), C["nylon"])
        s.add(cyl(x, y, z1, 4.5, g.SPACER_SHT), C["nylon"])
        s.add(cyl(x, y, z2, 4.5, 1.6), C["nylon"])
    top = g.SHT_XY[1] + g.BO_H
    for c in (g.QT1, g.QT2) + ((g.QT3,) if scd else ()):
        conn(s, c)
    for c, z in ((g.QT1, z1), (g.QT2, z2)):
        cx = c[1] + 3.4
        s.add(box(cx - 2.5, c[2] + 1.0, B + 3.2, 5, 2.4, 3.2), C["white"])
        cable(s, (cx, c[2] + 2.2, B + 6), (mx, top - 0.5, z + 1.5), 2.0, [(0.5 * (cx + mx), top + 3.8, z + 1.2)])
    gh = g.GH_SITE                                   # GH는 두 방식 모두 실장 (SEN68을 바로 이어도 됨)
    s.add(box(gh[1], gh[2], B, gh[3], gh[4], 4.3), C["white"])
    x, y = g.SCD_C
    if scd:
        (scd_module if module else scd_board)(s, x, y)
    if lab:
        s.label("SHT45 보드 (Adafruit 5665)\n볼트로 맨 위에", mx - 4, 8, z2, "R")
        s.label(("SEN6x 보드 (Adafruit 6331)" if scd else "SGP40 보드 (VOC, Adafruit 4829)") + "\n그 아래 겹침, 같은 볼트 4개", g.SHT_XY[0] + 1, 26.2, z1 - 0.8, "R")
        s.label("나일론 볼트·서포트 M2.5 *", *g.BOLTS_BO[0][:1], g.BOLTS_BO[1][1], z2 + 1.6, "R")
        s.label("STEMMA QT 커넥터 2개\n+ 보유 QT 케이블 50mm", g.QT1[1] + 2, g.QT1[2] + 2.2, B + 6, "R")
        if module:
            s.label("보유 SCD41 모듈 (4핀)\n1×4 소켓에 꽂음", x - 4, y + 9, g.SCD_Z + 1.6, "L")
            s.label("받침 폼 *", x - 2, g.SCD_XY[1] + 1, B + 5, "L")
            s.label("QT 커넥터 (비움)", g.QT3[1] + 3, g.QT3[2] + 2, B + 4, "R")
        elif scd:
            s.label("SCD41 보드 (Adafruit 5190, 새로 삼)\n볼트 4개 + QT 케이블", x + 9, y - 7, g.SCD_BZ + 1.6, "L")
            s.label("STEMMA QT 커넥터 (SCD41용)", g.QT3[1] + 3.4, g.QT3[2] + 2, B + 6, "R")
        s.label("GH 6핀 커넥터\n" + ("(SEN68을 바로 이을 때)" if scd else "(SEN63C 케이블)"), gh[1] + 2, gh[2] + 6, B + 4.3, "R")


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


def sen_cable(s, smt):
    z = B + g.SEN68_GAP + 4
    if smt:
        gh = g.GH_SITE
        a = (gh[1] + gh[3], gh[2] + 5, B + 2.5)
        pts = [a, (a[0] + 5, a[1] - 1, B + 4), (23.0, 57.5, B + 5), (23.7, 45, z), (24.4, 30, z)]
    else:
        a = (g.SHT_XY[0] + g.BO_W, g.SHT_XY[1] + 12.7, g.SEN_BO_Z + 3.5)
        pts = [a, (a[0] + 3.2, a[1] + 1, a[2]), (22.6, 22, z + 2), (24.4, 30, z)]
    for i in range(6):
        k = (i - 2.5) * 0.7
        wire(s, [(x, y, zz + k) for x, y, zz in pts], "#333333" if i % 2 else "#c0392b", 0.7)


def case(s, back=True, side_open=None, off=0.0):
    """개념 케이스. side_open: 'R'이면 오른쪽 옆벽을 뺌."""
    d = g.WALL_IN + g.WALL_T + WALL
    fw = box(-WALL, -WALL, -WALL, g.IN_W + 6, g.IN_H + 6, WALL) - box(4, 12.7, -WALL - 1, 43.4, 60.9, WALL + 2)
    s.add(fw, C["case"])
    left = box(-WALL, -WALL, 0, WALL, g.IN_H + 6, d - WALL) - box(-WALL - 1, 60.55, 3.7, WALL + 2, 12.9, 7.0)
    s.add(left, C["case"])
    if side_open != "R":
        s.add(box(g.IN_W, -WALL, 0, WALL, g.IN_H + 6, d - WALL), C["case"])
    for y in (-WALL, g.IN_H):
        p = box(0, y, 0, g.IN_W, WALL, d - WALL)
        for z0, z1 in ((7.0, 15.0), (24.0, 40.0)):
            for x in (6, 16, 26, 36):
                p -= box(x, y - 1, z0, 6, WALL + 2, z1 - z0) if z0 < 20 else box(x, y - 1, z0 + 4, 6, WALL + 2, 3)
        s.add(p, C["case"], 1.0 if y < 0 else (0.35 if side_open else 1.0))
    if back:
        z = g.WALL_IN + off
        w = box(0, 0, z, g.IN_W, g.IN_H, g.WALL_T)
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
    s.add(box(13, 9, 2.6, 25, 27, 3.0), C["metal"])
    s.add(box(8, 78.75, 2.6, 35.6, 2.5, g.TFT_HDR_BOT - 2.6), C["sock"])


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
    render(s, "front", "(a) PCB 앞면 — MCU·전원·화면 연결", ["앞에서 본 모습 (화면을 뺀 상태). PCB 51 × 86", STAR], (-0.35, 0.3, 1), BOARD, 52)
    back = (0.35, 0.3, -1)
    mirror = "뒤에서 본 모습이라 좌우가 앞면 그림과 반대. 앞면과 같은 축척"
    s = Scene()
    pcb(s); front(s, False); back_smt(s); ze07(s)
    render(s, "back-smt", "(b) PCB 뒷면 — 칩을 직접 실장 (ALT_SMT)", [mirror + ". SEN68은 뒷벽에 붙으므로 뺌", STAR], back, BOARD, 52)
    s = Scene()
    pcb(s); front(s, False); heads(s, g.BOLTS_BO + g.BOLTS_SCD); back_bo(s); ze07(s)
    render(s, "back-bo", "(c) PCB 뒷면 — 브레이크아웃을 볼트·QT 케이블로 장착 (ALT_BO)", [mirror + ". SEN68은 뒷벽에 붙으므로 뺌", STAR], back, BOARD, 52)
    s = Scene()
    pcb(s); front(s, False); heads(s, g.BOLTS_BO); back_bo(s, module=True); ze07(s)
    render(s, "back-bo-module", "(c-2) PCB 뒷면 — SCD41 보드를 못 사면: 보유 4핀 모듈을 소켓에", [mirror + ". 나머지는 (c)와 같음", STAR], back, BOARD, 52)
    s = Scene()
    pcb(s); front(s, False); heads(s, g.BOLTS_BO + g.BOLTS_ZE08); back_bo(s, scd=False); ze08(s); ze07(s)
    render(s, "back-base-bo", "(e) PCB 뒷면 — 기본안: SEN63C + SGP40 + SHT45 + ZE08 + ZE07 (BASE_BO)", [mirror + ". SEN63C는 뒷벽에 붙으므로 뺌", STAR], back, BOARD, 52)
    for smt in (False, True):
        tag = "smt" if smt else "bo"
        kind = "실장형 ALT_SMT" if smt else "브레이크아웃형 ALT_BO"
        s = Scene()
        case(s, back=False); pcb(s); front(s, False); tft(s); ze07(s)
        (back_smt if smt else back_bo)(s, False); sen68(s); sen_cable(s, smt)
        s.label("SHT45" if smt else "SHT45 + SEN6x 보드", 5, 14, B + 1 if smt else g.SHT_BO_Z + 1.6, "R")
        s.label("SCD41", *g.SCD_C, B + 6 if smt else g.SCD_TOP, "L")
        s.label("SEN68 케이블 (GH 6핀)", *((14.5, 65.5, B + 4) if smt else (21.5, 15, g.SEN_BO_Z + 4)), "R")
        s.label("케이스 (개념, v3에서 설계)", g.IN_W + 1.5, 85, 45, "L")
        render(s, f"case-back-{tag}", f"(d) 케이스 안 — 뒷벽을 떼고 본 모습 ({kind})", ["뒤에서 본 모습. 실제 조립에서는 SEN68이 뒷벽에 붙어 함께 떨어짐", STAR], back, (25.5, 43, 25), 58)
    s = Scene()
    case(s, side_open="R"); pcb(s); front(s, False); tft(s); ze07(s, False); back_bo(s, False); sen68(s, False)
    s.label("화면 (TFT)", 47, 30, 1, "L")
    s.label("PCB (앞면 = 화면 쪽)", 51, 48, F + 0.8, "L")
    s.label("ESP32-S3 SuperMini *", 23, 66, 11, "L")
    s.label("SEN68 (뒷벽에 붙음)", 49.8, 30, 35, "R")
    s.label("SCD41 보드 (Adafruit 5190)", 50.6, 72, g.SCD_BZ + 1, "R")
    s.label("뒷벽 (옛 판3, 개구부)", 51, 80, g.WALL_IN + 1.5, "R")
    render(s, "case-side-bo", "(d) 케이스 안 — 오른쪽 옆벽을 떼고 본 모습 (ALT_BO)",
           [f"왼쪽이 화면. 안쪽 깊이 {g.WALL_IN:.1f} (지금 판3 53.25). SHT45·SEN6x 보드와 ZE07은 SEN68 뒤에 가려짐", STAR], (1, 0.12, -0.12), (25.5, 43, 21), 52)
    s = Scene()
    case(s, off=14); pcb(s); front(s, False); tft(s); ze07(s, False); back_bo(s, False); sen68(s, False)
    s.label("공기구멍: SHT45", *g.HOLES[0][:2], g.WALL_IN + 17, "R")
    s.label("공기구멍: ZE07", *g.HOLES[2][:2], g.WALL_IN + 17, "R")
    s.label("공기구멍: SCD41", *g.HOLES[1][:2], g.WALL_IN + 17, "L")
    s.label("공기구멍: SEN68 팬", *sen_xy(42.4, 12.8), g.WALL_IN + 17, "L")
    render(s, "case-wall", "(d) 케이스 — 뒷벽을 닫기 직전 (ALT_BO)", ["뒷벽을 14 뒤로 뺀 상태. 개구부 자리·지름은 어림", STAR], (0.75, 0.45, -1), (25.5, 43, 28), 66)


if __name__ == "__main__":
    main()
