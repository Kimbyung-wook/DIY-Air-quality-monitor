"""센서 일체형 PCB 개념도 생성기 (docs/pcb/concept.md 그림).

실행: python docs/pcb/gen_concept.py  →  docs/pcb/concept-{section,front,back-alt,back-base,swap,headers,hold}.svg

- 값은 모두 개념 단계 어림 (실측·회로도 전). 맨 위 상수에서 고침
- 좌표: 케이스 안쪽 기준 (design.md DES-HW-01과 같음)
  X = 폭 (왼쪽 옆벽 안쪽 0 → 51), Y = 높이 (바닥 위 0 → 86), Z = 깊이 (앞벽 안쪽 0 → 뒤)
- 선만 검은색 (docs/parts 도면 규칙), 가정 외곽은 파선, 영역 구분은 회색 빗금
"""
from pathlib import Path

OUT = Path(__file__).resolve().parent

# ── 케이스 안쪽 (지금 v2) ─────────────────────────────
IN_W, IN_H = 51.0, 86.0
# PCB판 전용 케이스 (DEC-PCB-13): PCB를 위에서 내림. 아래 두 꼭지점은 옆벽·바닥에 붙인 짧은 격벽, 위 변은 뚜껑 밑면 격벽 두 곳이 앞뒤로 잡음
CASE_X = (0.0, 51.0)        # 옆벽 안쪽 면 (v2와 같은 폭)
CASE_H = 86.3               # 바닥 윗면 0 → 뚜껑 아랫면
PCB_X, PCB_Y = (0.2, 50.8), (0.0, 86.0)     # 옆벽과 한쪽 0.2, 바닥에 섬, 뚜껑과 0.3
RIB_T = 3.0                 # 격벽 두께 (포맥스 3T 조각)
RIB_FRONT = 0.4             # 앞 격벽 ↔ PCB 앞면 (끼우는 틈). 뒤 격벽은 PCB 뒷면에 닿음
RIBS = [("아래 왼쪽", 0.0, 2.8, 0.0, 11.0), ("아래 오른쪽", 48.0, 51.0, 0.0, 11.0),    # X0, X1, Y0, Y1 (앞뒤 한 쌍씩)
        ("위 왼쪽", 6.1, 12.9, 82.3, CASE_H), ("위 오른쪽", 38.1, 44.9, 82.3, CASE_H)]     # 서포트·커넥터와 0.5 (2026-12-17)
RIB_PLAY = 0.3              # 격벽 ↔ 부품
KEEP = [(f"금지 {n}", max(a - RIB_PLAY, PCB_X[0]), max(y0 - RIB_PLAY, 0), min(b + RIB_PLAY, PCB_X[1]) - max(a - RIB_PLAY, PCB_X[0]),
         min(y1 + RIB_PLAY, PCB_Y[1]) - max(y0 - RIB_PLAY, 0)) for n, a, b, y0, y1 in RIBS]     # 부품·구리 금지 (앞뒤 양면)

# ── 깊이 쌓기 (Z, 어림) ───────────────────────────────
TFT_BACK = 5.6          # TFT SD 슬롯 뒷면 (DES-HW-08)
TFT_PIN_TIP = 10.9      # TFT 핀 끝 (DES-HW-01)
TFT_SOCKET = 16.13      # PCB 앞면의 1×14 암 소켓 높이: Samtec ESQ-114-33 (사용자 2026-12-15 확정). 일반 8.5면 NodeMCU와 화면이 겹침
TFT_HDR_BOT = 5.1       # TFT 헤더 플라스틱 끝 = 기판 뒷면 2.6 + 2.5 (가정)
PIN_IN = (3.68, 6.35)   # 소켓에 들어갈 핀 길이 (Samtec ESQ 카탈로그)
TFT_PCB_BACK = 2.6      # TFT 기판 뒷면. SD 슬롯은 Y 19.8~47.8 (docs/parts/tft24)이라 그 위쪽은 여기까지 비어 있음
# 화면 핀 자리: lcdwiki MSP2401 도면 (같은 계열, 터치 없는 판. 보유품과 같은지는 실물 확인)을 앞에서 본 그대로 180° 돌림 (14핀이 위)
TFT_PCB_W, TFT_TOP = 42.72, 81.5                  # 기판 폭 (도면), 위 변 Y (실측 길이 77.0을 높이 가운데에)
TFT_R = IN_W / 2 + TFT_PCB_W / 2                  # 앞에서 본 오른쪽 변 = VCC(1번)·SD_CS 쪽
J2_Y, J4_Y = TFT_TOP - 2.00, TFT_TOP - 2.00 - 73.23   # 14핀 줄, 4핀 줄: 도면 73.01과 사용자 측정 73.45의 가운데. 구멍이 세로로 길어 ±0.4 움직임
J4_PLAY = 0.4
J2_X = TFT_R - 4.85 - 13 * 2.54 / 2               # 14핀 중심 X = 25.50
J4_X = TFT_R - 17.23 - 3 * 2.54 / 2               # 4핀 중심 X = 25.82 (1번 SD_CS가 오른쪽)
# 꽂는 MCU 보드 NodeMCU-32S (docs/parts/nodemcu32s): 48.5 × 26, USB-C 1.5 돌출, 두께 5 (헤더 제외), 19핀 × 2줄
# 쌓기 = 암 소켓 7.1 (아이씨뱅큐 P005652548, 사용자 2026-12-15 확정. 안 되면 8.5) + 수 헤더 플라스틱 (가정) + 보드 전체 두께 (실측)
MCU_SOCKET, HDR_PLASTIC, BOARD_T, BOARD_TOP = 7.1, 2.5, 1.6, 3.4
MCU_STACK = MCU_SOCKET + HDR_PLASTIC + BOARD_T + BOARD_TOP          # = 14.6
MCU_GAP_MIN = 1.0           # TFT 기판 뒷면 ↔ MCU 보드 부품의 최소 틈
MOD_W, MOD_H = 48.5, 26.0   # 가로로 눕힘: USB-C가 왼쪽 옆벽, 안테나가 오른쪽 끝, 부품면이 TFT 쪽
MOD_XY = (1.7, 51.5)        # USB-C 끝 X 0.2
MCU_ROW = 22.86             # 두 줄 간격 0.9 inch (github.com/jason9075/esp32-overview 실물 모델, 사용자 어림 22.95). 주문 전 실물 확인
MCU_ROWS = tuple(MOD_XY[1] + MOD_H / 2 + d * MCU_ROW / 2 for d in (-1, 1))
MCU_PIN0 = MOD_XY[0] + (MOD_W - 18 * 2.54) / 2                      # 첫 핀 X (가운데 맞춤 가정)
PCB_T = 1.6
PCB_FRONT = max(TFT_HDR_BOT + TFT_SOCKET, TFT_PCB_BACK + MCU_GAP_MIN + MCU_STACK)   # = 21.23 (화면 핀헤더가 소켓에 끝까지)
MCU_GAP = PCB_FRONT - TFT_PCB_BACK - MCU_STACK                      # = 4.03
PCB_BACK = PCB_FRONT + PCB_T
ZE_SOCKET = 4.3         # 2.0mm 암 헤더 높이 (부품 고르면 바꿈) ≥ 전극 돌출 3.45
ZE_PCB, ZE_CAN = 1.6, 16.7
ZE_TOP = PCB_BACK + ZE_SOCKET + ZE_PCB + ZE_CAN
SEN68_T = 21.3
SEN68_GAP = 3.2         # 오른쪽 아래 뒤 격벽 3.0이 SEN6x 앞에 들어감 (납땜 끝과는 1.8). PCB 뒷면 ↔ SEN6x 면 B. MCU 아래 줄 납땜 끝 (약 1.4)이 SEN6x 뒤로 지나감
TAPE = 1.0
WALL_IN = PCB_BACK + SEN68_GAP + SEN68_T + TAPE
WALL_T = 3.0
SCD41_H = 6.5           # (대안 구성) LGA 몸체 높이 (데이터시트 그림 3, 어림)
# ZE08-CH2O: 제조사 설명서 그림 (2019 사본 5쪽). 23 × 25.5, PCB 1.2, 센서 4.1, 1.25 피치 7핀 케이블 커넥터 (핀헤더 아님)
# 커넥터 변에서 2 들어온 Ø2.2 구멍 2개 (간격 19), 센서 중심은 반대 변에서 9.6. 커넥터가 왼쪽을 보게 눕힘
ZE08_W, ZE08_H, ZE08_PCB, ZE08_CAN = 25.5, 23.0, 1.2, 4.1
SPACER_ZE08 = 15.0

