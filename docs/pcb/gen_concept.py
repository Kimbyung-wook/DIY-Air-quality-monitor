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
# ZE08-CH2O: 제조사 설명서 그림 (2019 사본 5쪽). 23 × 25.5, PCB 1.2, 센서 4.1, 1.25 피치 7핀 케이블 커넥터 (핀헤더 아님)
# 커넥터 변에서 2 들어온 Ø2.2 구멍 2개 (간격 19), 센서 중심은 반대 변에서 9.6. 커넥터가 왼쪽을 보게 눕힘
ZE08_W, ZE08_H, ZE08_PCB, ZE08_CAN = 25.5, 23.0, 1.2, 4.1
SPACER_ZE08 = 15.0
BUZ = 8.5               # MLT-8530 8.5 × 8.5 × 3.3 (LCSC C94599)
BUZ_T = 3.3

# ── 보유 브레이크아웃: 볼트 + STEMMA QT 케이블 (2026-12-15 사용자) ─────
# 외곽·구멍은 Adafruit 보드 파일 (SEN6x 6331·SHT45 5665: 25.4 × 17.78, 구멍 20.32 × 12.70 Ø2.5 / SCD-41 5190: 25.4 × 22.86, 구멍 20.32 × 17.78 Ø3.0)
BO_W, BO_H, BO_T = 17.78, 25.4, 1.6   # 세로로 돌려 닮
BO_EDGE = 2.54                  # 구멍 중심 ↔ 변
SPACER_SEN, SPACER_SHT = 6.0, 8.0     # PCB ↔ SEN6x 보드, SEN6x 보드 ↔ SHT45 보드 (나일론 M2.5 서포트)
BOLT_HOLE = 2.7                 # PCB 구멍 (비도금). M2.5용, 가정
HEAD_D = 5.0                    # 볼트 머리·서포트 바깥 지름 (가정)
QT_H = 2.95                     # 브레이크아웃의 QT 커넥터 높이 (docs/parts/sht45, 가정)
BM_H = 4.25                     # PCB의 QT 커넥터 (BM04B-SRSS-TB 위 입구) 높이 (DigiKey)
SEN_BO_Z = PCB_BACK + SPACER_SEN
SEN_BO_TOP = SEN_BO_Z + 5.9
SHT_BO_Z = SEN_BO_Z + BO_T + SPACER_SHT
SHT_TOP = SHT_BO_Z + BO_T + QT_H
SHT_CHIP = SHT_BO_Z + BO_T + 0.54
# SCD41 (DEC-PCB-08): 1순위 = QT 달린 보드 (Adafruit SCD-41 5190)를 사서 볼트, 2순위 = 보유 4핀 모듈을 1×4 소켓에
SPACER_SCD = 10.0
SCD_BZ = PCB_BACK + SPACER_SCD
SCD_TOP = SCD_BZ + BO_T + SCD41_H
SCD_W, SCD_H, SCD_T = 13.2, 22.2, 7.85      # 보유 모듈
SCD_SOCKET = 8.5                            # 2.54 일반 암 소켓
SCD_Z = PCB_BACK + SCD_SOCKET + HDR_PLASTIC  # 모듈 밑면 (핀헤더가 아랫면으로 나온 경우)
SCD_M_TOP = SCD_Z + SCD_T

