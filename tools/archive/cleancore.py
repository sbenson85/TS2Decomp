"""The clean core: the finished code that is self-contained and free of raw calls (user direction 2026-12-01).

A function is in the clean core when
  1. it is verified (db/status), and
  2. its source file has no raw slot calls, no offset accesses, no hand-built vtable stores and no OriginalFunction<>
     calls (tools/shape.py's slot, offset, vtstore, original columns; --strict also wants no placeholder names, no
     pointer/word conversions, no object-taking free functions, and no GameAddress/GameText calls outside exempt
     infrastructure/static-init files: shape.py ph_uses, ptrword, freefn, gameaddr), and
  3. every function it calls is library code, a folded trivial body (shared_vf_*, which our classes
     write out themselves) or in the clean core too: direct and tail calls, and traced indirect calls except
     dispatch sites (tools/classdeps.py: more than --fanout traced targets, cIGZUnknown slots 0-2).
The core is the largest such set (functions are dropped until the rules hold), so it only grows when the code below
is clean first: the measure of "building on good foundations".

Prints the core's size, why the verified functions outside it are outside (own file not clean / a callee not clean /
a callee not done), the files whose cleaning would admit the most functions, and the unfinished callees that block
the most. With class names: the foundations of those classes, i.e. the finished functions their open work calls
that are not in the core, by file with the file's counts.

A source file's counts include its companion header's (X.cpp / X.size.cpp and X.h); the file table marks the
header's share (`[in X.h: vtstore 2]`), and --why and the class foundations say which file each count is in.

Granularity: shape counts are per FILE, so one raw call keeps every function of its file out (split or clean the
file). An indirect call no trace reached is not seen.

Retired as a headline metric (lane 261217zd): tools/imagefree.py measures the same goal on compiled objects.

Usage: tools/py -I tools/archive/cleancore.py [--strict] [--json] [--fanout N] [--shape FILE] [--max N] [--list] [--blockers] [--frontier] [--by-kb] [--what-if FILE ...] [--bundles] [--campaign SUB] [--max-items N] [Class ...]
  --shape FILE     a saved `tools/py -I tools/shape.py --json src` (it takes a few minutes; default: run it)
  --list           print the core's functions (rva, bytes, name, file)
  --blockers       trace clean-but-blocked functions transitively to their root dirty files and unfinished RVAs
  --frontier       list bottom-up restructuring targets (dirty files with no other dirty-file callees) and leaf unfinished callees
  --by-kb          sort --blockers and --frontier tables by transitive blocked/unlocked KB instead of function count
  --what-if ITEM   treat FILE (.cpp/.h) as clean or RVA (0x...) as done in memory and report what enters the core and what still blocks callers
  --bundles        sets of up to --max-items (default 8) dirty files and unfinished RVAs that unblock the most
                   together: "confirmed" runs the core's fixed point with them; "optimistic" also takes a done RVA's own
                   callees for granted
  --campaign SUB   --bundles with only that subsystem's functions as beneficiaries (blockers from any subsystem), in
                   three separate sections: dirty files only, unfinished RVAs only (greenfield), and both

Byte figures (the headline lines and --json `*_bytes`) are EA's own code with each byte once (tsdb.nested_ea_bytes, as
tools/status.py counts verified bytes); function counts and `gross_*_bytes` count records. Blocker rows show their
history in tools/stlprobe/ledger.jsonl (near-miss, collision, EA-code, matched); it never reclassifies anything.
"""
import argparse
import json
import re
import subprocess
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))  # tools/
import classdeps  # noqa: E402
import stlhints  # noqa: E402
import tsdb  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
RAW = ("slot", "offset", "vtstore", "original")
STRICT = ("ph_uses", "ptrword", "freefn", "gameaddr")


def shape_rows(path):
    if path:
        text = Path(path).read_text(encoding="utf-8")
    else:
        text = subprocess.run([sys.executable, "-I", str(ROOT / "tools/shape.py"), "--json", "src"], cwd=ROOT,
                              capture_output=True, text=True, check=True).stdout
    return {r["file"]: r for r in map(json.loads, filter(None, text.splitlines()))}


def companion_header(f):
    """The header whose counts a source file's row carries: X.cpp / X.size.cpp -> X.h; None for a header."""
    stem = re.sub(r"(?:\.size)?\.cpp$", "", f)
    return stem + ".h" if stem != f else None


def merged_row(shape, f):
    """The file's shape row with its companion header's counts added (X.cpp / X.size.cpp and X.h): a class is
    one thing, and a raw call or placeholder in its header is the class's (outside review 2026-12-01)."""
    row = shape.get(f)
    if row is None:
        return None
    h = shape.get(companion_header(f) or "")
    return row if h is None else {**row, **{k: row.get(k, 0) + h.get(k, 0) for k in RAW + STRICT}}


def attribution(shape, f, keys):
    """Which file a merged row's counts are in: 'X.cpp: slot 1; X.h: vtstore 2' (each file's nonzero counts of
    `keys`, the file's own first); '' when the merged row is clean."""
    parts = []
    for path in (f, companion_header(f)):
        row = shape.get(path or "")
        got = [f"{k} {row[k]}" for k in keys if row and row.get(k)]
        if got:
            parts.append(f"{Path(path).name}: {', '.join(got)}")
    return "; ".join(parts)


