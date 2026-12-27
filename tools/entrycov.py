"""Which of our own functions ran: reads the ts2entries files of a TS2_ENTRYTRACE build (src/hook/entrytrace.h;
docs/coverage.md, "Own functions entered") with the linker map of the same link.

  tools/py -I tools/entrycov.py RUN... --map build-entrytrace/Release/ts2host.map      # totals, then a line a src folder
      [--by-file] [--by-group]     # a line a source file; a line a db/status group (its rows, matched by name)
      [--hook-log ts2host.log]...  # the hook counts of the same runs: entered though the hook never was
      [--functions entered|missed|unhooked [--file 'src/ts/c*.cpp']]                   # the functions by name
      [--json] [--top N] [--exe EXE] [--root TREE]

Several RUN files of one build are merged; `new` is what each added to those before it (which scenario is worth what).

What is counted: the functions of ts2core that the link kept and that start with `call __penter`, read from the exe
beside the map (--exe). An inlined call is part of its caller, a naked function and a this-adjusting thunk record nothing,
and none of them is in the total. A function defined in a header belongs to the object whose copy the linker kept: its
file is then that .cpp. When that copy is a host's, harness's or program's own (not compiled with /Gh), it is not seen at
all. Without the exe the total also holds the functions that can't record themselves, and the report says so.
Kept apart from the total: code instantiated from the C++ library (std::), the initialisers of statics (they all run at
start-up), and the header code the hook tables' objects hold.

`unhooked`: entered, and no entry of src/hook/tables names it, so no hook count can show it: called by our own code,
through a vtable of ours or as a COM factory. A hook's adapter is the hook's target; the member it calls is unhooked.
Status rows and hook targets are found by name (class and method): an overload's run counts for each of its namesakes,
and a row whose name is no function of the link is `unlinked` (inlined away, not referenced, or named differently).
"""
import argparse
import bisect
import collections
import ctypes
import fnmatch
import functools
import json
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CORE = {"ts2core", "ts2core_noimage"}  # the library's name in a map (the image-free programs link a copy)
PROLOGUE = 16  # a hit is the return address of the function's first call: start + 5
STATUSES = ("verified", "trace-verified", "reimplemented", "replaced")

SECTION = re.compile(r"^ ([0-9a-f]{4}):([0-9a-f]{8}) ([0-9a-f]{8})H (\S+)\s+(CODE|DATA)\s*$")
SYMBOL = re.compile(r"^ ([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8,16})\s+(?:f )?\s*(?:i )?\s*(\S.*?)\s*$")
NOT_FUNCTIONS = re.compile(r"^(?:__ehhandler\$|__unwindfunclet\$|__catch\$|__tryend\$|\$LN)")
LIBRARY = re.compile(r"^(?:std|stdext|__std\w*|__crt\w*|__acrt\w*)::|^operator (?:new|delete)|^__(?:empty_)?global_delete$")
CRT_INLINE = re.compile(r"^_+(?:local_stdio_\w+|\w*(?:printf|scanf)\w*)$")


class CovError(Exception):
    pass


# ---------------------------------------------------------------- the inputs


def read_run(path):
    """(stamp, set of recorded rvas, complete) of one ts2entries file."""
    stamp, end, hits = None, None, set()
    for n, line in enumerate(Path(path).read_text(encoding="ascii", errors="replace").splitlines(), 1):
        if line.startswith("#"):
            m = re.match(r"# ts2entries (\d+) host ([0-9a-f]+)$", line)
            if m:
                if m.group(1) != "1":
                    raise CovError(f"{path}: format {m.group(1)}, this tool reads 1")
                stamp = int(m.group(2), 16)
            m = re.match(r"# end (\d+)$", line)
            if m:
                end = int(m.group(1))
        elif re.fullmatch(r"[0-9a-f]+", line):
            hits.add(int(line, 16))
        elif line.strip():
            raise CovError(f"{path}:{n}: not a ts2entries line: {line[:60]!r}")
    if stamp is None:
        raise CovError(f"{path}: no '# ts2entries' line")
    return stamp, hits, end == len(hits)


class Function:
    __slots__ = ("rva", "raw", "library", "obj", "name", "file", "kind", "aliases")

    def __init__(self, rva, raw, library, obj):
        self.rva, self.raw, self.library, self.obj = rva, raw, library, obj
        self.name = self.file = self.kind = None
        self.aliases = []


