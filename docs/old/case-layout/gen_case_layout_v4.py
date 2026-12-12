# -*- coding: utf-8 -*-
"""3D 프린트 케이스 내부 배치도 (초안 4: 세로 배치, 유선 USB 전원).

실행: python docs/old/case-layout/gen_case_layout_v4.py (이전 초안 백업, 2026-12-12)  →  docs/case-layout-v4.svg
(초안 3 가로 조약돌형은 gen_case_layout.py → case-layout.svg 그대로 둠)

좌표 (mm, 케이스 안쪽 기준): x = 왼쪽→오른쪽 (앞에서 볼 때), y = 위→아래, z = 앞면(화면)→뒷면.
긴 부품(TFT, ESP32, SEN68)을 모두 세로로 세워 케이스 폭을 화면 폭에 맞춤.
치수는 데이터시트·판매 페이지 값이고 '≈'는 추정 → 실물을 재서 PARTS 표를 고친 뒤 다시 실행.
"""
import os
import re

S = 5.0                          # px / mm
IW, IH, ID = 50.0, 86.0, 56.0    # 안쪽 폭·높이·깊이
T = 2.4                          # 벽 두께
R = 10.0                         # 앞에서 본 모서리 반경
BASE = 12.0                      # 받침 높이 (USB 플러그·케이블 홈, 흡기 통로)
OW, OH, OD = IW + 2 * T, IH + 2 * T, ID + 2 * T
DIV = (27.0, 28.5)               # 앞층/뒤층 칸막이 z 범위

W, H = 1800, 1800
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
UI, MCU, SEN, PWR, BRD = "#6a1b9a", "#3949ab", "#2e7d32", "#c62828", "#8d6e63"
# (키, 색, x0, x1, y0, y1, z0, z1, 라벨, 비고)
PARTS = [
    ("TFT", UI, 3.65, 46.35, 4.4, 81.6, 0.0, 5.8, "2.4\" TFT", "42.72×77.18, 180° 돌려 장착 (핀헤더 위). 터치 포함 ≈5.8"),
    ("THDR", UI, 8.5, 41.5, 5.0, 8.0, 5.8, 14.2, "TFT 핀헤더", "14핀 2.54mm, 뒤로 z 14.2까지 → 레인 기판(y 10~)과 안 겹침"),
    ("M", BRD, 2.0, 48.0, 21.0, 85.0, 10.0, 11.6, "레인 기판", "만능기판 7×9cm를 L자로: 본체 46×64 + 오른쪽 위 탭"),
    ("M2", BRD, 29.0, 48.0, 10.0, 21.0, 10.0, 11.6, "기판 탭", "19×11, 1000µF 자리. 왼쪽 위는 안테나 때문에 비움"),
    ("ANT", MCU, 3.0, 28.4, 15.1, 21.3, 11.6, 15.0, "안테나", "PCB 끝에서 ≈6.2 튀어나옴. 아래·옆에 구리·금속 없음"),
    ("ESP32", MCU, 3.0, 28.4, 21.3, 84.0, 11.6, 25.0, "ESP32-S3", "62.74×25.4 세로, 암 소켓 (핀 줄 간격 22.86 실측). USB 아래"),
    ("C1000", PWR, 28.5, 48.5, 10.5, 20.5, 11.6, 21.6, "1000µF", "Ø10×20 눕힘, 오른쪽 위 탭. 5V 레인"),
    ("JTFT", BRD, 30.0, 48.0, 22.0, 27.0, 11.6, 20.0, "J_TFT", "2×7 (TFT 핀헤더에서 짧은 선)"),
    ("LM", PWR, 33.0, 43.4, 29.0, 49.0, 11.6, 16.5, "LM1117", "TO-220 눕힘 (다리 꺾음). 탭 = VOUT, 방열판 불필요"),
    ("C470", PWR, 30.0, 48.0, 51.0, 69.0, 11.6, 24.6, "470µF×3", "Ø8 세움 + 10µF 탄탈(LM1117 출력)·100nF"),
    ("CONN", BRD, 30.0, 48.0, 72.0, 83.0, 11.6, 20.0, "커넥터", "J_SEN68 · J_SCD41 · J_SHT45 · J_ZE07"),
    ("SEN68", SEN, 1.0, 26.6, 30.0, 85.2, 33.5, 54.8, "SEN68", "55.2×25.6 면(흡·배기구)이 뒷벽을 봄, 두께 21.3"),
    ("BRK", SEN, 2.0, 19.8, 3.0, 28.6, 53.0, 55.0, "브레이크아웃", "SEN6x 25.6×17.8, 뒷벽에 세워 붙임 (SEN68 위)"),
    ("SCD41", SEN, 30.0, 46.0, 4.0, 25.0, 46.9, 55.0, "SCD41", "4핀 모듈 ≈16×21×8.1 추정 (센서 10.1×10.1×6.5 SMT + PCB 1.6)"),
    ("ZE07", SEN, 27.4, 49.8, 31.0, 56.4, 37.0, 55.3, "ZE07-CO", "22.4×25.4×18.3, 캔(가스 입구)을 뒷벽으로"),
    ("SHT45", SEN, 31.0, 48.8, 59.5, 84.9, 51.0, 55.0, "SHT45", "STEMMA QT 호환 ≈17.8×25.4×4.5, JST-SH는 안 씀 → 헤더에 전선"),
]
P = {p[0]: p for p in PARTS}
POCKET = (28.5, 50.0, 58.0, 86.0, 38.0, 56.0)   # SHT45 칸 (x0, x1, y0, y1, z0, z1)
USB_X = (4.0, 28.0)                              # ESP32 USB 2개가 나오는 바닥 구멍 (x)
USB_Z = (11.0, 25.0)


