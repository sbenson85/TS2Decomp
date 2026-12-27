#!/usr/bin/env python3
"""Tests for tools/facedigest.py (a vtable face's slots digested into shapes, names and tentative facts). Synthetic
hand-assembled byte sequences decoded with capstone and a fake image: no game bytes.

Run: tools/py -I tools/tests/test_facedigest.py
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import facedigest as fd  # noqa: E402
import ifacegen  # noqa: E402

from capstone import CS_ARCH_X86, CS_MODE_32, Cs  # noqa: E402

MD = Cs(CS_ARCH_X86, CS_MODE_32)


def code(hexbytes):
    return bytes.fromhex(hexbytes.replace(" ", ""))


def ins(hexbytes, at=0x2000):
    return fd.decode(code(hexbytes), at, MD)


def jmp(src, dst):
    """`jmp dst` at src (E9 rel32)."""
    return "e9 " + (dst - src - 5 & 0xffffffff).to_bytes(4, "little").hex()


class FakeImage:
    """The two things body_shape and follow read: decoded instructions at an rva and the function's size."""

    def __init__(self, blobs):
        self.blobs = {rva: code(h) for rva, h in blobs.items()}

    def decode(self, rva, limit=48):
        return fd.decode(self.blobs[rva] + b"\xcc" * 16, rva, MD, limit)

    def size(self, rva):
        return len(self.blobs[rva])


def shape(hexbytes):
    """body_shape of a body alone in a fake image."""
    return fd.body_shape(FakeImage({0x2000: hexbytes}), 0x2000)


def row(slot, hexbytes, face=0, adj=0, owner="image"):
    """A digest row (as digest_face builds it) for one body."""
    sh, facts = shape(hexbytes)
    if "field" in facts:
        facts = dict(facts, field=face + adj + facts["field"])
    return {"slot": slot, "shape": sh, "facts": facts, "words": facts.get("words"), "body": hex(0x2000 + slot),
            "owner": owner, "kind": "plain", "width": facts.get("ret")}


# --------------------------------------------------------------------- shapes

class Getters(unittest.TestCase):
    def test_dword(self):
        self.assertEqual(shape("8b 41 10 c3"), ("get", {"field": 0x10, "width": 32, "ret": "eax", "type": "u32",
                                                        "words": 0}))

    def test_byte_and_word(self):
        sh, f = shape("8a 41 40 c3")
        self.assertEqual((sh, f["field"], f["ret"], f["type"]), ("get", 0x40, "al", "u8"))
        sh, f = shape("66 8b 41 18 c3")
        self.assertEqual((sh, f["field"], f["ret"], f["type"]), ("get", 0x18, "ax", "u16"))

    def test_register_and_field_width_must_agree(self):
        # mov al from a dword field does not decode; mov eax from a byte isn't encodable: check the builder's guard
        got = fd.match_shape([fd.Ins(0, "mov", "eax, byte ptr [ecx + 0x40]", 3), fd.Ins(3, "ret", "", 1)])
        self.assertIsNone(got)

    def test_extended(self):
        sh, f = shape("0f b6 41 40 c3")
        self.assertEqual((sh, f["type"], f["width"], f["extended"]), ("get", "u32", 8, "movzx"))
        sh, f = shape("0f bf 41 18 c3")
        self.assertEqual((sh, f["type"], f["width"], f["extended"]), ("get", "i32", 16, "movsx"))

    def test_float_and_double(self):
        sh, f = shape("d9 41 3c c3")
        self.assertEqual((sh, f["field"], f["ret"], f["type"]), ("get", 0x3c, "st0", "f32"))
        sh, f = shape("dd 41 40 c3")
        self.assertEqual((sh, f["type"]), ("get", "f64"))

    def test_negative_displacement(self):
        sh, f = shape("8b 41 f0 c3")
        self.assertEqual((sh, f["field"]), ("get", -0x10))

    def test_address_of_and_this(self):
        self.assertEqual(shape("8d 41 54 c3")[0:1] + (shape("8d 41 54 c3")[1]["field"],), ("addr", 0x54))
        self.assertEqual(shape("8b c1 c3")[0], "this")


