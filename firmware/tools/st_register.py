#!/usr/bin/env python3
"""SmartThings 직결 등록 도구 (실험, exp/st-register). 안내서: docs/st-direct-setup.md

  python firmware/tools/st_register.py            지금 상태와 다음 할 일
  python firmware/tools/st_register.py keys       1) 시리얼 번호와 ED25519 키 쌍
  python firmware/tools/st_register.py register   2) SmartThings에 기기 등록 (onboarding_config.json, PAT)
  python firmware/tools/st_register.py install    3) 기기에 등록 값 넣기 (USB 시리얼)

- 등록 순서와 API는 삼성 SDK 2.4.2 tools/manual_onboarding과 같음 (MQTT 3.1.1은 표준 라이브러리로 직접)
- 비밀: PAT는 메모리에만. 개인 키는 Windows DPAPI로 암호화해 사용자 홈 .aqmon-st에만. 둘 다 화면·오류에 안 나옴
- 라이브러리: cryptography (keys·register·install), pyserial (install만)
"""
import argparse
import base64
import ctypes
import getpass
import json
import os
import re
import secrets
import socket
import ssl
import string
import struct
import sys
import time
import urllib.error
import urllib.request
import uuid
from pathlib import Path
from urllib.parse import quote, urlparse

API_URL = "https://api.smartthings.com"
GG_URL = "https://greatgate-http.api.smartthings.com"
BROKER_SUFFIX = ".smartthings.com"
TOPIC_NOTIFY = "/v1/registrations/notification/"
TOPIC_REGISTER = "/v1/registrations"
EVENT_TIMEOUT_S = 60   # connect.success 기다림 (삼성 도구와 같음)
RESULT_TIMEOUT_S = 60  # deviceId 기다림

FORBIDDEN_PORTS = {7}
EXPECT_ID = "f9d0"  # --device로 바꿈. 기기마다 키·등록 상태를 따로 보관
DEVICE_PORTS = {"f9d0": "COM8", "2d70": "COM14"}
BOOT_TIMEOUT_S = 90
REPLY_TIMEOUT_S = 5

FIELDS = ("device_id", "server_url", "sn", "pubkey", "prikey", "mnid", "dip_id", "dip_major", "dip_minor")
SELF = "python firmware/tools/st_register.py"

UUID_RE = re.compile(r"[0-9a-fA-F]{8}(-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}")


class Stop(Exception):
    """사용자에게 그대로 보여 줄 멈춤 이유"""


# --- 화면 (비밀값은 어떤 경로로도 가려짐) ---
_secret_values = set()


def hide(value):
    if value:
        _secret_values.add(value)
    return value


def clean(text):
    text = str(text)
    for s in sorted(_secret_values, key=len, reverse=True):
        text = text.replace(s, "(가림)")
    return text


def say(text=""):
    print(clean(text), flush=True)


def ask(prompt):
    return input(clean(prompt)).strip()


def confirm(question):
    return ask(f"{question} (yes 입력): ").lower() == "yes"


def choose(title, names):
    say(title)
    for i, n in enumerate(names, 1):
        say(f"  {i}. {n}")
    while True:
        a = ask(f"번호 (1~{len(names)}): ")
        if a.isdigit() and 1 <= int(a) <= len(names):
            return int(a) - 1
        say("  목록의 번호를 적어 주세요.")


# --- 저장소 밖 보관 (사용자 홈) ---
def home_dir():
    base = Path.home() / ".aqmon-st"
    return base if EXPECT_ID == "f9d0" else base / f"aqmon-{EXPECT_ID}"


def _write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + ".tmp")
    tmp.write_bytes(data)
    os.replace(tmp, path)


class _Blob(ctypes.Structure):
    _fields_ = [("cb", ctypes.c_uint32), ("pb", ctypes.POINTER(ctypes.c_char))]


