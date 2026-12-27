#!/usr/bin/env python3
"""The record of what our checks find: one line per confirmed bug in src/, vacuous test or bug of the original, and which
check found it first. It answers which checks earn their time (notes/decisions.md, 2026-12-24), so a finding goes in when it
is confirmed, by whoever confirmed it, also when the fix is one line.

  defect_ledger.py add --lane 261224z --rva 0x60a010 --kind src_bug --channel mutant --was-verified no
                       --root-cause "wrong bound" --commit abc1234 --note "the last row was skipped" [--mutants ID,ID]
  defect_ledger.py summary [--lane ID] [--since YYYY-MM-DD]
  defect_ledger.py --check          every line's fields and values; exit 1 when one is wrong

The file is local/defect-ledger.jsonl of the main checkout (not committed), also from a worktree; --ledger names another. It is
append-only: a wrong line is corrected by a later `add` with --corrects N (its line number), which takes its place in the
summary. The fields:
  lane          the lane whose code or test it is about (its id), or "coordinator"
  rva           the original function, 0x...; "none" for a defect that belongs to no function
  kind          src_bug: our code differed from the original where it matters
                vacuous_test: a test could not fail for something it claims to check (a surviving mutant that led to a new
                              or stronger check is one)
                original_bug: the original's own bug, kept on purpose (// ORIGINAL-BUG:)
  channel       what showed it first: difftest, fuzz, mutant, coverage, review, coordinator_mutant, game, later_lane
  was_verified  whether the function's status was `verified` or `trace-verified` when it was found
  root_cause    a few words that group findings: the same words for the same cause
  commit        the commit that fixed or recorded it, "" while there is none
  note          what was wrong, in a sentence
  mutants       the ids of the mutants that showed it (the stamp's "id"): they make it a gap class of
                `mutant_audit.py screen-report`
"""
import argparse
import collections
import datetime
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

KINDS = ("src_bug", "vacuous_test", "original_bug")
CHANNELS = ("difftest", "fuzz", "mutant", "coverage", "review", "coordinator_mutant", "game", "later_lane")
FIELDS = ("lane", "rva", "kind", "channel", "was_verified", "root_cause", "commit", "note")
OPTIONAL = ("mutants", "corrects", "time")
LANE = re.compile(r"\d{6}[a-z]{1,3}|[A-Z]{1,3}\d*|coordinator")


def default_path():
    return tsdb.main_root() / "local" / "defect-ledger.jsonl"


def problems(row, number=None):
    """What is wrong with a row; number: its line, for "corrects"."""
    if not isinstance(row, dict):
        return ["not an object"]
    out = [f"no {key!r}" for key in FIELDS if key not in row]
    out += [f"unknown field {key!r}" for key in row if key not in FIELDS + OPTIONAL]
    if out:
        return out
    out += [f"{key!r} is not text" for key in FIELDS if key != "was_verified" and not isinstance(row[key], str)]
    if out:
        return out
    if not LANE.fullmatch(row["lane"]):
        out.append(f"lane {row['lane']!r} is no lane id (261224z) and not \"coordinator\"")
    if not re.fullmatch(r"0x[0-9a-f]+|none", row["rva"]):
        out.append(f"rva {row['rva']!r} is neither 0x... (lower case) nor \"none\"")
    if row["kind"] not in KINDS:
        out.append(f"kind {row['kind']!r} is none of {', '.join(KINDS)}")
    if row["channel"] not in CHANNELS:
        out.append(f"channel {row['channel']!r} is none of {', '.join(CHANNELS)}")
    if not isinstance(row["was_verified"], bool):
        out.append("was_verified is not true or false")
    if not re.fullmatch(r"(?:[0-9a-f]{7,40})?", row["commit"]):
        out.append(f"commit {row['commit']!r} is no commit id")
    out += [f"{key} is empty" for key in ("root_cause", "note") if not row[key].strip()]
    ids = row.get("mutants", [])
    if not isinstance(ids, list) or not all(isinstance(i, str) and re.fullmatch(r"[0-9a-f]{16}", i) for i in ids):
        out.append("mutants is not a list of 16-digit mutant ids")
    corrects = row.get("corrects")
    if corrects is not None and (type(corrects) is not int or corrects < 1 or (number is not None and corrects >= number)):
        out.append(f"corrects {corrects!r} is not the number of an earlier line")
    return out


def read(path):
    """[(line number, row or None, [problems])] of the ledger; empty without a file."""
    if not Path(path).is_file():
        return []
    out = []
    for number, line in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), 1):
        try:
            row = json.loads(line)
        except ValueError as exc:
            out.append((number, None, [f"not JSON: {exc}"]))
            continue
        out.append((number, row, problems(row, number)))
    return out


