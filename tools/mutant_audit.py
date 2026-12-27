#!/usr/bin/env python3
"""The durable record of the mutants behind each merge. The stamps they are kept in (build/.mutate-stamp.json,
tools/evidence.py) go with their worktree; tools/mergelane.sh appends one line per merge to local/mutant-audit.jsonl here.

  mutant_audit.py digest [--manifest M] [--filter F]
        The lines `manifest-sha <SHA-1 of M's bytes, or none>` and `filter-sha <digest of the filter in effect>` of a
        verification: prep records them, and `run` reuses its result only for the same ones (a path alone says nothing
        about what is in the file). An empty filter is `auto`; the order and blanks of a comma list don't matter. A
        mutant's own "filter" is in the manifest.
  mutant_audit.py append --out F --merge SHA --branch B [--manifest M] [--filter F] [--ran-in W] [--lane W]
                         [--verified-by prep|verify|deferred] [--rc N]
        Appends a merge's line: "merge", "branch", "time", "verified_by", "rc" (0: passed), "coordinator" (the coordinator's
        mutants: "manifest", "manifest_sha1", "filter", "counts", "mutants", read from the stamp of the worktree W that ran
        them; null without a manifest) and "lane" (the evidence the lane's own worktree holds: "manifests", "counts",
        "mutants", "dispositions": the mutants set aside, with "disposition" and "reason"; null without a stamp). A mutant: "id", "file", "name", "edits"
        ([old, new] each, cut to 200 characters), "filter", "outcome", "killed_by", and what its record says of EXTRA_KEYS
        (its operator, body, cost, timeout control, ...). "lane" also has "screen" when generated mutants were labelled
        (tools/mutgen.py screen_labels): the "seed" and per labelled mutant its labels, its cost and "history", the
        outcome of every run of it, oldest first: one that survived before a test was fixed stays visible. "lane" also has
        "time", the machine time all its mutation runs took: "total_s" (every run's build_s + test_s of every mutant,
        repeats, crosschecks and mutants since dropped included), "generated_s" and "hand_s" of it, "mutants" and "runs"
        (how many results that is); and a mutant with several results has "runs" and "spent_s", the same sum for it alone.

  mutant_audit.py screen-report [--audit F] [--ledger F] [--lanes N]
        (The screen was stopped on 2026-12-25 without a decision by it: tools/mutgen.py now picks a light list itself. The report
        stays for the lanes already recorded.) What each sampling policy would have kept of the test gaps the lanes' mutants found, and the machine time it would
        have saved, over the first N (20) lanes with a "screen". Nothing was left out of any run: this is arithmetic on the
        labels. A gap is a labelled mutant that survived a run and was not judged equivalent. Gaps are grouped into
        classes by the rows of tools/defect_ledger.py that list them ("mutants"); one no row lists is its body's and
        operator's own class and counted as unadjudicated. Then, over every lane with a "time", what its mutation runs took.

  mutant_audit.py sweep --out F --manifest M --ran-in W [--since EPOCH] [--minimum N]
        Appends the coordinator's run of M as the stamp of the worktree W has it: "files", "filters", "forced", "invalid",
        "killed", "manifest_sha1", "mutants", "survived", "time", "total" (SWEEP_KEYS), nothing cut. mergelane.sh does so
        after every run of coordinator mutants, a failed one too. Exit 1, nothing written, when W's stamp has no run of M
        as it is now that ended at EPOCH or later (a run that stopped early leaves none). Exit 3, the run recorded, when crashes
        or timeouts leave fewer than N mutants killed by a failed comparison: they say that a mutant did something, not that
        a test checks the result. N: --minimum, else the highest tier of docs/orchestrator.md (4, 6, 10) the list reaches,
        else every mutant of a shorter list.

A merge never fails for its line of `append`: what can't be read is said on stderr and left out of the line ("missing"), exit 0."""
import argparse
import datetime
import hashlib
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import evidence  # noqa: E402

