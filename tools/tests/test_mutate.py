#!/usr/bin/env python3
"""Tests for tools/mutate.py (clean run first, per-mutant timeout from it, sources restored).

Run: .venv/Scripts/python -I tools/tests/test_mutate.py
Builds and test runs are replaced by fakes: nothing is compiled or run.
"""
import contextlib
import io
import hashlib
import json
import os
import re
import sys
import tempfile
import time
import unittest
import subprocess
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import evidence  # noqa: E402
import mutate as M  # noqa: E402

M.SELECTIVE_DEFAULT = False  # these run on the real checkout's tests/; test_selective_difftest.py has the choice of runner


class Timeout(unittest.TestCase):
    def test_factor_floor_and_upper_bound(self):
        self.assertEqual(M.mutant_timeout(10, 180), 50)    # 5x the clean run
        self.assertEqual(M.mutant_timeout(1, 180), 20)     # floored
        self.assertEqual(M.mutant_timeout(100, 180), 180)  # --timeout is the upper bound
        self.assertEqual(M.mutant_timeout(1, 5), 5)        # also over the floor


def write_tree(root, files):
    for rel, text in files.items():
        p = root / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text, encoding="utf-8")


class HeaderFanout(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)
        self.d = Path(self.dir.name)
        patch = mock.patch.object(M.tsdb, "main_root", lambda: self.d)
        patch.start()
        self.addCleanup(patch.stop)

    def test_static_walk_is_transitive_and_counts_only_tus(self):
        write_tree(self.d, {
            "src/gz/Deep.h": "",
            "src/gz/Mid.h": '#include "Deep.h"\n',            # beside the includer
            "src/gz/Top.h": '#include "gz/Mid.h"\n#include "gz/Loop.h"\n',  # against src/
            "src/gz/Loop.h": '#include "gz/Top.h"\n',          # a cycle
            "src/gz/a.cpp": '#include "gz/Top.h"\n',
            "src/gz/b.cpp": '#include "gz/Deep.h"\n',
            "src/gz/c.cpp": '#include "gz/Other.h"\n',
            "tests/helper.h": '#include "gz/Mid.h"\n',
            "tests/t.cpp": '#include "helper.h"\n',
        })
        self.assertEqual(M.static_tu_counts(self.d, ["src/gz/Deep.h", "src/gz/Loop.h"]),
                         {"src/gz/Deep.h": 3, "src/gz/Loop.h": 1})

    def fake_ninja(self, text):
        write_tree(self.d, {"build/.ninja_deps": "", "build/CMakeCache.txt": "CMAKE_MAKE_PROGRAM:FILEPATH=ninja\n"})
        return mock.patch.object(M.subprocess, "run", lambda *a, **k: mock.Mock(returncode=0, stdout=text))

    def test_ninja_deps_count_objects_and_fall_back_per_header(self):
        write_tree(self.d, {"src/A.h": "", "src/New.h": "", "src/n.cpp": '#include "New.h"\n'})
        a = self.d / "src/A.h"
        log = (f"o/x.cpp.obj: #deps 2, deps mtime 1 (VALID)\n    {a}\n    {a.parent / 'B.h'}\n\n"
               f"o/y.cpp.obj: #deps 1, deps mtime 1 (VALID)\n    ../src/A.h\n\n"
               f"o/z.cpp.obj: #deps 1, deps mtime 1 (VALID)\n    {a.parent / 'B.h'}\n")
        with self.fake_ninja(log):
            got = M.header_fanout(self.d, ["src/A.h", "src/New.h"], [self.d])
        self.assertEqual(got["src/A.h"][0], 2)
        self.assertTrue(got["src/A.h"][1].startswith("ninja deps"))
        self.assertEqual(got["src/New.h"], (1, "static include walk"))

    def test_no_build_means_no_dep_map(self):
        self.assertIsNone(M.ninja_dep_map(self.d / "build"))

    def test_report_thresholds_and_mutant_counts(self):
        counts = {"src/a.h": (24, "x"), "src/b.h": (25, "x"), "src/c.h": (100, "x"), "src/d.h": (912, "x")}
        mutants = [({"file": f}, "") for f in [*counts, "src/d.h", "src/e.cpp"]]
        with mock.patch.object(M, "header_fanout", lambda root, headers, roots=None: counts):
            lines = M.fanout_report(self.d, mutants)
        self.assertEqual(len(lines), 4)
        self.assertTrue(lines[0].startswith("WARNING: WIDE-HEADER FANOUT (> 100 TUs): src/d.h: 2 mutant(s), 912 dependent"))
        self.assertIn("about 79 min", lines[0])  # 2 mutants, each built and restored
        self.assertTrue(lines[1].startswith("warning:") and "src/c.h" in lines[1])
        self.assertTrue(lines[2].startswith("warning:") and "src/b.h" in lines[2])
        self.assertTrue(lines[3].startswith("header fanout: src/a.h"))
        self.assertEqual(M.fanout_report(self.d, [({"file": "src/e.cpp"}, "")]), [])


