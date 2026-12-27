#!/usr/bin/env python3
"""Tests for mutant schemata (tools/mutate_schemata.py and its use in tools/mutate.py): which edits are rewritten into a
runtime branch and which stay classic, the compile-error and baseline fallbacks, the timing split in the result lines,
Evidence v4 parity with classic runs and the restore of the sources. Builds and test runs are fakes: nothing compiles.

Run: tools/py -I tools/tests/test_mutate_schemata.py
"""
import io
import json
import os
import re
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import evidence  # noqa: E402
import mutate as M  # noqa: E402
import mutate_schemata as S  # noqa: E402

M.SELECTIVE_DEFAULT = False  # these run on the real checkout's tests/; test_selective_difftest.py has the choice of runner

BODY = """#include "a.h"
#include "b.h"

struct Foo {
    int mA, b;
    Foo() : mA(0), b(1) {}
};

int f(int a, int b)
{
    // clamp first
    int x = 1;
    constexpr int kConst = 7;
    static int sVal = 7;
    int &ref = x;
    if (a < 3 && b) {
        y = a + 1;
    }
    if (a) return 5;
    x = a - 2;
    for (int i = 0; i < b; ++i) z += i;
    switch (a) {
    case 1: w = 1; break;
    }
    Call(a, b);
    s = "text";
}
"""


def boolean(new, old, k=3):
    return f"((ts2_active_mutant_id == {k}) ? static_cast<bool>({new}) : static_cast<bool>({old}))"


def typed(kind, new, old, k=3):
    return f"((ts2_active_mutant_id == {k}) ? ts2_as<{kind}>({new}) : ts2_as<{kind}>({old}))"


def choice(new, old, k=3):
    return f"((ts2_active_mutant_id == {k}) ? {new} : {old})"


def plan(old, new, text=BODY, k=3):
    s = text.find(old)
    assert s >= 0 and text.count(old) == 1, old
    return S.plan_edit(text, s, s + len(old), new, k)


class Eligibility(unittest.TestCase):
    def test_condition_edit_widens_to_the_whole_condition(self):
        s, e, rep = plan("a < 3", "a <= 3")
        self.assertEqual(BODY[s:e], "a < 3 && b")
        self.assertEqual(rep, boolean("a <= 3 && b", "a < 3 && b"))

    def test_statement_edit_wraps_the_whole_statement(self):
        s, e, rep = plan("a + 1", "a - 1")
        self.assertEqual(BODY[s:e], "y = a + 1;")
        self.assertEqual(rep, "if (ts2_active_mutant_id == 3) { y = a - 1; } else { y = a + 1; }")

    def test_return_and_unbraced_if_statements(self):
        self.assertIn("{ if (a) return 6; } else { if (a) return 5; }", plan("return 5", "return 6")[2])
        self.assertIn("{ x = a + 2; } else { x = a - 2; }", plan("x = a - 2;", "x = a + 2;")[2])

    def test_a_deleted_statement_leaves_an_empty_branch(self):
        self.assertIn("{ ; } else { Call(a, b); }", plan("Call(a, b);", "")[2])

    def test_leading_comment_lines_stay_outside_the_wrapper(self):
        text = "void g()\n{\n    // note\n    x = 1;\n}\n"
        s, e, rep = plan("x = 1;", "x = 2;", text)
        self.assertEqual(text[s:e], "x = 1;")
        # tree-sitter parses the comment as a separate node, so `;` inside a comment never breaks eligibility
        text2 = "void g()\n{\n    // note; more\n    x = 1;\n}\n"
        s2, e2, rep2 = plan("x = 1;", "x = 2;", text2)
        self.assertEqual(text2[s2:e2], "x = 1;")
        self.assertEqual(rep2, "if (ts2_active_mutant_id == 3) { x = 2; } else { x = 1; }")

    def test_new_ast_forms_are_eligible(self):
        # Local non-constexpr initializer RHS
        s, e, rep = plan("int x = 1;", "int x = 2;")
        self.assertEqual(BODY[s:e], "1")
        self.assertEqual(rep, typed("int", "2", "1"))
        # Local `constexpr` inside a function becomes `const` + ternary
        s, e, rep = plan("constexpr int kConst = 7;", "constexpr int kConst = 8;")
        self.assertEqual(BODY[s:e], "constexpr int kConst = 7;")
        self.assertEqual(rep, f"const int kConst = {typed('int', '8', '7')};")
        # Constructor member initializer argument
        s, e, rep = plan("mA(0)", "mA(9)")
        self.assertEqual(BODY[s:e], "0")
        self.assertEqual(rep, typed("decltype(mA)", "9", "0"))
        # `for` condition clause
        s, e, rep = plan("i < b", "i <= b")
        self.assertEqual(BODY[s:e], "i < b")
        self.assertEqual(rep, boolean("i <= b", "i < b"))
        # String literal & trailing comment
        self.assertIn('{ s = "other"; } else { s = "text"; }', plan('s = "text";', 's = "other";')[2])
        # Statement inside a case branch
        self.assertIn("{ w = 2; } else { w = 1; }", plan("w = 1;", "w = 2;")[2])
        # Unbraced loop body wrapped in braces
        self.assertEqual(plan("z += i;", "z -= i;")[2], "{ if (ts2_active_mutant_id == 3) { z -= i; } else { z += i; } }")

    def test_two_statement_swap_and_shared_prefix_line_deletion(self):
        text = "void g()\n{\n    mCriteria = 0;\n    mSpecies = 0;\n}\n"
        # Shared leading `m` when deleting one line stays a single-statement rewrite
        p = S.plan_mutant(text, [("    mCriteria = 0;\n    mSpecies = 0;\n", "    mSpecies = 0;\n")], 4)
        self.assertIsNotNone(p)
        self.assertEqual(text[p[0][0]:p[0][1]], "mCriteria = 0;")
        self.assertEqual(p[0][2], "if (ts2_active_mutant_id == 4) { ; } else { mCriteria = 0; }")
        # Swapping two adjacent declaration-free statements wraps the slice
        p2 = S.plan_mutant(text, [("    mCriteria = 0;\n    mSpecies = 0;", "    mSpecies = 0;\n    mCriteria = 0;")], 5)
        self.assertIsNotNone(p2)
        self.assertIn("if (ts2_active_mutant_id == 5)", p2[0][2])
        # Swapping with a declaration stays classic
        text_decl = "void g()\n{\n    Foo();\n    const int n = 1;\n}\n"
        self.assertIsNone(S.plan_mutant(text_decl, [("    Foo();\n    const int n = 1;", "    const int n = 1;\n    Foo();")], 6))

    def test_msvc_calling_convention_and_trailing_comment_drop(self):
        text = 'void *__fastcall Del(void *p, void *, unsigned flags)\n{\n    WantSkip(p, \',\'); // "Version"\n    if (flags & 1) ::operator delete(p, 8);\n}\n'
        p1 = S.plan_mutant(text, [("flags & 1", "flags & 2")], 1)
        self.assertIsNotNone(p1)
        p2 = S.plan_mutant(text, [('WantSkip(p, \',\'); // "Version"', ";")], 2)
        self.assertIsNotNone(p2)

    def test_not_eligible_stays_classic(self):
        cases = {
            "static local declaration": ("static int sVal = 7;", "static int sVal = 8;"),
            "reference declaration": ("int &ref = x;", "int &ref = a;"),
            "case label value": ("case 1:", "case 2:"),
            "signature": ("int f(int a, int b)", "int f(int a, int c)"),
            "block": ("if (a < 3 && b) {\n        y = a + 1;\n    }", "if (a < 3) {\n        y = a + 2;\n    }"),
            "preprocessor": ('#include "b.h"', '#include "c.h"'),
            "two statements with non-simple": (
                "x = a - 2;\n    for (int i = 0; i < b; ++i) z += i;",
                "x = 0;\n    for (int i = 0; i <= b; ++i) z += i;",
            ),
            "brace in new": ("x = a - 2;", "{ x = 0; }"),
            "declaration made by the mutant": ("x = a - 2;", "int x = 0;"),
        }
        for name, (old, new) in cases.items():
            self.assertIsNone(plan(old, new), name)

    def test_a_following_else_wraps_in_braces(self):
        text = "void g()\n{\n    if (a) x = 1;\n    else x = 2;\n}\n"
        self.assertEqual(plan("x = 1;", "x = 3;", text)[2], "{ if (ts2_active_mutant_id == 3) { x = 3; } else { x = 1; } }")
        self.assertEqual(plan("x = 2;", "x = 4;", text)[2], "{ if (ts2_active_mutant_id == 3) { x = 4; } else { x = 2; } }")

    def test_condition_with_declaration_or_init(self):
        # C++17 `if (init; cond)` has a plain expression condition and IS eligible
        text = "void g()\n{\n    if (int n = f(); n > 3) {\n        h();\n    }\n}\n"
        s, e, rep = plan("n > 3", "n > 4", text)
        self.assertEqual(text[s:e], "n > 3")
        self.assertEqual(rep, boolean("n > 4", "n > 3"))
        # A declaration as the condition: its initialiser, converted to the type it names (`auto` and classes stay classic)
        text2 = "void g()\n{\n    if (int n = f()) {\n        h();\n    }\n}\n"
        self.assertEqual(plan("f()", "f2()", text2)[2], typed("int", "f2()", "f()"))
        for kind in ("auto", "auto *", "cFoo", "const int &"):
            self.assertIsNone(plan("f()", "f2()", text2.replace("int n", f"{kind} n")), kind)
        # Trailing // comment on a 2-statement swap is eligible
        text3 = "void g()\n{\n    a = 1;\n    b = 2; // note\n}\n"
        p3 = S.plan_mutant(text3, [("    a = 1;\n    b = 2; // note", "    b = 2; // note\n    a = 1;")], 7)
        self.assertIsNotNone(p3)

    def test_plan_mutant_needs_one_match_and_every_edit_eligible(self):
        self.assertIsNone(S.plan_mutant(BODY, [("a", "b")], 1))  # many matches
        self.assertIsNone(S.plan_mutant(BODY, [("zzz", "b")], 1))
        self.assertIsNone(S.plan_mutant(BODY, [("x = a - 2;", "x = a - 2;")], 1))  # no change
        two = S.plan_mutant(BODY, [("a < 3", "a > 3"), ("a + 1", "a * 1")], 5)
        self.assertEqual(len(two), 2)
        self.assertIsNone(S.plan_mutant(BODY, [("a < 3", "a > 3"), ("b)", "c)")], 5))  # both widen to one condition
        self.assertIsNone(S.plan_mutant(BODY, [("a < 3", "a > 3"), ("static int sVal = 7;", "static int sVal = 8;")], 5))

    def test_only_the_differing_middle_is_rewritten(self):
        p = S.plan_mutant(BODY, [("    if (a < 3 && b) {", "    if (!(a < 3) && b) {")], 2)
        self.assertEqual(len(p), 1)
        self.assertEqual(p[0][2], boolean("!(a < 3) && b", "a < 3 && b", k=2))


