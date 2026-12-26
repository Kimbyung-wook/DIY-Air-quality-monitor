# PlatformIO 빌드 전 스크립트: 웹 화면 원본(web/view.html)이 바뀌었으면 lib/web_view/를 다시 만듦 (tools/web_gen.py)
import os
import subprocess

Import("env")  # noqa: F821  (PlatformIO SCons 전역)


def _run(args):
    tool = os.path.join(env.subst("$PROJECT_DIR"), "tools", "web_gen.py")  # noqa: F821
    p = subprocess.run([env.subst("$PYTHONEXE"), "-X", "utf8", tool] + args,  # noqa: F821
                       capture_output=True, text=True, encoding="utf-8", errors="replace")
    print("[웹 화면] " + (p.stdout + p.stderr).strip())
    return p.returncode


if _run(["--check"]) != 0:
    if _run([]) != 0:
        env.Exit(1)  # noqa: F821
    print("[웹 화면] 다시 만든 lib/web_view/ 를 커밋할 것")
