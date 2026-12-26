#!/usr/bin/env python3
"""실시간 웹 화면: web/view.html → gzip → lib/web_view/view_page.{h,cpp}. 표준 라이브러리만 사용.

실행 (firmware에서): python tools/web_gen.py          다시 만들기
                     python tools/web_gen.py --check  원본과 맞는지만 (다르면 "최신 아님", 종료 코드 1)
- 인라인 <style>·<script>의 SHA-256을 CSP에 넣음 → 그 밖의 스크립트·스타일은 브라우저가 막음
- 빌드 때 tools/pio_web_gen.py가 먼저 확인하고, native 시험 test_web이 원본과 압축 끝의 CRC32를 비교
"""
import base64
import gzip
import hashlib
import pathlib
import re
import sys

FW = pathlib.Path(__file__).resolve().parent.parent
SRC = FW / "web" / "view.html"
OUT = FW / "lib" / "web_view"
MAX_GZ = 15 * 1024


def source() -> bytes:
    return SRC.read_bytes().replace(b"\r\n", b"\n")


def csp(html: bytes) -> str:
    def h(tag: str) -> str:
        parts = re.findall(rf"<{tag}>(.*?)</{tag}>".encode(), html, re.S)
        if len(parts) != 1:
            sys.exit(f"<{tag}>는 하나여야 함 ({len(parts)}개)")
        return "'sha256-" + base64.b64encode(hashlib.sha256(parts[0]).digest()).decode() + "'"

    return (f"default-src 'none'; script-src {h('script')}; style-src {h('style')}; connect-src 'self'; img-src data:; "
            "base-uri 'none'; form-action 'none'; frame-ancestors 'none'")


HEADER = """// 자동 생성: tools/web_gen.py (원본 web/view.html). 직접 고치지 말 것
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace web {

extern const uint8_t kViewGz[];  // gzip (플래시에 있는 그대로 보냄)
extern const size_t kViewGzLen;
extern const char kViewCsp[];    // Content-Security-Policy (인라인 스크립트·스타일의 해시)

}  // namespace web
"""


def main() -> None:
    html = source()
    policy = csp(html)
    cpp_path, h_path = OUT / "view_page.cpp", OUT / "view_page.h"
    if "--check" in sys.argv[1:]:
        # zlib 버전마다 압축 바이트가 다를 수 있어 풀어서 비교
        try:
            text = cpp_path.read_text(encoding="utf-8")
            gz = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-f]{2})", text))
            ok = (gzip.decompress(gz) == html and f'"{policy}"' in text
                  and h_path.read_text(encoding="utf-8") == HEADER)
        except (OSError, EOFError, ValueError):
            ok = False
        if not ok:
            sys.exit("웹 화면 최신 아님: python tools/web_gen.py 로 다시 만들 것")
        print(f"웹 화면 최신: {len(html)} B → gzip {len(gz)} B")
        return
    gz = gzip.compress(html, 9, mtime=0)
    if len(gz) > MAX_GZ:
        sys.exit(f"gzip {len(gz)} B > {MAX_GZ} B")
    rows = [", ".join(f"0x{b:02x}" for b in gz[i:i + 20]) for i in range(0, len(gz), 20)]
    OUT.mkdir(exist_ok=True)
    h_path.write_text(HEADER, encoding="utf-8", newline="\n")
    cpp_path.write_text(
        "// 자동 생성: tools/web_gen.py (원본 web/view.html). 직접 고치지 말 것\n"
        '#include "view_page.h"\n\nnamespace web {\n\n'
        f'const char kViewCsp[] =\n    "{policy}";\n\n'
        "const uint8_t kViewGz[] = {\n    " + ",\n    ".join(rows) + "};\nconst size_t kViewGzLen = sizeof kViewGz;\n\n"
        "}  // namespace web\n", encoding="utf-8", newline="\n")
    print(f"만듦: {len(html)} B → gzip {len(gz)} B")


if __name__ == "__main__":
    main()
