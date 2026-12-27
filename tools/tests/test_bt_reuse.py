#!/usr/bin/env python3
"""Tests for tools/bt.py --job with a name used before: an old exit code is never given for a new run.

Run: tools/py -I tools/tests/test_bt_reuse.py
The detached runner is a fake that ends at once; no process is started.
"""
import io
import json
import os
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import bt  # noqa: E402

BUILD = ["cmake", "--build", "build"]


class Reuse(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.state = self.root / "build/bt"
        self.live = set()
        self.started = []
        self.next_exit = 0
        for name, value in (("ROOT", self.root), ("STATE", self.state), ("alive", lambda pid: int(pid) in self.live)):
            patch = mock.patch.object(bt, name, value)
            patch.start()
            self.addCleanup(patch.stop)

    def runner(self, command, **_):
        """Popen of the detached runner: what the state directory held when it started, then a finished run."""
        job = command[-1]
        state = json.loads((self.state / f"{job}.json").read_text())
        self.started.append((state["command"], "exit" in state, (self.state / f"{job}.log").exists()))
        if self.next_exit is not None:
            (self.state / f"{job}.log").write_text(f"run {len(self.started)}\n")
            (self.state / f"{job}.json").write_text(json.dumps({**state, "exit": self.next_exit, "end": state["start"]}))
        return mock.Mock(pid=10)

    def bt(self, *argv):
        out = io.StringIO()
        with mock.patch.object(sys, "argv", ["bt.py", *argv]), redirect_stdout(out), \
                mock.patch.object(bt.subprocess, "Popen", self.runner):
            code = bt.main()
        return code, out.getvalue()

    def test_the_same_command_again_runs_again(self):
        self.assertEqual(self.bt("--job", "b", "--", *BUILD)[0], 0)
        self.next_exit = 1  # the sources changed: the build now fails
        code, out = self.bt("--job", "b", "--", *BUILD)
        self.assertEqual((code, len(self.started)), (1, 2))
        self.assertIn("run 2", out)
        self.assertNotIn("run 1", out)

    def test_the_old_exit_code_and_log_are_gone_before_the_new_run(self):
        self.bt("--job", "b", "--", *BUILD)
        self.bt("--job", "b", "--", "other")
        self.assertEqual(self.started, [(BUILD, False, False), (["other"], False, False)])
        self.next_exit = None  # a runner that dies before it writes anything
        code, out = self.bt("--job", "b", "--", *BUILD)
        self.assertEqual(code, 1)
        self.assertIn("gone without an exit code", out)
        self.assertNotIn("run 2", out)

    def test_a_result_not_yet_given_is_given_once(self):
        self.next_exit, self.live = None, {10}
        self.assertEqual(self.bt("--job", "b", "--wait", "0", "--", *BUILD)[0], bt.STILL_RUNNING)
        path = self.state / "b.json"
        path.write_text(json.dumps({**json.loads(path.read_text()), "exit": 0, "end": 0}))  # it ends between the calls
        self.live = set()
        code, out = self.bt("--job", "b", "--", *BUILD)
        self.assertEqual((code, len(self.started)), (0, 1))
        self.assertIn("nothing started", out)
        self.next_exit = 1
        self.assertEqual((self.bt("--job", "b", "--", *BUILD)[0], len(self.started)), (1, 2))

    def test_the_name_alone_and_status_print_the_last_result(self):
        self.next_exit = 5
        self.bt("--job", "b", "--", *BUILD)
        self.assertEqual((self.bt("--job", "b")[0], self.bt("--job", "b", "--status")[0], len(self.started)), (5, 5, 1))

    def test_another_command_is_refused_while_the_job_runs(self):
        self.next_exit, self.live = None, {10}
        self.bt("--job", "b", "--wait", "0", "--", *BUILD)
        code, out = self.bt("--job", "b", "--wait", "0", "--", "other")
        self.assertEqual((code, len(self.started)), (3, 1))
        self.assertIn("running another command: cmake --build build", out)
        self.assertEqual(self.bt("--job", "b", "--wait", "0", "--", *BUILD)[0], bt.STILL_RUNNING)  # the same one waits


if __name__ == "__main__":
    unittest.main()
