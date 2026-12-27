#!/usr/bin/env python3
"""Tests for shape.py's `original` and `ts2_rva` columns and GameAddressOpaque under `gameaddr`.

Run: tools/py -I tools/tests/test_shape.py
"""
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import shape as S  # noqa: E402


class OriginalUses(unittest.TestCase):
    def test_all_spellings_counted(self):
        code = ("OriginalFunction<Fn, 0x1000>()(a);\n"
                "auto p = OriginalAddress<Fn, 0x2000>();\n"
                "table[0] = &OriginalEntry<0x3000>;\n"
                "auto q = OriginalAddress <Fn, 0x4000>();\n")
        self.assertEqual(len(S.ORIGINAL.findall(code)), 4)

    def test_other_names_not_counted(self):
        code = "MyOriginalAddress<int>(); OriginalAddressOf(x); OriginalFunctionTable t;"
        self.assertEqual(S.ORIGINAL.findall(code), [])

    def test_column_reaches_detail(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "Foo.cpp"
            path.write_text("auto p = OriginalAddress<Fn, 0x2000>();\n")
            hits = S.detail_hits(path, ({}, {}, set()))
        self.assertEqual([(n, k) for n, k, _ in hits], [(1, "original")])

    def test_comments_and_strings_hold_no_findings(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "Foo.cpp"
            path.write_text("// VirtualCall<Fn, 3>(p); At<int>(p, 0x10); mField10\n"
                            "const char *s = \"VirtualCall<Fn, 3>(p); GameText(0x10)\";\n"
                            "const char *r = R\"(\" OriginalFunction<Fn, 0x1000>() \")\";\n"
                            "int n = 1'000; void F() { VirtualCall<Fn, 3>(p); } int k = 2'000;\n")
            hits = S.detail_hits(path, ({}, {}, {}))
            row = S.measure(path, ({}, {}, {}))
        self.assertEqual([(n, k) for n, k, _ in hits], [(4, "slot(3)")])
        self.assertEqual((row["slot"], row["original"], row["offset"], row["ph_uses"]), (1, 0, 0, 0))

    def test_slot_calls_through_an_included_helper(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "calls.h").write_text(
                "template <int S, class R = int> R V(void *object) { return VirtualCall<R (*)(void *), S>(object); }\n")
            path = Path(d) / "Foo.cpp"
            path.write_text('#include "calls.h"\nvoid F(void *p) { V<29>(p); }\n')
            self.assertEqual([(n, k) for n, k, _ in S.detail_hits(path)], [(2, "slot(29)")])


class ImageSymbols(unittest.TestCase):
    CODE = ("// ts2_rva_10c9378 in a comment\n"
            "#pragma comment(linker, \"/alternatename:_ts2_rva_100=_x\")\n"
            "TS2_OWNED_STATIC(int, 10c93f4);\n"
            "extern \"C\" int ts2_rva_10c9378;\n"
            "int &gCell = ts2_rva_10c9378; int my_ts2_rva_1; int ts2_rva_table;\n"
            "int F() { return ts2_rva_10c93f4 + ts2_rva_10C9390; }\n")

    def test_counted_in_code_only(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "Foo.cpp"
            path.write_text(self.CODE)
            row = S.measure(path, ({}, {}, {}))
            self.assertEqual(row["ts2_rva"], 4)
            self.assertEqual(S.detail_hits(path), [])  # for information: no finding, so the file stays clean

    def test_shown_in_rows_totals_and_json(self):
        with tempfile.TemporaryDirectory() as d:
            for name in ("a.cpp", "b.cpp"):
                (Path(d) / name).write_text(self.CODE)
            rows = [S.measure(Path(d) / name, ({}, {}, {})) for name in ("a.cpp", "b.cpp")]
            self.assertIn("ts2_rva    8  unknown", S.fmt("TOTAL", S.total(rows), 5))
        real = S.ROOT / "src/rz/StaticGetters.size.cpp"
        want = len(S.TS2_RVA.findall(S.strip(real.read_text(encoding="utf-8"))))
        self.assertGreater(want, 0)
        for cache in (["--no-cache"], [], []):  # a cached row must have the column as well
            run = subprocess.run([sys.executable, "-I", S.__file__, "--json", *cache, str(real)], capture_output=True,
                                 text=True, check=True)
            self.assertEqual(json.loads(run.stdout)["ts2_rva"], want)


class GameAddressOpaque(unittest.TestCase):
    CODE = "auto *p = GameAddressOpaque<int>(0x1000); auto *q = GameAddressOpaque<char *>(rva);"

    def test_counted_as_gameaddr(self):
        self.assertEqual(S.game_addrs(Path("src/cas/Foo.cpp"), self.CODE), 2)

    def test_exempt_in_infrastructure(self):
        self.assertEqual(S.game_addrs(Path("src/game/game.h"), self.CODE), 0)


if __name__ == "__main__":
    unittest.main()