def header_note(shape, f, keys):
    """'  [in X.h: vtstore 2]' when some of a merged row's counts are its companion header's, else ''."""
    h = companion_header(f)
    row = shape.get(h or "")
    got = [f"{k} {row[k]}" for k in keys if row and row.get(k)]
    return f"  [in {Path(h).name}: {', '.join(got)}]" if got else ""


ea_own_rvas = tsdb.ea_own_rvas  # the ownership filter status.py uses
LEDGER = ROOT / "tools/stlprobe/ledger.jsonl"
LEDGER_CLASSES = {"near-miss": "STL-near-miss", "skipped-collision": "STL-collision", "ea-code": "EA-code",
                  "matched": "STL-matched"}


def load_ledger(path=LEDGER):
    """{rva: row} of tools/stlprobe/ledger.jsonl (read only): each RVA's prior investigation. A matched row wins,
    else the latest lane's. History only: it never classifies anything as library (db/library-matches.jsonl does,
    by byte proof)."""
    path = Path(path)
    if not path.exists():
        return {}
    out = {}
    rows = []
    for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip():
            continue
        try:
            row = json.loads(line)
            row["rva"]
        except (ValueError, KeyError, TypeError):
            print(f"warning: {path.name}:{n}: not a ledger row, skipped", file=sys.stderr)
            continue
        rows.append(row)
    for row in sorted(rows, key=lambda r: (r.get("outcome") == "matched", r.get("lane") or "")):
        out[row["rva"]] = row
    return out


def ledger_tag(row):
    """'[STL-near-miss: probe 665 B vs 659 B, lane X]' and the like for a ledger row."""
    kind = LEDGER_CLASSES.get(row.get("outcome"), f"STL-ledger {row.get('outcome')}")
    detail = []
    if row.get("outcome") == "near-miss" and row.get("nearest_bytes") is not None and row.get("size") is not None:
        detail.append(f"probe {row['nearest_bytes']} B vs {row['size']} B")
    if row.get("lane"):
        detail.append(f"lane {row['lane']}")
    return f"[{kind}{': ' + ', '.join(detail) if detail else ''}]"


def blocker_note(rva, ledger, stl):
    """The tag after a blocker row: its ledger history, else the STL hint, else ''."""
    if rva in ledger:
        return f"  {ledger_tag(ledger[rva])}"
    return f"  [STL-likely: {stl[rva]}]" if rva in stl else ""


def root_signature(rva, core, own_clean, src_of, deps):
    """Everything that has to happen before the verified function `rva` can enter the core: ('file', src) for each
    dirty file it is in or reaches, ('rva', u) for each unfinished function it reaches. The walk goes on through
    verified functions (cleaning a file does not clean what it calls) and stops at unfinished ones, whose own callees
    are what tells a confirmed closure from an optimistic one (BundleModel.closure)."""
    items, seen, todo = set(), {rva}, [rva]
    while todo:
        u = todo.pop()
        if u not in src_of:  # not verified
            items.add(("rva", u))
            continue
        if u not in own_clean:
            items.add(("file", src_of[u]))
        for d in deps(u):
            if d not in core and d not in seen:
                seen.add(d)
                todo.append(d)
    return frozenset(items)


def group_signatures(fns, core, own_clean, src_of, deps):
    """({signature: [functions]}, functions skipped because a root has no source file to clean)."""
    groups, hopeless = defaultdict(list), []
    for r in sorted(fns):
        sig = root_signature(r, core, own_clean, src_of, deps)
        if ("file", "") in sig:
            hopeless.append(r)
        else:
            groups[sig].append(r)
    return dict(groups), hopeless


def candidate_bundles(weights, max_items, top=40):
    """Item sets worth evaluating, from {signature: bytes it covers}. A candidate is an observed signature of at most
    `max_items` items, scored by every signature inside it; the best by score and by score per item (`top` of each)
    are then grown with the complementary signature that adds the most bytes per added item, up to `max_items`."""
    seeds = [s for s in weights if 0 < len(s) <= max_items]
    score = {s: sum(w for t, w in weights.items() if t <= s) for s in seeds}
    order = lambda s: sorted(s)  # noqa: E731
    best = sorted(seeds, key=lambda s: (-score[s], len(s), order(s)))[:top]
    dense = sorted(seeds, key=lambda s: (-score[s] / len(s), len(s), order(s)))[:top]
    out = {}
    for seed in dict.fromkeys(best + dense):
        cand = seed
        while len(cand) < max_items:
            gain = Counter()
            for t, w in weights.items():
                rest = t - cand
                if rest and len(cand) + len(rest) <= max_items:
                    gain[rest] += w
            if not gain:
                break
            cand |= max(sorted(gain, key=order), key=lambda s: (gain[s] / len(s), gain[s]))
        out[cand] = sum(w for t, w in weights.items() if t <= cand)
    return out


