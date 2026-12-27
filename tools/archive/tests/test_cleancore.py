#!/usr/bin/env python3
"""Tests for tools/cleancore.py's file attribution: a source file's counts merged with its companion header's,
and which of the two each count is in (the file table's `[in X.h: ...]` note, --why's `(X.cpp: ...; X.h: ...)`).

Run: tools/py -I tools/archive/tests/test_cleancore.py
"""
import os
import contextlib
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path

_ARCHIVE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(_ARCHIVE))  # tools/
sys.path.insert(0, _ARCHIVE)
import cleancore as C  # noqa: E402

ZERO = {k: 0 for k in C.RAW + C.STRICT}
SHAPE = {
    "src/cp/CommandParser.cpp": {**ZERO, "file": "src/cp/CommandParser.cpp", "slot": 1},
    "src/cp/CommandParser.h": {**ZERO, "file": "src/cp/CommandParser.h", "vtstore": 2, "ph_uses": 3},
    "src/cp/Clean.cpp": {**ZERO, "file": "src/cp/Clean.cpp"},
    "src/cp/Clean.h": {**ZERO, "file": "src/cp/Clean.h"},
    "src/cp/OnlyHeader.cpp": {**ZERO, "file": "src/cp/OnlyHeader.cpp"},
    "src/cp/OnlyHeader.h": {**ZERO, "file": "src/cp/OnlyHeader.h", "offset": 4},
    "src/cp/Big.size.cpp": {**ZERO, "file": "src/cp/Big.size.cpp", "original": 1},
    "src/cp/Big.h": {**ZERO, "file": "src/cp/Big.h", "slot": 5},
    "src/cp/Lonely.cpp": {**ZERO, "file": "src/cp/Lonely.cpp", "offset": 1},
}


class Attribution(unittest.TestCase):
    def test_companion_header(self):
        self.assertEqual(C.companion_header("src/a/X.cpp"), "src/a/X.h")
        self.assertEqual(C.companion_header("src/a/X.size.cpp"), "src/a/X.h")
        self.assertIsNone(C.companion_header("src/a/X.h"))

    def test_merged_counts_unchanged(self):
        row = C.merged_row(SHAPE, "src/cp/CommandParser.cpp")
        self.assertEqual((row["slot"], row["vtstore"], row["ph_uses"]), (1, 2, 3))
        self.assertEqual(C.merged_row(SHAPE, "src/cp/Lonely.cpp")["offset"], 1)
        self.assertIsNone(C.merged_row(SHAPE, "src/cp/Missing.cpp"))
        self.assertEqual(C.merged_row(SHAPE, "src/cp/Big.size.cpp")["slot"], 5)

    def test_attribution_names_each_file(self):
        self.assertEqual(C.attribution(SHAPE, "src/cp/CommandParser.cpp", C.RAW),
                         "CommandParser.cpp: slot 1; CommandParser.h: vtstore 2")
        self.assertEqual(C.attribution(SHAPE, "src/cp/CommandParser.cpp", C.RAW + C.STRICT),
                         "CommandParser.cpp: slot 1; CommandParser.h: vtstore 2, ph_uses 3")
        self.assertEqual(C.attribution(SHAPE, "src/cp/OnlyHeader.cpp", C.RAW), "OnlyHeader.h: offset 4")
        self.assertEqual(C.attribution(SHAPE, "src/cp/Clean.cpp", C.RAW), "")
        self.assertEqual(C.attribution(SHAPE, "src/cp/Missing.cpp", C.RAW), "")

    def test_header_note(self):
        self.assertEqual(C.header_note(SHAPE, "src/cp/CommandParser.cpp", C.RAW), "  [in CommandParser.h: vtstore 2]")
        self.assertEqual(C.header_note(SHAPE, "src/cp/Big.size.cpp", C.RAW), "  [in Big.h: slot 5]")
        self.assertEqual(C.header_note(SHAPE, "src/cp/Lonely.cpp", C.RAW), "")
        self.assertEqual(C.header_note(SHAPE, "src/cp/Clean.cpp", C.RAW), "")
        self.assertEqual(C.header_note(SHAPE, "src/cp/CommandParser.h", C.RAW), "")

    def test_ea_own_rvas_excludes_library_and_third_party(self):
        funcs = {"0x1": {}, "0x2": {}, "0x3": {}, "0x4": {}}
        self.assertEqual(C.ea_own_rvas(funcs, {"0x2"}, {"0x3"}), {"0x1", "0x4"})


def f(name):
    return ("file", name)


def u(rva):
    return ("rva", rva)


