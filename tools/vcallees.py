#!/usr/bin/env python3
"""Are a caller's virtual callees declared and done? The indirect calls the DynamoRIO traces saw in original functions
(db/indirect-calls.jsonl, written by `tools/drfacts.py <traces> --write-edges`), per call site: the receiver class and
the interface that declares the slot, whether that slot has a method fact (db/methods: our generated interface
declares it), and the status of each implementation the site reached. The dependency side of docs/orchestrator.md's
"Virtual calls are dependencies like direct calls".

  tools/py -I tools/vcallees.py 0x3ae3d0 [0x...]          # functions by RVA
  tools/py -I tools/vcallees.py --class cLotSkirt          # a class's vtable functions and its named members
  tools/py -I tools/vcallees.py --group cLotSkirt          # a status group's functions
        [--todo] (only sites not settled)  [--json]  [--no-static] (skip counting the untraced call instructions)

Per site, one verdict:
  done        the slot is declared (a method fact) and every implementation reached is done (verified, trace-verified,
              replaced, library) or ours (a host vtable: our class);
  impl-open   declared, but an implementation reached is not done: it, or the caller's call into it, is open work;
  undeclared  the receiver is known but its slot has no method fact: declare the interface first (scout/annotate);
  unknown     no single receiver (several unrelated classes, a folded body, only our classes, a function pointer):
              read the site; the targets are still listed.
`tentative` marks a fact that is still a working guess.

The traces are evidence of what ran in the traced sessions, not the full set. Each function also gets a count of its
indirect call instructions (`call reg`, `call [reg+N]`, `jmp [reg+N]`; disassembled from the unpacked image) that no
trace saw: those calls are UNKNOWN (never executed in a traced session), not "no virtual callee". A function with
none traced at all says so.
"""
import argparse
import json
import sys
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import tsdb  # noqa: E402

DONE = ("verified", "trace-verified", "replaced")


class Facts:
    def __init__(self):
        import drfacts
        self.fdb = drfacts.FactsDb(tsdb.ROOT / "db")
        self.status = {r: s["status"] for r, s in tsdb.load_status().items()}
        self.library = tsdb.library_rvas()
        self.funcs = {f["rva"]: f for f in tsdb.shared_functions()}
        self.names = {n["rva"]: n["name"] for n in tsdb.jsonl("names.jsonl")}

    def name(self, rva):
        return self.names.get(rva) or self.funcs.get(rva, {}).get("name") or "FUN_%08x" % (0xa0000000 + int(rva, 16))

    def state(self, rva):
        if rva in self.library:
            return "library"
        return self.status.get(rva) or "-"

    def declared(self, receiver, declares, slot):
        """(interface, fact) of the method fact naming `slot` on the receiver's chain (declaring interface first)."""
        chain = [c for c in [declares, receiver] if c] + list(self.fdb.bases.get(receiver, []))
        for c in chain:
            f = self.fdb.fact(c, slot)
            if f:
                return f["iface"], f
        return None, None


def site_verdict(facts, row):
    slot = row.get("slot")
    rec = row.get("receiver")
    out = {"site": row["site"], "op": row["op"], "shape": row["shape"], "slot": slot, "receiver": rec,
           "declares": row.get("declares"), "method": row.get("method"), "certain": bool(row.get("certain")),
           "runs": row.get("runs"), "host": row.get("host", 0), "other": row.get("other", 0), "targets": []}
    done = True
    for t, n in sorted(row["targets"].items(), key=lambda kv: -kv[1]):
        st = facts.state(t)
        ok = st in DONE or st == "library"
        done &= ok
        out["targets"].append({"target": t, "name": facts.name(t), "status": st, "count": n, "done": ok})
    iface, fact = (None, None)
    if rec and slot is not None:
        iface, fact = facts.declared(rec, row.get("declares"), slot)
    out["fact"] = None if not fact else {"iface": iface, "name": fact["name"], "tentative": bool(fact.get("tentative"))}
    if not rec or slot is None:
        out["verdict"] = "unknown"
    elif not fact:
        out["verdict"] = "undeclared"
    elif not done:
        out["verdict"] = "impl-open"
    else:
        out["verdict"] = "done"
    return out


def static_sites(rva, size):
    """Sites of indirect calls in the function's bytes: `call reg`, `call [reg+N]`, `jmp [reg+N]` (no index register:
    not a jump table; absolute `call [addr]` left out: imports and function-pointer globals). None without the image."""
    try:
        import capstone
        import pefile
    except ImportError:
        return None
    global _PE
    if _PE is None:
        exe = tsdb.unpacked_exe()
        if not exe.is_file():
            return None
        _PE = pefile.PE(str(exe), fast_load=True)
    code = _PE.get_data(rva, size)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    out = []
    for ins in md.disasm(code, rva):
        if ins.mnemonic not in ("call", "jmp") or not ins.operands:
            continue
        op = ins.operands[0]
        if op.type == capstone.x86.X86_OP_REG and ins.mnemonic == "call":
            out.append(ins.address)
        elif op.type == capstone.x86.X86_OP_MEM and op.mem.base != 0 and op.mem.index == 0:
            out.append(ins.address)
    return out


