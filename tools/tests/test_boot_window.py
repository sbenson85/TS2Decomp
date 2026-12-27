#!/usr/bin/env python3
"""Tests for boot_window's sandbox (standalone/boot_window.cpp): it must refuse to start the game anywhere but in an instance
under a local\\ folder, with both data folders inside it. The exe runs from a made-up local\\game-7 in the temporary folder,
always with TS2_BOOT_STOP=Sandbox, which ends it after the checks: no test here can start the game. Skipped while
build/Release/boot_window.exe isn't built (Invoke-Build boot_window).

Run: tools/py -I tools/tests/test_boot_window.py
"""
import os
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

EXE = Path(__file__).resolve().parents[2] / "build/Release/boot_window.exe"
PLAYERS_EXE = EXE.with_name("TS2Decomp.exe")
WINDOWS_GUI = 2
REFUSED = 2
OUTSIDE = "not in a userdata-N or game-N folder"


def run(exe, *arguments, stop="Sandbox", **environment):
    result = subprocess.run([str(exe), *arguments], env={**os.environ, "TS2_BOOT_STOP": stop, **environment}, capture_output=True, text=True,
                            errors="replace", timeout=60)
    return result.returncode, result.stdout + result.stderr


@unittest.skipUnless(PLAYERS_EXE.exists(), "TS2Decomp.exe is not built")
class PlayersProgram(unittest.TestCase):
    """standalone/ts2decomp.cpp has no sandbox, so it is never run here: only its header is read."""

    def test_no_console(self):
        image = PLAYERS_EXE.read_bytes()
        pe = struct.unpack_from("<I", image, 0x3C)[0]
        self.assertEqual(struct.unpack_from("<H", image, pe + 24 + 68)[0], WINDOWS_GUI)  # OptionalHeader.Subsystem


