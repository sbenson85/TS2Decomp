"""Mutation check: apply each mutant to a source file, rebuild, run a difftest filter, restore.

    tools/py -I tools/mutate.py mutants.json [more.json ...] --filter RZBlockPool [--timeout 180]

mutants.json is a list of {"file": "src/...", "old": "...", "new": "..."}; `old` must occur exactly
once; a mutant needing several edits in one file gives "edits": [{"old": ..., "new": ...}, ...]
instead (applied in order). A mutant may also give an optional `"filter": "..."` (same syntax as
`--filter`) to narrow that mutant to its own fast test(s) instead of running the whole batch's
filter. Several json files run as one list, numbered across them (a UTF-8 BOM is fine). Before
anything is built, every edit of every mutant is checked: all that don't match exactly once are listed in one message
(mutant, file, match count, the lines of each match) and the run stops (exit 2). `--check` stops after this, the
header list and the filter check below (it resolves `auto`, expands the filters and refuses an unreaching one exactly
as a run does): nothing is built or run.
A mutated header is then listed with its mutant count and the .cpp TUs that depend on it (Ninja deps log, else a static
include walk), warned from 25 and flagged `WIDE-HEADER FANOUT` above 100; `--check` prints this too.
A mutant is killed when a test fails or errors, the runner dies in a named test, or the run times out (a hang counts: the
original doesn't hang; the totals say how many kills are timeouts and crashes); one that doesn't build is reported as
invalid, not killed. A run that ends with an error code and names no test is no kill: it is run once more, then recorded
as `infra_error` (exit code 2, the runner's setup and usage errors) or `no_test_named` (any other) and shown as INFRA / NO
TEST. Nothing credits it, and it stays open until a rerun of the mutant has a result. The source is restored and touched after every mutant, also on Ctrl+C or an error
(and from build/mutate-backup.json at the next start, or by `mutate.py --restore`, if the run was killed outright).
--filter auto (or no --filter) derives each mutant's filter from what that mutant edits: the stems of the test files that
reach its target by the rules below (tools/testselect.py auto_filter; exit 2 when a target has none). Otherwise
--filter is a test-name substring or a tests/ file stem, as difftest.ps1 -Filter; several filters are a comma list
(`--filter A,B`) or a repeated flag (`--filter A --filter B`, joined into `A,B`): a test counts when any part selects
it, for the reach check and the runs alike; each part must select a test on its own (statically before building,
and in the clean run: a part that ran nothing stops the run naming it, as a typo would leave its tests out). Before
building, the filter must
select tests that can reach what each mutant edits (tools/testselect.py: the function around the edit, by its status
entries' RVAs, else the src file by its entries' test files); it prints which tests count and why, and refuses (exit 2)
when the filter selects nothing or nothing reaching a target (a third-party library's redirect table,
src/hook/tables/*Redirect.cpp, rightly has no entries: the RVAs of its rows say which tests count): a survivor under such a filter isn't one, and a kill
can't be trusted (lane KY's coordinator mutants). `--force-filter` runs anyway, said loudly in the output (say why in
the report: e.g. a caller's test reaches a helper that has no status entry).
Before any mutant, a clean run of the filter must pass (else nothing is counted); each mutant's run then times out
after 5x the clean run's time (at least 20 s, at most --timeout), so a hanging mutant costs about as much as a clean run.
A run that times out is repeated once before it counts (false kills under load, 2026-11-08; shards starved by other builds,
2026-12-24): in one runner process (--jobs 1), for at least the full --timeout, and longer when the clean run took several
processes that long. Only the repeat's result counts, and a RETRY line says so. The clean run does the same; when it passes
only with --jobs 1, its mutants run so too. Each timeout says what was in flight (the shards, and the test when it can be
told), and whether the runner was `busy` (a loop, or slow), `blocked` (waiting: a real hang) or `starved` (a full machine
gave it no processor time), with the other builds and test runs at that moment. A run stopped by a timeout is killed
with all its processes, and its exe is waited for (one left behind is named and killed) before the next link.
The runner: in a worktree that never built the whole difftest (no build/Release/difftest.exe), the mutants are built and run
in build-sel/, a tree whose runner has only the test files the filters need (tools/covselect.py; tools/difftest.ps1
-Selective uses it too), when those are at most 200 files with a selected test. `--selective` asks for it anywhere,
`--no-selective` for the whole runner. A filter that can't be told from source, or a subset that doesn't link, uses the
whole runner and says so. The tests a filter selects, outcomes and evidence are the same either way.
The files a build reads (src/, tests/, harness/, host/, record/, CMakeLists.txt) are hashed at the start and checked
after every mutant's run: a file someone else changed (or added, or deleted) stops the run, naming it, before that
mutant is counted (lane 261116h edited a test mid-run). A mutated file changed by someone else while its mutant was
applied is copied to build/mutate-conflict/ before the restore.
Prints one line per mutant as it finishes, `N. [json i]` (N counts from 1 in the json's order, i is the mutant's
0-based index in the json list; with several json files `[<file name> i]`) and its "name" if it has one, with the tests that failed (or the test the runner died in, or the last
test that finished before a hang), then the totals and a last line `MUTATE DONE` (also after "not applicable" or a
refused filter, which exit 2 before changing anything; a wait loop can stop on it); exits 1 if any mutant survived, didn't
build or has a result no test is named for.
Each line ends its outcome with the time split `(outcome, Ts: build Bs, test Ss)`; the totals line ends `build Xs, test Ys`.
Schemata (tools/mutate_schemata.py): two or more eligible src/ .cpp mutants are applied together in ONE build, each
rewritten as a runtime branch on `ts2_active_mutant_id` (defined only by the difftest runner, harness/main.cpp; set by
`TS2_MUTANT_ID`), and run one by one with no rebuild between (`, schemata` ends their outcome; B is the batch build's
share). Eligible: one simple statement, one if/while condition, one initialiser, one literal, a constant whose uses all run
(mutate_schemata.py lists the forms and what bars each); everything else (headers, types, case labels, blocks) stays
classic. `--schemata-crosscheck [PCT]` builds a sample (5% by default, at least one) of the mutants in the later forms
(NEW_FORMS) as classic too: a different outcome keeps the classic result, drops the run's other results of those forms and
exits 2. When a batch doesn't compile, only the mutants with an error in their own lines
of their own file (or named by the compiler's notes on an error elsewhere: a template in a header, a use further down) go
back to classic and the rest is built again; an error no mutant's lines hold (the linker, a header without such a note) is
tracked down by halving the batch, and only what still fails then goes to classic. A baseline (id 0, the unmutated
branch; one per batch built) that fails stops the run (exit 2, nothing counted) and names the failing tests: a flaky
test or fake there would otherwise cost one build per mutant and could fake kills. Each narrowed set (below) the batch's
mutants use must pass at id 0 too, as a kill there is a kill on that set alone; one that fails isn't used in that batch.
A build that fails for the machine's reasons (disk full, out of memory, a file that can't be opened or written) stops the
run as well (exit 2; disk-full stops immediately without retrying): it says nothing about any mutant.
Results, ids and stamp are the same as classic's. `--no-schemata` forces classic runs.
Narrowing: when a mutant's filter (`auto` or named) selects at least twice the tests that reach its function directly
(tools/testselect.py narrowest) and its clean run is not already short, the mutant first runs those tests alone. A kill
there is a kill under the whole filter, which selects them too; a mutant that survives them runs the whole filter before
it counts as survived. So outcomes, and the filter, tests and inputs recorded as evidence, are the whole filter's; a
kill by the narrow set also records it as "narrow_tests", and its line says `N of M tests`. Each narrow set must first
pass its own clean run, faster than the filter's, or it isn't used. `--no-narrow` always runs the whole filter.

Evidence (build/.mutate-stamp.json, version 4; tools/evidence.py, which guard.py and review_packet.py read too). Every
mutant a run or plan has named stays expected until it has a fresh result: its latest one at the current mutated file,
the test files its filter selects now, the headers those include, harness/, the build inputs and the same filter. So a
partial refresh after an edit is incomplete, not evidence.
    mutate.py M.json [...] --discovery     run mutants no plan pins yet, to find gaps while the tests are still changing.
                                           The results are marked "discovery" and never count at --final. (The same run
                                           without the flag works too, but says NOT FROZEN.)
    mutate.py M.json [...] --freeze-plan   check as --check does, then pin these mutants (identities, filters, selected
                                           tests, manifest digest) as a plan revision; nothing is built. Freeze after
                                           review fixes, before the final sweep; freeze again after changing a filter.
    mutate.py --plan-rerun [--out F]       list the expected mutants that aren't fresh, or whose result is from before
                                           their plan was frozen, each with why, and write them
                                           as a mutant list (default build/mutate-rerun.json)
    mutate.py --rerun-affected             the same, then run that list
    mutate.py --reconcile X --reason WHY   stop expecting mutants that were removed or replaced: X is an id (6+
                                           characters) or name, comma-separated, or `gone` (every one whose edits no
                                           longer match). The entry and reason stay in the stamp and the gates list it.
                                           --disposition says what it is: a mutant that can't be built is `unbuildable`
                                           and one that differs by undefined behaviour only is `ub_only`, not `equivalent`.
A mutant's record also says what it is ("display", "operator", "subtype", "body", "screen_labels": tools/mutgen.py) and what
it cost ("mode" schemata or classic, "form", "build_s", "test_s"). The seed of the screen labels is locked in the stamp
("screen") at the first freeze or run, before anything is built.
A first timeout in a schemata build is also measured, for a possible shorter confirmation later: the same tests run once
with no mutant active ("timeout_control_s", "timeout_control_ok": passed within 2x the clean run), and what a second run at
the short timeout would have said ("shadow_short_verdict"; "shadow_how": derived from the full retry's time, or run with
`--short-timeout-retry`) stands beside "full_verdict". The full retry alone decides the result. The record of a mutant that
timed out lists its repeats ("timeout_retries": each filter, processes, limits and outcome) and, when it still timed out, what
was in flight ("hang"); the run's "timeouts" counts those killed, retried and cleared by the repeat.
Earlier plan revisions, outcomes and reconciliations are kept. Stamps of versions 1-3 are still read.
Results are saved to the stamp as each mutant finishes, so a run that is stopped, killed or times out keeps the ones it has:
its entry is then marked `partial` (with the mutants it never ran, and the length of the log its digest covers), and
--rerun-affected runs what a frozen plan still misses. Without a plan, run the list again.
A --log that a stamp run already records (its bytes are what guard.py's digest check compares) is never written again: the
command exits 2 before doing anything and names a free `<name>.rerunN<ext>` to use (a wait on the old file would find its
earlier MUTATE DONE). A mutant whose file, edits and filter repeat an earlier one's is run once (and planned once: the
id, which hashes file and edits, is what is expected); the same edit with two filters is refused.
"""
import argparse
import contextlib
import ctypes
import datetime
import functools
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import uuid
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mutate_schemata  # noqa: E402
import mutgen  # noqa: E402
import testfilter  # noqa: E402
try:
    import testselect  # noqa: E402
except ImportError:  # it needs capstone; reading stamps (review_packet) doesn't
    testselect = None
import activebuilds  # noqa: E402
import checkout_lock  # noqa: E402
import covselect  # noqa: E402
import evidence  # noqa: E402
import tsdb  # noqa: E402

ROOT = tsdb.ROOT
INCLUDE_RE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*"([^"]+)"', re.M)  # testselect's, which needs capstone


INFRASTRUCTURE_RETRY_S = 3  # before the one retry of a build that failed for the machine's reasons
MUTANT_EXE = "build/mut/Release/difftest.exe"  # CMakeLists.txt difftest_mut: difftest without a map, for mutants only
SELECTIVE_EXE = f"{covselect.SEL_TREE}/mut/Release/difftest.exe"  # the same of a runner with the needed test files only
SELECTIVE_MOST = 200  # test files with a selected test, above which the whole runner is used
SELECTIVE_DEFAULT = True  # without --selective or --no-selective: build-sel/ in a worktree without a whole runner
_selection = None  # build-sel/'s selection script while this run uses that tree


NO_SPACE = re.compile(r"\bLNK1180\b|not enough space|no space left|insufficient disk space|GB free on .*floor|"
                      r"free-space floor", re.I)
INFRASTRUCTURE = re.compile(
    NO_SPACE.pattern + r"|\bC10(?:33|41|60|69|76|83|85)\b|\bC3859\b|\bD8040\b|\bLNK1(?:102|104|108|201|318)\b"
    r"|out of (?:memory|heap space)|paging file is too small", re.I)


def infrastructure_errors(errors, may_edit_includes=False):
    """The lines of a failed build that are the machine's, not a mutant's: no space or memory, a file that can't be
    opened or written. may_edit_includes: a classic mutant, whose edit can name a header that isn't there (C1083)."""
    return [e for e in errors if INFRASTRUCTURE.search(e)
            and not (may_edit_includes and "C1083" in e and "include file" in e.lower())]


def mutant_exe():
    return ROOT / (SELECTIVE_EXE if _selection else MUTANT_EXE)


def build():
    """Builds the mutant runner (mutant_exe) from the tree as it is; the error lines, if it doesn't build."""
    return run_build("-MutantLink", selection=_selection)


def rebuild_runner():
    """After the sources are restored: the real runner, with its map and every link check, up to date again. The mutant
    runner holds the last mutant, so it goes. A run in build-sel/ rebuilds that tree's, and the whole one where there is
    one (the restored sources are newer than it); it never starts a first whole build."""
    with contextlib.suppress(OSError):
        mutant_exe().unlink()
    errors = run_build(selection=_selection) if _selection else []
    if not _selection or (ROOT / "build/Release/difftest.exe").is_file():
        errors = errors + run_build()
    return errors


def wants_selective(flag):
    """Whether the run should try build-sel/: as asked (--selective, --no-selective), else in a worktree that has no whole
    runner to bring up to date."""
    if flag is not None:
        return flag
    return SELECTIVE_DEFAULT and Path(tsdb.main_root()) != ROOT and not (ROOT / "build/Release/difftest.exe").is_file()


def first_build(filters, selective, say):
    """The build of the unmutated sources: build-sel/'s runner for `filters` when `selective`, and else, or when that
    can't stand for the whole one, build/'s. Later builds use the same. The error lines, if it doesn't build."""
    global _selection
    _selection = None
    if not selective:
        return build()
    tree = ROOT / covselect.SEL_TREE
    try:
        files = covselect.scan(ROOT, cache=tree / covselect.SEL_SCAN)
        chosen = covselect.select_filters(files, filters, ROOT)
        why = (f"{len(chosen.matched)} test files have a selected test (at most {SELECTIVE_MOST})"
               if len(chosen.matched) > SELECTIVE_MOST else None)
    except covselect.Unresolved as e:
        why = str(e)
    if not why:
        _selection = tree / covselect.SEL_SCRIPT
        errors = covselect.build_subset(ROOT, files, _selection, tree / covselect.SEL_SUPPORT,
                                        covselect.sel_script(tree, files, chosen.files), build)
        lines = errors.splitlines() if errors else []
        if (not lines or infrastructure_errors(lines) or any(COMPILE_ERROR.search(line) for line in lines)
                or not covselect.whole_runner_may_link(errors, files, covselect.selection_files(_selection), ROOT)):
            if not lines:
                say(f"selective: the runner in {covselect.SEL_TREE}/ has {len(covselect.selection_files(_selection))} of "
                    f"{len(files)} test files, {len(chosen.matched)} with a selected test (--no-selective: the whole one)")
            return lines  # the whole runner has the same sources: they wouldn't build there either
        _selection = None
        why = f"the subset doesn't build: {lines[0][:160]}"
    say(f"selective: {why}; using the whole runner in build/")
    return build()


COMPILE_ERROR = re.compile(r"\berror C\d+")


def run_build(*flags, selection=None):
    # Single-TU incremental mutation rebuilds run at BelowNormal priority and use minimal commit: don't stall on
    # validation.lock/heavy (common.ps1 still caps Ninja if virtual commit actually gets tight).
    env = os.environ.copy()
    env["TS2_NO_VALIDATION_WAIT"] = "1"
    env.pop("TS2_SEL_SELECTION", None)
    if selection:
        env["TS2_SEL_SELECTION"] = str(selection)  # tools/common.ps1: build-sel/ with those test files
    r = subprocess.run(["powershell", "-NoProfile", "-File", str(ROOT / "tools/difftest.ps1"), "-BuildOnly", *flags],
                       cwd=ROOT, env=env, capture_output=True, text=True)
    if r.returncode == 4:  # difftest.ps1 refused below its free-space floor: nothing was built (never a pass or kill)
        return [r.stdout.strip() or "difftest.ps1 refused: free-space floor"]
    lines = r.stdout.splitlines() + r.stderr.splitlines()
    errors = errors_with_notes(lines)
    if r.returncode != 0:  # what says why without the word error (ninja's own "not enough space on the disk")
        errors += [l for l in lines if INFRASTRUCTURE.search(l) and l not in errors]
    if r.returncode != 0 and not errors:
        tail = next((l.strip() for l in reversed(lines) if l.strip()), "")
        return [f"build failed (exit {r.returncode}): {tail}" if tail else f"build failed (exit {r.returncode})"]
    return errors


