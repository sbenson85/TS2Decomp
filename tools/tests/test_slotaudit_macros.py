#!/usr/bin/env python3
"""Tests for tools/slotaudit.py's expand_class_macros: classes declared through a file's own function-like macro
(lane 261202c's NGZ_COMMAND_CLASS) are seen by the class scans, and every line number of the file is unchanged.
Synthetic sources: no game bytes.

Run: tools/py -I tools/tests/test_slotaudit_macros.py
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import slotaudit as sa  # noqa: E402

HEADER = """#pragma once
namespace n {
#define MY_COMMAND(name)                              \\
    class c##name##Command : public cCommand          \\
    {                                                 \\
    public:                                           \\
        bool Execute(int argc) override;              \\
        const char *GetHelp() const override;         \\
    }

MY_COMMAND(Alpha);
MY_COMMAND(
    Beta);
int marker; // line 14
}
"""


class ExpandClassMacros(unittest.TestCase):
    def test_lines_unchanged(self):
        out = sa.expand_class_macros(HEADER)
        self.assertEqual(out.count("\n"), HEADER.count("\n"))
        self.assertEqual(out.splitlines()[13].strip(), "int marker; // line 14")

    def test_classes_found(self):
        out = sa.expand_class_macros(HEADER)
        names = [short for short, _, body in sa.class_bodies(out)]
        self.assertEqual(names, ["cAlphaCommand", "cBetaCommand"])
        body = dict((s, b) for s, _, b in sa.class_bodies(out))["cAlphaCommand"]
        self.assertIn("Execute(int argc) override", body)

    def test_class_files_sees_macro_class(self):
        texts = {"src/n/Commands.h": sa.expand_class_macros(HEADER), "src/n/Other.h": "int x;\n"}
        self.assertEqual(sa.class_files("cBetaCommand", texts), ["src/n/Commands.h"])

    def test_expansion_is_on_the_use_line(self):
        out = sa.expand_class_macros(HEADER).splitlines()
        self.assertIn("class cAlphaCommand : public cCommand", out[10])
        self.assertIn("class cBetaCommand", out[11])

    def test_no_macro_text_unchanged(self):
        text = "class cA : public cB { void F() override; };\n#define TWICE(x) ((x) * 2)\nint y = TWICE(3);\n"
        self.assertIs(sa.expand_class_macros(text), text)

    def test_define_line_not_expanded(self):
        out = sa.expand_class_macros(HEADER)
        self.assertIn("#define MY_COMMAND(name)", out)

    def test_wrong_arity_left_alone(self):
        text = HEADER.replace("MY_COMMAND(Alpha);", "MY_COMMAND(Alpha, Extra);")
        names = [short for short, _, _ in sa.class_bodies(sa.expand_class_macros(text))]
        self.assertEqual(names, ["cBetaCommand"])


if __name__ == "__main__":
    unittest.main()
