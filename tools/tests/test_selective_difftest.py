#!/usr/bin/env python3
"""Tests for the selective test runner in build-sel/: tools/covselect.py's plan, tools/difftest.ps1 -Selective (with the build
replaced), tools/mutate.py's choice of runner, and what the checks read the results' runner from. Run:

  tools/py -I tools/tests/test_selective_difftest.py
"""
import contextlib
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import textwrap
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import covselect as C  # noqa: E402
import mutate as M  # noqa: E402
import tsdb  # noqa: E402

TESTS = {
    "alpha.cpp": "DIFF_TEST(Alpha_One, 1) {}\nDIFF_TEST(Alpha_Two, 2) {}\n",
    "beta.cpp": "DIFF_TEST(Beta_One, 3) {}\n",
    "thing.cpp": "DIFF_TEST(Thing_One, 4) { cGZThing t; }\n",
    "pairs.cpp": "int shared;\n",
}
UNDEFINED = ("lld-link: error: undefined symbol: {}\n"
             ">>> referenced by CMakeFiles\\difftest.dir\\Release\\tests\\pairs.obj:(void __cdecl Pairs(void))")
VFTABLE = UNDEFINED.format("_ts2_cGZThing_face_vftable")
METHOD = UNDEFINED.format("public: virtual void __thiscall cGZThing::Go(int)")
UNWRITTEN = UNDEFINED.format("public: void __thiscall cGZOther::NotWritten(int)")


def write_tests(root, files=TESTS):
    (root / "tests").mkdir(parents=True, exist_ok=True)
    for name, text in files.items():
        (root / "tests" / name).write_text(text, encoding="utf-8")


class Temp(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name).resolve()
        write_tests(self.root)
        self.tree = self.root / "build-sel"

    def script(self):
        return C.selection_files(self.tree / ".sel-selection.cmake")

    def configured(self):
        """What Invoke-Build does after a configure."""
        shutil.copy(self.tree / ".sel-selection.cmake", self.tree / ".sel-applied.cmake")


class Links(Temp):
    def test_the_class_of_a_symbol_from_either_linker(self):
        files = C.scan(self.root)
        for error in (VFTABLE, METHOD, UNDEFINED.format("public: __thiscall cGZThing::cGZThing(void)"),
                      UNDEFINED.format("const cGZThing::`vftable'"),
                      'pairs.obj : error LNK2001: unresolved external symbol _ts2_cGZThing_face_vftable'):
            with self.subTest(error):
                self.assertEqual(C.support_files(error, files, self.root), ["tests/thing.cpp"])
        for error in (UNWRITTEN, UNDEFINED.format("void __cdecl Free(struct cGZThing *)"), "x.cpp(1): error C2065: cGZThing"):
            with self.subTest(error):
                self.assertEqual(C.support_files(error, files, self.root), [])

    def test_the_referring_function_adds_no_files(self):  # its namespace, vtpair, is named by 393 test files
        error = ('pairs.obj : error LNK2019: unresolved external symbol _ts2_cGZThing_vftable referenced in function '
                 '"void const * __cdecl vtpair::`anonymous namespace\'::T(void)" (?T@?A0xefc54e63@vtpair@@YAPBXXZ)')
        (self.root / "tests/beta.cpp").write_text("using namespace vtpair;\nDIFF_TEST(Beta_One, 3) {}\n")
        self.assertEqual(C.support_files(error, C.scan(self.root), self.root), ["tests/thing.cpp"])

    def test_when_the_whole_runner_would_fail_too(self):
        files, chosen = C.scan(self.root), ["tests/pairs.cpp"]
        may = lambda error, selected=chosen: C.whole_runner_may_link(error, files, selected, self.root)  # noqa: E731
        self.assertFalse(may(UNWRITTEN))
        self.assertFalse(may(f"{VFTABLE}\n{UNWRITTEN}"))
        self.assertFalse(may('a.obj : error LNK2019: unresolved external symbol "int __cdecl Free(int)" (?Free@@YAHH@Z) '
                             'referenced in function _main'))
        self.assertTrue(may(VFTABLE))  # a derived class's test can emit it without naming the class
        self.assertTrue(may(UNDEFINED.format("_c_function")))
        self.assertTrue(may("checkgamebase: something else"))
        (self.root / "tests/beta.cpp").write_text("void cGZOther::NotWritten(int) {}\nDIFF_TEST(Beta_One, 3) {}\n")
        self.assertTrue(may(UNWRITTEN))
        self.assertFalse(may(UNWRITTEN, [*chosen, "tests/beta.cpp"]))


