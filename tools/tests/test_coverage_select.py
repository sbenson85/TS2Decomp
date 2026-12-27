#!/usr/bin/env python3
"""Tests for the selective coverage build: tools/covselect.py, CMakeLists.txt's TS2_COV_TESTS guard, common.ps1's
reconfigure check and coverage_lines.py's fallback. Run:

  tools/py -I tools/tests/test_coverage_select.py
"""
import contextlib
import io
import json
import os
import re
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
import coverage_lines as cl  # noqa: E402

TREE = {
    "plain.cpp": """
        #include "difftest.h"
        // DIFF_TEST(InAComment, 1)
        const char *kText = "DIFF_TEST(InAString, 1) \\" '";
        DIFF_TEST(Plain_One, 0x10) { if (c == '"') { x = 1'000; } }
        #if 0
        #ifdef ANY
        DIFF_TEST(Plain_Off, 0x11) {}
        #endif
        #else
        DIFF_TEST(Plain_Two, 0x12) {}
        #endif
        """,
    "inner.h": """
        #define ONE_TEST(Name, rva) DIFF_TEST(Cls_##Name, rva) { run(); }
        """,
    "shape.h": """
        #include "inner.h"
        #define TWO_TESTS(Name) \\
            ONE_TEST(Name##First, 1) \\
            ONE_TEST(Name##Second, 2)
        #define SLOTS(X) X(SlotA) X(SlotB)
        """,
    "wrapped.cpp": """
        #include "shape.h"
        TWO_TESTS(Deep)
        SLOTS(TWO_TESTS)
        #define LOCAL(Name) TWO_TESTS(Name)
        LOCAL(Nested)
        """,
    "runtime.cpp": """
        static void Add() { for (int i = 0; i < 3; ++i) new difftest::Registrar(names[i], 0, run); }
        DIFF_TEST(Runtime_Static, 3) {}
        """,
    "pairs.cpp": """
        REGISTER_VT_PAIRS(kPairs);
        DIFF_TEST(Pairs_One, 4) {}
        """,
    "vt_pairs.cpp": "namespace vtpair { Registrar::Registrar() {} }\n",
    "other.cpp": "DIFF_TEST(Other_One, 5) {}\n",
}
SHARED = ["tests/pairs.cpp", "tests/vt_pairs.cpp"]


def write_tree(root, files=TREE):
    (root / "tests").mkdir(parents=True, exist_ok=True)
    for name, text in files.items():
        (root / "tests" / name).write_text(textwrap.dedent(text), encoding="utf-8")


