#!/usr/bin/env python3
"""Tests for tools/testselect.py and tools/cppblocks.py (which tests a --filter selects; can they reach a mutant).

Run: .venv/Scripts/python -I tools/tests/test_testselect.py
Synthetic tests/ and src/ texts; the last class also checks lane KY's real case against the repo.
"""
import os
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import cppblocks as C  # noqa: E402
import testselect as T  # noqa: E402

REPO = Path(__file__).resolve().parent.parent.parent

SRC = """\
namespace nGZ {
void cShader::SetContext(int a)
{
    if (a) { a = 1; }
}
void cShader::EndBlock()
{
    auto f = [](int x) { return x + 1; };
    f(2);
}
static int Helper(int x) { return x * 2; }
struct cInline {
    int Get() const { return 4; }
};
}
"""

TESTS = {
    # the shader's tests: SetContext (rva named), EndBlock (in its own block only)
    "tests/gz_shader.cpp": """\
#include "gz_shader.h"
DIFF_TEST(Shader_SetContext, 0x1000)
{
    auto o = ctx.Original<void(__thiscall *)(void *, int)>(0x1000);
}
// EndBlock 0x1100: validates the shader
DIFF_TEST(Shader_EndBlock, kEndBlock)
{
    run(ctx);
}
""",
    "tests/gz_shader.h": "static constexpr uint32_t kEndBlock = 0x1100;\n",
    # a class tested through our vtable only: its RVAs appear nowhere
    "tests/rz_file.cpp": "DIFF_TEST(RZFile_Ops, 0x2000) { Ops(ctx); }\n",
    # wrapper macros
    "tests/lot.cpp": """\
#define FACE_TEST(Name, Rva, Method) \\
    DIFF_TEST(LotInfo_##Name, Rva) \\
    { for (int seed = 0; seed < 200; ++seed) Pair(ctx, #Name, seed); }
FACE_TEST(GetId, 0x3000, &X::GetId)
FACE_TEST(GetName, 0x3010, &X::GetName)
#define OCC_TEST(name, rva) static void name##Body(difftest::Context &ctx); DIFF_TEST(name, rva) { name##Body(ctx); } \\
    static void name##Body(difftest::Context &ctx)
OCC_TEST(NHoodOcc_Init, 0x3020)
{
    Init(0x3030);
}
""",
    # a shared table outside the DIFF_TEST blocks
    "tests/table.cpp": """\
static const Row kRows[] = {{0x4000, 1}, {0x4010, 2}};
DIFF_TEST(Table_All, 0x4100) { for (auto &r : kRows) Run(ctx, r); }
""",
    "tests/dyn.cpp": """\
struct Registered { Registered() { add(std::string("COMDirectors_Construct_") + t.name, t.ctor, body);
    new difftest::Registrar(names.back().c_str(), rva, std::move(body)); } };
""",
}

ENTRIES = [
    {"rva": "0x1000", "name": "nGZ::cShader::SetContext (slot 3)", "src": "src/gz/Shader.cpp", "test": "tests/gz_shader.cpp"},
    {"rva": "0x1100", "name": "nGZ::cShader::EndBlock (slot 9)", "src": "src/gz/Shader.cpp", "test": "tests/gz_shader.cpp"},
    {"rva": "0x2000", "name": "cRZFile::Ops", "src": "src/rz/cRZFile.h", "test": "tests/rz_file.cpp"},
    {"rva": "0x2100", "name": "cRZFile::Seek", "src": "src/rz/cRZFile.size.cpp", "test": "tests/rz_file.cpp"},
    {"rva": "0x2200", "name": "cRZFile::Grow", "src": "src/rz/cRZFile.cpp"},  # reimplemented, no test of its own
    {"rva": "0x4000", "name": "cTable::Row", "src": "src/gz/Table.cpp", "test": "tests/table.cpp"},
]


class Blocks(unittest.TestCase):
    def test_functions_and_classes(self):
        quals = [(b.qual, b.kind) for b in C.blocks(SRC)]
        self.assertEqual(quals, [("cShader::SetContext", "function"), ("cShader::EndBlock", "function"),
                                 ("Helper", "function"), ("cInline::Get", "function")])
        at = SRC.index("x + 1")
        self.assertEqual(C.enclosing(C.blocks(SRC), at).qual, "cShader::EndBlock")  # a lambda inside: the function
        self.assertIsNone(C.enclosing(C.blocks(SRC), SRC.index("namespace")))

    def test_template_struct_is_a_container(self):
        text = "template <class T> struct Box {\n    T Get() { return v; }\n    T v;\n};\n"
        self.assertEqual([b.qual for b in C.blocks(text)], ["Box::Get"])

    def test_wrapper_macros(self):
        blocks = C.test_blocks(TESTS["tests/lot.cpp"])
        self.assertEqual([(b.name, b.rva) for b in blocks],
                         [("LotInfo_GetId", "0x3000"), ("LotInfo_GetName", "0x3010"), ("NHoodOcc_Init", "0x3020")])
        occ = blocks[2]
        self.assertIn("Init(0x3030)", TESTS["tests/lot.cpp"][occ.start:occ.end])  # the block after the call is its body