def _dpapi(name, data):
    if sys.platform != "win32":
        raise Stop("개인 키 보관에 Windows DPAPI를 쓰므로 Windows에서만 됩니다.")
    crypt32 = ctypes.WinDLL("crypt32", use_last_error=True)
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel32.LocalFree.argtypes = [ctypes.c_void_p]
    buf = ctypes.create_string_buffer(data, len(data))
    src = _Blob(len(data), ctypes.cast(buf, ctypes.POINTER(ctypes.c_char)))
    out = _Blob()
    # 1 = CRYPTPROTECT_UI_FORBIDDEN, 지금 Windows 사용자만 풀 수 있음
    if not getattr(crypt32, name)(ctypes.byref(src), None, None, None, None, 1, ctypes.byref(out)):
        raise Stop(f"Windows 암호화(DPAPI) 실패, 오류 {ctypes.get_last_error()}. 키를 만든 Windows 사용자로 실행했는지 확인하세요.")
    try:
        return ctypes.string_at(out.pb, out.cb)
    finally:
        kernel32.LocalFree(ctypes.cast(out.pb, ctypes.c_void_p))


def protect(data):
    return _dpapi("CryptProtectData", data)


def unprotect(data):
    return _dpapi("CryptUnprotectData", data)


def load_state():
    p = home_dir() / "state.json"
    if not p.exists():
        return {}
    try:
        return json.loads(p.read_text("utf-8"))
    except ValueError:
        raise Stop(f"{p} 를 읽을 수 없습니다. 파일을 다른 이름으로 바꾼 뒤 'keys'를 다시 실행하면 키에서 되살립니다.") from None


def save_state(st):
    _write(home_dir() / "state.json", json.dumps(st, ensure_ascii=False, indent=2).encode("utf-8"))


def _ed25519():
    try:
        from cryptography.hazmat.primitives.asymmetric import ed25519
    except ImportError:
        raise Stop("cryptography 라이브러리가 없습니다: python -m pip install cryptography") from None
    return ed25519


def _public_b64(raw):
    from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat
    pub = _ed25519().Ed25519PrivateKey.from_private_bytes(raw).public_key()
    return base64.b64encode(pub.public_bytes(Encoding.Raw, PublicFormat.Raw)).decode()


def load_key():
    """(시리얼, 개인 키 32바이트, 공개 키 base64). 키 파일이 없으면 None"""
    p = home_dir() / "key.dpapi"
    if not p.exists():
        return None
    d = json.loads(unprotect(p.read_bytes()))
    hide(d["prikey"])
    raw = base64.b64decode(d["prikey"])
    return d["sn"], raw, _public_b64(raw)


def need_key(st):
    k = load_key()
    if not k:
        raise Stop(f"키가 없습니다. 먼저: {SELF} keys")
    if st.get("sn") != k[0] or st.get("pubkey") != k[2]:
        raise Stop(f"저장된 상태와 키가 맞지 않습니다. 먼저: {SELF} keys")
    return k


# --- 1) keys ---
def cmd_keys(args):
    d = home_dir()
    st = load_state()
    if args.new and (d / "key.dpapi").exists():
        say(f"지금 시리얼 {st.get('sn', '?')} 대신 새로 만듭니다. 개발자 사이트 시험 기기도 새로 등록해야 합니다.")
        if not confirm("새로 만들까요?"):
            raise Stop("취소했습니다. 바뀐 것은 없습니다.")
        old = d / time.strftime("old-%Y%m%d-%H%M%S")
        old.mkdir()
        for name in ("key.dpapi", "state.json"):
            if (d / name).exists():
                os.replace(d / name, old / name)
        st = {}
        say(f"예전 것은 {old} 로 옮겼습니다 (개인 키는 암호화된 그대로).")

    k = load_key()
    if k:
        say("[1/3] 이미 만든 키가 있어 그대로 씁니다.")
    else:
        if st.get("sn"):
            raise Stop(f"키 파일이 없어졌는데 상태는 남아 있습니다 (시리얼 {st['sn']}). {d / 'state.json'} 을 다른 곳으로 옮기고 다시 실행하세요.")
        _ed25519()
        raw = secrets.token_bytes(32)  # ED25519 개인 키 = 무작위 32바이트
        pri = hide(base64.b64encode(raw).decode())
        sn = "STDK" + "".join(secrets.choice(string.ascii_letters + string.digits) for _ in range(12))
        _write(d / "key.dpapi", protect(json.dumps({"sn": sn, "prikey": pri}).encode()))
        k = load_key()
        say("[1/3] 시리얼 번호와 키 쌍을 만들었습니다.")
    if st.get("sn") != k[0] or st.get("pubkey") != k[2]:
        st = {"sn": k[0], "pubkey": k[2]}
        save_state(st)
    say(f"보관: {d} (개인 키는 이 PC의 지금 Windows 사용자만 풀 수 있음)")
    say()
    say("개발자 사이트 > 제품 > Actions > Manage Test Devices > Register Test Devices > Manually input 에 넣을 값:")
    say(f"  Serial Number : {k[0]}")
    say(f"  Public Key    : {k[2]}")
    say()
    say(f"다음: onboarding_config.json을 받은 뒤  {SELF} register")


