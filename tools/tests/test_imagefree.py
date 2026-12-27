#!/usr/bin/env python3
"""Tests for tools/imagefree.py on a synthetic graph: closures through a chain and a cycle, 'any' and 'only' blocker
attribution (a sole blocker, a shared one), the member-to-class-vtable edges of the lower bound and their removal, and
the image symbol keys; hub nodes for multiply defined names; dirty-source labels; symbol matching
of status names (claims, thunks, definitions elsewhere, the explicit "symbol" field); weak externals; the rows of owned
static initialisers; the classes and their byte tallies; observed indirect targets.

Run: tools/py -I tools/tests/test_imagefree.py
"""
import os
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))  # tools/
import imagefree  # noqa: E402
import noimage  # noqa: E402

X = ("address", 0x10cc288)
Y = ("original", 0x211da3)
Z = ("address", 0xd9b470)


def graph(names, edges, refs):
    """A Graph of one object with the given node names, edges (name -> names) and direct references (name -> keys)."""
    g = imagefree.Graph()
    idx = {n: g.node(0, n) for n in names}
    for a, bs in edges.items():
        g.edges[idx[a]].update(idx[b] for b in bs)
    for a, ks in refs.items():
        g.refs[idx[a]].update(ks)
    for n, i in idx.items():
        g.defs[n].append(i)
    return g, idx


def reached(g, idx, comp_bits, keys, name):
    return {keys[i] for i in imagefree.iter_bits(comp_bits[idx[name]])}


class Closures(unittest.TestCase):
    def setUp(self):
        # chain a -> b -> c -> X; cycle p -> q -> r -> p, r -> Y, s -> p; shared: both -> c and q; free -> leaf
        self.g, self.idx = graph(
            ["a", "b", "c", "p", "q", "r", "s", "both", "free", "leaf"],
            {"a": ["b"], "b": ["c"], "p": ["q"], "q": ["r"], "r": ["p"], "s": ["p"], "both": ["c", "q"],
             "free": ["leaf"]},
            {"c": [X], "r": [Y]})
        self.comp_bits, self.keys = imagefree.closures(self.g)

    def test_chain(self):
        for n in ("a", "b", "c"):
            self.assertEqual(reached(self.g, self.idx, self.comp_bits, self.keys, n), {X}, n)

    def test_cycle(self):
        # every member of the cycle reaches what any member references, and so does a node entering it
        for n in ("p", "q", "r", "s"):
            self.assertEqual(reached(self.g, self.idx, self.comp_bits, self.keys, n), {Y}, n)

    def test_union_and_free(self):
        self.assertEqual(reached(self.g, self.idx, self.comp_bits, self.keys, "both"), {X, Y})
        self.assertEqual(self.comp_bits[self.idx["free"]], 0)
        self.assertEqual(self.comp_bits[self.idx["leaf"]], 0)

    def test_attribution(self):
        # verified functions by rva: two blocked by X alone, one by Y alone, one by both, one free, one not located
        node_of = {0x100: "a", 0x200: "b", 0x300: "s", 0x400: "both", 0x500: "free"}
        sizes = {0x100: 10, 0x200: 20, 0x300: 40, 0x400: 80, 0x500: 160, 0x600: 320}

        def size(rvas):
            return sum(sizes[r] for r in rvas)

        bits = {r: self.comp_bits[self.idx[n]] for r, n in node_of.items()}
        bits[0x600] = None
        anyb, only = imagefree.attribute(bits, size)
        by = {self.keys[i]: (anyb[i], only[i]) for i in anyb}
        self.assertEqual(by[X], (10 + 20 + 80, 10 + 20))  # sole blocker of a and b; shared with Y in 'both'
        self.assertEqual(by[Y], (40 + 80, 40))
        self.assertEqual(set(by), {X, Y})  # the free and the unlocated add nothing

    def test_shared_blocker_has_no_only(self):
        bits = {0x400: self.comp_bits[self.idx["both"]]}
        anyb, only = imagefree.attribute(bits, lambda rvas: 8 * len(rvas))
        self.assertEqual(sorted(anyb.values()), [8, 8])
        self.assertFalse(any(only.values()))


class ClassEdges(unittest.TestCase):
    def test_member_reaches_own_vtable_and_is_removed(self):
        member = "?Get@cFoo@@QAEHXZ"
        free_fn = "?Helper@@YAHXZ"
        vt = "??_7cFoo@@6B@"
        other_vt = "??_7cBar@@6B@"
        g, idx = graph([member, free_fn, vt, other_vt, "slot"], {vt: ["slot"]}, {"slot": [Z]})
        before = [set(e) for e in g.edges]
        static_bits, _ = imagefree.closures(g)
        self.assertEqual(static_bits[idx[member]], 0)
        added = g.add_class_edges()
        self.assertEqual(added, {idx[member]: {idx[vt]}})  # not the free function, not another class's vtable
        lower_bits, keys = imagefree.closures(g)
        self.assertEqual({keys[i] for i in imagefree.iter_bits(lower_bits[idx[member]])}, {Z})
        self.assertEqual(lower_bits[idx[free_fn]], 0)
        g.remove_edges(added)
        self.assertEqual([set(e) for e in g.edges], before)

    def test_member_pattern(self):
        for name, scope in (("?Get@cFoo@@QAEHXZ", "cFoo"), ("??0cFoo@nS@@QAE@XZ", "cFoo@nS"),
                            ("??1cFoo@@UAE@XZ", "cFoo"), ("?Run@cFoo@nS@@MAEXXZ", "cFoo@nS"),
                            ("??4cFoo@@QAEAAV0@ABV0@@Z", "cFoo"), ("??_GcFoo@@UAEPAXI@Z", "cFoo")):
            m = imagefree.MEMBER.match(name)
            self.assertIsNotNone(m, name)
            self.assertEqual(m.group(1), scope, name)
        for name in ("?Helper@@YAHXZ", "?Make@cFoo@@SAPAV1@XZ", "??_7cFoo@@6B@"):  # free, static member, vtable
            self.assertIsNone(imagefree.MEMBER.match(name), name)


