#!/usr/bin/env python3
"""Tests for tools/entrycov.py (TS2_ENTRYTRACE runs -> which of our own functions ran). Run:

  tools/py -I tools/tests/test_entrycov.py

A synthetic tree (src/, hook tables, db/status), a linker map in link.exe's form and in lld-link's, an exe whose code is
made here (a PE header and one section of `call __penter` starts), and ts2entries files.
"""
import io
import json
import struct
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import entrycov  # noqa: E402

STAMP = 0x6B2D1675
BASE = 0x400000
TEXT = 0x1000  # the code section's rva

# (offset in the section, mangled name, flags, object, starts with call __penter)
SYMBOLS = [
    (0x000, "?Read@cFoo@gz@@QAEIXZ", "f  ", "ts2core:cFoo.obj", True),
    (0x010, "?Write@cFoo@gz@@QAEIXZ", "f  ", "ts2core:cFoo.obj", True),
    (0x016, "?Tiny@cFoo@gz@@QAEIXZ", "f  ", "ts2core:cFoo.obj", True),  # packed: starts 6 bytes after Write
    (0x020, "??0cFoo@gz@@QAE@XZ", "f  ", "ts2core:cFoo.obj", True),
    (0x030, "??1cFoo@gz@@QAE@XZ", "f  ", "ts2core:cFoo.obj", True),
    (0x040, "??_GcFoo@gz@@UAEPAXI@Z", "f i", "ts2core:cFoo.obj", True),
    (0x040, "??_EcFoo@gz@@UAEPAXI@Z", "f i", "ts2core:cFoo.obj", True),
    (0x050, "?Read@cFoo@gz@@W3AEIXZ", "f  ", "ts2core:cFoo.obj", False),  # a this-adjusting thunk
    (0x060, "?Helper@?A0x12345678@@YAHH@Z", "f  ", "ts2core:cBar.size.obj", True),
    (0x070, "?Get@?$cHolder@VcFoo@gz@@@@QAEHXZ", "f i", "ts2core:cBar.size.obj", True),
    (0x080, "?_Tidy@?$vector@HV?$allocator@H@std@@@std@@AAEXXZ", "f i", "ts2core:cBar.size.obj", True),
    (0x090, "??__EgThing@@YAXXZ", "f  ", "ts2core:cBar.size.obj", True),
    (0x0A0, "?FooRead@cFooAdapters@gz@@SIIPAVcFoo@2@@Z", "f  ", "ts2core:cBar.size.obj", True),
    (0x0B0, "?TableCode@cInTable@@SAHXZ", "f i", "Foo.obj", True),
    (0x0C0, "_WinMain@16", "f  ", "main.obj", False),
    (0x0D0, "__penter", "f  ", "ts2core:entrytrace.obj", False),
    (0x0F0, "_malloc", "f  ", "libucrt:malloc.obj", False),
]
CODE_SIZE = 0x200


def map_text(symbols=SYMBOLS, stamp=STAMP, lld=False):
    """A map's text; symbols from the 9th on are listed under Static symbols."""
    lines = [" prog", "", f" Timestamp is {stamp:08x} (Thu Dec 24 12:56:21 2026)", "",
             f" Preferred load address is {BASE:0{16 if lld else 8}x}", "",
             " Start         Length     Name                   Class",
             f" 0001:00000000 {CODE_SIZE:08x}H .text$mn                CODE",
             " 0002:00000000 00000100H .rdata                  DATA", "",
             "  Address         Publics by Value              Rva+Base       Lib:Object", ""]

    def line(offset, name, flags, obj):
        if lld:
            return f" 0001:{offset:08x}       {name} {BASE + TEXT + offset:016x}     {obj}"
        return f" 0001:{offset:08x}       {name:26} {BASE + TEXT + offset:08x} {flags} {obj}"

    lines += [line(*s[:4]) for s in symbols[:8]]
    lines += [f" 0002:00000010       ??_7cFoo@gz@@6B@           {BASE + 0x2010:08x}     ts2core:cFoo.obj",
              "", " entry point at        0001:000000c0", "", " Static symbols", ""]
    lines += [line(*s[:4]) for s in symbols[8:]]
    lines += [line(0x1F0, "__ehhandler$?Read@cFoo@gz@@QAEIXZ", "f  ", "ts2core:cFoo.obj")]
    return "\n".join(lines) + "\n"


