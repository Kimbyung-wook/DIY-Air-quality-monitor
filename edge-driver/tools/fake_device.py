#!/usr/bin/env python3
"""가짜 공기질 측정기 (ESP32 펌웨어 HTTP API 흉내). Python 표준 라이브러리만 사용.

펌웨어 HTTP API(docs/spec/design.md DES-NET-03·04)를 흉내 낸다:
  GET  /api/status            측정값 JSON (값이 조금씩 흔들림)
  GET  /api/info              펌웨어 버전, 가동시간, 센서 상태, SCD41 변종, 전압
  GET  /api/settings          설정
  POST /api/settings          (토큰) 설정 변경
  POST /api/calibrate/co2     (토큰) FRC 흉내: 202 running → 2초 뒤 /api/info frc done, 진행 중이면 409
  POST /api/subscribe         (토큰) {"host","port","time"?} 등록 → 파일에 저장 (재시작해도 유지).
                              time(허브 시각, 2024년 이후 정수)이 5초 넘게 어긋나면 맞추고 time_set: true
  DELETE /api/subscribe       (토큰) 등록 해제
  POST /api/pair              (토큰 없음) 허브 연결 창이 열려 있을 때만 {"token": ...} 한 번, 아니면 403
                              (REQ-SEC-11·12, DEC-SEC-06. 창은 콘솔 'pair'로 2분)
토큰은 X-Auth-Token 헤더. 틀리면 401. 틀린 토큰·닫힌 창의 /api/pair가 60초에 5번 넘으면 60초 동안 429 (REQ-SEC-09).
드라이버는 16진수 32자 토큰만 받아 저장하므로 페어링 시험은 --token에 32자 hex를 넣음.

실행:
  python edge-driver/tools/fake_device.py --port 8080 --token test-token --id a1b2
  (장비 2대 흉내: 포트·--id·--sub-file을 다르게 해서 두 번 실행)
콘솔 명령 (Enter):
  push [센서]       등록된 주소로 POST /push {"event":"sensor_error","value":센서}
  err <센서>        센서 오류로 바꿈 (status=error, 그 센서 값 null) + sensor_error push
  ok <센서>         센서 정상으로 (오류였으면 sensor_ok push)
  null <키>         값 하나를 null로 (예: null co2_ppm), 'null -' 로 해제
  set <키> <값>     값 고정 (예: set co2_ppm 1800)
  chunked on|off    응답을 Transfer-Encoding: chunked로
  status            현재 /api/status 출력
  sub               등록된 구독 주소
  pair              허브 연결 창 2분 열기 (측정기 [허브 연결] 2초 흉내)
  reboot            재시작 흉내: 가동시간·허브 시각을 0으로 (구독은 유지)
  unsub             구독을 잃은 것처럼 지움 (드라이버가 다시 구독하는지 시험)
  quit
mDNS 광고는 하지 않음 → 앱 검색으로는 기기가 안 생김 (DEC-ST-06). 예전에 만든 수동 기기의 '기기 IP' preference에 'PC IP:포트'를 넣어 시험.
"""
import argparse
import json
import pathlib
import random
import threading
import time
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

SENSOR_KEYS = {
    "sen68": ["pm1", "pm25", "pm4", "pm10", "voc_index", "nox_index", "hcho_ppb"],
    "scd41": ["co2_ppm"],
    "sht45": ["temp_c", "rh"],
    "ze07": ["co_ppm"],
}

BASE = {
    "pm1": 3.2, "pm25": 5.1, "pm4": 6.0, "pm10": 6.8,
    "voc_index": 102, "nox_index": 1, "hcho_ppb": 12.5,
    "co2_ppm": 612, "co_ppm": 0.4, "temp_c": 23.41, "rh": 42.3,
}


