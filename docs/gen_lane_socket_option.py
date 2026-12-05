"""레인 소켓 배치안 (판1, 정면에서 봄 = 펼친 평면도 판1과 같은 방향) → docs/lane-socket-option.svg
2026-12-05 사용자: 레인 기판 한쪽 = 눕힌 암 소켓 (AMS1117 앵글 핀헤더, NodeMCU 점퍼 수 핀, 나가는 선 QT②·ZE07 5V·GND 듀폰),
반대쪽 = 납땜 (분압 2조, 470µF). ZE07 TXD는 NodeMCU IO16에 바로 납땜. 사용자 선택용 안 (아직 gen_fold_case_draft에 적용 안 함).
값: 실측은 생성기 상수, 가정 3)은 아래 표시. 실행: python docs/gen_lane_socket_option.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_fold_case_draft as g   # noqa: E402

P = 2.54
# 가정 3)
SOCK_BODY = 8.5          # 직선 암 소켓 높이 (눕히면 X 길이)
SOCK_T = 2.54            # 소켓 단면 (눕히면 높이)
HOUSING = 14.0           # 듀폰·점퍼 수 하우징 길이 (입구 앞)
BEND = 5.0               # 선 굽힘 반경
AMS_PIN_Z = 7.0 - 1.27   # 앵글 핀 중심 = 모듈 아래(칩 면, 판1 쪽)에서. 핀헤더는 콘덴서 면 쪽 (실물 확인 2026-12-05) → 칩 면 뒤로 두면 핀이 맨 위 3)
AMS_IN = 0.5             # 꽂은 뒤 모듈 PCB 끝 ↔ 소켓 입구 3)
AMS_W = 8.3              # 실측 (2026-12-05 사용자)
CAP_D, CAP_L = 8.2, 12.3  # 470µF 실측

# 사용자 결정 (2026-12-05): 레인 6줄을 세로로 쌓고 (줄은 X 방향 → 오른쪽 가장자리에 6줄이 다 닿음), 수 핀을 오른쪽(+X)에서 꽂음.
# 판1은 펼친 그림에서도 정면과 같은 방향 (to_u 거울 없음) → 오른쪽 = 펼친 그림 오른쪽.
BX0, BY0, BW_, BH = 13.0, 46.5, 20.0, 20.0
ROWS = [BY0 + BH / 2 + (i - 2.5) * P for i in range(6)]          # 아래부터 줄 Y (실제 간격 2.54)
NAMES = ["SCL", "SDA", "GND", "GND", "3.3V", "5V"]                 # 위 3줄 = AMS 핀 VIN·VOUT·GND (위→아래, 실물 확인 2026-12-05)
KEYS = ["SCL", "SDA", "GND2", "GND", "3.3V", "5V"]
COL = {"5V": "#b71c1c", "3.3V": "#e53935", "GND": "#263238", "SDA": "#1e88e5", "SCL": "#f9c80e"}
# 오른쪽 끝: 눕힌 6핀 소켓 2단 (위 단 = 긴 핀 소켓), 입구 +X. AMS는 위 3줄의 위 단에 꽂힘 (칩 면 뒤 = 판1 쪽, 깊이 안 늘림) → 그 3줄 아래 단은 모듈 밑이라 못 씀
SK = (BX0 + BW_ - SOCK_BODY, BX0 + BW_)
LS = SK
AMS = (SK[1] + AMS_IN, SK[1] + AMS_IN + g.AMSM_L, (ROWS[3] + ROWS[5]) / 2 - AMS_W / 2, (ROWS[3] + ROWS[5]) / 2 + AMS_W / 2)
CAPS = [(0.5, 0.5 + CAP_L, 37.3 + k * 8.5, 37.3 + k * 8.5 + CAP_D, nm) for k, nm in
        enumerate(("470µF 5V", "470µF 5V", "470µF 3.3V", "470µF 3.3V"))]   # 레인 왼쪽 밖, 다리 → 납땜 쪽
DIVS = [(BX0 + 0.8, BX0 + 7.0, ROWS[1] - 0.8, ROWS[1] + 0.8), (BX0 + 0.8, BX0 + 7.0, ROWS[4] - 0.8, ROWS[4] + 0.8)]   # 분압 2조 (납땜 쪽)

# 꽂는 칸 (줄, 단 0 = 아래 / 1 = 위)
SLOTS = {("5V", 1): "AMS VIN", ("3.3V", 1): "AMS OUT", ("GND", 1): "AMS GND",
         ("5V", 0): "(AMS 밑)", ("3.3V", 0): "(AMS 밑)", ("GND", 0): "(AMS 밑)",
         ("SDA", 0): "NodeMCU SDA", ("SDA", 1): "QT② SDA",
         ("SCL", 0): "NodeMCU SCL", ("SCL", 1): "QT② SCL",
         ("GND2", 0): "NodeMCU GND", ("GND2", 1): "QT② GND"}
SOLDER = ["NodeMCU 5V → 5V 줄", "ZE07 Vin → 5V 줄", "ZE07 GND → GND 줄", "QT② 3.3V → 3.3V 줄",
          "470µF ×4 다리", "분압 2조 (입력·GND)"]
NEED = {"AMS1117 (VIN·OUT·GND)": 3, "NodeMCU 5V·GND·SDA·SCL": 4, "ZE07 Vin·GND": 2, "QT② 3.3V·GND·SDA·SCL": 4}

OBST = [  # 판1 위 다른 것 (X0, X1, Y0, Y1, 이름, Z 높이)
    (g.MCU_X0, g.MCU_X0 + g.MCU_L, g.MCU_Y0, g.MCU_Y0 + g.MCU_W, "NodeMCU-32S", 6.0),
    (37.75, 50.4, 37.0, 47.0, "안테나 비움", 99),
    (g.HOLE_XC - g.HOLE_W / 2, g.HOLE_XC + g.HOLE_W / 2, g.HOLE_Y[0], g.HOLE_Y[1], "경첩 1 따냄", 99),
]
INSERTS = [z for z in g.TFT_ZONES if z[5] == "TFT 인서트"]
FRONT = g.Z_P1 - g.Z_PLATE_B - g.WIRE_CLR if hasattr(g, "Z_PLATE_B") else 9.2


def ov(a, b):
    return a[0] < b[1] and b[0] < a[1] and a[2] < b[3] and b[2] < a[3]


def checks():
    ok, warn = [], []
    hz = (SK[1], SK[1] + HOUSING, ROWS[0] - P / 2, ROWS[2] + P / 2)   # 아래 3줄 (위 3줄은 AMS)
    for o in OBST + [(c[0], c[1], c[2], c[3], c[4], 9.2) for c in CAPS]:
        if ov(hz, o[:4]):
            warn.append(f"왼쪽 소켓 하우징 구역 ↔ {o[4]}")
    lim = g.HOLE_XC - g.HOLE_W / 2 if hz[3] > g.HOLE_Y[0] else g.IW
    room = lim - hz[1]
    (ok if room >= BEND else warn).append(f"소켓 입구 X {SK[1]:g} → 하우징 {HOUSING:g} 끝 X {hz[1]:g}, 옆벽·경첩 1 따냄까지 {room:.1f} (굽힘 {BEND:g} 3)은 위·아래로 꺾음"
              + (", 모자람" if room < BEND else "") + ")")
    am = AMS[:4]
    for o in OBST + [(c[0], c[1], c[2], c[3], c[4], 9.2) for c in CAPS]:
        if ov(am, o[:4]):
            warn.append(f"AMS1117 ↔ {o[4]}")
    ok.append(f"AMS1117 X {AMS[0]:.1f}~{AMS[1]:.1f} (옆벽 {g.IW:g}까지 {g.IW - AMS[1]:.1f}), Y {AMS[2]:.1f}~{AMS[3]:.1f} "
              f"(경첩 1 따냄 X {g.HOLE_XC - g.HOLE_W / 2:.1f}까지 {g.HOLE_XC - g.HOLE_W / 2 - AMS[1]:.1f})")
    # 깊이: 판1 앞 공간 (테이프 포함)
    socket2 = g.TAPE_T + g.LANE[2] + 2 * SOCK_T
    sock_c_up = g.TAPE_T + g.LANE[2] + SOCK_T * 1.5
    ams_lo = sock_c_up - AMS_PIN_Z
    ams_hi = ams_lo + 7.0
    for nm, h in (("소켓 2단 (+ 하우징)", socket2), ("AMS1117 (위 단, 칩 면 뒤 = 적용)", ams_hi), ("470µF 눕힘 (판 위 테이프)", g.TAPE_T + CAP_D)):
        (ok if h <= FRONT + 1e-6 else warn).append(f"깊이 {nm} {h:.2f} ≤ 판1 앞 공간 {FRONT:.1f}")
    alt_hi = g.TAPE_T + g.LANE[2] + SOCK_T / 2 - 1.27 + 7.0   # 버린 안: 칩 면 앞 (아래 단) → 위 끝
    ok.append(f"(버린 안) AMS1117 칩 면 앞 (아래 단) {alt_hi:.2f} {'≤' if alt_hi <= FRONT else '>'} {FRONT:.1f}"
                                             + (" → 판1·케이스 깊이 +%.1f 필요" % (alt_hi - FRONT) if alt_hi > FRONT else ""))
    (ok if ams_lo >= 0 else warn).append(f"AMS1117 모듈 아래 끝 Z {ams_lo:.2f} (판1 위, 앵글 핀 중심 = 모듈 아래에서 {AMS_PIN_Z:.2f} 3))")
    for c in CAPS:
        for z in INSERTS:
            if ov(c[:4], z[:4]) and g.TAPE_T + CAP_D > g.Z_P1 - z[4] - g.WIRE_CLR:
                warn.append(f"{c[4]} ↔ TFT 인서트 깊이")
    for o in OBST:
        for c in CAPS:
            if ov(c[:4], o[:4]):
                warn.append(f"{c[4]} ↔ {o[4]}")
    if CAPS and max(c[3] for c in CAPS) > g.IH:
        warn.append("470µF가 뚜껑 넘음")
    else:
        ok.append(f"470µF 위 끝 Y {max(c[3] for c in CAPS):.1f} (뚜껑 {g.IH:g}까지 {g.IH - max(c[3] for c in CAPS):.1f})")
    need = sum(NEED.values())
    used = sum(1 for v in SLOTS.values() if not v.startswith("("))
    (ok if used >= need else warn).append(f"소켓 칸: 필요 {need} (AMS 3 + 선 {need - 3}), 6핀 2단 12칸 중 AMS 밑 3 못 씀 → 꽂힘 {used}, "
                                          f"나머지 {need - used}는 레인 왼쪽 납땜 (6핀 1단이면 6)")
    return ok, warn


def svg():
    S, M = 7.0, 30
    W, H = g.IW * S + 2 * M + 420, g.IH * S + 2 * M + 40
    X = lambda x: M + x * S
    Y = lambda y: M + 20 + (g.IH - y) * S
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W:.0f}" height="{H:.0f}" viewBox="0 0 {W:.0f} {H:.0f}" '
         f'font-family="Malgun Gothic, sans-serif"><rect width="100%" height="100%" fill="#fff"/>']
    t = lambda x, y, s, sz=9, c="#222", w=400, a="start": o.append(
        f'<text x="{x:.1f}" y="{y:.1f}" font-size="{sz}" fill="{c}" font-weight="{w}" text-anchor="{a}">{s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")}</text>')

    def r(x0, x1, y0, y1, fill, stroke="#555", dash="", op=1.0):
        o.append(f'<rect x="{X(x0):.1f}" y="{Y(y1):.1f}" width="{(x1 - x0) * S:.1f}" height="{(y1 - y0) * S:.1f}" fill="{fill}" '
                 f'fill-opacity="{op}" stroke="{stroke}" stroke-width="1" {"stroke-dasharray=\"%s\"" % dash if dash else ""}/>')
    t(M, 18, "레인 소켓 배치안 A — 판1 (정면에서 봄, 펼친 평면도 판1과 같은 방향), 사용자 선택용 · 아직 케이스 생성기에 적용 안 함", 12, w=700)
    r(0, g.IW, 0, g.IH, "#fafafa", "#000")
    for x0, x1, y0, y1, nm, _h in OBST:
        r(x0, x1, y0, y1, "#e0e0e0" if "Node" in nm else "#fff3e0", "#888", "4,3" if _h == 99 else "")
        t(X((x0 + x1) / 2), Y((y0 + y1) / 2), nm, 9, "#555", 400, "middle")
    for z in INSERTS:
        r(z[0], z[1], z[2], z[3], "none", "#bbb", "2,2")
    # 레인 기판 + 줄
    r(BX0, BX0 + BW_, BY0, BY0 + BH, "#f3c79a", "#8d6e63")
    for i, y in enumerate(ROWS):
        nm = NAMES[i]
        o.append(f'<line x1="{X(BX0 + 0.6):.1f}" y1="{Y(y):.1f}" x2="{X(BX0 + BW_ - 0.6):.1f}" y2="{Y(y):.1f}" stroke="{COL[nm]}" stroke-width="5" stroke-opacity="0.55"/>')
        t(X(BX0 + 9.0), Y(y) + 3, nm, 8, "#3e2723", 700, "middle")
    # 오른쪽 소켓 (6핀 2단) + 꽂힌 하우징 (아래 3줄) + AMS (위 3줄 위 단)
    r(SK[0], SK[1], ROWS[0] - P / 2, ROWS[5] + P / 2, "#111", "#000")
    t(X((SK[0] + SK[1]) / 2), Y(BY0 + BH) - 4, "6핀 암 소켓 ×2단 (눕힘, 입구 →)", 8, "#000", 700, "middle")
    for i, y in enumerate(ROWS):
        if i < 3:
            for lvl in (0, 1):
                dy = -0.55 if lvl == 0 else 0.55
                r(SK[1], SK[1] + HOUSING, y + dy - 0.5, y + dy + 0.5, COL[NAMES[i]], "#000", "", 0.8 if lvl else 0.45)
        t(X(g.IW) + 8, Y(BY0) + 20 + (5 - i) * 11, f"{KEYS[i]} 줄: 아래 단 {SLOTS[(KEYS[i], 0)]} / 위 단 {SLOTS[(KEYS[i], 1)]}", 7.5, "#222")
    t(X(g.IW) + 8, Y(BY0) + 6, f"소켓 칸 (위 줄부터, 파란 점선 = 꽂힌 하우징 {HOUSING:g} 3))", 9, "#000", 700)
    o.append(f'<rect x="{X(SK[1]):.1f}" y="{Y(ROWS[2] + P / 2):.1f}" width="{HOUSING * S:.1f}" height="{3 * P * S:.1f}" '
             f'fill="none" stroke="#1565c0" stroke-dasharray="5,3"/>')
    r(*AMS[:4], "#c8e6c9", "#2e7d32")
    for k, pn in enumerate(("VIN", "VOUT", "GND")):
        t(X(AMS[0]) + 3, Y(ROWS[5 - k]) + 3, pn, 6.5, "#1b5e20", 700)
    t(X((AMS[0] + AMS[1]) / 2), Y(AMS[3]) - 3, "AMS1117 (칩 면 뒤)", 8, "#1b5e20", 700, "middle")
    # 납땜 쪽: 분압 2조, 470µF
    for d in DIVS:
        r(*d, "#ffe082", "#8d6e63")
    t(X(BX0 + 3.9), Y(BY0) + 11, "분압 2조 (납땜)", 7.5, "#5d4037", 700, "middle")
    for c in CAPS:
        r(c[0], c[1], c[2], c[3], "#d1c4e9", "#4527a0")
        t(X((c[0] + c[1]) / 2), Y((c[2] + c[3]) / 2) + 3, c[4], 8, "#311b92", 700, "middle")
    t(X(7), Y(72.5), "→ 다리 레인 왼쪽 납땜", 7.5, "#311b92", 400, "middle")
    t(X(BX0 + 5.7), Y(BY0 + BH) - 16, "← 납땜 쪽 | 소켓 →", 8, "#5d4037", 700, "middle")
    # 들어오는 선 (개략)
    for y, lab in ((g.RELIEF_Y["ZE_VIN"], "ZE07 Vin·GND → 레인 왼쪽 납땜, TXD → IO16 납땜"), (g.QT2_SLIT_Y, "QT② 끝 듀폰 SDA·SCL·GND → 소켓, 3.3V → 납땜")):
        o.append(f'<line x1="{X(g.HOLE_XC):.1f}" y1="{Y(y):.1f}" x2="{X(g.HOLE_XC) + 30:.1f}" y2="{Y(y):.1f}" stroke="#2e7d32" stroke-width="2"/>')
        t(X(g.HOLE_XC) + 34, Y(y) + 3, lab, 8, "#2e7d32")
    t(X(25), Y(g.MCU_Y0 + g.MCU_W) + 12, "NodeMCU SDA·SCL·GND 점퍼 → 소켓, 5V → 납땜 · 분압 탭 → IO34·35 납땜", 7.5, "#333", 400, "middle")
    # 검사
    ok, warn = checks()
    yy = M + 40
    xx = X(g.IW) + 8
    yy = Y(BY0) + 100
    t(xx, yy, f"검사 (경고 {len(warn)})", 11, "#000", 700)
    for s in warn + ok:
        yy += 15
        for k in range(0, len(s), 46):
            t(xx, yy, ("경고: " if s in warn and k == 0 else "") + s[k:k + 46], 8, "#c62828" if s in warn else "#2e7d32")
            yy += 11 if k + 46 < len(s) else 0
    yy += 24
    for s in ["3) 가정: 소켓 8.5 × 2.54, 하우징 14, 굽힘 5, 앵글 핀 중심 높이 5.73",
              "위 3줄 = AMS 핀 VIN·VOUT·GND (실물 확인) → 전원 묶음 위부터 5V·3.3V·GND",
              "한 줄 한 칸 (6핀 1단) = 6칸 < 필요 13 → 2단, 그래도 AMS 밑 3칸 못 씀",
              "납땜으로 남김 (제안, 사용자 답 대기): " + ", ".join(SOLDER[:4]),
              "   + " + ", ".join(SOLDER[4:])]:
        t(xx, yy, s, 8, "#444")
        yy += 13
    o.append("</svg>")
    return "\n".join(o), ok, warn


if __name__ == "__main__":
    s, ok, warn = svg()
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "lane-socket-option.svg")
    with open(out, "w", encoding="utf-8") as f:
        f.write(s)
    for w in warn:
        print("경고:", w)
    for k in ok:
        print("ok:", k)
