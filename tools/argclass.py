"""Runtime classes of receivers and arguments (src/hook/argclass.h): which class `this`, each pointer argument and each
pointer member really had when a function ran in the game. For the receivers a lane cannot type from the image: an
object that arrives as a parameter, a member whose class no constructor shows.

    tools/py -I tools/argclass.py sites 0xRVA ... [--callers] [--out local/argclass/sites.txt]
    tools/py -I tools/argclass.py report RUN.txt [0xRVA ...] [--fields] [--json]
    tools/py -I tools/argclass.py globals RUN.txt [0xRVA ...] [--all]     the class behind global cells
    tools/py -I tools/argclass.py globals RUN.txt [RUN2.txt ...] --write  db/derived-globals.jsonl for the Ghidra program

sites   writes the list the host arms ("<rva> <first byte>", hex). --callers adds each target's direct callers (their
        arguments are often the same objects, seen one call earlier). Starts whose byte is int3 are refused.
report  per function: the class behind ecx (only meaningful for a thiscall), behind each stack word (argument 1 is the
        word above the return address; words past the function's real arguments are the caller's locals: check the
        arity, tools/lanepack.py's facts line), and with --fields behind each word of *ecx (members: "+0x1c -> cFoo" a
        pointer to a cFoo, "+0x1c = cFoo face +8" an embedded object's or a secondary face's vtable). A class is
        named only where the word found is a vtable db/classes.jsonl knows; "N/M" = in N of the M recorded cases (a call is recorded only when its
        words differ from every record of that function so far, so these are distinct cases, not call counts).
        Everything here is a lead for one run's objects, not a fact about every caller: annotate it tentative.

The run (coordinator only; lanes never run the game): set TS2HOST_ARGCLASS to the site list's full path in the
environment of a scenario run (game.ps1 passes the environment on), e.g. from Bash
    TS2HOST_ARGCLASS="$(cygpath -w "$PWD/local/argclass/sites.txt")" powershell -File tools/scenario.ps1 @lot-resave -ResetUserData -Quiet
and copy local/game/EP9/TSBin/ts2argclass.txt (written as the run goes) to local/argclass/<name>.txt. Not combined with
-Coverage. Up to 16 distinct cases per site are recorded, from its first 48 calls.
"""
import argparse
import json
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402


def vtables():
    """vtable rva -> (class name, face offset)."""
    out = {}
    for c in tsdb.jsonl("classes.jsonl"):
        for vt in c["vftables"]:
            out[int(vt["rva"], 16)] = (c["name"], vt["offset"])
    return out


def names():
    return {int(e["rva"], 16): e["name"] for e in tsdb.jsonl("names.jsonl")}


def cmd_sites(args):
    import pefile
    pe = pefile.PE(str(tsdb.unpacked_exe()), fast_load=True)
    targets = {int(r, 16) for r in args.rva}
    if args.callers:
        for f in tsdb.functions():
            if any(c.startswith("0x") and int(c, 16) in targets for c in f["callees"]):
                targets.add(int(f["rva"], 16))
    starts = {int(f["rva"], 16) for f in tsdb.functions()} | {int(r, 16) for r in tsdb.load_status()}
    lines = []
    for rva in sorted(targets):
        byte = pe.get_data(rva, 1)[0]
        if rva not in starts or byte == 0xCC:
            sys.exit(f"0x{rva:x} is not a known function start (or starts with int3)")
        lines.append(f"{rva:x} {byte:02x}")
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("# tools/argclass.py sites\n" + "\n".join(lines) + "\n", encoding="ascii", newline="\n")
    print(f"{out}: {len(lines)} sites")