class Plan(Temp):
    def test_a_plan_a_link_error_and_the_memory_of_it(self):
        plan = C.sel_plan(self.root, "Alpha_One")
        self.assertEqual((plan["ok"], plan["files"], plan["of"], plan["matched"], plan["expected"]),
                         (True, 2, 4, 1, ["Alpha_One"]))
        self.assertEqual(self.script(), ["tests/alpha.cpp", "tests/pairs.cpp"])
        text = (self.tree / ".sel-selection.cmake").read_text()
        self.assertIn("set(TS2_SEL_TESTS ", text)
        self.assertNotIn("TS2_COV", text)
        plan = C.sel_plan(self.root, "Alpha_One", VFTABLE)
        self.assertEqual((plan["ok"], plan["added"]), (True, ["tests/thing.cpp"]))
        self.assertIn("tests/thing.cpp", self.script())
        self.assertEqual(json.loads((self.tree / ".sel-support.json").read_text()), ["tests/thing.cpp"])
        again = C.sel_plan(self.root, "Alpha_One", VFTABLE)
        self.assertEqual((again["ok"], again["whole"]), (False, True))
        self.assertEqual(C.sel_plan(self.root, "Alpha_One", UNWRITTEN)["whole"], False)
        self.assertEqual(C.sel_plan(self.root, "Beta_")["files"], 3)  # the support files stay

    def test_going_back_to_an_earlier_filter_changes_nothing(self):
        for filt, want in (("Alpha_", ["alpha", "pairs"]), ("Beta_", ["alpha", "beta", "pairs"]), ("Alpha_", ["alpha", "beta", "pairs"])):
            C.sel_plan(self.root, filt)
            self.configured()
            self.assertEqual(self.script(), [f"tests/{s}.cpp" for s in want])
        (self.root / "tests/beta.cpp").unlink()
        C.sel_plan(self.root, "Alpha_")
        self.assertEqual(self.script(), ["tests/alpha.cpp", "tests/pairs.cpp"])
        with mock.patch.object(C, "KEEP_MOST", 0):
            C.sel_plan(self.root, "Thing_")
        self.assertEqual(self.script(), ["tests/pairs.cpp", "tests/thing.cpp"])

    def test_covers(self):
        self.assertFalse(C.sel_covers(self.root, "Alpha_")["ok"])  # nothing built
        C.sel_plan(self.root, "Alpha_")
        self.assertFalse(C.sel_covers(self.root, "Alpha_")["ok"])  # planned, not configured
        self.configured()
        self.assertEqual(C.sel_covers(self.root, "Alpha_"), {"ok": True, "expected": ["Alpha_One", "Alpha_Two"]})
        got = C.sel_covers(self.root, "Alpha_,Beta_")
        self.assertFalse(got["ok"])
        self.assertIn("tests/beta.cpp", got["reason"])

    def test_several_filters_are_one_selection(self):
        files = C.scan(self.root)
        got = C.select_filters(files, ["Alpha_One", "beta"], self.root)
        self.assertEqual((got.matched, got.expected), (["tests/alpha.cpp", "tests/beta.cpp"], {"Alpha_One", "Beta_One"}))
        with self.assertRaises(C.Unresolved):
            C.select_filters(files, ["Alpha_One", "nope"], self.root)


class CurrentRunner(Temp):
    def put(self, name, when):
        path = self.root / name / "Release/difftest.exe"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b"")
        os.utime(path, (when, when))
        return path

    def test_the_newer_one(self):
        full = self.root / "build/Release/difftest.exe"
        self.assertEqual(C.current_runner(self.root), full)  # what is missing is the ordinary one
        partial = self.put("build-sel", 100)
        self.assertEqual(C.current_runner(self.root), partial)
        self.assertTrue(C.is_selective(partial))
        self.assertFalse(C.is_selective(self.put("build", 200)))
        self.assertEqual(C.current_runner(self.root), full)
        self.put("build-sel", 300)
        self.assertEqual(C.current_runner(self.root), partial)


