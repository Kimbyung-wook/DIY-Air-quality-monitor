# -*- coding: utf-8 -*-
"""케이스 틈·여유 검토 그림 (2026-12-12 PM·사용자 "여백을 두었던 부분 검토, 사진도 같이").

실행: python docs/review/gen_clearance_review.py → docs/review/clearances/NN-이름.png (pillow)
- 값은 gen_fold_case_draft.py 그대로 (도면 단위 mm, 위 = +Y). 그림마다 그 부분 단면·평면 확대 + 틈 빨강
- 목록·추천은 docs/review/clearances/README.md
"""
import io
import contextlib
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
with contextlib.redirect_stdout(io.StringIO()):
    import gen_fold_case_draft as G   # noqa: E402
from PIL import Image, ImageDraw, ImageFont   # noqa: E402

OUT = os.path.join(HERE, "clearances")
W, H, PAD, TXT_H = 1100, 860, 40, 250
CASE, FOREX, PANEL, GAPC = "#cfd8dc", "#eceff1", "#78909c", "#e53935"
FONT = {}


def font(sz):
    if sz not in FONT:
        try:
            FONT[sz] = ImageFont.truetype(G.PREVIEW_FONT, sz)
        except OSError:
            FONT[sz] = ImageFont.load_default()
    return FONT[sz]


