"""PCB판 정식 BOM. 실행: python docs/pcb/gen_bom.py → bom.csv, bom.md의 표

PCB 위 부품의 종류·수량은 회로도 (kicad/gen_schematic.py)의 실장 변형에서 그대로 가져옴. 여기서는 값·구매처만 적음.
"""
import csv
import sys
from pathlib import Path

HERE = Path(__file__).parent
sys.path.insert(0, str(HERE / "kicad"))
import gen_schematic as g  # noqa: E402

KRW, DAY = 1400, "2026-12-15"
LC, DK, IC, DM, EL = "LCSC", "DigiKey KR", "아이씨뱅큐", "디바이스마트", "엘레파츠"


def lc(c, usd, note=""):
    return dict(won=usd * KRW, shop=LC, link=f"https://www.lcsc.com/product-detail/{c}.html", pn=c, kind="조사", note=note)


def kr(won, shop, pn, link="", note=""):
    return dict(won=won, shop=shop, link=link, pn=pn, kind="조사", note=note)


def est(won, note):
    return dict(won=won, shop="", link="", pn="", kind="어림", note=note)


def own(won, note=""):
    return dict(won=won, shop="보유", link="", pn="", kind="산 값", own=True, note=note)


QT = ("QT 커넥터 (JST SH 4핀)", lc("C51940129", .0444, "호환품. JST 정품 C160390은 $0.308, 재고 1개"))
# 회로도의 값 → 부품 이름, 값
PCB = {
    "0R": ("저항 0Ω 0805", lc("C17477", .0026)), "100k 1%": ("저항 100kΩ 1% 0805", lc("C149504", .0034)),
    "10k 1%": ("저항 10kΩ 1% 0805", lc("C17414", .0031)), "4.7k 1%": ("저항 4.7kΩ 1% 0805", lc("C17673", .0023)), "1k 1%": ("저항 1kΩ 1% 0805", lc("C17513", .0028)),
    "22k 1%": ("저항 22kΩ 1% 0805", est(5, "품번 미정, 같은 시리즈 값")), "15R 0.5W": ("저항 약 15Ω 0.5W 0805", est(30, "값·품번 미정 (부저 코일 저항 확인 뒤)")),
    "470uF 16V": ("전해 캡 470µF 16V SMD (5V)", lc("C46550400", .1077, "지름 6.3 × 7.7")),
    "10uF 25V": ("세라믹 10µF 25V 0805", lc("C15850", .0692)), "10uF 16V X7R": ("세라믹 10µF 16V X7R 1206", lc("C342827", .1052)),
    "100nF 50V": ("세라믹 100nF 50V 0603", lc("C14663", .0071)), "47uF 16V": ("전해 캡 47µF 16V SMD (부저)", lc("C72515", .0242)),
    "TLV1117LV33": ("레귤레이터 TLV1117LV33", lc("C15578", .3979, "임시 기본값 (D5). 'TLV1117LV33'이라는 다른 회사 제품 C48937499는 사지 말 것")),
    "BSS138": ("MOSFET BSS138 (시프터)", lc("C7420339", .0265)), "MMBT3904": ("트랜지스터 MMBT3904 (부저)", lc("C7420353", .0113)),
    "1N4148W": ("다이오드 1N4148W (부저)", lc("C81598", .0123)), "MLT-8530": ("부저 MLT-8530", lc("C94599", .1962)),
    "QT1 SGP40 보드": QT, "QT2 SHT45 보드": QT, "QT3 SCD41 보드": QT, "QT4 5V·SEN6x 전용": QT,
    "GH SEN6x": ("GH 커넥터 6핀 SM06B-GHS-TB", lc("C133065", .2599)),
    "ZE08-CH2O 케이블": ("GH 커넥터 7핀 BM07B-GHS-TBT (ZE08)", lc("C378970", .311, "후보. 모듈 쪽 커넥터를 실물로 확인한 뒤 확정")),
    "ZE07-CO (보유, 소켓)": ("암 소켓 2.0 1×5 + 1×10 (ZE07)", lc("C22438137", .1292 + .1178, "1×10은 C22436144")),
    "NodeMCU-32S (보유, 소켓)": ("암 소켓 2.54 1×19 높이 7.1 (NodeMCU)", {**kr(572, IC, "P005652548"), "n": 2}),
    '2.4" TFT + 터치': ("긴 암 소켓 1×14 ESQ-114-33-L-S (화면)", kr(5658, IC, "P020458395")),
    "1x4 (받침)": ("긴 암 소켓 1×4 ESQ-104-33-L-S (화면 받침)", kr(3287, IC, "P020458417")),
}
HEADER = {"1x6 수 핀헤더", "GND 1x1", "3.3V 1x4", "5V 1x1"}      # 1×40 하나에서 잘라 씀
A, B = "ALT_BO", "BASE_BO"
rows = {}                                                      # 이름 → [구분, 값, {변형: 수량}]


