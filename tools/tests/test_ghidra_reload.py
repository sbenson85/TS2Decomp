#!/usr/bin/env python3
"""Offline tests for `tools/ghidra.py reload` (no server, no Ghidra): the start ledger and the reload request are
serialised with annotate (the annotate lock), carry the mirror's version as base_version, and are derived again when the
server reports the ledger moved on (an annotate committed in between).

  tools/py -I -m unittest tools/tests/test_ghidra_reload.py
"""
import json
import sys
import tempfile
import types
import unittest
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import ghidra as client  # noqa: E402

STALE = RuntimeError("the ledger changed since you read it (version 8, you had 7); run the command again")


class Base(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        d = Path(self.tmp.name)
        (d / "ann").mkdir()
        for name, value in (("DIR", d), ("ANN", d / "ann")):
            p = mock.patch.object(client, name, value)
            p.start()
            self.addCleanup(p.stop)
        self.dir = d

    def tearDown(self):
        self.tmp.cleanup()

    def mirror(self, version):
        (self.dir / "ann" / "ledger.json").write_text(json.dumps({"version": version, "files": {}}), encoding="utf-8")


class StartLedger(Base):
    def patched(self):
        led = client.ledger
        return mock.patch.multiple(led, read_db=mock.DEFAULT, pending=mock.DEFAULT, migrate_ops=mock.DEFAULT,
                                   ops=mock.DEFAULT, replay=mock.DEFAULT)

    def test_returns_live_mirror_version(self):
        self.mirror(7)
        with self.patched() as m:
            m["read_db"].return_value = {}
            m["pending"].return_value = []
            base = client.start_ledger(self.dir / "ledger-start.json")
        self.assertEqual(base, 7)
        self.assertEqual(json.loads((self.dir / "ledger-start.json").read_text(encoding="utf-8"))["version"], 8)

    def test_no_live_mirror_gives_none(self):
        # A start ledger left by an earlier start is not the server's live ledger: no base version to check against.
        (self.dir / "ledger-start.json").write_text(json.dumps({"version": 3, "files": {}}), encoding="utf-8")
        with self.patched() as m:
            m["read_db"].return_value = {}
            m["pending"].return_value = []
            self.assertIsNone(client.start_ledger(self.dir / "ledger-start.json"))


class Reload(Base):
    def run_reload(self, replies, force=True):
        """replies: what successive /reload requests do (an exception to raise or a reply). Returns (rc, bodies, lock_seen)."""
        bodies, lock_seen = [], []
        versions = iter(range(7, 100))

        def request(path, body=None, timeout=3600):
            self.assertEqual(path, "/reload")
            bodies.append(dict(body))
            lock_seen.append((self.dir / "annotate.lock").exists())
            r = replies.pop(0)
            if isinstance(r, Exception):
                raise r
            return r

        def start_ledger(path):
            self.assertTrue((self.dir / "annotate.lock").exists(), "the mirror is read under the annotate lock")
            return next(versions)

        with mock.patch.multiple(client, request=request, start_ledger=start_ledger, make_facts=lambda led, f: "",
                                 summary_line=lambda t: "facts", facts_key=lambda f: "k", manifest_keys=lambda: ["k"],
                                 write_manifest=lambda keys: None):
            rc = client.cmd_reload(types.SimpleNamespace(facts=None, force=force))
        return rc, bodies, lock_seen

    def test_passes_base_version_under_lock(self):
        rc, bodies, lock_seen = self.run_reload([{"log": "", "ms": 1000}])
        self.assertEqual(rc, 0)
        self.assertEqual(bodies[0]["base_version"], 7)
        self.assertEqual(lock_seen, [True])
        self.assertFalse((self.dir / "annotate.lock").exists(), "the lock is released afterwards")

    def test_rederives_when_ledger_moved(self):
        # An annotate committed between reading the mirror and the rebuild: the server refuses; the next try reads the
        # newer mirror instead of overwriting the newer ledger with the old one.
        rc, bodies, _ = self.run_reload([STALE, {"log": "", "ms": 1000}])
        self.assertEqual(rc, 0)
        self.assertEqual([b["base_version"] for b in bodies], [7, 8])

    def test_gives_up_after_tries(self):
        with self.assertRaises(RuntimeError):
            self.run_reload([STALE] * client.RELOAD_TRIES)
        self.assertFalse((self.dir / "annotate.lock").exists())

    def test_other_errors_not_retried(self):
        with self.assertRaises(RuntimeError):
            self.run_reload([RuntimeError("ApplyDb failed"), {"log": "", "ms": 1}])

    def test_cached_facts_skip_request(self):
        rc, bodies, _ = self.run_reload([], force=False)
        self.assertEqual(rc, 0)
        self.assertEqual(bodies, [])


if __name__ == "__main__":
    unittest.main()
