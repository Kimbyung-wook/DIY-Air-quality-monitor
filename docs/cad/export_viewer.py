# -*- coding: utf-8 -*-
"""조립 순서 3D 뷰어 HTML 만들기: docs/cad/assembly-viewer.html (파일 하나, GLB를 base64로 넣음).

실행 (docs/cad 에서):  uv run python export_viewer.py [--rev HEAD | --gen 경로] [--master]
- 부품: case_model.build (가공 보정 후 실제 모양, --master 면 완성 크기) → 보기용으로 호 나눔을 줄여 GLB 하나 (부품마다 노드 p00, p01 …)
- 케이스 판은 GLB 대신 2D 모양(외곽선·구멍, 판 좌표) + 놓는 면 + 두께를 JSON으로 → 브라우저가 밀어 올림 (three.js ExtrudeGeometry).
  판 메시가 GLB의 약 80 % 라 이렇게 해야 HTML이 1 MB 안팎 (앱 안 브라우저 파일 열기 한도 약 2 MB 인코딩)
- 단계: check_assembly.assembly_steps (간섭 검사와 같은 경로 정의, 한 곳)
- 배선: 생성기 WIRES·BACK_WIRES·QT1_ROUTE·QT2_ROUTE·QT3_ROUTE (정면 2D 경로, fold-panel-wiring.svg와 같음)를 판마다 정한 높이(Z)에 올림
  + TFT 점퍼 T01~T14 (TFT_NETS): 핀헤더 → 판1+판2 위 컷아웃 → 격벽 왼쪽 선 통로 (다발) → NodeMCU 패드 (T01·T02 포함, 옛 생성기는 레인 칸 4). **경로 근사**
- 선 길이 (근사) → wire-lengths.md (하네스 docs/wiring-harness.md 길이 칸 확인용)
"""
import argparse
import base64
import json
import math
import os
import sys
import tempfile

import build123d as bd

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import case_model as cm   # noqa: E402
import check_assembly as ca   # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
TEMPLATE = os.path.join(HERE, "viewer_template.html")
THREE_VER = "0.160.0"
VENDOR_DIR = os.path.join(HERE, ".cache", f"three-{THREE_VER}")   # git 안 올림 (.gitignore), 없으면 jsDelivr에서 받음
VENDOR_FILES = {"three": "build/three.module.min.js", "orbit": "examples/jsm/controls/OrbitControls.js",
                "gltf": "examples/jsm/loaders/GLTFLoader.js", "bgu": "examples/jsm/utils/BufferGeometryUtils.js"}
LIFT = 0.8          # 선이 판·PCB 면에서 뜨는 높이
QT_R = 1.0          # STEMMA QT 케이블 반지름 (4가닥 띠, 근사)

# 하네스 번호 (docs/wiring-harness.md): 생성기 선 순서가 아니라 끝점으로 붙임 (판1 배치가 바뀌어도 맞게)
MCU_W = {"5V": ("W01", "NodeMCU 5V → 레인 칸 1 5V"), "GND": ("W02", "NodeMCU GND → 레인 칸 1 GND"),
         "22": ("W03", "NodeMCU IO22 → 레인 칸 1 SCL"), "21": ("W04", "NodeMCU IO21 → 레인 칸 1 SDA")}
ADC_W = {"34": ("W09", "분압 ① 탭 → IO34"), "35": ("W11", "분압 ② 탭 → IO35")}
ZE_W = {15: ("W13", "ZE07 Vin → 레인 칸 2 5V"), 14: ("W14", "ZE07 GND → 레인 칸 2 GND"), 8: ("W15", "ZE07 TXD → IO16")}
QT_KEY = {"3V3S": "3.3V", "GND": "GND", "SCL": "SCL", "SDA": "SDA"}


