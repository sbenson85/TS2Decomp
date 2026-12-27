#!/usr/bin/env python3
"""Tests for tools/stlthrowstubs.py (the STL throw-stub matcher), on a synthetic image: no game data.

Run: tools/py -I tools/test_stl_throw_stubs.py
"""
import os
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import stlthrowstubs as s  # noqa: E402

BASE = 0x400000
STUB, THROWER, CTOR, STRING, RW_STRING = 0x1000, 0x2000, 0x3000, 0x5000, 0x6000
OUT_VT, LEN_VT = 0x7000, 0x7100
VTABLES = {OUT_VT: "std::out_of_range", LEN_VT: "std::length_error"}


def rel(at, target):
    """rel32 operand at rva `at` reaching rva `target`."""
    return struct.pack("<i", target - (at + 4))


def build(message="invalid bitset position", opcode=b"\xe8", after=b"\xcc", vtable=OUT_VT, string_at=STRING):
    data = bytearray(0x8000)

    def put(at, raw):
        data[at:at + len(raw)] = raw

    put(string_at, message.encode() + b"\0")
    put(STUB, b"\x68" + struct.pack("<I", BASE + string_at) + opcode + rel(STUB + 6, THROWER) + after)
    put(THROWER, b"\x55\x8b\xec\x83\xec\x0c\x8d\x4d\xf4\xff\x75\x08\xe8" + rel(THROWER + 13, CTOR)
        + b"\x68\0\0\0\0\x8d\x45\xf4\x50\xe8\0\0\0\0")
    put(CTOR, b"\x55\x8b\xec\x51\x56\xff\x75\x08\x8b\xf1\x89\x75\xfc\xe8\0\0\0\0\xc7\x06"
        + struct.pack("<I", BASE + vtable) + b"\x8b\xc6\x5e\xc9\xc2\x04\x00")
    return s.Image(data, BASE, [(STRING, STRING + 0x100)])


def func(rva, size):
    return {"rva": hex(rva), "size": size}


def lines(names=None):
    return [{"rva": hex(THROWER), "names": names or list(s.THROWER.values())}]


class ThrowStubs(unittest.TestCase):
    def rows(self, image, funcs=None, rows=None, **kw):
        return s.stub_rows(image, funcs or [func(STUB, 10)], lines() if rows is None else rows, VTABLES, **kw)

    def test_accepts_out_of_range_stub(self):
        row, = self.rows(build())
        self.assertEqual((row["rva"], row["names"], row["method"]), (hex(STUB), ["std::bitset::_Xran"], s.METHOD))
        self.assertEqual(row["calls"][0]["target"], hex(THROWER))
        self.assertTrue(row["lib"][0].endswith(".lib"))  # else tsdb counts it as third-party code

    def test_accepts_length_error_stub(self):
        row, = self.rows(build("vector too long", vtable=LEN_VT))
        self.assertEqual(row["names"], ["std::vector::_Xlength"])

    def test_next_function_instead_of_padding(self):
        image = build(after=b"\x55")
        self.assertEqual(self.rows(image), [])
        self.assertEqual(len(self.rows(image, [func(STUB, 10), func(STUB + 10, 4)])), 1)

    def test_rejects_other_message(self):
        self.assertEqual(self.rows(build("invalid bitset position!")), [])
        self.assertEqual(self.rows(build("the game's own message")), [])

    def test_rejects_string_outside_read_only_data(self):
        self.assertEqual(self.rows(build(string_at=RW_STRING)), [])

    def test_rejects_wrong_exception_class(self):
        # A byte-identical thrower that throws another class than the message's.
        self.assertEqual(self.rows(build(vtable=LEN_VT)), [])
        self.assertEqual(self.rows(build("vector too long", vtable=OUT_VT)), [])

    def test_rejects_unproven_thrower(self):
        self.assertEqual(self.rows(build(), rows=[]), [])
        self.assertEqual(self.rows(build(), rows=lines(["?Game@@YAXPBD@Z"])), [])

    def test_rejects_thrower_of_other_shape(self):
        image = build()
        image.data[THROWER + 5] = 0x10
        self.assertEqual(self.rows(image), [])

    def test_rejects_jmp(self):
        self.assertEqual(self.rows(build(opcode=b"\xe9")), [])

    def test_rejects_longer_function(self):
        self.assertEqual(self.rows(build(), [func(STUB, 11)]), [])

    def test_skips_covered_and_excluded(self):
        self.assertEqual(self.rows(build(), rows=lines() + [{"rva": hex(STUB), "names": ["x"]}]), [])
        self.assertEqual(self.rows(build(), excluded={STUB: "reviewed"}), [])

    def test_claimed_rvas_reads_status_and_crt_equivalents(self):
        with tempfile.TemporaryDirectory() as d:
            db = Path(d)
            (db / "status").mkdir()
            (db / "status" / "g.jsonl").write_text('{"rva": "0x10"}\n\n', encoding="utf-8")
            (db / "crt-equivalents.jsonl").write_text('{"rva": "0x20"}\n', encoding="utf-8")
            self.assertEqual(s.claimed_rvas(db), {0x10, 0x20})


if __name__ == "__main__":
    unittest.main()
