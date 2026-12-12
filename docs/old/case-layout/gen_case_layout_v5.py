# -*- coding: utf-8 -*-
"""케이스 내부 배치 초안 5: 앞뚜껑 TFT + 3면 Z접기 (트라이폴드), 핀헤더 없음, 6×6 레인 기판.

실행: python docs/old/case-layout/gen_case_layout_v5.py (이전 초안 백업, 2026-12-12)  →  docs/case-layout-v5.svg
(초안 4 세로 배치는 gen_case_layout_v4.py → case-layout-v4.svg 그대로 둠)

구성 (2026-12-03 사용자 결정):
- 앞뚜껑 = 2.4" TFT (따로 고정, 패널 1과 전선으로만 연결)
- 패널 1 = ESP32 + 레인 기판·AMS1117 모듈·캡·분압 (한 장. 부품면이 앞 = TFT 뒷면을 봄)
- 패널 2 = 바깥을 봐야 하는 센서 SEN68·ZE07 (부품면이 뒤)
- 패널 3 = 센서가 PCB 반대면에 있는 모듈 SCD41·SHT45 (뒤집어 달아 감지부가 뒷벽 창을 봄)
- 접기: 펼친 띠 [TFT][1][2][3] → TFT|1 골접기, 1|2 산접기, 2|3 골접기 → 앞에서 뒤로 TFT·1·2·3
- 핀헤더를 쓰지 않음: 모듈 패드에 전선을 바로 납땜. UART 같은 단일 신호는 직접 배선
- 레인 기판은 만능기판 6줄 × 6구멍 (I2C 버스, 센서 3.3V, 5V, GND)

좌표 (mm): 패널 안 x = 왼쪽→오른쪽 (부품면을 위로 펼쳐 볼 때), y = 위→아래 (장치를 세웠을 때 위가 0).
접었을 때 깊이 z = 앞(화면)→뒤. 치수는 데이터시트·판매 페이지 값, '≈'는 추정 → 실물을 재서 표를 고친 뒤 다시 실행.
"""
import os
import re

S = 5.0                          # px / mm (전개도)
PW, PH = 48.0, 82.0              # 패널 크기 (안쪽 50×86에 좌우 1mm·위아래 2mm 여유)
IW, IH = 50.0, 86.0              # 케이스 안쪽 폭·높이
T = 2.4                          # 벽 두께
GAP = 6.0                        # 전개도에서 패널 사이 접힘 여유 (선 다발 고리)

W, H = 1800, 2010
out = []


def e(s):
    out.append(s)


def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def text(x, y, s, size=12, fill="#222", weight=400, anchor="start", extra=""):
    e(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" font-weight="{weight}" fill="{fill}" '
      f'text-anchor="{anchor}" {extra}>{esc(s)}</text>')


def rect(x, y, w, h, fill, stroke="none", sw=1, rx=0, extra=""):
    e(f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" rx="{rx}" fill="{fill}" '
      f'stroke="{stroke}" stroke-width="{sw}" {extra}/>')