# ── 보유 브레이크아웃: 볼트 + STEMMA QT 케이블 (2026-12-15 사용자) ─────
# 외곽·구멍은 Adafruit 보드 파일 (SEN6x 6331·SHT45 5665: 25.4 × 17.78, 구멍 20.32 × 12.70 Ø2.5 / SCD-41 5190: 25.4 × 22.86, 구멍 20.32 × 17.78 Ø3.0)
BO_W, BO_H, BO_T = 17.78, 25.4, 1.57  # 세로로 돌려 닮. 판 1.57 (공식 STEP 5665·6331, docs/parts/models3d, ~~1.6~~)
BO_EDGE = 2.54                  # 구멍 중심 ↔ 변
SPACER_SEN, SPACER_SHT = 6.0, 8.0     # PCB ↔ SGP40 보드 (또는 SEN6x 보드), SGP40 보드 ↔ SHT45 보드 (나일론 M2.5 서포트)
BOLT_HOLE = 2.7                 # PCB 구멍 (비도금). M2.5용, 가정
HEAD_D = 5.0                    # 볼트 머리·서포트 바깥 지름 (가정)
QT_H = 2.96                     # 브레이크아웃의 QT 커넥터 높이 (공식 STEP, SHT45 보드 전체 4.53 = 판 1.57 + 2.96)
QT_W, QT_D, QT_IN = 6.0, 4.95, 0.7   # QT 커넥터: 변 방향 6.0 × 안쪽 4.95, 짧은 변에서 0.7 안쪽, 짧은 변 가운데 (공식 STEP. ~~4.25 × 7, 변에 붙음~~ 옛 도면)
PIN_EDGE = 2.54                 # 핀 구멍 줄 ↔ GH 반대 변 (= GH 변에서 15.24, 공식 STEP. ~~GH 변에서 14.4~~ 옛 도면)
BM_H = 4.25                     # PCB의 QT 커넥터 (BM04B-SRSS-TB 위 입구) 높이 (DigiKey)
SEN_BO_Z = PCB_BACK + SPACER_SEN
SEN_BO_TOP = SEN_BO_Z + 5.9
SHT_BO_Z = SEN_BO_Z + BO_T + SPACER_SHT
SHT_TOP = SHT_BO_Z + BO_T + QT_H
SHT_CHIP = SHT_BO_Z + BO_T + 0.54
# 안 A2 (2026-12-25 사용자 확정 "둘 다 세우는 배치로 해줘", 손 케이스와 같음). 브레이크아웃은 연선 커넥터로 잇으므로 PCB에 볼트로 달지 않음
# (PCB 볼트 구멍 4개는 다시 배선하지 않도록 그대로 두고 "선택", BASE의 SGP40 + SHT45 볼트 묶음도 같은 구멍).
# SHT45 보드는 뒷벽 왼쪽 (바깥 공기 구멍)에 테이프 ㄷ자, SEN6x 보드는 SEN68 왼쪽 긴 옆면에 세워 테이프 (부품면은 SHT45 쪽, GH 변이 PCB 쪽).
# 보드끼리는 안 이음: SHT45 QT → PCB QT1, SEN6x 보드 QT → PCB QT2. ~~안 A1: 두 보드를 핀헤더로 겹쳐 뒷벽에~~ 버림 (concept.md 1.13)
STACK_XY = (0.3, 0.9)             # SHT45 보드 (뒷벽). 옆벽과 0.3, 오른쪽으로 가면 옆 공기 길이 줄어듦
STACK_SHT_Z = WALL_IN - TAPE - BO_T                # SHT45 판 부품면 (PCB 쪽)
STACK_SHT_CHIP = STACK_SHT_Z - 0.54
SIDE_Z0 = 28.0                    # SEN6x 보드 GH 변 (PCB 쪽 끝). 둘 수 있는 범위 26.0 (PCB 뒷면 + 케이블 타이 띠 1.1 가정 + GH 플러그 3) ~ 약 29.2 (점퍼 캡 ↔ SHT45 보드 부품면. 핀 줄 15.24로 고친 뒤, ~~29.5~~). 가운데쯤이라 그대로
SIDE_Z1 = SIDE_Z0 + BO_W          # 짧은 변 17.78이 깊이 방향, 긴 변 25.4는 Y (SHT45 보드와 같은 Y)
SIDE_PIN_Z = SIDE_Z1 - PIN_EDGE   # 핀 줄 (GH 변에서 15.24): VIN–3Vo 점퍼 캡
SIDE_GH_H, SIDE_GH_W, SIDE_CAP = 4.25, 10.75, 8.5    # GH 높이 (보드 전체 5.82 = 판 1.57 + 4.25)·폭 (공식 STEP, ~~4.3 · 11~~), 핀헤더 2.5 + 점퍼 캡 6 (가정)
# SCD41 (DEC-PCB-08): 1순위 = QT 달린 보드 (Adafruit SCD-41 5190)를 사서 볼트, 2순위 = 보유 4핀 모듈을 1×4 소켓에
SPACER_SCD = 12.0       # SEN6x 보드의 케이블 위로
SCD_BZ = PCB_BACK + SPACER_SCD
SCD_TOP = SCD_BZ + BO_T + SCD41_H
SCD_W, SCD_H, SCD_T = 13.2, 22.2, 7.85      # 보유 모듈
SCD_SOCKET = 8.5                            # 2.54 일반 암 소켓
SCD_Z = PCB_BACK + SCD_SOCKET + HDR_PLASTIC  # 모듈 밑면 (핀헤더가 아랫면으로 나온 경우)
SCD_M_TOP = SCD_Z + SCD_T

# ── 면 배치 (X, Y, 폭, 높이), 앞에서 본 좌표 ──────────
NODE = "NodeMCU-32S (소켓)"
ANT = (MOD_XY[0] + MOD_W - 6.5, MOD_XY[1] + 4, MOD_XY[0] + MOD_W, MOD_XY[1] + 22)     # 안테나 (x0, y0, x1, y1) = 43.7~50.2 × 55.5~73.5
# 안테나 둘레 구리 금지 (모든 층 선·비아·채움). 안 B3 (2026-12-25): SCD41·ZE08·레귤레이터가 비켜 안쪽으로 넓힘. 안쪽 끝 = MCU 5번 핀 (X 39.5)·J14 고정 패드 (38.9), 아래는 레귤레이터 A 패드 (Y 48.9), 위는 화면
ANT_KEEP = (40.0, 51.6, PCB_X[1], 78.4)
ANT_LANE = 39.4       # 안쪽 0.6 더는 선·비아만 막음: 선이 안테나에서 4.3 이상 (c798bec는 2.9)
# 2026-12-26 사용자 "PCB판에 탭을 낸거 같은데, 그럴 필요는 없어. 대신 copper plate 를 깔지만 않으면 되겠어" → 판은 직사각형, 전 따냄 자리는 실크도 안 넣음
ANT_NOCU = (ANT[0], 54.4, PCB_X[1], ANT[3])    # 안테나 밑 구리 금지 (앞·뒤, 채움·선·비아·패드): 전 따냄 + 안테나 몸체, 판 끝까지
ANT_CUT = (ANT[0], 54.4, PCB_X[1], 62.3)    # ~~안테나 밑 판 따냄~~ → 실크 안 넣는 자리 (2026-12-26). 전 따냄 근거: 위는 SCD41 보드 볼트 H8 머리 (Y 62.87), 아래는 MCU 핀 패드 (53.92) + 판 끝 0.25 + 여유
LDO_C = [(38.6, 46.1), (38.6, 27.7), (38.6, 36.9)]     # 안 B3 (B2에서 왼쪽 4.1, 한계 = 470 C ↔ ZE07 아래 핀 줄): 레귤레이터 A·B·C를 세로 3행 (A 위, C 가운데, B 아래 = SHT45 쪽은 전류가 가장 적은 B). 90° 돌림: 구멍 줄이 세로, 칩용 캡은 왼쪽
CAPS_RAIL = [(x - 12.9, y) for x, y in LDO_C]      # 가운데를 1.8 내려 서로, 5V 시험 핀, ZE07 납땜 끝과 0.5 이상
FRONT = [  # PCB 앞면 (TFT 쪽) = 열 칸
    ("", MOD_XY[0] + MOD_W - 6.5, MOD_XY[1] + 4, 6.5, 18.0, "hatch"),      # 안테나
    (NODE, *MOD_XY, MOD_W, MOD_H, "solid"),
    ("TFT 1×14 암 소켓", J2_X - 17.78, J2_Y - 1.25, 35.56, 2.5, "solid"),
    ("받침 1×4", J4_X - 5.08, J4_Y - 1.25 - J4_PLAY, 10.16, 2.5 + 2 * J4_PLAY, "solid"),
    *[(f"레귤레이터 {n}", x - 7.6, y - 4.35, 12.0, 8.7, "solid") for n, (x, y) in zip("ABC", LDO_C)],        # 아래부터 캡 (39.6~42.4), SOT-223 패드 (42.8~51.2, 탭이 위). 모듈 3핀 구멍은 칩 다리 패드에 합침
    *[(f"470|{n}", x - 4.1, y - 4.1, 8.2, 8.2, "solid") for n, (x, y) in zip("ABC", CAPS_RAIL)],     # 레일 출력 전해 (보유, 세움)
    ("1000µF (눕힘)", 3.7, 8.55, 20.5, 10.3, "solid"),
    ("5V 캡", 3.0, 42.0, 8.2, 8.2, "solid"),          # SMD 전해와 리드 전해 (보유 470µF) 겸용
    ("분압 캡", 13.4, 48.4, 7.7, 2.0, "solid"),
    ("저항 자리 1", 26.2, 9.1, 19.2, 13.4, "dash"),    # 12곳. 2.54 구멍 2개 (리드 저항, 0805도 됨). 화면을 빼면 닿음
    ("저항 자리 2|(전압 측정)", 13.9, 35.0, 5.2, 12.6, "solid"),    # 4곳
    ("3.3V 예비 A·B·C", 22.6, 55.0, 12.9, 2.4, "dash"),      # JP16·17·18 (레일 A·B·C ← NodeMCU 3.3V), 3.6 × 2.4씩 간격 5.4. 화면과 NodeMCU를 빼면 닿음
    ("시험 핀 왼쪽", 0.53, 11.53, 2.54, 15.24, "dash"), ("시험 핀 오른쪽", 47.73, 11.53, 2.54, 20.32, "dash"),     # TPS
]
# 시험 핀: 2.54 구멍 Ø1.0에 수 핀헤더 (앞면, 화면 기판 양옆). 앞벽만 떼면 닿음. None = 구멍 없는 칸 (캡을 꽂아도 5V·GND가 옆과 안 이어짐)
TP_X, TP_Y0 = (1.8, 49.0), 12.8
TP_PINS = (("EN", "GND", "BOOT", "IO14", "SDA", "SCL"), ("GND", None, "3V3_C", "3V3_B", "3V3_A", "3V3_MCU", None, "5V"))     # 아래 → 위
TPS = [(x, TP_Y0 + i * 2.54, n) for x, ns in zip(TP_X, TP_PINS) for i, n in enumerate(ns) if n]
TP_H, DUPONT = 8.5, 14.0        # 핀헤더 높이, 점퍼선 몸통 길이 (가정)
CAP_D, CAP_H = 8.2, 12.5        # 보유 470µF: Ø8.2 실측, 길이 약 12 (사용자 2026-12-15) + 바닥 틈 0.5. 세움
CAP5_C = (7.1, 46.1)            # 5V 캡 (SMD 전해, 또는 470µF)
BIG_D, BIG_L, BIG_X, BIG_Y = 10.3, 17.5, 4.6, 13.7      # 보유 1000µF: 실측. 다리 구멍 X, 몸체 축 Y. 몸체는 오른쪽으로 눕힘
TIES = [(18.0, BIG_Y - 5.8), (18.0, BIG_Y + 5.8)]        # 케이블 타이 구멍 Ø2.2 (비도금)
# 보유 모듈 HW-764: 핀을 짧게 잘라 바로 납땜해 세움. 핀 줄에서 칩 쪽 (아래) 최대 6.7, 반대쪽 최대 1.3 (앵글 핀 모양을 몰라 넉넉히)
MODL_W, MODL_H = 8.3, 13.5
MODL_BOX = [(x - 8.1, y - MODL_W / 2, x - 0.1, y + MODL_W / 2) for x, y in LDO_C]     # 모듈 몸체 (구멍 줄에서 칩용 캡 쪽으로 6.7, 반대로 1.3)        # 모듈 구멍 줄: SOT-223 다리 패드 바로 안쪽 (kicad/gen_footprints.py LDO_HW764_SOT223)
LDO_HOLES = [(x - 1.4, y - e * 2.54) for x, y in LDO_C for e in (-1, 0, 1)]
TALL = ([("5V 캡", CAP5_C[0] - CAP_D / 2, CAP5_C[1] - CAP_D / 2, CAP_D, CAP_D, CAP_H)]
        + [(f"470 {n}", x - CAP_D / 2, y - CAP_D / 2, CAP_D, CAP_D, CAP_H) for n, (x, y) in zip("ABC", CAPS_RAIL)]
        + [("1000", BIG_X + 2.0, BIG_Y - BIG_D / 2, BIG_L, BIG_D, BIG_D + 0.5)]
        + [(f"모듈 {n}", b[0], b[1], b[2] - b[0], b[3] - b[1], MODL_H) for n, b in zip("ABC", MODL_BOX)])     # 이름, X, Y, 폭, 높이, 앞으로 나온 길이
