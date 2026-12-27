#!/usr/bin/env python3
"""Tests for tools/factgen.py (method facts from our verified bodies' names and declarations, checked against the
image). Synthetic classes, status entries, source snippets and a fake image: no game bytes.

Run: tools/py -I tools/tests/test_factgen.py
"""
import os
import sys
import unittest
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import arity  # noqa: E402
import factgen  # noqa: E402

PURE = "0x8261ba"


class FakeImage:
    """targets {thunk: body}; slots {slot: Counter of (words, kind)}; widths {(rva, bits): (verdict, detail)}."""

    def __init__(self, slots, targets=None, widths=None):
        self.slots, self.targets, self.widths = slots, targets or {}, widths or {}

    def target(self, rva):
        return self.targets.get(rva, rva)

    def consensus(self, tables, n):
        return [(s, self.slots.get(s, Counter())) for s in range(n)]

    def width(self, rva, bits, signed):
        return self.widths.get((rva, bits), ("weak", "eax at the ret: a pop"))


LOW = ("none", "eax at the ret: " + arity.WIDTH_FINE["low"])
FULL = ("strong", "eax at the ret: " + arity.WIDTH_STRONG["load"])


def cls(name, bases=(), offsets=None, tables=()):
    return {"name": name, "bases": list(bases), "base_offsets": list(offsets if offsets is not None else
                                                                     [0] * len(bases)),
            "vftables": [{"rva": f"0x{0xe00000 + i:x}", "offset": off, "entries": list(es)}
                         for i, (off, es) in enumerate(tables)]}


def st(rva, name, status="verified", group="GroupA"):
    return {rva: {"rva": rva, "name": name, "status": status, "_file": f"{group}.jsonl"}}


# Two implementers of cIFoo (4 slots: QueryInterface-ish 0, GetX 1, SetFlag 2, Scale 3).
HEADER = """
#include <cstdint>
class cA : public cIFoo {
public:
    virtual bool QueryInterface(uint32_t riid, void **out);
    virtual uint32_t GetX(int index);
    virtual void SetFlag(bool on, const cIGZString &name);
    virtual float Scale(float by);
};
class cB : public cIFoo {
public:
    virtual bool QueryInterface(uint32_t riid, void **out);
    virtual uint32_t GetX(int index);
    virtual void SetFlag(bool on, const cIGZString &name);
    virtual float Scale(float by);
};
"""
TABLE = """
static const HookEntry kHooks[] = {
    {"A_QI", 0x1000, 5, 0, MemberAddress(&cA::QueryInterface)},
    {"A_GetX", 0x1010, 5, 0, MemberAddress(&cA::GetX)},
    {"A_SetFlag", 0x1020, 5, 0, MemberAddress(&cA::SetFlag)},
    {"A_Scale", 0x1030, 5, 0, MemberAddress(&cA::Scale)},
    {"B_QI", 0x2000, 5, 0, MemberAddress(&cB::QueryInterface)},
    {"B_GetX", 0x2010, 5, 0, MemberAddress(&cB::GetX)},
    {"B_SetFlag", 0x2020, 5, 0, MemberAddress(&cB::SetFlag)},
    {"B_Scale", 0x2030, 5, 0, MemberAddress(&cB::Scale)},
};
"""
IMAGE = {0: Counter({(2, "int"): 2}), 1: Counter({(1, "int"): 2}), 2: Counter({(2, "int"): 2}),
         3: Counter({(1, "float"): 2})}


def make(header=HEADER, table=TABLE, image=None, names=None, facts=(), extra_files=(), classes=None, statuses=None,
         ns_idents=frozenset()):
    files = [("src/foo/cA.h", header), ("src/hook/tables/Foo.cpp", table)] + list(extra_files)
    sigs = factgen.source_sigs(files)
    a = ["0x1000", "0x1010", "0x1020", "0x1030"]
    b = ["0x2000", "0x2010", "0x2020", "0x2030"]
    classes = classes or {"cIFoo": cls("cIFoo"), "cA": cls("cA", ["cIFoo"], tables=[(0, a)]),
                          "cB": cls("cB", ["cIFoo"], tables=[(0, b)])}
    names = names or {}
    status = {}
    if statuses is None:
        for r, n in zip(a, ["QueryInterface", "GetX", "SetFlag", "Scale"]):
            status.update(st(r, names.get(r, f"cA::{n}")))
        for r, n in zip(b, ["QueryInterface", "GetX", "SetFlag", "Scale"]):
            status.update(st(r, names.get(r, f"cB::{n}"), group="GroupB"))
    else:
        status = statuses
    img = image if isinstance(image, FakeImage) else FakeImage(image or IMAGE)
    return factgen.Ctx(classes, status, sigs, img, [dict(f, _file=f.get("_file", "Old")) for f in facts],
                       factgen.handwritten(files), ns_idents=ns_idents)


