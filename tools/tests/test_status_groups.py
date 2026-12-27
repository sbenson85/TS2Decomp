#!/usr/bin/env python3
"""Tests for tools/status.py's several --group values (repeatable, comma-separated), the per-group verdict line,
and the one-line rebuild hint when the host build is missing or stale.

Run: tools/py -I tools/tests/test_status_groups.py
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import status as S  # noqa: E402


class Groups(unittest.TestCase):
    def test_parse_groups(self):
        self.assertEqual(S.parse_groups([]), [])
        self.assertEqual(S.parse_groups(None), [])
        self.assertEqual(S.parse_groups(["a"]), ["a"])
        self.assertEqual(S.parse_groups(["a", "b"]), ["a", "b"])
        self.assertEqual(S.parse_groups(["a,b", "c"]), ["a", "b", "c"])
        self.assertEqual(S.parse_groups([" a , ,b", "a", "c.jsonl"]), ["a", "b", "c"])

    def test_verdict_line(self):
        self.assertEqual(S.group_verdict("rz", [], []), "group rz: clean")
        self.assertEqual(S.group_verdict("rz", ["x", "y"], ["n"]), "group rz: 2 problem(s) (1 note(s) above)")

    def test_problems_split_per_group(self):
        entries = [("a.jsonl", {"src": "src/A.cpp", "test": "tests/a.cpp"}),
                   ("b.jsonl", {"src": "src/B.cpp", "test": "tests/b.cpp"})]
        problems = ["a.jsonl: 0x1 bad", "src/B.cpp: raw call", "no host build"]
        mine_a = S.group_problems(problems, entries, "a")[0]
        mine_b = S.group_problems(problems, entries, "b")[0]
        self.assertEqual(mine_a, ["a.jsonl: 0x1 bad"])
        self.assertEqual(mine_b, ["src/B.cpp: raw call"])


class RebuildHint(unittest.TestCase):
    def test_missing(self):
        hint = S.rebuild_hint("no host build (build/Release/ts2host.exe or its .map is missing)")
        self.assertTrue(hint.startswith("hint: the host build is missing"))
        self.assertIn("Invoke-Build ts2host", hint)
        self.assertIn("ts2hooktables", hint)
        self.assertNotIn("\n", hint)

    def test_stale_names_hook_tables(self):
        hint = S.rebuild_hint("build/Release/ts2host.exe is older than src/hook/tables/rz.cpp and 1 more",
                              ["src/hook/tables/rz.cpp", "src/rz/RZString.cpp"])
        self.assertIn("is stale", hint)
        self.assertIn("1 hook table file(s) changed", hint)

    def test_stale_without_tables(self):
        hint = S.rebuild_hint("build/Release/ts2host.exe is older than src/a.cpp", ["src/a.cpp"])
        self.assertNotIn("hook table", hint)


if __name__ == "__main__":
    unittest.main()