class Select(unittest.TestCase):
    def setUp(self):
        self.tests = T.scan_tests(texts=TESTS)

    def names(self, filt, read=None):
        return [t["name"] or "dyn:" + t["file"] for t, _ in T.select(self.tests, filt, read)]

    def test_registry(self):
        by = {t["name"]: t for t in self.tests if t["name"]}
        self.assertEqual(by["Shader_EndBlock"]["rva"], "0x1100")  # a constant from the included header
        self.assertEqual(by["Shader_EndBlock"]["mentions"], {"0x1100"})  # its comment line and constant
        self.assertEqual(by["Shader_SetContext"]["mentions"], {"0x1000"})
        self.assertIn("0x3030", by["NHoodOcc_Init"]["mentions"])

    def test_harness_semantics(self):
        self.assertEqual(self.names("Shader_"), ["Shader_SetContext", "Shader_EndBlock"])
        self.assertEqual(self.names("shader_endblock"), [])  # names are case-sensitive
        self.assertEqual(self.names("GZ_SHADER.cpp"), ["Shader_SetContext", "Shader_EndBlock"])  # stems are not
        self.assertEqual(self.names("EndBlock,RZFile"), ["Shader_EndBlock", "RZFile_Ops"])
        self.assertEqual(self.names("@list", lambda p: "RZFile_Ops\n\nShader_EndBlock\n"),
                         ["Shader_EndBlock", "RZFile_Ops"])
        self.assertEqual(self.names("dyn"), ["dyn:tests/dyn.cpp"])
        self.assertEqual(self.names("COMDirectors_Construct_cFoo"), ["dyn:tests/dyn.cpp"])  # may match
        self.assertEqual(self.names("Nothing"), [])


