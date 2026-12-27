#!/usr/bin/env python3
"""Tests for tools/drcalls.py (DynamoRIO indirect-call traces -> named sites, slots, receiver classes). Run:

  tools/py -I tools/tests/test_drcalls.py

A synthetic db (functions, names, status, classes with vftables) and two synthetic trace files.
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
        {"rva": "0x1000", "size": 0x40, "name": "FUN_a0001000"},   # caller, unowned (no status)
        {"rva": "0x1100", "size": 0x20, "name": "FUN_a0001100"},   # caller, mapped
        {"rva": "0x1200", "size": 0x20, "name": "FUN_a0001200"},   # caller, verified (owned)
        {"rva": "0x2000", "size": 0x10, "name": "FUN_a0002000"},   # cA::Draw
        {"rva": "0x2010", "size": 0x10, "name": "FUN_a0002010"},   # cB::Draw
        {"rva": "0x2020", "size": 0x30, "name": "FUN_a0002020"},   # a plain function
    ])
    write_jsonl(db / "names.jsonl", [
        {"rva": "0x1000", "name": "cWorld::Update"},
        {"rva": "0x2000", "name": "cA::Draw"},
        {"rva": "0x2010", "name": "cB::Draw"},
        {"rva": "0x2030", "name": "lib_helper"},                    # a name inside 0x2020's range, no function row
    ])
    write_jsonl(db / "status" / "World.jsonl", [
        {"rva": "0x1100", "status": "mapped"},
        {"rva": "0x1200", "status": "verified"},
        {"rva": "0x2000", "status": "reimplemented"},
    ])
    write_jsonl(db / "classes.jsonl", [
        {"name": "cA", "bases": [], "vftables": [{"rva": "0x5000", "offset": 0, "entries": ["0x3000", "0x3010", "0x2000"]}]},
        {"name": "cB", "bases": ["cA"], "vftables": [{"rva": "0x5100", "offset": 0, "entries": ["0x3000", "0x3010", "0x2010"]},
                                                      {"rva": "0x5200", "offset": 8, "entries": ["0x2000", "0x2010"]}]},
        {"name": "cC", "bases": [], "vftables": []},
    ])
    return db


RUN_A = """# ts2drtrace 1
range a0000000 1000000
dynamorio built against 11.3
written at exit, 5000 ms after start, write 3
sites 4 instrumented, 0 not recorded (site table full)
pairs 6, 0 calls not counted (pair table full)
I 1010 mem 8 2000 70
I 1010 mem 8 2010 30
I 1020 reg - 2020 5
I 1030 abs 9000 MKERNEL32.dll+1c7b0 9
J 1104 mem 4 2028 2
I 1208 mem 8 2010 11
I 1038 reg - H1234 4
end
"""
RUN_B = """# ts2drtrace 1
range a0000000 1000000
written periodically, 2000 ms after start, write 1
I 1010 mem 8 2000 5
I 3333 reg - ?12345678 1
I 1014 mem 4 2010 3
I 1040 reg - 2020 1
I 1044 reg - 2030 1
"""


def main():
    root = Path(tempfile.mkdtemp(prefix="drcalls-test-"))
    try:
        db = make_db(root)
        a, b = root / "a.txt", root / "b.txt"
        a.write_text(RUN_A, encoding="ascii")
        b.write_text(RUN_B, encoding="ascii")

        sites, runs = drcalls.read_runs([a, b])
        check(sites[0x1010]["targets"] == {0x2000: 75, 0x2010: 30}, "two runs are summed per (site, target)")
        check(runs[0].get("complete") and not runs[1].get("complete"), "a run without an end line is incomplete")
        check(sites[0x1104]["jump"] and not sites[0x1010]["jump"], "J lines are jumps, I lines calls")
        check(sites[0x1020]["disp"] is None and sites[0x1010]["disp"] == 8, "reg sites have no displacement")

        rows, totals = drcalls.describe(sites, drcalls.Db(db))
        by = {r["site"]: r for r in rows}
        r = by.get("1010")
        check(r and r["slot"] == 2 and r["function"] == "1000" and r["function_name"] == "cWorld::Update",
              "mem 8 site: slot 2, containing function named from names.jsonl")
        check(r and r["function_status"] is None, "a function with no status line has status None")
        t = {x["target"]: x for x in r["targets"]} if r else {}
        check(t.get("2000", {}).get("classes") == ["cA"] and t.get("2000", {}).get("count") == 75,
              "target at slot 2 of cA's vftable: receiver class cA")
        check(t.get("2010", {}).get("classes") == ["cB"], "target at slot 2 of cB's vftable: cB (not its face 8 vftable)")
        check(t.get("2000", {}).get("status") == "reimplemented", "target status is read")
        check(r and [x["target"] for x in r["targets"]] == ["2000", "2010"], "targets by count, most first")

        j = by.get("1104")
        jt = j["targets"][0] if j else {}
        check(j and j["slot"] == 1 and jt.get("function_start") is False and jt.get("inside") == "FUN_a0002020+8",
              "a target inside a function: not a function start, with the function and offset")
        check(jt.get("classes") == [], "no class has that target at that slot")

        check("1030" not in by and totals["import_sites"] == 1, "import calls are counted, not listed")
        check(by.get("1038", {}).get("targets", [{}])[0].get("target") == "H1234", "host targets stay as H<offset>")
        check(by.get("3333", {}).get("function") is None, "a site outside every known function: no function")
        f = by.get("1014", {}).get("targets", [{}])[0]
        check(f.get("classes") == ["cB@8"], "a target at slot 1 of cB's face-8 vftable: cB@8")
        check("1040" in by and by["1040"]["function"] is None, "a site just past a function's end is not in it")
        n = by.get("1044", {}).get("targets", [{}])[0]
        check(n.get("function_start") is True and n.get("name") == "lib_helper",
              "a target named in names.jsonl is a function start even without a functions.jsonl row")
        check(totals["sites"] == 9 and totals["one_target"] == 8 and totals["several_targets"] == 1,
              "totals: sites, one target, several")
        check(totals["targets_not_at_function_start"] == 1, "totals: targets not at a function start")
        check(totals["calls"] == 75 + 30 + 5 + 2 + 11 + 4 + 1 + 3 + 1 + 1, "totals: calls of the listed sites")

        rows_i, _ = drcalls.describe(sites, drcalls.Db(db), imports=True)
        check(any(x["site"] == "1030" for x in rows_i), "--imports lists import calls")

        rows_u, totals_u = drcalls.describe(sites, drcalls.Db(db), unowned=True)
        su = {x["site"] for x in rows_u}
        check("1208" not in su and "1104" in su and "1010" in su and "3333" in su,
              "--unowned drops the verified function's site, keeps mapped and unknown ones")
        check(totals_u["sites"] == 8, "--unowned totals count the kept sites")

        # library code: a matched function start (0x1100) and a third-party range (0x1200..0x1220) are left out
        write_jsonl(db / "library-matches.jsonl", [{"rva": "0x1100", "names": ["_lib"], "lib": ["x"]}])
        write_jsonl(db / "third-party.jsonl", [{"name": "x", "rvas": [["0x1200", "0x1220"]]}])
        rows_l, totals_l = drcalls.describe(sites, drcalls.Db(db))
        sl = {x["site"] for x in rows_l}
        check("1104" not in sl and "1208" not in sl and "1010" in sl and totals_l["library_sites"] == 2,
              "library sites are left out and counted")
        rows_l, totals_l = drcalls.describe(sites, drcalls.Db(db), library=True)
        check({"1104", "1208"} <= {x["site"] for x in rows_l} and totals_l["library_sites"] == 0, "--library lists them")
        (db / "library-matches.jsonl").unlink()
        (db / "third-party.jsonl").unlink()

        # --baseline: pairs an earlier trace has are dropped; a site with a new target stays, with that target only
        base, _ = drcalls.read_runs([a])
        rows_b, totals_b = drcalls.describe(sites, drcalls.Db(db), baseline=base)
        first, _ = drcalls.describe(base, drcalls.Db(db))
        pairs_a = sum(len(x["targets"]) for x in first)
        pairs_all = sum(len(x["targets"]) for x in rows)
        check(totals_b["baseline_pairs"] == pairs_a and sum(len(x["targets"]) for x in rows_b) == pairs_all - pairs_a and
              pairs_all > pairs_a > 0, "--baseline drops exactly the first run's pairs")
        for x in rows_b:
            seen = base.get(int(x["site"], 16), {"targets": {}})["targets"]
            check(all((int(t["target"], 16) if "name" in t else t["target"]) not in seen for t in x["targets"]),
                  "--baseline keeps only targets the baseline lacks (site %s)" % x["site"])

        out = io.StringIO()
        with redirect_stdout(out):
            drcalls.main([str(a), str(b), "--db", str(db), "--json"])
        doc = json.loads(out.getvalue())
        check(doc["totals"]["sites"] == 9 and len(doc["runs"]) == 2, "--json: totals and runs")
        out = io.StringIO()
        with redirect_stdout(out):
            drcalls.main([str(a), str(b), "--db", str(db)])
        text = out.getvalue()
        check("I 1010 (mem 8 slot 2) in 1000 cWorld::Update [-]" in text, "text: site line with slot and function")
        check("<- cA" in text and "NOT A FUNCTION START (FUN_a0002020+8)" in text and "INCOMPLETE" in text,
              "text: receiver classes, middle-of-function targets, incomplete runs")
    finally:
        shutil.rmtree(root, ignore_errors=True)
    if failures:
        print("%d FAILED" % len(failures))
        return 1
    print("all passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
