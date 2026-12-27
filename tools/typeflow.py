#!/usr/bin/env python3
"""Types carried through the call graph of the shared Ghidra program: shapes from the image, parameter types from callers.

    tools/py -I tools/typeflow.py shapes                      # local/shapes.jsonl from the image (about 4 minutes)
    tools/py -I tools/typeflow.py pass --subsystem scenegraph # one round: read the callers' argument types, record
    tools/py -I tools/typeflow.py run --subsystem scenegraph  # rounds with a reload between, until nothing new
    tools/py -I tools/typeflow.py rets                        # return types and constructors' classes, whole image
    tools/py -I tools/typeflow.py runtime RUN.txt ...         # `this` / parameter classes seen in a game run (argclass)
    tools/py -I tools/typeflow.py show 0xRVA ...              # a function's shape and derived types

Shape: what the image settles for a function nobody has given a signature: the stack words its rets pop (one `ret N`
on every path, decoding complete) and whether it reads ecx before writing it. ecx read first: `__thiscall` with that
many stack words; otherwise, with stack words, `__stdcall`. A function that pops nothing and takes no ecx has no shape
(`__cdecl` with an unknown count). The program applies shapes before every other signature (tools/ghidra/ApplyDb.java),
with undefined parameters and return, so the decompiler tracks the stack across direct calls and goes on inferring.

Derived types (db/derived-types.jsonl): per shaped function and parameter position (`this`, 1, 2, ...), the class
pointer its callers pass, where every caller that knows a class passes the same one (`votes`: how many call sites
say so; one is enough, since most helpers of a class are called once each by typed code and the callers that know
nothing yet cannot disagree: a later round drops the position when they come to). A round reads the pseudo-code of the scope's functions, so
a type derived in one round names slot calls in the callee and can reach that callee's own callees in the next.
These are suggestions the program shows (as `this` / parameter types), tentative by nature: a lane's or our compiled
signature for the same function replaces the shape and its types entirely. Derived, never hand-edited; a position
whose callers come to disagree is dropped.

A function's own body adds two things (the `/rettypes` endpoint; votes 0 in the file): `ret`, the class pointer every
return path returns (a getter of a typed global or field, a constructor returning `this`), which the program applies
where the signature leaves the return open (undefined, or `void*`); and `this` for a function that stores vtables at
`this` + 0, the most derived of the classes stored (a constructor or destructor: exact, so it outranks the callers).

A game run adds a third source (`runtime`; votes -N in the file, N the calls recorded): the class an object really had
at the function's entry in every recorded call (tools/argclass.py), for `this` of a `__thiscall` shape and for the
stack words inside the shape's count. It fills only positions nothing static has typed, a later round's caller type
replaces it, and a round's conflict does not drop it. It is the most derived class every recorded object was (the nearest base they share when they differ; for a pointer
to a secondary face, the bases at that offset), which may be finer than the declared type when a run saw one subclass; and a class with
no vtable of its own whose first member has one reads as that member's class (dropped where the same vtable shows
again further into the object: a structure or array of them). Tentative like the rest.

Only the coordinator runs `pass` / `run` / `rets` (they reload the server). tools/slotcover.py measures the effect.
"""
import argparse
import importlib.util
import json
import subprocess
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
DERIVED = ROOT / "db" / "derived-types.jsonl"
GENERIC = {"cIGZUnknown*", "cRZUnknown*"}  # true of everything counted: never worth a vote against a finer class


def shapes_path():
    return tsdb.main_root() / "local" / "shapes.jsonl"


def shape_of(rets, complete, ecx_first):
    """(cc, stack words) or None. rets: the set of byte counts the function's rets pop."""
    if not complete or not rets or len(rets) != 1:
        return None
    n = next(iter(rets))
    if n is None or n % 4 or n > 64:
        return None
    if ecx_first:
        return "__thiscall", n // 4
    if n:
        return "__stdcall", n // 4
    return None


def compute_shapes():
    import arity
    img = arity.original_image()
    library = set(tsdb.library_rvas())
    out = []
    funcs = tsdb.functions()
    rvas = sorted(funcs) if isinstance(funcs, dict) else sorted(f["rva"] for f in funcs)
    for r in sorted(rvas, key=lambda x: int(x, 16)):
        if r in library:
            continue
        rva = int(r, 16)
        try:
            s = shape_of(img.rets(rva), img.complete.get(rva), arity.ecx_first(img, rva))
        except Exception:  # noqa: BLE001 - undecodable: no shape
            s = None
        if s:
            out.append({"rva": f"{rva:#x}", "cc": s[0], "words": s[1]})
    return out