def add(group, name, p, qa, qb):
    rows.setdefault(name, [group, p, {A: 0, B: 0}])
    rows[name][2][A] += qa
    rows[name][2][B] += qb


for p in g.P.parts:
    if p["bom"] and p["val"] not in HEADER and (A in p["fit"] or B in p["fit"]):
        name, price = PCB[p["val"]]
        k = price.get("n", 1)
        add("PCB 위", name, price, k * (A in p["fit"]), k * (B in p["fit"]))
add("PCB 위", "수 핀헤더 2.54 1×40 (시험 핀 + 화면 4핀)", kr(220, DM, "2825", "https://www.devicemart.co.kr/goods/view?no=2825", "잘라서 16핀 씀"), 1, 1)
DKL = "https://www.digikey.kr/en/products/detail/"
for a in ((("SEN68", own(78348, "2개 보유"), 1, 0)), ("NodeMCU-32S", own(13880, "핀헤더 달린 여분"), 1, 1), ('2.4" TFT 터치', own(12000, "1개"), 1, 1),
          ("ZE07-CO", own(11736, "1개"), 1, 1), ("SHT45 보드 (Adafruit 5665)", own(11710, "1개"), 1, 1),
          ("SCD41 보드 (Adafruit 5190)", kr(68987, DK, "5190", DKL + "adafruit-industries-llc/5190/15194670", "부가세 표시 없음. 아이씨뱅큐는 84,920"), 1, 0),
          ("SEN63C", kr(48173, DK, "SEN63C-SIN-T", DKL + "sensirion-ag/SEN63C-SIN-T/28376966", "부가세 표시 없음"), 0, 1),
          ("SGP40 보드 (Adafruit 4829)", kr(20648, DK, "4829", DKL + "adafruit-industries-llc/4829/13561761", "부가세 표시 없음. 아이씨뱅큐는 25,410"), 0, 1),
          ("ZE08-CH2O", kr(30250, EL, "3175851", "https://eleparts.co.kr/goods/view?no=3175851", "모델 이름 확인 필요. 디바이스마트는 40,150"), 0, 1)):
    add("센서·모듈", *a)
for a in (("JST GH 6핀 케이블 (SEN6x)", own(697, "방향·길이 확인 필요"), 1, 1),
          ("QT 케이블 50mm (Adafruit 4399)", kr(1591, IC, "P013154168"), 2, 2),
          ("ZE08 7핀 케이블", est(1400, "파는 곳을 못 찾음"), 0, 1),
          ("나일론 M2.5 볼트·서포트 1대분", est(2800, "묶음째 사면 Adafruit 3299 28,820"), 1, 1),
          ("양면 폼 테이프 약 0.3 m", est(50, "cost.md 값"), 1, 1)):
    add("케이블·고정", *a)
for a in (("PCB 2층 1장", est(700, "10장 $5로 가정, 4층이면 더 비쌈"), 1, 1), ("포맥스 케이스 가공", est(35000, "v2와 같은 크기로 가정, 도면 없음"), 1, 1)):
    add("제작", *a)


def line(p, q):
    return round(p["won"] * q)


def total(v, pick=lambda gp, p: True):
    return sum(line(p, q[v]) for gp, p, q in rows.values() if pick(gp, p))


head = ["구분", "부품", "SEN68 구성 수량", "SEN63C 조합 수량", "단가(원)", "SEN68 구성 금액(원)", "SEN63C 조합 금액(원)", "구매처", "품번", "링크", "보유", "값 근거", "확인일", "비고"]
with open(HERE / "bom.csv", "w", encoding="utf-8-sig", newline="") as f:
    w = csv.writer(f)
    w.writerow(head)
    for nm, (gp, p, q) in rows.items():
        w.writerow([gp, nm, q[A], q[B], round(p["won"], 2), line(p, q[A]), line(p, q[B]), p["shop"], p["pn"], p["link"], "보유" if p.get("own") else "", p["kind"], "" if p.get("own") or p["kind"] == "어림" else DAY, p["note"]])
    w.writerow(["", "합", "", "", "", total(A), total(B)] + [""] * 7)


