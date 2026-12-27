#!/usr/bin/env python3
"""-Filter expansion shared by tools/difftest.ps1 and tools/bt.py: globs and file-stem prefixes become the tests/ file
stems (and DIFF_TEST names) they stand for, so the runner (which matches a test-name substring or an exact file stem)
gets parts it can match. Lane 261202j: `-Filter gz_gimex` matched nothing and exited 3.

  tools/py -I tools/testfilter.py "gz_gimex*,RZLock"
  tools/py -I tools/testfilter.py --root <checkout> "sg_resource"

JSON: filter, groups, unmatched, notes, siblings, estimated test_count and file_count, and suggestions for misses.
`siblings`: a line per part that is a whole stem while `<stem>_*` files exist that the filter leaves out (the part still
selects its own file only).

A comma part
  - with `*` or `?` is a glob: the stems of tests/**/*.cpp it matches (any case, `.cpp` optional), then the DIFF_TEST
    names it matches (case-sensitive) not registered in one of those files; a glob that matches nothing is "unmatched";
  - without, that is not an exact stem and no DIFF_TEST name contains, but that some stems start with (any case), is a
    prefix (difftest.ps1 only; bt.py leaves it to difftest.ps1): the part stays (a macro-built name may still contain
    it) and the stems follow it, with a note;
  - otherwise passes through (a test-name substring or a file stem), and so does an @file.
Each part is a group: the post-run check in difftest.ps1 counts a group as matched when any member selected a test.
"""
import argparse
import difflib
import fnmatch
import json
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GLOB_CHARS = re.compile(r"[*?]")
DIFF_TEST_NAME = re.compile(r"^\s*DIFF_TEST\(\s*(\w+)", re.M)


_INDEXES = {}  # absolute root -> test_index's result


def clear_index_cache(root=None):
    """Forget test_index's reading of tests/ (of `root` only, when given): needed once tests/ changes within a process.
    evidence.Tree does it for its checkout."""
    if root is None:
        _INDEXES.clear()
    else:
        _INDEXES.pop(os.path.normcase(os.path.abspath(root)), None)


def test_index(root=None):
    """({lower-case stem: stem} of tests/**/*.cpp, {DIFF_TEST name: the stem of the file registering it}). tests/ is
    read once per process and root (clear_index_cache)."""
    key = os.path.normcase(os.path.abspath(root or ROOT))
    if key not in _INDEXES:
        _INDEXES[key] = _read_test_index(key)
    stems, names = _INDEXES[key]
    return dict(stems), dict(names)


def _read_test_index(root):
    stems, names = {}, {}
    for f in sorted(Path(root, "tests").rglob("*.cpp")):
        stems.setdefault(f.stem.lower(), f.stem)
        try:
            text = f.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        for name in DIFF_TEST_NAME.findall(text):
            names.setdefault(name, f.stem)
    return stems, names


def expand_glob(part, stems, names):
    """The stems (any case) then the DIFF_TEST names (case-sensitive, not in those stems' files) glob `part` matches."""
    pattern = part[:-4] if part.lower().endswith(".cpp") else part
    hit = [stem for low, stem in stems.items() if fnmatch.fnmatchcase(low, pattern.lower())]
    return hit + [n for n, stem in names.items() if fnmatch.fnmatchcase(n, pattern) and stem not in hit]


def expand_groups(text, stems, names, prefixes=True):
    """[{"part", "kind" (glob / prefix / plain), "members"}] for each comma part of -Filter `text` (repeats dropped,
    order kept); an @file is one plain group."""
    if text.startswith("@"):
        return [{"part": text, "kind": "plain", "members": [text]}]
    groups, seen = [], set()
    for part in (p.strip() for p in text.split(",")):
        if not part or part in seen:
            continue
        seen.add(part)
        if GLOB_CHARS.search(part):
            groups.append({"part": part, "kind": "glob", "members": expand_glob(part, stems, names)})
            continue
        low = part[:-4].lower() if part.lower().endswith(".cpp") else part.lower()
        if prefixes and low not in stems and not any(part in n for n in names):
            hit = [stem for s, stem in stems.items() if s.startswith(low)]
            if hit:
                groups.append({"part": part, "kind": "prefix", "members": [part] + hit})
                continue
        groups.append({"part": part, "kind": "plain", "members": [part]})
    return groups


