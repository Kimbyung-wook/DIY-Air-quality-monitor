# -*- coding: utf-8 -*-
"""이전 버전 — 현재 기준 아님 (기준: docs/wiring-fritzing.svg = NodeMCU-32S 본 구성, design.md DES-PWR-01~03·DES-HW-03).
(옛 ESP32-S3 기준, 기록용) bring-up 배선도 (USB 전원만, ESP32-S3 + 2.4" 터치 TFT + SCD41 + SHT45 + SEN68 + ZE07-CO) Fritzing 스타일 SVG 생성.

실행: python docs/old/wiring/gen_wiring_bringup_esp32s3.py  →  docs/old/wiring/wiring-bringup-esp32s3.svg
핀 배정은 docs/spec/design.md DES-HW-03. AMS1117 모듈 없이 센서도 보드 3V3에서 받는 임시 구성, 펌웨어는 firmware/src/bringup/tft_touch_test.cpp (env:tfttest).
"""
import os

W, H = 1600, 1785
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
rect(0, 0, W, 36, "#c62828")
text(W / 2, 24, "이전 버전 — 현재 기준 아님 (기준: docs/wiring-fritzing.svg = NodeMCU-32S 본 구성, design.md DES-PWR-01~03·DES-HW-03)", 15, "#fff", 700, "middle")
e('<g transform="translate(0,40)">')
text(40, 34, "(옛 ESP32-S3 기준, 기록용) bring-up 배선도 — USB 전원만: ESP32-S3 + 2.4\" 터치 TFT + SCD41 + SHT45 + SEN68 + ZE07-CO", 21, weight=700)
text(40, 58, "펌웨어: firmware/src/bringup/tft_touch_test.cpp (pio run -e tfttest -t upload). "
     "보드 USB 하나로 동작. AMS1117 모듈 없이 센서도 보드 3V3에서 받는 임시 구성. 본 보드는 NodeMCU-32S (DEC-HW-14) → wiring-nodemcu32s.svg", 13, "#c62828")

# ---------------------------------------------------------------- ESP32-S3-DevKitC-1
BX, BY, BW, BH = 650, 100, 180, 870
J1X, J3X = BX + 16, BX + BW - 16
P0, PITCH = 200, 31


def py(n):
    return P0 + (n - 1) * PITCH


J1 = ["3V3", "3V3", "RST", "4", "5", "6", "7", "15", "16", "17", "18", "8", "3", "46", "9", "10", "11", "12", "13",
      "14", "5V", "GND"]
J3 = ["GND", "TX", "RX", "1", "2", "42", "41", "40", "39", "38", "37", "36", "35", "0", "45", "48", "47", "21", "20",
      "19", "GND", "GND"]
USED1 = {1, 2, 9, 12, 15, 16, 17, 18, 19, 20, 21, 22}
USED3 = {1, 4, 5, 9, 18}

rect(BX, BY, BW, BH, "#1d1d1f", "#000", 1.5, 8, 'filter="url(#sh)"')
rect(BX + 30, BY + 8, BW - 60, 78, "url(#can)", "#777", 1, 3)
text(BX + BW / 2, BY + 40, "ESP32-S3", 13, "#333", 700, "middle")
text(BX + BW / 2, BY + 58, "WROOM-1 N8R8", 11, "#333", 400, "middle")
rect(BX + 40, BY + 88, BW - 80, 6, "#444")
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
text(BX + BW / 2, py(11) + 4, "DevKitC-1", 12, "#9e9e9e", 700, "middle")
text(BX + BW / 2, py(12) + 4, "J1        J3", 10, "#777", 400, "middle")
text(BX + BW / 2, py(8) + 4, "BOOT=IO0", 10, "#9e9e9e", 400, "middle")
# USB-C 두 개: 왼쪽 UART, 오른쪽 USB(네이티브)
for ux, lab, col in ((BX + 28, "UART", "#9e9e9e"), (BX + BW - 72, "USB", "#4fc3f7")):
    rect(ux, BY + BH - 34, 44, 26, "#b0b4b8", "#666", 1, 6)
    rect(ux + 8, BY + BH - 26, 28, 10, "#3a3a3a", rx=4)
    text(ux + 22, BY + BH + 18, lab, 12, col, 700, "middle")
