#!/usr/bin/env python3
"""Tests for tools/mutant_audit.py (the ledger line of a merge's mutants; mergelane.sh's use of it: test_mergelane.py).

Run: tools/py -I tools/tests/test_mutant_audit.py
"""
import contextlib
import hashlib
import io
import json
import os
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import mutant_audit as M  # noqa: E402


def mutant(mid, outcome, killed_by=None, **more):
    return {"id": mid, "file": "src/a.cpp", "name": f"m{mid}", "edits": [["x", "y"]], "filter": "Foo", "outcome": outcome,
            "killed_by": killed_by, "site": "s", "set": "k", **more}


class Fixture(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.manifest = self.root / "m.json"
        self.manifest.write_text("[]")
        self.out = self.root / "audit.jsonl"

    def stamp(self, name, **data):
        build = self.root / name / "build"
        build.mkdir(parents=True)
        (build / ".mutate-stamp.json").write_text(json.dumps({"version": 4, **data}))
        return str(self.root / name)

    def run_of(self, mutants, manifest_sha1=None):
        return {"version": 4, "manifest_sha1": manifest_sha1 or hashlib.sha1(b"[]").hexdigest(), "mutants": mutants}


class Audit(Fixture):
    def append(self, *args):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            self.assertEqual(M.main(["append", "--out", str(self.out), "--merge", "abc", "--branch", "t3/x", *args]), 0)
        return json.loads(self.out.read_text(encoding="utf-8").splitlines()[-1]), out.getvalue(), err.getvalue()

    def test_digests(self):
        def digest(*args):
            with contextlib.redirect_stdout(io.StringIO()) as out, contextlib.redirect_stderr(io.StringIO()):
                M.main(["digest", *args])
            return out.getvalue()

        same = digest("--manifest", str(self.manifest), "--filter", "Foo, Bar")
        self.assertEqual(same, digest("--manifest", str(self.manifest), "--filter", "Bar,Foo"))
        self.assertNotEqual(same, digest("--manifest", str(self.manifest), "--filter", "Bar"))
        self.manifest.write_text("[ ]")
        self.assertNotEqual(same, digest("--manifest", str(self.manifest), "--filter", "Foo,Bar"))
        self.assertEqual(digest(), digest("--filter", "auto"))
        self.assertIn("manifest-sha none", digest())
        self.assertIn("manifest-sha unreadable", digest("--manifest", str(self.root / "gone.json")))

    def test_the_newest_run_of_the_list(self):
        ran = self.stamp("v", runs=[self.run_of([mutant("1", "survived")]),
                                    self.run_of([mutant("1", "killed", "Foo_A"), mutant("2", "timeout", "(timeout)"),
                                                 mutant("3", "no_test_named"), mutant("4", "survived")]),
                                    self.run_of([mutant("9", "killed", "Foo_B")], "another list")])
        row, said, err = self.append("--manifest", str(self.manifest), "--filter", "Foo", "--ran-in", ran)
        mine = row["coordinator"]
        self.assertEqual(mine["counts"], {"killed": 1, "timeout": 1, "no_test_named": 1, "survived": 1})
        self.assertEqual([(m["id"], m["outcome"]) for m in mine["mutants"]],
                         [("1", "killed"), ("2", "timeout"), ("3", "no_test_named"), ("4", "survived")])
        self.assertEqual(mine["mutants"][0], {"id": "1", "file": "src/a.cpp", "name": "m1", "edits": [["x", "y"]],
                                              "filter": "Foo", "outcome": "killed", "killed_by": "Foo_A"})
        self.assertEqual((row["merge"], row["branch"], row["rc"], mine["filter"]), ("abc", "t3/x", 0, "Foo"))
        self.assertIsNone(row["lane"])
        self.assertIn("1 timeout", said)
        self.assertEqual(err, "")

    def test_the_lane_s_dispositions(self):
        wt = self.stamp("lane", runs=[self.run_of([mutant("1", "killed", "Foo_A"), mutant("2", "survived")])],
                        plans=[{"revision": 1, "manifests": ["m.json"], "manifest_sha1": "d",
                                "mutants": [mutant("1", None), mutant("2", None)]}],
                        reconciled=[{"file": "src/a.cpp", "id": "2", "name": "m2", "disposition": "ub_only", "plans": 1,
                                     "reason": "reads past the array only", "time": "t", "match_state": "unique"}])
        row, said, _ = self.append("--lane", wt)
        self.assertIsNone(row["coordinator"])
        self.assertEqual(row["lane"]["dispositions"], [{
            "id": "2", "file": "src/a.cpp", "name": "m2", "edits": [["x", "y"]], "filter": "Foo", "outcome": "survived",
            "killed_by": None, "time": "t", "disposition": "ub_only", "reason": "reads past the array only"}])
        self.assertEqual(row["lane"]["counts"], {"killed": 1})
        self.assertEqual(row["lane"]["manifests"], ["m.json"])
        self.assertIn("1 disposition(s)", said)

    def test_what_is_missing_is_said_and_never_fatal(self):
        row, _, err = self.append("--manifest", str(self.manifest), "--ran-in", str(self.root / "gone"))
        self.assertIn("no run of", row["missing"][0])
        self.assertEqual(row["coordinator"]["manifest_sha1"], hashlib.sha1(b"[]").hexdigest())
        self.assertIn("no run of", err)
        (self.root / "bad/build").mkdir(parents=True)
        (self.root / "bad/build/.mutate-stamp.json").write_text("{")
        row, _, _ = self.append("--lane", str(self.root / "bad"), "--manifest", str(self.root / "gone.json"))
        self.assertEqual(len(row["missing"]), 2)
        self.assertEqual(len(self.out.read_text().splitlines()), 2)  # appended, one line each

    def test_long_edits_are_cut(self):
        self.assertEqual(len(M.compact({"edits": [["a" * 5000, "b"]]})["edits"][0][0]), M.EDIT_MAX + 3)


class Sweep(Fixture):
    def sweep(self, root, *more):
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()) as err:
            rc = M.main(["sweep", "--out", str(self.out), "--manifest", str(self.manifest), "--ran-in", root, *more])
        rows = [json.loads(line) for line in self.out.read_text(encoding="utf-8").splitlines()] if self.out.exists() else []
        return rc, rows, err.getvalue()

    def test_the_run_is_kept_whole(self):
        run = {**self.run_of([mutant("1", "killed", "Foo_A", edits=[["x" * 900, "y"]]), mutant("2", "survived")]),
               "files": {"src/a.cpp": "s"}, "filters": ["Foo"], "forced": False, "killed": 1, "survived": 1, "invalid": 0,
               "total": 2, "time": "2026-12-24T10:00:00Z", "log": "x.run"}
        root = self.stamp("w", runs=[self.run_of([]), run, self.run_of([], "other list")])
        rc, rows, _ = self.sweep(root)
        self.assertEqual((rc, rows), (0, [{k: v for k, v in run.items() if k not in ("version", "log")}]))
        self.assertEqual(sorted(rows[0]), sorted(M.SWEEP_KEYS))

    def outcomes(self, *mutants):
        run = {**self.run_of([mutant(str(n), *m) for n, m in enumerate(mutants)]), "time": "2026-12-24T10:00:00Z"}
        shutil.rmtree(self.root / "o", ignore_errors=True)
        return self.stamp("o", runs=[run])

    def test_crashes_and_timeouts_alone_are_too_few_kills(self):
        ordinary, crash, hang = ("killed", "Foo_A"), ("killed", "Foo_A (runner died)"), ("timeout", "hung after Foo_A")
        for mutants, args, want in (([ordinary] * 4, (), 0), ([crash] * 4, (), 3), ([hang], (), 3), ([crash], (), 3),
                                    ([ordinary, crash], (), 3), ([ordinary] * 4 + [crash], (), 0),
                                    ([ordinary] * 3 + [crash] * 2, (), 3), ([ordinary] * 5 + [crash] * 2, (), 3),
                                    ([ordinary] * 6 + [crash, hang], (), 0), ([ordinary, crash], ("--minimum", "1"), 0),
                                    ([ordinary] * 4, ("--minimum", "5"), 3), ([crash], ("--minimum", "0"), 0)):
            self.out.unlink(missing_ok=True)
            rc, rows, err = self.sweep(self.outcomes(*mutants), *args)
            self.assertEqual((rc, len(rows)), (want, 1), (mutants, args, err))  # recorded either way
            self.assertEqual("killed by a failed comparison" in err, want == 3)

    def test_no_run_of_this_list_or_an_earlier_one_is_a_failure(self):
        old = {**self.run_of([mutant("1", "killed")]), "time": "1970-01-01T00:01:40Z"}
        root = self.stamp("w", runs=[old])
        self.assertEqual(self.sweep(root, "--since", "100")[0], 0)
        rc, rows, err = self.sweep(root, "--since", "101")
        self.assertEqual((rc, len(rows)), (1, 1))
        self.assertIn("since this one began", err)
        self.assertEqual(self.sweep(self.stamp("v", runs=[self.run_of([], "other list")]))[0], 1)
        self.assertEqual(self.sweep(str(self.root / "nowhere"))[0], 1)


