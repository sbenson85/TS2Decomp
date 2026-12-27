#!/usr/bin/env python3
"""Tests for tools/dashboard.py: output parsers, the history ledger, the Markdown renderer, the SVG chart, WSL path
conversion, daily rates, top cards, the per-subsystem chart, backfill target picking, the upload dry run, the --json readers and the code map. Synthetic text only: no game data, no network.

Run: tools/py -I tools/tests/test_dashboard_report.py
(The metric_version tests are tools/tests/test_dashboard.py.)
"""
import contextlib
import datetime as dt
import io
import json
import os
import re
import struct
import sys
import zlib
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import dashboard as d  # noqa: E402

STATUS = """file                                mapped reimplemented      replaced trace-verified      verified
total                                   82            50             4             1         26591
bytes of code                        11268         14530          2400         15794       5880998

game code (excluding library): 11,349,714 bytes in 59,711 functions
  of which third-party code (x): 346,605 bytes; EA's own code: 11,003,109 bytes, verified 5,745,274 (52.22%)
  no longer needs decompiling (decompilation work remaining): 6,014,597 bytes of EA's own 11,003,109 (54.66%): verified
  verified, no known original calls (none declared): 5,426,361 bytes (25,936 functions)
  classes with every virtual done: 899 of 3,065 with game code in their vtables
"""

def report(**kw):
    """A minimal `imagefree.py --json` report."""
    r = {"%s_%s" % (n, u): 0 for n in d.IMAGEFREE_FIGURES for u in ("bytes", "fns")}
    r["metric_version"] = d.tsdb.METRIC_VERSION
    r["verified_bytes"] = 0
    r["provenance"] = {"stale": False, "owned_statics": True, "newer_sources": []}
    r.update(kw)
    return r


SUBSYSTEMS = """non-library functions: 59711, 11433367 bytes
subsystem         funcs     bytes     % verified B evidence B inferred B +guessed B
framework-gz       3121    453115   4.0     431358     442622      10493      30570
world-lot          4064   1139339  10.0    1092304    1102733      36606      98765
"""


class Parsers(unittest.TestCase):
    def test_status(self):
        r = d.parse_status_metrics(STATUS)
        self.assertEqual(r["ea_total_bytes"], 11003109)
        self.assertEqual(r["verified_bytes"], 5745274)
        self.assertEqual(r["verified_fns"], 26591)
        self.assertEqual(r["accounted_bytes"], 6014597)
        self.assertEqual((r["no_orig_bytes"], r["no_orig_fns"]), (5426361, 25936))
        self.assertEqual((r["classes_done"], r["classes_total"]), (899, 3065))

    def test_status_garbage_is_all_none(self):
        self.assertTrue(all(v is None for v in d.parse_status_metrics("nonsense").values()))

    def test_subsystems(self):
        s = d.parse_subsystems(SUBSYSTEMS)
        self.assertEqual(s, {"framework-gz": {"total_bytes": 453115, "verified_bytes": 431358},
                             "world-lot": {"total_bytes": 1139339, "verified_bytes": 1092304}})

    def test_subsystem_figures(self):
        subs = {"x": {"total_bytes": 9, "verified_bytes": 5}, "y": {"total_bytes": 4, "verified_bytes": 1},
                "z": {"total_bytes": 3, "verified_bytes": 0}}
        d.add_subsystem_figures(subs, {"subsystem_totals": {"x": 8, "y": 4},
                                       "subsystems": {"x": {"verified_bytes": 5, "file_clean_bytes": 4,
                                                            "clean_image_free_bytes": 2}}})
        self.assertEqual(subs["x"], {"total_bytes": 9, "verified_bytes": 5, "ea_total_bytes": 8,
                                     "ea_verified_bytes": 5, "file_clean_bytes": 4, "clean_image_free_bytes": 2})
        self.assertEqual(subs["y"]["clean_image_free_bytes"], 0)  # nothing verified: a measured zero
        self.assertNotIn("ea_total_bytes", subs["z"])

    def test_noimage_counts(self):
        with tempfile.TemporaryDirectory() as t:
            p = Path(t) / "g.json"
            p.write_text(json.dumps({"_about": "x", "a": {"refs": 0, "trap": False}, "b": {"refs": 3, "trap": False},
                                     "c": {"refs": 0, "trap": True}}))
            self.assertEqual(d.noimage_counts(p), (3, 1))
            self.assertEqual(d.noimage_counts(Path(t) / "missing.json"), (None, None))

    def test_utc_iso(self):
        self.assertEqual(d.utc_iso("2026-12-16T04:17:42+02:00"), "2026-12-16T02:17:42Z")
        self.assertEqual(d.utc_iso("2026-12-16T02:17:42Z"), "2026-12-16T02:17:42Z")


