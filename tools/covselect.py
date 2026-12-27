#!/usr/bin/env python3
"""Which tests/*.cpp does a difftest filter need? The file list of a selective build: of coverage
(tools/coverage_lines.py --selective, CMake's TS2_COV_TESTS in build-cov/), and of a filtered difftest or mutation run
(tools/difftest.ps1 -Selective, tools/mutate.py; TS2_SEL_TESTS in build-sel/).

Every registration is read from source: DIFF_TEST, and macros that expand to it (in the file or in a tests/ header it
includes, any depth, `##` pasting, list macros). Only `#if 0` is evaluated. A file that registers at run time
(difftest::Registrar) or through something unreadable is "dynamic": its names are unknown, so it is built whatever the
filter (the runner matches every part against names too). A selected file that reads the registry
(difftest::Registry, to rerun other files' tests) makes the filter unresolved: build everything. Besides the selected files the set holds those every subset needs: files that register no
test (shared definitions, such as vt_pairs.cpp) and files that add to a registry other files read (REGISTER_VT_PAIRS):
some 320 of 2,130 files on 2026-12-25, whatever the filter.

  tools/py -I tools/covselect.py --filter TS_ConfigDevice        # the files and the expected test names

A subset that doesn't link for want of a class's symbols (vt_pairs.cpp names vtables that only the class's own tests emit)
gets the tests/ files naming that class added and is built again (build_subset; difftest.ps1 has the same loop, a step at a
time through --sel-plan). They are remembered in the tree (.cov-support.json, .sel-support.json).

For difftest.ps1, each printing one JSON object ("ok", else "reason"):
  --sel-plan --filter F [--link-errors FILE]    write build-sel/.sel-selection.cmake for F; with the failed link's output,
                                                the files it asks for added (not ok when it asks for none)
  --sel-covers --filter F                       whether build-sel/'s runner, as last configured, holds what F needs
"""
import argparse
import json
import os
import re
import sys
from collections import namedtuple
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cppblocks  # noqa: E402

# names: the tests the file registers that can be read from source; dynamic: it may register others
TestFile = namedtuple("TestFile", "path stem names dynamic shared reader")
Selection = namedtuple("Selection", "files expected matched dynamic")

SEL_TREE = "build-sel"
SEL_SCRIPT, SEL_APPLIED = ".sel-selection.cmake", ".sel-applied.cmake"  # wanted, and last configured (tools/common.ps1)
SEL_SUPPORT, SEL_SCAN = ".sel-support.json", ".sel-scan.json"
KEEP_MOST = 200  # test files an earlier filter needed that build-sel/ keeps, so that going back and forth builds nothing
LINK_ROUNDS = 4  # builds of one subset, each with the files the last failed link asked for


class Unresolved(Exception):
    """The filter can't be turned into a file list: build everything."""


class NoMatch(Unresolved):
    """The filter, or a part of it, selects nothing readable from tests/ (a typo, a stem's prefix, a glob, or a name made
    at run time). `parts`: the ones that don't."""

    def __init__(self, message, parts=()):
        super().__init__(message)
        self.parts = list(parts)


DIRECTIVE = re.compile(r"^[ \t]*#(?:[^\n]*\\\r?\n)*[^\n]*", re.M)
INCLUDE = re.compile(r'[ \t]*#[ \t]*include[ \t]*"([^"]+)"')
DEFINE = re.compile(r"[ \t]*#[ \t]*define[ \t]+(\w+)(\(([^)]*)\))?(.*)", re.S)
CALL = re.compile(r"\b([A-Za-z_]\w*)\s*\(")
# vtpair::Registrar (vt_pairs.h) is another class
RUNTIME = re.compile(r"\bdifftest\s*::\s*Registrar\b")
COND = re.compile(r"[ \t]*#[ \t]*(if|ifdef|ifndef|elif|else|endif)\b(.*)", re.S)
WORD = re.compile(r"[A-Za-z_]\w*")
# a test that walks the registry depends on whichever files registered the tests it looks for
READER = re.compile(r"\bdifftest\s*::\s*Registry\b")
SHARED_REGISTRY = re.compile(r"\bREGISTER_VT_PAIRS\s*\(")