class BundleModel:
    """The core's fixed point with some dirty files cleaned and some unfinished functions done."""

    def __init__(self, shape, keys, core, own_clean, src_of, deps):
        self.shape, self.keys, self.core, self.own_clean, self.src_of, self.deps = shape, keys, core, own_clean, src_of, deps
        self.by_file = defaultdict(set)  # file or companion header -> dirty verified functions whose row counts it
        for r, f in src_of.items():
            if r not in own_clean and f in shape:
                self.by_file[f].add(r)
                if companion_header(f):
                    self.by_file[companion_header(f)].add(r)

    def closure(self, items, optimistic=False):
        """The functions that enter the core when `items` happen: verified ones and the done RVAs. A cleaned file is
        cleaned with its companion header. Confirmed (the default): a done RVA has to meet the core rules like any
        function, so one with unfinished or dirty callees stays out, and so do its callers. Optimistic: the done RVAs
        are taken to be in the core whatever they call."""
        cleaned = {p for kind, f in items if kind == "file" for p in (f, companion_header(f)) if p}
        done = {u for kind, u in items if kind == "rva"}
        extra = self.own_clean - self.core
        for p in cleaned:
            for r in self.by_file.get(p, ()):
                f = self.src_of[r]
                if not any(self.shape.get(q, {}).get(k) for q in (f, companion_header(f) or "")
                           if q not in cleaned for k in self.keys):
                    extra.add(r)
        extra |= done
        while True:
            drop = {r for r in extra if not (optimistic and r in done)
                    and any(d not in self.core and d not in extra for d in self.deps(r))}
            if not drop:
                return extra
            extra -= drop


def plan_bundles(model, groups, size_of, max_items, show, beneficiaries=None, measure=None):
    """The best `show` bundles for the signature `groups`, ranked by confirmed bytes, then optimistic bytes. Gains
    count the functions of `beneficiaries` (all when None) entering the core, never the done RVAs themselves. A bundle
    with more than half of its items in a better one is left out. `measure` (set -> bytes) gives the reported and
    ranking bytes (default: the sum of size_of). "exposed": the grouped functions that name any of the items, whether
    or not the bundle is enough for them (the caller measures them for the bundles it keeps)."""
    measure = measure or (lambda rs: sum(map(size_of, rs)))
    weights = {s: sum(map(size_of, rs)) for s, rs in groups.items()}
    rows = []
    for items, covered in candidate_bundles(weights, max_items).items():
        done = {u for kind, u in items if kind == "rva"}

        def gained(optimistic):
            got = model.closure(items, optimistic) - done
            return got if beneficiaries is None else got & beneficiaries

        sure, hope = gained(False), gained(True)
        if not hope:
            continue
        inside = model.closure(items) | model.core
        needs = {u: sorted(d for d in model.deps(u) if d not in inside) for u in done - inside}
        exposed = {r for s, rs in groups.items() if s & items for r in rs}
        rows.append({"items": items, "confirmed": sure, "confirmed_bytes": measure(sure),
                     "optimistic": hope, "optimistic_bytes": measure(hope), "covered_bytes": covered,
                     "exposed": exposed, "needs": needs})
    rows.sort(key=lambda b: (-b["confirmed_bytes"], -b["optimistic_bytes"], len(b["items"]), sorted(b["items"])))
    picked = []
    for b in rows:
        if all(2 * len(b["items"] & p["items"]) <= len(b["items"]) for p in picked):
            picked.append(b)
            if len(picked) == show:
                break
    return picked[:max(show, 0)]


def blocker_class(rva, record, name, stl, ledger=None):
    """What kind of unfinished function a blocker is. A ledger row (prior investigation) comes before the guesses."""
    if ledger and rva in ledger:
        return LEDGER_CLASSES.get(ledger[rva].get("outcome"), "STL-ledger")
    if rva in stl or name.startswith("STL "):
        return "STL-likely"
    if "shared_vf_" in name:
        return "shared-folded"
    if record.get("thunk"):
        return "thunk"
    return "ordinary"


def campaign_rvas(rows, campaign):
    """RVAs of a subsystem from db/subsystems.jsonl rows; an `other` row counts under its call-graph guess."""
    of = lambda e: e.get("guess") or "other" if e["subsystem"] == "other" else e["subsystem"]  # noqa: E731
    return {e["rva"] for e in rows if of(e) == campaign}