# tools/common.ps1 for a tree without compiler: Invoke-Build takes its answers from builds.json, notes what it was asked
# in built.txt, and "configures" build-sel\ as the real one does.
COMMON = r"""
$root = (Resolve-Path "$PSScriptRoot\..").Path
$mainRoot = '@MAIN@'
$local = "$root\local"
$build = "$root\build"
$isWorktree = $env:FAKE_MAIN -ne '1'
function Set-LanePriority { }
function Invoke-Build([string]$Target, [string]$Config = 'Release') {
    $where = Split-Path -Leaf $build
    Add-Content "$root\built.txt" "$where $Target $Config $([bool]$env:TS2_SEL_SELECTION)"
    if ($env:TS2_SEL_SELECTION) { Copy-Item $env:TS2_SEL_SELECTION "$build\.sel-applied.cmake" -Force }
    $n = @(Get-Content "$root\built.txt").Count - 1
    $answer = @((Get-Content "$root\builds.json" -Raw | ConvertFrom-Json))[$n]
    $answer.lines
    if ($answer.fails) { throw $answer.fails }
    if (Test-Path "$root\fake\$where") {
        New-Item -ItemType Directory -Force "$build\$Config" | Out-Null
        Copy-Item "$root\fake\$where\*" "$build\$Config" -Force
    }
}
function Enter-ActiveBuild([string]$What, [int]$Floor, [double]$Waited) { [pscustomobject]@{ Active = 1; Share = 0 } }
function Exit-ActiveBuild($Entry) { }
"""
# A difftest.exe that "runs" the tests named in tests.txt beside it and ends with the code in code.txt, if there is one.
RUNNER = r"""
using System; using System.IO; using System.Linq;
public static class Fake {
    public static int Main(string[] args) {
        string here = AppDomain.CurrentDomain.BaseDirectory;
        string[] names = File.ReadAllLines(here + "tests.txt");
        string code = here + "code.txt";
        foreach (string n in names) Console.WriteLine("[pass] " + n + " (rva 0x1, 1 cases)");
        Console.WriteLine(names.Length + " run, 0 failed");
        if (!File.Exists(here + "nojson.txt"))
            File.WriteAllText(args[Array.IndexOf(args, "--json") + 1],
                "{\"tests\":[" + string.Join(",", names.Select(n => "{\"name\":\"" + n + "\"}")) + "]}");
        return File.Exists(code) ? int.Parse(File.ReadAllText(code)) : 0;
    }
}
"""


class ScriptRun(Temp):
    """tools/difftest.ps1 with Invoke-Build replaced."""

    def setUp(self):
        super().setUp()
        (self.root / "tools").mkdir()
        for name in ("difftest.ps1", "covselect.py", "testfilter.py", "cppblocks.py", "cpp_ast.py"):
            shutil.copy(ROOT / "tools" / name, self.root / "tools" / name)
        (self.root / "tools/common.ps1").write_text(COMMON.replace("@MAIN@", str(tsdb.main_root())))

    def run_script(self, *args, builds=(), main=False, **env):
        (self.root / "built.txt").unlink(missing_ok=True)
        (self.root / "builds.json").write_text(json.dumps(
            [{"lines": b[0].splitlines(), "fails": b[1]} for b in builds] + [{"lines": ["never asked"], "fails": "extra"}] * 2))
        full = {k: v for k, v in os.environ.items() if not k.startswith("TS2_")}
        full.update(env, FAKE_MAIN="1" if main else "0")
        done = subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                               str(self.root / "tools/difftest.ps1"), "-MinFreeGB", "0", *args],
                              capture_output=True, text=True, env=full, cwd=self.root)
        built = self.root / "built.txt"
        return done.returncode, done.stdout + done.stderr, built.read_text().splitlines() if built.exists() else []

    def full_runner(self):
        exe = self.root / "build/Release/difftest.exe"
        exe.parent.mkdir(parents=True, exist_ok=True)
        exe.write_bytes(b"")

    OK = ("", None)
    SEL, FULL = "build-sel difftest Release True", "build difftest Release False"


