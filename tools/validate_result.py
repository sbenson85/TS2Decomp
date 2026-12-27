#!/usr/bin/env python3
"""tools/validate.sh's decision and its bounded snapshot keep, apart from the script so they can be tested with no game.

    tools/py -I tools/validate_result.py decide FACTS [LOTCHECK_OUTPUT]    # prints the RESULT line; exit 0 / 2 / 1
    tools/py -I tools/validate_result.py keep RUN SNAPSHOT                 # a run that wasn't a clean PASS
    tools/py -I tools/validate_result.py queue local/unvalidated.txt       # the 4-field contract; exit 1 names bad rows
    tools/py -I tools/validate_result.py patterns PATTERNS [--tables DIR]  # one hook pattern a line; exit 1 when malformed
    tools/py -I tools/validate_result.py hooks PATTERNS LOG [--facts F]    # each pattern against the log's installed hooks
    tools/py -I tools/validate_result.py execution LOG... [--facts F]      # how many installed hooks ran; [--unexecuted]

PATTERNS is a list separated by spaces; `nothing` and `-` ask for no hook. The top-level `|` alternatives of a pattern are
patterns of their own. Every one must match the name of a hook the services run installed ("hook NAME installed at rva"):
a list joined into one regex passed when any lane's hook was there, and an empty alternative (a queue row with two
fields) matched every line of the log.

`execution` reads the host's own counters: every installed hook's calls are counted, and the log's last "calls: NAME=n ..."
line (src/hook/hooks.cpp, LogHookCountsIfChanged) has them all. A hook counts as executed when it ran in any of the logs. The
report is for reading only (user decision of 2026-12-23): it always exits 0, and `decide` never looks at its facts
(hooks_installed, hooks_executed, ctor_hooks_installed, ctor_hooks_executed). An unexecuted hook is no failure: the scenarios
don't visit everything, and our COM directors call the factories src/rz/COMDirectorData.cpp names without their hooks.

FACTS is the run's facts.txt, one key=value a line, the last value of a key winning. A missing fact counts against the
run: a step that left no exit code did not pass. What the results mean, and that QUALIFIED never authorises a merge by
itself: docs/orchestrator.md, "Validation results". How a lotcheck outcome maps to a result: docs/save-diff.md's outcome
table. Rerun `decide` on any run's folder to see how its result was reached. Tests: tools/tests/test_validate_result.py.
"""
import argparse
import json
import re
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import snapstore  # noqa: E402

PASS, QUALIFIED, FAIL = 0, 2, 1                 # validate.sh's exit codes
ACCEPTED = {0: "MATCH", 2: "MATCH-OPEN"}        # lotcheck exits (docs/save-diff.md): anything else is listed or fails
QUALIFYING = {3: "UNSEEN", 5: "DIAGNOSTIC"}
KEEP_SNAPSHOTS = 3                              # newest not-clean runs with a snapshot; a folder with a KEEP file is apart
MIN_FREE_GB = 5                                 # as smoke.py: below this nothing is kept


def read_facts(path):
    facts = {}
    for line in Path(path).read_text(encoding="utf-8", errors="replace").splitlines():
        key, sep, value = line.partition("=")
        if sep:
            facts[key] = value
    return facts


def rc(facts, key):
    """The fact as an int, None when it is missing or not a number."""
    try:
        return int(facts[key])
    except (KeyError, ValueError):
        return None


NO_HOOK = ("nothing", "-")                      # a hook-grep that asks for no hook
QUEUE_FIELDS = "<epoch> <branch> <merge sha> <hook-grep>"
INSTALLED = re.compile(r"\bhook (\S+) installed at rva 0x[0-9a-fA-F]+")  # src/hook/hooks.cpp
INSTALLED_AT = re.compile(rb"\bhook (\S+) installed at rva (0x[0-9a-fA-F]+)")
CALLS = re.compile(rb"^\S+ calls: ")            # the counter line: every installed hook, in the installed lines' order
# A constructor or factory by its hook's name: one `_` or `::` part of it says so (cFoo_Create, cRZString_Construct_Char,
# cBar_ctor). A class called a factory (cHitResourceFactory_Read) isn't one.
MAKES = re.compile(r"(?:_|::|^)(?:Create(?:Instance)?|[Cc]tor|Constructor|Construct(?:Copy|Default|Empty|From\w*?)?|Factory)"
                   r"\d*(?=_|::|$)")
