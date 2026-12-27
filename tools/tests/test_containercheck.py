#!/usr/bin/env python3
"""Tests for tools/containercheck.py on synthetic names and members (no game content).

Run: tools/py -I tools/tests/test_containercheck.py
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import containercheck as cc  # noqa: E402

STR = "std::basic_string<char,std::char_traits<char>,std::allocator<char> >"
ERASE = "std::_Tree_val<std::_Tree_simple_types<std::pair<%s> > >::_Erase_tree<std::allocator<std::_Tree_node<std::pair<%s>,void *> > >"


class FakeSizes(cc.Sizes):
    def __init__(self, known):
        self.known, self.pdb = known, {}


class FakeSource:
    def __init__(self, fields):
        self._fields = fields

    def fields(self, cls, sizes, seen=None):
        return [(f"X::{name}", f"std::{kind}<{args}>", cc.our_shape(kind, args, sizes), "src/x.h:1") for kind, args, name in self._fields]

    def body(self, cls):
        return ("src/x.h", "", "", 1)


def run(fields, erasers, known=None):
    names = {hex(0x1000 + i): e for i, e in enumerate(erasers)}
    funcs = {"0x10": {"rva": "0x10", "size": 100, "callees": list(names)}}
    return cc.check("X", "0x10", funcs, names, {}, FakeSource(fields), FakeSizes(known or {}))


class Shapes(unittest.TestCase):
    def test_image_shapes(self):
        pair = f"{STR} const ,Blob4<24>"
        self.assertEqual(cc.image_shape(ERASE % (pair, pair)), (("string", 24), ("plain", 24)))
        self.assertEqual(cc.image_shape("std::_Tree_val<std::_Tree_simple_types<Blob4<68> > >::_Erase_tree<x>"), (("plain", 68),))
        self.assertEqual(cc.image_shape(f"std::_Tree<std::_Tmap_traits<int,{STR},std::less<int>,std::allocator<int>,0> >::clear"),
                         (("plain", 4), ("string", 24)))
        self.assertIsNone(cc.image_shape("std::vector<int,std::allocator<int> >::_Tidy"))

    def test_our_shapes(self):
        sizes = FakeSizes({"Group": 0x2c})
        self.assertEqual(cc.our_shape("map", "std::string, Group, NameLess", sizes), (("string", 24), ("udt", 0x2c)))
        self.assertEqual(cc.our_shape("set", "uint32_t", sizes), (("plain", 4),))
        self.assertEqual(cc.our_shape("list", "std::pair<int, cFoo *>", sizes), (("plain", 4), ("plain", 4)))
        self.assertEqual(cc.our_shape("map", "uint32_t, Ref<cFoo>", sizes), (("plain", 4), ("udt", None)))


class Check(unittest.TestCase):
    A = ERASE % (f"int const ,{STR}", f"int const ,{STR}")
    B = ERASE % (f"{STR} const ,Blob4<24>", f"{STR} const ,Blob4<24>")
    C = "std::_Tree_val<std::_Tree_simple_types<Blob4<68> > >::_Erase_tree<x>"

    def test_the_lane_d_case(self):
        fields = [("map", "std::string, std::string", "mStrings"), ("map", "std::string, Group", "mGroups"), ("map", "int32_t, std::string", "mNames")]
        lines, errors = run(fields, [self.A, self.B, self.C], {"Group": 0x2c})
        self.assertEqual(errors, 1)
        self.assertTrue(any(l.startswith("   ERROR   X::mStrings") and "0x1001" in l for l in lines), lines)
        self.assertTrue(any("X::mNames" in l and l.startswith("   ok") for l in lines))
        self.assertTrue(any("X::mGroups" in l and "(by size only)" in l for l in lines))

    def test_fixed(self):
        fields = [("map", "std::string, Box", "mByName"), ("map", "std::string, Group", "mGroups"), ("map", "int32_t, std::string", "mNames")]
        lines, errors = run(fields, [self.A, self.B, self.C], {"Group": 0x2c, "Box": 24})
        self.assertEqual(errors, 0)
        self.assertEqual(sum(l.startswith("   ok") for l in lines), 3)

    def test_unknown_things_are_listed_not_errors(self):
        # A class of ours against a string of the image's, and a helper nothing matches: listed.
        lines, errors = run([("map", "Key, uint32_t", "mA")], [ERASE % (f"{STR} const ,Blob4<8>", "x")], {"Key": 16})
        self.assertEqual(errors, 0)
        self.assertTrue(any(l.startswith("   left    X::mA") for l in lines))
        self.assertTrue(any(l.startswith("   image   0x1000") for l in lines))
        # A string of ours against 4 plain bytes is another container, not a wrong guess of this one.
        lines, errors = run([("map", "std::string, uint32_t", "mA")], [ERASE % ("int const ,int", "x")])
        self.assertEqual(errors, 0)


def added(path, *lines):
    body = "".join("+" + l + "\n" for l in lines)
    return f"diff --git a/{path} b/{path}\n--- a/{path}\n+++ b/{path}\n@@ -1,0 +10,{len(lines)} @@\n{body}"


class AllocatorBoundary(unittest.TestCase):
    def kinds(self, diff):
        return [(n, k) for _, n, k, _ in cc.allocator_findings(diff)]

    def test_header_field_alias_and_output_parameter(self):
        d = added("src/ts/cX.h", "    std::vector<int> mItems;", "    using List = std::list<cThing*>;",
                  "    bool Build(std::vector<cThing*>& out);", "    int mCount;")
        self.assertEqual(self.kinds(d), [(10, "field"), (11, "alias"), (12, "output parameter")])

    def test_source_locals_and_other_trees_are_not_fields(self):
        self.assertEqual(self.kinds(added("src/ts/cX.cpp", "    std::vector<int> local;", "    std::map<int, int> m;")), [])
        self.assertEqual(self.kinds(added("tests/t.cpp", "    std::vector<int> v;")), [])
        # an output parameter and an alias in a source file are still listed
        self.assertEqual(self.kinds(added("src/ts/cX.cpp", "static void Fill(std::vector<int> *out) {")),
                         [(10, "output parameter")])

    def test_gz_allocator_comments_and_values_are_left_out(self):
        d = added("src/ts/cX.h", "    using L = std::vector<int, GZServiceAllocator<int>>;", "    // std::vector<int> mOld;",
                  "    const std::vector<int> &Items() const;", "    void Take(std::vector<int> items);")
        self.assertEqual(self.kinds(d), [])

    def test_removed_lines_are_ignored(self):
        d = "--- a/src/x.h\n+++ b/src/x.h\n@@ -3 +3,0 @@\n-    std::vector<int> mItems;\n"
        self.assertEqual(cc.allocator_findings(d), [])


if __name__ == "__main__":
    unittest.main()