@unittest.skipUnless(EXE.exists(), "boot_window.exe is not built")
class Sandbox(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.root = Path(temp.name).resolve()
        cls.local = cls.root / "local"
        cls.exe = cls.place("local/game-7/EP9/TSBin")

    @classmethod
    def place(cls, folder):
        """A copy of the exe in a folder of the made-up checkout."""
        exe = cls.root / folder / "boot_window.exe"
        exe.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(EXE, exe)
        return exe

    def go(self, user=None, all_users=None, *more, exe=None, **environment):
        return run(exe or self.exe, "-w", "-nosound", f"-activeUserDataDir:{user or self.local / 'userdata-7'}",
                   f"-activeAllUsersDataDir:{all_users or self.local / 'game-7/allusers'}", *more, **environment)

    def accepts(self, result):
        self.assertEqual(result[0], 0, result[1])
        self.assertIn("the sandbox checks pass", result[1])

    def refuses(self, result, *reasons):
        code, out = result
        self.assertEqual(code, REFUSED, out)
        self.assertEqual(out.count("refused:"), len(reasons), out)
        for reason in reasons:
            self.assertIn(reason, out)

    def test_the_right_place(self):
        self.accepts(self.go())
        self.accepts(self.go(str(self.local).upper() + "/USERDATA-7"))  # as the file system: any case, either slash
        self.accepts(self.go(None, None, "-logDir:" + str(self.local / "userdata-7/Logs")))

    def test_the_exe_elsewhere(self):
        for folder in ("local/game/EP9/TSBin", "local/game-x/EP9/TSBin", "local/game-7/EP8/TSBin", "other/game-7/EP9/TSBin"):
            with self.subTest(folder):
                self.refuses(self.go(exe=self.place(folder)), "the program is not in local")

    def test_missing_arguments(self):
        missing = "-activeUserDataDir:<folder> is missing", "-activeAllUsersDataDir:<folder> is missing"
        self.refuses(run(EXE), "the program is not in local", *missing)
        self.refuses(run(self.exe), *missing)
        self.refuses(run(self.exe, "-activeUserDataDir:", f"-activeAllUsersDataDir:{self.local / 'game-7/allusers'}"),
                     missing[0], "not a full path")

    def test_folders_outside(self):
        for folder in (self.root / "elsewhere", self.local, self.local / "userdata-backup", self.local / "userdata-7x",
                       self.root / "local-2/userdata-7", self.local / "userdata-7" / os.pardir / os.pardir / "elsewhere"):
            with self.subTest(str(folder)):
                self.refuses(self.go(folder), "-activeuserdatadir: " + OUTSIDE)
                self.refuses(self.go(None, folder), "-activeallusersdatadir: " + OUTSIDE)

    def test_not_a_full_path(self):
        for folder in ("userdata-7", "\\userdata-7", "C:userdata-7"):
            with self.subTest(folder):
                self.refuses(self.go(folder), "not a full path")

    def test_the_players_folder(self):
        documents = subprocess.run(["powershell", "-NoProfile", "-Command", "[Environment]::GetFolderPath('MyDocuments')"],
                                   capture_output=True, text=True).stdout.strip()
        self.refuses(self.go(documents + "\\EA Games\\The Sims 2 Legacy"), "the player's own Documents\\EA Games", OUTSIDE)

    def test_a_link_out(self):
        outside, link = self.root / "outside", self.local / "userdata-8"
        outside.mkdir()
        made = subprocess.run(["cmd", "/c", "mklink", "/J", str(link), str(outside)], capture_output=True)
        self.assertEqual(made.returncode, 0)
        self.addCleanup(link.rmdir)  # the link, not what it leads to
        self.refuses(self.go(link), OUTSIDE)

    def test_other_switches(self):
        self.refuses(self.go(None, None, "-userDataMode:develop"), "-userDataMode")
        self.refuses(self.go(None, None, "\\userDataMode:develop"), "-userDataMode")
        self.refuses(self.go(None, None, f"/LOGDIR:{self.root / 'logs'}"), "-logdir: " + OUTSIDE)
        self.refuses(self.go(None, None, f"\\LOGDIR:{self.root / 'logs'}"), "-logdir: " + OUTSIDE)
        # Every use of a switch, not only the first, which is the game's — including '\' prefix.
        self.refuses(self.go(None, None, f"-activeUserDataDir:{self.root}"), "-activeuserdatadir: " + OUTSIDE)
        self.refuses(
            run(self.exe, "-w", "-nosound", f"\\activeUserDataDir:{self.root}",
                f"-activeAllUsersDataDir:{self.local / 'game-7/allusers'}"),
            "-activeuserdatadir: " + OUTSIDE,
        )

    def test_scripted_control_writes_only_after_the_checks(self):
        """TS2_BOOT_CONTROL=1 (standalone/boot_control.h): a refused start leaves no file."""
        exe = self.place("local/game-8/EP9/TSBin")
        self.refuses(self.go(self.root / "elsewhere", exe=exe, TS2_BOOT_CONTROL="1"), OUTSIDE)
        self.assertEqual([f.name for f in exe.parent.iterdir()], [exe.name])

    def test_scripted_control_takes_the_log_over(self):
        exe = self.place("local/game-9/EP9/TSBin")
        control, log, ended = (exe.parent / f"ts2{name}" for name in ("control.txt", "host.log", "exit.txt"))
        control.write_text("mark an-earlier-run\n")
        os.utime(control, (1e9, 1e9))
        log.write_text("an earlier run's\n")
        code, out = self.go(exe=exe, TS2_BOOT_CONTROL="1")
        self.assertEqual((code, out), (0, ""))  # everything it prints is in the log
        lines = log.read_text().splitlines()
        self.assertRegex(lines[0], r"^\d\d:\d\d:\d\d\.\d{3} control: boot_window, instance 9, without the game's image$")
        self.assertEqual(lines[1:], ["boot_window: the sandbox checks pass"])
        self.assertEqual(ended.read_text(), "exit code 0 (0x00000000)\n")
        self.assertFalse(control.exists())
        # Commands written since the start was asked for are kept: here the file is newer than the process.
        control.write_text("mark this-run\n")
        os.utime(control, (2e9, 2e9))
        self.go(exe=exe, TS2_BOOT_CONTROL="1")
        self.assertTrue(control.exists())

    def test_an_unknown_state(self):
        code, out = run(self.exe, f"-activeUserDataDir:{self.local / 'userdata-7'}",
                        f"-activeAllUsersDataDir:{self.local / 'game-7/allusers'}", stop="OpenWindwo")
        self.assertEqual(code, REFUSED, out)
        self.assertIn("OpenWindwo is no state", out)
        self.assertIn(" OpenWindow ", out)
        self.assertIn(" Neighborhood ", out)
        self.assertIn(" Lot", out)


if __name__ == "__main__":
    unittest.main()
