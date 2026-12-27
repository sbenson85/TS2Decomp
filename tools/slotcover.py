#!/usr/bin/env python3
"""How much of the open code's vtable-slot calls the shared Ghidra program names: the measure of type propagation.

    tools/py -I tools/slotcover.py --subsystem scenegraph [--sample 150] [--seed 1] [--min-size 200] [--worst 15]

Takes a fixed random sample of the subsystem's functions that are not ours yet, asks the server for their pseudo-code
and counts the calls through a named slot (`recv->vt->s4_Write`, receiver typed) against the raw ones
(`(**(code **)(*x + 0x10))`, receiver untyped), split by what the raw receiver is: a parameter, `this`'s field, a
local, the stack. The same seed gives the same sample, so the number before and after a propagation step compares.
Appends one line to local/slotcover.log.
"""
import argparse
import datetime
import json
import random
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import lanepack  # noqa: E402
import tsdb  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent


def receiver_kind(key):
    k = key.lstrip("*( ")
    if re.match(r"param_\d+|in_ECX|unaff_|in_stack|\w*Stack", k):
        return "parameter / register" if not re.match(r"in_stack|\w*Stack", k) else "stack"
    if k.startswith("this"):
        return "this's field"
    if re.match(r"local_|[a-z]+Var\d+", k):
        return "local"
    return "other"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--subsystem", default="scenegraph")
    ap.add_argument("--sample", type=int, default=150)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--min-size", type=int, default=200)
    ap.add_argument("--worst", type=int, default=10)
    ap.add_argument("--note", default="")
    a = ap.parse_args()
    db = lanepack.Db()
    pool = sorted(int(r["rva"], 16) for r in tsdb.jsonl("subsystems.jsonl") if r["subsystem"] == a.subsystem)
    pool = [r for r in pool if r in db.functions and db.kind(r) in ("OPEN", "open", "mapped") and db.size(r) >= a.min_size]
    random.Random(a.seed).shuffle(pool)
    sample = sorted(pool[:a.sample])
    named = raw = 0
    kinds, per = {}, []
    got = 0
    for i in range(0, len(sample), 25):
        calls = lanepack.slot_calls(sample[i:i + 25])
        for rva, c in calls.items():
            got += 1
            n, r = sum(c["named"].values()), sum(c["raw"].values())
            named += n
            raw += r
            per.append((r, n, rva))
            for key, count in c["raw"].items():
                kinds[receiver_kind(key)] = kinds.get(receiver_kind(key), 0) + count
    total = named + raw
    if not got:
        print("slotcover: the Ghidra server did not answer")
        return 1
    share = 100.0 * named / total if total else 0.0
    print(f"slotcover {a.subsystem}: {got} of {len(sample)} sampled open functions (pool {len(pool)}, seed {a.seed}): "
          f"{named} of {total} slot calls named ({share:.1f}%)")
    print("   raw receivers: " + ", ".join(f"{k} {v}" for k, v in sorted(kinds.items(), key=lambda kv: -kv[1])))
    for r, n, rva in sorted(per, reverse=True)[:a.worst]:
        print(f"   {rva:#x}  {db.size(rva)} B  raw {r}, named {n}  {db.name(rva)[:60]}")
    log = tsdb.main_root() / "local" / "slotcover.log"
    with log.open("a", encoding="utf-8") as fh:
        fh.write(json.dumps({"at": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%MZ"),
                             "subsystem": a.subsystem, "seed": a.seed, "sample": got, "named": named, "raw": raw,
                             "kinds": kinds, "note": a.note}) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
