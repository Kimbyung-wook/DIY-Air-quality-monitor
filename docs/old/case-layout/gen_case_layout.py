# -*- coding: utf-8 -*-
"""3D 프린트 케이스 내부 배치도 (초안 3: 유선 USB 전원, 화면 뒤에 모두 넣는 작은 조약돌형).

실행: python docs/old/case-layout/gen_case_layout.py (이전 초안 백업, 2026-12-12)  →  docs/case-layout.svg

좌표 (mm, 케이스 안쪽 기준): x = 왼쪽→오른쪽 (앞에서 볼 때), y = 위→아래, z = 앞면(화면)→뒷면.
치수는 데이터시트·판매 페이지 값이고 '≈'는 추정 → 실물을 재서 PARTS 표를 고친 뒤 다시 실행.
2026-12-02: PIR·조도·엔코더 제외 (입력은 터치), 배터리·충전·승압 회로 제외 (USB 5V 유선 전원).
"""
import os
import re

S = 4.0                          # px / mm
IW, IH, ID = 80.0, 90.0, 44.0    # 안쪽 폭·높이·깊이
T = 2.4                          # 벽 두께
R = 14.0                         # 앞에서 본 모서리 반경
FEET = 3.0                       # 고무발 (바닥 흡기 틈)
OW, OH, OD = IW + 2 * T, IH + 2 * T, ID + 2 * T

W, H = 1900, 1700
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


# ---------------------------------------------------------------- 부품 (mm)
UI = "#6a1b9a"
MCU = "#3949ab"
SEN = "#2e7d32"
PWR = "#c62828"
BRD = "#8d6e63"
# (키, 색, x0, x1, y0, y1, z0, z1, 라벨, 비고)
PARTS = [
    ("TFT", UI, 18.64, 61.36, 6.4, 83.6, 0.0, 6.5, "2.4\" TFT", "77.2×42.7, 핀헤더 위쪽. 터치 포함 두께 ≈6.5"),
    ("M", BRD, 5.0, 75.0, 12.0, 62.0, 12.0, 13.6, "레인 기판", "만능기판 5×7cm (가로로)"),
    ("ESP32", MCU, 8.0, 71.0, 13.0, 38.4, 13.6, 27.0, "ESP32-S3", "≈63×25.4, 암 소켓. USB 쪽이 왼쪽 벽"),
    ("USBC", PWR, 64.0, 79.0, 44.0, 56.0, 13.6, 17.0, "USB-C", "(나중, 선택) USB-C 전원 브레이크아웃 ≈15×12. 시험 단계는 ESP32 USB로 급전"),
    ("AMS", PWR, 8.0, 25.0, 42.0, 53.0, 13.6, 19.0, "AMS1117", "AMS1117-3.3 모듈 ≈17×11 → 센서 3.3V"),
    ("C1000", PWR, 28.0, 48.0, 42.0, 52.0, 13.6, 24.0, "1000µF", "Ø10×20 눕힘, 5V 입력 (USB-C 옆)"),
    ("C470", PWR, 8.0, 60.0, 54.0, 61.0, 13.6, 22.0, "470µF×3 · 커넥터", "470µF Ø8 눕힘: AMS 출력, SEN68, SCD41"),
    ("SEN68", SEN, 2.0, 57.2, 64.0, 85.3, 18.0, 43.6, "SEN68", "55.2×21.3×25.6, 흡·배기면을 뒷벽에 (방향 확인)"),
    ("BRK", SEN, 60.0, 77.8, 14.0, 39.4, 41.0, 43.0, "SEN6x 브레이크아웃", "≈17.8×25.4, 뒷벽에 세워 붙임"),
    ("ZE07", SEN, 2.0, 27.4, 40.0, 62.4, 25.0, 43.3, "ZE07-CO", "25.4×22.4×18.3, 가스 입구를 뒷벽으로"),
    ("SCD41", SEN, 30.0, 55.0, 40.0, 60.0, 34.0, 43.0, "SCD41", "알리 모듈 ≈25×20 (실측), 받침 위"),
    ("SHT45", SEN, 61.0, 78.8, 63.5, 89.1, 40.0, 42.0, "SHT45", "17.8×25.6, 막힌 구석 칸 (오른쪽 아래)"),
]
P = {p[0]: p for p in PARTS}
POCKET = (59.0, 80.0, 63.0, 90.0, 15.0, 44.0)   # SHT45 칸 (x0, x1, y0, y1, z0, z1)


