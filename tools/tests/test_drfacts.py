#!/usr/bin/env python3
"""Tests for tools/drfacts.py (DynamoRIO traces -> missed function starts, call-site receivers, indirect callees). Run:

  python -B -I tools/tests/test_drfacts.py

A synthetic db (functions, missed functions, names, status, subsystems, classes with bases and offsets, method facts,
interface slots) and synthetic traces; image bytes come from a stub reader.
"""
import io
import json
import shutil
import sys
import tempfile
from contextlib import redirect_stdout
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import drcalls  # noqa: E402
import drfacts  # noqa: E402

failures = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        failures.append(what)


def write_jsonl(path, rows):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8")


def make_db(root):
    db = root / "db"
    write_jsonl(db / "functions.jsonl", [
        {"rva": "0x1000", "size": 0x80, "name": "FUN_a0001000"},   # caller, scenegraph, unowned
        {"rva": "0x1100", "size": 0x40, "name": "FUN_a0001100"},   # caller, animation, mapped
        {"rva": "0x1200", "size": 0x20, "name": "FUN_a0001200"},   # caller, verified (owned)
        {"rva": "0x2000", "size": 0x10}, {"rva": "0x2010", "size": 0x10}, {"rva": "0x2020", "size": 0x10},
        {"rva": "0x2030", "size": 0x10}, {"rva": "0x2040", "size": 0x10}, {"rva": "0x2050", "size": 0x10},
        {"rva": "0x2060", "size": 0x10}, {"rva": "0x2070", "size": 0x10},
        {"rva": "0x3000", "size": 0x40, "name": "FUN_a0003000"},   # holds 0x3010 (padding before) and 0x3020 (none)
        {"rva": "0x4000", "size": 0x10, "name": "FUN_a0004000"},   # ends at 0x4010: 0x4010 starts where it ends
        {"rva": "0x5000", "size": 0x40, "name": "FUN_a0005000"},   # a switch: jumps into itself
    ])
    write_jsonl(db / "missed-functions.jsonl", [
        {"rva": "0x3030", "size": 0x10, "kind": "missed", "callers": [], "callees": []},   # already known
        {"rva": "0x5000", "size": 0x48, "ghidra_size": 0x40, "kind": "resized", "callees": []},
    ])
    write_jsonl(db / "names.jsonl", [{"rva": "0x1000", "name": "cWorld::Draw"}, {"rva": "0x2000", "name": "cA::Get"}])
    write_jsonl(db / "status" / "G.jsonl", [{"rva": "0x1100", "status": "mapped"}, {"rva": "0x1200", "status": "verified"},
                                                 {"rva": "0x2000", "status": "reimplemented"}])
    write_jsonl(db / "subsystems.jsonl", [
        {"rva": "0x1000", "subsystem": "scenegraph"}, {"rva": "0x1100", "subsystem": "animation"},
        {"rva": "0x1200", "subsystem": "scenegraph"}, {"rva": "0x2000", "subsystem": "scenegraph"},
        {"rva": "0x2010", "subsystem": "scenegraph"}, {"rva": "0x2020", "subsystem": "scenegraph"},
        {"rva": "0x2070", "subsystem": "animation"},
    ])
    # cI: an interface without a vftable (length from interface-slots); cA : cI; cB, cC : cA; cM : cX, cA (cA at 8);
    # cZ: unrelated, shares the folded body 0x2040 with cB; cP, cQ: interfaces of unknown length, both bases of cR, cS
    write_jsonl(db / "classes.jsonl", [
        {"name": "cI", "bases": [], "vftables": []},
        {"name": "cA", "bases": ["cI"], "base_offsets": [0],
         "vftables": [{"rva": "0x9000", "offset": 0, "entries": ["0x2050", "0x2060", "0x2000", "0x2070"]}]},
        {"name": "cB", "bases": ["cA", "cI"], "base_offsets": [0, 0],
         "vftables": [{"rva": "0x9100", "offset": 0, "entries": ["0x2050", "0x2060", "0x2010", "0x2040"]}]},
        {"name": "cC", "bases": ["cA", "cI"], "base_offsets": [0, 0],
         "vftables": [{"rva": "0x9200", "offset": 0, "entries": ["0x2050", "0x2060", "0x2020", "0x2070"]}]},
        {"name": "cX", "bases": [], "vftables": [{"rva": "0x9300", "offset": 0, "entries": ["0x2060", "0x2050", "0x2050", "0x2050"]}]},
        {"name": "cM", "bases": ["cX", "cA", "cI"], "base_offsets": [0, 8, 8],
         "vftables": [{"rva": "0x9400", "offset": 0, "entries": ["0x2060"]},
                      {"rva": "0x9410", "offset": 8, "entries": ["0x2050", "0x2060", "0x2030", "0x2070"]}]},
        {"name": "cZ", "bases": [], "vftables": [{"rva": "0x9500", "offset": 0, "entries": ["0x2050", "0x2050", "0x2050", "0x2040"]}]},
        {"name": "cR", "bases": ["cP", "cQ"], "base_offsets": [0, 0],
         "vftables": [{"rva": "0x9600", "offset": 0, "entries": ["0x2050", "0x2050", "0x2050", "0x2050", "0x2050", "0x2010"]}]},
        {"name": "cS", "bases": ["cP", "cQ"], "base_offsets": [0, 0],
         "vftables": [{"rva": "0x9700", "offset": 0, "entries": ["0x2050", "0x2050", "0x2050", "0x2050", "0x2050", "0x2020"]}]},
        {"name": "cNever", "bases": [], "vftables": [{"rva": "0x9800", "offset": 0, "entries": ["0x2070"]}]},
    ])
    write_jsonl(db / "interface-slots.jsonl", [{"interface": "cI", "slots": ["QueryInterface", "AddRef"]}])
    write_jsonl(db / "methods" / "A.jsonl", [
        {"iface": "cA", "class": "cA", "vtable": 0, "slot": 2, "name": "Get", "ret": "u32",
         "params": [{"type": "u32", "name": "index"}], "source": "test"},
        {"iface": "cA", "class": "cA", "vtable": 0, "slot": 3, "name": "Put", "ret": "void", "params": [],
         "source": "test", "tentative": True},
    ])
    return db


