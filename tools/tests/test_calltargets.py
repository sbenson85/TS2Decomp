#!/usr/bin/env python3
"""Tests for traced call targets into Ghidra: tools/calltargets.py's choice of calltarget or callnote per traced site,
tools/ghidra_ledger.py's ledger kinds for them, and tools/annotate.py's vtable for an interface the image knows only as
an RTTI base. Run:

  python -B -I tools/tests/test_calltargets.py

Stub facts for calltargets (no db/); the ledger on in-memory files; annotate's facts build from db/ (slow-ish: ~1 min).
"""
import sys
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import calltargets  # noqa: E402
import ghidra_ledger  # noqa: E402

failures = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        failures.append(what)


def stub_facts():
    f = object.__new__(calltargets.Facts)
    f.status = {"0x1100": "verified"}
    f.library = {"0x9000"}
    f.funcs = {"0x1000", "0x1100", "0x2000", "0x2010", "0x2020", "0x2030", "0x2040", "0x9000"}
    f.names = {"0x2020": "shared_vf_0x2020"}
    f.subsystem = {"0x1000": "objects", "0x1100": "objects"}
    f.slots = {"0x2000": {2}, "0x2010": {8, 9}, "0x2030": {4}, "0x2040": {6}}
    f.typed_bodies = {"0x2030"}
    f.typed_slots = {("cA", 4), ("cA", 6)}
    return f


def row(site, targets, **kw):
    r = {"site": site, "function": "0x1000", "op": "call", "shape": "mem", "slot": 2, "targets": targets, "runs": 1,
         "receiver": "cA", "method": "Get", "certain": True}
    r.update(kw)
    return {k: v for k, v in r.items() if v is not None}


def test_entry():
    f = stub_facts()
    e = calltargets.entry(f, row("0x1010", {"0x2000": 50}))
    check(e == {"kind": "calltarget", "rva": "0x1010", "target": "0x2000", "calls": 50, "runs": 1},
          "one certain target at a call: a calltarget")
    kinds = {
        "several targets": row("0x1011", {"0x2000": 5, "0x2030": 9}),
        "receiver not settled": row("0x1012", {"0x2000": 5}, certain=None),
        "a tail call": row("0x1013", {"0x2000": 5}, op="jump"),
        "a register call (no slot)": row("0x1014", {"0x2000": 5}, slot=None, shape="reg"),
        "a body at two slot numbers": row("0x1015", {"0x2010": 5}),
        "a shared_vf_ body": row("0x1016", {"0x2020": 5}),
        "library code": row("0x1017", {"0x9000": 5}),
        "no function at the target": row("0x1018", {"0x5555": 5}),
        "calls into other modules too": row("0x1019", {"0x2000": 5}, other=2),
        "a typed slot, an untyped body": row("0x101a", {"0x2040": 5}, slot=6),
    }
    for what, r in kinds.items():
        e = calltargets.entry(f, r)
        check(e is not None and e["kind"] == "callnote", f"{what}: a callnote")
    e = calltargets.entry(f, row("0x101b", {"0x2030": 5}, slot=4))
    check(e["kind"] == "calltarget", "a typed slot with a typed body: a calltarget")
    e = calltargets.entry(f, kinds["several targets"])
    check(list(e["targets"]) == ["0x2030", "0x2000"] and e["receiver"] == "cA" and e["method"] == "Get"
          and e["slot"] == 2, "a note: targets by calls, receiver, method, slot")
    e = calltargets.entry(f, kinds["receiver not settled"])
    check("receiver" not in e and "method" not in e, "an unsettled receiver is not named in the note")
    check(calltargets.entry(f, row("0x101c", {}, host=3)) is None, "only calls into our code: no entry")
    e = calltargets.entry(f, row("0x101d", {}, other=7))
    check(e and e["kind"] == "callnote" and e["other"] == 7, "only calls into other modules: a note saying so")