EDIT_MAX = 200
EXTRA_KEYS = ("display", "operator", "subtype", "operands", "body", "screen_labels", "mode", "form", "build_s", "test_s", "discovery",
              "crosscheck", "timeout_cap_s", "timeout_clean_s", "timeout_control_s", "timeout_control_ok",
              "shadow_short_verdict", "shadow_how", "full_verdict", "shadow_overhead_s", "timeout_retries", "hang")
COORDINATOR_TIERS = (4, 6, 10)  # docs/orchestrator.md, "Targeted coordinator mutants"
SCREEN_LANES, SCREEN_CLASSES = 20, 50  # what a decision on a sampling policy needs (notes/decisions.md, 2026-12-24)
SCREEN_RECALL, SCREEN_SAVING = 0.95, 0.10
GENERATED = re.compile(r"\bgen-[\w-]+-L\d+")  # the names tools/mutgen.py gives
SWEEP_KEYS = ("files", "filters", "forced", "invalid", "killed", "manifest_sha1", "mutants", "survived", "time", "total")


def manifest_digest(path):
    """The SHA-1 mutate.py records for a run of this one list; "none" without a list."""
    return hashlib.sha1(Path(path).read_bytes()).hexdigest() if path else "none"


def effective_filter(text):
    parts = sorted({p.strip() for p in (text or "").split(",")} - {""})
    return ",".join(parts) or "auto"


def filter_digest(text):
    return hashlib.sha1(effective_filter(text).encode("utf-8")).hexdigest()


def compact(record):
    """What the ledger keeps of a stamp's mutant record."""
    cut = lambda s: s if len(s) <= EDIT_MAX else s[:EDIT_MAX] + "..."  # noqa: E731
    return {"id": record.get("id"), "file": record.get("file"), "name": record.get("name"),
            "edits": [[cut(old), cut(new)] for old, new in record.get("edits") or []],
            "filter": record.get("filter"), "outcome": record.get("outcome"), "killed_by": record.get("killed_by"),
            **{key: record[key] for key in EXTRA_KEYS if record.get(key) is not None}}


def counts(records):
    return {k: n for k, n in evidence.outcome_counts(records).items() if n}


def coordinator(root, manifest, filt):
    """The newest run of `manifest` as it is now in the stamp at `root`; raises ValueError when there is none."""
    digest = manifest_digest(manifest)
    runs = [r for r in (evidence.load(root) or {}).get("runs", [])
            if r.get("manifest_sha1") == digest and not r.get("partial")]  # an interrupted one says too little
    out = {"manifest": Path(manifest).as_posix(), "manifest_sha1": digest, "filter": effective_filter(filt)}
    if not runs:
        raise ValueError(f"no run of {manifest} ({digest[:12]}) in the stamp of {root}", out)
    mutants = runs[-1].get("mutants") or []
    return {**out, "counts": counts(mutants), "mutants": [compact(r) for r in mutants]}


def sweep(root, manifest, since=0):
    """The newest run of `manifest` as it is now in the stamp at `root`, whole; ValueError when none ended since `since`."""
    digest = manifest_digest(manifest)
    runs = [r for r in (evidence.load(root) or {}).get("runs", [])
            if r.get("manifest_sha1") == digest and not r.get("partial")]
    ended = lambda r: datetime.datetime.strptime(r["time"], "%Y-%m-%dT%H:%M:%S%z").timestamp()  # noqa: E731
    if not runs or ended(runs[-1]) < since:
        raise ValueError(f"no run of {manifest} ({digest[:12]}) in the stamp of {root}" + (" since this one began" if runs else ""))
    return {key: runs[-1].get(key) for key in SWEEP_KEYS}


def minimum_kills(total):
    """How many ordinary kills a coordinator's list of `total` mutants needs."""
    return max((n for n in COORDINATOR_TIERS if n <= total), default=total)


def too_few_ordinary(mutants, minimum=None):
    """Why a coordinator's run doesn't count though its mutants were killed, or None. Survivors and unbuilt mutants stop a
    merge by themselves, so without `minimum` only a run with crash or timeout kills is judged."""
    ordinary = evidence.ordinary_kills(mutants)
    needed = minimum_kills(len(mutants)) if minimum is None else minimum
    other = sum(evidence.kill_class(r) in evidence.KILL_CLASSES for r in mutants) - ordinary
    if ordinary >= needed or (minimum is None and not other):
        return None
    return (f"{ordinary} of {len(mutants)} mutants killed by a failed comparison, {needed} needed ({other} only crashed or "
            "timed out)")


