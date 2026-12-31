#!/usr/bin/env python3
"""제품 코드 크기·의존 검사 (리팩토링 R7·R10, docs/refactoring-plan.md).

  python tools/code_check.py            지금 수치를 기준(tools/baseline/code_check.json)과 비교, 나빠지면 실패
  python tools/code_check.py --list     긴 함수·큰 파일·거꾸로 된 의존 목록
  python tools/code_check.py --update   기준을 지금 수치로 (나아졌을 때만 쓸 것)

대상: src/, lib/ 의 .h .cpp .c (bring-up 프로그램, 글꼴·웹 화면 생성 파일 제외)
- 함수 길이: 함수 본문 여는 줄부터 닫는 줄까지 (괄호 짝으로 찾는 간이 방식, 람다는 바깥 함수에 포함)
- 의존 방향 (R7): main → app → display·net·sensors·storage·st → lib. 아래 층이 위 층을 include하면 '거꾸로'.
  lib/는 src/를 include하지 않고 Arduino 헤더를 쓰지 않음
"""
import argparse
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BASELINE = os.path.join(ROOT, "tools", "baseline", "code_check.json")
EXCLUDE = ("src/bringup/", "src/display/fonts/", "lib/web_view/", "lib/ui/font_charset.h")
FUNC_LONG = 60
FUNC_VERY_LONG = 100
FILE_BIG = 500
# 층 번호: 큰 쪽이 위. 아래 층이 위 층을 include하면 거꾸로
LAYER = {"main": 4, "app": 3, "display": 2, "net": 2, "sensors": 2, "storage": 2, "st": 2, "power": 2, "lib": 1}
ARDUINO_HEADERS = ("Arduino.h", "Wire.h", "WiFi.h", "SPI.h", "esp_", "freertos/", "nvs.h", "nvs_flash.h",
                   "LovyanGFX.hpp", "Preferences.h", "LittleFS.h", "HardwareSerial.h")
CONTROL = {"if", "for", "while", "switch", "catch", "return", "sizeof", "do", "else"}


def sources():
    out = []
    for top in ("src", "lib"):
        for d, _, files in os.walk(os.path.join(ROOT, top)):
            for f in files:
                if not f.endswith((".h", ".cpp", ".c")):
                    continue
                rel = os.path.relpath(os.path.join(d, f), ROOT).replace("\\", "/")
                if rel.startswith(EXCLUDE) or rel in EXCLUDE:
                    continue
                out.append(rel)
    return sorted(out)


def strip(text):
    """주석·문자열·문자 상수를 같은 길이의 공백으로 (줄 번호 유지)"""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r"[^\n]", " ", text[i:j]))
            i = j
        elif c == 'R' and text.startswith('R"', i) and (i == 0 or not (text[i - 1].isalnum() or text[i - 1] == "_")):
            m = re.match(r'R"([^(\s]*)\(', text[i:])
            if not m:
                out.append(c)
                i += 1
                continue
            end = text.find(")" + m.group(1) + '"', i)
            j = n if end < 0 else end + len(m.group(1)) + 2
            out.append(re.sub(r"[^\n]", " ", text[i:j]))
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            j = min(j + 1, n)
            out.append(" " * (j - i))
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def functions(text):
    """(이름, 시작 줄, 줄 수) 목록. 바깥(namespace·class·extern) 안의 함수 본문만"""
    s = strip(text)
    # 전처리 줄은 지움 (#if 갈래의 괄호 짝이 어긋나지 않게 #else 쪽은 그대로 둠: 간이 방식)
    s = re.sub(r"(?m)^[ \t]*#.*(\\\n.*)*$", lambda m: re.sub(r"[^\n]", " ", m.group(0)), s)
    res, stack, i, n = [], [], 0, len(s)
    last = 0  # 지난 ; { } 다음 자리 = 지금 선언의 시작
    while i < n:
        c = s[i]
        if c == "{":
            head = s[last:i]
            kind = "block"
            if not stack or stack[-1][0] == "scope":
                h = " ".join(head.split())
                if re.search(r"\b(namespace|class|struct|union|enum)\b[^()]*$", h) or re.search(r'extern\s*$', h) \
                        or h.endswith("extern") or re.match(r"^extern\s*$", h):
                    kind = "scope"
                elif re.search(r"=\s*$", h) or h.endswith("=") or h == "":
                    kind = "block"
                elif re.search(r"\)\s*(const|override|final|noexcept|mutable|volatile|&|&&|\s)*(->\s*[\w:<>,\s\*&]+)?$", h) \
                        or re.search(r"\)\s*:\s*.+$", h):
                    m = re.search(r"([~\w:]+(?:operator\s*\S+)?)\s*\(", h)
                    name = m.group(1) if m else "?"
                    if name.split("::")[-1] in CONTROL:
                        kind = "block"
                    else:
                        kind = ("func", name, s.count("\n", 0, i) + 1)
                elif re.search(r"\bextern\s*$", h):
                    kind = "scope"
            stack.append(("scope",) if kind == "scope" else (kind if isinstance(kind, tuple) else ("block",)))
            last = i + 1
        elif c == "}":
            if stack:
                top = stack.pop()
                if top[0] == "func":
                    end = s.count("\n", 0, i) + 1
                    res.append((top[1], top[2], end - top[2] + 1))
            last = i + 1
        elif c == ";":
            last = i + 1
        i += 1
    return res