class Reach(unittest.TestCase):
    def check(self, filt, targets):
        return T.check(filt, targets, root=REPO, tests=T.scan_tests(texts=TESTS), entries=ENTRIES,
                       includes=lambda rel: {"tests/gz_shader.h"} if rel == "tests/gz_shader.cpp" else set())

    def test_ky_case_same_file_other_function_is_refused(self):
        ok, lines, _ = self.check("Shader_SetContext", [("src/gz/Shader.cpp", "cShader::EndBlock")])
        self.assertFalse(ok)
        self.assertIn("tests that would: Shader_EndBlock", lines[-1])
        ok, _, info = self.check("Shader_EndBlock", [("src/gz/Shader.cpp", "cShader::EndBlock")])
        self.assertTrue(ok)
        ok, _, _ = self.check("gz_shader", [("src/gz/Shader.cpp", "cShader::EndBlock")])
        self.assertTrue(ok)

    def test_helper_without_entry_uses_the_file_rule(self):
        ok, lines, _ = self.check("Shader_SetContext", [("src/gz/Shader.cpp", "Helper")])
        self.assertTrue(ok, lines)
        self.assertTrue(any("[file (no status entry is named Helper)]" in l for l in lines), lines)
        ok, lines, _ = self.check("RZFile", [("src/gz/Shader.cpp", "Helper")])
        self.assertFalse(ok)

    def test_function_no_test_names_falls_back_to_its_test_file(self):
        # cRZFile::Seek (0x2100) is named nowhere: tests/rz_file.cpp, its entry's test, counts; same stem .h/.size.cpp
        ok, lines, _ = self.check("RZFile_Ops", [("src/rz/cRZFile.size.cpp", "cRZFile::Seek")])
        self.assertTrue(ok, lines)
        ok, _, _ = self.check("Shader", [("src/rz/cRZFile.size.cpp", "cRZFile::Seek")])
        self.assertFalse(ok)

    def test_function_without_test_named_nowhere_uses_the_file_rule(self):
        ok, lines, _ = self.check("RZFile_Ops", [("src/rz/cRZFile.cpp", "cRZFile::Grow")])
        self.assertTrue(ok, lines)
        self.assertIn("which no test names", lines[-2])

    def test_rva_in_a_shared_table(self):
        ok, lines, _ = self.check("Table_All", [("src/gz/Table.cpp", "cTable::Row")])
        self.assertTrue(ok, lines)
        self.assertIn("outside its DIFF_TEST blocks", lines[-1])

    def test_own_test_file_silent_about_the_rva(self):
        # an entry whose RVA another file names (lot.cpp's NHoodOcc_Init), while its own test file never does
        entries = ENTRIES + [{"rva": "0x3030", "name": "cRZFile::Flush", "src": "src/rz/cRZFile.cpp",
                              "test": "tests/rz_file.cpp"}]
        ok, lines, _ = T.check("RZFile_Ops", [("src/rz/cRZFile.cpp", "cRZFile::Flush")], root=REPO,
                               tests=T.scan_tests(texts=TESTS), entries=entries, includes=lambda rel: set())
        self.assertTrue(ok, lines)
        self.assertIn("names none of its RVAs", lines[-1])
        ok, lines, _ = T.check("LotInfo", [("src/rz/cRZFile.cpp", "cRZFile::Flush")], root=REPO,
                               tests=T.scan_tests(texts=TESTS), entries=entries, includes=lambda rel: set())
        self.assertFalse(ok, lines)  # lot.cpp's tests don't name it either (only NHoodOcc_Init does)
        self.assertIn("NHoodOcc_Init", lines[-1])

    def auto(self, targets):
        return T.auto_filter(targets, root=REPO, tests=T.scan_tests(texts=TESTS), entries=ENTRIES,
                             includes=lambda rel: {"tests/gz_shader.h"} if rel == "tests/gz_shader.cpp" else set())

    def test_auto_filter_names_the_reaching_test_files(self):
        filt, lines = self.auto([("src/gz/Shader.cpp", "cShader::EndBlock"), ("src/rz/cRZFile.size.cpp", "cRZFile::Seek"),
                                 ("src/gz/Shader.cpp", "Helper")])
        self.assertEqual(filt, "gz_shader,rz_file")  # each stem once, in target order
        self.assertEqual(len(lines), 3)
        # the derived filter passes check() for the same targets
        ok, lines, _ = self.check(filt, [("src/gz/Shader.cpp", "cShader::EndBlock"), ("src/rz/cRZFile.size.cpp", "cRZFile::Seek")])
        self.assertTrue(ok, lines)

    def test_auto_filter_refuses_an_unreached_target(self):
        filt, lines = self.auto([("src/gz/Shader.cpp", "cShader::EndBlock"), ("src/gz/Other.cpp", None)])
        self.assertIsNone(filt)
        self.assertIn("no test in tests/ reaches src/gz/Other.cpp", lines[-1])

    def test_selects_nothing(self):
        ok, lines, _ = self.check("MaterialCommandz", [("src/gz/Shader.cpp", None)])
        self.assertFalse(ok)
        self.assertIn("selects no test", lines[0])

    def test_unknown_file(self):
        ok, lines, _ = self.check("Shader", [("src/gz/Other.cpp", None)])
        self.assertFalse(ok)
        self.assertIn("no test in tests/ reaches it", lines[-2])
        # no entry has the file as its src: the line says to write the reimplemented entry first
        self.assertIn("what to do: no status entry has src src/gz/Other.*", lines[-1])
        self.assertIn("`reimplemented` entry", lines[-1])
        self.assertIn("db/status/<group>.jsonl first", lines[-1])

    def test_function_without_entry_says_what_to_do(self):
        ok, lines, _ = self.check("RZFile", [("src/gz/Shader.cpp", "Helper")])
        self.assertFalse(ok)
        self.assertIn("what to do: no status entry is named Helper", lines[-1])
        self.assertIn("db/status/<group>.jsonl first", lines[-1])
        # a function with an entry gets no such line
        ok, lines, _ = self.check("Shader_SetContext", [("src/gz/Shader.cpp", "cShader::EndBlock")])
        self.assertFalse(ok)
        self.assertFalse(any("what to do" in l for l in lines), lines)

    def test_each_part_must_select_a_test(self):
        ok, lines, _ = self.check("Shader_EndBlock,LotImposterDesign_*,gz_shader,Nope", [("src/gz/Shader.cpp", "cShader::EndBlock")])
        self.assertFalse(ok)
        self.assertIn("'LotImposterDesign_*', 'Nope'", lines[0])
        ok, lines, _ = self.check("Shader_EndBlock,gz_shader.cpp,RZFile", [("src/gz/Shader.cpp", "cShader::EndBlock")])
        self.assertTrue(ok, lines)

    def test_registering_stems(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "tests").mkdir()
            for rel, text in TESTS.items():
                (Path(d) / rel).write_text(text, encoding="utf-8")
            (Path(d) / "tests/fakes.cpp").write_text("int helper() { return 1; }\n", encoding="utf-8")
            stems = T.registering_stems(d)
        self.assertIn("gz_shader", stems)
        self.assertIn("dyn", stems)
        self.assertNotIn("fakes", stems)

    def test_targets_of_mutants(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "src").mkdir()
            (Path(d) / "src/S.cpp").write_text(SRC, encoding="utf-8")
            mutants = [{"file": "src/S.cpp", "old": "a = 1", "new": "a = 2"},
                       {"file": "src/S.cpp", "edits": [{"old": "x * 2", "new": "x * 3"}, {"old": "return 4", "new": "return 5"}]},
                       {"file": "src/S.cpp", "old": "namespace nGZ {", "new": "namespace nGZ2 {"}]
            self.assertEqual(T.targets_of(mutants, d), [("src/S.cpp", "cShader::SetContext"), ("src/S.cpp", "Helper"),
                                                        ("src/S.cpp", "cInline::Get"), ("src/S.cpp", None)])


    def test_header_without_entries_uses_includers(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "src/gz").mkdir(parents=True)
            (Path(d) / "src/gz/ShaderDetail.h").write_text("inline void Copy() {}\n", encoding="utf-8")
            (Path(d) / "src/gz/Shader.cpp").write_text('#include "gz/ShaderDetail.h"\n', encoding="utf-8")
            (Path(d) / "src/gz/Unused.h").write_text("inline void Unused() {}\n", encoding="utf-8")
            tests = T.scan_tests(texts=TESTS)
            ok, lines, _ = T.check("gz_shader", [("src/gz/ShaderDetail.h", "Copy")], root=d, tests=tests,
                                   entries=ENTRIES, includes=lambda rel: set())
            self.assertTrue(ok, lines)
            self.assertTrue(any("includes src/gz/ShaderDetail.h" in l or "via src/gz/ShaderDetail.h" in l
                                for l in lines), lines)
            filt, auto_lines = T.auto_filter([("src/gz/ShaderDetail.h", "Copy")], root=d, tests=tests,
                                             entries=ENTRIES, includes=lambda rel: set())
            self.assertEqual(filt, "gz_shader", auto_lines)
            # An unincluded header is still refused.
            ok, lines, _ = T.check("gz_shader", [("src/gz/Unused.h", "Unused")], root=d, tests=tests,
                                   entries=ENTRIES, includes=lambda rel: set())
            self.assertFalse(ok)

    def test_declared_testselect_directive(self):
        texts = {
            "tests/anim_accept.cpp": (
                "// testselect: src/sg/cProxy.cpp, src/sg/cOther.h\n"
                "DIFF_TEST(AnimAccept_Sweep, 0) {}\n"
            ),
        }
        entries = [{"rva": "0x900010", "name": "cProxy::Get", "src": "src/sg/cProxy.cpp", "test": "tests/other.cpp"}]
        tests = T.scan_tests(texts=texts)
        ok, lines, _ = T.check("AnimAccept_Sweep", [("src/sg/cProxy.cpp", "cProxy::Get")],
                               tests=tests, entries=entries, includes=lambda rel: set())
        self.assertTrue(ok, lines)
        self.assertTrue(any("// testselect: src/sg/cProxy" in l for l in lines), lines)
        ok2, _, _ = T.check("AnimAccept_Sweep", [("src/sg/cUnrelated.cpp", "cUnrelated::Get")],
                            tests=tests, entries=entries, includes=lambda rel: set())
        self.assertFalse(ok2)


