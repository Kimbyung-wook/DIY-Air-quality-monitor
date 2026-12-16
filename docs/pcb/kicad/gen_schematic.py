"""PCB판 회로도 생성기 (KiCad 10). 실행: python docs/pcb/kicad/gen_schematic.py

기준: docs/pcb/concept.md (배치 851b27e). 회로는 아래 시트 부분에서 고치고 다시 실행.
KiCad에서 손으로 고치면 다시 실행할 때 지워짐. 실행 뒤 check_schematic.py로 ERC와 핀을 대조.
"""
import json
from pathlib import Path

import silk_data
from gen_footprints import FP
from schlib import Project, Sheet

HERE = Path(__file__).parent
V = ["ALT_BO", "ALT_SMT", "BASE_BO", "BASE_SMT"]      # 첫째가 기본 변형
ALT, BASE, BO, SMT = V[:2], V[2:], [V[0], V[2]], [V[1], V[3]]
P = Project("aqmon-pcb", "2026-12-15", "0.1 초안", "DIY 공기질 측정기 · PCB판", V)
P.fps = {r: f"aqmon:{n}" for r, n in FP.items()}     # 전용 풋프린트 (시험, 실측 뒤 확정)
P.silk = silk_data.text     # 부품마다 Silk 칸 (인쇄 표시, ../silk.md)
L = P.lib
OWN = "aqmon:"

# ------------------------------------------------------------------ 심볼
for rail in ("+5V_MCU", "+3V3_MCU", "+3V3_A", "+3V3_B", "+3V3_C"):
    L.power(rail)
# R_CUT = 처음부터 패턴으로 이어진 저항 자리 (옆의 선이 그 패턴)
b = L.get("Device:R")["body"].replace('"R_', '"R_CUT_').replace('"R"', '"R_CUT"')
i = b.index('(symbol "R_CUT_0_1"') + len('(symbol "R_CUT_0_1"')
b = (b[:i] + " (polyline (pts (xy 0 2.54) (xy 1.9 2.54) (xy 1.9 -2.54) (xy 0 -2.54)) (stroke (width 0.35) (type default)) (fill (type none)))"
     + b[i:]).replace('(property "Reference" "R_CUT"', '(property "Reference" "R"')
L.add_own("R_CUT", b)

NL = ["3V3", "EN", "IO36/VP", "IO39/VN", "IO34", "IO35", "IO32", "IO33", "IO25", "IO26", "IO27", "IO14", "IO12", "GND",
      "IO13", "SD2", "SD3", "CMD", "5V"]
NR = ["GND", "IO23", "IO22", "TX0", "RX0", "IO21", "GND", "IO19", "IO18", "IO5", "IO17", "IO16", "IO4", "IO0", "IO2",
      "IO15", "SD1", "SD0", "CLK"]


def gpio_type(s):
    if s in ("3V3", "5V"):
        return "power_out"
    if s == "GND" or not s.startswith("IO"):
        return "passive"
    return "input" if s[2:4] in ("34", "35", "36", "39") else "bidirectional"


def ps(*a):
    return [(k, nm, "passive") for k, nm in a]


L.box("NodeMCU-32S", "U", [(k, s, gpio_type(s)) for k, s in enumerate(NL, 1)],
      [(39 - k, s, gpio_type(s)) for k, s in enumerate(NR, 1)], w=30.48,
      desc="ESP-32S 개발 보드, 1x19 암 소켓 2줄. 핀 번호는 Ai-Thinker 사양서 (1 = 안테나 쪽 3V3, 19 = USB 쪽 5V, 20 = CLK, 38 = GND)")
L.box("LDO_3V3", "U", [(3, "IN", "power_in")], [(2, "OUT", "power_out")], [(1, "GND", "power_in")], w=15.24,
      desc="SOT-223 (1 GND, 2 OUT = 탭, 3 IN) + 모듈 HW-764 구멍 3개 겸용")
TFT = ["VCC", "GND", "CS", "RESET", "DC", "SDI(MOSI)", "SCK", "LED", "SDO(MISO)", "T_CLK", "T_CS", "T_DIN", "T_DO", "T_IRQ"]
L.box("TFT24_14P", "J", ps(*enumerate(TFT, 1)), w=20.32, desc="2.4인치 화면 1x14 긴 암 소켓")
L.box("TFT24_SD4P", "J", ps(*enumerate(["SD_CS", "SD_MOSI", "SD_MISO", "SD_SCK"], 1)), w=17.78, desc="화면 아래쪽 받침 소켓. 전기 연결 없음")
L.box("QT_1x04", "J", ps((2, "V+"), (3, "SDA"), (4, "SCL"), (1, "GND"), ("MP", "MP")), w=15.24,
      desc="STEMMA QT (JST SH 1x4): 1 GND, 2 V+, 3 SDA, 4 SCL")
L.box("GH_SEN6x_1x06", "J", ps((1, "VDD"), (6, "VDD"), (3, "SDA"), (4, "SCL"), (2, "GND"), (5, "GND"), ("MP", "MP")), w=15.24,
      desc="JST GH 1x6, SEN6x 핀 순서 (데이터시트 표 17)")
L.box("SCD41_MOD_1x04", "J", ps((1, "1 (GND)"), (2, "2 (VDD)"), (3, "3 (SCL)"), (4, "4 (SDA)")), w=17.78,
      desc="보유 SCD41 모듈 소켓. 괄호 = 사진에서 읽은 순서, 실물 확인 필요")
L.box("SGP40", "U", [(1, "VDD", "power_in"), None, (3, "SDA", "bidirectional"), (6, "SCL", "input")], [(5, "VDDH", "power_in")],
      [(2, "VSS", "power_in"), (4, "n/a", "passive"), (7, "EP", "passive")], w=20.32, desc="SGP40-D-R4, DFN-6 (데이터시트 v1.2 표 6)")
L.box("ZE07-CO", "J", ps((15, "Vin"), (8, "TXD"), (7, "RXD"), (5, "GND"), (14, "GND")),
      ps((1, "예약"), (2, "NC"), (3, "예약"), (4, "예약"), (6, "NC"), (9, "예약"), (10, "DAC"), (11, "NC"), (12, "NC"), (13, "NC")), w=20.32,
      desc="2.0 간격 암 소켓 1x5 + 1x10 (매뉴얼 v1.7 Fig 2)")
L.box("ZE08-CH2O", "J", ps((4, "Vin"), (6, "TXD"), (5, "RXD"), (3, "GND"), ("MP", "MP")), ps((1, "HD"), (2, "DAC"), (7, "PWM")), w=17.78,
      desc="1.25 7핀 케이블 (매뉴얼 표 2). 커넥터 종류·케이블 순서 실물 확인")
for nm, names in (("TEST_1x06", ["EN", "GND", "BOOT", "IO14", "SDA", "SCL"]), ("TEST_1x04", ["3V3_C", "3V3_B", "3V3_A", "3V3_MCU"]), ("TEST_1x01", ["1"])):
    L.box(nm, "J", ps(*enumerate(names, 1)), w=15.24, desc="시험 핀 2.54 수 핀헤더")

# ------------------------------------------------------------------ 품번 (LCSC 조회 2026-12-15)
# 사용자가 인두·열풍기로 납땜 (DEC-PCB-14) → 저항·세라믹은 0805 이상, 패드가 긴 HandSolder 풋프린트
R08 = "Resistor_SMD:R_0805_2012Metric_Pad1.20x1.40mm_HandSolder"
C08 = "Capacitor_SMD:C_0805_2012Metric_Pad1.18x1.45mm_HandSolder"
SOT23 = "Package_TO_SOT_SMD:SOT-23_Handsoldering"
PN = {"0R": ("0805W8F0000T5E", "C17477"), "100k 1%": ("0805W8F1003T5E", "C149504"), "10k 1%": ("0805W8F1002T5E", "C17414"),
      "4.7k 1%": ("0805W8F4701T5E", "C17673"), "1k 1%": ("0805W8F1001T5E", "C17513"),
      "100nF 50V": ("CC0805KRX7R9BB104", "C49678"), "10uF 25V": ("CL21A106KAYNNNE", "C15850")}


