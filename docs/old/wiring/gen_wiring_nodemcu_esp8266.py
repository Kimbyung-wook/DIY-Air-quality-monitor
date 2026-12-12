# -*- coding: utf-8 -*-
"""이전 버전 — 현재 기준 아님 (기준: docs/wiring-fritzing.svg = NodeMCU-32S 본 구성, design.md DES-PWR-01~03·DES-HW-03).
NodeMCU v3 (ESP8266, Lolin) 임시 시험 배선도: USB 전원만, 2.4" 터치 TFT + SCD41 + SEN68 + ZE07-CO.

실행: python docs/old/wiring/gen_wiring_nodemcu_esp8266.py  →  docs/old/wiring/wiring-nodemcu-esp8266.svg
기록용 (2026-12 초 시험). 본 보드 NodeMCU-32S (DEC-HW-14, 핀 design.md DES-HW-03)와 핀이 다르다.
"""
import os

W, H = 1600, 1680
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
    for on, (x, y) in ((dot_end, pts[-1]), (dot_start, pts[0])):
        if on:
            e(f'<circle cx="{x}" cy="{y}" r="6" fill="{color}" stroke="#222" stroke-width="1.2"/>')


C = {
    "3V3": "#e53935", "5V": "#ff9800", "GND": "#263238", "SDA": "#1e88e5", "SCL": "#f9c80e",
    "SCK": "#8e24aa", "MOSI": "#43a047", "MISO": "#00acc1", "CS": "#6d4c41", "DC": "#9e9e9e",
    "TCS": "#ff5722", "CO": "#ec407a",
}

# ---------------------------------------------------------------- 머리말
e(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">')
e('<defs>'
  '<pattern id="holes" width="16" height="16" patternUnits="userSpaceOnUse"><rect x="6" y="6" width="5" height="5" rx="1" fill="#c4c4c4"/></pattern>'
  '<filter id="sh" x="-10%" y="-10%" width="120%" height="120%"><feDropShadow dx="1.5" dy="2" stdDeviation="1.3" flood-opacity=".35"/></filter>'
  '<linearGradient id="scr" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#2b3a42"/><stop offset="1" stop-color="#05080a"/></linearGradient>'
  '<linearGradient id="can" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#eceff1"/><stop offset="1" stop-color="#a7adb2"/></linearGradient>'
  '<linearGradient id="sen" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#5f6a72"/><stop offset="1" stop-color="#2f363b"/></linearGradient>'
  '<radialGradient id="ze" cx=".4" cy=".35"><stop offset="0" stop-color="#fafafa"/><stop offset="1" stop-color="#9e9e9e"/></radialGradient>'
  '</defs>')
e('<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}'
  '.w{fill:none;stroke-width:5;stroke-linecap:round;stroke-linejoin:round}</style>')
rect(0, 0, W, H, "#ffffff")
rect(0, 0, W, 36, "#c62828")
text(W / 2, 24, "이전 버전 — 현재 기준 아님 (기준: docs/wiring-fritzing.svg = NodeMCU-32S 본 구성, design.md DES-PWR-01~03·DES-HW-03)", 15, "#fff", 700, "middle")
e('<g transform="translate(0,40)">')
text(40, 30, "(옛, 기록용) 임시 시험 배선도 — NodeMCU v3 (ESP8266) + 2.4\" 터치 TFT + SCD41 + SEN68 + ZE07-CO, USB 전원만", 20, weight=700)
text(40, 52, "본 보드 NodeMCU-32S (DEC-HW-14)와 핀이 다름. 보드 핀 이름은 Lolin NodeMCU v3 인쇄 기준 (VU = USB 5V)", 13, "#555")

# ---------------------------------------------------------------- NodeMCU v3 (Lolin)
BX, BY, BW, BH = 640, 150, 170, 690
LX, RX = BX + 16, BX + BW - 16
P0, PITCH = 250, 34


def py(n):
    return P0 + (n - 1) * PITCH


LEFT = ["A0", "G", "VU", "S3", "S2", "S1", "SC", "S0", "SK", "G", "3V", "EN", "RST", "G", "VIN"]
RIGHT = ["D0", "D1", "D2", "D3", "D4", "3V", "G", "D5", "D6", "D7", "D8", "RX", "TX", "G", "3V"]
GPIO = {"D0": 16, "D1": 5, "D2": 4, "D3": 0, "D4": 2, "D5": 14, "D6": 12, "D7": 13, "D8": 15}
USED_L = {3, 11, 15}
USED_R = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 15}

