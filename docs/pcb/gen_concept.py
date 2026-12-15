"""센서 일체형 PCB 개념도 생성기 (docs/pcb/concept.md 그림).

실행: python docs/pcb/gen_concept.py  →  docs/pcb/concept-{section,front,back-alt,back-base}.svg

- 값은 모두 개념 단계 어림 (실측·회로도 전). 맨 위 상수에서 고침
- 좌표: 케이스 안쪽 기준 (design.md DES-HW-01과 같음)
  X = 폭 (왼쪽 옆벽 안쪽 0 → 51), Y = 높이 (바닥 위 0 → 86), Z = 깊이 (앞벽 안쪽 0 → 뒤)
- 선만 검은색 (docs/parts 도면 규칙), 가정 외곽은 파선, 영역 구분은 회색 빗금
"""
from pathlib import Path

OUT = Path(__file__).resolve().parent

# ── 케이스 안쪽 (지금 v2) ─────────────────────────────
IN_W, IN_H = 51.0, 86.0

# ── 깊이 쌓기 (Z, 어림) ───────────────────────────────
TFT_BACK = 5.6          # TFT SD 슬롯 뒷면 (DES-HW-08)
TFT_PIN_TIP = 10.9      # TFT 핀 끝 (DES-HW-01)
TFT_HDR_BOT = 8.1       # TFT 헤더 플라스틱 아래 끝 (어림)
TFT_SOCKET = 8.5        # PCB 앞면의 1×14 암 소켓 높이 (일반품)
# 꽂는 MCU 보드 (ESP32-S3 SuperMini 23.5 × 18, espboards). 쌓기 = 낮은 암 소켓 + 수 헤더 플라스틱 + 보드 + 위 부품(USB-C)
LOW_SOCKET, HDR_PLASTIC, BOARD_T, BOARD_TOP = 5.0, 2.5, 1.6, 3.2   # 모두 가정, 실측 필요
MCU_STACK = LOW_SOCKET + HDR_PLASTIC + BOARD_T + BOARD_TOP          # = 12.3 (일반 소켓 8.5면 15.8)
MOD_W, MOD_H = 23.5, 18.0   # 보드를 눕혀 USB-C가 왼쪽 옆벽, 안테나가 오른쪽 끝
PCB_T = 1.6
PCB_FRONT = max(TFT_HDR_BOT + TFT_SOCKET, TFT_BACK + MCU_STACK)   # = 17.9 (MCU 쌓기가 정함)
PCB_BACK = PCB_FRONT + PCB_T
ZE_SOCKET = 4.3         # 2.0mm 암 헤더 높이 (부품 고르면 바꿈) ≥ 전극 돌출 3.45
ZE_PCB, ZE_CAN = 1.6, 16.7
ZE_TOP = PCB_BACK + ZE_SOCKET + ZE_PCB + ZE_CAN
SEN68_T = 21.3
SEN68_GAP = 1.0         # PCB 뒷면 ↔ SEN6x 면 B (SEN63C·SEN68 같은 외형)
TAPE = 1.0
WALL_IN = PCB_BACK + SEN68_GAP + SEN68_T + TAPE
WALL_T = 3.0
SCD41_H = 6.5           # (대안 구성) LGA 몸체 높이 (데이터시트 그림 3, 어림)
ZE08_W, ZE08_H, ZE08_T = 24.0, 30.0, 20.0   # ZE08-CH2O 크기 **가정** (매뉴얼 사본에 치수 없음, 실측 필요)
BUZ = 8.5               # MLT-8530 8.5 × 8.5 × 3.3 (LCSC C94599)
BUZ_T = 3.3

