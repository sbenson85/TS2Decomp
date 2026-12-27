"""Which difftests a --filter selects, and whether any of them can reach the code a mutant edits (static: reads tests/
and db/status/, no build).

    tools/py -I tools/testselect.py --filter RZString --file src/rz/cRZString.cpp [--function cRZString::Strlen]
    tools/py -I tools/testselect.py --filter RZString --mutants mutants.json

What counts as naming an RVA: an executable reference only (a hex literal, suffixed or not, or a constant naming one)
-- never a comment or a string, and never a statement that stands the RVA in on both sides (tools/guard_patches.py's
rule: `shape::StandIn`, `.Both(`), which proves the file's tests run the stand-in there, not the function. A file that
stands an RVA in reaches it only through a DIFF_TEST registered for it or a statement that names it otherwise.
`// testselect: src/x/Foo.cpp` lines declare reach that static scanning can't follow (virtual calls, factories).

The selection mirrors harness/main.cpp: a comma-separated filter selects a test when a part is a substring of its name
(case-sensitive) or equals the stem of the file that registered it (case-insensitive, `.cpp` optional); `@file` names
tests one per line. Tests come from `DIFF_TEST(Name, rva)` in tests/ (.cpp and .h); a file that registers tests at run
time (`difftest::Registrar` with a built name: com_directors.cpp) is one "dynamic" entry: its file stem selects it, a
name part only "may" (matched against the name-shaped string literals in the file).

What a mutant edits (its target): the src file, and the function around the edit (tools/cppblocks.py) when a status
entry with that src file (or one of the same stem: src/x/Foo.h pairs with src/x/Foo.cpp and Foo.size.cpp) is named
after it (`ns::cFoo::Bar (slot 3 ...)` matches `cFoo::Bar`).
  - The function has status entries: a selected test must test one of their RVAs: its DIFF_TEST rva, an executable
    reference in its block, or one in its file outside every DIFF_TEST block (a shared table or helper); or it is in
    the entry's own test file when that file's code never names the RVAs (it reaches them through our vtable or a
    caller) and doesn't stand them in. Lane KY's coordinator mutants in cShaderCommand::EndBlock "survived" under --filter MaterialCommands:
    those tests live in the same test file but never call EndBlock.
  - Otherwise (a helper with no entry of its own, a header, an edit outside any function), a selected test must live
    in a test file a status entry pairs with the src file (its `test`, or a tests/ header that file includes), or have
    the RVA of such an entry.
  - A split-TU helper .cpp (src/sg/cFooTail.cpp holding part of cFoo, with no status entry of its own) is paired, when
    nothing else pairs it, with the entries of its companion header: src/sg/cFoo.h, the one it includes from its own
    folder whose stem is a prefix of its own at a CamelCase boundary, or the same stem when that header exists. Those
    entries are the ones whose src stem is the header's or extends it at such a boundary, in the same folder. The
    output says `split-TU via header cFoo.h`. A file with no such header, or a header no entry's src matches, stays
    unpaired, as does a file in another folder.
  - A redirect table (src/hook/tables/<Library>Redirect.cpp: a third-party library's entries sent to our build of it) has
    no status entries, as its functions are library code (docs/verification.md). Its hook rows stand in for them: a selected
    test must live in a file with a DIFF_TEST registered for one of their RVAs, or declare the table.
`--filter auto` takes the entries' own test files and direct registrations first, other reaching files only without them.
tools/mutate.py runs this before building and refuses (exit 2) when the filter selects nothing or a target is reached
by nothing; --force-filter overrides (loudly).
"""
import argparse
import bisect
import functools
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cppblocks  # noqa: E402
import cppscan  # noqa: E402
import guard_patches  # noqa: E402
import tsdb  # noqa: E402

INCLUDE_RE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*"([^"]+)"', re.M)
NAME_LITERAL_RE = re.compile(r'"([A-Z][A-Za-z0-9]*_\w*)"')
SUFFIX = r"(?:[uU](?:ll|LL|[lL])?|(?:ll|LL|[lL])[uU]?)?"  # 0x1000, 0x1000u, 0x1000UL, 0x1000ull
HEX_RE = re.compile(r"\b0[xX]([0-9a-fA-F]{4,8})" + SUFFIX + r"\b")
CONST_RE = re.compile(r"\b([A-Za-z_]\w*)\s*(?:=|\{)\s*0[xX]([0-9a-fA-F]+)" + SUFFIX + r"\b")
WORD_RE = re.compile(r"\b[A-Za-z_]\w*\b")  # the words of a block, to find the constants it uses
REDIRECT_TABLE = re.compile(r"src/hook/tables/\w+Redirect\.cpp")
HOOK_ROW = re.compile(r'\{\s*"[^"\n]*",\s*(0x[0-9a-fA-F]+)\s*,')
DECLARED_RE = re.compile(r"^[ \t]*//[ \t]*testselect[ \t]*:[ \t]*(.+)$", re.M)


