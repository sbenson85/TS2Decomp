#!/usr/bin/env python3
"""The runtime receiver map: which classes the receivers of our vtable calls by slot number really were in game runs, and
which interface (a method fact at that slot, on that vtable) names each call. Reads the ts2slottrace.txt files of a
TS2_SLOTTRACE build (src/hook/slottrace.h; how to make one: docs/coverage.md, "Runtime receivers of slot calls").

  tools/py -I tools/slotrecv.py report local/slottrace/*.txt [--file src/sg/X.cpp]   # per call: the classes seen and
                                                               # the interfaces with a fact for the slot at that face
  tools/py -I tools/slotrecv.py receivers local/slottrace/*.txt --out local/slottrace/receivers.jsonl
                                                               # the calls one interface names, for tools/slotsweep.py
  tools/py -I tools/slotrecv.py receivers local/slottrace/*.txt --summary   # per subsystem: calls in src, seen,
                                                               # resolved; then the scout queue (seen, no fact)
  tools/py -I tools/slotrecv.py brief --receivers local/slottrace/receivers.jsonl [--since <traced commit>] [src/...]
                                                               # per file today: each slot call still there, its
                                                               # classes, Iface::Method (a structuring lane's brief)

Run it at the commit the traced build was built from: a record's place is a line and column in the source as it was then.
A record's column is that of the call's object argument (MSVC's source_location of the argument's conversion); it is
mapped to the slot call (tools/slotcalls.py's list) whose argument list holds it, innermost first, with the same slot.
A place that maps to no listed call, or only to one with another slot, is a finding (a helper slotcalls does not read,
or reads with the wrong slot).

A class at a call is its vtable's (db/classes.jsonl, rva -> class and the offset of that vtable in the object: the face).
A method fact {iface, class K, vtable v, slot} names the call for class C seen at face F when K is C and v == F, or K is a
base of C at offset o and v + o == F (a base whose offset is unknown, a virtual base, is accepted and marked `vbase`).
One interface covers the call when it has such a fact for every class seen; when several do, the one whose class is a
base of the others' is taken, else the call is a finding. A named view (`As<ifaces::X>(p)`, recorded with slot -1) is
checked the same way: X must have some fact whose vtable fits each class seen, else a finding (the named call may be on
the wrong interface).

Receivers of our own classes (format 3 runs, `H` lines: the vtable is in ts2host.exe) are named through the linker map
kept with the run (`<run>.map`, written by tools/game.ps1 start; see HostMap) and checked as the database class of the
same name, or as the base interface the vtable is for (host_face): the map's `??_7Class@@6BBase@@@` is the compiler's
word for which base's vtable the call used, and the method at the slot comes from the facts, as for image classes.
A run with H lines and no map (or another build's) has them refused and counted (`run ...: REFUSED`).

receivers --out writes one JSON object per resolved call: {"file", "line", "col" (the call's own start, 1-based, as
slotsweep sees it), "slot", "iface", "method", "classes", "runs", "at" ("line:col" of the recorded argument)}, and for
each view seen {"file", "line", "col", "slot": -1, "view", "classes", "runs", "fits"}; either has "ours" ({checked
class: [our class, "Class{for Base}" when the vtable was for a base]}) when host receivers were among the classes.
Findings go to stdout.

brief carries those rows to a later tree, so a lane's brief can say "this call's receiver was X (Iface::Method) in the
traced runs" without building the traced commit: per row, the file at --since (git show) and today's are compared line
by line (difflib); a row whose line is unchanged keeps it, at its new number, when today's slot call list
(tools/slotcalls.py) still has a call with that slot at that column. Rows on changed lines, or on calls named since, are
counted as gone. tools/game.ps1 heads each kept map with `Source commit is <sha>[ dirty]`; receivers --out stamps that
commit on every row when all runs name the same clean one, and brief takes it when --since is not given (older maps,
mixed commits or a dirty build: give --since by hand, the build's HEAD).
"""
import argparse
import collections
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import slotcalls  # noqa: E402

VIEW = -1


# ---------------------------------------------------------------------------------------------------------------- runs

def repo_path(name):
    """A source file as the compiler named it -> its path from the repository root (src/...), or None (not ours)."""
    p = name.replace("\\", "/")
    for marker in ("/src/", "/tests/", "/host/", "/harness/"):
        i = p.rfind(marker)
        if i >= 0:
            return p[i + 1:]
    for start in ("src/", "tests/", "host/", "harness/"):
        if p.startswith(start):
            return p
    return None


