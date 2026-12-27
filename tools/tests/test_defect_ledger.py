#!/usr/bin/env python3
"""Tests for tools/defect_ledger.py.

Run: tools/py -I tools/tests/test_defect_ledger.py
"""
import contextlib
import io
import json
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import defect_ledger as D  # noqa: E402

ROW = {"lane": "261224z", "rva": "0x60a010", "kind": "src_bug", "channel": "mutant", "was_verified": False,
       "root_cause": "wrong bound", "commit": "abc1234", "note": "the last row was skipped"}


class Ledger(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.path = Path(temp.name) / "local/defect-ledger.jsonl"

    def run_tool(self, *args):
        """(exit code, output) of the command line on the temporary ledger."""
        with contextlib.redirect_stdout(io.StringIO()) as out, contextlib.redirect_stderr(out):
            try:
                code = D.main(["--ledger", str(self.path), *args])
            except SystemExit as exc:
                code = exc.code
        return code, out.getvalue()

    def add(self, **more):
        row = {"lane": "261224z", "rva": "0x60A010", "kind": "src_bug", "channel": "mutant", "was-verified": "no",
               "root-cause": "wrong bound", "note": "the last row was skipped", **{k.replace("_", "-"): v for k, v in more.items()}}
        return self.run_tool("add", *[part for key, value in row.items() for part in (f"--{key}", str(value))])

    def rows(self):
        return [json.loads(line) for line in self.path.read_text(encoding="utf-8").splitlines()]

    def test_add_appends_a_checked_line(self):
        self.assertEqual(self.add(commit="ABC1234", mutants="0123456789abcdef")[0], 0)
        self.assertEqual(self.add(note="another", channel="fuzz")[0], 0)
        first, second = self.rows()
        self.assertEqual({k: first[k] for k in ROW}, ROW)  # the address and commit in lower case
        self.assertEqual(first["mutants"], ["0123456789abcdef"])
        self.assertEqual((second["channel"], second["commit"], "mutants" in second), ("fuzz", "", False))
        self.assertEqual(self.run_tool("--check"), (0, "2 line(s), 0 wrong\n"))

    def test_a_wrong_or_repeated_finding_is_refused(self):
        self.assertEqual(self.add()[0], 0)
        for more, why in (({}, "line 1 already says this"), ({"rva": "60a010"}, "rva"), ({"lane": "a lane"}, "lane"),
                          ({"note": " "}, "note is empty"), ({"commit": "HEAD"}, "commit"), ({"mutants": "12"}, "mutants"),
                          ({"corrects": 2}, "corrects"), ({"kind": "bug"}, "invalid choice"), ({"channel": "luck"}, "invalid choice")):
            code, out = self.add(**more)
            self.assertNotEqual(code, 0, more)
            self.assertIn(why, out)
        self.assertEqual(len(self.rows()), 1)

    def test_check_names_each_wrong_line(self):
        self.path.parent.mkdir()
        lines = [ROW, {**ROW, "kind": "bug"}, {k: v for k, v in ROW.items() if k != "note"}, {**ROW, "extra": 1},
                 {**ROW, "was_verified": "no"}, {**ROW, "corrects": 9}, [], {**ROW, "lane": 5}]
        self.path.write_text("\n".join(map(json.dumps, lines)) + "\n{half\n", encoding="utf-8")
        code, out = self.run_tool("--check")
        self.assertEqual(code, 1)
        self.assertEqual([line.split(":")[-2 if "JSON" not in line else 0] and int(line[len(str(self.path)) + 1:].split(":")[0])
                          for line in out.splitlines()[:-1]], [2, 3, 4, 5, 6, 7, 8, 9])
        self.assertIn("9 line(s), 8 wrong", out)
        self.assertIn("1 finding(s)", self.run_tool("summary")[1])  # the good one still counts

    def test_a_correction_takes_the_line_s_place(self):
        self.add()
        self.assertEqual(self.add(kind="vacuous_test", corrects=1)[0], 0)
        self.assertEqual(len(self.rows()), 2)
        self.assertIn("1 finding(s) of 1 lane(s): 0 src_bug, 1 vacuous_test, 0 original_bug", self.run_tool("summary")[1])

    def test_summary_counts_by_kind_and_channel(self):
        self.assertEqual(self.run_tool("summary"), (0, "no findings recorded\n"))
        self.add()
        self.add(kind="vacuous_test", channel="review", root_cause="Fake ignores calls")
        self.add(lane="261223zzf", channel="game", was_verified="yes", note="crashed on load")
        text = self.run_tool("summary")[1]
        self.assertIn("3 finding(s) of 2 lane(s): 2 src_bug, 1 vacuous_test", text)
        self.assertRegex(text, r"(?m)^review +0 +1 +0 +0$")
        self.assertRegex(text, r"(?m)^game +1 +0 +0 +1$")
        self.assertIn("wrong bound (2), fake ignores calls (1)", text)
        self.assertIn("verified code that was wrong: 261223zzf 0x60a010 by game: crashed on load", text)
        self.assertIn("1 finding(s)", self.run_tool("summary", "--lane", "261223zzf")[1])
        self.assertIn("no findings", self.run_tool("summary", "--since", "2999-01-01")[1])

    def test_one_command_at_a_time_and_the_main_checkout_s_file(self):
        self.assertEqual(self.run_tool()[0], 2)
        self.assertEqual(self.run_tool("--check", "summary")[0], 2)
        with mock.patch.object(D.tsdb, "main_root", lambda: Path("M")):
            self.assertEqual(D.default_path(), Path("M/local/defect-ledger.jsonl"))


if __name__ == "__main__":
    unittest.main()