# --- 2) register ---
def read_config(path):
    try:
        c = json.loads(Path(path).read_text("utf-8-sig"))["onboardingConfig"]
        dip = c["deviceIntegrationProfileKey"]
        r = {"mnid": c["mnId"], "vid": c["vid"], "device_type_id": c["deviceTypeId"],
             "dip_id": dip["id"], "dip_major": dip["majorVersion"], "dip_minor": dip["minorVersion"]}
    except OSError as e:
        raise Stop(f"파일을 열 수 없습니다: {path} ({e.strerror})") from None
    except (ValueError, KeyError, TypeError) as e:
        why = f"{e} 없음" if isinstance(e, KeyError) else "JSON 형식이 틀림"
        raise Stop(f"onboarding_config.json이 아닌 것 같습니다: {why}") from None
    # 기기 펌웨어(lib/st_cloud)와 같은 규칙: 등록한 뒤에 기기가 거부하는 일이 없게
    bad = []
    if not isinstance(r["mnid"], str) or not re.fullmatch(r"[!-<>-~]{1,7}", r["mnid"]):
        bad.append("mnId")
    if not isinstance(r["dip_id"], str) or not UUID_RE.fullmatch(r["dip_id"]):
        bad.append("deviceIntegrationProfileKey.id")
    for n in ("dip_major", "dip_minor"):
        if type(r[n]) is not int or not 0 <= r[n] <= 999:
            bad.append(n)
    for n in ("vid", "device_type_id"):
        if not isinstance(r[n], str) or not r[n]:
            bad.append(n)
    if bad:
        raise Stop("onboarding_config.json 값이 이상합니다: " + ", ".join(bad) + " (예제 파일이 아니라 내려받은 파일인지 확인)")
    return r


def find_config():
    found = sorted((Path.home() / "Downloads").glob("onboarding_config*.json"), key=lambda p: p.stat().st_mtime)
    default = str(found[-1]) if found else ""
    a = ask("onboarding_config.json 위치" + (f" (Enter = {default})" if default else "") + ": ").strip('"')
    if not (a or default):
        raise Stop("onboarding_config.json이 필요합니다. 개발자 사이트 > 제품 > Actions > Download Onboarding Config")
    return a or default


def ssl_context():
    c = ssl.create_default_context()  # 인증서·호스트 이름 검사 켜짐
    c.minimum_version = ssl.TLSVersion.TLSv1_2
    return c


class _NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *a, **k):  # 다른 주소로 PAT가 따라가지 않게
        return None


def _tls_hint(e):
    e = getattr(e, "reason", e)
    if isinstance(e, ssl.SSLCertVerificationError):
        return f"서버 인증서를 확인할 수 없어 멈췄습니다 ({e.verify_message}). 백신·회사망이 TLS를 가로채는지, PC 시각이 맞는지 확인하세요."
    return f"연결 실패: {e}"


def api(method, base, resource, pat, payload=None):
    req = urllib.request.Request(f"{base}/{resource}", method=method,
                                 data=None if payload is None else json.dumps(payload).encode())
    req.add_header("Authorization", "Bearer " + pat)
    req.add_header("Accept", "application/json")
    req.add_header("User-Agent", "st-register/1.0")
    if payload is not None:
        req.add_header("Content-Type", "application/json")
    opener = urllib.request.build_opener(urllib.request.HTTPSHandler(context=ssl_context()), _NoRedirect())
    try:
        with opener.open(req, timeout=20) as r:
            body = r.read()
    except urllib.error.HTTPError as e:
        hint = {401: "PAT가 틀렸거나 24시간이 지났습니다. 새로 만드세요.",
                403: "PAT 권한이 부족합니다 (devices, deviceprofiles, locations)."}.get(e.code, "")
        detail = clean(e.read(2000).decode("utf-8", "replace"))[:300]
        raise Stop(f"{resource.split('/')[0]} 요청 거부 ({e.code}). {hint}\n  서버 답: {detail}") from None
    except (urllib.error.URLError, OSError) as e:
        raise Stop(_tls_hint(e)) from None
    try:
        return json.loads(body)
    except ValueError:
        raise Stop(f"{resource.split('/')[0]} 답이 JSON이 아닙니다.") from None