# ── 면 배치 (X, Y, 폭, 높이), 앞에서 본 좌표 ──────────
FRONT = [  # PCB 앞면 (TFT 쪽) = 열 칸
    ("", 18.0, 58.0, 5.5, MOD_H, "hatch"),
    ("S3 SuperMini (소켓)", 0.0, 58.0, MOD_W, MOD_H, "solid"),
    ("TFT 1×14 암 소켓", 8.0, 78.0, 35.6, 4.0, "solid"),
    ("LDO A·B·C", 28.0, 39.0, 20.0, 7.0, "solid"),
    ("분압·벌크 캡", 3.0, 46.0, 20.0, 7.0, "solid"),
    ("부저", 3.0, 35.5, BUZ, BUZ, "solid"),
    ("구동", 13.0, 37.5, 10.0, 4.5, "solid"),
]
SHT_XY, ZE_XY = (1.0, 1.0), (0.8, 32.0)
AD_SCD = (25.3, 55.9, 25.4, 22.86)                # Adafruit SCD-41 외곽
SCD_C = (AD_SCD[0] + 12.7, AD_SCD[1] + 12.192)    # 센서 중심 (보드 파일) = 칩·모듈·개구부 중심
SCD_XY = (SCD_C[0] - SCD_W / 2, SCD_C[1] - 6.6)   # 모듈은 센서 끝이 아래
BOLTS_BO = [(SHT_XY[0] + x, SHT_XY[1] + y) for x in (BO_EDGE, BO_W - BO_EDGE) for y in (BO_EDGE, BO_H - BO_EDGE)]
BOLTS_SCD = [(AD_SCD[0] + x, AD_SCD[1] + y) for x in (2.54, 22.86) for y in (2.54, 20.32)]
SEN_AREA = (24.2, 0.5, 25.6, 55.2, "dash")
ZE07 = ("ZE07 (2.0 소켓)", *ZE_XY, 22.4, 25.4, "solid")
SHT_BO = ("SHT45 보드|+ SEN6x 보드|(겹쳐 볼트)", *SHT_XY, BO_W, BO_H, "solid")
# 기본안: SEN63C는 GH에 바로 잇고, SEN6x 보드 층에 SGP40 보드 (Adafruit 4829, 외곽·구멍이 SHT45 보드와 같음)를 QT1로
SHT_SGP_BO = ("SHT45 보드|+ SGP40 보드|(겹쳐 볼트)", *SHT_XY, BO_W, BO_H, "solid")
SCD_BO = ("SCD41 보드 (Adafruit 5190)", *AD_SCD, "solid")
SCD_MOD = ("SCD41 모듈", *SCD_XY, SCD_W, SCD_H, "dash")
SCD_SOCK = ("1×4 소켓", SCD_C[0] - 5.1, SCD_XY[1] + SCD_H - 1.5 - 1.25, 10.2, 2.5)  # 핀 줄은 짧은 변에서 1.5
SHT_CHIP_SITE = ("SHT45 칩", 6.4, 10.2, 7.0, 7.0)
SCD_CHIP_SITE = ("SCD41 칩", SCD_C[0] - 5.05, SCD_C[1] - 5.05, 10.1, 10.1)
GH_SITE = ("GH", 5.0, 61.5, 4.5, 11.0)
SHT_0R = ("0Ω", 14.4, 11.2, 3.2, 5.0)
SCD_0R = ("0Ω", 44.6, 65.6, 3.2, 5.0)
QT1 = ("QT1", 1.0, 27.0, 6.8, 4.4, "solid")       # SEN6x 보드 (레일 A)
QT2 = ("QT2", 13.0, 27.0, 6.8, 4.4, "solid")      # SHT45 보드 (레일 B)
QT3 = ("QT3", 23.0, 81.3, 6.8, 4.4, "solid")      # SCD41 (레일 C)
SGP = ("SGP", 19.6, 2.0, 3.8, 6.0, "solid")
ZE08_XY = (25.3, 55.83)
ZE08 = ("ZE08 (볼트 2 + 케이블)", *ZE08_XY, ZE08_W, ZE08_H, "solid")
ZE08_C = (ZE08_XY[0] + ZE08_W - 9.6, ZE08_XY[1] + ZE08_H / 2)
BOLTS_ZE08 = [(ZE08_XY[0] + 2, ZE08_XY[1] + ZE08_H / 2 + d) for d in (-9.5, 9.5)]   # M2. SCD41 왼쪽 구멍과 1 안쪽 → 긴 구멍으로 합침
ZE08_Z = PCB_BACK + SPACER_ZE08
ZE08_TOP = ZE08_Z + ZE08_PCB + ZE08_CAN
ZE08_CN = ("ZE08 7핀", 8.0, 81.3, 11.6, 4.4, "solid")     # PCB 쪽 커넥터 (크기 가정)
SMT = [(*c, "solid") for c in (SHT_CHIP_SITE, SHT_0R, GH_SITE)]
SMT_SCD = [(*c, "solid") for c in (SCD_CHIP_SITE, SCD_0R)]
# 변형 이름 → (채우는 것, 그 변형에서 비우는 자리)
VARIANTS = {
    "ALT_BO": ([("SEN68 (뒷벽)", *SEN_AREA), SHT_BO, SCD_BO, ZE07, QT1, QT2, QT3, (*GH_SITE, "solid")],
               [SHT_CHIP_SITE, SHT_0R, SCD_CHIP_SITE, SCD_0R, SCD_SOCK]),
    "ALT_SMT": ([("SEN68 (뒷벽)", *SEN_AREA), ZE07] + SMT + SMT_SCD, []),
    "BASE_BO": ([("SEN63C (뒷벽)", *SEN_AREA), SHT_SGP_BO, ZE07, QT1, QT2, ZE08, ZE08_CN, (*GH_SITE, "solid")],
                [SHT_CHIP_SITE, SHT_0R, SGP[:5]]),
    "BASE_SMT": ([("SEN63C (뒷벽)", *SEN_AREA), ZE07, SGP, ZE08, ZE08_CN] + SMT, []),
}
# 떠 있는 것은 발 (소켓·서포트)만 PCB 면에 닿음 (X, Y, 폭, 높이)
SOCKETS = {
    SHT_BO[0]: [("서포트", x - HEAD_D / 2, y - HEAD_D / 2, HEAD_D, HEAD_D) for x, y in BOLTS_BO],
    SHT_SGP_BO[0]: [("서포트", x - HEAD_D / 2, y - HEAD_D / 2, HEAD_D, HEAD_D) for x, y in BOLTS_BO],
    SCD_BO[0]: [("서포트", x - HEAD_D / 2, y - HEAD_D / 2, HEAD_D, HEAD_D) for x, y in BOLTS_SCD],
    ZE08[0]: [("서포트", x - 2, y - 2, 4.0, 4.0) for x, y in BOLTS_ZE08],
    ZE07[0]: [("2.0 줄1", 0.8, ZE_XY[1] + 0.3, 22.4, 2.0), ("2.0 줄2", 0.8, ZE_XY[1] + 23.1, 22.4, 2.0)],
}
HOLES = [  # 뒷벽 개구부 (X, Y 중심, 지름)
    (SHT_XY[0] + BO_W / 2, SHT_XY[1] + BO_H / 2, 7),
    (*SCD_C, 10),
    (ZE_XY[0] + 11.2, ZE_XY[1] + 12.7, 12),
]
# 반대면으로 나오는 THT 납땜 끝 (X, Y, 폭, 높이)
TAILS_BACK = [("MCU 줄1", 0.5, 58.9, 22.5, 1.0), ("MCU 줄2", 0.5, 74.1, 22.5, 1.0),
              ("TFT", 8.0, 79.5, 35.6, 1.0)]