def _declared_units(raw):
    """Source units explicitly declared in `// testselect: src/x/Foo.cpp, ...` comments (for virtual/factory-reached
    tests that static RVA scanning cannot follow)."""
    units = set()
    for m in DECLARED_RE.finditer(raw):
        for item in re.split(r"[,;\s]+", m.group(1).strip()):
            item = item.strip()
            if item and "/" in item:
                units.add(unit_of(item))
    return units


def _posix(p):
    return str(p).replace("\\", "/")


def unit_of(path):
    """A source file's unit: folder + stem before the first dot (src/x/Foo.size.cpp -> src/x/Foo)."""
    p = Path(_posix(path))
    return f"{_posix(p.parent)}/{p.name.split('.')[0]}"


def _hexes(text):
    return {hex(int(h, 16)) for h in HEX_RE.findall(text)}


def _code(text):
    """`text` with comments, strings and character literals blanked (offsets kept)."""
    return cppscan.strip_comments(text, char_literals=True)


def _stand_in_check(code):
    """at -> whether the statement around `code[at]` stands a function in on both sides (our copy and the image's)."""
    marks = ([m.start() for m in guard_patches.BOTH_SIDES.finditer(code)]
             if "StandIn" in code or "Both" in code else [])  # the pattern is slow to scan for

    def stands(at):
        i = bisect.bisect_left(marks, at - guard_patches.STATEMENT_CHARS)
        if i == len(marks):  # most files stand nothing in, most offsets are far from one that does
            return False
        stop = code.find(";", at)
        return ((stop < 0 or marks[i] < stop)
                and bool(guard_patches.BOTH_SIDES.search(guard_patches.statement(code, at))))
    return stands


def _consts_of(code):
    """{name: rva hex} of the constants `code` defines. A StandIn object is not one: `StandIn s{0x1000, ...}` would
    otherwise make every later use of the word `s` a reference to the function it replaces."""
    out = {}
    stands = _stand_in_check(code)
    for c in CONST_RE.finditer(code):
        if not stands(c.start()):
            out.setdefault(c.group(1), hex(int(c.group(2), 16)))
    return out


def _references(code, consts):
    """[(offset, rva hex, stood in there)] for every hex literal and constant use in `code` (not a constant's own
    definition, whose literal is already listed)."""
    found = [(m.start(), hex(int(m.group(1), 16))) for m in HEX_RE.finditer(code)]
    if consts:
        names = re.compile(r"\b(?:" + "|".join(sorted(consts, key=len, reverse=True)) + r")\b")
        found += [(m.start(), consts[m.group()]) for m in names.finditer(code) if not CONST_RE.match(code, m.start())]
    stands = _stand_in_check(code)
    return [(at, v, stands(at)) for at, v in found]


def read_tests(root=None):
    root = Path(root or tsdb.ROOT)
    texts = {}
    for p in sorted((root / "tests").rglob("*")):
        if p.suffix in (".cpp", ".h") and p.is_file():
            texts[_posix(p.relative_to(root))] = p.read_text(encoding="utf-8", errors="replace")
    return texts


def _rva_of(blk, consts):
    arg = _code(blk.rva).strip()
    if re.fullmatch(r"0[xX][0-9a-fA-F]+" + SUFFIX, arg):
        return hex(int(re.match(r"0[xX][0-9a-fA-F]+", arg).group(), 16))
    return consts.get(arg) if re.fullmatch(r"[A-Za-z_]\w*", arg) else None


def _registers_at_run_time(raw, blanked):
    return bool(re.search(r"\bRegistrar\s*\(", blanked)) and "define DIFF_TEST" not in raw


def _literals(raw):
    return sorted(set(NAME_LITERAL_RE.findall(cppscan.strip_comments(raw, keep_strings=True))))


def registrations(root=None, texts=None):
    """scan_tests' [{name, file, rva, dynamic, literals}] without the reach sets (and much faster): what select() and
    the registration cross-check of review_packet need."""
    texts = read_tests(root) if texts is None else texts
    consts, out = {}, []
    for rel, raw in sorted(texts.items()):
        headers = [_posix(Path(rel).parent / inc) for inc in INCLUDE_RE.findall(raw)]
        defs = "\n".join(texts[h] for h in headers if "DIFF_TEST" in texts.get(h, ""))
        if "DIFF_TEST" not in raw and "Registrar" not in raw and not defs:
            continue
        seen = {}
        for name in [rel, *(h for h in headers if h in texts)]:
            if name not in consts:
                consts[name] = _consts_of(_code(texts[name]))
            for key, value in consts[name].items():
                seen.setdefault(key, value)
        for blk in cppblocks.test_blocks(raw, defs):
            out.append({"name": blk.name, "file": rel, "rva": _rva_of(blk, seen), "dynamic": False, "literals": []})
        if _registers_at_run_time(raw, cppblocks.blank(raw)):
            out.append({"name": None, "file": rel, "rva": None, "dynamic": True, "literals": _literals(raw)})
    return out