HEADER = re.compile(r"# ts2slottrace (\d+) tuples\s+(\d+) foreign\s+(\d+) dropped\s+(\d+)(?:.*? host ([0-9a-fA-F]+))?")


def read_run(path, host_map=None):
    """({(file, line, col, slot): {rva or HostVtable}}, counts {tuples, foreign, dropped, and for H lines: host (records
    read), host_named, host_refused (no map, or another build's), host_nosym (an offset no vtable symbol is at),
    host_why}) of one ts2slottrace.txt (format 2 or 3). host_map: the HostMap to use (default: the run's own,
    run_map(path))."""
    files, out, counts = {}, collections.defaultdict(set), {}
    hosts = []  # (key, offset): resolved after the header (its stamp) is read
    stamp = None
    for raw in Path(path).read_text(encoding="utf-8", errors="replace").splitlines():
        parts = raw.split(" ", 2)
        head = HEADER.match(raw)
        if head:
            counts = {k: int(v) for k, v in zip(("tuples", "foreign", "dropped"), head.groups()[1:4])}
            stamp = int(head.group(5), 16) if head.group(5) else None
            continue
        if not raw or raw.startswith("#"):
            continue
        if parts[0] == "F" and len(parts) == 3:
            files[parts[1]] = repo_path(parts[2])
        elif parts[0] in ("C", "H"):
            f = raw.split()
            if len(f) != 6 or f[1] not in files or files[f[1]] is None:
                continue
            key = (files[f[1]], int(f[2]), int(f[3]), int(f[4]))
            if parts[0] == "C":
                out[key].add(int(f[5], 16))
            else:
                hosts.append((key, int(f[5], 16)))
        elif parts[0] == "N":
            f = raw.split()
            counts = {"tuples": int(f[1]), "foreign": int(f[2]), "dropped": int(f[3])}
    if hosts:
        counts.update(host=len(hosts), host_named=0, host_refused=0, host_nosym=0)
        mp, why = host_map, None
        if mp is None:
            mpath = run_map(path)
            mp = HostMap.load(mpath) if mpath else None
            if mp is None:
                why = "no map kept with the run (<run>.map: tools/game.ps1 start writes it)"
        if mp is not None and (stamp is None or mp.stamp != stamp):
            why = (f"its map is another build's (map stamp {mp.stamp or 0:08x}, run's host {stamp or 0:08x})")
            mp = None
        for key, off in hosts:
            if mp is None:
                counts["host_refused"] += 1
            elif off in mp.vtables:
                out[key].add(mp.vtables[off])
                counts["host_named"] += 1
            else:
                counts["host_nosym"] += 1
        if why:
            counts["host_why"] = why
    return out, counts


def read_runs(paths):
    """{(file, line, col, slot): {rva: {run names}}}, {run name: counts}."""
    places, counts = collections.defaultdict(lambda: collections.defaultdict(set)), {}
    for p in paths:
        name = Path(p).stem
        recs, counts[name] = read_run(p)
        for key, rvas in recs.items():
            for rva in rvas:
                places[key][rva].add(name)
    return places, counts


# ------------------------------------------------------------------------------------------- host receivers (format 3)

# A version 3 run's H lines are receivers whose vtable is in our host (ts2host.exe): one of our own C++ classes. Each is
# the vtable's offset from the host's load base; the linker map of the same link names it (`??_7Class@@6B@`: Class's
# vtable; `??_7Class@@6BBase@@@`: Class's vtable for its base Base). The map is the run's own, `<run>.map` beside it
# (tools/game.ps1 start writes it, the map's header and vtable lines only); a map whose "Timestamp is" differs from the
# run header's `host` stamp is another build's, and its run's host records are refused (counted), as are a run's
# without a map.
HostVtable = collections.namedtuple("HostVtable", "cls base symbol")
MAP_VTABLE = re.compile(r"^\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+(\?\?_7\S+)\s+([0-9a-fA-F]{8})\b", re.M)


def _names(mangled, memo):
    """`ns::Name` of a mangled qualified name `Name@ns@@` (the final '@' left off: `Name@ns@`), back references (a digit)
    resolved through memo, which collects each new fragment; None when it is a template or holds a special name."""
    if "?" in mangled or "$" in mangled:
        return None
    parts = []
    for frag in mangled.split("@"):
        if not frag:
            continue
        if frag.isdigit():
            k = int(frag)
            if len(frag) != 1 or k >= len(memo):
                return None
            parts.append(memo[k])
            continue
        if frag[0].isdigit():
            return None
        if frag not in memo:
            memo.append(frag)
        parts.append(frag)
    return "::".join(reversed(parts)) if parts else None


