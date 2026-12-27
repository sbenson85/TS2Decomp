#!/usr/bin/env python3
"""Tests for tools/mutgen.py on synthetic source text.

Run: tools/py -I tools/tests/test_mutgen.py
"""
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import cpp_ast  # noqa: E402
import mutate  # noqa: E402
import mutate_schemata  # noqa: E402
import mutgen  # noqa: E402

SRC = "\n".join([
    "// a comment with a call: Foo(1);",
    "void cFoo::Run(cBar *bar, uint32_t *total)",
    "{",
    "    if (!bar) return;",
    "    const uint32_t stride = bar->Stride();",
    "    uint32_t count = stride * 2;",
    "    mList.clear();",
    "    mRef.Reset();",
    "    bar->Begin();",
    "    *total = count;",
    "    for (uint32_t i = 0; i < count; ++i) {",
    "        mWords[2] = i / 3;",
    "    }",
    "    const float w = ((a * m[12] + b) + c);",
    "    lo = MinSS(lo, x);",
    "    hi = MinSS(hi, y);",
    "}",
    "",
    "void cFoo::Other()",
    "{",
    "    mList.clear();",
    "}",
])


def names(muts, kind):
    return [(m["line"], m["note"]) for m in muts if m["kind"] == kind]


class CommutingStores(unittest.TestCase):
    def skip(self, a, b):
        return mutgen.commuting_stores(a, b)

    def test_independent_plain_stores_skipped(self):
        self.assertTrue(self.skip("mNormal[0] = SubS(up, diagonal);", "mNormal[1] = SubS(MulS(diagonal, 0.0f), up);"))
        self.assertTrue(self.skip("const float up = SubS(h[a], h[b]);", "const float down = SubS(h[c], h[b]);"))
        self.assertTrue(self.skip("const float ex2 = AddS(ex, ex);", "mRoof.mHasEaves = 0;"))
        self.assertTrue(self.skip("out.x = static_cast<float>(a);", "out.y = float(b);"))
        self.assertTrue(self.skip("Foo(const Foo &) = delete;", "Foo &operator=(const Foo &) = delete;"))

    def test_order_visible_kept(self):
        self.assertFalse(self.skip("mA = Get();", "mB = 1;"))                    # a call other than the pure helpers
        self.assertFalse(self.skip("mA = p->Get();", "mB = 1;"))                 # a method call
        self.assertFalse(self.skip("mA = 1;", "mA = 2;"))                        # the same location
        self.assertFalse(self.skip("mA = 1;", "mB = AddS(mA, 1.0f);"))           # reads the other's target
        self.assertFalse(self.skip("mA = 1;", "mB = AddS(this->mA, 1.0f);"))     # through this->
        self.assertFalse(self.skip("v.x = 1.0f;", "w = v;"))                     # the whole of the other's target
        self.assertFalse(self.skip("a[i] = 1;", "a[j] = 2;"))                    # may alias: non-literal indices
        self.assertFalse(self.skip("a[0] = 1;", "b = a[k];"))                    # may read it
        self.assertFalse(self.skip("p->x = 1;", "q->x = 2;"))                    # may alias through pointers
        self.assertFalse(self.skip("mX = 1;", "p->mX = 2;"))
        self.assertFalse(self.skip("i = 1;", "a[i] = 2;"))                       # an index of the other
        self.assertFalse(self.skip("mA += 1;", "mB = 2;"))                       # compound: reads its target
        self.assertFalse(self.skip("*p = 1;", "mB = 2;"))                        # a store through a pointer
        self.assertFalse(self.skip("const float t = AddS(a, b);", "mB = MulS(t, 2.0f);"))  # reads the declared local

    def test_disjoint_literal_parts_skipped(self):
        self.assertTrue(self.skip("mCorner[3][1] = SubS(mCorner[3][1], e);", "mCorner[1][1] = AddS(e, mCorner[1][1]);"))
        self.assertTrue(self.skip("c[1] = AddS(b[1], 0.0f);", "c[2] = AddS(b[2], 0.0f);"))
        self.assertTrue(self.skip("v.x = AddS(a.x, b.x);", "v.y = AddS(a.y, b.y);"))

    def test_generated_names_unchanged(self):
        src = "\n".join(["void F()", "{", "    mA = Get();", "    mB = Put();", "    mC[0] = AddS(x, y);",
                         "    mC[1] = AddS(x, z);", "    Call();", "}"])
        swaps = {m["name"] for m in mutgen.generate("src/x.cpp", src) if m["kind"] == "swap"}
        self.assertIn("gen-swap-L3", swaps)        # two calls
        self.assertNotIn("gen-swap-L5", swaps)     # two plain stores of different elements
        self.assertIn("gen-swap-L6", swaps)        # a store against a call