class TypeSafety(unittest.TestCase):
    """A ternary gives both branches one common type, so a rewrite must convert each branch on its own to the type the
    original code gives it, or stay classic (process review 5, section 2.2)."""

    def local(self, declaration, old, new):
        """The rewrite of old -> new in a local declaration, or None."""
        planned = plan(old, new, f"void Use(unsigned);\nvoid Use(int);\nvoid g()\n{{\n    {declaration}\n    Use(x);\n}}\n")
        return planned and planned[2]

    def test_auto_with_an_overload_after_it_is_classic(self):
        # `active ? 1 : 1u` is unsigned for both, so Use(unsigned) would run in the mutant too and it would survive;
        # on its own it calls Use(int).
        self.assertIsNone(self.local("auto x = 1u;", "1u", "1"))
        for declaration in ("const auto x = 1u;", "auto x(1u);", "decltype(auto) x = 1u;", "auto *x = Get(1u);",
                            "auto &&x = 1u;", "constexpr auto x = 1u;"):
            self.assertIsNone(self.local(declaration, "1u", "1"), declaration)

    def test_a_change_of_signedness_or_width_converts_each_branch_to_the_declared_type(self):
        self.assertEqual(self.local("uint32_t x = 1u;", "1u", "1"), typed("uint32_t", "1", "1u"))
        self.assertEqual(self.local("long long x = -1;", "-1", "0xffffffffu"), typed("long long", "0xffffffffu", "-1"))
        self.assertEqual(self.local("const std::uint16_t x = 1ul;", "1ul", "1ll"), typed("std::uint16_t", "1ll", "1ul"))
        # Lane 261223c: `active ? u : static_cast<int32_t>(u)` is unsigned, which changed the unmutated code itself.
        self.assertEqual(self.local("const double x = static_cast<int32_t>(u);", "static_cast<int32_t>(u)", "u"),
                         typed("double", "u", "static_cast<int32_t>(u)"))

    def test_float_double_and_int(self):
        self.assertEqual(self.local("float x = 0.1f * n;", "0.1f", "0.1"), typed("float", "0.1 * n", "0.1f * n"))
        self.assertEqual(self.local("double x = 1.0f;", "1.0f", "1"), typed("double", "1", "1.0f"))
        self.assertIsNone(self.local("auto x = 1.0f;", "1.0f", "1.0"))

    def test_pointers_and_null(self):
        self.assertEqual(self.local("const cFoo *x = p;", "= p", "= 0"), typed("const cFoo *", "0", "p"))
        self.assertEqual(self.local("cFoo **const x = nullptr;", "nullptr", "p"), typed("cFoo **", "p", "nullptr"))
        self.assertEqual(self.local("constexpr const char *x = kA;", "kA", "nullptr"),
                         f"const const char *x = {typed('const char *', 'nullptr', 'kA')};")
        self.assertIsNone(self.local("auto x = p;", "= p", "= nullptr"))

    def test_an_enum_or_typedef_is_left_to_the_compiler_and_a_class_is_classic(self):
        self.assertEqual(self.local("eMode x = kFirst;", "kFirst", "kSecond"), typed("eMode", "kSecond", "kFirst"))
        for declaration in ("cRZString x = 1u;", "std::string x = 1u;", "std::vector<int> x = 1u;", "cRZString x(1u);",
                            "int x[] = 1u;", "int (*x)(int) = 1u;", "const int &x = 1u;", "gz::cFoo x = 1u;",
                            "int x{1u};"):
            self.assertIsNone(self.local(declaration, "1u", "1"), declaration)
        self.assertIn("!__is_class(T)", S.DECL)
        self.assertEqual(S.DECL.count("\n"), 1)

    def test_safe_scalars_stay_in_the_batch(self):
        for kind in ("int", "bool", "unsigned int", "size_t", "std::size_t", "uint8_t", "float", "char"):
            self.assertEqual(self.local(f"{kind} x = 1;", "1", "2"), typed(kind, "2", "1"), kind)
        self.assertEqual(self.local("int x(1);", "1", "2"), typed("int", "2", "1"))

    def test_conditions_convert_each_branch_to_bool(self):
        text = "void g(cFoo *p)\n{\n    while (p) {\n        p = Next(p);\n    }\n}\n"
        self.assertEqual(plan("(p) {", "(0) {", text)[2], boolean("0", "p"))

    def test_constructor_arguments(self):
        text = "Foo::Foo() : cBase(1u), mCount(2u), mName(3u, 4), mList{5} {}\n"
        self.assertEqual(plan("2u", "2", text)[2], typed("decltype(mCount)", "2", "2u"))
        for old, new in (("1u", "1"), ("3u", "3"), ("5", "6u")):  # a base, an overloaded constructor, a braced list
            self.assertIsNone(plan(old, new, text), old)
        self.assertEqual(plan("5", "6", text)[2], choice("6", "5"))  # one type: the same constructor either way

    def test_whole_statements_mix_no_types(self):
        text = "void g()\n{\n    Use(1u);\n}\n"
        self.assertEqual(plan("1u", "1", text)[2], "if (ts2_active_mutant_id == 3) { Use(1); } else { Use(1u); }")

    def test_a_trailing_comment_would_swallow_the_branch(self):
        self.assertIsNone(self.local("int x = 1;", "1", "2 // two"))


def rewritten(old, new, text, shared=None):
    """(form, the text with the mutant's branches in place), or (None, why it stays classic)."""
    planned = S.plan_mutant_form(text, [(old, new)], 3, shared)
    if planned is None:
        return None, S.why_classic(text, [(old, new)], shared)
    for a, b, new_text in sorted(planned[1], reverse=True):
        text = text[:a] + new_text + text[b:]
    return planned[0], text