# ---------------------------------------------------------------- 공통
def outline(ox, oy, w_mm, h_mm, r_mm, title, sub):
    rect(ox - T * S, oy - T * S, (w_mm + 2 * T) * S, (h_mm + 2 * T) * S, "#eceff1", "#455a64", 2, r_mm * S)
    rect(ox, oy, w_mm * S, h_mm * S, "#ffffff", rx=max(r_mm - T, 1) * S)
    text(ox + w_mm * S / 2, oy - T * S - 28, title, 15, weight=700, anchor="middle")
    text(ox + w_mm * S / 2, oy - T * S - 12, sub, 11, "#555", anchor="middle")


def part_box(x0, y0, w, h, color, label, size=11):
    rect(x0, y0, w, h, color, color, 1.4, 2, 'fill-opacity="0.22"')
    if label and w > 30 and h > 13:
        text(x0 + w / 2, y0 + h / 2 + 4, label, size, color, 700, "middle")


def slots(x0, y0, w, h, horizontal=True, pitch=3.5):
    if horizontal:
        for i in range(int(h / (pitch * S))):
            rect(x0, y0 + i * pitch * S + 2, w, 1.6 * S, "#546e7a", rx=2)
    else:
        for i in range(int(w / (pitch * S))):
            rect(x0 + i * pitch * S + 2, y0, 1.6 * S, h, "#546e7a", rx=2)


def arrow(x1, y1, x2, y2):
    line(x1, y1, x2, y2, "#0288d1", 2.5, 'marker-end="url(#af)"')


def dim(x1, y1, x2, y2, label, vertical=False):
    c = "#00796b"
    line(x1, y1, x2, y2, c, 1, 'marker-start="url(#ar)" marker-end="url(#ar)"')
    if vertical:
        text(x1 - 6, (y1 + y2) / 2 + 4, label, 12, c, 700, "end")
    else:
        text((x1 + x2) / 2, y1 + 16, label, 12, c, 700, "middle")


def port(x, y, w, h, label="", lx=0, ly=0, anchor="middle"):
    rect(x, y, w, h, "#ffcc80", "#e65100", 1.5, 2)
    if label:
        text(lx, ly, label, 10, "#e65100", 700, anchor)


