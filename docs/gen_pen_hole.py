# -*- coding: utf-8 -*-
"""터치펜 구멍 (2026-12-26, 왼쪽 구멍 추가 2026-12-27): 이미 만든 뚜껑에 대고 뚫는 1:1 본과 설명 그림.

  → docs/draft/v3/pen-hole-template-1to1.svg · .pdf (A4, 100%로 인쇄)
  → docs/draft/v3/pen-slot.svg (틈 단면 · 옆 단면 · 뚜껑 구멍 자리)
실행: python docs/gen_pen_hole.py. 값은 gen_fold_case_draft.py의 PEN_*. PDF는 Chrome이 있을 때만 새로 만듦.
실물 확인 전 (도면 계산)."""
import os
import subprocess
import tempfile

import gen_fold_case_draft as G

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "draft", "v3")
RED, GRN, WALL = "#c62828", "#2e7d32", "#d5dde2"
CX, CZ = G.PEN_XZ
LX, LZ = G.PEN_XZ_L                 # 왼쪽 (거울 자리)
R, RH = G.PEN_D / 2, G.PEN_HOLE / 2
SIDE, FRONT = G.IW + G.TW - CX, CZ + G.TW      # 구멍 중심 → 오른쪽·앞 바깥 변


class Page:
    def __init__(self):
        self.p = []

    def text(self, x, y, s, size=4, c="#000", a="start", b=400):
        self.p.append(f'<text x="{x:.2f}" y="{y:.2f}" font-size="{size}" fill="{c}" text-anchor="{a}" font-weight="{b}">{s}</text>')

    def rect(self, x, y, w, h, f, s="#455a64", sw=1.0, extra=""):
        self.p.append(f'<rect x="{x:.2f}" y="{y:.2f}" width="{w:.2f}" height="{h:.2f}" fill="{f}" stroke="{s}" stroke-width="{sw}" {extra}/>')

    def circle(self, x, y, r, f, s, sw=1.0, extra=""):
        self.p.append(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="{r:.2f}" fill="{f}" stroke="{s}" stroke-width="{sw}" {extra}/>')

    def path(self, d, f="none", s="#455a64", sw=1.0, extra=""):
        self.p.append(f'<path d="{d}" fill="{f}" stroke="{s}" stroke-width="{sw}" {extra}/>')

    def dim_h(self, x1, x2, y, t):
        self.path(f"M{x1:.1f},{y:.1f} H{x2:.1f} M{x1:.1f},{y - 5:.1f} v10 M{x2:.1f},{y - 5:.1f} v10", s="#1a4b8c", sw=1.3)
        self.text((x1 + x2) / 2, y - 7, t, 14, "#1a4b8c", "middle", 700)

    def dim_v(self, x, y1, y2, t):
        self.path(f"M{x:.1f},{y1:.1f} V{y2:.1f} M{x - 5:.1f},{y1:.1f} h10 M{x - 5:.1f},{y2:.1f} h10", s="#1a4b8c", sw=1.3)
        self.text(x + 9, (y1 + y2) / 2 + 5, t, 14, "#1a4b8c", b=700)

    def lid(self, X, Z, f, sw, hole_f="#fff"):
        """뚜껑 바깥선 + 통기구 + 슬롯 (실제 자리). X, Z = 좌표 → 종이."""
        self.path("M" + " L".join(f"{X(a):.3f},{Z(b):.3f}" for a, b in G.lid_outline()) + " Z", f, "#222", sw)
        k = X(1) - X(0)
        for z0, z1 in G.VENT_ZS:
            for v in G.VENT_X:
                self.rect(X(v - G.VENT_W / 2), Z(z1), G.VENT_W * k, (z1 - z0) * k, hole_f, "#999", sw * 0.7)
        for _n, z0, z1 in G.LID_SLOTS:
            self.rect(X(G.TOP_TX[0]), Z(z1), G.TONGUE_L * k, (z1 - z0) * k, hole_f, "#999", sw * 0.7)

    def svg(self, w, h, unit=""):
        return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}{unit}" height="{h}{unit}" viewBox="0 0 {w} {h}" font-family="Malgun Gothic, sans-serif">'
                f'<rect width="{w}" height="{h}" fill="#fff"/>' + "\n".join(self.p) + "</svg>\n")