def write_line(path, row):
    with open(path, "a", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(row, ensure_ascii=False, separators=(",", ":")) + "\n")


def run_seconds(record):
    """The machine time of one result: its build and its test runs, those of its crosscheck included."""
    return sum(float(part.get(key) or 0) for part in (record, record.get("crosscheck") or {}) for key in ("build_s", "test_s"))


def spent(data):
    """{(file, id): {"generated", "runs", "spent_s"}} of every mutant a stamp's runs have results of, summed over all of them."""
    out = {}
    for run in data.get("runs", []):
        for r in run.get("mutants") or []:
            generated = bool(GENERATED.search(r.get("label") or r.get("name") or ""))
            cur = out.setdefault((r.get("file"), r.get("id")), {"generated": False, "runs": 0, "spent_s": 0.0})
            cur["generated"] |= generated
            cur["runs"] += 1
            cur["spent_s"] += run_seconds(r)
    return out


def lane_time(costs):
    """The "time" of a lane from spent(); None when nothing ran."""
    if not costs:
        return None
    total = lambda generated: round(sum(c["spent_s"] for c in costs.values() if c["generated"] == generated), 1)  # noqa: E731
    return {"total_s": round(sum(c["spent_s"] for c in costs.values()), 1), "generated_s": total(True), "hand_s": total(False),
            "mutants": len(costs), "runs": sum(c["runs"] for c in costs.values())}


def screen(data):
    """The labelled mutants of a lane's stamp for screen-report, None without any: [{"file", "id", "operator", "body",
    "screen_labels", "history", "mode", "build_s", "test_s", "disposition"}] under "mutants", with the "seed" and
    "unlabelled_s" (total build_s + test_s spent on non-labelled/hand-written mutants across all runs)."""
    kept = data.get("screen") or {}
    labels = kept.get("labels")
    if not labels:
        return None
    history, cost = {}, {}
    unlabelled_s = 0.0
    for run in data.get("runs", []):
        for r in run.get("mutants") or []:
            key = f"{r.get('file')} {r.get('id')}"
            b_s = float(r["build_s"]) if r.get("build_s") is not None else 0.0
            t_s = float(r["test_s"]) if r.get("test_s") is not None else 0.0
            if key not in labels:
                unlabelled_s += b_s + t_s
                continue
            history.setdefault(key, []).append(evidence.kill_class(r))
            cur = cost.setdefault(key, {})
            if r.get("mode") is not None:
                cur["mode"] = r["mode"]
            if r.get("build_s") is not None:
                cur["build_s"] = round(cur.get("build_s", 0.0) + b_s, 3)
            if r.get("test_s") is not None:
                cur["test_s"] = round(cur.get("test_s", 0.0) + t_s, 3)
    dispositions = {f"{r['file']} {r['id']}": r.get("disposition") for r in data.get("reconciled") or []}
    out = {"seed": kept.get("seed"), "mutants": [
        {"file": key.rsplit(" ", 1)[0], "id": key.rsplit(" ", 1)[1], **label, "history": history.get(key, []), **cost.get(key, {}),
         **({"disposition": dispositions[key]} if dispositions.get(key) else {})} for key, label in labels.items()]}
    if unlabelled_s:
        out["unlabelled_s"] = round(unlabelled_s, 3)
    return out


