#!/usr/bin/env python3
"""Facts from DynamoRIO indirect-call traces (tools/drtrace.ps1; lines read by tools/drcalls.py): what later lanes can
use, the way tools/slotrecv.py turns the slot trace into receivers. Three kinds, over the sites in functions nobody owns
(status not above `mapped`; --all keeps owned ones too), library and import sites left out as drcalls does:

  tools/py -I tools/drfacts.py local/drtrace/<run>.txt [more runs] [--kind summary|missed|receivers|callees|unreached]
                               [--subsystem NAME] [--min-count N] [--json] [--limit N] [--all] [--db DIR] [--exe PATH]
  tools/py -I tools/drfacts.py <runs> --kind missed --certain-rvas FILE   # the certain starts, for missedfuncs --add-file
  tools/py -I tools/drfacts.py <runs> --kind receivers --callsites FILE   # annotate file: call-site signatures (below)

missed: image targets that are not a function start (db/functions.jsonl merged with db/missed-functions.jsonl and
  db/static-initializers.jsonl, as tsdb.functions() does). A target only `J` sites reach from inside the function that
  holds it (a `jmp reg` switch, a jump back into its own body) is that function's own code: kind "own-jump", never a
  missed function. Any other (a call, or a jump from another function: a tail call through a pointer) is a candidate
  start: "inside" another function's record (Ghidra merged two, or sized one too long) or in "no-function" (a gap). It
  is `certain` on missedfuncs' own acceptance rule for call targets: the byte before it is padding or a function end
  (int3, nop, `ret`, `ret N`), or it starts where a record ends; else `why` says what is missing. --certain-rvas writes those RVAs as JSON for `missedfuncs.py --add-file FILE "how"`.
receivers: per `mem` slot site (`call [reg+N]`, N < 0x1000, slot N/4), the classes whose vftable holds each target at
  that slot (db/classes.jsonl: `Class`, or `Class@face` for a vftable at a non-zero offset). The receiver is the most
  derived class every one of them is or derives from (bases from db/classes.jsonl) that has the slot in its own primary
  vftable (a class seen at face F counts only bases whose recorded offset is F or unknown); `declares` is the least
  derived such class, the interface that introduces the slot. Several unrelated candidates: "no single common base",
  with the classes listed. `method` is the name at that slot: a db/methods/ fact on the receiver chain (iface, class,
  vtable 0, slot), else db/interface-slots.jsonl. `certain`: every target a function start that some class holds at
  that slot, a receiver found and no folded body among them. `named_on`: the least derived class on the receiver's
  chain with that name. --callsites writes, for the certain sites whose method has a fact (signature known), the
  annotate entries `{"kind": "callsite", "rva", "cc": "__thiscall", "ret", "params"}` with `this` typed as `named_on`,
  the interface whose method the call is (`tentative` when the fact is).
callees: per function, the targets of its indirect calls (the edges db/functions.jsonl's `callees` lacks: those are
  direct calls only), with counts.
unreached: per class whose vftables' functions are mostly in the subsystem (db/subsystems.jsonl), how many of its
  vftable entries were targets (`reached`), and of its own entries, those no other class's vftable holds (`own`,
  `own_reached`: reaching one means an object of that class), `owned` and `own_owned`, the entries (own entries) with a status above mapped (a
  class we build uses our vtables, so its image entries are not reached however much it runs). Calls from our own code are not traced (outside the image), so "not reached" means "not
  through the original's indirect calls".
summary: the counts of each kind, overall and per subsystem.

Indirect call edges for db/ (the dependency tools read them: tsdb.indirect_calls(), tools/vcallees.py):

  tools/py -I tools/drfacts.py <every trace> --write-edges [FILE]     # default db/indirect-calls.jsonl

writes one row per traced indirect call site in the image's own code (owned functions too, library and import sites
left out), sorted by site: {"site", "function", "op": "call"|"jump", "shape": mem|reg|memx|abs, "slot" (mem sites),
"targets": {image rva: count}, "host": calls into ts2host.exe (our classes: unnamed), "other": calls into other
modules or unknown addresses, "runs": how many of the given traces saw the site, "receiver", "declares", "method",
"certain"} (keys with no value left out; receiver/declares/method/certain as --kind receivers says). Facts only:
RVAs, counts, class and method names. Pass every trace there is (they are summed; the set is the evidence): a site no
traced session executed has no row, which means "unknown", never "no indirect callees".
"""
import argparse
import collections
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import drcalls  # noqa: E402

