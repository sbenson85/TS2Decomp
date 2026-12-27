#!/usr/bin/env python3
"""Tests for tools/dashboard.py's metric_version: recorded rows, the chart's discontinuity and the daily-rate guard.
The rest of the dashboard's tests are tools/tests/test_dashboard_report.py.

Run: tools/py -I tools/tests/test_dashboard.py
"""
import json
import os
import sys
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import dashboard as d  # noqa: E402
import tsdb  # noqa: E402


def row(day, fc, version=None, verified=None):
    r = {"ts": "2026-12-%02dT00:00:00Z" % day, "sha": "%040d" % day, "ea_total_bytes": 1000000,
         "file_clean_bytes": fc, "dirty_file_bytes": fc, "verified_bytes": verified or fc + 2048}
    if version and version >= 3:
        r["clean_image_free_bytes"] = fc // 2
    if version:
        r["metric_version"] = version
    return r


class Version(unittest.TestCase):
    def snapshot(self, status):
        with mock.patch.object(d, "run_tool", return_value=(0, status)), \
                mock.patch.object(d, "git", return_value="2026-12-16T00:00:00Z\nsubject"):
            return d.collect_snapshot(Path("."), "abc", with_subsystems=False)

    def test_recorded_rows_carry_status_convention(self):
        new = json.dumps({"metric_version": tsdb.METRIC_VERSION, "verified_bytes": 4})
        self.assertEqual(self.snapshot(new)["metric_version"], tsdb.METRIC_VERSION)
        self.assertEqual(self.snapshot(json.dumps({"verified_bytes": 4}))["metric_version"], 1)

    def test_rates_never_subtract_across_byte_conventions(self):
        rows = [row(1, 300 * 1024), row(8, 320 * 1024), row(9, 100 * 1024, 2)]
        for key in d.VERSIONED_KEYS:
            self.assertEqual(d.daily_rates(rows, key), [])
            self.assertEqual(d.no_rate_note(rows, key), "n/a: not enough metric v2 snapshots yet")
        # verified kept its convention, so it still has a rate
        self.assertTrue(d.daily_rates(rows, "verified_bytes"))
        self.assertEqual(d.no_rate_note(rows, "verified_bytes"), "")
        self.assertIn("n/a: not enough metric v2 snapshots yet", d.kpi_cards(rows[-1], rows))

    def test_v2_and_v3_share_the_byte_convention(self):
        rows = [row(1, 300 * 1024, 2), row(8, 320 * 1024, 2), row(9, 330 * 1024, 3)]
        for key in d.VERSIONED_KEYS:
            self.assertEqual([r["label"] for r in d.daily_rates(rows, key)], ["24h", "8.0d"])
        chart = d.svg_chart(rows, d.SERIES)
        self.assertNotIn('class="vmark"', chart)
        self.assertEqual(chart.count('<polyline class="line s3"'), 1)
        self.assertNotIn('<polyline class="line s4"', chart)  # clean & image-free starts at v3
        self.assertEqual(d.daily_rates(rows, "clean_image_free_bytes"), [])

    def test_partial_window_within_the_new_version(self):
        rows = [row(1, 300 * 1024), row(8, 100 * 1024, 2), row(10, 104 * 1024, 3)]
        self.assertEqual([(r["label"], r["kb"]) for r in d.daily_rates(rows, "file_clean_bytes")], [("2.0d", 2.0)])

    def test_chart_marks_and_breaks_at_the_change(self):
        rows = [row(1, 300), row(2, 310), row(3, 100, 2), row(4, 110, 3)]
        chart = d.svg_chart(rows, d.SERIES)
        self.assertEqual(chart.count('class="vmark"'), 1)
        self.assertIn("metric v2", chart)
        self.assertEqual(chart.count('<polyline class="line s3"'), 2)
        self.assertEqual(chart.count('<polyline class="line s2"'), 1)  # verified is continuous
        self.assertNotIn('class="vmark"', d.svg_chart(rows[2:], d.SERIES))


if __name__ == "__main__":
    unittest.main()
