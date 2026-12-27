"""기기 상태를 오래 모아 오류를 분석 (24시간 시험용). GET만 씀, 토큰 필요 없음, 표준 라이브러리만.
  python soak_log.py collect <IP> <기록.jsonl> [--hours 24] [--every 30]   이어 쓰기, 끝나면 분석 출력
  python soak_log.py report <기록.jsonl>
  python soak_log.py i2c <기록-i2c.jsonl>     I2C 사건 분석 (collect가 GET /api/i2c_log를 이어 읽어 옆 파일에 저장)
  python soak_log.py pull <IP> <파일.jsonl>    기기 안 점검 기록(GET /api/log)을 모두 받아 저장
"""
import argparse, json, os, sys, time, urllib.request
from collections import defaultdict

SENS = ("sen68", "scd41", "sht45", "ze07")
ERRS = ("nack", "crc", "timeout", "restarts")
VALS = ("pm1", "pm25", "pm4", "pm10", "voc_index", "nox_index", "hcho_ppb", "co2_ppm", "co_ppm", "temp_c", "rh", "wifi_rssi")
INFO = ("fw", "uptime_s", "sensors", "reset_reason", "boot_count", "brownout_count", "watchdog_count", "hub_online",
        "time_synced", "time_estimated", "fan_clean", "link", "free_heap", "free_heap_min_boot", "heap_max_block", "net",
        "i2c_scan", "voc_debug")  # i2c_scan: 60초 주기 주소 점검, voc_debug: SEN68 원시값·VOC 학습 상태 (없는 펌웨어면 None)
# 보정 오프셋 (0.4.2): 값(v)이 보정된 값이므로 기록에 함께 남김 (처음과 바뀔 때만 "off", 없는 펌웨어면 빈 dict)
OFFS = ("v5_offset_mv", "v33_offset_mv", "sen68_temp_offset_c", "sht45_temp_offset_c", "scd41_temp_offset_c",
        "sht45_rh_offset", "sen68_rh_offset", "scd41_rh_offset", "co2_offset_ppm", "pm_offset_ugm3", "hcho_offset_ppb",
        "co_offset_ppm")
# 측정 설정 (0.4.2): 표본 간격·경고 기준·점검 주기 등. "off"와 같이 처음·바뀔 때만 "set"
SETS = ("volt_sample_ms", "v5_low_mv", "v33_low_mv", "v33_high_mv", "sht45_period_s", "i2c_patrol_s",
        "i2c_patrol_fast_ms", "scd41_recover", "tft_panel", "tft_invert")


def get(ip, path):
    with urllib.request.urlopen(f"http://{ip}{path}", timeout=8) as r:
        return json.load(r)


def hm(t):
    return time.strftime("%m-%d %H:%M:%S", time.localtime(t))


def i2c_path(path):
    return path[:-6] + "-i2c.jsonl" if path.endswith(".jsonl") else path + "-i2c.jsonl"


class I2cTail:
    """/api/i2c_log를 이어 읽음. 기기가 재시작하면(boot_count 바뀜, restart 표시) 0번부터 다시"""

    def __init__(self, path):
        self.path, self.since, self.boot = path, None, None

    def pull(self, ip, boot, fetch=get):
        out = []
        if self.boot is not None and boot != self.boot:
            self.since = 0
        for _ in range(40):  # 한 번에 읽는 쪽 수 상한
            try:
                d = fetch(ip, "/api/i2c_log" + ("" if self.since is None else f"?since={self.since}"))
            except Exception:  # 없는 펌웨어(404)·끊김: 다음에 다시
                break
            now = time.time()
            if d.get("restart") or (d.get("lost") and self.since is not None):
                out.append({"t": round(now, 1), "boot": boot, "gap": d.get("lost", 0), "restart": bool(d.get("restart"))})
            for e in d["events"]:
                out.append({"t": round(now - ((d["now_ms"] - e[0]) & 0xFFFFFFFF) / 1000, 2), "boot": boot, "e": e})
            stuck = d["next"] == self.since
            self.since, self.boot = d["next"], boot
            if not d["more"] or stuck:
                break
        if out:
            with open(self.path, "a", encoding="utf-8") as f:
                f.writelines(json.dumps(x, ensure_ascii=False, separators=(",", ":")) + "\n" for x in out)