# comments and literals, in one pass so a quote inside one starts nothing (not the ' of a digit separator)
LEXEME = re.compile(r"""//[^\n]*|/\*.*?\*/|R"([^()\s\\]*)\(.*?\)\1"|"(?:\\.|[^"\\\n])*"|(?<![0-9A-Fa-f])'(?:\\.|[^'\\\n])+'""",
                    re.S)


def _strip_comments(text):
    return LEXEME.sub(lambda m: " " if m.group(0)[0] == "/" else m.group(0), text)


def _blank_literals(code):
    return LEXEME.sub('""', code)


class _Scanner:
    def __init__(self, root):
        self.root = Path(root)
        self.tests = self.root / "tests"
        self._parsed = {}
        self._includes = {}
        self._words = {}

    def _include(self, folder, value):
        """The tests/ header an #include names, or None (harness/ and src/ headers register no test)."""
        key = (folder, value)
        if key not in self._includes:
            self._includes[key] = None
            for base in (folder, self.tests):
                inc = Path(os.path.normpath(base / value))
                if self.tests in inc.parents and inc.is_file():
                    self._includes[key] = inc
                    break
        return self._includes[key]

    def _words_of(self, text):
        got = self._words.get(text)
        if got is None:
            got = self._words[text] = frozenset(WORD.findall(text))
        return got

    def parsed(self, path):
        """[(kind, value)] in file order: ("include", name), ("define", (name, params, body)), ("code", text)."""
        got = self._parsed.get(path)
        if got is None:
            raw = _strip_comments(path.read_text(encoding="utf-8", errors="replace"))
            got, at = [], 0
            off = 0  # conditional depth inside an `#if 0` block, which is the one condition read
            for m in DIRECTIVE.finditer(raw):
                if not off:
                    got.append(("code", _blank_literals(raw[at:m.start()])))
                at = m.end()
                line = re.sub(r"\\\r?\n", " ", m.group(0))
                word = COND.match(line)
                if off:
                    if word and word.group(1).startswith("if"):
                        off += 1
                    elif word and (word.group(1) == "endif" or off == 1):
                        off -= 1
                    continue
                if word and word.group(1) == "if" and word.group(2).strip() == "0":
                    off = 1
                    continue
                inc = INCLUDE.match(line)
                if inc:
                    got.append(("include", inc.group(1)))
                    continue
                d = DEFINE.match(line)
                if d:
                    params = None if d.group(2) is None else [p.strip() for p in d.group(3).split(",") if p.strip()]
                    got.append(("define", (d.group(1), params, d.group(4).strip())))
            got.append(("code", _blank_literals(raw[at:])))
            self._parsed[path] = got
        return got

    def scan(self, path):
        # registering: DIFF_TEST and the macros whose body leads to it; `later` the others, until one does
        state = {"macros": {}, "seen": set(), "names": [], "dynamic": False, "shared": False, "reader": False,
                 "registering": {"DIFF_TEST"}, "later": set()}
        self._file(path, state)
        return state

    def _file(self, path, state):
        state["seen"].add(path)
        for kind, value in self.parsed(path):
            if kind == "define":
                name, params, body = value
                if name != "DIFF_TEST":
                    self._define(name, params, body, state)
            elif kind == "include":
                inc = self._include(path.parent, value)
                if inc and inc not in state["seen"]:
                    self._file(inc, state)
            else:
                if RUNTIME.search(value):
                    state["dynamic"] = True
                if SHARED_REGISTRY.search(value):
                    state["shared"] = True
                if READER.search(value):
                    state["reader"] = True
                # a segment that names no registering macro can't register, also not through a list macro
                if not state["registering"].isdisjoint(self._words_of(value)):
                    self._expand(value, state, 0)

    def _define(self, name, params, body, state):
        state["macros"][name] = (params, body)
        state["later"].add(name)
        while True:
            found = {n for n in state["later"]
                     if not state["registering"].isdisjoint(self._words_of(state["macros"][n][1]))}
            if not found:
                return
            state["registering"] |= found
            state["later"] -= found
            # an object-like macro standing for a registration isn't followed
            if any(state["macros"][n][0] is None for n in found):
                state["dynamic"] = True

    def _expand(self, text, state, depth):
        macros = state["macros"]
        pos = 0
        while True:
            m = CALL.search(text, pos)
            if not m:
                return
            pos = m.end()
            name = m.group(1)
            if name != "DIFF_TEST" and (name not in macros or macros[name][0] is None):
                continue
            close = cppblocks._match(text, m.end() - 1, "(", ")")
            args = cppblocks.split_args(text[m.end():close])
            if name == "DIFF_TEST":
                test = re.sub(r"\s*##\s*", "", args[0]).strip()
                if re.fullmatch(r"\w+", test):
                    state["names"].append(test)
                else:
                    state["dynamic"] = True
                pos = close + 1
                continue
            params, body = macros[name]
            if name not in state["registering"] and state["registering"].isdisjoint(WORD.findall(" ".join(args))):
                continue
            if depth > 12:
                state["dynamic"] = True
                continue
            self._expand(_substitute(body, params, args), state, depth + 1)
            pos = close + 1