text(BX - 12, BY + BH - 16, "USB-C는 오른쪽 USB 포트에 →", 12, "#0277bd", 700, "end")
text(BX - 12, BY + BH, "(전원·업로드·시리얼 로그)", 11, "#0277bd", 400, "end")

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

# TFT → J1 (왼쪽 핀은 차선 x를 따로 써서 수평-수직-수평)
LP = J1X  # 핀 x


def left(i, n, lane, color):
    wire([(TPX, ty(i)), (lane, ty(i)), (lane, py(n)), (LP, py(n))], color)


def join(i, n, lane, lane_main, color):  # 같은 GPIO로 가는 선을 주 선의 꺾이는 점에서 합침
    wire([(TPX, ty(i)), (lane, ty(i)), (lane, py(n)), (lane_main, py(n))], color, dot_end=True)


left(0, 2, 610, C["3V3"])      # VCC → 3V3
left(2, 16, 560, C["CS"])      # CS → IO10
left(3, 20, 545, C["RST"])     # RESET → IO14
left(4, 15, 575, C["DC"])      # DC → IO9
left(5, 17, 590, C["MOSI"])    # SDI → IO11
left(6, 18, 530, C["SCK"])     # SCK → IO12
left(7, 19, 515, C["LED"])     # LED → IO13
left(8, 12, 600, C["MISO"])    # SDO → IO8
join(9, 18, 470, 530, C["SCK"])    # T_CLK → IO12 (SCK와 공유)
join(11, 17, 485, 590, C["MOSI"])  # T_DIN → IO11 (SDI와 공유)
join(12, 12, 500, 600, C["MISO"])  # T_DO → IO8 (SDO와 공유)
left(1, 22, 455, C["GND"])     # GND → GND (J1-22)
# 터치 CS·IRQ는 J3(오른쪽)라서 보드 아래로 돌아감
wire([(TPX, ty(10)), (440, ty(10)), (440, 1050), (870, 1050), (870, py(18)), (J3X, py(18))], C["TCS"])
wire([(TPX, ty(13)), (425, ty(13)), (425, 1065), (885, 1065), (885, py(9)), (J3X, py(9))], C["TIRQ"])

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
wire([(J1X, py(1)), (632, py(1)), (632, 80), (RP, 80), (RP, 140)], C["3V3"], dot_end=True)
# GND (J3-1) → − 레일
wire([(J3X, py(1)), (960, py(1)), (960, 150), (RN, 150)], C["GND"], dot_end=True)

# ---------------------------------------------------------------- SCD41 모듈
SX, SY = 1170, 150
rect(SX, SY, 170, 170, "#1b5e20", "#0b3d0f", 1.5, 6, 'filter="url(#sh)"')
rect(SX + 70, SY + 40, 80, 80, "#cfd8dc", "#78909c", 1, 3)
rect(SX + 88, SY + 58, 44, 44, "#455a64", rx=3)
text(SX + 110, SY + 140, "SCD41", 15, "#fff", 700, "middle")
text(SX + 110, SY + 158, "0x62", 11, "#c8e6c9", 400, "middle")
SCD = {"VCC": SY + 30, "GND": SY + 60, "SCL": SY + 90, "SDA": SY + 120}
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
wire([(RP, SCD["VCC"]), (SX + 14, SCD["VCC"])], C["3V3"], dot_start=True)
wire([(RN, SCD["GND"]), (SX + 14, SCD["GND"])], C["GND"], dot_start=True)
wire([(RP, BRK["VDD"]), (KX + 14, BRK["VDD"])], C["3V3"], dot_start=True)
wire([(RN, BRK["GND"]), (KX + 14, BRK["GND"])], C["GND"], dot_start=True)
wire([(RP, SHT["VIN"]), (HX + 14, SHT["VIN"])], C["3V3"], dot_start=True)
wire([(RN, SHT["GND"]), (HX + 14, SHT["GND"])], C["GND"], dot_start=True)

