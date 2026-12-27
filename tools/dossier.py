#!/usr/bin/env python3
"""Unified lane dossier: the facts a lane reads first in local/dossiers/<lane>/ (one README.md index, slots.txt, and
automatically pack.txt + decomp/<rva>.c + disasm/<rva>.txt whenever target classes have open slots or --rvas/--with-pack
is given).

  tools/py -I tools/dossier.py cRZNullIStream cRZNullOStream                 # README.md + slots.txt to stdout
  tools/py -I tools/dossier.py --lane 261202d cRZIStream cRZIFStream         # writes local/dossiers/261202d/
  tools/py -I tools/dossier.py --lane 261202d --no-pack cRZIStream           # structuring only (no pack / Ghidra)
  tools/py -I tools/dossier.py --lane 261202d cWall --rvas 0x1000 0x2000     # class dossier + helper RVA pack
  tools/py -I tools/dossier.py --no-image ...                                # db entries only (no thunk following)
  tools/py -I tools/dossier.py --lane 261202d --no-ctors cWall               # slots only: skip constructor discovery
  tools/py -I tools/dossier.py --lane 261202d --no-cache cWall               # ask Ghidra again for every function

pack.txt, decomp/ and disasm/ also cover each class's constructors and destructors (the functions that write one of its
vtables, found by relocation) and the 1-hop factories that call one of them next to an allocator (a `new` + constructor
wrapper), unless they are already ours or library code; see "Constructors, destructors and factories" below. A function
under 20 bytes gets its disassembly, image facts and annotated name (disasm/<rva>.txt) and no pseudo-code. Pseudo-code
already fetched is reused from local/decomp-cache/ while db/ and the Ghidra server's facts are unchanged
(tools/decompcache.py; --no-cache neither reads nor writes it).

README.md, per class: vtable RVA(s) and faces, bases (nearest first), size (db/annotations.jsonl struct), status counts
of its own slots, the files that declare or define it (with the line range of the class body and of its member
definitions in each), the hook tables with rows naming it, shape.py counts of those files; then the files that reference
the class (src/, standalone/, tests/, by kind and match count), the callers outside the dossier whose status rows still
list a target in original_calls (origcalls.py --stale will name them once it is ours), and the checklist lines of
tests/vt_pairs.cpp, standalone/owned_statics.cpp and standalone/owned_statics/ (or that it has none); the tests/ lines a
conversion can break (vtable RVA or kVTable, raw object bytes, Construct( calls) under their DIFF_TEST; the "verify":
"match" rows on the class files or RVAs; and which standalone programs (gmdc_decode, render_object, pixelformat_check)
link the class, from build/Release/*.map (here or in the main checkout) or, unbuilt, their CMake source lists.
slots.txt, per face: each slot's entry and body (followed through its thunks with the image; --no-image: the entry),
db name, whether it is pure, inherited (the nearest base face's body), the class's own, or the same body as an earlier
slot, folded (a shared_vf_ body), the hook rows on it and its status, and for a folded or shared body what it does when it
is trivial (bare ret, returns 0 / 1 / field +N, an AddRef) and whether it differs from the base face's body at that slot
("folded body differs from base ...: needs an override", listed again in README.md); then tools/slotaudit.py's verdict
per own slot. README's test impact also lists the whole-object byte comparisons (memcmp, WorldCompare, FirstDifference,
...) not yet through vtpair::SameByteVectors ("raw").

Reads db/, src/, standalone/, tests/ only (and the unpacked image unless --no-image). local/dossiers/ is untracked.
"""
import argparse
import bisect
import json
import re
import subprocess
import sys
from collections import Counter, namedtuple
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import decompcache  # noqa: E402
import lanepack as _lanepack  # noqa: E402
import origcalls  # noqa: E402
import slotaudit  # noqa: E402
import tsdb  # noqa: E402

ROOT = tsdb.ROOT
SOURCE_GLOBS = ("src/**/*.h", "src/**/*.cpp", "standalone/**/*.h", "standalone/**/*.cpp", "tests/**/*.h",
                "tests/**/*.cpp")
CHECKLIST = ("tests/vt_pairs.cpp", "standalone/owned_statics.cpp")
OWNED_GROUPS = "standalone/owned_statics/"  # one owned-statics file per group, where a lane adds its own
TINY = 20  # a function under this many bytes is read from its disassembly: no decompiler call


# ---------------------------------------------------------------- db facts

class Db:
    """The db facts a dossier needs, loaded once. body_of / pure follow the image when one is given."""

    def __init__(self, image=None):
        self.classes = {c["name"]: c for c in tsdb.jsonl("classes.jsonl")}
        self.status = tsdb.load_status()
        self.names = {n["rva"]: n["name"] for n in tsdb.jsonl("names.jsonl")}
        self.funcs = {f["rva"]: f for f in tsdb.shared_functions()}
        self.sizes = {a["name"]: a.get("size") for a in tsdb.jsonl("annotations.jsonl") if a.get("kind") == "struct"}
        self.image = image
        self._body = {}
        self._note = {}
        self._uses = None

    def name(self, rva):
        h = hex(rva)
        s = self.status.get(h)
        return (s.get("name") if s else None) or self.names.get(h) or self.funcs.get(h, {}).get("name")

    def body_of(self, rva):
        if self.image is None:
            return rva
        if rva not in self._body:
            import facedigest
            try:
                self._body[rva] = facedigest.follow(self.image, rva)[3]
            except Exception:  # noqa: BLE001 (an entry the image can't decode: the entry itself)
                self._body[rva] = rva
        return self._body[rva]

    def pure(self, rva):
        return rva == slotaudit.PURECALL or (self.name(rva) or "") == "_purecall"

    def shared(self, entry, full_name):
        """Whether a slot's body is folded or shared: a shared_vf_ / "(shared)" name, a known folded body, or an entry
        in the vtables of more than one class."""
        if self._uses is None:
            self._uses = Counter(e for c in self.classes.values()
                                 for e in {int(x, 16) for vt in c.get("vftables", []) for x in vt["entries"]})
        return "shared_vf_" in full_name or "(shared)" in full_name or entry in KNOWN_BODIES or self._uses[entry] > 1

    def note(self, body):
        """A trivial body's few words (body_note), decoded from the image, else KNOWN_BODIES; None otherwise."""
        if body not in self._note:
            text = None
            if self.image is not None:
                try:
                    text = body_note(self.image.decode(body, 6))
                except Exception:  # noqa: BLE001 (undecodable: no note)
                    text = None
            self._note[body] = text or KNOWN_BODIES.get(body)
        return self._note[body]


def load_image():
    try:
        import facedigest
        return facedigest.Image()
    except Exception as e:  # noqa: BLE001 (no unpacked image or capstone: entries only)
        print(f"dossier: no image ({e.__class__.__name__}: {e}); slots show their entries, not followed bodies",
              file=sys.stderr)
        return None


# ---------------------------------------------------------------- sources

def read_sources(globs=SOURCE_GLOBS, root=ROOT):
    out = {}
    for g in globs:
        for p in sorted(Path(root).glob(g)):
            out.setdefault(p.relative_to(root).as_posix(), p.read_text(encoding="utf-8", errors="replace"))
    return out


def line_of(text, pos):
    return text.count("\n", 0, pos) + 1


