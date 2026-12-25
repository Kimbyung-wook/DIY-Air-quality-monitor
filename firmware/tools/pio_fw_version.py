# PlatformIO 빌드 전 스크립트: 펌웨어 버전 문자열 → 빌드 폴더의 fw_version.h (tools/fw_version.py 규칙).
# platformio.ini extra_scripts = pre:tools/pio_fw_version.py. 버전 번호는 firmware/VERSION 한 곳.
# -D 빌드 플래그로 넣지 않음 (커밋마다 전체가 다시 빌드되므로): 이 헤더를 include하는 main.cpp만 다시 컴파일,
# 내용이 같으면 파일을 다시 쓰지 않음
import os
import sys

Import("env")  # noqa: F821  (PlatformIO SCons 전역)

_proj = env.subst("$PROJECT_DIR")  # noqa: F821
sys.path.insert(0, os.path.join(_proj, "tools"))
from fw_version import version_for  # noqa: E402

_ver = version_for(_proj)
_dir = os.path.join(env.subst("$BUILD_DIR"), "fwver")  # noqa: F821
os.makedirs(_dir, exist_ok=True)
_path = os.path.join(_dir, "fw_version.h")
_text = ("// 빌드 때 tools/pio_fw_version.py가 만듦 (고치지 말 것)\n#pragma once\n"
         f'#define AQ_FW_VERSION "{_ver}"\n')
_old = None
if os.path.exists(_path):
    with open(_path, encoding="utf-8") as f:
        _old = f.read()
if _old != _text:
    with open(_path, "w", encoding="utf-8", newline="\n") as f:
        f.write(_text)
env.Append(CPPPATH=[_dir])  # noqa: F821
print(f"[펌웨어 버전] {_ver}")