class Gen(unittest.TestCase):
    def setUp(self):
        self.muts = mutgen.generate("src/x.cpp", SRC)

    def test_every_old_is_unique_and_changes(self):
        for m in self.muts:
            self.assertEqual(SRC.count(m["old"]), 1, m["name"])
            self.assertNotEqual(m["old"], m["new"], m["name"])
            self.assertEqual(SRC.replace(m["old"], m["new"]).count("\n"), SRC.count("\n"), m["name"])

    def test_swaps(self):
        swaps = [line for line, _ in names(self.muts, "swap")]
        self.assertIn(7, swaps)       # clear against Reset
        self.assertIn(8, swaps)       # Reset against Begin
        self.assertIn(9, swaps)       # a call against a store through a pointer
        self.assertNotIn(5, swaps)    # the next line uses what this one declares
        self.assertNotIn(15, swaps)   # two stores of locals through a min: nothing to order
        self.assertNotIn(4, swaps)    # an early exit is not swapped

    def test_drops_and_exits(self):
        drops = dict(names(self.muts, "drop"))
        self.assertEqual(drops[7], "call removed")
        self.assertEqual(drops[10], "store removed")
        self.assertNotIn(5, drops)    # a declaration is never dropped
        self.assertEqual(names(self.muts, "exit"), [(4, "early exit removed")])
        dropped = next(m for m in self.muts if m["kind"] == "drop" and m["line"] == 7)
        self.assertIn("    ;", dropped["new"].split("\n"))
        # The same statement in another function needs context to be unique.
        self.assertGreater(dropped["old"].count("\n"), 0)

    def test_bounds_literals_floats(self):
        self.assertIn((11, "`<` -> `<=`"), names(self.muts, "bound"))
        lits = [m for m in self.muts if m["kind"] == "literal"]
        self.assertTrue(any("mWords[3]" in m["new"] for m in lits))
        self.assertTrue(any("i / 4" in m["new"] for m in lits))
        floats = [m["new"] for m in self.muts if m["kind"] == "float"]
        self.assertTrue(any("(a * m[12] + (b + c))" in f for f in floats))
        self.assertTrue(any("MinSS(x, lo)" in f for f in floats))

    def test_keep_and_sample(self):
        only = mutgen.generate("src/x.cpp", SRC, keep={7, 8})
        self.assertTrue(only and all(m["line"] in (6, 7, 8) for m in only))
        self.assertEqual(mutgen.generate("src/x.cpp", SRC, kinds=("exit",))[0]["name"], "gen-exit-L4")
        few = mutgen.sample(self.muts, 6)
        self.assertEqual(len(few), 6)
        self.assertGreaterEqual(len({m["kind"] for m in few}), 5)


def gen(*body, kinds=mutgen.KINDS, head="void F()"):
    """The mutants of one function body, as {kind: [(line in the body, changed text)]}; each must parse."""
    text = "\n".join([head, "{", *("    " + b for b in body), "}"])
    out = {}
    for m in mutgen.generate("src/x.cpp", text, kinds):
        new = text.replace(m["old"], m["new"])
        assert text.count(m["old"]) == 1 and new != text
        assert not cpp_ast.parse_cpp(new).root.has_error, new
        out.setdefault(m["kind"], []).append((m["line"] - 2, new))
    return out