def i2c_report(path):
    rows = [json.loads(x) for x in open(path, encoding="utf-8") if x.strip()]
    ev = [r for r in rows if "e" in r]
    if not ev:
        print("I2C 사건 없음"); return
    print(f"I2C 사건 {len(ev)}개, {hm(ev[0]['t'])} ~ {hm(ev[-1]['t'])}, 놓친 것 {sum(r.get('gap', 0) for r in rows)}개, 부팅 {sorted({r['boot'] for r in ev})}")
    cnt, low, lows = defaultdict(int), {}, []
    co2 = fan = None
    ph, prev_boot = defaultdict(int), None
    for r in ev:
        t, (ms, kind, x, y) = r["t"], r["e"][:4]
        if r["boot"] != prev_boot:
            for name, a in low.items():
                lows.append((name, a, 0))
            low, co2, fan, prev_boot = {}, None, None, r["boot"]
        if kind == "scan":
            cnt["점검"] += 1
            if not x & 7 and not y & 8:
                cnt["점검 무응답"] += 1
        elif kind == "line":  # 쉬는 버스에서 LOW 시작·풀림
            if y == "low":
                low.setdefault(x.upper(), t)
            elif x.upper() in low:
                lows.append((x.upper(), low[x.upper()], t - low.pop(x.upper())))
        elif kind == "boot":
            print(f"  {hm(t)} 기기 부팅 {y} ({x})")
        elif kind == "restart":
            cnt[f"{x} 재초기화"] += 1
        elif kind == "state":
            print(f"  {hm(t)} {x} → {y}")
        elif kind == "recover" and y & 128:
            pass  # 부팅 때 복구 (정상)
        elif kind == "recover":
            cnt["버스 복구 풀림" if y & 2 else "버스 복구 그대로"] += 1
        elif kind == "action":
            print(f"  {hm(t)} 동작 {x} {y}")
        elif kind == "mode":
            print(f"  {hm(t)} 점검 간격 {y / 1000:g}초" + (" (문제)" if x & 1 else " (팬 청소)" if x & 2 else ""))
        elif kind == "co2":
            co2 = t
        elif kind == "fan":
            fan = t if x == "start" else None
            print(f"  {hm(t)} 팬 청소 {x}")
        elif kind == "err":
            cnt[f"{x} {y}"] += 1
            ph["CO2 새 값 뒤 " + ("모름" if co2 is None else f"{int((t - co2) // 5) * 5}초대")] += 1
            if fan is not None:
                cnt["팬 청소 중 오류"] += 1
        else:
            cnt[kind] += 1
    print("  " + ", ".join(f"{k} {v}" for k, v in sorted(cnt.items())))
    for name, t in low.items():
        lows.append((name, t, ev[-1]["t"] - t))
    print(f"  선 LOW {len(lows)}번" + (" (점검 간격만큼 오차)" if lows else ""))
    for name, t, d in sorted(lows, key=lambda q: q[1])[:60]:
        print(f"    {hm(t)} {name} LOW {d:.1f}초")
    if ph:  # 오류가 SCD41 측정 주기에 몰리는지
        print("  오류 시점: " + ", ".join(f"{k} {v}" for k, v in sorted(ph.items(), key=lambda q: -q[1])[:12]))


def estimated_spans(rows):
    """추정 시각 구간 (펌웨어 evlog.h Kind::Clock arg 2 "추정 시각으로 시작", 사용자 2026-12-26).
    arg 2 줄부터 다음 허브·화면 맞춤 줄(arg 0·1) 앞까지의 epoch는 꺼져 있던 시간만큼 늦음.
    그 맞춤 줄의 (epoch − data) = late_s → 구간 epoch에 더하면 보정. 맞춤이 없으면 late_s None
    돌려줌: [{"from": seq, "to": seq(포함), "boot":, "late_s":}]"""
    spans, cur = [], None
    for r in sorted(rows, key=lambda q: q[0]):
        if r[5] != "clock":
            if cur is not None:
                cur["to"] = r[0]
            continue
        if r[6] == 2:  # 새 추정 시작 (앞 구간이 안 닫혔으면 보정 값 모름)
            if cur is not None:
                spans.append(cur)
            cur = {"from": r[0], "to": r[0], "boot": r[2], "late_s": None}
        elif cur is not None:
            cur["late_s"] = r[4] - r[7] if r[4] and r[7] else None
            spans.append(cur)
            cur = None
    if cur is not None:
        spans.append(cur)
    return spans