def make_jwt(sn, raw, cfg, now):
    def b64(b):
        return base64.urlsafe_b64encode(b).decode().rstrip("=")

    head = {"alg": "EdDSA", "kty": "OKP", "typ": "JWT", "crv": "Ed25519", "ver": "0.0.1", "kid": sn}
    body = {"iat": now, "exp": now + 3600, "sub": sn, "mnId": cfg["mnid"], "dipId": cfg["dip_id"], "jti": str(uuid.uuid4())}
    text = ".".join(b64(json.dumps(x, separators=(",", ":")).encode()) for x in (head, body))
    sig = _ed25519().Ed25519PrivateKey.from_private_bytes(raw).sign(text.encode())
    return f"{text}.{b64(sig)}"


def broker_url(url):
    """서버가 준 주소 → 기기가 받는 'ssl://호스트:포트'. 모르는 주소면 멈춤 (서명한 토큰을 보내기 전)"""
    try:
        u = urlparse(url)
        host, port = u.hostname, u.port
    except (ValueError, TypeError, AttributeError):
        host = port = None
    if not host or not port or u.scheme not in ("ssl", "mqtts", "tls"):
        raise Stop(f"MQTT 주소 형식을 모르겠습니다: {url}")
    if not host.endswith(BROKER_SUFFIX):
        raise Stop(f"MQTT 주소가 SmartThings가 아닙니다: {host}")
    out = f"ssl://{host}:{port}"
    if len(out) > 95:
        raise Stop("MQTT 주소가 기기 저장 칸(95자)보다 깁니다.")
    return out, host, port


class Mqtt:
    """등록에 필요한 만큼의 MQTT 3.1.1 (TLS): 접속, 구독, QoS 1 보내기, 받기"""

    KEEPALIVE = 120

    def __init__(self, host, port, client_id, password):
        raw = socket.create_connection((host, port), timeout=20)
        try:
            self.s = ssl_context().wrap_socket(raw, server_hostname=host)
        except BaseException:
            raw.close()
            raise
        self.buf = b""
        self.last_tx = 0.0
        try:
            self._connect(client_id, password)
        except BaseException:
            self.s.close()
            raise

    def _connect(self, client_id, password):
        head = self._str("MQTT") + bytes([4, 0xC2]) + struct.pack(">H", self.KEEPALIVE)  # 사용자·암호·clean session
        self._send(0x10, head + self._str(client_id) + self._str(client_id) + self._str(password))
        kind, body = self.packet(20) or (0, b"")
        if kind >> 4 != 2 or len(body) != 2:
            raise Stop("MQTT 접속 답이 없습니다.")
        if body[1] in (4, 5):
            raise Stop("MQTT 접속 거부: 시리얼·공개 키가 개발자 사이트 시험 기기에 등록됐는지, PC 시각이 맞는지 확인하세요.")
        if body[1]:
            raise Stop(f"MQTT 접속 거부 (코드 {body[1]}).")

    @staticmethod
    def _str(s):
        b = s.encode()
        return struct.pack(">H", len(b)) + b

    def _send(self, kind, body):
        n, size = len(body), b""
        while True:
            n, d = n >> 7, n & 127
            size += bytes([d | (128 if n else 0)])
            if not n:
                break
        self.s.settimeout(20)
        self.s.sendall(bytes([kind]) + size + body)
        self.last_tx = time.monotonic()

    def _take(self):
        size, i = 0, 1
        while True:
            if len(self.buf) <= i:
                return None
            size |= (self.buf[i] & 127) << (7 * (i - 1))
            i += 1
            if not self.buf[i - 1] & 128:
                break
            if i > 4:
                raise Stop("MQTT 답 형식이 틀립니다.")
        if len(self.buf) < i + size:
            return None
        r = self.buf[0], self.buf[i:i + size]
        self.buf = self.buf[i + size:]
        return r

    def packet(self, timeout):
        """다음 패킷 (종류 바이트, 내용). 시간이 다 되면 None"""
        end = time.monotonic() + timeout
        while True:
            p = self._take()
            if p:
                return p
            left = end - time.monotonic()
            if left <= 0:
                return None
            if time.monotonic() - self.last_tx > self.KEEPALIVE / 2:
                self._send(0xC0, b"")
            self.s.settimeout(min(left, 5))
            try:
                d = self.s.recv(4096)
            except TimeoutError:
                continue
            if not d:
                raise Stop("MQTT 서버가 연결을 끊었습니다.")
            self.buf += d

    def subscribe(self, topic):
        self._send(0x82, struct.pack(">H", 1) + self._str(topic) + b"\0")

    def publish(self, topic, payload):
        self._send(0x32, self._str(topic) + struct.pack(">H", 2) + payload)

    def message(self, timeout):
        """다음 알림 (JSON dict). 시간이 다 되면 None"""
        end = time.monotonic() + timeout
        while True:
            p = self.packet(max(0, end - time.monotonic()))
            if p is None:
                return None
            kind, body = p
            if kind >> 4 == 9 and body[-1:] == b"\x80":
                raise Stop("알림 구독이 거부됐습니다.")
            if kind >> 4 != 3:
                continue
            n = 2 + struct.unpack(">H", body[:2])[0]
            if kind >> 1 & 3:
                self._send(0x40, body[n:n + 2])
                n += 2
            try:
                d = json.loads(body[n:].rstrip(b"\0"))
            except ValueError:
                continue
            if isinstance(d, dict):
                return d

    def close(self):
        try:
            self._send(0xE0, b"")
        except OSError:
            pass
        self.s.close()