def vtable_symbol(mangled):
    """(class, base or None) a `??_7...@@6B...@` vtable symbol names; a template's or special name's part is kept
    mangled (no database class has such a name, so it is only shown)."""
    if not mangled.startswith("??_7"):
        return None
    k = mangled.find("@@6B", 4)
    if k < 0:
        return None
    cls_m, rest = mangled[4:k + 1], mangled[k + 4:]
    memo = []
    cls = _names(cls_m, memo)
    if rest in ("@", ""):
        return (cls or cls_m.rstrip("@")), None
    base_m = rest[:-1] if rest.endswith("@") else rest
    base = _names(base_m, memo if cls else [])  # after a template class, a back reference can't be followed: kept raw
    return (cls or cls_m.rstrip("@")), (base or base_m.rstrip("@"))


class HostMap:
    """A linker map's vtables: offset from the preferred base -> HostVtable; its stamp ("Timestamp is", or None)."""

    def __init__(self, text):
        m = re.search(r"Preferred load address is ([0-9a-fA-F]+)", text)
        self.base = int(m.group(1), 16) if m else 0x400000
        m = re.search(r"Timestamp is ([0-9a-fA-F]+)", text)
        self.stamp = int(m.group(1), 16) if m else None
        self.vtables = {}
        for s in MAP_VTABLE.finditer(text):
            parsed = vtable_symbol(s.group(1))
            if parsed:
                self.vtables.setdefault(int(s.group(2), 16) - self.base, HostVtable(parsed[0], parsed[1], s.group(1)))

    @staticmethod
    def load(path):
        return HostMap(Path(path).read_text(encoding="latin-1"))


SOURCE_COMMIT = re.compile(r"^Source commit is ([0-9a-f]{7,40})( dirty)?\s*$", re.M)


def map_commit(text):
    """(commit, dirty) of the `Source commit is <sha>[ dirty]` line tools/game.ps1 writes first in a run's map, or
    (None, False)."""
    m = SOURCE_COMMIT.search(text)
    return (m.group(1), bool(m.group(2))) if m else (None, False)


def runs_commit(runs):
    """(commit, why not) of the runs' maps: the one source commit they all name, or None and the reason (a run with no
    map or no commit line, runs of different commits, a build of uncommitted changes)."""
    seen = set()
    for run in runs:
        mp = run_map(run)
        if mp is None:
            return None, f"{Path(run).name} has no map"
        c = map_commit(Path(mp).read_text(encoding="latin-1"))
        if c[0] is None:
            return None, f"{mp.name} names no source commit (a map kept before tools/game.ps1 wrote one)"
        seen.add(c)
    if len({c for c, _ in seen}) > 1:
        return None, "the runs are of different commits: " + ", ".join(sorted(c[:9] for c, _ in seen))
    if not seen:
        return None, None
    commit = next(iter(seen))[0]
    if any(dirty for _, dirty in seen):
        return None, f"the build of {commit[:9]} had uncommitted changes: lines may differ from it (give --since)"
    return commit, None


def run_map(path):
    """The map kept with a run: `<run stem>.map` (or `<run file>.map`) beside it, or None."""
    p = Path(path)
    for cand in (p.with_suffix(".map"), p.with_name(p.name + ".map")):
        if cand.is_file():
            return cand
    return None


# ---------------------------------------------------------------------------------------------------------- the db side

class Classes:
    """db/classes.jsonl: vtable rva -> (class, face); class -> [(base, offset or None)]."""

    def __init__(self, rows):
        self.vtables, self.bases, self.by_last = {}, {}, collections.defaultdict(set)
        for c in rows:
            self.by_last[c["name"].split("::")[-1]].add(c["name"])
            for vt in c.get("vftables", []):
                self.vtables[int(vt["rva"], 16)] = (c["name"], vt["offset"])
            offs = c.get("base_offsets") or []
            self.bases[c["name"]] = [(b, offs[i] if i < len(offs) else None) for i, b in enumerate(c.get("bases", []))]

    @staticmethod
    def load(db):
        with open(Path(db) / "classes.jsonl", encoding="utf-8") as f:
            return Classes(json.loads(line) for line in f if line.strip())


def same_name(a, b):
    return a == b or a.split("::")[-1] == b.split("::")[-1]