class Device:
    def __init__(self, token: str, sub_file: pathlib.Path, device_id: str = "a1b2"):
        self.lock = threading.Lock()
        self.token = token
        self.device_id = device_id  # 펌웨어: MAC 끝 4자리 소문자 hex (DEC-NET-04)
        self.start = time.time()
        self.status = {k: "ok" for k in SENSOR_KEYS}
        self.fixed: dict = {}
        self.nulls: set = set()
        self.chunked = False
        self.sub_file = sub_file
        self.sub = None
        if sub_file.exists():
            try:
                self.sub = json.loads(sub_file.read_text(encoding="utf-8"))
            except ValueError:
                self.sub = None
        # 펌웨어 키 (fw-integration 2026-12-03). thresholds는 생략
        self.settings = {
            "screen_timeout_s": 60, "brightness_pct": 70, "always_on": False,
            "altitude_m": 50, "sen68_temp_offset_c": 0.0, "v5_scale": 1.0, "v33_scale": 1.0,
        }
        self.time_offset = None  # 허브 시각 - 로컬 시각 (DEC-NET-02, 받기 전 None)
        self.frc = {"status": "none", "correction_ppm": None}
        self.pair_until = 0.0          # 허브 연결 창 닫히는 시각 (time.time), 0 = 닫힘
        self.fails: list = []          # 토큰 오답 시각 (오답 제한 흉내)
        self.locked_until = 0.0

    def locked(self) -> bool:
        return time.time() < self.locked_until

    def on_fail(self) -> None:
        now = time.time()
        self.fails = [t for t in self.fails if now - t < 60] + [now]
        if len(self.fails) > 5:
            self.locked_until = now + 60
            self.fails = []

    def epoch(self):
        return None if self.time_offset is None else int(time.time() + self.time_offset)

    def set_time(self, t: int) -> bool:
        """장치 시각이 없거나 5초 넘게 어긋날 때만 맞춤 → 맞췄으면 True"""
        now = self.epoch()
        if now is not None and abs(now - t) <= 5:
            return False
        self.time_offset = t - time.time()
        return True

    def uptime(self) -> int:
        return int(time.time() - self.start)

    def status_doc(self) -> dict:
        with self.lock:
            doc = {}
            for k, v in BASE.items():
                if k in self.fixed:
                    doc[k] = self.fixed[k]
                elif isinstance(v, int):
                    doc[k] = max(1, v + random.randint(-3, 3))
                else:
                    doc[k] = round(max(0.0, v * random.uniform(0.9, 1.1)), 2)
            for sensor, keys in SENSOR_KEYS.items():
                if self.status[sensor] != "ok":
                    for k in keys:
                        doc[k] = None
            for k in self.nulls:
                doc[k] = None
            doc["wifi_rssi"] = -58 + random.randint(-3, 3)
            doc["status"] = dict(self.status)
            doc["uptime_s"] = self.uptime()
            doc["hub_registered"] = self.sub is not None
            doc["time_synced"] = self.time_offset is not None
            return doc

    def info_doc(self) -> dict:
        return {
            "fw": "fake-0.2", "uptime_s": self.uptime(),
            "device_id": self.device_id, "hostname": f"aqmon-{self.device_id}",
            "sensors": dict(self.status), "scd41_variant": "SCD41",
            "supply": {"v5": 4.97, "v5_min": 4.81, "v5_max": 5.02,
                       "v3v3_sensor": 3.30, "v3v3_sensor_min": 3.28, "v3v3_sensor_max": 3.31},
            "time_synced": self.time_offset is not None, "epoch": self.epoch(),
            "hub_registered": self.sub is not None, "frc": dict(self.frc),
        }

    def save_sub(self) -> None:
        if self.sub:
            self.sub_file.write_text(json.dumps(self.sub), encoding="utf-8")
        elif self.sub_file.exists():
            self.sub_file.unlink()

    def push(self, event: str, value, retries: int = 1) -> str:
        sub = self.sub
        if not sub:
            return "구독 없음"
        body = json.dumps({"event": event, "value": value, "ts": self.uptime()}).encode()
        url = f"http://{sub['host']}:{sub['port']}/push"
        last = ""
        for _ in range(retries + 1):  # 실패 시 1회 재시도 (DES-NET-04)
            try:
                req = urllib.request.Request(url, data=body, method="POST",
                                             headers={"Content-Type": "application/json"})
                with urllib.request.urlopen(req, timeout=3) as r:
                    return f"{url} → {r.status}"
            except (urllib.error.URLError, OSError) as e:
                last = f"{url} 실패: {e}"
        return last


