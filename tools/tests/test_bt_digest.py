"""tools/bt.py: the digest groups build errors by cause and failing tests by first failure line."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import bt  # noqa: E402

R = str(bt.ROOT)

BUILD = [
    R + r"\tests\a.cpp(12,5): error C2039: 'mVTable': is not a member of 'cError' [" + R + r"\build\difftest.vcxproj]",
    R + r"\tests\b.cpp(40,9): error C2039: 'mVTable': is not a member of 'cError' [" + R + r"\build\difftest.vcxproj]",
    R + r"\tests\b.cpp(40,9): error C2039: 'mVTable': is not a member of 'cError' [" + R + r"\build\difftest.vcxproj]",
    R + r"\src\rz\x.h(7): error C2061: syntax error: identifier 'cFoo' [" + R + r"\build\difftest.vcxproj]",
    r"a.obj : error LNK2019: unresolved external symbol _Foo referenced in function _Bar [x.vcxproj]",
    r"b.obj : error LNK2019: unresolved external symbol _Foo referenced in function _Baz [x.vcxproj]",
    "(3 compiler warning lines; build without -Summary to see them)",
]

TESTS = [
    "[fail] RZLock_Create (rva 0x1af000)",
    "    case 3: field +0x4 differs: 0x10 vs 0x20",
    "    more",
    "[fail] RZLock_Destroy (rva 0x1af100)",
    "    case 9: field +0x4 differs: 0x11 vs 0x21",
    "[error] RZLock_Other (rva 0x1af200)",
    "    exception 0xc0000005 at 0x00401000",
    "DIED in test RZLock_Boom",
    "difftest.exe died with 0xc0000005",
    "120 run, 3 failed",
]


def test_build_errors_grouped():
    groups = bt.build_errors(BUILD)
    assert [(c, len(s)) for c, _, s in groups] == [("C2039", 2), ("C2061", 1), ("LNK2019", 2)], groups
    assert groups[0][2] == [("tests/a.cpp", "12"), ("tests/b.cpp", "40")], groups[0]
    assert groups[2][1] == "unresolved external symbol _Foo" and groups[2][2][1][0] == "_Baz", groups[2]
    text = "\n".join(bt.digest(BUILD))
    assert "BUILD FAILED: 5 error site(s)" in text and "3 distinct cause(s)" in text, text
    assert "tests/a.cpp:12, tests/b.cpp:40" in text and "compiler warning lines" in text, text


def test_linker_errors_are_shown():  # lane 261224zh: 38 unresolved externals read "Build failed"
    msvc = [r'ts2core.lib(cFoo.obj) : error LNK2019: unresolved external symbol "public: void __thiscall cBar::Go(void)" '
            r'(?Go@cBar@@QAEXXZ) referenced in function "void __cdecl Use(void)" (?Use@@YAXXZ)',
            r"LINK : fatal error LNK1104: cannot open file 'build\mut\Release\difftest.exe'",
            r"Release\difftest.exe : fatal error LNK1120: 1 unresolved externals", "Build failed"]
    groups = bt.build_errors(msvc)
    assert [(c, s[0][0]) for c, _, s in groups] == [
        ("LNK2019", '"void __cdecl Use(void)" (?Use@@YAXXZ)'), ("LNK1104", "LINK"), ("LNK1120", "Release/difftest.exe")], groups
    text = "\n".join(bt.digest(msvc))
    assert "BUILD FAILED: 3 error site(s)" in text and "cBar::Go" in text and "cannot open file" in text, text
    lld = ["lld-link: error: undefined symbol: public: void __thiscall cBar::Go(void)",
           r">>> referenced by CMakeFiles\difftest.dir\Release\tests\a.obj:(void __cdecl Use(void))",
           r">>> referenced by ts2core.lib(cFoo.obj):(public: void __thiscall cFoo::Run(void))",
           ">>> referenced 2 more times", "",
           "lld-link: error: could not open 'missing.obj': no such file or directory", "Build failed"]
    groups = bt.build_errors(lld)
    assert groups == [("lld-link", "unresolved external symbol public: void __thiscall cBar::Go(void)",
                       [("void __cdecl Use(void)", ""), ("public: void __thiscall cFoo::Run(void)", "")]),
                      ("lld-link", "could not open 'missing.obj': no such file or directory", [])], groups
    text = "\n".join(bt.digest(lld))
    assert "BUILD FAILED: 3 error site(s)" in text and "2 distinct cause(s)" in text and "missing.obj" in text, text


def test_selective_build_lines_are_shown():
    lines = ["difftest: selective build in build-sel\\: 320 of 2129 test files, 1 with a selected test", "5 run, 0 failed",
             "difftest: WARNING selective runner: 1 selected test(s) of tests/ did not run: A"]
    assert bt.digest(lines) == lines, bt.digest(lines)


def test_failures_grouped():
    groups = bt.failures(TESTS)
    assert [names for _, names, _ in groups] == [["RZLock_Create", "RZLock_Destroy"], ["RZLock_Other"]], groups
    text = "\n".join(bt.digest(TESTS))
    assert "TESTS FAILED: 3 test(s), 2 distinct" in text and "120 run, 3 failed" in text, text
    assert "DIED in test RZLock_Boom" in text and "x2: RZLock_Create, RZLock_Destroy" in text, text


def test_clean_run():
    assert bt.digest(["812 run, 0 failed"]) == ["812 run, 0 failed"]


if __name__ == "__main__":
    for name, fn in list(globals().items()):
        if name.startswith("test_"):
            fn()
            print("ok", name)