def host_face(hv, classes):
    """(class, face) a host receiver is checked as, so the facts fit it the way they fit an image class. Our class with
    the database's name (the game class it reimplements) is that class: its own vtable (`6B@`) at face 0, its vtable for
    a base at that base's offset in the database. The vtable for a base the database does not list for it (or with an
    unknown offset), and every vtable of a class the database does not have, is checked as that base's own interface
    (base, 0): a vtable for B starts with B's slots in B's order whatever derives from it. A class of ours with neither
    a database name nor a base: (class, 0), which only a fact naming it fits (else the scout queue lists it)."""
    names = {hv.cls} if hv.cls in classes.bases else classes.by_last.get(hv.cls.split("::")[-1], set())
    if len(names) == 1:
        cls = next(iter(names))
        if hv.base is None:
            return cls, 0
        for base, off in classes.bases.get(cls, []):
            if same_name(base, hv.base) and off is not None:
                return cls, off
    return (hv.base, 0) if hv.base else (hv.cls, 0)


def fits(fact, cls, face, classes):
    """'' when the fact names slot calls on class `cls` seen at vtable offset `face`, 'vbase' when only through a base
    whose offset is unknown, None when it does not."""
    k, v = fact.get("class") or fact["iface"], fact.get("vtable", 0)
    if same_name(k, cls) and v == face:
        return ""
    if face == 0 and same_name(fact["iface"], cls):
        return ""  # the interface's own vtable (a host vtable for base cls: host_face): the fact's slot is the interface's
    vb = None
    for base, off in classes.bases.get(cls, []):
        if same_name(base, k):
            if off is None:
                vb = "vbase"
            elif v + off == face:
                return ""
    return vb


def load_facts(db):
    by_slot, by_iface, _ = slotcalls.load_facts(Path(db))
    return by_slot, by_iface


def site_ifaces(slot, seen, facts, classes):
    """{iface: (method names, vbase?)} with a fact at `slot` fitting every (class, face) in `seen`, and per class the
    interfaces that fit it alone: ({iface: ...}, {(class, face): [iface]})."""
    by_slot, _ = facts
    per = {}
    for cf in seen:
        fit = {}
        for f in by_slot.get(slot, []):
            how = fits(f, cf[0], cf[1], classes)
            if how is not None:
                names, vb = fit.get(f["iface"], (set(), False))
                fit[f["iface"]] = (names | {f["name"]}, vb or how == "vbase")
        per[cf] = fit
    common = None
    for fit in per.values():
        common = set(fit) if common is None else common & set(fit)
    out = {}
    for i in sorted(common or ()):
        names, vb = set(), False
        for fit in per.values():
            names |= fit[i][0]
            vb = vb or fit[i][1]
        out[i] = (names, vb)
    return out, {cf: sorted(fit) for cf, fit in per.items()}


def pick(common, facts, classes):
    """The interface a call takes when several cover it: the one whose class is a base of every other's, else None."""
    if len(common) == 1:
        return next(iter(common))
    _, by_iface = facts

    def cls_of(i):
        return {f.get("class") or f["iface"] for f in by_iface.get(i, [])}

    for i in sorted(common):
        mine = cls_of(i)
        if all(j == i or any(any(same_name(b, k) for b, _ in classes.bases.get(c, []) for k in mine) or
                             any(same_name(c, k) for k in mine) for c in cls_of(j)) for j in common):
            return i
    return None


def view_fits(iface, cls, face, facts, classes):
    """Whether a named view As<iface> fits class `cls` at `face`: some fact of the interface has a vtable that does."""
    _, by_iface = facts
    return any(fits(f, cls, face, classes) is not None for f in by_iface.get(iface, []))


# -------------------------------------------------------------------------------------------------------- the source side

def call_end(text, pos):
    """End of the call expression's first argument list (the one holding the object) starting at `pos`."""
    j = pos + len(re.match(r"\w+", text[pos:]).group())
    if j < len(text) and text[j] == "<":
        _, j = slotcalls.template_args(text, j)
    k = text.find("(", j)
    if k < 0:
        return pos
    _, end = slotcalls.call_args(text, k)
    return end


def offset_of(text, line, col):
    at = 0
    for _ in range(line - 1):
        at = text.find("\n", at) + 1
        if at == 0:
            return None
    return at + col - 1


def column(text, pos):
    return pos - (text.rfind("\n", 0, pos) + 1) + 1


VIEW_CALL = re.compile(r"\bAs\s*<")


