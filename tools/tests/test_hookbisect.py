"""Tests for tools/hookbisect.py: the warning about COM factories, which our directors call without their hooks."""
import os
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import hookbisect as H  # noqa: E402


class FactoryWarning(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        (self.root / "src/hook/tables").mkdir(parents=True)
        (self.root / "src/rz").mkdir()
        (self.root / "src/rz/COMDirectorData.cpp").write_text(
            "    {kAddCls, 0x2073, 0x7000, OURS(cFoo::Create)},\n    {kAddCls, 0x2074, 0x7010, nullptr},\n", encoding="utf-8")
        (self.root / "src/hook/tables/cFoo.cpp").write_text(
            '    {"cFoo_Create", 0x7000, 5, 0x1, nullptr},\n    {"cBar_Create", 0x7010, 5, 0x1, nullptr},\n'
            '    {"cFoo_Run", 0x7020, 5, 0x1, nullptr},\n', encoding="utf-8")
        for name, value in (("ROOT", self.root), ("LOCAL", self.root / "local")):
            patch = mock.patch.object(H, name, value)
            patch.start()
            self.addCleanup(patch.stop)

    def test_only_wired_factories_among_the_suspects(self):
        warning = H.factory_warning({"cFoo_Create", "cBar_Create", "cFoo_Run"})
        self.assertIn("WARNING: 1 suspect hook(s)", warning)
        self.assertIn("cFoo_Create", warning)
        self.assertNotIn("cBar_Create", warning)
        self.assertEqual(H.factory_warning({"cBar_Create", "cFoo_Run"}), "")

    def test_a_dry_run_prints_it(self):
        out = StringIO()
        with mock.patch.object(sys, "argv", ["hookbisect.py", "--scenario", "smoke", "--dry-run"]), redirect_stdout(out):
            try:
                H.main()
            except SystemExit:
                pass
        self.assertIn("1 suspect hook(s) are COM factories", out.getvalue())


if __name__ == "__main__":
    unittest.main()