def scan_tests(root=None, texts=None):
    """Every test registered in tests/: [{name, file, rva (hex str or None), dynamic, literals, ...}]. `texts`
    ({rel path: text}) replaces reading tests/ (tests of this tool). Its RVA sets, all hex strings:
      code       executable references in its block, without those in (or of functions it stands in by) its stand-ins
      code_free  executable references outside every DIFF_TEST block, without any the file or an included header
                 stands in
      stood      RVAs the file or an included header stands in on both sides
      comment    RVAs the file names only in comments or strings (for messages: they don't reach anything)
      mentions, free  the same two places as code and code_free with comments, strings and stand-ins counted: every
                 RVA the text names, for drafting (tools/statusrecord.py), never for reach
    """
    texts = read_tests(root) if texts is None else texts
    codes, own_consts, stood_of, included = {}, {}, {}, {}

    def code_of(rel):
        if rel not in codes:
            codes[rel] = _code(texts.get(rel, ""))
        return codes[rel]

    def consts_of(rel):
        """The constants `rel` sees: its own, else those of a tests/ header it includes."""
        for r in [rel, *includes(rel)]:
            if r not in own_consts:
                own_consts[r] = _consts_of(code_of(r))
        out = dict(own_consts[rel])
        for inc in includes(rel):
            for name, v in own_consts[inc].items():
                out.setdefault(name, v)
        return out

    def includes(rel):
        if rel not in included:
            included[rel] = [h for h in (_posix(Path(rel).parent / inc) for inc in INCLUDE_RE.findall(texts.get(rel, "")))
                             if h in texts]
        return included[rel]

    def stood_in(rel, seen):
        """RVAs stood in by `rel` or a tests/ header it includes, transitively."""
        seen.add(rel)
        if rel not in stood_of:
            code = code_of(rel)
            stood_of[rel] = ({v for _, v, stands in _references(code, consts_of(rel)) if stands}
                             if guard_patches.BOTH_SIDES.search(code) else set())  # nothing stood: don't look
        out = set(stood_of[rel])
        for inc in includes(rel):
            if inc not in seen:
                out |= stood_in(inc, seen)
        return out

    out = []
    for rel, raw in sorted(texts.items()):
        headers = [texts.get(_posix(Path(rel).parent / inc), "") for inc in INCLUDE_RE.findall(raw)]
        defs = "\n".join(h for h in headers if "DIFF_TEST" in h)
        if "DIFF_TEST" not in raw and "Registrar" not in raw and not defs:
            continue
        code = code_of(rel)
        consts = consts_of(rel)
        refs = _references(code, consts)
        stood = stood_in(rel, set())
        b = cppblocks.blank(raw)
        tests = cppblocks.test_blocks(raw, defs)
        # For drafting only: the comment lines right above a DIFF_TEST belong to it.
        free_text = list(raw)
        spans = []
        for blk in tests:
            start = cppblocks.leading_comment_start(raw, blk.start)
            spans.append((start, blk.end))
            free_text[start:blk.end] = " " * (blk.end - start)
        free = _hexes("".join(free_text))
        comment = _hexes(raw) - {v for _, v, _ in refs}
        outside = [(at, v, s) for at, v, s in refs if not any(start <= at < end for start, end in spans)]
        code_free = {v for _, v, stands in outside if not stands} - stood
        declared = _declared_units(raw)
        for blk, (start, end) in zip(tests, spans):
            body = b[blk.start:blk.end]
            rva = _rva_of(blk, consts)
            mentions = _hexes(raw[start:end]) | {consts[w] for w in set(WORD_RE.findall(body)) if w in consts}
            inside = [(v, stands) for at, v, stands in refs if blk.start <= at < blk.end]
            # What the block itself stands in stays stood in for its other statements too.
            here = {v for v, stands in inside if stands}
            out.append({"name": blk.name, "file": rel, "rva": rva, "dynamic": False, "literals": [],
                        "code": {v for v, stands in inside if not stands} - here, "code_free": code_free,
                        "stood": stood, "comment": comment, "mentions": mentions, "free": free, "declared": declared})
        if _registers_at_run_time(raw, b):
            out.append({"name": None, "file": rel, "rva": None, "dynamic": True, "literals": _literals(raw),
                        "code": set(), "code_free": {v for _, v, stands in refs if not stands} - stood,
                        "stood": stood, "comment": comment, "mentions": set(), "free": _hexes(raw),
                        "declared": declared})
    return out


@functools.lru_cache(maxsize=None)
def file_stem(rel):
    name = Path(rel).name
    return name[:-4] if name.lower().endswith(".cpp") else name