class LinkMap:
    """The functions of a linker map (link.exe's or lld-link's), sorted by rva."""

    def __init__(self, text):
        m = re.search(r"Timestamp is ([0-9a-f]+)", text)
        base = re.search(r"Preferred load address is ([0-9a-fA-F]+)", text)
        if not m or not base:
            raise CovError("not a linker map (no timestamp or load address)")
        self.stamp, self.base = int(m.group(1), 16), int(base.group(1), 16)
        code = collections.defaultdict(list)
        by_rva = {}
        self.penter = None
        for line in text.splitlines():
            m = SYMBOL.match(line)
            if not m:
                m = SECTION.match(line)
                if m and m.group(5) == "CODE":
                    start = int(m.group(2), 16)
                    code[m.group(1)].append((start, start + int(m.group(3), 16)))
                continue
            segment, offset, raw, address, where = m.groups()
            offset = int(offset, 16)
            if NOT_FUNCTIONS.match(raw) or not any(a <= offset < b for a, b in code.get(segment, ())):
                continue
            rva = int(address, 16) - self.base
            if raw == "__penter":
                self.penter = rva
            library, _, obj = where.rpartition(":")
            if rva in by_rva:
                by_rva[rva].aliases.append(raw)
            else:
                by_rva[rva] = Function(rva, raw, library, obj)
        self.functions = [by_rva[r] for r in sorted(by_rva)]
        self._starts = [f.rva for f in self.functions]

    def resolve(self, hit):
        """The function a recorded return address is in, or None. The call is the function's first instruction, so an
        address further in than a prologue belongs to code the map does not name."""
        i = bisect.bisect_left(self._starts, hit) - 1  # the last start below: the next function may begin at the hit
        return self.functions[i] if i >= 0 and hit - self._starts[i] <= PROLOGUE else None


def instrumented(exe, link):
    """The rvas of the map's functions whose first instruction calls __penter, from the exe of the same link."""
    data = Path(exe).read_bytes()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    count, stamp = struct.unpack_from("<HI", data, pe + 6)
    if stamp != link.stamp:
        raise CovError(f"{exe}: built {stamp:08x}, the map is of {link.stamp:08x}")
    if link.penter is None:
        raise CovError("the map has no __penter: not a TS2_ENTRYTRACE build")
    table = pe + 24 + struct.unpack_from("<H", data, pe + 20)[0]
    sections = [struct.unpack_from("<IIII", data, table + 40 * i + 8) for i in range(count)]
    out = set()
    for f in link.functions:
        for size, start, raw_size, raw in sections:
            at = f.rva - start
            if 0 <= at <= raw_size - 5 and at < size:
                op, rel = struct.unpack_from("<Bi", data, raw + at)
                if op == 0xE8 and f.rva + 5 + rel == link.penter:
                    out.add(f.rva)
                break
    return out


# ---------------------------------------------------------------- names


@functools.lru_cache(maxsize=None)
def demangle(raw):
    """The qualified name without the signature (`cFoo::Bar`, `std::vector<int,...>::_Tidy`)."""
    if not raw.startswith("?"):
        return raw
    buf = ctypes.create_string_buffer(8192)
    n = ctypes.windll.dbghelp.UnDecorateSymbolName(raw.encode("latin-1"), buf, len(buf), 0x1000)  # UNDNAME_NAME_ONLY
    return buf.value.decode("latin-1") if n else raw


def kind_of(raw, name):
    if name.startswith(("`dynamic initializer for", "`dynamic atexit destructor for")):
        return "static-init"
    if LIBRARY.match(name) or (not raw.startswith("?") and CRT_INLINE.match(raw)):
        return "library"
    return "own"