def by_slot(rep):
    return {f["slot"]: f for f in rep["facts"]}


class Agreement(unittest.TestCase):
    def test_all_agree(self):
        rep = factgen.process("cIFoo", make())
        self.assertIsNone(rep["why"])
        f = by_slot(rep)
        self.assertEqual(sorted(f), [0, 1, 2, 3])
        self.assertEqual(f[1]["name"], "GetX")
        self.assertEqual(f[1]["ret"], "u32")
        self.assertEqual(f[1]["params"], [{"type": "i32", "name": "index"}])
        self.assertEqual(f[2]["params"], [{"type": "bool", "name": "on"}, {"type": "cIGZString*", "name": "name"}])
        self.assertEqual(f[0]["params"][1], {"type": "void*", "name": "out", "cpp": "void **"})
        self.assertEqual(f[3]["ret"], "f32")
        self.assertTrue(f[1]["tentative"])
        self.assertEqual(f[1]["iface"], "cIFoo")
        self.assertIn("factgen: cA::GetX 0x1010 (verified), 2 of 2 implementers ours and agreeing", f[1]["source"])
        # cIFoo has no table of its own: the fact sits on the implementer that gave the name
        self.assertEqual((f[1]["class"], f[1]["vtable"]), ("cA", 0))

    def test_names_disagree(self):
        rep = factgen.process("cIFoo", make(names={"0x2010": "cB::FetchX"}))
        self.assertNotIn(1, by_slot(rep))
        self.assertEqual(rep["slot_reasons"][1], "names disagree")
        self.assertTrue(any("names disagree" in x for x in rep["findings"]))

    def test_placeholder_does_not_disagree(self):
        # cB's body has a placeholder name and no declaration to stand in for it
        table = TABLE.replace('    {"B_GetX", 0x2010, 5, 0, MemberAddress(&cB::GetX)},\n', "")
        rep = factgen.process("cIFoo", make(table=table, names={"0x2010": "cB::vf1"}))
        self.assertEqual(by_slot(rep)[1]["name"], "GetX")
        self.assertIn("1 of 2 implementers", by_slot(rep)[1]["source"])

    def test_placeholder_everywhere(self):
        rep = factgen.process("cIFoo", make(names={"0x1010": "cA::vf1", "0x2010": "cB::Slot1"}))
        # the declarations' names stand in for placeholders when their class is the implementer's
        self.assertEqual(by_slot(rep)[1]["name"], "GetX")

    def test_not_ours(self):
        status = {}
        for r in ("0x1000", "0x1020", "0x1030", "0x2000", "0x2020", "0x2030"):
            status.update(st(r, "cA::X" + r))
        status.update(st("0x1010", "cA::GetX", status="mapped"))
        status.update(st("0x2010", "cB::GetX", status="mapped"))
        rep = factgen.process("cIFoo", make(statuses=status))
        self.assertEqual(rep["slot_reasons"][1], "not ours")


class Folded(unittest.TestCase):
    def test_folded_name(self):
        rep = factgen.process("cIFoo", make(names={"0x1010": "cOther::GetX", "0x2010": "cOther::GetX"}))
        self.assertEqual(rep["slot_reasons"][1], "folded")

    def test_base_class_name_counts(self):
        classes = {"cIFoo": cls("cIFoo"), "cBase": cls("cBase", ["cIFoo"], tables=[(0, ["0x1000", "0x1010",
                                                                                          "0x1020", "0x1030"])]),
                   "cA": cls("cA", ["cBase", "cIFoo"], tables=[(0, ["0x1000", "0x1010", "0x1020", "0x1030"])]),
                   "cB": cls("cB", ["cIFoo"], tables=[(0, ["0x2000", "0x2010", "0x2020", "0x2030"])])}
        rep = factgen.process("cIFoo", make(classes=classes, names={"0x1010": "cBase::GetX"}))
        self.assertEqual(by_slot(rep)[1]["name"], "GetX")