def class_ranges(short, text):
    """[(kind, first line, last line)]: the class body (`class short ... { ... }`) and the span of `short::` member
    definitions in `text`."""
    out = []
    for m in re.finditer(rf"\b(?:class|struct)\s+{re.escape(short)}\b[^;{{]*\{{", text):
        depth, k = 1, m.end()
        while k < len(text) and depth:
            depth += {"{": 1, "}": -1}.get(text[k], 0)
            k += 1
        out.append(("class", line_of(text, m.start()), line_of(text, k)))
    defs = [line_of(text, m.start()) for m in
            re.finditer(rf"^[^\n;]*?(?<![\w:]){re.escape(short)}::~?\w+\s*\([^;]*?\)\s*(?:const\s*)?(?:override\s*)?\{{",
                        text, re.M)]
    if defs:
        out.append(("members", min(defs), max(defs)))
    return out


def references(short, texts, own_files, tables):
    """{path: (kind, matches)} of the files naming `short` (a whole word), by kind: own (declares or defines it),
    hook table, subclass (declares a class deriving from it), interim (names `shortLayout` / `shortFace` / adapter or
    thunk helpers of it), test, standalone, caller."""
    word = re.compile(rf"(?<![\w]){re.escape(short)}(?![\w])")
    interim = re.compile(rf"(?<![\w]){re.escape(short)}(?:Layout|\w*Face|Adapters|Thunks|Bodies)\b")
    derived = re.compile(rf"\b(?:class|struct)\s+\w+\s*(?:final\s*)?:[^;{{]*(?<![\w]){re.escape(short)}(?![\w])"
                         rf"[^;{{]*\{{")
    out = {}
    for path, text in texts.items():
        n = len(word.findall(text)) + len(interim.findall(text))
        if not n:
            continue
        if path in own_files:
            kind = "own"
        elif path in tables:
            kind = "hook table"
        elif derived.search(text):
            kind = "subclass"
        elif interim.search(text):
            kind = "interim"
        elif path.startswith("tests/"):
            kind = "test"
        elif path.startswith("standalone/"):
            kind = "standalone"
        else:
            kind = "caller"
        out[path] = (kind, n)
    return out


def checklist_lines(short, vtables, texts, paths=CHECKLIST):
    """{path: [(line number, line)]} of the checklist files' lines naming the class or one of its vtable RVAs. The
    group files of standalone/owned_statics/ appear only when a line does."""
    pats = [re.compile(rf"(?<![\w]){re.escape(short)}(?![\w])")]
    pats += [re.compile(rf"(?i)(?:0x0*|_)({int(v, 16):x})\b") for v in vtables]
    out = {}
    for path in paths:
        hits = [(k + 1, line.strip()) for k, line in enumerate(texts.get(path, "").splitlines())
                if any(p.search(line) for p in pats)]
        if hits or path in CHECKLIST:
            out[path] = hits
    return out


def shape_counts(files):
    """{file: shape.py row} (tools/shape.py --json; its cache makes a second run cheap), {} when it fails."""
    if not files:
        return {}
    try:
        text = subprocess.run([sys.executable, "-I", str(ROOT / "tools/shape.py"), "--json", *files], cwd=ROOT,
                              capture_output=True, text=True, check=True, timeout=600).stdout
    except (OSError, subprocess.SubprocessError):
        return {}
    rows = {}
    for line in text.splitlines():
        try:
            r = json.loads(line)
        except ValueError:
            continue
        if isinstance(r, dict) and "file" in r:
            rows[Path(r["file"]).as_posix().replace(ROOT.as_posix() + "/", "")] = r
    return rows


SHAPE_KEYS = ("slot", "offset", "vtstore", "original", "ph_uses", "ptrword", "freefn")


def shape_text(row):
    if not row:
        return "?"
    bad = [f"{k} {row[k]}" for k in SHAPE_KEYS if row.get(k)]
    return ", ".join(bad) or "clean"


# ---------------------------------------------------------------- what a conversion can break

TEST_HEAD = re.compile(r"^[ \t]*(?:[A-Z][A-Z0-9_]*_)?(?:DIFF_)?TEST\s*\(\s*(\w+)", re.M)
KVTABLE = re.compile(r"\bkVTable\b|GameAddress\s*\([^)\n]*VTable")
IMPACT = (("vtable", None),  # the class's vtable RVA(s); the pattern is built per class
          ("vtable", KVTABLE),
          ("bytes", re.compile(r"\bFirstDifference\b|\bmemcmp\s*\(|\bSameBytes\b|\bwords\s*\[\s*0\s*\]")),
          ("Construct", re.compile(r"\bConstruct\s*\(")),
          # A whole-object byte comparison (lane 261202i: the segment's WorldCompare and a destructor's bytes broke as
          # soon as our constructors stored our tables): it compares vtable words raw, so it is a candidate for
          # vtpair::SameByteVectors. Lines already through SameByteVectors are left out (test_impact).
          ("raw", re.compile(r"\b(?:memcmp|WorldCompare|FirstDifference|SameBytes|std::equal)\s*\(|"
                             r"\bbytes\s*[!=]=|[!=]=\s*\w+(?:\.|->)bytes\b")))
SAME_BYTE_VECTORS = re.compile(r"\bSameByteVectors\b")


def rva_pattern(rvas):
    """A regex matching any of `rvas` (hex text) as 0x... with any leading zeros, either case."""
    return re.compile(r"(?i)\b0x0*(?:" + "|".join(f"{int(v, 16):x}" for v in rvas) + r")\b") if rvas else None


def top_level_chunks(text):
    """[(start, end)] of the file-scope pieces of C++ `text`: each runs to a `;` or a closing `}` at depth 0 (comments,
    strings and character literals skipped), so a function, a struct or a DIFF_TEST body is one chunk."""
    out, depth, start, k, n = [], 0, 0, 0, len(text)
    while k < n:
        c = text[k]
        if c == "/" and text.startswith("//", k):
            k = text.find("\n", k)
            k = n if k < 0 else k
            continue
        if c == "/" and text.startswith("/*", k):
            k = text.find("*/", k + 2)
            k = n if k < 0 else k + 2
            continue
        if c in "\"'":
            j = k + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            k = j + 1
            continue
        if c == "#" and (k == 0 or text[k - 1] == "\n"):  # a preprocessor line (with continuations)
            while True:
                e = text.find("\n", k)
                if e < 0:
                    k = n
                    break
                more = text[k:e].rstrip("\r").endswith("\\")
                k = e + 1
                if not more:
                    break
            continue
        if c == "{":
            depth += 1
        elif c == "}":
            depth = max(depth - 1, 0)
            if depth == 0:
                out.append((start, k + 1))
                start = k + 1
        elif c == ";" and depth == 0:
            out.append((start, k + 1))
            start = k + 1
        k += 1
    if start < n:
        out.append((start, n))
    return out