def pn(val, **kw):
    f = dict(kw)
    if val in PN:
        f.setdefault("MPN", PN[val][0])
        f.setdefault("LCSC", PN[val][1])
    return f


SITE = iter(range(1, 23))


def r(s, ref, val, x, y, h=False, fit=None, site=False, cut=False, **kw):
    f = pn(val, **kw)
    if site:
        f["Site"] = f"저항 자리 {next(SITE)}/22"
        f["Footprint_TODO"] = "0805 + 2.54 구멍 2개 (Ø0.9) 겸용" + (", 패드 사이를 얇은 패턴으로 이음" if cut else "")
    return s.sym(OWN + "R_CUT" if cut else "Device:R", ref, val, x, y, 90 if h else 0, fp="" if site else R08, fields=f, fit=fit,
                 bom=not cut, rv=(0, -3.81 if cut else -2.54, None) if h else None, vv=(0, 2.54, None) if h else None)


def c(s, ref, val, x, y, pol=False, fp=C08, fit=None, **kw):
    return s.sym("Device:C_Polarized" if pol else "Device:C", ref, val, x, y, fp=fp, fields=pn(val, **kw), fit=fit)


def bx(s, name, ref, val, x, y, fp="", fit=None, bom=True, **kw):
    w, top, h = L.defs[OWN + name]["box"]
    return s.sym(OWN + name, ref, val, x, y, fp=fp, fit=fit, bom=bom, fields=kw,
                 rv=(-w / 2, -top - 3.81, "left"), vv=(-w / 2, -top - 1.27, "left"))


def jp3(s, ref, x, y, mirror=None, **kw):
    k = -1 if mirror else 1
    return s.sym("Jumper:SolderJumper_3_Bridged12", ref, "1-2 이어짐", x, y, mirror=mirror, bom=False,
                 fp="aqmon:JP3_Bridged12", fields=kw, rv=(0, -3.81 * k, None), vv="hide")


def left(s, at, name, d=5.08, loc=False):
    e = (round(at[0] - d, 4), at[1])
    s.wire(at, e)
    (s.label if loc else s.glabel)(name, e, "l")


def right(s, at, name, d=5.08, loc=False):
    e = (round(at[0] + d, 4), at[1])
    s.wire(at, e)
    (s.label if loc else s.glabel)(name, e, "r")


def tp(s, ref, at, what):
    s.sym("Connector:TestPoint", ref, what, *at, bom=False, fp="TestPoint:TestPoint_Pad_D1.5mm", vv="hide", rv=(1.9, -3.2, "left"))


def up(s, name, at, d=2.54):
    e = (at[0], round(at[1] - d, 4))
    s.wire(at, e)
    s.pwr(name, e)


def flag(s, at):
    s.pwr("PWR_FLAG", at, flag=True)


def gnd(s, at):
    s.pwr("GND", at)


COM = ("기준 docs/pcb/concept.md (851b27e), 핀 DES-HW-03 · pins_nodemcu32s.h", "기본 변형 ALT_BO. X 표시 = 기본 변형에서 안 다는 부품",
       "생성기 docs/pcb/kicad/gen_schematic.py — KiCad에서 고치면 다음 생성 때 지워짐")


def sheet(key, title):
    s = Sheet(P, key, title, comments=COM)
    P.sheets.append(s)
    return s


P.root = root = Sheet(P, "aqmon-pcb", "0. 전체 (시트 목록)", comments=COM)

# ================================================================== 1. 전원
s = sheet("1-power", "1. 전원: 5V 입력과 센서용 3.3V 세 레일")
s.frame(12.7, 12.7, 190.5, 72.39, "5V 입력: NodeMCU의 USB-C → 5V 핀 → PCB 5V")
y = 45.72
s.pwr("+5V_MCU", (30.48, y))
R = r(s, "R1", "패턴", 45.72, y, h=True, site=True, cut=True, 메모="자르면 보드 5V와 PCB 5V가 끊김 (외부 5V·전류 측정). 다시 이을 때 0Ω이나 선")
s.wire((30.48, y), R.p(1))
s.wire(R.p(2), (165.1, y))
C = c(s, "C1", "470uF 16V", 63.5, y + 3.81, True, "Capacitor_SMD:CP_Elec_8x10.5", SMT, 메모="실장형만 (1000uF 자리 뒤가 SHT45 칩이라 큰 몸체를 피함). C2를 달면 뺌")
gnd(s, C.p(2))
C = c(s, "C2", "1000uF", 91.44, y + 3.81, True, "", BO, 메모="보유 전해 (기본). 달면 C1을 뺌",
      Footprint_TODO="눕힘 Ø10.3x17.5, 구멍 간격 5.0 + 케이블 타이 구멍 2")
gnd(s, C.p(2))
tp(s, "TP1", (119.38, y), "5V IN")
s.text(112, 34, "TP1 = 5V IN 패드", 1.6)
s.pwr("+5V", (147.32, y))
flag(s, (165.1, y))
s.text(16, 64, "[주의] R1을 안 자른 채 TP1에 5V를 넣고 USB도 꽂으면 두 5V가 부딪힘. TP1에 5V를 넣을 때는 R1 패턴을 먼저 자름.\n"
       "C1과 C2는 하나만. 5V: 정상 4.7~5.2V (부하 때 5V 핀 전압 실측 필요), 피크 약 0.72A (어림)", 1.6)

s.frame(207.01, 12.7, 200.66, 72.39, "레일 잇기 (평소 모두 비움)")
y = 30.48
s.pwr("+3V3_A", (226.06, y)); s.pwr("+3V3_B", (279.4, y)); s.pwr("+3V3_C", (332.74, y))
R5 = r(s, "R5", "0R", 252.73, y, h=True, fit=[], site=True)
R6 = r(s, "R6", "0R", 306.07, y, h=True, fit=[], site=True)
s.wire((226.06, y), R5.p(1)); s.wire(R5.p(2), (279.4, y)); s.wire((279.4, y), R6.p(1)); s.wire(R6.p(2), (332.74, y))
s.text(211, 38.5, "레귤레이터 하나가 불량일 때: 그 레일의 출력 패턴 (R2·R3·R4)을 먼저 자른 뒤 R5·R6에 0Ω이나 선.\n자르지 않고 이으면 불량 레귤레이터가 옆 레일을 끌어내림", 1.5)
y = 58.42
for i, k in enumerate("ABC"):      # 레일마다 따로 옮길 수 있게 하나씩 (REQ-PCB-13)
    x = round(223.52 + 63.5 * i, 4)
    s.pwr("+3V3_MCU", (x, y))
    JP = s.sym("Jumper:SolderJumper_2_Open", f"JP{16 + i}", "열림", x + 20.32, y, bom=False, rv=(0, -3.81, None), vv="hide",
               fields=dict(Description=f"레일 {k}를 NodeMCU 3.3V에 이음", Footprint_TODO="패드 1.5x2.0 두 개, 사이 0.4 (납이나 선)"))
    s.wire((x, y), JP.p(1)); s.wire(JP.p(2), (x + 40.64, y)); s.pwr(f"+3V3_{k}", (x + 40.64, y))
s.text(211, 66, "JP16·17·18: 그 레일만 NodeMCU 3.3V로 받음. [주의] 그 레일의 레귤레이터를 안 달았거나 R2·R3·R4를 자른 뒤에만 납땜\n"
       "(두 레귤레이터 출력이 부딪힘). 실크 'LDO 빼고 잇기'\n"
       "보드 레귤레이터 약 800mA (부품 미확인): MCU 약 340 + SEN6x 110~200 + SCD41 205 → 셋 다 옮기면 여유 약 50mA.\n"
       "B (4mA)부터, A와 C는 되도록 하나만. 전압 측정은 레일 쪽에서 재므로 그대로 동작", 1.5)