SPLIT_TESTS = {
    "tests/anim_skel.cpp": "DIFF_TEST(AnimSkel_Step, 0x5000) { Step(ctx); }\n",
    "tests/anim_skel_tail.cpp": "DIFF_TEST(AnimSkel_Tail, 0x5100) { Tail(ctx); }\n",
    "tests/other.cpp": "DIFF_TEST(Other_Run, 0x6000) { Run(ctx); }\n",
}
SPLIT_ENTRIES = [
    {"rva": "0x5000", "name": "cAnimSkel::Step", "src": "src/sg/cAnimSkel.cpp", "test": "tests/anim_skel.cpp"},
    {"rva": "0x5100", "name": "cAnimSkel::Tail", "src": "src/sg/cAnimSkelOther.cpp", "test": "tests/anim_skel_tail.cpp"},
    {"rva": "0x6000", "name": "cOther::Run", "src": "src/sg/cOther.cpp", "test": "tests/other.cpp"},
    # the same stem in another folder must never pair
    {"rva": "0x7000", "name": "cAnimSkel::Far", "src": "src/ts/cAnimSkel.cpp", "test": "tests/other.cpp"},
]


class SplitTU(unittest.TestCase):
    """A split-TU helper .cpp with no status entry of its own pairs with its companion header's class, and only that."""

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.root = Path(self.dir.name)
        self.addCleanup(self.dir.cleanup)
        self.tests = T.scan_tests(texts=SPLIT_TESTS)

    def put(self, rel, text="int x;\n"):
        (self.root / rel).parent.mkdir(parents=True, exist_ok=True)
        (self.root / rel).write_text(text, encoding="utf-8", newline="\n")

    def check(self, filt, rel, entries=SPLIT_ENTRIES):
        return T.check(filt, [(rel, "Helper")], root=self.root, tests=self.tests, entries=entries,
                       includes=lambda r: set())

    def auto(self, rel, entries=SPLIT_ENTRIES):
        return T.auto_filter([(rel, "Helper")], root=self.root, tests=self.tests, entries=entries,
                             includes=lambda r: set())

    def test_companion_header_pairs_the_helper_with_its_class(self):
        self.put("src/sg/cAnimSkel.h")
        self.put("src/sg/cAnimSkelTail.cpp", '#include "sg/cAnimSkel.h"\n')
        ok, lines, _ = self.check("AnimSkel", "src/sg/cAnimSkelTail.cpp")
        self.assertTrue(ok, lines)
        self.assertTrue(any("split-TU via header cAnimSkel.h" in l for l in lines), lines)
        self.assertEqual(self.auto("src/sg/cAnimSkelTail.cpp")[0], "anim_skel,anim_skel_tail")

    def test_the_other_folders_class_and_unrelated_tests_are_not_reached(self):
        self.put("src/sg/cAnimSkel.h")
        self.put("src/sg/cAnimSkelTail.cpp", '#include "sg/cAnimSkel.h"\n')
        ok, lines, _ = self.check("Other_Run", "src/sg/cAnimSkelTail.cpp")
        self.assertFalse(ok, lines)

    def test_included_prefix_header_pairs_when_no_stem_header_exists(self):
        self.put("src/sg/cAnimSkel.h")
        self.put("src/sg/cAnimSkelStepOutlet.cpp", '#include "sg/cAnimSkel.h"\n')
        ok, lines, _ = self.check("AnimSkel_Step", "src/sg/cAnimSkelStepOutlet.cpp")
        self.assertTrue(ok, lines)
        self.assertTrue(any("split-TU via header cAnimSkel.h" in l for l in lines), lines)

    def test_the_longest_header_with_entries_wins(self):
        self.put("src/sg/cAnimSkel.h")
        self.put("src/sg/cAnimSkelOther.h")
        self.put("src/sg/cAnimSkelOtherTail.cpp", '#include "sg/cAnimSkel.h"\n#include "sg/cAnimSkelOther.h"\n')
        ok, lines, _ = self.check("AnimSkel_Tail", "src/sg/cAnimSkelOtherTail.cpp")
        self.assertTrue(ok, lines)
        self.assertTrue(any("via header cAnimSkelOther.h" in l for l in lines), lines)
        # cAnimSkelOther's class is a longer match than cAnimSkel's, so cAnimSkel::Step's test is not selected by it
        ok, _, _ = self.check("AnimSkel_Step", "src/sg/cAnimSkelOtherTail.cpp")
        self.assertFalse(ok)

    def test_a_name_that_only_shares_letters_is_not_the_class(self):
        self.put("src/sg/cAnimSkel.h")
        self.put("src/sg/cAnimSkelbar.cpp", '#include "sg/cAnimSkel.h"\n')
        ok, lines, _ = self.check("AnimSkel", "src/sg/cAnimSkelbar.cpp")
        self.assertFalse(ok, lines)
        self.assertEqual(self.auto("src/sg/cAnimSkelbar.cpp")[0], None)

    def test_no_header_or_a_header_without_entries_stays_unpaired(self):
        self.put("src/sg/cNoHeaderTail.cpp")
        ok, _, _ = self.check("AnimSkel", "src/sg/cNoHeaderTail.cpp")
        self.assertFalse(ok)
        self.put("src/sg/cNoRows.h")
        self.put("src/sg/cNoRowsTail.cpp")
        ok, _, _ = self.check("AnimSkel", "src/sg/cNoRowsTail.cpp")
        self.assertFalse(ok)

    def test_a_header_in_another_folder_does_not_pair(self):
        self.put("src/ts/cAnimSkel.h")
        self.put("src/sg/cAnimSkelTail.cpp", '#include "ts/cAnimSkel.h"\n')
        ok, _, _ = self.check("AnimSkel", "src/sg/cAnimSkelTail.cpp")
        self.assertFalse(ok)
        self.put("src/sg/cAnimSkelTail.cpp", '#include "ts/cAnimSkel.h"\n')
        ok, lines, _ = self.check("Other_Run", "src/sg/cAnimSkelTail.cpp")
        self.assertFalse(ok, lines)

    def test_a_file_with_its_own_entries_keeps_the_ordinary_rule(self):
        self.put("src/sg/cAnimSkel.h")
        self.put("src/sg/cAnimSkel.cpp")
        ok, lines, _ = self.check("AnimSkel_Step", "src/sg/cAnimSkel.cpp")
        self.assertTrue(ok, lines)
        self.assertFalse(any("split-TU" in l for l in lines), lines)
        # the ordinary rule does not widen to the sibling class
        ok, _, _ = self.check("AnimSkel_Tail", "src/sg/cAnimSkel.cpp")
        self.assertFalse(ok)

    def test_headers_themselves_are_not_split_tus(self):
        self.put("src/sg/cAnimSkel.h")
        self.put("src/sg/cAnimSkelTail.h")
        self.assertEqual(T.split_tu_entries(self.root, "src/sg/cAnimSkelTail.h", SPLIT_ENTRIES), ([], None, []))