R_ZONES = [i[:5] for i in FRONT if i[0].startswith("저항 자리")]     # 구멍이 뒷면으로 관통
R_TALL, R_TAIL = 10.0, 1.5      # 세운 리드 저항 높이 (앞면), 뒷면 리드 끝
SHT_XY, ZE_XY = (3.3, 0.9), (0.8, 32.0)      # SHT45 보드는 왼쪽 아래 격벽 (X 0~3)을 피함
AD_SCD = (0.5, 62.93, 25.4, 22.86)                # Adafruit SCD-41 외곽
SCD_C = (AD_SCD[0] + 12.7, AD_SCD[1] + 12.192)    # 센서 중심 (보드 파일) = 칩·모듈·개구부 중심
SCD_MC = SCD_C     # 모듈 센서: 안테나에서 멀리 왼쪽으로 3 (2026-12-25, 더 가면 소켓 다리가 앞면 R26에 닿음). 뒷벽 구멍은 보드·칩·모듈 센서를 모두 덮게 가로로 늘림
SCD_XY = (SCD_MC[0] - SCD_W / 2, SCD_MC[1] + 6.1 - SCD_H)   # 모듈은 센서 끝이 위, 핀 줄이 아래 (전 안과 180° 반대)
BOLTS_BO = [(SHT_XY[0] + x, SHT_XY[1] + y) for x in (BO_EDGE, BO_W - BO_EDGE) for y in (BO_EDGE, BO_H - BO_EDGE)]
BOLTS_SEN = []  # 오른쪽 위는 TFT 소켓이라 비움
BOLTS_SCD = [(AD_SCD[0] + x, AD_SCD[1] + y) for x in (2.54, 22.86) for y in (2.54, 20.32)]
SEN_AREA = (24.2, 0.5, 25.6, 55.2, "dash")
ZE07 = ("ZE07 (2.0 소켓)", *ZE_XY, 22.4, 25.4, "solid")
SHT_BO = ("SHT45 보드|(볼트)", *SHT_XY, BO_W, BO_H, "solid")
SIDE_PCB = SEN_AREA[0] - TAPE - BO_T     # SEN6x 보드 부품면 X 21.6
SIDE_Y = (STACK_XY[1], STACK_XY[1] + BO_H)
STACK_BO = ("SHT45 보드|(뒷벽)", *STACK_XY, BO_W, BO_H, "dash")
SIDE_BO = ("SEN6x 보드 (뒷벽 SEN68 옆면에 세움)", SIDE_PCB, SIDE_Y[0], SEN_AREA[0] - SIDE_PCB, BO_H, "dash")     # 판 + 테이프 (부품은 SHT45 쪽으로 4.25, SHT45 부품보다 PCB 쪽 깊이)
# 기본안: SEN63C는 GH에 바로 잇고, SHT45 보드 아래에 SGP40 보드 (Adafruit 4829, 외곽·구멍이 SHT45 보드와 같음)를 QT1로
SHT_SGP_BO = ("SHT45 보드|+ SGP40 보드|(겹쳐 볼트)", *SHT_XY, BO_W, BO_H, "solid")
SCD_BO = ("SCD41 보드 (Adafruit 5190)", *AD_SCD, "solid")
SCD_MOD = ("SCD41 모듈", *SCD_XY, SCD_W, SCD_H, "dash")
SCD_SOCK = ("1×4 소켓", SCD_MC[0] - 5.1, SCD_XY[1] + 1.5 - 1.25, 10.2, 2.5)  # 핀 줄은 짧은 변에서 1.5
SHT_CHIP_SITE = ("SHT45 칩", 8.7, 10.2, 7.0, 7.0)
SCD_CHIP = (SCD_C[0], 69.45)      # 칩 자리 중심: MCU 위 줄 납땜 끝을 피해 보드 센서보다 5.5 아래, 안테나에서 멀리 왼쪽으로 1.5 (볼트 머리 (27.7, 65.5)와 0Ω까지가 끝)
SCD_CHIP_SITE = ("SCD41 칩", SCD_CHIP[0] - 5.05, SCD_CHIP[1] - 5.05, 10.1, 10.1)
SWAP = ("바꿈 자리", 25.5, 55.0, 12.3, 3.9)     # 1×4 소켓의 SDA↔SCL 점퍼, VCC↔GND 0Ω
# 커넥터마다 SDA↔SCL 점퍼 2개: 패드 1.0 × 1.3, 사이 0.4 (칼로 자를 수 있게) → 3.8 × 3.0. 보드·볼트에 안 가리는 틈에 둠
SWS = [(f"⇄{n}", x, y, 4.0, 3.2) for n, x, y in (("QT1", 30.0, 23.2), ("QT2", 30.0, 27.4), ("GH", 26.35, 81.6), ("QT3", 19.6, 70.3))]
# ZE07·ZE08의 TXD ↔ RXD: 3패드 점퍼 하나씩 (가운데 = MCU RX). 추가 부품 없음
UART_SW = [("⇄07", 8.8, 27.3, 4.0, 1.8), ("⇄08", 8.8, 29.4, 4.0, 1.8)]
PADS = ("그 밖의 시험 패드", 30.6, 34.0, 5.2, 16.0)     # SEN6x 몸체 밑, 뒷벽을 떼면 닿음. 납작한 패드만
GH_SITE = ("GH", 26.2, 66.5, 12.0, 6.6)     # 안 B: 위 입구 BM06B
# 손납땜용 긴 패드 0805 하나 = 3.7 × 1.9 (KiCad HandSolder 풋프린트의 자리)
SHT_0R = ("0Ω", 15.9, 10.0, 3.7, 5.7)
SCD_0R = ("0Ω", 4.1, 68.2, 3.7, 5.9)
CHIP_C = [("캡 SHT45", 9.6, 17.2, 3.7, 1.9), ("캡 SCD41", 10.1, 62.1, 7.6, 2.0), ("캡 SGP40", 20.1, 15.1, 3.7, 3.8)]     # 칩 옆 0805 (실장형만)
QT1 = ("QT1", 1.0, 27.0, 6.8, 4.4, "solid")       # SGP40 보드 (3.3V)
QT2 = ("QT2", 14.0, 27.0, 6.8, 4.4, "solid")      # SHT45 보드 (레일 B)
QT3 = ("QT3", 30.6, 81.3, 6.8, 4.4, "solid")      # SCD41 (레일 C)
SGP = ("SGP", 20.2, 9.0, 3.8, 6.0, "solid")
ZE08_XY = (0.5, 62.3)
ZE08 = ("ZE08 (볼트 2 + 케이블)", *ZE08_XY, ZE08_W, ZE08_H, "solid")
ZE08_C = (ZE08_XY[0] + 9.6, ZE08_XY[1] + ZE08_H / 2)
BOLTS_ZE08 = [(ZE08_XY[0] + ZE08_W - 2, ZE08_XY[1] + ZE08_H / 2 + d) for d in (-9.5, 9.5)]   # M2. SCD41 왼쪽 구멍과 1 안쪽 → 긴 구멍으로 합침
ZE08_Z = PCB_BACK + SPACER_ZE08
ZE08_TOP = ZE08_Z + ZE08_PCB + ZE08_CAN
ZE08_CN = ("ZE08 7핀", 26.2, 59.4, 13.2, 6.6, "solid")     # PCB 쪽 커넥터 (크기 가정)
SMT = [(*c, "solid") for c in (SHT_CHIP_SITE, SHT_0R, GH_SITE)]
SMT_SCD = [(*c, "solid") for c in (SCD_CHIP_SITE, SCD_0R)]
GH_ITEM = (*GH_SITE, "solid")
# 변형 이름 → (채우는 것, 그 변형에서 비우는 자리)
VARIANTS = {
    "ALT_BO": ([("SEN68 (뒷벽)", *SEN_AREA), STACK_BO, SIDE_BO, SCD_MOD, (*SCD_SOCK, "solid"), ZE07, QT1, QT2, QT3],       # 안 A2: QT1 ← SHT45, QT2 ← SEN6x 보드. SEN68은 SEN6x 보드 GH로 (PCB GH J10은 비움)
               # SCD41 = 보유 모듈, J11 소켓 (핀헤더)·QT3 (붙은 QT 선) 둘 다 실장, 하나만 꽂음 (2026-12-26). ~~SCD_BO (Adafruit 5190)~~는 바꿔 쓸 때
               [SHT_CHIP_SITE, SHT_0R, SCD_CHIP_SITE, SCD_0R, SWAP, SGP[:5], GH_SITE[:5]]),
    "ALT_SMT": ([("SEN68 (뒷벽)", *SEN_AREA), ZE07] + SMT + SMT_SCD + [(*c, "solid") for c in CHIP_C[:2]], [SCD_SOCK, SWAP, QT1[:5], QT2[:5], QT3[:5]]),
    "BASE_BO": ([("SEN63C (뒷벽)", *SEN_AREA), SHT_SGP_BO, ZE07, QT1, QT2, ZE08, ZE08_CN, GH_ITEM],
                [SHT_CHIP_SITE, SHT_0R, SGP[:5]]),
    "BASE_SMT": ([("SEN63C (뒷벽)", *SEN_AREA), ZE07, SGP, ZE08, ZE08_CN] + SMT + [(*c, "solid") for c in (CHIP_C[0], CHIP_C[2])], []),
}
# 떠 있는 것은 발 (소켓·서포트)만 PCB 면에 닿음 (X, Y, 폭, 높이)
SOCKETS = {
    SHT_BO[0]: [("서포트", x - HEAD_D / 2, y - HEAD_D / 2, HEAD_D, HEAD_D) for x, y in BOLTS_BO],
    SHT_SGP_BO[0]: [("서포트", x - HEAD_D / 2, y - HEAD_D / 2, HEAD_D, HEAD_D) for x, y in BOLTS_BO],

    NODE: [(f"줄 {y:.1f}", MCU_PIN0 - 1.27, y - 1.25, 19 * 2.54, 2.5) for y in MCU_ROWS],
    SCD_BO[0]: [("서포트", x - HEAD_D / 2, y - HEAD_D / 2, HEAD_D, HEAD_D) for x, y in BOLTS_SCD],
    ZE08[0]: [("서포트", x - 2, y - 2, 4.0, 4.0) for x, y in BOLTS_ZE08],
    ZE07[0]: [("2.0 줄1", 0.8, ZE_XY[1] + 0.3, 22.4, 2.0), ("2.0 줄2", 0.8, ZE_XY[1] + 23.1, 22.4, 2.0)],
}
HOLES = [  # 뒷벽 개구부 (X, Y 중심, 지름)
    ((STACK_XY[0] + SHT_XY[0] + BO_W) / 2, SHT_XY[1] + BO_H / 2, 10),     # 뒷벽 SHT45 칩 (X 9.2, 안 A2)과 BASE 볼트 SHT45 칩 (12.2)을 함께 덮음
    (*SCD_C, 10),   # 칩 자리 (69.45)·모듈 센서 (X 34.8)까지 쓰려면 가로 13 × 세로 15.5 긴 구멍
    (ZE_XY[0] + 11.2, ZE_XY[1] + 12.7, 12),
]
# 반대면으로 나오는 THT 납땜 끝 (X, Y, 폭, 높이)
TAILS_BACK = [(f"MCU 줄{i + 1}", MCU_PIN0 - 0.85, y - 0.85, 18 * 2.54 + 1.7, 1.7) for i, y in enumerate(MCU_ROWS)] + [
    ("TFT", J2_X - 17.36, J2_Y - 0.85, 34.72, 1.7), ("화면 1×4", J4_X - 4.66, J4_Y - 1.3, 9.32, 2.6)] + [(f"{z[0]} 구멍", *z[1:]) for z in R_ZONES] + [
    (f"시험 핀 {n}", x - 0.85, y - 0.85, 1.7, 1.7) for x, y, n in TPS]+ [
    (f"캡 구멍 {i}", x - 2.6, y - 0.85, 5.2, 1.7) for i, (x, y) in enumerate([CAP5_C, *CAPS_RAIL])] + [
    ("1000 구멍", BIG_X - 0.9, BIG_Y - 3.4, 1.8, 6.8)] + [("타이 구멍", x - 1.4, y - 1.4, 2.8, 2.8) for x, y in TIES] + [
    ("모듈 구멍", x - 0.85, y - 0.85, 1.7, 1.7) for x, y in LDO_HOLES]
