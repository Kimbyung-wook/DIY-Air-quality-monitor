# 펌웨어 버전 문자열 만들기 (사용자 2026-12-25, PM 전달). 버전 번호는 firmware/VERSION 한 곳에서만 정의.
#   개발 빌드  0.4.1-2b97   (버전 + '-' + firmware/ 폴더를 마지막으로 바꾼 커밋 앞 4자리, "dev" 없음.
#                            HEAD가 아님: 문서만 커밋하면 같은 펌웨어가 다른 번호로 보이므로)
#   커밋 안 된 펌웨어 변경이 있으면 끝에 '+'  0.4.1-2b97+   (firmware/ 폴더만 셈, docs·측정 기록은 안 셈)
#   배포 빌드  0.4.1        태그 fw-v0.4.1이 있고 그 뒤로 firmware/가 커밋으로도 작업 폴더로도 안 바뀌었을 때만
#                            (태그는 사용자 승인 뒤 PM이 만듦)
#   git이 없거나 실패하면 0.4.1-????  (빌드는 멈추지 않음)
# 시험: python tools/test_fw_version.py
import os
import subprocess

UNKNOWN_SHA = "????"


def make_version(base, sha, dirty, released):
    """base '0.4.1', sha firmware/를 마지막으로 바꾼 커밋 전체 해시(없으면 None), dirty 커밋 안 된 펌웨어 변경 여부,
    released 태그 fw-v<base>가 있고 그 뒤로 firmware/ 커밋이 없음."""
    if not sha:
        return f"{base}-{UNKNOWN_SHA}"
    if released and not dirty:
        return base
    return f"{base}-{sha[:4]}" + ("+" if dirty else "")  # --short=4는 겹치면 길어질 수 있어 전체 해시를 자름


def read_base(fw_dir):
    with open(os.path.join(fw_dir, "VERSION"), encoding="utf-8") as f:
        return f.read().strip()


def release_tag(base):
    return f"fw-v{base}"


def _git(fw_dir, *args):
    p = subprocess.run(["git", *args], cwd=fw_dir, capture_output=True, text=True, encoding="utf-8",
                       errors="replace", timeout=10)
    if p.returncode != 0:
        raise RuntimeError(p.stderr.strip())
    return p.stdout


def version_for(fw_dir, git=None):
    """git(*args) → 표준 출력 (실패면 예외). 시험에서 가짜로 바꿈."""
    git = git or (lambda *a: _git(fw_dir, *a))
    base = read_base(fw_dir)
    try:
        sha = git("log", "-1", "--format=%H", "--", ".").strip()
        dirty = git("status", "--porcelain", "--", ".").strip() != ""
    except Exception:  # git 없음·저장소 아님·시간 초과
        return make_version(base, None, False, False)
    tag = release_tag(base)
    try:  # 태그가 없으면 예외 → 배포 아님
        git("rev-parse", "--verify", "--quiet", f"refs/tags/{tag}")
        released = git("rev-list", "-1", f"{tag}..HEAD", "--", ".").strip() == ""
    except Exception:
        released = False
    return make_version(base, sha or None, dirty, released)


if __name__ == "__main__":
    print(version_for(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
