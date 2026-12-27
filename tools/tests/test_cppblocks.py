#!/usr/bin/env python3
"""Tests for tools/cppblocks.py: which function or test each brace block is, whatever stands around it.

Run: tools/py -I tools/tests/test_cppblocks.py
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import cppblocks as C  # noqa: E402


def quals(text):
    return [b.qual for b in C.blocks(text)]


class Blank(unittest.TestCase):
    def test_code_and_quotes_stay_at_their_offsets(self):
        text = 'a("x{", \'{\'); // {\n#define M {\\\n  {\nb(R"q({")q"); /* {\n */ c;'
        out = C.blank(text)
        self.assertEqual(len(out), len(text))
        self.assertEqual(out.count("\n"), text.count("\n"))
        self.assertNotIn("{", out)
        self.assertEqual("".join(out.split()), 'a("",\'\');b(R"");c;')

    def test_wide_characters_and_digit_separators(self):
        self.assertEqual(C.blank("x = L'{'; y = 1'000; z = u'\\''; w;"), "x = L' '; y = 1'000; z = u'  '; w;")


class Blocks(unittest.TestCase):
    def test_offsets(self):
        text = "\n// {\nint F(int a) // }\n{\n    return a;\n}\n"
        (b,) = C.blocks(text)
        self.assertEqual((b.name, b.qual, b.kind), ("F", "F", "function"))
        self.assertTrue(text[b.start:].startswith("int F("))
        self.assertEqual((text[b.open], text[b.close]), ("{", "}"))
        self.assertEqual(text[b.open + 1:b.close].strip(), "return a;")

    def test_braces_in_comments_and_literals(self):
        text = ("void A() { /* } */ s = \"}\"; c = '}'; w = L'}'; // }\n}\n"
                'void B() { r = R"({ " } )"; q = R"x()" } )x"; }\n'
                "void C() { n = 1'000'000; }\n")
        self.assertEqual(quals(text), ["A", "B", "C"])
        self.assertEqual([text.count("\n", 0, b.close) for b in C.blocks(text)], [1, 2, 3])

    def test_namespaces_classes_and_linkage(self):
        text = ("namespace a::b {\nnamespace {\nclass cFoo : public cBar<int>, private c::Baz {\npublic:\n    cFoo();\n"
                "    ~cFoo() {}\n    int Get() const override { return 1; }\n    struct In { void F() {} };\n};\n}\n}\n"
                'extern "C" {\nvoid Exported() {}\n}\nextern "C" void One() {}\n'
                "struct __declspec(novtable) Q { void F() {} };\nunion U { U() {} };\n")
        self.assertEqual(quals(text), ["cFoo::~cFoo", "cFoo::Get", "In::F", "Exported", "One", "Q::F", "U::U"])

    def test_members_defined_outside(self):
        text = ("n::cFoo::cFoo(int a) : cBase(a), mA(1), mB{a}, mC{}\n{ x(); }\nn::cFoo::~cFoo() { }\n"
                "bool cFoo::operator==(const cFoo &o) const { return true; }\nvoid *cFoo::operator new(size_t n) { return 0; }\n"
                "int cFoo::operator()(int a) { return a; }\ncFoo::operator bool() const { return true; }\n"
                "cFoo::operator const char *() const { return 0; }\n")
        self.assertEqual(quals(text), ["n::cFoo::cFoo", "n::cFoo::~cFoo", "cFoo::operator==", "cFoo::operatornew",
                                       "cFoo::operator()", "cFoo::operatorbool", "cFoo::operatorconstchar*"])
        self.assertIn("x();", text[C.blocks(text)[0].open:C.blocks(text)[0].close])  # not `mB{a}`

    def test_templates(self):
        text = ("template <class T> struct Box { T Get() { return v; } };\ntemplate <class T> T Box<T>::Take() { return v; }\n"
                "template <> int Value<int>(int a) { return a; }\ntemplate <> struct Box<int> { int Only() { return 1; } };\n"
                "template <void (*Body)(int)> void Run() { Body(1); }\n")
        # A scope or a name with template arguments is left out: status rows spell those in several ways.
        self.assertEqual(quals(text), ["Box::Get", "Take", "Value", "Box::Only", "Run"])

    def test_headers_with_other_brackets(self):
        text = ("void Log(int a, std::vector<int> more = {}) { a; }\nint (&Table())[4] { return t; }\n"
                "void (*Pick(int a))(int) { return 0; }\nauto Sum(int a) -> decltype(a) { return a; }\n"
                "void F() noexcept(true) { }\ncFoo::cFoo() try : mA(1) { a(); } catch (...) { b(); }\n")
        self.assertEqual(quals(text), ["Log", "Table", "Pick", "Sum", "F", "cFoo::cFoo"])

    def test_lambdas_and_initialisers(self):
        text = ("static auto Plain = [](int a) { return a; };\nconstexpr auto kSlots = [] { return Make(); }();\n"
                "const Row kRows[] = {{1, [](int a) { return a; }}, {2, nullptr}};\nenum : unsigned { kA = F(1) };\n"
                "inline constexpr auto kTable = Table<3>([](auto n) { return n; });\nint x{1}, y{2};\n"
                "void Outer() { auto in = [](int a) { return a; }; struct S { void M() {} }; }\n")
        self.assertEqual(quals(text), ["Plain", "kSlots", "Outer"])

    def test_calling_conventions(self):
        text = ("BOOL WINAPI Entry(HINSTANCE h) { return 1; }\nvoid *WINAPI Hook(void *p) { return p; }\n"
                "int __fastcall Adapter(void *self, void *) { return 1; }\n"
                "struct S { HRESULT STDMETHODCALLTYPE Lock(UINT a) override { return 0; } };\n")
        self.assertEqual(quals(text), ["Entry", "Hook", "Adapter", "S::Lock"])

    def test_code_the_grammar_cannot_read_stays_local(self):
        text = ("TS2_OWNED_STATIC(uint8_t, 10cb078);\nNO_SEMICOLON(a, b)\nvoid A() { __asm { mov eax, [esp + 4] } }\n"
                "struct Fake : cIThing {\n    BAD(0) BAD(1)\n    virtual int Get() { return 1; }\n"
                '    BAD_NAMED("Set", 2) BAD_NAMED("Put", 3)\n    virtual void Take(int a) { }\n    UNASKED\n'
                "    ifaces::cThing *Find(int a) override { return 0; }\n};\n"
                "void B() { self->cFoo::~cFoo(); (self->*fn)(1); }\nvoid C() {}\n")
        self.assertEqual(quals(text), ["A", "Fake::Get", "Fake::Take", "Fake::Find", "B", "C"])

    def test_conditional_code(self):
        both = "#if X\nvoid A() { }\n#else\nvoid A() { a(); }\n#endif\nvoid B() { }\n"
        self.assertEqual(quals(both), ["A", "A", "B"])  # whole in both arms: both are seen
        split = ("#if X\nvoid A(int a) {\n#elif Y\nvoid A(long a) {\n#else\nvoid A() {\n#endif\n    b();\n}\n"
                 "void B()\n{\n#  if X\n    if (a) {\n#  else\n    if (b) {\n#  endif\n        c();\n    }\n}\nvoid D() { }\n")
        self.assertEqual(quals(split), ["A", "B", "D"])  # one closing brace for three opening ones

    def test_unfinished_text(self):
        self.assertEqual(quals("void A() { }\nnamespace n {\nvoid B() { }\n"), ["A", "B"])
        self.assertEqual(quals("} } void A() { }\n"), ["A"])
        self.assertEqual(quals(""), [])

    def test_enclosing(self):
        text = "void A() { auto f = [] { x; }; }\nint g;\n"
        bs = C.blocks(text)
        self.assertEqual(C.enclosing(bs, text.index("x;")).qual, "A")
        self.assertIsNone(C.enclosing(bs, text.index("int g")))


class TestBlocks(unittest.TestCase):
    def test_diff_tests(self):
        text = ("DIFF_TEST(Foo_Hex, 0x1000)\n{\n    ctx.Fail(\"}\"); // }\n}\n"
                "// DIFF_TEST(Gone, 0x1) { }\nDIFF_TEST(Foo_Const,\n          kFoo) { Run(ctx, [] { return 1; }); }\n"
                "static void Helper() { }\nDIFF_TEST(Foo_Sum, kBase + 0x10)\n{\n}\n")
        self.assertEqual([(b.name, b.kind) for b in C.blocks(text)],
                         [("Foo_Hex", "test"), ("Foo_Const", "test"), ("Helper", "function"), ("Foo_Sum", "test")])
        tests = C.test_blocks(text)
        self.assertEqual([(t.name, t.rva) for t in tests],
                         [("Foo_Hex", "0x1000"), ("Foo_Const", "kFoo"), ("Foo_Sum", "kBase + 0x10")])
        self.assertTrue(text[tests[0].start:tests[0].end].endswith("// }\n}"))

    def test_in_a_namespace_or_after_a_macro(self):
        text = "namespace {\nstruct S { int a; };\nDIFF_TEST(A, 0x1) { }\n}\nTABLE(x, y)\nDIFF_TEST(B, 0x2) { }\n"
        self.assertEqual([(b.name, b.qual, b.kind) for b in C.blocks(text)], [("A", "A", "test"), ("B", "B", "test")])

    def test_wrapper_macros_from_a_header(self):
        defs = "#define PAIR_TEST(Name, ...) \\\n    DIFF_TEST(Pair_##Name, __VA_ARGS__) \\\n    { Pair(ctx); }\n"
        text = "PAIR_TEST(Get, 0x10)\nPAIR_TEST(Set, 0x20)\n"
        self.assertEqual([(t.name, t.rva) for t in C.test_blocks(text, defs)], [("Pair_Get", "0x10"), ("Pair_Set", "0x20")])

    def test_calls_of_a_wrapper_macro_before_a_test(self):
        defs = "#define FACE_TEST(Name, rva) \\\n    DIFF_TEST(Face_##Name, rva) \\\n    { Pair(ctx); }\n"
        text = "FACE_TEST(Get, 0x10)\nFACE_TEST(Set, (0x20))\nDIFF_TEST(Own, 0x30)\n{\n    F();\n}\n"
        tests = C.test_blocks(text, defs)
        self.assertEqual([(t.name, t.rva) for t in tests], [("Face_Get", "0x10"), ("Face_Set", "(0x20)"), ("Own", "0x30")])
        self.assertEqual(text[tests[2].start:tests[2].end], text[text.index("DIFF_TEST"):-1])

    def test_wrapper_macro_with_a_body(self):
        defs = "#define OCC_TEST(name, rva) static void name##B(C &c); DIFF_TEST(name, rva) { name##B(c); } static void name##B(C &c)\n"
        text = "OCC_TEST(Occ, 0x30)\n{\n    if (a) { b(); }\n}\nvoid F() { }\n"
        self.assertEqual([(b.name, b.kind) for b in C.blocks(text)], [("OCC_TEST", "function"), ("F", "function")])
        (t,) = C.test_blocks(text, defs)
        self.assertEqual(text[t.start:t.end], text[:text.index("\nvoid F")])

    def test_leading_comment(self):
        text = "int a;\n// 0x1000: one\n// two\nvoid F() { }\n"
        self.assertEqual(C.leading_comment_start(text, C.blocks(text)[0].start), text.index("// 0x1000"))


if __name__ == "__main__":
    unittest.main()
