"""silk.md의 표를 회로도 생성기의 Silk 칸에서 만듦. 실행: python docs/pcb/gen_silk.py (gen_schematic.py를 고친 뒤)"""
import re
import sys
from pathlib import Path

HERE = Path(__file__).parent
sys.path.insert(0, str(HERE / "kicad"))
import gen_schematic as g  # noqa: E402
import silk_data as S  # noqa: E402

NAME = {"1-power": "전원", "2-mcu": "MCU·시험 핀", "3-vsense": "전압 측정", "4-display": "화면·부저", "5-i2c": "I2C 커넥터", "6-chips": "QT4·센서 칩", "7-uart": "가스 센서"}


def ranges(refs):
    """R9 R10 R11 → R9~R11"""
    out = []
    for r in refs:
        p, n = re.match(r"(\D+)(\d+)", r).groups()
        if out and out[-1][0] == p and out[-1][2] == int(n) - 1:
            out[-1][2] = int(n)
        else:
            out.append([p, int(n), int(n)])
    return "·".join(f"{p}{a}" if a == b else f"{p}{a}{'·' if b == a + 1 else '~'}{p}{b}" for p, a, b in out)


def field(p):
    return dict(x.split(" ", 1) for x in p["Silk"].split(" | "))


def main():
    P = []
    for sh, title in NAME.items():
        P += [f"**{title}**", "", "| 부품 | 면 | 값·이름 | 극성·방향 | 비움·조건 | 경고 |", "|---|---|---|---|---|---|"]
        rows = {}
        for p in [p for p in g.P.parts if p["sheet"] == sh]:
            f = field(p)
            rows.setdefault(tuple(f.get(k, "") for k in ("SIDE", "VAL", "POL", "EMPTY", "WARN")), []).append(p["ref"])
        for (s, *c), refs in rows.items():
            P.append(f"| {ranges(refs)} | {dict(F='앞', B='뒤').get(s, '미정')} | " + " | ".join(f"`{x}`" if x else "" for x in c) + " |")
        P.append("")
    N = ["| 자리 | 핀 이름 (번호=인쇄) |", "|---|---|"]
    for p in g.P.parts:
        f = field(p)
        if "PIN" in f:
            N.append(f"| {p['ref']} {f.get('VAL', '시험 핀')} | `{f['PIN']}` |")
    used = {k: {field(p).get(k) for p in g.P.parts} for k in ("POL", "EMPTY", "WARN")}
    E = ["| 인쇄 | 뜻 |", "|---|---|"] + [f"| `{k}` | {v[0]} |" for k, v in S.EMPTY.items() if k in used["EMPTY"]]
    W = ["| 인쇄 | 뜻 |", "|---|---|"] + [f"| `{k}` | {v} |" for k, v in S.WARN.items() if k in used["WARN"]]
    O = ["| 기호 | 그리는 법 |", "|---|---|"] + [f"| `{k}` | {v} |" for k, v in S.POL.items() if k in used["POL"]]
    B = ["| 면 | 인쇄 | 뜻 | 자리 |", "|---|---|---|---|"] + [f"| {a.replace('F', '앞').replace('B', '뒤')} | `{b}` | {c} | {d} |" for a, b, c, d in S.BOARD]
    md = HERE / "silk.md"
    s = md.read_text(encoding="utf-8")
    for key, tb in (("부품", P[:-1]), ("핀", N), ("비움", E), ("경고", W), ("극성", O), ("판", B)):
        s, n = re.subn(rf"(<!-- {key} -->\n).*?(<!-- /{key} -->)", lambda m: m[1] + "\n".join(tb) + "\n" + m[2], s, flags=re.S)
        assert n == 1, key
    md.write_text(s, encoding="utf-8", newline="\n")
    print(f"부품 {len(g.P.parts)}, 핀 이름 {len(N) - 2}")


if __name__ == "__main__":
    main()