def cmd_register(args):
    st = load_state()
    sn, raw, _ = need_key(st)
    if st.get("device_id"):
        say(f"[2/3] 이미 등록했습니다 (device id {st['device_id']}).")
        if not args.again:
            say(f"다음: {SELF} install")
            say("앱에서 기기를 지웠다면: register --again")
            return
        if not confirm("앱에서 그 기기를 지웠고, 새로 등록할까요?"):
            raise Stop("취소했습니다. 바뀐 것은 없습니다.")
    elif st.get("sent"):
        say("지난번에 등록 요청을 보낸 뒤 결과를 받지 못했습니다.")
        say("SmartThings 앱에 새 기기가 생겼으면 먼저 앱에서 지우세요 (같은 기기가 둘이 되지 않게).")
        if not confirm("앱을 확인했고, 다시 등록할까요?"):
            raise Stop("취소했습니다.")

    cfg = st.get("config")
    if args.config or not cfg:
        cfg = read_config(args.config or find_config())
        st["config"] = cfg
        save_state(st)
    say("[2/3] SmartThings에 등록합니다.")
    say(f"  프로필 {cfg['dip_id']} / {cfg['dip_major']}.{cfg['dip_minor']}, mnId {cfg['mnid']}")
    say("  (제품을 고쳐 파일을 다시 받았으면 --config 파일위치 로 다시 읽습니다)")

    pat = getpass.getpass("PAT (화면에 안 보임, 저장 안 함): ").strip()
    if not re.fullmatch(r"[!-~]+", pat):
        hide(pat)
        raise Stop("PAT가 비었거나 이상한 글자가 있습니다. 마우스 오른쪽 버튼으로 붙여 넣어 보세요.")
    hide(pat)

    locs = api("GET", API_URL, "locations", pat).get("items") or []
    if not locs:
        raise Stop("이 계정에 위치가 없습니다. SmartThings 앱에서 먼저 만드세요.")
    loc = locs[choose("위치를 고르세요.", [x["name"] for x in locs])]
    lid = loc["locationId"]
    rooms = api("GET", API_URL, f"locations/{quote(lid, safe='')}/rooms", pat).get("items") or []
    if rooms:
        room = rooms[choose("방을 고르세요.", [x["name"] for x in rooms])]
    else:
        room = {"roomId": lid, "name": "(방 없음)"}  # 삼성 도구와 같음
    label = ask("앱에 보일 이름 (Enter = 프로필 이름): ")

    say()
    say(f"  위치·방 : {loc['name']} / {room['name']}")
    say(f"  시리얼  : {sn}")
    say(f"  이름    : {label or '(프로필 이름)'}")
    if not confirm("이대로 등록할까요?"):
        raise Stop("취소했습니다. 서버에 등록하지 않았습니다.")

    serial_hash, lookup = str(uuid.uuid4()), str(uuid.uuid4())
    say("등록 준비 요청 ...")
    api("POST", GG_URL, "devices/provisioning/", pat,
        {"serialHash": serial_hash, "provisioningTs": int(time.time() * 1000), "lookupId": lookup,
         "locationId": lid, "roomId": room["roomId"]})
    found = api("GET", GG_URL, f"mqtt/broker/{quote(lid, safe='')}", pat)
    url, host, port = broker_url(found.get("url") if isinstance(found, dict) else None)
    say(f"MQTT 접속 {host}:{port} ...")
    jwt = hide(make_jwt(sn, raw, cfg, int(time.time())))
    try:
        m = Mqtt(host, port, sn, jwt)
        try:
            device_id = _exchange(m, st, sn, cfg, serial_hash, lookup, label)
        finally:
            m.close()
    except OSError as e:
        raise Stop(_tls_hint(e)) from None
    st.update(device_id=device_id, server_url=url)
    st.pop("sent", None)
    st.pop("installed", None)
    save_state(st)
    say(f"등록했습니다. device id {device_id}")
    say(f"다음: 기기를 USB로 연결하고  {SELF} install")