class Constants(unittest.TestCase):
    def test_integers(self):
        self.assertEqual(shape("b8 05 00 00 00 c3")[1]["value"], 5)
        self.assertEqual(shape("33 c0 c3")[1]["value"], 0)
        self.assertEqual(shape("83 c8 ff c3")[1]["value"], -1)
        self.assertEqual(shape("83 c8 ff c3")[1]["type"], "i32")

    def test_bytes_are_bools(self):
        self.assertEqual(shape("b0 01 c3")[1], {"value": 1, "ret": "al", "type": "bool", "words": 0})
        self.assertEqual(shape("32 c0 c3")[1]["type"], "bool")
        self.assertEqual(shape("b0 07 c3")[1]["type"], "u8")

    def test_floats(self):
        self.assertEqual(shape("d9 ee c3")[1]["value"], 0.0)
        self.assertEqual(shape("d9 e8 c3")[1]["value"], 1.0)
        sh, f = shape("d9 05 00 10 40 00 c3")
        self.assertEqual((sh, f["type"], f["value"]), ("const", "f32", "[0x401000]"))

    def test_noop_counts_words(self):
        self.assertEqual(shape("c2 08 00"), ("noop", {"ret": "-", "words": 2}))


class Setters(unittest.TestCase):
    def test_dword(self):
        sh, f = shape("8b 44 24 04 89 41 10 c2 04 00")
        self.assertEqual((sh, f["field"], f["width"], f["arg"], f["ptype"], f["words"]), ("set", 0x10, 32, 0, "u32", 1))

    def test_byte(self):
        sh, f = shape("8a 44 24 04 88 41 40 c2 04 00")
        self.assertEqual((sh, f["width"], f["ptype"]), ("set", 8, "u8"))

    def test_second_argument(self):
        sh, f = shape("8b 44 24 08 89 41 10 c2 08 00")
        self.assertEqual((sh, f["arg"], f["words"]), ("set", 1, 2))

    def test_float_x87_and_sse(self):
        sh, f = shape("d9 44 24 04 d9 59 3c c2 04 00")
        self.assertEqual((sh, f["ptype"], f["float"], f["field"]), ("set", "f32", True, 0x3c))
        sh, f = shape("f3 0f 10 44 24 04 f3 0f 11 41 3c c2 04 00")
        self.assertEqual((sh, f["ptype"]), ("set", "f32"))

    def test_store_through_another_register_is_not_a_setter(self):
        # the stored register differs from the loaded one: not one value moved
        self.assertEqual(shape("8b 44 24 04 89 51 10 c2 04 00")[0], "other")

    def test_constant_store(self):
        self.assertEqual(shape("c7 41 10 00 00 00 00 c3"), ("setconst", {"field": 0x10, "width": 32, "value": 0,
                                                                          "ret": "-", "words": 0}))


class ReadModifyWrite(unittest.TestCase):
    def test_ops(self):
        self.assertEqual(shape("8b 44 24 04 01 41 10 c2 04 00")[0], "add")
        self.assertEqual(shape("8b 44 24 04 01 41 10 c2 04 00")[1]["ptype"], "u32")
        self.assertEqual(shape("83 41 10 05 c3")[1]["value"], 5)
        self.assertEqual(shape("8b 44 24 04 29 41 10 c2 04 00")[0], "sub")
        self.assertEqual(shape("83 49 10 04 c3")[:1] + (shape("83 49 10 04 c3")[1]["value"],), ("or", 4))
        self.assertEqual(shape("83 61 10 fb c3")[1]["value"], -5)
        self.assertEqual(shape("ff 41 10 c3")[0], "inc")
        self.assertEqual(shape("ff 49 10 c3")[0], "dec")