class Script(ScriptRun):
    """What -BuildOnly builds."""

    def test_when_a_run_is_selective_by_itself(self):
        rc, out, built = self.run_script("-BuildOnly", "-Filter", "Alpha_One", builds=[self.OK])
        self.assertEqual((rc, built), (0, [self.SEL]), out)
        self.assertIn("difftest: selective build in build-sel\\: 2 of 4 test files, 1 with a selected test", out)
        (self.root / "names.txt").write_text("Alpha_One\n")
        for args, more in ((("-Filter", "Alpha_One", "-NoSelective"), {}), ((), {}), (("-Filter", "@names.txt"), {}),
                           (("-Filter", "Alpha_One"), {"main": True}), (("-Filter", "Alpha_One"), {"TS2_NO_YIELD": "1"})):
            with self.subTest(args=args, more=more):
                rc, out, built = self.run_script("-BuildOnly", *args, builds=[self.OK], **more)
                self.assertEqual((rc, built), (0, [self.FULL]), out)
        rc, out, built = self.run_script("-BuildOnly", "-MutantLink", "-Filter", "Alpha_One", builds=[self.OK])
        self.assertEqual((rc, built), (0, ["build difftest_mut Release False"]), out)
        self.full_runner()
        self.assertEqual(self.run_script("-BuildOnly", "-Filter", "Alpha_One", builds=[self.OK])[2], [self.FULL])
        for args in (("-Filter", "Alpha_One"), ("-Filter", "@names.txt")):  # asked for: whatever is built
            self.assertEqual(self.run_script("-BuildOnly", "-Selective", *args, builds=[self.OK], main=True)[2], [self.SEL])

    def test_refused_switches(self):
        for args, env in ((("-Selective",), {}), (("-Selective", "-NoSelective", "-Filter", "Alpha_"), {}),
                          (("-Selective", "-Filter", "Alpha_"), {"TS2_ESPCHECK": "1"})):
            with self.subTest(args):
                rc, out, built = self.run_script("-BuildOnly", *args, **env)
                self.assertEqual((rc, built), (2, []), out)

    def test_a_link_that_misses_a_class_is_built_again_with_its_tests(self):
        rc, out, built = self.run_script("-BuildOnly", "-Summary", "-Filter", "Alpha_One",
                                         builds=[(VFTABLE, "Build failed"), self.OK])
        self.assertEqual((rc, built), (0, [self.SEL, self.SEL]), out)
        self.assertIn("the link needs 1 more test file(s): tests/thing.cpp", out)
        self.assertNotIn("undefined symbol", out)  # bt.py would call the finished build a failed one
        self.assertIn("tests/thing.cpp", C.selection_files(self.tree / ".sel-applied.cmake"))

    def test_a_subset_that_does_not_link_falls_back(self):
        rc, out, built = self.run_script("-BuildOnly", "-Summary", "-Filter", "Alpha_One",
                                         builds=[(VFTABLE, "Build failed"), (VFTABLE, "Build failed"), self.OK])
        self.assertEqual((rc, built), (0, [self.SEL, self.SEL, self.FULL]), out)
        self.assertIn("fallback to the whole runner in build\\: the subset doesn't link", out)
        rc, out, built = self.run_script("-BuildOnly", "-Filter", "Alpha_One", builds=[("", "CMake configure failed"), self.OK])
        self.assertEqual((rc, built), (0, [self.SEL, self.FULL]), out)

    def test_an_unresolved_filter_falls_back(self):
        (self.root / "tests/reads.cpp").write_text("DIFF_TEST(Reads_All, 9) { difftest::Registry(); }\n")
        rc, out, built = self.run_script("-BuildOnly", "-Filter", "Reads_All", builds=[self.OK])
        self.assertEqual((rc, built), (0, [self.FULL]), out)
        self.assertIn("reads the test registry", out)

    def test_what_the_whole_runner_would_fail_on_too_stops(self):
        for lines, fails in ((r"..\tests\alpha.cpp(3): error C2065: 'x': undeclared identifier", "Build failed"),
                             (UNWRITTEN, "Build failed"), ("LINK : fatal error LNK1180: insufficient disk space", "Build failed"),
                             ("", "checkout busy: mutate.py")):
            with self.subTest(fails=fails, lines=lines):
                rc, out, built = self.run_script("-BuildOnly", "-Summary", "-Filter", "Alpha_One", builds=[(lines, fails)])
                self.assertEqual((rc, built), (1, [self.SEL]), out)
                self.assertIn(fails, out)
                for line in lines.splitlines():
                    self.assertIn(line.strip(), out)

    def test_no_build_uses_the_selective_runner_only_when_it_has_the_tests(self):
        (self.root / "target").mkdir()
        (self.root / "target/legacy-1.18.0.187.json").write_text('{"file": "x.exe"}')
        rc, out, built = self.run_script("-NoBuild", "-Filter", "Alpha_One")
        self.assertEqual((rc, built), (1, []))
        self.assertIn("build\\Release\\difftest.exe", out)
        self.run_script("-BuildOnly", "-Filter", "Alpha_One", builds=[self.OK])
        (self.tree / "Release").mkdir()
        (self.tree / "Release/difftest.exe").write_bytes(b"")
        rc, out, built = self.run_script("-NoBuild", "-Filter", "Beta_One")
        self.assertEqual((rc, built), (1, []))
        self.assertIn("lacks 1 test file(s) of the filter: tests/beta.cpp", out)
        self.assertEqual(self.run_script("-NoBuild", "-BuildOnly", "-Filter", "Alpha_One")[0], 0)

    def test_a_whole_build_keeps_its_errors(self):
        rc, out, built = self.run_script("-BuildOnly", "-Summary", builds=[(f"a.cpp(1): warning C4100: x\n{METHOD}", "Build failed")])
        self.assertEqual((rc, built), (1, [self.FULL]))
        self.assertIn("lld-link: error: undefined symbol", out)
        self.assertIn(">>> referenced by", out)
        self.assertNotIn("C4100", out)
        rc, out, _ = self.run_script("-BuildOnly", builds=[(METHOD, "Build failed")])
        self.assertIn("first build errors:\n  lld-link: error", out.replace("\r", ""))