WIRED_ROW = re.compile(r"^\s*\{(?:kAddCls\w*, )?0x[0-9a-f]+, (0x[0-9a-f]+), OURS\(", re.M)  # tools/gen_com_factories.py
COM_ROWS = Path(__file__).resolve().parent.parent / "src/rz/COMDirectorData.cpp"
TABLE_NAME = re.compile(r'\{"([^"\n]+)"')       # a hook table row's first string (mergelane.sh's `run` check)


def alternatives(pattern):
    """The top-level `|` alternatives of a regex: `a|(b|c)|d` -> a, (b|c), d."""
    out, depth, in_set, at, i = [], 0, False, 0, 0
    while i < len(pattern):
        c = pattern[i]
        if c == "\\":
            i += 1
        elif in_set:
            in_set = c != "]"
        elif c == "[":
            in_set = True
        elif c in "()":
            depth += 1 if c == "(" else -1
        elif c == "|" and depth == 0:
            out.append(pattern[at:i])
            at = i + 1
        i += 1
    return out + [pattern[at:]]


def hook_patterns(text):
    """The distinct patterns of a list, those that ask for no hook left out. ValueError for one that proves nothing: empty,
    not a regex, or matching any name."""
    if not text.strip():
        raise ValueError("empty hook pattern (`nothing` or `-` for none)")
    out = []
    for word in text.split():
        if word in NO_HOOK:
            continue
        for part in alternatives(word):
            if not part:
                raise ValueError(f"hook pattern {word!r} has an empty alternative, which matches every line")
            try:
                rx = re.compile(part)
            except re.error as ex:
                raise ValueError(f"hook pattern {part!r} is not a regex: {ex}") from None
            probes = ("zz_no_such_hook_0", "qq_other_probe_1", "xx_vwy_mfg_9")
            if rx.search("") is not None or rx.search("@#!") is not None or all(rx.search(p) is not None for p in probes):
                raise ValueError(f"hook pattern {part!r} matches every hook name")
            if part not in out:
                out.append(part)
    return out


def queue_problems(data):
    """One line per row of local/unvalidated.txt (its bytes) that breaks the 4-field contract."""
    out = []
    for n, raw in enumerate(data.split(b"\n")[:-1] if data.endswith(b"\n") else data.split(b"\n") if data else [], 1):
        row = raw.decode("utf-8", errors="replace")
        fields = row.split()
        if "\r" in row:
            why = "CR line ending (write the file with LF)"
        elif len(fields) != 4:
            why = f"{len(fields)} field(s), not 4"
        elif not re.fullmatch(r"\d+", fields[0]):
            why = f"epoch {fields[0]!r} is not a number"
        elif not re.fullmatch(r"[0-9a-fA-F]{7,40}", fields[2]):
            why = f"merge sha {fields[2]!r} is not a commit hash"
        else:
            try:
                hook_patterns(fields[3])
                continue
            except ValueError as ex:
                why = str(ex)
        out.append(f"row {n}: {why}: {row.strip()!r}")
    return out


def count_hooks(patterns, names):
    """{pattern: how many of the hook names it matches}."""
    return {p: sum(1 for name in names if re.search(p, name)) for p in patterns}


def table_names(folder):
    """Every hook name written in the tables under `folder`."""
    return {name for path in Path(folder).rglob("*") if path.suffix in (".cpp", ".h", ".inl")
            for name in TABLE_NAME.findall(path.read_text(encoding="utf-8", errors="replace"))}


def hook_fails(facts):
    """The failures of the hook patterns: each needs a hook of its own."""
    text = facts.get("hook_pat", "")
    try:
        patterns = hook_patterns(text)
    except ValueError as ex:
        return [str(ex)]
    if "hook_counts" in facts:
        try:
            counts = json.loads(facts["hook_counts"])
            return [f"hook pattern '{p}' not seen" for p in patterns if not int(counts.get(p, 0)) > 0]
        except (ValueError, TypeError, AttributeError):
            return ["hook counts unreadable"]
    if len(patterns) > 1:  # a run from before the counts: one total can't say which was seen
        return [f"no count per hook pattern for '{text}'"]
    return [f"hook pattern '{p}' not seen" for p in patterns if (rc(facts, "hooks") or 0) <= 0]


