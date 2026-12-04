#!/usr/bin/env python3
"""펌웨어 용량 보고 (리팩토링 1단계 측정용).

빌드 산출물(firmware.elf·firmware.map·firmware.bin·partitions.bin)을 읽어
  (a) firmware.bin 크기와 파티션 앱 칸 대비 비율
  (b) 영역별 크기 .text / .rodata / .data / .bss (xtensa size -A)
  (c) 큰 심볼 상위 N개 (xtensa nm --size-sort)
  (d) 범주별 합계 (efontKR 글꼴, FreeSans 글꼴, LovyanGFX, Wi-Fi·네트워크, 프로젝트 lib·src, 기타)
를 표로 출력한다. 범주 합계는 링커 map의 입력 섹션을 오브젝트·섹션 이름으로 나눠 더한 값.

사용:
  python tools/size_report.py esp32            # 빌드 디렉터리 = $PLATFORMIO_BUILD_DIR/esp32 (없으면 P:/build-check/esp32)
  python tools/size_report.py P:/build-check/esp32 --md   # 마크다운 표
  옵션: --top N (기본 30), --toolchain DIR (xtensa-*-elf-nm/size가 있는 bin 폴더)
"""
import argparse
import glob
import os
import re
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
FIRMWARE_DIR = os.path.dirname(HERE)

# Wi-Fi·TCP/IP·HTTP·mDNS·TLS 관련 아카이브 (ESP-IDF + Arduino 라이브러리)
NET_LIBS = {
    "net80211", "pp", "mesh", "phy", "esp_phy", "coexist", "esp_wifi", "wpa_supplicant", "smartconfig",
    "wifi_provisioning", "protocomm", "protobuf-c", "espnow", "lwip", "esp_netif", "tcpip_adapter", "esp_eth",
    "mdns", "mbedcrypto", "mbedtls", "mbedtls_2", "mbedx509", "esp-tls", "esp_http_client", "esp_http_server",
    "WiFi", "WebServer", "HTTPClient", "WiFiClientSecure", "ESPmDNS", "DNSServer", "ArduinoOTA", "NetworkClientSecure",
}
BT_LIBS = {"btdm_app", "bt", "BLE", "BluetoothSerial"}

CATEGORIES = [
    "efontKR 글꼴",
    "FreeSans 글꼴",
    "LovyanGFX (글꼴 제외)",
    "Wi-Fi·네트워크",
    "Bluetooth",
    "프로젝트 lib",
    "프로젝트 src",
    "기타 (IDF·Arduino 코어·libc 등)",
]


def project_libs():
    d = os.path.join(FIRMWARE_DIR, "lib")
    return {n for n in os.listdir(d) if os.path.isdir(os.path.join(d, n))} if os.path.isdir(d) else set()


def resolve_build_dir(arg):
    if os.path.isdir(arg) and os.path.exists(os.path.join(arg, "firmware.elf")):
        return arg
    base = os.environ.get("PLATFORMIO_BUILD_DIR") or "P:/build-check"
    d = os.path.join(base, arg)
    if not os.path.exists(os.path.join(d, "firmware.elf")):
        sys.exit("firmware.elf 없음: %s (env 이름 또는 빌드 디렉터리를 주세요)" % d)
    return d


def find_tool(name, toolchain):
    cands = []
    if toolchain:
        cands += glob.glob(os.path.join(toolchain, "xtensa-*-elf-%s*" % name))
    core = os.environ.get("PLATFORMIO_CORE_DIR") or "P:/"
    cands += sorted(glob.glob(os.path.join(core, "packages", "toolchain-xtensa-esp32*", "bin", "xtensa-*-elf-%s*" % name)))
    cands += sorted(glob.glob(os.path.expanduser("~/.platformio/packages/toolchain-xtensa-esp32*/bin/xtensa-*-elf-%s*" % name)))
    for c in cands:
        if os.path.isfile(c):
            return c
    sys.exit("xtensa %s 를 찾지 못함 (--toolchain 지정)" % name)


def app_partitions(build_dir):
    """partitions.bin (32바이트 항목) → [(label, offset, size)] (type 0 = app)."""
    p = os.path.join(build_dir, "partitions.bin")
    if not os.path.exists(p):
        return []
    data = open(p, "rb").read()
    out = []
    for i in range(0, len(data) - 31, 32):
        magic, ptype, _sub, off, size = struct.unpack_from("<HBBII", data, i)
        if magic != 0x50AA:
            break
        label = data[i + 12:i + 28].split(b"\0")[0].decode("ascii", "replace")
        if ptype == 0:
            out.append((label, off, size))
    return out