class RedirectTable(unittest.TestCase):
    """Lane 261223zze: the hook table that sends the image's Lua to ours; library functions have no status entries."""
    TABLE = "src/hook/tables/LibRedirect.cpp"
    TEXT = ("// was {\"Lib_old\", 0x7777, 32, 0x1}\n"
            "const HookSpec kHooks[] = {\n    {\"Lib_open\", 0x7000, 32, 0x1, reinterpret_cast<void *>(&lib_open)},\n"
            "    {\"Lib_close\", 0x7010, 32, 0x2, reinterpret_cast<void *>(&lib_close)},\n};\n")
    TEXTS = {
        "tests/lib.cpp": "DIFF_TEST(Lib_Api, 0x7000) { A(ctx); }\nDIFF_TEST(Lib_Text, 0x7990) { B(ctx); }\n",
        "tests/declares.cpp": "// testselect: src/hook/tables/LibRedirect.cpp\nDIFF_TEST(Other_Run, 0x8000) { C(ctx); }\n",
        "tests/user.cpp": "DIFF_TEST(User_Run, 0x9000) { ctx.Original<Fn>(0x7000)(); }\n",
        "tests/old.cpp": "DIFF_TEST(Old_Run, 0x7777) { D(ctx); }\n",
    }

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        for name in ("LibRedirect.cpp", "Lib.cpp"):
            path = self.root / "src/hook/tables" / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(self.TEXT, encoding="utf-8")
        self.tests = T.scan_tests(self.root, self.TEXTS)

    def check(self, filt, table=TABLE, entries=()):
        return T.check(filt, [(table, None)], self.root, tests=self.tests, entries=list(entries), includes=lambda rel: [])

    def test_a_test_file_about_a_row_reaches_it_without_entries(self):
        for filt in ("Lib_Api", "Lib_Text", "lib", "Other_Run"):
            ok, lines, _ = self.check(filt)
            self.assertTrue(ok, (filt, lines))
        self.assertIn("redirect table, 2 rows", "\n".join(lines))

    def test_unrelated_filters_are_still_refused(self):
        for filt in ("User_Run", "Old_Run"):  # a test that only calls a row; a row in a comment
            ok, lines, _ = self.check(filt)
            self.assertFalse(ok, (filt, lines))
            self.assertIn("a redirect table needs no status entry", "\n".join(lines))

    def test_auto(self):
        filt, lines = T.auto_filter([(self.TABLE, None)], self.root, tests=self.tests, entries=[], includes=lambda rel: [])
        self.assertEqual(filt, "declares,lib", lines)

    def test_other_tables_still_need_entries(self):
        ok, lines, _ = self.check("Lib_Api", "src/hook/tables/Lib.cpp")
        self.assertFalse(ok)
        self.assertIn("no status entry has src", "\n".join(lines))

    def test_the_real_table(self):
        self.assertIn("0xc7da60", T.redirect_rvas("src/hook/tables/Lua50Redirect.cpp"))