y = 129.54
for i, (k, who) in enumerate((("A", "SEN6x (GH 6핀), 피크 약 0.2A"), ("B", "SHT45·SGP40·I2C 풀업, 약 4mA"), ("C", "SCD41, 피크 0.205A"))):
    ox = (15.24, 147.32, 279.4)[i]
    fit = ALT if k == "C" else None
    s.frame(ox - 2.54, 88.9, 129.54, 78.74, f"레일 {k}: {who}" + (" — SEN68 구성만" if k == "C" else ""))
    s.pwr("+5V", (ox + 7.62, y))
    U = bx(s, "LDO_3V3", f"U{i + 2}", "HW-764", ox + 41.91, y, "", fit, MPN="AMS1117-3.3 모듈 (보유)",
           Footprint_TODO="HW-764 모듈 구멍 3개 + SOT-223-3 (탭 = 핀 2) 겸용", 메모="기본 (다) 보유 모듈, 세워 납땜. 예비 (가) TLV1117LV33DCYR, LCSC C15578")
    s.wire((ox + 7.62, y), U.p(3))
    C = c(s, f"C{3 + i}", "10uF 25V", ox + 17.78, y + 3.81, fit=[], 메모="(가)·(나) 칩일 때만. 모듈에는 세라믹이 있음")
    gnd(s, C.p(2)); gnd(s, U.p(1))
    R = r(s, f"R{2 + i}", "패턴", ox + 105.41, y, h=True, site=True, cut=True)
    s.wire(U.p(2), R.p(1))
    C = c(s, f"C{6 + i}", "10uF 16V X7R", ox + 58.42, y + 3.81, fp="", fit=[], pol=True, MPN="C3216X7R1C106KT000N", LCSC="C342827",
          Footprint_TODO="1206 세라믹 + 탄탈 B (3528) 겸용", 메모="(다) 기본은 비움 (모듈에 걸림) / (가) 세라믹 (극성 없음) / (나) 탄탈 22uF")
    gnd(s, C.p(2))
    C = c(s, f"C{9 + i}", "470uF", ox + 86.36, y + 3.81, pol=True, fp="Capacitor_THT:CP_Radial_D8.0mm_P3.50mm", fit=fit,
          메모="(다) 보유 모듈과 함께 (기본). 보유 전해 Ø8.2x12. (가)에서는 금지")
    gnd(s, C.p(2))
    s.label(f"LDO_{k}_OUT", (ox + 63.5, y), "r")
    s.wire(R.p(2), (ox + 123.19, y))
    s.pwr(f"+3V3_{k}", (ox + 113.03, y)); flag(s, (ox + 123.19, y))
s.text(14, 160, "R2·R3·R4는 처음부터 패턴으로 이어짐 (부품 없음). 끊을 때 자르고, 다시 이을 때 0Ω이나 선", 1.6)
s.frame(12.7, 171.45, 215.9, 72.39, "레귤레이터와 출력 캡은 짝으로 (세 레일 같음)")
s.text(16, 181, "(다) 기본: 보유 모듈 HW-764 → C9~C11 470uF 필수. C3~C8은 비움 (모듈에 세라믹이 있고 몸통에 걸림)\n"
       "(가) 예비: TLV1117LV33 → C3~C8 세라믹 10uF. C9~C11 전해 금지 (TI 데이터시트)\n"
       "(나) 예비: 보유 칩 '2601L / 17 33S' (1117 계열로 추정) → C3~C5 세라믹 + C6~C8 탄탈 22uF (ESR 0.033~2.2Ω)\n\n"
       "한 레일에는 셋 중 하나만. [주의] (나)·(다)는 최대 드롭아웃 1.15V라 5V 핀이 4.7V 이상이어야 함 (실측 전). 모자라면 (가)로\n"
       "SOT-223: 1 GND · 2 OUT (탭) · 3 IN. 모듈: 앞에서 봐서 왼쪽부터 GND · OUT · VIN (실물 확인 필요)\n"
       "센서 3.3V: 정상 3.20~3.40V. SEN6x 하한 3.15V", 1.7)
s.text(240, 176, "공통 표기\n저항 0805 1% 0.125W · 세라믹 X7R/X5R\n+3V3_MCU는 보드 레귤레이터 출력, 센서 레일과 잇지 않음 (예비 JP16~18은 열림)\nGND는 공통", 1.7)
flag(s, (350.52, 200.66)); s.wire((350.52, 200.66), (350.52, 205.74)); gnd(s, (350.52, 205.74))

# ================================================================== 2. MCU
s = sheet("2-mcu", "2. MCU: NodeMCU-32S 소켓과 시험 핀")
U1 = bx(s, "NodeMCU-32S", "U1", "NodeMCU-32S (보유, 소켓)", 209.55, 120.65, MPN="암 소켓 2.54 1x19 H7.1 x2",
        Footprint_TODO="1x19 암 소켓 2줄, 줄 간격 22.86 (실측 필요)")
IO = {"IO36/VP": "ADC_3V3_B", "IO39/VN": "ADC_3V3_C", "IO34": "ADC_5V", "IO35": "ADC_3V3_A", "IO32": "TFT_BL", "IO33": "TOUCH_CS",
      "IO25": "TFT_RST", "IO26": "TFT_DC", "IO27": "TFT_CS", "IO14": "IO14_SPARE", "IO13": "BUZZER", "EN": "EN", "IO0": "BOOT",
      "IO23": "TFT_MOSI", "IO22": "SCL", "IO21": "SDA", "IO19": "SPI_MISO", "IO18": "TFT_SCK", "IO17": "ZE08_RX", "IO16": "ZE07_RX", "IO4": "TOUCH_IRQ"}
for col, names, put in ((range(1, 20), NL, left), (range(38, 19, -1), NR, right)):
    for num, nm in zip(col, names):
        if nm in IO:
            put(s, U1.p(num), IO[nm], 7.62)
        elif nm not in ("3V3", "5V", "GND"):
            s.nc(U1.p(num))
x1, x2 = U1.p(1)[0], U1.p(38)[0]
yy = {k: U1.p(k)[1] for k in (1, 19, 14, 38, 32)}
s.wire(U1.p(1), (x1 - 5.08, yy[1])); up(s, "+3V3_MCU", (x1 - 5.08, yy[1]))
s.wire(U1.p(19), (x1 - 27.94, yy[19])); up(s, "+5V_MCU", (x1 - 27.94, yy[19]))
s.wire(U1.p(14), (x1 - 38.1, yy[14])); gnd(s, (x1 - 38.1, yy[14]))
s.wire(U1.p(38), (x2 + 38.1, yy[38]), (x2 + 38.1, yy[32])); s.wire(U1.p(32), (x2 + 38.1, yy[32])); gnd(s, (x2 + 38.1, yy[32]))
s.frame(140.97, 68.58, 137.16, 91.44, "NodeMCU-32S (위 = 안테나 쪽, 아래 = USB-C 쪽)")

s.frame(15.24, 68.58, 91.44, 50.8, "왼쪽 시험 핀 1×6 (화면 왼쪽)")
J = bx(s, "TEST_1x06", "J1", "1x6 수 핀헤더", 78.74, 97.79, "aqmon:TestHole_1x06", [], MPN="2.54 1x6 수 핀헤더", LCSC="C37208")
for num, nm in ((1, "EN"), (3, "BOOT"), (4, "IO14_SPARE"), (5, "SDA"), (6, "SCL")):
    left(s, J.p(num), nm)
x, y = J.p(2)
s.wire((x, y), (x - 30.48, y)); gnd(s, (x - 30.48, y))
s.text(15.24, 122, "EN–GND 잇기 = 리셋. GND–BOOT에 점퍼 캡 = 업로드 모드\n(D27 PM 임시 기본값: PCB 버튼 없음)\nIO14: 남는 핀. 다른 신호를 옮길 때 씀\n기본은 구멍만 (점퍼 핀을 꽂아 잼). 자주 쓰거나 캡을 꽂으려면 핀헤더를 납땜", 1.7)