def components(name):
    """`ns::cFoo<int>::Bar` -> ("ns", "cFoo", "Bar"): template arguments, unnamed namespaces and a C name's underscore
    dropped, constructors and destructors under one spelling each."""
    parts, depth, quote, part = [], 0, 0, ""
    text = re.sub(r"\boperator\s*(<=>|<<=|>>=|<<|>>|<=|>=|->\*|->|<|>)",
                  lambda m: "operator" + "".join(f"#{ord(c):x}" for c in m.group(1)), name)
    i = 0
    while i < len(text):
        c = text[i]
        if c == "`":
            quote += 1
        elif c == "'" and quote:
            quote -= 1
        if not quote and c == "<":
            depth += 1
        elif not quote and c == ">" and depth:
            depth -= 1
        elif not quote and not depth and text.startswith("::", i):
            parts.append(part)
            part, i = "", i + 2
            continue
        elif not depth:
            part += c
        i += 1
    parts.append(part)
    parts = [p.strip() for p in parts]
    parts = [p for p in parts if p and p != "`anonymous namespace'" and not re.fullmatch(r"A0x[0-9a-f]+", p)]
    if not parts:
        return ()
    last = parts[-1]
    if len(parts) > 1 and last == parts[-2]:
        last = "{ctor}"
    elif last.startswith("~"):
        last = "{dtor}"
    elif last in ("`scalar deleting destructor'", "`vector deleting destructor'"):
        last = "{deleting}"
    elif len(parts) == 1 and re.match(r"_[A-Za-z]", last):
        last = last[1:].split("@")[0]
    return tuple(parts[:-1]) + (last,)


ALIASES = {"{ctor}": re.compile(r"(?:Construct|ctor|Constructor)$"),
           "{dtor}": re.compile(r"(?:Destruct|dtor|Destructor)$"),
           "{deleting}": re.compile(r"(?:(?:Scalar|Vector)?_?Deleting_?(?:Destructor|dtor|Destruct)|"
                                    r"(?:scalar|vector)_deleting_(?:dtor|destructor))$", re.I)}


class Names:
    """The link's functions by name."""

    def __init__(self, functions):
        self._by_last = collections.defaultdict(list)
        for f in functions:
            for raw in (f.raw, *f.aliases):
                parts = components(demangle(raw))
                if parts:
                    self._by_last[parts[-1]].append((parts, f))

    def find(self, name, file=None):
        """The functions a written name can mean: those whose qualified name ends with it, the least qualified first
        choice; for a status row's `cFoo::Construct`, the constructor too. A bare name needs its file."""
        parts = components(name)
        if not parts:
            return []
        lasts = [parts[-1]] + [k for k, r in ALIASES.items() if len(parts) > 1 and r.match(parts[-1])]
        out = []
        for last in lasts:
            want = parts[:-1] + (last,)
            found = [(len(have), f) for have, f in self._by_last.get(last, ()) if have[-len(want):] == want]
            if len(want) == 1 and file is not None:
                found = [(n, f) for n, f in found if f.file == file]
            if not found and len(want) > 2:  # a namespace the row has and the source hasn't, or the reverse
                found = [(len(have), f) for have, f in self._by_last.get(last, ()) if have[-2:] == want[-2:]]
            least = min((n for n, _ in found), default=0)
            out += [f for n, f in found if n == least]
        return list(dict.fromkeys(out))


def row_names(name):
    """The C++ names a status row's name can stand for: `X::vf9 (Y::Refresh, the note)` -> `X::vf9`, `Y::Refresh`;
    `X::vf9 (Refresh)` -> also `X::Refresh`; `X deleting destructor` -> also `X::DeletingDestructor`."""
    head = re.match(r"[^\s(]*", name).group(0).rstrip(":,")
    out = [head]
    if re.match(r"\S+ (?:scalar |vector )?deleting destructor", name):
        out.append(f"{head}::DeletingDestructor")
    scope = head.rpartition("::")[0]
    for note in re.findall(r"\(([^()]*)\)", name):
        m = re.match(r"~?[A-Za-z_][\w:~]*(?=$|[,;])", note.strip())
        if m and ("::" in m.group(0) or scope):
            out.append(m.group(0) if "::" in m.group(0) else f"{scope}::{m.group(0)}")
    return out


def expand(text, macros):
    """`text` with the file's own function-like macros (one level: ADAPTER(Name) -> MemberAddress(&cFoo::Name))."""
    m = re.match(r"\s*(\w+)\s*\(([^()]*)\)", text)
    if not m or m.group(1) not in macros:
        return text
    params, body = macros[m.group(1)]
    for param, value in zip(params, m.group(2).split(",")):
        body = re.sub(rf"\s*##\s*\b{param}\b|\b{param}\b(?:\s*##\s*)?", lambda _, v=value.strip(): v, body)
    return body + text[m.end():]