def standing(entries):
    """The good rows that no later one corrects, as [(line number, row)]."""
    good = [(number, row) for number, row, wrong in entries if not wrong]
    replaced = {row["corrects"] for _, row in good if row.get("corrects")}
    return [(number, row) for number, row in good if number not in replaced]


def add(path, row):
    """Append `row`; ValueError when it is wrong or already there."""
    entries = read(path)
    wrong = problems(row, len(entries) + 1)
    if wrong:
        raise ValueError("; ".join(wrong))
    same = lambda a, b: all(a.get(key) == b.get(key) for key in ("lane", "rva", "kind", "root_cause", "note"))  # noqa: E731
    known = next((number for number, old in standing(entries) if same(old, row) and row.get("corrects") != number), None)
    if known:
        raise ValueError(f"line {known} already says this")
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("a", encoding="utf-8", newline="\n") as f:  # one write: lanes may append at the same time
        f.write(json.dumps(row, ensure_ascii=False) + "\n")
    return len(entries) + 1


def summary(rows):
    """The lines of `summary` for [(line number, row)]."""
    if not rows:
        return ["no findings recorded"]
    rows = [row for _, row in rows]
    lanes = len({row["lane"] for row in rows})
    out = [f"{len(rows)} finding(s) of {lanes} lane(s): "
           + ", ".join(f"{sum(r['kind'] == kind for r in rows)} {kind}" for kind in KINDS)]
    out.append(f"{'found by':20}" + "".join(f"{kind:>14}" for kind in KINDS) + f"{'was verified':>14}")
    for channel in CHANNELS:
        mine = [r for r in rows if r["channel"] == channel]
        if mine:
            out.append(f"{channel:20}" + "".join(f"{sum(r['kind'] == kind for r in mine):14}" for kind in KINDS)
                       + f"{sum(r['was_verified'] for r in mine):14}")
    causes = collections.Counter(r["root_cause"].strip().lower() for r in rows if r["kind"] != "original_bug")
    out += ["root causes: " + ", ".join(f"{cause} ({n})" for cause, n in causes.most_common(12))] if causes else []
    escaped = [r for r in rows if r["kind"] == "src_bug" and r["was_verified"]]
    out += [f"verified code that was wrong: {r['lane']} {r['rva']} by {r['channel']}: {r['note']}" for r in escaped]
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--ledger", help="another file than the main checkout's local/defect-ledger.jsonl")
    ap.add_argument("--check", action="store_true", help="check every line")
    sub = ap.add_subparsers(dest="cmd")
    a = sub.add_parser("add", help="append a finding")
    for name in ("lane", "rva", "root-cause", "note"):
        a.add_argument(f"--{name}", required=True)
    a.add_argument("--kind", required=True, choices=KINDS)
    a.add_argument("--channel", required=True, choices=CHANNELS)
    a.add_argument("--was-verified", required=True, choices=("yes", "no"))
    a.add_argument("--commit", default="")
    a.add_argument("--mutants", help="mutant ids, comma-separated")
    a.add_argument("--corrects", type=int, metavar="N", help="the number of the line this one replaces")
    s = sub.add_parser("summary", help="findings by kind and channel")
    s.add_argument("--lane")
    s.add_argument("--since", help="recorded on or after this day (YYYY-MM-DD)")
    args = ap.parse_args(argv)
    if bool(args.cmd) == args.check:
        ap.error("give one of add, summary and --check")
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="replace")
    path = Path(args.ledger) if args.ledger else default_path()
    if args.cmd == "add":
        row = {"lane": args.lane, "rva": args.rva.lower(), "kind": args.kind, "channel": args.channel,
               "was_verified": args.was_verified == "yes", "root_cause": args.root_cause, "commit": args.commit.lower(),
               "note": args.note, "time": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")}
        if args.mutants:
            row["mutants"] = [i.strip() for i in args.mutants.split(",") if i.strip()]
        if args.corrects is not None:
            row["corrects"] = args.corrects
        try:
            print(f"line {add(path, row)} -> {path}")
        except ValueError as exc:
            print(f"defect_ledger: not added: {exc}", file=sys.stderr)
            return 1
        return 0
    entries = read(path)
    wrong = [(number, found) for number, _, found in entries if found]
    for number, found in wrong:
        print(f"{path}:{number}: {'; '.join(found)}", file=sys.stdout if args.check else sys.stderr)
    if args.check:
        print(f"{len(entries)} line(s), {len(wrong)} wrong")
        return 1 if wrong else 0
    rows = [(number, row) for number, row in standing(entries)
            if (not args.lane or row["lane"] == args.lane) and (not args.since or row.get("time", "") >= args.since)]
    print("\n".join(summary(rows)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
