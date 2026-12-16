"""PCB 인쇄 (실크) 표시. gen_schematic.py가 부품의 Silk 칸에 넣고, ../gen_silk.py가 ../silk.md 표를 만듦.

부품 하나 = (면, 값·이름, 극성·방향, 핀 이름, 비움·조건, 경고). 인쇄할 글자는 영문·숫자·기호만
면: F 앞 · B 뒤 · ? 레이아웃 때 정함
"""
# 극성·방향 그림
POL = {"+": "+ 쪽 구멍·패드 옆에 `+`", "K BAR": "캐소드 쪽에 굵은 선, 몸체 밖에 `K`", "DOT 1": "1번 핀 옆에 점, 몸체 밖",
       "BODY": "몸체 외곽선 (다리 수·꺾인 모서리로 방향이 보이게)", "SQ 1": "1번 핀 구멍은 네모 패드, 옆에 `1`", "USB <": "USB-C 쪽에 `USB <` (왼쪽 옆벽)"}
# 비움·조건: 인쇄 → (뜻, 실장하는 변형)
BO, SMT, ALT, BASE = {"ALT_BO", "BASE_BO"}, {"ALT_SMT", "BASE_SMT"}, {"ALT_BO", "ALT_SMT"}, {"BASE_BO", "BASE_SMT"}
EMPTY = {"DNP": ("**비움**. 평소 달지 않음 (Do Not Populate)", set()),
         "HOLES": ("구멍만 둠. 핀헤더는 필요할 때", set()),
         "IF QT4": ("비움. QT4 (SEN6x 보드용 5V 커넥터)를 쓸 때만", set()),
         "IF NO QT3": ("비움. SCD41 보드 (QT3)를 못 사서 보유 모듈을 꽂을 때만", set()),
         "IF J11": ("비움. J11 (1×4 소켓)을 달 때만", set()),
         "BOARD ONLY": ("센서를 보드로 쓸 때만 (칩을 안 달 때)", BO),
         "CHIP ONLY": ("센서 칩을 PCB에 바로 달 때만", SMT),
         "SEN68 ONLY": ("SEN68 구성만", ALT),
         "SEN63C ONLY": ("SEN63C 조합만", BASE),
         "SEN68+BOARD": ("SEN68 구성이고 SCD41을 보드로 쓸 때만", BO & ALT),
         "SEN63C+BOARD": ("SEN63C 조합이고 SGP40을 보드로 쓸 때만", BO & BASE),
         "SEN68+CHIP": ("SEN68 구성이고 칩을 달 때만", SMT & ALT),
         "SEN63C+CHIP": ("SEN63C 조합이고 칩을 달 때만", SMT & BASE),
         "LINKED": ("부품 없음. 처음부터 패턴으로 이어짐", None),
         "OPEN": ("부품 없음. 평소 열린 채 둠", None)}
