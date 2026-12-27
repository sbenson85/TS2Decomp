#!/usr/bin/env python3
"""Tests for tools/golden_suite.py. No game files and no built program: the programs are small Python scripts here.

Run: tools/py -I tools/tests/test_golden_suite.py
"""
import contextlib
import io
import json
import math
import os
import re
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import golden_suite as G  # noqa: E402

HASH, OTHER_HASH = "0123456789abcdef", "fedcba9876543210"


def bmp(width, height, pixels, bits=24, top_down=False):
    """A BMP of `pixels`, RGB triples from the top row down."""
    step = bits // 8
    pitch = (width * step + 3) & ~3
    rows = []
    for y in range(height):
        row = b"".join(bytes((b, g, r)) + b"\xff" * (step - 3) for r, g, b in pixels[y * width:(y + 1) * width])
        rows.append(row.ljust(pitch, b"\0"))
    body = b"".join(rows if top_down else reversed(rows))
    return (struct.pack("<2sIII", b"BM", 54 + len(body), 0, 54) +
            struct.pack("<IiiHHIIiiII", 40, width, -height if top_down else height, 1, bits, 0, len(body), 0, 0, 0, 0) +
            body)


def picture_item(pixels, width=2, height=2):
    return G.item("r: p.bmp", G.PIXELS, G.picture(*G.read_bmp(bmp(width, height, pixels))))


def parse(name, text):
    """`text` as the program `name`'s output: {key: (kind, value)}, keys without the run's name."""
    harness = next(h for h in G.HARNESSES if h.name == name)
    items = G.Items("r")
    G.parse_output(harness.rules, text, items)
    return {entry["key"][3:]: (entry["kind"], entry["value"]) for entry in items.list}


def exact(value):
    return G.EXACT, value


def floats(*values):
    return G.FLOAT, list(values)