def suggest(part, stems, names):
    pattern = part.lower().removesuffix(".cpp")
    if GLOB_CHARS.search(part):
        return [name for name in names if fnmatch.fnmatchcase(name.lower(), pattern)][:3]
    matches = []
    for name in names:
        start = name.lower().find(pattern)
        if start >= 0:
            matches.append(name[start:start + len(pattern)])
    matches.extend(stem for low, stem in stems.items() if pattern in low)
    if matches:
        return list(dict.fromkeys(matches))[:3]
    return [stems[key] for key in difflib.get_close_matches(pattern, stems, cutoff=0.75)]


SIBLINGS_SHOWN = 6


def sibling_notes(groups, stems, names, matched):
    """What a caller who meant a family of files should know: per plain part that is an exact stem, the `<stem>_*` files
    with a test the filter leaves out (`matched`: the test names it selects)."""
    asked = {m.removesuffix(".cpp").lower() for g in groups for m in g["members"]}
    left = {stem for name, stem in names.items() if name not in matched}
    out = []
    for g in groups:
        low = g["part"].lower().removesuffix(".cpp")
        if g["kind"] != "plain" or low not in stems:
            continue
        skipped = [stem for s, stem in stems.items() if s.startswith(low + "_") and s not in asked and stem in left]
        if skipped:
            more = f" (+{len(skipped) - SIBLINGS_SHOWN} more)" if len(skipped) > SIBLINGS_SHOWN else ""
            out.append(f"-Filter {g['part']} is that file alone; {len(skipped)} other file(s) begin with it: "
                       f"{', '.join(skipped[:SIBLINGS_SHOWN])}{more}. All of them: -Filter {stems[low]}*")
    return out


def expansion(text, root=None, prefixes=True):
    """The JSON object the command prints: the runner's filter text, the groups, the glob parts that matched nothing,
    expansion notes, advisory counts from literal registrations, and hints for misses."""
    stems, names = test_index(root)
    groups = expand_groups(text, stems, names, prefixes=prefixes)
    flat = list(dict.fromkeys(member for group in groups for member in group["members"]))
    matched, files, suggestions = set(), set(), []
    if not text.startswith("@"):
        for group in groups:
            members = group["members"]
            selected = {member.removesuffix(".cpp").lower() for member in members} & stems.keys()
            hits = {name for name, stem in names.items()
                    if stem.lower() in selected or any(member in name for member in members)}
            matched.update(hits)
            files.update(names[name].lower() for name in hits)
            if not selected and not hits:
                options = suggest(group["part"], stems, names)
                if options:
                    suggestions.append(f"-Filter {group['part']}: try " + " or ".join(options))
    notes = [f"-Filter {g['part']}: {g['kind']} of {len(g['members']) - (g['kind'] == 'prefix')} tests/ file stem(s)"
             f" or test name(s)" for g in groups if g["kind"] != "plain" and g["members"]]
    return {"filter": ",".join(flat), "groups": groups,
            "test_count": len(matched), "file_count": len(files), "suggestions": suggestions,
            "siblings": sibling_notes(groups, stems, names, matched),
            "unmatched": [g["part"] for g in groups if g["kind"] == "glob" and not g["members"]], "notes": notes}


