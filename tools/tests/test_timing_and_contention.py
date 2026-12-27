#!/usr/bin/env python3
"""Tests for difftest timing isolation, validate.sh LF/marker hygiene, and common.ps1 contention helpers.

Run: tools/py -I tools/tests/test_timing_and_contention.py
"""
import datetime
import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


class ValidateShHygiene(unittest.TestCase):
    @unittest.skipUnless(os.path.exists(ROOT / "tools" / "validate.sh"), "tools/validate.sh is not in this tree")
    def test_validate_sh_has_lf_only_and_contention_marker_and_times_snapshot(self):
        data = (ROOT / "tools" / "validate.sh").read_bytes()
        self.assertNotIn(b"\r", data, "tools/validate.sh must use LF line endings only (0 CRLF)")
        text = data.decode("utf-8")
        self.assertIn("validation-difftest.active", text)
        self.assertIn("write_vd_marker", text)
        self.assertIn("clear_vd_marker", text)
        self.assertIn("trap 'exit 130' INT", text)
        self.assertIn("trap 'exit 143' TERM", text)
        self.assertIn('cp "$LOCAL/difftest-times.txt" "$RUN/difftest-times.txt"', text)
        # Preserve existing smoke reservation and release logic.
        self.assertIn('"$VLOCK/heavy"', text)


class DifftestPs1AndShards(unittest.TestCase):
    def test_difftest_ps1_gates_write_times_to_unfiltered_release(self):
        text = (ROOT / "tools" / "difftest.ps1").read_text(encoding="utf-8")
        self.assertIn("(-not $filterText) -and ($Config -eq 'Release')", text)
        self.assertIn("TS2_DIFFTEST_WRITE_TIMES", text)
        self.assertIn("difftest-times-$PID.read.txt", text)
        # Full-suite lease remains intact.
        self.assertIn("Acquire-FullSuiteLease", text)

    def test_shards_h_gates_write_times(self):
        text = (ROOT / "harness" / "shards.h").read_text(encoding="utf-8")
        self.assertIn("ShouldWriteTimes", text)
        self.assertIn("TS2_DIFFTEST_WRITE_TIMES", text)
        self.assertIn("selectedCount == totalCount", text)
        self.assertIn("!died && failed == 0", text)