def _substitute(body, params, args):
    values = dict(zip(params, args))
    if params and params[-1].endswith("..."):
        rest = ", ".join(args[len(params) - 1:])
        values[params[-1][:-3] or "__VA_ARGS__"] = rest
    body = re.sub(r"(?<!#)#(?!#)\s*(\w+)", lambda m: '""' if m.group(1) in values else m.group(0), body)
    body = re.sub(r"[A-Za-z_]\w*", lambda m: values.get(m.group(0), m.group(0)), body)
    return re.sub(r"\s*##\s*", "", body)


def _stamp(path):
    try:
        s = os.stat(path)
    except OSError:
        return None
    return [s.st_size, s.st_mtime_ns]


def scan(root, cache=None):
    """A TestFile per tests/*.cpp (CMake's TEST_SOURCES glob: no subfolders). With `cache` (a JSON file), a file is
    read again only when it, a tests/ header it includes or the reader itself changed (size and time)."""
    scanner = _Scanner(Path(os.path.abspath(root)))
    reader = [_stamp(__file__), _stamp(cppblocks.__file__)]
    old, new = {}, {}
    if cache:
        try:
            data = json.loads(Path(cache).read_text(encoding="utf-8"))
            old = data["files"] if data["reader"] == reader else {}
        except (OSError, ValueError, KeyError, TypeError):
            pass
    out = []
    for path in sorted(scanner.tests.glob("*.cpp")):
        got = old.get(path.name)
        if not got or any(_stamp(p) != s for p, s in got["deps"].items()):
            state = scanner.scan(path)
            names = list(dict.fromkeys(state["names"]))
            shared = state["shared"] or (not names and not state["dynamic"])
            got = {"deps": {str(p): _stamp(p) for p in state["seen"]}, "names": names,
                   "dynamic": state["dynamic"], "shared": shared,
                   "reader": state["reader"]}
        new[path.name] = got
        out.append(TestFile(f"tests/{path.name}", path.stem, tuple(got["names"]), got["dynamic"], got["shared"], got["reader"]))
    if cache and new != old:
        Path(cache).parent.mkdir(parents=True, exist_ok=True)
        Path(cache).write_text(json.dumps({"reader": reader, "files": new}), encoding="utf-8")
    return out