def load_jsonl(path):
    if not path.exists():
        return []
    return [json.loads(l) for l in path.open(encoding="utf-8") if l.strip()]


def facts_rets():
    """The `rets` list of the facts file: every derived return type (ApplyDb sets it where the signature leaves it open)."""
    return [{"rva": r["rva"], "type": r["types"]["ret"]} for r in load_jsonl(DERIVED) if "ret" in r["types"]]


def named_classes():
    """Classes the derived types name: tools/annotate.py gives each a structure, or the types could not be applied."""
    return {t.rstrip("*") for r in load_jsonl(DERIVED) for t in r["types"].values()}


def own_class(vts, by_vtable, bases):
    """The class of a function that stores these vtables at `this` + 0: the one every other stored class is a base of
    (a constructor stores its bases' first, a destructor its own first). None when they are no chain."""
    names = {by_vtable[v] for v in vts if v in by_vtable}
    for n in names:
        if all(o == n or o in bases.get(n, ()) for o in names):
            return n
    return None


def class_tables():
    by_vtable, bases = {}, {}
    for c in tsdb.jsonl("classes.jsonl"):
        bases[c["name"]] = set(c.get("bases", []))
        for t in c["vftables"]:
            if t["offset"] == 0 and t.get("rva"):
                by_vtable[t["rva"]] = c["name"]
    return by_vtable, bases


def self_types(rows, by_vtable, bases):
    """/rettypes rows -> {rva: {"ret": type, "this": type}}: what a function's own body settles."""
    out = {}
    for r in rows:
        t = {}
        if r.get("ret") and r["ret"] not in GENERIC:
            t["ret"] = r["ret"]
        cls = own_class(r.get("vts", []), by_vtable, bases)
        if cls:
            t["this"] = cls + "*"
        if t:
            out[r["rva"]] = t
    return out


def facts_shapes():
    """The `shapes` list of the facts file (tools/annotate.py): each shape with its derived types, if any."""
    derived = {r["rva"]: r["types"] for r in load_jsonl(DERIVED)}
    out = []
    for s in load_jsonl(shapes_path()):
        t = derived.get(s["rva"])
        out.append(dict(s, types=t) if t else s)
    return out


def decide(votes, callers, min_votes=1):
    """votes: {(rva, position): Counter(type)}; callers: {rva: number of calling functions}.
    -> {rva: {position: type}}, {rva: {position: votes}}, conflicts (positions whose callers disagree)."""
    types, counts, conflicts = defaultdict(dict), defaultdict(dict), set()
    for (rva, pos), c in votes.items():
        fine = Counter({t: n for t, n in c.items() if t not in GENERIC}) or c
        if len(fine) != 1:
            conflicts.add((rva, pos))
            continue
        (t, n), = fine.items()
        if n >= min_votes or callers.get(rva, 0) <= 1:
            types[rva][pos] = t
            counts[rva][pos] = n
    return types, counts, conflicts


def tally(sites, shapes):
    """Votes from /calltypes sites, for callees that have a shape (their parameter positions are then the program's)."""
    votes = defaultdict(Counter)
    for s in sites:
        shape = shapes.get(s["to"])
        if not shape:
            continue
        args = s["args"]
        this = shape["cc"] == "__thiscall"
        if this != bool(s.get("this")) or len(args) != shape["words"] + (1 if this else 0):
            continue  # the program holds another signature for it (ours, a lane's): nothing to derive
        for i, t in enumerate(args):
            if t:
                votes[(s["to"], "this" if this and i == 0 else str(i if this else i + 1))][t] += 1
    return votes