rect(BX, BY, BW, BH, "#1d1d1f", "#000", 1.5, 8, 'filter="url(#sh)"')
rect(BX + 25, BY + 8, BW - 50, 72, "url(#can)", "#777", 1, 3)  # ESP-12E 실드
text(BX + BW / 2, BY + 38, "ESP-12E", 13, "#333", 700, "middle")
text(BX + BW / 2, BY + 56, "ESP8266", 11, "#333", 400, "middle")
for i in range(6):  # 안테나 패턴
    e(f'<line x1="{BX + 35 + i * 18}" y1="{BY + 84}" x2="{BX + 35 + i * 18}" y2="{BY + 90}" stroke="#c9a227" stroke-width="3"/>')
for i, n in enumerate(LEFT, 1):
    pin(LX, py(i), i in USED_L)
    text(LX + 12, py(i) + 4, n, 11, "#fff" if i in USED_L else "#8a8a8a", 700 if i in USED_L else 400)
for i, n in enumerate(RIGHT, 1):
    pin(RX, py(i), i in USED_R)
    lab = f"{n} ({GPIO[n]})" if n in GPIO else n
    text(RX - 12, py(i) + 4, lab, 11, "#fff" if i in USED_R else "#8a8a8a", 700 if i in USED_R else 400, "end")
rect(BX + 55, py(7) - 12, 60, 40, "#2b2b2b", "#555", 1, 2)
text(BX + 85, py(7) + 12, "CH340", 10, "#9e9e9e", 400, "middle")
text(BX + BW / 2, py(13) + 4, "NodeMCU v3", 11, "#9e9e9e", 700, "middle")
for bx, lab in ((BX + 22, "RST"), (BX + BW - 52, "FLASH")):
    rect(bx, BY + BH - 70, 30, 22, "#9e9e9e", "#555", 1, 3)
    e(f'<circle cx="{bx + 15}" cy="{BY + BH - 59}" r="6" fill="#333"/>')
    text(bx + 15, BY + BH - 36, lab, 9, "#9e9e9e", 400, "middle")
rect(BX + BW / 2 - 24, BY + BH - 26, 48, 22, "#b0b4b8", "#666", 1, 4)  # micro USB
text(BX + BW / 2, BY + BH + 22, "micro-USB (전원·업로드·로그)", 12, "#0277bd", 700, "middle")

# ---------------------------------------------------------------- TFT (오른쪽, 핀헤더를 왼쪽으로)
TX0, TY0, TW, TH = 1080, 200, 360, 560
TPX = TX0 + 18
rect(TX0, TY0, TW, TH, "#c62828", "#7f0000", 1.5, 8, 'filter="url(#sh)"')
rect(TX0 + 104, TY0 + 40, 230, TH - 80, "#e0e0e0", "#999", 1, 2)
rect(TX0 + 112, TY0 + 50, 214, TH - 100, "url(#scr)")
text(TX0 + 219, TY0 + TH / 2 - 10, "2.4\" SPI TFT", 16, "#cfd8dc", 700, "middle")
text(TX0 + 219, TY0 + TH / 2 + 12, "240×320 + 저항막 터치", 12, "#90a4ae", 400, "middle")
TFT = ["VCC", "GND", "CS", "RESET", "DC", "SDI(MOSI)", "SCK", "LED", "SDO(MISO)", "T_CLK", "T_CS", "T_DIN", "T_DO",
       "T_IRQ"]


def ty(i):
    return 267 + i * 34


for i, n in enumerate(TFT):
    pin(TPX, ty(i), n != "T_IRQ")
    text(TPX + 12, ty(i) + 4, n, 11, "#fff" if n != "T_IRQ" else "#ffcdd2", 700)