def select(tests, filt, read=None):
    """[(test, how)] for the tests `filt` selects; how is "name contains 'X'", "file stem 'X'", "named in @file" or
    "may match 'X' (name built at run time)". `read` reads an @file (default: the file system)."""
    if filt.startswith("@"):
        names = {l.strip() for l in (read or (lambda p: Path(p).read_text(encoding="utf-8")))(filt[1:]).splitlines()
                 if l.strip()}
        return [(t, f"named in {filt}") for t in tests if t["name"] in names]
    parts = [(p, (p[:-4] if p.lower().endswith(".cpp") and len(p) > 4 else p).lower()) for p in filt.split(",") if p]
    out = []
    for t in tests:
        stem = file_stem(t["file"]).lower()
        how = None
        for part, want in parts:
            if stem == want:
                how = f"file stem '{part}'"
                break
            if t["name"] is not None and part in t["name"]:
                how = f"name contains '{part}'"
                break
            if t["dynamic"] and any(part in lit or lit.startswith(part) or part.startswith(lit) for lit in t["literals"]):
                how = f"may match '{part}' (name built at run time)"
                break
        if how:
            out.append((t, how))
    return out


def load_entries(root=None):
    root = Path(root or tsdb.ROOT)
    entries = []
    for p in sorted((root / "db/status").glob("*.jsonl")):
        for line in p.read_text(encoding="utf-8").splitlines():
            if line.strip():
                entries.append(json.loads(line))
    return entries


_BY_UNIT = {}  # id(entries) -> (entries, {unit: [entry]})


def _unit_index(entries):
    cached = _BY_UNIT.get(id(entries))
    if cached is None or cached[0] is not entries or cached[2] != len(entries):
        index = {}
        for e in entries:
            for u in {unit_of(s.strip()) for s in re.split(r"[,;]", e.get("src") or "") if s.strip()}:
                index.setdefault(u, []).append(e)
        cached = _BY_UNIT[id(entries)] = (entries, index, len(entries))
    return cached[1]


def entries_of(entries, unit):
    """Status entries whose `src` (any of them, comma-separated) is in `unit`."""
    return _unit_index(entries).get(unit, [])


def entry_qual(e):
    """A status entry's name without its parenthesised note: `ns::cFoo::Bar (slot 3: ...)` -> `ns::cFoo::Bar`."""
    return re.split(r"\s*[(\[]", e.get("name") or "", maxsplit=1)[0].strip()


def function_entries(entries, unit, qual):
    """Status entries (src in `unit`) named after function `qual` (cFoo::Bar matches ns::cFoo::Bar and cFoo::Bar)."""
    if not qual:
        return []
    out = []
    for e in entries_of(entries, unit):
        q = entry_qual(e)
        names = {q} | {n.strip() for n in q.split("/")}  # `cRZString::ToChar/Data`
        if any(n == qual or n.endswith("::" + qual) for n in names):
            out.append(e)
    return out


def targets_of(mutants, root=None, read=None):
    """[(file, function qual or None)] that the mutants edit, in order, without repeats. `read(rel)` gives a file's
    text (default: from disk under the root)."""
    root = Path(root or tsdb.ROOT)
    read = read or (lambda rel: (root / rel).read_bytes().decode("utf-8"))
    out = []
    for m in mutants:
        rel = rel_to_root(m["file"], root)
        try:
            text = read(rel)
        except OSError:
            continue
        for e in (m["edits"] if "edits" in m else [{"old": m["old"], "new": m["new"]}]):
            at = text.find(e["old"])
            qual = None
            if at >= 0:
                blk = cppblocks.enclosing(cppblocks.blocks(text), at)
                qual = blk.qual if blk else None
                text = text.replace(e["old"], e["new"], 1)
            if (rel, qual) not in out:
                out.append((rel, qual))
    return out


def includes_of(root, rel):
    """tests/ headers a test file includes (one level, by relative path)."""
    try:
        text = (Path(root) / rel).read_text(encoding="utf-8", errors="replace")
    except OSError:
        return set()
    return {_posix(Path(rel).parent / inc) for inc in INCLUDE_RE.findall(text)}


_NAMED = {}  # (id(tests), keys) -> (tests, every RVA, {file: its RVAs})


def _union(tests, keys, file):
    cached = _NAMED.get((id(tests), keys))
    if cached is None or cached[0] is not tests:
        names, by_file = set(), {}
        for t in tests:
            n = set().union(*(t[k] for k in keys)) | ({t["rva"]} if t["rva"] else set())
            names |= n
            by_file.setdefault(t["file"], set()).update(n)
        cached = _NAMED[(id(tests), keys)] = (tests, names, by_file)
    return cached[1] if file is None else cached[2].get(file, set())