class Json(unittest.TestCase):
    def test_backfill_of_a_commit_without_json(self):
        calls = []

        def run_tool(root, name, *args):
            calls.append((name,) + args)
            return (2, "usage: status.py") if "--json" in args else (0, STATUS)

        git = lambda root, *args: "2026-01-01T00:00:00+00:00\nsubject"
        with mock.patch.object(d, "git", git), mock.patch.object(d, "run_tool", run_tool), \
                mock.patch.object(d, "read_status_metrics") as read:
            read.side_effect = RuntimeError("stop")
            with self.assertRaisesRegex(RuntimeError, "stop"):
                d.collect_snapshot(Path("."), "0" * 40, "")
        read.assert_called_once_with(STATUS)
        self.assertIn(("status.py", "--metrics"), calls)

    def test_status_json(self):
        r = d.read_status_metrics(json.dumps({"ea_total_bytes": 10, "verified_bytes": 4, "verified_fns": 2,
                                              "accounted_bytes": 5, "classes_done": 1, "classes_total": 3}))
        self.assertEqual((r["ea_total_bytes"], r["verified_bytes"], r["verified_fns"], r["accounted_bytes"]),
                         (10, 4, 2, 5))
        self.assertEqual((r["classes_done"], r["classes_total"], r["no_orig_bytes"]), (1, 3, None))
        self.assertEqual(set(r), set(d.parse_status_metrics("")))

    def test_status_text_of_an_older_commit(self):
        self.assertEqual(d.read_status_metrics(STATUS), d.parse_status_metrics(STATUS))

    def test_snapshot_of_an_older_commit_has_no_imagefree_figures(self):
        def tool(_root, script, *args):
            self.assertNotEqual(script, "imagefree.py")  # its objects are not this commit's
            return (2, "") if "--json" in args else (0, STATUS)

        with mock.patch.object(d, "run_tool", tool), \
                mock.patch.object(d, "git", return_value="2026-12-16T00:00:00Z\nsubject"):
            row = d.collect_snapshot(Path("."), "abc", with_subsystems=False)
        self.assertEqual((row["verified_bytes"], row["metric_version"]), (5745274, 1))
        self.assertNotIn("clean_image_free_bytes", row)

    def test_snapshot_with_a_report(self):
        status = json.dumps({"metric_version": 3, "verified_bytes": 4})
        r = report(clean_image_free_bytes=2, file_clean_bytes=3, unknown_markers=5,
                   link_blockers=[{"ref": "g", "rva": "0x1", "any": 2, "only": 1, "kind": "data"}] * 20)
        with mock.patch.object(d, "run_tool", return_value=(0, status)), \
                mock.patch.object(d, "git", return_value="2026-12-16T00:00:00Z\nsubject"):
            row = d.collect_snapshot(Path("."), "abc", with_subsystems=False, report=r)
        self.assertEqual((row["metric_version"], row["clean_image_free_bytes"], row["file_clean_bytes"],
                          row["unknown_markers"]), (3, 2, 3, 5))
        self.assertEqual(len(row["link_blockers"]), d.LEDGER_BLOCKERS)
        self.assertNotIn("kind", row["link_blockers"][0])
        self.assertNotIn("imagefree_stale", row)

    def test_run_imagefree_failures(self):
        for out in ((1, ""), (0, "not json"), (0, "{}")):
            with mock.patch.object(d, "run_tool", return_value=out):
                self.assertIsNone(d.run_imagefree(Path(".")))
        with mock.patch.object(d, "run_tool", return_value=(0, json.dumps(report()))):
            self.assertEqual(d.run_imagefree(Path("."))["clean_image_free_bytes"], 0)

    def test_record_refuses_a_build_without_the_graphics_provider(self):
        r = report(provenance={"stale": False, "owned_statics": True, "missing_owned": ["owned_graphics.obj"]})
        self.assertIn("owned_graphics.obj", d.imagefree_problem(r))
        with tempfile.TemporaryDirectory() as t, self.assertRaisesRegex(RuntimeError, "owned_graphics"):
            d.record(Path(t) / "h.jsonl", report=r)

    def test_status_gross_function_count_is_kept(self):
        self.assertIn("verified_fns_gross", d.parse_status_metrics(""))
        got = d.read_status_metrics(json.dumps({"verified_fns": 3, "verified_fns_gross": 5}))
        self.assertEqual((got["verified_fns"], got["verified_fns_gross"]), (3, 5))

    def test_record_refuses_missing_or_stale_objects(self):
        stale = report(provenance={"stale": True, "owned_statics": True, "newer_sources": ["src/a.cpp"]})
        partial = report(provenance={"stale": False, "owned_statics": False})
        with tempfile.TemporaryDirectory() as t:
            p = Path(t) / "h.jsonl"
            with mock.patch.object(d, "run_imagefree", return_value=None), \
                    self.assertRaisesRegex(RuntimeError, "imagefree.py failed"):
                d.record(p)
            for r, why in ((stale, "stale.*src/a.cpp"), (partial, "owned_statics")):
                with self.assertRaisesRegex(RuntimeError, why):
                    d.record(p, report=r)
            self.assertFalse(p.exists())
            row = {"sha": "a", "ts": "2026-12-01T00:00:00Z", "verified_bytes": 0}
            with mock.patch.object(d, "collect_snapshot", return_value=row):
                d.record(p, report=stale, allow_stale=True)
            self.assertEqual(len(d.read_history(p)), 1)
        self.assertTrue(d.imagefree_fields(stale)["imagefree_stale"])

    def test_record_refuses_another_checkouts_build_and_mismatched_figures(self):
        other = report(provenance={"stale": False, "owned_statics": True, "source_root": "/main",
                                   "measured_root": "/lane"})
        row = {"sha": "a", "ts": "2026-12-01T00:00:00Z", "verified_bytes": 0}
        with tempfile.TemporaryDirectory() as t:
            p = Path(t) / "h.jsonl"
            with self.assertRaisesRegex(RuntimeError, "built from /main.*measure /lane"):
                d.record(p, report=other)
            with mock.patch.object(d, "collect_snapshot", return_value=row):
                d.record(p, report=other, build="/main/build")  # an explicit build is the user's choice
                d.record(p, report=other, allow_stale=True)
                with self.assertRaisesRegex(RuntimeError, "metric_version"):  # never overridable
                    d.record(p, report=report(metric_version=2), allow_stale=True)
                with self.assertRaisesRegex(RuntimeError, "verified bytes"):
                    d.record(p, report=report(verified_bytes=5), allow_stale=True)

    def test_ledger_keeps_build_provenance_and_dirty_blockers(self):
        r = report(provenance={"stale": False, "owned_statics": True, "config": "Release", "objects": 2290,
                               "owned_providers": ["render_object"], "build": "b", "source_root": "s"},
                   dirty_blockers=[{"file": "src/a.cpp", "any": 9, "only": 3, "name": "x"}] * 20)
        f = d.imagefree_fields(r)
        self.assertEqual((f["imagefree_build"]["config"], f["imagefree_build"]["objects"],
                          f["imagefree_build"]["owned_providers"]), ("Release", 2290, ["render_object"]))
        self.assertEqual(f["dirty_blockers"][0], {"file": "src/a.cpp", "any": 9, "only": 3})
        self.assertEqual(len(f["dirty_blockers"]), d.LEDGER_BLOCKERS)


