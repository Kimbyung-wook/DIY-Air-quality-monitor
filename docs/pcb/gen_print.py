"""1:1 출력 PDF (A4): 핀 줄 간격을 실물과 대 보는 종이. ⚠ 시험 배선, 주문 금지.

실행: python docs/pcb/gen_print.py   → docs/pcb/print-1to1.pdf
- 쪽 1 앞면 (앞에서 봄): 화면 14핀·4핀, NodeMCU 두 줄. 쪽 2 뒷면 (뒤에서 봄, 좌우 반전): ZE07 두 줄, 센서 자리
- 구멍은 검게, 구멍 패드는 테두리, 납땜 패드는 회색. 100 mm 자 두 개로 인쇄 배율을 확인
"""
import json
import os
import subprocess
import tempfile
from pathlib import Path

import pymupdf

HERE = Path(__file__).resolve().parent
KICAD = Path(os.environ.get("KICAD10_DIR", r"C:\Program Files\KiCad\10.0")) / "bin"
PCB = HERE / "kicad/aqmon-pcb.kicad_pcb"
OUT = HERE / "print-1to1.pdf"
FONT = r"C:\Windows\Fonts\malgun.ttf"
PT = 72 / 25.4                     # 1 mm
OX, OY = 30.0, 52.0                # 종이 위 기판 왼쪽 위 (mm)
W, H = 50.6, 86.0
NOCU = (43.7, 54.4, 50.8, 73.5)    # gen_concept.ANT_NOCU (안테나 밑 구리 금지, 2026-12-26부터 판은 직사각형)

DUMP = r'''
import json, sys, pcbnew
b = pcbnew.LoadBoard(sys.argv[1]); T = pcbnew.ToMM
def bb(q): return [T(q.GetLeft()) - 50, 140 - T(q.GetBottom()), T(q.GetRight()) - 50, 140 - T(q.GetTop())]
out = []
for f in b.GetFootprints():
    for p in f.Pads():
        a = p.GetAttribute()
        hole = bb(p.GetEffectiveHoleShape().BBox()) if a in (pcbnew.PAD_ATTRIB_PTH, pcbnew.PAD_ATTRIB_NPTH) else None
        side = "FB" if a != pcbnew.PAD_ATTRIB_SMD else ("F" if p.IsOnLayer(pcbnew.F_Cu) else "B")
        out.append(dict(r=f.GetReference(), n=p.GetNumber(), s=side, box=bb(p.GetBoundingBox()), hole=hole,
                        round=p.GetShape() in (pcbnew.PAD_SHAPE_CIRCLE, pcbnew.PAD_SHAPE_OVAL), npth=a == pcbnew.PAD_ATTRIB_NPTH))
json.dump(out, open(sys.argv[2], "w", encoding="utf-8"))
'''


def pads():
    tmp = Path(tempfile.mkdtemp())
    (tmp / "d.py").write_text(DUMP, encoding="utf-8")
    subprocess.run([str(KICAD / "python.exe"), "-X", "utf8", str(tmp / "d.py"), str(PCB), str(tmp / "p.json")], check=True)
    return json.loads((tmp / "p.json").read_text(encoding="utf-8"))


