"""레인 소켓 배치안 (판1) → docs/lane-socket-option.svg — 판1 정면 + 옆에서 본 단면 (사용자 승인 2026-12-05 → 케이스 생성기 적용됨, 이 그림은 승인 기록·옆 단면 참고용)

2026-12-05 사용자 정정: "레인 판이 그렇게 넓지 않아. 핀헤더 바닥에 PCB 판 붙인 수준. 판1에 레인을 깔텐데, 높이 순서대로
GND/3.3V/5V를 깔면 AMS1117 모듈을 판1에서 옆으로 세워서 우측에서 좌측으로 레인에 꽂을 수 있을 거야."
해석: 레인 = 눕힌 암 핀헤더 3개를 판1 위로 쌓은 것 (Z = 높이, 아래부터 GND · 3.3V · 5V, 2.54 간격) + 핀 꼬리 쪽(왼쪽)에 세운 좁은 PCB 띠
(같은 높이 핀끼리 이어 한 줄 = 한 net). 입구는 모두 오른쪽(+X). AMS1117은 세워서 (모듈 PCB가 판1에 수직, X–Z 면) 앵글 핀 3개가
높이 방향으로 늘어섬 → 위 VIN = 5V, 가운데 VOUT = 3.3V, 아래 GND = GND 줄에 오른쪽에서 꽂음.
(모듈을 세우면 앵글 핀 줄은 판1에 수직(Z)이 됨 — 핀이 Y로 늘어서려면 모듈이 판1과 평행이어야 함.)
값: 실측은 생성기 상수, 가정 3). 실행: python docs/gen_lane_socket_option.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_fold_case_draft as g   # noqa: E402

P = 2.54
# 가정 3)
HDR_L = 8.5              # 직선 암 핀헤더 몸통 높이 (눕히면 X 길이)
STRIP_T = 1.6            # 세운 PCB 띠 두께 (X)
HOUSING, BEND = 14.0, 5.0   # 듀폰·점퍼 수 하우징 길이, 선 굽힘 반경
AMS_HDR_OUT = 3.0        # 앵글 핀헤더 플라스틱이 콘덴서 면 밖으로 나온 두께 (높이 7 − 모듈 4)
AMS_IN = 1.0             # 꽂은 뒤 모듈 PCB 끝 ↔ 소켓 입구 3)
AMS_W, AMS_L, AMS_T = 8.3, g.AMSM_L, g.AMSM_T   # 8.3 실측 (2026-12-05), 핀은 폭 가운데 3)
CAP_D, CAP_L = 8.2, 12.3  # 470µF 실측
DIV = g.DIV               # 분압 (7 × 13.5 × 3) 3)
FRONT = g.Z_P1 - g.Z_PLATE_B - g.WIRE_CLR   # 판1 앞 공간 (테이프 포함) 9.2

# 레인 덩어리 2개: (이름, 아래부터 줄 3개, 칸 Y (아래부터), {(줄, 칸): 꽂는 것})
X_STRIP = 13.5                       # 세운 PCB 띠 왼쪽 면
X_ENT = X_STRIP + STRIP_T + HDR_L    # 소켓 입구 (오른쪽)
# 2026-12-05 사용자: 전원 덩어리 아래 (전원은 아래 NodeMCU에서 옴), 신호 덩어리 위 (SCL·SDA가 경첩 1 따냄에 가까움).
# 신호도 같은 방식: 아래부터 GND / SCL / SDA.
BLOCKS = [
    ("전원", ("GND", "3.3V", "5V"), [50.0, 50.0 + P, 50.0 + 2 * P],
     {(0, 0): "AMS GND", (1, 0): "AMS VOUT", (2, 0): "AMS VIN",
      (0, 1): "NodeMCU GND", (1, 1): "QT② 3.3V", (2, 1): "NodeMCU 5V",
      (0, 2): "ZE07 GND", (1, 2): "(빈)", (2, 2): "ZE07 Vin"}),
    ("신호", ("GND", "SCL", "SDA"), [59.0, 59.0 + P, 59.0 + 2 * P],
     {(0, 0): "NodeMCU GND", (1, 0): "NodeMCU SCL", (2, 0): "NodeMCU SDA",
      (0, 1): "QT② GND", (1, 1): "QT② SCL", (2, 1): "QT② SDA",
      (0, 2): "(빈)", (1, 2): "(빈)", (2, 2): "(빈)"}),
]
COL = {"5V": "#b71c1c", "3.3V": "#e53935", "GND": "#263238", "SDA": "#1e88e5", "SCL": "#f9c80e"}
AMS_COL = BLOCKS[0][2][0]            # AMS는 전원 덩어리 맨 아래 칸, 모듈 몸통은 -Y 바깥 (NodeMCU 쪽) → 다른 칸 안 막음
AMS = (X_ENT + AMS_IN, X_ENT + AMS_IN + AMS_L, AMS_COL - AMS_HDR_OUT - AMS_T, AMS_COL + P / 2 - 0.2)   # 정면 투영 (Y = 두께 방향)
CAPS = [(0.5, 0.5 + CAP_L, 37.3 + k * 8.5, 37.3 + k * 8.5 + CAP_D, nm) for k, nm in
        enumerate(("470µF 3.3V", "470µF 3.3V", "470µF 5V", "470µF 5V"))]   # 띠 왼쪽 (납땜 면 쪽), 다리 → 띠 뒤 납땜
DIVB = (0.5, 0.5 + DIV[1], 72.2, 72.2 + DIV[0], "분압 2조")              # 띠 왼쪽 위, 선 → 띠 뒤 납땜, 탭 → IO34·35
OBST = [(g.MCU_X0, g.MCU_X0 + g.MCU_L, g.MCU_Y0, g.MCU_Y0 + g.MCU_W, "NodeMCU-32S"),
        (37.75, 50.4, 37.0, 47.0, "안테나 비움"),
        (g.HOLE_XC - g.HOLE_W / 2, g.HOLE_XC + g.HOLE_W / 2, g.HOLE_Y[0], g.HOLE_Y[1], "경첩 1 따냄")]
INSERTS = [z for z in g.TFT_ZONES if z[5] == "TFT 인서트"]


def ov(a, b):
    return a[0] < b[1] and b[0] < a[1] and a[2] < b[3] and b[2] < a[3]


def row_z(i):
    return g.TAPE_T + (i + 0.5) * P   # 줄 i 중심 높이 (판1 위)


def checks():
    ok, warn = [], []
    stack = g.TAPE_T + 3 * P
    (ok if stack <= FRONT else warn).append(f"깊이 레인 3단 (테이프 {g.TAPE_T:g} + 2.54 × 3) {stack:.2f} ≤ 판1 앞 {FRONT:.1f}")
    zc = row_z(1)
    z0, z1 = zc - AMS_W / 2, zc + AMS_W / 2
    (ok if z1 <= FRONT and z0 >= 0 else warn).append(f"깊이 AMS1117 세움 (폭 {AMS_W:g}, 핀 가운데 3)) Z {z0:.2f}~{z1:.2f} ≤ {FRONT:.1f}")
    others = [(c[0], c[1], c[2], c[3], c[4]) for c in CAPS] + [DIVB] + OBST
    for b in BLOCKS:
        ys = b[2]
        hz = (X_ENT, X_ENT + HOUSING, ys[0] - P / 2, ys[-1] + P / 2)
        for o in others:
            if ov(hz, o[:4]):
                warn.append(f"{b[0]} 덩어리 하우징 구역 ↔ {o[4]}")
        lim = g.HOLE_XC - g.HOLE_W / 2 if hz[3] > g.HOLE_Y[0] else g.IW
        room = lim - hz[1]
        (ok if room >= BEND else warn).append(f"{b[0]} 덩어리: 하우징 {HOUSING:g} 끝 X {hz[1]:.1f} → 옆벽·따냄까지 {room:.1f} (굽힘 {BEND:g} 3))")
    for o in others:
        if ov(AMS, o[:4]):
            warn.append(f"AMS1117 ↔ {o[4]}")
    ok.append(f"AMS1117 X {AMS[0]:.1f}~{AMS[1]:.1f}, 정면 투영 Y {AMS[2]:.1f}~{AMS[3]:.1f} (모듈 몸통은 칸 바깥 -Y, 다른 칸 안 막음)")
    for c in CAPS + [DIVB]:
        h = g.TAPE_T + (CAP_D if c in CAPS else DIV[2])
        for z in INSERTS:
            if ov(c[:4], z[:4]) and h > g.Z_P1 - z[4] - g.WIRE_CLR:
                warn.append(f"{c[4]} ↔ TFT 인서트 깊이")
        for o in OBST:
            if ov(c[:4], o[:4]):
                warn.append(f"{c[4]} ↔ {o[4]}")
    ok.append(f"470µF 눕힘 {g.TAPE_T + CAP_D:.1f} ≤ {FRONT:.1f}, TFT 인서트 자리 피함")
    need = {"5V": 3, "3.3V": 2, "GND": 5, "SDA": 2, "SCL": 2}   # GND: AMS·ZE07·QT②·NodeMCU 두 가닥 (두 덩어리)
    have = {}
    for b in BLOCKS:
        for (i, _c), v in b[3].items():
            if not v.startswith("("):
                have[b[1][i]] = have.get(b[1][i], 0) + 1
    ok.append("칸: " + ", ".join(f"{k} {have.get(k, 0)}/{n}" for k, n in need.items())
              + f" (덩어리마다 3핀 × 3줄, 빈 칸 {sum(1 for b in BLOCKS for v in b[3].values() if v.startswith('('))})")
    return ok, warn


def svg():
    S, M = 7.0, 30
    W, H = g.IW * S + 2 * M + 470, g.IH * S + 2 * M + 40
    X = lambda x: M + x * S
    Y = lambda y: M + 20 + (g.IH - y) * S
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W:.0f}" height="{H:.0f}" viewBox="0 0 {W:.0f} {H:.0f}" '
         f'font-family="Malgun Gothic, sans-serif"><rect width="100%" height="100%" fill="#fff"/>']

    def t(x, y, s, sz=9, c="#222", w=400, a="start"):
        s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
        o.append(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{sz}" fill="{c}" font-weight="{w}" text-anchor="{a}">{s}</text>')

    def rr(x0, y0, w, h, fill, stroke="#555", dash="", op=1.0):
        d = f' stroke-dasharray="{dash}"' if dash else ""
        o.append(f'<rect x="{x0:.1f}" y="{y0:.1f}" width="{w:.1f}" height="{h:.1f}" fill="{fill}" fill-opacity="{op}" stroke="{stroke}" stroke-width="1"{d}/>')

    def r(x0, x1, y0, y1, fill, stroke="#555", dash="", op=1.0):
        rr(X(x0), Y(y1), (x1 - x0) * S, (y1 - y0) * S, fill, stroke, dash, op)
    t(M, 18, "레인 소켓 배치안 (승인 기록) — 판1 정면 + 옆 단면 · 2026-12-05 케이스 생성기에 적용됨 (기준 = fold-panel-wiring.svg)", 12, w=700)
    t(M, 34, "적용 때 바뀜: AMS1117 전원 맨 위 칸·몸통 +Y, 분압 전원 레인 아래, 전원 4칸 (TFT GND·VCC 추가), NodeMCU 두 번째 GND 뺌", 10, "#c62828", 700)
    r(0, g.IW, 0, g.IH, "#fafafa", "#000")
    for x0, x1, y0, y1, nm in OBST:
        r(x0, x1, y0, y1, "#e0e0e0" if "Node" in nm else "#fff3e0", "#888", "" if "Node" in nm else "4,3")
        t(X((x0 + x1) / 2), Y((y0 + y1) / 2), nm, 9, "#555", 400, "middle")
    for z in INSERTS:
        r(z[0], z[1], z[2], z[3], "none", "#bbb", "2,2")
    for b in BLOCKS:
        name, rows, ys, slots = b
        y0, y1 = ys[0] - P / 2, ys[-1] + P / 2
        r(X_STRIP, X_STRIP + STRIP_T, y0 - 0.6, y1 + 0.6, "#2e7d32", "#1b5e20")          # 세운 PCB 띠
        r(X_STRIP + STRIP_T, X_ENT, y0, y1, "#111", "#000")                                # 눕힌 핀헤더 3단 (위에서 보면 맨 위 줄)
        t(X(X_ENT + HOUSING) + 4, Y((y0 + y1) / 2) + 3, f"{name} 레인 (3핀 × 3단)", 8, "#000", 700)
        for c, y in enumerate(ys):
            used = [slots[(i, c)] for i in range(3) if not slots[(i, c)].startswith("(")]
            if any(u.startswith("AMS") for u in used):
                continue
            if used:
                r(X_ENT, X_ENT + HOUSING, y - 1.1, y + 1.1, "#90caf9", "#1565c0", "", 0.6)
        o.append(f'<rect x="{X(X_ENT):.1f}" y="{Y(y1):.1f}" width="{HOUSING * S:.1f}" height="{(y1 - y0) * S:.1f}" fill="none" stroke="#1565c0" stroke-dasharray="5,3"/>')
    r(*AMS, "#c8e6c9", "#2e7d32")
    t(X((AMS[0] + AMS[1]) / 2), Y(AMS[2]) + 10, "AMS1117 세움 (칩 면 -Y)", 7.5, "#1b5e20", 700, "middle")
    for c in CAPS:
        r(c[0], c[1], c[2], c[3], "#d1c4e9", "#4527a0")
        t(X((c[0] + c[1]) / 2), Y((c[2] + c[3]) / 2) + 3, c[4], 8, "#311b92", 700, "middle")
    r(*DIVB[:4], "#ffe082", "#8d6e63")
    t(X((DIVB[0] + DIVB[1]) / 2), Y((DIVB[2] + DIVB[3]) / 2) + 3, "분압 2조", 8, "#5d4037", 700, "middle")
    t(X(14), Y(80.4), "470µF·분압: 띠 왼쪽, 다리·선은 띠 뒤 납땜", 7.5, "#311b92")
    for y, lab in ((g.RELIEF_Y["ZE_VIN"], "ZE07 Vin·GND 듀폰 → 전원 레인 (아래), TXD → IO16 납땜"), (g.QT2_SLIT_Y, "QT② 끝 듀폰: SDA·SCL·GND → 신호 (위), 3.3V → 전원")):
        o.append(f'<line x1="{X(g.HOLE_XC):.1f}" y1="{Y(y):.1f}" x2="{X(40):.1f}" y2="{Y(y):.1f}" stroke="#2e7d32" stroke-width="2"/>')
    for k, lab in enumerate(("경첩 1 따냄에서: ZE07 Vin·GND 듀폰 → 전원 레인 (아래), TXD → IO16 납땜",
                             "QT② 끝 듀폰: SDA·SCL·GND → 신호 레인 (위), 3.3V → 전원 레인")):
        t(X(14), Y(84.0 - k * 1.8), lab, 7.5, "#2e7d32")
    t(X(25), Y(g.MCU_Y0 + g.MCU_W) + 12, "NodeMCU 핀 납땜 → 점퍼 수 핀 5V·GND·SDA·SCL (레인), 분압 탭 → IO34·35 납땜", 7.5, "#333", 400, "middle")

    # 칸 표
    xx = X(g.IW) + 14
    yy = M + 50
    t(xx, yy, "칸 (오른쪽에서 꽂음, 칸 = 아래 Y부터, 단 = 판1에서 높이)", 10, "#000", 700)
    for b in BLOCKS:
        name, rows, ys, slots = b
        yy += 16
        t(xx, yy, f"{name} 레인", 9, "#000", 700)
        for i in (2, 1, 0):
            yy += 12
            t(xx + 8, yy, f"{i + 1}단 {rows[i]}: " + " · ".join(slots[(i, c)] for c in range(3)), 8, COL[rows[i]] if rows[i] != "SCL" else "#9e7c00")
    # 옆 단면 (Y 방향으로 봄: 가로 = X, 세로 = Z)
    SS = 9.0
    ox, oy = xx, yy + 48
    t(ox, oy - 14, "옆 단면 (전원 레인 AMS 칸, 가로 X · 세로 판1에서 높이 Z)", 9, "#000", 700)
    ZX = lambda x: ox + (x - X_STRIP + 2) * SS
    ZZ = lambda z: oy + (FRONT + 1.5 - z) * SS
    o.append(f'<line x1="{ZX(X_STRIP - 2):.1f}" y1="{ZZ(0):.1f}" x2="{ZX(X_ENT + AMS_L + 3):.1f}" y2="{ZZ(0):.1f}" stroke="#000" stroke-width="2"/>')
    t(ZX(X_STRIP - 2), ZZ(0) + 12, "판1", 8)
    o.append(f'<line x1="{ZX(X_STRIP - 2):.1f}" y1="{ZZ(FRONT):.1f}" x2="{ZX(X_ENT + AMS_L + 3):.1f}" y2="{ZZ(FRONT):.1f}" stroke="#c62828" stroke-dasharray="5,3"/>')
    t(ZX(X_STRIP - 2), ZZ(FRONT) - 3, f"판1 앞 공간 끝 {FRONT:.1f} (TFT 받침판 + 틈)", 7.5, "#c62828")
    rr(ZX(X_STRIP - 1), ZZ(g.TAPE_T), (X_ENT - X_STRIP + 1) * SS, g.TAPE_T * SS, "#eee", "#999")
    rr(ZX(X_STRIP), ZZ(g.TAPE_T + 3 * P + 0.4), STRIP_T * SS, (3 * P + 0.4) * SS, "#2e7d32", "#1b5e20")
    names = BLOCKS[0][1]
    for i in range(3):
        rr(ZX(X_STRIP + STRIP_T), ZZ(g.TAPE_T + (i + 1) * P), HDR_L * SS, P * SS, "#222", "#000")
        t(ZX(X_STRIP + STRIP_T) + HDR_L * SS / 2, ZZ(row_z(i)) + 3, names[i], 8, "#fff", 700, "middle")
        o.append(f'<line x1="{ZX(X_ENT - 6):.1f}" y1="{ZZ(row_z(i)):.1f}" x2="{ZX(X_ENT + AMS_IN):.1f}" y2="{ZZ(row_z(i)):.1f}" stroke="#c9a227" stroke-width="2"/>')
    zc = row_z(1)
    rr(ZX(AMS[0]), ZZ(zc + AMS_W / 2), AMS_L * SS, AMS_W * SS, "#c8e6c9", "#2e7d32", "", 0.85)
    for i, pn in enumerate(("GND", "VOUT", "VIN")):
        t(ZX(AMS[0]) + 4, ZZ(row_z(i)) + 3, pn, 7.5, "#1b5e20", 700)
    t(ZX(AMS[0]) + AMS_L * SS / 2 + 14, ZZ(zc) + 3, f"AMS1117 세움 (폭 {AMS_W:g})", 8, "#1b5e20", 700, "middle")
    oy2 = ZZ(0) + 30
    ok, warn = checks()
    t(ox, oy2, f"검사 (경고 {len(warn)})", 10, "#000", 700)
    for s in warn + ok:
        oy2 += 13
        t(ox, oy2, ("경고: " if s in warn else "") + s, 7.5, "#c62828" if s in warn else "#2e7d32")
    oy2 += 18
    for s in ["3) 가정: 핀헤더 8.5, PCB 띠 1.6, 하우징 14, 굽힘 5, AMS 핀은 폭 가운데, 핀헤더 플라스틱 3",
              "레인 = 눕힌 암 핀헤더 3단 + 왼쪽 세운 PCB 띠 (같은 단 핀끼리 이음). 20 × 20 레인 기판 가정은 버림",
              "모듈을 세우면 앵글 핀 줄이 판1에 수직 → 레인 줄은 판1 위로 쌓음 (높이 = Z)",
              "두 레인 GND는 NodeMCU GND 두 가닥 (또는 띠 뒤 선 하나)로 이음"]:
        t(ox, oy2, s, 7.5, "#444")
        oy2 += 12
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