def make_handler(dev: Device):
    class H(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def log_message(self, fmt, *args):
            print(f"[http] {self.client_address[0]} {fmt % args}")

        def send_json(self, code: int, doc) -> None:
            body = json.dumps(doc, ensure_ascii=False).encode()
            self.send_response(code)
            self.send_header("Content-Type", "application/json")
            self.send_header("Connection", "close")
            if dev.chunked:
                self.send_header("Transfer-Encoding", "chunked")
                self.end_headers()
                for i in range(0, len(body), 40):
                    part = body[i:i + 40]
                    self.wfile.write(f"{len(part):x}\r\n".encode() + part + b"\r\n")
                self.wfile.write(b"0\r\n\r\n")
            else:
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)
            self.close_connection = True

        def read_json(self):
            n = int(self.headers.get("Content-Length") or 0)
            raw = self.rfile.read(n) if n else b""
            if not raw:
                return {}
            try:
                return json.loads(raw)
            except ValueError:
                return None

        def authed(self) -> bool:
            if dev.locked():
                self.send_json(429, {"error": "locked", "retry_after_s": int(dev.locked_until - time.time()) + 1})
                return False
            if self.headers.get("X-Auth-Token") == dev.token:
                return True
            dev.on_fail()
            self.send_json(401, {"error": "unauthorized"})
            return False

        def pair(self) -> None:
            self.read_json()
            if dev.locked():
                self.send_json(429, {"error": "locked", "retry_after_s": int(dev.locked_until - time.time()) + 1})
            elif time.time() < dev.pair_until:
                dev.pair_until = 0.0  # 한 번만
                print(f"[fake] 허브 연결: {self.client_address[0]}에 토큰을 건넴 (창 닫음)")
                self.send_json(200, {"token": dev.token})
            else:
                dev.on_fail()
                self.send_json(403, {"error": "허브 연결 대기 중이 아님"})

        def do_GET(self):
            if self.path == "/api/status":
                self.send_json(200, dev.status_doc())
            elif self.path == "/api/info":
                self.send_json(200, dev.info_doc())
            elif self.path == "/api/settings":
                self.send_json(200, dev.settings)
            else:
                self.send_json(404, {"error": "not found"})

        def do_POST(self):
            if self.path == "/api/pair":
                self.pair()
                return
            if self.path not in ("/api/settings", "/api/calibrate/co2", "/api/subscribe"):
                self.send_json(404, {"error": "not found"})
                return
            if not self.authed():
                return
            doc = self.read_json()
            if not isinstance(doc, dict):
                self.send_json(400, {"error": "bad json"})
                return
            if self.path == "/api/settings":
                unknown = [k for k in doc if k not in dev.settings]
                if unknown:  # 펌웨어: 모르는 키가 하나라도 있으면 아무것도 안 바꿈
                    self.send_json(400, {"error": f"unknown key: {unknown[0]}"})
                    return
                dev.settings.update(doc)
                self.send_json(200, dev.settings)
            elif self.path == "/api/calibrate/co2":
                ppm = doc.get("ppm")
                if not isinstance(ppm, (int, float)) or not 400 <= ppm <= 2000:
                    self.send_json(400, {"error": "ppm 400..2000"})
                    return
                if dev.frc["status"] == "running":
                    self.send_json(409, {"error": "frc running"})
                    return
                print(f"[fake] FRC 요청 {ppm}ppm (흉내만, 2초 뒤 done)")
                dev.frc = {"status": "running", "correction_ppm": None}
                threading.Timer(2, lambda: dev.frc.update(status="done", correction_ppm=0)).start()
                self.send_json(202, {"ok": True, "ppm": ppm, "status": "running"})
            else:
                host, port = doc.get("host"), doc.get("port")
                if not isinstance(host, str) or not isinstance(port, int) or not 0 < port < 65536:
                    self.send_json(400, {"error": "host, port required"})
                    return
                t = doc.get("time")
                if t is not None and (type(t) is not int or t < 1704067200):
                    self.send_json(400, {"error": "time must be integer epoch >= 2024-01-01"})
                    return
                dev.sub = {"host": host, "port": port}
                dev.save_sub()
                time_set = dev.set_time(t) if t is not None else False
                print(f"[fake] 구독 등록 {host}:{port}, 허브 시각 {t} → 맞춤 {time_set}")
                self.send_json(200, {"ok": True, "host": host, "port": port, "time_set": time_set})

        def do_DELETE(self):
            if self.path != "/api/subscribe":
                self.send_json(404, {"error": "not found"})
                return
            if not self.authed():
                return
            dev.sub = None
            dev.save_sub()
            print("[fake] 구독 해제")
            self.send_json(200, {"ok": True})

    return H