s.frame(307.34, 68.58, 99.06, 91.44, "오른쪽 시험 핀 (화면 오른쪽)")
H1 = "aqmon:TestHole_1x01"
J = bx(s, "TEST_1x01", "J2", "GND 1x1", 382.27, 88.9, H1, [], MPN="2.54 1x1 수 핀헤더")
x, y = J.p(1)
s.wire((x, y), (x - 7.62, y)); gnd(s, (x - 7.62, y))
J = bx(s, "TEST_1x04", "J3", "3.3V 1x4", 382.27, 120.65, "aqmon:TestHole_1x04", [], MPN="2.54 1x4 수 핀헤더")
for k, nm in enumerate(("+3V3_C", "+3V3_B", "+3V3_A", "+3V3_MCU"), 1):
    x, y = J.p(k)
    xk = round(x - 7.62 - (k - 1) * 12.7, 4)
    s.wire((x, y), (xk, y), (xk, 110.49)); s.pwr(nm, (xk, 110.49))
J = bx(s, "TEST_1x01", "J4", "5V 1x1", 382.27, 147.32, H1, [], MPN="2.54 1x1 수 핀헤더")
x, y = J.p(1)
s.wire((x, y), (x - 7.62, y)); up(s, "+5V", (x - 7.62, y))
s.text(307.34, 163, "PCB에서는 아래부터 GND · 빈칸 · 3V3_C · 3V3_B · 3V3_A · 3V3_MCU · 빈칸 · 5V\n[주의] 5V를 3.3V에 이으면 ESP32 고장.\n3V3_MCU와 레일을 잇는 것은 그 레일의 LDO가 없을 때만, 잠깐 시험용\n기본은 구멍만 (핀헤더는 필요할 때)", 1.7)
s.frame(15.24, 182.88, 215.9, 55.88, "핀 규칙")
s.text(19, 192, "핀 배정: DES-HW-03 · firmware/include/pins_nodemcu32s.h 그대로 + 부저 13, ZE08 수신 17, 레일 B·C 전압 36·39\n"
       "비움: IO2·5·12·15 (부팅 설정), TX0·RX0 (USB 로그), SD2·SD3·CMD·SD1·SD0·CLK (내장 플래시)\n"
       "BOOT (IO0): 시험 핀에만. 보드의 BOOT 버튼과 같은 선\n"
       "ADC는 ADC1 (34·35·36·39)만: ADC2는 Wi-Fi와 충돌\n"
       "ZE07·ZE08로 보내는 선 없음 (DEC-HW-09)\n"
       "핀을 옮겨야 할 때: 그 신호 패턴을 자르고 IO14로 이음", 1.7)

# ================================================================== 3. 전압 측정
s = sheet("3-vsense", "3. 전압 측정: 5V와 센서 3.3V 세 레일")
rn, cn = 9, 12
for i, (rail, net, gp, txt) in enumerate((("+5V", "ADC_5V", 34, "분압비 3.0 → 핀 1.67V"), ("+3V3_A", "ADC_3V3_A", 35, "분압비 2.0 → 핀 1.65V"),
                                          ("+3V3_B", "ADC_3V3_B", 36, "분압비 2.0 → 핀 1.65V"), ("+3V3_C", "ADC_3V3_C", 39, "분압비 2.0. SEN63C 조합은 0V가 정상"))):
    x = round(35.56 + 97.79 * i, 4)
    s.frame(x - 20.32, 25.4, 93.98, 109.22, f"{rail[1:]} → GPIO {gp}")
    s.text(x - 18.5, 34, txt, 1.8)
    s.pwr(rail, (x, 53.34 if rail == "+5V" else 64.77))
    for yc in ((57.15, 68.58) if rail == "+5V" else (68.58,)):
        R = r(s, f"R{rn}", "100k 1%", x, yc, site=True); rn += 1
        if yc == 57.15:
            s.wire(R.p(2), (x, 64.77))
    s.wire((x, 72.39), (x, 78.74))
    R = r(s, f"R{rn}", "100k 1%", x, 82.55, site=True); rn += 1
    gnd(s, R.p(2))
    C = c(s, f"C{cn}", "100nF 50V", x + 22.86, 82.55); cn += 1
    s.wire((x, 76.2), (x + 22.86, 76.2), C.p(1)); gnd(s, C.p(2))
    right(s, (round(x + 22.86, 4), 76.2), net, 5.08)
s.text(15.24, 145, "저항 9개 모두 100k 1%. 선으로 바로 이으면 안 되는 자리 (실크 'R만'): 5V 위쪽 둘 (R9·R10)을 다 이으면 GPIO 34 고장\n"
       "저항·캡은 ESP32 핀 가까이, 재는 선은 레일의 커넥터 쪽에서 이음\n"
       "펌웨어 (PCB판만): 5V 분압비 2.0 → 3.0, 레일 B·C 채널 추가, AQ_HAS_VSENSE = 1", 1.8)

# ================================================================== 4. 화면·부저
s = sheet("4-display", "4. 화면·터치·부저")
s.frame(12.7, 12.7, 121.92, 88.9, "화면 14핀 소켓")
J = bx(s, "TFT24_14P", "J5", "2.4\" TFT + 터치", 110.49, 54.61, MPN="ESQ-114-33-L-S", Manufacturer="Samtec",
       Footprint_TODO="1x14 2.54 긴 암 소켓 16.13, 받침 소켓과 73.01 (실측 필요)")
for num, nm, loc in ((3, "TFT_CS", 0), (4, "TFT_RST", 0), (5, "TFT_DC", 0), (6, "TFT_MOSI_D", 1), (7, "TFT_SCK_D", 1), (8, "TFT_LED_D", 1), (9, "SPI_MISO", 0),
                     (10, "TFT_SCK_D", 1), (11, "TOUCH_CS", 0), (12, "TFT_MOSI_D", 1), (13, "SPI_MISO", 0), (14, "TOUCH_IRQ", 0)):
    left(s, J.p(num), nm, 27.94 if loc else 7.62, bool(loc))
x, y = J.p(1)
s.wire((x, y), (x - 5.08, y)); up(s, "+5V", (x - 5.08, y))
x, y = J.p(2)
s.wire((x, y), (x - 60.96, y)); gnd(s, (x - 60.96, y))
s.text(15, 88, "VCC는 5V (모듈 자체 레귤레이터, DEC-PWR-07), 신호는 3.3V\n핀 순서: lcdwiki MSP2402. 보유 화면의 인쇄 글자와 대조 필요", 1.6)

s.frame(138.43, 12.7, 88.9, 88.9, "SCK·MOSI 직렬 (신호 울림 대비)")
for ref, nm, y in (("R7", "TFT_SCK", 38.1), ("R8", "TFT_MOSI", 58.42)):
    R = r(s, ref, "패턴", 182.88, y, h=True, site=True, cut=True)
    left(s, R.p(1), nm); right(s, R.p(2), nm + "_D", loc=True)
s.text(141, 76, "처음부터 이어짐. 울리면 자르고 22~33Ω\n터치 (T_CLK·T_DIN)도 이 뒤에서 나눔", 1.6)

s.frame(231.14, 12.7, 88.9, 88.9, "백라이트")
JP = s.sym("Jumper:SolderJumper_2_Bridged", "JP1", "이어짐", 271.78, 33.02, bom=False, fp="Jumper:SolderJumper-2_P1.3mm_Bridged_Pad1.0x1.5mm",
           rv=(0, -3.81, None), vv="hide")
left(s, JP.p(1), "TFT_BL"); right(s, JP.p(2), "TFT_LED_D", loc=True)
Q = s.sym("Transistor_FET:Q_PMOS_GSD", "Q1", "AO3401A", 283.21, 62.23, mirror="x", fp=SOT23, fit=[],
          fields=dict(MPN="AO3401A", 메모="백라이트 전류가 크면 달고 JP1을 자름. 켬·끔이 반대가 됨"), rv=(6.35, -1.27, "left"), vv=(6.35, 1.27, "left"))