class ImageKeys(unittest.TestCase):
    def test_keys(self):
        self.assertEqual(imagefree.image_key(noimage.GAME_BASE_SYMBOL, 0x10cc288, set()), X)
        self.assertEqual(imagefree.image_key(noimage.GAME_BASE_SYMBOL, 0, set()), ("address", 0))
        self.assertEqual(imagefree.image_key("_ts2_rva_d9b470", 4, set()), ("address", 0xd9b474))
        self.assertIsNone(imagefree.image_key("_ts2_rva_d9b470", 0, {"_ts2_rva_d9b470"}))  # an owned static we define
        self.assertIsNone(imagefree.image_key("?Helper@@YAHXZ", 0, set()))


class Hubs(unittest.TestCase):
    def test_multiply_defined_name_is_one_node(self):
        g = imagefree.Graph()
        a, b, c = g.node(0, "a"), g.node(1, "copy"), g.node(2, "copy")
        g.defs["copy"] += [b, c]
        hub = g.definitions("copy")
        self.assertEqual(g.definitions("copy"), hub)  # one hub per name
        self.assertEqual(g.edges[hub[0]], {b, c})
        g.edges[a].update(hub)
        g.refs[c].add(X)
        comp_bits, keys = imagefree.closures(g)
        self.assertEqual({keys[i] for i in imagefree.iter_bits(comp_bits[a])}, {X})  # the worst copy counts

    def test_shared_name_dirty_only_when_every_copy_is(self):
        g = imagefree.Graph()
        one, two = g.node(0, "copy"), g.node(1, "copy")
        only = g.node(0, "own")
        g.defs["copy"] += [one, two]
        g.definitions("copy")
        g.external_names[one].append("?copy@@YAXXZ")
        g.external_names[two].append("?copy@@YAXXZ")
        g.defs["?copy@@YAXXZ"] += [one, two]
        imagefree.label_dirty(g, {0: ["src/a.cpp"]})
        self.assertEqual(g.refs[one], set())
        self.assertEqual(g.refs[only], {("dirty", "src/a.cpp")})
        imagefree.label_dirty(g, {0: ["src/a.cpp"], 1: ["src/b.cpp"]})
        self.assertEqual(g.refs[two], {("dirty", "src/b.cpp")})


class SymbolNames(unittest.TestCase):
    def test_status_names(self):
        t = imagefree.status_target
        self.assertEqual(t("cFoo::Get"), (("cFoo", "Get"), False))
        self.assertEqual(t("cFoo::Get (slot 3, shared)"), (("cFoo", "Get"), False))
        self.assertEqual(t("cFoo::~cFoo (scalar deleting destructor)"), (("cFoo", "~cFoo"), True))
        for name in ("cFoo::vf9", "FUN_00401000", "static initialiser of table", "cFoo<int>::Get", "", None):
            self.assertIsNone(t(name), name)

    def test_status_names_with_a_signature(self):
        t = imagefree.status_target
        for name in ("cFoo::Bar(int)", "cFoo::Bar(int, float)", "cFoo::Bar(int) const",
                     "cFoo::Bar(void (*)(int), cBox<int> &) (slot 3: ret 8)"):
            self.assertEqual(t(name), (("cFoo", "Bar"), False), name)
        self.assertEqual(t("cFoo::cFoo(const cFoo &)"), (("cFoo", "cFoo"), False))
        for name in ("cFoo registration RegisterX", "cFoo<T>::Get", "cFoo<T>::Get(int)", "cFoo::vf3", "cFoo::vf3(int)",
                     "cFoo::Bar(int", "cFoo::Bar(int) and its twin", "cFoo::Bar(int)::Local", "cFoo::Bar<int>(int)"):
            self.assertIsNone(t(name), name)

    def test_status_names_of_deleting_destructors(self):
        t = imagefree.status_target
        for name in ("cFoo::`scalar deleting destructor'", "cFoo::`vector deleting destructor'(unsigned int)",
                     "cFoo::DeletingDestructor", "cFoo::DeletingDestructor (slot 3)", "cFoo::~cFoo (deleting, slot 0)"):
            self.assertEqual(t(name), (("cFoo", "~cFoo"), True), name)
        self.assertEqual(t("nS::cFoo::DeletingDestructor"), (("nS", "cFoo", "~cFoo"), True))
        self.assertEqual(t("cFoo::~cFoo()"), (("cFoo", "~cFoo"), False))
        for name in ("cFoo::DeletingDestructor_thunk0c", "cFoo deleting destructor (slot 0)",
                     "cFoo<int>::`scalar deleting destructor'"):
            self.assertNotEqual(t(name), (("cFoo", "~cFoo"), True), name)

    def test_status_names_of_operators(self):
        t = imagefree.status_target
        for op in ("==", "=", "()", "[]", "<", "<<", "<<=", "->", "+=", "!="):
            self.assertEqual(t(f"cFoo::operator{op}"), (("cFoo", "operator" + op), False), op)
            self.assertEqual(t(f"cFoo::operator{op}(const cFoo &) (__thiscall)"), (("cFoo", "operator" + op), False), op)
        self.assertEqual(t("cFoo::operator new (0x34 bytes)"), (("cFoo", "operator new"), False))
        self.assertEqual(t("cFoo::operator delete[]"), (("cFoo", "operator delete[]"), False))
        self.assertEqual(t("operator==(CoatShape)"), (("operator==",), False))
        for name in ("cBox<T>::operator=", "cFoo factory (operator new 0x160)", "cFoo operator new (pool)"):
            self.assertIsNone(t(name), name)

    def test_symbols(self):
        t = imagefree.symbol_target
        self.assertEqual(t("?Get@cFoo@nS@@QAEHXZ"), (("nS", "cFoo", "Get"), False))
        self.assertEqual(t("??0cFoo@@QAE@XZ"), (("cFoo", "cFoo"), False))
        self.assertEqual(t("??1cFoo@@UAE@XZ"), (("cFoo", "~cFoo"), False))
        self.assertEqual(t("??_GcFoo@@UAEPAXI@Z"), (("cFoo", "~cFoo"), True))
        self.assertEqual(t("?Helper@?A0x1234abcd@@YAHXZ"), (("Helper",), False))
        self.assertEqual(t("?cFoo@0@@QAEXXZ"), (("cFoo", "cFoo"), False))  # back-reference
        for name in ("?Get@?$cFoo@H@@QAEHXZ", "??_7cFoo@@6B@", "_main", "??4?$cFoo@H@@QAEAAV0@ABV0@@Z",
                     "??__EkTable@@YAXXZ", "??_R4cFoo@@6B@", "??BcFoo@@QBEHXZ"):  # a vtable, initialiser, RTTI, conversion
            self.assertIsNone(t(name), name)

    def test_operator_symbols(self):
        t = imagefree.symbol_target
        for name, op in (("??4cFoo@@QAEAAV0@ABV0@@Z", "="), ("??8cFoo@@QBE_NABV0@@Z", "=="), ("??9cFoo@@QBE_NABV0@@Z", "!="),
                         ("??RcFoo@@QBE_NHH@Z", "()"), ("??AcFoo@@QAEAAHI@Z", "[]"), ("??McFoo@@QBE_NABV0@@Z", "<"),
                         ("??2cFoo@@SAPAXI@Z", " new"), ("??_VcFoo@@SAXPAX@Z", " delete[]"), ("??YcFoo@@QAEAAV0@H@Z", "+=")):
            self.assertEqual(t(name), (("cFoo", "operator" + op), False), name)
        self.assertEqual(t("??RLess@nS@@QBE_NHH@Z"), (("nS", "Less", "operator()"), False))
        self.assertEqual(t("??8@YA_NABUcFoo@@0@Z"), (("operator==",), False))  # a free function
        self.assertEqual(t("??8nS@@YA_NABUcFoo@0@0@Z"), (("nS", "operator=="), False))

    def test_thunks_are_flagged(self):
        for name in ("?Get@cFoo@@W3AEHXZ", "??_EcFoo@@W3AEPAXI@Z", "?Get@cFoo@@G3AEHXZ", "?Get@cFoo@@O3AEHXZ",
                     "?Get@cFoo@@$4PPPPPPPM@A@AEHXZ", "??8cFoo@@W3BE_NABV0@@Z"):
            self.assertTrue(imagefree.is_thunk(name), name)
        for name in ("?Get@cFoo@@QAEHXZ", "?Get@cFoo@@UAEHXZ", "?Helper@@YAHXZ", "??8cFoo@@QBE_NABV0@@Z", "_main"):
            self.assertFalse(imagefree.is_thunk(name), name)

    def test_match(self):
        m = imagefree.names_match
        have = (("nS", "cFoo", "Get"), False)
        self.assertTrue(m((("cFoo", "Get"), False), have))
        self.assertTrue(m(have, have))
        self.assertFalse(m((("Get",), False), have))  # a bare method name is not enough
        self.assertFalse(m((("cBar", "Get"), False), have))
        self.assertFalse(m((("cFoo", "Get"), True), have))