def named_rvas(tests, file=None):
    """Every RVA some test's text names (in `file` only, if given), comments and stand-ins included: for drafting
    status entries (tools/statusrecord.py)."""
    return _union(tests, ("mentions", "free", "comment", "stood"), file)


def reached_rvas(tests, file=None):
    """Every RVA some test registers or references in code outside stand-ins (in `file` only, if given)."""
    return _union(tests, ("code", "code_free"), file)


_SRC_INCLUDERS = {}  # str(root) -> {header_rel_under_root: [src_file_rel, ...]}
MAX_HEADER_INCLUDERS = 25


def header_includers(root, rel):
    """src/ files that directly `#include` the header `rel` (1-hop, e.g. `src/gz/FooDetail.h` included as
    `"gz/FooDetail.h"`). Empty for non-headers or headers outside `src/`."""
    rel = _posix(rel)
    if not rel.startswith("src/") or Path(rel).suffix.lower() not in (".h", ".hpp"):
        return []
    key = str(Path(root).resolve())
    index = _SRC_INCLUDERS.get(key)
    if index is None:
        index = {}
        src_dir = Path(root) / "src"
        if src_dir.is_dir():
            for p in sorted(src_dir.rglob("*")):
                if p.suffix.lower() not in (".c", ".cc", ".cpp", ".cxx", ".h", ".hpp") or not p.is_file():
                    continue
                try:
                    text = p.read_text(encoding="utf-8", errors="replace")
                except OSError:
                    continue
                p_rel = _posix(p.relative_to(root))
                for inc in INCLUDE_RE.findall(text):
                    inc_norm = _posix(inc)
                    target = f"src/{inc_norm}" if (src_dir / inc_norm).is_file() else _posix(Path(p_rel).parent / inc_norm)
                    if target != p_rel:
                        index.setdefault(target, []).append(p_rel)
        _SRC_INCLUDERS[key] = index
    return index.get(rel, [])


def _same_class_prefix(stem, prefix):
    """Whether `stem` is `prefix` or continues it at a word boundary (cFoo, cFooTail; not cFoobar or cFo)."""
    return stem == prefix or (stem.startswith(prefix) and len(prefix) > 1 and
                              not (stem[len(prefix)].islower() and prefix[-1].isalnum()))


def split_tu_entries(root, rel, entries):
    """(entries, header, units) for a helper .cpp of a class split across files, or ([], None, []): `rel` has no entries
    of its own; its companion header is one in its own folder (`<stem>.h`, or one it includes whose stem is a prefix
    of its own); the entries are those in that folder whose src stem is the header's or extends it at a word boundary
    (cFoo.h: cFoo.cpp, cFoo.size.cpp, cFooTail.cpp, not cFoobar.cpp). The header with the longest stem that has entries
    wins."""
    rel = _posix(rel)
    path = Path(rel)
    if path.suffix.lower() not in (".cpp", ".cc", ".cxx", ".c") or "/" not in rel:
        return [], None, []
    folder, stem = _posix(path.parent), path.name.split(".")[0]
    candidates = {}
    for name in (f"{stem}.h", f"{stem}.hpp"):
        if (Path(root) / folder / name).is_file():
            candidates[name] = _posix(Path(folder) / name)
    try:
        text = (Path(root) / rel).read_text(encoding="utf-8", errors="replace")
    except OSError:
        text = ""
    for inc in INCLUDE_RE.findall(text):
        inc = _posix(inc)
        for target in (_posix(Path(folder) / inc), f"src/{inc}"):
            if _posix(Path(target).parent) == folder and (Path(root) / target).is_file() and \
                    Path(target).suffix.lower() in (".h", ".hpp") and \
                    _same_class_prefix(stem, Path(target).name.split(".")[0]):
                candidates[Path(target).name] = target
    for name in sorted(candidates, key=lambda n: -len(n.split(".")[0])):
        header_stem = name.split(".")[0]
        units = [u for u in _unit_index(entries) if u.rsplit("/", 1)[0] == folder and
                 _same_class_prefix(u.rsplit("/", 1)[1], header_stem)]
        units = [u for u in sorted(units) if u != unit_of(rel)]
        if units and len(units) <= MAX_HEADER_INCLUDERS:
            found, seen = [], set()
            for u in units:
                for e in entries_of(entries, u):
                    if e["rva"].lower() not in seen:
                        seen.add(e["rva"].lower())
                        found.append(e)
            return found, candidates[name], units
    return [], None, []


def redirect_rvas(rel, root=None):
    """The RVAs a redirect table hooks (docstring), empty for any other file."""
    if not REDIRECT_TABLE.fullmatch(_posix(rel)):
        return frozenset()
    try:
        text = (Path(root or tsdb.ROOT) / rel).read_text(encoding="utf-8")
    except OSError:
        return frozenset()
    return frozenset(rva.lower() for rva in HOOK_ROW.findall(cppscan.strip_comments(text, keep_strings=True)))