TAILS_FRONT = ([("ZE07 줄1", 0.8, ZE_XY[1] + 0.8, 22.4, 1.0), ("ZE07 줄2", 0.8, ZE_XY[1] + 23.6, 22.4, 1.0)]
               + [("1×4 소켓", SCD_C[0] - 4.66, SCD_SOCK[2] + 0.4, 9.32, 1.7)]
               + [("볼트 머리", x - HEAD_D / 2, y - HEAD_D / 2, HEAD_D, HEAD_D) for x, y in BOLTS_BO + BOLTS_SCD])
# 앞면에서 실제 몸체 폭 (그림보다 좁음): TFT 소켓 2.5
TFT_SOCKET_BODY = ("TFT 소켓 몸체", 8.0, 78.75, 35.6, 2.5)


def hit(a, b):
    return (min(a[1] + a[3], b[1] + b[3]) - max(a[1], b[1]) > 1e-6
            and min(a[2] + a[4], b[2] + b[4]) - max(a[2], b[2]) > 1e-6)


def overlaps():
    """정면 겹침: 같은 면 부품끼리, 반대면 납땜 끝, 그리고 비운 자리의 패드 ↔ 꽂는 소켓."""
    out = []
    groups = [("앞면", [i for i in FRONT if i[0]], [])] + [(k, *v) for k, v in VARIANTS.items()]
    for label, items, empty in groups:
        items = [TFT_SOCKET_BODY if i[0].startswith("TFT 1×14") else i for i in items]
        feet = [(f"{a[0]}/{f[0]}", *f[1:]) for a in items for f in SOCKETS.get(a[0], [])]
        flat = [a for a in items if a[0] not in SOCKETS and "뒷벽" not in a[0]]
        for i, a in enumerate(items):
            if a[1] < 0 or a[2] < 0 or a[1] + a[3] > IN_W or a[2] + a[4] > IN_H:
                out.append(f"{label}: {a[0]} 판 밖")
            out += [f"{label}: {a[0]} × {b[0]}" for b in items[i + 1:]
                    if hit(a, b)]
        tails = TAILS_FRONT if label == "앞면" else TAILS_BACK
        # 떠 있는 MCU 보드 아래로 나오는 납땜 끝은 괜찮음 (아래 틈 7.5) → MCU는 소켓 두 줄만 봄
        low = [a for a in flat if not a[0].startswith("S3")]
        if label == "앞면":
            low += [("MCU " + t[0], *t[1:]) for t in TAILS_BACK[:2]]
        out += [f"{label}: {a[0]} 자리에 {t[0]} 납땜 끝" for a in low + feet for t in tails if hit(a, t)]
        out += [f"{label}: 빈 자리 {e[0]} × 소켓 {f[0]}" for e in empty for f in feet if hit(e, f)]
        out += [f"{label}: 빈 자리 {e[0]}에 {t[0]} 납땜 끝" for e in empty for t in tails if hit(e, t)]
    # 2순위 (보유 모듈을 1×4 소켓에): 소켓 몸체·모듈 ↔ 납땜 끝·커넥터
    for a in (QT3, *TAILS_BACK, *[(*c,) for c in (SCD_CHIP_SITE, SCD_0R)]):
        if hit(SCD_SOCK, a):
            out.append(f"1×4 소켓 × {a[0]}")
    if hit(SCD_MOD, QT3) or hit(SCD_MOD, SEN_AREA and ("SEN68", *SEN_AREA)):
        out.append("SCD41 모듈 × QT3/SEN68")
    # 빈 볼트 구멍 (실장형) ↔ 칩·슬롯·커넥터·납땜
    r = BOLT_HOLE / 2 + 0.5
    for k, (items, _) in VARIANTS.items():
        flat = [a for a in items if a[0] not in SOCKETS and "뒷벽" not in a[0]]
        for x, y in BOLTS_BO + BOLTS_SCD:
            h = ("구멍", x - r, y - r, 2 * r, 2 * r)
            out += [f"{k}: 볼트 구멍 ({x:.1f}, {y:.1f}) × {a[0]}" for a in flat + TAILS_BACK if hit(h, a)]
    return out