WARN = {"CUT R1 FIRST": "5V를 넣기 전에 R1 패턴을 자름 (안 자르고 USB도 꽂으면 두 5V가 부딪힘)",
        "CUT LDO OUT FIRST": "불량 레귤레이터의 출력 (R2·R3·R4)을 먼저 자른 뒤 이음",
        "NO LDO ONLY": "LDO 빼고 잇기: 그 레일의 레귤레이터가 없거나 출력을 자른 뒤에만",
        "NOT WITH C1": "C1과 C2는 하나만", "NOT WITH C2": "C1과 C2는 하나만",
        "470u MODULE ONLY": "모듈 HW-764와 짝. TLV1117LV33 칩에는 전해 금지",
        "NOT WITH MODULE": "모듈 HW-764를 달면 비움 (몸통에 걸림)",
        "MODULE+470u / TLV+10u": "모듈은 470µF와, TLV1117LV33 칩은 세라믹 10µF와 짝. 둘 중 하나만",
        "R ONLY": "`R만`: 선으로 바로 잇지 말 것",
        "WIRE OK": "두 구멍 사이에 선 `-`을 그림: 선으로 이어도 됨",
        "CUT BOTH + SOLDER": "SDA↔SCL을 바꿀 때: 두 곳 다 자르고 두 곳 다 반대쪽을 납땜",
        "CUT BOTH + SOLDER, BEFORE BOARD": "위와 같음. 센서 보드를 달기 전에 (달면 손이 잘 안 닿음)",
        "CUT + SOLDER": "자르고 반대쪽을 납땜",
        "CHECK 1-2 POWER": "`1×4 전원 순서 확인!`: 모듈을 꽂기 전에 핀 1·2 전압을 잼",
        "R28+R29 / R30+R31": "나란히 둘만. R28·R30이나 R29·R31을 같이 달면 전원 단락",
        "5V! SEN6x ONLY": "`5V · SEN6x 전용`: 레귤레이터 없는 3.3V 보드를 꽂으면 고장",
        "CHIP OR BOARD": "칩 또는 보드 하나만 (I2C 주소가 같음)",
        "GH OR QT4": "SEN6x는 GH와 QT4 중 하나에만",
        "3V3 ONLY": "3.3V 커넥터. SEN6x 보드는 QT4에",
        "ZE08, NOT ZE08B": "ZE08B는 핀 순서가 달라 꽂으면 고장",
        "DO NOT JOIN 5V-3V3": "전원끼리 잇지 말 것. 점퍼선으로 5V를 3.3V에 이으면 ESP32 고장",
        "NO CONNECTION": "전기 연결 없음. 화면을 받치기만 함",
        "PMOS: CUT JP1": "Q1을 달 때는 JP1을 먼저 자름"}

D = {}


def a(refs, side, val, pol="", pin="", empty="", warn=""):
    for r in refs.split():
        assert r not in D, r
        D[r] = dict(side=side, val=val, pol=pol, pin=pin, empty=empty, warn=warn)


def names(ns, first=1):
    return " ".join(f"{k}={n}" for k, n in enumerate(ns.split(), first) if n != "-")


# ---- 1. 전원
a("C1", "F", "470u SMD", "+", empty="CHIP ONLY", warn="NOT WITH C2")
a("C2", "F", "1000u", "+", empty="BOARD ONLY", warn="NOT WITH C1")
a("R1", "F", "5V IN", empty="LINKED", warn="WIRE OK")
a("TP1", "?", "5V IN", warn="CUT R1 FIRST")
a("R5", "F", "A-B", empty="DNP", warn="CUT LDO OUT FIRST")
a("R6", "F", "B-C", empty="DNP", warn="CUT LDO OUT FIRST")
for i, k in enumerate("ABC"):
    c = k == "C"
    a(f"U{2 + i}", "F", f"HW-764 {k}", "BODY", "1=GND 2=OUT 3=VIN", "SEN68 ONLY" if c else "", "MODULE+470u / TLV+10u")
    a(f"R{2 + i}", "F", f"{k} OUT", empty="LINKED", warn="WIRE OK")
    a(f"C{3 + i}", "F", "10u", empty="DNP", warn="NOT WITH MODULE")
    a(f"C{6 + i}", "F", "10u/22uT", "+", empty="DNP", warn="NOT WITH MODULE")
    a(f"C{9 + i}", "F", f"470u {k}", "+", empty="SEN68 ONLY" if c else "", warn="470u MODULE ONLY")
    a(f"JP{16 + i}", "F", f"MCU 3V3 > {k}", empty="OPEN", warn="NO LDO ONLY")