def errors_with_notes(lines):
    """A build output's error lines, each followed by its notes that name a place (`see reference to ...`, `see declaration
    of ...`): an error in a header or further down the file is a mutant's when a note leads to its lines."""
    out, in_error = [], False
    for line in lines:
        if " error " in line or "error C" in line or "error LNK" in line or ": error:" in line:
            out.append(line)
            in_error = True
        elif in_error and mutate_schemata.NOTE_LINE.match(line):
            out.append(line)
        elif not line[:1].isspace():  # an error's own continuation lines are indented
            in_error = False
    return out


RESULT_LINE = re.compile(r"^\[(pass|fail|error)\] (\S+) \(rva")
DIED_LINE = re.compile(r"^difftest\.exe died in test (\S+)")


def which_tests(out):
    """What the runner's output says about each test: {"ran": [names], "failed": [names], "died": name or None,
    "last": the last test that finished}."""
    ran, failed, died = [], [], None
    for line in (out or "").splitlines():
        m = RESULT_LINE.match(line)
        if m:
            ran.append(m.group(2))
            if m.group(1) != "pass":
                failed.append(m.group(2))
        m = DIED_LINE.match(line)
        if m:
            died = m.group(1)
    return {"ran": ran, "failed": failed, "died": died, "last": ran[-1] if ran else None}


def hung_where(tests):
    """`hung after A, in B`: the last test that finished before a timeout, and the first shard's test in flight, if known."""
    after = f"hung after {tests['last']}" if tests.get("last") else "hung before any test finished"
    now = next((s["now"] for s in tests.get("hang", {}).get("in_flight", []) if s.get("now")), None)
    return after + (f", in {now}" if now else "")


def failing_tests(outcome, tests):
    """What a run that should have passed says failed: every failing test, the one the runner died in, or where it hung."""
    names = list(tests.get("failed", []))
    if tests.get("died"):
        names.append(f"{tests['died']} (runner died)")
    if outcome == "timeout":
        names.append(hung_where(tests))
    return ", ".join(names) or "no test named (exit code only)"


