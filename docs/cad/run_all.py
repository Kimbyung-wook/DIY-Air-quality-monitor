# -*- coding: utf-8 -*-
"""검사·뷰어를 한 프로세스에서 모두 (생성기 import 한 번: 생성기 실행 약 6분).

실행 (docs/cad 에서):  uv run python -u run_all.py --rev <커밋>
= compare_master.py → check_assembly.py (실제 모양, 렌더·STEP) → check_assembly.py --master (결과만) → export_viewer.py
"""
import argparse
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import case_model as cm   # noqa: E402


def _call(mod, argv):
    old = sys.argv
    sys.argv = [mod.__name__ + ".py"] + argv
    try:
        mod.main()
    finally:
        sys.argv = old


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rev", default="HEAD")
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    t0 = time.time()
    cm.load_gen(a.rev)
    print(f"== 생성기 {a.rev} 읽음 ({time.time() - t0:.0f} s)", flush=True)
    import compare_master, check_assembly, export_viewer
    rv = ["--rev", a.rev]
    for title, mod, argv in (("compare_master", compare_master, rv),
                             ("check_assembly (실제 모양)", check_assembly, rv),
                             ("check_assembly --master", check_assembly, rv + ["--master", "--no-render", "--no-export", "--tag=-master"]),
                             ("export_viewer", export_viewer, rv)):
        print(f"== {title} ({time.time() - t0:.0f} s)", flush=True)
        _call(mod, argv)
    print(f"== 끝 ({time.time() - t0:.0f} s)")


if __name__ == "__main__":
    main()