def wire_id(g, net, segs):
    """생성기 WIRES 한 가닥 → (번호, 이름). 끝점으로 판별."""
    p0, p1 = segs[0][1][0], segs[-1][1][-1]
    near = lambda a, b: math.dist(a, b) < 1e-6
    for row, names in (("J1", g.MCU_J1), ("J3", g.MCU_J3)):
        for nm in names:
            q = g.mcu_pin(row, nm)
            if near(p0, q) and nm in MCU_W and segs[0][0] == "P1":
                return MCU_W[nm]
            if near(p1, q) and net == "ADC" and nm in ADC_W:
                return ADC_W[nm]
    if segs[0][0] == "P2":
        for n, x, y in g.ZE_PINS:
            if near(p0, (x, y)) and n in ZE_W:
                return ZE_W[n]
        for nm, x, y in g.SCD_HDR_PINS:
            if near(p1, (x, y)):
                if hasattr(g, "QT_EMPTY_BODY"):
                    return f"W17 {nm}", f"QT③ 끝 → SCD41 {nm}"
                return f"W18 {nm}", f"QT① 끝 → SCD41 {nm}"
    if near(p0, g.QT2_FAN) or abs(p0[0] - g.QT2_FAN[0]) < 1e-6:
        k = QT_KEY.get(net, net)
        if hasattr(g, "QT1_FAN_Y") and any(abs(p0[1] - y) < 1e-6 for y in g.QT1_FAN_Y.values()):   # QT②와 X가 같음 → 팬 Y로 가름
            return f"W18 {k}", f"QT① 끝 {k} → 레인 칸 4"
        return f"W19 {k}", f"QT② 끝 {k} → 레인 칸 3"
    raise RuntimeError(f"하네스 번호를 못 붙인 선: {net} {p0} → {p1} (export_viewer.wire_id 고치기)")


