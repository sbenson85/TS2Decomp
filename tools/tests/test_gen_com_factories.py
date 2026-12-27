#!/usr/bin/env python3
"""Tests for tools/gen_com_factories.py on a small made-up checkout: which rows are filled in, how each shape of factory
(static member, creating function, alias of a template's instance, free function) gets its cell and its line in the
director's file, why a factory stays open, and --check's exit code. The last test runs --check on this checkout.

Run: tools/py -I tools/tests/test_gen_com_factories.py
"""
import contextlib
import io
import json
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))  # tools/
import gen_com_factories as gen  # noqa: E402

DATA = """\
const Step kSteps[] = {
    // First: steps 0..3
    {kAddDirector, kDir_Second, 0, nullptr},
    {kAddCls, 0x00000001, 0x1000, nullptr},
    {kAddClsDirect, 0x00000002, 0x2000, nullptr},
    {kAddClsIfSimProbe, 0x00000003, 0x3000, nullptr},
    // Second: steps 4..5
    {kAddCls, 0x00000004, 0x4000, OURS(cOld::Create)},
    {kAddCls, 0x00000005, 0x5000, nullptr},
};
const DirectorSpec kDirectorSpecs[kDirectorCount] = {
    {"nFirst::cDirector", 0x1, 0x0, 0x1, 0x0, 0x1, 0x1, 0, 4, kInlineCtor},
    {"cSecond", 0x2, 0x0, 0x1, 0x0, 0x1, 0x1, 4, 2, 0},
};
const ClassFactory kAudioClasses[] = {
    {0x00000006, 0x6000, nullptr},
};
"""


class Checkout:
    """A directory with COMDirectorData.cpp, one header, one hook table and one status file."""

    def __init__(self, header, hooks, verified, using=""):
        self.dir = tempfile.TemporaryDirectory()
        self.root = Path(self.dir.name)
        rows = "\n".join(f'    {{"Hook_{rva:x}", {rva:#x}, 32, 0x1234abcd,\n     {target}}},' for rva, target in hooks.items())
        self.put(gen.DATA, DATA)
        self.put("src/ts/cFoo.h", header)
        self.put("src/hook/tables/cFoo.cpp",
                 f'#include "hook/hooks.h"\nnamespace {{\n{using}\nconst HookSpec kHooks[] = {{\n{rows}\n}};\n}}\n')
        self.put("db/status/cFoo.jsonl", "".join(
            json.dumps({"rva": hex(rva), "status": status}) + "\n" for rva, status in verified.items()))

    def put(self, path, text):
        target = self.root / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(text, encoding="utf-8", newline="\n")

    def get(self, path):
        return (self.root / path).read_text(encoding="utf-8")

    def run(self, mode):
        with contextlib.redirect_stdout(io.StringIO()) as out:
            code = gen.main([mode, "--root", str(self.root)])
        return code, out.getvalue()


def cast(name):
    return f"reinterpret_cast<void *>(&{name})"


def one(header, target="cFoo::Create", using="", rva=0x1000):
    """({rva: Factory}, reasons, {path: text}) with one verified factory."""
    checkout = Checkout(header, {rva: cast(target)}, {rva: "verified"}, using)
    files, _, wired, reasons = gen.generate(checkout.root)
    checkout.dir.cleanup()
    return wired, reasons, files


def cells(files):
    """The lines of COMFactories.h that declare cells."""
    return files[gen.CELLS].removeprefix(gen.CELLS_HEAD).splitlines()[:-2]


FIRST = f"{gen.SHARDS}/nFirst_cDirector.cpp"  # director nFirst::cDirector


class Rows(unittest.TestCase):
    def test_directors_and_order(self):
        rows = gen.parse_rows(DATA)
        self.assertEqual([(r.director, r.direct, r.clsid, r.rva) for r in rows],
                         [("nFirst::cDirector", False, 1, 0x1000), ("nFirst::cDirector", True, 2, 0x2000),
                          ("nFirst::cDirector", False, 3, 0x3000), ("cSecond", False, 4, 0x4000),
                          ("cSecond", False, 5, 0x5000), ("cTSAudioCOMDirector", False, 6, 0x6000)])

    def test_a_factory_registered_twice(self):
        with self.assertRaises(ValueError):
            gen.parse_rows(DATA.replace("0x5000", "0x4000"))

    def test_fill_changes_only_the_last_field(self):
        factory = gen.Factory(("n", "cFoo"), "Create", "ts/cFoo.h")
        text = gen.fill_rows(DATA, {0x2000: factory, 0x6000: factory})
        self.assertIn("{kAddClsDirect, 0x00000002, 0x2000, OURS(n::cFoo::Create)},", text)
        self.assertIn("{0x00000006, 0x6000, OURS(n::cFoo::Create)},", text)
        self.assertIn("{kAddCls, 0x00000004, 0x4000, nullptr},", text)  # no longer ours
        self.assertIn("{kAddDirector, kDir_Second, 0, nullptr},", text)
        self.assertEqual(gen.fill_rows(text, {}), DATA.replace("OURS(cOld::Create)", "nullptr"))