def parse(path):
    """-> (states {rva: state}, hits {rva: [(from, ecx, [args], [fields], where)]}); a word is None, ('p', rva),
    ('v', rva) or ('n', name); where is the l= field ('' in version 1 files): a character for ecx and each stack word."""
    def word(t):
        if t == "-":
            return None
        return ("n", t[1:]) if t[0] == "n" else (t[0], int(t[1:], 16))
    states, hits = {}, defaultdict(list)
    for line in open(path, encoding="ascii", errors="replace"):
        p = line.split()
        if not p or p[0] == "#":
            continue
        if p[0] == "S":
            states[int(p[1], 16)] = p[2]
        elif p[0] == "H":
            f = dict(x.split("=", 1) for x in p[4:])
            hits[int(p[1], 16)].append((p[2], word(f["e"]), [word(t) for t in f["a"].split(",")],
                                        [word(t) for t in f["f"].split(",")], f.get("l", "")))
    return states, hits


def parse_globals(path):
    """-> {cell rva: [(kind, class)]} in the order read; kind 'o', 's' or 'p' (src/hook/argclass.h), class a vtable rva
    or ('n', decorated name)."""
    cells = defaultdict(list)
    for line in open(path, encoding="ascii", errors="replace"):
        if line.startswith("G "):
            p = line.split()
            cells[int(p[1], 16)].append((p[2][0], ("n", p[2][2:]) if p[2][1] == "n" else int(p[2][1:], 16)))
    return cells


def undecorate(name):
    """.?AVcFoo@nBar@@ -> nBar::cFoo (plain names only; templates stay decorated)."""
    if name.startswith(".?A") and name.endswith("@@") and "?" not in name[3:] and "$" not in name:
        return "::".join(reversed(name[4:-2].split("@")))
    return name


def describe(words, vts, pointer_only=False):
    """words: one position's readings over the calls -> 'cFoo 20/24, cBar 4/24' or ''."""
    n = len(words)
    seen = Counter()
    for w in words:
        if w is not None and w[0] == "n":
            seen[f"{undecorate(w[1])} (ours)"] += 1
            continue
        if w is None or w[1] not in vts:
            continue
        name, off = vts[w[1]]
        face = f" face +{off:#x}" if off else ""
        if w[0] == "p":
            seen[f"{name}{face}"] += 1
        elif not pointer_only:
            seen[f"= {name}{face} (embedded)"] += 1
    return ", ".join(f"{k} {v}/{n}" for k, v in seen.most_common())


def cmd_report(args):
    vts, nm = vtables(), names()
    states, hits = parse(args.run)
    wanted = [int(r, 16) for r in args.rva] or sorted(states)
    result = []
    for rva in wanted:
        hs = hits.get(rva, [])
        entry = {"rva": f"0x{rva:x}", "name": nm.get(rva, ""), "state": states.get(rva, "not listed"), "calls": len(hs)}
        if hs:
            entry["from"] = [f"{k} x{v}" for k, v in Counter(h[0] for h in hs).most_common(4)]
            entry["ecx"] = describe([h[1] for h in hs], vts, pointer_only=True)
            where = Counter(h[4][0] for h in hs if h[4])
            if where:
                words = {"s": "on the stack", "i": "in the image (static)", "o": "heap or elsewhere", "-": "not a pointer"}
                entry["ecx_where"] = ", ".join(f"{words.get(k, k)} {v}/{len(hs)}" for k, v in where.most_common())
            entry["args"] = {k + 1: d for k in range(len(hs[0][2])) if (d := describe([h[2][k] for h in hs], vts, True))}
            entry["fields"] = {f"+{4 * k:#x}": d for k in range(len(hs[0][3])) if (d := describe([h[3][k] for h in hs], vts))}
        result.append(entry)
    if args.json:
        print(json.dumps(result, indent=1))
        return
    for e in result:
        print(f"{e['rva']} {e['name']}: {e['state']}, {e['calls']} cases recorded")
        if not e["calls"]:
            continue
        print(f"  from: {'; '.join(e['from'])}")
        print(f"  ecx: {e['ecx'] or '(no known class)'}" + (f"; points {e['ecx_where']}" if e.get("ecx_where") else ""))
        for k, d in e["args"].items():
            print(f"  stack word {k}: {d}")
        if args.fields:
            for k, d in e["fields"].items():
                print(f"  *ecx {k}: {d}")
        elif e["fields"]:
            print(f"  ({len(e['fields'])} words of *ecx name a class: --fields)")