def lot_detail(text):
    """(state and match kind, fixture, reason) from lotcheck's report, each "" when the report doesn't say."""
    kind = fixture = why = ""
    for line in text.splitlines():
        m = re.match(r"(\S+): (MATCH-OPEN|MATCH|UNSEEN|UNEXPECTED|NO-FIXTURE)\b", line)
        if m:
            kind = m[1] + " " + m[2]
            f = re.search(r"\(fixture (.+?)(;.*)?\)$", line)
            fixture = f[1] if f else fixture
        f = re.match(r"closest fixture (.+) \(\d+ differences\)", line)
        fixture = f[1] if f else fixture
        if line.startswith("diagnostic only: "):
            why = line[len("diagnostic only: "):]
    varying = re.findall(r"^  vary  (.+?)(?: changed)?:", text, re.M)
    if not why and varying:
        why = (f"{len(varying)} difference{'s' if len(varying) != 1 else ''} only where reference runs differ among"
               f" themselves ({varying[0]}{', ...' if len(varying) > 1 else ''})")
    return kind, fixture, why


def lot_reasons(facts, lot_text):
    """(failures, qualifications) of the lot save step and its check."""
    fails, quals = [], []
    code = rc(facts, "lotsave_rc")
    if code != 0:
        fails.append(f"lotsave rc={code}")
    if not facts.get("snapshot"):
        return fails + ["lotsave: no snapshot written by this run"], quals
    check = rc(facts, "lotcheck_rc")
    kind, fixture, why = lot_detail(lot_text)
    if check in QUALIFYING:
        quals.append(f"{QUALIFYING[check]} (lotcheck rc={check}{'; ' + kind if kind else ''}):"
                     f" fixture {fixture or 'not named'}: {why or 'no reason in the report'}")
    elif check not in ACCEPTED:
        last = (lot_text.strip().splitlines() or [""])[-1]
        fails.append(f"lotcheck rc={check}: {kind or last or 'no report'}")
    return fails, quals


def decide(facts, lot_text=""):
    """(exit code, the RESULT line). FAIL beats QUALIFIED; PASS needs every step clean and an accepted lot outcome."""
    fails = []
    if rc(facts, "deploy_rc") != 0:
        fails.append(f"deploy rc={rc(facts, 'deploy_rc')}")

    code, summary = rc(facts, "smoke_rc"), facts.get("smoke_summary", "")
    m = re.search(r": (\d+)/(\d+) passed", summary)
    if code != 0 or not m or m[1] != m[2] or m[2] == "0":
        fails.append(f"smoke rc={code}: {summary or 'no summary'}")

    code, line = rc(facts, "difftest_rc"), facts.get("difftest_line", "")
    if code != 0 or not re.search(r"\d+ run, 0 failed", line):
        fails.append(f"difftest rc={code}: {line or 'no run line'}")

    if not facts.get("services_log"):
        fails.append("services: no log written by this run")
    else:
        if not facts.get("services_line"):
            fails.append("services: no services line")
        if rc(facts, "traps") != 0:
            fails.append(f"traps {facts.get('traps')}")
        fails += hook_fails(facts)
    if rc(facts, "services_rc") != 0:
        fails.append(f"services scenario rc={rc(facts, 'services_rc')}")

    lot_fails, quals = lot_reasons(facts, lot_text)
    fails += lot_fails
    if "boot_nhood_rc" in facts and rc(facts, "boot_nhood_rc") != 0:
        fails.append(f"boot_nhood_unmapped rc={rc(facts, 'boot_nhood_rc')}")
    if "boot_lot_rc" in facts and rc(facts, "boot_lot_rc") != 0:
        fails.append(f"boot_lot_unmapped rc={rc(facts, 'boot_lot_rc')}")
    if fails:
        return FAIL, "RESULT FAIL: " + "; ".join(fails)
    if quals:
        return QUALIFIED, "RESULT QUALIFIED: " + "; ".join(quals)
    return PASS, "RESULT PASS"


