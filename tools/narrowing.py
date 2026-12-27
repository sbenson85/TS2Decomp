#!/usr/bin/env python3
"""Cross-check of documented test narrowings (docs/verification.md, "Documented narrowing vs. test weakening"): a test that
asks less than the original does says so in its own comment and in the status row's `notes`, and cites the original's code.

    tools/py -I tools/narrowing.py [BRANCH] [--base main]      # findings of a branch against its merge base; exit 1 on any

tools/guard.py runs it (a missing RVA is an error, a one-sided narrowing a warning) and so does tools/review_packet.py,
where both stop --ready-to-freeze and --final. Looked at, on the lines the branch adds or changes only:
  - rows of db/status/*.jsonl whose notes make a narrowing claim: "Narrowed: ...", "Precondition: ...", "the test does not
    compare X", "only runs with Y", ... Verbs that as often describe the function itself (skips, omits, forces, unchecked,
    always has, never passes) count only beside a word about testing, and nothing said in a list of mutants counts;
  - the narrowing sections of the comment a tests/ file starts with: a heading ("Narrowings:", "Narrowed:",
    "Preconditions:", "Not compared:", "Where a test asks less than ...:") and its `- ` items, or the heading's own text.
Three findings:
  - no instruction RVA: a row's notes, or a header item, that cite no code of the image (0x608881). A cited number counts
    when it lies in a function of db/functions.jsonl or db/missed-functions.jsonl: an offset `+0xf0`, an interface id, a
    vtable or a global is none. Constants fall in some function's range as well (0x10000 does), so one that looks like a
    mask or a size, by its value or the words around it, counts only in the function itself, a callee or a caller;
  - only in the row: the notes claim one, and no comment of the test file (or of another tests/ file the branch changes)
    says so about that function: by its RVA, or in or above its DIFF_TEST;
  - only in the test: a header item is about a function (the RVAs before its first colon) whose row's notes don't mention
    any narrowing.
The last lines say where the cited addresses are: in the function itself, in a callee or caller, or elsewhere (the first of
those are listed: is it really the code that shows why?).
A log that leaves out calls without an effect ("getters without an effect are not compared") is how a test compares, not a
narrowing of one function: no single instruction shows it, so it is no claim."""
import argparse
import functools
import json
import re
import subprocess
import sys
from bisect import bisect_right
from collections import Counter, namedtuple
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

Item = namedtuple("Item", "line text shared")  # one narrowing of a test header; shared: addresses its section cites for all

# An address in the image: 5 to 7 digits in the range the functions span (db/functions.jsonl), so that no offset
# (`+0xf0`), mask or interface id is one.
RVA = re.compile(r"(?<![\w+-])0x0*([0-9a-fA-F]{5,7})\b")
RVA_LIMIT = 0x1200000
LOW = re.compile(r"(?<![\w+-])0x0*([0-9a-fA-F]{4})\b")  # as short as an offset: only an address near a function there

CLAIM = re.compile(
    r"\bnarrow(?:ed|ings?)\b(?!\s+(?:string|char|text|path|copy|file|name|literal|to\s+(?:an?\s+|one\s+|its\s+|the\s+low\s+)?"
    r"(?:\d+|byte|bit|bool|char|int|word|float|single)|is\s+gone))"
    r"|\bnarrows?\s+(?:the|this|our|its)\s+(?:diff)?(?:tests?|comparison)\b"
    r"|\bpreconditions?\b"
    r"|\b(?:does|do|is|are)\s+not\s+compared?\b(?!\s+(?:equal|as)\b)"
    r"|\b(?:test|tests|case|cases)\s+(?:never\s+compares?|only\s+runs?)\b"
    r"|\bonly\s+(?:runs?|run|tested|compared)\s+with\b|\bonly\s+tests\b|\b(?:test|cases?)s?\s+only\s+tests?\b", re.I)
