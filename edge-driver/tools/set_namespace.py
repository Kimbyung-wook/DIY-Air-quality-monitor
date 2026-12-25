#!/usr/bin/env python3
"""커스텀 capability 네임스페이스를 드라이버 파일에 넣는다.

SmartThings 계정에서 커스텀 capability를 만들면 ID가 '<네임스페이스>.vocIndex' 꼴이 된다.
그 네임스페이스로 아래 파일의 현재 값(처음은 REPLACE_NAMESPACE)을 바꾼다.

    python edge-driver/tools/set_namespace.py <네임스페이스>
    python edge-driver/tools/set_namespace.py --show
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
CUSTOM_LUA = ROOT / "src" / "aq" / "custom.lua"
FILES = [
    CUSTOM_LUA,
    *sorted((ROOT / "profiles").glob("aq-monitor*.yml")),  # 숨김용 프로필 포함 (tools/gen_profiles.py)
    ROOT / "capabilities" / "vocIndex.presentation.json",
    ROOT / "capabilities" / "noxIndex.presentation.json",
    ROOT / "capabilities" / "sensorStatus.presentation.json",
]


def current() -> str:
    m = re.search(r'M\.NAMESPACE = "([^"]+)"', CUSTOM_LUA.read_text(encoding="utf-8"))
    if not m:
        sys.exit("custom.lua에서 NAMESPACE를 찾지 못함")
    return m.group(1)


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    old = current()
    if sys.argv[1] == "--show":
        print(old)
        return
    new = sys.argv[1].strip()
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9]*", new):
        sys.exit(f"네임스페이스 형식이 이상함: {new!r} (예: amberpiano12345)")
    for f in FILES:
        text = f.read_text(encoding="utf-8")
        f.write_text(text.replace(old + ".", new + ".").replace(f'"{old}"', f'"{new}"'),
                     encoding="utf-8", newline="\n")
        print(f"{f.relative_to(ROOT)}: {old} → {new}")


if __name__ == "__main__":
    main()