class LaneTime(Fixture):
    """Every run of every mutant counts in a lane's mutation time, hand-written and generated ones alike."""

    def lane_of(self, *runs, **data):
        wt = self.stamp("lane", runs=[self.run_of(list(ms)) for ms in runs],
                        plans=[{"revision": 1, "mutants": [mutant("1", None), mutant("h1", None)]}], **data)
        with contextlib.redirect_stdout(io.StringIO()) as out:
            M.main(["append", "--out", str(self.out), "--merge", "abc", "--branch", "t3/x", "--lane", wt])
        return json.loads(self.out.read_text()), out.getvalue()

    GEN = {"label": "gen-bound-L3", "mode": "schemata"}

    def test_every_run_is_summed(self):
        row, said = self.lane_of(
            [mutant("1", "survived", build_s=2.0, test_s=10.0, **self.GEN), mutant("h1", "survived", build_s=20.0, test_s=5.0)],
            [mutant("1", "killed", "T", build_s=1.0, test_s=4.0, **self.GEN)],
            [mutant("h1", "killed", "T", build_s=18.0, test_s=3.0), mutant("h2", "killed", "T", build_s=18.0, test_s=1.0)])
        self.assertEqual(row["lane"]["time"], {"total_s": 82.0, "generated_s": 17.0, "hand_s": 65.0, "mutants": 3, "runs": 5})
        got = {m["id"]: m for m in row["lane"]["mutants"]}
        self.assertEqual((got["1"]["runs"], got["1"]["spent_s"], got["1"]["test_s"]), (2, 17.0, 4.0))  # and its last run as before
        self.assertEqual((got["h1"]["runs"], got["h1"]["spent_s"]), (2, 46.0))
        self.assertIn("82s of mutation runs", said)
        self.assertEqual(M.time_report([row, row]), ["mutation time of 1 lane(s): 82s (17s generated, 65s hand-written) for 3 mutants, "
                                                     "5 results"])

    def test_a_lane_of_hand_written_mutants_only(self):
        row, _ = self.lane_of([mutant("h1", "killed", "T", build_s=40.0, test_s=50.0)])
        self.assertNotIn("screen", row["lane"])
        self.assertEqual(row["lane"]["time"], {"total_s": 90.0, "generated_s": 0, "hand_s": 90.0, "mutants": 1, "runs": 1})

    def test_a_crosscheck_and_a_partial_run_count(self):
        row, _ = self.lane_of([mutant("1", "killed", "T", build_s=1.0, test_s=2.0, crosscheck={"outcome": "killed", "build_s": 18.0,
                                                                                              "test_s": 3.0}, **self.GEN)])
        self.assertEqual(row["lane"]["time"]["generated_s"], 24.0)
        costs = M.spent({"runs": [{"partial": True, "mutants": [mutant("1", "killed", "T", build_s=1.0, test_s=2.0)]},
                                  {"mutants": [mutant("1", "invalid")]}, {}]})
        self.assertEqual(M.lane_time(costs), {"total_s": 3.0, "generated_s": 0, "hand_s": 3.0, "mutants": 1, "runs": 2})
        self.assertIsNone(M.lane_time(M.spent({})))

    def test_what_a_timeout_says_is_kept(self):
        more = {"timeout_retries": [{"jobs": 4, "outcome": "timeout"}], "hang": {"state": "blocked"}}
        self.assertEqual({k: M.compact(mutant("1", "timeout", **more))[k] for k in more}, more)


