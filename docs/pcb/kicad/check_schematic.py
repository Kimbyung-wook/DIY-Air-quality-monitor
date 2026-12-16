"""PCB판 회로도 검사. 실행: python docs/pcb/kicad/check_schematic.py [--pdf]

1. 모든 시트가 읽히는지, KiCad ERC (오류·경고 0이어야 함)
2. 연결 목록을 생성기와 무관한 기준과 대조
   - ESP32 GPIO: firmware/include/pins_nodemcu32s.h
   - 보드 핀 순서: docs/gen_wiring_nodemcu32s.py의 J1·J3 (Ai-Thinker 사양서와 같음)
   - 센서·화면 커넥터 핀 번호: 아래 표 (데이터시트, 출처는 README.md)
3. 바꿈 자리를 반대로 납땜했을 때, 변형마다 실장 목록이 규칙에 맞는지
4. 인쇄 표시 (Silk 칸): 안 다는 부품의 비움·조건, 극성, 핀 이름이 실제 연결과 같은지
--pdf: PDF와 쪽마다 PNG도 새로 만듦 (pymupdf 필요)
"""
import ast
import csv
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
CLI = Path(os.environ.get("KICAD10_DIR", r"C:\Program Files\KiCad\10.0")) / "bin" / "kicad-cli.exe"
SCH = HERE / "aqmon-pcb.kicad_sch"
TMP = Path(tempfile.mkdtemp())
fails, count = [], 0


def ok(cond, msg):
    global count
    count += 1
    if not cond:
        fails.append(msg)


def cli(*a):
    r = subprocess.run([str(CLI), *map(str, a)], capture_output=True)
    return r.returncode


# ------------------------------------------------ 1. 읽힘, ERC
for f in sorted(HERE.glob("*.kicad_sch")):
    ok(cli("sch", "export", "netlist", "-o", TMP / "one.net", f) == 0, f"{f.name}: KiCad가 못 읽음")
cli("sch", "erc", "--format", "json", "--severity-all", "-o", TMP / "erc.json", SCH)
erc = [v for s in json.loads((TMP / "erc.json").read_text(encoding="utf-8"))["sheets"] for v in s["violations"]]
ne, nw = (sum(v["severity"] == k for v in erc) for k in ("error", "warning"))
print(f"ERC: 오류 {ne}, 경고 {nw}")
ok(not erc, "ERC 위반: " + "; ".join(sorted({v["type"] for v in erc})))

# ------------------------------------------------ 2. 연결 목록
cli("sch", "export", "netlist", "-o", TMP / "n.net", SCH)
txt = (TMP / "n.net").read_text(encoding="utf-8")
NET = {}
for part in txt[txt.index("(nets"):].split("(net\n")[1:]:
    name = re.search(r'\(name "((?:[^"\\]|\\.)*)"', part)[1]
    for m in re.finditer(r'\(ref "([^"]+)"\)\s*\(pin "([^"]+)"\)', part):
        NET[f"{m[1]}.{m[2]}"] = name
REFS = {p.split(".")[0] for p in NET}
BRIDGED = [("R1.1", "R1.2"), ("JP1.1", "JP1.2"), *[(f"R{k}.1", f"R{k}.2") for k in (2, 3, 4, 7, 8, 32, 33, 34, 35, 36, 37)]]
JP3 = [f"JP{k}" for k in range(2, 16)]


def joined(swapped=(), cut=(), add=()):
    """이어진 자리 (0Ω·패턴·솔더 점퍼)를 선으로 보고 합친 연결. swapped = 반대로 납땜한 점퍼, cut = 자른 자리, add = 새로 이은 자리"""
    up = {}

    def find(a):
        while up.setdefault(a, a) != a:
            a = up[a]
        return a
    for a, b_ in [p for p in BRIDGED if p[0].split('.')[0] not in cut] + [(f"{j}.1", f"{j}.2") for j in add] + [(f"{j}.2", f"{j}.{3 if j in swapped else 1}") for j in JP3]:
        up[find(NET[a])] = find(NET[b_])
    return lambda pin: find(NET[pin])


def same(f, a, b_, why):
    ok(a in NET and b_ in NET and f(a) == f(b_), f"이어져야 함: {a} – {b_} ({why})")