def lines_of(muts, kind):
    return [line for line, _ in muts.get(kind, [])]


class Syntax(unittest.TestCase):
    """What the parser sees and a line pattern doesn't."""

    def test_multi_line_statements(self):
        got = gen("routes->Add(first,", "            second);", "mCount =", "    first;", "if (first < second &&",
                  "    second > third)", "    return;", "Done();")
        self.assertEqual(lines_of(got, "drop"), [1, 3, 8])
        self.assertIn("{\n    ;\n    mCount =", got["drop"][0][1])
        self.assertEqual(lines_of(got, "swap"), [1])
        self.assertIn("    mCount =\n        first;\n    routes->Add(first,\n                second);", got["swap"][0][1])
        self.assertEqual(lines_of(got, "exit"), [5])
        self.assertEqual(lines_of(got, "bound"), [5, 5, 6])

    def test_strings_and_comments_are_left_alone(self):
        got = gen('Log("a < b && c; x[3] * 4");  // Reset(); y[5] < 2', "/* Old(); */", 'if (Is("(a > b")) Go();')
        self.assertEqual(set(got), {"drop"})
        self.assertEqual(lines_of(got, "drop"), [1, 3])
        self.assertIn("    ;  // Reset(); y[5] < 2", got["drop"][0][1])

    def test_templates_types_and_sizes_are_no_operands(self):
        got = gen("Call<Fn, 3>(p);", "std::array<int, 4> a;", "uint8_t buffer[16];", "static_assert(sizeof(a) == 4 * 4);",
                  "use(sizeof(int[3]));", "if (As<A>(p)->Get<B>() > limit) Go(a[2]);")
        self.assertEqual(lines_of(got, "literal"), [6])
        self.assertEqual(lines_of(got, "bound"), [6])
        self.assertIn("->Get<B>() >= limit", got["bound"][0][1])

    def test_swap_barriers(self):
        swaps = lambda *b: lines_of(gen(*b, kinds=("swap",)), "swap")  # noqa: E731
        self.assertEqual(swaps("A();", "B();"), [1])
        self.assertEqual(swaps("A();", "// why", "", "B();"), [1])
        self.assertEqual(swaps("A();", "const int x = Get();", "B();"), [])
        self.assertEqual(swaps("Foo foo(1);", "B();"), [])
        self.assertEqual(swaps("A();", "if (x) y();", "B();"), [])
        self.assertEqual(swaps("A();", "return B();"), [])
        self.assertEqual(swaps("A();", "#if X", "B();", "#endif"), [])
        self.assertEqual(swaps("if (x) A();", "B();"), [])
        self.assertEqual(swaps("A();", "A();"), [])
        self.assertEqual(swaps("low = first;", "high = low;"), [1])  # the second reads what the first stores
        self.assertEqual(swaps("low = first;", "high = first;"), [])

    def test_exits(self):
        got = gen("if (a) return 1;", "if (b) { return 2; }", "if (T *p = f()) return 3;", "if (c) return 4; else g();",
                  "if (d) { g(); return 5; }", "return 6;", kinds=("exit",), head="int F()")
        self.assertEqual(lines_of(got, "exit"), [1, 2, 3])
        self.assertIn("{\n    ;\n    if (b)", got["exit"][0][1])
        self.assertIn("if (b) { ; }", got["exit"][1][1])
        self.assertIn("if (T *p = f()) ;", got["exit"][2][1])

    def test_literals_and_floats(self):
        got = gen("x = y * 0.5f + z[2u] + (w << 0x10);", "s = (a + b) + c;", "n = (a + 1) + c;",
                  "m = std::max(f(a, b), c);", "SetTerminal(a, b);", "constexpr int k = n * 2;")
        self.assertEqual(lines_of(got, "literal"), [1, 1])
        self.assertTrue(any("y * 1.5f" in t for _, t in got["literal"]) and any("z[3u]" in t for _, t in got["literal"]))
        self.assertEqual(lines_of(got, "float"), [2, 4])
        self.assertIn("s = a + (b + c);", got["float"][0][1])
        self.assertIn("std::max(c, f(a, b))", got["float"][1][1])

    def test_only_code_that_runs(self):
        text = "struct S {\n    int a[4];\n    S() : b(c[1]) {}\n    S(const S &) = delete;\n    S &operator=(const S &) = delete;\n};\n"
        self.assertEqual([(m["kind"], m["line"]) for m in mutgen.generate("src/x.cpp", text)], [("literal", 3)])

    def test_unicode_before_the_edit(self):
        got = gen('Log("\u00e9\u20ac"); /* \u00e9 */ if (a < b) Go();')
        self.assertIn("if (a <= b) Go();", got["bound"][0][1])

    def test_mutants_fit_one_schemata_build(self):
        text = "\n".join(["int F(int a, int b)", "{", "    const int first = Get(a[1],", "        b);", "    Reset();",
                          "    mCount = first;", "    if (a < b &&", "        b > 1) { return 2; }",
                          "    for (int i = 0; i < b; ++i) mTotal += i / 3;", "    Go(first,", "       b);", "    return 1;", "}"])
        muts = mutgen.generate("src/x.cpp", text)
        self.assertGreaterEqual(len(muts), 12)
        for m in muts:
            self.assertIsNotNone(mutate_schemata.plan_mutant(text, [(m["old"], m["new"])], 1), m["name"])



