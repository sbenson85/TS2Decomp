"""testfilter.py: -Filter globs and file-stem prefixes for difftest.ps1 (and globs for bt.py)."""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import testfilter as T  # noqa: E402

STEMS = {s.lower(): s for s in ["gz_gimex_fsh", "gz_gimex_ijl", "gz_Gimex_core", "sg_resource_key",
                                "sg_resource_list", "rz_lock"]}
NAMES = {"Gimex_FshOpen": "gz_gimex_fsh", "RZLock_Acquire": "rz_lock", "sgResourceCount": "sg_misc",
         "GimexHelper_Read": "other"}


def groups(text, prefixes=True):
    return [(g["part"], g["kind"], g["members"]) for g in T.expand_groups(text, STEMS, NAMES, prefixes)]


class Estimates(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        tests = self.root / "tests"
        tests.mkdir()
        (tests / "lot_tile.cpp").write_text("DIFF_TEST(Roof_Add)\nDIFF_TEST(Tile_Remove)\n")
        (tests / "lot_wall.cpp").write_text("DIFF_TEST(Roof_Remove)\n")

    def test_union_counts_runner_matches_once(self):
        for text, counts in [("Roof", (2, 2)), ("LOT_TILE.cpp", (2, 1)), ("lot_", (3, 2)),
                             ("Roof_A??", (1, 1)), ("LOT_*,Roof,Remove,Roof", (3, 2)), ("missing", (0, 0))]:
            with self.subTest(text=text):
                result = T.expansion(text, self.root)
                self.assertEqual((result["test_count"], result["file_count"]), counts)

    def test_suggestions_do_not_change_filter_or_plain_misses(self):
        result = T.expansion("roof,roof_a*,wall,lot_tilz,Roof", self.root)
        self.assertEqual(result["filter"], "roof,wall,lot_tilz,Roof")
        self.assertEqual(result["unmatched"], ["roof_a*"])
        self.assertEqual(result["suggestions"], ["-Filter roof: try Roof", "-Filter roof_a*: try Roof_Add",
                                                 "-Filter wall: try lot_wall", "-Filter lot_tilz: try lot_tile"])

    def test_helper_file_is_not_a_registering_file(self):
        (self.root / "tests/lot_helper.cpp").write_text("void helper() {}")
        result = T.expansion("lot_*", self.root)
        self.assertEqual((result["test_count"], result["file_count"]), (3, 2))

    def test_at_file_is_opaque(self):
        result = T.expansion("@roof,Roof", self.root)
        self.assertEqual(result["filter"], "@roof,Roof")
        self.assertEqual(result["suggestions"], [])


class Siblings(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        (self.root / "tests").mkdir()
        for stem, name in (("cas_bin", "CasBin_Get"), ("cas_bin_index", "CasBinIndex_Find"), ("cas_bin_load", "CasBinLoad_All"),
                           ("cas_binary", "CasBinary_Read")):
            (self.root / f"tests/{stem}.cpp").write_text(f"DIFF_TEST({name}, 0x1) {{}}\n")
        (self.root / "tests/cas_bin_helper.cpp").write_text("void helper() {}\n")

    def notes(self, text):
        out = T.expansion(text, self.root)
        return out["filter"], out["siblings"]

    def test_an_exact_stem_names_the_files_it_leaves_out_and_stays_exact(self):
        for part in ("cas_bin", "CAS_BIN.cpp"):
            filt, notes = self.notes(part)
            self.assertEqual(filt, part)  # never broadened
            self.assertEqual(notes, [f"-Filter {part} is that file alone; 2 other file(s) begin with it: cas_bin_index, "
                                     "cas_bin_load. All of them: -Filter cas_bin*"])

    def test_nothing_to_say(self):
        for text in ("cas_bin*", "cas_bin,cas_bin_index,cas_bin_load.cpp", "cas_bin,CasBin", "cas_bin_index", "CasBin_Get",
                     "@cas_bin", "cas_bi"):
            with self.subTest(text=text):
                self.assertEqual(self.notes(text)[1], [])
        self.assertIn("1 other file(s) begin with it: cas_bin_load.", self.notes("cas_bin,CasBinIndex_Find")[1][0])

    def test_long_families_are_cut(self):
        for k in range(8):
            (self.root / f"tests/cas_bin_index_{k}.cpp").write_text(f"DIFF_TEST(Part{k}_X, 0x1) {{}}\n")
        T.clear_index_cache(self.root)
        self.assertIn("8 other file(s) begin with it: cas_bin_index_0, cas_bin_index_1, cas_bin_index_2, cas_bin_index_3, "
                      "cas_bin_index_4, cas_bin_index_5 (+2 more).", self.notes("cas_bin_index")[1][0])


class DifftestNote(unittest.TestCase):
    """tools/difftest.ps1 on this checkout's tests/, stopped before any build by a glob that matches nothing (exit 3)."""

    def test_the_note_is_printed_and_the_exit_code_kept(self):
        root = Path(__file__).resolve().parents[2]
        self.assertTrue((root / "tests").is_dir())
        out = subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                              str(root / "tools/difftest.ps1"), "-NoBuild", "-Filter", "cas_bin_catalog,no_such_test_*"],
                             cwd=root, capture_output=True, text=True, timeout=120)
        self.assertEqual(out.returncode, 3, out.stdout + out.stderr)
        note, = [line for line in out.stdout.splitlines() if "SKIPPED SIBLINGS" in line]
        self.assertIn("-Filter cas_bin_catalog is that file alone", note)
        self.assertIn("cas_bin_catalog_index", note)
        self.assertIn("no_such_test_*", out.stdout)


