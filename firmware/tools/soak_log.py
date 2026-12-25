"""기기 상태를 오래 모아 오류를 분석 (24시간 시험용). GET만 씀, 토큰 필요 없음, 표준 라이브러리만.
  python soak_log.py collect <IP> <기록.jsonl> [--hours 24] [--every 30]   이어 쓰기, 끝나면 분석 출력
  python soak_log.py report <기록.jsonl>
"""
import argparse, json, sys, time, urllib.request
from collections import defaultdict

SENS = ("sen68", "scd41", "sht45", "ze07")
ERRS = ("nack", "crc", "timeout", "restarts")
VALS = ("pm1", "pm25", "pm4", "pm10", "voc_index", "nox_index", "hcho_ppb", "co2_ppm", "co_ppm", "temp_c", "rh", "wifi_rssi")
INFO = ("fw", "uptime_s", "sensors", "reset_reason", "boot_count", "brownout_count", "watchdog_count", "hub_online",
        "time_synced", "fan_clean", "link", "free_heap", "free_heap_min_boot", "heap_max_block", "net",
        "i2c_scan", "voc_debug")  # i2c_scan: 60초 주기 주소 점검, voc_debug: SEN68 원시값·VOC 학습 상태 (없는 펌웨어면 None)


def get(ip, path):
    with urllib.request.urlopen(f"http://{ip}{path}", timeout=8) as r:
        return json.load(r)


def hm(t):
    return time.strftime("%m-%d %H:%M:%S", time.localtime(t))


def collect(a):
    end = time.time() + a.hours * 3600
    while time.time() < end:
        t = time.time()
        row = {"t": round(t)}
        try:
            info, st = get(a.ip, "/api/info"), get(a.ip, "/api/status")
            row.update({k: info.get(k) for k in INFO})
            row["v"] = {k: st.get(k) for k in VALS}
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
    a = p.parse_args()
    if a.cmd == "collect":
        collect(a)
    report(a.file)