class Parsing(unittest.TestCase):
    def test_gmdc_decode(self):
        got = parse("gmdc_decode", "\n".join((
            "<game>/a.package: 7 GMDC resources",
            "GMDC group 0x00000001 instance 0x00000002 resource 0x00000003",
            "elements: 1",
            "  [0] identity 0x5b830781 number 3 repetition 0 block 2 set 0: 36 bytes, 6 indices",
            "      3 vertices, bounds (-1.5 0 1e-05) - (2 3.25 4)",
            "groups: 1",
            '  [0] "part "a" (b)" prim 2, 6 indices, link 0, 1 bones',
            "subset meshes: 0, bounding mesh: yes",
            f"summary E1:{HASH} all:{OTHER_HASH}")))
        self.assertEqual(got["resources"], exact(7))
        self.assertEqual(got["key"], exact("group 0x00000001 instance 0x00000002 resource 0x00000003"))
        self.assertEqual(got["element 0.bytes"], exact(36))
        self.assertEqual(got["element 0 / positions.vertices"], exact(3))
        self.assertEqual(got["element 0 / positions.low"], floats(-1.5, 0, 1e-05))
        self.assertEqual(got["element 0 / positions.high"], floats(2, 3.25, 4))
        self.assertEqual(got["group 0.name"], exact('part "a" (b)'))
        self.assertEqual(got["meshes.bounding"], exact("yes"))
        self.assertEqual(got["summary.E.count"], exact(1))
        self.assertEqual(got["summary.E.hash"], exact(HASH))
        self.assertEqual(got["summary.all.hash"], exact(OTHER_HASH))
        self.assertFalse([key for key in got if key.startswith("line")])

    def test_anim_eval(self):
        got = parse("anim_eval", "\n".join((
            "2 animation resources",
            '"walk": length 1.5, 2 targets, 1 event keys',
            '  target 0 "a" kind 0x1: 1 channels, 1 IK chains',
            "    chain 0 name 0x00000001 third name 0x00000002: 1 targets",
            '    channel 0 "hand (l): x" type 0x9b5b3506: ( 0.5 -0.25 ) ( 1 -nan(ind) )!',
            '  target 1 "b" kind 0x1: 1 channels, 0 IK chains',
            '    channel 0 "foot" type 0x9b5b3506: ( 7 )',
            f"group 0x1 instance 0x2 resource 0x3 summary H0:{HASH} all:{HASH}",
            f"total 1 resources, 0 failed: H0 T5 all:{HASH}")))
        self.assertEqual(got["resources"], exact(2))
        self.assertEqual(got["animation.length"], floats(1.5))
        self.assertEqual(got["target 0 / chain 0"], exact("name 0x00000001 third name 0x00000002: 1 targets"))
        self.assertEqual(got["target 0 / channel 0.id"], exact('"hand (l): x" type 0x9b5b3506'))
        self.assertEqual(got["target 0 / channel 0.answered"], exact("yn"))
        self.assertEqual(got["target 0 / channel 0.sample 0"], floats(0.5, -0.25))
        self.assertTrue(math.isnan(got["target 0 / channel 0.sample 1"][1][1]))
        self.assertEqual(got["target 1 / channel 0.sample 0"], floats(7))
        self.assertEqual(got["group 0x1 instance 0x2 resource 0x3"], exact(f"H0:{HASH} all:{HASH}"))
        self.assertEqual(got["total.failed"], exact(0))

    def test_numbers_as_the_runtime_prints_them(self):
        self.assertTrue(math.isnan(G.parse_float("-nan(ind)")))
        self.assertEqual(G.parse_floats("1e-05 -inf 3"), [1e-05, -math.inf, 3])

    def test_lot_geometry(self):
        got = parse("lot_geometry", "\n".join((
            "lot <game>/N/Lots/N_Lot1.package: 30 x 20 tiles",
            "lot geometry summary: lot 1 world 30x20 levels 3 floors 5 hash 0011aabb",
            "lot geometry scene: nodes 2 depth 4 shapes 1 geometry nodes 6 placement 01020304",
            "lot geometry roof glass: nodes 1 subsets 2 vertices 3 drawn 4 hash 0000000a; triangles 5 hash 0000000b; "
            "box 0 0 -0.01 to 17.075 15 5.99",
            "lot geometry other: nodes 1 subsets 2 vertices 3 drawn 4 hash 0000000c; box 0 0 0 to 1 1 1",
            "wrote <out>/lot-45.bmp (512x512)")))
        self.assertEqual(got["world.hash"], exact("0011aabb"))
        self.assertEqual(got["scene.geometry"], exact(6))
        self.assertEqual(got["roof glass.triangles"], exact(5))
        self.assertEqual(got["roof glass.low"], floats(0, 0, -0.01))
        self.assertEqual(got["other.high"], floats(1, 1, 1))
        self.assertNotIn("other.triangles", got)
        self.assertEqual(got["wrote <out>/lot-45.bmp"], exact("512x512"))

    def test_answers_and_summaries(self):
        got = parse("hood_load", f"N size: 80 80 41200000\nT flags:\nN001: summary N2:{HASH} all:{HASH}")
        self.assertEqual(got, {"N size": exact("80 80 41200000"), "T flags": exact(""), "summary.N.count": exact(2),
                               "summary.N.hash": exact(HASH), "summary.all.hash": exact(HASH)})
        got = parse("lot_route", f"R path 1: 3f800000 0\nlot 16: paths O 1/2 F 3/4\nlot 16: summary R1:{HASH}")
        self.assertEqual(got["R path 1"], exact("3f800000 0"))
        self.assertEqual(got["paths"], exact("O 1/2 F 3/4"))
        self.assertEqual(got["summary.R.count"], exact(1))

    def test_bhav_run(self):
        got = parse("bhav_run", "\n".join((
            '  [2] 0x01:0x02->0x03 "Name: a" (0x8006): heads=3/64 list=[1,2] pair=(1, 0) mask=0xff',
            "bhav_run scenarios: 9/9 passed, deterministic_repeat=MATCH",
            "bhav_run bulk parse: 10 BHAVs parsed (20 nodes), failed=0 -> OK")))
        self.assertEqual(got["scenario 2.tree"], exact('0x01:0x02->0x03 "Name: a" (0x8006)'))
        self.assertEqual(got["scenario 2.heads"], exact("3/64"))
        self.assertEqual(got["scenario 2.list"], exact("[1,2]"))
        self.assertEqual(got["scenario 2.pair"], exact("(1, 0)"))
        self.assertEqual(got["scenarios.repeat"], exact("MATCH"))
        self.assertEqual(got["bulk parse.nodes"], exact(20))

    def test_ui_tick_lua_render(self):
        got = parse("ui_tree", "  OK 0x0a controls=1 nodes=2 hash=00\nui_tree --all: total=3 standard=1/2 ok (nodes=4, "
                               "deterministic repeat) custom_with_missing_clsid=1 failed=1")
        self.assertEqual(got["script 0x0a OK"], exact("controls=1 nodes=2 hash=00"))
        self.assertEqual((got["all.ok"], got["all.failed"]), (exact(1), exact(1)))
        got = parse("lot_tick", "door: number 1\ndoor: number 2\nlot 16: 2 answers, digest ab; the sim chose x\n"
                                "deterministic_repeat=MATCH")
        self.assertEqual((got["door"], got["door #2"]), (exact("number 1"), exact("number 2")))
        self.assertEqual((got["summary.digest"], got["repeat"]), (exact("ab"), exact("MATCH")))
        got = parse("lua_run", "0: a\n8 steps, 0 failures")
        self.assertEqual((got["line 1"], got["totals.failures"]), (exact("0: a"), exact(0)))
        self.assertEqual(parse("render_object", "CRES a_cres: type 0x1")["a_cres"], exact("type 0x1"))

    def test_a_line_no_rule_knows_is_kept(self):
        self.assertEqual(parse("gmdc_decode", "\nsomething new\n"), {"line 2": exact("something new")})

    def test_only_plain_decimals_become_numbers(self):
        self.assertEqual([G.exact("k", t)["value"] for t in ("12", "-3", "0", "007", "1e5", "0x1", "")],
                         [12, -3, 0, "007", "1e5", "0x1", ""])

    def test_machine_folders_are_replaced(self):
        places = {"<game>": Path("C:/Some One/game"), "<out>": Path("C:/Temp/x")}
        self.assertEqual(G.normalise("a C:\\Some One\\game\\N\\Lots/b.package: 3 C:/temp/X/o.bmp", places),
                         "a <game>/N/Lots/b.package: 3 <out>/o.bmp")
        others = "C:/Some One/game-2/a and C:/Temp/xy"
        self.assertEqual(G.normalise(others, places), others)
        self.assertEqual(G.normalise(r"keep \n C:/Temp/x", places), r"keep \n <out>")


