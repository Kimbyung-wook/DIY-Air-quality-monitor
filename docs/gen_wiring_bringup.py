# -*- coding: utf-8 -*-
"""bring-up 배선도 (USB 전원만, ESP32-S3 + 2.4" 터치 TFT + SCD41 + SEN68) Fritzing 스타일 SVG 생성.

실행: python docs/gen_wiring_bringup.py  →  docs/wiring-bringup.svg
핀 배정은 CLAUDE.md '핀 배정' 표, 펌웨어는 firmware/src/bringup/tft_touch_test.cpp (env:tfttest).
"""
import os

W, H = 1600, 1580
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
text(40, 34, "bring-up 배선도 — USB 전원만: ESP32-S3 + 2.4\" 터치 TFT + SCD41 + SEN68 (Fritzing 스타일)", 21, weight=700)
text(40, 58, "펌웨어: firmware/src/bringup/tft_touch_test.cpp (pio run -e tfttest -t upload). "
     "배터리·충전 모듈·승압 모듈 없이 보드 USB 하나로 동작", 13, "#555")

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
USED1 = {1, 2, 12, 15, 16, 17, 18, 19, 20, 22}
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
rect(RX0 - 14, 120, 66, 560, "#f2f2f2", "#c8c8c8", 1.5, 6, 'filter="url(#sh)"')
e(f'<line x1="{RX0}" y1="130" x2="{RX0}" y2="670" stroke="#e53935" stroke-width="1.5"/>')
e(f'<line x1="{RX0 + 38}" y1="130" x2="{RX0 + 38}" y2="670" stroke="#1e88e5" stroke-width="1.5"/>')
rect(RX0 + 4, 130, 14, 540, "url(#holes)")
rect(RX0 + 20, 130, 14, 540, "url(#holes)")
text(RX0 + 11, 116, "+", 15, "#e53935", 700, "middle")
text(RX0 + 27, 116, "−", 15, "#1e88e5", 700, "middle")
text(RX0 + 19, 700, "전원 레일", 11, "#666", 400, "middle")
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

# ---------------------------------------------------------------- SEN6x 브레이크아웃 + SEN68
KX, KY = 1170, 420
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

# I2C: SDA J3-4, SCL J3-5 (레일 위를 지나감)
SCLL, SDAL = 1115, 1135
wire([(J3X, py(5)), (SCLL, py(5)), (SCLL, SCD["SCL"]), (SX + 14, SCD["SCL"])], C["SCL"])
wire([(SCLL, py(5)), (SCLL, BRK["SCL"]), (KX + 14, BRK["SCL"])], C["SCL"], dot_start=True)
wire([(J3X, py(4)), (SDAL, py(4)), (SDAL, SCD["SDA"]), (SX + 14, SCD["SDA"])], C["SDA"])
wire([(SDAL, py(4)), (SDAL, BRK["SDA"]), (KX + 14, BRK["SDA"])], C["SDA"], dot_start=True)

# ---------------------------------------------------------------- 범례
LX, LY = 1170, 760
rect(LX - 14, LY - 26, 420, 250, "#fafafa", "#ddd", 1, 8)
text(LX, LY - 6, "선 색", 14, weight=700)
legend = [("3V3", "3.3V (J1-1, J1-2)"), ("GND", "GND"), ("SDA", "I2C SDA · IO1"), ("SCL", "I2C SCL · IO2"),
          ("SCK", "SPI SCK · IO12 (TFT+터치)"), ("MOSI", "SPI MOSI · IO11 (TFT+터치)"),
          ("MISO", "SPI MISO · IO8 (TFT+터치)"), ("CS", "TFT CS · IO10"), ("DC", "TFT DC · IO9"),
          ("RST", "TFT RESET · IO14"), ("LED", "백라이트 · IO13 (PWM)"), ("TCS", "터치 T_CS · IO21"),
          ("TIRQ", "터치 T_IRQ · IO39")]
for i, (k, lab) in enumerate(legend):
    col, row = i // 7, i % 7
    x, y = LX + col * 205, LY + 18 + row * 28
    e(f'<line x1="{x}" y1="{y}" x2="{x + 34}" y2="{y}" class="w" stroke="{C[k]}"/>')
    text(x + 44, y + 4, lab, 12)
text(LX, LY + 216, "● 점 = 같은 핀에 두 선 (브레드보드 같은 줄에 꽂기)", 11, "#555")

# ---------------------------------------------------------------- 연결표
TX, TYT = 40, 1150
rect(TX - 10, TYT - 30, 760, 380, "#fafafa", "#ddd", 1, 8)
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
    ("+ 레일 / − 레일", "3V3 (J1-1) / GND (J3-1)", ""),
]
e(f'<line x1="{TX}" y1="{TYT + 4}" x2="{TX + 740}" y2="{TYT + 4}" stroke="#ccc"/>')
for i, (a, b, c) in enumerate(rows):
    y = TYT + 26 + i * 27
    text(TX, y, a, 12, "#222", 700)
    text(TX + 230, y, b, 12, "#0d47a1", 700)
    text(TX + 420, y, c, 11, "#555")

# ---------------------------------------------------------------- 주의
NX, NY = 830, 1150
rect(NX - 10, NY - 30, 750, 470, "#fff8e1", "#ffb300", 1.5, 8, 'stroke-dasharray="8 5"')
text(NX, NY - 8, "확인할 것", 15, weight=700)
notes = [
    "1. USB-C는 오른쪽 'USB' 포트(네이티브 USB)에 꽂기: 시리얼 로그가 이 포트로 나옴",
    "   (왼쪽 UART 포트로는 업로드는 되지만 로그가 안 보임)",
    "2. 전원은 보드 USB 하나: 3.3V는 보드 LDO(800mA)에서. 이 테스트에서는 SEN68 측정을",
    "   시작하지 않아 팬이 돌지 않고 SCD41도 대기 상태 → 합계 약 150~250mA (실측 필요)",
    "3. 5V 핀에는 아무것도 연결하지 않음 (USB와 5V 핀 동시 급전 금지 규칙)",
    "4. SEN68: VDD 2개(1·6번)와 GND 2개(2·5번)가 브레이크아웃에서 모두 연결되는지 확인",
    "5. I2C 풀업: SCD41 모듈과 SEN6x 브레이크아웃에 보통 풀업이 있음 → 외부 저항 없이 시작.",
    "   화면 I2C 탭의 '풀업 SDA O SCL O'가 X면 4.7kΩ를 3.3V로 추가",
    "6. TFT 핀 이름은 모듈 인쇄 기준. 터치 핀(T_*)이 별도 5핀 헤더에 있는 모듈도 있음",
    "7. 배선은 USB를 뽑은 상태에서. 다 꽂고 나서 USB 연결",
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

e("</svg>")

path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "wiring-bringup.svg")
with open(path, "w", encoding="utf-8", newline="\n") as f:
    f.write("\n".join(out))
print("wrote", path)