class Screening(unittest.TestCase):
    """What each mutant says it is, and the labels of the sampling policies: data only, no mutant is left out."""

    CODE = ("void cFoo::Set(int a, int b)\n{\n    if (a < 1) return;\n    if (a > 2 && b) mA = 1;\n    Call();\n    Other();\n"
            "    mB = mTable[3];\n    mC = b << 2;\n    while (a) {\n        if (b) break;\n        Next();\n    }\n}\n"
            "int cFoo::Get(int i)\n{\n    return mTable[4];\n}\nint cFoo::Get()\n{\n    return mTable[5];\n}\n")

    def muts(self, code=CODE):
        return mutgen.generate("src/a/cFoo.cpp", code)

    def records(self, count, operator="bound", qual="f", **more):
        return [{"file": "src/a.cpp", "id": f"{operator}{qual}{n}", "operator": operator, "body": {"qual": qual, "lines": [1, 9]},
                 **more} for n in range(count)]

    def test_display_operator_subtype_and_body(self):
        muts = self.muts()
        self.assertTrue(all(m["display"] == "cFoo-" + m["name"] and m["operator"] == m["kind"] for m in muts))
        kinds = {(m["line"], m["subtype"]) for m in muts}
        for want in ((3, "bound-cmp"), (3, "exit-return"), (4, "bound-cmp"), (4, "bound-logic"), (5, "drop-call"), (5, "swap"),
                     (7, "drop-store"), (7, "literal-index"), (8, "literal-scale"), (10, "exit-break")):
            self.assertIn(want, kinds)
        self.assertTrue({m["subtype"] for m in muts} <= set(mutgen.SUBTYPES))
        by_line = {m["line"]: m["body"] for m in muts}
        self.assertEqual(by_line[5], {"qual": "cFoo::Set", "lines": [1, 13]})
        self.assertEqual(by_line[16], {"qual": "cFoo::Get", "lines": [14, 17]})
        self.assertEqual(by_line[20], {"qual": "cFoo::Get", "lines": [18, 21], "overload": 1})

    def test_float_operands(self):
        body = "float a; int i, unsigned j; const float &c; size_t n;"
        for text, want in (("min(a, x)", "float"), ("(x + 1.5f)", "float"), ("MinSS(x, y)", "float"), ("i", "integral"),
                           ("i + n", "integral"), ("i + x", "unknown"), ("p->i", "unknown"), ("Get(i)", "unknown"), ("c", "float")):
            self.assertEqual(mutgen.operands_of(text, body), want, text)
        float_mutant = [m for m in self.muts("float f(float a, float b, float c)\n{\n    return (a + b) + c;\n}\n")]
        self.assertEqual([(m["subtype"], m["operands"]) for m in float_mutant], [("float-assoc", "float")])

    def picks(self, records, policy, seed="s", earlier=()):
        labels = mutgen.screen_labels(records, seed, earlier)
        self.assertEqual(set(labels), {(m["file"], m["id"]) for m in records})  # every mutant is labelled
        return [m for m in records if labels[(m["file"], m["id"])][policy]]

    def test_four_and_eight_go_round_the_operators_in_each_body(self):
        records = [m for op in mutgen.KINDS for m in self.records(5, op)] + self.records(2, "swap", "g")
        four = self.picks(records, "four_then_expand_init")
        self.assertEqual(sorted(m["operator"] for m in four if m["body"]["qual"] == "f"), ["bound", "drop", "exit", "literal"])
        self.assertEqual(len([m for m in four if m["body"]["qual"] == "g"]), 2)
        eight = [m["operator"] for m in self.picks(records, "eight_then_expand_init") if m["body"]["qual"] == "f"]
        self.assertEqual({op: eight.count(op) for op in mutgen.KINDS},
                         {"bound": 2, "exit": 2, "drop": 1, "literal": 1, "swap": 1, "float": 1})

    def test_tiers(self):
        records = [m for op in ("drop", "exit", "bound", "literal", "swap") for m in self.records(3, op)]
        records += [*self.records(1, "float", "f", operands="float"),
                    *[{**m, "id": m["id"] + "i"} for m in self.records(1, "float", "f", operands="integral")],
                    *[{**m, "id": m["id"] + "u"} for m in self.records(1, "float", "f", operands="unknown")]]
        for policy in ("tiers_init", "tiers_then_expand_init"):
            picked = self.picks(records, policy)
            ops = [m["operator"] for m in picked]
            self.assertEqual((ops.count("drop"), ops.count("exit"), ops.count("swap"), ops.count("bound") + ops.count("literal")),
                             (3, 3, 1, 2))
            self.assertEqual([m["operands"] for m in picked if m["operator"] == "float"], ["float", "unknown"])

    def test_the_seed_decides_and_the_order_of_the_list_does_not(self):
        records = self.records(40)
        ids = lambda seed, rs: {m["id"] for m in self.picks(rs, "four_then_expand_init", seed)}  # noqa: E731
        self.assertEqual(ids("one", records), ids("one", records[::-1]))
        self.assertGreater(len({frozenset(ids(str(n), records)) for n in range(8)}), 4)

    def test_earlier_picks_count_against_the_bodys_share(self):
        first, more = self.records(3), [{**m, "id": "new" + m["id"]} for m in self.records(5)]
        labels = mutgen.screen_labels(first, "s")
        done = [{**m, "screen_labels": labels[(m["file"], m["id"])]} for m in first]
        self.assertEqual(len(self.picks(more, "four_then_expand_init", earlier=done)), 1)
        self.assertEqual(len(self.picks(more, "tiers_init", earlier=done)), 0)

    def test_the_file_written_has_every_mutant_with_its_labels(self):
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder).resolve()
            (folder / "cFoo.cpp").write_text(self.CODE, encoding="utf-8")

            def run(*args):
                with mock.patch.object(sys, "argv", ["mutgen.py", "cFoo.cpp", "--full", "--out", str(folder / "out.json"), *args]), \
                        mock.patch.object(mutgen.Path, "cwd", return_value=folder), redirect_stdout(io.StringIO()):
                    mutgen.main()
                return json.loads((folder / "out.json").read_text(encoding="utf-8"))

            muts = run()
            self.assertEqual(len(muts), len(self.muts()))
            self.assertTrue(all(set(m["screen_labels"]) == set(mutgen.SCREEN_POLICIES) for m in muts))
            self.assertEqual(len({m["screen_seed"] for m in muts}), 1)
            self.assertNotEqual(run()[0]["screen_seed"], muts[0]["screen_seed"])  # nothing predictable
            self.assertEqual(run("--screen-seed", "x"), run("--screen-seed", "x"))
            (folder / "build").mkdir()
            (folder / "build/.mutate-stamp.json").write_text('{"version": 4, "runs": [], "screen": {"seed": "locked"}}')
            self.assertEqual(run()[0]["screen_seed"], "locked")