src = (ROOT / "docs/gen_wiring_nodemcu32s.py").read_text(encoding="utf-8")
J1, J3 = (ast.literal_eval(re.search(rf"^{k} = (\[.*?\])", src, re.S | re.M)[1]) for k in ("J1", "J3"))
BOARD = {**{i: s for i, s in enumerate(J1, 1)}, **{39 - i: s for i, s in enumerate(J3, 1)}}     # 사양서 번호 → 보드 글자
GPIO = {int(s): f"U1.{k}" for k, s in BOARD.items() if s.isdigit()}
hdr = (ROOT / "firmware/include/pins_nodemcu32s.h").read_text(encoding="utf-8")
PIN = {m[1]: GPIO[int(m[2])] for m in re.finditer(r"constexpr int (PIN_\w+) = (\d+);", hdr)}
for k, s in BOARD.items():                      # 심볼에 쓴 핀 이름이 보드 순서와 같은지
    m = re.search(rf'\(ref "U1"\)\s*\(pin "{k}"\)\s*\(pinfunction "([^"]*)"', txt)
    fn = re.sub(r"_\d+$", "", m[1]) if m else ""
    want = "IO" + s if s.isdigit() else {"TX": "TX0", "RX": "RX0"}.get(s, s)
    ok(fn.split("/")[0] == want, f"NodeMCU 핀 {k}: 회로도 {fn}, 보드 {s}")

f = joined()
SDA, SCL = PIN["PIN_I2C_SDA"], PIN["PIN_I2C_SCL"]
V5, GND = "U2.3", "U2.1"
RA, RB, RC, MCU3 = "R5.1", "R5.2", "R6.2", "U1.1"
# 화면 (lcdwiki MSP2402 핀 순서)
for num, want in {1: V5, 2: GND, 3: PIN["PIN_TFT_CS"], 4: PIN["PIN_TFT_RST"], 5: PIN["PIN_TFT_DC"], 6: PIN["PIN_TFT_MOSI"], 7: PIN["PIN_TFT_SCK"],
                  8: PIN["PIN_TFT_BL"], 9: PIN["PIN_SPI_MISO"], 10: PIN["PIN_TFT_SCK"], 11: PIN["PIN_TOUCH_CS"], 12: PIN["PIN_TFT_MOSI"],
                  13: PIN["PIN_SPI_MISO"], 14: PIN["PIN_TOUCH_IRQ"]}.items():
    same(f, f"J5.{num}", want, "화면")
# STEMMA QT: 1 GND, 2 V+, 3 SDA, 4 SCL
for j, rail in (("J7", RB), ("J8", RB), ("J9", RC)):
    for num, want in {1: GND, 2: rail, 3: SDA, 4: SCL, "MP": GND}.items():
        same(f, f"{j}.{num}", want, "QT")
# SEN6x 표 17: 1·6 VDD, 2·5 GND, 3 SDA, 4 SCL
for num, want in {1: RA, 6: RA, 2: GND, 5: GND, 3: SDA, 4: SCL, "MP": GND}.items():
    same(f, f"J10.{num}", want, "GH")
same(f, "J11.3", SCL, "SCD41 모듈"); same(f, "J11.4", SDA, "SCD41 모듈")
for a, b_ in (("R28.1", "J11.1"), ("R28.2", GND), ("R29.1", RC), ("R29.2", "J11.2"), ("R30.1", RC), ("R30.2", "J11.1"), ("R31.1", "J11.2"), ("R31.2", GND)):
    same(f, a, b_, "SCD41 모듈 전원 순서")
# QT4: 5V, 시프터 (게이트 3.3V, 소스 = 3.3V 쪽, 드레인 = 5V 쪽)
for num, want in {1: GND, 2: V5, 3: "Q3.3", 4: "Q4.3", "MP": GND}.items():
    same(f, f"J12.{num}", want, "QT4")
for a, b_ in (("Q3.1", RB), ("Q4.1", RB), ("Q3.2", SDA), ("Q4.2", SCL), ("R26.1", V5), ("R26.2", "Q3.3"), ("R27.1", V5), ("R27.2", "Q4.3")):
    same(f, a, b_, "시프터")
# 실장 칩
for a, b_ in (("U5.1", SDA), ("U5.2", SCL), ("U5.3", RB), ("U5.4", GND), ("U6.10", SDA), ("U6.9", SCL), ("U6.7", RC), ("U6.19", RC), ("U6.6", GND), ("U6.20", GND),
              ("U6.21", GND), ("U7.3", SDA), ("U7.6", SCL), ("U7.2", GND), ("U7.4", GND), ("U7.7", GND), ("U7.5", RB), ("R38.1", RB), ("R38.2", "U7.1"),
              ("C21.1", "U7.1"), ("C22.1", "U7.5"), ("C18.1", "U5.3"), ("C19.1", "U6.7"), ("C20.1", "U6.7")):
    same(f, a, b_, "실장 칩")
