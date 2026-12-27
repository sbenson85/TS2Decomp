#!/usr/bin/env python3
"""Tests for the dead proofs (tools/callers.py --write-dead, db/dead.jsonl; docs/verification.md, "Recorded dead") on a
small synthetic image of no-ops: every reference is a listed call (Db.calls_by_db) or a relocated word.

Run: tools/py -I tools/tests/test_dead_proofs.py
"""
import contextlib
import io
import json
import os
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import callers as C  # noqa: E402
import tsdb          # noqa: E402

T, H, H2, A, B, S = 0x1000, 0x1040, 0x1080, 0x10c0, 0x1100, 0x1140  # target, two hooks, plain code, a start-up function
VT, DATA, CHUNK = 0x3000, 0x3100, 0x1f00  # a vtable, a data word, code outside every function (an EH funclet)


def make_image(relocs=None):
    """The two hooked functions run: a data table names them."""
    img = C.Image.__new__(C.Image)
    img.base, img.entry, img.exports = 0x10000000, 0x5000, []
    img.sections = [(".text", 0x1000, 0x1000, True, b"\x90" * 0x1000), (".rdata", 0x3000, 0x200, False, bytes(0x200))]
    img._relocs, img._branches = {H: [DATA + 0x10], H2: [DATA + 0x14], **(relocs or {})}, None
    return img


def make_db(calls=None, hooked=(H, H2), status=None, sizes=None, extra=()):
    """Functions of 16 bytes every 0x40; hooked ones have a verified entry unless `status` says otherwise."""
    db = C.Db.__new__(C.Db)
    db.funcs = {r: {"rva": hex(r), "size": (sizes or {}).get(r, 16), "name": f"F_{r:x}", "callees": []}
                for r in [*range(0x1000, 0x1400, 0x40), *extra]}
    db.starts = sorted(db.funcs)
    db.names, db.hooked = {}, set(hooked)
    db.hook_names = {h: f"H_{h:x}" for h in hooked}
    db.status = {h: {"rva": hex(h), "status": "verified"} for h in hooked}
    db.status.update(status or {})
    db.vtables = [(VT, VT + 0x10, "cThing")]
    db.calls_by_db = {k: set(v) for k, v in (calls or {}).items()}
    db.src_refs, db.host_refs, db.game_address_uses, db.bin_refs, db.object_uses = {}, {}, {}, {}, {}
    db.binary_note, db.hook_crcs, db.dead_proofs = None, set(), []
    db.vtable_uses = db._vtable_uses(False)
    return db


def through_callers(rva, trap, **extra):
    return {"rva": hex(rva), "name": f"F_{rva:x}", "status": "verified", "in_effect": "callers", "trap": trap,
            "callers_check": f"callers.py v{C.VERSION} 2026-12-25", **extra}


def prove(calls=None, relocs=None, rva=T, disposition=None, **db):
    return C.DeadProofs(C.Checker(make_image(relocs), make_db(calls, **db))).prove(rva, disposition)


class Case(unittest.TestCase):
    def refused(self, rule, *args, **kw):
        with self.assertRaises(C.Refused) as e:
            prove(*args, **kw)
        self.assertEqual(e.exception.args[0], rule)
        return e.exception.args[1]


class Accepted(Case):
    def test_called_by_a_hook(self):
        self.assertEqual(prove({T: [H]}), {"rva": "0x1000", "trap": "Hooks.H_1040=1", "check": C.check_version(),
                                           "hooks": ["H_1040"]})

    def test_every_hook_is_in_the_trap_sorted(self):
        row = prove({T: [H2, A], A: [H]})
        self.assertEqual((row["hooks"], row["trap"]), (["H_1040", "H_1080"], "Hooks.H_1040=1&Hooks.H_1080=1"))

    def test_a_chain_deeper_than_dead_follows(self):
        chain = [0x10c0 + 0x40 * i for i in range(8)]
        calls = {T: [chain[0]], chain[-1]: [H], **{a: [b] for a, b in zip(chain, chain[1:])}}
        self.assertFalse(C.Checker(make_image(), make_db(calls)).dead(T))  # DEAD_DEPTH
        self.assertEqual(prove(calls)["hooks"], ["H_1040"])

    def test_a_vtable_only_a_hook_stores(self):
        self.assertEqual(prove(relocs={T: [VT], VT: [H + 2]})["hooks"], ["H_1040"])

    def test_a_cycle_entered_only_from_a_hook(self):
        self.assertEqual(prove({T: [A], A: [T, B], B: [H]})["hooks"], ["H_1040"])

    def test_proven_hook_statuses(self):
        for status in ("verified", "replaced", "trace-verified"):
            self.assertTrue(prove({T: [H]}, status={H: {"status": status}}), status)