HEADS = [(x, y, 3.8 if (x, y) in (*BOLTS_SCD, BOLTS_BO[2]) else 4.5 if (x, y) == BOLTS_BO[1] else HEAD_D) for x, y in BOLTS_BO + BOLTS_SCD + BOLTS_SEN] + [(x, y, 3.8) for x, y in BOLTS_ZE08]   # SCD41 왼쪽 위 (TFT 소켓), SHT45 오른쪽 아래 (4핀 소켓), SHT45 왼쪽 위 4.5 (시험 핀, M2.5 둥근납작 머리)는 M2
TAILS_FRONT = ([("ZE07 줄1", 2.6, ZE_XY[1] + 0.6, 19.6, 1.4), ("ZE07 줄2", 2.6, ZE_XY[1] + 23.4, 19.6, 1.3)]
               + [("1×4 소켓", SCD_MC[0] - 4.66, SCD_SOCK[2] + 0.4, 9.32, 1.7)]
               + [("볼트 머리", x - d / 2, y - d / 2, d, d) for x, y, d in HEADS])
# 앞면에서 실제 몸체 폭 (그림보다 좁음): TFT 소켓 2.5
TFT_SOCKET_BODY = ("TFT 소켓 몸체", J2_X - 17.78, J2_Y - 1.25, 35.56, 2.5)
TFT_SD = ("TFT SD 슬롯", 28.7, 19.8, 17.6, 28.0)     # 중심 Y = 아래 변 4.5 + 29.32 (도면), 크기는 사진 추정. 앞에서 볼 때 오른쪽


def hit(a, b):
    for c, r in ((a, b), (b, a)):           # 둥근 캡은 원 ↔ 사각형
        if c[0].startswith("470"):
            x, y = c[1] + c[3] / 2, c[2] + c[4] / 2
            dx, dy = x - min(max(x, r[1]), r[1] + r[3]), y - min(max(y, r[2]), r[2] + r[4])
            return dx * dx + dy * dy < (c[3] / 2) ** 2 - 1e-6
    return (min(a[1] + a[3], b[1] + b[3]) - max(a[1], b[1]) > 1e-6
            and min(a[2] + a[4], b[2] + b[4]) - max(a[2], b[2]) > 1e-6)


def overlaps():
    """PCB는 한 장이라 모든 변형의 자리를 한꺼번에 봄: 커넥터·소켓·칩 패드, 볼트 구멍, 반대면 납땜 끝."""
    out = []
    def pairs(label, a):
        return [f"{label}: {p[0]} × {q[0]}" for i, p in enumerate(a) for q in a[i + 1:] if hit(p, q)]
    feet = lambda n: [(f"{n.split('|')[0]}/{f[0]}", *f[1:]) for f in SOCKETS[n]]  # noqa: E731
    fr = [i for i in FRONT if i[0] and i[0] != NODE and not i[0].startswith("TFT")] + feet(NODE) + [TFT_SOCKET_BODY]
    out += pairs("앞면", fr)
    out += [f"앞면: {p[0]} × {t[0]}" for p in fr for t in TAILS_FRONT if hit(p, t)]
    if hit((NODE, *MOD_XY, MOD_W, MOD_H), TFT_SOCKET_BODY):
        out.append("앞면: NodeMCU × TFT 소켓")
    if hit((NODE, *MOD_XY, MOD_W, MOD_H), TFT_SD) and PCB_FRONT - MCU_STACK < TFT_BACK:
        out.append("NodeMCU × TFT SD 슬롯")
    if PCB_FRONT - MCU_STACK < TFT_PCB_BACK + 1:
        out.append("NodeMCU × TFT 기판 (깊이)")
    if PCB_FRONT - R_TALL < TFT_BACK + 1:
        out.append("세운 저항 × 화면 (깊이)")
    screen = ("화면", TFT_R - TFT_PCB_W, TFT_TOP - 77, TFT_PCB_W, 77)
    for i, t in enumerate(TALL):
        if PCB_FRONT - t[5] < (TFT_BACK if hit(t, TFT_SD) else TFT_PCB_BACK if hit(t, screen) else 0) + 1:
            out.append(f"{t[0]} × 화면 (깊이)")
        if t[1] < PCB_X[0] or t[1] + t[3] > PCB_X[1]:
            out.append(f"{t[0]} 판 밖")
        out += [f"높은 부품: {t[0]} × {q[0]}" for q in TALL[i + 1:] + [(NODE, *MOD_XY, MOD_W, MOD_H)] + feet(NODE) if hit(t, q)]
        own = "레귤레이터" if t[0].startswith("모듈") else "1000" if t[0] == "1000" else t[0].split()[0]
        out += [f"높은 부품: {t[0]} × {q[0]}" for q in fr if hit(t, q) and own not in q[0]]
    if R_TAIL + 1 > SEN68_GAP:
        out.append("저항 리드 끝 × SEN6x")
    tft = ("화면 기판", TFT_R - TFT_PCB_W, TFT_TOP - 77, TFT_PCB_W, 77)
    out += [f"시험 핀 {n} 점퍼선이 화면·옆벽에 걸림" for x, y, n in TPS if hit((n, x - 1.3, y - 1.3, 2.6, 2.6), tft) or x - 1.3 < CASE_X[0] or x + 1.3 > CASE_X[1]]
    if PCB_FRONT - HDR_PLASTIC - DUPONT < TFT_PCB_BACK - 2.6:
        out.append("시험 핀 점퍼선이 앞벽 밖으로")
    pin = TFT_PIN_TIP - (PCB_FRONT - TFT_SOCKET)
    if not PIN_IN[0] <= pin <= PIN_IN[1]:
        out.append(f"TFT 핀 물림 {pin:.2f}")
    back = [(*i[:5],) for i in (SHT_CHIP_SITE, SHT_0R, SCD_CHIP_SITE, SCD_0R, SCD_SOCK, SWAP, GH_SITE, SGP, QT1, QT2, QT3, ZE08_CN, PADS, *SWS, *UART_SW, *CHIP_C)]
    back += feet(ZE07[0])
    out += pairs("뒷면", back)
    out += [f"뒷면: {p[0]} × {t[0]} 납땜 끝" for p in back for t in TAILS_BACK if hit(p, t)]
    r = BOLT_HOLE / 2 + 0.5
    holes = [(f"구멍 ({x:.1f}, {y:.1f})", x - r, y - r, 2 * r, 2 * r) for x, y in BOLTS_BO + BOLTS_SCD + BOLTS_SEN + BOLTS_ZE08]
    out += [f"뒷면: {h[0]} × {p[0]}" for h in holes for p in back + TAILS_BACK if hit(h, p)]
    # 변형마다: 서포트 ↔ 그 변형에 실장된 것, 판 밖
    for k, (items, _) in VARIANTS.items():
        flat = [i for i in items if i[0] not in SOCKETS and "뒷벽" not in i[0]]
        out += [f"{k}: {f[0]} × {a[0]}" for n in (i[0] for i in items if i[0] in SOCKETS) for f in feet(n) for a in flat + TAILS_BACK if hit(f, a)]
        out += [f"{k}: {i[0]} 판 밖" for i in items if i[1] < 0 or i[2] < 0 or i[1] + i[3] > IN_W or i[2] + i[4] > IN_H]
        # QT3는 SCD41 보드 밑 (서포트 12 안에 커넥터 4.25 + 플러그 7), 보드를 달기 전에 꽂음
        under = SPACER_SCD > BM_H + PLUG
        out += [q for q in pairs(k, items) if not (under and q.endswith(f"{SCD_BO[0]} × QT3"))]
        # 바꿈 자리는 뒷벽만 열면 손이 닿아야 함 (뒷벽에 붙은 SEN6x는 같이 빠짐)
        out += [f"{k}: {w[0]} 가려짐 ({i[0]})" for w in SWS + UART_SW for i in items if "뒷벽" not in i[0] and hit(w, i)]
    # 보유 SCD41 모듈 (2026-12-26 기본): 소켓 위에 얹는 것이 정상. ⇄QT3 (JP6·JP7, 기본 이어짐)은 모듈 오른쪽 끝과 0.2 겹치나
    # 모듈은 빼거나 (A) 테이프를 떼면 (B) 손이 닿음 → 겹침에서 뺌
    out = [o for o in out if o not in (f"ALT_BO: {SCD_MOD[0]} × {SCD_SOCK[0]}", f"ALT_BO: ⇄QT3 가려짐 ({SCD_MOD[0]})")]
    if hit(SCD_MOD, ("SEN68", *SEN_AREA)):
        out.append("SCD41 모듈 × SEN68")
    return out