class ReferenceCounts(unittest.TestCase):
    def test_addref_forms(self):
        self.assertEqual(shape("8b 41 04 40 89 41 04 c3"), ("addref", {"field": 4, "ret": "eax", "type": "u32",
                                                                      "words": 0}))
        self.assertEqual(shape("ff 41 04 8b 41 04 c3")[0], "addref")
        self.assertEqual(shape("8b 41 04 83 c0 01 89 41 04 c3")[0], "addref")

    def test_addref_of_two_fields_is_not(self):
        self.assertEqual(shape("8b 41 04 40 89 41 08 c3")[0], "other")

    def test_release(self):
        # mov eax,[ecx+4]; dec eax; mov [ecx+4],eax; jne L; push 1; mov edx,[ecx]; call [edx]; xor eax,eax; L: ret
        sh, f = shape("8b 41 04 48 89 41 04 75 08 6a 01 8b 11 ff 12 33 c0 c3")
        self.assertEqual((sh, f["field"], f["type"]), ("release", 4, "u32"))

    def test_release_needs_the_deleting_call(self):
        self.assertEqual(shape("8b 41 04 48 89 41 04 75 08 6a 02 8b 11 ff 12 33 c0 c3")[0], "other")

    def test_query_interface(self):
        # mov eax,[esp+4]; cmp eax,iid; jne fail; mov eax,[esp+8]; mov [eax],ecx; mov al,1; ret 8; fail: xor al,al; ret 8
        sh, f = shape("8b 44 24 04 3d 78 56 34 12 75 0b 8b 44 24 08 89 08 b0 01 c2 08 00 32 c0 c2 08 00")
        self.assertEqual((sh, f["type"], f["params"]), ("qi", "bool", [("u32", "iid"), ("void*", "out")]))


class Containers(unittest.TestCase):
    def test_element(self):
        sh, f = shape("8b 49 08 8b 44 24 04 8b 04 81 c2 04 00")
        self.assertEqual((sh, f["field"], f["arg"], f["words"]), ("elem", 8, 0, 1))
        self.assertEqual(shape("8b 44 24 04 8b 49 08 8b 04 81 c2 04 00")[0], "elem")

    def test_count(self):
        sh, f = shape("8b 41 0c 2b 41 08 c1 f8 02 c3")
        self.assertEqual((sh, f["field"], f["scale"]), ("count", 8, 4))
        self.assertEqual(shape("8b 41 0c 2b 41 08 c3")[1]["scale"], 1)

    def test_count_of_unrelated_fields_is_not(self):
        self.assertEqual(shape("8b 41 10 2b 41 08 c1 f8 02 c3")[0], "other")

    def test_cstr(self):
        # cmp [ecx+0x18],0xf; lea eax,[ecx+4]; jbe L; mov eax,[eax]; L: ret
        self.assertEqual(shape("83 79 18 0f 8d 41 04 76 02 8b 00 c3"),
                         ("cstr", {"field": 4, "ret": "eax", "type": "char*", "words": 0}))
        self.assertEqual(shape("83 79 1c 0f 8d 41 04 76 02 8b 00 c3")[0], "other")  # not a string's capacity


class Forwards(unittest.TestCase):
    def test_field_object(self):
        sh, f = shape("8b 49 10 8b 01 ff 60 0c")
        self.assertEqual((sh, f["via"], f["field"], f["slot"]), ("fwd", "field", 0x10, 3))
        sh, f = shape("8b 49 10 8b 01 8b 50 0c ff e2")
        self.assertEqual((sh, f["via"], f["slot"]), ("fwd", "field", 3))

    def test_vtable_register_must_be_the_one_loaded(self):
        self.assertEqual(shape("8b 49 10 8b 01 ff 62 0c")[0], "other")

    def test_embedded(self):
        sh, f = shape("8b 41 10 83 c1 10 ff 20")
        self.assertEqual((sh, f["via"], f["field"], f["slot"]), ("fwd", "embedded", 0x10, 0))
        sh, f = shape("8b 41 10 8d 49 10 ff 60 08")
        self.assertEqual((sh, f["via"], f["slot"]), ("fwd", "embedded", 2))
        self.assertEqual(shape("8b 41 10 83 c1 14 ff 20")[0], "other")  # the vtable isn't the adjusted object's

    def test_this(self):
        sh, f = shape("8b 01 ff 60 20")
        self.assertEqual((sh, f["via"], f["slot"]), ("fwd", "this", 8))

    def test_null_checked(self):
        # mov ecx,[ecx+0x10]; test ecx,ecx; je L; mov eax,[ecx]; jmp [eax+8]; L: xor eax,eax; ret 4
        sh, f = shape("8b 49 10 85 c9 74 05 8b 01 ff 60 08 33 c0 c2 04 00")
        self.assertEqual((sh, f["via"], f["field"], f["slot"], f["words"]), ("fwd", "field, null-checked", 0x10, 2, 1))

    def test_tail_jump(self):
        sh, f = fd.body_shape(FakeImage({0x2000: "6a 01 " + jmp(0x2002, 0x3000)}), 0x2000)
        self.assertEqual((sh, f["target"], f["setup"]), ("tail", 0x3000, "push 1"))

    def test_other_with_a_call(self):
        self.assertEqual(shape("51 e8 00 00 00 00 59 c3"), ("other", {}))


