# -*- coding: utf-8 -*-
"""케이스 제작 그림 (DES-HW-01): 바깥 6면 (정면·평면·왼쪽 옆면·오른쪽 옆면·뒷면) + 아이소메트릭, 뚜껑 뗀 평면·아이소메트릭.

실행: python docs/gen_case_views.py → docs/draft/v2/case-views.svg + case-views-preview.png (pillow 있으면). 설명 docs/case-views.md
- 3D 모델은 gen_case_isometric.scene() (= gen_fold_case_draft.py 판 모양·구멍·도그본·부품 자리) + 이 파일에서 더하는 것:
  경첩 tesa 테이프 (경첩마다 위·아래), TFT ↔ 앞벽 양면 테이프 (PCB 양 끝 띠), SCD41 받침 (3T × 4)
- 케이스 판 (앞벽·옆벽·바닥·뚜껑)은 반투명 (채움 FILL_OP, 윤곽 진하게) → 안 판 묶음·부품·TFT·받침판이 비쳐 보임 (2026-12-12 사용자)
- 판 선은 DXF 자를 선 그대로. 실제 가공 모양과의 차는 한쪽 0.2 이하 (가공 보정 규칙, 이 배율에서 1 px 미만) → 치수 글은 실제 크기
- 정투영은 모든 면이 축에 평행 → 깊이 순으로 칠하면 정확 (화가 알고리즘)
- 2026-12-12 PM·사용자 요청 ("3면도와 양 옆, iso view", "윗 판을 제거한 상태로 조립된 모습", "벽면은 약간 투명하게")
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_fold_case_draft as G   # noqa: E402
import gen_case_isometric as I    # noqa: E402

SC = 4.0          # 정투영 배율 (1 mm = 4 px)
SC_IN = 6.0       # 뚜껑 뗀 평면 배율
FILL_OP = 0.35    # 케이스 판 채움 불투명도
WALLS = ("앞벽", "옆벽 왼 (USB)", "옆벽 오른", "바닥", "뚜껑")
WALL_STROKE = "#263238"
ISO = (I.R, I.U, I.D)
# (R 화면 오른쪽, U 화면 위, D 보는 방향 = 멀수록 +). 좌표: X 왼→오른, Y 위, Z 앞 → 뒤. 오른쪽 = U × D
VIEWS = {
    "front": ((1, 0, 0), (0, 1, 0), (0, 0, 1)),
    "back": ((-1, 0, 0), (0, 1, 0), (0, 0, -1)),
    "left": ((0, 0, -1), (0, 1, 0), (1, 0, 0)),     # 왼쪽에서 봄: 앞면이 오른쪽
    "right": ((0, 0, 1), (0, 1, 0), (-1, 0, 0)),    # 오른쪽에서 봄: 앞면이 왼쪽
    "top": ((1, 0, 0), (0, 0, 1), (0, -1, 0)),      # 위에서 봄: 앞면이 아래
}


def set_view(v, s=SC):
    I.R, I.U, I.D = v
    I.S = s


def scene(lid=True):
    """케이스 + 안 부품 + 테이프·받침. lid = False: 뚜껑 뺌."""
    out = []
    C, IW = G.CLR_SIDE, G.IW
    for so in I.scene():
        if so.name == "뚜껑" and not lid:
            continue
        if so.name.startswith("TFT") and so.group == "box":   # TFT는 케이스 판과 따로 (진하게)
            so.group = "tftfix"
        if so.name == "SCD41":   # 판2 + 테이프 + 받침 + 테이프 위에 (받침과 겹치지 않게)
            z0 = G.Z_P2B + 2 * G.TAPE_T + G.RISER_H
            so.t -= z0 - G.Z_P2B
            so.O = (so.O[0], so.O[1], z0)
        out.append(so)
    box = I.box
    tape, tt = "#8e24aa", G.HINGE_TAPE_T
    # 경첩 1: 판1 오른 가장자리, 판1 앞면 → 옆면 → 판2 뒷면 (부품면, 판1·판2는 등을 맞댐)
    x1 = IW - C
    for y0, y1 in G.TAPES1:
        out += [box("경첩 1 테이프", x1 - 3, x1, y0, y1, G.Z_P1 - tt, G.Z_P1, tape, "tape"),
                box("경첩 1 테이프", x1, x1 + tt, y0, y1, G.Z_P1 - tt, G.Z_P2B + tt, tape, "tape"),
                box("경첩 1 테이프", x1 - 3, x1, y0, y1, G.Z_P2B, G.Z_P2B + tt, tape, "tape")]
    # 경첩 2: 판2·판3 왼 가장자리 (옆면 0.5 들인 자리), 판2 뒷면 → 판3 앞면 (사이 칸을 건넘)
    x2 = C + G.EDGE_REC
    for y0, y1 in G.TAPES2:
        out += [box("경첩 2 테이프", x2, x2 + 3, y0, y1, G.Z_P2B, G.Z_P2B + tt, tape, "tape"),
                box("경첩 2 테이프", x2 - tt, x2, y0, y1, G.Z_P2B, G.Z_P3, tape, "tape"),
                box("경첩 2 테이프", x2, x2 + 3, y0, y1, G.Z_P3 - tt, G.Z_P3, tape, "tape")]
    # TFT ↔ 앞벽 양면 테이프: 유리 밖 PCB 양 끝 띠 (Z 0 ~ PCB 앞면)
    xa, xb = G.TFT_X0 + 1, G.TFT_X0 + G.TFT_W - 1
    for y0, y1 in ((G.TFT_Y0 + 0.5, G.LCD_R[2] - 0.5), (G.LCD_R[3] + 0.5, G.LCD_R[3] + 5.5)):
        out.append(box("TFT 테이프", xa, xb, y0, y1, 0.0, G.Z_TFT_PCB, "#fbc02d", "tftfix"))
    # SCD41 받침 (판2 뒷면 + 테이프)
    rx0, rx1, ry0, ry1 = G.RISER_R
    out.append(box("SCD41 받침", rx0, rx1, ry0, ry1, G.Z_P2B + G.TAPE_T, G.Z_P2B + G.TAPE_T + G.RISER_H, "#e0e0e0", "P2"))
    return out


class Doc(I.Doc):
    """SVG와 같은 그림을 pillow로도 그리려고 그린 것을 함께 기록."""

    def __init__(self):
        super().__init__()
        self.prims = []

    def poly(self, loops, ox, oy, fill, sw=0.8, stroke="#37474f", op=1.0):
        d = " ".join("M" + " L".join(f"{ox + x:.1f},{oy + y:.1f}" for x, y in lp) + " Z" for lp in loops)
        self.o.append(f'<path d="{d}" fill="{fill}" fill-opacity="{op:g}" fill-rule="evenodd" stroke="{stroke}" stroke-width="{sw}" stroke-linejoin="round"/>')
        self.prims.append(("poly", [[(ox + x, oy + y) for x, y in lp] for lp in loops], fill, stroke, sw, op))

    def text(self, x, y, s, size=15, fill="#222", anchor="start", weight=400):
        super().text(x, y, s, size, fill, anchor, weight)
        self.prims.append(("text", x, y, s, size, fill, anchor))

    def line(self, x1, y1, x2, y2, c="#455a64", sw=1.0, extra=""):
        super().line(x1, y1, x2, y2, c, sw, extra)
        self.prims.append(("line", x1, y1, x2, y2, c, sw))

    def circle(self, x, y, r, fill):
        self.o.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r}" fill="{fill}"/>')
        self.prims.append(("circle", x, y, r, fill))


def draw_faces(doc, solids, ox, oy, order):
    """order(face, solid) → 정렬 키 (작을수록 먼저). 케이스 판은 반투명 + 진한 윤곽."""
    items = [(order(f, so), k, f, so) for k, so in enumerate(solids) for f in so.faces()]
    for _k, _i, (_d, loops, col, _m), so in sorted(items, key=lambda t: (t[0], t[1])):
        if so.name in WALLS:
            doc.poly(loops, ox, oy, col, 0.9, WALL_STROKE, FILL_OP)
        else:
            doc.poly(loops, ox, oy, col, 0.5, "#37474f")


def draw_ortho(doc, solids, ox, oy):
    draw_faces(doc, solids, ox, oy, lambda f, so: -f[0])   # 먼 면부터


def draw_iso(doc, solids, ox, oy):
    def key(f, so):
        lay = I.layer(so, False)
        if so.name in WALLS:
            lay = -1 if so.name in I.FAR_WALLS else 9
        return (lay, -f[0])
    draw_faces(doc, solids, ox, oy, key)


def bounds(pts):
    q = [I.proj(p) for p in pts]
    return min(p[0] for p in q), min(p[1] for p in q), max(p[0] for p in q), max(p[1] for p in q)


def label_list(doc, ox, oy, items, x_text, y0, gap, side="R", size=12):
    """이름표: items = [(3D 점, 글)] → 점 (화면 y 순) 에서 x_text 열로 선."""
    rows = sorted(((I.proj(p), t) for p, t in items), key=lambda r: r[0][1])
    for k, ((px, py), t) in enumerate(rows):
        ty = y0 + k * gap
        ax, ay = ox + px, oy + py
        doc.circle(ax, ay, 2.5, "#d84315")
        ex = x_text + (-10 if side == "R" else 10)
        doc.line(ax, ay, ex, ty - 4, "#d84315", 0.9)
        doc.line(ex, ty - 4, x_text, ty - 4, "#d84315", 0.9)
        doc.text(x_text + (4 if side == "R" else -4), ty, t, size, "#bf360c", "start" if side == "R" else "end", 700)


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    W, H = 2000, 2050
    IW, IH, ID, TW, FH, C = G.IW, G.IH, G.ID, G.TW, G.FOOT_H, G.CLR_SIDE
    X0, X1, Y0, Y1, Z0, Z1 = -TW, IW + TW, -TW - FH, IH + TW, -TW, ID
    corners = [(x, y, z) for x in (X0, X1) for y in (Y0, Y1) for z in (Z0, Z1)]
    doc = Doc()
    sol = scene()
    gx = G.TFT_GLASS[0] + 2 * G.TFT_WIN_M, G.TFT_GLASS[1] + 2 * G.TFT_WIN_M   # 창 실제 (길이 Y × 폭 X)
    usb_w, usb_h = G.USB_HOLE
    usb_real = (usb_w + G.POCKET_GROW, usb_h + G.POCKET_GROW)
    vz = list(G.VENT_ZS)

    def place(view, cx, top, solids, s=SC):
        set_view(VIEWS[view], s)
        bx0, by0, bx1, by1 = bounds(corners)
        ox, oy = cx - (bx0 + bx1) / 2, top - by0
        draw_ortho(doc, solids, ox, oy)
        return ox, oy, (ox + bx0, oy + by0, ox + bx1, oy + by1)

    def title(b, s, sub=""):
        doc.text((b[0] + b[2]) / 2, b[1] - 30, s, 18, "#111", "middle", 700)
        if sub:
            doc.text((b[0] + b[2]) / 2, b[1] - 12, sub, 12, "#666", "middle")

    def notes(cx, b, lines):
        for k, (t, strong) in enumerate(lines):
            doc.text(cx, b[3] + 72 + k * 17, t, 12, "#0d47a1" if strong else "#555", "middle", 700 if strong else 400)

    def section(y, s, sub):
        doc.line(40, y - 34, W - 40, y - 34, "#cfd8dc", 1.5)
        doc.text(40, y, s, 22, "#111", "start", 700)
        doc.text(40, y + 22, sub, 13, "#555")

    # ================= ① 바깥 (반투명 벽)
    section(120, "① 바깥 6면 + 아이소메트릭 (뚜껑 덮음, 케이스 판 반투명 → 안 배치가 비쳐 보임)",
            f"정투영 다섯 그림 같은 배율 1 mm = {SC:g} px · 3면도 = 정면 · 평면 (정면 위) · 오른쪽 옆면 (정면 오른쪽), 그 밖 왼쪽 옆면 · 뒷면")
    ROW2 = 640
    fx = 545
    ox, oy, bf = place("front", fx, ROW2, sol)
    title(bf, "정면", "TFT 유리 앞면 = 앞벽 바깥면 (평평)")
    I.dim(doc, ox, oy, (X0, Y0, Z0), (X1, Y0, Z0), (0, 34), f"폭 {G.OW:g}")
    I.dim(doc, ox, oy, (X1, Y0, Z0), (X1, Y1, Z0), (52, 0), f"높이 {G.OH_T:g}", 0.5)
    I.dim(doc, ox, oy, (X1, Y0, Z0), (X1, -TW, Z0), (22, 0), f"발 {FH:g}", 0.5)
    notes(fx, bf, [(f"TFT 창 {gx[1]:.1f} × {gx[0]:.1f} (실제)", True),
                   (f"= 화면 유리 {G.TFT_GLASS[1]:g} × {G.TFT_GLASS[0]:g} + {G.TFT_WIN_M:g}/쪽", False),
                   ("네 모서리 칼로 직각", False),
                   (f"발 사이 {G.FOOT_NAME} 따냄 = 바닥 흡기", False)])
    lx = fx - 360
    ox, oy, bl = place("left", lx, ROW2, sol)
    title(bl, "왼쪽 옆면 (USB-C)", "오른쪽 = 앞")
    I.dim(doc, ox, oy, (X0, Y0, Z1), (X0, Y0, Z0), (0, 34), f"깊이 {G.OD:.1f}")
    uy, uz = G.USB_Y, G.USB_Z
    I.dim(doc, ox, oy, (X0, Y0, Z0), (X0, uy, Z0), (40, 0), f"{uy - Y0:.1f}", 0.35)
    I.dim(doc, ox, oy, (X0, uy + usb_w / 2, Z0), (X0, uy + usb_w / 2, uz), (0, -70), f"{uz - Z0:.1f}")
    notes(lx, bl, [(f"USB-C 구멍 실제 {usb_real[0]:.1f} × {usb_real[1]:.1f}", True),
                   (f"(자를 선 {usb_w:.1f} × {usb_h:.1f}, 세로 × 가로)", False),
                   (f"중심: 책상 위 {uy - Y0:.1f} · 앞면에서 {uz - Z0:.1f}", False),
                   ("위 귀 노치 = 판 높이 (뚜껑이 누름)", False)])
    rx = fx + 360
    ox, oy, br = place("right", rx, ROW2, sol)
    title(br, "오른쪽 옆면", "왼쪽 = 앞")
    I.dim(doc, ox, oy, (X1, Y0, Z0), (X1, Y0, Z1), (0, 34), f"깊이 {G.OD:.1f}")
    notes(rx, br, [("구멍 없음 (USB-C 쪽의 거울)", False), ("바닥 혀 구멍 3 · 귀 노치 3", False)])
    bx = fx + 690
    ox, oy, bb = place("back", bx, ROW2, sol)
    title(bb, "뒷면 (판3 = 장치 뒷면)", "뒷벽 없음, 센서 창")
    I.dim(doc, ox, oy, (X1, Y0, Z1), (X0, Y0, Z1), (0, 34), f"폭 {G.OW:g}")
    for w in G.WINDOWS:
        if w[0] == "c":
            cx, cy, nm = w[1], w[2] + w[3] / 2 + 1.5, w[4]
        else:
            cx, cy, nm = (w[1] + w[2]) / 2, w[4] + 1.5, w[5]
        px, py = I.proj((C + cx, G.V_TOP + G.IH - G.PH + cy, Z1))
        doc.text(ox + px, oy + py - 3, nm.replace("SEN68 ", ""), 10, "#b71c1c", "middle", 700)
    notes(bx, bb, [("판3 센서 창", True), (f"SEN68 {G.SEN_WIN_TXT}", False), ("ZE07 · SHT45 · SCD41", False),
                   (f"옆벽·바닥·뚜껑이 판3보다 {G.EXT:g} 뒤로", False)])
    ox, oy, bt = place("top", fx, 230, sol)
    title(bt, "평면 (뚜껑 위)", "아래 = 앞")
    I.dim(doc, ox, oy, (X1, Y1, vz[1][0]), (X1, Y1, vz[1][1]), (34, 0), f"{vz[1][1] - vz[1][0]:.1f}", 0.5)
    I.dim(doc, ox, oy, (X1, Y1, vz[0][0]), (X1, Y1, vz[0][1]), (34, 0), f"{vz[0][1] - vz[0][0]:.1f}", 0.5)
    doc.text(fx + 190, bt[1] + 108, f"통기구 두 줄 × {len(G.VENT_X)}", 13, "#0d47a1", "start", 700)
    doc.text(fx + 190, bt[1] + 126, f"폭 {G.VENT_W:g} · 피치 {G.VENT_PITCH:.1f} (통기구는 보정 안 함)", 12, "#555", "start")
    doc.text(fx + 190, bt[1] + 142, "바닥도 같은 통기구 (아래 흡기 → 위 배기)", 12, "#555", "start")
    set_view(ISO)
    sol2 = scene()
    oxi, oyi = I.fit(sol2, (1440, 300, 1880, 1080))
    draw_iso(doc, sol2, oxi, oyi)
    I.dim(doc, oxi, oyi, (X0, Y0, Z0), (X1, Y0, Z0), (14, 26), f"폭 {G.OW:g}")
    I.dim(doc, oxi, oyi, (X0, Y0, Z0), (X0, Y0, Z1), (-14, 26), f"깊이 {G.OD:.1f}")
    I.dim(doc, oxi, oyi, (X1, Y0, Z0), (X1, Y1, Z0), (30, 0), f"높이 {G.OH_T:g}", 0.85)
    doc.text(1660, 210, "아이소메트릭 (앞·왼쪽·위에서)", 18, "#111", "middle", 700)
    doc.text(1660, 230, "끼움 순서 그림은 case-isometric.svg", 12, "#666", "middle")

    # ================= ② 뚜껑 뗀 조립 상태
    Y2 = 1260
    section(Y2, "② 뚜껑 뗀 조립 상태 (판 묶음 · TFT · 받침판 · 테이프가 실제 자리에)",
            f"왼쪽: 위에서 똑바로 내려다봄 (1 mm = {SC_IN:g} px, 아래 = 앞) · 오른쪽: 위에서 비스듬히 (아이소메트릭). 안 부품은 parts/ 실측 크기 상자, 색은 배선 그림과 같음")
    sol3 = scene(lid=False)
    set_view(VIEWS["top"], SC_IN)
    bx0, by0, bx1, by1 = bounds(corners)
    tcx = 300
    ox, oy = tcx - (bx0 + bx1) / 2, Y2 + 100 - by0
    draw_ortho(doc, sol3, ox, oy)
    bt2 = (ox + bx0, oy + by0, ox + bx1, oy + by1)
    I.dim(doc, ox, oy, (X0, Y1, Z0), (X0, Y1, Z1), (-40, 0), f"깊이 {G.OD:.1f}", 0.5)
    I.dim(doc, ox, oy, (X0, Y1, Z0), (X1, Y1, Z0), (0, 40), f"폭 {G.OW:g}")
    top_lab = [
        ((IW / 2, IH, G.Z_LCD_F + 2), "TFT 화면 유리 (앞벽 창 안)"),
        ((G.TFT_X0 + 3, IH, 0.5), f"양면 테이프 {G.TFT_TAPE_T:g}T (PCB 끝 띠 ↔ 앞벽)"),
        ((IW / 2 + 12, IH, (G.Z_TFT_PCB + G.Z_SD_B) / 2), "TFT PCB + SD 슬롯"),
        ((IW / 2 - 12, IH, (G.Z_PLATE_F + G.Z_PLATE_B) / 2), "TFT 받침판 (귀가 옆벽 노치에)"),
        ((10, IH, (G.Z_PLATE_B + G.Z_DBL_B) / 2), "덧판 (받침판 뒤)"),
        ((5, IH, G.Z_P1 - 5), "판1 앞: 1000µF ×2 (눕힘)"),
        ((30, IH, G.Z_P1 - 6), "판1 앞: 레인 5단 · AMS1117"),
        ((IW / 2, IH, (G.Z_P1 + G.Z_P2B) / 2), "판1 + 판2 (등을 맞댐)"),
        ((IW - C + 0.2, IH, G.Z_P1 + 2), "경첩 1 tesa (판1 ↔ 판2)"),
        ((17, IH, G.Z_P2B + 9), "판2 뒤: ZE07-CO"),
        ((C + G.EDGE_REC - 0.1, IH, (G.Z_P2B + G.Z_P3) / 2), "경첩 2 tesa (옆면 0.5 들임 자리)"),
        ((12, IH, G.Z_P3 - 8), "판3 앞: SHT45 + SEN6x 브레이크아웃"),
        ((37, IH, G.Z_P3 - 11), "판3 앞: SEN68"),
        ((IW / 2, IH, G.Z_P3 + 1.5), "판3 (= 뒷면, 센서 창)"),
    ]
    label_list(doc, ox, oy, top_lab, bt2[2] + 70, Y2 + 110, 31)
    doc.text(tcx + 120, bt2[3] + 80, f"판1 Z {G.Z_P1:.1f} · 판2 Z {G.Z_P2:.1f} · 판3 Z {G.Z_P3:.1f} (앞벽 안쪽 = Z 0, 뒤로 +)", 12, "#0d47a1", "middle", 700)
    doc.text(tcx + 120, bt2[3] + 97, f"받침판 Z {G.Z_PLATE_F:g}~{G.Z_PLATE_B:g} (SD 슬롯 뒷면에 닿음), 덧판 뒤 Z {G.Z_DBL_B:g}", 12, "#555", "middle")
    doc.text(tcx + 120, bt2[3] + 114, "위에서 보면 판·부품은 위 끝만 보임 (판은 세로로 섬)", 12, "#555", "middle")
    set_view(ISO)
    sol4 = scene(lid=False)
    oxi, oyi = I.fit(sol4, (1230, Y2 + 130, 1620, H - 130))
    draw_iso(doc, sol4, oxi, oyi)
    iso_lab = [
        ((IW / 2, G.LCD_C[1], G.Z_LCD_F), "TFT 화면 유리"),
        ((G.TFT_X0 + G.TFT_W, G.TFT_Y0 + G.TFT_L - 2, G.Z_TFT_PCB), "TFT PCB · 양면 테이프"),
        ((IW - 2, IH - 5, G.Z_PLATE_B), "TFT 받침판"),
        ((25, 24, G.Z_P1 - 6), "NodeMCU-32S (판1 앞)"),
        ((19, 57.4, G.Z_P1 - 13.7), "레인 5단"),
        ((31, 70.7, G.Z_P1 - 9), "AMS1117"),
        ((5, 74.5, G.Z_P1 - 11.3), "1000µF ×2"),
        ((IW - C + 0.3, 66, (G.Z_P1 + G.Z_P2B) / 2), "경첩 1 테이프 (위·아래)"),
        ((17, 81.9, G.Z_P2B + 18.3), "ZE07-CO (판2 뒤)"),
        ((C, 65, (G.Z_P2B + G.Z_P3) / 2), "경첩 2 테이프 (위·아래)"),
        ((37, 56.2, G.Z_P3 - 22.3), "SEN68 (판3 앞)"),
        ((12, 55.4, G.Z_P3 - 13.5), "SHT45 + 브레이크아웃"),
    ]
    rows = sorted(iso_lab, key=lambda r: I.proj(r[0])[0])
    label_list(doc, oxi, oyi, rows[:6], 1180, Y2 + 140, 40, side="L")
    label_list(doc, oxi, oyi, rows[6:], 1690, Y2 + 140, 40, side="R")
    doc.text(1420, H - 80, "SCD41 + 받침은 판2 뒤 왼쪽 아래 (판 묶음에 가려 거의 안 보임) → 위 정투영의 뒷면·왼쪽 옆면에서 보임", 12, "#555", "middle")
    # ================= 글
    doc.text(40, 46, f"케이스 제작 그림 — 바깥 {G.OW:g} × {G.OH_T:g} × {G.OD:.1f} mm (폭 × 높이 × 깊이, 발 {FH:g} 포함)", 26, "#111", "start", 700)
    doc.text(40, 72, f"포맥스 {TW:g}T · 앞벽·옆벽·바닥 접착, 뚜껑·판 묶음·받침판 끼움 · 안 {IW:g} × {IH:g} × {ID:.1f} · 선 = DXF 자를 선 (실제 모양과 한쪽 0.2 이하 차), 치수 글 = 실제 크기", 14, "#444")
    doc.text(W - 40, 30, G.VERSION_NOTE, 14, "#c62828", "end", 700)
    doc.text(40, H - 24, "gen_case_views.py ← gen_case_isometric.scene() ← gen_fold_case_draft.py 값 그대로. 케이스 판 반투명, 안 부품은 단순 상자, 배선 생략. 설명: docs/case-views.md", 12, "#777")

    svg = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
           '<defs><marker id="ar" viewBox="0 0 10 10" refX="5" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">'
           '<path d="M0,1 L10,5 L0,9 z" fill="#1565c0"/></marker></defs>',
           '<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}</style>',
           f'<rect width="{W}" height="{H}" fill="#ffffff"/>',
           '<line x1="1390" y1="190" x2="1390" y2="1150" stroke="#eceff1" stroke-width="1.5"/>'] + doc.o + ["</svg>"]
    path = G.case_path("case-views.svg")
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(svg))
    print("wrote", path)
    print(preview(doc, W, H, path))


def preview(doc, W, H, svg_path):
    """같은 그림을 pillow로 PNG (없으면 건너뜀). 반투명은 알파로 붙임, 화살표 머리는 생략."""
    try:
        from PIL import Image, ImageChops, ImageDraw, ImageFont
    except ImportError:
        return "알림: 미리보기 PNG 건너뜀 (pillow 없음)"
    im = Image.new("RGB", (W, H), "white")
    d = ImageDraw.Draw(im)
    fonts = {}

    def font(sz):
        if sz not in fonts:
            try:
                fonts[sz] = ImageFont.truetype(G.PREVIEW_FONT, max(6, int(sz)))
            except OSError:
                fonts[sz] = ImageFont.load_default()
        return fonts[sz]
    for p in doc.prims:
        if p[0] == "poly":
            _t, loops, fill, stroke, sw, op = p
            pts = [q for lp in loops for q in lp]
            x0, y0 = int(min(q[0] for q in pts)) - 1, int(min(q[1] for q in pts)) - 1
            x1, y1 = int(max(q[0] for q in pts)) + 2, int(max(q[1] for q in pts)) + 2
            m = Image.new("1", (x1 - x0, y1 - y0), 0)
            for lp in loops:   # evenodd
                t = Image.new("1", m.size, 0)
                ImageDraw.Draw(t).polygon([(x - x0, y - y0) for x, y in lp], fill=1)
                m = ImageChops.logical_xor(m, t)
            a = m.convert("L").point(lambda v, o=op: int(v * o))
            im.paste(Image.new("RGB", m.size, fill), (x0, y0), a)
            for lp in loops:
                d.line(list(lp) + [lp[0]], fill=stroke, width=1)
        elif p[0] == "line":
            _t, x1, y1, x2, y2, c, sw = p
            d.line((x1, y1, x2, y2), fill=c, width=max(1, int(sw)))
        elif p[0] == "circle":
            _t, x, y, r, c = p
            d.ellipse((x - r, y - r, x + r, y + r), fill=c)
        else:
            _t, x, y, s, sz, fill, anchor = p
            d.text((x, y), s, fill=fill, font=font(sz), anchor={"start": "ls", "middle": "ms", "end": "rs"}[anchor])
    out = os.path.splitext(svg_path)[0] + "-preview.png"
    im.save(out)
    return f"wrote {out} ({im.size[0]} × {im.size[1]} px, pillow)"


if __name__ == "__main__":
    main()