class ConstantForms(unittest.TestCase):
    """Constants with static storage: filled unconditionally (a second one beside the first), chosen only where used."""

    def test_a_constant_is_doubled_and_chosen_at_its_uses(self):
        text = "namespace\n{\nconstexpr int kA = 5;\n}\n\nint f(int x)\n{\n    if (x < kA) return kA; // kA\n    return x;\n}\n"
        form, out = rewritten("kA = 5", "kA = 6", text)
        self.assertEqual(form, "constant")
        self.assertIn("constexpr int kA = 5; constexpr decltype(kA) ts2_m3_kA = 6;\n", out)
        self.assertIn(f"if (x < {choice('ts2_m3_kA', 'kA')}) return {choice('ts2_m3_kA', 'kA')}; // kA", out)

    def test_static_storage_is_never_a_branch(self):
        for text in ("static const float kT[] = {1.0f, 2.0f};\nfloat f(int i)\n{\n    return kT[i];\n}\n",
                     "float f(int i)\n{\n    static constexpr float kT[2] = {1.0f, 2.0f};\n    return kT[i];\n}\n",
                     "static const char *const kT[] = {\"a\", \"b2.0f\"};\nconst char *f(int i)\n{\n    return kT[i];\n}\n"):
            form, out = rewritten("2.0f", "3.0f", text)
            self.assertEqual(form, "constant", text)
            self.assertNotIn("ts2_active_mutant_id", out[:out.index("return")])
            self.assertIn(f"return {choice('ts2_m3_kT', 'kT')}[i];", out)
        # `const` alone doesn't promise a constant: constinit makes the compiler refuse one that is filled at run time.
        self.assertIn("static constinit const decltype(kT) ts2_m3_kT = {1.0f, 3.0f};", rewritten(
            "2.0f", "3.0f", "static const float kT[] = {1.0f, 2.0f};\nfloat f(int i)\n{\n    return kT[i];\n}\n")[1])

    def test_one_of_several_declarators(self):
        text = "namespace {\nconstexpr int kA = 1, kB = 2, kC = 3;\n}\nint f() { return kA + kB; }\n"
        self.assertIn("kC = 3; constexpr decltype(kB) ts2_m3_kB = 4;", rewritten("kB = 2", "kB = 4", text)[1])

    def test_a_use_the_compiler_needs_keeps_it_classic(self):
        head = "namespace {\nconstexpr int kA = 5;\n}\n"
        for body in ("int f(int x) { switch (x) { case kA: return 1; } return 0; }", "int f() { int a[kA]; return a[0]; }",
                     "int f() { return g<kA>(); }", "int f() { static_assert(kA > 1); return kA; }",
                     "constexpr int f() { return kA; }", "int f() { static int s = kA; return s; }",
                     "int f() { constexpr int b = kA; return b; }", "int f(int x = kA) { return x; }",
                     "int f() { return sizeof(kA); }", "int f() { if constexpr (kA > 1) return 1; return 0; }",
                     "constexpr int kB = kA + 1;\nint f() { return kA; }", "struct S { int m = kA; };",
                     "#define TWICE (kA * 2)\nint f() { return TWICE; }", "int f() { int kA = 1; return kA; }",
                     "int f(int kA) { return kA; }", "int f(S s) { return s.kA; }", "int f() { return N::kA; }",
                     "int f() { auto [kA, b] = g(); return kA; }", "decltype(kA) f() { return kA; }", ""):
            form, why = rewritten("kA = 5", "kA = 6", head + body + "\n")
            self.assertIsNone(form, body)
            self.assertIn("static storage", why)

    def test_other_storage_types_and_lengths_stay_classic(self):
        use = "\nint f(int i) { return Use(kA, i); }\n"
        for old, new, text in (("5", "6", "int kA = 5;"), ("5", "6", "extern const int kA = 5;"),
                               ("5", "6", "constexpr auto kA = 5;"), ("5", "6", "inline constexpr int kA = 5;"),
                               ("5", "5, 6", "static const int kA[] = {4, 5};"), ("ab", "abc", 'static const char kA[] = "ab";'),
                               ("5", "6", "static const int &kA = 5;"), ("5", "6", "const int *kA = Get(5);"),
                               ("5", "6", "struct S { static constexpr int kA = 5; };")):
            self.assertIsNone(rewritten(old, new, text + use)[0], text)
        self.assertEqual(rewritten("ab", "ac", 'static const char kA[] = "ab";' + use)[0], "constant")

    def test_a_name_in_a_header_keeps_it_classic(self):
        text = "constexpr int kA = 5;\nint f() { return kA; }\n"
        self.assertIsNone(rewritten("5", "6", text)[0])  # nothing says whether a header declares it `extern`
        self.assertEqual(rewritten("5", "6", text, lambda name: False)[0], "constant")
        for text in (text, "namespace {\n" + text + "}\n", "enum { kA = 5 };\nint f() { return kA; }\n"):
            self.assertIsNone(rewritten("5", "6", text, lambda name: name == "kA")[0], text)

    def test_enumerators(self):
        text = "enum eMode { kFirst = 1, kSecond = 2, kThird };\nint f(int m) { return m == kFirst || m == kThird; }\n"
        form, out = rewritten("= 1", "= 7", text)
        self.assertEqual(form, "enumerator")
        self.assertIn(f"m == {choice('static_cast<decltype(kFirst)>(7)', 'kFirst')} ||", out)
        self.assertIsNone(rewritten("= 2", "= 7", text)[0])  # kThird counts on from it
        self.assertIsNone(rewritten("= 1", "= -1", text)[0])  # a sign or size could change the enumeration's type
        self.assertIsNone(rewritten("= 1", "= 7", text + "int g(int m) { switch (m) { case kFirst: return 1; } return 0; }")[0])
        self.assertIn("? decltype(kFirst){7} :", rewritten("= 1", "= 7", text.replace("eMode", "eMode : char"))[1])


class ExpressionForms(unittest.TestCase):
    def test_a_literal_of_the_same_type(self):
        text = "void g()\n{\n    auto r = Call(p, OLD);\n    r.Use();\n}\n"
        for old, new in (("true", "false"), ("7u", "9u"), ("0.5f", "0.25f"), ("'a'", "'b'"), ('"ab"', '"ac"'), ("0x10", "0x11")):
            self.assertEqual(rewritten(old, new, text.replace("OLD", old)),
                             ("literal", text.replace("OLD", choice(new, old))), old)
        for old, new in (("7u", "7"), ("0.5f", "0.5"), ("1", "true"), ("7", "3000000000"), ("0x7", "0x80000000"),
                         ("'a'", "97"), ('"ab"', '"abc"'), ('"ab"_id', '"ac"_id'), ("7", "x"), ("1", "-1"), ('"a" "b"', '"a" "c"')):
            self.assertIsNone(rewritten(old, new, text.replace("OLD", old))[0], old)
        # Above INT_MAX a decimal and a hexadecimal literal differ in type.
        self.assertIsNone(rewritten("4000000000", "0xf0000000", text.replace("OLD", "4000000000"))[0])
        self.assertIsNone(rewritten("5", "6", "void g()\n{\n    auto r = Call<5>();\n}\n")[0])
        self.assertIsNone(rewritten("5", "6", "void g()\n{\n    static auto r = Call(5);\n}\n")[0])

    def test_inside_a_named_cast(self):
        text = "void g(char *p)\n{\n    auto *q = reinterpret_cast<cFoo *>(p + 4);\n    q->Use();\n}\n"
        self.assertEqual(rewritten("p + 4", "p + 8", text)[1], text.replace(
            "reinterpret_cast<cFoo *>(p + 4)", choice("reinterpret_cast<cFoo *>(p + 8)", "reinterpret_cast<cFoo *>(p + 4)")))
        for kind in ("cFoo", "cFoo &", "decltype(auto)"):
            self.assertIsNone(rewritten("p + 4", "p", text.replace("cFoo *", kind))[0], kind)
        self.assertIsNone(rewritten("cFoo *", "cBar *", text)[0])  # the type itself

    def test_statements_after_a_case_label(self):
        text = "void g(int a)\n{\n    switch (a) {\n    case 1:\n        x = 1;\n        y = 2;\n        break;\n    }\n}\n"
        form, out = rewritten("x = 1;\n        y = 2;", "y = 2;\n        x = 1;", text)
        self.assertEqual(form, "case_slice")
        self.assertIn("case 1:\n        if (ts2_active_mutant_id == 3)", out)
        self.assertIsNone(rewritten("case 1:\n        x = 1;", "case 2:\n        x = 1;", text)[0])


SNIPPET = """
#include <cstdio>
#include <cstdlib>
#include <type_traits>

int ts2_active_mutant_id;

namespace
{
constexpr int kLimit = 5;
constexpr float kScale = 0.5f, kOffset = 2.0f;
static const short kTable[] = {1, 2, 3};
const char *const kNames[] = {"one", "two"};
enum eMode : unsigned char { kLow = 1, kHigh = 4 };
int Which(int) { return 1; }
int Which(unsigned) { return 2; }
int Which(eMode) { return 3; }
int Which(const short (&)[3]) { return 4; }
struct Pair { int a, b; };
Pair Make(int a, bool b) { return {a, b ? 10 : 20}; }
int Next(int n) { return n - 1; }
}

int Run(int n)
{
    static constexpr int kLocal[] = {7, 8};
    int sum = n < kLimit ? Which(kLimit) : 100;
    sum += static_cast<int>(n * kScale + kOffset) + kLocal[n & 1];
    for (short value : kTable) sum += value * Which(kTable);
    sum += kNames[n & 1][0] + (n == kHigh ? 50 : 0) + Which(kHigh);
    auto pair = Make(n, true);
    auto wide = static_cast<long long>(n + 3);
    if (int left = Next(n)) sum += left;
    switch (n) {
    case 2:
        sum += 3;
        sum *= 2;
        break;
    default:
        break;
    }
    return sum + pair.a * pair.b + static_cast<int>(wide);
}

int main(int argc, char **argv)
{
    ts2_active_mutant_id = argc > 1 ? atoi(argv[1]) : 0;
    for (int n = -2; n < 9; ++n) printf("%d ", Run(n));
}
"""