# ── 보유 브레이크아웃 (docs/parts, Adafruit 보드 파일) ─────
BO_W, BO_H = 17.78, 25.4        # Adafruit 5665·6331을 세로로 돌려 꽂음
BO_SOCKET, BO_SPACER = 5.0, 8.5  # 낮은 1×5 암 소켓 + 긴 핀 연장 헤더 (SHT45만 꽂을 때), 가정
SHT_BO_T = 4.8                  # 부품 포함 두께
SHT_TOP = PCB_BACK + BO_SOCKET + BO_SPACER + HDR_PLASTIC + SHT_BO_T
SEN_BO_TOP = PCB_BACK + BO_SOCKET + HDR_PLASTIC + 5.9   # SEN6x 브레이크아웃 (자기 자리)
SHT_CHIP = SHT_TOP - SHT_BO_T + 1.6 + 0.5      # SHT45 칩 윗면
SCD_W, SCD_H, SCD_T, SCD_SOCKET = 22.2, 13.2, 7.85, 8.5
SCD_TOP = PCB_BACK + SCD_SOCKET + HDR_PLASTIC + SCD_T

# ── 면 배치 (X, Y, 폭, 높이), 앞에서 본 좌표 ──────────
FRONT = [  # PCB 앞면 (TFT 쪽) = 열 칸
    ("", 18.0, 58.0, 5.5, MOD_H, "hatch"),
    ("S3 SuperMini (소켓)", 0.0, 58.0, MOD_W, MOD_H, "solid"),
    ("TFT 1×14 암 소켓", 8.0, 78.0, 35.6, 4.0, "solid"),
    ("LDO A·B·C", 28.0, 39.0, 20.0, 7.0, "solid"),
    ("분압·벌크 캡", 3.0, 42.0, 20.0, 7.0, "solid"),
    ("부저", 3.0, 31.0, BUZ, BUZ, "solid"),
    ("구동", 13.0, 33.0, 10.0, 4.5, "solid"),
]
SHT_XY, SCD_XY, ZE_XY = (1.0, 1.0), (27.5, 57.0), (0.8, 27.5)
SEN_BO_XY = (1.0, 54.3)
SEN_AREA = (24.2, 0.5, 25.6, 55.2, "dash")
ZE07 = ("ZE07 (2.0 소켓)", *ZE_XY, 22.4, 25.4, "solid")
SHT_BO = ("SHT45 브레이크아웃", *SHT_XY, BO_W, BO_H, "solid")
SEN_BO = ("SEN6x 브레이크아웃", *SEN_BO_XY, BO_W, BO_H, "solid")
SCD_BO = ("SCD41 모듈", *SCD_XY, SCD_W, SCD_H, "solid")
SHT_CHIP_SITE = ("SHT45 칩", 6.4, 10.2, 7.0, 7.0)
SCD_CHIP_SITE = ("SCD41 칩", 29.1, 58.5, 10.1, 10.1)
GH_SITE = ("GH", 9.0, 61.5, 4.5, 11.0)
SHT_0R = ("0Ω", 14.4, 11.2, 3.2, 5.0)
SCD_0R = ("0Ω", 41.5, 60.0, 3.2, 5.0)
QT = ("QT", 19.3, 10.0, 4.5, 8.0, "solid")
SGP = ("SGP", 19.6, 2.0, 3.8, 6.0, "solid")
ZE08 = ("ZE08 (크기 가정)", 25.0, 55.9, ZE08_W, ZE08_H, "dash")
SMT = [(*c, "solid") for c in (SHT_CHIP_SITE, SHT_0R, GH_SITE)]
SMT_SCD = [(*c, "solid") for c in (SCD_CHIP_SITE, SCD_0R)]
# 변형 이름 → (채우는 것, 그 변형에서 비우는 자리)
VARIANTS = {
    "ALT_BO": ([("SEN68 (뒷벽)", *SEN_AREA), SHT_BO, SEN_BO, SCD_BO, ZE07, QT],
               [SHT_CHIP_SITE, SHT_0R, GH_SITE, SCD_CHIP_SITE, SCD_0R]),
    "ALT_SMT": ([("SEN68 (뒷벽)", *SEN_AREA), ZE07] + SMT + SMT_SCD, []),
    "BASE_BO": ([("SEN63C (뒷벽)", *SEN_AREA), SHT_BO, SEN_BO, ZE07, QT, SGP, ZE08],
                [SHT_CHIP_SITE, SHT_0R, GH_SITE]),
    "BASE_SMT": ([("SEN63C (뒷벽)", *SEN_AREA), ZE07, SGP, ZE08] + SMT, []),
}
# 소켓 위에 떠 있는 것은 소켓 자리만 PCB 면에 닿음 (X, Y, 폭, 높이)
SOCKETS = {
    "SHT45 브레이크아웃": [("1×5", SHT_XY[0] + 1.3, SHT_XY[1] + 6.2, 2.5, 13.0)],
    "SEN6x 브레이크아웃": [("1×5", SEN_BO_XY[0] + 1.3, SEN_BO_XY[1] + 6.2, 2.5, 13.0)],
    "SCD41 모듈": [("1×4", SCD_XY[0] + SCD_W - 2.5, SCD_XY[1] + 1.4, 2.5, 10.4)],
    "ZE07 (2.0 소켓)": [("2.0 줄1", 0.8, 27.8, 22.4, 2.0), ("2.0 줄2", 0.8, 50.6, 22.4, 2.0)],
}
HOLES = [  # 뒷벽 개구부 (X, Y 중심, 지름)
    (SHT_XY[0] + BO_W / 2, SHT_XY[1] + BO_H / 2, 7),
    (SCD_XY[0] + 6.6, SCD_XY[1] + SCD_H / 2, 10),
    (ZE_XY[0] + 11.2, ZE_XY[1] + 12.7, 12),
]
# 반대면으로 나오는 THT 납땜 끝 (X, Y, 폭, 높이)
TAILS_BACK = [("MCU 줄1", 0.5, 58.9, 22.5, 1.0), ("MCU 줄2", 0.5, 74.1, 22.5, 1.0),
              ("TFT", 8.0, 79.5, 35.6, 1.0)]
