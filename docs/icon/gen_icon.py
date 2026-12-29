"""제품 아이콘 (SmartThings 개발자 사이트용, 투명 배경). 케이스 앞면 57 × 100 mm 비율 + 간단한 화면. 필요: Pillow"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

OUT = Path(__file__).parent
S, K = 1024, 4                 # 완성 크기, 확대해 그린 뒤 줄임
mm = 9.6 * K                   # 1 mm
im = Image.new("RGBA", (S * K, S * K), (0, 0, 0, 0))
d = ImageDraw.Draw(im)
X0, Y0 = (S * K - 57 * mm) / 2, (S * K - 100 * mm) / 2
box = lambda x, y, w, h: (X0 + x * mm, Y0 + y * mm, X0 + (x + w) * mm, Y0 + (y + h) * mm)
rr = lambda b, r, c: d.rounded_rectangle(b, r * mm, fill=c)
font = lambda h: ImageFont.truetype("C:/Windows/Fonts/arialbd.ttf", int(h * mm))
EDGE, BODY, GLASS, GREEN, WHITE = "#b9bdc3", "#f1f2f4", "#14171a", "#58d05c", "#ffffff"

for x in (5, 40):              # 받침 다리
    rr(box(x, 88, 12, 12), 2, EDGE)
rr(box(0, 0, 57, 95), 6, EDGE)
rr(box(1.1, 1.1, 54.8, 92.8), 5, BODY)
rr(box(6, 10, 45, 74), 3, GLASS)
for i, (name, val) in enumerate((("CO2", "612"), ("PM", "5"), ("VOC", "102"))):
    y = 15 + i * 22.5
    rr(box(9.5, y + 3.75, 16.5, 11.5), 5.75, GREEN)
    d.text((X0 + 17.75 * mm, Y0 + (y + 9.5) * mm), name, font=font(5.7), fill=GLASS, anchor="mm")
    d.text((X0 + 47.8 * mm, Y0 + (y + 9.5) * mm), val, font=font(12), fill=WHITE, anchor="rm")
for s in (1024, 512, 256):
    im.resize((s, s), Image.LANCZOS).save(OUT / f"aqmon-icon-{s}.png", optimize=True)