class AgainstClassic(unittest.TestCase):
    """The new forms compiled: each mutant of the shared build prints what its own classic build does, and no mutant what
    the unmutated program does. Skipped without the MSVC environment."""

    EDITS = {"constant": [("kLimit = 5", "kLimit = 6"), ("kOffset = 2.0f", "kOffset = 4.0f"), ("1, 2, 3", "1, 9, 3"),
                          ('"two"', '"six"'), ("{7, 8}", "{7, 9}")],
             "enumerator": [("kHigh = 4", "kHigh = 6")], "literal": [("Make(n, true)", "Make(n, false)")],
             "cast_argument": [("(n + 3)", "(n - 3)")], "cond_declaration": [("= Next(n)", "= Next(n + 1)")],
             "case_slice": [("sum += 3;\n        sum *= 2;", "sum *= 2;\n        sum += 3;")]}

    def test_the_shared_build_behaves_as_the_classic_builds(self):
        try:
            import digest
            env = digest.msvc_env()
        except Exception as e:  # noqa: BLE001 - no compiler here, whatever says so
            self.skipTest(f"no MSVC environment: {e}")
        import subprocess
        cl = next((str(Path(d) / "cl.exe") for d in next(v for key, v in env.items() if key.upper() == "PATH").split(";")
                   if d and (Path(d) / "cl.exe").is_file()), None)
        if cl is None:
            self.skipTest("no cl.exe")
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as folder:
            def program(name, text):
                Path(folder, name + ".cpp").write_text(text, encoding="utf-8")
                r = subprocess.run([cl, "/nologo", "/std:c++20", "/permissive-", "/utf-8", "/W4", "/WX-", "/O2", "/EHsc", name + ".cpp"],
                                   cwd=folder, env=env, capture_output=True, text=True, errors="replace")
                self.assertEqual(r.returncode, 0, r.stdout)
                return lambda k=0: subprocess.run([str(Path(folder, name + ".exe")), str(k)], capture_output=True,
                                                  text=True, check=True).stdout

            clean = program("clean", SNIPPET)()
            rounds = [(form, edit) for form, edits in self.EDITS.items() for edit in edits]
            cands = []
            for i, (form, edit) in enumerate(rounds):
                got, plans = S.plan_mutant_form(SNIPPET, [edit], i + 1, lambda name: False)
                self.assertEqual(got, form, edit)
                cands.append((i, plans))
            for n, members in enumerate(S.group_rounds(cands)):
                text = S.render(SNIPPET, [p for _, plans in members for p in plans])[1]
                shared = program(f"shared{n}", text.replace("int ts2_active_mutant_id;\n\nnamespace", "namespace")
                                 .replace("int main(", "int ts2_active_mutant_id;\nint main("))
                self.assertEqual(shared(0), clean)
                for i, _ in members:
                    with self.subTest(form=rounds[i][0], edit=rounds[i][1]):
                        old, new = rounds[i][1]
                        classic = program(f"classic{i}", SNIPPET.replace(old, new))()
                        self.assertNotEqual(classic, clean)
                        self.assertEqual(shared(i + 1), classic)


class Rendering(unittest.TestCase):
    def test_declaration_goes_after_the_includes_and_lines_are_reported(self):
        a = S.plan_mutant(BODY, [("y = a + 1;", "y = 0;")], 1)
        b = S.plan_mutant(BODY, [("x = a - 2;", "x = 0;")], 2)
        ranges, text = S.render(BODY, a + b)
        lines = text.splitlines()
        self.assertEqual(lines[:3], ['#include "a.h"', '#include "b.h"', S.DECL.strip()])
        for (first, last), n in zip(ranges, (1, 2)):
            self.assertEqual(first, last)
            self.assertIn(f"ts2_active_mutant_id == {n}", lines[first - 1])

    def test_a_file_without_includes_gets_the_declaration_first(self):
        text = "void g()\n{\n    x = 1;\n}\n"
        ranges, out = S.render(text, S.plan_mutant(text, [("x = 1;", "x = 2;")], 1))
        self.assertTrue(out.startswith(S.DECL))
        self.assertEqual(ranges, [(4, 4)])

    def test_overlapping_mutants_go_to_separate_rounds(self):
        a = S.plan_mutant(BODY, [("a < 3", "a > 3")], 1)
        b = S.plan_mutant(BODY, [("&& b)", "&& !b)")], 2)  # the same condition
        c = S.plan_mutant(BODY, [("y = a + 1;", "y = 0;")], 3)
        self.assertTrue(S.overlaps(a + b))
        rounds = S.group_rounds([(1, a), (2, b), (3, c)])
        self.assertEqual([[i for i, _ in r] for r in rounds], [[1, 3], [2]])

    def test_blame_reads_the_path_not_the_base_name(self):
        root = os.path.abspath("x")
        ui, table = os.path.join(root, "src", "ui", "a.cpp"), os.path.join(root, "src", "hook", "a.cpp")
        mapped = {ui: [((10, 12), 1), ((20, 21), 2), ((30, 30), 3)], table: [((10, 12), 4), ((40, 40), 5)]}
        everyone = {1, 2, 3, 4, 5}
        here = [f"{ui}(12): error C2143: syntax error", f"{ui.upper()}(30,5): error C2065: 'q'"]
        self.assertEqual(S.blame(here, mapped, root), ({1, 3}, set()))
        for spelled in (r"src\hook\a.cpp", "../src/hook/a.cpp", " 3>src/hook/a.cpp"):  # of the checkout, of build/, MSBuild's
            self.assertEqual(S.blame([f"{spelled}(11): fatal error C1: x"], mapped, root), ({4}, set()), spelled)
        self.assertEqual(S.blame([f"{table}(13): error C2131: x"], mapped, root), (set(), {4, 5}))  # elsewhere in the file
        for other in (f"{root}/src/b.cpp(11): error C1: x", f"{root}/src/ui/a.h(11): error C1: x", "a.cpp(11): error C1: x",
                      "a.obj : error LNK2019: unresolved external symbol _f"):
            self.assertEqual(S.blame([other], mapped, root), (set(), everyone), other)
        self.assertEqual(S.blame([here[0], f"{table}(13): error C2131: x"], mapped, root), ({1}, {4, 5}))

    def test_blame_follows_the_notes_of_an_error_elsewhere(self):
        root = os.path.abspath("x")
        ui = os.path.join(root, "src", "ui", "a.cpp")
        mapped = {ui: [((10, 12), 1), ((20, 21), 2), ((30, 30), 3)]}
        header = [f"{root}/src/ui/a.h(5): error C2338: static assertion failed",
                  f"{ui}(20): note: see reference to function template instantiation 'f<int>' being compiled"]
        self.assertEqual(S.blame(header, mapped, root), ({2}, set()))
        later = [f"{ui}(50): error C2131: expression did not evaluate to a constant", f"{ui}(30): note: see usage of 'kN'"]
        self.assertEqual(S.blame(later, mapped, root), ({3}, set()))
        # A note beside an error in a mutant's own lines blames nobody else, and one that leads nowhere changes nothing.
        self.assertEqual(S.blame([f"{ui}(11): error C2440: x", f"{ui}(20): note: see declaration of 'n'"], mapped, root),
                         ({1}, set()))
        self.assertEqual(S.blame([header[0], f"{root}/src/ui/a.h(4): note: x"], mapped, root), (set(), {1, 2, 3}))

    def test_bisect_halves_the_suspects(self):
        self.assertEqual(S.bisect([1, 2, 3, 4, 5], {4, 5}), ([1, 2, 3, 4], [5]))
        self.assertEqual(S.bisect([1, 2, 3], {1, 2, 3}), ([1, 2], [3]))


SRC = """#include "a.h"

int f(int a)
{
    if (a < 3 && a) {
        r = 1;
    }
    r = a + 1;
    q = a - 1;
    static int n = 5;
    return r + q + n;
}
"""

MUTANTS = [
    {"file": "src/a.cpp", "old": "a < 3", "new": "a <= 3", "name": "cond"},
    {"file": "src/a.cpp", "old": "r = a + 1;", "new": "r = a - 1;", "name": "assign"},
    {"file": "src/a.cpp", "old": "q = a - 1;", "new": "q = 0;", "name": "survives"},
    {"file": "src/a.cpp", "old": "static int n = 5;", "new": "static int n = 6;", "name": "declaration"},
    {"file": "src/a.h", "old": "X", "new": "Y", "name": "header"},
]


