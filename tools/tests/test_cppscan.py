#!/usr/bin/env python3
"""Tests for tools/cppscan.py.

Run: tools/py -I tools/tests/test_cppscan.py
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import cppscan  # noqa: E402


class StripComments(unittest.TestCase):
    SOURCE = 'a // x\n/* y\nz */ b "s//t" \'/\' c'

    def test_blanks_comments_and_strings_keeping_offsets(self):
        out = cppscan.strip_comments(self.SOURCE)
        self.assertEqual(len(out), len(self.SOURCE))
        self.assertEqual(out.count("\n"), self.SOURCE.count("\n"))
        self.assertEqual(out.split(), ["a", "b", "\'/\'", "c"])

    def test_keep_strings(self):
        self.assertEqual(cppscan.strip_comments(self.SOURCE, keep_strings=True).split(),
                         ["a", "b", '"s//t"', "\'/\'", "c"])

    def test_char_literals(self):
        self.assertEqual(cppscan.strip_comments(self.SOURCE, char_literals=True).split(), ["a", "b", "c"])
        self.assertEqual(cppscan.strip_comments("f(\'\"\'); // q", char_literals=True).split(), ["f(", ");"])

    def test_quote_character_opens_no_string(self):
        self.assertEqual(cppscan.strip_comments("if (c == '\"') f(\"a\", b == '\"');").split(),
                         ["if", "(c", "==", "'\"')", "f(", ",", "b", "==", "'\"');"])

    def test_digit_separators_and_raw_strings(self):
        self.assertEqual(cppscan.strip_comments("a = 1'000 + b + 2'000;", char_literals=True), "a = 1'000 + b + 2'000;")
        self.assertEqual(cppscan.strip_comments('a = R"(x " // y)"; b;').split(), ["a", "=", ";", "b;"])


class Brackets(unittest.TestCase):
    def test_balanced(self):
        self.assertEqual(cppscan.balanced("f((a), b) + 1", 1), 9)
        self.assertEqual(cppscan.balanced("f((a)", 1), 5)

    def test_split_args(self):
        self.assertEqual(cppscan.split_args("a, f(b, c), d[1, 2], "), ["a", "f(b, c)", "d[1, 2]", ""])
        self.assertEqual(cppscan.split_args("a<b, c>, d", opens="(<", closes=")>"), ["a<b, c>", "d"])
        self.assertEqual(cppscan.split_args(""), [""])


if __name__ == "__main__":
    unittest.main()
