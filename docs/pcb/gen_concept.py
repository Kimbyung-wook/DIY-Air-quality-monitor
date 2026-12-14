"""센서 일체형 PCB 개념도 생성기 (docs/pcb/concept.md 그림).

실행: python docs/pcb/gen_concept.py  →  docs/pcb/concept-section.svg, docs/pcb/concept-faces.svg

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
P3_IN = PCB_BACK + SEN68_GAP + SEN68_T + TAPE
P3_T = 3.0
SCD41_H = 6.5           # (대안 구성) LGA 몸체 높이 (데이터시트 그림 3, 어림)
ZE08_W, ZE08_H, ZE08_T = 24.0, 30.0, 20.0   # ZE08-CH2O 크기 **가정** (매뉴얼 사본에 치수 없음, 실측 필요)
BUZ = 8.5               # MLT-8530 8.5 × 8.5 × 3.3 (LCSC C94599)
BUZ_T = 3.3

# ── 면 배치 (X, Y, 폭, 높이), 앞에서 본 좌표 ──────────
FRONT = [  # PCB 앞면 (TFT 쪽) = 열 칸
    ("", 18.0, 58.0, 5.5, MOD_H, "hatch"),
    ("S3 SuperMini (소켓)", 0.0, 58.0, MOD_W, MOD_H, "solid"),
    ("TFT 1×14 암 소켓", 8.0, 78.0, 35.6, 4.0, "solid"),
    ("LDO A·B", 28.0, 39.0, 20.0, 7.0, "solid"),
    ("분압·벌크 캡", 3.0, 39.0, 20.0, 7.0, "solid"),
    ("부저", 3.0, 27.0, BUZ, BUZ, "solid"),
    ("USB-C (B안)", 0.0, 14.0, 7.5, 9.0, "dash"),
    ("(B안) 퓨즈·TVS·다이오드", 9.0, 14.0, 22.0, 6.0, "dash"),
    ("구동", 13.0, 29.0, 12.0, 4.5, "solid"),
]
BACK = [  # PCB 뒷면 (판3 쪽) = 센서 칸, 앞에서 비춰 본 좌표
    ("SEN63C 자리", 24.2, 0.5, 25.6, 55.2, "dash"),
    ("ZE07 (2.0 소켓)", 0.8, 26.0, 22.4, 25.4, "solid"),
    ("ZE08 (기본안, 크기 가정)", 25.0, 55.9, ZE08_W, ZE08_H, "dash"),
    ("SCD41 (대안)", 4.0, 12.0, 10.1, 10.1, "dash"),
    ("SH 4핀", 1.0, 1.5, 9.0, 5.0, "solid"),
    ("GH 6핀", 14.0, 57.0, 8.0, 5.0, "solid"),
]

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
    W = 1000
    H = int(oy + IN_H * S + 240)
    fy = lambda y: IN_H - y  # noqa: E731
    o = [head(W, H)]
    o.append(text(0, -9, "옆 단면 (왼쪽에서 봄, 어림) — PCB가 열 칸과 센서 칸을 나눔", 14, ox=ox, oy=oy))
    # 케이스 안쪽 경계
    o.append(rect(-3, 0, P3_IN + P3_T + 3, IN_H, "dash", ox, oy))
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
    o.append(text((TFT_HDR_BOT + PCB_FRONT) / 2, fy(86.8), f"TFT 암 소켓 {PCB_FRONT - TFT_HDR_BOT:.1f}", 10, "middle", ox, oy))
    # 뒷면: SCD41, SHT45, ZE07
    o.append(rect(PCB_BACK, fy(22), SCD41_H, 10.1, "dash", ox, oy))
    o.append(text(PCB_BACK + SCD41_H + 1, fy(16), "SCD41 (대안)", 10, "start", ox, oy))
    o.append(rect(PCB_BACK, fy(6.5), 3, 5, "solid", ox, oy))
    o.append(text(PCB_BACK + 4, fy(3.5), "꼬리판 SH 4핀 → 판3", 10, "start", ox, oy))
    o.append(rect(PCB_BACK, fy(55.9 + ZE08_H), ZE08_T, ZE08_H, "dash", ox, oy))
    o.append(text(PCB_BACK + ZE08_T / 2, fy(72), "ZE08 (가정)", 10, "middle", ox, oy))
    o.append(rect(PCB_FRONT - BUZ_T, fy(27 + BUZ), BUZ_T, BUZ, "solid", ox, oy))
    o.append(text(-4, fy(30), "부저 →", 10, "end", ox, oy))
    o.append(text(-4, fy(70), "(보드 USB-C → 왼쪽 옆벽)", 10, "end", ox, oy))
    o.append(rect(PCB_BACK, fy(51.4), ZE_SOCKET, 25.4, "solid", ox, oy))
    o.append(rect(PCB_BACK + ZE_SOCKET, fy(51.4), ZE_PCB, 25.4, "solid", ox, oy))
    o.append(rect(PCB_BACK + ZE_SOCKET + ZE_PCB, fy(48.7), ZE_CAN, 20, "solid", ox, oy))
    o.append(text(PCB_BACK + ZE_SOCKET + ZE_PCB + ZE_CAN / 2, fy(38), "ZE07", 11, "middle", ox, oy))
    # SEN68 (판3에 붙음, 다른 X 칸이라 파선)
    o.append(rect(PCB_BACK + SEN68_GAP, fy(55.7), SEN68_T, 55.2, "dash", ox, oy))
    o.append(text(PCB_BACK + SEN68_GAP + SEN68_T / 2, fy(53), "SEN63C (다른 X 칸)", 10, "middle", ox, oy))
    # 판3
    o.append(rect(P3_IN, 0, P3_T, IN_H, "hatch", ox, oy))
    o.append(text(P3_IN + P3_T + 1, fy(84), "판3 (포맥스, 뒷면)", 11, "start", ox, oy))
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
        f"ZE07 캔 끝 {ZE_TOP:.1f} (소켓 {ZE_SOCKET})",
        f"판3 안쪽 {P3_IN:.1f} → 뒷면 {P3_IN + P3_T:.1f} (지금 판3 53.25~55.95)",
        "Z = 앞벽 안쪽에서 mm, 모두 어림 (실측·부품 선정 뒤 case-cad가 계산)",
    ]
    for i, r in enumerate(rows):
        o.append(text(0, IN_H + 18 + i * 4.5, r, 11, "start", ox, oy))
    o.append("</svg>")
    return "\n".join(o), W, H


def faces():
    gap = 30
    ox1, oy = 40, 60
    ox2 = ox1 + IN_W * S + gap * S / 2
    W = int(ox2 + IN_W * S + 140)
    H = int(oy + IN_H * S + 70)
    fy = lambda y, h: IN_H - y - h  # noqa: E731
    o = [head(W, H)]
    for ox, title, items in ((ox1, "PCB 앞면 (TFT 쪽, 열 칸)", FRONT),
                             (ox2, "PCB 뒷면 (판3 쪽, 센서 칸, 두 구성 겸용) — 앞에서 비춰 봄", BACK)):
        o.append(text(0, -6, title, 13, ox=ox, oy=oy))
        o.append(rect(0, 0, IN_W, IN_H, "solid", ox, oy))
        for name, x, y, w, h, st in items:
            o.append(rect(x, fy(y, h), w, h, st, ox, oy))
            size = 10 if w > 20 else 9
            cx = x + w / 2 - (2.5 if name.startswith("S3") else 0)   # 안테나 빗금 피함
            o.append(text(cx, fy(y, h) + h / 2 + 1, name, size, "middle", ox, oy))
        if ox == ox1:
            o.append(text(12, fy(56, 0) + 3.5, "↑ 보드 안테나 아래 구리 없음", 9, "start", ox1, oy))
        o.append(text(11, fy(4, 0), "← SHT45·SGP40 꼬리판으로", 9, "start", ox2, oy))
    o.append(text(0, IN_H + 6, "A안: S3 SuperMini USB-C ← 왼쪽 옆벽 (전원·업로드·로그)", 10, "start", ox1, oy))
    o.append(text(0, IN_H + 11, "바깥 51 × 86 = 지금 케이스 안쪽, 테두리 탭은 v3에서", 10, "start", ox1, oy))
    o.append(text(0, IN_H + 6, "아래 = 공기 들어옴 (센서), 위 = 나감 (열원)", 10, "start", ox2, oy))
    o.append(text(0, IN_H + 11, "파선 = PCB 밖 부품·가정 크기·구성 따라 실장", 10, "start", ox2, oy))
    o.append("</svg>")
    return "\n".join(o), W, H


if __name__ == "__main__":
    for name, fn in (("concept-section.svg", section), ("concept-faces.svg", faces)):
        svg, _, _ = fn()
        (OUT / name).write_text(svg, encoding="utf-8")
        print("wrote", OUT / name)
    print(f"PCB 앞면 Z {PCB_FRONT:.1f}, 뒷면 {PCB_BACK:.1f}, ZE07 끝 {ZE_TOP:.1f}, "
          f"판3 안쪽 {P3_IN:.1f} (ZE07 ↔ 판3 {P3_IN - ZE_TOP:.1f})")