def lane(root):
    """The lane's own evidence: the latest result of each mutant it stands on, and what it reconciled."""
    data = evidence.load(root)
    if not data:
        return None
    records = [e["record"] for e in evidence.expected(data).values() if e["record"]] if evidence.enforced(data) else []
    plans = data.get("plans") or []
    latest = {(r.get("file"), r.get("id")): r for source in [*plans, *data.get("runs", [])] for r in source.get("mutants") or []}
    labelled, costs = screen(data), spent(data)
    time = lane_time(costs)

    def with_cost(r):
        cost = costs.get((r.get("file"), r.get("id"))) or {"runs": 0}
        return {**compact(r), **({"runs": cost["runs"], "spent_s": round(cost["spent_s"], 1)} if cost["runs"] > 1 else {})}

    return {**({"screen": labelled} if labelled else {}), **({"time": time} if time else {}),
            "manifests": plans[-1].get("manifests") if plans else None,
            "manifest_sha1": plans[-1].get("manifest_sha1") if plans else None,
            "counts": counts(records), "mutants": [with_cost(r) for r in records],
            "dispositions": [{**compact(latest.get((r["file"], r["id"])) or r),
                              **{k: r.get(k) for k in ("name", "disposition", "reason", "time")}}
                             for r in evidence.reconciled(data)]}


def line_for(args):
    row = {"merge": args.merge, "branch": args.branch,
           "time": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
           "verified_by": args.verified_by, "rc": args.rc, "coordinator": None, "lane": None}
    missing = []
    if args.manifest:
        try:
            row["coordinator"] = coordinator(args.ran_in, args.manifest, args.filter)
        except Exception as exc:  # noqa: BLE001  a half-written or foreign stamp: the merge stands
            missing.append(f"coordinator: {exc.args[0] if exc.args else exc}")
            row["coordinator"] = exc.args[1] if len(exc.args) > 1 and isinstance(exc.args[1], dict) else {
                "manifest": args.manifest, "filter": effective_filter(args.filter)}
    if args.lane:
        try:
            row["lane"] = lane(args.lane)
        except Exception as exc:  # noqa: BLE001
            missing.append(f"lane: {exc}")
    if missing:
        row["missing"] = missing
    return row


NO_GAP = ("equivalent", "ub_only", "unbuildable")  # dispositions that say no test could have killed it


def read_rows(path):
    if not path or not Path(path).is_file():
        return []
    return [json.loads(line) for line in Path(path).read_text(encoding="utf-8").splitlines() if line.strip()]


def screen_lanes(rows, limit=None):
    """The merges' "screen" sections, the latest line of each branch, in the order first merged: [(branch, mutants run)]."""
    lanes = {}
    for row in rows:
        labelled = ((row.get("lane") or {}).get("screen") or {}).get("mutants")
        if labelled:
            lanes[row.get("branch")] = [m for m in labelled if m.get("history")]
    return [(branch, ms) for branch, ms in lanes.items() if ms][:limit]


def gap_classes(lanes, ledger):
    """({(branch, file, id): class}, how many classes a ledger row names) of the gap mutants."""
    named = {mid: f"ledger row {n}" for n, row in enumerate(ledger, 1) for mid in row.get("mutants") or []}
    out = {}
    for branch, mutants in lanes:
        for m in mutants:
            if "survived" in m["history"] and m.get("disposition") not in NO_GAP:
                body = m.get("body") or {}
                out[(branch, m["file"], m["id"])] = named.get(m["id"]) or (branch, m["file"], body.get("qual"),
                                                                           body.get("overload", 0), m["operator"])
    return out, len({c for c in out.values() if isinstance(c, str)})


def screen_unlabelled_by_branch(rows):
    """Latest unlabelled_s (hand-written/non-labelled mutant seconds) per branch."""
    out = {}
    for row in rows:
        scr = (row.get("lane") or {}).get("screen") or {}
        if scr.get("mutants"):
            out[row.get("branch")] = float(scr.get("unlabelled_s") or 0.0)
    return out