def _exchange(m, st, sn, cfg, serial_hash, lookup, label):
    m.subscribe(TOPIC_NOTIFY + sn)
    end, last = time.monotonic() + EVENT_TIMEOUT_S, "없음"
    while last != "connect.success":
        d = m.message(max(0, end - time.monotonic()))
        if d is None:
            raise Stop(f"접속 확인(connect.success)이 {EVENT_TIMEOUT_S}초 안에 오지 않았습니다 (마지막 알림: {last}). 아직 등록 전이니 다시 실행하면 됩니다.")
        last = d.get("event", last)
    msg = {"lookupId": lookup, "serialHash": serial_hash, "mnId": cfg["mnid"], "vid": cfg["vid"],
           "deviceTypeId": cfg["device_type_id"],
           "deviceIntegrationProfileKey": {"id": cfg["dip_id"], "majorVersion": cfg["dip_major"], "minorVersion": cfg["dip_minor"]},
           "type": "MQTT"}
    if label:
        msg["label"] = label
    say("등록 요청 ...")
    # 결과를 못 받고 끊기면 다음 실행에서 두 번 등록되지 않게 알림
    st.pop("device_id", None)
    st.pop("server_url", None)
    st["sent"] = True
    save_state(st)
    m.publish(TOPIC_REGISTER, json.dumps(msg).encode())
    end, other = time.monotonic() + RESULT_TIMEOUT_S, ""
    while True:
        d = m.message(max(0, end - time.monotonic()))
        if d is None:
            raise Stop(f"등록 결과가 {RESULT_TIMEOUT_S}초 안에 오지 않았습니다. 앱에 기기가 생겼는지 확인한 뒤 다시 실행하세요."
                       + (f"\n  마지막 알림: {other[:300]}" if other else ""))
        if "deviceId" in d:
            if not isinstance(d["deviceId"], str) or not UUID_RE.fullmatch(d["deviceId"]):
                raise Stop("서버가 준 device id 형식이 기기가 받는 것과 다릅니다.")
            return d["deviceId"]
        other = json.dumps(d, ensure_ascii=False)


# --- 3) install ---
def check_port(port):
    m = re.fullmatch(r"(?:\\\\\.\\)?COM(\d{1,3})", port.strip(), re.I)
    if not m or not int(m[1]):
        raise Stop(f"포트 이름이 이상합니다: {port} (예: COM8)")
    if int(m[1]) in FORBIDDEN_PORTS:
        raise Stop(f"COM{int(m[1])}은 쓰지 않습니다 (다른 기기).")
    return f"COM{int(m[1])}"


def open_serial(port):
    try:
        import serial
    except ImportError:
        raise Stop("pyserial 라이브러리가 없습니다: python -m pip install pyserial") from None
    s = serial.Serial()
    s.port, s.baudrate, s.timeout, s.write_timeout = port, 115200, 0.2, 5
    s.dtr = s.rts = False  # 포트를 여는 것만으로 리셋되지 않게
    try:
        s.open()
    except (OSError, ValueError):  # SerialException도 OSError
        raise Stop(f"{port}을 열 수 없습니다. USB 연결과, 다른 시리얼 모니터가 닫혔는지 확인하세요.") from None
    return s