def template():
    p = Page()
    ox, oy = 70.0, 130.0            # 뚜껑 왼쪽 앞 모서리
    X, Z = (lambda x: ox + x + G.TW), (lambda z: oy - z - G.TW)
    p.text(20, 20, "터치펜 구멍 본 (뚜껑, 1:1, 구멍 두 개)", 7, b=700)
    p.text(20, 28, "인쇄: \"실제 크기\" 또는 100% (\"페이지에 맞춤\" 끄기). 아래 자가 정확히 50 mm인지 먼저 잴 것.")
    p.path("M20,40 h50 M20,37 v6 M70,37 v6 M30,38.5 v3 M40,38.5 v3 M50,38.5 v3 M60,38.5 v3", s="#000", sw=0.2)
    p.text(73, 41.5, "50 mm")
    p.lid(X, Z, "none", 0.2, "none")
    for x, z in (p_ for _s, p_ in G.PEN_SPOTS):
        p.circle(X(x), Z(z), RH, "none", RED, 0.2)
        p.path(f"M{X(x) - 4:.2f},{Z(z):.2f} h8 M{X(x):.2f},{Z(z) - 4:.2f} v8", s=RED, sw=0.12)
    p.text(98.5, 63, "뒤 (긴 홈 하나가 있는 쪽)", a="middle")
    p.text(98.5, 138, "앞 (화면 쪽, 노치 3개)", a="middle", b=700)
    p.text(131, 123, f"구멍 Ø{G.PEN_HOLE:g}", 4, RED, b=700)
    p.text(131, 128.5, f"중심: 오른쪽 변에서 {SIDE:g}, 앞 변에서 {FRONT:g}", 3.6, RED)
    p.text(66, 123, f"구멍 Ø{G.PEN_HOLE:g}", 4, RED, "end", 700)
    p.text(66, 128.5, f"왼쪽 변에서 {LX + G.TW:g}, 앞 변에서 {LZ + G.TW:g}", 3.6, RED, "end")
    nb = "\u00a0" * 3
    for i, s in enumerate([
            "1. USB를 빼고 뚜껑을 뺀다. 화면 양옆 틈에 펜을 하나씩 세워 끝까지 넣어 본다.",
            nb + "안 들어가는 쪽은 뚫지 않는다 (화면이 그쪽으로 0.5 넘게 치우침).",
            nb + "테이프·선이 틈으로 나와 있으면 그것부터 정리하고 다시 넣어 본다.",
            "2. 바깥선을 따라 오려 뚜껑 윗면에 붙인다. 앞 (노치 3개)과 앞쪽 두 모서리를 맞춘다.",
            "3. 들어간 쪽만 빨간 십자 가운데에 송곳 자국 → 드릴 Ø2 → Ø3.5 (밑에 나무를 받치고 천천히).",
            f"4. 펜을 대 보며 둥근 줄이나 사포로 조금씩 넓혀 부드럽게 지나면 멈춘다 (약 Ø{G.PEN_HOLE:g}).",
            nb + f"Ø{G.PEN_D + G.PEN_BUMP[1]:g}보다 넓으면 작은 돌기가 안 걸린다. 그래도 머리가 받쳐 안으로는 안 빠진다.",
            "5. 가루를 털고 뚜껑을 덮은 뒤 펜을 꽂는다. 뚜껑을 열 때는 펜을 먼저 뺀다."]):
        p.text(20, 152 + i * 7, s, 3.7)
    p.text(20, 213, f"펜 둥근 Ø{G.PEN_D:g} × {G.PEN_L:g} (사용자 실측). 도면 계산값 (2026-12-27), 실물 확인 전. 뚜껑 바깥 모양은 v2 = v3.", 3.4, "#555")
    return p.svg(210, 296, "mm")