ROOT = drcalls.ROOT
OWNED = drcalls.OWNED
PADDING = {0xCC, 0x90, 0xC3}


class FactsDb(drcalls.Db):
    """drcalls.Db plus the functions Ghidra missed, subsystems, class bases, method facts and interface slot names."""

    def __init__(self, db):
        super().__init__(db)
        db = Path(db)
        self.subsystem = {int(r["rva"], 16): r["subsystem"] for r in drcalls.jsonl(db / "subsystems.jsonl") if r.get("rva")}
        self.bases, self.base_offsets, self.primary, self.vftables = {}, {}, {}, {}
        self.slot_faces = {}  # (target rva, slot) -> {(class, face)}
        for c in drcalls.jsonl(db / "classes.jsonl"):
            name = c["name"]
            self.bases[name] = list(c.get("bases", []))
            offs = c.get("base_offsets") or []
            self.base_offsets[name] = collections.defaultdict(set)
            for i, b in enumerate(self.bases[name]):
                self.base_offsets[name][b].add(offs[i] if i < len(offs) else None)
            self.vftables[name] = c.get("vftables", [])
            for vt in c.get("vftables", []):
                for slot, e in enumerate(vt.get("entries", [])):
                    self.slot_faces.setdefault((int(e, 16), slot), set()).add((name, vt.get("offset") or 0))
                if not vt.get("offset"):
                    self.primary[name] = len(vt.get("entries", []))
        self.facts = {}  # (class, slot) -> fact (vtable 0 facts: the interface's own slots)
        mdir = db / "methods"
        for p in sorted(mdir.glob("*.jsonl")) if mdir.is_dir() else []:
            for f in drcalls.jsonl(p):
                if "slot" in f and not f.get("vtable"):
                    self.facts.setdefault((f.get("class") or f["iface"], f["slot"]), f)
        self.short_facts = {}
        for (k, s), f in self.facts.items():
            self.short_facts.setdefault((k.split("::")[-1], s), f)
        self.iface_slots = {r["interface"]: r["slots"] for r in drcalls.jsonl(db / "interface-slots.jsonl")}

    def has_slot(self, cls, slot):
        """Whether class/interface `cls` has `slot`: its primary vftable is longer, or (no vftable recorded: a pure
        interface) its db/interface-slots.jsonl list is; an interface with neither is taken to have it."""
        if cls in self.primary:
            return self.primary[cls] > slot
        names = self.iface_slots.get(cls) or self.iface_slots.get(cls.split("::")[-1])
        return len(names) > slot if names else True

    def is_start(self, rva):
        return rva in self.funcs or rva in self.names

    def fact(self, cls, slot):
        f = self.facts.get((cls, slot))
        return f if f is not None else self.short_facts.get((cls.split("::")[-1], slot))

    def method(self, cls, slot):
        """(name, fact or None) of slot `slot` of class/interface `cls`, or (None, None)."""
        f = self.fact(cls, slot)
        if f:
            return f["name"], f
        names = self.iface_slots.get(cls) or self.iface_slots.get(cls.split("::")[-1])
        if names and slot < len(names):
            return names[slot], None
        return None, None


def candidates(db, cls, face, slot):
    """The classes a receiver seen as `cls` at vtable offset `face` can be typed as and still have `slot` in its own
    primary vftable: cls itself (face 0), and each base whose recorded offset is `face` or unknown."""
    out = set()
    if face == 0 and db.has_slot(cls, slot):
        out.add(cls)
    for b in db.bases.get(cls, []):
        offs = db.base_offsets.get(cls, {}).get(b, {None})
        if (None in offs or face in offs) and db.has_slot(b, slot):
            out.add(b)
    return out