PLUG = 7.0              # 케이블이 나오는 쪽에 비울 길이 = 플러그 돌출 + 굽힘 (가정)


def solids():
    """뒷면 입체 상자 (이름: (X0, X1, Y0, Y1, Z0, Z1)). ZE07 캔은 외접 상자라 실제보다 조금 큼."""
    def b(x, y, w, h, z0, z1):
        return (x, x + w, y, y + h, z0, z1)
    zx, zy = ZE_XY
    return {
        "SEN6x 본체": b(*SEN_AREA[:4], PCB_BACK + SEN68_GAP, PCB_BACK + SEN68_GAP + SEN68_T),
        "ZE07 PCB": b(zx, zy, 22.4, 25.4, PCB_BACK, PCB_BACK + ZE_SOCKET + ZE_PCB),
        "ZE07 캔": b(zx + 1.2, zy + 2.7, 20, 20, PCB_BACK + ZE_SOCKET + ZE_PCB, ZE_TOP),
        "SEN6x 보드": b(*SHT_XY, BO_W, BO_H, SEN_BO_Z, SEN_BO_TOP),
        "SGP40 보드": b(*SHT_XY, BO_W, BO_H, SEN_BO_Z, SEN_BO_Z + BO_T + QT_H),
        "SHT45 보드": b(*SHT_XY, BO_W, BO_H, SHT_BO_Z, SHT_TOP),
        "SCD41 보드": b(*AD_SCD, SCD_BZ, SCD_TOP),
        "ZE08": b(*ZE08_XY, ZE08_W, ZE08_H, ZE08_Z, ZE08_TOP),
        "GH 커넥터": b(*GH_SITE[1:], PCB_BACK, PCB_BACK + 4.3),
        "ZE08 커넥터": b(*ZE08_CN[1:5], PCB_BACK, PCB_BACK + 5.0),
        "옆벽": (IN_W, IN_W + 3, 0, IN_H, 0, WALL_IN), "뚜껑": (0, IN_W, IN_H, IN_H + 3, 0, WALL_IN),
        "뒷벽": (0, IN_W, 0, IN_H, WALL_IN, WALL_IN + WALL_T),
    }