def merge(old, types, counts, conflicts):
    """The file's rows after a round: new positions added, positions now in conflict dropped. -> (rows, added, dropped)."""
    cur = {r["rva"]: {"types": dict(r["types"]), "votes": dict(r.get("votes", {}))} for r in old}
    added = dropped = 0
    for rva, pos in conflicts:
        if rva in cur and pos in cur[rva]["types"] and cur[rva]["votes"].get(pos, 0) >= 0:  # runtime types stay
            del cur[rva]["types"][pos]
            cur[rva]["votes"].pop(pos, None)
            dropped += 1
    for rva, ts in types.items():
        row = cur.setdefault(rva, {"types": {}, "votes": {}})
        for pos, t in ts.items():
            if row["types"].get(pos) != t:
                added += 1
            row["types"][pos] = t
            row["votes"][pos] = counts[rva][pos]
    rows = [{"rva": rva, "types": dict(sorted(v["types"].items())), "votes": dict(sorted(v["votes"].items()))}
            for rva, v in sorted(cur.items(), key=lambda kv: int(kv[0], 16)) if v["types"]]
    return rows, added, dropped


def runtime_types(runs, shapes, old):
    """{rva: {pos: type}}, {rva: {pos: -calls}} from argclass runs: unanimous classes for positions the shape has and
    nothing static has typed."""
    import argclass
    vts = {}
    for c in tsdb.jsonl("classes.jsonl"):
        for vt in c["vftables"]:
            # The class and its bases that start at this face, most derived first: what a pointer to the face can be.
            chain = [b for b, o in zip(c["bases"], c["base_offsets"]) if o == vt["offset"]]
            if not vt["offset"]:
                chain.insert(0, c["name"])
            vts[int(vt["rva"], 16)] = chain
    seen = defaultdict(lambda: defaultdict(list))  # rva -> pos -> [class or None per call]
    for run in runs:
        for rva, hits in argclass.parse(run)[1].items():
            shape = shapes.get(f"{rva:#x}")
            if not shape:
                continue
            for _, ecx, args, fields, *_ in hits:
                # The same vtable again further into the object: not an object of that class but a structure (or an
                # array) whose first member is one, which has no vtable of its own to name it.
                if ecx and ecx[0] == "p" and any(f == ("v", ecx[1]) for f in fields[1:]):
                    ecx = None
                words = ([("this", ecx)] if shape["cc"] == "__thiscall" else []) +                         [(str(k + 1), w) for k, w in enumerate(args[:shape["words"]])]
                for pos, w in words:
                    chain = None
                    if w and w[0] == "p":
                        chain = vts.get(w[1])
                    elif w and w[0] == "n":
                        chain = [argclass.undecorate(w[1])]
                    seen[f"{rva:#x}"][pos].append(chain)
    static = {r["rva"]: {p for p in r["types"] if r.get("votes", {}).get(p, 0) >= 0} for r in old}
    types, counts = defaultdict(dict), defaultdict(dict)
    for rva, by_pos in seen.items():
        for pos, chains in by_pos.items():
            if not all(chains):
                continue
            # The most derived class every recorded object is: one class, or the nearest base they share.
            name = next((n for n in chains[0] if all(n in c for c in chains)), None)
            if not name or name.startswith(".?") or name + "*" in GENERIC:
                continue
            names = chains
            if pos in static.get(rva, ()):
                continue
            types[rva][pos] = name + "*"
            counts[rva][pos] = -len(names)
    return types, counts


