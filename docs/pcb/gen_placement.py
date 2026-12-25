"""배치 검토 그림. 실행: python docs/pcb/gen_placement.py  →  docs/pcb/placement-{front,back}.png, placement-raw-{front,back}.png

- 부품 자리는 kicad/aqmon-pcb.kicad_pcb에서 읽음 (먼저 kicad/gen_pcb.py). 채운 색 = 기본 변형 ALT_BO에서 다는지
- 모듈·센서 외곽 (점선)은 gen_concept.py (어림 포함). raw = KiCad 그대로, 인쇄 글자 없이
"""
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
KICAD = Path(os.environ.get("KICAD10_DIR", r"C:\Program Files\KiCad\10.0")) / "bin"
PCB = HERE / "kicad/aqmon-pcb.kicad_pcb"
EXTRACT = r'''
import json, sys, pcbnew
T = pcbnew.ToMM
bb = lambda q: [round(T(q.GetLeft()) - 50, 3), round(140 - T(q.GetBottom()), 3), round(T(q.GetRight()) - 50, 3), round(140 - T(q.GetTop()), 3)]
out = []
for f in pcbnew.LoadBoard(sys.argv[1]).GetFootprints():
    s = "F" if f.GetLayer() == pcbnew.F_Cu else "B"
    cy = [bb(i.GetBoundingBox()) for i in f.GraphicalItems() if i.GetLayer() == (pcbnew.F_CrtYd if s == "F" else pcbnew.B_CrtYd)]
    pads = [dict(n=p.GetNumber(), b=bb(p.GetBoundingBox()), h=[T(p.GetDrillSize().x), T(p.GetDrillSize().y)], np=p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH,
                 rot=p.GetOrientationDegrees(), c=p.GetShape() == pcbnew.PAD_SHAPE_CIRCLE, m=p.IsOnLayer(pcbnew.F_Mask) or p.IsOnLayer(pcbnew.B_Mask)) for p in f.Pads()]
    out.append(dict(r=f.GetReference(), s=s, dnp=f.IsDNP(), cy=cy, pads=pads))
open(sys.argv[2], "w", encoding="utf-8").write(json.dumps(out))
'''
# 이름: 부품 → (글자, 자리). 자리: 글자 방향 L·R = 그림 바깥 왼쪽·오른쪽 (이어진 선), B = 부품 바로 아래, I = 부품 안
FRONT = {
    "J5": ("화면 14핀 소켓", "I"), "J6": ("화면 받침 4핀 소켓 (긴 구멍, 위아래 ±0.4)", "B"), "U1": ("NodeMCU 소켓 (19핀 × 2줄)", None),
    "U2": ("레귤레이터 A|SEN6x용", "I"), "U3": ("레귤레이터 B|SHT45용", "I"), "U4": ("레귤레이터 C|SCD41용", "I"),
    "C9": ("470µF|레일 A", "I"), "C10": ("470µF|레일 B", "I"), "C11": ("470µF|레일 C", "I"),
    "C2": ("1000µF (5V)|눕혀서 케이블 타이로 고정", "I"), "C1": ("5V 캡 470µF SMD|(1000µF 대신 쓸 때)", "I"),
    "C5": ("레귤레이터를 칩으로|바꿀 때 쓰는 캡 여섯 곳|(모듈과 같이 안 달음)", "R"), "C12": ("전압 측정용|100nF 두 곳", "L"),
    "R9": ("100k · 5V 위", "B"), "R11": ("100k · 5V 아래", "B"), "R12": ("100k · 3.3V 위", "B"), "R13": ("100k · 3.3V 아래", "B"),
    "R1": ("5V 잇기", "B"), "R2": ("레일 A 출력", "B"), "R3": ("레일 B 출력", "B"), "R4": ("레일 C 출력", "B"),
    "R5": ("레일 A–B 잇기", "B"), "R6": ("레일 B–C 잇기", "B"), "R7": ("화면 SCK", "B"), "R8": ("화면 MOSI", "B"),
    "R18": ("SDA 풀업 ①", "B"), "R19": ("SCL 풀업 ①", "B"), "R20": ("SDA 풀업 ②", "B"), "R21": ("SCL 풀업 ②", "B"),
    "Q1": ("백라이트 트랜지스터", "L"), "R25": ("백라이트 10k", "L"), "JP1": ("백라이트 직결 패턴", "L"),
    "C17": ("SEN68용 100nF", "R"),
    "JP18": ("3.3V 예비 A·B·C|(NodeMCU 3.3V로 잇기)", "R"), "TP1": ("5V 입력 패드", "L"),
    "J1": ("시험 구멍|EN·GND·BOOT·|IO14·SDA·SCL|(아래부터)", "L"), "J2": ("시험 구멍 GND", "R"), "J3": ("시험 구멍 3.3V|C·B·A·MCU|(아래부터)", "R"), "J4": ("시험 구멍 5V", "R"),
}
BACK = {
    "J13": ("ZE07-CO 소켓 (2줄)", None), "J10": ("SEN68 커넥터 (GH 6핀)", "R"), "J9": ("SCD41 보드 커넥터 (QT3)", "L"), "J8": ("SHT45 보드 커넥터 (QT2)", "B"),
    "J7": ("SGP40 보드|커넥터 (QT1)", "R"), "J14": ("ZE08 커넥터 (7핀)", "R"), "J11": ("SCD41 모듈용 4핀 소켓", "L"),
    "U6": ("SCD41 칩", "I"), "U5": ("SHT45 칩", "R"), "U7": ("SGP40 칩", "L"),
    "JP6": ("바꿈: QT3 SDA·SCL", "L"), "JP8": ("바꿈: GH SDA·SCL", "R"), "JP4": ("바꿈: QT2 SDA·SCL", "L"), "JP2": ("바꿈: QT1 SDA·SCL", "L"),
    "JP10": ("바꿈: 모듈 소켓 SDA·SCL", "L"), "JP14": ("바꿈: ZE07 TX·RX", "R"), "JP15": ("바꿈: ZE08 TX·RX", "R"),
    "R35": ("SCD41 칩용 0Ω 세 곳", "L"), "C20": ("SCD41 칩용 10µF", "L"), "C19": ("SCD41 칩용 100nF", "L"), "R30": ("모듈 전원 순서 0Ω 네 곳|(둘만 골라 달기)", "L"),
    "C18": ("SHT45 칩용 100nF", "R"), "R33": ("SHT45 칩용 0Ω 세 곳", "R"), "R38": ("SGP40용 4.7Ω", "L"), "C22": ("SGP40용 1µF 두 곳", "L"),
    "TP7": ("시험 패드 11개|(화면 신호, ZE07·ZE08 수신)", "L"),
}