def cmake_selection(files, sources=(), kind="COV"):
    """The initial-cache script (cmake -C) that hands a selection to CMakeLists.txt. `sources`: the measured src/*.cpp
    of a coverage build, the only ones compiled with /Z7 (empty: every file). kind: COV (build-cov/) or SEL (build-sel/)."""
    by = "coverage_lines.py --selective" if kind == "COV" else "difftest.ps1 -Selective"
    out = f'set(TS2_{kind}_TESTS "{";".join(files)}" CACHE STRING "{by}" FORCE)\n'
    if kind == "COV":  # always written: an empty list must replace the last run's in the cache
        out += f'set(TS2_COV_SOURCES "{";".join(sorted(set(sources)))}" CACHE STRING "{by}" FORCE)\n'
    return out


def selection_files(script):
    """The test files a selection script names, [] when there is none."""
    try:
        found = re.search(r'^set\(TS2_\w+_TESTS "([^"]*)"', Path(script).read_text(encoding="utf-8"), re.M)
    except OSError:
        return []
    return [f for f in found.group(1).split(";") if f] if found else []


def _parts(filt, root):
    """([part], name set): the runner's reading of --filter (harness/main.cpp)."""
    if filt.startswith("@"):
        try:
            lines = (Path(root) / filt[1:]).read_text(encoding="utf-8", errors="replace").splitlines()
        except OSError as e:
            raise NoMatch(f"can't read the test list {filt[1:]}: {e.strerror}") from None
        return [], {line.rstrip() for line in lines if line.rstrip()}
    return [p for p in filt.split(",") if p], set()


def _stem_of(part):
    return (part[:-4] if len(part) > 4 and part.endswith(".cpp") else part).lower()


def select(files, filt, root):
    """The Selection for a filter, or Unresolved when a part matches no readable test name or file stem (a typo, a
    glob, or a name made at run time)."""
    parts, named = _parts(filt, root)
    if not parts and not named:
        raise NoMatch(f"--filter {filt!r} names no test")
    expected, matched, seen = set(), set(), set()
    for f in files:
        for part in parts:
            by_stem = _stem_of(part) == f.stem.lower() and (f.names or f.dynamic)
            hits = [n for n in f.names if by_stem or part in n]
            if by_stem or hits:
                seen.add(part)
                matched.add(f.path)
                expected.update(hits)
        hits = [n for n in f.names if n in named]
        if hits:
            seen.update(hits)
            matched.add(f.path)
            expected.update(hits)
    unmatched = [p for p in parts if p not in seen] + sorted(named - seen)
    if unmatched:
        raise NoMatch(f"no test name or file stem readable from tests/ matches {', '.join(map(repr, unmatched[:5]))}"
                      + (f" (+{len(unmatched) - 5})" if len(unmatched) > 5 else ""), unmatched)
    dynamic = [f.path for f in files if f.dynamic]
    chosen = matched | set(dynamic) | {f.path for f in files if f.shared}
    readers = sorted(f.path for f in files if f.reader and f.path in chosen)
    if readers:
        raise Unresolved(f"{', '.join(readers[:3])} reads the test registry: other files' tests may be needed")
    return Selection(sorted(chosen), expected, sorted(matched), dynamic)


# A link's unresolved symbol: link.exe's codes, lld-link's words (difftest.exe's Release link, CMakeLists.txt)
LLD_UNDEFINED = re.compile(r"\berror: undefined symbol: (.+)$")
MISSING_SYMBOL = re.compile(r"\bLNK(?:2001|2019)\b|" + LLD_UNDEFINED.pattern)
# the class the symbol belongs to: vt_pairs.cpp's ts2_<class>[_<face>]_vftable, or a decorated name
MISSING_CLASS = (re.compile(r"\b_?ts2_([A-Za-z0-9]+)(?:_\w+?)?_vftable\b"), re.compile(r"\?\?_[0-9A-Z](\w+)@"),
                 re.compile(r"\?\??\w+@(\w+)@@"))
# ...or, from lld-link, an undecorated one: `public: void __thiscall cFoo::Bar(int)`, `const cFoo::`vftable'`
LLD_CLASS = re.compile(r"([A-Za-z_]\w*)(?:<[^()]*>)?::(?:~?[A-Za-z_]\w*|operator[^(]*|`[^']*')\s*(?:\(|\{|$)")


