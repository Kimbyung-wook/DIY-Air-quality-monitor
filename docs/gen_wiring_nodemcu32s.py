# -*- coding: utf-8 -*-
"""NodeMCU-32S(ESP-32S, 클래식 ESP32) 본 보드 bring-up 배선도 SVG 생성 (DEC-HW-14, 처음엔 임시 DEC-HW-12).
케이스에 넣는 본 배선 (5V 레인·AMS1117 센서 레일·TFT VCC 5V·1000µF ×2)은 docs/draft/v3/fold-panel-wiring.svg·docs/wiring-harness.md.

실행: python docs/gen_wiring_nodemcu32s.py  →  docs/wiring-nodemcu32s.svg
핀은 firmware/include/pins_nodemcu32s.h (env:esp32*·esp32_st7789*, 화면 칩별 DEC-HW-26). 그리는 모양은 옛 docs/old/wiring/gen_wiring_bringup_esp32s3.py와 같음. 본 구성 전체 배선은 gen_wiring_full.py.
보드 핀 순서는 흔한 38핀 NodeMCU-32S 기준 → 실물 인쇄로 확인.
"""
import os

W, H = 1600, 1770
out = []


def e(s):
    out.append(s)


def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def text(x, y, s, size=13, fill="#222", weight=400, anchor="start", extra=""):
    e(f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{weight}" fill="{fill}" '
      f'text-anchor="{anchor}" {extra}>{esc(s)}</text>')


def rect(x, y, w, h, fill, stroke="none", sw=1, rx=0, extra=""):
    e(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{rx}" fill="{fill}" stroke="{stroke}" '
      f'stroke-width="{sw}" {extra}/>')


def pin(x, y, used=True):
    rect(x - 6, y - 6, 12, 12, "#d4af37" if used else "#b9a46a", "#6b5a1e", 1, 2)
    e(f'<circle cx="{x}" cy="{y}" r="2.6" fill="#3b3b3b"/>')


def wire(pts, color, dot_end=False, dot_start=False):
    d = "M" + " L".join(f"{x},{y}" for x, y in pts)
    e(f'<path d="{d}" class="w" stroke="#00000055" stroke-width="7.5" transform="translate(1,1.5)"/>')
    e(f'<path d="{d}" class="w" stroke="{color}"/>')
    if dot_end:
        x, y = pts[-1]
        e(f'<circle cx="{x}" cy="{y}" r="6" fill="{color}" stroke="#222" stroke-width="1.2"/>')
    if dot_start:
        x, y = pts[0]
        e(f'<circle cx="{x}" cy="{y}" r="6" fill="{color}" stroke="#222" stroke-width="1.2"/>')


C = {
    "3V3": "#e53935", "GND": "#263238", "SDA": "#1e88e5", "SCL": "#f9c80e",
    "SCK": "#8e24aa", "MOSI": "#43a047", "MISO": "#00acc1", "CS": "#fb8c00", "DC": "#8d6e63",
    "RST": "#9e9e9e", "LED": "#ec407a", "TCS": "#ff5722", "TIRQ": "#9ccc65",
    "5V": "#b71c1c", "UART": "#26a69a",
}

