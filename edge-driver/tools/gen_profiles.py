#!/usr/bin/env python3
"""숨김용 프로필 만들기: profiles/aq-monitor.yml(전부 보임)에서 묶음별 capability를 뺀 조합 15개.

1시간 넘게 보고되지 않은 값 묶음을 앱에서 숨길 때 드라이버가 이 프로필로 바꾼다 (src/aq/presence.lua).
묶음 정의는 presence.lua의 GROUPS와 같아야 함 (tests/run_tests.py가 확인).

    python edge-driver/tools/gen_profiles.py          # 만들기 (aq-monitor.yml을 고친 뒤 다시 실행)
    python edge-driver/tools/gen_profiles.py --check  # 지금 파일이 최신인지 (다르면 종료 코드 1)
"""
import itertools
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
PROFILES = ROOT / "profiles"
BASE = PROFILES / "aq-monitor.yml"
CUSTOM_LUA = ROOT / "src" / "aq" / "custom.lua"

# presence.lua GROUPS와 같은 순서·내용 (custom.* 은 네임스페이스로 바꿈)
GROUPS = [
    ("co2", ["carbonDioxideMeasurement"]),
    ("co", ["carbonMonoxideMeasurement"]),
    ("th", ["temperatureMeasurement", "relativeHumidityMeasurement"]),
    ("sen", ["veryFineDustSensor", "fineDustSensor", "dustSensor", "formaldehydeMeasurement",
             "custom.vocIndex", "custom.noxIndex"]),
]
HEADER = "# 만든 파일: tools/gen_profiles.py가 aq-monitor.yml에서 만듦. 직접 고치지 말 것\n"


def namespace() -> str:
    m = re.search(r'M\.NAMESPACE = "([^"]+)"', CUSTOM_LUA.read_text(encoding="utf-8"))
    if not m:
        sys.exit("custom.lua에서 NAMESPACE를 찾지 못함")
    return m.group(1)


def build() -> dict[str, str]:
    ns = namespace()
    base = BASE.read_text(encoding="utf-8")
    if not base.startswith("name: aq-monitor\n"):
        sys.exit("aq-monitor.yml 첫 줄이 'name: aq-monitor'가 아님")
    out = {}
    for n in range(1, len(GROUPS) + 1):
        for combo in itertools.combinations(GROUPS, n):
            name = "aq-monitor-no-" + "-".join(g for g, _ in combo)
            text = base.replace("name: aq-monitor\n", f"name: {name}\n", 1)
            for _, caps in combo:
                for cap in caps:
                    cid = ns + cap[len("custom"):] if cap.startswith("custom.") else cap
                    pat = re.compile(r"^      - id: " + re.escape(cid) + r"\n        version: 1\n", re.M)
                    text, k = pat.subn("", text)
                    if k != 1:
                        sys.exit(f"aq-monitor.yml에서 {cid}를 찾지 못함")
            out[name + ".yml"] = HEADER + text
    return out


def main() -> None:
    files = build()
    old = {p.name for p in PROFILES.glob("aq-monitor-no-*.yml")}
    if "--check" in sys.argv:
        bad = [n for n, t in files.items() if not (PROFILES / n).exists()
               or (PROFILES / n).read_text(encoding="utf-8") != t]
        bad += sorted(old - set(files))
        if bad:
            print("최신 아님:", ", ".join(bad))
            sys.exit(1)
        print(f"프로필 {len(files)}개 최신")
        return
    for n in sorted(old - set(files)):
        (PROFILES / n).unlink()
    for n, t in files.items():
        (PROFILES / n).write_text(t, encoding="utf-8", newline="\n")
    print(f"프로필 {len(files)}개 만듦")


if __name__ == "__main__":
    main()
