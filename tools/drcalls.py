#!/usr/bin/env python3
"""Names the indirect calls of the original's own code recorded by DynamoRIO (a trial: tools/drtrace.ps1, client
tools/drtrace/drtrace.c, docs/coverage.md "Indirect calls of the original's own code (DynamoRIO trial)").

  tools/py -I tools/drcalls.py local/drtrace/<run>.txt [more runs] [--unowned] [--json] [--db DIR] [--limit N]

A trace line is `I|J <site rva> <kind> <disp> <target> <count>` (I call, J jump; kind reg, mem, memx or abs; target an rva
in the image, H<offset> in the host exe, M<module>+<offset>, ?<address>). Several runs are summed.

Per call site: the function that contains it (db/functions.jsonl ranges, with db/missed-functions.jsonl and
db/static-initializers.jsonl merged as tsdb.functions() does; name from db/names.jsonl, else Ghidra's; status
from db/status/*.jsonl), the slot (disp / 4) for a `mem` site, and each target named the same way. For a `mem` site
whose targets are image functions, the receiver classes: those whose vftable (db/classes.jsonl) has that target at that
slot (vftable `entries` are rvas from the vtable's start; a face other than 0 is shown as Class@face). Imports (abs sites
whose targets are in other modules) are counted, not listed, unless --imports.

Totals: sites seen, with one target, with several; targets not at a function start (a site that jumps into the middle
of a function, or db/functions.jsonl misses the function: worth a look either way).
--unowned keeps only sites whose containing function has no status above `mapped` (unknown functions count as unowned).
Sites inside library code (db/library-matches.jsonl function starts, db/third-party.jsonl ranges: expat, zlib, the
CRT...) are left out unless --library: they are the toolchain's or a vendor's, never ours to reimplement, and one
parser's inner loop outnumbers everything else. --baseline FILE... drops every site/target pair an earlier trace
already has, so a manual session shows what it reached that the scripted runs did not.
--json prints {"runs", "sites": [...], "totals"} instead of text.
"""
import argparse
import bisect
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OWNED = {"reimplemented", "verified", "trace-verified", "replaced"}
LINE = re.compile(r"^([IJ]) ([0-9a-f]+) (reg|mem|memx|abs|\?) (\S+) (\S+) (\d+)$")


def read_runs(paths):
    """(sites: {site rva: {"jump", "kind", "disp", "targets": {target: count}}}, runs: [header dict])."""
    sites, runs = {}, []
    for path in paths:
        head = {"file": str(path)}
        with open(path, encoding="ascii", errors="replace") as f:
            for line in f:
                line = line.rstrip("\n")
                m = LINE.match(line)
                if m:
                    jump, site, kind, disp, target, count = m.groups()
                    s = sites.setdefault(int(site, 16), {"jump": jump == "J", "kind": kind,
                                                         "disp": None if disp == "-" else int(disp, 16), "targets": {}})
                    if re.fullmatch(r"[0-9a-f]+", target):
                        target = int(target, 16)
                    s["targets"][target] = s["targets"].get(target, 0) + int(count)
                elif line.startswith(("range ", "written ", "pairs ", "sites ", "host ", "dynamorio ")):
                    key, _, rest = line.partition(" ")
                    head[key] = rest
                elif line == "end":
                    head["complete"] = True
        runs.append(head)
    return sites, runs


class Db:
    def __init__(self, db):
        db = Path(db)
        self.names, self.status, starts = {}, {}, []
        self.funcs = {}
        for row in jsonl(db / "functions.jsonl"):
            rva = int(row["rva"], 16)
            self.funcs[rva] = (row.get("size") or 1, row.get("name"))
        # the code Ghidra missed or cut short, merged as tsdb.functions() does (static initialisers, missedfuncs.py)
        for e in jsonl(db / "static-initializers.jsonl"):
            self.funcs.setdefault(int(e["rva"], 16), (e.get("size") or 1, None))
        for e in jsonl(db / "missed-functions.jsonl"):
            rva = int(e["rva"], 16)
            if e.get("kind") == "resized" and rva in self.funcs:
                self.funcs[rva] = (e["size"], self.funcs[rva][1])
            elif e.get("kind") == "missed":
                self.funcs.setdefault(rva, (e.get("size") or 1, None))
        self.starts = sorted(self.funcs)
        for row in jsonl(db / "names.jsonl"):
            self.names[int(row["rva"], 16)] = row["name"]
        for p in sorted((db / "status").glob("*.jsonl")) if (db / "status").is_dir() else []:
            for row in jsonl(p):
                self.status[int(row["rva"], 16)] = row["status"]
        # library code: matched function starts, and the third-party ranges
        self.library = set()
        self.library_ranges = []
        if (db / "library-matches.jsonl").is_file():
            self.library = {int(row["rva"], 16) for row in jsonl(db / "library-matches.jsonl")}
        if (db / "third-party.jsonl").is_file():
            for row in jsonl(db / "third-party.jsonl"):
                for lo, hi in row.get("rvas", []):
                    self.library_ranges.append((int(lo, 16), int(hi, 16)))
        # (target rva, slot) -> [class or class@face]
        self.slot_classes = {}
        for c in jsonl(db / "classes.jsonl"):
            for vt in c.get("vftables", []):
                label = c["name"] if not vt.get("offset") else "%s@%d" % (c["name"], vt["offset"])
                for slot, e in enumerate(vt.get("entries", [])):
                    self.slot_classes.setdefault((int(e, 16), slot), []).append(label)

    def containing(self, rva):
        """The function start whose range holds rva, or None."""
        i = bisect.bisect_right(self.starts, rva) - 1
        if i >= 0:
            start = self.starts[i]
            if rva < start + self.funcs[start][0]:
                return start
        return None

    def is_library(self, site, fn):
        return fn in self.library or any(lo <= site < hi for lo, hi in self.library_ranges)

    def name(self, rva):
        if rva in self.names:
            return self.names[rva]
        if rva in self.funcs and self.funcs[rva][1]:
            return self.funcs[rva][1]
        return "FUN_%08x" % (0xa0000000 + rva)