class Screen(Fixture):
    POLICIES = ("four_then_expand_init", "eight_then_expand_init", "tiers_init", "tiers_then_expand_init")

    def labelled(self, mid, history, first=(), body="f", operator="bound", **more):
        """A mutant whose first round is in the policies `first`."""
        return {"file": "src/a.cpp", "id": mid, "operator": operator, "body": {"qual": body, "lines": [1, 9]},
                "screen_labels": {p: p in first for p in self.POLICIES}, "history": list(history), "mode": "schemata", "build_s": 1.0,
                "test_s": 10.0, **more}

    def row(self, branch, *mutants):
        return {"merge": "x", "branch": branch, "lane": {"screen": {"seed": "s", "mutants": list(mutants)}}}

    def test_a_merge_keeps_labels_costs_and_the_history_of_each_mutant(self):
        extra = {"display": "a-gen-bound-L3", "operator": "bound", "subtype": "bound-cmp", "body": {"qual": "f", "lines": [1, 5]},
                 "screen_labels": {"tiers_init": True}, "mode": "schemata", "build_s": 0.0, "test_s": 2.5}
        label = {"operator": "bound", "body": {"qual": "f", "lines": [1, 5]}, "screen_labels": {"tiers_init": True}}
        wt = self.stamp("lane", runs=[self.run_of([mutant("1", "survived", **extra)]), self.run_of([mutant("1", "killed", "T", **extra)])],
                        plans=[{"revision": 1, "mutants": [mutant("1", None, **extra)]}],
                        screen={"seed": "s", "labels": {"src/a.cpp 1": label, "src/a.cpp 2": label}},
                        reconciled=[{"file": "src/a.cpp", "id": "2", "name": "m2", "disposition": "superseded", "plans": 1,
                                     "reason": "gone", "time": "t", "match_state": "absent"}])
        with contextlib.redirect_stdout(io.StringIO()):
            M.main(["append", "--out", str(self.out), "--merge", "abc", "--branch", "t3/x", "--lane", wt])
        got = json.loads(self.out.read_text())["lane"]
        self.assertEqual({k: got["mutants"][0][k] for k in extra}, extra)
        self.assertEqual(got["screen"], {"seed": "s", "mutants": [
            {"file": "src/a.cpp", "id": "1", **label, "history": ["survived", "killed"], "mode": "schemata", "build_s": 0.0,
             "test_s": 5.0},
            {"file": "src/a.cpp", "id": "2", **label, "history": [], "disposition": "superseded"}]})

    def test_unlabelled_hand_mutants_count_in_total_s(self):
        extra = {"operator": "bound", "body": {"qual": "f", "lines": [1, 5]}, "screen_labels": {"tiers_init": True},
                 "mode": "schemata", "build_s": 1.0, "test_s": 9.0}
        hand = {"mode": "classic", "build_s": 40.0, "test_s": 50.0}
        label = {"operator": "bound", "body": {"qual": "f", "lines": [1, 5]}, "screen_labels": {"tiers_init": True}}
        wt = self.stamp("lane2", runs=[self.run_of([mutant("1", "killed", "T", **extra), mutant("h1", "killed", "T", **hand)])],
                        plans=[{"revision": 1, "mutants": [mutant("1", None, **extra)]}],
                        screen={"seed": "s", "labels": {"src/a.cpp 1": label}})
        with contextlib.redirect_stdout(io.StringIO()):
            M.main(["append", "--out", str(self.out), "--merge", "abc", "--branch", "t3/h", "--lane", wt])
        row = json.loads(self.out.read_text())
        self.assertEqual(row["lane"]["screen"]["unlabelled_s"], 90.0)
        text = "\n".join(M.screen_report([row], []))
        self.assertIn("of 100s", text)

    def result(self, policy, *rows, ledger=()):
        lanes = M.screen_lanes(list(rows))
        return M.policy_result(lanes, M.gap_classes(lanes, list(ledger))[0], policy)

    def test_expansion_finds_what_the_plain_tiers_miss(self):
        tiers = ("tiers_init", "tiers_then_expand_init")
        row = self.row("a", self.labelled("1", ["timeout"], tiers), self.labelled("2", ["survived", "killed"]),
                       self.labelled("3", ["killed"], tiers, body="g"), self.labelled("4", ["survived"], body="g"),
                       self.labelled("5", ["survived"], body="g", disposition="equivalent"))
        plain, grown = self.result("tiers_init", row), self.result("tiers_then_expand_init", row)
        self.assertEqual((plain["rows"], plain["classes"], plain["run"]), ((0, 2), (0, 2), 2))
        self.assertEqual((grown["rows"], grown["classes"], grown["run"]), ((1, 2), (1, 2), 3))  # a timeout expands f, not g
        self.assertEqual((plain["gross_s"], plain["net_s"], plain["equivalents"]), (30, 30, 1))
        self.assertEqual((grown["gross_s"], grown["net_s"], grown["total_s"]), (20, 15, 55))  # one more shared build

    def test_a_classic_mutant_saves_its_build_too(self):
        row = self.row("a", self.labelled("1", ["killed"], self.POLICIES), self.labelled("2", ["killed"], mode="classic", build_s=18.0))
        self.assertEqual(self.result("four_then_expand_init", row)["net_s"], 28)

    def test_ledger_rows_group_the_gaps(self):
        row = self.row("a", self.labelled("1", ["survived"], ("four_then_expand_init",)), self.labelled("2", ["survived"], body="g"))
        self.assertEqual(self.result("tiers_init", row)["classes"], (0, 2))
        got = self.result("four_then_expand_init", row, ledger=[{"mutants": ["1", "2"]}])
        self.assertEqual((got["classes"], got["rows"]), ((1, 1), (1, 2)))

    def test_the_report(self):
        rows = [self.row(name, self.labelled("1", ["survived", "killed"], self.POLICIES), self.labelled("2", ["killed"], body="g"))
                for name in ("a", "b", "b")] + [{"merge": "y", "branch": "none", "lane": None}, {"files": {}}]
        self.out.write_text("\n".join(map(json.dumps, rows)) + "\n")
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(M.main(["screen-report", "--audit", str(self.out), "--ledger", str(self.root / "none")]), 0)
        text = out.getvalue()
        self.assertIn("2 of 20 lanes, 4 labelled mutants run, 2 gap mutant(s) in 2 class(es) (0 from the defect ledger", text)
        self.assertIn("four_then_expand_init: runs 2 of 4; gap classes kept 2/2 (100%)", text)
        self.assertIn("without any one lane: 100% to 100%", text)
        self.assertIn("not enough for a decision yet", text)


if __name__ == "__main__":
    unittest.main()
