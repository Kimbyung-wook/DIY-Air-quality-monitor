# 펌웨어 버전 문자열 만들기 (사용자 2026-12-25, PM 전달). 버전 번호는 firmware/VERSION 한 곳에서만 정의.
#   개발 빌드  0.4.1-2b97   (버전 + '-' + 커밋 앞 4자리, "dev" 없음)
#   커밋 안 된 펌웨어 변경이 있으면 끝에 '+'  0.4.1-2b97+   (firmware/ 폴더만 셈, docs·측정 기록은 안 셈)
#   배포 빌드  0.4.1        HEAD에 태그 fw-v0.4.1이 정확히 있고 변경이 없을 때만 (태그는 사용자 승인 뒤 PM이 만듦)
#   git이 없거나 실패하면 0.4.1-????  (빌드는 멈추지 않음)
# 시험: python tools/test_fw_version.py
import os
import subprocess

UNKNOWN_SHA = "????"


def make_version(base, sha, dirty, tags):
    """base '0.4.1', sha 전체 해시(없으면 None), dirty 펌웨어 폴더 변경 여부, tags HEAD에 붙은 태그 목록."""
    if not sha:
        return f"{base}-{UNKNOWN_SHA}"
    if not dirty and f"fw-v{base}" in tags:
        return base
    return f"{base}-{sha[:4]}" + ("+" if dirty else "")  # --short=4는 겹치면 길어질 수 있어 전체 해시를 자름


def read_base(fw_dir):
    with open(os.path.join(fw_dir, "VERSION"), encoding="utf-8") as f:
        return f.read().strip()


def _git(fw_dir, *args):
    p = subprocess.run(["git", *args], cwd=fw_dir, capture_output=True, text=True, encoding="utf-8",
                       errors="replace", timeout=10)
    if p.returncode != 0:
        raise RuntimeError(p.stderr.strip())
    return p.stdout


def version_for(fw_dir):
    base = read_base(fw_dir)
    try:
        sha = _git(fw_dir, "rev-parse", "HEAD").strip()
        dirty = _git(fw_dir, "status", "--porcelain", "--", ".").strip() != ""
        tags = _git(fw_dir, "tag", "--points-at", "HEAD").split()
    except Exception:  # git 없음·저장소 아님·시간 초과
        return make_version(base, None, False, [])
    return make_version(base, sha, dirty, tags)


if __name__ == "__main__":
    print(version_for(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
