#!/usr/bin/env python3
"""matchcheck reading origsyms symbols: our `call OriginalEntry<X>` is the original's call to X and to nothing else.
Archived with matchcheck (the origsyms tests proper are in tools/tests/test_origsyms.py).

Synthetic only; no game bytes.

Run: .venv/Scripts/python -I tools/archive/tests/test_matchcheck_origsyms.py
"""
import os
import struct
import sys
import unittest

_TESTS = os.path.dirname(os.path.abspath(__file__))
_ARCHIVE = os.path.dirname(_TESTS)
sys.path.insert(0, os.path.dirname(_ARCHIVE))  # tools/
sys.path.insert(0, _ARCHIVE)
sys.path.insert(0, _TESTS)
import origsyms as S  # noqa: E402
import matchcheck as M  # noqa: E402
from test_matchcheck_v6 import checker, objfile, original, CODE, COMDAT  # noqa: E402

F = 0x1000
CALLEE = 0x2000


def call_rel(src, target):
    return b"\xe8" + struct.pack("<i", target - (src + 5))


class MatchCall(unittest.TestCase):
    """Original: `call CALLEE; ret` at F. Ours: `call OriginalEntry<X>; ret`."""

    def run_check(self, x, first=b"\xe8\0\0\0\0"):
        orig = original({F: call_rel(F, CALLEE) + b"\xc3"})
        sym = S.encode(x)
        obj = objfile([(".text$mn", first + b"\xc3", CODE | COMDAT, [(1, 1, M.REL32)])],
                      [("?f@@YAXXZ", 0, 0, 2, 0x20), (sym, 0, None, 2, 0)])
        ck = checker(orig, {hex(F): dict(rva=hex(F), size=6, name="f")})
        return ck.check(hex(F), [(obj, None, "?f@@YAXXZ")])

    def test_right_rva_matches(self):
        r = self.run_check(CALLEE)
        self.assertTrue(r["match"], r["reasons"])

    def test_wrong_rva_rejected(self):
        for x in (CALLEE + 0x10, CALLEE - 0x10, 0x4000):
            r = self.run_check(x)
            self.assertFalse(r["match"], x)
            self.assertTrue(any("call/jmp" in s for s in r["reasons"]), r["reasons"])

    def test_resolve_call_directly(self):
        ck = checker(original({}), {})
        self.assertTrue(ck.resolve_call(S.encode(CALLEE), CALLEE)[0])
        self.assertFalse(ck.resolve_call(S.encode(CALLEE), CALLEE + 1)[0])
        self.assertFalse(ck.resolve_call("??$OriginalEntry@$0MOMOGA@@@YAXH@Z", 0xcece60)[0])  # not our generated name

    def test_data_reference(self):
        # `mov eax, offset OriginalEntry<X>` (a function pointer taken, not called) against the original's pointer.
        ck = checker(original({}), {})
        obj = objfile([(".text$mn", b"", CODE | COMDAT, [])], [(S.encode(CALLEE), 0, None, 2, 0)])
        self.assertIsNone(ck.data_ref(obj, 0, 0, CALLEE))
        self.assertIsNotNone(ck.data_ref(obj, 0, 0, CALLEE + 4))


if __name__ == "__main__":
    unittest.main(verbosity=2)