def ribs():
    """격벽 8조각의 상자 (이름, X0, X1, Y0, Y1, Z0, Z1)."""
    zf = PCB_FRONT - RIB_FRONT
    return [(f"{n} {f}", a, b, y0, y1, z0, z0 + RIB_T) for n, a, b, y0, y1 in RIBS for f, z0 in (("뒤", PCB_BACK), ("앞", zf - RIB_T))]


def descend():
    """PCB 묶음을 위에서 내리고 뚜껑을 덮는 길. 움직이는 것은 최종 자리보다 위의 모든 높이를 지남
    → 고정물의 위 끝이 움직이는 것의 아래 끝보다 높고 X·Z가 겹치면 부딪힘."""
    cut = lambda a, b, i: min(a[i + 1], b[i + 1]) - max(a[i], b[i]) > 1e-6  # noqa: E731
    sweep = lambda mv, fx: mv[2] < fx[3] - 1e-6 and cut(mv, fx, 0) and cut(mv, fx, 4)  # noqa: E731
    sol, out = solids(), []
    fix = sol.pop("SEN6x 본체")
    wall = {n: sol.pop(n) for n in list(sol) if n.startswith("벽 ")}      # ALT_BO만 (안 A2): 뒷벽·SEN68에 붙어 고정 (볼트 SHT45·SGP40·BASE 케이블과는 함께 안 씀)
    for n in ("옆벽", "뚜껑", "뒷벽"):
        sol.pop(n)
    x, y = MOD_XY
    sol["NodeMCU (USB-C 포함)"] = (x - 1.5, x + MOD_W, y, y + MOD_H, PCB_FRONT - MCU_STACK, PCB_FRONT - MCU_SOCKET)
    sol["화면 기판"] = (TFT_R - TFT_PCB_W, TFT_R, TFT_TOP - 77, TFT_TOP, 1.0, TFT_PCB_BACK)
    sol["화면 14핀 소켓"] = (J2_X - 17.78, J2_X + 17.78, J2_Y - 1.25, J2_Y + 1.25, TFT_PCB_BACK, PCB_FRONT)
    sol["화면 4핀 소켓"] = (J4_X - 5.08, J4_X + 5.08, J4_Y - 1.25 - J4_PLAY, J4_Y + 1.25 + J4_PLAY, TFT_PCB_BACK, PCB_FRONT)
    for k, v in SOCKETS.items():
        z = SHT_BO_Z if "SHT45" in k else SCD_BZ if "SCD41" in k else SEN_BO_Z
        if v[0][0] == "서포트":
            for q in v:
                sol[f"서포트 {k.split('|')[0]} ({q[1]:.1f}, {q[2]:.1f})"] = (q[1], q[1] + q[3], q[2], q[2] + q[4], PCB_BACK, z)
    for d in HEADS:
        sol[f"볼트 머리 ({d[0]:.1f}, {d[1]:.1f})"] = (d[0] - d[2] / 2, d[0] + d[2] / 2, d[1] - d[2] / 2, d[1] + d[2] / 2, PCB_FRONT - 2, PCB_FRONT)
    for x, y, n in TPS:
        sol[f"시험 핀 {n}"] = (x - 1.27, x + 1.27, y - 1.27, y + 1.27, PCB_FRONT - TP_H, PCB_FRONT)
        sol[f"시험 핀 {n} 리드 끝"] = (x - 0.85, x + 0.85, y - 0.85, y + 0.85, PCB_BACK, PCB_BACK + R_TAIL)
    for z in R_ZONES:
        sol[f"{z[0]} 리드 끝"] = (z[1], z[1] + z[3], z[2], z[2] + z[4], PCB_BACK, PCB_BACK + R_TAIL)
    for k, cs in cables().items():      # 꽂힌 채 내려오는 케이블 (뒷벽 보드에서 나오는 것은 뒷벽과 같이 고정)
        sol.update({f"케이블 {k} {n}": c for n, c in cs.items() if not n.startswith("벽 ")})
        wall.update({f"케이블 {n}": c for n, c in cs.items() if n.startswith("벽 ")})
    for n, a in sol.items():
        if sweep(a, fix):
            out.append(f"{n} × SEN6x 몸체")
        for m, w in wall.items():
            if sweep(a, w) and not any(v in n for v in ("SHT45 보드", "SGP40 보드", "서포트 SHT45", "BASE_BO")):
                out.append(f"{n} × {m}")
        for r, *q in ribs():
            if (sweep(a, q) if r.startswith("아래") else sweep(q, a)):      # 위 격벽은 뚜껑과 함께 내려옴
                out.append(f"{n} × 격벽 {r}")
        if a[0] < PCB_X[0] - 1e-6 or a[1] > PCB_X[1] + 1e-6:
            out.append(f"{n} ↔ 옆벽")
        if a[2] < 0.3 or a[3] > CASE_H - 0.3:
            out.append(f"{n} ↔ 바닥·뚜껑")
    out += [f"SEN6x 몸체 × 격벽 {r}" for r, *q in ribs() if cut(q, fix, 0) and cut(q, fix, 2) and cut(q, fix, 4)]
    touch = [i[:5] for i in (SHT_CHIP_SITE, SHT_0R, SCD_CHIP_SITE, SCD_0R, SCD_SOCK, SWAP, GH_SITE, SGP, QT1, QT2, QT3, ZE08_CN, PADS, *SWS, *UART_SW, *CHIP_C)] + TAILS_BACK + TAILS_FRONT
    touch += [(f[0], *f[1:]) for v in SOCKETS.values() for f in v] + [i[:5] for i in FRONT if i[0] and i[0] != NODE]
    return out + [f"{k[0]}: {t[0]}" for k in KEEP for t in touch if hit(k, t)]


PLUG = 3.0              # 케이블이 나오는 쪽에 비울 길이 = 플러그 돌출 + 굽힘. 사용자 실물 확인 "약 3mm만 있어도 되더라. 선이 부드러워서 잘 휘어" (2026-12-25, ~~7 가정~~)


def wall_parts():
    """안 A2: 뒷벽에 붙어 같이 움직이는 브레이크아웃 (SEN68 본체는 따로). (X0, X1, Y0, Y1, Z0, Z1)"""
    x0, y0 = STACK_XY
    cx, (sy0, sy1) = x0 + BO_W / 2, SIDE_Y
    yc = (sy0 + sy1) / 2
    return {
        "SHT45 보드": (x0, x0 + BO_W, y0, y0 + BO_H, STACK_SHT_Z, WALL_IN),                  # 판 + 테이프
        "SHT45 QT·칩": (cx - QT_W / 2, cx + QT_W / 2, y0, y0 + BO_H, STACK_SHT_Z - QT_H, STACK_SHT_Z),
        "SEN6x 보드": (SIDE_PCB, SEN_AREA[0], sy0, sy1, SIDE_Z0, SIDE_Z1),                    # 판 + 테이프
        "SEN6x QT·부품": (SIDE_PCB - QT_H, SIDE_PCB, sy0, sy1, SIDE_Z0, SIDE_Z1),
        "SEN6x GH": (SIDE_PCB - SIDE_GH_H, SIDE_PCB, yc - SIDE_GH_W / 2, yc + SIDE_GH_W / 2, SIDE_Z0, SIDE_Z0 + 4.5),
        "SEN6x 점퍼 캡": (SIDE_PCB - SIDE_CAP, SIDE_PCB - QT_H, yc + 3.81 - 2.55, yc + 3.81 + 2.55, SIDE_PIN_Z - 1.3, SIDE_PIN_Z + 1.3),
    }


def solids():
    """뒷면 입체 상자 (이름: (X0, X1, Y0, Y1, Z0, Z1)). ZE07 캔은 외접 상자라 실제보다 조금 큼."""
    def b(x, y, w, h, z0, z1):
        return (x, x + w, y, y + h, z0, z1)
    zx, zy = ZE_XY
    return {
        "SEN6x 본체": b(*SEN_AREA[:4], PCB_BACK + SEN68_GAP, PCB_BACK + SEN68_GAP + SEN68_T),
        "ZE07 PCB": b(zx, zy, 22.4, 25.4, PCB_BACK + ZE_SOCKET, PCB_BACK + ZE_SOCKET + ZE_PCB),
        "ZE07 캔": b(zx + 1.2, zy + 2.7, 20, 20, PCB_BACK + ZE_SOCKET + ZE_PCB, ZE_TOP),
        "SGP40 보드": b(*SHT_XY, BO_W, BO_H, SEN_BO_Z, SEN_BO_Z + BO_T + QT_H),
        "SHT45 보드": b(*SHT_XY, BO_W, BO_H, SHT_BO_Z, SHT_TOP),
        "SCD41 보드": b(*AD_SCD, SCD_BZ, SCD_TOP),
        **{f"벽 {n}": v for n, v in wall_parts().items()},
        "ZE08": b(*ZE08_XY, ZE08_W, ZE08_H, ZE08_Z, ZE08_TOP),
        "GH 커넥터": b(*GH_SITE[1:], PCB_BACK, PCB_BACK + 4.3),
        "ZE08 커넥터": b(*ZE08_CN[1:5], PCB_BACK, PCB_BACK + 5.0),
        "MCU 납땜 끝": (MCU_PIN0 - 0.5, MCU_PIN0 + 46.2, MCU_ROWS[0] - 0.5, MCU_ROWS[0] + 0.5, PCB_BACK, PCB_BACK + 1.4),
        "화면 1×4 납땜 끝": (J4_X - 4.3, J4_X + 4.3, J4_Y - 0.5, J4_Y + 0.5, PCB_BACK, PCB_BACK + 1.4),
        "옆벽": (CASE_X[1], CASE_X[1] + 3, 0, IN_H, 0, WALL_IN), "뚜껑": (0, IN_W, CASE_H, CASE_H + 3, 0, WALL_IN),
        "뒷벽": (0, IN_W, 0, IN_H, WALL_IN, WALL_IN + WALL_T),
    }


