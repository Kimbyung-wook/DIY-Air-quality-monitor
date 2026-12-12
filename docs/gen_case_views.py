# -*- coding: utf-8 -*-
"""케이스 바깥 그림 (DES-HW-01): 정투영 5개 (위·왼쪽 옆면·앞면·오른쪽 옆면·뒷면) + 아이소메트릭 1개, 주요 치수.

실행: python docs/gen_case_views.py → docs/draft/v2/case-views.svg + case-views-preview.png (pillow 있으면)
- 3D 모델·판 모양은 gen_case_isometric.scene() (= gen_fold_case_draft.py 자를 선·부품 자리) 그대로 → 생성기 값이 바뀌면 같이 바뀜
- 정투영은 모든 면을 깊이 순으로 칠함 (화가 알고리즘, 면이 모두 축에 평행해 정확함). 구멍으로 안 부품이 보임 (뒷면 = 판3 센서 창)
- 2026-12-12 PM 요청: "앞/뒤/양 옆 면과 isometric view" 그림 (저장소에 없어 새로 만듦)
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_fold_case_draft as G   # noqa: E402
import gen_case_isometric as I    # noqa: E402

SC = 4.0   # 정투영 배율 (1 mm = 4 px)
ISO = (I.R, I.U, I.D)
# 보는 방향 (D, 멀수록 +), 화면 오른쪽 R, 위 U. 좌표: X 왼→오른, Y 위, Z 앞 → 뒤 (화면 안쪽). 오른쪽 = U × D
VIEWS = {
    "front": ((1, 0, 0), (0, 1, 0), (0, 0, 1)),
    "back": ((-1, 0, 0), (0, 1, 0), (0, 0, -1)),
    "left": ((0, 0, -1), (0, 1, 0), (1, 0, 0)),     # 왼쪽에서 봄: 앞면이 오른쪽
    "right": ((0, 0, 1), (0, 1, 0), (-1, 0, 0)),    # 오른쪽에서 봄: 앞면이 왼쪽
    "top": ((1, 0, 0), (0, 0, 1), (0, -1, 0)),      # 위에서 봄: 앞면이 아래
}


def set_view(v):
    I.R, I.U, I.D = v
    I.S = SC


class Doc(I.Doc):
    """SVG와 같은 그림을 pillow로도 그리려고 그린 것을 함께 기록."""

    def __init__(self):
        super().__init__()
        self.prims = []

    def poly(self, loops, ox, oy, fill, sw=0.8, stroke="#37474f", op=1.0):
        super().poly(loops, ox, oy, fill, sw, stroke, op)
        self.prims.append(("poly", [[(ox + x, oy + y) for x, y in lp] for lp in loops], fill, stroke, sw))

    def text(self, x, y, s, size=15, fill="#222", anchor="start", weight=400):
        super().text(x, y, s, size, fill, anchor, weight)
        self.prims.append(("text", x, y, s, size, fill, anchor))

    def line(self, x1, y1, x2, y2, c="#455a64", sw=1.0, extra=""):
        super().line(x1, y1, x2, y2, c, sw, extra)
        self.prims.append(("line", x1, y1, x2, y2, c, sw))


def draw_ortho(doc, solids, ox, oy):
    faces = [f for so in solids for f in so.faces()]
    for _d, loops, col, _m in sorted(faces, key=lambda f: -f[0]):   # 먼 면부터
        doc.poly(loops, ox, oy, col, 0.6, "#455a64")


def bounds(pts):
    q = [I.proj(p) for p in pts]
    return min(p[0] for p in q), min(p[1] for p in q), max(p[0] for p in q), max(p[1] for p in q)


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    W, H = 2000, 1100
    IW, IH, ID, TW, FH = G.IW, G.IH, G.ID, G.TW, G.FOOT_H
    X0, X1, Y0, Y1, Z0, Z1 = -TW, IW + TW, -TW - FH, IH + TW, -TW, ID
    corners = [(x, y, z) for x in (X0, X1) for y in (Y0, Y1) for z in (Z0, Z1)]
    doc = Doc()
    sol = I.scene()
    gx = G.TFT_GLASS[0] + 2 * G.TFT_WIN_M, G.TFT_GLASS[1] + 2 * G.TFT_WIN_M   # 창 실제 (길이 Y × 폭 X)
    usb_w, usb_h = G.USB_HOLE
    vz = [(a, b) for a, b in G.VENT_ZS]

    def place(view, cx, top):
        """보기 하나: 위 가운데 (cx, top)에 맞춰 그림 → (ox, oy, 화면 범위)."""
        set_view(VIEWS[view])
        bx0, by0, bx1, by1 = bounds(corners)
        ox, oy = cx - (bx0 + bx1) / 2, top - by0
        draw_ortho(doc, sol, ox, oy)
        return ox, oy, (ox + bx0, oy + by0, ox + bx1, oy + by1)

    def notes(cx, b, lines):
        for k, (t, strong) in enumerate(lines):
            doc.text(cx, b[3] + 72 + k * 17, t, 12, "#0d47a1" if strong else "#555", "middle", 700 if strong else 400)

    def title(b, s, sub=""):
        doc.text((b[0] + b[2]) / 2, b[1] - 30, s, 18, "#111", "middle", 700)
        if sub:
            doc.text((b[0] + b[2]) / 2, b[1] - 12, sub, 12, "#666", "middle")

    ROW2 = 520
    # ---------------- 앞면 (가운데)
    fx = 545
    ox, oy, bf = place("front", fx, ROW2)
    title(bf, "앞면", "TFT 유리 앞면 = 앞벽 바깥면 (평평)")
    I.dim(doc, ox, oy, (X0, Y0, Z0), (X1, Y0, Z0), (0, 34), f"폭 {G.OW:g}")
    I.dim(doc, ox, oy, (X1, Y0, Z0), (X1, Y1, Z0), (52, 0), f"높이 {G.OH_T:g}", 0.5)
    I.dim(doc, ox, oy, (X1, Y0, Z0), (X1, -TW, Z0), (22, 0), f"발 {FH:g}", 0.5)
    wx0, wx1 = G.TFT_X0 + (G.TFT_W - gx[1]) / 2, G.TFT_X0 + (G.TFT_W + gx[1]) / 2
    wy0, wy1 = G.LCD_C[1] - gx[0] / 2, G.LCD_C[1] + gx[0] / 2
    notes(fx, bf, [(f"TFT 창 {gx[1]:.1f} × {gx[0]:.1f} (실제)", True),
                   (f"= 화면 유리 {G.TFT_GLASS[1]:g} × {G.TFT_GLASS[0]:g} + {G.TFT_WIN_M:g}/쪽", False),
                   ("네 모서리 칼로 직각", False),
                   (f"발 사이 {G.FOOT_NAME} 따냄 = 바닥 흡기", False)])
    # ---------------- 왼쪽 옆면 (USB-C)
    lx = fx - 360
    ox, oy, bl = place("left", lx, ROW2)
    title(bl, "왼쪽 옆면 (USB-C)", "오른쪽 = 앞")
    I.dim(doc, ox, oy, (X0, Y0, Z1), (X0, Y0, Z0), (0, 34), f"깊이 {G.OD:.1f}")
    uy, uz = G.USB_Y, G.USB_Z
    I.dim(doc, ox, oy, (X0, Y0, Z0), (X0, uy, Z0), (40, 0), f"{uy - Y0:.1f}", 0.35)
    I.dim(doc, ox, oy, (X0, uy + usb_w / 2, Z0), (X0, uy + usb_w / 2, uz), (0, -70), f"{uz - Z0:.1f}")
    notes(lx, bl, [(f"USB-C 구멍 {usb_w:.1f} × {usb_h:.1f} (세로 × 가로)", True),
                   (f"중심: 책상 위 {uy - Y0:.1f} · 앞면에서 {uz - Z0:.1f}", False),
                   ("앵글 플러그", False),
                   ("위 귀 노치 = 판 높이 (뚜껑이 누름)", False)])
    # ---------------- 오른쪽 옆면
    rx = fx + 360
    ox, oy, br = place("right", rx, ROW2)
    title(br, "오른쪽 옆면", "왼쪽 = 앞")
    I.dim(doc, ox, oy, (X1, Y0, Z0), (X1, Y0, Z1), (0, 34), f"깊이 {G.OD:.1f}")
    notes(rx, br, [("구멍 없음 (USB-C 쪽의 거울)", False), ("바닥 혀 구멍 3 · 귀 노치 3", False)])
    # ---------------- 뒷면 (판3 = 장치 뒷면)
    bx = fx + 690
    ox, oy, bb = place("back", bx, ROW2)
    title(bb, "뒷면 (판3 = 장치 뒷면)", "뒷벽 없음, 센서 창으로 안이 보임")
    I.dim(doc, ox, oy, (X1, Y0, Z1), (X0, Y0, Z1), (0, 34), f"폭 {G.OW:g}")
    for w in G.WINDOWS:   # 창 이름 (판3 자리 → 장치 좌표)
        if w[0] == "c":
            cx, cy, nm = w[1], w[2] + w[3] / 2 + 1.5, w[4]
        else:
            cx, cy, nm = (w[1] + w[2]) / 2, w[4] + 1.5, w[5]
        px, py = I.proj((G.CLR_SIDE + cx, G.V_TOP + G.IH - G.PH + cy, Z1))
        doc.text(ox + px, oy + py - 3, nm.replace("SEN68 ", ""), 10, "#b71c1c", "middle", 700)
    notes(bx, bb, [("판3 센서 창", True), (f"SEN68 {G.SEN_WIN_TXT}", False), ("ZE07 · SHT45 · SCD41", False),
                   (f"옆벽·바닥·뚜껑이 판3보다 {G.EXT:g} 뒤로", False)])
    # ---------------- 위 (뚜껑, 앞면 위에)
    ox, oy, bt = place("top", fx, 150)
    title(bt, "위 (뚜껑)", "아래 = 앞")
    vx0, vx1 = G.VENT_X[0], G.VENT_X[-1] + G.VENT_W
    I.dim(doc, ox, oy, (X1, Y1, vz[1][0]), (X1, Y1, vz[1][1]), (34, 0), f"{vz[1][1] - vz[1][0]:.1f}", 0.5)
    I.dim(doc, ox, oy, (X1, Y1, vz[0][0]), (X1, Y1, vz[0][1]), (34, 0), f"{vz[0][1] - vz[0][0]:.1f}", 0.5)
    doc.text(fx + 190, bt[1] + 108, f"통기구 두 줄 × {len(G.VENT_X)}", 13, "#0d47a1", "start", 700)
    doc.text(fx + 190, bt[1] + 126, f"폭 {G.VENT_W:g} · 피치 {G.VENT_PITCH:.1f}", 12, "#555", "start")
    doc.text(fx + 190, bt[1] + 142, "바닥도 같은 통기구 (아래 흡기 → 위 배기)", 12, "#555", "start")
    # ---------------- 아이소메트릭 (오른쪽)
    I.R, I.U, I.D = ISO
    sol2 = I.scene()
    oxi, oyi = I.fit(sol2, (1440, 220, 1880, 1000))
    I.draw(doc, sol2, oxi, oyi)
    I.dim(doc, oxi, oyi, (X0, Y0, Z0), (X1, Y0, Z0), (14, 26), f"폭 {G.OW:g}")
    I.dim(doc, oxi, oyi, (X0, Y0, Z0), (X0, Y0, Z1), (-14, 26), f"깊이 {G.OD:.1f}")
    I.dim(doc, oxi, oyi, (X1, Y0, Z0), (X1, Y1, Z0), (30, 0), f"높이 {G.OH_T:g}", 0.85)
    doc.text(1680, 120, "아이소메트릭 (앞·왼쪽·위에서)", 18, "#111", "middle", 700)
    doc.text(1680, 140, "끼움 부품 빼낸 그림은 case-isometric.svg", 12, "#666", "middle")
    # ---------------- 글
    doc.text(40, 46, f"케이스 바깥 그림 — 바깥 {G.OW:g} × {G.OH_T:g} × {G.OD:.1f} mm (폭 × 높이 × 깊이, 발 {FH:g} 포함)", 24, "#111", "start", 700)
    doc.text(40, 72, f"포맥스 {TW:g}T · 앞벽·옆벽·바닥 접착, 뚜껑 끼움 · 안 {IW:g} × {IH:g} × {ID:.1f} · 정투영 1 mm = {SC:g} px (다섯 그림 같은 배율), 아이소메트릭은 따로 맞춤", 14, "#444")
    doc.text(W - 40, 30, G.VERSION_NOTE, 14, "#c62828", "end", 700)
    doc.text(40, H - 24, "gen_case_views.py ← gen_case_isometric.scene() ← gen_fold_case_draft.py 값 그대로. 안 부품은 단순 상자, 배선 생략. 치수 mm", 12, "#777")

    svg = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
           '<defs><marker id="ar" viewBox="0 0 10 10" refX="5" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">'
           '<path d="M0,1 L10,5 L0,9 z" fill="#1565c0"/></marker></defs>',
           '<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}</style>',
           f'<rect width="{W}" height="{H}" fill="#ffffff"/>',
           f'<line x1="1380" y1="100" x2="1380" y2="{H - 60}" stroke="#cfd8dc" stroke-width="1.5"/>'] + doc.o + ["</svg>"]
    path = G.case_path("case-views.svg")
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(svg))
    print("wrote", path)
    print(preview(doc, W, H, path))


def preview(doc, W, H, svg_path):
    """같은 그림을 pillow로 PNG (없으면 건너뜀). 화살표 머리는 생략."""
    try:
        from PIL import Image, ImageChops, ImageDraw, ImageFont
    except ImportError:
        return "알림: 미리보기 PNG 건너뜀 (pillow 없음)"
    k = 1.0
    im = Image.new("RGB", (int(W * k), int(H * k)), "white")
    d = ImageDraw.Draw(im)
    fonts = {}

    def font(sz):
        if sz not in fonts:
            try:
                fonts[sz] = ImageFont.truetype(G.PREVIEW_FONT, max(6, int(sz * k)))
            except OSError:
                fonts[sz] = ImageFont.load_default()
        return fonts[sz]
    for p in doc.prims:
        if p[0] == "poly":
            _t, loops, fill, stroke, sw = p
            if len(loops) == 1:
                d.polygon([(x * k, y * k) for x, y in loops[0]], fill=fill, outline=stroke)
            else:   # 구멍 있는 면: 테두리 상자 안에서 고리마다 XOR (evenodd)
                pts = [(x * k, y * k) for lp in loops for x, y in lp]
                x0, y0 = int(min(q[0] for q in pts)), int(min(q[1] for q in pts))
                x1, y1 = int(max(q[0] for q in pts)) + 2, int(max(q[1] for q in pts)) + 2
                m = Image.new("1", (x1 - x0, y1 - y0), 0)
                for lp in loops:
                    t = Image.new("1", m.size, 0)
                    ImageDraw.Draw(t).polygon([(x * k - x0, y * k - y0) for x, y in lp], fill=1)
                    m = ImageChops.logical_xor(m, t)
                im.paste(Image.new("RGB", m.size, fill), (x0, y0), m.convert("L"))
                for lp in loops:
                    d.line([(x * k, y * k) for x, y in lp] + [(lp[0][0] * k, lp[0][1] * k)], fill=stroke, width=1)
        elif p[0] == "line":
            _t, x1, y1, x2, y2, c, sw = p
            d.line((x1 * k, y1 * k, x2 * k, y2 * k), fill=c, width=max(1, int(sw * k)))
        else:
            _t, x, y, s, sz, fill, anchor = p
            d.text((x * k, y * k), s, fill=fill, font=font(sz), anchor={"start": "ls", "middle": "ms", "end": "rs"}[anchor])
    out = os.path.splitext(svg_path)[0] + "-preview.png"
    im.save(out)
    return f"wrote {out} ({im.size[0]} × {im.size[1]} px, pillow)"


if __name__ == "__main__":
    main()