# --------------------------------------------------------------------- thunks

class Thunks(unittest.TestCase):
    def follow(self, thunk):
        img = FakeImage({0x1000: thunk + " " + jmp(0x1000 + len(code(thunk)), 0x2000), 0x2000: "8b 41 10 c3"})
        kind, vtd, adj, body, hops = fd.follow(img, 0x1000)
        return kind, vtd, adj, body

    def test_plain(self):
        img = FakeImage({0x2000: "8b 41 10 c3"})
        self.assertEqual(fd.follow(img, 0x2000), ("plain", False, 0, 0x2000, []))

    def test_adjustor(self):
        self.assertEqual(self.follow("83 e9 08"), ("adj-0x8", False, -8, 0x2000))
        self.assertEqual(self.follow("83 c1 0c"), ("adj+0xc", False, 12, 0x2000))
        self.assertEqual(self.follow("8d 49 f8"), ("adj-0x8", False, -8, 0x2000))

    def test_vtordisp(self):
        self.assertEqual(self.follow("2b 49 fc"), ("vtd", True, 0, 0x2000))

    def test_both(self):
        self.assertEqual(self.follow("2b 49 fc 83 c1 c0"), ("vtd adj-0x40", True, -0x40, 0x2000))

    def test_chained_hops(self):
        img = FakeImage({0x1000: "2b 49 fc " + jmp(0x1003, 0x1800), 0x1800: "83 c1 c0 " + jmp(0x1803, 0x2000),
                         0x2000: "8b 41 10 c3"})
        kind, vtd, adj, body, hops = fd.follow(img, 0x1000)
        self.assertEqual((kind, adj, body, hops), ("vtd adj-0x40", -0x40, 0x2000, [0x1000, 0x1800]))

    def test_adjustment_reaches_the_field(self):
        # a face at +0x50 whose thunk subtracts 0x40: the body's +0x10 is the complete object's +0x20
        self.assertEqual(row(0, "8b 41 10 c3", face=0x50, adj=-0x40)["facts"]["field"], 0x20)


# --------------------------------------------------------------------- width

class Width(unittest.TestCase):
    def test_classes(self):
        self.assertEqual(fd.summarise_width({0x10: {"load"}}), "eax")
        self.assertEqual(fd.summarise_width({0x10: {"low"}, 0x20: {"low", "const:0"}}), "al")
        self.assertEqual(fd.summarise_width({0x10: {"low", "wide"}}), "ax")
        self.assertEqual(fd.summarise_width({0x10: {"entry"}}), "-")
        self.assertEqual(fd.summarise_width({}), "?")
        self.assertEqual(fd.summarise_width({0x10: {"load", "call"}}), "?")


# --------------------------------------------------------------------- names and pairing