def hook_entries(root):
    """[(hook name, rva, [target names])] of src/hook/tables/*.cpp."""
    out = []
    for path in sorted((Path(root) / "src/hook/tables").glob("*.cpp")):
        text = re.sub(r"//[^\n]*", "", path.read_text(encoding="utf-8", errors="replace"))
        using = dict(re.findall(r"\b(?:using|namespace)\s+(\w+)\s*=\s*([\w:]+)", text))
        macros = {m.group(1): ([p.strip() for p in m.group(2).split(",")], re.sub(r"\\\n", " ", m.group(3))) for m in
                  re.finditer(r"^[ \t]*#[ \t]*define[ \t]+(\w+)\(([^)]*)\)((?:[^\n]*\\\n)*[^\n]*)", text, re.M)}
        for m in re.finditer(r'\{\s*"([^"]+)"\s*,\s*(0x[0-9a-fA-F]+)\s*,', text):
            depth, end = 1, m.end()
            while end < len(text) and depth:
                depth += {"{": 1, "}": -1}.get(text[end], 0)
                end += 1
            targets = []
            body = re.sub(r"^\s*\d+\s*,\s*0x[0-9a-fA-F]+\s*,", "", text[m.end():end - 1])  # the site's length and CRC
            body = expand(body, macros)
            if re.fullmatch(r"\s*[A-Za-z_][\w:]*\s*,?\s*", body):  # a function by its bare name
                body = "&" + body.strip()
            for t in re.finditer(r"&\s*(?:::)?([A-Za-z_]\w*)", body):
                i = t.start(1)
                start, angle = i, 0
                while i < len(body) and (angle or re.match(r"[\w:<~]", body[i])):
                    angle += {"<": 1, ">": -1}.get(body[i], 0)
                    i += 1
                name = body[start:i]
                head, sep, rest = name.partition("::")
                targets.append(using.get(head, head) + sep + rest if sep else name)
            out.append((m.group(1), int(m.group(2), 16), targets))
    return out


def hook_counts(paths):
    """{hook name: calls} of the last `calls:` line of each ts2host.log, added up."""
    out = collections.Counter()
    for path in paths:
        last = None
        with open(path, encoding="utf-8", errors="replace") as f:
            for line in f:
                if "calls: " in line:
                    last = line
        if last is None:
            raise CovError(f"{path}: no 'calls:' line (not a ts2host.log, or no hooks were installed)")
        for name, n in re.findall(r"(\S+)=(-?\d+)", last.split("calls: ", 1)[1]):
            out[name] += int(n)
    return out


def source_files(root):
    """({object stem: src path} of ts2core, the same of the hook tables), stems in lower case."""
    core, tables = {}, {}
    for path in sorted((Path(root) / "src").rglob("*.cpp")):
        rel = path.relative_to(root).as_posix()
        stem = path.name[:-4].lower()
        if rel.startswith("src/hook/tables/"):
            tables[stem] = rel
        elif not rel.startswith("src/hook/"):
            core[stem] = f"{path.name} (several)" if stem in core else rel
    return core, tables


def status_rows(root):
    """[(group, row)] of the implemented functions in db/status."""
    out = []
    for path in sorted((Path(root) / "db/status").glob("*.jsonl")):
        for line in path.read_text(encoding="utf-8").splitlines():
            if line.strip():
                row = json.loads(line)
                if row.get("status") in STATUSES:
                    out.append((path.stem, row))
    return out


# ---------------------------------------------------------------- the measurement