def outline(ox, oy, w_mm, h_mm, r_mm, title, sub):
    rect(ox - T * S, oy - T * S, (w_mm + 2 * T) * S, (h_mm + 2 * T) * S, "#eceff1", "#455a64", 2, r_mm * S)
    rect(ox, oy, w_mm * S, h_mm * S, "#ffffff", rx=max(r_mm - T, 1) * S)
    text(ox + w_mm * S / 2, oy - T * S - 30, title, 15, weight=700, anchor="middle")
    text(ox + w_mm * S / 2, oy - T * S - 13, sub, 11, "#555", anchor="middle")


def base(ox, oy, w_mm, h_mm, label=True):
    """받침: 케이스 바닥 아래 BASE mm"""
    y = oy + (h_mm + T) * S
    rect(ox - T * S, y, (w_mm + 2 * T) * S, BASE * S, "#cfd8dc", "#455a64", 1.5, 4)
    if label:
        text(ox + w_mm * S / 2, y + BASE * S / 2 + 4, f"받침 {BASE:g}mm", 10, "#37474f", 700, "middle")


def part_box(x0, y0, w, h, color, label, size=11):
    rect(x0, y0, w, h, color, color, 1.4, 2, 'fill-opacity="0.22"')
    if label and w > 28 and h > 13:
        text(x0 + w / 2, y0 + h / 2 + 4, label, size, color, 700, "middle")


def slots(x0, y0, w, h, horizontal=True, pitch=3.5):
    if horizontal:
        for i in range(int(h / (pitch * S))):
            rect(x0, y0 + i * pitch * S + 2, w, 1.6 * S, "#546e7a", rx=2)
    else:
        for i in range(int(w / (pitch * S))):
            rect(x0 + i * pitch * S + 2, y0, 1.6 * S, h, "#546e7a", rx=2)


def arrow(x1, y1, x2, y2, color="#0288d1"):
    mk = "af" if color == "#0288d1" else "ah"
    line(x1, y1, x2, y2, color, 2.5, f'marker-end="url(#{mk})"')


def dim(x1, y1, x2, y2, label, vertical=False):
    c = "#00796b"
    line(x1, y1, x2, y2, c, 1, 'marker-start="url(#ar)" marker-end="url(#ar)"')
    if vertical:
        text(x1 - 6, (y1 + y2) / 2 + 4, label, 12, c, 700, "end")
    else:
        text((x1 + x2) / 2, y1 + 16, label, 12, c, 700, "middle")


def port(x, y, w, h):
    rect(x, y, w, h, "#ffcc80", "#e65100", 1.5, 2)


def vlabel(x, y, s, color, size=10):
    text(x, y, s, size, color, 700, "middle", f'transform="rotate(-90 {x:.1f} {y:.1f})"')