class Names(unittest.TestCase):
    def test_offset_names(self):
        for n, off in (("mWord30", 0x30), ("anim0c", 0xc), ("mField820", 0x820), ("mUnknownVTable", 0), ("mPad56", 0x56)):
            self.assertTrue(fd.is_offset_name(n, off), n)
        for n, off in (("mRate", 0x20), ("flags", 0x40), ("mWord2c", 0x30)):
            self.assertFalse(fd.is_offset_name(n, off), n)

    def test_field_name_sources(self):
        fh = {0x20: ("mRate", 0x24), 0x30: ("mWord30", 0x34), 0x40: ("mInstances", 0x50)}
        fg = {0x24: ("beginTime", "float"), 0x30: ("weightOut", "float")}
        self.assertEqual(fd.field_name(0x20, 4, fh, fg), ("Rate", "header"))
        self.assertEqual(fd.field_name(0x24, 4, fh, fg), ("BeginTime", "ghidra"))
        self.assertEqual(fd.field_name(0x30, 4, fh, fg), ("WeightOut", "ghidra"))  # the header's is an offset name
        self.assertEqual(fd.field_name(0x48, 4, fh, fg), ("Instance2", "header"))
        self.assertEqual(fd.field_name(0x60, 4, fh, fg), (None, None))

    def test_offset_fallback_words(self):
        none = ({}, {})
        self.assertEqual(fd.base_name(row(0, "d9 41 3c c3"), *none), "Float3C")
        self.assertEqual(fd.base_name(row(0, "dd 41 40 c3"), *none), "Double40")
        self.assertEqual(fd.base_name(row(0, "8b 41 18 c3"), *none), "Word18")
        self.assertEqual(fd.base_name(row(0, "66 8b 41 1a c3"), *none), "Short1A")
        self.assertEqual(fd.base_name(row(0, "8a 41 40 c3"), *none), "Flag40")
        self.assertEqual(fd.base_name(row(0, "8d 41 54 c3"), *none), "Block54")
        # a zero-extending getter is named by the field's width, not the register's
        self.assertEqual(fd.base_name(row(0, "0f b6 41 40 c3"), *none), "Flag40")
        self.assertEqual(fd.base_name(row(0, "0f b7 41 1a c3"), *none), "Short1A")

    def test_property_pairs_getter_and_setter(self):
        rows = [row(0, "8b 41 20 c3"), row(1, "8b 44 24 04 89 41 20 c2 04 00")]
        p = fd.propose(rows, {0x20: ("mRate", 0x24)}, {})
        self.assertEqual(p[0][:3], ("Rate", "u32", []))
        self.assertEqual(p[1][:3], ("SetRate", "void", [("u32", "rate")]))
        p = fd.propose(rows, {}, {})
        self.assertEqual((p[0][0], p[1][0]), ("Word20", "SetWord20"))
        self.assertEqual(p[0][3], "facedigest: get of +0x20 (0x2000)")

    def test_float_property(self):
        p = fd.propose([row(4, "d9 41 3c c3"), row(5, "d9 44 24 04 d9 59 3c c2 04 00")], {}, {})
        self.assertEqual((p[4][:3], p[5][:3]), (("Float3C", "f32", []), ("SetFloat3C", "void", [("f32", "float3C")])))

    def test_names_unique_within_the_interface(self):
        rows = [row(0, "8b 41 20 c3"), row(1, "8b 41 20 c3"), row(2, "8b 41 24 c3")]
        p = fd.propose(rows, {0x20: ("mRate", 0x24)}, {})
        self.assertEqual([p[s][0] for s in range(3)], ["Rate", "Rate_1", "Word24"])
        # an existing fact's name at another slot is taken; the slot's own fact doesn't block its name
        p = fd.propose(rows[:1], {0x20: ("mRate", 0x24)}, {}, taken={5: "Rate"})
        self.assertEqual(p[0][0], "Rate_0")
        p = fd.propose(rows[:1], {0x20: ("mRate", 0x24)}, {}, taken={0: "Rate"})
        self.assertEqual(p[0][0], "Rate")

    def test_slot_named_constants_and_references(self):
        p = fd.propose([row(0, "32 c0 c3"), row(1, "c2 04 00"), row(2, "8b c1 c3"), row(3, "8b 41 04 40 89 41 04 c3"),
                        row(4, "8b 49 08 8b 44 24 04 8b 04 81 c2 04 00"), row(5, "8b 41 0c 2b 41 08 c1 f8 02 c3")],
                       {}, {})
        self.assertEqual([p[s][0] for s in range(6)],
                         ["Slot0ReturnsFalse", "Slot1Noop", "Slot2ReturnsThis", "AddRef", "Word08At", "Word08Count"])
        self.assertEqual(p[1][2], [("u32", "unused0")])
        self.assertEqual(p[4][2], [("u32", "index")])

    def test_setter_of_second_word_and_pointer_getter(self):
        p = fd.propose([row(0, "8b 44 24 08 89 41 10 c2 08 00"), row(1, "8b 41 10 c3")], {}, {0x10: ("owner", "cFoo *")})
        self.assertEqual(p[0][2], [("u32", "unused0"), ("u32", "value")])
        self.assertEqual(p[1][:2], ("Owner", "void*"))

    def test_no_fact_when_the_body_contradicts(self):
        r = row(0, "8b 44 24 04 89 41 10 c2 04 00")
        r["words"] = 0  # a setter that pops nothing reads no argument of its own
        self.assertEqual(fd.propose([r], {}, {}), {})

    def test_unsettled_and_ours_get_nothing(self):
        self.assertEqual(fd.propose([row(0, "8b 01 ff 60 20"), row(1, "51 e8 00 00 00 00 59 c3")], {}, {}), {})
        self.assertEqual(fd.propose([row(0, "8b 41 10 c3", owner="ours")], {}, {}), {})


