#!/usr/bin/env python3
"""Tests for tools/docsize.py on pages split into a folder of topic pages, and for the split subsystem pages.

Run: tools/py -I tools/tests/test_docsize.py
"""
import io
import os
import re
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import docsize  # noqa: E402
import whereis  # noqa: E402

DOCS = Path(__file__).resolve().parents[2] / "docs/subsystems"


def run(*args):
    out = io.StringIO()
    with mock.patch.object(sys, "argv", ["docsize.py", *map(str, args)]), redirect_stdout(out):
        code = docsize.main()
    return code, out.getvalue()


class Folders(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        (self.root / "foo").mkdir()
        (self.root / "foo.md").write_text("# Foo\n\n## Pages\n", encoding="utf-8")
        (self.root / "foo/b.md").write_text("# B\n\n## Second\n", encoding="utf-8")
        (self.root / "foo/a.md").write_text("# A\n\n```\n## not a heading\n```\n## First\n", encoding="utf-8")
        (self.root / "foo/note.txt").write_text("# no\n", encoding="utf-8")

    def test_a_folder_lists_the_sections_of_each_page(self):
        code, out = run(self.root / "foo")
        self.assertEqual(code, 0)
        self.assertEqual(re.findall(r"#+ (\w+)", out), ["A", "First", "B", "Second"])

    def test_a_split_page_names_its_topic_pages(self):
        out = run(self.root / "foo.md")[1]
        self.assertIn("## Pages", out)
        self.assertRegex(out, r"topic pages .*\n.*foo/a\.md .*\n.*foo/b\.md ")
        self.assertNotIn("First", out)
        self.assertNotIn("topic pages", run(self.root / "foo.md", self.root / "foo")[1])  # they are listed anyway
        self.assertNotIn("topic pages", run(self.root / "foo/a.md")[1])

    def test_a_folder_without_pages(self):
        (self.root / "empty").mkdir()
        self.assertEqual(run(self.root / "empty"), (1, "no .md files there\n"))


class SplitPages(unittest.TestCase):
    """Source comments cite "startup.md" and "ui-game.md" with a section name: the index must lead to it."""

    def test_the_index_names_every_topic_page(self):
        for name in ("startup", "ui-game"):
            index = (DOCS / f"{name}.md").read_text(encoding="utf-8")
            named = set(re.findall(rf"`{name}/([\w-]+\.md)`", index))
            self.assertEqual(named, {p.name for p in (DOCS / name).glob("*.md")}, name)

    def test_whereis_finds_the_section_on_its_page(self):
        for rva, page in ((r"0xe99694", "startup/classes-and-services.md"), (r"cTSWinProcFamilyTree", "ui-game/social-dialogs.md")):
            out = io.StringIO()
            with redirect_stdout(out):
                whereis.show_docs(re.compile(rf"\b{rva}\b"), 20)
            self.assertIn(f"docs/subsystems/{page}:", out.getvalue())


if __name__ == "__main__":
    unittest.main()
