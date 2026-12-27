"""shape.py's "headers with no virtual" count: a derived class that only marks its members `override` has virtuals."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import shape  # noqa: E402


def has_virtual(code):
    return bool(shape.VIRTUAL.search(shape.strip(code)))


class Virtual(unittest.TestCase):
    def test_virtual_keyword(self):
        self.assertTrue(has_virtual("class A {\n    virtual void F();\n};\n"))

    def test_override_only_header(self):
        self.assertTrue(has_virtual("class B : public A {\n    void F() override;\n};\n"))
        self.assertTrue(has_virtual("class B : public A {\n    ~B() override;\n};\n"))
        self.assertTrue(has_virtual("class B : public A {\n    bool G(uint32_t id) const override; // slot 3\n};\n"))
        self.assertTrue(has_virtual("class B : public A {\n    void F() noexcept override {}\n};\n"))
        self.assertTrue(has_virtual("class B : public A {\n    void F() final;\n};\n"))

    def test_plain_header(self):
        self.assertFalse(has_virtual("struct P {\n    int x;\n    void F() const;\n};\n"))
        self.assertFalse(has_virtual("int override = 1;\nvoid F(int final);\n"))
        self.assertFalse(has_virtual("// void F() override;\nstruct P { int a; };\n"))
        self.assertFalse(has_virtual('const char *s = "virtual";\n'))

    def test_real_overriding_headers_count(self):
        root = Path(__file__).resolve().parents[2]
        for name in ("src/gz/cGZWin.h", "src/gz/cGZPropertySet.h"):
            p = root / name
            if p.exists():
                self.assertTrue(has_virtual(p.read_text(encoding="utf-8", errors="replace")), name)


if __name__ == "__main__":
    unittest.main()
