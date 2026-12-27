#!/usr/bin/env python3
"""Tests for tools/origcalls.py (the rules for calling original functions from src/).

Run: .venv/Scripts/python -I tools/tests/test_origcalls.py
"""
import os
import sys
import unittest
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import origcalls as O           # noqa: E402

FUNCS = {"0x100": {"size": 50}, "0x200": {"size": 9}, "0x300": {"size": 7}, "0x400": {"size": 7}}
LIBRARY = {"0x300"}


def entry(rva, src, calls=None, status="verified"):
    e = {"rva": rva, "name": "F" + rva, "status": status, "src": src}
    if calls is not None:
        e["original_calls"] = calls
    return ("G.jsonl", e)


def run(text, entries, path="src/a.cpp", shared_vf=()):
    return O.check(O.scan({path: text}), entries, FUNCS, LIBRARY, shared_vf=set(shared_vf))


class OrigCalls(unittest.TestCase):
    def test_nested_template_argument_and_literal(self):
        text = "OriginalFunction<int(__thiscall *)(std::vector<std::pair<int, int>> *, int), 0x200>()(p, 1);"
        self.assertEqual(O.uses(text), [(1, "0x200")])

    def test_old_form_is_not_a_literal(self):
        self.assertEqual(O.uses("OriginalFunction<void (*)()>(0x200)();"), [(1, None)])

    def test_multiline_arguments(self):
        self.assertEqual(O.uses("OriginalFunction<void (__thiscall *)(void *, int),\n  0x200>()(p, 1);"), [(1, "0x200")])

    def test_address_form_is_extracted(self):
        self.assertEqual(O.uses("auto p = OriginalAddress<void (*)(), 0x200>();"), [(1, "0x200")])

    def test_declared_call_passes(self):
        p, w = run("OriginalFunction<void (*)(), 0x200>()();", [entry("0x100", "src/a.cpp", ["0x200"])])
        self.assertEqual((p, w), ([], []))

    def test_undeclared_call(self):
        p, _ = run("OriginalFunction<void (*)(), 0x200>()();", [entry("0x100", "src/a.cpp")])
        self.assertTrue(any("not declared" in x for x in p))

    def test_declared_in_another_file_does_not_count(self):
        p, _ = run("OriginalFunction<void (*)(), 0x200>()();", [entry("0x100", "src/b.cpp", ["0x200"])])
        self.assertTrue(any("not declared" in x for x in p))

    def test_stale_declaration(self):
        p, _ = run("int x;", [entry("0x100", "src/a.cpp", ["0x200"])])
        self.assertTrue(any("never calls it" in x for x in p))

    def test_non_literal_rva(self):
        p, _ = run("OriginalFunction<void (*)(), kSomething>()();", [])
        self.assertTrue(any("hex literal" in x for x in p))

    def test_not_a_function_start(self):
        p, _ = run("OriginalFunction<void (*)(), 0x999>()();", [entry("0x100", "src/a.cpp", ["0x999"])])
        self.assertTrue(any("not a function start" in x for x in p))

    def test_library_callee(self):
        p, _ = run("OriginalFunction<void (*)(), 0x300>()();", [entry("0x100", "src/a.cpp", ["0x300"])])
        self.assertTrue(any("library code" in x for x in p))

    def test_wrapping_own_original(self):
        p, _ = run("OriginalFunction<void (*)(), 0x100>()();", [entry("0x100", "src/a.cpp", ["0x100"])])
        self.assertTrue(any("own original" in x for x in p))
        self.assertTrue(any("implemented in this file" in x for x in p))

    def test_callee_replaced_elsewhere_warns(self):
        p, w = run("OriginalFunction<void (*)(), 0x400>()();",
                   [entry("0x100", "src/a.cpp", ["0x400"]), entry("0x400", "src/b.cpp")])
        self.assertEqual(p, [])
        self.assertTrue(any("switch to it" in x for x in w))

    def test_stale_declaration_listing(self):
        entries = [entry("0x100", "src/a.cpp", ["0x400", "0x200"]), entry("0x400", "src/b.cpp"),
                   entry("0x200", "src/c.cpp", status="mapped")]
        lines = O.stale_lines(entries, shared_vf=set())
        self.assertEqual(len(lines), 1)
        self.assertIn("0x400", lines[0])
        self.assertEqual(O.stale_lines([entry("0x100", "src/a.cpp", ["0x100"])], shared_vf=set()), [])  # own rva is not "stale"

    def test_folded_shared_vf_is_not_stale_for_unrelated_caller(self):
        entries = [entry("0x100", "src/a.cpp", ["0x400"]), entry("0x400", "src/b.cpp")]
        self.assertEqual(O.stale_lines(entries, shared_vf={"0x400"}), [])
        p, w = run("OriginalFunction<void (*)(), 0x400>()();", entries, shared_vf={"0x400"})
        self.assertEqual((p, w), ([], []))
        # Same-file wrapping of a folded body is still rejected.
        p2, _ = run("OriginalFunction<void (*)(), 0x400>()();",
                    [entry("0x100", "src/b.cpp", ["0x400"]), entry("0x400", "src/b.cpp")],
                    path="src/b.cpp", shared_vf={"0x400"})
        self.assertTrue(any("implemented in this file" in x for x in p2))

    def test_mapped_callee_is_fine(self):
        p, w = run("OriginalFunction<void (*)(), 0x400>()();",
                   [entry("0x100", "src/a.cpp", ["0x400"]), entry("0x400", "src/a.cpp", status="mapped")])
        self.assertEqual((p, w), ([], []))

    def test_thunk_normalization_preserves_stale_original_for_ours(self):
        # Thunk 0x404 -> 0x400 where 0x400 is already ours (verified/reimplemented/replaced).
        funcs = {**FUNCS, "0x404": {"size": 5}}
        thunks = {"0x404": "0x400"}
        for st in ("verified", "reimplemented", "replaced"):
            entries = [entry("0x100", "src/a.cpp", ["0x404"]), entry("0x400", "src/b.cpp", status=st)]
            lines = O.stale_lines(entries, shared_vf=set(), funcs=funcs, thunk_map=thunks)
            self.assertEqual(len(lines), 1, st)
            self.assertIn("0x404", lines[0])
            self.assertIn("thunk -> 0x400", lines[0])
            self.assertIn(st, lines[0])
            p, w = O.check(O.scan({"src/a.cpp": "OriginalFunction<void (*)(), 0x404>()();"}),
                           entries, funcs, LIBRARY, shared_vf=set(), thunk_map=thunks)
            self.assertEqual(p, [], st)
            self.assertTrue(any("thunk -> 0x400" in x and "switch to it" in x for x in w), (st, w))
        # Wrapping own original via thunk is still a hard problem.
        same_entries = [entry("0x100", "src/b.cpp", ["0x404"]), entry("0x400", "src/b.cpp", status="verified")]
        p2, _ = O.check(O.scan({"src/b.cpp": "OriginalFunction<void (*)(), 0x404>()();"}),
                        same_entries, funcs, LIBRARY, shared_vf=set(), thunk_map=thunks)
        self.assertTrue(any("thunk -> 0x400" in x and "implemented in this file" in x for x in p2), p2)