def serve(dev: Device, host: str, port: int) -> ThreadingHTTPServer:
    srv = ThreadingHTTPServer((host, port), make_handler(dev))
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    return srv


def console(dev: Device) -> None:
    while True:
        try:
            line = input("> ").strip()
        except EOFError:
            return
        if not line:
            continue
        cmd, *args = line.split()
        if cmd == "quit":
            return
        if cmd == "push":
            print(dev.push("sensor_error", args[0] if args else "scd41"))
        elif cmd in ("err", "ok") and args and args[0] in SENSOR_KEYS:
            was = dev.status[args[0]]
            dev.status[args[0]] = "error" if cmd == "err" else "ok"
            print(f"{args[0]} = {dev.status[args[0]]}")
            if cmd == "err":
                print(dev.push("sensor_error", args[0]))
            elif was == "error":  # 펌웨어: Error → Ok 복구 때 sensor_ok
                print(dev.push("sensor_ok", args[0]))
        elif cmd == "null" and args:
            if args[0] == "-":
                dev.nulls.clear()
            else:
                dev.nulls.add(args[0])
            print(f"null: {sorted(dev.nulls)}")
        elif cmd == "set" and len(args) == 2:
            dev.fixed[args[0]] = float(args[1]) if "." in args[1] else int(args[1])
            print(f"고정: {dev.fixed}")
        elif cmd == "chunked" and args:
            dev.chunked = args[0] == "on"
            print(f"chunked = {dev.chunked}")
        elif cmd == "status":
            print(json.dumps(dev.status_doc(), ensure_ascii=False))
        elif cmd == "sub":
            print(dev.sub)
        elif cmd == "pair":
            dev.pair_until = time.time() + 120
            print("[fake] 허브 연결 대기 2분")
        elif cmd == "reboot":
            dev.start = time.time()
            dev.time_offset = None
            print("[fake] 재시작 흉내 (가동시간·시각 초기화)")
        elif cmd == "unsub":
            dev.sub = None
            dev.save_sub()
            print("[fake] 구독 지움")
        else:
            print(__doc__.split("콘솔 명령 (Enter):")[1].split("mDNS")[0])


def main() -> None:
    ap = argparse.ArgumentParser(description="가짜 공기질 측정기 HTTP API")
    ap.add_argument("--host", default="0.0.0.0")
    ap.add_argument("--port", type=int, default=8080)
    ap.add_argument("--token", default="test-token")
    ap.add_argument("--id", default="a1b2", help="장비 ID (/api/info device_id, 펌웨어는 MAC 끝 4자리 hex)")
    ap.add_argument("--sub-file", default=str(pathlib.Path(__file__).with_name("fake_device_sub.json")),
                    help="구독 주소 저장 파일 (ESP32 NVS 흉내)")
    a = ap.parse_args()
    dev = Device(a.token, pathlib.Path(a.sub_file), a.id.lower())
    serve(dev, a.host, a.port)
    print(f"[fake] http://{a.host}:{a.port}  장비 aqmon-{dev.device_id}  토큰 '{a.token}'  구독 {dev.sub}")
    console(dev)


if __name__ == "__main__":
    main()