class Pictures(unittest.TestCase):
    PIXELS = [(10, 20, 30), (40, 50, 60), (70, 80, 90), (100, 110, 120)]

    def test_every_layout_reads_the_same(self):
        flat = bytes(c for p in self.PIXELS for c in p)
        for bits in (24, 32):
            for top_down in (False, True):
                self.assertEqual(G.read_bmp(bmp(2, 2, self.PIXELS, bits, top_down)), (2, 2, flat))
        self.assertEqual(G.read_bmp(bmp(3, 1, self.PIXELS[:3])), (3, 1, flat[:9]))  # a row with padding

    def test_unusable_files(self):
        good = bmp(2, 2, self.PIXELS)
        for bad in (b"", b"PNG" + good, good[:-1], good[:28] + b"\x08" + good[29:]):
            with self.assertRaises(G.SuiteError):
                G.read_bmp(bad)

    def test_value(self):
        value = picture_item(self.PIXELS)["value"]
        self.assertEqual(value["mean"], [55, 65, 75])
        self.assertEqual(G.picture_pixels(value), bytes(c for p in self.PIXELS for c in p))
        with self.assertRaises(G.SuiteError):
            G.picture_pixels({**value, "sha256": "0" * 64})

    def compare(self, pixels, tolerance, **size):
        return G.compare_items("p", [picture_item(self.PIXELS)], [picture_item(pixels, **size)], pixel_tol=tolerance)

    def test_tolerance(self):
        near = [(10, 20, 30), (40, 50, 60), (70, 83, 90), (100, 110, 119)]
        self.assertEqual(self.compare(self.PIXELS, 0), [])
        self.assertEqual(self.compare(near, 3), [])
        found, = self.compare(near, 2)
        self.assertIn("largest difference 3 at 0,1 (tolerance 2); 2 of 4 pixels differ", found.delta)
        self.assertIn("mean difference RGB 0 0.75 0.25", found.delta)
        self.assertIn("mean RGB 55 65 75", found.expected)

    def test_size(self):
        found, = self.compare(self.PIXELS, 255, width=4, height=1)
        self.assertEqual((found.expected, found.actual), ("2x2", "4x1"))


