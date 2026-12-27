#!/usr/bin/env python3
"""Test of the archived tools/archive/subsystem_progress.py snapshot (moved from tools/tests/test_status.py)."""
import io
import json
import os
import sys
import tarfile
import unittest
from unittest import mock

_ARCHIVE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(_ARCHIVE))  # tools/
sys.path.insert(0, _ARCHIVE)
import subsystem_progress as P  # noqa: E402


class ProgressPage(unittest.TestCase):
    """subsystem_progress.py's snapshot: the bands beside an unchanged verified series."""

    def test_snapshot(self):
        lines = [json.dumps(e) for e in ({"rva": "0x1", "status": "verified"},
                                         {"rva": "0x2", "status": "reimplemented", "absorbed_by": ["0x1"]},
                                         {"rva": "0x4", "status": "reimplemented"}, {"rva": "0x8", "status": "replaced"},
                                         {"rva": "0x10", "status": "trace-verified"}, {"rva": "0x20", "status": "mapped"},
                                         {"rva": "0x40", "status": "verified"})]     # 0x40: library, not in the universe
        tar = io.BytesIO()
        with tarfile.open(fileobj=tar, mode="w") as archive:
            data = "\n".join(lines).encode()
            info = tarfile.TarInfo("db/status/x.jsonl")
            info.size = len(data)
            archive.addfile(info, io.BytesIO(data))
        universe = {r: {"size": int(r, 16)} for r in ("0x1", "0x2", "0x4", "0x8", "0x10", "0x20")}
        subs = {r: {"subsystem": "a"} for r in universe}
        with mock.patch.object(P, "git", return_value=tar.getvalue()), mock.patch.object(P, "stamp", return_value="t"):
            got = P.snapshot("c", "d", universe, subs)
        self.assertEqual(got["verified"], {"a": 1})
        self.assertEqual(got["bands"], {"verified": 1, "absorbed": 2, "replaced": 8, "trace-verified": 16})
        self.assertEqual(got["no_decompile"], {"a": 27})


if __name__ == "__main__":
    unittest.main()