def changed_stems(root=None, base="main"):
    """Tests affected by this checkout's changes vs `base` (committed, staged, and unstaged):
    every changed tests/**/*.cpp stem, plus any tests/**/*.cpp that #includes a changed src/ header or mentions
    an RVA added/changed in db/status/*.jsonl."""
    r = Path(root or ROOT)
    changed = set()
    for args in (["diff", "--name-only", f"{base}...HEAD"], ["diff", "--name-only"], ["diff", "--name-only", "--cached"],
                 ["ls-files", "--others", "--exclude-standard"]):
        res = subprocess.run(["git", "-C", str(r), *args], capture_output=True, text=True)
        if res.returncode == 0:
            changed.update(p.strip().replace("\\", "/") for p in res.stdout.splitlines() if p.strip())
    stems = set()
    headers = set()
    cpps = set()
    rvas = set()
    for p in changed:
        if p.startswith("tests/") and p.endswith(".cpp") and (r / p).is_file():
            try:
                if DIFF_TEST_NAME.search((r / p).read_text(encoding="utf-8", errors="ignore")):
                    stems.add(Path(p).stem)
            except OSError:
                pass
        elif p.startswith("src/") and p.endswith((".h", ".hpp", ".inl")):
            headers.add(p[4:])
        elif p.startswith("src/") and p.endswith(".cpp"):
            cpps.add(p)
        elif p.startswith("db/status/") and p.endswith(".jsonl"):
            d = subprocess.run(["git", "-C", str(r), "diff", "-U0", f"{base}...HEAD", "--", p],
                               capture_output=True, text=True).stdout
            d += subprocess.run(["git", "-C", str(r), "diff", "-U0", "--", p],
                                capture_output=True, text=True).stdout
            for line in d.splitlines():
                if line.startswith("+") and not line.startswith("+++"):
                    for m in re.finditer(r'"rva"\s*:\s*"(0x[0-9a-fA-F]+)"', line):
                        rvas.add(m.group(1).lower())
    # Map changed .cpp files to tests recorded in db/status/*.jsonl (catches .cpp-only edits, lane 261208f feedback).
    if cpps and (r / "db/status").is_dir():
        for sf in sorted((r / "db/status").glob("*.jsonl")):
            try:
                text = sf.read_text(encoding="utf-8", errors="ignore")
            except OSError:
                continue
            if not any(c in text for c in cpps):
                continue
            for line in text.splitlines():
                if not line.strip():
                    continue
                try:
                    row = json.loads(line)
                except ValueError:
                    continue
                src_f = (row.get("src") or "").split(":")[0].replace("\\", "/")
                test_f = (row.get("test") or "").replace("\\", "/")
                if src_f in cpps and test_f.startswith("tests/") and test_f.endswith(".cpp") and (r / test_f).is_file():
                    stems.add(Path(test_f).stem)
    if headers or rvas:
        # Also include tests/*.h fixture headers that transitively #include a changed src/ header (or another changed
        # tests/*.h), so a layout/class change picks up every test sharing that fixture (lane 261208e feedback).
        test_headers = {p[6:] for p in changed if p.startswith("tests/") and p.endswith((".h", ".hpp", ".inl"))}
        if headers or test_headers:
            h_files = list((r / "tests").rglob("*.h")) + list((r / "tests").rglob("*.hpp"))
            h_texts = {}
            for hf in h_files:
                try:
                    h_texts[hf.relative_to(r / "tests").as_posix()] = hf.read_text(encoding="utf-8", errors="ignore")
                except OSError:
                    pass
            frontier_src = [re.compile(r'#\s*include\s*"(?:\.\./)*' + re.escape(h) + r'"') for h in headers]
            changed_loop = True
            while changed_loop:
                changed_loop = False
                th_pats = [re.compile(r'#\s*include\s*"(?:\.\./)*' + re.escape(th) + r'"') for th in test_headers]
                for rel, txt in h_texts.items():
                    if rel in test_headers:
                        continue
                    if any(p.search(txt) for p in frontier_src) or any(p.search(txt) for p in th_pats):
                        test_headers.add(rel)
                        changed_loop = True
        inc_pats = ([re.compile(r'#\s*include\s*"(?:\.\./)*' + re.escape(h) + r'"') for h in headers]
                    + [re.compile(r'#\s*include\s*"(?:\.\./)*' + re.escape(th) + r'"') for th in test_headers])
        for f in sorted((r / "tests").rglob("*.cpp")):
            if f.stem in stems:
                continue
            try:
                text = f.read_text(encoding="utf-8", errors="ignore")
            except OSError:
                continue
            if not DIFF_TEST_NAME.search(text):
                continue
            low = text.lower()
            if any(p.search(text) for p in inc_pats) or any(rva in low for rva in rvas):
                stems.add(f.stem)
    return sorted(stems)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("filter", nargs="?", help="the -Filter text (a comma list)")
    ap.add_argument("--root", help="the checkout whose tests/ to read (default: this one)")
    ap.add_argument("--no-prefix", action="store_true", help="expand globs only")
    ap.add_argument("--changed", action="store_true", help="print a comma-separated filter of tests affected by branch changes")
    ap.add_argument("--base", default="main", help="base ref for --changed (default: main)")
    args = ap.parse_args(argv)
    if args.changed:
        print(",".join(changed_stems(args.root, args.base)))
        return 0
    if not args.filter:
        ap.error("filter is required unless --changed is given")
    print(json.dumps(expansion(args.filter, args.root, not args.no_prefix)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