class References(Case):
    def test_data(self):
        self.refused("is reached by something live", relocs={T: [DATA]})
        self.refused("is reached by something live", {T: [H]}, {T: [DATA]})  # beside a good one
        self.refused("is reached by something live", {T: [A], A: [H]}, {A: [DATA]})  # further up

    def test_eh_chunk(self):
        self.refused("is reached by something live", {T: [H]}, {T: [CHUNK]})
        checker = C.Checker(make_image(), make_db({T: [H]}))  # a jump in a funclet: code with no owner
        found = checker._find_references(T) + [(f"code:{CHUNK:#x}", "jmp outside any known function", None, "code")]
        checker._refs[T] = found
        with self.assertRaises(C.Refused):
            C.DeadProofs(checker).prove(T)

    def test_the_entry_point_our_sources_and_a_vtable_we_hold(self):
        for name, value in (("src_refs", {T: [("src/a.cpp", 1, "hex literal")]}), ("host_refs", {T: {"host/a.cpp"}}),
                            ("bin_refs", {T: ["x 0x1"]}), ("vtable_uses", {VT: ["src/a.cpp:1"]})):
            db = make_db({T: [H]})
            setattr(db, name, value)
            with self.assertRaises(C.Refused, msg=name) as e:
                C.DeadProofs(C.Checker(make_image({T: [VT], VT: [H + 2]}), db)).prove(T)
            self.assertEqual(e.exception.args[0], "is reached by something live", name)

    def test_a_static_objects_data_word(self):
        # dead() lets a constant-initialised object nothing live reads carry the vtable; a dead proof doesn't.
        checker = C.Checker(make_image({T: [VT], VT: [DATA], DATA: [H + 2]}), make_db())
        checker._statics = {DATA: (VT, DATA, DATA + 4)}
        self.assertTrue(checker.dead(T))
        with self.assertRaises(C.Refused) as e:
            C.DeadProofs(checker).prove(T)
        self.assertEqual(e.exception.args[0], "rests on a reference from data")


class Unreferenced(Case):
    def test_the_function_itself(self):
        self.refused("rests on a body nothing references")
        self.refused("rests on a body nothing references", {T: [T]})  # recursion is no way in

    def test_a_head_above_it(self):
        self.assertIn("0x10c0", self.refused("rests on a body nothing references", {T: [H, A]}))
        self.assertIn("0x1100", self.refused("rests on a body nothing references", {T: [H, A], A: [B]}))

    def test_a_vtable_nothing_stores(self):
        self.refused("rests on a vtable nothing references", {T: [H]}, {T: [VT]})

    def test_a_hook_nothing_references(self):
        self.refused("rests on a body nothing references", {T: [H]}, {H: []})

    def test_a_cycle_nothing_enters(self):
        self.refused("rests on no hook", {T: [A], A: [T]})


class Hooks(Case):
    def test_an_unproven_hook_in_the_cut(self):
        for status in ("reimplemented", "mapped"):
            detail = self.refused("rests on a hook that is not verified", {T: [H, A], A: [H2]},
                                  status={H2: {"status": status}})
            self.assertEqual(detail, f"0x1080 {status}")

    def test_a_hook_without_an_entry(self):
        db = make_db({T: [H]})
        del db.status[H]
        with self.assertRaises(C.Refused) as e:
            C.DeadProofs(C.Checker(make_image(), db)).prove(T)
        self.assertEqual(e.exception.args[0], "rests on a hook that is not verified")


