#!/usr/bin/env python3
"""Tests for tools/noimage_gates.py receipt emission, subset/stale handling and the shared build.

Run: tools/py -I tools/tests/test_noimage_gates.py
"""
import io
import json
import os
import struct
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import noimage as NI  # noqa: E402
import noimage_gates as NG  # noqa: E402


def write(root, rel, text):
    p = root / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(text, encoding="utf-8")


class NoImageGatesReceipt(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        write(self.root, "CMakeLists.txt",
              "target_link_libraries(gmdc_decode PRIVATE ts2core_noimage)\n"
              "target_link_libraries(ui_tree PRIVATE ts2core_noimage)\n")
        write(self.root, "tools/noimage_gates.json",
              json.dumps({"gmdc_decode": {"refs": 0, "trap": False}, "ui_tree": {"refs": 0, "trap": False}}))
        write(self.root, "standalone/owned_statics.cpp", "// statics\n")
        write(self.root, "src/game/import_slots.h", "// slots\n")
        write(self.root, "build/Release/gmdc_decode.exe", "e1")
        write(self.root, "build/Release/gmdc_decode.map", "m1")
        write(self.root, "build/Release/ui_tree.exe", "e2")
        write(self.root, "build/Release/ui_tree.map", "m2")

    def run_main(self, argv, build_ok=True, gate_results=None):
        gate_results = gate_results or {"gmdc_decode": (0, False), "ui_tree": (0, False)}
        out = io.StringIO()
        with mock.patch.object(NG, "ROOT", self.root), \
                mock.patch.object(NG, "EXPECTED", self.root / "tools/noimage_gates.json"), \
                mock.patch.object(NG, "build", return_value=build_ok), \
                mock.patch.object(NG, "build_all", side_effect=lambda names, *_: dict.fromkeys(names, build_ok)), \
                mock.patch.object(NG, "gate", side_effect=lambda name, cfg: gate_results.get(name)), \
                mock.patch.object(sys, "argv", ["noimage_gates.py", "--expected", str(self.root / "tools/noimage_gates.json"), *argv]), \
                redirect_stdout(out):
            rc = NG.main()
        return rc, out.getvalue()

    def test_full_passing_run_writes_fresh_receipt(self):
        rc, out = self.run_main([])
        self.assertEqual(rc, 0, out)
        receipt = json.loads((self.root / "build/noimage_gates.json").read_text(encoding="utf-8"))
        self.assertEqual(receipt["version"], NG.RECEIPT_VERSION)
        self.assertTrue(receipt["full"])
        self.assertTrue(receipt["passed"])
        self.assertEqual(receipt["failed"], 0)
        self.assertEqual(receipt["exit_code"], 0)
        self.assertEqual(sorted(receipt["gates"]), ["gmdc_decode", "ui_tree"])
        self.assertEqual(receipt["gates"]["gmdc_decode"]["refs"], 0)
        self.assertIn("standalone/owned_statics.cpp", receipt["inputs"])
        self.assertIn("src/game/import_slots.h", receipt["inputs"])
        self.assertIn("CMakeLists.txt", receipt["inputs"])
        self.assertIn("tools/noimage_gates.json", receipt["inputs"])
        self.assertIsNotNone(receipt["artifacts"]["gmdc_decode"]["exe_sha256"])

    def factories(self, expected, rows):
        """A full run with `expected` as "unwired_factories" and a directors' table of `rows` last fields."""
        gates = json.loads((self.root / "tools/noimage_gates.json").read_text(encoding="utf-8"))
        write(self.root, "tools/noimage_gates.json", json.dumps({**gates, NG.FACTORIES: expected}))
        if rows is not None:
            steps = "".join(f"    {{kAddCls, 0x{i:08x}, {0x1000 + i:#x}, {field}}},\n" for i, field in enumerate(rows))
            write(self.root, "src/rz/COMDirectorData.cpp",
                  f'const Step kSteps[] = {{\n{steps}}};\nconst DirectorSpec kDirectorSpecs[] = {{\n'
                  f'    {{"cOne", 0x1, 0x0, 0x1, 0x0, 0x1, 0x1, 0, {len(rows)}, 0}},\n}};\n')
        rc, out = self.run_main([])
        return rc, out, json.loads((self.root / "build/noimage_gates.json").read_text(encoding="utf-8"))

    def test_the_factory_count_holds(self):
        rc, out, receipt = self.factories(2, ["nullptr", "OURS(cFoo::Create)", "nullptr"])
        self.assertEqual((rc, receipt["passed"]), (0, True), out)
        self.assertIn("unwired_factories: 2; as expected", out)
        self.assertNotIn("no longer a program", out)
        self.assertEqual(sorted(receipt["gates"]), ["gmdc_decode", "ui_tree"])

    def test_the_factory_count_rose(self):
        rc, out, receipt = self.factories(1, ["nullptr", "nullptr"])
        self.assertEqual((rc, receipt["passed"], receipt["failed"]), (1, False, 1))
        self.assertIn("unwired_factories: 2; ROSE from 1", out)

    def test_the_factory_count_fell(self):
        rc, out, receipt = self.factories(2, ["nullptr", "OURS(cFoo::Create)"])
        self.assertEqual((rc, receipt["passed"]), (0, True))
        self.assertIn("unwired_factories: 1; better than expected 2: lower noimage_gates.json", out)

    def test_no_factory_count(self):
        self.assertEqual(self.factories(2, None)[0], 1)  # no table
        self.assertEqual(self.factories(2, [])[0], 1)    # nothing recognised in it: not "0 open"

    def test_a_partial_run_leaves_the_factory_count(self):
        self.factories(1, ["nullptr", "nullptr"])
        rc, out = self.run_main(["--program", "gmdc_decode"])
        self.assertEqual(rc, 0)
        self.assertNotIn("unwired_factories", out)

    def test_partial_run_does_not_clobber_full_receipt(self):
        rc, _ = self.run_main([])
        self.assertEqual(rc, 0)
        orig = (self.root / "build/noimage_gates.json").read_text(encoding="utf-8")

        rc2, out2 = self.run_main(["--program", "gmdc_decode"])
        self.assertEqual(rc2, 0)
        self.assertIn("partial run; full receipt not updated", out2)
        self.assertEqual((self.root / "build/noimage_gates.json").read_text(encoding="utf-8"), orig)

        custom = self.root / "build/partial.json"
        rc3, _ = self.run_main(["--program", "gmdc_decode", "--receipt", str(custom)])
        self.assertEqual(rc3, 0)
        part = json.loads(custom.read_text(encoding="utf-8"))
        self.assertFalse(part["full"])
        self.assertFalse(part["passed"])
        self.assertEqual(list(part["gates"]), ["gmdc_decode"])

    def test_failing_full_run_overwrites_receipt_as_failed(self):
        rc, _ = self.run_main([])
        self.assertEqual(rc, 0)
        rc2, _ = self.run_main([], gate_results={"gmdc_decode": (2, True), "ui_tree": (0, False)})
        self.assertEqual(rc2, 1)
        receipt = json.loads((self.root / "build/noimage_gates.json").read_text(encoding="utf-8"))
        self.assertTrue(receipt["full"])
        self.assertFalse(receipt["passed"])
        self.assertEqual(receipt["failed"], 1)
        self.assertEqual(receipt["exit_code"], 1)

    def test_no_build_with_stale_map_marks_receipt_failed(self):
        # Make standalone/owned_statics.cpp newer than the maps.
        map_mtime = (self.root / "build/Release/gmdc_decode.map").stat().st_mtime
        os.utime(self.root / "standalone/owned_statics.cpp", (map_mtime + 10, map_mtime + 10))
        rc, out = self.run_main(["--no-build"])
        self.assertEqual(rc, 0)
        self.assertIn("stale", out)
        receipt = json.loads((self.root / "build/noimage_gates.json").read_text(encoding="utf-8"))
        self.assertTrue(receipt["full"])
        self.assertTrue(receipt["no_build"])
        self.assertFalse(receipt["passed"])
        self.assertEqual(receipt["exit_code"], 1)

    def test_a_newer_group_file_of_owned_statics_makes_the_map_stale(self):
        write(self.root, "standalone/owned_statics/cFoo.cpp", "// statics\n")
        later = (self.root / "build/Release/ui_tree.map").stat().st_mtime + 60
        os.utime(self.root / "standalone/owned_statics/cFoo.cpp", (later, later))
        rc, out = self.run_main(["--no-build"])
        self.assertEqual(rc, 0, out)
        self.assertIn("stale", out)
        receipt = json.loads((self.root / "build/noimage_gates.json").read_text(encoding="utf-8"))
        self.assertFalse(receipt["passed"])

    def test_unknown_program_exits_2(self):
        rc, out = self.run_main(["--program", "nope"])
        self.assertEqual(rc, 2)
        self.assertIn("unknown program", out)

    def test_failed_build_writes_failed_receipt(self):
        rc, out = self.run_main([], build_ok=False)
        self.assertEqual(rc, 1)
        self.assertIn("no fresh map", out)
        receipt = json.loads((self.root / "build/noimage_gates.json").read_text(encoding="utf-8"))
        self.assertTrue(receipt["full"])
        self.assertFalse(receipt["passed"])
        self.assertEqual(receipt["failed"], 2)
        self.assertEqual(receipt["exit_code"], 1)
        self.assertIsNone(receipt["gates"]["gmdc_decode"]["refs"])

    def test_non_release_config_does_not_overwrite_default_receipt(self):
        rc, _ = self.run_main([])
        self.assertEqual(rc, 0)
        orig = (self.root / "build/noimage_gates.json").read_text(encoding="utf-8")

        for name in ("gmdc_decode", "ui_tree"):  # what a passing Debug build leaves
            write(self.root, f"build/Debug/{name}.exe", "e")
        rc2, out2 = self.run_main(["--config", "Debug"])
        self.assertEqual(rc2, 0)
        self.assertIn("non-Release config (Debug)", out2)
        self.assertEqual((self.root / "build/noimage_gates.json").read_text(encoding="utf-8"), orig)

        dbg = self.root / "build/debug-receipt.json"
        rc3, _ = self.run_main(["--config", "Debug", "--receipt", str(dbg)])
        self.assertEqual(rc3, 0)
        part = json.loads(dbg.read_text(encoding="utf-8"))
        self.assertEqual(part["config"], "Debug")

    def test_mid_run_input_edit_records_pre_edit_hash(self):
        before = NG._sha256(self.root / "standalone/owned_statics.cpp")

        def edit_during_gate(name, cfg):
            if name == "gmdc_decode":
                write(self.root, "standalone/owned_statics.cpp", "// edited mid-run\n")
            return (0, False)

        out = io.StringIO()
        with mock.patch.object(NG, "ROOT", self.root), \
                mock.patch.object(NG, "EXPECTED", self.root / "tools/noimage_gates.json"), \
                mock.patch.object(NG, "build_all", side_effect=lambda names, *_: dict.fromkeys(names, True)), \
                mock.patch.object(NG, "gate", side_effect=edit_during_gate), \
                mock.patch.object(sys, "argv", ["noimage_gates.py", "--expected", str(self.root / "tools/noimage_gates.json")]), \
                redirect_stdout(out):
            rc = NG.main()
        self.assertEqual(rc, 0)
        receipt = json.loads((self.root / "build/noimage_gates.json").read_text(encoding="utf-8"))
        self.assertEqual(receipt["inputs"]["standalone/owned_statics.cpp"], before)

    def test_a_clean_map_without_an_exe_fails(self):
        (self.root / "build/Release/ui_tree.exe").unlink()
        rc, out = self.run_main([])
        self.assertEqual(rc, 1, out)
        self.assertIn("ui_tree: the map is clean but there is no exe", out)
        receipt = json.loads((self.root / "build/noimage_gates.json").read_text(encoding="utf-8"))
        self.assertFalse(receipt["passed"])
        self.assertTrue(receipt["gates"]["ui_tree"]["failed"])
        self.assertFalse(receipt["gates"]["gmdc_decode"]["failed"])

    def test_a_program_that_refers_to_the_image_is_held_at_its_count(self):
        write(self.root, "tools/noimage_gates.json",
              json.dumps({"gmdc_decode": {"refs": 0, "trap": False}, "ui_tree": {"refs": 5, "trap": True}}))

        def run(refs, trap=True):
            rc, out = self.run_main([], gate_results={"gmdc_decode": (0, False), "ui_tree": (refs, trap)})
            return rc, json.loads((self.root / "build/noimage_gates.json").read_text(encoding="utf-8"))["passed"], out
        self.assertEqual(run(5)[:2], (0, True))
        rc, passed, out = run(4)
        self.assertEqual((rc, passed), (0, True))
        self.assertIn("better than expected 5", out)
        rc, passed, out = run(6)
        self.assertEqual((rc, passed), (1, False))
        self.assertIn("ROSE from 5", out)
        (self.root / "build/Release/ui_tree.exe").unlink()  # nothing but a failed link leaves it without one
        rc, passed, out = run(5)
        self.assertEqual((rc, passed), (1, False))
        self.assertIn("there is no exe", out)

    def test_self_test_passes(self):
        self.assertEqual(NG.self_test(), 0)


class BuildAll(unittest.TestCase):
    """One ninja run for every program, and what it takes for each program's map to count as current."""
    NAMES = ["a", "b", "c"]

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        write(self.root, "build/noimage_gates_all.txt", "a\nb\nc\n")
        for name in self.NAMES:
            self.map(name, old=True)

    def map(self, name, old=False):
        path = self.root / f"build/Release/{name}.map"
        write(self.root, f"build/Release/{name}.map", "m")
        if old:
            os.utime(path, (1000, 1000))

    def build_all(self, ok, writes=()):
        """`ok`: the targets that build; `writes`: {target: the maps its build writes}."""
        calls = []

        def invoke(target, config, log):
            calls.append(target)
            for name in dict(writes).get(target, ()):
                self.map(name)
            return target in ok

        with mock.patch.object(NG, "ROOT", self.root), mock.patch.object(NG, "invoke_build", side_effect=invoke):
            return NG.build_all(self.NAMES, "Release", "log"), calls

    def test_one_run_builds_them_all(self):
        built, calls = self.build_all({"noimage_gates_all"}, {"noimage_gates_all": "a"})
        self.assertEqual(built, {"a": True, "b": True, "c": True})  # b and c were up to date
        self.assertEqual(calls, ["noimage_gates_all"])

    def test_a_failed_run_keeps_new_maps_and_asks_the_others_own_builds(self):
        built, calls = self.build_all({"ts2core_noimage_lib", "b"}, {"noimage_gates_all": "a"})
        self.assertEqual(built, {"a": True, "b": True, "c": False})  # c's map is an old build's
        self.assertEqual(calls, ["noimage_gates_all", "ts2core_noimage_lib", "b", "c"])

    def test_nothing_is_current_when_the_shared_library_fails(self):
        built, calls = self.build_all(set())
        self.assertEqual(built, {"a": False, "b": False, "c": False})
        self.assertEqual(calls, ["noimage_gates_all", "ts2core_noimage_lib"])

    def test_a_program_the_target_does_not_cover_is_built_by_itself(self):
        write(self.root, "build/noimage_gates_all.txt", "a\nb\n")
        built, calls = self.build_all({"noimage_gates_all"})
        self.assertEqual(built, {"a": True, "b": True, "c": False})
        self.assertEqual(calls, ["noimage_gates_all", "c"])

    def test_a_missing_or_empty_map_is_not_current(self):
        (self.root / "build/Release/a.map").unlink()
        write(self.root, "build/Release/b.map", "")
        built, _ = self.build_all({"noimage_gates_all", "a", "b"})
        self.assertEqual(built, {"a": False, "b": False, "c": True})

    def test_every_program_is_in_the_cmake_target(self):
        """The target takes every target that links ts2core_noimage; programs() finds them by the same line."""
        text = (Path(NG.__file__).parent.parent / "CMakeLists.txt").read_text(encoding="utf-8")
        loop = text.index("add_custom_target(noimage_gates_all)")
        names = NG.programs()
        self.assertEqual(sorted(names), sorted(k for k in json.loads(NG.EXPECTED.read_text(encoding="utf-8"))
                                               if not k.startswith("_") and k != NG.FACTORIES))
        for name in names:
            self.assertLess(text.index(f"target_link_libraries({name} PRIVATE ts2core_noimage"), loop, name)


class ObjectNames(unittest.TestCase):
    def test_a_group_s_owned_statics_named_like_a_src_object(self):
        # The map says `ts2core:cFoo.obj` for the library's member and `cFoo.obj` for the program's own.
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for rel in ("core/src/ui/cFoo.obj", "core/src/ui/cBar.obj", "prog/standalone/owned_statics/cFoo.obj",
                        "prog/standalone/ui_tree.obj"):
                write(root, rel, "")
            found = NI.object_files([root / "core", root / "prog"])

            def of(library, name):
                path = NI.object_of(found, library, name)
                return path and path.relative_to(root).as_posix()
            self.assertEqual(of(True, "cfoo.obj"), "core/src/ui/cFoo.obj")
            self.assertEqual(of(False, "cfoo.obj"), "prog/standalone/owned_statics/cFoo.obj")
            self.assertEqual(of(True, "cbar.obj"), "core/src/ui/cBar.obj")
            self.assertEqual(of(False, "ui_tree.obj"), "prog/standalone/ui_tree.obj")
            self.assertIsNone(of(True, "msvcrt.obj"))


def reference(names):
    """A COFF object that refers to `names` and defines `_main`: its one section, and the symbols."""
    symbols, strings = struct.pack("<8sIhHBB", b"_main", 0, 1, 0x20, 2, 0), b""
    for name in names:
        symbols += struct.pack("<IIIhHBB", 0, 4 + len(strings), 0, 0, 0, 2, 0)
        strings += name.encode() + b"\0"
    header = struct.pack("<HHIIIHH", 0x14c, 1, 0, 60, 1 + len(names), 0, 0)
    section = struct.pack("<8sIIIIIIHHI", b".text", 0, 0, 0, 0, 0, 0, 0, 0, 0x60000020)
    return header + section + symbols + struct.pack("<I", 4 + len(strings)) + strings


class Absolutes(unittest.TestCase):
    """--write-absolutes: the image's symbols at the addresses they have in a hosted game."""

    def write(self, root, names, **sources):
        (root / "p").mkdir()
        (root / "p/p.obj").write_bytes(reference(names))
        for name, data in sources.items():
            (root / f"p/{name}.obj").write_bytes(data)
        out = root / "out/absolutes.obj"
        with mock.patch.object(sys, "argv", ["noimage.py", "--write-absolutes", str(out), str(root / "p")]), \
                redirect_stdout(io.StringIO()):
            self.assertEqual(NI.main(), 0)
        sections, symbols = NI.read_coff(out)
        self.assertEqual(sections, [])
        self.assertTrue(all((secnum, cls) == (-1, 2) for _, _, secnum, _, cls in symbols.values()))
        return {name: value for name, value, *_ in symbols.values()}

    def test_values(self):
        call = NI.origsyms.encode(0x9ae5c0)
        with tempfile.TemporaryDirectory() as temp:
            values = self.write(Path(temp), [NI.GAME_BASE_SYMBOL, "_ts2_rva_10cc290", call, "_malloc"])
        # A call's symbol is less the exe's base: the linker takes it as relative to that (src/game/original.h).
        self.assertEqual(values, {NI.GAME_BASE_SYMBOL: 0xa0000000, "_ts2_rva_10cc290": 0xa10cc290, call: 0xa09ae5c0 - 0x400000})

    def test_what_the_program_has_itself(self):
        alias = NI.directive_object(" /alternatename:_ts2_rva_2000=_mine")
        with tempfile.TemporaryDirectory() as temp:
            values = self.write(Path(temp), ["_ts2_rva_1000", "_ts2_rva_2000", "_ts2_rva_3000"], alias=alias)
        self.assertEqual(sorted(values), ["_ts2_rva_1000", "_ts2_rva_3000"])

    def test_short_names_and_another_base(self):
        sections, symbols = NI.read_coff_data(NI.absolutes_object({"_short": 5, "_exactly": 6, "_a_long_name": 7}))
        self.assertEqual({s[0]: s[1] for s in symbols.values()}, {"_short": 5, "_exactly": 6, "_a_long_name": 7})
        self.assertEqual(NI.image_address(NI.origsyms.encode(0x1000), 0x10000000), 0x90001000)


class NoImageDb(unittest.TestCase):
    """noimage.py reads db/ only to describe references."""

    def run_gate(self, relocs):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            write(root, "build/Release/p.map", " 0001:00000000       _main                      00401000 f   p.obj\n")
            objs = root / "objs"
            objs.mkdir()
            (objs / "p.obj").write_bytes(b"")
            symbols = {0: ("_main", 0, 1, 0x20, 2), 1: (NI.GAME_BASE_SYMBOL, 0, 0, 0, 2)}
            sections = [{"name": ".text", "relocs": relocs}]
            out = io.StringIO()
            with mock.patch.object(NI, "ROOT", root), mock.patch.object(NI.tsdb, "object_dir", return_value=objs), \
                    mock.patch.object(NI, "read_coff", return_value=(sections, symbols)), \
                    mock.patch.object(NI, "aliases_in", return_value={}), \
                    mock.patch.object(NI, "load_db", return_value=({}, {}, {}, {})) as load, \
                    mock.patch.object(sys, "argv", ["noimage.py", "--gate", "p"]), redirect_stdout(out):
                NI.main()
            return NG.parse_gate(out.getvalue()), load.call_count

    def test_no_references_no_database(self):
        self.assertEqual(self.run_gate([]), ((0, False), 0))

    def test_references_are_described_from_the_database(self):
        self.assertEqual(self.run_gate([(4, 1, NI.IMAGE_REL_I386_DIR32, 0x1234)]), ((1, False), 1))


if __name__ == "__main__":
    unittest.main()
