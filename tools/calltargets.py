#!/usr/bin/env python3
"""Annotate entries that put the traced targets of indirect calls into Ghidra's pseudo-code, from
db/indirect-calls.jsonl (`tools/drfacts.py <traces> --write-edges`):

  tools/py -I tools/calltargets.py --group objects --group world-lot --out f.json   # subsystems (db/subsystems.jsonl)
  tools/py -I tools/calltargets.py 0x809aa0 0x53ebf0 --out f.json                  # functions by RVA
  tools/py -I tools/calltargets.py --all --out f.json                               # every unowned function
        [--owned] (owned functions too)  [--skip-recorded] (sites db/annotations.jsonl already has)  [--stats]
        [--exclude RVA] (a function ApplyDb cannot apply in)  [--facts F] (annotate's built facts: which calls are typed)
  then: tools/py -I tools/ghidra.py annotate --apply f.json --lane L --tentative

Per traced site, one entry (db/annotations.jsonl kinds, applied by tools/ghidra/ApplyDb.java):
  calltarget  {"rva": site, "target", "calls", "runs"}: a primary CALL_OVERRIDE_UNCONDITIONAL reference from the call
              to the target, so the decompiler shows `Class::Method(obj, ...)` with the target's signature instead of
              `(**(code **)(*p + 0x24))(...)`. Only for a `call [reg+N]` site with one target, its receiver settled
              (`certain`), no calls into our code or other modules, and a body that is that method alone: not a
              folded one (shared_vf_*, library code, or one function behind more than one slot number: cRZOStream's
              SetSint32/SetUint32 share a body, and naming the call by it would say the wrong method), and not where
              the receiver's slot is typed but the body is not (the typed vtable call keeps its argument types).
  callnote    {"rva", "targets": {rva: calls}, "runs", "slot"?, "receiver"?, "method"?, "host"?, "other"?}: a
              pre-comment `traced: Recv::Method -> A::f x12, B::g x3 (2 runs)` (names read from the program, so a
              later rename shows) for every other site: several targets, a folded body, an unsettled receiver, a
              register call, a tail call (`jmp [eax+N]`: a call override does not apply to a jump).Sites are evidence of the traced sessions only: an untraced call stays as it was. A calltarget is as good as the
traces: it says which body ran at that call in every traced call, which for a settled receiver is the method's only
body seen; record them tentative. Owned functions (verified, reimplemented, trace-verified, replaced) and library
code are left out unless --owned: their pseudo-code is no longer read for porting.
"""
import argparse
import collections
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

OWNED = ("verified", "reimplemented", "trace-verified", "replaced")


class Facts:
    def __init__(self, built=None):
        """built: tools/annotate.py's facts (what ApplyDb types): which bodies have a signature, which slots one."""
        self.typed_bodies, self.typed_slots = set(), set()
        if built:
            self.typed_bodies = ({i["rva"] for i in built.get("impls", [])} | {c["rva"] for c in built.get("compiled", [])}
                                 | {a["rva"] for a in built.get("annotations", []) if a.get("kind") == "function"})
            self.typed_slots = {(c["name"], i) for c in built.get("classes", []) for t in c["vftables"] if t["offset"] == 0
                                for i, s in enumerate(t.get("sigs") or []) if s}
        self.status = {r: e["status"] for r, e in tsdb.load_status().items()}
        self.library = tsdb.library_rvas()
        self.funcs = {f["rva"] for f in tsdb.functions()}
        self.names = {n["rva"]: n["name"] for n in tsdb.jsonl("names.jsonl")}
        self.subsystem = {r["rva"]: r["subsystem"] for r in tsdb.jsonl("subsystems.jsonl") if r.get("rva")}
        self.slots = collections.defaultdict(set)  # target rva -> the slot numbers vftables hold it at
        for c in tsdb.jsonl("classes.jsonl"):
            for t in c["vftables"]:
                for i, e in enumerate(t["entries"]):
                    self.slots[e].add(i)

    def folded(self, rva):
        """A body behind more than one method: library code, a shared_vf_* body, or held at several slot numbers."""
        return rva in self.library or self.names.get(rva, "").startswith("shared_vf_") or len(self.slots.get(rva, ())) > 1