def test_impact(short, vtables, texts):
    """{(path, test name): [(line, kind)]}: the lines of tests/ that a real-class conversion of `short` can break
    (vtable RVA, kVTable / GameAddress(...VTable...), raw object bytes, Construct( calls; "raw": a whole-object byte
    comparison not already through vtpair::SameByteVectors), in the DIFF_TESTs and the file-scope helpers (one
    "(helpers)" entry per file) that name the class or one of its vtables."""
    word = re.compile(rf"(?<![\w]){re.escape(short)}(?![\w])")
    vt = rva_pattern(vtables)
    pats = [(kind, pat or vt) for kind, pat in IMPACT if pat or vt]
    own_vtable = re.compile(rf"(?<![\w]){re.escape(short)}(?:Layout|\w*Face)?(?![\w])")
    out = {}
    for path, text in texts.items():
        if not path.startswith("tests/") or not (word.search(text) or (vt and vt.search(text))):
            continue
        for lo, hi in top_level_chunks(text):
            chunk = text[lo:hi]
            if not (word.search(chunk) or (vt and vt.search(chunk))):
                continue
            head = TEST_HEAD.search(chunk)
            first = line_of(text, lo)
            hits = []
            for k, line in enumerate(chunk.split("\n")):
                # Outside a DIFF_TEST (a table of every class's vtable), a kVTable line counts only when it names this
                # class (or its interim Layout / Face).
                kinds = [kind for kind, pat in pats if pat.search(line)
                         and (head or pat is not KVTABLE or own_vtable.search(line))
                         and (kind != "raw" or not SAME_BYTE_VECTORS.search(line))]
                if kinds:
                    hits.append((first + k, "/".join(dict.fromkeys(kinds))))
            if hits:
                out.setdefault((path, head.group(1) if head else "(helpers)"), []).extend(hits)
    return out


def class_rvas(cls, db):
    """The RVAs of a class's own slots: its vtable entries and their followed bodies, less those of its bases' vtables
    (inherited) and pure ones."""
    def rvas(c):
        out = set()
        for vt in c.get("vftables", []):
            for e in vt["entries"]:
                entry = int(e, 16)
                out.update((entry, db.body_of(entry)))
        return out
    inherited = set().union(*(rvas(db.classes[b]) for b in cls.get("bases", []) if b in db.classes))
    return {r for r in rvas(cls) - inherited if not db.pure(r)}


def match_impact(name, short, files, rvas, status, root=ROOT):
    """[(rva, name, src, why)]: the `"verify": "match"` rows a conversion must keep matching: those whose src is one
    of the class files, and those on the class's RVAs or `short::` members whose src is another (an old or duplicate
    path) or no longer exists."""
    files = set(files)
    member = re.compile(rf"^(?:{re.escape(name)}|{re.escape(short)})::")
    out = []
    for rva, row in status.items():
        if row.get("verify") != "match":
            continue
        src = row.get("src") or ""
        ours = int(rva, 16) in rvas or bool(member.match(row.get("name") or ""))
        if src in files:
            why = "class file"
        elif ours and src and not (Path(root) / src).exists():
            why = "missing path"
        elif ours:
            why = "other path"
        else:
            continue
        out.append((rva, row.get("name") or "?", src, why))
    return sorted(out, key=lambda r: (r[3] != "class file", r[2], int(r[0], 16)))


PROGRAMS = ("gmdc_decode", "render_object", "pixelformat_check")


def map_dirs():
    dirs = [ROOT / "build" / "Release"]
    main = tsdb.main_root() / "build" / "Release"
    return dirs + ([main] if main != dirs[0] else [])


def cmake_sources(text):
    """{program: [source]} of the PROGRAMS' add_executable lists in CMakeLists.txt text."""
    out = {}
    for m in re.finditer(r"add_executable\(\s*(\w+)([^)]*)\)", text):
        if m.group(1) in PROGRAMS:
            out[m.group(1)] = [s for s in m.group(2).split() if "/" in s or s.endswith((".cpp", ".h"))]
    return out


class Linkage:
    """Which standalone programs link a class: their .map (build/Release, here or in the main checkout) when built,
    else their CMake source list. Read once for all classes."""

    def __init__(self, dirs=None, cmake_text=None):
        self.maps = {}
        for prog in PROGRAMS:
            for d in dirs if dirs is not None else map_dirs():
                p = Path(d) / f"{prog}.map"
                if p.is_file():
                    self.maps[prog] = (p, p.read_text(encoding="utf-8", errors="replace").splitlines())
                    break
        if cmake_text is None:
            cm = ROOT / "CMakeLists.txt"
            cmake_text = cm.read_text(encoding="utf-8", errors="replace") if cm.is_file() else ""
        self.sources = cmake_sources(cmake_text)

    def of(self, short, files):
        """[(program, text)] for one class."""
        # The class as a mangled scope: ?Get@cFoo@@, ?Get@cFoo@n@@, and its special members ??0cFoo@@, ??_7cFoo@@.
        pat = re.compile(rf"(?:@|\?\?_?[0-9A-Z]){re.escape(short)}@")
        out = []
        for prog in PROGRAMS:
            listed = [s for s in self.sources.get(prog, []) if s in files]
            if prog in self.maps:
                path, lines = self.maps[prog]
                hits = [line.split() for line in lines if pat.search(line)]
                objs = sorted({h[-1].split(":")[-1] for h in hits if len(h) >= 4})
                text = (f"links ({len(hits)} symbol(s); {', '.join(objs[:3])}{' ...' if len(objs) > 3 else ''})"
                        if hits else "not linked") + f" [{path.parent.parent.name}/{path.parent.name}/{path.name}]"
            elif listed:
                text = f"source listed ({', '.join(listed)}); no map, not built"
            else:
                text = "no map (not built here); not in its source list" if prog in self.sources else "no map"
            out.append((prog, text))
        return out


# ---------------------------------------------------------------- trivial bodies in slots.txt

# The folded bodies the slots name most, for runs without the image (tools/facedigest.py) to decode them.
KNOWN_BODIES = {0x140fe0: "bare ret", 0x147480: "returns 0", 0x144910: "returns 1", 0x1477b0: "returns 1, ret 8",
                0x148fb0: "AddRef (increments a field)", 0x149cf0: "returns field +0x10",
                0x145770: "returns field +0xc"}


def _ret(i):
    return f", ret {int(i.op_str, 0)}" if i.op_str else ""


def body_note(ins):
    """A few words for a trivial body (bare ret, returns 0 / 1 / this / this+N / field +N, increments field +N: an
    AddRef), from its decoded instructions; None for anything longer or with a call."""
    if not ins:
        return None
    end = next((k for k, i in enumerate(ins) if i.mnemonic == "ret"), None)
    if end is None or end > 3 or any(i.mnemonic in ("call", "jmp") or i.mnemonic.startswith("j") for i in ins[:end]):
        return None
    ret = _ret(ins[end])
    ops = [(i.mnemonic, i.op_str.replace(" ", "")) for i in ins[:end]]
    if not ops:
        return "bare ret" + ret
    num = r"(0x[0-9a-f]+|\d+)"
    field = rf"(?:dword|word|byte)ptr\[ecx(?:\+{num})?\]"
    for m, op in ops:  # an increment of a field (inc / add 1, possibly through eax) is an AddRef
        f = re.fullmatch(field + r"(?:,1)?", op)
        if m == "inc" and f or m == "add" and f and op.endswith(",1"):
            return f"increments field +{int(f.group(1) or '0', 0):#x}" + ret
    if len(ops) != 1:
        if len(ops) == 3 and ops[1] in (("inc", "eax"), ("add", "eax,1")) and ops[0][1].startswith("eax,") \
                and ops[2][1].endswith(",eax") and ops[0][1][4:] == ops[2][1][:-4]:
            f = re.fullmatch(field, ops[2][1][:-4])
            if f:
                return f"increments field +{int(f.group(1) or '0', 0):#x}" + ret
        return None
    m, op = ops[0]
    if m == "xor" and op in ("eax,eax", "al,al"):
        return "returns 0" + ret
    k = re.fullmatch(rf"(?:eax|ax|al),(-?{num})", op)
    if m == "mov" and k:
        return f"returns {int(k.group(1), 0)}" + ret
    if (m, op) == ("mov", "eax,ecx"):
        return "returns this" + ret
    f = re.fullmatch(rf"(?:eax|ax|al),{field}", op)
    if m in ("mov", "movzx") and f:
        return f"returns field +{int(f.group(1) or '0', 0):#x}" + ret
    f = re.fullmatch(rf"eax,\[ecx\+{num}\]", op)
    if m == "lea" and f:
        return f"returns this+{int(f.group(1), 0):#x}" + ret
    return None


