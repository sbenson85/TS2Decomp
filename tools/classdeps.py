"""What has to be done below a class before it can be done bottom-up: the dependency order of open work.

Unfinished functions call other unfinished functions, directly (db/functions.jsonl, db/tail-calls.jsonl) and through
traced virtual and indirect calls (db/indirect-calls.jsonl; docs/orchestrator.md, "Virtual calls are dependencies like
direct calls"). This tool follows those edges down from the classes asked for, FUNCTION by function (grouping by class
first joins classes whose functions are not mutually recursive: measured 2026-12-01, a 1.47 MB class "cycle" was 8 KB
of real function cycles), joins mutually recursive functions into one group, gives every function a layer (0 calls
nothing unfinished; layer N calls only layers below N) and prints per class how much is open and at which layers.

Dispatch sites are not followed: an indirect call site whose traces reached more than --fanout targets (default 3:
message and event fan-out, generic containers), and the cIGZUnknown slots 0-2 (QueryInterface, AddRef, Release).
Such a site depends on the receiver's INTERFACE (declare it, with names and types), not on every implementation;
followed, they tie 860 functions into one cycle. They are counted per class ("dispatch") so they can be looked at.

Done means verified, trace-verified, replaced, library or third-party code, or a stub of one; functions under 5 bytes
and `shared_vf_*` bodies are never work items. Caveats: an indirect call no trace reached is not an edge
(tools/vcallees.py lists a class's untraced sites), and an edge says "calls", not "must be replaced first": a lane may
call an unfinished callee through OriginalFunction<> when the harness can run it.

Usage: tools/py -I tools/classdeps.py <Class> [<Class> ...] [--fanout N] [--no-indirect] [--functions] [--json]
  <Class>       a class name as in function names (cTSObject, nTSSG::cObjectModule; the unqualified name also matches)
  --fanout N    follow indirect sites with at most N traced targets (default 3; 0 = follow all)
  --no-indirect direct and tail calls only
  --functions   also list the asked classes' functions with their layer
  --cycles      list the function cycles that span more than one class
  --why A B     print the calls from class A's open functions into class B's
"""
import argparse
import json
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent


def class_of(name, rva):
    if "::" not in name or name.startswith(("FUN_", "thunk_")):
        return name if not name.startswith(("FUN_", "thunk_")) else f"({rva})"
    return name.rsplit("::", 1)[0]


def load(indirect=True, fanout=3):
    """(funcs, open function rva -> name, function edges rva -> set, rva -> count of dispatch sites not followed)."""
    funcs = {f["rva"]: f for f in tsdb.functions()}
    callees = {rva: set(f["callees"]) for rva, f in funcs.items()}
    tail = ROOT / "db/tail-calls.jsonl"
    if tail.exists():
        for e in map(json.loads, open(tail)):
            if e["rva"] in callees:
                callees[e["rva"]].update(e["targets"])
    dispatch = defaultdict(int)
    if indirect:
        for row in tsdb.indirect_calls():
            fn = row.get("function")
            if fn not in callees:
                continue
            generic = row.get("slot") is not None and row["slot"] <= 2 and row.get("shape") == "mem"
            if fanout and (len(row["targets"]) > fanout or generic):
                dispatch[fn] += 1
                continue
            callees[fn].update(row["targets"])
    names = {n["rva"]: n["name"] for n in map(json.loads, open(ROOT / "db/names.jsonl"))}
    status = tsdb.load_status()
    library = tsdb.library_rvas() | tsdb.third_party_rvas()
    targets = tsdb.thunk_targets(funcs)
    done = tsdb.resolve_done({r for r, e in status.items() if e["status"] in ("verified", "trace-verified", "replaced")}
                             | library, funcs, targets)

    def final(rva):
        seen = set()
        while rva in targets and rva not in seen:
            seen.add(rva)
            rva = targets[rva]
        return rva

    open_fns = {}
    for rva, f in funcs.items():
        n = names.get(rva) or f["name"]
        if rva in done or f["thunk"] or rva in targets or f["size"] < 5 or n.split("::")[-1].startswith("shared_vf_"):
            continue
        open_fns[rva] = n
    edges = {}
    for rva in open_fns:
        out = set()
        for c in callees[rva]:
            if "!" in c or c not in funcs:
                continue
            c = final(c)
            if c in open_fns and c != rva:
                out.add(c)
        edges[rva] = out
    return funcs, open_fns, edges, dispatch


