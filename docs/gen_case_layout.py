# -*- coding: utf-8 -*-
"""케이스 배치 한눈에 보기 (DES-HW-01, 폴드 v3): 바깥 크기·부품 배치·깊이 쌓기·통기·USB·화면을 한 장에.

실행: python docs/gen_case_layout.py → docs/case-layout.svg
- 치수는 모두 gen_fold_case_draft.py 상수 (실제 크기, 가공 보정 전. 2026-12-12 사용자 "문서용 그림 제작 시에는 3D 도면 치수를 그대로 쓰고")
- 케이스 판은 반투명 (case-views와 같은 FILL_OP), 안 부품이 비쳐 보임
- 이전 초안 3·4·5 (docs/old/case-layout/)가 보여 주던 것 중 v3 그림에 따로 없던 것을 담음:
  한 장 요약 (바깥 크기 + 정면·옆 단면·평면), 깊이 쌓기 표 (Z), 부품 위치 표 (판·X·Y·Z), 공기 흐름.
  레인·전선 목록은 docs/draft/v3/fold-panel-wiring.svg·docs/wiring-harness.md, 판 모양은 fold-panel-top.svg
- 2026-12-12 PM (사용자 "이전 버전이면 백업을 하고 새로 만들어줘")
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_fold_case_draft as G   # noqa: E402

S = 5.0                 # 1 mm = 5 px
FILL_OP = 0.35          # 케이스 판 채움 불투명도 (gen_case_views.FILL_OP와 같게)
WALL, WALL_EDGE = "#90a4ae", "#263238"
PANEL_COL = {"P1": "#5c6bc0", "P2": "#43a047", "P3": "#8e24aa"}
PANEL_NAME = {"P1": "판1", "P2": "판2", "P3": "판3"}
AIR = "#0288d1"
W, H = 1900, 1230


def part_label(p):
    return p[7].replace("µF", "µF")


def main():
    sv = G.Svg(W, H)
    sv.text(40, 44, f"케이스 배치 한눈에 보기 — 폴드 v3 (DES-HW-01) · 바깥 {G.OW:g} × {G.OH_T:g} × {G.OD:g} (폭 × 높이 × 깊이, 스탠드 {G.FOOT_H:g} 포함)", 22, weight=700)
    sv.text(40, 70, f"NodeMCU-32S · 포맥스 {G.TW:g}T · 안 {G.IW:g} × {G.IH:g} × {G.ID:.1f} · 치수 = 실제 크기 (가공 보정 전, 주문한 자를 선은 docs/draft/v2 DXF) · "
            f"케이스 판 반투명, 판1 남 · 판2 초록 · 판3 보라", 13, "#455a64")

    front_view(sv, 90, 150)
    side_view(sv, 640, 150)
    top_view(sv, 1290, 150)
    tables(sv, 40, 820)

    sv.o[0] = f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">'
    sv.o[3] = f'<rect x="0" y="0" width="{W}" height="{H}" fill="#ffffff"/>'
    sv.text(W - 24, 18, G.VERSION_NOTE, 12, "#c62828", 700, "end")
    sv.e("</svg>")
    path = os.path.join(HERE, "case-layout.svg")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(sv.o))
    print("wrote", path)


def wall(sv, pts):
    sv.poly(pts, WALL, WALL_EDGE, 1.6, f'fill-opacity="{FILL_OP}"')


def part_rect(sv, x0, y0, x1, y1, col, lab=None, size=10, op=0.45):
    sv.rect(min(x0, x1), min(y0, y1), abs(x1 - x0), abs(y1 - y0), col, col, 1.2, 0, f'fill-opacity="{op}"')
    if lab:
        sv.text((x0 + x1) / 2, (y0 + y1) / 2 + 4, lab, size, "#111", 700, "middle")


def front_view(sv, ox, oy):
    """A. 정면 (앞에서 봄): 앞벽 + 화면 유리 개구부, 판1·판2·판3 부품이 비쳐 보임."""
    sv.text(ox - 40, oy - 30, "A. 정면 (앞에서 봄)", 16, weight=700)
    X = lambda x: ox + (x + G.TW) * S
    Y = lambda y: oy + (G.IH + G.TW - y) * S
    for p in sorted(G.PARTS, key=lambda p: {"P3": 0, "P2": 1, "P1": 2}[p[0]]):
        k, _c, x0, x1, y0, y1 = p[:6]
        part_rect(sv, X(x0), Y(y0), X(x1), Y(y1), PANEL_COL[k], None, op=0.22)
    wall(sv, [(X(x), Y(y)) for x, y in G.front_wall_outline()])
    aw, ah = G.TFT_GLASS
    acx, acy = G.TFT_X0 + G.TFT_W / 2, G.LCD_C[1]
    gx0, gx1 = acx - ah / 2 - G.TFT_WIN_M, acx + ah / 2 + G.TFT_WIN_M
    gy0, gy1 = acy - aw / 2 - G.TFT_WIN_M, acy + aw / 2 + G.TFT_WIN_M
    sv.rect(X(gx0), Y(gy1), (gx1 - gx0) * S, (gy1 - gy0) * S, "#263238", G.UI, 1.6, 0, 'fill-opacity="0.85"')
    sv.text(X(acx), Y(acy) - 8, "화면 유리", 14, "#fff", 700, "middle")
    sv.text(X(acx), Y(acy) + 12, f"개구부 {ah + 2 * G.TFT_WIN_M:.1f} × {aw + 2 * G.TFT_WIN_M:.1f}", 12, "#fff", 400, "middle")
    sv.text(X(acx), Y(acy) + 30, "(앞면과 평평)", 11, "#cfd8dc", 400, "middle")
    sv.dim_h(X(-G.TW), X(G.IW + G.TW), Y(-G.TW - G.FOOT_H) + 30, f"{G.OW:g}", Y(-G.TW - G.FOOT_H))
    sv.dim_v(X(-G.TW) - 30, Y(G.IH + G.TW), Y(-G.TW - G.FOOT_H), f"{G.OH_T:g}", X(-G.TW))
    sv.dim_v(X(G.IW + G.TW) + 30, Y(-G.TW), Y(-G.TW - G.FOOT_H), f"스탠드 {G.FOOT_H:g}", X(G.IW + G.TW), side=1, size=10)
    top_w = G.OW - 2 * G.FOOT_END - 2 * G.FOOT_RUN
    sv.text(X(G.IW / 2), Y(-G.TW - G.FOOT_H) + 52, f"스탠드 {G.FOOT_NAME} 컷아웃: 위 {top_w:g} · 바닥 {top_w + 2 * G.FOOT_RUN:g} · 끝 {G.FOOT_END:g} (흡기 입구)", 11, "#37474f", 400, "middle")
    sv.text(X(-G.TW) - 4, Y(G.USB_Y) + 4, "◀ USB-C", 11, G.PWR, 700, "end")


def side_view(sv, ox, oy):
    """B. 옆 단면 (왼쪽에서 봄, 오른쪽 = 앞): 깊이 쌓기 + 공기 흐름."""
    sv.text(ox - 40, oy - 30, "B. 옆 단면 (왼쪽에서 봄, 오른쪽 = 앞)", 16, weight=700)
    Z = lambda z: ox + (G.ID - z) * S
    Y = lambda y: oy + (G.IH + G.TW - y) * S
    # 옆벽 (먼 쪽, 오른쪽 옆벽 윤곽) + 바닥·뚜껑·앞벽 단면
    wall(sv, [(Z(G.ID), Y(G.IH + G.TW)), (Z(-G.TW), Y(G.IH + G.TW)), (Z(-G.TW), Y(-G.TW - G.FOOT_H)),
              (Z(G.ID), Y(-G.TW - G.FOOT_H))])
    for y0, y1 in ((G.IH, G.IH + G.TW), (-G.TW, 0)):
        sv.rect(Z(G.ID), Y(y1), G.ID * S, G.TW * S, WALL, WALL_EDGE, 1.2, 0, 'fill-opacity="0.8"')
    sv.rect(Z(0), Y(G.IH + G.TW), G.TW * S, (G.IH + 2 * G.TW + G.FOOT_H) * S, WALL, WALL_EDGE, 1.2, 0, 'fill-opacity="0.8"')
    # 통기구 (뚜껑·바닥 같은 자리): 흰 틈
    for za, zb in G.VENT_ZS:
        za, zb = za - G.PASS_GROW / 2, zb + G.PASS_GROW / 2
        for y0 in (G.IH, -G.TW):
            sv.rect(Z(zb), Y(y0 + G.TW), (zb - za) * S, G.TW * S, "#ffffff", AIR, 1.2)
    # TFT·지지판·판
    tft = (G.Z_LCD_F, G.Z_TFT_BACK)
    sv.rect(Z(tft[1]), Y(G.TFT_Y0 + G.TFT_L), (tft[1] - tft[0]) * S, G.TFT_L * S, G.UI, G.UI, 1.2, 0, 'fill-opacity="0.55"')
    sv.text(Z(tft[0]) + 6, Y(G.IH) + 14, "TFT", 11, G.UI, 700)
    sv.rect(Z(G.Z_PLATE_B), Y(G.IH), G.TP * S, G.IH * S, "#bcaaa4", "#6d4c41", 1.2)
    sv.text(Z(G.Z_PLATE_F + G.TP / 2), Y(G.IH + G.TW) - 22, "지지판", 11, "#6d4c41", 700, "middle")
    for k, za in (("P1", G.Z_P1), ("P2", G.Z_P2), ("P3", G.Z_P3)):
        top = G.IH if G.PANEL_TOP.get(k) is None else G.PANEL_TOP[k][2]
        sv.rect(Z(za + G.TP), Y(top), G.TP * S, top * S, PANEL_COL[k], PANEL_COL[k], 1.2, 0, 'fill-opacity="0.7"')
        sv.text(Z(za + G.TP / 2), Y(G.IH + G.TW) - (22 if k == "P2" else 8), PANEL_NAME[k], 11, PANEL_COL[k], 700, "middle")
    for p in G.PARTS:
        za, zb = G.part_body_z(p)
        part_rect(sv, Z(za), Y(p[4]), Z(zb), Y(p[5]), PANEL_COL[p[0]], None, op=0.35)
    # USB-C (가까운 왼쪽 옆벽): 구멍 윤곽
    uw, ut = G.USB_HOLE
    sv.rect(Z(G.USB_Z + ut / 2), Y(G.USB_Y + uw / 2), ut * S, uw * S, "none", G.PWR, 2, 0, 'stroke-dasharray="5 3"')
    sv.line(Z(G.USB_Z - ut / 2), Y(G.USB_Y), Z(-G.TW) + 8, Y(G.USB_Y), G.PWR, 1)
    sv.text(Z(-G.TW) + 12, Y(G.USB_Y) - 4, "USB-C 구멍", 11, G.PWR, 700, "start")
    sv.text(Z(-G.TW) + 12, Y(G.USB_Y) + 11, "(왼쪽 옆벽) 실제 약 13.2 × 7.3", 11, G.PWR, 400, "start")
    # 공기 흐름: 바닥 통기구 → 위 → 뚜껑 통기구
    for za, zb in G.VENT_ZS:
        zc = (za + zb) / 2
        sv.line(Z(zc), Y(-G.TW - G.FOOT_H + 1), Z(zc), Y(G.IH + G.TW) - 22, AIR, 2.4, 'marker-end="url(#arr)" stroke-dasharray="7 4"')
    sv.text(Z(G.ID) - 12, Y(G.IH) + 4, "↑ 더운 공기 →", 11, AIR, 700, "end")
    sv.text(Z(G.ID) - 12, Y(G.IH) + 19, "뚜껑 통기구", 11, AIR, 700, "end")
    sv.text(Z(G.ID) - 12, Y(-G.TW) + 4, "↑ 바닥 통기구", 11, AIR, 700, "end")
    sv.text(Z(G.ID) - 12, Y(-G.TW) + 19, "(스탠드 사이 흡기)", 11, AIR, 400, "end")
    # 깊이 치수
    yb = Y(-G.TW - G.FOOT_H) + 40
    sv.dim_h(Z(G.ID), Z(-G.TW), yb, f"깊이 {G.OD:g}", Y(-G.TW - G.FOOT_H))
    marks = [(-G.TW, "앞벽"), (G.Z_PLATE_F, "지지판"), (G.Z_P1, "판1"), (G.Z_P2B, "판2 뒤"), (G.Z_P3, "판3"), (G.Z_P3B, "판3 뒤"), (G.ID, "뚜껑 끝")]
    for i, (z, lab) in enumerate(marks):
        dy = 30 + 14 * (i % 3)
        sv.line(Z(z), yb + 6, Z(z), yb + dy - 10, "#90a4ae", 0.8)
        sv.text(Z(z), yb + dy, f"{lab} {z:g}", 10, "#37474f", 400, "middle")


def top_view(sv, ox, oy):
    """C. 평면 (위에서 봄, 아래 = 앞): 뚜껑 통기구 두 줄, 판 위치, USB-C 쪽."""
    sv.text(ox - 40, oy - 30, "C. 평면 (위에서 봄, 아래 = 앞)", 16, weight=700)
    X = lambda x: ox + (x + G.TW) * S
    Z = lambda z: oy + (G.ID - z) * S
    for k, za in (("P1", G.Z_P1), ("P2", G.Z_P2), ("P3", G.Z_P3)):
        part_rect(sv, X(0), Z(za), X(G.IW), Z(za + G.TP), PANEL_COL[k], None, op=0.5)
        sv.text(X(G.IW) + 10, Z(za + G.TP / 2) + 4 + {"P1": 8, "P2": -6}.get(k, 0), PANEL_NAME[k], 11, PANEL_COL[k], 700)
    part_rect(sv, X(0), Z(G.Z_PLATE_F), X(G.IW), Z(G.Z_PLATE_B), "#a1887f", None, op=0.5)
    sv.text(X(G.IW) + 10, Z(G.Z_PLATE_B) + 10, "지지판", 11, "#6d4c41", 700)
    wall(sv, [(X(-G.TW), Z(G.ID)), (X(G.IW + G.TW), Z(G.ID)), (X(G.IW + G.TW), Z(-G.TW)), (X(-G.TW), Z(-G.TW))])
    for za, zb in G.VENT_ZS:
        za, zb = za - G.PASS_GROW / 2, zb + G.PASS_GROW / 2
        for xc in G.VENT_X:
            w = G.VENT_W + G.PASS_GROW
            sv.rect(X(xc - w / 2), Z(zb), w * S, (zb - za) * S, "#ffffff", AIR, 1.2, 1)
    sv.dim_h(X(-G.TW), X(G.IW + G.TW), Z(-G.TW) + 30, f"{G.OW:g}", Z(-G.TW))
    sv.dim_v(X(-G.TW) - 30, Z(G.ID), Z(-G.TW), f"{G.OD:g}", X(-G.TW))
    sv.text(X(-G.TW) - 4, Z(G.USB_Z) - 10, "USB-C ▶", 11, G.PWR, 700, "end")
    sv.line(X(-G.TW) - 2, Z(G.USB_Z), X(-G.TW), Z(G.USB_Z), G.PWR, 3)
    sv.text(X(G.IW / 2), Z(-G.TW) + 56, "앞 (화면)", 12, "#37474f", 700, "middle")
    n = len(G.VENT_X)
    sv.text(X(G.IW / 2), Z(-G.TW) + 76, f"통기구 {n}개 × 2줄 (뚜껑·바닥 같은 자리), 실제 폭 약 {G.VENT_W + G.PASS_GROW:g}", 11, AIR, 700, "middle")
    sv.text(X(G.IW / 2), Z(-G.TW) + 92, f"뒤 칸 길이 {G.VENT_L + G.PASS_GROW:g} (판2–판3 사이) · 앞 칸 {G.VENT_FZ[1] - G.VENT_FZ[0] + G.PASS_GROW:.1f} (지지판–판1)", 11, AIR, 400, "middle")


def tables(sv, ox, oy):
    """D. 깊이 쌓기 표, E. 부품 위치 표."""
    sv.text(ox, oy, "D. 깊이 쌓기 (Z, 앞벽 안쪽 = 0, 뒤로 +)", 16, weight=700)
    rows = [("앞벽 (화면 유리가 개구부 안)", -G.TW, 0),
            ("TFT (유리 앞면 ~ PCB 뒷면)", G.Z_LCD_F, G.Z_TFT_BACK),
            ("TFT 핀 끝 (안 자름, 듀폰 점퍼)", G.Z_TFT_BACK, G.Z_PIN_B),
            ("TFT 지지판", G.Z_PLATE_F, G.Z_PLATE_B),
            ("판1 부품 (앞면을 봄)", min(G.part_body_z(p)[0] for p in G.PARTS if p[0] == "P1"), G.Z_P1),
            ("판1 + 판2 (테이프 힌지로 붙음)", G.Z_P1, G.Z_P2B),
            ("판2 부품 · 판3 부품 (뒤 칸)", G.Z_P2B, G.Z_P3),
            ("판3 (센서 개구부, 뒷면)", G.Z_P3, G.Z_P3B),
            ("뚜껑·바닥·옆벽 뒤 연장", G.Z_P3B, G.ID)]
    for i, (lab, a, b) in enumerate(rows):
        y = oy + 30 + i * 22
        sv.text(ox, y, lab, 12)
        sv.text(ox + 330, y, f"{a:.1f} ~ {b:.1f}", 12, "#0d47a1", 700, "end")
        sv.text(ox + 345, y, f"({b - a:.1f})", 11, "#607d8b")
    y = oy + 30 + len(rows) * 22 + 10
    sv.text(ox, y, f"바깥 깊이 {G.OD:g} = 앞벽 {G.TW:g} + 안 {G.ID:.1f}", 12, "#37474f", 700)
    sv.text(ox, y + 20, f"바깥 높이 {G.OH_T:g} = 몸통 {G.OH:g} + 스탠드 {G.FOOT_H:g}", 12, "#37474f", 700)
    sv.text(ox, y + 40, f"바깥 폭 {G.OW:g} = 안 {G.IW:g} (NodeMCU 길이 + 1) + 옆벽 {G.TW:g} × 2", 12, "#37474f", 700)

    tx = ox + 470
    sv.text(tx, oy, "E. 부품 위치 (X 왼→오 앞에서 봄, Y 바닥 윗면에서 위로, Z 앞→뒤, 몸통 실제 크기)", 16, weight=700)
    cols = [(0, "부품"), (200, "판"), (250, "X"), (370, "Y"), (490, "Z (몸통)"), (620, "크기 X × Y × Z")]
    for dx, h in cols:
        sv.text(tx + dx, oy + 28, h, 12, "#37474f", 700)
    sv.line(tx, oy + 34, tx + 860, oy + 34, "#90a4ae", 1)
    for i, p in enumerate(G.PARTS):
        k, _c, x0, x1, y0, y1 = p[:6]
        za, zb = G.part_body_z(p)
        y = oy + 54 + i * 21
        vals = [part_label(p), PANEL_NAME[k], f"{x0:.1f} ~ {x1:.1f}", f"{y0:.1f} ~ {y1:.1f}", f"{za:.1f} ~ {zb:.1f}",
                f"{x1 - x0:.1f} × {y1 - y0:.1f} × {zb - za:.1f}"]
        for (dx, _h), v in zip(cols, vals):
            sv.text(tx + dx, y, v, 12, PANEL_COL[k] if dx == 200 else "#222", 700 if dx == 200 else 400)
    y = oy + 54 + len(G.PARTS) * 21 + 14
    notes = [
        "판1 = MCU·전원 (부품면이 앞 = 지지판 쪽), 판2 = ZE07·SCD41 (뒤 칸), 판3 = SEN68·SHT45·세운 SEN6x 보드 (센서가 판3 개구부로 바깥을 봄)",
        "레인 칸 배정·전선 길이: docs/draft/v3/fold-panel-wiring.svg, docs/wiring-harness.md · 판 모양·구멍: fold-panel-top.svg",
        "바깥 6면·아이소: docs/draft/v3/case-views.svg · 조립 단면·클리어런스 검사: case-fold-assembly.svg · 끼움 순서: case-isometric.svg",
        "이전 초안 3·4·5 (옛 S3, 3D 프린트·만능기판): docs/old/case-layout/ — 현재 기준 아님",
    ]
    for j, s in enumerate(notes):
        sv.text(tx, y + j * 20, s, 11, "#455a64")


if __name__ == "__main__":
    main()
