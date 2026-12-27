#!/usr/bin/env python3
"""Tests for tools/simtrace.py (SimAntics trace reading and comparison).

Run: .venv/Scripts/python -I tools/tests/test_simtrace.py
"""
import contextlib
import io
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import simtrace as S            # noqa: E402

LINE = "{tick} obj {obj} vt dd34ac op {op} -> {res} bhav {bhav} node {node} t/f 1/fffc ops {pv} 0100 0000 0005 190a 0000 0000\n"


def pv(base):
    # The parameter object's vtable (RVA 0xdc941c) as little-endian bytes, split like the host writes them.
    raw = (base + 0xdc941c).to_bytes(4, "little").hex()
    return raw[:4] + " " + raw[4:]


def trace(base, rows):
    text = f"image {base:08X}\nstart 10 at frame 1\n"
    for tick, obj, res, bhav, node, *op in rows:
        text += LINE.format(tick=tick, obj=obj, res=res, bhav=bhav, node=node, pv=pv(base), op=(op or ["2"])[0])
    f = tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False)
    f.write(text)
    f.close()
    return f.name


def run_diff(a, b):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        status = S.diff(a, b, 2)
    return status, out.getvalue()


class SimTrace(unittest.TestCase):
    def test_same_behaviour_other_pointers_and_ticks_match(self):
        a = trace(0x02000000, [(5, "AAAA0000", 1, "2010", "0"), (5, "BBBB0000", 0, "1000", "3")])
        # Other image base, object addresses, ticks and high words of the 16-bit fields.
        b = trace(0x03000000, [(9, "CCCC0000", 1, "7b2010", "4294901760"), (9, "DDDD0000", 0, "c71000", "3")])
        status, text = run_diff(a, b)
        self.assertEqual(status, 0, text)
        self.assertIn("match in order", text)

    def test_result_difference_found(self):
        a = trace(0x02000000, [(5, "AAAA0000", 1, "2010", "0"), (5, "BBBB0000", 0, "1000", "3")])
        b = trace(0x02000000, [(5, "AAAA0000", 1, "2010", "0"), (5, "BBBB0000", 1, "1000", "3")])
        status, text = run_diff(a, b)
        self.assertEqual(status, 1)
        self.assertIn("first difference in order at primitive 1", text)

    def test_objects_numbered_by_first_appearance(self):
        a = trace(0x02000000, [(5, "AAAA0000", 1, "2010", "0"), (5, "BBBB0000", 0, "1000", "3")])
        b = trace(0x02000000, [(5, "BBBB0000", 1, "2010", "0"), (5, "AAAA0000", 0, "1000", "3")])
        self.assertEqual(run_diff(a, b)[0], 0)


    def test_objects_keyed_by_frame_ids(self):
        # Same objects (ids 0x3b2, 0x1a) at other addresses: matched by id, not by first appearance.
        a = trace(0x02000000, [(5, "AAAA0000", 1, "2010", "0"), (5, "BBBB0000", 0, "1000", "3")])
        text = open(a).read().replace("obj AAAA0000 vt dd34ac op 2 -> 1 bhav", "obj AAAA0000 vt dd34ac op 2 -> 1 ids 03b203b2 bhav")
        text = text.replace("obj BBBB0000 vt dd34ac op 2 -> 0 bhav", "obj BBBB0000 vt dd34ac op 2 -> 0 ids 001a001a bhav")
        open(a, "w").write(text)
        b = trace(0x02000000, [(5, "CCCC0000", 0, "1000", "3"), (5, "DDDD0000", 1, "2010", "0")])
        text = open(b).read().replace("obj CCCC0000 vt dd34ac op 2 -> 0 bhav", "obj CCCC0000 vt dd34ac op 2 -> 0 ids 001a001a bhav")
        text = text.replace("obj DDDD0000 vt dd34ac op 2 -> 1 bhav", "obj DDDD0000 vt dd34ac op 2 -> 1 ids 03b203b2 bhav")
        open(b, "w").write(text)
        status, out = run_diff(a, b)
        self.assertIn("first difference in order at primitive 0", out)  # the order differs
        self.assertIn("per object: 2 match", out)


    def test_verify_fails_only_differences_before_the_noise_fork(self):
        a, a_bad = (3, "AAAA0000", 1, "2010", "0"), (3, "AAAA0000", 0, "2010", "0")
        b0, b1 = (5, "BBBB0000", 0, "1000", "3"), (5, "BBBB0000", 1, "1000", "3")
        c0, c1 = (5, "CCCC0000", 1, "1001", "1"), (5, "CCCC0000", 0, "1001", "1")
        d0, d1 = (9, "DDDD0000", 1, "1002", "2"), (9, "DDDD0000", 0, "1002", "2")
        # The references disagree on objects 1 and 2 (the noise) at tick 5.
        r1, r2 = trace(0x02000000, [a, b0, c0, d0]), trace(0x02000000, [a, b1, c1, d0])
        ok = trace(0x03000000, [a, b0, c0, d0])
        # Noise on a combination no reference took, and object 3 differs after that (tick 9): passes.
        forked = trace(0x02000000, [a, b1, c0, d1])
        # Object 0 differs at tick 3, before any noise difference: fails.
        bad = trace(0x02000000, [a_bad, b1, c0, d0])
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            self.assertEqual(S.verify([r1, r2], [ok, forked]), 0)
            self.assertEqual(S.verify([r1, r2], [ok]), 1)   # one passing run is not enough
            self.assertEqual(S.verify([r1, r2], [ok, forked, bad]), 1)
        text = out.getvalue()
        self.assertIn("checked up to tick 5; 0 objects differ beyond the noise; 1 more after the noise fork (3)", text)
        self.assertIn("1 objects differ beyond the noise: 0", text)


    def test_verify_fails_an_object_that_stops_running(self):
        # Direction review 2026-11-22, finding 3: object 0 runs at ticks 1, 2 and 3 in both references and only at
        # tick 1 in the replacements; object 1 runs at ticks 1 and 3 on both sides. No reference noise, same final
        # tick. Compared only over the common length, this passed and said "checked the whole run".
        a = [(t, "AAAA0000", 1, "2010", "0") for t in (1, 2, 3)]
        b = [(t, "BBBB0000", 0, "1000", "3") for t in (1, 3)]
        ref = [a[0], b[0], a[1], a[2], b[1]]
        repl = [a[0], b[0], b[1]]
        r1, r2 = trace(0x02000000, ref), trace(0x03000000, ref)
        p1, p2 = trace(0x02000000, repl), trace(0x03000000, repl)
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            status = S.verify([r1, r2], [p1, p2])
        text = out.getvalue()
        self.assertEqual(status, 1, text)
        self.assertIn("checked the whole run (both end at tick 3); 1 objects differ beyond the noise: 0 (tick 2)", text)

    @staticmethod
    def run_verify(refs, repls, **kw):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            status = S.verify(refs, repls, **kw)
        return status, out.getvalue()

    def test_verify_fails_an_object_that_runs_longer(self):
        a = [(t, "AAAA0000", 1, "2010", "0") for t in (1, 2, 3)]
        b = [(t, "BBBB0000", 0, "1000", "3") for t in (1, 4)]
        ref = [a[0], b[0], a[1], b[1]]
        repl = [a[0], b[0], a[1], a[2], b[1]]       # object 0 runs once more, at tick 3
        status, text = self.run_verify([trace(0x02000000, ref), trace(0x02000000, ref)],
                                       [trace(0x02000000, repl), trace(0x02000000, repl)])
        self.assertEqual(status, 1, text)
        self.assertIn("1 objects differ beyond the noise: 0 (tick 3)", text)

    def test_verify_excuses_a_length_the_references_vary_in(self):
        a = [(t, "AAAA0000", 1, "2010", "0") for t in (1, 2)]
        b = [(t, "BBBB0000", 0, "1000", "3") for t in (1, 4)]
        r1 = trace(0x02000000, [a[0], b[0], a[1], b[1]])
        r2 = trace(0x02000000, [a[0], b[0], b[1]])     # the references disagree on object 0's length
        p = trace(0x02000000, [a[0], b[0], b[1]])
        status, text = self.run_verify([r1, r2], [p, p])
        self.assertEqual(status, 0, text)
        self.assertIn("length noise also 1 (0)", text)
        # Length noise does not excuse a content difference of the same object.
        bad = trace(0x02000000, [(1, "AAAA0000", 0, "2010", "0"), b[0], b[1]])
        status, text = self.run_verify([r1, r2], [p, bad])
        self.assertEqual(status, 1, text)
        self.assertIn("1 objects differ beyond the noise: 0 (tick 1)", text)

    def test_verify_length_noise_counts_from_where_the_references_drift(self):
        # The references disagree on object 0's length only from tick 6: that excuses a replacement whose object 0
        # stops at tick 6, not one whose object 0 stops after tick 1.
        a = [(t, "AAAA0000", 1, "2010", "0") for t in (1, 2, 6)]
        b = [(t, "BBBB0000", 0, "1000", "3") for t in (1, 8)]
        r1 = trace(0x02000000, [a[0], b[0], a[1], a[2], b[1]])
        r2 = trace(0x02000000, [a[0], b[0], a[1], b[1]])
        late = trace(0x02000000, [a[0], b[0], a[1], b[1]])
        early = trace(0x02000000, [a[0], b[0], b[1]])
        self.assertEqual(self.run_verify([r1, r2], [late, late])[0], 0)
        status, text = self.run_verify([r1, r2], [late, early])
        self.assertEqual(status, 1, text)
        self.assertIn("1 objects differ beyond the noise: 0 (tick 2)", text)

    def test_verify_ignores_lengths_in_the_last_tick(self):
        # The host flushes per tick and when its buffer fills: a run's last tick may be cut short.
        a = [(t, "AAAA0000", 1, "2010", "0") for t in (1, 3)]
        b = [(t, "BBBB0000", 0, "1000", "3") for t in (1, 3)]
        ref = [a[0], b[0], b[1], a[1]]
        repl = [a[0], b[0], b[1]]
        status, text = self.run_verify([trace(0x02000000, ref), trace(0x02000000, ref)],
                                       [trace(0x02000000, repl), trace(0x02000000, repl)])
        self.assertEqual(status, 0, text)

    def test_verify_needs_comparable_completion(self):
        a = [(t, "AAAA0000", 1, "2010", "0") for t in range(1, 8)]
        r1, r2 = trace(0x02000000, a[:6]), trace(0x02000000, a[:7])    # the references end at ticks 6 and 7
        within, early = trace(0x02000000, a[:6]), trace(0x02000000, a[:5])
        status, text = self.run_verify([r1, r2], [within, within])
        self.assertEqual(status, 0, text)
        self.assertIn("checked the whole run (both end at tick 6)", text)
        status, text = self.run_verify([r1, r2], [within, early])
        self.assertEqual(status, 1, text)
        self.assertIn("ends at tick 5, before every reference (the earliest ends at tick 6)", text)
        self.assertIn("checked up to tick 5, where the replacement ends (the other goes on to tick 6)", text)
        # Of two references that match equally, the one with the longer common window is the closest.
        status, text = self.run_verify([r1, r2], [r2, r2])
        self.assertIn("checked the whole run (both end at tick 7)", text)

    def test_verify_fork_is_not_moved_by_a_noise_objects_length(self):
        # Object 1 is noise (the references differ in its result at tick 8); in the replacement it also stops
        # running after tick 2 (excused as noise). Object 0 differs at tick 5: before the fork (tick 8), so it
        # fails; a length difference does not end the attributable interval.
        n = [(t, "BBBB0000", 0, "1000", "3") for t in (2, 3, 8, 9)]
        n8 = (8, "BBBB0000", 1, "1000", "3")
        a = [(t, "AAAA0000", 1, "2010", "0") for t in (1, 5, 9)]
        a5 = (5, "AAAA0000", 0, "2010", "0")
        r1 = trace(0x02000000, [a[0], n[0], n[1], a[1], n[2], a[2], n[3]])
        r2 = trace(0x02000000, [a[0], n[0], n[1], a[1], n8, a[2], n[3]])
        ok = trace(0x02000000, [a[0], n[0], n[1], a[1], n[2], a[2], n[3]])
        bad = trace(0x02000000, [a[0], n[0], a5, a[2], n[3]])
        status, text = self.run_verify([r1, r2], [ok, bad])
        self.assertEqual(status, 1, text)
        self.assertIn("1 objects differ beyond the noise: 0 (tick 5)", text)

    def test_verify_op_must_run_inside_the_attributable_interval(self):
        # As in test_verify_fails_only_differences_before_the_noise_fork: noise at tick 5. Opcode 0x1f runs at
        # tick 3 (inside) in one replacement and only at tick 9 (after the fork) in the other.
        a, b0, b1 = (3, "AAAA0000", 1, "2010", "0"), (5, "BBBB0000", 0, "1000", "3"), (5, "BBBB0000", 1, "1000", "3")
        e1 = (1, "EEEE0000", 1, "1005", "0")     # object 1 (numbered by first appearance)
        e3, e9 = (3, "EEEE0000", 1, "1005", "0", "1f"), (9, "EEEE0000", 1, "1005", "0", "1f")
        c0, c1 = (5, "CCCC0000", 1, "1001", "1"), (5, "CCCC0000", 0, "1001", "1")
        tail = (10, "AAAA0000", 1, "2010", "0")
        r1, r2 = trace(0x02000000, [e1, a, e3, b0, c0, e9, tail]), trace(0x02000000, [e1, a, e3, b1, c1, e9, tail])
        # Noise on a combination no reference took: the fork is at tick 5 against either reference.
        both = trace(0x02000000, [e1, a, e3, b1, c0, e9, tail])
        status, text = self.run_verify([r1, r2], [both, both], ops=[0x1f])
        self.assertEqual(status, 0, text)
        self.assertIn("opcode 0x1f ran 1 times in the attributable interval (before tick 5), 1 after", text)
        # The replacement's 0x1f run at tick 3 is missing: object 1 runs one primitive less (the stream's first
        # excess one is at tick 9, after the fork), and the opcode only ran after the fork.
        late = trace(0x02000000, [e1, a, b1, c0, e9, tail])
        status, text = self.run_verify([r1, r2], [both, late], ops=[0x1f])
        self.assertEqual(status, 1, text)
        self.assertIn("opcode 0x1f never ran where the check can attribute differences", text)
        # Without --op the same runs pass: the object that differs is past the fork.
        self.assertEqual(self.run_verify([r1, r2], [both, late])[0], 0)

    def test_values_compared_when_both_have_them_and_dropped_otherwise(self):
        row = (5, "AAAA0000", 1, "2010", "0")
        a, b, old = trace(0x02000000, [row]), trace(0x02000000, [row]), trace(0x02000000, [row])
        for path, vals in ((a, " vals 19:0=5"), (b, " vals 19:0=6")):
            text = open(path).read().replace(" 0000 0000\n", " 0000 0000" + vals + "\n")
            open(path, "w").write(text)
        self.assertEqual(run_diff(a, b)[0], 1)      # the value differs
        self.assertEqual(run_diff(a, old)[0], 0)    # the old trace has no values: compared without


if __name__ == "__main__":
    unittest.main(verbosity=2)