class Scan(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.root = Path(cls.tmp.name)
        write_tree(cls.root)
        cls.files = C.scan(cls.root)
        cls.by_stem = {f.stem: f for f in cls.files}

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def select(self, filt):
        return C.select(self.files, filt, self.root)

    def test_comments_strings_and_if_0(self):
        self.assertEqual(self.by_stem["plain"].names, ("Plain_One", "Plain_Two"))
        self.assertFalse(self.by_stem["plain"].dynamic)

    def test_header_wrappers_pasting_and_list_macros(self):
        names = {f"Cls_{n}{half}" for n in ("Deep", "SlotA", "SlotB", "Nested") for half in ("First", "Second")}
        self.assertEqual(set(self.by_stem["wrapped"].names), names)

    def test_dynamic_and_shared(self):
        self.assertEqual([f.stem for f in self.files if f.dynamic], ["runtime"])
        self.assertEqual([f.path for f in self.files if f.shared], SHARED)

    def test_name_part_takes_dynamic_and_shared_files(self):
        got = self.select("Cls_Deep")
        self.assertEqual(got.matched, ["tests/wrapped.cpp"])
        self.assertEqual(got.expected, {"Cls_DeepFirst", "Cls_DeepSecond"})
        self.assertEqual(got.files, sorted(["tests/wrapped.cpp", "tests/runtime.cpp"] + SHARED))

    def test_stem_part_takes_dynamic_files_too(self):
        # the runner matches every part against names as well, also ones made at run time
        got = self.select("OTHER.cpp")
        self.assertEqual(got.files, sorted(["tests/other.cpp", "tests/runtime.cpp"] + SHARED))
        self.assertEqual(got.expected, {"Other_One"})

    def test_comma_list_and_at_file(self):
        self.assertEqual(self.select("other,Plain_One").expected, {"Other_One", "Plain_One"})
        (self.root / "names.txt").write_text("Other_One\n", encoding="utf-8")
        self.assertEqual(self.select("@names.txt").matched, ["tests/other.cpp"])

    def test_a_part_nothing_readable_matches_is_unresolved(self):
        for filt in ("Nope", "other,Nope", "plain*", "other_one", "vt_pairs", ""):
            with self.subTest(filt), self.assertRaises(C.Unresolved):
                self.select(filt)

    def test_a_missing_at_file_is_unresolved(self):
        with self.assertRaises(C.Unresolved):
            self.select("@nothing.txt")

    def test_selection_script_changes_only_with_the_files(self):
        one, again = self.select("Cls_Deep"), self.select("Cls_Nested")
        self.assertEqual(C.cmake_selection(one.files), C.cmake_selection(again.files))
        self.assertNotEqual(C.cmake_selection(one.files), C.cmake_selection(self.select("other").files))


    def test_measured_sources_are_part_of_a_coverage_script_only(self):
        script = C.cmake_selection(["tests/b.cpp", "tests/a.cpp"], ["src/b.cpp", "src/a.cpp", "src/b.cpp"])
        self.assertIn('set(TS2_COV_SOURCES "src/a.cpp;src/b.cpp" CACHE', script)
        self.assertIn('set(TS2_COV_SOURCES "" CACHE', C.cmake_selection(["tests/a.cpp"]))  # replaces the last run's
        self.assertNotIn("SOURCES", C.cmake_selection(["tests/a.cpp"], kind="SEL"))
        path = self.root / "s.cmake"
        path.write_text(script, encoding="utf-8")
        self.assertEqual(C.selection_files(path), ["tests/b.cpp", "tests/a.cpp"])
        self.assertEqual(C.selection_files(self.root / "none"), [])


class DebugSources(unittest.TestCase):
    def test_a_header_needs_every_object(self):
        root = Path("C:/x")
        names = ["src/b.size.cpp", "src/a.cpp", "src/hook/tables/a.cpp"]
        self.assertEqual(cl.debug_sources(root, [root / n for n in names]), sorted(names))
        self.assertEqual(cl.debug_sources(root, [root / "src/a.cpp", root / "src/a.h"]), [])


class Reader(unittest.TestCase):
    def test_a_selected_registry_reader_is_unresolved(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            write_tree(root, {"reads.cpp": "DIFF_TEST(Reads_All, 1) { for (auto &t : difftest::Registry()) {} }\n",
                              "other.cpp": "DIFF_TEST(Other_One, 2) {}\n"})
            files = C.scan(root)
            with self.assertRaisesRegex(C.Unresolved, "reads the test registry"):
                C.select(files, "Reads_", root)
            self.assertEqual(C.select(files, "Other_", root).files, ["tests/other.cpp"])


class BuildEnvironment(unittest.TestCase):
    def test_diagnostic_build_variables_do_not_reach_the_coverage_builds(self):
        seen = []

        def run(cmd, env, **kw):
            seen.append(env)
            return subprocess.CompletedProcess(cmd, 0, "", "")

        with mock.patch.dict(os.environ, {"TS2_ESPCHECK": "1", "TS2_SLOTTRACE": "1", "TS2_ENTRYTRACE": "1",
                                          "TS2_COV_SELECTION": "stale"}), \
                mock.patch.object(cl.subprocess, "run", run):
            cl.build_difftest(ROOT)
            cl.build_difftest(ROOT, ROOT / "sel.cmake")
        for env in seen:
            self.assertNotIn("TS2_ESPCHECK", env)
            self.assertNotIn("TS2_SLOTTRACE", env)
            self.assertNotIn("TS2_ENTRYTRACE", env)
        self.assertNotIn("TS2_COV_SELECTION", seen[0])
        self.assertEqual(seen[1]["TS2_COV_SELECTION"], str(ROOT / "sel.cmake"))


class Cache(unittest.TestCase):
    def test_a_changed_included_header_is_read_again(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            write_tree(root)
            cache = root / "build-cov/scan.json"
            C.scan(root, cache)
            with mock.patch.object(C._Scanner, "scan", side_effect=AssertionError("read again")):
                C.scan(root, cache)
            (root / "tests/inner.h").write_text("#define ONE_TEST(N, r) DIFF_TEST(New_##N, r)\n", encoding="utf-8")
            wrapped = [f for f in C.scan(root, cache) if f.stem == "wrapped"][0]
            self.assertIn("New_DeepFirst", wrapped.names)


class RealTree(unittest.TestCase):
    def test_known_registrations(self):
        state = C._Scanner(ROOT)
        files = {p.stem: p for p in state.tests.glob("*.cpp")}
        got = state.scan(files["ts_config_device"])
        self.assertTrue([n for n in got["names"] if "ConfigDevice" in n])
        self.assertTrue(state.scan(files["com_directors"])["dynamic"])
        self.assertFalse(state.scan(files["rz_std"])["dynamic"])  # vtpair::Registrar is another class


class CMakeGuard(unittest.TestCase):
    """The marked block of CMakeLists.txt in a project of its own: no compiler, only configure."""

    @classmethod
    def setUpClass(cls):
        done = subprocess.run(["powershell", "-NoProfile", "-Command",
                               f". '{ROOT}\\tools\\common.ps1'; Get-CMake; Get-Ninja"], capture_output=True, text=True)
        if done.returncode:
            raise unittest.SkipTest("no Visual Studio CMake")
        cls.cmake, cls.ninja = done.stdout.split("\n")[:2]
        text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        cls.flags = re.search(r"# \[ts2-cov-flags\].*?# \[/ts2-cov-flags\]", text, re.S).group(0)
        cls.block = re.search(r"# \[ts2-cov-tests\].*?# \[/ts2-cov-tests\]", text, re.S).group(0)

    def configure(self, build_name, *args):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            write_tree(root, {"a.cpp": "", "b.cpp": "", "c.cpp": ""})
            (root / "CMakeLists.txt").write_text(
                "cmake_minimum_required(VERSION 3.24)\nproject(p NONE)\n"
                'set(CMAKE_C_FLAGS_RELEASE "/O2")\nset(CMAKE_CXX_FLAGS_RELEASE "/O2 /Ob2")\n' + self.flags +
                "\nfile(GLOB TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp)\n"
                'set_source_files_properties(${CMAKE_SOURCE_DIR}/src/x.size.cpp PROPERTIES COMPILE_OPTIONS "/O1;/Oi")\n'
                + self.block + '\nfile(WRITE "${CMAKE_BINARY_DIR}/sources.txt" "${TEST_SOURCES}")\n'
                'foreach(f src/x.size.cpp src/y.cpp)\n'
                '    get_source_file_property(options "${CMAKE_SOURCE_DIR}/${f}" COMPILE_OPTIONS)\n'
                '    file(APPEND "${CMAKE_BINARY_DIR}/flags.txt" "${f}: ${options}\\n")\nendforeach()\n'
                'file(APPEND "${CMAKE_BINARY_DIR}/flags.txt" "${CMAKE_C_FLAGS_RELWITHDEBINFO}, ${CMAKE_CXX_FLAGS_RELWITHDEBINFO}")\n',
                encoding="utf-8")
            build = root / build_name
            done = subprocess.run([self.cmake, "-S", str(root), "-B", str(build), "-G", "Ninja",
                                   f"-DCMAKE_MAKE_PROGRAM={self.ninja}", *args], capture_output=True, text=True)
            sources, flags = build / "sources.txt", build / "flags.txt"
            self.said = flags.read_text().splitlines() if flags.exists() else None
            names = [Path(s).name for s in sources.read_text().split(";")] if sources.exists() else None
            return done.returncode, names, done.stderr

    def test_ordinary_tree_has_every_test(self):
        self.assertEqual(self.configure("build")[:2], (0, ["a.cpp", "b.cpp", "c.cpp"]))

    def test_coverage_tree_has_the_selection_in_glob_order(self):
        rc, names, err = self.configure("build-cov", "-DTS2_COV_BUILD=ON", "-DTS2_COV_TESTS=tests/c.cpp;tests/a.cpp")
        self.assertEqual((rc, names), (0, ["a.cpp", "c.cpp"]), err)

    Z7 = "$<$<CONFIG:RelWithDebInfo>:/Z7>"

    def test_debug_info_everywhere_but_in_a_coverage_build_that_names_its_sources(self):
        selection = ("-DTS2_COV_BUILD=ON", "-DTS2_COV_TESTS=tests/a.cpp")
        everywhere = ["src/x.size.cpp: /O1;/Oi", "src/y.cpp: NOTFOUND", "/O2 /Z7, /O2 /Ob2 /Z7"]
        for build, args in (("build", ()), ("build-cov", selection), ("build-sel", ("-DTS2_SEL_BUILD=ON", "-DTS2_SEL_TESTS=tests/a.cpp"))):
            with self.subTest(build):
                self.assertEqual(self.configure(build, *args)[0], 0)
                self.assertEqual(self.said, everywhere)
        self.assertEqual(self.configure("build-cov", *selection, "-DTS2_COV_SOURCES=src/x.size.cpp")[0], 0)
        self.assertEqual(self.said, [f"src/x.size.cpp: /O1;/Oi;{self.Z7}", "src/y.cpp: NOTFOUND", "/O2, /O2 /Ob2"])
        self.assertEqual(self.configure("build-cov", *selection, "-DTS2_COV_SOURCES=src/y.cpp;src/x.size.cpp")[0], 0)
        self.assertEqual(self.said[1], f"src/y.cpp: {self.Z7}")

    def test_selective_test_tree(self):
        rc, names, err = self.configure("build-sel", "-DTS2_SEL_BUILD=ON", "-DTS2_SEL_TESTS=tests/c.cpp;tests/b.cpp")
        self.assertEqual((rc, names), (0, ["b.cpp", "c.cpp"]), err)
        one, on = "-DTS2_SEL_TESTS=tests/a.cpp", "-DTS2_SEL_BUILD=ON"
        for build, args in (("build", [one, on]), ("build", [on]), ("build", [one]), ("build-sel", [one]), ("build-sel", [on]),
                            ("build-cov", [one, on]), ("build-sel", [on, "-DTS2_SEL_TESTS=tests/none.cpp"]),
                            ("build-sel", ["-DTS2_COV_BUILD=ON", "-DTS2_COV_TESTS=tests/a.cpp"])):
            with self.subTest(build=build, args=args):
                rc, names, err = self.configure(build, *args)
                self.assertNotEqual(rc, 0)
                self.assertRegex(err, "TS2_(SEL|COV)_TESTS")

    def test_measured_sources_need_a_coverage_build(self):
        rc, _, err = self.configure("build", "-DTS2_COV_SOURCES=src/y.cpp")
        self.assertNotEqual(rc, 0)
        self.assertIn("TS2_COV_SOURCES", err)

    def test_refused(self):
        one = "-DTS2_COV_TESTS=tests/a.cpp"
        for build, args in (("build", [one]), ("build", [one, "-DTS2_COV_BUILD=ON"]), ("build-cov", [one]),
                            ("build-cov", ["-DTS2_COV_BUILD=ON"]), ("build", ["-DTS2_COV_BUILD=ON"]),
                            ("build-cov", ["-DTS2_COV_BUILD=ON", "-DTS2_COV_TESTS=tests/none.cpp"])):
            with self.subTest(build=build, args=args):
                rc, names, err = self.configure(build, *args)
                self.assertNotEqual(rc, 0)
                self.assertIn("TS2_COV_TESTS", err)


class Reconfigure(unittest.TestCase):
    def test_only_another_selection(self):
        with tempfile.TemporaryDirectory() as tmp:
            wanted, applied = Path(tmp) / "wanted", Path(tmp) / "applied"
            wanted.write_text("set(a)\n")
            script = (f". '{ROOT}\\tools\\common.ps1'; "
                      f"Test-CoverageSelectionChanged '{wanted}' '{applied}'")

            def changed():
                return subprocess.run(["powershell", "-NoProfile", "-Command", script], capture_output=True,
                                      text=True, check=True).stdout.strip()
            self.assertEqual(changed(), "True")
            applied.write_text("set(a)\n")
            self.assertEqual(changed(), "False")
            applied.write_text("set(A)\n")
            self.assertEqual(changed(), "True")


def result(names, failed=0):
    return json.dumps({"tests": [{"name": n} for n in names], "run": len(names), "failed": failed})


class Verdict(unittest.TestCase):
    def test_all_ran_and_passed(self):
        self.assertFalse(cl.selective_verdict("[pass] A\n", result(["A", "B"]), {"A", "B"}))

    def test_a_failure_is_a_failure_even_when_a_test_is_missing(self):
        for output in ("[fail] A (rva 0x1)\n", "[error] A\n"):
            self.assertTrue(cl.selective_verdict(output, result(["A"], 1), {"A", "B"}))
            self.assertTrue(cl.selective_verdict(output, None, {"A"}))

    def test_a_run_that_died_is_a_failure(self):
        self.assertTrue(cl.selective_verdict("[pass] A\n", None, {"A", "B"}))

    def test_missing_registrations_fall_back(self):
        with self.assertRaises(cl.Fallback):
            cl.selective_verdict("[pass] A\n", result(["A"]), {"A", "B"})
        with self.assertRaises(cl.Fallback):
            cl.selective_verdict('NO TESTS MATCHED --filter "x"\n', None, {"A"})


LINK_ERROR = ('vt_pairs.obj : error LNK2001: unresolved external symbol _ts2_cGZThing_face_vftable\n'
              'RelWithDebInfo\\difftest.exe : fatal error LNK1120: 1 unresolved externals')


class Support(unittest.TestCase):
    """A link that misses a class's symbols adds the test files naming the class."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        write_tree(self.root, {"thing.cpp": "DIFF_TEST(Thing, 1) { cGZThing t; }\n",
                               "other.cpp": "DIFF_TEST(Other, 2) { cGZThingy t; }\n",
                               "pairs.cpp": "int cGZThing;\n"})
        self.files = C.scan(self.root)
        self.built = []

    def build(self, needs):
        def run(root, selection=None):
            text = selection.read_text(encoding="utf-8")
            self.built.append(text)
            return None if needs in text else LINK_ERROR
        return mock.patch.object(cl, "build_difftest", run)

    def test_the_missing_class_s_file_is_added_and_remembered(self):
        with self.build("tests/thing.cpp"), contextlib.redirect_stdout(io.StringIO()):
            cl.build_selection(self.root, self.files, ["tests/other.cpp"])
            self.assertEqual(len(self.built), 2)
            cl.build_selection(self.root, self.files, ["tests/other.cpp"])
        self.assertEqual(len(self.built), 3)
        self.assertEqual(self.built[1], self.built[2])

    def test_the_measured_sources_stay_in_every_round(self):
        with self.build("tests/thing.cpp"), contextlib.redirect_stdout(io.StringIO()):
            cl.build_selection(self.root, self.files, ["tests/other.cpp"], ["src/a.cpp"])
        self.assertEqual([text.count('TS2_COV_SOURCES "src/a.cpp"') for text in self.built], [1, 1])

    def test_a_link_still_failing_falls_back(self):
        with self.build("never"), contextlib.redirect_stdout(io.StringIO()):
            with self.assertRaisesRegex(cl.Fallback, "LNK2001"):
                cl.build_selection(self.root, self.files, ["tests/other.cpp"])
        self.assertEqual(len(self.built), 2)


class Main(unittest.TestCase):
    """coverage_lines.py --selective with the build and the run replaced."""

    def run_main(self, build_errors, output, lines=True, argv=None, unresolved=None, tests=None):
        """`unresolved`: what covselect.select raises; `tests`: files under tests/ with the real scan and select."""
        builds, runs = [], []

        def build(root, selection=None):
            builds.append("selective" if selection else "full")
            return build_errors.pop(0)

        def cover(occ, exe, image, root, paths, filt, timeout, json_path=None):
            runs.append(exe.parent.parent.name)
            if json_path:
                if not output.startswith("NO TESTS MATCHED"):
                    json_path.write_text(result(["TS_ConfigDevice_X"], output.count("[fail]")))
            data = '<c><class filename="x\\src\\a.cpp"><line number="1" hits="1"/></class></c>'
            return subprocess.CompletedProcess([], 0, output, ""), data if lines or len(runs) > 1 else "<coverage/>"

        selection = C.Selection(["tests/a.cpp"], {"TS_ConfigDevice_X"}, ["tests/a.cpp"], [])
        out = io.StringIO()
        with tempfile.TemporaryDirectory() as tmp, \
                mock.patch.object(cl, "__file__", str(Path(tmp) / "tools/coverage_lines.py")), \
                mock.patch.object(cl, "main_root", return_value=Path(tmp)), \
                mock.patch.object(cl, "occ_problem", return_value=None), \
                mock.patch.object(cl, "preflight", return_value=None), \
                mock.patch.object(cl, "build_difftest", build), \
                mock.patch.object(cl, "run_coverage", cover), \
                mock.patch.object(C, "scan", **({"wraps": C.scan} if tests else {"return_value": []})), \
                mock.patch.object(C, "select", **({"wraps": C.select} if tests else {"side_effect": unresolved} if unresolved
                                                  else {"return_value": selection})), \
                contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            root = Path(tmp).resolve()
            for name in ("src/a.cpp", "local/original/x.unpacked.exe", "build/RelWithDebInfo/difftest.exe"):
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_text("")
            os.utime(root / "src/a.cpp", (0, 0))
            for name, text in (tests or {}).items():
                (root / "tests").mkdir(exist_ok=True)
                (root / "tests" / name).write_text(text)
            rc = cl.main(argv or ["--selective", "--filter", "TS_ConfigDevice", "src/a.cpp"])
        return rc, builds, runs, out.getvalue()

    def test_selective_pass(self):
        rc, builds, runs, out = self.run_main([None], "[pass] TS_ConfigDevice_X\n1 run, 0 failed\n")
        self.assertEqual((rc, builds, runs), (0, ["selective"], ["build-cov"]))
        self.assertNotIn("fallback", out)

    def test_a_given_filter_that_selects_nothing_stops_before_any_build(self):  # lane 261222zu: a stem's prefix
        tests = {"edith_object_module_a.cpp": "DIFF_TEST(EdithObjA, 1) {}\n",
                 "edith_object_module_b.cpp": "DIFF_TEST(EdithObjB, 2) {}\n"}
        for filt, hint in (("edith_object_module", "--filter edith_object_module_a,edith_object_module_b"),
                           ("EdithObjA,edith_object_mod*", "--filter edith_object_module_a,edith_object_module_b"),
                           ("edithobja", "try EdithObjA"), ("Nothing_Like_It", "stopped without the full build"),
                           ("@build/none.txt", "can't read the test list"), (",", "names no test")):
            with self.subTest(filt):
                rc, builds, runs, out = self.run_main([], "", argv=["--selective", "--filter", filt, "src/a.cpp"], tests=tests)
                self.assertEqual((rc, builds, runs), (2, [], []), out)
                self.assertIn(hint, out)
                self.assertNotIn("fallback", out)
        self.assertIn("'edith_object_mod*'", self.run_main(
            [], "", argv=["--selective", "--filter", "EdithObjA,edith_object_mod*", "src/a.cpp"], tests=tests)[3])

    def test_a_derived_filter_and_a_registry_reader_still_fall_back(self):
        passed = "[pass] TS_ConfigDevice_X\n1 run, 0 failed\n"
        with mock.patch.object(cl, "auto_filter_stems", return_value=["gone"]), \
                mock.patch.object(cl.testselect, "load_entries", return_value=[]):
            rc, builds, runs, out = self.run_main([None], passed, argv=["--selective", "src/a.cpp"], unresolved=C.NoMatch("no x", ["x"]))
        self.assertEqual((rc, builds, runs), (0, ["full"], ["build"]), out)
        self.assertIn("fallback: no x", out)
        rc, builds, runs, out = self.run_main([None], passed, unresolved=C.Unresolved("a.cpp reads the test registry"))
        self.assertEqual((rc, builds, runs), (0, ["full"], ["build"]), out)

    def test_a_given_filter_that_ran_nothing_stops(self):
        rc, builds, runs, out = self.run_main([None], 'NO TESTS MATCHED --filter "TS_ConfigDevice"\n')
        self.assertEqual((rc, builds, runs), (2, ["selective"], ["build-cov"]), out)

    def test_no_selective_uses_the_full_runner_as_built(self):
        rc, builds, runs, out = self.run_main([], "[pass] TS_ConfigDevice_X\n1 run, 0 failed\n",
                                              argv=["--no-selective", "--filter", "TS_ConfigDevice", "src/a.cpp"])
        self.assertEqual((rc, builds, runs), (0, [], ["build"]), out)

    def test_a_failed_test_is_exit_1_without_fallback(self):
        rc, builds, runs, out = self.run_main([None], "[fail] TS_ConfigDevice_X\n1 run, 1 failed\n")
        self.assertEqual((rc, builds, runs), (1, ["selective"], ["build-cov"]))
        self.assertNotIn("fallback", out)

    def test_a_failed_selective_build_uses_the_full_runner_and_says_why(self):
        rc, builds, runs, out = self.run_main(["x.obj : error LNK2019: unresolved Foo", None],
                                              "[pass] TS_ConfigDevice_X\n1 run, 0 failed\n")
        self.assertEqual((rc, builds, runs), (0, ["selective", "full"], ["build"]))
        self.assertIn("fallback: the selective build failed", out)
        self.assertIn("LNK2019", out)

    def test_a_source_with_no_line_data_uses_the_full_runner(self):
        rc, builds, runs, out = self.run_main([None, None], "[pass] TS_ConfigDevice_X\n1 run, 0 failed\n", lines=False)
        self.assertEqual((rc, builds, runs), (0, ["selective", "full"], ["build-cov", "build"]))
        self.assertIn("fallback: no line data", out)


if __name__ == "__main__":
    unittest.main()