def cables():
    """플러그 + 굽힘이 차지하는 상자. 폭은 커넥터 폭: QT 6.0, GH 10.75 (~~플러그 5 · 11~~)."""
    mx, top = SHT_XY[0] + BO_W - 8.89, SHT_XY[1] + BO_H
    up = lambda q: (q[1] + 0.9, q[1] + 5.9, q[2] + 1, q[2] + 3.4, PCB_BACK + BM_H, PCB_BACK + BM_H + PLUG)  # noqa: E731
    qy = AD_SCD[1] + 11.43
    sx, sy = STACK_XY
    zc, yc = (SIDE_Z0 + SIDE_Z1) / 2, (SIDE_Y[0] + SIDE_Y[1]) / 2
    alt = {
        "QT1": up(QT1), "QT2": up(QT2), "QT3": up(QT3),
        "벽 SHT45 QT → QT1": (sx + BO_W / 2 - QT_W / 2, sx + BO_W / 2 + QT_W / 2, sy + BO_H, sy + BO_H + PLUG, STACK_SHT_Z - QT_H, STACK_SHT_Z),
        "벽 SEN6x QT → QT2": (SIDE_PCB - QT_H, SIDE_PCB, SIDE_Y[1], SIDE_Y[1] + PLUG, zc - QT_W / 2, zc + QT_W / 2),
        "벽 SEN6x GH 플러그": (SIDE_PCB - SIDE_GH_H, SIDE_PCB, yc - SIDE_GH_W / 2, yc + SIDE_GH_W / 2, SIDE_Z0 - PLUG, SIDE_Z0),     # SEN68 케이블, PCB 쪽으로
        "벽 SEN68 케이블 (PCB 쪽 틈)": (SIDE_PCB, 32.5, yc + 1.0, 22.0, PCB_BACK + SEN68_GAP - 1.4, PCB_BACK + SEN68_GAP),   # 면 B 커넥터 → 틈 3.2 → GH. 옆은 SEN6x 보드가 막음 (사용자: 둘 중 한쪽만 비면 됨)
        "SCD41 보드 QT": (AD_SCD[0] + AD_SCD[2], AD_SCD[0] + AD_SCD[2] + PLUG, qy - 2.5, qy + 2.5, SCD_BZ + BO_T, SCD_BZ + BO_T + QT_H),
    }
    base = {
        "QT1": up(QT1), "QT2": up(QT2), "SHT45 보드 QT": (mx - QT_W / 2, mx + QT_W / 2, top, top + PLUG, SHT_BO_Z + BO_T, SHT_TOP),
        "SGP40 보드 QT": (mx - QT_W / 2, mx + QT_W / 2, top, top + PLUG, SEN_BO_Z + BO_T, SEN_BO_Z + BO_T + QT_H),
        "PCB GH": (GH_SITE[1], GH_SITE[1] + GH_SITE[3], GH_SITE[2], GH_SITE[2] + GH_SITE[4], PCB_BACK + 4.3, PCB_BACK + 4.3 + PLUG),
    }
    base["ZE08 케이블"] = (ZE08_XY[0] + ZE08_W, ZE08_XY[0] + ZE08_W + PLUG, ZE08_C[1] - 5.3, ZE08_C[1] + 5.3, ZE08_Z + ZE08_PCB, ZE08_Z + ZE08_PCB + 3.4)
    base["ZE08 PCB 플러그"] = (ZE08_CN[1], ZE08_CN[1] + ZE08_CN[3], ZE08_CN[2], ZE08_CN[2] + ZE08_CN[4], PCB_BACK + 5, PCB_BACK + 5 + PLUG)
    return {"ALT_BO": alt, "BASE_BO": base}       # ALT_BO: SEN68은 SEN6x 보드 GH로 (PCB GH J10은 비움)


def cable_check():
    """케이블 자리 ↔ 부품, 케이블 자리끼리. 겹치면 가장 얕은 축의 깊이를 적음."""
    def cut(a, b):
        return min(min(a[i + 1], b[i + 1]) - max(a[i], b[i]) for i in (0, 2, 4))
    out = []
    for k, cs in cables().items():
        skip = {"ALT_BO": ("ZE08", "ZE08 커넥터", "SGP40 보드", "SHT45 보드", "SEN6x 보드"), "ALT_BO+SEN6x 보드": ("ZE08", "ZE08 커넥터", "SGP40 보드"), "BASE_BO": ("SCD41 보드", "SEN6x 보드", *(f"벽 {n}" for n in wall_parts()))}[k]
        sol = {n: v for n, v in solids().items() if n not in skip}
        names = list(cs)
        for i, n in enumerate(names):
            out += [f"{k}: {n} × {m} ({cut(cs[n], v):.1f})" for m, v in sol.items() if cut(cs[n], v) > 1e-6
                    and not (n.startswith("벽 ") and m.startswith("벽 ") and n.split()[1] == m.split()[1])]     # 제 커넥터에서 나오는 플러그
            out += [f"{k}: {n} × {m} 케이블 ({cut(cs[n], cs[m]):.1f})" for m in names[i + 1:] if cut(cs[n], cs[m]) > 1e-6]
        ns = list(sol)
        out += [f"{k}: {a} × {b} ({cut(sol[a], sol[b]):.1f})" for i, a in enumerate(ns) for b in ns[i + 1:] if cut(sol[a], sol[b]) > 1e-6
                and not (a.startswith("벽 ") and b.startswith("벽 ") and a.split()[1] == b.split()[1])]     # 한 보드의 판 ↔ 부품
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
    o.append(rect(-3, fy(CASE_H), WALL_IN + WALL_T + 3, CASE_H, "dash", ox, oy))
    # 앞벽 + TFT
    o.append(rect(-3, 0, 3, IN_H, "hatch", ox, oy))
    o.append(rect(0, fy(81.5), TFT_PCB_BACK, 77, "solid", ox, oy))
    o.append(text(TFT_PCB_BACK / 2, fy(12), "TFT", 9, "middle", ox, oy))
    o.append(rect(TFT_PCB_BACK, fy(47.8), TFT_BACK - TFT_PCB_BACK, 28, "solid", ox, oy))
    o.append(text(-4, fy(30), "SD 슬롯 →", 10, "end", ox, oy))
    for y in (J2_Y, J4_Y):
        o.append(rect(TFT_PCB_BACK, fy(y + 1.25), TFT_HDR_BOT - TFT_PCB_BACK, 2.5, "solid", ox, oy))
    # PCB
    o.append(rect(PCB_FRONT, fy(PCB_Y[1]), PCB_T, PCB_Y[1] - PCB_Y[0], "hatch", ox, oy))
    o.append(text(PCB_FRONT + 0.8, IN_H + 14.5, f"PCB {PCB_FRONT:.1f}~{PCB_BACK:.1f}", 11, "middle", ox, oy))
    for _, _, _, y0, y1, z0, z1 in ribs():
        o.append(rect(z0, fy(y1), z1 - z0, y1 - y0, "hatch", ox, oy))
    # MCU 모듈 (앞면, 위쪽, 직접 실장)
    o.append(rect(PCB_FRONT - MCU_SOCKET, fy(MOD_XY[1] + MOD_H), MCU_SOCKET, MOD_H, "dash", ox, oy))
    o.append(rect(PCB_FRONT - MCU_STACK, fy(MOD_XY[1] + MOD_H), MCU_STACK - MCU_SOCKET, MOD_H, "solid", ox, oy))
    o.append(text(-4, fy(66), f"NodeMCU-32S + 소켓 {MCU_SOCKET} →", 10, "end", ox, oy))
    o.append(rect(PCB_FRONT - 1.2, fy(46), 1.2, 7, "solid", ox, oy))
    o.append(text(-4, fy(42), "LDO →", 10, "end", ox, oy))
    # TFT 연결: PCB 앞면 암 소켓에 TFT 핀을 바로 꽂음
    for y in (J2_Y, J4_Y):
        o.append(rect(PCB_FRONT - TFT_SOCKET, fy(y + 1.25), TFT_SOCKET, 2.5, "dash", ox, oy))
    o.append(text(-4, fy(6), f"화면 받침 1×4 소켓 {TFT_SOCKET} →", 10, "end", ox, oy))
    o.append(text(-4, fy(79), f"TFT 긴 암 소켓 {TFT_SOCKET} →", 10, "end", ox, oy))
    # 뒷면: 보유 브레이크아웃, ZE07 (칩 자리는 브레이크아웃 아래)
    zb = PCB_BACK
    y0 = SHT_XY[1]
    for _, y in BOLTS_BO[:2]:
        o.append(rect(zb, fy(y + 2.5), SHT_BO_Z - zb, 5, "dash", ox, oy))
    for z in (SEN_BO_Z, SHT_BO_Z):
        o.append(rect(z, fy(y0 + BO_H), BO_T, BO_H, "dash", ox, oy))
    # 안 A2: SHT45 보드는 뒷벽, SEN6x 보드는 SEN68 옆면에 세움 (기본, ALT_BO). 옆에서 보면 SEN6x 보드 면이 보임
    o.append(rect(STACK_SHT_Z, fy(y0 + BO_H), BO_T, BO_H, "solid", ox, oy))
    o.append(rect(STACK_SHT_Z - 0.54, fy(y0 + BO_H / 2 + 0.75), 0.54, 1.5, "solid", ox, oy))
    o.append(rect(SIDE_Z0, fy(SIDE_Y[1]), BO_W, BO_H, "solid", ox, oy))
    o.append(rect(SIDE_Z0 - PLUG, fy(SIDE_Y[0] + BO_H / 2 + SIDE_GH_W / 2), PLUG, SIDE_GH_W, "dash", ox, oy))
    o.append(text(SIDE_Z0 + BO_W / 2, fy(SIDE_Y[0] + BO_H / 2), "SEN6x", 9, "middle", ox, oy))
    xt = WALL_IN + WALL_T + 1
    o.append(text(xt, fy(y0 + BO_H / 2 + 4), f"← SHT45 (뒷벽, 칩 Z {STACK_SHT_CHIP:.1f}) · SEN6x 보드 (SEN68 옆면)", 10, "start", ox, oy))
    o.append(text(xt, fy(y0 + 4), "← 파선: PCB에 볼트 (선택, 기본안)", 10, "start", ox, oy))
    for _, y in BOLTS_SCD[:2]:
        o.append(rect(zb, fy(y + 2.5), SPACER_SCD, 5, "dash", ox, oy))
    o.append(rect(SCD_BZ, fy(AD_SCD[1] + AD_SCD[3]), BO_T, AD_SCD[3], "solid", ox, oy))
    o.append(rect(SCD_BZ + BO_T, fy(SCD_C[1] + 5.05), SCD41_H, 10.1, "solid", ox, oy))
    o.append(text(xt, fy(SCD_C[1]), f"← SCD41 보드 (끝 Z {SCD_TOP:.1f})", 10, "start", ox, oy))
    o.append(rect(ZE08_Z, fy(ZE08_XY[1] + ZE08_H), ZE08_PCB + ZE08_CAN, ZE08_H, "dash", ox, oy))
    o.append(text(WALL_IN + WALL_T + 1, fy(78), "← ZE08 (파선, 기본안)", 10, "start", ox, oy))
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
        f"TFT 기판 뒷면 {TFT_PCB_BACK} + 틈 {MCU_GAP:.1f} + MCU 쌓기 {MCU_STACK:.1f} → PCB 앞면 {PCB_FRONT:.1f}",
        f"ZE07 캔 끝 {ZE_TOP:.1f} (소켓 {ZE_SOCKET}) · SHT45 보드 {STACK_SHT_Z - QT_H:.1f}~{WALL_IN:.1f} (뒷벽) · SEN6x 보드 {SIDE_Z0:g}~{SIDE_Z1:.1f} (SEN68 옆면) · SCD41 보드 끝 {SCD_TOP:.1f} (보유 모듈 {SCD_M_TOP:.1f})",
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