# Astra 6.3 review #2: comments, strings and both-sides stand-ins don't make a test reach a function.
STANDS = {
    "tests/model_effect.cpp": """\
// Attach and its callees (0xc05be0 GetWhiteMaterial is tested in model_effect_parts.cpp, stood in here)
struct Stands {
    shape::StandIn matId{0xc05be0u, &cEffect::GetWhiteMaterial, &StandMatId};
};
DIFF_TEST(Effect_Attach, 0xc05cf0)
{
    Stands stands;
    Pair(ctx, stands.matId);
}
""",
    "tests/model_effect_parts.cpp": """\
// GetWhiteMaterial (0xc05be0)
DIFF_TEST(Effect_WhiteMaterial, 0xc05be0)
{
    shape::StandIn manager{0xae8900, &GetManager, &StandMatMgr};
    Pair(ctx, {ctx.Original<Fn>(0xc05be0), &cEffect::GetWhiteMaterial});
}
""",
}
STAND_ENTRIES = [
    {"rva": "0xc05cf0", "name": "cEffect::Attach", "src": "src/ts/cEffect.cpp", "test": "tests/model_effect.cpp"},
    {"rva": "0xc05be0", "name": "cEffect::GetWhiteMaterial", "src": "src/ts/cEffect.cpp",
     "test": "tests/model_effect_parts.cpp"},
]
WHITE = ("src/ts/cEffect.cpp", "cEffect::GetWhiteMaterial")


def run(filt, target, texts, entries):
    return T.check(filt, [target], root=REPO, tests=T.scan_tests(texts=texts), entries=entries,
                   includes=lambda rel: set())


def auto_of(target, texts, entries):
    return T.auto_filter([target], root=REPO, tests=T.scan_tests(texts=texts), entries=entries,
                         includes=lambda rel: set())[0]