def policy_result(lanes, classes, policy, extra_total=0.0):
    """What `policy` keeps and saves over `lanes`. An expanding policy runs all of a body's mutants once one of its first
    round isn't killed by a failed comparison, for one more shared build in that lane."""
    kept, total, saved, extra, equivalents = set(), float(extra_total), 0.0, 0.0, 0
    for branch, mutants in lanes:
        bodies, expanded = {}, False
        for m in mutants:
            body = m.get("body") or {}
            bodies.setdefault((m["file"], body.get("qual"), body.get("overload", 0)), []).append(m)
        for ms in bodies.values():
            first = [m for m in ms if m["screen_labels"].get(policy)]
            grows = "expand" in policy and len(first) < len(ms) and any(m["history"][0] != evidence.ORDINARY_KILL for m in first)
            expanded |= grows
            for m in ms:
                # A mutant left out of a shared build saves its test time only: the build is still made for the others.
                cost = m.get("test_s", 0) + (0 if m.get("mode") == "schemata" else m.get("build_s", 0))
                total += m.get("test_s", 0) + m.get("build_s", 0)
                if grows or m in first:
                    kept.add((branch, m["file"], m["id"]))
                else:
                    saved += cost
                    equivalents += m.get("disposition") in ("equivalent", "ub_only")
        if expanded:
            extra += sum(m.get("build_s", 0) for m in mutants if m.get("mode") == "schemata")
    wanted = {key: c for key, c in classes.items() if key[0] in {b for b, _ in lanes}}
    found = {c for key, c in wanted.items() if key in kept}
    every = set(wanted.values())
    return {"rows": (sum(key in kept for key in wanted), len(wanted)), "classes": (len(found), len(every)),
            "missed": sorted(map(str, every - found)), "gross_s": saved, "net_s": saved - extra, "total_s": total,
            "equivalents": equivalents, "run": len(kept), "mutants": sum(len(ms) for _, ms in lanes)}


def time_report(rows):
    """What the mutation runs of the lanes that recorded their "time" took: one line, none without such a lane."""
    lanes = {row.get("branch"): row["lane"]["time"] for row in rows if (row.get("lane") or {}).get("time")}  # its latest merge
    if not lanes:
        return []
    total = lambda key: sum(t.get(key) or 0 for t in lanes.values())  # noqa: E731
    return [f"mutation time of {len(lanes)} lane(s): {total('total_s'):.0f}s ({total('generated_s'):.0f}s generated, "
            f"{total('hand_s'):.0f}s hand-written) for {total('mutants')} mutants, {total('runs')} results"]


