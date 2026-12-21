"""배선 그림 (층별 2D + 인쇄가 보이는 3D). ⚠ 시험 배선, 주문 금지.

실행: python docs/pcb/render_routing.py [보드.kicad_pcb]   (기본 kicad/aqmon-pcb.kicad_pcb)
→ routing-front.png · routing-back.png (구리 층 하나씩, 뒷면은 뒤에서 본 모습), board-3d-front.png · board-3d-back.png (KiCad 3D)
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

import pymupdf
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
KICAD = Path(os.environ.get("KICAD10_DIR", r"C:\Program Files\KiCad\10.0")) / "bin"
PCB = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / "kicad/aqmon-pcb.kicad_pcb"
FONT = r"C:\Windows\Fonts\malgunbd.ttf"


def title(png, lines):
    im = Image.open(png).convert("RGB")
    f = ImageFont.truetype(FONT, max(22, im.width // 45))
    top = int(f.size * 1.5 * len(lines) + f.size)
    out = Image.new("RGB", (im.width, im.height + top), "white")
    out.paste(im, (0, top))
    d = ImageDraw.Draw(out)
    for i, t in enumerate(lines):
        d.text((f.size // 2, f.size // 2 + i * f.size * 1.5), t, font=f, fill="black" if i == 0 else "#444")
    out.save(png)


def main():
    tmp = Path(tempfile.mkdtemp())
    for s, nm, txt in (("F", "front", "앞면 (화면·NodeMCU 쪽), 앞에서 본 모습"), ("B", "back", "뒷면 (센서 쪽), 뒤에서 본 모습 (좌우 반전)")):
        svg = tmp / f"{s}.svg"
        subprocess.run([str(KICAD / "kicad-cli.exe"), "pcb", "export", "svg", "--mode-single", "--page-size-mode", "2", "--exclude-drawing-sheet",
                        *(["--mirror"] if s == "B" else []), "-l", f"{s}.Cu,{s}.SilkS,Edge.Cuts", "-o", str(svg), str(PCB)], check=True, capture_output=True)
        png = HERE / f"routing-{nm}.png"
        pymupdf.open(svg)[0].get_pixmap(dpi=330).save(png)
        title(png, [f"배선 {txt}", "시험 배선, 주문 금지. 구리 층 하나와 인쇄만 그림 (GND 판 포함)"])
    for side, nm in (("top", "front"), ("bottom", "back")):
        png = HERE / f"board-3d-{nm}.png"
        subprocess.run([str(KICAD / "kicad-cli.exe"), "pcb", "render", "--side", side, "--quality", "high", "--width", "1500", "--height", "2400",
                        "--background", "opaque", "--floor", "-o", str(png), str(PCB)], check=True, capture_output=True)
        title(png, [f"3D {'앞면' if side == 'top' else '뒷면'} (KiCad 렌더, 인쇄 확인용)", "시험 배선, 주문 금지. 부품 모형이 없는 자리는 패드만 보임"])
    print("그림 4장")


if __name__ == "__main__":
    main()