def pe_header(sections):
    """The first bytes of a PE file with these (name, rva, virtual size) sections."""
    b = bytearray(0x200 + 40 * len(sections))
    struct.pack_into("<I", b, 0x3c, 0x80)
    struct.pack_into("<H", b, 0x80 + 6, len(sections))
    struct.pack_into("<H", b, 0x80 + 20, 0xe0)
    for i, (name, rva, size) in enumerate(sections):
        o = 0x80 + 24 + 0xe0 + 40 * i
        struct.pack_into("<II", b, o + 8, size, rva)
        b[o:o + 8] = name.ljust(8, b"\0")
    return bytes(b)


class CodeMap(unittest.TestCase):
    def test_map_library_includes_third_party_subsystem_rows(self):
        with mock.patch.object(d.tsdb, "library_rvas", return_value={"0x1"}), \
                mock.patch.object(d.tsdb, "third_party_rvas", return_value={"0x2"}), \
                mock.patch.object(d.tsdb, "third_party_entries", return_value={"0x3"}) as entries:
            self.assertEqual(d.map_library(), {"0x1", "0x2", "0x3"})
            entries.assert_called_once_with({"0x1"})

    def test_only_text_sections(self):
        h = pe_header([(b".text", 0x1000, 0x300), (b".rdata", 0x2000, 0x500), (b".bind", 0x3000, 0x40)])
        self.assertEqual(d.text_sections(h), [(0x1000, 0x300)])

    def test_categories(self):
        rep = {"map": {"c": ["0x1"], "d": ["0x2"], "f": ["0x3"], "v": ["0x9"], "u": ["0xb"]}}
        status = {"0x1": {"status": "verified"}, "0x4": {"status": "replaced"},
                  "0x5": {"status": "reimplemented", "absorbed_by": ["0x1"]}, "0x6": {"status": "reimplemented"},
                  "0x8": {"status": "trace-verified"}, "0xa": {"status": "verified"}}
        rvas = ["0x%x" % i for i in range(1, 12)]
        got = d.map_categories(rvas, rep, status, {"0x7"})
        self.assertEqual(got, {"0x1": "clean", "0x2": "freedirty", "0x3": "blocked", "0x4": "done", "0x5": "done",
                               "0x6": "open", "0x7": "done", "0x8": "done", "0x9": "blockeddirty", "0xa": "verified", "0xb": "unlocated"})
        self.assertEqual(d.map_categories(["0x1"], None, status, set()), {"0x1": "verified"})
        # library and third-party code is classified before any progress colour, so the green bytes are EA's own
        self.assertEqual(d.map_categories(["0x1", "0x2"], rep, status, {"0x1", "0x2"}), {"0x1": "done", "0x2": "done"})

    def test_overlapping_records_paint_the_first_legend_category(self):
        counts, _ = d.paint_map([(0x1000, 32)], [(0x1000, 32, "open"), (0x1008, 8, "clean"), (0x1004, 8, "unlocated")])
        self.assertEqual((counts["clean"], counts["unlocated"], counts["open"]), (8, 4, 20))

    def test_card_names_its_measurement(self):
        self.assertIn("2,290 objects (Release)", d.map_source({"provenance": {"objects": 2290, "config": "Release"}}))
        self.assertIn("Not measured", d.map_source(None))
        self.assertIn(", STALE", d.map_source({"provenance": {"objects": 1, "config": "Release", "stale": True}}))

    def test_paint_counts_every_byte_once(self):
        counts, pixels = d.paint_map([(0x1000, 64), (0x3000, 16)],
                                     [(0x1000, 32, "clean"), (0x3000, 100, "done"), (0x2000, 8, "blocked")], order=2)
        self.assertEqual((counts["clean"], counts["done"], counts["blocked"], counts["unlisted"]), (32, 16, 0, 32))
        self.assertEqual(len(pixels), 16)  # 5 bytes a pixel
        colour = {k: c for k, c, _l in d.MAP_CATEGORIES}
        self.assertEqual((pixels[0], pixels[-1]), (colour["clean"], colour["done"]))

    def test_png(self):
        png = d.map_png([(1, 2, 3)] * 3, order=1)
        self.assertEqual(png[:8], b"\x89PNG\r\n\x1a\n")
        self.assertEqual(struct.unpack(">II", png[16:24]), (2, 2))
        at_ = png.index(b"IDAT")
        raw = zlib.decompress(png[at_ + 4:at_ + 4 + struct.unpack(">I", png[at_ - 4:at_])[0]])
        self.assertEqual(len(raw), 2 * (1 + 2 * 4))
        self.assertEqual(raw.count(b"\x01\x02\x03\xff"), 3)  # the fourth pixel stays transparent

    def test_no_exe_means_no_map(self):
        with mock.patch.object(d.tsdb, "unpacked_exe", return_value=Path("no-such-exe")), \
                mock.patch.object(d, "run_tool", side_effect=AssertionError("no tool should run")):
            self.assertEqual(d.build_map(), "")
        page = d.render_page([], "", "", "", [], ("a", "b"), generated="now")
        self.assertNotIn('id="map"', page)
        self.assertNotIn('href="#map"', page)

    def test_card_is_inline(self):
        card = d.map_card(b"png", {"clean": 1024, "open": 3072})
        self.assertIn('src="data:image/png;base64,cG5n"', card)
        self.assertIn("25.0%", card)
        page = d.render_page([], "", "", "", [], ("a", "b"), generated="now", code_map=card)
        self.assertIn('id="map"', page)
        self.assertIn('href="#map"', page)