class Source:
    """Per file: the slot calls slotcalls lists (with their spans) and the named views, read once."""

    def __init__(self, facts_triple, root=ROOT):
        self.facts, self.root, self.cache = facts_triple, root, {}

    def file(self, rel):
        if rel not in self.cache:
            path = self.root / rel
            text = slotcalls.read_file(path)
            calls, views = [], []
            if text is not None:
                for c in slotcalls.analyse(path, self.facts, text):
                    calls.append((c["pos"], call_end(text, c["pos"]), c))
                for m in VIEW_CALL.finditer(text):
                    targs, j = slotcalls.template_args(text, m.end() - 1)
                    if targs and j < len(text) and text[j] == "(":
                        _, end = slotcalls.call_args(text, j)
                        views.append((m.start(), end, targs[0].strip().split("::")[-1]))
            self.cache[rel] = (text, calls, views)
        return self.cache[rel]

    def site(self, rel, line, col, slot):
        """(kind, detail): ("call", (call dict, line, col)) the listed call the record belongs to; ("view", (iface, line,
        col)); or ("finding", text)."""
        text, calls, views = self.file(rel)
        if text is None:
            return "finding", "file not found (run at the commit the build was made from)"
        at = offset_of(text, line, col)
        if at is None:
            return "finding", "line past the end of the file"
        if slot == VIEW:
            hold = [v for v in views if v[0] <= at < v[1]]
            if not hold:
                return "finding", "a view recorded where the source has no As<...>(...)"
            v = max(hold, key=lambda v: v[0])
            return "view", (v[2], text.count("\n", 0, v[0]) + 1, column(text, v[0]))
        if "\n" in text[offset_of(text, line, 1):at]:
            at = -1  # the column is past the line's end: another line's
        hold = sorted((c for c in calls if c[0] <= at < c[1]), key=lambda c: -c[0])
        same = [c for c in hold if c[2]["slot"] == slot]
        if not same:
            # a call written over several lines: the compiler may give one line with another line's column; take the
            # innermost listed call with this slot whose lines hold the record's line
            ls = offset_of(text, line, 1)
            le = text.find("\n", ls)
            le = len(text) if le < 0 else le
            same = sorted((c for c in calls if c[2]["slot"] == slot and c[0] <= le and c[1] > ls and
                           text.count("\n", c[0], c[1]) > 0), key=lambda c: -c[0])
        if same:
            c = same[0][2]
            return "call", (c, c["line"], column(text, c["pos"]))
        if hold:
            c = hold[0][2]
            return "finding", f"the source's {c['form']} here reads slot {c['slot']}, the run called slot {slot}"
        return "finding", f"no slot call slotcalls lists holds this place (a helper it does not read?)"


# ---------------------------------------------------------------------------------------------------------------- main

def carry(old, new):
    """Old line number -> new line number for the lines unchanged between two texts (difflib's equal blocks)."""
    import difflib
    a, b = old.splitlines(), new.splitlines()
    out = {}
    for i, j, n in difflib.SequenceMatcher(None, a, b, autojunk=False).get_matching_blocks():
        for k in range(n):
            out[i + k + 1] = j + k + 1
    return out


def git_text(root, commit, rel):
    import subprocess
    r = subprocess.run(["git", "-C", str(root), "show", f"{commit}:{rel}"], capture_output=True)
    return r.stdout.decode("utf-8", "replace") if r.returncode == 0 else None


def brief(rows, root=ROOT, since=None, only=None, read_old=git_text):
    """receivers --out rows (taken at commit `since`) carried to the tree at `root`: per file, the slot calls still there
    (same slot, at the same column of a line unchanged since then) with the classes and the interface method, and how
    many are gone (the line changed, or the call was named already). Without `since` the rows are taken as of `root`."""
    per = collections.defaultdict(list)
    for r in rows:
        if r["slot"] != VIEW and (not only or any(r["file"] == o or r["file"].startswith(o.rstrip("/") + "/")
                                                  for o in only)):
            per[r["file"]].append(r)
    out = []
    for rel in sorted(per):
        path = Path(root) / rel
        text = slotcalls.read_file(path) if path.is_file() else None
        f = {"file": rel, "calls": [], "gone": 0}
        out.append(f)
        if text is None:
            f["gone"] = len(per[rel])
            continue
        lines = None
        if since:
            old = read_old(root, since, rel)
            lines = carry(old, text) if old is not None else {}
        here = {}
        for c in slotcalls.find_calls(text, slotcalls.constants(path, text), slotcalls.file_helpers(path, text)):
            here[(text.count("\n", 0, c["pos"]) + 1, column(text, c["pos"]), c["slot"])] = c
        for r in sorted(per[rel], key=lambda r: (r["line"], r["col"])):
            line = r["line"] if lines is None else lines.get(r["line"])
            c = here.get((line, r["col"], r["slot"])) if line else None
            if c is None:
                f["gone"] += 1
                continue
            f["calls"].append({"line": line, "col": r["col"], "slot": r["slot"], "form": c["form"], "obj": c["obj"],
                               "iface": r["iface"], "method": r["method"], "classes": r["classes"],
                               "runs": len(r["runs"])} | ({"ours": r["ours"]} if r.get("ours") else {}))
    return out


