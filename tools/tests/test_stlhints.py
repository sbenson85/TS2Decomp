#!/usr/bin/env python3
"""Tests for tools/stlhints.py: db-only [STL-likely] heuristic tagging.

Run: tools/py -I tools/tests/test_stlhints.py
"""
import json
import os
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import stlhints  # noqa: E402


def write(path, rows):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8")


class StlHintsTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        fn = lambda rva, size, callees=(), thunk=False: {
            "rva": hex(rva), "size": size, "name": f"FUN_{rva:x}",
            "thunk": thunk, "callees": [hex(c) for c in callees],
        }
        write(self.root / "db/functions.jsonl", [
            fn(0x1000, 120, [0x9000]),          # calls _Xlength_error directly -> flag
            fn(0x1100, 120, [0x9100]),          # calls jump thunk to _Xlength_error -> flag
            fn(0x1200, 120, [0x9200]),          # calls operator new only -> NOT flagged
            fn(0x1300, 80, []),                 # named std::vector<int>::resize in annotations -> flag
            fn(0x1400, 80, []),                 # named cRZRefCountedT<std::vector<int>>::Dtor -> NOT flagged
            fn(0x1500, 80, [0x9000]),           # verified -> NOT flagged
            fn(0x1600, 80, [0x9000]),           # already library -> NOT flagged
            fn(0x1700, 120, [0x9300]),          # named game method cTSBusinessInfo::Read calling _Insert_node -> NOT flagged
            fn(0x1800, 120, [0x9300]),          # cTSRoute::BuildPath in names.jsonl calling _Insert_node -> NOT flagged
            fn(0x1900, 120, [0x9300]),          # cPathPlanner::Solve in annotations.jsonl calling _Insert_node -> NOT flagged
            fn(0x1a00, 120, [0x9300]),          # generic FUN_1a00 calling _Insert_node -> flag
            # A game body that inlines a map: too large, or calling too much code of its own.
            fn(0x1b00, stlhints.STL_MAX_BYTES + 1, [0x9300]),
            fn(0x1c00, 500, [0x9300, 0x1100, 0x1200, 0x1300, 0x1400, 0x1700]),
            # The largest helper shape still tagged: thunked and library callees don't count as game code.
            fn(0x1d00, stlhints.STL_MAX_BYTES, [0x9300, 0x9100, 0x9200, 0x1200, 0x1300, 0x1400, 0x1700]),
            fn(0x9000, 30),                     # library _Xlength_error
            fn(0x9100, 5, [0x9000], thunk=True),
            fn(0x9200, 30),                     # library operator new
            fn(0x9300, 30),                     # library _Insert_node
        ])
        write(self.root / "db/library-matches.jsonl", [
            {"rva": "0x9000", "names": ["?_Xlength_error@std@@YAXPBD@Z"], "lib": ["libcpmt.lib"]},
            {"rva": "0x9200", "names": ["??2@YAPAXI@Z"], "lib": ["libcmt.lib"]},
            {"rva": "0x9300", "names": ["?_Insert_node@?$_Tree_val@H@std@@QAEPAXH@Z"], "lib": ["ts2core-stl"]},
            {"rva": "0x1600", "names": ["?_Grow@?$vector@H@std@@AAEXXZ"], "lib": ["ts2core-stl"]},
        ])
        write(self.root / "db/names.jsonl", [
            {"rva": "0x1700", "name": "cTSBusinessInfo::Read", "source": "ghidra"},
            {"rva": "0x1800", "name": "cTSRoute::BuildPath", "source": "ghidra"},
            {"rva": "0x1a00", "name": "FUN_00001a00", "source": "ghidra"},
        ])
        write(self.root / "db/annotations.jsonl", [
            {"kind": "name", "rva": "0x1300", "name": "std::vector<int>::resize"},
            {"kind": "name", "rva": "0x1400", "name": "cRZRefCountedT<std::vector<int>>::DeletingDestructor"},
            {"kind": "name", "rva": "0x1900", "name": "cPathPlanner::Solve"},
        ])
        write(self.root / "db/status/gA.jsonl", [
            {"rva": "0x1500", "name": "cFoo::Bar", "status": "verified", "src": "src/a.cpp"},
        ])

    def tearDown(self):
        self.tmp.cleanup()

    def test_classify_hex_and_int(self):
        got_hex = stlhints.classify_stl_likely(
            {"0x1000", "0x1100", "0x1200", "0x1300", "0x1400", "0x1500", "0x1600"},
            root=self.root,
        )
        self.assertEqual(got_hex["0x1000"], "calls _Xlength_error")
        self.assertEqual(got_hex["0x1100"], "calls _Xlength_error")
        self.assertEqual(got_hex["0x1300"], "named std::vector<int>::resize")
        self.assertNotIn("0x1200", got_hex)
        self.assertNotIn("0x1400", got_hex)
        self.assertNotIn("0x1500", got_hex)
        self.assertNotIn("0x1600", got_hex)

        got_int = stlhints.classify_stl_likely({0x1000, 0x1200}, root=self.root)
        self.assertEqual(got_int, {0x1000: "calls _Xlength_error"})

    def test_named_game_methods_not_flagged_by_callee_rule(self):
        got = stlhints.classify_stl_likely(
            {"0x1700", "0x1800", "0x1900", "0x1a00"},
            root=self.root,
        )
        self.assertNotIn("0x1700", got)  # cTSBusinessInfo::Read calling _Insert_node
        self.assertNotIn("0x1800", got)  # cTSRoute::BuildPath calling _Insert_node
        self.assertNotIn("0x1900", got)  # cPathPlanner::Solve calling _Insert_node
        self.assertEqual(got.get("0x1a00"), "calls _Insert_node")  # FUN_* still flagged

    def test_game_bodies_that_inline_stl_not_flagged(self):
        got = stlhints.classify_stl_likely({0x1b00, 0x1c00, 0x1d00}, root=self.root)
        self.assertEqual(set(got), {0x1d00})

    def test_missing_and_empty_db_files_return_empty(self):
        with tempfile.TemporaryDirectory() as empty_dir:
            self.assertEqual(stlhints.classify_stl_likely({"0x1000"}, root=Path(empty_dir)), {})
            (Path(empty_dir) / "db").mkdir()
            for fname in ("functions.jsonl", "library-matches.jsonl", "names.jsonl", "annotations.jsonl"):
                (Path(empty_dir) / "db" / fname).write_text("", encoding="utf-8")
            self.assertEqual(stlhints.classify_stl_likely({"0x1000", 0x2000}, root=Path(empty_dir)), {})