def figure():
    p = Page()
    p.text(30, 42, f"터치펜 자리: 둥근 Ø{G.PEN_D:g}, 화면 양옆 (2026-12-27, 도면 계산, 실물 확인 전)", 26, b=700)
    p.text(30, 68, f"화면 양옆 틈에 위에서 꽂음. 실측: 굵기 {G.PEN_D:g} · 길이 {G.PEN_L:g} · 돌기 {G.PEN_BUMP[0]:g}. 사진 ±0.3: 머리 폭 {G.PEN_HEAD[0]:g} · 머리 밑면 {G.PEN_HEAD[1]:g} · 돌기 높이 {G.PEN_BUMP[1]:g}", 15)
    # A. 위에서 본 틈
    k = 36.0
    X, Z = (lambda x: 40 + (x - 43) * k), (lambda z: 600 - (z + 3.6) * k)
    xr = G.TFT_R[1]
    p.text(40, 108, "A. 위에서 본 오른쪽 틈 (아래 = 앞)", 18, b=700)
    def box(x0, x1, z0, z1, f, t=""):
        p.rect(X(x0), Z(z1), (x1 - x0) * k, (z1 - z0) * k, f)
        if t:
            p.text(X((x0 + x1) / 2), Z((z0 + z1) / 2) + 5, t, 15, a="middle")
    box(xr + G.TFT_WIN_M, G.IW + G.TW, -G.TW, 0, WALL, "앞벽")
    box(G.IW, G.IW + G.TW, 0, G.Z_PLATE_B, WALL, "옆벽")
    box(43, xr, G.Z_LCD_F, G.Z_TFT_PCB, "#b3d4e8", "화면 유리")
    box(43, xr, G.Z_TFT_PCB, G.Z_TFT_BACK, "#8bc49a", "화면 PCB")
    box(43, G.SD_ZONE[1], G.Z_TFT_BACK, G.Z_PLATE_F, "#c9c9c9", "SD 슬롯")
    box(43, G.IW, G.Z_PLATE_F, G.Z_PLATE_B, "#d9c8ec", "지지판")
    p.circle(X(CX), Z(CZ), R * k, "#ffcdd2", RED, 3)
    p.circle(X(CX), Z(CZ), RH * k, "none", RED, 1.2, 'stroke-dasharray="5 4"')
    p.text(X(CX), Z(CZ) + 6, f"펜 Ø{G.PEN_D:g}", 17, RED, "middle", 700)
    p.dim_h(X(xr), X(G.IW), Z(-3.4) + 16, f"{G.IW - xr:.1f}")
    p.dim_v(X(G.IW + G.TW) + 14, Z(G.Z_PLATE_F), Z(0), f"{G.Z_PLATE_F:.1f}")
    p.text(40, 650, f"남는 틈: 좌우 {CX - R - xr:.2f}씩 · 앞 {CZ - R:.2f} · 뒤 {G.Z_PLATE_F - CZ - R:.2f} (점선 = 뚜껑 구멍). 왼쪽은 거울, SD 슬롯 없음", 15, "#444")
    p.text(40, 672, f"화면이 한쪽으로 {G.IW - xr - G.PEN_D:.1f} 넘게 치우쳐 붙었으면 그쪽엔 안 들어감 → 뚫기 전에 펜을 넣어 볼 것", 15, RED)
    # B. 옆 단면
    k2 = 4.9
    U, V = (lambda z: 640 + (z + 3) * k2), (lambda y: 610 - (y + 3) * k2)
    top, IH, TW = G.IH + G.TW, G.IH, G.TW
    p.text(560, 108, "B. 옆 단면 (왼쪽 = 앞)", 18, b=700)
    def sec(z0, z1, y0, y1, f):
        p.rect(U(z0), V(y1), (z1 - z0) * k2, (y1 - y0) * k2, f)
    sec(-TW, 0, -TW, IH, WALL); sec(0, 20, -TW, 0, WALL)
    sec(-TW, CZ - RH, IH, top, WALL); sec(CZ + RH, 20, IH, top, WALL)
    sec(G.Z_TFT_PCB, G.Z_TFT_BACK, G.TFT_R[2], G.TFT_R[3], "#8bc49a"); sec(G.Z_PLATE_F, G.Z_PLATE_B, 0, IH, "#d9c8ec")
    tip = top - G.PEN_HEAD[1]
    hw = G.PEN_HEAD[0] / 2
    pts = [(CZ - .8, tip), (CZ + .8, tip), (CZ + R, tip + 6), (CZ + R, top), (CZ + hw, top), (CZ + hw, top + 1.2), (CZ - hw, tip + G.PEN_L), (CZ - hw, tip + G.PEN_L - 1), (CZ - R, tip + G.PEN_L - 1.4), (CZ - R, tip + 6)]
    p.path("M" + " L".join(f"{U(z):.1f},{V(y):.1f}" for z, y in pts) + " Z", "#ffcdd2", RED, 2)
    p.circle(U(CZ - R), V(tip + G.PEN_BUMP[0]), 3, RED, RED)
    p.text(U(9), V(top + 2), f"머리가 뚜껑에 걸려 멈춤, 약 {G.PEN_L - G.PEN_HEAD[1]:.0f} 나옴", 14, RED)
    p.text(U(-5), V(tip + G.PEN_BUMP[0]) + 5, "돌기", 14, RED, "end")
    p.text(U(10), V(50), "지지판", 14); p.text(U(10), V(30), "화면 PCB는", 14, "#444"); p.text(U(10), V(26), "펜 옆", 14, "#444")
    p.path(f"M{U(3):.1f},{V(tip):.1f} H{U(33):.1f}", s="#1a4b8c", sw=.8, extra='stroke-dasharray="3 3"')
    p.dim_v(U(31), V(IH), V(tip), f"{IH - tip:.1f}")
    p.dim_v(U(31), V(tip), V(0), f"{tip:.1f} (바닥에 안 닿음)")
    # C. 뚜껑
    k3 = 6.6
    A, B = (lambda x: 1010 + (x + 3) * k3), (lambda z: 560 - (z + 3) * k3)
    p.text(1010, 108, "C. 뚜껑 구멍 (위에서, 아래 = 앞)", 18, b=700)
    p.lid(A, B, WALL, 1.3)
    for x, z in (p_ for _s, p_ in G.PEN_SPOTS):
        p.circle(A(x), B(z), RH * k3, "#fff", RED, 2.5)
    p.dim_h(A(-G.TW), A(LX), B(-TW) + 30, f"{LX + G.TW:g}")
    p.dim_h(A(CX), A(G.IW + TW), B(-TW) + 30, f"{SIDE:g}")
    p.dim_v(A(G.IW + TW) + 14, B(CZ), B(-TW), f"{FRONT:g}")
    p.text(1010, 622, f"구멍 완성 Ø{G.PEN_HOLE:g} (CNC 자를 선 Ø{G.PEN_CUT:g}) 두 개, 옆 변에서 {SIDE:g} · 앞 변에서 {FRONT:g}", 15, RED, b=700)
    p.text(1010, 644, f"남는 살: 옆 {SIDE - RH:.1f} · 앞 {FRONT - RH:.1f}", 14, "#444")
    return p.svg(1560, 700)


