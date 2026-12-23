# -*- coding: utf-8 -*-
"""TFT 신호선 12가닥 색 배정 그림 (v2 손납땜, 노랑·초록·파랑 세 색만 있을 때).

실행: python docs/gen_tft_wire_colors.py  →  docs/tft-wire-colors.svg
기준: docs/wiring-harness.md T03~T14 (TFT 핀 → NodeMCU 핀, DES-HW-03 / firmware/include/pins_nodemcu32s.h)
2026-12-23 사용자 "TFT 의 전원/그라운드를 제외한 신호선을 노랑/초록/파랑으로 나누어서 표기하는 그림을 별도로 만들어줄래?"

색 배정 규칙 (아래 COLOR)
- 세 색 4가닥씩
- 같은 NodeMCU 패드로 가는 두 가닥 (SPI 공유: IO23·IO18·IO19)은 같은 색 → 섞여도 같은 곳
- TFT 핀헤더에서 이웃한 핀끼리 다른 색
- NodeMCU에서 이웃한 핀끼리 다른 색 (왼쪽 줄 32·33·25·26·27, 오른쪽 줄 19·18)
- 같은 색 안에서는 번호 라벨 (T03~T14)로 구분
T01 VCC (→ 5V 핀)·T02 GND (→ J3 7번 GND)는 이 그림에서 뺌 (세 색 밖, 다른 색 선이나 라벨)
"""
import os

Y, G, B = "#f9c80e", "#43a047", "#1e88e5"
NAME = {Y: "노랑", G: "초록", B: "파랑"}

# TFT 핀 번호, 핀 이름, 선 번호, NodeMCU 핀, 신호, 색
WIRES = [
    (3, "CS", "T03", "IO27", "TFT CS", B),
    (4, "RESET", "T04", "IO25", "TFT RST", Y),
    (5, "DC", "T05", "IO26", "TFT DC", G),
    (6, "SDI (MOSI)", "T06", "IO23", "SPI MOSI", Y),
    (7, "SCK", "T07", "IO18", "SPI SCK", G),
    (8, "LED", "T08", "IO32", "백라이트", Y),
    (9, "SDO (MISO)", "T09", "IO19", "SPI MISO", B),
    (10, "T_CLK", "T10", "IO18", "터치 SCK (공유)", G),
    (11, "T_CS", "T11", "IO33", "터치 CS", B),
    (12, "T_DIN", "T12", "IO23", "터치 MOSI (공유)", Y),
    (13, "T_DO", "T13", "IO19", "터치 MISO (공유)", B),
    (14, "T_IRQ", "T14", "IO4", "터치 IRQ", G),
]

# NodeMCU 쪽 그림 순서 (위 → 아래, 보드 줄 순서대로)
LEFT_ROW = ["IO32", "IO33", "IO25", "IO26", "IO27"]   # 왼쪽 줄 (3V3·EN·36·39·34·35 다음)
RIGHT_ROW = ["IO23", "IO19", "IO18", "IO4"]            # 오른쪽 줄 (사이 핀 생략)

W, ROW = 900, 40
TOP = 110
H = TOP + ROW * len(WIRES) + 300
out = []


def e(s):
    out.append(s)


def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def text(x, y, s, size=14, fill="#222", weight=400, anchor="start"):
    e(f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{weight}" fill="{fill}" '
      f'text-anchor="{anchor}" dominant-baseline="central">{esc(s)}</text>')


def check():
    cols = [w[5] for w in WIRES]
    assert all(cols.count(c) == 4 for c in (Y, G, B)), "세 색 4가닥씩"
    for a, b in zip(WIRES, WIRES[1:]):
        assert a[5] != b[5], f"TFT 이웃 핀 같은 색: {a[1]}·{b[1]}"
    pad = {}
    for w in WIRES:
        assert pad.setdefault(w[3], w[5]) == w[5], f"같은 패드 다른 색: {w[3]}"
    for row in (LEFT_ROW, ["IO19", "IO18"]):
        for a, b in zip(row, row[1:]):
            assert pad[a] != pad[b], f"NodeMCU 이웃 핀 같은 색: {a}·{b}"


check()
e(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
  f'font-family="Malgun Gothic, Apple SD Gothic Neo, sans-serif">')
e(f'<rect width="{W}" height="{H}" fill="#fff"/>')
text(30, 30, "TFT 신호선 12가닥 색 배정 (v2 손납땜, 노랑·초록·파랑)", 20, weight=700)
text(30, 58, "VCC·GND (T01·T02)는 뺌. 같은 색 안에서는 선 양 끝의 번호 라벨로 구분. "
     "TFT 핀 순서는 모듈 인쇄로 확인 (▲)", 13, "#555")

# 머리줄
hx = [40, 110, 250, 330, 590, 680]
for x, s in zip(hx, ["TFT 핀", "이름", "선", "", "NodeMCU", "신호"]):
    text(x, TOP - 14, s, 13, "#555", 700)

for i, (pin, name, wid, mcu, sig, col) in enumerate(WIRES):
    y = TOP + 10 + i * ROW
    e(f'<rect x="30" y="{y - 17}" width="{W - 60}" height="34" fill="{"#f7f7f7" if i % 2 else "#fff"}"/>')
    text(48, y, str(pin), 15, weight=700)
    text(110, y, name, 15)
    e(f'<rect x="242" y="{y - 12}" width="52" height="24" rx="4" fill="{col}"/>')
    text(268, y, wid, 13, "#111" if col == Y else "#fff", 700, "middle")
    e(f'<line x1="300" y1="{y}" x2="575" y2="{y}" stroke="{col}" stroke-width="7" stroke-linecap="round"/>')
    text(590, y, mcu, 15, weight=700)
    text(680, y, sig, 14, "#333")
    text(W - 48, y, NAME[col], 14, "#333", 700, "end")

# NodeMCU 패드 보기 (판1에서 납땜할 때)
by = TOP + ROW * len(WIRES) + 40
text(30, by, "NodeMCU 패드에서 보기 (안테나가 위, 보드에 인쇄된 핀 이름으로 확인)", 15, weight=700)
pad = {}
for w in WIRES:
    pad.setdefault(w[3], []).append(w)


def pad_row(x0, title, pins):
    text(x0, by + 32, title, 13, "#555", 700)
    for j, p in enumerate(pins):
        y = by + 62 + j * 34
        ws = pad[p]
        col = ws[0][5]
        e(f'<circle cx="{x0 + 10}" cy="{y}" r="9" fill="{col}" stroke="#333" stroke-width="1"/>')
        text(x0 + 28, y, p, 15, weight=700)
        ids = " + ".join(f"{w[2]} {w[1]}" for w in ws)
        text(x0 + 90, y, f"{NAME[col]}  {ids}" + ("  (두 가닥 한 패드)" if len(ws) > 1 else ""), 13, "#333")


pad_row(40, "왼쪽 줄 (위 → 아래, 34·35 다음)", LEFT_ROW)
pad_row(470, "오른쪽 줄 (위 → 아래, 사이 핀 생략)", RIGHT_ROW)
text(30, H - 22, "생성: docs/gen_tft_wire_colors.py · 기준: docs/wiring-harness.md T03~T14 · 2026-12-23", 11, "#888")
e("</svg>")

path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "tft-wire-colors.svg")
with open(path, "w", encoding="utf-8") as f:
    f.write("\n".join(out))
print("wrote", path)
