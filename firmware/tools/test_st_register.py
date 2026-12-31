# st_register 시험: python firmware/tools/test_st_register.py
# 가짜 HTTPS·MQTT 서버(진짜 TLS, 시험용 CA)와 가짜 시리얼. 삼성 서버·COM 포트에 접속하지 않음. 키는 매번 새로 만드는 시험 값
import base64
import contextlib
import datetime
import http.server
import io
import ipaddress
import json
import os
import re
import ssl
import struct
import sys
import tempfile
import threading
import unittest
from pathlib import Path
from unittest import mock

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, ed25519

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import st_register as sr  # noqa: E402

PAT = "test-pat-0123456789-do-not-leak"
DEVICE_ID = "11111111-2222-3333-4444-555555555555"
DIP = "aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee"
CONFIG = {"onboardingConfig": {"deviceOnboardingId": "T", "mnId": "TEST", "setupId": "001", "vid": "vid-1",
                               "deviceTypeId": "type-1", "deviceIntegrationProfileKey":
                               {"id": DIP, "majorVersion": 0, "minorVersion": 1}}}


def make_cert(folder):
    key = ec.generate_private_key(ec.SECP256R1())
    name = x509.Name([x509.NameAttribute(x509.NameOID.COMMON_NAME, "localhost")])
    now = datetime.datetime.now(datetime.timezone.utc)
    cert = (x509.CertificateBuilder().subject_name(name).issuer_name(name).public_key(key.public_key())
            .serial_number(1).not_valid_before(now - datetime.timedelta(days=1))
            .not_valid_after(now + datetime.timedelta(days=1))
            .add_extension(x509.SubjectAlternativeName([x509.DNSName("localhost"),
                                                        x509.IPAddress(ipaddress.ip_address("127.0.0.1"))]), False)
            .add_extension(x509.BasicConstraints(True, None), True).sign(key, hashes.SHA256()))
    p = Path(folder) / "server.pem"
    p.write_bytes(cert.public_bytes(serialization.Encoding.PEM) + key.private_bytes(
        serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
    return str(p)


class FakeCloud:
    """HTTPS API + MQTT 브로커. mode로 고장을 만듦"""

    def __init__(self, pem):
        self.log, self.mode, self.mqtt = [], "ok", {}
        ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        ctx.load_cert_chain(pem)
        cloud = self

        class Api(http.server.BaseHTTPRequestHandler):
            def log_message(self, *a):
                pass

            def handle_one(self):
                n = int(self.headers.get("Content-Length") or 0)
                body = json.loads(self.rfile.read(n)) if n else None
                cloud.log.append((self.command, self.path, body))
                code, out = 200, {}
                if self.headers["Authorization"] != "Bearer " + PAT or cloud.mode == "401":
                    code, out = 401, {"error": "bad " + self.headers["Authorization"]}  # 서버가 PAT를 되돌려 줘도 가려야 함
                elif cloud.mode == "redirect":
                    self.send_response(302)
                    self.send_header("Location", f"https://127.0.0.1:{cloud.api.server_port}/steal")
                    self.end_headers()
                    return
                elif self.path == "/locations":
                    out = {"items": [{"name": "위치1", "locationId": "loc-1"}, {"name": "위치2", "locationId": "loc-2"}]}
                elif self.path == "/locations/loc-2/rooms":
                    out = {"items": [] if cloud.mode == "norooms" else [{"name": "거실", "roomId": "room-1"}]}
                elif self.path == "/devices/provisioning/":
                    code = 500 if cloud.mode == "prov500" else 200
                elif self.path == "/mqtt/broker/loc-2":
                    out = {"url": cloud.broker}
                else:
                    code = 404
                b = json.dumps(out).encode()
                self.send_response(code)
                self.send_header("Content-Length", str(len(b)))
                self.end_headers()
                self.wfile.write(b)

            do_GET = do_POST = handle_one

        self.api = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Api)
        self.api.socket = ctx.wrap_socket(self.api.socket, server_side=True)
        self.sock = __import__("socket").create_server(("127.0.0.1", 0))
        self.broker = f"ssl://127.0.0.1:{self.sock.getsockname()[1]}"
        self.ctx = ctx
        threading.Thread(target=self.api.serve_forever, daemon=True).start()
        threading.Thread(target=self.serve, daemon=True).start()

    def close(self):
        self.api.shutdown()
        self.api.server_close()
        self.sock.close()

    def serve(self):
        while True:
            try:
                c, _ = self.sock.accept()
            except OSError:
                return
            with contextlib.suppress(OSError, ssl.SSLError):
                with self.ctx.wrap_socket(c, server_side=True) as s:
                    self.talk(s.makefile("rwb"))

    @staticmethod
    def text(b):
        n = struct.unpack(">H", b[:2])[0]
        return b[2:2 + n].decode(), b[2 + n:]

    def talk(self, f):
        def read():
            h = f.read(1)
            if not h:
                return None, b""
            size = shift = 0
            while True:
                x = f.read(1)[0]
                size |= (x & 127) << shift
                shift += 7
                if not x & 128:
                    return h[0], f.read(size)

        def notify(topic, payload, qos=0):
            t = topic.encode()
            b = struct.pack(">H", len(t)) + t + (b"\0\7" if qos else b"") + payload
            size, n = b"", len(b)
            while True:
                n, d = n >> 7, n & 127
                size += bytes([d | (128 if n else 0)])
                if not n:
                    break
            f.write(bytes([0x30 | qos << 1]) + size + b)
            f.flush()

        kind, b = read()
        proto, rest = self.text(b)
        cid, p = self.text(rest[4:])
        user, p = self.text(p)
        pw, _ = self.text(p)
        self.mqtt = {"kind": kind, "proto": proto, "level": rest[0], "flags": rest[1], "id": cid, "user": user, "jwt": pw}
        self.log.append(("MQTT", "connect", None))
        f.write(b"\x20\x02\x00" + (b"\x05" if self.mode == "auth" else b"\x00"))
        f.flush()
        topic = None
        while True:
            kind, b = read()
            if kind is None or kind == 0xE0:
                return
            if kind == 0x82:
                topic, _ = self.text(b[2:])
                self.log.append(("MQTT", "subscribe", topic))
                f.write(b"\x90\x03" + b[:2] + b"\0")
                if self.mode == "noevent":
                    notify(topic, b'{"event":"connect.timeout"}')
                    continue
                notify(topic, b'{"event":"connect.success"}\0', qos=1)
            elif kind == 0x40:
                self.log.append(("MQTT", "puback", None))
            elif kind == 0x32:
                t, rest = self.text(b)
                self.log.append(("MQTT", t, json.loads(rest[2:])))
                f.write(b"\x40\x02" + rest[:2])
                if self.mode == "drop":
                    f.flush()
                    return
                notify(topic, json.dumps({"deviceId": DEVICE_ID, "pad": "x" * 200}).encode() + b"\0")


class FakeSerial:
    """직결 펌웨어의 시리얼 (src/st/st_direct.cpp, main.cpp의 문구 그대로)"""

    def __init__(self, ident="f9d0", st=True, fail_after=None, wifi=True, eat=None, reject=None):
        self.ident, self.st, self.fail_after, self.wifi, self.eat, self.reject = ident, st, fail_after, wifi, eat, reject
        self.v, self.out, self.sent, self.closed = {}, b"", [], False

    def say(self, s):
        self.out += (s + "\r\n").encode()

    def write(self, data):
        for line in data.decode().split("\n")[:-1]:
            if line:
                self.sent.append(line)
                self.handle(line)

    def handle(self, line):
        self.say("[wifi] 다른 로그")
        if not self.st:
            return
        if line == "reboot":
            self.out += b"\xff\x00ets Jul 29 2019\r\n"
            self.say("[aqmon] 0.4.1-f318, 리셋 sw (12번째 부팅, 저전압 0, 워치독 0)")
            if self.wifi:
                self.say(f"[net] mDNS aqmon-{self.ident}.local, _aqmon._tcp id={self.ident}")
        elif line == "st show":
            self.say(f"[st] 등록 값 ({'저장됨' if self.v else '없음'})")
            for f in sr.FIELDS:
                val = self.v.get(f)
                self.say(f"  {f:<10} " + ("없음" if val is None else "있음 (표시 안 함)" if f == "prikey" else val))
        elif line.startswith("st set "):
            _, _, name, val = line.split(" ", 3)
            if self.fail_after is not None:
                self.fail_after -= 1
                if self.fail_after < 0:
                    raise OSError(f"write failed: {line}")  # 보낸 줄이 오류 글에 든 경우
            if name == self.reject:
                self.say(f"[st] {name} 값 형식이 틀림 (저장 안 함)")
                return
            if name != self.eat:
                self.v[name] = val
            self.say(f"[st] {name} 저장" + (" (값은 표시 안 함)" if name == "prikey" else ""))

    def read(self, n):
        r, self.out = self.out[:n], self.out[n:]
        return r

    def close(self):
        self.closed = True


@unittest.skipUnless(sys.platform == "win32", "DPAPI는 Windows만")
class Flow(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.certs = tempfile.TemporaryDirectory()
        cls.pem = make_cert(cls.certs.name)

    @classmethod
    def tearDownClass(cls):
        cls.certs.cleanup()

    def setUp(self):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.home = Path(t.name)
        self.cfg = self.home / "Downloads" / "onboarding_config.json"
        self.cfg.parent.mkdir()
        self.cfg.write_text(json.dumps(CONFIG))
        self.cloud = FakeCloud(self.pem)
        self.addCleanup(self.cloud.close)
        self.all_out = ""
        self.serial = FakeSerial()
        self.ports = []
        base = f"https://127.0.0.1:{self.cloud.api.server_port}"

        def ctx():
            c = real_ctx()
            c.load_verify_locations(self.pem)
            return c

        def opened(port):
            self.ports.append(port)
            return self.serial

        real_ctx = sr.ssl_context
        sr._secret_values.clear()
        self.patches = [mock.patch.object(sr, k, v) for k, v in {
            "API_URL": base, "GG_URL": base, "BROKER_SUFFIX": "127.0.0.1", "ssl_context": ctx, "open_serial": opened,
            "EVENT_TIMEOUT_S": 1, "RESULT_TIMEOUT_S": 1, "BOOT_TIMEOUT_S": 0.5, "REPLY_TIMEOUT_S": 0.3}.items()]
        self.patches.append(mock.patch.object(Path, "home", staticmethod(lambda: self.home)))
        self.patches.append(mock.patch.dict(os.environ, {"no_proxy": "*"}))
        for p in self.patches:
            p.start()
            self.addCleanup(p.stop)
        self.addCleanup(self.no_secret)

    def no_secret(self):
        """어느 시험이든 끝나면: 화면과 홈 아래 모든 파일에 PAT·개인 키·접속 토큰이 없어야 함"""
        key = (self.home / ".aqmon-st" / "key.dpapi")
        bad = [PAT.encode()]
        if self.cloud.mqtt:
            bad.append(self.cloud.mqtt["jwt"].encode())
        if key.exists():
            raw = sr.load_key()[1]
            bad += [raw, raw.hex().encode(), base64.b64encode(raw), base64.urlsafe_b64encode(raw)]
        files = [p for p in self.home.rglob("*") if p.is_file()]
        for b in bad:
            self.assertNotIn(b, self.all_out.encode())
            for p in files:
                self.assertNotIn(b, p.read_bytes(), p.name)

    def run_tool(self, *argv, answers=(), pat=PAT):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out), \
                mock.patch("builtins.input", side_effect=list(answers)), \
                mock.patch.object(sr.getpass, "getpass", return_value=pat):
            code = sr.main(list(argv))
        self.all_out += out.getvalue()
        return code, out.getvalue()

    def state(self):
        return json.loads((self.home / ".aqmon-st" / "state.json").read_text("utf-8"))

    REG = ("", "2", "1", "시험 기기", "yes")  # 파일(기본), 위치, 방, 이름, 확인

    def registered(self):
        self.run_tool("keys")
        code, out = self.run_tool("register", answers=self.REG)
        self.assertEqual(code, 0, out)

    # --- keys ---
    def test_keys_twice_same(self):
        code, a = self.run_tool("keys")
        self.assertEqual(code, 0)
        st = self.state()
        self.assertRegex(st["sn"], r"^STDK[0-9A-Za-z]{12}$")
        self.assertEqual(len(st["pubkey"]), 44)
        self.assertIn(st["sn"], a)
        self.assertIn(st["pubkey"], a)
        self.run_tool("keys")
        self.assertEqual(self.state(), st)

    def test_keys_recovers_state(self):
        self.run_tool("keys")
        st = self.state()
        (self.home / ".aqmon-st" / "state.json").unlink()  # 키를 쓴 직후 꺼진 경우
        self.run_tool("keys")
        self.assertEqual(self.state(), st)

    def test_keys_new(self):
        self.run_tool("keys")
        old = self.state()["sn"]
        self.assertEqual(self.run_tool("keys", "--new", answers=["no"])[0], 1)
        self.assertEqual(self.state()["sn"], old)
        self.assertEqual(self.run_tool("keys", "--new", answers=["yes"])[0], 0)
        self.assertNotEqual(self.state()["sn"], old)

    # --- register ---
    def test_register(self):
        self.registered()
        st = self.state()
        self.assertEqual((st["device_id"], st["server_url"]), (DEVICE_ID, self.cloud.broker))
        self.assertNotIn("sent", st)
        # 삼성 도구와 같은 순서
        self.assertEqual([x[1] for x in self.cloud.log if x[1] != "puback"], [
            "/locations", "/locations/loc-2/rooms", "/devices/provisioning/", "/mqtt/broker/loc-2",
            "connect", "subscribe", sr.TOPIC_REGISTER])
        prov = self.cloud.log[2][2]
        msg = [x[2] for x in self.cloud.log if x[1] == sr.TOPIC_REGISTER][0]
        self.assertEqual((prov["locationId"], prov["roomId"]), ("loc-2", "room-1"))
        self.assertEqual((prov["lookupId"], prov["serialHash"]), (msg["lookupId"], msg["serialHash"]))
        self.assertEqual({k: msg[k] for k in ("mnId", "vid", "deviceTypeId", "type", "label", "deviceIntegrationProfileKey")},
                         {"mnId": "TEST", "vid": "vid-1", "deviceTypeId": "type-1", "type": "MQTT", "label": "시험 기기",
                          "deviceIntegrationProfileKey": {"id": DIP, "majorVersion": 0, "minorVersion": 1}})
        m = self.cloud.mqtt
        self.assertEqual((m["kind"], m["proto"], m["level"], m["flags"], m["id"], m["user"]),
                         (0x10, "MQTT", 4, 0xC2, st["sn"], st["sn"]))
        head, body, sig = m["jwt"].split(".")
        pad = lambda s: base64.urlsafe_b64decode(s + "=" * (-len(s) % 4))  # noqa: E731
        ed25519.Ed25519PublicKey.from_public_bytes(base64.b64decode(st["pubkey"])).verify(pad(sig), f"{head}.{body}".encode())
        self.assertEqual(json.loads(pad(head))["kid"], st["sn"])
        self.assertEqual(json.loads(pad(body))["dipId"], DIP)

    def test_register_done_does_not_repeat(self):
        self.registered()
        n = len(self.cloud.log)
        self.assertEqual(self.run_tool("register")[0], 0)
        self.assertEqual(len(self.cloud.log), n)

    def test_no_rooms(self):
        self.cloud.mode = "norooms"
        self.run_tool("keys")
        self.assertEqual(self.run_tool("register", answers=("", "2", "", "yes"))[0], 0)
        self.assertEqual(self.cloud.log[2][2]["roomId"], "loc-2")

    def test_needs_keys_first(self):
        self.assertEqual(self.run_tool("register")[0], 1)
        self.assertEqual(self.cloud.log, [])

    def test_cancel_registers_nothing(self):
        self.run_tool("keys")
        self.assertEqual(self.run_tool("register", answers=("", "2", "1", "", "no"))[0], 1)
        self.assertNotIn("/devices/provisioning/", [x[1] for x in self.cloud.log])

    def test_resume_after_failures(self):
        self.run_tool("keys")
        for mode, word in (("401", "24시간"), ("prov500", "500"), ("auth", "시험 기기"), ("noevent", "connect.timeout")):
            self.cloud.mode = mode
            answers = self.REG if "config" not in self.state() else self.REG[1:]
            code, out = self.run_tool("register", answers=answers)
            self.assertEqual(code, 1, mode)
            self.assertIn(word, out, mode)
            self.assertNotIn("sent", self.state(), mode)
        self.cfg.unlink()  # 이어 할 때 파일은 다시 필요 없음
        self.cloud.mode = "ok"
        self.assertEqual(self.run_tool("register", answers=self.REG[1:])[0], 0)

    def test_lost_result_warns(self):
        self.run_tool("keys")
        self.cloud.mode = "drop"
        self.assertEqual(self.run_tool("register", answers=self.REG)[0], 1)
        self.assertTrue(self.state()["sent"])
        self.cloud.mode = "ok"
        n = len(self.cloud.log)
        code, out = self.run_tool("register", answers=["no"])
        self.assertEqual((code, len(self.cloud.log)), (1, n))
        self.assertIn("앱에서 지우세요", out)
        self.assertEqual(self.run_tool("register", answers=("yes",) + self.REG[1:])[0], 0)

    def test_redirect_not_followed(self):
        self.run_tool("keys")
        self.cloud.mode = "redirect"
        self.assertEqual(self.run_tool("register", answers=self.REG)[0], 1)
        self.assertNotIn("/steal", [x[1] for x in self.cloud.log])

    def test_bad_broker(self):
        self.run_tool("keys")
        for url in ("ssl://evil.example.com:8883", "tcp://127.0.0.1:1883", "ssl://127.0.0.1", None):
            self.cloud.broker = url
            answers = self.REG if "config" not in self.state() else self.REG[1:]
            self.assertEqual(self.run_tool("register", answers=answers)[0], 1)
        self.assertEqual(self.cloud.mqtt, {})

    def test_tls_is_verified(self):
        self.run_tool("keys")
        with mock.patch.object(sr, "ssl_context", sr.ssl.create_default_context):  # 시험용 CA를 모름
            code, out = self.run_tool("register", answers=self.REG)
        self.assertEqual(code, 1)
        self.assertIn("인증서", out)
        self.assertEqual(self.cloud.log, [])

    def test_bad_config(self):
        self.run_tool("keys")
        for change in ({"mnId": ""}, {"mnId": "TOOLONG8"}, {"deviceIntegrationProfileKey": {"id": "DIP_UUID", "majorVersion": 0, "minorVersion": 1}}):
            c = {"onboardingConfig": {**CONFIG["onboardingConfig"], **change}}
            self.cfg.write_text(json.dumps(c))
            self.assertEqual(self.run_tool("register", answers=[""])[0], 1, change)
        self.cfg.write_text("{")
        self.assertEqual(self.run_tool("register", answers=[""])[0], 1)
        self.assertEqual(self.cloud.log, [])

    # --- install ---
    def test_install(self):
        self.registered()
        code, out = self.run_tool("install", answers=["yes"])
        self.assertEqual(code, 0, out)
        self.assertEqual(self.ports, ["COM8"])
        self.assertEqual(set(self.serial.v), set(sr.FIELDS))
        self.assertEqual(base64.b64decode(self.serial.v["prikey"]), sr.load_key()[1])
        self.assertLess(max(len(x) for x in self.serial.sent), 160)  # 기기 한 줄 버퍼
        self.assertTrue(self.state()["installed"])
        self.assertTrue(self.serial.closed)

    def refuse(self, serial, word, answers=("yes",)):
        self.registered()
        self.serial = serial
        code, out = self.run_tool("install", answers=answers)
        self.assertEqual(code, 1, out)
        self.assertIn(word, out)
        self.assertFalse([x for x in serial.sent if x.startswith("st set")])
        self.assertTrue(serial.closed)

    def test_other_device(self):
        self.refuse(FakeSerial(ident="2d70"), "다른 기기")

    def test_not_our_firmware(self):
        self.refuse(FakeSerial(st=False), "답이 아닙니다")

    def test_unknown_id(self):
        self.refuse(FakeSerial(wifi=False), "확인하지 못했습니다")

    def test_keeps_other_registration(self):
        s = FakeSerial()
        s.v = {"device_id": DEVICE_ID.replace("1", "9")}
        self.refuse(s, "취소", answers=("yes", "no"))

    def test_install_resume(self):
        self.registered()
        self.serial.fail_after = 5  # 개인 키까지 보낸 뒤 USB가 빠짐
        self.assertEqual(self.run_tool("install", answers=["yes"])[0], 1)
        self.assertNotIn("installed", self.state())
        self.serial.fail_after = None
        self.assertEqual(self.run_tool("install", answers=["yes"])[0], 0)

    def test_fail_while_sending_prikey(self):
        self.registered()
        self.serial.fail_after = 4  # prikey 줄에서 오류
        code, out = self.run_tool("install", answers=["yes"])
        self.assertEqual(code, 1)
        self.assertIn("끊겼습니다", out)

    def test_missing_and_rejected(self):
        self.registered()
        self.serial = FakeSerial(eat="mnid")
        code, out = self.run_tool("install", answers=["yes"])
        self.assertEqual(code, 1)
        self.assertRegex(out, r"다른 값: mnid\.")
        self.serial = FakeSerial(reject="prikey")
        code, out = self.run_tool("install", answers=["yes"])
        self.assertEqual(code, 1)
        self.assertIn("prikey을 받지", out)

    def test_ports(self):
        self.registered()
        for p in ("COM7", "com7", "COM07", "COM007", r"\\.\COM7", " COM7 ", "/dev/ttyUSB0", "COM0"):
            self.assertEqual(self.run_tool("install", "--port", p)[0], 1, p)
        self.assertEqual(self.ports, [])
        self.assertEqual(self.run_tool("install", "--port", "com5", answers=["yes"])[0], 0)
        self.assertEqual(self.ports, ["COM5"])

    def test_unexpected_error_hides_secret(self):
        self.registered()
        pri = base64.b64encode(sr.load_key()[1]).decode()
        with mock.patch.object(sr, "check_port", side_effect=RuntimeError(pri)):
            code, out = self.run_tool("install")
        self.assertEqual(code, 1)
        self.assertIn("RuntimeError", out)

    def test_status(self):
        self.assertIn("st_register.py keys", self.run_tool()[1])
        self.registered()
        self.assertIn("st_register.py install", self.run_tool()[1])


class Devices(unittest.TestCase):
    def tearDown(self):
        sr.select_device("f9d0")

    def test_each_device_has_own_folder_and_command(self):
        a = sr.home_dir()
        sr.select_device("2d70")
        b = sr.home_dir()
        self.assertNotEqual(a, b)
        self.assertEqual(b, a / "aqmon-2d70")
        self.assertTrue(sr.SELF.endswith("--device 2d70"))
        self.assertEqual(sr.EXPECT_ID, "2d70")
        sr.select_device("f9d0")
        self.assertEqual(sr.home_dir(), a)
        self.assertNotIn("--device", sr.SELF)

    def test_unknown_device_refused(self):
        with self.assertRaises(sr.Stop):
            sr.select_device("abcd")

    def test_ports(self):
        self.assertEqual(sr.DEVICE_PORTS, {"f9d0": "COM8", "2d70": "COM14"})
        for v in sr.DEVICE_PORTS.values():
            sr.check_port(v)


class Source(unittest.TestCase):
    def test_context_checks_certificates(self):
        c = sr.ssl_context()
        self.assertTrue(c.check_hostname)
        self.assertEqual(c.verify_mode, ssl.CERT_REQUIRED)

    def test_field_names_match_firmware(self):
        cpp = (Path(__file__).parents[1] / "lib/st_cloud/st_cloud.cpp").read_text("utf-8")
        names = re.search(r"kNames\[kFieldCount\] = \{(.*?)\}", cpp, re.S)[1]
        self.assertEqual(tuple(re.findall(r'"(\w+)"', names)), sr.FIELDS)


if __name__ == "__main__":
    unittest.main()