class Expand(unittest.TestCase):
    def test_glob_matches_stems_any_case_then_names(self):
        assert groups("gz_gimex*") == [("gz_gimex*", "glob", ["gz_gimex_fsh", "gz_gimex_ijl", "gz_Gimex_core"])]
        assert groups("sg_resource_*.cpp")[0][2] == ["sg_resource_key", "sg_resource_list"]
        # A DIFF_TEST name in a file the glob did not select is added; names are case-sensitive.
        assert groups("Gimex*")[0][2] == ["Gimex_FshOpen", "GimexHelper_Read"]
        assert groups("*_FshOpen")[0][2] == ["Gimex_FshOpen"]
        assert groups("*Fsh*")[0][2] == ["gz_gimex_fsh"]  # its file selected, so its name is not repeated
        assert groups("nothing_*") == [("nothing_*", "glob", [])]

    def test_prefix_expands_stems_and_keeps_the_part(self):
        assert groups("sg_resource") == [("sg_resource", "prefix", ["sg_resource", "sg_resource_key",
                                                                    "sg_resource_list"])]
        assert groups("GZ_GIMEX") == [("GZ_GIMEX", "prefix", ["GZ_GIMEX", "gz_gimex_fsh", "gz_gimex_ijl",
                                                              "gz_Gimex_core"])]
        assert groups("sg_resource", prefixes=False) == [("sg_resource", "plain", ["sg_resource"])]

    def test_substrings_stems_and_files_pass_through(self):
        # An exact stem, a test-name substring (even one that also begins a stem) and an unknown part stay plain.
        assert groups("rz_lock") == [("rz_lock", "plain", ["rz_lock"])]
        assert groups("rz_lock.cpp") == [("rz_lock.cpp", "plain", ["rz_lock.cpp"])]
        assert groups("RZLock") == [("RZLock", "plain", ["RZLock"])]
        assert groups("Fsh") == [("Fsh", "plain", ["Fsh"])]
        assert groups("zzz") == [("zzz", "plain", ["zzz"])]
        assert T.expand_groups("@names.txt", STEMS, NAMES) == [{"part": "@names.txt", "kind": "plain",
                                                                 "members": ["@names.txt"]}]

    def test_comma_lists_keep_order_and_drop_repeats(self):
        got = groups(" RZLock, gz_gimex_i*,,RZLock ")
        assert got == [("RZLock", "plain", ["RZLock"]), ("gz_gimex_i*", "glob", ["gz_gimex_ijl"])]

    def test_expansion_reads_a_tests_tree(self):
        with tempfile.TemporaryDirectory() as tmp:
            tests = Path(tmp, "tests", "sub")
            tests.mkdir(parents=True)
            (tests / "sg_resource_key.cpp").write_text("DIFF_TEST(ResKey_Hash, 0x1) {}\n", encoding="utf-8")
            Path(tmp, "tests", "sg_resource_list.cpp").write_text("  DIFF_TEST( ResList_Add ) {}\n", encoding="utf-8")
            Path(tmp, "tests", "rz_lock.cpp").write_text("DIFF_TEST(RZLock_Acquire) {}\n", encoding="utf-8")
            out = T.expansion("sg_resource,Res*,nope_*,RZLock", tmp)
        # Path order: tests/ files before tests/sub/ ones.
        assert out["filter"] == "sg_resource,sg_resource_list,sg_resource_key,ResList_Add,ResKey_Hash,RZLock"
        assert [g["kind"] for g in out["groups"]] == ["prefix", "glob", "glob", "plain"]
        assert out["groups"][1]["members"] == ["ResList_Add", "ResKey_Hash"]
        assert out["unmatched"] == ["nope_*"]
        assert out["notes"] == ["-Filter sg_resource: prefix of 2 tests/ file stem(s) or test name(s)",
                                "-Filter Res*: glob of 2 tests/ file stem(s) or test name(s)"]


if __name__ == "__main__":
    unittest.main()