class Ledger(unittest.TestCase):
    def test_upsert_dedupes_sorts_and_replaces(self):
        with tempfile.TemporaryDirectory() as t:
            p = Path(t) / "sub" / "h.jsonl"
            d.upsert_history(p, {"sha": "b", "ts": "2026-12-02T00:00:00Z", "verified_bytes": 1})
            d.upsert_history(p, {"sha": "a", "ts": "2026-12-01T00:00:00Z", "verified_bytes": 2})
            d.upsert_history(p, {"sha": "b", "ts": "2026-12-02T00:00:00Z", "verified_bytes": 3})
            rows = d.read_history(p)
            self.assertEqual([(r["sha"], r["verified_bytes"]) for r in rows], [("a", 2), ("b", 3)])
            self.assertEqual(len(p.read_text().splitlines()), 2)
            self.assertFalse(p.with_name("h.jsonl.tmp").exists())

    def test_read_skips_bad_lines_and_missing_file(self):
        with tempfile.TemporaryDirectory() as t:
            p = Path(t) / "h.jsonl"
            p.write_text('{"sha":"a","ts":"2026-01-01T00:00:00Z"}\nnot json\n\n{"nosha":1}\n')
            self.assertEqual([r["sha"] for r in d.read_history(p)], ["a"])
            self.assertEqual(d.read_history(Path(t) / "none.jsonl"), [])

    def test_local_dir_env(self):
        old = os.environ.get("TS2_LOCAL")
        os.environ["TS2_LOCAL"] = "X:/somewhere"
        try:
            self.assertEqual(d.default_history(), Path("X:/somewhere") / "metrics-history.jsonl")
        finally:
            if old is None:
                del os.environ["TS2_LOCAL"]
            else:
                os.environ["TS2_LOCAL"] = old