def cables():
    """플러그 + 굽힘이 차지하는 상자. QT 플러그 폭 5, GH 폭 11."""
    mx, top = SHT_XY[0] + BO_W - 8.89, SHT_XY[1] + BO_H
    up = lambda q: (q[1] + 0.9, q[1] + 5.9, q[2] + 1, q[2] + 3.4, PCB_BACK + BM_H, PCB_BACK + BM_H + PLUG)  # noqa: E731
    qy = AD_SCD[1] + 11.43
    alt = {
        "QT1": up(QT1), "QT2": up(QT2), "QT3": up(QT3),
        "SEN6x 보드 QT": (mx - 2.5, mx + 2.5, top, top + PLUG, SEN_BO_Z + BO_T, SEN_BO_Z + BO_T + QT_H),
        "SHT45 보드 QT": (mx - 2.5, mx + 2.5, top, top + PLUG, SHT_BO_Z + BO_T, SHT_TOP),
        "SEN6x 보드 GH": (SHT_XY[0] + BO_W, SHT_XY[0] + BO_W + PLUG, 8.2, 19.2, SEN_BO_Z + BO_T, SEN_BO_TOP),
        "SCD41 보드 QT": (AD_SCD[0] - PLUG, AD_SCD[0], qy - 2.5, qy + 2.5, SCD_BZ + BO_T, SCD_BZ + BO_T + QT_H),
        "PCB GH": (GH_SITE[1] + GH_SITE[3], GH_SITE[1] + GH_SITE[3] + PLUG, GH_SITE[2], GH_SITE[2] + GH_SITE[4], PCB_BACK, PCB_BACK + 4.3),
    }
    base = {k.replace("SEN6x", "SGP40"): v for k, v in alt.items() if k not in ("QT3", "SCD41 보드 QT", "SEN6x 보드 GH")}
    base["ZE08 케이블"] = (ZE08_XY[0] - PLUG, ZE08_XY[0], ZE08_C[1] - 5.3, ZE08_C[1] + 5.3, ZE08_Z + ZE08_PCB, ZE08_Z + ZE08_PCB + 3.4)
    base["ZE08 PCB 플러그"] = (ZE08_CN[1], ZE08_CN[1] + ZE08_CN[3], ZE08_CN[2], ZE08_CN[2] + ZE08_CN[4], PCB_BACK + 5, PCB_BACK + 5 + PLUG)
    return {"ALT_BO": alt, "BASE_BO": base}


def cable_check():
    """케이블 자리 ↔ 부품, 케이블 자리끼리. 겹치면 가장 얕은 축의 깊이를 적음."""
    def cut(a, b):
        return min(min(a[i + 1], b[i + 1]) - max(a[i], b[i]) for i in (0, 2, 4))
    out = []
    for k, cs in cables().items():
        skip = {"ALT_BO": ("ZE08", "ZE08 커넥터", "SGP40 보드"), "BASE_BO": ("SCD41 보드", "SEN6x 보드")}[k]
        sol = {n: v for n, v in solids().items() if n not in skip}
        names = list(cs)
        for i, n in enumerate(names):
            out += [f"{k}: {n} × {m} ({cut(cs[n], v):.1f})" for m, v in sol.items() if cut(cs[n], v) > 1e-6]
            out += [f"{k}: {n} × {m} 케이블 ({cut(cs[n], cs[m]):.1f})" for m in names[i + 1:] if cut(cs[n], cs[m]) > 1e-6]
        ns = list(sol)
        out += [f"{k}: {a} × {b} ({cut(sol[a], sol[b]):.1f})" for i, a in enumerate(ns) for b in ns[i + 1:] if cut(sol[a], sol[b]) > 1e-6]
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
    for _, y in BOLTS_BO[:2]:
        o.append(rect(zb, fy(y + 2.5), SHT_BO_Z - zb, 5, "dash", ox, oy))
    for z in (SEN_BO_Z, SHT_BO_Z):
        o.append(rect(z, fy(y0 + BO_H), BO_T, BO_H, "solid", ox, oy))
    o.append(rect(SHT_BO_Z + BO_T, fy(y0 + BO_H / 2 + 0.75), 0.54, 1.5, "solid", ox, oy))
    xt = WALL_IN + WALL_T + 1
    o.append(text(xt, fy(y0 + BO_H / 2), f"← SHT45 보드 (칩 Z {SHT_CHIP:.1f})", 10, "start", ox, oy))
    o.append(text(xt, fy(y0 + 4), f"← 안쪽은 SEN6x 보드 (Z {SEN_BO_Z:.1f}), 서포트 파선", 10, "start", ox, oy))
    for _, y in BOLTS_SCD[:2]:
        o.append(rect(zb, fy(y + 2.5), SPACER_SCD, 5, "dash", ox, oy))
    o.append(rect(SCD_BZ, fy(AD_SCD[1] + AD_SCD[3]), BO_T, AD_SCD[3], "solid", ox, oy))
    o.append(rect(SCD_BZ + BO_T, fy(SCD_C[1] + 5.05), SCD41_H, 10.1, "solid", ox, oy))
    o.append(text(xt, fy(SCD_C[1]), f"← SCD41 보드 (끝 Z {SCD_TOP:.1f})", 10, "start", ox, oy))
    o.append(rect(ZE08_Z, fy(ZE08_XY[1] + ZE08_H), ZE08_PCB + ZE08_CAN, ZE08_H, "dash", ox, oy))
    o.append(text(WALL_IN + WALL_T + 1, fy(78), "← ZE08 (파선, 기본안)", 10, "start", ox, oy))
    o.append(rect(PCB_FRONT - BUZ_T, fy(35.5 + BUZ), BUZ_T, BUZ, "solid", ox, oy))
    o.append(text(-4, fy(38), "부저 →", 10, "end", ox, oy))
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
        f"ZE07 캔 끝 {ZE_TOP:.1f} (소켓 {ZE_SOCKET}) · SHT45 보드 끝 {SHT_TOP:.1f} · SCD41 보드 끝 {SCD_TOP:.1f} (보유 모듈 {SCD_M_TOP:.1f})",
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


