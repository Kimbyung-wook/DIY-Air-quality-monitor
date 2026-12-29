"""안 A2 (확정 2026-12-25, 손 케이스와 같은 배치): SHT45 보드는 뒷벽 왼쪽, SEN6x 보드는 SEN68 왼쪽 긴 옆면에 세워 붙임.

실행: python docs/pcb/gen_side_mount.py → concept-side-mount.svg (PNG는 pymupdf로)
값은 gen_concept.py에서 가져옴 (PCB b600f21 그대로). 좌표: 앞에서 본 X 오른쪽, Y 위, Z 앞벽 안쪽에서 뒤로.
SEN6x 보드 (공식 STEP 6331, docs/parts/models3d): 25.4 × 17.78 × 판 1.57, GH = 긴 변 가운데 (폭 10.75, 높이 4.25), QT = 짧은 변 가운데에서 0.7 안쪽
(변 방향 6.0 × 안쪽 4.95, 높이 2.96), 핀 줄 = GH 변에서 15.24. ~~GH 11 × 4.3, QT 4.25 × 7 변에 붙음, 핀 줄 14.4~~ (옛 도면). 세우면 긴 변 = Y, 짧은 변 = Z (GH 변이 PCB 쪽), 부품면은 SHT45 쪽 (−X).
"""
import gen_concept as g

PLUG = g.PLUG
BT = g.BO_T
GH_H, GH_W, QT_H = g.SIDE_GH_H, g.SIDE_GH_W, g.QT_H
# SHT45 보드: A1과 같은 자리 (뒷벽 왼쪽, 옆벽과 0.3)
SX0, SY0 = g.STACK_XY
SX1, SY1 = SX0 + g.BO_W, SY0 + g.BO_H
S_PCB = g.STACK_SHT_Z                    # 부품면 45.76
S_COMP = S_PCB - QT_H                    # QT 끝 42.78
# SEN6x 보드: SEN68 왼쪽 면에 테이프 1.0
SEN_X = g.SEN_AREA[0]                    # 24.2
B_PCB = SEN_X - g.TAPE - BT              # 부품면 X 21.6
B_Z0 = g.SIDE_Z0                         # GH 변 (PCB 쪽 끝) 28.0. 범위는 gen_concept.SIDE_Z0 주석
B_Z1 = B_Z0 + g.BO_W                     # 45.78
BY0, BY1 = SY0, SY1                      # SHT45 보드와 같은 높이 (Y 0.9~26.3)
BYC = (BY0 + BY1) / 2
PIN_Z = g.SIDE_PIN_Z                     # 핀 줄 (GH 변에서 15.24)
CAP = (B_PCB - 8.5, B_PCB, BYC + 2.54 * 1.5 - 2.55, BYC + 2.54 * 1.5 + 2.55, PIN_Z - 1.3, PIN_Z + 1.3)  # 핀헤더 2.5 + 점퍼 캡 6 (VIN·3Vo)


