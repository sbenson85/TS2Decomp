"""Section sizes of markdown docs: one line per heading with its line number and size.

Usage: tools/py -I tools/docsize.py docs/lane/test.md [more.md or folder ...] [--level N] [--min KB]
  a folder    every .md below it (docs/subsystems/startup: the topic pages of docs/subsystems/startup.md). A page that
              has such a folder lists its topic pages and their sizes at the end
  --level N   only headings at depth <= N (default 3); a section's size includes its subsections
  --min KB    hide sections smaller than this (default 0)
Prints the file's total first. Use it to read a large page by section (Read with offset/limit)
instead of whole.
"""
import argparse
import re
import sys
from pathlib import Path

HEAD = re.compile(r"^(#{1,6})\s+(.*)")


def sections(path):
    with open(path, encoding="utf-8") as f:
        lines = f.read().split("\n")
    heads = []
    fence = False
    for i, line in enumerate(lines):
        if line.startswith("```"):
            fence = not fence
            continue
        m = None if fence else HEAD.match(line)
        if m:
            heads.append((i, len(m.group(1)), m.group(2).strip()))
    sizes = [len(l.encode("utf-8")) + 1 for l in lines]
    out = []
    for k, (i, lvl, title) in enumerate(heads):
        end = len(lines)
        for j, l2, _ in heads[k + 1:]:
            if l2 <= lvl:
                end = j
                break
        out.append((i + 1, lvl, title, sum(sizes[i:end]), end - i))
    return sum(sizes), out


def pages(args):
    """The files to print: each file given, and every .md below each folder given."""
    out = []
    for arg in map(Path, args):
        out += sorted(arg.rglob("*.md")) if arg.is_dir() else [arg]
    return [p.as_posix() for p in out]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("files", nargs="+")
    ap.add_argument("--level", type=int, default=3)
    ap.add_argument("--min", type=float, default=0.0)
    a = ap.parse_args()
    files = pages(a.files)
    if not files:
        print("no .md files there")
        return 1
    for p in files:
        total, secs = sections(p)
        print(f"{p}: {total / 1024:.1f} KB")
        for line, lvl, title, size, n in secs:
            if lvl <= a.level and size / 1024 >= a.min:
                print(f"  {line:>6} {'  ' * (lvl - 1)}{'#' * lvl} {title[:90]}  ({size / 1024:.1f} KB, {n} lines)")
        topics = [t for t in pages([Path(p).with_suffix("")]) if Path(t).is_file()]
        if topics and not any(t in files for t in topics):
            print("  topic pages (docsize.py on one, or on their folder, lists the sections):")
            for t in topics:
                print(f"         {t}  ({sections(t)[0] / 1024:.1f} KB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