class CommonPs1Helpers(unittest.TestCase):
    def _ps(self, script):
        r = subprocess.run(["powershell", "-NoProfile", "-Command", script],
                           cwd=ROOT, capture_output=True, text=True, timeout=30)
        self.assertEqual(r.returncode, 0, f"stderr:\n{r.stderr}\nstdout:\n{r.stdout}")
        return r.stdout.strip()

    def test_get_validation_difftest_marker_live_dead_expired(self):
        with tempfile.TemporaryDirectory() as temp:
            local_dir = Path(temp)
            marker = local_dir / "locks" / "validation-difftest.active"
            marker.parent.mkdir(parents=True)
            now_iso = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
            old_iso = "2020-01-01T00:00:00Z"

            # Absent -> null
            out = self._ps(
                f". .\\tools\\common.ps1; "
                f"$m = Get-ValidationDifftestMarker -LocalDir '{local_dir}'; "
                f"if ($null -eq $m) {{ 'NULL' }} else {{ $m.Pid }}"
            )
            self.assertEqual(out, "NULL")

            # Live PID ($PID) and fresh timestamp -> active
            out = self._ps(
                f". .\\tools\\common.ps1; "
                f"Set-Content -LiteralPath '{marker}' -Value \"pid=$PID`nstarted={now_iso}`nrun=x\"; "
                f"$m = Get-ValidationDifftestMarker -LocalDir '{local_dir}'; "
                f"if ($m) {{ 'LIVE:' + $m.Pid }} else {{ 'NULL' }}"
            )
            self.assertTrue(out.startswith("LIVE:"), out)

            # Dead PID -> null
            marker.write_text(f"pid=999999\nstarted={now_iso}\nrun=x\n", encoding="utf-8")
            out = self._ps(
                f". .\\tools\\common.ps1; "
                f"$m = Get-ValidationDifftestMarker -LocalDir '{local_dir}'; "
                f"if ($null -eq $m) {{ 'NULL' }} else {{ 'LIVE' }}"
            )
            self.assertEqual(out, "NULL")

            # Live PID but expired timestamp -> null
            out = self._ps(
                f". .\\tools\\common.ps1; "
                f"Set-Content -LiteralPath '{marker}' -Value \"pid=$PID`nstarted={old_iso}`nrun=x\"; "
                f"$m = Get-ValidationDifftestMarker -LocalDir '{local_dir}'; "
                f"if ($null -eq $m) {{ 'NULL' }} else {{ 'LIVE' }}"
            )
            self.assertEqual(out, "NULL")

            # Missing started with live PID -> active; non-numeric PID -> null
            out = self._ps(
                f". .\\tools\\common.ps1; "
                f"Set-Content -LiteralPath '{marker}' -Value \"pid=$PID`nrun=x\"; "
                f"$m = Get-ValidationDifftestMarker -LocalDir '{local_dir}'; "
                f"if ($m) {{ 'LIVE' }} else {{ 'NULL' }}"
            )
            self.assertEqual(out, "LIVE")
            marker.write_text("pid=abc\nrun=x\n", encoding="utf-8")
            out = self._ps(
                f". .\\tools\\common.ps1; "
                f"$m = Get-ValidationDifftestMarker -LocalDir '{local_dir}'; "
                f"if ($null -eq $m) {{ 'NULL' }} else {{ 'LIVE' }}"
            )
            self.assertEqual(out, "NULL")

    def test_get_worktree_ninja_jobs_caps(self):
        out = self._ps(
            ". .\\tools\\common.ps1; "
            "@{"
            "  normal = (Get-WorktreeNinjaJobs -HeavyActive $false -ValidationDifftestActive $false -Cores 16 -FreeCommitMB 16384);"
            "  lowmem = (Get-WorktreeNinjaJobs -HeavyActive $false -ValidationDifftestActive $false -Cores 16 -FreeCommitMB 4096);"
            "  vd     = (Get-WorktreeNinjaJobs -HeavyActive $false -ValidationDifftestActive $true  -Cores 16 -FreeCommitMB 16384);"
            "  vdfree = (Get-WorktreeNinjaJobs -HeavyActive $false -ValidationDifftestActive $true  -Cores 16 -FreeCommitMB 20481);"
            "  vdedge = (Get-WorktreeNinjaJobs -HeavyActive $false -ValidationDifftestActive $true  -Cores 16 -FreeCommitMB 20480);"
            "  hvfree = (Get-WorktreeNinjaJobs -HeavyActive $true  -ValidationDifftestActive $true  -Cores 16 -FreeCommitMB 65536);"
            "  heavy  = (Get-WorktreeNinjaJobs -HeavyActive $true  -ValidationDifftestActive $false -Cores 16 -FreeCommitMB 16384);"
            "  both   = (Get-WorktreeNinjaJobs -HeavyActive $true  -ValidationDifftestActive $true  -Cores 16 -FreeCommitMB 4096);"
            "} | ConvertTo-Json -Compress"
        )
        got = json.loads(out)
        self.assertEqual(got, {"normal": 6, "lowmem": 4, "vd": 2, "vdfree": 4, "vdedge": 2,
                               "hvfree": 2, "heavy": 2, "both": 2})

    def test_unreadable_free_commit_keeps_the_validation_cap(self):
        out = self._ps(
            ". .\\tools\\common.ps1; function Get-CimInstance { throw 'no CIM' }; "
            "\"$(Get-WorktreeNinjaJobs -ValidationDifftestActive $true -Cores 32) $(Get-WorktreeNinjaJobs -Cores 32)\"")
        self.assertEqual(out, "2 12")

    def test_common_ps1_parses(self):
        out = self._ps(
            "$errs = $null; [void][System.Management.Automation.Language.Parser]::ParseFile("
            "(Resolve-Path .\\tools\\common.ps1), [ref]$null, [ref]$errs); \"$($errs.Count) $($errs -join '; ')\"")
        self.assertEqual(out, "0")


if __name__ == "__main__":
    unittest.main()