def panel(o, ox, oy, title, items, empty=(), bolts=BOLTS_BO + BOLTS_SCD):
    fy = lambda y, h: IN_H - y - h  # noqa: E731
    o.append(text(0, -3, title, 12, ox=ox, oy=oy))
    o.append(rect(0, 0, IN_W, IN_H, "solid", ox, oy))
    for name, x, y, w, h, st in items:
        o.append(rect(x, fy(y, h), w, h, st, ox, oy))
        cx, ty, size = x + w / 2, fy(y, h) + h / 2 + 0.8, 10
        if name.startswith("S3"):
            cx -= 2.6                     # 안테나 빗금 피함
        elif name in (SHT_BO[0], SHT_SGP_BO[0]):
            ty, size = fy(y, h) + 2.6, 8.5  # 아래 빈 칩 자리와 안 겹치게 위로
        elif name == SCD_BO[0]:
            ty, size = fy(y, h) + h - 4.5, 7.5
        elif w < 8:
            size = 7.5
        for i, part in enumerate(name.split("|")):
            label(o, ox, oy, part, cx, ty + i * 2.6, size)
    for name, x, y, w, h in empty:
        o.append(rect(x, fy(y, h), w, h, "dash", ox, oy))
        label(o, ox, oy, name, x + w / 2, fy(y, h) + h / 2 + 0.6, 7.5)
    for x, y in list(bolts) + BOLTS_ZE08:
        o.append(f"<circle cx='{ox + x * S:.1f}' cy='{oy + (IN_H - y) * S:.1f}' r='{BOLT_HOLE / 2 * S:.1f}' "
                 "fill='white' stroke='black' stroke-width='1.4'/>")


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
    o = [head(640, 575)]
    for ox, suffix, sub in ((30, "_BO", "브레이크아웃형"), (340, "_SMT", "실장형")):
        items, empty = VARIANTS[kind + suffix]
        panel(o, ox, 60, f"{kind}{suffix} — {sub}", items, empty)
    o.append(text(0, -8, title, 13, ox=30, oy=60))
    for i, t in enumerate(("앞에서 비춰 본 좌표 (X 방향은 앞면 그림과 같음). 파선 작은 칸 = 이 변형에서 비우는 자리",
                           "동그라미 = 볼트 구멍 Ø2.7 (8개, 겹친 두 곳은 ZE08과 같이 쓰는 긴 구멍), QT1~3 = STEMMA QT, GH = SEN68 케이블",
                           "1×4 소켓 = 보유 SCD41 모듈용 (2순위), 0Ω = 칩 분리")):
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
    for n, z in (("ZE07", ZE_TOP), ("SHT45 보드 (SEN6x 보드 위)", SHT_TOP), ("SEN6x 보드", SEN_BO_TOP),
                 ("SCD41 보드 (5190)", SCD_TOP), ("SCD41 보유 모듈 (소켓)", SCD_M_TOP), ("ZE08", ZE08_TOP)):
        print(f"  {n} 끝 {z:.1f}, 뒷벽까지 {WALL_IN - z:+.1f}")
    print("개구부 중심", [(round(x, 1), round(y, 1), d) for x, y, d in HOLES], "SHT45 칩 ↔ 뒷벽", round(WALL_IN - SHT_CHIP, 1))
    print("겹침:", overlaps() or "없음")
    print(f"케이블 자리 (플러그 + 굽힘 {PLUG}):", cable_check() or "없음")