# UART: ZE07 (15 Vin, 5·14 GND, 8 TXD, 7 RXD), ZE08 (4 Vin, 3 GND, 6 TXD, 5 RXD)
for a, b_ in (("J13.15", V5), ("J13.5", GND), ("J13.14", GND), ("J13.8", PIN["PIN_ZE07_RX"]), ("J14.4", V5), ("J14.3", GND), ("J14.6", GPIO[17])):
    same(f, a, b_, "UART 센서")
for a in ("J13.7", "J14.5"):
    ok(not any(f(a) == f(g) for g in GPIO.values()), f"{a} (센서 RXD)가 ESP32에 이어짐 (DEC-HW-09)")
# 전원
for a, b_ in (("U1.19", V5), ("U3.3", V5), ("U4.3", V5), ("U2.2", RA), ("U3.2", RB), ("U4.2", RC), ("U3.1", GND), ("U4.1", GND), ("U1.14", GND), ("U1.32", GND), ("U1.38", GND),
              ("C6.1", "U2.2"), ("C9.1", "U2.2"), ("R6.1", RB), ("TP1.1", V5), *[(f"JP{16 + k}.1", MCU3) for k in range(3)], ("JP16.2", RA), ("JP17.2", RB), ("JP18.2", RC), ("R18.1", RB), ("R18.2", SDA), ("R19.2", SCL), ("R20.2", SDA), ("R21.2", SCL)):
    same(f, a, b_, "전원")
ok(NET["C9.1"] == NET["U2.2"] != NET["J10.1"], "레일 A: 출력 캡은 자르는 자리보다 레귤레이터 쪽")
rails = {k: f(v) for k, v in dict(V5=V5, GND=GND, A=RA, B=RB, C=RC, MCU=MCU3).items()}
ok(len(set(rails.values())) == 6, f"전원끼리 붙음: {rails}")
# 전압 측정
for adc, top, chain, cap in ((PIN["PIN_ADC_5V"], V5, ("R9", "R10", "R11"), "C12"), (PIN["PIN_ADC_3V3_SENSOR"], RA, ("R12", "R13"), "C13"),
                             (GPIO[36], RB, ("R14", "R15"), "C14"), (GPIO[39], RC, ("R16", "R17"), "C15")):
    same(f, chain[0] + ".1", top, "분압")
    for a, b_ in zip(chain, chain[1:]):
        same(f, a + ".2", b_ + ".1", "분압")
    same(f, chain[-1] + ".2", GND, "분압"); same(f, chain[-1] + ".1", adc, "분압"); same(f, cap + ".1", adc, "분압")
# 부저, 백라이트
for a, b_ in (("R22.1", V5), ("R22.2", "BZ1.1"), ("C16.1", "BZ1.1"), ("D1.1", "BZ1.1"), ("D1.2", "BZ1.2"), ("Q2.3", "BZ1.2"), ("Q2.2", GND), ("R23.1", GPIO[13]), ("R23.2", "Q2.1"),
              ("R24.1", "Q2.1"), ("R24.2", GND), ("Q1.1", PIN["PIN_TFT_BL"]), ("Q1.2", MCU3), ("Q1.3", "J5.8"), ("R25.1", MCU3), ("R25.2", "Q1.1")):
    same(f, a, b_, "부저·백라이트")
# 시험 핀
for num, want in {1: "U1.2", 2: GND, 3: GPIO[0], 4: GPIO[14], 5: SDA, 6: SCL}.items():
    same(f, f"J1.{num}", want, "왼쪽 시험 핀")
for a, b_ in (("J2.1", GND), ("J3.1", RC), ("J3.2", RB), ("J3.3", RA), ("J3.4", MCU3), ("J4.1", V5)):
    same(f, a, b_, "오른쪽 시험 핀")
for k, p in enumerate((PIN["PIN_TFT_SCK"], PIN["PIN_TFT_MOSI"], PIN["PIN_SPI_MISO"], PIN["PIN_TFT_CS"], PIN["PIN_TFT_DC"], PIN["PIN_TFT_RST"], PIN["PIN_TFT_BL"],
                       PIN["PIN_TOUCH_CS"], PIN["PIN_TOUCH_IRQ"], GPIO[13], PIN["PIN_ZE07_RX"], GPIO[17]), 2):
    same(f, f"TP{k}.1", p, "뒷면 시험 패드")