TAILS_FRONT = [("ZE07 줄1", 0.8, 28.3, 22.4, 1.0), ("ZE07 줄2", 0.8, 51.1, 22.4, 1.0),
               ("SHT45 1×5", 3.0, 7.0, 1.1, 13.4),
               ("SEN6x 1×5", 3.0, 60.3, 1.1, 13.4), ("SCD41 1×4", 47.9, 58.4, 1.1, 10.4)]


def hit(a, b):
    return (min(a[1] + a[3], b[1] + b[3]) - max(a[1], b[1]) > 1e-6
            and min(a[2] + a[4], b[2] + b[4]) - max(a[2], b[2]) > 1e-6)


def overlaps():
    """정면 겹침: 같은 면 부품끼리, 반대면 납땜 끝, 그리고 비운 자리의 패드 ↔ 꽂는 소켓."""
    out = []
    groups = [("앞면", [i for i in FRONT if i[0]], [])] + [(k, *v) for k, v in VARIANTS.items()]
    for label, items, empty in groups:
        feet = [(f"{a[0]}/{f[0]}", *f[1:]) for a in items for f in SOCKETS.get(a[0], [])]
        flat = [a for a in items if a[0] not in SOCKETS and "뒷벽" not in a[0]]
        for i, a in enumerate(items):
            if a[1] < 0 or a[2] < 0 or a[1] + a[3] > IN_W or a[2] + a[4] > IN_H:
                out.append(f"{label}: {a[0]} 판 밖")
            out += [f"{label}: {a[0]} × {b[0]}" for b in items[i + 1:] if hit(a, b)]
        tails = TAILS_FRONT if label == "앞면" else TAILS_BACK
        # 떠 있는 MCU 보드 아래로 나오는 납땜 끝은 괜찮음 (아래 틈 7.5) → MCU는 소켓 두 줄만 봄
        low = [a for a in flat if not a[0].startswith("S3")]
        if label == "앞면":
            low += [("MCU " + t[0], *t[1:]) for t in TAILS_BACK[:2]]
        out += [f"{label}: {a[0]} 자리에 {t[0]} 납땜 끝" for a in low + feet for t in tails if hit(a, t)]
        out += [f"{label}: 빈 자리 {e[0]} × 소켓 {f[0]}" for e in empty for f in feet if hit(e, f)]
        out += [f"{label}: 빈 자리 {e[0]}에 {t[0]} 납땜 끝" for e in empty for t in tails if hit(e, t)]
    return out