def line(x1, y1, x2, y2, color="#222", sw=1, extra=""):
    e(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{color}" stroke-width="{sw}" {extra}/>')


UI, MCU, SEN, PWR, BRD, WIRE = "#6a1b9a", "#3949ab", "#2e7d32", "#c62828", "#8d6e63", "#455a64"

# ---------------------------------------------------------------- 부품 (패널, 키, 색, x0, x1, y0, y1, 높이, 라벨, 비고)
# 높이 = 패널 면에서 부품 꼭대기까지 (mm)
PARTS = [
    ("L", "TFT", UI, 2.6, 45.4, 2.4, 79.6, 5.8, "2.4\" TFT", "42.72×77.18, 터치 포함 ≈5.8. 헤더 없이 패드에 선 11가닥"),
    ("P1", "ANT", MCU, 1.0, 26.4, 1.0, 7.2, 3.3, "안테나", "PCB 끝에서 ≈6.2. 둘레에 구리·금속·선 없음"),
    ("P1", "KEEPA", WIRE, 28.0, 47.0, 1.0, 9.0, 0.0, "안테나 옆 비움", ""),
    ("P1", "ESP32", MCU, 1.0, 26.4, 7.2, 69.9, 5.0, "ESP32-S3", "DevKitC-1 25.4×62.7, 헤더 없음 ≈5 (모듈 3.2 + PCB 1.6)"),
    ("P1", "USB", MCU, 2.7, 24.7, 69.9, 79.0, 3.3, "USB-C ×2", "아래 받침 구멍으로 (오른쪽 USB 포트가 전원)"),
    ("P1", "LANE", BRD, 28.6, 46.4, 10.0, 27.8, 2.6, "레인 6×6", "만능기판 6줄×6구멍 ≈17.8×17.8, 줄 = 버스"),
    ("P1", "AMS", PWR, 28.0, 39.0, 29.5, 46.5, 3.4, "AMS1117", "모듈 ≈17×11 (실측 필요), 핀헤더 떼고 패드에 납땜. 핀 GND·OUT·VIN (DEC-PWR-06)"),
    ("P1", "DIV", PWR, 39.5, 47.0, 36.5, 50.0, 3.0, "분압", "100k/100k ×2 + 100nF ×2 (GPIO 4·5)"),
    ("P1", "C470", PWR, 28.0, 44.0, 51.5, 63.5, 8.0, "470µF ×2", "Ø8 눕힘: AMS1117 출력(OUT 패드 옆)·SEN68"),
    ("P1", "C470V", PWR, 28.0, 44.0, 66.0, 78.0, 8.0, "470µF ×2", "Ø8 눕힘: 5V 입력 (1000µF 대신, DEC-PWR-05)"),
    ("P2", "ZE07", SEN, 1.0, 23.4, 1.0, 26.4, 18.3, "ZE07-CO", "22.4×25.4×18.3, 캔(가스 입구)이 뒤 (패널 3 창)"),
    ("P2", "SEN68", SEN, 1.0, 26.6, 27.0, 82.0, 21.3, "SEN68", "흡·배기 면 55.2×25.6이 뒤, 두께 21.3. GH 케이블 잘라 직접 납땜"),
    ("P2", "KEEP", WIRE, 28.0, 47.0, 1.0, 81.0, 0.0, "패널 3 센서 자리", "접으면 패널 3의 SCD41·SHT45가 여기로 옴 → 비워 둠"),
]
# 패널 3 부품: 접었을 때 패널 2 좌표(x2)로 적음 → 전개도에선 2|3 접는 선 기준으로 뒤집어(x3 = PW − x2) 그림
P3_PARTS = [
    ("SCD41", SEN, 30.0, 46.0, 4.0, 25.0, 8.1, "SCD41", "모듈 ≈16×21×8.1, 뒤집어 달아 센서가 창을 봄"),
    ("C470S", PWR, 34.0, 42.0, 31.0, 43.0, 8.0, "470µF", "Ø8 눕힘, SCD41 전원 패드 옆"),
    ("SHT45", SEN, 29.0, 46.8, 55.0, 80.4, 4.5, "SHT45", "≈17.8×25.4×4.5, 막힌 칸 (발열원에서 가장 멂)"),
]
# 패널 3의 창 (패널 2 좌표): 센서 감지부·흡배기를 뒷벽 통풍구에 맞춤
WINDOWS = [
    ("SEN68 흡·배기", 3.0, 25.0, 30.0, 80.0),
    ("ZE07 캔", 6.0, 19.0, 7.0, 21.0),
    ("SCD41", 33.0, 43.0, 9.0, 19.0),
    ("SHT45", 33.0, 43.0, 62.0, 74.0),
]

# ---------------------------------------------------------------- 머리말
e(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">')
e('<defs><pattern id="hatch" width="8" height="8" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">'
  '<line x1="0" y1="0" x2="0" y2="8" stroke="#b0bec5" stroke-width="2"/></pattern>'
  '<pattern id="vent" width="10" height="10" patternUnits="userSpaceOnUse"><circle cx="5" cy="5" r="2.4" fill="#90a4ae"/></pattern></defs>')
e('<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}</style>')
rect(0, 0, W, H, "#ffffff")
text(40, 36, "케이스 내부 배치 초안 5 — TFT 앞뚜껑 + 3면 Z접기 (패널 1 ESP32·기판 · 2·3 센서), 핀헤더 없음", 21, weight=700)
text(40, 60, "펼치면 모든 부품면이 위로 보여 디버깅·납땜, 접으면 앞에서 뒤로 TFT · 1 · 2 · 3 순서로 겹침. "
     "치수 ≈는 추정 → 실물 측정 후 PARTS 표 수정 (python docs/gen_case_layout_v5.py)", 13, "#555")

# ---------------------------------------------------------------- A. 전개도
AX, AY = 60, 130
text(AX, AY - 36, "A. 전개도 (부품면이 위, 장치를 세웠을 때의 위쪽이 위)", 16, weight=700)
ORDER = ["L", "P1", "P2", "P3"]
TITLES = {"L": "앞뚜껑: TFT (뒷면)", "P1": "패널 1: ESP32 + 기판·소자 (부품면 → 앞)",
          "P2": "패널 2: 센서 (부품면 → 뒤)", "P3": "패널 3: 센서 (뒤집어 닮)"}
PX = {k: AX + i * (PW + GAP) * S for i, k in enumerate(ORDER)}


def prect(panel, x0, x1, y0, y1, fill, stroke, sw=1.2, extra=""):
    rect(PX[panel] + x0 * S, AY + y0 * S, (x1 - x0) * S, (y1 - y0) * S, fill, stroke, sw, 3, extra)


for k in ORDER:
    col = "#ede7f6" if k == "L" else "#f5f5f5"
    rect(PX[k], AY, PW * S, PH * S, col, "#607d8b", 2, 6)
    text(PX[k] + PW * S / 2, AY + PH * S + 22, TITLES[k], 13, "#263238", 700, "middle")

for panel, key, col, x0, x1, y0, y1, h, lab, note in PARTS:
    if key.startswith("KEEP"):
        prect(panel, x0, x1, y0, y1, "url(#hatch)", "#90a4ae", 1, 'stroke-dasharray="5 4"')
    else:
        prect(panel, x0, x1, y0, y1, col + "33", col, 1.6)
    cx = PX[panel] + (x0 + x1) / 2 * S
    cy = AY + (y0 + y1) / 2 * S
    text(cx, cy - 2, lab, 12 if (x1 - x0) > 14 else 10, col if not key.startswith("KEEP") else "#546e7a", 700, "middle")
    if h:
        text(cx, cy + 13, f"높이 {h:g}", 10, "#555", 400, "middle")

# 패널 3: 창 + 뒤집은 센서
for lab, x0, x1, y0, y1 in WINDOWS:
    prect("P3", PW - x1, PW - x0, y0, y1, "url(#vent)", "#78909c", 1, 'stroke-dasharray="4 3"')
for key, col, x0, x1, y0, y1, h, lab, note in P3_PARTS:
    prect("P3", PW - x1, PW - x0, y0, y1, col + "cc", col, 1.6)
    cx = PX["P3"] + (PW - (x0 + x1) / 2) * S
    cy = AY + (y0 + y1) / 2 * S
    text(cx, cy - 2, lab, 12, "#fff", 700, "middle")
    text(cx, cy + 13, f"높이 {h:g}", 10, "#e8f5e9", 400, "middle")
text(PX["P3"] + PW * S / 2, AY + PH * S + 40, "점무늬 = 창 (SEN68·ZE07 흡기·캔, SCD41·SHT45 감지부)", 10, "#546e7a", 400, "middle")

# 접는 선 + 선 다발
FOLDS = [("L", "P1", "골접기", "TFT 11가닥"), ("P1", "P2", "산접기", "SEN68 4 · ZE07 2 + UART 1"),
         ("P2", "P3", "골접기", "SCD41 4 · SHT45 4")]
for a, b, kind, bundle in FOLDS:
    xa = PX[a] + PW * S
    xb = PX[b]
    xm = (xa + xb) / 2
    line(xm, AY - 6, xm, AY + PH * S + 6, "#d32f2f" if kind == "골접기" else "#1565c0", 2,
         'stroke-dasharray="9 5"')
    # 선 다발 (고리)
    yb = AY + 12 * S if a != "L" else AY + 40 * S
    e(f'<path d="M{xa - 10:.1f},{yb:.1f} C{xm:.1f},{yb - 18:.1f} {xm:.1f},{yb + 46:.1f} {xb + 10:.1f},{yb + 28:.1f}" '
      f'fill="none" stroke="#ff8f00" stroke-width="5" stroke-linecap="round"/>')
    text(xm, AY - 12, kind, 11, "#d32f2f" if kind == "골접기" else "#1565c0", 700, "middle")
# UART 직결: P2 ZE07 → P1 IO16
y_u = AY + PH * S + 58
e(f'<path d="M{PX["P2"] + 12 * S:.1f},{AY + 26 * S:.1f} L{PX["P2"] + 12 * S:.1f},{y_u:.1f} '
  f'L{PX["P1"] + 20 * S:.1f},{y_u:.1f} L{PX["P1"] + 20 * S:.1f},{AY + 60 * S:.1f}" fill="none" stroke="#3949ab" '
  f'stroke-width="3" stroke-dasharray="2 5" stroke-linecap="round"/>')
text((PX["P1"] + PX["P2"]) / 2 + 120, y_u + 16, "UART: ZE07 TXD → IO16 직접 배선 (레인 기판 안 거침, RXD 미연결)", 11, "#3949ab", 700, "middle")
text(AX, y_u + 44, "주황 고리 = 접는 선을 건너는 선 다발 (실리콘 피복 28AWG, 접을 때 꺾이지 않게 여유 고리). "
     "빨강 점선 = 골접기 (부품면끼리 마주봄), 파랑 점선 = 산접기 (판 뒷면끼리 맞닿음)", 12, "#333")

# ---------------------------------------------------------------- B. 접은 단면 (옆에서, 앞 = 왼쪽)
BX, BY = 60, 760
SB = 6.0
text(BX, BY - 22, "B. 접은 단면 (오른쪽 옆에서 봄, 왼쪽 = 앞면 화면, 위 = 장치 위)", 16, weight=700)
# 깊이 쌓기 (z0, z1, 라벨, 색)
STACK = [
    (0.0, 5.8, "TFT", UI), (5.8, 6.8, "선", WIRE),
    (6.8, 14.8, "패널1\n부품", PWR), (14.8, 16.3, "판1", "#90a4ae"),
    (16.3, 17.8, "판2", "#90a4ae"), (17.8, 39.1, "SEN68 · ZE07\n(패널2)", SEN),
    (39.1, 40.1, "개스킷", "#ffcc80"), (40.1, 41.6, "판3", "#90a4ae"),
]
ZD = 41.6
OD = ZD + 2 * T
rect(BX, BY, OD * SB, (IH + 2 * T) * SB, "#eceff1", "#455a64", 2, 10)
rect(BX + T * SB, BY + T * SB, ZD * SB, IH * SB, "#ffffff", "#90a4ae", 1)
for z0, z1, lab, col in STACK:
    if not lab:
        continue
    x = BX + (T + z0) * SB
    w = (z1 - z0) * SB
    y0, y1 = 4.0, 84.0
    if lab.startswith("SEN68"):
        y0, y1 = 3.0, 84.0
    rect(x, BY + (T + y0) * SB, w, (y1 - y0) * SB, col + ("55" if not lab.startswith("판") else ""), col, 1.2, 2)
    if w > 22:
        for j, part in enumerate(lab.split("\n")):
            text(x + w / 2, BY + (T + 44) * SB + j * 16, part, 12, "#222", 700, "middle")
    else:
        text(x + w / 2, BY + (T + IH) * SB + 18 + (12 if lab in ("판2", "판4", "선") else 0), lab, 10, "#555", 400, "middle")
# 패널 3 센서 (SEN68 옆 칸, 같은 깊이 구간)
rect(BX + (T + 32.0) * SB, BY + (T + 4) * SB, 8.1 * SB, 21 * SB, SEN + "88", SEN, 1.2, 2)
text(BX + (T + 36.0) * SB, BY + (T + 15) * SB, "SCD41", 9, "#fff", 700, "middle")
rect(BX + (T + 35.6) * SB, BY + (T + 57) * SB, 4.5 * SB, 25 * SB, SEN + "88", SEN, 1.2, 2)
# 뒷벽 통풍구, 받침
rect(BX + (T + ZD) * SB, BY + (T + 4) * SB, T * SB, 78 * SB, "url(#vent)")
rect(BX, BY + (IH + 2 * T) * SB, OD * SB, 12 * SB, "#cfd8dc", "#455a64", 1.5, 4)
text(BX + OD * SB / 2, BY + (IH + 2 * T + 7) * SB, "받침 12 (USB 플러그·케이블 홈)", 11, "#333", 400, "middle")
text(BX + OD * SB + 14, BY + (T + 20) * SB, "← 뒷벽 통풍구", 12, "#455a64", 700)
text(BX + OD * SB + 14, BY + (T + 20) * SB + 18, "(패널 3 창과 맞춤)", 11, "#455a64")
dim_y = BY + (IH + 2 * T + 12) * SB + 14
line(BX, dim_y, BX + OD * SB, dim_y, "#333", 1)
text(BX + OD * SB / 2, dim_y + 18, f"바깥 깊이 ≈{OD:.1f} mm (안쪽 {ZD:.1f}, 초안 4보다 ≈14 얇음)", 12, "#333", 700, "middle")
# 깊이 표
KX, KY = BX + OD * SB + 190, BY + 10
text(KX, KY, "깊이 쌓기 (z, mm, 앞 → 뒤)", 14, weight=700)
rows = [
    ("TFT (터치 포함)", "0 ~ 5.8", "헤더 없음 → 초안 4의 헤더 8.4mm 절약"),
    ("TFT 선 고리", "5.8 ~ 6.8", ""),
    ("패널 1 부품 (판 1 앞쪽)", "6.8 ~ 14.8", "ESP32 ≈5, 가장 높은 470µF Ø8 눕힘"),
    ("판 1 | 판 2 (등 맞댐)", "14.8 ~ 17.8", "산접기: 판끼리 붙음"),
    ("패널 2 센서", "17.8 ~ 39.1", "SEN68 21.3, ZE07 18.3"),
    ("패널 3 센서 (SEN68 옆 칸)", "32.0 ~ 40.1", "SCD41 8.1, 470µF Ø8, SHT45 4.5"),
    ("개스킷 + 판 3", "39.1 ~ 41.6", "판 3 = 뒷벽 안쪽 판, 창 있음"),
]
for i, (a, b, c) in enumerate(rows):
    y = KY + 28 + i * 26
    text(KX, y, a, 12, "#222", 700)
    text(KX + 230, y, b, 12, "#0d47a1", 700)
    text(KX + 330, y, c, 11, "#555")
text(KX, KY + 28 + len(rows) * 26 + 10, f"케이스 안쪽 {IW:g} × {IH:g} × {ZD:.1f} → 바깥 ≈ {IW + 2 * T:.1f} × {IH + 2 * T:.1f} × {OD:.1f} mm + 받침 12",
     13, "#c62828", 700)
text(KX, KY + 28 + len(rows) * 26 + 32, "SEN68 두께(21.3)가 깊이를 정함 → 전해 캡은 모두 470µF Ø8 (1000µF 대신 2개, DEC-PWR-05)",
     11, "#555")

# ---------------------------------------------------------------- C. 레인 기판 6×6
CX, CY = 60, 1460
CS = 26
text(CX, CY - 22, "C. 레인 기판 (만능기판 6줄 × 6구멍, 줄마다 버스로 이음)", 16, weight=700)
LANE = [
    ("3.3V 센서", "#ff6d00", ["AMS1117 OUT", "SEN68 VDD", "SCD41 VCC", "SHT45 VIN", "470µF + (출력·SEN68)", "3.3V 분압 위"]),
    ("GND A", "#263238", ["AMS1117 GND", "SEN68 GND", "SCD41 GND", "SHT45 GND", "470µF −", "↔ GND B"]),
    ("SDA", "#1e88e5", ["ESP32 IO1", "SEN68 SDA", "SCD41 SDA", "SHT45 SDA", "(풀업 자리)", "예비"]),
    ("SCL", "#f9a825", ["ESP32 IO2", "SEN68 SCL", "SCD41 SCL", "SHT45 SCL", "(풀업 자리)", "예비"]),
    ("5V", "#b71c1c", ["ESP32 5V 핀", "AMS1117 VIN", "ZE07 Vin", "470µF ×2 +", "5V 분압 위", "100nF"]),
    ("GND B", "#263238", ["ESP32 GND", "ZE07 GND", "470µF ×2 −", "분압 아래 ×2", "100nF", "↔ GND A"]),
]
rect(CX, CY, 6 * CS + 30, 6 * CS + 20, "#d7ccc8", "#8d6e63", 1.5, 4)
for r, (name, col, cols) in enumerate(LANE):
    y = CY + 20 + r * CS
    line(CX + 18, y, CX + 18 + 5 * CS, y, col, 6, 'stroke-linecap="round"')
    for c in range(6):
        e(f'<circle cx="{CX + 18 + c * CS}" cy="{y}" r="5" fill="#d4af37" stroke="#6b5a1e"/>')
    text(CX + 6 * CS + 44, y + 4, name, 12, col, 700)
    text(CX + 6 * CS + 130, y + 4, " · ".join(cols), 11, "#333")
text(CX, CY + 6 * CS + 44, "≈17.8 × 17.8 mm. 각 모듈은 패드에서 선을 바로 끌어와 구멍에 납땜 (핀헤더·커넥터 없음). "
     "SEN68 GH 케이블의 VDD 2가닥·GND 2가닥은 레인에서 같은 줄로 묶음", 12, "#333")
text(CX, CY + 6 * CS + 64, "AMS1117 모듈은 레인 옆에 바로 납땜 (출력 470µF는 OUT 패드 가까이). GND A·B는 한 점에서 이어 MCU 쪽 잡음이 센서 GND로 덜 돌게",
     12, "#333")

# ---------------------------------------------------------------- D. 선 다발 표
DX, DY = 60, 1760
text(DX, DY - 22, "D. 접는 선을 건너는 선 (핀헤더 없이 패드 ↔ 패드 직접 납땜)", 16, weight=700)
HARN = [
    ("TFT ↔ 패널 1", "11", "VCC(3V3) · GND · CS 10 · RST 14 · DC 9 · MOSI 11 · SCK 12 · LED 13 · MISO 8 · T_CS 21 · T_IRQ 39",
     "T_DIN·T_CLK·T_DO는 TFT 쪽에서 MOSI·SCK·MISO 패드로 짧게 이음 → 14 → 11가닥"),
    ("패널 1 ↔ 2", "7", "SEN68 VDD · GND · SDA · SCL · ZE07 Vin(5V) · GND · ZE07 TXD → IO16",
     "SEN68 GH 케이블을 잘라 씀 (VDD·GND 2가닥씩은 패널 2에서 묶어도 됨). UART는 레인 기판 없이 IO16 패드로"),
    ("패널 1 ↔ 3", "8", "SCD41 4 · SHT45 4 (VCC · GND · SDA · SCL)", "패널 2 가장자리를 따라 두 번 접힘을 건넘 → 여유 길이 가장 길게"),
    ("패널 1 안", "—", "5V · GND · SDA IO1 · SCL IO2 · ADC IO4 · IO5", "ESP32 패드 ↔ 레인 기판을 짧은 선으로 (접는 선을 안 건넘). 5V·GND는 26AWG"),
]
for i, (a, n, b, c) in enumerate(HARN):
    y = DY + 10 + i * 46
    text(DX, y, a, 13, "#222", 700)
    text(DX + 140, y, n + "가닥", 13, "#c62828", 700)
    text(DX + 210, y, b, 12, "#0d47a1", 700)
    text(DX + 210, y + 18, c, 11, "#555")

# ---------------------------------------------------------------- E. 확인할 것
EX, EY = 1000, 1460
rect(EX - 12, EY - 34, 780, 310, "#fff8e1", "#ffb300", 1.5, 8, 'stroke-dasharray="8 5"')
text(EX, EY - 10, "E. 확인할 것", 16, weight=700)
notes = [
    "1. ESP32 DevKitC-1이 헤더가 납땜된 채 왔으면 헤더를 빼거나 헤더 없는 보드로",
    "2. 패드 직접 납땜은 선이 떨어지기 쉬움 → 판에 케이블 타이·핫멜트로 고정 (응력 완화)",
    "3. 접는 선 다발은 접은 상태 길이 + 펼친 상태 여유 (≈10mm 고리). 실리콘 28AWG 권장",
    "4. SHT45는 패널 3 아래 오른쪽 막힌 칸: ESP32·AMS1117·SEN68 배기와 가장 멂",
    "5. SEN68 흡·배기 면은 판 3 창 + 폼 개스킷 → 뒷벽 통풍구. 위를 향하지 않게",
    "6. ESP32 안테나 끝(위쪽 ≈6mm) 옆·앞뒤에 레인 기판·캡·선 다발을 두지 않음",
    "7. 패널 1 부품면이 TFT 뒷면(패드)을 봄 → 캡·AMS1117 모듈 패드가 TFT 패드에 닿지 않게 (간격 ≈1mm, 절연 테이프)",
    "8. 받침 12mm에 USB-C 플러그. 전원 USB만 뒤로 빼는 케이블 홈",
    "실측 필요: 각 모듈 실제 두께·패드 위치, SCD41 모듈 크기, 선 다발 굽힘 반경",
]
for i, s in enumerate(notes):
    red = s.startswith("실측")
    text(EX, EY + 18 + i * 28, s, 11, "#c62828" if red else "#222", 700 if red else 400)

e("</svg>")


def old_banner(svg):
    """이전 초안 표시 (2026-12-12 사용자 "이전 버전이면 백업을 하고 새로 만들어줘"): 위에 띠 34 px를 더하고 내용을 아래로 내림."""
    m = re.search(r'<svg [^>]*>', svg)
    tag = m.group(0)
    w, h = int(float(re.search(r'width="([\d.]+)"', tag).group(1))), int(float(re.search(r'height="([\d.]+)"', tag).group(1)))
    new = tag.replace(f'height="{h}"', f'height="{h + 34}"').replace(f'viewBox="0 0 {w} {h}"', f'viewBox="0 0 {w} {h + 34}"')
    band = (f'<rect x="0" y="0" width="{w}" height="34" fill="#c62828"/><text x="16" y="23" font-size="17" font-weight="700" fill="#fff" '
            f'font-family="Malgun Gothic, sans-serif">이전 초안 — 현재 기준 아님 (기준 docs/draft/v2, DES-HW-01 · 한눈에 보기 docs/case-layout.svg)</text>'
            f'<g transform="translate(0,34)">')
    return svg.replace(tag, new + band, 1).replace("</svg>", "</g></svg>")

path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "case-layout-v5.svg")
with open(path, "w", encoding="utf-8", newline="\n") as f:
    f.write(old_banner("\n".join(out)))
print("wrote", path)