def main():
    svg = template()
    for name, s in (("pen-hole-template-1to1.svg", svg), ("pen-slot.svg", figure())):
        with open(os.path.join(OUT, name), "w", encoding="utf-8", newline="\n") as fh:
            fh.write(s)
        print("wrote", name)
    ch = next((c for c in (r"C:\Program Files\Google\Chrome\Application\chrome.exe", r"C:\Program Files (x86)\Google\Chrome\Application\chrome.exe") if os.path.exists(c)), None)
    if not ch:
        print("Chrome 없음: PDF는 그대로")
        return
    with tempfile.TemporaryDirectory() as d:
        h = os.path.join(d, "t.html")
        with open(h, "w", encoding="utf-8") as fh:
            fh.write(f'<html><head><meta charset="utf-8"><style>@page{{size:210mm 297mm;margin:0}}body{{margin:0}}svg{{display:block}}</style></head><body>{svg}</body></html>')
        subprocess.run([ch, "--headless=new", "--disable-gpu", "--no-pdf-header-footer", f"--print-to-pdf={os.path.join(OUT, 'pen-hole-template-1to1.pdf')}", "file:///" + h.replace("\\", "/")], check=True, capture_output=True)
    print("wrote pen-hole-template-1to1.pdf")


if __name__ == "__main__":
    main()
