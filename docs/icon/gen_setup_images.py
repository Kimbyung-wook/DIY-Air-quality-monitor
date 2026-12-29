"""기기 추가 안내 그림 3장 (SmartThings Setup & Support Profile, 1440 × 936): prepare 전원 연결 · discover 찾기 · confirm 완료.
글자 없음 (앱 언어와 무관). 제품 그림은 aqmon-icon-1024.png (gen_icon.py). 필요: Pillow"""
from pathlib import Path
from PIL import Image, ImageDraw

OUT = Path(__file__).parent
W, H, K = 1440, 936, 2
BG, BLUE, GREEN, DARK, GRAY, LIGHT = "#eef3fb", "#1f6fe5", "#34b44a", "#2b3038", "#9aa3af", "#ffffff"
dev = Image.open(OUT / "aqmon-icon-1024.png")
dev = dev.crop(dev.getbbox())


def canvas():
    im = Image.new("RGB", (W * K, H * K), BG)
    return im, ImageDraw.Draw(im)


def device(im, cx, cy, h):
    h *= K
    q = dev.resize((round(dev.width * h / dev.height), h), Image.LANCZOS)
    im.paste(q, (round(cx * K - q.width / 2), round(cy * K - h / 2)), q)


def rr(d, x, y, w, h, r, c):
    d.rounded_rectangle((x * K, y * K, (x + w) * K, (y + h) * K), r * K, fill=c)


def line(d, pts, w, c):
    pts = [(x * K, y * K) for x, y in pts]
    d.line(pts, fill=c, width=w * K, joint="curve")
    for x, y in pts:
        d.ellipse((x - w * K / 2, y - w * K / 2, x + w * K / 2, y + w * K / 2), fill=c)


def save(im, name):
    im.resize((W, H), Image.LANCZOS).save(OUT / f"setup-{name}.png", optimize=True)


# 준비: USB 전원 어댑터 연결 (USB-C는 앞에서 볼 때 왼쪽)
im, d = canvas()
line(d, [(440, 560), (750, 560)], 14, DARK)
rr(d, 725, 543, 60, 34, 8, DARK)
for y in (505, 595):
    rr(d, 165, y, 60, 20, 8, GRAY)
rr(d, 215, 440, 210, 240, 34, LIGHT)
rr(d, 415, 540, 34, 40, 8, GRAY)
b = [(335, 485), (285, 570), (325, 570), (305, 635), (357, 545), (317, 545)]
d.polygon([(x * K, y * K) for x, y in b], fill=BLUE)
device(im, 960, 468, 640)
save(im, "prepare")

# 찾기: 휴대전화가 기기를 찾음
im, d = canvas()
for r in (330, 250, 170):
    d.arc(((470 - r) * K, (468 - r) * K, (470 + r) * K, (468 + r) * K), -38, 38, fill=BLUE, width=20 * K)
rr(d, 250, 198, 270, 540, 40, DARK)
rr(d, 264, 212, 242, 512, 28, LIGHT)
d.ellipse((315 * K, 385 * K, 435 * K, 505 * K), outline=BLUE, width=18 * K)
line(d, [(422, 492), (465, 535)], 20, BLUE)
device(im, 1050, 468, 640)
save(im, "discover")

# 확인: 연결 완료
im, d = canvas()
device(im, 720, 468, 640)
d.ellipse((826 * K, 636 * K, 1046 * K, 856 * K), fill=BG)
d.ellipse((840 * K, 650 * K, 1032 * K, 842 * K), fill=GREEN)
line(d, [(892, 748), (924, 780), (982, 716)], 22, LIGHT)
save(im, "confirm")