def sccs(nodes, edges):
    """Tarjan, iterative: the strongly connected components of the subgraph on `nodes`, callees first."""
    nodes = set(nodes)
    index, low, on, stack, out, n = {}, {}, set(), [], [], 0
    for root in sorted(nodes):
        if root in index:
            continue
        work = [(root, iter(sorted(d for d in edges.get(root, ()) if d in nodes)))]
        index[root] = low[root] = n
        n += 1
        stack.append(root)
        on.add(root)
        while work:
            v, it = work[-1]
            for w in it:
                if w not in index:
                    index[w] = low[w] = n
                    n += 1
                    stack.append(w)
                    on.add(w)
                    work.append((w, iter(sorted(d for d in edges.get(w, ()) if d in nodes))))
                    break
                if w in on:
                    low[v] = min(low[v], index[w])
            else:
                work.pop()
                if work:
                    low[work[-1][0]] = min(low[work[-1][0]], low[v])
                if low[v] == index[v]:
                    comp = []
                    while True:
                        w = stack.pop()
                        on.discard(w)
                        comp.append(w)
                        if w == v:
                            break
                    out.append(comp)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("classes", nargs="+")
    ap.add_argument("--fanout", type=int, default=3)
    ap.add_argument("--no-indirect", action="store_true")
    ap.add_argument("--functions", action="store_true")
    ap.add_argument("--cycles", action="store_true")
    ap.add_argument("--why", nargs=2, metavar=("A", "B"))
    ap.add_argument("--json", action="store_true")
    args = ap.parse_args()
    funcs, open_fns, edges, dispatch = load(not args.no_indirect, args.fanout)
    cls = {rva: class_of(n, rva) for rva, n in open_fns.items()}
    members = defaultdict(list)
    for rva, c in cls.items():
        members[c].append(rva)

    def resolve(q):
        if q in members:
            return q
        hits = [c for c in members if c.split("::")[-1] == q]
        if len(hits) != 1:
            sys.exit(f"{q}: " + ("no class with open functions (done, or not a class name)" if not hits
                                 else "several: " + ", ".join(sorted(hits))))
        return hits[0]

    if args.why:
        a, b = resolve(args.why[0]), resolve(args.why[1])
        n = 0
        for caller in sorted(members[a]):
            for callee in sorted(edges[caller]):
                if cls[callee] == b:
                    n += 1
                    print(f"  {caller} {open_fns[caller]}  ->  {callee} {open_fns[callee]}")
        print(f"{n} call(s) from {a} into {b}")
        return

    roots = [resolve(q) for q in args.classes]
    seen = {r for c in roots for r in members[c]}
    frontier = list(seen)
    while frontier:
        nxt = []
        for f in frontier:
            for d in edges[f]:
                if d not in seen:
                    seen.add(d)
                    nxt.append(d)
        frontier = nxt
    comps = sccs(seen, edges)
    comp_of = {f: i for i, comp in enumerate(comps) for f in comp}
    clayer = {}
    for i, comp in enumerate(comps):  # callees come first in Tarjan's order
        below = {comp_of[d] for f in comp for d in edges[f] if comp_of[d] != i}
        clayer[i] = 1 + max((clayer[b] for b in below), default=-1)
    layer = {f: clayer[comp_of[f]] for f in seen}

    by_class = defaultdict(list)
    for f in seen:
        by_class[cls[f]].append(f)
    rows = []
    for c, fs in by_class.items():
        rows.append({"class": c, "functions": len(fs), "bytes": sum(funcs[f]["size"] for f in fs),
                     "min_layer": min(layer[f] for f in fs), "max_layer": max(layer[f] for f in fs),
                     "ready": sum(1 for f in fs if layer[f] == 0), "dispatch": sum(dispatch.get(f, 0) for f in fs),
                     "asked": c in roots})
    rows.sort(key=lambda r: (r["max_layer"], -r["bytes"]))
    cross = [comp for comp in comps if len({cls[f] for f in comp}) > 1]
    if args.json:
        json.dump({"classes": rows, "cycles": [[open_fns[f] for f in comp] for comp in cross]}, sys.stdout, indent=1)
        return
    named = [r for r in rows if not r["class"].startswith("(")]
    loose = [r for r in rows if r["class"].startswith("(")]
    print(f"open work under {', '.join(roots)}: {len(seen)} functions, {sum(r['bytes'] for r in rows) / 1024:.0f} KB, "
          f"in {len(named)} classes and {len(loose)} unnamed/free functions; deepest layer {max(layer.values())}; "
          f"{len(cross)} function cycle(s) spanning classes")
    print("a class can be finished once everything up to its max layer is done; 'ready' functions call nothing open")
    print(" layers   fn  ready     KB  dispatch  class")
    for r in named:
        print(f" {r['min_layer']:2}-{r['max_layer']:<2} {r['functions']:5} {r['ready']:5} {r['bytes'] / 1024:7.1f}  "
              f"{r['dispatch']:6}   {r['class']}{'  <== asked' if r['asked'] else ''}")
    if loose:
        per_layer = defaultdict(lambda: [0, 0])
        for r in loose:
            per_layer[r["max_layer"]][0] += 1
            per_layer[r["max_layer"]][1] += r["bytes"]
        print("unnamed/free functions by layer: " + ", ".join(
            f"L{k}: {n} ({b / 1024:.0f} KB)" for k, (n, b) in sorted(per_layer.items())))
    if args.cycles:
        for comp in sorted(cross, key=len, reverse=True):
            print(f"cycle of {len(comp)} (layer {layer[comp[0]]}): "
                  + ", ".join(sorted(open_fns[f] for f in comp))[:400])
    if args.functions:
        for c in roots:
            for f in sorted(members[c], key=lambda f: (layer[f], f)):
                print(f"  L{layer[f]:<2} {f:>9} {funcs[f]['size']:5}B  {open_fns[f]}")


if __name__ == "__main__":
    main()