AMBIGUOUS = re.compile(r"\b(?:skips|skipped|omits|omitted|forces|forced|unchecked|always\s+has|never\s+passes)\b", re.I)
TESTING = re.compile(r"\b(?:the|this|our|its|each|every|both|difftest)\s+(?:diff)?tests?\b|\btests?\s+(?:skips|omits|forces|"
                     r"always|never)\b|\bcompar(?:e|es|ed|ing|ison|isons)\b|\b(?:test\s+)?(?:cases?|seeds?|fixtures?)\s+"
                     r"(?:are\s+|is\s+|always\s+|never\s+)?(?:skip|omit|forc|has|pass)", re.I)
# What a row or a comment says when it documents a narrowing in other words: enough to count as the other side of one.
MENTION = re.compile(r"\bnarrow|\bprecondition|\bnot\s+(?:be\s+)?(?:compared?|run|tested|covered|checked)\b|\bnever\s+(?:run|"
                     r"passes|compared)\b|\bskip|\bomit|\bonly\s+(?:runs?|tests?|compare[sd]?|with|when|counts?|draws?)\b|"
                     r"\balways\s+(?:has|have|is|are|set|filled|present|exists?|makes?|gives?|found|valid|non-?null|supplied|loaded)\b|"
                     r"\bunchecked\b|\bwithout\s+a\s+check\b|\bleft\s+out\b|\bcompared\s+by\b", re.I)
# "Narrowings in the test's header", "the class's narrowing; see the test's Inherited()": points at the test's own text, where
# the claim and its RVA are looked for.
REFERENCE = re.compile(r"\bnarrowings?\b[^:]*\b(?:header|above|see)\b|\bheader\b[^:]*\bnarrowings?\b", re.I)
LOG_RULE = re.compile(r"\b(?:getters?|calls?|quer(?:y|ies))\b[^.;:]*\b(?:without\s+an?\s+effect|that\s+changes?\s+nothing|"
                      r"with\s+no\s+effect)\b[^.;]*\bnot\s+compared\b", re.I)
MUTANTS = re.compile(r"\bmutants?\b|\bmutate\b|\bsurviv(?:ed|ors?)\b", re.I)
SENTENCE = re.compile(r"(?<=[.;!?])\s+(?=[A-Z0-9(])")

# The words that make a number a constant, before and after it: "a mask of `0x10000`", "0x18000 bytes".
CONSTANT_BEFORE = re.compile(r"\b(?:masks?|flags?|bits?|sizes?|counts?|limits?|lengths?|values?|constants?|ids?|colou?rs?|sentinels?|"
                             r"up\s+to|at\s+most|at\s+least|less\s+than|below|above)\s*(?:of|is|are|=|\()?\s*[`'\"]?$", re.I)
CONSTANT_AFTER = re.compile(r"^[`'\"]?\s*(?:-?\s*bytes?|bits?|flags?|masks?|entries|items|elements)\b", re.I)
ELSEWHERE_SHOWN = 12
RELATIONS = ("subject", "callee", "caller", "elsewhere")

HEADING = re.compile(r"^\s*(?:(?:Test\s+|Documented\s+)?(?:Narrow(?:ed|ings?)|Preconditions?)(?=\s*[:(.]|\s+(?:the|of|in|for|documented"
                     r"|and|what)\b)|Not\s+compared(?=\s*[:(])|Where\s+(?:a|the|these)\s+tests?\s+asks?\s+less\b"
                     r"|What\s+the\s+(?:tests?|comparisons?)\s+leaves?\s+out\b)", re.I)
SUBJECT = re.compile(r"(?:,\s*|and\s+|\(|also\s+)*(?:[A-Za-z_~](?:[\w~]|::)*\s+\(?)?(0x[0-9a-fA-F]+)\)?(?:\s*\([^)]*\)|\s+[A-Z][\w:~]+)?\s*")
BULLET = re.compile(r"^\s*(?:[-*]|\d+[.)])\s+")
TEST_HEAD = re.compile(r"^[ \t]*(?:[A-Z][A-Z0-9_]*_)?(?:DIFF_)?TEST\w*\s*\(\s*(\w+)[^)\n]*", re.M)
COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.S)


