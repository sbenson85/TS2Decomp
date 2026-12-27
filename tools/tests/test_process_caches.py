#!/usr/bin/env python3
"""The per-process readings behind evidence.evaluate: testfilter.test_index and mutate.header_closure (read once, same
answer, cleared on request and by each new evidence.Tree).

Run: tools/py -I tools/tests/test_process_caches.py
"""
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import evidence  # noqa: E402
import mutate  # noqa: E402
import testfilter  # noqa: E402


class ProcessCaches(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.addCleanup(evidence.clear_caches)
        self.root = Path(temp.name)
        self.write("src/a.h", '#include "b.h"\n')
        self.write("src/b.h", '#include "a.h"\n')  # a cycle
        self.write("src/c.h", "")
        self.write("tests/One.cpp", '#include "a.h"\nDIFF_TEST(One_A, 0x1000) {}\n')
        self.write("tests/two.cpp", '#include "c.h"\nDIFF_TEST(Two_A, 0x2000) {}\n')

    def write(self, rel, text):
        path = self.root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    def reads(self):
        """A patch counting the files read through Path.read_text."""
        real, seen = Path.read_text, []

        def read_text(path, *args, **kw):
            seen.append(path.name)
            return real(path, *args, **kw)
        return mock.patch.object(Path, "read_text", read_text), seen

    def test_index_is_read_once_until_cleared(self):
        want = ({"one": "One", "two": "two"}, {"One_A": "One", "Two_A": "two"})
        patch, seen = self.reads()
        with patch:
            first = testfilter.test_index(self.root)
            self.assertEqual((first, len(seen)), (want, 2))
            first[0].clear()  # a caller's copy, not the cache
            self.assertEqual((testfilter.test_index(str(self.root)), len(seen)), (want, 2))
        self.write("tests/three.cpp", "DIFF_TEST(Three_A, 0x3000) {}\n")
        self.assertNotIn("three", testfilter.test_index(self.root)[0])
        testfilter.clear_index_cache(self.root)
        self.assertIn("three", testfilter.test_index(self.root)[0])

    def test_closure_is_read_once_until_cleared(self):
        patch, seen = self.reads()
        with patch:
            first = mutate.header_closure(self.root, ["tests/One.cpp"])
            self.assertEqual((first, len(seen)), ({"src/a.h", "src/b.h"}, 3))
            first.clear()
            self.assertEqual(mutate.header_closure(self.root, ["tests/One.cpp"]), {"src/a.h", "src/b.h"})
            self.assertEqual(len(seen), 3)
            # another set of roots reads only the files not read yet
            self.assertEqual(mutate.header_closure(self.root, ["tests/One.cpp", "tests/two.cpp"]),
                             {"src/a.h", "src/b.h", "src/c.h"})
            self.assertEqual(seen[3:], ["two.cpp", "c.h"])
        self.write("src/b.h", '#include "c.h"\n')
        self.assertNotIn("src/c.h", mutate.header_closure(self.root, ["tests/One.cpp"]))
        mutate.clear_closure_cache(self.root)
        self.assertIn("src/c.h", mutate.header_closure(self.root, ["tests/One.cpp"]))

    def test_roots_do_not_share_and_clearing_one_keeps_the_other(self):
        with tempfile.TemporaryDirectory() as other:
            self.assertEqual(testfilter.test_index(other), ({}, {}))
            testfilter.test_index(self.root)
            testfilter.clear_index_cache(other)
            patch, seen = self.reads()
            with patch:
                self.assertEqual(len(testfilter.test_index(self.root)[0]), 2)
            self.assertEqual(seen, [])

    def test_a_new_tree_sees_the_checkout_as_it_is_now(self):
        tree = evidence.Tree(self.root)
        self.assertEqual(tree.selection("One_A,new", ()), ("One_A,new", ["tests/One.cpp"]))
        self.assertNotIn("src/c.h", tree.inputs("src/a.cpp", ["tests/One.cpp"]))
        self.write("tests/newer.cpp", "DIFF_TEST(Newer_A, 0x4000) {}\n")
        self.write("src/b.h", '#include "c.h"\n')
        tree = evidence.Tree(self.root)
        self.assertEqual(tree.selection("One_A,new", ()), ("One_A,new,newer", ["tests/One.cpp", "tests/newer.cpp"]))
        self.assertIn("src/c.h", tree.inputs("src/a.cpp", ["tests/One.cpp"]))


if __name__ == "__main__":
    unittest.main()