def boxes():
    """새 자세의 부품·케이블 자리 (X0, X1, Y0, Y1, Z0, Z1)."""
    qz = (B_Z0 + B_Z1) / 2
    part = {
        "SHT45 보드": (SX0, SX1, SY0, SY1, S_PCB, S_PCB + BT),
        "SHT45 테이프": (SX0, SX1, SY0, SY1, S_PCB + BT, g.WALL_IN),
        "SHT45 부품": (SX0 + g.BO_W / 2 - 3, SX0 + g.BO_W / 2 + 3, SY0, SY1, S_COMP, S_PCB),
        "SEN6x 보드": (B_PCB, B_PCB + BT, BY0, BY1, B_Z0, B_Z1),
        "SEN6x 테이프": (B_PCB + BT, SEN_X, BY0, BY1, B_Z0, B_Z1),
        "SEN6x GH": (B_PCB - GH_H, B_PCB, BYC - GH_W / 2, BYC + GH_W / 2, B_Z0, B_Z0 + 4.5),
        "SEN6x QT 위": (B_PCB - QT_H, B_PCB, BY1 - g.QT_IN - g.QT_D, BY1 - g.QT_IN, qz - g.QT_W / 2, qz + g.QT_W / 2),
        "SEN6x QT 아래 (안 씀)": (B_PCB - QT_H, B_PCB, BY0 + g.QT_IN, BY0 + g.QT_IN + g.QT_D, qz - g.QT_W / 2, qz + g.QT_W / 2),
        "점퍼 캡 VIN–3Vo": CAP,
    }
    up = lambda q: (q[1] + 0.9, q[1] + 5.9, q[2] + 1, q[2] + 3.4, g.PCB_BACK + g.BM_H, g.PCB_BACK + g.BM_H + PLUG)  # noqa: E731
    cab = {
        "GH 플러그 (SEN68 선)": (B_PCB - GH_H, B_PCB, BYC - GH_W / 2, BYC + GH_W / 2, B_Z0 - PLUG, B_Z0),
        "SEN68 선 (PCB 쪽 틈)": (B_PCB - 2.0, 32.5, BYC + 1.0, 22.0, g.PCB_BACK + g.SEN68_GAP - 1.4, g.PCB_BACK + g.SEN68_GAP),
        "SEN6x QT 플러그 → QT2": (B_PCB - QT_H, B_PCB, BY1, BY1 + PLUG, qz - g.QT_W / 2, qz + g.QT_W / 2),
        "SHT45 QT 플러그 → QT1": (SX0 + g.BO_W / 2 - g.QT_W / 2, SX0 + g.BO_W / 2 + g.QT_W / 2, SY1, SY1 + PLUG, S_COMP, S_PCB),
        "QT1 플러그": up(g.QT1), "QT2 플러그": up(g.QT2), "QT3 플러그": up(g.QT3),
    }
    return part, cab


def others():
    """PCB 뒷면·케이스에서 비켜야 할 것 (A1 묶음·볼트 보드·기본안 부품 제외)."""
    skip = ("뒷벽 묶음", "SHT45 보드", "SGP40 보드", "ZE08", "ZE08 커넥터", "뒷벽")
    o = {n: v for n, v in g.solids().items() if n not in skip and not n.startswith("벽 ")}   # 벽 * = 이 파일이 그리는 A2 보드 (gen_concept.wall_parts)
    o["SEN68"] = o.pop("SEN6x 본체")
    for q in (g.QT1, g.QT2, g.QT3):
        o[f"PCB {q[0]}"] = (q[1], q[1] + q[3], q[2], q[2] + q[4], g.PCB_BACK, g.PCB_BACK + g.BM_H)
    for n, x, y, w, h in g.TAILS_BACK:
        if n != "타이 구멍":
            o[f"납땜 끝 {n}"] = (x, x + w, y, y + h, g.PCB_BACK, g.PCB_BACK + g.R_TAIL)
    (tx, ty0), (_, ty1) = g.TIES
    o["케이블 타이 띠 (뒷면, 1000µF 묶음)"] = (tx - 1.4, tx + 1.4, ty0 - 1.4, ty1 + 1.4, g.PCB_BACK, g.PCB_BACK + 1.1)
    for n, x0, x1, y0, y1, z0, z1 in g.ribs():
        if z0 >= g.PCB_BACK:
            o[f"격벽 {n}"] = (x0, x1, y0, y1, z0, z1)
    o["옆벽 왼쪽"] = (-3, g.CASE_X[0], 0, g.IN_H, 0, g.WALL_IN)
    o["바닥"] = (0, g.IN_W, -3, 0, 0, g.WALL_IN)
    o["PCB"] = (g.PCB_X[0], g.PCB_X[1], g.PCB_Y[0], g.PCB_Y[1], g.PCB_FRONT, g.PCB_BACK)
    return o


def cut(a, b):
    return min(min(a[i + 1], b[i + 1]) - max(a[i], b[i]) for i in (0, 2, 4))