def rvas(text, of=None):
    """The image addresses `text` names, in order, without repeats. of: the function it is about; one in the image's first
    64 KB has four-digit addresses of its own."""
    values = [int(m.group(1), 16) for m in RVA.finditer(text)]
    if of is not None and of < 0x10000:
        values += [v for m in LOW.finditer(text) if of <= (v := int(m.group(1), 16)) < of + 0x1000]
    return list(dict.fromkeys(v for v in values if v < RVA_LIMIT))


class Functions:
    """The image's functions, for what an address is: rows with "rva", "size", "callees" and "callers"."""

    def __init__(self, rows):
        rows = [(int(row["rva"], 16), row) for row in rows]
        self.spans = sorted((start, start + max(int(row.get("size") or 0), 1)) for start, row in rows)
        self.starts = [start for start, _ in self.spans]
        self.callees = {}  # function -> those it calls
        known = set(self.starts)

        def home(text):
            """The function of a "callees" or "callers" entry: a start, or (missed functions' callers) a call in one."""
            value = int(text, 16)
            return value if value in known else self.at(value)

        for start, row in rows:
            for other in row.get("callees") or []:
                if str(other).startswith("0x"):  # else an import by name
                    self.callees.setdefault(start, set()).add(home(other))
            for other in row.get("callers") or []:
                self.callees.setdefault(home(other), set()).add(start)

    def at(self, address):
        """The start of the function `address` lies in, or None."""
        i = bisect_right(self.starts, address) - 1
        for start, end in reversed(self.spans[max(0, i - 3):i + 1]):  # a few functions lie inside another's range
            if start <= address < end:
                return start
        return None

    def relation(self, address, subjects):
        """One of RELATIONS for an address in a function, None for one in no function."""
        home = self.at(address)
        if home is None:
            return None
        homes = {self.at(s) or s for s in subjects}
        if home in homes:
            return "subject"
        if any(home in self.callees.get(s, ()) for s in homes):
            return "callee"
        return "caller" if homes & self.callees.get(home, set()) else "elsewhere"


@functools.lru_cache(maxsize=4)
def known_functions(root=None):
    """The Functions of the checkout at `root`, or None in one without the lists (nothing is validated there)."""
    rows = []
    for name in ("functions.jsonl", "missed-functions.jsonl"):
        path = Path(root or tsdb.ROOT) / "db" / name
        if path.is_file():
            with open(path, encoding="utf-8") as f:
                rows += [json.loads(line) for line in f if line.strip()]
    return Functions(rows) if rows else None


def _constant(text, value):
    """Whether `value` in `text` is a mask, size or other constant by its own bits or by the words around each use."""
    if value & 0xfff == 0 or value & (value + 1) == 0:  # 0x10000, 0x18000, 0x1ffff
        return True
    uses = [m for m in re.finditer(r"0x0*([0-9a-fA-F]+)\b", text) if int(m.group(1), 16) == value]
    return bool(uses) and all(CONSTANT_BEFORE.search(text[:m.start()]) or CONSTANT_AFTER.search(text[m.end():]) for m in uses)


def cited_code(text, values, subjects, functions):
    """[(address, relation)] of those of `values` (cited in `text`) that are code of the original: see RELATIONS."""
    if functions is None:
        return [(v, None) for v in values]
    out = [(v, functions.relation(v, subjects)) for v in values]
    starts = set(functions.starts)  # the words around it don't make a function's own address a constant; its bits may
    return [(v, how) for v, how in out
            if how and not (how == "elsewhere" and _constant("" if v in starts else text, v))]


def _no_code(values):
    """What a finding adds when numbers were cited, but none that counts."""
    return f" ({', '.join(f'{v:#x}' for v in values[:4])}: no code of the original, or a constant)" if values else ""


