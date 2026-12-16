"""재고관리 페이지의 처음 값 (items.json). python docs/inventory/gen_items.py
PCB판 작은 부품은 docs/pcb/bom.csv에서, 나머지는 cost.md·project-log.md의 기록에서.
주의: 지금 재고의 기준은 페이지의 저장소. 이 파일은 처음 값과 시험용이고, 다시 만들어도 페이지는 안 바뀜."""
import csv, json
from pathlib import Path
D = Path(__file__).resolve().parent
rows = {r["부품"]: r for r in csv.DictReader((D.parent / "pcb/bom.csv").open(encoding="utf-8-sig"))}
out = []
def add(id, cat, name, need, has=None, qty=None, price=0, note="", shop="", link="", moq=1, kind="count", ordered=0, unit="개"):
    d = dict(id=id, cat=cat, name=name, need=dict(zip(("v2", "p68", "p63"), need)), has=has, qty=qty, price=price, sort=len(out))
    for k, v, z in (("note", note, ""), ("shop", shop, ""), ("link", link, ""), ("moq", moq, 1), ("kind", kind, "count"), ("ordered", ordered, 0), ("unit", unit, "개")):
        if v != z: d[k] = v
    out.append(d)
def pcb(id, cat, key, name=None, note=None):
    r = rows[key]; n = lambda k: int(float(r[k] or 0))
    add(id, cat, name or key, (0, n("SEN68 구성 수량"), n("SEN63C 조합 수량")), False, 0, round(float(r["단가(원)"])), r["비고"] if note is None else note,
        (r["구매처"] + " " + r["품번"]).strip(), r["링크"], n("최소 수량") or 1)

S, P, C, K, M, X = "센서", "보드·화면·전원", "PCB 부품", "케이블·배선", "케이스·고정", "BOM 밖 보유품"
add("sen68", S, "SEN68", (1, 1, 0), True, 2, 78348, "2개 구매")
add("scd41-mod", S, "SCD41 모듈 (4핀)", (1, 0, 0), True, 1, 22150, "PCB판에서도 1×4 소켓으로 쓸 수 있음")
pcb("scd41-qt", S, "SCD41 보드 (Adafruit 5190)", note="보유 SCD41 모듈로 대신할 수 있음 (1×4 소켓)")
add("sht45", S, "SHT45 보드 (Adafruit 5665)", (1, 1, 1), True, 1, 11710)
add("ze07", S, "ZE07-CO", (1, 1, 1), True, 1, 11736, "PCB판 소켓에는 핀을 안 자른 것만")
add("sen6x-bo", S, "SEN6x 브레이크아웃 (Adafruit 6331)", (1, 0, 0), True, 1, 8961)
pcb("sen63c", S, "SEN63C"); pcb("sgp40", S, "SGP40 보드 (Adafruit 4829)"); pcb("ze08", S, "ZE08-CH2O")
add("nodemcu", P, "NodeMCU-32S", (1, 1, 1), True, 3, 13880, "v2는 핀헤더 없이, PCB판은 핀헤더 달린 것")
add("tft", P, "2.4\" TFT 터치 화면", (1, 1, 1), True, 1, 12000)
add("hw764", P, "AMS1117-3.3 모듈 (HW-764)", (1, 3, 2), True, 10, 1008, "10개 구매")
add("cap1000", P, "전해 1000µF 16V", (2, 1, 1), True, None, 100)
add("cap470", P, "전해 470µF 16V", (0, 3, 2), True, None, 100)
add("r100k-lead", P, "저항 100kΩ (v2용)", (4, 0, 0), True, None, 0, "무료로 받은 것")
add("c100n-lead", P, "세라믹 100nF (v2용)", (2, 0, 0), True, None, 0, "무료로 받은 것")
add("hdr1x6", P, "암 핀헤더 2.54 1×6", (5, 0, 0), True, None, 110, "전원 레인 5단")
add("rail-pcb", P, "전원 레인용 PCB 띠", (1, 0, 0))
add("charger", P, "5V 2A 충전기", (1, 1, 1), True, None)
add("usb-cable", P, "USB-C 앵글 케이블", (1, 1, 1), True, None)
pcb("pcb", C, "PCB 2층 1장", "PCB 기판", "PCBWay 후원 예정. 10장 단위"); out[-1]["moq"] = 10
for a in (("sock1x19", "암 소켓 2.54 1×19 높이 7.1 (NodeMCU)"), ("sock1x14", "긴 암 소켓 1×14 ESQ-114-33-L-S (화면)"), ("sock1x4", "긴 암 소켓 1×4 ESQ-104-33-L-S (화면 받침)"),
          ("sock2mm", "암 소켓 2.0 1×40 (ZE07, 1×5 + 1×10으로 자름)"), ("pinhdr", "수 핀헤더 2.54 1×40 (화면 4핀)"), ("qt-conn", "QT 커넥터 (JST SH 4핀)"), ("gh6-conn", "GH 커넥터 6핀 SM06B-GHS-TB"),
          ("gh7-conn", "GH 커넥터 7핀 (ZE08)"), ("r100k-smd", "저항 100kΩ 1% 0805"), ("r1k-smd", "저항 1kΩ 1% 0805"), ("r15-smd", "저항 15Ω 0.5W 0805"), ("c100n-smd", "세라믹 100nF 50V 0805"),
          ("d4148", "다이오드 1N4148W (부저)"), ("q3904", "트랜지스터 MMBT3904 (부저)"), ("buzzer", "부저 MLT-8530")): pcb(a[0], C, a[1])