def panel(o, ox, oy, title, items, empty=(), bolts=BOLTS_BO + BOLTS_SCD + BOLTS_SEN):
    fy = lambda y, h: IN_H - y - h  # noqa: E731
    o.append(text(0, -3.4, title, 12, ox=ox, oy=oy))
    o.append(rect(PCB_X[0], 0, PCB_X[1] - PCB_X[0], IN_H, "solid", ox, oy))
    for _, x, y, w, h in KEEP:      # 격벽이 무는 자리
        o.append(rect(x, fy(y, h), w, h, "hatch", ox, oy))
    for name, x, y, w, h, st in items:
        o.append(rect(x, fy(y, h), w, h, st, ox, oy))
        if name.startswith("시험 핀"):
            continue
        cx, ty, size = x + w / 2, fy(y, h) + h / 2 + 0.8, 10
        if name.startswith("NodeMCU"):
            cx, ty = 33, fy(y, h) + 11    # 시프터·안테나 피함
        elif name in (SHT_BO[0], SHT_SGP_BO[0]):
            ty, size = fy(y, h) + 2.6, 8.5  # 아래 빈 칩 자리와 안 겹치게 위로
        elif name == SCD_BO[0]:
            ty, size = fy(y, h) + 7.4, 8.5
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
    o = [head(440, 540)]
    items = list(FRONT)
    panel(o, 30, 40, "앞면 (TFT 쪽): MCU · 전원 · 화면", items)
    o.append(text(3, IN_H - 72.5, "← USB-C", 10, "start", 30, 40))
    for x, y, n in TPS:
        o.append(f"<circle cx='{30 + x * S:.1f}' cy='{40 + (IN_H - y) * S:.1f}' r='{S * 0.85:.1f}' fill='#ddd' stroke='black'/><circle cx='{30 + x * S:.1f}' cy='{40 + (IN_H - y) * S:.1f}' r='{S * 0.45:.1f}' fill='white' stroke='black'/>")
        o.append(text(x + (2.6 if x > 25 else -2.6), IN_H - y + 0.7, n, 8, "start" if x > 25 else "end", 30, 40))
    for x, y, d in [(x, y, d) for x, y in (CAP5_C, *CAPS_RAIL) for d in (-1.75, 1.75)] + [(x, y + 2.8, 0) for x, y in LDO_HOLES] + [(BIG_X, BIG_Y + d + 2.8, 0) for d in (-2.5, 2.5)] + [(x, y + 2.8, 0) for x, y in TIES]:
        o.append(f"<circle cx='{30 + (x + d) * S:.1f}' cy='{40 + (IN_H - y + 2.8) * S:.1f}' r='{S * 0.5:.1f}' fill='white' stroke='black'/>")
    for y in MCU_ROWS:
        o.append(rect(MCU_PIN0 - 1.27, IN_H - y - 1.25, 19 * 2.54, 2.5, "dash", 30, 40))
    o.append(text(0, IN_H + 13, "오른쪽 빗금 = 안테나, 긴 파선 = NodeMCU 소켓, 양옆 동그라미 = 시험 핀 구멍", 11, "start", 30, 40))
    for i, t in enumerate(("NodeMCU는 가로로 눕힘, USB-C는 왼쪽 옆벽으로", f"PCB {PCB_X[1] - PCB_X[0]:.1f} × {PCB_Y[1] - PCB_Y[0]:.0f}, 앞에서 본 좌표. 아래 두 꼭지점·위 두 곳 빗금 = 격벽이 무는 자리")):
        o.append(text(0, IN_H + 5 + i * 4, t, 11, "start", 30, 40))
    o.append("</svg>")
    return zoom("\n".join(o), 1.8)


def back(kind, title):
    o = [head(640, 600)]
    for ox, suffix, sub in ((30, "_BO", "브레이크아웃형"), (340, "_SMT", "실장형")):
        items, empty = VARIANTS[kind + suffix]
        empty = empty + SWS + UART_SW + [PADS]
        panel(o, ox, 60, f"{kind}{suffix} — {sub}", items, empty)
    o.append(text(0, -8, title, 13, ox=30, oy=60))
    for i, t in enumerate(("앞에서 비춰 본 좌표 (X 방향은 앞면 그림과 같음). 파선 작은 칸 = 이 변형에서 비우는 자리",
                           "QT1~3 = STEMMA QT: 센서 보드를 꽂는 4핀 케이블 커넥터 (전원·GND·SDA·SCL). 모두 3.3V",
                           "GH = SEN68·SEN63C의 6핀 케이블을 바로 꽂는 커넥터 (늘 실장). 동그라미 = 볼트 구멍 (겹친 두 곳은 ZE08과 같이 씀)",
                           "1×4 소켓 = 보유 SCD41 모듈 (핀헤더, QT3과 하나만)과 그 바꿈 자리, ⇄ = SDA↔SCL 바꿈, ⇄07·08 = TXD↔RXD, 빗금 = 격벽 자리")):
        o.append(text(0, IN_H + 5 + i * 4, t, 10, "start", 30, 60))
    o.append("</svg>")
    return zoom("\n".join(o), 1.8)


def headers():
    """두 헤더의 높이 (옆 단면 확대): 둘 다 8.5면 겹침 ↔ TFT만 긴 소켓."""
    o = [head(1060, 560)]
    k = 3.9     # mm → 그림 단위 (× S)
    def r(x, y, w, h, st="solid"):
        o.append(rect(x, y, w, h, st))
    def t(x, y, v, z=12, a="start"):
        o.append(text(x, y, v, z, a))
    def dim(x, z0, z1, v, base):
        y0, y1 = base - z0 * k, base - z1 * k
        o.append(arrow(x, (y0 + y1) / 2, x, y1 + 0.3))
        o.append(arrow(x, (y0 + y1) / 2, x, y0 - 0.3))
        t(x + 1, (y0 + y1) / 2 + 0.8, v, 12)
    base = 98       # PCB 앞면
    t(4, 5, "PCB에서 화면까지 높이 (옆에서 봄, PCB가 아래, 세로만 확대)", 14)
    for x0, node, sock, d, title in ((6, 8.5, 8.5, 11.0, "둘 다 일반 8.5 소켓 → 5.0 겹침"),
                                     (108, MCU_SOCKET, TFT_SOCKET, PCB_FRONT - TFT_PCB_BACK, f"확정: 화면 {TFT_SOCKET}, NodeMCU {MCU_SOCKET} → 틈 {MCU_GAP:.1f}")):
        stack = node + MCU_STACK - MCU_SOCKET
        t(x0, 12, title, 14)
        r(x0, base, 92, 3, "hatch")
        t(x0 + 2, base + 7, "PCB")
        # NodeMCU
        zb = node + HDR_PLASTIC
        for x in (x0 + 8, x0 + 46):
            r(x, base - node * k, 5, node * k, "dash")
            r(x, base - zb * k, 5, HDR_PLASTIC * k)
        r(x0 + 5, base - (zb + BOARD_T) * k, 49, BOARD_T * k)
        r(x0 + 12, base - stack * k, 34, BOARD_TOP * k)
        t(x0 + 22, base - (zb + 2.6) * k, "NodeMCU-32S", 12, "middle")
        # TFT
        r(x0 + 2, base - (d + 1.6) * k, 72, 1.6 * k, "hatch" if sock < 10 else "solid")
        t(x0 + 58, base - (d + 2.0) * k, "TFT 기판", 12)
        r(x0 + 62, base - d * k, 5, HDR_PLASTIC * k)
        r(x0 + 62, base - sock * k, 5, sock * k, "dash")
        r(x0 + 64, base - (d - HDR_PLASTIC) * k, 1, 5.8 * k)
        dim(x0 + 34, 0, stack, f"{stack:.1f}", base)
        dim(x0 + 71, 0, sock, f"소켓 {sock}", base)
        dim(x0 + 86, 0, d, f"{d:.4g}", base)
        dim(x0 + 18, 0, node, f"소켓 {node}", base)
    t(110, base + 11, f"TFT 핀 물림 {TFT_PIN_TIP - PCB_FRONT + TFT_SOCKET:.2f} (필요 {PIN_IN[0]}~{PIN_IN[1]})", 12)
    o.append("</svg>")
    return "\n".join(o)