class Sites(Case):
    def test_own_record(self):
        self.refused("has a status entry of its own", {T: [H]}, status={T: {"status": "mapped"}})
        self.refused("is no known function start", {T: [H]}, rva=T + 4)
        self.refused("is under 5 bytes", {T: [H]}, sizes={T: 4})
        self.assertTrue(prove({T: [H]}, sizes={T: 5}))
        db = make_db({T: [H]}, hooked=(T, H))
        del db.status[T]
        with self.assertRaises(C.Refused) as e:
            C.DeadProofs(C.Checker(make_image(), db)).prove(T)
        self.assertEqual(e.exception.args[0], "is hooked")

    def test_a_start_inside_another_function(self):
        inner = A + 8
        self.refused("starts inside another function", {inner: [H]}, rva=inner, extra=(inner,))
        # The record holding it needs not be the nearest one before it.
        self.refused("starts inside another function", {inner: [H]}, rva=inner, extra=(A + 2, inner),
                     sizes={A + 2: 5, A: 32})
        self.assertTrue(prove({A + 16: [H]}, rva=A + 16, extra=(A + 16,)))  # right after its end

    def test_a_record_fused_with_the_next_body(self):
        self.assertEqual(self.refused("is a fused record in front of another body", {T: [H]}, sizes={T: 0x48}), "0x1040")
        # A body known only by its status entry counts too.
        self.refused("is a fused record in front of another body", {T: [H]}, status={T + 8: {"status": "verified"}})


class SlotBodies(Case):
    RELOCS = {T: [VT], VT: [H + 2]}

    def test_over_16_bytes_needs_a_disposition(self):
        self.assertTrue(prove(relocs=self.RELOCS))
        self.assertEqual(self.refused("is a slot body without a written disposition", relocs=self.RELOCS, sizes={T: 17}),
                         "17 B")
        row = prove(relocs=self.RELOCS, sizes={T: 17}, disposition="the class's own Draw is ours")
        self.assertEqual(row["disposition"], "the class's own Draw is ours")

    def test_one_that_code_calls_too(self):
        self.refused("is a slot body without a written disposition", {T: [H]}, self.RELOCS, sizes={T: 17})

    def test_called_only_from_code_needs_none(self):
        self.assertNotIn("disposition", prove({T: [H]}, sizes={T: 60}))

    def test_a_disposition_never_replaces_the_proof(self):
        self.refused("is reached by something live", relocs={T: [VT, DATA], VT: [H + 2]}, sizes={T: 17}, disposition="x")


class Startup(Case):
    HANDLED = {"abs:0x3100": "the start-up table is ours"}

    def test_the_switch_term_comes_before_the_hooks(self):
        status = {S: through_callers(S, "Startup.OwnStart=1,2&Hooks.H_1080=1")}
        row = prove({T: [S, H], S: [H2]}, status=status)
        self.assertEqual(row["trap"], "Startup.OwnStart=1,2&Hooks.H_1040=1&Hooks.H_1080=1")
        self.assertEqual(row["hooks"], ["H_1040", "H_1080"])

    def test_the_term_of_a_referrer_further_up(self):
        status = {S: through_callers(S, "Startup.OwnStart=1,2", callers_handled=self.HANDLED)}
        self.assertEqual(prove({T: [A], A: [S, H]}, {S: [DATA]}, status=status)["trap"],
                         "Startup.OwnStart=1,2&Hooks.H_1040=1")

    def test_switches_alone(self):
        status = {S: through_callers(S, "Startup.OwnStart=1", callers_handled=self.HANDLED)}
        self.assertEqual(self.refused("rests on startup switches alone, no hook", {T: [S]}, {S: [DATA]}, status=status),
                         "Startup.OwnStart=1")

    def test_two_referrers_of_one_switch(self):
        def status(one, other):
            return {S: through_callers(S, f"Startup.OwnStart={one}"), A: through_callers(A, f"Startup.OwnStart={other}")}
        calls = {T: [S, A], S: [H], A: [H]}
        self.assertEqual(prove(calls, status=status("1,2", "2,3"))["trap"], "Startup.OwnStart=2&Hooks.H_1040=1")
        self.refused("rests on one switch at two values", calls, status=status("1", "2"))

    def test_a_referrer_whose_own_check_is_open(self):
        status = {S: through_callers(S, "Startup.OwnStart=1")}
        self.refused("rests on a replaced function whose own check has open references", {T: [H, S], S: [H]},
                     {S: [DATA]}, status=status)