def receiver(db, groups, slot):
    """(receiver, declares, common, why) for the targets seen at a slot site, each target's group the (class, face)
    pairs whose vftable holds it at that slot. Per target, the classes every holder is (itself or a base with the slot):
    the receiver is one of them. The receiver is the most derived class that fits every target; `declares` the least
    derived (the interface that has the slot first). common: the fitting classes, most derived first. A target whose
    holders share no such class is a body the linker folded across unrelated classes: its holders are split into
    clusters that do share one, and each cluster is tried in its place; one cluster fitting the other targets gives the
    receiver (why "folded"), several give "folded body: one of ..." with their receivers as common."""
    if not groups or not all(groups):
        return None, None, [], "no class holds the target at this slot"
    for i, g in enumerate(groups):
        if folded(db, g, slot):
            alts = []
            for cl in clusters(db, g, slot):
                r = receiver(db, groups[:i] + [cl] + groups[i + 1:], slot)
                if r[0] and r[0] not in [a[0] for a in alts]:
                    alts.append(r)
            if len(alts) == 1:
                return alts[0][0], alts[0][1], alts[0][2], "folded"
            return None, None, sorted(a[0] for a in alts), "folded body: one of %d classes" % len(alts) if alts else \
                "no single common base"
    common = None
    for g in groups:
        c = set.intersection(*[candidates(db, cls, face, slot) for cls, face in g])
        common = c if common is None else common & c
    if not common:
        return None, None, [], "no single common base"

    def ancestry(c):
        return set(db.bases.get(c, [])) | {c}

    order = sorted(common, key=lambda c: (-len(ancestry(c) & common), c))
    derived = [c for c in common if all(o in ancestry(c) for o in common)]
    if len(derived) != 1:
        return None, None, order, "no single common base"
    rec = derived[0]
    roots = [c for c in common if all(c in ancestry(o) for o in common)]
    return rec, roots[0] if len(roots) == 1 else rec, order, ""


def clusters(db, group, slot):
    """A folded target's holders split greedily into sets that share a class with the slot."""
    out = []  # [(holders, shared candidates)]
    for h in sorted(group):
        c = candidates(db, h[0], h[1], slot)
        for k, (hs, shared) in enumerate(out):
            if shared & c:
                out[k] = (hs | {h}, shared & c)
                break
        else:
            out.append(({h}, c))
    return [hs for hs, shared in out if shared]


def folded(db, group, slot):
    """Whether a target's holders share no class with the slot: a body folded across unrelated classes."""
    return bool(group) and not set.intersection(*[candidates(db, c, f, slot) for c, f in group])

def label(cls, face):
    return cls if not face else "%s@%d" % (cls, face)


def select_sites(sites, db, all_sites=False, subsystem=None, min_count=0):
    """[(site, record, containing function)] of the sites kept: not library, not imports, unowned unless all_sites,
    in `subsystem` if given, with at least min_count calls."""
    out = []
    for site in sorted(sites):
        s = sites[site]
        targets = s["targets"]
        if s["kind"] == "abs" and all(isinstance(t, str) and t.startswith("M") for t in targets):
            continue
        fn = db.containing(site)
        if db.is_library(site, fn):
            continue
        if not all_sites and db.status.get(fn) in OWNED:
            continue
        if subsystem and db.subsystem.get(fn) != subsystem:
            continue
        if sum(targets.values()) < min_count:
            continue
        out.append((site, s, fn))
    return out


def slot_of(s):
    d = s["disp"]
    return d // 4 if s["kind"] == "mem" and d is not None and d % 4 == 0 and d < 0x1000 else None


