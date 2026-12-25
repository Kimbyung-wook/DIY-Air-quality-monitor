#!/usr/bin/env python3
"""Edge 드라이버 순수 Lua 모듈 시험 (Lua 5.3, Python 'lupa' 패키지로 실행).

    python -m venv edge-driver/.venv                                  # 처음 한 번
    edge-driver/.venv/Scripts/python -m pip install -r edge-driver/tests/requirements.txt
    edge-driver/.venv/Scripts/python edge-driver/tests/run_tests.py

1) tests/lua/test_*.lua 단위 시험 (aq.convert, aq.httpwire, init.lua 흐름은 st.* 가짜로)
2) 가짜 장치(tools/fake_device.py)를 띄워 실제 HTTP 바이트를 Lua 해석기에 넣는 연동 시험
   (/api/status → 이벤트, chunked, 토큰 401, /api/subscribe, /push 요청 해석)
"""
import json
import pathlib
import socket
import sys
import tempfile
import time
import threading

try:
    import lupa.lua53 as lupa
except ImportError:
    sys.exit("lupa가 없습니다: edge-driver/.venv를 만들고 pip install -r edge-driver/tests/requirements.txt (docs/edge/install.md §0)")

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import fake_device  # noqa: E402


def new_lua():
    lua = lupa.LuaRuntime(unpack_returned_tuples=True)
    if lua.eval("_VERSION") != "Lua 5.3":
        sys.exit("Lua 5.3이 아님: " + lua.eval("_VERSION"))
    src = (ROOT / "src").as_posix()
    tests = (ROOT / "tests" / "lua").as_posix()
    lua.execute(f'package.path = "{src}/?.lua;{tests}/?.lua;" .. package.path')
    return lua


def to_lua(lua, v):
    """Python JSON 값 → Lua 값 (None은 nil = dkjson 기본 동작과 같음)"""
    if isinstance(v, dict):
        t = lua.table()
        for k, x in v.items():
            if x is not None:
                t[k] = to_lua(lua, x)
        return t
    if isinstance(v, list):
        return lua.table(*[to_lua(lua, x) for x in v])
    return v


def run_lua_unit(lua) -> tuple[int, list[str]]:
    passed, failures = 0, []
    for f in sorted((ROOT / "tests" / "lua").glob("test_*.lua")):
        lua.execute('package.loaded["testlib"] = nil')
        T = lua.eval(f'dofile("{f.as_posix()}")')
        passed += T.passed
        for i in range(1, T.failed + 1):
            failures.append(f"{f.name}: {T.failures[i]}")
        print(f"  {f.name}: 통과 {T.passed}, 실패 {T.failed}")
    return passed, failures


def raw_http(port: int, req: bytes) -> bytes:
    with socket.create_connection(("127.0.0.1", port), timeout=5) as s:
        s.sendall(req)
        chunks = []
        while True:
            b = s.recv(4096)
            if not b:
                break
            chunks.append(b)
    return b"".join(chunks)