# ---------------------------------------------------------------- one class

def folded_differs(shared, body, slot, base_face, pure):
    """The base face's body at `slot` when a folded / shared slot body differs from it, else None (no base face, a new
    slot, the base leaves it pure, or the same body). Lane 261202i: cPreloadedRecord's +4 slots 6 / 7 are folded
    bodies shared with cRAMShadowRecord, not the base's Close / Abort, so the real class needs overrides there."""
    if not shared or base_face is None or slot >= len(base_face):
        return None
    base = base_face[slot]
    return None if base == body or pure(base) or pure(body) else base


def short_label(name):
    """A db name without its trailing note: `cX::Skip (slot 3: marks ...)` -> `cX::Skip`, `ReturnTrue: al = 1` ->
    `ReturnTrue`."""
    return re.split(r"\s+\(|:\s", name, maxsplit=1)[0].strip() or name


NO_BASE_AUDIT = "0 base-compared slot(s) (no base face; base comparison unavailable)"


class ClassFacts:
    def __init__(self, name, db, texts, rows):
        self.name, self.db = name, db
        self.short = slotaudit.short_name(name)
        self.cls = db.classes[name]
        code = {p: slotaudit.expand_class_macros(t) for p, t in texts.items()
                if p.startswith("src/") and not p.startswith("src/hook/tables/")}
        tables = {p: t for p, t in texts.items() if p.startswith("src/hook/tables/")}
        self.files = slotaudit.class_files(self.short, code)
        self.ranges = {p: class_ranges(self.short, code[p]) for p in self.files}
        self.rows = rows
        self.hook_tables = sorted({path for _, _, repl, path in rows if slotaudit.names_class(repl, self.short)})
        self.vtables = [vt["rva"] for vt in self.cls.get("vftables", [])]
        self.faces, self.findings = ([], []) if not self.vtables else \
            slotaudit.class_findings(name, db.classes, db.body_of, db.pure)
        self.verdicts = [(f, slotaudit.account(f, self.short, self.files, code, rows, db.name)) for f in self.findings]
        own = set(self.files)
        self.refs = references(self.short, texts, own, set(tables))
        groups = sorted(p for p in texts if p.startswith(OWNED_GROUPS))
        self.checklist = checklist_lines(self.short, self.vtables, texts, (*CHECKLIST, *groups))
        self.tests = test_impact(self.short, self.vtables, texts)
        self.matches = match_impact(name, self.short, self.files, class_rvas(self.cls, db), db.status)
        self.folded_overrides = []  # [(face offset, slot, body, base body)], filled by slot_lines

    def bases(self):
        return self.cls.get("bases", [])

    def nearest_base(self):
        b = self.bases()
        return b[0] if b else None

    def hooks_at(self, *rvas):
        return [(n, p) for n, r, _, p in self.rows if r in rvas]

    def slot_lines(self):
        """The slots.txt section of the class."""
        db = self.db
        out = [f"## {self.name}" + (f" (size {self.size_text()})" if db.sizes.get(self.short) else "")
               + (f", bases {' > '.join(self.bases())}" if self.bases() else ", no bases")]
        if not self.vtables:
            out.append("  (no vtables in db/classes.jsonl)")
            return out
        own = {(f["face"], f["slot"]): f for f in self.findings}
        for face, vt in zip(self.faces, self.cls["vftables"]):
            pair = (f"<- {face['base']} +{face['base_offset']} ({face['base_rva']})" if face["base"]
                    else "<- no base face (new)")
            out.append(f"face +{vt['offset']} vtable {vt['rva']}, {len(vt['entries'])} slots {pair}")
            base_face = None
            if face["base"]:
                bvt = next(v for v in db.classes[face["base"]]["vftables"] if v["rva"] == face["base_rva"])
                base_face = [db.body_of(int(e, 16)) for e in bvt["entries"]]
            seen = {}
            for s, e in enumerate(vt["entries"]):
                entry = int(e, 16)
                body = db.body_of(entry)
                full = db.name(body) or "?"
                name = short_label(full)
                if db.pure(body):
                    state = "pure"
                elif (vt["offset"], s) in own:
                    state = "own"
                elif base_face is not None and s < len(base_face) and base_face[s] == body:
                    state = "inherited"
                elif base_face is None:
                    state = "own (new face)"
                elif s >= len(base_face):
                    state = "new"
                else:
                    state = "fills pure"  # the base leaves it pure: slotaudit skips it
                if body in seen and not db.pure(body):
                    state += f" =slot{seen[body]}"
                seen.setdefault(body, s)
                if "shared_vf_" in full:
                    state += " folded"
                shared = db.shared(entry, full)
                note = db.note(body) if shared else None
                differs = folded_differs(shared, body, s, base_face, db.pure)
                if differs is not None:
                    self.folded_overrides.append((vt["offset"], s, body, differs))
                flag = (f" folded body differs from base {short_label(db.name(differs) or '?')} ({differs:#x}): "
                        "needs an override;" if differs is not None else "")
                st = db.status.get(hex(body), {}).get("status")
                hooks = self.hooks_at(entry, body)
                hook = "; ".join(f"hook {n} ({Path(p).name})" for n, p in hooks[:2]) + \
                    (f" +{len(hooks) - 2}" if len(hooks) > 2 else "")
                where = f"{entry:#x}" + (f"->{body:#x}" if body != entry else "")
                out.append(f"  {s:3} {where:<19} {state:<21} {name[:58]:<58} "
                           f"{('[' + st + ']') if st else '[-]':<17}"
                           + (f" body: {note};" if note else "") + flag + f" {hook}".rstrip())
        ok = sum(1 for _, why in self.verdicts if why)
        if not any(face["base"] for face in self.faces):
            out.append(f"slotaudit: {NO_BASE_AUDIT}")
            return out
        out.append(f"slotaudit: {len(self.findings)} own slot(s), {ok} accounted, {len(self.findings) - ok} unaccounted")
        for f, why in self.verdicts:
            out.append(f"  {'ok   ' if why else 'ERROR'} +{f['face']} slot {f['slot']}: {f['target']:#x} "
                       f"({db.name(f['target']) or '?'}) over {slotaudit.short_name(f['base'])}'s {f['base_target']:#x}"
                       + (f": {why}" if why else ": unaccounted"))
        return out

    def size_text(self):
        size = self.db.sizes.get(self.short)
        return f"{size:#x}" if isinstance(size, int) else "?"

    def status_counts(self):
        """Counter of the statuses of the class's distinct non-pure slot bodies ('no status' when it has none)."""
        c = Counter()
        seen = set()
        for vt in self.cls.get("vftables", []):
            for e in vt["entries"]:
                body = self.db.body_of(int(e, 16))
                if body in seen or self.db.pure(body):
                    continue
                seen.add(body)
                c[self.db.status.get(hex(body), {}).get("status", "no status")] += 1
        return c