S = 5.0                 # mm → px
FONT = "font-family='Malgun Gothic, Noto Sans KR, sans-serif'"


def rect(x, y, w, h, style="solid", ox=0, oy=0):
    dash = " stroke-dasharray='6 4'" if style == "dash" else ""
    fill = "url(#hatch)" if style == "hatch" else "none"
    sw = 1.0 if style == "hatch" else 1.6
    return (f"<rect x='{ox + x * S:.1f}' y='{oy + y * S:.1f}' width='{w * S:.1f}' "
            f"height='{h * S:.1f}' fill='{fill}' stroke='black' stroke-width='{sw}'{dash}/>")


def text(x, y, s, size=11, anchor="start", ox=0, oy=0):
    return (f"<text x='{ox + x * S:.1f}' y='{oy + y * S:.1f}' font-size='{size}' {FONT} "
            f"text-anchor='{anchor}'>{s}</text>")


def head(w, h):
    return (f"<svg xmlns='http://www.w3.org/2000/svg' width='{w}' height='{h}' "
            f"viewBox='0 0 {w} {h}'><rect width='100%' height='100%' fill='white'/>"
            "<defs><pattern id='hatch' width='6' height='6' patternUnits='userSpaceOnUse' "
            "patternTransform='rotate(45)'><line x1='0' y1='0' x2='0' y2='6' stroke='#888' "
            "stroke-width='1'/></pattern><marker id='arr' markerWidth='8' markerHeight='8' "
            "refX='6' refY='4' orient='auto'><path d='M0,0 L8,4 L0,8 z'/></marker></defs>")


def arrow(x1, y1, x2, y2, ox=0, oy=0):
    return (f"<line x1='{ox + x1 * S:.1f}' y1='{oy + y1 * S:.1f}' x2='{ox + x2 * S:.1f}' "
            f"y2='{oy + y2 * S:.1f}' stroke='black' stroke-width='1.2' marker-end='url(#arr)'/>")