class Comparing(unittest.TestCase):
    def one(self, kind, old, new, **tolerances):
        found = G.compare_items("p", [G.item("k", kind, old)], [G.item("k", kind, new)], **tolerances)
        return found[0] if found else None

    def test_exact(self):
        self.assertIsNone(self.one(G.EXACT, 5, 5))
        self.assertEqual(self.one(G.EXACT, 5, 3).delta, "-2")
        self.assertIsNotNone(self.one(G.EXACT, 5, "5"))
        self.assertEqual(self.one(G.EXACT, HASH, OTHER_HASH).delta, "text differs")

    def test_tolerances_leave_exact_items_alone(self):
        self.assertIsNotNone(self.one(G.EXACT, 1000000, 1000001, float_tol=1.0, pixel_tol=255))
        self.assertIsNotNone(self.one(G.EXACT, "3f800000", "3f800001", float_tol=1.0, pixel_tol=255))

    def test_the_first_word_that_differs_is_named(self):
        long = " ".join(map(str, range(500)))
        found = self.one(G.EXACT, long, long.replace(" 321 ", " x ").replace(" 400 ", " y "))
        self.assertEqual(found.delta, "word 322: 321 -> x; 2 words differ")
        self.assertLess(len(found.expected), 200)
        self.assertEqual(self.one(G.EXACT, "a b", "a b c").delta, "word 3: (none) -> c; 1 words differ, 2 words -> 3")
        self.assertEqual(self.one(G.EXACT, "a b", "a  b").delta, "the spacing differs")

    def test_floats(self):
        self.assertIsNone(self.one(G.FLOAT, [1.0, 2.0], [1.0, 2.0]))
        self.assertIsNotNone(self.one(G.FLOAT, [1.0], [1.0000001]))
        self.assertIsNone(self.one(G.FLOAT, [1.0], [1.0000001], float_tol=1e-6))
        self.assertIsNone(self.one(G.FLOAT, [100000.0], [100001.0], float_tol=1e-4))  # relative above 1
        self.assertIsNone(self.one(G.FLOAT, [0.0], [0.00005], float_tol=1e-4))         # absolute below
        found = self.one(G.FLOAT, [1.0, 2.0, 3.0], [1.0, 2.5, 3.1], float_tol=1e-3)
        self.assertEqual(found.delta, "value 2: 2 -> 2.5, error 0.2 (tolerance 0.001)")
        self.assertEqual(self.one(G.FLOAT, [1.0], [1.0, 2.0], float_tol=1).delta, "1 values -> 2")

    def test_floats_that_are_no_numbers(self):
        self.assertIsNone(self.one(G.FLOAT, [math.nan, math.inf], [math.nan, math.inf]))
        for old, new in ((math.nan, 1.0), (1.0, math.nan), (math.inf, 1.0), (math.inf, -math.inf)):
            self.assertIsNotNone(self.one(G.FLOAT, [old], [new], float_tol=1.0), (old, new))

    def test_missing_extra_and_kind(self):
        a, b, c = (G.item(k, G.EXACT, 1) for k in "abc")
        found = G.compare_items("p", [a, b], [c, b])
        self.assertEqual([(d.key, d.expected, d.actual) for d in found],
                         [("a", "1", "(missing)"), ("c", "(none)", "1")])
        found = G.compare_items("p", [a], [G.item("a", G.FLOAT, [1.0])], float_tol=1)
        self.assertEqual(found[0].delta, "another kind of item")

    def test_the_report_starts_with_the_first_divergence_in_the_baselines_order(self):
        old = [G.item(k, G.EXACT, 1) for k in "zyxw"]
        new = [G.item(k, G.EXACT, 1 if k == "z" else 2) for k in "wxyz"]
        text = G.report("prog", G.compare_items("prog", old, new), len(old), show=2)
        self.assertEqual(text.splitlines(), [
            "[FAIL] prog: 3 divergence(s), 4 items in the baseline",
            "  first divergence: prog / y", "    expected 1", "    actual   2", "    delta    +1",
            "  then: prog / x", "    expected 1", "    actual   2", "    delta    +1",
            "  ... and 1 more (--show N)"])

    def test_inputs(self):
        found = G.compare_inputs("p", {"a": "1", "b": "2"}, {"a": "1", "b": "3", "c": "4"})
        self.assertEqual([d.key for d in found], ["game file b", "game file c"])


