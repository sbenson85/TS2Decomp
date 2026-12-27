#!/usr/bin/env python3
"""Tests for the shared compile cache's wiring (the end of CMakeLists.txt, Get-CompileCacheArguments in common.ps1).

Run: tools/py -I tools/tests/test_compile_cache.py
The tree check reads this checkout's build/ when it is a Ninja tree with the cache, and is skipped otherwise.
"""
import re
import subprocess
import tempfile
import textwrap
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RELATIVE = r"tools\ccache-4.14.2\ccache-4.14.2-windows-x86_64\ccache.exe"
STATEMENT = re.compile(r"^build .*?: (?:CXX|C)_COMPILER__(\w+?)_unscanned_Release ", re.M)


def arguments(local):
    """Get-CompileCacheArguments' output, one per line, with $local pointed at a scratch folder."""
    script = textwrap.dedent(f"""
        . '{ROOT}\\tools\\common.ps1'
        $local = '{local}'
        Get-CompileCacheArguments
    """)
    done = subprocess.run(["powershell", "-NoProfile", "-Command", script], capture_output=True, text=True, check=True)
    return done.stdout.split("\n")[:-1]


class Arguments(unittest.TestCase):
    def test_nothing_without_ccache(self):
        with tempfile.TemporaryDirectory() as local:
            self.assertEqual(arguments(local), [])

    def test_both_variables_with_it(self):
        with tempfile.TemporaryDirectory() as local:
            exe = Path(local) / RELATIVE
            exe.parent.mkdir(parents=True)
            exe.touch()
            self.assertEqual(arguments(local), [f"-DTS2_COMPILE_CACHE={exe}",
                                                f"-DTS2_COMPILE_CACHE_DIR={local}\\compile-cache"])


class ConfigurationName(unittest.TestCase):
    """CMAKE_INTDIR is left out of the key (CMakeLists.txt's end), so nothing that is compiled may read it."""

    def test_it_is_out_of_the_key(self):
        text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        self.assertIn('"ignore_options=/d1trimfile:${CMAKE_SOURCE_DIR}/ -DCMAKE_INTDIR=*"', text)

    def test_no_source_reads_it(self):
        found = subprocess.run(["git", "-C", str(ROOT), "grep", "-l", "CMAKE_INTDIR", "--", "*.cpp", "*.c", "*.h", "*.hpp", "*.inl"],
                               capture_output=True, text=True)
        self.assertEqual((found.returncode, found.stdout), (1, ""))


class Tree(unittest.TestCase):
    def setUp(self):
        self.ninja = ROOT / "build" / "CMakeFiles" / "impl-Release.ninja"
        cache = ROOT / "build" / "CMakeCache.txt"
        if not self.ninja.exists() or not re.search(r"^TS2_COMPILE_CACHE:\w+=.+$", cache.read_text(errors="replace"), re.M):
            self.skipTest("no Ninja tree with the cache here")
        text = self.ninja.read_text(errors="replace")
        self.statements = []  # (target, the statement's text)
        for m in STATEMENT.finditer(text):
            self.statements.append((m.group(1), text[m.start():text.index("\n\n", m.start())]))

    def test_everything_goes_through_it_and_is_trimmed(self):
        # difftest too, since abbfbf8f4: /d1trimfile makes its __FILE__ strings checkout-relative, so it caches like the rest.
        self.assertTrue([t for target, t in self.statements if target == "difftest"])
        self.assertTrue([t for target, t in self.statements if target != "difftest"])
        self.assertEqual([t for _, t in self.statements if "ccache" not in t or "/d1trimfile:" not in t], [])

    def test_difftest_also_trims_the_relative_prefix(self):
        # ccache hands cl ..\tests\x.cpp (base_dir): trimming ../ too gives tests\x.cpp cached or not (CMakeLists.txt's end).
        own = [t for target, t in self.statements if target == "difftest"]
        self.assertEqual([t for t in own if "/d1trimfile:../" not in t], [])


if __name__ == "__main__":
    unittest.main()