class Cells(unittest.TestCase):
    def test_static_member(self):
        wired, reasons, files = one("""
            class cIGZUnknown { public: virtual void AddRef() = 0; };
            namespace n {
            class cFoo : public cIGZUnknown {
                struct Hidden { public: int x; };
            public:
                // 0x1000
                static __declspec(noinline) cIGZUnknown *__cdecl Create();
                void Create(int other);
            };
            }""", "n::cFoo::Create")
        self.assertEqual((wired, reasons), ({0x1000: gen.Factory(("n", "cFoo"), "Create", "ts/cFoo.h")}, {}))
        self.assertEqual(cells(files), ["namespace n::cFoo { extern void *const Create; }"])
        self.assertEqual(files[FIRST], gen.GENERATED + """\
// The factories nFirst::cDirector registers (COMFactories.h).
#include "rz/COMFactories.h"

#include "ts/cFoo.h"

#define FACTORY(function) void *const ours::function = reinterpret_cast<void *>(Factory(&::function))

namespace comdir {

FACTORY(n::cFoo::Create);

} // namespace comdir
""")

    def test_no_class_is_declared_again(self):
        _, _, files = one("class cBar {}; class cFoo { public: static cBar *Create(); };")
        for path in (gen.CELLS, FIRST):
            self.assertNotRegex(files[path], r"(?m)^\s*(class|struct|template <uint32_t)\b")

    def test_creating_function(self):
        _, _, files = one("class cFoo { public: static cFoo *Create(); static bool Create(uint32_t iid, void **out); };",
                          rva=0x2000)
        self.assertIn("\nDIRECT_FACTORY(cFoo::Create);\n", files[FIRST])
        self.assertIn("(DirectFactory(&::function))", files[FIRST])
        self.assertNotIn("(Factory(&::function))", files[FIRST])

    def test_instances_of_a_template(self):
        checkout = Checkout("namespace n { using cBar1 = cBar<1>; using cBar2 = cBar<2>; }",
                            {0x1000: cast("n::cBar1::Create"), 0x4000: cast("n::cBar2::Create")},
                            {0x1000: "verified", 0x4000: "verified"})
        checkout.put("src/ts/cBar.h", "namespace n { template <uint32_t N> class cBar { public: static void *Create(); }; }")
        files, _, wired, reasons = gen.generate(checkout.root)
        checkout.dir.cleanup()
        self.assertEqual((len(wired), reasons), (2, {}))
        self.assertEqual({f.header for f in wired.values()}, {"ts/cFoo.h"})  # the aliases', which brings in the template's
        self.assertIn("OURS(n::cBar2::Create)", files[gen.DATA])
        self.assertEqual(cells(files), ["namespace n::cBar1 { extern void *const Create; }",
                                        "namespace n::cBar2 { extern void *const Create; }"])
        self.assertIn("\nFACTORY(n::cBar1::Create);\n", files[FIRST])
        self.assertIn("\nFACTORY(n::cBar2::Create);\n", files[f"{gen.SHARDS}/cSecond.cpp"])

    def test_free_functions(self):
        _, reasons, files = one("namespace n { class cFoo {};\ncFoo *__cdecl CreateFoo();\n}", "n::CreateFoo")
        self.assertEqual((reasons, cells(files)), ({}, ["namespace n { extern void *const CreateFoo; }"]))
        _, _, files = one("class cFoo {};\ncFoo *CreateFoo();\n", "CreateFoo")
        self.assertEqual(cells(files), ["extern void *const CreateFoo;"])

    def test_target_through_an_alias(self):
        wired, _, _ = one("namespace n { struct cFoo { static void *Create(); }; }", "A::Create", "using A = n::cFoo;")
        self.assertEqual(gen.qualified(wired[0x1000]), "n::cFoo::Create")