def unit(w):
    return f"{w:,.0f}" if w >= 100 else f"{w:.1f}"


def table(rs, va, vb):
    o = ["| 부품 | 단가 | " + " | ".join(h for v, h in ((va, "SEN68 구성"), (vb, "SEN63C 조합")) if v) + " | 구매처 | 비고 |", "|---" * (4 + bool(va) + bool(vb)) + "|"]
    for nm, (gp, p, q) in rs:
        shop = f"[{p['shop']} {p['pn']}]({p['link']})" if p["link"] else f"{p['shop']} {p['pn']}".strip() or "–"
        cells = [f"{q[v]}개 · {line(p, q[v]):,}" if q[v] else "–" for v in (va, vb) if v]
        o.append(f"| {nm} | {unit(p['won'])} | " + " | ".join(cells) + f" | {shop} | {('어림. ' if p['kind'] == '어림' else '') + p['note']} |")
    return "\n".join(o)


items = list(rows.items())
common = [(n, r) for n, r in items if r[2][A] == r[2][B]]
diff = [(n, r) for n, r in items if r[2][A] != r[2][B]]
order = {"센서·모듈": 0, "PCB 위": 1, "케이블·고정": 2, "제작": 3}
common.sort(key=lambda t: order[t[1][0]])
diff.sort(key=lambda t: order[t[1][0]])


def isown(gp, p):
    return bool(p.get("own"))


S = ["| | SEN68 구성 | SEN63C 조합 |", "|---|---|---|"]
for nm, fn in (("**전부 새로 살 때 (1대분)**", lambda gp, p: True), ("보유품", isown), ("**보유품을 쓸 때 새로 살 것**", lambda gp, p: not isown(gp, p)),
               ("└ 센서·모듈", lambda gp, p: not isown(gp, p) and gp == "센서·모듈"), ("└ PCB 위 부품", lambda gp, p: not isown(gp, p) and gp == "PCB 위"),
               ("└ 케이블·고정", lambda gp, p: not isown(gp, p) and gp == "케이블·고정"), ("└ 제작 (PCB·케이스)", lambda gp, p: gp == "제작"),
               ("이 가운데 어림값", lambda gp, p: p["kind"] == "어림")):
    S.append(f"| {nm} | {total(A, fn):,} | {total(B, fn):,} |")
cs = sum(line(p, q[A]) for _, (gp, p, q) in common)
S.append(f"\n- 공통 부품 {cs:,}원 + SEN68 구성에만 {total(A) - cs:,}원 / SEN63C 조합에만 {total(B) - cs:,}원")

ldo = rows["레귤레이터 TLV1117LV33"]
qtw, cab = QT[1]["won"], 1591
opt = [("SCD41을 보유 4핀 모듈로 (SEN68 구성)", 22150 + 150 + 2 * .0026 * KRW - 68987 - qtw - cab, -68987 - qtw - cab + 150 + 2 * .0026 * KRW, "커넥터 대신 1×4 소켓 (150원 어림) + 0Ω 2개. 모듈 핀 순서 확인 필요"),
       ("레귤레이터를 보유 모듈 HW-764 ×3으로 (SEN68 구성)", 3 * (1008 + 100 - ldo[1]["won"] - .1052 * KRW), -3 * (ldo[1]["won"] + .1052 * KRW), "470µF 3개와 짝, 손납땜이 늚"),
       ("QT4 (SEN6x 보드용) 자리를 비움 (SEN68 구성)", -(qtw + 2 * .0265 * KRW + 10), -(qtw + 2 * .0265 * KRW + 10), "SEN68을 GH에 바로 꽂으면 안 씀")]
O = ["| 바꿈 | 전부 새로 살 때 | 보유품을 쓸 때 | 비고 |", "|---|---|---|---|"] + [f"| {n} | {a:+,.0f} | {b_:+,.0f} | {t} |" for n, a, b_, t in opt]

md = (HERE / "bom.md")
t = md.read_text(encoding="utf-8")
for key, body in (("합계", "\n".join(S)), ("공통", table(common, A, None).replace("SEN68 구성 |", "수량 · 금액 |")), ("구성별", table(diff, A, B)), ("바꿈", "\n".join(O))):
    a, b_ = f"<!-- {key} -->", f"<!-- /{key} -->"
    i, j = t.index(a) + len(a), t.index(b_)
    t = t[:i] + "\n" + body + "\n" + t[j:]
md.write_text(t, encoding="utf-8", newline="\n")
print("\n".join(S), "\n", "\n".join(O))