class RealDbTest(unittest.TestCase):
    """The rule against this checkout's db/: the false positives lanes reported, and the STL functions we know."""

    @classmethod
    def setUpClass(cls):
        cls.hints = stlhints.StlHints()

    def test_reported_false_positives(self):
        for rva in (0x5e4ef6, 0xd02610, 0xcef2e0, 0xce3580, 0xce3f40):
            self.hints.status.pop(rva, None)  # ours by now: judge the body, not its status
            self.hints.annotations.pop(rva, None)
            self.assertIsNone(self.hints.hint(rva), hex(rva))

    def test_known_stl_functions_still_pass_the_callee_rule(self):
        """Library-matched functions that call an STL internal, judged as if they were unmatched and unnamed."""
        h = self.hints
        known = []
        for rva in h.lib_rvas & set(h.funcs):
            callees = [h._resolve_thunk(int(c, 16)) for c in h.funcs[rva].get("callees", ()) if "!" not in c]
            if any(c in h.stl_helpers for c in callees):
                known.append(rva)
        self.assertGreater(len(known), 1000)
        saved = h.lib_rvas, h.names, h.annotations, h.status
        lib, h.names, h.annotations, h.status = h.lib_rvas, {}, {}, {}
        try:
            missed = []
            for rva in known:  # judged by the body, whatever we have named or done since
                h.lib_rvas = lib - {rva}
                if h.hint(rva) is None:
                    missed.append(hex(rva))
        finally:
            h.lib_rvas, h.names, h.annotations, h.status = saved
        self.assertEqual(missed, [])


if __name__ == "__main__":
    unittest.main()