class CommentsAndStandIns(unittest.TestCase):
    def test_stood_in_function_is_not_reached_by_the_file_standing_it_in(self):
        ok, lines, _ = run("model_effect", WHITE, STANDS, STAND_ENTRIES)
        self.assertFalse(ok, lines)
        self.assertTrue(any("stood in on both sides" in l and "tests/model_effect.cpp" in l for l in lines), lines)
        for filt in ("model_effect_parts", "Effect_WhiteMaterial"):
            ok, lines, _ = run(filt, WHITE, STANDS, STAND_ENTRIES)
            self.assertTrue(ok, lines)
        self.assertEqual(auto_of(WHITE, STANDS, STAND_ENTRIES), "model_effect_parts")

    def test_suffixed_literals_and_constants(self):
        texts = {"tests/sfx.cpp": """\
constexpr uint32_t kB = 0x2000UL;
DIFF_TEST(Sfx_A, 0x1000u) {}
DIFF_TEST(Sfx_B, kB) {}
DIFF_TEST(Sfx_C, 0x3000) { ctx.Original<Fn>(0x4000u); Call(0x5000ull); }
"""}
        by = {t["name"]: t for t in T.scan_tests(texts=texts)}
        self.assertEqual((by["Sfx_A"]["rva"], by["Sfx_B"]["rva"]), ("0x1000", "0x2000"))
        self.assertEqual(by["Sfx_C"]["code"], {"0x3000", "0x4000", "0x5000"})

    def test_comments_and_strings_do_not_reach(self):
        texts = {"tests/own.cpp": "DIFF_TEST(Own_A, 0x1000) { Run(ctx); }\n",
                 "tests/talk.cpp": """\
// covers 0x7000
DIFF_TEST(Talk_A, 0x1000)
{
    /* 0x7000u */ ctx.Fail("expected 0x7000");
}
""",
                 "tests/direct.cpp": "DIFF_TEST(Direct_A, 0x7000) {}\n"}
        entries = [{"rva": "0x7000", "name": "cX::Get", "src": "src/x/cX.cpp", "test": "tests/own.cpp"}]
        ok, lines, _ = run("Talk_A", ("src/x/cX.cpp", "cX::Get"), texts, entries)
        self.assertFalse(ok, lines)
        self.assertTrue(any("named only in a comment (0x7000): tests/talk.cpp" in l for l in lines), lines)
        # the entry's own test file names it nowhere in code: its tests still count (virtual calls)
        ok, lines, _ = run("Own_A", ("src/x/cX.cpp", "cX::Get"), texts, entries)
        self.assertTrue(ok, lines)

    def test_direct_references_in_a_file_that_also_stands_it_in(self):
        texts = {"tests/mixed.cpp": """\
DIFF_TEST(Mixed_Stands, 0x1000)
{
    shape::StandIn s{0x7000u, &cX::Get, &Fake};
    Run(ctx, s);
}
DIFF_TEST(Mixed_Direct, 0x1000)
{
    Pair(ctx.Original<Fn>(0x7000), &cX::Get);
}
static void Shared(difftest::Context &ctx) { ctx.Original<Fn>(0x7000)(); }
DIFF_TEST(Mixed_Helper, 0x1000) { Shared(ctx); }
"""}
        entries = [{"rva": "0x7000", "name": "cX::Get", "src": "src/x/cX.cpp", "test": "tests/other.cpp"}]
        by = {t["name"]: t for t in T.scan_tests(texts=texts)}
        self.assertNotIn("0x7000", by["Mixed_Stands"]["code"])
        self.assertIn("0x7000", by["Mixed_Direct"]["code"])
        self.assertNotIn("0x7000", by["Mixed_Helper"]["code_free"])  # the file stands it in: no file-level reach
        _, _, info = run("mixed", ("src/x/cX.cpp", "cX::Get"), texts, entries)
        self.assertEqual([t["name"] for t, _ in info["reaching"][("src/x/cX.cpp", "cX::Get")]], ["Mixed_Direct"])

    def test_shared_helper_and_both_idiom(self):
        texts = {"tests/help.cpp": """\
static void Shared(difftest::Context &ctx) { ctx.Original<Fn>(0x7000)(); }
DIFF_TEST(Help_A, 0x1000) { Shared(ctx); }
""",
                 "tests/both.cpp": """\
DIFF_TEST(Both_A, 0x1000)
{
    fixture.Both(0x7000, &Fake);
}
"""}
        entries = [{"rva": "0x7000", "name": "cX::Get", "src": "src/x/cX.cpp", "test": "tests/help.cpp"}]
        target = ("src/x/cX.cpp", "cX::Get")
        self.assertTrue(run("Help_A", target, texts, entries)[0])
        self.assertFalse(run("Both_A", target, texts, entries)[0])

    def test_stand_in_declared_in_an_included_header(self):
        texts = {"tests/st_stands.h": "struct Stands { shape::StandIn s{0x7000u, &cX::Get, &Fake}; };\n",
                 "tests/st.cpp": """\
#include "st_stands.h"
// testselect: src/x/cX.cpp
static const uint32_t kRows[] = {0x7000};
DIFF_TEST(St_A, 0x1000) { Stands s; }
""",
                 "tests/direct.cpp": "DIFF_TEST(Direct_A, 0x7000) {}\n"}
        entries = [{"rva": "0x7000", "name": "cX::Get", "src": "src/x/cX.cpp", "test": "tests/st.cpp"}]
        ok, lines, _ = run("St_A", ("src/x/cX.cpp", "cX::Get"), texts, entries)
        self.assertFalse(ok, lines)  # not by its table, its declaration or as the entry's own file
        # A helper of the same unit with no entry of its own still counts the file (only cX::Get is stood in).
        self.assertTrue(run("St_A", ("src/x/cX.cpp", "Helper"), texts, entries)[0])

    def test_file_rule_fallback_skips_files_standing_the_function_in(self):
        texts = {"tests/st.cpp": """\
DIFF_TEST(St_A, 0x1000) { shape::StandIn s{0x7000u, &cX::Get, &Fake}; }
""",
                 "tests/vt.cpp": "DIFF_TEST(Vt_A, 0x1000) { CallSlots(ctx); }\n"}
        entries = [{"rva": "0x1000", "name": "cX::Attach", "src": "src/x/cX.cpp", "test": "tests/st.cpp"},
                   {"rva": "0x2000", "name": "cX::Other", "src": "src/x/cX.cpp", "test": "tests/vt.cpp"},
                   {"rva": "0x7000", "name": "cX::Get", "src": "src/x/cX.cpp"}]
        target = ("src/x/cX.cpp", "cX::Get")
        ok, lines, _ = run("St_A", target, texts, entries)
        self.assertFalse(ok, lines)
        self.assertTrue(run("Vt_A", target, texts, entries)[0])

    def test_declared_reach_without_a_stand_in(self):
        texts = {"tests/vc.cpp": "// testselect: src/x/cX.cpp\nDIFF_TEST(Vc_A, 0x1000) { obj->Get(); }\n",
                 "tests/direct.cpp": "DIFF_TEST(Direct_A, 0x7000) {}\n"}
        entries = [{"rva": "0x7000", "name": "cX::Get", "src": "src/x/cX.cpp", "test": "tests/direct.cpp"}]
        self.assertTrue(run("Vc_A", ("src/x/cX.cpp", "cX::Get"), texts, entries)[0])

    def test_dynamic_registration(self):
        texts = {"tests/dyn.cpp": """\
static const uint32_t kRvas[] = {0x7000u};
void Register() { for (auto r : kRvas) new difftest::Registrar(Name("Dyn_Get_", r), r, Body); }
"""}
        entries = [{"rva": "0x7000", "name": "cX::Get", "src": "src/x/cX.cpp", "test": "tests/dyn.cpp"}]
        target = ("src/x/cX.cpp", "cX::Get")
        self.assertTrue(run("dyn", target, texts, entries)[0])
        self.assertTrue(run("Dyn_Get_", target, texts, entries)[0])

    def test_auto_prefers_owning_tests_and_direct_registrations(self):
        texts = {"tests/own.cpp": "DIFF_TEST(Own_A, 0x1000) { ctx.Original<Fn>(0x7000); }\n",
                 "tests/direct.cpp": "DIFF_TEST(Direct_A, 0x7000) {}\n",
                 "tests/caller.cpp": "DIFF_TEST(Caller_A, 0x1000) { ctx.Original<Fn>(0x7000); }\n"}
        entries = [{"rva": "0x7000", "name": "cX::Get", "src": "src/x/cX.cpp", "test": "tests/own.cpp"}]
        target = ("src/x/cX.cpp", "cX::Get")
        self.assertEqual(auto_of(target, texts, entries), "direct,own")
        self.assertEqual(auto_of(target, {"tests/caller.cpp": texts["tests/caller.cpp"]}, entries), "caller")
        self.assertTrue(run("Caller_A", target, texts, entries)[0])  # still accepted when named