class Device:
    def __init__(self, ser):
        self.ser = ser
        self.buf = b""

    def send(self, line):
        self.ser.write(line.encode() + b"\n")

    def lines(self, timeout):
        end = time.monotonic() + timeout
        while True:
            while b"\n" in self.buf:
                one, self.buf = self.buf.split(b"\n", 1)
                yield one.decode("utf-8", "replace").rstrip("\r")
            if time.monotonic() >= end:
                return
            self.buf += self.ser.read(256)

    def show(self):
        """'st show' → {이름: 값 (없으면 None)}. 우리 직결 펌웨어가 아니면 빈 dict"""
        self.send("")
        self.send("st show")
        got, started = {}, False
        for ln in self.lines(REPLY_TIMEOUT_S):
            started = started or ln.startswith("[st] 등록 값 (")
            m = re.fullmatch(r"  (\w+) +(.+)", ln)
            if started and m and m[1] in FIELDS:
                got[m[1]] = None if m[2] == "없음" else m[2]
                if len(got) == len(FIELDS):
                    break
        return got

    def reboot_id(self):
        """재부팅 로그에서 (펌웨어 버전, 기기 id 4자리)"""
        self.send("reboot")
        fw = None
        for ln in self.lines(BOOT_TIMEOUT_S):
            m = re.match(r"\[aqmon\] ([^,]+), ", ln)
            if m:
                fw = m[1]
            m = re.match(r"\[net\] mDNS aqmon-([0-9a-f]{4})\.local|\[wifi\] 설정 모드 AQMON-([0-9A-Fa-f]{4})", ln)
            if m and fw:
                return fw, (m[1] or m[2]).lower()
        return fw, None

    def set(self, name, value):
        self.send(f"st set {name} {value}")
        for ln in self.lines(REPLY_TIMEOUT_S):
            if ln.startswith(f"[st] {name} 저장"):
                return
            if ln.startswith((f"[st] {name} 값 형식", "[st] 저장 실패", "[st] 모르는 이름", "[st] 사용법")):
                raise Stop(f"기기가 {name}을 받지 않았습니다: {ln}")
        raise Stop(f"{name}을 보낸 뒤 기기 답이 없습니다. 다시 실행하면 처음부터 다시 넣습니다.")


def missing(got, want):
    return [n for n in FIELDS if (not got.get(n) if n == "prikey" else got.get(n) != want[n])]


def cmd_install(args):
    port = check_port(args.port)
    st = load_state()
    sn, raw, pub = need_key(st)
    if not st.get("device_id"):
        raise Stop(f"아직 등록 전입니다. 먼저: {SELF} register")
    c = st["config"]
    want = {"device_id": st["device_id"], "server_url": st["server_url"], "sn": sn, "pubkey": pub,
            "prikey": base64.b64encode(raw).decode(), "mnid": c["mnid"], "dip_id": c["dip_id"],
            "dip_major": str(c["dip_major"]), "dip_minor": str(c["dip_minor"])}
    say(f"[3/3] {port} 기기에 등록 값을 넣습니다. 어느 기기인지 확인하려고 기기를 한 번 재부팅합니다.")
    if not confirm(f"{port} 기기를 재부팅해도 될까요?"):
        raise Stop("취소했습니다. 기기에 보낸 것은 없습니다.")
    ser = open_serial(port)
    try:
        dev = Device(ser)
        if not dev.show():
            raise Stop("직결 시험 펌웨어의 답이 아닙니다. 등록 값은 보내지 않았습니다 (env:esp32_st24_nobt 펌웨어인지 확인).")
        say(f"재부팅하고 기기 이름을 기다립니다 (최대 {BOOT_TIMEOUT_S}초) ...")
        fw, ident = dev.reboot_id()
        if ident is None:
            raise Stop("기기 이름(aqmon-xxxx)을 확인하지 못했습니다. 등록 값은 보내지 않았습니다. Wi-Fi 연결을 확인하세요.")
        if ident != EXPECT_ID:
            raise Stop(f"다른 기기입니다: aqmon-{ident} (넣을 기기는 aqmon-{EXPECT_ID}). 등록 값은 보내지 않았습니다.")
        say(f"기기 확인: aqmon-{ident}, 펌웨어 {fw}")
        now = dev.show()
        if not now:
            raise Stop("재부팅 뒤 기기 답이 없습니다. 등록 값은 보내지 않았습니다.")
        if now.get("device_id") not in (None, want["device_id"]):
            say(f"기기에 다른 등록 값이 있습니다 (device id {now['device_id']}).")
            if not confirm("덮어쓸까요?"):
                raise Stop("취소했습니다. 기기 값은 그대로입니다.")
        for n in FIELDS:
            dev.set(n, want[n])
            say(f"  {n} 넣음")
        bad = missing(dev.show(), want)
        if bad:
            raise Stop("넣은 뒤 확인에서 빠지거나 다른 값: " + ", ".join(bad) + ". 다시 실행하세요.")
    except OSError:  # 시리얼 오류 글에 보낸 내용이 들어가지 않게 이유는 뺌
        raise Stop("시리얼 연결이 끊겼습니다. USB를 확인하고 다시 실행하세요.") from None
    finally:
        ser.close()
    st["installed"] = True
    save_state(st)
    say("9개 값을 모두 확인했습니다 (개인 키는 있음만 확인).")
    say("다음: 기기를 재부팅하고 개발자 메뉴 > 통신 > 연결 방식에서 직결을 고른 뒤, 앱에서 값이 오는지 확인하세요.")


