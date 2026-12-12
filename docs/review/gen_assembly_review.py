# -*- coding: utf-8 -*-
"""조립 검토 그림 3장 (2026-12-12 PM·사용자 질문).

실행: python docs/review/gen_assembly_review.py → docs/review/assembly/NN-이름.png
- 01 받침판 시작 자리 (지금 0.65 / 옆벽 뚜껑 혀 12.0으로 옮기면)
- 02 TFT 선 꽂는 길 (판 묶음과 받침판 사이, 레인 듀폰)
- 03 받침판 덧판 자리 (남은 아래 2장, 뺀 위 2장)
값은 gen_fold_case_draft.py 그대로, 그리기는 gen_clearance_review.render.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_clearance_review as R   # noqa: E402
from PIL import Image   # noqa: E402

G = R.G
OUT = os.path.join(HERE, "assembly")
R.OUT = OUT
CASE, PANEL, PLATE, TFTC, WIREC = R.CASE, R.PANEL, "#b39ddb", "#66bb6a", "#ef6c00"


def join(slug, parts):
    ims = [Image.open(p) for p in parts]
    w, h = sum(i.width for i in ims), max(i.height for i in ims)
    out = Image.new("RGB", (w, h), "white")
    x = 0
    for i in ims:
        out.paste(i, (x, 0))
        x += i.width
    path = os.path.join(OUT, slug + ".png")
    out.save(path)
    for p in parts:
        os.remove(p)
    return path


def plate_start(tag, lid_z0):
    IH, TP = G.IH, G.TP
    zp = G.Z_PIN_B
    zs = zp + 0.5                 # 받침판 앞면 (핀 끝 + 0.5)
    win = lid_z0 - TP - zp        # 받침판 앞면이 있을 수 있는 폭
    notch_bot = IH - G.EAR_CUT
    wall = [(0, 66), (0, IH), (G.Z_PLATE_F, IH), (G.Z_PLATE_F, notch_bot), (G.Z_PLATE_B, notch_bot), (G.Z_PLATE_B, IH),
            (lid_z0, IH), (lid_z0, IH + G.TW), (21.5, IH + G.TW), (21.5, IH), (24, IH), (24, 66)]
    pin_lo = G._pin_row - G.HDR_HALF_W
    shapes = [
        ("p", wall, CASE, "옆벽 (안쪽에서 봄)"),
        ("r", -G.TW, 66, 0, IH + G.TW, "#b0bec5", "앞벽"),
        ("r", G.Z_TFT_PCB, 66, G.Z_TFT_BACK, G.TFT_Y0 + G.TFT_L, TFTC, "TFT"),
        ("r", G.Z_TFT_BACK, pin_lo, G.Z_TFT_BACK + G.TFT_HDR_H, G._pin_row + G.HDR_HALF_W, "#424242", ""),
        ("r", G.Z_TFT_BACK + G.TFT_HDR_H, G._pin_row - 0.35, zp, G._pin_row + 0.35, "#ffb300", ""),
        ("r", zs, 70, zs + TP, IH + G.EAR_H, PLATE, "받침판\n(10 올림)"),
        ("r", zs, IH, zs + TP, IH + G.EAR_H, "#9575cd", "귀"),
        ("l", zp, 64, zp, IH + G.EAR_H + 1, "#c62828", True),
        ("l", lid_z0, 64, lid_z0, IH + G.EAR_H + 1, "#c62828", True),
    ]
    gaps = [(zp, IH + G.EAR_H - 1.2, zs, IH + G.EAR_H - 0.4, f"핀 끝 뒤 {zs - zp:.1f}", (-30, -40)),
            (zs + TP, IH + 0.6, lid_z0, IH + 1.4, f"귀 뒤 ↔ 혀 {lid_z0 - zs - TP:.2f}", (40, -60)),
            (zp, 65.0, lid_z0, 65.6, f"받침판 3 + 남는 폭 {win:.2f} = {lid_z0 - zp:.2f}", (30, 30))]
    lines = [f"!{tag}: 핀 끝 Z {zp:g} ~ 옆벽 뚜껑 혀 앞 끝 Z {lid_z0:g} = {lid_z0 - zp:.2f} 안에 받침판 3을 넣음 → 남는 폭 {win:.2f}",
             "왼쪽 = 앞 (Z →), 귀 아래 변을 옆벽 위 끝 (Y 86)에 얹은 시작 자리. 받침판이 핀 끝보다 앞이면 위에서 내릴 때 홈 아래 몸통이 핀에 걸림",
             f"귀 뒤가 혀 앞 끝을 넘으면 귀가 혀 위에 얹혀 (혀는 옆벽 위로 {G.TW:g} 나옴) 받침판이 기움",
             ("손으로 맞출 여유가 0.65뿐 (핀 쪽 0.5를 지키면 뒤 0.15) → 핀을 긁거나 귀가 혀에 걸리기 쉬움" if win < 1
              else "남는 폭 1.9: 핀 쪽 0.5 + 뒤 1.4 → 손으로 맞추기 쉬움. 혀 길이 21.5 - 12.0 = 9.5 (뚜껑 노치도 같이 줄임)")]
    return R.render(f"_ps_{tag}", f"받침판 시작 자리 ({tag})", "옆에서 (Z 가로 = 앞 → 뒤)", shapes, gaps, lines,
                    view=(-3.5, 64, 23, IH + G.EAR_H + 2))


def tft_wires():
    IH, TP = G.IH, G.TP
    pin_lo = G._pin_row - G.HDR_HALF_W
    lane_z0 = G.Z_P1 - G.LANE_STACK_H - 1.0   # 레인 띠 1.0 포함 (부품 높이 13.7)
    rail = [p for p in G.PARTS if p[7] == "레인 5단"][0]
    lane_z0 = G.Z_P1 - rail[6]
    mcu = [p for p in G.PARTS if p[7] == "NodeMCU-32S"][0]
    ams = [p for p in G.PARTS if p[7].startswith("AMS")][0]
    cap = [p for p in G.PARTS if p[7] == "1000µF 3.3V"][0]
    ly0, ly1 = G.LANE_YR["레인"]
    row = G.LANE_COLS["레인"][3]
    side = [
        ("r", -G.TW, 0, 0, IH, "#b0bec5", "앞벽"),
        ("r", G.Z_TFT_PCB, G.TFT_Y0, G.Z_TFT_BACK, G.TFT_Y0 + G.TFT_L, TFTC, "TFT"),
        ("r", G.Z_TFT_BACK, pin_lo, G.Z_TFT_BACK + G.TFT_HDR_H, G._pin_row + G.HDR_HALF_W, "#424242", ""),
        ("r", G.Z_PLATE_F, 0, G.Z_PLATE_B, G.PIN_SLOT[2], PLATE, "받침판"),
        ("l", G.Z_PLATE_F, G.PIN_SLOT[2], G.Z_PLATE_F, IH, "#6a1b9a", True),
        ("l", G.Z_PLATE_B, G.PIN_SLOT[2], G.Z_PLATE_B, IH, "#6a1b9a", True),
        ("r", G.Z_P1, 0, G.Z_P1 + TP, IH, PANEL, "판1"),
        ("r", G.Z_P1 + TP, 0, G.Z_P1 + 2 * TP, IH, "#90a4ae", "판2"),
        ("r", lane_z0, ly0, G.Z_P1, ly1, "#bcaaa4", "레인\n5단"),
        ("r", G.Z_P1 - mcu[6], mcu[4], G.Z_P1, mcu[5], "#9fa8da", "NodeMCU"),
        ("r", G.Z_P1 - ams[6], ams[4], G.Z_P1, ams[5], "#ef9a9a", "AMS"),
        ("p", [(G.Z_PIN_B, G._pin_row + 0.4), (13, 84), (15.5, 82), (16.5, 72), (16.5, 40), (17.2, mcu[5])], None, ""),
        ("l", G.Z_PIN_B, G._pin_row, 13, 84, WIREC, False), ("l", 13, 84, 16.5, 78, WIREC, False),
        ("l", 16.5, 78, 16.5, mcu[5] + 0.5, WIREC, False),
        ("l", 16.5, row, lane_z0, row, WIREC, False),
    ]
    side = [s for s in side if not (s[0] == "p" and s[2] is None)]
    gaps = [(G.Z_PLATE_B, 52, lane_z0, 56, f"받침판 ↔ 레인 {lane_z0 - G.Z_PLATE_B:.1f}", (-20, 150)),
            (G.Z_PLATE_B, ams[5], G.Z_P1, ams[5] + 0.8, f"위쪽 빈 곳 Y {ams[5]:.1f}~{IH:g} (깊이 Z {G.Z_P1 - G.Z_PLATE_B:.1f})", (40, -40))]
    p1 = R.render("_tw_side", "TFT 선 길 (옆에서 자름, X 약 20 = 레인)", "Z 가로 = 앞 → 뒤", side, gaps, [
        "!TFT 14가닥: 12가닥은 양 끝 납땜 (TFT 핀 · NodeMCU 핀), VCC·GND 2가닥만 듀폰 → 레인 칸 4 (X 방향으로 꽂음)",
        f"주황 = 선 묶음 (핀 끝 Z {G.Z_PIN_B:g} → 받침판 홈 위로 열린 곳 → 위쪽 빈 곳 → 판1 앞). 받침판 ↔ 판1 부품 앞 1.7 ~ 4",
        "듀폰 하우징 14는 판1 면을 따라 X로 누워 꽂힘 (Z로 세우지 않음) → 판1 앞 깊이 문제 없음",
        "판 묶음을 넣은 뒤 위에서 꽂으려면: 레인 오른쪽 X 38~49 × Z 8.4~23.8 주머니를 28 내려가 X 방향으로 밀어야 함 → 핀셋으로도 어려움",
    ], view=(-4, 0, 31, IH + 1))
    front = [
        ("r", 0, 0, G.IW, G.IH, "#eceff1", ""),
        ("r", mcu[2], mcu[4], mcu[3], mcu[5], "#9fa8da", "NodeMCU-32S"),
        ("r", cap[2], 37.3, cap[3], 54.8, "#ffcdd2", "캡"), ("r", cap[2], cap[4], cap[3], cap[5], "#ffcdd2", "캡"),
        ("r", rail[2], ly0, rail[3], ly1, "#bcaaa4", "레인"),
        ("r", ams[2], ams[4], ams[3], ams[5], "#ef9a9a", "AMS1117"),
        ("r", G.LANE_ENT_X, row - 1.27, G.LANE_X_END, row + 1.27, "#263238", ""),
        ("r", G.HOLE_XC - 1, G.HOLE_Y[0], G.HOLE_XC + 1, G.HOLE_Y[1], "white", ""),
        ("l", G.PIN_SLOT[0], G.PIN_SLOT[2], G.PIN_SLOT[1], G.PIN_SLOT[2], "#6a1b9a", True),
        ("l", G.PIN_SLOT[0], G.PIN_SLOT[2], G.PIN_SLOT[0], IH, "#6a1b9a", True),
        ("l", G.PIN_SLOT[1], G.PIN_SLOT[2], G.PIN_SLOT[1], IH, "#6a1b9a", True),
        ("l", 9, G._pin_row, 42, G._pin_row, "#ffb300", False),
        ("l", 30, G._pin_row, 44, 72, WIREC, False), ("l", 44, 72, 44, row, WIREC, False), ("l", 44, row, G.LANE_X_END, row, WIREC, False),
        ("l", 20, G._pin_row, 20, 76, WIREC, False), ("l", 20, 76, 45.5, 72, WIREC, False), ("l", 45.5, 72, 45.5, mcu[5], WIREC, False),
    ]
    p2 = R.render("_tw_front", "판1 앞면 (앞에서, 받침판·TFT 뺀 상태)", "X 가로, Y 세로", front,
                  [(G.LANE_X_END, row - 4, 49, row - 3.4, "듀폰 꽂는 손 자리 X 38~49", (10, -120))], [
        "!추천: 판 묶음을 넣기 전에 (상자 밖에서) 듀폰 2가닥을 레인 칸 4에 꽂고 → 판 묶음을 내림. 선 여유는 위쪽 빈 곳에",
        "검은 막대 = 꽂힌 TFT VCC·GND 듀폰 (X 24.1 → 38.1), 보라 점선 = 받침판 핀헤더 홈, 노랑 = TFT 핀 줄 (Y 79.3)",
        "다른 안: ① 뚜껑 열고 위에서 꽂기 = 어려움 (위 줄) ② TFT용 핀헤더를 판1 위 끝으로 옮겨 위에서 꽂기 = 레인·AMS 다시 배치",
        "선 길이: 판 묶음을 상자 밖으로 꺼내 BOOT/EN을 누를 만큼 여유 (DEC-HW-13, 실측 필요)",
    ], view=(-1, 0, G.IW + 1, G.IH + 1))
    return join("02-tft-wire-path", [p1, p2])


def doublers():
    IH, IW = G.IH, G.IW
    outline = [(p[0], p[1]) for p in G.plate_outline()]
    shapes = [("p", outline, "#d1c4e9", "")]
    for (x0, x1, y0, y1) in G.DBL_RECTS:
        shapes.append(("r", x0, y0, x1, y1, "#ffe082", "덧판"))
    for hx, hy in G.TFT_HOLES:
        keep = (hx, hy) in G.PLATE_HOLES
        if not keep:
            d = G.DBL_W / 2
            for a, b, c, e in ((hx - d, hy - d, hx + d, hy - d), (hx + d, hy - d, hx + d, hy + d), (hx + d, hy + d, hx - d, hy + d), (hx - d, hy + d, hx - d, hy - d)):
                shapes.append(("l", a, b, c, e, "#c62828", True))
        shapes.append(("c", hx, hy, G.INS_HOLE / 2, "white" if keep else "#ffcdd2", ""))
    gaps = [(hx - 0.3, hy - 0.3, hx + 0.3, hy + 0.3, "뺀 위 덧판·구멍 (홈 18.5와 겹침)", (40 if hx > IW / 2 else -40, -40))
            for hx, hy in G.TFT_HOLES if (hx, hy) not in G.PLATE_HOLES]
    p = R.render("03-plate-doublers", "받침판 덧판: 남은 아래 2장 · 뺀 위 2장", "앞에서 봄 (덧판은 뒷면에 붙음, 좌우 대칭)", shapes, gaps, [
        f"!덧판 = 인서트 (M3 열 압입) 자리를 두껍게 하는 {G.DBL_W:g} × {G.DBL_W:g} 포맥스 조각, 받침판 뒷면에 접착 (구멍 Ø{G.INS_HOLE:g} 같이)",
        f"보라 = 받침판 (가운데 위 = 핀헤더 홈, 바닥 Y {G.PIN_SLOT[2]:.1f}), 노랑 = 남은 아래 2장, 빨강 점선 = 뺀 위 2장 (홈 18.5와 겹침, 2026-12-12)",
        "지금 쓰는지: 안 씀. TFT는 양면 테이프로 앞벽에 붙고, 인서트는 \"선택\" (나중에 TFT를 볼트로 바꿀 때만)",
        "→ 인서트를 안 쓰면 덧판·구멍 모두 필요 없음. 빼면 원판 조각 -4 (두 벌). 깊이는 레인 5단이 정해 그대로 (NodeMCU 앞만 +3)",
    ], view=(-4, -4, IW + 4, IH + 1))
    return p


def tft_jumper():
    """04: TFT 핀헤더에 듀폰 점퍼 (사용자 실측 PCB 뒤 약 20)."""
    IH, TP = G.IH, G.TP
    zj = G.Z_TFT_BACK + G.JUMPER_Z
    tip = G.Z_TFT_BACK + G.TFT_HDR_H + G.PIN_FULL
    hy0, hy1 = G._pin_row - G.DUPONT_W / 2, G._pin_row + G.DUPONT_W / 2
    plastic_b = G.Z_TFT_BACK + G.TFT_HDR_H
    rail = [p for p in G.PARTS if p[7] == "레인 5단"][0]
    ams = [p for p in G.PARTS if p[7].startswith("AMS")][0]
    cap = [p for p in G.PARTS if p[7] == "1000µF 3.3V"][0]
    up = 14.0   # 판 묶음이 내려오는 중 (최종보다 위)
    shapes = [
        ("r", -G.TW, 40, 0, IH + G.TW, "#b0bec5", "앞벽"),
        ("r", G.Z_TFT_PCB, 40, G.Z_TFT_BACK, G.TFT_Y0 + G.TFT_L, TFTC, "TFT"),
        ("r", G.Z_TFT_BACK, G._pin_row - G.HDR_HALF_W, plastic_b, G._pin_row + G.HDR_HALF_W, "#424242", ""),
        ("r", G.Z_PLATE_F, 40, G.Z_PLATE_B, G.PIN_SLOT[2], PLATE, "받침판"),
        ("l", G.Z_PLATE_F, G.PIN_SLOT[2], G.Z_PLATE_F, IH, "#6a1b9a", True),
        ("l", G.Z_PLATE_B, G.PIN_SLOT[2], G.Z_PLATE_B, IH, "#6a1b9a", True),
        ("r", plastic_b, hy0, plastic_b + G.DUPONT_L, hy1, "#263238", "듀폰 14"),
        ("r", plastic_b + G.DUPONT_L, hy0 + 0.6, zj, hy1 - 0.6, WIREC, ""),
        ("l", G.Z_P1 - rail[6], rail[5] + up, G.Z_P1, rail[5] + up, "#8d6e63", True),
        ("l", G.Z_P1 - rail[6], rail[4] + up, G.Z_P1 - rail[6], rail[5] + up, "#8d6e63", True),
        ("l", G.Z_P1 - cap[6], cap[5] + up, G.Z_P1, cap[5] + up, "#c62828", True),
        ("l", G.Z_P1 - cap[6], cap[4] + up, G.Z_P1 - cap[6], cap[5] + up, "#c62828", True),
        ("r", G.Z_P1 - rail[6], rail[4], G.Z_P1, rail[5], "#bcaaa4", "레인"),
        ("r", G.Z_P1 - ams[6], ams[4], G.Z_P1, ams[5], "#ef9a9a", "AMS"),
        ("r", G.Z_P1, 40, G.Z_P1 + TP, IH, PANEL, "판1"),
        ("r", -G.TW, IH, 30, IH + G.TW, "#eceff1", "뚜껑"),
    ]
    gaps = [(zj, hy0, G.Z_P1, hy1, f"판1 앞면까지 {G.Z_P1 - zj:.1f}", (40, -50)),
            (G.Z_P1 - rail[6], hy1 + 0.2, G.Z_PLATE_B + 12.7, hy1 + 0.6, "판 묶음 내릴 때 레인·캡이 점퍼 띠를 지남", (-30, -90)),
            (tip, hy0 - 1.2, G.Z_P1, hy0 - 0.8, f"묶음 뒤에 꽂을 자리 {G.Z_P1 - tip:.1f} < 하우징 14", (20, 60))]
    return R.render("04-tft-jumper", f"TFT 핀헤더에 듀폰 점퍼 (사용자 실측: PCB 뒤 약 {G.JUMPER_Z:g} → Z {zj:.1f})", "옆에서 (Z 가로 = 앞 → 뒤, X 약 20)", shapes, gaps, [
        f"!지금 설계는 점퍼 안 씀: 핀을 헤더 위 2만 남기고 선 납땜 (DEC-HW-11) → 핀 끝 Z {G.Z_PIN_B:g}, 아래 문제 없음",
        f"점퍼를 쓰면 (긴 핀 {G.PIN_FULL:g} 3), 핀 끝 Z {tip:.1f}): 최종 자리는 들어감 (판1 앞면까지 1.2, 하우징 위 Y {hy1:.1f} < 뚜껑 86, 판1 부품은 Y 74.5 아래)",
        "그러나 조립이 안 됨: ① 받침판을 긴 핀 뒤에서 걸치면 귀가 옆벽 뚜껑 혀 (10.75)에 걸림 ② 점퍼를 먼저 꽂으면 판 묶음의",
        f"   레인·캡·AMS·NodeMCU가 내려오며 점퍼 띠를 지남 (점선) ③ 묶음 뒤에 꽂으면 자리 {G.Z_P1 - tip:.1f} < 하우징 14 ④ 14핀 하우징 35.6 > 받침판 홈 34.8",
        "해결안: 납땜 유지 (추천) / 직각 듀폰 (약 9, 실측): 혀 14.7 뒤로 + 홈 넓힘 + 묶음 뒤에 꽂기 / 일자 점퍼: 깊이 +2.3 이상",
    ], view=(-4, 40, 30, IH + G.TW + 1))


def jumper_option(slug, title, z_p1, notch, lines):
    """점퍼 안: z_p1 = 판1 앞면 Z, notch = 판1+판2 위 따냄 (Y 아래 끝) 또는 None. 점퍼를 꽂는 순간 (하우징이 핀 끝에서 시작)."""
    IH, TP = G.IH, G.TP
    tip = G.Z_TFT_BACK + G.TFT_HDR_H + G.PIN_FULL
    hy0, hy1 = G._pin_row - G.DUPONT_W / 2, G._pin_row + G.DUPONT_W / 2
    plastic_b = G.Z_TFT_BACK + G.TFT_HDR_H
    rail = [p for p in G.PARTS if p[7] == "레인 5단"][0]
    ams = [p for p in G.PARTS if p[7].startswith("AMS")][0]
    ze = [p for p in G.PARTS if p[7] == "ZE07-CO"][0]
    ztop = 75.5 if notch else ze[5]
    shapes = [
        ("r", -G.TW, 40, 0, IH + G.TW, "#b0bec5", "앞벽"),
        ("r", G.Z_TFT_PCB, 40, G.Z_TFT_BACK, G.TFT_Y0 + G.TFT_L, TFTC, "TFT"),
        ("r", G.Z_TFT_BACK, G._pin_row - G.HDR_HALF_W, plastic_b, G._pin_row + G.HDR_HALF_W, "#424242", ""),
        ("r", plastic_b, G._pin_row - 0.32, tip, G._pin_row + 0.32, "#ffb300", ""),
        ("r", G.Z_PLATE_F, 40, G.Z_PLATE_B, G.PIN_SLOT[2], PLATE, "받침판"),
        ("r", tip, hy0, tip + G.DUPONT_L, hy1, "#263238", "듀폰 (꽂기 시작)"),
        ("l", tip + G.DUPONT_L, G._pin_row, tip + G.DUPONT_L + 2, G._pin_row, WIREC, False),
        ("l", tip + G.DUPONT_L + 2, G._pin_row, tip + G.DUPONT_L + 3, IH - 1, WIREC, False),
        ("r", z_p1 - rail[6], rail[4], z_p1, rail[5], "#bcaaa4", "레인"),
        ("r", z_p1 - ams[6], ams[4], z_p1, ams[5], "#ef9a9a", "AMS"),
        ("r", z_p1, 40, z_p1 + TP, notch or IH, PANEL, "판1"),
        ("r", z_p1 + TP, 40, z_p1 + 2 * TP, notch or IH, "#90a4ae", "판2"),
        ("r", z_p1 + 2 * TP, max(40, ztop - (ze[5] - ze[4])), z_p1 + 2 * TP + ze[6], ztop, "#a5d6a7", "ZE07" + (" (내림)" if notch else "")),
        ("r", -G.TW, IH, z_p1 + 2 * TP + 6, IH + G.TW, "#eceff1", "뚜껑"),
    ]
    if notch:
        shapes += [("l", z_p1, notch, z_p1, IH, PANEL, True), ("l", z_p1 + 2 * TP, notch, z_p1 + 2 * TP, IH, PANEL, True)]
    room = (z_p1 + (2 * TP if notch else 0)) - tip
    gaps = [(tip, hy1 + 0.3, tip + room, hy1 + 0.8, f"꽂을 자리 {room:.1f} (하우징 {G.DUPONT_L:g} + 선 꺾임)", (30, -70))]
    return R.render(slug, title, "옆에서 (Z 가로 = 앞 → 뒤, X 약 20)", shapes, gaps, lines,
                    view=(-4, 40, z_p1 + 2 * TP + ze[6] + 1, IH + G.TW + 1))


def jumper_sweep():
    """07: 점퍼를 먼저 꽂고 판 묶음을 내릴 때 판1 부품이 점퍼 띠를 지나는지 (옆에서 본 투영, 최종 + 내려오는 중)."""
    IH, TP = G.IH, G.TP
    zj = G.Z_TFT_BACK + G.JUMPER_Z
    hy0, hy1 = G._pin_row - G.DUPONT_W / 2, G._pin_row + G.DUPONT_W / 2
    plastic_b = G.Z_TFT_BACK + G.TFT_HDR_H
    hx0, hx1 = G.TFT_X0 + G.TFT_W / 2 - 7 * G.DUPONT_W, G.TFT_X0 + G.TFT_W / 2 + 7 * G.DUPONT_W
    parts = [p for p in G.PARTS if p[0] == "P1" and p[2] < hx1 and hx0 < p[3]]
    cols = {"NodeMCU-32S": "#9fa8da", "레인 5단": "#bcaaa4", "분압": "#ffab91", "1000µF 5V": "#ffcdd2", "1000µF 3.3V": "#ffcdd2"}
    shapes = [
        ("r", -G.TW, 0, 0, IH + G.TW, "#b0bec5", "앞벽"),
        ("r", G.Z_TFT_PCB, G.TFT_Y0, G.Z_TFT_BACK, G.TFT_Y0 + G.TFT_L, TFTC, "TFT"),
        ("r", G.Z_PLATE_F, 0, G.Z_PLATE_B, G.PIN_SLOT[2], PLATE, "받침판"),
        ("r", G.Z_TFT_BACK, G._pin_row - G.HDR_HALF_W, plastic_b, G._pin_row + G.HDR_HALF_W, "#424242", ""),
        ("r", plastic_b, hy0, plastic_b + G.DUPONT_L, hy1, "#263238", ""),
        ("r", plastic_b + G.DUPONT_L, hy0 + 0.6, zj, hy1 - 0.6, WIREC, ""),
        ("r", G.Z_P1, 0, G.Z_P1 + TP, IH, PANEL, "판1"),
    ]
    up = 12.0   # 내려오는 중 (최종보다 위)
    gaps, rows = [], []
    for p in sorted(parts, key=lambda q: -q[5]):
        z0, nm = G.Z_P1 - p[6], p[7]
        shapes.append(("r", z0, p[4], G.Z_P1, p[5], cols.get(nm, "#ef9a9a"), nm.replace(" (세움)", "")))
        lo, hi = hy0 - p[5], hy1 - p[4]     # 이 만큼 위에 있을 때 띠와 겹침
        if z0 < zj and lo <= up <= hi:
            for a, b, c, d in ((z0, p[4] + up, G.Z_P1, p[4] + up), (z0, p[5] + up, G.Z_P1, p[5] + up), (z0, p[4] + up, z0, p[5] + up)):
                shapes.append(("l", a, b, c, d, "#c62828", True))
        hit = z0 < zj
        rows.append(f"{nm.replace(' (세움)', '')}: 앞 끝 Z {z0:.1f}" + (f" < {zj:.1f} → 최종보다 {max(0, lo):.0f}~{hi:.0f} 위일 때 부딪힘" if hit else " → 안 닿음"))
        if hit and lo <= up <= hi:
            gaps.append((max(z0, plastic_b), max(hy0, p[4] + up), min(zj, G.Z_P1), min(hy1, p[5] + up), f"{nm.replace(' (세움)', '')} ({up:g} 위) ↔ 점퍼", (60, 40 + 40 * len(gaps))))
    return R.render("07-jumper-bundle-sweep", f"점퍼를 먼저 꽂으면: 판 묶음을 내릴 때 판1 부품 ↔ TFT 점퍼 (Y {hy0:.1f}~{hy1:.1f}, Z {plastic_b:.1f}~{zj:.1f})",
                    f"옆에서 본 투영 (점퍼 X {hx0:.1f}~{hx1:.1f} 안 부품), 칠 = 최종 자리", shapes, gaps, [
        f"!PCB 뒷면 Z {G.Z_TFT_BACK:g} ↔ 판1 앞면 {G.Z_P1:g} = {G.Z_P1 - G.Z_TFT_BACK:.1f} ≥ 점퍼 {G.JUMPER_Z:g} → 다 끼운 뒤에는 들어감 (판1까지 {G.Z_P1 - zj:.1f})",
        "그러나 판 묶음은 위에서 내려옴 → 판1 부품은 모두 점퍼 높이를 지나감 (빨강 점선 = 12 위에서 부딪히는 것):",
        *("   " + r for r in rows),
        "→ 점퍼는 판 묶음을 넣은 뒤에 꽂아야 함. 그때 꽂을 자리 = 핀 끝 ↔ 판1 앞면 12.7 < 하우징 14 + 선 꺾임 → 점퍼 안 A (깊이)·B (따냄) 참고",
    ], view=(-4, 34, G.Z_P1 + TP + 1, IH + G.TW + 1))


# 판1 다시 배치 후보 (2026-12-12 사용자 제안 검토, 반영 전): (이름, X0, X1, Y0, Y1, 높이 Z, 색)
LIFT = G.IH + G.TW + 0.5 - (G.IH - G.EAR_H)        # 귀가 옆벽 뚜껑 혀 (위로 TW) 위를 지나는 높이 = 13.5
JY0 = G._pin_row - G.DUPONT_W / 2                      # 점퍼 띠 아래 78.0
TOP_MAX = JY0 - LIFT - 0.5                              # 점퍼 X 안 부품 위 끝 한계 64.0
JX0, JX1 = G.TFT_X0 + G.TFT_W / 2 - 7 * G.DUPONT_W, G.TFT_X0 + G.TFT_W / 2 + 7 * G.DUPONT_W
_d = 7.2   # 레인 묶음 (레인·AMS·듀폰) 내림
RELAYOUT = [("NodeMCU-32S", 0.5, 50.5, 11.0, 37.0, 6.0, "#9fa8da"),
            ("1000µF 5V", 0.5, 10.8, 38.0, 55.5, 11.3, "#ffcdd2"),
            ("레인 5단", 14.0, 24.1, 49.13 - _d, 65.57 - _d, 13.7, "#bcaaa4"),
            ("듀폰 (레인)", 24.1, 38.1, 49.73 - _d, 62.4 - _d, 13.7, "#455a64"),
            ("AMS1117", 25.1, 37.6, 62.93 - _d, 70.7 - _d, 8.96, "#ef9a9a"),
            ("1000µF 3.3V", 38.5, 48.8, 46.5, 64.0, 11.3, "#ffcdd2"),
            ("분압 (세로)", 0.3, 7.3, 58.0, 71.5, 4.0, "#ffab91")]


def relayout_front():
    IH, IW = G.IH, G.IW
    shapes = [("r", 0, 0, IW, IH, "#eceff1", ""),
              ("r", G.HOLE_XC - 1, G.HOLE_Y[0], G.HOLE_XC + 1, G.HOLE_Y[1], "white", ""),
              ("r", G.HOLE_XC - 1, G.HOLE_B_Y[0], G.HOLE_XC + 1, G.HOLE_B_Y[1], "white", "")]
    for kp in G.KEEP:
        x0, x1, y0, y1 = kp[1:5]
        for a, b, c, d in ((x0, y0, x1, y0), (x1, y0, x1, y1), (x1, y1, x0, y1), (x0, y1, x0, y0)):
            shapes.append(("l", a, b, c, d, "#1565c0", True))
    bad = []
    for nm, x0, x1, y0, y1, h, col in RELAYOUT:
        shapes.append(("r", x0, y0, x1, y1, col, nm))
        if x0 < JX1 and JX0 < x1 and G.Z_P1 - h < G.Z_TFT_BACK + G.JUMPER_Z and y1 > TOP_MAX + 1e-6:
            bad.append(nm)
    shapes += [("l", JX0, 0, JX0, IH, "#c62828", True), ("l", JX1, 0, JX1, IH, "#c62828", True),
               ("l", 0, TOP_MAX, IW, TOP_MAX, "#c62828", True),
               ("r", JX0, JY0, JX1, G._pin_row + G.DUPONT_W / 2, "#263238", "TFT 점퍼 띠 (받침판 앞)")]
    return R.render("08-p1-relayout", f"판1 다시 배치 후보: 점퍼 X {JX0:.1f}~{JX1:.1f} 안 부품은 위 끝 Y {TOP_MAX:.1f} 이하",
                    "앞에서 (판1 앞면), 빨강 점선 = 점퍼 X 범위·높이 한계, 파랑 점선 = 안테나 위 비움", shapes, [], [
        f"!조건 (09의 뒤에서 내려 앞으로 미는 길): 점퍼 X 범위 안 부품 위 끝 ≤ 점퍼 아래 {JY0:.1f} - 들어 올림 {LIFT:.1f} - 0.5 = {TOP_MAX:.1f}" + (f" → 넘는 것: {', '.join(bad)}" if bad else " → 모두 지킴"),
        f"레인·AMS1117·레인 듀폰을 한 덩어리로 {_d:g} 내림 (AMS 위 {70.7 - _d:.1f}), 1000µF 5V는 왼쪽 아래, 3.3V는 오른쪽",
        "   3.3V 캡은 안테나 위 비움과 0.5, 경첩 1 테이프 자리 (X 46~49, Y 57~)와 겹침 → 빠듯",
        "분압은 세워 왼쪽 띠 X 0.3~7.3 (점퍼 X 밖 → 높이 제한 없음). 남는 곳: 왼쪽 X 7.8~13.5 × Y 56~76 (위 64까지만 씀)",
        "사용자 안 (1000µF를 레인 위·아래로): 위쪽 캡이 64를 넘어 부딪힘 → 레인 옆·아래로",
        "배선: 레인 7.2 내림 → ZE07·QT② 선 (경첩 1 따냄 Y 56.5~76 → 레인) 약 7 길어짐, NodeMCU ↔ 레인은 짧아짐",
    ], view=(-1, 0, IW + 1, IH + 1))


def back_forward_path():
    IH, TP = G.IH, G.TP
    zj = G.Z_TFT_BACK + G.JUMPER_Z
    plastic_b = G.Z_TFT_BACK + G.TFT_HDR_H
    mins = min(G.Z_P1 - h for _n, *_r, h, _c in RELAYOUT)
    back = round(zj + 0.5 - mins, 1)
    shapes = [("r", -G.TW, 0, 0, IH + G.TW, "#b0bec5", "앞벽"),
              ("r", G.Z_TFT_PCB, G.TFT_Y0, G.Z_TFT_BACK, G.TFT_Y0 + G.TFT_L, TFTC, "TFT"),
              ("r", G.Z_PLATE_F, 0, G.Z_PLATE_B, G.PIN_SLOT[2], PLATE, "받침판"),
              ("r", plastic_b, JY0, zj, G._pin_row + G.DUPONT_W / 2, "#263238", ""),
              ("r", 0, IH - 1, G.ID, IH, CASE, ""),]
    for z0, z1 in G.FJ_SIDE_LID:
        shapes.append(("r", z0, IH, z1, IH + G.TW, CASE, ""))
    for k, (dz, dy, col) in enumerate(((back, LIFT, "#1565c0"), (0, LIFT, "#ef6c00"))):
        zp = G.Z_P1 + dz
        for a, b, c, d in ((zp, dy, zp, IH + dy), (zp + 2 * TP, dy, zp + 2 * TP, IH + dy)):
            shapes.append(("l", a, b, c, d, col, True))
        shapes.append(("l", zp, IH - G.EAR_H + dy, zp + 2 * TP, IH - G.EAR_H + dy, col, False))
        for nm, x0, x1, y0, y1, h, _c in RELAYOUT:
            if x0 < JX1 and JX0 < x1:
                for a, b, c, d in ((zp - h, y0 + dy, zp, y0 + dy), (zp - h, y1 + dy, zp, y1 + dy), (zp - h, y0 + dy, zp - h, y1 + dy)):
                    shapes.append(("l", a, b, c, d, col, True))
    for nm, x0, x1, y0, y1, h, col in RELAYOUT:
        if x0 < JX1 and JX0 < x1:
            shapes.append(("r", G.Z_P1 - h, y0, G.Z_P1, y1, col, ""))
    shapes.append(("r", G.Z_P1, 0, G.Z_P1 + 2 * TP, IH, PANEL, "판1+2"))
    gaps = [(zj, JY0 - 1.0, mins + back, JY0 - 0.5, f"① 뒤로 {back:g} 물려 내림: 부품 앞 ↔ 점퍼 끝 0.5", (-60, 150)),
            (G.Z_P1, IH + G.TW, G.Z_P1 + 2 * TP, IH - G.EAR_H + LIFT, f"② {LIFT:g} 위에서 앞으로: 귀 ↔ 옆벽 뚜껑 혀 0.5", (120, 10)),
            (mins, TOP_MAX + LIFT, G.Z_P1, JY0, f"부품 위 끝 + {LIFT:g} ↔ 점퍼 아래 0.5", (150, 60))]
    return R.render("09-back-forward-path", f"점퍼를 먼저 꽂고 판 묶음 넣기: 뒤에서 내림 → {LIFT:g} 위에서 앞으로 → 내림",
                    "옆에서 투영 (Z 가로), 파랑 = ① 뒤로 물린 자리, 주황 = ② 앞으로 민 자리, 칠 = ③ 최종", shapes, gaps, [
        f"!① 판 묶음을 {back:g} 뒤로 물려 내림 (판3은 상자 뒤로 {back:g} 나옴, 뒷벽 없음) → 귀 아래 변이 옆벽 뚜껑 혀 위 0.5 ({IH + G.TW + 0.5:g})에서 멈춤",
        f"② 그 높이로 앞으로 {back:g} 밂: 귀는 혀 위를, 부품은 점퍼 아래를 지남 (부품 위 끝 ≤ {TOP_MAX:.1f}일 때)  ③ {LIFT:g} 내려 귀 → 노치, 혀 → 바닥 슬롯",
        "점퍼 X 밖 부품 (왼쪽 띠 X < 7.7, 오른쪽 X > 43.3)은 높이 제한 없음. 앞 끝 Z ≥ 22.6 (판1에서 1.2 이하)인 부품도 없음",
        f"여유는 모두 0.5 → 손으로는 빠듯 (시험 필요). 점퍼 선은 판 묶음과 같이 움직이므로 선 여유 {back + LIFT:.0f} 정도 더",
        "점퍼 하우징을 젖히기: 하우징은 핀에 꽂혀 단단해 안 젖혀짐. 기울여 넣기: 귀가 옆벽 노치·혀에 걸려 같은 높이 제한이 생김",
    ], view=(-4, 44, G.Z_P1 + back + 2 * TP + 2, IH + LIFT + 4))


def _p12_base(o=0.0, label=""):
    """판1 (= 판2 외곽) 정면 바깥선 조각: 몸통 (위 컷아웃·선 컷아웃·아래 테이프 자리 흰색) + 걸림 탭 13.5. 반영 뒤 (2026-12-12)."""
    IW, IH, n = G.IW, G.IH, G.P12_NOTCH
    eh = G.EAR_H_P12
    sh = [("r", o, 0, o + IW, IH, "#eceff1", label), ("r", o + n[0], n[2], o + n[1], IH, "white", ""),
          ("r", o + IW - G.HOLE_W, G.HOLE_Y[0], o + IW, G.HOLE_Y[1], "white", ""),
          ("r", o + IW - G.HOLE_W, G.HOLE_B_Y[0], o + IW, G.HOLE_B_Y[1], "white", ""),
          ("r", o - G.EAR_W, IH - eh, o, IH, "#90a4ae", ""), ("r", o + IW, IH - eh, o + IW + G.EAR_W, IH, "#90a4ae", "")]
    k = G.KEEP[0]
    for a, b, c, d in ((k[1], k[3], k[2], k[3]), (k[1], k[4], k[2], k[4]), (k[1], k[3], k[1], k[4])):
        sh.append(("l", o + a, b, o + c, d, "#1565c0", True))
    return sh


def ze07_notch():
    """10 (반영 뒤): 판2 ZE07 = SEN68 위 끝까지 내림 + 정면 X 오른쪽 (QT② 플러그 피함). 정면 투영 (판2–판3 사이)."""
    n = G.P12_NOTCH
    ze = [q for q in G.PARTS if q[7] == "ZE07-CO"][0]
    qx0, qx1, qy0, qy1 = G.QT2_PLUG
    sen = [q for q in G.PARTS if q[7] == "SEN68"][0]
    shapes = [("r", 0, 0, G.IW, G.IH, "#eceff1", ""), ("r", n[0], n[2], n[1], G.IH, "white", ""),
              ("r", ze[2], ze[4], ze[3], ze[5], "#c5e1a5", "")]
    for q in G.PARTS:
        if q[0] == "P3" and q[7] != "SHT45":
            shapes.append(("r", q[2], q[4], q[3], q[5], "#80cbc4" if q[7] == "SEN68" else "#b2dfdb", q[7].replace("SEN6x 브레이크아웃", "SHT45 + 브레이크아웃") + " (판3)"))
    shapes += [("r", qx0, qy0, qx1, qy1, "#ffcc80", "QT②"),
               ("l", qx0, qy1 + G.QT_PLUG_L, qx1, qy1 + G.QT_PLUG_L, "#e65100", True), ("l", qx0, qy1, qx0, qy1 + G.QT_PLUG_L, "#e65100", True),
               ("l", qx1, qy1, qx1, qy1 + G.QT_PLUG_L, "#e65100", True),
               ("c", G.ZE_C[0], G.ZE_C[1], G.ZE_CAN_D / 2, "#dcedc8", "ZE07 캔 Ø20\n(판2 뒤)")]
    pins = [(x, y) for _n, x, y in G.ZE_PINS if n[0] <= x <= n[1] and y > n[2]]
    for x, y in pins:
        shapes.append(("c", x, y, 0.6, "#37474f", ""))
    for a, b, c, d in ((n[0], n[2], n[1], n[2]), (n[0], n[2], n[0], G.IH), (n[1], n[2], n[1], G.IH)):
        shapes.append(("l", a, b, c, d, "#1565c0", True))
    can_l = G.ZE_C[0] - G.ZE_CAN_D / 2
    gaps = [(qx1, qy1, can_l, qy1 + G.QT_PLUG_L, f"플러그 ↔ 캔 X {can_l - qx1:.1f}", (40, 60))]
    return R.render("10-ze07-notch", f"반영 뒤: ZE07 SEN68 위 끝 {sen[5]:g}까지 내림, 정면 X {ze[2]:.1f}~{ze[3]:.1f} (QT② 플러그 피함)",
                    "정면 투영, 초록 = ZE07 (판2 뒤), 파랑 점선 = 판1+판2 위 컷아웃, 점 = 판 없는 ZE07 핀 (굽혀 정리)", shapes, gaps, [
        f"!ZE07 Y {ze[4]:g}~{ze[5]:g} (~~59.5~~, 사용자 \"SEN68에 닿을 만큼만 내리자\"), X {ze[2]:.1f}~{ze[3]:.1f} (~~4.5~29.9~~, ZE_SHIFT 11.2)",
        f"내리면 캔 Ø{G.ZE_CAN_D:g}가 QT② 플러그 (X {qx0:g}~{qx1:g}) 위 → 캔 왼쪽 끝 {can_l:.1f} = 플러그 오른쪽 + 0.5가 되게 오른쪽 (선 컷아웃 쪽)으로",
        f"위 컷아웃 {n[2]:g} 위로 PCB {ze[5] - n[2]:.1f}, 판 없는 핀 {len(pins)}개 → 핀·선은 굽혀 정리 (사용자). 판3 SEN68·스택·QT②와 겹침 없음",
    ], view=(-1, 24, G.IW + 1, G.IH + 1))


def ear_options():
    """11 (반영 뒤): 판1+판2 걸림 탭 13.5 (해석 ②). 받침판은 10 그대로. 정면."""
    IH, IW, EW = G.IH, G.IW, G.EAR_W
    eh, e0 = G.EAR_H_P12, G.EAR_H
    x0s, x1s, yb, _ = G.PIN_SLOT
    n = G.P12_NOTCH
    o = IW + 14
    shapes = [("r", 0, 0, IW, yb, PLATE, "TFT 지지판"), ("r", 0, yb, x0s, IH, PLATE, ""), ("r", x1s, yb, IW, IH, PLATE, ""),
              ("r", -EW, IH - e0, 0, IH, "#7e57c2", ""), ("r", IW, IH - e0, IW + EW, IH, "#7e57c2", "")]
    shapes += _p12_base(o, "판1+판2")
    for a, b, c, d in ((o - EW, IH - e0, o, IH - e0), (o + IW, IH - e0, o + IW + EW, IH - e0)):
        shapes.append(("l", a, b, c, d, "#c62828", True))
    pin_lo = G._pin_row - 0.32
    lane_top = G.LANE_YR["레인"][1]
    low = pin_lo - (lane_top + eh)
    lim = pin_lo - 0.5 - lane_top
    gaps = [(o + IW, IH - eh, o + IW + EW, IH - e0, f"+{eh - e0:g}", (30, 40)),
            (o + IW - G.HOLE_W, G.HOLE_Y[0], o + IW, G.HOLE_Y[1], f"선 컷아웃 {G.HOLE_W:g} × {G.HOLE_L:g}", (-200, 40))]
    return R.render("11-ear-options", f"반영 뒤: 판1+판2 걸림 탭 {e0:g} → {eh:g} (해석 ②), TFT 지지판은 {e0:g} 그대로",
                    "왼쪽 = TFT 지지판 (걸림 탭 10), 오른쪽 = 판1+판2 (걸림 탭 13.5 · 선 컷아웃 · 위 컷아웃), 파랑 점선 = 안테나 비움", shapes, gaps, [
        f"!걸림 탭 Y {IH - eh:g}~{IH:g}: 위 컷아웃 옆 띠 (7.2 × {IH - n[2]:g})를 옆벽 노치가 아래까지 잡음",
        f"옆벽 노치는 판1+판2 자리만 깊이 {G.EAR_CUT_P12:g} (자를 선, 지지판·판3 {G.EAR_CUT:g}), 걸림 탭이 채움 (구멍 아님)",
        f"상한: 패널 어셈블리를 넣을 때 걸림 탭이 노치에 들어가는 순간 (탭 길이만큼 위) 레인 위 끝 {lane_top:.2f} + 탭 ≤ TFT 핀 아래 {pin_lo:.2f} - 0.5 → {lim:.2f}",
        f"   → {eh:g}: 그 순간 레인 위 끝 ↔ 핀 {low:.2f} (레인 앞 끝 Z {G.Z_P1 - G.LANE_TAPE_T - G.LANE_STACK_H:.1f}·격벽 {G.Z_P1 - G.WALL_H:.1f} < 핀 끝 {G.Z_PIN_B:g} + 0.5 → 1.8 뒤로 물려 내림 = 최대)",
        f"선 컷아웃 = 레인 높이 Y {G.HOLE_Y[0]:.2f}~{G.HOLE_Y[1]:.2f} (탭 아래 끝 {IH - eh:g}까지 판), 테이프 힌지 2 위 테이프 Y {G.TAPES2[0][0]:g}~{G.TAPES2[0][1]:g} (~~72~~, 판2 탭 아래 2.8)",
    ], view=(-EW - 1, 40, o + IW + EW + 1, IH + 1))


def p1_layouts():
    """12 (반영 뒤): 판1 C안 배치 (캡 레인 위·아래 가로, 레인 묶음 오른쪽 4, 격벽, 분압 AMS 위). 정면."""
    IW, IH = G.IW, G.IH
    LY0, LY1 = G.LANE_YR["레인"]
    sh = _p12_base(0, "")
    sh += [("r", G.MCU_X0, G.MCU_Y0, G.MCU_X0 + G.MCU_L, G.MCU_Y0 + G.MCU_W, "#9fa8da", "NodeMCU-32S"),
           ("r", G.LANE_STRIP_X, LY0, G.LANE_ENT_X, LY1, "#bcaaa4", "레인\n11.6"),
           ("r", G.LANE_ENT_X, LY0 + 0.6, G.LANE_X_END, LY1 - 0.6, "#455a64", ""),
           ("r", G.AMS_ST[0], G.AMS_ST[2], G.AMS_ST[1], G.AMS_ST[3], "#ef9a9a", "AMS"),
           ("r", G.DIV_R[0], G.DIV_R[2], G.DIV_R[1], G.DIV_R[3], "#ffab91", "분압"),
           ("r", G.WALL_R[0], G.WALL_R[2], G.WALL_R[1], G.WALL_STEP_Y, "#ffb300", ""),
           ("r", G.WALL_R[0], G.WALL_STEP_Y, G.WALL_R[1], G.WALL_R[3], "#ffe082", ""),
           ("r", 0.3, LY0, G.WALL_R[0] - 0.3, LY1, "#fff59d", f"통로\n{G.WALL_R[0]:g}"),
           ("r", IW - G.TAPE1_WD, G.TAPE1_Y[0], IW - G.HOLE_W, G.TAPE1_Y[1], "#d7ccc8", "")]
    for x0, x1, y0, y1, nm in G.CAPS_P1:
        sh.append(("r", x0, y0, x1, y1, "#ffcdd2", f"1000µF {nm}"))
    sh.append(("l", G.LANE_ENT_X + 2, (LY0 + LY1) / 2, G.LANE_X_END - 2, (LY0 + LY1) / 2, "#ffffff", False))
    gaps = [(G.WALL_R[1], G.CAPS_P1[1][2], G.CAPS_P1[1][0], G.CAPS_P1[1][3], f"격벽 ↔ 캡 {G.CAPS_P1[1][0] - G.WALL_R[1]:g}", (-150, 60)),
            (G.CAPS_P1[0][1], 37.5, G.KEEP[0][1], 47.0, f"캡 ↔ 안테나 비움 {G.KEEP[0][1] - G.CAPS_P1[0][1]:.2f}\n(선 7가닥 통로)", (60, -120))]
    return R.render("12-p1-layouts", "반영 뒤: 판1 C안 (캡 레인 위·아래 가로, 레인 묶음 오른쪽, 격벽 위로 늘림, 분압 AMS 위)",
                    "정면 (판1 앞면), 검정 = 꽂힌 듀폰 하우징 14, 흰 = 선 컷아웃 · 위 컷아웃 · 아래 테이프 자리, 갈색 = 테이프 힌지 1 붙는 자리, 회색 = 걸림 탭 13.5", sh, gaps, [
        f"!레인 X {G.LANE_STRIP_X:g}~{G.LANE_ENT_X:g} (띠 {G.LANE_STRIP_T:g} + 핀헤더 {G.LANE_HDR_L:g} = 11.6) × Y {LY0:.2f}~{LY1:.2f}, 하우징 끝 {G.LANE_X_END:g} = 선 컷아웃 가장자리 (선 6은 컷아웃 안에서 뒤로 꺾음)",
        f"1000µF 가로 X {G.CAPS_P1[0][0]:g}~{G.CAPS_P1[0][1]:g}: 5V Y {G.CAPS_P1[0][2]:g}~{G.CAPS_P1[0][3]:g} · 3.3V Y {G.CAPS_P1[1][2]:.2f}~{G.CAPS_P1[1][3]:.2f} (위 컷아웃 {G.P12_NOTCH[2]:g}까지 {G.P12_NOTCH[2] - G.CAPS_P1[1][3]:.2f})",
        f"격벽 3T X {G.WALL_R[0]:g}~{G.WALL_R[1]:g} × Y {G.WALL_R[2]:.2f}~{G.WALL_R[3]:g} (아래 끝 그대로, 위로만 늘림 ~~69.87~~), 높이 {G.WALL_H:g} · 연한 주황 = 계단 {G.WALL_H_TOP:g} (Y {G.WALL_STEP_Y:g}~), 왼쪽 통로 0~{G.WALL_R[0]:g}",
        f"AMS X {G.AMS_ST[0]:g}~{G.AMS_ST[1]:g} × Y {G.AMS_ST[2]:.2f}~{G.AMS_ST[3]:.2f}, 분압 (저항 2조) X {G.DIV_R[0]:g}~{G.DIV_R[1]:g} × Y {G.DIV_R[2]:.2f}~{G.DIV_R[3]:.2f}",
        f"선 컷아웃 X {IW - G.HOLE_W:g}~{IW:g} × Y {G.HOLE_Y[0]:.2f}~{G.HOLE_Y[1]:.2f} = 레인 높이 (~~49~51 × 56.5~76~~), 아래 테이프 자리 4 × {G.HOLE_B_Y[1] - G.HOLE_B_Y[0]:.1f}, 판1·판2 같은 자리",
    ], view=(-G.TW - 1, 8, IW + G.TW + 1, IH + 1))


def b_proposal():
    """13 (반영 뒤): 판1 선 통로 (그림 선 = 생성기 WIRES) + 옆 단면 (격벽 앞으로 12.2, 넣을 때 핀 아래)."""
    IW, IH = G.IW, G.IH
    sh = _p12_base(0, "")
    LY0, LY1 = G.LANE_YR["레인"]
    sh += [("r", G.MCU_X0, G.MCU_Y0, G.MCU_X0 + G.MCU_L, G.MCU_Y0 + G.MCU_W, "#e8eaf6", ""),
           ("r", G.LANE_STRIP_X, LY0, G.LANE_X_END, LY1, "#d7ccc8", ""),
           ("r", G.AMS_ST[0], G.AMS_ST[2], G.AMS_ST[1], G.AMS_ST[3], "#ffebee", ""),
           ("r", G.DIV_R[0], G.DIV_R[2], G.DIV_R[1], G.DIV_R[3], "#fbe9e7", ""),
           ("r", *[G.WALL_R[i] for i in (0, 2, 1, 3)], "#ffb300", "")]
    for x0, x1, y0, y1, _nm in G.CAPS_P1:
        sh.append(("r", x0, y0, x1, y1, "#fce4ec", ""))
    for net, segs in G.WIRES:
        for k, q in segs:
            if k == "P1":
                for a, b in zip(q, q[1:]):
                    sh.append(("l", a[0], a[1], b[0], b[1], G.WC.get(net, "#000000"), False))
    # 옆 단면 (Z → 오른쪽): 지지판 · TFT 핀 · 판1·판2 · 레인 · 격벽, 넣을 때 들린 레인 (점선)
    o = IW + 12
    Z = lambda z: o + z
    pin_y = G._pin_row
    lift = G.EAR_H_P12
    sh += [("r", Z(-G.TW), 0, Z(0), IH, "#b0bec5", "앞벽"), ("r", Z(G.Z_PLATE_F), 0, Z(G.Z_PLATE_B), G.PIN_SLOT[2], PLATE, ""),
           ("r", Z(G.Z_P1), 0, Z(G.Z_P1 + 2 * G.TP), IH, PANEL, ""),
           ("r", Z(G.Z_P1 - G.LANE_TAPE_T - G.LANE_STACK_H), LY0, Z(G.Z_P1), LY1, "#bcaaa4", "레인"),
           ("l", Z(G.Z_TFT_BACK), pin_y, Z(G.Z_PIN_B), pin_y, "#c62828", False)]
    wz0, wz1, sy = G.Z_P1 - G.WALL_H, G.Z_P1 - G.WALL_H_TOP, G.WALL_STEP_Y
    for a, b, c, d in ((wz0, G.WALL_R[2], wz0, sy), (wz0, sy, wz1, sy), (wz1, sy, wz1, G.WALL_R[3]), (wz0, G.WALL_R[2], G.Z_P1, G.WALL_R[2]), (wz1, G.WALL_R[3], G.Z_P1, G.WALL_R[3])):
        sh.append(("l", Z(a), b, Z(c), d, "#ff6f00", False))
    lz0 = G.Z_P1 - G.LANE_TAPE_T - G.LANE_STACK_H + 1.8
    for a, b, c, d in ((lz0, LY0 + lift, lz0, LY1 + lift), (lz0, LY1 + lift, G.Z_P1 + 1.5, LY1 + lift)):
        sh.append(("l", Z(a), b, Z(c), d, "#6d4c41", True))
    pin_lo = pin_y - 0.32
    gaps = [(Z(G.Z_PLATE_B), G.WALL_R[2], Z(wz0), G.WALL_R[2] + 4, f"격벽 앞 ↔ 지지판 {wz0 - G.Z_PLATE_B:.1f}", (-40, -150)),
            (Z(lz0), LY1 + lift, Z(G.Z_PIN_B), pin_lo, f"넣을 때 레인 ↔ 핀 {pin_lo - LY1 - lift:.2f}", (60, 50))]
    nl = sum(1 for _n, sg in G.WIRES for k, q in sg if k == "P1")
    return R.render("13-b-proposal", f"반영 뒤: 판1 선 통로 (C안, 컷아웃 4 × {G.HOLE_L:.1f}) + 옆 단면 (격벽 {G.WALL_H:g}, 위 계단 {G.WALL_H_TOP:g})",
                    "왼쪽 = 판1 정면 (선 = 생성기 경로, 대략), 오른쪽 = 옆 단면 Z → 오른쪽 (빨강 선 = TFT 핀 8.3, 주황 = 격벽, 갈색 점선 = 넣을 때 1.8 뒤 · 탭 13.5 위로 들린 레인)", sh, gaps, [
        f"!왼쪽 통로 X 0~{G.WALL_R[0]:g} = TFT 신호 12가닥 (분압 탭 2는 분압이 AMS 위로 가서 컷아웃 쪽으로)",
        f"판1 앞 선 {nl}가닥: 선 컷아웃 (X 47~51)에서 오르내림, NodeMCU 쪽은 캡 ↔ 안테나 비움 통로 X 34~37.75",
        f"   + 비움 위 띠 Y 47.2~48.6 (7가닥, 깊이로 쌓음). 안테나 비움 (Y 37~47) 위로는 선 없음",
        f"!격벽 높이 {G.WALL_H:g} (지지판 뒤 1 여유, 사용자): 앞 끝 Z {wz0:.1f} < 핀 끝 {G.Z_PIN_B:g} → 넣을 때 1.8 뒤로 물려 내림 (최대 1.8, 레인만이면 0.5)",
        f"   위로 늘린 부분 Y {sy:g}~{G.WALL_R[3]:g}은 탭 {G.EAR_H_P12:g}만큼 들린 채 핀 아래를 못 지남 → 앞 끝 = 핀 끝 + 0.5 (높이 {G.WALL_H_TOP:g}, 계단 {G.WALL_H - G.WALL_H_TOP:g})",
        f"격벽 조각 {G.WALL_N}장 (여분 1)을 원판 배치에 ({G.WALL_LEN:.2f} × {G.WALL_H:g}, 위 끝 {G.WALL_R[3] - G.WALL_STEP_Y:.1f}는 {G.WALL_H_TOP:g})",
    ], view=(-G.TW - 1, 8, Z(G.Z_P1 + 2 * G.TP) + 2, IH + 1))


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    os.makedirs(OUT, exist_ok=True)
    if sys.argv[1:] == ["p"]:
        print("wrote", b_proposal())
        return
    if sys.argv[1:] == ["b"]:   # 점퍼 안 B 결정 그림 10~13 (2026-12-12 반영 뒤 모습. 01~09는 반영 전 값으로 그린 기록)
        for p in (ze07_notch(), ear_options(), p1_layouts(), b_proposal()):
            print("wrote", p)
        return
    lid0 = min(z0 for z0, _z1 in G.FJ_SIDE_LID if z0 > G.Z_PLATE_F)
    out = [join("01-plate-start-window", [plate_start("지금", lid0), plate_start("옆벽 혀 12.0으로", 12.0)]),
           tft_wires(), doublers(), tft_jumper(), jumper_sweep(), relayout_front(), back_forward_path()]
    tip = G.Z_TFT_BACK + G.TFT_HDR_H + G.PIN_FULL
    zp_a = tip + G.DUPONT_L + 3.0
    out.append(jumper_option("05-jumper-deeper", f"점퍼 안 A: 판 묶음을 뒤로 (판1 앞면 {G.Z_P1:g} → {zp_a:.1f}, 바깥 깊이 +{zp_a - G.Z_P1:.1f})", zp_a, None, [
        f"!깊이 {G.ID + G.TW:g} → {G.ID + G.TW + zp_a - G.Z_P1:.1f} (선을 하우징 뒤에서 바로 위로 꺾으면 +{tip + G.DUPONT_L + 1 - G.Z_P1:.1f}까지). 부품 배치·판 그대로",
        "순서: 상자 → TFT → 받침판 (긴 핀 뒤에서 걸침: 옆벽 첫 뚜껑 혀 앞 끝 10.75 → 14.7) → 판 묶음 → 점퍼를 위에서 홈으로 꽂음 → 뚜껑",
        "판 묶음은 점퍼 없이 내려와 판1 부품 걸림 없음. 꽂는 손: 위 (Y 86)에서 핀 줄 6.7 아래, 받침판 뒤 ↔ 판1 사이 약 20 → 핀셋으로 하나씩",
        "점퍼 다른 끝: 판 묶음 넣기 전에 NodeMCU 핀·레인에 꽂아 둠, 선은 X 43~49 (판1 오른쪽 위)로 내려감. 하우징 위 Y 80.6 < 뚜껑 86",
        "공통: 받침판 홈 34.8 → 36.5 이상 (1핀 하우징 14개 = 35.6), 핀은 자르지 않음. 장점: 배치 그대로 · 단점: 케이스가 길어짐",
    ]))
    out.append(jumper_option("06-jumper-notch", "점퍼 안 B: 판1+판2 위를 따내 하우징이 판 뒤로 들어감 (깊이 그대로)", G.Z_P1, 76.0, [
        f"!판1+판2 위 X 7.2~43.8 × Y 76~86 따냄 → 꽂을 자리 {G.Z_P1 + 2 * G.TP - tip:.1f} (판2 뒷면까지). 바깥 크기 그대로",
        "대신: 판1+판2 위 혀 (뚜껑에 끼움) 없어짐 → 판 묶음은 귀·아래 혀로만 잡힘. ZE07 (판2 뒤, 핀 Y 62~80)을 6.4 이상 내림 + 판3 Ø12 창도",
        "순서: A와 같음 (받침판 → 판 묶음 → 점퍼 위에서). 따낸 곳 아래 판1 캡 위 끝 74.5 · AMS 70.7 → 1.5 이상 남음",
        "선: 하우징 뒤에서 위·앞으로 돌려 따낸 곳 턱을 넘어 판1 앞 X 43~49로 내려감. 경첩 1 (오른쪽 X 49~51)·안테나 자리 (Y 37~47)와 안 겹침",
        "장점: 크기 그대로 · 단점: 판 묶음 고정 약해짐, ZE07·판3 창 다시 배치, 판1+판2 위 살이 얇아짐 (귀 사이)",
    ]))
    for p in out:
        print("wrote", p)


if __name__ == "__main__":
    main()