class RealRepo(unittest.TestCase):
    """Lane KY's coordinator mutants: cShaderCommand::EndBlock under --filter MaterialCommands."""

    def test_white_material_is_not_reached_through_its_stand_in(self):
        # Lane 261217t: tests/ts_model_effect.cpp names 0xc05be0 in a comment and stands it in on both sides.
        target = [("src/ts/cTSModelEffect.cpp", "cTSModelEffect::GetWhiteMaterial")]
        tests = T.scan_tests()
        ok, lines, _ = T.check("ts_model_effect", target, tests=tests)
        self.assertFalse(ok, lines)
        for filt in ("ts_model_effect_parts", "ModelEffect_WhiteMaterial"):
            ok, lines, _ = T.check(filt, target, tests=tests)
            self.assertTrue(ok, lines)
        filt, lines = T.auto_filter(target, tests=tests)
        self.assertEqual(filt, "ts_model_effect_parts", lines)

    def test_ky(self):
        ok, lines, _ = T.check("MaterialCommands", [("src/gz/MaterialCommands.cpp", "cShaderCommand::EndBlock")])
        self.assertFalse(ok, lines)
        self.assertIn("ShaderCommand_EndBlock", lines[-1])
        ok, lines, _ = T.check("ShaderCommand_EndBlock", [("src/gz/MaterialCommands.cpp", "cShaderCommand::EndBlock")])
        self.assertTrue(ok, lines)

    def test_detail_header_includer_auto_filter(self):
        # Lane 261206i's CopyWords helper header has no status entries of its own, only includers in cDeviceStateDX*.
        filt, lines = T.auto_filter([("src/gz/cDeviceStateDXDetail.h", "devstate_detail::CopyWords")])
        self.assertIsNotNone(filt, lines)
        self.assertIn("gz_device_state_dx", filt.split(","))


if __name__ == "__main__":
    unittest.main()
