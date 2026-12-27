#!/usr/bin/env python3
"""Tests for game.ps1 -Unmapped, scenario.ps1 -Unmapped and a smoke.py --unmapped batch over them: how a run of the standalone exe is started, watched, stopped and
cleared up. The game is never started: the scripts run in a made-up checkout in the temporary folder, whose
build\\Release\\boot_window_unmapped.exe is a stand-in compiled here that answers a few control commands.

Run: tools/py -I tools/tests/test_unmapped_scripts.py
"""
import contextlib
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import smoke  # noqa: E402

POWERSHELL = ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass"]

# Logs its command line and environment, then runs ts2control.txt: "quit [code]", "crash" (as RecordExit, then another code),
# anything else is logged as the real program's Run logs it.
STAND_IN = r"""
using System; using System.IO; using System.Text; using System.Threading;
static class Program {
    static string dir = AppDomain.CurrentDomain.BaseDirectory;
    static StreamWriter log;
    static void Say(string text) { log.WriteLine("12:00:00.000 control: " + text); }
    static int Main(string[] args) {
        if (Array.IndexOf(args, "-refuse") >= 0) { Console.Error.WriteLine("boot_window: refused: a test"); return 2; }
        log = new StreamWriter(new FileStream(dir + "ts2host.log", FileMode.Create, FileAccess.Write, FileShare.ReadWrite)) { AutoFlush = true };
        Say("boot_window, instance 7, without the game's image");
        Say("arguments " + string.Join(" ", args));
        foreach (string name in new[] { "TS2_BOOT_CONTROL", "TS2_UNBUILT", "TS2REIMPL_QUIET", "TS2_BOOT_STOP" })
            Say(name + "=" + Environment.GetEnvironmentVariable(name));
        // As if a file in the player's folder were gone since the start: stop compares with this listing.
        if (Environment.GetEnvironmentVariable("STAND_IN_CHANGES") != null)
            File.AppendAllText(dir + "ts2documents.txt", "C:\\made-up\\save.package|1|1\r\n");
        string ends = Environment.GetEnvironmentVariable("STAND_IN_ENDS");
        if (ends != null) return int.Parse(ends);
        for (int done = 0;; Thread.Sleep(30)) {
            string[] lines = { };
            try {
                using (var r = new StreamReader(new FileStream(dir + "ts2control.txt", FileMode.Open, FileAccess.Read, FileShare.ReadWrite)))
                    lines = r.ReadToEnd().Split(new[] { "\r\n" }, StringSplitOptions.RemoveEmptyEntries);
            } catch (IOException) { }
            for (; done < lines.Length; done++) {
                string[] words = lines[done].Split(' ');
                Say("frame 1: command \"" + lines[done] + "\"");
                if (words[0] == "quit") return End(0, 0);
                if (words[0] == "end") return End(int.Parse(words[1]), int.Parse(words[1]));
                if (words[0] == "crash-on-the-way-out") return End(0, unchecked((int)0xC0000005));
                if (words[0] == "whenwin") Say("press " + words[1] + ": cGZWinBtn id 1 ui 0,0-1,1 centre 0,0 button (1 match)");
                if (words[0] == "frameshot") Say("frameshot " + words[1] + ": 800x600 written (made up)");
            }
        }
    }
    static int End(int said, int code) {
        File.WriteAllText(dir + "ts2exit.txt", string.Format("exit code {0} (0x{0:X8})\r\n", said));
        return code;
    }
}
"""


