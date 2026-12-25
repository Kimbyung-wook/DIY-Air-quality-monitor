# fw_version.make_version 시험: python tools/test_fw_version.py
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fw_version import make_version  # noqa: E402

SHA = "2b979c2f0a1e4d5b6c7d8e9f00112233445566778899aabbccddeeff00112233"


class MakeVersion(unittest.TestCase):
    def test_dev(self):
        self.assertEqual(make_version("0.4.1", SHA, False, []), "0.4.1-2b97")

    def test_dirty(self):
        self.assertEqual(make_version("0.4.1", SHA, True, []), "0.4.1-2b97+")

    def test_release_needs_exact_tag_and_clean(self):
        self.assertEqual(make_version("0.4.1", SHA, False, ["fw-v0.4.1"]), "0.4.1")
        self.assertEqual(make_version("0.4.1", SHA, True, ["fw-v0.4.1"]), "0.4.1-2b97+")  # 변경 있으면 배포 아님
        self.assertEqual(make_version("0.4.1", SHA, False, ["fw-v0.4.0"]), "0.4.1-2b97")  # 다른 버전 태그
        self.assertEqual(make_version("0.4.1", SHA, False, ["v0.4.1"]), "0.4.1-2b97")     # 이름 틀림

    def test_no_git(self):
        self.assertEqual(make_version("0.4.1", None, False, []), "0.4.1-????")


if __name__ == "__main__":
    unittest.main()