_PE = None


def report(facts, rvas, static=True):
    rows = []
    for r in rvas:
        key = "0x%x" % r
        sites = [site_verdict(facts, s) for s in tsdb.indirect_sites(key)]
        f = facts.funcs.get(key, {})
        stat = static_sites(r, f["size"]) if static and f.get("size") else None
        traced = {int(s["site"], 16) for s in sites}
        row = {"function": key, "name": facts.name(key), "status": facts.state(key), "sites": sites}
        if stat is not None:
            row["static_sites"] = len(stat)
            row["untraced"] = ["0x%x" % a for a in stat if a not in traced]
        counts = {}
        for s in sites:
            counts[s["verdict"]] = counts.get(s["verdict"], 0) + 1
        row["counts"] = counts
        rows.append(row)
    return rows


def text(rows, todo=False):
    out = []
    for row in rows:
        c = row["counts"]
        head = "== %s %s [%s]: %d traced indirect sites (%s)" % (
            row["function"], row["name"], row["status"], len(row["sites"]),
            ", ".join("%d %s" % (c[k], k) for k in ("done", "impl-open", "undeclared", "unknown") if c.get(k)) or "none")
        if "static_sites" in row:
            head += "; %d of %d indirect call instructions never traced (UNKNOWN)" % (len(row["untraced"]), row["static_sites"])
        out.append(head)
        for s in row["sites"]:
            if todo and s["verdict"] == "done":
                continue
            fact = s["fact"]
            what = (s["receiver"] or "?") + ("" if s["declares"] in (None, s["receiver"]) else " (declared by %s)" % s["declares"])
            meth = ("%s::%s%s" % (fact["iface"], fact["name"], " tentative" if fact["tentative"] else "")) if fact else \
                ("name %s, no fact" % s["method"] if s["method"] else "no fact")
            slot = "slot %d" % s["slot"] if s["slot"] is not None else s["shape"]
            out.append("   %-10s %s %s %s on %s: %s%s" % (s["verdict"], s["site"], s["op"], slot, what, meth,
                                                         "" if s["certain"] else " [receiver uncertain]"))
            for t in s["targets"][:6]:
                out.append("       %9d -> %s %s [%s]" % (t["count"], t["target"], t["name"][:60], t["status"]))
            if len(s["targets"]) > 6:
                out.append("       ... %d more targets" % (len(s["targets"]) - 6))
            if s["host"]:
                out.append("       %9d -> our classes (ts2host.exe vtables)" % s["host"])
        if row.get("untraced"):
            out.append("   untraced: " + ", ".join(row["untraced"][:12]) + (" ..." if len(row["untraced"]) > 12 else ""))
    tot = {}
    for row in rows:
        for k, v in row["counts"].items():
            tot[k] = tot.get(k, 0) + v
    un = sum(len(r.get("untraced", [])) for r in rows)
    out.append("total: %d functions, %s; %d call instructions never traced (unknown). Traces show what the traced "
               "sessions ran, not every callee." % (len(rows), ", ".join("%d %s" % (v, k) for k, v in sorted(tot.items())) or
                                                   "no traced sites", un))
    return out


def class_rvas(facts, query):
    names = list(facts.fdb.vftables)
    name, near = tsdb.resolve_class(query, names)
    if not name:
        raise SystemExit("class %r: %s" % (query, ", ".join(near[:8]) or "not in db/classes.jsonl"))
    rvas = {int(e, 16) for vt in facts.fdb.vftables[name] for e in vt.get("entries", [])}
    prefix = name + "::"
    rvas |= {int(r, 16) for r, n in facts.names.items() if n.startswith(prefix)}
    return sorted(r for r in rvas if r not in {int(x, 16) for x in facts.library})


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("rvas", nargs="*")
    ap.add_argument("--class", dest="cls")
    ap.add_argument("--group")
    ap.add_argument("--todo", action="store_true")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--no-static", action="store_true")
    a = ap.parse_args(argv)
    if not tsdb.indirect_calls():
        print("db/indirect-calls.jsonl is missing or empty: run tools/drfacts.py <traces> --write-edges", file=sys.stderr)
        return 2
    facts = Facts()
    rvas = [int(x, 16) for x in a.rvas]
    if a.cls:
        rvas += class_rvas(facts, a.cls)
    if a.group:
        path = tsdb.ROOT / "db" / "status" / (a.group + ".jsonl")
        if not path.is_file():
            raise SystemExit("no status group %s" % path)
        rvas += [int(e["rva"], 16) for e in tsdb.jsonl("status/%s.jsonl" % a.group)]
    if not rvas:
        ap.error("give RVAs, --class or --group")
    rows = report(facts, sorted(set(rvas)), static=not a.no_static)
    if a.json:
        json.dump(rows, sys.stdout, indent=1)
        print()
        return 0
    print("\n".join(text(rows, a.todo)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
