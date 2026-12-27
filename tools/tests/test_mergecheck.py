#!/usr/bin/env python3
"""Tests for tools/mergecheck.py with the checks' output given: which run for which arguments, what fails each, the table
and the exit code.

Run: tools/py -I tools/tests/test_mergecheck.py
"""
import contextlib
import io
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import mergecheck as MC  # noqa: E402

CLEAN = {"testweaken.py": (0, "0 test-weakening candidates\n"),
         "annotations_check.py": (0, "union merge of HEAD into x: 0 errors, 0 warnings\n"),
         "shape.py": (0, "(0 finding(s) across 1 file(s))\n"),
         "origcalls.py": (0, "0 stale original_calls declaration(s)\n"),
         "traps.py": (0, "0 trap(s) would change across 0 group(s)\n"),
         "difftest.ps1": (0, "12 run, 0 failed\n"),
         "noimage_gates.py": (0, "noimage gates: 9 program(s), 0 failed\n")}


class MergeCheck(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        patch = mock.patch.object(MC, "ROOT", self.root)
        patch.start()
        self.addCleanup(patch.stop)
        self.git("init", "-b", "main")
        self.commit("base", {"src/a.cpp": "int a;\nint b;\n", "docs/x.md": "x\n"})
        self.git("checkout", "-b", "lane")
        self.commit("lane", {"src/a.cpp": "int a;\nint c;\nint b;\n", "src/new.h": "int n;\n", "src/hook/gen.txt": "x\n"})
        self.git("checkout", "main")
        self.git("merge", "--no-ff", "-m", "merge", "lane")
        self.answers = dict(CLEAN)
        self.ran = []

    def git(self, *args):
        return subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.invalid", "-c", "core.autocrlf=false",
                               *args], cwd=self.root, check=True, capture_output=True, text=True).stdout.strip()

    def commit(self, message, files):
        for name, text in files.items():
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8", newline="\n")
        self.git("add", "-A")
        self.git("commit", "-m", message)

    def runner(self, cmd):
        name = next(Path(str(c)).name for c in cmd if str(c).endswith((".py", ".ps1")))
        self.ran.append((name, [str(c) for c in cmd][3:]))
        answer = self.answers[name]
        if isinstance(answer, Exception):
            raise answer
        return answer

    def check(self, *args):
        out, self.ran = io.StringIO(), []
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            rc = MC.main(list(args), runner=self.runner)
        return rc, out.getvalue()

    def names(self):
        return [name for name, _ in self.ran]

    def test_a_clean_merge_against_its_first_parent(self):
        rc, out = self.check()
        self.assertEqual(rc, 0, out)
        self.assertEqual(self.names(), ["testweaken.py", "annotations_check.py", "shape.py", "origcalls.py", "traps.py"])
        base = self.git("rev-parse", "HEAD^1")
        args = dict(self.ran)
        self.assertEqual(args["testweaken.py"], ["HEAD", "--base", base])
        self.assertEqual(args["annotations_check.py"], ["--merge", "HEAD", "--base", base])
        self.assertEqual(args["shape.py"], ["--lines", "src/a.cpp", "src/new.h"])
        self.assertEqual(args["origcalls.py"], ["--stale"])
        self.assertEqual(args["traps.py"], ["--sync", "--check"])
        self.assertIn("5 check(s), 0 failed", out)

    def test_the_optional_checks(self):
        rc, _ = self.check("--filter", "cFoo,cBar", "--noimage")
        self.assertEqual(rc, 0)
        self.assertEqual(self.names()[-2:], ["difftest.ps1", "noimage_gates.py"])
        self.assertIn("cFoo,cBar", dict(self.ran)["difftest.ps1"])
        self.check("--diff-only")
        self.assertEqual(self.names(), ["testweaken.py", "annotations_check.py", "shape.py"])

    def test_each_failure_counts_and_the_others_still_run(self):
        for name, answer in (("annotations_check.py", (1, "ERROR: db/x: duplicate\n1 errors")),
                             ("origcalls.py", (1, "a.jsonl: 0x1 declares\n1 stale original_calls declaration(s)\n")),
                             ("traps.py", (1, "traps: no build of our host\n")), ("shape.py", (1, "Traceback\n")),
                             ("testweaken.py", (0, "warning: x\n1 test-weakening candidates\n")),
                             ("testweaken.py", (1, "Traceback\n")), ("traps.py", FileNotFoundError("gone")),
                             ("difftest.ps1", (3, "NO TESTS MATCHED\n")), ("noimage_gates.py", (1, "1 failed\n"))):
            self.answers = {**CLEAN, name: answer}
            rc, out = self.check("--filter", "x", "--noimage")
            self.assertEqual(rc, 1, name)
            self.assertEqual(len(self.ran), 7, name)
            self.assertIn("7 check(s), 1 failed", out)

    def test_origcalls_is_not_judged_by_a_silent_exit(self):
        self.answers["origcalls.py"] = (0, "")
        self.assertEqual(self.check()[0], 1)
        self.answers["origcalls.py"] = (0, "0 stale original_calls declaration(s)\nwarning: origcalls: no image\n")
        self.assertEqual(self.check()[0], 0)

    def test_exactly_the_accepted_candidates(self):
        self.answers["testweaken.py"] = (0, "warning: a\nwarning: b\n2 test-weakening candidates\n")
        self.assertEqual(self.check("--weaken-ok", "2")[0], 0)
        self.assertEqual(self.check("--weaken-ok", "3")[0], 1)

    def test_shape_lists_hits_on_added_lines_only(self):
        self.answers["shape.py"] = (0, "src/a.cpp:1: slot: old\nsrc/a.cpp:2: ptrword: new\nsrc/new.h:1: slot: new too\n"
                                       "(3 finding(s) across 2 file(s))\n")
        rc, out = self.check()
        self.assertEqual(rc, 0)
        self.assertIn("2 hit(s) on added lines: ptrword 1, slot 1", out)
        self.assertIn("src/a.cpp:2: ptrword: new", out)
        self.assertNotIn("slot: old", out)

    def test_a_merge_without_source(self):
        self.commit("docs", {"docs/x.md": "y\n"})
        rc, out = self.check()
        self.assertEqual(rc, 0)
        self.assertNotIn("shape.py", self.names())
        self.assertIn("no changed src/ file", out)

    def test_the_base(self):
        self.commit("later", {"docs/x.md": "z\n"})
        self.assertIn("4 changed file(s)", self.check("--base", "HEAD~2")[1])
        self.git("branch", "other", "HEAD~1")
        self.git("checkout", "other")
        self.commit("elsewhere", {"docs/y.md": "z\n"})
        self.git("checkout", "main")
        for base in ("nope", "other"):
            rc, _ = self.check("--base", base)
            self.assertEqual((rc, self.ran), (2, []))

    def test_uncommitted_changes_are_pointed_out(self):
        self.assertNotIn("uncommitted", self.check()[1])
        (self.root / "docs/x.md").write_text("changed\n", encoding="utf-8")
        self.assertIn("uncommitted", self.check()[1])

    def test_added_lines(self):
        diff = ("diff --git a/src/a.cpp b/src/a.cpp\n--- a/src/a.cpp\n+++ b/src/a.cpp\n@@ -3 +3,2 @@ f()\n-x\n+y\n+z\n"
                "@@ -9,2 +10,0 @@\n-p\n-q\n--- a/src/gone.cpp\n+++ /dev/null\n@@ -1 +0,0 @@\n-x\n")
        self.assertEqual({k: v for k, v in MC.added_lines(diff).items() if v}, {"src/a.cpp": {3, 4}})

    def test_a_long_output_is_cut(self):
        text = "".join(f"line {n}\n" for n in range(50))
        lines = MC.report([MC.Result("traps", MC.FAIL, 1.0, "x", text)])
        self.assertIn("-- traps (last 15 of 50 lines)", lines)
        self.assertIn("   line 49", lines)
        self.assertNotIn("   line 34", lines)


if __name__ == "__main__":
    unittest.main()
