#!/usr/bin/env python3
"""Tests for tools/iface_audit.py: interfaces declared twice under one IID (or one name) and how their slots differ.
Synthetic headers.

Run: tools/py -I -m unittest discover -s tools/tests -p test_iface_audit.py
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import iface_audit as A  # noqa: E402

FULL = """#pragma once
#include "gz/cIGZUnknown.h"
namespace fresh {
class cIPlayer : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xdc1cf595;
    virtual bool Load(const cKey &key) = 0;                    // 3
    virtual bool Prepare() = 0;                                // 4
    virtual bool Stop() = 0;                                   // 5
    virtual void SetVolume(int32_t volume, bool now) = 0;      // 6
    virtual int32_t GetRow() = 0;                              // 7
};
}
"""
PART = """class cIPlayer : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xDC1CF595;
    virtual bool Load(const uint32_t *key) = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void Stop() = 0;
    virtual void SetVolume(int32_t volume) = 0;
};
class cPlayer : public cIPlayer {
public:
    static constexpr uint32_t kIid = 0xdc1cf595; // the interface's
    bool Load(const uint32_t *key) override;
    virtual void Stop() override;
};
"""


def one(headers):
    groups = A.audit(headers)
    assert len(groups) == 1, [g["key"] for g in groups]
    return groups[0]


def kinds(group):
    return [(d.kind, d.slot) for _, _, differences in group["pairs"] for d in differences]


class DuplicateIid(unittest.TestCase):
    def test_each_kind_of_difference_and_the_implementation_left_out(self):
        group = one({"src/a.h": FULL, "src/b.h": PART})
        self.assertEqual((group["key"], [v.name for v in group["views"]]),
                         ("iid 0xdc1cf595", ["fresh::cIPlayer", "cIPlayer"]))
        self.assertEqual(kinds(group), [("arguments", 6), ("result", 5), ("slots", None), ("type", 3), ("unnamed", 4)])
        text = A.report([group])
        self.assertIn("1 with ABI differences", text)
        self.assertIn("slot 6 SetVolume / SetVolume: (int32_t, bool) / (int32_t)", text)
        self.assertIn("slot 3 Load / Load: (const cKey &) / (const uint32_t *)", text)
        self.assertIn("slots 3-7 / 3-6", text)
        self.assertNotIn("UnidentifiedSlot4", text)
        self.assertIn("UnidentifiedSlot4", A.report([group], everything=True))

    def test_the_same_slots_twice_are_no_difference(self):
        group = one({"src/a.h": FULL, "src/b.h": FULL.replace("fresh", "other").replace("volume,", "v,")})
        self.assertEqual(kinds(group), [])
        self.assertIn("1 the same", A.report([group]))

    def test_one_class_alone_is_no_group(self):
        self.assertEqual(A.audit({"src/a.h": FULL}), [])

    def test_one_name_in_two_headers_without_an_iid(self):
        header = "class cISound {{\npublic:\n    virtual {} Play(int id) = 0;\n}};\n"
        group = one({"src/a.h": header.format("bool"), "src/b.h": header.format("uint32_t")})
        self.assertEqual((group["key"], kinds(group)), ("name cISound", [("result", 0)]))


class Slots(unittest.TestCase):
    def views(self, text):
        return {v.name: {n: m.name for n, m in v.slots.items()} for v in A.views({"src/a.h": text})}

    def test_after_the_bases_slots(self):
        text = """class cIBase : public cIGZUnknown { public: virtual bool Init() = 0; virtual ~cIBase() = default; };
        class cIMore : public cIBase { public: virtual int Get() = 0; bool Init() override; };"""
        self.assertEqual(self.views(text), {"cIBase": {3: "Init", 4: "~cIBase"}, "cIMore": {5: "Get"}})

    def test_overloads_are_laid_out_last_first(self):
        text = "class cI { public: virtual void Set(int a); virtual int Get(); virtual void Set(float a); };"
        view = A.views({"src/a.h": text})[0]
        self.assertEqual([view.slots[n].params for n in range(3)], [("float",), ("int",), ()])

    def test_a_virtual_base_starts_a_new_table(self):
        self.assertEqual(self.views("class cI : public virtual cIGZUnknown { public: virtual int Get() = 0; };"),
                         {"cI": {0: "Get"}})

    def test_an_unknown_base_needs_slot_comments(self):
        text = "class cI : public cMystery {\npublic:\n    virtual int Get() = 0;%s\n};\n"
        self.assertEqual(self.views(text % ""), {})
        self.assertEqual(self.views(text % " // slot 9, 0x46ee20"), {"cI": {9: "Get"}})
        self.assertEqual(self.views(text % " // 0x46ee20"), {})


class Types(unittest.TestCase):
    def test_sizes(self):
        for text, size in (("const float *", 4), ("cRZString &", 4), ("std::uint8_t", 1), ("unsigned int", 4),
                           ("double", 8), ("unsigned long long", 8), ("cVec3", None), ("void", 0)):
            self.assertEqual(A.size_of(text), size, text)

    def test_float_and_integer_results_are_in_different_registers(self):
        header = "class cISound {{\npublic:\n    virtual {} Get() = 0;\n}};\n"
        self.assertEqual(kinds(one({"a.h": header.format("float"), "b.h": header.format("int32_t")})), [("result", 0)])
        self.assertEqual(kinds(one({"a.h": header.format("int"), "b.h": header.format("int32_t")})), [("type", 0)])


def fact(iface, slot, ret, **more):
    return {"iface": iface, "slot": slot, "name": f"M{slot}", "ret": ret, "params": [], "_where": "x.jsonl:1", **more}


class GeneratedViews(unittest.TestCase):
    """--views: a method fact (db/methods/) against the interface src/ declares for the same slot."""
    HEADERS = {"src/a.h": """class cIStore : public cIGZUnknown {
public:
    virtual uint8_t Open() = 0;      // 3
    virtual uint32_t Count() = 0;    // 4
    virtual void Close() = 0;        // 5
    virtual float Scale() = 0;       // 6
    virtual void *Find() = 0;        // 7
};
class cStore : public cIStore {
public:
    virtual bool Flush();            // 8
};
"""}

    def wider(self, *facts, headers=None):
        return [(r.view, r.slot) for r in A.wider_results(list(facts), headers or self.HEADERS)]

    def test_a_byte_read_as_a_word_is_found(self):
        rows = A.wider_results([fact("cIStore", 3, "u32")], self.HEADERS)
        self.assertEqual([(r.view, r.slot, r.result, r.src_result) for r in rows], [("cIStore", 3, "uint32_t", "uint8_t")])
        self.assertIn("WIDER ifaces::cIStore slot 3 M3: uint32_t (db/methods/x.jsonl:1), cIStore::Open: uint8_t (src/a.h:3)",
                      A.report_views(rows, frozenset()))

    def test_what_reads_no_junk(self):
        self.assertEqual(self.wider(fact("cIStore", 3, "u8"), fact("cIStore", 3, "bool"), fact("cIStore", 4, "u32"),
                                    fact("cIStore", 4, "u8"), fact("cIStore", 7, "u32"), fact("cIStore", 30, "u32")), [])

    def test_void_and_the_float_register_are_other_kinds(self):
        self.assertEqual(self.wider(fact("cIStore", 5, "u32"), fact("cIStore", 6, "f64")), [])

    def test_through_the_class_whose_vtable_the_fact_describes(self):
        named = {"class": "cStore", "vtable": 0}
        self.assertEqual(self.wider(fact("cIOther", 3, "u32", **named), fact("cIOther", 8, "u32", **named)),
                         [("cIOther", 3), ("cIOther", 8)])
        self.assertEqual(self.wider(fact("cIOther", 3, "u32", **{**named, "vtable": 4})), [])  # another face

    def test_a_base_of_the_same_short_name_ends_the_walk(self):
        headers = {"src/a.h": "class cLoop : public other::cLoop {\npublic:\n    virtual bool Go() = 0; // 3\n};\n"}
        self.assertEqual(self.wider(fact("cIOther", 3, "u32", **{"class": "cLoop", "vtable": 0}), headers=headers),
                         [("cIOther", 3)])

    def test_a_placeholder_knows_no_result(self):
        headers = {"src/a.h": "class cIBare : public cIGZUnknown {\npublic:\n    virtual void UnidentifiedSlot3() = 0;\n};\n"}
        self.assertEqual(self.wider(fact("cIBare", 3, "u32"), headers=headers), [])

    def test_known_rows_pass_until_they_are_stale(self):
        rows = A.wider_results([fact("cIStore", 3, "u32")], self.HEADERS)
        self.assertEqual(A.judge_wider(rows, frozenset({("cIStore", 3)})), ([], []))
        self.assertEqual(A.judge_wider(rows, frozenset()), (rows, []))
        self.assertEqual(A.judge_wider([], frozenset({("cIStore", 3)})), ([], [("cIStore", 3)]))
        self.assertIn("STALE", A.report_views([], frozenset({("cIStore", 3)})))

    def test_this_checkout(self):
        rows = A.wider_results(A.ifacegen.load(A.Path(A.ROOT) / "db"), A.load_headers())
        self.assertEqual(A.judge_wider(rows), ([], []), A.report_views(rows))


if __name__ == "__main__":
    unittest.main()
