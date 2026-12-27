#!/usr/bin/env python3
"""Tests for tools/typeflow.py's shape rule, vote counting and merging (synthetic).

Run: tools/py -I tools/tests/test_typeflow.py
"""
import os
import sys
import unittest
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import typeflow as tf  # noqa: E402


class Shape(unittest.TestCase):
    def test_rule(self):
        self.assertEqual(tf.shape_of({8}, True, (1, "x")), ("__thiscall", 2))
        self.assertEqual(tf.shape_of({0}, True, (1, "x")), ("__thiscall", 0))
        self.assertEqual(tf.shape_of({12}, True, None), ("__stdcall", 3))
        self.assertIsNone(tf.shape_of({0}, True, None))       # cdecl: the count is the callers' business
        self.assertIsNone(tf.shape_of({4, 8}, True, None))    # two different rets
        self.assertIsNone(tf.shape_of({8}, False, None))      # decoding incomplete
        self.assertIsNone(tf.shape_of(set(), True, None))


class Votes(unittest.TestCase):
    SHAPES = {"0x10": {"rva": "0x10", "cc": "__thiscall", "words": 1}, "0x20": {"rva": "0x20", "cc": "__stdcall", "words": 2}}

    def site(self, to, args, this):
        return {"from": "0x1", "to": to, "this": this, "args": args}

    def test_tally_positions(self):
        v = tf.tally([self.site("0x10", ["cA*", None], True), self.site("0x10", ["cA*", "cB*"], True),
                      self.site("0x20", [None, "cC*"], False),
                      self.site("0x10", ["cA*"], True),            # another arity: the program holds another signature
                      self.site("0x20", ["cZ*", None, None], True),
                      self.site("0x30", ["cA*"], True)], self.SHAPES)
        self.assertEqual(v[("0x10", "this")], Counter({"cA*": 2}))
        self.assertEqual(v[("0x10", "1")], Counter({"cB*": 1}))
        self.assertEqual(v[("0x20", "2")], Counter({"cC*": 1}))
        self.assertEqual(len(v), 3)

    def test_decide(self):
        votes = {("0x10", "this"): Counter({"cA*": 2}), ("0x10", "1"): Counter({"cB*": 1}),
                 ("0x20", "1"): Counter({"cA*": 3, "cB*": 1}), ("0x20", "2"): Counter({"cIGZUnknown*": 4, "cC*": 2}),
                 ("0x30", "this"): Counter({"cD*": 1})}
        types, counts, conflicts = tf.decide(votes, {"0x10": 5, "0x20": 5, "0x30": 1}, min_votes=2)
        self.assertEqual(types["0x10"], {"this": "cA*"})          # one vote of five callers is not enough at min_votes 2
        self.assertEqual(types["0x20"], {"2": "cC*"})             # the root interface never outvotes a class
        self.assertEqual(types["0x30"], {"this": "cD*"})          # a single caller
        self.assertEqual(conflicts, {("0x20", "1")})
        self.assertEqual(counts["0x20"]["2"], 2)

    def test_merge(self):
        old = [{"rva": "0x10", "types": {"this": "cA*", "1": "cB*"}, "votes": {"this": 2, "1": 2}}]
        rows, added, dropped = tf.merge(old, {"0x10": {"2": "cC*"}, "0x8": {"this": "cD*"}},
                                        {"0x10": {"2": 3}, "0x8": {"this": 2}}, {("0x10", "1")})
        self.assertEqual((added, dropped), (2, 1))
        self.assertEqual(rows, [{"rva": "0x8", "types": {"this": "cD*"}, "votes": {"this": 2}},
                                {"rva": "0x10", "types": {"2": "cC*", "this": "cA*"}, "votes": {"2": 3, "this": 2}}])


class Own(unittest.TestCase):
    BY = {"0x10": "cBase", "0x20": "cMid", "0x30": "cLeaf", "0x40": "cOther"}
    BASES = {"cBase": set(), "cMid": {"cBase"}, "cLeaf": {"cMid", "cBase"}, "cOther": set()}

    def test_most_derived_of_a_chain(self):
        self.assertEqual(tf.own_class(["0x10", "0x20", "0x30"], self.BY, self.BASES), "cLeaf")
        self.assertEqual(tf.own_class(["0x30", "0x10"], self.BY, self.BASES), "cLeaf")
        self.assertEqual(tf.own_class(["0x10"], self.BY, self.BASES), "cBase")

    def test_unrelated_classes_give_nothing(self):
        self.assertIsNone(tf.own_class(["0x30", "0x40"], self.BY, self.BASES))
        self.assertIsNone(tf.own_class(["0x99"], self.BY, self.BASES))

    def test_self_types(self):
        rows = [{"rva": "0x1", "ret": "cLeaf*", "vts": ["0x10", "0x30"]}, {"rva": "0x2", "ret": "cIGZUnknown*"},
                {"rva": "0x3", "vts": ["0x30", "0x40"]}]
        self.assertEqual(tf.self_types(rows, self.BY, self.BASES), {"0x1": {"ret": "cLeaf*", "this": "cLeaf*"}})


if __name__ == "__main__":
    unittest.main()
