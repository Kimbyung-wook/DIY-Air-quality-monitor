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


def el(won, pn, no, mn=1, note=""):
    """엘레파츠: 목록 값은 부가세 별도 → 1.1배. mn = 최소 수량"""
    return dict(won=won * 1.1, shop=EL, link=f"https://www.eleparts.co.kr/goods/view?no={no}", pn=pn, kind="조사", note=note, min=mn)


def est(won, note):
    return dict(won=won, shop="", link="", pn="", kind="어림", note=note)


def own(won, note=""):
    return dict(won=won, shop="보유", link="", pn="", kind="산 값", own=True, note=note)


QT = ("QT 커넥터 (JST SH 4핀)", el(717.27, "BM04B-SRSS-TB", 18185608))
# 회로도의 값 → 부품 이름, 값. 국내에서 소량으로 사는 기준
PCB = {
    "100k 1%": ("리드 저항 100kΩ 1% 1/4W", {**kr(44, DM, "2055", "https://www.devicemart.co.kr/goods/view?no=2055", "탄소피막. 최소 수량은 확인 필요 (10개로 셈). 얻어 둔 것이 있으면 안 사도 됨"), "min": 10, "day": "2026-12-17"}),
    "100nF 50V": ("세라믹 100nF 50V 0805", el(16.36, "CL21B104KBCNNNC", 8010109, 20)),
    "HW-764": ("레귤레이터 모듈 HW-764", own(1008, "10개 보유")), "470uF": ("전해 470µF Ø8.2 × 12", own(100, "cost.md 값")), "1000uF": ("전해 1000µF Ø10.3 × 17.5", own(100, "cost.md 값")),
    "QT1 SGP40 보드": QT, "QT2 SHT45 보드": QT, "QT3 SCD41 보드": QT,
    "GH SEN6x": ("GH 커넥터 6핀 BM06B-GHS-TBT (위 입구)", {**kr(676, DK, "BM06B-GHS-TBT", "https://www.digikey.kr/en/products/detail/jst-sales-america-inc/BM06B-GHS-TBT/807804", "회로도·PCB와 같은 위 입구 (b600f21). 부가세 표시 없음, 품절일 수 있음. 국내 판매처는 못 찾음. ~~SM06B-GHS-TB 옆 입구 590~~"), "day": "2026-12-25"}),
    "ZE08-CH2O 케이블": ("GH 커넥터 7핀 BM07B-GHS-TBT (ZE08, 위 입구)", {**est(1100, "회로도와 같은 위 입구 BM07B-GHS-TBT(LF)(SN)(N) (LCSC C378970, 페이지에서 확인). 값은 못 찾아 옆 입구 SM07B (엘레파츠 10086614) 값을 빌린 어림. 모듈 커넥터를 확인한 뒤 확정"), "pn": "BM07B-GHS-TBT"}),
    "ZE07-CO (보유, 소켓)": ("암 소켓 2.0 1×40 (ZE07, 1×5 + 1×10으로 자름)", kr(1089, DM, "5382", "https://www.devicemart.co.kr/goods/view?no=5382", "높이 4.3 이상인지, 잘리는지 확인 필요")),
    "NodeMCU-32S (보유, 소켓)": ("암 소켓 2.54 1×19 높이 7.1 (NodeMCU)", {**kr(572, IC, "P005652548"), "n": 2}),
    '2.4" TFT + 터치': ("긴 암 소켓 1×14 ESQ-114-33-L-S (화면)", kr(5658, IC, "P020458395")),
    "1x4 (받침)": ("긴 암 소켓 1×4 ESQ-104-33-L-S (화면 받침)", kr(3287, IC, "P020458417")),
    "보유 SCD41 모듈": ("암 소켓 2.54 1×4 (SCD41 모듈, J11)", kr(189, EL, "11728291", "https://www.eleparts.co.kr/goods/view?no=11728291", "QT3과 둘 다 실장, 모듈은 하나로만 꽂음 (2026-12-26)")),
    "0R": ("0Ω 0805 (SCD41 모듈 전원 순서, R28·R29)", est(10, "cost.md 값")),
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
add("PCB 위", "수 핀헤더 2.54 1×40 (화면 4핀)", kr(220, DM, "2825", "https://www.devicemart.co.kr/goods/view?no=2825", "4핀만 씀. 남는 것은 시험 핀에 쓸 수 있음"), 1, 1)
DKL = "https://www.digikey.kr/en/products/detail/"
for a in ((("SEN68", own(78348, "2개 보유"), 1, 0)), ("NodeMCU-32S", own(13880, "핀헤더 달린 여분"), 1, 1), ('2.4" TFT 터치', own(12000, "1개"), 1, 1),
          ("ZE07-CO", own(11736, "1개"), 1, 1), ("SHT45 보드 (Adafruit 5665)", own(11710, "1개"), 1, 1), ("SEN6x 브레이크아웃 (Adafruit 6331)", own(8961, "알리. SEN68 옆면에 세움, QT2 (안 A2)"), 1, 0),
          ("SCD41 모듈 (보유)", own(22150, "1개. 핀헤더를 달아 J11에 꽂거나, 붙어 있는 QT 선으로 QT3에 꽂음 (둘 중 하나, 2026-12-26). Adafruit 5190은 [바꿔 쓰면](#바꿔-쓰면)"), 1, 0),
          ("SEN63C", kr(48173, DK, "SEN63C-SIN-T", DKL + "sensirion-ag/SEN63C-SIN-T/28376966", "부가세 표시 없음"), 0, 1),
          ("SGP40 보드 (Adafruit 4829)", kr(20648, DK, "4829", DKL + "adafruit-industries-llc/4829/13561761", "부가세 표시 없음. 아이씨뱅큐는 25,410"), 0, 1),
          ("ZE08-CH2O", kr(30250, EL, "3175851", "https://eleparts.co.kr/goods/view?no=3175851", "모델 이름 확인 필요. 디바이스마트는 40,150"), 0, 1)):
    add("센서·모듈", *a)
for a in (("JST GH 6핀 케이블 (SEN6x)", own(697, "방향·길이 확인 필요"), 1, 1),
          ("STEMMA QT 암-암 케이블 50mm", own(1800, "디바이스마트 4개 7,200원 (project-log), 1개는 수작업 안 QT③라 3개 남음. SEN68 구성은 SHT45·SEN6x 보드 2개 (안 A2). SCD41 모듈은 붙어 있는 QT 선 (수작업 안 QT③)을 쓰거나 핀헤더로 꽂아 새 케이블이 필요 없음 (2026-12-26). ~~SCD41 보드까지 3개~~ ~~아이씨뱅큐 Adafruit 4399 1,591~~"), 2, 2),
          ("ZE08 7핀 케이블", est(1400, "파는 곳을 못 찾음"), 0, 1),
          ("나일론 M2.5 볼트·서포트 1대분", {**est(2800, "묶음은 엘레파츠 4244813 (240개) 11,440. M2.5인지, 길이 8·12가 있는지 확인. **서포트는 둥근 것 바깥 Ø5.0 이하, 육각이면 맞변 4.3 이하** (모서리 5.0). **SHT45 보드 왼쪽 위 볼트 머리 Ø4.5 이하** (틈 0.5, 2026-12-17)"), "buy": 11440}, 1, 1),
          ("양면 폼 테이프 약 0.3 m", est(50, "cost.md 값"), 1, 1)):
    add("케이블·고정", *a)
for a in (("PCB 2층 1장", {**est(700, "10장 $5로 가정, 4층이면 더 비쌈"), "buy": 7000}, 1, 1), ("포맥스 케이스 가공", est(35000, "v2와 같은 크기로 가정, 도면 없음"), 1, 1)):
    add("제작", *a)


def line(p, q):
    return round(p["won"] * q)


def buy(p, q):
    """실제 내는 돈: 최소 수량이나 묶음째. 보유품은 0"""
    return 0 if p.get("own") or not q else round(p.get("buy", p["won"] * max(q, p.get("min", 1))))


def total(v, pick=lambda gp, p: True):
    return sum(line(p, q[v]) for gp, p, q in rows.values() if pick(gp, p))


head = ["구분", "부품", "SEN68 구성 수량", "SEN63C 조합 수량", "단가(원)", "SEN68 구성 금액(원)", "SEN63C 조합 금액(원)", "최소 수량", "SEN68 구성 사는 돈(원)", "SEN63C 조합 사는 돈(원)", "구매처", "품번", "링크", "보유", "값 근거", "확인일", "비고"]
with open(HERE / "bom.csv", "w", encoding="utf-8-sig", newline="") as f:
    w = csv.writer(f)
    w.writerow(head)
    for nm, (gp, p, q) in rows.items():
        w.writerow([gp, nm, q[A], q[B], round(p["won"], 2), line(p, q[A]), line(p, q[B]), p.get("min", 1), buy(p, q[A]), buy(p, q[B]), p["shop"], p["pn"], p["link"], "보유" if p.get("own") else "", p["kind"], "" if p.get("own") or p["kind"] == "어림" else p.get("day", DAY), p["note"]])
    w.writerow(["", "합", "", "", "", total(A), total(B), "", *(sum(buy(p, q[v]) for _, p, q in rows.values()) for v in (A, B))] + [""] * 7)


def unit(w):
    return f"{w:,.0f}" if w >= 100 else f"{w:.1f}"


def table(rs, va, vb):
    o = ["| 부품 | 단가 | " + " | ".join(h for v, h in ((va, "SEN68 구성"), (vb, "SEN63C 조합")) if v) + " | 구매처 | 비고 |", "|---" * (4 + bool(va) + bool(vb)) + "|"]
    for nm, (gp, p, q) in rs:
        shop = f"[{p['shop']} {p['pn']}]({p['link']})" if p["link"] else f"{p['shop']} {p['pn']}".strip() or "–"
        cells = [f"{q[v]}개 · {line(p, q[v]):,}" if q[v] else "–" for v in (va, vb) if v]
        o.append(f"| {nm} | {unit(p['won'])} | " + " | ".join(cells) + f" | {shop} | {('어림. ' if p['kind'] == '어림' else '') + (f"최소 {p['min']}개. " if p.get('min', 1) > 1 else '') + p['note']} |")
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
S.append("| **실제로 내는 돈** (보유품 빼고, 최소 수량·묶음째, 배송비 별도) | " + " | ".join(f"**{sum(buy(p, q[v]) for _, p, q in rows.values()):,}**" for v in (A, B)) + " |")
cs = sum(line(p, q[A]) for _, (gp, p, q) in common)
S.append(f"\n- 공통 부품 {cs:,}원 + SEN68 구성에만 {total(A) - cs:,}원 / SEN63C 조합에만 {total(B) - cs:,}원")

qtw, cab, r0 = QT[1]["won"], 1800, 2 * 9.09 * 1.1        # cab = QT 케이블 단가 (위 표와 같게)
tlv = 3 * (620 * 1.1 + 2 * 41.82 * 1.1)                        # 레일 3개: 칩 + 세라믹 10µF 2개씩
opt = [("SCD41을 Adafruit 5190 보드로 (QT3, SEN68 구성)", 68987 + cab - 22150, 68987 + cab, "DigiKey KR 5190 (부가세 표시 없음, 아이씨뱅큐 84,920) + QT 케이블 1개. J11 소켓·0Ω은 달린 채 비워 둠. ~~기본이 5190, 보유 모듈은 −49,217~~ (2026-12-26부터 보유 모듈이 기본)"),
       ("레귤레이터를 TLV1117LV33 칩으로 (5V 핀이 4.7V 아래일 때, SEN68 구성)", tlv - 3 * 1108, tlv, "엘레파츠 192372, 세라믹 10µF 6개와 짝. 전해 470µF는 안 달기"),
       ("**업체 조립을 맡김** (선택)", 29 * KRW, 29 * KRW, "PCBWay 조립 $29 (1~20장 행사 값)를 1대가 다 낼 때. 소켓 (THT)이 들어가는지 미확인, 부품 보내는 값 별도")]
O = ["| 바꿈 | 전부 새로 살 때 | 보유품을 쓸 때 | 비고 |", "|---|---|---|---|"] + [f"| {n} | {a:+,.0f} | {b_:+,.0f} | {t} |" for n, a, b_, t in opt]

md = (HERE / "bom.md")
t = md.read_text(encoding="utf-8")
for key, body in (("합계", "\n".join(S)), ("공통", table(common, A, None).replace("SEN68 구성 |", "수량 · 금액 |")), ("구성별", table(diff, A, B)), ("바꿈", "\n".join(O))):
    a, b_ = f"<!-- {key} -->", f"<!-- /{key} -->"
    i, j = t.index(a) + len(a), t.index(b_)
    t = t[:i] + "\n" + body + "\n" + t[j:]
md.write_text(t, encoding="utf-8", newline="\n")
print("\n".join(S), "\n", "\n".join(O))