def run():
    tmp = Path(tempfile.mkdtemp())
    (tmp / "x.py").write_text(EXTRACT, encoding="utf-8")
    subprocess.run([str(KICAD / "python.exe"), "-X", "utf8", str(tmp / "x.py"), str(PCB), str(tmp / "b.json")], check=True)
    subprocess.run([str(KICAD / "python.exe"), "-X", "utf8", str(HERE / "kicad/check_layout.py"), "--json", str(tmp / "s.json")], capture_output=True)
    parts, S = (json.loads((tmp / f"{n}.json").read_text(encoding="utf-8")) for n in "bs")
    for p in parts:         # 외곽선 (courtyard, 여유가 들어 실제보다 큼) 대신 실물: 몸체와 패드를 싼 상자
        q = [(w, a[1:] if a[0] == "상자" else [a[1] - a[3], a[2] - a[3], a[1] + a[3], a[2] + a[3]]) for w, a in S.get(p["r"], {}).get(p["s"], [])]
        body = [a for w, a in q if w == "몸체"]
        if p["r"] in ("U1", "J13"):
            p["cy"] = body
        elif p["r"] in ("C2", "C9", "C10", "C11"):
            p["cy"] = body
        elif q:
            p["cy"] = [a for w, a in q if w != "타이"]
    return tmp, parts


def raw(tmp):
    import pymupdf
    p = tmp / "plain.kicad_pcb"
    subprocess.run([str(KICAD / "python.exe"), "-X", "utf8", str(HERE / "kicad/gen_pcb.py"), str(p), "--plain"], check=True, capture_output=True)
    for s, nm in (("F", "front"), ("B", "back")):
        svg = tmp / f"{s}.svg"
        subprocess.run([str(KICAD / "kicad-cli.exe"), "pcb", "export", "svg", "--mode-single", "--page-size-mode", "2", "--exclude-drawing-sheet", *(["--mirror"] if s == "B" else []),
                        "-l", f"{s}.Cu,{s}.Mask,{s}.SilkS,{s}.CrtYd,Edge.Cuts", "-o", str(svg), str(p)], check=True, capture_output=True)
        pymupdf.open(svg)[0].get_pixmap(dpi=380).save(HERE / f"placement-raw-{nm}.png")