# ---------------------------------------------------------------- 머리말
e(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">')
e('<defs>'
  '<marker id="ar" viewBox="0 0 10 10" refX="5" refY="5" markerWidth="6" markerHeight="6" orient="auto-start-reverse">'
  '<path d="M0,0 L10,5 L0,10 z" fill="#00796b"/></marker>'
  '<marker id="af" viewBox="0 0 10 10" refX="5" refY="5" markerWidth="5" markerHeight="5" orient="auto">'
  '<path d="M0,0 L10,5 L0,10 z" fill="#0288d1"/></marker>'
  '<marker id="ah" viewBox="0 0 10 10" refX="5" refY="5" markerWidth="5" markerHeight="5" orient="auto">'
  '<path d="M0,0 L10,5 L0,10 z" fill="#e64a19"/></marker></defs>')
e('<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}</style>')
rect(0, 0, W, H, "#ffffff")
text(40, 36, "케이스 내부 배치도 (초안 4) — 세로 배치, 유선 USB 전원", 22, weight=700)
text(40, 60, f"바깥 약 {OW:.0f} × {OH:.0f} × {OD:.0f} mm (폭 × 높이 × 깊이) + 받침 {BASE:g}mm → 전체 높이 약 {OH + BASE:.0f}mm. "
     f"벽 {T}mm, 앞에서 본 모서리 R{R:.0f}. 1mm = {S:g}px 같은 비율", 13, "#555")
text(40, 80, "TFT·ESP32·SEN68을 모두 세로로 세워 폭을 화면에 맞춤 (초안 3 대비 폭 85→55, 깊이 49→61). "
     "앞층 = 화면 + 레인 기판, 칸막이, 뒤층 = 센서. '≈'는 추정값 → 실물을 재서 CAD로", 12, "#c62828", 700)

ROW1 = 175
FX, AX, BX, SX, UX = 80, 420, 760, 1100, 1480

# ---------------------------------------------------------------- 1. 앞면도
outline(FX, ROW1, IW, IH, R, "앞면도", "화면만 보이는 앞판")
n, c, x0, x1, y0, y1, *_ = P["TFT"]
rect(FX + x0 * S, ROW1 + y0 * S, (x1 - x0) * S, (y1 - y0) * S, "#fce4ec", c, 1.4, 2, 'stroke-dasharray="5 3"')
vw, vh = 36.72, 48.96
vx0, vy0 = 6.64, 23.4
rect(FX + vx0 * S, ROW1 + vy0 * S, vw * S, vh * S, "#263238", "#000", 1.5, 3)
text(FX + IW / 2 * S, ROW1 + (vy0 + 22) * S, "화면 창", 14, "#eceff1", 700, "middle")
text(FX + IW / 2 * S, ROW1 + (vy0 + 27) * S, "36.7 × 49.0", 11, "#b0bec5", 400, "middle")
text(FX + IW / 2 * S, ROW1 + (vy0 + 31) * S, "(위치 실측)", 10, "#b0bec5", 400, "middle")
n, c, x0, x1, y0, y1, *_ = P["THDR"]
rect(FX + x0 * S, ROW1 + y0 * S, (x1 - x0) * S, (y1 - y0) * S, c, c, 1, 1, 'fill-opacity="0.35"')
text(FX + IW / 2 * S, ROW1 + 12 * S, "핀헤더 (180° 돌려 장착)", 10, c, 700, "middle")
for hx in (6.65, 43.37):
    for hy in (11.34, 78.6):
        e(f'<circle cx="{FX + hx * S:.1f}" cy="{ROW1 + hy * S:.1f}" r="{1.6 * S:.1f}" fill="#fff" stroke="{c}" stroke-width="1.4"/>')
text(FX + IW / 2 * S, ROW1 + 76 * S, "TFT 기판 42.7 × 77.2", 10, c, 700, "middle")
text(FX + IW / 2 * S, ROW1 + 80 * S, "장착 구멍 Ø3.2 (36.7 × 67.3)", 9, c, 400, "middle")
base(FX, ROW1, IW, IH)
dim(FX - T * S, ROW1 + (IH + T + BASE) * S + 14, FX + (IW + T) * S, ROW1 + (IH + T + BASE) * S + 14, f"{OW:.0f}")
dim(FX - T * S - 26, ROW1 - T * S, FX - T * S - 26, ROW1 + (IH + T) * S, f"{OH:.0f}", True)
dim(FX - T * S - 26, ROW1 + (IH + T) * S, FX - T * S - 26, ROW1 + (IH + T + BASE) * S, f"+{BASE:g}", True)

# ---------------------------------------------------------------- 2. 앞층
outline(AX, ROW1, IW, IH, R, "앞층 (z 10~25)", "TFT를 떼고 앞에서 본 레인 기판")
for k in ("M", "M2", "JTFT", "ESP32", "LM", "C1000", "C470", "CONN"):
    n, c, x0, x1, y0, y1, z0, z1, lab, _ = P[k]
    part_box(AX + x0 * S, ROW1 + y0 * S, (x1 - x0) * S, (y1 - y0) * S, c, "" if k in ("M", "M2") else lab, 10)
n, c, x0, x1, y0, y1, *_ = P["ANT"]
rect(AX + x0 * S, ROW1 + y0 * S, (x1 - x0) * S, (y1 - y0) * S, "#e8eaf6", c, 1.4, 2, 'stroke-dasharray="4 3"')
text(AX + (x0 + x1) / 2 * S, ROW1 + (y0 + y1) / 2 * S + 4, "안테나 (아래 비움)", 10, c, 700, "middle")
n, c, x0, x1, y0, y1, *_ = P["THDR"]
rect(AX + x0 * S, ROW1 + y0 * S, (x1 - x0) * S, (y1 - y0) * S, "none", c, 1.2, 1, 'stroke-dasharray="4 3"')
text(AX + 22 * S, ROW1 + 12.5 * S, "TFT 핀헤더 (z 6~14)", 10, c, 700, "middle")
text(AX + 15.7 * S, ROW1 + 27 * S, "모듈", 10, MCU, 700, "middle")
text(AX + 15.7 * S, ROW1 + 80.5 * S, "USB ↓", 10, MCU, 700, "middle")
port(AX + USB_X[0] * S, ROW1 + (IH - 0.2) * S, (USB_X[1] - USB_X[0]) * S, (T + 0.4) * S)
base(AX, ROW1, IW, IH, label=False)
text(AX + 16 * S, ROW1 + (IH + T + 7.5) * S, "USB 플러그 공간", 10, "#e65100", 700, "middle")
slots(AX + 4 * S, ROW1 - T * S, 42 * S, T * S, horizontal=False, pitch=4)
for xx in (44, 47.5):
    arrow(AX + xx * S, ROW1 + 10 * S, AX + xx * S, ROW1 + 1 * S, "#e64a19")

# ---------------------------------------------------------------- 3. 뒤층
outline(BX, ROW1, IW, IH, R, "뒤층 (z 29~56): 센서", "앞에서 본 투영 (뒷판을 열면 좌우 반대)")
for k in ("SEN68", "BRK", "SCD41", "ZE07", "SHT45"):
    n, c, x0, x1, y0, y1, z0, z1, lab, _ = P[k]
    part_box(BX + x0 * S, ROW1 + y0 * S, (x1 - x0) * S, (y1 - y0) * S, c, lab, 10)
# SEN68 흡·배기구 (뒷벽 쪽 큰 면): 배기 = 둥근 고리, 흡기 = 아래 끝
e(f'<circle cx="{BX + 13.8 * S:.1f}" cy="{ROW1 + 42.75 * S:.1f}" r="{9 * S:.1f}" fill="#e1f5fe" fill-opacity="0.6" '
  f'stroke="#0288d1" stroke-width="1.5" stroke-dasharray="5 3"/>')
text(BX + 13.8 * S, ROW1 + 43.5 * S, "배기", 10, "#0277bd", 700, "middle")
rect(BX + 3 * S, ROW1 + 75 * S, 21.6 * S, 7 * S, "#e1f5fe", "#0288d1", 1.5, 2, 'fill-opacity="0.6" stroke-dasharray="5 3"')
text(BX + 13.8 * S, ROW1 + 79.5 * S, "흡기", 10, "#0277bd", 700, "middle")
px0, px1, py0, py1, *_ = POCKET
line(BX + px0 * S, ROW1 + py0 * S, BX + px0 * S, ROW1 + IH * S, "#455a64", 3)
line(BX + px0 * S, ROW1 + py0 * S, BX + IW * S, ROW1 + py0 * S, "#455a64", 3)
text(BX + 39.9 * S, ROW1 + 77 * S, "(막힌 칸)", 10, "#37474f", 700, "middle")
slots(BX + IW * S, ROW1 + 61 * S, T * S, 22 * S)                         # SHT45 칸 오른쪽 벽
slots(BX + 2 * S, ROW1 - T * S, 46 * S, T * S, horizontal=False, pitch=4)  # 윗면 배기
base(BX, ROW1, IW, IH, label=False)
arrow(BX + 39 * S, ROW1 + (IH + T + BASE - 1) * S, BX + 39 * S, ROW1 + (IH - 2) * S)
text(BX + IW / 2 * S, ROW1 + (IH + T + BASE) * S + 18, "SEN68은 뒷벽으로만 흡·배기 (개스킷)", 10, "#0288d1", 700, "middle")
arrow(BX + 24 * S, ROW1 + 16 * S, BX + 24 * S, ROW1 + 6 * S)

# ---------------------------------------------------------------- 4. 옆 단면
outline(SX, ROW1, ID, IH, 6, "옆 단면 (왼쪽에서 봄)", "왼쪽 = 앞(화면), 오른쪽 = 뒤")
rect(SX + DIV[0] * S, ROW1, (DIV[1] - DIV[0]) * S, IH * S, "#90a4ae")
for k in ("TFT", "THDR", "M", "M2", "ESP32", "LM", "C1000", "C470", "CONN", "SEN68", "BRK", "SCD41", "ZE07", "SHT45"):
    n, c, x0, x1, y0, y1, z0, z1, lab, _ = P[k]
    part_box(SX + z0 * S, ROW1 + y0 * S, (z1 - z0) * S, (y1 - y0) * S, c, "", 10)
vlabel(SX + 3.2 * S, ROW1 + 43 * S, "TFT", UI)
vlabel(SX + 18.3 * S, ROW1 + 60 * S, "ESP32 (+캡·커넥터)", MCU)
vlabel(SX + 42.3 * S, ROW1 + 66 * S, "SEN68", SEN)
text(SX + 50.5 * S, ROW1 + 16 * S, "SCD41", 10, SEN, 700, "middle")
text(SX + 46 * S, ROW1 + 44 * S, "ZE07", 10, SEN, 700, "middle")
vlabel(SX + DIV[1] * S + 6, ROW1 + 8 * S, "칸막이", "#455a64")
pz0 = POCKET[4]
line(SX + pz0 * S, ROW1 + POCKET[2] * S, SX + pz0 * S, ROW1 + IH * S, "#455a64", 2, 'stroke-dasharray="6 3"')
line(SX + pz0 * S, ROW1 + POCKET[2] * S, SX + ID * S, ROW1 + POCKET[2] * S, "#455a64", 2, 'stroke-dasharray="6 3"')
slots(SX + ID * S, ROW1 + 4 * S, T * S, 24 * S)    # SCD41 앞 뒷벽
slots(SX + ID * S, ROW1 + 33 * S, T * S, 22 * S)   # ZE07
slots(SX + ID * S, ROW1 + 62 * S, T * S, 22 * S)   # SEN68·SHT45 칸
slots(SX + 2 * S, ROW1 - T * S, 52 * S, T * S, horizontal=False, pitch=4)
base(SX, ROW1, ID, IH, label=False)
port(SX + USB_Z[0] * S, ROW1 + (IH - 0.2) * S, (USB_Z[1] - USB_Z[0]) * S, (T + 0.4) * S)
line(SX + 18 * S, ROW1 + (IH + T + 4) * S, SX + (ID + T) * S + 20, ROW1 + (IH + T + 4) * S, "#e65100", 3,
     'stroke-dasharray="7 4"')
text(SX + (ID + T) * S + 24, ROW1 + (IH + T + 4) * S + 4, "케이블 → 뒤", 10, "#e65100", 700)
for yy in (16, 78):
    arrow(SX + (ID + 14) * S, ROW1 + yy * S, SX + (ID + 3) * S, ROW1 + yy * S)
arrow(SX + (ID + 3) * S, ROW1 + 44 * S, SX + (ID + 14) * S, ROW1 + 44 * S)
text(SX + (ID + 3) * S, ROW1 + 9 * S, "뒷벽 흡기", 10, "#0288d1", 700)
text(SX + (ID + 3) * S, ROW1 + 40 * S, "SEN68 배기", 10, "#0288d1", 700)
text(SX + (ID + 3) * S, ROW1 + 74 * S, "SEN68 흡기", 10, "#0288d1", 700)
arrow(SX + 13 * S, ROW1 + 6 * S, SX + 13 * S, ROW1 - 7 * S, "#e64a19")
arrow(SX + 45 * S, ROW1 + 6 * S, SX + 45 * S, ROW1 - 7 * S)
dim(SX - T * S, ROW1 + (IH + T + BASE) * S + 14, SX + (ID + T) * S, ROW1 + (IH + T + BASE) * S + 14, f"{OD:.0f}")

# ---------------------------------------------------------------- 5. 받침 (아래에서 봄)
UY = ROW1 + 40
text(UX + IW / 2 * S, UY - T * S - 30, "받침 (위에서 본 단면)", 15, weight=700, anchor="middle")
text(UX + IW / 2 * S, UY - T * S - 13, "위 = 앞(화면), 아래 = 뒤", 11, "#555", anchor="middle")
rect(UX - T * S, UY - T * S, (IW + 2 * T) * S, (ID + 2 * T) * S, "#cfd8dc", "#455a64", 2, 6 * S)
rect(UX + USB_X[0] * S, UY + USB_Z[0] * S, (USB_X[1] - USB_X[0]) * S, (USB_Z[1] - USB_Z[0]) * S, "#ffcc80", "#e65100", 1.5, 3)
text(UX + 16 * S, UY + 17 * S, "USB 플러그 칸", 10, "#e65100", 700, "middle")
text(UX + 16 * S, UY + 21 * S, "(ESP32 USB 2개)", 9, "#e65100", 400, "middle")
rect(UX + 12 * S, UY + USB_Z[1] * S, 8 * S, (ID + T - USB_Z[1]) * S, "#ffe0b2", "#e65100", 1, 2)
text(UX + 16 * S, UY + 44 * S, "케이블 홈", 10, "#e65100", 700, "middle", f'transform="rotate(-90 {UX + 16 * S:.1f} {UY + 44 * S:.1f})"')
rect(UX + 22 * S, UY + 30 * S, 26 * S, 24 * S, "#e3f2fd", "#90caf9", 1, 3, 'stroke-dasharray="4 3"')
text(UX + 35 * S, UY + 41 * S, "흡기 통로", 10, "#1565c0", 700, "middle")
text(UX + 35 * S, UY + 45 * S, "(뒤층 아래)", 9, "#1565c0", 400, "middle")
text(UX + IW / 2 * S, UY + (ID + T) * S + 22, "옆·뒤로 트인 다리 사이로 공기가 들어옴", 10, "#555", 400, "middle")
text(UX + IW / 2 * S, UY + (ID + T) * S + 38, "ㄱ자(90°) USB-C 케이블 권장", 10, "#e65100", 700, "middle")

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


ROW2 = ROW1 + (IH + T + BASE) * S + 80
LX, LW = 40, 820
text(LX, ROW2, "레인 기판 (만능기판 7×9cm → L자 46×75 세로, 뒷면에 주석 도금선으로 세로 공통선)", 15, weight=700)
text(LX, ROW2 + 18, "시험 단계는 ESP32 USB 포트 하나로 전부 급전 (배터리 없음, USB 5V 유선만). 3V3_MCU와 3V3_SEN은 잇지 않음, GND만 공통", 11, "#555")
lanes = ["5V", "3V3_MCU", "3V3_SEN", "GND", "SDA", "SCL"]
by = ROW2 + 34
bh = 26 + len(lanes) * 16
rect(LX, by, LW, bh, "#c8a96a", "#8d6e63", 1.5, 4)
desc = {
    "5V": "ESP32 5V 핀(출력) + 1000µF·100nF → LM1117 VIN, ZE07 Vin",
    "3V3_MCU": "ESP32 3V3 핀 → TFT VCC (보드 LDO 800mA, 센서는 물리지 않음)",
    "3V3_SEN": "LM1117 VOUT(탭) + 470µF·100nF → SEN68(470µF), SCD41(470µF), SHT45",
    "GND": "한 점 접지: ESP32 GND 핀 근처에서 모음",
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
    ("ESP32 소켓", "왼쪽 세로 (USB 아래). USB 포트로 급전, 5V 핀 → 5V 레인, 3V3 핀 → 3V3_MCU, GPIO1/2 → SDA/SCL, "
                  "GPIO16 ← ZE07 TXD (RXD 미연결, DEC-HW-09)"),
    ("오른쪽 열", "위에서부터 1000µF(탭에 눕힘) → J_TFT → LM1117 → 470µF×3 + 10µF 탄탈 + 100nF → 커넥터. 왼쪽 위(ESP32 안테나 앞)는 비움. "
                 "LM1117 핀: 1 GND, 2 VOUT, 3 VIN, 탭 = VOUT이라 다른 금속에 닿지 않게"),
    ("J_TFT 14", "오른쪽 열 2×7, TFT 핀헤더(위)에서 짧은 선. VCC=3V3_MCU, GND, CS 10, RST 14, DC 9, MOSI 11, SCK 12, "
                 "LED 13 (LED 핀 전류 10mA 이하일 때, 크면 3V3 고정), MISO 8, T_CLK 12, T_CS 21, T_DIN 11, T_DO 8, T_IRQ 39"),
    ("J_SEN68 4", "브레이크아웃 VDD=3V3_SEN, GND, SDA, SCL + 레인 쪽 470µF (5V 금지)"),
    ("J_SCD41 4", "3V3_SEN, GND, SDA, SCL + 레인 쪽 470µF"),
    ("J_SHT45 4", "3V3_SEN, GND, SDA, SCL (칸막이와 SHT45 칸 벽의 작은 구멍으로 통과)"),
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
TX, TY = 940, ROW2
text(TX, TY, "부품 위치 (mm, x 왼→오, y 위→아래, z 앞→뒤)", 15, weight=700)
cols = [0, 120, 200, 285, 365]
for kk, h_ in enumerate(["부품", "x", "y", "z", "비고"]):
    text(TX + cols[kk], TY + 26, h_, 11, "#555", 700)
line(TX, TY + 32, TX + 830, TY + 32, "#ccc")
rows = [p for p in PARTS] + [("POCKET", "#455a64", *POCKET, "SHT45 칸", "막힌 칸: 오른쪽 벽·뒷벽·바닥 통풍구만"),
                             ("DIV", "#455a64", 0, IW, 0, IH, DIV[0], DIV[1], "칸막이", "1.5mm, 전선 구멍만 (앞층 열 차단)")]
for i, (n, c, x0, x1, y0, y1, z0, z1, lab, note) in enumerate(rows):
    y = TY + 50 + i * 18
    rect(TX - 10, y - 9, 6, 10, c)
    text(TX + cols[0], y, lab, 11, c, 700)
    text(TX + cols[1], y, f"{x0:g}–{x1:g}", 11, "#333")
    text(TX + cols[2], y, f"{y0:g}–{y1:g}", 11, "#333")
    text(TX + cols[3], y, f"{z0:g}–{z1:g}", 11, "#333")
    text(TX + cols[4], y, note, 11, "#555")
end_tab = TY + 50 + len(rows) * 18

# ---------------------------------------------------------------- 전선 표
HY = max(end_conn, end_tab) + 40
text(40, HY, "전선 (길이는 배치 기준 추정, 서비스 여유 2~3cm 포함)", 15, weight=700)
harness = [
    ("W1", "TFT ↔ J_TFT", "14", "≈5cm", "TFT 핀헤더(위, 180° 장착) → 오른쪽 열 J_TFT, 짧은 1:1 선"),
    ("W2", "기판 ↔ SEN68", "4+6", "≈6cm", "칸막이 구멍 통과 → 브레이크아웃(뒷벽 위) → SEN68 JST-GH 6핀 (1번 핀 방향 확인)"),
    ("W3", "기판 ↔ SCD41", "4", "≈8cm", "4핀 헤더에 ㄱ자 핀 또는 전선 직접 (일자 핀은 앞으로 ≈8mm 튀어나옴). 3.3V·GND는 꼬아서"),
    ("W4", "기판 ↔ ZE07-CO", "3", "≈6cm", "ZE07 핀 간격이 좁음 → 핀에 선을 직접 납땜하거나 소켓"),
    ("W5", "기판 ↔ SHT45", "4", "≈6cm", "2.54 헤더 구멍에 직접 납땜 (칸 안에 STEMMA QT 플러그 자리 없음), 칸 벽 구멍(Ø4) → 글루"),
]
for i, (a, b, c_, d, f) in enumerate(harness):
    y = HY + 26 + i * 19
    text(40, y, a, 11, "#222", 700)
    text(80, y, b, 11, "#0d47a1", 700)
    text(220, y, c_ + "가닥", 11)
    text(290, y, d, 11)
    text(350, y, f, 11, "#555")
end_h = HY + 26 + len(harness) * 19

# ---------------------------------------------------------------- 메모
NX, NY = 940, HY
notes = [
    "1. 치수는 데이터시트·판매 도면 값. 실물로 확인: ESP32 핀 줄 간격(22.86)·USB 위치, SCD41 모듈(추정 16×21),",
    "   LM1117 다리 꺾은 길이, TFT 화면 창 위치. 그 뒤 PARTS 표를 고쳐 CAD로",
    "2. 열: 앞층(ESP32·LM1117)과 뒤층(센서) 사이 칸막이. 앞층 열은 윗면 앞쪽으로(빨간 화살표),",
    "   센서 쪽은 뒷벽으로 들어와 윗면 뒤쪽으로 (파란 화살표). ESP32 모듈·안테나가 위라 Wi-Fi에도 유리",
    "3. SEN68 흡·배기구는 모두 큰 면(55.2×25.6)에 있음 → 그 면을 뒷벽에 대고 폼 개스킷으로 흡기·배기를 서로,",
    "   케이스 안과 막음. 뒷벽 구멍 흡기 56mm² 이상, 배기 148mm² 이상. 구멍이 위를 보면 안 됨(옆은 됨)",
    "   커넥터는 칸막이 쪽, 폼 위에 얹어 고정 (Sensirion 설계 가이드)",
    "3a. TFT 핀헤더는 원래 아래 짧은 변 → 180° 돌려 장착해 위로. 펌웨어 화면 회전 180°는 나중에 수정",
    "3b. ESP32 안테나가 PCB 끝에서 ≈6.2mm 튀어나옴 → 그 아래 레인 기판·캡·금속 없음 (1000µF를 오른쪽으로)",
    "4. SHT45는 오른쪽 아래 뒤 구석 막힌 칸 (오른쪽 벽·뒷벽·바닥 통풍구). 다른 온습도계와 비교해 확인",
    "5. ESP32 USB가 아래 → 받침 12mm 안에 USB 플러그 칸과 뒤로 빠지는 케이블 홈. ㄱ자 USB-C 케이블 권장.",
    "   받침이 싫으면 ESP32를 뒤집어 USB를 위로 (대신 모듈·안테나가 아래, 열원이 센서 쪽)",
    "6. 분할: 앞판(화면 창) + 몸통 + 뒷판 + 받침. 뒷판을 열면 센서 손볼 수 있게, M2.5 열압입 인서트",
    "7. 출력: PETG 또는 ASA. 앞 모서리 R10, 옆·뒤 가장자리 R5 이상 필렛",
    "8. 키가 크고 좁음(55 × 61 바닥): 넘어지지 않게 받침 바닥에 고무발, 필요하면 받침을 뒤로 5~10mm 늘림",
    "9. 전해 캡 극성(흰 띠 = −) 주의. LM1117 출력은 10µF 이상·ESR 0.3~22Ω 필요 (TI 데이터시트)",
    "   → 출력 핀 바로 옆에 10µF 탄탈 + 470µF 일반 전해 (저ESR 고분자 캡만 달지 말 것)",
]
rect(NX - 12, NY - 22, 850, 32 + len(notes) * 19, "#fff8e1", "#ffb300", 1.5, 8, 'stroke-dasharray="8 5"')
for i, s in enumerate(notes):
    text(NX, NY + i * 19 + 2, s, 11, "#222" if not s.startswith(" ") else "#444")

H_used = int(max(end_h + 30, NY + len(notes) * 19 + 30))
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

path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "case-layout-v4.svg")
with open(path, "w", encoding="utf-8", newline="\n") as f:
    f.write(old_banner(svg))
print("wrote", path)