def render(slug, title, axes, shapes, gaps, lines, view=None):
    """shapes = [(kind, ...)]: ("r", x0, y0, x1, y1, fill, label) / ("c", cx, cy, r, fill, label) / ("p", pts, fill, label) / ("l", x0, y0, x1, y1, color, dash)
    gaps = [(x0, y0, x1, y1, 글)]: 빨강 칠 + 글. view = 보이는 범위 (x0, y0, x1, y1) mm."""
    im = Image.new("RGB", (W, H), "white")
    d = ImageDraw.Draw(im)
    if view is None:
        xs, ys = [], []
        for s in shapes:
            if s[0] in ("r", "l"):
                xs += [s[1], s[3]]; ys += [s[2], s[4]]
            elif s[0] == "c":
                xs += [s[1] - s[3], s[1] + s[3]]; ys += [s[2] - s[3], s[2] + s[3]]
            else:
                xs += [p[0] for p in s[1]]; ys += [p[1] for p in s[1]]
        view = (min(xs), min(ys), max(xs), max(ys))
    vx0, vy0, vx1, vy1 = view
    aw, ah = W - 2 * PAD, H - TXT_H - 2 * PAD - 40
    sc = min(aw / (vx1 - vx0), ah / (vy1 - vy0))
    ox = PAD + (aw - (vx1 - vx0) * sc) / 2
    oy = PAD + 40 + (ah - (vy1 - vy0) * sc) / 2
    P = lambda x, y: (ox + (x - vx0) * sc, oy + (vy1 - y) * sc)
    labels = []
    for s in shapes:
        if s[0] == "r":
            _k, x0, y0, x1, y1, fill, lab = s
            a, b = P(x0, y1), P(x1, y0)
            d.rectangle((a, b), fill=fill, outline="#37474f", width=2)
            if lab:
                labels.append(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, lab))
        elif s[0] == "c":
            _k, cx, cy, r, fill, lab = s
            a, b = P(cx - r, cy + r), P(cx + r, cy - r)
            d.ellipse((a, b), fill=fill, outline="#37474f", width=2)
            if lab:
                labels.append(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, lab))
        elif s[0] == "p":
            _k, pts, fill, lab = s
            q = [P(*p) for p in pts]
            d.polygon(q, fill=fill, outline="#37474f")
            d.line(q + [q[0]], fill="#37474f", width=2)
            if lab:
                labels.append((sum(p[0] for p in q) / len(q), sum(p[1] for p in q) / len(q), lab))
        else:
            _k, x0, y0, x1, y1, col, dash = s
            a, b = P(x0, y0), P(x1, y1)
            if dash:
                n = max(1, int(math.hypot(b[0] - a[0], b[1] - a[1]) / 10))
                for i in range(0, n, 2):
                    d.line((a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n,
                            a[0] + (b[0] - a[0]) * (i + 1) / n, a[1] + (b[1] - a[1]) * (i + 1) / n), fill=col, width=2)
            else:
                d.line((a, b), fill=col, width=2)
    for x, y, lab in labels:
        for j, t in enumerate(lab.split("\n")):
            d.text((x, y + j * 18 - (lab.count("\n") * 9)), t, fill="#263238", font=font(15), anchor="mm",
                   stroke_width=3, stroke_fill="white")
    for k, g in enumerate(gaps):
        x0, y0, x1, y1, t = g[:5]
        a, b = P(x0, y1), P(x1, y0)
        a, b = (min(a[0], b[0]), min(a[1], b[1])), (max(a[0], b[0]), max(a[1], b[1]))
        if b[0] - a[0] < 3:
            a, b = (a[0] - 1.5, a[1]), (b[0] + 1.5, b[1])
        if b[1] - a[1] < 3:
            a, b = (a[0], a[1] - 1.5), (b[0], b[1] + 1.5)
        d.rectangle((a, b), fill=GAPC)
        cx, cy = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2
        ddx, ddy = g[5] if len(g) > 5 else (60, -50 - 26 * k)
        tx, ty = min(W - PAD - 10, cx + ddx), max(60, cy + ddy)
        d.line((cx, cy, tx, ty), fill=GAPC, width=2)
        d.text((tx + 4, ty) if ddx >= 0 else (tx - 4, ty), t, anchor="lm" if ddx >= 0 else "rm",
               fill=GAPC, font=font(18), stroke_width=3, stroke_fill="white")
    d.rectangle((0, 0, W, 40), fill="white")
    d.rectangle((0, H - TXT_H - 14, W, H), fill="white")
    d.text((PAD, 10), title, fill="#111", font=font(24))
    d.text((W - PAD, 46), f"축척 1 mm = {sc:.0f} px · {axes}", fill="#666", font=font(14), anchor="ra")
    y = H - TXT_H + 6
    d.line((PAD, y - 10, W - PAD, y - 10), fill="#cfd8dc", width=2)
    for t in lines:
        strong = t.startswith("!")
        t = t.lstrip("!")
        d.text((PAD, y), t, fill="#0d47a1" if strong else "#333", font=font(17 if strong else 16))
        y += 26
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, slug + ".png")
    im.save(path)
    return path


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    IW, IH, TW, TP = G.IW, G.IH, G.TW, G.TP
    so, ear_b = G.SEAT_OVER, IH - G.EAR_H
    out = []
    # 01 판 몸통 ↔ 옆벽 (반영함)
    out.append(render("01-panel-side-wall", "01 판 몸통·귀 ↔ 옆벽: 틈 0 (반영함, 이전 0.1)", "정면 단면 (오른쪽 옆벽 위)", [
        ("r", IW, 60, IW + TW, ear_b, CASE, "옆벽"),
        ("r", 36, 60, IW, IH, PANEL, "판 몸통"),
        ("r", IW, ear_b, IW + TW, IH, "#90a4ae", "귀"),
        ("r", 36, IH, IW + TW, IH + TW, FOREX, "뚜껑"),
        ("l", IW - 0.1, 60, IW - 0.1, IH, "#c62828", True),
    ], [], [
        "!상수 CLR_SIDE (gen_fold_case_draft.py) · 0.1 → 0 (커밋 e12cb78)",
        "자리: 판1·판2·판3·TFT 받침판 몸통 옆면 ↔ 옆벽 안쪽면 (빨간 점선 = 이전 0.1 자리)",
        "넣은 이유: 2026-12-04 가공 공차 (0.25 → 0.1). 분류: 가공 공차",
        "0으로: 판 폭 50.8 → 51 = 안쪽 폭, 귀 끝 = 옆벽 바깥면 그대로. 경첩 2 테이프 ↔ 옆벽 0.3 → 0.2",
        "추천: 빼기 (반영). 가공 보정이 실제 = 도면을 맞춤 (DEC-HW-21, 3T 판이 3.0 홈에 딱 맞는 마찰)",
    ], view=(36, 58, IW + TW + 1, IH + TW + 1)))
    # 02 뚜껑 ↔ 판 위 (혀·슬롯)
    t0, t1 = G.TOP_TX
    out.append(render("02-lid-panel-tongue", "02 뚜껑 ↔ 판 묶음 위: 판 윗변 = 뚜껑 아랫면 (틈 0), 혀 끝 0.2·슬롯 끝 0.75", "정면 단면 (판1 혀 → 뚜껑 슬롯)", [
        ("r", 8, IH, t0 - so, IH + TW, FOREX, "뚜껑"),
        ("r", t1 + so, IH, 43, IH + TW, FOREX, "뚜껑"),
        ("r", 8, 78, 43, IH, PANEL, "판 몸통"),
        ("r", t0, IH, t1, IH + G.TONGUE, "#90a4ae", "혀 20"),
    ], [
        (t0 - so, IH, t0, IH + TW, f"슬롯 끝 {so:g} (SEAT_OVER)", (20, 80)),
        (t1, IH, t1 + so, IH + TW, f"{so:g}", (40, -40)),
        (t0, IH + G.TONGUE, t1, IH + TW, f"혀 끝 들임 {G.TONGUE_RECESS:g} (TONGUE_RECESS)", (60, -70)),
    ], [
        "!판 윗변 ↔ 뚜껑 아랫면 = 0 (판 높이 = 안쪽 높이 86). 떠 보이는 것은 혀 둘레 두 가지 (아래)",
        f"① 슬롯 길이 = 혀 20 + {so:g} × 2 (SEAT_OVER, 규칙 3): 공구 Ø3이 슬롯 양 끝을 반원으로 남김 → 혀 네모 모서리가 들어가게 더 깎음.",
        "   위에서 보면 슬롯 끝이 공구 반원 (R 1.5) → 혀 모서리가 0.2씩 눌리며 끝까지 들어감 (틈 아님). 0이면 혀가 1.5 떠서 뚜껑이 뜸. 추천: 유지",
        f"② 혀 길이 {G.TONGUE:g} = 뚜껑 {TW:g} - {G.TONGUE_RECESS:g} (혀 끝이 뚜껑 바깥면보다 들어감): 판 높이 오차로 혀가 튀어나오지 않게.",
        "   0으로 하면 혀 끝이 뚜껑 윗면과 같은 높이 (판이 조금 길면 튀어나옴, 사포로 맞춤). 추천: 사용자 선택 (외관)",
    ], view=(8, 78, 43, IH + TW + 2)))
    # 03 귀 ↔ 노치 바닥
    z0 = G.Z_P3
    r = G.TOOL_REAL / 2
    zc = z0 + TP / 2
    arc = [(zc + r * math.cos(math.radians(a)), (IH - G.EAR_CUT) + r + r * math.sin(math.radians(a))) for a in range(180, 361, 10)]
    wall = [(z0 - 6, 66), (z0 - 6, IH), (zc - r, IH)] + arc + [(zc + r, IH), (z0 + TP + 6, IH), (z0 + TP + 6, 66)]
    out.append(render("03-ear-notch-bottom", "03 귀 ↔ 옆벽 노치 바닥: 노치가 귀보다 0.75 깊음 (SEAT_OVER)", "옆벽을 바깥에서 (Z 가로, 판3 노치)", [
        ("p", wall, CASE, ""),
        ("r", z0, ear_b, z0 + TP, IH, "#90a4ae", "귀 (판3)"),
        ("r", z0 - 6, IH, z0 + TP + 6, IH + TW, FOREX, "뚜껑"),
    ], [(zc - 0.15, IH - G.EAR_CUT, zc + 0.15, ear_b, f"반원 바닥 {so:g} 더 깎음", (90, 40)),
        (z0, ear_b, z0 + 0.25, ear_b + 0.25, "귀 모서리 0.2 눌림", (-80, -60)),
        (z0 + TP - 0.25, ear_b, z0 + TP, ear_b + 0.25, "0.2", (80, -60))], [
        "!상수 SEAT_OVER 0.75 · 자리: 옆벽 귀 노치 바닥 (받침판·판1+판2·판3 세 곳) — 틈이 아니라 공구 반원을 피하는 길이",
        f"노치 폭 = 공구 한 번 (실제 Ø{G.TOOL_REAL:g}) → 바닥이 반원. 반원을 0.75 더 내려 깎아, 귀 아랫변 높이에서 반원 폭이 2.6 → 귀 네모 모서리가 0.2씩 눌리며 앉음",
        "넣은 이유: 2026-12-12 보정 규칙 3 (도그본 대신). 시험 조각 B 노치 깊이 도면 10 → 실측 10.02. 분류: 가공 형상",
        "0으로: 반원 중심이 귀 아랫변보다 1.5 위 → 귀 모서리가 반원에 걸려 판이 1.5 떠서 뚜껑이 안 닫힘. 귀 아래 반원 안 빈 곳은 보이지 않음",
        "추천: 유지. 판 높이는 바닥 위에 앉은 판 아랫변이 정하고 귀는 노치에 들어가 뚜껑이 누름 (D 그림: 뚜껑 ↔ 귀 틈 0)",
    ], view=(z0 - 5, ear_b - 4, z0 + TP + 5, IH + TW + 0.5)))
    # 04 바닥 혀 끝
    b0, b1 = G.BOT_TX
    out.append(render("04-floor-tongue", "04 판 아래 혀 ↔ 바닥 슬롯: 혀 끝 0.2 들임, 슬롯 끝 0.75", "정면 단면 (판 아래 혀 → 바닥 슬롯)", [
        ("r", 8, -TW, b0 - so, 0, FOREX, "바닥"),
        ("r", b1 + so, -TW, 43, 0, FOREX, "바닥"),
        ("r", 8, 0, 43, 8, PANEL, "판 몸통"),
        ("r", b0, -G.TONGUE, b1, 0, "#90a4ae", "혀"),
    ], [(b0, -TW, b1, -G.TONGUE, f"혀 끝 {G.TONGUE_RECESS:g}"), (b0 - so, -TW, b0, 0, f"{so:g}"), (b1, -TW, b1 + so, 0, f"{so:g}")], [
        "!상수 TONGUE_RECESS 0.2 · SEAT_OVER 0.75 · 자리: 판1~3·받침판 아래 혀 ↔ 바닥 슬롯 (뚜껑과 같은 규칙)",
        "판 아랫변이 바닥 윗면에 앉음 (틈 0). 혀 끝은 바닥 아랫면보다 0.2 위 → 책상에 닿지 않음",
        "0으로: 혀 끝이 바닥 아랫면과 같음 (발 7이 있어 책상에는 안 닿음). 슬롯 끝 0.75는 02와 같은 이유",
        "추천: 혀 끝 0.2는 사용자 선택 (바닥은 안 보이는 면 → 0으로 해도 됨), 슬롯 끝 0.75 유지",
    ], view=(8, -TW - 1, 43, 8)))
    # 05 TFT 창
    lx0, lx1, ly0, ly1 = G.LCD_R
    m = G.TFT_WIN_M
    out.append(render("05-tft-window", "05 TFT 창 ↔ 화면 유리: 한쪽 0.2", "앞에서 (창 오른쪽 위 모서리 확대)", [
        ("r", lx1 - 8, ly1 - 8, lx1 + 3.5, ly1 + 6, CASE, ""),
        ("r", lx1 - 8, ly1 - 8, lx1 + m, ly1 + m, "white", ""),
        ("r", lx1 - 8, ly1 - 8, lx1, ly1, "#263238", ""),
        ("r", lx1 + m, ly1 - 8, lx1 + 3.5, ly1 + 6, CASE, "앞벽"),
    ], [(lx1, ly1 - 8, lx1 + m, ly1, f"{m:g}"), (lx1 - 8, ly1, lx1 + m, ly1 + m, f"{m:g}")], [
        f"!상수 TFT_WIN_M {m:g} · 자리: 앞벽 TFT 창 ↔ 화면 유리 {G.TFT_GLASS[1]:g} × {G.TFT_GLASS[0]:g} (창 실제 {G.TFT_GLASS[1] + 2 * m:.1f} × {G.TFT_GLASS[0] + 2 * m:.1f})",
        "넣은 이유: 2026-12-12 유리를 창에 넣을 자리 (유리 실측 오차·칼로 다듬은 모서리). 자를 선은 유리 크기 그대로 (규칙 4: 가공이 한쪽 0.2 키움)",
        "0으로: 유리가 창에 억지 끼움 → 유리 모서리·액정에 힘 (깨짐 위험), 유리 크기 실측 오차 ±0.1이면 안 들어감",
        "추천: 유지 (부품 실측 불확실 + 깨지는 부품). 실물 유리를 대 보고 줄일 수 있음",
    ], view=(lx1 - 8, ly1 - 8, lx1 + 3.5, ly1 + 6)))
    # 06 USB-C 구멍
    uw, ut = G.USB_HOLE
    pw, pt = G.PLUG_W, G.PLUG_T
    uy, uz = G.USB_Y, G.USB_Z
    gr = G.POCKET_GROW / 2
    out.append(render("06-usb-hole", "06 왼쪽 옆벽 USB-C 구멍 ↔ 앵글 플러그: 한쪽 0.2 (+ 가공 0.2)", "옆벽 바깥에서 (Z 가로, Y 세로)", [
        ("r", uz - 10, uy - 10, uz + 10, uy + 10, CASE, ""),
        ("r", uz - ut / 2 - gr, uy - uw / 2 - gr, uz + ut / 2 + gr, uy + uw / 2 + gr, "white", ""),
        ("r", uz - pt / 2, uy - pw / 2, uz + pt / 2, uy + pw / 2, "#ffcc80", "USB-C 플러그\n12.4 × 6.5"),
    ], [(uz + pt / 2, uy - 2, uz + ut / 2 + gr, uy + 2, f"{G.FIT_A:g} + 가공 {gr:g}")], [
        f"!상수 FIT_A {G.FIT_A:g} (USB_HOLE = 플러그 + 2 × 0.2) · 자리: 왼쪽 옆벽 구멍 (자를 선 {uw:.1f} × {ut:.1f}, 실제 약 {uw + 2 * gr:.1f} × {ut + 2 * gr:.1f})",
        "넣은 이유: 플러그 치수가 가정 값 (실측 전) → 한쪽 0.2. 구멍은 가공에서 한쪽 0.2 더 커짐 (POCKET_GROW 보정 안 함)",
        "0으로: 자를 선 = 플러그 → 실제 한쪽 0.2 틈 (가공 키움만 남음). 플러그 실측 후 실제 = 플러그 + 0.1쯤으로 줄일 수 있음",
        "추천: 플러그 실측 뒤 줄이기 (부품 실측 불확실). 지금은 유지",
    ]))
    # 07 판3 센서 창 (SHT45)
    s7 = G.SHT_WIN
    out.append(render("07-sensor-window", "07 판3 센서 창 ↔ 보드 공기 구멍: SHT45 □7 (구멍 약 5.5)", "뒤에서 (판3)", [
        ("r", -6, -6, 6, 6, PANEL, ""),
        ("r", -s7 / 2, -s7 / 2, s7 / 2, s7 / 2, "white", ""),
        ("r", -2.75, -2.75, 2.75, 2.75, "#2e7d32", "보드 구멍\n≈5.5"),
    ], [(2.75, -1, s7 / 2, 1, f"{(s7 - 5.5) / 2:g}")], [
        "!상수 SHT_WIN 7 (SEN68 팬 Ø21.5·Ø7·□8, ZE07 Ø12, SCD41 □10도 같은 생각) · 자리: 판3 창",
        "넣은 이유: 2026-12-05 사용자 \"그대로\" — 공기 길이 판 두께 3에 막히지 않게 (보드 구멍 실측 약 5.5 + 여유)",
        "0으로: 판 두께 3 벽이 구멍 가장자리를 가려 공기 흐름이 줄어듦 (측정 지연). 틈이 아니라 공기 길",
        "추천: 유지 (센서 성능). 분류: 기타 (공기 길)",
    ], view=(-6, -6, 6, 6)))
    # 08 WIRE_CLR 판1 앞
    rail = [p for p in G.PARTS if p[7] == "레인 5단"][0]
    zr = G.Z_P1 - rail[6]
    out.append(render("08-wire-clearance-p1", f"08 받침판 뒤 ↔ 판1 부품 앞: 선 여유 1.0 (+ 깊이 고정 {G.Z_P1 - G.Z_P1_NEED:.1f})", "측면 단면 (Z 가로 = 앞 → 뒤, 레인 높이)", [
        ("r", G.Z_PLATE_F, 40, G.Z_PLATE_B, 72, "#b39ddb", "받침판"),
        ("r", zr, rail[4], G.Z_P1, rail[5], "#bcaaa4", "레인 5단\n13.7"),
        ("r", G.Z_P1, 40, G.Z_P1 + TP, 72, PANEL, "판1"),
    ], [(G.Z_PLATE_B, 52, G.Z_PLATE_B + G.WIRE_CLR, 62, f"WIRE_CLR {G.WIRE_CLR:g}", (40, -120)),
        (G.Z_PLATE_B + G.WIRE_CLR, 52, zr, 62, f"깊이 고정 {zr - G.Z_PLATE_B - G.WIRE_CLR:.1f}", (60, 120))], [
        f"!상수 WIRE_CLR {G.WIRE_CLR:g} · 자리: 받침판 뒤 ({G.Z_PLATE_B:g}) ↔ 판1 부품 앞 끝 (가장 높은 레인 5단). 판1 Z = 받침판 뒤 + 1 + 레인 13.7",
        "넣은 이유: TFT 핀 납땜 선 (Ø1.1)이 받침판 뒤로 지나 판1으로 감 + 부품 위 납땜 돌기. 분류: 선 지나갈 자리",
        f"0으로: 바깥 깊이 -1. 선이 받침판과 레인 사이에 끼여 눌림. 깊이 고정 {zr - G.Z_PLATE_B - G.WIRE_CLR:.1f}: 위 덧판 2장을 빼서 생긴 여유를 v2 깊이 62.6으로 묶어 둠 (Z_P1_HOLD, 사용자 결정 대기)",
        "추천: WIRE_CLR 유지, 깊이 고정 0.7은 사용자 선택 (빼면 바깥 61.9)",
    ], view=(G.Z_PLATE_F - 1, 40, G.Z_P1 + TP + 1, 72)))
    # 09 판2 ↔ SEN68
    sen = [p for p in G.PARTS if p[7] == "SEN68"][0]
    zs = G.Z_P3 - sen[6]
    out.append(render("09-panel2-sen68", "09 판2 뒤 ↔ SEN68 면 B: 1.0 (판2–판3 23.3)", "측면 단면 (Z 가로, SEN68 높이)", [
        ("r", G.Z_P2, 0, G.Z_P2B, 60, PANEL, "판2"),
        ("r", zs, sen[4], G.Z_P3 - G.TAPE_T, sen[5], "#a5d6a7", "SEN68 21.3"),
        ("r", G.Z_P3 - G.TAPE_T, sen[4], G.Z_P3, sen[5], G.FOAM_COL, ""),
        ("r", G.Z_P3, 0, G.Z_P3 + TP, 60, PANEL, "판3"),
    ], [(G.Z_P2B, 20, zs, 36, f"WIRE_CLR {G.WIRE_CLR:g}")], [
        f"!상수 WIRE_CLR {G.WIRE_CLR:g} (GAP2 = SEN68 테이프 1 + 21.3 + 1) · 자리: 판2 뒷면 ↔ SEN68 면 B (커넥터 쪽)",
        "넣은 이유: SEN68 GH 커넥터·케이블이 면 B 쪽, 판2에 닿지 않게. 분류: 선 지나갈 자리",
        "0으로: 판2–판3 23.3 → 22.3, 바깥 깊이 -1. SEN68이 판2에 닿아 판2 테이프·납땜 돌기에 눌림, 커넥터 쪽 케이블 꺾임 자리 없음",
        "추천: 유지. 노랑 = 양면 테이프 1T (틈 아님)",
    ], view=(G.Z_P2 - 1, 0, G.Z_P3 + TP + 1, 60)))
    # 10 경첩 2 옆면 들임
    rec = G.EDGE_REC
    out.append(render("10-hinge2-recess", "10 경첩 2 테이프 ↔ 옆벽: 판 옆면 0.5 들임 - 테이프 0.3 = 0.2", "위에서 (X 가로, Z 세로 = 앞이 아래)", [
        ("r", -TW, G.Z_P2 - 2, 0, G.Z_P3 + TP + 2, CASE, "옆벽"),
        ("r", rec, G.Z_P2, 8, G.Z_P2B, PANEL, "판2"),
        ("r", rec, G.Z_P3, 8, G.Z_P3 + TP, PANEL, "판3"),
        ("r", rec - G.HINGE_TAPE_T, G.Z_P2B, rec, G.Z_P3, G.TAPE, ""),
        ("l", rec + 0.3, 41, 5, 41, "#8d6e63", False),
    ], [(0, 38, rec - G.HINGE_TAPE_T, 44, f"옆벽 ↔ 테이프 {rec - G.HINGE_TAPE_T:.1f}", (60, -60)),
        (rec - G.HINGE_TAPE_T, 30, rec, 34, "경첩 2 천 테이프 0.3 (갈색, 판2 → 판3 감김)", (60, 40))], [
        f"!상수 EDGE_REC {rec:g} · 자리: 판2·판3 왼쪽 옆면 (경첩 2 테이프 자리, Y {G.REC2_Y[0]:.1f}~{G.REC2_Y[1]:.1f})",
        "넣은 이유: 2026-12-12 사용자 \"옆면을 0.5mm 안쪽으로\" — 테이프 0.3이 판 바깥으로 안 나와 옆벽과 안 비빔. 분류: 조립 동작 (판 묶음을 내릴 때)",
        f"0으로: 테이프가 옆벽에 0.3 끼임 (틈 0이라 판 묶음이 안 들어감). 0.3으로 하면 테이프 바깥 = 옆벽 (비빔)",
        "추천: 유지 (틈 0과 같이 써야 하는 값)",
    ], view=(-TW - 0.5, G.Z_P2 - 1, 6, G.Z_P3 + TP + 1)))
    # 11 받침판 끼우는 길
    yb = G.PIN_SLOT[2]
    pin_lo = G._pin_row - G.HDR_HALF_W
    out.append(render("11-plate-path", "11 받침판 끼우는 길: 핀 ↔ 올린 홈 바닥 0.5, 시작 핀 끝 뒤 0.5", "측면 단면 (Z 가로, 받침판을 10 올려 당기는 중)", [
        ("r", G.Z_TFT_PCB, 70, G.Z_TFT_BACK, 86, "#66bb6a", "TFT\nPCB"),
        ("r", G.Z_TFT_BACK, pin_lo, G.Z_TFT_BACK + G.TFT_HDR_H, G._pin_row + G.HDR_HALF_W, "#424242", ""),
        ("r", G.Z_TFT_BACK + G.TFT_HDR_H, G._pin_row - 0.32, G.Z_PIN_B, G._pin_row + 0.32, "#ffb300", ""),
        ("r", G.Z_PLATE_F, 70, G.Z_PLATE_B, yb + G.PLATE_DROP, "#b39ddb", "받침판\n(+10)"),
        ("l", G.Z_PLATE_F, yb + G.PLATE_DROP, G.Z_PLATE_B, yb + G.PLATE_DROP, "#6a1b9a", False),
    ], [(G.Z_PLATE_F, yb + G.PLATE_DROP, G.Z_PLATE_B, pin_lo, f"PIN_SLOT_CLR {G.PIN_SLOT_CLR:g}")], [
        f"!상수 PIN_SLOT_CLR {G.PIN_SLOT_CLR:g} · 시작 여유 0.5 (plate_path_check) · 자리: 받침판 핀헤더 홈 바닥 (Y {yb:.2f}) ↔ 핀헤더 아래 끝",
        "넣은 이유: 2026-12-12 사용자 — 귀를 옆벽 위 끝에 걸쳐 당긴 뒤 10 내림. 분류: 조립 동작 (손으로 맞추는 위치 오차)",
        "0으로: 당길 때 핀·납땜 선이 홈 바닥 모서리에 닿음 (손 위치 오차 0이어야)",
        "추천: 유지 (PM 지시: 조립 경로 여유는 유지). 시작 쪽은 귀 뒤 ↔ 뚜껑 혀 0.15뿐 → 뚜껑 혀 12.0으로 옮기는 안 (결정 대기)",
    ], view=(0.5, 70, 11, 86)))
    # 12 판3 뒤 연장
    out.append(render("12-back-extension", "12 판3 뒤 ↔ 옆벽·바닥·뚜껑 끝: 3.5", "측면 단면 (Z 가로, 뒤 끝)", [
        ("r", G.Z_P3 - 4, IH, G.ID, IH + TW, FOREX, "뚜껑"),
        ("r", G.Z_P3 - 4, -TW, G.ID, 0, FOREX, "바닥"),
        ("r", G.Z_P3, 0, G.Z_P3 + TP, IH, PANEL, "판3"),
    ], [(G.Z_P3 + TP, 80, G.ID, 82, f"EXT {G.EXT:g}")], [
        f"!상수 EXT {G.EXT:g} · 자리: 판3 뒷면 ↔ 옆벽·바닥·뚜껑 뒤 끝",
        f"넣은 이유: 뚜껑·바닥 슬롯 (판3 혀) 뒤에 살 남김 (MIN_EDGE {G.MIN_EDGE:g} + 가공 0.5), 옆벽 노치 뒤 살. 분류: 기타 (판 강도)",
        "0으로: 슬롯이 판 끝에 열림 → 뚜껑·바닥 뒤 끝이 끊어짐, 노치 뒤 벽 없음. 3.0까지는 MIN_EDGE 지킴 (-0.5)",
        "추천: 유지 (줄이면 깊이 -0.5 정도만)",
    ], view=(G.Z_P3 - 6, 72, G.ID + 3, IH + TW + 1)))
    # 13 안쪽 높이
    zt = [p for p in G.PARTS if p[7] == "ZE07-CO"][0]
    out.append(render("13-inner-height", f"13 안쪽 높이 {IH:g}: TFT {G.TFT_L:g} 위·아래 {G.TFT_Y0:g}", "정면 (판·TFT 높이)", [
        ("r", 0, 0, IW, IH, "#f5f5f5", ""),
        ("r", G.TFT_X0, G.TFT_Y0, G.TFT_X0 + G.TFT_W, G.TFT_Y0 + G.TFT_L, "#66bb6a", "TFT 77"),
        ("r", zt[2], zt[4], zt[3], zt[5], "#a5d6a7", "ZE07 (판2)"),
        ("r", -TW, -TW, 0, IH + TW, CASE, ""), ("r", IW, -TW, IW + TW, IH + TW, CASE, ""),
        ("r", -TW, IH, IW + TW, IH + TW, FOREX, "뚜껑"), ("r", -TW, -TW, IW + TW, 0, FOREX, "바닥"),
    ], [(G.TFT_X0, G.TFT_Y0 + G.TFT_L, G.TFT_X0 + 6, IH, f"{IH - G.TFT_Y0 - G.TFT_L:g}"), (G.TFT_X0, 0, G.TFT_X0 + 6, G.TFT_Y0, f"{G.TFT_Y0:g}")], [
        f"!상수 IH {IH:g} (\"TFT 77 + 여유, 초안 4 유지\") · 자리: 바닥 윗면 ↔ 뚜껑 아랫면",
        f"TFT 위·아래 {G.TFT_Y0:g}씩. 판 위 가장 높은 부품: ZE07 위 끝 Y {zt[5]:g}, 귀 노치 깊이 {G.EAR_CUT:g}, 받침판 홈 깊이 {IH - G.PIN_SLOT[2]:.1f}",
        f"0으로 (TFT에 맞춰 77): 바깥 높이 -9 가능하나 ZE07 ({zt[5]:g})·경첩 테이프·받침판 홈 다시 배치 필요. 분류: 기타 (배치 여유)",
        "추천: 사용자 선택 (줄이려면 ZE07 아래로 · 높이 재계산, 별도 작업)",
    ]))
    for p in out:
        print("wrote", p)


if __name__ == "__main__":
    main()