def rows_commit(rows):
    """The one `commit` the receivers --out rows carry (tools/game.ps1's map line, through runs_commit), or None."""
    seen = {r.get("commit") for r in rows}
    return seen.pop() if len(seen) == 1 else None


def cmd_brief(args):
    rows = [json.loads(l) for l in Path(args.receivers).read_text(encoding="utf-8").splitlines() if l.strip()]
    if not args.since:
        args.since = rows_commit(rows)
        if args.since:
            # stderr with --json: stdout is the document (tools/slotsweep.py --receivers reads it)
            print(f"rows taken at {args.since[:9]} (the source commit the rows carry, from the runs' maps)",
                  file=sys.stderr if args.json else sys.stdout)
    files = brief(rows, Path(args.root), args.since, set(args.files) or None)
    if args.json:
        json.dump(files, sys.stdout, indent=1)
        print()
        return
    kept = sum(len(f["calls"]) for f in files)
    gone = sum(f["gone"] for f in files)
    for f in files:
        if not f["calls"]:
            continue
        print(f"== {f['file']}: {len(f['calls'])} slot call(s) with a traced receiver"
              + (f" ({f['gone']} more gone since the trace)" if f["gone"] else ""))
        for c in f["calls"]:
            ours = "".join(f" (ours {', '.join(v)})" for v in c.get("ours", {}).values())
            print(f"  {c['line']}:{c['col']} {c['form']} slot {c['slot']} on {c['obj'][:40]}: "
                  f"{', '.join(c['classes'])}{ours} -> {c['iface']}::{c['method']}")
    print(f"{kept} call(s) carried, {gone} gone (changed lines or named since the trace)"
          + ("" if args.since else "; no --since: rows taken as of this tree"))


def subsystem(rel):
    parts = rel.split("/")
    return parts[1] if len(parts) > 2 and parts[0] == "src" else parts[0]


def resolve(paths, db, root=ROOT, only=None):
    """Every recorded place resolved: [site dict], [finding dict], {run: counts}."""
    places, counts = read_runs(paths)
    classes = Classes.load(db)
    triple = slotcalls.load_facts(Path(db))
    facts = (triple[0], triple[1])
    src = Source(triple, root)
    sites = {}
    findings = []
    for (rel, line, col, slot), rvas in sorted(places.items()):
        if only and rel not in only:
            continue
        if not rel.startswith("src/"):
            continue
        kind, detail = src.site(rel, line, col, slot)
        seen, ours = {}, {}
        for rva, runs in rvas.items():
            if isinstance(rva, HostVtable):
                cf = host_face(rva, classes)
                ours[cf] = rva
            else:
                cf = classes.vtables.get(rva) or (f"?{rva:x}", 0)
            seen.setdefault(cf, set()).update(runs)
        if kind == "finding":
            findings.append({"file": rel, "line": line, "col": col, "slot": slot, "why": detail,
                             "classes": sorted(c for c, _ in seen)})
            continue
        if kind == "view":
            iface, cl, cc = detail
            key = (rel, cl, cc, VIEW, iface)
        else:
            c, cl, cc = detail
            iface = None
            key = (rel, cl, cc, slot, None)
        s = sites.setdefault(key, {"file": rel, "line": cl, "col": cc, "slot": slot, "view": iface,
                                   "form": None if kind == "view" else detail[0]["form"],
                                   "seen": {}, "at": set(), "host": {}})
        s["at"].add(f"{line}:{col}")
        for cf, hv in ours.items():
            s["host"].setdefault(cf, set()).add(hv)
        for cf, runs in seen.items():
            s["seen"].setdefault(cf, set()).update(runs)
    out = []
    for s in sites.values():
        cfs = sorted(s["seen"])
        s["classes"] = [f"{c}@{f}" if f else c for c, f in cfs]
        s["runs"] = sorted(set().union(*s["seen"].values()))
        # the host receivers (our own classes), per checked class: "Class" or "Class{for Base}"
        s["ours"] = {(f"{c}@{f}" if f else c): sorted(ours_name(hv) for hv in hvs) for (c, f), hvs in s.pop("host").items()}
        unknown = [c for c, _ in cfs if c.startswith("?")]
        if s["view"]:
            bad = [f"{c}@{f}" if f else c for c, f in cfs if c.startswith("?") or not view_fits(s["view"], c, f, facts, classes)]
            s["fits"] = not bad
            if bad:
                findings.append({"file": s["file"], "line": s["line"], "col": s["col"], "slot": VIEW,
                                 "why": f"As<{s['view']}> sees classes it has no fitting fact for: {', '.join(bad)}",
                                 "classes": s["classes"]})
            out.append(s)
            continue
        common, per = site_ifaces(s["slot"], cfs, facts, classes)
        s["per_class"] = {(f"{c}@{f}" if f else c): v for (c, f), v in per.items()}
        s["common"] = {i: sorted(n) for i, (n, _) in common.items()}
        s["vbase"] = any(vb for _, vb in common.values())
        s["iface"] = s["method"] = None
        if unknown:
            s["state"] = "unknown vtable"
        elif not any(per.values()):
            s["state"] = "no fact"
        elif not common:
            s["state"] = "no shared interface"
            findings.append({"file": s["file"], "line": s["line"], "col": s["col"], "slot": s["slot"],
                             "why": "the classes seen share no interface with a fact at this slot: " +
                                    "; ".join(f"{k}: {', '.join(v) or 'none'}" for k, v in s["per_class"].items()),
                             "classes": s["classes"]})
        else:
            i = pick(set(common), facts, classes)
            names = common[i][0] if i else set()
            if i is None or len(names) != 1:
                s["state"] = "several interfaces" if i is None else "several methods"
                findings.append({"file": s["file"], "line": s["line"], "col": s["col"], "slot": s["slot"],
                                 "why": f"{s['state']} cover every class: " +
                                        ", ".join(f"{k}::{'/'.join(v)}" for k, v in s["common"].items()),
                                 "classes": s["classes"]})
            else:
                s["state"] = "resolved"
                s["iface"], s["method"] = i, next(iter(names))
        out.append(s)
    out.sort(key=lambda s: (s["file"], s["line"], s["col"], s["slot"]))
    findings.sort(key=lambda f: (f["file"], f["line"], f["col"]))
    return out, findings, counts