# ---------------------------------------------------------------- 머리말
e(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">')
e('<defs>'
  '<pattern id="holes" width="16" height="16" patternUnits="userSpaceOnUse"><rect x="6" y="6" width="5" height="5" rx="1" fill="#c4c4c4"/></pattern>'
  '<filter id="sh" x="-10%" y="-10%" width="120%" height="120%"><feDropShadow dx="1.5" dy="2" stdDeviation="1.3" flood-opacity=".35"/></filter>'
  '<linearGradient id="scr" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#2b3a42"/><stop offset="1" stop-color="#05080a"/></linearGradient>'
  '<linearGradient id="can" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#eceff1"/><stop offset="1" stop-color="#a7adb2"/></linearGradient>'
  '<linearGradient id="sen" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#5f6a72"/><stop offset="1" stop-color="#2f363b"/></linearGradient>'
  '</defs>')
e('<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}'
  '.w{fill:none;stroke-width:5;stroke-linecap:round;stroke-linejoin:round}</style>')
rect(0, 0, W, H, "#ffffff")
text(40, 34, "NodeMCU-32S bring-up 배선도 (본 보드, DEC-HW-14) — ESP-32S + 2.4\" 터치 TFT + SCD41 + SHT45 + SEN68 + ZE07-CO", 21, weight=700)
text(40, 58, "펌웨어 환경은 화면 칩별 (아래 '순서', DEC-HW-26). 핀 firmware/include/pins_nodemcu32s.h. "
     "USB 하나로 동작, 센서도 보드 3V3에서 받는 bring-up 구성. 케이스 본 배선 (AMS1117 센서 레일·TFT 5V) = draft/v3/fold-panel-wiring.svg", 13, "#555")

# ---------------------------------------------------------------- NodeMCU-32S (38핀, 위 = 안테나, 아래 = USB)
BX, BY, BW, BH = 650, 100, 180, 760
J1X, J3X = BX + 16, BX + BW - 16
P0, PITCH = 200, 31


def py(n):
    return P0 + (n - 1) * PITCH


J1 = ["3V3", "EN", "36", "39", "34", "35", "32", "33", "25", "26", "27", "14", "12", "GND", "13", "SD2", "SD3", "CMD",
      "5V"]
J3 = ["GND", "23", "22", "TX", "RX", "21", "GND", "19", "18", "5", "17", "16", "4", "0", "2", "15", "SD1", "SD0", "CLK"]
USED1 = {1, 7, 8, 9, 10, 11, 14, 19}
USED3 = {1, 2, 3, 6, 8, 9, 12, 13}

rect(BX, BY, BW, BH, "#1d1d1f", "#000", 1.5, 8, 'filter="url(#sh)"')
rect(BX + 30, BY + 8, BW - 60, 78, "url(#can)", "#777", 1, 3)
text(BX + BW / 2, BY + 40, "ESP-32S", 13, "#333", 700, "middle")
text(BX + BW / 2, BY + 58, "4MB · PSRAM 없음", 11, "#333", 400, "middle")
for i, name in enumerate(J1, 1):
    y = py(i)
    pin(J1X, y, i in USED1)
    lab = name if not name.isdigit() else "IO" + name
    text(J1X + 12, y + 4, lab, 11, "#fff" if i in USED1 else "#8a8a8a", 700 if i in USED1 else 400)
for i, name in enumerate(J3, 1):
    y = py(i)
    pin(J3X, y, i in USED3)
    lab = name if not name.isdigit() else "IO" + name
    text(J3X - 12, y + 4, lab, 11, "#fff" if i in USED3 else "#8a8a8a", 700 if i in USED3 else 400, "end")
text(BX + BW / 2, BY + 76, "NodeMCU-32S", 11, "#333", 700, "middle")
rect(BX + BW / 2 - 22, BY + BH - 34, 44, 26, "#b0b4b8", "#666", 1, 6)
rect(BX + BW / 2 - 14, BY + BH - 26, 28, 10, "#3a3a3a", rx=4)
text(BX + BW / 2, BY + BH + 18, "USB-C (전원·업로드·로그)", 11, "#4fc3f7", 700, "middle")

# ---------------------------------------------------------------- 2.4" TFT 모듈 (핀헤더를 오른쪽으로 돌려 그림)
TX0, TY0, TW, TH = 60, 170, 360, 520
rect(TX0, TY0, TW, TH, "#c62828", "#7f0000", 1.5, 8, 'filter="url(#sh)"')
rect(TX0 + 24, TY0 + 40, 230, TH - 80, "#e0e0e0", "#999", 1, 2)
rect(TX0 + 32, TY0 + 50, 214, TH - 100, "url(#scr)")
text(TX0 + 139, TY0 + TH / 2 - 10, "2.4\" SPI TFT", 16, "#cfd8dc", 700, "middle")
text(TX0 + 139, TY0 + TH / 2 + 12, "240×320 + 저항막 터치", 12, "#90a4ae", 400, "middle")
text(TX0 + 139, TY0 + TH / 2 + 32, "ILI9341 / ST7789 자동 판별", 11, "#90a4ae", 400, "middle")
TPX = TX0 + TW - 18
TFT_PINS = ["VCC", "GND", "CS", "RESET", "DC", "SDI(MOSI)", "SCK", "LED", "SDO(MISO)", "T_CLK", "T_CS", "T_DIN",
            "T_DO", "T_IRQ"]
T0, TP = 230, 31


def ty(i):
    return T0 + i * TP


for i, name in enumerate(TFT_PINS):
    pin(TPX, ty(i))
    text(TPX - 12, ty(i) + 4, name, 11, "#fff", 700, "end")
text(TX0 + TW / 2, TY0 + TH + 22, "실물은 핀헤더가 한쪽 짧은 변에 한 줄 (이름은 보드 인쇄 기준으로 확인)", 11, "#555", 400, "middle")

# TFT → 왼쪽 핀 (차선 x를 따로 써서 수평-수직-수평)
LP = J1X


def left(i, n, lane, color):
    wire([(TPX, ty(i)), (lane, ty(i)), (lane, py(n)), (LP, py(n))], color)


left(0, 1, 610, C["3V3"])      # VCC → 3V3
left(1, 14, 595, C["GND"])     # GND → GND (왼쪽 14번)
left(2, 11, 560, C["CS"])      # CS → IO27
left(3, 9, 545, C["RST"])      # RESET → IO25
left(4, 10, 575, C["DC"])      # DC → IO26
left(7, 7, 515, C["LED"])      # LED → IO32
left(10, 8, 530, C["TCS"])     # T_CS → IO33

# SPI·T_IRQ는 오른쪽 핀이라 보드 아래로 돌아감 (차선 x, 아래 y, 오른쪽 차선 x, 오른쪽 핀 번호)
RP3 = J3X


def under(i, lane, yb, rlane, n, color):
    wire([(TPX, ty(i)), (lane, ty(i)), (lane, yb), (rlane, yb), (rlane, py(n)), (RP3, py(n))], color)


def join(i, lane, color):  # 터치 핀을 같은 SPI 선의 세로 차선에 합침
    wire([(TPX, ty(i)), (lane, ty(i))], color, dot_end=True)


under(5, 470, 905, 870, 2, C["MOSI"])   # SDI → IO23
under(6, 485, 920, 910, 9, C["SCK"])    # SCK → IO18
under(8, 440, 935, 890, 8, C["MISO"])   # SDO → IO19
under(13, 425, 950, 930, 13, C["TIRQ"])  # T_IRQ → IO4
join(11, 470, C["MOSI"])   # T_DIN
join(9, 485, C["SCK"])     # T_CLK
join(12, 440, C["MISO"])   # T_DO

# ---------------------------------------------------------------- 브레드보드 전원 레일 (센서용 3.3V / GND)
RX0 = 1040
rect(RX0 - 14, 120, 66, 720, "#f2f2f2", "#c8c8c8", 1.5, 6, 'filter="url(#sh)"')
e(f'<line x1="{RX0}" y1="130" x2="{RX0}" y2="830" stroke="#e53935" stroke-width="1.5"/>')
e(f'<line x1="{RX0 + 38}" y1="130" x2="{RX0 + 38}" y2="830" stroke="#1e88e5" stroke-width="1.5"/>')
rect(RX0 + 4, 130, 14, 700, "url(#holes)")
rect(RX0 + 20, 130, 14, 700, "url(#holes)")
text(RX0 + 11, 116, "+", 15, "#e53935", 700, "middle")
text(RX0 + 27, 116, "−", 15, "#1e88e5", 700, "middle")
text(RX0 + 19, 860, "전원 레일", 11, "#666", 400, "middle")
RP, RN = RX0 + 11, RX0 + 27  # + 레일, − 레일 구멍 x

# 3V3 (J1-1) → 보드 위로 돌아 + 레일
wire([(J1X, py(1)), (632, py(1)), (632, 80), (RP, 80), (RP, 140)], C["3V3"], dot_end=True)  # 3V3 왼쪽 1번
# GND (J3-1) → − 레일
wire([(J3X, py(1)), (960, py(1)), (960, 150), (RN, 150)], C["GND"], dot_end=True)

# ---------------------------------------------------------------- SCD41 모듈
SX, SY = 1170, 150
rect(SX, SY, 170, 170, "#1b5e20", "#0b3d0f", 1.5, 6, 'filter="url(#sh)"')
rect(SX + 70, SY + 40, 80, 80, "#cfd8dc", "#78909c", 1, 3)
rect(SX + 88, SY + 58, 44, 44, "#455a64", rx=3)
text(SX + 110, SY + 140, "SCD41", 15, "#fff", 700, "middle")
text(SX + 110, SY + 158, "0x62", 11, "#c8e6c9", 400, "middle")
SCD = {"GND": SY + 30, "VDD": SY + 60, "SCL": SY + 90, "SDA": SY + 120}
for k, y in SCD.items():
    pin(SX + 14, y)
    text(SX + 26, y + 4, k, 11, "#fff", 700)

# ---------------------------------------------------------------- SHT45 (Adafruit 보드)
HX, HY = 1170, 350
rect(HX, HY, 170, 140, "#37474f", "#1c262b", 1.5, 6, 'filter="url(#sh)"')
rect(HX + 104, HY + 46, 30, 30, "#cfd8dc", "#78909c", 1, 3)
text(HX + 119, HY + 104, "SHT45", 14, "#fff", 700, "middle")
text(HX + 119, HY + 122, "0x44", 11, "#cfd8dc", 400, "middle")
SHT = {"VIN": HY + 25, "GND": HY + 55, "SCL": HY + 85, "SDA": HY + 115}
for k, y in SHT.items():
    pin(HX + 14, y)
    text(HX + 26, y + 4, k, 11, "#fff", 700)
text(HX + 180, HY + 30, "3Vo 핀은 비움", 11, "#555")
text(HX + 180, HY + 48, "(STEMMA QT 케이블로 연결해도 됨)", 11, "#555")

# ---------------------------------------------------------------- SEN6x 브레이크아웃 + SEN68
KX, KY = 1170, 530
rect(KX, KY, 150, 190, "#283593", "#1a237e", 1.5, 6, 'filter="url(#sh)"')
text(KX + 80, KY + 150, "SEN6x", 14, "#fff", 700, "middle")
text(KX + 80, KY + 168, "브레이크아웃", 11, "#c5cae9", 400, "middle")
BRK = {"VDD": KY + 30, "GND": KY + 60, "SDA": KY + 90, "SCL": KY + 120}
for k, y in BRK.items():
    pin(KX + 14, y)
    text(KX + 26, y + 4, k, 11, "#fff", 700)
rect(KX + 128, KY + 30, 22, 90, "#f5f5f5", "#999", 1, 2)  # JST-GH 소켓
text(KX + 139, KY + 22, "GH", 10, "#c5cae9", 400, "middle")
# JST-GH 6핀 케이블
for j in range(6):
    yy = KY + 40 + j * 14
    e(f'<path d="M{KX + 150},{yy} C{KX + 200},{yy} {KX + 220},{KY + 80 + j * 12} {KX + 262},{KY + 80 + j * 12}" '
      f'fill="none" stroke="{["#e53935", "#222", "#1e88e5", "#f9c80e", "#222", "#e53935"][j]}" stroke-width="3"/>')
SNX = KX + 262
rect(SNX, KY + 20, 140, 210, "url(#sen)", "#222", 1.5, 8, 'filter="url(#sh)"')
for k in range(5):
    e(f'<line x1="{SNX + 18}" y1="{KY + 120 + k * 12}" x2="{SNX + 122}" y2="{KY + 120 + k * 12}" stroke="#20262a" stroke-width="5" stroke-linecap="round"/>')
text(SNX + 70, KY + 60, "SEN68", 18, "#fff", 700, "middle")
text(SNX + 70, KY + 80, "0x6B, 3.3V 전용", 11, "#cfd8dc", 400, "middle")
text(SNX + 70, KY + 100, "팬 흡기·배기 막지 않기", 10, "#b0bec5", 400, "middle")
text(KX, KY + 260, "JST-GH 6핀: 1 VDD · 2 GND · 3 SDA · 4 SCL · 5 GND · 6 VDD", 11, "#333", 400, "start")
text(KX, KY + 278, "케이블 1번 핀이 양쪽에서 같은 위치인지 확인 (뒤집히면 전원 반대)", 11, "#c62828", 700, "start")

# 레일 → 센서 전원
wire([(RP, SCD["VDD"]), (SX + 14, SCD["VDD"])], C["3V3"], dot_start=True)
wire([(RN, SCD["GND"]), (SX + 14, SCD["GND"])], C["GND"], dot_start=True)
wire([(RP, BRK["VDD"]), (KX + 14, BRK["VDD"])], C["3V3"], dot_start=True)
wire([(RN, BRK["GND"]), (KX + 14, BRK["GND"])], C["GND"], dot_start=True)
wire([(RP, SHT["VIN"]), (HX + 14, SHT["VIN"])], C["3V3"], dot_start=True)
wire([(RN, SHT["GND"]), (HX + 14, SHT["GND"])], C["GND"], dot_start=True)

# I2C: SDA IO21 (오른쪽 6번), SCL IO22 (오른쪽 3번). 레일 위를 지나감
SCLL, SDAL = 1115, 1135
wire([(J3X, py(3)), (SCLL, py(3)), (SCLL, SCD["SCL"]), (SX + 14, SCD["SCL"])], C["SCL"])
wire([(SCLL, py(3)), (SCLL, BRK["SCL"]), (KX + 14, BRK["SCL"])], C["SCL"], dot_start=True)
wire([(J3X, py(6)), (SDAL, py(6)), (SDAL, SCD["SDA"]), (SX + 14, SCD["SDA"])], C["SDA"])
wire([(SDAL, py(6)), (SDAL, BRK["SDA"]), (KX + 14, BRK["SDA"])], C["SDA"], dot_start=True)
wire([(SCLL, SHT["SCL"]), (HX + 14, SHT["SCL"])], C["SCL"], dot_start=True)
wire([(SDAL, SHT["SDA"]), (HX + 14, SHT["SDA"])], C["SDA"], dot_start=True)

# ---------------------------------------------------------------- ZE07-CO (5V 전원, TXD만)
ZX, ZY = 70, 770
rect(ZX, ZY, 250, 190, "#455a64", "#263238", 1.5, 6, 'filter="url(#sh)"')
e(f'<circle cx="{ZX + 80}" cy="{ZY + 80}" r="48" fill="url(#can)" stroke="#777" stroke-width="1.5"/>')
e(f'<circle cx="{ZX + 80}" cy="{ZY + 80}" r="16" fill="#90a4ae" stroke="#607d8b"/>')
text(ZX + 80, ZY + 156, "ZE07-CO", 15, "#fff", 700, "middle")
text(ZX + 80, ZY + 174, "UART 9600 · 5V", 11, "#cfd8dc", 400, "middle")
ZE = {"Vin": ZY + 30, "GND": ZY + 60, "TXD": ZY + 90, "RXD": ZY + 120}
ZPX = ZX + 236
for k, y in ZE.items():
    pin(ZPX, y, k != "RXD")
    text(ZPX - 12, y + 4, k, 11, "#fff" if k != "RXD" else "#90a4ae", 700, "end")
text(ZPX + 14, ZE["RXD"] + 4, "✕ 연결 안 함", 11, "#c62828", 700)
# Vin → 5V (왼쪽 19번), GND → TFT GND 차선(595)에 합침, TXD → IO16 (오른쪽 12번, 보드 아래로)
wire([(ZPX, ZE["Vin"]), (410, ZE["Vin"]), (410, py(19)), (LP, py(19))], C["5V"])
wire([(ZPX, ZE["GND"]), (595, ZE["GND"]), (595, py(14))], C["GND"], dot_end=True)
wire([(ZPX, ZE["TXD"]), (395, ZE["TXD"]), (395, 965), (950, 965), (950, py(12)), (RP3, py(12))], C["UART"])

# ---------------------------------------------------------------- 범례
LX, LY = 1170, 900
rect(LX - 14, LY - 26, 420, 278, "#fafafa", "#ddd", 1, 8)
text(LX, LY - 6, "선 색", 14, weight=700)
legend = [("3V3", "3.3V (왼쪽 1번 3V3)"), ("GND", "GND"), ("SDA", "I2C SDA · IO21"), ("SCL", "I2C SCL · IO22"),
          ("SCK", "SPI SCK · IO18 (TFT+터치)"), ("MOSI", "SPI MOSI · IO23 (TFT+터치)"),
          ("MISO", "SPI MISO · IO19 (TFT+터치)"), ("CS", "TFT CS · IO27"), ("DC", "TFT DC · IO26"),
          ("RST", "TFT RESET · IO25"), ("LED", "백라이트 · IO32 (PWM)"), ("TCS", "터치 T_CS · IO33"),
          ("TIRQ", "터치 T_IRQ · IO4"), ("5V", "5V (왼쪽 19번, ZE07 전원)"), ("UART", "ZE07 TXD → IO16")]
for i, (k, lab) in enumerate(legend):
    col, row = i // 8, i % 8
    x, y = LX + col * 205, LY + 18 + row * 28
    e(f'<line x1="{x}" y1="{y}" x2="{x + 34}" y2="{y}" class="w" stroke="{C[k]}"/>')
    text(x + 44, y + 4, lab, 12)
text(LX, LY + 244, "● 점 = 같은 핀에 두 선 (브레드보드 같은 줄에 꽂기)", 11, "#555")

# ---------------------------------------------------------------- 연결표
TX, TYT = 40, 1270
rect(TX - 10, TYT - 30, 760, 505, "#fafafa", "#ddd", 1, 8)
text(TX, TYT - 8, "연결표", 15, weight=700)
rows = [
    ("TFT VCC / GND", "3V3 / GND (왼쪽 1 / 14)", "662K 레귤레이터 있고 J1 열림이면 5V도 됨"),
    ("TFT CS / RESET / DC", "IO27 / IO25 / IO26", ""),
    ("TFT SDI(MOSI) / SCK", "IO23 / IO18", "T_DIN·T_CLK도 같은 핀"),
    ("TFT SDO(MISO)", "IO19", "T_DO도 같은 핀. 없으면 컨트롤러 자동 판별 불가"),
    ("TFT LED", "IO32", "화면이 안 켜지면 LED를 3V3에 바로 꽂아 확인"),
    ("T_CS / T_IRQ", "IO33 / IO4", ""),
    ("SCD41 VDD / GND", "+ 레일 / − 레일", "3.3V. 모듈 표기가 VIN이어도 같음"),
    ("SCD41 SDA / SCL", "IO21 / IO22", ""),
    ("SEN6x 브레이크아웃 VDD / GND", "+ 레일 / − 레일", "3.3V (5V면 I2C가 5V로 끌려 올라감)"),
    ("SEN6x 브레이크아웃 SDA / SCL", "IO21 / IO22", ""),
    ("SHT45 VIN / GND", "+ 레일 / − 레일", "3.3V. 3Vo 핀은 출력이라 비움"),
    ("SHT45 SDA / SCL", "IO21 / IO22", ""),
    ("ZE07 Vin / GND", "5V (왼쪽 19) / GND", "5V 필요 (3.3V로는 안 됨). 극성 주의"),
    ("ZE07 TXD", "IO16 (오른쪽 12)", "UART1 RX, 3V TTL이라 그대로"),
    ("ZE07 RXD", "연결 안 함", "DEC-HW-09 (입력 최대 3.0V)"),
    ("+ 레일 / − 레일", "3V3 (왼쪽 1) / GND (오른쪽 1)", ""),
]
e(f'<line x1="{TX}" y1="{TYT + 4}" x2="{TX + 740}" y2="{TYT + 4}" stroke="#ccc"/>')
for i, (a, b, c) in enumerate(rows):
    y = TYT + 26 + i * 27
    text(TX, y, a, 12, "#222", 700)
    text(TX + 230, y, b, 12, "#0d47a1", 700)
    text(TX + 450, y, c, 11, "#555")

# ---------------------------------------------------------------- 주의
NX, NY = 830, 1270
rect(NX - 10, NY - 30, 750, 505, "#fff8e1", "#ffb300", 1.5, 8, 'stroke-dasharray="8 5"')
text(NX, NY - 8, "확인할 것", 15, weight=700)
notes = [
    "1. 보드 핀 순서는 흔한 38핀 NodeMCU-32S 기준. 꽂기 전에 보드 인쇄(IO 번호)로 확인",
    "2. 전원은 USB-C 하나: 3.3V는 보드 레귤레이터(보통 AMS1117, 800mA)에서 TFT·센서 모두.",
    "   Wi-Fi까지 켜면 3.3V 최대 약 700mA → 5V 2A 충전기나 USB 3.0 포트 권장",
    "3. 5V 핀은 ZE07 전원 출력으로만 (다른 전원을 5V 핀에 넣지 않음)",
    "4. 쓰지 않는 핀: IO6~11(플래시), IO0·2·5·12·15(부팅 모드). IO34·35는 전압 분압(달았을 때만)",
    "5. I2C 풀업: 센서 보드마다 있음 → 외부 저항 없이 시작. 화면 I2C 탭이 X면 4.7kΩ를 3.3V로",
    "6. 배선은 USB를 뽑은 상태에서. 다 꽂고 나서 USB 연결",
    "7. OTA 켬 (4MB, app 1.75MB × 2 + LittleFS 384KB, DEC-NET-07), 화면 버퍼는 8비트 색 (PSRAM 없음)",
    "8. ZE07: 화면 점검 펌웨어는 읽지 않음 → 본 펌웨어에서 예열 3분 뒤 CO 값 확인",
    "",
    "순서 (화면 칩에 맞는 환경으로, DEC-HW-26)",
    " · pio run -e esp32_i2cscan -t upload → 시리얼에서 0x44·0x62·0x6B 확인",
    " · 화면·터치·색: ST7789 -e esp32_st7789_tfttest / ILI9341 -e esp32_tfttest",
    " · 본 펌웨어: ST7789 -e esp32_st7789 (I2C 50kHz) / ILI9341 -e esp32 (100kHz)",
    " · 터치 보정값은 NVS라 tfttest → 본 펌웨어로 바꿔도 남음",
]
for i, s in enumerate(notes):
    bold = s.startswith("순서")
    text(NX, NY + 20 + i * 25, s, 13 if bold else 12, "#222" if not s.startswith(" ") else "#444",
         700 if bold else 400)

e("</svg>")

path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "wiring-nodemcu32s.svg")
with open(path, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(out))
print("wrote", path)