class Image(unittest.TestCase):
    def test_arity_mismatch(self):
        image = dict(IMAGE)
        image[1] = Counter({(2, "int"): 2})
        rep = factgen.process("cIFoo", make(image=image))
        self.assertEqual(rep["slot_reasons"][1], "arity")
        self.assertTrue(any("pops 2" in x for x in rep["findings"]))

    def test_image_disagrees(self):
        image = dict(IMAGE)
        image[1] = Counter({(1, "int"): 1, (2, "int"): 1})
        rep = factgen.process("cIFoo", make(image=image))
        self.assertEqual(rep["slot_reasons"][1], "arity")

    def test_float_return(self):
        image = dict(IMAGE)
        image[3] = Counter({(1, "int"): 2})
        rep = factgen.process("cIFoo", make(image=image))
        self.assertEqual(rep["slot_reasons"][3], "float")
        self.assertTrue(any("ST0" in x or "no float" in x for x in rep["findings"]))

    def test_width_narrow_declared_full_original(self):
        img = FakeImage(IMAGE, widths={("0x1000", 1): FULL})
        rep = factgen.process("cIFoo", make(image=img))
        self.assertEqual(rep["slot_reasons"][0], "width")

    def test_width_wide_declared_low_original(self):
        img = FakeImage(IMAGE, widths={("0x2010", 8): LOW})
        rep = factgen.process("cIFoo", make(image=img))
        self.assertEqual(rep["slot_reasons"][1], "width")
        self.assertTrue(any("only al" in x for x in rep["findings"]))

    def test_thunks_resolved(self):
        classes = {"cIFoo": cls("cIFoo"),
                   "cA": cls("cA", ["cIFoo"], tables=[(0, ["0x1000", "0x1010", "0x1020", "0x1030"])]),
                   "cB": cls("cB", ["cX", "cIFoo"], [0, 4], tables=[(0, ["0x3000"]),
                                                                    (4, ["0x5000", "0x5010", "0x5020", "0x5030"])])}
        targets = {"0x5000": "0x2000", "0x5010": "0x2010", "0x5020": "0x2020", "0x5030": "0x2030"}
        table = TABLE.replace('    {"A_GetX", 0x1010, 5, 0, MemberAddress(&cA::GetX)},\n', "")
        rep = factgen.process("cIFoo", make(classes=classes, table=table, image=FakeImage(IMAGE, targets),
                                            names={"0x1010": "cA::vf1"}))
        self.assertEqual(by_slot(rep)[1]["name"], "GetX")
        self.assertIn("cB::GetX 0x2010", by_slot(rep)[1]["source"])
        self.assertEqual((by_slot(rep)[1]["class"], by_slot(rep)[1]["vtable"]), ("cB", 4))


class Declarations(unittest.TestCase):
    def test_declarations_disagree(self):
        header = HEADER.replace("virtual float Scale(float by);\n};\nclass cB",
                                "virtual float Scale(int by);\n};\nclass cB")
        rep = factgen.process("cIFoo", make(header=header))
        self.assertEqual(rep["slot_reasons"][3], "declarations disagree")
        self.assertTrue(any("declarations disagree" in x for x in rep["findings"]))

    def test_declared_return_widths_disagree(self):
        header = HEADER.replace("virtual uint32_t GetX(int index);\n    virtual void SetFlag(bool on, const cIGZString &name);"
                                "\n    virtual float Scale(float by);\n};\n",
                                "virtual uint8_t GetX(int index);\n    virtual void SetFlag(bool on, const cIGZString &name);"
                                "\n    virtual float Scale(float by);\n};\n", 1)
        self.assertNotEqual(header, HEADER)
        rep = factgen.process("cIFoo", make(header=header))
        self.assertEqual(rep["slot_reasons"][1], "declarations disagree")

    def test_struct_by_value(self):
        header = HEADER.replace("uint32_t GetX(int index);", "uint32_t GetX(Key index);", 1)
        rep = factgen.process("cIFoo", make(header=header))
        # cA's declaration can't be a fact; cB's can and agrees with the image
        self.assertEqual(by_slot(rep)[1]["params"], [{"type": "i32", "name": "index"}])
        header = header.replace("uint32_t GetX(int index);", "uint32_t GetX(Key index);")
        rep = factgen.process("cIFoo", make(header=header))
        self.assertEqual(rep["slot_reasons"][1], "type")

    def test_hidden_return(self):
        header = "struct Big { int a, b, c; };\n" + HEADER.replace("uint32_t GetX(int index);", "Big GetX(int index);")
        rep = factgen.process("cIFoo", make(header=header))
        self.assertEqual(rep["slot_reasons"][1], "type")

    def test_fastcall_adapter(self):
        header = HEADER + """
struct cAAdapters {
    static uint32_t __fastcall GetX(cA *self, void *edx, uint32_t which);
};
"""
        table = TABLE.replace("MemberAddress(&cA::GetX)", "reinterpret_cast<void *>(&cAAdapters::GetX)")
        rep = factgen.process("cIFoo", make(header=header, table=table, names={"0x2010": "cB::vf1"}))
        self.assertEqual(by_slot(rep)[1]["params"], [{"type": "u32", "name": "which"}])