class LightList(unittest.TestCase):
    """Option A': the tool picks 1, 2 or 4 candidates of each function by how many it has, by a hash and nothing else."""

    def ms(self, qual="f", file="src/a.cpp", **counts):
        return [{"file": file, "old": f"{qual}.{op}{n};", "new": ";", "operator": op, "subtype": op, "line": n, "body": {"qual": qual, "lines": [1, 9]}}
                for op, count in counts.items() for n in range(count)]

    def ops(self, **counts):
        return sorted(m["operator"] for m in mutgen.light_picks(self.ms(**counts)))

    def test_how_many_and_which(self):
        self.assertEqual(self.ops(swap=1, bound=1, exit=1, drop=1), ["drop"])
        self.assertEqual(self.ops(swap=1, bound=1, exit=1), ["exit"])
        self.assertEqual(self.ops(swap=2, bound=1), ["bound"])
        self.assertEqual(self.ops(literal=1), ["literal"])
        self.assertEqual(self.ops(drop=5), ["drop", "drop"])
        self.assertEqual(self.ops(drop=4, bound=1), ["bound", "drop"])
        self.assertEqual(self.ops(drop=5, exit=1, bound=2), ["drop", "exit"])
        self.assertEqual(self.ops(swap=3, literal=3), ["literal", "swap"])
        self.assertIn(self.ops(drop=3, exit=3, bound=2, swap=1), [["bound", "drop", "exit", "swap"]])
        self.assertEqual(len(self.ops(drop=30)), 4)
        self.assertEqual(self.ops(drop=9, exit=8, bound=9, literal=5), ["bound"] + ["drop"] * 9 + ["exit"] * 8 + ["literal"])

    def test_the_source_alone_decides(self):
        ms = self.ms(drop=20) + self.ms("g", drop=4)
        got = mutgen.light_list(ms)
        self.assertEqual({m["old"] for m in got}, {m["old"] for m in mutgen.light_list(ms[::-1])})
        self.assertEqual([m for m in got if m["body"]["qual"] == "g"], mutgen.light_list(self.ms("g", drop=4)))  # f doesn't matter
        moved = [{**m, "line": m["line"] + 100, "body": {**m["body"], "lines": [101, 109]}} for m in ms]
        self.assertEqual([m["old"] for m in mutgen.light_list(moved)], [m["old"] for m in got])
        first = {mutgen.light_picks(self.ms(q, drop=4))[0]["line"] for q in "abcdefghijkl"}
        self.assertGreater(len(first), 1)  # not always the first of its function
        self.assertEqual(mutgen.light_list(ms, {("src/a.cpp", "f", 0)}), mutgen.light_list(self.ms("g", drop=4)))

    def test_never_an_equivalent_exchange_and_a_shared_build_first(self):
        minmax = [{**m, "subtype": "float-minmax", "operands": "integral"} for m in self.ms(float=2)]
        self.assertEqual(mutgen.light_picks(minmax), [])
        self.assertEqual(mutgen.draw_omitted(minmax, [], 6, "s"), ([], 0))
        for apart in range(4):
            ms = [{**m, "shares_build": m["line"] == apart} for m in self.ms(drop=4)]
            self.assertEqual([m["line"] for m in mutgen.light_picks(ms)], [apart])

    def test_the_coordinators_draw(self):
        ms = [m for q in "abcdefgh" for m in self.ms(q, drop=4)]
        light = mutgen.light_list(ms)
        draw = lambda seed, n=6, exclude=(): mutgen.draw_omitted(ms, light, n, seed, exclude)  # noqa: E731
        got, pool = draw("one")
        self.assertEqual((len(got), pool), (6, 24))
        self.assertFalse([m for m in got if m in light])
        self.assertEqual(len({m["body"]["qual"] for m in got}), 6)  # one a function
        self.assertEqual(got, draw("one")[0])
        self.assertGreater(len({json.dumps(draw(str(n))[0]) for n in range(5)}), 3)
        ran = {(m["file"], mutgen.evidence.mutant_id(m["file"], [[m["old"], m["new"]]])) for m in got}
        other, left = draw("one", exclude=ran)
        self.assertEqual(left, 18)
        self.assertFalse([m for m in other if m in got])
        self.assertEqual(len(draw("one", 100)[0]), 24)

    CODE = ("int cFoo::Get()\n{\n    return mA;\n}\n"
            "void cFoo::Forward(int a)\n{\n    Call(a);\n}\n"
            "void cFoo::Go(int a)\n{\n    if (a < 1) return;\n    First();\n    Second(a);\n}\n"
            "bool cFoo::Read(int a)\n{\n    if (!Open(a)) return false;\n    Take(a);\n    Close();\n    return true;\n}\n"
            "int cFoo::Bits(int a)\n{\n    int b = a & 4;\n    return b ^ 1;\n}\n"
            "namespace FooAdapters {\nvoid __fastcall Go(cFoo *self, void *, int a)\n{\n    self->Go(a);\n}\n}\n")

    def run_main(self, *args, code=CODE):
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder).resolve()
            (folder / "cFoo.cpp").write_text(code, encoding="utf-8")
            (folder / "lane.json").write_text(json.dumps(getattr(self, "lane", [])), encoding="utf-8")
            out = io.StringIO()
            with mock.patch.object(sys, "argv", ["mutgen.py", "cFoo.cpp", "--out", str(folder / "out.json"),
                                                 *(a.replace("LANE", str(folder / "lane.json")) for a in args)]), \
                    mock.patch.object(mutgen.Path, "cwd", return_value=folder), redirect_stdout(out):
                mutgen.main()
            return json.loads((folder / "out.json").read_text(encoding="utf-8")), out.getvalue()

    def test_the_default_is_the_light_list(self):
        muts, out = self.run_main()
        self.assertEqual([m["body"]["qual"] for m in muts], ["cFoo::Go", "cFoo::Go", "cFoo::Read"])  # no getter, forwarder, adapter
        self.assertEqual(sorted(m["operator"] for m in muts), ["drop", "drop", muts[0]["operator"]])
        self.assertNotIn("screen_labels", muts[0])
        self.assertIn("without a candidate, write one by hand for each that is newly verified: cFoo::Bits\n", out)
        self.assertIn("take those with --full: cFoo::Read\n", out)
        self.assertEqual(muts, self.run_main()[0])
        self.assertGreater(len(self.run_main("--full")[0]), 6)

    def test_every_mutant_of_a_function_after_a_gap(self):
        muts, _ = self.run_main("--full", "--function", "Go")
        self.assertEqual({m["body"]["qual"] for m in muts}, {"cFoo::Go", "Go"})
        self.assertEqual({m["body"]["qual"] for m in self.run_main("--full", "--function", "cFoo::Go,cFoo::Read")[0]},
                         {"cFoo::Go", "cFoo::Read"})
        with self.assertRaises(SystemExit), redirect_stderr(io.StringIO()):
            self.run_main("--full", "--function", "cFoo::Gone")

    def test_a_draw_leaves_out_what_the_lane_ran(self):
        light = self.run_main()[0]
        everything, _ = self.run_main("--draw-omitted", "100")
        self.assertFalse([m for m in everything if m["old"] in {x["old"] for x in light} and m in light])
        self.assertFalse([m for m in everything if m["body"]["qual"] == "Go"])  # an adapter: no test reaches it
        self.lane = everything[:2]
        left, out = self.run_main("--coordinator-draw", "100", "--exclude", "LANE")
        self.assertEqual(left, everything[2:])
        self.assertIn(f"only {len(left)} of the 100 asked for", out)
        file = everything[0]["file"]
        ids = [{"file": file, "id": mutgen.evidence.mutant_id(file, [[m["old"], m["new"]]])} for m in everything[:3]]
        self.lane = {"version": 4, "runs": [{"mutants": ids[:1]}], "plans": [{"mutants": ids[1:]}]}
        self.assertEqual(self.run_main("--draw-omitted", "100", "--exclude", "LANE")[0], everything[3:])

    def test_switches_that_do_not_go_together(self):
        for args in (("--max", "40"), ("--full", "--draw-omitted", "6"), ("--draw-omitted", "0"), ("--exclude", "LANE"),
                     ("--draw-seed", "x"), ("--draw-omitted", "6", "--exclude", "nowhere.json")):
            with self.subTest(args), self.assertRaises(SystemExit), redirect_stderr(io.StringIO()):
                self.run_main(*args)