def claims(text):
    """The sentences of `text` that say a test asks less than the original does."""
    out, mutants = [], False
    for sentence in SENTENCE.split(text):
        # "Mutants killed: first marker; segment skip; quality.": the list goes on to its full stop
        mutants = bool(MUTANTS.search(sentence)) or mutants
        skip = mutants and not re.search(r"\b(?:narrow(?:ed|ing|ings)|preconditions?)\s*:", sentence, re.I)
        if sentence.rstrip().endswith((".", "!", "?")):
            mutants = False
        if skip or LOG_RULE.search(sentence) or REFERENCE.search(sentence):
            continue
        if CLAIM.search(sentence) or AMBIGUOUS.search(sentence) and TESTING.search(sentence):
            out.append(" ".join(sentence.split()))
    return out


def header_comment(text):
    """[(line number, comment text)] of the comment a file starts with, up to its first line of code (`#include` lines
    and blank lines between comments are passed over)."""
    out, block = [], False
    for n, line in enumerate(text.lstrip("\ufeff").splitlines(), 1):
        s = line.strip()
        if block or s.startswith("/*"):
            block = "*/" not in s
            out.append((n, re.sub(r"^/?\*+/?|\*/$", "", s)))
        elif s.startswith("//"):
            out.append((n, s[2:]))
        elif not s or s.startswith("#"):
            out.append((n, ""))
        else:
            break
    return out


def header_items(text):
    """[Item] of the narrowing sections in the comment a test file starts with. A section is a heading's paragraph: its
    bullets, or all of it when it has none. An address in the text before the first bullet counts for every bullet
    (Item.shared)."""
    out, lines = [], header_comment(text)
    i = 0
    while i < len(lines):
        n, line = lines[i]
        if not HEADING.match(BULLET.sub("", line, count=1)):
            i += 1
            continue
        items = [[n, []]]
        while i < len(lines) and lines[i][1].strip():
            if BULLET.match(lines[i][1]) and lines[i][0] != n:
                items.append([lines[i][0], []])
            items[-1][1].append(BULLET.sub("", lines[i][1], count=1))
            i += 1
        texts = [(at, " ".join(" ".join(part).split())) for at, part in items]
        shared = rvas(texts[0][1]) if len(texts) > 1 else []
        out += [Item(at, t, shared) for at, t in (texts[1:] or texts)]
    return [i for i in out if not LOG_RULE.search(i.text) and not re.search(r"(?:^|:\s*)(?:none|nothing)\.?$", i.text, re.I)]


def subjects(item):
    """The functions a header item is about: the RVAs it starts with ("0x9483ba, 0x945b54 (MoveCell) and Draw 0x943aed: ...").
    One named later is a callee or the evidence."""
    text, out = HEADING.sub("", item.text, count=1).lstrip(" :"), []
    while m := SUBJECT.match(text):
        out += rvas(m.group(1))
        text = text[m.end():]
    return out


def test_blocks(text):
    """[(first line of the test's text, its text with the comment right above it)] per DIFF_TEST / TEST."""
    heads = list(TEST_HEAD.finditer(text))
    out = []
    for i, m in enumerate(heads):
        start = m.start()
        above = text[:start].splitlines(keepends=True)
        while above and above[-1].strip().startswith("//"):
            start -= len(above.pop())
        end = heads[i + 1].start() if i + 1 < len(heads) else len(text)
        out.append(text[start:end])
    return out


def comment_paragraphs(text):
    """The comments of a C++ text, adjacent `//` lines joined and split again at bullets and blank comment lines."""
    out, last = [], None
    for m in COMMENT.finditer(text):
        body = m.group().lstrip("/*").rstrip("*/")
        line = text.count("\n", 0, m.start())
        if last is not None and line == last + 1 and body.strip() and not BULLET.match(body):
            out[-1] += " " + body.strip()
        else:
            out.append(body.strip())
        last = line + m.group().count("\n")
    return out