# --- 상태 ---
def cmd_status(args):
    st = load_state()
    steps = [("keys", "시리얼·키", bool(st.get("sn"))), ("register", "SmartThings 등록", bool(st.get("device_id"))),
             ("install", "기기에 넣기", bool(st.get("installed")))]
    for i, (_, name, done) in enumerate(steps, 1):
        say(f"  {i}. {name:<16} {'끝' if done else '아직'}")
    if st.get("sn"):
        say(f"  시리얼 {st['sn']}" + (f", device id {st['device_id']}" if st.get("device_id") else ""))
    todo = next((c for c, _, done in steps if not done), None)
    say(f"다음: {SELF} {todo}" if todo else "모두 끝났습니다.")


def select_device(ident):
    global EXPECT_ID, SELF
    if ident not in DEVICE_PORTS:
        raise Stop(f"모르는 기기: {ident} (쓸 수 있는 것: {', '.join(DEVICE_PORTS)})")
    if ident != EXPECT_ID:
        SELF = SELF.split(" --device")[0] + ("" if ident == "f9d0" else f" --device {ident}")
    EXPECT_ID = ident


def main(argv=None):
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="replace")
    ap = argparse.ArgumentParser(description="SmartThings 직결 등록 도구 (안내서 docs/st-direct-setup.md)")
    ap.set_defaults(run=cmd_status)
    ap.add_argument("--device", default="f9d0", help="기기 이름 끝 4자리: f9d0(빵판, 기본) 또는 2d70(손 케이스)")
    sub = ap.add_subparsers()
    p = sub.add_parser("keys", help="1) 시리얼 번호와 키 쌍 만들기")
    p.add_argument("--new", action="store_true", help="있는 키 대신 새로 만들기")
    p.set_defaults(run=cmd_keys)
    p = sub.add_parser("register", help="2) SmartThings에 등록")
    p.add_argument("--config", help="onboarding_config.json 위치")
    p.add_argument("--again", action="store_true", help="앱에서 기기를 지운 뒤 다시 등록")
    p.set_defaults(run=cmd_register)
    p = sub.add_parser("install", help="3) 기기에 등록 값 넣기")
    p.add_argument("--port", help="시리얼 포트 (기본 f9d0 COM8, 2d70 COM14. COM7은 거부)")
    p.set_defaults(run=cmd_install)
    args = ap.parse_args(argv)
    try:
        select_device(args.device)
        if getattr(args, "port", "") is None:
            args.port = DEVICE_PORTS[EXPECT_ID]
        args.run(args)
        return 0
    except Stop as e:
        say(f"\n멈춤: {e}")
    except (KeyboardInterrupt, EOFError):
        say("\n멈춤: 같은 명령을 다시 실행하면 이어서 합니다.")
    except Exception as e:  # 추적 기록에는 비밀값이 섞일 수 있어 종류와 줄만
        tb = e.__traceback__
        while tb.tb_next:
            tb = tb.tb_next
        say(f"\n예상 못 한 오류: {type(e).__name__} (줄 {tb.tb_lineno})")
    return 1


if __name__ == "__main__":
    sys.exit(main())