# I2C: SDA J3-4, SCL J3-5 (레일 위를 지나감)
SCLL, SDAL = 1115, 1135
wire([(J3X, py(5)), (SCLL, py(5)), (SCLL, SCD["SCL"]), (SX + 14, SCD["SCL"])], C["SCL"])
wire([(SCLL, py(5)), (SCLL, BRK["SCL"]), (KX + 14, BRK["SCL"])], C["SCL"], dot_start=True)
wire([(J3X, py(4)), (SDAL, py(4)), (SDAL, SCD["SDA"]), (SX + 14, SCD["SDA"])], C["SDA"])
wire([(SDAL, py(4)), (SDAL, BRK["SDA"]), (KX + 14, BRK["SDA"])], C["SDA"], dot_start=True)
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
# Vin → 5V (J1-21), GND → J1-22 (TFT GND 선과 합침), TXD → IO16 (J1-9)
wire([(ZPX, ZE["Vin"]), (410, ZE["Vin"]), (410, py(21)), (LP, py(21))], C["5V"])
wire([(ZPX, ZE["GND"]), (395, ZE["GND"]), (395, py(22)), (455, py(22))], C["GND"], dot_end=True)
wire([(ZPX, ZE["TXD"]), (622, ZE["TXD"]), (622, py(9)), (LP, py(9))], C["UART"])

# ---------------------------------------------------------------- 범례
LX, LY = 1170, 900
rect(LX - 14, LY - 26, 420, 278, "#fafafa", "#ddd", 1, 8)
text(LX, LY - 6, "선 색", 14, weight=700)
legend = [("3V3", "3.3V (J1-1, J1-2)"), ("GND", "GND"), ("SDA", "I2C SDA · IO1"), ("SCL", "I2C SCL · IO2"),
          ("SCK", "SPI SCK · IO12 (TFT+터치)"), ("MOSI", "SPI MOSI · IO11 (TFT+터치)"),
          ("MISO", "SPI MISO · IO8 (TFT+터치)"), ("CS", "TFT CS · IO10"), ("DC", "TFT DC · IO9"),
          ("RST", "TFT RESET · IO14"), ("LED", "백라이트 · IO13 (PWM)"), ("TCS", "터치 T_CS · IO21"),
          ("TIRQ", "터치 T_IRQ · IO39"), ("5V", "5V (J1-21, ZE07 전원)"), ("UART", "ZE07 TXD → IO16")]
for i, (k, lab) in enumerate(legend):
    col, row = i // 8, i % 8
    x, y = LX + col * 205, LY + 18 + row * 28
    e(f'<line x1="{x}" y1="{y}" x2="{x + 34}" y2="{y}" class="w" stroke="{C[k]}"/>')
    text(x + 44, y + 4, lab, 12)
text(LX, LY + 244, "● 점 = 같은 핀에 두 선 (브레드보드 같은 줄에 꽂기)", 11, "#555")

# ---------------------------------------------------------------- 연결표
TX, TYT = 40, 1220
rect(TX - 10, TYT - 30, 760, 505, "#fafafa", "#ddd", 1, 8)
text(TX, TYT - 8, "연결표", 15, weight=700)
rows = [
    ("TFT VCC", "3V3 (J1-2)", "모듈에 3.3V 레귤레이터가 있으면 5V도 되지만 3.3V로 시작"),
    ("TFT GND", "GND (J1-22)", ""),
    ("TFT CS / RESET / DC", "IO10 / IO14 / IO9", ""),
    ("TFT SDI(MOSI) / SCK", "IO11 / IO12", "T_DIN·T_CLK도 같은 핀"),
    ("TFT SDO(MISO)", "IO8", "T_DO도 같은 핀. 없으면 컨트롤러 자동 판별 불가"),
    ("TFT LED", "IO13", "화면이 안 켜지면 LED를 3V3에 바로 꽂아 확인"),
    ("T_CS / T_IRQ", "IO21 / IO39", "J3(오른쪽) 핀"),
    ("SCD41 VCC / GND", "+ 레일 / − 레일", "3.3V. 모듈 표기가 VIN이어도 같음"),
    ("SCD41 SDA / SCL", "IO1 / IO2", ""),
    ("SEN6x 브레이크아웃 VDD / GND", "+ 레일 / − 레일", "3.3V만 (5V 금지)"),
    ("SEN6x 브레이크아웃 SDA / SCL", "IO1 / IO2", ""),
    ("SHT45 VIN / GND", "+ 레일 / − 레일", "3.3V. 3Vo 핀은 출력이라 비움"),
    ("SHT45 SDA / SCL", "IO1 / IO2", ""),
    ("ZE07 Vin / GND", "5V (J1-21) / GND (J1-22)", "5V 필요 (3.3V로는 안 됨). 극성 주의"),
    ("ZE07 TXD", "IO16 (J1-9)", "UART1 RX, 3V TTL이라 그대로"),
    ("ZE07 RXD", "연결 안 함", "DEC-HW-09 (입력 최대 3.0V)"),
    ("+ 레일 / − 레일", "3V3 (J1-1) / GND (J3-1)", ""),
]
e(f'<line x1="{TX}" y1="{TYT + 4}" x2="{TX + 740}" y2="{TYT + 4}" stroke="#ccc"/>')
for i, (a, b, c) in enumerate(rows):
    y = TYT + 26 + i * 27
    text(TX, y, a, 12, "#222", 700)
    text(TX + 230, y, b, 12, "#0d47a1", 700)
    text(TX + 420, y, c, 11, "#555")