class Bundles(unittest.TestCase):
    """c1 -> d1 (dirty D.cpp) -> d2 (dirty E.cpp); c2 -> c1; c3 -> o1 (unfinished) -> o2 (unfinished);
    c4 -> o2; c5 -> nf (verified, no source file); k is in the core."""
    CALLS = {"c1": ["d1", "k"], "d1": ["d2"], "d2": [], "c2": ["c1"], "c3": ["o1"], "o1": ["o2"], "o2": [],
             "c4": ["o2"], "c5": ["nf"], "nf": [], "k": []}
    SHAPE = {"D.cpp": {"slot": 1}, "D.h": {"slot": 2}, "E.cpp": {"slot": 1}, "C.cpp": {"slot": 0}}

    def setUp(self):
        self.src = {r: "C.cpp" for r in ("c1", "c2", "c3", "c4", "c5", "k")}
        self.src.update(d1="D.cpp", d2="E.cpp", nf="")
        self.own_clean = {"c1", "c2", "c3", "c4", "c5", "k"}
        self.core = {"k"}
        self.deps = lambda r: set(self.CALLS[r])
        self.model = C.BundleModel(self.SHAPE, ("slot",), self.core, self.own_clean, self.src, self.deps)

    def sig(self, r):
        return C.root_signature(r, self.core, self.own_clean, self.src, self.deps)

    def test_signature_goes_through_dirty_functions_and_stops_at_unfinished(self):
        self.assertEqual(self.sig("c2"), {f("D.cpp"), f("E.cpp")})
        self.assertEqual(self.sig("c3"), {u("o1")})
        self.assertEqual(self.sig("d2"), {f("E.cpp")})
        groups, hopeless = C.group_signatures(["c1", "c2", "c5"], self.core, self.own_clean, self.src, self.deps)
        self.assertEqual((list(groups.values()), hopeless), ([["c1", "c2"]], ["c5"]))

    def test_cleaning_a_file_is_re_evaluated_through_the_fixed_point(self):
        self.assertEqual(self.model.closure({f("D.cpp")}), set())  # d1 still calls dirty E.cpp
        self.assertEqual(self.model.closure({f("E.cpp")}), {"d2"})
        self.assertEqual(self.model.closure({f("D.cpp"), f("E.cpp")}), {"c1", "c2", "d1", "d2"})

    def test_confirmed_and_optimistic(self):
        self.assertEqual(self.model.closure({u("o1")}), set())
        self.assertEqual(self.model.closure({u("o1")}, optimistic=True), {"o1", "c3"})
        self.assertEqual(self.model.closure({u("o2")}), {"o2", "c4"})
        self.assertEqual(self.model.closure({u("o1"), u("o2")}), {"o1", "o2", "c3", "c4"})

    def test_subset_scoring_and_expansion(self):
        a, b, c = u("a"), u("b"), u("c")
        weights = {frozenset([a]): 10, frozenset([b]): 5, frozenset([a, b]): 100, frozenset([c]): 1}
        got = C.candidate_bundles(weights, 2)
        self.assertEqual(got[frozenset([a, b])], 115)  # its own bytes and both subsets'
        self.assertEqual(got[frozenset([a, c])], 11)   # c grown with a, the best one-item complement
        self.assertNotIn(frozenset([c]), got)
        self.assertEqual(C.candidate_bundles(weights, 1), {frozenset([a]): 10, frozenset([b]): 5, frozenset([c]): 1})

    def test_plan_reports_needs_and_counts_beneficiaries_only(self):
        groups, _ = C.group_signatures(["c3", "c4"], self.core, self.own_clean, self.src, self.deps)
        plan = C.plan_bundles(self.model, groups, lambda r: 10, 1, 5)
        self.assertEqual([sorted(b["items"]) for b in plan], [[u("o2")], [u("o1")]])
        self.assertEqual(plan[0]["confirmed"], {"c4"})
        self.assertEqual((plan[1]["confirmed"], plan[1]["optimistic"]), (set(), {"c3"}))
        self.assertEqual(plan[1]["needs"], {"o1": ["o2"]})
        self.assertEqual(C.plan_bundles(self.model, groups, lambda r: 10, 1, 0), [])
        # o1 is done but unconfirmed, and so is what calls it: the reason names it
        calls = dict(self.CALLS, o2=["x"], x=[])
        model = C.BundleModel(self.SHAPE, ("slot",), self.core, self.own_clean, self.src, lambda r: set(calls[r]))
        both, _ = C.group_signatures(["c3", "c4"], self.core, self.own_clean, self.src, lambda r: set(calls[r]))
        self.assertEqual(C.plan_bundles(model, both, lambda r: 10, 2, 5)[0]["needs"], {"o1": ["o2"], "o2": ["x"]})
        only = C.plan_bundles(self.model, groups, lambda r: 10, 1, 5, beneficiaries={"c3"})
        self.assertEqual([sorted(b["items"]) for b in only], [[u("o1")]])

    def test_plan_measure_and_exposure(self):
        groups, _ = C.group_signatures(["c3", "c4"], self.core, self.own_clean, self.src, self.deps)
        plan = C.plan_bundles(self.model, groups, lambda r: 10, 1, 5, measure=lambda rs: 7 * len(rs))
        self.assertEqual((plan[0]["confirmed_bytes"], plan[0]["exposed"]), (7, {"c4"}))
        self.assertEqual((plan[1]["confirmed_bytes"], plan[1]["optimistic_bytes"], plan[1]["exposed"]), (0, 7, {"c3"}))

    def test_campaign_rvas_use_the_guess_for_other(self):
        rows = [{"rva": "a", "subsystem": "ui"}, {"rva": "b", "subsystem": "other", "guess": "ui"},
                {"rva": "c", "subsystem": "other"}, {"rva": "d", "subsystem": "vm", "guess": "ui"}]
        self.assertEqual(C.campaign_rvas(rows, "ui"), {"a", "b"})
        self.assertEqual(C.campaign_rvas(rows, "other"), {"c"})

    def test_blocker_classes(self):
        self.assertEqual(C.blocker_class("a", {}, "X::y", {"a": "tree"}), "STL-likely")
        self.assertEqual(C.blocker_class("a", {}, "STL instantiation: vector assign", {}), "STL-likely")
        self.assertEqual(C.blocker_class("a", {}, "X::shared_vf_1", {}), "shared-folded")
        self.assertEqual(C.blocker_class("a", {"thunk": True}, "X::y", {}), "thunk")
        self.assertEqual(C.blocker_class("a", {"thunk": False}, "X::y", {}), "ordinary")