text(TPX + 70, ty(13) + 4, "← 미연결", 11, "#ffcdd2", 400)
text(TPX - 8, 232, "VCC = 5V (J1 열림)", 11, "#ffe0b2", 700)
text(TX0 + TW / 2, TY0 + TH + 22, "실물은 핀헤더가 짧은 변에 한 줄 (이름은 보드 인쇄 기준)", 11, "#555", 400, "middle")


def to_tft(i, n, lane, color):
    wire([(RX, py(n)), (lane, py(n)), (lane, ty(i)), (TPX, ty(i))], color)


def join_tft(i, n, lane, lane_main, color):
    wire([(TPX, ty(i)), (lane, ty(i)), (lane, py(n)), (lane_main, py(n))], color, dot_end=True)


to_tft(10, 1, 880, C["TCS"])      # T_CS ← D0
to_tft(4, 4, 895, C["DC"])        # DC ← D3
to_tft(3, 6, 925, C["3V3"])       # RESET ← 3V
to_tft(1, 7, 940, C["GND"])       # GND ← G
to_tft(6, 8, 955, C["SCK"])       # SCK ← D5
to_tft(8, 9, 970, C["MISO"])      # SDO ← D6
to_tft(5, 10, 985, C["MOSI"])     # SDI ← D7
to_tft(2, 11, 910, C["CS"])       # CS ← D8
to_tft(7, 15, 1000, C["3V3"])     # LED ← 3V (하단)
# VCC ← VU (USB 5V): ZE07 Vin 선에서 갈라져 보드 위로 돌아 TFT 1번 핀으로 (모듈 LDO가 3.3V로 낮춤)
wire([(630, py(3)), (630, 122), (1070, 122), (1070, ty(0)), (TPX, ty(0))], C["5V"], dot_start=True)
text(1062, 116, "5V → TFT VCC", 11, "#e65100", 700, "end")
join_tft(9, 8, 1030, 955, C["SCK"])    # T_CLK → D5
join_tft(11, 10, 1045, 985, C["MOSI"])  # T_DIN → D7
join_tft(12, 9, 1060, 970, C["MISO"])   # T_DO → D6

# ---------------------------------------------------------------- 왼쪽: 전원 레일, 센서, ZE07
PX = 456  # 왼쪽 모듈 핀 x
RP, RN = 495, 520  # + 레일, − 레일
rect(482, 230, 52, 560, "#f2f2f2", "#c8c8c8", 1.5, 6, 'filter="url(#sh)"')
e(f'<line x1="{RP - 8}" y1="240" x2="{RP - 8}" y2="780" stroke="#e53935" stroke-width="1.5"/>')
e(f'<line x1="{RN + 8}" y1="240" x2="{RN + 8}" y2="780" stroke="#1e88e5" stroke-width="1.5"/>')
rect(RP - 6, 240, 12, 540, "url(#holes)")
rect(RN - 6, 240, 12, 540, "url(#holes)")
text(RP, 812, "+", 15, "#e53935", 700, "middle")
text(RN, 812, "−", 15, "#1e88e5", 700, "middle")
text(508, 830, "전원 레일 (3.3V)", 11, "#666", 400, "middle")

# 레일 급전: 3V(왼쪽 11번), G(왼쪽 14번)
wire([(LX, py(11)), (RP, py(11))], C["3V3"], dot_end=True)
wire([(LX, py(14)), (RN, py(14))], C["GND"], dot_end=True)

# ZE07-CO (왼쪽 위)
ZX, ZY = 250, 100
rect(ZX, ZY, 220, 140, "#2e7d32", "#1b5e20", 1.5, 6, 'filter="url(#sh)"')
e(f'<circle cx="{ZX + 70}" cy="{ZY + 70}" r="44" fill="url(#ze)" stroke="#616161" stroke-width="2"/>')
e(f'<circle cx="{ZX + 70}" cy="{ZY + 70}" r="16" fill="#424242"/>')
text(ZX + 70, ZY + 128, "ZE07-CO", 13, "#fff", 700, "middle")
ZE = {"TXD": ZY + 40, "RXD": ZY + 65, "Vin": ZY + 90, "GND": ZY + 115}
for k, y in ZE.items():
    pin(PX, y, k != "RXD")
    text(PX - 12, y + 4, k + (" (5V)" if k == "Vin" else ""), 11, "#fff" if k != "RXD" else "#a5d6a7", 700, "end")