class MissingObjects(unittest.TestCase):
    def test_tracked_core_source_without_object(self):
        tracked = ["src/a/X.cpp", "src/a/Y.size.cpp", "src/a/X.h", "src/hook/tables/t.cpp", "standalone/o.cpp"]
        built = [Path("b/ts2core.dir/Release/src/a/X.obj")]
        self.assertEqual(imagefree.missing_objects(tracked, built), ["src/a/Y.size.cpp"])
        built.append(Path("b/ts2core.dir/Release/src/a/Y.size.obj"))
        self.assertEqual(imagefree.missing_objects(tracked, built), [])


class DirtySources(unittest.TestCase):
    def test_own_companion_include_and_infrastructure(self):
        clean, dirty = {}, {"slot": 1}
        shape = {"src/a.cpp": clean, "src/a.h": dirty, "src/b.cpp": clean, "src/c.cpp": clean,
                 "src/game/g.h": dirty, "src/game/g.cpp": dirty, "src/d.cpp": clean}
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / "src"
            (src / "game").mkdir(parents=True)
            for name, text in (("a.h", ""), ("game/g.h", ""), ("a.cpp", ""), ("b.cpp", '#include "a.h"\n'),
                               ("c.cpp", '#include "game/g.h"\n'), ("d.cpp", "")):
                (src / name).write_text(text)
            out = imagefree.dirty_sources(shape, ["src/a.cpp", "src/b.cpp", "src/c.cpp", "src/d.cpp",
                                                  "src/game/g.cpp"], Path(tmp))
        self.assertEqual(out, {"src/a.cpp": ["src/a.h"]})  # the companion only; includes are a diagnostic
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / "src"
            src.mkdir()
            (src / "b.cpp").write_text('#include "a.h"\n')
            (src / "a.h").write_text("")
            self.assertEqual(imagefree.dirty_sources({"src/a.h": dirty, "src/b.cpp": clean}, ["src/b.cpp"], Path(tmp)), {})
            self.assertEqual(imagefree.dirty_sources({"src/a.h": dirty, "src/b.cpp": clean}, ["src/b.cpp"], Path(tmp),
                                                     includes=True), {"src/b.cpp": ["src/a.h"]})
        with tempfile.TemporaryDirectory() as tmp:  # no shape row for the .cpp: its companion header still counts
            self.assertEqual(imagefree.dirty_sources({"src/e.h": dirty}, ["src/e.cpp"], Path(tmp)),
                             {"src/e.cpp": ["src/e.h"]})


class Classes(unittest.TestCase):
    def test_classify_and_tally_add_up(self):
        verified = [0x10, 0x20, 0x30, 0x40, 0x50]
        image = {0x10: 0, 0x20: 0, 0x30: 1, 0x40: None, 0x50: 0}
        dirty = {0x10: 0, 0x20: 2, 0x30: 0, 0x40: None, 0x50: 0}
        own_clean = {0x10, 0x20, 0x30, 0x40}  # 0x50's own file is dirty
        cls = imagefree.classify(verified, image, dirty, own_clean)
        self.assertEqual([cls[r] for r in verified], ["clean_image_free", "image_free_dirty_dep", "blocked",
                                                       "unlocated", "image_free_dirty_dep"])
        funcs = {hex(r): {"rva": hex(r), "size": 8} for r in verified}
        t = imagefree.tally(funcs, set(funcs), verified, cls, own_clean, {0x10, 0x20, 0x30})
        self.assertEqual(t["verified_bytes"], 40)
        self.assertEqual(sum(t[c + "_bytes"] for c in imagefree.CLASSES), t["verified_bytes"])
        self.assertEqual(t["image_free_bytes"], 24)
        self.assertEqual(t["file_clean_bytes"] + t["dirty_file_bytes"], t["verified_bytes"])
        self.assertEqual(t["dirty_file_bytes"], 8)
        self.assertEqual(t["virtual_ready_bytes"], 8)
        self.assertEqual(t["image_free_virtual_ready_bytes"], 16)


