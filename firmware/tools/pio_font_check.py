# PlatformIO 빌드 전 스크립트: 펌웨어가 쓰는 한글·기호가 서브셋 글꼴에 모두 있는지 확인 (DEC-UI-34).
#
# platformio.ini 의 extra_scripts = pre:tools/pio_font_check.py 로 펌웨어 env 빌드마다 먼저 돈다.
#   1) tools/font_subset.py --check 실행
#   2) 소스에 새 글자가 생겨 글꼴 파일이 최신이 아니면 → 자동으로 재생성하고 새 글자를 알린 뒤 빌드 계속
#      (재생성된 src/display/fonts/aq_font_kr.*, lib/ui/font_charset.h 는 커밋할 것)
#   3) efontKR 원본에도 없는 글자면 → 빌드 중단 (그 글자를 다른 글자로 바꿔야 함)
#   4) efontKR 원본(LovyanGFX)이 아직 내려받아지지 않았으면 → 경고만 (한 번 빌드한 뒤부터 확인됨)
# 끄기: 환경변수 AQ_SKIP_FONT_CHECK=1
import os
import subprocess

Import("env")  # noqa: F821  (PlatformIO SCons 전역)


def _run(args):
    py = env.subst("$PYTHONEXE")  # noqa: F821
    tool = os.path.join(env.subst("$PROJECT_DIR"), "tools", "font_subset.py")  # noqa: F821
    p = subprocess.run([py, tool] + args, cwd=env.subst("$PROJECT_DIR"),  # noqa: F821
                       capture_output=True, text=True, encoding="utf-8", errors="replace")
    return p.returncode, p.stdout, p.stderr


def _check():
    if os.environ.get("AQ_SKIP_FONT_CHECK") == "1":
        print("[글꼴 확인] AQ_SKIP_FONT_CHECK=1 → 건너뜀")
        return
    code, out, err = _run(["--check"])
    if code == 0:
        print("[글꼴 확인] 통과: " + out.strip())
        return
    if "lgfx_efont_kr.c 없음" in err:
        print("[글꼴 확인] 경고: efontKR 원본이 아직 없음 (LovyanGFX 내려받은 뒤 다음 빌드부터 확인). " + err.strip())
        return
    if "efontKR에 없는 글자" in err:
        print("[글꼴 확인] 실패: 원본 글꼴에도 없는 글자가 소스에 있음\n" + err)
        env.Exit(1)  # noqa: F821
    if "최신 아님" in err:
        print("[글꼴 확인] 소스에 글꼴에 없는 글자가 생김 → 서브셋 글꼴 재생성")
        code2, out2, err2 = _run([])
        print(out2 + err2)
        if code2 != 0:
            print("[글꼴 확인] 재생성 실패")
            env.Exit(1)  # noqa: F821
        print("[글꼴 확인] 재생성 완료 — 바뀐 글꼴 파일(aq_font_kr.*, font_charset.h)을 커밋할 것")
        return
    print("[글꼴 확인] 알 수 없는 오류\n" + out + err)
    env.Exit(1)  # noqa: F821


_check()