def measure(link, runs, root, calls=None, marked=None, groups=True):
    """The report's document. runs: [(name, set of hits)]; marked: instrumented()'s rvas, None without an exe; calls:
    hook_counts()."""
    core, tables = source_files(root)
    for f in link.functions:
        stem = re.sub(r"\.obj(?:\.obj)?$", "", f.obj, flags=re.I).lower()
        if stem == "entrytrace":  # the recorder and __penter
            continue
        if f.library in CORE:
            f.file = core.get(stem, f"{f.library}:{f.obj}")
        elif not f.library and stem in tables:
            f.file = tables[stem]
        elif not f.library and stem == "registry":  # built with the hook tables: known, and in no number
            f.file, f.kind = "src/hook/registry.cpp", "glue"
            continue
        else:
            continue
        f.name = demangle(f.raw)
        f.kind = "tables" if f.file.startswith("src/hook/tables/") and f.library not in CORE else "own"
        kind = kind_of(f.raw, f.name)
        if kind != "own":
            f.kind = kind
    measured = [f for f in link.functions if f.file and (marked is None or f.rva in marked)]

    entered, unresolved, per_run = set(), set(), []
    known = {f.rva for f in measured}
    for name, hits in runs:
        mine = set()
        for hit in hits:
            f = link.resolve(hit)
            if f and f.rva in known:
                mine.add(f.rva)
            else:
                unresolved.add(hit)
        own = {f.rva for f in measured if f.kind == "own" and f.rva in mine}
        per_run.append({"run": name, "entries": len(hits), "own": len(own), "new": len(own - entered)})
        entered |= mine
    by_kind = {k: [f for f in measured if f.kind == k] for k in ("own", "tables", "library", "static-init")}
    own = by_kind["own"]

    names = Names([f for f in measured if f.kind in ("own", "tables")])
    hooks_of, hook_at, no_target = collections.defaultdict(set), collections.defaultdict(list), 0
    for hook, rva, targets in hook_entries(root):
        found = [f for t in targets for f in names.find(t)]
        no_target += not found
        for f in found:
            hooks_of[f.rva].add(hook)
            hook_at[rva].append(f)

    def tally(functions):
        ran = [f for f in functions if f.rva in entered]
        out = {"functions": len(functions), "entered": len(ran), "unhooked": sum(f.rva not in hooks_of for f in ran)}
        if calls is not None:
            out["hook_silent"] = sum(f.rva in hooks_of and not any(calls.get(h) for h in hooks_of[f.rva]) for f in ran)
        return out

    files, folders = collections.defaultdict(list), collections.defaultdict(list)
    for f in own:
        files[f.file].append(f)
        folders["/".join(f.file.split("/")[:2]) if f.file.count("/") > 1 else "src"].append(f)
    doc = {"stamp": f"{link.stamp:08x}", "exe_checked": marked is not None, "runs": per_run,
           "total": tally(own),
           "apart": {k: {"functions": len(v), "entered": sum(f.rva in entered for f in v)}
                     for k, v in by_kind.items() if k != "own"},
           "folded": sum(len({components(demangle(a)) for a in (f.raw, *f.aliases) if a.startswith("?")}) > 1 for f in own),
           "unresolved": sorted(f"{h:x}" for h in unresolved), "hooks_without_function": no_target,
           "folders": {k: tally(v) for k, v in sorted(folders.items())},
           "files": {k: tally(v) for k, v in sorted(files.items())}}
    if groups:
        table = collections.defaultdict(lambda: {"rows": 0, "linked": 0, "entered": 0, "unhooked": 0})
        for group, row in status_rows(root):
            rva = int(row["rva"], 16)
            found = {f.rva for f in hook_at.get(rva, ())}
            found |= {f.rva for n in row_names(row["name"]) for f in names.find(n, row.get("src"))}
            t = table[group]
            t["rows"] += 1
            t["linked"] += bool(found)
            if found & entered:
                t["entered"] += 1
                t["unhooked"] += rva not in hook_at
        doc["groups"] = dict(sorted(table.items()))
    doc["_functions"] = [(f.file, f.name, f.rva, f.rva in entered, f.rva in hooks_of) for f in own]
    return doc


# ---------------------------------------------------------------- output


def percent(n, of):
    return f"{100 * n / of:5.1f}%" if of else "    -"


def print_table(title, rows, total, top):
    silent = any("hook_silent" in r for r in rows.values())
    print(f"\n{'entered':>8} {total:>9}        {'unhooked':>8}{'  hook silent' if silent else ''}  {title}")
    order = sorted(rows, key=lambda k: (-rows[k]["entered"], k))
    for k in order[:top]:
        r = rows[k]
        extra = f" {r['hook_silent']:12}" if silent else ""
        size = r["functions"] if "functions" in r else r["linked"]
        print(f"{r['entered']:8} {size:9} {percent(r['entered'], size)} {r['unhooked']:8}{extra}  {k}"
              + (f"  ({r['rows'] - r['linked']} of {r['rows']} rows unlinked)" if r.get("rows", 0) > r.get("linked", 0) else ""))
    if len(order) > top:
        print(f"  ... {len(order) - top} more (--top)")