def screen_report(rows, ledger, limit=SCREEN_LANES):
    """The lines of screen-report."""
    import mutgen
    lanes = screen_lanes(rows, limit)
    unlabelled = screen_unlabelled_by_branch(rows)
    extra_total = sum(unlabelled.get(b, 0.0) for b, _ in lanes)
    classes, adjudicated = gap_classes(lanes, ledger)
    distinct = len(set(classes.values()))
    out = [f"label-only screen: {len(lanes)} of {limit} lanes, {sum(len(ms) for _, ms in lanes)} labelled mutants run, "
           f"{len(classes)} gap mutant(s) in {distinct} class(es) ({adjudicated} from the defect ledger, "
           f"{distinct - adjudicated} unadjudicated)"]
    share = lambda part: part[0] / part[1] if part[1] else 1.0  # noqa: E731
    for policy in mutgen.SCREEN_POLICIES if lanes else ():
        r = policy_result(lanes, classes, policy, extra_total=extra_total)
        saving = r["net_s"] / r["total_s"] if r["total_s"] else 0.0
        out.append(f"{policy}: runs {r['run']} of {r['mutants']}; gap classes kept {r['classes'][0]}/{r['classes'][1]} "
                   f"({share(r['classes']):.0%}), gap mutants {r['rows'][0]}/{r['rows'][1]} ({share(r['rows']):.0%}); saves "
                   f"{r['net_s']:.0f}s net of {r['total_s']:.0f}s ({saving:.0%}; {r['gross_s']:.0f}s before the extra builds), "
                   f"{r['equivalents']} equivalent(s) not judged")
        if len(lanes) > 1:
            without = [share(policy_result(lanes[:i] + lanes[i + 1:], classes, policy)["classes"]) for i in range(len(lanes))]
            out.append(f"  without any one lane: {min(without):.0%} to {max(without):.0%} of the classes")
        out += [f"  missed: {name}" for name in r["missed"]]
        met = share(r["classes"]) >= SCREEN_RECALL and saving >= SCREEN_SAVING
        out.append(f"  bar ({SCREEN_RECALL:.0%} of the classes, {SCREEN_SAVING:.0%} net saving): {'met' if met else 'not met'} so far")
    enough = len(lanes) >= SCREEN_LANES and adjudicated >= SCREEN_CLASSES
    out.append(("enough data for a decision, which is the user's" if enough else
                f"not enough for a decision yet ({SCREEN_LANES} lanes and about {SCREEN_CLASSES} adjudicated classes)")
               + "; missed source bugs and severe gaps veto a policy whatever its share. Every mutant keeps running.")
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name in ("digest", "append"):
        p = sub.add_parser(name)
        p.add_argument("--manifest", default="")
        p.add_argument("--filter", default="")
    p.add_argument("--out", required=True)
    p.add_argument("--merge", required=True)
    p.add_argument("--branch", required=True)
    p.add_argument("--ran-in", default="", help="the worktree whose stamp has the coordinator's run")
    p.add_argument("--lane", default="", help="the lane's worktree")
    p.add_argument("--verified-by", default="verify", choices=("prep", "verify", "deferred"))
    p.add_argument("--rc", type=int, default=0)
    s = sub.add_parser("sweep")
    s.add_argument("--out", required=True)
    s.add_argument("--manifest", required=True)
    s.add_argument("--ran-in", required=True)
    s.add_argument("--since", type=int, default=0, help="when the run began, in seconds since the epoch")
    s.add_argument("--minimum", type=int, help="ordinary kills needed (default: by the list's length)")
    s = sub.add_parser("screen-report")
    s.add_argument("--audit", help="default: the main checkout's local/mutant-audit.jsonl")
    s.add_argument("--ledger", help="default: the main checkout's local/defect-ledger.jsonl")
    s.add_argument("--lanes", type=int, default=SCREEN_LANES)
    args = ap.parse_args(argv)
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(newline="\n", errors="replace")  # mergelane.sh compares the lines: no \r
    if args.cmd == "digest":
        try:
            digest = manifest_digest(args.manifest)
        except OSError as exc:  # never equal to a recorded one
            digest = "unreadable"
            print(f"mutant_audit: {exc}", file=sys.stderr)
        print(f"manifest-sha {digest}\nfilter-sha {filter_digest(args.filter)}")
        return 0
    if args.cmd == "screen-report":
        import tsdb
        local = tsdb.main_root() / "local"
        try:
            rows = read_rows(args.audit or local / "mutant-audit.jsonl")
            ledger = read_rows(args.ledger or local / "defect-ledger.jsonl")
        except (OSError, ValueError) as exc:
            print(f"mutant_audit: {exc}", file=sys.stderr)
            return 1
        print("\n".join(screen_report(rows, ledger, args.lanes) + time_report(rows)))
        return 0
    if args.cmd == "sweep":
        try:
            row = sweep(args.ran_in, args.manifest, args.since)
            write_line(args.out, row)
        except (OSError, ValueError, KeyError) as exc:
            print(f"mutant_audit: not recorded: {exc}", file=sys.stderr)
            return 1
        print(f"mutant audit: {', '.join(f'{n} {k}' for k, n in counts(row['mutants'] or []).items()) or 'none'} -> {args.out}")
        why = too_few_ordinary(row["mutants"] or [], args.minimum)
        if why:
            print(f"mutant_audit: {why}", file=sys.stderr)
            return 3
        return 0
    row = line_for(args)
    try:
        write_line(args.out, row)
    except OSError as exc:
        print(f"mutant_audit: not recorded: {exc}", file=sys.stderr)
        return 0
    for what in row.get("missing", []):
        print(f"mutant_audit: {what}", file=sys.stderr)
    part = lambda d: ", ".join(f"{n} {k}" for k, n in (d or {}).get("counts", {}).items()) or "none"  # noqa: E731
    took = (row["lane"] or {}).get("time")
    print(f"mutant audit: coordinator {part(row['coordinator'])}; lane {part(row['lane'])}, "
          f"{len((row['lane'] or {}).get('dispositions', []))} disposition(s)"
          + (f", {took['total_s']:.0f}s of mutation runs" if took else "") + f" -> {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
