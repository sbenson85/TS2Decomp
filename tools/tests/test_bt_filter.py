#!/usr/bin/env python3
"""Tests for tools/bt.py's -Filter globs: `*` / `?` parts expand against tests/ file stems and DIFF_TEST names,
other parts and @files pass through, and globs that match nothing are reported. A synthetic tests/ tree.

Run: tools/py -I tools/tests/test_bt_filter.py
"""
import os
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import bt  # noqa: E402


class Filter(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        root = Path(cls.tmp.name)
        (root / "tests/sub").mkdir(parents=True)
        (root / "tests/rz_istream.cpp").write_text("DIFF_TEST(rz_istream_read, 0x1)\n{\n}\nDIFF_TEST(RZ_Upper, 0x2)\n")
        (root / "tests/rz_ostream.cpp").write_text("DIFF_TEST(rz_ostream_write, 0x3)\n")
        (root / "tests/sub/CommandParser.cpp").write_text(
            "  DIFF_TEST( CommandParser_Fold , 0x4)\nDIFF_TEST(CommandParser_Next, 0x5)\nDIFF_TEST(rz_stray, 0x6)\n")
        cls.root = root
        cls.index = bt.test_index(root)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def expand(self, text):
        return bt.expand_filter(text, *self.index)

    def test_index(self):
        stems, names = self.index
        self.assertEqual(set(stems.values()), {"rz_istream", "rz_ostream", "CommandParser"})
        self.assertEqual(names["CommandParser_Fold"], "CommandParser")
        self.assertEqual(names["RZ_Upper"], "rz_istream")

    def test_stems_first_then_names_outside_them(self):
        # rz_* matches both rz_ stems; of the names only rz_stray is in another file.
        self.assertEqual(self.expand("rz_*"), ("rz_istream,rz_ostream,rz_stray", []))

    def test_names_case_sensitive_stems_not(self):
        self.assertEqual(self.expand("commandparser"), ("commandparser", []))  # no glob: passed through
        self.assertEqual(self.expand("commandpars*"), ("CommandParser", []))
        self.assertEqual(self.expand("CommandParser_N?xt"), ("CommandParser_Next", []))
        self.assertEqual(self.expand("rz_upp*"), ("", ["rz_upp*"]))

    def test_plain_parts_kept_in_order_without_repeats(self):
        self.assertEqual(self.expand("RZLock, rz_o*,rz_ostream"), ("RZLock,rz_ostream", []))

    def test_unmatched_reported(self):
        self.assertEqual(self.expand("zz_*,rz_istream"), ("rz_istream", ["zz_*"]))

    def test_at_file_untouched(self):
        self.assertEqual(self.expand("@names*.txt"), ("@names*.txt", []))

    def test_args_forms(self):
        out, missed = bt.expand_filter_args(["-Config", "Debug", "-Filter", "rz_o*"], self.root)
        self.assertEqual((out, missed), (["-Config", "Debug", "-Filter", "rz_ostream"], []))
        out, _ = bt.expand_filter_args(["-filter:CommandParser_F*"], self.root)
        self.assertEqual(out, ["-filter:CommandParser_Fold"])
        out, missed = bt.expand_filter_args(["-Filter", "rz_istream,RZLock"], self.root)
        self.assertEqual((out, missed), (["-Filter", "rz_istream,RZLock"], []))
        _, missed = bt.expand_filter_args(["-Filter", "nothing_*"], self.root)
        self.assertEqual(missed, ["nothing_*"])


if __name__ == "__main__":
    unittest.main()
