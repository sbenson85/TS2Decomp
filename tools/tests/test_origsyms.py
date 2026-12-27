#!/usr/bin/env python3
"""Tests for tools/origsyms.py (the symbols behind OriginalFunction<Fn, 0xRVA>()).

 - the decorated names match what MSVC 14.40 emits for OriginalEntry<RVA> (names copied from a compiler listing);
 - the generator finds every use, whatever the function type looks like;

Synthetic only; no game bytes.

Run: .venv/Scripts/python -I tools/tests/test_origsyms.py
"""
import os
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import origsyms as S  # noqa: E402

# From `cl /FAs` on `template <uint32_t Rva> void OriginalEntry();` (MSVC 14.40): value -> decorated name.
COMPILER_NAMES = {
    0xcece60: "??$OriginalEntry@$0MOMOGA@@@YAXXZ",
    0xcece70: "??$OriginalEntry@$0MOMOHA@@@YAXXZ",
    0x5555: "??$OriginalEntry@$0FFFF@@@YAXXZ",
    0x1000: "??$OriginalEntry@$0BAAA@@@YAXXZ",
}


class Names(unittest.TestCase):
    def test_encode_matches_the_compiler(self):
        for rva, name in COMPILER_NAMES.items():
            self.assertEqual(S.encode(rva), name)

    def test_decode_roundtrip(self):
        for rva in (0x1000, 0x4f8e50, 0xcece60, 0xffffff, 0x123456):
            self.assertEqual(S.decode(S.encode(rva)), rva)
        for name in ("?f@@YAXXZ", "_ts2_rva_1000", "??$OriginalEntry@$0MOMOGA@@@YAXH@Z", "??$Other@$0MOMOGA@@@YAXXZ"):
            self.assertIsNone(S.decode(name))

    def test_small_rvas_refused(self):
        with self.assertRaises(ValueError):
            S.encode(0x10)


class Scan(unittest.TestCase):
    def test_finds_every_form(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "src").mkdir()
            (root / "tests").mkdir()
            (root / "src/a.cpp").write_text(
                "void f() {\n"
                "  OriginalFunction<void(__thiscall *)(void *, int), 0x1234>()(p, 1);\n"
                "  OriginalFunction<int(__cdecl *)(std::vector<std::pair<int, int>> *), 0xabcd00>()(v);\n"
                "  OriginalFunction<Fn,\n      0x2000>()();\n"
                "  OriginalFunction<void(__cdecl *)(), kNotLiteral>()();\n"
                "  OriginalFunction<void(__cdecl *)()>(0x3000)();\n"  # the old form: not a symbol
                "}\n")
            (root / "tests/t.cpp").write_text("auto g = OriginalFunction<void(__stdcall *)(int), 0x4000>();\n")
            (root / "src/game").mkdir()
            (root / "src/game/original.h").write_text("OriginalFunction<Fn, 0x5000>()\n")  # the declaration's own file
            self.assertEqual(sorted(S.scan_rvas(root)), [0x1234, 0x2000, 0x4000, 0xabcd00])

    def test_render(self):
        # valued game base + RVA - exe base: the linker adds the image base back to a rel32 reference
        text = S.render({0xcece60, 0x1000}, 0xa0000000, 0x400000)
        self.assertIn("PUBLIC ??$OriginalEntry@$0MOMOGA@@@YAXXZ", text)
        self.assertIn("??$OriginalEntry@$0MOMOGA@@@YAXXZ EQU 0A08ECE60h", text)
        self.assertIn("??$OriginalEntry@$0BAAA@@@YAXXZ EQU 09FC01000h", text)
        self.assertIn("??$OriginalEntry@$0BAAA@@@YAXXZ EQU 0A0001000h", S.render({0x1000}, 0xa0000000, 0))

    def test_out_lld(self):
        # one scan, two files: link.exe's (game base + RVA - exe base) and lld-link's (game base + RVA)
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "src/game").mkdir(parents=True)
            (root / "src/game/game.h").write_text("constexpr uint32_t kGameBase = 0xa0000000;\n")
            (root / "src/a.cpp").write_text("void f() { OriginalFunction<void(__cdecl *)(), 0xcece60>()(); }\n")
            msvc, lld = root / "out/origsyms.asm", root / "out/origsyms_lld.asm"
            argv = sys.argv
            try:
                sys.argv = ["origsyms.py", "--root", str(root), "--out", str(msvc), "--out-lld", str(lld)]
                self.assertEqual(S.main(), 0)
            finally:
                sys.argv = argv
            self.assertIn("??$OriginalEntry@$0MOMOGA@@@YAXXZ EQU 0A08ECE60h", msvc.read_text())
            self.assertIn("??$OriginalEntry@$0MOMOGA@@@YAXXZ EQU 0A0CECE60h", lld.read_text())

    def test_owned_statics(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "src/game").mkdir(parents=True)
            (root / "standalone").mkdir()
            (root / "src/a.h").write_text(
                "TS2_OWNED_STATIC(GeneralAllocator, 10cb098);\n"
                "TS2_OWNED_STATIC(std::pair<int, int>, 10c95d4);\n"
                "TS2_OWNED_STATIC(BOOL(__stdcall *)(void *), 10caea0);\n")
            (root / "standalone/s.cpp").write_text("TS2_OWNED_STATIC(GeneralAllocator, 10cb098){};\n")
            (root / "src/game/owned.h").write_text("#define TS2_OWNED_STATIC(Type, hex) extern \"C\" Type ts2_rva_##hex\n")
            self.assertEqual(sorted(S.scan_owned(root)), ["10c95d4", "10caea0", "10cb098"])
            (root / "src/b.cpp").write_text("TS2_OWNED_STATIC(int, 10CB098);\n")  # one RVA, two C names
            with self.assertRaises(ValueError):
                S.scan_owned(root)
        # absolute data symbols: game base + RVA, whatever the exe base
        text = S.render({0x1000}, 0xa0000000, 0x400000, {"10cb098": "src/a.h:1"})
        self.assertIn("PUBLIC _ts2_rva_10cb098", text)
        self.assertIn("_ts2_rva_10cb098 EQU 0A10CB098h", text)
        self.assertNotIn("_ts2_rva_", S.render({0x1000}, 0xa0000000, 0x400000))


if __name__ == "__main__":
    unittest.main(verbosity=2)