add("gh6-cable", K, "JST GH 6핀 케이블", (1, 1, 1), True, 10, 697, "10개 구매")
add("qt-qt", K, "QT 케이블 50mm (암-암)", (0, 2, 2), True, 4, 1800, "4개 구매, v2에서 안 씀", "디바이스마트")
add("qt-jumper", K, "QT 점퍼 케이블 200mm (암-점퍼핀)", (2, 0, 0), True, 2, 400, "", "디바이스마트")
pcb("ze08-cable", K, "ZE08 7핀 케이블")
add("dupont-mf", K, "듀폰 점퍼 암-수", (20, 0, 0), True, None, 23, unit="가닥")
add("wire", K, "전선 (실리콘 28AWG 등)", (1, 0, 0), kind="have", price=24200, note="50 m 묶음 값")
add("shrink", K, "열수축 튜브", (1, 0, 0), kind="have", price=2970, note="84개 묶음 값")
add("case-v2", M, "v2 케이스 (포맥스 32조각)", (1, 0, 0), False, 0, 35000, "2026-12-14 주문", ordered=1, unit="벌")
add("case-pcb", M, "PCB판 케이스", (0, 1, 1), False, 0, 35000, "도면 없음, 값은 어림", unit="벌")
add("foam", M, "양면 폼 테이프 1T", (1, 1, 1), True, kind="have", price=1800)
add("cloth", M, "천 테이프", (1, 0, 0), True, kind="have", price=36820, note="B2B 값")
pcb("nylon", M, "나일론 M2.5 볼트·서포트 1대분")
add("ldo-chip", X, "3.3V 레귤레이터 칩 (17 33S)", (0, 0, 0), True, None, note="PCB판 레귤레이터 예비")
add("insert", X, "황동 인서트 M3", (0, 0, 0), True, None, note="v2에서 선택, 지금은 안 씀")
add("dupont-ff", X, "듀폰 점퍼 암-암", (0, 0, 0), True, None, unit="가닥")
add("nodemcu-v3", X, "NodeMCU v3 (ESP8266)", (0, 0, 0), True, 2)
add("holder18650", X, "18650 홀더", (0, 0, 0), True, 10)
assert len({d["id"] for d in out}) == len(out)
(D / "items.json").write_text("[\n" + ",\n".join(json.dumps(d, ensure_ascii=False, separators=(",", ":")) for d in out) + "\n]\n", encoding="utf-8")
used = {r for r in rows if r}
print(len(out), "v2", sum(d["need"]["v2"] > 0 for d in out), "p68", sum(d["need"]["p68"] > 0 for d in out), "p63", sum(d["need"]["p63"] > 0 for d in out))
print("CSV", sum(int(float(r["SEN68 구성 수량"] or 0)) > 0 for r in rows.values()), sum(int(float(r["SEN63C 조합 수량"] or 0)) > 0 for r in rows.values()))
