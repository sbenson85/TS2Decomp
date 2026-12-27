#!/usr/bin/env python3
"""Tests for tools/tsdb.py's adjustor-thunk detection (synthetic bytes, no game content).

Run: tools/py -I tools/tests/test_tsdb.py
"""
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import tsdb  # noqa: E402


def jmp(at, target):
    return b"\xe9" + ((target - at - 5) & 0xFFFFFFFF).to_bytes(4, "little")


def thunk(at, target, adjust=b"\x83\xe9\x08"):  # sub ecx, 8
    return adjust + jmp(at + len(adjust), target)


class Adjustor(unittest.TestCase):
    def targets(self, records, code):
        """records: {rva: size}; code: {rva: bytes}, the rest of the image int3."""
        image = bytearray(b"\xcc" * 0x1000)
        for at, b in code.items():
            image[at - 0x1000:at - 0x1000 + len(b)] = b
        self.reads = {}

        def read(rva, n):
            self.reads[rva] = n
            return bytes(image[rva - 0x1000:rva - 0x1000 + n])
        return tsdb.adjustor_thunk_targets({hex(r): {"size": s} for r, s in records.items()}, read)

    def test_thunk_fused_with_its_target_body(self):
        code = {0x1000: thunk(0x1000, 0x1011) + b"\xcc" * 9 + b"\x8b\xc1\xc3"}
        self.assertEqual(self.targets({0x1000: 35, 0x1011: 18}, code), {"0x1000": "0x1011"})
        self.assertEqual(self.reads[0x1000], 17)

    def test_longest_form_in_a_large_record(self):
        adjust = b"\x2b\x89\xfc\xff\xff\xff" + b"\x81\xe9\x00\x01\x00\x00"
        got = self.targets({0x1000: 200, 0x1100: 8}, {0x1000: thunk(0x1000, 0x1100, adjust)})
        self.assertEqual(got, {"0x1000": "0x1100"})

    def test_instruction_cut_by_the_next_function_start(self):
        # The jmp would end at 0x1008, but a function starts at 0x1006: no thunk.
        code = {0x1000: thunk(0x1000, 0x1100)}
        for size in (8, 100):
            self.assertEqual(self.targets({0x1000: size, 0x1006: 40, 0x1100: 8}, code), {})
            self.assertEqual(self.reads[0x1000], 6)

    def test_instruction_cut_by_the_record_size(self):
        self.assertEqual(self.targets({0x1000: 7, 0x1100: 8}, {0x1000: thunk(0x1000, 0x1100)}), {})

    def test_ordinary_bodies_with_similar_prefixes(self):
        records = {0x1000: 100, 0x1100: 100, 0x1200: 100, 0x1300: 100, 0x1400: 8}
        code = {
            0x1000: b"\x83\xe9\x08\x8b\x01" + jmp(0x1005, 0x1400),  # sub ecx, 8; mov eax, [ecx]; jmp
            0x1100: b"\x83\xec\x08" + jmp(0x1103, 0x1400),          # sub esp, 8; jmp
            0x1200: jmp(0x1200, 0x1400),                             # a jmp with no adjustment
            0x1300: thunk(0x1300, 0x1320),                           # jumps into its own body: no known function
        }
        self.assertEqual(self.targets(records, code), {})

    def test_cycles_are_reported_and_resolve_done_ends(self):
        records = {0x1000: 20, 0x1100: 20}
        code = {0x1000: thunk(0x1000, 0x1100), 0x1100: thunk(0x1100, 0x1000)}
        got = self.targets(records, code)
        self.assertEqual(got, {"0x1000": "0x1100", "0x1100": "0x1000"})
        funcs = {r: {"size": 20, "callees": [], "thunk": False} for r in got}
        self.assertEqual(tsdb.resolve_done(set(), funcs, got), set())


class SharedLoaders(unittest.TestCase):
    def test_open_image_parses_each_path_once(self):
        with mock.patch.object(tsdb, "unpacked_exe", return_value=Path("no-such.exe")), \
                mock.patch.dict(tsdb._images, clear=True), mock.patch("pefile.PE") as pe:
            self.assertIs(tsdb.open_image(), tsdb.open_image())
        pe.assert_called_once_with("no-such.exe", fast_load=True)

    def test_load_method_facts_reads_every_file_in_name_order(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "methods").mkdir()
            (Path(d) / "methods/b.jsonl").write_text('{"slot": 2}\n\n', encoding="utf-8")
            (Path(d) / "methods/a.jsonl").write_text('{"slot": 0}\n{"slot": 1}\n', encoding="utf-8")
            self.assertEqual(tsdb.load_method_facts(d),
                             [("a.jsonl", {"slot": 0}), ("a.jsonl", {"slot": 1}), ("b.jsonl", {"slot": 2})])


class EaBytes(unittest.TestCase):
    """0x100 [100] and 0x130 [100] overlap by 0x34 bytes (a fused record); 0x200 library, 0x300 third-party."""
    FUNCS = {"0x100": {"size": 100}, "0x130": {"size": 100}, "0x200": {"size": 40}, "0x300": {"size": 30},
             "0x400": {"size": 10}}

    def setUp(self):
        self.own = tsdb.ea_own_rvas(self.FUNCS, {"0x200"}, {"0x300"})

    def test_ownership_and_unique_bytes(self):
        self.assertEqual(self.own, {"0x100", "0x130", "0x400"})
        self.assertEqual(tsdb.covered_bytes(self.FUNCS, ["0x100", "0x130", "0x999"]), 0x30 + 100)
        self.assertEqual(tsdb.ea_covered_bytes(self.FUNCS, self.own, self.FUNCS), 0x30 + 100 + 10)

    def test_nested_levels_reconcile_across_overlaps(self):
        core, clean, verified = {"0x100", "0x200"}, {"0x100", "0x200", "0x130"}, set(self.FUNCS)
        strict, waiting, dirty = tsdb.nested_ea_bytes(self.FUNCS, self.own, core, clean, verified)
        self.assertEqual((strict, waiting, dirty), (100, 0x30, 10))  # waiting adds only its uncovered tail
        self.assertEqual(strict + waiting, tsdb.ea_covered_bytes(self.FUNCS, self.own, clean))
        self.assertEqual(strict + waiting + dirty, tsdb.ea_covered_bytes(self.FUNCS, self.own, verified))


if __name__ == "__main__":
    unittest.main()