@unittest.skipUnless(os.name == "nt", "Windows PowerShell compiles the stand-in runner")
class MissingTests(ScriptRun):
    """A selective runner that turns out not to hold a selected test never passes the run."""

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        cls.exe = Path(folder.name) / "difftest.exe"
        source = Path(folder.name) / "fake.cs"
        source.write_text(RUNNER)
        subprocess.run(["powershell", "-NoProfile", "-Command", f"Add-Type -TypeDefinition (Get-Content -Raw '{source}') "
                        f"-OutputType ConsoleApplication -OutputAssembly '{cls.exe}'"], check=True, capture_output=True)

    def setUp(self):
        super().setUp()
        (self.root / "target").mkdir()
        (self.root / "target/legacy-1.18.0.187.json").write_text('{"file": "x.exe"}')

    def fake(self, tree, *names, **files):
        """What the build of `tree` leaves there: a runner with these tests."""
        folder = self.root / "fake" / tree
        folder.mkdir(parents=True, exist_ok=True)
        shutil.copy(self.exe, folder / "difftest.exe")
        (folder / "tests.txt").write_text("\n".join(names))
        for name, text in files.items():
            (folder / f"{name}.txt").write_text(text)

    def test_nothing_missing_is_one_selective_run(self):
        self.fake("build-sel", "Alpha_One", "Alpha_Two")
        for args in ((), ("-Summary",)):
            rc, out, built = self.run_script("-Filter", "Alpha_", *args, builds=[self.OK])
            self.assertEqual((rc, built), (0, [self.SEL]), out)
            self.assertIn("2 run, 0 failed", out)
            self.assertNotIn("WARNING", out)
        self.fake("build-sel", "Alpha_One", "Alpha_Two", code="1")  # the runner's own failure
        for args in ((), ("-Summary",)):
            self.assertEqual(self.run_script("-Filter", "Alpha_", *args, builds=[self.OK])[0], 1)

    def test_a_missing_test_runs_on_the_whole_runner(self):
        self.fake("build-sel", "Alpha_One")
        for code in (0, 1):
            self.fake("build", "Alpha_One", "Alpha_Two", code=str(code))
            for args in ((), ("-Summary",), ("-Log", str(self.root / "run.log"))):
                with self.subTest(code=code, args=args):
                    shutil.rmtree(self.root / "build", ignore_errors=True)
                    rc, out, built = self.run_script("-Filter", "Alpha_", *args, builds=[self.OK] * 2)
                    self.assertEqual((rc, built), (code, [self.SEL, self.FULL]), out)  # the whole runner's exit code
                    self.assertIn("WARNING selective runner: 1 selected test(s) of tests/ did not run: Alpha_Two", out)
                    self.assertIn("fallback to the whole runner in build\\: a selected test is missing", out)
                    self.assertEqual(out.replace("\r", "").split("\n").count("2 run, 0 failed"), 1)
                    self.assertEqual("1 run, 0 failed" in out, "-Summary" not in args)  # -Summary: the result that counts only
                    results = json.loads((self.root / "build/difftest.json").read_text())
                    self.assertEqual(len(results["tests"]), 2)

    def test_a_whole_runner_that_does_not_build_fails_the_run(self):
        self.fake("build-sel", "Alpha_One")
        for args in ((), ("-Summary",)):
            rc, out, built = self.run_script("-Filter", "Alpha_", *args, builds=[self.OK, ("", "Build failed")])
            self.assertEqual((rc, built), (1, [self.SEL, self.FULL]), out)

    def test_without_a_build_a_missing_test_fails_the_run(self):
        self.fake("build-sel", "Alpha_One")
        self.run_script("-BuildOnly", "-Filter", "Alpha_", builds=[self.OK])
        for args in ((), ("-Summary",)):
            rc, out, built = self.run_script("-NoBuild", "-Filter", "Alpha_", *args)
            self.assertEqual((rc, built), (3, []), out)
            self.assertIn("did not run: Alpha_Two", out)
            self.assertIn("-NoBuild keeps the whole runner from being built", out)

    def test_a_run_that_says_nothing_of_its_tests_does_not_pass(self):
        self.fake("build-sel", "Alpha_One", "Alpha_Two", nojson="")
        self.fake("build", "Alpha_One", "Alpha_Two")
        rc, out, built = self.run_script("-Filter", "Alpha_", builds=[self.OK] * 2)
        self.assertEqual((rc, built), (0, [self.SEL, self.FULL]), out)

    def test_a_failing_run_keeps_its_result(self):
        self.fake("build-sel", "Alpha_One", code="1")
        for args in ((), ("-Summary",)):
            rc, out, built = self.run_script("-Filter", "Alpha_", *args, builds=[self.OK])
            self.assertEqual((rc, built), (1, [self.SEL]), out)
            self.assertIn("did not run: Alpha_Two", out)