class NewDependencyGate(unittest.TestCase):
    def setUp(self):
        self.funcs = {
            "0x1000": {"size": 200, "name": "cTSWinFoo::Update"},
            "0x2000": {"size": 120, "name": "cTSWinFoo::SmallHelper"},
            "0x2004": {"size": 3, "name": "cTSWinFoo::TinyHelper"},         # < 5 B ordinary helper
            "0x2010": {"size": 650, "name": "cTSWinFoo::BigHelper"},        # > 400 B same subsystem
            "0x2020": {"size": 80, "name": "cTSLot::CrossSubHelper"},       # cross subsystem
            "0x2030": {"size": 40, "name": "std::vector<int>::push_back"},  # STL hint only (NOT library-matched!)
            "0x2040": {"size": 50, "name": "lib_matched_fn"},               # established library match
            "0x2050": {"size": 30, "name": "shared_vf_42"},                 # folded shared_vf
            "0x2060": {"size": 60, "name": "XBreakStub"},                   # approved replaced contract
            "0x2070": {"size": 90, "name": "cTSWinFoo::CycleTarget"},       # cycle waiver target
            "0x2080": {"size": 60, "name": "FUN_unknown_sub"},              # uncertain subsystem ("other" + guess)
            "0x2084": {"size": 60, "name": "FUN_missing_sub"},              # missing from subsystems.jsonl
            "0x2090": {"size": 5, "name": "thunk_to_big"},                  # thunk -> 0x2010 (650 B)
            "0x2094": {"size": 5, "name": "thunk_to_small"},                # thunk -> 0x2000 (120 B)
            "0x2098": {"size": 5, "name": "thunk_to_verified"},             # thunk -> 0x20a0 (verified)
            "0x20a0": {"size": 40, "name": "cTSWinFoo::AlreadyOurs"},
        }
        self.subsystems = {
            "0x1000": {"rva": "0x1000", "subsystem": "ui-game", "basis": "vtable:cTSWinFoo"},
            "0x2000": {"rva": "0x2000", "subsystem": "ui-game", "basis": "vtable:cTSWinFoo"},
            "0x2004": {"rva": "0x2004", "subsystem": "ui-game", "basis": "vtable:cTSWinFoo"},
            "0x2010": {"rva": "0x2010", "subsystem": "ui-game", "basis": "vtable:cTSWinFoo"},
            "0x2020": {"rva": "0x2020", "subsystem": "world-lot", "basis": "vtable:cTSLot"},
            "0x2030": {"rva": "0x2030", "subsystem": "ui-game", "basis": "stl-single-user"},
            "0x2070": {"rva": "0x2070", "subsystem": "ui-game", "basis": "vtable:cTSWinFoo"},
            "0x2080": {"rva": "0x2080", "subsystem": "other", "basis": "called-only-from", "guess": "ui-game"},
            "0x20a0": {"rva": "0x20a0", "subsystem": "ui-game", "basis": "vtable:cTSWinFoo"},
        }
        self.thunks = {
            "0x2090": "0x2010",
            "0x2094": "0x2000",
            "0x2098": "0x20a0",
        }

    def run_gate(self, branch_calls, base_calls=(), extra_entries=(), base_entries=(), **kw):
        src = "src/ui/cTSWinFoo.cpp"
        branch_text = "\n".join(f"OriginalFunction<void (*)(), {r}>()();" for r in branch_calls)
        base_text = "\n".join(f"OriginalFunction<void (*)(), {r}>()();" for r in base_calls)
        caller_entry = ("UiFoo.jsonl", {
            "rva": "0x1000", "name": "cTSWinFoo::Update", "status": "verified",
            "src": src, "original_calls": list(branch_calls),
            "notes": "waiver: cycle with 0x2070 (lane free-text should NEVER work)",
        })
        entries = [caller_entry, *extra_entries]
        defaults = dict(
            base_entries=list(base_entries),
            funcs=self.funcs,
            subsystems_map=self.subsystems,
            subsystem_groups={},
            library_rvas={"0x2040"},
            shared_vf={"0x2050"},
            contract_rvas=set(),
            cycle_waivers=[],
            thunk_map=self.thunks,
        )
        defaults.update(kw)
        return O.check_new_dependencies(O.scan({src: branch_text}), O.scan({src: base_text}), entries, **defaults)

    def test_blocks_new_small_same_subsystem_including_under_5_bytes(self):
        errs, warns, _ = self.run_gate(["0x2000", "0x2004"])
        self.assertEqual(len(errs), 2, errs)
        self.assertTrue(any("0x2000" in e and "120 B <= 400 B" in e for e in errs))
        self.assertTrue(any("0x2004" in e and "3 B <= 400 B" in e for e in errs))
        self.assertEqual(warns, [])

    def test_grandfathers_pre_existing_edges_by_per_file_count(self):
        errs, warns, adv = self.run_gate(["0x2000"], base_calls=["0x2000"])
        self.assertEqual((errs, warns), ([], []))
        self.assertTrue(any("grandfathered" in a for a in adv))
        # Replacing a pre-existing thunk edge with its canonical target also stays grandfathered.
        errs2, warns2, _ = self.run_gate(["0x2000"], base_calls=["0x2094"])
        self.assertEqual((errs2, warns2), ([], []))
        # M3: adding a 2nd call site to the same small helper inside an already-calling file is BLOCKED while 1st stays grandfathered!
        errs3, warns3, adv3 = self.run_gate(["0x2000", "0x2000"], base_calls=["0x2000"])
        self.assertEqual(len(errs3), 1, errs3)
        self.assertIn("src/ui/cTSWinFoo.cpp:2:", errs3[0])
        self.assertEqual(warns3, [])
        self.assertEqual(len([a for a in adv3 if "grandfathered" in a]), 1, adv3)
        # Same across thunk + canonical target: base has 1 thunk call (0x2094->0x2000), branch has 0x2094 + 0x2000 -> 1 grandfathered, 1 blocked!
        errs4, warns4, adv4 = self.run_gate(["0x2094", "0x2000"], base_calls=["0x2094"])
        self.assertEqual(len(errs4), 1, errs4)
        self.assertEqual(len([a for a in adv4 if "grandfathered" in a]), 1, adv4)

    def test_exemptions_and_no_self_exempt_for_branch_replaced_or_stl_hints(self):
        # M2: branch-authored `status: "replaced"` row (NOT at merge base and NOT in approved contracts) MUST BE BLOCKED!
        self.subsystems["0x2060"] = {"rva": "0x2060", "subsystem": "ui-game", "basis": "vtable:cTSWinFoo"}
        replaced_entry = ("XBreak.jsonl", {"rva": "0x2060", "name": "XBreakStub", "status": "replaced", "src": "src/app/X.cpp"})
        errs_branch_rep, _, _ = self.run_gate(["0x2060"], extra_entries=[replaced_entry])
        self.assertEqual(len(errs_branch_rep), 1, errs_branch_rep)
        self.assertIn("0x2060", errs_branch_rep[0])
        # Merge-base `status: "replaced"` row + established library match + shared_vf -> EXEMPT (0 errors).
        errs, warns, adv = self.run_gate(["0x2040", "0x2050", "0x2060"], base_entries=[replaced_entry])
        self.assertEqual((errs, warns), ([], []))
        self.assertEqual(len(adv), 3)
        # Merge-base approved contract RVA (even before status row is marked replaced) -> EXEMPT.
        errs_c, warns_c, _ = self.run_gate(["0x2060"], contract_rvas={"0x2060"})
        self.assertEqual((errs_c, warns_c), ([], []))
        # Mere STL hint (`stl-single-user` / std::vector name, NOT in library-matches/crt-equivalents) -> BLOCKED!
        errs_stl, _, _ = self.run_gate(["0x2030"])
        self.assertEqual(len(errs_stl), 1)
        self.assertIn("0x2030", errs_stl[0])

    def test_branch_row_names_and_stems_cannot_spoof_subsystem(self):
        # S4: caller RVA 0x1099 not in merge-base subsystems.jsonl; branch tries to name row `cTSAudioFake::Update`
        # in `AudioFake.jsonl` (not in merge-base subsystem-groups.jsonl). Must NOT resolve to `audio`!
        src = "src/ui/cSpoof.cpp"
        branch_entry = ("AudioFake.jsonl", {
            "rva": "0x1099", "name": "cTSAudioFake::Update", "status": "mapped",
            "src": src, "original_calls": ["0x2000"],
        })
        errs, warns, adv = O.check_new_dependencies(
            O.scan({src: "OriginalFunction<void (*)(), 0x2000>()();"}),
            {},
            [branch_entry],
            base_entries=[],
            funcs={**self.funcs, "0x1099": {"size": 80, "name": "FUN_1099"}},
            subsystems_map=self.subsystems,
            subsystem_groups={},
            library_rvas=set(),
            shared_vf=set(),
            contract_rvas=set(),
            cycle_waivers=[],
            thunk_map=self.thunks,
        )
        # Uncertain caller -> warning (NOT silently downgraded to cross-subsystem advisory!).
        self.assertEqual(errs, [])
        self.assertEqual(len(warns), 1, warns)
        self.assertIn("missing/uncertain subsystem", warns[0])
        self.assertFalse(any("cross-subsystem" in a for a in adv), adv)

    def test_loaders_require_explicit_ref_or_root(self):
        # S5: callers cannot accidentally fall back to working-tree authority.
        for fn in (O.load_cycle_waivers, O.load_subsystems_map, O.load_subsystem_groups, O.approved_contract_rvas):
            with self.assertRaises(ValueError, msg=fn.__name__):
                fn()

    def test_thunk_unavailable_warns_and_stale_skips_loading_functions(self):
        # S6: emit explicit warning when thunk-following is unavailable, and skip loading shared_functions in stale_declarations.
        with mock.patch.object(O._THUNK_FOLLOWER, "is_available", return_value=False), \
                mock.patch.object(O._THUNK_FOLLOWER, "unavailable_reason",
                                  return_value="unpacked image unavailable; thunk normalization inactive"), \
                mock.patch.object(O.tsdb, "shared_functions",
                                  side_effect=AssertionError("should not load shared_functions when thunking unavailable")):
            entries = [entry("0x1000", "src/a.cpp", ["0x2000"]), entry("0x3000", "src/b.cpp", status="verified")]
            self.assertEqual(O.stale_declarations(entries, shared_vf=set()), [])
            errs, warns, _ = self.run_gate(["0x2010"], thunk_map=None)
            self.assertEqual(errs, [])
            self.assertTrue(any("thunk-following note:" in w and "unpacked image unavailable" in w for w in warns), warns)

    def test_cycle_waiver_structured_only_never_free_text(self):
        # Free-text note in status row is ignored -> BLOCKED!
        errs, _, _ = self.run_gate(["0x2070"])
        self.assertEqual(len(errs), 1)
        # Incomplete structured waiver (missing decision / follow_up) is ignored -> BLOCKED!
        bad_waivers = O.parse_cycle_waivers('{"caller_file":"src/ui/cTSWinFoo.cpp","canonical_callee_rva":"0x2070","reason":"cycle"}\n')
        self.assertEqual(bad_waivers, [])
        # Complete structured waiver -> EXEMPT!
        good_waivers = O.parse_cycle_waivers(
            '{"caller_file":"src/ui/cTSWinFoo.cpp","canonical_callee_rva":"0x2070",'
            '"reason":"mutual recursion","follow_up":"lane-261222a","decision":"2026-12-21"}\n'
        )
        errs_ok, warns_ok, adv_ok = self.run_gate(["0x2070"], cycle_waivers=good_waivers)
        self.assertEqual((errs_ok, warns_ok), ([], []))
        self.assertTrue(any("cycle waiver" in a for a in adv_ok))

    def test_thunk_normalization_before_size_classification(self):
        # 5-byte thunk 0x2090 -> 650 B body 0x2010: normalized to 650 B (> 400 B) -> advisory, NOT blocked!
        errs, warns, adv = self.run_gate(["0x2090"])
        self.assertEqual((errs, warns), ([], []))
        self.assertTrue(any("thunk -> 0x2010" in a and "650 B" in a for a in adv))
        # 5-byte thunk 0x2094 -> 120 B body 0x2000: normalized to 120 B same-subsystem -> BLOCKED!
        errs2, _, _ = self.run_gate(["0x2094"])
        self.assertEqual(len(errs2), 1)
        self.assertIn("thunk -> 0x2000", errs2[0])
        # Thunk to already-verified 0x20a0: NOT misclassified as open unowned; stale_lines still catches it!
        ours_entry = ("UiFoo.jsonl", {"rva": "0x20a0", "name": "cTSWinFoo::AlreadyOurs", "status": "verified", "src": "src/ui/Other.cpp"})
        errs3, warns3, _ = self.run_gate(["0x2098"], extra_entries=[ours_entry])
        self.assertEqual((errs3, warns3), ([], []))

    def test_uncertain_and_missing_subsystem_warns_with_evidence(self):
        errs, warns, _ = self.run_gate(["0x2080", "0x2084"])
        self.assertEqual(errs, [])
        self.assertEqual(len(warns), 2, warns)
        self.assertTrue(any("0x2080" in w and "guess='ui-game'" in w for w in warns), warns)
        self.assertTrue(any("0x2084" in w and "missing from db/subsystems.jsonl" in w for w in warns), warns)

    def test_large_same_subsystem_and_cross_subsystem_are_advisory(self):
        errs, warns, adv = self.run_gate(["0x2010", "0x2020"])
        self.assertEqual((errs, warns), ([], []))
        self.assertTrue(any("0x2010" in a and "> 400 B" in a for a in adv), adv)
        self.assertTrue(any("0x2020" in a and "cross-subsystem" in a for a in adv), adv)


if __name__ == "__main__":
    unittest.main(verbosity=2)