def section():
    """옆 단면: 가로 Z (앞 → 뒤), 세로 Y (위 = 뚜껑). y는 위가 86이 되게 뒤집음."""
    ox, oy = 170, 70
    W = 680
    H = int(oy + IN_H * S + 240)
    fy = lambda y: IN_H - y  # noqa: E731
    o = [head(W, H)]
    o.append(text(0, -9, "옆 단면 (왼쪽에서 봄, 어림) — PCB가 열 칸과 센서 칸을 나눔", 14, ox=ox, oy=oy))
    # 케이스 안쪽 경계
    o.append(rect(-3, 0, WALL_IN + WALL_T + 3, IN_H, "dash", ox, oy))
    # 앞벽 + TFT
    o.append(rect(-3, 0, 3, IN_H, "hatch", ox, oy))
    o.append(rect(0, fy(81.5), TFT_BACK, 77, "solid", ox, oy))
    o.append(text(TFT_BACK / 2, fy(40), "TFT", 11, "middle", ox, oy))
    o.append(rect(TFT_BACK, fy(81.5), TFT_HDR_BOT - TFT_BACK, 3, "solid", ox, oy))
    # PCB
    o.append(rect(PCB_FRONT, 0, PCB_T, IN_H, "hatch", ox, oy))
    o.append(text(PCB_FRONT + 0.8, IN_H + 14.5, f"PCB {PCB_FRONT:.1f}~{PCB_BACK:.1f}", 11, "middle", ox, oy))
    # MCU 모듈 (앞면, 위쪽, 직접 실장)
    o.append(rect(PCB_FRONT - LOW_SOCKET, fy(58 + MOD_H), LOW_SOCKET, MOD_H, "dash", ox, oy))
    o.append(rect(PCB_FRONT - MCU_STACK, fy(58 + MOD_H), MCU_STACK - LOW_SOCKET, MOD_H, "solid", ox, oy))
    o.append(text(-4, fy(66), "S3 SuperMini + 낮은 소켓 →", 10, "end", ox, oy))
    o.append(rect(PCB_FRONT - 1.2, fy(46), 1.2, 7, "solid", ox, oy))
    o.append(text(-4, fy(42), "LDO →", 10, "end", ox, oy))
    # TFT 연결: PCB 앞면 암 소켓에 TFT 핀을 바로 꽂음
    o.append(rect(TFT_HDR_BOT, fy(81.5), PCB_FRONT - TFT_HDR_BOT, 3, "dash", ox, oy))
    o.append(text(-4, fy(79), f"TFT 암 소켓 {PCB_FRONT - TFT_HDR_BOT:.1f} →", 10, "end", ox, oy))
    # 뒷면: 보유 브레이크아웃, ZE07 (칩 자리는 브레이크아웃 아래)
    zb = PCB_BACK
    y0 = SHT_XY[1]
    o.append(rect(zb, fy(y0 + BO_H / 2 + 7), BO_SOCKET + BO_SPACER + HDR_PLASTIC, 14, "dash", ox, oy))
    zs = zb + BO_SOCKET + BO_SPACER + HDR_PLASTIC
    o.append(rect(zs, fy(y0 + BO_H), 1.6, BO_H, "solid", ox, oy))
    o.append(rect(zs + 1.6, fy(y0 + BO_H / 2 + 0.75), 0.5, 1.5, "solid", ox, oy))
    o.append(text(zb + 8, fy(y0 + BO_H / 2), "소켓 + 연장 핀", 9, "middle", ox, oy))
    o.append(text(WALL_IN + WALL_T + 1, fy(y0 + BO_H / 2), f"← SHT45 브레이크아웃 (칩 Z {SHT_CHIP:.1f})", 10, "start", ox, oy))
    ys = SCD_XY[1]
    o.append(rect(zb, fy(ys + SCD_H), SCD_SOCKET + HDR_PLASTIC, SCD_H, "dash", ox, oy))
    o.append(rect(zb + SCD_SOCKET + HDR_PLASTIC, fy(ys + SCD_H), SCD_T, SCD_H, "solid", ox, oy))
    o.append(text(WALL_IN + WALL_T + 1, fy(ys + SCD_H / 2), f"← SCD41 모듈 (끝 Z {SCD_TOP:.1f})", 10, "start", ox, oy))
    o.append(rect(zb, fy(55.9 + ZE08_H), ZE08_T, ZE08_H, "dash", ox, oy))
    o.append(text(WALL_IN + WALL_T + 1, fy(77), "← ZE08 (파선, 기본안, 크기 가정)", 10, "start", ox, oy))
    o.append(rect(PCB_FRONT - BUZ_T, fy(31 + BUZ), BUZ_T, BUZ, "solid", ox, oy))
    o.append(text(-4, fy(34), "부저 →", 10, "end", ox, oy))
    o.append(text(-4, fy(70), "(보드 USB-C → 왼쪽 옆벽)", 10, "end", ox, oy))
    yz = ZE_XY[1]
    o.append(rect(zb, fy(yz + 25.4), ZE_SOCKET, 25.4, "solid", ox, oy))
    o.append(rect(zb + ZE_SOCKET, fy(yz + 25.4), ZE_PCB, 25.4, "solid", ox, oy))
    o.append(rect(zb + ZE_SOCKET + ZE_PCB, fy(yz + 22.7), ZE_CAN, 20, "solid", ox, oy))
    o.append(text(zb + ZE_SOCKET + ZE_PCB + ZE_CAN / 2, fy(yz + 12), "ZE07", 11, "middle", ox, oy))
    # SEN6x (뒷벽에 붙음, 다른 X 칸이라 파선)
    o.append(rect(zb + SEN68_GAP, fy(55.7), SEN68_T, 55.2, "dash", ox, oy))
    o.append(text(WALL_IN + WALL_T + 1, fy(53.5), "← SEN68 / SEN63C (파선, 다른 X 칸, 뒷벽에 붙음)", 10, "start", ox, oy))
    # 뒷벽
    o.append(rect(WALL_IN, 0, WALL_T, IN_H, "hatch", ox, oy))
    o.append(text(WALL_IN + WALL_T + 1, fy(84), "뒷벽 (포맥스, 옛 판3)", 11, "start", ox, oy))
    for _, cy, d in HOLES:
        o.append(f"<rect x='{ox + WALL_IN * S:.1f}' y='{oy + fy(cy + d / 2) * S:.1f}' width='{WALL_T * S:.1f}' "
                 f"height='{d * S:.1f}' fill='white' stroke='black' stroke-width='1'/>")
    # 공기 흐름
    for z in (8, 15):
        o.append(arrow(z, IN_H + 6, z, IN_H - 4, ox, oy))
    for z in (32, 40):
        o.append(arrow(z, IN_H + 6, z, IN_H - 4, ox, oy))
        o.append(arrow(z, 4, z, -6, ox, oy))
    o.append(arrow(8, 4, 8, -6, ox, oy))
    o.append(text(11.5, IN_H + 10, "열 칸 공기", 11, "middle", ox, oy))
    o.append(text(36, IN_H + 10, "센서 칸 공기 (아래 → 위)", 11, "middle", ox, oy))
    # 깊이 표
    rows = [
        f"TFT 뒷면 {TFT_BACK} · 핀 끝 {TFT_PIN_TIP}",
        f"TFT 뒷면 {TFT_BACK} + MCU 쌓기 {MCU_STACK:.1f} (낮은 소켓 {LOW_SOCKET}) → PCB 앞면 {PCB_FRONT:.1f} (NodeMCU 23.0, 일반 소켓이면 {TFT_BACK + MCU_STACK + 3.5:.1f})",
        f"ZE07 캔 끝 {ZE_TOP:.1f} (소켓 {ZE_SOCKET}) · SEN6x 브레이크아웃 끝 {SEN_BO_TOP:.1f} (왼쪽 위, 안 그림)",
        f"뒷벽 안쪽 {WALL_IN:.1f} → 바깥면 {WALL_IN + WALL_T:.1f} (지금 판3 53.25~55.95)",
        "Z = 앞벽 안쪽에서 mm, 모두 어림 (실측·부품 선정 뒤 case-cad가 계산)",
    ]
    for i, r in enumerate(rows):
        o.append(text(0, IN_H + 18 + i * 4.5, r, 11, "start", ox, oy))
    o.append("</svg>")
    return "\n".join(o), W, H