class Backfill(unittest.TestCase):
    COMMITS = [("c%d" % i, "2026-12-%02dT%02d:00:00Z" % (10 - i // 2, 20 - (i % 2) * 10)) for i in range(8)]

    def test_step_spacing_and_known(self):
        # newest first, every 10 hours: 12-10T20, 12-10T10, 12-09T20 ...
        picked = d.pick_targets(self.COMMITS, set(), 12, 40)
        self.assertEqual(picked, ["c0", "c2", "c4", "c6"])  # 14 h apart pairs: 20->10 is 10 h (<12), so every second one
        self.assertEqual(d.pick_targets(self.COMMITS, {"c2"}, 12, 40), ["c0", "c4", "c6"])

    def test_max_and_since_and_extra(self):
        self.assertEqual(d.pick_targets(self.COMMITS, set(), 0.1, 3), ["c0", "c1", "c2"])
        self.assertEqual(d.pick_targets(self.COMMITS, set(), 0.1, 40, since="2026-12-09"), ["c0", "c1", "c2", "c3"])
        self.assertIn("c3", d.pick_targets(self.COMMITS, set(), 12, 40, extra=["c3"]))


class Markdown(unittest.TestCase):
    def test_headings_inline_lists(self):
        h = d.render_markdown("# Title\n\nSome **bold**, *it* and `code <b>`.\n\n- one\n- two\n  - nested\n\n1. a\n2. b")
        self.assertIn("<h2>Title</h2>", h)
        self.assertIn("<strong>bold</strong>", h)
        self.assertIn("<em>it</em>", h)
        self.assertIn("<code>code &lt;b&gt;</code>", h)
        self.assertIn("<ul><li>one</li><li>two<ul><li>nested</li></ul></li></ul>", h)
        self.assertIn("<ol><li>a</li><li>b</li></ol>", h)

    def test_code_block_and_quote_and_rule(self):
        h = d.render_markdown("```\nx < y **not bold**\n```\n\n> quoted\n\n---")
        self.assertIn("<pre><code>x &lt; y **not bold**</code></pre>", h)
        self.assertIn("<blockquote><p>quoted</p></blockquote>", h)
        self.assertIn("<hr>", h)

    def test_table(self):
        h = d.render_markdown("| a | b |\n|---|:-:|\n| 1 | `x` |\n| 2 | **y** |\n")
        self.assertIn("<th>a</th><th>b</th>", h)
        self.assertIn("<td>1</td><td><code>x</code></td>", h)
        self.assertIn("<td><strong>y</strong></td>", h)

    def test_links_and_injection(self):
        h = d.render_markdown("[ok](https://example.com/a?b=1&c=2) [bad](javascript:alert(1))\n\n<script>alert(1)</script>"
                              "\n\n[x](#frag) <img src=x onerror=y>")
        self.assertIn('<a href="https://example.com/a?b=1&amp;c=2">ok</a>', h)
        self.assertNotIn("<a href=\"javascript", h)
        self.assertNotIn("<script>", h)
        self.assertNotIn("<img", h)
        self.assertIn("&lt;script&gt;", h)
        self.assertIn('<a href="#frag">x</a>', h)

    def test_open_questions(self):
        self.assertEqual(d.open_questions("# Questions for the user\n\nOnly open questions.\nWhen one is answered.\n\n(None open.)\n"), "")
        self.assertEqual(d.open_questions(""), "")
        q = d.open_questions("# Q\n\nOnly open questions.\n\n## Q1: shall we?\nDefault: yes.\n")
        self.assertIn("Q1", q)

    def test_log_tail_reads_only_the_end(self):
        with tempfile.TemporaryDirectory() as t:
            p = Path(t) / "log.md"
            with open(p, "w", encoding="utf-8") as f:
                for i in range(2000):
                    f.write("## 2026-12-01 section %d\n%s\n" % (i, "filler " * 40))
            tail = d.log_tail_sections(p, 7)
            self.assertEqual(tail.count("\n## ") + (1 if tail.startswith("## ") else 0), 7)
            self.assertIn("section 1999", tail)
            self.assertNotIn("section 1992\n", tail)
            self.assertEqual(d.log_tail_sections(Path(t) / "none.md"), "")


def row(i, **kw):
    r = {"ts": "2026-12-%02dT00:00:00Z" % (i + 1), "sha": "%040x" % i, "ea_total_bytes": 1000000,
         "accounted_bytes": 500000 + i * 1000, "verified_bytes": 400000 + i * 1000,
         "file_clean_bytes": 300000, "clean_image_free_bytes": 200000}
    r.update(kw)
    return r


class Chart(unittest.TestCase):
    def test_zero_points(self):
        s = d.svg_chart([], d.SERIES)
        self.assertIn("No history yet", s)
        self.assertTrue(s.endswith("</svg>"))

    def test_one_point_draws_markers_only(self):
        s = d.svg_chart([row(0)], d.SERIES)
        self.assertEqual(s.count("<circle"), 4)
        self.assertNotIn("<polyline", s)

    def test_five_points_with_a_null_series(self):
        rows = [row(i) for i in range(5)]
        rows[2]["clean_image_free_bytes"] = None  # an old layout: the point is skipped, the line goes on
        s = d.svg_chart(rows, d.SERIES)
        self.assertEqual(s.count("<polyline"), 4)
        self.assertEqual(s.count("<circle"), 19)
        self.assertIn("data-tip", s)
        self.assertIn(row(0)["sha"][:9], s)

    def test_kb_mode_and_escaping(self):
        s = d.svg_chart([row(0), row(1)], d.SERIES[2:], pct=False, title='a"<b>')
        self.assertIn(">KB<", s)
        self.assertNotIn('a"<b>', s)

    def test_page_renders_with_no_rows_and_with_rows(self):
        figures = {"total_bytes": 100, "verified_bytes": 50, "ea_total_bytes": 100, "ea_verified_bytes": 50,
                   "clean_image_free_bytes": 20}
        for rows in ([], [row(0), row(1, subsystems={"world-lot": figures})]):
            page = d.render_page(rows, "# Plan\n- x", "(None open.)", "## 2026-12-16 entry\ntext", [("abc", "2026-12-16", "s")],
                                 ("0123456789", "subject <b>"), generated="now")
            self.assertTrue(page.startswith("<!doctype html>"))
            self.assertIn("None open", page)
            self.assertIn("subject &lt;b&gt;", page)
            self.assertNotIn("http://", page.replace("http://www.w3.org", ""))  # nothing fetched from elsewhere
            self.assertNotIn("<script src", page)
        self.assertIn("world-lot", page)
        self.assertIn("50.0%", page)  # verified 50/100; clean & image-free 20%
        self.assertIn("20.0%", page)
        page = d.render_page([row(0)], "", "# Q\n\n## Q1\nopen", "", [], ("a", "b"), generated="now")
        self.assertIn("Open questions", page)


def at(hours, sha=None, **kw):
    """A ledger row `hours` after 2026-12-01T00:00Z."""
    t = dt.datetime(2026, 12, 1, tzinfo=dt.timezone.utc) + dt.timedelta(hours=hours)
    r = {"ts": t.strftime("%Y-%m-%dT%H:%M:%SZ"), "sha": sha or "%040d" % int(hours * 100), "ea_total_bytes": 1024000}
    r.update(kw)
    return r


def core(hours, kbytes, **kw):
    return at(hours, clean_image_free_bytes=None if kbytes is None else kbytes * 1024, **kw)


class Rates(unittest.TestCase):
    def rates(self, rows):
        return d.daily_rates(rows, "clean_image_free_bytes")

    def test_no_or_one_snapshot(self):
        self.assertEqual(self.rates([]), [])
        self.assertEqual(self.rates([core(0, 100)]), [])
        self.assertIn("no daily rate yet", d.rates_html([]))

    def test_two_snapshots_a_day_apart_give_only_24h(self):
        r = self.rates([core(0, 100), core(24, 150)])
        self.assertEqual([x["label"] for x in r], ["24h"])
        self.assertAlmostEqual(r[0]["kb"], 50.0)
        self.assertAlmostEqual(r[0]["pts"], 5.0)  # 50 KB of 1000 KB

    def test_too_close_snapshot_is_skipped(self):
        self.assertEqual(self.rates([core(0, 100), core(0.5, 150)]), [])
        r = self.rates([core(0, 100), core(23.99, 120), core(24, 150)])  # the 36 s old one is no baseline
        self.assertEqual(len(r), 1)
        self.assertAlmostEqual(r[0]["kb"], 50.0)

    def test_multi_day_picks_the_closest_to_each_window(self):
        rows = [core(h, h) for h in (0, 24, 48, 100, 144, 167, 192)]  # 1 KB per hour
        r = self.rates(rows)
        self.assertEqual([x["label"] for x in r], ["24h", "7d"])
        self.assertEqual([round(x["kb"], 6) for x in r], [24.0, 24.0])
        refs = [c[2]["ts"] for c in d.pick_baselines(rows)]
        self.assertEqual(refs, [rows[5]["ts"], rows[1]["ts"]])  # 25 h and exactly 7 d before

    def test_short_history_falls_back_to_the_earliest_with_its_span(self):
        r = self.rates([core(0, 100), core(96, 500), core(120, 620)])
        self.assertEqual([x["label"] for x in r], ["24h", "5.0d"])
        self.assertAlmostEqual(r[1]["kb"], 104.0)  # 520 KB / 5 d

    def test_normalised_by_exact_elapsed_time_and_labelled(self):
        r = self.rates([core(0, 100), core(12, 110)])
        self.assertEqual([x["label"] for x in r], ["12.0h"])  # not repeated as the weekly figure
        self.assertAlmostEqual(r[0]["kb"], 20.0)
        r = self.rates([core(0, 100), core(54, 110), core(60, 120)])  # 60 h is too old to stand for a day
        self.assertEqual([x["label"] for x in r], ["6.0h", "2.5d"])

    def test_a_week_old_gap_is_not_called_a_day(self):
        self.assertEqual([x["label"] for x in self.rates([core(0, 1), core(168, 2)])], ["7d"])

    def test_nulls(self):
        self.assertEqual(self.rates([core(0, 100), core(24, None)]), [])
        r = self.rates([core(0, 100), core(23, None), core(24, 130)])
        self.assertAlmostEqual(r[0]["kb"], 30.0)
        r = self.rates([core(0, 100, ea_total_bytes=None), core(24, 130)])
        self.assertIsNone(r[0]["pts"])
        self.assertNotIn("pts/d", d.rates_html(r))
        self.assertIsNone(self.rates([core(0, 100), core(24, 130, ea_total_bytes=0)])[0]["pts"])

    def test_signed_formatting(self):
        h = d.rates_html([{"label": "24h", "kb": -1234.0, "pts": -0.5}, {"label": "7d", "kb": 0.0, "pts": 0.001},
                          {"label": "7d", "kb": 2.25, "pts": 1.0}])
        self.assertIn('<span class="down">−1,234 KB/d</span><span class="down">−0.50 pts/d</span>', h)
        self.assertIn('<span class="">±0.0 KB/d</span><span class="">±0.00 pts/d</span>', h)
        self.assertIn('<span class="up">+2.2 KB/d</span><span class="up">+1.00 pts/d</span>', h)


class Cards(unittest.TestCase):
    def test_order_headlines(self):
        r = at(24, ea_total_bytes=1000 * 1024, clean_image_free_bytes=255 * 1024, clean_image_free_fns=12,
               file_clean_bytes=400 * 1024, file_clean_fns=20, verified_bytes=500 * 1024, verified_fns=30,
               accounted_bytes=550 * 1024, classes_done=1, classes_total=2, noimage_gates_total=5,
               noimage_gates_clean=5, dirty_file_bytes=1024, dirty_file_fns=3)
        h = d.kpi_cards(r)
        labels = re.findall(r'<div class="l">([^<]*)</div>', h)
        self.assertEqual(labels, ["Clean &amp; image-free", "File-clean verified", "EA verified",
                                  "Standalone no-image gates", "Classes, every virtual done"])
        self.assertEqual(re.findall(r'<div class="v">([\d.]+%) <small>', h), ["25.5%", "40.0%", "50.0%"])
        self.assertIn("255 KB · 12 fns", h)
        self.assertIn("400 KB · 20 fns", h)
        self.assertIn("500 KB · 30 fns · Accounted for 55.0%", h)
        self.assertIn("5/5", h)

    def test_breakdown(self):
        self.assertIn("No figures", d.breakdown_card({"sha": "x"}))
        r = at(0, image_free_bytes=512000, image_free_fns=7, blocked_bytes=1024,
               link_blockers=[{"ref": "g<x>", "rva": "0x1", "any": 2048, "only": 1024}],
               virtual_blockers=[{"name": "", "rva": "0x2", "hits": 1234, "any": 2048, "only": 0}], imagefree_stale=True)
        h = d.breakdown_card(r)
        self.assertIn('<details class="fold">', h)
        self.assertNotIn('<details class="fold" open', h)
        for text in ("Image-free, clean or dirty", "500 KB", "50.0%", "Unlocated in our objects", "g&lt;x&gt;",
                     ">0x2<", "1,234", "stale", "of verified", "No observed unresolved indirect calls",
                     "do not add"):
            self.assertIn(text, h)
        self.assertNotIn("<x>", h)
        self.assertNotIn("Virtual-ready", h)
        r.update(verified_bytes=1000 * 1024, ea_total_bytes=2000 * 1024, dirty_blockers=[{"file": "src/a.cpp",
                 "any": 4096, "only": 1024}])
        h = d.breakdown_card(r)
        self.assertIn("Top dirty-source blockers", h)
        self.assertIn("src/a.cpp", h)
        self.assertIn("50.0%", h)  # 512 KB of 1,024 KB verified

    def test_every_sortable_table_sorts_its_own_columns(self):
        # the sort handler must index a row's cells by the header's own position in its table, not across the page
        self.assertIn("th.cellIndex", d.JS)
        self.assertNotRegex(d.JS, r"forEach\(function\(th,\s*i\)")
        r = at(0, image_free_bytes=1, blocked_bytes=1, link_blockers=[{"ref": "a", "any": 1, "only": 1}],
               virtual_blockers=[{"name": "b", "hits": 1, "any": 1, "only": 1}],
               dirty_blockers=[{"file": "c", "any": 1, "only": 1}])
        tables = d.breakdown_card(r).count('<table class="sortable">') + d.subsystem_table(
            subs(a=(10, 5, 2))).count('<table class="sortable">')
        self.assertEqual(tables, 4)  # link, dirty and virtual blockers, and the subsystem table

    def test_subsystem_table_sets_third_party_apart(self):
        h = d.subsystem_table(subs(**{"third-party": (100, 0, 0), "world-lot": (10, 5, 2)}))
        self.assertEqual(h.count("<tr><td>"), 1)
        self.assertIn("Not EA code", h)
        self.assertIn("third-party 100 KB", h)

    def test_all_null_row(self):
        h = d.kpi_cards({"sha": "x", "ts": "2026-12-01T00:00:00Z"})
        self.assertIn("—", h)
        self.assertNotIn("nan", h.lower().replace("standalone", ""))

    def test_page_passes_history_to_the_cards(self):
        page = d.render_page([core(0, 100), core(24, 150)], "", "", "", [], ("a", "b"), generated="now")
        self.assertIn("+50 KB/d", page)


def subs(**kw):
    """name=(total KB, verified KB, clean & image-free KB or None: not measured)."""
    out = {}
    for name, (total, ver, strict) in kw.items():
        out[name] = {"total_bytes": total * 1024, "verified_bytes": ver * 1024}
        if strict is not None:
            out[name].update(ea_total_bytes=total * 1024, clean_image_free_bytes=strict * 1024)
    return out


def trend_rows():
    """Eight 100 KB subsystems: a..e move in the week, f..g in the last day (f most); h never, tiny swings most."""
    start = {n: (100, 10, 5) for n in "abcdefgh"}
    start["tiny"] = (1, 0, 0)
    start["empty"] = (0, 0, None)
    day = dict(start, a=(100, 60, 5), b=(100, 50, 5), c=(100, 40, 5), d=(100, 30, 5), e=(100, 20, 5))
    last = dict(day, f=(100, 19, 14), g=(100, 12, 5), tiny=(1, 1, 1))
    return [at(0, subsystems=subs(**start)), at(144, subsystems=subs(**day)), at(168, subsystems=subs(**last))]


class SubsystemTrend(unittest.TestCase):
    def test_values_skip_empty_and_leave_unmeasured_figures_out(self):
        v = d.subsystem_values(at(0, subsystems=subs(a=(10, 5, 2), b=(10, 5, None), z=(0, 0, None))))
        self.assertEqual(sorted(v), ["a", "b"])
        self.assertEqual(v["a"]["clean"], (20.0, 2048))
        self.assertIsNone(v["b"]["clean"])

    def test_movers_take_the_day_and_week_windows_in_turn(self):
        self.assertEqual(d.top_movers(trend_rows()), ["f", "a", "g", "b", "c", "d"])
        self.assertEqual(len(d.top_movers(trend_rows(), 99)), 7)  # h and the tiny one did not count
        self.assertEqual(d.top_movers(trend_rows(), 2), ["f", "a"])

    def test_movers_cap_and_byte_tiebreak(self):
        names = ["s%02d" % i for i in range(12)]
        rows = [at(0, subsystems=subs(**{n: (100, 0, 0) for n in names})),
                at(24, subsystems=subs(**{n: (100, 10, 0) for n in names}))]
        self.assertEqual(len(d.top_movers(rows, 99)), d.MAX_MOVERS)
        rows = [at(0, subsystems=subs(small=(100, 0, 0), big=(200, 0, 0))),
                at(24, subsystems=subs(small=(100, 10, 0), big=(200, 20, 0)))]
        self.assertEqual(d.top_movers(rows), ["big", "small"])

    def test_no_movement_falls_back_to_the_largest_unfinished(self):
        one = [at(0, subsystems=subs(done=(900, 900, 0), mid=(50, 1, 0), large=(500, 1, 0)))]
        self.assertEqual(d.top_movers(one), ["large", "mid"])
        self.assertEqual(d.top_movers(one + [at(24, subsystems=one[0]["subsystems"])]), ["large", "mid"])
        self.assertEqual(d.top_movers([]), [])

    def test_zero_snapshots(self):
        for rows in ([], [at(0)], [at(0, subsystems=subs(z=(0, 0, None)))]):
            self.assertIn("No per-subsystem history", d.subsystem_chart(rows))

    def test_one_snapshot_draws_markers_only(self):
        h = d.subsystem_chart([at(0, subsystems=subs(a=(100, 50, 20)))])
        self.assertEqual(h.count("<circle"), 2)  # one per mode
        self.assertNotIn("<polyline", h)

    def test_series_of_both_modes_and_default_selection(self):
        h = d.subsystem_chart(trend_rows())
        verified, strict = h.split('<g data-mode="clean" class="off">')
        self.assertIn('<g data-mode="verified">', verified)
        for part in (strict, verified):
            self.assertEqual(part.count("<polyline"), 9)  # every subsystem but the empty one
            self.assertIn('<g class="sub c1" data-sub="f">', part)
            self.assertIn('<g class="sub off" data-sub="h">', part)
        self.assertIn('data-sub="f" data-default="c1" aria-pressed="true"', h)
        self.assertIn('data-sub="h" data-default="" aria-pressed="false"', h)
        data = json.loads(re.search(r'id="subdata">(.*?)</script>', h).group(1))
        self.assertEqual(data["v"]["clean"]["f"], [5.0, 5.0, 14.0])
        self.assertEqual(data["v"]["verified"]["a"], [10.0, 60.0, 60.0])
        self.assertEqual(len(data["x"]), 3)
        self.assertIn(">Clean &amp; image-free %</button>", h)
        self.assertIn(">Verified %</button>", h)
        self.assertIn('id="movers"', h)

    def test_a_missing_snapshot_breaks_the_line(self):
        rows = [at(h, subsystems=subs(a=(100, 50, 20))) for h in (0, 24, 48, 72, 96)]
        rows[2]["subsystems"] = subs(b=(100, 1, 1))
        h = d.subsystem_chart(rows)
        self.assertEqual(len(re.findall(r'data-sub="a">(?:<polyline[^>]*/><circle[^>]*/>){2}</g>', h)), 2)
        data = json.loads(re.search(r'id="subdata">(.*?)</script>', h).group(1))
        self.assertEqual(data["v"]["verified"]["a"], [50.0, 50.0, None, 50.0, 50.0])

    def test_names_are_escaped(self):
        name = '"></script><b>'
        h = d.subsystem_chart([at(0, subsystems={name: {"total_bytes": 10, "verified_bytes": 5}})])
        self.assertNotIn("<b>", h)
        self.assertEqual(h.count("</script>"), 1)
        data = json.loads(re.search(r'id="subdata">(.*?)</script>', h).group(1))
        self.assertIn(name, data["v"]["verified"])

    def test_more_than_eight_lines_reuse_hues_dashed(self):
        self.assertEqual([d._colour_class(i) for i in (0, 7, 8, 16)], ["c1", "c8", "c1 dash1", "c1 dash2"])


class Wsl(unittest.TestCase):
    def test_paths(self):
        self.assertEqual(d.to_wsl_path("C:\\Users\\x\\a b\\f.html"), "/mnt/c/Users/x/a b/f.html")
        self.assertEqual(d.to_wsl_path("D:/work/f.html"), "/mnt/d/work/f.html")
        self.assertEqual(d.to_wsl_path("/c/work/f.html"), "/mnt/c/work/f.html")
        self.assertEqual(d.to_wsl_path("/mnt/c/work"), "/mnt/c/work")
        self.assertEqual(d.to_wsl_path("/srv/x"), "/srv/x")

    def test_upload_commands(self):
        cmds = d.upload_commands("C:/tmp/dash.html", "h.example", "/srv/pages/site", "page.html")
        self.assertEqual(cmds[0][:3], ["wsl.exe", "bash", "-lc"])
        self.assertIn("scp -o BatchMode=yes", cmds[0][3])
        self.assertIn(d.to_wsl_path(Path("C:/tmp/dash.html").resolve()), cmds[0][3])
        self.assertIn("h.example:/srv/pages/site/page.html.next", cmds[0][3])
        self.assertEqual(cmds[1][:3], ["wsl.exe", "bash", "-lc"])
        self.assertIn("ssh -o BatchMode=yes h.example", cmds[1][3])
        self.assertIn("cd /srv/pages/site && chmod 644 page.html.next && mv -T page.html.next page.html"
                      " && curl -fsSI http://127.0.0.1:8000/site/page.html", cmds[1][3])

    def test_dry_run_prints_and_runs_nothing(self):
        lines = []
        old = d.subprocess.run
        d.subprocess.run = lambda *a, **k: self.fail("a dry run must not execute anything")
        try:
            d.upload("C:/tmp/dash.html", d.DEFAULT_REMOTE_HOST, d.DEFAULT_REMOTE_DIR, d.DEFAULT_REMOTE_FILE, True, lines.append)
        finally:
            d.subprocess.run = old
        self.assertEqual(len(lines), 2)
        self.assertIn("scp -o BatchMode=yes", lines[0])
        self.assertIn("bridge-island.exe.xyz:/srv/hermes-pages/ts2-ghost/progress-graph.html.next", lines[0])
        self.assertIn("mv -T progress-graph.html.next progress-graph.html", lines[1])
        self.assertIn("http://127.0.0.1:8000/ts2-ghost/progress-graph.html", lines[1])

    def test_main_upload_dry_run(self):
        with tempfile.TemporaryDirectory() as t:
            buf = io.StringIO()
            with contextlib.redirect_stdout(buf), mock.patch.object(d, "build_map", return_value=""):
                d.main(["--history", str(Path(t) / "h.jsonl"), "--out", str(Path(t) / "o.html"), "--upload", "--dry-run"])
            self.assertTrue((Path(t) / "o.html").exists())
            self.assertEqual(buf.getvalue().count("$ wsl.exe"), 2)

    def test_no_hardcoded_home_path(self):
        src = (Path(d.__file__)).read_text(encoding="utf-8")
        self.assertNotIn("Users", src)
        self.assertNotIn("/home/", src)


if __name__ == "__main__":
    unittest.main()