def run_integration(lua) -> tuple[int, list[str]]:
    wire = lua.eval('require "aq.httpwire"')
    # 값 개수가 결과에 따라 달라지는 함수를 늘 (결과, 오류) 두 개로 받기
    two = lua.eval("function(f) return function(...) local a, b = f(...) return a, b end end")
    parse_response = two(wire.parse_response)
    parse_request = two(wire.parse_request)
    conv = lua.eval('require "aq.convert"')
    passed, failures = 0, []

    def case(name, fn):
        nonlocal passed
        try:
            fn()
            passed += 1
        except Exception as e:  # noqa: BLE001
            failures.append(f"integration: {name} — {e!r}")

    tmp = pathlib.Path(tempfile.mkdtemp()) / "sub.json"
    dev = fake_device.Device("tok123", tmp, "c3d4")
    srv = fake_device.serve(dev, "127.0.0.1", 0)
    port = srv.server_address[1]

    def request(method, path, headers=None, body=None):
        req = wire.build_request(method, "127.0.0.1", port, path, lua.table_from(headers or {}), body)
        raw = raw_http(port, req.encode("utf-8"))
        res, err = parse_response(raw.decode("utf-8"), True)
        assert res is not None, f"parse 실패: {err}"
        return res

    def events_of(res):
        doc = json.loads(res.body)
        ev = conv.status_to_events(to_lua(lua, doc))
        return {(e.cap, e.attr): e.value for e in ev.values()}, doc

    def status_events():
        res = request("GET", "/api/status")
        assert res.status == 200, res.status
        ev, doc = events_of(res)
        assert ev[("carbonDioxideMeasurement", "carbonDioxide")] == round(doc["co2_ppm"])
        assert ev[("custom.sensorStatus", "summary")] == "정상"
        assert len(ev) == 12, len(ev)
    case("GET /api/status → 이벤트 12개", status_events)

    def chunked():
        dev.chunked = True
        try:
            res = request("GET", "/api/status")
            assert res.headers["transfer-encoding"] == "chunked"
            ev, _ = events_of(res)
            assert len(ev) == 12
        finally:
            dev.chunked = False
    case("chunked 응답 해석", chunked)

    def sensor_error():
        dev.status["scd41"] = "error"
        try:
            ev, doc = events_of(request("GET", "/api/status"))
            assert doc["co2_ppm"] is None
            assert ("carbonDioxideMeasurement", "carbonDioxide") not in ev
            summary = ev[("custom.sensorStatus", "summary")]
            assert summary == "scd41: 오류", summary
        finally:
            dev.status["scd41"] = "ok"
    case("센서 오류 → 값 없음 + 상태 요약", sensor_error)

    def auth():
        body = conv.subscribe_body("127.0.0.1", 0)
        assert request("POST", "/api/subscribe", None, body).status == 401
        assert request("POST", "/api/subscribe", {"X-Auth-Token": "wrong"}, body).status == 401
        assert request("DELETE", "/api/subscribe").status == 401
    case("토큰 없음·틀림 → 401", auth)

    def info_id():
        res = request("GET", "/api/info")
        doc = json.loads(res.body)
        assert doc["device_id"] == "c3d4"
        assert conv.normalize_id(doc["device_id"]) == "c3d4"
        assert conv.dni_for_id(conv.normalize_id(doc["device_id"])) == "aqmon-c3d4"
    case("/api/info device_id → DNI", info_id)

    def subscribe_and_push():
        listener = socket.socket()
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        lport = listener.getsockname()[1]
        got = {}

        def accept():
            c, _ = listener.accept()
            c.settimeout(3)
            buf = b""
            while True:
                buf += c.recv(4096)
                req, err = parse_request(buf.decode("utf-8"))
                if req is not None or err is not None:
                    got["req"], got["err"] = req, err
                    break
            c.sendall(wire.build_response(200, "OK", '{"ok":true}').encode("utf-8"))
            c.close()
        t = threading.Thread(target=accept, daemon=True)
        t.start()
        body = conv.subscribe_body("127.0.0.1", lport, 1796256000)
        res = request("POST", "/api/subscribe", {"X-Auth-Token": "tok123"}, body)
        assert res.status == 200
        assert json.loads(res.body)["time_set"] is True
        info = json.loads(request("GET", "/api/info").body)
        assert info["time_synced"] is True and abs(info["epoch"] - 1796256000) <= 2, info
        # 같은 시각으로 다시 등록하면 5초 안이라 맞추지 않음
        res = request("POST", "/api/subscribe", {"X-Auth-Token": "tok123"}, body)
        assert json.loads(res.body)["time_set"] is False
        bad = '{"host":"127.0.0.1","port":%d,"time":1000}' % lport
        assert request("POST", "/api/subscribe", {"X-Auth-Token": "tok123"}, bad).status == 400
        assert dev.sub == {"host": "127.0.0.1", "port": lport}
        assert json.loads(tmp.read_text()) == dev.sub, "재시작 뒤 유지용 파일"
        result = dev.push("sensor_error", "scd41")
        t.join(5)
        listener.close()
        assert result.endswith("200"), result
        req = got["req"]
        assert req is not None, got.get("err")
        assert req.method == "POST" and req.path == "/push"
        doc = json.loads(req.body)
        assert doc["event"] == "sensor_error" and doc["value"] == "scd41"
        desc = conv.push_description(to_lua(lua, doc))
        assert desc == "scd41: 오류"
        assert request("DELETE", "/api/subscribe", {"X-Auth-Token": "tok123"}).status == 200
        assert dev.sub is None and not tmp.exists()
    case("subscribe → push 수신 → 해제", subscribe_and_push)

    def pair():
        # 허브 연결 (REQ-SEC-11·12): 창 닫힘 403 → 'pair' 뒤 한 번만 토큰 → 다시 403
        assert request("POST", "/api/pair", None, "{}").status == 403
        dev.pair_until = time.time() + 120
        res = request("POST", "/api/pair", None, "{}")
        assert res.status == 200, res.status
        assert json.loads(res.body)["token"] == "tok123"
        assert request("POST", "/api/pair", None, "{}").status == 403
        doc = json.loads(request("GET", "/api/status").body)
        assert "hub_registered" in doc and "time_synced" in doc
    case("/api/pair 창 열림에만 한 번", pair)

    def push_read_fast():
        """실제 TCP 소켓으로: 연결을 닫지 않는 짧은 push 요청이 시간 제한(3초)을 기다리지 않고 바로 읽혀야 함.
        recv는 cosock/luasocket receive("*l" | n)를 흉내 (시간 제한 3초 = push_server settimeout)."""
        import time
        listener = socket.socket()
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        lport = listener.getsockname()[1]
        body = b'{"event":"sensor_error","value":"scd41","ts":12345}'
        head = (b"POST /push HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Type: application/json\r\n"
                b"Content-Length: %d\r\n\r\n" % len(body))
        cli = socket.create_connection(("127.0.0.1", lport), timeout=5)
        cli.sendall(head + body)  # 기기처럼 보내고 응답을 기다림 (닫지 않음)
        conn, _ = listener.accept()
        conn.settimeout(3)
        f = conn.makefile("rb")

        def recv(pattern):
            try:
                if pattern == "*l":
                    line = f.readline()
                    if not line:
                        return None, "closed", ""
                    return line.rstrip(b"\n").replace(b"\r", b"").decode("utf-8")
                data = f.read(int(pattern))
                if len(data) < int(pattern):
                    return None, "closed", data.decode("utf-8")
                return data.decode("utf-8")
            except socket.timeout:
                return None, "timeout", ""
        t0 = time.monotonic()
        req, err = two(wire.read_request)(recv)
        elapsed = time.monotonic() - t0
        conn.sendall(wire.build_response(200, "OK", '{"ok":true}').encode("utf-8"))
        reply = cli.recv(4096)
        for s_ in (f, conn, cli, listener):
            s_.close()
        assert req is not None, err
        assert req.path == "/push" and req.body == body.decode(), req.body
        assert elapsed < 0.5, f"{elapsed:.2f}s (3초 시간 제한을 기다림)"
        assert reply.startswith(b"HTTP/1.1 200 OK"), reply
    case("짧은 push 요청이 기다림 없이 바로 처리됨 (실제 소켓)", push_read_fast)

    def profiles_match_presence():
        """숨김 프로필(tools/gen_profiles.py)이 aq.presence 묶음과 맞고 최신인지, 설정·센서 상태·새로고침이 다 있는지"""
        import re
        import subprocess
        pres = lua.eval('require "aq.presence"')
        ns = lua.eval('require "aq.custom"').NAMESPACE
        prof_dir = ROOT / "profiles"

        def caps_and_prefs(path):
            text = path.read_text(encoding="utf-8")
            caps = set(re.findall(r"^      - id: (\S+)$", text, re.M))
            return caps, text[text.index("preferences:"):]
        base_caps, base_prefs = caps_and_prefs(prof_dir / "aq-monitor.yml")
        allp = pres.all_profiles()
        names = set()
        for i in range(1, len(allp) + 1):
            e = allp[i]
            names.add(e.name)
            f = prof_dir / (e.name + ".yml")
            assert f.exists(), f"{f.name} 없음 (python tools/gen_profiles.py)"
            caps, prefs = caps_and_prefs(f)
            assert f"name: {e.name}" in f.read_text(encoding="utf-8")
            assert prefs == base_prefs, f"{f.name} 설정이 다름"
            off = set()
            for j in range(1, len(pres.GROUPS) + 1):
                g = pres.GROUPS[j]
                if e.hidden[g.id]:
                    for k in range(1, len(g.caps) + 1):
                        c = g.caps[k]
                        off.add(ns + c[len("custom"):] if c.startswith("custom.") else c)
            assert caps == base_caps - off, (f.name, caps ^ (base_caps - off))
            assert {"refresh", ns + ".sensorStatus"} <= caps, f.name
        extra = {p.stem for p in prof_dir.glob("*.yml")} - names
        assert not extra, f"쓰지 않는 프로필: {extra}"
        r = subprocess.run([sys.executable, str(ROOT / "tools" / "gen_profiles.py"), "--check"],
                           capture_output=True, text=True, encoding="utf-8")
        assert r.returncode == 0, r.stdout + r.stderr
    case("숨김 프로필 16개가 aq.presence 묶음과 맞고 최신", profiles_match_presence)

    srv.shutdown()
    print(f"  integration: 통과 {passed}, 실패 {len(failures)}")
    return passed, failures


def main() -> None:
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(encoding="utf-8", errors="replace")
    lua = new_lua()
    print(f"[{lua.eval('_VERSION')}]")
    p1, f1 = run_lua_unit(lua)
    p2, f2 = run_integration(lua)
    failures = f1 + f2
    for f in failures:
        print("  실패:", f)
    print(f"합계: 통과 {p1 + p2}, 실패 {len(failures)}")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