class MutateRunner(Temp):
    def setUp(self):
        super().setUp()
        self.said, self.built = [], []
        for target, value in ((M, {"ROOT": self.root, "_selection": None, "SELECTIVE_DEFAULT": True}),):
            patch = mock.patch.multiple(target, **value)
            patch.start()
            self.addCleanup(patch.stop)

    def first_build(self, answers, filters=("Alpha_One",), selective=True):
        answers = iter(answers)

        def run_build(*flags, selection=None):
            self.built.append((flags, selection and C.selection_files(selection)))
            return next(answers)
        with mock.patch.object(M, "run_build", run_build), contextlib.redirect_stdout(io.StringIO()):
            return M.first_build(list(filters), selective, self.said.append)

    def test_a_small_filter_runs_in_build_sel(self):
        self.assertEqual(self.first_build([[]]), [])
        self.assertEqual(self.built, [(("-MutantLink",), ["tests/alpha.cpp", "tests/pairs.cpp"])])
        self.assertEqual(M.mutant_exe(), self.root / "build-sel/mut/Release/difftest.exe")
        self.assertIn("2 of 4 test files", self.said[0])

    def test_the_link_gets_its_support_files(self):
        self.assertEqual(self.first_build([VFTABLE.splitlines(), []]), [])
        self.assertIn("tests/thing.cpp", self.built[1][1])

    def test_fallbacks_to_the_whole_runner(self):
        for answers, filters, most, why in (([[]], ["nope"], 200, "nope"), ([[]], ["Alpha_One", "Beta_"], 1, "2 test files"),
                                            ([["the check failed"], []], ["Alpha_One"], 200, "doesn't build")):
            with self.subTest(why), mock.patch.object(M, "SELECTIVE_MOST", most):
                self.said.clear()
                self.assertEqual(self.first_build(answers, filters), [])
                self.assertEqual(self.built[-1], (("-MutantLink",), None))
                self.assertEqual(M.mutant_exe(), self.root / M.MUTANT_EXE)
                self.assertIn(why, self.said[-1])
                self.assertIn("whole runner in build/", self.said[-1])

    def test_an_error_of_the_sources_is_no_reason_for_a_whole_build(self):
        for error in (["a.cpp(1): error C2065: x"], ["LINK : fatal error LNK1180: insufficient disk space"], UNWRITTEN.splitlines()):
            with self.subTest(error):
                self.built.clear()
                self.assertEqual(self.first_build([error]), error)
                self.assertEqual(len(self.built), 1)

    def test_not_selective(self):
        self.assertEqual(self.first_build([[]], selective=False), [])
        self.assertEqual(self.built, [(("-MutantLink",), None)])

    def test_when_it_is_wanted(self):
        with mock.patch.object(M.tsdb, "main_root", return_value=self.root / "elsewhere"):
            self.assertTrue(M.wants_selective(None))
            self.assertFalse(M.wants_selective(False))
            with mock.patch.object(M, "SELECTIVE_DEFAULT", False):
                self.assertFalse(M.wants_selective(None))
            (self.root / "build/Release").mkdir(parents=True)
            (self.root / "build/Release/difftest.exe").write_bytes(b"")
            self.assertFalse(M.wants_selective(None))
            self.assertTrue(M.wants_selective(True))
        (self.root / "build/Release/difftest.exe").unlink()
        with mock.patch.object(M.tsdb, "main_root", return_value=self.root):  # the main checkout
            self.assertFalse(M.wants_selective(None))

    def test_the_end_of_a_run_never_starts_a_first_whole_build(self):
        self.first_build([[]])
        M.mutant_exe().parent.mkdir(parents=True)
        M.mutant_exe().write_bytes(b"a mutant")
        with mock.patch.object(M, "run_build", side_effect=lambda *f, selection=None: self.built.append((f, bool(selection))) or []):
            self.built.clear()
            self.assertEqual(M.rebuild_runner(), [])
            self.assertFalse(M.mutant_exe().exists())
            self.assertEqual(self.built, [((), True)])
            (self.root / "build/Release").mkdir(parents=True)
            (self.root / "build/Release/difftest.exe").write_bytes(b"")  # the restored sources are newer than it
            M.rebuild_runner()
            self.assertEqual(self.built[1:], [((), True), ((), False)])

    def test_the_tree_reaches_the_build_and_nothing_else_does(self):
        seen = []

        def run(cmd, **kw):
            seen.append(kw["env"].get("TS2_SEL_SELECTION"))
            return subprocess.CompletedProcess(cmd, 0, "", "")
        with mock.patch.object(M.subprocess, "run", run), mock.patch.dict(os.environ, {"TS2_SEL_SELECTION": "stale"}):
            M.run_build("-MutantLink")
            M.run_build("-MutantLink", selection=self.tree / "x.cmake")
        self.assertEqual(seen, [None, str(self.tree / "x.cmake")])


class SelectionEnvironment(unittest.TestCase):
    def common(self, script, **env):
        full = {k: v for k, v in os.environ.items() if not k.startswith("TS2_")}
        return subprocess.run(["powershell", "-NoProfile", "-Command", textwrap.dedent(f"""
            . '{ROOT}\\tools\\common.ps1'
            {script}""")], capture_output=True, text=True, env={**full, **env})

    def test_the_tree_and_kind_of_each_selection(self):
        show = '"$(Split-Path -Leaf $build) $((Get-TestSelection).Kind) $((Get-TestSelection).Script)"'
        self.assertEqual(self.common(show).stdout.strip(), "build")
        self.assertEqual(self.common(show, TS2_SEL_SELECTION="s.cmake").stdout.strip(), "build-sel SEL s.cmake")
        self.assertEqual(self.common(show, TS2_COV_SELECTION="c.cmake").stdout.strip(), "build-cov COV c.cmake")
        both = self.common(show, TS2_COV_SELECTION="c.cmake", TS2_SEL_SELECTION="s.cmake")
        self.assertIn("cannot be combined", both.stderr + both.stdout)


if __name__ == "__main__":
    unittest.main()