def zoom(svg, k):
    """글자까지 같은 비율로 키움 (viewBox는 그대로)."""
    import re
    return re.sub(r"width='(\d+)' height='(\d+)' viewBox",
                  lambda m: f"width='{int(int(m[1]) * k)}' height='{int(int(m[2]) * k)}' viewBox", svg, count=1)


def label(o, ox, oy, name, x, ty, size):
    o.append(text(x, ty, name, size, "middle", ox, oy))


def panel(o, ox, oy, title, items, empty=()):
    fy = lambda y, h: IN_H - y - h  # noqa: E731
    o.append(text(0, -3, title, 12, ox=ox, oy=oy))
    o.append(rect(0, 0, IN_W, IN_H, "solid", ox, oy))
    for name, x, y, w, h, st in items:
        o.append(rect(x, fy(y, h), w, h, st, ox, oy))
        cx, ty, size = x + w / 2, fy(y, h) + h / 2 + 0.8, 10
        if name.startswith("S3"):
            cx -= 2.6                     # 안테나 빗금 피함
        elif "브레이크아웃" in name:
            ty, size = fy(y, h) + 2.6, 9  # 아래 빈 칩 자리와 안 겹치게 위로
        elif name == "SCD41 모듈":
            ty, size = fy(y, h) + h - 0.6, 8.5
            cx = x + w - 5
        elif w < 8:
            size = 7.5
        for i, part in enumerate(name.split("|")):
            label(o, ox, oy, part, cx, ty + i * 2.6, size)
    for name, x, y, w, h in empty:
        o.append(rect(x, fy(y, h), w, h, "dash", ox, oy))
        label(o, ox, oy, name, x + w / 2, fy(y, h) + h / 2 + 0.6, 7.5)