# ---- 2. MCU·시험 핀 (NodeMCU 이름은 보드 인쇄 글자 그대로)
a("U1", "F", "NodeMCU-32S", "USB <", names("3V3 EN 36 39 34 35 32 33 25 26 27 14 12 GND 13 SD2 SD3 CMD 5V CLK SD0 SD1 15 2 0 4 16 17 5 18 19 GND 21 RX TX 22 23 GND"))
a("J1", "F", "", "", names("EN GND BOOT IO14 SDA SCL"), "HOLES")
a("J2", "F", "", "", "1=GND", "HOLES")
a("J3", "F", "", "", names("3V3_C 3V3_B 3V3_A 3V3_MCU"), "HOLES", "DO NOT JOIN 5V-3V3")
a("J4", "F", "", "", "1=5V", "HOLES", "DO NOT JOIN 5V-3V3")
# ---- 3. 전압 측정
for rail, rs, cp in (("5V", "R9 R10 R11", "C12"), ("A", "R12 R13", "C13"), ("B", "R14 R15", "C14"), ("C", "R16 R17", "C15")):
    a(rs, "F", f"100k {rail}", warn="R ONLY")
    a(cp, "F", "100n")
# ---- 4. 화면·부저
a("J5", "F", "TFT", "SQ 1", names("VCC GND CS RST DC MOSI SCK LED MISO TCLK TCS TDIN TDO TIRQ"))
a("J6", "F", "TFT SD", warn="NO CONNECTION")
a("R7", "F", "SCK", empty="LINKED", warn="WIRE OK")
a("R8", "F", "MOSI", empty="LINKED", warn="WIRE OK")
a("JP1", "?", "BL", empty="LINKED")
a("Q1", "?", "AO3401A", "BODY", empty="DNP", warn="PMOS: CUT JP1")
a("R25", "?", "10k", empty="DNP")
a("R22", "F", "15R", warn="R ONLY")
a("C16", "F", "47u", "+", empty="DNP")
a("D1", "F", "1N4148W", "K BAR")
a("BZ1", "F", "BUZZER", "+")
a("Q2", "F", "MMBT3904", "BODY")
a("R23", "F", "1k")
a("R24", "F", "4k7", empty="DNP")
for k, nm in enumerate("SCK MOSI MISO CS DC RST BL TCS TIRQ BUZ CO HCHO".split(), 2):
    a(f"TP{k}", "B", nm)
# ---- 5. I2C 커넥터
QT = names("GND 3V3 SDA SCL")
a("J7", "B", "QT1 SGP40", "DOT 1", QT, "SEN63C+BOARD", "3V3 ONLY")
a("J8", "B", "QT2 SHT45", "DOT 1", QT, "BOARD ONLY", "3V3 ONLY")
a("J9", "B", "QT3 SCD41", "DOT 1", QT, "SEN68+BOARD", "3V3 ONLY")
a("J10", "B", "GH SEN68/63C", "DOT 1", names("3V3 GND SDA SCL GND 3V3"), warn="GH OR QT4")
a("J11", "B", "SCD41 MODULE", "SQ 1", names("GND 3V3 SCL SDA"), "IF NO QT3", "CHECK 1-2 POWER")
a("R28 R29 R30 R31", "B", "0R", empty="IF J11", warn="R28+R29 / R30+R31")
a("C17", "?", "100n", empty="DNP")
a("R18 R20", "F", "10k SDA", empty="CHIP ONLY", warn="R ONLY")
a("R19 R21", "F", "10k SCL", empty="CHIP ONLY", warn="R ONLY")
for refs, nm, w in (("JP2 JP3", "QT1", ""), ("JP4 JP5", "QT2", ""), ("JP6 JP7", "QT3", ", BEFORE BOARD"), ("JP8 JP9", "GH", ", BEFORE BOARD"),
                    ("JP10 JP11", "J11", ""), ("JP12 JP13", "QT4", ", BEFORE BOARD")):
    a(refs, "B", f"{nm} SDA/SCL", empty="LINKED", warn="CUT BOTH + SOLDER" + w)
