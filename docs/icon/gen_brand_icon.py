"""브랜드 아이콘 (SmartThings 개발자 사이트용, 240 × 240 이상, 투명 배경): 푸른 원 + 흰 BW. 필요: Pillow"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

OUT = Path(__file__).parent
N = 4096                       # 크게 그린 뒤 줄임
im = Image.new("RGBA", (N, N), (0, 0, 0, 0))
d = ImageDraw.Draw(im)
m = N // 64
d.ellipse((m, m, N - m, N - m), fill="#1f6fe5")
f = ImageFont.truetype("C:/Windows/Fonts/arialbd.ttf", int(N * 0.42))
l, t, r, b = d.textbbox((0, 0), "BW", font=f)
d.text(((N - l - r) / 2, (N - t - b) / 2), "BW", font=f, fill="#ffffff")
for s in (1024, 512, 240):
    im.resize((s, s), Image.LANCZOS).save(OUT / f"bw-brand-{s}.png", optimize=True)