class Existing(unittest.TestCase):
    def test_existing_fact_wins(self):
        old = {"iface": "cIFoo", "class": "cA", "vtable": 0, "slot": 1, "name": "GetX", "ret": "u32",
               "params": [{"type": "i32", "name": "i"}]}
        rep = factgen.process("cIFoo", make(facts=[old]))
        self.assertNotIn(1, by_slot(rep))
        self.assertEqual(rep["existing"], 1)
        self.assertEqual(rep["findings"], [])
        # the new facts join the interface's file
        self.assertTrue(all(f["_file"] == "Old" for f in rep["facts"]))

    def test_other_interface_fact_on_the_body_wins(self):
        # cA's own fact sits on the slot 1 body (0x1010) and says void(): annotate --check would refuse GetX there
        other = {"iface": "cA", "class": "cA", "vtable": 0, "slot": 1, "name": "Tick", "ret": "void",
                 "params": [], "_file": "Bar"}
        rep, = factgen.run(["cIFoo"], make(facts=[other]))
        self.assertNotIn(1, by_slot(rep))
        self.assertEqual(rep["slot_reasons"][1], "body has another fact")
        self.assertTrue(any("cA::Tick" in x for x in rep["findings"]))
        self.assertIn(3, by_slot(rep))
        # the same shape is no conflict
        other.update(ret="u32", params=[{"type": "i32", "name": "i"}])
        rep, = factgen.run(["cIFoo"], make(facts=[other]))
        self.assertIn(1, by_slot(rep))

    def test_existing_fact_disagrees(self):
        old = {"iface": "cIFoo", "class": "cA", "vtable": 0, "slot": 1, "name": "Fetch", "ret": "bool",
               "params": []}
        rep = factgen.process("cIFoo", make(facts=[old]))
        self.assertNotIn(1, by_slot(rep))
        (x,) = rep["findings"]
        self.assertIn("name Fetch vs ours GetX", x)
        self.assertIn("0 params vs ours 1", x)
        self.assertIn("ret bool vs ours u32", x)

    def test_name_taken_elsewhere(self):
        old = {"iface": "cIFoo", "class": "cA", "vtable": 0, "slot": 3, "name": "GetX", "ret": "u32", "params": []}
        rep = factgen.process("cIFoo", make(facts=[old]))
        self.assertTrue(rep["slot_reasons"][1].startswith("name taken"))

    def test_made_up_interface(self):
        old = {"iface": "FooThing", "class": "cA", "vtable": 0, "slot": 3, "name": "Scale", "ret": "f32",
               "params": [{"type": "f32", "name": "by"}]}
        rep = factgen.process("cIFoo", make(facts=[old]))
        self.assertEqual(rep["iface"], "FooThing")
        self.assertEqual(sorted(by_slot(rep)), [0, 1, 2])