def receivers(kept, db):
    rows = []
    for site, s, fn in kept:
        slot = slot_of(s)
        if slot is None:
            continue
        seen, groups, targets, all_known, host = set(), [], [], True, 0
        for t, n in sorted(s["targets"].items(), key=lambda kv: -kv[1]):
            if not isinstance(t, int):
                all_known = False
                host += t.startswith("H")
                targets.append({"target": t, "count": n})
                continue
            here = db.slot_faces.get((t, slot), set())
            if not here or not db.is_start(t):
                all_known = False
            seen |= here
            groups.append(here)
            targets.append({"target": "%x" % t, "name": db.name(t), "count": n,
                            "classes": sorted(label(c, f) for c, f in here)})
        rec, decl, common, why = receiver(db, groups, slot)
        if host and not groups:
            why = "our classes only (host vtables: no map to name them)"
        name, fact, named_on = None, None, None
        if rec:
            for c in reversed(common):  # the least derived first: the interface that introduces the method
                name, fact = db.method(c, slot)
                if name:
                    named_on = c
                    break
        rows.append({"site": "%x" % site, "function": None if fn is None else "%x" % fn,
                     "function_name": None if fn is None else db.name(fn), "subsystem": db.subsystem.get(fn),
                     "slot": slot, "receiver": rec, "declares": decl, "method": name, "named_on": named_on,
                     "fact": None if fact is None else {"iface": fact["iface"], "ret": fact.get("ret"),
                                                         "params": fact.get("params", []),
                                                         "tentative": bool(fact.get("tentative"))},
                     "certain": bool(rec) and all_known and not any(folded(db, g, slot) for g in groups), "why": why or ("" if all_known else "a target no class holds"), "host_targets": host,
                     "folded": any(folded(db, g, slot) for g in groups),
                     "candidates": [] if rec else common[:8],
                     "classes": sorted(label(c, f) for c, f in seen), "targets": targets,
                     "count": sum(s["targets"].values())})
    return rows


def missed(sites, kept, db, byte_at=None):
    """Targets that are not function starts: [{rva, kind, container, count, sites, certain, why}]."""
    found = {}
    for site, s, fn in kept:
        for t, n in s["targets"].items():
            if not isinstance(t, int) or db.is_start(t):
                continue
            e = found.setdefault(t, {"count": 0, "sites": {}, "own": True, "called": False})
            e["count"] += n
            e["sites"]["%x" % site] = ("J" if s["jump"] else "I")
            inside = db.containing(t)
            if not (s["jump"] and fn is not None and inside == fn):
                e["own"] = False
            if not s["jump"]:
                e["called"] = True
    out = []
    for t, e in sorted(found.items()):
        inside = db.containing(t)
        if e["own"]:
            kind, certain, why = "own-jump", False, "only jumps from inside its own function reach it"
        else:
            kind = "inside" if inside is not None else "no-function"
            prev = byte_at(t - 1) if byte_at else None
            prev3 = byte_at(t - 3) if byte_at else None
            before = db.containing(t - 1)
            after_record = before is not None and before + db.funcs.get(before, (1, None))[0] == t
            how = "called" if e["called"] else "jumped to from another function"
            if after_record:
                certain, why = True, "%s; starts where record %x ends" % (how, before)
            elif prev is None:
                certain, why = False, "image bytes not read"
            elif prev in PADDING or prev3 == 0xC2:
                certain, why = True, "%s, after %s" % (how, "ret N" if prev not in PADDING else
                                                         {0xCC: "int3", 0x90: "nop", 0xC3: "ret"}[prev])
            else:
                certain, why = False, "no padding or function end before it"
        out.append({"rva": "%x" % t, "kind": kind,
                    "container": None if inside is None else {"rva": "%x" % inside, "name": db.name(inside),
                                                              "offset": "%x" % (t - inside),
                                                              "status": db.status.get(inside)},
                    "count": e["count"], "sites": sorted(e["sites"].items()), "certain": certain, "why": why})
    return out


def callees(kept, db):
    per = collections.defaultdict(lambda: collections.Counter())
    for site, s, fn in kept:
        if fn is None:
            continue
        for t, n in s["targets"].items():
            per[fn][t] += n
    out = []
    for fn in sorted(per):
        out.append({"function": "%x" % fn, "name": db.name(fn), "subsystem": db.subsystem.get(fn),
                    "status": db.status.get(fn),
                    "callees": [{"target": t if isinstance(t, str) else "%x" % t,
                                 "name": None if isinstance(t, str) else db.name(t), "count": n}
                                for t, n in sorted(per[fn].items(), key=lambda kv: -kv[1])]})
    return out