def ghidra():
    spec = importlib.util.spec_from_file_location("ghidra_client", ROOT / "tools" / "ghidra.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def scope(subsystems):
    funcs = tsdb.functions()
    known = set(funcs) if isinstance(funcs, dict) else {f["rva"] for f in funcs}
    library = set(tsdb.library_rvas())
    rows = tsdb.jsonl("subsystems.jsonl")
    return sorted((r["rva"] for r in rows if (not subsystems or r["subsystem"] in subsystems) and r["rva"] in known
                   and r["rva"] not in library), key=lambda x: int(x, 16))


def caller_counts():
    funcs = tsdb.functions()
    rows = funcs.values() if isinstance(funcs, dict) else funcs
    n = Counter()
    for f in rows:
        for c in set(f.get("callees", [])):
            n[c] += 1
    return n


def one_pass(g, rvas, shapes, batch=250):
    sites, done, failed = [], 0, 0
    for i in range(0, len(rvas), batch):
        r = g.request("/calltypes", {"rvas": rvas[i:i + batch]})
        sites += r["sites"]
        done += r["decompiled"]
        failed += r["failed"]
        print(f"   {min(i + batch, len(rvas))} of {len(rvas)} functions read, {len(sites)} typed call sites", flush=True)
    types, counts, conflicts = decide(tally(sites, shapes), caller_counts())
    own = read_self(g, rvas, batch)
    for rva, t in own.items():  # a function's own body outranks its callers (a constructor's class is exact)
        for pos, ty in t.items():
            types[rva][pos] = ty
            counts[rva][pos] = 0
            conflicts.discard((rva, pos))
    rows, added, dropped = merge(load_jsonl(DERIVED), types, counts, conflicts)
    return rows, added, dropped, done, failed


def read_self(g, rvas, batch=250):
    rows = []
    for i in range(0, len(rvas), batch):
        rows += g.request("/rettypes", {"rvas": rvas[i:i + batch]})["rows"]
        if (i // batch) % 20 == 19:
            print(f"   {min(i + batch, len(rvas))} of {len(rvas)} functions read for return types and stored vtables", flush=True)
    return self_types(rows, *class_tables())


def small_functions(limit):
    funcs = tsdb.functions()
    rows = funcs.values() if isinstance(funcs, dict) else funcs
    library = set(tsdb.library_rvas())
    return sorted((f["rva"] for f in rows if f["rva"] not in library and f.get("size", 0) <= limit), key=lambda x: int(x, 16))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("shapes")
    for name in ("pass", "run"):
        p = sub.add_parser(name)
        p.add_argument("--subsystem", action="append", default=[])
        p.add_argument("--rounds", type=int, default=6)
    rt = sub.add_parser("rets", help="one pass over every small function of the image: return types, constructors' classes")
    rt.add_argument("--max-size", type=int, default=128)
    ru = sub.add_parser("runtime", help="classes seen at function entry in game runs (tools/argclass.py run files)")
    ru.add_argument("runs", nargs="+")
    sh = sub.add_parser("show")
    sh.add_argument("rvas", nargs="+")
    a = ap.parse_args()
    if a.cmd == "shapes":
        rows = compute_shapes()
        shapes_path().write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8", newline="\n")
        c = Counter(r["cc"] for r in rows)
        print(f"typeflow: {len(rows)} shapes ({c['__thiscall']} thiscall, {c['__stdcall']} stdcall) -> {shapes_path()}")
        return 0
    shapes = {s["rva"]: s for s in load_jsonl(shapes_path())}
    if a.cmd == "show":
        derived = {r["rva"]: r for r in load_jsonl(DERIVED)}
        for r in a.rvas:
            r = f"{int(r, 16):#x}"
            print(f"{r}: shape {shapes.get(r) or 'none'}; derived {derived.get(r, {}).get('types') or 'none'}")
        return 0
    if not shapes:
        print("typeflow: no local/shapes.jsonl (tools/typeflow.py shapes, then tools/ghidra.py reload)")
        return 1
    if a.cmd == "runtime":
        old = load_jsonl(DERIVED)
        types, counts = runtime_types(a.runs, shapes, old)
        rows, added, dropped = merge(old, types, counts, set())
        DERIVED.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8", newline="\n")
        print(f"typeflow runtime: {sum(len(t) for t in types.values())} positions in {len(types)} functions from the runs, "
              f"{added} typed or changed (tools/ghidra.py reload to apply)")
        return 0
    g = ghidra()
    if a.cmd == "rets":
        own = read_self(g, small_functions(a.max_size))
        rows, added, dropped = merge(load_jsonl(DERIVED), own, {r: {p: 0 for p in t} for r, t in own.items()}, set())
        DERIVED.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8", newline="\n")
        print(f"typeflow rets: {len(own)} functions say something of themselves, {added} positions typed or changed; "
              f"{sum(len(r['types']) for r in rows)} positions in {len(rows)} functions now (tools/ghidra.py reload to apply)")
        return 0
    rvas = scope(set(a.subsystem))
    rounds = 1 if a.cmd == "pass" else a.rounds
    for n in range(1, rounds + 1):
        rows, added, dropped, done, failed = one_pass(g, rvas, shapes)
        DERIVED.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8", newline="\n")
        print(f"typeflow round {n}: {done} functions read ({failed} failed), {added} positions typed or changed, "
              f"{dropped} dropped; {sum(len(r['types']) for r in rows)} positions in {len(rows)} functions now")
        if a.cmd == "pass" or not (added or dropped):
            break
        r = subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "ghidra.py"), "reload"], capture_output=True, text=True)
        print("   " + (r.stdout.strip().splitlines() or ["reload: no output"])[-1])
        if r.returncode:
            print(r.stdout + r.stderr)
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