class Run(unittest.TestCase):
    """main() on a temporary tree with fake build/run_tests. `killers`: ids (1-based mutant numbers) whose runs fail."""

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)
        d = Path(self.dir.name)
        (d / "src").mkdir()
        self.src = d / "src/a.cpp"
        self.src.write_bytes(SRC.encode())
        (d / "src/a.h").write_bytes(b"int X;\n")
        self.mutants = d / "m.json"
        self.mutants.write_text(json.dumps(MUTANTS))
        self.backup = d / "backup.json"
        patch = mock.patch.object(M, "ROOT", d)
        patch.start()
        self.addCleanup(patch.stop)

    def run_main(self, *extra, killers=(1, 2), baseline="passed", compile_error=None, mutants=None, raises=None,
                 answer=None):
        """`answer(timeout, mutant_id, text)`: (outcome, seconds) of a test run, or None for the usual fake one."""
        self.runs, self.builds, self.texts = [], 0, []
        fake_time = [1000.0]

        def fake_build():
            self.builds += 1
            text = self.src.read_text()
            self.texts.append(text)
            fake_time[0] += 10
            if compile_error and M.mutate_schemata.ID in text and compile_error(text):
                line = next(n for n, l in enumerate(text.splitlines(), 1) if compile_error(l))
                return [f"src\\a.cpp({line}): error C2059: syntax error"]
            return []

        def fake_run(filt, timeout, jobs=1, mutant_id=None, limited=True):
            text = self.src.read_text()
            given = answer and answer(timeout, mutant_id, text)
            if given:
                self.runs.append(("answer", mutant_id, timeout))
                fake_time[0] += given[1]
                return given[0], "", {"failed": ["T"] if given[0] == "failed" else []}
            fake_time[0] += 2
            if raises and mutant_id == raises:
                raise KeyboardInterrupt
            if mutant_id is None:  # classic: the mutant is in the source itself
                if text == SRC:
                    return "passed", "", {"ran": ["T"]}  # the clean run
                self.runs.append(("classic", text))
                num = {"a <= 3": 1, "r = a - 1;": 2, "q = 0;": 3, "static int n = 6;": 4}
                got = [n for t, n in num.items() if t in text]
                dead = bool(got) and got[0] in killers
                return ("failed" if dead else "passed"), "", {"failed": ["T"] if dead else []}
            self.runs.append(("schema", mutant_id))
            if mutant_id == 0:
                return baseline, "", {"failed": ["Flaky_A", "Flaky_B"], "died": "Crash_C"} if baseline != "passed" else {}
            return ("failed" if mutant_id in killers else "passed"), "", {"failed": ["T"] if mutant_id in killers else []}

        def fake_check(filt, targets, root, tests=None, entries=None):
            return True, [], {"selected": []}

        out = io.StringIO()
        argv = ["mutate.py", str(mutants or self.mutants), "--filter", "stem", *extra]
        with mock.patch.object(M, "build", fake_build), mock.patch.object(M, "rebuild_runner", fake_build), \
                mock.patch.object(M, "run_tests", fake_run), \
                mock.patch.object(M, "validation_difftest_marker", lambda **kw: None), \
                mock.patch.object(M.testselect, "check", fake_check), \
                mock.patch.object(M.testselect, "registering_stems", lambda root, tests=None: {"stem"}), \
                mock.patch.object(M, "SourceWatch", lambda root, own: mock.Mock(changed=lambda: [])), \
                mock.patch.object(M, "BACKUP", self.backup), mock.patch.object(M.time, "time", lambda: fake_time[0]), \
                mock.patch.object(sys, "argv", argv), redirect_stdout(out):
            try:
                M.main()
                code = 0
            except SystemExit as e:
                code = e.code
            except KeyboardInterrupt:
                code = "interrupted"
        return code, out.getvalue()

    def lines(self, out):
        return [l for l in out.splitlines() if l[:2].strip().isdigit() and ". [" in l]

    def test_eligible_mutants_share_one_build(self):
        self.mutants.write_text(json.dumps(MUTANTS[:4]))
        code, out = self.run_main()
        self.assertEqual(code, 1, out)  # survivors
        self.assertIn("schemata: 3/4 mutants eligible in 1 build(s), 1 classic", out)
        # builds: the unmutated one, one schemata build, one classic mutant build, the final restore
        self.assertEqual(self.builds, 4, out)
        schema = [r for r in self.runs if r[0] == "schema"]
        self.assertEqual([r[1] for r in schema], [0, 1, 2, 3])  # baseline, then each mutant: no build between
        self.assertEqual(self.src.read_text(), SRC)

    def test_results_and_timing_split_in_the_lines_and_summary(self):
        self.mutants.write_text(json.dumps(MUTANTS[:4]))
        code, out = self.run_main()
        by_name = {re.search(r"\) (\S+)", l).group(1): l for l in self.lines(out)}
        self.assertIn("killed", by_name["cond"])
        self.assertIn("SURVIVED", by_name["survives"])
        self.assertRegex(by_name["cond"], r"\(failed, 5s: build 3s, test 2s, schemata\)")  # the 10s batch build shared by 3
        self.assertEqual([int(l.split(".")[0]) for l in self.lines(out)], [1, 2, 3, 4])
        self.assertRegex(by_name["declaration"], r"\(passed, 12s: build 10s, test 2s\)")  # classic: its own build
        self.assertRegex(out, r"4 mutants, 2 killed, 2 survived, 0 invalid \(didn't build\); build 20s, test 10s")

    def test_schemata_log_lines_keep_the_timing_parser_working(self):
        line = "12. [json 3] killed   (failed, 11s: build 3s, test 8s, schemata) name <- T"
        m = M.MUTANT_LOG_TIME.match(line)
        self.assertEqual((m.group(1), m.group(2), m.group(3)), ("12", "11", "name <- T"))
        old = M.MUTANT_LOG_TIME.match("12. [json 3] killed   (failed, 11s) name <- T")
        self.assertEqual(old.group(2), "11")

    def test_a_batch_saves_each_result_as_it_finishes(self):
        saved, real = [], M.write_stamp

        def spy(*args, **kwargs):
            real(*args, **kwargs)
            run = json.loads((M.ROOT / "build/.mutate-stamp.json").read_text())["runs"][-1]
            saved.append((run["total"], len(run.get("pending", []))))
        with mock.patch.object(M, "write_stamp", spy):
            self.run_main()
        self.assertEqual(saved, [(1, 4), (2, 3), (3, 2), (4, 1), (5, 0), (5, 0)])  # one by one, then the end

    def test_no_schemata_flag_is_the_classic_run(self):
        self.mutants.write_text(json.dumps(MUTANTS[:4]))
        code, out = self.run_main("--no-schemata")
        self.assertNotIn("schemata", out.replace("--no-schemata", ""))
        self.assertTrue(all(kind == "classic" for kind, _ in self.runs), self.runs)
        self.assertEqual(self.builds, 6)  # unmutated, four mutants, restore

    def test_fewer_than_two_eligible_is_classic(self):
        self.mutants.write_text(json.dumps([MUTANTS[0], MUTANTS[3], MUTANTS[4]]))
        code, out = self.run_main()
        self.assertNotIn("schemata:", out)
        self.assertTrue(all(kind == "classic" for kind, _ in self.runs), self.runs)

    def test_record_parity_with_classic(self):
        self.mutants.write_text(json.dumps(MUTANTS[:3]))
        log1, log2 = Path(self.dir.name) / "s.log", Path(self.dir.name) / "c.log"
        self.run_main("--log", str(log1))
        stamp = Path(self.dir.name) / "build/.mutate-stamp.json"
        schemata = json.loads(stamp.read_text())["runs"][-1]
        stamp.unlink()
        self.run_main("--no-schemata", "--log", str(log2))
        classic = json.loads(stamp.read_text())["runs"][-1]
        how = {"killed_by", "mode", "form", "build_s", "test_s"}  # the outcome and the evidence are the same, not the cost
        keep = lambda r: [{k: v for k, v in m.items() if k not in how} for m in r["mutants"]]
        self.assertEqual([(m["mode"], m.get("form")) for m in schemata["mutants"]],
                         [("schemata", "condition"), ("schemata", "statement"), ("schemata", "statement")])
        self.assertEqual({m["mode"] for m in classic["mutants"]}, {"classic"})
        self.assertEqual(keep(schemata), keep(classic))
        self.assertEqual(schemata["files"], classic["files"])
        self.assertEqual(schemata["mutated_files"], {"src/a.cpp": __import__("hashlib").sha1(SRC.encode()).hexdigest()})
        self.assertEqual((schemata["killed"], schemata["survived"]), (classic["killed"], classic["survived"]))
        self.assertEqual([m["source"] for m in schemata["mutants"]], [m["source"] for m in classic["mutants"]])

    def records(self):
        stamp = json.loads((Path(self.dir.name) / "build/.mutate-stamp.json").read_text())
        return {m["name"]: m for m in stamp["runs"][-1]["mutants"]}

    def shadowed(self, control, again, full, *extra):
        """Mutant 1's record when its first run hangs: `control`, `again` (the short retry) and `full` are (outcome, seconds)
        of the runs that follow."""
        self.mutants.write_text(json.dumps(MUTANTS[:3]))
        hung = []

        def answer(timeout, mutant_id, text):
            if mutant_id == 0 and hung:
                return control if len(hung) == 1 else None
            if mutant_id != 1:
                return None
            if timeout == 180:
                return full
            hung.append(1)
            return ("timeout", timeout) if len(hung) == 1 else again

        code, out = self.run_main(*extra, answer=answer)
        self.assertEqual(sum(r[0] == "answer" and r[1:] == (1, 180) for r in self.runs), 1)  # the full retry always runs
        return next(m for m in self.records().values() if "timeout_control_s" in m), out

    def test_a_timeout_is_measured_and_the_full_retry_decides(self):
        # A slow survivor: the short retry would hide it, so the verdict stays the full one and the line says so.
        record, out = self.shadowed(("passed", 3), ("timeout", 20), ("passed", 90))
        self.assertEqual((record["outcome"], record["full_verdict"], record["shadow_short_verdict"], record["shadow_how"]),
                         ("survived", "survived", "timeout", "derived"))
        self.assertEqual((record["timeout_control_s"], record["timeout_control_ok"], record["timeout_clean_s"]), (3, True, 2))
        self.assertEqual((record["test_s"], record["shadow_overhead_s"]), (110, 3))  # the measurement isn't the mutant's cost
        self.assertIn("DISAGREES", out)
        record, out = self.shadowed(("passed", 3), ("timeout", 20), ("timeout", 180), "--short-timeout-retry")
        self.assertEqual((record["outcome"], record["shadow_short_verdict"], record["shadow_how"], record["shadow_overhead_s"]),
                         ("timeout", "timeout", "run", 23))
        self.assertIn("agrees", out)
        record, out = self.shadowed(("passed", 3), ("timeout", 20), ("failed", 5))  # a loaded machine: fast again
        self.assertEqual((record["outcome"], record["shadow_short_verdict"]), ("killed", "killed"))

    def test_a_timeout_over_shards_is_repeated_in_one_process(self):
        record, out = self.shadowed(("passed", 3), ("timeout", 20), ("passed", 90), "--jobs", "4")
        self.assertEqual((record["outcome"], record["shadow_how"]), ("survived", "derived from --jobs 1"))
        self.assertEqual([(r["jobs"], r["retry_jobs"], r["outcome"]) for r in record["timeout_retries"]], [(4, 1, "survived")])
        self.assertIn("RETRY: mutant 1 timed out after 20s with --jobs 4; once more with --jobs 1 (at most 180s)", out)
        self.assertEqual([m.group(1, 2) for m in map(M.MUTANT_LOG_TIME.match, out.splitlines()) if m][0][0], "1")  # still readable

    def test_a_slow_or_failing_control_judges_nothing(self):
        for control in (("passed", 5), ("failed", 1), ("timeout", 20)):
            record, out = self.shadowed(control, ("timeout", 20), ("passed", 90))
            self.assertFalse(record["timeout_control_ok"], control)
            self.assertIn("not judged", out)
            self.assertEqual(record["outcome"], "survived")

    def test_a_classic_timeout_has_no_control(self):
        self.mutants.write_text(json.dumps(MUTANTS[:3]))
        code, out = self.run_main("--no-schemata", "--short-timeout-retry", answer=lambda timeout, mutant_id, text:
                                  ("timeout", timeout) if "a <= 3" in text else None)
        self.assertEqual([r[2] for r in self.runs if r[0] == "answer"], [20, 180])
        self.assertFalse([m for m in self.records().values() if "timeout_control_s" in m])

    NEW_FORM = ("#include \"a.h\"\n\nnamespace\n{\nconstexpr int kA = 5;\nconstexpr int kB = 6;\n}\n\nint f(int a)\n{\n"
                "    a = 1;\n    return a + kA + kB;\n}\n")
    NEW_LIST = [{"file": "src/a.cpp", "old": "kA = 5", "new": "kA = 7", "name": "a"},
                {"file": "src/a.cpp", "old": "kB = 6", "new": "kB = 8", "name": "b"},
                {"file": "src/a.cpp", "old": "a = 1;", "new": "a = 2;", "name": "c"}]

    def crosscheck(self, *extra, shared=("failed", "failed", "failed"), classic=("failed", "failed")):
        """A run over two constants (they share a statement, so there are two builds) and a statement."""
        self.src.write_bytes(self.NEW_FORM.replace("a + kA + kB;", "a + kA;\n    a = kB;").encode())
        self.mutants.write_text(json.dumps(self.NEW_LIST))

        def answer(timeout, mutant_id, text):
            if mutant_id:
                return shared[mutant_id - 1], 1
            if mutant_id is None and ("kA = 7" in text or "kB = 8" in text):
                return classic["kB = 8" in text], 1
            return "passed", 1

        return self.run_main(*extra, answer=answer)

    def test_crosscheck_builds_a_sample_as_classic(self):
        code, out = self.crosscheck()
        self.assertEqual((code, self.builds), (0, 3), out)  # clean, shared, restored
        self.assertEqual({n: m["form"] for n, m in self.records().items()}, {"a": "constant", "b": "constant", "c": "statement"})
        code, out = self.crosscheck("--schemata-crosscheck")
        self.assertEqual((code, self.builds), (0, 4), out)
        self.assertIn("crosscheck: 1 of the mutants", out)
        code, out = self.crosscheck("--schemata-crosscheck", "100")
        self.assertEqual((code, self.builds), (0, 5), out)
        self.assertEqual({n: (m["mode"], m.get("crosscheck", {}).get("outcome")) for n, m in self.records().items()},
                         {"a": ("schemata", "killed"), "b": ("schemata", "killed"), "c": ("schemata", None)})
        self.assertIn("3 mutants, 3 killed, 0 survived", out)

    def test_a_crosscheck_disagreement_fails_the_run(self):
        code, out = self.crosscheck("--schemata-crosscheck", "100", classic=("passed", "failed"))
        self.assertEqual(code, 2, out)
        self.assertIn("CROSSCHECK DISAGREES: a (constant): killed in the shared build, survived as classic", out)
        self.assertNotIn("3 mutants, ", out)
        records = self.records()
        self.assertEqual((records["a"]["outcome"], records["a"]["mode"]), ("survived", "classic"))
        self.assertEqual(set(records), {"a", "b", "c"})  # b was checked, c is an older form
        self.assertEqual(self.src.read_text(), self.NEW_FORM.replace("a + kA + kB;", "a + kA;\n    a = kB;"))

    def test_unchecked_results_of_the_newer_forms_are_dropped_with_a_disagreement(self):
        with mock.patch.object(M, "crosscheck_sample", lambda candidates, percent, fields: candidates[:1]):
            code, out = self.crosscheck("--schemata-crosscheck", classic=("passed", "failed"))
        self.assertEqual(code, 2, out)
        self.assertEqual(set(self.records()), {"a", "c"})
        self.assertIn("the 1 unchecked result(s)", out)

    def test_crosscheck_arguments(self):
        for extra in (("--schemata-crosscheck", "0"), ("--schemata-crosscheck", "101"), ("--schemata-crosscheck", "--no-schemata")):
            with mock.patch.object(sys, "stderr", io.StringIO()):
                self.assertEqual(self.run_main(*extra)[0], 2, extra)

    def test_a_constant_an_included_header_names_stays_classic(self):
        (Path(self.dir.name) / "src/a.h").write_text("extern const int kA;\n")
        code, out = self.crosscheck()
        self.assertEqual(self.records()["a"]["mode"], "classic")
        self.assertIn("static storage", self.records()["a"]["classic_reason"])

    def test_evidence_sees_every_schemata_result_fresh(self):
        self.mutants.write_text(json.dumps(MUTANTS[:3]))
        self.run_main()
        data = json.loads((Path(self.dir.name) / "build/.mutate-stamp.json").read_text())
        run = data["runs"][-1]
        self.assertEqual(len(run["mutants"]), 3)
        self.assertEqual({m["file"] for m in run["mutants"]}, {"src/a.cpp"})
        self.assertEqual([m["outcome"] for m in run["mutants"]], ["killed", "killed", "survived"])  # in json order
        self.assertTrue(all(m.get("source") == run["mutated_files"]["src/a.cpp"] for m in run["mutants"]))

    def test_compile_error_moves_only_the_blamed_mutant_to_classic(self):
        self.mutants.write_text(json.dumps(MUTANTS[:3]))
        code, out = self.run_main(compile_error=lambda t: "q = 0" in t and M.mutate_schemata.ID in t)
        self.assertIn("1 of 3 mutants don't compile in the batch", out)
        schema_ids = [r[1] for r in self.runs if r[0] == "schema"]
        self.assertEqual(schema_ids, [0, 1, 2])
        classic = [r[1] for r in self.runs if r[0] == "classic"]
        self.assertEqual(len(classic), 1)
        self.assertIn("q = 0;", classic[0])
        self.assertNotIn(M.mutate_schemata.ID, classic[0])  # the classic mutant is built without the schema
        self.assertEqual(self.src.read_text(), SRC)

    def test_a_batch_that_never_compiles_ends_in_the_classic_queue(self):
        self.mutants.write_text(json.dumps(MUTANTS[:3]))

        def fail(text):
            return M.mutate_schemata.ID in text and "extern" in text

        code, out = self.run_main(compile_error=fail)
        self.assertIn("3 mutants halved into 2 and 1", out)
        self.assertTrue(all(kind == "classic" for kind, _ in self.runs), self.runs)
        self.assertEqual(len(self.runs), 3)
        self.assertEqual(self.src.read_text(), SRC)

    def many(self, files=2, each=8):
        """A tree of `files` sources with the same base name and `each` mutants in each one's own statements."""
        root = Path(self.dir.name)
        out = []
        for f in range(files):
            path = root / f"src/d{f}/a.cpp"
            path.parent.mkdir()
            path.write_text("void f()\n{\n" + "".join(f"    v{n} = {n};\n" for n in range(each)) + "}\n")
            out += [{"file": f"src/d{f}/a.cpp", "old": f"v{n} = {n};", "new": f"v{n} = 1{f}{n}9;", "name": f"m{f}_{n}"}
                    for n in range(each)]
        self.mutants.write_text(json.dumps(out))
        self.sources = {root / f"src/d{f}/a.cpp": (root / f"src/d{f}/a.cpp").read_bytes() for f in range(files)}
        return out

    def run_many(self, errors_of, extra=()):
        """main() over many(): errors_of({mutant name in the sources now}) are the build's errors. Every run records the
        mutants its build held."""
        names = {m["new"]: m["name"] for m in json.loads(self.mutants.read_text())}
        self.batches, self.classics, builds = [], [], []

        def applied():
            text = "".join(p.read_text() for p in self.sources)
            return {name for new, name in names.items() if new in text}

        def fake_build():
            builds.append(applied())
            return errors_of(builds[-1])

        def fake_run(filt, timeout, jobs=1, mutant_id=None, limited=True):
            if mutant_id == 0:
                self.batches.append(builds[-1])
            elif mutant_id is None and builds[-1]:
                self.classics.append(builds[-1])
            dead = bool(mutant_id or (mutant_id is None and builds[-1]))
            return ("failed" if dead else "passed"), "", {"ran": ["T"], "failed": ["T"] if dead else []}

        out = io.StringIO()
        with mock.patch.object(M, "build", fake_build), mock.patch.object(M, "rebuild_runner", fake_build), \
                mock.patch.object(M, "run_tests", fake_run), mock.patch.object(M, "INFRASTRUCTURE_RETRY_S", 0), \
                mock.patch.object(M.testselect, "check", lambda *a, **k: (True, [], {"selected": []})), \
                mock.patch.object(M.testselect, "registering_stems", lambda root, tests=None: {"stem"}), \
                mock.patch.object(M, "SourceWatch", lambda root, own: mock.Mock(changed=lambda: [])), \
                mock.patch.object(M, "BACKUP", self.backup), redirect_stdout(out), \
                mock.patch.object(sys, "argv", ["mutate.py", str(self.mutants), "--filter", "stem", *extra]):
            with self.assertRaises(SystemExit) as stopped:
                M.main()
        for path, data in self.sources.items():
            self.assertEqual(path.read_bytes(), data)  # restored, whatever happened
        self.assertFalse(self.backup.exists())
        self.builds = len(builds)
        return stopped.exception.code or 0, out.getvalue()

    def error_at(self, name):
        """A compiler error on the line of mutant `name`, as cl prints it for an absolute source path."""
        path = next(p for p in self.sources if p.parent.name == f"d{name[1]}")
        line = next(n for n, text in enumerate(path.read_text().splitlines(), 1) if f"{name[1]}{name[3]}9;" in text)
        return f"{path}({line}): error C2440: cannot convert"

    def test_an_error_in_one_file_leaves_the_other_files_mutants_in_the_batch(self):  # lanes 261222zu, 261222zy
        everyone = {m["name"] for m in self.many()}
        code, out = self.run_many(lambda now: [self.error_at("m1_3")] if "m1_3" in now else [])
        self.assertIn("1 of 16 mutants don't compile in the batch", out)
        self.assertEqual(self.batches, [everyone - {"m1_3"}])
        self.assertEqual(self.classics, [])  # it doesn't compile on its own either: invalid
        self.assertIn("16 mutants, 15 killed, 0 survived, 1 invalid", out)
        self.assertEqual(self.builds, 5)  # clean, the batch, the batch without it, it alone, the restore
        self.assertEqual(code, 1)

    def test_a_schemata_only_error_is_a_result_in_the_classic_queue(self):
        self.many()
        code, out = self.run_many(lambda now: [self.error_at("m0_2")] if "m0_2" in now and len(now) > 1 else [])
        self.assertEqual(self.classics, [{"m0_2"}])
        self.assertIn("16 mutants, 16 killed, 0 survived, 0 invalid", out)
        self.assertEqual(code, 0)

    def test_an_error_no_line_range_holds_is_bisected(self):
        everyone = {m["name"] for m in self.many()}
        error = "b.obj : error LNK2019: unresolved external symbol _g"
        code, out = self.run_many(lambda now: [error] if "m1_6" in now else [])
        self.assertEqual(set().union(*self.batches, *self.classics) | {"m1_6"}, everyone)
        self.assertEqual(sum(map(len, self.batches)), 14)  # each innocent mutant once, behind a baseline of its own build
        self.assertEqual(self.classics, [{"m1_7"}])  # halved down to a pair: each of the two is built on its own
        self.assertIn("16 mutants, 15 killed, 0 survived, 1 invalid", out)
        self.assertLessEqual(self.builds, 12)

    def test_an_error_elsewhere_in_a_file_suspects_only_its_mutants(self):
        self.many()
        path = list(self.sources)[1]
        code, out = self.run_many(lambda now: [f"{path}(1): error C2131: x"] if "m1_0" in now else [])
        self.assertIn("16 mutants halved into 12 and 4", out)
        self.assertIn("16 mutants, 15 killed, 0 survived, 1 invalid", out)

    def test_one_bad_mutant_of_hundreds_leaves_the_rest_in_the_batch(self):
        """Lane 261223c: one mutant that didn't compile sent the whole batch of about 260 to classic builds."""
        self.many(files=26, each=10)
        named = lambda now: [self.error_at_line("m7_3")] if "m7_3" in now else []
        code, out = self.run_many(named)
        self.assertIn("1 of 260 mutants don't compile in the batch", out)
        self.assertEqual([len(b) for b in self.batches], [259])
        self.assertLessEqual(self.builds, 5)
        code, out = self.run_many(lambda now: ["x.obj : error LNK2019: y"] if "m7_3" in now else [])  # nothing names it
        self.assertEqual(len(set().union(*self.batches)), sum(map(len, self.batches)))
        self.assertGreaterEqual(sum(map(len, self.batches)), 258)
        self.assertIn("260 mutants, 259 killed, 0 survived, 1 invalid", out)
        self.assertLessEqual(self.builds, 2 * 9 + 4)  # two per halving, the clean one, the pair on their own, the restore

    def error_at_line(self, name):
        f, n = name[1:].split("_")
        path = next(p for p in self.sources if p.parent.name == f"d{f}")
        line = next(k for k, text in enumerate(path.read_text().splitlines(), 1) if f"1{f}{n}9;" in text)
        return f"{path}({line}): error C2440: cannot convert"

    def test_halving_is_bounded(self):
        everyone = {m["name"] for m in self.many()}
        code, out = self.run_many(lambda now: ["x.obj : error LNK2019: y"] if len(now) > 1 else [])
        self.assertEqual(self.batches, [])
        self.assertEqual(sorted(n for c in self.classics for n in c), sorted(everyone))
        self.assertIn("still don't compile together", out)
        self.assertLessEqual(self.builds - len(everyone) - 2, len(everyone) // 2 + 1)

    def test_a_machine_error_stops_the_run_and_blames_no_mutant(self):
        for error, tries in (("LINK : fatal error LNK1104: cannot open file 'difftest.exe'", 2),
                             ("a.cpp : fatal error C1083: Cannot open compiler generated file: 'a.obj': Permission denied", 2),
                             ("LINK : fatal error LNK1180: insufficient disk space to complete link", 1),
                             ("ninja: fatal: write(build.ninja): There is not enough space on the disk.", 1),
                             ("difftest: only 1.2 GB free on C:\\ (floor 5 GB, -MinFreeGB): free space first", 1)):
            for extra in ((), ("--no-schemata",)):
                with self.subTest(error=error, extra=extra):
                    if not hasattr(self, "sources"):
                        self.many()
                    code, out = self.run_many(lambda now: [error] if now else [], extra)
                    self.assertEqual(code, 2, out)
                    self.assertIn("failed for the machine's reasons", out)
                    self.assertTrue(out.rstrip().endswith("MUTATE DONE"))
                    self.assertNotIn("INVALID", out)
                    self.assertEqual((self.batches, self.classics), ([], []))
                    self.assertEqual(self.builds, 2 + tries)  # clean, the tries, the restore
                    self.assertFalse((Path(self.dir.name) / "build/.mutate-stamp.json").exists())

    def test_a_file_held_for_a_moment_costs_one_retry(self):
        self.many()
        seen = []

        def errors(now):
            seen.append(now)
            return ["LINK : fatal error LNK1104: cannot open file 'difftest.exe'"] if len(seen) == 2 else []

        code, out = self.run_many(errors)
        self.assertEqual(code, 0, out)
        self.assertIn("16 mutants, 16 killed, 0 survived, 0 invalid", out)

    def test_a_missing_header_in_a_classic_mutant_is_its_own_error(self):
        error = "a.cpp(1): fatal error C1083: Cannot open include file: 'gone.h': No such file or directory"
        self.assertEqual(M.infrastructure_errors([error], may_edit_includes=True), [])
        self.assertEqual(M.infrastructure_errors([error]), [error])
        self.assertEqual(M.infrastructure_errors(["a.cpp(3): error C2065: 'x': undeclared identifier"]), [])

    def test_a_failing_baseline_stops_and_names_the_tests(self):  # lane 261222q: 43 classic builds instead
        self.mutants.write_text(json.dumps(MUTANTS[:4]))
        code, out = self.run_main(baseline="failed")
        self.assertEqual(code, 2, out)
        self.assertIn("baseline (mutant id 0, no mutant active) failed", out)
        self.assertIn("failing in the baseline: Flaky_A, Flaky_B, Crash_C (runner died)", out)
        self.assertTrue(out.rstrip().endswith("MUTATE DONE"))
        self.assertEqual(self.runs, [("schema", 0)])  # no mutant ran, schemata or classic
        self.assertEqual(self.builds, 3)  # clean, the batch, the final restore
        self.assertEqual(self.src.read_text(), SRC)
        self.assertFalse(self.backup.exists())
        self.assertFalse((Path(self.dir.name) / "build/.mutate-stamp.json").exists())

    def test_a_hung_baseline_says_where(self):
        self.assertEqual(M.failing_tests("timeout", {"last": "T"}), "hung after T")
        self.assertEqual(M.failing_tests("failed", {}), "no test named (exit code only)")

    def test_sources_are_restored_when_a_run_is_interrupted(self):
        self.mutants.write_text(json.dumps(MUTANTS[:3]))
        code, out = self.run_main(raises=2)
        self.assertEqual(code, "interrupted")
        self.assertEqual(self.src.read_text(), SRC)
        self.assertFalse(self.backup.exists())
        self.assertTrue(any(M.mutate_schemata.ID in t for t in self.texts))

    def test_overlapping_mutants_need_a_second_build(self):
        both = [MUTANTS[0], dict(MUTANTS[0], old="a)", new="!a)", name="same condition"), MUTANTS[1], MUTANTS[2]]
        both[1]["old"] = "&& a)"
        both[1]["new"] = "&& !a)"
        self.mutants.write_text(json.dumps(both))
        code, out = self.run_main()
        self.assertIn("schemata: 3/4 mutants eligible in 1 build(s), 1 classic", out)  # a lone second round stays classic

    def test_run_tests_passes_the_mutant_id(self):
        seen = {}

        def fake_popen(cmd, **kw):
            seen["env"] = kw["env"]
            proc = mock.Mock(pid=1, returncode=0)
            proc.communicate.return_value = (b"[pass] T (rva 0x1)\n", b"")
            return proc

        with tempfile.TemporaryDirectory() as temp, mock.patch.object(M.subprocess, "Popen", fake_popen), \
                mock.patch.object(M.tsdb, "main_root", return_value=Path(temp)), \
                mock.patch.object(M.tsdb, "unpacked_exe", lambda: Path("x")):
            M.run_tests("f", 5, mutant_id=7)
            self.assertEqual(seen["env"]["TS2_MUTANT_ID"], "7")
            M.run_tests("f", 5)
            self.assertEqual(seen["env"]["TS2_MUTANT_ID"], "0")


class RunnerSource(unittest.TestCase):
    ROOT = Path(__file__).resolve().parents[2]

    def test_only_the_difftest_runner_defines_the_selector(self):
        holders = []
        for folder in ("src", "harness", "host", "record", "standalone", "tests"):
            for p in (self.ROOT / folder).rglob("*"):
                if p.suffix in (".cpp", ".h") and "ts2_active_mutant_id" in p.read_text(encoding="utf-8", errors="replace"):
                    holders.append(p.relative_to(self.ROOT).as_posix())
        self.assertEqual(holders, ["harness/main.cpp"])


NARROW_SRC = """int cFoo::Hit(int a)
{
    r = a + 1;
    q = a - 1;
    s = a * 3;
    return r;
}
"""


class Narrowing(unittest.TestCase):
    """main() with the real test selection over a small tests/ tree: which tests each mutant runs."""

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = d = Path(temp.name)
        others = "".join(f"DIFF_TEST(Foo_Other{n}, {0x2000 + n * 16:#x}) {{}}\n" for n in range(6))
        files = {"src/x/cFoo.cpp": NARROW_SRC,
                 "tests/foo.cpp": "DIFF_TEST(Foo_Hit, 0x1000) {}\nDIFF_TEST(Foo_Calls, 0x3000) { Call(0x1000); }\n" + others,
                 "db/status/g.jsonl": json.dumps({"rva": "0x1000", "name": "cFoo::Hit", "src": "src/x/cFoo.cpp",
                                                  "test": "tests/foo.cpp", "status": "verified"}) + "\n",
                 "m.json": json.dumps([{"file": "src/x/cFoo.cpp", "old": o, "new": n, "name": name} for o, n, name in (
                     ("a + 1", "a + 2", "direct"), ("a - 1", "a - 2", "by another"), ("a * 3", "a * 4", "survivor"))])}
        for rel, text in files.items():
            (d / rel).parent.mkdir(parents=True, exist_ok=True)
            (d / rel).write_text(text, newline="\n")
        for name, value in (("ROOT", d), ("BACKUP", d / "build/backup.json")):
            patch = mock.patch.object(M, name, value)
            patch.start()
            self.addCleanup(patch.stop)

    def run_main(self, *extra, filt="auto", narrow_clean="passed", narrow_seconds=1, narrow_baseline="passed"):
        """Mutant 1 fails Foo_Hit, mutant 2 fails Foo_Other3 only, mutant 3 nothing."""
        self.runs, clock = [], [1000.0]
        fails = {1: "Foo_Hit", 2: "Foo_Other3"}
        texts = {"a + 2": 1, "a - 2": 2, "a * 4": 3}

        def fake_run(filt, timeout, jobs=1, mutant_id=None, limited=True):
            narrow = filt.startswith("@")
            every = ["Foo_Hit", "Foo_Calls"] + [f"Foo_Other{n}" for n in range(6)]
            ran = (self.root / filt[1:]).read_text().split() if narrow else every
            clock[0] += narrow_seconds if narrow else 10
            text = (self.root / "src/x/cFoo.cpp").read_text()
            who = mutant_id if mutant_id is not None else next((k for t, k in texts.items() if t in text), None)
            self.runs.append((who, len(ran), jobs))
            if who is None and narrow and narrow_clean != "passed":
                return narrow_clean, "", {"ran": ran, "failed": ["Foo_Calls"]}
            if who == 0 and narrow and narrow_baseline != "passed":
                return narrow_baseline, "", {"ran": ran, "failed": ["Foo_Calls"]}
            failed = [fails[who]] if fails.get(who) in ran else []
            return ("failed" if failed else "passed"), "", {"ran": ran, "failed": failed}

        out = io.StringIO()
        with mock.patch.object(M, "build", lambda: []), mock.patch.object(M, "rebuild_runner", lambda: []), \
                mock.patch.object(M, "run_tests", fake_run), \
                mock.patch.object(M.time, "time", lambda: clock[0]), \
                mock.patch.object(M, "validation_difftest_marker", lambda **kw: None), \
                mock.patch.object(sys, "argv", ["mutate.py", str(self.root / "m.json"), "--filter", filt, *extra]), \
                redirect_stdout(out):
            try:
                M.main()
                code = 0
            except SystemExit as e:
                code = e.code
        return code, out.getvalue()

    def outcomes(self):
        data = evidence.load(self.root)
        return {m["name"]: m["outcome"] for m in data["runs"][-1]["mutants"]}

    WANT = {"direct": "killed", "by another": "killed", "survivor": "survived"}

    def check_narrowed(self, *extra, filt="auto"):
        code, out = self.run_main(*extra, filt=filt)
        self.assertEqual(code, 1, out)
        self.assertEqual(self.outcomes(), self.WANT, out)
        per = {k: [n for who, n, _ in self.runs if who == k] for k in (None, 1, 2, 3)}
        self.assertEqual(per, {None: [8, 2], 1: [2], 2: [2, 8], 3: [2, 8]}, out)
        self.assertRegex(out, r"killed   \(failed, [^)]*, 2 of 8 tests\) direct <- Foo_Hit")
        self.assertTrue(all(M.MUTANT_LOG_TIME.match(l) for l in out.splitlines() if ". [json" in l), out)
        # The evidence is the whole filter's, so every reader of the stamp takes it as before.
        data = evidence.load(self.root)
        self.assertEqual([m.get("narrow_tests") for m in data["runs"][-1]["mutants"]],
                         [["Foo_Calls", "Foo_Hit"], None, None])
        for m in data["runs"][-1]["mutants"]:
            self.assertEqual((m["raw"], m["filter"], m["test_files"]), (filt, "foo", ["tests/foo.cpp"]))
        results = evidence.evaluate(evidence.Tree(self.root), data)
        self.assertEqual([(r.status, r.reasons) for r in results], [("fresh", [])] * 3)
        return out

    def test_schemata_mutants_run_their_reaching_tests_first(self):
        self.assertIn("3/3 mutants first run only", self.check_narrowed())

    def test_classic_mutants_and_a_named_filter_too(self):
        self.check_narrowed("--no-schemata", filt="foo")

    def test_a_frozen_plan_accepts_narrowed_results(self):
        self.run_main("--freeze-plan")
        self.check_narrowed()
        data = evidence.load(self.root)
        gov = evidence.plan_governance(data, evidence.evaluate(evidence.Tree(self.root), data))
        self.assertEqual((gov["ungoverned"], gov["unplanned"]), ([], []))

    def assert_whole_filter_only(self):
        self.assertEqual([n for who, n, _ in self.runs if who], [8, 8, 8])
        self.assertEqual(self.outcomes(), self.WANT)

    def test_no_narrow(self):
        self.run_main("--no-narrow")
        self.assert_whole_filter_only()

    def test_a_set_that_fails_on_its_own_is_not_used(self):
        code, out = self.run_main(narrow_clean="failed")
        self.assertIn("don't pass on their own (failed: Foo_Calls)", out)
        self.assert_whole_filter_only()

    def test_a_set_that_fails_at_id_0_is_not_used_in_the_batch(self):
        """A kill on the narrowed set alone counts, so the schemata build must pass that set with no mutant active."""
        code, out = self.run_main(narrow_baseline="failed")
        self.assertIn("2 narrowed test(s) don't pass at mutant id 0 (failed: Foo_Calls); their 3 mutant(s) run the whole filter",
                      out)
        self.assert_whole_filter_only()

    def test_each_narrowed_set_has_one_baseline_per_batch(self):
        self.run_main()
        self.assertEqual([n for who, n, _ in self.runs if who == 0], [8, 2])  # the whole filter, then the set of all three
        self.run_main("--no-schemata")
        self.assertEqual([n for who, n, _ in self.runs if who == 0], [])

    def test_a_set_that_is_no_faster_is_not_used(self):
        self.run_main(narrow_seconds=6)
        self.assert_whole_filter_only()

    def test_plan_needs_a_reached_target_a_slow_filter_and_far_fewer_tests(self):
        t = ("src/x/cFoo.cpp", "cFoo::Hit")
        entries = [{"rva": "0x1000", "name": "cFoo::Hit", "src": "src/x/cFoo.cpp"}]

        def test(name, rva="0x2", code=()):
            return {"name": name, "rva": rva, "code": set(code)}

        hits = [(test("A", "0x1000"), ""), (test("B", code=["0x1000"]), ""), (test("Table"), "")]

        def plan(selected=6, clean=10, reaching=hits):
            infos = {"f": {"selected": [None] * selected, "reaching": {t: reaching}}}
            return M.narrow_plan([[t]], ["f"], infos, entries, {"f": clean})

        self.assertEqual(plan(), {0: ("f", ("A", "B"))})  # direct tests only
        self.assertEqual(plan(selected=3), {})
        self.assertEqual(plan(clean=1), {})
        self.assertEqual(plan(reaching=[]), {})
        self.assertEqual(plan(reaching=hits[2:]), {0: ("f", ("Table",))})  # no direct one: every hit
        self.assertEqual(plan(reaching=[(test(None), "")]), {})  # registered at run time: can't be named


if __name__ == "__main__":
    unittest.main()
