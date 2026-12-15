"""납땜 점 수: PCB판 (회로도의 실장 변형에서 셈) ↔ v2 (docs/wiring-harness.md·build-manual.md에서 셈).
실행: python docs/pcb/gen_solder.py → solder.md의 표. 한 점 = 납으로 붙이는 핀·패드 하나 (두 선이 한 패드면 1점)
"""
import re
import sys
from pathlib import Path

HERE = Path(__file__).parent
sys.path.insert(0, str(HERE / "kicad"))
import gen_schematic as g  # noqa: E402

# 회로도 값 → (묶음, 모든 점, 전기·고정에 꼭 필요한 점)
PADS = {
    "NodeMCU-32S (보유, 소켓)": ("NodeMCU 소켓 1×19 두 줄", 38, 26), '2.4" TFT + 터치': ("화면 소켓 1×14", 14, 14), "1x4 (받침)": ("화면 받침 소켓 1×4", 4, 2),
    "ZE07-CO (보유, 소켓)": ("ZE07 소켓 1×5 + 1×10", 15, 7), "HW-764": ("레귤레이터 모듈 HW-764", 3, 3), "470uF": ("전해 470µF", 2, 2), "1000uF": ("전해 1000µF", 2, 2),
    "470uF 16V": ("전해 470µF SMD", 2, 2), "QT": ("QT 커넥터 (고정 2점 포함)", 6, 6), "GH SEN6x": ("GH 6핀 커넥터 (고정 2점 포함)", 8, 8), "ZE08-CH2O 케이블": ("GH 7핀 커넥터 (고정 2점 포함)", 9, 9),
    "100k 1%": ("전압 측정 저항 100kΩ", 2, 2), "100nF 50V": ("세라믹 100nF", 2, 2), "15R 0.5W": ("부저 회로 (저항 2, 트랜지스터, 다이오드, 부저)", 2, 2),
    "1k 1%": ("부저 회로 (저항 2, 트랜지스터, 다이오드, 부저)", 2, 2), "1N4148W": ("부저 회로 (저항 2, 트랜지스터, 다이오드, 부저)", 2, 2),
    "MMBT3904": ("부저 회로 (저항 2, 트랜지스터, 다이오드, 부저)", 3, 3), "MLT-8530": ("부저 회로 (저항 2, 트랜지스터, 다이오드, 부저)", 4, 4),
    "10k 1%": ("I2C 풀업", 2, 2), "0R": ("칩 분리용 0Ω", 2, 2), "4.7R 1%": ("SGP40 저항", 2, 2), "1uF 25V": ("세라믹 1µF", 2, 2), "10uF 25V": ("세라믹 10µF", 2, 2),
    "SHT45-AD1B": ("센서 칩", 4, 4), "SGP40-D-R4": ("센서 칩", 7, 7), "SCD41-D-R2": ("센서 칩", 21, 21),
}
V2 = [  # 묶음, 점, 근거
    ("NodeMCU 핀 구멍에 선", 16, "W01~W04·W09·W11·W15 + T03~T14 (12가닥이 패드 9곳)"),
    ("레인 암 핀헤더 5개 → PCB 띠", 30, "6핀 × 5단"),
    ("1000µF 2개 다리 → 띠 뒤", 4, "W06·W07"),
    ("분압 2조 (저항 4, 100nF 2)", 5, "W08·W10·W12. 입력 2, 가운데 2, GND 1"),
    ("ZE07 핀에 선", 3, "W13~W15"),
    ("SCD41 모듈에 QT 케이블", 4, "W18"),
    ("SHT45 ↔ 브레이크아웃 핀헤더", 8, "4핀, 양쪽 보드"),
]


def pcb(v):
    out = {}
    for p in g.P.parts:
        if p["bom"] and v in p["fit"]:
            nm, a, m = PADS["QT" if p["val"].startswith("QT") else p["val"]]
            q = out.setdefault(nm, [0, 0, 0])
            q[0] += 1; q[1] += a; q[2] += m
    out["화면 모듈의 1×4 핀헤더 (사용자 결정)"] = [1, 4, 2]
    return out


def main():
    d = {v: pcb(v) for v in g.V}
    tot = {v: [sum(q[k] for q in d[v].values()) for k in (0, 1, 2)] for v in g.V}
    o = ["| 부품 (기본 구성 ALT_BO) | 개 | 모든 점 | 꼭 필요한 점 |", "|---|---|---|---|"]
    o += [f"| {n} | {q[0]} | {q[1]} | {q[2]} |" for n, q in d[g.V[0]].items()]
    o += [f"| **합계** | **{tot[g.V[0]][0]}** | **{tot[g.V[0]][1]}** | **{tot[g.V[0]][2]}** |"]
    w = ["| v2 | 점 | 근거 |", "|---|---|---|"] + [f"| {a} | {b} | {c} |" for a, b, c in V2] + [f"| **합계** | **{sum(x[1] for x in V2)}** | |"]
    t = ["| 변형 | 부품 | 모든 점 | 꼭 필요한 점 |", "|---|---|---|---|"] + [f"| {v} | {a} | {b} | {c} |" for v, (a, b, c) in tot.items()]
    f = HERE / "solder.md"
    s = f.read_text(encoding="utf-8")
    for key, tb in (("PCB", o), ("V2", w), ("변형", t)):
        s = re.sub(rf"(<!-- {key} -->\n).*?(<!-- /{key} -->)", lambda m: m[1] + "\n".join(tb) + "\n" + m[2], s, flags=re.S)
    f.write_text(s, encoding="utf-8", newline="\n")
    print(tot, "v2", sum(x[1] for x in V2))


if __name__ == "__main__":
    main()