def swap():
    """핀 순서 바꿈 자리 (기판 실크에도 같은 그림)."""
    o = [head(760, 500)]
    t = lambda x, y, s, z=12, a="start": o.append(text(x, y, s, z, a))  # noqa: E731
    r = lambda x, y, w, h, st="solid": o.append(rect(x, y, w, h, st))  # noqa: E731
    t(4, 5, "VCC ↔ GND — 1×4 소켓 (보유 SCD41 모듈)에만", 14)
    for x0, name, on in ((4, "기본 (공장 실장)", 0), (42, "바꿈: 90° 돌려 납땜", 1)):
        t(x0, 11.5, name, 11)
        for (x, y), lab in zip(((6, 17), (18, 17), (6, 29), (18, 29)), ("핀 1", "GND", "VCC", "핀 2")):
            r(x0 + x, y, 4, 4)
            t(x0 + x + 2, y - 1 if y < 20 else y + 7, lab, 11, "middle")
        for a in ((x0 + 8, 17.8, 12, 2.4), (x0 + 8, 29.8, 12, 2.4)) if not on else ((x0 + 6.8, 19, 2.4, 12), (x0 + 18.8, 19, 2.4, 12)):
            r(*a, "hatch")
    t(82, 12, "빗금 = 0Ω 0603")
    t(82, 17, "VCC와 GND는 대각선이라")
    t(82, 21, "나란한 두 개로는 단락이 안 됨")
    t(4, 44, "SDA ↔ SCL — 커넥터 6개마다 납땜 점퍼 2개 (가운데 = 커넥터 핀)", 14)
    for x0, name, on in ((4, "기본 (납땜 없음)", 0), (42, "바꿈: 둘 다 자르고 둘 다 납땜", 1)):
        t(x0, 49.5, name, 11)
        for y, pin, l, rr in ((52, "핀 SDA", "SDA", "SCL"), (61, "핀 SCL", "SCL", "SDA")):
            for i, lab in enumerate((l, pin, rr)):
                r(x0 + 4 + i * 8, y, 6, 4)
                t(x0 + 7 + i * 8, y + 7, lab, 10, "middle")
            if on:
                r(x0 + 16, y + 0.6, 6, 2.8, "hatch")
                t(x0 + 11, y + 2.8, "×", 13, "middle")
            else:
                r(x0 + 10, y + 1.5, 2, 1, "hatch")
    t(82, 53, "얇은 빗금 = 처음부터 이어진 패턴")
    t(82, 57, "× = 칼로 자름, 넓은 빗금 = 납땜")
    t(82, 63, "⚠ 자르지 않고 납땜하면 SDA·SCL 단락")
    t(82, 67, "   → 모든 I2C 센서가 멈춤")
    t(4, 80, "TXD ↔ RXD — ZE07·ZE08마다 납땜 점퍼 1개 (가운데 = ESP32 수신 핀)", 14)
    for x0, name, on in ((4, "기본 (납땜 없음)", 0), (42, "바꿈: 자르고 반대쪽 납땜", 1)):
        t(x0, 85.5, name, 11)
        for i, lab in enumerate(("핀 TXD", "ESP32", "핀 RXD")):
            r(x0 + 4 + i * 8, 88, 6, 4)
            t(x0 + 7 + i * 8, 95, lab, 10, "middle")
        if on:
            r(x0 + 16, 88.6, 6, 2.8, "hatch")
            t(x0 + 11, 90.8, "×", 13, "middle")
        else:
            r(x0 + 10, 89.5, 2, 1, "hatch")
    t(82, 89, "안 쓰는 핀은 어디에도 안 이어짐")
    t(82, 93, "자르지 않고 납땜해도 고장은 없음 (어림)")
    o.append("</svg>")
    return zoom("\n".join(o), 1.6)


def hold():
    """위에서 본 단면 둘: 아래 꼭지점 (Y 6.5)과 위 변 (Y 84). 격벽이 PCB를 앞뒤로 잡음."""
    o = [head(960, 385)]
    xl, xr = CASE_X
    for ox, low in ((35, True), (465, False)):
        oy = 70
        r = lambda x0, x1, z0, z1, st="solid": o.append(rect(x0, z0, x1 - x0, z1 - z0, st, ox, oy))  # noqa: E731,B023
        t = lambda x, z, v, n=10, a="start": o.append(text(x, z, v, n, a, ox, oy))  # noqa: E731,B023
        t(-3, -8.5, "아래 꼭지점 (받침 소켓 높이 Y 6.5)" if low else "위 변 (뚜껑 바로 아래, Y 84)", 13)
        e = WALL_IN + WALL_T
        r(xl - 3, xr + 3, -3, 0, "hatch")
        r(xl, xr, WALL_IN, e, "hatch")
        r(xl - 3, xl, 0, e, "hatch")
        r(xr, xr + 3, 0, e, "hatch")
        if low:
            r(TFT_R - TFT_PCB_W, TFT_R, 1.0, TFT_PCB_BACK)
            for z0, z1, st in ((TFT_PCB_BACK, TFT_HDR_BOT, "solid"), (TFT_HDR_BOT, PCB_FRONT, "dash")):
                r(J4_X - 5.08, J4_X + 5.08, z0, z1, st)
            t(J4_X, 14, "소켓", 10, "middle")
        for n, a, b, _, _, z0, z1 in ribs():
            if n.startswith("아래") == low:
                r(a, b, z0, z1, "hatch")
        r(*PCB_X, PCB_FRONT, PCB_BACK)
        if low:
            r(SEN_AREA[0], SEN_AREA[0] + SEN_AREA[2], PCB_BACK + SEN68_GAP, PCB_BACK + SEN68_GAP + SEN68_T)
            t(37, 38, "SEN68", 11, "middle")
            sx = STACK_XY[0]
            r(sx, sx + BO_W, STACK_SHT_Z, STACK_SHT_Z + BO_T)
            r(SIDE_PCB, SIDE_PCB + BO_T, SIDE_Z0, SIDE_Z1)
            r(SIDE_PCB - SIDE_GH_H, SIDE_PCB, SIDE_Z0, SIDE_Z0 + 4.5)
            r(SIDE_PCB - SIDE_GH_H, SIDE_PCB, SIDE_Z0 - PLUG, SIDE_Z0, "dash")
            t(sx + 8.9, STACK_SHT_Z - 1.0, "SHT45 (뒷벽)", 8, "middle")
            t(SIDE_PCB - 1, SIDE_Z0 + 9, "SEN6x", 8, "end")
            o.append(arrow(25.5, -7, 25.5, -3.4, ox, oy))
            t(27, -4.5, "누름")
        else:
            for n, x0, w, z0, z1, st in (("", AD_SCD[0], AD_SCD[2], SCD_BZ, SCD_BZ + BO_T, "solid"), 
                                         ("7핀", ZE08_CN[1], ZE08_CN[3], PCB_BACK, PCB_BACK + 5, "dash"), ("QT3", QT3[1], QT3[3], PCB_BACK, PCB_BACK + BM_H, "dash")):
                r(x0, x0 + w, z0, z1, st)
                t(x0 + w / 2, PCB_BACK + 3.2, n, 8, "middle")
            for x, d in ((BOLTS_SCD[1][0], SCD_BZ), (BOLTS_SCD[3][0], SCD_BZ)):
                r(x - 2.5, x + 2.5, PCB_BACK, d, "dash")
            t(AD_SCD[0] + 12.7, SCD_BZ + 5, "SCD41 보드", 9, "middle")
            R = xr + 4
            for z, v in ((-1, "앞벽 (나중에, 시험 동안 가조립)"), (PCB_FRONT - 2, f"앞 격벽 (PCB와 {RIB_FRONT})"), (PCB_FRONT + 1.4, "PCB 50.6"),
                         (PCB_BACK + 2.2, "뒤 격벽 (PCB에 닿음)"), (WALL_IN + 2, "뒷벽")):
                t(R, z, "← " + v)
    o.append(text(-3, 58, f"PCB에 붙은 빗금 칸 = 포맥스 3T 격벽. 안쪽 폭 {xr - xl:g}, 바깥 폭 {xr - xl + 6:g} (v2와 같음), 안쪽 깊이 {WALL_IN:.1f}. "
                  f"SEN68은 PCB 뒷면에서 {SEN68_GAP} (뒤 격벽 {RIB_T:g} + 0.2)", 11, "start", 35, 70))
    o.append("</svg>")
    return zoom("\n".join(o), 1.5)


if __name__ == "__main__":
    figs = {"hold": hold(), "swap": swap(), "headers": headers(), "section": zoom(section()[0], 1.6), "front": front(),
            "back-alt": back("ALT", "뒷면 (뒷벽 쪽), 대안: SEN68 + SCD41 + SHT45 + ZE07"),
            "back-base": back("BASE", "뒷면 (뒷벽 쪽), 기본안: SEN63C + SGP40 + SHT45 + ZE08 + ZE07")}
    for name, svg in figs.items():
        (OUT / f"concept-{name}.svg").write_text(svg, encoding="utf-8")
    print(f"PCB 앞면 Z {PCB_FRONT:.1f}, 뒷면 {PCB_BACK:.1f}, 뒷벽 안쪽 {WALL_IN:.1f}")
    for n, z in (("ZE07", ZE_TOP), ("SHT45 보드", SHT_TOP), ("SEN6x 보드", SEN_BO_TOP),
                 ("SCD41 보드 (5190)", SCD_TOP), ("SCD41 보유 모듈 (소켓)", SCD_M_TOP), ("ZE08", ZE08_TOP)):
        print(f"  {n} 끝 {z:.1f}, 뒷벽까지 {WALL_IN - z:+.1f}")
    print("개구부 중심", [(round(x, 1), round(y, 1), d) for x, y, d in HOLES], "SHT45 칩 ↔ 뒷벽: 볼트 (BASE)", round(WALL_IN - SHT_CHIP, 1), "· 뒷벽 (안 A2)", round(WALL_IN - STACK_SHT_CHIP, 1))
    print(f"안 A2: SHT45 보드 X {STACK_XY[0]}~{STACK_XY[0] + BO_W:.1f} (뒷벽), SEN6x 보드 X {SIDE_PCB - SIDE_GH_H:.1f}~{SEN_AREA[0]:.1f} Z {SIDE_Z0:g}~{SIDE_Z1:.2f} (SEN68 옆면), "
          f"옆 공기 길 {SIDE_PCB - STACK_XY[0] - BO_W:.2f}, GH 플러그 {PLUG} 끝 ↔ PCB {SIDE_Z0 - PLUG - PCB_BACK:.2f}, 점퍼 캡 ↔ SHT45 부품면 {STACK_SHT_Z - SIDE_PIN_Z - 1.3:.2f}")
    print("겹침:", overlaps() or "없음")
    print("내리는 길·금지 띠:", descend() or "없음")
    print(f"케이블 자리 (플러그 + 굽힘 {PLUG}):", cable_check() or "없음")
