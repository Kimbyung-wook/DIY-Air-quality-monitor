# -*- coding: utf-8 -*-
"""검사 결과 → Markdown (README.md 의 결과 절 또는 result-<tag>.md). check_assembly.py 가 부름."""
import datetime
import os

from check_assembly import fmt, path_verdict, verdict, VERDICTS


def results_md(report, render_prefix="render/", tag=""):
    g = report["g"]
    L = []
    a = L.append
    a(f"- 생성기: `docs/gen_fold_case_draft.py` 커밋 **{report['source']}** (git 에서 꺼내 읽기만), "
      f"모양 **{'가공 보정 후 실제' if report['mode'] == 'real' else '자를 선 그대로'}**, TFT 점퍼 **{'있음' if report['jumper'] else '없음'}**, "
      f"부품 {len(report['items'])}개, 검사 {report['time']:.0f} s ({datetime.date.today().isoformat()})")
    a(f"- 바깥 (생성기): {g.OW:g} × {g.OD:g} × {g.OH_T:g} (폭 × 깊이 × 높이, 스탠드 포함), 판1 앞면 Z {g.Z_P1:g}, 판3 앞면 Z {g.Z_P3:g}")
    fin = report["final"]
    a("")
    a("### (a) 최종 조립 상태 (모든 쌍 교차 부피)")
    a("")
    a("판정: **간섭** = 두꺼운 겹침 · **끼임** = 면끼리 얇게 (≤ 0.3) 겹침 · **모서리 눌림** = 끼우는 판 모서리가 둥근 홈 끝·구멍 모서리를 누름 "
      "(보정 규칙 3 \"판 끝 모서리 살짝 눌림\", 두 치수 ≤ 0.8 가는 조각) · **허용** = 사용자가 그대로 두기로 한 겹침 (레인 듀폰 ↔ 테이프 힌지 1 2026-12-12, 격벽 탭 ↔ 판1 슬롯 끝 2026-12-13) · **의도** = 꽂힘. 0.01 mm³ 이하·두께 0.02 이하 = 맞닿음 (안 셈)")
    a("")
    a("| 판정 | 건수 |")
    a("|---|---|")
    for k in VERDICTS:
        a(f"| {k} | {sum(1 for f in fin if verdict(f[2], f[3]) == k)} |")
    a("")
    if fin:
        a("| 판정 | 쌍 | 부피 mm³ | 두께 | 자리 |")
        a("|---|---|---|---|---|")
        for x, y, o, why in sorted(fin, key=lambda f: (VERDICTS.index(verdict(f[2], f[3])), -f[2][0])):
            a(f"| {verdict(o, why)} | {x.name} ↔ {y.name} | {o[0]:.2f} | {o[1]:.2f} | {o[3]} |")
    a("")
    a("### (b) 조립 순서 단계별 경로 (0.5 간격으로 옮기며 움직이는 덩어리 ↔ 이미 있는 것)")
    a("")
    a("| 단계 | 경로 (옮김 X, Y, Z) | 결과 | 닿음 (판정 · 쌍 · 최대 부피 · 처음 위치) |")
    a("|---|---|---|---|")
    fm = report["finmap"]
    for title, path, memo, hits, grp in report["steps"]:
        if path is None:
            a(f"| {title} | — | — | {memo} |")
            continue
        rows = []
        bad = 0
        for (m, s), h in sorted(hits.items(), key=lambda kv: -kv[1][0]):
            pv = path_verdict(h, fm.get((m, s)), (m, s))
            bad += pv == "간섭"
            rows.append(f"{pv} · {m} ↔ {s} · {h[0]:.2f} · {fmt(h[2])}")
        res = "**간섭 %d쌍**" % bad if bad else "ok"
        pth = (f"하우징 {len(path)}개 각각, 예 {next(iter(path))}: " + " → ".join(fmt(p) for p in next(iter(path.values())))) if isinstance(path, dict) else " → ".join(fmt(p) for p in path)
        wh = report.get("wire_hits", {}).get(title)
        if wh is not None:
            rows += [f"선 (중심 꺾은선 근사) · {w} ↔ {s_} · 반지름 안으로 {dep:.2f} · {fmt(d)}" for (w, s_), (dep, d) in sorted(wh.items())] or ["선: 없음"]
        a(f"| {title} | {pth} | {res} | {'<br>'.join(rows) if rows else '없음'} |")
    a("")
    if "wall_insert" in report:
        wi = report["wall_insert"]
        a("### (b'') 격벽 탭을 판1 슬롯에 꽂음 (패널 어셈블리 접기 전, 앞에서)")
        a("")
        a("- 결과: " + ("**ok** (닿음 없음)" if not wi else "; ".join(f"{path_verdict(h, fm.get(k), k)} · {k[0]} ↔ {k[1]} · {h[0]:.2f} mm³ 두께 {h[1]:.2f}" for k, h in wi.items())))
        a("")
    if "jig" in report:
        jr = report["jig"]
        a("### (b''') 테이프 힌지 지그 4개 (패널 어셈블리 접기 전, 판1·판2·판3 부품면 위로 펼침)")
        a("")
        a("- 펼친 간격 = 판 실제 옆면 사이 힌지1 2 × TP, 힌지2 GAP2 (지그 기준면이 판 실제 면에 맞닿음). 테이프 힌지 축은 곧은 축 근사, 선은 뺌")
        a("- 겹침: " + ("**없음**" if not jr["hits"] else "; ".join(f"{k[0]} ↔ {k[1]} {o[0]:.2f} mm³ 두께 {o[1]:.2f} ({o[4]})" for k, o in jr["hits"].items())))
        a("- 판까지 거리 (0 = 기준면 맞닿음): " + ", ".join(f"{j} ↔ {p} {d:.2f}" for (j, p), d in sorted(jr["dist"].items())))
        a("")
    if "p3_order" in report:
        a("### (b'''') 판3 붙이는 순서 (SHT45 + SEN6x 묶음 → GH 플러그 → SEN68, 패널 어셈블리 접기 전)")
        a("")
        for t3, h3 in report["p3_order"].items():
            a(f"- {t3}: " + ("**ok** (닿음 없음)" if not h3 else "; ".join(f"{path_verdict(h, fm.get(k), k)} · {k[0]} ↔ {k[1]} · {h[0]:.2f} mm³ 두께 {h[1]:.2f}" for k, h in h3.items())))
        if "p3_down_min" in report:
            d = report["p3_down_min"]
            a(f"- 곧게 내릴 때 가장 가까운 거리: {d[0]:.2f} ({d[1]} ↔ {d[2]})")
        if "fold_min" in report:
            d = report["fold_min"]
            a(f"- 테이프 힌지 2를 접는 동안 (0~90°) 판3 부품 ↔ 판2 부품 가장 가까운 거리: {d[0]:.2f} ({d[1]} ↔ {d[2]}, {d[3]}°, 근사 회전축)")
        a("")
    if "p1_real" in report:
        a("### 판1 실물 (생성기 a48b5cd: 브레드보드·HW-764·470µF) 거리")
        a("")
        for k, v in report["p1_real"].items():
            a(f"- {k}: {v[0]:.2f} ({v[1]})")
        a("")
    if "pen" in report:
        a("### 터치펜 거리 (생성기 0dd6a2a pen_check와 비교)")
        a("")
        for k, v in report["pen"].items():
            a(f"- {k}: {v[0]:.2f} ({v[1]})")
        a("")
    if "solder" in report:
        a("### 직접 납땜 TFT 거리 (생성기 238e0d6 tft_solder_check와 비교)")
        a("")
        for k, v in report["solder"].items():
            a(f"- {k}: {v[0]:.2f} ({v[1]})")
        a("")
    fh = report["fold"]
    a("### (b') 테이프 힌지 2 (판2–판3) 접기, 근사")
    a("")
    a("판3 + 판3 부품을 판 왼쪽 가장자리 (X 0, Z 판2 뒷면–판3 앞면 가운데) Y축으로 5°~175° 돌리며 판2 + 판2 부품과 교차. "
      "천 테이프 힌지이라 실제 회전축은 움직임 → 근사. 판3 ↔ 판2 판끼리는 뺌.")
    a("")
    if not fh:
        a("- 결과: **ok** (겹침 없음)")
    for (m, s), (v, d, ang, at, kind) in fh.items():
        a(f"- {m} ↔ {s}: {v:.1f} mm³ 두께 {d:.2f} ({kind}), 각 {ang}°, {at}")
    a("")
    return "\n".join(L)


def write(report, path):
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("# 케이스 3D 조립 검사 결과\n\n" + results_md(report) + "\n")
    print("결과", os.path.basename(path))