text(ZX - 8, ZE["RXD"] + 4, "RXD 미연결 →", 10, "#555", 400, "end")
# Vin ← VU(5V), GND → − 레일, TXD → D4 (위로 돌아감)
wire([(LX, py(3)), (610, py(3)), (610, ZE["Vin"]), (PX, ZE["Vin"])], C["5V"])
wire([(PX, ZE["GND"]), (RN, ZE["GND"]), (RN, 250)], C["GND"], dot_end=True)
wire([(PX, ZE["TXD"]), (470, ZE["TXD"]), (470, 70), (840, 70), (840, py(5)), (RX, py(5))], C["CO"])

# I2C: D1 SCL, D2 SDA → 보드 위로 돌아 왼쪽 레인
SDAL, SCLL = 555, 575
wire([(RX, py(3)), (865, py(3)), (865, 84), (SDAL, 84), (SDAL, 420)], C["SDA"])
wire([(RX, py(2)), (852, py(2)), (852, 96), (SCLL, 96), (SCLL, 600)], C["SCL"])

# SCD41
SX, SY = 300, 290
rect(SX, SY, 170, 160, "#1b5e20", "#0b3d0f", 1.5, 6, 'filter="url(#sh)"')
rect(SX + 20, SY + 40, 70, 70, "#cfd8dc", "#78909c", 1, 3)
rect(SX + 34, SY + 54, 42, 42, "#455a64", rx=3)
text(SX + 55, SY + 134, "SCD41", 14, "#fff", 700, "middle")
text(SX + 55, SY + 150, "0x62", 10, "#c8e6c9", 400, "middle")
SCD = {"VCC": SY + 30, "GND": SY + 60, "SDA": SY + 90, "SCL": SY + 120}
for k, y in SCD.items():
    pin(PX, y)
    text(PX - 12, y + 4, k, 11, "#fff", 700, "end")

# SEN6x 브레이크아웃 + SEN68
KX, KY = 320, 490
rect(KX, KY, 150, 190, "#283593", "#1a237e", 1.5, 6, 'filter="url(#sh)"')
text(KX + 70, KY + 150, "SEN6x", 14, "#fff", 700, "middle")
text(KX + 70, KY + 168, "브레이크아웃", 11, "#c5cae9", 400, "middle")
BRK = {"VDD": KY + 30, "GND": KY + 60, "SDA": KY + 90, "SCL": KY + 120}
for k, y in BRK.items():
    pin(PX, y)
    text(PX - 12, y + 4, k, 11, "#fff", 700, "end")
rect(KX, KY + 30, 22, 90, "#f5f5f5", "#999", 1, 2)
text(KX + 11, KY + 22, "GH", 10, "#c5cae9", 400, "middle")
SNX = 60
rect(SNX, KY + 10, 140, 220, "url(#sen)", "#222", 1.5, 8, 'filter="url(#sh)"')
for k in range(5):
    e(f'<line x1="{SNX + 18}" y1="{KY + 120 + k * 12}" x2="{SNX + 122}" y2="{KY + 120 + k * 12}" stroke="#20262a" stroke-width="5" stroke-linecap="round"/>')
text(SNX + 70, KY + 50, "SEN68", 18, "#fff", 700, "middle")
text(SNX + 70, KY + 70, "0x6B, 3.3V 전용", 11, "#cfd8dc", 400, "middle")
text(SNX + 70, KY + 90, "흡기·배기 막지 않기", 10, "#b0bec5", 400, "middle")
cols = ["#e53935", "#222", "#1e88e5", "#f9c80e", "#222", "#e53935"]
for j in range(6):
    y1, y2 = KY + 40 + j * 14, KY + 60 + j * 22
    e(f'<path d="M{KX},{y1} C{KX - 50},{y1} {SNX + 190},{y2} {SNX + 140},{y2}" fill="none" stroke="{cols[j]}" stroke-width="3"/>')
