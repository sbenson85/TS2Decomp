#!/usr/bin/env python3
"""Tests for tools/ownedcheck.py's rule for the statics the game's initialisers fill at start-up: the values it computes
from the start-up tables, and what it says of a definition that holds them, another value or none.

Run: tools/py -I tools/tests/test_ownedcheck_startup.py
"""
import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import ownedcheck as OC  # noqa: E402

SOURCES = """
constexpr NameKey kNameKeys[] = {
    {393, 0x100, 0x5000, "ui_undo"},
    // {394, 0x100, 0x5004, "ui_commented_out"},
};
constexpr NameKeyPair kNameKeyPairs[] = {
    {115, 0x101, 0x5010, "Listener"},
};
constexpr ValueStatic kValues[] = {
    {320, 0x102, 0x5020, 0, ValueOp::StoreConstant, 0xffdee8e3},
    {551, 0x103, 0x5030, 0x6000, ValueOp::Box, 0},
    {797, 0x104, 0x5060, 0x6000, ValueOp::Negate, 3},
    {364, 0x105, 0x5070, 0x5074, ValueOp::ScaleBySqrt2, 0},
};
constexpr uint32_t kRotationAxisA = 0x7000, kRotationAxisB = 0x700c;
constexpr uint32_t kRotationHalfAngleA = 0x7018, kRotationHalfAngleB = 0x7020;
    {193, 0x106, 0x5080, K::Rotation, 0},
"""


class MadeUpImage:
    base = 0x400000

    def __init__(self, chunks): self.chunks = chunks

    def read(self, rva, size):
        for start, data in self.chunks.items():
            if start <= rva and rva + size <= start + len(data): return data[rva - start:rva - start + size]
        return None


IMAGE = MadeUpImage({
    0x6000: struct.pack("<9f", 1, 2, 3, 0, 0, 0, 10, 20, 30),
    0x7000: struct.pack("<6f2d", 0, 0, 1, 1, 0, 0, 1.5707963267948966, 0.78539816339744828),
})


def row(slot, kind, writes, ctors=()):
    return {"slot": slot, "rva": "0x100", "kind": kind, "writes": writes, "ctors": list(ctors)}


STARTUP = OC.StartupStatics([
    row(393, "key-hash", ["0x5000"]), row(115, "key-hash", ["0x5010", "0x5014"]), row(320, "value", ["0x5020"]),
    row(551, "value", ["0x5030", "0x5038"]), row(364, "value", ["0x5070"]), row(193, "computed", ["0x5080"]),
    row(900, "class-inline", ["0x5090"], ["0x1234"]), row(901, "object", ["0x50a0"]),
], OC.expected_values(SOURCES, IMAGE))


def judge(rva, typ, body, dims="", comment=""):
    found = OC.startup_check(STARTUP, rva, typ, dims, body, comment)
    return found and found[0]


class Hashes(unittest.TestCase):
    def test_known_keys(self):
        # The keys the game's tuning and sound tables are looked up with.
        self.assertEqual(OC.crc24("ui_undo", True) | OC.KEY_TAG, 0xffb06c9d)
        self.assertEqual(OC.crc24("Listener", False) | OC.KEY_TAG, 0xffd94c49)
        self.assertEqual(OC.crc32("Listener", True), 0x104f8c8a)

    def test_only_the_lowering_hash_ignores_case(self):
        self.assertEqual(OC.crc24("ABC", True), OC.crc24("abc", False))
        self.assertNotEqual(OC.crc24("ABC", False), OC.crc24("abc", False))


class Values(unittest.TestCase):
    def test_tables(self):
        v = STARTUP.values
        self.assertEqual(struct.unpack("<2I", v[0x5010]), (0xffd94c49, 0x104f8c8a))
        self.assertEqual(struct.unpack("<9f", v[0x5030]), (10, 20, 30, 1, 2, 3, 5, 10, 15))
        self.assertEqual(struct.unpack("<3f", v[0x5060]), (-1, -2, -3))
        self.assertNotIn(0x5004, v)  # a row in a comment
        self.assertNotIn(0x5070, v)  # depends on another initialiser

    def test_rotation(self):
        x, y, z, w = struct.unpack("<4f", STARTUP.values[0x5080])
        for got, want in ((x, 0), (y, 0.70710678), (z, 0.70710678), (w, 0)): self.assertAlmostEqual(got, want, 6)

    def test_part_of_a_row(self):
        self.assertEqual(STARTUP.expected(0x5014, 4), struct.pack("<I", 0x104f8c8a))
        self.assertIsNone(STARTUP.expected(0x5014, 8))


class Judged(unittest.TestCase):
    def test_zeroed_fails(self):
        for rva, typ, dims in ((0x5000, "uint32_t", ""), (0x5014, "uint32_t", ""), (0x5030, "float", "[9]"),
                               (0x5010, "audioambience::NameHash", ""), (0x5080, "math::Quaternion", ""),
                               (0x5070, "float", "")):
            self.assertEqual(judge(rva, typ, "{}", dims), "fail", hex(rva))

    def test_zero_written_out_fails_too(self):
        self.assertEqual(judge(0x5000, "uint32_t", "= 0"), "fail")

    def test_the_value_passes(self):
        self.assertEqual(judge(0x5000, "uint32_t", "= 0xffb06c9d"), "ok")
        self.assertEqual(judge(0x5000, "uint32_t", "{0xffb06c9d}"), "ok")
        self.assertEqual(judge(0x5010, "audioambience::NameHash", "{0xffd94c49, 0x104f8c8a}"), "ok")
        self.assertEqual(judge(0x5030, "float", "{10.0f, 20.0f, 30.f, 1, 2, 3, 5.0f, 10.0f, 15.0f}", "[9]"), "ok")

    def test_another_value_fails(self):
        self.assertEqual(judge(0x5000, "uint32_t", "= 0xffb06c9e"), "fail")
        self.assertEqual(judge(0x5010, "audioambience::NameHash", "{0xffd94c49}"), "fail")

    def test_the_message_gives_the_value(self):
        self.assertIn("{0xffb06c9d}", OC.startup_check(STARTUP, 0x5000, "uint32_t", "", "{}", "")[1])

    def test_an_unknown_value_must_not_be_zero(self):
        self.assertEqual(judge(0x5070, "float", "{1.5f}"), "unchecked")

    def test_null_on_purpose_needs_a_reason(self):
        self.assertEqual(judge(0x5000, "uint32_t", "{}", comment=" // runtime-null: not used here"), "unchecked")
        self.assertEqual(judge(0x5000, "uint32_t", "{}", comment=" // runtime-null:"), "fail")
        self.assertEqual(judge(0x5000, "uint32_t", "= 5", comment=" // runtime-null: not used here"), "fail")

    def test_not_its_business(self):
        for rva, typ, body, dims in ((0x4ffc, "uint32_t", "{}", ""), (0x5004, "uint32_t", "{}", ""),
                                     (0x5000, "cFoo", "{}", ""), (0x5000, "uint32_t", "= kNamed", ""),
                                     (0x5090, "uint32_t", "{}", ""), (0x50a0, "uint32_t", "{}", "")):
            self.assertIsNone(judge(rva, typ, body, dims), (hex(rva), typ, body))

    def test_a_range_that_only_reaches_the_store(self):
        self.assertEqual(judge(0x4ffc, "uint32_t", "{}", "[2]"), "fail")


if __name__ == "__main__":
    unittest.main()