# ---------------------------------------------------------------- constructors, destructors, factories

MAX_WRITERS_PER_CLASS = 12     # vtable writers packed per class (a base's constructor inlined into many derived ones)
MAX_FACTORIES_PER_WRITER = 4   # creator wrappers packed per constructor
FACTORY_MAX_BYTES = 0x140      # a creator wrapper is `operator new` + constructor call + a few stores
FACTORY_MAX_CALLEES = 8
ALLOCATOR = re.compile(r"(?i)operator[ _]?new|alloc|\bnew\b")


class Creator(namedtuple("Creator", "rva kind cls detail")):
    """A function packed beside the vtable slots: kind 'ctor/dtor' (writes the class's vtable) or 'factory'."""


def load_relocations():
    """{value: [site RVAs]} of the unpacked image's HIGHLOW relocations (callers.Image), {} when it is unavailable."""
    try:
        import callers
        return callers.Image().relocations()
    except Exception as e:  # noqa: BLE001 (no unpacked image / pefile: no discovery)
        print(f"dossier: constructor discovery skipped ({e.__class__.__name__}: {e})", file=sys.stderr)
        return {}


def discover_creators(classes, relocs, funcs, names=None, status=None):
    """The constructors, destructors and 1-hop factories of `classes`, as ([Creator], [truncation notes]).

    classes: [(short name, [vtable RVA ints])]. relocs: {value: [site]} (load_relocations). funcs: {rva int: db record
    with size, name, callees}. names: {rva int: name}. status: {hex rva: status entry}. A function that stores one of a
    class's vtable addresses is a constructor or destructor of it (or of a derived class that inlined it). A factory
    is a small function that calls such a writer and an allocator, and nothing much else. Functions that are already
    ours are left out; pass them anyway to callers that need the full set (they are still the roots of the hop)."""
    names, status = names or {}, status or {}
    starts = sorted(funcs)

    def func_at(site):
        i = bisect.bisect_right(starts, site) - 1
        if i >= 0 and site < starts[i] + max(funcs[starts[i]].get("size", 0), 1):
            return starts[i]
        return None

    def name_of(rva):
        return names.get(rva) or funcs.get(rva, {}).get("name") or ""

    callers_of = {}
    for rva, f in funcs.items():
        for c in f.get("callees", ()):
            if isinstance(c, str) and c.startswith("0x"):
                callers_of.setdefault(int(c, 16), set()).add(rva)

    def ours(rva):
        return status.get(hex(rva), {}).get("status") in tsdb.OURS

    out, notes, seen = [], [], set()
    for short, vts in classes:
        writes = {}  # writer -> vtables of the class it stores
        for vt in vts:
            for site in relocs.get(vt, ()):
                fn = func_at(site)
                if fn is not None:
                    writes.setdefault(fn, set()).add(vt)
        ranked = sorted(writes, key=lambda w: (-len(writes[w]), funcs[w].get("size", 0), w))
        if len(ranked) > MAX_WRITERS_PER_CLASS:
            notes.append(f"{short}: {len(ranked)} vtable writers, kept the first {MAX_WRITERS_PER_CLASS} "
                         "(most vtables stored, then smallest)")
            ranked = ranked[:MAX_WRITERS_PER_CLASS]
        for w in sorted(ranked):
            if w not in seen and not ours(w):
                seen.add(w)
                out.append(Creator(w, "ctor/dtor", short,
                                   f"stores {', '.join(f'{v:#x}' for v in sorted(writes[w]))}"))
            wrappers = []
            for caller in sorted(callers_of.get(w, ())):
                f = funcs[caller]
                callees = [int(c, 16) for c in f.get("callees", ()) if isinstance(c, str) and c.startswith("0x")]
                if (caller in writes or f.get("size", 0) > FACTORY_MAX_BYTES or len(callees) > FACTORY_MAX_CALLEES
                        or not any(ALLOCATOR.search(name_of(c)) for c in callees)):
                    continue
                wrappers.append(caller)
            if len(wrappers) > MAX_FACTORIES_PER_WRITER:
                notes.append(f"{short}: {len(wrappers)} factory-shaped callers of {w:#x}, kept the first "
                             f"{MAX_FACTORIES_PER_WRITER}")
                wrappers = wrappers[:MAX_FACTORIES_PER_WRITER]
            for caller in wrappers:
                if caller not in seen and not ours(caller):
                    seen.add(caller)
                    out.append(Creator(caller, "factory", short, f"calls {w:#x} and an allocator"))
    return out, notes


def creator_lines(creators, notes, skipped=None):
    """README lines for the discovered creators ([] when there is nothing to say)."""
    if skipped:
        return [f"- constructors, destructors and factories: not looked up ({skipped})"]
    out = [f"- constructors, destructors and factories not yet ours: {len(creators)} added to the pack "
           "(vtable writers, and small allocator + constructor wrappers around them)"]
    out += [f"  - `{c.rva:#x}` {c.kind} of {c.cls}: {c.detail}" for c in creators]
    out += [f"  - note: {n}" for n in notes]
    return out


# ---------------------------------------------------------------- output

MAX_TESTS, MAX_MATCHES = 20, 12


POSITIONAL_RVA = re.compile(r"0[xX][0-9a-fA-F]+")


def parse_rvas(raw):
    """Parse --rvas tokens (space- or comma-separated 0x... hex strings) into deduplicated ints."""
    out = []
    for tok in raw or ():
        for part in tok.split(","):
            part = part.strip()
            if not part:
                continue
            if not POSITIONAL_RVA.fullmatch(part):
                raise ValueError(f"{part}: not an RVA (0x...)")
            out.append(int(part, 16))
    return list(dict.fromkeys(out))


def open_slot_rvas(facts, lp_db=None):
    """Distinct non-pure slot bodies across `facts` that are not ours yet (and not library if lp_db is given)."""
    out, seen = [], set()
    for f in facts:
        for vt in f.cls.get("vftables", []):
            for e in vt["entries"]:
                body = f.db.body_of(int(e, 16))
                if body in seen or f.db.pure(body):
                    continue
                seen.add(body)
                st = f.db.status.get(hex(body), {}).get("status")
                if st in tsdb.OURS:
                    continue
                if lp_db is not None and lp_db.is_library(body):
                    continue
                out.append(body)
    return out


def all_slot_rvas(facts):
    """All distinct non-pure slot bodies across `facts`."""
    out, seen = [], set()
    for f in facts:
        for vt in f.cls.get("vftables", []):
            for e in vt["entries"]:
                body = f.db.body_of(int(e, 16))
                if body in seen or f.db.pure(body):
                    continue
                seen.add(body)
                out.append(body)
    return out