def default_jobs():
    """difftest.ps1's -Jobs default: half the logical processors."""
    return max(1, (os.cpu_count() or 2) // 2)


VALIDATION_DIFFTEST_MAX_AGE_S = 4 * 3600
VALIDATION_DIFFTEST_JOB_CAP = 2
SMALL_FILTER_SINGLE_MAX = 4
SMALL_FILTER_PAIR_MAX = 20
SMALL_BATCH_MAX = 3
SMALL_BATCH_TEST_MAX = 40


def validation_difftest_marker(local_dir=None, is_alive=None, max_age_s=VALIDATION_DIFFTEST_MAX_AGE_S, now=None):
    """Read local/locks/validation-difftest.active if live and fresh; return None when absent or stale."""
    base = Path(local_dir) if local_dir is not None else (tsdb.main_root() / "local")
    path = base / "locks" / "validation-difftest.active"
    if not path.is_file():
        return None
    try:
        text = path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return None
    kv = {}
    for line in text.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            kv[k.strip()] = v.strip()
    try:
        pid = int(kv.get("pid", ""))
    except ValueError:
        return None
    if pid <= 0:
        return None
    alive_fn = is_alive or checkout_lock.alive
    if not alive_fn(pid):
        return None
    started = kv.get("started", "")
    if started:
        try:
            dt = datetime.datetime.fromisoformat(started.replace("Z", "+00:00"))
            if dt.tzinfo is None:
                dt = dt.replace(tzinfo=datetime.timezone.utc)
            cur = now if now is not None else datetime.datetime.now(datetime.timezone.utc)
            if (cur - dt).total_seconds() > max_age_s:
                return None
        except ValueError:
            pass
    return {"pid": pid, "started": started, "run": kv.get("run", ""), "path": str(path)}


def narrow_jobs(count, jobs):
    """Runner processes for a narrow set of `count` tests when the whole filter uses `jobs`."""
    return 1 if count <= SMALL_FILTER_SINGLE_MAX else min(jobs, 2) if count <= SMALL_FILTER_PAIR_MAX else jobs


def resolve_jobs(cli_jobs, mutants=(), unique_filters=(), selected_counts=None,
                 local_dir=None, is_alive=None, base_jobs=None, now=None):
    """Return (effective_jobs, [notices]) applying small-filter defaults and validation-difftest contention cap."""
    notices = []
    if cli_jobs is not None:
        jobs = max(1, int(cli_jobs))
    else:
        jobs = max(1, int(base_jobs if base_jobs is not None else default_jobs()))
        counts = list(selected_counts.values()) if isinstance(selected_counts, dict) else []
        max_sel = max(counts) if counts else None
        if max_sel is not None:
            if max_sel <= SMALL_FILTER_SINGLE_MAX and jobs > 1:
                jobs = 1
                notices.append(f"mutate: small targeted filter ({max_sel} test(s)); defaulting --jobs to 1 "
                               "(override with --jobs N)")
            elif max_sel <= SMALL_FILTER_PAIR_MAX and jobs > 2:
                jobs = 2
                notices.append(f"mutate: small targeted filter ({max_sel} test(s)); defaulting --jobs to 2 "
                               "(override with --jobs N)")
            elif len(mutants) <= SMALL_BATCH_MAX and max_sel <= SMALL_BATCH_TEST_MAX and jobs > 2:
                jobs = 2
                notices.append(f"mutate: small mutant batch ({len(mutants)} mutant(s), {max_sel} test(s)); "
                               "defaulting --jobs to 2 (override with --jobs N)")
        elif mutants and len(mutants) <= SMALL_BATCH_MAX and jobs > 2:
            jobs = 2
            notices.append(f"mutate: small mutant batch ({len(mutants)} mutant(s)); defaulting --jobs to 2 "
                           "(override with --jobs N)")
    marker = validation_difftest_marker(local_dir=local_dir, is_alive=is_alive, now=now)
    if marker and jobs > VALIDATION_DIFFTEST_JOB_CAP:
        prev = jobs
        jobs = VALIDATION_DIFFTEST_JOB_CAP
        when = marker["started"] or "unknown"
        notices.append(f"mutate: validation difftest active (pid {marker['pid']}, started {when}); "
                       f"capping --jobs from {prev} to {jobs}")
    return jobs, notices


HEADER_FANOUT_WARN = 25  # dependent .cpp TUs from which a header mutant gets a warning...
HEADER_FANOUT_HIGH = 100  # ...and above which it is flagged prominently (tools/mutgen.py leaves such a header out)
HEADER_SUFFIXES = (".h", ".hpp", ".hh", ".inl")
TU_SUFFIXES = (".cpp", ".cc", ".c", ".cxx")
INCLUDE_ROOTS = ("src", "tests", "standalone", "harness", "host", "record")  # where a quoted include may lead in this project
STAMP_VERSION = evidence.VERSION
STAMP_MAX_RUNS = 200  # far above what a lane's batches need: an evicted run is evidence a reviewer can't check


def _resolve_include(inc, folder, root, tops, exists):
    """The normalised path a quoted include names: against the including folder, then root/<top> in order."""
    for base in (folder, *(root / top for top in tops)):
        target = os.path.normpath(base / inc)
        if exists(target):
            return target
    return None


_CLOSURES = {}  # absolute root -> ({file: the files it includes}, {names: header_closure's result})


def clear_closure_cache(root=None):
    """Forget what header_closure read (under `root` only, when given): needed once files change within a process.
    evidence.Tree does it for its checkout, so each Tree sees the files as they are when it is made."""
    if root is None:
        _CLOSURES.clear()
    else:
        _CLOSURES.pop(os.path.normcase(os.path.abspath(root)), None)


def header_closure(root, names):
    """The local files (relative to root, posix) that the sources `names` include, directly or not, plus the `names`
    that are headers themselves. Quoted includes only, within INCLUDE_ROOTS; every branch of an #if counts. Each file is
    read once per process (clear_closure_cache)."""
    root = Path(os.path.abspath(root))
    names = tuple(os.fspath(n) for n in names)
    includes, closures = _CLOSURES.setdefault(os.path.normcase(str(root)), ({}, {}))
    if names not in closures:
        closures[names] = frozenset(_header_closure(root, names, includes))
    return set(closures[names])


def _header_closure(root, names, includes):
    # The same few thousand paths come up again and again, and each check costs an abspath and a stat.
    @functools.lru_cache(maxsize=None)
    def rel(path):
        r = os.path.relpath(path, root).replace("\\", "/")
        return r if r.split("/")[0] in INCLUDE_ROOTS else None

    @functools.lru_cache(maxsize=None)
    def exists(path):
        return rel(path) is not None and os.path.isfile(path)

    @functools.lru_cache(maxsize=None)
    def resolve(inc, folder):
        return _resolve_include(inc, Path(folder), root, INCLUDE_ROOTS, exists)

    def included_by(path):
        """[(normcased path, path, path relative to root)] of the files `path` includes, in order."""
        if path not in includes:
            folder = os.path.dirname(path)
            try:
                text = Path(path).read_text(encoding="utf-8", errors="replace")
            except OSError:
                text = ""
            targets = (resolve(inc, folder) for inc in INCLUDE_RE.findall(text))
            includes[path] = [(os.path.normcase(t), t, rel(t)) for t in targets if t]
        return includes[path]

    todo = [os.path.normpath(root / n) for n in names]
    seen = {os.path.normcase(p) for p in todo}
    out = {rel(p) for p in todo if p.lower().endswith(HEADER_SUFFIXES) and exists(p)}
    while todo:
        for key, target, name in included_by(todo.pop()):
            if key not in seen:
                seen.add(key)
                todo.append(target)
                out.add(name)
    return out - {None}


def ninja_dep_map(build):
    """{object: [normcased dependency paths]} from the Release deps log of the Ninja tree `build`, or None when there
    is none to read. The same reading of `ninja -t deps` as tools/archive/matchcheck.py ninja_deps (not imported: importing
    matchcheck loads the whole build log)."""
    build = Path(build)
    try:
        if not (build / ".ninja_deps").exists():
            return None
        cache = (build / "CMakeCache.txt").read_text(errors="replace")
        found = re.search(r"^CMAKE_MAKE_PROGRAM:[^=]*=(.*)$", cache, re.M)
        if not found:
            return None
        r = subprocess.run([found.group(1).strip(), "-C", str(build), "-f", "build-Release.ninja", "-t", "deps"],
                           capture_output=True, text=True, errors="replace", timeout=120)
    except (OSError, subprocess.SubprocessError):
        return None
    if r.returncode:
        return None
    out, cur = {}, None
    for line in r.stdout.splitlines():
        if line.startswith(" "):
            if cur is not None and line.strip():
                cur.append(os.path.normcase(os.path.normpath(os.path.join(build, line.strip()))))
        elif ": #deps" in line:
            cur = out.setdefault(line.split(": #deps")[0], [])
    return out or None


def static_tu_counts(root, headers):
    """{header: number of .cpp files under src/ and tests/ whose quoted #includes reach it, directly or not}. An
    include resolves against the including file's folder, then src/, then tests/; every branch of an #if counts."""
    root = Path(root)
    files = {}
    for top in ("src", "tests"):
        for folder, _, names in os.walk(root / top):
            for name in names:
                if name.lower().endswith(HEADER_SUFFIXES + TU_SUFFIXES):
                    p = Path(folder) / name
                    files[os.path.normcase(os.path.normpath(p))] = p
    includers = {}
    for key, p in files.items():
        try:
            text = p.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        for inc in INCLUDE_RE.findall(text):
            target = _resolve_include(inc, p.parent, root, ("src", "tests"), lambda t: os.path.normcase(t) in files)
            if target:
                includers.setdefault(os.path.normcase(target), set()).add(key)
    out = {}
    for h in headers:
        start = os.path.normcase(os.path.normpath(root / h))
        seen, todo = {start}, [start]
        while todo:
            for user in includers.get(todo.pop(), ()):
                if user not in seen:
                    seen.add(user)
                    todo.append(user)
        out[h] = sum(1 for k in seen if k.endswith(TU_SUFFIXES))
    return out


def header_fanout(root, headers, build_roots=None):
    """{header (relative to root): (dependent .cpp TUs, how they were counted)}. Counted from the Ninja deps log of
    the first of `build_roots` (default: this checkout, then the main one) that has one; a header the log doesn't know,
    or with no log at all, by the static include walk."""
    root = Path(root)
    out = {}
    for base in build_roots if build_roots is not None else (root, tsdb.main_root()):
        deps = ninja_dep_map(Path(base) / "build")
        if deps is None:
            continue
        for h in headers:
            want = os.path.normcase(os.path.normpath(Path(base) / h))  # the log names the build's own checkout
            n = sum(1 for d in deps.values() if want in d)
            if n:
                out[h] = (n, f"ninja deps, {Path(base) / 'build'}")
        break
    rest = [h for h in headers if h not in out]
    if rest:
        out.update({h: (n, "static include walk") for h, n in static_tu_counts(root, rest).items()})
    return out


def fanout_report(root, mutants, build_roots=None):
    """The lines saying how many .cpp TUs each mutated header rebuilds, [] when no mutant edits a header."""
    root = Path(root)
    planned = {}
    for m, _ in mutants:
        p = Path(os.path.normpath(root / m["file"]))
        if p.suffix.lower() in HEADER_SUFFIXES:
            rel = os.path.relpath(p, os.path.normpath(root)).replace("\\", "/")
            planned[rel] = planned.get(rel, 0) + 1
    if not planned:
        return []
    counts = header_fanout(root, sorted(planned), build_roots)
    lines = []
    for h in sorted(planned, key=lambda h: (-counts[h][0], h)):
        n, how = counts[h]
        line = f"{h}: {planned[h]} mutant(s), {n} dependent .cpp TU(s) [{how}]"
        if n > HEADER_FANOUT_HIGH:
            minutes = max(1, round(2 * planned[h] * n * HEADER_TU_S / 60))
            lines.append(f"WARNING: WIDE-HEADER FANOUT (> {HEADER_FANOUT_HIGH} TUs): {line}. Each mutant and its "
                         f"restore rebuild all of them (about {minutes} min here): mutate a caller in a .cpp, or move "
                         "non-trivial methods into one first.")
        elif n >= HEADER_FANOUT_WARN:
            lines.append(f"warning: header fanout (>= {HEADER_FANOUT_WARN} TUs): {line}. Prefer mutating a .cpp body.")
        else:
            lines.append(f"header fanout: {line}")
    return lines


def write_retrying(path, data, attempts=20):
    """Windows can refuse the open for a moment (EINVAL or a sharing error) while something else has just had the file:
    XG's run stopped so, with a mutant left in src/."""
    for attempt in range(attempts):
        try:
            path.write_bytes(data)
            return
        except OSError:
            if attempt == attempts - 1:
                raise
            time.sleep(0.25)


UNATTRIBUTED_EXIT = {2: "infra_error"}  # harness/main.cpp: a missing image, a bad argument, a runner that can't start
UNATTRIBUTED_VERDICTS = {"infra_error": "INFRA", "no_test_named": "NO TEST"}  # by the outcome (evidence.UNATTRIBUTED)


STALL_SAMPLE_S = 1.0  # how long a timed-out runner is watched, before it is killed, to see whether it still computes
STALL_BUSY_CORES = 0.5  # a hanging test that loops uses about one core; one that waits or gets no processor uses none
STALL_LOADED = 0.85  # above this share of the machine's processors in use, a runner using none is short of processor time
UNLOCK_WAIT_S = 60  # for the runner's file after its processes were killed, before looking for one that was left behind
_run_order = {}  # filter -> the tests of its last passing run, in the order they run (the registry's, sharded or not)


def process_table():
    """{pid: (parent pid, exe name)} of every running process; {} where that can't be asked."""
    if os.name != "nt":
        return {}

    class Entry(ctypes.Structure):  # PROCESSENTRY32W
        _fields_ = [("size", ctypes.c_uint32), ("usage", ctypes.c_uint32), ("pid", ctypes.c_uint32),
                    ("heap", ctypes.c_size_t), ("module", ctypes.c_uint32), ("threads", ctypes.c_uint32),
                    ("parent", ctypes.c_uint32), ("priority", ctypes.c_long), ("flags", ctypes.c_uint32),
                    ("exe", ctypes.c_wchar * 260)]

    kernel = ctypes.WinDLL("kernel32")
    kernel.CreateToolhelp32Snapshot.restype = ctypes.c_void_p
    snapshot = ctypes.c_void_p(kernel.CreateToolhelp32Snapshot(2, 0))  # TH32CS_SNAPPROCESS
    if snapshot.value in (None, ctypes.c_void_p(-1).value):
        return {}
    out, entry = {}, Entry(size=ctypes.sizeof(Entry))
    try:
        more = kernel.Process32FirstW(snapshot, ctypes.byref(entry))
        while more:
            out[entry.pid] = (entry.parent, entry.exe)
            more = kernel.Process32NextW(snapshot, ctypes.byref(entry))
    finally:
        kernel.CloseHandle(snapshot)
    return out


def _with_process(pid, ask):
    """ask(kernel32, handle) of a running process, or None if it can't be opened."""
    kernel = ctypes.WinDLL("kernel32")
    kernel.OpenProcess.restype = ctypes.c_void_p
    handle = ctypes.c_void_p(kernel.OpenProcess(0x1000, False, int(pid)))  # PROCESS_QUERY_LIMITED_INFORMATION
    if not handle.value:
        return None
    try:
        return ask(kernel, handle)
    finally:
        kernel.CloseHandle(handle)


def cpu_seconds(pid):
    """Processor time a process has used so far, or 0.0 if it can't be asked."""
    def ask(kernel, handle):
        times = [ctypes.c_ulonglong() for _ in range(4)]
        return sum(t.value for t in times[2:]) / 1e7 if kernel.GetProcessTimes(handle, *map(ctypes.byref, times)) else 0.0
    return _with_process(pid, ask) or 0.0


def image_path(pid):
    """The exe file a process runs, or None."""
    def ask(kernel, handle):
        text, size = ctypes.create_unicode_buffer(1024), ctypes.c_uint32(1024)
        return text.value if kernel.QueryFullProcessImageNameW(handle, 0, text, ctypes.byref(size)) else None
    return _with_process(pid, ask)


def process_tree(pid, table):
    """`pid` and every process of `table` below it."""
    out, todo = [], [pid]
    while todo:
        at = todo.pop()
        if at in table and at not in out:
            out.append(at)
            todo += [child for child, (parent, _) in table.items() if parent == at]
    return out


def machine_times():
    """(idle, total) processor seconds of the whole machine since it started."""
    idle, kernel_s, user = (ctypes.c_ulonglong() for _ in range(3))
    ctypes.WinDLL("kernel32").GetSystemTimes(ctypes.byref(idle), ctypes.byref(kernel_s), ctypes.byref(user))
    return idle.value / 1e7, (kernel_s.value + user.value) / 1e7  # the kernel time includes the idle time


def stall_state(cores, loaded):
    """What a runner that used `cores` processors on a machine `loaded` (0 to 1) was doing when it timed out."""
    if cores >= STALL_BUSY_CORES:
        return "busy"  # looping, or slow
    return "starved" if loaded >= STALL_LOADED else "blocked"  # no processor time to be had, or waiting for something


def other_builds():
    """What else is registered as building or testing on this machine (tools/activebuilds.py): `difftest in main`..."""
    folder, out = activebuilds.registry(), []
    for name in activebuilds.live(folder):
        entry = activebuilds._entry(folder / name)
        root = entry.get("root") or ""
        if int(name.split("-")[0]) != os.getpid() and not (root and Path(root) == ROOT):
            out.append(f"{entry.get('kind') or 'build'} in {Path(root).name or '?'}")
    return sorted(out)


def watch_stall(pid):
    """{"cpu_s", "cores", "machine", "state", "others"} of a runner about to be killed: processor time its live processes
    have used, how many processors they and the machine used while it was watched, and stall_state's word for it."""
    out = {}
    with contextlib.suppress(OSError, AttributeError, ValueError):
        tree = process_tree(pid, process_table())
        before, (idle0, total0), start = {p: cpu_seconds(p) for p in tree}, machine_times(), time.perf_counter()
        time.sleep(STALL_SAMPLE_S)
        after, (idle1, total1), took = {p: cpu_seconds(p) for p in tree}, machine_times(), time.perf_counter() - start
        cores = sum(max(0.0, after[p] - before[p]) for p in tree) / max(took, 1e-3)
        machine = 1 - (idle1 - idle0) / (total1 - total0) if total1 > total0 else 0.0
        out = {"cpu_s": round(sum(after.values()), 1), "cores": round(cores, 1), "machine": round(machine, 2),
               "state": stall_state(cores, machine)}
        out["others"] = other_builds()
    return out


def shard_lists(pid, env):
    """({shard index: its test names}, [files]) of the shards the runner `pid` has in flight: harness/shards.h keeps one
    list file per running shard, `shard-<its pid>-<index>-<attempt>.txt`, and deletes it when that shard ends."""
    names, files = {}, []
    folder = Path(env.get("TMP") or env.get("TEMP") or tempfile.gettempdir()) / "ts2difftest"
    for path in folder.glob(f"shard-{pid}-*.txt"):
        m = re.fullmatch(rf"shard-{pid}-(\d+)-(\d+)", path.stem)
        if not m:
            continue
        files.append(path)
        with contextlib.suppress(OSError):
            attempt, listed = int(m.group(2)), path.read_text(encoding="utf-8", errors="replace").split()
            if attempt >= names.get(int(m.group(1)), (-1,))[0]:
                names[int(m.group(1))] = (attempt, listed)
    return {index: listed for index, (_, listed) in names.items()}, files


def in_flight(lists, ran, order=()):
    """The shards a timeout caught, [{"shard": n from 1, "count", "first", "last" of its tests, "now": the one it was
    in}]. The runner prints shard by shard, so `ran` (its finished tests) says where only the first of them is: the later ones have no "now".
    A single process (no `lists`) is one entry without "shard", placed by `order`, the filter's tests in a passing run."""
    done = set(ran)

    def now(names):
        last = max((i for i, name in enumerate(names) if name in done), default=-1)
        return names[last + 1] if last + 1 < len(names) else None  # None: all finished, and it hung on its way out
    if not lists:
        return [{"now": now(order)}] if order and now(order) else []
    return [{"shard": index + 1, "count": len(lists[index]), "first": lists[index][0], "last": lists[index][-1],
             **({"now": now(lists[index])} if at == 0 else {})}
            for at, index in enumerate(sorted(i for i in lists if lists[i]))]


def hang_text(hang):
    """One line for a timeout: what was running, and whether it computed, waited or got no processor time."""
    def shard(s):
        if "shard" not in s:
            return s["now"]
        what = s["first"] if s["count"] == 1 else f"{s['count']} tests, {s['first']} to {s['last']}"
        where = f"in {s['now']}" if s.get("now") else "all finished, not ended" if "now" in s else "output held back"
        return f"shard {s['shard']} [{what}; {where}]"
    parts = ["in flight: " + (", ".join(map(shard, hang["in_flight"])) if hang.get("in_flight") else "unknown")]
    if hang.get("state"):
        means = {"busy": "still computing: a loop, or slow", "blocked": "no processor use on a machine with some free: waiting",
                 "starved": "no processor use on a full machine: no verdict on the test"}[hang["state"]]
        parts.append(f"{hang['state']} ({means}; {hang['cpu_s']:.0f}s of processor time so far, {hang['cores']:.1f} cores at the "
                     f"end, machine {hang['machine']:.0%} busy)")
    if hang.get("others"):
        parts.append(f"{len(hang['others'])} other build(s) or test run(s): {', '.join(hang['others'][:4])}"
                     + (" ..." if len(hang["others"]) > 4 else ""))
    if hang.get("stderr"):
        parts.append(f"last on stderr: {hang['stderr']}")
    return "; ".join(parts)


def wait_unlocked(exe, wait_s=None):
    """Wait until `exe` can be written again after its processes were killed (the next link needs it). One still held after
    `wait_s` is: the processes running from exactly that file are named and killed by pid. Whether it is free."""
    def free():
        try:
            with open(exe, "r+b"):
                return True
        except FileNotFoundError:
            return True
        except OSError:
            return False
    give_up = time.monotonic() + (UNLOCK_WAIT_S if wait_s is None else wait_s)
    while not free():
        if time.monotonic() < give_up:
            time.sleep(0.2)
            continue
        for pid, (parent, name) in process_table().items():
            if name.lower() == exe.name.lower() and os.path.normcase(image_path(pid) or "") == os.path.normcase(str(exe)):
                print(f"left behind: {name} pid {pid} (parent {parent}, {cpu_seconds(pid):.0f}s of processor time) still runs "
                      f"{exe}; killed", flush=True)
                subprocess.run(["taskkill", "/F", "/PID", str(pid)], capture_output=True)
        time.sleep(0.5)
        return free()
    return True


def run_tests(filt, timeout, jobs=1, mutant_id=0, limited=True):
    """(outcome, detail, which_tests(output)). jobs > 1: the tests over that many runner processes (difftest.exe --jobs,
    harness/shards.h: one run's output; a timeout kills them all, as the runner holds them in a job object).
    limited: at most this lane's share of the machine while other builds and test runs are active (activebuilds.py).
    A timeout's tests also have "hang": what was in flight and whether it computed (in_flight, watch_stall, hang_text).
    Mutated runs never update local/difftest-times.txt: TS2_DIFFTEST_WRITE_TIMES=0 and a read-only temp copy."""
    exe = mutant_exe()
    image = tsdb.unpacked_exe()
    cmd = [str(exe), "--image", str(image), "--filter", filt]
    with contextlib.ExitStack() as stack:
        count = stack.enter_context(activebuilds.active("mutate.py test run"))
        env = os.environ.copy()
        env["TS2_DIFFTEST_WRITE_TIMES"] = "0"
        env["TS2_MUTANT_ID"] = str(mutant_id)  # schemata (tools/mutate_schemata.py): 0 is the unmutated code
        if limited and activebuilds.limited():
            jobs = min(jobs, activebuilds.share(count))
        if jobs > 1:
            tmp = Path(stack.enter_context(tempfile.TemporaryDirectory(prefix="ts2mut-times-")))
            times_copy = tmp / "difftest-times.txt"
            shared = tsdb.main_root() / "local/difftest-times.txt"
            if shared.is_file():
                try:
                    shutil.copy2(shared, times_copy)
                except OSError:
                    pass
            cmd += ["--jobs", str(jobs), "--times", str(times_copy)]
        proc = subprocess.Popen(cmd, cwd=ROOT, env=env, stdin=subprocess.DEVNULL,
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        try:
            raw_out, raw_err = proc.communicate(timeout=timeout)
        except subprocess.TimeoutExpired:
            hang = watch_stall(proc.pid)  # both before the kill: they ask the running processes and their files
            lists, files = shard_lists(proc.pid, env)
            # Kill the whole tree (including shard child difftest.exe processes) so orphans never hold build/mut/*.exe open.
            if os.name == "nt":
                subprocess.run(["taskkill", "/F", "/T", "/PID", str(proc.pid)], capture_output=True)
            else:
                proc.kill()
            try:
                raw_out, raw_err = proc.communicate(timeout=10)
            except subprocess.TimeoutExpired:  # something else still holds the pipe: its output is lost, not guessed at
                proc.kill()
                raw_out = raw_err = b""
            for path in files:  # a killed runner can't delete them
                with contextlib.suppress(OSError):
                    path.unlink()
            wait_unlocked(exe)
            tests = which_tests(raw_out.decode("utf-8", "replace") if isinstance(raw_out, bytes) else (raw_out or ""))
            said = (raw_err.decode("utf-8", "replace") if isinstance(raw_err, bytes) else (raw_err or "")).split("\n")
            hang["in_flight"] = in_flight(lists, tests["ran"], _run_order.get(filt, ()))
            hang["stderr"] = next((line.strip()[:200] for line in reversed(said) if line.strip()), None)
            return "timeout", f"no result after {timeout:.0f}s; {hang_text(hang)}", {**tests, "hang": hang}
        r = subprocess.CompletedProcess(
            cmd, proc.returncode,
            raw_out.decode("utf-8", "replace") if isinstance(raw_out, bytes) else (raw_out or ""),
            raw_err.decode("utf-8", "replace") if isinstance(raw_err, bytes) else (raw_err or ""),
        )
    out = (r.stdout or "").strip()
    last = out.splitlines()[-1] if out else ""
    if "NO TESTS MATCHED" in out:  # the runner's exit 3: a filter selecting nothing must never count as a kill
        return "no tests", last, which_tests(out)
    tests = which_tests(out)
    if r.returncode and not tests["failed"] and not tests["died"]:
        return UNATTRIBUTED_EXIT.get(r.returncode, "no_test_named"), f"exit code {r.returncode & 0xffffffff:#x}: {last}", tests
    if not r.returncode:
        _run_order[filt] = tests["ran"]
    return ("failed" if r.returncode else "passed"), last, tests


def schemata_edits(text, m):
    """[(old, new)] of mutant m as matched in text (a CRLF file takes the json's newlines as CRLF, as problems() does)."""
    crlf = "\r\n" in text
    out = []
    for e in edits_of(m):
        if crlf and "\r" not in e["old"]:
            e = {key: e[key].replace("\n", "\r\n") for key in ("old", "new")}
        out.append((e["old"], e["new"]))
    return out


def named_in_headers(rel):
    """A function(name): whether a header that `rel` includes, directly or not, has the word `name` (read when first asked)."""
    @functools.cache
    def text():
        return "\n".join((ROOT / h).read_text(encoding="utf-8", errors="replace") for h in sorted(header_closure(ROOT, [rel])))

    return lambda name: re.search(rf"(?<!\w){re.escape(name)}(?!\w)", text()) is not None


def plan_schemata(originals, mutants, notes=None):
    """Builds' worth of schemata mutants: [[(mutant index, [(start, end, replacement)])]]. Only src/ .cpp mutants whose
    every edit tools/mutate_schemata.py can wrap; mutants whose spans overlap another's in the file go to a later build.
    Nothing (all classic) when fewer than two are eligible. notes: a dict that gets {mutant index: (form or None, why it is
    classic or "")}."""
    notes = {} if notes is None else notes
    per_file, shared = {}, {}
    for i, (m, _) in enumerate(mutants):
        rel = Path(os.path.relpath(ROOT / m["file"], ROOT)).as_posix()
        if not (rel.startswith("src/") and rel.endswith(".cpp")):
            notes[i] = (None, "not a src/ .cpp file")
            continue
        path = ROOT / m["file"]
        text = originals[path].decode("utf-8")
        named = shared.setdefault(rel, named_in_headers(rel))
        planned = mutate_schemata.plan_mutant_form(text, schemata_edits(text, m), i + 1, named)
        if planned:
            notes[i] = (planned[0], "")
            per_file.setdefault(path, []).append((i, planned[1]))
        else:
            notes[i] = (None, mutate_schemata.why_classic(text, schemata_edits(text, m), named))
    rounds = []
    for cands in per_file.values():
        for n, rnd in enumerate(mutate_schemata.group_rounds(cands)):
            if n == len(rounds):
                rounds.append([])
            rounds[n].extend(rnd)
    batches = [sorted(r) for r in rounds if len(r) >= 2]
    shares = {i for b in batches for i, _ in b}
    for i, (form, _) in list(notes.items()):
        if form and i not in shares:
            notes[i] = (None, "eligible, but no other mutant can share its build")
    return batches


CLASSIC_BUILD_S = 18  # a typical build of one .cpp mutant with its link...
SHARED_BUILD_S = 40  # ...of a shared build...
HEADER_TU_S = 1.3  # ...and of each .cpp a mutated header rebuilds


def plan_preview(mutants, originals, selected, no_schemata=False):
    """The `plan preview:` lines of --check and --freeze-plan: the shared and classic builds the run will need, why each
    classic mutant is one, and about how long it takes. selected: each mutant's selected tests [name or None]."""
    notes = {}
    batches = [] if no_schemata else plan_schemata(originals, mutants, notes)
    shared = {i for b in batches for i, _ in b}
    headers = {Path(os.path.relpath(ROOT / m["file"], ROOT)).as_posix() for m, _ in mutants
               if m["file"].lower().endswith(HEADER_SUFFIXES)}
    fanout = header_fanout(ROOT, sorted(headers)) if headers else {}
    build_s = SHARED_BUILD_S * len(batches)
    lines = [f"plan preview: {len(shared)} mutant(s) in {len(batches)} shared build(s), {len(mutants) - len(shared)} classic "
             "(a build each)"]
    for i, (m, label) in enumerate(mutants):
        if i in shared:
            continue
        rel = Path(os.path.relpath(ROOT / m["file"], ROOT)).as_posix()
        why = notes.get(i, (None, "--no-schemata"))[1]
        if rel in fanout:
            build_s += max(CLASSIC_BUILD_S, HEADER_TU_S * fanout[rel][0])
            why = f"header, {fanout[rel][0]} dependent .cpp TU(s)"
        else:
            build_s += CLASSIC_BUILD_S
        lines.append(f"plan preview: classic [{label}] {rel} {m.get('name') or 'unnamed'}: {why}")
    try:
        import review_packet  # it has the test times; a public snapshot is without it
    except ImportError:
        lines.append(f"plan preview: builds about {max(1, round(build_s / 60))} min; no estimate for the tests")
        return lines
    known, typical = review_packet.test_seconds()
    test_s = sum(known.get(name, typical) for names in selected for name in names)
    lines.append(f"plan preview: about {max(1, round((build_s + test_s) / 60))} min (builds {build_s:.0f}s; tests at most "
                 f"{test_s:.0f}s in one process, less when a narrow set kills): an estimate from typical builds and "
                 "local/difftest-times.txt")
    return lines


def killed_by(outcome, tests):
    """The tests a kill is owed to, for the mutant's line."""
    if outcome == "timeout":
        return hung_where(tests)
    names = list(tests.get("failed", []))
    if tests.get("died"):
        names.append(f"{tests['died']} (runner died)")
    if not names:
        return "no test named (exit code only)"
    return ", ".join(names[:6]) + (f" (+{len(names) - 6})" if len(names) > 6 else "")


def edits_of(m):
    return m["edits"] if "edits" in m else [{"old": m["old"], "new": m["new"]}]


def problems(text, m):
    """(text with mutant m's matching edits applied in order, [one line per edit that doesn't match exactly once:
    edit number, match count, the lines of the matches]). In a CRLF file a JSON newline matches the file's line ending."""
    crlf = "\r\n" in text
    out = []
    edits = edits_of(m)
    for k, e in enumerate(edits):
        if crlf and "\r" not in e["old"]:
            e = {key: e[key].replace("\n", "\r\n") for key in ("old", "new")}
        n = text.count(e["old"]) if e["old"] else 0
        if n == 1:
            text = text.replace(e["old"], e["new"])
            continue
        lines, at = [], text.find(e["old"]) if e["old"] else -1
        while at >= 0 and len(lines) < 6:
            lines.append(str(text.count("\n", 0, at) + 1))
            at = text.find(e["old"], at + 1)
        where = f" at lines {', '.join(lines)}{' ...' if n > len(lines) else ''}" if lines else ""
        edit = f"edit {k + 1} of {len(edits)}: " if len(edits) > 1 else ""
        out.append(f"{edit}{n} matches{where} (needs exactly one) for {e['old'][:60]!r}")
    return text, out


def apply(text, m):
    """The text with mutant m's edits applied in order; ValueError if an edit doesn't match exactly once."""
    text, bad = problems(text, m)
    if bad:
        raise ValueError(f"{m['file']}: " + "; ".join(bad))
    return text


def load_mutants(paths, manifest=None):
    """[(mutant, label)] from one or more json lists, in order; label `json i` (one file) or `<file name> i` (several).
    A UTF-8 BOM (PowerShell's Out-File) is accepted."""
    out = []
    for p in paths:
        raw = Path(p).read_bytes()
        if manifest is not None:
            if len(paths) > 1:
                manifest.update(len(raw).to_bytes(8, "big"))
            manifest.update(raw)
        data = json.loads(raw.decode("utf-8-sig"))
        if not isinstance(data, list):
            raise ValueError(f"{p}: a json list of mutants expected, got {type(data).__name__}")
        for i, m in enumerate(data):
            out.append((m, f"json {i}" if len(paths) == 1 else f"{Path(p).name} {i}"))
    return out


def not_applicable(mutants):
    """(originals {path: bytes}, [one line per offending mutant, every edit's problem]) for [(mutant, label)]: all of
    them checked before anything changes."""
    originals, bad = {}, []
    for n, (m, label) in enumerate(mutants, 1):
        head = f"mutant {n} [{label}]{' ' + m['name'] if isinstance(m, dict) and m.get('name') else ''}"
        if not isinstance(m, dict) or "file" not in m or not ("edits" in m or ("old" in m and "new" in m)):
            bad.append(f"{head}: needs \"file\" and \"old\"/\"new\" (or \"edits\")")
            continue
        if "filter" in m and m["filter"] is not None:
            if not isinstance(m["filter"], str) or not m["filter"].strip():
                bad.append(f"{head}: \"filter\" must be a non-empty string")
                continue
            fparts = [p.strip() for p in m["filter"].split(",") if p.strip()]
            if ("auto" in fparts or any(p.startswith("@") for p in fparts)) and len(fparts) > 1:
                bad.append(f"{head}: \"filter\" cannot combine 'auto' or '@file' with other filters")
                continue
        path = ROOT / m["file"]
        try:
            originals.setdefault(path, path.read_bytes())
        except OSError as e:
            bad.append(f"{head}: {m['file']}: {e.strerror or e}")
            continue
        _, found = problems(originals[path].decode("utf-8"), m)
        bad += [f"{head}: {m['file']}: {p}" for p in found]
    return originals, bad


WATCHED = ("src", "tests", "harness", "host", "record", "CMakeLists.txt")


def _digest(path):
    return hashlib.sha1(path.read_bytes()).hexdigest()


def header_hashes(root, names):
    """{header: SHA-1 of its bytes} for header_closure(root, names)."""
    return {name: _digest(Path(root) / name) for name in sorted(header_closure(root, names))}


def recorded_log(root, log):
    """Whether a stamp run records `log` as its log (the digest guard.py checks is of its bytes)."""
    try:
        data = evidence.load(root)
    except (OSError, ValueError):
        return False
    try:
        rel = Path(log).resolve().relative_to(Path(root).resolve()).as_posix()
    except ValueError:
        rel = Path(log).as_posix()
    return any(run.get("log") == rel for run in (data or {}).get("runs", []))


def unrecorded_log(root, log):
    """`log`, or when a stamp run records it the first `<stem>.rerunN<suffix>` beside it that is not recorded and does not
    exist: appending to a recorded log changes its digest, and guard.py then reports the evidence's log as altered."""
    if not log or not recorded_log(root, log):
        return log
    path = Path(log)
    stem = re.sub(r"\.rerun\d+$", "", path.stem)
    n = 1
    while True:
        other = path.with_name(f"{stem}.rerun{n}{path.suffix}")
        if not other.exists() and not recorded_log(root, other):
            return str(other)
        n += 1


def mutant_key(m):
    """What makes two list entries one mutant: file and edits (what the id of mutant_record hashes), and the filter as
    given."""
    file = Path(os.path.relpath(ROOT / m["file"], ROOT)).as_posix()
    return (file, json.dumps([[e["old"], e["new"]] for e in edits_of(m)])), \
        ",".join(p.strip() for p in (m.get("filter") or "").split(",") if p.strip())


def drop_repeats(mutants):
    """(mutants without repeats, one line per dropped entry) for [(mutant, label)]. Entries that can't be read stay: not_applicable
    reports them. The same edit listed with two filters is a ValueError: the stamp keeps one result per mutant."""
    seen, kept, notes = {}, [], []
    for m, label in mutants:
        try:
            key = mutant_key(m)
        except (KeyError, TypeError, ValueError, AttributeError):
            kept.append((m, label))
            continue
        key, filt = key
        if key in seen:
            first, first_label, first_filt = seen[key]
            if filt != first_filt:
                raise ValueError(f"[{label}] {m.get('name') or 'unnamed'} and [{first_label}] {first.get('name') or 'unnamed'} "
                                 f"are the same edit with different filters ({filt or 'default'} / {first_filt or 'default'}): "
                                 f"the stamp keeps one result per mutant; list it once")
            notes.append(f"[{label}] {m.get('name') or 'unnamed'} repeats [{first_label}] "
                         f"{first.get('name') or 'unnamed'} (same file, edits and filter): run once")
            continue
        seen[key] = (m, label, filt)
        kept.append((m, label))
    return kept, notes


def mutant_record(m, outcome, tests, filt):
    """One mutant's identity and result for the stamp. "id" hashes the file and edits, so a rerun of the same mutant
    supersedes the earlier result while a different one with the same label does not. "site" hashes the file and the
    replaced text alone: where the mutant bites, which a rewrite of an unbuildable one keeps."""
    file = Path(os.path.relpath(ROOT / m["file"], ROOT)).as_posix()  # however the list spells it
    site = json.dumps([file, [e["old"] for e in edits_of(m)]])
    result = {"passed": "survived", "build error": "invalid", "failed": "killed"}.get(outcome, outcome)
    return {"id": evidence.mutant_id(file, [[e["old"], e["new"]] for e in edits_of(m)]),
            "site": hashlib.sha1(site.encode("utf-8")).hexdigest()[:16],
            "name": m.get("name") or edits_of(m)[-1]["new"].strip().replace("\n", " ")[:60],
            "label": m.get("name") or "",  # the given name; a derived one changes with the fix of an unbuilt mutant
            "file": file, "filter": filt, "outcome": result,
            "edits": [[e["old"], e["new"]] for e in edits_of(m)],
            "killed_by": killed_by(outcome, tests) if result in ("killed", "timeout") else None}


GENERATED_NAME = re.compile(rf"gen-({'|'.join(mutgen.KINDS)})-L\d+")


def description(m, name, text):
    """What a mutant is, for its record: "display" (a generated name says no file, so it gets the file's stem), "operator"
    (`hand` for a written one), "subtype" and "operands" when the list has them, and "body", the function it edits in
    `text` (mutgen.body_of)."""
    generated = GENERATED_NAME.match(name)
    out = {"display": f"{Path(m['file']).stem}-{name}" if generated else name,
           "operator": m.get("operator") or (generated.group(1) if generated else "hand")}
    out.update({key: m[key] for key in ("subtype", "operands") if m.get(key)})
    old, new = schemata_edits(text, m)[0]
    at = text.find(old)
    return {**out, "body": mutgen.body_of(text, at + mutate_schemata._narrow_diff(old, new)[0]) if at >= 0 else None}


def lock_screen(data, fields, offered=None):
    """Lock the screen seed in the stamp's `data` (the first time: `offered`, the list's, else a random one) and give each
    generated mutant of `fields` its "screen_labels". A mutant keeps the labels it first got: which policy would have run
    it can't depend on a result. Returns whether `data` changed."""
    drawn = [f for f in fields if f["operator"] in mutgen.KINDS]
    if not drawn:
        return False
    screen = data.setdefault("screen", {})
    changed = "seed" not in screen
    if changed:
        screen.update(seed=offered or uuid.uuid4().hex[:16], locked=datetime.datetime.now(datetime.timezone.utc).strftime(
            "%Y-%m-%dT%H:%M:%SZ"))
    labels = screen.setdefault("labels", {})
    key = lambda f: f"{f['file']} {f['id']}"  # noqa: E731
    fresh = {key(f): f for f in drawn if key(f) not in labels}
    earlier = [{"file": k.rsplit(" ", 1)[0], **v} for k, v in labels.items()]
    got = mutgen.screen_labels(list(fresh.values()), screen["seed"], earlier)
    for k, f in fresh.items():
        labels[k] = {"operator": f["operator"], "body": f["body"], "screen_labels": got[(f["file"], f["id"])]}
    for f in drawn:
        f["screen_labels"] = labels[key(f)]["screen_labels"]
    return changed or bool(fresh)


def run_is_fresh(root, run, digest=None):
    """Whether every file and header hash the stamp run records is what is on disk now."""
    digest = digest or (lambda name: _digest(Path(root) / name))
    files = run.get("files") or {**run.get("mutated_files", {}), **run.get("test_files", {})}
    try:
        return all((Path(root) / name).is_file() and digest(name) == want
                   for name, want in [*files.items(), *run.get("headers", {}).items()])
    except OSError:
        return False


def aggregate_runs(runs, files):
    """(records, plain) over fresh stamp runs given oldest first, for the mutated `files`. records: the latest result of
    each distinct mutant (a later run of the same edits supersedes; an invalid one is also superseded by a buildable
    mutant of the same name and site in a later run, when each run has only one such). plain: the counts of runs that name no mutants (stamps before v3): total and killed of the newest run if it is
    one; survived and invalid of every one, since on the same bytes a later batch doesn't undo them."""
    records = {}
    once = {}  # key: the record's run used its name once in its file
    for run in runs:
        mine = [r for r in run.get("mutants") or [] if r.get("file") in files]
        def label(r):  # a record without a site (none written) matches nothing but itself
            return r.get("file"), r.get("label", r.get("name")), r.get("site") or r.get("id")

        names = [label(r) for r in mine]
        for r in mine:
            if r.get("outcome") != "invalid" and names.count(label(r)) == 1:
                for key in [k for k, old in records.items() if old.get("outcome") == "invalid" and once[k]
                            and label(old) == label(r)]:
                    del records[key]
        for r in mine:
            key = (r.get("file"), r.get("id"))
            records[key] = r
            once[key] = names.count(label(r)) == 1
    plain = dict.fromkeys(("total", "killed", "survived", "invalid"), 0)
    if runs and not runs[-1].get("mutants"):
        plain = {key: runs[-1].get(key, 0) for key in plain}
    for key in ("survived", "invalid"):
        plain[key] = sum(run.get(key, 0) for run in runs if not run.get("mutants"))
    return list(records.values()), plain


def timeout_counts(records, clean_retries=()):
    """What a run's timeouts came to, or None when there was none: "killed" mutants whose timeout stands, "retried" ones run
    again after a first timeout, "cleared" those of them the repeat gave another result, "clean_retries" the repeated clean
    runs themselves. "killed" is part of the run's `killed`; the others only say what the results cost."""
    retried = [r for r in records if r.get("timeout_retries")]
    killed = sum(r.get("outcome") == "timeout" for r in records)
    if not (retried or killed or clean_retries):
        return None
    return {"killed": killed, "retried": len(retried), "cleared": sum(r.get("outcome") != "timeout" for r in retried),
            "clean_retries": list(clean_retries)}


def write_stamp(root, originals, test_files, log_path, total, killed, survived, invalid, *,
                manifest_sha1=None, filters=(), forced=False, headers=None, mutants=(), sets=None, run_id=None,
                pending=None, discovery=False, timeouts=None):
    """Record a content-hash stamp in build/.mutate-stamp.json after a run so guard.py and pre-merge reviewers can
    verify that mutant kills postdate the final src/ and tests/ bytes (independent of mtimes touched by restores).
    A run still going saves its results so far with `pending`, the [{file, id, name}] it has yet to run: the entry is
    marked partial under `run_id`, and the same run's next save takes its place. Its log goes on growing, so its digest is
    of the first `log_bytes` bytes. `timeouts`: timeout_counts()."""
    import datetime
    data = _stamp_to_extend(root)
    root_p = Path(root).resolve()
    def _rel(p):
        pp = Path(p).resolve()
        try:
            return pp.relative_to(root_p).as_posix()
        except ValueError:
            return Path(p).as_posix()
    mut_hashes = {_rel(p): hashlib.sha1(b).hexdigest() for p, b in originals.items()}
    test_hashes = test_files if isinstance(test_files, dict) else {
        Path(name).as_posix(): _digest(root_p / name) for name in sorted(set(test_files)) if (root_p / name).exists()}
    log_rel = _rel(log_path) if log_path else None
    if headers is None:
        headers = header_hashes(root_p, [*mut_hashes, *test_hashes])
    plan_rev, plan_manifest_sha1 = evidence.active_plan_revision(data)
    recorded_mutants = []
    for rec in mutants:
        item = dict(rec)
        if "plan_revision" not in item:
            item["plan_revision"] = (
                evidence.governing_revision_for_mutant(data, item["file"], item["id"])
                if plan_rev is not None and "file" in item and "id" in item else None
            )
        recorded_mutants.append(item)
    data["version"] = STAMP_VERSION
    if run_id:
        data["runs"] = [run for run in data["runs"] if run.get("run_id") != run_id]
    log_bytes = (root_p / log_rel).read_bytes() if log_rel else None
    partial = {} if pending is None else {
        "partial": True, "run_id": run_id, "pending": list(pending),
        "log_bytes": len(log_bytes) if log_rel else None}
    data["runs"].append({
        **partial,
        **({"discovery": True} if discovery else {}),
        "version": STAMP_VERSION,
        "plan_revision": plan_rev,
        "plan_manifest_sha1": plan_manifest_sha1,
        "manifest_sha1": manifest_sha1,
        "filters": list(filters),
        "forced": forced,
        "files": {**mut_hashes, **test_hashes},
        # a mutated header's hash is of its original bytes
        "headers": {name: mut_hashes.get(name, digest) for name, digest in sorted(headers.items())},
        "mutants": recorded_mutants,
        "log_sha1": hashlib.sha1(log_bytes).hexdigest() if log_rel else None,
        "time": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "log": log_rel,
        "total": total,
        "killed": killed,
        "survived": survived,
        "invalid": invalid,
        "unattributed": total - killed - survived - invalid,
        **({"timeouts": timeouts} if timeouts else {}),
        "mutated_files": mut_hashes,
        "test_files": test_hashes,
    })
    data["runs"] = data["runs"][-STAMP_MAX_RUNS:]
    if sets:
        data.setdefault("sets", {}).update(sets)
    evidence.save(root, data)


def _stamp_to_extend(root):
    """The stamp's contents to add a run or plan to (an unreadable one is replaced, said so)."""
    path = Path(root) / evidence.STAMP
    if path.exists():
        try:
            old = json.loads(path.read_text(encoding="utf-8"))
            if isinstance(old, dict) and isinstance(old.get("runs"), list):
                return old
        except ValueError as exc:
            print(f"warning: replacing unreadable mutation stamp {path}: {exc}")
    return {"runs": []}


def mutant_evidence(tree, mutants, raws, targets, filters):
    """([the v4 identity and inputs of each mutant as the tree is now], {set id: inputs}): computed before any mutant is
    applied."""
    fields, sets, texts = [], {}, {}
    for (m, _), raw, mt, filt in zip(mutants, raws, targets, filters):
        record = mutant_record(m, "passed", {}, filt)
        more, inputs = tree.record(record["file"], raw, mt)
        record.update(more)
        del record["outcome"], record["killed_by"]
        if m["file"] not in texts:
            texts[m["file"]] = (ROOT / m["file"]).read_bytes().decode("utf-8")
        record.update(description(m, record["name"], texts[m["file"]]))
        fields.append(record)
        sets[record["set"]] = inputs
    return fields, sets


def freeze_plan(root, fields, sets, manifests, manifest_sha1, forced, tests, seed=None):
    """Append a plan revision pinning `fields` (mutant_evidence) to the stamp; returns its number. `tests`: {filter:
    selected test names}. Refuses an empty (0-mutant) plan. The manifest digest and test names are a record for
    reviewers: freshness is judged from each result's own files (tools/evidence.py)."""
    import datetime
    first = {}
    for f in fields:  # one per id (the stamp expects ids): the first named
        first.setdefault((f["file"], f["id"]), f)
    fields = list(first.values())
    if not fields:
        raise ValueError("cannot freeze an empty plan (0 mutants)")
    data = _stamp_to_extend(root)
    lock_screen(data, fields, seed)
    plans = data.setdefault("plans", [])
    plans.append({"revision": len(plans) + 1, "time": datetime.datetime.now(datetime.timezone.utc).strftime(
        "%Y-%m-%dT%H:%M:%SZ"), "manifest_sha1": manifest_sha1, "manifests": list(manifests), "forced": forced,
        "screen_seed": (data.get("screen") or {}).get("seed"),
        "mutants": [{**f, "tests": tests.get(f["filter"], [])} for f in fields]})
    data.setdefault("sets", {}).update(sets)
    data["version"] = STAMP_VERSION
    evidence.save(root, data, keep_mtime=True)
    return len(plans)


def plan_rerun(root, out, say):
    """Say which expected mutants have no fresh result and why, and write those that can run to `out`. Returns how many
    were written (0: nothing to run), or None without v4 evidence."""
    data = evidence.load(root)
    if not evidence.enforced(data):
        say("no version 4 mutant evidence here: freeze a plan (--freeze-plan) or run the mutants first")
        return None
    tree = evidence.Tree(root)
    results = evidence.evaluate(tree, data)
    unfresh = [r for r in results if r.status != "fresh"]
    for r in unfresh:
        say(f"{r.status:7} {r.id[:8]} {r.file} {r.name}: {'; '.join(r.reasons)}")
    # Planned, fresh, but run before the plan was frozen: --final refuses those results.
    planned = {(m["file"], m["id"]) for rev in data.get("plans") or [] for m in rev["mutants"]}
    early = [(r, why) for r, why in evidence.plan_governance(data, results)["ungoverned"] if (r.file, r.id) in planned]
    for r, why in early:
        say(f"early   {r.id[:8]} {r.file} {r.name}: {why}")
    mutants, stuck = evidence.rerun_manifest(tree, results, [r for r, _ in early])
    for r, why in stuck:
        say(f"can't rerun {r.id[:8]} {r.file} {r.name}: {why}")
    say(f"{len(results)} expected mutants, {len(results) - len(unfresh)} fresh"
        + (f" ({len(early)} from before the plan was frozen)" if early else "") + f", {len(mutants)} to rerun"
        + (f", {len(stuck)} to rewrite or reconcile" if stuck else ""))
    for line in evidence.interrupted_text(data):
        say(line)
    if mutants:
        out = Path(out)
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(json.dumps(mutants, indent=1) + "\n", encoding="utf-8")
        say(f"written: {out}")
    return len(mutants)


MUTANT_LOG_TIME = re.compile(
    r"^\s*(\d+)\.\s+\[[^\]]+\]\s+(?:killed|SURVIVED|INVALID|INFRA|NO TEST)\s+\([^,]+,\s*(\d+(?:\.\d+)?)s(?::[^)]*)?\)\s+(.*)$"
)


def _normalize_impact_path(root, raw):
    raw = str(raw).strip().replace("\\", "/")
    if not raw:
        return ""
    p = Path(raw)
    if p.is_absolute():
        try:
            return p.resolve().relative_to(Path(root).resolve()).as_posix()
        except ValueError:
            return p.as_posix()
    while raw.startswith("./"):
        raw = raw[2:]
    return raw


def _run_mutant_timings(root, runs):
    """{(file, id): seconds} parsed read-only from each v4 run's recorded log (or inline record seconds/elapsed)."""
    timings = {}
    root = Path(root)
    for run in runs:
        muts = run.get("mutants") or []
        for r in muts:
            inline = r.get("seconds", r.get("elapsed"))
            if inline is None and isinstance(r.get("build_s"), (int, float)) and isinstance(r.get("test_s"), (int, float)):
                inline = r["build_s"] + r["test_s"]
            if isinstance(inline, (int, float)) and inline >= 0:
                timings[(r["file"], r["id"])] = float(inline)
        log_rel = run.get("log")
        if not log_rel or not muts:
            continue
        log_path = root / log_rel
        if not log_path.is_file():
            continue
        try:
            text = log_path.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        for line in text.splitlines():
            m = MUTANT_LOG_TIME.match(line)
            if not m:
                continue
            idx = int(m.group(1)) - 1
            if not (0 <= idx < len(muts)):
                continue
            secs = float(m.group(2))
            label = re.split(r"\s+(?:<-|::)\s+", m.group(3), maxsplit=1)[0].strip()
            rec = muts[idx]
            if not label or label in (rec.get("name"), rec.get("display")):
                timings[(rec["file"], rec["id"])] = secs
    return timings


def impact_report(root, paths, *, data=None):
    """Read-only preview of which recorded Evidence-v4 mutants depend on `paths` (source + dependency set).

    Uses raw recorded dependency sets without changing or stripping any file-byte evidence hashing.
    """
    norm_paths = list(dict.fromkeys(p for raw in paths if (p := _normalize_impact_path(root, raw))))
    touched = set(norm_paths)
    if data is None:
        data = evidence.load(root)
    if not evidence.enforced(data):
        return {"enforced": False, "paths": norm_paths, "by_file": {}, "total": 0,
                "seconds": 0.0, "timed": 0, "expected_total": 0}
    expected = evidence.expected(data)
    timings = _run_mutant_timings(root, evidence._v4_runs(data))
    sets = data.get("sets", {})
    generator = any(t in ("db/classes.jsonl", "tools/ifacegen.py") or t.startswith("db/methods/") for t in touched)
    by_file = {}
    total = timed = 0
    total_seconds = 0.0
    for (source, mid), item in expected.items():
        rec = item["record"] or item["info"]
        deps = {source, *rec.get("test_files", ()), *sets.get(rec.get("set"), ())}
        hits = set(deps & touched)
        if generator:
            gen_hits = sorted(f for f in deps if f.startswith("build/generated/"))
            if gen_hits:
                hits.update(t for t in touched if t in ("db/classes.jsonl", "tools/ifacegen.py") or t.startswith("db/methods/"))
        if not hits:
            continue
        bucket = by_file.setdefault(source, {"count": 0, "seconds": 0.0, "timed": 0, "hit_by": set(), "mutants": []})
        bucket["count"] += 1
        bucket["hit_by"].update(hits)
        bucket["mutants"].append(rec.get("name") or mid[:8])
        total += 1
        if (source, mid) in timings:
            sec = timings[(source, mid)]
            bucket["seconds"] += sec
            bucket["timed"] += 1
            total_seconds += sec
            timed += 1
    out_files = {
        src: {**b, "hit_by": sorted(b["hit_by"])}
        for src, b in sorted(by_file.items())
    }
    return {"enforced": True, "paths": norm_paths, "by_file": out_files, "total": total,
            "seconds": total_seconds, "timed": timed, "expected_total": len(expected)}


def format_impact_report(report):
    """Human-readable lines for impact_report()."""
    if not report["enforced"]:
        return ["no version 4 mutant evidence in build/.mutate-stamp.json"]
    n_paths = len(report["paths"])
    head = (f"impact preview for {n_paths} path(s): {report['total']} of {report['expected_total']} "
            "expected v4 mutant(s) affected")
    if report["timed"]:
        head += f" (~{report['seconds']:.0f}s prior runtime, {report['timed']}/{report['total']} timed)"
    lines = [head]
    for src, b in report["by_file"].items():
        time_txt = f" (~{b['seconds']:.0f}s prior runtime, {b['timed']}/{b['count']} timed)" if b["timed"] else ""
        hit_txt = ", ".join(b["hit_by"][:4]) + (f" (+{len(b['hit_by']) - 4})" if len(b["hit_by"]) > 4 else "")
        lines.append(f"  {src}: {b['count']} mutant(s){time_txt} [hit by: {hit_txt}]")
    return lines


def _changed_paths_from_base(root, base_ref):
    mb = subprocess.run(["git", "-c", "core.quotePath=false", "merge-base", base_ref, "HEAD"],
                        cwd=root, capture_output=True, text=True, check=True).stdout.strip()
    diff = subprocess.run(["git", "-c", "core.quotePath=false", "diff", "--name-only", mb, "HEAD"],
                          cwd=root, capture_output=True, text=True, check=True).stdout
    return [line.strip() for line in diff.splitlines() if line.strip()]


def reconcile_stamp(root, selectors, reason, say, *, disposition=None):
    import datetime
    data = evidence.load(root)
    if not evidence.enforced(data):
        raise ValueError("no version 4 mutant evidence here: nothing is expected")
    added = evidence.reconcile(evidence.Tree(root), data, selectors, reason,
                               datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
                               disposition=disposition)
    evidence.save(root, data, keep_mtime=True)
    for r in added:
        say(f"RECONCILED [{r['disposition']}] (no longer expected): {r['id'][:8]} {r['file']} {r['name']}: {reason}")


class SourceWatch:
    """The files a build reads (WATCHED under the root), except the mutated ones (checked by content instead), hashed
    at the start; changed() names those whose content changed since, and files added or deleted. A file whose size
    and time are unchanged isn't read again."""

    def __init__(self, root, own):
        self.root = Path(root)
        self.own = {os.path.normcase(os.path.abspath(p)) for p in own}
        self.stats = self._stats()
        self.hashes = {p: _digest(Path(p)) for p in self.stats}

    def _stats(self):
        out = {}
        for name in WATCHED:
            top = self.root / name
            walk = [(str(self.root), [], [name])] if top.is_file() else os.walk(top) if top.is_dir() else []
            for folder, _, files in walk:
                for f in files:
                    p = os.path.join(folder, f)
                    if os.path.normcase(os.path.abspath(p)) in self.own:
                        continue
                    try:
                        st = os.stat(p)
                    except OSError:
                        continue
                    out[p] = (st.st_size, st.st_mtime_ns)
        return out

    def changed(self):
        now = self._stats()
        names = []
        for p in sorted(set(now) | set(self.stats)):
            rel = os.path.relpath(p, self.root).replace("\\", "/")
            if p not in now:
                names.append(f"{rel} (deleted)")
            elif p not in self.stats:
                names.append(f"{rel} (new)")
            elif now[p] != self.stats[p]:
                try:
                    same = _digest(Path(p)) == self.hashes[p]
                except OSError:
                    same = False
                if same:
                    self.stats[p] = now[p]  # touched, not changed
                else:
                    names.append(rel)
        return names


TIMEOUT_FACTOR = 5  # a mutant's run may take this many times the clean run...
CONTROL_FACTOR = 2  # the control of a timeout (no mutant active) is good when it takes at most this many clean runs
TIMEOUT_FLOOR = 20  # ...but never less than this many seconds (timing noise, a cold image cache)
NARROW_MIN_CLEAN = 3  # a filter whose clean run takes less (seconds) is mostly start-up: nothing to gain by narrowing
NARROW_FACTOR = 2  # a narrow set must have this many times fewer tests, and its clean run be this much faster


SEQUENTIAL_FACTOR = 2  # a timed-out run is repeated with one runner process for this x clean run x processes, if that is
# more than --timeout: the one process does what all of them did


def retry_limit(clean_seconds, jobs, upper):
    """Seconds for the repeat, with one runner process, of a run that timed out with `jobs` of them: never a tighter limit
    than the clean run times what the processes shared, so that giving up the shards can't look like a hang."""
    return max(float(upper), SEQUENTIAL_FACTOR * jobs * clean_seconds) if jobs > 1 else float(upper)


def shadow_verdict(outcome):
    """A run's outcome in the words of the records (mutant_record)."""
    return {"passed": "survived", "failed": "killed"}.get(outcome, outcome)


def shadow_disagrees(record):
    """Whether trusting a second short timeout after a good control would have changed the verdict."""
    return bool(record.get("timeout_control_ok")) and record.get("shadow_short_verdict") != record.get("full_verdict")


def shadow_text(record):
    good = "ok" if record["timeout_control_ok"] else "not ok"
    says = "DISAGREES" if shadow_disagrees(record) else "agrees" if record["timeout_control_ok"] else "not judged"
    return (f"timeout control {record['timeout_control_s']:.0f}s {good}, short retry {record['shadow_short_verdict']} "
            f"[{record['shadow_how']}] {says}")


def crosscheck_sample(candidates, percent, fields):
    """The mutants of `candidates` (indices) to build as classic too: `percent` of them, at least one, chosen by their ids."""
    if percent is None or not candidates:
        return []
    count = max(1, round(len(candidates) * percent / 100))
    return sorted(sorted(candidates, key=lambda i: hashlib.sha1(("crosscheck" + fields[i]["id"]).encode()).hexdigest())[:count])


def mutant_timeout(clean_seconds, upper):
    """Seconds one mutant's test run may take: TIMEOUT_FACTOR x the clean run, at least TIMEOUT_FLOOR, at most `upper`
    (--timeout). A mutant that hangs is killed after that instead of after the full --timeout."""
    return min(float(upper), max(float(TIMEOUT_FLOOR), TIMEOUT_FACTOR * clean_seconds))


BACKUP = ROOT / "build" / "mutate-backup.json"


def narrow_plan(targets, filters, infos, entries, clean_seconds):
    """{mutant index: (its filter, its narrow set as sorted test names)} for the mutants worth running on fewer tests
    first. None for a target no selected test reaches (--force-filter): nothing says which tests to try."""
    out = {}
    for i, (mt, filt) in enumerate(zip(targets, filters)):
        reaching = infos[filt].get("reaching", {})
        if clean_seconds[filt] < NARROW_MIN_CLEAN or not mt or not all(reaching.get(t) for t in mt):
            continue
        names = set().union(*(testselect.narrowest(reaching[t], t, entries) for t in mt))
        if names and len(names) * NARROW_FACTOR <= len(infos[filt]["selected"]):
            out[i] = (filt, tuple(sorted(names)))
    return out


def unmatched_parts(filt, names, stems):
    """The parts of a comma filter that select none of the tests that ran (`names`) and are no stem in `stems` (the
    lowercase stems of tests/ files that register tests): as harness/main.cpp selects. Nothing for an @file."""
    if filt.startswith("@"):
        return []
    out = []
    for part in [p for p in filt.split(",") if p]:
        want = part[:-4] if part.lower().endswith(".cpp") and len(part) > 4 else part
        if not any(part in n for n in names) and want.lower() not in stems:
            out.append(part)
    return out


def stop_if_changed(watch, say, when=""):
    """False (after saying so) when files the build reads changed on disk since the run started."""
    changed = watch.changed()
    if not changed:
        return True
    say(f"stopped: changed on disk during the run (not by mutate.py){when}: {', '.join(changed[:8])}"
        f"{f' (+{len(changed) - 8})' if len(changed) > 8 else ''}. The builds no longer test what the run started "
        "with, so nothing more is counted; rerun when nothing else edits this checkout.")
    say("MUTATE DONE")
    return False


def backup_changes():
    """[(path, its bytes before the run)] of the files that differ from the backup a killed run left; [] without one."""
    if not BACKUP.exists():
        return []
    saved = [(Path(name), text.encode("utf-8")) for name, text in json.loads(BACKUP.read_text(encoding="utf-8")).items()]
    return [(path, data) for path, data in saved if not path.is_file() or path.read_bytes() != data]


def restore_backup(aside=False):
    """Undo a previous run that was killed before it could restore its sources. Returns the paths it restored; `aside`
    first copies what they held to build/mutate-conflict/."""
    if not BACKUP.exists():
        return []
    changed = backup_changes()
    for path, data in changed:
        print(f"restoring {path} from a killed run", flush=True)
        if aside and path.is_file():
            kept = BACKUP.parent / "mutate-conflict" / path.name
            kept.parent.mkdir(parents=True, exist_ok=True)
            kept.write_bytes(path.read_bytes())
        write_retrying(path, data)
        os.utime(path, None)
    BACKUP.unlink()
    return [path for path, _ in changed]


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(line_buffering=True)
    if hasattr(sys.stderr, "reconfigure"):
        sys.stderr.reconfigure(line_buffering=True)
    if sys.argv[1:] == ["--restore"]:  # undo a stopped run's mutant without starting another (lane QG)
        restore_backup()
        print("restored" if not BACKUP.exists() else "backup still present", flush=True)
        return
    if "--impact" not in sys.argv[1:]:
        tsdb.lower_lane_priority()  # the rebuilds and test runs of a mutation run in a lane
    ap = argparse.ArgumentParser()
    ap.add_argument("mutants", nargs="*", help="json list(s) of mutants; several run as one list, numbered across them")
    ap.add_argument("--filter", action="append",
                    help="`auto` (the default when omitted): the test files that reach each mutated function or file "
                         "(tools/testselect.py auto_filter); else a test-name substring or a tests/ file stem (`.cpp` optional), as difftest.ps1 -Filter; "
                         "several: comma-separated or the flag repeated (joined with commas: one filter for the reach "
                         "check and every run); `@file` (test names, one per line) only alone")
    ap.add_argument("--timeout", type=int, default=180,
                    help=f"upper bound in seconds per test run; each mutant gets {TIMEOUT_FACTOR}x the clean run's time "
                         f"(at least {TIMEOUT_FLOOR}s) up to this")
    ap.add_argument("--jobs", type=int, default=None,
                    help="runner processes per test run (difftest.exe --jobs; default 1-2 for small targeted "
                         "filters/batches, else half the logical processors, at most a lane's share while other builds "
                         "are active (tools/activebuilds.py), capped to 2 during checkpoint validation "
                         "difftest); 1 runs one process, as before")
    ap.add_argument("--log", help="also append each result line to this file as it is known (follow a background run); an earlier run's `MUTATE DONE` in it is rewritten first, so the marker always means this run; refused (exit 2) for a log a stamp run already records, which would change its checked digest")
    ap.add_argument("--no-schemata", action="store_true",
                    help="build once per mutant, as before; by default eligible src/ .cpp mutants (two or more) share "
                         "one build behind a runtime selector (tools/mutate_schemata.py), the rest stay classic")
    ap.add_argument("--check", action="store_true",
                    help="only check that every mutant's edits match exactly once and that each mutant's --filter "
                         "selects a test that can reach it (nothing built or run)")
    ap.add_argument("--read-only", action="store_true",
                    help="with --check: take no lock and write nothing (no restore of a stopped run's mutant)")
    ap.add_argument("--force-filter", action="store_true",
                    help="run even when the filter selects no test that can reach a mutated function or file (the "
                         "output says FORCED; the report must say why the tests reach the code)")
    ap.add_argument("--adapter-exception", metavar="REASON",
                    help="allow targets no selected test reaches when every one of them is a hook adapter (a forwarding "
                         "thunk only a hook calls); any other unreached target still stops. Recorded as FORCED, as "
                         "--force-filter is")
    ap.add_argument("--selective", action=argparse.BooleanOptionalAction, default=None,
                    help="build and run the mutants in build-sel/, with only the test files the filters need; the default in a "
                         "worktree that has no build/Release/difftest.exe. --no-selective: the whole runner")
    ap.add_argument("--no-narrow", action="store_true",
                    help="run every mutant on its whole filter at once, not on the tests that reach its function first")
    ap.add_argument("--discovery", action="store_true",
                    help="run mutants that no frozen plan pins, to find test gaps before the freeze: their results are "
                         "marked and never count at --final (refused for a mutant a plan pins)")
    ap.add_argument("--schemata-crosscheck", nargs="?", const=5.0, type=float, metavar="PCT",
                    help="also build this percentage (default 5, at least one mutant) of the mutants in mutate_schemata.py's "
                         "NEW_FORMS as classic, and fail when an outcome differs")
    ap.add_argument("--short-timeout-retry", action="store_true",
                    help="after a first timeout in a schemata build, also run the mutant again at the short timeout and "
                         "record what that says beside the full retry's verdict, which alone counts")
    ap.add_argument("--freeze-plan", action="store_true",
                    help="check the mutants, then pin them as a plan revision in the stamp: every one then needs a "
                         "fresh result (nothing built or run)")
    ap.add_argument("--plan-rerun", action="store_true",
                    help="list the expected mutants without a fresh result, with reasons, and write them to --out")
    ap.add_argument("--rerun-affected", action="store_true", help="--plan-rerun, then run the list it wrote")
    ap.add_argument("--out", help="the list --plan-rerun / --rerun-affected writes (default build/mutate-rerun.json)")
    ap.add_argument("--reconcile", action="append",
                    help="stop expecting removed or replaced mutants: ids (6+ characters) or names, comma-separated, "
                         "or `gone`; needs --reason")
    ap.add_argument("--impact", action="store_true",
                    help="read-only preview of recorded v4 mutants whose source or dependency set intersects the given "
                         "repo-relative paths (and/or files changed vs --base)")
    ap.add_argument("--base", help="with --impact: include files changed since merge-base with REF")
    ap.add_argument("--reason", help="why (--reconcile); kept in the stamp and listed by the gates")
    ap.add_argument("--disposition", choices=evidence.DISPOSITIONS,
                    help="with --reconcile: superseded (its old text is gone), equivalent (no test can tell it apart), "
                         "unbuildable (its last result is a failed build and no rewrite makes sense), ub_only (it differs "
                         "by undefined behaviour only) or unresolved; the first two are inferred from the source when "
                         "omitted")
    args = ap.parse_args()
    if args.read_only and not args.check:
        ap.error("--read-only needs --check")
    if args.base and not args.impact:
        ap.error("--base needs --impact")
    if args.adapter_exception is not None and not args.adapter_exception.strip():
        ap.error("--adapter-exception needs a reason")
    if args.disposition and not args.reconcile:
        ap.error("--disposition needs --reconcile")
    modes = [flag for flag, on in (("--freeze-plan", args.freeze_plan), ("--plan-rerun", args.plan_rerun),
                                   ("--rerun-affected", args.rerun_affected), ("--reconcile", args.reconcile),
                                   ("--impact", args.impact)) if on]
    if len(modes) > 1 or (modes and args.check):
        ap.error(f"{' and '.join(modes + (['--check'] if args.check else []))} can't be combined")
    if args.discovery and (modes or args.check):
        ap.error(f"--discovery runs mutants: it can't be combined with {(modes or ['--check'])[0]}")
    if args.schemata_crosscheck is not None and not 0 < args.schemata_crosscheck <= 100:
        ap.error("--schemata-crosscheck needs a percentage above 0 and at most 100")
    if args.schemata_crosscheck is not None and args.no_schemata:
        ap.error("--schemata-crosscheck has nothing to check with --no-schemata")
    if args.impact:
        paths = list(args.mutants)
        try:
            if args.base:
                paths += _changed_paths_from_base(ROOT, args.base)
            if not paths:
                ap.error("--impact needs at least one path or --base REF")
            report = impact_report(ROOT, paths)
        except (OSError, ValueError, subprocess.CalledProcessError) as e:
            print(f"can't compute impact preview: {e}", flush=True)
            sys.exit(2)
        for line in format_impact_report(report):
            print(line, flush=True)
        return
    from_stamp = args.plan_rerun or args.rerun_affected or args.reconcile
    if from_stamp and args.mutants:
        ap.error(f"{modes[0]} takes no mutant lists: it works from the stamp")
    if not from_stamp and not args.mutants:
        ap.error("the following arguments are required: mutants")
    if args.reconcile and not (args.reason and args.reason.strip()):
        ap.error("--reconcile needs --reason")
    if args.read_only and BACKUP.exists():
        print("a mutation run is active or stopped here: the sources may hold a mutant (mutate.py --restore)", flush=True)
        sys.exit(3)
    if args.read_only:
        args.log = None
    parts = [p.strip() for f in (args.filter or ["auto"]) for p in f.split(",") if p.strip()]
    if "auto" in parts and len(parts) > 1:
        ap.error("--filter auto can't be combined with other filters")
    if any(p.startswith("@") for p in parts) and len(parts) > 1:
        ap.error("--filter @file can't be combined with other filters (put every test name in the file)")
    if not parts:
        ap.error("--filter is empty")
    args.filter = ",".join(parts)

    if args.log and recorded_log(ROOT, args.log):
        ap.error(f"--log {args.log} is a recorded run's log: guard.py checks its digest, and a wait on it would find that "
                 f"run's MUTATE DONE. Log this run elsewhere, e.g. --log {unrecorded_log(ROOT, args.log)}")

    def append_log(line):
        if args.log:
            with open(args.log, "a", encoding="utf-8") as f:
                f.write(line + "\n")

    def say(line):
        print(line, flush=True)
        append_log(line)
    if args.log and os.path.exists(args.log):  # an earlier run's end marker must not stop this run's wait loop
        with open(args.log, encoding="utf-8") as f:
            earlier = f.read()
        if "MUTATE DONE" in earlier:
            with open(args.log, "w", encoding="utf-8") as f:
                f.write(earlier.replace("MUTATE DONE", "MUTATE done (earlier run)"))
    if not args.read_only:
        restore_backup()
    if args.reconcile:
        try:
            reconcile_stamp(ROOT, [s.strip() for v in args.reconcile for s in v.split(",") if s.strip()],
                            args.reason.strip(), say, disposition=args.disposition)
        except (OSError, ValueError) as e:
            say(f"not reconciled: {e}")
            sys.exit(2)
        return
    if args.plan_rerun or args.rerun_affected:
        out = args.out or str(ROOT / "build" / "mutate-rerun.json")
        try:
            count = plan_rerun(ROOT, out, say)
        except (OSError, ValueError) as e:
            count = None
            say(f"can't plan a rerun: {e}")
        if count is None or (args.rerun_affected and not count):
            say("MUTATE DONE")
            sys.exit(2 if count is None else 0)
        if args.plan_rerun:
            return
        args.mutants = [out]
    try:
        manifest = hashlib.sha1()
        mutants = load_mutants(args.mutants, manifest)
        mutants, repeats = drop_repeats(mutants)
        for note in repeats:
            say(f"duplicate mutant {note}")
    except (OSError, ValueError) as e:
        say(f"can't read the mutants: {e}")
        say("MUTATE DONE")
        sys.exit(2)
    if args.freeze_plan and not mutants:
        say("refused: --freeze-plan requires at least 1 mutant (cannot freeze an empty plan). Nothing was frozen.")
        say("MUTATE DONE")
        sys.exit(2)
    originals, bad = not_applicable(mutants)  # every mutant checked before changing anything
    if bad:
        offenders = len({line.split(":", 1)[0] for line in bad})
        say(f"not applicable: {offenders} of {len(mutants)} mutants (nothing built or run; fix every one listed, then "
            "rerun):\n  " + "\n  ".join(bad))
        say("MUTATE DONE")
        sys.exit(2)
    for line in fanout_report(ROOT, mutants):  # before --check returns: the cost is known before anything is built
        say(line)
    if testselect is None:
        say("can't check which tests reach the mutants: tools/testselect.py needs capstone (run with tools/py)")
        say("MUTATE DONE")
        sys.exit(2)
    # One scan of tests/ for the whole run (about half a minute): every filter is resolved and checked against it.
    scan = testselect.scan_tests(ROOT)
    entries = testselect.load_entries(ROOT)
    # Resolve each mutant's filter (per-mutant "filter" overrides CLI --filter; --filter auto derives per target so
    # fast files never pay for slow test files in a mixed batch). Every distinct filter is statically checked before
    # building (tools/testselect.py).
    per_mutant_targets = [testselect.targets_of([m], ROOT) for m, _ in mutants]
    auto_targets = []
    for (m, _), mt in zip(mutants, per_mutant_targets):
        mf = m.get("filter")
        want_auto = (mf is not None and mf.strip() == "auto") or (mf is None and args.filter == "auto")
        if want_auto:
            for t in mt:
                if t not in auto_targets:
                    auto_targets.append(t)
    auto_map = {}
    if auto_targets:
        missing_any = False
        for t in auto_targets:
            derived, lines = testselect.auto_filter([t], ROOT, tests=scan, entries=entries)
            for line in lines:
                say(line)
            if derived is None:
                missing_any = True
            else:
                auto_map[t] = derived
        if missing_any:
            say("refused: --filter auto found no test for the target(s) above. Nothing was built.")
            say("MUTATE DONE")
            sys.exit(2)
        distinct_auto = list(dict.fromkeys(auto_map.values()))
        if len(distinct_auto) == 1:
            say(f"--filter auto: {distinct_auto[0]}")
        else:
            say(f"--filter auto: {len(distinct_auto)} per-target filter(s): {'; '.join(distinct_auto)}")

    given_filters = []  # each mutant's filter as given (`auto` or names), for the evidence
    for m, _ in mutants:
        mf = m.get("filter")
        given_filters.append(args.filter if mf is None else ",".join(p.strip() for p in mf.split(",") if p.strip()))
    raw_filters = []
    for (m, _), mt in zip(mutants, per_mutant_targets):
        mf = m.get("filter")
        if mf is not None and mf.strip() != "auto":
            raw = ",".join(p.strip() for p in mf.split(",") if p.strip())
        elif mf is None and args.filter != "auto":
            raw = args.filter
        else:
            stems = []
            for t in mt:
                for s in auto_map[t].split(","):
                    if s and s not in stems:
                        stems.append(s)
            raw = ",".join(stems)
        raw_filters.append(raw)

    # Expand globs and file-stem prefixes identically to tools/difftest.ps1 (tools/testfilter.py), once per distinct raw filter.
    expanded_cache = {}
    for raw in dict.fromkeys(raw_filters):
        if raw and not raw.startswith("@"):
            exp = testfilter.expansion(raw, ROOT, prefixes=True)
            for note in exp["notes"]:
                say(f"mutate: {note}")
            if exp["unmatched"]:
                say(f"refused: --filter glob(s) {', '.join(repr(p) for p in exp['unmatched'])} match no tests/ stem or name. Nothing was built.")
                say("MUTATE DONE")
                sys.exit(2)
            expanded_cache[raw] = exp["filter"]
        else:
            expanded_cache[raw] = raw

    mutant_filters = [expanded_cache[raw] for raw in raw_filters]
    filter_targets = {}
    for filt, mt in zip(mutant_filters, per_mutant_targets):
        bucket = filter_targets.setdefault(filt, [])
        for t in mt:
            if t not in bucket:
                bucket.append(t)
    unique_filters = list(filter_targets.keys())

    ok = True
    empty_any = False
    infos = {}
    for filt in unique_filters:
        ok_f, lines, info_f = testselect.check(filt, filter_targets[filt], ROOT, tests=scan, entries=entries)
        for line in lines:
            say(line)
        infos[filt] = info_f
        if not ok_f:
            ok = False
            if info_f.get("empty_parts"):
                empty_any = True
    excepted = False
    if not ok and args.adapter_exception and not empty_any and all(info["selected"] for info in infos.values()):
        blocks = {}
        unreached = list(dict.fromkeys(t for info in infos.values() for t, hits in info["reaching"].items() if not hits))
        real = [t for t in unreached if not evidence.adapter_target(ROOT, t, blocks)]
        excepted = bool(unreached) and not real
        for file, qual in unreached if excepted else real:
            say(f"{'ADAPTER EXCEPTION' if excepted else 'not a hook adapter, so --adapter-exception does not cover it'}: "
                f"{file} {qual or '(outside a function)'}" + (f": {args.adapter_exception.strip()}" if excepted else ""))
    if not ok and not args.force_filter and empty_any:
        say("refused: fix or drop the --filter part(s) above (a part selecting no test leaves its tests out of every "
            "run). Nothing was built.")
        say("MUTATE DONE")
        sys.exit(2)
    if not ok and not args.force_filter and not excepted:
        shown = unique_filters[0] if len(unique_filters) == 1 else ", ".join(unique_filters)
        say(f"refused: --filter {shown!r} selects no test that can reach the code above, so a survivor wouldn't "
            "be one and a kill couldn't be trusted. Use a filter naming the tests listed (several: `--filter A,B` "
            "or `--filter A --filter B`), or --force-filter if you know a test reaches it (say why in your report). Nothing was built.")
        say("MUTATE DONE")
        sys.exit(2)
    forced_by = "--adapter-exception" if excepted else "--force-filter"
    if not ok:
        shown = unique_filters[0] if len(unique_filters) == 1 else ", ".join(unique_filters)
        say("=" * 100)
        say(f"FORCED ({forced_by}): --filter {shown!r} has no test that statically reaches the code above. "
            "Kills and survivors below count only with the report's reason why these tests reach it.")
        say("=" * 100)
    if args.check or args.freeze_plan:
        selected = [[t["name"] for t, _ in infos[filt].get("selected", [])] for filt in mutant_filters]
        for line in plan_preview(mutants, originals, selected, args.no_schemata):
            say(line)
    if args.check:
        print(f"{len(mutants)} mutants applicable", flush=True)
        return
    tree = evidence.Tree(ROOT, scan=scan, entries=entries)
    offered_seed = next((m["screen_seed"] for m, _ in mutants if isinstance(m.get("screen_seed"), str)), None)
    if args.freeze_plan:
        fields, sets = mutant_evidence(tree, mutants, given_filters, per_mutant_targets, mutant_filters)
        names = {filt: sorted(t["name"] for t, _ in infos[filt].get("selected", []) if t["name"])
                 for filt in unique_filters}
        revision = freeze_plan(ROOT, fields, sets, [Path(p).as_posix() for p in args.mutants], manifest.hexdigest(),
                               not ok, names, offered_seed)
        distinct = len({(f["file"], f["id"]) for f in fields})
        say(f"plan revision {revision} frozen: {distinct} mutants"
            + (f" ({len(fields) - distinct} repeat(s) of an id dropped)" if distinct < len(fields) else "")
            + " (nothing built or run)")
        say("next: tools/py -I tools/mutate.py --rerun-affected --log build/<name>.log (runs every planned mutant that has no "
            "result under this plan, those run before the freeze included), then review_packet.py --final")
        say("MUTATE DONE")
        return
    # Freeze first: --final refuses a result no plan governed when it was run, so a full sweep before the freeze is run twice.
    keys = [mutant_record(m, "passed", {}, filt) for (m, _), filt in zip(mutants, mutant_filters)]
    try:
        stamp = evidence.load(ROOT) or {}
    except (OSError, ValueError):
        stamp = {}
    pinned = [k for k in keys if evidence.governing_revision_for_mutant(stamp, k["file"], k["id"]) is not None]
    if args.discovery and pinned:
        say(f"refused: --discovery, but a frozen plan pins {len(pinned)} of these (first: {pinned[0]['file']} "
            f"{pinned[0]['name']}): run them without it. Nothing was built.")
        say("MUTATE DONE")
        sys.exit(2)
    if args.discovery:
        say("DISCOVERY run: these results find gaps and never count at --final; freeze the final list, then run it")
    elif len(pinned) < len(keys):
        say("=" * 100)
        say(f"NOT FROZEN: no frozen plan pins {len(keys) - len(pinned)} of these mutants: a lane's --final will refuse their "
            "results and they must run again. For evidence, in this order:")
        say("    review_packet.py --ready-to-freeze --mutants <list>    what --final will ask for")
        say("    mutate.py <list> --freeze-plan                         pin the list (nothing is built)")
        say("    mutate.py --rerun-affected --log build/<name>.log      run what the plan pins")
        say("To look for gaps before that, use --discovery on a small list. (A coordinator's run needs no plan.)")
        say("=" * 100)
    # The clean run: each distinct filter must select tests that pass unmutated (else every mutant counts as killed),
    # and its time sets the timeout for mutants using that filter.
    watch = SourceWatch(ROOT, originals)  # what the run starts with; checked after the clean run and every mutant
    selected = {test["file"] for filt in unique_filters for test, _ in infos[filt].get("selected", []) if test.get("file")}
    test_hashes = {Path(name).as_posix(): _digest(ROOT / name) for name in sorted(selected) if (ROOT / name).exists()}
    stamp_headers = header_hashes(ROOT, [*(os.path.relpath(p, ROOT) for p in originals), *test_hashes])
    errors = first_build(unique_filters, wants_selective(args.selective), say)
    if errors:
        say(f"the unmutated source doesn't build: {errors[0][:100]}")
        say("MUTATE DONE")
        sys.exit(2)
    reg_stems = None
    timeouts, clean_seconds = {}, {}
    full, jobs_for = {}, {}  # filter -> the limit of a timeout's repeat; -> runner processes, if not effective_jobs
    selected_counts = {filt: len(infos[filt].get("selected", [])) for filt in unique_filters}
    effective_jobs, job_notices = resolve_jobs(
        args.jobs, mutants=mutants, unique_filters=unique_filters, selected_counts=selected_counts
    )
    for notice in job_notices:
        say(notice)
    own_jobs = {} if args.jobs is None else {"limited": False}  # a given --jobs is kept, whatever else is active
    clean_retries = []

    def clean_run(filt, jobs, what):
        """run_tests of unmutated code: (outcome, detail, tests, seconds). One that times out over several runner processes
        is repeated once in a single one, which needs far less of a busy machine; passing only there, it stays so."""
        full[filt] = float(args.timeout)
        start = time.time()
        outcome, detail, ran = run_tests(filt, args.timeout, jobs=jobs, **own_jobs)
        if outcome == "timeout" and jobs > 1:
            limit = SEQUENTIAL_FACTOR * float(args.timeout)
            say(f"RETRY: the clean run of {what} timed out after {args.timeout:.0f}s with --jobs {jobs}; once more with --jobs 1 "
                f"(at most {limit:.0f}s). {detail}")
            retry = {"filter": filt, "jobs": jobs, "limit_s": round(float(args.timeout), 1), "retry_jobs": 1,
                     "retry_limit_s": round(limit, 1), **({"hang": ran["hang"]} if ran.get("hang") else {})}
            start = time.time()
            outcome, detail, ran = run_tests(filt, limit, jobs=1, limited=False)
            clean_retries.append({**retry, "outcome": outcome})
            say(f"RETRY: the clean run of {what} {outcome} with --jobs 1"
                + ("; its mutants run with --jobs 1 too" if outcome == "passed" else ""))
            jobs, full[filt] = 1, limit
        jobs_for[filt] = jobs
        return outcome, detail, ran, time.time() - start

    for filt in unique_filters:
        outcome, detail, ran, clean = clean_run(filt, effective_jobs, f"--filter {filt!r}")
        if outcome != "passed":
            say(f"clean run {outcome} ({detail}): --filter {filt!r} must select passing tests; stopped (nothing counted)")
            if outcome != "no tests":
                say(f"failing in the clean run: {failing_tests(outcome, ran)}")
            say("MUTATE DONE")
            sys.exit(2)
        t_lim = mutant_timeout(clean, full[filt])
        timeouts[filt], clean_seconds[filt] = t_lim, clean
        expected = {t["name"] for t, _ in infos[filt].get("selected", []) if t["name"]}
        missing = sorted(expected - set(ran.get("ran", [])))
        prefix = f"[{filt}] " if len(unique_filters) > 1 else ""
        say(f"{prefix}clean run passed in {clean:.0f}s ({len(ran.get('ran', []))} tests ran): each mutant's run times out after {t_lim:.0f}s"
            + (f"; selected by the static scan but not run: {', '.join(missing[:5])}{' ...' if len(missing) > 5 else ''}"
               if missing and ran.get("ran") else ""))
        # Each part of the filter must have run a test (the static check above can't see names built at run time; a part
        # that selects nothing leaves its tests out silently).
        if ran.get("ran"):
            if reg_stems is None:
                reg_stems = testselect.registering_stems(ROOT, scan)
            unmatched = unmatched_parts(filt, ran["ran"] + ([ran["died"]] if ran.get("died") else []), reg_stems)
            if unmatched:
                say(f"--filter part(s) {', '.join(repr(p) for p in unmatched)} selected no test in the clean run (no test "
                    "name contains it, no tests/ file with that stem registers tests): fix or drop it; stopped (nothing "
                    "counted)")
                say("MUTATE DONE")
                sys.exit(2)
    narrow = {} if args.no_narrow else narrow_plan(per_mutant_targets, mutant_filters, infos, entries, clean_seconds)
    narrow_filters = {}  # (filter, names) -> the @file filter
    for key in dict.fromkeys(narrow.values()):
        filt, names = key
        listed = f"build/mutate-narrow/{len(narrow_filters) + 1}.txt"
        (ROOT / listed).parent.mkdir(parents=True, exist_ok=True)
        (ROOT / listed).write_text("\n".join(names) + "\n", encoding="utf-8")
        narrow_filters[key] = None
        jobs = narrow_jobs(len(names), jobs_for[filt]) if args.jobs is None else jobs_for[filt]
        outcome, detail, ran, clean = clean_run("@" + listed, jobs, f"{len(names)} narrowed test(s)")
        if outcome != "passed":  # they pass among the filter's tests: something they need runs before them there
            say(f"narrowing: {len(names)} test(s) of {filt!r} don't pass on their own ({outcome}: "
                f"{failing_tests(outcome, ran)}); their mutants run the whole filter")
        elif clean * NARROW_FACTOR <= clean_seconds[filt]:
            narrow_filters[key] = "@" + listed
            timeouts["@" + listed] = mutant_timeout(clean, full["@" + listed])
            clean_seconds["@" + listed] = clean
    narrow = {i: (narrow_filters[key], key[1]) for i, key in narrow.items() if narrow_filters[key]}
    if narrow:
        say(f"narrowing: {len(narrow)}/{len(mutants)} mutants first run only the tests that reach their function "
            f"({len({f for f, _ in narrow.values()})} set(s)); a survivor then runs its whole filter")
    fields, sets = mutant_evidence(tree, mutants, given_filters, per_mutant_targets, mutant_filters)
    if not stop_if_changed(watch, say, ", during the clean run"):
        sys.exit(2)
    stamp = _stamp_to_extend(ROOT)
    if lock_screen(stamp, fields, offered_seed):  # on disk before any mutant is built
        evidence.save(ROOT, {**stamp, "version": STAMP_VERSION}, keep_mtime=True)
    BACKUP.parent.mkdir(exist_ok=True)
    BACKUP.write_text(json.dumps({str(p): d.decode("utf-8") for p, d in originals.items()}), encoding="utf-8")
    records = {}
    notes = {}  # plan_schemata's: each mutant's schemata form, or why it is classic
    run_id = uuid.uuid4().hex
    save_errors = set()
    totals = {"build": 0.0, "test": 0.0}

    def save_results(partial=True):
        """The results so far into the stamp: after every mutant, so that whatever ends the run loses none of them."""
        done = sorted(records)
        rows = [records[i] for i in done]
        counts = evidence.outcome_counts(rows)
        survived, invalid = counts["survived"], counts["invalid"]
        unattributed = counts["no_test_named"] + counts["infra_error"]
        pending = [{key: f[key] for key in ("file", "id", "name")} for i, f in enumerate(fields) if i not in records]
        try:
            write_stamp(ROOT, originals, test_hashes, args.log, len(rows), len(rows) - survived - invalid - unattributed,
                        survived, invalid, manifest_sha1=manifest.hexdigest(), filters=[mutant_filters[i] for i in done],
                        forced=not ok, headers=stamp_headers, mutants=rows, sets=sets, run_id=run_id,
                        pending=pending if partial else None, discovery=args.discovery,
                        timeouts=timeout_counts(rows, clean_retries))
        except OSError as exc:  # a reader has the file open, or the disk is full: the next save has these results too
            if str(exc) not in save_errors or not partial:
                print(f"warning: could not write build/.mutate-stamp.json: {exc}", flush=True)
            save_errors.add(str(exc))

    def finish(i, outcome, detail, tests, filt, build_s, test_s, how=""):
        """Count mutant i's result and print its line: (outcome, total s: build s, test s[, schemata])."""
        m, where = mutants[i]
        verdict = {"passed": "SURVIVED", "build error": "INVALID", **UNATTRIBUTED_VERDICTS}.get(outcome, "killed")
        form, why = notes.get(i, (None, ""))
        records[i] = {**fields[i], **mutant_record(m, outcome, tests, filt), "mode": "schemata" if how else "classic",
                      "build_s": round(build_s, 1), "test_s": round(test_s, 1),
                      **({"form": form} if how else {"classic_reason": why} if why else {}),
                      **({"discovery": True} if args.discovery else {}), **tests.get("shadow", {}),
                      **({"timeout_retries": tests["timeout_retries"]} if tests.get("timeout_retries") else {}),
                      **({"hang": tests["hang"]} if tests.get("hang") else {})}
        if records[i].get("full_verdict"):
            how += f", {shadow_text(records[i])}"
        if tests.get("narrow"):
            records[i]["narrow_tests"] = list(tests["narrow"])
            how += f", {len(tests['narrow'])} of {selected_counts[filt]} tests"
        by = f" <- {killed_by(outcome, tests)}" if verdict == "killed" else f" :: {detail}" if verdict != "SURVIVED" and detail else ""
        say(f"{i + 1:2}. [{where}] {verdict:8} ({outcome}, {build_s + test_s:.0f}s: build {build_s:.0f}s, test {test_s:.0f}s{how}) "
            f"{records[i]['display']}{by}")
        if outcome == "timeout" and detail:
            say(f"    timeout: {detail}")
        save_results()

    def run_filter(filt, k=None):
        """run_tests under the filter's timeout. A timeout there is repeated once, at the full limit and with one runner
        process, and only the repeat's outcome counts. k: the schemata id."""
        extra = {} if k is None else {"mutant_id": k}
        jobs, cap = jobs_for.get(filt, effective_jobs), timeouts[filt]
        outcome, detail, tests = run_tests(filt, cap, jobs=jobs, **own_jobs, **extra)
        shadow, retry = {}, None
        if outcome == "timeout" and (jobs > 1 or cap < full[filt]):
            if k and cap < full[filt]:  # only a schemata build can run the unmutated code beside the mutant's
                shadow = timeout_control(filt, k, jobs)
            # The short timeout gives false kills under load (other builds, lanes), and shards need several processors at
            # once: a timeout counts only once the tests, in one process, also time out with all the time they may need.
            limit = retry_limit(clean_seconds[filt], jobs, full[filt])
            retry = {"filter": filt, "jobs": jobs, "limit_s": round(cap, 1), "retry_jobs": 1, "retry_limit_s": round(limit, 1),
                     **({"hang": tests["hang"]} if tests.get("hang") else {})}
            say(f"RETRY: {'mutant ' + str(k) if k else 'baseline' if k == 0 else 'the mutant'} timed out after {cap:.0f}s with "
                f"--jobs {jobs}; once more with --jobs 1 (at most {limit:.0f}s) before it counts. {detail}")
            start = time.time()
            outcome, detail, tests = run_tests(filt, limit, jobs=1, limited=False, **extra)
            retry["outcome"] = shadow_verdict(outcome)
            if shadow and "shadow_short_verdict" not in shadow:
                late = outcome == "timeout" or time.time() - start > cap
                shadow.update(shadow_short_verdict="timeout" if late else shadow_verdict(outcome),
                              shadow_how="derived" if jobs == 1 else "derived from --jobs 1")
        if outcome in UNATTRIBUTED_VERDICTS:  # the machine's, often: only a second one like it is the mutant's result
            outcome, detail, tests = run_tests(filt, retry["retry_limit_s"] if retry else full[filt],
                                               jobs=1 if retry else jobs, limited=False, **extra)
            if retry:
                retry["outcome"] = shadow_verdict(outcome)
        if shadow:
            tests = {**tests, "shadow": {**shadow, "full_verdict": shadow_verdict(outcome)}}
        if retry:
            tests = {**tests, "timeout_retries": [retry]}
            if k == 0:
                clean_retries.append(retry)
        return outcome, detail, tests

    def timeout_control(filt, k, jobs):
        """What a first timeout of mutant k is measured with: the same tests in the same build with no mutant active, and
        with --short-timeout-retry the mutant again at the short timeout. Data only: run_filter's full retry decides."""
        cap, clean = timeouts[filt], clean_seconds[filt]
        start = time.time()
        outcome, _, _ = run_tests(filt, cap, jobs=jobs, **own_jobs, mutant_id=0)
        took = time.time() - start
        out = {"timeout_cap_s": round(cap, 1), "timeout_clean_s": round(clean, 2), "timeout_control_s": round(took, 2),
               "timeout_control_ok": outcome == "passed" and took <= CONTROL_FACTOR * clean}
        if args.short_timeout_retry:
            again, _, _ = run_tests(filt, cap, jobs=jobs, **own_jobs, mutant_id=k)
            out.update(shadow_short_verdict=shadow_verdict(again), shadow_how="run")
        return {**out, "shadow_overhead_s": round(time.time() - start, 2)}

    def run_mutant(i, k=None):
        """(outcome, detail, tests, test seconds) of run_filter for mutant i: its narrow set first, and the whole filter
        unless that killed it. Assumes tests are independent of earlier tests in the whole filter (checked by the narrow
        clean run passing); --no-narrow disables. The seconds leave out what only measured a timeout."""
        start, overhead, first, retries = time.time(), 0.0, {}, []
        if i in narrow:
            filt, names = narrow[i]
            outcome, detail, tests = run_filter(filt, k)
            first, retries = tests.get("shadow", {}), tests.get("timeout_retries", [])
            overhead += first.get("shadow_overhead_s", 0)
            if outcome not in ("passed", "no tests"):
                return outcome, detail, {**tests, "narrow": names}, max(0.0, time.time() - start - overhead)
        outcome, detail, tests = run_filter(mutant_filters[i], k)
        shadow = tests.get("shadow", {})
        overhead += shadow.get("shadow_overhead_s", 0)
        # One measurement per mutant is kept: the later one, unless only the narrow set's shows a disagreement.
        kept = first if first and (not shadow or shadow_disagrees(first) and not shadow_disagrees(shadow)) else shadow
        if kept:
            tests = {**tests, "shadow": {**kept, "shadow_overhead_s": round(overhead, 2)}}
        if retries:
            tests = {**tests, "timeout_retries": [*retries, *tests.get("timeout_retries", [])]}
        return outcome, detail, tests, max(0.0, time.time() - start - overhead)

    def stop_no_tests(filt):
        say(f"--filter {filt!r} selects no test: stopped (nothing counted)")
        say("MUTATE DONE")
        sys.exit(2)  # finally restores the sources

    def check_untouched(where):
        """Stop (naming the files) when something else wrote a mutated source between mutants."""
        changed = [p for p, d in originals.items() if p.read_bytes() != d]
        if changed:
            for p in changed:
                originals[p] = p.read_bytes()  # theirs is the newer work: finally leaves it in place
            say(f"stopped: changed on disk during the run (not by mutate.py) {where}: "
                f"{', '.join(str(p) for p in changed)} (left as they are now); rerun when nothing else edits this "
                "checkout.")
            say("MUTATE DONE")
            sys.exit(2)

    def restore_originals():
        for path, data in originals.items():
            if path.read_bytes() != data:
                write_retrying(path, data)
            os.utime(path, None)  # a fresh time: the next build recompiles it (the restore must never look older)

    def build_mutated(what, **kinds):
        """build() of sources with a mutant (or a batch) applied: the errors that are its own. A machine's error is tried
        once more (a file can be held for a moment), then ends the run: going on would call every mutant invalid."""
        errors = build()
        machine = infrastructure_errors(errors, **kinds)
        if machine and not any(NO_SPACE.search(e) for e in machine):
            time.sleep(INFRASTRUCTURE_RETRY_S)
            errors = build()
            machine = infrastructure_errors(errors, **kinds)
        if machine:
            say(f"stopped: the build of {what} failed for the machine's reasons, not a mutant's: {machine[0].strip()[:200]}")
            say("this mutant or batch has no result (those finished before it are kept); free the space, memory or file "
                "it names, then rerun")
            say("MUTATE DONE")
            sys.exit(2)  # finally restores the sources
        return errors

    def build_schemata(members, plans):
        """Apply and build the mutants `members` together: (errors, {path: bytes written}, {path: [(line range, mutant)]}).
        A mutated file none of them is in goes back to its original, and a file already as wanted is left alone, so only
        what changed since the last build is compiled."""
        by_file = {}
        for i in members:
            for plan in plans[i]:
                by_file.setdefault(ROOT / mutants[i][0]["file"], []).append((plan, i))
        written, mapping = {}, {}
        for path, items in by_file.items():
            items.sort(key=lambda it: it[0][0])
            ranges, text = mutate_schemata.render(originals[path].decode("utf-8"), [pl for pl, _ in items])
            written[path] = text.encode("utf-8")
            mapping[path] = [(rng, i) for rng, (_, i) in zip(ranges, items)]
        for path, data in originals.items():
            if path.read_bytes() != written.get(path, data):
                write_retrying(path, written.get(path, data))
        return build_mutated(f"a schemata batch of {len(members)}"), written, mapping

    def schemata_batch(batch):
        """Run one schemata batch [(mutant index, plans)], with a single build when it compiles; returns the indices that
        must go to the classic queue instead. Those blamed for a compile error leave the batch; when no mutant can be
        blamed, the batch is halved until the parts compile (a bounded number of times). A failed baseline ends the run."""
        plans = dict(batch)
        groups, classic_ids = [sorted(plans)], []
        halvings = max(2, (len(batch) + 3) // 4)  # at most about half the builds the classic queue would need
        build_s = 0.0
        while groups:
            members = groups.pop(0)
            if len(members) < 2:
                classic_ids += members
                continue
            start = time.time()
            errors, written, mapping = build_schemata(members, plans)
            took = time.time() - start
            totals["build"] += took
            build_s += took
            if not errors:
                run_schemata(members, written, build_s)
                build_s = 0.0
                continue
            blamed, suspects = mutate_schemata.blame(errors, mapping, ROOT)
            if not blamed and len(suspects) == 1:
                blamed = suspects
            if blamed:
                say(f"schemata: {len(blamed)} of {len(members)} mutants don't compile in the batch ({errors[0][:160]}); "
                    "they go to the classic queue")
                classic_ids += sorted(blamed)
                groups.insert(0, [i for i in members if i not in blamed])
            elif halvings:
                halvings -= 1
                halves = mutate_schemata.bisect(members, suspects)
                say(f"schemata: no mutant's own lines hold the error ({errors[0][:160]}); {len(members)} mutants halved "
                    f"into {len(halves[0])} and {len(halves[1])}")
                groups[:0] = halves
            else:
                say(f"schemata: {len(members)} mutants still don't compile together ({errors[0][:160]}); they go to the "
                    "classic queue")
                classic_ids += members
        restore_originals()
        return sorted(classic_ids)

    def run_schemata(members, written, build_s):
        """The baseline and every mutant of a compiled batch (`written`: its files as built), then the sources back."""
        share = build_s / len(members)
        for filt in dict.fromkeys(mutant_filters[i] for i in members):  # the unmutated branch must pass first
            start = time.time()
            outcome, detail, tests = run_filter(filt, 0)
            totals["test"] += time.time() - start
            if outcome == "no tests":
                stop_no_tests(filt)
            if outcome != "passed":
                say(f"schemata: baseline (mutant id 0, no mutant active) {outcome} ({detail[:80]}) under --filter {filt!r}")
                say(f"failing in the baseline: {failing_tests(outcome, tests)}")
                say("stopped (nothing counted from this batch): these tests passed in the clean run, so they are flaky or the schemata "
                    "build differs (e.g. stack/layout UB); `--no-schemata` tells them apart. Fix them (or leave them "
                    "out of the filter), then rerun.")
                say("MUTATE DONE")
                sys.exit(2)  # finally restores the sources
        for listed, names in dict.fromkeys(narrow[i] for i in members if i in narrow):
            # A kill on a narrowed set counts as it is, so this build must pass that very set with no mutant active.
            start = time.time()
            outcome, detail, tests = run_filter(listed, 0)
            totals["test"] += time.time() - start
            if outcome != "passed":
                users = [i for i in members if narrow.get(i) == (listed, names)]
                say(f"schemata: {len(names)} narrowed test(s) don't pass at mutant id 0 ({outcome}: "
                    f"{failing_tests(outcome, tests)}); their {len(users)} mutant(s) run the whole filter")
                for i in users:
                    del narrow[i]
        say(f"schemata: {len(members)} mutants in one build ({build_s:.0f}s, {share:.1f}s each)")
        for i in members:
            filt = mutant_filters[i]
            outcome, detail, tests, test_s = run_mutant(i, i + 1)
            totals["test"] += test_s
            if outcome == "no tests":
                stop_no_tests(filt)
            for path, data in written.items():
                theirs = path.read_bytes()
                if theirs != data:  # someone else wrote the mutated file while the batch was applied
                    aside = BACKUP.parent / "mutate-conflict" / path.name
                    aside.parent.mkdir(parents=True, exist_ok=True)
                    aside.write_bytes(theirs)
                    restore_originals()
                    say(f"stopped: {path.name} was changed by someone else while the schemata batch was applied (their "
                        f"copy: {aside}); restored to the original. Mutant {i + 1} not counted; rerun when nothing else "
                        "edits this checkout.")
                    say("MUTATE DONE")
                    sys.exit(2)
            if not stop_if_changed(watch, say, f", before mutant {i + 1} was counted"):
                sys.exit(2)
            finish(i, outcome, detail, tests, filt, share, test_s, ", schemata")
        restore_originals()

    schemata_done = set()
    classic = list(range(len(mutants)))
    batches = [] if args.no_schemata else plan_schemata(originals, mutants, notes)
    if batches:
        eligible = sum(len(b) for b in batches)
        classic_count = len(mutants) - eligible
        say(f"schemata: {eligible}/{len(mutants)} mutants eligible in {len(batches)} build(s), "
            f"{classic_count} classic")
        if classic_count > 25:
            say(f"note: {classic_count} classic mutants require separate builds (~{classic_count * 18 // 60} min); "
                f"take mutgen.py's light list, not --full, and avoid redundant table-row/constexpr edits where possible")
    finished = False
    try:
        for batch in batches:
            check_untouched("before a schemata batch")
            schemata_done.update(i for i, _ in batch)
            for i in schemata_batch(batch):
                schemata_done.discard(i)
        classic = [i for i in classic if i not in schemata_done]
        if batches:
            say(f"schemata: {len(schemata_done)}/{len(mutants)} mutants ran in {len(batches)} planned build(s), "
                f"{len(classic)} classic")
        twice = crosscheck_sample([i for i in sorted(schemata_done) if notes[i][0] in mutate_schemata.NEW_FORMS],
                                  args.schemata_crosscheck, fields)
        if args.schemata_crosscheck is not None:
            say(f"crosscheck: {len(twice)} of the mutants in the newer schemata forms are built as classic too")
        disagreed = []
        for i in [*classic, *twice]:
            m, where = mutants[i]
            check_untouched(f"before mutant {i + 1}")
            path = ROOT / m["file"]
            mutated = apply(originals[path].decode("utf-8"), m).encode("utf-8")
            write_retrying(path, mutated)
            start = time.time()
            errors = build_mutated(f"mutant {i + 1}", may_edit_includes=True)
            build_s = time.time() - start
            tests = {}
            filt = mutant_filters[i]
            test_s = 0.0
            if errors:
                outcome, detail = "build error", errors[0][:100]
            else:
                outcome, detail, tests, test_s = run_mutant(i)
            totals["build"] += build_s
            totals["test"] += test_s
            if outcome == "no tests":
                stop_no_tests(filt)
            theirs = path.read_bytes()
            if theirs != mutated:  # someone else wrote the mutated file while its mutant was applied: keep their copy
                aside = BACKUP.parent / "mutate-conflict" / path.name
                aside.parent.mkdir(parents=True, exist_ok=True)
                aside.write_bytes(theirs)
            write_retrying(path, originals[path])
            os.utime(path, None)  # a fresh time: the next build recompiles it (the restore must never look older)
            if theirs != mutated:
                say(f"stopped: {m['file']} was changed by someone else while mutant {i + 1} was applied (their copy: "
                    f"{aside}); restored to the original. Mutant {i + 1} not counted; rerun when nothing else edits "
                    "this checkout.")
                say("MUTATE DONE")
                sys.exit(2)
            if not stop_if_changed(watch, say, f", before mutant {i + 1} was counted"):
                sys.exit(2)
            if i in twice:
                form, shared, alone = notes[i][0], records[i], mutant_record(m, outcome, tests, filt)
                if evidence.kill_class(shared) == evidence.kill_class(alone):
                    shared["crosscheck"] = {"outcome": alone["outcome"], "build_s": round(build_s, 1), "test_s": round(test_s, 1)}
                    say(f"crosscheck: {shared['display']} ({form}): {shared['outcome']} as classic too")
                    save_results()
                    continue
                disagreed.append(i)
                say(f"CROSSCHECK DISAGREES: {shared['display']} ({form}): {evidence.kill_class(shared)} in the shared build, "
                    f"{evidence.kill_class(alone)} as classic, which is kept")
                notes[i] = (None, f"crosscheck disagreed with the schemata form {form}")
            finish(i, outcome, detail, tests, filt, build_s, test_s)
        if disagreed:
            doubted = [i for i, r in records.items() if r.get("form") in mutate_schemata.NEW_FORMS and "crosscheck" not in r]
            for i in doubted:
                del records[i]
            save_results()
            say(f"stopped: a newer schemata form behaves unlike a classic build for {len(disagreed)} mutant(s): a bug in "
                f"tools/mutate_schemata.py, so the {len(doubted)} unchecked result(s) of those forms are dropped; run them with "
                "--no-schemata")
            say("MUTATE DONE")
            sys.exit(2)
        finished = True
    finally:
        for path, data in originals.items():
            if path.read_bytes() != data:
                write_retrying(path, data)
                os.utime(path, None)
        BACKUP.unlink(missing_ok=True)
        errors = rebuild_runner()
        if errors:
            say(f"WARNING: the restored sources don't build difftest.exe with its link checks: {errors[0][:200]}")
        if records and not finished:
            print(f"kept {len(records)} of {len(mutants)} results in build/.mutate-stamp.json (a partial run); for the "
                  "rest: --rerun-affected with a frozen plan, else the same list again", flush=True)
    summary, counted = evidence.outcome_counts(records.values()), timeout_counts(records.values(), clean_retries)
    survived, invalid = summary["survived"], summary["invalid"]
    unattributed = summary["no_test_named"] + summary["infra_error"]
    killed = len(mutants) - survived - invalid - unattributed
    say("note: restored sources were touched -- rebuild ts2host before running status.py --check")
    say(f"{len(mutants)} mutants, {killed} killed, {survived} survived, {invalid} invalid (didn't build); "
        f"build {totals['build']:.0f}s, test {totals['test']:.0f}s"
        + (f"; of the kills {summary['timeout']} timed out, {summary['crash']} died in a test"
           if summary["timeout"] or summary["crash"] else "")
        # mergelane.sh takes the last `N timed out` of this line for the timeout kills: these words must not look like it
        + (f"; retried with --jobs 1 after a timeout: {counted['retried']}, {counted['cleared']} of them with another result"
           if counted and counted["retried"] else "")
        + (f"; {unattributed} UNATTRIBUTED (exit code only, no test named: not kills)" if unattributed else "")
        + (f"; FORCED filter ({forced_by}): no selected test statically reaches the mutated code" if not ok else ""))
    append_log("MUTATE DONE")
    save_results(partial=False)
    print("MUTATE DONE", flush=True)
    sys.exit(1 if survived or invalid or unattributed else 0)


if __name__ == "__main__":
    # One mutation run (or validation, or deploy) per checkout at a time: a second run would restore or overwrite the
    # first's mutant mid-run (tools/checkout_lock.py; the lock lives in this checkout's build/).
    try:
        read_only = "--read-only" in sys.argv[1:] or "--impact" in sys.argv[1:]  # writes nothing, so it needs no lock
        with contextlib.nullcontext() if read_only else checkout_lock.held("mutate.py " + " ".join(sys.argv[1:])):
            main()
    except RuntimeError as e:
        if not str(e).startswith("checkout busy"):
            raise
        print(e, flush=True)
        sys.exit(3)