# ---------------------------------------------------------------- 머리말
e(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">')
e('<defs>'
  '<marker id="ar" viewBox="0 0 10 10" refX="5" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">'
  '<path d="M0,0 L10,5 L0,10 z" fill="#00796b"/></marker>'
  '<marker id="af" viewBox="0 0 10 10" refX="5" refY="5" markerWidth="5" markerHeight="5" orient="auto">'
  '<path d="M0,0 L10,5 L0,10 z" fill="#0288d1"/></marker></defs>')
e('<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}</style>')
rect(0, 0, W, H, "#ffffff")
text(40, 36, "케이스 내부 배치도 (초안 3) — 유선 USB 전원, 화면 뒤에 모두 넣는 조약돌형", 22, weight=700)
text(40, 60, f"바깥 약 {OW:.0f} × {OH:.0f} × {OD:.0f} mm (폭 × 높이 × 깊이, 고무발 제외), 벽 {T}mm, 앞에서 본 모서리 R{R:.0f}. "
     "앞층 = 화면 + 레인 기판(ESP32·USB-C·AMS1117·캡), 뒤층 = 센서", 13, "#555")
text(40, 80, "배터리·충전·승압 회로, PIR·조도·엔코더 없음. 1mm = 4px 같은 비율. '≈'는 추정값 → 실물을 재서 CAD로",
     12, "#c62828", 700)

ROW1 = 170

# ---------------------------------------------------------------- 1. 앞면도
FX = 70
outline(FX, ROW1, IW, IH, R, "앞면도", "화면만 보이는 앞판")
n, c, x0, x1, y0, y1, *_ = P["TFT"]
rect(FX + x0 * S, ROW1 + y0 * S, (x1 - x0) * S, (y1 - y0) * S, "#fce4ec", c, 1.4, 2, 'stroke-dasharray="5 3"')
vx0, vy0 = 40 - 36.72 / 2, 19.0
rect(FX + vx0 * S, ROW1 + vy0 * S, 36.72 * S, 48.96 * S, "#263238", "#000", 1.5, 3)
text(FX + 40 * S, ROW1 + (vy0 + 22) * S, "화면 창", 14, "#eceff1", 700, "middle")
text(FX + 40 * S, ROW1 + (vy0 + 27) * S, "36.7 × 49.0", 11, "#b0bec5", 400, "middle")
text(FX + 40 * S, ROW1 + (vy0 + 31) * S, "(위치 실측)", 10, "#b0bec5", 400, "middle")
text(FX + 40 * S, ROW1 + 81 * S, "TFT 기판 77.2 × 42.7", 10, c, 700, "middle")
text(FX + 40 * S, ROW1 + 10.5 * S, "핀헤더", 10, c, 700, "middle")
port(FX - T * S - 6, ROW1 + 22 * S, 6, 8 * S, "업로드 USB", FX + 2 * S, ROW1 + 20 * S, "start")
port(FX + (IW + T) * S, ROW1 + 47 * S, 6, 7 * S, "전원 USB-C", FX + (IW - 2) * S, ROW1 + 45 * S, "end")
for fx in (10, IW - 22):
    rect(FX + fx * S, ROW1 + (IH + T) * S, 12 * S, FEET * S, "#78909c", rx=3)
dim(FX - T * S, ROW1 + (IH + T + FEET) * S + 14, FX + (IW + T) * S, ROW1 + (IH + T + FEET) * S + 14, f"{OW:.0f}")
dim(FX - T * S - 26, ROW1 - T * S, FX - T * S - 26, ROW1 + (IH + T) * S, f"{OH:.0f}", True)

# ---------------------------------------------------------------- 2. 앞층 (레인 기판)
AX = 470
outline(AX, ROW1, IW, IH, R, "앞층 (z 12~27): 레인 기판", "TFT를 떼고 앞에서 본 모습")
for k in ("M", "ESP32", "USBC", "AMS", "C1000", "C470"):
    n, c, x0, x1, y0, y1, z0, z1, lab, _ = P[k]
    part_box(AX + x0 * S, ROW1 + y0 * S, (x1 - x0) * S, (y1 - y0) * S, c, "" if k == "M" else lab,
             10 if k == "C470" else 11)
text(AX + 40 * S, ROW1 + 64 * S + 10, "레인 기판 5×7cm (가로)", 10, BRD, 700, "middle")
n, c, x0, x1, y0, y1, *_ = P["TFT"]
rect(AX + x0 * S, ROW1 + y0 * S, (x1 - x0) * S, 5 * S, "none", UI, 1.4, 2, 'stroke-dasharray="4 3"')
text(AX + 40 * S, ROW1 + 4.8 * S, "TFT 핀헤더 → 선이 기판 위 가장자리로", 10, UI, 700, "middle")
text(AX + 40 * S, ROW1 + 76 * S, "아래 공간 = SEN68 (뒤층)", 10, "#777", 700, "middle")
port(AX - T * S - 6, ROW1 + 22 * S, 6, 8 * S)
port(AX + (IW + T) * S, ROW1 + 47 * S, 6, 7 * S)
slots(AX + 12 * S, ROW1 - T * S, 56 * S, T * S, horizontal=False, pitch=4)
for xx in (9, 71):
    arrow(AX + xx * S, ROW1 + 8 * S, AX + xx * S, ROW1 + 1 * S)

# ---------------------------------------------------------------- 3. 뒤층 (센서)
BX = 870
outline(BX, ROW1, IW, IH, R, "뒤층 (z 18~44): 센서", "앞에서 본 투영 (뒷판을 열면 좌우 반대)")
for k in ("SEN68", "BRK", "ZE07", "SCD41", "SHT45"):
    n, c, x0, x1, y0, y1, z0, z1, lab, _ = P[k]
    part_box(BX + x0 * S, ROW1 + y0 * S, (x1 - x0) * S, (y1 - y0) * S, c, "브레이크아웃" if k == "BRK" else lab)
px0, px1, py0, py1, *_ = POCKET
line(BX + px0 * S, ROW1 + py0 * S, BX + px0 * S, ROW1 + IH * S, "#455a64", 3)
line(BX + px0 * S, ROW1 + py0 * S, BX + IW * S, ROW1 + py0 * S, "#455a64", 3)
text(BX + 69.5 * S, ROW1 + 62 * S - 4, "SHT45 칸", 10, "#37474f", 700, "middle")
rect(BX + 4 * S, ROW1 + 4 * S, 52 * S, 30 * S, "#e3f2fd", "#90caf9", 1, 4, 'stroke-dasharray="4 3"')
text(BX + 30 * S, ROW1 + 18 * S, "빈 공간 = 배기 통로", 11, "#1565c0", 700, "middle")
text(BX + 30 * S, ROW1 + 23 * S, "(앞층 ESP32 열이 윗면으로)", 10, "#1565c0", 400, "middle")
slots(BX + 4 * S, ROW1 + IH * S, 72 * S, T * S, horizontal=False)
slots(BX + IW * S, ROW1 + 66 * S, T * S, 20 * S)
for xx in (15, 42, 70):
    arrow(BX + xx * S, ROW1 + (IH + 12) * S, BX + xx * S, ROW1 + (IH + 3) * S)
text(BX + 40 * S, ROW1 + (IH + 16) * S, "바닥 흡기 (고무발 3mm 틈)", 10, "#0288d1", 700, "middle")

# ---------------------------------------------------------------- 4. 옆 단면
SX = 1290
outline(SX, ROW1, ID, IH, 8, "옆 단면", "왼쪽 = 앞(화면), 오른쪽 = 뒤")
for k in ("TFT", "M", "ESP32", "AMS", "C1000", "C470", "SEN68", "ZE07", "SCD41", "SHT45", "BRK"):
    n, c, x0, x1, y0, y1, z0, z1, lab, _ = P[k]
    lab = {"C1000": "캡", "ZE07": "ZE07·SCD41", "SCD41": "", "SHT45": "", "C470": "", "AMS": "",
           "M": "", "TFT": "", "BRK": ""}.get(k, lab)
    part_box(SX + z0 * S, ROW1 + y0 * S, (z1 - z0) * S, (y1 - y0) * S, c, lab, 10)
text(SX + 3.2 * S, ROW1 + 45 * S, "TFT", 10, UI, 700, "middle", f'transform="rotate(-90 {SX + 3.2 * S} {ROW1 + 45 * S})"')
text(SX + 10.5 * S, ROW1 + 37 * S, "레인 기판", 10, BRD, 700, "middle",
     f'transform="rotate(-90 {SX + 10.5 * S} {ROW1 + 37 * S})"')
pz0 = POCKET[4]
line(SX + pz0 * S, ROW1 + POCKET[2] * S, SX + pz0 * S, ROW1 + IH * S, "#455a64", 2, 'stroke-dasharray="6 3"')
slots(SX + ID * S, ROW1 + 40 * S, T * S, 22 * S)
slots(SX + ID * S, ROW1 + 65 * S, T * S, 20 * S)
slots(SX + 6 * S, ROW1 - T * S, 30 * S, T * S, horizontal=False, pitch=4)
arrow(SX + (ID + 12) * S, ROW1 + 50 * S, SX + (ID + 3) * S, ROW1 + 50 * S)
arrow(SX + (ID + 12) * S, ROW1 + 70 * S, SX + (ID + 3) * S, ROW1 + 70 * S)
arrow(SX + (ID + 3) * S, ROW1 + 80 * S, SX + (ID + 12) * S, ROW1 + 80 * S)
text(SX + (ID + 4) * S, ROW1 + 38 * S, "센서 흡기", 10, "#0288d1", 700)
text(SX + (ID + 4) * S, ROW1 + 66 * S - 6, "SEN68 흡·배기", 10, "#0288d1", 700)
text(SX + (ID + 4) * S, ROW1 + 3 * S, "↑ 윗면 배기", 10, "#0288d1", 700)
dim(SX - T * S, ROW1 + (IH + T) * S + 14, SX + (ID + T) * S, ROW1 + (IH + T) * S + 14, f"{OD:.0f}")

# ---------------------------------------------------------------- 레인 기판
LANE_C = {"5V": "#ff9800", "3V3_MCU": "#e53935", "3V3_SEN": "#ad1457", "GND": "#263238",
          "SDA": "#1e88e5", "SCL": "#f9a825"}


def tw(s, size=11):
    return sum(size * (1.0 if ord(ch) > 0x2E80 else 0.58) for ch in s)


def wrap(s, maxw, size=11):
    lines_, cur = [], ""
    for wd in s.split(" "):
        cand = (cur + " " + wd) if cur else wd
        if cur and tw(cand, size) > maxw:
            lines_.append(cur)
            cur = "   " + wd
        else:
            cur = cand
    lines_.append(cur)
    return lines_


ROW2 = 640
LX, LW = 40, 860
text(LX, ROW2, "레인 기판 (만능기판 5×7cm 1장, 뒷면에 주석 도금선으로 긴 공통선)", 15, weight=700)
text(LX, ROW2 + 18, "시험 단계는 ESP32 USB 포트 하나로 전부 급전 (SS34·AO3400 없음). 3V3_MCU(ESP32 보드 LDO)와 3V3_SEN(AMS1117)은 절대 잇지 않음, GND만 공통", 11, "#555")
lanes = ["5V", "3V3_MCU", "3V3_SEN", "GND", "SDA", "SCL"]
by = ROW2 + 34
bh = 26 + len(lanes) * 16
rect(LX, by, LW, bh, "#c8a96a", "#8d6e63", 1.5, 4)
desc = {
    "5V": "ESP32 5V 핀(출력, 시험 단계) + 1000µF·100nF → AMS1117 VIN, ZE07 Vin",
    "3V3_MCU": "ESP32 3V3 핀 출력 → TFT VCC (보드 LDO 800mA, 센서는 물리지 않음)",
    "3V3_SEN": "AMS1117 VOUT + 470µF·100nF → SEN68(470µF), SCD41(470µF), SHT45",
    "GND": "한 점 접지: USB-C GND 근처에서 모음",
    "SDA": "GPIO1 → SEN68, SCD41, SHT45",
    "SCL": "GPIO2 → 〃",
}
for i, ln in enumerate(lanes):
    ly = by + 18 + i * 16
    rect(LX + 10, ly - 4, LW - 20, 9, LANE_C[ln], rx=2)
    dark = ln in ("SCL", "5V")
    text(LX + 14, ly + 4, ln, 10, "#222" if dark else "#fff", 700)
    text(LX + 110, ly + 4, desc[ln], 10, "#222" if dark else "#fff")
conns = [
    ("USB-C", "(나중, 선택) 전원 전용 브레이크아웃 (VBUS·GND·CC1/CC2 5.1kΩ), 오른쪽 벽. 지금은 ESP32 USB로 급전 (5V 2A 충전기)"),
    ("ESP32 소켓", "USB 포트로 전체 급전, 5V 핀 → 5V 레인, 3V3 핀 → 3V3_MCU, GPIO1/2 → SDA/SCL, "
                  "GPIO16 ← ZE07 TXD (RXD 미연결, DEC-HW-09)"),
    ("J_TFT 14", "1:1 선: VCC=3V3_MCU, GND, CS 10, RST 14, DC 9, MOSI 11, SCK 12, LED 13 (LED 핀 전류 10mA 이하일 때, 크면 3V3 고정), "
                 "MISO 8, T_CLK 12, T_CS 21, T_DIN 11, T_DO 8, T_IRQ 39"),
    ("J_SEN68 4", "브레이크아웃 VDD=3V3_SEN, GND, SDA, SCL + 레인 쪽 470µF (5V 금지)"),
    ("J_SCD41 4", "3V3_SEN, GND, SDA, SCL + 레인 쪽 470µF"),
    ("J_SHT45 4", "3V3_SEN, GND, SDA, SCL (STEMMA QT 케이블 써도 됨)"),
    ("J_ZE07 3", "Vin=5V, GND, TXD → GPIO16 + 100nF (RXD 미연결)"),
    ("센서 쪽", "100nF 세라믹은 센서 보드에 있는지 확인 (알리 SCD41, SEN6x 브레이크아웃). 없으면 VDD–GND에 납땜"),
]
cy = by + bh + 22
k = 0
for name, pins in conns:
    text(LX, cy + k * 17, name, 11, "#222", 700)
    for seg in wrap(pins, LW - 100):
        text(LX + 92, cy + k * 17, seg, 11, "#444")
        k += 1
end_conn = cy + k * 17

# ---------------------------------------------------------------- 부품표
TX, TY = 960, ROW2
text(TX, TY, "부품 위치 (mm, x 왼→오, y 위→아래, z 앞→뒤)", 15, weight=700)
cols = [0, 175, 255, 335, 410]
for kk, h in enumerate(["부품", "x", "y", "z", "비고"]):
    text(TX + cols[kk], TY + 26, h, 11, "#555", 700)
line(TX, TY + 32, TX + 900, TY + 32, "#ccc")
for i, (n, c, x0, x1, y0, y1, z0, z1, lab, note) in enumerate(PARTS):
    y = TY + 50 + i * 18
    rect(TX - 10, y - 9, 6, 10, c)
    text(TX + cols[0], y, lab, 11, c, 700)
    text(TX + cols[1], y, f"{x0:g}–{x1:g}", 11, "#333")
    text(TX + cols[2], y, f"{y0:g}–{y1:g}", 11, "#333")
    text(TX + cols[3], y, f"{z0:g}–{z1:g}", 11, "#333")
    text(TX + cols[4], y, note, 11, "#555")
end_tab = TY + 50 + len(PARTS) * 18

# ---------------------------------------------------------------- 전선 표
HY = max(end_conn, end_tab) + 40
text(40, HY, "전선 (길이는 배치 기준 추정, 서비스 여유 2~3cm 포함)", 15, weight=700)
harness = [
    ("W1", "TFT ↔ 기판", "14", "≈6cm", "TFT 핀헤더에 직접 납땜 (커넥터를 쓰면 화면과 기판 사이를 더 띄워야 함)"),
    ("W2", "기판 ↔ SEN68", "4+6", "≈6cm", "기판 → 브레이크아웃 4가닥, 브레이크아웃 → SEN68 JST-GH 6핀 (1번 핀 방향 확인)"),
    ("W3", "기판 ↔ SCD41", "4", "≈5cm", "3.3V·GND는 꼬아서"),
    ("W4", "기판 ↔ ZE07-CO", "3", "≈5cm", "ZE07 핀 간격이 좁음 → 핀에 선을 직접 납땜하거나 소켓"),
    ("W5", "기판 ↔ SHT45", "4", "≈7cm", "SHT45 칸 벽의 작은 구멍(Ø4)으로 통과 → 글루로 막기"),
]
for i, (a, b, c_, d, f) in enumerate(harness):
    y = HY + 26 + i * 19
    text(40, y, a, 11, "#222", 700)
    text(80, y, b, 11, "#0d47a1", 700)
    text(220, y, c_ + "가닥", 11)
    text(290, y, d, 11)
    text(350, y, f, 11, "#555")
text(40, HY + 26 + len(harness) * 19 + 6,
     "전력: 5V 평균 약 0.15~0.27A, 순간 약 0.72A (ESP32 Wi-Fi 송신 + SCD41 측정 겹칠 때) → 5V 1A 이상, 2A 어댑터 권장", 11, "#555")

# ---------------------------------------------------------------- 메모
NX, NY = 960, HY
notes = [
    "1. 초안: 치수는 판매 표기값. 실물(SCD41 알리 모듈, USB-C 브레이크아웃, AMS1117 모듈, ESP32 핀 줄 간격,",
    "   TFT 보이는 영역 위치, SEN68 흡·배기 방향)을 재서 PARTS 표를 고친 뒤 CAD로",
    "2. 열: ESP32·AMS1117은 앞층, 센서는 뒤층 아래. 바닥·뒤 아래로 흡기 → 윗면 배기 (뒤층 위쪽 빈 공간이 통로)",
    "3. SHT45는 오른쪽 아래 구석의 막힌 칸 (오른쪽 벽·바닥·뒷벽 슬롯). 조립 후 다른 온습도계와 비교해",
    "   오프셋 정하기 (실측 필요)",
    "4. SEN68 흡기와 배기 사이에 뒷판 안쪽 리브 → 배기가 다시 흡기로 돌지 않게",
    "5. 분할: 앞판(화면 창) + 몸통 + 뒷판. 뒷판을 열면 센서 손볼 수 있게, M2.5 열압입 인서트",
    "6. 출력: PETG 또는 ASA. 둥근 모서리는 앞판 R14, 옆·뒤 가장자리는 R5 이상 필렛",
    "7. 시험 단계는 ESP32 USB(왼쪽) 하나로 급전·업로드. 나중에 오른쪽 USB-C를 달면 둘을 동시에 꽂지 않음 (SS34 없음)",
    "8. 세워서 볼 때 화면이 위를 보게 하려면 뒤쪽 아래를 비스듬히 깎아 10~15° 기울이기 (선택)",
    "9. 전해 캡 극성(흰 띠 = −) 주의. 16V 내압이라 5V·3.3V에 여유 충분",
]
rect(NX - 12, NY - 22, 920, 32 + len(notes) * 19, "#fff8e1", "#ffb300", 1.5, 8, 'stroke-dasharray="8 5"')
for i, s in enumerate(notes):
    text(NX, NY + i * 19 + 2, s, 11, "#222" if not s.startswith(" ") else "#444")

H_used = int(max(HY + 26 + len(harness) * 19 + 30, NY + len(notes) * 19 + 20))
svg = "\n".join(out).replace(f'height="{H}" viewBox="0 0 {W} {H}"', f'height="{H_used}" viewBox="0 0 {W} {H_used}"', 1)
svg += "\n</svg>"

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

path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "case-layout.svg")
with open(path, "w", encoding="utf-8", newline="\n") as f:
    f.write(old_banner(svg))
print("wrote", path)