def jsonl(path):
    if not Path(path).exists():
        return []
    with open(path, encoding="utf-8") as f:
        return [json.loads(line) for line in f if line.strip()]


def describe(sites, db, unowned=False, imports=False, library=False, baseline=None):
    out, totals = [], {"sites": 0, "one_target": 0, "several_targets": 0, "targets_not_at_function_start": 0,
                       "import_sites": 0, "calls": 0, "library_sites": 0, "baseline_pairs": 0}
    for site in sorted(sites):
        s = sites[site]
        targets = s["targets"]
        foreign = all(isinstance(t, str) and t.startswith("M") for t in targets)
        if s["kind"] == "abs" and foreign:
            totals["import_sites"] += 1
            if not imports:
                continue
        fn = db.containing(site)
        if not library and db.is_library(site, fn):
            totals["library_sites"] += 1
            continue
        if baseline is not None and site in baseline:
            seen = baseline[site]["targets"]
            fresh = {t: n for t, n in targets.items() if t not in seen}
            totals["baseline_pairs"] += len(targets) - len(fresh)
            if not fresh:
                continue
            targets = fresh
        status = db.status.get(fn) if fn is not None else None
        if unowned and status in OWNED:
            continue
        slot = s["disp"] // 4 if s["kind"] == "mem" and s["disp"] is not None and s["disp"] % 4 == 0 and s["disp"] < 0x1000 else None
        row = {"site": "%x" % site, "jump": s["jump"], "kind": s["kind"],
               "disp": None if s["disp"] is None else "%x" % s["disp"], "slot": slot,
               "function": None if fn is None else "%x" % fn, "function_name": None if fn is None else db.name(fn),
               "function_status": status, "targets": []}
        for t, count in sorted(targets.items(), key=lambda kv: -kv[1]):
            entry = {"target": t if isinstance(t, str) else "%x" % t, "count": count}
            if isinstance(t, int):
                entry["name"] = db.name(t)
                entry["status"] = db.status.get(t)
                entry["function_start"] = t in db.funcs or t in db.names  # names.jsonl names function starts too
                if not entry["function_start"]:
                    totals["targets_not_at_function_start"] += 1
                    inside = db.containing(t)
                    if inside is not None:
                        entry["inside"] = "%s+%x" % (db.name(inside), t - inside)
                if slot is not None:
                    entry["classes"] = sorted(db.slot_classes.get((t, slot), []))
            row["targets"].append(entry)
            totals["calls"] += count
        totals["sites"] += 1
        totals["one_target" if len(targets) == 1 else "several_targets"] += 1
        out.append(row)
    return out, totals


def print_text(rows, totals, runs, limit):
    for r in runs:
        print("run %s: range %s; %s; %s%s" % (r["file"], r.get("range", "?"), r.get("written", "?"), r.get("pairs", "?"),
                                              "" if r.get("complete") else "; INCOMPLETE (no end line)"))
    for row in rows[:limit] if limit else rows:
        shape = row["kind"] + ("" if row["disp"] is None else " " + row["disp"])
        slot = "" if row["slot"] is None else " slot %d" % row["slot"]
        where = "?" if row["function"] is None else "%s %s [%s]" % (row["function"], row["function_name"],
                                                                     row["function_status"] or "-")
        print("%s %s (%s%s) in %s" % ("J" if row["jump"] else "I", row["site"], shape, slot, where))
        for t in row["targets"]:
            extra = ""
            if "name" in t:
                extra = " %s [%s]" % (t["name"], t["status"] or "-")
                if not t["function_start"]:
                    extra += " NOT A FUNCTION START" + (" (%s)" % t["inside"] if "inside" in t else "")
                if t.get("classes"):
                    extra += " <- " + ", ".join(t["classes"][:6]) + (" +%d" % (len(t["classes"]) - 6) if len(t["classes"]) > 6 else "")
            print("    %8d -> %s%s" % (t["count"], t["target"], extra))
    print("totals: %(sites)d sites (%(one_target)d with one target, %(several_targets)d with several), %(calls)d calls; "
          "%(targets_not_at_function_start)d targets not at a function start; %(import_sites)d import sites not listed; "
          "%(library_sites)d library sites not listed; %(baseline_pairs)d pairs already in the baseline" % totals)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("traces", nargs="+")
    ap.add_argument("--db", default=str(ROOT / "db"))
    ap.add_argument("--unowned", action="store_true", help="only sites in functions with no status above mapped")
    ap.add_argument("--imports", action="store_true", help="also list import calls (abs sites into other modules)")
    ap.add_argument("--library", action="store_true", help="also list sites inside library code")
    ap.add_argument("--baseline", nargs="+", default=None, help="traces whose site/target pairs are left out")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--limit", type=int, default=0, help="list at most N sites (text)")
    a = ap.parse_args(argv)
    sites, runs = read_runs(a.traces)
    baseline = read_runs(a.baseline)[0] if a.baseline else None
    rows, totals = describe(sites, Db(a.db), unowned=a.unowned, imports=a.imports, library=a.library, baseline=baseline)
    if a.json:
        json.dump({"runs": runs, "sites": rows, "totals": totals}, sys.stdout, indent=1)
        print()
    else:
        print_text(rows, totals, runs, a.limit)
    return 0


if __name__ == "__main__":
    sys.exit(main())