def print_report(doc, args):
    t = doc["total"]
    print(f"own functions entered: {t['entered']} of {t['functions']} linked ({percent(t['entered'], t['functions']).strip()}), "
          f"{t['unhooked']} of them named by no hook")
    if "hook_silent" in t:
        print(f"  hook targets entered while their hook counted no call: {t['hook_silent']}")
    for kind, label in (("tables", "header code in the hook tables' objects"), ("library", "C++ library code in our objects"),
                        ("static-init", "initialisers and destructors of statics")):
        print(f"  apart, {label}: {doc['apart'][kind]['entered']} of {doc['apart'][kind]['functions']}")
    if len(doc["runs"]) > 1:
        for r in doc["runs"]:
            print(f"  run {r['run']}: {r['own']} own, {r['new']} new")
    print_table("folder", doc["folders"], "functions", args.top)
    if args.by_file:
        print_table("file", doc["files"], "functions", args.top)
    if args.by_group:
        print_table("status group", doc["groups"], "rows", args.top)


def warnings(doc):
    if not doc["exe_checked"]:
        yield "no exe beside the map: the totals also count functions that can't record themselves (--exe)"
    if doc["folded"]:
        yield (f"{doc['folded']} addresses hold several functions: the program was linked with folding, so a run of one "
               "counts for all of them (a TS2_ENTRYTRACE build links with /OPT:NOICF)")
    if doc["unresolved"]:
        yield f"{len(doc['unresolved'])} recorded addresses are in no measured function: {' '.join(doc['unresolved'][:5])}"


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("runs", nargs="+", help="ts2entries files of one build")
    ap.add_argument("--map", required=True, help="the linker map of that build's program")
    ap.add_argument("--exe", help="the program (default: beside the map)")
    ap.add_argument("--root", default=str(ROOT), help="the source tree it was built from")
    ap.add_argument("--hook-log", action="append", help="ts2host.log of a run")
    ap.add_argument("--by-file", action="store_true")
    ap.add_argument("--by-group", action="store_true")
    ap.add_argument("--functions", choices=("entered", "missed", "unhooked"))
    ap.add_argument("--file", default="*", help="with --functions: only these source files (a glob)")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--top", type=int, default=40, help="lines a table (default 40)")
    args = ap.parse_args(argv)
    try:
        link = LinkMap(Path(args.map).read_text(encoding="latin-1"))
        runs = []
        for path in args.runs:
            stamp, hits, complete = read_run(path)
            if stamp != link.stamp:
                raise CovError(f"{path}: recorded by build {stamp:08x}, the map is of {link.stamp:08x}")
            if not complete:
                print(f"entrycov: {path}: cut short (no matching '# end' line)", file=sys.stderr)
            runs.append((Path(path).name, hits))
        exe = Path(args.exe) if args.exe else Path(args.map).with_suffix(".exe")
        if args.exe and not exe.is_file():
            raise CovError(f"{exe}: no such file")
        marked = instrumented(exe, link) if exe.is_file() else None
        doc = measure(link, runs, args.root, hook_counts(args.hook_log) if args.hook_log else None, marked,
                      groups=args.by_group or args.json)
    except (CovError, OSError) as e:
        print(f"entrycov: {e}", file=sys.stderr)
        return 2
    functions = doc.pop("_functions")
    for line in warnings(doc):
        print(f"entrycov: {line}", file=sys.stderr)
    chosen = [(file, name, rva) for file, name, rva, ran, hooked in functions
              if args.functions and fnmatch.fnmatch(file, args.file)
              and {"entered": ran, "missed": not ran, "unhooked": ran and not hooked}[args.functions]]
    if args.json:
        if args.functions:
            doc["functions"] = [{"file": f, "name": n, "rva": f"{r:x}"} for f, n, r in chosen]
        print(json.dumps(doc, indent=1))
    elif args.functions:
        for file, name, rva in sorted(chosen):
            print(f"{file}  {name}  +{rva:x}")
        print(f"{len(chosen)} {args.functions}")
    else:
        print_report(doc, args)
    return 0


if __name__ == "__main__":
    sys.exit(main())