def edge_rows(kept, rec_rows, site_runs):
    """db/indirect-calls.jsonl rows: per kept site, its targets and the receiver facts of its receivers row.
    site_runs: site rva -> how many traces saw it."""
    by_site = {int(r["site"], 16): r for r in rec_rows}
    out = []
    for site, s, fn in kept:
        row = {"site": "0x%x" % site}
        if fn is not None:
            row["function"] = "0x%x" % fn
        row["op"] = "jump" if s["jump"] else "call"
        row["shape"] = s["kind"]
        slot = slot_of(s)
        if slot is not None:
            row["slot"] = slot
        img, host, other = {}, 0, 0
        for t, n in s["targets"].items():
            if isinstance(t, int):
                img[t] = img.get(t, 0) + n
            elif t.startswith("H"):
                host += n
            else:
                other += n
        row["targets"] = {"0x%x" % t: img[t] for t in sorted(img)}
        if host:
            row["host"] = host
        if other:
            row["other"] = other
        row["runs"] = site_runs.get(site, 0)
        r = by_site.get(site)
        if r:
            for k in ("receiver", "declares", "method"):
                if r.get(k):
                    row[k] = r[k]
            if r["certain"]:
                row["certain"] = True
        out.append(row)
    return out


def write_edges(path, rows):
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        for r in rows:
            f.write(json.dumps(r, separators=(",", ":")) + "\n")


def class_subsystem(db, cls):
    c = collections.Counter(db.subsystem.get(int(e, 16)) for vt in db.vftables.get(cls, []) for e in vt.get("entries", []))
    c.pop(None, None)
    return c.most_common(1)[0][0] if c else None


def unreached(sites, db, subsystem=None):
    """Per class (of the subsystem): entries reached / total, over every traced site (owned callers included)."""
    reached = {t for s in sites.values() for t in s["targets"] if isinstance(t, int)}
    holders = collections.Counter(int(e, 16) for c in db.vftables for e in {e for vt in db.vftables[c] for e in vt.get("entries", [])})
    out = []
    for cls in sorted(db.vftables):
        sub = class_subsystem(db, cls)
        if subsystem and sub != subsystem:
            continue
        entries = {int(e, 16) for vt in db.vftables[cls] for e in vt.get("entries", [])}
        if not entries:
            continue
        hit = entries & reached
        own = {e for e in entries if holders[e] == 1}  # bodies no other class's vftable holds: reaching one is this class
        out.append({"class": cls, "subsystem": sub, "entries": len(entries), "reached": len(hit),
                    "own": len(own), "own_reached": len(own & reached),
                    "owned": sum(1 for e in entries if db.status.get(e) in OWNED),
                    "own_owned": sum(1 for e in own if db.status.get(e) in OWNED)})
    return out


def summarize(sites, kept, rec_rows, miss_rows, callee_rows, db):
    def tally(rows_r, rows_m, rows_c, keep):
        return {"sites": sum(1 for _, _, fn in keep),
                "slot_sites": len(rows_r),
                "receiver_certain": sum(1 for r in rows_r if r["certain"]),
                "receiver_found": sum(1 for r in rows_r if r["receiver"]),
                "no_common_base": sum(1 for r in rows_r if r["why"] == "no single common base"),
                "no_class": sum(1 for r in rows_r if r["why"] == "no class holds the target at this slot"),
                "host_only": sum(1 for r in rows_r if r["why"].startswith("our classes only")),
                "folded": sum(1 for r in rows_r if r["folded"]),
                "several_targets": sum(1 for r in rows_r if len(r["targets"]) > 1),
                "with_method_name": sum(1 for r in rows_r if r["method"]),
                "with_fact": sum(1 for r in rows_r if r["fact"]),
                "receiver_classes": len({r["receiver"] for r in rows_r if r["receiver"]}),
                "missed_targets": len(rows_m), "missed_own_jump": sum(1 for m in rows_m if m["kind"] == "own-jump"),
                "missed_certain": sum(1 for m in rows_m if m["certain"]),
                "functions_with_indirect_callees": len(rows_c),
                "indirect_edges": sum(len(c["callees"]) for c in rows_c)}
    out = {"all": tally(rec_rows, miss_rows, callee_rows, kept)}
    subs = sorted({db.subsystem.get(fn) or "(none)" for _, _, fn in kept})
    for sub in subs:
        k = [x for x in kept if (db.subsystem.get(x[2]) or "(none)") == sub]
        r = [x for x in rec_rows if (x["subsystem"] or "(none)") == sub]
        sitefns = {"%x" % x[0] for x in k}
        m = [x for x in miss_rows if any(s in sitefns for s, _ in x["sites"])]
        c = [x for x in callee_rows if (x["subsystem"] or "(none)") == sub]
        out[sub] = tally(r, m, c, k)
    return out