# ---------------------------------------------------------------- 주의
NX, NY = 830, 1220
rect(NX - 10, NY - 30, 750, 505, "#fff8e1", "#ffb300", 1.5, 8, 'stroke-dasharray="8 5"')
text(NX, NY - 8, "확인할 것", 15, weight=700)
notes = [
    "1. USB-C는 오른쪽 'USB' 포트(네이티브 USB)에 꽂기: 시리얼 로그가 이 포트로 나옴",
    "   (왼쪽 UART 포트로는 업로드는 되지만 로그가 안 보임)",
    "2. 전원은 보드 USB 하나: 3.3V는 보드 LDO(800mA)에서 TFT와 센서 3개 모두.",
    "   본 펌웨어로 Wi-Fi까지 켜면 3.3V 최대 약 700mA → 5V 2A 충전기나 USB 3.0 포트 권장",
    "3. 5V 핀은 ZE07 전원 출력으로만 사용 (다른 전원을 5V 핀에 넣지 않음)",
    "4. SEN68: VDD 2개(1·6번)와 GND 2개(2·5번)가 브레이크아웃에서 모두 연결되는지 확인",
    "5. I2C 풀업: SCD41 모듈과 SEN6x 브레이크아웃에 보통 풀업이 있음 → 외부 저항 없이 시작.",
    "   화면 I2C 탭의 '풀업 SDA O SCL O'가 X면 4.7kΩ를 3.3V로 추가",
    "6. TFT 핀 이름은 모듈 인쇄 기준. 터치 핀(T_*)이 별도 5핀 헤더에 있는 모듈도 있음",
    "7. 배선은 USB를 뽑은 상태에서. 다 꽂고 나서 USB 연결",
    "8. ZE07: env:tfttest는 읽지 않음 → 본 펌웨어(env:esp32s3)에서 예열 3분 뒤 CO 값 확인",
    "9. AMS1117 모듈이 오면 센서 3개 VDD만 AMS1117 OUT으로 옮김 (DEC-PWR-06)",
    "",
    "화면 사용법 (env:tfttest)",
    " · 아래 탭: I2C / 터치 / 패널. 터치가 안 되면 BOOT 버튼 짧게 = 다음 화면",
    " · 터치가 엉뚱한 곳에 찍히면 [터치 보정] 또는 BOOT 2초 → 네 귀퉁이 누르기 (NVS 저장)",
    " · 패널 탭: 막대 색이 이름과 다르면 -DAQ_TFT_BGR=1, 배경이 흰색이면 -DAQ_TFT_INVERT_FLIP=1",
    " · 시리얼: 1/2/3 화면, r 다시 스캔, c 터치 보정, x 보정값 지움",
]
for i, s in enumerate(notes):
    bold = s in ("화면 사용법 (env:tfttest)",)
    text(NX, NY + 20 + i * 25, s, 13 if bold else 12, "#222" if not s.startswith(" ") else "#444",
         700 if bold else 400)

e("</g>")
e("</svg>")

path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "wiring-bringup-esp32s3.svg")
with open(path, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(out))
print("wrote", path)