def test_select():
    f = stub_facts()
    rows = [row("0x1010", {"0x2000": 1}), dict(row("0x1110", {"0x2000": 1}), function="0x1100"),
            dict(row("0x9010", {"0x2000": 1}), function="0x9000"), dict(row("0x7010", {"0x2000": 1}), function="0x7000")]
    pick = lambda **kw: [r["site"] for r in calltargets.select(f, rows, **kw)]  # noqa: E731
    check(pick(everything=True) == ["0x1010"], "owned, library and unknown functions left out")
    check(pick(everything=True, owned=True) == ["0x1010", "0x1110"], "--owned keeps owned ones")
    check(pick(groups={"objects"}) == ["0x1010"] and pick(groups={"cas"}) == [], "by subsystem")
    check(pick(rvas={"0x1000"}) == ["0x1010"], "by function")
    check(pick() == [], "nothing named: nothing")


def test_ledger():
    entries, problems = ghidra_ledger.convert_overlay({"annotations": [
        {"kind": "calltarget", "rva": "0x1010", "target": "0x2000", "calls": 5, "runs": 1},
        {"kind": "callnote", "rva": "0x1011", "targets": {"0x2000": 5}, "runs": 1},
        {"kind": "calltarget", "rva": "0x1012"},
    ]}, "zz", True)
    check(len(entries) == 2 and len(problems) == 1 and "target" in problems[0], "calltarget needs a target")
    check([ghidra_ledger.entry_key(*e) for e in entries] == ["calltarget:0x1010", "callnote:0x1011"],
          "keys calltarget:RVA, callnote:RVA")
    check(all(r["tentative"] and r["lane"] == "zz" for _, r in entries), "recorded tentative with the lane")
    files = {"annotations.jsonl": ""}
    ghidra_ledger.record(files, entries, "zz")
    again = [(f, dict(r, calls=9)) if r["kind"] == "calltarget" else (f, r) for f, r in entries]
    replaced, unchanged = ghidra_ledger.record(files, again, "zz")
    lines = ghidra_ledger.lines_of(files["annotations.jsonl"])
    check(len(lines) == 2 and '"calls": 9' in lines[0] and len(replaced) == 1 and len(unchanged) == 1,
          "recorded once per site; a later count replaces it")
    _, revert = ghidra_ledger.facts_changes({"annotations": [r for _, r in entries]}, {"annotations": []})
    check("0x1010" in revert["calltargets"] and "0x1011" in revert["callnotes"],
          "facts_changes: a removed calltarget or callnote is reverted at its site")


def test_interface_vtable():
    import annotate
    slot = lambda n, t="u32": {"name": n, "ret": "bool", "params": [{"name": "v", "type": t}]}  # noqa: E731
    ifs = {"cIOnlyRtti": {1: slot("Put")}, "cIAbstract": {0: slot("Get")}, "cIImage": {0: slot("Run")}}
    all_classes = [{"name": "cIOnlyRtti", "vftables": []}, {"name": "cIImage", "vftables": [{"offset": 0}]}]
    image = [{"name": "cIOnlyRtti", "vftables": []},
             {"name": "cIImage", "vftables": [{"offset": 0, "rva": "0x10", "slots": ["s0_Run"], "sigs": [None]}]}]
    out = {c["name"]: c for c in annotate.fact_vtables(image, all_classes, set(ifs), ifs, set())}
    t = out["cIOnlyRtti"]["vftables"]
    check(len(t) == 1 and t[0]["slots"] == ["s0_vf0", "s1_Put"] and t[0]["sigs"][1]["params"][0]["type"],
          "an interface RTTI knows only as a base gets a vtable from its slot facts")
    check(out["cIAbstract"]["vftables"][0]["slots"] == ["s0_Get"], "an interface the image lacks gets one too")
    check(out["cIImage"]["vftables"][0]["rva"] == "0x10", "an image class keeps its own vtable")
    check(len(out) == 3, "no duplicates")


if __name__ == "__main__":
    test_entry()
    test_select()
    test_ledger()
    test_interface_vtable()
    print(f"{len(failures)} failure(s)")
    sys.exit(1 if failures else 0)