# 비워야 하는 핀
EMPTY = [GPIO[g] for g in (2, 5, 12, 15)] + [f"U1.{k}" for k, s in BOARD.items() if s in ("TX", "RX", "SD0", "SD1", "SD2", "SD3", "CMD", "CLK")]
for p in EMPTY + [f"J6.{k}" for k in range(1, 5)] + [f"J13.{k}" for k in (1, 2, 3, 4, 6, 9, 10, 11, 12, 13)] + [f"J14.{k}" for k in (1, 2, 7)]:
    ok(sum(v == NET.get(p) for v in NET.values()) <= 1, f"{p}는 비어야 함 (지금 {NET.get(p)})")
ok({p.split(".")[0] for p, v in NET.items() if f(p) == f(GPIO[0])} == {"U1", "J1"}, "IO0은 시험 핀에만")
# GPIO끼리 안 붙음
g = [f(p) for p in GPIO.values()]
ok(len(g) == len(set(g)), "GPIO끼리 붙은 선이 있음")

# ------------------------------------------------ 3. 바꿈 자리
for name, jps, sda, scl in (("J7", ("JP2", "JP3"), "J7.3", "J7.4"), ("J8", ("JP4", "JP5"), "J8.3", "J8.4"), ("J9", ("JP6", "JP7"), "J9.3", "J9.4"),
                            ("J10", ("JP8", "JP9"), "J10.3", "J10.4"), ("J11", ("JP10", "JP11"), "J11.4", "J11.3"), ("J12", ("JP12", "JP13"), "Q3.2", "Q4.2")):
    h = joined(jps)
    ok(h(sda) == h(SCL) and h(scl) == h(SDA) and h(SDA) != h(SCL), f"{name}: 바꿈 자리로 SDA·SCL이 안 바뀜")
    for o in {"J7.3", "J8.3", "J9.3", "J10.3", "J11.4", "Q3.2"} - {sda}:
        ok(h(o) == h(SDA), f"{name}을 바꾸면 다른 커넥터도 바뀜 ({o})")
for j, rxd, gp in (("JP14", "J13.7", GPIO[16]), ("JP15", "J14.5", GPIO[17])):
    h = joined((j,))
    ok(h(rxd) == h(gp), f"{j}: TX·RX가 안 바뀜")

# ------------------------------------------------ 4. 변형
FIT = {}
CHIP = {"SHT": ("U5", "J8"), "SGP": ("U7", "J7"), "SCD": ("U6", "J9", "J11")}
NEED = {"ALT_BO": {"J8", "J9", "J10"}, "ALT_SMT": {"U5", "U6", "J10"}, "BASE_BO": {"J7", "J8", "J10", "J14"}, "BASE_SMT": {"U5", "U7", "J10", "J14"}}
SITES = {"J7", "J8", "J9", "J10", "J11", "J12", "J14", "U5", "U6", "U7"}
# 예비 3.3V: 출력 패턴을 자르고 그 레일의 점퍼만 이으면 그 레일만 옮겨지고, 레귤레이터는 떨어지고, 전압 측정은 따라감
for jp, r_, u, div in (("JP16", "R2", "U2", "R12.1"), ("JP17", "R3", "U3", "R14.1"), ("JP18", "R4", "U4", "R16.1")):
    h = joined(cut=(r_,), add=(jp,))
    ok(h(div) == h(MCU3) != h(f"{u}.2"), f"{jp}: 레일이 안 옮겨지거나 레귤레이터가 남음")
    ok(sum(h(x) == h(MCU3) for x in (RA, RB, RC)) == 1, f"{jp}: 다른 레일까지 옮겨짐")