def front():
    o = [head(430, 540)]
    items = [("S3 SuperMini|(소켓)" if i[0].startswith("S3") else i[0], *i[1:]) for i in FRONT]
    panel(o, 30, 40, "앞면 (TFT 쪽): MCU · 전원 · 화면", items)
    o.append(text(24.5, IN_H - 70, "← 빗금: 안테나, 구리 없음", 10, "start", 30, 40))
    for i, t in enumerate(("보드의 USB-C는 왼쪽 옆벽으로 (전원·업로드·로그)", "바깥 51 × 86, 앞에서 본 좌표")):
        o.append(text(0, IN_H + 5 + i * 4, t, 11, "start", 30, 40))
    o.append("</svg>")
    return zoom("\n".join(o), 1.8)


def back(kind, title):
    o = [head(640, 560)]
    for ox, suffix, sub in ((30, "_BO", "브레이크아웃형"), (340, "_SMT", "실장형")):
        items, empty = VARIANTS[kind + suffix]
        panel(o, ox, 60, f"{kind}{suffix} — {sub}", items, empty)
    o.append(text(0, -8, title, 13, ox=30, oy=60))
    for i, t in enumerate(("앞에서 비춰 본 좌표 (X 방향은 앞면 그림과 같음). 파선 작은 칸 = 이 변형에서 비우는 칩·GH 자리",
                           "GH = SEN6x 케이블 커넥터, 0Ω = 칩을 버스에서 떼는 자리 (3개), QT = SHT45를 뒷벽에 붙일 때")):
        o.append(text(0, IN_H + 5 + i * 4, t, 10, "start", 30, 60))
    o.append("</svg>")
    return zoom("\n".join(o), 1.8)


if __name__ == "__main__":
    figs = {"section": zoom(section()[0], 1.6), "front": front(),
            "back-alt": back("ALT", "뒷면 (뒷벽 쪽), 대안: SEN68 + SCD41 + SHT45 + ZE07"),
            "back-base": back("BASE", "뒷면 (뒷벽 쪽), 기본안: SEN63C + SGP40 + SHT45 + ZE08 + ZE07")}
    for name, svg in figs.items():
        (OUT / f"concept-{name}.svg").write_text(svg, encoding="utf-8")
    print(f"PCB 앞면 Z {PCB_FRONT:.1f}, 뒷면 {PCB_BACK:.1f}, 뒷벽 안쪽 {WALL_IN:.1f}")
    for n, z in (("ZE07", ZE_TOP), ("SHT45 브레이크아웃 + 연장", SHT_TOP), ("SEN6x 브레이크아웃", SEN_BO_TOP),
                 ("SCD41 모듈", SCD_TOP), ("ZE08 (가정, 소켓 포함이면)", PCB_BACK + ZE08_T),
                 ("ZE08 (가정, 소켓 4.3 따로면)", PCB_BACK + 4.3 + ZE08_T)):
        print(f"  {n} 끝 {z:.1f}, 뒷벽까지 {WALL_IN - z:+.1f}")
    print("개구부 중심", [(round(x, 1), round(y, 1), d) for x, y, d in HOLES], "SHT45 칩 ↔ 뒷벽", round(WALL_IN - SHT_CHIP, 1))
    print("겹침:", overlaps() or "없음")