def gap(a, b):
    """두 상자 사이 가장 짧은 거리 (겹치면 음수)."""
    d = [max(a[i] - b[i + 1], b[i] - a[i + 1]) for i in (0, 2, 4)]
    return max(d) if max(d) > 0 else -cut(a, b)


def check():
    part, cab = boxes()
    mine = {**part, **cab}
    oth = others()
    hits = [f"{n} × {m} ({cut(v, w):.2f})" for n, v in mine.items() for m, w in oth.items() if cut(v, w) > 1e-6
            and not (n == "SEN68 선 (PCB 쪽 틈)" and m == "SEN68")]
    ns = list(mine)
    own = {("SHT45 보드", "SHT45 테이프"), ("SHT45 보드", "SHT45 부품"), ("SEN6x 보드", "SEN6x 테이프"), ("SEN6x 보드", "점퍼 캡 VIN–3Vo"),
           ("SHT45 부품", "SHT45 QT 플러그 → QT1"), ("SEN6x GH", "GH 플러그 (SEN68 선)"), ("SEN6x QT 위", "SEN6x QT 플러그 → QT2"),
           ("GH 플러그 (SEN68 선)", "SEN68 선 (PCB 쪽 틈)")}
    hits += [f"{a} × {b} ({cut(mine[a], mine[b]):.2f})" for i, a in enumerate(ns) for b in ns[i + 1:]
             if cut(mine[a], mine[b]) > 1e-6 and (a, b) not in own and (b, a) not in own]
    near = {
        "SHT45 보드 끝 ↔ SEN6x 보드 (옆, 공기 길)": B_PCB - SX1,
        "SHT45 부품 ↔ SEN6x 부품 (옆)": B_PCB - QT_H - (SX0 + g.BO_W / 2 + g.QT_W / 2),
        "점퍼 캡 ↔ SHT45 QT (3D)": gap(CAP, part["SHT45 부품"]),
        "점퍼 캡 ↔ SHT45 보드 부품면 (깊이)": S_PCB - CAP[5],
        "GH 플러그 ↔ 케이블 타이 띠": gap(cab["GH 플러그 (SEN68 선)"], oth["케이블 타이 띠 (뒷면, 1000µF 묶음)"]),
        "GH 플러그 끝 ↔ PCB 뒷면": B_Z0 - PLUG - g.PCB_BACK,
        "SEN68 선 ↔ 저항 자리 1 리드 끝 (ALT_BO는 안 닮)": gap(cab["SEN68 선 (PCB 쪽 틈)"], oth["납땜 끝 저항 자리 1 구멍"]),
        "SEN6x QT 플러그 ↔ ZE07 PCB": gap(cab["SEN6x QT 플러그 → QT2"], oth["ZE07 PCB"]),
        "SEN6x QT 플러그 ↔ QT2 플러그": gap(cab["SEN6x QT 플러그 → QT2"], cab["QT2 플러그"]),
        "SEN6x 보드 끝 ↔ 뒷벽": g.WALL_IN - B_Z1,
        "SHT45 칩 ↔ 뒷벽": g.WALL_IN - g.STACK_SHT_CHIP,
    }
    return hits, near


# 그림: 왼쪽 = 위에서 본 단면 (가로 X, 세로 Z, 뒷벽이 아래), 오른쪽 = 뒤에서 본 모습 (가로 X, 세로 Y)
K = 12.0


