#!/usr/bin/env python3
"""실시간 웹 화면(web/view.html) PC 확인용 가짜 측정기. 표준 라이브러리만 사용. 127.0.0.1에만 열림.

실행 (firmware에서): python tools/web_fake.py [--port 8770]
- 한 번에 요청 하나만 처리 (펌웨어 WebServer처럼), 펌웨어와 같은 gzip·CSP로 보냄
- 상황 바꾸기: http://127.0.0.1:8770/_mode?m=<이름>
    normal    정상              alert     경고·위험 값 섞임      warmup  켠 직후 (예열·학습)
    fault     센서 오류 세 종류    missing   센서 두 개 없음        null    모든 값 null
    down      연결을 바로 끊음     slow      응답을 10초 늦게       bad     JSON이 아닌 응답
    ignore    센서 값 무시 (SEN68·ZE07, 전압 둘)
    mix       예열·오류·없음·경고가 섞임 (리뷰 그림)
    ap        설정 모드 ("/"는 설정 페이지 흉내, "/view"만 측정값)
"""
import argparse
import gzip
import json
import math
import pathlib
import random
import select
import sys
import time
from http.server import BaseHTTPRequestHandler, HTTPServer
from urllib.parse import parse_qs, urlparse

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import web_gen  # noqa: E402

START = time.time()
MODE = "normal"
COUNT: dict = {}
DROP_IDLE = True
PM = ("pm1", "pm25", "pm4", "pm10")

THRESHOLDS = {
    "temp": ("out", [18, 28], [16, 32]), "rh": ("out", [30, 70], [20, 80]), "pm1": ("over", [50], [75]),
    "co2": ("over", [1000], [2000]), "pm25": ("over", [50], [75]), "co": ("over", [10], [25]),
    "pm10": ("over", [100], [150]), "voc": ("over", [150], [250]), "nox": ("over", [20], [150]),
    "hcho": ("over", [81], [171]),
}


def status() -> dict:
    t = time.time() - START

    def w(base, amp, dec, period=60):
        v = base + amp * math.sin(t / period * 6.28) + random.uniform(-amp, amp) * 0.15
        return round(v, dec) if dec else round(v)

    d = {"pm1": w(6, 2, 1), "pm25": w(9, 3, 1), "pm4": w(10, 3, 1), "pm10": w(11, 3, 1), "voc_index": w(102, 15, 0),
         "nox_index": 1, "hcho_ppb": w(24, 4, 1), "co2_ppm": w(640, 60, 0), "co_ppm": w(0.4, 0.2, 1),
         "temp_c": w(23.4, 0.4, 2), "rh": w(42, 2, 1), "temp_source": "sht45", "wifi_rssi": -58,
         "status": {"sen68": "ok", "scd41": "ok", "sht45": "ok", "ze07": "ok"}, "ignored": ["v5", "v3v3_sensor"], "warmup_s": {}, "learning": [],
         "uptime_s": int(t) + 11520, "hub_registered": False, "time_synced": False, "time_estimated": True}
    if MODE == "alert":
        d.update(co2_ppm=w(1450, 60, 0), pm25=w(82, 3, 1), voc_index=w(300, 20, 0), nox_index=w(40, 5, 0), temp_c=28.6)
    elif MODE == "warmup":
        d.update({k: None for k in PM + ("hcho_ppb", "co_ppm", "co2_ppm")})
        d["warmup_s"] = {"pm": 21, "hcho": 583, "co2": 4, "co": 150}
        d["learning"] = ["voc", "nox"]
        d["status"].update(sen68="warmup", scd41="warmup", ze07="warmup")
        d["uptime_s"] = int(t) % 60
    elif MODE == "mix":  # 리뷰 그림용: 예열·오류·없음·경고가 한 화면에
        d.update(co2_ppm=None, co_ppm=None, hcho_ppb=None, pm25=w(62, 2, 1), temp_source="sen68", learning=["nox"])
        d["warmup_s"] = {"co": 150, "hcho": 583}
        d["status"].update(sen68="warmup", scd41="error", sht45="missing", ze07="warmup")
    elif MODE == "fault":
        d.update({k: None for k in PM + ("voc_index", "nox_index", "hcho_ppb", "co_ppm", "co2_ppm")})
        d["status"].update(sen68="error", scd41="error", ze07="error")
    elif MODE == "ignore":
        d.update({k: None for k in PM + ("voc_index", "nox_index", "hcho_ppb", "co_ppm")})
        d["status"].update(sen68=None, ze07=None)
        d["ignored"] = ["sen68", "ze07", "v5", "v3v3_sensor"]
    elif MODE == "missing":
        d.update(co2_ppm=None, temp_source="sen68")
        d["status"].update(scd41="missing", sht45="missing")
    elif MODE == "null":
        d.update({k: None for k in d if k.endswith(("_c", "_ppm", "_ppb", "_index")) or k in PM + ("rh",)}, temp_source=None)
        d["status"] = {k: "missing" for k in d["status"]}
    return d