# ---- 6. QT4, 칩
a("J12", "B", "QT4 SEN6x", "DOT 1", names("GND 5V SDA SCL"), "IF QT4", "5V! SEN6x ONLY")
a("Q3 Q4", "F", "BSS138", "BODY", empty="IF QT4")
a("R26 R27", "F", "22k", empty="IF QT4")
a("U5", "B", "SHT45", "DOT 1", empty="CHIP ONLY", warn="CHIP OR BOARD")
a("U6", "B", "SCD41", "DOT 1", empty="SEN68+CHIP", warn="CHIP OR BOARD")
a("U7", "B", "SGP40", "DOT 1", empty="SEN63C+CHIP", warn="CHIP OR BOARD")
a("R32 R33 R34", "B", "0R", empty="CHIP ONLY")
a("C18", "B", "100n", empty="CHIP ONLY")
a("R35 R36 R37", "B", "0R", empty="SEN68+CHIP")
a("C19", "B", "100n", empty="SEN68+CHIP")
a("C20", "B", "10u", empty="SEN68+CHIP")
a("R38", "B", "4R7", empty="SEN63C+CHIP")
a("C21 C22", "B", "1u", empty="SEN63C+CHIP")
# ---- 7. 가스 센서
a("J13", "B", "ZE07-CO", "BODY", "5=GND 7=RXD 8=TXD 14=GND 15=5V")
a("J14", "B", "ZE08-CH2O", "DOT 1", "3=GND 4=5V 5=RXD 6=TXD", "SEN63C ONLY", "ZE08, NOT ZE08B")
a("JP14", "B", "ZE07 TX/RX", empty="LINKED", warn="CUT + SOLDER")
a("JP15", "B", "ZE08 TX/RX", empty="LINKED", warn="CUT + SOLDER")

# 회로도에 없는 인쇄 (면, 인쇄, 뜻, 자리)
BOARD = [("F B", "AQMON PCB v0.1 2026-__", "판 이름·버전·날짜", "빈 곳"),
         ("F B", "FRONT / BACK", "화면 쪽 / 센서 쪽", "위 변 가까이"),
         ("F B", "DNP = LEAVE EMPTY", "약어 풀이 한 줄", "앞: NodeMCU 밑 / 뒤: SEN68 자리"),
         ("F", "USB <", "NodeMCU의 USB-C 쪽", "왼쪽 변"),
         ("F", "ANTENNA - NO METAL", "안테나 자리", "오른쪽 변, NodeMCU 밑"),
         ("F", "외곽선 + TIE x2", "1000µF를 눕히는 자리와 케이블 타이 구멍", "C2 둘레"),
         ("B", "외곽선 + SHT45 (+SGP40) M2.5", "보드 자리와 볼트", "왼쪽 아래"),
         ("B", "외곽선 + SCD41 M2.5", "보드 자리와 볼트", "오른쪽 위"),
         ("B", "외곽선 + SEN6x BOARD M2.5 (IF QT4)", "보드 자리와 볼트, 평소 비움", "왼쪽 위"),
         ("B", "외곽선 + ZE08 M2 (SEN63C ONLY)", "모듈 자리와 볼트", "오른쪽 위, SCD41과 겹침"),
         ("B", "외곽선 + ZE07", "센서 몸통이 놓이는 방향", "왼쪽 가운데"),
         ("B", "SEN68/63C ON REAR WALL", "센서가 뒷벽에 붙는 자리", "오른쪽 아래"),
         ("F", "5V 4.7 MIN / 3V3 3.20-3.40", "시험 핀에서 나와야 하는 전압", "오른쪽 시험 핀 옆, 자리가 되면")]


def text(ref):
    d = D[ref]
    return " | ".join([f"SIDE {d['side']}"] + [f"{k} {d[v]}" for k, v in (("VAL", "val"), ("POL", "pol"), ("PIN", "pin"), ("EMPTY", "empty"), ("WARN", "warn")) if d[v]])


for r_, d_ in D.items():
    assert d_["pol"] in {"", *POL} and d_["empty"] in {"", *EMPTY} and d_["warn"] in {"", *WARN}, (r_, d_)