def pull(a):
    """기기 안 점검 기록 전체. 한 줄 = [seq, 회차, 부팅, uptime_ms, epoch(0=모름), 종류, arg, data, 횟수, 마지막 ms]"""
    import collections
    rows, seq = [], 0
    while True:
        d = get(a.ip, f"/api/log?from={seq}")
        new = [r for r in d["records"] if r[0] >= seq]
        if d["records"] and not new:
            sys.exit("from이 무시됨 (0.4.1-ba96 이하 펌웨어)")
        rows += new
        if not d["more"]:
            break
        seq = d["next"]
    spans = estimated_spans(rows)
    with open(a.file, "w", encoding="utf-8") as f:
        f.write(json.dumps({"state": d["state"], "session": d["session"], "last_alive": d["last_alive"], "pulled": int(time.time()),
                            "estimated": spans}) + "\n")
        f.writelines(json.dumps(r) + "\n" for r in rows)
    print(f"{len(rows)}건 (번호 {d['first']}~{d['end']}), 상태 {d['state']}", dict(collections.Counter(r[5] for r in rows)))
    for sp in spans:  # 추정 시각 구간: epoch가 꺼져 있던 시간만큼 늦음
        late = "보정 값 모름 (맞춤 전)" if sp["late_s"] is None else f"{sp['late_s']}초 늦음 → epoch에 더해 보정"
        print(f"  추정 시각 구간: 번호 {sp['from']}~{sp['to']} (부팅 {sp['boot']}), {late}")


def collect(a):
    tail = I2cTail(i2c_path(a.file))
    end = time.time() + a.hours * 3600
    offs, sets, offs_at = None, None, 0
    while time.time() < end:
        t = time.time()
        row = {"t": round(t)}
        try:
            info, st = get(a.ip, "/api/info"), get(a.ip, "/api/status")
            row.update({k: info.get(k) for k in INFO})
            row["v"] = {k: st.get(k) for k in VALS}
            tail.pull(a.ip, info.get("boot_count"))
            if offs is None or t - offs_at >= 600:  # 보정 오프셋: 10분마다 확인, 처음·바뀐 때만 기록
                try:
                    cfg = get(a.ip, "/api/settings")
                    now = {k: cfg[k] for k in OFFS if k in cfg}
                    now_set = {k: cfg[k] for k in SETS if k in cfg}
                except Exception:
                    now = offs if offs is not None else {}
                    now_set = sets
                if now != offs:
                    row["off"] = now
                if now_set != sets:
                    row["set"] = now_set
                offs, sets, offs_at = now, now_set, t
        except Exception as e:  # 끊김도 기록
            row["err"] = f"{type(e).__name__}: {e}"[:120]
        with open(a.file, "a", encoding="utf-8") as f:
            f.write(json.dumps(row, ensure_ascii=False, separators=(",", ":")) + "\n")
        time.sleep(max(1, a.every - (time.time() - t)))