def layer_of(rel):
    if rel.startswith("lib/"):
        return "lib"
    if rel == "src/main.cpp":
        return "main"
    parts = rel.split("/")
    return parts[1] if len(parts) > 2 else "main"


def includes(text):
    return re.findall(r'(?m)^\s*#\s*include\s*[<"]([^">]+)[">]', text)


def resolve(rel, inc):
    """include 대상의 층 (모르면 None)"""
    here = os.path.dirname(rel)
    for base in (here, "src", "include"):
        p = os.path.normpath(os.path.join(base, inc)).replace("\\", "/")
        if os.path.exists(os.path.join(ROOT, p)):
            if p.startswith("src/"):
                return layer_of(p), p
            if p.startswith("lib/"):
                return "lib", p
            return None, p
    if "/" not in inc:  # lib 헤더는 이름만으로 찾음
        for d, _, files in os.walk(os.path.join(ROOT, "lib")):
            if inc in files:
                return "lib", os.path.relpath(os.path.join(d, inc), ROOT).replace("\\", "/")
    return None, inc


def measure():
    files, funcs, back = [], [], []
    for rel in sources():
        with open(os.path.join(ROOT, rel), encoding="utf-8", errors="replace") as f:
            text = f.read()
        files.append((rel, text.count("\n") + (0 if text.endswith("\n") else 1)))
        for name, line, length in functions(text):
            funcs.append((rel, name, line, length))
        me = layer_of(rel)
        for inc in includes(text):
            lay, target = resolve(rel, inc)
            if me == "lib" and (inc.startswith(ARDUINO_HEADERS) or (lay is not None and lay != "lib")):
                back.append((rel, inc))
            elif lay is not None and LAYER[lay] > LAYER[me]:
                back.append((rel, inc))
            elif lay is not None and lay != me and LAYER[lay] == LAYER[me] and me != "lib":
                pass  # 같은 층끼리는 허용 (display ↔ net 등)
    long_f = [f for f in funcs if f[3] > FUNC_LONG]
    return {
        "files": len(files),
        "big_files": sum(1 for _, n in files if n > FILE_BIG),
        "max_file_lines": max(n for _, n in files),
        "functions": len(funcs),
        "long_functions": len(long_f),
        "very_long_functions": sum(1 for f in funcs if f[3] > FUNC_VERY_LONG),
        "max_function_lines": max(f[3] for f in funcs),
        "backward_includes": len(back),
        "main_cpp_lines": dict(files).get("src/main.cpp", 0),
    }, files, sorted(long_f, key=lambda f: -f[3]), back


# 늘면 나쁜 수치 (files·functions는 참고만)
WORSE_IF_UP = ("big_files", "max_file_lines", "long_functions", "very_long_functions", "max_function_lines",
               "backward_includes", "main_cpp_lines")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--update", action="store_true")
    a = ap.parse_args()
    now, files, long_f, back = measure()
    if a.list:
        print("큰 파일 (> %d줄):" % FILE_BIG)
        for rel, n in sorted(files, key=lambda x: -x[1]):
            if n > FILE_BIG:
                print("  %5d  %s" % (n, rel))
        print("긴 함수 (> %d줄):" % FUNC_LONG)
        for rel, name, line, length in long_f:
            print("  %5d  %s:%d  %s" % (length, rel, line, name))
        print("거꾸로 된 include:")
        for rel, inc in back:
            print("  %s → %s" % (rel, inc))
    if a.update:
        os.makedirs(os.path.dirname(BASELINE), exist_ok=True)
        with open(BASELINE, "w", encoding="utf-8", newline="\n") as f:
            json.dump(now, f, indent=2, ensure_ascii=False)
            f.write("\n")
        print("기준 저장: " + os.path.relpath(BASELINE, ROOT))
        return 0
    try:
        with open(BASELINE, encoding="utf-8") as f:
            base = json.load(f)
    except FileNotFoundError:
        print("기준 없음: --update로 먼저 저장")
        return 2
    bad = 0
    for k in sorted(now):
        b = base.get(k)
        mark = ""
        if k in WORSE_IF_UP and b is not None and now[k] > b:
            mark = "  ← 나빠짐"
            bad += 1
        elif b is not None and now[k] != b:
            mark = "  (%+d)" % (now[k] - b)
        print("%-22s %6s → %6s%s" % (k, b, now[k], mark))
    if bad:
        print("실패: %d개 수치가 기준보다 나쁨" % bad)
        return 1
    print("통과")
    return 0


if __name__ == "__main__":
    sys.exit(main())