for v, need in NEED.items():
    a = ["sch", "export", "bom", "--fields", "Reference,Value,DNP", "--labels", "Ref,Value,DNP", "-o", TMP / "b.csv"]
    cli(*a, *([] if v == "ALT_BO" else ["--variant", v]), SCH)
    with open(TMP / "b.csv", encoding="utf-8") as fh:
        fit = {r["Ref"] for r in csv.DictReader(fh) if not r["DNP"]}
    FIT[v] = fit
    ok(fit & SITES == need, f"{v}: 센서 자리 {sorted(fit & SITES)}, 기대 {sorted(need)}")
    ok(("U4" in fit) == v.startswith("ALT"), f"{v}: 레일 C 레귤레이터")
    ok(not fit & {"R5", "R6", *(f"C{k}" for k in (3, 4, 5, 6, 7, 8, 16, 17)), "Q1", "Q3", "Q4", "R24", "R25", "R26", "R27", "J1", "J2", "J3", "J4"}, f"{v}: 비워야 할 자리가 실장됨")
    for k in ("R18", "R19", "R20", "R21", "C1"):
        ok((k in fit) == v.endswith("SMT"), f"{v}: {k}는 실장형만")
    ok(("C2" in fit) == v.endswith("BO"), f"{v}: 1000uF는 브레이크아웃형만")
    ok(("C11" in fit) == ("U4" in fit) and {"U2", "U3", "C9", "C10"} <= fit, f"{v}: 모듈과 470uF는 짝")
    ok(({"R32", "R33", "R34", "C18"} <= fit) == ("U5" in need) and ({"R35", "R36", "R37", "C19", "C20"} <= fit) == ("U6" in need)
       and ({"R38", "C21", "C22"} <= fit) == ("U7" in need), f"{v}: 칩 주변 부품")
    for k, s in CHIP.items():
        ok(len(fit & set(s)) <= 1, f"{v}: {k} 자리 둘 이상")
    print(f"  {v}: 실장 {len(fit)}개")

# ------------------------------------------------ 5. 인쇄 표시 (Silk 칸)
SILK = {}
for m in re.finditer(r'\(comp\s*\(ref "([^"]+)"\)(.*?)(?=\(comp\s|\(libparts)', txt, re.S):
    v = re.search(r'\(field\s*\(name "Silk"\)\s*"([^"]*)"', m[2])
    SILK[m[1]] = dict(x.split(" ", 1) for x in v[1].split(" | ")) if v else {}
WHEN = {"": set(NEED), "DNP": set(), "HOLES": set(), "IF QT4": set(), "IF NO QT3": set(), "IF J11": set(), "BOARD ONLY": {"ALT_BO", "BASE_BO"}, "CHIP ONLY": {"ALT_SMT", "BASE_SMT"},
        "SEN68 ONLY": {"ALT_BO", "ALT_SMT"}, "SEN63C ONLY": {"BASE_BO", "BASE_SMT"}, "SEN68+BOARD": {"ALT_BO"}, "SEN63C+BOARD": {"BASE_BO"}, "SEN68+CHIP": {"ALT_SMT"}, "SEN63C+CHIP": {"BASE_SMT"}}
NOPART = {"LINKED": {f"R{k}" for k in (1, 2, 3, 4, 7, 8)} | {f"JP{k}" for k in range(1, 16)}, "OPEN": {"JP16", "JP17", "JP18"}}     # 부품 없는 자리
POLAR = {*(f"C{k}" for k in (1, 2, 6, 7, 8, 9, 10, 11, 16)), "D1", "BZ1", *(f"Q{k}" for k in (1, 2, 3, 4)), *(f"U{k}" for k in range(1, 8)), *(f"J{k}" for k in (5, 7, 8, 9, 10, 11, 12, 13, 14))}
ok(POLAR == {r for r, s in SILK.items() if "POL" in s}, f"극성 표시: {sorted(POLAR ^ {r for r, s in SILK.items() if 'POL' in s})}")
bomref = {r for r in REFS if not re.match(r"TP|JP", r)} - NOPART["LINKED"]
ok(set(SILK) >= REFS and all(SILK[r].get("SIDE") for r in REFS), "Silk 칸이 빈 부품")
for r in sorted(REFS):
    e = SILK[r].get("EMPTY", "")
    if r in bomref:
        ok(e in WHEN and WHEN[e] == {v for v in NEED if r in FIT[v]}, f"{r}: 비움 표시 '{e}' ≠ 실장 {sorted(v for v in NEED if r in FIT[v])}")
    else:
        ok(e == next((k for k, s in NOPART.items() if r in s), ""), f"{r}: 부품 없는 자리의 표시 '{e}'")
    ok(" ".join(SILK[r].values()).isascii(), f"{r}: 인쇄 글자에 영문·기호가 아닌 것")
for r in ("R1", "R2", "R3", "R4", "R7", "R8"):
    ok(SILK[r].get("WARN") == "WIRE OK", f"{r}: 선으로 이어도 되는 표시")
for r in [f"R{k}" for k in (*range(9, 18), 18, 19, 20, 21, 22)]:
    ok(SILK[r].get("WARN") == "R ONLY", f"{r}: 'R만' 표시")