def support_files(errors, files, root):
    """The tests/ files (of those registering tests) that name a class the link missed."""
    classes = set()
    for line in errors.splitlines():
        if not MISSING_SYMBOL.search(line):
            continue
        symbol = line.split(" referenced in function ", 1)[0]  # not vt_pairs.cpp's namespace, which 393 files name
        classes.update(name for rx in MISSING_CLASS for name in rx.findall(symbol))
        lld = LLD_UNDEFINED.search(line)
        named = LLD_CLASS.search(lld.group(1).strip()) if lld else None
        if named:
            classes.add(named.group(1))
    if not classes:
        return []
    word = re.compile(r"\b(?:" + "|".join(map(re.escape, sorted(classes))) + r")\b")
    return [f.path for f in files if (f.names or f.dynamic)
            and word.search((Path(root) / f.path).read_text(encoding="utf-8", errors="replace"))]


SYMBOL_NAME = re.compile(r"([A-Za-z_]\w*)\s*\(")


def whole_runner_may_link(errors, files, selected, root):
    """Whether a runner of every test file could have the symbols this subset's link missed. Not when one of them is an
    ordinary function and no other test file names it (with its class): ts2core and the hook tables are whole in a subset
    too, so the function is missing everywhere (a method declared and not written yet) and building the rest is wasted. A
    vtable can come from a file that only names a derived class, so it is never ruled out."""
    others = None
    for line in errors.splitlines():
        found = MISSING_SYMBOL.search(line)
        if not found:
            continue
        lld = LLD_UNDEFINED.search(line)
        quoted = re.search(r'unresolved external symbol "([^"]*)"', line)
        symbol = lld.group(1) if lld else quoted.group(1) if quoted else ""
        name, owner = SYMBOL_NAME.search(symbol), LLD_CLASS.search(symbol)
        if not name or "`" in symbol or "vftable" in symbol:
            continue
        words = {name.group(1), *([owner.group(1)] if owner else [])}
        if others is None:
            others = [frozenset(WORD.findall((Path(root) / f.path).read_text(encoding="utf-8", errors="replace")))
                      for f in files if f.path not in set(selected)]
        if not any(words <= text for text in others):
            return False
    return True


def _load_support(path, files):
    try:
        support = set(json.loads(Path(path).read_text(encoding="utf-8")))
    except (OSError, ValueError, TypeError):
        support = set()
    return support & {f.path for f in files}