class Indirect(unittest.TestCase):
    def test_targets_not_ours(self):
        rows = [{"function": "0x100", "targets": {"0x200": 3, "0x300": 4, "0x999": 5}},
                {"function": "0x100", "targets": {"0x200": 1}},
                {"targets": {"0x200": 7}}]  # no containing function
        got = imagefree.indirect_targets(rows, {"0x300"}, {"0x100": 1, "0x200": 1, "0x300": 1})
        self.assertEqual({r: dict(c) for r, c in got.items()}, {0x100: {0x200: 4}})


class SharedUnits(unittest.TestCase):
    """COMDAT, literal-pool and EH attribution (the WinMain.h leak: a literal pool named '.rdata' was coupled into an
    object's initialiser hub)."""

    def build(self):
        g = imagefree.Graph()
        g.coupled[0] = []
        init = g.node(0, ".CRT$XCU")
        g.coupled[0].append(init)
        own = g.node(0, "own")
        lit = g.node(0, ".rdata")  # a literal pool, named by its section
        shared = g.node(0, "shared")
        eh = g.node(0, "shared$eh")
        clean_copy = g.node(1, "shared")
        for n, names in ((lit, ["??_C@_0A@abc@"]), (shared, ["?f@@YAXXZ"]), (clean_copy, ["?f@@YAXXZ"])):
            g.external_names[n].extend(names)
            for s in names:
                g.defs[s].append(n)
        g.assoc_parent[eh] = shared
        g.section_of[eh] = ".xdata"
        g.link_hubs = None
        return g, dict(init=init, own=own, lit=lit, shared=shared, eh=eh, clean=clean_copy)

    def test_literal_and_shared_not_coupled_to_initialiser_hub(self):
        g, n = self.build()
        g.pending = []
        g.link()
        hub = next(v for v in g.synthetic)
        for name in ("lit", "shared", "eh"):
            self.assertNotIn(hub, g.edges[n[name]], name)
        self.assertIn(hub, g.edges[n["own"]])

    def test_unit_classification_by_symbols(self):
        g, n = self.build()
        self.assertTrue(g.is_literal(n["lit"]))
        self.assertTrue(g.is_shared(n["lit"]) is False)  # one copy here
        self.assertTrue(g.is_shared(n["shared"]))
        self.assertTrue(g.is_shared(n["eh"]))  # an associative child is one unit with its parent
        self.assertFalse(g.is_shared(n["own"]))

    def test_dirty_never_reaches_literals_hubs_or_shared_eh(self):
        g, n = self.build()
        g.pending = []
        g.link()
        imagefree.label_dirty(g, {0: ["src/WinMain.h"]})
        self.assertEqual(g.refs[n["own"]], {("dirty", "src/WinMain.h")})
        for name in ("lit", "shared", "eh"):
            self.assertEqual(g.refs[n[name]], set(), name)
        for v in g.synthetic:
            self.assertEqual(g.refs[v], set())

    def test_every_cause_is_kept(self):
        g, n = self.build()
        imagefree.label_dirty(g, {0: ["src/a.cpp", "src/a.h"]})
        self.assertEqual(g.refs[n["own"]], {("dirty", "src/a.cpp"), ("dirty", "src/a.h")})


class Unique(unittest.TestCase):
    def test_overlapping_records_count_each_byte_once(self):
        funcs = {"0x100": {"size": 0x20}, "0x110": {"size": 0x20}, "0x200": {"size": 0x10}}
        own = set(funcs)
        covered = imagefree.byte_measure(funcs, own)
        self.assertEqual(covered([0x100, 0x110]), 0x30)  # 0x100..0x130
        self.assertEqual(covered([0x100, 0x110, 0x200]), 0x40)
        bits = {0x100: 1, 0x110: 1, 0x200: 2}
        anyb, only = imagefree.attribute(bits, covered)
        self.assertEqual(anyb[0], 0x30)
        self.assertEqual(only[1], 0x10)