def draw(side, parts):
    from PIL import Image, ImageDraw, ImageFont
    sys.path.insert(0, str(HERE))
    import gen_concept as g
    k, ML, MR, MT, MB = 26, 560, 560, 190, 330
    W, H = int(51 * k + ML + MR), int(86 * k + MT + MB)
    im = Image.new("RGB", (W, H), "white")
    d = ImageDraw.Draw(im)
    font = lambda s, b=True: ImageFont.truetype("malgunbd.ttf" if b else "malgun.ttf", s)  # noqa: E731
    X = (lambda x: ML + x * k) if side == "F" else (lambda x: ML + (51 - x) * k)
    Y = lambda y: MT + (86 - y) * k  # noqa: E731

    def R(b):
        a, c = sorted((X(b[0]), X(b[2])))
        return [a, Y(b[3]), c, Y(b[1])]

    FILL = {"on": "#a9dcb0", "off": "#e3e3e3", "cu": "#bcd9f5", "test": "#ffe9a8"}
    EDGE = {"on": "#1f7a33", "off": "#8a8a8a", "cu": "#2f6fae", "test": "#b08400"}

    def kind(p):
        r = p["r"]
        if r.startswith("JP") or r in ("R1", "R2", "R3", "R4", "R7", "R8"):
            return "cu"
        if r.startswith("TP") or r in ("J1", "J2", "J3", "J4"):
            return "test"
        return "off" if p["dnp"] else "on"

    def dashed(b, col, w=4, dash=16):
        x0, y0, x1, y1 = R(b)
        for a0, a1, f in ((x0, x1, lambda t: (t, y0)), (x0, x1, lambda t: (t, y1)), (y0, y1, lambda t: (x0, t)), (y0, y1, lambda t: (x1, t))):
            t = a0
            while t < a1:
                d.line([f(t), f(min(t + dash, a1))], fill=col, width=w)
                t += dash * 1.7

    used = []

    def text(x, y, s, f, col="black", anchor="mm", bg="white", log=True):
        ls = s.split("|")
        h = f.size * 1.22
        for i, t in enumerate(ls):
            yy = y + (i - (len(ls) - 1) / 2) * h
            bx = d.textbbox((x, yy), t, font=f, anchor=anchor)
            if bg:
                d.rectangle([bx[0] - 3, bx[1] - 1, bx[2] + 3, bx[3] + 1], fill=bg)
            d.text((x, yy), t, font=f, fill=col, anchor=anchor)
            if log:
                for q, o in used:
                    if min(bx[2], q[2]) - max(bx[0], q[0]) > 1 and min(bx[3], q[3]) - max(bx[1], q[1]) > 1:
                        print(f"글자 겹침 ({side}): {t} × {o}")
                used.append((bx, t))

    d.rectangle(R((0.2, 0, 50.8, 86)), fill="#fbfbf7", outline="black", width=4)
    for n, x, y, w, h in g.KEEP:
        b = R((x, y, x + w, y + h))
        d.rectangle(b, fill="#eadfd2")
        text((b[0] + b[2]) / 2, (b[1] + b[3]) / 2, "격벽" if w > 5 else "격|벽", font(22), "#7a5c3a", bg=None)
    me = [p for p in parts if p["s"] == side and not p["r"].startswith("H")]
    by = {p["r"]: p for p in me}
    for p in me:
        kd = kind(p)
        cy = p["cy"] if p["r"] in ("U1", "J13") else [[min(q[0] for q in p["cy"]), min(q[1] for q in p["cy"]), max(q[2] for q in p["cy"]), max(q[3] for q in p["cy"])]]
        for c in cy:
            (d.ellipse if p["r"] in ("C9", "C10", "C11") or p["r"].startswith("TP") else d.rectangle)(R(c), fill=FILL[kd], outline=EDGE[kd], width=3)
    for p in parts:
        for q in p["pads"]:
            b = R(q["b"])
            cx, cy = (b[0] + b[2]) / 2, (b[1] + b[3]) / 2
            if q["h"][0]:
                if q["np"]:
                    w, h = q["h"][0] * k, q["h"][1] * k
                    if abs(w - h) < 1:
                        d.ellipse([cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2], fill="#444")
                    else:       # 기울어진 긴 구멍
                        import math
                        a = math.radians(q["rot"]) * (1 if side == "F" else -1)
                        u = (w - h) / 2
                        pt = [(cx + s * u * math.cos(a), cy - s * u * math.sin(a)) for s in (-1, 1)]
                        d.line(pt, fill="#444", width=int(h))
                        for x, y in pt:
                            d.ellipse([x - h / 2, y - h / 2, x + h / 2, y + h / 2], fill="#444")
                    continue
                mine = p["s"] == side
                d.rounded_rectangle(b, radius=(b[2] - b[0]) / 2 if q["c"] else 8, fill="#c99a2e" if mine else "#e8d9b0")
                w, h = (q["h"][0], q["h"][1])
                if round(q["rot"]) % 180 == 90:
                    w, h = h, w
                d.rounded_rectangle([cx - w * k / 2, cy - h * k / 2, cx + w * k / 2, cy + h * k / 2], radius=min(w, h) * k / 2, fill="white")
            elif p["s"] == side and q["m"]:
                d.rounded_rectangle(b, radius=5, fill="#c99a2e")
    if side == "F":         # 모듈 HW-764 몸체: 칩용 캡 위를 덮음
        for b in g.MODL_BOX:
            dashed(b, "#1f7a33", 4, 10)
    for r in ("R1", "R2", "R3", "R4", "R7", "R8"):
        if r in by:
            q = [z["b"] for z in by[r]["pads"]]
            y = (q[0][1] + q[0][3]) / 2
            x0, x1 = sorted((z[0] + z[2]) / 2 for z in q)
            d.rectangle(R((x0 + .7, y - .2, x1 - .7, y + .2)), fill="#2f6fae")
    # 모듈 외곽
    bx = lambda t: (t[1], t[2], t[1] + t[3], t[2] + t[4])  # noqa: E731
    if side == "F":
        scr = (g.TFT_R - g.TFT_PCB_W, g.TFT_TOP - 77, g.TFT_R, g.TFT_TOP)
        dashed(scr, "#c0392b"), dashed((g.MOD_XY[0], g.MOD_XY[1], g.MOD_XY[0] + g.MOD_W, g.MOD_XY[1] + g.MOD_H), "#6c3fa0")
        text(X(12), Y(81.55), "화면 기판 외곽 (앞쪽에 떠 있음)", font(24), "#c0392b")
        text(X(33.2), Y(68.8), "NodeMCU-32S|(소켓에 꽂음, 밑에 부품 있음)", font(30), "#6c3fa0")
        text(X(8.6), Y(58.4), "USB-C ←|왼쪽 옆벽", font(28), "#6c3fa0")
        text(X(47.2), Y(71.8), "안테나", font(28), "#6c3fa0")
    else:
        dashed(bx(("", *g.SEN_AREA)), "#c0392b")
        text(X(36.5), Y(10.3), "SEN68|(뒷벽에 붙음, PCB와 3.2 떨어짐)", font(30), "#c0392b")
        z = g.ZE07
        dashed(bx(z), "#6c3fa0"), text(X(8.0), Y(46.5), "ZE07-CO|(소켓에 꽂음)", font(30), "#6c3fa0")
        dashed(bx(g.STACK_BO), "#0b7285"), text(X(9.2), Y(6.5), "SHT45 보드|(뒷벽에 붙음,|볼트 구멍은 선택)", font(26), "#0b7285"),
        dashed(bx(g.SIDE_BO), "#0b7285"), text(X(22.9), Y(30.5), "SEN6x|(세움)", font(22), "#0b7285")
        dashed((g.AD_SCD[0], g.AD_SCD[1], g.AD_SCD[0] + g.AD_SCD[2], g.AD_SCD[1] + g.AD_SCD[3]), "#b35c00")
        text(X(15.5), Y(80.8), "SCD41 보드 / ZE08|(볼트, 같은 자리)", font(26), "#b35c00")
        dashed((g.ZE08_XY[0], g.ZE08_XY[1], g.ZE08_XY[0] + g.ZE08_W, g.ZE08_XY[1] + g.ZE08_H), "#b35c00", 3)
    dashed(g.ANT, "#d6336c", 5, 10)     # 안 B 검토: 안테나 칸, 5 띄운 칸
    dashed((g.ANT[0] - 5, g.ANT[1] - 5, g.PCB_X[1], g.ANT[3] + 5), "#f783ac", 2, 6)
    text(X((g.ANT[0] + g.PCB_X[1]) / 2), Y(g.ANT[3] + 1.6), "안테나", font(26), "#d6336c")
    # 이름
    out = {"L": [], "R": []}
    for r, (s, where) in (FRONT if side == "F" else BACK).items():
        p = by[r]
        c = p["cy"]
        b = R((min(q[0] for q in c), min(q[1] for q in c), max(q[2] for q in c), max(q[3] for q in c)))
        cx, cy, col = (b[0] + b[2]) / 2, (b[1] + b[3]) / 2, {"on": "#14561f", "off": "#555", "cu": "#1d4f80", "test": "#7a5c00"}[kind(p)]
        if where == "I":
            big = r in ("C2", "C1", "U6")
            text(cx, {"U": cy - 22 if r != "U6" else cy, "J": b[1] - 22}.get(r[0], cy + (88 if r == "C1" else 0)) + (44 if r in ("C9", "C10", "C11") else 0), s, font(30 if big else 25), col, bg=FILL[kind(p)] if r[0] != "J" else "white")
        elif where == "B":
            text(cx, b[3] + 13 + 12 * s.count("|"), s, font(23), col)
        elif where in ("L", "R"):
            out[where].append((cy, b, s, col, r))
    f = font(30)
    for w, its in out.items():
        its.sort(key=lambda t: t[0])
        ys, hs = [], []
        for cy, b, s, *_ in its:        # 위에서 아래로 밀고, 다시 위로 당김
            h = 38 * (s.count("|") + 1) + 14
            y = max(cy, ys[-1] + hs[-1] / 2 + h / 2 if ys else 0)
            ys.append(y), hs.append(h)
        lim = MT + 86 * k + 20
        for i in range(len(ys) - 1, -1, -1):
            ys[i] = min(ys[i], lim - hs[i] / 2 if i == len(ys) - 1 else ys[i + 1] - hs[i + 1] / 2 - hs[i] / 2)
        for (cy, b, s, col, r), y in zip(its, ys):
            xt, xe, xb = (ML - 60, ML - 22, b[0]) if w == "L" else (W - MR + 60, W - MR + 22, b[2])
            d.line([(xb, cy), (xe, y), (xt, y)], fill=col, width=3)
            d.ellipse([xb - 5, cy - 5, xb + 5, cy + 5], fill=col)
            text(xt - 6 if w == "L" else xt + 6, y, s, f, col, "rm" if w == "L" else "lm")
    # 제목·범례
    t = ("앞면 (화면 쪽에서 본 그림)", "왼쪽 = 기기를 앞에서 볼 때 왼쪽 (USB-C 쪽)") if side == "F" else ("뒷면 (뒷벽 쪽에서 본 그림)", "좌우가 앞면과 반대. 오른쪽 = 기기를 앞에서 볼 때 왼쪽 (USB-C 쪽)")
    text(40, 60, "PCB 배치도: " + t[0], font(48), anchor="lm")
    text(40, 125, t[1] + " · 배선 전 시험 배치, 주문 금지", font(30, False), "#333", anchor="lm")
    y = H - MB + 75
    for i, (kd, s) in enumerate((("on", "기본으로 다는 것"), ("off", "비우는 자리 (평소 안 다는 곳)"), ("cu", "부품 없음: 패턴 (고칠 때 자르거나 이음)"), ("test", "시험 구멍·패드 (부품 없음)"))):
        x = 60 + (i % 2) * 900
        yy = y + (i // 2) * 60
        d.rectangle([x, yy - 18, x + 56, yy + 18], fill=FILL[kd], outline=EDGE[kd], width=3)
        text(x + 72, yy, s, f, anchor="lm")
    yy = y + 120
    d.line([(60, yy), (76, yy)], fill="#c0392b", width=4), d.line([(86, yy), (102, yy)], fill="#c0392b", width=4)
    text(132, yy, "점선 = PCB에서 떨어져 있는 모듈·센서의 외곽 (초록 = 레귤레이터 모듈) · 검은 동그라미 = 볼트·타이 구멍 · 옅은 노랑 = 반대면 부품의 구멍", font(28, False), anchor="lm")
    text(60, yy + 55, f"PCB 50.6 × 86 mm · 기준 구성: SEN68 + SCD41 보드 + SHT45 보드 + ZE07 (ALT_BO) · 저항은 앞면에 세움 · 색칠한 칸 = 부품 몸체와 납땜 패드의 실제 크기 (서로 0.5 이상)", font(28, False), anchor="lm")
    im.save(HERE / f"placement-{'front' if side == 'F' else 'back'}.png")


if __name__ == "__main__":
    tmp, parts = run()
    raw(tmp)
    for s in "FB":
        draw(s, parts)
