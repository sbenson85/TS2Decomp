#!/usr/bin/env python3
"""Tests for tools/slotaudit.py (a converted class's own vtable slots against the nearest base's, each accounted for).
Synthetic classes, bodies and sources: no game bytes.

Run: tools/py -I tools/tests/test_slotaudit.py
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import slotaudit as sa  # noqa: E402

PURE = 0x8261ba


def pure(rva):
    return rva == PURE


def vt(offset, rva, entries):
    return {"offset": offset, "rva": f"{rva:#x}", "entries": [f"{e:#x}" for e in entries]}


def ident(rva):
    return rva


class AlignFaces(unittest.TestCase):
    def test_pairs_in_order_and_skips_new_faces(self):
        derived = [[1, 2, 3], [PURE, PURE], [7, 8, 9, 10]]
        base = [[1, 2, 4], [7, 8, 9]]
        self.assertEqual(sa.align_faces(derived, base, pure), [(0, 0), (2, 1)])

    def test_shorter_class_face_never_pairs(self):
        self.assertEqual(sa.align_faces([[1]], [[1, 2]], pure), [])

    def test_pure_base_face_pairs_with_nothing(self):
        self.assertEqual(sa.align_faces([[1, 2]], [[PURE, PURE]], pure), [])

    def test_agreement_picks_the_pair(self):
        # Two candidate class faces for one base face: the one whose slots agree wins.
        derived = [[5, 6, 7], [1, 2, 3]]
        base = [[1, 2, 3]]
        self.assertEqual(sa.align_faces(derived, base, pure), [(1, 0)])


class ClassFindings(unittest.TestCase):
    def classes(self):
        return {
            "D": {"bases": ["I", "B", "E"], "vftables": [vt(0, 0x100, [0x10, 0x11]), vt(8, 0x110, [PURE]),
                                                        vt(16, 0x120, [0x30, 0x41, 0x32, 0x50])]},
            "I": {"bases": [], "vftables": [vt(0, 0x200, [PURE])]},
            "B": {"bases": ["E"], "vftables": [vt(0, 0x300, [0x20, 0x11]), vt(12, 0x310, [0x30, 0x31, PURE])]},
            # E is B's base: its faces were B's, so it is never the nearer base of D's new face.
            "E": {"bases": [], "vftables": [vt(0, 0x400, [0x99])]},
        }

    def test_differing_slots_found_pure_and_new_skipped(self):
        faces, findings = sa.class_findings("D", self.classes(), ident, pure)
        self.assertEqual([(f["offset"], f["base"]) for f in faces], [(0, "B"), (8, None), (16, "B")])
        got = [(f["face"], f["slot"], f["target"], f["base_target"]) for f in findings]
        # slot 0 of face 0 differs; face 16 slot 1 differs; slot 2 is pure in the base, slot 3 is past its length.
        self.assertEqual(got, [(0, 0, 0x10, 0x20), (16, 1, 0x41, 0x31)])

    def test_ancestor_of_tried_base_skipped(self):
        classes = self.classes()
        classes["D"]["vftables"].append(vt(24, 0x130, [0x98]))
        faces, findings = sa.class_findings("D", classes, ident, pure)
        self.assertIsNone(faces[3]["base"])
        self.assertFalse([f for f in findings if f["face"] == 24])

    def test_final_targets_compared(self):
        # A thunk entry that follows to the base's body is no finding.
        classes = self.classes()
        classes["D"]["vftables"][0] = vt(0, 0x100, [0x1020, 0x11])
        _, findings = sa.class_findings("D", classes, lambda r: 0x20 if r == 0x1020 else r, pure)
        self.assertFalse([f for f in findings if f["face"] == 0])


class Accounting(unittest.TestCase):
    ROWS = {"src/hook/tables/X.cpp": '    {"Thing_Slot", 0x9ee7b0, 6, 0x1234, reinterpret_cast<void *>(&ns::cThingAdapters::OnEvent)},\n'
                                     '    {"Other", 0x9ee8b0, 6, 0x1, reinterpret_cast<void *>(&cOther::Q)},\n'}

    def test_hook_rows(self):
        rows = sa.hook_rows(self.ROWS)
        self.assertEqual([(n, r) for n, r, _, _ in rows], [("Thing_Slot", 0x9ee7b0), ("Other", 0x9ee8b0)])

    def test_names_class(self):
        self.assertTrue(sa.names_class("&ns::cThingAdapters::OnEvent", "cThing"))
        self.assertTrue(sa.names_class("&cThing::Run", "cThing"))
        self.assertTrue(sa.names_class("&AN_cThing_Constructor", "cThing"))
        self.assertTrue(sa.names_class("&ns::cThingFace::Init", "cThing"))
        self.assertTrue(sa.names_class("&ns::cThingUnknownFace::QueryInterface", "cThing"))
        self.assertFalse(sa.names_class("&cThingy::Run", "cThing"))
        self.assertFalse(sa.names_class("&cThingyFaceless::Run", "cThing"))
        self.assertFalse(sa.names_class("&ns::cOtherThing::Run", "cThing"))

    def test_account_by_row(self):
        f = {"target": 0x9ee7b0, "entry": 0x9ee7a0}
        self.assertIn("hook row Thing_Slot", sa.account(f, "cThing", [], {}, sa.hook_rows(self.ROWS)))
        self.assertIsNone(sa.account(f, "cOther", [], {}, sa.hook_rows(self.ROWS)))

    def test_source_account(self):
        texts = {
            "a.h": "class cThing : public cBase {\n    int Run() override; // 21, 0x9ee9a0\n};\n",
            "b.cpp": "// 0x9ee9b0: the body\n\nint cThing::Walk()\n{\n}\n",
            "c.cpp": "    return OriginalFunction<Fn, 0x9ee9c0>()(this);\n",
            "d.cpp": "// a list: 0x9ee9d0\n\n\n\n\n\nint Unrelated();\n",
        }
        files = list(texts)
        self.assertEqual(sa.source_account({0x9ee9a0}, "cThing", files, texts), "a.h:2")
        self.assertEqual(sa.source_account({0x9ee9b0}, "cThing", files, texts), "b.cpp:1")
        self.assertEqual(sa.source_account({0x9ee9c0}, "cThing", files, texts), "c.cpp:1")
        self.assertIsNone(sa.source_account({0x9ee9d0}, "cThing", files, texts))
        # The RVA must match whole: 0x9ee9a is not 0x9ee9a0.
        self.assertIsNone(sa.source_account({0x9ee9a}, "cThing", files, texts))

    def test_thunks_rows_wrapped_rows_and_face_tables(self):
        # lane 261130n: a class's adjustor entries hooked as `ClassThunks::`, a row wrapped over two lines, and a
        # folded body named on a `virtual` line of a face table written out in our source
        rows = sa.hook_rows({"src/hook/tables/X.cpp":
                             '    {"cThingThunks_SetStr", 0x9ee7c0, 32, 0x37,\n'
                             '     MemberAddress(static_cast<bool (cThingThunks::*)(const char *)>(&cThingThunks::SetStr))},\n'
                             '    {"cThingThunks_Get", 0x9ee7d0, 11, 0xd0, MemberAddress(&cThingThunks::Get)},\n'})
        self.assertEqual([(n, r) for n, r, _, _ in rows], [("cThingThunks_SetStr", 0x9ee7c0), ("cThingThunks_Get", 0x9ee7d0)])
        self.assertTrue(sa.names_class("&cThingThunks::Get", "cThing"))
        self.assertFalse(sa.names_class("&cThingyThunks::Get", "cThing"))
        self.assertIn("hook row cThingThunks_SetStr", sa.account({"target": 0x9ee7c0, "entry": 0x9ee7c0}, "cThing", [], {}, rows))
        texts = {"f.cpp": "class cThingIStream final {\n"
                          "    virtual bool False14(char *, uint32_t) { return false; }  // 14 (shared 0x1474b0)\n};\n",
                 "g.cpp": "int x; // 0x1474c0\n"}
        self.assertEqual(sa.source_account({0x1474b0}, "cThing", list(texts), texts), "f.cpp:2")
        self.assertIsNone(sa.source_account({0x1474c0}, "cThing", list(texts), texts))

    def test_member_of(self):
        self.assertEqual(sa.member_of("ns::cBase<ns::cI, ns::cT<int>>::AddRef (folded)"), "AddRef")
        self.assertEqual(sa.member_of("cBase::Release"), "Release")
        self.assertIsNone(sa.member_of("shared_vf_14c930"))
        self.assertIsNone(sa.member_of("cBase::FUN_00a1b2c3"))
        self.assertIsNone(sa.member_of("cBase::vf12"))
        self.assertIsNone(sa.member_of("cBase::DeletingDestructor"))
        self.assertIsNone(sa.member_of(None))

    def test_override_account(self):
        texts = {"a.h": "class cOther : public cBase {\n    int AddRef() override;\n};\n"
                        "class cThing : public cBase {\n    ~cThing() override;\n    int Release() override;\n"
                        "    int Walk();\n};\n"}
        names = {0x10: "cBase::Release", 0x11: "cThing::Release", 0x20: "cBase::AddRef", 0x30: "cBase::Walk",
                 0x40: "cBase::DeletingDestructor", 0x50: "shared_vf_1"}
        files = ["a.h"]

        def acc(base, own):
            return sa.override_account({"base_target": base, "target": own}, "cThing", files, texts, names.get)
        self.assertEqual(acc(0x10, 0x11), "a.h:6")
        self.assertEqual(acc(0x40, 0x99), "a.h:5")    # the deleting destructor: ~cThing(
        self.assertIsNone(acc(0x20, 0x99))            # AddRef is cOther's override, not cThing's
        self.assertIsNone(acc(0x30, 0x99))            # Walk is declared without override
        self.assertIsNone(acc(0x50, 0x99))            # a folded base name gives no member
        f = {"target": 0x11, "entry": 0x11, "base_target": 0x10}
        self.assertIn("override of the base's member at a.h:6", sa.account(f, "cThing", files, texts, [], names.get))

    def test_class_files(self):
        texts = {"a.h": "class cThing : public cBase {\n};\n", "b.cpp": "void cThing::Run() {}\n",
                 "c.cpp": "void cThingy::Run() {}\n", "d.h": "class cThing;\n"}
        self.assertEqual(sa.class_files("cThing", texts), ["a.h", "b.cpp"])


class RealClasses(unittest.TestCase):
    def test_declared_with_base_and_override(self):
        classes = {"ns::cThing": {"vftables": [vt(0, 0x100, [1])]}, "ns::cPlain": {"vftables": [vt(0, 0x200, [1])]}}
        texts = {"a.h": "namespace ns {\nclass cThing : public cBase {\n    void Run() override;\n};\n"
                        "class cPlain : public cBase {\n    void Run();\n};\n}\n"}
        self.assertEqual(sa.real_classes(texts, classes), ["ns::cThing"])


if __name__ == "__main__":
    unittest.main()