class NinjaManifest(unittest.TestCase):
    def tree(self, root):
        b = Path(root)
        (b / "CMakeFiles" / "impl-Release.ninja").parent.mkdir(parents=True)
        (b / "build.ninja").write_text("# manifest\n", encoding="utf-8")
        (b / "CMakeFiles" / "impl-Release.ninja").write_text(
            "build CMakeFiles/ts2core.dir/Release/src/a.cpp.obj: CXX_COMPILER__ts2core_unscanned_Release a.cpp\n"
            "build CMakeFiles/ts2core.dir/Release/src/gone.cpp.obj: CXX_COMPILER__ts2core_unscanned_Release g.cpp\n"
            "build CMakeFiles/ts2hooktables.dir/Release/src/hook/tables/t.cpp.obj: "
            "CXX_COMPILER__ts2hooktables_unscanned_Release t.cpp\n"
            "build CMakeFiles/render_object.dir/Release/standalone/owned_statics.cpp.obj: "
            "CXX_COMPILER__render_object_unscanned_Release o.cpp\n", encoding="utf-8")
        for rel in ("src/a.cpp.obj", "src/obsolete.cpp.obj"):
            p = b / "CMakeFiles" / "ts2core.dir" / "Release" / rel
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(b"")
        for p in (b / "CMakeFiles/ts2hooktables.dir/Release/src/hook/tables/t.cpp.obj",
                  b / "CMakeFiles/render_object.dir/Release/standalone/owned_statics.cpp.obj"):
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(b"")
        return b

    def test_manifest_filters_obsolete_objects(self):
        with tempfile.TemporaryDirectory() as d:
            b = self.tree(d)
            core, hooks, owned, absent = imagefree.active_objects(b, "Release")
            self.assertEqual([p.name for p in core], ["a.cpp.obj"])  # obsolete.cpp.obj is not in the manifest
            self.assertEqual([p.name for p in hooks], ["t.cpp.obj"])
            self.assertEqual([p.name for p in owned], ["owned_statics.cpp.obj"])
            self.assertEqual([p.name for p in absent], ["gone.cpp.obj"])

    def test_a_group_s_owned_statics_are_owned_objects(self):
        with tempfile.TemporaryDirectory() as d:
            b = self.tree(d)
            rel = "CMakeFiles/render_object.dir/Release/standalone/owned_statics/cFoo.cpp.obj"
            (b / rel).parent.mkdir(parents=True)
            (b / rel).write_bytes(b"")
            with open(b / "CMakeFiles" / "impl-Release.ninja", "a", encoding="utf-8") as manifest:
                manifest.write(f"build {rel}: CXX_COMPILER__render_object_unscanned_Release f.cpp\n"
                               f"build {rel.replace('cFoo', 'cGone')}: CXX_COMPILER__render_object_unscanned_Release g.cpp\n")
            _, _, owned, absent = imagefree.active_objects(b, "Release")
            self.assertEqual([p.name for p in owned], ["cFoo.cpp.obj", "owned_statics.cpp.obj"])
            self.assertEqual([p.name for p in absent], ["gone.cpp.obj"])  # a program not built yet is no missing object
            with mock.patch.object(imagefree, "manifest_objects", return_value=None):
                _, _, owned, _ = imagefree.active_objects(b, "Release")
            self.assertEqual([p.name for p in owned], ["cFoo.cpp.obj", "owned_statics.cpp.obj"])

    def test_no_manifest_returns_none(self):
        with tempfile.TemporaryDirectory() as d:
            self.assertIsNone(imagefree.manifest_objects(d, "Release"))