def ours_name(hv):
    """A host receiver as shown: our class, and the base whose vtable it was when not its own."""
    return hv.cls + (f"{{for {hv.base}}}" if hv.base else "")


def print_findings(findings):
    for f in findings:
        print(f"finding {f['file']}:{f['line']}:{f['col']} slot {f['slot']}: {f['why']} [{', '.join(f['classes'])}]")


def print_runs(counts, every=False):
    """Each run's counters (every=False: only the truncated ones, whose table filled and dropped new tuples)."""
    for name, c in counts.items():
        if every or c.get("dropped") or c.get("host_refused") or c.get("host_nosym"):
            host = ""
            if c.get("host"):
                host = (f", {c['host']} host record(s): {c['host_named']} named, {c['host_refused']} refused, "
                        f"{c['host_nosym']} at no vtable symbol")
                if c.get("host_refused"):
                    host += f" (REFUSED: {c.get('host_why')})"
            print(f"run {name}: {c.get('tuples', '?')} tuples, {c.get('foreign', '?')} foreign, {c.get('dropped', '?')} "
                  f"dropped" + (" (TRUNCATED: the table filled; later new receivers are missing)" if c.get("dropped") else "")
                  + host)


def cmd_report(args):
    sites, findings, counts = resolve(args.runs, args.db, root=Path(args.root), only=set(args.file or ()) or None)
    print_runs(counts, every=True)
    for s in sites:
        head = f"{s['file']}:{s['line']}:{s['col']}"
        if s["view"]:
            print(f"{head} As<{s['view']}>: {'fits' if s['fits'] else 'DOES NOT FIT'} [{', '.join(s['classes'])}]")
            continue
        print(f"{head} {s['form']} slot {s['slot']}: {s['state']}"
              + (f" -> {s['iface']}::{s['method']}" + (" (vbase)" if s["vbase"] else "") if s["iface"] else ""))
        for cls, ifs in s["per_class"].items():
            mine = f" (ours: {', '.join(s['ours'][cls])})" if cls in s["ours"] else ""
            print(f"    {cls}{mine}: {', '.join(ifs) or 'no fact'}")
    print_findings(findings)


