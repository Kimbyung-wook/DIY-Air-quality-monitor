"""부품 3D 모델 (mm). 좌표: x 오른쪽, y 위, z 보는 사람 쪽 (오른손 좌표). 정면도 = +z에서 봄.

z 0 = PCB·몸체의 기준 바닥 (부품마다 SHEETS에 적음). 치수 출처는 sheets.py.
"""
import pathlib

from build123d import (Align, Axis, Box, Compound, Cylinder, Cone, Location, Pos, Rot, fillet, import_step)

HERE = pathlib.Path(__file__).parent
V = HERE / "vendor"
K = pathlib.Path("C:/Program Files/KiCad/10.0/share/kicad/3dmodels")
MIN = (Align.MIN, Align.MIN, Align.MIN)
CC = (Align.CENTER, Align.CENTER, Align.MIN)


def box(x0, y0, z0, x1, y1, z1):
    return Pos(x0, y0, z0) * Box(x1 - x0, y1 - y0, z1 - z0, align=MIN)


def cyl(x, y, z0, z1, d):
    return Pos(x, y, z0) * Cylinder(d / 2, z1 - z0, align=CC)


def pcb(w, h, z0, t, holes, r=0.0):
    b = box(0, 0, z0, w, h, z0 + t)
    if r:
        b = fillet(b.edges().filter_by(Axis.Z), r)
    if holes:
        b = b - [cyl(x, y, z0 - 1, z0 + t + 1, d) for x, y, d in holes]
    return b


def comp(*parts):
    out = []
    for p in parts:
        out += list(p.solids())
    return Compound(children=out)


def sen68():
    # STEP: 면 A가 +Y, 구멍 쪽이 -X → 면 A가 +z, 구멍 쪽이 왼쪽
    return Pos(27.6, 12.8, 0) * (Rot(90, 0, 0) * import_step(V / "SEN6x.step"))


def sht45():
    return import_step(V / "SHT45_5665.step")


def sen6x_board():
    return import_step(V / "SEN6x_6331.step")


def scd41():
    s = Pos(15.6, 6.6, 1.55 + 0.83) * import_step(V / "SCD4x.step")
    holes = [(1.5, 6.6 + (k - 1.5) * 2.54, 1.0) for k in range(4)]
    return comp(pcb(22.2, 13.2, 0, 1.55, holes), s)


def ze07():
    c = 12.77, 11.48
    parts = [box(0, 0, 3.45, 25.4, 22.4, 5.05),
             cyl(*c, 5.05, 21.75, 20.0) - cyl(*c, 20.75, 22, 1.0)]
    parts += [cyl(x, 16.2, 0, 3.45, 2.8) for x in (8.0, 17.4)]
    pins = [(1.3, 11.48 - 2 * k) for k in range(5)] + [(24.1, 1.8 + 2 * k) for k in range(10)]
    for x, y in pins:
        parts += [box(x - .25, y - .25, -2.65, x + .25, y + .25, 3.45), box(x - .25, y - .25, 5.05, x + .25, y + .25, 6.55)]
    return comp(*parts)


def tft():
    y = lambda t: 43 - t                       # 위 긴 변에서 잰 값 → y
    holes = [(x, yy, 3.1) for x in (6.75, 74.25) for yy in (2.75, 40.25)]
    parts = [pcb(77, 43, 2.8, 1.6, holes),
             box(10, 0, 4.4, 70.5, 43, 8.4) - box(18.78, 3.0, 8.3, 67.74, 39.72, 9),
             box(33.7, y(18.1), 0, 61.7, y(0.5), 2.8),
             box(0.73, y(4.85 + 13 * 2.54) - 1.27, 0.26, 3.27, y(4.85) + 1.27, 2.8)]
    for k in range(14):
        yy = y(4.85 + 2.54 * k)
        parts.append(box(1.68, yy - .32, -5.0, 2.32, yy + .32, 0.26))
    return comp(*parts)