def test_mentions(text, rva, name="", cited=()):
    """Whether the comments of a test file document a narrowing of the function at `rva`: an item of its header's narrowing
    sections or a paragraph that says so, about that function (its RVA or its name) or citing an address the notes cite,
    or a paragraph in or above a test registered at it."""
    short = re.split(r"[(<\s]", (name or "").split("::")[-1], maxsplit=1)[0]
    named = re.compile(rf"\b{re.escape(short)}\b") if len(short) > 3 else None

    def about(paragraph):
        found = rvas(paragraph, rva)
        return rva in found or any(c in found for c in cited) or bool(named and named.search(paragraph))

    if any(about(i.text) for i in header_items(text)):
        return True
    if any(MENTION.search(p) and about(p) for p in comment_paragraphs(text)):
        return True
    return any(rva in rvas(TEST_HEAD.search(b).group(), rva) and any(MENTION.search(p) for p in comment_paragraphs(b))
               for b in test_blocks(text))


def check(rows, tests, old_rows=None, old_tests=None, all_rows=None, named=None, functions=None,
          cited=None):
    """([evidence messages], [one-sided messages]) for what a branch adds. rows: [(status file, row)] new or changed;
    old_rows: {rva: the row before}; tests: {tests/ path: text} new or changed, old_tests: {path: the text before};
    all_rows: {rva int: row} as the branch has them; named: {path: text} of test files the rows name and the branch leaves
    alone; functions: the image's (Functions; None: every address counts); cited: a list that gets (where, address,
    relation) for each cited address that counts."""
    cited = [] if cited is None else cited
    old_rows, old_tests = old_rows or {}, old_tests or {}
    by_rva = dict(all_rows or {})
    by_rva.update({int(r["rva"], 16): r for _, r in rows if r.get("rva")})
    evidence, sided, texts = [], [], {**(named or {}), **tests}
    for path, row in rows:
        notes, rva = str(row.get("notes") or ""), row.get("rva")
        if not row.get("test"):
            continue  # no test, nothing narrowed
        before = claims(str((old_rows.get(rva) or {}).get("notes") or ""))
        found = [c for c in claims(notes) if c not in before]
        if not found or not rva:
            continue
        what = found[0][:110]
        rva_int = int(rva, 16)
        values = [v for v in rvas(notes, rva_int) if v != rva_int]
        code = cited_code(notes, values, [rva_int], functions)
        cited += [(f"{path}: {rva}", v, how) for v, how in code]
        if not code:
            evidence.append(f"{path}: {rva} notes narrow the test without an instruction RVA (0x...) of the original that shows "
                            f"why{_no_code(values)}: \"{what}\"")
        own = str(row.get("test") or "").replace("\\", "/")
        if own in texts and not any(
                test_mentions(t, rva_int, row.get("name"), [r for c in found for r in rvas(c, rva_int)]) for t in texts.values()):
            sided.append(f"{path}: {rva} narrows the test in its notes only: \"{what}\"; say it in {own} too (its header's "
                       "`Narrowings:` list or the DIFF_TEST's comment)")
    for path, text in sorted(tests.items()):
        before = {i.text for i in header_items(old_tests.get(path) or "")}
        for item in header_items(text):
            if item.text in before:
                continue
            subj = set(subjects(item))
            values = [v for v in [*rvas(item.text), *item.shared] if v not in subj or v in item.shared]
            code = cited_code(item.text, values, subj, functions)
            cited += [(f"{path}:{item.line}", v, how) for v, how in code]
            if not code:
                evidence.append(f"{path}:{item.line}: header narrowing without an instruction RVA (0x...){_no_code(values)}: "
                                f"\"{item.text[:110]}\"")
                continue
            about = [r for r in subjects(item) if r in by_rva]
            silent = [r for r in about if not MENTION.search(str(by_rva[r].get("notes") or ""))]
            if silent:
                sided.append(f"{path}:{item.line}: narrowing of {', '.join(f'{r:#x}' for r in silent)} only in the test "
                           f"header: \"{item.text[:110]}\"; say it in the status row's notes too")
    return evidence, sided


def _git(root, *args, data=None):
    return subprocess.run(["git", *args], cwd=root, input=data, capture_output=True, check=True).stdout