def json_report(funcs, own, core, own_clean, verified, src_of, unknown_markers):
    """`--json`: byte and function counts of the three verified classes and the functions in each. `waiting` is
    verified in a clean file but calling outside the core; `dirty` is every other verified function. The `*_bytes`
    are EA's own code, each byte once (tsdb.nested_ea_bytes), so strict_core + waiting = file_clean and
    file_clean + dirty_file = ea_verified, exactly. The `*_fns` and `gross_*_bytes` count every function record
    (library and third-party too, overlaps twice): diagnostics only."""
    def gross(rs):
        return sum(funcs[r]["size"] for r in rs)

    waiting, dirty = own_clean - core, set(verified) - own_clean
    strict, wait, dirt = tsdb.nested_ea_bytes(funcs, own, core, own_clean, verified)
    return {"metric_version": tsdb.METRIC_VERSION,
            "strict_core_bytes": strict, "strict_core_fns": len(core),
            "waiting_bytes": wait, "waiting_fns": len(waiting),
            "file_clean_bytes": strict + wait, "file_clean_fns": len(own_clean),
            "dirty_file_bytes": dirt, "dirty_file_fns": len(dirty),
            "verified_bytes": strict + wait + dirt, "ea_verified_bytes": strict + wait + dirt,
            "gross_strict_core_bytes": gross(core), "gross_waiting_bytes": gross(waiting),
            "gross_file_clean_bytes": gross(own_clean), "gross_dirty_file_bytes": gross(dirty),
            "unknown_markers": unknown_markers,
            "core": [[r, funcs[r]["size"], src_of[r]] for r in sorted(core, key=lambda r: int(r, 16))],
            "waiting": sorted(waiting, key=lambda r: int(r, 16)),
            "dirty": sorted(dirty, key=lambda r: int(r, 16))}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("classes", nargs="*")
    ap.add_argument("--strict", action="store_true")
    ap.add_argument("--fanout", type=int, default=3)
    ap.add_argument("--shape")
    ap.add_argument("--max", type=int, default=25)
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--json", action="store_true",
                    help="print only one JSON object with the exact counts and function lists (tools/dashboard.py)")
    ap.add_argument("--blockers", action="store_true",
                    help="trace blocked clean-file functions transitively to root dirty files and unfinished RVAs")
    ap.add_argument("--frontier", action="store_true",
                    help="list bottom-up restructuring targets (dirty files with no other dirty-file callees) and leaf unfinished callees")
    ap.add_argument("--by-kb", action="store_true",
                    help="sort --blockers and --frontier tables by transitive blocked/unlocked KB instead of function count")
    ap.add_argument("--why", action="append", default=[], metavar="FILE",
                    help="what a source file's functions outside the core wait for (repeatable)")
    ap.add_argument("--what-if", action="append", default=[], metavar="ITEM",
                    help="treat FILE (.cpp/.h) as clean or RVA (0x...) as done in memory and report unlocked functions and remaining blockers")
    ap.add_argument("--bundles", action="store_true",
                    help="plan sets of dirty files and unfinished RVAs that unblock the most together")
    ap.add_argument("--campaign", metavar="SUBSYSTEM",
                    help="--bundles counting only that subsystem's functions as beneficiaries, plus its dirty-file view")
    ap.add_argument("--max-items", type=int, default=8, help="most files and RVAs in one bundle (default 8)")
    args = ap.parse_args()
    if args.max_items < 1:
        ap.error("--max-items must be at least 1")
    members = None
    if args.campaign:
        rows = tsdb.jsonl("subsystems.jsonl")
        members = campaign_rvas(rows, args.campaign)
        if not members:
            known = sorted({e["subsystem"] for e in rows})
            ap.error(f"--campaign {args.campaign}: no functions; subsystems: {', '.join(known)}")
        args.bundles = True

    shape = shape_rows(args.shape)
    keys = RAW + (STRICT if args.strict else ())
    funcs = {f["rva"]: f for f in tsdb.functions()}
    names = {n["rva"]: n["name"] for n in map(json.loads, open(ROOT / "db/names.jsonl"))}
    status = tsdb.load_status()
    library = tsdb.library_rvas() | tsdb.third_party_rvas() | tsdb.import_thunks(funcs)
    targets = tsdb.thunk_targets(funcs)
    for rva, tgt in tsdb.adjustor_thunk_targets(funcs).items():
        targets.setdefault(rva, tgt)
    lib_done = tsdb.resolve_done(library, funcs, targets)  # library, stubs of it, bodies under 5 bytes

    def final(rva):
        seen = set()
        while rva in targets and rva not in seen:
            seen.add(rva)
            rva = targets[rva]
        return rva

    callees = {rva: set(f["callees"]) for rva, f in funcs.items()}
    tail = ROOT / "db/tail-calls.jsonl"
    if tail.exists():
        for e in map(json.loads, open(tail)):
            if e["rva"] in callees:
                callees[e["rva"]].update(e["targets"])
    for row in tsdb.indirect_calls():
        fn = row.get("function")
        if fn not in callees:
            continue
        generic = row.get("slot") is not None and row["slot"] <= 2 and row.get("shape") == "mem"
        if args.fanout and (len(row["targets"]) > args.fanout or generic):
            continue
        callees[fn].update(row["targets"])

    # Folded trivial bodies (shared_vf_*: one address for identical bodies of unrelated classes) are never hooked;
    # our classes carry their own copy of the body, and unreplaced code keeps the original's. The trivial ones (no
    # callee, at most 32 bytes) are not a dependency; a larger folded body is real shared code and stays one.
    folded = {r for r, f in funcs.items()
              if (names.get(r) or f["name"]).split("::")[-1].startswith("shared_vf_") and r not in status and not f["callees"]
              and f["size"] <= 32}

    def deps(rva):
        out = set()
        for c in callees.get(rva, ()):
            if "!" in c or c not in funcs:
                continue
            c = final(c)
            if c != rva and c not in lib_done and c not in folded:
                out.add(c)
        return out

    verified = {r: e for r, e in status.items() if e["status"] == "verified" and r in funcs}
    src_of = {r: (e.get("src") or "").split(":")[0].replace("\\", "/") for r, e in verified.items()}

    def with_header(f):
        return merged_row(shape, f)

    def dirt(rva):
        row = with_header(src_of[rva])
        return None if row is None else sum(row[k] for k in keys)

    own_clean = {r for r in verified if dirt(r) == 0}
    core = set(own_clean)
    changed = True
    while changed:  # the largest set closed under "calls only library or core"
        drop = {r for r in core if any(d not in core for d in deps(r))}
        changed = bool(drop)
        core -= drop

    def size(rs):
        return sum(funcs[r]["size"] for r in rs) / 1024

    def name(r):
        st = status.get(r)
        if st and st.get("name"):
            return st["name"].split(" (")[0]
        return names.get(r) or funcs[r]["name"]

    core_paths = {p for r in core for p in (src_of[r], companion_header(src_of[r])) if p and p in shape}
    core_unknowns = sum(shape[p].get("unknown", 0) for p in core_paths)
    d3dx_seam = ROOT / "src/game/d3dx9.h"
    d3dx_code = re.sub(r"//[^\n]*", "", d3dx_seam.read_text(encoding="utf-8", errors="replace")) if d3dx_seam.exists() else ""
    d3dx_count = len(re.findall(r"OriginalFunction\s*<", d3dx_code))
    d3dx_note = f"  [{d3dx_count} external D3DX9 imports in src/game/d3dx9.h]" if d3dx_count else ""
    unk_note = f"  [{core_unknowns} UNKNOWN marker(s)]" if args.strict else ""
    ea_lib = tsdb.library_rvas()
    ea_own = ea_own_rvas(funcs, ea_lib, tsdb.third_party_entries(ea_lib))
    if args.json:
        print(json.dumps(json_report(funcs, ea_own, core, own_clean, verified, src_of, core_unknowns)))
        return

    def ea_kb(rs):
        return tsdb.ea_covered_bytes(funcs, ea_own, rs) / 1024

    ea_total = tsdb.covered_bytes(funcs, ea_own) / 1024
    strict_b, waiting_b, dirty_b = tsdb.nested_ea_bytes(funcs, ea_own, core, own_clean, verified)
    verified_b = strict_b + waiting_b + dirty_b
    core_ea_pct = 100 * (strict_b / 1024) / max(ea_total, 1e-9)
    core_ver_pct = 100 * strict_b / max(verified_b, 1)
    ledger = load_ledger()
    print(f"clean core{' (strict: also no placeholder names, pointer/word conversions, object-taking free functions or GameAddress/GameText)' if args.strict else ''}: {len(core)} functions, "
          f"{strict_b / 1024:.0f} KB  ({core_ea_pct:.1f}% of {ea_total:.0f} KB EA's own; "
          f"{core_ver_pct:.0f}% of {verified_b / 1024:.0f} KB verified, {len(verified)} fn){unk_note}{d3dx_note}")
    print(f"  bytes: EA's own code, each byte once (metric v{tsdb.METRIC_VERSION}); function counts and the tables' KB "
          f"are records (gross core record sum {size(core):.0f} KB)")
    # Archived and read-only: this used to record each clean-core sample on a clean main into quota.sqlite; the series
    # ended with the strict core (metric version 3), and a lookup must not write.
    no_file = [r for r in verified if dirt(r) is None]
    dirty = [r for r in verified if dirt(r)]
    blocked = [r for r in own_clean if r not in core]
    print(f"outside: {len(dirty)} fn / {dirty_b / 1024:.0f} KB in a file with raw calls; {len(blocked)} fn / "
          f"{waiting_b / 1024:.0f} KB in a clean file but calling outside the core; {len(no_file)} fn with no src file "
          f"that shape.py counted")

    # what the blocked ones wait for: first-order callees outside the core
    by_file, by_open = Counter(), Counter()
    for r in blocked:
        for d in deps(r):
            if d in core:
                continue
            if d in verified:
                by_file[src_of[d]] += 1
            else:
                by_open[d] += 1
    print(f"\nfinished files outside the core that clean-file functions call into (cleaning these grows the core; all-zero rows are themselves waiting on a callee), top {args.max}:")
    print("  callers  " + " ".join(f"{k:>8}" for k in keys) + "  file (with its header)")
    for f, n in by_file.most_common(args.max):
        row = with_header(f) or {}
        print(f"  {n:7}  " + " ".join(f"{row.get(k, '?'):>8}" for k in keys) + f"  {f}"
              + header_note(shape, f, keys))
    print(f"\nunfinished functions that clean-file functions call (decompile these first), top {args.max}:")
    top_open = by_open.most_common(args.max)
    stl_hints = stlhints.StlHints()
    stl_map = stl_hints.classify({d for d, _ in top_open})
    for d, n in top_open:
        st = status.get(d, {}).get("status", "-")
        tag = blocker_note(d, ledger, stl_map)
        print(f"  {n:7}  {d:>9} {funcs[d]['size']:5}B  [{st}]  {name(d)[:80]}{tag}")

    for f in args.why:
        mine = [r for r in verified if src_of[r] == f.replace("\\", "/")]
        waits = Counter()
        for r in mine:
            if r in core:
                continue
            for d in deps(r):
                if d not in core:
                    waits[(src_of[d] if d in verified else f"[open] {d} {name(d)[:60]}")] += 1
        where = attribution(shape, f.replace("\\", "/"), keys)
        print(f"\n{f}: {len(mine)} verified functions, {sum(1 for r in mine if r in core)} in the core; "
              f"own dirt {dirt(mine[0]) if mine else '?'}{' (' + where + ')' if where else ''}; "
              f"the others call outside the core into:")
        for w, n in waits.most_common(args.max):
            why = attribution(shape, w, keys)
            print(f"  {n:5}  {w}  {('(' + why + ')') if why else ''}")

    if args.what_if:
        sim_files, sim_rvas = [], set()
        for item in args.what_if:
            norm = item.replace("\\", "/").lstrip("./")
            if re.fullmatch(r"0x[0-9a-fA-F]+", norm):
                sim_rvas.add(norm.lower())
            else:
                sim_files.append(norm)
        missing_f = [p for p in sim_files if p not in shape]
        missing_r = [r for r in sorted(sim_rvas) if r not in funcs]
        if missing_f:
            print(f"\nwhat-if warning: not in shape.py output: {', '.join(missing_f)}")
        if missing_r:
            print(f"\nwhat-if warning: not in db/functions.jsonl: {', '.join(missing_r)}")
        sim_shape = {k: (dict(v, **{m: 0 for m in keys}) if k in sim_files else v) for k, v in shape.items()}

        def sim_dirt(rva):
            row = merged_row(sim_shape, src_of[rva])
            return None if row is None else sum(row[k] for k in keys)

        sim_own = {r for r in verified if sim_dirt(r) == 0} | (sim_rvas & set(funcs))
        sim_core = set(sim_own)
        sim_changed = True
        while sim_changed:
            drop = {r for r in sim_core if r not in sim_rvas and any(d not in sim_core for d in deps(r))}
            sim_changed = bool(drop)
            sim_core -= drop
        gained = (sim_core - core) - sim_rvas
        gained_all = sim_core - core
        sim_b = ea_kb(sim_core)
        pct_ea = 100 * sim_b / max(ea_total, 1e-9)
        pct_ver = 100 * sim_b / max(ea_kb(set(verified) | sim_rvas), 1e-9)
        label = ", ".join(sim_files + sorted(sim_rvas))
        rva_note = f" (plus {len(sim_rvas & set(funcs))} simulated RVA(s), {ea_kb(sim_rvas):.1f} KB)" if sim_rvas else ""
        print(f"\nwhat-if {len(sim_files) + len(sim_rvas)} target(s) ({label}):")
        print(f"  +{len(gained)} existing verified fn (+{ea_kb(core | gained) - strict_b / 1024:.1f} KB) enter the core{rva_note} -> "
              f"{len(sim_core)} functions, {sim_b:.0f} KB ({pct_ea:.1f}% of EA's own; {pct_ver:.1f}% of verified)")
        gained_by_file = defaultdict(list)
        for r in gained:
            gained_by_file[src_of[r]].append(r)
        if gained_by_file:
            print(f"  newly unlocked by file (top {args.max}):")
            for f, rs in sorted(gained_by_file.items(), key=lambda kv: (-sum(funcs[r]['size'] for r in kv[1]), -len(kv[1])))[: args.max]:
                tag = " [target]" if f in sim_files or companion_header(f) in sim_files else ""
                print(f"    {len(rs):4} fn  {size(rs):6.1f} KB  {f}{tag}")
        target_rvas = {r for r in verified if src_of[r] in sim_files or companion_header(src_of[r]) in sim_files} | sim_rvas
        near_miss = [r for r in sim_own - sim_core if r in target_rvas or (deps(r) & target_rvas)]
        if near_miss:
            rem_file, rem_open = Counter(), Counter()
            for r in near_miss:
                for d in deps(r):
                    if d in sim_core:
                        continue
                    if d in verified:
                        rem_file[src_of[d]] += 1
                    else:
                        rem_open[d] += 1
            print(f"  still blocked despite targets ({len(near_miss)} fn / {size(near_miss):.1f} KB in target or direct callers); remaining blockers (top {args.max}):")
            for f, n in rem_file.most_common(args.max):
                why = attribution(sim_shape, f, keys) or "clean file, calls outside the core"
                print(f"    {n:5}  {f}  ({why})")
            for d, n in rem_open.most_common(min(args.max, 10)):
                st = status.get(d, {}).get("status", "-")
                print(f"    {n:5}  [open] {d:>9} {funcs[d]['size']:5}B  [{st}]  {name(d)[:65]}{blocker_note(d, ledger, {})}")

    if args.blockers or args.frontier:
        blocked_set = set(blocked)
        root_file_fns, root_open_fns = defaultdict(set), defaultdict(set)
        sole_file_fns, sole_open_fns = defaultdict(set), defaultdict(set)
        for r in blocked:
            seen, q, rf, ro = {r}, [r], set(), set()
            while q:
                u = q.pop()
                for d in deps(u):
                    if d in core:
                        continue
                    if d in blocked_set:
                        if d not in seen:
                            seen.add(d)
                            q.append(d)
                    elif d in verified:
                        rf.add(src_of[d])
                    else:
                        ro.add(d)
            for f in rf:
                root_file_fns[f].add(r)
            for u in ro:
                root_open_fns[u].add(r)
            if len(rf) == 1 and not ro:
                sole_file_fns[next(iter(rf))].add(r)
            elif len(ro) == 1 and not rf:
                sole_open_fns[next(iter(ro))].add(r)

        if args.blockers:
            print(f"\ntransitive root dirty files holding back clean-file functions (top {args.max}):")
            print("  blocked   blk_KB  sole_ok  sole_KB    dirt  file (with its header)")
            file_key = (
                (lambda kv: (-size(kv[1]), -size(sole_file_fns[kv[0]]), -len(kv[1]), kv[0]))
                if args.by_kb
                else (lambda kv: (-len(kv[1]), -len(sole_file_fns[kv[0]]), kv[0]))
            )
            for f, rs in sorted(root_file_fns.items(), key=file_key)[: args.max]:
                row = with_header(f) or {}
                dsum = sum(row.get(k, 0) for k in keys)
                print(f"  {len(rs):7}  {size(rs):7.1f}  {len(sole_file_fns[f]):7}  {size(sole_file_fns[f]):7.1f}  {dsum:6}  {f}{header_note(shape, f, keys)}")
            print(f"\ntransitive root unfinished RVAs holding back clean-file functions (top {args.max}):")
            print("  blocked   blk_KB  sole_ok  sole_KB        rva    size  status    name")
            open_key = (
                (lambda kv: (-size(kv[1]), -size(sole_open_fns[kv[0]]), -len(kv[1]), kv[0]))
                if args.by_kb
                else (lambda kv: (-len(kv[1]), -len(sole_open_fns[kv[0]]), kv[0]))
            )
            top_root_open = sorted(root_open_fns.items(), key=open_key)[: args.max]
            root_stl = stl_hints.classify({u for u, _ in top_root_open})
            for u, rs in top_root_open:
                st = status.get(u, {}).get("status", "-")
                tag = blocker_note(u, ledger, root_stl)
                print(f"  {len(rs):7}  {size(rs):7.1f}  {len(sole_open_fns[u]):7}  {size(sole_open_fns[u]):7.1f}  {u:>9} {funcs[u]['size']:5}B  [{st:7}]  {name(u)[:70]}{tag}")

        if args.frontier:
            dirty_by_file = defaultdict(list)
            for r in dirty:
                dirty_by_file[src_of[r]].append(r)
            tier1, tier2 = [], []
            for f, rs in dirty_by_file.items():
                other_dirty, open_deps = set(), set()
                for r in rs:
                    for d in deps(r):
                        if d in core or d in own_clean:
                            continue
                        if d in verified:
                            if src_of[d] != f:
                                other_dirty.add(src_of[d])
                        else:
                            open_deps.add(d)
                if other_dirty:
                    continue
                row = with_header(f) or {}
                dsum = sum(row.get(k, 0) for k in keys)
                own_kb = size(rs)
                sole_kb = size(sole_file_fns[f])
                any_kb = size(root_file_fns[f])
                entry = (len(rs) + len(sole_file_fns[f]), own_kb + sole_kb, len(rs), own_kb, len(sole_file_fns[f]), sole_kb, len(root_file_fns[f]), any_kb, dsum, len(open_deps), f)
                if not open_deps:
                    tier1.append(entry)
                elif len(open_deps) <= 5:
                    tier2.append(entry)
            print(f"\nrestructuring frontier -- dirty files with NO other dirty-file callees and 0 unfinished callees (top {args.max}):")
            print("  unlocks  unl_KB  own_fn   own_KB  sole_blk  any_blk    dirt  file")
            t1_key = (lambda t: (-t[1], -t[0], t[8])) if args.by_kb else (lambda t: (-t[0], -t[3], t[8]))
            for _, unl_kb, own_n, own_kb, sole_n, _, any_n, _, dsum, _, f in sorted(tier1, key=t1_key)[: args.max]:
                print(f"  {own_n + sole_n:7}  {unl_kb:6.1f}  {own_n:6}  {own_kb:6.1f}  {sole_n:8}  {any_n:7}  {dsum:6}  {f}{header_note(shape, f, keys)}")
            print(f"\nrestructuring frontier -- dirty files with NO other dirty-file callees and 1..5 unfinished callees (top {args.max}):")
            print("  own_fn   own_KB  any_blk   any_KB  open    dirt  file")
            t2_key = (lambda t: (-(t[3] + t[7]), t[9], t[8])) if args.by_kb else (lambda t: (-(t[2] + t[6]), t[9], t[8]))
            for _, _, own_n, own_kb, _, _, any_n, any_kb, dsum, nopen, f in sorted(tier2, key=t2_key)[: args.max]:
                print(f"  {own_n:6}  {own_kb:6.1f}  {any_n:7}  {any_kb:7.1f}  {nopen:4}  {dsum:6}  {f}{header_note(shape, f, keys)}")
            leaf_open = []
            for u, rs in root_open_fns.items():
                open_sub = [d for d in deps(u) if d not in verified]
                if not open_sub:
                    leaf_open.append((len(rs), size(rs), len(sole_open_fns[u]), size(sole_open_fns[u]), u))
            print(f"\ndecompilation leaf frontier -- unfinished RVAs blocking clean files with 0 unfinished callees of their own (top {args.max}):")
            print("  blocked   blk_KB  sole_ok  sole_KB        rva    size  status    name")
            leaf_key = (
                (lambda t: (-t[1], -t[3], funcs[t[4]]['size']))
                if args.by_kb
                else (lambda t: (-t[0], -t[2], funcs[t[4]]['size']))
            )
            top_leaf_open = sorted(leaf_open, key=leaf_key)[: args.max]
            leaf_stl = stl_hints.classify({u for _, _, _, _, u in top_leaf_open})
            for blk_n, blk_kb, sole_n, sole_kb, u in top_leaf_open:
                st = status.get(u, {}).get("status", "-")
                tag = blocker_note(u, ledger, leaf_stl)
                print(f"  {blk_n:7}  {blk_kb:7.1f}  {sole_n:7}  {sole_kb:7.1f}  {u:>9} {funcs[u]['size']:5}B  [{st:7}]  {name(u)[:70]}{tag}")

    if args.bundles:
        dep_cache = {}

        def cached_deps(r):
            if r not in dep_cache:
                dep_cache[r] = deps(r)
            return dep_cache[r]

        model = BundleModel(shape, keys, core, own_clean, src_of, cached_deps)

        def size_of(r):
            return funcs[r]["size"]

        def marginal(rs):  # EA unique bytes that rs adds to the core
            return tsdb.ea_covered_bytes(funcs, ea_own, core | rs) - strict_b

        def report(title, groups, beneficiaries):
            picked = plan_bundles(model, groups, size_of, args.max_items, min(args.max, 10), beneficiaries, marginal)
            rva_items = {u for b in picked for kind, u in b["items"] if kind == "rva"}
            stl = stlhints.StlHints().classify(rva_items) if rva_items else {}
            print(f"\n{title}")
            if not picked:
                print("  none")
            for i, b in enumerate(picked, 1):
                unresolved = sorted({d for more in b["needs"].values() for d in more})
                exposed = tsdb.ea_covered_bytes(funcs, ea_own, b["exposed"])
                print(f"  #{i}  confirmed marginal +{len(b['confirmed'])} fn / +{b['confirmed_bytes'] / 1024:.1f} KB; "
                      f"optimistic library classification +{len(b['optimistic'])} fn / "
                      f"+{b['optimistic_bytes'] / 1024:.1f} KB; gross exposure {len(b['exposed'])} fn / "
                      f"{exposed / 1024:.1f} KB; unresolved dependencies {len(unresolved)}; {len(b['items'])} item(s)")
                for kind, key in sorted(b["items"]):
                    if kind == "file":
                        why = attribution(shape, key, keys) or "no counts of its own"
                        print(f"      [dirty-file]    {key}  ({why})")
                        continue
                    mark = ledger_tag(ledger[key]) if key in ledger else f"[{blocker_class(key, funcs[key], name(key), stl)}]"
                    line = (f"      {mark:15} {key:>9} "
                            f"{size_of(key):5}B  [{status.get(key, {}).get('status', '-')}]  {name(key)[:70]}")
                    if key in b["needs"]:
                        more = b["needs"][key]
                        line += (f"  (unresolved, not confirmed: needs also {', '.join(more[:4])}"
                                 f"{' ...' if len(more) > 4 else ''})")
                    print(line)

        scope = f"campaign {args.campaign}: " if args.campaign else ""
        print("\nbundle figures: confirmed marginal = enters the core when the items are done and their callees meet the "
              "rules; optimistic library classification = the RVAs' own callees taken for granted (what calling them "
              "library would give); gross exposure = functions waiting on any item, enough or not; unresolved = callees "
              "still missing. Ledger tags (tools/stlprobe/ledger.jsonl) are history: only a byte proof makes code library.")
        if members is None:
            groups, hopeless = group_signatures(blocked, core, own_clean, src_of, cached_deps)
            report(f"bundles for {len(blocked)} blocked clean-file fn / {waiting_b / 1024:.0f} KB "
                   f"({len(groups)} root signatures; {len(hopeless)} fn skipped, a root has no source file), at most "
                   f"{args.max_items} items:", groups, None)
        else:
            mine = members & set(verified)
            open_mine = [r for r in mine if r not in core]
            groups, hopeless = group_signatures(open_mine, core, own_clean, src_of, cached_deps)
            print(f"\n{scope}{len(open_mine)} verified fn / {ea_kb(core | set(open_mine)) - strict_b / 1024:.0f} KB "
                  f"outside the core ({len(groups)} root signatures; {len(hopeless)} fn skipped, a root has no source "
                  f"file)")
            for title, want in (("dirty-file opportunities (cleanup of existing source, nothing to decompile)", {"file"}),
                                ("greenfield unfinished-RVA bundles (no dirty file involved)", {"rva"}),
                                ("mixed bundles (dirty files and unfinished RVAs both needed)", {"file", "rva"})):
                part = {s: rs for s, rs in groups.items() if {kind for kind, _ in s} == want}
                covered = [r for rs in part.values() for r in rs]
                report(f"{scope}{title}: {len(covered)} fn / {ea_kb(core | set(covered)) - strict_b / 1024:.0f} KB "
                       f"waiting on these only, at most {args.max_items} items:", part, mine)
                larger = [s for s in part if len(s) > args.max_items]
                if larger:
                    print(f"  ({sum(len(part[s]) for s in larger)} fn need more than {args.max_items} items)")

    if args.list:
        for r in sorted(core, key=lambda r: (src_of[r], r)):
            print(f"  {r:>9} {funcs[r]['size']:5}B  {name(r)[:70]}  {src_of[r]}")

    if args.classes:
        _, open_fns, edges, _ = classdeps.load(True, args.fanout)
        cls = {rva: classdeps.class_of(n, rva) for rva, n in open_fns.items()}
        for q in args.classes:
            mine = [r for r, c in cls.items() if c == q or c.split("::")[-1] == q]
            if not mine:
                print(f"\n{q}: no open functions")
                continue
            seen, frontier = set(mine), list(mine)
            while frontier:
                nxt = [d for f in frontier for d in edges[f] if d not in seen]
                seen.update(nxt)
                frontier = nxt
            base = {d for f in seen for d in deps(f) if d in verified}
            bad = [d for d in base if d not in core]
            files = defaultdict(list)
            for d in bad:
                files[src_of[d]].append(d)
            print(f"\nfoundations of {q}: its {len(seen)} open functions (with what they call) lean on {len(base)} "
                  f"finished functions; {len(base) - len(bad)} in the clean core, {len(bad)} not, in {len(files)} files:")
            for f, ds in sorted(files.items(), key=lambda kv: -len(kv[1]))[: args.max]:
                why = attribution(shape, f, keys) or "clean file, calls outside the core"
                print(f"  {len(ds):3} fn  {f}  ({why})")


if __name__ == "__main__":
    main()
