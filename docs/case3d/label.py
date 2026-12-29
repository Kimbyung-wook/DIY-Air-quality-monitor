"""그림에 한글 설명 (PIL). 실행: render.py 다음에 시스템 파이썬으로 python docs/case3d/label.py → layout-*.png"""
import math
import pathlib

from PIL import Image, ImageDraw, ImageFont

D = pathlib.Path(__file__).parent
F = lambda s, b=False: ImageFont.truetype("C:/Windows/Fonts/malgunbd.ttf" if b else "C:/Windows/Fonts/malgun.ttf", s)
BLUE, RED, INK = "#1565c0", "#d84315", "#222222"


def arrow(d, a, b, c, w=7):
    d.line([a, b], fill=c, width=w)
    t = math.atan2(b[1] - a[1], b[0] - a[0])
    d.polygon([b, *[(b[0] - 24 * math.cos(t + s), b[1] - 24 * math.sin(t + s)) for s in (-.45, .45)]], fill=c)


def section():
    k = 1500 / 120
    W, H = 2300, 1700
    im = Image.new("RGB", (W, H), "white")
    d = ImageDraw.Draw(im)
    d.text((40, 24), "옆 단면: 앞은 열이 나는 칸, 뒤는 센서 칸", font=F(46, True), fill=INK)
    for i, (n, t) in enumerate((("v-cut-sen68", "오른쪽 줄 (SEN68)"), ("v-cut-left", "왼쪽 줄 (SCD41 · ZE07 · SHT45)"))):
        ox, oy = 80 + i * 1150, 150
        im.paste(Image.open(D / "out" / f"{n}.png").convert("RGB"), (ox, oy))
        d.text((ox + 250, 100), t, font=F(34, True), fill=INK)
        P = lambda z, y: (ox + 500 + (-z + 22) * k, oy + 750 - (y - 40) * k)      # 케이스 (Z, Y) → 그림
        for z in (8,):
            arrow(d, P(z, -19), P(z, -7), BLUE)
            arrow(d, P(z, 90), P(z, 97.5), RED)
        if i == 0:
            arrow(d, P(35, -19), P(35, -7), BLUE)
            arrow(d, P(34, 90), P(34, 97.5), RED)
            arrow(d, P(66, 7), P(52, 7), BLUE)
            arrow(d, P(49, 43), P(65, 43), RED)
            L = [("공기 들어감", (68, 13), BLUE), ("팬으로 나감", (68, 49), RED), ("무늬 (벽에서 3)", (68, 27), INK), ("PCB", (21, 71), "#ffffff")]
        else:
            for y in (75, 44.7, 13.6):
                arrow(d, P(66, y), P(53, y), BLUE)
            L = [("SCD41", (69, 81), INK), ("ZE07", (69, 51), INK), ("SHT45", (69, 20), INK)]
        for s, (z, y), c in L:
            d.text(P(z, y), s, font=F(30, True), fill=c)
        d.text(P(-8, 45), "화면", font=F(30, True), fill=INK)
    d.text((40, 1640), "파랑 = 들어가는 공기, 빨강 = 나가는 공기. PCB와 둘레 턱이 두 칸을 나눠 화면과 전원의 열이 센서로 덜 감", font=F(30), fill=INK)
    im.save(D / "layout-section.png")


def outside():
    im = Image.new("RGB", (2300, 1400), "white")
    d = ImageDraw.Draw(im)
    for i, n in enumerate(("v-front", "v-back")):
        a = Image.open(D / "out" / f"{n}.png").convert("RGB").resize((1115, 1200))
        im.paste(a, (20 + i * 1140, 130))
    d.text((40, 24), "3D 프린터 케이스 배치안 (PCB판)", font=F(46, True), fill=INK)
    d.text((40, 1330), "앞: 터치 되는 곳만 보임. 왼쪽 옆 = USB-C, 위 양쪽 = 터치펜.   뒤: 센서마다 구멍을 따로, 초록 = 따로 뽑는 무늬 조각", font=F(30), fill=INK)
    im.save(D / "layout-outside.png")


def explode():
    a = Image.open(D / "out" / "v-explode.png").convert("RGB")
    im = Image.new("RGB", (2000, 1400), "white")
    im.paste(a, (0, 100))
    ImageDraw.Draw(im).text((40, 24), "펼친 모습: 뒤 껍데기 + 센서 | PCB + ZE07 | 화면 + 앞 껍데기", font=F(42, True), fill=INK)
    im.save(D / "layout-explode.png")


def back():
    im = Image.new("RGB", (2300, 1450), "white")
    d = ImageDraw.Draw(im)
    d.text((40, 24), "뒷면은 평면, 무늬는 따로 뽑아 붙이는 조각 (초록)", font=F(46, True), fill=INK)
    for i, n in enumerate(("v-plain", "v-back0")):
        im.paste(Image.open(D / "out" / f"{n}.png").convert("RGB").resize((1115, 1200)), (20 + i * 1140, 120))
    d.text((40, 1360), "왼쪽: 조각 없이 (얕은 홈만). 오른쪽: 조각을 붙임, 벽에서 3 mm 떠서 공기가 통함", font=F(30), fill=INK)
    im.save(D / "layout-back.png")


def printing():
    a = Image.open(D / "out" / "v-print.png").convert("RGB")
    im = Image.new("RGB", (2000, 1360), "white")
    im.paste(a, (0, 90))
    d = ImageDraw.Draw(im)
    d.text((40, 24), "출력할 때 놓는 모습: 앞면과 뒷면이 바닥", font=F(42, True), fill=INK)
    d.text((40, 1300), "왼쪽 앞 껍데기 (앞면이 아래) · 가운데 뒤 껍데기 (뒷면이 아래) · 오른쪽 무늬 조각", font=F(30), fill=INK)
    im.save(D / "layout-print.png")


printing(); back(); section(); outside(); explode()