def section_sizes(size_tool, elf):
    out = subprocess.run([size_tool, "-A", elf], capture_output=True, text=True, check=True).stdout
    secs = {}
    for line in out.splitlines():
        m = re.match(r"^(\.\S+)\s+(\d+)\s+(\d+)", line)
        if m:
            secs[m.group(1)] = int(m.group(2))
    groups = {".text": 0, ".rodata": 0, ".data": 0, ".bss": 0}
    for name, sz in secs.items():
        if name.startswith((".debug", ".xt", ".comment", ".xtensa")) or "noload" in name:
            continue
        if "bss" in name or "noinit" in name:
            groups[".bss"] += sz
        elif "rodata" in name or name == ".flash.appdesc":
            groups[".rodata"] += sz
        elif "data" in name:
            groups[".data"] += sz
        elif "text" in name or "vectors" in name or name.startswith(".phyiram"):
            groups[".text"] += sz
    return groups


def classify(section, obj, plibs):
    s = section + " " + obj
    if "efont_kr" in s or "efontKR" in s:
        return CATEGORIES[0]
    if "FreeSans" in s:
        return CATEGORIES[1]
    if "/LovyanGFX/" in obj:
        return CATEGORIES[2]
    m = re.search(r"lib([A-Za-z0-9_\-]+)\.a(\(|$)", obj)
    lib = m.group(1) if m else None
    if lib in NET_LIBS:
        return CATEGORIES[3]
    if lib in BT_LIBS:
        return CATEGORIES[4]
    if lib in plibs:
        return CATEGORIES[5]
    if lib is None and "/packages/" not in obj and re.search(r"/src/[^()]*\.o$", obj):
        return CATEGORIES[6]
    return CATEGORIES[7]


def map_categories(map_path, plibs):
    """링커 map의 입력 섹션을 범주별로 더함. 반환: {범주: [플래시 바이트, RAM(data+bss) 바이트]}."""
    totals = {c: [0, 0] for c in CATEGORIES}
    started = False
    out_sec = None
    pending = None
    re_out = re.compile(r"^(\.\S+)(?:\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+))?")
    re_in_full = re.compile(r"^ (\S+)\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)\s+(\S.*)$")
    re_in_cont = re.compile(r"^\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)\s+(\S.*)$")
    re_in_name = re.compile(r"^ (\.\S+|COMMON)\s*$")
    with open(map_path, encoding="utf-8", errors="replace") as f:
        for line in f:
            if not started:
                started = line.startswith("Linker script and memory map")
                continue
            if line[:1] == ".":
                m = re_out.match(line)
                out_sec = m.group(1)
                pending = None
                continue
            if out_sec is None or out_sec.startswith((".debug", ".xt", ".comment", ".xtensa")) or "noload" in out_sec:
                continue
            m = re_in_full.match(line)
            if m:
                name, addr, size, obj = m.group(1), int(m.group(2), 16), int(m.group(3), 16), m.group(4)
            else:
                m = re_in_cont.match(line)
                if m and pending is not None:
                    name, addr, size, obj = pending, int(m.group(1), 16), int(m.group(2), 16), m.group(3)
                else:
                    m2 = re_in_name.match(line)
                    pending = m2.group(1) if m2 else None
                    continue
            pending = None
            if size == 0 or addr == 0 or obj.startswith("(size"):
                continue
            obj = obj.strip().replace("\\", "/")
            cat = classify(name, obj, plibs)
            is_bss = "bss" in out_sec or "noinit" in out_sec
            is_data = out_sec.startswith((".dram0.data", ".rtc.data", ".rtc.force_slow"))
            if is_bss:
                totals[cat][1] += size
            else:
                totals[cat][0] += size
                if is_data:
                    totals[cat][1] += size
    return totals


def top_symbols(nm_tool, elf, n):
    out = subprocess.run([nm_tool, "-S", "--size-sort", "-C", elf], capture_output=True, text=True,
                         check=True, encoding="utf-8", errors="replace").stdout
    rows = []
    for line in out.splitlines():
        parts = line.split(None, 3)
        if len(parts) == 4:
            rows.append((int(parts[1], 16), parts[2], parts[3]))
    rows.sort(key=lambda r: -r[0])
    return rows[:n]


