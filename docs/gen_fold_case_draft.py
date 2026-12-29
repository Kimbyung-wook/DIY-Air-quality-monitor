# -*- coding: utf-8 -*-
"""Z접기 판 전개 평면도 + 케이스 끼움 초안 (DEC-HW-13, DES-HW-01).

실행: python docs/gen_fold_case_draft.py
  → docs/draft/v2/fold-panel-top.svg     (1) Z접기 판을 펼친 평면도, 부품면(위)에서 봄
  → docs/draft/v2/case-fold-assembly.svg (2) 케이스 + 접은 판의 끼움 (평면·정면·측면 단면, 걸림 탭 상세, 바닥·뚜껑, 옆벽·앞벽,
                                    TFT 지지판, 판 목록, 깊이 쌓기 표, 겹침 검사)
  → docs/draft/v2/case-sheet-layout.svg (3) 포맥스 200 × 300 한 장 배치 (자를 선, 도그본) + docs/draft/v2/case-sheet-layout.dxf (같은 배치, 업체 도면)
    + case-sheet-layout-preview.png (DXF를 다시 읽은 레이어 색 미리보기, ezdxf·matplotlib·pillow 있을 때) + .dwg (ODA File Converter 있을 때)
  표준 출력: 판 1 부품별 필요 깊이, 깊이 쌓기 표, 겹침 검사 (겹치면 "경고")

좌표 (mm): X = 앞에서 봤을 때 왼쪽→오른쪽 (케이스 안쪽 0~IW), Y = 안쪽 바닥 0 → 뚜껑 아래면 IH,
Z = 앞벽 안쪽 0 → 뒤. 부품 자리는 모두 이 정면 좌표(X, Y)로 적고, 펼친 판 좌표로 바꿔 그림:
판 u = 펼친 판 왼쪽→오른쪽 (몸통 0~BW), v = 판 위 탭 끝 0 → 아래.
  판1·판3 (부품면이 앞): u = X − 클리어런스,  판2 (부품면이 뒤, 산접기로 뒤집힘): u = BW − (X − 클리어런스)

초안 이력 (사용자 결정):
- 초안 2·3: 포크 = 옆벽 위 끝 노치, 걸림 탭 길이 10, 걸림 탭 끝 = 옆벽 바깥면. 판 ↔ 옆벽 클리어런스 0.25 (→ 2026-12-04 0.1). 탭 끝 0.2 들어감.
  바닥·뚜껑 슬롯(탭)은 판 폭의 절반 이하. 뒷벽 없음: 판 3이 뒷면, 옆벽·바닥·뚜껑은 판 3 뒤로 3 더 길게.
  판 사이 선 홈은 판 가장자리에서 살짝 안쪽, 세로로 길고 얇게. 포맥스 3T (2026-12-09, ~~2T~~)
- 초안 4: MCU를 NodeMCU-32S(≈26 × 52 추정)로, 판1 왼쪽 아래 세로, USB-C가 바닥 구멍 + 양 다리
- 초안 5 (2026-12-04): 부품 치수를 docs/parts 공식·실측 값으로. NodeMCU-32S(PCB 48.5 × 26, USB-C 포함 50)를
  **가로로 눕힘**, 안쪽 폭 = 보드 길이 + 1 = 51. USB-C는 왼쪽 옆벽 구멍 (USB-C 플러그 몸통 12.4 × 6.5 가정 + 여유),
  바닥 다리·바닥 USB 구멍 없앰 (바닥 평평), 아래 탭도 가운데. BOOT/EN 구멍 없음 (판을 빼서 누름).
  SEN68은 면 A(팬·Ø6·□7)를 판3 개구부에 양면 테이프로 바로 붙임 (2026-12-04, 예전 면 B 판2 + 개스킷). SEN6x 브레이크아웃 자리 추가.
  감압식(저항막) 터치라 TFT 뒤에 지지판(포맥스 3T, ~~2T~~)을 대고 TFT 볼트 4개로 함께 조임.
  판1·판2 / 판2·판3 / 판1·TFT 사이 겹침과 깊이는 코드로 검사.
- 초안 5 보충 2 (2026-12-04): ZE07 핀을 판2에 눌러 박고 판1 컷아웃에서 핀 끝 납땜, 470µF Ø8.2 실측,
  TFT 두께 액정 3.5 + PCB·SD 5 실측 → 지지판은 PCB 뒤에 닿고 SD만 컷아웃, 지지판 위 테두리 남기고 핀헤더는 개구부.
- 초안 5 보충 3 (2026-12-04): PCB 뒷면에 소자가 있어 지지판은 SD 슬롯 윗면(Z 8.5)을 평평하게 누름 (컷아웃 없음),
  TFT 볼트에 스페이서(= SD 슬롯 높이) → 황동 인서트로 대신. 케이스 스탠드: 앞벽·옆벽을 바닥 아래로 연장, 가운데 사다리꼴 컷아웃 (사용자 선택).
- 제작성 검토 반영 (2026-12-05, 사용자 결정): 공구 지름 TOOL_D 하나에서 판 간격·도그본·최소 절단 폭 (업체 답 오면 이 값만),
  자를 선에 도그본, 고정 = 앞벽·옆벽·바닥 접착 / 뚜껑·Z패널 어셈블리·TFT 지지판 끼움, TFT 지지판 뒤 보강판 3T (~~2T~~) + M3 × 8 인서트(에폭시),
  지지판 핀헤더 개구부 장원형, 앞벽 ↔ 터치 클리어런스, 앞 칸 통기구, 테이프 힌지 1 폭, 살 검사, 슬롯 폭 = 실두께 TW_REAL,
  DXF 내보내기 → docs/draft/case-sheet-layout.dxf (R12, mm, 한글 글자는 ANSI_949). 바깥 깊이 59.5 → 60.6
- 가공 보정 규칙 (2026-12-12, 사용자 승인, 끼움 시험 조각 실측): 실제 공구 약 Ø3.0 (업체 경로는 명목 2.7) →
  판 한 장 홈·노치 자를 선 2.7 (공구 한 번 → 실제 3.0, 클리어런스 0), 두 장 5.6 (→ 6.0), 판 끝이 앉는 닫힌 홈 끝·걸림 탭 노치 바닥은 0.75 더 깎음
  (도그본 대신, 모서리 살짝 눌림), 받는 노치 길이·탭 구멍 길이·TFT 개구부 = 원하는 실제 − 0.4. USB-C·통기구·바깥선은 그대로.
  v2 (2026-12-12): 출력 docs/draft/v2/ (v1 = 커밋 4a98b63, docs/draft/v1/), 인서트 구멍 Ø4.2 (열 압입), 보강판 8장, SCD41 받침 조각 배치

부품 치수의 기준은 docs/parts/<부품>/README.md (각 폴더 gen_*.py 상수). 여기서는 import하지 않고 옮겨 적음.
원칙 (docs/measurements/2026-12-04-part-dimensions.md): 공식 값 우선, 케이스 자리·개구부·구멍은 공식 값 + 여유 0.2
(한쪽 0.1), 가정 값 부품은 한쪽 0.2. 일반 공차 ±0.2.
각주 (부품 도면과 같음): 값 오른쪽 번호 = 출처. 표기 없음 = 실측 또는 자료·설계값, 1) 그림 추정, 2) 사진 추정,
3) 가정 (확인 필요), 4) 해석 (사용자 설명을 치수로), 5) 계산.
"""
import json
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.join(HERE, "draft")   # 도면 출력 (2026-12-08 사용자: 출력 파일은 docs/draft/), 생성기는 docs/에
# 판 구분 (2026-12-12 사용자): 본 케이스(시제작품) 도면은 docs/draft/v2/ (가공 보정 반영). v1 = 보정 전·시험 조각 실측 전 출력,
# docs/draft/v1/에 그대로 보존 (다시 만들지 않음, 재현은 커밋 V1_COMMIT). 시험 조각 도면은 docs/draft/ 그대로
VERSION = "v3"                           # 2026-12-14 사용자 "만약 문제가 있다면 다음 도면의 버전은 v3": v2 = 주문본 (d9d49f7, docs/draft/v2/ 동결)
V1_COMMIT = "4a98b63"
CASE_DIR = os.path.join(OUT_DIR, VERSION)
VERSION_NOTE = f"{VERSION} (v2 주문본 d9d49f7과 자를 선이 다른 곳: 판3 ZE07 개구부, 뚜껑 터치펜 구멍) · v1 = 커밋 {V1_COMMIT} (보정 전)"   # 부품 배치·배선 차이는 draft/README.md
DWG_VERSION = "R2018"                    # DXF → DWG 변환 판 (ODA File Converter가 있을 때만)


def out_path(name):
    os.makedirs(OUT_DIR, exist_ok=True)
    return os.path.join(OUT_DIR, name)


def case_path(name):
    """본 케이스 도면 출력 (docs/draft/<VERSION>/, v2는 주문본이라 동결)."""
    os.makedirs(CASE_DIR, exist_ok=True)
    return os.path.join(CASE_DIR, name)


def dxf_to_dwg(dxf_path):
    """DXF → 같은 이름 .dwg (docs/draft/). ezdxf.addons.odafc + ODA File Converter가 있을 때만 (설치 안 함).
    (만들었나, 알림 글). 없으면 건너뜀 — 도면 기하 경고가 아니라 알림으로만 보고."""
    try:
        from ezdxf.addons import odafc
    except ImportError:
        return False, "DWG 건너뜀: ezdxf 없음 (pip install ezdxf + ODA File Converter 필요)"
    if not odafc.is_installed():
        return False, "DWG 건너뜀: ODA File Converter 없음 (설치 후 다시 실행하면 .dwg도 만듦)"
    dwg = os.path.splitext(dxf_path)[0] + ".dwg"
    try:
        odafc.convert(dxf_path, dwg, version=DWG_VERSION, replace=True)
    except Exception as e:   # 변환기 오류는 알림으로 (DXF는 그대로 씀)
        return False, f"DWG 변환 실패: {e}"
    return True, f"DWG {os.path.basename(dwg)} ({DWG_VERSION}, ODA File Converter)"


PREVIEW_PX = 2400                          # 미리보기 PNG 긴 변 (px)
PREVIEW_COLORS = {"CUT": 7, "LABEL": 1, "SHEET": 1}   # ACI: 7 = 검정 (흰 배경), 1 = 빨강
PREVIEW_FONT = r"C:\Windows\Fonts\malgun.ttf"


def dxf_preview(dxf_path):
    """DXF 파일 자체를 읽어 레이어별 색 미리보기 PNG (같은 이름 + -preview.png, docs/draft/).
    CUT = 검정 (자르는 선), LABEL·SHEET = 빨강 (안 자름), 흰 배경, 긴 변 PREVIEW_PX, 위에 범례 두 줄 (2026-12-08 사용자 승인 방식).
    ezdxf·matplotlib·pillow가 없으면 건너뜀 — 알림으로만 보고 (설치 안 함). (만들었나, 알림 글)"""
    try:
        import ezdxf
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        from PIL import Image, ImageDraw, ImageFont
        from ezdxf.addons.drawing import Frontend, RenderContext
        from ezdxf.addons.drawing.config import BackgroundPolicy, Configuration
        from ezdxf.addons.drawing.matplotlib import MatplotlibBackend
    except ImportError as e:
        try:
            from PIL import Image, ImageDraw, ImageFont
        except ImportError:
            return False, f"미리보기 PNG 건너뜀: {e.name}·pillow 없음"
        out = os.path.splitext(dxf_path)[0] + "-preview.png"
        _dxf_preview_pil(dxf_path, out)   # 2026-12-12: ezdxf·matplotlib 없으면 pillow로 직접 그림 (선·호·원·글)
        return _preview_legend(out, Image, ImageDraw, ImageFont, f" (pillow 그림, {e.name} 없음)")
    out = os.path.splitext(dxf_path)[0] + "-preview.png"
    doc = ezdxf.readfile(dxf_path)
    for e in doc.modelspace():
        e.dxf.color = PREVIEW_COLORS.get(e.dxf.layer.upper(), 3)   # 모르는 레이어 = 초록 (눈에 띄게)
        if e.dxftype() == "TEXT":   # %%c·Ø 모두 ezdxf 그림에서 다음 글자와 겹침 → 미리보기에서만 "지름 2.7" (DXF 파일은 %%c 그대로)
            t = e.dxf.text.replace("%%C", "%%c").replace("지름 %%c", "지름 ")
            e.dxf.text = t.replace("%%c", "지름 ")
    fig = plt.figure(dpi=200)
    ax = fig.add_axes([0, 0, 1, 1])
    Frontend(RenderContext(doc), MatplotlibBackend(ax),
             config=Configuration(background_policy=BackgroundPolicy.WHITE)).draw_layout(doc.modelspace(), finalize=True)
    fig.savefig(out, facecolor="white", dpi=PREVIEW_PX / max(fig.get_size_inches()))
    plt.close(fig)
    return _preview_legend(out, Image, ImageDraw, ImageFont, "")


def _dxf_preview_pil(dxf_path, out):
    """ezdxf 없이 DXF (R12, 이 생성기가 쓴 것)를 직접 읽어 pillow로 그림: POLYLINE (bulge 호 포함)·CIRCLE·TEXT, 레이어 색 PREVIEW_COLORS."""
    from PIL import Image, ImageDraw, ImageFont
    with open(dxf_path, encoding=DXF_ENC) as fh:
        raw = fh.read().splitlines()
    pairs = [(int(raw[i]), raw[i + 1]) for i in range(0, len(raw) - 1, 2)]
    ents, cur, sec = [], None, None
    for code, val in pairs:
        if code == 0 and val == "SECTION":
            sec = "?"
            continue
        if code == 2 and sec == "?":
            sec = val
            continue
        if sec != "ENTITIES":
            continue
        if code == 0:
            if val in ("POLYLINE", "CIRCLE", "TEXT"):
                cur = {"type": val, "v": [], "layer": "0"}
                ents.append(cur)
            elif val == "VERTEX" and cur is not None:
                cur["v"].append([0.0, 0.0, 0.0])
            elif val == "SEQEND" or val == "ENDSEC":
                cur = None
            continue
        if cur is None:
            continue
        if code == 8 and not cur["v"]:
            cur["layer"] = val
        elif cur["type"] == "POLYLINE" and cur["v"] and code in (10, 20, 42):
            cur["v"][-1][{10: 0, 20: 1, 42: 2}[code]] = float(val)
        elif cur["type"] != "POLYLINE" and code in (10, 20, 40, 11, 21, 72):
            cur[code] = float(val)
        elif code == 1:
            cur["s"] = val
    def pts_of(e):   # bulge 호를 잘게 나눔
        v, q = e["v"], []
        for i, (x, y, b) in enumerate(v):
            q.append((x, y))
            if abs(b) > 1e-12:
                nx, ny = v[(i + 1) % len(v)][:2]
                th = 4 * math.atan(b)
                c = math.hypot(nx - x, ny - y)
                r = c / (2 * math.sin(abs(th) / 2))
                mx, my = (x + nx) / 2, (y + ny) / 2
                d = r * math.cos(th / 2)
                ux, uy = (-(ny - y) / c, (nx - x) / c)
                sgn = 1 if b > 0 else -1
                cx, cy = mx + sgn * ux * d * (1 if abs(th) < math.pi else -1), my + sgn * uy * d * (1 if abs(th) < math.pi else -1)
                a0 = math.atan2(y - cy, x - cx)
                for k in range(1, 12):
                    a = a0 + th * k / 12
                    q.append((cx + r * math.cos(a), cy + r * math.sin(a)))
        return q
    geo = [(e, pts_of(e)) for e in ents if e["type"] == "POLYLINE"]
    xs = [x for _e, q in geo for x, _y in q] + [e[10] for e in ents if e["type"] != "POLYLINE"]
    ys = [y for _e, q in geo for _x, y in q] + [e[20] for e in ents if e["type"] != "POLYLINE"]
    xs += [e[10] + len(e.get("s", "")) * e[40] * 0.95 for e in ents if e["type"] == "TEXT" and e.get(72) != 1]   # 글 오른쪽 끝 (어림)
    x0, x1, y0, y1 = min(xs) - 5, max(xs) + 5, min(ys) - 5, max(ys) + 5
    sc = PREVIEW_PX / max(x1 - x0, y1 - y0)
    W, H = int((x1 - x0) * sc), int((y1 - y0) * sc)
    im = Image.new("RGB", (W, H), "white")
    d = ImageDraw.Draw(im)
    col = lambda e: {7: "black", 1: "red", 5: "blue"}.get(PREVIEW_COLORS.get(e["layer"].upper(), 3), "green")
    P = lambda x, y: ((x - x0) * sc, (y1 - y) * sc)
    for e, q in geo:
        d.line([P(*p) for p in q] + [P(*q[0])], fill=col(e), width=max(1, int(sc * 0.25)))
    for e in ents:
        if e["type"] == "CIRCLE":
            cx, cy = P(e[10], e[20])
            r = e[40] * sc
            d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=col(e), width=max(1, int(sc * 0.25)))
        elif e["type"] == "TEXT":
            try:
                font = ImageFont.truetype(PREVIEW_FONT, max(6, int(e[40] * sc * 1.25)))
            except OSError:
                font = ImageFont.load_default()
            t = e.get("s", "").replace("%%C", "%%c").replace("%%c", "Ø")
            if e.get(72) == 1:
                d.text(P(e.get(11, e[10]), e.get(21, e[20]) + e[40] / 2), t, fill=col(e), font=font, anchor="mm")
            else:
                d.text(P(e[10], e[20]), t, fill=col(e), font=font, anchor="ls")
    im.save(out)


def _preview_legend(out, Image, ImageDraw, ImageFont, note):
    im = Image.open(out).convert("RGB")
    w, h = im.size
    fs = max(14, w // 45)
    band = int(fs * 3.6)
    try:
        font = ImageFont.truetype(PREVIEW_FONT, fs)
    except OSError:
        font = ImageFont.load_default()
    new = Image.new("RGB", (w, h + band), "white")
    new.paste(im, (0, band))
    d = ImageDraw.Draw(new)
    for y, col, txt in ((int(fs * 0.9), "black", "CUT: 자르는 선"),
                        (int(fs * 2.3), "red", "LABEL · SHEET: 안 자름 (글씨 · 원판 테두리)")):
        d.line((fs, y, fs * 3, y), fill=col, width=max(2, fs // 6))
        d.text((fs * 3.5, y - fs * 0.65), txt, fill=col, font=font)
    new.save(out)
    return True, f"미리보기 {os.path.basename(out)} ({new.size[0]} × {new.size[1]} px, CUT 검정 · LABEL·SHEET 빨강){note}"


# ================================================================ 제작성 (2026-12-05 제작성 검토 반영, 사용자 결정)
# 엔드밀 지름: 업체 확인 Ø2.7 (2026-12-09, ~~2.0 가정~~). 이 값 하나에서 판 간격·도그본·최소 절단 폭을 모두 계산
TOOL_D = 2.7
TOOL_NOTE = f"엔드밀 지름 Ø{TOOL_D:g} (업체 확인 2026-12-09)"   # 도면 안내 글 (~~2 가정~~)
DOGBONE_R = TOOL_D / 2   # 끼움 안쪽 모서리 도그본 반지름 (공구 반지름, 원이 모서리 점을 지남)
MIN_RIB = 1.5            # 자를 선 사이 살 최소 (모든 판, 도그본 포함 실제 모양) 3). 인서트 ↔ 창 1.5는 사용자 값
MIN_EDGE = 3.0           # 케이스 판(앞벽·옆벽·바닥·뚜껑) 가장자리·구멍 둘레 살 최소 3)
VENT_RIB = TOOL_D + 1.0  # 통기구 사이 살 최소 (공구 지름 + 1)
# 포맥스 실두께 (2026-12-05): 닫힌 슬롯·노치·구멍 폭(두께 방향)만 이 값으로. 판 두 장(판1+판2) 슬롯이 2 × 두께 + 0.2라
# 실두께 2.1이면 틈 0 → 실측 후 이 값만 바꿈 3). (판 두 장 슬롯을 갈비로 나누는 안은 판1·판2가 등을 맞대 틈 0이라 버림)
# 2026-12-09 사용자: 포맥스 3T로 (Ø2.7 공구가 2T 판 하나 슬롯 폭 2.2에 못 들어감, DEC-HW-20). ~~2.0~~
TW_REAL = 3.0

# ---------------------------------------------------------------- 가공 보정 규칙 (2026-12-12 사용자 승인, 끼움 시험 조각 실측 → DEC-HW-21)
# 실측 (docs/measurements/fit-coupon-measured.csv): 실제 공구 약 Ø3.0 (업체 경로는 명목 TOOL_D 2.7) → 공구가 한 번 지나간 통기구 2.7 → 3.00,
# 길이 +0.30. 폭이 공구보다 큰 구멍·슬롯은 +0.40으로 일정, 바깥선은 −0.08 ~ −0.43 (평균 약 −0.2), 원판 두께 3.00.
# 3T 판은 실측 3.00 홈에 "딱 맞는 마찰" (사용자: 벽 틈 0). 통기구 둥근 끝에 판을 넣으면 0.75 남음 →
# 사용자 "모서리가 살짝 눌리도록 해서 끼워지면 좋을 것 같긴 해"
TOOL_REAL = 3.0                      # 실제 공구 지름 (가장 좁은 절단·살 검사). 업체에 주는 값·DXF 공구 표시는 명목 TOOL_D
PASS_GROW = TOOL_REAL - TOOL_D       # 공구가 한 번 지나간 홈 (도면 폭 = TOOL_D): 폭 → TOOL_REAL, 길이 +0.3
POCKET_GROW = 0.30                   # 폭 > TOOL_D 구멍·홈: 실제 = 도면 + 0.30, 폭·길이·열린 노치 모두 (규칙 2·4)
# 2026-12-13 사용자 "기존의 폭 방향은 내가 꽉 눌렀을 때 0.4 인데, 6.6mm 를 헐겁게 측정하니, 6.9mm 가 나왔어 … 0.3mm 으로 통일"
# (시험 조각 A 슬롯 길이 20.2 → 20.50도 +0.30). ~~0.40 (꽉 눌러 잰 값)~~ → PASS_GROW와 같은 값
OUT_SHRINK = PASS_GROW / 2           # 바깥선 한쪽 줄어듦 (모델 0.15, 실측 평균 약 0.1) → 살 검사에만 (바깥선은 보정 안 함, 규칙 6)
SEAT_OVER = 0.75                     # 판 끝이 앉는 닫힌 홈 끝·노치 바닥을 더 깎는 길이 (규칙 3, 도그본 대신)
FIT_LEN = POCKET_GROW / 2            # 길이가 중요한 받는 노치·창: 원하는 실제 크기보다 한쪽 0.15 작게 그림 (규칙 4, ~~0.2~~)
# 열린 노치 (2026-12-12 사용자, 시험 조각 B 노치 6.10 → 6.52, 3.10 → 3.50 = 꽉 눌러 잰 +0.4) → 2026-12-13 +0.3으로 통일
LONG_SCALE_NOTE = "긴 변 138이 A·B 모두 −0.42 ~ −0.43 → 가로 축 배율 약 −0.3% 가능성 (메모만, 보정 안 함)"


def cut_grow(w):
    """도면 폭 w인 홈·구멍이 실제로 커지는 양 (폭·길이 모두): 공구 한 번(w ≤ TOOL_D) = PASS_GROW, 그보다 넓으면 POCKET_GROW."""
    return PASS_GROW if w <= TOOL_D + 1e-9 else POCKET_GROW


def cut_w(target):
    """판 두께 방향 홈 폭: 원하는 실제 폭(클리어런스 0) → 도면 폭. 판 한 장(≤ TOOL_REAL) = TOOL_D (공구 한 번), 두 장 = target − POCKET_GROW (규칙 1·2)."""
    return TOOL_D if target <= TOOL_REAL + 1e-9 else target - POCKET_GROW


def cut_span(a, b):
    """판이 두께 방향 a~b를 차지 → 홈 자를 선 구간 (가운데 맞춤, 폭 cut_w)."""
    m, w = (a + b) / 2, cut_w(b - a)
    return m - w / 2, m + w / 2


# 규칙 3 나눔 (2026-12-13 사용자 "탭 폭이 3mm 가 넘으면 도그본을 적용하는건 어때? 6mm 두께에서 0.75 mm 만큼 옆으로 더 파면 그만큼 비어보일 것 같아서"):
# 홈 폭이 공구보다 넓은 곳 (판1+판2 두 장 6.0 자리 = 바닥 슬롯·옆벽 걸림 탭 노치) = SEAT_OVER 대신 안쪽 모서리 도그본 (대각선, R = DOGBONE_R),
# 길이는 규칙 4 (실제 = 판 끝, 자를 선 한쪽 −FIT_LEN, 노치 깊이는 보정 0). 한 장 홈 (공구 한 번) = SEAT_OVER 그대로 (도그본 원이 겹쳐 끝 벽을 더 팜)
# 격벽 탭 ↔ 판1 슬롯 끝 약 0.18 눌림은 그대로 (2026-12-13 사용자 "눌려도 좋아. A 안으로", 모따기 안 함)
def seat_db(w):
    """홈 도면 폭 w가 공구보다 넓음 → 판 끝 자리 = 도그본 (SEAT_OVER 안 씀)."""
    return w > TOOL_D + 1e-9


def seat_ext(w):
    """판 끝 너머 실제로 더 깎인 길이 (그림용): 공구 한 번 홈 = SEAT_OVER, 넓은 홈 = 0 (도그본)."""
    return 0.0 if seat_db(w) else SEAT_OVER


def seat_span(a, b, w):
    """판 끝(길이 방향)이 a~b, 홈 도면 폭 w → 닫힌 홈 양 끝 자를 선. 공구 한 번 홈 = 실제 끝이 판 끝보다 SEAT_OVER 더 나가게 (규칙 3),
    넓은 홈 = 실제 끝 = 판 끝 (자를 선 한쪽 −FIT_LEN, 모서리는 도그본)."""
    if seat_db(w):
        return a + FIT_LEN, b - FIT_LEN
    d = SEAT_OVER - cut_grow(w) / 2
    return a - d, b + d

# ================================================================ 케이스 구조 (초안 2~4에서 이어짐)
TP = 3.0            # Z접기 판 포맥스 두께 (명목, 2026-12-09 3T, ~~2~~)
TW = 3.0            # 케이스 판(앞벽·옆벽·바닥·뚜껑) 포맥스 두께 (명목, 2026-12-09 3T, ~~2~~)
# 판 몸통 ↔ 옆벽 틈 0 (2026-12-12 사용자: "가공공차를 고려해서 넣어뒀던 것이니 제외". 시험 조각: 3T 판이 3.0 홈에 딱 맞는 마찰 → 가공 보정이
# 실제 = 도면을 맞춤, DEC-HW-21과 같은 이유). ~~0.1 (2026-12-04 사용자, 0.25 → 0.1)~~
CLR_SIDE = 0.0      # 판 몸통 ↔ 옆벽 틈
EAR_W = CLR_SIDE + TW           # 귀 돌출 = 틈 + 벽 두께 → 귀 끝 = 옆벽 바깥면
EAR_H = 10.0        # 귀 길이 (= 귀가 앉는 옆벽 위 노치 깊이)
# 귀 노치 자를 선 깊이 (2026-12-12 규칙 3): 노치 바닥 깊이 방향은 보정 0 (시험 조각 B 노치 깊이 도면 10 → 실측 10.02, 사용자
# "눌린 걸 고려하면 10 정확"). 판 한 장 노치는 공구 한 번(2.7)이라 바닥이 반원 → 반원 꼭대기 = 귀가 앉을 높이 + SEAT_OVER
EAR_CUT = EAR_H + SEAT_OVER
# 판1+판2 걸림 탭만 아래로 늘림 (2026-12-12 사용자 "핀헤더 때문에 약해진 귀 부분을 좀 더 아래로 내려서 양 옆 판이 잡아줄 수 있도록", 그림 11 ②·13):
# 위 컷아웃 옆 띠를 옆벽 노치가 잡음. 상한 = 걸림 탭이 노치에 들어가는 순간 (탭 길이만큼 위) 레인 위 끝이 TFT 핀 아래를 지나야 → 13.7 (bundle_pin_check)
EAR_H_P12 = 13.5    # ~~10~~
EAR_CUT_P12 = EAR_H_P12   # 두 장 노치 (폭 5.7 > 공구): 바닥 두 모서리 도그본, 깊이 보정 0 (2026-12-13 규칙 3 나눔, ~~+ SEAT_OVER~~)
EAR_OF = {"TFT 지지판": EAR_H, "판1+판2": EAR_H_P12, "판3": EAR_H}   # 옆벽 노치 (SLOTS 이름) → 걸림 탭 길이
TONGUE_RECESS = 0.0  # 혀 끝 = 케이스 바깥면 (2026-12-12 사용자 "혀 끝은 0으로 맞추자", 뚜껑 위·바닥 아래 모두). ~~0.2 (바깥면보다 들어가게)~~
TONGUE = TW - TONGUE_RECESS     # 혀 길이 3.0 (~~2.8~~)
TONGUE_L = 20.0     # 혀 폭 (판 폭의 절반 이하)
# ~~SLOT_CLR 0.1 (슬롯·노치 한쪽 틈)·SLOT_END 0.1 (슬롯 길이 방향 한쪽 틈)·FJ_CLR~~ → 2026-12-12 보정 규칙 (위 cut_span·seat_span·FIT_LEN)
# 옆벽·바닥·뚜껑이 판 3 뒷면보다 뒤로 더 나온 길이. ~~3.0~~ → 2026-12-05 제작성 3.4 (노치 틈 0.1 + 도그본 0.29 + 살 3) →
# 2026-12-09 Ø2.7 도그본 0.40으로 3.5. 2026-12-12 보정 규칙 뒤에도 바깥 크기를 지키려 3.5 그대로:
# 판3 노치 뒤 살 자를 선 3.65, 실제 약 3.35 ≥ MIN_EDGE (fab_check)
EXT = 3.5
RELIEF = 4.0        # ~~2.0~~ → 4 (2026-12-12 사용자 "판1 오른쪽 점퍼용 컷아웃 폭을 4mm 으로 변경하자", 아래 테이프 자리도 같이 4 = 접는 축 곧게). 경첩 1 쪽 가장자리 따냄 깊이 (2026-12-04 사용자: 경첩 파냄 + 선 홈을 하나로, 귀 바로 아래 폭 2 × 길이 약 20)
HINGE_TAPE_T = 0.3  # 경첩 = tesa 천 테이프 (2026-12-04 사용자), 두께 3)
# 경첩·선 따냄 (2026-12-04 사용자 "경첩 홈은 위로 올려서 귀에 붙여주고, 선 홈이랑 기능을 합쳐서 2mm 정도 폭, 20mm 정도 아래로"):
# 판1·판2 경첩 1 쪽 가장자리, 귀 아래 끝(Y IH − EAR_H)에서 아래로 열린 따냄. 경첩 1 테이프가 그 안에서 감기고,
# 선(ZE07 3가닥 등)은 테이프 바깥 ↔ 옆벽 틈(2 + 0.1 − 0.3 = 1.8)으로 판 옆면을 따라 지나감. 판2 SEN68 위 끝 56.2 때문에 길이 19.5
HOLE_W, HOLE_EDGE = RELIEF, 0.0   # 컷아웃 깊이 (가장자리로 열림). 길이 HOLE_L은 아래 HOLE_Y에서 (~~19.5~~)

# ================================================================ 부품 치수 (docs/parts에서 옮김)
PCB_T = 1.6         # 일반 PCB 두께 3)
FIT = 0.1           # 공식·실측 값 부품의 자리·창·구멍 한쪽 여유 (합 0.2)
WIN_EXTRA = 1.0     # 판3 SEN68 창 = 데이터시트 구멍 + 1 (지름·변 전체, 한쪽 0.5), 중심 그대로 (2026-12-05 사용자 "1mm 정도 크게"). SHT45 □7·SCD41 □10은 그대로
FIT_A = 0.2         # 가정 값 부품의 한쪽 여유
TAPE_T = 1.0        # 양면 폼 테이프 두께 약 1.0 (2026-12-04 사용자): 테이프 모듈은 판에서 1.0 떨어짐
GASKET = 0.0        # (안 씀) SEN68은 판3에 테이프로 바로 붙음 (2026-12-04)
WIRE_CLR = 1.0      # 부품 끝 ↔ 마주 보는 면 최소 틈 (선·납땜 돌기)
WIRE_D = 1.1        # 선 한 가닥 바깥지름 (28AWG 실리콘 선) 3). 2026-12-05 사용자: 전선 28AWG로 통일 (옛 AWG26 1.3)
# nodemcu32s: PCB 48.5 × 26, USB-C 포함 50 (1.5 돌출), 두께 5 (핀헤더 없음), USB-C 짧은 변 가운데 (실측)
MCU_PCB_L, MCU_L, MCU_W, MCU_T = 48.5, 50.0, 26.0, 5.0
USB_W, USB_H, USB_D = 9.0, 3.2, 7.3          # USB-C 리셉터클 3)
MCU_MOD_W, MCU_ANT = 18.0, 6.5               # ESP-32S 모듈 폭, 안테나 구역 3)
# USB-C 플러그 몸통 (앵글 케이블 미구매 → 일반 USB-C 플러그) 3)
PLUG_W, PLUG_T = 12.4, 6.5
# 2026-12-05 제작성: 플러그 몸통이 옆벽 구멍을 지나 리셉터클 입구까지 들어가는지 검사 → 몸통 길이·금속 혀 길이 3)
PLUG_L = 20.0        # 몸통(성형부) 길이 3)
PLUG_SHELL_L = 6.65  # 몸통 앞 금속 혀 (USB-C 규격 결합 길이 근처) 3)
PLUG_GRIP = 6.0      # 벽 밖에 남아야 할 손잡이 길이 3)
# tft24: 77 × 43, 두께 8.5 = 액정+터치 3.5 + PCB·SD 슬롯 5 (실측 2026-12-04, PCB 1.6 3) → SD 슬롯 3.4 5)), 헤더 2.5 3),
#        핀 포함 13.5, 액정 60.5 (핀 쪽 변에서 10),
#        구멍 Ø3.1 × 4 (긴 변 2.75, 핀 쪽 6.75, 반대 2.75), 핀 줄 x 2.2 2), SD 슬롯 x 33.2~61.2 y 0.5~18.1 2)
TFT_L, TFT_W, TFT_T = 77.0, 43.0, 8.6     # 2026-12-12 사용자 실측: 전체 = 유리 4.0 + PCB 1.6 + SD 3.0 (사용자 "SD 카드 슬롯의 두께는 2.95 mm 인데 3.00mm 으로", ~~SD 2.8 → 8.4~~, ~~8.5~~). 폭 43 그대로 (PCB 실측 42.55, 유리 42.65)
TFT_LCD_T, TFT_HDR_H = 4.0, 2.5            # 화면 유리(액정+터치) PCB 앞면 ↔ 유리 앞면 실측 4.0 (2026-12-12, ~~3.5~~), 핀헤더 플라스틱 3)
TFT_LCD_X0, TFT_LCD_L = 10.0, 60.5
TFT_HOLE_D, TFT_HOLE_LONG, TFT_HOLE_PIN, TFT_HOLE_FAR = 3.1, 2.75, 6.75, 2.75
TFT_PIN_X = 2.2
TFT_SD = (33.2, 0.5, 61.2, 18.1)
TFT_SD_H = TFT_T - TFT_LCD_T - PCB_T        # SD 슬롯 높이 3.4 5) (PCB+SD 5 실측 − PCB 1.6 3))
TFT_SDPIN_X, TFT_SDPIN_Y0, TFT_SDPIN_N = 74.8, 17.7, 4
TFT_ACTIVE = (48.96, 36.72)                  # 보이는 영역 (액정 가운데) 2)
# 점퍼 안 B (2026-12-12 사용자 "점퍼 안 B 처럼 판1/2를 좀 파내어서 꽂을 수 있는 공간을 주는게 좋겠어. 폴드 판 조립 후에 점퍼를 꽂는 순서로 할게"):
# TFT 핀헤더는 자르지 않고 1핀 듀폰 점퍼를 꽂음, 점퍼 다른 끝은 NodeMCU (핀 뽑고) 납땜. ~~핀 2만 남기고 선 납땜 (DEC-HW-11)~~
TFT_JUMPER = True        # 판 모양 (컷아웃·홈·격벽·옆벽 탭)은 점퍼를 기준으로 자른 그대로 둠 (절단 DXF 동일)
# 2026-12-26 사용자 "손으로 만들 때 TFT LCD 의 경우엔 결국에 핀헤더 다 뽑고 연선으로 다 땜해서 연결했거든. 점퍼핀이 그렇게 부드럽지 않아서 곡률이 만든 선의 장력 때문에
# 땜이 떨어져나가더라구" → 연결은 핀헤더를 뽑고 연선 직접 납땜 (~~듀폰 점퍼, DEC-HW-23~~). 자를 선은 안 바뀜, 연결·조립 순서·검사만
TFT_SOLDER = True
JUMPER_Z = 20.0          # PCB 뒷면 → 점퍼 하우징·선 곧은 부분 끝 (사용자 실측 약 20)
PIN_FULL = 8.3 - 2.5     # 자르지 않은 핀헤더 핀 (플라스틱 위) 5.8: 2026-12-12 사용자 실측 "PCB 판으로부터 핀헤더 숫놈의 길이 8.3" − 플라스틱 TFT_HDR_H 2.5 (~~6.0 가정~~)
TFT_PIN_LEFT = PIN_FULL if TFT_JUMPER else 2.0   # 핀이 헤더 플라스틱 위로 나온 길이 3)
# TFT 볼트: 스페이서·너트 없음, 받침판에 3D 프린터용 M3 황동 열압입 인서트 (2026-12-04 사용자)
# ~~INS_L 5.7 (M3 × 5.7)~~ → 2026-12-05 사용자: 받침판 뒤에 2T 덧판을 붙여 인서트가 포맥스 4를 물게 (DBL_T) →
# 앞 돌출(SD 높이 3.4) + 4 = 7.4 → 흔한 M3 × 8 (Ø4.6) 3), 에폭시로 고정
INS_L, INS_D = 8.0, 4.6                      # M3 인서트 길이·바깥지름 3)
DBL_T = 3.0                                  # 덧판 두께 (포맥스 3T, 같은 원판. ~~2T~~ 2026-12-09) → 인서트 8이 덧판 안에서 끝남
DBL_W = 10.0                                 # 덧판 한 변 (인서트 중심) 3)
# 화면 유리 (2026-12-12 사용자 "디스플레이 영역은 판을 파고들었으면, 화면 발광부만 앞벽에서 보이는게 아니라"):
# 유리가 앞벽 창 안으로, 유리 앞면 = 앞벽 바깥면 (평평). TFT는 볼트 대신 양면 테이프 1.0으로 앞벽 안쪽에 붙임 (유리 밖 PCB 양 끝 띠,
# 핀 쪽 10 · 반대쪽 6.5). 앞벽은 유리 옆면만 둘러쌈 → 터치 면을 안 누름. ~~앞벽 안쪽 ↔ 터치 면 틈 0.5 (TOUCH_GAP)~~
GLASS_IN = TW                                # 유리가 앞벽 창 안으로 들어간 깊이 (= 앞벽 두께 → 평평)
TFT_GLASS = (TFT_LCD_L, TFT_W)               # 창 기준 = 화면 유리 (길이 60.5 실측, 폭 43 사용자 "딱 맞진 않을거라", 실측 42.65), 핀 쪽 변에서 TFT_LCD_X0
TFT_WIN_M = 0.2                              # 앞벽 창 = 유리 + 0.2/쪽 (~~보이는 영역 + 0.5/쪽~~) → 자를 선 = 유리 크기 (규칙 4). 네 모서리 도그본 없음 (사용자가 칼로 직각)
TFT_TAPE_T = 1.0                             # TFT PCB 앞면 ↔ 앞벽 안쪽 양면 테이프 (사용자 "1mm 정도") = 유리 4.0 − 앞벽 3
FRONT_RIB_MIN = 3.0                          # 앞벽 테두리 살 (창 ↔ 톱니·가장자리) 최소 (PM 2026-12-12)
DUPONT_W = 2.54                              # 듀폰 하우징 한 핀 폭 (1핀 하우징 = 피치) 3)
DUPONT_L = 14.0                              # 듀폰 하우징 길이 (핀헤더에 꽂을 때) 3)
# sen68 (SEN6x 데이터시트 v1.0 p56): 55.2 × 25.6 × 21.3, 면 A 팬 Ø20.5 (42.4, 12.8), Ø6 (6.7, 18.2),
#        □7 x 3.2~10.2 y 2.8~9.8, 커넥터 x 17~32 y 3.7~8.3 1) — 커넥터는 면 B (환풍구 반대면, 실물 확인 2026-12-04)
SEN_L, SEN_W, SEN_H = 55.2, 25.6, 21.3
SEN_FAN = (20.5, 42.4, 12.8)
SEN_CIRC = (6.0, 6.7, 18.2)
SEN_SQ = (3.2, 2.8, 10.2, 9.8)
# 커넥터: 면 B, Ø6 쪽 긴 변 (y = 25.6) 옆의 홈 안. 길이 방향 = 데이터시트 p15 그림 1 (팬 중심 42.4를 자로 잼) x ≈17.2~29.2.
# 2026-12-26 사용자 사진: Y 약 19.5~30 → 그림 1과 맞음 (~~길이 방향 거울 x 23.2~38.2~~)
SEN_CONN = (17.2, SEN_W - 8.3, 29.2, SEN_W - 3.7)
SEN_STEP = (2.0, 1.2)                        # 커넥터 면 B 쪽 단: 두께, 둘레 들어감 (공식 STEP 2026-12-29, ~~면 A 쪽~~). 면 A에서 19.3까지 온 크기
SEN_GROOVE = ((10.6, 19.3), (13.5, 17.3), (16.1, 10.0), (19.0, 8.0), (29.9, 8.0), (32.1, 9.1), (39.8, 18.2), (42.1, 19.3))   # 긴 옆면 홈 (x, 면 A에서), 면 B 쪽으로 열림, 두 면 같음 (공식 STEP)
SEN_NOTCH = (19.0, 29.9, 8.0)                # Ø6 쪽 옆면이 열린 곳: x 구간, 면 A에서 이 높이부터 면 B까지 (데이터시트 p56 그림 8)
CABLE_BEND = 2.0                             # SEN68 케이블이 몸체 옆에서 꺾여 나갈 최소 틈 3)
# SEN6x 보드 GH에 꽂은 플러그 + 선 자리: 보드 긴 변 끝에서 (사용자 2026-12-25 "약 3mm 만 있어도 되더라. 선이 부드러워서 잘 휘어.", ~~7 가정~~)
GH_ROOM, GH_W = 3.0, 10.75                   # 돌출 + 굽힘 (실물), GH 커넥터 폭 (긴 변 방향, 공식 STEP 2026-12-29, ~~11.0~~)
MOUNT_TOL = 0.3                              # 손으로 붙이는 오차 3)
SHT_AIR = 5.5                                # SHT45 보드 공기구멍 약 (실측)
# sen6x_breakout (Adafruit EAGLE): 25.4 × 17.78, 두께 5.9, Ø2.5 × 4 변에서 2.54
BRK_L, BRK_W, BRK_T = 25.4, 17.78, 5.9
# sht45 (Adafruit EAGLE + SHT4x v7.3): 25.4 × 17.78, 두께 4.8, Ø2.5 × 4 변에서 2.54, 칩 정가운데
SHT_L, SHT_W, SHT_T, SHT_HOLE_D, SHT_HOLE_E = 25.4, 17.78, 4.8, 2.5, 2.54
SHT_QT_H = 2.96                              # QT 커넥터 높이 (공식 STEP, ~~2.95~~)
# SEN6x 보드 = SEN68 옆면 (SHT45 쪽 긴 변)에 세워 테이프 (2026-12-25 사용자 "둘 다 세우는 배치로 해줘"): 긴 변이 위아래, GH 긴 변이 판2 쪽, 부품면이 SHT45 쪽.
# ~~SHT45 위에 핀헤더 4핀 (VIN·GND·SCL·SDA, 3Vo 뺌)으로 약 5 띄워 쌓음 (스택, 2026-12-04 사용자, 판3에서 13.5)~~ = 이전 안 (v2 주문 때), 기록만
BRK_ZB = 2.2                                 # 판3 면 ↔ 보드 아래 변 → 윗변 19.98, GH 플러그 자리 3.32 = GH_ROOM + MOUNT_TOL + 0.02
BRK_TOP = BRK_ZB + BRK_W                     # 판3 면 ↔ 보드 윗변 (GH가 있는 긴 변)
BRK_GAP = TAPE_T                             # SEN68 옆면 ↔ 보드 뒷면 = 양면 테이프 1.0
BRK_TAPE_W = 5.0                             # 그 테이프 폭: 보드 윗변 쪽 띠 (~~SEN68 옆면 홈 = 판3에서 1~14.3을 안 막음~~ → 홈은 판3에서 9~20.3이라 띠가 홈 일부에 걸침, 2026-12-29 STEP)
BRK_GH = (BRK_L / 2, 0.0)                    # GH (SEN68 케이블) = 긴 변 y = 0 가운데 4)
BRK_GH_D = 4.75                              # 보드 윗변 ↔ GH 커넥터 몸통 안쪽 끝 = 0.7 + 4.05 (공식 STEP 2026-12-29, ~~4.5~~)
BRK_GH_IN = 0.7                              # 보드 윗변 ↔ GH 몸통 바깥 끝 (공식 STEP)
# SHT45·SEN6x 브레이크아웃: 판에 구멍 없이 양면 테이프 (2026-12-04 사용자). 보드 고정 홀 Ø2.5는 외형으로만 그림.
# SHT45는 뒤집지 않음 (2026-12-04 사용자): 부품면(칩·QT)이 판2 쪽, 뒷면을 판3 벽에 테이프 1.0으로 바로 붙임.
# SHT4x v7.3 §5.1: 습도 구멍은 칩 윗면 가운데 (open-cavity DFN) → 공기는 부품면으로. PCB ㄷ자 홈은 열 차단용 →
# 칩은 판2–판3 사이 공기 (뚜껑·바닥 통기구 공기 길)를 잼. 판3 창 □6은 PCB 뒷면이 막으므로 없앰.
# → 사용자 요청 (2026-12-04): 판3에 칩 중심 사각 구멍 7 × 7 → 바깥 공기가 판3 → PCB 홈 → 칩 윗면 쪽으로 돌아 들어감
# 표 1 각주 10: 기체 내뿜는 접착제는 RH 드리프트 → 테이프는 칩 둘레 ㄷ자 홈 영역(≈4.6 × 4.4)을 피해 붙임 4)
SHT_KEEP = (4.6, 4.4)
# 선은 부품면에서 핀 구멍에 납땜, 뒷면 납땜 끝은 테이프 두께 1.0보다 짧게 자름 3)
PIN_TAIL_MAX = TAPE_T - 0.2
HDR_Y, HDR_N = 15.24, 5                      # 핀 구멍 줄 (GH 쪽 긴 변에서 y 15.24 = 반대쪽 변에서 2.54, 2.54 × 5, VIN·3Vo·GND·SCL·SDA. 공식 STEP 2026-12-29, ~~14.4~~)
HDR_NAMES = ("VIN", "3Vo", "GND", "SCL", "SDA")
# scd41_module (PCB 실측 + SCD4x v1.7): PCB 22.2 × 13.2, 전체 7.85, 덮개 윗면 7.8, 센서 중심 ↔ 짧은 변 = ↔ 긴 변 6.6 4)
SCD_L, SCD_W, SCD_T, SCD_CAP1, SCD_S_EDGE = 22.2, 13.2, 7.85, 7.8, 6.6
# ze07co (매뉴얼 v1.7): PCB 25.4 × 22.4 × 1.6, 캔 Ø20 h16.7 (중심 왼쪽 변 12.77, 아래 변 11.48), 전극 3.45, 핀 포함 24.4 (실측)
ZE_L, ZE_W, ZE_PCB, ZE_CAN_D, ZE_CAN_H, ZE_EL_H, ZE_H_PIN = 25.4, 22.4, 1.6, 20.0, 16.7, 3.45, 24.4
ZE_CAN_X, ZE_CAN_YB = 12.77, 11.48
# 아랫면 (2026-12-25 사용자 "튀어나온 부분 있어 … 칩은 약 3mm … 쇠 막대 2개"): 막대 3.45 (매뉴얼 Fig1)가 판2에 닿아 PCB가 그만큼 뜸.
# ~~3.45 = 핀 길이, PCB 아랫면이 판2에 닿음 4)~~ (해석이 틀렸음)
ZE_LIFT = ZE_EL_H                            # PCB 아랫면 ↔ 판2
ZE_CHIP_H, ZE_PIN_BASE = 3.0, 2.1            # 아랫면 칩 높이 (사용자, 약), 핀 뿌리 받침 1)
# 쇠 막대 (2026-12-25 사용자 "저 위치는 아니야" → HW PM이 판매처 아랫면 사진에서 잼, 오차 약 ±0.3, 실물 실측 전): 두 개가 긴 변과 나란한 한 줄.
# 1번 핀 쪽 짧은 변에서 x 8.0·17.4, 6번 핀 쪽 긴 변에서 16.2 (~~캔 중심 11.48~~, ~~대각선 후보 A·B~~). 지름 약 2.5~2.8 → 큰 쪽
ZE_BAR_D, ZE_BAR_X, ZE_BAR_YB, ZE_BAR_TOL = 2.8, (8.0, 17.4), 16.2, 0.3   # 2)
# 아랫면 칩 (같은 사진, 다리 포함, x0, x1, yb0, yb1) 2): 위 = MCU (라벨), 아래 = 8핀 칩
ZE_CHIPS = ((8.2, 16.5, 1.2, 8.1), (7.9, 15.8, 8.7, 13.8))
# 6번 핀 쪽이 기울 때만 쓰는 예비 받침 (기본은 안 씀, 판 조각 3T를 얇은 양면 테이프로 판2에): x0, x1, yb0, yb1, 테이프 두께 3)
ZE_PAD, ZE_PAD_TAPE = (3.0, 7.0, 6.0, 10.0), 0.2
ZE_PIN_L = round(ZE_H_PIN - ZE_CAN_H - ZE_PCB, 2)   # 아랫면 핀 길이 6.1 5) (핀 포함 24.4 실측 − 캔 − PCB)
ZE_H = round(ZE_LIFT + ZE_PCB + ZE_CAN_H, 2)        # 판2에서 캔 윗면 21.75 5) (~~18.3~~)
ZE_PIN_EDGE, ZE_PITCH, ZE_PIN6_YB = 1.3, 2.0, 1.8   # 핀 줄 ↔ 짧은 변, 간격, 6번 핀 ↔ 아래 변
# 핀은 자르지 않고 판2 포맥스에 눌러 박음 (판1 따냄 없음). 판1·판2는 등을 맞대 틈 0 → 박히는 깊이가 판 두께보다 작아야 함.
# ~~약 1.8 (2T)~~ → ~~2.8로 자름 (3T)~~ → 2026-12-25 막대가 PCB를 띄우므로 자르지 않음 (HW PM)
ZE_PIN_IN = round(ZE_PIN_L - ZE_LIFT, 2)     # 판2에 박히는 깊이 2.65 5) (실측 24.4 − 21.7 = 2.7)
# ~~5·6·7번 PCB에 바짝 자름 ("바짝 자르고")~~ → ~~하나도 자르지 않음 ("핀은 그냥 냅두자.")~~ → 사용자 2026-12-25 "6번은 제거할게" = 6번만 제거
ZE_GONE = (6,)                               # 제거한 핀 (NC). 뿌리 받침 ZE_PIN_BASE는 남는다고 봄
ZE_TAPE = (5, 7)                             # 위 컷아웃에 끝이 드러나는 안 쓰는 핀 → 절연 테이프로 감쌈 (5 GND, 7 RXD)
ZE_TAPE_T = 0.2                              # 절연 테이프 감은 두께 (한쪽) 3)
ZE_CUT_TXT = f"ZE07 {'·'.join(map(str, ZE_GONE))}번 (NC)만 제거, 나머지 핀은 자르지 않음. 판2 위 컷아웃에 드러나는 {'·'.join(map(str, ZE_TAPE))}번 끝은 절연 테이프로 감쌈"


def ze_pin_len(n):
    """ZE07 n번 핀이 PCB 아랫면에서 나온 길이 (제거한 핀은 뿌리 받침)."""
    return ZE_PIN_BASE if n in ZE_GONE else ZE_PIN_L


def ze_z(h):
    """ZE07 PCB 아랫면에서 h만큼 나온 것의 Z (판2 뒷면 = Z_P2B, 앞쪽이 작음)."""
    return Z_P2B + ZE_LIFT - h


ZE_GAS_WIN = 12.0                            # 캔 윗면 가스 창 지름 3)
# ams1117_to220 (JEDEC 표준값): 몸통 10 × 9 × 4.5, 탭 포함 15.5, 탭 Ø3.6, 다리 13. 탭 = 3.3V 출력
TO_W, TO_H, TO_T, TO_TAB, TO_LEG = 10.0, 9.0, 4.5, 15.5, 13.0
# ams1117_module (실측): PCB 12.5 × 8.5, 두께 4 (부품 포함), 앵글 핀헤더 포함 19 × 8.5 × 7
AMSM_L, AMSM_W, AMSM_T = 12.5, 8.3, 4.0     # 실측 2026-12-04 (폭 ~~8.5~~ → 8.3 사용자 2026-12-05), ~~핀헤더 떼고 패드에 납땜~~ → 앵글 핀헤더로 전원 레인에 세워 꽂음 (AMS_ST)
AMSM_HDR_L = 19.0                            # 앵글 핀헤더 단 채 길이 (높이 7) 실측 → 참고 외곽만
# 아직 실물 없음·미확인 (초안 값 유지)
# ~~레인 기판 20 × 20 × 1.6 (2026-12-04 사용자 실측 값, 6줄 가로 레인)~~ → 정정·승인 2026-12-05 (docs/lane-socket-option.svg, 사용자 "Yes, apply it"):
# ~~레인 = 눕힌 암 핀헤더를 3단 쌓은 전원·신호 두 덩어리 (전원 6핀·신호 4핀, 2026-12-05)~~ → 2026-12-05 사용자 "5층 한덩어리, 층별로 6핀 핀헤더":
# 레인 = 눕힌 6핀 암 핀헤더 5개를 판1 위로 5단 쌓고 (높이 Z, 2.54) 핀 꼬리 쪽(왼쪽)에 세운 좁은 PCB 띠로 같은 단끼리 이음. 입구는 오른쪽(+X).
# 단 아래부터 GND·3.3V·5V·SCL·SDA. 6칸 × 5단 = 30칸. 판1 앞 공간 = 5단 12.7 + 테이프 1 = 13.7 (판1 앞면 Z 20.7 → 25.2, 깊이 +4.5).
# 1000µF ×2 (5V 1 · 3.3V 1, 2026-12-05 사용자, ~~470µF ×4~~)는 띠 왼쪽 세로로 눕힘, 분압은 레인 아래 (-Y, NodeMCU 쪽) — 둘 다 띠 뒤 납땜.
# ~~lane_order_search (옛 6줄 순서 검색, 16 → 12 → 13 교차)~~ 지움 — 새 구조는 줄 순서를 사용자가 정함
LANE_P = 2.54
# 절단선 기준 (2026-12-27): 선 컷아웃·격벽·테이프 힌지 1 자리는 주문한 v2와 같은 옛 납땜 레인·1000µF 값에서 나옴 → 부품을 실물대로 바꿔도 이 값은 그대로 둠
CUT_LANE_Y = (50.15 - LANE_P / 2 - 0.6, 50.15 + 5 * LANE_P + LANE_P / 2 + 0.6)   # 옛 레인 (6칸) Y 48.28~64.72
CUT_AMS_Y0 = 50.15 + 5 * LANE_P - LANE_P / 2 + 0.5                               # 옛 AMS1117 아래 끝 62.08
CUT_CAP_D, CUT_CAP_X0 = 10.3, 51.0 - 4.0 - 14.0 + 1.0 - 0.5 - 17.5               # 옛 1000µF 지름, 왼쪽 끝 16.0
# 손 케이스 실물 (사용자 2026-12-27 "그냥 초소형 브레드보드 … 붙여서 조립하기만 했어", "캡은 다 빼고, hw754 모듈에 gnd-3v3 간 470 캡을 하나 달아서 꽂았어",
# "Hw764의 ams1117있는부분 바로 옆에 붙여놨어. / 그거대로 그리면 될거야." (470µF, 사용자 2026-12-27 "470uF 캡 맞아")): 브레드보드 KEYES 25핀 20 × 15 × 12 (구멍 5 × 5).
# 자리 = 2026-12-26 사용자 사진에서 잼 (판1 모서리 8곳 기준, 뜬 높이 보정, ±2) 2). 격벽 오른쪽 면에 붙음
BB_X = (15.5, 27.5)                           # 두께 12 (표기, 뒤 돌기를 자른 뒤 두께는 실측 전: 사진으로는 약 10.3). 구멍은 오른쪽을 봄
BB_Y = (44.5, 64.5)                           # 20 (표기)
BB_H = 15.0                                   # 판1에서 앞으로 (표기 15)
# ~~LANE_HDR_L 10.0 · LANE_STRIP_T 1.6 (눕힌 암 핀헤더 5단 + 세운 PCB 띠)~~ → 브레드보드 (2026-12-27)
LANE_STRIP_X = BB_X[0]                        # 레인 (브레드보드) 왼쪽 끝. ~~21.4 납땜 레인 띠~~
LANE_ENT_X = BB_X[1]                          # 구멍 면 (오른쪽)
LANE_STACK_H = BB_H                           # 앞뒤 높이 (+ 테이프). ~~5단 12.7~~
LANE_ROW_Z0 = BB_H / 2 - 2.5 * LANE_P         # 맨 아래 단의 아래 끝 (테이프 위, 구멍 5줄이 높이 가운데라고 봄 3)) 1.15
DUPONT_BEND = 5.0                             # 꽂힌 듀폰·점퍼 하우징 (DUPONT_L) 뒤 선 굽힘 반경 3)
LANE_X_END = LANE_ENT_X + DUPONT_L            # 하우징 끝 (선이 나오는 곳)
LANE_BLOCKS = [("레인", ("GND", "3.3V", "5V", "SCL", "SDA"), sum(BB_Y) / 2 - 2 * LANE_P)]   # (이름, 단 아래부터, 첫 칸 Y 49.42). 구멍이 이어진 방향은 확인 필요 3). ~~첫 칸 50.15, 6칸~~
LANE_NCOL = {"레인": 5}                       # 칸 수 (브레드보드 5 × 5). ~~6~~
LANE_NSLOT = sum(LANE_NCOL.values()) * len(LANE_BLOCKS[0][1])
LANE_COLS = {nm: [y0 + k * LANE_P for k in range(LANE_NCOL[nm])] for nm, _r, y0 in LANE_BLOCKS}
LANE_ROWS = {nm: rows for nm, rows, _y in LANE_BLOCKS}
LANE_YR = {"레인": BB_Y}                       # 레인 Y 범위
# 칸 배정 {(덩어리, 칸): {단: 꽂는 것}}. AMS1117은 맨 위 칸 (몸통 +Y가 덩어리 밖, 자기 칸 SCL 단만 막음: 몸통 Z 0.66~8.96 ↔ SCL 단 8.62~11.16)
# 사용자 예 (칸2 QT② + ZE07 Vin, 칸3 ZE07 GND)에서 ZE07·QT② 칸을 바꿈: ZE07 선은 따냄에서 세로로 내려오고 QT②는 브레이크아웃 끝에서 가로로 와서 교차가 적음
LANE_SLOTS = {("레인", 0): {"GND": "NodeMCU GND", "5V": "NodeMCU 5V", "SCL": "NodeMCU SCL", "SDA": "NodeMCU SDA"},
              ("레인", 1): {"GND": "ZE07 GND", "5V": "ZE07 Vin"},
              ("레인", 2): {"GND": "QT② GND", "3.3V": "QT② 3.3V", "SCL": "QT② SCL", "SDA": "QT② SDA"},
              ("레인", 3): {"GND": "QT① GND", "3.3V": "QT① 3.3V", "SCL": "QT① SCL", "SDA": "QT① SDA"},   # 2026-12-26 사용자 사진: SEN6x 보드도 레인에 따로 꽂음. 실물 칸 번호는 확인 필요 (~~빈 칸~~, ~~TFT GND·TFT VCC~~)
              ("레인", 4): {"GND": "AMS GND", "3.3V": "AMS VOUT", "5V": "AMS VIN"}}   # SCL 단은 AMS 몸통에 막힘, SDA 단은 비어 있음
AMS_HDR_OUT = 3.0                             # 앵글 핀헤더 플라스틱이 콘덴서 면 밖으로 (높이 7 − 모듈 4)
AMS_COL_Y = LANE_COLS["레인"][-1]
AMS_ST = (LANE_ENT_X + 1.0, LANE_ENT_X + 1.0 + 12.5, AMS_COL_Y - LANE_P / 2 + 0.5, AMS_COL_Y + AMS_HDR_OUT + 4.0)   # 세운 모듈 정면 투영 3)
# 레인 양면 테이프 (2026-12-12 사용자 "레인을 붙일 양면 테입은 더 얇은 것으로 (0.2mm)"): 레인 높이 12.7 실측 + 0.2 = 12.9 (~~테이프 1.0 → 13.7~~)
LANE_TAPE_T = 0.2
# 세운 AMS 모듈: 가운데 = 3.3V 단 핀 가운데 3), 폭 8.3 실측. 테이프 0.2에서 아래 끝이 판 아래 −0.14 → 판 면에 얹힘 (앵글 핀이 0.14 휨)
_ams_c = LANE_TAPE_T + LANE_ROW_Z0 + 1.5 * LANE_P
AMS_ST_Z = (max(0.0, _ams_c - 8.3 / 2), max(0.0, _ams_c - 8.3 / 2) + 8.3)   # 세운 모듈 높이 (가운데 단 = 핀 가운데 3)), 폭 8.3 실측
CAP_UF = 470                                 # 센서 3.3V 평활 1개, HW-764의 3V3·GND에 직접 납땜 (사용자 2026-12-27). ~~1000µF ×2 (2026-12-05)~~
CAP_D, CAP_LEN = 8.2, 12.3                   # 470µF 지름·길이 실측. ~~1000µF 10.3 × 17.5~~
CAP_Z = (1.0, 1.0 + CAP_D)                   # 판1에서 떠 있는 높이 3) (모듈과 같은 높이로 봄, 판에는 안 붙임)
DIV = (11.0, 10.0, 2.8)                      # 분압 저항 4개 한 겹 (Y × X × 두께) 3), **예정**: 아직 안 달았음 (사용자 2026-12-27 "손케이스는 분압기가 없어. Hw764에가다 저항작업해서 만들 예정이야.")

# ================================================================ 케이스 크기 (초안 5)
IW = MCU_L + 1.0                # 안쪽 폭 = 보드 길이 + 1 = 51
assert abs(IW - 51.0) < 1e-9   # CUT_CAP_X0이 51을 씀
IH = 86.0                       # 안쪽 높이 (TFT 77 + 여유, 초안 4 유지)
BW = IW - 2 * CLR_SIDE          # 판 몸통 폭 50.5
PH = IH + 2 * TONGUE            # 혀 포함 판 높이
V_TOP, V_BOT = TONGUE, TONGUE + IH
TOP_TX = (IW / 2 - TONGUE_L / 2, IW / 2 + TONGUE_L / 2)   # 위·아래 혀 모두 가운데 (바닥 USB 구멍 없앰)
BOT_TX = TOP_TX
GAP1 = 2 * EAR_W + 0.5          # 경첩 1 펼친 틈 (마주 보는 귀 둘 + 0.5)
# 선 컷아웃 + 테이프 힌지 1 위 (2026-12-12 사용자 "배선용 통로도 ... 딱 레인 위아래 폭만큼 판 우측에 뚫어주면", "위 아래로 좀 더 길게"):
# = 레인 Y 범위 (사용자 "딱 레인 위아래 폭만큼"). ~~47.5~72.5 (위아래로 늘림)~~ → 2026-12-12 PM 정정: "위 아래로 좀 더 길게"는 격벽 이야기. ~~56.5~76~~
HOLE_Y = CUT_LANE_Y
HOLE_L = HOLE_Y[1] - HOLE_Y[0]
# 테이프 힌지 1 위 테이프: 컷아웃 안 (양 끝 0.5), 위 끝은 세운 AMS 아래 − 0.5 (레인 테이프 0.2로 AMS가 판 면에 얹힘 → 테이프 0.3과 겹치지 않게)
TAPE1_Y = (HOLE_Y[0] + 0.5, min(HOLE_Y[1] - 0.5, CUT_AMS_Y0 - 0.5))   # 경첩 1 테이프 (오른쪽 가장자리): 따냄 안 (양 끝 0.5)
TAPE2_Y = (30.0, 56.0)          # 경첩 2 테이프 (왼쪽 가장자리) Y 구간
TAPE_WD = 2.5                   # 테이프가 판에 붙는 폭
# 경첩 1: 따냄 2 안에서 감겨 판 면에 0.5만 붙었음 → 2026-12-05 제작성: 따냄 안쪽 끝에서 TAPE_WD만큼 더 → 가장자리에서 4.5
TAPE1_WD = HOLE_W + TAPE_WD
HOLE_XC = IW - CLR_SIDE - HOLE_EDGE - HOLE_W / 2   # 경첩·선 따냄 중심 X (오른쪽 가장자리로 열림)
# 경첩 테이프 위·아래 두 곳 + 옆면 들임 (2026-12-12 사용자 "경첩이 하나만이 아닌, 정말 접었다 펼 수 있게", A안 PM 전달):
# 경첩마다 위·아래 두 곳에 테이프 (같은 접는 선 위), 한 면(부품면)만. ~~테이프 자리 깊이 0.5 포켓~~ → 2026-12-12 사용자 정정
# "홈을 판다는게, 판의 위아랫면이 아니라 옆면을 0.5mm 안쪽으로 더 들어오게" → 판 바깥선(옆면)을 들임 (관통 절단만, 깊이 가공 없음).
# 경첩 1은 테이프가 따냄 RELIEF(2) 안에서 감겨 이미 옆면이 들어가 있음. ~~B안 양면 번갈아~~: 같은 자리 양면이면 180° 안 접힘
HOLE_B_Y = (0.0, 10.7)          # 경첩 1 아래 따냄 (판1·판2, 오른쪽 가장자리로 열림): 판 아래 변 0 (모서리 계단, 열림) ~ NodeMCU 아래 변 11 − 0.3
# 2026-12-13 사용자 "2번 테이프 힌지 좌측으로 조그마한 판이 나와있는 모습 … 테이프 힌지를 좌측으로 확장해서 튀어나오는 부분이 없도록": ~~아래 살 2 (Y 0~2)~~ 없앰
TAPE1B_Y = (HOLE_B_Y[0] + 0.5, HOLE_B_Y[1] - 0.5)   # 경첩 1 아래 테이프 (따냄 안, 양 끝 0.5)
TAPE2B_Y = (58.0, 68.5)         # ~~72.0~~ → 68.5 (2026-12-12 판2 걸림 탭 13.5: 들임 위 끝 ↔ 탭 아래 변 72.5가 전처럼 2.8). 경첩 2 위 테이프 (판2 ZE07 X 4.6 바깥). ~~74~~ → 옆면 들임 위 끝 ↔ 귀 아래 변 76이 귀 도그본 자리만큼 (2026-12-12)
TAPES1 = (TAPE1_Y, TAPE1B_Y)    # 경첩 1 위 · 아래
TAPES2 = (TAPE2B_Y, TAPE2_Y)    # 경첩 2 위 · 아래 (아래 = 처음 자리 30~56, 선이 건너는 곳)
EDGE_REC = 0.5                  # 경첩 2 테이프 자리 판2·판3 옆면 들임 (테이프 0.3이 판 바깥선 밖으로 안 나와 옆벽과 안 비빔)
REC_CLR = 1.2                   # 테이프 끝 밖으로 더 (실제 공구 R 1.5가 0.5 턱을 다 만드는 길이 1.12 포함)
# 경첩 2 위·아래 테이프 사이가 2라 (선이 건너는 아래 테이프 자리는 A안 그대로) 들임은 하나로 이어짐
REC2_Y = (min(t[0] for t in TAPES2) - REC_CLR, max(t[1] for t in TAPES2) + REC_CLR)
RECS = {"P1": (False, False), "P2": (False, True), "P3": (True, False)}   # 펼친 판 u 왼쪽·오른쪽 (판2는 거울 → 경첩 2가 u 오른쪽)
RECS.update({"판1": RECS["P1"], "판2": RECS["P2"], "판3": RECS["P3"]})

# TFT: 세로, 가운데. 핀헤더 방향은 이 상수 하나로 바꿈 → 핀 위치·받침판 혀 방향·TFT 창·볼트 위치가 같이 바뀜
#   True  = 핀헤더 위 (기본, 180° 장착, AQ_TFT_ROTATION=2, DEC-HW-03): 받침판은 아래 혀 + 바닥 슬롯, 위는 핀 자리로 열림
#   False = 정방향 (핀헤더 아래): 받침판은 위 혀 + 뚜껑 슬롯, 아래 혀 없음, 아래가 핀 자리로 열림
TFT_HEADER_UP = True   # 2026-12-04 사용자 결정: 핀헤더 위 유지 (180° 장착, DEC-HW-03)
TFT_X0 = (IW - TFT_W) / 2
TFT_Y0 = (IH - TFT_L) / 2


def tft_xy(x, y):
    """TFT 좌표 (x = 길이, 핀 쪽 변 0 / y = 폭, docs/parts/tft24 정면도) → 케이스 정면 (X, Y). 액정이 앞을 봄."""
    if TFT_HEADER_UP:
        return TFT_X0 + TFT_W - y, TFT_Y0 + TFT_L - x
    return TFT_X0 + y, TFT_Y0 + x


def tft_rect(x0, x1, y0, y1):
    (a, b), (c, d) = tft_xy(x0, y0), tft_xy(x1, y1)
    return min(a, c), max(a, c), min(b, d), max(b, d)


# 판1+판2 위 따냄 (점퍼 안 B, 2026-12-12): X0, X1 = 1핀 하우징 14개 (14 × 2.54) 양쪽 + 0.5, 아래 Y = 귀 아래 변 (위로 열림).
# 판 묶음을 넣은 뒤 하우징을 위에서 따냄으로 넣어 핀에 꽂음 (꽂을 자리 = 핀 끝 ↔ 판2 뒷면). 판1+판2 위 혀·뚜껑 슬롯 없음
_hc = TFT_X0 + TFT_W / 2
P12_NOTCH = ((math.floor((_hc - 7 * DUPONT_W - 0.5) * 10) / 10, math.ceil((_hc + 7 * DUPONT_W + 0.5) * 10) / 10, IH - EAR_H)
             if TFT_JUMPER else None)
PANEL_TOP = {"P1": P12_NOTCH, "P2": P12_NOTCH, "P3": None}
PANEL_TOP.update({"판1": P12_NOTCH, "판2": P12_NOTCH, "판3": None})
TFT_HOLES = [tft_xy(x, y) for x in (TFT_HOLE_PIN, TFT_L - TFT_HOLE_FAR) for y in (TFT_HOLE_LONG, TFT_W - TFT_HOLE_LONG)]
Z_LCD_F = -GLASS_IN                       # 화면 유리 앞면 = 앞벽 바깥면 (2026-12-12, ~~앞벽 안쪽 뒤 틈 0.5~~)
Z_TFT_PCB = Z_LCD_F + TFT_LCD_T           # TFT PCB 앞면
Z_TFT_BACK = Z_TFT_PCB + PCB_T            # TFT PCB 뒷면 5.6 (~~5.1~~)
# 받침판은 SD 슬롯 윗면을 평평하게 누름 (2026-12-04 사용자: PCB 뒷면에 소자가 있어 PCB에 직접 못 닿음).
# 받침판은 TFT 뒷면 전체를 덮는 평판 (SD 따냄 없음, 핀헤더 창만). PCB 뒷면 소자 < SD 슬롯 높이 3)
Z_SD_B = Z_LCD_F + TFT_T                  # SD 슬롯 뒤 끝 9.0 (실측 전체 두께 8.5 + 틈) = 받침판 앞면
Z_PLATE_F = Z_SD_B
Z_PLATE_B = Z_PLATE_F + TP                # 받침판 뒷면 11.0
Z_DBL_B = Z_PLATE_B + DBL_T               # 덧판 뒷면 (인서트 아래 2곳 둘레만, ~~4곳~~)
# 인서트를 뒤에서 박아 앞(PCB 쪽)으로 SD 슬롯 높이만큼 튀어나오게 → 스페이서 역할. 받침판 + 덧판 4를 물고 뒤로는 나머지만 나옴
TFT_SPACER = TFT_SD_H                     # 인서트 앞 돌출 = SD 슬롯 높이 3.4 5) (실측 후 박는 깊이로 맞춤)
INS_GRIP = TP + DBL_T                     # 인서트가 무는 포맥스 4 (사용자 2026-12-05, ~~받침판 2만~~)
INS_BACK = INS_L - TFT_SPACER - INS_GRIP  # 덧판 뒤로 나오는 길이 0.6 (~~받침판 뒤 0.3~~)
# 받침판·덧판 인서트 구멍 (2026-12-12 사용자 확정): 열 압입 (인두로 가열해 박음) 기준. 시험 조각 A Ø4.6(도면)이 딱 맞음 →
# 더 작게 Ø4.2 (시험 조각 A의 가장 작은 값, 실제 약 4.5~4.6 예상). ~~INS_D − 0.2 = 4.4~~
INS_HOLE = 4.2
TFT_BOLT_L = 6.0                          # M3 × 6: PCB 1.6 + 인서트 안 4.4 (인서트 8 안에서 끝남)
Z_NUT_B = Z_DBL_B + INS_BACK              # 인서트 뒤 끝 13.6 (~~10.8~~)
Z_PIN_B = Z_TFT_BACK + TFT_HDR_H + TFT_PIN_LEFT   # 핀 끝 10.9 = PCB 뒷면 2.6 + 8.3 실측 (~~11.1~~)
PIN_X0 = TFT_PIN_X - 1.27 - FIT_A         # 핀 쪽 변 → 헤더 플라스틱 시작 − 0.2
PIN_CUT = TFT_PIN_X + 1.27 + FIT_A        # 핀 쪽 변 → 헤더 플라스틱 끝 + 0.2
HDR_HALF = (14 - 1) * 2.54 / 2 + 1.27 + FIT_A   # 핀헤더 14핀 길이 반 + 0.2 (폭 가운데 2))
# 받침판 핀헤더 창 (2026-12-05 제작성): ~~헤더 플라스틱 폭 2.94 사각~~ → 핀 줄 가운데 높이 PIN_WIN_H, 양 끝 반원 (장원형).
# 받침판 앞면(Z 9.0)은 헤더 플라스틱(Z 5.6~8.1) 뒤라 핀(0.64)과 핀 끝 납땜 선(Ø1.1, 판 뒤로 곧게)만 지나면 됨 →
# 인서트 구멍 ↔ 창 살 0.97 → MIN_RIB 이상
PIN_WIN_H = max(2.4, TOOL_D + 0.1)   # 공구가 지나가게 (Ø2.7 → 2.8, 2026-12-09, ~~2.4~~)
_pin_row = tft_xy(TFT_PIN_X, TFT_W / 2)[1]
# 창 길이: 끝 핀 중심 + 핀 끝 납땜 선 Ø + 여유 (2026-12-09: 창 높이 2.8에서 인서트 구멍 ↔ 창 살 1.5를 지키려 ~~헤더 플라스틱 길이 + 0.2~~ → 줄임)
# 2026-12-12 보정 규칙 4: 자를 선 = 원하는 실제 − 0.4 (한쪽 FIT_LEN) → 인서트 구멍 ↔ 창 살 +0.2
PIN_WIN_HALF = (14 - 1) * 2.54 / 2 + WIRE_D - FIT_LEN
_pz = tft_rect(PIN_X0, PIN_CUT, TFT_W / 2 - PIN_WIN_HALF, TFT_W / 2 + PIN_WIN_HALF)
PIN_ZONE = (_pz[0], _pz[1], _pin_row - PIN_WIN_H / 2, _pin_row + PIN_WIN_H / 2)   # 창 바깥 사각 (위 테두리 살 남김)
# 받침판 끼우는 길 (2026-12-12 사용자): TFT가 앞벽에 먼저 붙은 뒤 받침판을 핀 끝 뒤에서 귀를 옆벽 위 끝(노치 입구 Y IH)에 걸친 높이로 둠
# → 그 높이에서 앞으로 당김 (핀·선이 홈 안으로) → 아래로 PLATE_DROP 내려 귀가 옆벽 노치, 혀가 바닥 슬롯에.
# 홈 바닥 = 최종 핀헤더 아래 끝 (플라스틱 반폭, 핀·납땜 선 포함) − 내려가는 거리 − 여유. ~~홈 바닥 = PIN_ZONE 바닥 (수직으로 내림)~~:
# 받침판이 내려오는 동안 홈 아래 몸통이 핀 높이를 지나가 핀(끝 Z 7.1 > 받침판 앞면)과 부딪힘
PLATE_DROP = EAR_H                        # 귀 아래 변 (IH − EAR_H) → 옆벽 위 끝 (IH)
PLATE_START_Z = Z_PIN_B + 0.5             # 시작 자리 받침판 앞면 (핀 끝 + 0.5) → 귀 뒤 끝 + 0.1부터 옆벽 뚜껑 혀 (_side_lid_tabs)
HDR_HALF_W = 1.27                         # 핀헤더 플라스틱 반폭 (2.54 / 2) ≥ 핀 0.32 · 납땜 선 반지름 WIRE_D / 2
PIN_SLOT_CLR = 0.5                        # 여유 (PM 2026-12-12: 0.5 이상)
# 홈 폭 (2026-12-12 사용자 "핀헤더 폭을 고려하면 36mm 이상이라 그렇게 해줘"): 1핀 하우징 14개 35.56 → 36.5. ~~PIN_ZONE 폭 34.8~~
PIN_SLOT_W = 36.5 if TFT_JUMPER else PIN_ZONE[1] - PIN_ZONE[0]
PIN_SLOT = (_hc - PIN_SLOT_W / 2, _hc + PIN_SLOT_W / 2, _pin_row - max(HDR_HALF_W, WIRE_D / 2) - PIN_SLOT_CLR - PLATE_DROP, IH)   # 받침판 핀헤더 홈 (위로 열림)
# 받침판 인서트 구멍·덧판: 깊어진 홈과 겹치는 위 2곳 (TFT 고정 홀 Y 74.75) 뺌 → 아래 2곳만 (2026-12-12, 인서트는 지금 안 박음)
PLATE_HOLES = [(hx, hy) for hx, hy in TFT_HOLES if hy < PIN_SLOT[2]]
# Ø2 시험 구멍 (2026-12-13 사용자 "판 1/2 에 2mm 직경 원을 하나만 뚫자. 엔드밀 직경을 알아볼 겸" + "아니면 TFT 받침판 뒤에 뚫어도 좋고"):
# TFT 지지판 하나에 (한 조각이라 맞출 것 없음, 뒤에 붙는 것 없음). SD 슬롯 받침 자리 (X 28.9~46.5 · Y 20.3~48.3)·핀헤더 홈 (Y 67.5~)·
# 아래 보강판 (Y 2.3~12.3)과 멂. 보정 없이 Ø2 자를 선 → 공구보다 작아 업체가 한 번 찍어 뚫음 → 실제 구멍 = 엔드밀 실제 지름
TEST_HOLE = (14.0, 35.0, 1.0)   # X, Y, 반지름 (정면, 지지판 좌표)


def slot_dist(px, py, r4=None):
    """점 ↔ 위로 열린 핀헤더 홈 (바닥 두 모서리 반지름 PIN_WIN_H / 2) 바깥 거리."""
    x0, x1, yb, _ = r4 or PIN_SLOT
    r = PIN_WIN_H / 2
    qx = min(max(px, x0 + r), x1 - r)
    return math.hypot(px - qx, max(0.0, yb + r - py)) - r
SD_ZONE = tft_rect(TFT_SD[0], TFT_SD[2], TFT_SD[1], TFT_SD[3])   # SD 슬롯 (받침판이 누르는 곳, 그림용 2))
LCD_C = tft_xy(TFT_LCD_X0 + TFT_LCD_L / 2, TFT_W / 2)    # 액정 가운데 = 보이는 영역 가운데 3)
LCD_R = tft_rect(TFT_LCD_X0, TFT_LCD_X0 + TFT_LCD_L, 0.0, TFT_W)
TFT_R = tft_rect(0.0, TFT_L, 0.0, TFT_W)
# 받침판 슬롯: 핀헤더 반대쪽에만 혀 (위면 바닥 슬롯, 아래면 뚜껑 슬롯)
PLATE_SLOT = ("TFT 지지판", Z_PLATE_F, Z_PLATE_F + TW_REAL)   # 슬롯·노치 폭(두께 방향)은 실두께 TW_REAL (2026-12-05)
# TFT 뒤 장애물 (정면 X0, X1, Y0, Y1, 뒤 끝 Z, 이름) → 판1 부품 깊이 계산
TFT_ZONES = [(CLR_SIDE, IW - CLR_SIDE, 0.0, IH, Z_PLATE_B, "지지판")]
TFT_ZONES.append((PIN_ZONE[0], PIN_ZONE[1], PIN_ZONE[2], PIN_ZONE[3], Z_PIN_B, "TFT 핀 끝"))
# 덧판 (2026-12-05 사용자): 인서트마다 DBL_W 사각, 받침판 뒤에 접착. 핀헤더 창과 겹치는 곳은 창 모양 그대로 따냄 (plate_doublers)
DBL_RECTS = [(hx - DBL_W / 2, hx + DBL_W / 2, hy - DBL_W / 2, hy + DBL_W / 2) for hx, hy in PLATE_HOLES]
for r_ in DBL_RECTS:   # 덧판 위로 선(Ø WIRE_D)이 지나갈 수 있게: 판1 부품까지 WIRE_CLR 대신 WIRE_D (2026-12-09 3T에서 덧판이 인서트보다 뒤로 나옴)
    TFT_ZONES.append((*r_, Z_DBL_B + max(0.0, WIRE_D - WIRE_CLR), "보강판"))
for hx, hy in PLATE_HOLES:
    r = INS_D / 2 + 0.6
    TFT_ZONES.append((hx - r, hx + r, hy - r, hy + r, Z_NUT_B, "TFT 인서트"))

# ================================================================ 부품 자리 (정면 X, Y)
# (판, 색, X0, X1, Y0, Y1, 판에서 높이, 이름, 각주)
SHORT = {"SEN6x 브레이크아웃": "SEN6x" + chr(10) + "브레이크" + chr(10) + "아웃", "레인 브레드보드": "브레드" + chr(10) + "보드", "AMS1117 (세움)": "HW-764 세움",
         "470µF ×2 (5V)": "470µF ×2" + chr(10) + "(5V)", "470µF ×2 (3.3V)": "470µF ×2" + chr(10) + "(3.3V)"}
NL = chr(10)
B_LABEL_DY = {}   # B 단면 글자 위치 내림 (ZE07 점선 외곽 아래 끝 선을 피함)
UI, MCU, SEN, PWR, BRD, WIRE = "#6a1b9a", "#3949ab", "#2e7d32", "#c62828", "#8d6e63", "#455a64"
MCU_X0 = (IW - MCU_L) / 2                 # USB-C 끝 0.5 (판 가장자리 0.1보다 0.4 안쪽), 왼쪽 옆벽을 봄
MCU_Y0 = 11.0                             # TFT 아래 볼트 줄(Y 7.25) 인서트(예전 너트) 자리 위로 올려 정면에서 고정 홀 줄 안쪽 (2026-12-04 사용자)
SEN_X0, SEN_Y0 = 24.2, 1.0
# 판3 □7 구멍은 X 3.5 기준 그대로 (주문한 판, STACK_X_CUT). SHT45는 3.1 (v3, 새로 붙일 때의 권장 자리, 보드 공기구멍이 □7 안에 다 들어가는 범위 2.75~4.25)
# SEN6x 보드는 SEN68 옆면에 세움 (2026-12-25 사용자). ~~SHT45 위 같은 자리에 스택 (2026-12-04)~~, ~~판2 같은 자리~~
STACK_X_CUT = 3.5
SHT_X0, SHT_Y0 = 3.1, 30.0
BRK_X1 = SEN_X0 - BRK_GAP                    # 보드 뒷면 X 23.2 (SEN68 쪽)
BRK_X0, BRK_Y0 = BRK_X1 - BRK_T, 28.5        # 부품 끝 X 17.3 (SHT45 위로 걸침), 아래 끝 Y → 위 끝 53.9 ≤ 55 (QT① 플러그 ↔ ZE07 캔)
BRK_PCB_X = BRK_X1 - PCB_T                   # 보드 부품면 X 21.6
BRK_Y_MAX = 55.0                             # 보드 위 끝 한계
# ~~AMS_Y0 (AMS1117 눕혀 테이프)~~ → 세워서 전원 레인에 꽂음 (AMS_ST)
# 1000µF 2개 (2026-12-05): 띠 왼쪽에 세로로 눕힘 (길이 17.5가 Y), 아래 = 5V · 위 = 3.3V (AMS 출력). 다리는 둘 사이 틈으로 나와 띠 뒤 해당 단에 납땜
# ~~470µF 4개 띠 왼쪽 가로 (아래부터 3.3V·3.3V·5V·5V)~~
# 2026-12-12 사용자 (그림 12 오른쪽 안, 13 C안): 레인 위·아래에 가로로 눕힘 (길이 17.5가 X), 아래 = 5V · 위 = 3.3V, 오른쪽 끝 = AMS 왼쪽 − 0.5.
# 다리는 왼쪽 끝에서 나와 캡 ↔ 레인 틈으로 띠 뒤 해당 단에 납땜 (열수축). ~~띠 왼쪽 세로 X 0.75~11.05, Y 37.3~74.5~~
CAP_X0 = AMS_ST[0] + 0.1                      # 28.6. 사진에서 X 약 29~42, Y 약 66~75 → 모듈 바로 위에 가로로 누움
CAP_GAP = 0.3                                 # 모듈 위 끝과 캡 사이 3) (바로 옆에 붙음)
CAPS_P1 = [(CAP_X0, CAP_X0 + CAP_LEN, AMS_ST[3] + CAP_GAP, AMS_ST[3] + CAP_GAP + CAP_D, "3.3V")]
# 격벽 (2026-12-12 사용자 "레인 좌측으로 남은 공간은 격벽을 세워서 선만 지나다닐 수 있도록"): 3T, 길이 = 레인 + 캡 지름, 가운데 = 레인 가운데,
# 캡 왼쪽 끝 − 0.5에 판1에 접착. 앞으로 = TFT 핀 끝 + 0.5까지 (패널 어셈블리를 넣을 때 걸림 탭이 노치에 들어가면 핀 아래를 지나야, bundle_pin_check)
# → 지지판 뒤까지 남는 틈 3.2. 왼쪽 선 통로 X 0~12.5 (~~8.5~~, 사용자 C안). 조각 2장 (여분 1)을 원판에
# 2026-12-12 사용자 "위 아래로 좀 더 길게 해줘 는 격벽의 길이를 늘려달라는 이야기이고, 아래는 하지 않고 위로만": 아래 끝은 (레인 + 캡 지름) 규칙 자리
# 그대로, 위 끝 = 위 컷아웃 76 − 0.5 (3.3V 캡 위 끝과 같음). 높이 (앞으로) = 지지판 뒤까지 1 여유 (사용자 "원래의 1mm 여유", ~~13.4~~ ~~12.2~~).
# ~~넣는 길: 걸림 탭 길이만큼 들린 채 핀 아래를 지나야 하므로 그 높이 위쪽은 앞 끝 = 핀 끝 + 0.5로 낮춤 (계단, 14.2/12.4)~~
# 2026-12-12 사용자 "우측처럼 해줘. 선은 내가 정리할게.": 높이 전체 = 핀 끝 + 0.5까지 12.4 (계단 없음, 지지판 뒤 2.8). 지지판 1 여유 규칙 폐기
_wl = (CUT_LANE_Y[1] - CUT_LANE_Y[0]) + CUT_CAP_D
# 2026-12-13 사용자 "B 안으로 하고 대칭형은 유지": 위 끝을 내려 위 탭 슬롯 ↔ 위 컷아웃 (Y 76) 실제 살 ≥ MIN_RIB
# (슬롯 끝 SEAT_OVER − 공구 한 번 커짐/2, 살 검사 손실 = 구멍 POCKET_GROW/2 + 바깥선 OUT_SHRINK). ~~위 끝 76 − 0.5 = 75.5 (3.3V 캡 위 끝과 같음)~~
_wall_top = math.floor((P12_NOTCH[2] - MIN_RIB - POCKET_GROW / 2 - OUT_SHRINK - (SEAT_OVER - PASS_GROW / 2)) * 10 + 1e-6) / 10   # 73.6 (~~73.5~~ POCKET_GROW 0.4)
WALL_R = (CUT_CAP_X0 - 0.5 - TP, CUT_CAP_X0 - 0.5, (CUT_LANE_Y[0] + CUT_LANE_Y[1]) / 2 - _wl / 2, _wall_top)
WALL_LEN = WALL_R[3] - WALL_R[2]
WALL_H = round(23.8 - (Z_PIN_B + 0.5), 3)   # 12.4 = 판1 앞면 23.8 (Z_P1_HOLD) − (핀 끝 + 0.5). ~~14.2 (지지판 뒤 1 여유) + 위 계단 12.4~~
WALL_N = 2
# 격벽 고정 (2026-12-13 사용자 "격벽에 판 1 탭/슬롯을 넣어줘 … 어디에 어떻게 껴야한다는거는 정해져있어야 가져다 꽂지",
# "차라리 ㄷ 자 모양으로 … 너무 모서리가 많아서"): 격벽 아래 변 (판1 쪽) 양 끝에 탭 (폭 WALL_TAB_W, 길이 = 판 두께 → 판1 뒷면과 평평),
# 가운데만 깊이 TP 오목 (ㄷ자, 오목 모서리 2 = 도그본 2). 대칭이라 뒤집어 끼워도 같음.
# 판1 슬롯 2개 모두 닫힌 슬롯 (공구 한 번 폭, 양 끝 SEAT_OVER, 도그본 없음). 2026-12-13 B안: 격벽 위 끝을 내려 위 슬롯 ↔ 위 컷아웃 살 확보
# (~~위 슬롯을 컷아웃과 이어 열린 홈, 09f7601~~, ~~위 탭을 안쪽으로 (도그본 3)~~)
WALL_TAB_W = 8.0
WALL_TABS = ((WALL_R[2], WALL_R[2] + WALL_TAB_W), (WALL_R[3] - WALL_TAB_W, WALL_R[3]))   # 탭 Y (아래 · 위)
WALL_SLOT_X = cut_span(WALL_R[0], WALL_R[1])                                             # 판1 슬롯 자를 선 X (폭 cut_w(3) = 공구 한 번)
WALL_SLOT_B = seat_span(*WALL_TABS[0], WALL_SLOT_X[1] - WALL_SLOT_X[0])                  # 아래 닫힌 슬롯 Y
WALL_SLOT_T = seat_span(*WALL_TABS[1], WALL_SLOT_X[1] - WALL_SLOT_X[0])                  # 위 닫힌 슬롯 Y
assert P12_NOTCH[0] < WALL_SLOT_X[0] and WALL_SLOT_X[1] < P12_NOTCH[1] and WALL_R[3] < P12_NOTCH[2]
DIV_R = (AMS_ST[0] + 1.0, AMS_ST[0] + 1.0 + DIV[1], AMS_ST[2] + 1.0, AMS_ST[2] + 1.0 + DIV[0])   # 예정 자리: 모듈·470µF의 앞쪽 (지지판 쪽)
DIV_Z = (AMS_ST_Z[1] + 0.3, AMS_ST_Z[1] + 0.3 + DIV[2])   # 판1에서 9.6~12.4. ~~AMS 위 X 34~44 · Y 70.35~75.35~~
# SCD41 판2 왼쪽 아래 (2026-12-04 사용자 제안: 판3 → 판2), 덮개가 판3 쪽. 2026-12-05 사용자 "SCD41을 세로로 세워줄래? 선이 최대한 가깝게":
# 세로 (긴 변 22.2가 Y), 센서(덮개)는 아래 끝, 4핀은 위 끝 = 판3 SHT45 쪽. 판3 □10 창은 옆벽(경첩 2 쪽 판 가장자리) 쪽으로 붙이고
# 창 ↔ 판 가장자리 살 SCD_WIN_RIB (사용자 "2mm 정도 띄워줘") → 센서 중심 X = 가장자리 + 살 + 창/2, 보드는 센서 중심에 맞춤
SCD_WIN_RIB = 2.0
SCD_FW, SCD_FH = SCD_W, SCD_L             # 정면 폭 × 높이 (세로)
SCD_X0 = CLR_SIDE + SCD_WIN_RIB + 10.0 / 2 - SCD_FW / 2   # = 0.5 (□10 창 가운데 = 센서)
# SCD41 받침 (2026-12-05 사용자 "SCD41을 판3 방향으로 높이기 위한 받침"): 포맥스 조각 (3T, ~~2T~~) RISER_N장을 접착제로 겹친 블록
# (docs/parts/scd41_riser). 판2 ─ 테이프 ─ 받침 ─ 테이프 ─ SCD41 → 덮개 ↔ 판3 틈 14.45 → 약 1.45 (공기 길은 남김 3))
RISER_L, RISER_W, RISER_N = 16.0, 12.0, 4    # Y(SCD41 길이 방향) × X, 조각 수 (docs/parts/scd41_riser와 같게). 3T × 4 = 12 (~~2T × 6~~ 2026-12-09)
RISER_H = RISER_N * TP                        # 12 (접착제 두께 0 가정 3))
SCD_H = TAPE_T + RISER_H + TAPE_T + SCD_T     # 판2 위 SCD41 덮개 윗면 21.85
SCD_Y0 = 1.0                              # 센서 아래 끝 → 바닥 통기구 쪽 (~~가로 X 1~23.2, Y 1~14.2~~)
                                          # 바닥 통기구로 들어온 바깥 공기를 먼저 받음, 판1 열원(ESP-32S 모듈 오른쪽·AMS1117 위)과 먼 쪽
# ZE07 정면 X 자리 (2026-12-04 사용자): "center" = 판 폭 가운데 (기본, 뚜껑·바닥 통기구 공기 길이 캔 양옆으로 고르게),
# "edge" = 펼친 그림 판2 오른쪽 끝 = 정면 X 작은 쪽 (통기구를 한쪽으로 막음), "hole" = 정면 오른쪽 끝 (선 홈 − 0.3), "wall" = edge + 살 2 (지금)
# ~~"center" 판 가운데 = 통기 길 고르게 (2026-12-04)~~ → 2026-12-05 사용자 "ZE07도 선 따냄 반대편 벽으로 붙여줘 … SEN68 쪽에 공간":
# "wall" = 선 따냄 반대쪽 (정면 X 작은 쪽 = 경첩 2·왼쪽 옆벽 쪽) 가장자리에서 ZE_EDGE_RIB 띄움
ZE_EDGE_RIB = 2.0
# 2026-12-05 사용자 "ZE07은 위로 올려줘. 그리고 판2에서 살짝 좌측으로": 펼친 그림(판2 거울) 왼쪽 = 정면 X 큰 쪽 (선 따냄 쪽) → ZE_SHIFT,
# 위로 = ZE_Y0 57.5 → 59.5 (QT② 플러그 입구 앞 여유 5가 캔에 안 닿게)
ZE_SHIFT = 11.2   # ~~2.5~~ → 11.2 (2026-12-12: ZE07을 SEN68 위 끝까지 내리면 캔 Ø20이 QT② 플러그 (X 9.4~15.4) 위 → 캔 왼쪽 끝이 플러그 오른쪽 + 0.5가 되게 정면 X 큰 쪽 (테이프 힌지 1·선 컷아웃 쪽)으로)
ZE_POS = "wall"
ZE_X0 = {"center": (CLR_SIDE + IW - CLR_SIDE) / 2 - ZE_L / 2, "edge": 1.0, "wall": CLR_SIDE + ZE_EDGE_RIB + ZE_SHIFT,
         "hole": HOLE_XC - HOLE_W / 2 - 0.3 - ZE_L}[ZE_POS]
# ~~57.5~~ (2026-12-05 위로 2, QT② 플러그). 2026-12-12 점퍼 안 B: 위 컷아웃 76 아래로 넣으려면 6.4 내려야 하나 판3 SEN68·SHT45 스택·QT② 플러그와
# 겹침 → 사용자 결정 (그림 10): SEN68 위 끝까지만 내리고 (~~59.5~~ → 56.2) 위 컷아웃으로 나오는 PCB 2.6·핀 1개는 굽혀 정리
ZE_UP = 3.0   # 2026-12-25 사용자 "폴드 판에서 ZE07을 배치해보니, 좀 더 위로 올려야겠더라" → "3mm 올리기" (v3, v2 주문본은 0)
ZE_Y0 = SEN_Y0 + SEN_L + ZE_UP   # 59.2 = SEN68 위 끝 + 3 (~~56.2~~). 2026-12-12 사용자 "ZE07-CO는 SEN68 에 닿을 만큼만 내리자": SEN68 위 끝 56.2 (~~59.5~~). 핀·선은 굽혀 정리 (사용자)
# 90° 돌림 (2026-12-04 사용자): 25.4 (길이)가 X, 22.4 (폭)이 Y
PARTS = [
    ("P1", MCU, MCU_X0, MCU_X0 + MCU_L, MCU_Y0, MCU_Y0 + MCU_W, TAPE_T + MCU_T, "NodeMCU-32S", ""),
] + [("P1", PWR, x0, x1, y0, y1, CAP_Z[1], f"{CAP_UF}µF {nm}", "") for (x0, x1, y0, y1, nm) in CAPS_P1] + [
    ("P1", BRD, LANE_STRIP_X, LANE_ENT_X, *LANE_YR["레인"], LANE_TAPE_T + LANE_STACK_H, "레인 브레드보드", " 3)"),
    ("P1", "#ffb300", WALL_R[0], WALL_R[1], WALL_R[2], WALL_R[3], WALL_H, "격벽", ""),
    ("P1", PWR, *AMS_ST, AMS_ST_Z[1], "AMS1117 (세움)", ""),
    ("P3", SEN, SEN_X0, SEN_X0 + SEN_W, SEN_Y0, SEN_Y0 + SEN_L, TAPE_T + SEN_H, "SEN68", ""),   # 면 A(팬·Ø6·□7)를 판3에 양면 테이프 (2026-12-04 사용자)
    ("P2", SEN, ZE_X0, ZE_X0 + ZE_L, ZE_Y0, ZE_Y0 + ZE_W, ZE_H, "ZE07-CO", " 4)"),
    ("P2", SEN, SCD_X0, SCD_X0 + SCD_FW, SCD_Y0, SCD_Y0 + SCD_FH, SCD_H, "SCD41", ""),   # 받침 위 (RISER)
    ("P3", SEN, SHT_X0, SHT_X0 + SHT_W, SHT_Y0, SHT_Y0 + SHT_L, TAPE_T + SHT_T, "SHT45", ""),
    ("P3", BRD, BRK_X0, BRK_X1, BRK_Y0, BRK_Y0 + BRK_L, BRK_TOP, "SEN6x 브레이크아웃", " 3)"),   # SEN68 옆면에 세움 (판3에서 BRK_ZB~BRK_TOP)

]
def ze_xy(x, yb):
    """ZE07 데이터시트 (x = 긴 변 방향, 1번 핀 쪽 0 / yb = 아래 변에서) → 정면 (X, Y). 캔 면이 판3을 봄.
    초안 5의 세로 배치 (X = X0 + yb, Y = Y0 + x)를 90° 돌린 것 (뒤집힘 없음)."""
    return ZE_X0 + x, ZE_Y0 + ZE_W - yb


# ZE07 핀 (정면 X, Y): 1~5 = 1번 핀 쪽 줄, 6~15 = 반대쪽 줄 (돌린 뒤 둘 다 세로 줄)
ZE_PINS = ([(n + 1, *ze_xy(ZE_PIN_EDGE, ZE_CAN_YB - n * ZE_PITCH)) for n in range(5)]
           + [(n + 6, *ze_xy(ZE_L - ZE_PIN_EDGE, ZE_PIN6_YB + n * ZE_PITCH)) for n in range(10)])


P1_CUTS = []   # 판1 따냄 없음 (2026-12-04 사용자: ZE07은 판2에 박고 캔 쪽에서 선 납땜)
# 쓰는 핀 (매뉴얼 Fig2): 8 TXD, 14 GND, 15 Vin → 모두 6~15 줄 (오른쪽 세로 줄).
# 선은 PCB 캔 쪽 면(판3 쪽)의 핀 땜 자리에 납땜 → 판2–판3 사이에서 오른쪽 선 홈으로 → 판1 앞: Vin·GND → 전원 레인 (듀폰), TXD → IO16
ZE_USE = {8: "TXD", 14: "GND", 15: "Vin"}
_uys = [y for n, _x, y in ZE_PINS if n in ZE_USE]
_ux = ZE_PINS[5][1]
_zr = min(max(min(_uys) - 1.1, HOLE_Y[0] + 1.0), HOLE_Y[1] - 1.0)   # 선 홈으로 가는 높이 (따냄 Y 안, ~~61.0~~)
ZE_WIRE_P2 = [(_ux, max(_uys)), (_ux, min(_uys)), (_ux, _zr), (HOLE_XC, _zr)]   # 캔 쪽 (판2–판3 사이): 핀 땜 자리 → 선 홈
ZE_WIRE_W = 2.5                               # 선 3가닥 묶음 폭 3)
# ~~AMSM_PADS·AMS_MOD (핀헤더 뗀 패드, 눕혀 테이프)~~ → 세워서 전원 레인에 꽂음 (AMS_ST, 2026-12-05)
# 판1 비움: ESP-32S 안테나 위 (금속·배선 없음)
KEEP = [("P1", IW - CLR_SIDE - 12.75, IW - CLR_SIDE, MCU_Y0 + MCU_W, MCU_Y0 + MCU_W + 10.0, "안테나 위")]
# 판3 창 (원: ("c", X, Y, 지름, 이름, 각주) / 사각: ("r", X0, X1, Y0, Y1, 이름, 각주))
# SEN68 면 A는 판3을 봄. 위아래 뒤집음 (2026-12-04 사용자, 면 A는 그대로 판3 쪽 = 판 안에서 180° 돌림):
# 데이터시트 (x = 길이, □7·Ø6 쪽 0 / y = 폭) → X = X0 + y, Y = Y1 − x. (초안 5 처음: X = X1 − y, Y = Y0 + x)


SEN_FLIP = False   # True = 위아래 뒤집음 (사용자 요청 2026-12-04), False = 초안 5 처음 방향.
                   # 플러그가 몸체 안 → 케이블은 Ø6 쪽 긴 변 옆으로 나옴. 뒤집으면 그 변이 오른쪽 옆벽 쪽 (틈 1.2, 꺾을 자리 없음,
                   # 경첩 1 가장자리 ↔ 옆벽 0.1라 판1로도 못 감) → 처음 방향: 왼쪽 브레이크아웃 쪽 틈 3.3 (~~2.9~~)으로 바로 꽂음


def sen_xy(x, y):
    if SEN_FLIP:
        return SEN_X0 + y, SEN_Y0 + SEN_L - x
    return SEN_X0 + SEN_W - y, SEN_Y0 + x


def sen_rect(x0, x1, y0, y1, m=0.0):
    (a, b), (c, d) = sen_xy(x0, y0), sen_xy(x1, y1)
    return min(a, c) - m, max(a, c) + m, min(b, d) - m, max(b, d) + m


# 커넥터 = 면 B, 플러그는 몸체 안에 들어감 (실물 확인) → 판2 따냄 없음, 면 B를 판2에 평평하게 테이프.
# 케이블은 Ø6 쪽 긴 변 (y = 25.6) 옆으로 꺾여 나옴 4) → 그 옆 틈이 CABLE_BEND 이상이어야
SEN_CONN_R = sen_rect(SEN_CONN[0], SEN_CONN[2], SEN_CONN[1], SEN_CONN[3])
SEN_CABLE_X = sen_xy(0.0, SEN_W)[0]          # 케이블이 나오는 긴 변의 정면 X (처음 방향 24.2 = 브레이크아웃 쪽, 뒤집음 49.8 = 옆벽 쪽)
SEN_CABLE_RIGHT = SEN_CABLE_X > SEN_X0 + SEN_W / 2
SEN_CABLE_Y = (SEN_CONN_R[2] + SEN_CONN_R[3]) / 2
P2_CUTS = []
# 2026-12-05 판2 재배치 (사용자 "판2 부품 재배치"): 판2에는 ZE07·SCD41만. SCD41은 자리(왼쪽 아래, 바닥 통기구 쪽) 그대로
# ~~가로 180° 돌림 (4핀 왼쪽)~~ → 2026-12-05 세로 (위 SCD_X0 설명). 센서 중심 Y 7.6은 NodeMCU(Y 11~37) 아래
SCD_C = (SCD_X0 + SCD_FW / 2, SCD_Y0 + SCD_S_EDGE)          # 센서 (아래 끝) 3)
SCD_HDR = (SCD_X0 + SCD_FW / 2, SCD_Y0 + SCD_FH - 2.5)      # 4핀 헤더 (2.54, 위 짧은 변 = 스택 핀 줄 쪽) 3)
RISER_R = (SCD_C[0] - RISER_W / 2, SCD_C[0] + RISER_W / 2, SCD_Y0 + 0.6, SCD_Y0 + 0.6 + RISER_L)   # 정면 X0, X1, Y0, Y1 (4핀 쪽 끝 비움)
SHT_C = (SHT_X0 + SHT_W / 2, SHT_Y0 + SHT_L / 2)
ZE_C = ze_xy(ZE_CAN_X, ZE_CAN_YB)                          # 캔 중심 (판3 창)
SEN_SQ_NAME = f"□{SEN_SQ[2] - SEN_SQ[0] + WIN_EXTRA:g}"
SEN_WIN_TXT = f"팬 Ø{SEN_FAN[0] + WIN_EXTRA:g}·Ø{SEN_CIRC[0] + WIN_EXTRA:g}·{SEN_SQ_NAME}"
WINDOWS = [
    ("c", *sen_xy(SEN_FAN[1], SEN_FAN[2]), SEN_FAN[0] + WIN_EXTRA, f"SEN68 팬 Ø{SEN_FAN[0] + WIN_EXTRA:g}", ""),
    ("c", *sen_xy(SEN_CIRC[1], SEN_CIRC[2]), SEN_CIRC[0] + WIN_EXTRA, f"Ø{SEN_CIRC[0] + WIN_EXTRA:g}", ""),
    ("r", *sen_rect(SEN_SQ[0], SEN_SQ[2], SEN_SQ[1], SEN_SQ[3], WIN_EXTRA / 2), SEN_SQ_NAME, ""),
    ("c", ZE_C[0], ZE_C[1], ZE_GAS_WIN, f"ZE07 Ø{ZE_GAS_WIN:g}", " 3)"),
]
# SHT45 판3 사각 구멍 (2026-12-04 사용자 "넉넉히 사각 구멍"): 칩 중심, ㄷ자 홈 바깥 4.6 × 4.4를 다 덮고 둘레 여유 ≥ 1.2 → 7 × 7.
# 핀 줄(칩 중심에서 5.51)·QT 외형(짧은 변 4.25, 안 씀)과 안 겹치고, 양옆에 테이프 붙일 PCB 면(≈9 폭)이 남음
SHT_WIN = 7.0   # 2026-12-05 사용자: 그대로 (보드 공기구멍 약 5.5 실측 + 여유)
SHT_CUT_X = STACK_X_CUT + SHT_W / 2   # 구멍 중심 X 12.39 (판 절단 모양, 스택을 옮겨도 그대로)
SHT_SLOT = [("r", SHT_CUT_X - SHT_WIN / 2, SHT_CUT_X + SHT_WIN / 2, SHT_C[1] - SHT_WIN / 2, SHT_C[1] + SHT_WIN / 2, f"SHT45 □{SHT_WIN:g}", "")]
WINDOWS += SHT_SLOT
# 판3 SCD41 사각 구멍 (2026-12-04 사용자): 센서 중심 기준, 덮개(아래 8.5 → 위 7.8)를 다 덮고 둘레 여유 → 10 × 10.
# SCD41은 판2에 있고 덮개 윗면 ↔ 판3 틈이 있어 구멍은 바깥 공기 길 (예전 "판3 SCD41 창 없앰"을 되돌림)
SCD_WIN = 10.0  # 2026-12-05 사용자: 그대로
WINDOWS.append(("r", SCD_C[0] - SCD_WIN / 2, SCD_C[0] + SCD_WIN / 2, SCD_C[1] - SCD_WIN / 2, SCD_C[1] + SCD_WIN / 2, f"SCD41 □{SCD_WIN:g}", ""))
OWN_WIN = {f"SHT45 □{SHT_WIN:g}": "SHT45", f"SEN68 팬 Ø{SEN_FAN[0] + WIN_EXTRA:g}": "SEN68", f"Ø{SEN_CIRC[0] + WIN_EXTRA:g}": "SEN68", SEN_SQ_NAME: "SEN68"}   # 센서 자기 창 (부품이 창 위에 붙음)
# 보드 좌표 (부품면에서 봄: x = 긴 변 25.4 방향, y = GH 쪽 긴 변(y = 0)에서, 핀 줄 y 15.24, VIN이 x 작은 쪽) → 정면 (앞에서 봄).
# SHT45는 부품면이 판2 쪽 (~~스택: 브레이크아웃도 같은 방향~~, 2026-12-25 브레이크아웃은 세움). 2026-12-05 사용자 "경첩 방향으로 선이 나가도록 … JST-GH 핀도 SEN68 방향으로"
# → 판 안에서 180° 돌림 (뒤집지 않음): 핀 줄(y 15.24)이 왼쪽 = 경첩 2 쪽, GH 긴 변(y = 0)이 오른쪽 = SEN68 쪽, VIN이 위.
# (~~X = X0 + y, Y = Y0 + x: 핀 줄이 SEN68 쪽, GH가 왼쪽 옆벽 쪽~~)
STACK_ROT = 180


def sht_xy(x0, y0, x, y):
    if STACK_ROT == 180:
        return x0 + SHT_W - y, y0 + SHT_L - x
    return x0 + y, y0 + x


SHT_PINS = [(n, *sht_xy(SHT_X0, SHT_Y0, SHT_L / 2 + (i - 2) * 2.54, HDR_Y)) for i, n in enumerate(HDR_NAMES)]
SHT_HOLES = [sht_xy(SHT_X0, SHT_Y0, a, b) for a in (SHT_HOLE_E, SHT_L - SHT_HOLE_E) for b in (SHT_HOLE_E, SHT_W - SHT_HOLE_E)]
# ~~SCD41 4선은 스택 핀 줄에 납땜 (QT 안 씀)~~ → 2026-12-05 사용자 "되도록이면 STEMMA QT 핀을 활용": QT 케이블 2개 (아래)
# 판 사이 선은 경첩 테이프 구간 안으로 건넘 (2026-12-05 사용자 "판2-3 간에 선은 경첩을 통해서 이동"). 경첩 2 테이프 Y 30~56은
# 그대로 (아래로 늘리면 판2 SCD41 보드 X 0.5와 테이프 폭 2.5가 겹침)
BRK_GH_XY = ((BRK_X0 + BRK_PCB_X) / 2, BRK_Y0 + BRK_L / 2)   # GH 가운데 (정면). 입구가 판2를 봄
GH_BOX = (BRK_X0, BRK_PCB_X, BRK_GH_XY[1] - GH_W / 2, BRK_GH_XY[1] + GH_W / 2)   # GH 플러그 + 선 (정면 X0, X1, Y0, Y1). 깊이 = 보드 윗변 BRK_TOP ~ 판2
# STEMMA QT (2026-12-05 사용자 "되도록이면 STEMMA QT 핀을 활용"): 두 보드 모두 짧은 변 양쪽 가운데에 1개씩, 입구가 바깥 변을 봄 (Adafruit 안내서·사진) → 정면 위·아래.
# 사용자 2026-12-26 "케이블 연결은 원래는 모두 3.3V 레인으로 보내려했는데, 선이 너무 많아서 정리했어." → 확정. 손으로 만든 측정기 사진대로: 레인 ─ QT① ─ SEN6x 보드 위, 레인 ─ QT② ─ SHT45 위, SHT45 아래 ─ QT③ ─ SCD41. SEN6x 보드 아래 QT는 빔
# (~~2026-12-25 한 줄: 레인 ─ QT② ─ SHT45 ─ QT③ ─ SEN6x 보드 ─ QT① ─ SCD41~~). 전기적으로는 같은 I2C 버스·같은 3.3V
QT_W, QT_D, QT_IN = 6.0, 4.95, 0.7           # QT 커넥터 몸통 (변 방향 × 안쪽), 짧은 변 ↔ 입구 (공식 STEP 2026-12-29, ~~7.0 × 4.25, 변에 붙음~~)
QT_PLUG_L, QT_PLUG_W, QT_PLUG_H = 5.0, 6.0, 3.0   # 꽂을 플러그 + 곧은 선 (보드 변 밖 여유, 입구가 0.7 안쪽이어도 그대로) 3), 폭·높이 3)
QT_SHT_X = SHT_X0 + SHT_W / 2                     # SHT45 QT 가운데 X (눕힘, 부품면 = 판3에서 2.6)
QT_SHT_Z = (TAPE_T + PCB_T, TAPE_T + PCB_T + QT_PLUG_H)
QT_BRK_X = BRK_PCB_X - QT_PLUG_H / 2              # SEN6x 보드 QT 가운데 X (세움, 부품면이 왼쪽)
QT_BRK_Z = (BRK_ZB + BRK_W / 2 - QT_PLUG_W / 2, BRK_ZB + BRK_W / 2 + QT_PLUG_W / 2)
SHT_Y1, BRK_Y1 = SHT_Y0 + SHT_L, BRK_Y0 + BRK_L


def _qt(xc, w, h_body, y, up):   # 커넥터 몸통·플러그 (정면 X0, X1, Y0, Y1)
    a, b = (y - QT_IN - QT_D, y - QT_IN) if up else (y + QT_IN, y + QT_IN + QT_D)
    c, d = (y - QT_IN, y + QT_PLUG_L) if up else (y - QT_PLUG_L, y + QT_IN)
    return (xc - h_body / 2, xc + h_body / 2, a, b), (xc - w / 2, xc + w / 2, c, d)


QT1_BODY, QT1_PLUG = _qt(QT_BRK_X, QT_PLUG_H, QT_PLUG_H, BRK_Y1, True)       # SEN6x 보드 위 → 레인
QT2_BODY, QT2_PLUG = _qt(QT_SHT_X, QT_PLUG_W, QT_W, SHT_Y1, True)            # SHT45 위 → 레인 (경로는 v2와 같음)
QT3A_BODY, QT3A_PLUG = _qt(QT_SHT_X, QT_PLUG_W, QT_W, SHT_Y0, False)         # SHT45 아래 → SCD41
QT_EMPTY_BODY = _qt(QT_BRK_X, QT_PLUG_H, QT_PLUG_H, BRK_Y0, False)[0]        # SEN6x 보드 아래: 빔 (~~QT③ 다른 끝~~)
QT_PLUGS = [("QT①", QT1_BODY, QT1_PLUG, QT_BRK_Z), ("QT②", QT2_BODY, QT2_PLUG, QT_SHT_Z),
            ("QT③", QT3A_BODY, QT3A_PLUG, QT_SHT_Z)]
QT_SIDE = 1.6                                     # 케이블이 판3 가장자리(경첩 2) 쪽에서 오르내리는 X (SHT45 왼쪽 변 3.1 바깥)
QT1_SIDE = 2.9                                    # QT①이 내려오는 X (QT② 안쪽, SHT45 위로 떠서 지나감)
QT1_CROSS_Y = 52.0                                # 경첩 2 건너는 Y (테이프 구간 안, QT② 아래라 안 엇갈림). ~~31~~
QT2_CROSS_Y = TAPE2_Y[1] - 2.0
QT3_CROSS_Y = TAPE2_Y[0] + 2.0                    # SHT45 아래 → SCD41 (사진은 테이프 없이 바로 건넘, 도면은 테이프 구간 안)
QT1_SLIT_Y = 59.6                                 # QT② 위로 나란히: ZE07 PCB 아래 (막대로 3.45 떠 있음), 핀 (Y 61.8~)보다 아래
QT1_FAN = (48.6, QT1_SLIT_Y)
QT2_SLIT_Y = 57.3                                 # 판2 SEN68 그림자 위 끝 ~ ZE07 캔 아래 끝 사이 → 경첩 1 따냄
QT2_FAN = (48.6, QT2_SLIT_Y)                      # (~~46.5~~ 2026-12-12 C안: 하우징 끝 47 오른쪽, 선 컷아웃 안) 판1 레인 오른쪽: 케이블 끝 (듀폰 4가닥 → 레인 칸에 꽂음)
# 케이블 중심선 (정면 좌표, 판별). 플러그 = 첫 구간
_q1y = BRK_Y1 + QT_PLUG_L + 0.4                   # 59.3: ZE07 캔 아래 끝보다 아래
QT1_ROUTE = [("P3", [(QT_BRK_X, BRK_Y1), (QT_BRK_X, _q1y), (QT1_SIDE, _q1y), (QT1_SIDE, QT1_CROSS_Y), (CLR_SIDE, QT1_CROSS_Y)]),
             ("P2", [(CLR_SIDE, QT1_CROSS_Y), (2.4, QT1_CROSS_Y), (2.4, QT1_SLIT_Y), (HOLE_XC, QT1_SLIT_Y)]),
             ("P1", [(HOLE_XC, QT1_SLIT_Y), QT1_FAN])]
QT2_ROUTE = [("P3", [(QT_SHT_X, SHT_Y1), (QT_SHT_X, SHT_Y1 + QT_PLUG_L + 1.2), (QT_SIDE, SHT_Y1 + QT_PLUG_L + 1.2), (QT_SIDE, QT2_CROSS_Y), (CLR_SIDE, QT2_CROSS_Y)]),
             ("P2", [(CLR_SIDE, QT2_CROSS_Y), (1.0, QT2_CROSS_Y), (1.0, QT2_SLIT_Y), (HOLE_XC, QT2_SLIT_Y)]),
             ("P1", [(HOLE_XC, QT2_SLIT_Y), QT2_FAN])]
QT3_ROUTE = [("P3", [(QT_SHT_X, SHT_Y0), (QT_SHT_X, SHT_Y0 - QT_PLUG_L - 0.4), (QT_SIDE, SHT_Y0 - QT_PLUG_L - 0.4), (QT_SIDE, QT3_CROSS_Y), (CLR_SIDE, QT3_CROSS_Y)]),
             ("P2", [(CLR_SIDE, QT3_CROSS_Y), (SCD_HDR[0], QT3_CROSS_Y), (SCD_HDR[0], SCD_Y0 + SCD_FH + 0.8)])]
QT_RISE = {"QT①": sum(QT_BRK_Z) / 2, "QT②": sum(QT_SHT_Z) / 2, "QT③": sum(QT_SHT_Z) / 2}   # 플러그 높이 (판3에서)
# ~~QT_STD = (50, 100, 150, 200, 300) 경로 + 15 %로 규격 고르기~~ → 2026-12-05 사용자: 둘 다 "STEMMA QT 암 - 점퍼핀 수" (QT-QT 안 씀), 길이 ~~100~~ → 200mm (사용자 정정 2026-12-05). 남는 길이: QT① 잘라 냄, QT② 묶어 정리.
# 2026-12-26 사진대로: QT①·② 점퍼 핀을 레인에 꽂음, QT③ 한쪽 끝을 잘라 SCD41에 납땜. QT③ 케이블 종류는 확인 필요 (구매 기록의 암-점퍼는 2개) → 200으로 검사
QT_FIXED = 200
QT_MARGIN = 1.15


# ---- 남는 선 자리 (2026-12-26 사용자 사진) ----
GH_N = 6                                          # SEN68 케이블 가닥 수
CLOTH_T = 0.3                                     # 묶는 천 테이프 두께 3) (힌지 테이프와 같다고 봄)
GH_SLACK = (15.5, SEN_X0 - 1.0, 4.0, 27.0, 3.0, 20.3)   # SEN68 남는 선 예비 자리 (기본은 몸체에 감음): SEN6x 보드 아래, 정면 X0, X1, Y0, Y1, 판3에서 깊이 D0, D1 (SEN68 옆면 홈과 1, 바닥과 4 띄움)
COIL_N = (3, 3)                                   # ZE07 캔 둘레 선 다발: 옆으로 줄 수 × 높이 줄 수 (QT①·② 8가닥 = 1바퀴)


def qt_len(route, z_rise, fixed=QT_FIXED):
    """케이블 길이: 펼친 경로 + 테이프 힌지 클리어런스 (판2–판3 GAP2, 판1–판2 GAP1) + 플러그 높이에서 판으로 내려옴. → (경로, 필요(+15 %), 규격)"""
    L = sum(math.hypot(b[0] - a[0], b[1] - a[1]) for _k, q in route for a, b in zip(q, q[1:]))
    L += sum(GAP2 if {a[0], b[0]} == {"P2", "P3"} else GAP1 for a, b in zip(route, route[1:])) + z_rise
    need = L * QT_MARGIN
    return L, need, (fixed if need <= fixed else None)


# ================================================================ 깊이 쌓기 (Z)
def floats_over_tape(p):
    """판 면에서 떠 있는 부품 (레인 소켓에 꽂혀 세운 AMS1117: 아래 끝 Z AMS_ST_Z[0])이 테이프 힌지 테이프 {HINGE_TAPE_T} 위를 지나는지."""
    return p[7] == "AMS1117 (세움)" and AMS_ST_Z[0] >= HINGE_TAPE_T + 0.2


def overlap(a, b, m=0.0):
    """a, b = (X0, X1, Y0, Y1). m만큼 넓혀서 겹치는지."""
    return a[0] < b[1] + m and b[0] < a[1] + m and a[2] < b[3] + m and b[2] < a[3] + m


# ================================================================ 자를 선 모양 (2026-12-05 제작성: 도그본·호·DXF)
# 경로 path = [(x, y, arc)]: arc = None (다음 꼭짓점까지 직선) 또는 (cx, cy, ccw) (다음 꼭짓점까지 그 중심의 호, ccw = 그 좌표계에서 반시계)
def stadium_dist(px, py, r4):
    """점 ↔ 장원형 (X0, X1, Y0, Y1, 양 끝 반원, 높이 = 지름) 바깥 거리."""
    x0, x1, y0, y1 = r4
    r, yc = (y1 - y0) / 2, (y0 + y1) / 2
    qx = min(max(px, x0 + r), x1 - r)
    return math.hypot(px - qx, py - yc) - r


def stadium_path(r4):
    x0, x1, y0, y1 = r4
    r, yc = (y1 - y0) / 2, (y0 + y1) / 2
    return [(x0 + r, y0, None), (x1 - r, y0, (x1 - r, yc, True)), (x1 - r, y1, None), (x0 + r, y1, (x0 + r, yc, True))]


def _sweep(x, y, nx, ny, a):
    cx, cy, ccw = a
    sw = math.atan2(ny - cy, nx - cx) - math.atan2(y - cy, x - cx)
    if ccw:
        while sw <= 1e-12:
            sw += 2 * math.pi
    else:
        while sw >= -1e-12:
            sw -= 2 * math.pi
    return sw


def path_flat(path, step_deg=10.0):
    """호를 짧은 선분으로 → 꼭짓점 목록 (그림·넓이·살 검사용)."""
    out, n = [], len(path)
    for i, (x, y, a) in enumerate(path):
        out.append((x, y))
        if a is not None:
            nx, ny = path[(i + 1) % n][:2]
            sw = _sweep(x, y, nx, ny, a)
            k = max(2, int(math.ceil(abs(sw) / math.radians(step_deg))))
            r, a0 = math.hypot(x - a[0], y - a[1]), math.atan2(y - a[1], x - a[0])
            out += [(a[0] + r * math.cos(a0 + sw * j / k), a[1] + r * math.sin(a0 + sw * j / k)) for j in range(1, k)]
    return out


def path_xf(path, f, refl):
    """좌표 변환 f (refl = 뒤집기 포함이면 호 방향을 바꿈)."""
    return [(*f(x, y), None if a is None else (*f(a[0], a[1]), a[2] != refl)) for x, y, a in path]


def _signed_area(pts):
    return sum(pts[i - 1][0] * pts[i][1] - pts[i][0] * pts[i - 1][1] for i in range(len(pts))) / 2


def _clean(pts):
    q = []
    for p in pts:
        if not q or math.hypot(p[0] - q[-1][0], p[1] - q[-1][1]) > 1e-9:
            q.append((p[0], p[1]))
    if len(q) > 1 and math.hypot(q[0][0] - q[-1][0], q[0][1] - q[-1][1]) <= 1e-9:
        q.pop()
    changed = True
    while changed:   # 한 줄 위 가운데 점 지움
        changed = False
        for i in range(len(q)):
            P, V, N = q[i - 1], q[i], q[(i + 1) % len(q)]
            if abs((V[0] - P[0]) * (N[1] - V[1]) - (V[1] - P[1]) * (N[0] - V[0])) < 1e-9 and \
                    (V[0] - P[0]) * (N[0] - V[0]) + (V[1] - P[1]) * (N[1] - V[1]) > 0:
                q.pop(i)
                changed = True
                break
    return q


DOGBONES = []   # (조각, 모서리 X, Y, 원 중심 X, Y) — 검사용


def dogbone_path(pts, hole=False, skip=None, R=None, tag=""):
    """꼭짓점 목록 → path. 재료가 진행 방향 왼쪽이 되게 맞춘 뒤 (바깥 반시계, 구멍 시계) 직각 오목 모서리마다 도그본:
    반지름 R 원의 중심을 모서리에서 빈 쪽 대각선으로 R만큼 → 원이 모서리 점을 지나 끼우는 판 모서리가 끝까지 들어감.
    모서리 사이 변이 2√2R보다 짧으면 (폭 2.2 노치·슬롯) 두 원이 겹침 → 두 원의 재료 쪽 교점에서 이음. skip(x, y) = 도그본 안 할 모서리."""
    R = DOGBONE_R if R is None else R
    q = _clean(pts)
    if (_signed_area(q) > 0) == hole:
        q = q[::-1]
    n, k = len(q), R * math.sqrt(2)
    unit = lambda dx, dy: (dx / math.hypot(dx, dy), dy / math.hypot(dx, dy))
    C = {}
    for i in range(n):
        P, V, N = q[i - 1], q[i], q[(i + 1) % n]
        a, b = unit(P[0] - V[0], P[1] - V[1]), unit(N[0] - V[0], N[1] - V[1])
        cross = (V[0] - P[0]) * (N[1] - V[1]) - (V[1] - P[1]) * (N[0] - V[0])
        if cross < -1e-9 and abs(a[0] * b[0] + a[1] * b[1]) < 1e-6 and not (skip and skip(*V)):
            C[i] = (V[0] + R * (a[0] + b[0]) / math.sqrt(2), V[1] + R * (a[1] + b[1]) / math.sqrt(2), a, b)
            DOGBONES.append((tag, V[0], V[1], C[i][0], C[i][1]))
    shared = set()   # i: 변 i → i+1 에서 두 원이 겹침
    for i in C:
        j = (i + 1) % n
        L = math.hypot(q[j][0] - q[i][0], q[j][1] - q[i][1])
        if j in C and L < 2 * k - 1e-9:
            shared.add(i)
        elif L < k - 1e-9 or ((i - 1) % n not in C and math.hypot(q[i][0] - q[i - 1][0], q[i][1] - q[i - 1][1]) < k - 1e-9):
            raise ValueError(f"{tag}: 도그본 자리 모자람 ({q[i]}, 변 {L:.2f} < {k:.2f})")
    out = []
    for i in range(n):
        V = q[i]
        if i not in C:
            out.append((V[0], V[1], None))
            continue
        cx, cy, a, b = C[i]
        if (i - 1) % n not in shared:
            out.append((V[0] + k * a[0], V[1] + k * a[1], (cx, cy, False)))
        if i in shared:
            j = (i + 1) % n
            dx, dy = C[j][0] - cx, C[j][1] - cy
            d = math.hypot(dx, dy)
            h = math.sqrt(max(0.0, R * R - (d / 2) ** 2))
            mx, my = cx + dx / 2, cy + dy / 2
            cand = [(mx - dy / d * h, my + dx / d * h), (mx + dy / d * h, my - dx / d * h)]
            ex, ey = unit(q[j][0] - V[0], q[j][1] - V[1])
            nx, ny = (cx - V[0]) - ((cx - V[0]) * ex + (cy - V[1]) * ey) * ex, (cy - V[1]) - ((cx - V[0]) * ex + (cy - V[1]) * ey) * ey
            ix, iy = min(cand, key=lambda p: (p[0] - V[0]) * nx + (p[1] - V[1]) * ny)   # 재료 쪽
            out.append((ix, iy, (C[j][0], C[j][1], False)))
        else:
            out.append((V[0] + k * b[0], V[1] + k * b[1], None))
    return out


def _pt_seg(p, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    L2 = dx * dx + dy * dy
    t = 0.0 if L2 == 0 else max(0.0, min(1.0, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / L2))
    c = (a[0] + t * dx, a[1] + t * dy)
    return math.hypot(p[0] - c[0], p[1] - c[1]), c


def _seg_seg(a, b, c, d):
    """두 선분 최단 거리와 그 두 점 (교차는 0)."""
    def ccw(p, q, r):
        return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
    if ccw(a, b, c) * ccw(a, b, d) < 0 and ccw(c, d, a) * ccw(c, d, b) < 0:
        return 0.0, a, a
    best = None
    for p, (s0, s1), first in ((a, (c, d), True), (b, (c, d), True), (c, (a, b), False), (d, (a, b), False)):
        dist, q = _pt_seg(p, s0, s1)
        if best is None or dist < best[0]:
            best = (dist, p, q) if first else (dist, q, p)
    return best


def _inside(p, poly):
    x, y, c = p[0], p[1], False
    for i in range(len(poly)):
        (x1, y1), (x2, y2) = poly[i - 1], poly[i]
        if (y1 > y) != (y2 > y) and x < x1 + (y - y1) * (x2 - x1) / (y2 - y1):
            c = not c
    return c


def rib_scan(outline, holes, limit=6.0):
    """조각의 살 (자를 선 사이 재료 폭, 실제 모양): 바깥선끼리 (재료가 사이에 있고 윤곽을 따라 먼 곳만), 구멍 ↔ 바깥선, 구멍끼리.
    outline = 꼭짓점 목록, holes = [꼭짓점 목록 | (cx, cy, r)]. → [(살, 종류, 위치)] (limit 미만만)"""
    res = []
    n = len(outline)
    segs = [(outline[i], outline[(i + 1) % n]) for i in range(n)]
    s_acc = [0.0]
    for a, b in segs:
        s_acc.append(s_acc[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    tot = s_acc[-1]
    for i in range(n):
        for j in range(i + 2, n):
            if i == 0 and j == n - 1:
                continue
            gap_c = min(s_acc[j] - s_acc[i + 1], tot - s_acc[j + 1] + s_acc[i])
            a, b = segs[i]
            c, d = segs[j]
            if max(min(a[0], b[0]), min(c[0], d[0])) - min(max(a[0], b[0]), max(c[0], d[0])) > limit or \
               max(min(a[1], b[1]), min(c[1], d[1])) - min(max(a[1], b[1]), max(c[1], d[1])) > limit:
                continue
            dist, p, q = _seg_seg(a, b, c, d)
            if dist < limit and gap_c >= 2 * dist + 0.5:
                mid = ((p[0] + q[0]) / 2, (p[1] + q[1]) / 2)
                if _inside(mid, outline):
                    res.append((dist, "가장자리", mid))
    def hsegs(h):
        return [] if isinstance(h, tuple) else [(h[i - 1], h[i]) for i in range(len(h))]
    def h_to_segs(h, sg):
        if isinstance(h, tuple):
            return min(_pt_seg(h[:2], a, b)[0] for a, b in sg) - h[2], h[:2]
        best = (1e9, None)
        for a, b in hsegs(h):
            for c, d in sg:
                dd = _seg_seg(a, b, c, d)
                if dd[0] < best[0]:
                    best = (dd[0], dd[1])
        return best
    for h in holes:
        dist, at = h_to_segs(h, segs)
        if dist < limit:
            res.append((dist, "구멍↔가장자리", at))
    for i, h in enumerate(holes):
        for g in holes[i + 1:]:
            if isinstance(h, tuple) and isinstance(g, tuple):
                dist, at = math.hypot(h[0] - g[0], h[1] - g[1]) - h[2] - g[2], h[:2]
            elif isinstance(g, tuple):
                dist, at = h_to_segs(g, hsegs(h))
            else:
                dist, at = h_to_segs(h, hsegs(g))
            if dist < limit:
                res.append((dist, "구멍끼리", at))
    return res


def plate_doublers():
    """보강판 (정면 X, Y, 앞에서 봄): [(path, 인서트 구멍 (cx, cy, r))]. 핀헤더 개구부(장원형)과 겹치는 모서리는 개구부 끝 반원을 따라 컷아웃."""
    out = []
    x0w, x1w, y0w, y1w = PIN_SLOT
    r, yc = (y1w - y0w) / 2, (y0w + y1w) / 2
    for (x0, x1, y0, y1), (hx, hy) in zip(DBL_RECTS, PLATE_HOLES):
        hit = x0 < x1w and x0w < x1 and y0 < y1w and y0w < y1
        if not hit:
            path = [(x0, y0, None), (x1, y0, None), (x1, y1, None), (x0, y1, None)]
        else:
            if not (y0 < y0w < y1 < y1w):
                raise NotImplementedError("보강판: 개구부가 보강판 위쪽에 걸치는 경우만 (TFT_HEADER_UP)")
            dy = math.sqrt(max(0.0, r * r - (y1 - yc) ** 2))
            if x1 < (x0w + x1w) / 2:   # 왼쪽 위: 창 왼쪽 끝 반원
                cxl = x0w + r
                path = [(x0, y0, None), (x1, y0, None), (x1, y0w, None), (cxl, y0w, (cxl, yc, False)), (cxl - dy, y1, None), (x0, y1, None)]
            else:                      # 오른쪽 위: 창 오른쪽 끝 반원
                cxr = x1w - r
                path = [(x0, y0, None), (x1, y0, None), (x1, y1, None), (cxr + dy, y1, (cxr, yc, False)), (cxr, y0w, None), (x0, y0w, None)]
        out.append((path, (hx, hy, INS_HOLE / 2)))
    return out


# 사용자가 받아들인 것 (실패로 세지 않음): 브레드보드가 지지판·격벽에 꽉 낌. 2026-12-27 "화면 지지판이랑 폴드판 1에 꽉 끼더라구", "빵판은 꽉 끼어도 좋아 괜찮아"
ACCEPT_TIGHT = ("레인 브레드보드",)


def p1_need():
    """판1 부품마다 필요한 판1 앞면 Z = (부품 뒤 TFT 장애물 끝) + 클리어런스 + 부품 높이."""
    rows = []
    for k, _c, x0, x1, y0, y1, h, lab, _f in PARTS:
        if k != "P1":
            continue
        zb, zl = 0.0, "앞벽"
        for zx0, zx1, zy0, zy1, z, zn in TFT_ZONES:
            if overlap((x0, x1, y0, y1), (zx0, zx1, zy0, zy1)) and z > zb:
                zb, zl = z, zn
        rows.append((lab, zl, zb, h, zb + WIRE_CLR + h))
    return rows


P1_ROWS = p1_need()
Z_P1_NEED = round(max(r[4] for r in P1_ROWS if r[0] not in ACCEPT_TIGHT) + 0.049, 1)
# 2026-12-12 받침판 홈 깊게 → 위 덧판 2장이 빠져 판1 1000µF 3.3V 앞이 받침판까지 비어 판1을 0.7 앞으로 당길 수 있음.
# 바깥 깊이를 바꾸는 것은 사용자 결정 → 그때까지 v2 깊이 (판1 Z 23.8, 바깥 62.6) 그대로 둠 (PM에게 보고)
Z_P1_HOLD = 23.8
Z_P1 = max(Z_P1_NEED, Z_P1_HOLD)   # 판1 앞면
Z_P2 = Z_P1 + TP
Z_P2B = Z_P2 + TP
# 판2·판3 사이: 판2 부품은 높이 + 0.5, 판3 부품(SEN68 = 테이프 1 + 21.3)은 높이 + 선 여유 1 (면 B 커넥터 쪽 ↔ 판2)
GAP2 = 0.0
for k, _c, x0, x1, y0, y1, h, lab, _f in PARTS:
    if k == "P2":
        GAP2 = max(GAP2, h + 0.5)
    elif k == "P3":
        GAP2 = max(GAP2, h + WIRE_CLR)
Z_P3 = Z_P2B + GAP2
Z_P3B = Z_P3 + TP
ID = Z_P3B + EXT
OW, OH, OD = IW + 2 * TW, IH + 2 * TW, ID + TW
PANEL_SLOTS = [("판1+판2", Z_P1, Z_P1 + 2 * TW_REAL), ("판3", Z_P3, Z_P3 + TW_REAL)]   # 앞면 기준, 폭은 실두께 (2026-12-05)
SLOTS = [PLATE_SLOT] + PANEL_SLOTS                      # 옆벽 노치 (귀)
FLOOR_SLOTS = ([PLATE_SLOT] if TFT_HEADER_UP else []) + PANEL_SLOTS
LID_SLOTS = ([] if TFT_HEADER_UP else [PLATE_SLOT]) + [s_ for s_ in PANEL_SLOTS if not (P12_NOTCH and s_[0] == "판1+판2")]   # 판1+판2 위 혀 없음 (점퍼 안 B)
# USB-C: 리셉터클이 PCB 윗면(앞) 위 3)
USB_Y = MCU_Y0 + MCU_W / 2
USB_Z = Z_P1 - TAPE_T - PCB_T - USB_H / 2
USB_HOLE = (PLUG_W + 2 * FIT_A, PLUG_T + 2 * FIT_A)   # Y × Z
USB_CUT_ADD = round(0.40 - POCKET_GROW, 3)   # 자를 선만 +0.1: 사용자 "지금 크기 유지" = 실제 크기 (보정 +0.4 때 USB_HOLE + 0.4) 유지 (2026-12-13)
# 뚜껑·바닥 통기구 (2026-12-04 사용자 제안): 판2–판3 사이 위·아래로 굴뚝 대류. 슬롯 폭 2 × 길이 15, 살 2 3)
# ~~폭 2 × 길이 15, 피치 4 (살 2)~~ → 2026-12-05 제작성: 폭 ≥ TOOL_D, 살 ≥ VENT_RIB (공구 + 1) → 피치 5, 9개
VENT_W, VENT_L, VENT_EDGE = max(2.0, TOOL_D), 15.0, 3.0
VENT_PITCH = VENT_W + VENT_RIB
VENT_ZC = (Z_P2B + Z_P3) / 2
VENT_Z = (VENT_ZC - VENT_L / 2, VENT_ZC + VENT_L / 2)
# 앞 칸 통기구 (2026-12-05 제작성): 받침판 ↔ 판1 사이 (NodeMCU·AMS1117 열이 있는 칸)에 통기구가 없었음 → 같은 X 자리,
# Z는 받침판 슬롯 뒤 ~ 판1+판2 슬롯 앞 사이에서 슬롯과 살 VENT_RIB 띄움. 뚜껑·바닥 둘 다.
# 2026-12-12 보정 규칙: 슬롯 실제 = 판 자리 그대로 (틈 0, 도그본 없음), 통기구는 공구 한 번이라 끝이 PASS_GROW/2씩 커짐 → 실제 살 VENT_RIB
VENT_FZ = (Z_PLATE_F + TW_REAL + VENT_RIB + PASS_GROW / 2, Z_P1 - VENT_RIB - PASS_GROW / 2)
VENT_FZ = (math.ceil(VENT_FZ[0] * 10) / 10, math.floor(VENT_FZ[1] * 10) / 10)
VENT_ZS = [VENT_FZ, VENT_Z]   # 통기구 Z 구간 (앞 칸, 판2–판3 칸)
_vn = int((IW - 2 * VENT_EDGE - VENT_W) // VENT_PITCH) + 1          # 옆벽에서 3 이상
_v0 = (IW - (_vn - 1) * VENT_PITCH) / 2                               # 가운데 맞춤
VENT_X = [_v0 + i * VENT_PITCH for i in range(_vn)]
# 케이스 발 (2026-12-04 사용자: "발은 사다리꼴로"): 앞벽·양 옆벽을 바닥 아래로 FOOT_H 늘려 한 몸으로 발을 만듦.
# 뒷벽이 없어 뒤는 통째로 열림. 앞벽만 가운데를 따내 양 끝(FOOT_END)만 책상에 닿음,
# 옆벽 발은 따냄 없이 평평 (2026-12-04 사용자 "앞면만 사다리꼴, 옆면은 평면") → 길이 전체가 책상에 닿음.
# 앞 두 모서리는 앞벽 발 + 옆벽 발이 L자로 붙어 옆으로 안 휨, 따냄 옆면 45° (사다리꼴)라 발 끝이 위로 갈수록 넓어짐.
FOOT_H = 8.0          # ~~7~~ → 8 (2026-12-12 사용자 "높이를 99가 아닌 100으로 맞추기 위해서 발 길이를 7->8"). 높이 (2026-12-04 사용자 "발은 높이도록"): 발 사이 입구(앞 따냄 + 열린 뒤)가 바닥 통기구 넓이 11 × 2 × 15 = 330의 약 1.76배
FOOT_SHAPE = "trap"   # 앞벽 발 따냄: "trap" = 사다리꼴 (기본, 사용자 선택), "arch" = 아치 (반타원). 옆벽은 평평
FOOT_END = 4 * TW     # 발 끝 책상 닿는 폭 (포맥스가 옆으로 안 휘게 4 × 두께) 3). 3T → 12 (~~8~~ 2026-12-09)
FOOT_RUN = FOOT_H     # 사다리꼴 옆면 가로 길이 (45°)
OH_T = OH + FOOT_H    # 바깥 높이 (발 포함)


def foot_edge(a, b):
    """벽 아래 끝 (벽 길이 방향 a → b). v = 바닥 아랫면 기준 높이 (0 = 컷아웃 꼭대기, −FOOT_H = 책상)."""
    e0, e1 = a + FOOT_END, b - FOOT_END
    if FOOT_SHAPE == "arch":
        rx, cxm = (e1 - e0) / 2, (e0 + e1) / 2
        arc = [(cxm - rx * math.cos(math.pi * i / 24), -FOOT_H + FOOT_H * math.sin(math.pi * i / 24)) for i in range(25)]
        return [(a, -FOOT_H)] + arc + [(b, -FOOT_H)]
    return [(a, -FOOT_H), (e0, -FOOT_H), (e0 + FOOT_RUN, 0.0), (e1 - FOOT_RUN, 0.0), (e1, -FOOT_H), (b, -FOOT_H)]


def side_foot_edge(a, b):
    """옆벽 스탠드: 컷아웃 없이 평평 (길이 전체가 책상에 닿음)."""
    return [(a, -FOOT_H), (b, -FOOT_H)]


def foot_cut_area(L):
    w = L - 2 * FOOT_END
    return math.pi / 4 * w * FOOT_H if FOOT_SHAPE == "arch" else (w + w - 2 * FOOT_RUN) / 2 * FOOT_H


FOOT_NAME = "아치" if FOOT_SHAPE == "arch" else "사다리꼴"

# ================================================================ 케이스 판 핑거 조인트 (2026-12-04 사용자 "ㄹ자로 서로 끼우기")
# 모서리 단면의 TW × TW 칸을 구간마다 번갈아 한 판이 가짐 (톱니 깊이 = 상대 판 두께 TW, 톱니 끝 = 바깥면).
# 톱니(혀)는 칸 폭 그대로, 받는 쪽 노치는 길이 방향 원하는 실제(= 톱니, 틈 0)보다 한쪽 FIT_LEN 0.2 작게 그림 (2026-12-12 보정 규칙 4,
# ~~한쪽 FJ_CLR 0.1 넓게~~). 바닥 혀 구멍(옆벽)은 공구 한 번 홈 + 양 끝 SEAT_OVER (규칙 1·3).
# 세 판 꼭짓점 칸: 아래 앞 모서리 = 앞벽, 위 모서리 = 뚜껑 (각 모서리의 양 끝 칸을 앞벽·뚜껑이 가짐).
# 뚜껑도 핑거 (2026-12-04 사용자: 뒷면이 판3까지 EXT 안쪽으로 열려 뒤에서 손을 넣어 뚜껑을 밀어 올리기 쉬움).
# 모든 뚜껑 노치는 위(+Y)로 열려 있어 뚜껑은 세로로 빠짐. 바닥은 옆벽·앞벽이 발로 아래까지 이어져
# 옆벽 쪽은 닫힌 구멍(혀 → 관통 구멍), 앞벽 쪽은 사다리꼴 따냄 윗변이 바닥 아랫면과 같아 열린 노치.
# 톱니 ↔ 귀 노치·발 따냄 비탈 최소 살 3). ~~1.0~~ → 2026-12-05 제작성: 톱니 뿌리 도그본이 √2R = 1.41 변을 씀 → √2R + 0.5 이상
FJ_MARGIN = max(1.0, math.ceil((math.sqrt(2) * DOGBONE_R + 0.5) * 10) / 10)
FJ_MIN = 6.0        # 톱니 최소 폭 3)


def _div(a, b, n):
    w = (b - a) / n
    return [(a + i * w, a + (i + 1) * w) for i in range(n)]


def _odd_n(L, target=8.0):
    n = max(1, round(L / target))
    return n if n % 2 else n + (1 if L / (n + 1) >= FJ_MIN else -1)


# 앞벽 ↔ 옆벽 (세로, Y −TW..IH = 88): 11등분 8.0, 짝수 칸(양 끝) = 앞벽, 홀수 칸 = 옆벽 혀 (앞으로 Z −TW..0). 발 구간(Y < −TW)은 앞벽.
FJ_V_N = _odd_n(IH + TW)
FJ_SIDE_FRONT = _div(-TW, IH, FJ_V_N)[1::2]
# 바닥 ↔ 옆벽 (Z 0..ID): 홀수 등분, 홀수 칸 = 바닥 혀 → 옆벽 관통 구멍 (양 끝은 옆벽)
FJ_FS_N = _odd_n(ID)
FJ_FLOOR_SIDE = _div(0.0, ID, FJ_FS_N)[1::2]
# 바닥 ↔ 앞벽: ~~앞벽 아래 따냄 윗변(평평, X FT0..FT1)만 3등분, 가운데 칸 = 바닥 혀~~ → 2026-12-12 사용자 "사다리꼴 윗 부분 폭만큼 키우는 건":
# 앞벽 받는 노치 자를 선 = 따냄 윗변 그대로 (FT0..FT1, 비탈 꼭대기에서 바로 위로), 바닥 혀 = 그보다 한쪽 FIT_LEN 넓게 (규칙 4: 노치 실제 ≈ 혀)
FT0, FT1 = -TW + FOOT_END + FOOT_RUN, IW + TW - FOOT_END - FOOT_RUN
FJ_FLOOR_FRONT = [] if FOOT_SHAPE == "arch" else [(FT0 - FIT_LEN, FT1 + FIT_LEN)]
# 뚜껑 ↔ 앞벽 (X 0..IW): 홀수 등분, 홀수 칸 = 앞벽 혀 (위로 Y IH..IH+TW), 짝수 칸(양 끝·꼭짓점) = 뚜껑
FJ_FL_N = _odd_n(IW)
FJ_FRONT_LID = _div(0.0, IW, FJ_FL_N)[1::2]


# 뚜껑 ↔ 옆벽 (Z 0..ID): 옆벽 위 귀 노치(SLOTS) 자리는 뚜껑이 가져 귀를 누름 → 노치 사이 빈 구간마다
# (노치에서 FJ_MARGIN 띄움) 홀수 등분, 구간 양 끝 칸 = 옆벽 혀 (위로), 사이 = 뚜껑. FJ_MIN보다 좁은 구간은 뚜껑.
def _side_lid_tabs():
    cuts = sorted(cut_span(z0, z1) for _, z0, z1 in SLOTS)
    free, a = [], FJ_MARGIN        # 앞 끝도 띄움: 뚜껑 꼭짓점 칸이 앞 줄과 이어지게
    for c0, c1 in cuts:
        free.append((a, c0 - FJ_MARGIN))
        a = c1 + FJ_MARGIN
        if c0 < Z_PLATE_F + TP and Z_PLATE_F < c1:   # 받침판 노치 뒤: 받침판 시작 자리 귀가 옆벽 위 끝을 지나게 (2026-12-12 긴 핀)
            a = max(a, PLATE_START_Z + TP + 0.1)
    free.append((a, ID - FJ_MARGIN))
    tabs = []
    for a, b in free:
        L = b - a
        if L < FJ_MIN:
            continue
        n = 1
        while L / (n + 2) >= FJ_MIN and L / n > 10.0:
            n += 2
        tabs += _div(a, b, n)[0::2]
    return tabs


FJ_SIDE_LID = _side_lid_tabs()


def front_wall_outline():
    """앞벽 바깥선 (앞에서 봄, 정면 X·Y). 위 = 앞벽 탭 → 뚜껑, 옆 = 옆벽 탭 노치, 아래 = 스탠드 컷아웃 + 바닥 탭 노치."""
    c = -FIT_LEN   # 받는 노치 길이: 톱니보다 한쪽 0.2 작게 그림 → 실제 ≈ 톱니 (규칙 4)
    pts = [(-TW, IH)]
    for x0, x1 in FJ_FRONT_LID:
        pts += [(x0, IH), (x0, IH + TW), (x1, IH + TW), (x1, IH)]
    pts.append((IW + TW, IH))
    for y0, y1 in reversed(FJ_SIDE_FRONT):
        pts += [(IW + TW, y1 + c), (IW, y1 + c), (IW, y0 - c), (IW + TW, y0 - c)]
    for u, v in reversed(foot_edge(-TW, IW + TW)):
        if v == 0.0 and abs(u - FT1) < 1e-9:
            pts.append((u, -TW))
            for x0, x1 in reversed(FJ_FLOOR_FRONT):
                pts += [(x1 + c, -TW), (x1 + c, 0.0), (x0 - c, 0.0), (x0 - c, -TW)]
            continue
        pts.append((u, -TW + v))
    for y0, y1 in FJ_SIDE_FRONT:
        pts += [(-TW, y0 - c), (0.0, y0 - c), (0.0, y1 + c), (-TW, y1 + c)]
    return pts


def side_wall_outline():
    """왼쪽 옆벽 바깥선 (Z, Y). 위 = 걸림 탭 노치 + 옆벽 탭 → 뚜껑, 앞 = 옆벽 탭 → 앞벽, 아래 = 평평한 스탠드."""
    ev = sorted([(*cut_span(z0, z1), EAR_OF[n] + seat_ext(cut_w(z1 - z0))) for n, z0, z1 in SLOTS] + [(z0, z1, None) for z0, z1 in FJ_SIDE_LID])
    pts = [(0.0, IH)]
    for z0, z1, k in ev:
        y = IH - k if k is not None else IH + TW
        pts += [(z0, IH), (z0, y), (z1, y), (z1, IH)]
    pts.append((ID, IH))
    pts += [(u, -TW + v) for u, v in reversed(side_foot_edge(0.0, ID))]
    for y0, y1 in FJ_SIDE_FRONT:
        pts += [(0.0, y0), (-TW, y0), (-TW, y1), (0.0, y1)]
    return pts


# 옆벽 바닥 혀 구멍 (Z0, Z1, Y0, Y1) 자를 선: 높이 = 공구 한 번 (실제 TW_REAL, 틈 0), 길이 = 혀 + 양 끝 SEAT_OVER (2026-12-12 규칙 1·3)
SIDE_MORTISES = [(*seat_span(z0, z1, cut_w(TW_REAL)), *cut_span(-TW_REAL, 0.0)) for z0, z1 in FJ_FLOOR_SIDE]


def floor_outline():
    """바닥 바깥선 (위에서, X·Z). 앞 탭 → 앞벽, 양옆 탭 → 옆벽 구멍."""
    pts = [(0.0, 0.0)]
    for x0, x1 in FJ_FLOOR_FRONT:
        pts += [(x0, 0.0), (x0, -TW), (x1, -TW), (x1, 0.0)]
    pts.append((IW, 0.0))
    for z0, z1 in FJ_FLOOR_SIDE:
        pts += [(IW, z0), (IW + TW, z0), (IW + TW, z1), (IW, z1)]
    pts += [(IW, ID), (0.0, ID)]
    for z0, z1 in reversed(FJ_FLOOR_SIDE):
        pts += [(0.0, z1), (-TW, z1), (-TW, z0), (0.0, z0)]
    return pts


def lid_outline():
    """뚜껑 바깥선 (위에서, X·Z). 앞 노치 ← 앞벽 탭, 양옆 노치 ← 옆벽 탭 (모두 위로 열림 → 세로로 빠짐)."""
    c = -FIT_LEN   # 받는 노치 길이 (규칙 4)
    pts = [(-TW, -TW)]
    for x0, x1 in FJ_FRONT_LID:
        pts += [(x0 - c, -TW), (x0 - c, 0.0), (x1 + c, 0.0), (x1 + c, -TW)]
    pts.append((IW + TW, -TW))
    for z0, z1 in FJ_SIDE_LID:
        pts += [(IW + TW, z0 - c), (IW, z0 - c), (IW, z1 + c), (IW + TW, z1 + c)]
    pts += [(IW + TW, ID), (-TW, ID)]
    for z0, z1 in reversed(FJ_SIDE_LID):
        pts += [(-TW, z1 + c), (0.0, z1 + c), (0.0, z0 - c), (-TW, z0 - c)]
    return pts


def fj_desc(tabs):
    return ", ".join(f"{a:.1f}~{b:.1f}" for a, b in tabs)


FOAM_COL, FOAM_EDGE = "#fdd835", "#f57f17"   # 양면 폼 테이프 1T (그림 색 하나로 통일, 2026-12-12 사용자)


def _minus_windows(r, m=0.5):
    """사각 (X0, X1, Y0, Y1)에서 판3 개구부 (둘레 m)을 뺀 사각 목록 (가로 띠로 나눔)."""
    wins = []   # WINDOWS는 정면 X, Y (케이스 좌표)
    for w in WINDOWS:
        if w[0] == "c":
            cx, cy, rr = w[1], w[2], w[3] / 2
            wins.append((cx - rr - m, cx + rr + m, cy - rr - m, cy + rr + m))
        else:
            wins.append((w[1] - m, w[2] + m, w[3] - m, w[4] + m))
    x0, x1, y0, y1 = r
    ys = sorted({y0, y1} | {v for w in wins for v in (w[2], w[3]) if y0 < v < y1})
    out = []
    for ya, yb in zip(ys, ys[1:]):
        cuts = sorted((max(w[0], x0), min(w[1], x1)) for w in wins if w[2] < yb and ya < w[3] and w[0] < x1 and x0 < w[1])
        xa = x0
        for c0, c1 in cuts + [(x1, x1)]:
            if c0 - xa > 0.5:
                out.append((xa, c0, ya, yb))
            xa = max(xa, c1)
    return out


def foam_tapes():
    """양면 폼 테이프 1T 자리 (이름, X0, X1, Y0, Y1, Z0, Z1). 2026-12-12 사용자 "양면 테이프가 표현되어있지 않은데, 반드시 표현해줘".
    판1 부품 (AMS1117은 레인에 꽂음 → 없음), 판3 SEN68 (면 A)·SHT45, 판2 SCD41 (판2 ↔ 받침, 받침 ↔ SCD41), TFT PCB 양 끝 띠 ↔ 앞벽.
    ZE07은 핀을 판2에 눌러 박음 → 테이프 없음. SEN6x 브레이크아웃은 SEN68 옆면에 세워 붙임 (2026-12-25)."""
    out = []
    for k, _c, x0, x1, y0, y1, _h, lab, _f in PARTS:
        if k == "P1" and lab.startswith("레인"):
            out.append((lab, x0, x1, y0, y1, Z_P1 - LANE_TAPE_T, Z_P1))
        elif k == "P1" and not lab.startswith(("AMS", "격벽", f"{CAP_UF}µF")):   # 470µF는 모듈에 납땜, 테이프 없음
            out.append((lab, x0, x1, y0, y1, Z_P1 - TAPE_T, Z_P1))
        elif lab in ("SEN68", "SHT45"):   # 판3 창·구멍을 피해 붙임 → 창 둘레 + 0.5를 뺀 사각들
            out += [(lab, *r, Z_P3 - TAPE_T, Z_P3) for r in _minus_windows((x0, x1, y0, y1))]
        elif lab == "SCD41":
            rx0, rx1, ry0, ry1 = RISER_R
            out.append(("SCD41 받침 ↔ 판2", rx0, rx1, ry0, ry1, Z_P2B, Z_P2B + TAPE_T))
            za = Z_P2B + TAPE_T + RISER_H
            out.append(("SCD41 ↔ 받침", max(rx0, x0), min(rx1, x1), max(ry0, y0), min(ry1, y1), za, za + TAPE_T))
    out.append(("SEN6x 브레이크아웃 ↔ SEN68", BRK_X1, SEN_X0, BRK_Y0, BRK_Y1, Z_P3 - BRK_TOP, Z_P3 - BRK_TOP + BRK_TAPE_W))
    for y0, y1 in ((TFT_Y0 + 0.5, LCD_R[2] - 0.5), (LCD_R[3] + 0.5, TFT_Y0 + TFT_L - 0.5)):
        out.append(("TFT ↔ 앞벽", TFT_X0 + 1, TFT_X0 + TFT_W - 1, y0, y1, 0.0, Z_TFT_PCB))
    return out


def part_body_z(part):
    """부품 몸통 Z (테이프·받침 뺌) → 그림에서 테이프를 따로 그릴 때."""
    k, _c, _x0, _x1, _y0, _y1, h, lab, _f = part
    if lab == "SCD41":
        za = Z_P2B + 2 * TAPE_T + RISER_H
        return za, Z_P2B + h
    if lab == "SEN6x 브레이크아웃":
        return Z_P3 - BRK_TOP, Z_P3 - BRK_ZB
    tape = (LANE_TAPE_T if lab.startswith("레인") else TAPE_T) if (k == "P1" and not lab.startswith(("AMS", "격벽"))) or lab in ("SEN68", "SHT45") else 0.0
    if lab.startswith("AMS"):
        return Z_P1 - AMS_ST_Z[1], Z_P1 - AMS_ST_Z[0]
    if lab.startswith(f"{CAP_UF}µF"):
        return Z_P1 - CAP_Z[1], Z_P1 - CAP_Z[0]
    if k == "P1":
        return Z_P1 - h, Z_P1 - tape
    if k == "P2":
        return Z_P2B, Z_P2B + h
    return Z_P3 - h, Z_P3 - tape


def gap2_chain():
    """판2 뒷면 → 판3 앞면 치수 사슬 (SEN68 기준) + 판2 부품 ↔ SEN68 겹침."""
    sen = [p for p in PARTS if p[7] == "SEN68"][0]
    clr = GAP2 - sen[6]
    hits = []
    for p in PARTS:
        if p[0] == "P2":
            xo = min(p[3], sen[3]) - max(p[2], sen[2])
            yo = min(p[5], sen[5]) - max(p[4], sen[4])
            hits.append((p[7], xo, yo, GAP2 - p[6] - sen[6]))
    return clr, hits


DEPTH = [  # (구간, 두께, 끝 Z, 메모)
    ("앞벽 (화면 유리가 개구부 안, 앞면 평평)", TW, 0.0, f"TFT 개구부 = 유리 {TFT_GLASS[0]:g} × {TFT_GLASS[1]:g} + {TFT_WIN_M:g}/쪽 (2026-12-12 사용자)"),
    ("양면 테이프 (유리 밖 PCB 양 끝 ↔ 앞벽 안쪽)", TFT_TAPE_T, Z_TFT_PCB, f"유리 {TFT_LCD_T:g} 실측 중 {GLASS_IN:g}는 앞벽 개구부 안, 나머지 = 테이프 (볼트 대신, 2026-12-12)"),
    ("TFT PCB", PCB_T, Z_TFT_BACK, "3)"),
    ("SD 슬롯 (PCB 뒷면 소자는 이보다 낮음 3))", TFT_SD_H, Z_SD_B, f"2.8 실측 (2026-12-12). 핀 끝 Z {Z_PIN_B:g}은 지지판 핀헤더 홈 안"),
    ("TFT 지지판 (포맥스)", TP, Z_PLATE_B, f"SD 슬롯 뒷면을 받침 (핀헤더 홈 위로 열림, 깊이 {IH - PIN_SLOT[2]:.1f}: 걸림 탭을 옆벽 위 끝에 걸쳐 앞으로 당긴 뒤 {PLATE_DROP:g} 내림). 걸림 탭·탭으로 케이스에 끼움"),
    ("보강판 (인서트 아래 2곳 둘레만)", DBL_T, Z_DBL_B, f"포맥스 {DBL_T:g}T {DBL_W:g} × {DBL_W:g} 접착 (2026-12-05 사용자)"),
    ("인서트 뒤 끝", INS_BACK, Z_NUT_B, f"지금 안 박음 (양면 테이프). 볼트로 바꾸면 M3 인서트 {INS_L:g} 3), 포맥스 {INS_GRIP:g}를 묾"),
    ("선 여유", WIRE_CLR, None, ""),
    (f"판1 부품 (최대: {max(P1_ROWS, key=lambda r: r[4])[0]}, 테이프 포함)", max(r[3] for r in P1_ROWS), Z_P1, f"브레드보드 {LANE_STACK_H:g} (표기) + 테이프 {LANE_TAPE_T:g} 3) = 지지판 뒤까지 전부 (꽉 낌, 사용자 받아들임), {CAP_UF}µF {CAP_Z[1]:g}, NodeMCU 5 + 1 = 6"),
    ("판1", TP, Z_P2, ""),
    ("판2", TP, Z_P2B, "판1과 등을 맞댐"),
    ("판2–판3 사이 (SEN68은 판3에 양면 테이프)", GAP2, Z_P3, f"면 B ↔ 판2 여유 {WIRE_CLR:g} + SEN68 {SEN_H:g} + 테이프 {TAPE_T:g} (ZE07 {ZE_H:.2f} 5) + 0.5)"),
    ("판3 (= 뒷면)", TP, Z_P3B, "개구부"),
    ("옆벽·바닥·뚜껑 연장", EXT, ID, "슬라이드 홈 살"),
]


# ================================================================ 겹침 검사
# TFT 핀헤더 듀폰 점퍼 (2026-12-12 사용자 실측: "점퍼핀을 연결하면 TFT PCB 판으로부터 약 20mm 공간이 필요"). TFT_JUMPER는 위 (핀 길이와 같이)


# 직접 납땜 (TFT_SOLDER): TFT와 판1이 늘 이어진 채 조립 → 지지판은 뒤에서 (열린 뒷면) 넣고, 패널 어셈블리는 그동안 상자 위 (Y+)에 나와 있음
TFT_BUNDLE = (78.0, 82.4, 5.5)        # TFT PCB 뒷면 위 선 다발 Y0, Y1 (4 × 4가닥 4.4), PCB에서 뒤로 나온 높이 (첫 굽힘 1.1 + 다발 4.4) 3)
TFT_TIE_T = (70.0, 78.0)              # TFT 쪽 고정: 천 테이프 고리의 두 끝을 PCB 뒷면에 붙이는 Y (부품 없는 자리는 실물 확인)
TFT_TIE_P1 = (0.5, 12.5, 40.0, 50.0)  # 판1 쪽 고정: 격벽 왼쪽 통로 아래, 천 테이프로 다발을 판1 + 격벽 옆면에
TFT_FREE = 100.0                      # 두 고정 자리 사이 선 길이 (14가닥 모두, TFT 구멍 → 판1 고정 위 끝)


# 터치펜 자리 (2026-12-26 사용자 "터치 팬을 넣을만한 공간이 좀 필요해"): 뚜껑 구멍 → 화면 양옆 PCB ↔ 옆벽 틈에 세움 (왼쪽은 2026-12-27). 실물 확인 전
PEN_D = 3.5              # 몸통, 둥긂 (사용자 실측, 90° 돌려 재도 3.5. ~~사진 4.1~~)
PEN_L = 75.5             # 전체 길이 (사용자 실측)
PEN_BUMP = (68.0, 0.25)  # 촉에서 돌기까지 (사용자 실측), 돌기 높이 (사진 ±0.3)
PEN_HEAD = (6.2, 72.4)   # 머리 폭, 촉에서 머리 밑면까지 (사진 ±0.3)
PEN_XZ = (IW + TW - 5.0, 6.0 - TW)   # 구멍 중심: 오른쪽 바깥 변에서 5, 앞 바깥 변에서 6 → X 49, Z 3
PEN_XZ_L = (IW - PEN_XZ[0], PEN_XZ[1])   # 왼쪽 거울 자리 X 2, Z 3 (사용자 2026-12-27 "펜은 양 쪽 다 넣을 수 있으니, 펜 구멍을 하나 더 뚫어줘")
PEN_SPOTS = (("오른쪽", PEN_XZ), ("왼쪽", PEN_XZ_L))
PEN_HOLE = 3.6           # 완성 지름 = 펜 + 0.1. 빡빡하면 펜을 대 보며 넓힘 (줄이지는 못하므로 작은 쪽)
PEN_CUT = PEN_HOLE - POCKET_GROW     # 자를 선 지름


def pen_check():
    """펜 (둥근 기둥) ↔ 화면 PCB·옆벽·앞벽·지지판·SD 슬롯·납땜·선 다발·USB-C, 뚜껑 살, 머리가 걸리는지. 구멍마다 한 줄 [(통과, 글)]"""
    f = lambda d: ", ".join(f"{k} {v:.2f}" for k, v in d.items())
    r, rh = PEN_D / 2, PEN_HOLE / 2
    tip = IH + TW - PEN_HEAD[1]
    lip = (PEN_HEAD[0] - PEN_HOLE) / 2
    between = PEN_HEAD[1] - PEN_BUMP[0]
    lid = lid_outline()
    row = TFT_X0 + TFT_W / 2                       # 핀 줄 가운데 X (14핀, 끝 핀 ±6.5 × 2.54, 납땜 반지름 1)
    out = []
    for side, (x, z) in PEN_SPOTS:
        right = side == "오른쪽"
        away = (lambda lo, hi: x - r - hi) if right else (lambda lo, hi: lo - x - r)      # 화면 쪽에 있는 것 (X lo~hi)과의 틈
        wall = IW if right else 0.0
        edge = IW + TW if right else -TW
        z_plug = USB_Z - max(USB_HOLE[1], PLUG_T) / 2                                     # USB-C 구멍·플러그 앞 끝 (왼쪽 옆벽)
        gap = {"화면 PCB": away(TFT_R[0], TFT_R[1]), "옆벽": abs(wall - x) - r, "앞벽": z - r, "지지판": Z_PLATE_F - z - r,
               "SD 슬롯": away(SD_ZONE[0], SD_ZONE[1]), "TFT 납땜 줄": away(row - 6.5 * 2.54 - 1.0, row + 6.5 * 2.54 + 1.0),
               "TFT 선 다발 (지지판 홈 안)": away(PIN_SLOT[0], PIN_SLOT[1]), "바닥": tip}
        if not right:
            gap["USB-C 플러그·구멍 (앞뒤)"] = z_plug - z - r
        nx = min((px for px, pz in lid if pz == 0.0), key=lambda px: abs(px - x))         # 가까운 앞 노치 끝
        nz = min(pz for px, pz in lid if abs(px - wall) < 1e-9)                           # 옆 노치 앞 끝
        vx = min((v + s * VENT_W / 2 for v in VENT_X for s in (-1, 1)), key=lambda v: abs(v - x))
        over = any(v - VENT_W / 2 <= x <= v + VENT_W / 2 for v in VENT_X)
        rib = {"옆 변": abs(edge - x) - rh, "앞 변": z + TW - rh, "앞 노치": math.hypot(x - nx, z) - rh, "옆 노치": nz - z - rh,
               "통기구": math.hypot(0.0 if over else x - vx, VENT_ZS[0][0] - z) - rh}
        head = {"옆 변": abs(edge - x) - PEN_HEAD[0] / 2, "앞 변": z + TW - PEN_HEAD[0] / 2}
        good = (min(gap.values()) >= 0.2 and min(rib.values()) >= MIN_EDGE and lip >= 0.5 and between >= TW and min(head.values()) >= 0)
        out.append((good, f"터치펜 자리 {side} ({'2026-12-26' if right else '2026-12-27'} 사용자, 실물 확인 전): 둥근 Ø{PEN_D:g} × {PEN_L:g}, 화면 {side} 옆 X {x:g} · Z {z:g}에 위에서 꽂음, 촉 Y {tip:.1f}. "
                    f"틈 (화면이 가운데일 때): {f(gap)}. 화면이 {side}으로 {gap['화면 PCB'] + gap['옆벽']:.2f} 치우치면 안 들어감. "
                    f"뚜껑 구멍 완성 Ø{PEN_HOLE:g} (자를 선 Ø{PEN_CUT:g} ≥ 공구 {TOOL_D:g}, +{POCKET_GROW:g}), 살: {f(rib)}. "
                    f"머리 (폭 {PEN_HEAD[0]:g}, 사진)가 구멍 밖으로 {lip:.1f}씩 걸쳐 멈춤 (뚜껑 위로 {PEN_L - PEN_HEAD[1]:.1f} 나옴, 머리 ↔ {f(head)}), "
                    f"돌기 (머리 밑 {between:.1f} ≥ 뚜껑 {TW:g})는 구멍을 {PEN_D + PEN_BUMP[1] - PEN_HOLE:.2f} 넘게 지나 살짝 걸림. 뚜껑을 열 때는 펜을 먼저 뺌"))
    return out


def tft_solder_check():
    """핀헤더를 뽑고 연선을 직접 납땜한 TFT: 지지판·패널 어셈블리 넣는 길, 선 길이, 남는 선 자리, ZE07 핀. [(통과, 글)]"""
    out = []
    by0, by1, bh = TFT_BUNDLE
    zb = Z_TFT_BACK + bh                                   # 다발 뒤 끝
    x0s, x1s, ybs, _ = PIN_SLOT
    xs = [_hc + (k - 6.5) * 2.54 for k in range(14)]
    # ① 지지판: 뒤에서. 걸림 탭 아래 변이 옆벽 뚜껑 탭 (IH + TW) 위를 지나게 들고 앞으로 → 첫 뚜껑 탭 앞에서 PLATE_DROP 높이로 → 끝까지 앞으로 → 내림
    up = TW + 0.2 + PLATE_DROP
    lid_tab = min(z0 for z0, _z1 in FJ_SIDE_LID if z0 > Z_PLATE_F)
    z_low = lid_tab - 0.1 - TP                             # 이 앞에서만 PLATE_DROP 높이로 낮출 수 있음 (지지판 앞면)
    c1, c2 = z_low - zb, by0 - (ybs + PLATE_DROP)
    cx = min(xs[0] - WIRE_D / 2 - x0s, x1s - xs[-1] - WIRE_D / 2)
    out.append((c1 >= 0.5 and c2 >= 0.3 and cx >= 0.3 and up - TONGUE > 0,
                f"TFT 직접 납땜 ① 지지판은 위가 아니라 뒤에서 넣음 (선이 TFT에서 위로 나가 있어 위에서 내리면 홈 아래 몸통에 걸림): 최종보다 {up:.1f} 들고 (걸림 탭 아래 변이 옆벽 뚜껑 탭 {IH + TW:g} 위 0.2, 아래 탭은 바닥 위 {up - TONGUE:.1f}) 앞으로 → "
                f"지지판 앞면 Z {z_low:.1f}부터 {PLATE_DROP:g} 높이로 낮춤 (그때 선 다발 뒤 끝 Z {zb:.1f}과 {c1:.1f}) → SD 슬롯까지 앞으로 (홈 바닥 {ybs + PLATE_DROP:.2f} ↔ 다발 아래 {by0:g} = {c2:.2f}, 홈 옆 ↔ 끝 선 {cx:.2f}) → {PLATE_DROP:g} 내림. "
                f"선 14가닥은 홈 (X {x0s:g}~{x1s:g}) 안에서 위로 들려 있어야 함 → 걸리지 않음"))
    tie = 2 * CLOTH_T
    out.append((Z_PLATE_F - Z_TFT_BACK - tie >= 0.5,
                f"TFT 쪽 고정 (천 테이프 고리 끝 Y {TFT_TIE_T[0]:g}~{TFT_TIE_T[1]:g}, 두 겹 {tie:g} 3)) ↔ 지나가는 지지판 앞면: PCB 뒷면에서 {Z_PLATE_F - Z_TFT_BACK:g} → {Z_PLATE_F - Z_TFT_BACK - tie:.1f} 남음 (다 넣은 뒤에는 홈 바닥 {ybs:.1f} 위라 안 덮임). 붙일 자리의 부품은 실물 확인"))
    # ② 패널 어셈블리: 다발이 PCB에 붙어 있으면 곧게 내림
    px0, px1 = xs[0] - 1, xs[-1] + 1
    plug_z = LANE_TAPE_T + LANE_ROW_Z0 + 5 * LANE_P        # 꽂힌 하우징 맨 앞 단 앞 끝
    fr = [(Z_P1 - p[6], p[7]) for p in PARTS if p[0] == "P1" and p[2] < px1 and px0 < p[3]] + [(Z_P1 - plug_z, "꽂힌 듀폰")]
    zf, nf = min(fr)
    out.append((zf - zb >= 0.5 - 1e-9,
                f"TFT 직접 납땜 ② 패널 어셈블리는 위에서 곧게 내림 (~~0.5 뒤로 띄워 내리다가 앞으로~~, 핀 없음): 판1에서 가장 앞인 {nf} Z {zf:.1f} ↔ TFT 선 다발 뒤 끝 {zb:.1f} = {zf - zb:.1f} (다발을 PCB에 붙였을 때. 선이 PCB에서 {zf - Z_TFT_BACK - 0.5:.1f} 넘게 뜨면 걸림)"))
    # ③ 선 길이: 지지판을 넣는 동안 패널 어셈블리는 그 위 끝 + 아래 탭보다 위
    ax, ay, az = (TFT_TIE_P1[0] + TFT_TIE_P1[1]) / 2, TFT_TIE_P1[3], Z_P1 - 2 * WIRE_D
    lift = math.ceil(IH + up + TONGUE)
    lift4 = IH + TW + TONGUE
    d_in = max(math.dist((x, _pin_row, Z_TFT_BACK), (ax, ay + lift, az)) for x in xs)
    fin = [abs(x - ax) + (_pin_row - ay) + (az - Z_TFT_BACK) for x in xs]
    s0, s1 = TFT_FREE - max(fin), TFT_FREE - min(fin)
    out.append((TFT_FREE >= d_in + 10 and s0 >= 0,
                f"TFT 직접 납땜 ③ 선 길이: 지지판을 넣을 때 패널 어셈블리는 최종보다 {lift:g} 위 (상자 위로 완전히 나옴, 지지판이 들어간 뒤에는 {lift4:g} 이상) → TFT 구멍 ↔ 판1 고정 자리 곧은 거리 최대 {d_in:.0f} → "
                f"두 고정 사이 {TFT_FREE:g} (여유 {TFT_FREE - d_in:.0f}, 14가닥 모두 같게). 다 넣은 자리에서 필요한 길이 {min(fin):.0f}~{max(fin):.0f} → 남는 선 {s0:.0f}~{s1:.0f}"))
    # ④ 남는 선: 격벽 왼쪽 통로에 접음
    cw, cd, ch = WALL_R[0], Z_P1 - Z_PLATE_B, P12_NOTCH[2] - ay
    b = 4 * WIRE_D
    lay = int(cw / b) * int(cd / b)
    chan = [p[7] for p in PARTS if p[0] == "P1" and overlap(p[2:6], (0.0, WALL_R[0], TFT_TIE_P1[2], P12_NOTCH[2]))]
    out.append((not chan and lay >= 3 and 2 * ch >= s1,
                f"TFT 직접 납땜 ④ 남는 선 자리 = 격벽 왼쪽 통로 (X 0~{cw:g} × 깊이 {cd:.1f} × Y {ay:g}~{P12_NOTCH[2]:g}, 판1 부품 {', '.join(chan) or '없음'}): 다발 {b:.1f} × {b:.1f}이 {lay}줄 들어감, 한 번 접으면 (3줄) 최대 {2 * ch:.0f} ≥ {s1:.0f}. "
                f"내리는 동안 남는 고리는 위로 빼 두었다가 마지막에 통로로 넣음 (격벽 오른쪽 레인 앞은 {zf - Z_PLATE_B:.1f}뿐이라 넣지 않음)"))
    pz = ze_z(ZE_PIN_L)
    dx = min(abs(x - WALL_R[0]) for n, x, _y in ZE_PINS if n in ZE_TAPE) - 0.32 - ZE_TAPE_T
    out.append((pz - zb >= 1.0,
                f"ZE07 5·7번 핀 ↔ TFT: 하우징이 없어 T03·T12 하우징 닿음은 해당 없음 (~~4.55~~). 핀 끝 Z {pz:.2f} ↔ TFT 선 다발 뒤 끝 {zb:.1f} = {pz - zb:.1f}, 통로에 접은 선 (X ≤ {WALL_R[0]:g}) ↔ 5번 핀 옆 {dx:.2f}. 느슨한 선이 핀 쪽으로 갈 수 있어 핀 끝 절연 테이프는 그대로 둠"))
    out.append((TFT_TAPE_T >= 1.0 - 1e-9,
                f"TFT 구멍 앞면 납땜 돌기 ↔ 앞벽 안쪽: 양면 테이프 두께 {TFT_TAPE_T:g} → 돌기를 0.7 이하로 다듬고, 테이프는 구멍 줄 (Y {_pin_row:.1f} ± 1.3)을 비우고 붙임"))
    return out


def tft_jumper_check():
    """점퍼 부피 (PCB 뒷면 ~ +JUMPER_Z, 핀 줄 Y ± 하우징 반폭)와 지지판 시작·꽂는 자리·홈 폭·뚜껑. [(통과, 글)]
    점퍼 안 B (P12_NOTCH): 패널 어셈블리를 넣은 뒤 하우징을 위에서 판1+판2 컷아웃으로 넣어 꽂음."""
    zj = Z_TFT_BACK + JUMPER_Z
    ytop = _pin_row + DUPONT_W / 2
    tip = Z_TFT_BACK + TFT_HDR_H + TFT_PIN_LEFT
    lid_tab = min(z0 for z0, _z1 in FJ_SIDE_LID if z0 > Z_PLATE_F)
    hx0, hx1 = _hc - 7 * DUPONT_W, _hc + 7 * DUPONT_W
    probs, info = [], []
    if PLATE_START_Z + TP > lid_tab - 0.1:
        probs.append(f"지지판 시작: 핀 끝 Z {tip:.1f} 뒤에서 걸치면 걸림 탭 뒤 {PLATE_START_Z + TP:.1f} > 옆벽 뚜껑 탭 {lid_tab:.2f}")
    else:
        info.append(f"지지판 시작 걸림 탭 뒤 {PLATE_START_Z + TP:.1f} ↔ 옆벽 첫 뚜껑 탭 {lid_tab:.2f} (~~10.75~~)")
    need = DUPONT_L + 2 * WIRE_D      # 하우징 + 바로 꺾는 선 3)
    if P12_NOTCH:
        room = Z_P1 + 2 * TP - tip
        if room < need or not (P12_NOTCH[0] <= hx0 - 0.3 and hx1 + 0.3 <= P12_NOTCH[1]):
            probs.append(f"판1+판2 컷아웃 X {P12_NOTCH[0]:g}~{P12_NOTCH[1]:g}: 꽂을 자리 {room:.1f} (< {need:.1f}?) 또는 하우징 X {hx0:.1f}~{hx1:.1f} 밖")
        info.append(f"패널 어셈블리 뒤에 위 컷아웃 (X {P12_NOTCH[0]:g}~{P12_NOTCH[1]:g}, Y {P12_NOTCH[2]:g}~)으로 꽂음: 핀 끝 {tip:.1f} ↔ 판2 뒷면 {Z_P1 + 2 * TP:g} = {room:.1f} ≥ 하우징 {DUPONT_L:g} + 선 꺾임 {2 * WIRE_D:.1f}")
    else:
        sweep = [p[7] for p in PARTS if p[0] == "P1" and Z_P1 - p[6] < zj and p[2] < hx1 and hx0 < p[3]]
        if sweep:
            probs.append(f"점퍼를 먼저 꽂으면 패널 어셈블리가 내려올 때 {'·'.join(sweep)}가 점퍼 띠를 지남")
        if Z_P1 - tip < need:
            probs.append(f"패널 어셈블리 뒤에 꽂으면: 핀 끝 {tip:.1f} ↔ 판1 앞면 {Z_P1:g} = {Z_P1 - tip:.1f} < {need:.1f}")
    if 14 * DUPONT_W > PIN_SLOT[1] - PIN_SLOT[0] - 0.6:
        probs.append(f"14핀 하우징 폭 {14 * DUPONT_W:.1f} > 지지판 홈 폭 {PIN_SLOT[1] - PIN_SLOT[0]:.1f} - 0.6")
    else:
        info.append(f"지지판 홈 {PIN_SLOT[1] - PIN_SLOT[0]:g} (~~34.8~~) ≥ 하우징 14개 {14 * DUPONT_W:.2f} + 0.6")
    if ytop > IH:
        probs.append(f"하우징 위 끝 Y {ytop:.1f} > 뚜껑 {IH:g}")
    hit = [p[7] for p in PARTS if p[0] == "P1" and p[5] > _pin_row - DUPONT_W / 2 - 0.5 and Z_P1 - p[6] < zj and p[2] < hx1 and hx0 < p[3]]
    if hit:
        probs.append(f"최종 자리 점퍼 ↔ {'·'.join(hit)}")
    msg = (f"TFT 점퍼 (사용자 실측 PCB 뒤 {JUMPER_Z:g} → Z {zj:.1f}, 판1 앞면 {Z_P1:g}까지 {Z_P1 - zj:.1f}, 하우징 Y {_pin_row - DUPONT_W / 2:.1f}~{ytop:.1f} ≤ 뚜껑 {IH:g}, "
           f"핀 자르지 않음, 플라스틱 위 {TFT_PIN_LEFT:g} = PCB 뒷면에서 {TFT_HDR_H + TFT_PIN_LEFT:g} 실측): " + ("; ".join(probs) if probs else "; ".join(info))
           + ("" if TFT_JUMPER else " → 지금은 점퍼 안 씀 (핀 2만 남기고 선 납땜, DEC-HW-11)"))
    return [(not TFT_JUMPER or not probs, msg)]


def bundle_pin_check():
    """패널 어셈블리를 내리는 동안 판1 부품 ↔ 자르지 않은 TFT 핀 끝 (지지판 홈으로 Z {Z_PIN_B} 까지 나옴). [(통과, 글)]
    핀 X 범위 안 부품은 앞 끝 Z ≥ 핀 끝 + 0.5이거나, 패널 어셈블리를 뒤로 물려 내리다가 (걸림 탭이 옆벽 뚜껑 탭 사이) 걸림 탭이 옆벽 위 끝에 닿을 때 (EAR_H 위)
    부품이 핀 아래면 앞으로 밀고 내림."""
    px0, px1 = _hc - 6.5 * 2.54 - 0.32, _hc + 6.5 * 2.54 + 0.32
    py0 = _pin_row - 0.32
    zb = Z_P1 + 2 * TP
    tab_b = min(z0 for z0, _z1 in FJ_SIDE_LID if z0 > zb)
    s_max = tab_b - zb - 0.5
    need, bad = [], []
    # 레인에 꽂힌 듀폰 하우징 (2026-12-12 3D 검사): 맨 앞 단 하우징 앞 끝 = 레인 앞 끝 (하우징 단면 = 피치 {LANE_P}), X 하우징 입구~끝
    plugs = [("P1", "", x0, x1, y0, y1, LANE_TAPE_T + LANE_ROW_Z0 + 5 * LANE_P, f"꽂힌 듀폰 (칸 {c + 1})", "") for blk, c, x0, x1, y0, y1 in LANE_PLUGS]
    for p in PARTS + plugs:
        if p[0] != "P1" or not (p[2] < px1 and px0 < p[3]):
            continue
        front = Z_P1 - p[6]
        if front >= Z_PIN_B + 0.5:
            continue
        s_need = Z_PIN_B + 0.5 - front
        low = py0 - (p[5] + EAR_H_P12)      # 귀가 옆벽 위 끝에 닿은 높이에서 부품 위 끝 ↔ 핀
        need.append((p[7], front, s_need, low))
        if s_need > s_max or low < 0.5:
            bad.append(p[7])
    # 앞으로 붙인 뒤 끝까지 내릴 때 (탭 {EAR_H_P12} 내림): 핀 줄을 지나가는 판1 부품은 앞 끝 ≥ 핀 끝 + 0.5 (2026-12-12 사용자
    # "위의 전해 캡이 높이가 낮으니, 그 부분으로 TFT 핀헤더가 닿도록 접근하면": 앞으로 붙일 때 핀이 위 3.3V 캡 앞에 옴)
    py1 = _pin_row + 0.32
    front_of = []
    for p in PARTS + plugs:
        if p[0] != "P1" or not (p[2] < px1 and px0 < p[3]):
            continue
        if p[4] + EAR_H_P12 < py1 and py0 < p[5] + EAR_H_P12 or (p[5] > py0 - EAR_H_P12 and p[4] < py1):   # 앞으로 붙일 때 핀 높이 또는 내리며 지남
            front_of.append((p[7], Z_P1 - p[6]))
            if Z_P1 - p[6] < Z_PIN_B + 0.5 - 1e-9:
                bad.append(p[7] + " (핀 앞을 지남)")
    fo_txt = ", ".join(f"{n} 앞 끝 Z {f:.1f}" for n, f in front_of)
    if not need:
        return [(True, f"패널 어셈블리 내림 ↔ TFT 핀 끝 Z {Z_PIN_B:.1f}: 핀 X {px0:.1f}~{px1:.1f} 안 판1 부품 앞 끝 모두 ≥ {Z_PIN_B + 0.5:.1f} → 곧게 내림")]
    s_use = max(n[2] for n in need)
    txt = ", ".join(f"{n} 앞 끝 Z {f:.1f}" for n, f, _s, _l in need)
    return [(not bad, f"패널 어셈블리 내림 ↔ TFT 핀 끝 Z {Z_PIN_B:.1f} (핀 X {px0:.1f}~{px1:.1f}, Y {py0:.2f}~): {txt} < {Z_PIN_B + 0.5:.1f} → "
             f"패널 어셈블리를 {s_use:.1f} 이상 뒤로 물려 내림 (걸림 탭 뒤 ↔ 옆벽 다음 뚜껑 탭 {tab_b:.2f}: 최대 {s_max:.1f}), 걸림 탭이 옆벽 위 끝에 닿으면 ({EAR_H_P12:g} 위) "
             f"부품 위 끝 ↔ 핀 {min(n[3] for n in need):.2f} (핀 아래, 레인이 핀 아래로 지나감) → 핀이 위 3.3V 캡 앞에 오면 앞으로 붙여 끝까지 내림 "
             f"(\"핀 끝에 닿지 않게 살짝 뒤로 띄워 내리고 … 앞으로 붙여 끝까지 내림\", 사용자 2026-12-12). 앞으로 붙인 뒤 핀 줄을 지나는 부품: {fo_txt} ≥ 핀 끝 + 0.5 {Z_PIN_B + 0.5:.1f}. "
             f"참고 곧게 내리기: " + ", ".join(f"{n} 앞 끝 ↔ 핀 끝 {f - Z_PIN_B:+.1f}" for n, f, _s, _l in need) + " (0 = 스침, − = 겹침 → 곧게는 안 됨)"
             + (f" ✗ {', '.join(bad)}" if bad else ""))]


def plate_path_check():
    """지지판 끼우는 길 (TFT가 앞벽에 먼저 붙은 뒤): 단계마다 (ok?, 글).
    상자 = 지지판 몸통 (홈 빼고). 장애물 = TFT 뒤에서 지지판 Z 범위로 나오는 것 (핀·납땜 선, 핀헤더 플라스틱, SD 슬롯, PCB 뒷면 소자)."""
    out = []
    dz = PLATE_DROP
    x0s, x1s, ybs, _ = PIN_SLOT
    pin_lo, pin_hi = _pin_row - max(HDR_HALF_W, WIRE_D / 2), _pin_row + max(HDR_HALF_W, WIRE_D / 2)
    pin_x0 = TFT_X0 + TFT_W / 2 - ((14 - 1) * 2.54 / 2 + WIRE_D / 2)
    pin_x1 = TFT_X0 + TFT_W / 2 + ((14 - 1) * 2.54 / 2 + WIRE_D / 2)
    hdr_x0 = TFT_X0 + TFT_W / 2 - 14 * 2.54 / 2
    hdr_x1 = TFT_X0 + TFT_W / 2 + 14 * 2.54 / 2
    z_hdr_b = Z_TFT_BACK + TFT_HDR_H
    # 시작: 받침판 앞면이 핀 끝 뒤 (여유 0.5), 귀 아래 변 = 옆벽 위 끝 → 귀 뒤 끝 ↔ 옆벽 뚜껑 혀 (IH ~ IH + TW) 앞 끝
    z_start = PLATE_START_Z
    lid_tab = min(z0 for z0, _z1 in FJ_SIDE_LID if z0 > Z_PLATE_F)
    ear_back = z_start + TP
    out.append((ear_back <= lid_tab - 0.1,
                f"지지판 끼우기 ① 시작: 지지판 앞면 Z {z_start:.1f} (핀 끝 {Z_PIN_B:.1f} + 0.5) ~ 뒷면 {ear_back:.1f}, 걸림 탭 아래 변 = 옆벽 위 끝 Y {IH:g} "
                f"(최종보다 {dz:g} 위, 탭 아래 끝 Y {dz - TONGUE:.1f} > 바닥 0). 걸림 탭 뒤 끝 ↔ 옆벽 뚜껑 탭 앞 끝 Z {lid_tab:.2f}: {lid_tab - ear_back:.2f} "
                f"(더 뒤에서 시작하면 걸림 탭이 뚜껑 탭에 걸림 → 핀 끝 바로 뒤에서 시작)"))
    # ② 당김: 받침판 Z가 z_start → Z_PLATE_F, 높이 +dz. 받침판 앞면이 지나는 Z 범위의 장애물은 홈 안에 있어야
    clr_y = pin_lo - (ybs + dz)
    clr_x = min(pin_x0 - x0s, x1s - pin_x1)
    sd_ok = Z_SD_B <= Z_PLATE_F + 1e-9
    out.append((clr_y >= PIN_SLOT_CLR - 1e-9 and clr_x >= 0.3 and sd_ok and z_hdr_b <= Z_PLATE_F,
                f"지지판 끼우기 ② 앞으로 당김 ({z_start:.1f} → {Z_PLATE_F:.1f}, 높이 +{dz:g}): 핀·납땜 선 (Y {pin_lo:.2f}~{pin_hi:.2f}, 끝 Z {Z_PIN_B:.1f}) ↔ 홈 바닥 "
                f"(올린 높이 Y {ybs + dz:.2f}) {clr_y:.2f} ≥ {PIN_SLOT_CLR:g}, 홈 옆 ↔ 끝 핀 + 선 {clr_x:.2f}. "
                f"핀헤더 플라스틱 뒤 끝 Z {z_hdr_b:.1f} < 지지판 앞면 {Z_PLATE_F:.1f} (닿지 않음). SD 슬롯 뒷면 Z {Z_SD_B:.1f} = 지지판 앞면 → 당김이 SD 슬롯에서 멈춤 (겹침 0, "
                f"올린 높이에서 지지판이 SD 슬롯 Y {SD_ZONE[2]:.1f}~{SD_ZONE[3]:.1f}를 덮고 면끼리 닿음). PCB 뒷면 소자 < SD 높이 → 닿지 않음"))
    # ③ 내림: 높이 +dz → 0, Z 그대로. 핀은 홈 안에서 위로 (상대) 움직임 → 홈 위로 열림, 바닥은 ② 높이에서 이미 핀 아래
    fin = pin_lo - ybs
    out.append((fin >= dz + PIN_SLOT_CLR - 1e-9 and hdr_x0 >= CLR_SIDE,
                f"지지판 끼우기 ③ {dz:g} 내림: 핀 줄은 홈 안에서 위 끝 쪽으로 (홈 위로 열림), 최종 홈 바닥 Y {ybs:.2f} ↔ 핀헤더 아래 끝 {pin_lo:.2f} = {fin:.2f} "
                f"(= 내림 {dz:g} + 여유 {fin - dz:.2f}). 걸림 탭 → 옆벽 노치 (깊이 {EAR_CUT:g}), 탭 → 바닥 슬롯 (탭은 ② 높이에서 바닥보다 {dz - TONGUE:.1f} 위), "
                f"지지판 앞면은 SD 슬롯 뒷면을 따라 미끄러짐. 핀 끝 납땜 선은 ②~③ 동안 홈 안 (뒤로 곧게 둠)"))
    # 홈 깊어짐: 옆 띠·인서트·덧판
    side = min(x0s - CLR_SIDE, IW - CLR_SIDE - x1s)
    removed = [h for h in TFT_HOLES if h not in PLATE_HOLES]
    out.append((side >= 3.0,
                f"지지판 핀헤더 홈 깊이 {IH - ybs:.2f} (~~{IH - PIN_ZONE[2]:.2f} 수직으로 내림~~), 바닥 Y {ybs:.2f}, 폭 {x1s - x0s:.2f}: 옆 띠 {side:.2f} × {IH - ybs:.1f} "
                f"(걸림 탭 {EAR_W:g} × {EAR_H:g}가 띠 위 끝), 홈 아래 몸통 {ybs:.1f}. 위 인서트 구멍 {len(removed)}곳 (TFT 고정 홀 Y {removed[0][1]:g}, 홈 안) · 위 보강판 {len(removed)}장 뺌"
                if removed else f"지지판 핀헤더 홈 깊이 {IH - ybs:.2f}, 옆 띠 {side:.2f}"))
    return out


def check():
    warn, ok = [], []
    body = (CLR_SIDE, IW - CLR_SIDE, 0.0, IH)
    pp = {k: [p for p in PARTS if p[0] == k] for k in ("P1", "P2", "P3")}
    hole = (HOLE_XC - HOLE_W / 2, HOLE_XC + HOLE_W / 2, HOLE_Y[0], HOLE_Y[1])
    tape1 = (IW - CLR_SIDE - TAPE1_WD, IW - CLR_SIDE, TAPE1_Y[0], TAPE1_Y[1])   # 2026-12-05: 따냄 2 + 붙는 폭 2.5
    tape2 = (CLR_SIDE, CLR_SIDE + TAPE_WD, TAPE2_Y[0], TAPE2_Y[1])
    for k, lst in pp.items():
        for p in lst:
            r = p[2:6]
            if not (r[0] >= body[0] - 1e-6 and r[1] <= body[1] + 1e-6 and r[2] >= body[2] and r[3] <= body[3]):
                if p[7] == "NodeMCU-32S" and r[0] >= CLR_SIDE - 0.5:
                    ok.append(f"{k} {p[7]}: USB-C 끝 X {r[0]:.2f}, 판 가장자리 {CLR_SIDE:g} 밖 {CLR_SIDE - r[0]:.2f} (허용)")
                else:
                    warn.append(f"{k} {p[7]}: 판 몸통 밖으로 나감 {r}")
        for i in range(len(lst)):
            for j in range(i + 1, len(lst)):
                if overlap(lst[i][2:6], lst[j][2:6], 0.3) and {lst[i][7], lst[j][7]} not in ({"SHT45", "SEN6x 브레이크아웃"}, {"레인 브레드보드", "격벽"}):   # 보드 부품이 SHT45 위로 걸침 (높이는 세운 배치 검사에서)
                    warn.append(f"{k} {lst[i][7]} ↔ {lst[j][7]}: 같은 판에서 겹침 (클리어런스 0.3 미만)")
        if k in ("P1", "P2"):
            for p in lst:
                if overlap(p[2:6], hole, 0.3):
                    warn.append(f"{k} {p[7]} ↔ 테이프 힌지·선 컷아웃: 겹침")
                if overlap(p[2:6], tape1, 0.2) and not floats_over_tape(p):
                    warn.append(f"{k} {p[7]} ↔ 테이프 힌지 1: 겹침")
        if k in ("P2", "P3"):
            for p in lst:
                if overlap(p[2:6], tape2, 0.2):
                    warn.append(f"{k} {p[7]} ↔ 테이프 힌지 2: 겹침")
    # 경첩 테이프 위·아래·옆면 들임 (2026-12-12 사용자 A안 + 정정)
    hole_b = (IW - CLR_SIDE - HOLE_W, IW - CLR_SIDE, HOLE_B_Y[0], HOLE_B_Y[1])
    rec2 = (CLR_SIDE, CLR_SIDE + EDGE_REC, REC2_Y[0], REC2_Y[1])
    hit = [f"{k} {p[7]} ↔ 테이프 힌지 1 아래 컷아웃" for k in ("P1", "P2") for p in pp[k] if overlap(p[2:6], hole_b, 0.3)]
    hit += [f"{k} {p[7]} ↔ 테이프 힌지 2 릴리프" for k in ("P2", "P3") for p in pp[k] if overlap(p[2:6], rec2, 0.3)]
    rib_w = []
    for w in WINDOWS:   # 판3 창 ↔ 들인 옆면 (자를 선끼리, 실제 공구로 창 +0.2·바깥선 −0.15)
        wr = (w[1] - w[3] / 2, w[1] + w[3] / 2, w[2] - w[3] / 2, w[2] + w[3] / 2) if w[0] == "c" else w[1:5]
        if wr[3] > rec2[2] and wr[2] < rec2[3]:
            rib_w.append((wr[0] - rec2[1] - POCKET_GROW / 2 - PASS_GROW / 2, [e for e in w[1:] if isinstance(e, str)][0]))
    rib_w = min(rib_w) if rib_w else (99.0, "")
    rib_b = HOLE_B_Y[0] if HOLE_B_Y[0] > 0 else 99.0   # 0 = 아래 변까지 열림 (살 없음, 2026-12-13)
    wg1 = CLR_SIDE + RELIEF - HINGE_TAPE_T
    wg2 = CLR_SIDE + EDGE_REC - HINGE_TAPE_T
    ear_gap = IH - EAR_H_P12 - REC2_Y[1]   # 판2 걸림 탭 13.5 (2026-12-12)
    full = math.sqrt(TOOL_REAL ** 2 / 4 - (TOOL_REAL / 2 - EDGE_REC) ** 2)   # 공구 원이 0.5 턱을 다 만드는 길이
    (warn if hit or rib_b < MIN_RIB or rib_w[0] < MIN_RIB or wg2 < 0.1 or ear_gap < 0.5 or REC_CLR < full else ok).append(
        f"테이프 힌지 위·아래 두 곳 (2026-12-12 사용자 A안): 테이프 힌지 1 위 Y {TAPE1_Y[0]:g}~{TAPE1_Y[1]:g} · 아래 Y {TAPE1B_Y[0]:g}~{TAPE1B_Y[1]:g} "
        f"(아래도 컷아웃 {HOLE_W:g} × {HOLE_B_Y[1] - HOLE_B_Y[0]:.1f} 안에서 감김, Y {HOLE_B_Y[0]:g}~{HOLE_B_Y[1]:g}, {('판 아래 변까지 열림 (모서리 계단 ' + format(HOLE_W, 'g') + ' × ' + format(HOLE_B_Y[1], 'g') + ', 2026-12-13)') if HOLE_B_Y[0] <= 0 else ('판 아래 끝 살 ' + format(rib_b, 'g'))}, NodeMCU 아래 변까지 {11.0 - HOLE_B_Y[1]:.1f}), "
        f"테이프 힌지 2 위 Y {TAPE2B_Y[0]:g}~{TAPE2B_Y[1]:g} · 아래 Y {TAPE2_Y[0]:g}~{TAPE2_Y[1]:g}. "
        f"릴리프 (사용자 정정: 판 옆면을 안쪽으로, 관통 절단만): 테이프 힌지 2 판2·판3 옆면 {EDGE_REC:g} 들임 Y {REC2_Y[0]:g}~{REC2_Y[1]:g} (위·아래 테이프 사이 {TAPE2B_Y[0] - TAPE2_Y[1]:g}라 하나로, 테이프 끝 밖 {REC_CLR:g} ≥ 턱 다 생기는 길이 {full:.2f}) "
        f"→ 테이프 바깥 ↔ 옆벽 {wg2:.1f} (판 ↔ 옆벽 클리어런스 {CLR_SIDE:g}, ~~테이프 {HINGE_TAPE_T:g}가 클리어런스보다 두꺼워 비빔~~). 테이프 힌지 1은 컷아웃 {RELIEF:g} 안에서 감겨 이미 들어감 (테이프 바깥 ↔ 옆벽 {wg1:.1f}, 위·아래 모두). "
        f"부품·컷아웃과 겹침 " + (", ".join(hit) if hit else "없음") + f", 판3 개구부까지 최소 {rib_w[0]:.1f} ({rib_w[1]}), 들임 위 끝 ↔ 걸림 탭 아래 변 {ear_gap:.1f}. ~~부품면 깊이 0.5 포켓 8곳~~")
    ok.append(f"테이프 힌지 접힘 검토 (2026-12-12): 테이프는 한 면(부품면)만 → 테이프 힌지 1 산접기는 테이프가 바깥에서 판 두 장 끝을 감고 (컷아웃 {RELIEF:g} 안, 위·아래 같은 X), "
              f"테이프 힌지 2 골접기는 테이프가 안쪽에서 판2·판3 사이 {GAP2:.1f}를 건넘. 위·아래 테이프가 같은 접는 선 위라 테이프 힌지 하나처럼 접었다 펴짐, 판 끝 모따기 필요 없음 (천 테이프가 90° 모서리를 감음). "
              f"~~양면 (B안)~~: 같은 자리 양면이면 바깥 테이프가 더 길어야 해 180° 안 접힘 (테이프 힌지 1 펼친 클리어런스 약 16.5, 테이프 힌지 2 바깥 약 29 필요)")
    if not warn:
        ok.append(f"같은 판 부품끼리 (클리어런스 0.3), 판 몸통 안, 테이프 힌지·선 컷아웃·테이프 힌지 1(판1·판2), 테이프 힌지 2(판2·판3): 겹침 없음 (부품 {len(PARTS)}개)")
    for kp in KEEP:
        for p in pp["P1"]:
            if overlap(p[2:6], kp[1:5]):
                warn.append(f"P1 {p[7]} ↔ {kp[5]}: 겹침")
    # 판2 부품 ↔ 접힌 판3 부품 (마주 봄): 정면에서 겹치면 높이 합 + 틈이 GAP2 이하여야
    n23 = 0
    for a in pp["P2"]:
        for b in pp["P3"]:
            if overlap(a[2:6], b[2:6]):
                n23 += 1
                s = a[6] + b[6] + WIRE_CLR
                (ok if s <= GAP2 else warn).append(f"판2 {a[7]} ↔ 판3 {b[7]}: 정면 겹침, 높이 합 {s:.2f} vs 클리어런스 {GAP2:.2f}")
    if not n23:
        ok.append(f"판2 ↔ 판3 부품: 정면에서 겹치는 짝 없음 (클리어런스 {GAP2:.1f})")
    for p in pp["P2"]:
        room = GAP2 - p[6]
        if room < 0:
            warn.append(f"판2 {p[7]}: 높이 {p[6]:.2f} > 클리어런스 {GAP2:.2f}")
    for p in pp["P3"]:
        if p[6] + WIRE_CLR > GAP2:
            warn.append(f"판3 {p[7]}: 높이 {p[6]:.2f} > 클리어런스")
    # 판3 창 ↔ 판3 부품 (창 위에 부품 붙이면 안 됨, 자기 센서 창은 제외)
    for w in WINDOWS:
        wr = (w[1] - w[3] / 2, w[1] + w[3] / 2, w[2] - w[3] / 2, w[2] + w[3] / 2) if w[0] == "c" else w[1:5]
        for p in pp["P3"]:
            name = w[4] if w[0] == "c" else w[5]
            if overlap(wr, p[2:6]) and OWN_WIN.get(name) != p[7]:
                warn.append(f"판3 개구부 {name} ↔ {p[7]}: 겹침")
        # 판3 창은 판2 부품 바로 뒤여야 의미 있음 (정보)
    # 판1 ↔ TFT (깊이)
    for lab, zl, zb, h, need in P1_ROWS:
        if lab in ACCEPT_TIGHT:
            ok.append(f"판1 {lab} (받아들임): {zl} 뒤 Z {zb:.1f} ↔ 앞 끝 {Z_P1 - h:.1f} = {Z_P1 - h - zb:.1f} (클리어런스 {WIRE_CLR:g} 없음, 꽉 낌), 격벽 오른쪽 면 ↔ {BB_X[0] - WALL_R[1]:.1f}. "
                      "사용자 2026-12-27 \"빵판은 꽉 끼어도 좋아 괜찮아\". 높이 15·테이프 0.2는 가정 3)")
            continue
        ok.append(f"판1 {lab}: 뒤 장애물 {zl} Z {zb:.1f} + 클리어런스 {WIRE_CLR:g} + 높이 {h:.1f} = {need:.1f} ≤ 판1 앞면 {Z_P1:.1f}")
    # 받침판 ↔ 판1 앞면 (선 여유)
    ok.append(f"TFT 뒤 최대 Z {max(Z_NUT_B, Z_PIN_B):.1f} (인서트를 박을 때 뒤 끝·핀 끝) ↔ 판1 앞면 {Z_P1:.1f}: 판1 부품이 없는 곳 클리어런스 {Z_P1 - max(Z_NUT_B, Z_PIN_B):.1f}")
    # USB 구멍 ↔ 노치·바닥
    uy0, uy1 = USB_Y - USB_HOLE[0] / 2, USB_Y + USB_HOLE[0] / 2
    uz0, uz1 = USB_Z - USB_HOLE[1] / 2, USB_Z + USB_HOLE[1] / 2
    if uy1 > IH - EAR_H_P12 - 2 or uy0 < 1.0:
        warn.append("옆벽 USB 구멍: 노치 또는 바닥에 너무 가까움")
    else:
        ok.append(f"옆벽 USB 구멍 Y {uy0:.1f}~{uy1:.1f}, Z {uz0:.2f}~{uz1:.2f}: 바닥 윗면 위 {uy0:.1f}, 노치 아래 {IH - EAR_H_P12 - uy1:.1f}")
    if uz1 > cut_span(Z_P1, Z_P1 + 2 * TW_REAL)[0] or uz0 < cut_span(Z_PLATE_F, Z_PLATE_F + TW_REAL)[1]:
        warn.append("옆벽 USB 구멍이 판 슬롯 Z 구간에 닿음")
    # 옆벽 노치끼리 (받침판 ↔ 판1+판2 ↔ 판3) 사이 벽 살
    zs = sorted((*cut_span(z0, z1), n) for n, z0, z1 in SLOTS)   # 자를 선 (실제는 한쪽 0.15~0.2 커짐)
    for (a0, a1, an), (b0, b1, bn) in zip(zs, zs[1:]):
        (warn if b0 - a1 < 3.0 else ok).append(f"옆벽 노치 {an} Z {a0:.2f}~{a1:.2f} ↔ {bn} Z {b0:.2f}~{b1:.2f}: 사이 벽 살 {b0 - a1:.2f}")
    ok.append(f"앞벽 안쪽 ↔ 지지판 노치 앞 끝: 벽 살 {zs[0][0]:.2f}")
    # 받침판: 핀 쪽 구멍 ↔ 핀헤더 따냄 살, TFT 볼트 머리(Ø6 가정) ↔ 액정
    # 2026-12-05 사용자: 인서트 구멍 Ø{INS_HOLE} ↔ 핀헤더 창(장원형)·판 가장자리 살 ≥ MIN_RIB (받침판·덧판 같은 창 모양)
    lig = min(slot_dist(hx, hy) for hx, hy in PLATE_HOLES) - INS_HOLE / 2
    edge_l = min(min(hx - CLR_SIDE, IW - CLR_SIDE - hx, hy, IH - hy) for hx, hy in PLATE_HOLES) - INS_HOLE / 2
    (warn if lig < MIN_RIB - 1e-9 or edge_l < MIN_RIB else ok).append(
        f"지지판·보강판 인서트 구멍 Ø{INS_HOLE:g} ×{len(PLATE_HOLES)} (아래, 위 2곳은 깊어진 홈과 겹쳐 뺌) ↔ 핀헤더 홈 (위로 열림, X {PIN_SLOT[0]:.2f}~{PIN_SLOT[1]:.2f}, 바닥 Y {PIN_SLOT[2]:.2f}, 바닥 모서리 R {PIN_WIN_H / 2:g} ≥ 공구 반지름, ~~닫힌 장원형 개구부~~): "
        f"살 {lig:.2f} ≥ {MIN_RIB:g} (~~사각 개구부 0.97~~), 판 가장자리까지 {edge_l:.2f}. 핀 0.64 ↔ 개구부 가장자리 {PIN_WIN_H / 2 - 0.32:.2f} (홈 바닥 쪽) ≥ 핀 끝 납땜 선 반지름 {WIRE_D / 2:.2f} (선은 판 뒤로 곧게)")
    # 덧판 (2026-12-05 사용자): 인서트가 포맥스 4를 묾, 받침판 안, 뒤 장애물(판1 부품·TFT 핀 선)과 안 부딪힘
    dsh = plate_doublers()
    in_body = all(CLR_SIDE - 1e-9 <= min(p[0] for p in pts) and max(p[0] for p in pts) <= IW - CLR_SIDE + 1e-9
                  and 0.0 <= min(p[1] for p in pts) and max(p[1] for p in pts) <= IH for pts, _h in dsh)
    under, stub = [], []
    for (x0, x1, y0, y1), (hx, hy) in zip(DBL_RECTS, PLATE_HOLES):
        for p in pp["P1"]:
            if overlap(p[2:6], (x0, x1, y0, y1)):
                under.append((Z_P1 - p[6] - Z_DBL_B, p[7]))
            if overlap(p[2:6], (hx - INS_D / 2, hx + INS_D / 2, hy - INS_D / 2, hy + INS_D / 2)):
                stub.append((Z_P1 - p[6] - Z_NUT_B, p[7]))
    gmin, smin = (min(under) if under else None), (min(stub) if stub else None)
    bad = not in_body or (gmin and gmin[0] < WIRE_D - 1e-9) or (smin and smin[0] < WIRE_CLR - 1e-9) or INS_GRIP < 4.0 - 1e-9
    (warn if bad else ok).append(
        f"보강판 {DBL_T:g}T {DBL_W:g} × {DBL_W:g} ×{len(dsh)} (지지판 뒤 접착, Z {Z_PLATE_B:g}~{Z_DBL_B:g}, 아래 인서트 둘레만, ~~위 2장 홈 모서리 컷아웃~~): "
        f"인서트 M3 × {INS_L:g} 3)가 포맥스 {INS_GRIP:g} (지지판 {TP:g} + 보강판 {DBL_T:g})를 묾, 앞 돌출 {TFT_SPACER:.1f} (SD 높이), 뒤 {INS_BACK:.1f} → 인서트 뒤 끝 Z {Z_NUT_B:.1f} (인서트는 지금 안 박음, 볼트로 바꿀 때 값). "
        f"지지판 몸통 안 {'예' if in_body else '아니오'}. "
        + (f"보강판 뒤 ↔ 판1 부품 앞 끝 가장 좁은 클리어런스 {gmin[0]:.2f} ({gmin[1]}) ≥ TFT 핀 선 Ø{WIRE_D:g} (선이 위 보강판 위로 지나도 됨)" if gmin else "보강판 뒤에 판1 부품 없음")
        + (f", 인서트 뒤 끝 ↔ {smin[1]} {smin[0]:.2f} ≥ 클리어런스 {WIRE_CLR:g} (선은 인서트 끝 Ø{INS_D:g}을 비켜 감)" if smin else ""))
    # 화면 유리 ↔ 앞벽 창 (2026-12-12 사용자): 유리 앞면 평평, TFT는 양면 테이프로 앞벽 안쪽에
    tape_d = Z_TFT_PCB - 0.0
    (warn if abs(tape_d - TFT_TAPE_T) > 0.05 or Z_TFT_PCB < 0 else ok).append(
        f"화면 유리 ↔ 앞벽: 유리 앞면 Z {Z_LCD_F:g} = 앞벽 바깥면 (평평), 유리 {TFT_LCD_T:g} 중 {GLASS_IN:g}가 개구부 안 → PCB 앞면 ↔ 앞벽 안쪽 {tape_d:g} = 양면 테이프 {TFT_TAPE_T:g} "
        f"(유리 밖 PCB 띠 핀 쪽 {TFT_LCD_X0:g} · 반대쪽 {TFT_L - TFT_LCD_X0 - TFT_LCD_L:g}). 앞벽은 유리 옆면만 둘러쌈 (개구부 = 유리 + {TFT_WIN_M:g}/쪽, 자를 선 {TFT_WIN_M - FIT_LEN:g}/쪽 규칙 4, 네 모서리 도그본 없음 → 칼로 직각) "
        f"→ 터치 면을 안 누름. ~~앞벽 안쪽 ↔ 터치 면 클리어런스 0.5~~")
    hh = tape_d
    ok.append(f"볼트 없음 (2026-12-12 사용자: 양면 테이프). 인서트 구멍 Ø{INS_HOLE:g} × {len(PLATE_HOLES)} (아래)·보강판 {len(PLATE_HOLES)}장은 남겨 둠 (나중에 볼트로 바꿀 여지), 인서트는 지금 박지 않음 "
              f"(박으면 앞 돌출 {TFT_SPACER:.1f}이 지지판을 내릴 때 PCB 뒷면을 긁음). 볼트로 바꾸면: 머리 자리 PCB 앞 ↔ 앞벽 {hh:g} → 둥근 머리 1.65~2.1 3) 안 들어감 "
              f"(접시머리 + PCB 접시 가공, 또는 앞벽에 머리 구멍)")
    # 받침판 끼우는 길 전 구간 (2026-12-12 사용자: 최종 자리만 보던 검사가 내려오는 동안 핀과 부딪히는 것을 놓침)
    # ① 핀 끝 뒤에서 귀를 옆벽 위 끝(노치 입구 Y IH)에 걸침 ② 그 높이에서 앞으로 당김 ③ PLATE_DROP 내림
    if TFT_HEADER_UP:
        pv = plate_path_check()
        for good, msg in (pv[3:] if TFT_SOLDER else pv):   # 직접 납땜: 끼우는 길 ①~③은 tft_solder_check (핀 없음), 홈 크기만
            (ok if good else warn).append(msg)
    for good, msg in pen_check():
        (ok if good else warn).append(msg)
    for good, msg in (tft_solder_check() if TFT_SOLDER else tft_jumper_check() + bundle_pin_check()):
        (ok if good else warn).append(msg)
    if P12_NOTCH:   # 점퍼 안 B: 판1+판2 위 따냄
        n4 = (P12_NOTCH[0], P12_NOTCH[1], P12_NOTCH[2], IH)
        nb = [p[7] for p in pp["P1"] if overlap(p[2:6], n4)]
        zo = [p for p in pp["P2"] if overlap(p[2:6], n4)]
        side = (P12_NOTCH[0] - CLR_SIDE, IW - CLR_SIDE - P12_NOTCH[1])
        neck = IW - CLR_SIDE - HOLE_W - P12_NOTCH[1]
        (warn if nb else ok).append(
            f"판1+판2 위 컷아웃 X {P12_NOTCH[0]:g}~{P12_NOTCH[1]:g} × Y {P12_NOTCH[2]:g}~{IH:g} (점퍼 안 B): 위 탭·뚜껑 슬롯 없음, 남는 띠 왼 {side[0]:g} · 오른 {side[1]:g} × {IH - P12_NOTCH[2]:g} (걸림 탭 {EAR_H_P12:g}가 붙은 곳, 노치가 잡음). "
            f"오른 띠는 아래가 테이프 힌지 1 컷아웃 (Y {HOLE_Y[0]:g}~{HOLE_Y[1]:g})이라 몸통과 {neck:g} 폭으로만 이어짐. 판1 부품 " + (", ".join(nb) + " 컷아웃과 겹침" if nb else "모두 컷아웃 아래"))
        for p in zo:
            pins = [y for _n, x, y in ZE_PINS if n4[0] <= x <= n4[1] and y > P12_NOTCH[2]] if p[7] == "ZE07-CO" else []
            ok.append(f"판2 {p[7]} 위 끝 Y {p[5]:.1f} > 컷아웃 {P12_NOTCH[2]:g} → PCB {p[5] - P12_NOTCH[2]:.1f}가 컷아웃 위로 나옴"
                      + (f", 판 없는 핀 {len(pins)}개 (Y {', '.join(f'{y:.1f}' for y in pins)})" if pins else "")
                      + f" (2026-12-12 SEN68 위 끝까지 내림 → 2026-12-25 사용자 \"3mm 올리기\", 핀·선은 굽혀 정리)")
            # 2026-12-25: 위 컷아웃으로 TFT 점퍼를 꽂을 때 (하우징이 위에서 핀 줄 Y까지 내려옴) 뒤쪽 한계 = 컷아웃에 드러난 ZE07 핀 끝
            if TFT_JUMPER and not TFT_SOLDER and p[7] == "ZE07-CO":
                tip = Z_TFT_BACK + TFT_HDR_H + TFT_PIN_LEFT
                need = DUPONT_L + 2 * WIRE_D
                inway = [n for n, x, y in ZE_PINS if y + 0.32 > _pin_row - DUPONT_W / 2 and _hc - 7 * DUPONT_W < x < _hc + 7 * DUPONT_W]
                pz = ze_z(ZE_PIN_L)
                back = tip + DUPONT_L                # 꽂기 시작할 때 하우징 뒤 끝
                # 하우징 14개마다 선 축 (선 반지름 + 핀 반폭 0.32 + 테이프) 바로 뒤에 있는 핀. 없으면 칩 높이가 한계 (칩 자리를 모르니 컷아웃 안에 있다고 봄)
                hit, near = [], []
                for k in range(14):
                    hx = _hc + (k - 6.5) * DUPONT_W
                    for n, x, y in ZE_PINS:
                        w_ = WIRE_D / 2 + 0.32 + (ZE_TAPE_T if n in ZE_TAPE else 0.0)
                        if n in inway and abs(x - hx) < w_:
                            (hit if abs(y - _pin_row) < w_ else near).append((hx, n, _pin_row - y))
                room = ze_z(max([ze_pin_len(n) for _h, n, _d in hit] + [ZE_CHIP_H])) - tip
                (warn if room < need - 1e-9 else ok).append(
                    f"TFT 점퍼 꽂을 자리 (ZE07 {'·'.join(map(str, ZE_GONE))}번 제거, 사용자 2026-12-25 \"6번은 제거할게\"): 선 축 바로 뒤 핀 "
                    f"{', '.join(f'{n}번 (X {hx:.1f}, 남은 길이 {ze_pin_len(n):g})' for hx, n, _d in hit) or '없음'} → TFT 핀 끝 Z {tip:.1f} ↔ {tip + room:.2f} = {room:.2f}, "
                    f"필요 {need:.1f} (하우징 {DUPONT_L:g} + 선 꺾임 {2 * WIRE_D:.1f} 3)), 여유 {room - need:.2f}. 한계 = 아랫면 칩 약 {ZE_CHIP_H:g} (뿌리 받침 {ZE_PIN_BASE:g}까지는 {ze_z(ZE_PIN_BASE) - tip:.2f}). "
                    f"선을 뒤·위·양옆 어디로 꺾어도 됨")
                # 축 아래로 비켜 있는 5·7번: 선을 아래로 꺾으면 마주 봄. 굽힘 바깥 호가 핀 위 모서리에서 뒤로 나온 깊이 ≤ 하우징 뒤 끝 ↔ 핀 끝
                for hx, n, d_ in near:
                    e = d_ - 0.32 - (ZE_TAPE_T if n in ZE_TAPE else 0.0)      # 선 축 → 핀 위 모서리 (테이프 포함)
                    dep = lambda R: math.sqrt(max((R + WIRE_D / 2) ** 2 - max(R - e, 0.0) ** 2, 0.0))
                    rmax = max([R / 10 for R in range(1, 100) if dep(R / 10) <= pz - back - 0.3] or [0])
                    (warn if e - WIRE_D / 2 < 0.1 else ok).append(
                        f"X {hx:.1f} 하우징 뒤 ZE07 {n}번 핀: 선 축 아래로 비켜 있음 (테이프 {ZE_TAPE_T:g} 3) 감고 선과 {e - WIRE_D / 2:.2f}). "
                        f"꽂을 때 선을 아래로 꺾으면 하우징 뒤 끝 ↔ 핀 끝 {pz - back:.2f}라 굽힘 반경 {rmax:.1f}까지만 됨 → 아래로 꺾지 않음")
                end = Z_TFT_BACK + JUMPER_Z
                (warn if pz - end < 1.0 else ok).append(
                    f"다 꽂은 뒤: 점퍼 하우징·선 끝 Z {end:.1f} (실측 {JUMPER_Z:g}) ↔ ZE07 5·7번 핀 끝 {pz:.2f} = {pz - end:.2f}, 하우징 뒤 금속 (Z {Z_TFT_BACK + TFT_HDR_H + DUPONT_L:.1f})까지 {pz - Z_TFT_BACK - TFT_HDR_H - DUPONT_L:.2f}. "
                    f"핀 끝은 판2 앞면 {Z_P2:g}보다 {pz - Z_P2:.2f} 안쪽 → 접을 때 판1에 안 닿고, 어셈블리를 내릴 때 TFT 핀과 {pz - tip:.2f} 뗌")
    # 판1 ZE07 핀 끝 따냄
    for x0, x1, y0, y1, lab in P1_CUTS:
        r = (x0, x1, y0, y1)
        bad = [p[7] for p in pp["P1"] if overlap(p[2:6], r, 0.3)] + [kp[5] for kp in KEEP if overlap(kp[1:5], r)]
        lig = min(HOLE_XC - HOLE_W / 2 - x1, IH - y1, x0 - CLR_SIDE)
        if bad:
            warn.append(f"판1 컷아웃 {lab} ↔ {', '.join(bad)}: 겹침")
        (warn if lig < 1.0 else ok).append(
            f"판1 컷아웃 {lab}: X {x0:.2f}~{x1:.2f}, Y {y0:.2f}~{y1:.2f}, 판1 부품·안테나 비움과 겹침 {'있음' if bad else '없음'}, "
            f"선 컷아웃·판 끝과 살 {lig:.2f}")
    def _segs(pts):
        h = ZE_WIRE_W / 2
        return [(min(a[0], b[0]) - h, max(a[0], b[0]) + h, min(a[1], b[1]) - h, max(a[1], b[1]) + h) for a, b in zip(pts, pts[1:])]
    wb = sorted({p[7] for r in _segs(ZE_WIRE)  for p in pp["P1"] if overlap(p[2:6], r, 0.3)}
                | {kp[5] for r in _segs(ZE_WIRE) for kp in KEEP if overlap(kp[1:5], r)})
    (warn if wb else ok).append(f"ZE07 Vin·GND 선 판1 앞 (테이프 힌지·선 컷아웃 → 전원 레인 하우징 끝, 묶음 폭 {ZE_WIRE_W:g} 3)): 판1 부품과 겹침 " + (", ".join(wb) or "없음"))
    segs2 = _segs(ZE_WIRE_P2[1:])
    wb2 = sorted({p[7] for r in segs2 for p in pp["P2"] if p[7] != "ZE07-CO" and overlap(p[2:6], r, 0.3)})
    can_r = ZE_CAN_D / 2
    can_gap = min(r[0] for r in segs2) - (ZE_C[0] + can_r)
    (warn if wb2 or can_gap < 0 else ok).append(
        f"ZE07 선 캔 쪽 (핀 땜 자리 X {_ux:.2f}, Y {min(_uys):.1f}~{max(_uys):.1f} → 테이프 힌지·선 컷아웃 X {HOLE_XC:g}): 판2 부품과 겹침 " + (", ".join(wb2) or "없음")
        + f", 캔 Ø{ZE_CAN_D:g} 옆 클리어런스 {can_gap:.2f}, 판3 개구부 Ø{ZE_GAS_WIN:g}(캔 가운데)과 무관")
    # SEN68 케이블: 몸체 옆 (Ø6 쪽 긴 변)으로 꺾여 나갈 틈
    side_low = [p for p in pp["P3"] if p[7] not in ("SEN68", "SEN6x 브레이크아웃") and p[3] <= SEN_CABLE_X and overlap((p[2], p[3], p[4], p[5]), (BRK_X0, SEN_CABLE_X, SEN_CONN_R[2], SEN_CONN_R[3]))]
    over = GAP2 - max([BRK_TOP] + [p[6] for p in side_low])          # 세운 보드 윗변 위 ↔ 판2
    bend_x = SEN_CABLE_X - BRK_PCB_X                                  # SEN68 옆면 ↔ GH 커넥터 (보드 두께 + 테이프)
    low = (SEN_CONN_R[2], BRK_Y0)                                     # 보드 아래 끝보다 아래로 남는 옆쪽
    (warn if SEN_CABLE_RIGHT or over < CABLE_BEND or bend_x < CABLE_BEND else ok).append(
        f"SEN68 선 나가는 곳 (사용자 2026-12-25 \"두 공간 중 하나는 비어있어야해\"): 커넥터 Y ≈{SEN_CONN_R[2]:.1f}~{SEN_CONN_R[3]:.1f} (2026-12-26 사진 + 데이터시트 그림 1, ~~{SEN_Y0 + 23.2:.1f}~{SEN_Y0 + 38.2:.1f}~~). "
        f"SEN68 옆면은 Y {SEN_Y0 + SEN_NOTCH[0]:g}~{SEN_Y0 + SEN_NOTCH[1]:.1f}, 판3에서 {TAPE_T + SEN_NOTCH[2]:g} 위로 열려 있고 (그림 8), 세운 보드는 Y {BRK_Y0:g} 위 → 보드 아래 Y {low[0]:.1f}~{low[1]:.1f}의 빈 옆쪽으로 바로 나옴 → "
        f"보드 앞면 쪽으로 올라가 GH에 꽂음 (옆면 ↔ GH 커넥터 {bend_x:.1f}, 보드 윗변 위 ↔ 판2 {over:.2f} ≥ {CABLE_BEND:g} 3))")
    # 2026-12-26 사용자 사진: 남는 SEN68 선을 몸체에 감아 천 테이프로 묶음 → 면 B ↔ 판2 틈과 비교
    b_gap, r_gap = GAP2 - TAPE_T - SEN_H, IW - SEN_X0 - SEN_W
    lay1, lay2 = WIRE_D + CLOTH_T, 2 * WIRE_D + CLOTH_T
    ok.append(f"SEN68 남는 선 = 몸체에 감아 천 테이프로 정리 (사용자 2026-12-26 \"1~2mm 남는 부분에 선이 길어서 감아서 정리해두었어.\"): 필요한 두께는 선 한 겹 {WIRE_D:g} + 천 테이프 {CLOTH_T:g} 3) = {lay1:.1f}, 엇갈린 두 겹 {lay2:.1f} ↔ 면 B ↔ 판2 도면 {b_gap:.1f}, 실물 1~2 (사용자). "
              f"→ 틈이 {lay1:.1f} 이상이면 한 겹은 들어감, 두 겹은 틈 2라도 {lay2 - 2:.1f} 모자람 (커넥터 홈 안으로 들어간 선은 안 셈). 옆으로 나온 고리 (사진에서 약 3) ↔ SEN68–옆벽 {r_gap:.1f}. 접을 때 확인할 것: 판3이 끝까지 접히는지, 선이 눌리지 않는지. 천 테이프가 지나는 면은 막힌 부분이라 공기 구멍과 무관 (사용자)")
    gx0, gx1, gy0, gy1, gd0, gd1 = GH_SLACK
    gb = 3 * WIRE_D                                   # 6가닥 다발 2 × 3 → 폭 3.3
    w_, h_, r_ = gy1 - gy0 - gb, gd1 - gd0 - gb, 5.0
    turn = 2 * (w_ + h_) - 8 * r_ + 2 * math.pi * r_
    turns = int((gx1 - gx0) / gb)
    slack_o = [("SCD41", (SCD_X0, SCD_X0 + SCD_FW, SCD_Y0, SCD_Y0 + SCD_FH), GAP2 - SCD_H, GAP2), ("SHT45", (SHT_X0, SHT_X0 + SHT_W, SHT_Y0, SHT_Y1), 0, TAPE_T + SHT_T),
               ("SEN68", (SEN_X0, SEN_X0 + SEN_W, SEN_Y0, SEN_Y0 + SEN_L), 0, TAPE_T + SEN_H), ("SEN6x 보드", (BRK_X0, BRK_X1, BRK_Y0, BRK_Y1), BRK_ZB, GAP2),
               ("QT③ 플러그", QT3A_PLUG, *QT_SHT_Z)]
    sl_bad = [n for n, r, a, b in slack_o if overlap(r, (gx0, gx1, gy0, gy1), 0.3) and a < gd1 and gd0 < b]
    sl_bad += [w[-2] for w in WINDOWS if overlap((w[1] - w[3] / 2, w[1] + w[3] / 2, w[2] - w[3] / 2, w[2] + w[3] / 2) if w[0] == "c" else tuple(w[1:5]), (gx0, gx1, gy0, gy1))]
    (warn if sl_bad or turns < 1 else ok).append(
        f"SEN68 남는 선 예비 자리 (감은 채로 안 접힐 때만) = SEN6x 보드 바로 아래 (커넥터가 열린 옆쪽): X {gx0:g}~{gx1:g} × Y {gy0:g}~{gy1:g} × 판3에서 {gd0:g}~{gd1:g} ({gx1 - gx0:.1f} × {gy1 - gy0:g} × {gd1 - gd0:.1f}). "
        f"6가닥 다발 (2 × 3, 폭 {gb:.1f})을 세로 고리로 1바퀴 약 {turn:.0f}, {turns}바퀴 약 {turns * turn:.0f} mm까지. 부품·개구부와 겹침 {', '.join(sl_bad) or '없음'} (SCD41과 {gx0 - SCD_X0 - SCD_FW:.1f}, SEN68 옆면 홈과 {SEN_X0 - gx1:g}, 바닥 통기구에서 {gy0:g} 위, 팬·공기 구멍은 판3 쪽이라 안 막음)")
    # 2026-12-26 사용자 사진: 레인 ↔ 판3 QT 케이블 2개의 남는 길이를 ZE07 캔 둘레에 감음
    cr_, (nr, nh) = ZE_CAN_D / 2, COIL_N
    c_out = nr * WIRE_D
    r_sen = ZE_C[1] - cr_ - (SEN_Y0 + SEN_L)
    r_brk = math.hypot(ZE_C[0] - QT1_PLUG[1], ZE_C[1] - QT1_PLUG[3]) - cr_
    r_sht = math.hypot(ZE_C[0] - QT2_PLUG[1], ZE_C[1] - QT2_PLUG[3]) - cr_
    d_pcb = GAP2 - ZE_LIFT - ZE_PCB                   # ZE07 PCB 캔 쪽 면 (판3에서)
    h_low = d_pcb - QT_BRK_Z[1]                       # QT① 플러그보다 PCB 쪽으로 남는 높이
    c_top = IH - (ZE_C[1] + cr_ + c_out)
    turn_z = 2 * math.pi * (cr_ + c_out / 2)
    z_coil = Z_P2B + ZE_LIFT + ZE_PCB
    c_bad = [n for n, v in (("SEN68 위 끝", r_sen - c_out), ("높이", h_low - nh * WIRE_D), ("뚜껑", c_top), ("TFT 선", z_coil - Z_P1)) if v < 0.3]
    (warn if c_bad or nr * nh < 8 else ok).append(
        f"ZE07 캔 둘레에 감은 QT①·② (8가닥, 2026-12-26 사진): 캔 ↔ SEN68 위 끝 {r_sen:.2f} · QT① 플러그 {r_brk:.2f} (판3에서 {QT_BRK_Z[0]:.1f}~{QT_BRK_Z[1]:.1f}) · QT② 플러그 {r_sht:.2f} · 뚜껑 {IH - ZE_C[1] - cr_:.2f}. "
        f"QT① 플러그 아래로 ZE07 PCB까지 {h_low:.2f} → PCB에 붙여 {nr} × {nh}가닥 (옆 {c_out:.1f} × 높이 {nh * WIRE_D:.1f})으로 모아 1바퀴 (약 {turn_z:.0f} mm)면 SEN68 {r_sen - c_out:.2f}, 뚜껑 {c_top:.2f}, TFT 선 통로 (판1 앞) {z_coil - Z_P1:.1f} 남음"
        + (f" — 모자람 {c_bad}" if c_bad else "") + f". 한 줄로 느슨하게 퍼지면 (사진에서 캔 밖 약 5~6 3)) SEN68 위 끝에 {5 - r_sen:.1f}~{6 - r_sen:.1f} 걸림. 2바퀴는 안 들어감 (16가닥 > {nr * nh}). 캔 윗면·판3 Ø{ZE_GAS_WIN:g} 구멍은 안 막음")
    # SEN68 판3 테이프 (2026-12-04 사용자): 면 A가 판3 창을 바로 봄, 면 B ↔ 판2 여유
    sen = [p for p in pp["P3"] if p[7] == "SEN68"][0]
    sen_back = GAP2 - sen[6]
    (warn if sen_back < WIRE_CLR - 1e-9 else ok).append(
        f"SEN68 판3에 테이프 {TAPE_T:g}: 면 A가 판3 개구부 ({SEN_WIN_TXT}) 바로 위 (테이프는 개구부·구멍을 피해 붙임), 면 B(커넥터 쪽) ↔ 판2 {sen_back:.1f}, "
        f"판2 부품과 정면 겹침 없음. 판2 X {sen[2]:g}~{sen[3]:g} · Y {sen[4]:g}~{sen[5]:g}는 비어 있음 (판2 재배치 2026-12-05: SCD41 세로, ZE07 벽 쪽 — 아래 항목)")
    # 통기구 ↔ 바닥·뚜껑 슬롯, 옆벽
    for (vz0, vz1), where in ((VENT_Z, f"판2 뒤 {Z_P2B:g} ~ 판3 {Z_P3:g} 사이"), (VENT_FZ, f"앞 칸: 지지판 {Z_PLATE_B:g} ~ 판1 {Z_P1:g} 사이, 2026-12-05 추가")):
        # 실제 모양: 슬롯 = 판 자리 z0~z1 (틈 0), 통기구 끝은 PASS_GROW/2씩 커짐
        a0, a1 = vz0 - PASS_GROW / 2, vz1 + PASS_GROW / 2
        near = min(min(abs(a0 - z1), abs(z0 - a1)) for _n, z0, z1 in FLOOR_SLOTS + LID_SLOTS)
        vbad = [n for n, z0, z1 in FLOOR_SLOTS + LID_SLOTS if a0 < z1 + VENT_RIB - 1e-9 and z0 - VENT_RIB + 1e-9 < a1]
        (warn if vbad or vz1 - vz0 < 2 * VENT_W or VENT_W < TOOL_D - 1e-9 or VENT_PITCH - VENT_W < VENT_RIB - 1e-9 else ok).append(
            f"통기구 {len(VENT_X)}개 × 2 (뚜껑·바닥), {VENT_W:g} × {vz1 - vz0:.1f}, X {VENT_X[0] - VENT_W / 2:g}~{VENT_X[-1] + VENT_W / 2:g}, "
            f"Z {vz0:.2f}~{vz1:.2f} ({where}): 폭 {VENT_W:g} ≥ 공구 {TOOL_D:g}, 사이 살 {VENT_PITCH - VENT_W:g} ≥ {VENT_RIB:g} (~~2~~), 슬롯과 실제 살 {near:.2f}, 옆벽과 {VENT_X[0] - VENT_W / 2:g}"
            + (f" — 겹침 {vbad}" if vbad else ""))
    # STEMMA QT 케이블 3개 (2026-12-25 세운 배치): 길이·규격
    for nm, route, to, fx in (("QT①", QT1_ROUTE, "SEN6x 보드 위 → 레인 (판1, 점퍼 핀 꽂음)", QT_FIXED), ("QT②", QT2_ROUTE, "SHT45 위 → 레인 (판1, 점퍼 핀 꽂음)", QT_FIXED),
                              ("QT③", QT3_ROUTE, "SHT45 아래 → SCD41 4핀 (끝 잘라 납땜)", QT_FIXED)):
        L, need, std = qt_len(route, QT_RISE[nm], fx)
        extra = ""
        if nm != "QT③":   # 판1 팬 → 칸 하우징 끝까지 (점퍼 4가닥 중 가장 긴 것)
            fan = max(sum(math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(q, q[1:])) for _n, sg in WIRES for k, q in sg
                      if k == "P1" and q[0] in QT_FAN_STARTS[nm])
            L += fan
            need = L * QT_MARGIN
            std = fx if need <= fx else None
            extra = f" (판1 팬 → 칸 {fan:.0f} 포함)"
        kind = "케이블 종류 확인 필요" if nm == "QT③" else "암-점퍼, 사용자 케이블"
        in_turn = 2 * math.pi * (ZE_CAN_D / 2 + WIRE_D / 2)
        rest = "잘라 냄" if nm == "QT③" else f"ZE07 캔 둘레에 1바퀴 (안쪽 줄 {in_turn:.0f}, 바깥 줄 {in_turn + 4 * math.pi * WIRE_D:.0f}. 1바퀴에 모자라면 캔 왼쪽 빈 곳에 접어 둠)"
        (warn if std is None else ok).append(
            f"STEMMA QT 케이블 {nm} {to}: 펼친 경로 + 테이프 힌지 클리어런스 + 플러그 높이 {QT_RISE[nm]:.1f}{extra} = {L:.0f}, +{(QT_MARGIN - 1) * 100:.0f} % = {need:.0f} "
            + (f"≤ {fx} mm ({kind}), 남는 약 {fx - L:.0f}는 {rest}" if std else f"> {fx} mm 모자람"))
    def zr(h_from_p2):   # 판2 부품 높이 → 판3에서 Z 구간
        return (GAP2 - h_from_p2, GAP2)
    hits = []
    zpair = lambda a, b: a[0] < b[1] and b[0] < a[1]
    obst = [("SEN68", (SEN_X0, SEN_X0 + SEN_W, SEN_Y0, SEN_Y0 + SEN_L), (0.0, TAPE_T + SEN_H)),
            ("SCD41", (SCD_X0, SCD_X0 + SCD_FW, SCD_Y0, SCD_Y0 + SCD_FH), zr(SCD_H)), ("SCD41 받침", tuple(RISER_R), zr(TAPE_T + RISER_H)),
            ("ZE07 PCB", (ZE_X0, ZE_X0 + ZE_L, ZE_Y0, ZE_Y0 + ZE_W), (GAP2 - ZE_LIFT - ZE_PCB, GAP2)), ("GH 플러그", GH_BOX, (BRK_TOP, GAP2)),
            ("SHT45 보드", (SHT_X0, SHT_X0 + SHT_W, SHT_Y0, SHT_Y1), (0.0, TAPE_T + PCB_T)), ("SEN6x 보드", (BRK_PCB_X, BRK_X1, BRK_Y0, BRK_Y1), (BRK_ZB, BRK_TOP))]
    for i, (nm, _bd, pl, pz) in enumerate(QT_PLUGS):
        hits += [f"{nm} ↔ {lab}" for lab, rr, z in obst if overlap(pl, rr) and zpair(pz, z)]
        hits += [f"{nm} ↔ {n2}" for n2, _b2, p2, z2 in QT_PLUGS[i + 1:] if overlap(pl, p2) and zpair(pz, z2)]
    (warn if hits else ok).append(f"QT 플러그 3곳 (보드 변 밖 {QT_PLUG_L:g}, SHT45 쪽 판3에서 Z {QT_SHT_Z[0]:.1f}~{QT_SHT_Z[1]:.1f}, SEN6x 보드 쪽 {QT_BRK_Z[0]:.1f}~{QT_BRK_Z[1]:.1f}) ↔ SEN68·SCD41·받침·ZE07 PCB·GH·두 보드·서로: "
                                  + (", ".join(hits) or f"겹침 없음 (QT③ 앞 끝 Y {QT3A_PLUG[2]:.1f} ↔ SCD41 위 끝 {SCD_Y0 + SCD_FH:g} = {QT3A_PLUG[2] - SCD_Y0 - SCD_FH:.1f}, QT①이 QT② 플러그 위를 {QT_BRK_Z[0] - QT_SHT_Z[1]:.1f} 떠서 건넘)"))
    # ZE07 캔 (판2 위 원기둥): 플러그 X 폭에서 캔 아래 끝까지 거리
    can_z = zr(ZE_H)
    can_t = []
    for nm, y1_, pl, pz in (("QT①", BRK_Y1, QT1_PLUG, QT_BRK_Z), ("QT②", SHT_Y1, QT2_PLUG, QT_SHT_Z)):
        lo = min([ZE_C[1] - math.sqrt((ZE_CAN_D / 2) ** 2 - (x - ZE_C[0]) ** 2) for x in (pl[0], pl[1]) if abs(x - ZE_C[0]) < ZE_CAN_D / 2], default=IH)
        can_t.append((nm, lo - y1_, can_z[0] < pz[1]))
    ze_hit = [n for n, fr, zz in can_t if fr < QT_PLUG_L and zz]
    (warn if ze_hit or BRK_Y1 > BRK_Y_MAX else ok).append(
        f"QT 플러그 ↔ ZE07 캔 (판2, 판3에서 Z {can_z[0]:.1f}~): 입구 ↔ 캔 아래 끝 " + ", ".join(f"{n} {'캔 옆 (X 안 겹침)' if fr > 20 else f'{fr:.1f}'}" for n, fr, _z in can_t)
        + f" (꽂을 여유 {QT_PLUG_L:g} 3)). SEN6x 보드 위 끝 Y {BRK_Y1:g} ≤ {BRK_Y_MAX:g} (넘으면 접을 때 플러그가 캔에 닿음)" + (f" — 닿음 {ze_hit}" if ze_hit else ""))
    # 판 사이 선은 경첩 테이프(따냄) 구간 안 (2026-12-05 사용자)
    crossings = [("QT① (레인)", "테이프 힌지 2", QT1_CROSS_Y, TAPE2_Y), ("QT② (레인)", "테이프 힌지 2", QT2_CROSS_Y, TAPE2_Y), ("QT③ (SCD41)", "테이프 힌지 2", QT3_CROSS_Y, TAPE2_Y),
                 ("QT① (레인)", "테이프 힌지 1 컷아웃", QT1_SLIT_Y, (HOLE_Y[0], HOLE_Y[1])),
                 ("QT② (레인)", "테이프 힌지 1 컷아웃", QT2_SLIT_Y, (HOLE_Y[0], HOLE_Y[1])),
                 ("ZE07 3가닥 (판2 쪽)", "테이프 힌지 1 컷아웃", ZE_WIRE_P2[-1][1], (HOLE_Y[0], HOLE_Y[1])),
                 ("ZE07 3가닥 (판1 쪽)", "테이프 힌지 1 컷아웃", ZE_WIRE[0][1], (HOLE_Y[0], HOLE_Y[1]))]
    bad = [f"{n} Y {y:g} ↔ {h} {r[0]:g}~{r[1]:g}" for n, h, y, r in crossings if not (r[0] + 0.5 <= y <= r[1] - 0.5)]
    (warn if bad else ok).append("판 사이 선은 테이프 힌지·컷아웃 구간 안 (양 끝 0.5 이상): "
                                 + (", ".join(bad) if bad else "; ".join(f"{n} Y {y:g} ⊂ {h} {r[0]:g}~{r[1]:g}" for n, h, y, r in crossings)))
    mod = (MCU_X0 + MCU_L - MCU_MOD_W, MCU_X0 + MCU_L, MCU_Y0, MCU_Y0 + MCU_W)   # ESP-32S 모듈 (안테나 오른쪽 끝) 3)
    ams = AMS_ST[:4]
    # 470µF·HW-764 (2026-12-27): 위 컷아웃 아래, 분압 예정 자리 ↔ 지지판
    cap_ = CAPS_P1[0]
    div_front = Z_P1 - DIV_Z[1] - Z_PLATE_B
    (ok if cap_[3] <= P12_NOTCH[2] - 0.5 and div_front >= WIRE_CLR else warn).append(
        f"{CAP_UF}µF Ø{CAP_D:g} × {CAP_LEN:g} (HW-764에 납땜, 가로로 누움) X {cap_[0]:.1f}~{cap_[1]:.1f} · Y {cap_[2]:.2f}~{cap_[3]:.2f}: 위 컷아웃 {P12_NOTCH[2]:g}까지 {P12_NOTCH[2] - cap_[3]:.2f}, 앞 끝 ↔ 지지판 {Z_P1 - CAP_Z[1] - Z_PLATE_B:.1f} (높이 {CAP_Z[0]:g}~{CAP_Z[1]:g} 3)). "
        f"분압 저항 (예정, 아직 없음): 모듈·캡 앞쪽 X {DIV_R[0]:.1f}~{DIV_R[1]:.1f} · Y {DIV_R[2]:.1f}~{DIV_R[3]:.1f}, 앞 끝 ↔ 지지판 {div_front:.1f}")
    scd = (SCD_X0, SCD_X0 + SCD_FW, SCD_Y0, SCD_Y0 + SCD_FH)
    ov = lambda a, b: max(0.0, min(a[1], b[1]) - max(a[0], b[0])) * max(0.0, min(a[3], b[3]) - max(a[2], b[2]))
    def plen(pts):
        return sum(math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(pts, pts[1:]))
    zx0_c = (CLR_SIDE + IW - CLR_SIDE) / 2 - ZE_L / 2
    ze_len_c = plen([(p[0] - ZE_X0 + zx0_c, p[1]) for p in ZE_WIRE_P2[:3]] + [ZE_WIRE_P2[3]])
    zw = [w for w in WINDOWS if w[0] == "c" and w[4].startswith("ZE07")][0]
    zrib = zw[1] - zw[3] / 2 - CLR_SIDE
    vblk = [vx for vx in VENT_X if ZE_X0 - VENT_W / 2 < vx < ZE_X0 + ZE_L + VENT_W / 2]
    vblk_c = [vx for vx in VENT_X if zx0_c - VENT_W / 2 < vx < zx0_c + ZE_L + VENT_W / 2]
    free_x = (ZE_X0 + ZE_L, IW - CLR_SIDE - RELIEF)
    (warn if zrib < 2.0 else ok).append(
        f"ZE07 벽 쪽 (2026-12-05 사용자, ~~판 가운데~~): X {ZE_X0:.1f}~{ZE_X0 + ZE_L:.1f} (판 가장자리 살 {ZE_X0 - CLR_SIDE:g}), Y {ZE_Y0:g}~{ZE_Y0 + ZE_W:g}, 판3 Ø{ZE_GAS_WIN:g} 개구부 중심 X {zw[1]:.1f} (가장자리 살 {zrib:.1f}). "
        f"선 (핀 땜 자리 → 선 컷아웃) 약 {ze_len_c:.0f} → {plen(ZE_WIRE_P2):.0f}. 선 컷아웃 주변 여유 (사용자 목적): ZE07 오른쪽 끝 ↔ 선 컷아웃 {free_x[1] - (zx0_c + ZE_L):.1f} → {free_x[1] - free_x[0]:.1f}, "
        f"빈 곳 X {free_x[0]:.1f}~{free_x[1]:.1f} × Y {ZE_Y0:g}~{ZE_Y0 + ZE_W:g} ({free_x[1] - free_x[0]:.1f} × {ZE_W:g}, 선 컷아웃 Y {HOLE_Y[0]:g}~{HOLE_Y[1]:g} 옆). "
        f"통기 길: ZE07 정면 X 범위 뒤 통기구 {len(vblk)}/{len(VENT_X)}개 (가운데일 때 {len(vblk_c)}/{len(VENT_X)}개) — 비슷, 막는 쪽만 왼쪽으로 몰림")
    ok.append(f"판2 재배치 (2026-12-05, ZE07·SCD41만): SCD41 세로 X {SCD_X0:g}~{SCD_X0 + SCD_FW:g}, Y {SCD_Y0:g}~{SCD_Y0 + SCD_FH:g} (센서 아래 끝 = 바닥 통기구 쪽, 4핀 위 끝 = SHT45 쪽), "
              f"판1 열원 정면 겹침 = NodeMCU {ov(scd, (MCU_X0, MCU_X0 + MCU_L, MCU_Y0, MCU_Y0 + MCU_W)):.0f} mm² (보드 왼쪽 끝 Y {MCU_Y0:g}~{SCD_Y0 + SCD_FH:g}, USB-C 쪽), "
              f"ESP-32S 모듈 {ov(scd, mod):.0f}, AMS1117 {ov(scd, ams):.0f}. 센서 중심 ({SCD_C[0]:.1f}, {SCD_C[1]:.1f})는 NodeMCU 아래. "
              f"ZE07 X {ZE_X0:.1f}~{ZE_X0 + ZE_L:.1f} (선 컷아웃 반대쪽 벽, 아래 항목)")
    gap12 = Z_P2 - (Z_P1 + TP)   # 판1 뒷면 ↔ 판2 앞면 (등 맞댐)
    in_max = max(ZE_PIN_IN, 24.4 - 21.7)   # 실측: 핀 포함 24.4 − 핀 제외 (막대 끝) 21.7 = 2.7
    (warn if in_max - TP > gap12 else ok).append(
        f"ZE07 핀: 쇠 막대 {ZE_EL_H:g}이 판2에 닿아 PCB가 {ZE_LIFT:g} 뜸 → 안 자른 핀 {ZE_PIN_L:g} 5)이 판2 {TP:g}에 {ZE_PIN_IN:g}~{in_max:.1f} 박힘 ↔ 판1 앞까지 {TP + gap12 - in_max:.1f} 남음 (판1 컷아웃 없음). {ZE_CUT_TXT}")
    bars = [ze_xy(bx, ZE_BAR_YB) for bx in ZE_BAR_X]
    br = ZE_BAR_D / 2
    bar_y = bars[0][1]
    pt_seg = lambda p, a, b: math.hypot(*(lambda t: (p[0] - a[0] - t * (b[0] - a[0]), p[1] - a[1] - t * (b[1] - a[1])))(
        max(0.0, min(1.0, ((p[0] - a[0]) * (b[0] - a[0]) + (p[1] - a[1]) * (b[1] - a[1])) / ((b[0] - a[0]) ** 2 + (b[1] - a[1]) ** 2)))))
    w2 = [(a, b) for _n, r in list(WIRES) + QT_CABLES for k, q in r if k == "P2" for a, b in zip(q, q[1:]) if a != b]
    bar_bad = [p[7] for p in pp["P2"] if p[7] != "ZE07-CO" and any(overlap(p[2:6], (x - br, x + br, y - br, y + br), ZE_BAR_TOL) for x, y in bars)]
    wire_gap = min(pt_seg(b, *s) for b in bars for s in w2) - br - WIRE_D / 2
    pin_gap = min(math.hypot(b[0] - x, b[1] - y) for b in bars for _n, x, y in ZE_PINS) - br - 0.32
    cut_gap = min(P12_NOTCH[2] - bar_y - br, HOLE_XC - HOLE_W / 2 - max(x for x, _y in bars) - br)
    chip_gap = min(math.hypot(max(c[0] - bx, 0, bx - c[1]), max(c[2] - ZE_BAR_YB, 0, ZE_BAR_YB - c[3])) for bx in ZE_BAR_X for c in ZE_CHIPS) - br
    (warn if bar_bad or min(wire_gap, pin_gap, cut_gap) < ZE_BAR_TOL else ok).append(
        f"ZE07 쇠 막대 2개 Ø{ZE_BAR_D:g} 2) (사진에서 잼, ±{ZE_BAR_TOL:g}, 실측 전): X {bars[0][0]:.1f}·{bars[1][0]:.1f}, Y {bar_y:.1f} (6번 핀 쪽 긴 변에서 {ZE_BAR_YB:g}) → 온 면이 판2에 얹힘. "
        f"가장 가까운 컷아웃까지 {cut_gap:.1f}, 판2 선까지 {wire_gap:.1f}, 핀까지 {pin_gap:.1f}, 아랫면 칩 다리까지 {chip_gap:.1f}, 판2 다른 부품과 겹침 {', '.join(bar_bad) or '없음'}. "
        f"막대는 PCB와 판2 사이라 넣고 접는 경로의 바깥 모양은 그대로")
    # 6번 핀 쪽 기울어짐: 막대 줄 위 끝을 축으로 돌아 칩이 판2에 닿을 때까지 (핀이 판에 잡히는 힘은 셈에 안 넣음 = 최악)
    piv = bar_y + br
    chip_y = max(min(ze_xy(0, c[2])[1], P12_NOTCH[2]) for c in ZE_CHIPS)      # 판2가 있는 곳 중 축에서 가장 먼 칩
    ang = math.asin((ZE_EL_H - ZE_CHIP_H) / (chip_y - piv))
    sn, cs = math.sin(ang), math.cos(ang)
    held = [(n, y) for n, _x, y in ZE_PINS if n not in ZE_GONE and y + 0.32 <= P12_NOTCH[2] + 0.2]
    pn, py = max(held, key=lambda t: t[1])
    pin_ang = math.asin((TP + gap12 - in_max) / (py - piv))
    pad_y1 = ze_xy(0, ZE_PAD[2])[1]
    pad_ang = math.asin((ZE_EL_H - TP - ZE_PAD_TAPE) / (pad_y1 - piv))
    can_t = GAP2 - (ZE_H * cs + (piv - (ZE_C[1] - ZE_CAN_D / 2)) * sn)
    room_t = ze_z(ZE_CHIP_H) - (Z_TFT_BACK + TFT_HDR_H + TFT_PIN_LEFT) - (_pin_row - piv) * sn
    need_t = DUPONT_L + 2 * WIRE_D
    (warn if can_t < 0.3 or (room_t < need_t and not TFT_SOLDER) else ok).append(
        f"ZE07 6번 핀 쪽 기울어짐 (막대 줄이 모듈 가운데보다 {ZE_Y0 + ZE_W / 2 - bar_y:.1f} 아래, 그 위쪽은 받침 없음): 핀이 안 잡아 준다고 보면 칩 (약 {ZE_CHIP_H:g})이 판2에 닿을 때까지 {math.degrees(ang):.1f}° → "
        f"6번 핀 쪽 변 {(ZE_Y0 + ZE_W - piv) * sn:.1f} 내려감, 캔 ↔ 판3 {can_t:.2f}, 캔 윗면 {ZE_H * sn:.1f} 위로 밀림" + ("" if TFT_SOLDER else f", TFT 점퍼 자리 {room_t:.1f} (필요 {need_t:.1f})") + ". "
        f"먼저 걸리는 것 = {pn}번 핀 끝이 판2를 뚫음 {math.degrees(pin_ang):.1f}° (두 긴 변의 틈 차이 {ZE_W * math.sin(pin_ang):.1f}) → 틈 차이 0.5 이하로 박으면 됨. 받침 조각은 기본으로 안 씀")
    ok.append(
        f"ZE07 예비 받침 (틈 차이가 0.5를 넘을 때만 1개, 도면 조각 아님): 판 자투리 {TP:g}T {ZE_PAD[1] - ZE_PAD[0]:g} × {ZE_PAD[3] - ZE_PAD[2]:g} + 얇은 양면 테이프 {ZE_PAD_TAPE:g} 3) = {TP + ZE_PAD_TAPE:g} (막대 {ZE_EL_H:g}보다 {ZE_EL_H - TP - ZE_PAD_TAPE:.2f} 낮아 막대를 안 띄움), "
        f"판2 X {ZE_X0 + ZE_PAD[0]:.1f}~{ZE_X0 + ZE_PAD[1]:.1f}, Y {ze_xy(0, ZE_PAD[3])[1]:.1f}~{pad_y1:.1f} (2~4번 핀과 칩 다리 사이 빈 곳, 위 컷아웃 {P12_NOTCH[2]:g} 아래). 기울어짐 한계 {math.degrees(pad_ang):.1f}°")
    can_gap = GAP2 - ZE_H
    (warn if can_gap < 0.5 else ok).append(f"ZE07 캔 윗면 ↔ 판3: {can_gap:.2f} (높이 {ZE_H:.2f} 5)) → 캔이 판3에 안 닿음. 가스 길: 판3 개구부 Ø{ZE_GAS_WIN:g} 3) 바로 뒤가 캔 가운데 + 둘레 틈 {math.pi * ZE_GAS_WIN * can_gap:.0f} mm² → 그대로")
    # SEN6x 브레이크아웃·SHT45 ↔ SCD41 (정면 Y 거리, 깊이)
    scd_top = SCD_Y0 + SCD_FH
    sht_r = SHT_X0 + SHT_W
    side_gap, sht_z = BRK_PCB_X - sht_r, TAPE_T + SHT_T
    (warn if side_gap < 0.3 or BRK_TOP > GAP2 - GH_ROOM - MOUNT_TOL + 1e-9 or QT_BRK_Z[0] < sht_z + 0.5 or BRK_TOP - BRK_GH_D < sht_z + 0.5 else ok).append(
        f"SEN6x 보드를 SEN68 옆면에 세움 (2026-12-25 사용자 \"둘 다 세우는 배치로 해줘\", ~~SHT45 위 스택~~): 보드 (부품 포함) X {BRK_X0:g}~{BRK_X1:g}, Y {BRK_Y0:g}~{BRK_Y1:g}, 판3에서 {BRK_ZB:g}~{BRK_TOP:.2f}. "
        f"뒷면을 SEN68 옆면에 테이프 {BRK_GAP:g}, 긴 변 위아래, GH가 판2 쪽. PCB (X {BRK_PCB_X:g}~{BRK_X1:g})는 SHT45 오른쪽 변 {sht_r:.2f}과 {side_gap:.2f} 떨어짐, "
        f"QT·GH는 SHT45 위로 {sht_r - BRK_X0:.1f} 걸치지만 판3에서 {QT_BRK_Z[0]:.1f}·{BRK_TOP - BRK_GH_D:.1f}부터라 SHT45 (부품 포함 {sht_z:.1f})와 {QT_BRK_Z[0] - sht_z:.1f} 이상 뜸. SCD41 위 끝 Y {scd_top:g}과 {BRK_Y0 - scd_top:.1f}")
    grv = sen_rect(SEN_GROOVE[0][0], SEN_GROOVE[-1][0], 0.0, 1.0)[2:]
    # 띠 (판3에서 d0~d1)가 홈 위에 걸치는 Y: 홈 가장자리 (면 A에서 h = d − 테이프)의 x를 두 높이에서 찾음 (홈 뒤쪽 비탈)
    gx = [next(a[0] + (b[0] - a[0]) * (h - a[1]) / (b[1] - a[1]) for a, b in zip(SEN_GROOVE[4:], SEN_GROOVE[5:]) if a[1] <= h <= b[1])
          for h in (BRK_TOP - BRK_TAPE_W - TAPE_T, min(BRK_TOP - TAPE_T, SEN_GROOVE[-1][1]))]
    ty = [SEN_Y0 + x for x in gx]                     # 이 Y보다 위에서만 SEN68에 붙음 (띠 아래 변 · 윗변)
    tape_a = BRK_TAPE_W * (BRK_Y1 - sum(ty) / 2)
    ok.append(f"SEN6x 보드 테이프: 보드 윗변 쪽 폭 {BRK_TAPE_W:g} 띠만 (판3에서 {BRK_TOP - BRK_TAPE_W:.1f}~{BRK_TOP:.1f}) → SEN68 옆면 홈은 Y {grv[0]:.0f}~{grv[1]:.0f}, 판3에서 {TAPE_T + SEN_NOTCH[2]:g}~{TAPE_T + SEN_H - SEN_STEP[0]:.1f}이고 면 B 쪽으로 열림 (공식 STEP 2026-12-29, ~~약 1~14.3, 안 막음~~) → 띠가 Y {BRK_Y0:g}~{ty[0]:.1f} (아래 변) · ~{ty[1]:.1f} (윗변)에서 홈 위에 걸침, "
              f"실제로 붙는 곳은 그 위 Y {BRK_Y1:g}까지 약 {tape_a:.0f} mm² (띠 전체 {BRK_TAPE_W * BRK_L:.0f}). 띠 윗변 ↔ 단 시작 {TAPE_T + SEN_H - SEN_STEP[0] - BRK_TOP:.2f} (단에는 안 걸침). 홈이 공기 길인지는 데이터시트에서 확인 못 함")
    gh_gap = GAP2 - BRK_TOP
    gh_hit = [p[7] for p in pp["P3"] if p[7] not in ("SHT45", "SEN6x 브레이크아웃") and overlap(p[2:6], GH_BOX)]
    gh_hit += [f"판2 {p[7]}" for p in pp["P2"] if overlap(p[2:6], GH_BOX)]
    (warn if gh_gap < GH_ROOM + MOUNT_TOL - 1e-9 or gh_hit else ok).append(
        f"GH 플러그 자리 (사용자 실물 2026-12-25 \"약 3mm 만 있어도 되더라\"): 보드 윗변 ↔ 판2 {gh_gap:.2f} ≥ 돌출 + 굽힘 {GH_ROOM:g} + 붙이는 오차 {MOUNT_TOL:g} 3). 정면 X {GH_BOX[0]:.1f}~{GH_BOX[1]:.1f}, Y {GH_BOX[2]:.1f}~{GH_BOX[3]:.1f}에서 겹침 {', '.join(gh_hit) or '없음'}")
    air_dx = abs(SHT_C[0] - SHT_CUT_X)
    air = min(SHT_WIN / 2 - air_dx - SHT_AIR / 2, SHT_WIN / 2 - air_dx - max(SHT_KEEP) / 2)
    (warn if air < 0 or BRK_X0 < SHT_SLOT[0][2] else ok).append(
        f"SHT45 공기 (판3 □{SHT_WIN:g} 구멍은 주문한 판 그대로 X {SHT_SLOT[0][1]:.2f}~{SHT_SLOT[0][2]:.2f}): 칩 ↔ 구멍 중심 {air_dx:.1f} 어긋남, 보드 공기구멍 약 {SHT_AIR:g} 둘레로 {air:.2f} 남음 → 안 가림. "
        f"칩 위도 열림: 걸친 SEN6x 부품은 구멍 오른쪽 끝에서 {BRK_X0 - SHT_SLOT[0][2]:.1f} 밖 (~~스택: 칩 위 약 5에 보드~~)")
    # 조립: SHT45 + QT②③ → SEN68에 SEN6x 보드 + GH + QT① → SEN68을 판3으로 곧게 내림 → 힌지 2 접기 (판3이 X 0 둘레로 돎, 0~90°) → 어셈블리 내리기
    MOVE_BOX = [("SEN68", (SEN_X0, SEN_X0 + SEN_W, SEN_Y0, SEN_Y0 + SEN_L), 0.0, TAPE_T + SEN_H), ("SEN6x PCB", (BRK_PCB_X, BRK_X1, BRK_Y0, BRK_Y1), BRK_ZB, BRK_TOP),
                ("SEN6x GH", (BRK_X0, BRK_PCB_X, GH_BOX[2], GH_BOX[3]), BRK_TOP - BRK_GH_D, BRK_TOP), ("GH 플러그·선", GH_BOX, BRK_TOP, BRK_TOP + GH_ROOM)] \
        + [(n_ + " 커넥터·플러그", (min(b_[0], p_[0]), max(b_[1], p_[1]), min(b_[2], p_[2]), max(b_[3], p_[3])), *z_) for n_, b_, p_, z_ in QT_PLUGS if z_ is QT_BRK_Z] \
        + [("SEN6x 아래 QT (빔)", QT_EMPTY_BODY, *QT_BRK_Z), ("SEN68 남는 선", GH_SLACK[:4], *GH_SLACK[4:])]
    STAY_BOX = [("SHT45 PCB", (SHT_X0, sht_r, SHT_Y0, SHT_Y1), 0.0, TAPE_T + PCB_T), ("SHT45 부품", (SHT_X0, QT2_BODY[1], SHT_Y0, SHT_Y1), 0.0, sht_z)] \
        + [(n_ + " 플러그", p_, *z_) for n_, _b, p_, z_ in QT_PLUGS if z_ is QT_SHT_Z]
    P3_BOX = MOVE_BOX + STAY_BOX
    down = []   # 곧게 내릴 때: 정면이 겹치면 (움직이는 쪽 아래 끝 − 서 있는 쪽 윗면), 아니면 옆 거리
    for an, ra, a0, _a1 in MOVE_BOX:
        for bn, rb, _b0, b1 in STAY_BOX:
            sep = max(ra[0] - rb[1], rb[0] - ra[1], ra[2] - rb[3], rb[2] - ra[3])
            down.append((max(sep, a0 - b1), an, bn))
    dm = min(down)

    def p2_boxes(y0_, y1_):   # 판2 부품 단면 (X0, X1, 판3에서 D0) — 그 Y 구간에서. ZE07은 PCB와 캔 (활꼴)을 나눔
        out = []
        for p in pp["P2"]:
            if not (p[4] < y1_ and y0_ < p[5]):
                continue
            if p[7] == "ZE07-CO":
                out.append(("ZE07 PCB", p[2], p[3], GAP2 - ZE_LIFT - ZE_PCB))
                dy_ = max(0.0, y0_ - ZE_C[1], ZE_C[1] - y1_)
                if dy_ < ZE_CAN_D / 2:
                    hc_ = math.sqrt((ZE_CAN_D / 2) ** 2 - dy_ ** 2)
                    out.append(("ZE07 캔", ZE_C[0] - hc_, ZE_C[0] + hc_, GAP2 - ZE_H))
            else:
                out.append((p[7], p[2], p[3], GAP2 - p[6]))
        return out

    def sat(pa, pb):          # 볼록 다각형 둘 사이 거리 하한 (분리축, 음수 = 겹침)
        best = -99.0
        for q_ in (pa, pb):
            for i_ in range(4):
                ex, ey = q_[(i_ + 1) % 4][0] - q_[i_][0], q_[(i_ + 1) % 4][1] - q_[i_][1]
                L_ = math.hypot(ex, ey)
                nx, ny = ey / L_, -ex / L_
                a_, b_ = [x * nx + y * ny for x, y in pa], [x * nx + y * ny for x, y in pb]
                best = max(best, min(a_) - max(b_), min(b_) - max(a_))
        return best
    fold = []
    for n_, r_, d0, d1 in P3_BOX:
        for m_, a0, a1, dd in p2_boxes(r_[2], r_[3]):
            for deg in range(0, 91):
                c_, s_ = math.cos(math.radians(deg)), math.sin(math.radians(deg))
                pa = [(x * c_ + d * s_, d * c_ - x * s_) for x, d in ((r_[0], d0), (r_[1], d0), (r_[1], d1), (r_[0], d1))]
                fold.append((sat(pa, [(a0, dd), (a1, dd), (a1, GAP2), (a0, GAP2)]), n_, m_, deg))
    fm = min(fold) if fold else (99.0, "", "", 0)
    (warn if fm[0] < 0.3 or dm[0] < 0.3 else ok).append(
        f"판3 조립 순서 (새로 붙일 때): ① SHT45를 판3에 붙이고 QT②·③ 꽂음 → ② 판 밖에서 SEN6x 보드를 SEN68 옆면에 붙이고 GH·QT① 꽂음 → ③ SEN68을 판3으로 곧게 내려 붙임 "
        f"(내리는 동안 최소 {dm[0]:.2f}, {dm[1]} ↔ {dm[2]}) → ④ SEN68 남는 선은 몸체에 감고 (예비: 보드 아래), QT①·②는 ZE07 캔 둘레에 정리 → ⑤ 테이프 힌지 2 접기 (0~90° 동안 판3 부품·플러그 ↔ 판2 부품 최소 {fm[0]:.2f}, {fm[1]} ↔ {fm[2]}, {fm[3]}°). 판 바깥으로 나가는 것이 없어 어셈블리를 위에서 내리는 경로는 그대로")
    ok.append(f"판3 붙일 자리 (새로 붙일 때의 권장 값, 선택): SHT45 보드 오른쪽 변 ↔ □{SHT_WIN:g} 구멍 {sht_r - SHT_SLOT[0][2]:.1f} · 왼쪽 변 ↔ 구멍 {SHT_SLOT[0][1] - SHT_X0:.1f}, 판3 아래 변에서 {SHT_Y0:g}. "
              f"SEN68: 판3 오른쪽 옆면에서 {IW - CLR_SIDE - SEN_X0 - SEN_W:.1f}, 아래 변에서 {SEN_Y0:g} (그대로). "
              f"SEN6x 보드 (SEN68 기준): SEN68 아래 끝에서 {BRK_Y0 - SEN_Y0:g} 위 (위 끝끼리 {SEN_Y0 + SEN_L - BRK_Y1:.1f}), 면 B에서 {TAPE_T + SEN_H - BRK_TOP:.1f} 안쪽. "
              f"이미 만든 측정기 (사용자 2026-12-25)는 떼거나 옮기지 않음")
    ok.append(f"SHT45 뒤집지 않음: 판3 쪽 = PCB 뒷면 + 테이프 {TAPE_T:g} (뒷면 납땜 끝 ≤ {PIN_TAIL_MAX:g}로 자름 3)), "
              f"칩(중심 {SHT_C[0]:.2f}, {SHT_C[1]:.2f})은 판2 쪽을 봄 (§5.1 습도 구멍은 칩 윗면). 판3 사각 구멍 "
              f"X {min(r[1] for r in SHT_SLOT):.2f}~{max(r[2] for r in SHT_SLOT):.2f}, Y {min(r[3] for r in SHT_SLOT):.2f}~{max(r[4] for r in SHT_SLOT):.2f} (ㄷ자 홈 4.6 × 4.4 덮음, 핀 줄까지 {SHT_SLOT[0][1] - SHT_PINS[0][1]:.2f}), "
              f"다른 판3 개구부와 겹침 " + (", ".join(sorted({w[5] for w in WINDOWS if w not in SHT_SLOT and any(overlap(sl[1:5], (w[1] - w[3] / 2, w[1] + w[3] / 2, w[2] - w[3] / 2, w[2] + w[3] / 2) if w[0] == "c" else w[1:5], 0.5) for sl in SHT_SLOT)})) or "없음") + ". "
              f"칩 위는 비어 있음 (SEN6x 보드는 SEN68 옆면)")
    # 레인 (2026-12-05 정정·승인): 꽂힌 하우징 구역 ↔ 판1 부품·안테나 비움·따냄, 굽힘 여유, 깊이
    front = Z_P1 - Z_PLATE_B - WIRE_CLR
    lane_bad = []
    for blk, c, x0, x1, y0, y1 in LANE_PLUGS:
        r = (x0, x1, y0, y1)
        hit = [p[7] for p in pp["P1"] if not p[7].startswith("레인") and overlap(p[2:6], r, 0.3)] + [kp[5] for kp in KEEP if overlap(kp[1:5], r)]
        if overlap(r, hole):   # 2026-12-12 C안: 하우징 끝 = 컷아웃 가장자리 (선 6은 컷아웃 안에서 굽힘, 사용자 "겹쳐도 괜찮아")
            hit.append("테이프 힌지 1 컷아웃")
        if hit:
            lane_bad.append(f"{blk} 칸 {c + 1} 하우징 ↔ {', '.join(hit)}")
    # 2026-12-12 C안: 하우징 끝 X 47 → 선은 컷아웃 (폭 4) 안에서 판1 뒤 (Z)로 꺾임 → 옆벽까지 X 여유 = 컷아웃 폭. ~~하우징 끝 ↔ 컷아웃 ≥ DUPONT_BEND 5~~
    lim = IW - CLR_SIDE
    bend = lim - LANE_X_END
    if bend < HOLE_W - 1e-9 or LANE_X_END > HOLE_XC - HOLE_W / 2 + 1e-9:
        lane_bad.append(f"하우징 끝 X {LANE_X_END:.1f} ↔ 옆벽 {bend:.1f} < 컷아웃 {HOLE_W:g}")
    stack = LANE_TAPE_T + LANE_STACK_H
    if stack > Z_P1 - Z_PLATE_B + 1e-9 or AMS_ST_Z[1] > front or AMS_ST_Z[0] < 0:
        lane_bad.append(f"깊이: 브레드보드 {stack:.2f} vs 지지판까지 {Z_P1 - Z_PLATE_B:.1f} · AMS 세움 Z {AMS_ST_Z[0]:.2f}~{AMS_ST_Z[1]:.2f} vs 판1 앞 {front:.1f}")
    warn.extend("레인: " + b for b in lane_bad)
    nslot = sum(len(v) for v in LANE_SLOTS.values())
    (warn if lane_bad else ok).append(
        f"레인 = 25핀 브레드보드 (2026-12-27 사용자 실물, ~~납땜 레인 6칸 × 5단~~): X {LANE_STRIP_X:g}~{LANE_ENT_X:g} (구멍 오른쪽) × Y {BB_Y[0]:g}~{BB_Y[1]:g} × 앞뒤 {BB_H:g} (자리 = 사진 2) ±2, 크기 = 표기, 돌기 자른 뒤 실측 전). "
        f"단 아래부터 {'·'.join(LANE_ROWS['레인'])} (이어진 방향은 확인 필요). 구멍 {nslot}/{LANE_NSLOT} 사용, GND {sum('GND' in v for v in LANE_SLOTS.values())}/5. "
        f"HW-764 세움 X {AMS_ST[0]:g}~{AMS_ST[1]:g} · Y {AMS_ST[2]:.2f}~{AMS_ST[3]:.2f} · 판1에서 {AMS_ST_Z[0]:.2f}~{AMS_ST_Z[1]:.2f} 3) ≤ {front:.1f}. "
        f"꽂힌 하우징 {DUPONT_L:g} 끝 X {LANE_X_END:.1f}, 선 컷아웃까지 {HOLE_XC - HOLE_W / 2 - LANE_X_END:.1f}. 판1 부품·안테나 비움과 겹침 없음. "
        f"격벽 {TP:g}T X {WALL_R[0]:g}~{WALL_R[1]:g} Y {WALL_R[2]:.2f}~{WALL_R[3]:.2f} 높이 {WALL_H:.1f} (절단선은 옛 레인 값 CUT_*, 그대로)")
    # 경첩 테이프 (tesa 천 테이프)
    wg = CLR_SIDE + RELIEF - HINGE_TAPE_T
    bond1 = TAPE1_WD - HOLE_W
    t1_hit = [p[7] for k in ("P1", "P2") for p in pp[k] if overlap(p[2:6], tape1, 0.2) and not floats_over_tape(p)]
    t1_float = [p[7] for k in ("P1", "P2") for p in pp[k] if overlap(p[2:6], tape1, 0.2) and floats_over_tape(p)]
    (warn if wg < 0.1 or bond1 < TAPE_WD - 1e-9 or t1_hit else ok).append(
        f"테이프 힌지 1 tesa 천 테이프 {HINGE_TAPE_T:g} 3): 판1+2 걸림 탭 아래 컷아웃 {RELIEF:g} 안에서 감김 → 테이프 바깥 ↔ 옆벽 {wg:.2f} (판 ↔ 옆벽 클리어런스 {CLR_SIDE:g}). "
        f"판 면에 붙는 폭 {bond1:g} (~~0.5~~, 2026-12-05: 테이프를 가장자리에서 {TAPE1_WD:g}까지, X {tape1[0]:g}~{tape1[1]:g}) ≥ {TAPE_WD:g}, 그 자리 판1·판2 부품 "
        + (", ".join(t1_hit) if t1_hit else "없음") + " (선은 테이프 위로 지나감"
        + (f"; {', '.join(t1_float)}는 레인에 꽂혀 판 면에서 {AMS_ST_Z[0]:.2f} 떠 테이프 {HINGE_TAPE_T:g} 위를 지남" if t1_float else "") + ")")
    # USB-C 플러그 (2026-12-05 제작성): 몸통이 옆벽 구멍을 지나 리셉터클 입구까지 들어가는지
    ins = TW + MCU_X0                         # 벽 바깥면 → 리셉터클 입구 (USB-C 끝)
    pcb_x = MCU_X0 + (MCU_L - MCU_PCB_L)      # PCB 끝 (USB-C가 PCB보다 1.5 나옴)
    uz0_, uz1_ = USB_Z - PLUG_T / 2, USB_Z + PLUG_T / 2
    blk = [n for n, z0, z1 in [("TFT 지지판·보강판·인서트", 0.0, Z_NUT_B), ("판1", Z_P1, Z_P1 + TP)] if uz0_ < z1 and z0 < uz1_]
    (warn if PLUG_L - ins < PLUG_GRIP or PLUG_SHELL_L > USB_D or blk or USB_HOLE[0] < PLUG_W or USB_HOLE[1] < PLUG_T else ok).append(
        f"USB-C 플러그 끝까지 들어감: 몸통 {PLUG_W:g} × {PLUG_T:g} × 길이 {PLUG_L:g} 3)이 구멍 {USB_HOLE[1]:g} × {USB_HOLE[0]:g}를 지나 벽 바깥면에서 {ins:g} (벽 {TW:g} + 리셉터클 입구 X {MCU_X0:g}) 들어가 입구에 닿음 "
        f"→ 밖에 {PLUG_L - ins:g} 남음 (≥ 손잡이 {PLUG_GRIP:g} 3)), 금속 탭 {PLUG_SHELL_L:g} 3) ≤ 리셉터클 깊이 {USB_D:g} 3). 몸통 앞 끝 X {MCU_X0:g} ↔ PCB 끝 X {pcb_x:g}, "
        f"몸통 Z {uz0_:.2f}~{uz1_:.2f} ↔ 지지판·보강판·인서트 뒤 끝 {Z_NUT_B:.1f}·판1 앞면 {Z_P1:g}: " + (", ".join(blk) + " 막힘" if blk else "안 막힘")
        + ". 앵글 케이블은 몸통 실측 후 PLUG_* 고침")
    # 센서 창 +1 (2026-12-05): 창끼리 살, 센서 외곽(테이프 자리)까지 살
    def wbox(w):
        return (w[1] - w[3] / 2, w[1] + w[3] / 2, w[2] - w[3] / 2, w[2] + w[3] / 2) if w[0] == "c" else w[1:5]
    def wgap(a, b):
        if a[0] == "c" and b[0] == "c":
            return math.hypot(a[1] - b[1], a[2] - b[2]) - (a[3] + b[3]) / 2
        ra, rb = wbox(a), wbox(b)
        dx = max(ra[0] - rb[1], rb[0] - ra[1], 0.0)
        dy = max(ra[2] - rb[3], rb[2] - ra[3], 0.0)
        return math.hypot(dx, dy) if dx > 0 and dy > 0 else max(dx, dy) if (dx or dy) else -1.0
    sw3 = [w for w in WINDOWS if OWN_WIN.get(w[5] if w[0] == "r" else w[4]) == "SEN68"]
    nm = lambda w: w[5] if w[0] == "r" else w[4]
    g_in = min(wgap(a, b) for i, a in enumerate(sw3) for b in sw3[i + 1:])
    g_out = min(min(wbox(w)[0] - SEN_X0, SEN_X0 + SEN_W - wbox(w)[1], wbox(w)[2] - SEN_Y0, SEN_Y0 + SEN_L - wbox(w)[3]) for w in sw3)
    shw = SHT_SLOT[0]
    tape_l = shw[1] - SHT_X0
    pin_gap = shw[1] - max(x for _n, x, _y in SHT_PINS) if SHT_PINS[0][1] < SHT_C[0] else min(x for _n, x, _y in SHT_PINS) - shw[2]
    allw = [w for w in WINDOWS]
    g_all = min(wgap(a, b) for i, a in enumerate(allw) for b in allw[i + 1:])
    (warn if g_in < 1.0 or g_out < 1.0 or pin_gap < 1.0 or g_all < 1.0 else ok).append(
        f"SEN68 개구부 +{WIN_EXTRA:g} ({SEN_WIN_TXT}, 중심 그대로; SHT45 □{SHT_WIN:g}·SCD41 □{SCD_WIN:g} 그대로): SEN68 개구부끼리 살 최소 {g_in:.2f}, SEN68 외곽(면 A 테이프 자리)까지 최소 {g_out:.2f}; "
        f"SHT45 □ ↔ 핀 줄 {pin_gap:.2f}, PCB 뒷면 테이프 자리 □ 양옆 {tape_l:.2f} (핀 줄 쪽) · {SHT_X0 + SHT_W - shw[2]:.2f}; 판3 개구부 전체 서로 최소 {g_all:.2f}")
    # 판3 SCD41 구멍
    sw = [w for w in WINDOWS if w[5].startswith("SCD41")][0]
    others = sorted({w[5] for w in WINDOWS if w is not sw and overlap(sw[1:5], (w[1] - w[3] / 2, w[1] + w[3] / 2, w[2] - w[3] / 2, w[2] + w[3] / 2) if w[0] == "c" else w[1:5], 0.5)})
    edge = min(sw[1] - CLR_SIDE, sw[3])
    (warn if others or edge < 1.5 else ok).append(
        f"판3 SCD41 구멍 X {sw[1]:.2f}~{sw[2]:.2f}, Y {sw[3]:.2f}~{sw[4]:.2f} (센서 중심 {SCD_C[0]:.2f}, {SCD_C[1]:.2f}): 다른 개구부와 겹침 "
        + (", ".join(others) or "없음") + f", 판 가장자리까지 {edge:.2f}. 덮개 윗면 ↔ 판3 클리어런스 {GAP2 - SCD_H:.2f} (받침 {RISER_H:g})")
    rv = [vx for vx in VENT_X if RISER_R[0] - VENT_W / 2 < vx < RISER_R[1] + VENT_W / 2]
    sv_ = [vx for vx in VENT_X if SCD_X0 - VENT_W / 2 < vx < SCD_X0 + SCD_FW + VENT_W / 2]
    hdr_clr = SCD_HDR[1] - 1.27 - RISER_R[3]
    rgap = GAP2 - SCD_H
    (warn if rgap < 1.0 or hdr_clr < 1.0 else ok).append(
        f"SCD41 받침 (포맥스 {TP:g}T × {RISER_N} = {RISER_H:g}, {RISER_W:g} × {RISER_L:g}, X {RISER_R[0]:.1f}~{RISER_R[1]:.1f}, Y {RISER_R[2]:.1f}~{RISER_R[3]:.1f}): "
        f"판2 + 테이프 {TAPE_T:g} + 받침 + 테이프 {TAPE_T:g} + SCD41 {SCD_T:g} = {SCD_H:.2f} → 덮개 ↔ 판3 {rgap:.2f} (이전 {GAP2 - TAPE_T - SCD_T:.2f}). "
        f"4핀 줄 ↔ 받침 끝 {hdr_clr:.2f} (납땜 자리 비움), QT① 케이블은 4핀(위 끝)에서 곧게 위로 테이프 힌지 2 (Y {QT1_CROSS_Y:g})로 → 받침과 안 겹침, 세로 방향·받침 그대로 맞음. "
        f"판2 ZE07 (Y {ZE_Y0:g}~)·판3 SHT45·SEN6x 보드 (Y {BRK_Y0:g}~)과 정면 겹침 없음, 판3 □{SCD_WIN:g} 개구부와 같은 중심. "
        f"SCD41+받침이 판2–판3 사이를 거의 채워 그 뒤 통기구 {len(sv_)}/{len(VENT_X)}개는 SCD41 옆으로만 지나감")
    # NodeMCU ↔ TFT 고정 홀·인서트 (정면 투영)
    mr = (MCU_X0, MCU_X0 + MCU_L, MCU_Y0, MCU_Y0 + MCU_W)
    nut_r = INS_D / 2 + 0.6
    dh = min(max(mr[2] - hy, hy - mr[3]) for _hx, hy in TFT_HOLES)
    hit = [h for h in TFT_HOLES if overlap(mr, (h[0] - nut_r, h[0] + nut_r, h[1] - nut_r, h[1] + nut_r))]
    (warn if hit else ok).append(
        f"NodeMCU Y {mr[2]:g}~{mr[3]:g} ↔ TFT 고정 홀 줄 Y {min(h[1] for h in TFT_HOLES):g}·{max(h[1] for h in TFT_HOLES):g} (정면): "
        f"홀 중심까지 {dh:.2f}, 홀 Ø{TFT_HOLE_D:g} 가장자리까지 {dh - TFT_HOLE_D / 2:.2f}, 인서트 자리(±{nut_r:.2f})까지 {dh - nut_r:.2f}"
        + (" — 겹침" if hit else " → 홀 줄 안쪽"))
    # 케이스 발
    vent_a = len(VENT_X) * VENT_W * sum(b - a for a, b in VENT_ZS)   # 바닥 통기구 (앞 칸 + 판2–판3 칸)
    inlet = foot_cut_area(OW) + IW * FOOT_H
    top_w = OW - 2 * FOOT_END - (0 if FOOT_SHAPE == "arch" else 2 * FOOT_RUN)
    (warn if FOOT_END < 4 * TW or top_w <= 0 else ok).append(
        f"스탠드 {FOOT_NAME} 높이 {FOOT_H:g}: 끝 폭 {FOOT_END:g} (≥ 두께 × 4), 앞벽 컷아웃 꼭대기 폭 {top_w:g}")
    (warn if inlet < vent_a else ok).append(
        f"스탠드 사이 입구 {inlet:.0f} (앞 {FOOT_NAME} 컷아웃 {foot_cut_area(OW):.0f} + 열린 뒤 {IW * FOOT_H:.0f}, 옆벽 스탠드는 평평) ↔ 바닥 통기구 {vent_a:.0f}: {inlet / vent_a:.2f}배")
    vgap = min(VENT_X[0] - VENT_W / 2, IW - VENT_X[-1] - VENT_W / 2, min(z for z, _z in VENT_ZS))
    (warn if vgap <= 0 else ok).append(f"스탠드(앞벽·옆벽 아래, 바닥 둘레 밖) ↔ 바닥 통기구: 겹침 없음, 최소 거리 {vgap:g}")
    # 경첩·선 따냄 (귀 바로 아래, 가장자리로 열림) ↔ 판2 SEN68·판1 부품·테이프·선 묶음
    sen_top = max(p[5] for p in PARTS if p[0] in ("P1", "P2") and p[3] > IW - CLR_SIDE - HOLE_W - 0.3)
    gs = HOLE_Y[0] - sen_top
    tin = TAPE1_Y[0] >= HOLE_Y[0] and TAPE1_Y[1] <= HOLE_Y[1]
    wire_room = RELIEF + CLR_SIDE - HINGE_TAPE_T
    (warn if gs < 0.3 - 1e-9 or not tin or wire_room < WIRE_D else ok).append(
        f"테이프 힌지·선 컷아웃 {HOLE_W:g} × {HOLE_L:g} (Y {HOLE_Y[0]:g}~{HOLE_Y[1]:g}, 걸림 탭 아래 끝에 붙음): 판1·판2 가장자리 부품 위 끝 {sen_top:g}과 {gs:.1f}, "
        f"테이프 Y {TAPE1_Y[0]:g}~{TAPE1_Y[1]:g} 컷아웃 안, 테이프 바깥 ↔ 옆벽 {wire_room:.1f} ≥ 선 Ø{WIRE_D:g} 3) (선은 한 줄로 Y 방향에 늘어놓음), "
        f"걸림 탭 아래 판 폭 {BW - HOLE_W:g} (몸통 {BW:g} − {HOLE_W:g}), 걸림 탭 자리(옆벽 노치 바닥 X {IW:g}~{IW + TW:g})는 그대로")
    # 케이스 판 핑거 조인트
    allt = FJ_SIDE_FRONT + FJ_FLOOR_SIDE + FJ_FLOOR_FRONT + FJ_FRONT_LID + FJ_SIDE_LID
    wmin = min(b - a for a, b in allt)
    (warn if wmin < FJ_MIN else ok).append(
        f"핑거 조인트 (톱니 깊이 {TW:g}, 받는 노치 자를 선 한쪽 −{FIT_LEN:g} → 실제 ≈ 톱니, 규칙 4): 앞벽↔옆벽 {FJ_V_N}등분 {(IH + TW) / FJ_V_N:.1f} (옆벽 탭 Y {fj_desc(FJ_SIDE_FRONT)}), "
        f"바닥↔옆벽 {FJ_FS_N}등분 (바닥 탭 Z {fj_desc(FJ_FLOOR_SIDE)} → 옆벽 구멍), 바닥↔앞벽 컷아웃 윗변 폭 탭 (X {fj_desc(FJ_FLOOR_FRONT)}), "
        f"뚜껑↔앞벽 {FJ_FL_N}등분 (앞벽 탭 X {fj_desc(FJ_FRONT_LID)}), 뚜껑↔옆벽 (옆벽 탭 Z {fj_desc(FJ_SIDE_LID)}). 가장 좁은 톱니 {wmin:.1f}")
    nsp = [cut_span(z0, z1) for _, z0, z1 in SLOTS]
    gaps = [1 for t0, t1 in FJ_SIDE_LID for n0, n1 in nsp if not (t1 <= n0 or t0 >= n1)]
    near = min(min(abs(t0 - n1), abs(n0 - t1)) for t0, t1 in FJ_SIDE_LID for n0, n1 in nsp)
    (warn if gaps or near < FJ_MARGIN - 1e-9 else ok).append(
        f"뚜껑↔옆벽 톱니 ↔ 옆벽 걸림 탭 노치 {len(SLOTS)}곳: 겹침 없음, 최소 살 {near:.1f} → 노치 위는 모두 뚜껑 (뚜껑이 걸림 탭을 누름)")
    uw_, ut_ = USB_HOLE
    m0 = SIDE_MORTISES[0]
    (warn if USB_Z - ut_ / 2 < FJ_MARGIN or USB_Y - uw_ / 2 < m0[3] + FJ_MARGIN else ok).append(
        f"옆벽 USB 구멍 ↔ 톱니: 앞 끝(Z 0)까지 {USB_Z - ut_ / 2:.1f}, 바닥 탭 구멍 위 끝까지 {USB_Y - uw_ / 2 - m0[3]:.1f}")
    (warn if FOOT_H + TW + m0[2] < TW or m0[0] < 2 * TW else ok).append(
        f"옆벽 바닥 탭 구멍 자를 선 {m0[1] - m0[0]:.2f} × {m0[3] - m0[2]:.2f} × {len(SIDE_MORTISES)} (탭 {FJ_FLOOR_SIDE[0][1] - FJ_FLOOR_SIDE[0][0]:.2f} × {TW_REAL:g}, "
        f"공구 한 번 → 실제 약 {m0[1] - m0[0] + PASS_GROW:.2f} × {TOOL_REAL:g}, 탭 양 끝 {SEAT_OVER:g} 더): 아래 스탠드 살 {FOOT_H + TW + m0[2]:.2f}, 앞 끝 살 {m0[0]:.2f}, 뒤 끝 살 {ID - SIDE_MORTISES[-1][1]:.2f} (닫힌 구멍)")
    if FJ_FLOOR_FRONT:
        x0f, x1f = FJ_FLOOR_FRONT[0]
        n0, n1 = x0f + FIT_LEN, x1f - FIT_LEN
        (warn if abs(n0 - FT0) > 1e-9 or abs(n1 - FT1) > 1e-9 or x1f - x0f < FJ_MIN else ok).append(
            f"바닥↔앞벽 탭 (2026-12-12 사용자: 스탠드 컷아웃 윗변 폭만큼): 앞벽 노치 자를 선 X {n0:g}~{n1:g} ({n1 - n0:g}) = 컷아웃 윗변 그대로 (비탈 꼭대기에서 바로 위로, 비탈과 살 없음), "
            f"바닥 탭 X {x0f:g}~{x1f:g} ({x1f - x0f:g}, 노치보다 한쪽 {FIT_LEN:g} 넓게 → 실제 ≈ 노치), 노치 윗면 Y 0 (바닥 윗면). ~~가운데 1/3 칸 {(FT1 - FT0) / 3:.1f}~~")
    aw_, ah_ = TFT_GLASS   # 2026-12-12: 창 기준 = 화면 유리 (~~보이는 영역 TFT_ACTIVE~~)
    acx_, acy_ = TFT_X0 + TFT_W / 2, LCD_C[1]
    dtop = IH - (acy_ + aw_ / 2 + TFT_WIN_M)
    dbot = acy_ - aw_ / 2 - TFT_WIN_M
    dside = min(acx_ - ah_ / 2 - TFT_WIN_M, IW - (acx_ + ah_ / 2 + TFT_WIN_M))
    (warn if min(dtop, dbot, dside) < FRONT_RIB_MIN else ok).append(
        f"앞벽 TFT 개구부 (화면 유리 {aw_:g} × {ah_:g} + {TFT_WIN_M:g}/쪽 실제) ↔ 톱니: 위(뚜껑 탭 뿌리 Y {IH:g})까지 {dtop:.2f}, 아래(바닥 Y 0)까지 {dbot:.2f}, "
        f"옆 노치(X 0·{IW:g})까지 {dside:.2f} ≥ {FRONT_RIB_MIN:g} (PM 2026-12-12)")
    sl_z = min(cut_span(z0, z1)[0] for _, z0, z1 in LID_SLOTS + FLOOR_SLOTS)
    vx = VENT_X[0] - VENT_W / 2
    (warn if sl_z <= 0 or vx <= 0 or VENT_Z[0] <= 0 else ok).append(
        f"뚜껑·바닥 슬롯(Z ≥ {sl_z:g})·통기구(X {vx:g}~{IW - vx:g}) ↔ 톱니(앞 Z < 0, 옆 X < 0·> {IW:g}): 겹침 없음")
    ok.append("뚜껑 빼기: 뚜껑 노치는 모두 위(+Y)로 열리고 Z접기 판 위 탭도 세로 → 뒤 열린 쪽에서 손으로 밀어 올리면 세로로 빠짐 (걸림 없음)")
    return warn, ok



FOREX, CASE, TAPE = "#eceff1", "#cfd8dc", "#d7a86e"
NOTE = "각주: 표기 없음 = 실측 또는 자료(데이터시트·공식 도면)·설계값, 1) 그림 추정, 2) 사진 추정, 3) 가정 (확인 필요), 4) 해석 (사용자 설명을 치수로), 5) 계산"


class Svg:
    def __init__(self, w, h):
        self.w, self.h, self.o = w, h, []
        self.e("")  # 머리 자리 (save에서 채움)
        self.e('<defs><pattern id="hatch" width="7" height="7" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">'
               '<line x1="0" y1="0" x2="0" y2="7" stroke="#90a4ae" stroke-width="1.6"/></pattern>'
               '<pattern id="vent" width="10" height="10" patternUnits="userSpaceOnUse"><circle cx="5" cy="5" r="2.4" fill="#90a4ae"/></pattern>'
               '<marker id="arr" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">'
               '<path d="M0,0 L10,5 L0,10 z" fill="#37474f"/></marker></defs>')
        self.e('<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}</style>')
        self.e("")  # 배경 자리

    def e(self, s):
        self.o.append(s)

    def text(self, x, y, s, size=12, fill="#222", weight=400, anchor="start", extra=""):
        s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
        self.e(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" font-weight="{weight}" fill="{fill}" '
               f'text-anchor="{anchor}" {extra}>{s}</text>')

    def rect(self, x, y, w, h, fill, stroke="none", sw=1, rx=0, extra=""):
        self.e(f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" rx="{rx}" fill="{fill}" '
               f'stroke="{stroke}" stroke-width="{sw}" {extra}/>')

    def line(self, x1, y1, x2, y2, color="#222", sw=1, extra=""):
        self.e(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{color}" stroke-width="{sw}" {extra}/>')

    def circle(self, x, y, r, fill, stroke="#37474f", sw=1.2, extra=""):
        self.e(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r:.1f}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}" {extra}/>')

    def poly(self, pts, fill, stroke="#455a64", sw=1.5, extra=""):
        d = " ".join(f"{x:.1f},{y:.1f}" for x, y in pts)
        self.e(f'<polygon points="{d}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}" {extra}/>')

    def dim_h(self, x1, x2, y, label, ext_from=None, size=11):
        if ext_from is not None:
            self.line(x1, ext_from, x1, y + 4, "#78909c", 0.8)
            self.line(x2, ext_from, x2, y + 4, "#78909c", 0.8)
        self.line(x1, y, x2, y, "#37474f", 1, 'marker-start="url(#arr)" marker-end="url(#arr)"')
        self.text((x1 + x2) / 2, y - 4, label, size, "#0d47a1", 700, "middle")

    def dim_v(self, x, y1, y2, label, ext_from=None, size=11, side=-1):
        if ext_from is not None:
            self.line(ext_from, y1, x - 4 * side, y1, "#78909c", 0.8)
            self.line(ext_from, y2, x - 4 * side, y2, "#78909c", 0.8)
        self.line(x, y1, x, y2, "#37474f", 1, 'marker-start="url(#arr)" marker-end="url(#arr)"')
        self.text(x + 6 * side, (y1 + y2) / 2 + 4, label, size, "#0d47a1", 700, "end" if side < 0 else "start")

    def save(self, name):
        self.o[0] = f'<svg xmlns="http://www.w3.org/2000/svg" width="{self.w}" height="{self.h}" viewBox="0 0 {self.w} {self.h}">'
        self.o[3] = f'<rect x="0" y="0" width="{self.w}" height="{self.h}" fill="#ffffff"/>'
        self.text(self.w - 24, 18, VERSION_NOTE, 12, "#c62828", 700, "end")
        self.e("</svg>")
        path = case_path(name)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(self.o))
        print("wrote", path)


def to_v(y):
    return V_TOP + IH - y


def to_u(panel, x0, x1):
    """정면 X 구간 → 펼친 판 u 구간."""
    if panel == "P2":
        return BW - (x1 - CLR_SIDE), BW - (x0 - CLR_SIDE)
    return x0 - CLR_SIDE, x1 - CLR_SIDE


def panel_outline(ox, oy, s, relief=(False, False), notch=None, rec=(False, False), top=None):
    """펼친 판 외곽: 몸통 + 걸림 탭 + 위·아래 탭 (가운데) (+ 테이프 힌지 1 자리 파냄). ox,oy = (u=0, v=0) 화면 좌표.
    top = 위 컷아웃 (X0, X1, 아래 Y) → 위 탭 대신 위로 열린 컷아웃 (판1·판2, 점퍼 안 B). X는 판 가운데 대칭이라 판2 거울과 같음."""
    p = lambda u, v: (ox + u * s, oy + v * s)
    t0, t1 = TOP_TX[0] - CLR_SIDE, TOP_TX[1] - CLR_SIDE
    eh = EAR_H_P12 if top else EAR_H   # 판1·판2 (위 컷아웃 있는 판)만 걸림 탭 13.5 (2026-12-12)
    if top:
        n0, n1, nv = top[0] - CLR_SIDE, top[1] - CLR_SIDE, to_v(top[2])
        head = [p(0, V_TOP), p(n0, V_TOP), p(n0, nv), p(n1, nv), p(n1, V_TOP), p(BW, V_TOP)]
    else:
        head = [p(0, V_TOP), p(t0, V_TOP), p(t0, 0), p(t1, 0), p(t1, V_TOP), p(BW, V_TOP)]
    pts = head + [p(BW + EAR_W, V_TOP), p(BW + EAR_W, V_TOP + eh), p(BW, V_TOP + eh)]
    if notch is None:
        notch = relief   # 경첩·선 따냄은 경첩 1 쪽 (판1 오른쪽, 판2 왼쪽)
    h0, h1 = to_v(HOLE_Y[1]), to_v(HOLE_Y[0])
    b0, b1 = to_v(HOLE_B_Y[1]), to_v(HOLE_B_Y[0])   # 경첩 1 아래 따냄 (2026-12-12)
    e0, e1 = to_v(REC2_Y[1]), to_v(REC2_Y[0])       # 경첩 2 옆면 들임 (2026-12-12, rec = (u 왼쪽, u 오른쪽))
    if rec[1]:
        pts += [p(BW, e0), p(BW - EDGE_REC, e0), p(BW - EDGE_REC, e1), p(BW, e1)]
    if notch[1]:
        pts += [p(BW, h0), p(BW - HOLE_W, h0), p(BW - HOLE_W, h1), p(BW, h1)]
        pts += [p(BW, b0), p(BW - HOLE_W, b0)] + ([p(BW - HOLE_W, b1), p(BW, b1)] if HOLE_B_Y[0] > 0 else [])
    op = HOLE_B_Y[0] <= 0   # 아래 컷아웃이 판 아래 변까지 열림 → 모서리 계단 (2026-12-13)
    pts += [p(BW - HOLE_W, V_BOT) if notch[1] and op else p(BW, V_BOT), p(t1, V_BOT), p(t1, PH), p(t0, PH), p(t0, V_BOT),
            p(HOLE_W, V_BOT) if notch[0] and op else p(0, V_BOT)]
    if notch[0]:
        pts += ([] if op else [p(0, b1), p(HOLE_W, b1)]) + [p(HOLE_W, b0), p(0, b0)]
        pts += [p(0, h1), p(HOLE_W, h1), p(HOLE_W, h0), p(0, h0)]
    if rec[0]:
        pts += [p(0, e1), p(EDGE_REC, e1), p(EDGE_REC, e0), p(0, e0)]
    pts += [p(0, V_TOP + eh), p(-EAR_W, V_TOP + eh), p(-EAR_W, V_TOP)]
    return pts


def plate_outline(round_u=True):
    """TFT 지지판 외곽 (정면 X, Y): 몸통 0~IH (다른 판처럼 뚜껑 바로 아래까지) + 양 걸림 탭(위) + 핀헤더 반대쪽 탭.
    핀헤더는 판 가장자리를 잘라내지 않고 개구부 (plate_cuts)."""
    L, R = CLR_SIDE, IW - CLR_SIDE
    t0, t1 = TOP_TX
    earL = [(L - EAR_W, IH), (L - EAR_W, IH - EAR_H), (L, IH - EAR_H)]
    earR = [(R, IH - EAR_H), (R + EAR_W, IH - EAR_H), (R + EAR_W, IH)]
    if TFT_HEADER_UP:   # 핀헤더 홈 위로 열림 (2026-12-12: TFT를 앞벽에 먼저 붙임 → 받침판은 귀를 옆벽 위 끝에 걸쳐 앞으로 당긴 뒤 내림, 홈 바닥 PIN_SLOT)
        u0, u1, ub = PIN_SLOT[0], PIN_SLOT[1], PIN_SLOT[2]
        r = PIN_WIN_H / 2   # 홈 바닥 두 모서리 = 옛 장원형 창 끝 반원 (반지름 1.4 ≥ 공구 반지름) → 인서트 구멍 살 그대로
        arc = lambda cx, a0, a1: [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * k / 8)), ub + r + r * math.sin(math.radians(a0 + (a1 - a0) * k / 8))) for k in range(9)]
        u_notch = ([(u1, IH)] + arc(u1 - r, 0, -90) + arc(u0 + r, -90, -180) + [(u0, IH)]) if round_u else [(u1, IH), (u1, ub), (u0, ub), (u0, IH)]   # 절단 폭 검사는 사각 (노치 바닥 = 홈 폭)
        return [(L, 0), (t0, 0), (t0, -TONGUE), (t1, -TONGUE), (t1, 0), (R, 0)] + earR + u_notch + earL
    return [(L, 0), (R, 0)] + earR + [(t1, IH), (t1, IH + TONGUE), (t0, IH + TONGUE), (t0, IH)] + earL


def plate_cuts():
    """지지판 컷아웃: 핀헤더 홈 (2026-12-12 위로 열림, ~~닫힌 장원형 개구부~~, 외곽선에 포함 → 그림·단면용 사각). SD 슬롯은 따내지 않고 누름."""
    return [((PIN_SLOT[0], PIN_SLOT[1], PIN_SLOT[2], IH) if TFT_HEADER_UP else PIN_ZONE, "핀헤더 홈 (위로 열림) 2)")]


def plate_spans_at(x):
    """X 위치에서 지지판이 있는 Y 구간 (측면 단면용, 탭 포함)."""
    lo, hi = (-TONGUE if TFT_HEADER_UP else 0.0), (IH if TFT_HEADER_UP else IH + TONGUE)
    if not (TOP_TX[0] <= x <= TOP_TX[1]):
        lo, hi = max(lo, 0.0), min(hi, IH)
    cuts = []
    for (x0, x1, y0, y1), _ in plate_cuts():
        if x0 <= x <= x1:
            cuts.append((y0, y1))
    spans, y = [], lo
    for c0, c1 in sorted(cuts):
        if c0 > y:
            spans.append((y, c0))
        y = max(y, c1)
    if y < hi:
        spans.append((y, hi))
    return spans


# ================================================================ (1) 펼친 판
def draw_top():
    S = 4.6
    U_P = {"P1": 0.0, "P2": BW + GAP1, "P3": 2 * BW + GAP1 + GAP2}
    total_u = U_P["P3"] + BW
    ox0, oy0 = 170.0, 240.0
    sv = Svg(int(ox0 + (total_u + 2 * EAR_W) * S + 160), 1000)
    sv.text(40, 40, "Z접기 판 — 펼친 평면도 (부품면 = 위)  폴드 판 초안 5", 22, weight=700)
    sv.text(40, 66, "판 3장 + 테이프 힌지 2곳. 모든 부품이 위를 봄 → 접으면 앞에서 뒤로 판1·판2·판3, 판3이 장치 뒷면 "
                    "(판1 부품 → 앞 = TFT 쪽, 판2 부품 → 뒤, 판3 부품 → 앞)", 13, "#555")
    sv.text(40, 88, f"포맥스 {TP:g}T, 치수 mm. 부품 치수 = docs/parts (공식·실측), 자리·개구부는 + 여유 0.2. 판 몸통 {BW:g} × {IH:g} "
                    f"(안쪽 폭 {IW:g} = NodeMCU-32S 길이 {MCU_L:g} + 1)", 13, "#555")
    sv.text(40, 110, NOTE, 12, "#333")
    px = lambda k: ox0 + EAR_W * S + U_P[k] * S
    titles = {"P1": ("판 1 (부품 → 앞)", "NodeMCU-32S 가로 · 레인 · 전원"), "P2": ("판 2 (부품 → 뒤)", "ZE07 · SCD41"),
              "P3": ("판 3 = 뒷면 (부품 → 앞)", "SEN68 · 세운 SEN6x 보드 · SHT45 · 개구부")}

    # 경첩 테이프
    for a, b, kind, col, tys, tw in (("P1", "P2", "테이프 힌지 1 · 산접기", "#1565c0", TAPES1, TAPE1_WD), ("P2", "P3", "테이프 힌지 2 · 골접기", "#d32f2f", TAPES2, TAPE_WD)):
        xa, xb = px(a) + BW * S, px(b)
        for ty in tys:   # 위·아래 두 곳 (2026-12-12)
            sv.rect(xa - tw * S, oy0 + to_v(ty[1]) * S, (xb - xa) + 2 * tw * S, (ty[1] - ty[0]) * S, TAPE + "aa", TAPE, 1)
        xm = (xa + xb) / 2
        sv.line(xm, oy0 - 14, xm, oy0 + PH * S + 14, col, 2, 'stroke-dasharray="9 5"')
        sv.text(xm, oy0 - 22, kind, 12, col, 700, "middle")

    reliefs = {"P1": (False, True), "P2": (True, False), "P3": (False, False)}
    for k in ("P1", "P2", "P3"):
        sv.poly(panel_outline(px(k), oy0, S, reliefs[k], rec=RECS[k], top=PANEL_TOP[k]), FOREX, "#455a64", 2)
        if k == "P1":   # 격벽 아래 탭 슬롯 (2026-12-13)
            for sy0, sy1 in (WALL_SLOT_B, WALL_SLOT_T):
                sv.rect(px(k) + (WALL_SLOT_X[0] - CLR_SIDE) * S, oy0 + to_v(sy1) * S, (WALL_SLOT_X[1] - WALL_SLOT_X[0]) * S,
                        (sy1 - sy0) * S, "#ffffff", "#455a64", 1.5)
        sv.text(px(k) + BW * S / 2, oy0 + PH * S + 26, titles[k][0], 13, "#263238", 700, "middle")
        sv.text(px(k) + BW * S / 2, oy0 + PH * S + 44, titles[k][1], 12, "#455a64", 400, "middle")
        for v0 in ((V_BOT,) if PANEL_TOP[k] else (0.0, V_BOT)):
            a = TOP_TX[0] - CLR_SIDE
            sv.rect(px(k) + a * S, oy0 + v0 * S, TONGUE_L * S, TONGUE * S, "url(#hatch)", "none")

    # 마주 보는 판 (판2 ↔ 판3)의 부품 자리 "그림자" (2026-12-05 사용자): 테두리 없이 연한 채우기, 판 자기 부품·창보다 뒤.
    # 부품은 정면 좌표라 to_u가 판2 거울을 처리 → 접었을 때 겹치는 자리. 판1 ↔ 판2(등 맞댐)는 안 그림
    for k, other in (("P2", "P3"), ("P3", "P2")):
        for ok_, col, x0, x1, y0, y1, h, lab, fn in PARTS:
            if ok_ != other or lab == "SEN6x 브레이크아웃":   # 세운 보드는 좁아 그림자 안 그림
                continue
            u0, u1 = to_u(k, x0, x1)
            sv.rect(px(k) + u0 * S, oy0 + to_v(y1) * S, (u1 - u0) * S, (y1 - y0) * S, col + "1f", "none", 0, 2)
            sv.text(px(k) + u0 * S + 3, oy0 + to_v(y0) * S - 3, lab, 7, col, 400, "start", 'opacity="0.45"')   # 왼쪽 아래 구석 (창 피함)
    def box(k, x0, x1, y0, y1, col, lab, h=None, solid=False, keep=False, dash=False, at="mid", h_bottom=False):
        u0, u1 = to_u(k, x0, x1)
        x, y, w, hh = px(k) + u0 * S, oy0 + to_v(y1) * S, (u1 - u0) * S, (y1 - y0) * S
        if keep:
            sv.rect(x, y, w, hh, "url(#hatch)", "#90a4ae", 1, 3)   # 보이는 판 면의 비움 구역 → 실선
            sv.text(x + w / 2, y + hh / 2 + 4, lab, 10, "#546e7a", 700, "middle")
            return
        if dash:
            sv.rect(x, y, w, hh, "none", col, 1.2, 2, 'stroke-dasharray="10 3 2 3 2 3"')
            tx, ty = x + w - 4, y + hh - 4
            sv.text(tx, ty, lab, 9, col, 700, "start", f'transform="rotate(-90 {tx:.1f} {ty:.1f})"')
            return
        sv.rect(x, y, w, hh, col + ("55" if solid else "33"), col, 2 if solid else 1.5, 3)
        fs = 11 if w > 70 else 9
        hs = f"h {h:.2f}".rstrip("0").rstrip(".") if h is not None else None
        if h_bottom and hs:   # 핀 줄이 가로지르는 보드: 이름은 핀 줄 위, 높이는 핀 줄 아래
            sv.text(x + w / 2, y + hh - 8, hs, 9, "#555", 400, "middle")
            h, hs = None, None
        parts = lab.split("\n") + ([hs] if hs else [])
        n = len(parts)
        ls_ = fs + 4   # 줄 간격 (줄끼리 안 겹치게)
        y_first = {"mid": y + hh / 2 + 4 - (n - 1) * ls_ / 2, "top": y + fs + 4, "bot": y + hh - 6 - (n - 1) * ls_}[at]
        for i, t in enumerate(parts):
            last = h is not None and i == n - 1
            sv.text(x + w / 2, y_first + i * ls_, t, 9 if last else fs, "#555" if last else col, 400 if last else 700, "middle")

    for k, x0, x1, y0, y1, lab in KEEP:
        box(k, x0, x1, y0, y1, None, lab, keep=True)
    for k, col, x0, x1, y0, y1, h, lab, fn in PARTS:
        if k == "P3":
            continue
        name = SHORT.get(lab, lab)
        pin_brd = lab == "SEN6x 브레이크아웃"   # 브레이크아웃: 이름은 핀 줄 위 두 줄, 높이는 핀 줄 아래
        box(k, x0, x1, y0, y1, col, ("SEN6x\n브레이크아웃" if pin_brd else name) + fn, h, at="top" if pin_brd else "mid", h_bottom=pin_brd)
    # 브레드보드에 꽂힌 하우징 구역 (점선)
    for blk, c, x0, x1, y0, y1 in LANE_PLUGS:
        box("P1", x0, x1, y0, y1, PWR, "", dash=True)
    u, _u = to_u("P1", 5.0, 5.0)
    sv.text(px("P1") + u * S, oy0 + to_v(40.0) * S, f"꽂힌 듀폰·점퍼 하우징 {DUPONT_L:g} 3) (점선)", 7, "#555")
    # NodeMCU 안 USB-C·안테나 표시
    u0, u1 = to_u("P1", MCU_X0, MCU_X0 + USB_D)
    sv.rect(px("P1") + u0 * S, oy0 + to_v(USB_Y + USB_W / 2) * S, (u1 - u0) * S, USB_W * S, "#ffffff", MCU, 1.2, 2)
    sv.text(px("P1") + (u0 + 1.5) * S, oy0 + to_v(USB_Y + USB_W / 2) * S - 4, "USB-C → 왼쪽 옆벽", 9, MCU, 700)
    a0, a1 = to_u("P1", IW - CLR_SIDE - MCU_ANT - 0.25, IW - CLR_SIDE - 0.25)
    ym = MCU_Y0 + MCU_W / 2
    sv.rect(px("P1") + a0 * S, oy0 + to_v(ym + MCU_MOD_W / 2) * S, (a1 - a0) * S, MCU_MOD_W * S, "none", MCU, 1, 0)   # 모듈 윗면 (보임) → 실선
    sv.text(px("P1") + (a0 + a1) / 2 * S, oy0 + to_v(ym - MCU_MOD_W / 2) * S + 11, "안테나", 9, MCU, 700, "middle")
    # 판3: 창 → 부품
    for w in WINDOWS:
        if w[0] == "c":
            _, x, y, d, lab, fn = w
            u, _u = to_u("P3", x, x)
            sv.circle(px("P3") + u * S, oy0 + to_v(y) * S, d / 2 * S, "url(#vent)", "#78909c", 1, 'stroke-dasharray="4 3"' if lab in OWN_WIN else "")   # 점선 = 부품 아래 (가려짐)
            ly = oy0 + to_v(y) * S + ((-d / 2 * S - 5) if "팬" in lab else (d / 2 * S + 12))
            if lab not in OWN_WIN:   # 부품이 덮는 자기 창 이름은 부품 글자에
                sv.text(px("P3") + u * S, ly, lab + fn, 9, "#546e7a", 700, "middle")
        else:
            _, x0, x1, y0, y1, lab, fn = w
            u0, u1 = to_u("P3", x0, x1)
            sv.rect(px("P3") + u0 * S, oy0 + to_v(y1) * S, (u1 - u0) * S, (y1 - y0) * S, "url(#vent)", "#78909c", 1, 1, 'stroke-dasharray="4 3"' if lab in OWN_WIN else "")
    for k, col, x0, x1, y0, y1, h, lab, fn in PARTS:
        if k == "P3":
            wl = list(dict.fromkeys(w[5] + w[6] for w in WINDOWS if w[0] == "r" and OWN_WIN.get(w[5]) == lab))
            if lab == "SEN68":   # 판3에 면 A 테이프: 창 셋(팬·Ø6·□7) 사이 가운데에 이름
                box(k, x0, x1, y0, y1, col, "", None, solid=True)
                fw = [w for w in WINDOWS if w[0] == "c" and "팬" in w[4]][0]
                fan_lo = fw[2] - fw[3] / 2
                ym = (fan_lo + max(w[4] for w in WINDOWS if w[0] == "r" and OWN_WIN.get(w[5]) == "SEN68")) / 2   # 팬 아래 ~ □7 위 사이
                uc = sum(to_u(k, x0, x1)) / 2
                for j, (t, fs_, c_) in enumerate((("SEN68" + fn, 11, col), ("면 A → 판3 테이프", 9, col), (f"h {h:g}", 9, "#555"))):
                    sv.text(px(k) + uc * S, oy0 + to_v(ym) * S + (j - 1) * 14 + 4, t, fs_, c_, 700 if j < 2 else 400, "middle")
                continue
            if lab == "SEN6x 브레이크아웃":   # SEN68 옆면에 세움: 부품 (GH·QT) 자리 + PCB 두께
                box(k, x0, x1, y0, y1, col, "", None)
                box(k, BRK_PCB_X, BRK_X1, y0, y1, "#283593", "", None, solid=True)
                bx_, by_ = px(k) + to_u(k, BRK_X0, BRK_X0)[0] * S + 9, oy0 + to_v(y0 + 1.2) * S
                sv.text(bx_, by_, "SEN6x (세움)", 8, "#283593", 700, "start", f'transform="rotate(-90 {bx_:.1f} {by_:.1f})" stroke="#fff" stroke-width="2.5" paint-order="stroke"')
                continue
            if lab == "SHT45":
                box(k, x0, x1, y0, y1, col, "", None, solid=True)
                hx_ = px(k) + (to_u(k, x0, x0)[0] + 8.0) * S
                sv.text(hx_, oy0 + to_v(y1) * S + 34, "SHT45", 10, col, 700, "middle")
                sv.text(hx_, oy0 + to_v(y0) * S - 26, f"h {h:g}", 9, "#555", 400, "middle")
                continue
            box(k, x0, x1, y0, y1, col, lab + fn + "".join(chr(10) + "개구부 " + t for t in wl), h, solid=True,
                at="bot" if lab == "SCD41" else "top")
    # SCD41 받침 (판2, SCD41 아래 → 가려짐 = 점선)
    r0, r1 = to_u("P2", RISER_R[0], RISER_R[1])
    sv.rect(px("P2") + r0 * S, oy0 + to_v(RISER_R[3]) * S, (r1 - r0) * S, RISER_L * S, "none", "#455a64", 1, 0, 'stroke-dasharray="4 3"')
    sv.text(px("P2") + (r0 + r1) / 2 * S, oy0 + to_v(RISER_R[2]) * S - 4, f"받침 {TP:g}T×{RISER_N}", 8, "#455a64", 700, "middle")
    # 보드 고정 홀 (외형만, 판에 구멍 없음), 핀 구멍, 경첩 2를 건너는 일직선 선
    pcol = {p[7]: p[1] for p in PARTS}
    for pnl, holes, pins, lab in (("P3", SHT_HOLES, SHT_PINS, "SHT45"),):
        col = pcol.get(lab, "#546e7a")
        for x, y in holes:   # 부품(PCB) 홀: 부품 외형과 같은 색·실선, 속은 부품색 → 판의 흰 구멍과 구별
            u, _u = to_u(pnl, x, x)
            sv.circle(px(pnl) + u * S, oy0 + to_v(y) * S, SHT_HOLE_D / 2 * S, col + "55", col, 1.0)
        hx = [px(pnl) + to_u(pnl, x, x)[0] * S for x, _y in holes]
        hy = max(oy0 + to_v(y) * S for _x, y in holes)
        for j, t in enumerate(("○ 부품 홀", "(판 구멍 아님)")):   # 두 줄, 보드 아래 QT① 플러그 밑 (위는 ZE07 Ø12 창 이름)
            sv.text(px(pnl) + 5.0 * S, hy + SHT_HOLE_D / 2 * S + 24 + j * 11, t, 8, col, 700, "middle", 'stroke="#fff" stroke-width="3" paint-order="stroke"')
        for _n, x, y in pins:
            u, _u = to_u(pnl, x, x)
            sv.circle(px(pnl) + u * S, oy0 + to_v(y) * S, 0.5 * S, "#ffd54f", "#5d4037", 0.8)
    ub, _u = to_u("P3", SHT_PINS[0][1], SHT_PINS[0][1])
    for n, x, y in (SHT_PINS[0], SHT_PINS[-1]):
        sv.text(px("P3") + ub * S - 6, oy0 + to_v(y) * S + 3, n, 8, "#5d4037", 700, "end")   # 핀 줄 왼쪽 (오른쪽은 □7)
    # 판3 사각 창 이름 (센서 자기 창은 부품 글자에 같이 씀)
    for w in WINDOWS:
        if w[0] == "r" and w[5] not in OWN_WIN:
            _, x0, x1, y0, y1, lab, fn = w
            u0, u1 = to_u("P3", x0, x1)
            if u0 * S < 70:   # 왼쪽 자리 좁음 → 창 위 가운데
                sv.text(px("P3") + (u0 + u1) / 2 * S, oy0 + to_v(y1) * S - 4, f"{lab}{fn}", 9, "#546e7a", 700, "middle")
            else:
                sv.text(px("P3") + u0 * S - 6, oy0 + to_v((y0 + y1) / 2) * S + 4, f"{lab}{fn}", 9, "#546e7a", 700, "end")

    # ZE07 선: 판2 캔 쪽 (핀 땜 자리 → 선 홈), 판1 앞 (선 홈 → 레인). 판1 따냄 없음
    for pnl, pts in (("P2", ZE_WIRE_P2), ("P1", ZE_WIRE)):
        q = []
        for x, y in pts:
            u, _u = to_u(pnl, x, x)
            q.append(f"{px(pnl) + u * S:.1f},{oy0 + to_v(y) * S:.1f}")
        sv.e(f'<polyline points="{" ".join(q)}" fill="none" stroke="#e65100" stroke-width="{ZE_WIRE_W * S * 0.5:.1f}" '
             'stroke-linecap="round" stroke-linejoin="round"/>')   # 보이는 면 위 → 실선
    for n, x, y in ZE_PINS:
        if n in ZE_USE:
            u, _u = to_u("P2", x, x)
            sv.circle(px("P2") + u * S, oy0 + to_v(y) * S, 0.7 * S, "#e65100", "none", 0)
    cu0, cu1 = to_u("P3", SEN_CONN_R[0], SEN_CONN_R[1])
    sv.rect(px("P3") + cu0 * S, oy0 + to_v(SEN_CONN_R[3]) * S, (cu1 - cu0) * S, (SEN_CONN_R[3] - SEN_CONN_R[2]) * S, "none", "#e65100", 1.2, 0)   # 면 B 커넥터 (보임) → 실선
    # SEN68 GH 케이블 (판3 안): 커넥터 → 뒤쪽 모서리 (세운 보드 윗변 위) → GH (판2 쪽에서 꽂음)
    q = [(px("P3") + to_u("P3", x, x)[0] * S, oy0 + to_v(y) * S) for x, y in (((SEN_CONN_R[0] + SEN_CONN_R[1]) / 2, SEN_CABLE_Y), (SEN_CABLE_X, SEN_CABLE_Y), BRK_GH_XY)]
    g0, g1 = to_u("P3", GH_BOX[0], GH_BOX[1])   # GH 플러그 자리 (판2 쪽으로 GH_ROOM)
    sv.rect(px("P3") + g0 * S, oy0 + to_v(GH_BOX[3]) * S, (g1 - g0) * S, GH_W * S, "#66bb6a88", "#1b5e20", 1.2, 0)
    sv.e('<polyline points="' + " ".join(f"{x:.1f},{y:.1f}" for x, y in q) + '" fill="none" stroke="#e65100" stroke-width="3"/>')
    sv.circle(*q[-1], 1.0 * S, "#e65100", "none", 0)
    # STEMMA QT 케이블 3개 (2026-12-26 사진대로): SEN6x 보드 위 QT① · SHT45 위 QT② → 경첩 2 → 판2 → 경첩 1 따냄 → 판1 레인, SHT45 아래 QT③ → 경첩 2 → SCD41 4핀
    sx0, sx1 = to_u("P3", GH_SLACK[0], GH_SLACK[1])   # SEN68 남는 선 예비 자리
    sv.rect(px("P3") + sx0 * S, oy0 + to_v(GH_SLACK[3]) * S, (sx1 - sx0) * S, (GH_SLACK[3] - GH_SLACK[2]) * S, "none", "#1b5e20", 1.2, 3, 'stroke-dasharray="4 3"')
    for i_, t_ in enumerate(("남는 선", "예비", "자리")):
        sv.text(px("P3") + (sx0 + sx1) / 2 * S, oy0 + to_v(13) * S + i_ * 11, t_, 8, "#1b5e20", 700, "middle")
    sv.circle(px("P2") + to_u("P2", ZE_C[0], ZE_C[0])[0] * S, oy0 + to_v(ZE_C[1]) * S, (ZE_CAN_D / 2 + COIL_N[0] * WIRE_D / 2) * S, "none", "#e65100", 1.2, 'stroke-dasharray="4 3"')
    for route, lab, ly in ((QT1_ROUTE, "QT① → 레인", QT1_CROSS_Y), (QT2_ROUTE, "QT② → 레인", QT2_CROSS_Y), (QT3_ROUTE, "QT③ → SCD41", QT3_CROSS_Y)):
        pts = [(px(k) + to_u(k, x, x)[0] * S, oy0 + to_v(y) * S) for k, q in route for x, y in q]
        sv.e('<polyline points="' + " ".join(f"{x:.1f},{y:.1f}" for x, y in pts) + '" fill="none" stroke="#e65100" stroke-width="3" stroke-linejoin="round"/>')
        sv.text((px("P2") + BW * S + px("P3")) / 2, oy0 + to_v(ly) * S + (14 if lab.startswith("QT①") else -6), lab, 9, "#e65100", 700, "middle")
    for _nm, body, plug, _z in QT_PLUGS:   # 커넥터 (보임, 실선) + 플러그·입구 앞 여유 (가는 실선)
        for r_, fill, sw_ in ((body, "#fafafa", 1.2), (plug, "none", 0.8)):
            u0, u1 = to_u("P3", r_[0], r_[1])
            sv.rect(px("P3") + u0 * S, oy0 + to_v(r_[3]) * S, (u1 - u0) * S, (r_[3] - r_[2]) * S, fill, "#e65100", sw_, 1)
    for x, y in [ze_xy(bx, ZE_BAR_YB) for bx in ZE_BAR_X]:   # ZE07 아랫면 쇠 막대 (캔 뒤)
        sv.circle(px("P2") + to_u("P2", x, x)[0] * S, oy0 + to_v(y) * S, ZE_BAR_D / 2 * S, "#cfd8dc", "#455a64", 1.2)
    for _n, x, y in ZE_PINS:
        u, _u = to_u("P2", x, x)
        sv.circle(px("P2") + u * S, oy0 + to_v(y) * S, 0.45 * S, "#263238", "none", 0)
    # 선 홈 (판1·판2, 접으면 겹침)
    for k in ("P1", "P2"):
        u0, u1 = to_u(k, HOLE_XC - HOLE_W / 2, HOLE_XC + HOLE_W / 2)
        ue = u0 if k == "P1" else u1   # 노치 안쪽 끝 (열린 쪽 = 경첩 1)
        uo = u1 if k == "P1" else u0
        ya, yb_ = oy0 + to_v(HOLE_Y[1]) * S, oy0 + to_v(HOLE_Y[0]) * S
        sv.e(f'<polyline points="{px(k) + uo * S:.1f},{ya:.1f} {px(k) + ue * S:.1f},{ya:.1f} {px(k) + ue * S:.1f},{yb_:.1f} {px(k) + uo * S:.1f},{yb_:.1f}" '
             'fill="none" stroke="#e65100" stroke-width="1.6"/>')
    u0, _ = to_u("P1", HOLE_XC - HOLE_W / 2, HOLE_XC)
    sv.text(px("P1") + u0 * S - 18, oy0 + to_v(79.5) * S, "테이프 힌지·선 컷아웃 ↘", 11, "#e65100", 700, "end")

    # 치수
    yb = oy0 + PH * S + 70
    ext = oy0 + PH * S + 4
    sv.dim_h(px("P1"), px("P1") + BW * S, yb, f"몸통 {BW:g}", ext_from=ext)
    sv.dim_h(px("P1") + BW * S, px("P2"), yb + 30, f"{GAP1:g}", ext_from=ext)
    sv.dim_h(px("P2"), px("P2") + BW * S, yb, f"몸통 {BW:g}", ext_from=ext)
    sv.dim_h(px("P2") + BW * S, px("P3"), yb, f"{GAP2:.1f} 5)", ext_from=ext)
    sv.dim_h(px("P3"), px("P3") + BW * S, yb, f"몸통 {BW:g}", ext_from=ext)
    sv.dim_h(px("P1") - EAR_W * S, px("P3") + (BW + EAR_W) * S, yb + 64,
             f"펼친 전체 ≈ {total_u + 2 * EAR_W:.1f} (걸림 탭 포함) 5)", ext_from=oy0 + (V_TOP + EAR_H) * S)
    sv.dim_v(px("P1") - EAR_W * S - 26, oy0, oy0 + PH * S, f"탭 포함 {PH:g}", ext_from=px("P1") + (BW - TONGUE_L) / 2 * S)
    sv.dim_v(px("P1") - EAR_W * S - 110, oy0 + V_TOP * S, oy0 + V_BOT * S, f"몸통 {IH:g}", ext_from=px("P1") - EAR_W * S)
    sv.dim_v(px("P1") - EAR_W * S - 26, oy0 + V_TOP * S, oy0 + (V_TOP + EAR_H_P12) * S, "", ext_from=px("P1") - EAR_W * S)
    sv.text(px("P1") - EAR_W * S - 34, oy0 + (V_TOP + EAR_H_P12 / 2) * S - 30, f"걸림 탭 {EAR_H_P12:g}", 11, "#0d47a1", 700, "end")
    c1 = px("P1") + (BW / 2) * S
    sv.dim_h(c1 - TONGUE_L / 2 * S, c1 + TONGUE_L / 2 * S, oy0 - 40, f"탭 {TONGUE_L:g} × {TONGUE:g}", ext_from=oy0)
    # 판1 주요 위치

    ny = yb + 110
    notes = [
        f"NodeMCU-32S를 가로로: USB-C 끝은 판 가장자리보다 {MCU_X0 - CLR_SIDE:g} 안쪽(왼쪽 옆벽 쪽), 안테나는 오른쪽 끝 (위 10 비움). "
        f"PCB {MCU_PCB_L:g} × {MCU_W:g}, 높이 {MCU_T:g} + 테이프 {TAPE_T:g} 3). BOOT/EN은 판을 빼서 누름",
        f"고정: NodeMCU·SEN68·SCD41 = 양면 폼 테이프 {TAPE_T:g} 3), 브레드보드 = 얇은 테이프 {LANE_TAPE_T:g} 3), HW-764는 브레드보드에 꽂고 {CAP_UF}µF는 HW-764에 납땜. SEN68은 면 A({SEN_WIN_TXT})를 판3 개구부에 테이프 (개구부·구멍을 피해 붙임), 면 B(커넥터)가 판2 쪽",
        f"SHT45: 판에 구멍 없이 양면 테이프 (부품색 원 = 보드 자체 고정 홀, 판은 안 뚫음). 뒤집지 않고 뒷면을 판3에 (부품면·QT가 판2 쪽, 칩은 판2–판3 사이 공기를 잼 §5.1, 판3 사각 구멍 {SHT_WIN:g} × {SHT_WIN:g} → PCB 홈으로도 바깥 공기). 테이프는 구멍·칩 둘레 ㄷ자 홈 ≈{SHT_KEEP[0]:g} × {SHT_KEEP[1]:g}을 피해 (각주 10)",
        f"SEN6x 보드: SEN68 옆면 (SHT45 쪽)에 세워 테이프 {BRK_GAP:g} (2026-12-25 사용자, ~~SHT45 위에 핀헤더로 쌓음~~). 긴 변 위아래, GH가 판2 쪽, 판3에서 {BRK_ZB:g}~{BRK_TOP:.1f} → GH 플러그 자리 {GAP2 - BRK_TOP:.1f}. 자세히 = panel3-sen6x-upright.svg",
        f"SEN68: " + ("위아래 뒤집음" if SEN_FLIP else "처음 방향 (뒤집으면 케이블이 옆벽에 막힘)") + ", 플러그는 몸체 안 (판2 컷아웃 없음), 커넥터 = 면 B의 Ø6 쪽 긴 변 (점선, 2026-12-26 사진 + 데이터시트 그림 1), "
        + "케이블 (주황 실선) → " + ("옆벽 쪽" if SEN_CABLE_RIGHT else "세운 SEN6x 보드 GH")
        + f". 선은 보드 아래의 빈 옆쪽으로 나와 GH로 올라감. 남는 선은 몸체에 감아 정리 (면 B ↔ 판2 {GAP2 - TAPE_T - SEN_H:.1f}, 접을 때 확인), 안 접히면 예비 = 초록 점선 자리",
        "판3 (= 뒷벽): 이미 만든 측정기는 떼거나 옮기지 않음. 아래 순서와 자리는 새로 붙일 때의 권장",
        f"   ① SHT45 (보드가 □{SHT_WIN:g} 구멍보다 앞에서 본 오른쪽 {SHT_X0 + SHT_W - SHT_SLOT[0][2]:.1f} · 왼쪽 {SHT_SLOT[0][1] - SHT_X0:.1f} 더 나오게) + QT②·③ → ② 판 밖에서 SEN68 옆면에 SEN6x 보드 (SEN68 위 끝에서 {SEN_Y0 + SEN_L - BRK_Y1:.1f}, 면 B에서 {TAPE_T + SEN_H - BRK_TOP:.1f} 안쪽) + GH·QT①",
        f"   → ③ SEN68을 곧게 내려 붙임 (판3 오른쪽 옆면에서 {IW - CLR_SIDE - SEN_X0 - SEN_W:.1f}) → ④ 남는 선 정리 → ⑤ 접기",
        f"SCD41: 판2 왼쪽 아래에 세로로 PCB 테이프 — 센서(덮개)가 아래 끝(바닥 통기구 쪽, 판3 □10은 옆벽 쪽 살 2), 4핀이 위 끝(판3 SHT45 쪽) (받침 = 포맥스 {TP:g}T × {RISER_N} 블록 {RISER_W:g} × {RISER_L:g} 위·아래 테이프, docs/parts/scd41_riser. 핀헤더 빼고 선 납땜, 뒷면 납땜 끝 ≤ {TAPE_T - 0.2:g}로 자름 3)), 덮개가 판3 쪽, 판3 구멍 □{SCD_WIN:g} (덮개 ↔ 판3 {GAP2 - SCD_H:.2f}). 4핀 ← QT③",
        f"STEMMA QT 케이블 3개 (주황 실선, 2026-12-26 사용자 사진대로): QT① 레인 → SEN6x 보드 위, QT② 레인 → SHT45 위 (둘 다 {QT_FIXED} mm 암-점퍼, 남는 길이는 ZE07 캔 둘레 주황 점선), QT③ SHT45 아래 → SCD41 (끝 잘라 납땜).",
        f"   SEN6x 보드 아래 QT는 빔. 레인에서 QT①이 꽂힌 칸 번호는 사진으로 확정 못 함 → 확인 필요. 흰 네모 = QT 커넥터, 가는 네모 = 플러그·입구 앞 여유 {QT_PLUG_L:g} 3)",
        f"ZE07-CO: 6번 핀만 제거하고 나머지는 자르지 않고 판2에 눌러 박음 (구멍 없음, 점 = 핀 자리). 아랫면 쇠 막대 2개 ({ZE_EL_H:g}, 회색 원 2) 사진에서 잰 자리)가 판2에 닿아 PCB가 {ZE_LIFT:g} 뜨고 핀은 {ZE_PIN_IN:g} 5) 박힘, 캔 윗면까지 {ZE_H:.2f} 5). "
        f"누를 때는 캔이 아니라 PCB 가장자리 핀 줄을 누르고, 마지막은 막대 높이 (13번 핀과 맞은편 빈 구멍)를 누름. 판1 컷아웃 없음",
        f"{ZE_CUT_TXT}. 번호 확인·박는 법 = ze07-pin-cut.svg",
        f"ZE07 선: PCB 캔 쪽 면의 핀 땜 자리에 납땜 (사용자 결정) — 15 Vin·14 GND·8 TXD (판2 주황 점) → 캔 옆 오른쪽으로 선 홈 → "
        f"판1 앞으로 나와 Vin·GND는 전원 레인 (듀폰), TXD는 IO16 (주황 실선 = Vin 대표). 캔 Ø{ZE_CAN_D:g}·판3 개구부 Ø{ZE_GAS_WIN:g}과 안 겹침",
        f"ZE07 캔 윗면 ↔ 판3 {GAP2 - ZE_H:.2f} 5) → 판3 가스 개구부 Ø{ZE_GAS_WIN:g} 3) 그대로. {CAP_UF}µF 지름 {CAP_D:g} · 길이 {CAP_LEN:g} (실측)은 HW-764 바로 위에 누움 (모듈 3V3·GND에 납땜, 2026-12-27 실물). 브레드보드·모듈·{CAP_UF}µF 자리 = 사진 2) ±2",
        f"AMS1117-3.3 모듈 (실측 {AMSM_L:g} × {AMSM_W:g} × {AMSM_T:g}): ~~핀헤더 떼고 패드 납땜·테이프~~ → 앵글 핀헤더(콘덴서 면) 그대로 세워 (PCB ⟂ 판1, 높이 Z {AMS_ST_Z[0]:.2f}~{AMS_ST_Z[1]:.2f} 3)) 브레드보드 맨 위 줄에 오른쪽에서 꽂음 (DEC-PWR-06). "
        f"점선 = 꽂힌 듀폰·점퍼 하우징 {DUPONT_L:g} 3). TO-220은 예비 (판1에 자리 없음)",
        f"테이프 힌지·선 컷아웃 {HOLE_W:g} × {HOLE_L:g} (판1·판2 같은 자리, 걸림 탭 바로 아래, 테이프 힌지 1 가장자리로 열림): 테이프 힌지 1가 안에서 감기고 선은 테이프 바깥 ↔ 옆벽 클리어런스로 판 옆면을 따라 지나감. 판3 센서 선은 테이프 힌지 2 쪽(왼쪽)으로 건너감",
        f"테이프 힌지(살구색, tesa 천 테이프 두께 {HINGE_TAPE_T:g} 3))는 부품면에: 테이프 힌지 1 위 Y {TAPE1_Y[0]:g}~{TAPE1_Y[1]:g} · 아래 Y {TAPE1B_Y[0]:g}~{TAPE1B_Y[1]:g} 판 가장자리에서 {TAPE1_WD:g}씩 (걸림 탭 아래 테이프 힌지·선 컷아웃 {RELIEF:g} 안에서 감기고 판 면에 {TAPE1_WD - HOLE_W:g} 붙음, 2026-12-05 ~~0.5~~), 테이프 힌지 2 위 Y {TAPE2B_Y[0]:g}~{TAPE2B_Y[1]:g} · 아래 Y {TAPE2_Y[0]:g}~{TAPE2_Y[1]:g} 폭 {TAPE_WD:g}씩 (2026-12-12 사용자: 테이프 힌지마다 위·아래 두 곳, 같은 접는 선). 테이프 힌지 2 자리는 판2·판3 옆면을 {EDGE_REC:g} 들임 (Y {REC2_Y[0]:g}~{REC2_Y[1]:g}, 테이프가 판 바깥선 밖으로 안 나와 옆벽과 안 비빔, 관통 절단만), 테이프 힌지 1 아래도 컷아웃 {HOLE_W:g} × {HOLE_B_Y[1] - HOLE_B_Y[0]:.1f} 안에서 감김. "
        f"테이프 힌지 2 펼친 클리어런스 {GAP2:.1f} = 판2·판3 사이 5)",
        "연한 초록 (테두리 없음) = 마주 보는 판의 부품 자리 (판2 위 = 판3 부품, 판3 위 = 판2 부품, 접으면 겹치는 곳)",
        "선: 실선 = 보이는 것 (부품면 쪽에서 봄), 점선 = 가려진 것 (부품 아래 판3 개구부), 굵은 긴 점선 = 접는 선 (테이프 힌지), 이점쇄선 = 참고 위치 (AMS1117 핀헤더 단 채)",
        f"판3 점무늬 = 개구부 ({SEN_WIN_TXT}·ZE07 Ø{ZE_GAS_WIN:g}·SHT45 □{SHT_WIN:g}·SCD41 □{SCD_WIN:g}, SEN68 개구부는 구멍 + {WIN_EXTRA:g}), 부품색 작은 원 = 보드(PCB) 자체 고정 홀, 판에는 구멍 없음 (테이프 고정). 판1 오른쪽 아래 빗금 = 안테나 위 비움",
    ]
    for i, s in enumerate(notes):
        sv.text(40, ny + i * 22, "· " + s, 12, "#333")
    sv.h = int(ny + len(notes) * 22 + 20)
    sv.save("fold-panel-top.svg")


# ================================================================ (1b) 펼친 판 배선 그림 (Fritzing 브레드보드 보기 스타일)
# 2026-12-05 사용자 "패널 탑 모양은 Fritz 스타일로 … 결국 완성해야 하니까": 같은 좌표 (PARTS·핀·선 경로)로 그려 부품 자리가 항상 같음.
# 치수선 없음 (치수는 fold-panel-top.svg). 연결 = docs/spec/design.md DES-HW-03 + 레인 2덩어리 (전원·신호). 선 경로는 대략 (실제 길이·묶음은 조립 때)
WC = {"5V": "#b71c1c", "3V3": "#e53935", "3V3S": "#ff6d00", "GND": "#263238", "SDA": "#1e88e5", "SCL": "#f9c80e",
      "TXD": "#2e7d32", "ADC": "#78909c", "SCK": "#8e24aa", "MOSI": "#43a047", "MISO": "#00acc1", "CS": "#00897b",
      "DC": "#8d6e63", "RST": "#9e9e9e", "LED": "#ec407a", "TCS": "#ad1457", "TIRQ": "#9ccc65", "GH": "#b0bec5"}
# NodeMCU-32S 핀 (흔한 38핀 판, gen_wiring_nodemcu32s.py와 같음). 판1에 가로 (USB-C 왼쪽, 안테나 오른쪽) =
# 세로 그림을 시계 방향 90° 돌림 → J1(왼쪽 줄)이 위 줄, J3(오른쪽 줄)이 아래 줄, 1번 핀이 안테나 쪽(오른쪽) 3)
MCU_J1 = ["3V3", "EN", "36", "39", "34", "35", "32", "33", "25", "26", "27", "14", "12", "GND", "13", "SD2", "SD3", "CMD", "5V"]
MCU_J3 = ["GND", "23", "22", "TX", "RX", "21", "GND", "19", "18", "5", "17", "16", "4", "0", "2", "15", "SD1", "SD0", "CLK"]
MCU_J1_Y, MCU_J3_Y = MCU_Y0 + MCU_W - 1.3, MCU_Y0 + 1.3


def mcu_pin(row, name):
    names, y = (MCU_J1, MCU_J1_Y) if row == "J1" else (MCU_J3, MCU_J3_Y)
    if "@" in name:   # 같은 이름이 여럿 (GND): "GND@7" = 그 줄 7번 핀
        nm_, n = name.split("@")[0], int(name.split("@")[1])
        assert names[n - 1] == nm_, (row, name)
        return IW / 2 - 9 * 2.54 + 2.54 * (19 - n), y
    n = names.index(name) + 1
    return IW / 2 - 9 * 2.54 + 2.54 * (19 - n), y


# 분압 2조 (DIV_R, 전원 레인 아래): 패드 = 입력 (왼쪽, 띠 쪽) · GND · 탭 (오른쪽, → IO34·35). 위 5V → IO34, 아래 센서 3.3V → IO35 3)
# ~~DIV_PADS·DIV_IN_X·DIV_G_X·DIV_T_X (분압 패드, AMS 위)~~ → 분압은 예정 (DIV_R 점선, 선 없음, 2026-12-27)
RELIEF_Y = {"ZE_VIN": 62.4, "ZE_GND": 63.0, "ZE_TXD": 63.6}   # (~~69.8·70.4·71.0~~ 2026-12-12 컷아웃 레인 높이로) 따냄을 지나는 ZE07 선 Y (아래부터, 판2 교차 0 유지)
SCD_HDR_PINS = [(nm, SCD_HDR[0] + (i - 1.5) * 2.54, SCD_HDR[1]) for i, nm in enumerate(("GND", "VDD", "SCL", "SDA"))]   # 모듈 인쇄 글자, 2026-12-26 사용자 사진으로 확인 (~~VCC·GND·SCL·SDA~~: VDD와 GND가 바뀌어 있었음)
_j = lambda nm, row="J1": mcu_pin(row, nm)
_ZP = {n: (x, y) for n, x, y in ZE_PINS}
QT_CABLES = [("QT①", QT1_ROUTE), ("QT②", QT2_ROUTE), ("QT③", QT3_ROUTE)]   # STEMMA QT 케이블 (띠로 그림)


# 칸 끝 (하우징 끝 X, 칸 Y + 그림 어긋남). 단(Z)은 겹쳐 보이므로 그림에서만 Y로 살짝 벌림 (선 교차가 적게)
SLOT_OFF = {("레인", 0): {"5V": -0.9, "GND": -0.3, "SCL": 0.3, "SDA": 0.9},   # 2026-12-12 C안: 아래부터 통로 X 순서와 같게 (교차 없음)
            ("레인", 1): {"5V": -0.4, "GND": 0.4},
            ("레인", 2): {"3.3V": -0.6, "GND": -0.2, "SCL": 0.2, "SDA": 0.6},
            ("레인", 3): {"3.3V": -0.6, "GND": -0.2, "SCL": 0.2, "SDA": 0.6}}
QT2_FAN_Y = {"3.3V": 56.0, "GND": 56.3, "SCL": 56.6, "SDA": 56.9}      # QT② 끝 듀폰 4가닥이 갈라지는 Y (칸 3과 칸 4 사이)
QT1_FAN_Y = {"3.3V": 58.7, "GND": 59.15, "SCL": 59.7, "SDA": 60.1}    # QT①
QT_FAN_STARTS = {nm: [(f_[0], y) for y in d_.values()] for nm, f_, d_ in (("QT①", QT1_FAN, QT1_FAN_Y), ("QT②", QT2_FAN, QT2_FAN_Y))}


def slot_end(blk, col, row):
    return (LANE_X_END, LANE_COLS[blk][col] + SLOT_OFF[(blk, col)][row])


RX_MAX = round(51.0 - (WIRE_D / 2 + 0.5), 2)   # 49.95: 옆벽 안쪽 ↔ 선 중심 ≥ 선 반지름 + 0.5 (2026-12-12 3D 검사)


def build_wires():
    """선: (색 키, [(판, [(X, Y), ...]), ...]) — 정면 좌표, 판이 바뀌면 테이프 힌지 (판2–판3은 TAPE2_Y 안, 판1–판2는 컷아웃 HOLE_Y 안).
    판1: 꽂는 선 (NodeMCU 점퍼 · ZE07·QT② 듀폰)은 레인 하우징 끝 (오른쪽)에서 나옴. 띠 뒤 납땜 선은 BACK_WIRES (따로)."""
    e = slot_end
    # 2026-12-12 C안: 하우징 끝 X 47 = 선 컷아웃 (X 47~51, Y 47.5~72) 왼쪽 가장자리. 판1 선은 모두 컷아웃 안에서 오르내리고,
    # NodeMCU 쪽은 5V 캡 (X ~33.5) ↔ 안테나 비움 (X 38.25~) 사이 통로 X 34~37.75 + 안테나 비움 위 띠 Y 47.2~48.6으로 다님 (선 7가닥).
    # 통로 X (왼→오) = 띠 Y (위→아래) = 컷아웃 X (왼→오) = 칸 Y (아래→위) 순서로 교차 없이
    cx_ = {"5V": 34.1, "GND": 34.5, "SCL": 34.9, "SDA": 35.3}
    by_ = {"5V": 47.96, "GND": 47.78, "SCL": 47.6, "SDA": 47.42}   # 꽂힌 하우징 (아래 끝 48.15) 아래. ~~48.6~47.85~~
    ux_ = {"5V": 47.3, "GND": 47.6, "SCL": 47.9, "SDA": 48.2}
    src = {"5V": [_j("5V"), (_j("5V")[0], 36.6), (cx_["5V"], 36.6)],
           "GND": [_j("GND"), (_j("GND")[0], 36.2), (cx_["GND"], 36.2)],
           "SCL": [_j("22", "J3"), (_j("22", "J3")[0], 11.6), (cx_["SCL"], 11.6)],
           "SDA": [_j("21", "J3"), (_j("21", "J3")[0], 16.0), (cx_["SDA"], 16.0)]}
    W = []
    for n in ("5V", "GND", "SCL", "SDA"):
        t = e("레인", 0, n)
        W.append((n, [("P1", src[n] + [(cx_[n], by_[n]), (ux_[n], by_[n]), (ux_[n], t[1]), t])]))
    # 위에서 내려오는 선 (TXD·분압 탭 2): 컷아웃 오른쪽으로 내려와 띠 아래 Y 47.2~47.6으로 통로 → 보드
    # 2026-12-12 3D 검사 (case-cad c9fbc32): 옆벽 안쪽 X 51 ↔ 선 중심 ≥ 선 반지름 + 0.5 → 오른쪽 무리 X ≤ RX_MAX (~~ZE 49.5·49.9, TXD 50.3, 분압 50.55·50.8~~)
    rx_ = dict(zip(("ZE_VIN", "ZE_GND", "TXD", "ADC3", "ADC5"), (49.2, 49.4, 49.6, 49.75, RX_MAX)))
    W += [
        # ~~분압 탭 → IO34·IO35~~: 손 케이스에 아직 없음 (예정, 2026-12-27)
        # ZE07 (판2 캔 쪽 핀 땜 자리) → 선 컷아웃 → 판1: Vin·GND 듀폰 → 레인 칸 2, TXD → 보드 IO16 납땜 (레인 안 거침)
        ("5V", [("P2", [_ZP[15], (_ZP[15][0] + 3.0, _ZP[15][1]), (_ZP[15][0] + 3.0, RELIEF_Y["ZE_VIN"]), (HOLE_XC, RELIEF_Y["ZE_VIN"])]),
                ("P1", [(HOLE_XC, RELIEF_Y["ZE_VIN"]), (rx_["ZE_VIN"], RELIEF_Y["ZE_VIN"]), (rx_["ZE_VIN"], e("레인", 1, "5V")[1]), e("레인", 1, "5V")])]),
        ("GND", [("P2", [_ZP[14], (_ZP[14][0] + 2.2, _ZP[14][1]), (_ZP[14][0] + 2.2, RELIEF_Y["ZE_GND"]), (HOLE_XC, RELIEF_Y["ZE_GND"])]),
                 ("P1", [(HOLE_XC, RELIEF_Y["ZE_GND"]), (rx_["ZE_GND"], RELIEF_Y["ZE_GND"]), (rx_["ZE_GND"], e("레인", 1, "GND")[1]), e("레인", 1, "GND")])]),
        ("TXD", [("P2", [_ZP[8], (_ZP[8][0] + 3.8, _ZP[8][1]), (_ZP[8][0] + 3.8, RELIEF_Y["ZE_TXD"]), (HOLE_XC, RELIEF_Y["ZE_TXD"])]),
                 ("P1", [(HOLE_XC, RELIEF_Y["ZE_TXD"]), (rx_["TXD"], RELIEF_Y["ZE_TXD"]), (rx_["TXD"], 47.2), (36.3, 47.2), (36.3, 19.5),
                         (_j("16", "J3")[0], 19.5), _j("16", "J3")])]),
    ]
    # QT② 케이블 끝 (판1, 듀폰 4가닥) → 3.3V는 전원 레인, GND·SCL·SDA는 신호 레인 (높은 칸일수록 오른쪽 X에서 오름)
    fx = QT2_FAN[0]
    for col, fan_y in ((2, QT2_FAN_Y), (3, QT1_FAN_Y)):   # QT② → 칸 3, QT① → 칸 4 (실물 칸 번호는 확인 필요)
        for net, key, xv in (("3V3S", "3.3V", 48.3), ("GND", "GND", 48.0), ("SCL", "SCL", 47.7), ("SDA", "SDA", 47.4)):   # 팬 Y 낮은 선일수록 오른쪽 X
            t = e("레인", col, key)
            W.append((net, [("P1", [(fx, fan_y[key]), (xv, fan_y[key]), (xv, t[1]), t])]))
    # QT③ 케이블 끝 (판2 SCD41 위) → 4핀 (GND·VDD·SCL·SDA) 납땜
    for i, (nm, x, y) in enumerate(SCD_HDR_PINS):
        net = {"VDD": "3V3S", "GND": "GND", "SCL": "SCL", "SDA": "SDA"}[nm]
        q = QT3_ROUTE[-1][1][-1]
        W.append((net, [("P2", [(q[0] + (i - 1.5) * 0.45, q[1]), (x, y + 1.6), (x, y)])]))
    return W


def build_back_wires():
    """모듈에 직접 납땜한 다리 (판1): 470µF +·− → HW-764 3V3·GND. 그림에서 겹쳐 보여도 이어지지 않음 → 교차 셈에서 뺌. ~~띠 뒤 납땜 (1000µF·분압)~~"""
    x0, _x1, y0, _y1, _nm = CAPS_P1[0]
    return [(n_, [("P1", [(x0 + dx, y0 + 0.6), (x0 + dx, AMS_ST[3] - 1.2)])]) for n_, dx in (("3V3S", 1.4), ("GND", 0.6))]


def _segs(wires, panel=None):
    out = []
    for net, segs in wires:
        for k, q in segs:
            if panel is None or k == panel:
                out += [(net, k, a, b) for a, b in zip(q, q[1:]) if a != b]
    return out


def _touch(a, b, c, d, eps=1e-6):
    """선분 ab, cd가 한 점이라도 닿음 (가로·세로·평행 겹침 포함)."""
    def orient(p, q, r):
        v = (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
        return 0 if abs(v) < eps else (1 if v > 0 else -1)

    def on(p, q, r):
        return min(p[0], q[0]) - eps <= r[0] <= max(p[0], q[0]) + eps and min(p[1], q[1]) - eps <= r[1] <= max(p[1], q[1]) + eps
    o1, o2, o3, o4 = orient(a, b, c), orient(a, b, d), orient(c, d, a), orient(c, d, b)
    if o1 != o2 and o3 != o4:
        return True
    return ((o1 == 0 and on(a, b, c)) or (o2 == 0 and on(a, b, d)) or (o3 == 0 and on(c, d, a)) or (o4 == 0 and on(c, d, b)))


def count_crossings(wires, panel="P1", cables=None):
    """다른 색 선끼리 닿는 곳 수 (교차·겹침·T자 = 잘못 이어 보이는 곳). 같은 색끼리는 이어도 되므로 셈 안 함.
    레인 위를 지나 다른 줄 띠를 건너는 것은 선끼리가 아니므로 셈 안 함."""
    S_ = _segs(list(wires) + [("QT", r) for _n, r in (QT_CABLES if cables is None else cables)], panel)
    return sum(1 for i in range(len(S_)) for j in range(i + 1, len(S_))
               if S_[i][0] != S_[j][0] and _touch(S_[i][2], S_[i][3], S_[j][2], S_[j][3]))


WIRES = build_wires()
BACK_WIRES = build_back_wires()
ZE_WIRE = [pts for net, segs in WIRES for k, pts in segs if k == "P1" and net == "5V" and pts[0][0] == HOLE_XC][0]   # 판1 ZE07 Vin 선 (묶음 대표, 검사용)
LANE_PLUGS = [(blk, c, LANE_ENT_X, LANE_X_END, LANE_COLS[blk][c] - LANE_P / 2, LANE_COLS[blk][c] + LANE_P / 2)
              for (blk, c), sl in LANE_SLOTS.items() if sl and not any(v.startswith("AMS") for v in sl.values())]   # 꽂힌 하우징 구역
WARN, OKS = check()
# TFT (앞벽, 판 아님): 보드 핀에서 짧은 꼬리 + 이름표 (선은 판1 앞 ↔ TFT 핀헤더)
# VCC → 보드 5V 핀 (J1 19번, W01과 같은 패드에 선 두 가닥), GND → 보드 J3 7번 GND (IO21·IO19 사이: TFT MISO·SCK 선이 이미 오는 자리,
# 격벽 왼쪽 통로에서 가장 가까운 J1 GND는 W02 자리라 피함, J3 1번 GND는 안테나 쪽). TFT 모듈 자체 3.3V 레귤레이터, J1 점퍼 열림 (사용자 2026-12-05).
# 2026-12-23 사용자 "NodeMCU 의 핀에서 TFT 전원은 직접 받을거야" · "5V 핀" (~~레인 칸 4 5V·GND 단, 듀폰~~, ~~보드 3V3 → TFT VCC~~)
TFT_GND_PIN = "GND@7"
TFT_NETS = [("VCC", "5V", "J1", "5V"), ("GND", "GND", "J3", TFT_GND_PIN), ("CS", "CS", "J1", "27"), ("RESET", "RST", "J1", "25"),
            ("DC", "DC", "J1", "26"), ("SDI(MOSI)", "MOSI", "J3", "23"), ("SCK", "SCK", "J3", "18"), ("LED", "LED", "J1", "32"),
            ("SDO(MISO)", "MISO", "J3", "19"), ("T_CLK", "SCK", "J3", "18"), ("T_CS", "TCS", "J1", "33"), ("T_DIN", "MOSI", "J3", "23"),
            ("T_DO", "MISO", "J3", "19"), ("T_IRQ", "TIRQ", "J3", "4")]
# TFT 신호선 = 실물 선 색 (사용자 2026-12-23 "내가 가진 와이어가 노초파 밖에 없어서", "폴드 판 배선 그림에도 이 색으로 표시해줘").
# 기준: docs/gen_tft_wire_colors.py WIRES (5e6738a). 같은 망 (MOSI T06·T12, SCK T07·T10, MISO T09·T13)은 같은 색. 같은 색은 T 번호로 구분.
# WC (다른 선, cad·review도 씀)는 그대로 두고 TFT 그림에서만 씀. T01 VCC·T02 GND는 WC 그대로
TFT_Y, TFT_G, TFT_B = "#f9c80e", "#43a047", "#1e88e5"
TFT_WC = {"RST": TFT_Y, "MOSI": TFT_Y, "LED": TFT_Y, "DC": TFT_G, "SCK": TFT_G, "TIRQ": TFT_G, "CS": TFT_B, "MISO": TFT_B, "TCS": TFT_B}
TFT_TXT = {TFT_Y: "#9a7400", TFT_G: "#2e7d32", TFT_B: "#1565c0"}   # 흰 바탕 글자 (노랑은 어둡게)
tft_wc = lambda net: TFT_WC.get(net, WC[net])


def wiring_check():
    """판 사이 선은 테이프 힌지 구간 안 (판1–판2 = 컷아웃 HOLE_Y, 판2–판3 = TAPE2_Y), 끝점 일치."""
    bad = []
    for net, segs in WIRES + QT_CABLES:
        for (pa, qa), (pb, qb) in zip(segs, segs[1:]):
            if qa[-1] != qb[0]:
                bad.append(f"{net} {pa}→{pb} 끝점 다름 {qa[-1]} {qb[0]}")
            y = qa[-1][1]
            span = HOLE_Y if {pa, pb} == {"P1", "P2"} else TAPE2_Y
            if not span[0] <= y <= span[1]:
                bad.append(f"{net} {pa}→{pb} Y {y:g} 테이프 힌지 구간 {span} 밖")
        for _pa, pts in (segs if (net, segs) in WIRES else []):   # 선 (QT 케이블 제외): 옆벽 안쪽 (X 0 · 51) ↔ 선 중심 ≥ 선 반지름 + 0.5 (2026-12-12 3D 검사)
            for x, _y in pts:
                if not 51.0 - RX_MAX - 1e-9 <= x <= RX_MAX + 1e-9:
                    bad.append(f"{net} {_pa} X {x:g}: 옆벽까지 {min(x, 51.0 - x):.2f} < 선 반지름 + 0.5 {51.0 - RX_MAX:.2f}")
    return bad


def draw_wiring(tft_colors=False):
    """배선 그림. tft_colors=True = TFT 신호선만 실물 선 색 (노랑·초록·파랑) + T 번호 라벨인 별도 그림
    (2026-12-23 사용자 "별도로 만들어줘" → fold-panel-wiring-tft-colors.svg, 기존 fold-panel-wiring.svg는 그대로)."""
    tcol = tft_wc if tft_colors else (lambda n: WC[n])
    S = 10.0
    U_P = {"P1": 0.0, "P2": BW + GAP1, "P3": 2 * BW + GAP1 + GAP2}
    total_u = U_P["P3"] + BW
    tft_w = 330
    ox0, oy0 = 90.0 + tft_w, 200.0
    sv = Svg(int(ox0 + (total_u + 2 * EAR_W) * S + 60), 1000)
    sv.e('<defs><linearGradient id="can" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#f5f7f8"/><stop offset="1" stop-color="#9ea7ad"/></linearGradient>'
         '<linearGradient id="sen" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#5f6a72"/><stop offset="1" stop-color="#2f363b"/></linearGradient>'
         '<linearGradient id="capg" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#0d47a1"/><stop offset=".5" stop-color="#42a5f5"/><stop offset="1" stop-color="#0d47a1"/></linearGradient>'
         '<radialGradient id="zecan" cx=".4" cy=".35" r=".7"><stop offset="0" stop-color="#ffffff"/><stop offset="1" stop-color="#9aa3a9"/></radialGradient>'
         '<filter id="sh" x="-10%" y="-10%" width="120%" height="120%"><feDropShadow dx="1.5" dy="2" stdDeviation="1.3" flood-opacity=".35"/></filter>'
         '<pattern id="perf" width="25.4" height="25.4" patternUnits="userSpaceOnUse"><circle cx="12.7" cy="12.7" r="3" fill="#7a5a2e"/></pattern></defs>')
    sv.text(40, 40, "Z접기 판 — 배선 그림 (Fritzing 브레드보드 보기 스타일, 부품면 = 위)  폴드 판 초안 5"
            + ("  · TFT 신호선 실물 선 색" if tft_colors else ""), 22, weight=700)
    sv.text(40, 66, "부품 자리·선 경로는 펼친 평면도(fold-panel-top.svg)와 같은 좌표 (같은 생성기 gen_fold_case_draft.py). 치수는 그쪽 도면. "
                    "연결은 docs/spec/design.md DES-HW-03 + 레인 = 25핀 브레드보드 5 × 5 (손 케이스 실물, 2026-12-27)", 13, "#555")
    sv.text(40, 88, "선 경로는 대략 (실제 길이·묶음은 조립 때). 판 사이 선은 테이프 힌지 1 컷아웃(판1–판2) · 테이프 힌지 2 구간(판2–판3) 안으로만 건넘. "
                    "선이 겹쳐 보이는 곳 = 위로 지나감 (점이 있어야 이어짐)", 13, "#555")
    sv.text(40, 110, "빨간 ▲ = 확인 필요 (실물 인쇄·실측으로 확인 후 생성기 상수만 고침)", 13, "#c62828", 700)
    px = lambda k: ox0 + EAR_W * S + U_P[k] * S
    P = lambda k, x, y: (px(k) + to_u(k, x, x)[0] * S, oy0 + to_v(y) * S)

    def R(k, x0, x1, y0, y1):
        u0, u1 = to_u(k, x0, x1)
        return px(k) + u0 * S, oy0 + to_v(y1) * S, (u1 - u0) * S, (y1 - y0) * S

    def warn(x, y, s, anchor="start", size=10):
        sv.text(x, y, "▲ " + s, size, "#c62828", 700, anchor, 'stroke="#fff" stroke-width="3" paint-order="stroke"')

    lab_halo = 'stroke="#fff" stroke-width="3" paint-order="stroke"'
    # 판·경첩
    for a, b, kind, col, tys, tw in (("P1", "P2", "테이프 힌지 1 · 산접기 (컷아웃 안)", "#1565c0", TAPES1, TAPE1_WD), ("P2", "P3", "테이프 힌지 2 · 골접기", "#d32f2f", TAPES2, TAPE_WD)):
        xa, xb = px(a) + BW * S, px(b)
        for ty in tys:   # 위·아래 두 곳 (2026-12-12)
            sv.rect(xa - tw * S, oy0 + to_v(ty[1]) * S, (xb - xa) + 2 * tw * S, (ty[1] - ty[0]) * S, "#c9a27a", "#8d6e63", 1, 2,
                    'opacity="0.9"')
            for yy in range(int(to_v(ty[1]) * S), int(to_v(ty[0]) * S), 7):   # 천 테이프 결
                sv.line(xa - tw * S, oy0 + yy, xb + tw * S, oy0 + yy, "#b08860", 0.6)
        xm = (xa + xb) / 2
        sv.line(xm, oy0 - 14, xm, oy0 + PH * S + 14, col, 2, 'stroke-dasharray="9 5"')
        sv.text(xm, oy0 - 22, kind, 12, col, 700, "middle")
    reliefs = {"P1": (False, True), "P2": (True, False), "P3": (False, False)}
    titles = {"P1": "판 1 (부품 → 앞, TFT 쪽)", "P2": "판 2 (부품 → 뒤, 판3 쪽)", "P3": "판 3 = 뒷면 (부품 → 앞, 판2 쪽)"}
    for k in ("P1", "P2", "P3"):
        sv.poly(panel_outline(px(k), oy0, S, reliefs[k], rec=RECS[k], top=PANEL_TOP[k]), "#f4f4f2", "#9e9e9e", 2, 'filter="url(#sh)"')
        sv.text(px(k) + BW * S / 2, oy0 + PH * S + 30, titles[k], 15, "#263238", 700, "middle")
    # 판3 창 (구멍 = 흰 바탕 + 회색 테)
    for w in WINDOWS + SHT_SLOT:
        if w[0] == "c":
            x, y = P("P3", w[1], w[2])
            sv.circle(x, y, w[3] / 2 * S, "#ffffff", "#9e9e9e", 1.2, 'stroke-dasharray="5 3"')
        else:
            sv.rect(*R("P3", w[1], w[2], w[3], w[4]), "#ffffff", "#9e9e9e", 1.2, 0, 'stroke-dasharray="5 3"')
    # 안테나 위 비움
    sv.rect(*R("P1", *KEEP[0][1:5]), "url(#hatch)", "#90a4ae", 1, 3)
    kx, ky, kw, kh = R("P1", *KEEP[0][1:5])
    sv.text(kx + kw / 2, ky + kh / 2 + 4, "안테나 위 비움 (선 금지)", 10, "#546e7a", 700, "middle", lab_halo)

    # ---- 판1: NodeMCU-32S
    bx, by, bw, bh = R("P1", MCU_X0 + MCU_L - MCU_PCB_L, MCU_X0 + MCU_L, MCU_Y0, MCU_Y0 + MCU_W)
    sv.rect(bx, by, bw, bh, "#1c1c1e", "#000", 1.5, 6, 'filter="url(#sh)"')
    mx0 = IW - CLR_SIDE - 0.25 - 25.5
    sv.rect(*R("P1", mx0, IW - CLR_SIDE - 0.25, MCU_Y0 + MCU_W / 2 - MCU_MOD_W / 2, MCU_Y0 + MCU_W / 2 + MCU_MOD_W / 2), "#263238", "#111", 1, 2)
    cx_, cy_, cw_, ch_ = R("P1", mx0 + 1.0, IW - CLR_SIDE - 0.25 - MCU_ANT - 0.5, MCU_Y0 + MCU_W / 2 - 7.5, MCU_Y0 + MCU_W / 2 + 7.5)
    sv.rect(cx_, cy_, cw_, ch_, "url(#can)", "#777", 1, 3)
    sv.text(cx_ + cw_ / 2, cy_ + ch_ / 2 - 4, "ESP-32S", 13, "#37474f", 700, "middle")
    sv.text(cx_ + cw_ / 2, cy_ + ch_ / 2 + 12, "모듈", 10, "#37474f", 400, "middle")
    ax_, ay_, aw_, ah_ = R("P1", IW - CLR_SIDE - 0.25 - MCU_ANT, IW - CLR_SIDE - 0.25, MCU_Y0 + MCU_W / 2 - MCU_MOD_W / 2 + 1, MCU_Y0 + MCU_W / 2 + MCU_MOD_W / 2 - 1)
    zz = [(ax_ + 8 + (i % 2) * (aw_ - 16), ay_ + 6 + i * (ah_ - 12) / 7) for i in range(8)]
    sv.e('<polyline points="' + " ".join(f"{a:.1f},{b:.1f}" for a, b in zz) + '" fill="none" stroke="#d4af37" stroke-width="2"/>')
    ux_, uy_, uw_, uh_ = R("P1", MCU_X0, MCU_X0 + USB_D, USB_Y - USB_W / 2, USB_Y + USB_W / 2)
    sv.rect(ux_, uy_, uw_, uh_, "#c0c4c8", "#666", 1.2, 8)
    sv.rect(ux_ + 6, uy_ + uh_ / 2 - 8, uw_ - 10, 16, "#3a3a3a", rx=6)
    sv.text(ux_ + 4, uy_ - 6, "USB-C → 왼쪽 옆벽 (5V 2A)", 10, "#0277bd", 700, "start", lab_halo)
    for bxk, lab in ((10.5, "EN"), (10.5, "BOOT")):
        yb = MCU_Y0 + 4.0 if lab == "EN" else MCU_Y0 + MCU_W - 7.0
        r_ = R("P1", bxk, bxk + 3.0, yb, yb + 3.0)
        sv.rect(*r_, "#e0e0e0", "#555", 1, 2)
        sv.text(r_[0] + r_[2] + 4, r_[1] + r_[3] / 2 + 4, lab, 9, "#bdbdbd", 700)
    sv.text(bx + 150, by + bh / 2 + 5, "NodeMCU-32S", 15, "#eceff1", 700, "middle")
    used = {"J1": {"5V", "GND", "34", "35", "32", "33", "25", "26", "27"}, "J3": {"21", "22", "23", "19", "18", "16", "4", TFT_GND_PIN}}
    tail_pins = {(row, mp) for _pn, _n, row, mp in TFT_NETS if row != "LANE"}
    for row, names in (("J1", MCU_J1), ("J3", MCU_J3)):
        for i_, nm in enumerate(names):
            key_ = nm if names.count(nm) == 1 else f"{nm}@{i_ + 1}"   # 같은 이름 (J3 GND 1·7번)은 핀 번호로
            x, y = P("P1", *mcu_pin(row, key_))
            on = key_ in used[row] or nm in used[row]
            sv.circle(x, y, 7, "#d4af37" if on else "#8d7a3c", "#6b5a1e", 1)
            sv.circle(x, y, 3, "#2b2b2b", "none", 0)
            if (row, key_) in tail_pins or (row, nm) in tail_pins:   # TFT 꼬리 끝 이름표에 같이 적음
                continue
            if row == "J1":   # 위 줄: 보드 안 (핀 아래)
                sv.text(x, y + 26, nm, 9 if on else 8, "#ffffff" if on else "#8a8a8a", 700 if on else 400, "middle")
            else:             # 아래 줄: 보드 밖 (판 위)
                sv.text(x, y + 28, nm, 9 if on else 8, "#263238" if on else "#9e9e9e", 700 if on else 400, "middle")
    warn(bx + 4, by + bh + 46, "핀 순서·1번 핀 방향 (38핀 판 가정, 보드 인쇄로 확인)", size=10)

    # ---- 판1: 브레드보드 (레인), HW-764, 470µF, 분압 (예정), 꽂힌 하우징 (2026-12-27 실물 자리)
    for blk, rows, _y0 in LANE_BLOCKS:
        r_ = R("P1", LANE_STRIP_X, LANE_ENT_X, *LANE_YR[blk])
        sv.rect(*r_, "#fbc02d", "#a67c00", 1.5, 3, 'filter="url(#sh)"')
        sv.text(r_[0] + r_[2] / 2 - 4, r_[1] + r_[3] / 2 - 6, "브레드보드", 11, "#4e342e", 700, "middle")
        sv.text(r_[0] + r_[2] / 2 - 4, r_[1] + r_[3] / 2 + 8, "5 × 5 구멍", 9, "#4e342e", 400, "middle")
        sv.text(r_[0] + r_[2] / 2 - 4, r_[1] + r_[3] / 2 + 20, "(구멍 오른쪽)", 9, "#4e342e", 400, "middle")
        for yc in LANE_COLS[blk]:
            X, Y = P("P1", LANE_ENT_X - 0.6, yc)
            sv.rect(X - 4, Y - 4, 8, 8, "#5d4037", "#a67c00", 1)                                                         # 구멍 줄
    # 꽂힌 듀폰·점퍼 하우징 (칸마다 3단 겹침, 위에서 맨 위 하우징만 보임)
    for blk, c, x0, x1, y0, y1 in LANE_PLUGS:
        hr = R("P1", x0, x1, y0 + 0.15, y1 - 0.15)
        sv.rect(*hr, "#263238", "#000", 1, 2, 'filter="url(#sh)"')
        sv.rect(hr[0] + hr[2] - 6, hr[1] + 3, 4, hr[3] - 6, "#b0bec5", rx=1)   # 하우징 끝 (선 나옴)
        X, Y = P("P1", (x0 + x1) / 2, (y0 + y1) / 2)
        vals = list(LANE_SLOTS[(blk, c)].values())
        pre = {v.split()[0] for v in vals}
        lab_ = f"{vals[0].split()[0]} " + "·".join(v.split()[1] for v in vals) if len(pre) == 1 else " · ".join(vals)
        sv.text(X, Y + 4, lab_, 8, "#eceff1", 700, "middle")
        if any(v.startswith("TFT") for v in LANE_SLOTS[(blk, c)].values()):   # TFT 듀폰 2가닥: 하우징 끝에서 앞벽 TFT로 (위 = 앞, Z)
            for row, v in LANE_SLOTS[(blk, c)].items():
                Xe, Ye = P("P1", *slot_end(blk, c, row))
                sv.circle(Xe + 5, Ye, 4.5, WC["GND" if row == "GND" else "5V"], "#fff", 1.5)
                sv.circle(Xe + 5, Ye, 1.5, "#fff", "none", 0)
    ar = R("P1", *AMS_ST)
    sv.rect(*ar, "#1a3a6b", "#0d2547", 1.5, 3, 'filter="url(#sh)"')
    sv.text(ar[0] + ar[2] / 2, ar[1] + ar[3] / 2 - 4, "HW-764 (AMS1117) 세움", 9, "#cfd8dc", 700, "middle")
    sv.text(ar[0] + ar[2] / 2, ar[1] + ar[3] / 2 + 10, "VIN·OUT·GND 꽂음", 8, "#cfd8dc", 400, "middle")
    for x0, x1, y0, y1, nm in CAPS_P1:
        r_ = R("P1", x0, x1, y0, y1)
        sv.rect(*r_, "url(#capg)", "#0b2e6b", 1, 10, 'filter="url(#sh)"')
        sv.rect(r_[0] + 14, r_[1] + 4, r_[2] - 28, 8, "#bbdefb", rx=3)   # 흰 띠 = − (GND)
        sv.text(r_[0] + r_[2] / 2, r_[1] + r_[3] / 2 + 8, f"{CAP_UF}µF", 11, "#fff", 700, "middle", 'stroke="#0b2e6b" stroke-width="3" paint-order="stroke"')
    dr = R("P1", *DIV_R)
    sv.rect(*dr, "none", "#1b5e20", 1.4, 3, 'stroke-dasharray="4 3"')
    sv.text(dr[0] + dr[2] + 18, dr[1] + 6, "분압 저항 (예정)", 9, "#1b5e20", 700, "start", lab_halo)
    wx, wy = P("P1", 45.0, IH - 2.0)
    for j, t in enumerate(("브레드보드·HW-764·470µF 자리 = 사진 2) ±2", "브레드보드가 이어진 방향, 돌기 자른 뒤 두께")):
        warn(wx, wy + j * 16, t, size=10)

    # ---- 판2: SCD41 (받침 위), ZE07
    rr = R("P2", *RISER_R)
    sr = R("P2", SCD_X0, SCD_X0 + SCD_FW, SCD_Y0, SCD_Y0 + SCD_FH)
    sv.rect(*sr, "#1b5e20", "#0b3d0f", 1.5, 4, 'filter="url(#sh)"')
    sv.rect(*rr, "none", "#ffffff", 1.2, 0, 'stroke-dasharray="5 3" opacity="0.8"')
    sq = R("P2", SCD_C[0] - 5.05, SCD_C[0] + 5.05, SCD_C[1] - 5.05, SCD_C[1] + 5.05)
    sv.rect(*sq, "url(#can)", "#666", 1, 2)
    sv.text(sq[0] + sq[2] / 2, sq[1] + sq[3] / 2 + 4, "SCD41", 11, "#263238", 700, "middle")
    sv.text(sr[0] + sr[2] / 2, sr[1] + 64, "CO2 0x62", 9, "#c8e6c9", 700, "middle")
    sv.text(rr[0] + rr[2] / 2, sq[1] - 4, f"받침 {TP:g}T×{RISER_N} (아래)", 8, "#c8e6c9", 400, "middle")
    for nm, x, y in SCD_HDR_PINS:
        X, Y = P("P2", x, y)
        sv.circle(X, Y, 6, "#d4af37", "#6b5a1e", 1)
        sv.text(X, Y + 20, nm, 8, "#ffffff", 700, "middle")
    sv.text(sr[0] - 8, sr[1] + 28, "SCD41 핀 = 모듈 인쇄 글자 (사진으로 확인)", 10, "#1b5e20", 700, "end", 'stroke="#fff" stroke-width="3" paint-order="stroke"')
    zr = R("P2", ZE_X0, ZE_X0 + ZE_L, ZE_Y0, ZE_Y0 + ZE_W)
    sv.rect(*zr, "#1565c0", "#0d47a1", 1.5, 4, 'filter="url(#sh)"')
    zx, zy = P("P2", *ZE_C)
    sv.circle(zx, zy, ZE_CAN_D / 2 * S, "url(#zecan)", "#78909c", 1.5)
    sv.circle(zx, zy, ZE_GAS_WIN / 2 * S - 12, "#cfd8dc", "#90a4ae", 1)
    sv.text(zx, zy - 4, "ZE07-CO", 13, "#37474f", 700, "middle")
    sv.text(zx, zy + 13, "5V · UART 9600", 9, "#37474f", 400, "middle")
    for n, x, y in ZE_PINS:
        X, Y = P("P2", x, y)
        sv.circle(X, Y, 4.5 if n in ZE_USE else 3, "#d4af37" if n in ZE_USE else "#8d7a3c", "#6b5a1e", 0.8)
        left = x > ZE_C[0]   # 펼친 판2는 거울 → 6~15 줄이 그림 왼쪽
        tape = n in ZE_TAPE
        if n in ZE_GONE:   # 제거한 핀 = 빨간 ×
            for d in (-1, 1):
                sv.line(X - 5, Y - 5 * d, X + 5, Y + 5 * d, "#ff1744", 2.4)
        if tape:   # 끝에 절연 테이프를 감는 핀 = 노란 테
            sv.circle(X, Y, 5.5, "none", "#ffd54f", 2.2)
        sv.text(X + (9 if left else -9), Y + 3, f"{n} {ZE_USE[n]}" if n in ZE_USE else str(n), 8, "#ff8a80" if n in ZE_GONE else "#ffd54f" if tape else "#fff", 700,
                "start" if left else "end", 'stroke="#0d47a1" stroke-width="3" paint-order="stroke"')
    # ---- 판3: SEN68 (면 B 보임), SHT45 (눕힘), SEN6x 보드 (SEN68 옆면에 세움 → 옆모습)
    er = R("P3", SEN_X0, SEN_X0 + SEN_W, SEN_Y0, SEN_Y0 + SEN_L)
    sv.rect(*er, "url(#sen)", "#1f2427", 1.5, 6, 'filter="url(#sh)"')
    tcx = er[0] + er[2] * 0.66   # 커넥터(왼쪽) 피함
    sv.text(tcx, er[1] + er[3] / 2 - 8, "SEN68", 18, "#eceff1", 700, "middle")
    sv.text(tcx, er[1] + er[3] / 2 + 12, "PM·VOC·NOx·HCHO", 10, "#cfd8dc", 400, "middle")
    sv.text(tcx, er[1] + er[3] / 2 + 28, "0x6B · 면 B", 10, "#cfd8dc", 400, "middle")
    sv.rect(*R("P3", *SEN_CONN_R), "#fafafa", "#9e9e9e", 1, 2)
    br = R("P3", SHT_X0, SHT_X0 + SHT_W, SHT_Y0, SHT_Y1)
    sv.rect(*br, "#4a148c", "#311b92", 1.5, 4, 'filter="url(#sh)"')
    for x, y in SHT_HOLES:
        X, Y = P("P3", x, y)
        sv.circle(X, Y, SHT_HOLE_D / 2 * S, "#f4f4f2", "#9e9e9e", 1)
    X, Y = P("P3", *SHT_C)
    sv.rect(X - 7.5, Y - 7.5, 15, 15, "#eceff1", "#9e9e9e", 1, 1)
    sv.text(X, Y - 34, "SHT45", 12, "#fff", 700, "middle")
    sv.text(X, Y - 20, "0x44", 9, "#e1bee7", 700, "middle")
    for n, x, y in SHT_PINS:
        X, Y = P("P3", x, y)
        sv.circle(X, Y, 6, "#8d7a3c", "#6b5a1e", 1)
        sv.text(X + 10, Y + 4, n, 8, "#e1bee7", 700, "start", 'stroke="#4a148c" stroke-width="3" paint-order="stroke"')
    for lab, body, plug, _z in QT_PLUGS:
        sv.rect(*R("P3", *body), "#f5f5f5", "#616161", 1.2, 1)
        sv.rect(*R("P3", *plug), "#fafafa", "#9e9e9e", 1, 1, 'opacity="0.9"')   # 꽂은 플러그 + 입구 앞 여유 3)
        if lab != "QT①":
            r_ = R("P3", *body)
            sv.text(r_[0] + r_[2] / 2, r_[1] + r_[3] / 2 + 4, lab[:3], 9, "#263238", 700, "middle")
    sv.rect(*R("P3", *QT_EMPTY_BODY), "#f5f5f5", "#616161", 1.2, 1)   # SEN6x 보드 아래 QT (빔)
    # SEN68 남는 선 예비 자리 + ZE07 캔 둘레 (QT①·② 남는 길이)
    r_ = R("P3", *GH_SLACK[:4])
    sv.rect(*r_, "#e8f5e9", "#1b5e20", 1.6, 6, 'stroke-dasharray="6 4" opacity="0.85"')
    for i_, t_ in enumerate(("남는 선", "예비", "자리")):
        sv.text(r_[0] + r_[2] / 2, r_[1] + r_[3] * 0.62 + i_ * 13, t_, 10, "#1b5e20", 700, "middle")
    sv.circle(zx, zy, (ZE_CAN_D / 2 + COIL_N[0] * WIRE_D / 2) * S, "none", "#e65100", COIL_N[0] * WIRE_D * S, 'stroke-opacity="0.25"')
    sv.text(zx, zy - (ZE_CAN_D / 2 + COIL_N[0] * WIRE_D) * S - 5, "QT①·② 남는 길이 (PCB 쪽에 모음)", 9, "#e65100", 700, "middle", 'stroke="#fff" stroke-width="3" paint-order="stroke"')
    # SEN6x 보드 (세움): PCB 두께 1.6 + GH (판2 쪽을 봄)
    sv.rect(*R("P3", BRK_PCB_X, BRK_X1, BRK_Y0, BRK_Y1), "#283593", "#1a237e", 1.2, 1, 'filter="url(#sh)"')
    sv.rect(*R("P3", *GH_BOX), "#fafafa", "#9e9e9e", 1.2, 1)
    # GH 케이블 (SEN68 동봉, 회색 띠): 커넥터 → 보드 윗변 위 → GH
    q = [P("P3", x, y) for x, y in (((SEN_CONN_R[0] + SEN_CONN_R[1]) / 2, SEN_CABLE_Y), (SEN_CABLE_X, SEN_CABLE_Y), BRK_GH_XY)]
    sv.e('<polyline points="' + " ".join(f"{a:.1f},{b:.1f}" for a, b in q) + '" fill="none" stroke="#78909c" stroke-width="12" stroke-linejoin="round" stroke-linecap="round"/>')
    sv.e('<polyline points="' + " ".join(f"{a:.1f},{b:.1f}" for a, b in q) + '" fill="none" stroke="#eceff1" stroke-width="8" stroke-linejoin="round" stroke-dasharray="2 2"/>')
    sv.rect(*R("P3", *GH_BOX), "none", "#2e7d32", 2.2, 0, 'stroke-dasharray="5 3"')   # GH 플러그 + 선 자리 (판2 쪽 GH_ROOM)
    gx, gy = P("P3", SEN_X0, BRK_GH_XY[1])
    sv.text(gx + 5, gy - 14, "GH 6핀 (판2 쪽에서 꽂음)", 9, "#fff", 700, "start", 'stroke="#1f2427" stroke-width="3" paint-order="stroke"')
    sx_, sy_ = P("P3", SEN_X0, BRK_Y1)
    sv.text(sx_ + 5, sy_ + 14, "← SEN6x 보드: 옆면에 세움", 9, "#9fa8da", 700, "start", 'stroke="#1f2427" stroke-width="3" paint-order="stroke"')
    ex_, ey_ = P("P3", SEN_CABLE_X, SEN_CABLE_Y)
    sv.text(ex_ + 6, ey_ + 60, "선은 보드 아래 옆으로 나와 GH로", 9, "#a5d6a7", 700, "start", 'stroke="#1f2427" stroke-width="3" paint-order="stroke"')

    # ---- STEMMA QT 케이블 (검은 띠 + 4색 줄 = 기능 색. 실물 케이블 색은 케이블마다 다름, 2026-12-26 사진)
    def offset(pts, d):
        out = []
        for i, (x, y) in enumerate(pts):
            nx = ny = 0.0
            for a, b in ((pts[i - 1], pts[i]) if i > 0 else (None, None), (pts[i], pts[i + 1]) if i + 1 < len(pts) else (None, None)):
                if a is None:
                    continue
                L = math.hypot(b[0] - a[0], b[1] - a[1]) or 1.0
                nx, ny = nx - (b[1] - a[1]) / L, ny + (b[0] - a[0]) / L
            n = math.hypot(nx, ny)
            f = d / 2 if n > 1.9 else d   # 곧은 이음점 (두 법선 같음) / 끝점·직각 모서리 (n1 + n2)
            out.append((x + nx * f, y + ny * f))
        return out
    for nm, route in QT_CABLES[::-1]:   # QT①이 QT② 플러그 위로 지나감 → 마지막에 그림
        pts = []
        for k, q in route:
            for x, y in q:
                p_ = P(k, x, y)
                if not pts or math.hypot(pts[-1][0] - p_[0], pts[-1][1] - p_[1]) > 0.01:
                    pts.append(p_)
        d = " ".join(f"{a:.1f},{b:.1f}" for a, b in pts)
        sv.e(f'<polyline points="{d}" fill="none" stroke="#000" stroke-opacity=".25" stroke-width="13" stroke-linejoin="round" transform="translate(1,1.5)"/>')
        sv.e(f'<polyline points="{d}" fill="none" stroke="#212121" stroke-width="12" stroke-linejoin="round"/>')
        for j, c in enumerate((WC["GND"], "#e53935", WC["SDA"], WC["SCL"])):
            o = offset(pts, (j - 1.5) * 2.5)
            sv.e('<polyline points="' + " ".join(f"{a:.1f},{b:.1f}" for a, b in o) + f'" fill="none" stroke="{c if c != WC["GND"] else "#90a4ae"}" stroke-width="1.6" stroke-linejoin="round"/>')
    # ---- 띠 뒤 납땜 선 (가는 선, 단마다 따로라 겹쳐 보여도 안 이어짐)
    for net, segs in BACK_WIRES:
        for k, q in segs:
            d = " ".join(f"{a:.1f},{b:.1f}" for a, b in (P(k, x, y) for x, y in q))
            sv.e(f'<polyline points="{d}" fill="none" stroke="#ffffff" stroke-width="3.6" stroke-linejoin="round"/>')
            sv.e(f'<polyline points="{d}" fill="none" stroke="{WC[net]}" stroke-width="2" stroke-linejoin="round"/>')
    # ---- 선 (테 → 그림자 → 색)
    dots = []
    for net, segs in WIRES:
        pts = []
        for k, q in segs:
            for x, y in q:
                p_ = P(k, x, y)
                if not pts or abs(pts[-1][0] - p_[0]) > 0.01 or abs(pts[-1][1] - p_[1]) > 0.01:
                    pts.append(p_)
        d = " ".join(f"{a:.1f},{b:.1f}" for a, b in pts)
        sv.e(f'<polyline points="{d}" fill="none" stroke="#000" stroke-opacity=".25" stroke-width="5" stroke-linejoin="round" stroke-linecap="round" transform="translate(1,1.5)"/>')
        sv.e(f'<polyline points="{d}" fill="none" stroke="#ffffff" stroke-width="6" stroke-linejoin="round" stroke-linecap="round"/>')
        sv.e(f'<polyline points="{d}" fill="none" stroke="{WC[net]}" stroke-width="3.4" stroke-linejoin="round" stroke-linecap="round"/>')
        dots += [(pts[0], net), (pts[-1], net)]
    for (x, y), net in dots:
        sv.circle(x, y, 3.6, WC[net], "#111", 1)
    # 경첩을 건너는 곳 표시
    L1, _n1, std1 = qt_len(QT1_ROUTE, QT_RISE["QT①"])
    L2, _n2, std2 = qt_len(QT2_ROUTE, QT_RISE["QT②"])
    L3, _n3, _s3 = qt_len(QT3_ROUTE, QT_RISE["QT③"])
    sv.text((px("P2") + BW * S + px("P3")) / 2, oy0 + to_v(QT1_CROSS_Y) * S + 22, f"QT① → 레인 ({QT_FIXED} mm 암-점퍼, 핀 꽂음)", 10, "#455a64", 700, "middle", lab_halo)
    sv.text((px("P2") + BW * S + px("P3")) / 2, oy0 + to_v(QT3_CROSS_Y) * S + 22, "QT③ → SCD41 (끝 잘라 납땜)", 10, "#455a64", 700, "middle", lab_halo)
    sv.text((px("P2") + BW * S + px("P3")) / 2, oy0 + to_v(TAPE2_Y[1]) * S - 10, f"QT② → 레인 ({QT_FIXED} mm 암-점퍼, 핀 꽂음" + (")" if std2 else " · 모자람 ▲)"), 10, "#455a64", 700, "middle", lab_halo)
    sv.text((px("P1") + BW * S + px("P2")) / 2, oy0 + to_v(HOLE_Y[1]) * S - 12, "컷아웃: QT①·② + ZE07 3가닥", 10, "#455a64", 700, "middle", lab_halo)

    # ---- TFT (앞벽, 판 아님): 핀헤더 + 이름표
    tx0, ty0, tw, th = 40.0, oy0 + 40, tft_w - 70, 470
    sv.rect(tx0, ty0, tw, th, "#c62828", "#7f0000", 1.5, 8, 'filter="url(#sh)"')
    sv.rect(tx0 + 30, ty0 + 30, tw - 60, th - 120, "#111", "#333", 1, 2)
    sv.text(tx0 + tw / 2, ty0 + th / 2 - 50, "2.4\" SPI TFT", 15, "#cfd8dc", 700, "middle")
    sv.text(tx0 + tw / 2, ty0 + th / 2 - 30, "+ XPT2046 터치", 11, "#90a4ae", 400, "middle")
    sv.text(tx0 + tw / 2, ty0 + th / 2 - 12, "앞벽 (판 아님)", 11, "#90a4ae", 400, "middle")
    sv.text(tx0 + tw / 2, ty0 + th / 2 + 6, "180° 장착, 핀 구멍 위 (핀헤더 뽑음)", 11, "#90a4ae", 400, "middle")
    sv.text(tx0, ty0 - 20, "TFT 구멍 → 보드 핀 (연선, 양 끝 납땜)", 12, "#263238", 700)
    # 핀 목록은 TFT 아래에 표로
    ly0 = ty0 + th + 30
    for i, (pn, net, row, mp) in enumerate(TFT_NETS):
        yy = ly0 + i * 21
        sv.circle(tx0 + 8, yy - 4, 6, "#d4af37", "#6b5a1e", 1)
        sv.line(tx0 + 16, yy - 4, tx0 + 60, yy - 4, tcol(net), 4, 'stroke-linecap="round"')
        sv.text(tx0 + 66, yy, f"T{i + 1:02d} {pn}" if tft_colors else pn, 11, "#263238", 700)
        sv.text(tx0 + (172 if tft_colors else 150), yy, f"→ {'IO' + mp if mp.isdigit() else ('레인 ' + mp + ' (듀폰)' if row == 'LANE' else (row + ' ' + mp.split('@')[0] + (' ' + mp.split('@')[1] + '번' if '@' in mp else '') + ' 납땜'))}", 11, (TFT_TXT.get(tcol(net), WC[net] if net != "GND" else "#555") if tft_colors else (WC[net] if net not in ("SCL", "TIRQ") else "#555")), 700)
    warn(tx0, ly0 + len(TFT_NETS) * 21 + 6, "TFT 핀 순서·이름 (모듈 인쇄)", size=10)
    # 보드 쪽 TFT 꼬리 (판1 핀에서 짧게 + 이름표)
    tails = {}
    for i, (pn, net, row, mp) in enumerate(TFT_NETS):
        if row == "LANE":
            continue
        tails.setdefault((row, mp), (net, []))[1].append(f"T{i + 1:02d}")
    for (row, mp), (net, tn) in tails.items():
        x, y = P("P1", *mcu_pin(row, mp))
        dy = 30 if row == "J1" else -30
        sv.line(x, y, x, y + dy, "#fff", 6, 'stroke-linecap="round"')
        sv.line(x, y, x, y + dy, tcol(net), 3.4, 'stroke-linecap="round"')
        # 이름표: 핀 이름 + (실물 색 그림) T 번호 한 줄에 하나 / (기존 그림) 신호 이름. J1은 아래로, J3은 위로 쌓음
        tag = {"5V": "TFT VCC", TFT_GND_PIN: "TFT GND", "27": "CS", "25": "RST", "26": "DC", "32": "LED", "33": "T_CS", "23": "MOSI", "19": "MISO", "18": "SCK", "4": "T_IRQ"}[mp]
        labs = [mp.split("@")[0]] + (tn if tft_colors else [tag])
        ty_ = y + dy + (12 if row == "J1" else -6)
        for j, t in enumerate(labs if row == "J1" else labs[::-1]):
            is_pin = t == labs[0]
            sv.text(x, ty_ + (j if row == "J1" or not tft_colors else j - len(labs) + 1) * 10, t, 9 if is_pin else 8, ({"GND": "#cfd8dc"} if tft_colors else {"SCL": "#9ccc65", "TIRQ": "#9ccc65", "GND": "#cfd8dc"}).get(net, tcol(net)), 700, "middle",
                    'stroke="#1c1c1e" stroke-width="3" paint-order="stroke"')
    if TFT_SOLDER:   # TFT 선 다발: 격벽 왼쪽 통로 + 판1 고정 자리 (천 테이프)
        tx_ = (TFT_TIE_P1[0] + TFT_TIE_P1[1]) / 2
        bx_, by_, bw_, bh_ = R("P1", tx_ - 2.2, tx_ + 2.2, TFT_TIE_P1[2] - 1, P12_NOTCH[2])
        sv.rect(bx_, by_, bw_, bh_, "#80cbc455", "#00796b", 1.4, 4, 'stroke-dasharray="5 3"')
        cx_, cy_, cw_, ch_ = R("P1", *TFT_TIE_P1)
        sv.rect(cx_, cy_, cw_, ch_, "#212121cc", "#000", 1, 2)
        for j_, t_ in enumerate(("TFT 선 고정", "(천 테이프)")):
            sv.text(cx_ + cw_ / 2, cy_ + ch_ / 2 - 2 + 13 * j_, t_, 10, "#fff", 700, "middle")
        for j_, t_ in enumerate(("TFT", "선 다발", "14가닥")):
            sv.text(bx_ + bw_ / 2, by_ + bh_ / 2 - 24 + 13 * j_, t_, 10, "#004d40", 700, "middle", lab_halo)
    # 양면 폼 테이프 1T 자리 (2026-12-12 사용자): 부품 아래 (판 쪽), 노랑 점선
    tape_pnl = {"SEN68": "P3", "SHT45": "P3", "SCD41 받침 ↔ 판2": "P2"}
    for nm_, x0_, x1_, y0_, y1_, _za, _zb in foam_tapes():
        k_ = "P1" if _zb == Z_P1 else tape_pnl.get(nm_)
        if k_ is None or x1_ - x0_ <= 1.2 or y1_ - y0_ <= 1.2:   # 창 사이 좁은 띠 (안쪽 0.6씩 줄이면 없어짐)
            continue
        rx_, ry_, rw_, rh_ = R(k_, x0_ + 0.6, x1_ - 0.6, y0_ + 0.6, y1_ - 0.6)
        sv.rect(rx_, ry_, rw_, rh_, FOAM_COL + "55", FOAM_EDGE, 1.6, 0, 'stroke-dasharray="7 4"')
    # 범례
    lx, ly = ox0, oy0 + PH * S + 70
    sv.text(lx, ly, "선 색", 14, weight=700)
    legend = [("5V", "5V (보드 5V 핀 → 레인, ZE07·AMS1117 입력 · TFT VCC는 보드 5V 핀 직접)"), ("3V3S", "센서 3.3V (AMS1117 OUT → SEN68·SCD41·SHT45)"),
              ("GND", "GND"), ("SDA", "I2C SDA · IO21"), ("SCL", "I2C SCL · IO22"), ("TXD", "ZE07 TXD → IO16 (UART1 RX)"),
              ("ADC", "분압 탭 → IO34 · IO35 (예정, 아직 없어 안 그림)"), ("GH", "SEN68 GH 케이블 (동봉)"), ("QT", "STEMMA QT 케이블 (줄 색 = 기능, 실물 선 색과 다름 → 색 말고 커넥터 자리·글자로 확인)")]
    if tft_colors:
        legend.append(("TFTW", "TFT 신호선 = 실물 선 색 (노랑·초록·파랑 세 색, docs/tft-wire-colors.svg), 같은 색은 T 번호로"))
    for i, (k, t) in enumerate(legend):
        xx, yy = lx + (i % 3) * 470, ly + 24 + (i // 3) * 24
        if k == "QT":
            sv.line(xx, yy - 4, xx + 40, yy - 4, "#212121", 12)
            for j, c in enumerate(("#90a4ae", "#e53935", WC["SDA"], WC["SCL"])):
                sv.line(xx, yy - 7.75 + j * 2.5, xx + 40, yy - 7.75 + j * 2.5, c, 1.6)
        elif k == "TFTW":
            for j, c in enumerate((TFT_Y, TFT_G, TFT_B)):
                sv.line(xx + j * 14, yy - 4, xx + j * 14 + 11, yy - 4, c, 4, 'stroke-linecap="round"')
        elif k == "GH":
            sv.line(xx, yy - 4, xx + 40, yy - 4, "#78909c", 10, 'stroke-linecap="round"')
            sv.line(xx, yy - 4, xx + 40, yy - 4, "#eceff1", 6, 'stroke-dasharray="2 2"')
        else:
            sv.line(xx, yy - 4, xx + 40, yy - 4, WC[k], 4, 'stroke-linecap="round"')
        sv.text(xx + 50, yy, t, 12, "#333")
    ny = ly + 24 * 4 + 10
    notes = [
        "판1 전원: USB-C(왼쪽 옆벽) → 보드 5V·GND 핀 납땜 → 점퍼 수 핀 → 레인 칸 1 (25핀 브레드보드 5 × 5, 단 아래부터 GND·3.3V·5V·SCL·SDA로 그림. 2026-12-27 실물, ~~납땜 레인~~). HW-764는 세워 맨 위 칸 5에 꽂음 (VIN → 5V, OUT → 3.3V 센서 전용, 보드 3V3와 안 이음)",
        f"{CAP_UF}µF 하나를 HW-764의 3V3·GND에 직접 납땜 (가는 선, 흰 띠 = GND), 모듈 바로 옆에 누움. 분압 저항은 아직 없음 (초록 점선 = 달 예정 자리, 모듈 앞쪽). 꽂는 선 끝 = 듀폰·점퍼 하우징 (검은 막대, 칸마다 5단 겹침)",
        "판1 I2C·TXD: IO21·IO22(아래 줄) 점퍼 → 안테나 위 빗금 칸 왼쪽 길(X 34.9·36.2)로 보드 위를 건너 → 빗금 칸 위 (Y 47~48)로 오른쪽 → 레인 칸 1 SCL·SDA 단 (GND·5V와 같은 칸). ZE07 TXD → IO16 납땜 (레인 안 거침, X 37.6 길)",
        f"STEMMA QT ② 암-점퍼 {QT_FIXED} mm (경로 약 {L2:.0f}, 판1 팬 → 칸 약 5 더함" + (")" if std2 else " → 모자람 ▲)") + f": SHT45 위 QT② → 판3 가장자리 → 테이프 힌지 2 (Y {QT2_CROSS_Y:g}) → 판2 SEN68 그림자 위 끝 ~ ZE07 사이 (Y {QT2_SLIT_Y:g}) → 테이프 힌지 1 컷아웃 → 판1 레인 칸 3에 점퍼 핀 4개 꽂음 (3.3V·GND·SCL·SDA)",
        f"STEMMA QT ① 암-점퍼 {QT_FIXED} mm (경로 약 {L1:.0f}, 2026-12-26 사진대로, ~~→ SCD41~~): SEN6x 보드 위 QT① → SHT45 위로 떠서 → 테이프 힌지 2 (Y {QT1_CROSS_Y:g}) → 판2 ZE07 PCB 아래 끝 (Y {QT1_SLIT_Y:g}) → 테이프 힌지 1 컷아웃 → 판1 레인 칸 4 (실물 칸 번호 확인 필요, 같은 단이면 어느 칸이나 전기적으로 같음)",
        f"STEMMA QT ③ (경로 약 {L3:.0f}, 케이블 종류 확인 필요): SHT45 아래 → 테이프 힌지 2 (Y {QT3_CROSS_Y:g}) → 판2 SCD41 4핀에 납땜 (받침 {TP:g}T × {RISER_N} 위, 흰 점선). 모듈 인쇄 글자 GND·VDD·SCL·SDA (□ 패드 = GND, 2026-12-26 사진으로 확인). SCD41을 SHT45에서 잇는 까닭 = 레인으로 가는 선을 줄이려고 (사용자). SEN6x 보드 아래 QT는 빔 (~~SHT45 ↔ SEN6x 보드 50 mm~~)",
        "⚠ QT 케이블은 제품마다 선 색이 다름 (사진: SCD41 쪽 노랑 = SDA·파랑 = SCL, 레인 쪽 초록 = SDA·노랑 = SCL) → 색 말고 커넥터 자리·모듈 글자로 확인. 커넥터 자리 = GND·V+·SDA·SCL 순서",
        f"남는 선: SEN68 선은 몸체에 감아 정리 (한 겹 + 천 테이프 {WIRE_D + CLOTH_T:.1f} ↔ 면 B–판2 도면 {GAP2 - TAPE_T - SEN_H:.1f} · 실물 1~2, 접을 때 확인). 초록 점선 = 안 접힐 때 쓸 예비 자리. QT①·②는 ZE07 캔 둘레에 PCB 쪽으로 모아 1바퀴 ({COIL_N[0]} × {COIL_N[1]}가닥, 캔 밖 {COIL_N[0] * WIRE_D:.1f} 이내), 캔 밖 3.9를 넘으면 SEN68 위 끝에 걸림",
        "이미 만든 측정기는 자리와 배선 모두 그대로 둠 (2026-12-26 사진과 같은 연결). 흰 네모 = QT 플러그 + 입구 앞 여유 5 3)",
        f"판3 순서 (새로 붙일 때): ① SHT45 + QT②·③ → ② 판 밖에서 SEN68 옆면에 SEN6x 보드 + GH (초록 점선, 판2까지 {GAP2 - BRK_TOP:.1f})·QT① → ③ SEN68을 곧게 내려 붙임 → ④ 남는 선 정리 → ⑤ 접기. 자리·단면 = panel3-sen6x-upright.svg",
        f"{ZE_CUT_TXT}. 빨간 × = 제거한 핀, 노란 테 = 테이프 감는 핀. 핀 쪽에서 보면 좌우가 바뀜 → ze07-pin-cut.svg",
        "ZE07: 캔 쪽 핀 땜 자리 15 Vin · 14 GND · 8 TXD → 테이프 힌지 1 컷아웃 위쪽 → 판1: Vin·GND 듀폰 → 레인 칸 2, TXD → 보드 IO16 납땜. QT② 끝 듀폰 4가닥 (3.3V·GND·SCL·SDA) → 레인 칸 3, QT① 끝 → 칸 4. TFT VCC·GND는 레인 안 거침: 보드 5V 핀 (W01과 같은 패드)·J3 7번 GND에 납땜 (2026-12-23, ~~칸 4~~). RXD 미연결 (DEC-HW-09)",
        f"노랑 점선 = 양면 폼 테이프 {TAPE_T:g}T 자리 (부품 ↔ 판): 판1 NodeMCU, 브레드보드는 얇은 테이프 {LANE_TAPE_T:g} 3) (HW-764는 브레드보드에 꽂고 {CAP_UF}µF는 HW-764에 납땜, 테이프 없음), 판2 SCD41 받침 (받침 ↔ SCD41도 1T), 판3 SEN68 면 A·SHT45, SEN6x 보드는 SEN68 옆면. ZE07은 핀을 판2에 박음 → 테이프 없음. TFT PCB 양 끝 띠 ↔ 앞벽도 1T",
        f"TFT T01~T14 = 핀헤더를 뽑고 연선 직접 납땜 (2026-12-26 사용자, ~~듀폰 점퍼~~: 선이 뻣뻣해 장력으로 땜이 떨어짐). 통로 아래에서 판1 + 격벽에 천 테이프로 고정 (검은 네모), TFT 쪽도 PCB 뒷면에 고정. 두 고정 사이 {TFT_FREE:g} mm, 남는 선은 통로 (초록 점선)에",
        "TFT는 앞벽에 붙어 판에 없음: 보드 핀 꼬리 이름표 = TFT 선 (SCK·MOSI·MISO는 터치 T_CLK·T_DIN·T_DO와 공유). TFT VCC = 보드 5V 핀 (선 두 가닥), TFT GND = J3 7번 GND (W02 J1 GND와 다른 패드)",
        "▲ 확인 필요: NodeMCU-32S 핀 순서·방향, TFT 핀 순서, 레인에서 QT①이 꽂힌 칸, 브레드보드가 이어진 방향·돌기 자른 뒤 치수·정확한 자리, HW-764 앵글 핀 위치 3), 470µF 자리·다리 방향, QT 플러그 길이 3), QT③ 케이블 종류·길이, SEN68 케이블 길이",
    ]
    for i, s in enumerate(notes):
        sv.text(lx, ny + i * 22, "· " + s, 12, "#c62828" if s.startswith("▲") else "#333", 700 if s.startswith("▲") else 400)
    sv.h = int(max(ny + len(notes) * 22 + 20, ly0 + len(TFT_NETS) * 21 + 40))
    sv.save("fold-panel-wiring-tft-colors.svg" if tft_colors else "fold-panel-wiring.svg")


def draw_panel3_upright():
    """판3 SHT45 + SEN68 옆면에 세운 SEN6x 보드 (2026-12-25 사용자 "둘 다 세우는 배치로 해줘"): 정면 · 단면 · QT 연결."""
    K = 9.0
    sv = Svg(1560, 900)
    sv.text(40, 40, "판3: SHT45 + SEN68 옆면에 세운 SEN6x 보드 (v3 권장 배치)", 21, weight=700)
    sv.text(40, 64, "단위 mm. QT 연결은 2026-12-26 사용자 사진대로, 치수는 도면 계산. 이미 만든 측정기는 떼거나 옮기지 않음", 12, "#c62828", 700)
    halo = 'stroke="#fff" stroke-width="3" paint-order="stroke"'
    GRN, IND, PUR = "#2e7d32", "#283593", "#6a1b9a"
    # A. 정면 (부품면)
    ox, oy, yt = 90, 130, 66.0
    X, Y = (lambda x: ox + x * K), (lambda y: oy + (yt - y) * K)
    B = lambda x0, x1, y0, y1, *a: sv.rect(X(x0), Y(y1), (x1 - x0) * K, (y1 - y0) * K, *a)
    sv.text(ox, oy - 22, "정면 (부품면에서 봄)", 15, weight=700)
    B(CLR_SIDE, IW, 0, yt, FOREX, "#455a64", 1.5)
    B(CLR_SIDE, CLR_SIDE + TAPE_WD, TAPE2_Y[0], TAPE2_Y[1], TAPE + "aa", TAPE, 1)
    B(SEN_X0, SEN_X0 + SEN_W, SEN_Y0, SEN_Y0 + SEN_L, "#a5c9ae", GRN, 1.5)
    sv.text(X(39), Y(14), "SEN68", 16, "#1b5e20", 700, "middle")
    sv.text(X(39), Y(11.6), "면 B (커넥터)가 보임", 10, "#1b5e20", 400, "middle")
    B(*SEN_CONN_R, "#fafafa", "#e65100", 1.2, 0, 'stroke-dasharray="4 3"')
    B(SHT_X0, SHT_X0 + SHT_W, SHT_Y0, SHT_Y1, "#ce93d8", PUR, 1.5)
    B(*SHT_SLOT[0][1:5], "#ffffffcc", "#c62828", 2)
    sv.circle(X(SHT_C[0]), Y(SHT_C[1]), SHT_AIR / 2 * K, "#1565c044", "#0d47a1", 1.6)
    sv.text(X(SHT_X0) + 6, Y(SHT_Y1) + 40, "SHT45", 13, "#4a148c", 700)
    B(BRK_PCB_X, BRK_X1, BRK_Y0, BRK_Y1, IND, "#1a237e", 1.2)
    B(BRK_X1, SEN_X0, BRK_Y0, BRK_Y1, FOAM_COL, FOAM_EDGE, 0.8)
    for _n, bd, pl, _z in QT_PLUGS:
        B(*bd, "#fafafa", "#455a64", 1.1)
        B(*pl, "none", "#455a64", 1.1, 0, 'stroke-dasharray="3 3"')
    B(*QT_EMPTY_BODY, "#fafafa", "#455a64", 1.1)
    B(*GH_SLACK[:4], "#e8f5e9", "#1b5e20", 1.4, 5, 'stroke-dasharray="6 4"')
    for i, t in enumerate(("남는 선", "예비", "자리")):
        sv.text(X((GH_SLACK[0] + GH_SLACK[1]) / 2), Y(13) + i * 14, t, 11, "#1b5e20", 700, "middle")
    B(*GH_BOX, "#66bb6a", "#1b5e20", 1.2)
    for _n, route in QT_CABLES:
        pts = [(X(x), Y(y)) for k, q in route if k == "P3" for x, y in q]
        sv.e('<polyline points="' + " ".join(f"{a:.1f},{b:.1f}" for a, b in pts) + '" fill="none" stroke="#e65100" stroke-width="2.4" stroke-linejoin="round"/>')
    q = [((SEN_CONN_R[0] + SEN_CONN_R[1]) / 2, SEN_CABLE_Y), (SEN_CABLE_X, SEN_CABLE_Y), BRK_GH_XY]
    sv.e('<polyline points="' + " ".join(f"{X(a):.1f},{Y(b):.1f}" for a, b in q) + '" fill="none" stroke="#1b5e20" stroke-width="3" stroke-linejoin="round"/>')
    for t, x, y, a in (("QT② → 레인", 3.6, 63.2, "start"), ("QT① → 레인", 14.0, 57.4, "end"), ("QT③ → SCD41", 1.6, 22.4, "start")):
        sv.text(X(x), Y(y), t, 11, "#e65100", 700, a, halo)
    sv.dim_v(X(SEN_X0 + SEN_W) + 40, Y(SEN_Y0 + SEN_L), Y(BRK_Y1), f"{SEN_Y0 + SEN_L - BRK_Y1:.1f}", ext_from=X(BRK_X1), side=1, size=11)
    sv.dim_v(X(SEN_X0 + SEN_W) + 40, Y(BRK_Y1), Y(BRK_Y0), f"보드 {BRK_L:g}", ext_from=X(BRK_X1), side=1, size=11)
    sv.dim_v(X(SEN_X0 + SEN_W) + 40, Y(BRK_Y0), Y(SEN_Y0), f"{BRK_Y0 - SEN_Y0:g}", ext_from=X(BRK_X1), side=1, size=11)
    sv.dim_v(X(CLR_SIDE) - 26, Y(SHT_Y0), Y(0), f"{SHT_Y0:g}", ext_from=X(SHT_X0), size=11)
    yd = Y(0) + 28
    sv.dim_h(X(0), X(SHT_X0), yd, f"{SHT_X0:g}", ext_from=Y(SHT_Y0), size=11)
    sv.dim_h(X(SHT_X0 + SHT_W), X(BRK_PCB_X), yd, f"{BRK_PCB_X - SHT_X0 - SHT_W:.2f}", ext_from=Y(SHT_Y0), size=11)
    sv.dim_h(X(0), X(SEN_X0), yd + 30, f"{SEN_X0:g} (안쪽 왼쪽 면에서)", ext_from=Y(SEN_Y0), size=11)
    # B. 단면 (위에서 본 깊이)
    ox2, oy2, K2 = 760, 150, 12.0
    XX, ZZ = (lambda x: ox2 + x * K2), (lambda z: oy2 + (GAP2 - z) * K2)
    C = lambda x0, x1, z0, z1, *a: sv.rect(XX(x0), ZZ(z1), (x1 - x0) * K2, (z1 - z0) * K2, *a)
    sv.text(ox2, oy2 - 42, "단면 (위에서 본 깊이, 접은 상태)", 15, weight=700)
    C(CLR_SIDE, IW, GAP2, GAP2 + 1.6, "#cfd8dc", "#455a64", 1)
    sv.text(XX(2), ZZ(GAP2) - 5, "판2 뒷면", 11, "#263238", 700)
    C(CLR_SIDE, IW, -TP, 0, FOREX, "#455a64", 1.5)
    C(SHT_SLOT[0][1], SHT_SLOT[0][2], -TP, 0, "#ffffff", "#c62828", 1.8)
    sv.text(XX(2), ZZ(-TP) - 10, "판3", 11, "#263238", 700)
    zs_ = TAPE_T + SEN_H - SEN_STEP[0]                # 단 시작 (판3에서 20.3). 단은 커넥터 면 B 쪽 (2026-12-29, ~~면 A 쪽 1~3~~)
    C(SEN_X0, SEN_X0 + SEN_W, TAPE_T, zs_, "#a5c9ae", GRN, 1.4)
    C(SEN_X0 + SEN_STEP[1], SEN_X0 + SEN_W - SEN_STEP[1], zs_, TAPE_T + SEN_H, "#a5c9ae", GRN, 1.2)
    C(SEN_X0, SEN_X0 + SEN_W, 0, TAPE_T, FOAM_COL, FOAM_EDGE, 0.8)
    sv.text(XX(39), ZZ(11), "SEN68", 16, "#1b5e20", 700, "middle")
    sv.text(XX(39), ZZ(4.4), "면 A (팬·공기 구멍) → 판3", 10, "#1b5e20", 400, "middle")
    C(SHT_X0, SHT_X0 + SHT_W, TAPE_T, TAPE_T + PCB_T, "#ab47bc", PUR, 1.2)
    for a, b in ((SHT_X0, SHT_SLOT[0][1] - 0.5), (SHT_SLOT[0][2] + 0.5, SHT_X0 + SHT_W)):
        C(a, b, 0, TAPE_T, FOAM_COL, FOAM_EDGE, 0.8)
    C(QT2_BODY[0], QT2_BODY[1], TAPE_T + PCB_T, TAPE_T + PCB_T + SHT_QT_H, "#fafafa", PUR, 1, 0, 'stroke-dasharray="4 3"')
    sv.text(XX(SHT_X0), ZZ(6.6), "SHT45", 13, "#4a148c", 700)
    C(BRK_PCB_X, BRK_X1, BRK_ZB, BRK_TOP, IND, "#1a237e", 1.2)
    C(BRK_X1, SEN_X0, BRK_TOP - BRK_TAPE_W, BRK_TOP, FOAM_COL, FOAM_EDGE, 0.8)
    C(QT_BRK_X - QT_PLUG_H / 2, QT_BRK_X + QT_PLUG_H / 2, *(sum(QT_BRK_Z) / 2 + d for d in (-QT_W / 2, QT_W / 2)), "#fafafa", IND, 1, 0, 'stroke-dasharray="4 3"')
    C(BRK_X0, BRK_PCB_X, BRK_TOP - BRK_GH_D, BRK_TOP - BRK_GH_IN, "#fafafa", IND, 1.4)
    C(BRK_X0, BRK_PCB_X, BRK_TOP - BRK_GH_IN, GAP2, "#66bb6a", "#1b5e20", 1.2)
    sv.e(f'<polyline points="{XX(30):.1f},{ZZ(22.3):.1f} {XX(30):.1f},{ZZ(22.8):.1f} {XX(19.5):.1f},{ZZ(22.8):.1f} {XX(19.5):.1f},{ZZ(BRK_TOP):.1f}" fill="none" stroke="#1b5e20" stroke-width="3.5" stroke-linejoin="round"/>')
    for t, x, z, c in (("GH 플러그·선", 16.6, 21.2, "#1b5e20"), ("GH 커넥터", 16.6, 17.4, IND), ("QT 커넥터", 17.9, 10.7, IND)):
        sv.text(XX(x), ZZ(z), t, 11, c, 700, "end", halo)
    xr = XX(IW) + 24
    for z0, z1, t in ((BRK_TOP, GAP2, f"{GAP2 - BRK_TOP:.2f} (≥ {GH_ROOM:g} + {MOUNT_TOL:g})"), (BRK_ZB, BRK_TOP, f"보드 {BRK_W:g}"), (0, BRK_ZB, f"{BRK_ZB:g}")):
        sv.dim_v(xr, ZZ(z1), ZZ(z0), t, ext_from=XX(SEN_X0 + SEN_W), side=1, size=11)
    yd = ZZ(-TP) + 26
    sv.dim_h(XX(BRK_X0), XX(BRK_X1), yd, f"{BRK_T:g} (부품 포함)", ext_from=ZZ(-TP), size=11)
    sv.dim_h(XX(BRK_X1), XX(SEN_X0), yd + 28, f"테이프 {BRK_GAP:g}", ext_from=ZZ(-TP), size=11)
    # C. 연결
    yc = yd + 90
    sv.text(ox2, yc, "QT 연결 (확정, 사용자 실물 2026-12-26)", 15, weight=700)
    bw_, gx_ = 118, 62
    for i, j, t, c, q_ in ((0, 0, "레인 (판1)", BRD, ""), (1, 0, "SHT45", PUR, "QT②"), (2, 0, "SCD41 (판2)", GRN, "QT③"), (1, 1, "SEN6x 보드", IND, "QT①"), (2, 1, "SEN68", GRN, "GH")):
        x, y = ox2 + i * (bw_ + gx_), yc + 12 + j * 34
        sv.rect(x, y, bw_, 26 + (34 if i == 0 else 0), c + "22", c, 1.5, 4)
        sv.text(x + bw_ / 2, y + (35 if i == 0 else 18), t, 12, c, 700, "middle")
        if i:
            sv.line(x - gx_, y + 13, x, y + 13, "#1b5e20" if q_ == "GH" else "#e65100", 3)
            sv.text(x - gx_ / 2, y + 8, q_, 11, "#1b5e20" if q_ == "GH" else "#e65100", 700, "middle", halo)
    L_ = {n: qt_len(r_, QT_RISE[n])[0] for n, r_ in QT_CABLES}
    lines = [
        f"QT② {QT_FIXED} mm 암-점퍼: 레인 칸 3 → SHT45 위. 경로 약 {L_['QT②']:.0f}",
        f"QT① 같은 케이블: 레인 칸 4 → SEN6x 보드 위. 경로 약 {L_['QT①']:.0f} (실물 칸 번호 확인 필요)",
        f"QT③: SHT45 아래 → SCD41 4핀 (끝 잘라 납땜). 경로 약 {L_['QT③']:.0f}. SEN6x 보드 아래 QT는 빔",
        "선 색은 케이블마다 다름 → 색 말고 커넥터 자리 (GND·V+·SDA·SCL)와 모듈 글자로 확인",
        "전원: 두 보드 모두 VIN = 센서 3.3V (지금 그대로)",
        f"SEN68 선: 보드 아래의 열린 옆쪽 (Y {SEN_CONN_R[2]:.0f}~{BRK_Y0:g})으로 나와 GH에 꽂음. 남는 선은 몸체에 감아 천 테이프로 정리 (사용자)",
        f"   접을 때 확인: 한 겹 + 테이프 {WIRE_D + CLOTH_T:.1f} ↔ 틈 도면 {GAP2 - TAPE_T - SEN_H:.1f}·실물 1~2. 안 접히면 예비 자리 (초록 점선, 깊이 {GH_SLACK[4]:g}~{GH_SLACK[5]:g})",
        "QT③을 SHT45에서 잇는 까닭: 모두 레인으로 보내면 선이 너무 많아서 (사용자)",
        f"테이프: 보드 윗변 쪽 {BRK_TAPE_W:g} 폭 띠만. 옆면 홈 (Y 12~43, 판3에서 9~20.3)에 일부 걸침 (2026-12-29)",
        f"보드 위 끝은 Y {BRK_Y_MAX:g} 이하 (지금 {BRK_Y1:g}): 더 높으면 접을 때 QT① 플러그가 ZE07 캔에 닿음",
        "순서: ① SHT45 + QT②·③ → ② 판 밖에서 SEN68 옆면에 SEN6x 보드 + GH·QT① → ③ SEN68을 곧게 내려 붙임 → ④ 남는 선 정리 → ⑤ 접기",
    ]
    for i, t in enumerate(lines):
        sv.text(ox2, yc + 96 + i * 20, t if t.startswith(" ") else "· " + t, 12, "#333")
    for i, (f_, e_, t) in enumerate((("#ffffff", "#c62828", f"판3 □{SHT_WIN:g} 구멍"), ("#1565c044", "#0d47a1", f"SHT45 보드 공기구멍 약 Ø{SHT_AIR:g}"), ("#66bb6a", "#1b5e20", f"GH 플러그·선 자리 {GH_ROOM:g}"),
                                      (TAPE, TAPE, "테이프 힌지 2"), (FOAM_COL, FOAM_EDGE, "양면 테이프 1.0"), ("none", "#455a64", "점선 = QT 플러그 자리 5 3)"))):
        x, y = 60 + (i % 3) * 215, Y(0) + 100 + (i // 3) * 24
        sv.rect(x, y - 11, 18, 14, f_, e_, 1.6)
        sv.text(x + 25, y, t, 11)
    sv.text(60, Y(0) + 158, "3) 가정 (확인 필요). 주황 = QT 케이블, 짙은 초록 = SEN68 GH 케이블", 11, "#555")
    sv.save("panel3-sen6x-upright.svg")


def draw_ze_pin_cut():
    """ZE07 박기 안내 (6번만 제거, 파일 이름은 링크 때문에 그대로): 캔 쪽 · 핀 쪽 (뒤집음, 좌우 반대) 두 면에 핀 번호. 번호 = 매뉴얼 v1.7 Fig2 (캔 쪽에서 본 그림, Fig1과 같은 면)."""
    S = 17.0
    sv = Svg(1240, 860)
    sv.text(40, 42, "ZE07-CO 6번 핀만 제거 — 쇠 막대로 띄워 판2에 박기", 24, weight=700)
    sv.text(40, 72, ZE_CUT_TXT, 15, "#2e7d32", 700)
    halo = 'stroke="#fff" stroke-width="3" paint-order="stroke"'
    for ox, title, sub, flip in ((90, "핀 쪽 (테이프 감을 때 보는 면)", "캔이 아래, 핀이 나를 향함", False),
                                 (690, "캔 쪽 (펼친 판2 그림과 같은 방향)", "캔이 나를 향함. 핀 쪽과 좌우 반대", True)):
        oy = 170
        sv.text(ox + ZE_L * S / 2, oy - 44, title, 18, "#263238", 700, "middle")
        sv.text(ox + ZE_L * S / 2, oy - 22, sub, 13, "#555", 400, "middle")
        sv.rect(ox, oy, ZE_L * S, ZE_W * S, "#e3f2fd", "#0d47a1", 2, 6)
        q = lambda x, y: (ox + ((ZE_X0 + ZE_L - x) if flip else (x - ZE_X0)) * S, oy + (ZE_Y0 + ZE_W - y) * S)
        cx, cy = q(*ZE_C)
        sv.circle(cx, cy, ZE_CAN_D / 2 * S, "#eceff1" if flip else "none", "#90a4ae", 1.5, "" if flip else 'stroke-dasharray="6 4"')
        sv.text(cx, cy + (5 if flip else 150), "캔" if flip else "캔 (뒤에 가려짐)", 14, "#607d8b", 700, "middle", halo)
        if not flip:   # 아랫면 칩·쇠 막대 (사진에서 잰 자리)
            for c in ZE_CHIPS:
                X, Y = q(*ze_xy(c[0], c[2]))
                sv.rect(X, Y, (c[1] - c[0]) * S, (c[3] - c[2]) * S, "#cfd8dc", "#90a4ae", 1, 3)
                sv.text(X + (c[1] - c[0]) * S / 2, Y + (c[3] - c[2]) * S / 2 + 5, "칩 (누르지 않음)", 12, "#455a64", 400, "middle")
            for bx in ZE_BAR_X:
                X, Y = q(*ze_xy(bx, ZE_BAR_YB))
                sv.circle(X, Y, ZE_BAR_D / 2 * S, "#ffca28", "#5d4037", 2)
                sv.text(X, Y + 42, "쇠 막대 2)", 12, "#455a64", 700, "middle", halo)
        for n, x, y in ZE_PINS:
            X, Y = q(x, y)
            tape, use, gone = n in ZE_TAPE, n in ZE_USE, n in ZE_GONE
            col = "#d50000" if gone else "#e65100" if tape else ("#2e7d32" if use else "#78909c")
            if n in (1, 6):   # 네모 패드
                sv.rect(X - 9, Y - 9, 18, 18, "#fff", col, 2.5)
            else:
                sv.circle(X, Y, 9, "#fff", col, 2.5)
            if gone:
                for d in (-1, 1):
                    sv.line(X - 11, Y - 11 * d, X + 11, Y + 11 * d, col, 3.5)
            if tape:
                sv.circle(X, Y, 13, "none", "#ffb300", 4)
            lab = f"{n}" + ({5: " GND", 7: " RXD"}[n] if tape else " 제거" if gone else f" {ZE_USE[n]}" if use else "")
            right = X > cx
            sv.text(X + (18 if right else -18) + (0 if not right else 6), Y + 5, lab, 15, col, 700, "start" if right else "end", halo)
    yy = 170 + ZE_W * S + 50
    lines = (
        ("1. 6번 핀 (NC, 빨간 ×)만 제거. 플라스틱 뿌리 (약 2.1)는 남아도 됨. 나머지 핀은 자르지 않음", "#d50000", 700),
        ("2. 5번·7번 핀 끝을 절연 테이프로 한 겹 감음 (주황 고리). 느슨한 TFT 선이 닿을 때를 대비", "#e65100", 700),
        (f"3. 아랫면 쇠 막대 2개 (높이 {ZE_EL_H:g})가 판2에 닿을 때까지 눌러 박음: 핀이 판2에 약 {ZE_PIN_IN:g} 박힘", "#263238", 700),
        ("4. 캔·칩이 아니라 PCB 가장자리 핀 줄을 양쪽 고르게 누름. 마지막은 막대 높이 = 13번 핀과 맞은편 빈 구멍 자리를 누름", "#263238", 700),
        ("5. 다 박은 뒤 PCB ↔ 판2 틈을 두 긴 변에서 비교. 6번 핀 쪽이 0.5 넘게 좁으면 기운 것 → 15번 핀 쪽을 눌러 맞춤", "#c62828", 700),
        ("6. TFT 선은 핀헤더를 뽑고 직접 납땜 (2026-12-26 사용자, ~~점퍼~~) → 핀 앞에 하우징이 없음. 남는 TFT 선은 격벽 왼쪽 통로에", "#263238", 400),
        ("찾는 법: 네모 패드가 1번과 6번. 핀 10개 줄에서 네모가 6, 바로 옆이 7, 핀 5개 줄에서 네모 (1)의 반대쪽 끝이 5. 실물과 다르면 멈추고 확인", "#555", 400),
        ("초록 = 선을 납땜하는 핀 (캔 쪽 땜 자리). 노란 원 = 쇠 막대, 회색 네모 = 칩. 자리는 판매처 사진에서 잼 2) (±0.3, 실물 실측 전)", "#555", 400),
        ("결정: 사용자 2026-12-25 \"6번은 제거할게\" (~~하나도 안 자름~~, ~~5·6·7번 바짝~~, ~~나머지 2.8~~). 번호는 매뉴얼 v1.7 Fig2", "#777", 400))
    for i, (t, c, w_) in enumerate(lines):
        sv.text(40, yy + i * 28, t, 14, c, w_)
    sv.h = int(yy + len(lines) * 28 + 20)
    sv.save("ze07-pin-cut.svg")


# ================================================================ (2) 케이스 끼움
def draw_assembly():
    S = 5.0
    DY2 = 270   # 2026-12-12: C 측면 단면 아래 깊이 치수 사슬 전부 → 아래 줄 그림을 내림
    sv = Svg(2720, 2500 + DY2)
    sv.text(40, 40, "케이스 + 접은 Z접기 판 끼움 — 폴드 판 초안 5 (뒷벽 없음: 판 3이 뒷면, 바닥 평평, USB-C는 왼쪽 옆벽)", 22, weight=700)
    sv.text(40, 66, f"앞벽·옆벽·바닥은 포맥스 접착제로 붙인 통. 뚜껑을 떼고 TFT 유리를 앞벽 개구부에 넣어 PCB 양 끝을 양면 테이프 {TFT_TAPE_T:g}로 붙임 (유리 앞면 = 앞벽 바깥면) (TFT 선은 판1에 납땜한 채, 패널 어셈블리는 상자 위에 둠) → 지지판: 열린 뒷면에서 들어서 앞으로 (선은 홈 안에서 위로) → {PLATE_DROP:g} 내림 (걸림 탭 → 옆벽 노치, SD 슬롯 뒷면 받침) → 접은 패널 어셈블리를 위에서 (지지판 뒤에만) → "
                    f"탭이 바닥·뚜껑 슬롯에 → 뚜껑 덮음 (뚜껑·패널 어셈블리·지지판은 끼움, 뺄 수 있음) → USB-C 플러그를 왼쪽 옆벽 구멍으로. 포맥스 {TW:g}T", 13, "#555")
    sv.text(40, 88, NOTE, 12, "#333")
    uw, ut = USB_HOLE

    # ---------- A. 평면도
    ax, ay = 230, 230
    sv.text(ax - 70, ay - 60, "A. 평면도 (뚜껑 뗌, 위에서 봄 · 아래쪽 = 앞면)", 16, weight=700)
    X = lambda x: ax + (x + TW) * S
    Zp = lambda z: ay + (ID - z) * S
    sv.rect(X(0), Zp(ID), IW * S, ID * S, "#ffffff", "#90a4ae", 1)
    sv.rect(X(-TW), Zp(0), OW * S, TW * S, CASE, "#455a64", 1.6)
    for xw in (-TW, IW):
        sv.rect(X(xw), Zp(ID), TW * S, ID * S, CASE, "#455a64", 1.6)
        for _, z0, z1 in SLOTS:
            sv.rect(X(xw), Zp(z1), TW * S, (z1 - z0) * S, "#ffffff", "#c62828", 1.2)
    for _, z0, z1 in FLOOR_SLOTS:
        e_ = seat_ext(cut_w(z1 - z0))
        sv.rect(X(BOT_TX[0] - e_), Zp(z1), (TONGUE_L + 2 * e_) * S,
                (z1 - z0) * S, "none", "#37474f", 1, 0, 'stroke-dasharray="3 2"')
    sv.rect(X(-TW), Zp(USB_Z + ut / 2), TW * S, ut * S, "#fff3e0", "#e65100", 1.4)
    sv.rect(X(-TW) - 9 * S, Zp(USB_Z + PLUG_T / 2), 9 * S, PLUG_T * S, "none", "#e65100", 1.2, 2, 'stroke-dasharray="4 2"')
    sv.text(X(-TW) - 9 * S - 6, Zp(USB_Z) + 4, "USB-C 플러그 3)", 10, "#e65100", 700, "end")
    # TFT + 받침판 + 인서트
    sv.rect(X(TFT_X0), Zp(Z_TFT_BACK), TFT_W * S, PCB_T * S, "#43a047" + "55", "#2e7d32", 1, 1)          # TFT PCB
    sv.rect(X(LCD_R[0]), Zp(Z_TFT_PCB), (LCD_R[1] - LCD_R[0]) * S, TFT_LCD_T * S, "#263238" + "cc", UI, 1, 1)   # 화면 유리 (앞벽 창 안까지)
    sv.rect(X(TFT_X0 + TFT_W - TFT_SD[3]), Zp(Z_SD_B), (TFT_SD[3] - TFT_SD[1]) * S, TFT_SD_H * S, "#b0bec5", "#546e7a", 1)
    sv.rect(X(-TW), Zp(Z_PLATE_B), OW * S, TP * S, "#d1c4e9", UI, 0.8)
    sv.rect(X(CLR_SIDE), Zp(Z_PLATE_B), BW * S, TP * S, "#b39ddb", UI, 1)
    for x0_, x1_ in sorted(set((r_[0], r_[1]) for r_ in DBL_RECTS)):   # 덧판 (받침판 뒤, 인서트 둘레)
        sv.rect(X(x0_), Zp(Z_DBL_B), (x1_ - x0_) * S, DBL_T * S, "#d1c4e9", UI, 1, 0, 'stroke-dasharray="3 2"')
    for hx in sorted(set(h[0] for h in PLATE_HOLES)):
        sv.rect(X(hx - INS_D / 2), Zp(Z_NUT_B), INS_D * S, INS_L * S, "none", "#8d6e63", 1, 0, 'stroke-dasharray="3 2"')
    sv.text(X(IW / 2), Zp(Z_TFT_BACK / 2) + 4, "TFT", 10, UI, 700, "middle")
    for z0, lab in ((Z_P1, "판1"), (Z_P2, "판2"), (Z_P3, "판3 (뒷면)")):
        sv.rect(X(-TW), Zp(z0 + TP), OW * S, TP * S, "#b0bec5", "#37474f", 1)
        sv.rect(X(CLR_SIDE), Zp(z0 + TP), BW * S, TP * S, "#78909c", "#37474f", 1.2)
        if lab == "판1":
            sv.text(X(IW * 0.88), Zp(z0) + 13, lab, 12, "#263238", 700, "middle")
        else:
            sv.text(X(IW * 0.88), Zp(z0 + TP) - 4, lab, 12, "#263238", 700, "middle")
    # 부품 (위에서 본 X·Z 자리, 몸통) + 양면 테이프 1T (2026-12-12 사용자: 조립 도면에 테이프를 꼭)
    for prt in PARTS:
        z0_, z1_ = part_body_z(prt)
        sv.rect(X(prt[2]), Zp(z1_), (prt[3] - prt[2]) * S, (z1_ - z0_) * S, prt[1] + "22", prt[1], 0.8, 1)
    rx0_, rx1_ = RISER_R[0], RISER_R[1]
    sv.rect(X(rx0_), Zp(Z_P2B + TAPE_T + RISER_H), (rx1_ - rx0_) * S, RISER_H * S, FOREX, "#455a64", 0.8)
    for _nm, x0_, x1_, _y0, _y1, za_, zb_ in foam_tapes():
        sv.rect(X(x0_), Zp(zb_), (x1_ - x0_) * S, (zb_ - za_) * S, FOAM_COL, FOAM_EDGE, 0.6)
    lgx, lgy = ax - 70, ay - 40
    sv.rect(lgx, lgy - 9, 22, 10, FOAM_COL, FOAM_EDGE, 0.8)
    sv.text(lgx + 28, lgy, f"양면 폼 테이프 {TAPE_T:g}T (판1 부품·SEN68·SHT45·SCD41 받침 위아래·TFT PCB 띠 ↔ 앞벽)", 11, "#5d4037", 700)
    sv.rect(lgx + 470, lgy - 9, 22, 10, TAPE, "#8d6e63", 0.8)
    sv.text(lgx + 498, lgy, f"테이프 힌지 (천 테이프) {HINGE_TAPE_T:g} (tesa)", 11, "#5d4037", 700)
    xl = X(CLR_SIDE)
    sv.e(f'<path d="M{xl + 3 * S:.1f},{Zp(Z_P2B):.1f} L{xl + 0.6 * S:.1f},{Zp(Z_P2B):.1f} L{xl + 0.6 * S:.1f},{Zp(Z_P3):.1f} '
         f'L{xl + 3 * S:.1f},{Zp(Z_P3):.1f}" fill="none" stroke="{TAPE}" stroke-width="4"/>')
    sv.text(X(IW) + TW * S + 10, Zp(Z_P2) + 4, "← 테이프 힌지 1", 11, "#1565c0", 700)
    sv.text(X(-TW) - 10, (Zp(Z_P2B) + Zp(Z_P3)) / 2, "테이프 힌지 2 →", 11, "#d32f2f", 700, "end")
    sv.text(X(IW / 2), Zp(ID) - 8, f"뒤: 벽 없음, 옆벽·바닥·뚜껑이 판3보다 {EXT:g} 더 나옴", 11, "#546e7a", 700, "middle")
    sv.text(X(IW / 2), Zp(-TW) + 18, "앞 (화면)", 12, "#263238", 700, "middle")
    sv.dim_h(X(0), X(IW), Zp(-TW) + 42, f"안쪽 {IW:g}", ext_from=Zp(0))
    sv.dim_h(X(-TW), X(IW + TW), Zp(-TW) + 70, f"바깥 {OW:g}", ext_from=Zp(-TW))
    sv.dim_v(X(IW + TW) + 120, Zp(-TW), Zp(ID), f"바깥 깊이 {OD:.1f} 5)", ext_from=X(IW + TW), side=1)
    sv.dim_v(X(IW + TW) + 50, Zp(0), Zp(Z_P1), f"{Z_P1:g}", ext_from=X(IW + TW), size=10, side=1)
    sv.dim_v(X(IW + TW) + 50, Zp(Z_P2B), Zp(Z_P3), f"{GAP2:.1f}", ext_from=X(IW + TW), size=10, side=1)
    sv.dim_v(X(IW + TW) + 50, Zp(Z_P3B), Zp(ID), f"{EXT:g}", ext_from=X(IW + TW), size=10, side=1)
    sv.text(ax - 70, Zp(-TW) + 100, "빨강 = 옆벽 위 노치, 점선 = 바닥 슬롯 (판 아래), 주황 = 왼쪽 옆벽 USB 구멍", 11, "#546e7a")
    sv.text(ax - 70, Zp(-TW) + 116, f"초록 = TFT PCB, 검정 = 화면 유리 (앞벽 개구부 안, 앞면 평평), 보라 = 지지판 (점선 = 보강판 {DBL_T:g}T), 하늘 = SD 슬롯 (지지판이 받침), 갈색 점선 = 인서트 자리 (지금 안 박음, 볼트로 바꿀 때 M3 × {INS_L:g})", 11, "#546e7a")

    # ---------- B. 정면 단면 (판1 부품면 앞에서 자름)
    bx, by = 880, 230
    sv.text(bx - 60, by - 60, "B. 정면 단면 (앞벽·TFT 뗌, 판1을 앞에서 봄)", 16, weight=700)
    Xb = lambda x: bx + (x + TW) * S
    Yb = lambda y: by + (IH + TW - y) * S
    t0, t1 = TOP_TX[0] - seat_ext(cut_w(2 * TW_REAL)), TOP_TX[1] + seat_ext(cut_w(2 * TW_REAL))   # 판1 면 = 판1+2 슬롯 (2026-12-13 도그본, 끝 = 탭 끝)
    for xa, xb_ in ((-TW, t0), (t1, IW + TW)):
        sv.rect(Xb(xa), Yb(IH + TW), (xb_ - xa) * S, TW * S, CASE, "#455a64", 1.5, 0, 'stroke-dasharray="6 3"')
    for xa, xb_ in ((0, t0), (t1, IW)):
        sv.rect(Xb(xa), Yb(0), (xb_ - xa) * S, TW * S, CASE, "#455a64", 1.5)
    for xw in (-TW, IW):
        sv.rect(Xb(xw), Yb(IH - EAR_H_P12), TW * S, (IH - EAR_H_P12 + TW + FOOT_H) * S, CASE, "#455a64", 1.5)
    fe = foot_edge(-TW, IW + TW)   # 앞벽 발 (단면 앞, 숨은선)
    sv.e('<polyline points="' + " ".join(f"{Xb(u):.1f},{Yb(-TW + v):.1f}" for u, v in fe) + '" fill="none" stroke="#455a64" stroke-width="1" stroke-dasharray="4 3"/>')
    sv.rect(Xb(-TW), Yb(USB_Y + uw / 2), TW * S, uw * S, "#ffffff", "#e65100", 1.4, 0, 'stroke-dasharray="4 2"')
    sv.line(Xb(-TW) - 30, Yb(-TW - FOOT_H), Xb(IW + TW) + 30, Yb(-TW - FOOT_H), "#6d4c41", 2)
    sv.text(Xb(IW + TW) + 60, Yb(-TW - FOOT_H) + 16, f"책상 (스탠드 {FOOT_H:g}, 점선 = 앞벽 스탠드 {FOOT_NAME} 컷아웃)", 11, "#6d4c41", 700)
    sv.poly(panel_outline(Xb(CLR_SIDE), Yb(IH + TONGUE), S, top=PANEL_TOP["P1"]), FOREX + "dd", "#37474f", 2)
    for k, col, x0, x1, y0, y1, h, lab, fn in PARTS:
        if k == "P1":
            sv.rect(Xb(x0), Yb(y1), (x1 - x0) * S, (y1 - y0) * S, col + "22", col, 1.2, 2)
            ls = (SHORT.get(lab, lab) + fn).split(NL)
            fs = 10 if x1 - x0 > 14 else 8
            for i, t in enumerate(ls):   # 줄 간격 = 글자 + 4 (줄끼리 안 겹치게)
                sv.text(Xb((x0 + x1) / 2), Yb((y0 + y1) / 2 + B_LABEL_DY.get(lab, 0.0)) + 4 + (i - (len(ls) - 1) / 2) * (fs + 4), t, fs, col, 700, "middle")
    for blk, c, x0, x1, y0, y1 in LANE_PLUGS:   # 꽂힌 하우징 (점선)
        sv.rect(Xb(x0), Yb(y1), (x1 - x0) * S, (y1 - y0) * S, "none", PWR, 1, 0, 'stroke-dasharray="10 3 2 3 2 3"')
    sv.rect(Xb(MCU_X0), Yb(USB_Y + USB_W / 2), USB_D * S, USB_W * S, "#ffffff", MCU, 1.2, 2)
    sv.e(f'<polyline points="{Xb(IW - CLR_SIDE):.1f},{Yb(HOLE_Y[1]):.1f} {Xb(IW - CLR_SIDE - HOLE_W):.1f},{Yb(HOLE_Y[1]):.1f} '
         f'{Xb(IW - CLR_SIDE - HOLE_W):.1f},{Yb(HOLE_Y[0]):.1f} {Xb(IW - CLR_SIDE):.1f},{Yb(HOLE_Y[0]):.1f}" fill="none" stroke="#e65100" stroke-width="1.4"/>')
    for x0, x1, y0, y1, lab in P1_CUTS:
        sv.rect(Xb(x0), Yb(y1), (x1 - x0) * S, (y1 - y0) * S, "#ffffff", "#e65100", 1.4, 2)
    sv.rect(Xb(ZE_X0), Yb(ZE_Y0 + ZE_W), ZE_L * S, ZE_W * S, "none", SEN, 1, 0, 'stroke-dasharray="4 3"')
    sv.rect(Xb(SCD_X0), Yb(SCD_Y0 + SCD_FH), SCD_FW * S, SCD_FH * S, "none", SEN, 1, 0, 'stroke-dasharray="4 3"')   # SCD41 (판2 뒤, 받침 위)
    sv.rect(Xb(RISER_R[0]), Yb(RISER_R[3]), RISER_W * S, RISER_L * S, "none", "#455a64", 0.8, 0, 'stroke-dasharray="2 2"')
    sv.text(Xb(SCD_X0 + SCD_FW) + 6, Yb(6.0) + 4, f"← SCD41 + 받침 (판2 뒤, 높이 {SCD_H:.2f})", 9, SEN, 700)
    zlx, zly = 42.0, ZE_Y0 + ZE_W + 0.6   # ZE07 외곽 위쪽 (분압 오른쪽·신호 레인 위 빈칸)
    sv.text(Xb(zlx), Yb(zly) + 4, "ZE07 (판2 뒤)", 9, SEN, 700, "middle")
    sv.text(Xb(zlx), Yb(zly) + 16, "판1 컷아웃 없음", 9, "#e65100", 700, "middle")
    sv.e('<polyline points="' + " ".join(f"{Xb(x):.1f},{Yb(y):.1f}" for x, y in ZE_WIRE) + f'" fill="none" stroke="#e65100" '
         f'stroke-width="{ZE_WIRE_W * S * 0.5:.1f}" stroke-dasharray="6 3" stroke-linecap="round"/>')
    # 플러그 (밖)
    sv.rect(Xb(-TW) - 22 * S, Yb(USB_Y + PLUG_W / 2), 22 * S, PLUG_W * S, "#fff3e0", "#e65100", 1.4, 4, 'stroke-dasharray="4 2"')
    sv.text(Xb(-TW) - 11 * S, Yb(USB_Y + PLUG_W / 2) - 6, "USB-C 플러그 3)", 10, "#e65100", 700, "middle")
    sv.line(Xb(-TW) - 40, by - 30, Xb(-TW) - 40, by + 70, "#37474f", 2.5, 'marker-end="url(#arr)"')
    sv.text(Xb(-TW) - 48, by - 16, "패널 어셈블리를", 11, "#37474f", 700, "end")
    sv.text(Xb(-TW) - 48, by, "위에서 아래로", 11, "#37474f", 700, "end")
    sv.dim_h(Xb(TOP_TX[0]), Xb(TOP_TX[1]), Yb(IH + TW) - 12, f"탭 {TONGUE_L:g} (위·아래 가운데)", ext_from=Yb(IH))
    sv.dim_h(Xb(0), Xb(IW), Yb(-TW - FOOT_H) + 30, f"안쪽 {IW:g} = {MCU_L:g} + 1", ext_from=Yb(0))
    sv.dim_h(Xb(MCU_X0), Xb(MCU_X0 + MCU_L), Yb(-TW - FOOT_H) + 58, f"NodeMCU-32S {MCU_L:g} (USB-C 포함)", ext_from=Yb(MCU_Y0))
    sv.dim_h(Xb(-TW), Xb(IW + TW), Yb(-TW - FOOT_H) + 86, f"걸림 탭 끝 = 바깥 {OW:g}", ext_from=Yb(-TW))
    sv.dim_v(Xb(IW + TW) + 40, Yb(-TW - FOOT_H), Yb(IH + TW), f"바깥 {OH_T:g} (스탠드 {FOOT_H:g} 포함)", ext_from=Xb(IW + TW), side=1)
    sv.dim_v(Xb(-TW) - 120, Yb(USB_Y - uw / 2), Yb(USB_Y + uw / 2), f"구멍 {uw:g} 3)", ext_from=Xb(-TW) - 22 * S, size=10)
    sv.dim_v(Xb(-TW) - 120, Yb(0), Yb(USB_Y), f"중심 {USB_Y:g}", ext_from=Xb(-TW), size=10)
    sv.dim_v(Xb(IW + TW) + 40, Yb(IH), Yb(IH - EAR_H_P12), f"걸림 탭 {EAR_H_P12:g}", ext_from=Xb(IW + TW), side=1, size=10)

    # ---------- C. 측면 단면 (X = 30, 오른쪽에서 봄) / C'. 반대편 (X = 7, 왼쪽에서 봄: SCD41 + 받침·ZE07·SHT45)
    def side_section(cx, cy, XC, mirror, title):
        dn = -1 if mirror else 1
        Zc = (lambda z: cx + (ID - z) * S) if mirror else (lambda z: cx + (z + TW) * S)
        Yc = lambda y: cy + (IH + TW - y) * S
        anc = lambda a: {"end": "start", "start": "end"}.get(a, a) if mirror else a

        def RZ(za, zb, y, h, *a):
            x0, x1 = sorted((Zc(za), Zc(zb)))
            sv.rect(x0, y, x1 - x0, h, *a)

        sv.text(min(Zc(-TW), Zc(ID)) - 60, cy - 60, title, 16, weight=700)
        sv.line(Zc(-TW) - 20 * dn, Yc(-TW - FOOT_H), Zc(ID) + 20 * dn, Yc(-TW - FOOT_H), "#6d4c41", 2)
        RZ(-TW, 0, Yc(-TW), FOOT_H * S, "none", "#455a64", 1, 0, 'stroke-dasharray="4 3"')
        fe = side_foot_edge(0.0, ID)   # 뒤쪽 옆벽 발 (단면 뒤, 숨은선, 평평)
        sv.e('<polyline points="' + " ".join(f"{Zc(u):.1f},{Yc(-TW + v):.1f}" for u, v in fe) + '" fill="none" stroke="#455a64" stroke-width="1" stroke-dasharray="4 3"/>')
        RZ(-TW, -TW + OD, Yc(IH + TW), TW * S, CASE, "#455a64", 1.5, 0, 'stroke-dasharray="6 3"')
        RZ(0, ID, Yc(0), TW * S, CASE, "#455a64", 1.5)
        for yy, sl in ((-TW, FLOOR_SLOTS), (IH, LID_SLOTS)):
            for _, z0, z1 in sl:
                RZ(z0, z1, Yc(yy + TW), TW * S, "#ffffff", "#78909c", 1)
        RZ(-TW, 0, Yc(IH), (IH + TW) * S, CASE, "#455a64", 1.5)
        aw, ah = TFT_GLASS   # 2026-12-12: 창 기준 = 화면 유리 (~~보이는 영역 TFT_ACTIVE~~)
        acy = LCD_C[1]
        RZ(-TW, 0, Yc(acy + aw / 2 + TFT_WIN_M), (aw + 2 * TFT_WIN_M) * S, "#ffffff", UI, 1.2)
        sv.text(Zc(-TW) - 6 * dn, Yc(acy) + 4, "TFT 개구부", 10, UI, 700, anc("end"))
        # TFT 층
        RZ(Z_LCD_F, Z_TFT_PCB, Yc(LCD_R[3]), TFT_LCD_L * S, UI + "33", UI, 1)
        for x0_, x1_, y0_, y1_ in DBL_RECTS:   # 덧판 (단면에 걸리면)
            if x0_ <= XC <= x1_:
                RZ(Z_PLATE_B, Z_DBL_B, Yc(y1_), (y1_ - y0_) * S, "#d1c4e9", UI, 1)
        RZ(Z_TFT_PCB, Z_TFT_PCB + PCB_T, Yc(TFT_R[3]), TFT_L * S, "#43a047" + "55", "#2e7d32", 1)
        for y0, y1 in plate_spans_at(XC):
            RZ(Z_PLATE_F, Z_PLATE_F + TP, Yc(y1), (y1 - y0) * S, "#b39ddb", UI, 1)
        if TFT_SOLDER:   # 연선 다발 (PCB 뒷면 위 가장자리)
            RZ(Z_TFT_BACK, Z_TFT_BACK + TFT_BUNDLE[2], Yc(TFT_BUNDLE[1]), (TFT_BUNDLE[1] - TFT_BUNDLE[0]) * S, "#ffcc80", "#e65100", 1)
        else:
            RZ(Z_TFT_BACK, Z_PIN_B, Yc(PIN_ZONE[3]), (PIN_ZONE[3] - PIN_ZONE[2]) * S, "#ffcc80", "#e65100", 1)
        if SD_ZONE[0] <= XC <= SD_ZONE[1]:
            RZ(Z_TFT_BACK, Z_SD_B, Yc(SD_ZONE[3]), (SD_ZONE[3] - SD_ZONE[2]) * S, "#b0bec5", "#546e7a", 1)
            sv.text(Zc(Z_SD_B) + 3 * dn, Yc((SD_ZONE[2] + SD_ZONE[3]) / 2) + 3, "SD", 9, "#546e7a", 700, anc("start"))
        sv.text(Zc(Z_PLATE_F + 1), Yc(IH + TW) - 8, "지지판", 10, UI, 700, "middle")
        for z0, lab in ((Z_P1, "판1"), (Z_P2, "판2"), (Z_P3, "판3")):
            RZ(z0, z0 + TP, Yc(IH + TONGUE), PH * S, "#78909c", "#37474f", 1.2)
            if lab == "판1":
                sv.text(Zc(z0) - 3 * dn, Yc(IH + TW) - 8, lab, 11, "#263238", 700, anc("end"))
            else:
                sv.text(Zc(z0 + TP) + 3 * dn, Yc(IH + TW) - 8, lab, 11, "#263238", 700, anc("start"))
        # 단면에 걸리는 부품
        for k, col, x0, x1, y0, y1, h, lab, fn in PARTS:
            if not (x0 <= XC <= x1):
                continue
            if lab == "SEN6x 브레이크아웃":   # SEN68 옆면에 세움 (판3에서 BRK_ZB~BRK_TOP)
                za, zb = part_body_z((k, col, x0, x1, y0, y1, h, lab, fn))
            elif lab == "SHT45":
                za, zb = Z_P3 - (TAPE_T + SHT_T), Z_P3
            elif k == "P1":
                za, zb = Z_P1 - h, Z_P1
                if lab.startswith(("AMS", f"{CAP_UF}µF")):   # 판에서 떠 있음 (레인에 꽂음·모듈에 납땜)
                    za, zb = part_body_z((k, col, x0, x1, y0, y1, h, lab, fn))
                    RZ(za, zb, Yc(y1), (y1 - y0) * S, col + "33", col, 1.2, 2)
                    sv.text(Zc((za + zb) / 2), Yc((y0 + y1) / 2) + 4, "HW-764" if lab.startswith("AMS") else f"{CAP_UF}µF", 9, col, 700, "middle")
                    continue
            elif k == "P2":
                za, zb = Z_P2B, Z_P2B + h
                if lab == "ZE07-CO":   # 막대 (판2에 닿음) + PCB + 캔 (단면에 걸리는 폭)
                    dx = abs(XC - ZE_C[0])
                    for bx in ZE_BAR_X:
                        if abs(ze_xy(bx, 0)[0] - XC) <= ZE_BAR_D / 2:
                            RZ(Z_P2B, Z_P2B + ZE_LIFT, Yc(ze_xy(bx, ZE_BAR_YB)[1] + ZE_BAR_D / 2), ZE_BAR_D * S, "#b0bec5", "#455a64", 1)
                    za = Z_P2B + ZE_LIFT
                    RZ(za, za + ZE_PCB, Yc(y1), (y1 - y0) * S, col + "66", col, 1.2)
                    if dx < ZE_CAN_D / 2:
                        hc = math.sqrt((ZE_CAN_D / 2) ** 2 - dx ** 2)
                        RZ(za + ZE_PCB, zb, Yc(ZE_C[1] + hc), 2 * hc * S, col + "33", col, 1.2, 2)
                    sv.text(Zc((za + zb) / 2), Yc((y0 + y1) / 2) + 4, lab, 10, col, 700, "middle")
                    continue
            else:
                za, zb = Z_P3 - h, Z_P3
            if lab == "SCD41":   # 받침 (포맥스) + SCD41
                ra = Z_P2B + TAPE_T
                RZ(ra, ra + RISER_H, Yc(RISER_R[3]), RISER_L * S, FOREX, "#455a64", 1.2)
                for kk in range(1, RISER_N):
                    sv.line(Zc(ra + kk * TP), Yc(RISER_R[3]), Zc(ra + kk * TP), Yc(RISER_R[2]), "#90a4ae", 0.8)
                tx, ty = Zc(ra + RISER_H / 2), Yc((RISER_R[2] + RISER_R[3]) / 2)
                sv.text(tx, ty, f"받침 {TP:g}T × {RISER_N}", 9, "#455a64", 700, "middle", f'transform="rotate(-90 {tx:.1f} {ty:.1f})" stroke="#fff" stroke-width="3" paint-order="stroke"')
                za = ra + RISER_H + TAPE_T
                RZ(za, zb, Yc(y1), (y1 - y0) * S, col + "33", col, 1.2, 2)
                tx, ty = Zc((za + zb) / 2), Yc((y0 + y1) / 2)
                sv.text(tx, ty, "SCD41", 9, col, 700, "middle", f'transform="rotate(-90 {tx:.1f} {ty:.1f})"')
                continue
            RZ(za, zb, Yc(y1), (y1 - y0) * S, col + "33", col, 1.2, 2)
            tx, ty = Zc((za + zb) / 2) + 4 * dn, Yc((y0 + y1) / 2)
            if k == "P2":
                sv.text(tx - 4 * dn, ty + 4, lab, 10, col, 700, "middle")
            else:
                nm = "브레이크아웃" if lab == "SEN6x 브레이크아웃" else SHORT.get(lab, lab).split(NL)[0]
                sv.text(tx, ty, nm, 9, col, 700, "middle", f'transform="rotate(-90 {tx:.1f} {ty:.1f})"')
        for _nm, x0, x1, y0, y1, za, zb in foam_tapes():   # 양면 폼 테이프 1T (부품 위에 겹쳐 그림)
            if x0 <= XC <= x1:
                RZ(za, zb, Yc(y1), (y1 - y0) * S, FOAM_COL, FOAM_EDGE, 0.8)
        if not mirror:   # 판2 → 판3 치수 사슬 (SEN68 기준, 2026-12-12 사용자)
            clr, hits = gap2_chain()
            yd = Yc(-TW - FOOT_H) + 300   # (~~112~~ 2026-12-12 위에 깊이 사슬 전부)
            sv.text(Zc(Z_P2B) - 4, yd - 14, "판2 → 판3 (SEN68 자리):", 10, "#0d47a1", 700, "end")
            zs_ = [Z_P2B, Z_P3 - TAPE_T - SEN_H, Z_P3 - TAPE_T, Z_P3]
            for (za, zb), t in zip(zip(zs_, zs_[1:]), (f"여유 {clr:g}", f"SEN68 {SEN_H:g}", f"테이프 {TAPE_T:g}")):
                sv.dim_h(Zc(za), Zc(zb), yd + (14 if t.startswith("테이프") or t.startswith("여유") else 0), t, ext_from=Yc(SEN_Y0), size=9)
            sv.dim_h(Zc(Z_P2B), Zc(Z_P3), yd + 40, f"판2 뒤 → 판3 앞 {GAP2:.1f}", ext_from=yd + 14, size=10)
            ok_ = all(xo <= 0 or yo <= 0 or g >= 0 for _n, xo, yo, g in hits)
            for i, (n_, xo, yo, g) in enumerate(hits):
                msg = (f"{n_} ↔ SEN68: 정면 겹침 없음 ({'X' if xo <= 0 else 'Y'} 떨어짐 {-(xo if xo <= 0 else yo):.1f})" if xo <= 0 or yo <= 0
                       else f"{n_} ↔ SEN68: 정면 겹침, Z 클리어런스 {g:.2f}")
                sv.text(Zc(Z_P3 + TP) + 30, yd + 2 + i * 14, msg, 10, "#2e7d32" if ok_ else "#c62828", 700)
        for x0, x1, y0, y1, lab in P1_CUTS:   # 판1 따냄 (단면에서 빈칸)
            if x0 <= XC <= x1:
                RZ(Z_P1, Z_P1 + TP, Yc(y1), (y1 - y0) * S, "#ffffff", "#e65100", 1)
        for n_, x, y in ZE_PINS:
            if abs(x - XC) < ZE_PITCH / 2:
                sv.line(Zc(ze_z(0)), Yc(y), Zc(ze_z(ze_pin_len(n_))), Yc(y), "#263238", 1.6)
        if not mirror:   # 왼쪽 벽 USB 구멍 (단면 뒤, 숨은선)
            RZ(USB_Z - ut / 2, USB_Z + ut / 2, Yc(USB_Y + uw / 2), uw * S, "none", "#e65100", 1.2, 0, 'stroke-dasharray="4 2"')
            sv.line(Zc(USB_Z - ut / 2), Yc(USB_Y), Zc(-TW) - 4, Yc(USB_Y), "#e65100", 0.8)
            sv.text(Zc(-TW) - 6, Yc(USB_Y) + 4, "왼쪽 벽 USB 구멍 (숨은선)", 9, "#e65100", 700, "end")
        for w in WINDOWS:   # 판3 창 중 단면에 걸리는 것 (빈칸)
            if w[0] == "c":
                dx = abs(w[1] - XC)
                if dx >= w[3] / 2:
                    continue
                half = math.sqrt((w[3] / 2) ** 2 - dx ** 2)
                ya, yb = w[2] - half, w[2] + half
            else:
                if not (w[1] <= XC <= w[2]):
                    continue
                ya, yb = w[3], w[4]
            RZ(Z_P3, Z_P3 + TP, Yc(yb), (yb - ya) * S, "#ffffff", "#78909c", 1, 0, 'stroke-dasharray="3 2"' if (w[5] if w[0] == "r" else w[4]) in OWN_WIN else "")
        sv.text(Zc(ID) + 10 * dn, Yc(IH * (0.7 if mirror else 0.5)), "← 판3 개구부 = 뒷면 통풍" if not mirror else "판3 개구부 = 뒷면 통풍 →", 11, "#546e7a", 700, anc("start"))
        for yy in (-TW, IH):
            for vz0_, vz1_ in VENT_ZS:
                RZ(vz0_, vz1_, Yc(yy + TW), TW * S, "#ffffff", "#2e7d32", 1, 0, 'stroke-dasharray="3 2"')
        sv.line(Zc(VENT_ZC - 4), Yc(-TW - FOOT_H) - 2, Zc(VENT_ZC - 4), Yc(IH + TW) - 26, "#2e7d32", 2, 'marker-end="url(#arr)" stroke-dasharray="8 4"')
        sv.text(Zc(VENT_ZC - 4) + 8 * dn, Yc(IH + TW) - 30, "공기 ↑ (바닥 → 뚜껑 통기구)", 10, "#2e7d32", 700, anc("start"))
        dz = Yc(-TW - FOOT_H) + 26
        if not mirror:   # 깊이 치수 사슬 전부 (2026-12-12 사용자 "조립도면 옆면 그림에서 길이를 모두 표시"): 앞벽 → 뒤 연장, 작은 칸은 아래 줄
            chain = [(-TW, 0, f"앞벽 {TW:g}"), (0, Z_TFT_PCB, f"테이프 {Z_TFT_PCB:g}"), (Z_TFT_PCB, Z_TFT_BACK, f"PCB {PCB_T:g}"),
                     (Z_TFT_BACK, Z_SD_B, f"SD {Z_SD_B - Z_TFT_BACK:g}"), (Z_PLATE_F, Z_PLATE_B, f"지지판 {TP:g}"), (Z_PLATE_B, Z_P1, f"{Z_P1 - Z_PLATE_B:.1f}"),
                     (Z_P1, Z_P2B, f"판1+2 {2 * TP:g}"), (Z_P2B, Z_P3, f"{GAP2:.1f}"), (Z_P3, Z_P3B, f"판3 {TP:g}"), (Z_P3B, ID, f"뒤 {EXT:g}")]
            kf = kb = 0
            for za, zb, t in chain:   # 작은 칸 (< 5): 한 줄씩 내려 글은 사슬 밖 (앞쪽은 왼쪽, 뒤쪽은 오른쪽)
                if zb - za >= 5.0:
                    sv.dim_h(Zc(za), Zc(zb), dz, t, ext_from=Yc(-TW), size=9)
                    continue
                front = za < Z_P1
                k_ = kf if front else kb
                y_ = dz + 18 * (k_ + 1)
                sv.dim_h(Zc(za), Zc(zb), y_, "", ext_from=Yc(-TW), size=9)
                sv.text(Zc(-TW) - 6 if front else Zc(ID) + 6, y_ + 4, t, 9, "#0d47a1", 700, "end" if front else "start")
                if front:
                    kf += 1
                else:
                    kb += 1
            dz += 18 * (max(kf, kb) + 1) + 10
            for za, zb, t, ef in ((Z_TFT_BACK, Z_TFT_BACK + TFT_BUNDLE[2], f"TFT 선 다발 {TFT_BUNDLE[2]:g} 3)", Yc(_pin_row)) if TFT_SOLDER else (Z_TFT_BACK, Z_PIN_B, f"핀 {Z_PIN_B - Z_TFT_BACK:g} (실측)", Yc(_pin_row)),
                                  (Z_P1 - LANE_TAPE_T - LANE_STACK_H, Z_P1, f"브레드보드 {LANE_STACK_H:g} + 테이프 {LANE_TAPE_T:g} = {LANE_TAPE_T + LANE_STACK_H:g} (지지판까지 꽉 참)", Yc(LANE_YR['레인'][0])),
                                  (Z_P1 - WALL_H, Z_P1, f"격벽 {WALL_H:g} (X {WALL_R[0]:g}~{WALL_R[1]:g}, 앞 끝 = 옛 핀 끝 + 0.5, 지지판 뒤 {Z_P1 - WALL_H - Z_PLATE_B:.1f})", Yc(-TW))):
                sv.dim_h(Zc(za), Zc(zb), dz, t, ext_from=ef, size=9)
                dz += 22
            dz -= 26
        else:
            sv.dim_h(Zc(0), Zc(Z_PLATE_B), dz, f"{Z_PLATE_B:g}", ext_from=Yc(-TW))
            sv.dim_h(Zc(Z_PLATE_B), Zc(Z_P1), dz, f"{Z_P1 - Z_PLATE_B:g}", ext_from=Yc(-TW))
            sv.dim_h(Zc(Z_P2B), Zc(Z_P3), dz, f"{GAP2:.1f}", ext_from=Yc(-TW))
            sv.dim_h(Zc(Z_P3B), Zc(ID), dz + 26, f"{EXT:g}", ext_from=Yc(-TW), size=10)
            sv.dim_h(Zc(0), Zc(Z_P1), dz + 26, f"판1 앞면 {Z_P1:g}", ext_from=Yc(-TW), size=10)
        sv.dim_h(Zc(-TW), Zc(ID), dz + 56, f"바깥 깊이 {OD:.1f} 5)", ext_from=Yc(-TW))
        if mirror:
            sv.dim_h(Zc(Z_P2B), Zc(Z_P2B + SCD_H), dz + 86, f"SCD41 + 받침 {SCD_H:.2f}", ext_from=Yc(RISER_R[2]), size=10)
            sv.line(Zc(Z_P2B + SCD_H), Yc(SCD_Y0), Zc(Z_P2B + SCD_H), dz + 116, "#78909c", 0.8)
            sv.line(Zc(Z_P3), Yc(-TW), Zc(Z_P3), dz + 116, "#78909c", 0.8)
            sv.line(Zc(Z_P2B + SCD_H), dz + 112, Zc(Z_P3), dz + 112, "#37474f", 1)
            sv.text(Zc(Z_P3) - 6, dz + 116, f"덮개 ↔ 판3 {GAP2 - SCD_H:.2f}", 10, "#0d47a1", 700, "end")
        sv.dim_v(Zc(ID) + (90 if mirror else 150) * dn, Yc(-TW - FOOT_H), Yc(IH + TW), f"바깥 높이 {OH_T:g} (스탠드 포함)", ext_from=Zc(ID), side=dn)
        sv.dim_v(Zc(ID) + (30 if mirror else 40) * dn, Yc(-TW - FOOT_H), Yc(-TW), f"스탠드 {FOOT_H:g}", ext_from=Zc(ID), side=dn, size=10)

    side_section(1490, 230, 30.0, False, "C. 측면 단면 (X = 30에서 잘라 오른쪽에서 봄 · 왼쪽 = 앞)")
    XC2 = SCD_C[0]
    side_section(2340, 230, XC2, True, f"C'. 반대편 측면 단면 (X = {XC2:g}에서 잘라 왼쪽에서 봄 · 오른쪽 = 앞)")

    # ---------- D. 귀 · 노치 상세 (×8)
    dx, dy = 170, 940 + DY2
    D = 16.0
    sv.text(dx - 130, dy - 40, "D. 걸림 탭 · 옆벽 노치 상세 (확대, 오른쪽 벽 위, 앞에서 봄)", 16, weight=700)
    x0w = IW - 6
    Xd = lambda x: dx + (x - x0w) * D
    Yd = lambda y: dy + (IH + TW + 0.5 - y) * D
    ybot = IH - EAR_H - 6
    sv.rect(Xd(IW), Yd(IH - EAR_H), TW * D, (IH - EAR_H - ybot) * D, CASE, "#455a64", 1.5)
    sv.rect(Xd(x0w), Yd(IH + TW), (IW + TW - x0w) * D, TW * D, CASE, "#455a64", 1.5, 0, 'stroke-dasharray="6 3"')
    sv.text(Xd(IW - 3), Yd(IH + TW) - 8, "뚜껑", 12, "#455a64", 700, "middle")
    pts = [(Xd(x0w), Yd(IH)), (Xd(IW + TW), Yd(IH)), (Xd(IW + TW), Yd(IH - EAR_H)), (Xd(IW - CLR_SIDE), Yd(IH - EAR_H)),
           (Xd(IW - CLR_SIDE), Yd(ybot)), (Xd(x0w), Yd(ybot))]
    sv.poly(pts, FOREX, "#37474f", 2)
    sv.line(Xd(IW - CLR_SIDE), Yd(IH), Xd(IW - CLR_SIDE), Yd(IH - EAR_H), "#90a4ae", 1, 'stroke-dasharray="4 3"')
    sv.text(Xd(x0w + 2.5), Yd(IH - EAR_H - 3), "판", 14, "#546e7a", 700, "middle")
    sv.text(Xd(IW + 0.5), Yd(IH - EAR_H / 2) + 4, "걸림 탭", 14, "#c62828", 700, "middle")
    sv.text(Xd(IW + TW) + 16, Yd(IH - EAR_H) + 4, "← 걸림 탭이 노치 바닥에 얹혀 높이 결정", 12, "#c62828", 700)
    sv.text(Xd(IW + TW) + 16, Yd(IH) + 20, "뚜껑이 걸림 탭 위를 눌러 들뜸 방지", 12, "#333")
    sv.text(Xd(IW + TW) + 16, Yd(IH) + 40, "걸림 탭 끝 = 옆벽 바깥면", 12, "#333")
    if CLR_SIDE > 0:
        sv.dim_h(Xd(IW - CLR_SIDE), Xd(IW), Yd(ybot) + 30, "", ext_from=Yd(ybot), size=10)
        sv.text(Xd(IW - CLR_SIDE) - 6, Yd(ybot) + 34, f"클리어런스 {CLR_SIDE:g}", 10, "#0d47a1", 700, "end")
    else:   # 2026-12-12 사용자: 틈 0 (~~0.1~~)
        sv.text(Xd(IW) - 6, Yd(ybot) + 34, "판 ↔ 옆벽 클리어런스 0 (이전 0.1)", 10, "#0d47a1", 700, "end")
    # 노치 바닥: 공구 한 번 → 옆에서 보면 반원 (Z 방향, 이 그림에는 안 보임). 귀 아랫변보다 SEAT_OVER 더 깎아 귀 모서리가 0.2씩 눌리며 앉음
    sv.text(Xd(IW + TW) + 16, Yd(IH - EAR_H) + 22, f"노치 바닥은 옆에서 보면 공구 반원 (실제 Ø{TOOL_REAL:g}), {SEAT_OVER:g} 더 깎음", 11, "#c62828")
    sv.text(Xd(IW + TW) + 16, Yd(IH - EAR_H) + 38, "→ 걸림 탭 모서리가 0.2씩 눌리며 앉음 (뚜껑 ↔ 걸림 탭 클리어런스 0)", 11, "#c62828")
    sv.dim_h(Xd(IW), Xd(IW + TW), Yd(ybot) + 30, "", ext_from=Yd(ybot))
    sv.text(Xd(IW + TW) + 6, Yd(ybot) + 34, f"벽 {TW:g}", 10, "#0d47a1", 700)
    sv.dim_h(Xd(IW - CLR_SIDE), Xd(IW + TW), Yd(ybot) + 60, f"걸림 탭 {EAR_W:g}", ext_from=Yd(ybot))
    sv.dim_v(Xd(x0w) - 20, Yd(IH), Yd(IH - EAR_H), f"노치·걸림 탭 {EAR_H:g}", ext_from=Xd(x0w))

    # ---------- E. 바닥판 · 뚜껑 (위에서)
    fx, fy = 720, 960 + DY2
    F = 3.6
    sv.text(fx - 20, fy - 60, "E. 바닥판 · 뚜껑 (위에서 봄, 아래 = 앞) — 핑거 조인트", 16, weight=700)
    w1, w3 = cut_w(2 * TW_REAL), cut_w(TW_REAL)   # 슬롯 자를 선 폭 (2026-12-12 보정 규칙)
    l1, l3 = (lambda a: a[1] - a[0])(seat_span(0.0, TONGUE_L, w1)), (lambda a: a[1] - a[0])(seat_span(0.0, TONGUE_L, w3))
    for i, (lab, x0, x1, zf) in enumerate((("바닥 (탭 → 옆벽 구멍·앞벽)", 0, IW, 0), ("뚜껑 (노치 ← 벽 탭, 위로 빠짐)", -TW, IW + TW, -TW))):
        ox = fx + i * 250
        Xf = lambda x, ox=ox: ox + (x + TW) * F
        Zf = lambda z: fy + (ID - z) * F
        sv.poly([(Xf(x), Zf(z)) for x, z in (floor_outline() if i == 0 else lid_outline())], CASE, "#455a64", 1.5)
        for vx in VENT_X:
            for vz0_, vz1_ in VENT_ZS:
                sv.rect(Xf(vx - VENT_W / 2), Zf(vz1_), VENT_W * F, (vz1_ - vz0_) * F, "#ffffff", "#2e7d32", 1, 1)
        for _, za, zb in (FLOOR_SLOTS if i == 0 else LID_SLOTS):
            e_ = seat_ext(cut_w(zb - za))
            sv.rect(Xf(TOP_TX[0] - e_), Zf(zb), (TONGUE_L + 2 * e_) * F, (zb - za) * F,
                    "#ffffff", "#37474f", 1.2)
        if i == 1:
            for _s, (px_, pz_) in PEN_SPOTS:
                sv.circle(Xf(px_), Zf(pz_), PEN_HOLE / 2 * F, "#ffffff", "#c62828", 1.5)
            sv.text(Xf(PEN_XZ[0]) + 24, Zf(PEN_XZ[1]) + 4, f"터치펜 Ø{PEN_HOLE:g} × {len(PEN_SPOTS)}", 10, "#c62828", 700)
        sv.text(Xf(IW / 2), Zf(-TW) + 20, lab, 11, "#263238", 700, "middle")
        sv.text(Xf(IW / 2), Zf(-TW) + 36, f"{x1 - x0:g} × {ID - zf:.1f} 5)" + (f" (탭 포함 {OW:g} × {ID + TW:.1f})" if i == 0 else ""), 11, "#0d47a1", 700, "middle")
    sv.text(fx - 20, fy + ID * F + 62, f"슬롯 실제 {TONGUE_L:g} × {2 * TW_REAL:g} (판1+2, 자를 선 {l1:.1f} × {w1:g} + 네 모서리 도그본), {TONGUE_L + 2 * SEAT_OVER:g} × {TW_REAL:g} (판3·지지판, 자를 선 {l3:.1f} × {w3:g} 공구 한 번), 관통.", 11, "#0d47a1", 700)
    sv.text(fx - 20, fy + ID * F + 80, "TFT 지지판 슬롯은 " + ("바닥" if TFT_HEADER_UP else "뚜껑") + "에만 (반대쪽은 핀헤더 자리)", 11, "#0d47a1", 700)
    sv.text(fx - 20, fy + ID * F + 98, f"바닥 USB 구멍 없음 (초안 4에서 없앰). 바닥판은 평평, 스탠드는 앞벽·옆벽에 (G·H). 슬롯 폭 = 실두께 TW_REAL {TW_REAL:g} 기준. 도그본은 배치도·DXF에만 (이 그림은 생략)", 11, "#555")
    sv.text(fx - 20, fy + ID * F + 114, f"초록 = 통기구 {len(VENT_X)}개 × 2줄 (실제, 공구 한 번 +{PASS_GROW:.1f}): 판2–판3 사이 {VENT_W + PASS_GROW:g} × {VENT_L + PASS_GROW:g} + 앞 칸(지지판–판1) {VENT_W + PASS_GROW:g} × {VENT_FZ[1] - VENT_FZ[0] + PASS_GROW:.1f}, 살 {VENT_PITCH - VENT_W - PASS_GROW:g} (자를 선 폭 {VENT_W:g}, 뚜껑·바닥 같은 자리)", 11, "#2e7d32", 700)
    sv.text(fx - 20, fy + ID * F + 130, f"스탠드 {FOOT_H:g} (앞벽 {FOOT_NAME} 컷아웃, 옆벽 평평): 앞 컷아웃 + 열린 뒤로 공기가 바닥 통기구로", 11, "#2e7d32", 700)
    for j, t in enumerate([f"핑거 조인트 (톱니 깊이 {TW:g} = 상대 판 두께, 받는 노치 자를 선 한쪽 −{FIT_LEN:g}): 바닥 탭 옆 {len(FJ_FLOOR_SIDE)} × 2 ({FJ_FS_N}등분, 옆벽 닫힌 구멍)·앞 {len(FJ_FLOOR_FRONT)} (컷아웃 윗변)",
                           f"뚜껑 노치: 앞 {len(FJ_FRONT_LID)} ← 앞벽 탭 ({FJ_FL_N}등분), 옆 {len(FJ_SIDE_LID)} × 2 ← 옆벽 탭 (걸림 탭 노치 사이, 노치 위는 뚜껑이 누름)",
                           "꼭짓점 칸: 위 4곳 = 뚜껑, 아래 앞 2곳 = 앞벽. 뚜껑 노치는 모두 위로 열림 → 뒤에서 밀어 올려 세로로 뺌"]):
        sv.text(fx - 20, fy + ID * F + 148 + j * 16, t, 11, "#6a1b9a", 700)

    # ---------- I. 왼쪽 옆벽 (바깥에서)
    gx, gy = 1330, 960 + DY2
    G = 3.6
    sv.text(gx - 40, gy - 60, "G. 왼쪽 옆벽 (바깥 왼쪽에서 봄 · 왼쪽 = 앞) — 핑거", 16, weight=700)
    Zg = lambda z: gx + z * G
    Yg = lambda y: gy + (IH - y) * G
    sv.poly([(Zg(z), Yg(y)) for z, y in side_wall_outline()], CASE, "#455a64", 1.5)
    for z0, z1, y0, y1 in SIDE_MORTISES:
        sv.rect(Zg(z0), Yg(y1), (z1 - z0) * G, (y1 - y0) * G, "#ffffff", "#37474f", 1)
    sv.rect(Zg(USB_Z - ut / 2), Yg(USB_Y + uw / 2), ut * G, uw * G, "#ffffff", "#e65100", 1.4, 3)
    sv.text(Zg(USB_Z + ut / 2) + 6, Yg(USB_Y) + 4, f"USB 구멍 {ut:g} × {uw:g} 3)", 10, "#e65100", 700)
    gb = Yg(-TW - FOOT_H)
    sv.dim_h(Zg(0), Zg(ID), gb + 26, f"{ID:.1f} 5)", ext_from=gb)
    sv.dim_h(Zg(0), Zg(USB_Z), gb + 52, f"중심 {USB_Z:.1f} 5)", ext_from=Yg(USB_Y))
    sv.dim_v(Zg(ID) + 30, gb, Yg(IH), f"{IH + TW + FOOT_H:g}", ext_from=Zg(ID), side=1)
    sv.dim_v(Zg(ID) + 12, gb, Yg(-TW), f"스탠드 {FOOT_H:g}", ext_from=Zg(ID), side=1, size=9)
    sv.dim_v(Zg(0) - 16, Yg(0), Yg(USB_Y), f"{USB_Y:g}", ext_from=Zg(USB_Z), size=10)
    sv.text(Zg(0), Yg(IH + TW) - 8, f"노치 {len(SLOTS)}곳 깊이 지지판·판3 {EAR_H:g} · 판1+2 {EAR_H_P12:g} (자를 선 {EAR_CUT:g} · {EAR_CUT_P12:g})", 10, "#c62828", 700)
    sv.text(Zg(0), gb + 84, f"오른쪽 옆벽 = 같은 모양, USB 구멍 없음. 아래 스탠드 {FOOT_H:g}은 평평 (길이 전체가 책상에 닿음)", 11, "#555")
    sv.text(Zg(0), gb + 100, f"앞 끝 탭 {len(FJ_SIDE_FRONT)} → 앞벽 노치, 위 탭 {len(FJ_SIDE_LID)} → 뚜껑 노치, 흰 구멍 {len(SIDE_MORTISES)} = 바닥 탭 (실제 약 {SIDE_MORTISES[0][1] - SIDE_MORTISES[0][0] + PASS_GROW:.1f} × {TW_REAL:g}, 자를 선 {SIDE_MORTISES[0][1] - SIDE_MORTISES[0][0]:.2f} × {SIDE_MORTISES[0][3] - SIDE_MORTISES[0][2]:.1f})", 11, "#6a1b9a", 700)

    # ---------- H. 앞벽 (앞에서)
    hx0, hy0 = 160, 1480 + DY2
    H = 3.6
    sv.text(hx0 - 120, hy0 - 60, "H. 앞벽 (앞에서 봄) — TFT 개구부, 핑거", 16, weight=700)
    Xh = lambda x: hx0 + (x + TW) * H
    aw, ah = TFT_GLASS   # 2026-12-12: 창 기준 = 화면 유리 (~~보이는 영역 TFT_ACTIVE~~)
    acy = LCD_C[1]
    Yh = lambda y: hy0 + (IH - y) * H
    sv.poly([(Xh(x), Yh(y)) for x, y in front_wall_outline()], CASE, "#455a64", 1.5)
    sv.rect(Xh(TFT_X0), Yh(TFT_Y0 + TFT_L), TFT_W * H, TFT_L * H, "none", UI, 1, 0, 'stroke-dasharray="4 3"')
    acx = TFT_X0 + TFT_W / 2
    sv.rect(Xh(acx - ah / 2 - TFT_WIN_M), Yh(acy + aw / 2 + TFT_WIN_M), (ah + 2 * TFT_WIN_M) * H, (aw + 2 * TFT_WIN_M) * H, "#ffffff", UI, 1.4)
    sv.text(Xh(acx), Yh(acy) + 4, "개구부", 12, UI, 700, "middle")
    sv.dim_h(Xh(acx - ah / 2 - TFT_WIN_M), Xh(acx + ah / 2 + TFT_WIN_M), Yh(acy + aw / 2 + TFT_WIN_M) - 10, f"개구부 {ah + 2 * TFT_WIN_M:.2f} 2)", size=10)
    sv.dim_v(Xh(IW + TW) + 18, Yh(acy - aw / 2 - TFT_WIN_M), Yh(acy + aw / 2 + TFT_WIN_M), f"{aw + 2 * TFT_WIN_M:.2f} 2)", ext_from=Xh(acx + ah / 2), side=1, size=10)
    sv.dim_v(Xh(IW + TW) + 18, Yh(-TW), Yh(acy - aw / 2 - TFT_WIN_M), f"{acy - aw / 2 - TFT_WIN_M + TW:.2f} 5)", ext_from=Xh(IW + TW), side=1, size=10)
    sv.dim_v(Xh(IW + TW) + 18, Yh(-TW - FOOT_H), Yh(-TW), f"스탠드 {FOOT_H:g}", ext_from=Xh(IW + TW), side=1, size=9)
    sv.dim_h(Xh(-TW), Xh(-TW + FOOT_END), Yh(-TW - FOOT_H) + 14, f"{FOOT_END:g}", ext_from=Yh(-TW - FOOT_H), size=9)
    sv.dim_h(Xh(-TW), Xh(acx - ah / 2 - TFT_WIN_M), Yh(-TW - FOOT_H) + 34, f"{acx - ah / 2 - TFT_WIN_M + TW:.2f} 5)", ext_from=Yh(-TW), size=10)
    sv.text(hx0 - 120, Yh(-TW - FOOT_H) + 56, f"{OW:g} × {OH - TW + FOOT_H:g}: 스탠드 {FOOT_H:g} {FOOT_NAME} 컷아웃, 끝 {FOOT_END:g}, 옆면 45°", 11, "#555")
    sv.text(hx0 - 120, Yh(-TW - FOOT_H) + 72, f"개구부 = 화면 유리 {TFT_GLASS[0]:g} × {TFT_GLASS[1]:g} + {TFT_WIN_M:g}/쪽 (유리가 개구부 안, 앞면 평평, 네 모서리 칼로 직각). 볼트 구멍 없음, TFT는 양면 테이프 {TFT_TAPE_T:g}", 11, "#555")
    sv.text(hx0 - 120, Yh(-TW - FOOT_H) + 104, f"위 탭 {len(FJ_FRONT_LID)} → 뚜껑, 양옆 노치 {len(FJ_SIDE_FRONT)} ← 옆벽 탭 ({FJ_V_N}등분 {(IH + TW) / FJ_V_N:.1f}, 양 끝·스탠드는 앞벽), 아래 노치 ← 바닥 탭", 11, "#6a1b9a", 700)
    sv.text(hx0 - 120, Yh(-TW - FOOT_H) + 88, "TFT 핀헤더 " + ("위 (180° 장착, 2026-12-04 유지)" if TFT_HEADER_UP else "아래 (정방향)") + ", 점선 = TFT 기판", 11, "#555")

    # ---------- I. TFT 받침판 (앞에서 봄)
    ix0, iy0 = 600, 1480 + DY2
    sv.text(ix0 - 20, iy0 - 60, f"I. TFT 지지판 (포맥스 {TP:g}T, 앞에서 봄)", 16, weight=700)
    Xi = lambda x: ix0 + (x + TW) * H
    Yi = lambda y: iy0 + (IH + TONGUE - y) * H
    sv.poly([(Xi(x), Yi(y)) for x, y in plate_outline()], "#ede7f6", UI, 1.6)
    sv.rect(Xi(TFT_R[0]), Yi(TFT_R[3]), TFT_W * H, TFT_L * H, "none", "#9575cd", 0.8, 0, 'stroke-dasharray="4 3"')
    for path, _c in plate_doublers():   # 덧판 (받침판 뒤 → 점선)
        sv.poly([(Xi(x), Yi(y)) for x, y in path_flat(path)], "#d1c4e9", UI, 1, 'stroke-dasharray="4 3"')
    for (x0, x1, y0, y1), lab in plate_cuts():   # 홈은 외곽선에 있음 → 이름만
        sv.text(Xi((x0 + x1) / 2), Yi((y0 + y1) / 2) + 3, lab, 9, UI, 700, "middle")
    for hx, hy in PLATE_HOLES:
        sv.circle(Xi(hx), Yi(hy), INS_HOLE / 2 * H, "#ffffff", "#263238", 1.2)
    py = PIN_ZONE[2] if not TFT_HEADER_UP else PIN_ZONE[3]
    sv.text(Xi(IW * (0.3 if TFT_HEADER_UP else 0.7)), Yi(LCD_C[1]) - 4, "액정 뒤", 10, "#7e57c2", 700, "middle")
    sv.text(Xi(IW * (0.3 if TFT_HEADER_UP else 0.7)), Yi(LCD_C[1]) + 10, "(넓게 받침)", 10, "#7e57c2", 700, "middle")
    sv.dim_h(Xi(-TW), Xi(IW + TW), Yi(IH + TONGUE) - 14, f"걸림 탭 끝 {OW:g}", size=10)
    sv.dim_v(Xi(IW + TW) + 16, Yi(IH), Yi(0), f"{IH:g}", ext_from=Xi(IW + TW), side=1, size=10)
    sv.dim_v(Xi(-TW) - 14, Yi(PIN_SLOT[2]), Yi(IH), f"홈 {IH - PIN_SLOT[2]:.2f} 5)", ext_from=Xi(PIN_SLOT[0]), size=10)
    sv.dim_h(Xi(PIN_ZONE[0]), Xi(PIN_ZONE[1]), Yi(-TW) + 26, f"{PIN_ZONE[1] - PIN_ZONE[0]:.2f} 2)", ext_from=Yi(py), size=10)
    tl = "위 탭 → 뚜껑 슬롯, 아래 탭 없음" if not TFT_HEADER_UP else "아래 탭 → 바닥 슬롯, 위 탭 없음"
    yy = Yi(-TW) + 54
    for j, line in enumerate([f"몸통 {BW:g} × {IH:g} + 걸림 탭 {EAR_W:g} × {EAR_H:g}",
                              f"(옆벽 노치 Z {Z_PLATE_F:g}~{Z_PLATE_B:g}) + {tl}.",
                              "평판이 SD 슬롯 뒷면을 받침 (PCB 뒷면 소자 때문, 클리어런스 0).",
                              f"SD 컷아웃 없음, 핀헤더 홈 위로 열림 (폭 {PIN_SLOT[1] - PIN_SLOT[0]:.1f}, 깊이 {IH - PIN_SLOT[2]:.2f}, 바닥 모서리 R {PIN_WIN_H / 2:g}).",
                              f"홈 깊이 = 핀 줄 ↔ 위 끝 + 내려가는 거리 {PLATE_DROP:g} + 여유 {PIN_SLOT_CLR:g} (걸림 탭을 옆벽 위 끝에 걸쳐 당긴 뒤 내림).",
                              f"인서트 구멍 Ø{INS_HOLE:g} × {len(PLATE_HOLES)} (아래만, 위 2곳은 홈과 겹쳐 뺌), 인서트는 지금 안 박음.",
                              f"볼트로 바꾸면 M3 × {INS_L:g} 인서트 (앞 돌출 {TFT_SPACER:.1f}, 포맥스 {INS_GRIP:g}를 묾) — 머리 자리 1뿐 → 접시머리.",
                              f"점선 = 보강판 {DBL_T:g}T {DBL_W:g} × {DBL_W:g} ×{len(PLATE_HOLES)} (뒤에 접착, 아래만, ~~4장~~).",
                              "~~TFT는 M3 × 6 볼트 → 인서트 (에폭시)~~ (2026-12-12 전).",
                              f"TFT는 앞벽 안쪽에 양면 테이프 → 지지판: 걸림 탭을 옆벽 위 끝에 걸침 → 앞으로 당김 → {PLATE_DROP:g} 내림."]):
        sv.text(ix0 - 20, yy + j * 16, line, 11, "#555")

    # ---------- J. 깊이 쌓기 표
    jx, jy = 1000, 1440 + DY2
    sv.text(jx, jy - 20, "J. 깊이 쌓기 (Z, 앞벽 안쪽 = 0)", 16, weight=700)
    cols = (0, 280, 350, 420)
    sv.rect(jx - 8, jy - 4, 860, 24, "#eceff1", "none")
    for c, hdr in zip(cols, ("구간", "두께", "끝 Z", "메모")):
        sv.text(jx + c, jy + 12, hdr, 12, "#263238", 700)
    z = 0.0
    for i, (name, t, zend, memo) in enumerate(DEPTH):
        y = jy + 40 + i * 22
        zz = zend if zend is not None else None
        sv.text(jx + cols[0], y, name, 12)
        sv.text(jx + cols[1], y, f"{t:.2f}".rstrip("0").rstrip("."), 12, "#0d47a1", 700)
        sv.text(jx + cols[2], y, "" if zz is None else (f"{zz:.1f}" if name != "앞벽" else "−2 ~ 0"), 12, "#0d47a1", 700)
        sv.text(jx + cols[3], y, memo, 11, "#555")
    yt = jy + 40 + len(DEPTH) * 22
    sv.line(jx - 8, yt - 14, jx + 852, yt - 14, "#90a4ae", 1)
    sv.text(jx, yt + 4, f"안쪽 깊이 {ID:.1f} 5), 바깥 깊이 {OD:.1f} 5) (앞벽 포함). 판1 부품 위치별 필요 깊이:", 12, "#263238", 700)
    for i, (lab, zl, zb, h, need) in enumerate(P1_ROWS):
        sv.text(jx + 12, yt + 26 + i * 18, f"· {lab}: 뒤 {zl} {zb:.1f} + {WIRE_CLR:g} + {h:.1f} = {need:.1f}" + (f" > {Z_P1:g} (꽉 낌, 사용자 받아들임)" if lab in ACCEPT_TIGHT else ""), 11, "#333")

    # ---------- F. 판 목록
    ex, ey = 40, 2030 + DY2
    sv.text(ex, ey - 30, f"F. 케이스 판 목록 (포맥스 {TW:g}T) — 본체 = 탭·걸림 탭 뺀 판 (벽은 스탠드 포함), 외곽 = 탭·걸림 탭까지 둘러싼 자를 크기 (배치도 숫자). 2026-12-05 사용자: 두 크기를 이름으로 나눔", 16, weight=700)
    _bb = {}
    for _n, _out, _h, _w in sheet_pieces():
        _fo = path_flat(_out)
        _a = [p[0] for p in _fo]; _b = [p[1] for p in _fo]
        _bb[_n] = (max(_a) - min(_a), max(_b) - min(_b))
    _key = {"옆벽 (왼)": "옆벽 왼 (USB)", "옆벽 (오른)": "옆벽 오른", "Z판 ×3": "판1"}
    rows = [
        ("바닥", f"{IW:g} × {ID:.1f}", f"옆벽 사이 (탭 포함 {OW:g} × {ID + TW:.1f}): 탭 옆 {len(FJ_FLOOR_SIDE)} × 2 → 옆벽 구멍, 앞 {len(FJ_FLOOR_FRONT)} → 앞벽. 슬롯 {len(FLOOR_SLOTS)} (가운데), 통기구 {len(VENT_X)}. 평평 (스탠드는 벽에)"),
        ("뚜껑", f"{OW:g} × {OD:.1f}", f"노치 앞 {len(FJ_FRONT_LID)}·옆 {len(FJ_SIDE_LID)} × 2 (벽 탭이 들어옴, 위로 빠짐). 슬롯 {len(LID_SLOTS)} (관통, 가운데), 통기구 {len(VENT_X)}, 터치펜 구멍 Ø{PEN_HOLE:g} × {len(PEN_SPOTS)} (앞쪽 양옆)"),
        ("앞벽", f"{OW:g} × {IH + TW + FOOT_H:g}", f"위 탭 {len(FJ_FRONT_LID)}, 옆 노치 {len(FJ_SIDE_FRONT)} × 2, 아래 노치 {len(FJ_FLOOR_FRONT)}. 바닥 아래 스탠드 {FOOT_H:g} ({FOOT_NAME} 컷아웃). TFT 개구부 {ah + 2 * TFT_WIN_M:.2f} × {aw + 2 * TFT_WIN_M:.2f} 2) (볼트 구멍 없음)"),
        ("옆벽 (왼)", f"{ID:.1f} × {IH + TW + FOOT_H:g}", f"앞 탭 {len(FJ_SIDE_FRONT)}, 위 탭 {len(FJ_SIDE_LID)}, 바닥 탭 구멍 {len(SIDE_MORTISES)}. 스탠드 {FOOT_H:g} (평평), 위 노치 {len(SLOTS)} (깊이 {EAR_H:g}, 판1+2 {EAR_H_P12:g}), USB-C 구멍 {ut:g} × {uw:g} 3)"),
        ("옆벽 (오른)", f"{ID:.1f} × {IH + TW + FOOT_H:g}", f"왼쪽과 같은 톱니·구멍. 스탠드 {FOOT_H:g} (평평), 위 노치 {len(SLOTS)} (깊이 {EAR_H:g}, 판1+2 {EAR_H_P12:g})"),
        ("뒷벽", "없음", "판 3이 뒷면"),
        ("TFT 지지판", f"{BW:g} × {IH:g}", f"감압식 터치 받침 (SD 슬롯 뒷면). 걸림 탭 + " + ("아래" if TFT_HEADER_UP else "위") + f" 탭, 핀헤더 홈 위로 열림 (깊이 {IH - PIN_SLOT[2]:.1f}: 걸림 탭을 옆벽 위 끝에 걸쳐 앞으로 당긴 뒤 {PLATE_DROP:g} 내림), 인서트 구멍 Ø{INS_HOLE:g} × {len(PLATE_HOLES)} 아래 (인서트는 지금 안 박음, 볼트로 바꿀 여지), 뒤에 보강판 {DBL_T:g}T {DBL_W:g} × {DBL_W:g} × {len(PLATE_HOLES)}"),
        ("Z판 ×3", f"{BW:g} × {IH:g}", f"본체 + 걸림 탭 + 탭. 판1 컷아웃 없음, 판3 개구부 {len(WINDOWS)}종 (보드 고정 구멍 없음, 테이프)"),
    ]
    sv.text(ex + 110, ey - 8, "본체", 11, "#0d47a1", 700)
    sv.text(ex + 210, ey - 8, "외곽", 11, "#455a64", 700)
    for i, (a, b, c_) in enumerate(rows):
        y = ey + 8 + i * 26
        _o = _bb.get(_key.get(a, a))
        sv.text(ex, y, a, 13, "#222", 700)
        sv.text(ex + 110, y, b, 13, "#0d47a1", 700)
        sv.text(ex + 210, y, f"{_o[0]:.1f} × {_o[1]:.1f}" if _o else "—", 13, "#455a64", 400)
        sv.text(ex + 320, y, c_, 11, "#555")

    # ---------- K. 겹침 검사
    kx, ky = 900, 2030 + DY2
    sv.text(kx, ky - 30, f"K. 겹침 검사 (생성기가 계산) — 경고 {len(WARN)}건", 16, "#c62828" if WARN else "#2e7d32", 700)
    lines = [("⚠ " + w, "#c62828") for w in WARN] + [("· " + o, "#333") for o in OKS if not o.startswith("판1 ")]
    for i, (s, c_) in enumerate(lines):
        sv.text(kx, ky + i * 18, s, 11, c_)
    yk = ky + len(lines) * 18 + 10

    # ---------- 메모
    ny = max(ey + 8 + len(rows) * 26, yk) + 30
    notes = [
        ("확인할 것", True),
        (f"· 높이는 걸림 탭(노치 바닥) 한 곳만. 탭 끝 = 바깥면 (들임 {TONGUE_RECESS:g}). 클리어런스: 옆벽 {CLR_SIDE:g}, 슬롯·노치 두께 방향 0 (2026-12-12 보정 규칙, ~~0.1/쪽~~). 인서트 구멍은 시험 조각 A 인서트 구멍 실측 후", False),
        (f"· USB-C 구멍: 일반 플러그 몸통 {PLUG_W:g} × {PLUG_T:g} 3) + 0.2/쪽. 앵글 케이블 사면 몸통 실측 후 고침. 리셉터클 높이·PCB 두께 3) → 중심 Z", False),
        ("· TFT: 핀헤더 " + ("위 (180° 장착, 2026-12-04 유지)" if TFT_HEADER_UP else "아래 (정방향)") + " = 생성기 TFT_HEADER_UP 하나로 바꿈. 보이는 영역 2)·액정 가운데 3), 두께 8.5 = 액정 3.5 + PCB·SD 5 (실측, PCB 1.6 3)), "
         "지지판은 SD 슬롯 윗면을 받침 (PCB 뒷면 소자 < SD 높이 3)). TFT는 볼트 대신 양면 테이프로 앞벽에 (2026-12-12). 인서트 구멍·보강판은 남겨 둠 (볼트로 바꿀 여지, 머리 자리 1.0뿐), ~~M3 볼트 + 인서트~~", False),
        (f"· TFT 선: 핀헤더를 뽑고 연선 직접 납땜 (2026-12-26 사용자: 점퍼 선이 뻣뻣해 장력으로 땜이 떨어짐, ~~듀폰 점퍼~~) → PCB 뒷면에 천 테이프로 고정 → 지지판 홈 → 격벽 왼쪽 통로 → 판1에 천 테이프로 고정 → " +
         ("판1 앞면을 따라 아래 NodeMCU로 (여유 길이: 지지판·패널 어셈블리를 따로 뺄 수 있게). " if TFT_HEADER_UP else "판1 NodeMCU 아래 핀 줄 (바로 뒤). ") +
         f"두 고정 사이 {TFT_FREE:g}, 판1 부품 윗면과 최소 클리어런스 {WIRE_CLR:g}", False),
        (f"· 레인: 25핀 브레드보드 (2026-12-27 실물, ~~눕힌 6핀 암 핀헤더 5단 + PCB 띠~~), HW-764 세움 (폭 8.3 실측, 핀 가운데 3)), 470µF {CAP_D:g} × {CAP_LEN:g} 실측, 모듈 바로 위. ZE07은 아랫면 쇠 막대 {ZE_EL_H:g}만큼 떠서 안 자른 핀 {ZE_PIN_L:g} 5)이 판2에 {ZE_PIN_IN:g} 박힘 (막대 자리 = 사진에서 잼 2), 실측 전), 선은 캔 쪽 핀 땜 자리 납땜", False),
        ("· SEN68 커넥터 길이 방향 위치 = 2026-12-26 사용자 사진으로 확인 (~~거울로 그림~~). 플러그는 몸체 안 → 케이블이 Ø6 쪽 긴 변 옆으로 꺾일 클리어런스만 확인. 방향은 SEN_FLIP 하나로", False),
        (f"· 고정 (2026-12-05 사용자): 앞벽·옆벽·바닥 = 핑거 조인트 + 포맥스 접착제 (~~접착 여부 미정~~), 뚜껑·Z패널 어셈블리·TFT 지지판 = 끼움 (뺄 수 있음, 뚜껑은 뒤가 열려 밀어 올림). 끼움은 시험 조각 실측으로 정한 보정 규칙 (2026-12-12). A·B·C 단면은 톱니 생략", False),
        (f"· 제작성 (2026-12-05): 공구 지름 TOOL_D {TOOL_D:g} ({TOOL_NOTE}) 하나에서 판 간격·도그본 R {DOGBONE_R:g}. 도그본은 자를 선(case-sheet-layout.svg·.dxf)에만, 이 조립도는 생략. "
         f"살 최소 {MIN_RIB:g} (케이스 판 가장자리 {MIN_EDGE:g}), 실제 공구 Ø{TOOL_REAL:g}로 검사", False),
        (f"· 보정 규칙 (2026-12-12, 시험 조각 실측): 판 한 장 홈·노치 자를 선 {cut_w(TW_REAL):g} (공구 한 번 → 실제 {TOOL_REAL:g}, 클리어런스 0), 두 장 {cut_w(2 * TW_REAL):g} (→ {2 * TW_REAL:g}), "
         f"판 끝이 앉는 닫힌 홈 끝·걸림 탭 노치 바닥 {SEAT_OVER:g} 더 깎음 (도그본 대신), 받는 노치 길이·TFT 개구부 = 원하는 실제 − {POCKET_GROW:g}. 이 그림의 슬롯·노치는 실제 모양. {LONG_SCALE_NOTE}", False),
    ]
    sv.rect(28, ny - 22, 1840, len(notes) * 24 + 16, "#fff8e1", "#ffb300", 1.5, 8, 'stroke-dasharray="8 5"')
    for i, (s, b) in enumerate(notes):
        sv.text(40, ny + i * 24, s, 13 if b else 12, "#c62828" if b else "#222", 700 if b else 400)
    sv.h = int(ny + len(notes) * 24 + 20)
    sv.save("case-fold-assembly.svg")


# ================================================================ (3) 포맥스 한 장 배치 (200 × 300)
# 2026-12-04 사용자 승인: 케이스 판 + Z판 3 + TFT 받침판을 포맥스 한 장(200 × 300)에서 자름 (2026-12-09 3T, ~~2T~~). 판 결 없음 → 방향 자유.
# 외곽선은 E·G·H·Z판·받침판 그림과 같은 실제 윤곽(톱니·귀·혀·노치·구멍·창·통기구).
# 2026-12-05 제작성: 자를 선(이 배치도·DXF)에만 끼움 안쪽 모서리 도그본 (반지름 DOGBONE_R = TOOL_D / 2), 받침판 핀헤더 창은 장원형,
# TFT 받침판 덧판 (아래 2곳, ~~4장~~)도 이 판에서 자름. 조립도(A~I)·펼친 판 그림은 도그본 생략 (간단히). DXF docs/draft/v2/case-sheet-layout.dxf (R12, mm)
SHEET_W, SHEET_H = 200.0, 300.0
# 2026-12-13 사용자 "혹시 부품 간 간격은 3mm 정도가 될까? 도면 상, 엔드밀 직경을 고려하면 3mm 이상은 되어야할 것 같은데" → "3.5 (여유 0.5)":
# 실제 공구 Ø3.0 + 0.5 → 업체가 공구 반지름을 명목 1.35든 실제 1.5든 옆 조각을 안 건드림. 원판 가장자리 간격도 같은 값
SHEET_GAP = round(TOOL_REAL + 0.5, 3)   # 3.5. ~~TOOL_D 2.7~~ (이전: 판 사이·가장자리 간격 = 엔드밀 지름 (2026-12-04 사용자 "타이트하게 붙여서 가공"). ~~따로 2.0~~ → 2026-12-05 TOOL_D에서)


def _rect_pts(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


def _area(pts):
    return abs(sum(pts[i][0] * pts[i - 1][1] - pts[i - 1][0] * pts[i][1] for i in range(len(pts)))) / 2


def _P(pts):
    return [(x, y, None) for x, y in pts]


CASE_PIECES = ("앞벽", "옆벽 왼 (USB)", "옆벽 오른", "바닥", "뚜껑")


def sheet_pieces():
    """(이름, 바깥 path, 구멍 [("p", path) | ("c", cx, cy, r)], 자르는 폭 검사용 [(이름, 폭)]) — 판 자체 좌표 (b 위 방향).
    도그본 = 끼움 안쪽 모서리 (톱니 뿌리·벽 노치·Z판·지지판 탭 뿌리·걸림 탭 아래). 판 끝이 앉는 걸림 탭 노치 바닥·바닥 탭 구멍·바닥·뚜껑 슬롯은
    도그본 대신 SEAT_OVER 더 깎음 (2026-12-12 보정 규칙 3).
    통기구·개구부·USB 구멍·테이프 힌지·선 컷아웃은 끼우는 판이 없어 그대로 (공구 반지름만큼 둥근 모서리)."""
    DOGBONES.clear()
    aw, ah = TFT_GLASS   # 2026-12-12: 창 기준 = 화면 유리 (~~보이는 영역 TFT_ACTIVE~~)
    acx, acy = TFT_X0 + TFT_W / 2, LCD_C[1]
    uw, ut = USB_HOLE
    vents = [("p", _P(_rect_pts(vx - VENT_W / 2, za, vx + VENT_W / 2, zb))) for za, zb in VENT_ZS for vx in VENT_X]
    vent_w = [("통기구", VENT_W)]

    def slot_rect(za, zb):   # 2026-12-12 보정 규칙: 폭 cut_span, 양 끝 seat_span (한 장 = 판 끝 모서리 살짝 눌림, 두 장 = 도그본 2026-12-13)
        z0, z1 = cut_span(za, zb)
        x0, x1 = seat_span(TOP_TX[0], TOP_TX[1], z1 - z0)
        return _rect_pts(x0, z0, x1, z1)

    def slots(sl, tag):
        return [("p", dogbone_path(slot_rect(za, zb), hole=True, tag=f"{tag} 슬롯 {n}") if seat_db(cut_w(zb - za)) else _P(slot_rect(za, zb)))
                for n, za, zb in sl]

    def slot_w(sl):
        return [(f"슬롯 {n}", cut_w(zb - za)) for n, za, zb in sl]

    side = side_wall_outline()
    mort = [_rect_pts(z0, y0, z1, y1) for z0, z1, y0, y1 in SIDE_MORTISES]
    wm = TFT_WIN_M - FIT_LEN   # 창 자를 선: 원하는 실제(+TFT_WIN_M/쪽)보다 한쪽 0.2 작게 (규칙 4)
    win = _rect_pts(acx - ah / 2 - wm, acy - aw / 2 - wm, acx + ah / 2 + wm, acy + aw / 2 + wm)
    ua = USB_CUT_ADD / 2   # 실제 크기 유지 (2026-12-13)
    usb = _rect_pts(USB_Z - ut / 2 - ua, USB_Y - uw / 2 - ua, USB_Z + ut / 2 + ua, USB_Y + uw / 2 + ua)
    notch_w = [(f"옆벽 걸림 탭 노치 {n}", cut_w(z1 - z0)) for n, z0, z1 in SLOTS]
    ear_skip = lambda z, y: abs(y - (IH - EAR_CUT)) < 1e-6   # 한 장 귀 노치 바닥: 도그본 대신 SEAT_OVER (규칙 3). 판1+2 노치 바닥은 도그본 (2026-12-13)
    mort_w = [("옆벽 바닥 탭 구멍", min(z1 - z0, y1 - y0)) for z0, z1, y0, y1 in SIDE_MORTISES]
    pcs = [
        ("앞벽", dogbone_path(front_wall_outline(), tag="앞벽"), [("p", _P(win))], [("TFT 개구부", min(ah, aw) + 2 * wm)]),
        ("옆벽 왼 (USB)", dogbone_path(side, skip=ear_skip, tag="옆벽 왼"),
         [("p", _P(m)) for m in mort] + [("p", _P(usb))], notch_w + mort_w + [("USB 구멍", min(uw, ut))]),
        ("옆벽 오른", dogbone_path([(-z, y) for z, y in side], skip=ear_skip, tag="옆벽 오른"),
         [("p", _P([(-z, y) for z, y in m])) for m in mort], notch_w + mort_w),
    ]
    reliefs = {"판1": (False, True), "판2": (True, False), "판3": (False, False)}
    _nt = P12_NOTCH and (P12_NOTCH[0] - CLR_SIDE, P12_NOTCH[1] - CLR_SIDE, PH - to_v(P12_NOTCH[2]))
    relief_skip = lambda x, y: (abs(x - (BW - HOLE_W)) < 1e-6 or abs(x - HOLE_W) < 1e-6      # 경첩·선 따냄 모서리 (끼우는 판 없음)
                                 or abs(x - (BW - EDGE_REC)) < 1e-6 or abs(x - EDGE_REC) < 1e-6   # 경첩 2 옆면 들임 모서리 (2026-12-12)
                                 or (_nt and abs(y - _nt[2]) < 1e-6 and min(abs(x - _nt[0]), abs(x - _nt[1])) < 1e-6))   # 위 따냄 바닥 (점퍼 안 B)
    for k, nm in (("P1", "판1"), ("P2", "판2"), ("P3", "판3")):
        out = [(u, PH - v) for u, v in panel_outline(0.0, 0.0, 1.0, reliefs[nm], rec=RECS[nm], top=PANEL_TOP[nm])]
        holes, wl = [], [("탭·걸림 탭", min(TONGUE_L, EAR_H))]
        if nm == "판1":   # 격벽 아래 탭 슬롯 (닫힘) + 위 홈 (2026-12-13)
            for sy0, sy1 in (WALL_SLOT_B, WALL_SLOT_T):
                holes.append(("p", _P(_rect_pts(WALL_SLOT_X[0], PH - to_v(sy0), WALL_SLOT_X[1], PH - to_v(sy1)))))
            wl.append(("격벽 탭 슬롯", WALL_SLOT_X[1] - WALL_SLOT_X[0]))
        if any(reliefs[nm]):
            wl.append(("테이프 힌지·선 컷아웃 입구", HOLE_L))
            wl.append(("테이프 힌지 1 아래 컷아웃 입구", HOLE_B_Y[1] - HOLE_B_Y[0]))
        if k == "P3":
            for w in WINDOWS:
                if w[0] == "c":
                    holes.append(("c", to_u("P3", w[1], w[1])[0], PH - to_v(w[2]), w[3] / 2))
                    wl.append((w[4], w[3]))
                else:
                    u0, u1 = to_u("P3", w[1], w[2])
                    holes.append(("p", _P(_rect_pts(u0, PH - to_v(w[3]), u1, PH - to_v(w[4])))))
                    wl.append((w[5], min(w[2] - w[1], w[4] - w[3])))
        pcs.append((nm, dogbone_path(out, skip=relief_skip, tag=nm), holes, wl))
    pcs.append(("TFT 지지판", dogbone_path(plate_outline(), skip=lambda x, y: abs(y - PIN_SLOT[2]) < 1e-6, tag="TFT 지지판"),   # 핀헤더 홈 바닥 모서리: 끼우는 것 없음
                [("c", hx, hy, INS_HOLE / 2) for hx, hy in PLATE_HOLES] + [("c", *TEST_HOLE)],
                [("핀헤더 개구부", PIN_WIN_H), ("인서트 구멍", INS_HOLE)]))
    pcs += [("바닥", dogbone_path(floor_outline(), tag="바닥"), vents + slots(FLOOR_SLOTS, "바닥"), vent_w + slot_w(FLOOR_SLOTS)),
            ("뚜껑", dogbone_path(lid_outline(), tag="뚜껑"), vents + slots(LID_SLOTS, "뚜껑") + [("c", *p_, PEN_CUT / 2) for _s, p_ in PEN_SPOTS],
             vent_w + slot_w(LID_SLOTS) + [("터치펜 구멍", PEN_CUT)])]
    return pcs


# ================================================================ 테이프 힌지 지그 4개 (2026-12-13 사용자, PM과 그림으로 확정)
# 사용자 "판1/2 를 옆으로 나란히 두고, 테잎을 바른 다음에, 지그 판을 떼어낼거야" / "폈을 때에도 테입길이가 만족되도록 지그를 맞춰주면" /
# "기준이 되는 지점이 있어야" / "테잎과 겹쳐도 되" / "J1 폭은 … 펼쳤을 때 걸림 탭이 맞닿으면 되고, 접을 때 판의 등이 딱 붙으면 되" /
# 아래 지그 "판의 모서리에 걸쳐지기만 하면 되. 폭도 좀 줄여줘".
# 판1·판2·판3 부품면 위로 펼침 (판1–힌지1–판2–힌지2–판3). 펼친 간격 = 접었을 때 테이프가 건너는 길이: 힌지1 = 2 × TP (산접기, 걸림 탭 3 + 3 맞닿음),
# 힌지2 = GAP2 (골접기). 지그 좌표: x = 왼쪽 판 (실제) 옆면에서 오른쪽으로, y = 케이스 Y (위 +).
# 크기 (지그 바깥선은 보정 없음 → 실제 한쪽 −OUT_SHRINK, 판도 같음 → 판 컷아웃 실제는 한쪽 +OUT_SHRINK):
#   기준면 (간격 폭·걸림 탭 아래·판 아래 끝) = 실제가 판 실제 면과 맞게 자를 선 +OUT_SHRINK 바깥,
#   컷아웃에 들어가는 면 = 판 컷아웃 실제보다 한쪽 JIG_CLR 작게 (손으로 빼냄)
JIG_G1, JIG_G2 = 2 * TP, GAP2   # 펼친 간격 = 테이프가 건너는 길이
JIG_CLR = 0.1
# J1-위 (2026-12-13 사용자 "J1 의 테이프 힌지 아랫쪽으로 조금 더 나오게 해달라 한건데" → 그림 확인 "좋았어 이렇게 가자.!"):
# 날개 = 선 컷아웃을 위아래 끝까지, 몸통 (틈 폭)은 컷아웃 아래 끝보다 JIG_BODY_DN 더 내려 컷아웃 아래 판1·판2 볼록 모서리가 몸통 양옆에 끼움.
# 날개 바깥 네 모서리 JIG_CHAMF × 45° 따냄 (선 컷아웃 안쪽 모서리는 도그본 없이 실제 R 1.5로 둥긂: 대각선 0.62 들어옴 → 다리 ≥ 0.88),
# 몸통 ↔ 날개 안쪽 모서리 4곳 도그본 (판 꼭지가 끝까지). 걸림 탭 아래 모서리 (판 쪽 오목)는 판에 도그본이 있어 지그 모서리 그대로
JIG_BODY_DN = 4.0
JIG_CHAMF = 1.5
JIG_UP2_Y = (69.0, 80.0)        # J2-위 아래 끝·가운데 위 끝 (안 닿는 면)
JIG_BAR_H, JIG_POST_H = 3.0, 4.0   # 아래 지그: 막대 높이 (판 아래 끝 밑), 기둥 높이 (컷아웃·틈 안)
JIG_BAR_OVER = (3.0, 4.0)       # 아래 막대가 컷아웃·판 옆면 밖으로 판 아래 끝에 걸치는 길이 (J1, J2)


def jig_pieces():
    """테이프 힌지 지그 4개 [(이름, path, 구멍, 폭 검사)] — 지그 좌표 (x = 왼쪽 판 옆면, y = 케이스 Y)."""
    o, c = OUT_SHRINK, JIG_CLR
    g1, g2 = JIG_G1, JIG_G2
    ear12, ear3 = IH - EAR_H_P12 + 2 * o, IH - EAR_H + 2 * o   # 걸림 탭 아래 (판 실제 +o) → 자를 선 +o
    a0, a1 = -HOLE_W + c - o, g1 + HOLE_W - c + o              # 컷아웃 바닥 사이 (실제 한쪽 −JIG_CLR)
    w0, w1 = HOLE_Y[0] - o + c - o, HOLE_Y[1] + o - c + o      # 선 컷아웃 위·아래 (실제 한쪽 −JIG_CLR)
    yb, ch = HOLE_Y[0] - JIG_BODY_DN, JIG_CHAMF                # 몸통 아래 끝 (안 닿음), 날개 바깥 모서리 따냄
    bt = 2 * o                                                 # 판 아래 끝 (실제 +o) → 막대 윗면 자를 선
    s1, s2 = EAR_W + c - o, g2 - EAR_W - c + o                 # J2-위 계단 (걸림 탭 끝에서 JIG_CLR)
    b1, b2 = HOLE_W + JIG_BAR_OVER[0], JIG_BAR_OVER[1]
    y0, y1 = JIG_UP2_Y
    shapes = {
        "지그 J1-위": [(-o, yb), (g1 + o, yb), (g1 + o, w0), (a1 - ch, w0), (a1, w0 + ch), (a1, w1 - ch), (a1 - ch, w1), (g1 + o, w1),
                      (g1 + o, ear12), (-o, ear12), (-o, w1), (a0 + ch, w1), (a0, w1 - ch), (a0, w0 + ch), (a0 + ch, w0), (-o, w0)],
        "지그 J2-위": [(-o, y0), (g2 + o, y0), (g2 + o, ear3), (s2, ear3), (s2, y1), (s1, y1), (s1, ear12), (-o, ear12)],
        "지그 J1-아래": [(-b1, bt - JIG_BAR_H), (g1 + b1, bt - JIG_BAR_H), (g1 + b1, bt), (a1, bt), (a1, bt + JIG_POST_H), (a0, bt + JIG_POST_H), (a0, bt), (-b1, bt)],
        "지그 J2-아래": [(-b2, bt - JIG_BAR_H), (g2 + b2, bt - JIG_BAR_H), (g2 + b2, bt), (g2 + o, bt), (g2 + o, bt + JIG_POST_H), (-o, bt + JIG_POST_H), (-o, bt), (-b2, bt)],
    }
    return [(n, dogbone_path(pts, tag=n), [], [(n, min(g1 + 2 * o, JIG_BAR_H))]) for n, pts in shapes.items()]


def doubler_pieces():
    """보강판 (인서트 아래 2곳, ~~4장~~) (정면 X, Y 그대로, 앞에서 봄 = 지지판 뒤에 붙일 때 뒤에서 보면 거울)."""
    names = {(False, False): "보강판 왼아래", (True, False): "보강판 오른아래", (False, True): "보강판 왼위", (True, True): "보강판 오른위"}
    out = []
    for path, (hx, hy, r) in plate_doublers():
        out.append((names[(hx > IW / 2, hy > IH / 2)], path, [("c", hx, hy, r)], [("인서트 구멍", 2 * r)]))
    return out


# 배치 (2026-12-04 사용자): 판을 눕혀 판 높이를 시트 200 방향으로 (간격 SHEET_GAP). 2026-12-09 3T부터 아래 SHEET_COLS + SHEET_BAND.
# 줄 높이 = 판 폭 55, 줄을 300 방향으로 쌓음. 사용자 "옆벽 왼 과 판 3을 서로 교체, 바닥을 뚜껑과 같이 옆에" →
# 줄1 앞벽 + 판3, 줄2 옆벽 둘, 줄3 판1 + 판2, 줄4 받침판, 줄5 바닥 + 뚜껑 → 남는 곳이 오른쪽 아래 한 덩어리로 모임.
# ~~줄1 앞벽 + 판3 / 줄2 옆벽 오른 + 판2 / 줄3 판1 + 옆벽 왼 / 줄4 받침판 / 줄5 바닥 + 뚜껑~~ (2026-12-05) →
# 2026-12-09 3T: 판이 커져 줄 방식은 300을 넘음 (약 317) → 위쪽 두 열 (눕힘) + 아래 띠 (세움):
# 왼쪽 열 앞벽·옆벽 오른·옆벽 왼 (폭 99), 오른쪽 열 판3·판2·판1 (폭 91.6), 아래 띠 받침판·바닥·뚜껑을 세워 한 줄 (폭 57씩).
SHEET_COLS = [("앞벽", "옆벽 오른", "옆벽 왼 (USB)"), ("판3", "판2", "판1")]   # 눕힘 (판 높이 → 시트 X)
SHEET_BAND = ("TFT 지지판", "바닥", "뚜껑")                                      # 세움 (정면 그대로)
SHEET_ROWS = SHEET_COLS + [SHEET_BAND]   # 안내 글용
SHEET_ORDER = [n for r in SHEET_ROWS for n in r]
SHEET_FLIP = {"판2", "앞벽"}   # 180° 돌려 놓는 판 (2026-12-12 사용자 "판 2 반전 배치"; 앞벽은 발 8로 오른쪽 끝을 넘어 발 따냄이 판3 혀를 받게 돌림)


def _flat_holes(holes):
    return [path_flat(h[1]) if h[0] == "p" else (h[1], h[2], h[3]) for h in holes]


def sheet_label_xy(n, holes, bb, scale=1.0, margin=3.0, strict=False, outline=None):
    """판 이름(2줄, 약 15 × 7.5) 자리: 가운데에서 가까운 순으로 구멍·개구부 사각과 안 겹치는 곳.
    scale = 글자 크기 비율, strict = 자리 없으면 None (DXF가 더 작은 글자로 다시 찾음).
    outline = 바깥선 경로: 주면 글자 사각이 바깥선 안에 있고 바깥선에서 margin 떨어진 곳만 (2026-12-12 PM: 앞벽 이름이 스탠드 사다리꼴 컷아웃에 겹침)."""
    ol = path_flat(outline) if outline else None
    x0, y0, x1, y1 = bb
    hw, hh = max(len(n) * 1.9, 7.5) * scale, 4.2 * scale
    boxes = []
    for h in holes:
        if h[0] == "p":
            pts = path_flat(h[1])
            xs, ys = [q[0] for q in pts], [q[1] for q in pts]
            boxes.append((min(xs), min(ys), max(xs), max(ys)))
        else:
            boxes.append((h[1] - h[3], h[2] - h[3], h[1] + h[3], h[2] + h[3]))
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    cands = sorted(((cx + dx, cy + dy) for dx in range(-40, 41, 2) for dy in range(-20, 21, 2)),
                   key=lambda c: (c[0] - cx) ** 2 + (c[1] - cy) ** 2)
    for lx, ly in cands:
        r = (lx - hw, ly - hh - 1.0, lx + hw, ly + hh)
        if r[0] < x0 + margin or r[2] > x1 - margin or r[1] < y0 + margin or r[3] > y1 - margin:
            continue
        if ol:
            m = margin
            samp = [(r[0] - m + (r[2] - r[0] + 2 * m) * i / 6, r[1] - m + (r[3] - r[1] + 2 * m) * j / 4) for i in range(7) for j in range(5)]
            if not all(_inside(q, ol) for q in samp) or any(r[0] - m < q[0] < r[2] + m and r[1] - m < q[1] < r[3] + m for q in ol):
                continue
        if not any(r[0] < b[2] + 0.5 and b[0] - 0.5 < r[2] and r[1] < b[3] + 0.5 and b[1] - 0.5 < r[3] for b in boxes):
            return lx, ly - 1.0
    return None if strict else (cx, cy)


def _place(n, o, h, x, y, rot, flip=False):
    """판 자체 좌표 → 시트 (x, y = 왼쪽 위). rot = True: 시계 방향 90° 돌림 (판 높이 b → 시트 x), False: 그대로 (정면 그림 → 시트, 위아래만 화면식).
    flip = True (rot와 함께): 180° 더 돌림 (판2, 2026-12-12 사용자: 걸림 탭이 판3·판1 걸림 탭과 엇갈려 열이 짧아짐)."""
    fo = path_flat(o)
    a0, a1 = min(p[0] for p in fo), max(p[0] for p in fo)
    b0, b1 = min(p[1] for p in fo), max(p[1] for p in fo)
    if rot and flip:
        tf = lambda a, b: (x + b1 - b, y + a1 - a)
        bb = (x, y, x + b1 - b0, y + a1 - a0)
    elif rot:
        tf = lambda a, b: (x + b - b0, y + a - a0)
        bb = (x, y, x + b1 - b0, y + a1 - a0)
    else:
        tf = lambda a, b: (x + a - a0, y + b1 - b)
        bb = (x, y, x + a1 - a0, y + b1 - b0)
    hh = [("p", path_xf(g[1], tf, True)) if g[0] == "p" else ("c", *tf(g[1], g[2]), g[3]) for g in h]
    return (n, path_xf(o, tf, True), hh, bb)


def sheet_layout():
    pcs = {n: (o, h) for n, o, h, _w in sheet_pieces()}
    placed, x = [], SHEET_GAP

    for ci, col in enumerate(SHEET_COLS):   # 열: 위에서 아래로, 눕힘. 위 판 바깥선에 닿을 때까지 끌어올림 (귀·혀가 엇갈리는 만큼)
        out = []
        for n in col:
            y = _drop_y(placed + out, n, pcs[n], x, True, n in SHEET_FLIP)
            p = _place(n, *pcs[n], x, y, True, n in SHEET_FLIP)
            if ci:   # 2026-12-12 발 8 (벽 +1, 오른쪽 끝 0.1 넘음): 둘째 열 조각마다 앞 열 쪽으로 붙임 (판3 혀 → 앞벽 발 따냄), 같은 y에서 간격 지키는 데까지
                from shapely.geometry import Polygon
                others = [Polygon(path_flat(q[1], 1.0)).buffer(SHEET_GAP - 1e-6, join_style=2) for q in placed + out]
                for k in range(1, 31):
                    t = _place(n, *pcs[n], round(x - 0.1 * k, 2), y, True, n in SHEET_FLIP)
                    if any(Polygon(path_flat(t[1], 1.0)).intersects(o_) for o_ in others):
                        break
                    p = t
            out.append(p)
        placed += out
        x = max(q[3][2] for q in out) + SHEET_GAP
    x = SHEET_GAP
    for n in SHEET_BAND:     # 아래 띠: 왼쪽에서 오른쪽으로, 세움. 조각마다 위 판들에 닿을 때까지 (2026-12-12: 열 높이가 다르면 따로)
        y = _drop_y(placed, n, pcs[n], x, False, False)
        p = _place(n, *pcs[n], x, y, False)
        placed.append(p)
        x = p[3][2] + SHEET_GAP
    return placed


def _drop_y(placed, n, oh, x, rot, flip):
    """조각을 x에 두고 위에서 내리며 이미 놓인 판 바깥선과 SHEET_GAP 떨어지는 가장 위 y (외곽선 점 거리로 검사, 0.1 단위)."""
    from shapely.geometry import Polygon
    w = _place(n, *oh, 0.0, 0.0, rot, flip)[3][2]
    near = [q for q in placed if q[3][0] < x + w + SHEET_GAP and x - SHEET_GAP < q[3][2]]
    others = [Polygon(path_flat(q[1], 1.0)).buffer(SHEET_GAP - 1e-6, join_style=2) for q in near]
    y = max([SHEET_GAP] + [q[3][3] - 20.0 for q in near])
    while y < SHEET_H:
        poly = Polygon(path_flat(_place(n, *oh, x, y, rot, flip)[1], 1.0))
        if not any(poly.intersects(o) for o in others):
            return round(y, 1)
        y += 0.1
    return y


_FREE_CACHE = {}


def sheet_free_rects(step=0.5):
    """남는 곳 (간격 뺀 실제): 판 외곽 사각을 SHEET_GAP만큼 키운 것을 뺀 빈칸에서 가장 큰 사각부터 차례로 (겹치지 않게)."""
    nx, ny = int(SHEET_W / step), int(SHEET_H / step)
    occ = [[False] * nx for _ in range(ny)]
    lim = min(SHEET_H - SHEET_GAP, USE_LIMIT)   # 2026-12-12 사용자: 작은 조각은 큰 판들이 쓰는 길이 안에만 (원판 사용 길이 줄이기)
    for i in range(ny):
        yc = (i + 0.5) * step
        for k in range(nx):
            xc = (k + 0.5) * step
            if (xc - step / 2 < SHEET_GAP - 1e-9 or yc - step / 2 < SHEET_GAP - 1e-9
                    or xc + step / 2 > SHEET_W - SHEET_GAP + 1e-9 or yc + step / 2 > lim + 1e-9):   # 칸 전체가 간격 안 (2026-12-12)
                occ[i][k] = True
    # 2026-12-13 사용자 "도면 간의 빈틈이 좀 있던데, 여기에 받침을 옮겨서 더 넣으면 되지 않을까?": 외곽 사각 대신 바깥선 (구멍 안은 그대로 막음)
    # 둘레 SHEET_GAP과 닿는 칸만 막음 → 탭·걸림 탭 사이, 계단 옆 빈틈도 씀. ~~외곽 사각 + SHEET_GAP~~
    import numpy as np
    import shapely
    for _n, out_, _h, (x0, y0, x1, y1) in SHEET:
        key = (len(out_), round(x0, 4), round(y0, 4), round(x1, 4), round(y1, 4), round(out_[0][0], 4), round(out_[0][1], 4), round(out_[len(out_) // 2][0], 4))
        cells = _FREE_CACHE.get((key, step))
        if cells is None:   # 조각마다 막는 칸 한 번만 셈 (배치 시험에서 여러 번 부름)
            g = shapely.Polygon(path_flat(out_, 5.0)).buffer(SHEET_GAP - 1e-6, 8)
            i0, i1 = max(0, int((y0 - SHEET_GAP) / step)), min(ny, int((y1 + SHEET_GAP) / step) + 1)
            k0, k1 = max(0, int((x0 - SHEET_GAP) / step)), min(nx, int((x1 + SHEET_GAP) / step) + 1)
            cells = []
            if i0 < i1 and k0 < k1:
                kk, ii = np.meshgrid(np.arange(k0, k1), np.arange(i0, i1))
                hit = shapely.intersects(g, shapely.box(kk * step, ii * step, (kk + 1) * step, (ii + 1) * step))
                cells = list(zip(ii[hit].tolist(), kk[hit].tolist()))
            _FREE_CACHE[(key, step)] = cells
        for i, k in cells:
            occ[i][k] = True
    out = []
    while True:
        best, hgt = (0, None), [0] * nx
        for i in range(ny):
            for k in range(nx):
                hgt[k] = 0 if occ[i][k] else hgt[k] + 1
            st = []
            for k in range(nx + 1):
                hk = hgt[k] if k < nx else 0
                while st and hgt[st[-1]] >= hk:
                    top = st.pop()
                    w = k if not st else k - st[-1] - 1
                    a = hgt[top] * w
                    if a > best[0]:
                        best = (a, (k - w, i - hgt[top] + 1, k, i + 1))
                st.append(k)
        if best[1] is None or best[0] * step * step < 150:   # 받침 조각 12 × 16 = 192도 남김 (~~200~~)
            break
        k0, i0, k1, i1 = best[1]
        out.append((k0 * step, i0 * step, k1 * step, i1 * step))
        for i in range(i0, i1):
            for k in range(k0, k1):
                occ[i][k] = True
    return out


def sheet_check(placed):
    warn, ok = [], []
    out = [n for n, _o, _h, (x0, y0, x1, y1) in placed
           if x0 < SHEET_GAP - 1e-9 or y0 < SHEET_GAP - 1e-9 or x1 > SHEET_W - SHEET_GAP + 1e-9 or y1 > SHEET_H - SHEET_GAP + 1e-9]
    from shapely.geometry import Polygon   # 2026-12-12: 판2 반전·끌어올림으로 외곽 사각이 겹침 → 바깥선끼리 거리
    polys = [Polygon(path_flat(q[1], 3.0)) for q in placed]
    gmin = min(polys[i].distance(polys[j]) for i in range(len(polys)) for j in range(i + 1, len(polys))
               if placed[i][3][0] < placed[j][3][2] + 5 and placed[j][3][0] < placed[i][3][2] + 5
               and placed[i][3][1] < placed[j][3][3] + 5 and placed[j][3][1] < placed[i][3][3] + 5)
    used = sum(_area(path_flat(o, 3.0)) - sum(_area(path_flat(h[1], 3.0)) if h[0] == "p" else math.pi * h[3] ** 2 for h in hs) for _n, o, hs, _b in placed)
    (warn if out else ok).append(f"포맥스 한 장 {SHEET_W:g} × {SHEET_H:g} 배치 ({len(placed)}장 = 판 9 + 보강판 {sum(1 for p in placed if p[0].startswith('보강판'))} + 받침 {sum(1 for p in placed if p[0].startswith('받침'))} + 격벽 {sum(1 for p in placed if p[0].startswith('격벽'))} + 지그 {sum(1 for p in placed if p[0].startswith('지그'))}, 위 두 열 + 아래 띠): " +
                                 (f"시트 밖 {', '.join(out)}" if out else f"모두 들어감, 왼쪽 열 {' + '.join(SHEET_COLS[0])} / 오른쪽 열 {' + '.join(SHEET_COLS[1])} (눕힘) / 아래 띠 {' + '.join(SHEET_BAND)} (세움) + 보강판·격벽·받침 조각은 남는 칸"))
    (warn if gmin < SHEET_GAP - 0.01 else ok).append(f"판끼리 최소 간격 {gmin:.2f} (바깥선끼리, 판2 반전·끌어올림 2026-12-12) ≥ SHEET_GAP {SHEET_GAP:g} (= 실제 공구 Ø{TOOL_REAL:g} + 0.5, 2026-12-13, ~~TOOL_D 2.7~~)")
    return warn, ok, used


SHEET = sheet_layout()
BIG_LIMIT = max(r[3][3] for r in SHEET)   # 큰 판 9장이 쓰는 원판 길이 (아래 끝). 덧판·받침 조각은 이 안에만 (2026-12-12 사용자 "맨 아랫쪽 받침들을 모두 올릴 수")
# 2026-12-13 사용자 "어차피 300 까지 써도 되." (테이프 힌지 지그 4개를 넣자 282 안에서 받침 9 → 4): 작은 조각도 원판 끝까지 (테두리 SHEET_GAP은 그대로)
USE_LIMIT = SHEET_H   # ~~BIG_LIMIT (큰 판이 쓰는 길이 안에만)~~
RISER_TARGET = 11     # SCD41 받침 조각 목표 (필요 RISER_N 4 + 여분, 2026-12-13 C안, ~~2 × RISER_N = 8~~)
# SCD41 받침 조각 (2026-12-05): 큰 남는 칸을 덜 깎게 → 세로로 3장 들어가는 작은 칸에 먼저, 나머지는 가장 큰 칸의 아래 변을 따라 한 줄
def _riser_slots():
    fr = sheet_free_rects()
    col_h = lambda r: int((r[3] - r[1] + SHEET_GAP) // (RISER_L + SHEET_GAP))
    slots = []
    for r in fr[1:]:
        if r[2] - r[0] >= RISER_W and col_h(r) >= 1:
            slots += [(r[0], r[1] + k * (RISER_L + SHEET_GAP)) for k in range(col_h(r))]
            break
    big = fr[0]
    k = 0
    while len(slots) < RISER_N:
        slots.append((big[0] + k * (RISER_W + SHEET_GAP), big[3] - RISER_L))
        k += 1
    return slots[:RISER_N]


# 업체는 자투리를 돌려주지 않음 (2026-12-12 시험 조각 결과) → 필요한 작은 조각은 모두 배치에 넣음.
# ~~RISER_ON_SHEET = False (2026-12-05: 받침은 남는 조각으로 손으로 자름)~~ → 2026-12-12 사용자 "넉넉히": 덧판 뒤 남는 칸에 들어가는 만큼
RISER_ON_SHEET = True
# 덧판 (2026-12-05 사용자 "남는 조각에서 손으로 또는 들어가면 판에", 2026-12-12 사용자: 4 → 2벌 8장): 들어가는 가장 작은 남는 칸 왼쪽 위에
# 4 × 2 (또는 2 × 4) 한 덩어리 → CNC로 구멍까지 정확히. 안 들어가면 2 × 2 두 덩어리
DBL_ON_SHEET = True
DBL_SETS = 2
DBL_BLOCK = None
DBL_BLOCKS = []


def _dbl_named():
    out = []
    for k in range(DBL_SETS):
        for n, o, h, w in doubler_pieces():
            out.append((n + (f" {k + 1}" if DBL_SETS > 1 else ""), o, h, w))
    return out


def _place_grid(items, cols, x0, y0, w, h):
    for j, (n, o, hh, _w) in enumerate(items):
        SHEET.append(_place(n, o, hh, x0 + (j % cols) * (w + SHEET_GAP), y0 + (j // cols) * (h + SHEET_GAP), False))


def _place_dbls():
    if not DBL_ON_SHEET:
        return
    _items = _dbl_named()
    _span = lambda k: k * DBL_W + (k - 1) * SHEET_GAP
    _fr = sheet_free_rects()
    _opts = []
    for cols in (4, 2):
        rows = math.ceil(len(_items) / cols)
        for r in _fr:
            if r[2] - r[0] >= _span(cols) - 1e-9 and r[3] - r[1] >= _span(rows) - 1e-9:
                _opts.append(((r[2] - r[0]) * (r[3] - r[1]), cols, rows, r))
    if _opts:
        _a, cols, rows, r = min(_opts, key=lambda t: t[0])
        _place_grid(_items, cols, r[0], r[1], DBL_W, DBL_W)
        DBL_BLOCKS.append((r[0], r[1], r[0] + _span(cols), r[1] + _span(rows)))
    else:   # 2 × 2 덩어리로 나눠 넣음
        for k in range(0, len(_items), 4):
            _fit = sorted((r for r in sheet_free_rects() if r[2] - r[0] >= _span(2) - 1e-9 and r[3] - r[1] >= _span(2) - 1e-9),
                          key=lambda r: (r[2] - r[0]) * (r[3] - r[1]))
            if not _fit:
                break
            _place_grid(_items[k:k + 4], 2, _fit[0][0], _fit[0][1], DBL_W, DBL_W)
            DBL_BLOCKS.append((_fit[0][0], _fit[0][1], _fit[0][0] + _span(2), _fit[0][1] + _span(2)))


def _fill_risers():
    """SCD41 받침 조각 (RISER_W × RISER_L 사각)을 남는 칸에 들어가는 만큼: 칸마다 두 방향 중 많이 들어가는 쪽으로 격자, 넣을 때마다 남는 칸 다시 셈."""
    k = 0
    while True:
        best = None
        for r in sheet_free_rects():
            W, H = r[2] - r[0], r[3] - r[1]
            for w, h in ((RISER_W, RISER_L), (RISER_L, RISER_W)):
                nc, nr = int((W + SHEET_GAP + 1e-9) // (w + SHEET_GAP)), int((H + SHEET_GAP + 1e-9) // (h + SHEET_GAP))
                if nc * nr and (best is None or nc * nr > best[0]):
                    best = (nc * nr, r, w, h, nc, nr)
        if best is None:
            return k
        _n, r, w, h, nc, nr = best
        for i in range(nr):
            for j in range(nc):
                x, y = r[0] + j * (w + SHEET_GAP), r[1] + i * (h + SHEET_GAP)
                k += 1
                SHEET.append((f"받침{k}", _P(_rect_pts(x, y, x + w, y + h)), [], (x, y, x + w, y + h)))


def _wall_cands():
    """격벽 조각이 들어가는 자리 후보 (남는 칸마다 네 귀퉁이 × 두 방향): [(x, y, w, h)]."""
    out = []
    for r in sheet_free_rects():
        W, H = r[2] - r[0], r[3] - r[1]
        for w, h in ((WALL_LEN, WALL_H + TP), (WALL_H + TP, WALL_LEN)):   # 탭 TP 포함 (2026-12-13)
            if W >= w - 1e-9 and H >= h - 1e-9:
                out += [(x, y, w, h) for x in {r[0], r[2] - w} for y in {r[1], r[3] - h}]
    return out


def _place_walls():
    """격벽 조각 WALL_N장 (ㄷ자 WALL_LEN × (WALL_H + 탭 TP), 여분 1 포함, REQ-HW-16).
    2026-12-13: 자리는 그다음 SCD41 받침 조각이 가장 많이 들어가는 곳 (~~가장 작은 남는 칸~~: 격벽이 짧아지자 받침 6장 < 8)."""
    n0 = len(SHEET)

    def put(c, i, final):
        x, y, w, h = c
        L_, t_, b_ = WALL_LEN, TP, WALL_TAB_W   # ㄷ자: 아래 변 (판1 쪽) 양 끝 탭, 가운데 깊이 TP 오목 (2026-12-13)
        u_ = [(0, 0), (b_, 0), (b_, t_), (L_ - b_, t_), (L_ - b_, 0), (L_, 0), (L_, WALL_H + t_), (0, WALL_H + t_)]
        pts = [(x + a, y + b) for a, b in (u_ if w == WALL_LEN else [(v, u) for u, v in u_])]
        SHEET.append((f"격벽{i}", dogbone_path(pts, tag=f"격벽{i}") if final else _P(pts), [], (x, y, x + w, y + h)))

    def score(c, i):   # 이 자리에 놓고 나머지 격벽은 같은 규칙으로 → 받침 수
        m = len(SHEET)
        put(c, i, False)
        if i < WALL_N:
            cs = _wall_cands()
            sc = max((score(c2, i + 1) for c2 in cs), default=-1)
        else:
            sc = _fill_risers() if RISER_ON_SHEET else 0
        del SHEET[m:]
        return sc

    k = 0
    while k < WALL_N:
        cs = _wall_cands()
        if not cs:
            break
        best = max(cs, key=lambda c: (score(c, k + 1), -c[1], -c[0]))
        k += 1
        put(best, k, True)
    assert len(SHEET) == n0 + k
    return k




def _place_jigs():
    """테이프 힌지 지그 4개 (2026-12-13): 큰 것부터, 들어가는 가장 작은 남는 칸의 왼쪽 위 (두 방향 중 작은 칸)."""
    k = 0
    for n, o, h, _w in sorted(jig_pieces(), key=lambda t: -_area(path_flat(t[1]))):
        fo = path_flat(o)
        w0_, h0_ = max(p[0] for p in fo) - min(p[0] for p in fo), max(p[1] for p in fo) - min(p[1] for p in fo)
        best = None
        for r in sheet_free_rects():
            for rot, (w, hh) in ((False, (w0_, h0_)), (True, (h0_, w0_))):
                if r[2] - r[0] >= w - 1e-9 and r[3] - r[1] >= hh - 1e-9:
                    key = ((r[2] - r[0]) * (r[3] - r[1]), r[1], r[0])
                    if best is None or key < best[0]:
                        best = (key, r, rot)
        if best is None:
            continue
        SHEET.append(_place(n, o, h, best[1][0], best[1][1], best[2]))
        k += 1
    return k


# 작은 조각 배치 결과 캐시 (2026-12-13 PM: 격벽 자리 찾기가 sheet_free_rects를 약 1500번 → 실행 약 6분, import하는 스크립트마다 반복).
# 키 = 큰 판 배치·작은 조각 모양·배치 상수·배치 함수 소스의 SHA-256. 같으면 docs/sheet_layout_cache.json에서 읽음 (결과 같음, 커밋해 다른 세션도 씀)
SHEET_CACHE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sheet_layout_cache.json")


def _sheet_cache_key():
    import hashlib
    import inspect
    src = "".join(inspect.getsource(f) for f in (sheet_free_rects, _place, _place_dbls, _dbl_named, _place_grid, _fill_risers,
                                                  _wall_cands, _place_walls, _place_jigs, dogbone_path, doubler_pieces, jig_pieces))
    d0 = len(DOGBONES)   # 모양만 읽음: dogbone_path가 DOGBONES에 더한 것은 되돌림 (배치 결과·도그본 개수 그대로)
    data = [SHEET, [(n, o, h) for n, o, h, _w in _dbl_named()], [(n, o, h) for n, o, h, _w in jig_pieces()],
            SHEET_W, SHEET_H, SHEET_GAP, USE_LIMIT, RISER_ON_SHEET, RISER_W, RISER_L, DBL_ON_SHEET, DBL_SETS, DBL_W,
            WALL_N, WALL_LEN, WALL_H, WALL_TAB_W, TP, DOGBONE_R, src]
    del DOGBONES[d0:]
    return hashlib.sha256(json.dumps(data, ensure_ascii=False, default=str).encode("utf-8")).hexdigest()


def _tup_path(p):
    return [(x, y, None if a is None else tuple(a)) for x, y, a in p]


def _tup_entry(e):
    n, o, h, bb = e
    return (n, _tup_path(o), [("p", _tup_path(g[1])) if g[0] == "p" else tuple(g) for g in h], tuple(bb))


def _place_small():
    """보강판 → 격벽 → 지그 → 받침 (결과를 캐시)."""
    global WALL_PLACED, JIG_PLACED, RISER_PLACED
    key, n0, d0 = _sheet_cache_key(), len(SHEET), len(DOGBONES)
    try:
        with open(SHEET_CACHE, encoding="utf-8") as fh:
            c = json.load(fh)
    except (OSError, ValueError):
        c = None
    if c and c.get("key") == key:
        SHEET.extend(_tup_entry(e) for e in c["sheet"])
        DOGBONES.extend(tuple(d) for d in c["dogbones"])
        DBL_BLOCKS.extend(tuple(b) for b in c["dbl_blocks"])
        WALL_PLACED, JIG_PLACED, RISER_PLACED = c["walls"], c["jigs"], c["risers"]
        return True
    _place_dbls()
    WALL_PLACED = _place_walls()
    JIG_PLACED = _place_jigs()
    RISER_PLACED = _fill_risers() if RISER_ON_SHEET else 0
    with open(SHEET_CACHE, "w", encoding="utf-8", newline="\n") as fh:
        json.dump({"note": "gen_fold_case_draft.py 작은 조각 배치 캐시 (자동, 키가 다르면 다시 계산)", "key": key,
                   "sheet": SHEET[n0:], "dogbones": DOGBONES[d0:], "dbl_blocks": DBL_BLOCKS,
                   "walls": WALL_PLACED, "jigs": JIG_PLACED, "risers": RISER_PLACED}, fh, ensure_ascii=False)
        fh.write("\n")
    return False


SHEET_CACHE_HIT = _place_small()
DBL_BLOCK = DBL_BLOCKS[0] if DBL_BLOCKS else None
DBL_PLACED = sum(1 for r in SHEET if r[0].startswith("보강판"))
_sw, _so, SHEET_USED = sheet_check(SHEET)
if DBL_ON_SHEET and DBL_PLACED < len(_dbl_named()):
    _sw.append(f"보강판 {len(_dbl_named())}장 중 {DBL_PLACED}장만 남는 칸에 들어감 (DBL_SETS)")
if JIG_PLACED < 4:
    _sw.append(f"테이프 힌지 지그 {JIG_PLACED}개 < 4 (원판 남는 칸 모자람)")
if WALL_PLACED < WALL_N:
    _sw.append(f"격벽 조각 {WALL_PLACED}장 < {WALL_N}장 (필요 1 + 여분 1)")
if RISER_ON_SHEET and RISER_PLACED < RISER_TARGET:
    _sw.append(f"SCD41 받침 조각 {RISER_PLACED}장 < 목표 {RISER_TARGET}장 (필요 {RISER_N} + 여분)")
_so.append(f"작은 조각 (업체가 자투리를 돌려주지 않음 → 모두 배치): TFT 지지판 보강판 {DBL_PLACED}장 ({DBL_SETS}벌, 한 벌 {len(PLATE_HOLES)}, 2026-12-12 위 2장 뺌), "
           f"SCD41 받침 조각 {RISER_PLACED}장 ({RISER_W:g} × {RISER_L:g}, 필요 {RISER_N} + 여분 {RISER_PLACED - RISER_N}), "
           f"판1 격벽 {WALL_PLACED}장 ({WALL_LEN:.2f} × {WALL_H:g} + 탭 {TP:g}, ㄷ자 탭 {WALL_TAB_W:g} ×2, 필요 1 + 여분 1, 2026-12-13)")
SHEET_FREE = sheet_free_rects()   # 큰 것부터
_so.append(f"사용률 {SHEET_USED / (SHEET_W * SHEET_H) * 100:.0f}% (구멍 뺀 판 넓이 {SHEET_USED:.0f} / {SHEET_W * SHEET_H:.0f}, 보강판·받침 조각 포함), 남는 곳 (간격 뺀): " +
           ", ".join(f"{r[2] - r[0]:.1f} × {r[3] - r[1]:.1f}" for r in SHEET_FREE))


# ---------------------------------------------------------------- 제작성 검사 (2026-12-05): 최소 절단 폭, 살, 도그본
def fab_check():
    warn, ok = [], []
    pcs = sheet_pieces() + doubler_pieces()
    # 1) 최소 절단 폭: 구멍·슬롯·노치·통기구·창 ≥ TOOL_D (공구가 들어감), 바깥선 노치 바닥(양 끝 오목) ≥ TOOL_D
    narrow, wmin = [], (1e9, "")
    for n, o, _h, wl in pcs:
        for lab, w in wl:
            wmin = min(wmin, (w, f"{n} {lab}"))
            if w < TOOL_D - 1e-9:
                narrow.append(f"{n} {lab} {w:.2f}")
    for n, raw in (("앞벽", front_wall_outline()), ("옆벽", side_wall_outline()), ("바닥", floor_outline()), ("뚜껑", lid_outline()),
                   ("TFT 지지판", plate_outline(round_u=False))) + tuple((f"판{i + 1}", [(u, -v) for u, v in panel_outline(0, 0, 1, r, rec=RECS[f"P{i + 1}"], top=PANEL_TOP[f"P{i + 1}"])])
                                                         for i, r in enumerate(((False, True), (True, False), (False, False)))):
        q = _clean(raw)
        if _signed_area(q) < 0:
            q = q[::-1]
        m = len(q)
        conc = [((q[i][0] - q[i - 1][0]) * (q[(i + 1) % m][1] - q[i][1]) - (q[i][1] - q[i - 1][1]) * (q[(i + 1) % m][0] - q[i][0])) < -1e-9 for i in range(m)]
        for i in range(m):
            j = (i + 1) % m
            if conc[i] and conc[j]:
                L = math.hypot(q[j][0] - q[i][0], q[j][1] - q[i][1])
                wmin = min(wmin, (L, f"{n} 노치 바닥"))
                if L < TOOL_D - 1e-9:
                    narrow.append(f"{n} 노치 바닥 {L:.2f}")
    (warn if narrow else ok).append(f"최소 절단 폭 ≥ 명목 공구 TOOL_D {TOOL_D:g} ({TOOL_NOTE}): 가장 좁은 곳 {wmin[0]:.2f} ({wmin[1]}) → 실제 공구 Ø{TOOL_REAL:g}로 약 {wmin[0] + cut_grow(wmin[0]):.2f}" + (f" — 좁음: {', '.join(narrow)}" if narrow else "")
                                    + f". 판 사이 간격 {SHEET_GAP:g} (= 실제 공구 + 0.5), 통기구 폭 {VENT_W:g}")
    # 2) 살 (도그본 포함 모양): 모든 판 ≥ MIN_RIB, 케이스 판(앞벽·옆벽·바닥·뚜껑) 가장자리 ≥ MIN_EDGE, 통기구·슬롯 사이 ≥ VENT_RIB.
    # 2026-12-12: 실제 공구 Ø3.0 기준 → 자를 선 살에서 구멍 한쪽 POCKET_GROW/2, 바깥선 한쪽 OUT_SHRINK를 뺀 값으로 검사
    # 케이스 판 구멍끼리 (통기구·슬롯)는 통기구를 보정하지 않으므로 (규칙 5) 자를 선 기준 VENT_RIB 그대로.
    # 인서트 구멍 (원, 받침판·덧판)은 커짐을 따로 메모에서 뺌 (아래 인서트 항목)
    LOSS = {"가장자리": 2 * OUT_SHRINK, "구멍↔가장자리": POCKET_GROW / 2 + OUT_SHRINK, "구멍끼리": POCKET_GROW}
    LOSS_CASE = dict(LOSS, 구멍끼리=0.0)
    LOSS_INS = {"가장자리": 2 * OUT_SHRINK, "구멍↔가장자리": OUT_SHRINK, "구멍끼리": POCKET_GROW / 2}
    worst = {}
    for n, o, h, _w in pcs:
        case = n in CASE_PIECES
        for dist, kind, at in rib_scan(path_flat(o, 15.0), [path_flat(g[1], 15.0) if g[0] == "p" else (g[1], g[2], g[3]) for g in h]):
            dist -= (LOSS_CASE if case else LOSS_INS if any(g[0] == "c" for g in h) else LOSS)[kind]
            need = (VENT_RIB if kind == "구멍끼리" else MIN_EDGE) if case else MIN_RIB
            key = (n, kind)
            if key not in worst or dist - need < worst[key][0] - worst[key][1]:
                worst[key] = (dist, need, at)
    bad = [f"{n} {kind} {d:.2f} < {need:g} (근처 {at[0]:.1f}, {at[1]:.1f})" for (n, kind), (d, need, at) in worst.items() if d < need - 0.02]
    lst = sorted(worst.items(), key=lambda kv: kv[1][0])
    (warn if bad else ok).append(
        f"살 (자를 선 사이 재료, 실제 공구 Ø{TOOL_REAL:g}로 구멍 한쪽 +{POCKET_GROW / 2:g}·바깥선 한쪽 −{OUT_SHRINK:g} 뺀 값. 통기구 사이는 자를 선 기준, 인서트 구멍 커짐은 아래 인서트 항목): 모든 판 ≥ MIN_RIB {MIN_RIB:g}, 케이스 판 가장자리·구멍 둘레 ≥ MIN_EDGE {MIN_EDGE:g}, 케이스 판 구멍끼리 ≥ VENT_RIB {VENT_RIB:g}. "
        + ("좁음: " + "; ".join(bad) if bad else "가장 좁은 곳 " + ", ".join(f"{n} {kind} {d:.2f}" for (n, kind), (d, _nd, _a) in lst[:6])))
    # 3) 도그본: 원이 모서리 점을 지남 (끼우는 판 모서리가 끝까지 들어감), 개수. 판 끝 자리 SEAT_OVER 눌림 양
    R = DOGBONE_R
    off = max(abs(math.hypot(cx - vx, cy - vy) - R) for _t, vx, vy, cx, cy in DOGBONES)
    cnt = {}
    for t, *_r in DOGBONES:
        cnt[t] = cnt.get(t, 0) + 1
    rr = TOOL_REAL / 2
    crush = rr - math.sqrt(max(0.0, rr * rr - (rr - SEAT_OVER) ** 2))   # 판 모서리가 공구 둥근 끝에 눌리는 양
    (warn if off > 1e-6 or R > rr + 1e-9 else ok).append(
        f"도그본 {len(DOGBONES)}곳 (" + ", ".join(f"{t} {c}" for t, c in cnt.items()) + f"), 도면 반지름 {R:g} = TOOL_D/2: 모든 끼움 안쪽 모서리에서 공구 원이 모서리 점을 지남 (오차 {off:.1e}). "
        f"실제 공구 반지름 {rr:g}는 모서리보다 {rr - R:.2f} 더 나가 그대로 모서리까지 깎임 (2026-12-12 확인). "
        f"공구 한 번 홈 (판 한 장)의 판 끝 자리 (걸림 탭 노치 바닥·바닥 탭 구멍 끝·바닥·뚜껑 슬롯 끝)는 도그본 대신 {SEAT_OVER:g} 더 깎음 (규칙 3): 판(두께 {TW_REAL:g}) 모서리가 "
        f"공구 둥근 끝(R {rr:g})에 {crush:.2f}씩 눌리며 들어가 판 끝이 설계 자리에 앉음. 두 장 (판1+판2 6.0) 바닥 슬롯·옆벽 걸림 탭 노치 바닥은 도그본 (규칙 3 나눔 2026-12-13). 조립도(A~I)·펼친 판 그림은 도그본 생략, 자를 선은 이 배치도·DXF")
    # 4) 보정 규칙 (2026-12-12)
    ok.append(f"보정 규칙 (2026-12-12, 시험 조각 실측): 판 한 장 홈·노치 자를 선 {cut_w(TW_REAL):g} (공구 한 번 → 실제 {TOOL_REAL:g} = TW_REAL {TW_REAL:g}, 클리어런스 0), "
              f"두 장 (판1+판2) {cut_w(2 * TW_REAL):g} (+{POCKET_GROW:g} → {2 * TW_REAL:g}), 걸림 탭 노치 깊이 {EAR_CUT:g} (걸림 탭 {EAR_H:g} + {SEAT_OVER:g}, 판1+2 {EAR_CUT_P12:g} = 걸림 탭, 바닥 도그본), "
              f"받는 노치 길이·TFT 개구부 = 원하는 실제 − {POCKET_GROW:g} (+0.3 통일 2026-12-13, ~~+0.4~~ 꽉 눌러 잰 값). USB-C 자를 선 {USB_HOLE[1] + USB_CUT_ADD:g} × {USB_HOLE[0] + USB_CUT_ADD:g} (실제 {USB_HOLE[1] + 0.4:g} × {USB_HOLE[0] + 0.4:g} 유지, 2026-12-13), 통기구·바깥선 보정 없음. {LONG_SCALE_NOTE}")
    tx_, ty_, tr_ = TEST_HOLE
    d_ = {"SD 받침 자리": min(abs(tx_ - SD_ZONE[0]), abs(tx_ - SD_ZONE[1])) - tr_ if SD_ZONE[2] <= ty_ <= SD_ZONE[3] else 99,
          "핀헤더 홈": PIN_SLOT[2] - ty_ - tr_, "판 가장자리": tx_ - CLR_SIDE - tr_,
          "보강판": min(ty_ - y1 for _x0, _x1, _y0, y1 in DBL_RECTS) - tr_, "인서트 구멍": min(math.hypot(tx_ - hx, ty_ - hy) for hx, hy in PLATE_HOLES) - tr_ - INS_HOLE / 2}
    (warn if min(d_.values()) < 3.0 else ok).append(
        f"Ø{2 * tr_:g} 시험 구멍 (2026-12-13 사용자, 엔드밀 실제 지름 확인): TFT 지지판 X {tx_:g} · Y {ty_:g}, 보정 없이 자를 선 Ø{2 * tr_:g} "
        f"(공구 Ø{TOOL_D:g}보다 작아 한 번 찍어 뚫음 → 실제 구멍 = 공구 지름, 최소 절단 폭 검사에서 뺌). 거리: "
        + ", ".join(f"{k} {v:.1f}" for k, v in d_.items() if v < 90))
    ok.append(f"인서트 구멍 Ø{INS_HOLE:g} 확정 2026-12-12 (열 압입 기준, 인두로 가열해 박음): 시험 조각 A Ø4.6(도면)이 딱 맞음 → 더 작게, "
              f"실제 약 Ø{INS_HOLE + PASS_GROW:.1f}~{INS_HOLE + POCKET_GROW:.1f} < 인서트 {INS_D:g}. 지지판 인서트 ↔ 핀헤더 개구부 실제 살 약 "
              f"{min(slot_dist(hx, hy) for hx, hy in PLATE_HOLES) - INS_HOLE / 2 - POCKET_GROW / 2 - OUT_SHRINK:.2f} (구멍 커짐·홈 바깥선 커짐 포함, 핀헤더 홈 위로 열림 2026-12-12). ~~Ø4.4~~")
    return warn, ok


_fw, _fo = fab_check()
WARN += _sw + _fw
OKS += _so + _fo


# ---------------------------------------------------------------- DXF (2026-12-05): 업체 도면, AutoCAD R12 (ANSI_949), mm, 새 의존성 없음
# 한글 글자 (2026-12-05 사용자 "한국어 화자가 볼 내용"): R12 유지 + 헤더 $DWGCODEPAGE ANSI_949 + 글자 바이트 CP949 +
# 글꼴 스타일 HANGUL (malgun.ttf). R12에는 UTF-8이 없지만 코드 페이지는 있음 → AutoCAD·국내 CAM·ezdxf가 그대로 한글로 읽음.
# ~~\U+ 이스케이프~~ (읽는 프로그램마다 달라 □·? 로 깨짐) → ~~영문 약칭 DXF_NAMES (252a73b)~~ → 이 방식
DXF_CODEPAGE, DXF_ENC = "ANSI_949", "cp949"
DXF_STYLE, DXF_FONT = "HANGUL", "malgun.ttf"   # 맑은 고딕 (윈도우 기본). 없으면 업체 CAD가 비슷한 글꼴로 바꿈


def dxf_text_tables(g):
    """TABLES 안 STYLE 표 (글꼴). 두 생성기 (gen_fit_coupon.py 포함)가 같이 씀."""
    g(0, "TABLE"); g(2, "STYLE"); g(70, 1)
    g(0, "STYLE"); g(2, DXF_STYLE); g(70, 0); g(40, 0.0); g(41, 1.0); g(50, 0.0); g(71, 0); g(42, 2.5); g(3, DXF_FONT); g(4, "")
    g(0, "ENDTAB")


def dxf_text(g, x, y, h, s, layer="LABEL", center=False):
    """center = True: (x, y)가 글자 가운데 (R12 가로 맞춤 72 = 1, 세로는 기준선을 h/2 내림)."""
    yb = y - h / 2 if center else y
    s = s.replace("Ø", "%%c")   # 지름 기호: CAD 제어 코드 (CP949 글꼴에서 Ø가 깨짐, 2026-12-09)
    g(0, "TEXT"); g(8, layer); g(10, float(x)); g(20, float(yb)); g(30, 0.0); g(40, float(h)); g(1, s); g(7, DXF_STYLE)
    if center:
        g(72, 1); g(11, float(x)); g(21, float(yb)); g(31, 0.0)


def dxf_tool_mark(g, x, y):
    """엔드밀 지름 표시: 실제 크기 원 (LABEL 레이어 = 안 자름) + 글씨. (x, y) = 원 왼쪽 끝, 글씨 가운데 높이 (DXF 좌표)."""
    r = TOOL_D / 2
    g(0, "CIRCLE"); g(8, "LABEL"); g(10, x + r); g(20, y); g(30, 0.0); g(40, r)
    dxf_text(g, x + TOOL_D + 1.5, y - 1.2, 2.5, f"← {TOOL_NOTE}, 실제 크기 (자르지 않음)")


def svg_tool_mark(x, y, size=3.0):
    """SVG (1 단위 = 1 mm) 엔드밀 지름 표시: (x, y) = 원 왼쪽 끝·가운데 높이. 원·글씨 빨강 (DXF LABEL 미리보기와 같은 색)."""
    r = TOOL_D / 2
    return (f'<circle cx="{x + r:.2f}" cy="{y:.2f}" r="{r:.3f}" fill="none" stroke="#d32f2f" stroke-width="0.25"/>'
            f'<text x="{x + TOOL_D + 1.5:.2f}" y="{y + size * 0.35:.2f}" font-size="{size}" font-weight="700" fill="#d32f2f">← {TOOL_NOTE}, 실제 크기</text>')


def write_dxf(name="case-sheet-layout.dxf"):
    """배치도 그대로 (위 = 시트 위). 레이어 CUT = 자를 선 (바깥선·구멍, 닫힌 POLYLINE + 호는 bulge, 원은 CIRCLE),
    LABEL = 이름 (자르지 않음), SHEET = 200 × 300 원판 테두리 (자르지 않음)."""
    L = []
    def g(code, val):
        L.append(f"{code:>3}")
        L.append(f"{val:.4f}" if isinstance(val, float) else str(val))
    fy = lambda x, y: (x, SHEET_H - y)          # 화면 (아래로 +) → DXF (위로 +)
    def poly(path, layer):
        p = path_xf(path, fy, True)
        g(0, "POLYLINE"); g(8, layer); g(66, 1); g(10, 0.0); g(20, 0.0); g(30, 0.0); g(70, 1)
        n = len(p)
        for i, (x, y, a) in enumerate(p):
            g(0, "VERTEX"); g(8, layer); g(10, float(x)); g(20, float(y)); g(30, 0.0)
            if a is not None:
                nx, ny = p[(i + 1) % n][:2]
                g(42, float(math.tan(_sweep(x, y, nx, ny, a) / 4)))
        g(0, "SEQEND"); g(8, layer)
    g(999, "case-sheet-layout.dxf - gen_fold_case_draft.py, units mm, layer CUT = cut lines only")
    g(0, "SECTION"); g(2, "HEADER")
    g(9, "$ACADVER"); g(1, "AC1009")
    g(9, "$DWGCODEPAGE"); g(3, DXF_CODEPAGE)
    g(9, "$INSBASE"); g(10, 0.0); g(20, 0.0); g(30, 0.0)
    g(9, "$EXTMIN"); g(10, 0.0); g(20, -20.0); g(30, 0.0)
    g(9, "$EXTMAX"); g(10, SHEET_W); g(20, SHEET_H); g(30, 0.0)
    g(0, "ENDSEC")
    g(0, "SECTION"); g(2, "TABLES")
    g(0, "TABLE"); g(2, "LTYPE"); g(70, 1)
    g(0, "LTYPE"); g(2, "CONTINUOUS"); g(70, 0); g(3, "Solid line"); g(72, 65); g(73, 0); g(40, 0.0)
    g(0, "ENDTAB")
    dxf_text_tables(g)
    layers = (("0", 7), ("CUT", 1), ("LABEL", 5), ("SHEET", 8))
    g(0, "TABLE"); g(2, "LAYER"); g(70, len(layers))
    for nm, col in layers:
        g(0, "LAYER"); g(2, nm); g(70, 0); g(62, col); g(6, "CONTINUOUS")
    g(0, "ENDTAB")
    g(0, "ENDSEC")
    g(0, "SECTION"); g(2, "ENTITIES")
    poly(_P(_rect_pts(0.0, 0.0, SHEET_W, SHEET_H)), "SHEET")
    for n, out, holes, bb in SHEET:
        poly(out, "CUT")
        for h in holes:
            if h[0] == "p":
                poly(h[1], "CUT")
            else:
                x, y = fy(h[1], h[2])
                g(0, "CIRCLE"); g(8, "CUT"); g(10, float(x)); g(20, float(y)); g(30, 0.0); g(40, float(h[3]))
                if h[3] < TOOL_D / 2:   # Ø2 시험 구멍 (2026-12-13): 안 자르는 글 작게
                    dxf_text(g, x + h[3] + 0.8, y - 0.6, 1.2, "Ø2 시험 구멍 (공구 지름 확인용)")
                elif n == "뚜껑":
                    dxf_text(g, x + (10.0 if h[1] < (bb[0] + bb[2]) / 2 else -10.0), y, 1.2, f"터치펜 완성 Ø{PEN_HOLE:g}", center=True)
        if n.startswith("보강판"):      # 10 × 10 조각: "왼위 1" 처럼 위치·벌만 (덧판은 한 덩어리라 구별됨)
            x, y = fy(bb[0] + 0.8, bb[3] - 0.8)
            dxf_text(g, x, y, 1.2, n.replace("보강판 ", ""))
            continue
        if n.startswith(("받침", "격벽", "지그")):      # SCD41 받침 조각 12 × 16·격벽 조각·지그: 이름만 작게
            x, y = fy((bb[0] + bb[2]) / 2, (bb[1] + bb[3]) / 2)
            dxf_text(g, x, y, 1.5, n, center=True)
            continue
        # 가운데 글자 (높이 3)가 구멍·통기구와 겹치면 작게 (바닥·뚜껑은 통기구 사이 여백에 높이 1.2~1.8)
        for sc, mg in ((1.0, 3.0), (0.6, 1.5), (0.4, 1.0)):
            at = sheet_label_xy(n, holes, bb, sc, mg, strict=True, outline=out)
            if at:
                break
        else:
            sc, at = 0.4, ((bb[0] + bb[2]) / 2, (bb[1] + bb[3]) / 2)
        x, y = fy(*at)
        dxf_text(g, x, y, 3.0 * sc, n, center=True)
    # 시트 아래 (시트 밖, 안 자름): 단위·재료·레이어 안내 (R12는 $INSUNITS 없음 → 글로 적음)
    dxf_text(g, 0.0, -6.0, 3.0, f"본 가공 {VERSION} (v1 = 커밋 {V1_COMMIT}) · 단위 mm, 1:1 · 원판 {SHEET_W:g} × {SHEET_H:g} · 포맥스(발포 PVC) {TW:g}T · CUT 레이어만 자름 (LABEL·SHEET는 안 자름)")
    dxf_text(g, 0.0, -11.0, 3.0, f"선 = 자를 선 (가공 보정 반영 2026-12-12): 공구 보정은 바깥선은 바깥쪽, 구멍은 안쪽 · 폭 {TOOL_D:g} 홈은 공구 한 번 · 도그본 R {DOGBONE_R:g} ({TOOL_NOTE})")
    dxf_tool_mark(g, 0.0, -17.0)
    g(0, "ENDSEC")
    g(0, "EOF")
    path = case_path(name)
    with open(path, "w", encoding=DXF_ENC, newline="\r\n") as fh:
        fh.write("\n".join(L) + "\n")
    print("wrote", path)
    return path


def dxf_readback(path):
    """DXF를 다시 읽어 확인. 항상 코드/값 쌍을 직접 읽어 구조·좌표·넓이를 확인 (그림에 넣는 글은 이것만 → 실행 환경과 무관하게 같은 출력).
    ezdxf가 있으면 덧붙여 ezdxf로 열고 CUT 개체 수가 같은지 봄: 다를 때만 경고 (2026-12-09 PM: ezdxf 유무로 조립도 글이 바뀌던 것 고침)."""
    ok, msg = _dxf_readback_direct(path)
    try:
        import ezdxf   # 있으면 씀 (설치 안 함)
    except ImportError:
        return ok, msg
    try:
        doc = ezdxf.readfile(path)
    except Exception as e:   # noqa: BLE001 — 어떤 읽기 오류든 경고로
        return False, f"ezdxf로 못 읽음: {e}"
    n_cut = sum(1 for e in doc.modelspace() if e.dxf.layer == "CUT" and e.dxftype() in ("POLYLINE", "CIRCLE"))
    if n_cut != _DXF_DIRECT_CUT[0]:
        return False, f"CUT 개체 수가 다름: ezdxf {n_cut} ↔ 직접 읽기 {_DXF_DIRECT_CUT[0]}"
    return ok, msg


_DXF_DIRECT_CUT = [0]   # 직접 읽기가 센 CUT POLYLINE + CIRCLE 수 (ezdxf 대조용)


def _dxf_readback_direct(path):
    """코드/값 쌍을 직접 읽어 확인 (ezdxf 없이도 돎)."""
    with open(path, encoding=DXF_ENC) as fh:
        raw = fh.read().splitlines()
    if len(raw) % 2:
        return False, "코드/값 줄 수가 홀수"
    pairs = [(int(raw[i]), raw[i + 1]) for i in range(0, len(raw), 2)]
    if pairs[-1] != (0, "EOF"):
        return False, "EOF 없음"
    ents, cur, i = [], None, 0
    sec = None
    for code, val in pairs:
        if code == 0 and val == "SECTION":
            sec = "?"
            continue
        if code == 2 and sec == "?":
            sec = val
            continue
        if sec != "ENTITIES":
            continue
        if code == 0:
            if val in ("POLYLINE", "CIRCLE", "TEXT"):
                cur = {"type": val, "v": [], "flags": 0}
                ents.append(cur)
            elif val == "VERTEX":
                cur["v"].append([0.0, 0.0, 0.0])
                cur["_in_v"] = True
            elif val == "SEQEND":
                cur["closed_seq"] = True
            continue
        if cur is None:
            continue
        if code == 8 and not cur.get("_in_v"):
            cur["layer"] = val
        elif cur["type"] == "POLYLINE" and cur.get("_in_v"):
            if code == 10:
                cur["v"][-1][0] = float(val)
            elif code == 20:
                cur["v"][-1][1] = float(val)
            elif code == 42:
                cur["v"][-1][2] = float(val)
        elif code == 70 and cur["type"] == "POLYLINE":
            cur["flags"] = int(val)
        elif code in (10, 20, 40) and cur["type"] == "CIRCLE":
            cur[code] = float(val)
    polys = [e for e in ents if e["type"] == "POLYLINE" and e.get("layer") == "CUT"]
    circs = [e for e in ents if e["type"] == "CIRCLE" and e.get("layer") == "CUT"]   # LABEL 원 (엔드밀 지름 표시)은 시트 밖이 정상
    _DXF_DIRECT_CUT[0] = len(polys) + len(circs)
    if any(not e.get("closed_seq") or not (e["flags"] & 1) or len(e["v"]) < 3 for e in polys):
        return False, "열린 POLYLINE 또는 SEQEND 없음"
    allx = [v[0] for e in polys for v in e["v"]] + [c[10] for c in circs]
    ally = [v[1] for e in polys for v in e["v"]] + [c[20] for c in circs]
    if min(allx) < 0 or max(allx) > SHEET_W or min(ally) < 0 or max(ally) > SHEET_H:
        return False, "시트 밖 좌표"
    def bulge_area(vs):
        a = 0.0
        for k in range(len(vs)):
            (x1, y1, b), (x2, y2, _b) = vs[k], vs[(k + 1) % len(vs)]
            a += (x1 * y2 - x2 * y1) / 2
            if b:
                th = 4 * math.atan(b)
                c = math.hypot(x2 - x1, y2 - y1)
                r = c / (2 * math.sin(abs(th) / 2))
                a += math.copysign(r * r / 2 * (abs(th) - math.sin(abs(th))), th)
        return a
    areas = [abs(bulge_area(e["v"])) for e in polys]
    bbs = [(min(v[0] for v in e["v"]), min(v[1] for v in e["v"]), max(v[0] for v in e["v"]), max(v[1] for v in e["v"])) for e in polys]
    tot = 0.0
    for k, bb in enumerate(bbs):   # 다른 바깥선 안에 든 것 = 구멍
        inner = any(j != k and areas[j] > areas[k] and b2[0] <= bb[0] and b2[1] <= bb[1] and bb[2] <= b2[2] and bb[3] <= b2[3]
                    and _inside(polys[k]["v"][0][:2], [v[:2] for v in polys[j]["v"]]) for j, b2 in enumerate(bbs))   # 2026-12-13: 바깥선 오목 자리에 든 조각은 구멍 아님
        tot += -areas[k] if inner else areas[k]
    tot -= sum(math.pi * c[40] ** 2 for c in circs)
    rel = abs(tot - SHEET_USED) / SHEET_USED
    n_arc = sum(1 for e in polys for v in e["v"] if v[2])
    return rel < 0.005, (f"직접 읽음: 닫힌 POLYLINE {len(polys)} (호 꼭짓점 {n_arc}) + CIRCLE {len(circs)}, 모두 CUT·시트 안, "
                         f"넓이 {tot:.0f} ↔ 배치도 {SHEET_USED:.0f} (차 {rel * 100:.2f} %)")


def draw_sheet():
    M, TOPM = 12.0, 34.0
    W, H = SHEET_W + 2 * M, SHEET_H + TOPM + 32
    o = []
    f = lambda v: f"{v:.2f}"
    P = lambda pts: " ".join(f"{f(M + x)},{f(TOPM + y)}" for x, y in pts)
    T = lambda x, y, s, size=3.2, fill="#222", w=400, anc="start", ex="": o.append(
        f'<text x="{f(x)}" y="{f(y)}" font-size="{size}" font-weight="{w}" fill="{fill}" text-anchor="{anc}" {ex}>{s}</text>')
    o.append(f'<svg xmlns="http://www.w3.org/2000/svg" width="{f(W)}mm" height="{f(H)}mm" viewBox="0 0 {f(W)} {f(H)}">')
    o.append('<defs><pattern id="fr" width="3" height="3" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">'
             '<line x1="0" y1="0" x2="0" y2="3" stroke="#a5d6a7" stroke-width="0.6"/></pattern></defs>')
    o.append('<style>text{font-family:"Malgun Gothic","Apple SD Gothic Neo","Noto Sans KR",Arial,sans-serif}</style>')
    o.append(f'<rect x="0" y="0" width="{f(W)}" height="{f(H)}" fill="#ffffff"/>')
    T(M, 9, f"포맥스 {TW:g}T 한 장 {SHEET_W:g} × {SHEET_H:g} 배치 (1:1, 단위 mm) — 폴드 케이스 초안 5 · {VERSION}", 4.6, w=700)
    _nr = RISER_PLACED
    _rs = (f"(+ SCD41 받침 조각 {_nr}장 {RISER_W:g} × {RISER_L:g} = 필요 {RISER_N} + 여분, 남는 칸에. 업체가 자투리를 안 돌려줌)" if RISER_ON_SHEET
           else "(SCD41 받침은 남는 조각으로 손으로 자름, 배치도에 없음)")
    _nd = sum(1 for r in SHEET if r[0].startswith("보강판"))
    T(M, 15.5, f"판 {len(SHEET) - _nr - _nd}장 {_rs}: 위 두 열은 눕힘, 아래 띠 (지지판·바닥·뚜껑)는 세움 + TFT 지지판 보강판 {_nd}장 (남는 칸). 간격 {SHEET_GAP:g} = 실제 공구 Ø{TOOL_REAL:g} + 0.5 (원판 가장자리도, 2026-12-13, ~~TOOL_D {TOOL_D:g}~~) · {TOOL_NOTE}", 3, "#555")
    T(M, 21, f"사용률 {SHEET_USED / (SHEET_W * SHEET_H) * 100:.0f}%. 남는 곳 (초록 빗금) 가장 큰 칸 {SHEET_FREE[0][2] - SHEET_FREE[0][0]:.0f} × {SHEET_FREE[0][3] - SHEET_FREE[0][1]:.0f}. "
             f"겹침·간격 검사 {'경고 ' + str(len(_sw)) + '건' if _sw else '통과'}", 3, "#2e7d32" if not _sw else "#c62828", 700)
    T(M, 26.5, f"외곽선 = 자를 선 (가공 보정 반영 2026-12-12, 끼움 안쪽 모서리 도그본 R {DOGBONE_R:g}, 판 끝 자리는 {SEAT_OVER:g} 더 깎음). 포맥스는 결이 없어 판을 돌려도 됨. 업체 도면 = docs/draft/{VERSION}/case-sheet-layout.dxf (같은 배치, 레이어 CUT만 자름).", 3, "#555")
    T(M, 31, VERSION_NOTE, 2.6, "#c62828", 700)
    o.append(f'<rect x="{f(M)}" y="{f(TOPM)}" width="{f(SHEET_W)}" height="{f(SHEET_H)}" fill="#fafafa" stroke="#263238" stroke-width="0.5"/>')
    for x0, y0, x1, y1 in SHEET_FREE:
        o.append(f'<rect x="{f(M + x0)}" y="{f(TOPM + y0)}" width="{f(x1 - x0)}" height="{f(y1 - y0)}" fill="url(#fr)" stroke="#66bb6a" stroke-width="0.3" stroke-dasharray="1.5 1"/>')
        T(M + (x0 + x1) / 2, TOPM + (y0 + y1) / 2 + 1, f"남음 {x1 - x0:.0f} × {y1 - y0:.0f}", 2.6, "#2e7d32", 700, "middle",
          f'transform="rotate({-90 if y1 - y0 > 2 * (x1 - x0) else 0} {f(M + (x0 + x1) / 2)} {f(TOPM + (y0 + y1) / 2)})"')
    for n, out, holes, (x0, y0, x1, y1) in SHEET:
        o.append(f'<polygon points="{P(path_flat(out, 5.0))}" fill="#cfd8dc" stroke="#263238" stroke-width="0.3"/>')
        for h in holes:
            if h[0] == "p":
                o.append(f'<polygon points="{P(path_flat(h[1], 5.0))}" fill="#ffffff" stroke="#263238" stroke-width="0.25"/>')
            else:
                o.append(f'<circle cx="{f(M + h[1])}" cy="{f(TOPM + h[2])}" r="{f(h[3])}" fill="#ffffff" stroke="#263238" stroke-width="0.25"/>')
        if n.startswith("보강판"):   # 10 × 10 조각: 가운데 인서트 구멍 아래에 짧은 이름만
            T((x0 + x1) / 2, y1 - 0.7, n.replace("보강판 ", ""), 1.5, "#0d47a1", 700, "middle")
            continue
        if n.startswith(("받침", "격벽", "지그")):   # SCD41 받침 조각·격벽 조각·지그: 이름만
            T((x0 + x1) / 2, (y0 + y1) / 2 + 0.6, n, 1.8, "#0d47a1", 700, "middle")
            continue
        for _sc, _mg in ((1.0, 3.0), (0.6, 1.5), (0.4, 1.0)):   # DXF와 같은 순서로 자리 찾기 (바깥선·창을 피함)
            _at = sheet_label_xy(n, holes, (x0, y0, x1, y1), _sc, _mg, strict=True, outline=out)
            if _at:
                break
        lx, ly = _at or ((x0 + x1) / 2, (y0 + y1) / 2)   # 이름: 구멍·창을 피한 자리 (자동)
        cx, cy = M + lx, TOPM + ly
        small = x1 - x0 < 30
        if _at and _sc < 1.0:   # 좁은 자리 (앞벽 발 따냄 옆, 바닥·뚜껑 통기구 사이): DXF처럼 작은 글자, 크기 숫자는 뺌
            T(cx, cy + 3.0 * _sc / 2, n, 3.0 * _sc * 1.15, "#0d47a1", 700, "middle", 'stroke="#fff" stroke-width="0.5" paint-order="stroke"')
            continue
        T(cx, cy, n, 2.4 if small else 3.4, "#0d47a1", 700, "middle", 'stroke="#fff" stroke-width="0.8" paint-order="stroke"')
        T(cx, cy + (2.8 if small else 3.6), f"{x1 - x0:.0f} × {y1 - y0:.0f}" if small else f"{x1 - x0:.1f} × {y1 - y0:.1f}", 1.8 if small else 2.4, "#455a64", 400, "middle", 'stroke="#fff" stroke-width="0.6" paint-order="stroke"')
    T(M, TOPM + SHEET_H + 7, f"판 이름 아래 숫자 = 외곽 (탭·걸림 탭까지 둘러싼 자를 크기, 이 배치 방향 가로 × 세로). 본체(탭·걸림 탭 뺀 판)는 조립도 F. 옆벽 오른 = 왼쪽 거울 (USB 구멍 없음).", 3, "#555")
    T(M, TOPM + SHEET_H + 12.5, "Z판: 판1·판2 걸림 탭 아래 테이프 힌지·선 컷아웃 + 아래 테이프 힌지 컷아웃 (판1 오른쪽, 판2 왼쪽), 판2·판3 테이프 힌지 2 쪽 옆면 0.5 들임 (테이프 자리), 판3 개구부 (" + SEN_WIN_TXT + "·ZE07·SHT45·SCD41). 앞벽 아래 = 스탠드 사다리꼴 컷아웃.", 3, "#555")
    for _b in DBL_BLOCKS[:1]:
        T(_b[0] + M, _b[3] + TOPM + 3.2, f"보강판 ×{DBL_PLACED} ({DBL_T:g}T {DBL_W:g} × {DBL_W:g}, {DBL_SETS}벌, 지지판 뒤 인서트 둘레)", 1.9, "#0d47a1", 700)
    T(M, TOPM + SHEET_H + 18, f"고정: 앞벽·옆벽·바닥 = 포맥스 접착제, 뚜껑·Z패널 어셈블리·TFT 지지판 = 끼움 (뺄 수 있음, 2026-12-05 사용자). 생성기 docs/gen_fold_case_draft.py (TOOL_D·TW_REAL·SHEET_ORDER). 3) = 가정", 3, "#555")
    o.append(svg_tool_mark(M, TOPM + SHEET_H + 25))
    o.append("</svg>")
    path = case_path("case-sheet-layout.svg")
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(o))
    print("wrote", path)


def jig_check():
    """테이프 힌지 지그 크기·자리 (2026-12-13)."""
    out = []
    for n, pth, _h, _w in jig_pieces():
        fo = path_flat(pth)
        xs, ys = [p[0] for p in fo], [p[1] for p in fo]
        out.append(f"{n} {max(xs) - min(xs):.2f} × {max(ys) - min(ys):.2f}")
    o_ = OUT_SHRINK
    t1 = (BW - HOLE_W - JIG_BAR_OVER[0]) - TOP_TX[1]   # 판1 아래 막대 끝 ↔ 판 아래 탭 (판 좌표)
    t2 = min((BW - JIG_BAR_OVER[1]) - TOP_TX[1], TOP_TX[0] - JIG_BAR_OVER[1])
    bad = [] if min(t1, t2) > 1.0 else [f"아래 막대 ↔ 판 아래 탭 {min(t1, t2):.1f}"]
    (WARN if bad else OKS).append(
        f"테이프 힌지 지그 4개 (2026-12-13 사용자): 펼친 간격 힌지1 {JIG_G1:g} (= 2 × TP, 걸림 탭 3 + 3 맞닿음) · 힌지2 {JIG_G2:g} (= GAP2). "
        + ", ".join(out) + f" (자를 선). 실제 = 기준면 (간격 폭·걸림 탭 아래·판 아래 끝)은 판 실제 면과 맞음 (자를 선 +{o_:g}), 컷아웃에 들어가는 면은 "
        f"판 컷아웃 실제보다 한쪽 {JIG_CLR:g} 작음. 아래 막대 ↔ 판 아래 탭 {min(t1, t2):.1f}, 힌지 2 옆면 들임 (Y 28.8~69.7)은 J2-위 아래 끝 {JIG_UP2_Y[0]:g} 아래만 걸침. "
        f"원판 {JIG_PLACED}개 배치" + ("; " + "; ".join(bad) if bad else ""))


def draw_tape_jig():
    """테이프 붙이는 그림 (build-manual용 검토): 판1·판2·판3 부품면 위로 펼침 + 지그 4개 자리."""
    S, ox, oy = 5.0, 60.0, 150.0
    x2, x3 = BW + JIG_G1, 2 * BW + JIG_G1 + JIG_G2
    W_ = max(1500, int(ox * 2 + (x3 + BW + 3) * S))
    sv = Svg(W_, 760)
    X = lambda x: ox + (x + 3) * S
    Y = lambda y: oy + (IH + 3 - y) * S
    sv.text(24, 40, "테이프 힌지 지그 4개 — 판1·판2·판3 부품면 위로 펼쳐 놓고 천 테이프 붙인 뒤 지그를 뗌 (2026-12-13)", 20, weight=700)
    sv.text(24, 66, f"펼친 간격 = 접었을 때 테이프가 건너는 길이: 힌지1 {JIG_G1:g} (2 × 판 두께, 걸림 탭 3 + 3 맞닿음, 접으면 판 등이 딱 붙음), "
            f"힌지2 {JIG_G2:g} (GAP2, 골접기). 지그는 테이프와 겹쳐도 됨 (뗌)", 13, "#455a64")
    sv.text(24, 86, "기준: J1-위 = 걸림 탭 아래 + 선 컷아웃, J2-위 = 판2·판3 걸림 탭 아래 계단, 아래 지그 = 판 아래 끝 (막대) + 컷아웃·틈 (기둥)", 13, "#455a64")
    rel = {"판1": (False, True), "판2": (True, False), "판3": (False, False)}
    for nm, x0 in (("판1", 0.0), ("판2", x2), ("판3", x3)):
        pts = [(X(x0 + u), Y(PH - v - V_TOP)) for u, v in panel_outline(0.0, 0.0, 1.0, rel[nm], rec=RECS[nm], top=PANEL_TOP[nm])]
        sv.poly(pts, "#eceff1", "#455a64", 1.4)
        sv.text(X(x0 + BW / 2), Y(40), nm + " (부품면)", 16, "#37474f", 700, "middle")
    cols = {"지그 J1-위": "#ef6c00", "지그 J1-아래": "#ef6c00", "지그 J2-위": "#1565c0", "지그 J2-아래": "#1565c0"}
    for n, pth, _h, _w in jig_pieces():
        x0 = BW if "J1" in n else x2 + BW
        fo = path_flat(pth, 10.0)
        sv.poly([(X(x0 + u), Y(v)) for u, v in fo], cols[n], cols[n], 1.2, 'fill-opacity="0.45"')
        xs, ys = [p[0] for p in fo], [p[1] for p in fo]
        top = "위" in n
        sv.text(X(x0 + (min(xs) + max(xs)) / 2), Y(max(ys)) - 8 if top else Y(min(ys)) + 18, f"{n.replace('지그 ', '')} {max(xs) - min(xs):.1f} × {max(ys) - min(ys):.1f}",
                12, cols[n], 700, "middle")
    sv.dim_h(X(BW), X(x2), Y(IH + 3) - 40, f"힌지1 {JIG_G1:g}", ext_from=Y(IH))
    sv.dim_h(X(x2 + BW), X(x3), Y(IH + 3) - 40, f"힌지2 {JIG_G2:g}", ext_from=Y(IH))
    yb = Y(-3) + 50
    for i, t in enumerate([
            "순서: ① 판을 부품면 위로 나란히 → ② J1-위·J1-아래를 힌지1 틈에, J2-위·J2-아래를 힌지2 틈에 끼움 (위 지그는 걸림 탭 아래에 닿게, 아래 지그 막대는 판 아래 끝에 닿게)",
            "③ 부품면(위)에 천 테이프를 붙임 (위·아래 두 곳, 2026-12-12 사용자 \"A. 한 면\", 지그 위로 지나가도 됨) → ④ 지그를 빼냄 → ⑤ 접음 (힌지1 산접기: 판 등이 맞닿음, 힌지2 골접기: GAP2)",
            f"크기 = 자를 선. 기준면 (간격 폭·걸림 탭 아래·판 아래 끝)은 실제가 판 실제 면과 맞게 +{OUT_SHRINK:g}, 컷아웃에 들어가는 면은 판 컷아웃 실제보다 한쪽 {JIG_CLR:g} 작게 (손으로 빼냄). "
            "지그 오목 모서리는 도그본 (판 모서리가 끝까지 닿음)"]):
        sv.text(24, yb + i * 22, t, 13, "#263238")
    sv.save("tape-jig.svg")


def report():
    print(f"안쪽 {IW:g} × {IH:g} × {ID:.2f}, 바깥 {OW:g} × {OH_T:g} × {OD:.2f} (폭 × 높이 × 깊이, 스탠드 {FOOT_H:g} {FOOT_NAME} 포함, 몸통 {OH:g})")
    print("판1 부품별 필요 판1 앞면 Z:")
    for lab, zl, zb, h, need in P1_ROWS:
        print(f"  {lab:16s} 뒤 {zl} {zb:5.1f} + {WIRE_CLR:g} + {h:5.2f} = {need:5.2f}" + (" (받아들임)" if lab in ACCEPT_TIGHT else ""))
    print("깊이 쌓기:")
    for name, t, zend, memo in DEPTH:
        print(f"  {name:28s} {t:6.2f}  끝 Z {'' if zend is None else f'{zend:6.2f}'}  {memo}")
    print(f"USB 구멍 Y {USB_Y:g} Z {USB_Z:.2f}, {USB_HOLE[1]:g} (Z) × {USB_HOLE[0]:g} (Y)")
    jig_check()
    WARN.extend("배선 그림: " + b for b in wiring_check())   # 판 사이 선은 경첩 구간 안
    cur, cur2 = count_crossings(WIRES), count_crossings(WIRES, "P2")
    OKS.append(f"배선 교차 (다른 색 선끼리 닿는 곳, 그림 기준): 판1 {cur} (~~옛 20 × 20 레인 13~~), 판2 {cur2}. 모듈에 납땜한 470µF 다리는 셈에서 뺌")
    print(f"겹침 검사: 경고 {len(WARN)}건")
    for w in WARN:
        print("  경고:", w)
    for o in OKS:
        print("  ok:", o)


if __name__ == "__main__":
    import sys
    sys.stdout.reconfigure(encoding="utf-8")
    _dxf = write_dxf()
    _good, _msg = dxf_readback(_dxf)
    (OKS if _good else WARN).append(f"DXF {os.path.basename(_dxf)} (R12, 코드 페이지 ANSI_949 한글, mm, 레이어 CUT = 자를 선 / LABEL·SHEET = 안 자름) 다시 읽기: {_msg}")
    _dwg_ok, _dwg_msg = dxf_to_dwg(_dxf)
    report()
    print(("  ok: " if _dwg_ok else "  알림: ") + _dwg_msg)
    _pv_ok, _pv_msg = dxf_preview(_dxf)
    print(("  ok: " if _pv_ok else "  알림: ") + _pv_msg)
    draw_top()
    draw_wiring()
    draw_wiring(tft_colors=True)
    draw_panel3_upright()
    draw_ze_pin_cut()
    draw_assembly()
    draw_sheet()
    draw_tape_jig()
