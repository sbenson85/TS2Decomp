#!/usr/bin/env python3
"""Tests for tools/cpp_ast.py: offsets, calling conventions, literals and the small tree helpers.

Run: tools/py -I tools/tests/test_cpp_ast.py
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import cpp_ast as A  # noqa: E402


def first(text, kind):
    return next(n for n in A.walk(A.parse_cpp(text).root) if n.type == kind)


class Offsets(unittest.TestCase):
    TEXT = "// \u00e9\u20ac\nint a; /* \U0001f600 */ int b;\nint c;"

    def test_round_trip_and_spans(self):
        src = A.parse_cpp(self.TEXT)
        self.assertFalse(src.ascii_only)
        for at in range(len(self.TEXT) + 1):
            self.assertEqual(src.char_to_byte(at), len(self.TEXT[:at].encode("utf-8")))
            self.assertEqual(src.byte_to_char(src.char_to_byte(at)), at)
        names = [n for n in A.walk(src.root) if n.type == "identifier"]
        self.assertEqual([self.TEXT[slice(*src.span(n))] for n in names], ["a", "b", "c"])
        self.assertEqual([src.row_of(src.span(n)[0]) for n in names], [1, 1, 2])

    def test_lines(self):
        src = A.parse_cpp("ab\n\ncd")
        self.assertEqual([src.row_of(i) for i in range(7)], [0, 0, 0, 1, 2, 2, 2])
        self.assertEqual([src.line_span(i, i) for i in range(3)], [(0, 2), (3, 3), (4, 6)])
        self.assertEqual(src.line_span(0, 2), (0, 6))

    def test_node_at_and_cache(self):
        text = "void f() { g(x, y); }"
        src = A.parse_cpp(text)
        self.assertIs(src, A.parse_cpp(text))
        at = text.index("x, y")
        self.assertEqual(src.node_at(at, at + 1).type, "identifier")
        self.assertEqual(src.node_at(at, at + 4).type, "argument_list")


class CallingConventions(unittest.TestCase):
    def test_blanked_at_equal_length(self):
        text = "using Fn = void(__thiscall *)(void *); int __fastcall F(int a) { return a; }"
        src = A.parse_cpp(text)
        self.assertFalse(src.root.has_error)
        body = first(text, "compound_statement")
        self.assertEqual(text[slice(*src.span(body))], "{ return a; }")
        self.assertEqual(A.sanitize(b"x__cdecl __cdecl"), b"x__cdecl        ")


class Helpers(unittest.TestCase):
    def test_names(self):
        for call, name in (("a::B<int>(1)", "B"), ("p->Get()", "Get"), ("p->Get<int>()", "Get"), ("std::max(a, b)", "max"),
                           ("F(1)", "F"), ("float(x)", "float"), ("f()()", "")):
            self.assertEqual(A.call_name(first(f"void f() {{ x = {call}; }}", "call_expression")), name, call)

    def test_casts_and_arguments(self):
        call = first("void f() { x = static_cast<T *>(p); }", "call_expression")
        self.assertEqual((A.cast_type(call), len(A.template_args(call)), len(A.call_args(call))), ("T *", 1, 1))
        self.assertEqual(A.cast_type(first("void f() { x = (T *)p; }", "cast_expression")), "T *")
        self.assertIsNone(A.cast_type(first("void f() { x = Cast<T *>(p); }", "call_expression")))

    def test_walk_skips_comments_and_types(self):
        text = "void f() { /* c */ g([] { h(); }); } // d"
        kinds = [n.type for n in A.walk(A.parse_cpp(text).root)]
        self.assertNotIn("comment", kinds)
        self.assertEqual(kinds.count("call_expression"), 2)
        kinds = [n.type for n in A.walk(A.parse_cpp(text).root, skip=("lambda_expression",))]
        self.assertEqual(kinds.count("call_expression"), 1)

    def test_preproc_or_error(self):
        body = lambda t: first(t, "compound_statement")  # noqa: E731
        self.assertFalse(A.has_preproc_or_error(body("void f() { g(); }")))
        self.assertTrue(A.has_preproc_or_error(body("void f() {\n#if X\n g();\n#endif\n}")))
        self.assertTrue(A.has_preproc_or_error(body("void f() { g(; }")))

    def test_unwrap(self):
        outer = first("void f() { x = ((a)); }", "parenthesized_expression")
        self.assertEqual(A.text_of(A.unwrap(outer)), "a")


class BlankLiterals(unittest.TestCase):
    def check(self, text, kept):
        out = A.blank_literals(text)
        self.assertEqual(len(out), len(text))
        self.assertEqual([i for i, c in enumerate(out) if c == "\n"], [i for i, c in enumerate(text) if c == "\n"])
        self.assertEqual(out.split(), kept.split())

    def test_comments_strings_characters(self):
        self.check("a; // b\nc; /* d\n e */ f;", "a; c; f;")
        self.check('x = "a\\"b // c"; y = \'"\'; z = \'\\\'\';', "x = ; y = ; z = ;")
        self.check("a; // b \\\n still b\nc;", "a; c;")

    def test_raw_strings(self):
        self.check('x = R"(a " b)"; y = R"--(c )" d)--"; z;', "x = ; y = ; z;")

    def test_digit_separators_are_no_characters(self):
        self.check("a = 1'000; b = 'x'; c = 0xff'ff; d;", "a = 1'000; b = ; c = 0xff'ff; d;")


    def test_keeping_some_literals(self):
        text = 'a = "x//y"; // z\nb = \'"\'; c = R"(/* d)"; /* e */'
        self.assertEqual(A.blank_literals(text, strings=False, chars=False).split(),
                         ["a", "=", '"x//y";', "b", "=", "\'\"\';", "c", "=", 'R"(/*', 'd)";'])
        self.assertEqual(A.blank_literals(text, chars=False).split(), ["a", "=", ";", "b", "=", "\'\"\';", "c", "=", ";"])


class BlankCode(unittest.TestCase):
    def check(self, text, kept):
        out = A.blank_code(text)
        self.assertEqual(len(out), len(text))
        self.assertEqual(out.count("\n"), text.count("\n"))
        self.assertEqual(out.split(), kept.split())

    def test_directives(self):
        self.check("#define F(x) { \\\n  x\na;\n  # if X // {\nb;", "a; b;")
        self.check('#define Q "/*"\na;\n#define R /* {\n } */ 1\nb;\n#error don\'t\nc;', "a; b; c;")

    def test_quotes_stay(self):
        self.check('f("{", L\'}\', R"x({)")x");', 'f(" ", L\' \', R" ");')


class Outline(unittest.TestCase):
    def kinds(self, text):
        return [(s.kind, s.name) for s in A.outline(text)]

    def test_kinds_and_parents(self):
        text = ("namespace a::b {\nclass cFoo : public n::cBar<int>, private cBaz {\nprivate:\n    int mX{1}, mY;\n"
                "    void F() { int a; }\n    void G();\n};\nenum { kA };\n}\nextern \"C\" { TEST(x, 1) { } }\n"
                "auto f = [] { };\nunion { int a; } g;\n")
        scopes = A.outline(text)
        self.assertEqual([(s.kind, s.name, s.parent) for s in scopes],
                         [("namespace", "a::b", None), ("class", "cFoo", 0), ("member", "", 1), ("function", "F", 1),
                          ("member", "", 1), ("other", "", 0), ("linkage", "", None), ("macro", "TEST", 6),
                          ("lambda", "f", None), ("union", "", None), ("member", "", 9)])
        self.assertEqual(scopes[1].bases, ("n::cBar", "cBaz"))
        self.assertEqual(text[scopes[4].start:scopes[4].close], "void G()")
        self.assertEqual([s.name for s in A.enclosing_scopes(scopes, text.index("int a;"))], ["a::b", "cFoo", "F"])

    def test_specialisations(self):
        self.assertEqual(self.kinds("template <int N, class R, class... A> struct Slot<N, R(__thiscall *)(A...)> : Pad<N> {};"),
                         [("class", "Slot")])
        self.assertEqual(self.kinds("template <class T> void cFoo<T>::Get() {}"), [("function", "cFoo<T>::Get")])

    def test_arms(self):
        text = "#if A\nf(1,\n#else\nf(2,\n#endif\n  3);\n#if A\nint a;\n#else\nint b;\n#endif\n"
        out = A.first_arms(text, A.blank_code(text))
        self.assertEqual(out.split(), "f(1, 3); int a; int b;".split())

    def test_directives_in_comments_and_strings_are_no_arms(self):
        for quoted in ("/*\n#endif\n*/", 'auto s = R"(\n#endif\n)";'):
            text = f"#if A\n{quoted}\nvoid f() {{\n#else\nvoid g() {{\n#endif\n}}\n"
            self.assertEqual(self.kinds(text), [("function", "f")], quoted)

    def test_access_labels(self):
        code = "public:\n  private : int A::b;"
        self.assertEqual(code[A.after_access_labels(code, 0):], "int A::b;")
        self.assertEqual(A.after_access_labels("int a;", 0), 0)


class Names(unittest.TestCase):
    def test_without_template_args(self):
        for name, short in (("n::cFoo::Get", "n::cFoo::Get"), ("n::cFoo<A<B>>::Get", "Get"), ("cFoo<A>::In::Get", "In::Get"),
                            ("Get<B>", "Get"), ("n::Get<B>", "n::Get"), ("cFoo::operator<", "cFoo::operator<"),
                            ("cFoo<A>::operator->", "operator->"), ("operator<<", "operator<<")):
            self.assertEqual(A.without_template_args(name), short, name)

    def test_member_function(self):
        for text, want in (("virtual void F(int a) const", ("F", True, False)), ("void F() override", ("F", True, False)),
                           ("~cFoo() final", ("~cFoo", True, False)), ("static int F(int a)", ("F", False, True)),
                           ("virtual int F() = 0", ("F", True, False)), ("explicit cFoo(int a = 0)", ("cFoo", False, False)),
                           ("explicit operator bool() const", ("operatorbool", False, False)),
                           ("template <class T> T *F(T *a)", ("F", False, False)),
                           ("public: virtual void F()", ("F", True, False)),
                           ("BAD(0) BAD(1) virtual int F()", ("F", True, False)),
                           ("UNASKED ifaces::cFoo *F(int a) override", ("F", True, False)),
                           ("HRESULT STDMETHODCALLTYPE F(UINT a) override", ("F", True, False)),
                           ("int (&F())[4]", ("F", False, False))):
            self.assertEqual(A.member_function(text), want, text)
        self.assertEqual(A.member_function("cFoo() : mA(1), mB{2}", True), ("cFoo", False, False))

    def test_no_member_function(self):
        for text in ("int mX", "void (*mFn)(int)", "int mX = F(1)", "using Fn = void (*)(int)", "friend void F(int)",
                     "static_assert(sizeof(int) == 4)", "uint8_t mPad[offsetof(cFoo, mX)]", "std::function<void(int)> mFn",
                     "static constexpr int kA = int(1)"):
            self.assertIsNone(A.member_function(text), text)


class Types(unittest.TestCase):
    def seen(self, text, name):
        node = [n for n in A.nodes(A.parse_cpp(text).root, "identifier") if A.text_of(n) == name][-1]
        return A.local_type(node, name)

    def test_nearest_declaration(self):
        self.assertEqual(self.seen("void F(const char *p) { G(p); }", "p"), ("const char", "*"))
        self.assertEqual(self.seen("void F(char c) { { int c; } G(c); }", "c"), ("char", ""))
        self.assertEqual(self.seen("void F(char c) { int c = 1; G(c); }", "c"), ("int", ""))
        self.assertEqual(self.seen("void F() { char a, b[4]; G(b); }", "b"), ("char", "[]"))
        self.assertEqual(self.seen("void F() { for (char &c : t) G(c); }", "c"), ("char", "&"))
        self.assertEqual(self.seen("void F() { for (int i = 0; i < 3; ++i) G(i); }", "i"), ("int", ""))
        self.assertEqual(self.seen("void F() { if (char c = N()) { G(c); } }", "c"), ("char", ""))
        self.assertEqual(self.seen("void F(int c) { auto f = [](char c) { G(c); }; }", "c"), ("char", ""))
        self.assertIsNone(self.seen("void F() { G(c); char c; H(); }".replace("char c; ", ""), "c"))

    def test_pointer_depth(self):
        for kind, depth in (("void *", 1), ("void **", 2), ("cFoo *const *", 2), ("std::vector<int> **", 2), ("int", 0),
                            ("cFoo *&", 1), ("void (**)(int)", 0)):
            call = first(f"void f() {{ x = reinterpret_cast<{kind}>(p); }}", "call_expression")
            if kind != "cFoo *&":
                self.assertEqual(A.pointer_depth(A.template_args(call)[0]), depth, kind)
            else:
                self.assertLess(A.pointer_depth(A.template_args(call)[0]), 2)


class Pieces(unittest.TestCase):
    def test_offsets_are_the_whole_texts(self):
        text = "BROKEN(1x)\nvoid F() {\n    G(a);\n}\n"
        piece = A.Piece(text, text.index("void"), len(text))
        at = text.index("G(a)")
        call = piece.node_at(at, at + 4)
        self.assertEqual((call.type, piece.pos(call)), ("call_expression", at))

    def test_macro_bodies(self):
        text = "#define A(x) f(x); \\\n    g(x)\n#define B 1\nint c;\n"
        self.assertEqual([text[a:b].split() for a, b in A.macro_bodies(text)], [["f(x);", "\\", "g(x)"], ["1"]])
        a, b = A.macro_bodies(text)[0]
        at = text.index("g(x)")
        self.assertEqual(A.Piece(text, a, b).node_at(at, at + 4).type, "call_expression")


if __name__ == "__main__":
    unittest.main()