def kb(n):
    return "%.1f" % (n / 1024.0)


def table(headers, rows, md, align=None):
    rows = [[str(c) for c in r] for r in rows]
    if md:
        al = align or ["l"] * len(headers)
        lines = ["| " + " | ".join(headers) + " |",
                 "|" + "|".join("---:" if a == "r" else "---" for a in al) + "|"]
        lines += ["| " + " | ".join(c.replace("|", "\\|") for c in r) + " |" for r in rows]
        return "\n".join(lines)
    w = [max(len(h), *(len(r[i]) for r in rows)) if rows else len(h) for i, h in enumerate(headers)]
    al = align or ["l"] * len(headers)
    fmt = lambda r: "  ".join(c.rjust(w[i]) if al[i] == "r" else c.ljust(w[i]) for i, c in enumerate(r))
    return "\n".join([fmt(headers), "  ".join("-" * x for x in w)] + [fmt(r) for r in rows])


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("target", help="env 이름(esp32 등) 또는 빌드 디렉터리")
    ap.add_argument("--md", action="store_true", help="마크다운 표로 출력")
    ap.add_argument("--top", type=int, default=30, help="큰 심볼 개수 (기본 30)")
    ap.add_argument("--toolchain", help="xtensa 툴체인 bin 폴더")
    a = ap.parse_args()

    bdir = resolve_build_dir(a.target)
    elf, mp, binf = (os.path.join(bdir, "firmware." + x) for x in ("elf", "map", "bin"))
    size_tool, nm_tool = find_tool("size", a.toolchain), find_tool("nm", a.toolchain)
    h = (lambda t: "### " + t) if a.md else (lambda t: "== " + t + " ==")
    out = []

    # (a) bin 크기와 앱 칸
    bin_size = os.path.getsize(binf)
    apps = app_partitions(bdir)
    out.append(h("(a) firmware.bin 과 파티션 앱 칸 (%s)" % os.path.basename(os.path.normpath(bdir))))
    rows = [["firmware.bin", "%d" % bin_size, kb(bin_size), "", ""]]
    for label, off, size in apps:
        rows.append(["앱 칸 %s @0x%X" % (label, off), "%d" % size, kb(size),
                     "%.1f%%" % (100.0 * bin_size / size), kb(size - bin_size)])
    out.append(table(["항목", "바이트", "KB", "bin 비율", "남는 KB"], rows, a.md, ["l", "r", "r", "r", "r"]))

    # (b) 영역별
    g = section_sizes(size_tool, elf)
    out.append("")
    out.append(h("(b) 영역별 크기 (xtensa size -A, 묶음)"))
    out.append(table(["영역", "바이트", "KB"], [[k, v, kb(v)] for k, v in g.items()], a.md, ["l", "r", "r"]))
    if not a.md:
        out.append("  .text = iram0 + flash.text, .rodata = flash.rodata + appdesc, .data = dram0.data, .bss = dram0.bss·noinit")

    # (d) 범주별
    cats = map_categories(mp, project_libs())
    flash_sum = sum(v[0] for v in cats.values())
    out.append("")
    out.append(h("(d) 범주별 합계 (링커 map 입력 섹션)"))
    rows = []
    for c in CATEGORIES:
        fl, ram = cats[c]
        rows.append([c, fl, kb(fl), "%.1f%%" % (100.0 * fl / bin_size), ram])
    rows.append(["합계", flash_sum, kb(flash_sum), "%.1f%%" % (100.0 * flash_sum / bin_size), sum(v[1] for v in cats.values())])
    out.append(table(["범주", "플래시 B", "플래시 KB", "bin 대비", "RAM B (data+bss)"], rows, a.md,
                     ["l", "r", "r", "r", "r"]))
    if not a.md:
        out.append("  플래시 = text+rodata+data (bin에 들어가는 것). 합계와 bin 차이는 이미지 헤더·정렬 여백")

    # (c) 큰 심볼
    out.append("")
    out.append(h("(c) 큰 심볼 상위 %d (nm --size-sort)" % a.top))
    rows = []
    for size, typ, name in top_symbols(nm_tool, elf, a.top):
        if len(name) > 90:
            name = name[:87] + "..."
        rows.append([size, kb(size), typ, name])
    out.append(table(["바이트", "KB", "종류", "심볼"], rows, a.md, ["r", "r", "l", "l"]))
    print("\n".join(out))


if __name__ == "__main__":
    main()