def select_pack_targets(facts, extra_rvas=(), *, with_pack=False, no_pack=False, lp_db=None, creators=()):
    """Decide which RVAs to include in pack.txt (empty list means skip pack generation). `creators` are the
    discovered constructor/destructor/factory RVAs (library code among them is dropped when lp_db is given)."""
    if no_pack:
        return []
    open_rvas = open_slot_rvas(facts, lp_db=lp_db)
    if lp_db is not None:
        creators = [r for r in creators if not lp_db.is_library(r)]
    head = list(dict.fromkeys(list(extra_rvas) + list(creators)))
    if head:
        return list(dict.fromkeys(head + open_rvas))
    if open_rvas:
        return open_rvas
    if with_pack:
        return all_slot_rvas(facts)
    return []


def pack_readme_lines(pack_info):
    """Markdown section for README.md summarizing pack.txt, decomp/<rva>.c, and disasm/<rva>.txt."""
    out = ["", "## Pack & decompilation", ""]
    out.append(f"- `pack.txt`: {len(pack_info['targets'])} target(s), {pack_info['total_bytes']} B "
               f"({pack_info['pack_lines']} lines) — callees, slot calls, image facts, and callers to switch "
               "(`tools/lanepack.py`)")
    if "creators" in pack_info:
        out += creator_lines(pack_info["creators"], pack_info.get("creator_notes", ()), pack_info.get("creators_skipped"))
    if pack_info.get("no_decomp"):
        out.append("- `decomp/` and `disasm/`: skipped (`--no-decomp`)")
        return out
    if pack_info["wanted"]:
        out.append(f"- `decomp/<rva>.c`: {len(pack_info['decomp_files'])} of {len(pack_info['wanted'])} file(s) "
                   "written (`tools/ghidra.py decompile --callees <rva>`)")
        for r, kind, sz, nlines, rname in pack_info["decomp_files"]:
            out.append(f"  - `decomp/{r:#x}.c` ({kind}, {sz} B, {nlines} lines): {rname}")
        if pack_info.get("tiny"):
            note = _lanepack.tiny_note(pack_info["tiny_limit"])
            out.append(f"  - {len(pack_info['tiny'])} function(s) {note}: "
                       + ", ".join(f"`disasm/{r:#x}.txt`" for r in pack_info["tiny"]))
        if pack_info.get("cache_hits"):
            out.append(f"  - {pack_info['cache_hits']} of them reused from `local/decomp-cache/` "
                       "(`--no-cache` asks Ghidra again)")
        if pack_info["missing_decomp"]:
            out.append(f"  - ({pack_info['missing_decomp']} of {len(pack_info['wanted'])} not written: "
                       "Ghidra server did not answer)")
        if pack_info.get("capped_callees"):
            cap = pack_info.get("max_callees", 40)
            out.append(f"- note: small-callee materialization capped at {cap} "
                       f"({pack_info['capped_callees']} more <= {pack_info.get('small', 400)} B callee(s) omitted; "
                       "pass `--max-callees N` to raise)")
        if pack_info["disasm_count"]:
            out.append(f"- `disasm/<rva>.txt`: {pack_info['disasm_count']} file(s) (`tools/disasm.py <rva>`)")
    else:
        out.append("- `decomp/` and `disasm/`: none needed (all pack targets are already ours or library)")
    return out


def open_ancestor_bases(facts, lp_db=None):
    """[(base_name, open_count, open_bytes)] for ancestor bases outside `facts` that still have non-pure, non-library
    slots not yet ours."""
    included = {f.name for f in facts}
    seen_bases = set()
    out = []
    for f in facts:
        db = f.db
        for base in f.bases():
            if base in included or base in seen_bases or base not in db.classes:
                continue
            seen_bases.add(base)
            bcls = db.classes[base]
            seen_bodies = set()
            open_count, open_bytes = 0, 0
            for vt in bcls.get("vftables", []):
                for e in vt["entries"]:
                    body = db.body_of(int(e, 16))
                    if body in seen_bodies or db.pure(body):
                        continue
                    seen_bodies.add(body)
                    st = db.status.get(hex(body), {}).get("status")
                    if st in tsdb.OURS:
                        continue
                    if lp_db is not None and lp_db.is_library(body):
                        continue
                    open_count += 1
                    open_bytes += db.funcs.get(hex(body), {}).get("size", 0)
            if open_count:
                out.append((base, open_count, open_bytes))
    return out


parse_not_ours_yet = _lanepack.parse_not_ours_yet
bottom_up_summary = _lanepack.bottom_up_summary


MAX_INCOMING = 40


def dossier_targets(facts, targets=()):
    """The RVAs the dossier is about: the pack's targets and every non-pure slot body of its classes."""
    return set(targets) | set(all_slot_rvas(facts))


def incoming_calls(facts, targets, entries=None, **kw):
    """[(file, entry, declared rva, target rva)] of the callers outside the dossier's classes and targets whose
    original_calls name a target: origcalls.py --stale lists each of them once the target is ours."""
    entries = tsdb.status_entries() if entries is None else entries
    own = {hex(t) for t in targets}
    member = re.compile("|".join(rf"(?<![\w]){re.escape(f.short)}::" for f in facts)) if facts else None
    return [hit for hit in origcalls.incoming_declarations(entries, targets, **kw)
            if origcalls.norm(hit[1]["rva"]) not in own
            and not (member and member.search(str(hit[1].get("name") or "")))]


def incoming_lines(incoming):
    """README.md's section on incoming_calls."""
    out = ["", "## Callers that still list a target in `original_calls`", ""]
    if not incoming:
        return out + ["- none outside this dossier"]
    out.append(f"- {len(incoming)} declaration(s) will trigger `tools/origcalls.py --stale` once the target is ours: "
               "switch the call site to ours and drop the declaration in the same lane")
    for f, e, c, t in incoming[:MAX_INCOMING]:
        via = f" (thunk -> `{t}`)" if c != t else ""
        out.append(f"  - [ ] `{c}`{via} <- `{origcalls.norm(e['rva'])}` {short_label(e.get('name') or '?')[:70]} "
                   f"[{e.get('status')}] `{e.get('src') or '-'}` ({f})")
    if len(incoming) > MAX_INCOMING:
        out.append(f"  - +{len(incoming) - MAX_INCOMING} more")
    return out