class Open(unittest.TestCase):
    def reason(self, header, target="cFoo::Create", using=""):
        wired, reasons, _ = one(header, target, using)
        self.assertEqual(wired, {})
        return reasons[0x1000]

    def test_not_public(self):
        self.assertIn("not public", self.reason("class cFoo { static void *Create(); };"))
        self.assertIn("not public", self.reason("struct cFoo { static int x; protected: static void *Create(); };"))

    def test_defined_in_the_header(self):
        self.assertIn("defined in its header", self.reason("struct cFoo { static void *Create() { return 0; } };"))
        self.assertIn("defined in its header", self.reason(
            "struct cFoo { static void *Create(); };\ninline void *cFoo::Create() { return 0; }"))

    def test_a_function_of_the_table(self):
        self.assertIn("no header", self.reason("struct cFoo { static void *Create(); };", "Create",
                                               "void *Create() { return cFoo::Create(); }"))

    def test_not_a_factory(self):
        self.assertIn("no header", self.reason("struct cFoo { void *Create(); static void *Create(int x); };"))

    def test_a_class_inside_a_class(self):
        self.assertIn("inside a class", self.reason(
            "struct cOuter { struct cFoo { static void *Create(); }; };", "cOuter::cFoo::Create"))

    def test_declared_in_two_headers(self):
        checkout = Checkout("struct cFoo { static void *Create(); };", {0x1000: cast("cFoo::Create")}, {0x1000: "verified"})
        checkout.put("src/ui/cFoo.h", "struct cFoo { static void *Create(); };")
        _, _, wired, reasons = gen.generate(checkout.root)
        checkout.dir.cleanup()
        self.assertEqual(wired, {})
        self.assertIn("declared in several headers: ts/cFoo.h, ui/cFoo.h", reasons[0x1000])

    def test_hooked_only_or_verified_only(self):
        checkout = Checkout("struct cFoo { static void *Create(); };", {0x1000: cast("cFoo::Create")},
                            {0x1000: "reimplemented", 0x4000: "verified"})
        _, _, wired, reasons = gen.generate(checkout.root)
        checkout.dir.cleanup()
        self.assertEqual(wired, {})
        self.assertIn("neither verified nor replaced", reasons[0x1000])
        self.assertIn("no hook table", reasons[0x4000])


class Unbuilt(unittest.TestCase):
    """standalone/unbuilt_factories_table.h: the open rows."""

    def setUp(self):
        self.checkout = Checkout("struct cFoo { static void *Create(); };", {0x1000: cast("cFoo::Create")}, {0x1000: "verified"})
        self.addCleanup(self.checkout.dir.cleanup)

    def table(self):
        files, _, _, _ = gen.generate(self.checkout.root)
        return files[gen.UNBUILT]

    def test_the_open_rows_in_order(self):
        self.checkout.put(gen.ANNOTATIONS, "".join(json.dumps(row) + "\n" for row in (
            {"kind": "name", "rva": "0x2000", "name": "n::cDirect::Create"},
            {"kind": "function", "rva": "0x4000", "name": "cOld::New"},
            {"kind": "type", "rva": "0x5000", "name": "cNot::AFunction"},
            {"kind": "name", "rva": "0x6000", "name": "CreateNothingKnown"})))
        rows = [line.strip() for line in self.table().splitlines() if line.startswith("    {")]
        self.assertEqual(rows, [
            '{0x2000, 0x00000002, true, "nFirst::cDirector", "n::cDirect"},',
            '{0x3000, 0x00000003, false, "nFirst::cDirector", "a class with no recorded name"},',
            '{0x4000, 0x00000004, false, "cSecond", "cOld"},',
            '{0x5000, 0x00000005, false, "cSecond", "a class with no recorded name"},',
            '{0x6000, 0x00000006, false, "cTSAudioCOMDirector", "a class with no recorded name"},',
            "{},"])
        self.assertIn("kClassCount = 5;", self.table())

    def test_the_tools_own_names(self):
        with mock.patch.dict(gen.CLASSES, {0x3000: "cOurs", 0x4000: "cOther"}, clear=True):
            self.checkout.put(gen.ANNOTATIONS, '{"kind": "name", "rva": "0x4000", "name": "cLater::Create"}\n')
            self.assertIn('"nFirst::cDirector", "cOurs"},', self.table())
            self.assertIn('"cSecond", "cLater"},', self.table())  # a recorded name wins

    def test_none_open(self):
        self.assertIn("kClasses[] = {\n    {},\n};\ninline constexpr unsigned kClassCount = 0;", gen.unbuilt_table([], {}, {}))

    def test_the_count(self):
        self.checkout.run("--write")
        self.assertEqual(gen.open_count(self.checkout.root), 5)
        self.checkout.put(gen.DATA, "// no rows\n")
        with self.assertRaises(ValueError):
            gen.open_count(self.checkout.root)


