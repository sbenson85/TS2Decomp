#!/usr/bin/env python3
"""Tests for tools/iidmap.py's solver on synthetic classes.

Run: tools/py -I tools/tests/test_iidmap.py
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import iidmap  # noqa: E402

U = "cIGZUnknown"


class Solve(unittest.TestCase):
    def test_shared_base_and_elimination(self):
        a = {"cA", "cIFoo", "cIBar", U}
        b = {"cB", "cIFoo", U}
        seen = {1: [a, b], 0x100000: [a, b], 0x200000: [a], 0x300000: [a]}
        out = iidmap.solve(seen)
        self.assertEqual(out[1][0], U)
        self.assertEqual(out[0x100000], ("cIFoo", ["cIFoo"], 2))
        # Two ids left with the same two candidates (cA itself and cIBar): the one interface wins both, so neither
        # is settled.
        self.assertIsNone(out[0x200000][0])
        self.assertIsNone(out[0x300000][0])

    def test_class_id_after_interfaces(self):
        a = {"cA", "cIFoo", U}
        out = iidmap.solve({1: [a], 0x100000: [a, {"cB", "cIFoo", U}], 0x200000: [a]})
        self.assertEqual(out[0x100000][0], "cIFoo")
        self.assertEqual(out[0x200000][0], "cA")  # what is left: the class's own id

    def test_rows(self):
        rows = iidmap.rows({0x100000: ("cIFoo", ["cIFoo"], 2), 0x200000: (None, ["cA", "cB"], 1)})
        self.assertEqual(rows[0], {"iid": "0x00100000", "interface": "cIFoo", "classes": 2})
        self.assertEqual(rows[1], {"iid": "0x00200000", "candidates": ["cA", "cB"], "classes": 1})


if __name__ == "__main__":
    unittest.main()