def readme(facts, shapes, lane=None, linkage=None, pack_info=None, open_bases=(), incoming=None):
    subject = ", ".join(f.short for f in facts) if facts else f"{len(pack_info['targets'])} RVA(s)" if pack_info else ""
    out = [f"# Lane dossier{' for ' + lane if lane else ''}: {subject}", ""]
    bu_md, _ = bottom_up_summary(
        open_bases,
        pack_info.get("not_ours", ()) if pack_info else (),
        small=pack_info.get("small", 400) if pack_info else 400,
        materialized=(None if (not pack_info or pack_info.get("no_decomp"))
                      else pack_info.get("materialized_callees")),
        tiny=pack_info.get("tiny", ()) if pack_info else (),
    )
    if facts:
        out += ["Generated by `tools/dossier.py` from db/ and the tree; slots in `slots.txt`"
                + (" and pack in `pack.txt`." if pack_info else ".")
                + " Read the line ranges below, not whole files."]
        out += bu_md
        out += ["",
                "## Classes", "",
                "| Class | Vtable(s) | Nearest base | Size | Slot status | Files | Hook tables |",
                "|---|---|---|---|---|---|---|"]
    else:
        out += ["Generated by `tools/dossier.py` from db/ and the tree"
                + ("; pack in `pack.txt`." if pack_info is not None else ".")]
        out += bu_md
        if incoming is not None:
            out += incoming_lines(incoming)
        if pack_info is not None:
            out += pack_readme_lines(pack_info)
        return out
    for f in facts:
        vts = ", ".join(f"`{vt['rva']}`+{vt['offset']}" for vt in f.cls.get("vftables", [])) or "(none)"
        counts = ", ".join(f"{k} {n}" for k, n in sorted(f.status_counts().items())) or "-"
        files = "<br>".join(f"`{p}`" for p in f.files) or "(none found)"
        tables = "<br>".join(f"`{Path(p).name}`" for p in f.hook_tables) or "-"
        out.append(f"| `{f.name}` | {vts} | {f.nearest_base() or '-'} | {f.size_text()} | {counts} | {files} | "
                   f"{tables} |")
    out += ["", "## Where each class lives (line ranges) and shape.py counts", ""]
    for f in facts:
        out.append(f"- **{f.short}** (bases: {' > '.join(f.bases()) or 'none'})")
        for p in f.files + [t for t in f.hook_tables if t not in f.files]:
            rng = ", ".join(f"{k} {a}-{b}" for k, a, b in f.ranges.get(p, []))
            out.append(f"  - `{p}`" + (f" ({rng})" if rng else "") + f": shape {shape_text(shapes.get(p))}")
    out += ["", "## References (src/, standalone/, tests/; matches per file)", ""]
    order = ("own", "hook table", "subclass", "interim", "caller", "standalone", "test")
    for f in facts:
        out.append(f"- **{f.short}**: {len(f.refs)} file(s)")
        for kind in order:
            hits = sorted((p, n) for p, (k, n) in f.refs.items() if k == kind)
            if hits:
                out.append(f"  - {kind}: " + ", ".join(f"`{p}` {n}" for p, n in hits))
    if incoming is not None:
        out += incoming_lines(incoming)
    out += ["", "## Checklist (vtable pairs and owned statics)", ""]
    for f in facts:
        for path, hits in f.checklist.items():
            if hits:
                for n, line in hits[:6]:
                    out.append(f"- [ ] {f.short}: `{path}:{n}` `{line[:110]}`")
                if len(hits) > 6:
                    out.append(f"- [ ] {f.short}: `{path}` +{len(hits) - 6} more lines")
            else:
                hint = ("add one if our objects store this class's vtable" if path == CHECKLIST[0] else
                        f"if the class owns a game static, define it in the group's own `{OWNED_GROUPS}<group>.cpp`")
                out.append(f"- [ ] {f.short}: no line in `{path}` ({hint})")
    out += ["", "## Folded bodies that differ from the base's slot (each needs an override in the real class)", ""]
    for f in facts:
        if not f.folded_overrides:
            out.append(f"- **{f.short}**: none")
        for off, slot, body, base in f.folded_overrides:
            out.append(f"- [ ] {f.short} +{off} slot {slot}: folded body `{body:#x}` "
                       f"({short_label(f.db.name(body) or '?')}) differs from base `{base:#x}` "
                       f"({short_label(f.db.name(base) or '?')}): needs an override")
    out += ["", "## Test impact (tests/ lines a conversion can break: vtable, raw bytes, Construct()", ""]
    for f in facts:
        if not f.tests:
            out.append(f"- **{f.short}**: no DIFF_TEST names it with a vtable, raw-byte or Construct( line")
            continue
        out.append(f"- **{f.short}**: {len(f.tests)} test(s) or helper group(s)")
        for (path, test), hits in sorted(f.tests.items())[:MAX_TESTS]:
            lines = ", ".join(f"{n} {k}" for n, k in hits[:8]) + (f" +{len(hits) - 8}" if len(hits) > 8 else "")
            out.append(f"  - `{path}` {test}: {lines}")
        if len(f.tests) > MAX_TESTS:
            out.append(f"  - +{len(f.tests) - MAX_TESTS} more test(s)")
        raw = [(path, test, n) for (path, test), hits in sorted(f.tests.items()) for n, k in hits
               if "raw" in k.split("/")]
        if raw:
            out.append(f"  - raw object-byte / vtable-word comparisons ({len(raw)}): candidates for "
                       "`vtpair::SameByteVectors` once our constructors store our tables")
            for path, test, n in raw[:MAX_TESTS]:
                out.append(f"    - [ ] `{path}:{n}` {test}")
            if len(raw) > MAX_TESTS:
                out.append(f"    - +{len(raw) - MAX_TESTS} more")
    out += ["", "## Byte-match impact (`\"verify\": \"match\"` rows to rerun tools/archive/matchcheck.py on)", ""]
    for f in facts:
        if not f.matches:
            out.append(f"- **{f.short}**: none")
            continue
        out.append(f"- **{f.short}**: {len(f.matches)} row(s)")
        for rva, name, src, why in f.matches[:MAX_MATCHES]:
            out.append(f"  - `{rva}` {short_label(name)[:60]} (`{src}`" + ("" if why == "class file" else f", {why}")
                       + ")")
        if len(f.matches) > MAX_MATCHES:
            out.append(f"  - +{len(f.matches) - MAX_MATCHES} more")
    if linkage is not None:
        out += ["", "## Standalone program linkage", ""]
        for f in facts:
            out.append(f"- **{f.short}**: " + "; ".join(f"{prog} {text}" for prog, text in
                                                        linkage.of(f.short, set(f.files))))
    unacc = [(f.short, v[0]) for f in facts for v in f.verdicts if not v[1]]
    unavailable = [fact.short for fact in facts if fact.faces and not any(face["base"] for face in fact.faces)]
    if unavailable and len(unavailable) == len(facts):
        out += ["", f"## slotaudit: {NO_BASE_AUDIT}", ""]
    else:
        out += ["", f"## slotaudit: {sum(len(f.findings) for f in facts)} own slot(s), {len(unacc)} unaccounted", ""]
        out += [f"- {name}: {NO_BASE_AUDIT}" for name in unavailable]
    for short, v in unacc:
        out.append(f"- {short} +{v['face']} slot {v['slot']}: `{v['target']:#x}` over `{v['base_target']:#x}`")
    if pack_info is not None:
        out += pack_readme_lines(pack_info)
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("classes", nargs="*")
    ap.add_argument("--out", help="write dossier files into this directory (default: local/dossiers/<lane> if --lane is set, else stdout)")
    ap.add_argument("--lane", help="lane id (sets title, and defaults --out to local/dossiers/<lane>)")
    ap.add_argument("--rvas", nargs="+", help="explicit target RVAs (0x...) to include in pack.txt alongside class dossier")
    ap.add_argument("--no-pack", action="store_true", help="structuring only: emit README.md and slots.txt, skip pack/decomp")
    ap.add_argument("--with-pack", action="store_true", help="always emit pack.txt even if all class slots are already ours")
    ap.add_argument("--no-decomp", action="store_true", help="emit pack.txt without decomp/<rva>.c or disasm/<rva>.txt")
    ap.add_argument("--no-cache", action="store_true",
                    help="ask Ghidra for every function: neither read nor write local/decomp-cache/")
    ap.add_argument("--no-slots", action="store_true", help="skip vtable-slot calls in pack (no Ghidra server call)")
    ap.add_argument("--no-facts", action="store_true", help="skip image facts line in pack")
    ap.add_argument("--depth", type=int, default=3, help="pack expansion depth for small open callees (default 3)")
    ap.add_argument("--small", type=int, default=400, help="pack size limit for callee expansion (default 400)")
    ap.add_argument("--max-callees", type=int, default=40,
                    help="cap transitive <= --small callee expansion, facts lines, and decomp/disasm materialization (default 40)")
    ap.add_argument("--fakes", action="store_true", help="list test files naming each ours callee in pack.txt")
    ap.add_argument("--no-ctors", action="store_true",
                    help="pack only vtable slots and --rvas: skip constructor/destructor/factory discovery")
    ap.add_argument("--no-image", action="store_true", help="don't follow thunks in the unpacked image")
    ap.add_argument("--no-shape", action="store_true", help="skip the shape.py counts")
    args = ap.parse_args(argv)

    class_args, pos_rvas = [], []
    for tok in args.classes:
        if POSITIONAL_RVA.fullmatch(tok):
            pos_rvas.append(tok)
        else:
            class_args.append(tok)
    try:
        extra_rvas = parse_rvas([*pos_rvas, *(args.rvas or ())])
    except ValueError as e:
        print(f"dossier: {e}", file=sys.stderr)
        return 2
    if not class_args and not extra_rvas:
        print("dossier: pass at least one class name or --rvas 0x...", file=sys.stderr)
        return 2

    out_dir = None
    if args.out:
        out_dir = Path(args.out)
    elif args.lane:
        if not re.fullmatch(r"[\w.-]+", args.lane):
            print(f"dossier: --lane {args.lane}: a folder name (letters, digits, . _ -)", file=sys.stderr)
            return 2
        out_dir = tsdb.main_root() / "local" / "dossiers" / args.lane

    if (extra_rvas or args.with_pack) and args.no_pack:
        print("dossier: --rvas/--with-pack cannot be combined with --no-pack", file=sys.stderr)
        return 2
    if (extra_rvas or args.with_pack) and out_dir is None:
        print("dossier: --rvas/--with-pack requires --out or --lane", file=sys.stderr)
        return 2

    db = Db(None if args.no_image else load_image())
    names = []
    for q in class_args:
        name, cands = tsdb.resolve_class(q, db.classes)
        if not name:
            print(f"dossier: {q}: no single class; candidates: {cands[:10]}", file=sys.stderr)
            return 2
        names.append(name)
    facts, shapes, text_slots = [], {}, ""
    if names:
        texts = read_sources()
        rows = slotaudit.hook_rows({p: t for p, t in texts.items() if p.startswith("src/hook/tables/")})
        facts = [ClassFacts(n, db, texts, rows) for n in names]
        files = sorted({p for f in facts for p in f.files + f.hook_tables})
        shapes = {} if args.no_shape else shape_counts(files)
        text_slots = "\n".join(["# Vtable slots: entry[->body], state (pure, inherited, own, new; =slotN same body; "
                                "folded), db name, [status], hook rows", ""]
                               + [line for f in facts for line in f.slot_lines() + [""]])

    pack_info = None
    lp_db = None
    if out_dir is not None and not args.no_pack:
        creators, creator_notes, skipped = [], [], None
        if args.no_ctors:
            skipped = "--no-ctors"
        elif db.image is None:
            skipped = "--no-image or no unpacked image"
        elif facts:
            relocs = load_relocations()
            if not relocs:
                skipped = "the image's relocations are unavailable, see the message above"
            else:
                creators, creator_notes = discover_creators(
                    [(f.short, [int(vt["rva"], 16) for vt in f.cls.get("vftables", [])]) for f in facts],
                    relocs, {int(r, 16): rec for r, rec in db.funcs.items()},
                    {int(r, 16): n for r, n in db.names.items()}, db.status)
        creator_rvas = [c.rva for c in creators]
        pre_targets = select_pack_targets(facts, extra_rvas, with_pack=args.with_pack, no_pack=args.no_pack,
                                          creators=creator_rvas)
        if pre_targets:
            lp = sys.modules.get("lanepack", _lanepack)
            lp_db = lp.Db()
            targets = select_pack_targets(facts, extra_rvas, with_pack=args.with_pack, no_pack=args.no_pack,
                                          lp_db=lp_db, creators=creator_rvas)
            if targets:
                pack_lines, slots_unavailable = lp.build_pack(
                    lp_db, targets, depth=args.depth, small=args.small, fakes=args.fakes,
                    no_slots=args.no_slots, no_facts=args.no_facts, max_callees=args.max_callees)
                if slots_unavailable:
                    print("dossier: vtable-slot calls not listed (Ghidra server did not answer); direct calls only",
                          file=sys.stderr)
                pack_info = lp.write_pack(lp_db, out_dir, targets, pack_lines, depth=args.depth, small=args.small,
                                          no_decomp=args.no_decomp, max_callees=args.max_callees, tiny=TINY,
                                          cache=None if args.no_cache or args.no_decomp else decompcache.open_cache())
                pack_info["creators"] = [c for c in creators if c.rva in targets]
                pack_info["creator_notes"] = creator_notes
                pack_info["creators_skipped"] = skipped
                pack_info["not_ours"] = parse_not_ours_yet(pack_lines, targets)

    open_bases = open_ancestor_bases(facts, lp_db=lp_db) if facts else []
    not_ours = pack_info.get("not_ours", ()) if pack_info else ()
    _, bu_stdout = bottom_up_summary(
        open_bases, not_ours,
        small=pack_info.get("small", args.small) if pack_info else args.small,
        materialized=(None if (not pack_info or pack_info.get("no_decomp"))
                      else pack_info.get("materialized_callees")),
        tiny=pack_info.get("tiny", ()) if pack_info else (),
    )
    incoming = incoming_calls(facts, dossier_targets(facts, pack_info["targets"] if pack_info else extra_rvas))

    # after slot_lines, which fills each class's folded_overrides
    text_readme = "\n".join(readme(facts, shapes, args.lane, Linkage() if facts else None,
                                   pack_info=pack_info, open_bases=open_bases, incoming=incoming)) + "\n"
    if out_dir is not None:
        out_dir.mkdir(parents=True, exist_ok=True)
        (out_dir / "README.md").write_text(text_readme, encoding="utf-8")
        parts = [f"README.md ({text_readme.count(chr(10))} lines)"]
        if facts:
            (out_dir / "slots.txt").write_text(text_slots, encoding="utf-8")
            parts.append(f"slots.txt ({text_slots.count(chr(10))} lines)")
        if pack_info is not None:
            parts.append(f"pack.txt ({pack_info['pack_lines']} lines, {len(pack_info['decomp_files'])} decomp, "
                         f"{len(pack_info.get('tiny', ()))} disassembly only, {pack_info.get('cache_hits', 0)} cached)")
        print(f"dossier: {len(facts)} class(es) -> {out_dir.as_posix()}/: {', '.join(parts)}")
        for line in bu_stdout:
            print(line)
        if incoming:
            print(f"WARNING: {len(incoming)} original_calls declaration(s) outside this dossier name a target and will "
                  "trigger origcalls.py --stale once it is ours (README.md lists them)")
    else:
        sys.stdout.write(text_readme + ("\n" + text_slots if text_slots else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