class Agreement(unittest.TestCase):
    def test_other_implementers(self):
        prop = fd.propose([row(0, "8b 41 10 c3")], {}, {})[0]
        self.assertTrue(fd.agrees(prop, row(0, "8b 41 30 c3"), {}, {}))  # another field, same signature
        self.assertFalse(fd.agrees(prop, row(0, "d9 41 30 c3"), {}, {}))  # a float getter
        other = row(0, "51 e8 00 00 00 00 59 c3")
        other["words"] = 0
        self.assertTrue(fd.agrees(prop, other, {}, {}))
        other["words"] = 1
        self.assertFalse(fd.agrees(prop, other, {}, {}))
        setter = fd.propose([row(1, "8b 44 24 04 89 41 10 c2 04 00")], {}, {})[1]
        self.assertTrue(fd.agrees(setter, row(1, "c2 04 00"), {}, {}))  # a no-op of one word
        self.assertFalse(fd.agrees(setter, row(1, "c2 08 00"), {}, {}))
        self.assertTrue(fd.agrees(prop, {"slot": 0, "shape": "pure"}, {}, {}))


# --------------------------------------------------------------------- existing facts and the facts file

class Findings(unittest.TestCase):
    def fact(self, ret, *types):
        return {"name": "X", "ret": ret, "params": [{"type": t, "name": f"p{k}"} for k, t in enumerate(types)]}

    def test_arity_width_float(self):
        r = row(0, "8b 44 24 04 89 41 10 c2 04 00")
        self.assertEqual(fd.fact_findings(self.fact("void", "u32"), r), [])
        self.assertTrue(any(s.startswith("arity") for s in fd.fact_findings(self.fact("void", "u32", "u32"), r)))
        self.assertTrue(any(s.startswith("param 0") for s in fd.fact_findings(self.fact("void", "f32"), r)))
        r = dict(row(0, "b0 01 c3"), width="al", st0=False)
        self.assertTrue(any(s.startswith("width") for s in fd.fact_findings(self.fact("u32"), r)))
        self.assertEqual(fd.fact_findings(self.fact("bool"), r), [])
        r = dict(row(0, "d9 41 3c c3"), st0=True)
        self.assertTrue(any(s.startswith("float") for s in fd.fact_findings(self.fact("u32"), r)))
        r = dict(row(0, "8b 41 10 c3"), width="eax", st0=False)
        self.assertTrue(any(s.startswith("void") for s in fd.fact_findings(self.fact("void"), r)))


class FactsFile(unittest.TestCase):
    def test_valid_for_ifacegen(self):
        rows = [row(0, "8b 41 20 c3"), row(1, "8b 44 24 04 89 41 20 c2 04 00"), row(2, "d9 41 3c c3"),
                row(3, "32 c0 c3"), row(4, "c2 08 00"), row(5, "8b 41 20 c3"), row(6, "83 79 18 0f 8d 41 04 76 02 8b 00 c3"),
                row(7, "8b 44 24 04 3d 78 56 34 12 75 0b 8b 44 24 08 89 08 b0 01 c2 08 00 32 c0 c2 08 00")]
        props = fd.propose(rows, {0x20: ("mRate", 0x24)}, {})
        facts = [dict(fd.fact_entry("ns::cIThing", "ns::cThing", 0x50, s, p), _where=f"t.jsonl:{s}")
                 for s, p in props.items()]
        self.assertEqual(len(facts), 8)
        self.assertTrue(all(f["tentative"] and f["iface"] == "cIThing" and f["vtable"] == 0x50 for f in facts))
        classes = {"ns::cThing": {0x50: 8}}
        self.assertEqual(ifacegen.check(facts, classes), [])
        for f in facts:  # every type renders
            ifacegen.cpp_type(f["ret"], {})
            for p in f["params"]:
                ifacegen.cpp_type(p["type"], {})
        # the check bites: a slot past the vtable
        self.assertTrue(ifacegen.check(facts, {"ns::cThing": {0x50: 7}}))


if __name__ == "__main__":
    unittest.main()