def prune(root, limit=KEEP_SNAPSHOTS):
    """Deletes the snapshot of all but the newest `limit` run folders (named by stamp) that hold one; a folder holding a
    file named KEEP is neither pruned nor counted. The evidence files stay. Returns the folders pruned."""
    held = sorted((d for d in Path(root).iterdir() if (d / "snapshot").is_dir() and not (d / "KEEP").exists()),
                  key=lambda d: d.name, reverse=True)
    for old in held[limit:]:
        shutil.rmtree(old / "snapshot", ignore_errors=True)
    return held[limit:]


def keep(run, snapshot, store=None, limit=KEEP_SNAPSHOTS, min_free_gb=MIN_FREE_GB):
    """Holds a not-clean run's snapshot against scenario.ps1's pruning of local/saves: run/snapshot, links into the
    store (free while the original folder lives, its changed files after), with the log and manifest beside it so that
    lotcheck can reread it. Returns the line for the step log; never fails the run."""
    run, snapshot = Path(run), Path(snapshot)
    free = shutil.disk_usage(run).free / 2**30
    if free < min_free_gb:
        return f"snapshot not kept: {free:.1f} GB free, under {min_free_gb} ({snapshot} goes with its normal pruning)"
    stores = snapstore.Store(store)
    stores.snap(snapshot, run / "snapshot")
    for suffix in (".ts2host.log", ".run.json"):
        beside = snapshot.with_name(snapshot.name + suffix)
        if beside.exists():
            shutil.copy2(beside, run / ("snapshot" + suffix))
    pruned = prune(run.parent, limit)
    if pruned:
        stores.gc()
    return f"snapshot kept: {run / 'snapshot'} (newest {limit} kept, {len(pruned)} older pruned)"


def print_hooks(text, log, facts_path=None):
    """The step log's lines for the hook patterns, one each and the total; the counts go to the facts for decide()."""
    names = INSTALLED.findall(Path(log).read_text(encoding="utf-8", errors="replace"))
    try:
        counts = count_hooks(hook_patterns(text), names)
    except ValueError as ex:
        print(f"hook-pattern FAIL: {ex}")
        return 1
    for p, n in counts.items():
        print(f"hook-pattern {'PASS' if n else 'FAIL'} '{p}': {n} of {len(names)} installed hooks")
    total = sum(counts.values())
    print(f"hooks {total}")
    if facts_path:
        with open(facts_path, "a", encoding="utf-8", newline="\n") as out:
            out.write(f"hooks={total}\nhook_counts={json.dumps(counts)}\n")
    return 0 if all(counts.values()) else 1


def read_execution(path):
    """({rva: hook name}, {rva: calls} or None) of one host log. The counters are cumulative, so the last whole line has
    them all; None when the run ended before the first one. The logs are tens of MB: read as bytes, line by line."""
    installed, last = {}, None
    with open(path, "rb") as log:
        for line in log:
            if found := INSTALLED_AT.search(line):
                installed[int(found[2], 16)] = found[1].decode("utf-8", "replace")
            elif CALLS.match(line) and line.endswith(b"\n"):  # one cut off by the host's end has no newline
                last = line
    if last is None:
        return installed, None
    rvas = {}  # a few names are used by two hooks: the k-th count of a name is its k-th hook's
    for rva, name in installed.items():
        rvas.setdefault(name, []).append(rva)
    calls = {}
    for item in last.split(b" calls: ", 1)[1].split():
        name, _, count = item.decode("utf-8", "replace").rpartition("=")
        if rvas.get(name):
            calls[rvas[name].pop(0)] = int(count)
    return installed, calls


def wired_factories(path=COM_ROWS):
    """The RVAs of the COM factories our directors call as our own functions, past their hooks."""
    try:
        return {int(rva, 16) for rva in WIRED_ROW.findall(Path(path).read_text(encoding="utf-8", errors="replace"))}
    except OSError:
        return set()