class Ledger(unittest.TestCase):
    ROWS = [{"rva": "a", "size": 659, "lane": "2", "outcome": "near-miss", "nearest_bytes": 665},
            {"rva": "b", "size": 10, "lane": "1", "outcome": "skipped-collision", "nearest_bytes": None},
            {"rva": "c", "size": 10, "lane": "1", "outcome": "ea-code"},
            {"rva": "d", "size": 10, "lane": "1", "outcome": "matched"},
            {"rva": "d", "size": 10, "lane": "2", "outcome": "near-miss", "nearest_bytes": 12},
            {"rva": "e", "size": 10, "lane": "2", "outcome": "near-miss", "nearest_bytes": None},
            {"rva": "e", "size": 10, "lane": "1", "outcome": "skipped-collision"}]

    def setUp(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "ledger.jsonl"
            path.write_text("".join(json.dumps(r) + "\n" for r in self.ROWS), encoding="utf-8")
            self.ledger = C.load_ledger(path)

    def test_tags(self):
        tags = {r: C.ledger_tag(row) for r, row in self.ledger.items()}
        self.assertEqual(tags["a"], "[STL-near-miss: probe 665 B vs 659 B, lane 2]")
        self.assertEqual(tags["b"], "[STL-collision: lane 1]")
        self.assertEqual(tags["c"], "[EA-code: lane 1]")
        self.assertEqual(tags["d"], "[STL-matched: lane 1]")  # a match outlasts a later near-miss
        self.assertEqual(tags["e"], "[STL-near-miss: lane 2]")  # else the latest lane
        self.assertEqual(C.load_ledger("no-such-ledger.jsonl"), {})

    def test_a_broken_line_is_skipped(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "ledger.jsonl"
            path.write_text(json.dumps(self.ROWS[0]) + '\n{"rva": \n{}\n', encoding="utf-8")
            with contextlib.redirect_stderr(io.StringIO()) as err:
                self.assertEqual(list(C.load_ledger(path)), ["a"])
        self.assertEqual(err.getvalue().count("skipped"), 2)

    def test_history_comes_before_the_guess(self):
        self.assertEqual(C.blocker_class("a", {}, "X::y", {"a": "tree"}, self.ledger), "STL-near-miss")
        self.assertEqual(C.blocker_class("c", {}, "X::shared_vf_1", {}, self.ledger), "EA-code")
        self.assertEqual(C.blocker_class("z", {}, "X::y", {"z": "tree"}, self.ledger), "STL-likely")
        self.assertEqual(C.blocker_note("b", self.ledger, {"b": "tree"}), "  [STL-collision: lane 1]")
        self.assertEqual(C.blocker_note("z", self.ledger, {"z": "tree"}), "  [STL-likely: tree]")
        self.assertEqual(C.blocker_note("z", self.ledger, {}), "")


if __name__ == "__main__":
    unittest.main()