class File(unittest.TestCase):
    """dead_main() and what reads its file, in a repository of their own."""

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        (self.root / "db/status").mkdir(parents=True)
        (self.root / "src/hook/tables").mkdir(parents=True)
        patch = mock.patch.object(tsdb, "ROOT", self.root)
        patch.start()
        self.addCleanup(patch.stop)
        # tsdb.jsonl() may keep its own path to db/: the file is read through dead_proofs() either way.
        self.path = self.root / "db" / tsdb.DEAD_PROOFS
        self.relocs, self.nominated, self.note = {B: [VT], VT: [H + 2]}, [T, A, B], None
        self.db = make_db({T: [H], A: [H2]}, sizes={B: 40})

    def checker(self):
        self.db.binary_note, self.db.dead_proofs = self.note, tsdb.dead_proofs()
        return C.Checker(make_image(self.relocs), self.db)

    def run_dead(self, **options):
        args = SimpleNamespace(**{**dict(binary="ts2host.exe", dispositions=None, dead_rvas=None, canaries=None,
                                         check_dead=False, dry_run=False, details=False), **options})
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            code = C.dead_main(args, nominate=lambda exe: (self.checker(), list(self.nominated)))
        return code, out.getvalue()

    def recorded(self):
        return [r["rva"] for r in tsdb.dead_proofs()]

    def json(self, name, value):
        (self.root / name).write_text(json.dumps(value), encoding="utf-8")
        return str(self.root / name)

    def test_missing_and_empty_file(self):
        self.assertEqual(tsdb.dead_proofs(), [])
        self.assertEqual(self.run_dead(check_dead=True)[0], 0)
        self.path.write_text("", encoding="utf-8")
        self.assertEqual(tsdb.dead_proofs(), [])
        self.assertEqual(self.run_dead(check_dead=True)[0], 0)
        self.assertEqual(C.trap_rows(self.checker().db, make_image()), [])

    def test_dry_run_writes_nothing(self):
        code, text = self.run_dead(dry_run=True)
        self.assertEqual(code, 0)
        self.assertFalse(self.path.exists())
        self.assertIn("nominated by liveleft.py: 3 rows, 72 bytes", text)
        self.assertIn("proved dead: 2 rows, 32 bytes", text)
        self.assertIn("is a slot body without a written disposition: 1 rows, 40 bytes", text)

    def test_write_then_check(self):
        self.assertEqual(self.run_dead()[0], 0)
        self.assertEqual(self.recorded(), ["0x1000", "0x10c0"])
        self.assertEqual(self.run_dead(check_dead=True)[0], 0)

    def test_canaries_and_rvas_are_the_only_rows(self):
        code, text = self.run_dead(canaries=self.json("canaries.json", ["0x1000", "0x1200"]))
        self.assertEqual((code, self.recorded()), (0, ["0x1000"]))
        self.assertIn("0x1200 F_1200: is not DEAD in liveleft.py", text)
        self.assertEqual(self.run_dead(dead_rvas="0x10c0")[0], 0)
        self.assertEqual(self.recorded(), ["0x10c0"])
        self.nominated = [T, B]  # a proof is no nomination: liveleft.py must class it DEAD too
        self.run_dead(dead_rvas="0x1000,0x10c0")
        self.assertEqual(self.recorded(), ["0x1000"])

    def test_a_disposition_is_kept(self):
        self.run_dead(dispositions=self.json("d.json", {"0x1100": "its Draw is ours", "0x1000": " "}))
        self.assertEqual(self.recorded(), ["0x1000", "0x10c0", "0x1100"])
        self.run_dead()
        self.assertEqual(tsdb.dead_proofs()[2]["disposition"], "its Draw is ours")

    def test_a_function_back_to_life_reopens(self):
        self.run_dead()
        self.relocs = {**self.relocs, T: [DATA]}
        code, text = self.run_dead(check_dead=True)
        self.assertEqual(code, 1)
        self.assertIn("is out of date", text)
        self.assertEqual(self.recorded(), ["0x1000", "0x10c0"])  # a check writes nothing
        code, text = self.run_dead()
        self.assertEqual((code, self.recorded()), (0, ["0x10c0"]))
        self.assertIn("1 open again: 0x1000", text)

    def test_no_longer_nominated_fails_the_check(self):
        self.run_dead()
        self.nominated = [T, B]
        self.assertEqual(self.run_dead(check_dead=True)[0], 1)

    def test_a_stale_build(self):
        self.note = "the host build is older than src/"
        self.assertEqual(self.run_dead(dry_run=True)[0], 0)
        self.assertEqual(self.run_dead()[0], 1)
        self.assertFalse(self.path.exists())
        self.note = None
        self.run_dead()
        self.note = "the host build is older than src/"
        self.assertEqual(self.run_dead(check_dead=True)[0], 1)

    def test_a_site_clash_is_not_written(self):
        with mock.patch.object(C, "site_clashes", return_value=["trap x"]):
            self.assertEqual(self.run_dead()[0], 1)
        self.assertFalse(self.path.exists())

    def test_an_unchanged_row_keeps_its_stamp(self):
        old = {"rva": "0x1000", "trap": "Hooks.A=1", "check": f"callers.py v{C.VERSION} 2020-01-01", "hooks": ["A"]}
        new = {**old, "check": C.check_version()}
        self.assertEqual(json.loads(C.dead_text([new], [old])), old)
        self.assertEqual(json.loads(C.dead_text([{**new, "trap": "Hooks.B=1"}], [old]))["check"], C.check_version())
        self.assertEqual(json.loads(C.dead_text([new], [{**old, "check": "callers.py v0 2020-01-01"}])), new)

    def test_problems_status_check_reports(self):
        rows = C.prove_rows(self.checker(), [T, A], {})[0]
        self.assertEqual(C.dead_problems(self.checker(), rows), [])
        self.assertIn("listed twice", C.dead_problems(self.checker(), rows + rows[:1])[0])
        self.assertIn("now needs the trap", C.dead_problems(self.checker(), [{**rows[0], "trap": "Hooks.H_1080=1"}])[0])
        self.db.status[H]["status"] = "reimplemented"
        [problem] = C.dead_problems(self.checker(), rows)
        self.assertIn("0x1000 rests on a hook that is not verified (0x1040 reimplemented)", problem)

    def test_check_status_reads_the_proofs(self):
        self.run_dead()
        checker = self.checker()
        table = self.root / "trap_table.cpp"

        def check():
            return C.check_status([], image=checker.image, db=checker.db, table=table)[0]
        table.write_text(C.trap_table_text([]), encoding="utf-8")
        self.assertTrue(any("out of date" in p for p in check()))
        table.write_text(C.trap_table_text(C.trap_rows(checker.db, checker.image)), encoding="utf-8")
        self.assertEqual(check(), [])
        self.db.status[H]["status"] = "reimplemented"
        self.assertTrue(any("not verified" in p for p in check()))
        self.db.status[H]["status"] = "verified"
        checker.db.binary_note = "stale build"
        self.assertTrue(any("2 dead proofs" in p for p in check()))

    def test_trap_rows(self):
        self.run_dead()
        db = self.checker().db
        rows = {r[0]: r for r in C.trap_rows(db, make_image())}
        self.assertEqual(rows[T][4:], ("Hooks", "H_1040", 0x2))
        self.assertIn('0x1000, 16, ', C.trap_table_text(list(rows.values())))
        # A status entry or a hook that came since decides the function; the old proof arms nothing.
        db.status[T] = {"rva": "0x1000", "status": "mapped"}
        db.hooked.add(A)
        self.assertEqual(C.trap_rows(db, make_image()), [])
        db.status[T] = through_callers(T, "Hooks.H_1080=1")
        [row] = C.trap_rows(db, make_image())
        self.assertEqual(row[5], "H_1080")

    def test_hook_names_with_colons_and_unparseable_traps(self):
        self.db.hook_names[H] = "cFoo::Bar<int>"
        rows, refused = C.prove_rows(self.checker(), [T], {})
        self.assertEqual(refused, {})
        self.assertEqual(rows[0]["trap"], "Hooks.cFoo::Bar<int>=1")
        self.assertIsNotNone(C.parse_trap(rows[0]["trap"]))
        self.db.hook_names[H] = "bad name with spaces"
        rows, refused = C.prove_rows(self.checker(), [T], {})
        self.assertEqual(rows, [])
        self.assertIn("trap parser refuses", refused[T][0])


if __name__ == "__main__":
    unittest.main(warnings="ignore")  # tsdb.jsonl() leaves its files to the garbage collector