R = r(s, "R25", "10k 1%", 267.97, 57.15, fit=[])
s.wire(Q.p(1), (267.97, 62.23)); s.wire((267.97, 62.23), R.p(2)); left(s, (267.97, 62.23), "TFT_BL", 7.62)
s.wire(R.p(1), (267.97, 50.8), (285.75, 50.8), Q.p(2)); up(s, "+3V3_MCU", (285.75, 50.8))
s.wire(Q.p(3), (285.75, 71.12)); right(s, (285.75, 71.12), "TFT_LED_D", loc=True)
s.text(233, 80, "LED 핀은 +쪽이라 N-MOSFET로는 못 끊음 → P-MOSFET 자리.\n평소 GPIO 32 직결. LED 핀 전류가 크면 (실측) JP1을 자르고\nQ1·R25를 실장. 그때 펌웨어 켬·끔을 뒤집어야 함", 1.6)

s.frame(323.85, 12.7, 83.82, 88.9, "화면 받침 소켓 (연결 없음)")
J = bx(s, "TFT24_SD4P", "J6", "1x4 (받침)", 367.03, 45.72, MPN="ESQ-104-33-L-S", Manufacturer="Samtec", Footprint_TODO="1x4 2.54 긴 암 소켓 16.13")
for k in range(1, 5):
    s.nc(J.p(k))
s.text(326, 64, "화면 아래쪽 SD 4핀을 받치기만 함.\nSD 카드는 안 씀 (D30)", 1.6)

s.frame(12.7, 106.68, 214.63, 132.08, "부저 (패시브, 켜질 때 조용함)")
bxx = 118.11
s.pwr("+5V", (bxx, 130.81))
R = r(s, "R22", "15R 0.5W", bxx, 134.62, site=True, 메모="코일 저항을 데이터시트로 확인한 뒤 정함 (어림값)")
node = (bxx, 143.51)
s.wire(R.p(2), node)
C = c(s, "C16", "47uF 16V", bxx - 22.86, 147.32, pol=True, fp="Capacitor_SMD:CP_Elec_5x5.4", fit=[], 메모="부저가 울릴 때 5V가 흔들리면 (실측) 달기", MPN="RVT1C470M0505", LCSC="C72515")
s.wire(node, C.p(1)); gnd(s, C.p(2))
D = s.sym("Device:D", "D1", "1N4148W", bxx, 149.86, 270, fp="Diode_SMD:D_SOD-123", fields=dict(MPN="1N4148W", LCSC="C81598"),
          rv=(-5.08, 0, None), vv=(7.62, 0, None))
s.wire(node, D.p(1))
B = s.sym("Device:Buzzer", "BZ1", "MLT-8530", bxx + 27.94, 149.86, fields=dict(MPN="MLT-8530", LCSC="C94599", Footprint_TODO="8.5x8.5 SMD, 데이터시트 패드 확인"),
          rv=(5.08, -1.27, "left"), vv=(5.08, 1.27, "left"))
s.wire(node, (B.p(1)[0], node[1]), B.p(1))
low = (bxx, 157.48)
s.wire(D.p(2), low); s.wire(B.p(2), (B.p(2)[0], low[1]), low)
Q = s.sym("Transistor_BJT:Q_NPN_BEC", "Q2", "MMBT3904", bxx - 2.54, 167.64, fp=SOT23, fields=dict(MPN="MMBT3904", LCSC="C7420353"),
          rv=(5.08, -1.27, "left"), vv=(5.08, 1.27, "left"))
s.wire(low, Q.p(3)); gnd(s, Q.p(2))
R = r(s, "R23", "1k 1%", bxx - 35.56, 167.64, h=True)
nb = (round(bxx - 20.32, 4), 167.64)
s.wire(R.p(2), nb); s.wire(nb, Q.p(1)); left(s, R.p(1), "BUZZER")
R = r(s, "R24", "4.7k 1%", nb[0], 171.45, fit=[], 메모="켤 때 부저가 울리면 달기")
gnd(s, R.p(2))
s.text(16, 196, "5V에서 R22로 전압을 낮춤 (부저 정격 2.5~4.5V). R22를 선으로 이으면 정격을 넘음\nR24·C16은 비움: GPIO 13은 리셋 뒤 내부 풀다운이라 트랜지스터가 꺼져 있음 (ESP32 데이터시트). 켤 때 소리가 나면 R24\nD1은 부저 코일의 역기전력을 흘림 (K가 + 쪽)", 1.8)