RAIL = {**{r: {"3V3": v} for r, v in dict(J7=RB, J8=RB, J9=RC, J10=RA, J11="J11.2", U1=MCU3).items()}, "J3": {"3V3_A": RA, "3V3_B": RB, "3V3_C": RC, "3V3_MCU": MCU3}}
FIX = {"U2": {"OUT": RA, "VIN": V5}, "U3": {"OUT": RB, "VIN": V5}, "U4": {"OUT": RC, "VIN": V5}, "J1": {"EN": "U1.2", "BOOT": GPIO[0], "IO14": GPIO[14]}, "J12": {"SDA": "Q3.3", "SCL": "Q4.3"},
       "J11": {"GND": "J11.1"}, "J13": {"TXD": GPIO[16], "RXD": "JP14.3"}, "J14": {"TXD": GPIO[17], "RXD": "JP15.3"},
       "J5": {"VCC": V5, **{a: PIN[b_] for a, b_ in dict(CS="PIN_TFT_CS", RST="PIN_TFT_RST", DC="PIN_TFT_DC", MOSI="PIN_TFT_MOSI", SCK="PIN_TFT_SCK", LED="PIN_TFT_BL", MISO="PIN_SPI_MISO", TCLK="PIN_TFT_SCK",
                            TCS="PIN_TOUCH_CS", TDIN="PIN_TFT_MOSI", TDO="PIN_SPI_MISO", TIRQ="PIN_TOUCH_IRQ").items()}},
       "U1": {s: f"U1.{k}" for k, s in BOARD.items() if s not in ("GND", "3V3", "5V")}}
for r in sorted(SILK):
    for x in SILK[r].get("PIN", "").split():
        k, nm = x.split("=")
        want = {"GND": GND, "5V": "U1.19" if r == "U1" else V5, "SDA": SDA, "SCL": SCL, **RAIL.get(r, {}), **FIX.get(r, {})}.get(nm)
        ok(want is not None, f"{r}: 모르는 핀 이름 {nm}")
        if want:
            same(f, f"{r}.{k}", want, f"인쇄 {nm}")
for r, k in {"U1": 38, "U2": 3, "U3": 3, "U4": 3, "J1": 6, "J2": 1, "J3": 4, "J4": 1, "J5": 14, "J7": 4, "J8": 4, "J9": 4, "J10": 6, "J11": 4, "J12": 4, "J13": 5, "J14": 4}.items():
    ok(len(SILK[r].get("PIN", "").split()) == k, f"{r}: 핀 이름 {k}개가 아님")
for r, nm in zip([f"TP{k}" for k in range(2, 14)], ("TFT_SCK", "TFT_MOSI", "SPI_MISO", "TFT_CS", "TFT_DC", "TFT_RST", "TFT_BL", "TOUCH_CS", "TOUCH_IRQ", "BUZZER", "ZE07_RX", "ZE08_RX")):
    t = {"TOUCH_CS": "TCS", "TOUCH_IRQ": "TIRQ", "BUZZER": "BUZ", "ZE07_RX": "CO", "ZE08_RX": "HCHO"}.get(nm, nm.split("_")[-1])
    ok(SILK[r]["VAL"] == t and NET[f"{r}.1"].lstrip("/") == nm, f"{r}: 인쇄 {SILK[r]['VAL']}, 연결 {NET[f'{r}.1']}")
print(f"인쇄 표시: 부품 {len(SILK)}, 극성 {len(POLAR)}, 비움·조건 {sum(bool(SILK[r].get('EMPTY')) for r in bomref)}")

print(f"부품 {len(REFS)}, 대조 {count}건, 어긋남 {len(fails)}")
for m in fails:
    print("  ✗", m)

if "--pdf" in sys.argv:
    import pymupdf
    out = HERE / "out"
    out.mkdir(exist_ok=True)
    cli("sch", "export", "pdf", "--drawing-sheet", HERE / "aqmon.kicad_wks", "-o", out / "schematic.pdf", SCH)
    names = ["0-all", *[p.stem for p in sorted(HERE.glob("[1-9]-*.kicad_sch"))]]
    with pymupdf.open(out / "schematic.pdf") as d:
        ok(len(d) == len(names), "쪽수")
        for nm, p in zip(names, d):
            p.get_pixmap(dpi=150).save(out / f"{nm}.png")
        d.subset_fonts()
        d.ez_save(out / "small.pdf")
    (out / "small.pdf").replace(out / "schematic.pdf")
    print("그림:", out)
sys.exit(bool(fails))