text(SNX, KY + 258, "JST-GH 6핀: 1 VDD · 2 GND · 3 SDA · 4 SCL · 5 GND · 6 VDD", 11, "#333")
text(SNX, KY + 276, "케이블 1번 핀이 양쪽에서 같은 위치인지 확인 (뒤집히면 전원 반대)", 11, "#c62828", 700)

# 레일 → 센서 전원, 레인 → I2C
for d, kv, kg in ((SCD, "VCC", "GND"), (BRK, "VDD", "GND")):
    wire([(RP, d[kv]), (PX, d[kv])], C["3V3"], dot_start=True)
    wire([(RN, d[kg]), (PX, d[kg])], C["GND"], dot_start=True)
wire([(SDAL, SCD["SDA"]), (PX, SCD["SDA"])], C["SDA"], dot_start=True)
wire([(SDAL, 420), (SDAL, BRK["SDA"]), (PX, BRK["SDA"])], C["SDA"])
wire([(SCLL, SCD["SCL"]), (PX, SCD["SCL"])], C["SCL"], dot_start=True)
wire([(SCLL, 600), (SCLL, BRK["SCL"]), (PX, BRK["SCL"])], C["SCL"])

# ---------------------------------------------------------------- 범례
GX, GY = 1080, 840
rect(GX - 14, GY - 26, 470, 210, "#fafafa", "#ddd", 1, 8)
text(GX, GY - 6, "선 색", 14, weight=700)
legend = [("3V3", "3.3V (보드 3V)"), ("5V", "5V (VU): TFT VCC, ZE07 Vin"), ("GND", "GND"), ("SDA", "I2C SDA · D2"),
          ("SCL", "I2C SCL · D1"), ("CO", "ZE07 TXD → D4 (수신만)"), ("SCK", "SPI SCK · D5 (TFT+터치)"),
          ("MOSI", "SPI MOSI · D7 (TFT+터치)"), ("MISO", "SPI MISO · D6 (TFT+터치)"), ("CS", "TFT CS · D8"),
          ("DC", "TFT DC · D3"), ("TCS", "터치 T_CS · D0")]
for i, (k, lab) in enumerate(legend):
    col, row = i // 6, i % 6
    x, y = GX + col * 230, GY + 18 + row * 26
    e(f'<line x1="{x}" y1="{y}" x2="{x + 34}" y2="{y}" class="w" stroke="{C[k]}"/>')
    text(x + 44, y + 4, lab, 12)
text(GX, GY + 176, "● 점 = 같은 핀에 두 선 (브레드보드 같은 줄)", 11, "#555")

# ---------------------------------------------------------------- 연결표
TX, TYT = 40, 1110
rect(TX - 10, TYT - 30, 760, 500, "#fafafa", "#ddd", 1, 8)
text(TX, TYT - 8, "연결표", 15, weight=700)
rows = [
    ("TFT VCC", "VU (USB 5V)", "모듈 LDO(662K)가 3.3V로 낮춤. J1 점퍼가 열려 있어야 함"),
    ("TFT RESET · LED", "3V", "RESET 3.3V 고정 (소프트웨어 리셋). LED = 백라이트 항상 켜짐"),
    ("TFT GND", "G", ""),
    ("TFT CS / DC", "D8 (GPIO15) / D3 (GPIO0)", "부팅 핀이지만 입력 쪽이라 문제 없음"),
    ("TFT SDI / SCK / SDO", "D7 / D5 / D6", "T_DIN / T_CLK / T_DO도 같은 핀"),
    ("터치 T_CS", "D0 (GPIO16)", "T_IRQ는 미연결 (폴링)"),
    ("SCD41 VCC / GND", "+ / − 레일", "3.3V"),
    ("SEN6x 브레이크아웃 VDD / GND", "+ / − 레일", "3.3V만 (5V 금지)"),
    ("SCD41·SEN6x SDA / SCL", "D2 (GPIO4) / D1 (GPIO5)", ""),
    ("ZE07-CO Vin / GND", "VU (USB 5V) / − 레일", "VIN 핀은 다이오드 뒤라 약 4.7V → VU 사용"),
    ("ZE07-CO TXD", "D4 (GPIO2)", "SoftwareSerial 9600 수신. RXD는 미연결"),
    ("+ / − 레일", "3V / G (왼쪽 줄)", ""),
]
e(f'<line x1="{TX}" y1="{TYT + 4}" x2="{TX + 740}" y2="{TYT + 4}" stroke="#ccc"/>')
for i, (a, b, c) in enumerate(rows):
    y = TYT + 26 + i * 27
    text(TX, y, a, 12, "#222", 700)
    text(TX + 215, y, b, 12, "#0d47a1", 700)
    text(TX + 400, y, c, 11, "#555")