def cmd_receivers(args):
    sites, findings, counts = resolve(args.runs, args.db, root=Path(args.root))
    rows = []
    for s in sites:
        if s["view"]:
            rows.append({"file": s["file"], "line": s["line"], "col": s["col"], "slot": VIEW, "view": s["view"],
                         "classes": s["classes"], "runs": s["runs"], "fits": s["fits"]} |
                        ({"ours": s["ours"]} if s["ours"] else {}))
        elif s["state"] == "resolved":
            rows.append({"file": s["file"], "line": s["line"], "col": s["col"], "slot": s["slot"], "iface": s["iface"],
                         "method": s["method"], "classes": s["classes"], "runs": s["runs"],
                         "at": ",".join(sorted(s["at"]))} | ({"vbase": True} if s["vbase"] else {}) |
                        ({"ours": s["ours"]} if s["ours"] else {}))
    commit, why = runs_commit(args.runs)
    if commit:
        for r in rows:
            r["commit"] = commit
    elif why:
        print(f"rows carry no source commit: {why}")
    if args.out:
        with open(args.out, "w", encoding="utf-8", newline="\n") as f:
            for r in rows:
                f.write(json.dumps(r) + "\n")
    if args.summary:
        summary(sites, args.queue, root=Path(args.root))
    else:
        print_findings(findings)
    print_runs(counts)
    n = sum(1 for r in rows if r["slot"] != VIEW)
    print(f"{n} call(s) resolved, {len(rows) - n} view(s); {len(findings)} finding(s)"
          + (f"; written to {args.out}" if args.out else ""))


def summary(sites, queue_lines=40, root=ROOT):
    """Per subsystem: slot calls in src (slotcalls' list), seen in the runs, resolved; then the scout queue."""
    in_src = collections.Counter()
    for p in slotcalls.expand([str(root / "src")]):
        rel = p.relative_to(root).as_posix()
        text = slotcalls.read_file(p)
        n = len(slotcalls.find_calls(text, slotcalls.constants(p, text), slotcalls.file_helpers(p, text)))
        in_src[subsystem(rel)] += n
    seen, resolved = collections.Counter(), collections.Counter()
    queue = collections.defaultdict(lambda: {"sites": 0, "slots": set(), "files": set()})
    for s in sites:
        if s["view"]:
            continue
        seen[subsystem(s["file"])] += 1
        if s["state"] == "resolved":
            resolved[subsystem(s["file"])] += 1
        elif s["state"] == "no fact":
            for cls in s["classes"]:
                for name in s["ours"].get(cls, [cls]):  # our class by its own name ("ours Class{for Base}")
                    q = queue[name if cls not in s["ours"] else f"ours {name}"]
                    q["sites"] += 1
                    q["slots"].add(s["slot"])
                    q["files"].add(s["file"])
    print(f"{'subsystem':<12} {'in src':>7} {'seen':>6} {'resolved':>9}")
    for sub in sorted(set(in_src) | set(seen), key=lambda k: -in_src[k]):
        print(f"{sub:<12} {in_src[sub]:>7} {seen[sub]:>6} {resolved[sub]:>9}")
    print(f"{'total':<12} {sum(in_src.values()):>7} {sum(seen.values()):>6} {sum(resolved.values()):>9}")
    print("scout queue (classes seen at calls with no fact for the slot, most calls first):")
    for cls, q in sorted(queue.items(), key=lambda kv: (-kv[1]["sites"], kv[0]))[:queue_lines]:
        print(f"  {q['sites']:>4}  {cls}: slots {', '.join(map(str, sorted(q['slots'])))} "
              f"({len(q['files'])} file(s))")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    r = sub.add_parser("report", help="per call: the classes seen and the interfaces that fit them")
    r.add_argument("runs", nargs="+")
    r.add_argument("--file", nargs="*", help="only these source files (src/...)")
    v = sub.add_parser("receivers", help="the calls one interface names (JSON lines for tools/slotsweep.py)")
    v.add_argument("runs", nargs="+")
    v.add_argument("--out")
    v.add_argument("--summary", action="store_true", help="per subsystem counts and the scout queue")
    v.add_argument("--queue", type=int, default=40, help="scout queue lines (default 40)")
    for p in (r, v):
        p.add_argument("--db", default=str(ROOT / "db"))
        p.add_argument("--root", default=str(ROOT), help="the tree the runs were built from (default: this one)")
    b = sub.add_parser("brief", help="receivers --out rows carried to today's tree, per source file (a lane's brief)")
    b.add_argument("files", nargs="*", help="source files or directories (src/...; default: every file)")
    b.add_argument("--receivers", default=str(ROOT / "local" / "slottrace" / "receivers.jsonl"))
    b.add_argument("--since", help="the commit the traced build was made from (default: the one the rows carry)")
    b.add_argument("--root", default=str(ROOT), help="the tree to carry the rows to (default: this one)")
    b.add_argument("--json", action="store_true", help="the carried calls as JSON (tools/slotsweep.py --receivers "
                   "takes it as line-keyed records at this tree)")
    args = ap.parse_args(argv)
    {"report": cmd_report, "receivers": cmd_receivers, "brief": cmd_brief}[args.cmd](args)


if __name__ == "__main__":
    main()