def info() -> dict:
    s = status()
    err = {"sen68": "status", "scd41": "nack", "ze07": "no_signal"} if MODE in ("fault", "mix") else {}
    return {"fw": "0.4.1-fake", "uptime_s": s["uptime_s"], "device_id": "a1b2", "hostname": "aqmon-a1b2",
            "sensors": s["status"], "fan_state": "stopped" if MODE == "fault" else "ok",
            "link": {k: {"last_error": err.get(k)} for k in s["status"]}}


def settings() -> dict:
    return {"thresholds": {k: {"cond": c, "warn": a, "danger": b} for k, (c, a, b) in THRESHOLDS.items()}}


def page() -> tuple:
    html = web_gen.source()
    return gzip.compress(html, 9, mtime=0), web_gen.csp(html)


class H(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    timeout = 5  # 요청을 안 보내는 연결 (펌웨어 HTTP_MAX_DATA_WAIT)

    def handle(self):
        # 펌웨어 Server::dropIdle: 요청을 안 보내는 연결은 뒤에 기다리는 연결이 있으면 1초 뒤 닫음 (없으면 5초)
        t0 = time.time()
        while DROP_IDLE and not select.select([self.connection], [], [], 0.05)[0]:
            waited = time.time() - t0
            if waited > 5 or (waited > 1 and select.select([self.server], [], [], 0)[0]):
                return
        super().handle()

    def log_message(self, *a):
        pass

    def reply(self, body: bytes, ctype: str, extra=None, code: int = 200) -> None:
        self.close_connection = True
        try:
            self.send_response(code)
            head = {"Content-Type": ctype, "Content-Length": str(len(body)), "Connection": "close"}
            for k, v in {**head, **(extra or {})}.items():
                self.send_header(k, v)
            self.end_headers()
            self.wfile.write(body)
        except OSError:
            pass  # 브라우저가 먼저 끊음

    def do_GET(self):
        global MODE
        u = urlparse(self.path)
        if u.path == "/_mode":
            MODE = parse_qs(u.query).get("m", ["normal"])[0]
            return self.reply(MODE.encode(), "text/plain")
        if u.path == "/_count":  # 경로별 요청 수
            return self.reply(json.dumps(COUNT).encode(), "application/json")
        COUNT[u.path] = COUNT.get(u.path, 0) + 1
        api = {"/api/status": status, "/api/info": info, "/api/settings": settings}.get(u.path)
        if api:
            if MODE == "down":
                self.close_connection = True
                return None
            if MODE == "slow":
                time.sleep(10)
            return self.reply(b"<html>" if MODE == "bad" else json.dumps(api()).encode(), "application/json")
        if u.path == "/view" or (u.path == "/" and MODE != "ap"):
            gz, csp = page()
            return self.reply(gz, "text/html; charset=utf-8",
                              {"Content-Encoding": "gzip", "Cache-Control": "no-store", "X-Content-Type-Options": "nosniff",
                               "Referrer-Policy": "no-referrer", "Content-Security-Policy": csp})
        if u.path == "/":
            return self.reply("<!doctype html><meta charset=utf-8><h3>AQMON-A1B2 Wi-Fi 설정</h3>"
                              "<p><a href=/view>측정값 보기</a></p>".encode(), "text/html; charset=utf-8")
        return self.reply(b'{"error":"not found"}', "application/json", code=404)


def main() -> None:
    global DROP_IDLE
    ap = argparse.ArgumentParser(description="웹 화면 확인용 가짜 측정기")
    ap.add_argument("--port", type=int, default=8770)
    ap.add_argument("--no-drop-idle", action="store_true", help="쉬는 연결을 5초 붙잡는 원래 WebServer 동작")
    a = ap.parse_args()
    DROP_IDLE = not a.no_drop_idle
    print(f"http://127.0.0.1:{a.port}/  (상황: /_mode?m=normal|alert|warmup|fault|missing|null|down|slow|bad|ap)", flush=True)
    HTTPServer(("127.0.0.1", a.port), H).serve_forever()


if __name__ == "__main__":
    main()
