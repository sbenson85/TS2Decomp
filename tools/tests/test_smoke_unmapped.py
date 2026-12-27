#!/usr/bin/env python3
"""Tests for tools/smoke.py --unmapped: what fails a run of the standalone exe, and the commands it would run. Nothing here
starts the game: the logs are made up and the commands are dry runs.

Run: tools/py -I tools/tests/test_smoke_unmapped.py
"""
import os
import subprocess
import sys
import tempfile
import unittest
from argparse import Namespace
from pathlib import Path

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import smoke as S  # noqa: E402

SMOKE = Path(HERE).parent / "smoke.py"
# ts2host.log as standalone/boot_control.h, unbuilt_factories.cpp and crash_report.cpp write it
START = "21:40:00.001 control: boot_window, instance 18, without the game's image"
MARK = "21:41:00.001 control: mark phase-hood (frame 900, sim frame 0)"
UNBUILT = "class not built: cGZSndEaRenderer (class 0x0a1b2c3d, director cTSAudioDirector, factory 0xe7362)"
CRASH = ["crash: exception 0xc0000005 at 0xa0cf8960 (exe offset 0x9fcf8960, preferred 0xa00f8960), executing 0xa0cf8960",
         "  the game's image, which isn't here: executing image RVA 0xcf8960",
         "  eax 00000000 ebx 00000000 ecx 00000000 edx 00000000 esi 00000000 edi 00000000 ebp 00000000 esp 0019f000"]
CLEAN = "exit code 0 (0x00000000)"


class Judgement(unittest.TestCase):
    def problem(self, host_lines, run_lines=(CLEAN,), stop_error=None):
        with tempfile.TemporaryDirectory() as folder:
            host, run = Path(folder) / "host.log", Path(folder) / "run.log"
            if host_lines is not None:
                host.write_text("\n".join(host_lines) + "\n", encoding="latin-1")
            run.write_text("\n".join(run_lines) + "\n", encoding="utf-8")
            return S.unmapped_problem(S.analyse(host, run), stop_error)

    def test_a_clean_run_passes(self):
        self.assertIsNone(self.problem([START, MARK, "boot_window: the game ended with code 0"]))

    def test_a_run_the_scenario_stopped_passes(self):
        self.assertIsNone(self.problem([START, MARK], ["killed: game.ps1 stop force-closed the game"]))

    def test_a_class_not_built_fails_and_is_named_once(self):
        problem = self.problem([START, UNBUILT, UNBUILT], ["exit code 3 (0x00000003)"])
        self.assertEqual(problem, "class not built: cGZSndEaRenderer (0x0a1b2c3d)")

    def test_a_factory_nobody_lists_fails(self):
        self.assertIn("factory 0x1234", self.problem([START, "unbuilt_factories: no row for the factory 0x1234"]))

    def test_a_use_of_the_image_fails_and_names_the_rva(self):
        problem = self.problem([START, *CRASH], ["exit code 4 (0x00000004)"])
        self.assertIn("exception 0xc0000005", problem)
        self.assertIn("executing image RVA 0xcf8960", problem)

    def test_a_crash_without_the_image_fails(self):
        self.assertIn("exception 0xc0000005", self.problem([START, CRASH[0].split(", ")[0]]))

    def test_any_exit_code_but_0_fails(self):
        self.assertIn("0x00000001", self.problem([START], ["exit code 1 (0x00000001)"]))
        self.assertIn("0xc0000005", self.problem([START], ["exit code -1073741819 (0xC0000005)"]))

    def test_an_unknown_end_fails(self):
        self.assertIn("unknown", self.problem([START], ["exit code unknown: no ts2exit.txt (game started without game.ps1 start?)"]))

    def test_another_programs_log_or_none_fails(self):
        self.assertIn("not the standalone exe's", self.problem(["21:40:00.001 5464 of 5464 hooks installed"]))
        self.assertIn("not the standalone exe's", self.problem(None))

    def test_a_change_in_the_players_folder_is_said_beside_the_rest(self):
        changed = "failed: game.ps1 stop: Documents\\EA Games changed during the unmapped run (1 lines in x): => a.package|1|1"
        problem = self.problem([START, *CRASH], ["failed: until: 'x' not seen and the game has exited", changed, "exit code 4 (0x00000004)"])
        self.assertIn("a.package", problem)
        self.assertIn("executing image RVA 0xcf8960", problem)
        self.assertEqual(self.problem([START, MARK], stop_error="game.ps1 stop failed (1): x"), "game.ps1 stop failed (1): x")

    def test_hooks_are_not_asked_about(self):
        with tempfile.TemporaryDirectory() as folder:
            host = Path(folder) / "host.log"
            host.write_text(START + "\n", encoding="latin-1")
            self.assertIsNone(S.hook_problem(S.analyse(host, Path(folder) / "none.log")))


class Commands(unittest.TestCase):
    def smoke(self, *args):
        r = subprocess.run([sys.executable, "-I", str(SMOKE), *args], capture_output=True, text=True, errors="replace")
        return r.returncode, r.stdout + r.stderr

    def test_the_scenario_gets_unmapped(self):
        options = dict(visible=False, reset_userdata=True, baseline=None, seed=None, reference=False, draws=False)
        args = S.scenario_args(Namespace(**options, unmapped=True), "cas", 1, 2, Path("out"), None)
        self.assertEqual(args[args.index("-Instance") + 1], "2")
        self.assertIn("-Unmapped", args)
        self.assertIn("-Quiet", args)
        self.assertNotIn("-Unmapped", S.scenario_args(Namespace(**options, unmapped=False), "cas", 1, 2, Path("out"), None))

    def test_the_hosts_own_options_are_refused(self):
        for option in (["--reference"], ["--draws"], ["--seed", "1"], ["--seeds", "1,2"], ["--disable-hooks", "X"]):
            code, out = self.smoke("--unmapped", "--scenario", "cas", "--no-build", "--dry-run", *option)
            self.assertEqual(code, 2, out)
            self.assertIn(f"--unmapped has no {option[0]}", out)

    def test_a_dry_run_deploys_nothing(self):
        code, out = self.smoke("--unmapped", "--scenario", "cas", "--instances", "1", "--dry-run")
        self.assertEqual(code, 0, out)
        self.assertIn("would build boot_window_unmapped; nothing is deployed", out)
        self.assertIn("boot_window_unmapped.exe", out)
        self.assertIn("-nosound", out)


if __name__ == "__main__":
    unittest.main()