def entry(facts, row):
    """The annotate entry for one db/indirect-calls.jsonl row, or None when it has no target to show."""
    targets = row.get("targets") or {}
    if not targets and not row.get("other"):  # only calls into our code: they say nothing about the original's target
        return None
    runs = row.get("runs")
    if (row.get("op") == "call" and row.get("slot") is not None and row.get("certain") and len(targets) == 1
            and not row.get("host")
            and not row.get("other")):
        (t, n), = targets.items()
        # A typed slot with an untyped body: the vtable structure already reads `(*p->vt->s12_SetFloat32)(p, 0.0)`;
        # the body's guessed signature would make it `cRZOStream::SetFloat32(p, 0)`. The note names the body instead.
        typed_slot = (row.get("receiver"), row["slot"]) in facts.typed_slots
        if t in facts.funcs and not facts.folded(t) and not (typed_slot and t not in facts.typed_bodies):
            return {"kind": "calltarget", "rva": row["site"], "target": t, "calls": n, "runs": runs}
        # A note even where it repeats a typed call's line: whether the receiver reads typed at this site is the
        # decompiler's, and an untyped `(**(code **)(*p + 0x30))(p, 0)` needs it. A call-site signature (callsite) does
        # not help: the decompiler takes the target's signature over it.
    e = {"kind": "callnote", "rva": row["site"], "targets": dict(sorted(targets.items(), key=lambda kv: -kv[1])),
         "runs": runs}
    for k in ("slot", "receiver", "method", "host", "other"):
        if row.get(k) is not None and (k != "receiver" or row.get("certain")):
            e[k] = row[k]
    if "receiver" not in e:
        e.pop("method", None)
    return e


def select(facts, rows, rvas=(), groups=(), everything=False, owned=False):
    for row in rows:
        f = row.get("function")
        if f is None or f in facts.library or f not in facts.funcs:  # not a function of the program: no instruction
            continue
        if not owned and facts.status.get(f) in OWNED:
            continue
        if rvas and f not in rvas:
            continue
        if groups and facts.subsystem.get(f) not in groups:
            continue
        if not (rvas or groups or everything):
            continue
        yield row


def recorded_sites():
    """(kind, site) pairs db/annotations.jsonl already has."""
    path = tsdb.ROOT / "db" / "annotations.jsonl"
    out = set()
    if path.exists():
        for line in path.read_text(encoding="utf-8").splitlines():
            if line.strip():
                r = json.loads(line)
                if r.get("kind") in ("calltarget", "callnote"):
                    out.add((r["kind"], r["rva"]))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("rvas", nargs="*", help="functions (RVAs)")
    ap.add_argument("--group", action="append", default=[], help="a subsystem (db/subsystems.jsonl); repeatable")
    ap.add_argument("--all", action="store_true", help="every function")
    ap.add_argument("--owned", action="store_true", help="owned functions too")
    ap.add_argument("--skip-recorded", action="store_true", help="leave out sites db/annotations.jsonl already has")
    ap.add_argument("--out", help="annotate file to write (default: print the counts only)")
    ap.add_argument("--stats", action="store_true", help="counts per subsystem")
    ap.add_argument("--exclude", action="append", default=[],
                    help="leave out this function (RVA; repeatable): one ApplyDb reports unapplied (annotate is all or "
                         "nothing), such as 0xc143ab, which Ghidra has no instructions for")
    ap.add_argument("--facts", default=str(tsdb.main_root() / "local" / "ghidra-annotated" / "facts.json"),
                    help="tools/annotate.py's built facts (default: the shared server's)")
    a = ap.parse_args()
    if not (a.rvas or a.group or a.all):
        ap.error("name functions, --group or --all")
    if not Path(a.facts).exists():
        ap.error(f"{a.facts}: no built facts (tools/py -I tools/annotate.py --out {a.facts}); they say which calls are "
                 "typed already")
    facts = Facts(json.loads(Path(a.facts).read_text(encoding="utf-8")))
    rvas = {"0x%x" % int(r, 16) for r in a.rvas}
    have = recorded_sites() if a.skip_recorded else set()
    out, per = [], collections.Counter()
    fns = collections.defaultdict(set)
    exclude = {"0x%x" % int(r, 16) for r in a.exclude}
    for row in select(facts, tsdb.indirect_calls(), rvas, set(a.group), a.all, a.owned):
        if row["function"] in exclude:
            continue
        e = entry(facts, row)
        if e is None or (e["kind"], e["rva"]) in have:
            continue
        out.append(e)
        fns[e["kind"]].add(row["function"])
        per[(facts.subsystem.get(row["function"]) or "-", e["kind"])] += 1
    kinds = collections.Counter(e["kind"] for e in out)
    print(f"{len(out)} sites in {len(set().union(*fns.values()))} functions: "
          + ", ".join(f"{kinds[k]} {k} ({len(fns[k])} functions)" for k in ("calltarget", "callnote")))
    if a.stats:
        for sub in sorted({s for s, _ in per}, key=lambda s: -(per[(s, "calltarget")] + per[(s, "callnote")])):
            print(f"  {sub:24} {per[(sub, 'calltarget')]:6} calltarget {per[(sub, 'callnote')]:6} callnote")
    if a.out:
        Path(a.out).write_text(json.dumps({"annotations": out}, indent=0) + "\n", encoding="utf-8")
        print("->", a.out)


if __name__ == "__main__":
    main()