y0 = TYT + 26 + len(rows) * 27 + 14
text(TX, y0, "측정 항목", 14, weight=700)
meas = [
    "SEN68: PM1 · PM2.5 · PM4 · PM10, VOC 지수, NOx 지수, 포름알데히드(HCHO), 온도, 습도",
    "SCD41: CO2 (실측 NDIR)      ZE07-CO: 일산화탄소(CO)",
    "없는 것: SHT45 정밀 온습도 (이 시험에서 미연결)",
]
for i, s in enumerate(meas):
    text(TX, y0 + 22 + i * 22, s, 12, "#333")

# ---------------------------------------------------------------- 주의
NX, NY = 830, 1110
rect(NX - 10, NY - 30, 750, 500, "#fff8e1", "#ffb300", 1.5, 8, 'stroke-dasharray="8 5"')
text(NX, NY - 8, "확인할 것", 15, weight=700)
notes = [
    "1. 보드 핀 이름 확인: Lolin v3는 왼쪽 위에 VU·G, Amica(v2)는 그 자리가 RSV",
    "   → RSV 보드는 VU가 없으니 ZE07 Vin을 VIN 핀에 (약 4.7V, 동작 여부 실측)",
    "2. TFT VCC를 5V(VU)에: 모듈 뒷면 662K(LDO)가 있고 J1 납땜 점퍼가 열려 있을 때만.",
    "   J1이 닫혀(납땜) 있으면 5V가 패널에 바로 들어가 고장 → 그때는 VCC를 3V에",
    "   신호(SCK·SDI·CS·DC·T_*)는 3.3V 그대로. RESET·LED도 3V (5V 금지)",
    "3. 3.3V(AMS1117) 부하: SEN68 75mA + SCD41 + ESP8266(Wi-Fi 끔) ≈ 평균 120mA,",
    "   피크 약 400mA (실측 필요). TFT를 5V로 옮겨 레귤레이터 발열이 줄어듦",
    "4. 레귤레이터 열이 온도 측정에 영향 → SEN68·SCD41은 보드에서 10cm 이상 떨어뜨리기",
    "5. 충분한 USB 충전기 사용 (5V 1A 이상). PC 포트는 500mA 제한일 수 있음",
    "6. D4(GPIO2)는 부팅 때 HIGH여야 함. ZE07이 마침 데이터를 보내는 순간 리셋하면",
    "   부팅이 안 될 수 있음 → RST 한 번 더 누르기 (드묾)",
    "7. 업로드할 때 FLASH 버튼이 필요 없는 보드가 대부분. 업로드 실패 시 ZE07 TXD선 빼고 재시도",
    "8. 펌웨어: pio run -e nodemcu -t upload → pio device monitor -e nodemcu",
    "9. 배선은 USB를 뺀 상태에서. 다 꽂고 나서 USB 연결",
    "10. 이 배선은 임시 시험용 (기록). 지금 본 보드 배선은 docs/wiring-nodemcu32s.svg",
]
for i, s in enumerate(notes):
    text(NX, NY + 20 + i * 27, s, 12, "#222" if not s.startswith(" ") else "#444")

e("</g>")
e("</svg>")
path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "wiring-nodemcu-esp8266.svg")
with open(path, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(out))
print("wrote", path)
