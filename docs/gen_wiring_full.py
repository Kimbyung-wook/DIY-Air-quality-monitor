# -*- coding: utf-8 -*-
"""전체 배선도 (본 구성): NodeMCU-32S + 2.4" 터치 TFT + SEN68 + SCD41 + SHT45 + ZE07-CO, USB 5V 유선. Fritzing 스타일 SVG.

실행: python docs/gen_wiring_full.py  →  docs/wiring-fritzing.svg
기준: docs/spec/design.md DES-PWR-01~03 (전원 트리·레일 분리·전압 측정), DES-HW-03 (핀, firmware/include/pins_nodemcu32s.h),
DEC-PWR-05~08 (1000µF ×2·AMS1117 모듈·TFT VCC 5V·보드 USB-C 급전), DEC-HW-09 (ZE07 RXD 미연결).
논리 연결 그림. 판 위 실제 배치·레인 칸은 docs/draft/v3/fold-panel-wiring.svg (case-fold), 선 길이·색은 docs/wiring-harness.md.
핀을 바꾸면 design.md DES-HW-03·pins_nodemcu32s.h·이 스크립트를 같이 고친다.
2026-12-12 새로 그림. 옛 ESP32-S3 그림은 docs/old/wiring/wiring-fritzing-esp32s3.svg.
"""
import os

W, H = 1780, 1960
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


def wire(pts, color, dot_end=False, dot_start=False, dash=False):
    d = "M" + " L".join(f"{x},{y}" for x, y in pts)
    da = ' stroke-dasharray="10 7"' if dash else ""
    e(f'<path d="{d}" class="w" stroke="#00000055" stroke-width="7.5" transform="translate(1,1.5)"{da}/>')
    e(f'<path d="{d}" class="w" stroke="{color}"{da}/>')
    if dot_end:
        x, y = pts[-1]
        e(f'<circle cx="{x}" cy="{y}" r="6" fill="{color}" stroke="#222" stroke-width="1.2"/>')
    if dot_start:
        x, y = pts[0]
        e(f'<circle cx="{x}" cy="{y}" r="6" fill="{color}" stroke="#222" stroke-width="1.2"/>')


C = {
    "5V": "#b71c1c", "3V3": "#e53935", "3V3S": "#ff6d00", "GND": "#263238",
    "SDA": "#1e88e5", "SCL": "#f9c80e",
    "SCK": "#8e24aa", "MOSI": "#43a047", "MISO": "#00acc1", "CS": "#00897b", "DC": "#8d6e63",
    "RST": "#9e9e9e", "LED": "#ec407a", "TCS": "#ad1457", "TIRQ": "#9ccc65",
    "UART": "#3949ab", "ADC": "#78909c",
}

