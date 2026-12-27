#!/usr/bin/env python3
"""Tests for tools/narrowing.py: which sentences claim a narrowing, which addresses count as the original's code, the
narrowing sections of a test's header, and the two findings (no instruction RVA, said on one side only).

Run: tools/py -I tools/tests/test_narrowing.py
"""
import contextlib
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import narrowing as N  # noqa: E402

STATUS, TEST = "db/status/cFoo.jsonl", "tests/foo.cpp"


def row(notes, rva="0x608870", name="cFoo::Draw", **extra):
    return {"rva": rva, "name": name, "status": "verified", "src": "src/foo.cpp", "test": TEST, "notes": notes, **extra}


def header(*lines):
    return "".join(f"// {line}\n" if line else "//\n" for line in lines) + '#include "x.h"\nDIFF_TEST(Foo_Draw, 0x608870)\n{\n}\n'


class Claims(unittest.TestCase):
    def claim(self, text):
        self.assertTrue(N.claims(text), text)

    def quiet(self, text):
        self.assertEqual(N.claims(text), [], text)

    def test_the_words_a_narrowing_is_written_in(self):
        for text in ("Narrowed: the child list is never empty.", "Precondition: mOwner is set.",
                     "The padding byte does not compare.", "Test narrowing at 0x608881.",
                     "The test never passes a null name.", "The test always has a valid owner.",
                     "The test only runs with 1 to 8 entries.", "This test skips the overflowing count.",
                     "The comparison omits the reserved word.", "Our test forces the flag on.",
                     "mList is read unchecked, so the test always fills it.", "The DIFF_TEST only tests loaded states."):
            self.claim(text)

    def test_the_same_words_about_the_function_itself(self):
        for text in ("Skips hidden children.", "Omits the header when the list is empty.", "Forces a redraw.",
                     "Reads mCount unchecked.", "The manager always has a root window.", "Never passes the flag on.",
                     "Converts to a narrow string.", "Narrowed to 8 bits before the store.",
                     "The narrow text is copied.", "Hooked; killed by 3 mutants."):
            self.quiet(text)

    def test_mutant_lists_log_rules_and_references_are_no_claims(self):
        self.quiet("Mutants killed: first marker; the test's segment skip; quality.")
        self.quiet("Getters without an effect are not compared.")
        self.quiet("Narrowings are in the test's header.")
        self.assertEqual(N.claims("4 mutants killed. Narrowed: the list is never empty."),
                         ["Narrowed: the list is never empty."])

    def test_addresses(self):
        self.assertEqual(N.rvas("0x608881, 0x0060a000 and 0x608881 again"), [0x608881, 0x60a000])
        # an offset, a mask, an interface id past the image and a short constant are none
        self.assertEqual(N.rvas("+0x608881 0xf0 0x6f1568e 0x456b8f1d"), [])


    def test_a_function_in_the_first_64_kb_has_short_addresses(self):
        self.assertEqual(N.rvas("0x1f52 reads +0x1f60, 0x20 into the 0x4000 bytes", 0x1f40), [0x1f52])
        self.assertEqual(N.rvas("0x1f52"), [])
        self.assertEqual(N.rvas("0x1f52", 0x608870), [])


class HeaderItems(unittest.TestCase):
    def test_bullets_and_a_plain_paragraph(self):
        text = header("cFoo.", "", "Narrowings:", "- 0x608870: the list is never", "  empty (0x608881)",
                      "- 0x608990 (Clear): one owner", "", "Not a part of it.")
        self.assertEqual([(i.line, i.text) for i in N.header_items(text)],
                         [(4, "0x608870: the list is never empty (0x608881)"), (6, "0x608990 (Clear): one owner")])
        text = header("Narrowed: 0x608870 gets a list,", "0x608881 reads it unchecked.")
        self.assertEqual([i.line for i in N.header_items(text)], [1])

    def test_an_address_before_the_first_bullet_counts_for_all(self):
        items = N.header_items(header("Narrowings (0x608881 dereferences the owner):", "- Draw", "- Clear"))
        self.assertEqual([i.shared for i in items], [[0x608881], [0x608881]])

    def test_other_headings_and_none(self):
        self.assertEqual(N.header_items(header("Narrow strings:", "- are converted")), [])
        self.assertEqual(N.header_items(header("Narrowings: none.")), [])
        self.assertEqual(N.header_items("int x;\n// Narrowings:\n// - after code\n"), [])

    def test_the_functions_an_item_is_about(self):
        item = N.header_items(header("Narrowed:", "- 0x9483ba, 0x945b54 (MoveCell) and Draw 0x943aed: 0x608881 reads"))[0]
        self.assertEqual(N.subjects(item), [0x9483ba, 0x945b54, 0x943aed])


