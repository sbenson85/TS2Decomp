#!/usr/bin/env python3
"""Tests for tools/annotate.py's scoped_tails: the index that matches a hook target to the compiled functions whose
names end with "::" + target. It replaced a scan of every compiled name per hook, so it must give exactly the names
that scan gave.

Synthetic names only.

Run: tools/py -I tools/tests/test_annotate_tails.py
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import annotate as A  # noqa: E402

NAMES = [
    "f",
    "a::f",
    "a::b::f",
    "b::f",
    "x::g",
    "ns::Tmpl<c::d>::f",
    "ns::Tmpl<c::d>::h",
    "cFoo::~cFoo",
    "cFoo::operator==",
    "cBar::Fn",
    "cBarX::Fn",
    "a:::f",  # overlapping colons
]


def scan(names, target):  # the old matching: every name, one endswith each
    return [k for k in names if k.endswith("::" + target)]


class ScopedTails(unittest.TestCase):
    def test_same_as_the_scan(self):
        tails = A.scoped_tails(NAMES)
        targets = {t for k in NAMES for t in tails} | {"f", "b::f", "a::b::f", "d>::f", "nothing", "Fn", "Bar::Fn", "::f"}
        for t in sorted(targets):
            self.assertEqual(tails.get(t, []), scan(NAMES, t), t)

    def test_unscoped_name_has_no_tail(self):
        self.assertNotIn("f", [k for ks in A.scoped_tails(["f"]).values() for k in ks])

    def test_unique_and_ambiguous(self):
        tails = A.scoped_tails(NAMES)
        self.assertEqual(tails["b::f"], ["a::b::f"])
        self.assertEqual(sorted(tails["f"]), ["a:::f", "a::b::f", "a::f", "b::f", "ns::Tmpl<c::d>::f"])  # the scan takes "a:::f" too
        self.assertEqual(sorted(tails["Fn"]), ["cBar::Fn", "cBarX::Fn"])  # whole scopes only: no "Bar::Fn" for cBarX


if __name__ == "__main__":
    unittest.main(verbosity=2)