class Build(unittest.TestCase):
    """What would break the build: a name C++ can't declare, a folded body's other classes' types, a new interface
    that retypes other facts' pointers."""

    def test_operator_name(self):
        rep = factgen.process("cIFoo", make(names={"0x1010": "cA::operator=", "0x2010": "cB::operator="}))
        self.assertNotIn(1, by_slot(rep))
        self.assertEqual(rep["slot_reasons"][1], "not an identifier")

    def test_folded_body_declared_by_other_classes(self):
        # both implementers hold one folded getter 0x1010, unhooked; the comments naming it are other classes'
        a = ["0x1000", "0x1010", "0x1020", "0x1030"]
        classes = {"cIFoo": cls("cIFoo"), "cA": cls("cA", ["cIFoo"], tables=[(0, a)]),
                   "cB": cls("cB", ["cIFoo"], tables=[(0, ["0x2000", "0x1010", "0x2020", "0x2030"])])}
        table = TABLE.replace('    {"A_GetX", 0x1010, 5, 0, MemberAddress(&cA::GetX)},\n', "").replace(
            '    {"B_GetX", 0x2010, 5, 0, MemberAddress(&cB::GetX)},\n', "")
        header = HEADER.replace("virtual uint32_t GetX(int index);", "virtual uint32_t Fetch(int index);")
        other = "class cParser;\nclass cOther {\n    virtual cParser *GetParser(int i); // 9 (folded 0x1010)\n};\n"
        status = {}
        for r, n in zip(a, ["QueryInterface", "GetX", "SetFlag", "Scale"]):
            status.update(st(r, f"cA::{n}"))
        for r, n in zip(["0x2000", "0x2020", "0x2030"], ["QueryInterface", "SetFlag", "Scale"]):
            status.update(st(r, f"cB::{n}"))
        ctx = make(header=header, table=table, classes=classes, statuses=status,
                   extra_files=[("src/foo/cOther.h", other)])
        rep = factgen.process("cIFoo", ctx)
        self.assertEqual(rep["slot_reasons"][1], "no declaration of its own")
        # the implementer's own comment declaration does give it
        mine = "class cA2 {};\n" + header.replace("virtual uint32_t Fetch(int index);",
                                                   "virtual uint32_t GetX(int index); // 0x1010", 1)
        rep = factgen.process("cIFoo", make(header=mine, table=table, classes=classes, statuses=status,
                                            extra_files=[("src/foo/cOther.h", other)]))
        self.assertEqual(by_slot(rep)[1]["ret"], "u32")

    def test_hooked_adapter_of_another_name_is_its_own(self):
        # the hook row's replacement is the implementer's whatever its class and name
        header = HEADER + """
struct cAAdapters {
    static uint32_t __fastcall HasPixels(cA *self, void *edx, uint32_t which);
};
"""
        table = TABLE.replace("MemberAddress(&cA::GetX)", "reinterpret_cast<void *>(&cAAdapters::HasPixels)").replace(
            '    {"B_GetX", 0x2010, 5, 0, MemberAddress(&cB::GetX)},\n', "")
        rep = factgen.process("cIFoo", make(header=header, table=table, names={"0x2010": "cB::vf1"}))
        self.assertEqual(by_slot(rep)[1]["name"], "GetX")
        self.assertEqual(by_slot(rep)[1]["params"], [{"type": "u32", "name": "which"}])

    def test_declared_types_differ(self):
        head, sep, tail = HEADER.rpartition("virtual float Scale(float by);")
        header = head + "virtual double Scale(float by);" + tail
        rep = factgen.process("cIFoo", make(header=header))
        self.assertEqual(rep["slot_reasons"][3], "declared types differ")
        self.assertIn(1, by_slot(rep))

    def test_new_interface_retypes_other_facts(self):
        other = {"iface": "cIBar", "class": "cA", "vtable": 4, "slot": 3, "name": "Take", "ret": "void",
                 "params": [{"type": "cIFoo*", "name": "foo"}]}
        rep, = factgen.run(["cIFoo"], make(facts=[other]))
        self.assertIn("retype", rep["why"])
        self.assertEqual(rep["facts"], [])
        # an interface that already has facts is no new type
        old = {"iface": "cIFoo", "class": "cA", "vtable": 0, "slot": 0, "name": "QueryInterface", "ret": "bool",
               "params": [{"type": "u32", "name": "riid"}, {"type": "void*", "name": "out"}]}
        rep, = factgen.run(["cIFoo"], make(facts=[other, old]))
        self.assertIsNone(rep["why"])
        self.assertIn(1, by_slot(rep))

    def test_new_interface_ambiguous_under_using_namespace(self):
        rep, = factgen.run(["cIFoo"], make(ns_idents={"cIFoo", "cX"}))
        self.assertIn("ambiguous", rep["why"])
        rep, = factgen.run(["cIFoo"], make(ns_idents={"cX"}))
        self.assertIsNone(rep["why"])


