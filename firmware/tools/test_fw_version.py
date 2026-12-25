# fw_version 시험: python tools/test_fw_version.py
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fw_version  # noqa: E402
from fw_version import make_version, version_for  # noqa: E402

SHA = "2b979c2f0a1e4d5b6c7d8e9f00112233445566778899aabbccddeeff00112233"
FW_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


class MakeVersion(unittest.TestCase):
    def test_dev(self):
        self.assertEqual(make_version("0.4.1", SHA, False, False), "0.4.1-2b97")

    def test_dirty(self):
        self.assertEqual(make_version("0.4.1", SHA, True, False), "0.4.1-2b97+")

    def test_release(self):
        self.assertEqual(make_version("0.4.1", SHA, False, True), "0.4.1")
        self.assertEqual(make_version("0.4.1", SHA, True, True), "0.4.1-2b97+")  # 커밋 안 된 변경 있으면 배포 아님

    def test_no_git(self):
        self.assertEqual(make_version("0.4.1", None, False, False), "0.4.1-????")


def fake_git(fw_sha, dirty=False, tag=None, fw_after_tag=False):
    """firmware/를 마지막으로 바꾼 커밋 = fw_sha. HEAD는 그 뒤 문서 커밋일 수 있음 (여기선 쓰지 않음)."""
    def git(*args):
        if args[0] == "log":
            return fw_sha + "\n"
        if args[0] == "status":
            return " M src/main.cpp\n" if dirty else ""
        if args[0] == "rev-parse":
            if tag is None or not args[-1].endswith(tag):
                raise RuntimeError("no tag")
            return "deadbeef\n"
        if args[0] == "rev-list":
            return ("c0ffee\n" if fw_after_tag else "")
        raise AssertionError(args)
    return git


class VersionFor(unittest.TestCase):
    def setUp(self):
        self._read = fw_version.read_base
        fw_version.read_base = lambda d: "0.4.1"

    def tearDown(self):
        fw_version.read_base = self._read

    def test_docs_only_commit_keeps_number(self):
        # HEAD가 문서 커밋(81a6…)이어도 firmware/ 마지막 커밋(5459…)으로
        self.assertEqual(version_for(FW_DIR, fake_git("54595ca" + "0" * 33)), "0.4.1-5459")

    def test_release_tag_then_docs_commit(self):
        # 태그 뒤 문서만 커밋 → firmware/ 변경 없음 → 배포
        self.assertEqual(version_for(FW_DIR, fake_git(SHA, tag="fw-v0.4.1")), "0.4.1")

    def test_release_tag_then_fw_commit(self):
        self.assertEqual(version_for(FW_DIR, fake_git(SHA, tag="fw-v0.4.1", fw_after_tag=True)), "0.4.1-2b97")

    def test_release_tag_dirty(self):
        self.assertEqual(version_for(FW_DIR, fake_git(SHA, dirty=True, tag="fw-v0.4.1")), "0.4.1-2b97+")

    def test_other_version_tag(self):
        self.assertEqual(version_for(FW_DIR, fake_git(SHA, tag="fw-v0.4.0")), "0.4.1-2b97")

    def test_git_fails(self):
        def broken(*a):
            raise OSError("git 없음")
        self.assertEqual(version_for(FW_DIR, broken), "0.4.1-????")


if __name__ == "__main__":
    unittest.main()