def reach_redirect(selected, rel, rvas, tests):
    """reach_target() for a redirect table."""
    owners = {t["file"]: t["rva"] for t in reversed(tests) if t["rva"] in rvas}
    hits = []
    for t, _ in selected:
        if t["rva"] in rvas:
            hits.append((t, f"its rva {t['rva']} is a row of the table"))
        elif t["file"] in owners:
            hits.append((t, f"{t['file']} has a test of the table's row {owners[t['file']]}"))
        elif unit_of(rel) in t.get("declared", ()):
            hits.append((t, f"{t['file']} declares // testselect: {unit_of(rel)}"))
    return f"redirect table, {len(rvas)} rows", hits


def reach_target(selected, target, entries, includes, tests=None, root=None):
    """(rule, [(test, why)]) for one (file, function) target; rule is "function ..." or "file ...". The function rule
    applies when the function has status entries and some test in `tests` (all of them) registers or references one of
    their RVAs; otherwise the file rule, where a file that stands all of them in reaches it only by registration."""
    f, qual = target
    unit = unit_of(f)
    if not entries_of(entries, unit) and (rows := redirect_rvas(f, root)):
        return reach_redirect(selected, f, rows, tests if tests is not None else [t for t, _ in selected])
    fn = function_entries(entries, unit, qual)
    rvas = {e["rva"].lower() for e in fn}
    unnamed = set()  # the function's RVAs when the file rule has to speak for it
    if fn and tests is not None and not rvas & reached_rvas(tests):
        fn, unnamed = [], rvas  # no test names it (tests reaching it through our vtable): only the file rule can say
        qual = f"{qual} ({', '.join(sorted(rvas))}, which no test names)"
    if fn:
        # The function's own test files that never name its RVAs (they reach it through our vtable or a caller):
        # any of their tests counts, as nothing says which one calls it. Not a file that stands them in.
        silent = {_posix(e["test"]) for e in fn if e.get("test")}
        silent = {f for f in silent if tests is not None and not rvas & reached_rvas(tests, f)}
        hits = []
        for t, _ in selected:
            stood = rvas <= t["stood"]
            if t["rva"] in rvas:
                hits.append((t, f"its rva {t['rva']} is {qual}"))
            elif rvas & t["code"]:
                hits.append((t, f"its block names {', '.join(sorted(rvas & t['code']))} ({qual})"))
            elif rvas & t["code_free"]:
                hits.append((t, f"{t['file']} names {', '.join(sorted(rvas & t['code_free']))} ({qual}) outside its "
                                "DIFF_TEST blocks (a shared table or helper)"))
            elif stood:
                continue
            elif t["file"] in silent:
                hits.append((t, f"{t['file']} is the test of {qual}'s status entry and names none of its RVAs"))
            elif unit in t.get("declared", ()):
                hits.append((t, f"{t['file']} declares // testselect: {unit}"))
        return f"function {qual} ({', '.join(sorted(rvas))})", hits
    paired = entries_of(entries, unit)
    via = split = None
    if not paired and root is not None:
        paired, split_header, split_units = split_tu_entries(root, f, entries)
        if paired:
            split = f"split-TU via header {Path(split_header).name}"
            via = ", ".join(u.rsplit("/", 1)[1] for u in split_units[:3]) + (" ..." if len(split_units) > 3 else "")
    if not paired and root is not None:
        includers = header_includers(root, f)
        if includers and len(includers) <= MAX_HEADER_INCLUDERS:
            seen_rva, inc_paired, inc_units = set(), [], []
            for inc in includers:
                u = unit_of(inc)
                es = entries_of(entries, u)
                if es and u not in inc_units:
                    inc_units.append(u)
                    for e in es:
                        r = e["rva"].lower()
                        if r not in seen_rva:
                            seen_rva.add(r)
                            inc_paired.append(e)
            if inc_paired:
                paired = inc_paired
                via = ", ".join(inc_units[:3]) + (" ..." if len(inc_units) > 3 else "")
    by_test = {}
    for e in paired:
        if e.get("test"):
            by_test.setdefault(_posix(e["test"]), []).append(e)
    by_rva = {e["rva"].lower(): e for e in paired}
    header_of = {}  # tests/ header -> a paired test file including it
    for tf in by_test:
        for h in includes(tf):
            header_of.setdefault(h, tf)
    src_desc = f"{via} ({split})" if split else f"{via} (includes {f})" if via else f"{unit}.*"
    hits = []
    for t, _ in selected:
        tf = t["file"]
        if unnamed and unnamed <= t["stood"]:
            continue  # it runs the stand-in, not ours, whatever else of the unit it covers
        if t["rva"] and t["rva"] in by_rva:
            e = by_rva[t["rva"]]
            hits.append((t, f"its rva {t['rva']} is {entry_qual(e)} (src {e.get('src')})"
                            + (f" ({split})" if split else f" via {f}" if via else "")))
        elif tf in by_test:
            es = by_test[tf]
            hits.append((t, f"{tf} is the test of {len(es)} status entr{'y' if len(es) == 1 else 'ies'} with src {src_desc}"))
        elif tf in header_of:
            hits.append((t, f"{tf} is included by {header_of[tf]}, the test of status entries with src {src_desc}"))
        elif unit in t.get("declared", ()):
            hits.append((t, f"{tf} declares // testselect: {unit}"))
    why = (f" ({qual})" if "which no test names" in (qual or "") else f" (no status entry is named {qual})" if qual
           else " (the edit is outside any function)")
    return (f"{split}" if split else "file") + why, hits