class Changed(unittest.TestCase):
    """mutgen.py --diff BASE without files."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name).resolve()
        body = "int {}(int a)\n{{\n    if (a < {}) return 1;\n    return 0;\n}}\n"
        self.git("init", "-q", "-b", "main")
        self.put("src/a.cpp", body.format("A", 3))
        self.put("src/wide.h", "inline " + body.format("W", 3))
        self.put("src/hook/tables/a.cpp", body.format("H", 3))
        self.commit()
        self.git("checkout", "-q", "-b", "lane")
        self.put("src/a.cpp", body.format("A", 4))
        self.put("src/wide.h", "inline " + body.format("W", 4))
        self.put("src/hook/tables/a.cpp", body.format("H", 4))
        self.commit()
        self.put("src/new.cpp", body.format("N", 5))  # untracked

    def put(self, name, text):
        (self.root / name).parent.mkdir(parents=True, exist_ok=True)
        (self.root / name).write_text(text, encoding="utf-8")

    def git(self, *args):
        subprocess.run(["git", "-C", str(self.root), "-c", "user.name=t", "-c", "user.email=t@t", *args], check=True,
                       capture_output=True)

    def commit(self):
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "x")

    def run_main(self, *args, dependents=101):
        out, here = io.StringIO(), os.getcwd()
        os.chdir(self.root)
        try:
            with mock.patch.object(mutgen, "ROOT", self.root), mock.patch.object(sys, "argv", ["mutgen.py", "--out", str(self.root / "out.json"), *args]), \
                    mock.patch.object(mutate, "header_fanout", lambda root, hs, roots=None: {h: (dependents, "x") for h in hs}), \
                    redirect_stdout(out):
                mutgen.main()
        finally:
            os.chdir(here)
        return out.getvalue(), sorted({m["file"] for m in json.loads((self.root / "out.json").read_text())})

    def test_a_wide_header_is_skipped_unless_asked_for(self):
        out, files = self.run_main("--diff", "main")
        self.assertEqual(files, ["src/a.cpp", "src/new.cpp"], out)
        self.assertEqual(out.count("mutgen: skipped src/wide.h: 101 dependent .cpp files"), 1)
        with_header = ["src/a.cpp", "src/new.cpp", "src/wide.h"]
        for args, dependents in ((("--diff", "main", "--allow-wide-headers"), 101), (("--diff", "main"), 100)):
            out, files = self.run_main(*args, dependents=dependents)
            self.assertEqual(files, with_header)
            self.assertNotIn("skipped", out)
        self.assertEqual(self.run_main("src/wide.h", "--diff", "main")[1], ["src/wide.h"])

    def test_no_files_and_no_base(self):
        for args in ((), ("--lines", "1-3", "--diff", "main"), ("--diff", "nowhere")):
            with self.assertRaises(SystemExit), redirect_stderr(io.StringIO()):
                self.run_main(*args)


if __name__ == "__main__":
    unittest.main()
