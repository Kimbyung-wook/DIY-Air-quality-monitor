"""PCB판 전용 풋프린트 (시험 배치용). 실행: python docs/pcb/kicad/gen_footprints.py  →  aqmon.pretty/

- 실측 전 치수는 DIMS 한 곳에 모음. 재면 여기만 고치고 gen_footprints.py → gen_pcb.py를 다시 실행
- 설명 (descr)에 근거를 적음. "가정" = 실측·데이터시트로 확인하지 못함
- 좌표: KiCad와 같음 (Y 아래가 +), 부품을 얹는 면에서 봄
"""
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE / "aqmon.pretty"

# ── 실측하면 바꿀 값 (mm) ─────────────────────────────
DIMS = {
    "tft_rows": 73.23,      # 화면 14핀 줄 ↔ 4핀 줄: 도면 73.01 (lcdwiki MSP2401)과 사용자 측정 73.45의 가운데
    "tft_play": 0.4,        # 4핀 받침 소켓이 세로로 움직일 수 있는 거리 ± (긴 구멍). 두 값을 모두 덮음
    "tft_shift": 0.32,      # 두 줄 중심의 좌우 어긋남 (같은 도면, 가정)
    "mcu_rows": 22.86,      # NodeMCU-32S 핀 두 줄 (가정)
    "ze07_rows": 22.8,      # ZE07-CO 핀 두 줄 (매뉴얼 v1.7 Fig 1, 실물 확인 전)
}
# 풋프린트 이름 ← 회로도 부품 (gen_schematic.py가 Footprint 칸에 넣음)
FP = {
    **{f"R{k}": "R_Lead_0805" for k in (5, 6, 9, 11, 12, 13, 18, 19, 20, 21)}, **{f"R{k}": "R_Lead_0805_Cut" for k in (1, 2, 3, 4, 7, 8)},
    "C2": "C_1000u_Flat", **{f"C{k}": "C_1206_TantB" for k in (6, 7, 8)}, **{f"JP{k}": "JP_Open" for k in (16, 17, 18)},
    **{f"U{k}": "LDO_HW764_SOT223" for k in (2, 3, 4)}, "U1": "NodeMCU-32S_Socket", "J5": "Socket_1x14_H16", "J6": "Socket_1x04_H16_Slot",
    "J11": "SCD41_Module_Socket", "U7": "SGP40_DFN6", "J13": "ZE07-CO_Socket",
}


def pad(num, x, y, w, h=None, drill=None, shape="circle", layers=None, rr=0.25):
    h = h or w
    if drill:
        kind, layers = ("np_thru_hole", '"*.Cu" "*.Mask"') if num is None else ("thru_hole", '"*.Cu" "*.Mask"')
        if shape == "circle" and w != h:
            shape = "oval"
    else:
        kind, shape, layers = "smd", "rect" if rr == 0 else "roundrect", layers or '"F.Cu" "F.Paste" "F.Mask"'
    d = "" if not drill else f" (drill oval {drill[0]:g} {drill[1]:g})" if isinstance(drill, tuple) else f" (drill {drill:g})"
    return (f'  (pad "{num or ""}" {kind} {shape} (at {x:.4f} {y:.4f}) (size {w:g} {h:g}){d} (layers {layers})'
            + (f" (roundrect_rratio {rr:g})" if shape == "roundrect" else "") + ")")


def rect(layer, x0, y0, x1, y1, w=0.05):
    return f'  (fp_rect (start {x0:.4f} {y0:.4f}) (end {x1:.4f} {y1:.4f}) (stroke (width {w:g}) (type solid)) (fill no) (layer "{layer}"))'


def line(layer, x0, y0, x1, y1, w=0.12):
    return f'  (fp_line (start {x0:.4f} {y0:.4f}) (end {x1:.4f} {y1:.4f}) (stroke (width {w:g}) (type solid)) (layer "{layer}"))'


def fp(name, descr, items, attr="smd", extra=()):
    out = [f'(footprint "{name}"', "  (version 20240108)", '  (generator "gen_footprints")', '  (layer "F.Cu")', f'  (descr "{descr}")', f"  (attr {attr})",
           '  (property "Reference" "REF**" (at 0 0 0) (layer "F.Fab") (effects (font (size 0.8 0.8) (thickness 0.12))))',
           f'  (property "Value" "{name}" (at 0 1 0) (layer "F.Fab") (hide yes) (effects (font (size 0.8 0.8) (thickness 0.12))))', *extra, *items, ")"]
    (OUT / f"{name}.kicad_mod").write_text("\n".join(out) + "\n", encoding="utf-8", newline="\n")