class Scripts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True)
        cls.addClassCleanup(temp.cleanup)
        cls.root = Path(temp.name).resolve()
        for command in (["init", "-q"], ["-c", "user.name=test", "-c", "user.email=test@example.com", "commit", "-q", "--allow-empty", "-m", "test"]):
            subprocess.run(["git", "-C", str(cls.root), *command], check=True, capture_output=True)  # common.ps1 asks git for the checkout
        (cls.root / "tools").mkdir()
        for name in ("common.ps1", "game.ps1", "scenario.ps1"):
            shutil.copy2(TOOLS / name, cls.root / "tools" / name)
        (cls.root / "build/Release").mkdir(parents=True)
        cls.bin = cls.root / "local/game-7/EP9/TSBin"
        cls.bin.mkdir(parents=True)
        (cls.root / "local/game-1/EP9/TSBin").mkdir(parents=True)  # the batch's
        (cls.root / "tools/scenarios").mkdir()
        (cls.root / "tools/scenarios/left-running.txt").write_text("start\n")
        source = cls.root / "stand_in.cs"
        source.write_text(STAND_IN, encoding="utf-8")
        built = subprocess.run([*POWERSHELL, "-Command", f"Add-Type -Path '{source}' -OutputType ConsoleApplication "
                                f"-OutputAssembly '{cls.root / 'build/Release/boot_window_unmapped.exe'}'"], capture_output=True, text=True)
        if built.returncode:
            raise AssertionError(built.stdout + built.stderr)

    def tearDown(self):
        self.script("game.ps1", "stop", "-Instance", "7")

    def script(self, name, *args, **environment):
        # to files: a game that game.ps1 leaves running would hold a pipe open
        with tempfile.TemporaryFile("w+", errors="replace") as out:
            r = subprocess.run([*POWERSHELL, "-File", str(self.root / "tools" / name), *args], stdout=out, stderr=subprocess.STDOUT,
                               env={**os.environ, **environment}, timeout=120)
            out.seek(0)
            return r.returncode, out.read()

    def scenario(self, steps, *more, **environment):
        return self.script("scenario.ps1", steps, "-Unmapped", "-Instance", "7", *more, **environment)

    def log(self):
        return (self.bin / "ts2host.log").read_text()

    def exe_is_gone(self):
        self.assertFalse((self.bin / "boot_window_unmapped.exe").exists())
        self.assertFalse((self.bin / "ts2documents.txt").exists())
        self.assertFalse((self.bin / "ts2watching.txt").exists())

    def test_a_run_that_quits(self):
        code, out = self.scenario("start;press:a/b,20;click:10,20;type:Jh;key:0x1b;shot:x;until:command \"frameshot;quit:30;keep:done", "-Quiet")
        self.assertEqual(code, 0, out)
        self.assertIn("exit code 0 (0x00000000)", out)
        for line in ("TS2_BOOT_CONTROL=1", "TS2_UNBUILT=stop", "TS2REIMPL_QUIET=1", "TS2_BOOT_STOP=\n", "arguments -w -nosound -activeUserDataDir:",
                     'command "click 10 20"', 'command "type Jh"', 'command "key 27"'):
            self.assertIn(line, self.log())
        self.assertIn(str(self.root / "local" / "userdata-7"), self.log())
        self.exe_is_gone()
        manifest = json.loads(next((self.root / "local/saves").glob("*-done.run.json")).read_text(encoding="utf-8-sig"))
        self.assertTrue(manifest["unmapped"])
        self.assertEqual(manifest["exit"], "exit code 0 (0x00000000)")

    def test_the_callers_environment_is_not_the_runs(self):
        code, out = self.script("game.ps1", "start", "-Unmapped", "-Instance", "7", TS2_BOOT_STOP="Lot", TS2REIMPL_QUIET="1")
        self.assertEqual(code, 0, out)
        self.assertIn("TS2_BOOT_STOP=\n", self.log())
        self.assertIn("TS2REIMPL_QUIET=\n", self.log())

    def test_the_exit_code_is_the_processes(self):
        for command, line in (("end 3", "exit code 3 (0x00000003)"), ("crash-on-the-way-out", "exit code -1073741819 (0xC0000005)")):
            with self.subTest(command):
                code, out = self.scenario(f"start;ctl:{command};until:command \"{command};wait:2;log")
                self.assertIn(line, out)
                self.exe_is_gone()

    def test_an_end_right_after_the_start_has_its_code(self):
        code, out = self.scenario("start", "-Quiet", STAND_IN_ENDS="3")
        self.assertIn("exit code 3 (0x00000003)", out)
        self.exe_is_gone()

    def test_a_game_that_ends_fails_the_step_waiting_for_it(self):
        code, out = self.scenario("start;ctl:end 4;until:never logged,30")
        self.assertNotEqual(code, 0)
        self.assertIn("the game has exited", out)
        self.assertIn("exit code 4 (0x00000004)", out)
        self.exe_is_gone()

    def test_stop_and_status(self):
        code, out = self.scenario("start;stop")
        self.assertEqual(code, 0, out)
        self.assertIn("killed:", out)
        self.exe_is_gone()
        self.script("game.ps1", "start", "-Unmapped", "-Instance", "7")
        self.assertIn("boot_window_unmapped", self.script("game.ps1", "status", "-Instance", "7")[1])
        code, out = self.script("game.ps1", "start", "-Unmapped", "-Instance", "7")
        self.assertNotEqual(code, 0)
        self.assertIn("already running", out)

    def test_a_change_in_the_players_folder_fails(self):
        self.script("game.ps1", "start", "-Unmapped", "-Instance", "7")
        with open(self.bin / "ts2documents.txt", "a", encoding="utf-8") as listing:  # a file that is no longer there
            listing.write("C:\\made-up\\save.package|1|1\n")
        code, out = self.script("game.ps1", "stop", "-Instance", "7")
        self.assertNotEqual(code, 0)
        self.assertIn("changed during the unmapped run", " ".join(out.split()))
        self.exe_is_gone()

    def test_a_failed_scenario_reports_a_change_in_the_players_folder(self):
        """Whether the game ended by itself or still runs when a step fails: stop's finding is printed beside the step's."""
        for ends in ({"STAND_IN_ENDS": "4"}, {}):
            with self.subTest(ends):
                code, out = self.scenario("start;until:never logged,1", STAND_IN_CHANGES="1", **ends)
                self.assertNotEqual(code, 0)
                self.assertRegex(out, r"(?m)^failed: until: ")
                self.assertRegex(out, r"(?m)^failed: game\.ps1 stop: Documents\\EA Games changed .*made-up\\save\.package")
                kept = max((self.root / "local/saves").glob("*-failed.ts2documents-changed.txt"))
                self.assertIn("save.package", kept.read_text(encoding="utf-8-sig"))
                self.exe_is_gone()

    def batch(self, **environment):
        """smoke.py --unmapped in the made-up checkout, with a scenario that leaves the game to smoke.py's stop."""
        local, out = self.root / "local", io.StringIO()
        shutil.rmtree(local / "traces", ignore_errors=True)
        argv = ["smoke.py", "--unmapped", "--no-build", "--scenario", "left-running", "--batch", "test", "--min-free-gb", "0"]
        with mock.patch.multiple(smoke, ROOT=self.root, LOCAL=local, prune=lambda *_: None, game_running=lambda: False,
                                 UNMAPPED_EXE=self.root / "build/Release/boot_window_unmapped.exe"), \
                mock.patch.object(sys, "argv", argv), mock.patch.dict(os.environ, environment), contextlib.redirect_stdout(out):
            with self.assertRaises(SystemExit) as ended:
                smoke.main()
        result, = json.loads((local / "traces/test/summary.json").read_text(encoding="utf-8"))["results"]
        return ended.exception.code, result, out.getvalue(), (local / "traces/test/left-running-1.log").read_text(encoding="utf-8")

    def test_a_batch_fails_a_run_whose_stop_finds_a_change(self):
        code, result, out, log = self.batch(STAND_IN_CHANGES="1")
        self.assertEqual(result["exit"], 0, log)  # the scenario itself passed
        self.assertFalse(result["pass"], out)
        self.assertEqual(code, 1)
        self.assertIn("game.ps1 stop failed", result["failed"])
        self.assertIn("FAIL left-running-1", out)
        self.assertIn("changed during the unmapped run", " ".join(log.split()))

    def test_a_batch_passes_the_same_run_without_a_change(self):
        code, result, out, log = self.batch()
        self.assertTrue(result["pass"], out + log)
        self.assertEqual(code, 0)

    def test_an_old_listing_is_not_compared_with_a_later_run(self):
        old = self.bin / "ts2documents.txt"
        old.write_text("C:\\made-up\\save.package|1|1\n", encoding="utf-8")
        code, out = self.script("game.ps1", "start", "-Unmapped", "-Instance", "7")
        self.assertEqual(code, 0, out)
        self.assertIn("was never stopped", out)
        code, out = self.script("game.ps1", "stop", "-Instance", "7")
        self.assertEqual(code, 0, out)
        # A hosted start: the host's exe is missing here, so it fails, but only after it has dropped the listing.
        old.write_text("C:\\made-up\\save.package|1|1\n", encoding="utf-8")
        (self.bin / "ts2deploy.txt").write_text("commit test\n")
        self.addCleanup((self.bin / "ts2deploy.txt").unlink)
        self.addCleanup((self.bin / "steam_appid.txt").unlink, missing_ok=True)
        self.assertIn("was never stopped", self.script("game.ps1", "start", "-Instance", "7")[1])
        self.assertFalse(old.exists())

    def test_a_refusal_is_passed_on(self):
        code, out = self.script("game.ps1", "start", "-Unmapped", "-Instance", "7", "-GameArgs", "-w -refuse")
        self.assertNotEqual(code, 0)
        self.assertIn("boot_window: refused: a test", " ".join(out.split()))
        self.exe_is_gone()

    def test_instances_and_switches_refused(self):
        for more in (("-Instance", "0"), ("-Instance", "100"), (), ("-Instance", "7", "-Seed", "1"), ("-Instance", "7", "-Reference")):
            for script, first in (("game.ps1", "start"), ("scenario.ps1", "start;stop")):
                with self.subTest(script + " " + " ".join(more)):
                    code, out = self.script(script, first, "-Unmapped", *more)
                    self.assertNotEqual(code, 0)
                    self.assertIn("-Unmapped", out)
        self.assertFalse((self.root / "local/game").exists())

    def test_a_dry_run_changes_nothing(self):
        before = sorted(self.root.rglob("*"))
        for script, first in (("game.ps1", "start"), ("scenario.ps1", "start;quit")):
            code, out = self.script(script, first, "-Unmapped", "-Instance", "7", "-Quiet", "-DryRun")
            self.assertEqual(code, 0, out)
            self.assertIn("would start", out)
        self.assertEqual(before, sorted(self.root.rglob("*")))

    def test_instance_zero_never_uses_documents(self):
        """Instance 0 keeps user data under local\\userdata-0 and passes -activeUserDataDir even for hosted/-Original runs."""
        before = sorted(self.root.rglob("*"))
        expected_ud = str(self.root / "local" / "userdata-0")
        expected_all = str(self.root / "local" / "game" / "allusers")
        code, out = self.script("scenario.ps1", "start;quit", "-DryRun", "-ResetUserData")
        self.assertEqual(code, 0, out)
        self.assertIn(f"user data {expected_ud}", out)
        self.assertNotIn("EA Games", out)
        for extra in ((), ("-Original",)):
            code, out = self.script("game.ps1", "start", *extra, "-DryRun")
            self.assertEqual(code, 0, out)
            self.assertIn(f"-activeUserDataDir:{expected_ud}\\", out)
            self.assertIn(f"-activeAllUsersDataDir:{expected_all}\\", out)
            self.assertNotIn("EA Games", out)
        self.assertEqual(sorted(self.root.rglob("*")), before)


if __name__ == "__main__":
    unittest.main()