def nodemcu():
    x0 = (48.5 - 18 * 2.54) / 2
    holes = [(x0 + 2.54 * k, yy, 1.0) for k in range(19) for yy in (13 - 11.43, 13 + 11.43)]
    mod = Pos(48.0 - 15.74, 13, 1.6) * (Rot(0, 0, -90) * import_step(K / "RF_Module.3dshapes/ESP32-WROOM-32.step"))
    usb = import_step(K / "Connector_USB.3dshapes/USB_C_Receptacle_GCT_USB4105-xx-A_16P_TopMnt_Horizontal.step")
    usb = Pos(-1.5 + 3.68, 13, 1.6) * (Rot(0, 0, -90) * usb)
    btn = []
    for yy in (4.7, 26 - 4.7):
        btn += [box(0.4, yy - 1.5, 1.6, 4.4, yy + 1.5, 3.1), cyl(2.4, yy, 3.1, 3.5, 1.6)]
    return comp(pcb(48.5, 26, 0, 1.6, holes), mod, usb, *btn)


def hw764():
    y = lambda t: 8.3 - t
    parts = [pcb(12.5, 8.3, 0.8, 1.6, []),
             box(5.5, y(7.5), 2.4, 9.0, y(1.0), 4.0), box(9.0, y(6.1), 2.4, 11.2, y(2.6), 2.9)]
    for c in (1.95, 4.25, 6.55):
        parts.append(box(3.3, y(c) - .35, 2.4, 5.5, y(c) + .35, 2.9))
    for a, b, c, d in ((5.1, 7.4, 1.0, 2.0), (5.0, 7.9, 2.9, 4.2), (5.0, 7.9, 5.0, 6.3), (5.1, 7.2, 7.1, 8.1),
                       (10.4, 11.5, 2.5, 4.3), (10.5, 11.8, 5.6, 7.6)):
        parts.append(box(a, y(d), 0, b, y(c), 0.8))
    parts.append(box(0.23, 0.34, -1.74, 2.77, 7.96, 0.8))                 # 앵글 핀헤더 플라스틱
    for k in (-1, 0, 1):
        yy = 4.15 + 2.54 * k
        parts += [box(1.18, yy - .32, 0.8, 1.82, yy + .32, 3.4),
                  box(1.18, yy - .32, -3.0, 1.82, yy + .32, -1.74), box(-6.5, yy - .32, -3.0, 1.18, yy + .32, -2.36)]
    return comp(*parts)


def cap(d, h, pitch):
    r = d / 2
    b = cyl(r, r, 0, h, d)
    b = fillet(b.edges().filter_by(lambda e: abs(e.center().Z) < 1e-6 or abs(e.center().Z - h) < 1e-6), 0.5)
    return comp(b, *[cyl(r + s * pitch / 2, r, -5, 0, 0.6) for s in (-1, 1)])


def cap470():
    return cap(8.2, 12.3, 3.5)


def cap1000():
    return cap(10.3, 17.5, 5.0)


def breadboard():
    b = box(0, 0, 0, 20, 15, 12)
    holes = [box(10 + 2.54 * i - .5, 7.5 + 2.54 * j - .5, 4, 10 + 2.54 * i + .5, 7.5 + 2.54 * j + .5, 13)
             for i in range(-2, 3) for j in range(-2, 3)]
    return b - holes


def pen():
    # 길이 방향 = x (촉이 왼쪽)
    r = Rot(0, 90, 0)
    y = 3.1
    tip = Pos(0, y, 0) * (r * Cone(0.7, 1.75, 6.0, align=CC))
    body = Pos(6.0, y, 0) * (r * Cylinder(1.75, 66.4, align=CC))
    head = box(72.4, 0, -1.75, 75.5, 6.2, 1.75)
    bump = Pos(68, y - 1.75, 0) * Box(1.0, 0.5, 1.0)
    return comp((tip + body + bump) - box(63, y - 0.7, -3, 71, y + 0.7, 3), head)


def plugs():
    """꽂은 상태에서 커넥터 밖으로 나오는 부분: STEMMA QT, GH 6핀, 듀폰 1핀, USB-C 앵글 플러그."""
    out = [box(0, 0, 0, 6.4, 1.7, 2.9), box(16, 0, 0, 27, 3.0, 4.0), box(37, 0, 0, 39.54, 14.0, 2.54)]
    return comp(*out)


PARTS = dict(sen68=sen68, scd41=scd41, sht45=sht45, sen6x_board=sen6x_board, ze07=ze07, tft=tft, nodemcu=nodemcu,
             hw764=hw764, cap470=cap470, cap1000=cap1000, breadboard=breadboard, pen=pen, plugs=plugs)

if __name__ == "__main__":
    for n, f in PARTS.items():
        b = f().bounding_box()
        print(f"{n:12s}", [round(v, 2) for v in b.min], [round(v, 2) for v in b.max], "크기", [round(v, 2) for v in b.size])