class Table(unittest.TestCase):
    def test_the_ten_programs(self):
        self.assertEqual({h.name for h in G.HARNESSES},
                         {"gmdc_decode", "render_object", "lot_geometry", "anim_eval", "lot_route", "hood_load",
                          "ui_tree", "bhav_run", "lot_tick", "lua_run"})
        for harness in G.HARNESSES:
            self.assertTrue((G.ROOT / "standalone" / f"{harness.name}.cpp").is_file(), harness.name)
            self.assertEqual(len({run.name for run in harness.runs}), len(harness.runs))
            for run in harness.runs:
                for arg in run.args:
                    arg.format(game="g", out="o")

    def test_every_file_a_command_line_names_is_an_input(self):
        for harness in G.HARNESSES:
            for run in harness.runs:
                for arg in run.args:
                    if arg.startswith("{game}") and arg.endswith(".package"):
                        self.assertIn(arg[len("{game}/"):], harness.inputs)


class Suite(unittest.TestCase):
    """The command line over a Python script standing in for a program."""

    PROGRAM = """
import pathlib, sys
game, out = map(pathlib.Path, sys.argv[1:3])
print(f"opened {game / 'a.package'}")
print((game / "a.package").read_text())
print("a warning", file=sys.stderr)
(out / "p.bmp").write_bytes((game.parent / "p.bmp").read_bytes())
sys.exit(int((game.parent / "code").read_text()))
"""

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name).resolve()
        self.game = self.folder / "game"
        self.game.mkdir()
        self.package, self.out = self.game / "a.package", self.folder / "baselines" / "b.json"
        self.package.write_text("size: 1.5\ncount: 3")
        self.picture = [(1, 2, 3)] * 4
        self.write_picture(self.picture)
        self.exit_with(0)
        script = self.folder / "program.py"
        script.write_text(self.PROGRAM)
        rules = (G.Rule(r"size: (?P<size_f>.*)", "it"), G.Rule(r"count: (?P<value>.*)", "count"))
        run = G.Run("r", ("-I", script.as_posix(), "{game}", "{out}"), ("p.bmp",))
        self.harnesses = [G.Harness("one", "", (run,), rules, ("a.package",)), G.Harness("two", "", (run,), rules)]
        self.patch("HARNESSES", self.harnesses)
        self.patch("executables", lambda harnesses, folder: {h.name: Path(sys.executable) for h in harnesses})

    def patch(self, name, value):
        patcher = mock.patch.object(G, name, value)
        patcher.start()
        self.addCleanup(patcher.stop)

    def write_picture(self, pixels):
        (self.folder / "p.bmp").write_bytes(bmp(2, 2, pixels))

    def exit_with(self, code):
        (self.folder / "code").write_text(str(code))

    def suite(self, *args):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            code = G.main([*map(str, args), "--game-dir", str(self.game)])
        return code, out.getvalue()

    def record(self, *args):
        code, text = self.suite("--record", "--out", self.out, *args)
        self.assertEqual(code, 0, text)
        return json.loads(self.out.read_text())

    def edit(self, change):
        data = json.loads(self.out.read_text())
        change(data["programs"])
        self.out.write_text(json.dumps(data))

    def test_record_then_check(self):
        data = self.record()
        self.assertEqual(data["schema"], G.SCHEMA)
        self.assertRegex(data["recorded"], r"^\d{4}-\d\d-\d\dT[\d:]+\+00:00$")
        self.assertEqual(data["config"], "Release")
        self.assertIn("git_head", data)
        one = data["programs"]["one"]
        self.assertEqual(one["inputs"], {"a.package": G.file_hash(self.package)})
        items = {entry["key"]: entry["value"] for entry in one["items"]}
        self.assertEqual(items["r: exit code"], 0)
        self.assertEqual(items["r: line 1"], "opened <game>/a.package")
        self.assertEqual(items["r: it.size"], [1.5])
        self.assertEqual(items["r: count"], 3)
        self.assertEqual(items["r: stderr"], "a warning")
        self.assertEqual(items["r: p.bmp"]["mean"], [1, 2, 3])
        code, text = self.suite("--check", self.out)
        self.assertEqual(code, 0, text)
        self.assertIn("2/2 program(s) match", text)

    def test_a_broken_baseline_fails(self):
        self.record()

        def change(programs):
            next(e for e in programs["two"]["items"] if e["key"] == "r: count")["value"] = 4
        self.edit(change)
        code, text = self.suite("--check", self.out)
        self.assertEqual(code, 1)
        self.assertIn("[PASS] one", text)
        self.assertRegex(text, r"first divergence: two / r: count\n +expected 4\n +actual +3\n +delta +-1\n")

    def test_tolerances_reach_the_comparison(self):
        self.record()
        self.package.write_text("size: 1.5001\ncount: 3")
        self.write_picture([(1, 2, 5)] * 4)
        check = ("--check", self.out, "--filter", "two")
        self.assertEqual(self.suite(*check)[0], 1)
        self.assertEqual(self.suite(*check, "--float-tol", "1e-3")[0], 1)
        self.assertEqual(self.suite(*check, "--pixel-tol", "2")[0], 1)
        self.assertEqual(self.suite(*check, "--float-tol", "1e-3", "--pixel-tol", "2")[0], 0)

    def test_other_game_files_fail_before_anything_runs(self):
        self.record()
        self.package.write_text("size: 9\ncount: 3")
        code, text = self.suite("--check", self.out, "--filter", "one")
        self.assertEqual(code, 1)
        self.assertIn("one / game file a.package", text)
        self.assertNotIn("it.size", text)

    def test_a_failing_program_is_not_recorded_and_diverges(self):
        self.record()
        before = self.out.read_text()
        self.exit_with(3)
        code, text = self.suite("--record", "--out", self.out)
        self.assertEqual((code, self.out.read_text()), (1, before))
        code, text = self.suite("--check", self.out)
        self.assertEqual(code, 1)
        self.assertIn("first divergence: one / r: exit code", text)

    def test_a_hang_is_a_divergence(self):
        (self.folder / "program.py").write_text("import time\nprint('count: 3', flush=True)\ntime.sleep(60)")
        items = G.run_harness(self.harnesses[0], Path(sys.executable), self.game, 1.5)
        self.assertEqual(items[1]["value"], "none after 1.5 s")

    def test_a_program_that_writes_no_picture(self):
        self.record()
        program = self.folder / "program.py"
        program.write_text(re.sub(r"\(out / .*\n", "\n", self.PROGRAM))
        code, text = self.suite("--check", self.out)
        self.assertEqual(code, 1)
        self.assertRegex(text, r"first divergence: one / r: p.bmp\n +expected 2x2 picture\n +actual +\(missing\)")

    def test_filters(self):
        self.assertEqual(list(self.record("--filter", "tw")["programs"]), ["two"])
        self.assertEqual(self.suite("--check", self.out, "--filter", "two")[0], 0)
        code, text = self.suite("--check", self.out)
        self.assertEqual(code, 1)
        self.assertIn("one: not in the baseline", text)
        self.assertEqual(self.suite("--check", self.out, "--filter", "three")[0], 2)

    def test_recording_some_programs_does_not_lose_the_others(self):
        self.record()
        code, text = self.suite("--record", "--out", self.out, "--filter", "one")
        self.assertEqual(code, 2)
        self.assertIn("also holds two", text)

    def test_a_changed_game_file_is_noticed(self):
        program = self.folder / "program.py"
        program.write_text(self.PROGRAM.replace("sys.exit", "(game / 'a.package').write_text('changed!')\nsys.exit"))
        code, text = self.suite("--record", "--out", self.out)
        self.assertEqual(code, 2)
        self.assertIn("game files changed", text)
        self.assertFalse(self.out.exists())

    def test_what_cannot_run(self):
        self.assertEqual(self.suite("--check", self.folder / "none.json")[0], 2)
        for content in ("{", "[]", '{"programs": {}}', '{"schema": 99, "programs": {}}'):
            bad = self.folder / "bad.json"
            bad.write_text(content)
            self.assertEqual(self.suite("--check", bad)[0], 2, content)
        self.package.unlink()
        code, text = self.suite("--record", "--out", self.out)
        self.assertEqual(code, 2)
        self.assertIn("the game folder has no a.package", text)
        self.game.rmdir()
        self.assertEqual(self.suite("--record", "--out", self.out)[0], 2)

    def test_a_program_not_built(self):
        mock.patch.stopall()
        with self.assertRaisesRegex(G.SuiteError, "not built in .*: gmdc_decode"):
            G.executables(G.HARNESSES[:1], self.folder)

    def test_a_baseline_stays_out_of_git_and_the_game(self):
        code, text = self.suite("--record", "--out", self.game / "b.json")
        self.assertEqual(code, 2)
        repository = self.folder / "repository"
        repository.mkdir()
        try:
            subprocess.run(["git", "init", "-q", str(repository)], check=True, capture_output=True)
        except OSError:
            self.skipTest("no git")
        (repository / ".gitignore").write_text("local/\n")
        code, text = self.suite("--record", "--out", repository / "docs" / "b.json")
        self.assertEqual(code, 2)
        self.assertIn("must never be committed", text)
        self.assertFalse((repository / "docs").exists())
        self.assertEqual(self.suite("--record", "--out", repository / "local" / "b.json")[0], 0)

    def test_list_and_bad_arguments(self):
        code, text = self.suite("--list")
        self.assertEqual(code, 0)
        self.assertIn("one: ", text)
        for args in ([], ["--record", "--check"], ["--check", "--out", "x"], ["--check", "--float-tol", "-1"],
                     ["--check", "--float-tol", "nan"], ["--check", "--pixel-tol", "256"]):
            with self.assertRaises(SystemExit) as stop:
                self.suite(*args)
            self.assertEqual(stop.exception.code, 2, args)


if __name__ == "__main__":
    unittest.main()