class DepsLog(unittest.TestCase):
    def log(self, path, version, records):
        import struct
        out = b"# ninjadeps\n" + struct.pack("<i", version)
        for kind, payload in records:
            if kind == "path":
                raw = payload.encode() + b"\0" * (-len(payload) % 4) + struct.pack("<I", 0)  # padding, checksum word
                out += struct.pack("<I", len(raw)) + raw
            else:
                words = struct.pack(f"<{len(payload)}i", *payload)
                out += struct.pack("<I", len(words) | 0x80000000) + words
        Path(path).write_bytes(out)

    def test_parse_and_header_staleness(self):
        with tempfile.TemporaryDirectory() as d:
            build = Path(d) / "build"
            src = Path(d) / "src"
            build.mkdir()
            src.mkdir()
            obj = build / "x.obj"
            obj.write_bytes(b"")
            hdr = src / "h.h"
            hdr.write_text("", encoding="utf-8")
            os.utime(obj, (1000, 1000))
            os.utime(hdr, (2000, 2000))
            self.log(build / ".ninja_deps", 4, [
                ("path", "x.obj"), ("path", str(hdr).replace("\\", "/")),
                ("deps", [0, 0, 0, 1])])
            got = imagefree.read_deps_log(build / ".ninja_deps")
            self.assertEqual(got, {"x.obj": [str(hdr).replace("\\", "/")]})
            newer = imagefree.header_newer(build, [obj], {obj: 1000}, Path(d))
            self.assertEqual(list(newer), ["src/h.h"])
            self.assertEqual(imagefree.header_newer(build, [obj], {obj: 3000}, Path(d)), {})

    def test_relative_dependencies_resolve_against_the_build_directory(self):
        # ninja stores "../src/h.h" for a build directory beside src/
        with tempfile.TemporaryDirectory() as d:
            build = Path(d) / "build"
            (Path(d) / "src").mkdir()
            build.mkdir()
            obj = build / "x.obj"
            obj.write_bytes(b"")
            hdr = Path(d) / "src" / "h.h"
            hdr.write_text("", encoding="utf-8")
            os.utime(obj, (1000, 1000))
            os.utime(hdr, (2000, 2000))
            self.log(build / ".ninja_deps", 4, [
                ("path", "x.obj"), ("path", "../src/h.h"), ("path", "../build/gen.h"), ("deps", [0, 0, 0, 1, 2])])
            self.assertEqual(list(imagefree.header_newer(build, [obj], {obj: 1000}, Path(d))), ["src/h.h"])
            self.assertEqual(imagefree.header_newer(build, [obj], {obj: 3000}, Path(d)), {})

    def test_unknown_format(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / ".ninja_deps"
            p.write_bytes(b"garbage")
            self.assertEqual(imagefree.read_deps_log(p), {})
            self.assertEqual(imagefree.read_deps_log(Path(d) / "none"), {})


class OwnedProviders(unittest.TestCase):
    def test_both_providers_are_required(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            objs = []
            for n in ("owned_statics.obj",):
                p = root / "render_object.dir" / "Release" / "standalone" / n
                p.parent.mkdir(parents=True)
                p.write_bytes(b"")
                objs.append(p)
            g = imagefree.Graph()
            g.objects = [(str(p), "owned") for p in objs]
            prov = imagefree.provenance(root, "Release", root, g)
            self.assertEqual(prov["missing_owned"], ["owned_graphics.obj"])
            self.assertFalse(prov["owned_graphics"])
            self.assertTrue(prov["owned_statics"])
            p = root / "lot_geometry.dir" / "Release" / "standalone" / "owned_graphics.obj"
            p.parent.mkdir(parents=True)
            p.write_bytes(b"")
            g.objects.append((str(p), "owned"))
            prov = imagefree.provenance(root, "Release", root, g)
            self.assertEqual(prov["missing_owned"], [])
            self.assertTrue(prov["owned_graphics"])


class HooksOnlySources(unittest.TestCase):
    def test_measured_source(self):
        self.assertFalse(imagefree.measured_source("src/hook/trap_table.cpp"))
        self.assertFalse(imagefree.measured_source("src/hook/hooks.cpp"))
        self.assertTrue(imagefree.measured_source("src/hook/registry.cpp"))
        self.assertTrue(imagefree.measured_source("src/hook/tables/t.cpp"))
        self.assertTrue(imagefree.measured_source("src/hook/slottrace.h"))
        self.assertTrue(imagefree.measured_source("src/ts/X.cpp"))

    def test_newer_trap_table_is_not_stale_but_newer_core_source_is(self):
        import subprocess
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            for rel in ("src/ts/X.cpp", "src/hook/trap_table.cpp"):
                (root / rel).parent.mkdir(parents=True, exist_ok=True)
                (root / rel).write_text("//")
            subprocess.run(["git", "-C", str(root), "init", "-q"], check=True)
            subprocess.run(["git", "-C", str(root), "add", "."], check=True)
            obj = root / "b" / "ts2core.dir" / "Release" / "src" / "ts" / "X.obj"
            obj.parent.mkdir(parents=True)
            obj.write_bytes(b"")
            os.utime(obj, (2000, 2000))
            os.utime(root / "src/ts/X.cpp", (1000, 1000))
            os.utime(root / "src/hook/trap_table.cpp", (3000, 3000))
            g = imagefree.Graph()
            g.objects = [(str(obj), "core")]
            prov = imagefree.provenance(root / "b", "Release", root, g)
            self.assertEqual(prov["newer_sources"], [])
            self.assertFalse(prov["stale"])
            os.utime(root / "src/ts/X.cpp", (4000, 4000))
            prov = imagefree.provenance(root / "b", "Release", root, g)
            self.assertTrue(prov["stale"])
            self.assertEqual(prov["newer_sources"], ["src/ts/X.cpp"])


class SymbolMatching(unittest.TestCase):
    def setup(self, funcs_by_obj):
        """A graph of core objects src/<name>.obj, each defining the given {mangled name: ...} functions."""
        g = imagefree.Graph()
        nodes = {}
        for oi, (stem, names) in enumerate(funcs_by_obj.items()):
            g.objects.append((f"build/CMakeFiles/ts2core.dir/Release/src/{stem}.obj", "core"))
            symbols = {}
            for i, name in enumerate(names):
                n = g.node(oi, name)
                symbols[i] = (name, 0, 1, 0x20, 2)
                g.locate[(oi, i)] = n
                g.external_names[n].append(name)
                g.defs[name].append(n)
                nodes[(stem, name)] = n
            g.parsed.append(([], symbols))
        return g, nodes

    def entry(self, name, src):
        return {"name": name, "src": src}

    def test_unique_match(self):
        g, n = self.setup({"cFoo": ["?Get@cFoo@@QAEHXZ", "?Set@cFoo@@QAEXH@Z"]})
        got = imagefree.symbol_matches(g, {0x10: self.entry("cFoo::Get", "src/cFoo.cpp")}, [0x10], set())
        self.assertEqual(got, {0x10: {n[("cFoo", "?Get@cFoo@@QAEHXZ")]}})

    def test_overloads_are_ambiguous(self):
        g, n = self.setup({"cFoo": ["?Get@cFoo@@QAEHXZ", "?Get@cFoo@@QAEHH@Z"]})
        got = imagefree.symbol_matches(g, {0x10: self.entry("cFoo::Get", "src/cFoo.cpp")}, [0x10], set())
        self.assertEqual(got, {})

    def test_competing_claims_match_neither(self):
        g, _ = self.setup({"cFoo": ["?Get@cFoo@@QAEHXZ"]})
        status = {0x10: self.entry("cFoo::Get", "src/cFoo.cpp"), 0x20: self.entry("cFoo::Get", "src/cFoo.cpp")}
        self.assertEqual(imagefree.symbol_matches(g, status, [0x10, 0x20], set()), {})

    def test_header_falls_back_to_the_class_cpp(self):
        g, n = self.setup({"cFoo": ["?Get@cFoo@@QAEHXZ"]})
        got = imagefree.symbol_matches(g, {0x10: self.entry("cFoo::Get", "src/cFoo.h")}, [0x10], set())
        self.assertEqual(set(got), {0x10})
        self.assertEqual(imagefree.symbol_matches(g, {0x10: self.entry("cFoo::Get", "src/cBar.h")}, [0x10], set()), {})

    def test_taken_nodes_are_refused(self):
        g, n = self.setup({"cFoo": ["?Get@cFoo@@QAEHXZ"]})
        node = n[("cFoo", "?Get@cFoo@@QAEHXZ")]
        self.assertEqual(imagefree.symbol_matches(
            g, {0x10: self.entry("cFoo::Get", "src/cFoo.cpp")}, [0x10], {node}), {})

    def test_duplicate_definitions_give_every_copy_and_must_not_overlap(self):
        g, n = self.setup({"cFoo": ["?Get@cFoo@@QAEHXZ"], "cBar": ["?Get@cFoo@@QAEHXZ"]})
        copies = {n[("cFoo", "?Get@cFoo@@QAEHXZ")], n[("cBar", "?Get@cFoo@@QAEHXZ")]}
        got = imagefree.symbol_matches(g, {0x10: self.entry("cFoo::Get", "src/cFoo.cpp")}, [0x10], set())
        self.assertEqual(got, {0x10: copies})
        # the same definition named from two sources: neither is located
        status = {0x10: self.entry("cFoo::Get", "src/cFoo.cpp"), 0x20: self.entry("cFoo::Get", "src/cBar.cpp")}
        self.assertEqual(imagefree.symbol_matches(g, status, [0x10, 0x20], set()), {})

    GET, GET_INT = "?Get@cFoo@@QAEHXZ", "?Get@cFoo@@QAEHH@Z"
    TWO = {0x10: {"name": "cFoo::Get", "src": "src/cFoo.cpp"}, 0x20: {"name": "cFoo::Get", "src": "src/cFoo.cpp"}}

    def test_claim_discounted_when_the_other_entry_owns_a_symbol(self):
        g, n = self.setup({"cFoo": [self.GET, self.GET_INT]})
        first = {n[("cFoo", self.GET)]}
        got = imagefree.symbol_matches(g, self.TWO, [0x20], first, {0x10: first})
        self.assertEqual(got, {0x20: {n[("cFoo", self.GET_INT)]}})

    def test_claim_kept_when_the_other_entry_is_located_elsewhere(self):
        g, n = self.setup({"cFoo": [self.GET], "adapters": ["?Get_Adapter@@YIHPAX@Z"]})
        elsewhere = {n[("adapters", "?Get_Adapter@@YIHPAX@Z")]}
        self.assertEqual(imagefree.symbol_matches(g, self.TWO, [0x20], elsewhere, {0x10: elsewhere}), {})

    def test_claim_kept_for_an_entry_that_is_not_located(self):
        g, n = self.setup({"cFoo": [self.GET, self.GET_INT]})
        self.assertEqual(imagefree.symbol_matches(g, self.TWO, [0x20], {n[("cFoo", self.GET)]}), {})

    def test_thunks_are_not_candidates(self):
        g, n = self.setup({"cFoo": ["?Get@cFoo@@W3AEHXZ", "?Get@cFoo@@UAEHXZ"]})
        got = imagefree.symbol_matches(g, {0x10: self.entry("cFoo::Get", "src/cFoo.cpp")}, [0x10], set())
        self.assertEqual(got, {0x10: {n[("cFoo", "?Get@cFoo@@UAEHXZ")]}})

    def test_global_unique_definition(self):
        status = {0x10: self.entry("cFoo::Get", "src/cFoo.cpp")}
        objects = {"cFoo": ["?Set@cFoo@@QAEXH@Z"], "cBar": [self.GET], "cBaz": [self.GET]}
        g, n = self.setup(objects)
        copies = {n[("cBar", self.GET)], n[("cBaz", self.GET)]}
        self.assertEqual(imagefree.symbol_matches(g, status, [0x10], set()), {0x10: copies})
        self.assertEqual(imagefree.symbol_matches(g, status, [0x10], copies), {})  # another entry's already
        # another entry of that name, whatever its source, may be the one meant
        claimed = {**status, 0x20: self.entry("cFoo::Get", "src/cQux.cpp")}
        self.assertEqual(imagefree.symbol_matches(g, claimed, [0x10], set()), {})
        g, _ = self.setup({**objects, "cQux": [self.GET_INT]})  # a second decorated spelling
        self.assertEqual(imagefree.symbol_matches(g, status, [0x10], set()), {})

    def test_same_named_statics_are_not_one_definition(self):
        g, _ = self.setup({"cFoo": [], "cBar": ["?Helper@@YAHXZ"], "cBaz": ["?Helper@@YAHXZ"]})
        for _, symbols in g.parsed:
            symbols.update({i: s[:4] + (3,) for i, s in symbols.items()})
        got = imagefree.symbol_matches(g, {0x10: self.entry("Helper", "src/cFoo.cpp")}, [0x10], set())
        self.assertEqual(got, {})

    def test_explicit_symbol_may_share_a_definition(self):
        g, n = self.setup({"cFoo": ["?ApplyDefaults@cFoo@@QAEXXZ"], "cBar": [self.GET]})
        status = {0x10: self.entry("cFoo::ApplyDefaultFog", "src/cFoo.cpp"),
                  0x20: self.entry("cFoo::ApplyDefaultLight", "src/cFoo.cpp")}
        self.assertEqual(imagefree.explicit_matches(g, status, [0x10, 0x20]), {})
        shared = {n[("cFoo", "?ApplyDefaults@cFoo@@QAEXXZ")]}
        for symbol in ("cFoo::ApplyDefaults", "?ApplyDefaults@cFoo@@QAEXXZ"):
            mapped = {r: {**e, "symbol": symbol} for r, e in status.items()}
            self.assertEqual(imagefree.explicit_matches(g, mapped, [0x10, 0x20]), {0x10: shared, 0x20: shared}, symbol)
        for symbol, found in (("cFoo::Get", {n[("cBar", self.GET)]}), ("cFoo::Gone", None), ("?Gone@@YAXXZ", None)):
            got = imagefree.explicit_matches(g, {0x10: {**status[0x10], "symbol": symbol}}, [0x10])
            self.assertEqual(got, {0x10: found} if found else {}, symbol)  # another object's, or nothing

    def test_explicit_symbol_problems(self):
        def problems(symbol, core=()):
            entries = [("g.jsonl", {"rva": "0x10", **self.entry("x", "src/cFoo.cpp"), "symbol": symbol})]
            with mock.patch.object(imagefree, "active_objects", return_value=(list(core), [], [], [])):
                return imagefree.symbol_problems(entries)
        for symbol in ("cFoo<int>::Get", "the shared body", "", 5):
            malformed, unresolved = problems(symbol)
            self.assertEqual((len(malformed), unresolved), (1, []), symbol)
        self.assertEqual(problems("cFoo::Get"), ([], None))  # no build to look in
        with tempfile.TemporaryDirectory() as d:
            obj = Path(d) / "ts2core.dir" / "Release" / "src" / "cFoo.obj"
            obj.parent.mkdir(parents=True)
            obj.write_bytes(coff([("?Get@cFoo@@QAEHXZ", 1, 0x20, 2, b"")]))
            self.assertEqual(problems("cFoo::Get", [obj]), ([], []))
            malformed, unresolved = problems("cFoo::Set", [obj])
            self.assertEqual((malformed, len(unresolved)), ([], 1))


def coff(symbols, sections=((".text$mn", 0x60500020 | 0x1000, b"\xc3"),)):
    """A COFF object's bytes. symbols: (name, section number, type, storage class, auxiliary records' bytes)."""
    strings, table = b"", b""
    for name, secnum, typ, cls, aux in symbols:
        raw = name.encode()
        if len(raw) > 8:
            raw, strings = struct.pack("<II", 0, 4 + len(strings)), strings + raw + b"\0"
        table += raw.ljust(8, b"\0") + struct.pack("<IhHBB", 0, secnum, typ, cls, len(aux) // 18) + aux
    at = 20 + 40 * len(sections)
    headers, bodies = b"", b""
    for name, chars, raw in sections:
        headers += name.encode().ljust(8, b"\0") + struct.pack("<IIIIIIHHI", 0, 0, len(raw), at + len(bodies), 0, 0, 0,
                                                               0, chars)
        bodies += raw
    return (struct.pack("<HHIIIHH", 0x14C, len(sections), 0, at + len(bodies), len(table) // 18, 0, 0) + headers + bodies
            + table + struct.pack("<I", 4 + len(strings)) + strings)


class WeakExternals(unittest.TestCase):
    VECTOR, SCALAR = "??_EcFoo@@UAEPAXI@Z", "??_GcFoo@@UAEPAXI@Z"

    def test_weak_defaults(self):
        section_aux = struct.pack("<IHHIHB3x", 1, 0, 0, 0, 0, 2)
        weak_aux = struct.pack("<II10x", 2, 2)  # the default's table index (after the section symbol and its record)
        data = coff([(".text$mn", 1, 0, 3, section_aux), (self.SCALAR, 1, 0x20, 2, b""), (self.VECTOR, 0, 0x20, 105, weak_aux),
                     ("?Other@@YAXXZ", 0, 0x20, 2, b"")])
        self.assertEqual(noimage.weak_defaults(data), {self.VECTOR: self.SCALAR})
        sections, symbols = noimage.read_coff_data(data)
        self.assertEqual({i: (s[0], s[2], s[4]) for i, s in symbols.items()},
                         {0: (".text$mn", 1, 3), 2: (self.SCALAR, 1, 2), 3: (self.VECTOR, 0, 105), 5: ("?Other@@YAXXZ", 0, 2)})
        self.assertEqual(sections[0]["comdat"], (2, 0))
        g = imagefree.Graph()
        g.add_object("a.obj", "hooks", data)
        self.assertEqual(g.weak, {})  # only core objects' defaults are ours
        g.add_object("b.obj", "core", data)
        self.assertEqual(g.weak, {self.VECTOR: self.SCALAR})

    def graph(self, *defined):
        """A graph with cFoo's vtable, whose slot 0 relocates to the undefined ??_E, and the given definitions."""
        g = imagefree.Graph()
        g.objects.append(("src/cFoo.obj", "core"))
        dir32 = imagefree.DIR32
        rdata = {"name": ".rdata", "chars": 0x40000040, "raw": struct.pack("<II", 0, 0), "relocs": [(0, 1, dir32, 0), (4, 4, dir32, 0)],
                 "comdat": (2, 0)}
        col = {"name": ".rdata$r", "chars": 0x40000040, "raw": bytes(16), "relocs": [(12, 2, dir32, 0)], "comdat": (2, 0)}
        td = {"name": ".data$r", "chars": 0xC0000040, "raw": bytes(8) + b".?AVcFoo@@\0", "relocs": [], "comdat": (2, 0)}
        symbols = {0: ("??_7cFoo@@6B@", 4, 1, 0, 2), 1: ("??_R4cFoo@@6B@", 0, 2, 0, 2), 2: ("??_R0?AVcFoo@@@8", 0, 3, 0, 2),
                   4: (self.VECTOR, 0, 0, 0x20, 105)}
        g.parsed.append(([rdata, col, td], symbols))
        nodes = {name: g.node(0, name) for name in ("??_7cFoo@@6B@", *defined)}
        for name, n in nodes.items():
            g.defs[name].append(n)
        g.weak = {self.VECTOR: self.SCALAR}
        g.pending = [(nodes["??_7cFoo@@6B@"], 0, 4, symbols[4], 0, dir32)]
        g.link()
        return g, nodes

    def test_weak_external_ties_the_deleting_destructor_slot(self):
        g, n = self.graph(self.SCALAR)
        self.assertEqual(imagefree.our_vtables(g), [(".?AVcFoo@@", 0, [[n[self.SCALAR]]])])
        self.assertIn(n[self.SCALAR], g.edges[n["??_7cFoo@@6B@"]])  # the closure has the edge too
        ties = imagefree.vtable_ties(g, [{"mangled": ".?AVcFoo@@", "vftables": [{"offset": 0, "entries": ["0x10"]}]}])
        self.assertEqual(dict(ties), {0x10: {n[self.SCALAR]}})
        g, n = self.graph(self.SCALAR, self.VECTOR)
        self.assertEqual(imagefree.our_vtables(g), [(".?AVcFoo@@", 0, [[n[self.VECTOR]]])])  # a definition wins


class TableRows(unittest.TestCase):
    ENTRY = {"name": "static initialiser (XC slot 66)", "src": "src/app/StaticInitObjects.cpp"}

    def rows(self, nodes, relocs=(), entry=ENTRY, chars=0x40000040):
        """table_rows for 0x136f50 over one .rdata section made of the named nodes' words."""
        g = imagefree.Graph()
        g.objects.append(("build/ts2core.dir/Release/src/app/StaticInitObjects.obj", "core"))
        raw, starts, ids = b"", [], {}
        for name, words in nodes.items():
            starts.append(len(raw))
            ids[g.node(0, name)] = name
            raw += struct.pack(f"<{len(words)}I", *words)
        g.regions[(0, 1)] = (starts, list(ids))
        g.parsed.append(([{"name": ".rdata", "chars": chars, "raw": raw, "relocs": [(at, 0, 6, 0) for at in relocs]}], {}))
        return {r: {ids[n] for n in ns} for r, ns in imagefree.table_rows(g, {0x136f50: entry}, [0x136f50]).items()}

    def test_static_initialiser_row(self):
        table = {"kRows": [65, 0x137aa0, 66, 0x136f50], "kOther": [1, 2]}
        self.assertEqual(self.rows(table), {0x136f50: {"kRows"}})
        self.assertEqual(self.rows({**table, "kOther": [0x136f50]}), {})  # in two data nodes: neither
        self.assertEqual(self.rows(table, relocs=[12]), {})  # an addend is no constant
        self.assertEqual(self.rows(table, chars=0x60000020), {})  # code
        self.assertEqual(self.rows(table, entry={**self.ENTRY, "src": "src/gz/PixelFormatStore.cpp"}), {})

    def test_the_runner_s_list_decides(self):
        owned = "?kOwned@staticinit@@3V?$array@UOwnedInitialiser@winmainstart@@$00@std@@B"
        table = {"kRows": [66, 0x136f50], owned: [66, 0x136f50, 0, 0]}
        self.assertEqual(self.rows(table, relocs=[16, 20]), {0x136f50: {owned}})
        self.assertEqual(self.rows(table), {})  # no function beside the RVA: not one of its rows


if __name__ == "__main__":
    unittest.main()