class HandWritten(unittest.TestCase):
    def test_hand_written_interface_skipped(self):
        iface = "class cIFoo : public cIGZUnknown {\npublic:\n    virtual uint32_t GetX(int index) = 0; // slot 1\n};\n"
        rep = factgen.process("cIFoo", make(extra_files=[("src/foo/cIFoo.h", iface)]))
        self.assertTrue(rep["why"].startswith("hand-written"))
        self.assertEqual(rep["facts"], [])

    def test_without_slot_comments_not_hand_written(self):
        iface = "class cIFoo : public cIGZUnknown {\npublic:\n    virtual uint32_t GetX(int index) = 0;\n};\n"
        rep = factgen.process("cIFoo", make(extra_files=[("src/foo/cIFoo.h", iface)]))
        self.assertIsNone(rep["why"])


class Names(unittest.TestCase):
    def test_parse_name(self):
        p = factgen.parse_name
        self.assertEqual(p("cFoo::Bar"), ("cFoo", "Bar"))
        self.assertEqual(p("nX::cFoo::Bar"), ("cFoo", "Bar"))
        self.assertEqual(p("cFoo::Release (+4 adjustor thunk)"), ("cFoo", "Release"))
        self.assertEqual(p("cFoo::QueryInterface (the game's copy)"), ("cFoo", "QueryInterface"))
        self.assertEqual(p("cFoo::vf12 (GetHelp)"), ("cFoo", "GetHelp"))
        self.assertEqual(p("cFoo::vf12 NewPage"), ("cFoo", "NewPage"))
        self.assertEqual(p("cFoo::vf3_2: FindTypeMatching"), ("cFoo", "FindTypeMatching"))
        self.assertEqual(p("cFoo::vf12 (slot 12)"), ("cFoo", None))
        self.assertEqual(p("cFoo::vf12"), ("cFoo", None))
        self.assertEqual(p("cFoo::Slot7"), ("cFoo", None))
        self.assertEqual(p("cFoo::Vf36"), ("cFoo", None))
        self.assertEqual(p("cFoo::EaSlot7"), ("cFoo", None))
        self.assertEqual(p("shared_vf_1234"), (None, None))
        self.assertEqual(p("cFoo::`scalar deleting destructor'"), ("cFoo", "DeletingDestructor"))
        self.assertEqual(p("cFoo::vf0 (deleting destructor, slot 0)"), ("cFoo", "DeletingDestructor"))
        self.assertEqual(p("cFoo::scalar_deleting_destructor"), ("cFoo", "DeletingDestructor"))
        self.assertEqual(p("cTmpl<int>::Get"), ("cTmpl", "Get"))
        # a description that only mentions a destructor names nothing
        self.assertEqual(p("cFoo::Release (count - 1; at zero the inline destructor)"), ("cFoo", "Release"))
        self.assertEqual(p("cFoo::vf3 (destructor body, then the base's)"), ("cFoo", None))
        self.assertEqual(p("cFoo deleting destructor (flags; sized delete 0x1c)"), ("cFoo", "DeletingDestructor"))
        self.assertEqual(p("cFoo static initialiser (registers its destructor)"), ("cFoo", None))
        self.assertEqual(p("cFoo::DestroyWindow"), ("cFoo", "DestroyWindow"))

    def test_fact_type(self):
        t = factgen.fact_type
        self.assertEqual(t("const char *"), ("char*", None))
        self.assertEqual(t("const cIGZString &"), ("cIGZString*", None))
        self.assertEqual(t("uint32_t"), ("u32", None))
        self.assertEqual(t("unsigned long"), ("u32", None))
        self.assertEqual(t("double"), ("f64", None))
        self.assertEqual(t("void **"), ("void*", "void **"))
        self.assertEqual(t("uint32_t *"), ("u32*", None))
        self.assertEqual(t("nX::cFoo *"), ("cFoo*", None))
        self.assertIsNone(t("cGZPersistResourceKey"))
        self.assertIsNone(t("void (*)(int)"))


class Output(unittest.TestCase):
    def test_facts_file(self):
        ctx = make()
        out = factgen.facts_file(factgen.run(["cIFoo"], ctx))
        self.assertEqual(list(out), ["methods"])
        (group, facts), = out["methods"].items()
        self.assertEqual(group, "GroupA")
        self.assertTrue(all(not any(k.startswith("_") for k in f) for f in facts))
        self.assertEqual(len(facts), 4)


if __name__ == "__main__":
    unittest.main()