DERIVED_GLOBALS = tsdb.ROOT / "db" / "derived-globals.jsonl"


def derived_globals(runs):
    """Pointer cells whose every reading, over the runs, was an object of one class at its primary face: rows
    {"rva", "type": "cFoo*", "kind": "p" (object elsewhere) or "s" (static object), "source": "runtime"}. A cell that
    held two classes, a secondary face, a template or a vtable no class in db/ owns is left out. Tentative: the class
    is the object's own (most derived) one, as seen in these runs; another session may put a sibling class there."""
    vts = vtables()
    seen = defaultdict(set)
    for run in runs:
        for rva, readings in parse_globals(run).items():
            for kind, cls in readings:
                if kind == "o":
                    seen[rva].add(None)  # an object starts here: not a pointer cell
                elif isinstance(cls, tuple):
                    name = undecorate(cls[1])
                    seen[rva].add((kind, None if name.startswith(".?") else name))
                else:
                    name, off = vts.get(cls, (None, 0))
                    seen[rva].add((kind, name if not off else None))
    rows = []
    for rva in sorted(seen):
        if len(seen[rva]) == 1:
            (reading,) = seen[rva]
            if reading and reading[1]:
                rows.append({"rva": f"{rva:#x}", "type": reading[1] + "*", "kind": reading[0], "source": "runtime"})
    return rows


def cmd_globals(args):
    """The class behind each global cell: `0xRVA name: kind class` (a cell that changed shows each reading)."""
    if args.write:
        rows = derived_globals([args.run] + args.rva)
        DERIVED_GLOBALS.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8", newline="\n")
        print(f"{len(rows)} pointer cells -> {DERIVED_GLOBALS.name}")
        return
    vts, nm = vtables(), names()
    kinds = {"o": "static object", "s": "-> static", "p": "->"}
    cells = parse_globals(args.run)
    wanted = [int(r, 16) for r in args.rva] or sorted(cells)
    known = unknown = 0
    for rva in wanted:
        out = []
        for kind, cls in cells.get(rva, []):
            if isinstance(cls, tuple):
                out.append(f"{kinds[kind]} {undecorate(cls[1])} (ours)")
            elif cls in vts:
                name, off = vts[cls]
                out.append(f"{kinds[kind]} {name}" + (f" face +{off:#x}" if off else ""))
            elif args.all:
                out.append(f"{kinds[kind]} vtable {cls:#x} (no class in db)")
        if out:
            known += 1
            print(f"{rva:#x} {nm.get(rva, '')}: {'; then '.join(out)}")
        elif rva in cells:
            unknown += 1
        elif args.rva:
            print(f"{rva:#x} {nm.get(rva, '')}: not recorded (no object behind it during the run)")
    print(f"{known} cells with a known class" + (f", {unknown} with a vtable no class in db/ owns (--all)" if unknown else ""))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("sites")
    s.add_argument("rva", nargs="+")
    s.add_argument("--callers", action="store_true")
    s.add_argument("--out", default=str(tsdb.main_root() / "local/argclass/sites.txt"))
    s.set_defaults(fn=cmd_sites)
    r = sub.add_parser("report")
    r.add_argument("run")
    r.add_argument("rva", nargs="*")
    r.add_argument("--fields", action="store_true")
    r.add_argument("--json", action="store_true")
    r.set_defaults(fn=cmd_report)
    g = sub.add_parser("globals", help="the class behind each global cell of a run (all cells, or the ones given)")
    g.add_argument("run")
    g.add_argument("rva", nargs="*")
    g.add_argument("--all", action="store_true", help="also vtables no class in db/ owns")
    g.add_argument("--write", action="store_true",
                   help="write db/derived-globals.jsonl from the runs given (every argument is a run file then): the "
                        "pointer cells with one class, which tools/annotate.py types in the Ghidra program")
    g.set_defaults(fn=cmd_globals)
    args = ap.parse_args()
    args.fn(args)


if __name__ == "__main__":
    main()