s.frame(231.14, 106.68, 176.53, 132.08, "뒷면 시험 패드 12개 (뒷벽을 떼면 닿음)")
for k, nm in enumerate(("TFT_SCK", "TFT_MOSI", "SPI_MISO", "TFT_CS", "TFT_DC", "TFT_RST", "TFT_BL", "TOUCH_CS", "TOUCH_IRQ", "BUZZER", "ZE07_RX", "ZE08_RX")):
    at = (round(250.19 + 76.2 * (k // 6), 4), round(132.08 + 12.7 * (k % 6), 4))
    tp(s, f"TP{k + 2}", at, nm); right(s, at, nm)

# ================================================================== 5. I2C 커넥터
s = sheet("5-i2c", "5. I2C 커넥터 (3.3V)와 SDA·SCL 바꿈 자리")


def swap_conn(s, ox, oy, name, ref, val, jps, first=("SDA", 3), second=("SCL", 4), rail=None, vp=(2,), gp=(1, "MP"), **kw):
    """커넥터 하나 + 바꿈 점퍼 둘. 점퍼 가운데 = 커넥터 핀, 1 = 기본 선, 3 = 반대 선"""
    J = bx(s, name, ref, val, round(ox + 101.6, 4), round(oy + 33.02, 4), **kw)
    tipx = J.p(first[1])[0]
    for (nm, num), jr, xj in zip((first, second), jps, (round(tipx - 27.94, 4), round(tipx - 63.5, 4))):
        yp = J.p(num)[1]
        JP = jp3(s, jr, xj, round(J.p(first[1])[1] - 7.62, 4), Description=f"{val}: {nm} 바꿈")
        s.wire(JP.p(2), (xj, yp), J.p(num))
        left(s, JP.p(1), nm, 2.54); right(s, JP.p(3), "SCL" if nm == "SDA" else "SDA", 2.54)
    xv = round(tipx - 5.08, 4)
    if rail:
        for k in vp:
            s.wire(J.p(k), (xv, J.p(k)[1]))
        for a, b_ in zip(vp, vp[1:]):
            s.wire((xv, J.p(a)[1]), (xv, J.p(b_)[1]))
        up(s, rail, (xv, J.p(vp[0])[1]))
    if gp:
        for k in gp:
            s.wire(J.p(k), (xv, J.p(k)[1]))
        for a, b_ in zip(gp, gp[1:]):
            s.wire((xv, J.p(a)[1]), (xv, J.p(b_)[1]))
        gnd(s, (xv, J.p(gp[-1])[1]))
    return J


W, HH = 130.81, 66.04
X0 = [10.16, 143.51, 276.86]
QTP = dict(fp="Connector_JST:JST_SH_BM04B-SRSS-TB_1x04-1MP_P1.00mm_Vertical", MPN="BM04B-SRSS-TB(LF)(SN)", LCSC="C160390", Manufacturer="JST")
for i, (ref, val, rail, jps, fit, t) in enumerate((
        ("J7", "QT1 SGP40 보드", "+3V3_B", ("JP2", "JP3"), [V[2]], "QT1 (3.3V 레일 B): SGP40 보드"),
        ("J8", "QT2 SHT45 보드", "+3V3_B", ("JP4", "JP5"), BO, "QT2 (3.3V 레일 B): SHT45 보드"),
        ("J9", "QT3 SCD41 보드", "+3V3_C", ("JP6", "JP7"), [V[0]], "QT3 (3.3V 레일 C): SCD41 보드"))):
    s.frame(X0[i], 12.7, W, HH, t)
    swap_conn(s, X0[i], 12.7, "QT_1x04", ref, val, jps, rail=rail, fit=fit, **QTP)
s.frame(X0[0], 81.28, W, HH, "GH 6핀 (3.3V 레일 A): SEN68·SEN63C 바로")
swap_conn(s, X0[0], 81.28, "GH_SEN6x_1x06", "J10", "GH SEN6x", ("JP8", "JP9"), rail="+3V3_A", vp=(1, 6), gp=(2, 5, "MP"),
          fp="Connector_JST:JST_GH_SM06B-GHS-TB_1x06-1MP_P1.25mm_Horizontal", MPN="SM06B-GHS-TB(LF)(SN)", LCSC="C133065", Manufacturer="JST",
          메모="D22 PM 임시 기본값: 여기에 SEN68을 바로 꽂음")
C = c(s, "C17", "100nF 50V", 20.32, 133.35, fit=[], 메모="SEN6x 통신 오류·잡음이 보이면 달기")
s.pwr("+3V3_A", C.p(1)); gnd(s, C.p(2))
s.frame(X0[1], 81.28, W, HH, "1×4 소켓 (레일 C): 보유 SCD41 모듈")
J = swap_conn(s, X0[1], 81.28, "SCD41_MOD_1x04", "J11", "보유 SCD41 모듈", ("JP10", "JP11"), ("SCL", 3), ("SDA", 4), gp=None, fit=[],
              fp="", MPN="암 소켓 2.54 1x4", Footprint_TODO="docs/parts/scd41_module/*.kicad_mod", 메모="QT3 보드를 못 살 때만 (같이 꽂으면 주소 0x62 겹침)")
left(s, J.p(1), "SCD_P1", 5.08, True); left(s, J.p(2), "SCD_P2", 5.08, True)
s.frame(X0[2], 81.28, W, HH, "1×4 소켓의 전원 순서 (0Ω 2개)")
for k, (net, rt, rb) in enumerate((("SCD_P1", "R30", "R28"), ("SCD_P2", "R29", "R31"))):
    x = round(X0[2] + 16.51 + 41.91 * k, 4)
    s.pwr("+3V3_C", (x, 101.6))
    a, b_ = (r(s, q_, "0R", x, yc, fit=[], 메모="기본 방향: R28 + R29" if q_ in ("R28", "R29") else "뒤집을 때: R30 + R31") for q_, yc in ((rt, 105.41), (rb, 120.65)))
    s.wire(a.p(2), (x, 113.03)); s.wire((x, 113.03), b_.p(1)); gnd(s, b_.p(2)); right(s, (x, 113.03), net, 7.62, True)
s.text(X0[2] + 88, 94, "사각 패드 4개를 나눠 씀\n(VCC와 GND가 대각선)\n\n정방향 R28 + R29\n뒤집기 R30 + R31\n\n[주의] R28과 R30, R29와 R31을\n같이 달면 전원 단락", 1.5)
s.text(X0[2] + 3, 137, "소켓을 달 때만 실장 (D28 PM 임시 기본값: 0Ω 2개 방식).\n꽂기 전에 모듈 글자와 대조하고 핀 1·2 전압을 잼", 1.5)

s.frame(X0[0], 149.86, 149.86, 74.93, "I2C 풀업")
for k, (a, net, fit) in enumerate((("R18", "SDA", SMT), ("R19", "SCL", SMT), ("R20", "SDA", SMT), ("R21", "SCL", SMT))):
    x = round(27.94 + 33.02 * k, 4)
    s.pwr("+3V3_B", (x, 173.99))
    R = r(s, a, "10k 1%", x, 177.8, fit=fit, site=True)
    s.wire(R.p(2), (x, 185.42)); s.glabel(net, (x, 185.42), "d")
s.text(13, 206, "넷 다 실장형만 (합성 5k). 브레이크아웃형은 보드마다 10k 두 쌍이 있어 (두 장 합성 약 2.5k) 비움.\n브레이크아웃 없이 SEN6x만 시험하거나 보드를 한 장만 이을 때는 R18·R19를 달기\n선으로 바로 이으면 안 됨 ('R만')", 1.6)
s.text(166, 152, "SDA·SCL 바꿈 자리 (JP2~JP11)\n"
       "가운데 = 커넥터 핀. 처음부터 1–2가 이어져 정방향.\n"
       "바꿀 때: 그 커넥터의 둘 다 자르고, 둘 다 반대쪽 (2–3)을 납땜.\n"
       "[주의] 자르지 않고 납땜하면 SDA와 SCL이 붙어 I2C 전체가 멈춤 (고장은 아님)\n\n"
       "주소: 0x44 SHT45 · 0x59 SGP40 · 0x62 SCD41 · 0x6B SEN6x. 속도 100kHz 고정 (SEN6x 한계)\n"
       "QT 핀 순서: 1 GND · 2 V+ · 3 SDA · 4 SCL (Adafruit 규격)\n"
       "GH 핀 순서: 1 VDD · 2 GND · 3 SDA · 4 SCL · 5 GND · 6 VDD (SEN6x 데이터시트 표 17)\n"
       "GH 케이블 방향이 뒤집혀도 (1↔6) 전원은 그대로이고 SDA·SCL만 바뀜 → JP8·JP9로 고침", 1.7)

# ================================================================== 6. QT4 + 실장 칩
s = sheet("6-chips", "6. SEN6x 보드용 5V QT4와 레벨 시프터, 실장형 센서 칩")
only = []       # GH에 바로 꽂는 것이 기본 → 자리만 (PM 2026-12-15 납땜 줄이기)
s.frame(10.16, 12.7, 264.16, 96.52, "QT4: SEN6x 브레이크아웃 전용 (5V + 레벨 시프터)")
for k, (nm, oth, q_, rr, jr) in enumerate((("SDA", "SCL", "Q3", "R26", "JP12"), ("SCL", "SDA", "Q4", "R27", "JP13"))):
    x = round(50.8 + 81.28 * k, 4)
    Q = s.sym("Transistor_FET:Q_NMOS_GSD", q_, "BSS138", x, 55.88, fp=SOT23, fit=only, fields=dict(MPN="BSS138", LCSC="C7420339"),
              rv=(6.35, -1.27, "left"), vv=(6.35, 1.27, "left"))
    s.wire(Q.p(1), (x - 10.16, 55.88)); up(s, "+3V3_B", (x - 10.16, 55.88))
    R = r(s, rr, "22k 1%", x + 2.54, 38.1, fit=only)
    n5 = (round(x + 2.54, 4), 45.72)
    s.pwr("+5V", R.p(1)); s.wire(R.p(2), n5); s.wire(n5, Q.p(3)); right(s, n5, f"QT4_{nm}_5V", 5.08, True)
    JP = jp3(s, jr, x + 2.54, 69.85, "x", Description=f"QT4: {nm} 바꿈 (3.3V 쪽)")
    s.wire(Q.p(2), JP.p(2))
    left(s, JP.p(1), nm); right(s, JP.p(3), oth)
J = bx(s, "QT_1x04", "J12", "QT4 5V·SEN6x 전용", 248.92, 52.07, fit=only, 메모="D22: GH와 하나만 씀", **QTP)
left(s, J.p(3), "QT4_SDA_5V", 7.62, True); left(s, J.p(4), "QT4_SCL_5V", 7.62, True)
xv = round(J.p(2)[0] - 5.08, 4)
s.wire(J.p(2), (xv, J.p(2)[1])); up(s, "+5V", (xv, J.p(2)[1]))
for k in (1, "MP"):
    s.wire(J.p(k), (xv, J.p(k)[1]))
s.wire((xv, J.p(1)[1]), (xv, J.p("MP")[1])); gnd(s, (xv, J.p("MP")[1]))
s.text(13, 88, "브레이크아웃 풀업이 SDA·SCL을 5V로 올리므로 시프터로 3.3V 버스와 나눔. 게이트 = 3.3V, 소스 = 3.3V 쪽, 드레인 = 5V 쪽\n"
       "평소 비움: SEN6x 보드를 쓸 때만 J12·Q3·Q4·R26·R27을 함께 달기. 3.3V 쪽 풀업은 브레이크아웃 보드 (없으면 R18·R19). 5V 쪽 풀업은 R26·R27 22k + 브레이크아웃 10k, 합쳐 약 6.9k\n"
       "[주의] 실크 '5V · SEN6x 전용': 레귤레이터 없는 3.3V 보드를 꽂으면 고장. GH와 QT4는 하나만 (센서가 하나)", 1.6)

s.frame(10.16, 113.03, 129.54, 101.6, "SHT45 칩 (실장형만)")
U = s.sym("Sensor_Humidity:SHT4x", "U5", "SHT45-AD1B", 95.25, 158.75, fp="Sensor_Humidity:Sensirion_DFN-4_1.5x1.5mm_P0.8mm_SHT4x_NoCentralPad", fit=SMT,
          fields=dict(MPN="SHT45-AD1B-R2", Manufacturer="Sensirion", 메모="센서 밑 구리 금지, 세척 금지"), rv=(7.62, 2.54, "left"), vv=(7.62, 5.08, "left"))
R = r(s, "R32", "0R", 97.79, 137.16, fit=SMT)
s.pwr("+3V3_B", R.p(1)); nv = (97.79, 143.51)
s.wire(R.p(2), nv); s.wire(nv, U.p(3)); gnd(s, U.p(4))
C = c(s, "C18", "100nF 50V", 115.57, 147.32, fit=SMT); s.wire(nv, C.p(1)); gnd(s, C.p(2))
s.wire(nv, (82.55, 143.51)); flag(s, (82.55, 143.51))
for ref, nm, num, xr in (("R33", "SCL", 2, 71.12), ("R34", "SDA", 1, 45.72)):
    R = r(s, ref, "0R", xr, U.p(num)[1], h=True, fit=SMT)
    s.wire(R.p(2), U.p(num)); left(s, R.p(1), nm, 2.54)
s.text(13, 184, "R32·R33·R34 (0Ω)를 떼면 칩이 버스에서 빠짐\n→ 칩이 고장 나도 QT2 보드로 바꿀 수 있음\n가운데 다이 패드는 납땜하지 않음 (열)\n칩과 QT2 보드는 주소가 같음 (0x44): 하나만", 1.6)

s.frame(143.51, 113.03, 129.54, 101.6, "SCD41 칩 (ALT_SMT만)")
fs = [V[1]]
U = s.sym("Sensor_Gas:SCD40-D-R2", "U6", "SCD41-D-R2", 233.68, 158.75, mirror="y", fp="Sensor:Sensirion_SCD4x-1EP_10.1x10.1mm_P1.25mm_EP4.8x4.8mm", fit=fs,
          fields=dict(MPN="SCD41-D-R2", Manufacturer="Sensirion", 메모="열은 한 번만, 어디든 245℃ 이하, 덧플럭스·세척 금지"), rv=(10.16, 2.54, "right"), vv=(10.16, 5.08, "right"))
nv = (233.68, 142.24)
R = r(s, "R35", "0R", 233.68, 135.89, fit=fs); s.pwr("+3V3_C", R.p(1)); s.wire(R.p(2), nv); s.wire(nv, U.p(7)); gnd(s, U.p(6))
n2 = (215.9, 142.24)
s.wire(nv, n2)
C = c(s, "C19", "100nF 50V", 215.9, 146.05, fit=fs); gnd(s, C.p(2))
C = c(s, "C20", "10uF 25V", 193.04, 146.05, fit=fs); s.wire(n2, C.p(1)); gnd(s, C.p(2))
s.wire(nv, (251.46, 142.24)); flag(s, (251.46, 142.24))
xs = U.p(10)[0]
R = r(s, "R36", "0R", 205.74, 165.1, h=True, fit=fs); s.wire(R.p(2), (xs - 5.08, 165.1), (xs - 5.08, U.p(10)[1]), U.p(10)); left(s, R.p(1), "SDA", 2.54)
R = r(s, "R37", "0R", 180.34, 172.72, h=True, fit=fs); s.wire(R.p(2), (xs - 2.54, 172.72), (xs - 2.54, U.p(9)[1]), U.p(9)); left(s, R.p(1), "SCL", 2.54)
s.text(146, 184, "VDD와 VDDH (핀 7·19)는 센서 바로 옆에서 이음 (데이터시트 §2.3)\n나머지 패드는 DNC: 떠 있는 패드에 납땜\nR35·R36·R37을 떼면 칩이 빠짐\nQT3·1×4 소켓과 주소가 같음 (0x62): 하나만", 1.6)

s.frame(276.86, 12.7, 130.81, 130.81, "SGP40 칩 (BASE_SMT만)")
fg = [V[3]]
U = bx(s, "SGP40", "U7", "SGP40-D-R4", 350.52, 78.74, fit=fg, MPN="SGP40-D-R4", LCSC="C2874215", Manufacturer="Sensirion",
       Footprint_TODO="데이터시트 v1.2 Fig 14 (패드 0.55x0.4, 간격 0.8, 줄 2.3, EP 1.25x1.7)")
xq, yq = U.p(1)
nv = (round(xq - 7.62, 4), yq)
R = r(s, "R38", "4.7R 1%", nv[0], yq - 11.43, fit=fg)
s.pwr("+3V3_B", R.p(1)); s.wire(R.p(2), nv); s.wire(nv, U.p(1))
C = c(s, "C21", "1uF 25V", nv[0] - 20.32, yq + 3.81, fit=fg); s.wire(nv, C.p(1)); gnd(s, C.p(2)); flag(s, C.p(1))
left(s, U.p(3), "SDA", 2.54); left(s, U.p(6), "SCL", 2.54)
xh, yh = U.p(5)
nh = (round(xh + 5.08, 4), yh)
s.wire((xh, yh), nh); up(s, "+3V3_B", nh)
C = c(s, "C22", "1uF 25V", xh + 15.24, yh + 3.81, fit=fg); s.wire(nh, C.p(1)); gnd(s, C.p(2))
yb = round(U.p(2)[1] + 2.54, 4)
for k in (2, 4, 7):
    s.wire(U.p(k), (U.p(k)[0], yb))
s.wire((U.p(2)[0], yb), (U.p(4)[0], yb)); s.wire((U.p(4)[0], yb), (U.p(7)[0], yb)); gnd(s, (U.p(4)[0], yb))
s.text(280, 114, "데이터시트 v1.2 그림 5 회로: VDD는 4.7Ω + 1uF, VDDH에 1uF\n핀 4는 GND에 이음, 다이 패드 = GND (납땜 권장)\nQT1 보드와 주소가 같음 (0x59): 하나만", 1.6)

# ================================================================== 7. UART 센서
s = sheet("7-uart", "7. 가스 센서 (UART): ZE07-CO · ZE08-CH2O")
NOTE = ("핀: 매뉴얼 v1.7 Fig 2 — 15 Vin, 5·14 GND, 8 TXD, 7 RXD. 나머지는 연결 안 함 (기계 고정)\n"
        "RXD는 기본으로 열린 채 (DEC-HW-09). JP14는 TX·RX가 반대인 모듈용\n예열 3분 (새 모듈 5분). 이 장치는 CO 경보기를 대체하지 않음",
        "핀: 매뉴얼 v1.0 표 2 — 4 Vin (3.7~9V), 3 GND, 6 TXD, 5 RXD. 1 HD (공장용)·2 DAC·7 PWM은 연결 금지\n"
        "[주의] ZE08B는 핀 순서가 다름 (전원이 반대가 됨) → 사는 모델 이름 확인\n[주의] 케이블이 1:1인지 뒤집힌 것인지 먼저 재고 이 커넥터의 핀 번호를 확정")
for i, (ref, name, val, nm, gp, jr, fit, kw) in enumerate((
        ("J13", "ZE07-CO", "ZE07-CO (보유, 소켓)", "ZE07", 16, "JP14", None,
         dict(MPN="암 소켓 2.0 1x5 + 1x10", LCSC="C22438137 + C22436144", Footprint_TODO="2.0 1x5 + 1x10, 줄 간격 22.8 (매뉴얼 Fig 1), 실물 확인")),
        ("J14", "ZE08-CH2O", "ZE08-CH2O 케이블", "ZE08", 17, "JP15", BASE,
         dict(fp="Connector_JST:JST_GH_BM07B-GHS-TBT_1x07-1MP_P1.25mm_Vertical", MPN="BM07B-GHS-TBT(LF)(SN)(N)", LCSC="C378970",
              메모="후보. 모듈 쪽 커넥터 종류와 케이블 핀 순서를 실물로 확인한 뒤 확정")))):
    ox = round(12.7 + 198.12 * i, 4)
    s.frame(ox, 25.4, 193.04, 101.6, f"{nm}: 5V, 수신만 → GPIO {gp}" + (" — SEN63C 조합만" if i else ""))
    J = bx(s, name, ref, val, round(ox + 71.12, 4), 67.31, fit=fit, **kw)
    vin, tx, rx, g = ((15, 8, 7, (5, 14)), (4, 6, 5, (3, "MP")))[i]
    xx = round(J.p(vin)[0] - 5.08, 4)
    s.wire(J.p(vin), (xx, J.p(vin)[1])); up(s, "+5V", (xx, J.p(vin)[1]))
    left(s, J.p(tx), f"{nm}_TXD", 7.62, True); left(s, J.p(rx), f"{nm}_RXD", 7.62, True)
    for k in g:
        s.wire(J.p(k), (xx, J.p(k)[1]))
    s.wire((xx, J.p(g[0])[1]), (xx, J.p(g[1])[1])); gnd(s, (xx, J.p(g[1])[1]))
    for num in L.defs[OWN + name]["pins"]:
        if num not in {str(k) for k in (vin, tx, rx, *g)}:
            s.nc(J.p(num))
    JP = jp3(s, jr, round(ox + 144.78, 4), 59.69, Description=f"{nm} TXD·RXD 바꿈")
    left(s, JP.p(1), f"{nm}_TXD", 5.08, True); right(s, JP.p(3), f"{nm}_RXD", 5.08, True)
    s.wire(JP.p(2), (JP.p(2)[0], 72.39)); s.glabel(f"{nm}_RX", (JP.p(2)[0], 72.39), "d")
    s.text(ox + 3, 104, NOTE[i], 1.6)
s.text(12.7, 135, "TX↔RX 바꿈 (JP14·JP15): 가운데 = ESP32 수신 핀. 자르고 반대쪽을 납땜. ESP32에서 나가는 선은 없음\n"
       "ZE08이 없을 때 GPIO 17이 뜨지 않게 펌웨어에서 내부 풀업을 켬", 1.8)

# ================================================================== 0. 전체
for i, sh in enumerate(P.sheets):
    root.subsheet(sh, 20.32 + 99.06 * (i % 4), 35.56 + 45.72 * (i // 4), 83.82, 25.4, str(i + 2))
root.text(20, 14, "PCB판 회로도 초안 (ERC까지, 레이아웃 전)", 4, True)
root.text(20, 125, "변형 (KiCad 실장 변형 4개, 기본 ALT_BO)", 2.6, True, "20 60 140 1")
root.text(20, 132, "ALT_BO : SEN68 구성, 브레이크아웃 — GH (SEN68) + QT2 (SHT45) + QT3 (SCD41 보드)\n"
          "ALT_SMT : SEN68 구성, 칩 실장 — GH + SHT45 칩 + SCD41 칩\n"
          "BASE_BO : SEN63C 조합, 브레이크아웃 — GH (SEN63C) + QT1 (SGP40) + QT2 (SHT45) + ZE08\n"
          "BASE_SMT : SEN63C 조합, 칩 실장 — GH + SHT45 칩 + SGP40 칩 + ZE08\n"
          "부품마다 Fit 칸에 실장하는 변형 이름이 있음", 2)
root.text(20, 164, "PM 임시 기본값 (사용자 확정 아님, 실장 목록만 바꾸면 됨)", 2.6, True, "180 60 0 1")
root.text(20, 171, "D5 레귤레이터: 보유 모듈 HW-764 + 470uF (5V 핀 4.7V 이상일 때). TLV1117LV33·보유 칩도 같은 자리 (시트 1)\n"
          "D22 SEN68: GH에 바로 꽂음. QT4 + 레벨 시프터는 자리만 (시트 5·6)\n"
          "D27 PCB에 BOOT·EN 버튼 없음. 왼쪽 시험 핀으로 (시트 2)\n"
          "D28 1×4 소켓 전원 순서: 0Ω 2개의 방향 (시트 5)", 2)
root.text(20, 200, "전원: USB-C (NodeMCU) → +5V_MCU → R1 (패턴) → +5V → 레귤레이터 A·B·C → +3V3_A·B·C. +3V3_MCU는 보드 자체 레귤레이터\n"
          "같은 센서를 두 곳에 달지 말 것: SHT45 칩 ↔ QT2, SGP40 칩 ↔ QT1, SCD41 칩 ↔ QT3 ↔ 1×4 소켓, SEN6x GH ↔ QT4\n"
          "풋프린트: 전용 풋프린트는 aqmon.pretty (시험). Footprint_TODO 칸 = 조건과 확인할 것 (실측 뒤 확정)", 2)


def main():
    assert next(SITE, None) is None, "저항 자리가 22곳이 아님"
    refs = [p["ref"] for p in P.parts]
    assert len(refs) == len(set(refs)), sorted(x for x in refs if refs.count(x) > 1)
    assert set(refs) == set(silk_data.D), sorted(set(refs) ^ set(silk_data.D))
    for sh in [root, *P.sheets]:
        (HERE / f"{sh.key}.kicad_sch").write_text(sh.dump(), encoding="utf-8", newline="\n")
    L.write_own(HERE / "aqmon.kicad_sym")
    (HERE / "sym-lib-table").write_text('(sym_lib_table\n  (version 7)\n  (lib (name "aqmon") (type "KiCad") (uri "${KIPRJMOD}/aqmon.kicad_sym") '
                                        '(options "") (descr "PCB판 전용 심볼"))\n)\n', encoding="utf-8", newline="\n")
    desc = {"ALT_SMT": "SEN68 구성, 칩 실장", "BASE_BO": "SEN63C 조합, 브레이크아웃", "BASE_SMT": "SEN63C 조합, 칩 실장"}
    pro = {"meta": {"filename": "aqmon-pcb.kicad_pro", "version": 3},
           "erc": {"rule_severities": {"single_global_label": "warning"}},
           "schematic": {"meta": {"version": 1}, "page_layout_descr_file": "aqmon.kicad_wks", "variants": [{"name": k, "description": d} for k, d in desc.items()]},
           "sheets": [[root.uuid, "Root"]] + [[sh.sheet_uuid, sh.title] for sh in P.sheets]}
    old = HERE / "aqmon-pcb.kicad_pro"      # 보드 설계 규칙 (gen_pcb.py가 씀)은 그대로 둠
    old = json.loads(old.read_text(encoding="utf-8")) if old.exists() else {}
    pro |= {k: old[k] for k in ("board", "net_settings") if k in old}
    (HERE / "aqmon-pcb.kicad_pro").write_text(json.dumps(pro, ensure_ascii=False, indent=2) + "\n", encoding="utf-8", newline="\n")
    print(f"시트 {len(P.sheets) + 1}, 부품 {len(P.parts)}, 저항 자리 22")


if __name__ == "__main__":
    main()