class Main(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        d = Path(self.dir.name)
        root_patch = mock.patch.object(M, "ROOT", d)
        root_patch.start()
        self.addCleanup(root_patch.stop)
        self.src = d / "a.cpp"
        self.src.write_bytes(b"int f() { return 1; }\r\n")
        self.mutants = d / "m.json"
        self.mutants.write_text(json.dumps([{"file": str(self.src), "old": "return 1", "new": "return 2"},
                                            {"file": str(self.src), "old": "int f", "new": "int g", "name": "hangs"}]))
        self.backup = d / "backup.json"
        self.original = "int f() { return 1; }\r\n"  # what the backup holds while a mutant is applied
        self.calls = []

    def tearDown(self):
        self.dir.cleanup()

    def run_main(self, results, *extra, reach=True, mutants=None, on_build=None, stems=("simantics_prims_aa70",), selected=()):
        """main() with run_tests answering from `results` in turn (clean run first); returns (exit code, output).
        `reach`: what tools/testselect.py's check says about the filter. `mutants`: the json file(s) instead of
        self.mutants. `on_build(n)`: called at the n-th build (1 = the clean build). `stems`: the tests/ file stems
        that register tests. The watched files are those under the temp folder."""
        answers = iter(results)
        self.builds, self.jobs = 0, []

        def fake_build():
            self.builds += 1
            if on_build:
                on_build(self.builds)
            return []

        def fake_check(filt, targets, root, tests=None, entries=None):
            self.targets = targets
            return reach, ["(selection lines)"], {"selected": selected}

        def fake_run(filt, timeout, jobs=1, limited=True):
            self.calls.append((filt, timeout, self.src.read_bytes()))
            self.jobs.append(jobs)
            if self.backup.exists():  # while a mutant is applied, the backup holds the original source
                self.assertEqual(json.loads(self.backup.read_text())[str(self.src)], self.original)
            outcome, seconds, *rest = next(answers)
            tests = rest[0] if rest else {"failed": ["T"]} if outcome == "failed" else {}
            fake_time[0] += seconds
            return outcome, "", tests

        fake_time = [1000.0]
        real_watch = M.SourceWatch
        out = io.StringIO()
        files = [str(p) for p in ([self.mutants] if mutants is None else mutants)]
        argv = ["mutate.py", *files, "--filter", "simantics_prims_aa70", *extra]
        with mock.patch.object(M, "build", fake_build), mock.patch.object(M, "rebuild_runner", fake_build), \
                mock.patch.object(M, "run_tests", fake_run), \
                mock.patch.object(M, "validation_difftest_marker", lambda **kw: None), \
                mock.patch.object(M.testselect, "check", fake_check), \
                mock.patch.object(M.testselect, "registering_stems", lambda root, tests=None: set(stems)), \
                mock.patch.object(M, "SourceWatch", lambda root, own: real_watch(Path(self.dir.name), own)), \
                mock.patch.object(M, "BACKUP", self.backup), mock.patch.object(M.time, "time", lambda: fake_time[0]), \
                mock.patch.object(sys, "argv", argv), redirect_stdout(out):
            try:
                M.main()
                code = 0
            except SystemExit as e:
                code = e.code
        return code, out.getvalue()

    def cli(self, *argv):
        """main() for a mode that builds and runs nothing."""
        out = io.StringIO()
        with mock.patch.object(M, "BACKUP", self.backup), mock.patch.object(sys, "argv", ["mutate.py", *argv]), \
                redirect_stdout(out), redirect_stderr(out):
            try:
                M.main()
                code = 0
            except SystemExit as e:
                code = e.code
        return code, out.getvalue()

    ADAPTER = ("struct FooAdapters {\n"
               "    static int __fastcall Get(Foo *self, void *) { return self->Get(1); }\n"
               "};\n"
               "int Foo::Get(int x) {\n    if (x) return 2;\n    return 3;\n}\n")

    def adapter_check(self, old, new, *extra, selected=(({"name": "t"}, "why"),), empty_parts=()):
        """`--check` of one mutant of ADAPTER when no selected test reaches its function."""
        self.src.write_text(self.ADAPTER, encoding="utf-8")
        self.mutants.write_text(json.dumps([{"file": str(self.src), "old": old, "new": new}]))

        def unreached(filt, targets, root, tests=None, entries=None):
            return False, [], {"selected": list(selected), "reaching": {t: [] for t in targets},
                               "empty_parts": list(empty_parts)}
        with mock.patch.object(M.testselect, "check", unreached):
            return self.cli(str(self.mutants), "--filter", "simantics_prims_aa70", "--check", "--read-only", *extra)

    def test_adapter_exception_covers_hook_adapters_only(self):  # lane 261222zz
        adapter, real = ("Get(1)", "Get(0)"), ("return 3", "return 4")
        reason = ("--adapter-exception", "run through hooked_table.h")
        self.assertEqual(self.adapter_check(*adapter)[0], 2)  # still refused without it
        code, out = self.adapter_check(*adapter, *reason)
        self.assertEqual(code, 0, out)
        self.assertIn("ADAPTER EXCEPTION: a.cpp FooAdapters::Get: run through hooked_table.h", out)
        self.assertIn("FORCED (--adapter-exception)", out)
        code, out = self.adapter_check(*real, *reason)
        self.assertEqual(code, 2, out)
        self.assertIn("not a hook adapter, so --adapter-exception does not cover it: a.cpp Foo::Get", out)
        self.assertEqual(self.adapter_check("struct FooAdapters", "struct BarAdapters", *reason)[0], 2)  # no function
        self.assertEqual(self.adapter_check(*adapter, *reason, selected=())[0], 2)  # the filter selects nothing
        self.assertEqual(self.adapter_check(*adapter, *reason, empty_parts=["typo"])[0], 2)
        self.assertEqual(self.adapter_check(*adapter, "--adapter-exception", " ")[0], 2)

    def test_freeze_plan_then_rerun_affected(self):
        code, out = self.run_main([], "--freeze-plan")
        self.assertEqual((code, self.builds, self.calls), (0, 0, []), out)
        self.assertIn("plan revision 1 frozen: 2 mutants", out)
        code, out = self.cli("--plan-rerun")
        self.assertEqual(code, 0, out)
        self.assertIn("2 expected mutants, 0 fresh, 2 to rerun", out)
        listed = self.src.parent / "build/mutate-rerun.json"
        self.assertEqual(len(json.loads(listed.read_text())), 2)
        code, out = self.run_main([("passed", 1), ("failed", 1), ("failed", 1)], "--rerun-affected", mutants=[])
        self.assertEqual(code, 0, out)
        self.assertEqual(len(self.calls), 3, out)  # the clean run and both mutants
        code, out = self.cli("--plan-rerun")
        self.assertIn("2 expected mutants, 2 fresh, 0 to rerun", out)
        self.src.write_bytes(self.src.read_bytes() + b"// edited\r\n")
        code, out = self.cli("--reconcile", "hangs", "--reason", "replaced")
        self.assertEqual(code, 0, out)
        code, out = self.cli("--plan-rerun")
        self.assertIn("1 expected mutants, 0 fresh, 1 to rerun", out)

    def stamp(self):
        return json.loads((self.src.parent / "build/.mutate-stamp.json").read_text())

    def test_a_run_before_the_freeze_says_so_and_is_rerun_after_it(self):
        results = [("passed", 1), ("failed", 1), ("failed", 1)]
        code, out = self.run_main(results)
        self.assertEqual(code, 0, out)  # a warning, not a refusal: the coordinator's runs have no plan
        self.assertIn("NOT FROZEN: no frozen plan pins 2 of these mutants", out)
        self.assertLess(out.index("--ready-to-freeze"), out.index("--freeze-plan "))
        self.assertLess(out.index("--freeze-plan "), out.index("--rerun-affected"))
        # mergelane.sh reads the totals and the result lines by these patterns: the banner must match neither.
        banner = out[out.index("NOT FROZEN"):out.index("clean run")]
        self.assertNotRegex(banner, r"[0-9]+ mutants, ")
        self.assertNotRegex(banner, r"(?m)^ ?[0-9]+\. ")
        code, out = self.run_main([], "--freeze-plan")
        self.assertIn("next: tools/py -I tools/mutate.py --rerun-affected", out)
        code, out = self.cli("--plan-rerun")
        self.assertIn("2 expected mutants, 2 fresh (2 from before the plan was frozen), 2 to rerun", out)
        self.assertIn("early", out)
        code, out = self.run_main(results, "--rerun-affected", mutants=[])
        self.assertEqual(code, 0, out)
        self.assertNotIn("NOT FROZEN", out)
        code, out = self.cli("--plan-rerun")
        self.assertIn("2 expected mutants, 2 fresh, 0 to rerun", out)

    def test_discovery_is_marked_and_refused_for_a_pinned_mutant(self):
        code, out = self.run_main([("passed", 1), ("failed", 1), ("failed", 1)], "--discovery")
        self.assertEqual(code, 0, out)
        self.assertIn("DISCOVERY run", out)
        self.assertNotIn("NOT FROZEN", out)
        run = self.stamp()["runs"][-1]
        self.assertTrue(run["discovery"] and all(m["discovery"] and m["plan_revision"] is None for m in run["mutants"]))
        self.run_main([], "--freeze-plan")
        code, out = self.run_main([], "--discovery")
        self.assertEqual((code, self.builds), (2, 0), out)
        self.assertIn("refused: --discovery, but a frozen plan pins 2", out)
        for other in ("--freeze-plan", "--check"):
            with mock.patch.object(sys, "stderr", io.StringIO()):
                self.assertEqual(self.run_main([], "--discovery", other)[0], 2)

    def test_check_previews_the_builds(self):
        code, out = self.run_main([], "--check", selected=(({"name": "T"}, "why"),))
        self.assertEqual((code, self.builds), (0, 0), out)
        self.assertIn("plan preview: 0 mutant(s) in 0 shared build(s), 2 classic (a build each)", out)
        self.assertIn("plan preview: classic [json 1] a.cpp hangs: not a src/ .cpp file", out)
        self.assertRegex(out, r"plan preview: about \d+ min \(builds 36s; tests at most ")

    def test_a_generated_mutant_says_its_file_and_what_it_is(self):
        self.src.write_bytes(b"int f(int a)\n{\n    if (a < 1) return 0;\n    return 1;\n}\n")
        self.original = self.src.read_bytes().decode()
        self.mutants.write_text(json.dumps([
            {"file": str(self.src), "old": "a < 1", "new": "a <= 1", "name": "gen-bound-L3", "operator": "bound",
             "subtype": "bound-cmp", "screen_seed": "s", "screen_labels": {"tiers_init": "the list's labels don't count"}},
            {"file": str(self.src), "old": "return 1", "new": "return 2", "name": "one"}]))
        code, out = self.run_main([("passed", 1), ("failed", 1), ("failed", 1)])
        self.assertEqual(code, 0, out)
        self.assertRegex(out, r"(?m)^ 1\. \[json 0\] killed .* a-gen-bound-L3 <- T$")
        stamp = self.stamp()
        made, written = stamp["runs"][-1]["mutants"]
        self.assertEqual((made["name"], made["display"], made["operator"], made["subtype"], made["mode"]),
                         ("gen-bound-L3", "a-gen-bound-L3", "bound", "bound-cmp", "classic"))
        self.assertEqual(made["body"], {"qual": "f", "lines": [1, 5]})
        self.assertEqual((written["display"], written["operator"]), ("one", "hand"))
        self.assertNotIn("screen_labels", written)
        self.assertEqual(made["screen_labels"], dict.fromkeys(M.mutgen.SCREEN_POLICIES, True))
        self.assertEqual(stamp["screen"]["seed"], "s")
        code, out = self.cli("--reconcile", "a-gen-bound-L3", "--reason", "replaced by a better one", "--disposition", "unresolved")
        self.assertEqual(code, 0, out)

    def test_the_screen_seed_and_labels_are_locked_before_a_build(self):
        def listed(seed, *values):
            self.mutants.write_text(json.dumps([{"file": str(self.src), "old": "return 1", "new": f"return {n}",
                                                 "name": f"gen-literal-L1-{n}", "screen_seed": seed} for n in values]))

        listed("first", *range(2, 9))
        seen = []

        def on_build(n):
            path = self.src.parent / "build/.mutate-stamp.json"
            seen.append(json.loads(path.read_text())["screen"] if path.exists() else None)

        code, out = self.run_main([("passed", 1), *[("failed", 1)] * 7], on_build=on_build)
        self.assertEqual(code, 0, out)
        locked = self.stamp()["screen"]
        self.assertEqual((seen[0], seen[1], locked["seed"]), (None, locked, "first"))  # the clean build, then the first mutant
        self.assertEqual(sum(v["screen_labels"]["four_then_expand_init"] for v in locked["labels"].values()), 4)
        listed("second", *range(2, 12))
        self.run_main([], "--freeze-plan")
        stamp = self.stamp()
        self.assertEqual((stamp["screen"]["seed"], stamp["plans"][-1]["screen_seed"]), ("first", "first"))
        self.assertEqual({k: stamp["screen"]["labels"][k] for k in locked["labels"]}, locked["labels"])
        labels = [m["screen_labels"] for m in stamp["plans"][-1]["mutants"]]
        self.assertEqual((len(labels), sum(v["four_then_expand_init"] for v in labels)), (10, 4))  # the body's share is used

    def test_a_recorded_log_is_refused_not_written(self):  # lane 261217ze: --rerun-affected --log <final log>
        log = self.src.parent / "final.log"
        code, out = self.run_main([("passed", 1), ("failed", 1), ("failed", 1)], "--log", str(log))
        self.assertEqual(code, 0, out)
        final = log.read_bytes()
        self.assertIn(b"MUTATE DONE", final)
        ran = len(self.calls)
        self.src.write_bytes(self.src.read_bytes() + b"// edited\r\n")
        self.original = self.src.read_bytes().decode()
        for argv in (["--rerun-affected"], ["--plan-rerun"]):
            code, out = self.cli(*argv, "--log", str(log))  # before anything runs, so no waiter on the log is misled
            self.assertEqual(code, 2, (argv, out))
            self.assertIn("is a recorded run's log", out, argv)
            self.assertIn("final.rerun1.log", out)
            self.assertEqual((log.read_bytes(), len(self.calls)), (final, ran))
        self.assertFalse((self.src.parent / "final.rerun1.log").exists())
        # the path it names works, and is then recorded itself
        rerun = self.src.parent / "final.rerun1.log"
        code, out = self.run_main([("passed", 1), ("failed", 1), ("failed", 1)], "--rerun-affected", "--log", str(rerun),
                                  mutants=[])
        self.assertEqual(code, 0, out)
        self.assertEqual(log.read_bytes(), final)  # still what the first run's digest was taken of
        runs = json.loads((self.src.parent / "build/.mutate-stamp.json").read_text())["runs"]
        self.assertEqual([r["log"] for r in runs], ["final.log", "final.rerun1.log"])
        for run in runs:  # guard.py's check: each recorded log still has the bytes its run recorded
            self.assertEqual(run["log_sha1"], hashlib.sha1((self.src.parent / run["log"]).read_bytes()).hexdigest())
        self.assertTrue(rerun.read_text().rstrip().endswith("MUTATE DONE"))
        code, out = self.cli("--rerun-affected", "--log", str(rerun))
        self.assertEqual(code, 2, out)
        self.assertIn("final.rerun2.log", out)

    def test_an_unrecorded_log_is_still_appended_to(self):
        log = self.src.parent / "other.log"
        log.write_text("earlier line\nMUTATE DONE\n")
        code, out = self.run_main([("passed", 1), ("failed", 1), ("failed", 1)], "--log", str(log))
        self.assertEqual(code, 0, out)
        self.assertNotIn("recorded run's log", out)
        text = log.read_text()
        self.assertTrue(text.startswith("earlier line\nMUTATE done (earlier run)"))
        self.assertTrue(text.rstrip().endswith("MUTATE DONE"))
        self.assertEqual(sorted(p.name for p in self.src.parent.glob("*.log")), ["other.log"])

    def test_a_repeated_mutant_runs_and_is_planned_once(self):  # lane 261218l: 69 planned, 68 expected
        entries = json.loads(self.mutants.read_text())
        repeated = self.src.parent / "repeat.json"
        repeated.write_text(json.dumps([entries[0], dict(entries[0], name="same edit, other name"), entries[1]]))
        code, out = self.run_main([], "--freeze-plan", mutants=[repeated])
        self.assertEqual(code, 0, out)
        self.assertIn("duplicate mutant [json 1] same edit, other name repeats [json 0] unnamed", out)
        self.assertIn("plan revision 1 frozen: 2 mutants (nothing built", out)
        code, out = self.run_main([("passed", 1), ("failed", 1), ("failed", 1)], mutants=[repeated])
        self.assertEqual(code, 0, out)
        self.assertEqual(len(self.calls), 3, out)  # the clean run and two mutants
        self.assertIn("2 mutants, 2 killed", out)
        run = json.loads((self.src.parent / "build/.mutate-stamp.json").read_text())["runs"][0]
        self.assertEqual((run["total"], len(run["mutants"])), (2, 2))
        code, out = self.cli("--plan-rerun")
        self.assertIn("2 expected mutants", out)

    def test_a_repeat_with_another_filter_is_refused(self):
        edits = json.loads(self.mutants.read_text())[0]
        same = [(dict(edits, filter="A"), "json 0"), (dict(edits, filter=" A "), "json 1")]
        kept, notes = M.drop_repeats(same)
        self.assertEqual(([label for _, label in kept], len(notes)), (["json 0"], 1))
        for other in ("B", None):  # one result is kept per mutant, so two filters for one edit can't both stand
            entry = dict(edits) if other is None else dict(edits, filter=other)
            with self.assertRaises(ValueError) as caught:
                M.drop_repeats([(dict(edits, filter="A"), "json 0"), (entry, "json 1")])
            self.assertIn("different filters", str(caught.exception))
        self.assertEqual(M.drop_repeats([("not a mutant", "json 0"), ({"edits": []}, "json 1")])[1], [])

    def test_evidence_modes_reject_bad_arguments(self):
        for argv in (["--plan-rerun", "m.json"], ["--reconcile", "x"], ["--freeze-plan"],
                     ["--plan-rerun", "--check"], ["--disposition", "superseded", "m.json"]):
            code, out = self.cli(*argv)
            self.assertEqual(code, 2, argv)

    def test_reconcile_records_dispositions_and_plan_revision(self):
        code, out = self.run_main([], "--freeze-plan")
        self.assertEqual(code, 0, out)
        code, out = self.run_main([("passed", 1), ("failed", 1), ("passed", 1)])
        self.assertEqual(code, 1, out)
        data = evidence.load(self.src.parent)
        self.assertEqual(data["runs"][0]["plan_revision"], 1)
        self.assertEqual([m["plan_revision"] for m in data["runs"][0]["mutants"]], [1, 1])
        # Contradictory --disposition superseded while old text still uniquely matches is refused.
        code, out = self.cli("--reconcile", "hangs", "--disposition", "superseded", "--reason", "still there")
        self.assertEqual(code, 2, out)
        self.assertIn("cannot mark 'superseded'", out)
        # S6: boilerplate/terse reason with --disposition equivalent is refused.
        for bad in ("same", "ok..", "equivalent mutant"):
            code, out = self.cli("--reconcile", "hangs", "--disposition", "equivalent", "--reason", bad)
            self.assertEqual(code, 2, (bad, out))
            self.assertIn("concrete, non-boilerplate justification", out)
        # Explicit --disposition equivalent succeeds and records the disposition.
        code, out = self.cli("--reconcile", "hangs", "--disposition", "equivalent", "--reason", "equivalent rename")
        self.assertEqual(code, 0, out)
        self.assertIn("RECONCILED [equivalent]", out)
        data = evidence.load(self.src.parent)
        self.assertEqual(data["reconciled"][0]["disposition"], "equivalent")

    def test_reconcile_rejects_equivalent_when_old_absent(self):
        """S5: --disposition equivalent must reject edits whose old text is absent from current source."""
        code, out = self.run_main([], "--freeze-plan")
        self.assertEqual(code, 0, out)
        code, out = self.run_main([("passed", 1), ("failed", 1), ("passed", 1)])
        self.assertEqual(code, 1, out)
        # Remove `int f` so `hangs` old text is absent from current source.
        self.src.write_bytes(b"int renamed() { return 1; }\r\n")
        code, out = self.cli("--reconcile", "hangs", "--disposition", "equivalent",
                             "--reason", "dead store in unreachable branch")
        self.assertEqual(code, 2, out)
        self.assertIn("cannot mark 'equivalent'", out)
        self.assertIn("--disposition superseded", out)
        # Marking superseded succeeds cleanly.
        code, out = self.cli("--reconcile", "hangs", "--disposition", "superseded",
                             "--reason", "refactored away function name")
        self.assertEqual(code, 0, out)
        self.assertIn("RECONCILED [superseded]", out)

    def test_freeze_plan_rejects_zero_mutants(self):
        """S1: --freeze-plan and freeze_plan() must refuse an empty (0-mutant) manifest."""
        empty = self.write_json("empty.json", [])
        code, out = self.run_main([], "--freeze-plan", mutants=[empty])
        self.assertEqual(code, 2, out)
        self.assertIn("cannot freeze an empty plan", out)
        with self.assertRaises(ValueError):
            M.freeze_plan(self.src.parent, [], {}, ["empty.json"], "0" * 40, False, {})

    def test_stamp_binds_manifest_filters_results_and_final_log(self):
        log = self.src.parent / "run.log"
        digest = hashlib.sha1(self.mutants.read_bytes()).hexdigest()
        code, out = self.run_main([("passed", 1), ("passed", 1), ("failed", 1)], "--log", str(log),
                                  on_build=lambda number: self.mutants.write_text("[]") if number == 1 else None)
        self.assertEqual(code, 1, out)
        data = json.loads((self.src.parent / "build/.mutate-stamp.json").read_text())
        self.assertEqual(data["version"], 4)
        run = data["runs"][0]
        self.assertEqual(run["manifest_sha1"], digest)
        self.assertEqual(run["filters"], ["simantics_prims_aa70"] * 2)
        self.assertEqual(run["files"], {"a.cpp": hashlib.sha1(self.src.read_bytes()).hexdigest()})
        self.assertEqual((run["killed"], run["survived"], run["invalid"]), (1, 1, 0))
        self.assertEqual(run["log"], "run.log")
        self.assertEqual(run["log_sha1"], hashlib.sha1(log.read_bytes()).hexdigest())
        self.assertEqual(run["headers"], {})
        self.assertEqual([(m["file"], m["outcome"], m["filter"]) for m in run["mutants"]],
                         [("a.cpp", "killed", "simantics_prims_aa70"), ("a.cpp", "survived", "simantics_prims_aa70")]
                         if run["mutants"][0]["outcome"] == "killed" else
                         [("a.cpp", "survived", "simantics_prims_aa70"), ("a.cpp", "killed", "simantics_prims_aa70")])
        self.assertEqual(len({m["id"] for m in run["mutants"]}), 2)

    def stamp_now(self):
        path = self.src.parent / "build/.mutate-stamp.json"
        return json.loads(path.read_text()) if path.is_file() else None

    def test_each_result_is_saved_before_the_next_mutant_is_built(self):
        """What a process killed at any moment leaves: nothing below runs a handler of the killed run."""
        log = self.src.parent / "run.log"
        seen = []  # the stamp (and log) as each build finds them: 1 clean, 2 and 3 the mutants, 4 the restore
        code, out = self.run_main([("passed", 1), ("failed", 1), ("passed", 1)], "--log", str(log),
                                  on_build=lambda n: seen.append((self.stamp_now(), log.read_bytes())))
        self.assertEqual(code, 1, out)
        self.assertIsNone(seen[1][0])
        run, = seen[2][0]["runs"]
        self.assertEqual([(m["name"], m["outcome"]) for m in run["mutants"]], [("return 2", "killed")])
        self.assertEqual((run["total"], run["killed"], run["survived"], run["filters"]), (1, 1, 0, ["simantics_prims_aa70"]))
        self.assertTrue(run["partial"])
        self.assertEqual([m["name"] for m in run["pending"]], ["hangs"])
        # the digest covers the log as it was, however much is added after
        self.assertLess(run["log_bytes"], len(log.read_bytes()))
        self.assertEqual(evidence.log_digest(run, log), run["log_sha1"])
        # the finished run takes the partial one's place, in the form it always had
        final, = self.stamp_now()["runs"]
        self.assertEqual((final["total"], final["killed"], final["survived"]), (2, 1, 1))
        self.assertFalse({"partial", "pending", "run_id", "log_bytes"} & set(final))
        self.assertEqual(final["log_sha1"], hashlib.sha1(log.read_bytes()).hexdigest())

    def test_a_stopped_run_keeps_its_results_and_resumes_with_the_rest(self):
        self.src.write_bytes(b"int f() { return 1; }\r\nint g() { return 3; }\r\nint h() { return 5; }\r\n")
        self.original = self.src.read_bytes().decode()
        self.mutants.write_text(json.dumps([
            {"file": str(self.src), "old": f"return {n}", "new": f"return {n + 1}", "name": f"m{n}",
             "filter": "simantics_prims_aa70"} for n in (1, 3, 5)]))
        self.run_main([], "--freeze-plan")

        def interrupt(n):
            if n == 3:
                raise KeyboardInterrupt
        log = self.src.parent / "first.log"
        with self.assertRaises(KeyboardInterrupt):
            self.run_main([("passed", 1), ("failed", 1)], "--log", str(log), on_build=interrupt)
        self.assertEqual(self.src.read_bytes().decode(), self.original)
        data = evidence.load(M.ROOT)
        status = {r.name: r.status for r in evidence.evaluate(evidence.Tree(M.ROOT), data)}
        self.assertEqual(status, {"m1": "fresh", "m3": "missing", "m5": "missing"})
        self.assertEqual(evidence.interrupted(data), [])  # the plan already asks for them
        # the resume runs the two others only, and neither run's evidence is lost
        said = []
        self.assertEqual(M.plan_rerun(M.ROOT, M.ROOT / "rest.json", said.append), 2)
        code, out = self.run_main([("passed", 1), ("failed", 1), ("failed", 1)],
                                  mutants=[M.ROOT / "rest.json"])
        self.assertEqual(code, 0, out)
        data = evidence.load(M.ROOT)
        self.assertEqual({r.status for r in evidence.evaluate(evidence.Tree(M.ROOT), data)}, {"fresh"})
        self.assertEqual([(run["total"], run.get("partial", False)) for run in data["runs"]], [(1, True), (2, False)])
        self.assertTrue(M.recorded_log(M.ROOT, log))

    def test_an_interrupted_run_without_a_plan_is_named(self):
        with self.assertRaises(KeyboardInterrupt):
            self.run_main([("passed", 1), ("failed", 1)],
                          on_build=lambda n: (_ for _ in ()).throw(KeyboardInterrupt) if n == 3 else None)
        text, = evidence.interrupted_text(self.stamp_now())
        self.assertIn("1 results kept, 1 mutant(s) never run and in no plan (hangs)", text)
        code, out = self.run_main([("passed", 1), ("failed", 1), ("failed", 1)])
        self.assertEqual(code, 0, out)
        self.assertEqual(evidence.interrupted_text(self.stamp_now()), [])

    def test_a_save_that_fails_once_loses_nothing(self):
        real, tries = evidence.save, []

        def save(*args, **kwargs):
            tries.append(1)
            if len(tries) == 1:
                raise PermissionError("in use")
            return real(*args, **kwargs)
        with mock.patch.object(evidence, "save", save):
            code, out = self.run_main([("passed", 1), ("failed", 1), ("failed", 1)])
        self.assertEqual(code, 0, out)
        self.assertEqual(out.count("could not write build/.mutate-stamp.json: in use"), 1)
        self.assertEqual([run["total"] for run in self.stamp_now()["runs"]], [2])

    def test_missing_selected_file_does_not_abort_stamp(self):
        code, out = self.run_main([("passed", 1), ("failed", 1), ("failed", 1)],
                                  selected=[({"file": "tests/missing.cpp", "name": ""}, None)])
        self.assertEqual(code, 0, out)
        data = json.loads((M.ROOT / "build/.mutate-stamp.json").read_text())
        self.assertEqual(data["runs"][0]["test_files"], {})

    def test_stamp_failure_is_visible(self):
        with mock.patch.object(M, "write_stamp", side_effect=OSError("disk full")):
            code, out = self.run_main([("passed", 1), ("failed", 1), ("failed", 1)])
        self.assertEqual(code, 0)
        self.assertIn("warning: could not write build/.mutate-stamp.json: disk full", out)

    def test_timeout_derived_from_clean_run(self):
        code, out = self.run_main([("passed", 8), ("failed", 1), ("timeout", 40), ("timeout", 180)])
        self.assertEqual(code, 0, out)
        self.assertEqual([c[1] for c in self.calls], [180, 40, 40, 180])  # clean run bounded by --timeout, mutants by 5x8s; a timeout is rerun at the full bound
        self.assertEqual([c[0] for c in self.calls], ["simantics_prims_aa70"] * 4)  # the filter passes through as is
        self.assertEqual(self.calls[1][2], b"int f() { return 2; }\r\n")
        self.assertIn("times out after 40s", out)
        self.assertIn("2 killed, 0 survived", out)
        self.assertEqual(self.src.read_bytes(), b"int f() { return 1; }\r\n")
        self.assertFalse(self.backup.exists())

    def test_upper_bound(self):
        code, out = self.run_main([("passed", 100), ("passed", 1), ("failed", 1)], "--timeout", "120")
        self.assertEqual(code, 1, out)
        self.assertEqual([c[1] for c in self.calls], [120, 120, 120])
        self.assertIn("SURVIVED", out)

    def test_failing_clean_run_stops_before_any_mutant(self):
        code, out = self.run_main([("failed", 3)])
        self.assertEqual(code, 2)
        self.assertEqual(len(self.calls), 1)
        self.assertIn("clean run failed", out)
        self.assertTrue(out.rstrip().endswith("MUTATE DONE"))
        self.assertEqual(self.src.read_bytes(), b"int f() { return 1; }\r\n")

    def test_filter_reaching_nothing_is_refused_before_building(self):
        code, out = self.run_main([("passed", 8)], reach=False)
        self.assertEqual(code, 2, out)
        self.assertEqual(self.calls, [])
        self.assertEqual(self.builds, 0)
        self.assertIn("(selection lines)", out)
        self.assertIn("refused", out)
        self.assertTrue(out.rstrip().endswith("MUTATE DONE"))
        self.assertEqual(self.targets, [(self.src.relative_to(M.ROOT).as_posix(), "f")])  # both mutants edit f (its body, its header)

    def test_force_filter_runs_and_says_so(self):
        code, out = self.run_main([("passed", 8), ("failed", 1), ("failed", 1)], "--force-filter", reach=False)
        self.assertEqual(code, 0, out)
        self.assertEqual(len(self.calls), 3)
        self.assertIn("FORCED (--force-filter)", out)
        self.assertIn("FORCED filter", out.splitlines()[-2])  # also on the totals line

    def test_check_runs_the_reach_check(self):
        code, out = self.run_main([], "--check", reach=False)
        self.assertEqual(code, 2, out)
        self.assertIn("refused", out)
        self.assertNotIn("mutants applicable", out)
        self.assertEqual((self.calls, self.builds), ([], 0))
        code, out = self.run_main([], "--check")
        self.assertEqual(code, 0, out)
        self.assertIn("(selection lines)", out)
        self.assertIn("2 mutants applicable", out)
        code, out = self.run_main([], "--check", "--force-filter", reach=False)
        self.assertEqual(code, 0, out)
        self.assertIn("FORCED (--force-filter)", out)
        self.assertEqual((self.calls, self.builds), ([], 0))
        self.assertFalse(self.backup.exists())

    def test_a_redirect_table_needs_no_status_entry(self):  # lane 261223zzh: Lua50Redirect.cpp needed --force-filter
        text = 'const HookSpec kHooks[] = {\n    {"Lib_open", 0x7000, 32, 0x1, &lib_open},\n};\n'
        (M.ROOT / "tests").mkdir()
        (M.ROOT / "tests/lib.cpp").write_text("DIFF_TEST(Lib_Api, 0x7000) { A(ctx); }\n")
        (M.ROOT / "tests/other.cpp").write_text("DIFF_TEST(Other_Run, 0x9000) { B(ctx); }\n")
        (M.ROOT / "src/hook/tables").mkdir(parents=True)
        for table, filt, code in (("LibRedirect", "auto", 0), ("LibRedirect", "Lib_Api", 0), ("LibRedirect", "Other_Run", 2),
                                  ("Lib", "Lib_Api", 2)):
            path = M.ROOT / f"src/hook/tables/{table}.cpp"
            path.write_text(text)
            mjson = self.write_json("table.json", [{"file": str(path), "old": "&lib_open", "new": "&lib_close"}])
            got, out = self.cli(str(mjson), "--filter", filt, "--check")
            self.assertEqual(got, code, (table, filt, out))

    def test_tests_are_scanned_once_for_all_filters(self):
        mjson = self.write_json("two.json", [
            {"file": str(self.src), "old": "return 1", "new": "return 2", "filter": "A_Test"},
            {"file": str(self.src), "old": "int f", "new": "int g", "filter": "B_Test"}])
        (M.ROOT / "tests").mkdir()
        (M.ROOT / "tests/two.cpp").write_text("DIFF_TEST(A_Test, 0x1000) {}\nDIFF_TEST(B_Test, 0x2000) {}\n")
        scans, real = [], M.testselect.scan_tests
        with mock.patch.object(M.testselect, "scan_tests", lambda *a: (scans.append(a), real(*a))[1]), \
                mock.patch.object(sys, "argv", ["mutate.py", str(mjson), "--check"]), \
                mock.patch.object(M, "BACKUP", self.backup), redirect_stdout(io.StringIO()) as out:
            with self.assertRaises(SystemExit) as e:
                M.main()
        self.assertEqual(e.exception.code, 2, out.getvalue())  # no status entry: neither test reaches a.cpp
        self.assertIn("A_Test", out.getvalue())
        self.assertIn("B_Test", out.getvalue())
        self.assertEqual(len(scans), 1)

    def test_kills_name_their_tests(self):
        code, out = self.run_main([("passed", 8, {"ran": ["A", "B"]}),
                                   ("failed", 1, {"ran": ["A", "B"], "failed": ["B"], "died": None, "last": "B"}),
                                   ("timeout", 40, {"ran": ["A"], "failed": [], "died": None, "last": "A"}),
                                   ("timeout", 180, {"ran": ["A"], "failed": [], "died": None, "last": "A"})])
        self.assertEqual(code, 0, out)
        self.assertIn("(2 tests ran)", out)
        self.assertRegex(out, r" 1\. \[json 0\] killed .*<- B\n")
        self.assertRegex(out, r" 2\. \[json 1\] killed .*\) hangs <- hung after A\n")  # its "name" as the label

    def test_several_filters_joined_for_check_and_runs(self):
        code, out = self.run_main([("passed", 8), ("failed", 1), ("failed", 1)], "--filter", "B, C", "--filter", "D")
        self.assertEqual(code, 0, out)
        want = "simantics_prims_aa70,B,C,D"
        self.assertEqual([c[0] for c in self.calls], [want] * 3)

    def test_several_filters_reach_check_gets_all(self):
        got = []
        with mock.patch.object(M.testselect, "check", lambda f, t, r, **kw: (got.append(f), (False, [], {}))[1]), \
                mock.patch.object(sys, "argv", ["mutate.py", str(self.mutants), "--filter", "A", "--filter", "B"]), \
                mock.patch.object(M, "BACKUP", self.backup), redirect_stdout(io.StringIO()):
            with self.assertRaises(SystemExit):
                M.main()
        self.assertEqual(got, ["A,B"])

    def test_auto_filter_derived_from_the_targets(self):
        for argv in ([], ["--filter", "auto"]):  # omitted or `auto`
            got, out = [], io.StringIO()
            with mock.patch.object(M.testselect, "auto_filter", lambda t, r, **kw: ("stem_a,stem_b", ["(auto lines)"])), \
                    mock.patch.object(M.testselect, "check", lambda f, t, r, **kw: (got.append(f), (False, [], {}))[1]), \
                    mock.patch.object(sys, "argv", ["mutate.py", str(self.mutants), *argv]), \
                    mock.patch.object(M, "BACKUP", self.backup), redirect_stdout(out):
                with self.assertRaises(SystemExit):
                    M.main()
            self.assertEqual(got, ["stem_a,stem_b"], argv)
            self.assertIn("--filter auto: stem_a,stem_b", out.getvalue())

    def test_auto_filter_refused_when_a_target_has_no_test(self):
        out = io.StringIO()
        with mock.patch.object(M.testselect, "auto_filter", lambda t, r, **kw: (None, ["(nothing reaches x)"])), \
                mock.patch.object(M.testselect, "check", lambda f, t, r, **kw: self.fail("check after a refused auto")), \
                mock.patch.object(sys, "argv", ["mutate.py", str(self.mutants)]), \
                mock.patch.object(M, "BACKUP", self.backup), redirect_stdout(out):
            with self.assertRaises(SystemExit) as e:
                M.main()
        self.assertEqual(e.exception.code, 2)
        self.assertIn("(nothing reaches x)", out.getvalue())
        self.assertTrue(out.getvalue().rstrip().endswith("MUTATE DONE"))

    def test_auto_only_alone(self):
        with mock.patch.object(sys, "argv", ["mutate.py", str(self.mutants), "--filter", "auto,B"]), \
                redirect_stdout(io.StringIO()), mock.patch.object(sys, "stderr", io.StringIO()):
            with self.assertRaises(SystemExit) as e:
                M.main()
        self.assertEqual(e.exception.code, 2)

    def test_at_file_filter_only_alone(self):
        with mock.patch.object(sys, "argv", ["mutate.py", str(self.mutants), "--filter", "@names.txt", "--filter", "B"]), \
                redirect_stdout(io.StringIO()), mock.patch.object(sys, "stderr", io.StringIO()):
            with self.assertRaises(SystemExit) as e:
                M.main()
        self.assertEqual(e.exception.code, 2)
        self.assertEqual(self.src.read_bytes(), b"int f() { return 1; }\r\n")

    def write_json(self, name, mutants, bom=False):
        p = Path(self.dir.name) / name
        p.write_bytes((b"\xef\xbb\xbf" if bom else b"") + json.dumps(mutants).encode("utf-8"))
        return p

    def offenders(self):
        other = Path(self.dir.name) / "b.cpp"
        other.write_bytes(b"int a = 1;\nint b = 1;\nint c = 1;\n")
        return self.write_json("bad.json", [
            {"file": str(self.src), "old": "return 1", "new": "return 2"},  # fine
            {"file": str(self.src), "old": "return 7", "new": "return 2", "name": "absent"},
            {"file": str(other), "old": " = 1;", "new": " = 2;", "name": "thrice"},
            {"file": str(Path(self.dir.name) / "missing.cpp"), "old": "x", "new": "y", "name": "nofile"},
            {"file": str(self.src), "edits": [{"old": "int f", "new": "int g"}, {"old": "zzz", "new": "q"}],
             "name": "second edit"},
        ], bom=True)

    def test_every_offender_listed_before_anything(self):
        code, out = self.run_main([("passed", 8)], mutants=[self.offenders()])
        self.assertEqual(code, 2, out)
        self.assertEqual(self.builds, 0)
        self.assertEqual(self.calls, [])
        self.assertIn("not applicable: 4 of 5 mutants", out)
        self.assertIn("mutant 2 [json 1] absent: ", out)
        self.assertIn("0 matches (needs exactly one) for 'return 7'", out)
        self.assertIn("mutant 3 [json 2] thrice: ", out)
        self.assertIn("3 matches at lines 1, 2, 3 (needs exactly one)", out)
        self.assertIn("mutant 4 [json 3] nofile: ", out)
        self.assertIn("mutant 5 [json 4] second edit: ", out)
        self.assertIn("edit 2 of 2: 0 matches", out)
        self.assertNotIn("mutant 1 ", out)
        self.assertTrue(out.rstrip().endswith("MUTATE DONE"))

    def test_check_lists_every_offender_too(self):
        code, out = self.run_main([], "--check", mutants=[self.offenders()])
        self.assertEqual(code, 2, out)
        self.assertIn("not applicable: 4 of 5 mutants", out)
        good = self.write_json("good.json", [{"file": str(self.src), "old": "return 1", "new": "return 2"}], bom=True)
        code, out = self.run_main([], "--check", mutants=[good])
        self.assertEqual(code, 0, out)
        self.assertIn("1 mutants applicable", out)
        self.assertEqual(self.builds, 0)

    def test_several_json_files_numbered_across(self):
        second = self.write_json("more.json", [{"file": str(self.src), "old": "f()", "new": "f(void)", "name": "void"}],
                                 bom=True)
        code, out = self.run_main([("passed", 8), ("failed", 1), ("failed", 1), ("failed", 1)],
                                  mutants=[self.mutants, second])
        self.assertEqual(code, 0, out)
        self.assertRegex(out, r" 1\. \[m\.json 0\] killed ")
        self.assertRegex(out, r" 2\. \[m\.json 1\] killed .*hangs")
        self.assertRegex(out, r" 3\. \[more\.json 0\] killed .*void")
        self.assertIn("3 mutants, 3 killed, 0 survived, 0 invalid", out)
        self.assertEqual(self.calls[3][2], b"int f(void) { return 1; }\r\n")
        self.assertEqual(self.src.read_bytes(), b"int f() { return 1; }\r\n")

    def test_filter_part_running_nothing_stops(self):
        code, out = self.run_main([("passed", 8, {"ran": ["Prims_AA70_One"]}), ("failed", 1), ("failed", 1)],
                                  "--filter", "Prims_AA70,NoSuchTestName_XYZ", stems=())
        self.assertEqual(code, 2, out)
        self.assertIn("--filter part(s) 'simantics_prims_aa70', 'NoSuchTestName_XYZ' selected no test in the clean run",
                      out)
        self.assertEqual(len(self.calls), 1)  # no mutant ran
        self.assertNotIn("mutants, ", out)
        # a file stem that registers tests counts; a name substring counts
        code, out = self.run_main([("passed", 8, {"ran": ["Prims_AA70_One"]}), ("failed", 1), ("failed", 1)],
                                  "--filter", "Prims_AA70")
        self.assertEqual(code, 0, out)

    def watched(self):
        (Path(self.dir.name) / "src").mkdir()
        h = Path(self.dir.name) / "src" / "x.h"
        h.write_bytes(b"#pragma once\n")
        return h

    def test_watched_file_changed_mid_run_stops(self):
        h = self.watched()
        code, out = self.run_main([("passed", 8), ("failed", 1), ("failed", 1)],
                                  on_build=lambda n: n == 2 and h.write_bytes(b"#pragma once\nint x;\n"))
        self.assertEqual(code, 2, out)
        self.assertIn("stopped: changed on disk during the run (not by mutate.py), before mutant 1 was counted: src/x.h",
                      out)
        self.assertNotIn("1. [json 0]", out)
        self.assertNotIn("mutants, ", out)
        self.assertTrue(out.rstrip().endswith("MUTATE DONE"))
        self.assertEqual(self.src.read_bytes(), b"int f() { return 1; }\r\n")
        self.assertEqual(h.read_bytes(), b"#pragma once\nint x;\n")  # theirs left alone

    def test_watched_file_added_during_clean_run_stops(self):
        self.watched()
        code, out = self.run_main([("passed", 8)], on_build=lambda n: n == 1 and (Path(self.dir.name) / "src" / "y.cpp")
                                  .write_bytes(b"int y;\n"))
        self.assertEqual(code, 2, out)
        self.assertIn("during the clean run: src/y.cpp (new)", out)
        self.assertEqual(len(self.calls), 1)

    def test_watched_file_only_touched_goes_on(self):
        h = self.watched()
        code, out = self.run_main([("passed", 8), ("failed", 1), ("failed", 1)],
                                  on_build=lambda n: os.utime(h, (2e9 + n, 2e9 + n)))
        self.assertEqual(code, 0, out)
        self.assertIn("2 mutants, 2 killed", out)

    def test_mutated_file_changed_by_someone_else_is_kept_aside(self):
        def edit(n):
            if n == 2:
                self.src.write_bytes(b"int f() { return 2; } // their edit\r\n")
        code, out = self.run_main([("passed", 8), ("failed", 1), ("failed", 1)], on_build=edit)
        self.assertEqual(code, 2, out)
        self.assertIn("was changed by someone else while mutant 1 was applied", out)
        aside = self.backup.parent / "mutate-conflict" / "a.cpp"
        self.assertEqual(aside.read_bytes(), b"int f() { return 2; } // their edit\r\n")
        self.assertEqual(self.src.read_bytes(), b"int f() { return 1; }\r\n")
        self.assertNotIn("mutants, ", out)

    def test_restore_gets_a_fresh_time(self):
        os.utime(self.src, (1e9, 1e9))  # older than any build output
        seen = []
        self.run_main([("passed", 8), ("failed", 1), ("failed", 1)],
                      on_build=lambda n: seen.append(os.stat(self.src).st_mtime))
        # each mutant's build saw a file at least as new as the build before it, and the restored file is newer than
        # the old time (a restore by copy would keep 1e9 and the build would skip it)
        self.assertGreater(seen[1], 1e9 + 1000)
        self.assertGreater(os.stat(self.src).st_mtime, 1e9 + 1000)
        self.assertGreaterEqual(seen[2], seen[1])

    def test_which_tests_reads_the_runner_output(self):
        out = ("[pass] A_One (rva 0x10, 3 cases)\n[fail] A_Two (rva 0x20, 5 cases)\n    mismatch\n"
               "[error] A_Three (rva 0x30, 1 cases)\ndifftest.exe died in test A_Four at ctx.cases 2: exit code 0xc0000005\n")
        t = M.which_tests(out)
        self.assertEqual(t["ran"], ["A_One", "A_Two", "A_Three"])
        self.assertEqual(t["failed"], ["A_Two", "A_Three"])
        self.assertEqual(t["died"], "A_Four")
        self.assertEqual(M.killed_by("failed", t), "A_Two, A_Three, A_Four (runner died)")
        self.assertEqual(M.killed_by("failed", {"failed": []}), "no test named (exit code only)")

    def test_backup_restored_after_a_killed_run(self):
        self.backup.write_text(json.dumps({str(self.src): "int f() { return 1; }\r\n"}), encoding="utf-8")
        self.src.write_bytes(b"int f() { return 2; }\r\n")  # a run killed while its mutant was applied
        with mock.patch.object(M, "BACKUP", self.backup), redirect_stdout(io.StringIO()):
            self.assertEqual([p for p, _ in M.backup_changes()], [self.src])
            self.assertEqual(M.restore_backup(aside=True), [self.src])
            self.assertEqual((M.backup_changes(), M.restore_backup()), ([], []))
        self.assertEqual(self.src.read_bytes(), b"int f() { return 1; }\r\n")
        self.assertFalse(self.backup.exists())
        self.assertEqual((self.backup.parent / "mutate-conflict/a.cpp").read_bytes(), b"int f() { return 2; }\r\n")

    def test_check_prints_header_fanout_before_it_returns(self):
        d = Path(self.dir.name)
        write_tree(d, {"src/Wide.h": "int w();\n", **{f"src/u{i}.cpp": '#include "Wide.h"\n' for i in range(30)}})
        mjson = self.write_json("hdr.json", [{"file": "src/Wide.h", "old": "int w", "new": "long w"}])
        with mock.patch.object(M.tsdb, "main_root", lambda: d):
            code, out = self.run_main([], "--check", mutants=[mjson])
        self.assertEqual(self.builds, 0)
        self.assertIn("warning: header fanout (>= 25 TUs): src/Wide.h: 1 mutant(s), 30 dependent .cpp TU(s)", out)
        self.assertLess(out.index("header fanout"), out.index("1 mutants applicable"))

    def test_an_exit_code_that_names_no_test_is_no_kill(self):
        """Process review 5, 2.4: it was `killed` like any failed comparison. Run once more, then recorded apart."""
        code, out = self.run_main([("passed", 1), ("no_test_named", 1), ("no_test_named", 1), ("infra_error", 1), ("infra_error", 1)])
        self.assertEqual(code, 1, out)
        self.assertRegex(out, r"1\. \[json 0\] NO TEST  \(no_test_named, ")
        self.assertRegex(out, r"2\. \[json 1\] INFRA    \(infra_error, ")
        self.assertIn("2 mutants, 0 killed, 0 survived, 0 invalid (didn't build)", out)
        self.assertIn("2 UNATTRIBUTED (exit code only, no test named: not kills)", out)
        run = json.loads((Path(self.dir.name) / "build/.mutate-stamp.json").read_text())["runs"][-1]
        self.assertEqual([(m["outcome"], m["killed_by"]) for m in run["mutants"]],
                         [("no_test_named", None), ("infra_error", None)])
        self.assertEqual((run["killed"], run["unattributed"]), (0, 2))
        self.assertTrue(all(M.MUTANT_LOG_TIME.match(l) for l in out.splitlines() if ". [json" in l), out)

    def test_an_unattributed_failure_that_passes_or_names_a_test_on_its_retry(self):
        code, out = self.run_main([("passed", 1), ("infra_error", 1), ("failed", 1), ("no_test_named", 1), ("passed", 1)])
        self.assertIn("2 mutants, 1 killed, 1 survived, 0 invalid (didn't build)", out)
        self.assertNotIn("UNATTRIBUTED", out)

    def test_the_totals_name_timeouts_and_crashes(self):
        code, out = self.run_main([("passed", 1), ("timeout", 20), ("timeout", 180), ("failed", 1, {"died": "A_One"})])
        self.assertEqual(code, 0, out)
        self.assertIn("2 mutants, 2 killed, 0 survived", out)
        self.assertIn("of the kills 1 timed out, 1 died in a test", out)

    def last_run(self):
        return json.loads((Path(self.dir.name) / "build/.mutate-stamp.json").read_text())["runs"][-1]

    def test_a_timeout_over_shards_is_repeated_in_one_process(self):
        hang = {"in_flight": [{"shard": 1, "count": 1, "first": "A", "last": "A", "now": "A"}], "state": "starved"}
        with mock.patch.object(M, "ROOT", Path(self.dir.name)):
            code, out = self.run_main([("passed", 8), ("timeout", 40, {"hang": hang}), ("passed", 30), ("timeout", 40),
                                       ("timeout", 180, {"last": "A", "hang": hang})], "--jobs", "4")
        self.assertEqual(code, 1, out)  # the first mutant survives: the starved run was no kill
        self.assertEqual(self.jobs, [4, 4, 1, 4, 1])
        self.assertEqual([c[1] for c in self.calls], [180, 40, 180, 40, 180])
        self.assertIn("RETRY: the mutant timed out after 40s with --jobs 4; once more with --jobs 1 (at most 180s)", out)
        self.assertIn("hangs <- hung after A, in A\n", out)
        self.assertIn("2 mutants, 1 killed, 1 survived, 0 invalid", out)
        self.assertIn("; retried with --jobs 1 after a timeout: 2, 1 of them with another result", out)
        self.assertEqual(re.search(r".*[ ,](\d+) timed out", out).group(1), "1")  # as mergelane.sh reads the totals
        run = self.last_run()
        self.assertEqual((run["killed"], run["survived"], run["invalid"], run["unattributed"]), (1, 1, 0, 0))
        self.assertEqual(run["timeouts"], {"killed": 1, "retried": 2, "cleared": 1, "clean_retries": []})
        first, second = run["mutants"]
        self.assertEqual(first["timeout_retries"], [{"filter": "simantics_prims_aa70", "jobs": 4, "limit_s": 40.0, "retry_jobs": 1,
                                                     "retry_limit_s": 180.0, "hang": hang, "outcome": "survived"}])
        self.assertEqual((first["outcome"], first["test_s"], "hang" in first), ("survived", 70, False))  # both runs' time
        self.assertEqual((second["outcome"], second["test_s"], second["hang"]), ("timeout", 220, hang))

    def test_one_process_gets_the_time_the_shards_shared(self):
        self.assertEqual(M.retry_limit(8, 4, 180), 180)
        self.assertEqual(M.retry_limit(60, 4, 180), 480)
        self.assertEqual(M.retry_limit(60, 1, 180), 180)
        # The first limit is already the full one, which one process alone would not repeat.
        self.run_main([("passed", 60), ("timeout", 180), ("failed", 300), ("failed", 1)], "--jobs", "4")
        self.assertEqual([c[1] for c in self.calls], [180, 180, 480, 180])

    def test_a_clean_run_starved_over_shards_is_repeated_in_one_process(self):
        with mock.patch.object(M, "ROOT", Path(self.dir.name)):
            code, out = self.run_main([("timeout", 180), ("passed", 50), ("failed", 1), ("timeout", 250), ("timeout", 360)],
                                      "--jobs", "4")
        self.assertEqual(code, 0, out)
        self.assertEqual(self.jobs, [4, 1, 1, 1, 1])  # the mutants stay with what passed
        self.assertEqual([c[1] for c in self.calls], [180, 360, 250, 250, 360])
        self.assertIn("RETRY: the clean run of --filter 'simantics_prims_aa70' timed out after 180s with --jobs 4", out)
        self.assertIn("passed with --jobs 1; its mutants run with --jobs 1 too", out)
        self.assertEqual([r["outcome"] for r in self.last_run()["timeouts"]["clean_retries"]], ["passed"])

    def test_a_clean_run_that_hangs_twice_stops(self):
        code, out = self.run_main([("timeout", 180), ("timeout", 360, {"last": "A"})], "--jobs", "4")
        self.assertEqual((code, len(self.calls)), (2, 2), out)
        self.assertIn("failing in the clean run: hung after A", out)
        self.assertIn("nothing counted", out)
        code, out = self.run_main([("timeout", 180)], "--jobs", "1")  # one process already: nothing to give up
        self.assertEqual((code, len(self.jobs)), (2, 1), out)
        code, out = self.run_main([("failed", 1)], "--jobs", "4")  # a failure is no starvation
        self.assertEqual((code, len(self.jobs)), (2, 1), out)

    def test_a_run_without_timeouts_counts_none(self):
        with mock.patch.object(M, "ROOT", Path(self.dir.name)):
            code, out = self.run_main([("passed", 1), ("failed", 1), ("failed", 1)], "--jobs", "4")
        self.assertNotIn("timeouts", self.last_run())
        self.assertNotIn("RETRY", out)

    def test_run_tests_tells_the_exits_apart(self):
        for code, text, want in ((1, "[fail] A (rva 0x1, 1 cases)", "failed"), (0, "[pass] A (rva 0x1, 1 cases)", "passed"),
                                 (1, "difftest.exe died in test A at ctx.cases 2: exit code 0xc0000005", "failed"),
                                 (1, "[pass] A (rva 0x1, 1 cases)", "no_test_named"), (0xc0000005, "", "no_test_named"),
                                 (2, "cannot map the image", "infra_error"), (3, "NO TESTS MATCHED", "no tests")):
            proc = mock.Mock(pid=1234, returncode=code)
            proc.communicate.return_value = (text.encode("utf-8"), b"")
            with mock.patch.object(M.subprocess, "Popen", return_value=proc), \
                    mock.patch.object(M.tsdb, "unpacked_exe", lambda: Path("x")), \
                    mock.patch.object(M.activebuilds, "limited", lambda: False), \
                    mock.patch.object(M.activebuilds, "active", lambda what: contextlib.nullcontext(1)):
                self.assertEqual(M.run_tests("f", 5)[0], want, (code, text))

    def test_the_notes_of_an_error_are_kept_with_it(self):
        lines = ["[1/3] Building a.cpp", r"src\a.h(5): error C2338: static assertion failed",
                 r"src\a.h(5): note: the template instantiation context (the oldest one first) is",
                 r"src\a.cpp(40): note: see reference to function template instantiation 'f<int>' being compiled",
                 "        with", "[2/3] Building b.cpp", r"src\b.cpp(1): note: a pragma message", "LINK : error LNK2019: x"]
        self.assertEqual(M.errors_with_notes(lines), [lines[1], lines[2], lines[3], lines[7]])

    def test_ts2host_note(self):
        rc, out = self.run_main([("passed", 1), ("failed", 1), ("failed", 1)])
        self.assertEqual(rc, 0)
        self.assertIn("rebuild ts2host before running status.py --check", out)
        self.assertIn("2 mutants, 2 killed", out.splitlines()[-2])
        self.assertEqual(out.splitlines()[-1], "MUTATE DONE")

    def test_per_mutant_filter_runs_each_mutant_against_its_own_filter(self):
        mjson = self.write_json("per_filt.json", [
            {"file": str(self.src), "old": "return 1", "new": "return 2", "name": "fast", "filter": "FastTest"},
            {"file": str(self.src), "old": "int f", "new": "int g", "name": "slow", "filter": "SlowTest"},
        ])
        # Two clean runs (FastTest=1s -> 20s timeout, SlowTest=10s -> 50s timeout), then each mutant uses its own filter/timeout.
        code, out = self.run_main(
            [("passed", 1, {"ran": ["FastTest_1"]}),
             ("passed", 10, {"ran": ["SlowTest_1"]}),
             ("failed", 1, {"ran": ["FastTest_1"], "failed": ["FastTest_1"]}),
             ("failed", 2, {"ran": ["SlowTest_1"], "failed": ["SlowTest_1"]})],
            mutants=[mjson],
        )
        self.assertEqual(code, 0, out)
        self.assertEqual([(c[0], c[1]) for c in self.calls],
                         [("FastTest", 180), ("SlowTest", 180), ("FastTest", 20), ("SlowTest", 50)])
        self.assertIn("[FastTest] clean run passed", out)
        self.assertIn("[SlowTest] clean run passed", out)
        self.assertIn("2 mutants, 2 killed", out)

    def test_auto_filter_narrows_per_target_across_multiple_files(self):
        other = Path(self.dir.name) / "b.cpp"
        other.write_bytes(b"int h() { return 3; }\r\n")
        mjson = self.write_json("multi.json", [
            {"file": str(self.src), "old": "return 1", "new": "return 2", "name": "m1"},
            {"file": str(other), "old": "return 3", "new": "return 4", "name": "m2"},
        ])
        calls = []
        answers = iter([
            ("passed", 1, {"ran": ["StemA_1"]}),
            ("passed", 12, {"ran": ["StemB_1"]}),
            ("failed", 1, {"ran": ["StemA_1"], "failed": ["StemA_1"]}),
            ("failed", 2, {"ran": ["StemB_1"], "failed": ["StemB_1"]}),
        ])
        fake_time = [1000.0]

        def fake_auto(targets, root=None, tests=None, entries=None):
            fn = targets[0][1]
            stem = "stem_a" if fn == "f" else "stem_b"
            return stem, [f"--filter auto: {fn}: {stem}"]

        def fake_run(filt, timeout, jobs=1, limited=True):
            calls.append((filt, timeout))
            outcome, seconds, tests = next(answers)
            fake_time[0] += seconds
            return outcome, "", tests

        real_watch = M.SourceWatch
        out = io.StringIO()
        with mock.patch.object(M, "build", lambda: []), mock.patch.object(M, "rebuild_runner", lambda: []), \
                mock.patch.object(M, "run_tests", fake_run), \
                mock.patch.object(M.testselect, "scan_tests", lambda root: []), \
                mock.patch.object(M.testselect, "load_entries", lambda root: []), \
                mock.patch.object(M.testselect, "auto_filter", fake_auto), \
                mock.patch.object(M.testselect, "check", lambda f, t, r, **kw: (True, [], {"selected": []})), \
                mock.patch.object(M.testselect, "registering_stems", lambda root, tests=None: {"stem_a", "stem_b"}), \
                mock.patch.object(M, "SourceWatch", lambda root, own: real_watch(Path(self.dir.name), own)), \
                mock.patch.object(M, "BACKUP", self.backup), mock.patch.object(M.time, "time", lambda: fake_time[0]), \
                mock.patch.object(sys, "argv", ["mutate.py", str(mjson)]), redirect_stdout(out):
            try:
                M.main()
                code = 0
            except SystemExit as e:
                code = e.code
        self.assertEqual(code, 0, out.getvalue())
        self.assertEqual(calls, [("stem_a", 180), ("stem_b", 180), ("stem_a", 20), ("stem_b", 60)])
        self.assertIn("2 per-target filter(s): stem_a; stem_b", out.getvalue())


class StampV3(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        write_tree(self.root, {
            "src/a.cpp": '#include "a.h"\n', "src/a.h": '#include "deep/b.h"\n', "src/deep/b.h": "// b\n",
            "src/other.h": "// not included\n", "tests/a.cpp": '#include "fx.h"\n#include <vector>\n',
            "tests/fx.h": '#include "../standalone/s.h"\n', "standalone/s.h": "// s\n"})

    def stamp(self, **kwargs):
        src = self.root / "src/a.cpp"
        M.write_stamp(self.root, {src: src.read_bytes()}, ["tests/a.cpp"], None, 1, 1, 0, 0, **kwargs)
        return json.loads((self.root / "build/.mutate-stamp.json").read_text())

    def test_transitive_headers(self):
        headers = self.stamp()["runs"][0]["headers"]
        self.assertEqual(sorted(headers), ["src/a.h", "src/deep/b.h", "standalone/s.h", "tests/fx.h"])
        self.assertEqual(headers["src/deep/b.h"],
                         hashlib.sha1((self.root / "src/deep/b.h").read_bytes()).hexdigest())

    def test_header_edit_makes_the_run_stale(self):
        run = self.stamp()["runs"][0]
        self.assertTrue(M.run_is_fresh(self.root, run))
        (self.root / "src/deep/b.h").write_text("// b \n")  # even whitespace: raw bytes
        self.assertFalse(M.run_is_fresh(self.root, run))

    def test_many_batches_are_kept_up_to_the_cap(self):
        for _ in range(45):
            data = self.stamp()
        self.assertEqual(len(data["runs"]), 45)
        with mock.patch.object(M, "STAMP_MAX_RUNS", 3):
            self.assertEqual(len(self.stamp()["runs"]), 3)

    def test_old_stamp_runs_survive_the_upgrade(self):
        path = self.root / "build/.mutate-stamp.json"
        path.parent.mkdir()
        path.write_text(json.dumps({"version": 2, "runs": [{"version": 2, "total": 1}]}))
        data = self.stamp()
        self.assertEqual([data["version"], *(r["version"] for r in data["runs"])], [4, 2, 4])

    def test_mutant_record_identity_and_outcome(self):
        m = {"file": "src/a.cpp", "old": "1", "new": "2", "name": "m"}
        a = M.mutant_record(m, "failed", {"failed": ["t"]}, "f")
        self.assertEqual((a["outcome"], a["killed_by"], a["name"]), ("killed", "t", "m"))
        self.assertEqual(M.mutant_record(m, "passed", {}, "f")["outcome"], "survived")
        self.assertEqual(M.mutant_record(m, "build error", {}, "f")["outcome"], "invalid")
        self.assertEqual(M.mutant_record(m, "timeout", {}, "f")["outcome"], "timeout")
        self.assertNotEqual(a["id"], M.mutant_record(dict(m, new="3"), "passed", {}, "f")["id"])

    def test_a_fixed_unnamed_mutant_supersedes_the_unbuilt_one(self):
        def run(new, outcome):
            m = {"file": "src/a.cpp", "old": "return 1;", "new": new}
            return {"mutants": [M.mutant_record(m, outcome, {"failed": ["T"]}, "a")]}

        records = M.aggregate_runs([run("retrun 2;", "build error"), run("return 2;", "failed")], {"src/a.cpp"})[0]
        self.assertEqual([r["outcome"] for r in records], ["killed"])

    def test_aggregate_latest_result_of_each_mutant(self):
        def rec(ident, outcome, name="m"):
            return {"id": ident, "name": name, "site": name, "file": "src/a.cpp", "outcome": outcome}
        records, plain = M.aggregate_runs([
            {"mutants": [rec("1", "survived"), rec("2", "invalid", "n"), rec("3", "survived", "o")]},
            {"mutants": [rec("1", "killed"), rec("4", "killed", "n")]},
        ], {"src/a.cpp"})
        self.assertEqual(sorted((r["id"], r["outcome"]) for r in records),
                         [("1", "killed"), ("3", "survived"), ("4", "killed")])
        self.assertEqual(plain["total"], 0)
        _, plain = M.aggregate_runs([{"total": 9, "survived": 9}, {"total": 2, "killed": 2}], {"src/a.cpp"})
        self.assertEqual((plain["killed"], plain["survived"]), (2, 9))  # an older survivor stays


class EvidenceV4(unittest.TestCase):
    """tools/evidence.py: every expected mutant needs a fresh result."""

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        patch = mock.patch.object(M, "ROOT", self.root)
        patch.start()
        self.addCleanup(patch.stop)

    def group(self, g, mutants):
        """src/g<g>.cpp with `mutants` lines to mutate, and tests/g<g>.cpp registering G<g>_One and G<g>_Two."""
        write_tree(self.root, {
            f"src/g{g}.cpp": "".join(f"int v{k} = 1;\n" for k in range(mutants)),
            f"tests/g{g}.cpp": f"DIFF_TEST(G{g}_One, {0x1000 + g * 32:#x}) {{}}\n"
                               f"DIFF_TEST(G{g}_Two, {0x1010 + g * 32:#x}) {{}}\n"})

    def mutant(self, g, k, filt):
        return {"file": f"src/g{g}.cpp", "old": f"int v{k} = 1;", "new": f"int v{k} = 2;", "name": f"g{g}v{k}",
                "filter": filt}

    def evidence_of(self, mutants):
        raws = [m["filter"] for m in mutants]
        targets = [[(m["file"], "")] for m in mutants]
        return M.mutant_evidence(evidence.Tree(self.root), [(m, None) for m in mutants], raws, targets, raws)

    def freeze(self, mutants):
        fields, sets = self.evidence_of(mutants)
        return M.freeze_plan(self.root, fields, sets, ["m.json"], "digest", False, {})

    def run_them(self, mutants):
        """The stamp as a run killing all of `mutants` leaves it."""
        fields, sets = self.evidence_of(mutants)
        records = [{**f, **M.mutant_record(m, "failed", {"failed": ["T"]}, m["filter"])} for m, f in zip(mutants, fields)]
        sources = {self.root / m["file"]: (self.root / m["file"]).read_bytes() for m in mutants}
        M.write_stamp(self.root, sources, [], None, len(records), len(records), 0, 0, mutants=records, sets=sets)

    def results(self):
        data = evidence.load(self.root)
        return evidence.evaluate(evidence.Tree(self.root), data)

    def unfresh(self):
        return {r.name: r.reasons for r in self.results() if r.status != "fresh"}

    def rerun_list(self):
        out, said = self.root / "rerun.json", []
        count = M.plan_rerun(self.root, out, said.append)
        return count, (json.loads(out.read_text()) if count else []), "\n".join(said)

    def test_a_partial_refresh_after_an_edit_is_incomplete(self):  # lane 261217i: 65 mutants, edit, 8 rerun
        self.group(0, 65)
        mutants = [self.mutant(0, k, "G0_One") for k in range(65)]
        self.freeze(mutants)
        self.run_them(mutants)
        self.assertEqual((len(self.results()), self.unfresh()), (65, {}))
        with (self.root / "src/g0.cpp").open("a") as f:
            f.write("// a comment only: raw bytes count\n")
        self.run_them(mutants[:8])
        stale = self.unfresh()
        self.assertEqual(sorted(stale), sorted(f"g0v{k}" for k in range(8, 65)))
        self.assertEqual(stale["g0v8"], ["source changed"])
        count, listed, said = self.rerun_list()
        self.assertEqual(count, 57)
        self.assertIn("65 expected mutants, 8 fresh, 57 to rerun", said)
        self.run_them(listed)
        self.assertEqual(self.unfresh(), {})

    def test_without_a_plan_the_runs_are_the_plan(self):
        self.group(0, 4)
        mutants = [self.mutant(0, k, "G0_One") for k in range(4)]
        self.run_them(mutants)
        (self.root / "src/g0.cpp").write_text("".join(f"int v{k} = 1;\n" for k in range(5)))
        self.run_them(mutants[:1])
        self.assertEqual(sorted(self.unfresh()), ["g0v1", "g0v2", "g0v3"])

    def test_only_the_affected_mutants_are_rerun(self):  # lane 261217r: 156 mutants, 2 test files, 4 filters changed
        groups = 13
        for g in range(groups):
            self.group(g, 12)
        write_tree(self.root, {"tests/fx.h": "// fixture\n"})
        mutants = [self.mutant(g, k, f"G{g}_One" if k < 7 else f"G{g}_Two") for g in range(groups) for k in range(12)]
        self.assertEqual(len(mutants), 156)
        self.freeze(mutants)
        self.run_them(mutants)
        self.assertEqual(self.unfresh(), {})

        for g in (0, 1):
            with (self.root / f"tests/g{g}.cpp").open("a") as f:
                f.write("// stronger checks\n")
        widened = [dict(m, filter=m["filter"].replace("_Two", "_")) if m["filter"] in
                   {f"G{g}_Two" for g in (2, 3, 4, 5)} else m for m in mutants]
        self.assertEqual(self.freeze(widened), 2)

        stale = self.unfresh()
        self.assertEqual(len(stale), 44)
        self.assertEqual(sorted(stale), sorted([f"g{g}v{k}" for g in (0, 1) for k in range(12)]
                                               + [f"g{g}v{k}" for g in (2, 3, 4, 5) for k in range(7, 12)]))
        self.assertEqual(stale["g0v0"], ["test file changed: tests/g0.cpp"])
        self.assertIn("filter changed (planned 'G2_', ran 'G2_Two'", stale["g2v7"][0])
        count, listed, _ = self.rerun_list()
        self.assertEqual(count, 44)
        self.assertEqual({m["filter"] for m in listed if m["file"] == "src/g2.cpp"}, {"G2_"})  # the planned one
        self.run_them(listed)
        self.assertEqual((len(self.results()), self.unfresh()), (156, {}))
        data = evidence.load(self.root)
        self.assertEqual([rev["revision"] for rev in data["plans"]], [1, 2])  # history kept
        self.assertEqual(len(data["runs"]), 2)

        # a test that newly matches a filter, and a header a selected test includes
        write_tree(self.root, {"tests/new.cpp": "DIFF_TEST(G6_One_More, 0x9000) {}\n"})
        self.assertEqual(sorted(self.unfresh()), sorted(f"g6v{k}" for k in range(7)))
        self.assertIn("selected tests changed (+tests/new.cpp)", self.unfresh()["g6v0"][0])
        (self.root / "tests/new.cpp").unlink()
        (self.root / "tests/g7.cpp").write_text('#include "fx.h"\n' + (self.root / "tests/g7.cpp").read_text())
        self.run_them(mutants[7 * 12:8 * 12])
        (self.root / "tests/fx.h").write_text("// changed fixture\n")
        stale = self.unfresh()
        self.assertEqual(sorted(stale), sorted(f"g7v{k}" for k in range(12)))
        self.assertEqual(stale["g7v0"], ["header, harness or build input changed: tests/fx.h"])

    def test_removed_mutants_need_explicit_reconciliation(self):
        self.group(0, 3)
        mutants = [self.mutant(0, k, "G0_One") for k in range(3)]
        self.freeze(mutants)
        self.run_them(mutants)
        (self.root / "src/g0.cpp").write_text("int v0 = 1;\nint v1 = 1;\n")  # v2 is gone
        self.freeze(mutants[:2])  # a smaller plan does not drop it
        self.run_them(mutants[:2])
        count, _, said = self.rerun_list()
        self.assertEqual((count, sorted(self.unfresh())), (0, ["g0v2"]))
        self.assertIn("can't rerun", said)
        said = []
        with self.assertRaises(ValueError):
            M.reconcile_stamp(self.root, ["nosuch"], "typo", said.append)
        M.reconcile_stamp(self.root, ["gone"], "the branch removed v2", said.append)
        self.assertEqual(self.unfresh(), {})
        data = evidence.load(self.root)
        self.assertEqual([(r["name"], r["reason"]) for r in data["reconciled"]], [("g0v2", "the branch removed v2")])
        self.assertIn("RECONCILED", said[0])

    def test_a_plan_written_after_a_reconciliation_takes_it_back(self):
        self.group(0, 3)
        mutants = [self.mutant(0, k, "G0_One") for k in range(3)]
        self.freeze(mutants)
        self.run_them(mutants)
        M.reconcile_stamp(self.root, ["g0v1"], "thought equivalent", lambda line: None)
        self.assertEqual(len(self.results()), 2)
        self.freeze(mutants)
        self.assertEqual(len(self.results()), 3)
        self.assertEqual(evidence.reconciled(evidence.load(self.root)), [])

    def test_names_sharing_an_edit_are_one_expected_mutant(self):  # lane 261218l N2: plan 69, guard 68
        self.group(0, 2)
        size = self.mutant(0, 0, "G0_One")
        twin = dict(size, name="the same edit by another name")
        other = self.mutant(0, 1, "G0_One")
        fields, sets = self.evidence_of([size, twin, other])
        self.assertEqual(M.freeze_plan(self.root, fields, sets, ["m.json"], "digest", False, {}), 1)
        plan = evidence.load(self.root)["plans"][0]["mutants"]
        self.assertEqual([m["name"] for m in plan], ["g0v0", "g0v1"])  # the first name stands for the id
        self.assertEqual(len(self.results()), 2)
        self.run_them([size, other])
        self.assertEqual([r.name for r in self.results()], ["g0v0", "g0v1"])
        # the second name is not a mutant of its own to reconcile; the id and the name together are one entry
        with self.assertRaises(ValueError):
            M.reconcile_stamp(self.root, ["the same edit by another name"], "alias", lambda line: None)
        said = []
        M.reconcile_stamp(self.root, [self.results()[0].id[:8], "g0v0"], "removed", said.append)
        data = evidence.load(self.root)
        self.assertEqual(len(data["reconciled"]), 1)
        self.assertEqual(len(said), 1)
        self.assertEqual(len(self.results()), 1)

    def test_reconciliations_of_one_mutant_count_once(self):
        self.group(0, 2)
        mutants = [self.mutant(0, k, "G0_One") for k in range(2)]
        self.freeze(mutants)
        data = evidence.load(self.root)
        key = (data["plans"][0]["mutants"][0]["file"], data["plans"][0]["mutants"][0]["id"])
        entry = {"file": key[0], "id": key[1], "name": "g0v0", "reason": "r", "time": "t", "plans": 1}
        data["reconciled"] = [entry, dict(entry, reason="again")]
        self.assertEqual([r["reason"] for r in evidence.reconciled(data)], ["r"])
        self.assertEqual(len(evidence.expected(data)), 1)

    def test_an_unbuildable_planned_mutant_is_not_dropped_by_a_rewrite(self):
        self.group(0, 1)
        planned = self.mutant(0, 0, "G0_One")
        rewritten = dict(planned, new="int v0 = 3;")
        self.freeze([planned])
        fields, sets = self.evidence_of([planned, rewritten])
        records = [{**f, **M.mutant_record(m, outcome, {"failed": ["G0_One"]}, "G0_One")}
                   for m, f, outcome in zip([planned, rewritten], fields, ["build error", "failed"])]
        source = self.root / "src/g0.cpp"
        M.write_stamp(self.root, {source: source.read_bytes()}, [], None, 2, 1, 0, 1, mutants=records, sets=sets)
        self.assertEqual([r.record["outcome"] for r in self.results()], ["invalid", "killed"])

    def test_what_every_test_run_shares_ages_the_results(self):
        self.group(0, 1)
        write_tree(self.root, {"host/shared/clock.cpp": "//\n", "tests/difftest_pch.h": "//\n"})
        mutants = [self.mutant(0, 0, "G0_One")]
        for name in ("host/shared/clock.cpp", "tests/difftest_pch.h"):
            self.run_them(mutants)
            self.assertEqual(self.unfresh(), {})
            (self.root / name).write_text("// changed\n")
            self.assertEqual(self.unfresh(), {"g0v0": [f"header, harness or build input changed: {name}"]})

    def test_only_a_branch_that_touches_what_a_mutant_depends_on_owes_it_a_rerun(self):
        self.group(0, 1)
        self.group(1, 1)
        self.run_them([self.mutant(0, 0, "G0_One"), self.mutant(1, 0, "G1_One")])

        def required(touched):
            tree, data = evidence.Tree(self.root), evidence.load(self.root)
            return evidence.required(tree, data, evidence.evaluate(tree, data), touched)

        write_tree(self.root, {"tests/new.cpp": "DIFF_TEST(G0_One_More, 0x9000) {}\n"})
        self.assertEqual(required(["tests/new.cpp"]), {"src/g0.cpp"})  # newly selected: in no recorded input set
        self.assertEqual(required(["docs/a.md"]), set())
        self.assertEqual(required(["tests/g1.cpp"]), {"src/g1.cpp"})
        (self.root / "src/g1.cpp").unlink()
        self.assertEqual(required(["src/g1.cpp"]), set())  # deleted and in no plan: nothing left to run

    def test_older_stamps_read_as_before(self):
        path = self.root / "build/.mutate-stamp.json"
        path.parent.mkdir(parents=True)
        for version in (1, 2, 3):
            path.write_text(json.dumps({"version": version, "runs": [{"version": version, "total": 1}]}))
            data = evidence.load(self.root)
            self.assertFalse(evidence.enforced(data))
            self.assertEqual(M.plan_rerun(self.root, self.root / "r.json", lambda line: None), None)
        path.write_text(json.dumps({"version": 9, "runs": []}))
        with self.assertRaises(ValueError):
            evidence.load(self.root)


class UnbuiltAndStdlib(unittest.TestCase):
    def test_a_same_named_neighbour_does_not_hide_an_unbuilt_mutant(self):
        def rec(ident, outcome, site="s"):
            return {"id": ident, "name": "flip", "site": site, "file": "src/a.cpp", "outcome": outcome}

        def outcomes(*runs):
            return sorted(r["outcome"] for r in M.aggregate_runs([{"mutants": list(r)} for r in runs], {"src/a.cpp"})[0])

        self.assertEqual(outcomes([rec("1", "invalid"), rec("2", "killed")]), ["invalid", "killed"])
        self.assertEqual(outcomes([rec("1", "invalid")], [rec("2", "killed")]), ["killed"])
        self.assertEqual(outcomes([rec("1", "invalid")], [rec("2", "killed", "other")]), ["invalid", "killed"])

    def test_an_older_legacy_survivor_stays_counted_under_named_runs(self):
        old = {"survived": 1, "total": 1}
        named = {"mutants": [{"id": "1", "name": "a", "file": "src/a.cpp", "outcome": "killed"}]}
        self.assertEqual(M.aggregate_runs([old, named], {"src/a.cpp"})[1]["survived"], 1)
        self.assertEqual(M.aggregate_runs([old, {"killed": 1, "total": 1}], {"src/a.cpp"})[1]["survived"], 1)

    def test_header_closure_follows_into_record(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for name, text in {"tests/t.cpp": '#include "tracer.h"\n', "record/tracer.h": "//\n"}.items():
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_text(text, encoding="utf-8")
            self.assertEqual(M.header_closure(root, ["tests/t.cpp"]), {"record/tracer.h"})

    def test_header_closure_follows_into_host(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for name, text in {"tests/t.cpp": '#include "../host/shared/d.h"\n', "host/shared/d.h": "//\n"}.items():
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_text(text, encoding="utf-8")
            self.assertEqual(M.header_closure(root, ["tests/t.cpp"]), {"host/shared/d.h"})

    def test_the_module_imports_without_third_party_packages(self):
        code = ("import sys; sys.modules['capstone'] = None; sys.modules['pefile'] = None; "
                "sys.path.insert(0, sys.argv[1]); import mutate, review_packet")
        tools = str(Path(M.__file__).parent)
        r = subprocess.run([sys.executable, "-I", "-B", "-c", code, tools], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)


class ImpactPreview(unittest.TestCase):
    def test_impact_intersects_source_headers_tests_and_sums_log_runtime(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            write_tree(root, {
                "src/a.cpp": "int a = 1;\n",
                "src/b.cpp": "int b = 1;\n",
                "src/shared.h": "// h\n",
                "tests/t.cpp": "DIFF_TEST(T, 0x1) {}\n",
                "build/run.log": (
                    " 1. [json 0] killed   (failed, 12s) mut_a <- T\n"
                    " 2. [json 1] SURVIVED (passed, 18s) mut_b\n"
                    "MUTATE DONE\n"
                ),
            })
            data = {
                "version": 4,
                "runs": [{
                    "version": 4,
                    "log": "build/run.log",
                    "mutants": [
                        {"file": "src/a.cpp", "id": "aaa1111122223333", "name": "mut_a", "outcome": "killed",
                         "set": "s1", "test_files": ["tests/t.cpp"]},
                        {"file": "src/b.cpp", "id": "bbb1111122223333", "name": "mut_b", "outcome": "survived",
                         "set": "s2", "test_files": []},
                    ],
                }],
                "sets": {
                    "s1": {"src/shared.h": "h1", "tests/t.cpp": "t1", "build/generated/ifaces/X.h": "g1"},
                    "s2": {"src/only_b.h": "h2"},
                },
            }
            write_tree(root, {"build/.mutate-stamp.json": json.dumps(data)})
            # Header hit affects only src/a.cpp and sums its prior runtime from run.log.
            rep = M.impact_report(root, ["src/shared.h"])
            self.assertTrue(rep["enforced"])
            self.assertEqual(rep["total"], 1)
            self.assertEqual(rep["timed"], 1)
            self.assertEqual(rep["seconds"], 12.0)
            self.assertEqual(list(rep["by_file"]), ["src/a.cpp"])
            lines = M.format_impact_report(rep)
            self.assertIn("1 of 2 expected v4 mutant(s) affected (~12s prior runtime, 1/1 timed)", lines[0])
            self.assertIn("src/a.cpp: 1 mutant(s) (~12s prior runtime, 1/1 timed) [hit by: src/shared.h]", lines[1])

            # Direct source hits group by file and sum both timings.
            rep2 = M.impact_report(root, ["src/a.cpp", "src/b.cpp"])
            self.assertEqual(rep2["total"], 2)
            self.assertEqual(rep2["seconds"], 30.0)
            self.assertEqual(sorted(rep2["by_file"]), ["src/a.cpp", "src/b.cpp"])

            # Generator input affects mutants depending on build/generated/.
            rep3 = M.impact_report(root, ["db/methods/Foo.jsonl"])
            self.assertEqual(list(rep3["by_file"]), ["src/a.cpp"])

            # CLI --impact is read-only (does not touch or restore build/mutate-backup.json).
            write_tree(root, {"build/mutate-backup.json": json.dumps({str(root / "src/a.cpp"): "other"})})
            out = io.StringIO()
            with mock.patch.object(M, "ROOT", root), mock.patch.object(M, "BACKUP", root / "build/mutate-backup.json"), \
                    mock.patch.object(sys, "argv", ["mutate.py", "--impact", "src/shared.h"]), redirect_stdout(out):
                M.main()
            self.assertIn("src/a.cpp: 1 mutant(s)", out.getvalue())
            self.assertTrue((root / "build/mutate-backup.json").is_file())
            self.assertEqual((root / "src/a.cpp").read_text(encoding="utf-8"), "int a = 1;\n")

    def test_changed_paths_from_base_reads_git_diff(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            def rgit(*args):
                subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.invalid",
                                "-c", "core.autocrlf=false", *args], cwd=root, check=True, capture_output=True)
            write_tree(root, {"src/a.cpp": "int a;\n"})
            rgit("init", "-b", "main")
            rgit("add", "-A")
            rgit("commit", "-m", "base")
            rgit("checkout", "-b", "lane")
            write_tree(root, {"src/a.cpp": "int a = 2;\n", "src/b.h": "// new\n"})
            rgit("add", "-A")
            rgit("commit", "-m", "edit")
            self.assertEqual(sorted(M._changed_paths_from_base(root, "main")), ["src/a.cpp", "src/b.h"])


class TimingIsolationAndContention(unittest.TestCase):
    def test_run_tests_isolates_difftest_times_and_sets_env(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            shared = root / "local" / "difftest-times.txt"
            shared.parent.mkdir(parents=True)
            shared.write_text("1234\tAlpha\n", encoding="utf-8")
            seen = {}

            def fake_popen(cmd, **kwargs):
                seen["cmd"] = cmd
                seen["env"] = kwargs.get("env", {})
                idx = cmd.index("--times")
                times_arg = Path(cmd[idx + 1])
                seen["times_arg"] = times_arg
                seen["times_content"] = times_arg.read_text(encoding="utf-8")
                # Simulate an older difftest.exe overwriting --times in place.
                times_arg.write_text("9999\tAlpha\n", encoding="utf-8")
                proc = mock.Mock(pid=1234, returncode=0)
                proc.communicate.return_value = (b"[pass] Alpha (rva 0x1, 1 cases)\n1 run, 0 failed\n", b"")
                return proc

            with mock.patch.object(M, "ROOT", root), \
                    mock.patch.object(M.tsdb, "main_root", return_value=root), \
                    mock.patch.object(M.tsdb, "unpacked_exe", return_value=root / "orig.exe"), \
                    mock.patch.object(M.subprocess, "Popen", side_effect=fake_popen):
                outcome, _, _ = M.run_tests("Alpha", 60, jobs=2)

            self.assertEqual(outcome, "passed")
            self.assertEqual(seen["env"].get("TS2_DIFFTEST_WRITE_TIMES"), "0")
            self.assertNotEqual(seen["times_arg"].resolve(), shared.resolve())
            self.assertEqual(seen["times_content"], "1234\tAlpha\n")
            self.assertEqual(shared.read_text(encoding="utf-8"), "1234\tAlpha\n")
            self.assertFalse(seen["times_arg"].exists())

    def test_run_tests_single_job_still_sets_no_write_times_env(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            seen = {}

            def fake_popen(cmd, **kwargs):
                seen["cmd"] = cmd
                seen["env"] = kwargs.get("env", {})
                proc = mock.Mock(pid=1234, returncode=0)
                proc.communicate.return_value = (b"[pass] Alpha (rva 0x1, 1 cases)\n1 run, 0 failed\n", b"")
                return proc

            with mock.patch.object(M, "ROOT", root), \
                    mock.patch.object(M.tsdb, "main_root", return_value=root), \
                    mock.patch.object(M.tsdb, "unpacked_exe", return_value=root / "orig.exe"), \
                    mock.patch.object(M.subprocess, "Popen", side_effect=fake_popen):
                M.run_tests("Alpha", 60, jobs=1)

            self.assertEqual(seen["env"].get("TS2_DIFFTEST_WRITE_TIMES"), "0")
            self.assertNotIn("--times", seen["cmd"])

    def test_run_tests_keeps_to_the_lanes_share(self):
        cmds = []

        def fake_popen(cmd, **kwargs):
            cmds.append(cmd)
            proc = mock.Mock(pid=1234, returncode=0)
            proc.communicate.return_value = (b"[pass] Alpha (rva 0x1, 1 cases)\n1 run, 0 failed\n", b"")
            return proc

        def jobs_with(active, jobs, in_lane=True, **kw):
            with tempfile.TemporaryDirectory() as temp, \
                    mock.patch.object(M.tsdb, "main_root", return_value=Path(temp)), \
                    mock.patch.object(M.tsdb, "unpacked_exe", return_value=Path("orig.exe")), \
                    mock.patch.object(M.activebuilds, "active", lambda what: contextlib.nullcontext(active)), \
                    mock.patch.object(M.activebuilds, "limited", lambda: in_lane), \
                    mock.patch.object(M.activebuilds.os, "cpu_count", lambda: 16), \
                    mock.patch.object(M.subprocess, "Popen", side_effect=fake_popen):
                M.run_tests("Alpha", 60, jobs=jobs, **kw)
            return int(cmds[-1][cmds[-1].index("--jobs") + 1]) if "--jobs" in cmds[-1] else 1

        self.assertEqual(jobs_with(1, 8), 8)
        self.assertEqual(jobs_with(4, 8), 3)
        self.assertEqual(jobs_with(8, 8), 2)
        self.assertEqual(jobs_with(8, 1), 1)  # a small filter's single runner stays single
        self.assertEqual(jobs_with(8, 8, limited=False), 8)  # a given --jobs, or the retry of a timeout
        self.assertEqual(jobs_with(8, 8, in_lane=False), 8)  # the main checkout

    def test_mutants_link_and_run_apart_from_the_real_runner(self):
        cmds = []

        def fake_run(cmd, **kwargs):
            cmds.append(cmd)
            return subprocess.CompletedProcess(cmd, 0, "", "")

        def fake_popen(cmd, **kwargs):
            cmds.append(cmd)
            proc = mock.Mock(pid=1234, returncode=0)
            proc.communicate.return_value = (b"", b"")
            return proc

        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            exe = root / M.MUTANT_EXE
            exe.parent.mkdir(parents=True)
            exe.write_bytes(b"a mutant")
            with mock.patch.object(M, "ROOT", root), mock.patch.object(M.tsdb, "main_root", return_value=root), \
                    mock.patch.object(M.tsdb, "unpacked_exe", return_value=root / "orig.exe"), \
                    mock.patch.object(M.subprocess, "run", side_effect=fake_run), \
                    mock.patch.object(M.subprocess, "Popen", side_effect=fake_popen):
                self.assertEqual(M.build(), [])
                M.run_tests("Alpha", 60)
                self.assertTrue(exe.exists())
                self.assertEqual(M.rebuild_runner(), [])
            self.assertFalse(exe.exists())  # it held the last mutant
        self.assertEqual(cmds[0][-2:], ["-BuildOnly", "-MutantLink"])
        self.assertEqual(cmds[1][0], str(exe))
        self.assertEqual(cmds[2][-1], "-BuildOnly")  # the real runner, with its map and every check

    def test_only_mutate_uses_the_mapless_runner(self):
        tools = Path(M.__file__).parent
        users = [p.name for p in tools.iterdir() if p.suffix in (".py", ".ps1", ".sh")
                 and re.search(r"MutantLink|difftest_mut|build/mut/", p.read_text(encoding="utf-8"))]
        self.assertEqual(sorted(users), ["difftest.ps1", "mutate.py"])
        cmake = (tools.parent / "CMakeLists.txt").read_text(encoding="utf-8")
        self.assertIn("target_link_options(ts2host PRIVATE /MAP)\ntarget_link_options(difftest PRIVATE /MAP)\n", cmake)
        self.assertIn("foreach(t ts2host difftest)\n    add_custom_command(TARGET ${t} POST_BUILD\n        COMMAND "
                      "${TS2_PYTHON} -I ${CMAKE_SOURCE_DIR}/tools/checkgamebase.py $<TARGET_FILE_DIR:${t}>/${t}.map", cmake)
        self.assertIn("add_executable(difftest_mut EXCLUDE_FROM_ALL", cmake)

    def test_validation_difftest_marker_stale_safety(self):
        with tempfile.TemporaryDirectory() as temp:
            local_dir = Path(temp)
            marker = local_dir / "locks" / "validation-difftest.active"
            marker.parent.mkdir(parents=True)
            now = M.datetime.datetime(2026, 12, 19, 4, 0, 0, tzinfo=M.datetime.timezone.utc)

            # Absent
            self.assertIsNone(M.validation_difftest_marker(local_dir=local_dir, is_alive=lambda p: True, now=now))

            # Live & fresh
            marker.write_text("pid=4242\nstarted=2026-12-19T03:30:00Z\nrun=local/validation/x\n", encoding="utf-8")
            got = M.validation_difftest_marker(local_dir=local_dir, is_alive=lambda p: p == 4242, now=now)
            self.assertIsNotNone(got)
            self.assertEqual(got["pid"], 4242)

            # Dead PID ignored
            self.assertIsNone(M.validation_difftest_marker(local_dir=local_dir, is_alive=lambda p: False, now=now))

            # Expired timestamp ignored (even if PID alive / reused)
            marker.write_text("pid=4242\nstarted=2026-12-18T20:00:00Z\nrun=local/validation/x\n", encoding="utf-8")
            self.assertIsNone(M.validation_difftest_marker(local_dir=local_dir, is_alive=lambda p: True, now=now))

            # Malformed PID ignored
            marker.write_text("pid=notapid\nstarted=2026-12-19T03:30:00Z\n", encoding="utf-8")
            self.assertIsNone(M.validation_difftest_marker(local_dir=local_dir, is_alive=lambda p: True, now=now))

    def test_resolve_jobs_small_filter_defaults_and_contention_cap(self):
        with tempfile.TemporaryDirectory() as temp:
            local_dir = Path(temp)
            marker = local_dir / "locks" / "validation-difftest.active"
            marker.parent.mkdir(parents=True)
            now = M.datetime.datetime(2026, 12, 19, 4, 0, 0, tzinfo=M.datetime.timezone.utc)

            # Small targeted filter defaults to 1
            jobs, notes = M.resolve_jobs(None, mutants=[{}] * 10, selected_counts={"f": 3},
                                         local_dir=local_dir, base_jobs=8, now=now)
            self.assertEqual(jobs, 1)
            self.assertTrue(any("defaulting --jobs to 1" in n for n in notes))

            # Medium-small filter defaults to 2
            jobs, notes = M.resolve_jobs(None, mutants=[{}] * 10, selected_counts={"f": 12},
                                         local_dir=local_dir, base_jobs=8, now=now)
            self.assertEqual(jobs, 2)
            self.assertTrue(any("defaulting --jobs to 2" in n for n in notes))

            # Small batch with 30 tests defaults to 2
            jobs, notes = M.resolve_jobs(None, mutants=[{}] * 2, selected_counts={"f": 30},
                                         local_dir=local_dir, base_jobs=8, now=now)
            self.assertEqual(jobs, 2)
            self.assertTrue(any("small mutant batch" in n for n in notes))

            # Large batch + large filter keeps base_jobs when no marker is active
            jobs, notes = M.resolve_jobs(None, mutants=[{}] * 10, selected_counts={"f": 100},
                                         local_dir=local_dir, base_jobs=8, now=now)
            self.assertEqual(jobs, 8)
            self.assertEqual(notes, [])

            # Explicit CLI override honored when no marker is active
            jobs, notes = M.resolve_jobs(6, mutants=[{}], selected_counts={"f": 2},
                                         local_dir=local_dir, base_jobs=8, now=now)
            self.assertEqual(jobs, 6)
            self.assertEqual(notes, [])

            # Active contention marker caps both default and explicit --jobs to 2
            marker.write_text("pid=1234\nstarted=2026-12-19T03:45:00Z\n", encoding="utf-8")
            jobs, notes = M.resolve_jobs(None, mutants=[{}] * 10, selected_counts={"f": 100},
                                         local_dir=local_dir, is_alive=lambda p: p == 1234, base_jobs=8, now=now)
            self.assertEqual(jobs, 2)
            self.assertTrue(any("validation difftest active" in n and "from 8 to 2" in n for n in notes))

            jobs, notes = M.resolve_jobs(6, mutants=[{}], selected_counts={"f": 2},
                                         local_dir=local_dir, is_alive=lambda p: p == 1234, base_jobs=8, now=now)
            self.assertEqual(jobs, 2)
            self.assertTrue(any("validation difftest active" in n and "from 6 to 2" in n for n in notes))

            # Stale marker does NOT cap
            jobs, notes = M.resolve_jobs(6, mutants=[{}], selected_counts={"f": 2},
                                         local_dir=local_dir, is_alive=lambda p: False, base_jobs=8, now=now)
            self.assertEqual(jobs, 6)
            self.assertEqual(notes, [])

            # cli_jobs=0 clamps to 1; selected_counts=None with small batch defaults to 2
            jobs, _ = M.resolve_jobs(0, mutants=[{}], selected_counts=None, local_dir=local_dir, base_jobs=8, now=now)
            self.assertEqual(jobs, 1)
            jobs, _ = M.resolve_jobs(None, mutants=[{}, {}], selected_counts={}, local_dir=local_dir, base_jobs=8, now=now)
            self.assertEqual(jobs, 2)

            # pid=0 ignored; unparseable started still respects live PID
            marker.write_text("pid=0\nstarted=2026-12-19T03:45:00Z\n", encoding="utf-8")
            self.assertIsNone(M.validation_difftest_marker(local_dir=local_dir, is_alive=lambda p: True, now=now))
            marker.write_text("pid=1234\nstarted=not-a-date\n", encoding="utf-8")
            self.assertIsNotNone(M.validation_difftest_marker(local_dir=local_dir, is_alive=lambda p: p == 1234, now=now))

    def test_run_tests_handles_copy_error_and_timeout_cleanup(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            shared = root / "local" / "difftest-times.txt"
            shared.parent.mkdir(parents=True)
            shared.write_text("100\tAlpha\n", encoding="utf-8")
            seen = {}

            def fake_timeout_popen(cmd, **kwargs):
                seen["times_arg"] = Path(cmd[cmd.index("--times") + 1])
                proc = mock.Mock(pid=4321, returncode=None)
                proc.communicate.side_effect = [
                    subprocess.TimeoutExpired(cmd, 5, output=b"[pass] Alpha (rva 0x1, 1 cases)\n"),
                    (b"[pass] Alpha (rva 0x1, 1 cases)\n", b""),
                ]
                return proc

            kills = []

            def fake_kill_run(cmd, **kwargs):
                kills.append(cmd)
                return subprocess.CompletedProcess(cmd, 0, b"", b"")

            with mock.patch.object(M, "ROOT", root), \
                    mock.patch.object(M.tsdb, "main_root", return_value=root), \
                    mock.patch.object(M.tsdb, "unpacked_exe", return_value=root / "orig.exe"), \
                    mock.patch.object(M.shutil, "copy2", side_effect=OSError("locked")), \
                    mock.patch.object(M.subprocess, "Popen", side_effect=fake_timeout_popen), \
                    mock.patch.object(M.subprocess, "run", side_effect=fake_kill_run):
                outcome, _, _ = M.run_tests("Alpha", 5, jobs=2)

            self.assertEqual(outcome, "timeout")
            self.assertFalse(seen["times_arg"].exists())
            if M.os.name == "nt":
                self.assertEqual(kills, [["taskkill", "/F", "/T", "/PID", "4321"]])


class WhatHung(unittest.TestCase):
    """The diagnostics of a timeout: what was in flight, and whether it computed, waited or got no processor time."""

    def test_shards_in_flight(self):
        lists = {1: ["C", "D", "E"], 3: ["G"]}  # shards 1 and 3 (from 0): 0 and 2 have ended
        got = M.in_flight(lists, ["A", "B", "C"])
        self.assertEqual(got, [{"shard": 2, "count": 3, "first": "C", "last": "E", "now": "D"},
                               {"shard": 4, "count": 1, "first": "G", "last": "G"}])
        text = M.hang_text({"in_flight": got, "state": "starved", "cpu_s": 2, "cores": 0.0, "machine": 1.0,
                            "others": ["validate in validation"], "stderr": "oops"})
        self.assertIn("in flight: shard 2 [3 tests, C to E; in D], shard 4 [G; output held back]", text)
        self.assertIn("starved (no processor use on a full machine: no verdict on the test", text)
        self.assertIn("machine 100% busy", text)
        self.assertIn("1 other build(s) or test run(s): validate in validation", text)
        self.assertIn("last on stderr: oops", text)
        self.assertIn("shard 1 [A; all finished, not ended]", M.hang_text({"in_flight": M.in_flight({0: ["A"]}, ["A"])}))

    def test_one_process_is_placed_by_a_passing_run(self):
        self.assertEqual(M.in_flight({}, ["A"], ["A", "B", "C"]), [{"now": "B"}])
        self.assertEqual(M.in_flight({}, [], ["A", "B"]), [{"now": "A"}])
        self.assertEqual(M.in_flight({}, ["A"]), [])  # no passing run to know the order from
        self.assertEqual(M.hang_text({"in_flight": []}), "in flight: unknown")
        self.assertEqual(M.killed_by("timeout", {"last": "A", "hang": {"in_flight": [{"now": "B"}]}}), "hung after A, in B")

    def test_states(self):
        self.assertEqual([M.stall_state(1.0, 1.0), M.stall_state(0.0, 1.0), M.stall_state(0.0, 0.3)], ["busy", "starved", "blocked"])

    def test_shard_lists_are_this_runners_latest(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp) / "ts2difftest"
            folder.mkdir()
            for name, text in (("shard-7-0-0", "A\nB\n"), ("shard-7-0-1", "B\n"), ("shard-7-12-0", "C\n"), ("shard-77-1-0", "D\n")):
                (folder / f"{name}.txt").write_text(text)
            lists, files = M.shard_lists(7, {"TMP": temp})
            self.assertEqual((lists, len(files)), ({0: ["B"], 12: ["C"]}, 3))
            self.assertEqual(M.shard_lists(7, {"TMP": temp + "/none"}), ({}, []))

    @unittest.skipUnless(os.name == "nt", "asks Windows about processes")
    def test_a_real_hang_is_described_and_killed_whole(self):
        # A stand-in runner with a "shard" child: it finishes one test, complains on stderr and hangs.
        script = ("import subprocess, sys, os, time, pathlib\n"
                  "d = pathlib.Path(os.environ['TMP']) / 'ts2difftest'; d.mkdir()\n"
                  "(d / f'shard-{os.getpid()}-0-0.txt').write_text('A\\nB\\n')\n"
                  "child = subprocess.Popen([sys._base_executable, '-c', CHILD])\n"
                  "(d.parent / 'child').write_text(str(child.pid))\n"
                  "print('[pass] A (rva 0x1, 1 cases)', flush=True); print('odd', file=sys.stderr, flush=True)\n"
                  "(d.parent / 'ready').write_text('')\n"
                  "time.sleep(60)\n")
        real = subprocess.Popen

        def start(temp, child, cmd, kw):
            if "--image" not in cmd:
                return real(cmd, **kw)
            proc = real([sys._base_executable, "-c", script.replace("CHILD", repr(child))], **kw)  # not the .venv's launcher
            give_up = time.monotonic() + 60
            while not (Path(temp) / "ready").exists() and time.monotonic() < give_up:  # its start may take long on a full machine
                time.sleep(0.05)
            return proc

        for child, states in (("while True: pass", {"busy", "starved"}), ("import time; time.sleep(60)", {"blocked", "starved"})):
            with tempfile.TemporaryDirectory() as temp, mock.patch.dict(os.environ, {"TMP": temp}), \
                    mock.patch.object(M, "ROOT", Path(temp)), mock.patch.object(M.tsdb, "main_root", return_value=Path(temp)), \
                    mock.patch.object(M.tsdb, "unpacked_exe", return_value=Path("x")), \
                    mock.patch.object(M.activebuilds, "active", lambda what: contextlib.nullcontext(1)), \
                    mock.patch.object(M.subprocess, "Popen", lambda cmd, **kw: start(temp, child, cmd, kw)):
                outcome, detail, tests = M.run_tests("f", 2)
                pid = int((Path(temp) / "child").read_text())
                self.assertEqual((outcome, tests["ran"]), ("timeout", ["A"]))
                self.assertEqual(tests["hang"]["in_flight"], [{"shard": 1, "count": 2, "first": "A", "last": "B", "now": "B"}])
                self.assertIn(tests["hang"]["state"], states, detail)
                self.assertEqual(tests["hang"]["stderr"], "odd")
                self.assertIn("no result after 2s; in flight: shard 1 [2 tests, A to B; in B]", detail)
                self.assertIsNone(M.activebuilds.created(pid))  # the child too
                self.assertEqual(list((Path(temp) / "ts2difftest").iterdir()), [])

    @unittest.skipUnless(os.name == "nt", "a running exe is locked on Windows only")
    def test_a_runner_left_behind_is_killed_by_its_file(self):
        with tempfile.TemporaryDirectory() as temp:
            exe = Path(temp).resolve() / "difftest.exe"
            M.shutil.copy(Path(os.environ["SystemRoot"]) / "System32/ping.exe", exe)
            self.assertTrue(M.wait_unlocked(exe, 0))
            other = subprocess.Popen(["ping", "-n", "60", "127.0.0.1"], stdout=subprocess.DEVNULL)
            left = subprocess.Popen([str(exe), "-n", "60", "127.0.0.1"], stdout=subprocess.DEVNULL)
            try:
                out = io.StringIO()
                with redirect_stdout(out):
                    self.assertTrue(M.wait_unlocked(exe, 0.3))
                self.assertIn(f"pid {left.pid} ", out.getvalue())
                self.assertIsNotNone(left.wait(5))
                self.assertIsNone(other.poll())
            finally:
                for proc in (other, left):
                    proc.kill()
                    proc.wait()
            self.assertTrue(M.wait_unlocked(Path(temp) / "none.exe", 0))


if __name__ == "__main__":
    unittest.main()