def svg():
    part, cab = boxes()
    W, H = 1720, 820
    o = [f"<svg xmlns='http://www.w3.org/2000/svg' width='{W}' height='{H}' viewBox='0 0 {W} {H}'>"
         "<rect width='100%' height='100%' fill='white'/>",
         "<defs><pattern id='h' width='6' height='6' patternUnits='userSpaceOnUse' patternTransform='rotate(45)'>"
         "<line x1='0' y1='0' x2='0' y2='6' stroke='#999'/></pattern></defs>"]
    F = "font-family='Malgun Gothic, Noto Sans KR, sans-serif'"

    def t(x, y, s, z=13, a="start", c="black", w="normal"):
        o.append(f"<text x='{x:.1f}' y='{y:.1f}' font-size='{z}' {F} text-anchor='{a}' fill='{c}' font-weight='{w}'>{s}</text>")

    def r(x0, y0, x1, y1, fill="none", st="#222", dash=False, sw=1.4):
        d = " stroke-dasharray='5 3'" if dash else ""
        o.append(f"<rect x='{min(x0, x1):.1f}' y='{min(y0, y1):.1f}' width='{abs(x1 - x0):.1f}' height='{abs(y1 - y0):.1f}' "
                 f"fill='{fill}' stroke='{st}' stroke-width='{sw}'{d}/>")

    t(30, 36, "안 A2 (확정): SEN6x 보드를 SEN68 옆면에 세워 붙임 — PCB b600f21 그대로", 20, w="bold")
    t(30, 60, "치수는 gen_concept.py 값 (어림, mm). 확정 안 (2026-12-25 사용자 \"둘 다 세우는 배치로 해줘\"). 실선 = 부품, 초록 = 케이블 플러그 + 굽힘 3, 노랑 = 양면 테이프", 13, c="#555")

    # 1. 위에서 본 단면 (Y 13.6, SEN6x GH 가운데)
    ox, oy, zt = 50, 120, 20.0                           # Z 20 → 그림 위
    X = lambda x: ox + x * K                              # noqa: E731
    Z = lambda z: oy + (z - zt) * K                       # noqa: E731
    t(ox, oy - 18, "1. 위에서 본 단면 (Y ≈ 13.6, 위 = PCB, 아래 = 뒷벽)", 15, w="bold")
    r(X(0), Z(g.PCB_FRONT), X(g.IN_W), Z(g.PCB_BACK), "url(#h)")
    t(X(g.IN_W) + 6, Z(g.PCB_BACK), "PCB 뒷면 22.83", 12)
    r(X(0), Z(g.WALL_IN), X(g.IN_W), Z(g.WALL_IN + g.WALL_T), "url(#h)")
    t(X(g.IN_W) + 6, Z(g.WALL_IN) + 14, "뒷벽 48.33 (공기 구멍)", 12)
    r(X(-3), Z(zt), X(0), Z(g.WALL_IN + g.WALL_T), "url(#h)")
    s = g.SEN_AREA
    r(X(s[0]), Z(g.PCB_BACK + g.SEN68_GAP), X(s[0] + s[2]), Z(g.PCB_BACK + g.SEN68_GAP + g.SEN68_T), "#cfe3cf")
    t(X(s[0] + s[2] / 2), Z(37), "SEN68 (엎어서)", 15, "middle", w="bold")
    t(X(s[0] + s[2] / 2), Z(39.5), "면 A (팬·구멍) → 뒷벽", 12, "middle")
    t(X(s[0] + s[2] / 2), Z(28.2), "면 B (커넥터) → PCB 쪽", 12, "middle")
    r(X(s[0]), Z(g.PCB_BACK + g.SEN68_GAP + g.SEN68_T), X(s[0] + s[2]), Z(g.WALL_IN), "#ffe58a")
    cols = {"SHT45 보드": "#c99be0", "SHT45 테이프": "#ffe58a", "SHT45 부품": "#e8d2f2", "SEN6x 보드": "#3a3f9a",
            "SEN6x 테이프": "#ffe58a", "SEN6x GH": "#8f95e0", "SEN6x QT 위": "#ffffff", "점퍼 캡 VIN–3Vo": "#333"}
    for n in ("SHT45 테이프", "SHT45 보드", "SHT45 부품", "SEN6x 테이프", "SEN6x 보드", "SEN6x GH", "점퍼 캡 VIN–3Vo"):
        b = part[n]
        r(X(b[0]), Z(b[4]), X(b[1]), Z(b[5]), cols[n])
    q = part["SEN6x QT 위"]
    r(X(q[0]), Z(q[4]), X(q[1]), Z(q[5]), "white", dash=True)
    b = cab["GH 플러그 (SEN68 선)"]
    r(X(b[0]), Z(b[4]), X(b[1]), Z(b[5]), "#7cc47c")
    b = cab["SEN68 선 (PCB 쪽 틈)"]
    r(X(b[0]), Z(b[4]), X(b[1]), Z(b[5]), "#b7e0b7", dash=True)
    o.append(f"<path d='M{X(30):.1f},{Z(26.0):.1f} L{X(30):.1f},{Z(25.3):.1f} L{X(20.5):.1f},{Z(25.3):.1f} L{X(19.4):.1f},{Z(B_Z0 - 1.5):.1f}' "
             "fill='none' stroke='#1d7a1d' stroke-width='3'/>")
    lx = X(g.IN_W) + 150                                  # 설명은 오른쪽에 모아 선으로 이음
    lab = [("GH 플러그 + 선 3 → PCB 쪽", X(19.4), Z(B_Z0 - 1.5), 24.0),
           ("SEN68 선: 면 B → PCB 쪽 틈 3.2 (옆은 SEN6x 보드가 막음)", X(30), Z(25.3), 27.0),
           ("SEN6x QT (위 변) → PCB QT2", X(19.9), Z((B_Z0 + B_Z1) / 2), 33.0),
           ("점퍼 캡 VIN–3Vo (핀 줄, 3.3V 전용)", X(15), Z(PIN_Z), 38.5),
           ("SEN6x 보드 (부품면이 SHT45 쪽, SEN68 옆면에 테이프)", X(22.4), Z(40), 42.0),
           ("SHT45 보드 (칩이 뒷벽 구멍 바로 앞, 테이프 ㄷ자)", X(5), Z(g.STACK_SHT_Z + 0.8), 46.5)]
    for s_, x, y, ly in lab:
        o.append(f"<path d='M{x:.1f},{y:.1f} L{lx - 6:.1f},{Z(ly):.1f}' stroke='#c00' stroke-width='1' fill='none'/>")
        o.append(f"<circle cx='{x:.1f}' cy='{y:.1f}' r='3' fill='#c00'/>")
        t(lx, Z(ly) + 4, s_, 13)
    hits, near = check()
    yy = Z(g.WALL_IN + g.WALL_T) + 34
    for k_, v in [("옆 공기 길 (SHT45 끝 ↔ SEN6x 판)", near["SHT45 보드 끝 ↔ SEN6x 보드 (옆, 공기 길)"]),
                  ("점퍼 캡 ↔ SHT45 QT", near["점퍼 캡 ↔ SHT45 QT (3D)"]),
                  ("GH 플러그 ↔ PCB 뒷면 케이블 타이 띠", near["GH 플러그 ↔ 케이블 타이 띠"]),
                  ("GH 플러그 3 끝 ↔ PCB 뒷면", near["GH 플러그 끝 ↔ PCB 뒷면"]),
                  ("SEN68 선 ↔ 저항 자리 1 리드 끝 (ALT_BO는 안 닮)", near["SEN68 선 ↔ 저항 자리 1 리드 끝 (ALT_BO는 안 닮)"])]:
        t(ox, yy, f"· {k_}: {v:.2f}", 13)
        yy += 20

    # 2. 뒤에서 본 모습 (뒷벽 떼고, X는 뒤에서 보니 좌우 반대 → 앞에서 본 X로 그리고 표시)
    ox2, oy2 = 1340, 140
    K2 = 6.5
    XX = lambda x: ox2 + x * K2                           # noqa: E731
    YY = lambda y: oy2 + (60 - y) * K2                    # noqa: E731
    t(ox2, oy2 - 22, "2. 앞에서 본 X·Y (뒷면 부품만, 위 = 뚜껑)", 15, w="bold")
    r(XX(0), YY(60), XX(g.IN_W), YY(0), "none", "#888")
    r(XX(s[0]), YY(s[1] + s[3]), XX(s[0] + s[2]), YY(s[1]) if s[1] < 60 else YY(60), "#cfe3cf")
    t(XX(37), YY(40), "SEN68", 15, "middle", w="bold")
    ze = g.ZE_XY
    r(XX(ze[0]), YY(min(ze[1] + 25.4, 60)), XX(ze[0] + 22.4), YY(ze[1]), "none", "#c86400", dash=True)
    t(XX(12), YY(45), "ZE07 (PCB에)", 12, "middle", c="#c86400")
    r(XX(SX0), YY(SY1), XX(SX1), YY(SY0), "#c99be0")
    o.append(f"<circle cx='{XX(SX0 + g.BO_W / 2):.1f}' cy='{YY((SY0 + SY1) / 2):.1f}' r='{5 * K2:.1f}' fill='none' stroke='#c00' stroke-width='1.6' stroke-dasharray='5 3'/>")
    t(XX(SX0 + g.BO_W / 2), YY(4.5), "SHT45 보드", 13, "middle", w="bold")
    t(XX(SX0 + g.BO_W / 2), YY(20.5), "뒷벽 구멍 Ø10", 11, "middle", c="#c00")
    r(XX(B_PCB - GH_H), YY(BY1), XX(SEN_X), YY(BY0), "#3a3f9a")
    t(XX(SEN_X) + 4, YY(BY0) - 4, "SEN6x 보드 (세움)", 12)
    for q in (g.QT1, g.QT2):
        r(XX(q[1]), YY(q[2] + q[4]), XX(q[1] + q[3]), YY(q[2]), "white")
        t(XX(q[1] + q[3] / 2), YY(q[2] + q[4]) - 4, f"PCB {q[0]}", 11, "middle")
    o.append(f"<path d='M{XX(9.2):.1f},{YY(SY1):.1f} C{XX(9.2):.1f},{YY(30):.1f} {XX(4.4):.1f},{YY(30):.1f} {XX(4.4):.1f},{YY(29.2):.1f}' fill='none' stroke='#1d7a1d' stroke-width='3'/>")
    o.append(f"<path d='M{XX(20.1):.1f},{YY(BY1):.1f} C{XX(20.1):.1f},{YY(31):.1f} {XX(17.4):.1f},{YY(31):.1f} {XX(17.4):.1f},{YY(29.2):.1f}' fill='none' stroke='#1d7a1d' stroke-width='3'/>")
    t(ox, Z(g.WALL_IN + g.WALL_T) + 154, "초록 선: SHT45 QT → PCB QT1, SEN6x 보드 QT → PCB QT2 (둘 다 레일 B 3.3V, 보유 QT 케이블)", 12)
    t(ox, Z(g.WALL_IN + g.WALL_T) + 174, "PCB QT 커넥터 3개 (QT1·QT2·QT3) 그대로, A2는 QT1도 실장. SEN68 ↔ SEN6x 보드 GH, PCB GH J10은 비움", 12)
    t(ox, Z(g.WALL_IN + g.WALL_T) + 194, "두 보드 사이 핀헤더 없음 (연선 커넥터만). 보드 아래 QT는 바닥과 1.6이라 안 씀", 12)
    o.append("</svg>")
    return "\n".join(o)


if __name__ == "__main__":
    hits, near = check()
    print("A2 겹침:", hits or "없음")
    for k, v in near.items():
        print(f"  {k}: {v:.2f}")
    print(f"SEN6x 보드 Z {B_Z0}~{B_Z1:.2f} (뒷벽에서 {g.WALL_IN - B_Z1:.2f}), 핀 줄 Z {PIN_Z:.1f}, 부품면 X {B_PCB:.1f}")
    (g.OUT / "concept-side-mount.svg").write_text(svg(), encoding="utf-8")