def rel_to_root(path, root=None):
    root = Path(root or tsdb.ROOT).resolve()
    p = Path(path)
    p = p if p.is_absolute() else root / p
    try:
        return _posix(p.resolve().relative_to(root))
    except ValueError:
        return _posix(p)


SHOWN = 8


def check(filt, targets, root=None, tests=None, entries=None, includes=None, read=None):
    """(ok, lines, info) for a mutation run's --filter and targets [(file, function or None)]: ok is False when the
    filter selects no test or a target is reached by none. info: {"selected": [(test, how)], "reaching": {target:
    [(test, why)]}}."""
    root = Path(root or tsdb.ROOT)
    tests = scan_tests(root) if tests is None else tests
    entries = load_entries(root) if entries is None else entries
    includes = includes or (lambda rel: includes_of(root, rel))
    selected = select(tests, filt, read)
    info = {"selected": selected, "reaching": {}}
    if not selected:
        return False, [f"--filter {filt!r} selects no test in tests/ (a test-name substring, a tests/ file stem or "
                       "@file of names; names are case-sensitive)"], info
    # Each part on its own: a part selecting nothing (a typo, a glob) would leave its tests out of every run unseen.
    empty = [p for p in filt.split(",") if p] if not filt.startswith("@") else []
    empty = [p for p in empty if not select(tests, p, read)]
    info["empty_parts"] = empty
    if empty:
        return False, [f"--filter part(s) {', '.join(repr(p) for p in empty)} select no test in tests/ (a test-name "
                       "substring, case-sensitive, or a tests/ file stem; no globs): fix or drop them"], info
    static = [t for t, _ in selected if not t["dynamic"]]
    dynamic = [t["file"] for t, _ in selected if t["dynamic"]]
    lines = [f"--filter {filt!r} selects {len(static)} test(s) in {len({t['file'] for t, _ in selected})} file(s)"
             + (f" plus run-time registered tests in {', '.join(dynamic)}" if dynamic else "") + ":"]
    for t, how in selected[:SHOWN]:
        lines.append(f"  {t['name'] or '(dynamic)'} ({t['file']}, rva {t['rva'] or '?'}): {how}")
    if len(selected) > SHOWN:
        lines.append(f"  ... {len(selected) - SHOWN} more")
    ok = True
    for target in targets:
        rule, hits = reach_target(selected, target, entries, includes, tests, root)
        info["reaching"][target] = hits
        where = f"{target[0]}" + (f" {target[1]}" if target[1] else "")
        if hits:
            lines.append(f"{where}: reached by {len(hits)} selected test(s) [{rule}]:")
            lines += [f"  {t['name'] or '(dynamic) ' + t['file']}: {why}" for t, why in hits[:SHOWN]]
            if len(hits) > SHOWN:
                lines.append(f"  ... {len(hits) - SHOWN} more")
            continue
        ok = False
        others = [t for t, _ in reach_target([(t, "") for t in tests], target, entries, includes, tests, root)[1]]
        hint = (f"tests that would: {', '.join(t['name'] or t['file'] for t in others[:6])}"
                f"{' ...' if len(others) > 6 else ''}" if others else
                "no test in tests/ reaches it by these rules")
        lines.append(f"{where}: no selected test reaches it [{rule}]; {hint}")
        lines += not_reaching(selected, target, entries)
        todo = missing_entry_todo(target, entries)
        if todo:
            lines.append(f"  what to do: {todo}")
    return ok, lines, info


def not_reaching(selected, target, entries):
    """Why selected files that seem to name a target function don't count: they stand it in, or name it in a comment."""
    rvas = {e["rva"].lower() for e in function_entries(entries, unit_of(target[0]), target[1])}
    stood, comment = set(), set()
    for t, _ in selected:
        if rvas & t["stood"]:
            stood.add(t["file"])
        elif rvas & t["comment"]:
            comment.add(t["file"])
    named = ", ".join(sorted(rvas))
    out = []
    if stood:
        out.append(f"  stood in on both sides, so these run the stand-in there, not ours: {named} in "
                   f"{', '.join(sorted(stood)[:6])}")
    if comment:
        out.append(f"  named only in a comment ({named}): {', '.join(sorted(comment)[:6])}; a test that does reach it "
                   "through our code says so with `// testselect: <src file>`")
    return out