def report(path):
    rows = [json.loads(x) for x in open(path, encoding="utf-8") if x.strip()]
    good = [r for r in rows if "err" not in r]
    if not good:
        print("성공한 기록 없음", len(rows)); return
    print(f"기간 {hm(rows[0]['t'])} ~ {hm(rows[-1]['t'])} ({(rows[-1]['t']-rows[0]['t'])/3600:.1f}시간), 기록 {len(rows)}개, 응답 실패 {len(rows)-len(good)}개")
    tot, hours, events = defaultdict(int), defaultdict(lambda: defaultdict(int)), []
    for a, b in zip(rows, rows[1:]):
        if b["t"] - a["t"] > 120:
            events.append((a["t"], f"PC 기록 공백 {(b['t']-a['t'])/60:.0f}분"))
        if ("err" in b) != ("err" in a):
            events.append((b["t"], "응답 끊김 " + b["err"] if "err" in b else "응답 돌아옴"))
    for a, b in zip(good, good[1:]):
        reboot = b["boot_count"] != a["boot_count"] or b["uptime_s"] < a["uptime_s"]
        if reboot:
            events.append((b["t"], f"재시작 ({b['reset_reason']}, 부팅 {a['boot_count']}→{b['boot_count']}, 저전압 {b['brownout_count']}, 워치독 {b['watchdog_count']})"))
        h = time.strftime("%m-%d %H시", time.localtime(b["t"]))

        def add(key, x, y):  # 재시작하면 카운터가 0부터
            d = y if reboot else y - x
            tot[key] += d
            hours[h][key] += d
        for s in SENS:
            for k in ("ok",) + ERRS:
                add(f"{s}.{k}", a["link"][s][k], b["link"][s][k])
            if a["sensors"][s] != b["sensors"][s]:
                events.append((b["t"], f"{s} {a['sensors'][s]} → {b['sensors'][s]}"))
        for k in ("i2c_recoveries", "ze07_bad_frames"):
            add(k, a["link"][k], b["link"][k])
        for k in ("http_fail", "push_fail"):
            add(k, a["net"][k], b["net"][k])
        for k in ("hub_online", "time_synced"):
            if a[k] != b[k]:
                events.append((b["t"], f"{k} {a[k]} → {b[k]}"))
        if a["fan_clean"]["last_epoch"] != b["fan_clean"]["last_epoch"]:
            events.append((b["t"], "팬 자동 세정"))
    for r in rows:  # 보정 오프셋 (0.4.2): 값은 보정된 값
        if "off" in r:
            nz = {k: v for k, v in r["off"].items() if v}
            events.append((r["t"], "보정 오프셋 " + (", ".join(f"{k} {v}" for k, v in nz.items()) or "모두 0")))
        if "set" in r:
            events.append((r["t"], "측정 설정 " + ", ".join(f"{k} {v}" for k, v in r["set"].items())))
    for s in SENS:
        print(f"{s:6} 성공 {tot[s+'.ok']}, " + ", ".join(f"{k} {tot[s+'.'+k]}" for k in ERRS))
    print(", ".join(f"{k} {tot[k]}" for k in ("i2c_recoveries", "ze07_bad_frames", "http_fail", "push_fail")))
    heap = [r["free_heap"] for r in good]
    print(f"free_heap 처음 {heap[0]} 끝 {heap[-1]} 최소 {min(heap)}, 부팅 뒤 최소 {good[-1]['free_heap_min_boot']}, 가장 큰 블록 최소 {min(r['heap_max_block'] for r in good)}")
    print("값: 최소 / 평균 / 최대 / 기록 사이 최대 변화 / 빈 값")
    for k in VALS:
        v = [r["v"][k] for r in good]
        n = [x for x in v if x is not None]
        if n:
            jump = max((abs(y - x) for x, y in zip(n, n[1:])), default=0)
            print(f"  {k:9} {min(n)} / {sum(n)/len(n):.2f} / {max(n)} / {jump:.2f} / {len(v)-len(n)}")
        else:
            print(f"  {k:9} 값 없음")
    print("시간별 오류 (0인 시간은 생략, missing 센서는 재시도 NACK 포함)")
    for h, d in hours.items():
        bad = {k: x for k, x in d.items() if x and not k.endswith(".ok")}
        if bad:
            print(f"  {h}: " + ", ".join(f"{k} {x}" for k, x in bad.items()))
    events.sort()
    print(f"사건 {len(events)}개")
    for t, e in events[:150]:
        print(f"  {hm(t)} {e}")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    p = argparse.ArgumentParser()
    sp = p.add_subparsers(dest="cmd", required=True)
    c = sp.add_parser("collect")
    c.add_argument("ip"); c.add_argument("file")
    c.add_argument("--hours", type=float, default=24); c.add_argument("--every", type=float, default=30)
    sp.add_parser("report").add_argument("file")
    q = sp.add_parser("pull")
    q.add_argument("ip")
    q.add_argument("file")
    sp.add_parser("i2c").add_argument("file")
    a = p.parse_args()
    if a.cmd == "collect":
        collect(a)
    if a.cmd == "pull":
        pull(a)
    elif a.cmd == "i2c":
        i2c_report(a.file)
    else:
        report(a.file)
        if os.path.exists(i2c_path(a.file)):
            i2c_report(i2c_path(a.file))