TRACE = """# ts2drtrace 1
range a0000000 1000000
written at exit, 5000 ms after start, write 3
I 1010 mem 8 2000 50
I 1010 mem 8 2010 20
I 1010 mem 8 2020 10
I 1018 mem 8 2010 7
I 1020 mem 8 2030 4
I 1024 mem 4 2060 3
I 1028 mem c 2040 5
I 102c mem c 2040 6
I 102c mem c 2070 2
I 1030 mem 14 2010 1
I 1030 mem 14 2020 1
I 1034 mem 8 H1234 9
I 1038 mem 8 4444 1
I 1040 reg - 3010 12
I 1044 reg - 3020 2
J 1048 mem 0 4010 3
I 104c abs 9000 MKERNEL32.dll+1c7b0 9
I 1050 reg - 3030 1
J 5008 reg - 5020 30
I 1100 mem c 2070 8
I 1104 reg - 2000 2
I 1208 mem 8 2010 11
end
"""


def image(rva):
    return {0x300f: 0xCC, 0x301f: 0x8B, 0x401f: 0x8B, 0x5019: 0x00, 0x501d: 0x00, 0x501f: 0x55}.get(rva, 0x00)


def main():
    root = Path(tempfile.mkdtemp(prefix="drfacts-test-"))
    try:
        db_dir = make_db(root)
        trace = root / "t.txt"
        trace.write_text(TRACE, encoding="ascii")
        sites, runs = drcalls.read_runs([trace])
        db = drfacts.FactsDb(db_dir)
        kept = drfacts.select_sites(sites, db)
        ks = {"%x" % s for s, _, _ in kept}
        check("1208" not in ks and "104c" not in ks and "1100" in ks and "5008" in ks,
              "owned functions' sites and imports are left out; mapped and unknown kept")
        check("1208" in {"%x" % s for s, _, _ in drfacts.select_sites(sites, db, all_sites=True)}, "--all keeps owned sites")
        check({"%x" % s for s, _, _ in drfacts.select_sites(sites, db, subsystem="animation")} == {"1100", "1104"},
              "--subsystem keeps the sites in that subsystem's functions")
        check("1010" in {"%x" % s for s, _, _ in drfacts.select_sites(sites, db, min_count=50)} and
              "1018" not in {"%x" % s for s, _, _ in drfacts.select_sites(sites, db, min_count=50)},
              "--min-count drops sites with fewer calls")
        check(db.is_start(0x3030) and db.funcs[0x5000][0] == 0x48, "missed-functions.jsonl: missed starts and resized sizes merged")

        rec = {r["site"]: r for r in drfacts.receivers(kept, db)}
        r = rec["1010"]
        check(r["slot"] == 2 and r["receiver"] == "cA" and r["declares"] == "cA" and r["certain"],
              "three targets of cA, cB, cC at slot 2: receiver cA (cI has 2 slots, so it is not slot 2's declarer)")
        check(r["method"] == "Get" and r["fact"]["ret"] == "u32" and r["count"] == 80, "method named from the fact; count")
        check(rec["1018"]["receiver"] == "cB" and rec["1018"]["declares"] == "cA" and rec["1018"]["method"] == "Get",
              "one target of cB only: receiver cB, declared by cA, the fact found on the chain")
        check(rec["1020"]["receiver"] == "cA" and rec["1020"]["classes"] == ["cM@8"],
              "a target at slot 2 of cM's face-8 vftable: receiver cA (the base at offset 8), not cM")
        check(rec["1024"]["receiver"] == "cA" and rec["1024"]["declares"] == "cI" and rec["1024"]["method"] == "AddRef"
              and rec["1024"]["certain"] and rec["1024"]["named_on"] == "cI", "a target cA, its subclasses and cM@8 hold at slot 1: cA, declared by cI, named from interface-slots")
        check(rec["1028"]["receiver"] is None and rec["1028"]["why"].startswith("folded body: one of 2")
              and sorted(rec["1028"]["candidates"]) == ["cB", "cZ"] and not rec["1028"]["certain"],
              "a body folded across unrelated cB and cZ alone: one of 2, both listed, uncertain")
        check(rec["102c"]["receiver"] == "cA" and rec["102c"]["method"] == "Put" and rec["102c"]["why"] == "folded" and rec["102c"]["folded"]
              and not rec["102c"]["certain"], "the folded body beside a target of cA's family: cA (the cB cluster fits), uncertain")
        check(rec["1030"]["receiver"] is None and rec["1030"]["why"] == "no single common base"
              and sorted(rec["1030"]["candidates"]) == ["cP", "cQ"], "two unrelated interfaces both fit: none, listed")
        check(rec["1034"]["why"].startswith("our classes only") and rec["1034"]["host_targets"] == 1,
              "host targets only: our classes, unnamed")
        check(rec["1038"]["why"] == "no class holds the target at this slot", "a target no vftable holds")
        check("1040" not in rec and "1048" in rec and rec["1048"]["slot"] == 0, "reg sites have no receiver row")

        mis = {m["rva"]: m for m in drfacts.missed(sites, kept, db, image)}
        check(set(mis) == {"3010", "3020", "4010", "4444", "5020"}, "targets not at a function start (known missed ones not)")
        check(mis["3010"]["kind"] == "inside" and mis["3010"]["certain"] and "int3" in mis["3010"]["why"]
              and mis["3010"]["container"]["rva"] == "3000" and mis["3010"]["container"]["offset"] == "10",
              "a call into a function after int3: inside, certain, with the container")
        check(mis["3020"]["kind"] == "inside" and not mis["3020"]["certain"], "no padding before it: uncertain")
        check(mis["4010"]["kind"] == "no-function" and mis["4010"]["certain"] and "4000" in mis["4010"]["why"]
              and "jumped to" in mis["4010"]["why"],
              "a tail jump from another function into code right after a record: certain (record end)")
        check(mis["5020"]["kind"] == "own-jump" and not mis["5020"]["certain"],
              "a jmp from inside its own function: own-jump, never a missed function")
        check(mis["4444"]["kind"] == "no-function" and mis["4444"]["count"] == 1, "a target in no function: no-function")
        nob = {m["rva"]: m for m in drfacts.missed(sites, kept, db, None)}
        check(not nob["3010"]["certain"] and nob["3010"]["why"] == "image bytes not read" and nob["4010"]["certain"],
              "without image bytes only the record-end rule decides")

        cal = {c["function"]: c for c in drfacts.callees(kept, db)}
        c = cal["1000"]["callees"]
        check(c[0] == {"target": "2000", "name": "cA::Get", "count": 50} and
              {x["target"] for x in c} >= {"2010", "2020", "3010", "H1234"} and "5000" in cal and "1200" not in cal,
              "callees per function, most called first, owned functions left out")
        check(next(x for x in c if x["target"] == "2010")["count"] == 20 + 7 + 1, "a callee's calls summed over sites")

        cs = drfacts.callsite_entries(list(rec.values()), db)
        by = {e["rva"]: e for e in cs}
        check(set(by) == {"0x1010", "0x1018", "0x1020", "0x1100"}, "call-site entries only for certain sites with a fact")
        e = by["0x1018"]
        check(e["params"][0] == {"name": "this", "type": "cA*"} and e["params"][1]["name"] == "index"
              and e["ret"] == "u32" and e["cc"] == "__thiscall" and "tentative" not in e, "this typed as the interface the method is named on (cA), not the receiver cB")
        check(by["0x1100"].get("tentative") is True and by["0x1100"]["params"] == [{"name": "this", "type": "cA*"}],
              "a tentative fact gives a tentative call site")

        un = {u["class"]: u for u in drfacts.unreached(sites, db)}
        check(un["cNever"]["reached"] == 1 and un["cA"]["reached"] == 3 and un["cA"]["entries"] == 4 and
              un["cA"]["own"] == 1 and un["cA"]["own_reached"] == 1 and un["cNever"]["own"] == 0 and
              un["cA"]["owned"] == 1 and un["cA"]["own_owned"] == 1 and un["cX"]["owned"] == 0, "unreached: entries reached per class")
        un = {u["class"]: u for u in drfacts.unreached({}, db, "animation")}
        check(set(un) == {"cNever", "cM"} and un["cNever"]["reached"] == 0, "unreached --subsystem: the class's subsystem")

        summ = drfacts.summarize(sites, kept, list(rec.values()), list(mis.values()), list(cal.values()), db)
        check(summ["all"]["missed_certain"] == 2 and summ["all"]["missed_own_jump"] == 1 and
              summ["animation"]["sites"] == 2, "summary counts overall and per subsystem")

        rv = root / "rvas.json"
        out = io.StringIO()
        with redirect_stdout(out):
            drfacts.main([str(trace), "--db", str(db_dir), "--exe", str(root / "none.exe"), "--kind", "missed",
                          "--certain-rvas", str(rv), "--callsites", str(root / "cs.json"), "--json"])
        doc = json.loads(out.getvalue())
        check(json.loads(rv.read_text()) == ["0x4010"] and len(doc["missed"]) == 5,
              "--certain-rvas without the image: the record-end start only; --json lists all")
        check(len(json.loads((root / "cs.json").read_text())["annotations"]) == 4, "--callsites writes the annotate file")
        out = io.StringIO()
        with redirect_stdout(out):
            drfacts.main([str(trace), "--db", str(db_dir), "--exe", str(root / "none.exe"), "--kind", "receivers"])
        check("1010 slot 2 in 1000 cWorld::Draw [scenegraph]: cA::Get, 80 calls" in out.getvalue(), "text receivers line")
        out = io.StringIO()
        with redirect_stdout(out):
            drfacts.main([str(trace), "--db", str(db_dir), "--exe", str(root / "none.exe")])
        check("scenegraph" in out.getvalue() and "slot_sites" in out.getvalue(), "text summary")

        # --write-edges: every site (owned ones too), targets split into image / host / other, runs per site
        trace2 = root / "t2.txt"
        trace2.write_text("# ts2drtrace 1\nrange a0000000 1000000\nI 1010 mem 8 2000 5\nend\n", encoding="ascii")
        edges = root / "edges.jsonl"
        out = io.StringIO()
        with redirect_stdout(out):
            drfacts.main([str(trace), str(trace2), "--db", str(db_dir), "--exe", str(root / "none.exe"),
                          "--write-edges", str(edges)])
        raw = edges.read_bytes()
        rows = {r["site"]: r for r in map(json.loads, raw.decode().splitlines())}
        check(b"\r" not in raw and "0x1208" in rows, "--write-edges: LF lines, owned sites kept")
        r = rows["0x1010"]
        check(r["function"] == "0x1000" and r["op"] == "call" and r["shape"] == "mem" and r["slot"] == 2 and
              r["targets"] == {"0x2000": 55, "0x2010": 20, "0x2020": 10} and r["runs"] == 2,
              "--write-edges: a slot site's function, slot, summed targets, runs over both traces")
        check(r.get("receiver") == rec["1010"]["receiver"] and r.get("method") == rec["1010"]["method"] and
              bool(r.get("certain")) == bool(rec["1010"]["certain"]), "--write-edges: the receivers row's facts")
        check(rows["0x1034"]["targets"] == {} and rows["0x1034"]["host"] == 9, "--write-edges: host targets counted apart")
        check("0x104c" not in rows and "slot" not in rows["0x1040"], "--write-edges: import calls left out; reg sites no slot")
        check(rows["0x1048"]["op"] == "jump" and rows["0x1018"]["runs"] == 1, "--write-edges: jumps; one-trace sites")
        check("2 traces" in out.getvalue(), "--write-edges: summary line")
    finally:
        shutil.rmtree(root, ignore_errors=True)
    if failures:
        print("%d FAILED" % len(failures))
        return 1
    print("all passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