class Modes(unittest.TestCase):
    def setUp(self):
        self.checkout = Checkout("struct cFoo { static void *Create(); };\nstruct cBar { static void *Create(); };",
                                 {0x1000: cast("cFoo::Create"), 0x6000: cast("cBar::Create")}, {0x1000: "verified"})
        self.addCleanup(self.checkout.dir.cleanup)

    def test_check_write_check(self):
        self.assertEqual(self.checkout.run("--check")[0], 1)
        self.assertIn("OURS(cOld::Create)", self.checkout.get(gen.DATA))  # --check writes nothing
        self.assertEqual(self.checkout.run("--write")[0], 0)
        self.assertEqual(self.checkout.run("--check")[0], 0)
        self.assertIn("{kAddCls, 0x00000001, 0x1000, OURS(cFoo::Create)},", self.checkout.get(gen.DATA))

    def test_a_newly_verified_factory(self):
        self.checkout.run("--write")
        self.checkout.put("db/status/cBar.jsonl", '{"rva": "0x6000", "status": "verified"}\n')
        self.assertEqual(self.checkout.run("--check")[0], 1)
        self.checkout.run("--write")
        self.assertIn("{0x00000006, 0x6000, OURS(cBar::Create)},", self.checkout.get(gen.DATA))

    def test_a_replaced_factory(self):
        # Hooked and held to a contract: wired like a verified one. A status below that leaves the row open.
        self.checkout.run("--write")
        for status, code, field in (("reimplemented", 0, "nullptr"), ("replaced", 1, "OURS(cBar::Create)")):
            with self.subTest(status):
                self.checkout.put("db/status/cBar.jsonl", json.dumps({"rva": "0x6000", "status": status}) + "\n")
                self.assertEqual(self.checkout.run("--check")[0], code)
                self.checkout.run("--write")
                self.assertIn(f"{{0x00000006, 0x6000, {field}}},", self.checkout.get(gen.DATA))

    def test_a_replaced_factory_that_cannot_be_wired(self):
        self.checkout.put("db/status/cBar.jsonl", '{"rva": "0x4000", "status": "replaced"}\n')
        self.checkout.run("--write")
        code, out = self.checkout.run("--check")
        self.assertEqual(code, 1)
        self.assertIn("0x4000 is verified or replaced but not wired", out)

    def test_a_drifted_file(self):
        self.checkout.run("--write")
        for path in (gen.CELLS, FIRST, gen.UNBUILT):
            with self.subTest(path):
                before = self.checkout.get(path)
                self.checkout.put(path, before.replace("Generated", "Edited"))
                self.assertEqual(self.checkout.run("--check")[0], 1)
                self.checkout.put(path, before)
                self.assertEqual(self.checkout.run("--check")[0], 0)

    def test_the_file_of_a_director_with_none_left(self):
        self.checkout.run("--write")
        self.checkout.put("db/status/cFoo.jsonl", "")
        self.assertEqual(self.checkout.run("--check")[0], 1)
        self.assertTrue((self.checkout.root / FIRST).exists())
        self.checkout.run("--write")
        self.assertFalse((self.checkout.root / FIRST).exists())
        self.assertEqual(self.checkout.run("--check")[0], 0)

    def test_a_verified_factory_that_cannot_be_wired(self):
        self.checkout.put("db/status/cBar.jsonl", '{"rva": "0x4000", "status": "verified"}\n')
        self.checkout.run("--write")
        code, out = self.checkout.run("--check")
        self.assertEqual(code, 1)
        self.assertIn("0x4000 is verified or replaced but not wired", out)

    def test_stats(self):
        _, out = self.checkout.run("--stats")
        table = [line.split() for line in out.splitlines()]
        self.assertIn(["nFirst::cDirector", "1", "2", "3"], table)
        self.assertIn(["cTSAudioCOMDirector", "0", "1", "1"], table)
        self.assertIn(["total", "1", "5", "6"], table)


class ThisCheckout(unittest.TestCase):
    def test_up_to_date(self):
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(gen.main(["--check"]), 0, out.getvalue())


if __name__ == "__main__":
    unittest.main()