class Check(unittest.TestCase):
    def check(self, rows, tests, **kw):
        return N.check([(STATUS, r) for r in rows], tests, **kw)

    def test_both_sides_with_an_address_are_clean(self):
        got = self.check([row("Narrowed: the list is never empty (0x608881 reads the first).")],
                         {TEST: header("Narrowings:", "- 0x608870: the list is never empty, see 0x608881.")})
        self.assertEqual(got, ([], []))

    def test_a_comment_in_the_function_s_own_test_is_the_other_side(self):
        text = '#include "x.h"\nDIFF_TEST(Foo_Draw, 0x608870)\n{\n    // never run with an empty list\n}\n'
        self.assertEqual(self.check([row("Narrowed: list not empty, 0x608881.")], {TEST: text}), ([], []))
        other = text.replace("0x608870", "0x608990")
        self.assertEqual(len(self.check([row("Narrowed: list not empty, 0x608881.")], {TEST: other})[1]), 1)

    def test_a_low_function(self):
        low = row("Narrowed: the list is never empty (0x1f52).", rva="0x1f40")
        text = "DIFF_TEST(Foo_Draw, 0x1f40)\n{\n    // never run with an empty list\n}\n"
        self.assertEqual(self.check([low], {TEST: text}), ([], []))
        self.assertEqual(len(self.check([{**low, "notes": "Narrowed: 0x4000 bytes at most."}], {TEST: text})[0]), 1)

    def test_no_address_in_the_notes_or_in_the_header(self):
        evidence, _ = self.check([row("Narrowed: the list is never empty.")], {})
        self.assertEqual(len(evidence), 1)
        self.assertIn("0x608870", evidence[0])
        self.assertIn(STATUS, evidence[0])
        evidence, _ = self.check([], {TEST: header("Narrowings:", "- Draw: the list is never empty")})
        self.assertEqual(len(evidence), 1)
        self.assertIn(f"{TEST}:2", evidence[0])

    def test_an_interface_id_is_no_address(self):
        evidence, _ = self.check([row("Narrowed: the resource always answers cIFoo (0x6f1568e).")], {})
        self.assertEqual(len(evidence), 1)

    def test_only_in_the_notes(self):
        evidence, sided = self.check([row("Narrowed: the list is never empty (0x608881).")], {TEST: header("cFoo.")})
        self.assertEqual(evidence, [])
        self.assertEqual(len(sided), 1)
        self.assertIn("notes only", sided[0])

    def test_only_in_the_test(self):
        tests = {TEST: header("Narrowings:", "- 0x608870: the list is never empty, 0x608881")}
        _, sided = self.check([row("Draws the children.")], tests)
        self.assertEqual(len(sided), 1)
        self.assertIn("only in the test", sided[0])
        # the row the branch leaves alone counts too, and a function without a row is nobody's
        _, sided = self.check([], tests, all_rows={0x608870: row("Draws the children.")})
        self.assertEqual(len(sided), 1)
        self.assertEqual(self.check([], tests), ([], []))

    def test_what_was_there_before_is_not_asked_for(self):
        old = row("Narrowed: the list is never empty.")
        self.assertEqual(self.check([{**old, "in_effect": "callers"}], {}, old_rows={old["rva"]: old}), ([], []))
        text = header("Narrowings:", "- Draw: the list is never empty")
        self.assertEqual(self.check([], {TEST: text + "// more\n"}, old_tests={TEST: text}), ([], []))

    def test_a_row_without_a_test_narrows_nothing(self):
        self.assertEqual(self.check([row("Precondition: called on the main thread.", test=None)], {}), ([], []))