def callsite_entries(rec_rows, db):
    """Annotate entries for certain receiver sites whose method has a fact."""
    out = []
    for r in rec_rows:
        if not r["certain"] or not r["fact"]:
            continue
        f = r["fact"]
        tgt = ", ".join("%s %s" % (t["target"], t.get("name", "")) for t in r["targets"][:3])
        e = {"kind": "callsite", "rva": "0x" + r["site"], "cc": "__thiscall", "ret": f["ret"] or "void",
             "params": [{"name": "this", "type": r["named_on"] + "*"}] + [dict(p) for p in f["params"]],
             "source": "drtrace 2026-11-22 (tools/drfacts.py): slot %d on %s (%s::%s), %d calls to %s; classes %s"
                       % (r["slot"], r["receiver"], f["iface"], r["method"], r["count"], tgt,
                          ", ".join(r["classes"][:4]) + (" +%d" % (len(r["classes"]) - 4) if len(r["classes"]) > 4 else ""))}
        if f["tentative"]:
            e["tentative"] = True
        out.append(e)
    return out


def image_reader(path):
    """byte_at(rva) over the unpacked exe's sections, or None when it is missing."""
    try:
        import pefile
    except ImportError:
        return None
    if not path or not Path(path).is_file():
        return None
    pe = pefile.PE(str(path), fast_load=True)
    secs = [(s.VirtualAddress, s.get_data()) for s in pe.sections]

    def byte_at(rva):
        for va, data in secs:
            if va <= rva < va + len(data):
                return data[rva - va]
        return None
    return byte_at


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("traces", nargs="+")
    ap.add_argument("--db", default=str(ROOT / "db"))
    ap.add_argument("--exe", default=None, help="the unpacked exe (default: tsdb.unpacked_exe())")
    ap.add_argument("--kind", default="summary", choices=["summary", "missed", "receivers", "callees", "unreached"])
    ap.add_argument("--subsystem")
    ap.add_argument("--min-count", type=int, default=0)
    ap.add_argument("--all", action="store_true", help="also sites in owned functions")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--out", help="write the --json document to this file instead of stdout")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--certain-rvas", help="write the certain missed starts' RVAs (JSON list) to this file")
    ap.add_argument("--callsites", help="write annotate call-site entries for certain receiver sites to this file")
    ap.add_argument("--write-edges", nargs="?", const=str(ROOT / "db" / "indirect-calls.jsonl"), default=None,
                    help="write the indirect call edges of every site (owned too) to FILE (default db/indirect-calls.jsonl)")
    a = ap.parse_args(argv)
    sites, runs = drcalls.read_runs(a.traces)
    db = FactsDb(a.db)
    if a.write_edges:
        site_runs = collections.Counter()
        for p in a.traces:
            site_runs.update(drcalls.read_runs([p])[0].keys())
        kept = select_sites(sites, db, True, a.subsystem, a.min_count)
        rows = edge_rows(kept, receivers(kept, db), site_runs)
        write_edges(a.write_edges, rows)
        print("%d traces; %d sites written to %s (%d slot sites, %d with a certain receiver, %d function-to-target "
              "edges over %d functions)" % (
                  len(runs), len(rows), a.write_edges, sum(1 for r in rows if "slot" in r),
                  sum(1 for r in rows if r.get("certain")),
                  len({(r.get("function"), t) for r in rows for t in r["targets"]}),
                  len({r.get("function") for r in rows if r.get("function")})))
        incomplete = [r["file"] for r in runs if not r.get("complete")]
        if incomplete:
            print("traces without an end line (periodic writes kept): %d" % len(incomplete))
        return 0
    exe = a.exe
    if exe is None:
        try:
            import tsdb
            exe = tsdb.unpacked_exe()
        except Exception:
            exe = None
    byte_at = image_reader(exe)
    kept = select_sites(sites, db, a.all, a.subsystem, a.min_count)
    rec = receivers(kept, db)
    mis = missed(sites, kept, db, byte_at)
    cal = callees(kept, db)
    if a.certain_rvas:
        Path(a.certain_rvas).write_text(json.dumps(["0x" + m["rva"] for m in mis if m["certain"]]) + "\n", encoding="utf-8")
    if a.callsites:
        Path(a.callsites).write_text(json.dumps({"annotations": callsite_entries(rec, db)}, indent=1) + "\n",
                                     encoding="utf-8")
    rows = {"missed": mis, "receivers": sorted(rec, key=lambda r: -r["count"]), "callees": cal,
            "unreached": unreached(sites, db, a.subsystem) if a.kind == "unreached" else None}.get(a.kind)
    if a.kind == "summary":
        rows = summarize(sites, kept, rec, mis, cal, db)
    if a.json or a.out:
        if a.out:
            with open(a.out, "w", encoding="utf-8", newline="\n") as f:
                json.dump({"runs": runs, a.kind: rows}, f, indent=1)
            return 0
        json.dump({"runs": runs, a.kind: rows}, sys.stdout, indent=1)
        print()
        return 0
    for r in runs:
        print("run %s: %s%s" % (r["file"], r.get("written", "?"), "" if r.get("complete") else " (no end line)"))
    if a.kind == "summary":
        keys = list(rows["all"])
        print("%-16s " % "subsystem" + " ".join("%s" % k for k in keys))
        for sub, t in sorted(rows.items(), key=lambda kv: (kv[0] != "all", -kv[1]["sites"])):
            print("%-16s " % sub + " ".join("%*d" % (len(k), t[k]) for k in keys))
        return 0
    lim = rows[:a.limit] if a.limit else rows
    for r in lim:
        if a.kind == "missed":
            c = r["container"]
            print("%s %-11s %s count %d%s; sites %s" % (r["rva"], r["kind"], "CERTAIN" if r["certain"] else "uncertain (%s)" % r["why"],
                                                       r["count"], "" if not c else "; in %s %s+%s [%s]" % (c["rva"], c["name"], c["offset"], c["status"] or "-"),
                                                       ", ".join("%s %s" % (k, s) for s, k in r["sites"][:6])))
        elif a.kind == "receivers":
            print("%s slot %d in %s %s [%s]: %s%s%s, %d calls" % (
                r["site"], r["slot"], r["function"], r["function_name"], r["subsystem"],
                r["receiver"] or r["why"], "" if r["declares"] in (None, r["receiver"]) else " (declared by %s)" % r["declares"],
                "::" + r["method"] if r["method"] else "", r["count"]) + ("" if r["certain"] else " [uncertain]"))
            for t in r["targets"][:6]:
                print("    %8d -> %s %s <- %s" % (t["count"], t["target"], t.get("name", ""), ", ".join(t.get("classes", [])[:5])))
        elif a.kind == "callees":
            print("%s %s [%s, %s]" % (r["function"], r["name"], r["subsystem"], r["status"] or "-"))
            for t in r["callees"][:8]:
                print("    %8d -> %s %s" % (t["count"], t["target"], t["name"] or ""))
        else:
            print("%-60s %s %d/%d entries reached, %d/%d own" % (r["class"], r["subsystem"], r["reached"], r["entries"],
                                                               r["own_reached"], r["own"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