def row(nums, x0, y0, dx, dy, w, drill, h=None, sq=True):
    return [pad(n, x0 + i * dx, y0 + i * dy, w, h, drill, "rect" if sq and i == 0 else "circle") for i, n in enumerate(nums)]


def main():
    OUT.mkdir(exist_ok=True)
    for f in OUT.glob("*.kicad_mod"):
        f.unlink()
    tie = '  (net_tie_pad_groups "1, 2")'
    # 저항 자리 (DEC-PCB-16): 2.54 구멍 2개 Ø0.8의 패드가 안쪽 ±0.5까지 → 0805 단자 (중심에서 0.6~1.0)가 같은 패드에 얹힘.
    # 리드 1/4W는 약 Ø0.5~0.6 (가정). 외곽은 세운 몸통 Ø2.5 (가정)가 어느 쪽 구멍 위에 서도 되게
    for nm, cut in (("R_Lead_0805", False), ("R_Lead_0805_Cut", True)):
        it = [pad(n, s * 1.27, 0, 1.54, 1.5, 0.8, "roundrect") for n, s in (("1", -1), ("2", 1))]
        if cut:     # 칼로 자를 다리: 폭 0.4, 길이 1.0
            it.append('  (fp_poly (pts (xy -0.7 -0.2) (xy 0.7 -0.2) (xy 0.7 0.2) (xy -0.7 0.2)) (stroke (width 0) (type solid)) (fill yes) (layer "F.Cu"))')
        it += [rect("F.CrtYd", -2.55, -1.3, 2.55, 1.3), rect("F.Fab", -1, -0.63, 1, 0.63, 0.1)]
        fp(nm, "2 holes 2.54 d0.8 for an upright leaded resistor, 0805 also fits on the same pads" + (", pads joined by a 0.4 mm strip to cut" if cut else ""), it,
           "through_hole" + (" allow_soldermask_bridges" if cut else ""), [tie] if cut else [])
    # 1000uF 눕힘: 다리 간격 5.0, 타이 구멍 (비도금 Ø2.2)
    fp("C_1000u_Flat", "Radial cap 10.3x17.5 laid flat (measured body), lead pitch 5.0, 2 cable tie holes d2.2", [
        pad("1", 0, 0, 1.8, drill=0.9, shape="rect"), pad("2", 0, 5.0, 1.8, drill=0.9), pad(None, 13.4, 2.5 - 5.8, 2.2, drill=2.2), pad(None, 13.4, 2.5 + 5.8, 2.2, drill=2.2),
        rect("F.CrtYd", -1.15, 2.5 - 5.3, 19.8, 2.5 + 5.3), rect("F.Fab", 2.0, 2.5 - 5.15, 19.5, 2.5 + 5.15, 0.1),
        line("F.SilkS", 2.0, 2.5 - 5.15, 19.5, 2.5 - 5.15), line("F.SilkS", 19.5, 2.5 - 5.15, 19.5, 2.5 + 5.15), line("F.SilkS", 19.5, 2.5 + 5.15, 2.0, 2.5 + 5.15),
        line("F.SilkS", 2.0, 2.5 + 5.15, 2.0, 2.5 - 5.15)], "through_hole")
    fp("C_1206_TantB", "1206 ceramic or EIA-3528 (B) tantalum, pads = KiCad CP_EIA-3528-21_Kemet-B", [
        pad("1", -1.54, 0, 1.34, 2.39, rr=0.18), pad("2", 1.54, 0, 1.34, 2.39, rr=0.18), rect("F.CrtYd", -2.3, -1.4, 2.3, 1.4), rect("F.Fab", -1.75, -1.4, 1.75, 1.4, 0.1)])
    # 3패드 점퍼: KiCad SolderJumper-3 P1.3 Bridged12와 같은 패드, 둘을 1.7 간격으로 겹치려고 외곽만 좁힘
    fp("JP_Open", "Open solder jumper 2 pads 1.5x2.0 gap 0.4", [
        pad("1", -0.95, 0, 1.5, 2.0, layers='"F.Cu" "F.Mask"', rr=0), pad("2", 0.95, 0, 1.5, 2.0, layers='"F.Cu" "F.Mask"', rr=0), rect("F.CrtYd", -1.9, -1.2, 1.9, 1.2)],
       "smd exclude_from_pos_files")
    fp("JP3_Bridged12", "SolderJumper-3 P1.3 pads 1.0x1.5 bridged 1-2 (same copper as the KiCad part), tight courtyard", [
        *[pad(str(i + 1), -1.3 + 1.3 * i, 0, 1.0, 1.5, layers='"F.Cu" "F.Mask"', rr=0) for i in range(3)],
        '  (fp_poly (pts (xy -0.9 -0.3) (xy -0.4 -0.3) (xy -0.4 0.3) (xy -0.9 0.3)) (stroke (width 0) (type solid)) (fill yes) (layer "F.Cu"))',
        rect("F.CrtYd", -1.95, -0.84, 1.95, 0.84)], "smd exclude_from_pos_files exclude_from_bom allow_soldermask_bridges", [tie])
    # HW-764 (핀 순서 왼쪽부터 GND·OUT·VIN)와 SOT-223 (탭이 위)이 같은 패드를 씀. 구멍은 칩 발 바로 안쪽 (몸체 밑 y 1.4), 발 자리 (y 2.45~4.15)는 구멍 없이 온전함
    # 구멍 둘레와 발 패드 사이 0.2는 솔더 마스크로 덮음 (구리는 이어짐) → 칩을 달 때 납이 구멍으로 안 빠짐
    fp("LDO_HW764_SOT223", "SOT-223-3 (tab = 2) and HW-764 module 3 holes 2.54 d1.0 merged into the lead pads (pin order GND OUT VIN from photo, 가정)", [
        *[pad(str(i + 1), -2.54 + 2.54 * i, 1.4, 1.7, drill=1.0) for i in range(3)],
        *[pad(str(i + 1), -2.3 + 2.3 * i, 3.3, 1.5, 1.7, rr=0.167) for i in range(3)], pad("2", 0, -3.15, 3.8, 2.0, rr=0.125),
        *[pad(str(i + 1), -2.42 + 2.42 * i, 2.2, 1.2, 1.4, layers='"F.Cu"', rr=0) for i in range(3)],
        pad("2", 0, -1.0, 5.6, 2.4, layers='"F.Cu"', rr=0), pad("2", 0, 0.5, 1.6, 1.4, layers='"F.Cu"', rr=0),      # 탭까지 넓은 구리 (열)
        rect("F.CrtYd", -4.2, -4.4, 4.2, 4.4), rect("F.Fab", -3.25, -1.75, 3.25, 1.75, 0.1),
        *[line("F.SilkS", s * 3.75, -1.85, s * 3.75, 1.85) for s in (-1, 1)]], "through_hole")
    # NodeMCU: USB가 아래. 1 = 왼쪽 위 (안테나 쪽 3V3), 19 = 왼쪽 아래 (5V), 20 = 오른쪽 아래 (CLK), 38 = 오른쪽 위 (GND)
    r = DIMS["mcu_rows"] / 2
    fp("NodeMCU-32S_Socket", f"2x 1x19 2.54 female socket, row pitch {2 * r:g} (가정, 실측 전), USB side down", [
        *row([str(i) for i in range(1, 20)], -r, -22.86, 0, 2.54, 1.7, 1.0), *row([str(i) for i in range(20, 39)], r, 22.86, 0, -2.54, 1.7, 1.0, sq=False),
        *[rect("F.CrtYd", s * r - 1.35, -24.2, s * r + 1.35, 24.2) for s in (-1, 1)], rect("F.Fab", -13, -24.25, 13, 24.25, 0.1),
        *[line("F.SilkS", s * (r - 1.3), -24.13, s * (r - 1.3), 24.13) for s in (-1, 1)]], "through_hole")
    fp("Socket_1x14_H16", "1x14 2.54 female socket, insulator 16.13 (Samtec ESQ-114-33), pin 1 at top", [
        *row([str(i + 1) for i in range(14)], 0, -13 * 1.27, 0, 2.54, 1.7, 1.0), rect("F.CrtYd", -1.35, -14 * 1.27 - 0.1, 1.35, 14 * 1.27 + 0.1),
        rect("F.SilkS", -1.25, -14 * 1.27, 1.25, 14 * 1.27, 0.12)], "through_hole")
    # 받침 소켓: 다리 0.64 각 (Samtec ESW/ESQ 카탈로그 F-226)이 세로로 ±tft_play 움직이는 긴 도금 구멍. 폭 1.0의 둥근 끝에서 다리 모서리가 닿는 곳을 뺌
    p = DIMS["tft_play"]
    L = 2 * (0.32 + p + 0.5 - (0.25 - 0.32 ** 2) ** 0.5) + 0.2      # 0.2 = 도금 구멍 공차 ±0.08과 여유
    fp("Socket_1x04_H16_Slot", f"1x4 2.54 support socket, insulator 16.13 (Samtec ESQ-104-33, tail 0.64 sq), plated slots 1.0x{L:.2f} allow +-{p:g} across the row, pin 1 at top", [
        *[pad(str(i + 1), 0, -3.81 + 2.54 * i, round(L + 0.7, 2), 1.7, (round(L, 2), 1.0), "oval") for i in range(4)],
        rect("F.CrtYd", -1.35 - p, -5.18, 1.35 + p, 5.18), rect("F.SilkS", -1.25 - p, -5.08, 1.25 + p, 5.08, 0.12)], "through_hole")
    for n in (1, 4, 6):     # 시험 핀: KiCad 핀헤더와 같은 구멍·패드, 외곽만 실제 플라스틱 (2.54)에 맞춤
        fp(f"TestHole_1x{n:02d}", f"1x{n} 2.54 holes d1.0 for a test probe or pin header, pin 1 at top", [
            *row([str(i + 1) for i in range(n)], 0, -(n - 1) * 1.27, 0, 2.54, 1.7, 1.0), rect("F.CrtYd", -1.35, -n * 1.27 - 0.1, 1.35, n * 1.27 + 0.1)], "through_hole")
    # 보유 SCD41 모듈 소켓: docs/parts/scd41_module/*.kicad_mod와 같은 핀, 모듈 외곽은 그림만 (실장형 칩 자리와 겹치는 대체품)
    fp("SCD41_Module_Socket", "1x04 2.54 socket for the SCD41 module 13.2x22.2 (pin order GND VDD SCL SDA from a look-alike photo, 가정)", [
        *row([str(i + 1) for i in range(4)], 0, -3.81, 0, 2.54, 1.7, 1.0), rect("F.CrtYd", -1.35, -5.15, 1.25, 5.15), rect("F.Fab", -1.5, -6.6, 20.7, 6.6, 0.1),
        rect("F.SilkS", -1.25, -5.08, 1.25, 5.08, 0.12)], "through_hole")
    # SGP40: 1~3 왼쪽 위→아래, 4~6 오른쪽 아래→위, EP = 7. Fig 14: 패드 0.55 × 0.4, 간격 0.8, 줄 2.3, EP 1.25 × 1.7
    fp("SGP40_DFN6", "Sensirion SGP40 DFN-6 2.44x2.44, land pattern from datasheet v1.2 Fig 14", [
        *[pad(str(i + 1), -1.15, -0.8 + 0.8 * i, 0.55, 0.4) for i in range(3)], *[pad(str(i + 4), 1.15, 0.8 - 0.8 * i, 0.55, 0.4) for i in range(3)],
        pad("7", 0, 0, 1.25, 1.7, rr=0.1), rect("F.CrtYd", -1.65, -1.5, 1.65, 1.5), rect("F.Fab", -1.22, -1.22, 1.22, 1.22, 0.1)])
    # ZE07 (캔 쪽에서 봄, 매뉴얼 Fig 1·2): 1 = 왼쪽 가운데 → 아래로 5, 6 = 오른쪽 아래 (변에서 1.8) → 위로 15. 원점 = 기판 가운데 (25.4 × 22.4)
    z = DIMS["ze07_rows"] / 2
    y1 = 22.4 / 2 - 11.48
    fp("ZE07-CO_Socket", f"2.0 sockets 1x5 + 1x10, row pitch {2 * z:g} (manual v1.7 Fig 1, 실물 확인 전)", [
        *row([str(i) for i in range(1, 6)], -z, y1, 0, 2.0, 1.4, 0.8), *row([str(i) for i in range(6, 16)], z, 22.4 / 2 - 1.8, 0, -2.0, 1.4, 0.8),
        rect("F.CrtYd", -z - 1.1, y1 - 1.1, -z + 1.1, y1 + 9.1), rect("F.CrtYd", z - 1.1, 11.2 - 1.8 - 19.1, z + 1.1, 11.2 - 0.7),
        rect("F.SilkS", -12.7, -11.2, 12.7, 11.2, 0.12)], "through_hole")
    (HERE / "fp-lib-table").write_text('(fp_lib_table\n  (version 7)\n  (lib (name "aqmon") (type "KiCad") (uri "${KIPRJMOD}/aqmon.pretty") '
                                       '(options "") (descr "PCB판 전용 풋프린트, 시험"))\n)\n', encoding="utf-8", newline="\n")
    print("풋프린트", len(list(OUT.glob("*.kicad_mod"))))


if __name__ == "__main__":
    main()