def _write_script(path, text):
    path.parent.mkdir(exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")


def build_subset(root, files, wanted, remembered, script, build):
    """Build a tree from a selection, adding the files a failed link asks for. `wanted`: the selection script's path;
    `remembered`: the support files' JSON; script(support): the script's text and the files it names; build(): the error
    lines, or a false value. None when it built, else the last error lines (text)."""
    support = _load_support(remembered, files)
    errors = ""
    for _ in range(LINK_ROUNDS):
        text, selected = script(support)
        _write_script(wanted, text)
        errors = build()
        if not errors:
            return None
        errors = errors if isinstance(errors, str) else "\n".join(errors)
        more = set(support_files(errors, files, root)) - set(selected)
        if not more:
            break
        print(f"selective: the link needs {len(more)} more test file(s): {', '.join(sorted(more)[:4])}", flush=True)
        support |= more
        remembered.write_text(json.dumps(sorted(support)), encoding="utf-8")
    return errors


def with_applied(chosen, applied, files):
    """The files to configure build-sel/ with: `chosen`, and what it was last built from while that is little, as an extra
    test file only links more. A subset of the last selection leaves the tree as it is."""
    kept = set(applied) & {f.path for f in files}
    chosen = set(chosen)
    return sorted(chosen | kept if len(kept - chosen) <= KEEP_MOST else chosen)


def select_filters(files, filters, root):
    """One Selection for several filters (a mutation run's), or Unresolved."""
    got = [select(files, filt, root) for filt in filters]
    return Selection(*(sorted(set().union(*(s[i] for s in got))) if i != 1 else set().union(*(s[i] for s in got))
                       for i in range(4)))


def sel_script(tree, files, chosen):
    """script() for build_subset: build-sel/'s selection of `chosen` and the support files."""
    def script(support):
        selected = with_applied(set(chosen) | support, selection_files(tree / SEL_APPLIED), files)
        return cmake_selection(selected, kind="SEL"), selected
    return script


def sel_plan(root, filt, link_errors=None):
    """--sel-plan: one step of build_subset for tools/difftest.ps1, which builds between the steps."""
    root = Path(root)
    tree = root / SEL_TREE
    files = scan(root, cache=tree / SEL_SCAN)
    sel = select(files, filt, root)
    support, more = _load_support(tree / SEL_SUPPORT, files), set()
    if link_errors is not None:
        more = set(support_files(link_errors, files, root)) - set(selection_files(tree / SEL_SCRIPT))
        if not more:
            may = whole_runner_may_link(link_errors, files, selection_files(tree / SEL_SCRIPT), root)
            return {"ok": False, "whole": may, "reason": "the subset doesn't link" if may else
                    "the link misses a function that no test file outside the subset names: the whole runner wouldn't link either"}
        support |= more
        (tree / SEL_SUPPORT).write_text(json.dumps(sorted(support)), encoding="utf-8")
    text, selected = sel_script(tree, files, sel.files)(support)
    _write_script(tree / SEL_SCRIPT, text)
    return {"ok": True, "script": str(tree / SEL_SCRIPT), "files": len(selected), "of": len(files),
            "matched": len(sel.matched), "added": sorted(more), "expected": sorted(sel.expected)}


def sel_covers(root, filt):
    """--sel-covers: whether build-sel/'s runner has every test file that `filt` needs."""
    root = Path(root)
    sel = select(scan(root, cache=root / SEL_TREE / SEL_SCAN), filt, root)
    missing = sorted(set(sel.files) - set(selection_files(root / SEL_TREE / SEL_APPLIED)))
    if missing:
        return {"ok": False, "reason": f"build-sel's runner lacks {len(missing)} test file(s) of the filter: "
                                       + ", ".join(missing[:3])}
    return {"ok": True, "expected": sorted(sel.expected)}


def current_runner(root):
    """The difftest.exe the results in build/ come from: build/Release's, or build-sel/'s when that is newer or the only
    one (a lane's filtered runs, tools/difftest.ps1). build/Release's path when there is neither."""
    full, partial = Path(root) / "build/Release/difftest.exe", Path(root) / SEL_TREE / "Release/difftest.exe"
    if partial.is_file() and (not full.is_file() or partial.stat().st_mtime > full.stat().st_mtime):
        return partial
    return full


def is_selective(runner):
    return Path(runner).parent.parent.name == SEL_TREE


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--filter", required=True)
    ap.add_argument("--sel-plan", action="store_true", help="for tools/difftest.ps1 (above)")
    ap.add_argument("--link-errors", help="with --sel-plan: a file with the failed build's error lines")
    ap.add_argument("--sel-covers", action="store_true", help="for tools/difftest.ps1 (above)")
    args = ap.parse_args(argv)
    root = Path(__file__).resolve().parents[1]
    if args.sel_plan or args.sel_covers:
        try:
            errors = Path(args.link_errors).read_text(encoding="utf-8-sig", errors="replace") if args.link_errors else None
            out = sel_covers(root, args.filter) if args.sel_covers else sel_plan(root, args.filter, errors)
        except (Unresolved, OSError) as e:
            out = {"ok": False, "reason": str(e)}
        print(json.dumps(out))
        return 0
    try:
        sel = select(scan(root), args.filter, root)
    except Unresolved as e:
        print(f"covselect: {e}")
        return 1
    print(f"{len(sel.files)} file(s) to build, {len(sel.matched)} with a selected test, "
          f"{len(sel.expected)} expected test(s)")
    for f in sel.matched:
        print(f"  {f}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