def page(doc, ps, side):
    pg = doc.new_page(width=210 * PT, height=297 * PT)
    pg.insert_font(fontname="kr", fontfile=FONT)
    X = (lambda x: (OX + x) * PT) if side == "F" else (lambda x: (OX + W - x) * PT)
    Y = lambda y: (OY + H - y) * PT  # noqa: E731

    def R(b):
        x0, x1 = sorted((X(b[0]), X(b[2])))
        return pymupdf.Rect(x0, Y(b[3]), x1, Y(b[1]))

    def text(x, y, s, size=8, color=(0, 0, 0)):
        pg.insert_text((x * PT, y * PT), s, fontname="kr", fontsize=size, color=color)

    name = "앞면 (화면·NodeMCU 쪽), 앞에서 본 모습" if side == "F" else "뒷면 (센서·ZE07 쪽), 뒤에서 본 모습 (좌우 반전)"
    text(15, 14, f"AQMON PCB 1:1 출력 — {name}", 13)
    text(15, 20, "주의: 100% 크기로 인쇄 (페이지 맞춤·축소 끔). 아래 두 자가 100 mm인지 자로 먼저 확인", 9.5, (0.75, 0, 0))
    text(15, 25, "시험 배선, 주문 금지. 검은 점 = 구멍, 테두리 = 구멍 패드, 회색 = 납땜 패드. 부품을 종이 위에 놓고 핀이 구멍에 맞는지 봄", 8)
    pg.draw_polyline([(X(x), Y(y)) for x, y in ((0.2, 0), (50.8, 0), (50.8, 86), (0.2, 86), (0.2, 0))], color=(0, 0, 0), width=0.8)     # 직사각형 (2026-12-26)
    nx0, ny0, nx1, ny1 = NOCU
    pg.draw_polyline([(X(x), Y(y)) for x, y in ((nx0, ny0), (nx1, ny0), (nx1, ny1), (nx0, ny1), (nx0, ny0))], color=(0.8, 0, 0), width=0.4, dashes="[2 2] 0")
    text(min(X(nx0), X(nx1)) / PT + 0.4, Y(ny1) / PT + 3, "안테나 밑", 4.5, (0.8, 0, 0)); text(min(X(nx0), X(nx1)) / PT + 0.4, Y(ny1) / PT + 5, "구리 없음", 4.5, (0.8, 0, 0))
    for p in ps:
        if side not in p["s"]:
            continue
        r = R(p["box"])
        if p["hole"] is None:
            pg.draw_rect(r, color=(0.55, 0.55, 0.55), fill=(0.85, 0.85, 0.85), width=0.3)
            continue
        h = R(p["hole"])
        if not p["npth"]:
            (pg.draw_oval if p["round"] else pg.draw_rect)(r, color=(0, 0, 0), width=0.35)
        pg.draw_oval(h, color=(0, 0, 0), fill=(0, 0, 0), width=0) if abs(h.width - h.height) < 0.01 else pg.draw_rect(h, color=(0, 0, 0), fill=(0, 0, 0), width=0, radius=0.5)

    def dim(x, y0, y1, label, col=(0, 0.35, 0.75), right=True):
        """세로 치수선 (기판 좌표 x에서 y0 → y1)."""
        xx = X(x)
        pg.draw_line((xx, Y(y0)), (xx, Y(y1)), color=col, width=0.6)
        for y in (y0, y1):
            pg.draw_line((xx - 1.2 * PT, Y(y)), (xx + 1.2 * PT, Y(y)), color=col, width=0.6)
        tx = xx / PT + (1.5 if right else -1.5 - 0.0)
        pg.insert_text((tx * PT if right else (tx - len(label) * 1.55) * PT, (Y(y0) + Y(y1)) / 2), label, fontname="kr", fontsize=7.5, color=col)

    row = lambda r, n: next(p for p in ps if p["r"] == r and p["n"] == n)  # noqa: E731
    cy = lambda p: (p["box"][1] + p["box"][3]) / 2  # noqa: E731
    if side == "F":
        y14, y4 = cy(row("J5", "1")), cy(row("J6", "1"))
        x4 = [(p["box"][0] + p["box"][2]) / 2 for p in ps if p["r"] == "J6"]
        for d, col, lab in ((73.01, (0.8, 0, 0), "73.01 (도면)"), (73.45, (0, 0.5, 0), "73.45 (실측)")):
            y = y14 - d
            pg.draw_line((X(min(x4) - 1.8), Y(y)), (X(W + 9), Y(y)), color=col, width=0.4)
            text(X(W + 9.5) / PT, Y(y) / PT + (2.2 if d > 73.2 else -0.6), lab, 6.5, col)
        dim(W + 3, y4, y14, f"화면 14핀 ↔ 4핀 {y14 - y4:.2f} (긴 구멍 ±0.4)")
        u1 = [cy(row("U1", "1")), cy(row("U1", "38"))]
        dim(W + 9, u1[1], u1[0], f"NodeMCU 두 줄 {u1[0] - u1[1]:.2f}")
        text(X(0) / PT - 17, Y(79.5) / PT + 1, "화면 14핀 J5", 7)
        text(X(0) / PT - 17, Y(6.3) / PT + 1, "화면 4핀 J6", 7)
        text(X(0) / PT - 17, Y(53.1) / PT + 1, "NodeMCU U1", 7)
    else:
        z = [cy(row("J13", "1")), cy(row("J13", "15"))]
        dim(-3, z[1], z[0], f"ZE07 두 줄 {z[0] - z[1]:.2f} (핀 간격 2.0)")
        u1 = [cy(row("U1", "1")), cy(row("U1", "38"))]
        dim(-9, u1[1], u1[0], f"NodeMCU {u1[0] - u1[1]:.2f}")
        text(X(W) / PT - 17, Y(33.3) / PT + 1, "ZE07 J13", 7)

    # 자: 가로 100 mm (기판 아래), 세로 100 mm (왼쪽)
    y0 = OY + H + 22
    pg.draw_line((15 * PT, y0 * PT), (115 * PT, y0 * PT), color=(0, 0, 0), width=0.6)
    for i in range(101):
        t = 3 if i % 10 == 0 else 2 if i % 5 == 0 else 1.2
        pg.draw_line(((15 + i) * PT, y0 * PT), ((15 + i) * PT, (y0 - t) * PT), color=(0, 0, 0), width=0.3)
        if i % 10 == 0:
            text(15 + i - 1, y0 + 4, str(i), 6.5)
    text(118, y0 + 0.5, "100 mm (가로)", 8)
    x0 = 8
    pg.draw_line((x0 * PT, (y0 - 5) * PT), (x0 * PT, (y0 - 105) * PT), color=(0, 0, 0), width=0.6)
    for i in range(101):
        t = 3 if i % 10 == 0 else 2 if i % 5 == 0 else 1.2
        pg.draw_line((x0 * PT, (y0 - 5 - i) * PT), ((x0 + t) * PT, (y0 - 5 - i) * PT), color=(0, 0, 0), width=0.3)
    text(x0 - 1, y0 - 108, "100 mm (세로)", 7)
    notes = (["확인할 것 (layout.md §8):",
              "1. 화면: 14핀을 J5 구멍에 맞추고 4핀이 J6 긴 구멍 안 (빨강 73.01 ~ 초록 73.45 사이)에 드는지",
              "2. NodeMCU-32S: 핀 두 줄이 U1 구멍 두 줄 (22.86)에 맞는지",
              "3. 화면 좌우 어긋남: 4핀이 J6 구멍의 가로 가운데에 오는지 (어긋남 0.32 예상)"] if side == "F" else
             ["확인할 것 (layout.md §8):",
              "1. ZE07-CO: 핀 두 줄 (2.0 간격)이 J13 구멍 두 줄 (22.80)에 맞는지",
              "2. 뒤에서 본 모습이라 좌우가 반전됨. 종이를 뒤집어 비추면 앞면과 겹침"])
    for i, s in enumerate(notes):
        text(15, y0 + 12 + i * 5, s, 8.5 if i == 0 else 8)


def main():
    ps = pads()
    doc = pymupdf.open()
    page(doc, ps, "F")
    page(doc, ps, "B")
    doc.set_metadata({"title": "AQMON PCB 1:1 print (trial, do not order)"})
    doc.save(OUT)
    print("→", OUT.name)


if __name__ == "__main__":
    main()