def back_id(g, k, net, segs):
    """생성기 BACK_WIRES → (번호, 이름). a48b5cd부터: 470µF 다리 2가닥 (+ → HW-764 3V3, − → GND, 하네스 W07), 분압 없음.
    그 전: 앞 4가닥 = 1000µF 2개 × (+, −), 나머지 = 분압 입력·GND."""
    if len(g.CAPS_P1) == 1:
        sign = "−" if net == "GND" else "+"
        return f"W07 {sign}", f"{g.CAP_UF}µF {sign} → HW-764 {'GND' if net == 'GND' else '3V3'} (모듈에 직접 납땜)"
    if k < 4:
        cap = g.CAPS_P1[k // 2][4]
        wid = "W06" if cap == "5V" else "W07"
        return f"{wid} {'−' if net == 'GND' else '+'}", f"1000µF ({cap}) {'−' if net == 'GND' else '+'} → 레인 {'GND' if net == 'GND' else cap} (띠 뒤)"
    return {"5V": ("W08", "분압 ① 입력 ← 5V"), "3V3S": ("W10", "분압 ② 입력 ← 센서 3.3V"), "GND": ("W08·W10 GND", "분압 GND")}[net]


NET_NAME = {"5V": "5V", "3V3": "3.3V", "3V3S": "센서 3.3V", "GND": "GND", "SDA": "I2C SDA", "SCL": "I2C SCL",
            "TXD": "UART ZE07 TXD → RX", "ADC": "ADC 분압", "SCK": "SPI SCK", "MOSI": "SPI MOSI", "MISO": "SPI MISO",
            "CS": "TFT CS", "DC": "TFT DC", "RST": "TFT RST", "LED": "백라이트 PWM", "TCS": "터치 CS", "TIRQ": "터치 IRQ"}


def plen(pts):
    return sum(math.dist(a, b) for a, b in zip(pts, pts[1:]))


def wires3d(g):
    """[{id, name, signal, color, r, group, pts[[x,y,z]], note}] — 판 정면 2D 경로를 판 높이로 올림."""
    pad1 = g.Z_P1 - g.TAPE_T - g.PCB_T            # NodeMCU PCB 부품면 (패드)
    lay = {"P1": pad1 - LIFT, "P2": g.Z_P2B + LIFT, "P3": g.Z_P3 - LIFT}
    rows = g.LANE_ROWS["레인"]
    ends = {}
    for (blk, col), use in g.LANE_SLOTS.items():
        for r in use:
            if r in g.SLOT_OFF.get((blk, col), {}):
                i = rows.index(r)
                ends[tuple(round(v, 6) for v in g.slot_end(blk, col, r))] = g.Z_P1 - g.LANE_TAPE_T - getattr(g, "LANE_ROW_Z0", 0.0) - i * g.LANE_P - g.LANE_P / 2
    mcu = {}
    for row, names in (("J1", g.MCU_J1), ("J3", g.MCU_J3)):
        for nm in names:
            mcu[tuple(round(v, 6) for v in g.mcu_pin(row, nm))] = pad1
    ze = {tuple(round(v, 6) for v in (x, y)): g.Z_P2B + getattr(g, "ZE_LIFT", 0.0) + g.ZE_PCB for _n, x, y in g.ZE_PINS}   # 캔 쪽 땜 자리 (PCB가 막대로 뜸)

    def end_z(panel, p):
        k = tuple(round(v, 6) for v in p)
        if panel == "P1" and k in ends:
            return ends[k]
        if panel == "P1" and k in mcu:
            return mcu[k]
        if panel == "P2" and k in ze:
            return ze[k]
        return None

    def lift(segs, first_z=None, last_z=None):
        out = []
        for si, (panel, pts) in enumerate(segs):
            z = lay[panel]
            for pi, p in enumerate(pts):
                q = [p[0], p[1], z]
                if out and math.dist(out[-1][:2], q[:2]) < 1e-9 and abs(out[-1][2] - z) < 1e-9:
                    continue
                if pi == 0 and si == 0:
                    ez = first_z if first_z is not None else end_z(panel, p)
                    if ez is not None:
                        out.append([p[0], p[1], ez])
                out.append(q)
            if si == len(segs) - 1:
                ez = last_z if last_z is not None else end_z(panel, pts[-1])
                if ez is not None:
                    out.append([pts[-1][0], pts[-1][1], ez])
        return out

    W = []
    for net, segs in g.WIRES:
        wid, nm = wire_id(g, net, segs)
        last = None
        if "SCD41" in nm:   # SCD41 4핀 끝 높이 (b75cc98부터 W17, 그 전 W18)
            last = g.part_body_z([p for p in g.PARTS if p[7] == "SCD41"][0])[1]
        W.append(dict(id=wid, name=nm, net=net, signal=NET_NAME.get(net, net), color=g.WC[net], r=g.WIRE_D / 2, group="bundle", pts=lift(segs, last_z=last)))
    for k, (net, segs) in enumerate(g.BACK_WIRES):
        wid, nm = back_id(g, k, net, segs)
        zl = g.Z_P1 - g.CAP_Z[0] / 2 if hasattr(g, "CAP_Z") else g.Z_P1 - LIFT   # a48b5cd: 캡이 판1에서 CAP_Z[0] 뜸 → 다리는 판1 ↔ 캡 사이
        p1 = [[x, y, zl] for x, y in segs[0][1]]
        W.append(dict(id=wid, name=nm, net=net, signal=NET_NAME.get(net, net), color=g.WC[net], r=g.WIRE_D / 2, group="bundle", pts=p1))
    if hasattr(g, "QT_EMPTY_BODY"):   # 생성기 b75cc98 (사용자 사진 2026-12-26): 레인 ─ QT① ─ SEN6x 위, 레인 ─ QT② ─ SHT45 위, SHT45 아래 ─ QT③ ─ SCD41
        zb_, zs_ = g.Z_P3 - sum(g.QT_BRK_Z) / 2, g.Z_P3 - sum(g.QT_SHT_Z) / 2
        zscd = g.part_body_z([p for p in g.PARTS if p[7] == "SCD41"][0])[1]
        qts = (("W18 QT①", "QT① 케이블 SEN6x 보드 위 → 테이프 힌지 2 → 판2 → 테이프 힌지 1 컷아웃 → 판1 레인 옆 (칸 4)", g.QT1_ROUTE, zb_, None),
               ("W19 QT②", "QT② 케이블 SHT45 위 → 테이프 힌지 2 → 판2 → 테이프 힌지 1 컷아웃 → 판1 레인 옆 (칸 3)", g.QT2_ROUTE, zs_, None),
               ("W17 QT③", "QT③ 케이블 SHT45 아래 → 테이프 힌지 2 → SCD41", g.QT3_ROUTE, zs_, zscd))
    elif hasattr(g, "QT_PLUGS"):   # 생성기 4dd5ad2: 레인 ─ QT② ─ SHT45 ─ QT③ ─ SEN6x 보드 ─ QT① ─ SCD41, 플러그 높이는 QT_*_Z 가운데
        zb_, zs_ = g.Z_P3 - sum(g.QT_BRK_Z) / 2, g.Z_P3 - sum(g.QT_SHT_Z) / 2
        qts = (("W18 QT①", "QT① 케이블 SEN6x 보드 → 테이프 힌지 2 → SCD41", g.QT1_ROUTE, zb_, None),
               ("W19 QT②", "QT② 케이블 SHT45 → 테이프 힌지 2 → 판2 → 테이프 힌지 1 컷아웃 → 판1 레인 옆", g.QT2_ROUTE, zs_, None),
               ("W17 QT③", "QT③ 케이블 SHT45 아래 → SEN6x 보드 아래 (QT 암-암 50)", g.QT3_ROUTE, zs_, zb_))
    else:
        zq = g.Z_P3 - g.Z_BRK_TOP - g.QT_PLUG_H / 2
        qts = (("W18 QT①", "QT① 케이블 브레이크아웃 → 테이프 힌지 2 → SCD41", g.QT1_ROUTE, zq, None),
               ("W19 QT②", "QT② 케이블 브레이크아웃 → 테이프 힌지 2 → 판2 → 테이프 힌지 1 컷아웃 → 판1 레인 옆", g.QT2_ROUTE, zq, None))
    for wid, nm, route, fz, lz in qts:
        W.append(dict(id=wid, name=nm, net="QT", signal="STEMMA QT 4가닥 (3.3V·GND·SCL·SDA)", color="#37474f", r=QT_R, group="bundle",
                      pts=[[max(p[0], QT_R + 0.1), p[1], p[2]] for p in lift(route, first_z=fz, last_z=lz)]))
    # ↑ 생성기 2D 경로는 테이프 힌지 2를 판 가장자리 X 0 (= 옆벽 면, CLR_SIDE 0)에서 건너게 그림 → 3D에서는 케이블이 접힌 판2·판3 사이
    #   (힌지 안쪽)로 건넌다고 보고 X ≥ 반지름 + 0.1로 (근사 경로 탓 옆벽 면 닿음 없앰, QT② 판2 세로 구간 X 1.0도 같이 1.1)
    # TFT 점퍼 (DEC-HW-23, 사용자 2026-12-12 "TFT 선들은 옆의 격벽 안쪽으로 정리"): 하우징 뒤 끝 → 판1+판2 위 컷아웃 안에서
    # 왼쪽으로 → 격벽 왼쪽 선 통로 (X 0 ~ 격벽, 다발 4열 × 4층) → 통로 아래 끝 (격벽 아래 ↔ NodeMCU 위) → 패드·레인 칸 4
    hx = g.TFT_X0 + g.TFT_W / 2
    pr = g._pin_row
    zje = g.Z_TFT_BACK + g.JUMPER_Z
    wx0 = g.WALL_R[0]                              # 격벽 왼쪽 면 (통로 오른쪽 끝)
    ynot = g.P12_NOTCH[2]                          # 위 컷아웃 아래 끝
    ymcu = g.MCU_Y0 + g.MCU_W                      # NodeMCU 위 끝
    zmcu = g.Z_P1 - g.TAPE_T - 6.0                 # NodeMCU 앞 끝 (부품 높이 6, 근사)
    yfan = (g.WALL_R[2] + ymcu) / 2                # 통로 아래 끝에서 갈라지는 높이 (격벽 아래 ↔ NodeMCU 위)
    P = 1.2                                        # 다발 피치 (선 지름 1.1)
    zfront = zmcu - 1.0                            # NodeMCU 앞을 지나는 높이
    solder = getattr(g, "TFT_SOLDER", False)
    park = None if solder else ca.jumper_park(g)
    zcap = g.Z_P1 - g.CAP_Z[1] if hasattr(g, "CAP_Z") else g.Z_P1 - g.TAPE_T - max(c[3] - c[2] for c in g.CAPS_P1)   # 캡 앞 끝 (a48b5cd 470µF 떠 있음, 옛 1000µF 테이프 위)
    j1 = [k for k, t in enumerate(g.TFT_NETS) if t[2] == "J1"]
    j3 = [k for k, t in enumerate(g.TFT_NETS) if t[2] == "J3"]
    ln = [k for k, t in enumerate(g.TFT_NETS) if t[2] == "LANE"]
    for k, (pn, net, row, mp) in enumerate(g.TFT_NETS):
        x = hx - 6.5 * 2.54 + k * 2.54            # ▲ 핀 1 = 왼쪽 가정 (모듈 인쇄 확인)
        c, l = k % 4, k // 4
        gx = wx0 - 0.9 - (3 - c) * P               # 통로 안 X (격벽 쪽으로 붙임)
        gz = g.Z_P1 - g.TAPE_T - 1.2 - l * P       # 통로 안 Z (판1 위에 쌓음)
        yh = ynot + 1.0
        zh = zje + 1.5 + l * P                     # 컷아웃 안 가로 구간 (층마다 Z 다름)
        pts = [[x, pr, zje], [x, pr, zh], [x, yh, zh], [gx, yh, zh], [gx, yh, gz], [gx, yfan, gz]]
        if solder:   # 생성기 238e0d6: 구멍 → PCB 뒷면 위 선 다발 (4 × 4, 층마다 Y·Z) → 뒤로 → 컷아웃 → 통로 (남는 선 TFT_FREE의 접힘은 안 그림)
            by0, by1, bh = g.TFT_BUNDLE
            yb = by0 + 0.55 + (k // 4) * 1.1
            zb = g.Z_TFT_BACK + 1.1 + 0.55 + (k % 4) * 1.1
            pts = [[x, pr, g.Z_TFT_BACK], [x, yb, zb], [x, yb, zh], [x, yh, zh], [gx, yh, zh], [gx, yh, gz], [gx, yfan, gz]]
        pk = park[k] if park else (0, 0, 0)
        p0 = [x + pk[0], pr + pk[1], zje + pk[2]]    # 늘어진 하우징 뒤 끝 (단계 4, 단계 5 꽂기 전)
        head_park = [p0, [gx, g.IH + 1.0, zh], [gx, yh + 0.5, zh]]   # 앞 3점만 다름 (뷰어가 꽂는 동안 바꿈)
        if row == "LANE":                           # 격벽 아래 → 5V 캡 앞을 지나 오른쪽 선 컷아웃 → 레인 칸 4 (오른쪽에서 꽂음)
            ex, ey = g.slot_end("레인", 3, mp)
            ez = g.Z_P1 - g.LANE_TAPE_T - getattr(g, "LANE_ROW_Z0", 0.0) - rows.index(mp) * g.LANE_P - g.LANE_P / 2
            i = ln.index(k)
            zc = zcap - g.WIRE_D / 2 - 0.3           # 5V 캡 앞 바로 앞 (핀 끝보다 뒤라 패널 어셈블리를 곧게 내려도 핀에 안 닿음), 두 가닥은 Y로 나란히
            xr = ex + 1.2 + i * P
            yr = yfan - 0.6 + i * P
            pts += [[gx, yr, gz], [gx, yr, zc], [xr, yr, zc], [xr, ey, zc], [xr, ey, ez], [ex, ey, ez]]
        elif row == "J1":                           # NodeMCU 위 끝 줄: 보드 앞으로 나와 패드까지
            px, py = g.mcu_pin(row, mp)
            i = sorted(j1, key=lambda q: g.mcu_pin("J1", g.TFT_NETS[q][3])[0]).index(k)
            zj = zfront - i * P
            pts += [[gx, yfan, zj], [gx, py + 0.6, zj], [px, py + 0.6, zj], [px, py, pad1]]
        else:                                       # 아래 끝 줄: 통로 왼쪽으로 내려와 보드 앞을 지나 패드까지
            px, py = g.mcu_pin(row, mp)
            i = sorted(j3, key=lambda q: -g.mcu_pin("J3", g.TFT_NETS[q][3])[0]).index(k)
            xv = 0.9 + i * 1.15
            yv = py + 1.8 + i * 1.3
            pts += [[gx, yfan, zfront], [xv, yfan, zfront], [xv, yv, zfront], [px, yv, zfront], [px, py, zfront], [px, py, pad1]]
        W.append(dict(id=f"T{k + 1:02d}", name=f"TFT {pn} → " + ("레인 칸 4 " + mp if row == "LANE" else f"NodeMCU IO{mp}" if mp.isdigit() else f"NodeMCU {mp.split('@')[0]}"),
                      net=net, signal=NET_NAME.get(net, net), color=g.WC[net], r=g.WIRE_D / 2, group="bundle", pts=pts,
                      **(dict(solder=True) if solder else dict(park=head_park + pts[3:], hid=f"TFT 점퍼 하우징 T{k + 1:02d}"))))
    for w in W:
        w["len"] = round(plen(w["pts"]), 1)
    return W


def glb_b64(items, qs=4):
    """보기용 GLB (호 나눔 qs, 단순화 0.03). 부품 노드 이름 p00 … (OCC가 한글 이름을 깨뜨림 → JSON으로 이름)."""
    kids = []
    for k, it in enumerate(items):
        if it.poly is not None:   # 판은 2D 모양으로 (panel_json)
            continue
        s = it.shape
        s = bd.Compound(children=[s]) if isinstance(s, bd.Solid) else (s if isinstance(s, bd.Compound) else bd.Compound([s]))
        s.label = f"p{k:02d}"
        s.color = bd.Color(it.color)
        kids.append(s)
    asm = bd.Compound(children=kids, label="asm")
    d = tempfile.mkdtemp(prefix="aqglb_")
    path = os.path.join(d, "case.glb")
    bd.export_gltf(asm, path, binary=True, linear_deflection=0.05, angular_deflection=0.35)
    raw = open(path, "rb").read()
    return base64.b64encode(raw).decode("ascii"), len(raw)


def panel_json(it, tol=0.02):
    """판 → {polys: [{o: 바깥 [[x, y] …], h: [구멍 …]}], m: [x_dir, y_dir, z_dir, origin], t: 두께} (판 좌표 mm, 0.01 반올림)."""
    return shape_json(it.poly, it.plane, it.thick, tol)


def shape_json(poly, pl, thick, tol=0.02):
    geoms = list(poly.geoms) if hasattr(poly, "geoms") else [poly]
    r = lambda cs: [[round(x, 2), round(y, 2)] for x, y in list(cs)[:-1]]
    polys = []
    for p in geoms:
        p = p.simplify(tol)
        polys.append({"o": r(p.exterior.coords), "h": [r(i.coords) for i in p.interiors]})
    v = lambda a: [round(a.X, 6), round(a.Y, 6), round(a.Z, 6)]
    return {"polys": polys, "m": [v(pl.x_dir), v(pl.y_dir), v(pl.z_dir), v(pl.origin)], "t": thick}


JIG_C = {"J1": "#ef6c00", "J2": "#1565c0"}   # 생성기 tape-jig.svg 색


def tape_json(g, mode, start4):
    """테이프 붙이기 단계 (패널 어셈블리 접기 전): 펼침 축 + 지그 4개 + 천 테이프 조각 (판에 붙은 띠 = 그 판과 같이 돎, 틈 건너는 띠 = 펼친 상태에만).
    띠 좌표: 붙는 판의 접힌 자리 (뷰어가 그 판의 축 행렬을 곱함), 틈 띠는 펼친 자리."""
    import shapely.geometry as sg
    import tape_jig
    f = tape_jig.frame(g, mode)
    flat_pl = lambda ox, z0: bd.Plane((ox, 0, z0), x_dir=(1, 0, 0), z_dir=(0, 0, 1))
    jigs = [dict(name=n, color=JIG_C[h], shape=shape_json(p, flat_pl(f["j1"] if h == "J1" else f["j2"], f["z0"]), f["t"]))
            for n, p, h in tape_jig.jig_polys(g)]
    t, zp1, c = g.HINGE_TAPE_T, g.Z_P1, g.CLR_SIDE
    xc1, xc2 = f["xc1"], f["xc2"]
    strips = []
    rect = lambda x0, x1, y0, y1: sg.box(min(x0, x1), y0, max(x0, x1), y1)
    xa, xb = g.IW - c - g.TAPE1_WD, g.IW - c - g.HOLE_W            # 테이프 힌지 1 (case_model 과 같음)
    for k, (y0, y1) in enumerate(g.TAPES1):
        strips += [dict(k=k, att="root", mid=False, shape=shape_json(rect(xa, xb, y0, y1), flat_pl(0, zp1 - t), t)),
                   dict(k=k, att="p2", mid=False, shape=shape_json(rect(xa, xb, y0, y1), flat_pl(0, g.Z_P2B), t)),
                   dict(k=k, att="root", mid=True, shape=shape_json(rect(xb, 2 * xc1 - xb, y0, y1), flat_pl(0, zp1 - t), t))]
    xa, xb = c + g.EDGE_REC, c + g.EDGE_REC + g.TAPE_WD            # 테이프 힌지 2
    for k, (y0, y1) in enumerate(g.TAPES2):
        strips += [dict(k=2 + k, att="p2", mid=False, shape=shape_json(rect(xa, xb, y0, y1), flat_pl(0, g.Z_P2B), t)),
                   dict(k=2 + k, att="p3", mid=False, shape=shape_json(rect(xa, xb, y0, y1), flat_pl(0, g.Z_P3 - t), t)),
                   dict(k=2 + k, att="root", mid=True, shape=shape_json(rect(2 * xc1 - xa, 2 * xc1 - 2 * xc2 + xa, y0, y1), flat_pl(0, zp1 - t), t))]
    cx = (-g.EAR_W + f["x_max"]) / 2
    c0 = [cx, g.IH / 2, zp1 + f["t"] / 2]
    table = -g.TW - g.FOOT_H
    s = [cx, table + f["t"] / 2, -15.0 - (g.IH + g.TW - g.IH / 2)]   # 상자 앞 책상 위 (판 아래 면 = 스탠드 아래 면 높이)
    return dict(xc1=xc1, zc1=f["zc1"], xc2=xc2, zc2=f["zc2"], g1=f["g1"], g2=f["g2"], c=c0, s=s, start4=list(start4),
                jigs=jigs, strips=strips, tapeColor=cm.TAPE_C)


def _strip_js(src):
    """주석 줄·JSDoc 덩어리·들여쓰기만 뺌 (문자열 안은 건드리지 않게 줄 단위로만)."""
    out, doc = [], False
    for ln in src.splitlines():
        s = ln.strip()
        if doc:
            doc = "*/" not in s
            continue
        if s.startswith("/*") and not s.startswith("/*#"):
            doc = "*/" not in s
            continue
        if not s or s.startswith("//"):
            continue
        out.append(s)
    return "\n".join(out)


def vendor():
    """three.js r160 사본 {three, orbit, gltf, bgu} (버전 고정). 캐시에 없으면 jsDelivr에서 받음."""
    import urllib.request
    os.makedirs(VENDOR_DIR, exist_ok=True)
    out = {}
    for k, rel in VENDOR_FILES.items():
        p = os.path.join(VENDOR_DIR, os.path.basename(rel))
        if not os.path.exists(p):
            urllib.request.urlretrieve(f"https://cdn.jsdelivr.net/npm/three@{THREE_VER}/{rel}", p)
        src = open(p, encoding="utf-8").read()
        out[k] = src if rel.endswith(".min.js") else _strip_js(src)
    return out


def write_lengths(g, W, path):
    L = ["# 선 길이 (3D 뷰어 경로 근사)", "",
         f"- 생성기 {g.CAD_SOURCE}, `export_viewer.py`가 만듦. 하네스 [`docs/wiring-harness.md`](../wiring-harness.md) 길이 칸 **확인용** (확정 값 아님)",
         "- 경로 = 판 정면 2D 경로(fold-panel-wiring.svg와 같음)를 판 높이에 올린 꺾은선 + 판 사이 건너기. 휘는 반지름·여유 고리·납땜 꼬리 없음 → 실제 자를 길이는 + 여유",
         "- TFT 점퍼 T01~T14 (사용자 2026-12-12 \"격벽 안쪽으로 정리\"): 하우징 뒤 끝 → 판1+판2 위 컷아웃 → 격벽 왼쪽 선 통로 (다발 4열 × 4층) → 통로 아래 끝에서 갈라져 NodeMCU 패드, T01 VCC·T02 GND도 NodeMCU 5V·GND 핀에 직접 (생성기 55c5886, ~~레인 칸 4~~). 하우징 안 길이·핀 순서(▲ 핀 1 = 왼쪽 가정) 미반영", "",
         "| 번호 | 연결 | 신호 | 길이 (mm, 근사) |", "|---|---|---|---|"]
    for w in W:
        L.append(f"| {w['id']} | {w['name']} | {w['signal']} | {w['len']:.0f} |")
    q = {w["id"]: w["len"] for w in W}
    tot = {}
    for c in sorted(k for k in q if " QT" in k):
        w_ = c.split()[0]
        tails = [v for k, v in q.items() if k.startswith(w_ + " ") and k != c]
        tot[c] = q[c] + (max(tails) if tails else 0.0)
    L += ["", "- QT 케이블 (경로 + 가장 긴 끝): " + ", ".join(f"{c} 약 {v:.0f}" for c, v in tot.items())
          + (" (200 고정, QT③ 종류는 하네스 확인 필요)" if hasattr(g, "QT_EMPTY_BODY") else " (W18·W19 200 고정, W17 암-암 50)"),
          "- 없는 선: W05 (AMS1117 꽂음), W12 (100nF 다리), W16 (GH 동봉)" + ("" if hasattr(g, "QT3_ROUTE") else ", W17 (스택)")]
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("\n".join(L) + "\n")


def write_html(data, b64, a):
    html = open(TEMPLATE, encoding="utf-8").read()
    js = lambda o: json.dumps(o, ensure_ascii=False).replace("</", "<\\/")
    html = html.replace("__VER__", data.get("version", "v2"))   # 생성기 VERSION (v3부터, 없으면 v2)
    html = html.replace("/*__DATA__*/null", js(data)).replace("__GLB_B64__", b64)
    html = html.replace("/*__VENDOR__*/null", "null" if a.cdn else js(vendor()))
    with open(a.out, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(html)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rev", default="HEAD")
    ap.add_argument("--gen")
    ap.add_argument("--master", action="store_true")
    ap.add_argument("--out", default=os.path.join(HERE, "assembly-viewer.html"))
    ap.add_argument("--cdn", action="store_true", help="three.js를 파일에 넣지 않고 jsDelivr에서 (파일 작음, 인터넷 필요)")
    ap.add_argument("--from-cache", action="store_true", help="생성기 안 읽고 지난 실행의 데이터 (.cache/viewer-data.json)로 HTML만 다시 (템플릿 고칠 때)")
    a = ap.parse_args()
    cache = os.path.join(HERE, ".cache", "viewer-data.json")
    if a.from_cache:
        d = json.load(open(cache, encoding="utf-8"))
        write_html(d["data"], d["b64"], a)
        print(f"캐시에서 HTML {os.path.getsize(a.out) / 1e6:.2f} MB")
        return
    g = cm.load_gen(a.rev, a.gen)
    jumper = g.TFT_JUMPER and not getattr(g, "TFT_SOLDER", False)
    mode = "master" if a.master else "real"
    items = cm.build(g, mode=mode, jumper=jumper)
    groups = {}
    for i in items:
        groups.setdefault(i.group, []).append(i)
    steps, _s = ca.assembly_steps(g, groups, jumper)
    old, cm.QS, olds, cm.SIMPLIFY = cm.QS, 4, cm.SIMPLIFY, 0.03
    try:
        vitems = cm.build(g, mode=mode, jumper=jumper)
    finally:
        cm.QS, cm.SIMPLIFY = old, olds
    b64, nbytes = glb_b64(vitems)
    W = wires3d(g)
    has_jig = hasattr(g, "jig_pieces")
    if has_jig:
        import tape_jig
    sides = [tape_jig.fold_side(it, g) if has_jig else None for it in vitems]
    data = {
        "source": g.CAD_SOURCE, "version": getattr(g, "VERSION", "v2"), "mode": "완성 크기 (master)" if mode == "master" else "가공 보정 후 실제 모양",
        "outer": [g.OW, g.OD, g.OH_T], "center": [g.IW / 2, g.IH / 2, g.ID / 2],
        "parts": [dict(id=f"p{k:02d}", name=it.name, group=it.group, kind=it.kind, color=it.color, sub=sides[k],
                       **({"shape": panel_json(it)} if it.poly is not None else {})) for k, it in enumerate(vitems)],
        "steps": [dict(title=t, group=gr, path=p if not isinstance(p, dict) else None, paths=p if isinstance(p, dict) else None,
                       memo=m, hold=ca.HOLDS.get(gr, []) if gr else []) for t, gr, p, m in steps],
        "park": {} if getattr(g, "TFT_SOLDER", False) else dict(zip([f"TFT 점퍼 하우징 T{k + 1:02d}" for k in range(14)], ca.jumper_park(g))),
        "wires": W,
    }
    if has_jig:   # 테이프 붙이기 단계: 패널 어셈블리 단계 바로 앞 (사용자 2026-12-13 "문서와 애니메이션도 업데이트")
        k4 = next(i for i, s in enumerate(data["steps"]) if s["group"] == "bundle")
        tp = tape_json(g, mode, data["steps"][k4]["path"][0])
        data["tape"] = tp
        data["steps"].insert(k4, dict(
            title="4-0 테이프 힌지: 판1·판2·판3을 부품면 위로 펼쳐 지그 4개 끼움 → 천 테이프 4곳 → 지그 빼냄 → 접음", group="bundle", tape=True,
            path=None, paths=None, hold=[],
            memo=(f"패널 어셈블리 접기 전, 상자 앞 책상 위. 펼친 간격 (판 실제 옆면 사이) 힌지1 {tp['g1']:g} · 힌지2 {tp['g2']:g} → "
                  "J1-위·J1-아래 (힌지1), J2-위·J2-아래 (힌지2)를 끼움 (위 지그 = 걸림 탭 아래, 아래 지그 막대 = 판 아래 끝에 닿음) → "
                  "천 테이프 4곳 (부품면 쪽, 틈을 건넘) → 지그 빼냄 → 힌지1 산접기 (판 등이 맞닿음)·힌지2 골접기 → 상자 위로. "
                  "지그 = 생성기 tape-jig.svg 자리, 테이프 힌지 축은 곧은 축 근사, 납땜 선·점퍼 하우징은 이 단계에서 숨김")))
    os.makedirs(os.path.dirname(cache), exist_ok=True)
    with open(cache, "w", encoding="utf-8") as fh:
        json.dump({"data": data, "b64": b64}, fh, ensure_ascii=False)
    write_html(data, b64, a)
    write_lengths(g, W, os.path.join(HERE, "wire-lengths.md"))
    print(f"생성기 {g.CAD_SOURCE}, 부품 {len(vitems)}, 단계 {len(steps)}, 선 {len(W)}, GLB {nbytes / 1e6:.2f} MB → HTML {os.path.getsize(a.out) / 1e6:.2f} MB")


if __name__ == "__main__":
    main()