class CitedCode(unittest.TestCase):
    """Process review 5, 3.2: any second number passed, `0x10000` of a mask included."""

    IMAGE = N.Functions([
        {"rva": "0xff30", "size": 0x400, "callees": []},  # 0x10000 lies in it
        {"rva": "0x123450", "size": 0x80, "callees": ["0x200000", "KERNEL32.DLL!Sleep"]},
        {"rva": "0x200000", "size": 0x40, "callees": []},
        {"rva": "0x300000", "size": 0x40, "callees": ["0x123450"]},
        {"rva": "0x400010", "size": 0x40, "callees": []},
        {"rva": "0x500000", "size": 0x20, "kind": "missed", "callers": ["0x123470"], "callees": []}])

    def cite(self, words, functions=IMAGE):
        """(evidence findings, relations of what counts) for notes and a header item that cite `words`."""
        cited = []
        notes = f"Narrowed: the flags word is not compared, {words}."
        evidence, _ = N.check([(STATUS, row(notes, rva="0x123450"))],
                              {TEST: header("Narrowings:", f"- 0x123450: the flags word is not compared, {words}.")},
                              functions=functions, cited=cited)
        return evidence, [how for _, _, how in cited]

    def test_a_mask_is_no_instruction(self):
        evidence, cited = self.cite("a mask of `0x10000`")
        self.assertEqual((len(evidence), cited), (2, []))
        self.assertIn("(0x10000: no code of the original, or a constant)", evidence[0])
        for words in ("0x10000", "0x1ffff", "0x400000", "a size of 0x400014", "0x400014 bytes", "flags 0x400014"):
            evidence, cited = self.cite(words)
            self.assertEqual((len(evidence), cited), (2, []), words)

    def test_code_counts_and_says_whose_it_is(self):
        for words, how in (("see 0x123470", "subject"), ("0x200008 checks it", "callee"), ("0x500004 checks it", "callee"),
                           ("0x300010 sets it", "caller"), ("0x400014 shows it", "elsewhere"),
                           ("a key without the value: 0x400014 shows it", "elsewhere"),
                           ("without that value 0x400010 reads rubbish", "elsewhere"),  # a function's own address
                           ("mask at 0x123460", "subject"), ("bit 0x200000", "callee")):
            self.assertEqual(self.cite(words), ([], [how, how]), words)

    def test_an_address_in_no_function_is_no_code(self):
        self.assertEqual(len(self.cite("the vtable 0xda7d50")[0]), 2)
        self.assertEqual(len(self.cite("0x123450 itself")[0]), 2)
        self.assertEqual(self.cite("a mask of 0x10000, set at 0x123470"), ([], ["subject", "subject"]))

    def test_without_the_lists_nothing_is_validated(self):
        self.assertEqual(self.cite("the vtable 0xda7d50", functions=None)[0], [])
        with tempfile.TemporaryDirectory() as empty:
            self.assertIsNone(N.known_functions(empty))

    def test_the_checkout_s_lists(self):
        image = N.known_functions()
        self.assertEqual(image.at(0x1000), 0x1000)
        self.assertIsNone(image.at(0xda7d50))  # a vtable
        self.assertEqual(image.relation(0x10000, [0x123450]), "elsewhere")  # in a range, so the value itself must tell


class Branch(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.git("init", "-b", "main")
        self.write(STATUS, row("Draws."), row("Narrowed: old and uncited.", rva="0x608990", name="cFoo::Clear"))
        self.write(TEST, header("cFoo."))
        self.commit("base")
        self.git("checkout", "-b", "lane")

    def git(self, *args):
        return subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@example.invalid", "-c", "core.autocrlf=false",
                               *args], cwd=self.root, check=True, capture_output=True, text=True).stdout.strip()

    def write(self, name, *what):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("".join(w if isinstance(w, str) else json.dumps(w) + "\n" for w in what), encoding="utf-8",
                        newline="\n")

    def commit(self, message):
        self.git("add", "-A")
        self.git("commit", "-m", message)

    def found(self):
        return N.branch_check(self.git("merge-base", "main", "lane"), "lane", self.root)

    def test_reads_only_what_the_branch_changes(self):
        self.assertEqual(self.found(), ([], []))
        self.write(STATUS, row("Narrowed: the list is never empty."),
                   row("Narrowed: old and uncited.", rva="0x608990", name="cFoo::Clear"))
        self.commit("notes")
        evidence, sided = self.found()
        self.assertEqual(len(evidence), 1)
        self.assertIn("0x608870", evidence[0])
        self.assertEqual(len(sided), 1)  # the test file, which the branch leaves alone, says nothing

    def test_a_renamed_test_and_the_command_line(self):
        self.git("mv", TEST, "tests/bar.cpp")
        self.write(STATUS, row("Draws.", test="tests/bar.cpp"),
                   row("Narrowed: old and uncited.", rva="0x608990", name="cFoo::Clear"))
        self.commit("rename")
        self.assertEqual(self.found(), ([], []))
        with mock.patch.object(N, "_git", side_effect=lambda root, *a, **k: subprocess.run(
                ["git", *a], cwd=self.root, input=k.get("data"), capture_output=True, check=True).stdout):
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                self.assertEqual(N.main(["lane"]), 0)
            self.assertIn("0 without an instruction RVA, 0 one-sided", out.getvalue())
            self.write("tests/bar.cpp", header("Narrowed: never empty."))
            self.commit("narrow")
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(N.main(["lane"]), 1)

    def test_own_entry_rva_and_broad_mention_do_not_bypass(self):
        # M1: citing only the function's own entry RVA does not satisfy the instruction-RVA requirement
        ev, _ = N.check([(STATUS, row("Narrowed: skips empty at 0x608870."))], {TEST: header("Narrowings:", "- 0x608870: skips empty.")})
        self.assertEqual(len(ev), 2)
        # M2: bare "always" in status notes does not satisfy the other-side mention requirement
        _, sided = N.check([(STATUS, row("Always returns zero at entry."))],
                           {TEST: header("Narrowings:", "- 0x608870: skips null branch (0x608881).")})
        self.assertEqual(len(sided), 1)


if __name__ == "__main__":
    unittest.main()