# ---------------------------------------------------------------- 머리말
e(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">')
e('<defs>'
  '<filter id="sh" x="-10%" y="-10%" width="120%" height="120%"><feDropShadow dx="1.5" dy="2" stdDeviation="1.3" flood-opacity=".35"/></filter>'
  '<linearGradient id="scr" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#2b3a42"/><stop offset="1" stop-color="#05080a"/></linearGradient>'
  '<linearGradient id="can" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#eceff1"/><stop offset="1" stop-color="#a7adb2"/></linearGradient>'
  '<linearGradient id="sen" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#5f6a72"/><stop offset="1" stop-color="#2f363b"/></linearGradient>'
  '</defs>')
e('<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}'
  '.w{fill:none;stroke-width:5;stroke-linecap:round;stroke-linejoin:round}</style>')
rect(0, 0, W, H, "#ffffff")
text(40, 34, "전체 배선도 (본 구성) — USB 5V 유선: NodeMCU-32S + 2.4\" 터치 TFT + SEN68 + SCD41 + SHT45 + ZE07-CO", 21, weight=700)
text(40, 58, "기준: design.md DES-PWR-01~03 · DES-HW-03 (pins_nodemcu32s.h) · DEC-PWR-05~08 · DEC-HW-09. 논리 연결 그림 — 판 위 배치는 draft/v3/fold-panel-wiring.svg. "
     "생성: python docs/gen_wiring_full.py", 13, "#555")

# ---------------------------------------------------------------- NodeMCU-32S (38핀, 위 = 안테나, 아래 = USB-C)
BX, BY, BW, BH = 680, 100, 180, 760
J1X, J3X = BX + 16, BX + BW - 16
P0, PITCH = 200, 31


def py(n):
    return P0 + (n - 1) * PITCH


J1 = ["3V3", "EN", "36", "39", "34", "35", "32", "33", "25", "26", "27", "14", "12", "GND", "13", "SD2", "SD3", "CMD",
      "5V"]
J3 = ["GND", "23", "22", "TX", "RX", "21", "GND", "19", "18", "5", "17", "16", "4", "0", "2", "15", "SD1", "SD0", "CLK"]
USED1 = {5, 6, 7, 8, 9, 10, 11, 19}
USED3 = {1, 2, 3, 6, 7, 8, 9, 12, 13}   # 7 = TFT GND (2026-12-23)

rect(BX, BY, BW, BH, "#1d1d1f", "#000", 1.5, 8, 'filter="url(#sh)"')
rect(BX + 30, BY + 8, BW - 60, 78, "url(#can)", "#777", 1, 3)
text(BX + BW / 2, BY + 36, "ESP-32S", 13, "#333", 700, "middle")
text(BX + BW / 2, BY + 54, "4MB · PSRAM 없음", 11, "#333", 400, "middle")
text(BX + BW / 2, BY + 72, "NodeMCU-32S", 11, "#333", 700, "middle")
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
text(BX + BW / 2, py(15) + 4, "금지 6~11·0·2·5·12·15", 10, "#ef9a9a", 400, "middle")
text(BX + BW / 2, py(16) + 4, "34~39 입력 전용", 10, "#9e9e9e", 400, "middle")
rect(BX + BW / 2 - 22, BY + BH - 34, 44, 26, "#b0b4b8", "#666", 1, 6)
rect(BX + BW / 2 - 14, BY + BH - 26, 28, 10, "#3a3a3a", rx=4)
text(BX + BW / 2, BY + BH + 18, "↑ USB-C에 5V 2A 어댑터 (DEC-PWR-08)", 12, "#0277bd", 700, "middle")
text(BX + BW / 2, BY + BH + 34, "전원·업로드·로그 모두 이 포트", 11, "#0277bd", 400, "middle")

# ---------------------------------------------------------------- 2.4" TFT 모듈
TX0, TY0, TW, TH = 60, 170, 360, 520
rect(TX0, TY0, TW, TH, "#c62828", "#7f0000", 1.5, 8, 'filter="url(#sh)"')
rect(TX0 + 24, TY0 + 40, 230, TH - 80, "#e0e0e0", "#999", 1, 2)
rect(TX0 + 32, TY0 + 50, 214, TH - 100, "url(#scr)")
text(TX0 + 139, TY0 + TH / 2 - 10, "2.4\" SPI TFT", 16, "#cfd8dc", 700, "middle")
text(TX0 + 139, TY0 + TH / 2 + 12, "240×320 + XPT2046 터치", 12, "#90a4ae", 400, "middle")
text(TX0 + 139, TY0 + TH / 2 + 32, "ILI9341 / ST7789 자동 판별", 11, "#90a4ae", 400, "middle")
text(TX0 + 139, TY0 + TH / 2 + 50, "케이스에는 180° 돌려 장착", 11, "#90a4ae", 400, "middle")
text(TX0 + 139, TY0 + TH / 2 + 68, "VCC 5V: 모듈 레귤레이터, J1 열림", 11, "#90a4ae", 400, "middle")
TPX = TX0 + TW - 18
TFT_PINS = ["VCC", "GND", "CS", "RESET", "DC", "SDI(MOSI)", "SCK", "LED", "SDO(MISO)", "T_CLK", "T_CS", "T_DIN",
            "T_DO", "T_IRQ"]
T0, TP = 230, 31


def ty(i):
    return T0 + i * TP


for i, name in enumerate(TFT_PINS):
    pin(TPX, ty(i))
    text(TPX - 12, ty(i) + 4, name, 11, "#fff", 700, "end")
text(TX0 + TW / 2, TY0 + TH + 22, "케이스에서는 TFT 쪽 듀폰 점퍼 14가닥 (DEC-HW-23, docs/wiring-harness.md)", 11, "#555", 400, "middle")

# 레인 위치 (오른쪽)
R5, R3, RG = 1030, 1060, 1090


def left(i, n, lane, color):
    """TFT 핀 → 보드 왼쪽 (J1) 핀."""
    wire([(TPX, ty(i)), (lane, ty(i)), (lane, py(n)), (J1X, py(n))], color)


def under(i, lane, yr, xr, n, color):
    """TFT 핀 → 보드 아래로 돌아 오른쪽 (J3) 핀."""
    wire([(TPX, ty(i)), (lane, ty(i)), (lane, yr), (xr, yr), (xr, py(n)), (J3X, py(n))], color)


def tee(i, lane, color):
    """터치 핀을 같은 SPI 선에 합침."""
    wire([(TPX, ty(i)), (lane, ty(i))], color, dot_end=True)


left(7, 7, 470, C["LED"])      # LED → IO32
left(10, 8, 485, C["TCS"])     # T_CS → IO33
left(3, 9, 500, C["RST"])      # RESET → IO25
left(4, 10, 515, C["DC"])      # DC → IO26
left(2, 11, 530, C["CS"])      # CS → IO27
under(5, 545, 935, 890, 2, C["MOSI"])   # SDI → IO23
under(6, 560, 950, 902, 9, C["SCK"])    # SCK → IO18
under(8, 575, 965, 914, 8, C["MISO"])   # SDO → IO19
under(13, 590, 980, 926, 13, C["TIRQ"]) # T_IRQ → IO4
tee(11, 545, C["MOSI"])   # T_DIN
tee(9, 560, C["SCK"])     # T_CLK
tee(12, 575, C["MISO"])   # T_DO
# TFT 전원 = 보드 핀 직접 (DEC-PWR-07 5V): VCC → 보드 5V 핀 (왼쪽 19, 레인 가는 선과 같은 패드), GND → 보드 J3 7번 GND
# 2026-12-23 사용자 "NodeMCU 의 핀에서 TFT 전원은 직접 받을거야" · "5V 핀" (~~레인 칸 4 5V·GND~~)
wire([(TPX, ty(0)), (605, ty(0)), (605, py(19)), (660, py(19))], C["5V"], dot_end=True)
under(1, 620, 995, 938, 7, C["GND"])    # GND → J3 7번 GND

# ---------------------------------------------------------------- 레인: 5V · 센서 3.3V · GND (+ I2C 단)
RY0, RY1 = 110, 1350
rect(R5 - 22, RY0 - 10, RG - R5 + 44, RY1 - RY0 + 20, "#f2f2f2", "#c8c8c8", 1.5, 6, 'filter="url(#sh)"')
for x, col in ((R5, C["5V"]), (R3, C["3V3S"]), (RG, C["GND"])):
    e(f'<line x1="{x}" y1="{RY0}" x2="{x}" y2="{RY1}" stroke="{col}" stroke-width="4"/>')
text(R5, RY0 - 18, "5V", 12, C["5V"], 700, "middle")
text(R3, RY0 - 32, "3.3V", 12, C["3V3S"], 700, "middle")
text(R3, RY0 - 18, "센서", 11, C["3V3S"], 700, "middle")
text(RG, RY0 - 18, "GND", 12, "#263238", 700, "middle")
text((R5 + RG) / 2, RY1 + 30, "레인 (판1, 눕힌 암 핀헤더 5단)", 12, "#555", 700, "middle")
text((R5 + RG) / 2, RY1 + 46, "아래부터 GND · 3.3V · 5V · SCL · SDA", 11, "#555", 400, "middle")

# 보드 5V 핀 (왼쪽 19) → 5V 레인. 보드 GND (오른쪽 1) → GND 레인
wire([(J1X, py(19)), (660, py(19)), (660, 1135), (R5, 1135)], C["5V"], dot_end=True)
wire([(J3X, py(1)), (990, py(1)), (990, 240), (RG, 240)], C["GND"], dot_end=True)
text(676, 1128, "보드 5V/VIN 핀 (USB-C에서 나오는 5V, 출력으로 씀)", 11, C["5V"], 700)
# 5V 레인 캡 1000µF
rect(922, 1147, 76, 22, "#1565c0", "#0d47a1", 1, 4)
text(960, 1162, "1000µF", 10, "#fff", 700, "middle")
e('<line x1="960" y1="1135" x2="960" y2="1147" stroke="#1565c0" stroke-width="2"/>')
text(916, 1162, "5V 레인", 11, "#333", 400, "end")

# ---------------------------------------------------------------- AMS1117-3.3 모듈 (DEC-PWR-06)
LX, LY = 1170, 110
rect(LX, LY, 150, 120, "#1a3a6b", "#0d2547", 1.5, 4, 'filter="url(#sh)"')
rect(LX + 95, LY + 14, 44, 40, "#263238", "#111", 1, 2)  # SOT-223
text(LX + 117, LY + 38, "1117", 9, "#cfd8dc", 400, "middle")
text(LX + 70, LY + 98, "AMS1117-3.3", 12, "#fff", 700, "middle")
text(LX + 70, LY + 112, "모듈 (세워 레인에 꽂음)", 10, "#cfd8dc", 400, "middle")
LM = {"GND": LY + 25, "OUT": LY + 50, "VIN": LY + 75}
for k, y in LM.items():
    pin(LX + 14, y)
    text(LX + 26, y + 4, k, 11, "#fff", 700)
wire([(R5, LM["VIN"]), (LX + 14, LM["VIN"])], C["5V"], dot_start=True)
wire([(RG, LM["GND"]), (LX + 14, LM["GND"])], C["GND"], dot_start=True)
wire([(LX + 14, LM["OUT"]), (R3, LM["OUT"])], C["3V3S"], dot_end=True)
text(LX + 160, LY + 24, "출력: 레인 3.3V 단에 1000µF 일반 전해 (DEC-PWR-05)", 11, "#333")
text(LX + 160, LY + 42, "(모듈 캡은 세라믹뿐 → 전해 ESR로 발진 방지)", 11, "#555")
text(LX + 160, LY + 60, "센서 레일 전용 — MCU 3.3V와 잇지 않음", 11, "#c62828", 700)
text(LX + 160, LY + 78, "핀 VIN · VOUT · GND (실물 확인)", 11, "#555")
text(LX + 160, LY + 96, "잡음 30mV p-p 넘으면 10µF 탄탈 추가", 11, "#555")
rect(LX + 10, LY + 140, 76, 22, "#1565c0", "#0d47a1", 1, 4)
text(LX + 48, LY + 155, "1000µF", 10, "#fff", 700, "middle")
e(f'<line x1="{R3}" y1="{LY + 151}" x2="{LX + 10}" y2="{LY + 151}" stroke="#1565c0" stroke-width="2"/>')
e(f'<circle cx="{R3}" cy="{LY + 151}" r="5" fill="{C["3V3S"]}" stroke="#222" stroke-width="1.2"/>')

# ---------------------------------------------------------------- 센서
SXc = 1340
SCLL, SDAL = 1140, 1158   # I2C 차선


def board(x, y, w, h, fill, stroke, title, sub, pins):
    rect(x, y, w, h, fill, stroke, 1.5, 6, 'filter="url(#sh)"')
    text(x + w - 12, y + h - 30, title, 15, "#fff", 700, "end")
    text(x + w - 12, y + h - 12, sub, 11, "#eceff1", 400, "end")
    ys = {}
    for i, k in enumerate(pins):
        yy = y + 26 + i * 30
        pin(x + 14, yy)
        text(x + 26, yy + 4, k, 11, "#fff", 700)
        ys[k] = yy
    return ys


SCD = board(SXc, 280, 170, 150, "#1b5e20", "#0b3d0f", "SCD41", "CO2 · 0x62", ["GND", "VDD", "SCL", "SDA"])   # 모듈 인쇄 순서 (2026-12-26 사진 확인, ~~VCC·GND~~)
BRK = board(SXc, 470, 150, 170, "#283593", "#1a237e", "SEN6x", "브레이크아웃", ["VDD", "GND", "SDA", "SCL"])
SHT = board(SXc, 735, 170, 150, "#4a148c", "#311b92", "SHT45", "온습도 · 0x44", ["VIN", "GND", "SCL", "SDA"])
ZE = board(SXc, 915, 200, 160, "#455a64", "#263238", "ZE07-CO", "UART 9600 · 5V", ["Vin", "GND", "TXD", "RXD"])

# SEN68 본체 + JST-GH 6핀
KX, KY = SXc, 470
rect(KX + 128, KY + 22, 22, 90, "#f5f5f5", "#999", 1, 2)
for j in range(6):
    yy = KY + 32 + j * 14
    e(f'<path d="M{KX + 150},{yy} C{KX + 190},{yy} {KX + 200},{KY + 70 + j * 12} {KX + 230},{KY + 70 + j * 12}" '
      f'fill="none" stroke="{["#e53935", "#222", "#1e88e5", "#f9c80e", "#222", "#e53935"][j]}" stroke-width="3"/>')
SNX = KX + 230
rect(SNX, KY + 10, 140, 200, "url(#sen)", "#222", 1.5, 8, 'filter="url(#sh)"')
for k in range(5):
    e(f'<line x1="{SNX + 18}" y1="{KY + 110 + k * 12}" x2="{SNX + 122}" y2="{KY + 110 + k * 12}" stroke="#20262a" stroke-width="5" stroke-linecap="round"/>')
text(SNX + 70, KY + 50, "SEN68", 18, "#fff", 700, "middle")
text(SNX + 70, KY + 70, "0x6B, 3.3V 전용", 11, "#cfd8dc", 400, "middle")
text(SNX + 70, KY + 90, "흡·배기 막지 않기", 10, "#b0bec5", 400, "middle")
text(KX, KY + 224, "GH 6핀: 1 VDD · 2 GND · 3 SDA · 4 SCL · 5 GND · 6 VDD", 11, "#333")
text(KX, KY + 240, "(VDD 2개·GND 2개 모두 연결)", 11, "#333")

# 전원: 센서 3.3V / GND / 5V
for d in (SCD, BRK, SHT):
    vk = [k for k in d if k in ("VCC", "VDD", "VIN")][0]
    wire([(R3, d[vk]), (SXc + 14, d[vk])], C["3V3S"], dot_start=True)
    wire([(RG, d["GND"]), (SXc + 14, d["GND"])], C["GND"], dot_start=True)
wire([(R5, ZE["Vin"]), (SXc + 14, ZE["Vin"])], C["5V"], dot_start=True)
wire([(RG, ZE["GND"]), (SXc + 14, ZE["GND"])], C["GND"], dot_start=True)
text(SXc + 214, ZE["Vin"] + 4, "5~12V, 역전압 보호 없음 · 극성 주의", 11, "#555")

# I2C: SDA 오른쪽 6 (IO21), SCL 오른쪽 3 (IO22). 판1에서는 레인 SCL·SDA 단을 거침
wire([(J3X, py(3)), (SCLL, py(3)), (SCLL, SCD["SCL"]), (SXc + 14, SCD["SCL"])], C["SCL"])
wire([(SCLL, SCD["SCL"]), (SCLL, BRK["SCL"]), (SXc + 14, BRK["SCL"])], C["SCL"], dot_start=True)
wire([(SCLL, BRK["SCL"]), (SCLL, SHT["SCL"]), (SXc + 14, SHT["SCL"])], C["SCL"], dot_start=True)
wire([(J3X, py(6)), (SDAL, py(6)), (SDAL, SCD["SDA"]), (SXc + 14, SCD["SDA"])], C["SDA"])
wire([(SDAL, SCD["SDA"]), (SDAL, BRK["SDA"]), (SXc + 14, BRK["SDA"])], C["SDA"], dot_start=True)
wire([(SDAL, BRK["SDA"]), (SDAL, SHT["SDA"]), (SXc + 14, SHT["SDA"])], C["SDA"], dot_start=True)

# UART: ZE07 TXD → IO16 (오른쪽 12). RXD는 연결하지 않음 (DEC-HW-09)
wire([(J3X, py(12)), (1300, py(12)), (1300, ZE["TXD"]), (SXc + 14, ZE["TXD"])], C["UART"])
e(f'<line x1="{SXc + 14}" y1="{ZE["RXD"]}" x2="{SXc - 30}" y2="{ZE["RXD"]}" stroke="#c62828" stroke-width="2" stroke-dasharray="5 4"/>')
text(SXc - 36, ZE["RXD"] + 4, "✕ 연결 안 함", 12, "#c62828", 700, "end")
text(SXc + 214, ZE["RXD"] + 4, "RXD 입력 최대 3.0V (DEC-HW-09)", 11, "#c62828")
text(SXc + 214, ZE["TXD"] + 4, "TXD 3V TTL → IO16 (수신 전용)", 11, "#555")


# ---------------------------------------------------------------- 전압 측정 분압 (DES-PWR-03)
def divider(x, y, title, rail_x, adc_pin, lane, color_in):
    rect(x, y, 130, 70, "#fffde7", "#bdb76b", 1.2, 4)
    text(x + 65, y + 20, title, 11, "#333", 700, "middle")
    text(x + 65, y + 38, "100kΩ / 100kΩ", 11, "#333", 400, "middle")
    text(x + 65, y + 56, "+ 100nF (ADC–GND)", 10, "#555", 400, "middle")
    pin(x, y + 35)
    pin(x + 130, y + 18)
    pin(x + 130, y + 52)
    wire([(x + 130, y + 18), (rail_x, y + 18)], color_in, dot_end=True)
    wire([(x + 130, y + 52), (RG, y + 52)], C["GND"], dot_end=True)
    wire([(J1X, py(adc_pin)), (lane, py(adc_pin)), (lane, y + 35), (x, y + 35)], C["ADC"])


divider(860, 1190, "5V 분압", R5, 5, 632, C["5V"])
divider(860, 1270, "센서 3.3V 분압", R3, 6, 646, C["3V3S"])
text(850, 1214, "IO34", 11, C["ADC"], 700, "end")
text(850, 1294, "IO35", 11, C["ADC"], 700, "end")
text(700, 1372, "분압기 없이도 동작 (화면 \"--\"). 달면 -DAQ_HAS_VSENSE=1", 11, "#555")

# ---------------------------------------------------------------- 범례
LGX, LGY = 1240, 1150
rect(LGX - 14, LGY - 26, 530, 290, "#fafafa", "#ddd", 1, 8)
text(LGX, LGY - 6, "선 색", 14, weight=700)
legend = [("5V", "5V (보드 5V 핀 → TFT 직접 · 레인 → ZE07)"), ("3V3S", "센서 3.3V (AMS1117)"),
          ("GND", "GND"), ("SDA", "I2C SDA · IO21"), ("SCL", "I2C SCL · IO22"),
          ("UART", "ZE07 TXD → IO16"), ("ADC", "전압 측정 · IO34 / IO35"),
          ("SCK", "SPI SCK · IO18"), ("MOSI", "SPI MOSI · IO23"), ("MISO", "SPI MISO · IO19"),
          ("CS", "TFT CS · IO27"), ("DC", "TFT DC · IO26"), ("RST", "TFT RESET · IO25"),
          ("LED", "백라이트 PWM · IO32"), ("TCS", "터치 T_CS · IO33"), ("TIRQ", "터치 T_IRQ · IO4")]
for i, (k, lab) in enumerate(legend):
    col, row = i // 8, i % 8
    x, y = LGX + col * 260, LGY + 18 + row * 27
    e(f'<line x1="{x}" y1="{y}" x2="{x + 34}" y2="{y}" class="w" stroke="{C[k]}"/>')
    text(x + 44, y + 4, lab, 12)
text(LGX, LGY + 18 + 8 * 27 + 4, "● 점 = 레인·같은 선에서 갈라짐. MCU 3.3V (보드 LDO)는 보드 안에서만 씀", 11, "#555")

# ---------------------------------------------------------------- 연결표
TX, TYT = 40, 1440
rect(TX - 10, TYT - 30, 860, 540, "#fafafa", "#ddd", 1, 8)
text(TX, TYT - 8, "연결표 (DES-HW-03, DES-PWR-01)", 15, weight=700)
rows = [
    ("USB-C (보드 포트)", "5V 2A 어댑터", "전원·업로드·로그. 보드 5V 핀은 출력으로 씀"),
    ("보드 5V/VIN 핀 (왼쪽 19)", "5V 레인", "1000µF 16V"),
    ("5V 레인", "AMS1117 VIN · ZE07 Vin · 5V 분압", ""),
    ("AMS1117 OUT", "센서 3.3V 레인", "1000µF 16V (DEC-PWR-05)"),
    ("센서 3.3V 레인", "SEN68 · SCD41 · SHT45 · 3.3V 분압", ""),
    ("TFT VCC / GND", "보드 5V 핀 / J3 7번 GND", "납땜, 레인 안 거침 (2026-12-23). 모듈 레귤레이터 (DEC-PWR-07)"),
    ("TFT CS / RESET / DC", "IO27 / IO25 / IO26", ""),
    ("TFT SDI / SCK / SDO", "IO23 / IO18 / IO19", "터치 T_DIN·T_CLK·T_DO도 같은 핀"),
    ("TFT LED", "IO32", "LEDC PWM"),
    ("터치 T_CS / T_IRQ", "IO33 / IO4", ""),
    ("I2C SDA / SCL", "IO21 / IO22", "레인 SDA·SCL 단 → SEN68 · SCD41 · SHT45"),
    ("ZE07 TXD", "IO16 (UART1 RX)", "9600 8N1"),
    ("ZE07 RXD", "연결 안 함", "DEC-HW-09. IO17은 비움"),
    ("5V 분압 중점 / 3.3V 분압 중점", "IO34 / IO35", "ADC1, 100nF"),
    ("보드 GND (오른쪽 1)", "GND 레인", "센서 레일과 MCU 레일은 GND만 공통"),
    ("비움", "IO13 · IO14 · IO17 · IO36 · IO39", "남는 핀"),
]
e(f'<line x1="{TX}" y1="{TYT + 4}" x2="{TX + 840}" y2="{TYT + 4}" stroke="#ccc"/>')
for i, (a, b, c) in enumerate(rows):
    y = TYT + 26 + i * 30
    text(TX, y, a, 12, "#222", 700)
    text(TX + 250, y, b, 12, "#0d47a1", 700)
    text(TX + 540, y, c, 11, "#555")

# ---------------------------------------------------------------- 주의
NX, NY = 930, 1500
rect(NX - 10, NY - 30, 840, 450, "#fff8e1", "#ffb300", 1.5, 8, 'stroke-dasharray="8 5"')
text(NX, NY - 8, "확인할 것", 15, weight=700)
notes = [
    "1. 전원은 보드 USB-C 하나 (5V 2A 어댑터). 배터리·충전·승압·전원 브레이크아웃 없음 (DEC-PWR-02·08)",
    "   PC USB 2.0 포트(500mA)는 피크 약 0.72A에서 부족할 수 있음",
    "2. 센서 3.3V(AMS1117)와 MCU 3.3V(보드 LDO)는 잇지 않음 (DEC-PWR-06)",
    "3. TFT VCC는 보드 5V 핀 직접 (GND는 J3 7번): 모듈 뒷면 J1이 열려 있어야 함 (확인됨, DEC-PWR-07)",
    "4. SEN68은 3.3V 전용 (5V 금지). GH 케이블 1번 핀 방향이 양쪽에서 같은지 확인",
    "5. ZE07-CO는 5V 전원, TXD만 연결. 전원 후 3분 예열 (새 모듈은 5분 이상)",
    "6. I2C는 100kHz 기본, ST7789 화면 빌드는 50kHz (DEC-HW-06·26). 전해 캡은 1000µF 16V ×2 (5V·3.3V), 극성 흰 띠 = −",
    "7. 보드 핀 순서는 흔한 38핀 NodeMCU-32S 기준 → 실물 인쇄로 확인",
    "8. 배선은 USB를 뽑은 상태에서. 브레드보드 시험은 wiring-nodemcu32s.svg (센서도 보드 3V3)",
    "",
    "실측 필요: USB-C → 5V 핀 경로 강하, AMS1117 발열·3.3V 잡음, 5V 전류, 백라이트 전류",
]
for i, s in enumerate(notes):
    text(NX + (18 if s.startswith(" ") else 0), NY + 20 + i * 30, s.strip(), 12, "#c62828" if s.startswith("실측") else "#222",
         700 if s.startswith("실측") else 400)

e("</svg>")

path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "wiring-fritzing.svg")
with open(path, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(out))
print("wrote", path)