def print_execution(logs, facts_path=None, unexecuted=False, wired=None):
    """Reports how many installed hooks ran in any of the logs, and of the constructors and factories among them. Nothing
    here is a verdict: always 0, whatever the logs hold."""
    installed, executed, read = {}, set(), 0
    for path in logs:
        try:
            names, calls = read_execution(path)
        except (OSError, ValueError) as ex:
            print(f"hook-execution note: {Path(path).name} not read ({type(ex).__name__}: {ex})")
            continue
        if calls is None:
            print(f"hook-execution note: {Path(path).name} has no calls: line")
            continue
        read += 1
        installed.update(names)
        # The counters are 32 bits and may wrap below zero: anything but 0 ran.
        executed |= {rva for rva, count in calls.items() if count}
    if not installed:
        print("hook-execution: unknown (no log with hook counters)")
        return 0
    makers = {rva for rva, name in installed.items() if MAKES.search(name)}
    idle = set(installed) - executed
    direct = idle & (wired_factories() if wired is None else wired)

    def share(part, whole):
        return f"{len(part)} of {len(whole)} ({100 * len(part) / len(whole):.1f}%)" if whole else "0 of 0"

    print(f"hook-execution: {share(executed, installed)} installed hooks ran in {read} log(s); constructors/factories "
          f"{share(executed & makers, makers)}; {len(direct)} of the idle ones are COM factories our directors call "
          "directly (information only)")
    if unexecuted:
        for rva in sorted(idle):
            print(f"  idle 0x{rva:x} {installed[rva]}{' (called directly)' if rva in direct else ''}")
    if facts_path:
        with open(facts_path, "a", encoding="utf-8", newline="\n") as out:
            out.write(f"hooks_installed={len(installed)}\nhooks_executed={len(executed)}\n"
                      f"ctor_hooks_installed={len(makers)}\nctor_hooks_executed={len(executed & makers)}\n")
    return 0


def main(argv=None):
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(newline="\n")  # bash reads this: no CR at the ends of lines
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="action", required=True)
    d = sub.add_parser("decide")
    d.add_argument("facts")
    d.add_argument("lotcheck", nargs="?", help="lotcheck's full output, for the reason")
    k = sub.add_parser("keep")
    k.add_argument("run")
    k.add_argument("snapshot")
    q = sub.add_parser("queue")
    q.add_argument("file")
    p = sub.add_parser("patterns")
    p.add_argument("patterns")
    p.add_argument("--tables", help="also fail on a pattern that names no hook in the tables under this folder")
    h = sub.add_parser("hooks")
    h.add_argument("patterns")
    h.add_argument("log")
    h.add_argument("--facts", help="append hooks= and hook_counts= here")
    e = sub.add_parser("execution")
    e.add_argument("logs", nargs="*", help="host logs (*.host.log, *.ts2host.log)")
    e.add_argument("--facts", help="append the four counts here")
    e.add_argument("--unexecuted", action="store_true", help="list the hooks that never ran")
    a = ap.parse_args(argv)
    if a.action == "keep":
        print(keep(a.run, a.snapshot))
        return 0
    if a.action == "queue":
        problems = queue_problems(Path(a.file).read_bytes())
        for line in problems:
            print(f"{a.file} {line}")
        if problems:
            print(f"every row needs {QUEUE_FIELDS}, `nothing` for no hook")
        return 1 if problems else 0
    if a.action == "patterns":
        try:
            patterns = hook_patterns(a.patterns)
        except ValueError as ex:
            print(ex)
            return 1
        counts = count_hooks(patterns, table_names(a.tables)) if a.tables else {}
        missing = [p for p, n in counts.items() if not n]
        if missing:
            print(f"hook pattern(s) naming no hook in {a.tables}: {' '.join(missing)}")
            return 1
        for p in patterns:
            print(p)
        return 0
    if a.action == "hooks":
        return print_hooks(a.patterns, a.log, a.facts)
    if a.action == "execution":
        return print_execution(a.logs, a.facts, a.unexecuted)
    lot = Path(a.lotcheck) if a.lotcheck else None
    code, line = decide(read_facts(a.facts), lot.read_text(encoding="utf-8", errors="replace") if lot and lot.exists() else "")
    print(line)
    return code


if __name__ == "__main__":
    sys.exit(main())