def preferred(hits, target, entries):
    """The hits `--filter auto` takes: tests in the target's status-owning test files and tests registered for its
    RVAs; all of them when there are none."""
    unit = unit_of(target[0])
    owners = function_entries(entries, unit, target[1]) or entries_of(entries, unit)
    files = {_posix(e["test"]) for e in owners if e.get("test")}
    rvas = {e["rva"].lower() for e in owners}
    return [h for h in hits if h[0]["file"] in files or h[0]["rva"] in rvas] or hits


def narrowest(hits, target, entries):
    """Names of the tests most likely to kill a mutant of `target`, from its reach_target() hits: those registered for
    the function or naming it in their own block, else every hit. Never the last word on a survivor: a hit left out (a
    shared table, a test through our vtable, a test registered at run time) may be the one that kills."""
    rvas = {e["rva"].lower() for e in function_entries(entries, unit_of(target[0]), target[1])}
    direct = [h for h in hits if h[0]["rva"] in rvas or rvas & h[0].get("code", set())]
    return {t["name"] for t, _ in direct or hits if t["name"]}


def auto_filter(targets, root=None, tests=None, entries=None, includes=None):
    """(filter, lines) for `--filter auto` (tools/mutate.py): the stems of the test files holding a test that reaches
    each target by check()'s rules (preferred()), as a comma list (a file stem selects that file's tests exactly, where a name part
    is a substring); filter is None when some target is reached by no test in tests/ (lines say which)."""
    root = Path(root or tsdb.ROOT)
    tests = scan_tests(root) if tests is None else tests
    entries = load_entries(root) if entries is None else entries
    includes = includes or (lambda rel: includes_of(root, rel))
    every = [(t, "") for t in tests]
    stems, lines, missing = [], [], []
    for target in targets:
        _, hits = reach_target(every, target, entries, includes, tests, root)
        files = sorted({t["file"] for t, _ in preferred(hits, target, entries)})
        where = f"{target[0]}" + (f" {target[1]}" if target[1] else "")
        if not files:
            missing.append(where)
            continue
        lines.append(f"--filter auto: {where}: {', '.join(file_stem(f) for f in files)}")
        stems += [file_stem(f) for f in files if file_stem(f) not in stems]
    if missing:
        return None, lines + [f"--filter auto: no test in tests/ reaches {w}: name a filter (or --force-filter one)"
                              for w in missing]
    return ",".join(stems), lines


def missing_entry_todo(target, entries):
    """What to do when the reach check fails for want of a status entry (it goes through them): None when the
    function has one."""
    f, qual = target
    unit = unit_of(f)
    if not entries_of(entries, unit) and REDIRECT_TABLE.fullmatch(f):
        return ("a redirect table needs no status entry, but a test does have to be about it: name a file with a DIFF_TEST "
                f"registered for one of its rows, or give the file that reads the table `// testselect: {f}`")
    if not entries_of(entries, unit):
        return (f"no status entry has src {unit}.* yet. Write the `reimplemented` entry of each function you changed "
                f"(name, rva, src {f}, test) in db/status/<group>.jsonl first (tools/status.py --group G --record "
                "drafts them), then rerun: the reach check goes through the entries. --force-filter only for code no "
                "entry can name, with the reason in your report")
    if qual and not function_entries(entries, unit, qual):
        return (f"no status entry is named {qual}. If it is a function with an RVA of its own, write its "
                f"`reimplemented` entry (name {qual}, rva, src, test) in db/status/<group>.jsonl first, then rerun. A "
                "file-local helper with no RVA (inlined, or ours only): use a filter with a test of a function that "
                "calls it, or --force-filter with the reason in your report")
    return None


def registering_stems(root=None, tests=None):
    """Lowercase stems of the tests/ files that register tests (what a file-stem filter part can select). `tests`: an
    existing scan_tests() result."""
    return {file_stem(t["file"]).lower() for t in (scan_tests(root) if tests is None else tests)}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--filter", required=True)
    ap.add_argument("--file", action="append", default=[], help="a src file a mutation would change (repeatable)")
    ap.add_argument("--function", help="with one --file: the function in it (cFoo::Bar)")
    ap.add_argument("--mutants", help="a tools/mutate.py mutants.json: its targets")
    args = ap.parse_args()
    targets = [(rel_to_root(f), args.function) for f in args.file]
    if args.mutants:
        targets += targets_of(json.loads(Path(args.mutants).read_text(encoding="utf-8")))
    ok, lines, _ = check(args.filter, targets)
    print("\n".join(lines))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