def _read(root, ref, paths):
    """{path: text} of files at `ref`, "" for one that isn't there: all from one `git cat-file --batch`."""
    paths = list(dict.fromkeys(paths))
    raw = _git(root, "cat-file", "--batch", data="".join(f"{ref}:{p}\n" for p in paths).encode("utf-8"))
    out, at = {}, 0
    for path in paths:
        end = raw.index(b"\n", at)
        head, at = raw[at:end].split(b" "), end + 1
        size = int(head[2]) if len(head) == 3 and head[1] == b"blob" else None
        out[path] = raw[at:at + size].decode("utf-8", errors="replace").replace("\r\n", "\n") if size is not None else ""
        at += size + 1 if size is not None else 0
    return out


def _rows(text):
    return [json.loads(line) for line in text.splitlines() if line.strip()]


def branch_check(mb, ref, root=None, cited=None):
    """check() over what `ref` changes since `mb` (its merge base), in the repository at `root` (default: here)."""
    pairs = []
    for line in _git(root, "diff", "--name-status", mb, ref, "--", "db/status", "tests").decode("utf-8").splitlines():
        st, *paths = line.split("\t")
        if not st.startswith("D"):
            pairs.append((paths[0], paths[-1]))
    status = [(o, n) for o, n in pairs if n.startswith("db/status/") and n.endswith(".jsonl")]
    sources = [(o, n) for o, n in pairs if n.startswith("tests/") and n.endswith((".cpp", ".h"))]
    if not status and not sources:
        return [], []
    before = _read(root, mb, [o for o, _ in status + sources])
    all_status = [p for p in _git(root, "ls-tree", "-r", "--name-only", ref, "db/status/").decode("utf-8").splitlines()
                  if p.endswith(".jsonl")]
    after = _read(root, ref, all_status + [n for _, n in sources])
    rows, old_rows = [], {}
    for old, new in status:
        old_lines = set(before[old].splitlines())
        old_rows.update((r["rva"], r) for r in _rows(before[old]) if r.get("rva"))
        rows += [(new, json.loads(line)) for line in after[new].splitlines() if line.strip() and line not in old_lines]
    every = {int(r["rva"], 16): r for p in all_status for r in _rows(after[p]) if r.get("rva")}
    tests = {n: after[n] for _, n in sources}
    named = {str(r.get("test") or "").replace("\\", "/") for _, r in rows if claims(str(r.get("notes") or ""))}
    named = _read(root, ref, sorted(t for t in named - set(tests) if t.startswith("tests/")))
    return check(rows, tests, old_rows, {n: before[o] for o, n in sources}, every, named, known_functions(root), cited)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("branch", nargs="?", default="HEAD")
    ap.add_argument("--base", default="main")
    args = ap.parse_args(argv)
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="replace")
    if args.branch == "HEAD":
        dirty = _git(None, "status", "--porcelain", "--", "db/status", "tests").decode("utf-8", errors="replace").strip()
        if dirty:
            print("note: narrowing.py reads committed changes (HEAD); uncommitted edits in db/status/ or tests/ were not checked")
    cited = []
    evidence, sided = branch_check(
        _git(None, "merge-base", args.base, args.branch).decode("ascii").strip(), args.branch, cited=cited)
    for line in evidence + sided:
        print(line)
    counts = Counter(how for _, _, how in cited)
    if cited:
        print("cited addresses: " + ", ".join(f"{counts[how]} {how}" for how in RELATIONS))
    elsewhere = {}  # address -> where it is cited first
    for where, value, how in cited:
        if how == "elsewhere":
            elsewhere.setdefault(value, where)
    for value, where in list(elsewhere.items())[:ELSEWHERE_SHOWN]:
        print(f"  elsewhere: {value:#x} ({where})")
    if len(elsewhere) > ELSEWHERE_SHOWN:
        print(f"  ... and {len(elsewhere) - ELSEWHERE_SHOWN} more addresses")
    print(f"narrowing: {len(evidence)} without an instruction RVA, {len(sided)} one-sided")
    return 1 if evidence or sided else 0


if __name__ == "__main__":
    sys.exit(main())