def exe_bytes(symbols=SYMBOLS, stamp=STAMP):
    code = bytearray(b"\xcc" * CODE_SIZE)
    penter = next(s[0] for s in symbols if s[1] == "__penter")
    for offset, _, _, _, traced in symbols:
        code[offset:offset + 6] = (b"\xe8" + struct.pack("<i", penter - offset - 5) if traced else b"\x90" * 5) + b"\xc3"
    head = bytearray(0x400)
    struct.pack_into("<I", head, 0x3C, 0x80)
    head[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HHI", head, 0x84, 0x14C, 1, stamp)
    struct.pack_into("<H", head, 0x94, 0xE0)
    struct.pack_into("<8sIIII", head, 0x80 + 24 + 0xE0, b".text", CODE_SIZE, TEXT, CODE_SIZE, 0x400)
    return bytes(head) + bytes(code)


def run_text(offsets, stamp=STAMP, end=None):
    """A ts2entries file: the functions at these offsets were entered."""
    hits = [f"{TEXT + o + 5:x}" for o in offsets]
    return "\n".join([f"# ts2entries 1 host {stamp:x}", *hits, f"# end {len(hits) if end is None else end}"]) + "\n"


class Tree(unittest.TestCase):
    """A tree with two sources, one hook table and two status groups."""

    def setUp(self):
        d = tempfile.TemporaryDirectory()
        self.addCleanup(d.cleanup)
        self.root = Path(d.name)
        rows_foo = [
            {"rva": "0x10", "name": "gz::cFoo::Read", "status": "verified", "src": "src/gz/cFoo.cpp"},
            {"rva": "0x20", "name": "gz::cFoo::vf9 (Write)", "status": "verified", "src": "src/gz/cFoo.cpp"},
            {"rva": "0x30", "name": "gz::cFoo::Construct", "status": "reimplemented", "src": "src/gz/cFoo.cpp"},
            {"rva": "0x40", "name": "gz::cFoo::Inlined", "status": "verified", "src": "src/gz/cFoo.cpp"},
            {"rva": "0x50", "name": "gz::cFoo::NotOurs", "status": "mapped", "src": ""},
        ]
        rows_bar = [{"rva": "0x60", "name": "Helper", "status": "verified", "src": "src/ts/cBar.size.cpp"},
                    {"rva": "0x70", "name": "Helper", "status": "verified", "src": "src/gz/cFoo.cpp"}]
        for rel, text in {
            "src/gz/cFoo.cpp": "", "src/ts/cBar.size.cpp": "", "src/hook/hooks.cpp": "",
            "src/hook/tables/Foo.cpp": '#define ADAPTER(name) reinterpret_cast<void *>(&gz::cFooAdapters::name)\n'
                                       "const HookSpec kHooks[] = {\n"
                                       '    {"cFoo_Read", 0x10, 32, 0x12345678, ADAPTER(FooRead)}, // {"no", 0x99, &Nothing}\n'
                                       '    {"cFoo_Write", 0x20, 32, 0x12345678,\n     MemberAddress(&gz::cFoo::Write)},\n'
                                       '    {"Gone", 0x80, 32, 0x12345678, MemberAddress(&gz::cFoo::Gone)},\n};\n',
            "db/status/Foo.jsonl": "".join(json.dumps(r) + "\n" for r in rows_foo),
            "db/status/Bar.jsonl": "".join(json.dumps(r) + "\n" for r in rows_bar),
            "out/prog.map": map_text(),
        }.items():
            (self.root / rel).parent.mkdir(parents=True, exist_ok=True)
            (self.root / rel).write_text(text, encoding="utf-8")
        (self.root / "out/prog.exe").write_bytes(exe_bytes())

    def write(self, name, text):
        path = self.root / name
        path.write_text(text, encoding="utf-8")
        return str(path)

    def main(self, *args):
        out, err = io.StringIO(), io.StringIO()
        with redirect_stdout(out), redirect_stderr(err):
            code = entrycov.main([*map(str, args), "--map", str(self.root / "out/prog.map"), "--root", str(self.root)])
        return code, out.getvalue(), err.getvalue()

    def json(self, *args):
        code, out, err = self.main(*args, "--json")
        self.assertEqual(code, 0, err)
        return json.loads(out)


class Map(unittest.TestCase):
    def test_functions_of_both_linkers(self):
        for lld in (False, True):
            link = entrycov.LinkMap(map_text(lld=lld))
            self.assertEqual((link.stamp, link.base, link.penter), (STAMP, BASE, TEXT + 0xD0))
            self.assertEqual([f.rva for f in link.functions], sorted({TEXT + s[0] for s in SYMBOLS}))
            first = link.functions[0]
            self.assertEqual((first.raw, first.library, first.obj), ("?Read@cFoo@gz@@QAEIXZ", "ts2core", "cFoo.obj"))
            self.assertEqual(link.functions[-1].library, "libucrt")

    def test_data_and_handlers_are_no_functions(self):
        names = {f.raw for f in entrycov.LinkMap(map_text()).functions}
        self.assertNotIn("??_7cFoo@gz@@6B@", names)
        self.assertFalse([n for n in names if n.startswith("__ehhandler$")])

    def test_one_function_of_two_names(self):
        f = entrycov.LinkMap(map_text()).resolve(TEXT + 0x45)
        self.assertEqual((f.raw, f.aliases), ("??_GcFoo@gz@@UAEPAXI@Z", ["??_EcFoo@gz@@UAEPAXI@Z"]))

    def test_not_a_map(self):
        with self.assertRaises(entrycov.CovError):
            entrycov.LinkMap("hello")


class Resolve(unittest.TestCase):
    def setUp(self):
        self.link = entrycov.LinkMap(map_text())

    def raw(self, hit):
        f = self.link.resolve(TEXT + hit)
        return f and f.raw

    def test_return_address_of_the_first_call(self):
        self.assertEqual(self.raw(0x005), "?Read@cFoo@gz@@QAEIXZ")
        self.assertEqual(self.raw(0x015), "?Write@cFoo@gz@@QAEIXZ")
        self.assertEqual(self.raw(0x01B), "?Tiny@cFoo@gz@@QAEIXZ")

    def test_a_hit_where_the_next_function_begins(self):
        # A body that is only the call: the return address is the next function's start and still belongs to this one.
        self.assertEqual(self.raw(0x010), "?Read@cFoo@gz@@QAEIXZ")

    def test_outside_every_prologue(self):
        self.assertIsNone(self.raw(-0x10))
        self.assertIsNone(self.raw(0x0F0 + 0x11))
        self.assertEqual(self.raw(0x0F0 + 0x10), "_malloc")


class Exe(unittest.TestCase):
    def test_instrumented_functions(self):
        link = entrycov.LinkMap(map_text())
        with tempfile.TemporaryDirectory() as d:
            exe = Path(d) / "p.exe"
            exe.write_bytes(exe_bytes())
            self.assertEqual(entrycov.instrumented(exe, link), {TEXT + s[0] for s in SYMBOLS if s[4]})
            exe.write_bytes(exe_bytes(stamp=1))
            with self.assertRaisesRegex(entrycov.CovError, "built 00000001"):
                entrycov.instrumented(exe, link)

    def test_a_build_without_the_recorder(self):
        with tempfile.TemporaryDirectory() as d:
            exe = Path(d) / "p.exe"
            exe.write_bytes(exe_bytes())
            plain = [s for s in SYMBOLS if s[1] != "__penter"]
            with self.assertRaisesRegex(entrycov.CovError, "not a TS2_ENTRYTRACE build"):
                entrycov.instrumented(exe, entrycov.LinkMap(map_text(plain)))


class Naming(unittest.TestCase):
    def test_components(self):
        for name, want in {
            "gz::cFoo::Read": ("gz", "cFoo", "Read"),
            "cHolder<gz::cFoo,std::less<int> >::Get": ("cHolder", "Get"),
            "A0x12345678::Helper": ("Helper",),
            "`anonymous namespace'::Helper": ("Helper",),
            "gz::cFoo::cFoo": ("gz", "cFoo", "{ctor}"),
            "gz::cFoo::~cFoo": ("gz", "cFoo", "{dtor}"),
            "cHolder<int>::~cHolder<int>": ("cHolder", "{dtor}"),
            "gz::cFoo::`scalar deleting destructor'": ("gz", "cFoo", "{deleting}"),
            "cKey::operator<": ("cKey", "operator#3c"),
            "cKey::operator->": ("cKey", "operator#2d#3e"),
            "_lua_open@4": ("lua_open",),
        }.items():
            self.assertEqual(entrycov.components(name), want, name)

    def test_kinds(self):
        for raw, want in {"?Read@cFoo@gz@@QAEIXZ": "own", "?_Tidy@?$vector@HV?$allocator@H@std@@@std@@AAEXXZ": "library",
                          "??__EgThing@@YAXXZ": "static-init", "??__FgThing@@YAXXZ": "static-init",
                          "??3@YAXPAX@Z": "library", "?__global_delete@@YAXPAXI@Z": "library",
                          "__vsnprintf_s_l": "library", "_lua_open": "own"}.items():
            self.assertEqual(entrycov.kind_of(raw, entrycov.demangle(raw)), want, raw)

    def test_row_names(self):
        self.assertEqual(entrycov.row_names("a::cX::vf9 (cY::Refresh, a note)"), ["a::cX::vf9", "cY::Refresh"])
        self.assertEqual(entrycov.row_names("cX::vf9 (Refresh)"), ["cX::vf9", "cX::Refresh"])
        self.assertEqual(entrycov.row_names("cX::Get (the count at +4)"), ["cX::Get"])
        self.assertEqual(entrycov.row_names("cX deleting destructor (+8 face)"), ["cX", "cX::DeletingDestructor"])


class Hooks(Tree):
    def test_entries(self):
        self.assertEqual(entrycov.hook_entries(self.root), [
            ("cFoo_Read", 0x10, ["gz::cFooAdapters::FooRead"]), ("cFoo_Write", 0x20, ["gz::cFoo::Write"]),
            ("Gone", 0x80, ["gz::cFoo::Gone"])])

    def test_target_forms(self):
        self.write("src/hook/tables/Foo.cpp", """
using Copy = gz::cFooCopy;
#define PAIR(c, name) MemberAddress(&c##Adapters::name)
const HookSpec kHooks[] = {
    {"a", 0x1, 32, 0x1, MemberAddress<&cX::Y>()},
    {"b", 0x2, 32, 0x1, &nGeom::TestPair<Kind::A, Segment3>},
    {"c", 0x3, 32, 0x1, gimex::Build},
    {"d", 0x4, 32, 0x1, MemberAddress(static_cast<cS &(cT::*)(const cS &)>(&cT::Assign))},
    {"e", 0x5, 32, 0x1, MemberAddress(&Copy::Go)},
    {"f", 0x6, 32, 0x1, PAIR(cZ, Run)},
    {"g", 0x7, 32, 0x1, Ctor<0x28>()},
};
""")
        self.assertEqual({name: targets for name, _, targets in entrycov.hook_entries(self.root)}, {
            "a": ["cX::Y"], "b": ["nGeom::TestPair<Kind::A, Segment3>"], "c": ["gimex::Build"], "d": ["cT::Assign"],
            "e": ["gz::cFooCopy::Go"], "f": ["cZAdapters::Run"], "g": []})

    def test_counts_are_of_the_last_line(self):
        a = self.write("a.log", "x calls: cFoo_Read=1 cFoo_Write=0\nx calls: cFoo_Read=5 cFoo_Write=0\nend\n")
        b = self.write("b.log", "x calls: cFoo_Read=2\n")
        self.assertEqual(entrycov.hook_counts([a, b]), {"cFoo_Read": 7, "cFoo_Write": 0})
        with self.assertRaises(entrycov.CovError):
            entrycov.hook_counts([self.write("c.log", "nothing\n")])


class Report(Tree):
    def test_totals(self):
        doc = self.json(self.write("r.txt", run_text([0x000, 0x060, 0x080, 0x090, 0x0A0, 0x0B0])))
        # 9 own: not the thunk, the library's, the initialiser, the table's, the program's
        self.assertEqual(doc["total"], {"functions": 9, "entered": 3, "unhooked": 2})
        self.assertEqual(doc["apart"], {"tables": {"functions": 1, "entered": 1}, "library": {"functions": 1, "entered": 1},
                                        "static-init": {"functions": 1, "entered": 1}})
        self.assertEqual((doc["folded"], doc["unresolved"], doc["exe_checked"]), (0, [], True))
        self.assertEqual(doc["hooks_without_function"], 1)

    def test_by_file_and_folder(self):
        doc = self.json(self.write("r.txt", run_text([0x000, 0x010, 0x070])))
        self.assertEqual(doc["files"], {"src/gz/cFoo.cpp": {"functions": 6, "entered": 2, "unhooked": 1},
                                        "src/ts/cBar.size.cpp": {"functions": 3, "entered": 1, "unhooked": 1}})
        self.assertEqual({k: v["entered"] for k, v in doc["folders"].items()}, {"src/gz": 2, "src/ts": 1})

    def test_by_group(self):
        doc = self.json(self.write("r.txt", run_text([0x000, 0x010, 0x020, 0x060])))
        # Read, Write (by its note) and the constructor; Inlined is no function of the link, NotOurs is not implemented.
        # The row of the hooked Read ran though its hook's adapter did not; only the constructor's has no hook.
        self.assertEqual(doc["groups"]["Foo"], {"rows": 4, "linked": 3, "entered": 3, "unhooked": 1})
        # A bare name is looked for in the row's own file only.
        self.assertEqual(doc["groups"]["Bar"], {"rows": 2, "linked": 1, "entered": 1, "unhooked": 1})

    def test_runs_are_merged(self):
        a, b = self.write("a.txt", run_text([0x000, 0x010])), self.write("b.txt", run_text([0x010, 0x020, 0x060]))
        doc = self.json(a, b)
        self.assertEqual(doc["total"]["entered"], 4)
        self.assertEqual([(r["run"], r["entries"], r["own"], r["new"]) for r in doc["runs"]],
                         [("a.txt", 2, 2, 2), ("b.txt", 3, 3, 2)])
        self.assertEqual(self.json(b, a)["runs"][1]["new"], 1)

    def test_hook_counts(self):
        run = self.write("r.txt", run_text([0x000, 0x010, 0x0A0]))
        log = self.write("ts2host.log", "calls: cFoo_Read=3 cFoo_Write=0\n")
        self.assertEqual(self.json(run, "--hook-log", log)["total"],
                         {"functions": 9, "entered": 3, "unhooked": 1, "hook_silent": 1})

    def test_addresses_of_unmeasured_code_are_named(self):
        doc = self.json(self.write("r.txt", run_text([0x000, 0x0C0, 0x150])))
        self.assertEqual(doc["unresolved"], [f"{TEXT + 0xC5:x}", f"{TEXT + 0x155:x}"])
        self.assertEqual(doc["total"]["entered"], 1)

    def test_the_hook_registry_is_known_and_not_counted(self):
        self.write("out/prog.map", map_text([*SYMBOLS, (0x100, "?RegisteredHooks@@YAXXZ", "f  ", "registry.obj", True)]))
        (self.root / "out/prog.exe").write_bytes(exe_bytes([*SYMBOLS, (0x100, "", "", "", True)]))
        doc = self.json(self.write("r.txt", run_text([0x000, 0x100])))
        self.assertEqual((doc["unresolved"], doc["total"]["functions"], doc["total"]["entered"]), ([], 9, 1))

    def test_without_the_exe(self):
        (self.root / "out/prog.exe").unlink()
        code, out, err = self.main(self.write("r.txt", run_text([0x000])))
        self.assertEqual(code, 0)
        self.assertIn("no exe beside the map", err)
        self.assertIn("1 of 10 linked", out)  # with the thunk, which can't record itself

    def test_a_folded_link_is_named(self):
        folded = [*SYMBOLS[:2], (0x010, "?Flush@cFoo@gz@@QAEIXZ", "f  ", "ts2core:cFoo.obj", True), *SYMBOLS[2:]]
        self.write("out/prog.map", map_text(folded))
        _, _, err = self.main(self.write("r.txt", run_text([0x000])))
        self.assertIn("1 addresses hold several functions", err)

    def test_other_names_of_one_function_are_no_folding(self):
        # link.exe lists either deleting destructor first, and a C name can be an /alternatename of a constructor.
        named = [s for s in SYMBOLS if s[0] not in (0x020, 0x040)] + [
            (0x020, "??0cFoo@gz@@QAE@XZ", "f  ", "ts2core:cFoo.obj", True), (0x020, "_cFoo_Constructor", "f  ", "ts2core:cFoo.obj", True),
            (0x040, "??_EcFoo@gz@@UAEPAXI@Z", "f i", "ts2core:cFoo.obj", True),
            (0x040, "??_GcFoo@gz@@UAEPAXI@Z", "f i", "ts2core:cFoo.obj", True)]
        self.write("out/prog.map", map_text(named))
        self.assertEqual(self.main(self.write("r.txt", run_text([0x000])))[2], "")

    def test_text_report(self):
        run = self.write("r.txt", run_text([0x000, 0x060]))
        code, out, err = self.main(run, "--by-file", "--by-group")
        self.assertEqual((code, err), (0, ""))
        self.assertIn("own functions entered: 2 of 9 linked (22.2%), 2 of them named by no hook", out)
        self.assertRegex(out, r"(?m)^ +1 +6 +16\.7% +1  src/gz/cFoo\.cpp$")
        self.assertRegex(out, r"(?m)^ +1 +3 +33\.3% +0  Foo  \(1 of 4 rows unlinked\)$")
        self.assertIn("more (--top)", self.main(run, "--by-file", "--top", "1")[1])

    def test_function_lists(self):
        run = self.write("r.txt", run_text([0x000, 0x010]))
        self.assertEqual(self.main(run, "--functions", "unhooked")[1], "src/gz/cFoo.cpp  gz::cFoo::Read  +1000\n1 unhooked\n")
        missed = self.main(run, "--functions", "missed", "--file", "src/ts/*")[1]
        self.assertIn("3 missed", missed)
        self.assertNotIn("src/gz", missed)
        self.assertEqual([f["name"] for f in self.json(run, "--functions", "entered")["functions"]],
                         ["gz::cFoo::Read", "gz::cFoo::Write"])


class Refusals(Tree):
    def test_another_builds_run(self):
        code, out, err = self.main(self.write("r.txt", run_text([0], stamp=0x1234)))
        self.assertEqual((code, out), (2, ""))
        self.assertIn("recorded by build 00001234", err)

    def test_not_a_run(self):
        self.assertEqual(self.main(self.write("r.txt", "1005\n"))[0], 2)
        self.assertEqual(self.main(self.write("r.txt", run_text([0]) + "zzz\n"))[0], 2)
        self.assertEqual(self.main(self.write("r.txt", run_text([0]).replace("ts2entries 1", "ts2entries 2")))[0], 2)
        self.assertEqual(self.main(self.root / "absent.txt")[0], 2)

    def test_a_cut_run_is_read_and_named(self):
        for text in (run_text([0], end=7), run_text([0]).split("# end")[0]):
            code, out, err = self.main(self.write("r.txt", text))
            self.assertEqual(code, 0)
            self.assertIn("cut short", err)
            self.assertIn("entered: 1 of 9", out)

    def test_an_exe_that_is_not_there(self):
        self.assertEqual(self.main(self.write("r.txt", run_text([0])), "--exe", self.root / "no.exe")[0], 2)


if __name__ == "__main__":
    unittest.main()
