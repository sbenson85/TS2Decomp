"""Mutant evidence v4: the one evaluator tools/mutate.py, tools/guard.py and tools/review_packet.py share, so they agree
about which mutant results are still good. build/.mutate-stamp.json holds:

  runs        one per mutate.py run. A v4 run's mutants each record their edits, the mutated file's hash ("source"), the
              filter as given ("raw": `auto` or a filter), its targets, the test files it selected, an input set id, and
              the governing frozen plan revision ("plan_revision", or None if run before freezing)
              A run saves its results as it goes: while it runs, or once something ended it early, its entry is "partial"
              ("pending": the mutants it had yet to run; "log_bytes": how much of the log log_sha1 covers). What it
              recorded counts like any other result
  sets        input set id -> {file: SHA-1 of its bytes}: those test files, the headers they and the mutated file
              include, what every test run shares (harness/, host/shared/, the precompiled header, the build inputs),
              and what a generated header the closure includes is made from
  plans       revisions written by `mutate.py --freeze-plan`: the mutants a lane pinned as its evidence
  reconciled  mutants explicitly taken out of what is expected (`mutate.py --reconcile`), with reason and disposition
              (`superseded`, `equivalent`, `unbuildable`, `ub_only`, or `unresolved`)

A result's outcome is `killed` (a test failed, or the runner died in a named test: kill_class says which), `timeout`,
`survived`, `invalid` (doesn't build), or one no test is named for: `no_test_named` and `infra_error` (mutate.py). Those two
credit nothing and block until a rerun of the mutant has a result. Every report names timeouts and crashes beside the
kills (kill_text), so that a sweep of hangs doesn't read like one of failed comparisons.

Expected are the mutants of every plan revision and of every v4 run (the runs are an implicit plan), less the reconciled
ones (until a later plan revision names them again) and less an unplanned unbuildable one replaced by a buildable one of
the same name and site. Each needs a fresh result: its latest v4 record at the current source, input set, filter and
test selection. A partial refresh after an edit therefore leaves the rest stale. Stamps of v1-v3 have no such records;
their readers keep the old per-run rules.

Policy gates enforced here (Review #4 ratification, notes/decisions.md 2026-12-21):
  1. Pre-sweep frozen plan governance: fresh kills must be governed by a frozen plan revision (detecting post-hoc
     freezes where runs predate freezing), while supplemental plan revisions preserve unrelated fresh kills whose
     source hash, input set, identity and filter are unchanged.
  2. Five reconciliation dispositions:
     - `superseded`: mutated `old` text is no longer present in the current source (excluded from equivalent ratio).
     - `equivalent`: mutated `old` text is still uniquely present in the current source with concrete justification.
     - `unbuildable`: the mutant's latest result is that it doesn't build, and the reason says why no version of it can.
       It says nothing about the tests: no kill, and no equivalent either.
     - `ub_only`: it differs from the original only by undefined behaviour no reachable state has (a read past a buffer, a
       missing initialisation the caller hides), so no test may demand it; the reason names the behaviour.
     - `unresolved`: ambiguous `old` match (>1 locations), invalid build still uniquely matching source without the
       `unbuildable` disposition, contradictory disposition, or missing/unsubstantiated justification. Always blocks final
       handoff.
     The two middle ones stay in the equivalent ratio's total and are listed apart from the equivalents.
  3. Run-only reconciliations (mutants dropped before freezing) are included and deduplicated across revisions, and any
     `notes/decisions.md` date or section citation in reconciliation reasons or status notes is validated against
     `notes/decisions.md`.
  4. Coordinator escalation threshold: if still-applicable `equivalent` survivors (excluding `superseded`) exceed 25% of
     applicable planned+reconciled mutants AND are >= 5, final handoff blocks pending explicit coordinator sign-off.
  5. Function-level implementation kill coverage: every newly `verified` nontrivial function body must have >= 1 fresh
     implementation-level killed mutant. Adapter-only kills (`Adapters::*`, `namespace *Adapter*`, thin `__fastcall`
     forwarding thunks) never satisfy coverage for an untested real implementation body. Deleting destructors,
     multi-face adjustor/vtordisp thunks, shared bodies, and trivial boilerplate (empty `{}` bodies or single-statement
     branchless/operator-free getters, setters, returns, inc/dec, or direct forwarders) are explicitly handled.

Known limit: the other src/*.cpp the test binary links are not inputs (only the mutated file, and headers), because
hashing them would age every mutant on any source edit.
"""
import datetime
import hashlib
import json
import os
import re
import subprocess
from collections import namedtuple
from pathlib import Path

VERSION = 4
READABLE = (1, 2, 3, 4)
STAMP = "build/.mutate-stamp.json"
BUILD_INPUTS = ("CMakeLists.txt", "tools/ifacegen.py", "tools/origsyms.py", "tools/gamebase.asm",
                "tests/difftest_pch.h")
SHARED_FOLDERS = ("harness", "host/shared")  # linked into the test runner
GENERATED_RE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*"(ifaces/[^"]+)"', re.M)  # made by tools/ifacegen.py

DISPOSITIONS = ("superseded", "equivalent", "unbuildable", "ub_only", "unresolved")
KILL_CLASSES = ("killed", "crash", "timeout")  # what counts as killed
ORDINARY_KILL = "killed"  # a failed comparison: a new body needs one, a crash or a hang only adds to it
UNATTRIBUTED = ("no_test_named", "infra_error")  # a nonzero exit no test is named for: not a kill
OUTCOME_CLASSES = (*KILL_CLASSES, "survived", "invalid", *UNATTRIBUTED)
EQUIVALENT_ESCALATION_RATIO = 0.25  # strict > 25% (checked via exact integer 4 * eq > total)
EQUIVALENT_ESCALATION_MIN = 5       # and >= 5 still-applicable equivalent survivors

# Minimum length and generic boilerplate vocabulary for `equivalent` justifications (must be a concrete explanation).
EQUIVALENT_REASON_MIN_LEN = 12
_GENERIC_EQUIV_WORDS = frozenset({
    "na", "none", "tbd", "todo", "skip", "skipped", "equivalent", "equiv", "eq",
    "ok", "okay", "same", "waived", "waive", "ignored", "ignore", "dropped", "drop",
    "mutant", "mutants", "survivor", "survivors", "survived", "fine", "good",
    "pass", "passed", "yes", "true", "the", "is", "it", "this", "that", "just",
    "very", "still", "behavior", "behaviour", "thing", "stuff", "misc", "etc",
    "known", "expected", "acceptable", "benign", "harmless", "noop", "no", "op",
    "not", "applicable", "valid", "reason", "because", "as", "per", "of", "in",
    "on", "to", "for", "and", "or", "an", "by", "be", "are", "was", "were",
})

# file, id, name; status "fresh", "stale" or "missing"; reasons; record (latest v4 run record or None); info (edits, raw,
# targets, label: the last plan revision that names it, else the latest run record); changed: the files behind a stale
# result, newly selected and no longer selected ones included
Result = namedtuple("Result", "file id name status reasons record info changed")


def load(root):
    """The stamp's contents, or None without a stamp. ValueError on one that can't be used."""
    path = Path(root) / STAMP
    if not path.is_file():
        return None
    data = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(data, dict) or data.get("version", 1) not in READABLE or not isinstance(data.get("runs"), list):
        raise ValueError("unsupported stamp format")
    return data


def save(root, data, *, keep_mtime=False):
    """`keep_mtime`: a write that records no new run (a plan, a reconciliation) leaves the file's time, which guard.py
    compares with the binaries built after the last mutant run."""
    path = Path(root) / STAMP
    path.parent.mkdir(parents=True, exist_ok=True)
    before = path.stat() if keep_mtime and path.is_file() else None
    used = {r.get("set") for run in data["runs"] for r in run.get("mutants") or []}
    used |= {m.get("set") for rev in data.get("plans", []) for m in rev["mutants"]}
    if "sets" in data:
        data["sets"] = {key: value for key, value in data["sets"].items() if key in used}
    temp = path.with_suffix(".tmp")
    temp.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    temp.replace(path)
    if before:
        os.utime(path, ns=(before.st_atime_ns, before.st_mtime_ns))


def kill_class(record):
    """One of OUTCOME_CLASSES for a mutant's record: `killed` by a failed test, `crash` when the runner died in one, and
    `no_test_named` also for a kill recorded before the outcome existed whose text says that no test was named."""
    outcome, by = record.get("outcome"), record.get("killed_by") or ""
    if outcome == "killed":
        if by == "no test named (exit code only)":
            return "no_test_named"
        # Killed by `A, B (runner died)`: an ordinary failure too. Only a death alone is one that no comparison found.
        return "crash" if by.endswith("(runner died)") and "," not in by else "killed"
    return outcome


def outcome_counts(records):
    """{class: count} of records, every one of OUTCOME_CLASSES present."""
    out = dict.fromkeys(OUTCOME_CLASSES, 0)
    for record in records:
        kind = kill_class(record)
        out[kind] = out.get(kind, 0) + 1
    return out


def kill_text(counts, extra=0):
    """`12 killed (2 timed out, 1 runner died)`; `extra` kills are known by number only (stamps before v3)."""
    how = [f"{counts[kind]} {word}" for kind, word in (("timeout", "timed out"), ("crash", "runner died")) if counts[kind]]
    return f"{sum(counts[kind] for kind in KILL_CLASSES) + extra} killed" + (f" ({', '.join(how)})" if how else "")


def unattributed_text(counts):
    """`2 unattributed (1 no_test_named, 1 infra_error)`, or "" when every result is some test's."""
    how = [f"{counts[kind]} {kind}" for kind in UNATTRIBUTED if counts[kind]]
    return f"{sum(counts[kind] for kind in UNATTRIBUTED)} unattributed ({', '.join(how)})" if how else ""


def set_id(inputs):
    return hashlib.sha1(json.dumps(sorted(inputs.items())).encode("utf-8")).hexdigest()[:16]


def mutant_id(file, edits):
    """What names a mutant in the stamp and the ledgers: a hash of its file and [[old, new], ...]. A rerun of the same
    edits supersedes the earlier result; a different mutant with the same name does not."""
    return hashlib.sha1(json.dumps([file, [[old, new] for old, new in edits]]).encode("utf-8")).hexdigest()[:16]


def ordinary_kills(records):
    """How many of the mutants a failed comparison killed (not only a crash or a timeout)."""
    return sum(kill_class(r) == ORDINARY_KILL for r in records)


def norm_manifest(name):
    return Path(str(name).replace("\\", "/")).as_posix().removeprefix("./")


def _parse_iso_time(value):
    if not value or not isinstance(value, str):
        return None
    try:
        dt = datetime.datetime.fromisoformat(value.replace("Z", "+00:00"))
        if dt.tzinfo is None:
            dt = dt.replace(tzinfo=datetime.timezone.utc)
        return dt
    except ValueError:
        return None


def _norm_edits(edits):
    """Normalize edits from [[old, new], ...] or [{"old": ..., "new": ...}, ...] to [(old, new), ...]."""
    out = []
    for e in edits or ():
        if isinstance(e, dict):
            if "old" in e and "new" in e:
                out.append((e["old"], e["new"]))
        elif isinstance(e, (list, tuple)) and len(e) == 2:
            out.append((e[0], e[1]))
    return out


def clear_caches(root=None):
    """Forget the process-wide readings evaluate() relies on (of the checkout `root` only, when given)."""
    import mutate  # here: mutate imports this module
    import testfilter
    mutate.clear_closure_cache(root)
    testfilter.clear_index_cache(root)


class Tree:
    """A checkout as it is now, with what has been read cached. `scan` and `entries`: testselect's, when the caller has
    them already (else read when first needed). Making one drops the process-wide readings of that checkout
    (mutate.header_closure, testfilter.test_index), so it never sees files as an earlier Tree did."""

    def __init__(self, root, scan=None, entries=None):
        self.root = Path(os.path.abspath(root))
        self.scan, self.entries = scan, entries
        self._digests, self._inputs, self._selections, self._registrations = {}, {}, {}, None
        self._texts = {}
        self._shared_names, self._generated_by, self._facts = None, {}, None
        self._by_filter = {}
        clear_caches(self.root)

    def digest(self, rel):
        if rel not in self._digests:
            path = self.root / rel
            if not path.is_file() and rel.startswith("build/generated/"):
                alt = self.root / ("build-sel/" + rel[len("build/"):])
                if alt.is_file():
                    path = alt
            try:
                self._digests[rel] = hashlib.sha1(path.read_bytes()).hexdigest()
            except OSError:
                self._digests[rel] = None
        return self._digests[rel]

    def read_text(self, rel):
        if rel not in self._texts:
            try:
                self._texts[rel] = (self.root / rel).read_bytes().decode("utf-8")
            except (OSError, UnicodeDecodeError):
                self._texts[rel] = None
        return self._texts[rel]

    def _shared(self):
        """What every test run depends on."""
        if self._shared_names is not None:
            return self._shared_names
        names = [p.relative_to(self.root).as_posix() for folder in SHARED_FOLDERS
                 for p in sorted((self.root / folder).rglob("*")) if p.is_file()]
        self._shared_names = names + [n for n in BUILD_INPUTS if (self.root / n).is_file()]
        return self._shared_names

    def _generated(self, files):
        """The inputs behind the generated headers `files` include: the header as built, else the facts and generator."""
        for name in files:
            if name not in self._generated_by:
                self._generated_by[name] = self._generated_for(name)
        return set().union(*(self._generated_by[name] for name in files))

    def _generated_for(self, name):
        out = set()
        try:
            text = (self.root / name).read_text(encoding="utf-8", errors="replace")
        except OSError:
            return out
        for inc in GENERATED_RE.findall(text):
            built = f"build/generated/{inc}"
            if (self.root / built).is_file() or (self.root / f"build-sel/generated/{inc}").is_file():
                out.add(built)
                continue
            if self._facts is None:
                self._facts = {n for n in ("db/classes.jsonl",) if (self.root / n).is_file()}
                self._facts |= {p.relative_to(self.root).as_posix() for p in (self.root / "db/methods").glob("*.jsonl")}
            out |= self._facts
        return out

    def inputs(self, source, test_files):
        """{file: SHA-1} of everything a mutant of `source` run by `test_files` depends on, `source` aside (recorded on
        its own, so a changed source and a changed input are told apart)."""
        key = (source, tuple(test_files))
        if key not in self._inputs:
            import mutate  # here: mutate imports this module
            roots = [source, *test_files]
            files = set(mutate.header_closure(self.root, roots)) | set(test_files)
            files |= self._generated(files | {source}) | set(self._shared())
            files.discard(source)
            self._inputs[key] = {name: self.digest(name) for name in sorted(files)}
        return self._inputs[key]

    def _testselect(self):
        import testselect  # needs capstone
        return testselect

    def selection(self, raw, targets):
        """(filter, sorted test files it selects now) for a mutant's filter as given; (None, []) when `auto` finds no
        test for a target."""
        key = (raw, tuple((f, q) for f, q in targets))
        if key not in self._selections:
            self._selections[key] = self._select(raw, key[1])
        return self._selections[key]

    def _select(self, raw, targets):
        ts = self._testselect()
        if raw == "auto":
            if self.scan is None:
                self.scan = ts.scan_tests(self.root)
            if self.entries is None:
                self.entries = ts.load_entries(self.root)
            stems = []
            for target in targets:
                derived, _ = ts.auto_filter([target], self.root, tests=self.scan, entries=self.entries)
                if derived is None:
                    return None, []
                stems += [s for s in derived.split(",") if s not in stems]
            raw = ",".join(stems)
        if raw not in self._by_filter:
            self._by_filter[raw] = self._selected_by(ts, raw)
        return self._by_filter[raw]

    def _selected_by(self, ts, raw):
        import testfilter
        filt = raw if raw.startswith("@") else testfilter.expansion(raw, self.root, prefixes=True)["filter"]
        tests = self.scan
        if tests is None:
            if self._registrations is None:
                self._registrations = ts.registrations(self.root)
            tests = self._registrations
        selected = ts.select(tests, filt, read=lambda p: (self.root / p).read_text(encoding="utf-8"))
        files = {t["file"] for t, _ in selected}
        if filt.startswith("@") and (self.root / filt[1:]).is_file():
            files.add(Path(os.path.relpath(self.root / filt[1:], self.root)).as_posix())
        return filt, sorted(files)

    def record(self, source, raw, targets):
        """(the v4 fields of a mutant of `source` as the tree is now, its input set)."""
        _, test_files = self.selection(raw, targets)
        inputs = self.inputs(source, test_files)
        return {"source": self.digest(source), "raw": raw, "targets": [list(t) for t in targets],
                "test_files": test_files, "set": set_id(inputs)}, inputs

    def match_state(self, source, edits):
        """Classify how `edits` match `source` on disk now:
          - 'unique': every edit matches exactly once in sequence
          - 'ambiguous': an edit matches >1 locations in the current source
          - 'absent': the source file is missing/unreadable or an edit has 0 matches (old text gone)
          - 'unknown': no edits recorded
        """
        norm = _norm_edits(edits)
        if not norm:
            return "unknown"
        text = self.read_text(source)
        if text is None:
            return "absent"
        crlf = "\r\n" in text
        for old, new in norm:
            if crlf and "\r" not in old:
                old = old.replace("\n", "\r\n")
                new = new.replace("\n", "\r\n")
            n = text.count(old) if old else 0
            if n == 1:
                text = text.replace(old, new, 1)
            elif n > 1:
                return "ambiguous"
            else:
                return "absent"
        return "unique"

    def applies(self, source, edits):
        """Whether the edits still match exactly once each."""
        return self.match_state(source, edits) == "unique"


def _v4_runs(data):
    return [run for run in data.get("runs", []) if run.get("version") == VERSION
            and any("set" in r for r in run.get("mutants") or [])]


def interrupted(data):
    """[(partial run, [its pending mutants nothing accounts for])], oldest first: neither run since, nor pinned by a plan
    (those are `missing` in evaluate), nor reconciled. Without a plan nothing else says that a sweep never ended."""
    data = data or {}
    known = {(m.get("file"), m.get("id")) for source in [*data.get("plans", []), *data.get("runs", [])]
             for m in source.get("mutants") or []}
    known |= {(r["file"], r["id"]) for r in data.get("reconciled", [])}
    out = []
    for run in data.get("runs", []):
        left = [m for m in run.get("pending") or [] if (m["file"], m["id"]) not in known]
        if left:
            out.append((run, left))
    return out


def interrupted_text(data):
    """A line per interrupted run with mutants left over, for the gates and --plan-rerun."""
    return [f"mutation run of {run.get('time')} was interrupted ({run.get('log') or 'no log'}): {run.get('total', 0)} results "
            f"kept, {len(left)} mutant(s) never run and in no plan ({_listed([str(m.get('name')) for m in left])}); run its "
            "list again" for run, left in interrupted(data)]


def log_digest(run, path):
    """The SHA-1 a run's log_sha1 is compared with: of the log at `path`, or for a partial run of the part it had then."""
    raw = Path(path).read_bytes()
    size = run.get("log_bytes")
    return hashlib.sha1(raw if size is None else raw[:size]).hexdigest()


def enforced(data):
    """Whether the stamp holds v4 evidence: a frozen plan, or a run with per-mutant records."""
    return bool(data and (data.get("plans") or _v4_runs(data)))


def active_plan_revision(data):
    """(revision_number, manifest_sha1) of the latest frozen plan revision in `data`, or (None, None)."""
    plans = (data or {}).get("plans") or []
    if not plans:
        return None, None
    last = plans[-1]
    return last.get("revision", len(plans)), last.get("manifest_sha1")


def governing_revision_for_mutant(data, file, mid, *, up_to_revision=None):
    """Latest frozen plan revision (<= `up_to_revision` when given) naming `(file, mid)`, or None."""
    plans = (data or {}).get("plans") or []
    found = None
    for idx, rev in enumerate(plans, 1):
        num = rev.get("revision", idx)
        if up_to_revision is not None and num > up_to_revision:
            continue
        if any(m.get("file") == file and m.get("id") == mid for m in rev.get("mutants") or []):
            found = num
    return found


def expected(data):
    """{(file, id): {"info", "record", "planned"}} of the mutants that need a fresh result, in the order first seen."""
    import mutate
    runs = _v4_runs(data)
    records, planned, out = {}, {}, {}
    for run in runs:
        for r in run["mutants"]:
            records[(r["file"], r["id"])] = r
    for rev in data.get("plans", []):
        for m in rev["mutants"]:
            planned[(m["file"], m["id"])] = m
    files = {key[0] for key in records}
    kept = {(r["file"], r["id"]) for r in mutate.aggregate_runs(runs, files)[0]}
    gone = (set(records) - kept - set(planned)) | {(r["file"], r["id"]) for r in reconciled(data)}
    for key in [*planned, *records]:
        if key not in gone and key not in out:
            out[key] = {"info": planned.get(key) or records[key], "record": records.get(key),
                        "planned": planned.get(key)}
    return out


def reconciled(data):
    """The reconciliations in force, one per mutant (its first): a plan revision written after one, naming its mutant,
    takes it back. Includes BOTH planned and run-only reconciliations, deduplicated by `(file, id)`."""
    plans = (data or {}).get("plans", [])
    out, seen = [], set()
    for r in (data or {}).get("reconciled", []):
        key = (r["file"], r["id"])
        if key in seen or any((m["file"], m["id"]) == key for rev in plans[r.get("plans", len(plans)):]
                              for m in rev["mutants"]):
            continue
        seen.add(key)
        out.append(r)
    return out


def required(tree, data, results, touched):
    """The mutated files whose every expected mutant must be fresh, for a branch that changes, adds or deletes `touched`:
    those a frozen plan pins, and those where it changed something a mutant depends on or newly selects."""
    touched = set(touched)
    generator = any(t in ("db/classes.jsonl", "tools/ifacegen.py") or t.startswith("db/methods/") for t in touched)
    planned = {name for (name, _), item in expected(data).items() if item["planned"]}
    out = set()
    for r in results:
        files = input_files(data, r) | r.changed
        if r.file in planned or tree.digest(r.file) and (
                files & touched or generator and any(f.startswith("build/generated/") for f in files)):
            out.add(r.file)
    return out


def _listed(names, limit=3):
    names = sorted(names)
    return ", ".join(names[:limit]) + (f" (+{len(names) - limit})" if len(names) > limit else "")


def _reasons(tree, data, source, record, planned):
    """(why the record isn't fresh, the files behind that)."""
    out, files = [], set()
    if planned and planned.get("raw") != record.get("raw"):
        out.append(f"filter changed (planned {planned.get('raw')!r}, ran {record.get('raw')!r}; --freeze-plan again if "
                   "meant)")
    elif (planned and planned.get("filter") and record.get("filter")
          and planned.get("filter") != record.get("filter")):
        out.append(f"effective filter changed (planned {planned.get('filter')!r}, ran {record.get('filter')!r}; "
                   "--freeze-plan again if meant)")
    if tree.digest(source) != record.get("source"):
        out.append("source changed")
        files.add(source)
    recorded = data.get("sets", {}).get(record.get("set"))
    if recorded is None:
        return out + ["input record missing from the stamp"], files
    was = record.get("test_files", [])
    try:
        filt, now = tree.selection(record.get("raw"), [tuple(t) for t in record.get("targets", [])])
    except ImportError as exc:
        return out + [f"filter's test selection can't be recomputed ({exc}; run with tools/py)"], files
    except OSError as exc:
        return out + [f"filter's test selection can't be recomputed ({exc})"], files
    if filt is None:
        out.append("--filter auto finds no test for its target now")
    elif set(now) != set(was):
        changed = [f"+{n}" for n in set(now) - set(was)] + [f"-{n}" for n in set(was) - set(now)]
        out.append(f"filter's selected tests changed ({_listed(changed)})")
        files |= set(now) ^ set(was)
    current = tree.inputs(source, was)
    changed = {n for n in set(current) | set(recorded) if current.get(n) != recorded.get(n)}
    if changed & set(was):
        out.append(f"test file changed: {_listed(changed & set(was))}")
    if changed - set(was):
        out.append(f"header, harness or build input changed: {_listed(changed - set(was))}")
    return out, files | changed


def evaluate(tree, data, files=None):
    """[Result] for every expected mutant (of the mutated `files` when given)."""
    out = []
    for (source, mid), item in expected(data).items():
        if files is not None and source not in files:
            continue
        info, record = item["info"], item["record"]
        if record is None:
            out.append(Result(source, mid, info.get("name"), "missing", ["planned, never run"], None, info, set()))
            continue
        reasons, changed = _reasons(tree, data, source, record, item["planned"])
        out.append(Result(source, mid, record.get("name"), "stale" if reasons else "fresh", reasons, record, info,
                          changed))
    return out


def input_files(data, result):
    """The files a result's record depends on, the mutated one included."""
    record = result.record or {}
    return {result.file, *record.get("test_files", []), *data.get("sets", {}).get(record.get("set"), {})}


def rerun_manifest(tree, results, also=()):
    """(mutants to rerun as a mutate.py json list, [(result, why it can't be)]) for the results that aren't fresh and those
    in `also` (fresh ones no plan governs)."""
    mutants, stuck = [], []
    for r in results:
        if r.status == "fresh" and not any(r is a for a in also):
            continue
        planned = r.info
        edits = planned.get("edits")
        if not edits or not tree.applies(r.file, edits):
            state = tree.match_state(r.file, edits)
            if state == "ambiguous":
                stuck.append((r, "its edits are ambiguous (match multiple locations): rewrite it, then --reconcile the old one"))
            else:
                stuck.append((r, "its edits no longer match exactly once: rewrite it, then --reconcile the old one"))
            continue
        m = {"file": r.file, "edits": [{"old": o, "new": n} for o, n in edits], "filter": planned.get("raw") or "auto"}
        if planned.get("label"):
            m["name"] = planned["label"]
        m.update({key: planned[key] for key in ("operator", "subtype", "operands") if planned.get(key)})
        mutants.append(m)
    return mutants, stuck


# ---------------------------------------------------------------------------
# 1. Pre-sweep frozen plan governance & manifest verification
# ---------------------------------------------------------------------------

def _owning_run(data, result):
    runs = _v4_runs(data)
    for run in reversed(runs):
        if any(m is result.record for m in run.get("mutants") or []):
            return run
    for run in reversed(runs):
        if any(m.get("file") == result.file and m.get("id") == result.id for m in run.get("mutants") or []):
            return run
    return None


def _earliest_plan_revision(data, file, mid):
    for idx, rev in enumerate((data or {}).get("plans") or [], 1):
        if any(m.get("file") == file and m.get("id") == mid for m in rev.get("mutants") or []):
            return rev.get("revision", idx), rev
    return None, None


def plan_governance(data, results):
    """Check whether each fresh result in `results` was governed by a frozen plan revision (detects post-hoc freezes
    where runs happened before `--freeze-plan`, while preserving prior fresh kills across supplemental plan revisions).

    Returns:
      has_plans: bool
      plan_count: int
      ungoverned: [(Result, reason)]   # fresh results NOT governed by a frozen plan revision
      unplanned:  [Result]             # expected results not named in any frozen plan revision
    """
    plans = (data or {}).get("plans") or []
    planned_keys = {(m["file"], m["id"]) for rev in plans for m in rev.get("mutants") or []}
    ungoverned = []
    unplanned = [r for r in results if (r.file, r.id) not in planned_keys]
    for r in results:
        if r.status != "fresh" or r.record is None:
            continue
        if not plans or not planned_keys:
            ungoverned.append((r, "no non-empty frozen plan revision in stamp"))
            continue
        run = _owning_run(data, r)
        if "plan_revision" in r.record:
            rev_num = r.record.get("plan_revision")
            if not isinstance(rev_num, int) or rev_num < 1:
                ungoverned.append((r, "run predates any frozen plan revision (post-hoc freeze or unplanned run)"))
            elif governing_revision_for_mutant(data, r.file, r.id, up_to_revision=rev_num) is None:
                ungoverned.append((r, f"mutant was not pinned in plan revision <= {rev_num} when run (post-hoc freeze)"))
            continue
        if run is not None and "plan_revision" in run:
            rev_num = run.get("plan_revision")
            if not isinstance(rev_num, int) or rev_num < 1:
                ungoverned.append((r, "run predates any frozen plan revision (post-hoc freeze or unplanned run)"))
            elif governing_revision_for_mutant(data, r.file, r.id, up_to_revision=rev_num) is None:
                ungoverned.append((r, f"mutant was not pinned in plan revision <= {rev_num} when run (post-hoc freeze)"))
            continue
        # Legacy v4 stamp (no `plan_revision` field): fall back to run timestamp vs earliest plan timestamp.
        # Fail closed when either timestamp is missing or unparseable (cannot prove run postdates freeze).
        earliest_num, earliest_rev = _earliest_plan_revision(data, r.file, r.id)
        if earliest_rev is None:
            ungoverned.append((r, "not pinned in any frozen plan revision"))
            continue
        run_t = _parse_iso_time(run.get("time")) if run else None
        plan_t = _parse_iso_time(earliest_rev.get("time"))
        if run_t is None or plan_t is None:
            ungoverned.append((r, f"legacy run or plan revision {earliest_num} has missing/unparseable timestamp "
                                  "(cannot prove run postdates freeze; rerun after --freeze-plan)"))
        elif run_t < plan_t:
            ungoverned.append((r, f"run time ({run.get('time')}) predates frozen plan revision {earliest_num} "
                                  f"({earliest_rev.get('time')}; post-hoc freeze)"))
    return {
        "has_plans": bool(plans) and bool(planned_keys),
        "plan_count": len(plans),
        "ungoverned": ungoverned,
        "unplanned": unplanned,
    }


def plan_file_coverage(root, data, required_sources, *, proposed_files=()):
    """Return sorted required source files that have NO active mutant pinned in any frozen plan revision.

    A `.cpp` file is covered if the active frozen plan pins a mutant in that `.cpp` OR in a header included by it
    (inline methods). A header file is covered if the active frozen plan pins a mutant in that header OR in a `.cpp`
    whose header closure includes it.

    `proposed_files` (files mutated by a list not frozen yet) count as pinned too: for a prediction before the freeze
    only, never for the gate on a finished branch.
    """
    req = sorted({norm_manifest(s) for s in (required_sources or ()) if s})
    if not req:
        return []
    planned_files = {norm_manifest(f) for f in proposed_files}
    if data and data.get("plans"):
        planned_files |= {f for (f, _), item in expected(data).items() if item["planned"]}
    if not planned_files:
        return req
    import mutate
    root_p = Path(root)
    planned_cpps = [f for f in planned_files if f.lower().endswith(mutate.TU_SUFFIXES) and (root_p / f).is_file()]
    cpp_closures = {}

    def closure_of(cpp):
        if cpp not in cpp_closures:
            cpp_closures[cpp] = {h.lower() for h in mutate.header_closure(root_p, [cpp])}
        return cpp_closures[cpp]

    missing = []
    for src in req:
        if src in planned_files:
            continue
        low = src.lower()
        if low.endswith(mutate.HEADER_SUFFIXES):
            if any(low in closure_of(cpp) for cpp in planned_cpps):
                continue
        elif (root_p / src).is_file():
            if any(h.lower() in {pf.lower() for pf in planned_files} for h in mutate.header_closure(root_p, [src])):
                continue
        missing.append(src)
    return missing


def verify_manifests(root, data, manifests):
    """Verify `--mutants` manifest files against frozen plan revisions (path, digest, mutant identities, filters).

    Returns {"never_frozen": [manifest], "modified": [(manifest, reason)]}.
    """
    plans = (data or {}).get("plans") or []
    frozen_names = {norm_manifest(m) for rev in plans for m in rev.get("manifests", [])}
    frozen_by_single = {}
    for rev in plans:
        ms = [norm_manifest(m) for m in rev.get("manifests", [])]
        if len(ms) == 1 and rev.get("manifest_sha1"):
            frozen_by_single.setdefault(ms[0], set()).add(rev["manifest_sha1"])
    frozen_sha1s = {rev.get("manifest_sha1") for rev in plans if rev.get("manifest_sha1")}
    latest_planned = {}
    for rev in plans:
        for m in rev.get("mutants") or []:
            latest_planned[(m["file"], m["id"])] = m

    never_frozen, modified = [], []
    root_p = Path(root)
    for raw_path in manifests or ():
        nm = norm_manifest(raw_path)
        disk = root_p / raw_path
        raw_bytes = None
        sha1 = None
        if disk.is_file():
            try:
                raw_bytes = disk.read_bytes()
                sha1 = hashlib.sha1(raw_bytes).hexdigest()
            except OSError:
                raw_bytes = None
        if nm not in frozen_names and (sha1 is None or sha1 not in frozen_sha1s):
            never_frozen.append(raw_path)
            continue
        if raw_bytes is None:
            continue
        if sha1 in frozen_by_single.get(nm, ()):
            continue
        # Multi-manifest revision or re-frozen manifest: verify every mutant identity & explicit filter is pinned.
        try:
            items = json.loads(raw_bytes.decode("utf-8-sig"))
        except (ValueError, UnicodeDecodeError) as exc:
            modified.append((raw_path, f"manifest unreadable ({exc})"))
            continue
        if not isinstance(items, list):
            modified.append((raw_path, "manifest is not a JSON list"))
            continue
        missing_ids, filter_mismatches = 0, 0
        for item in items:
            if not isinstance(item, dict) or "file" not in item:
                continue
            edits = _norm_edits(item["edits"] if "edits" in item else [{"old": item.get("old"), "new": item.get("new")}])
            try:
                rel = Path(os.path.relpath(root_p / item["file"], root_p)).as_posix()
            except ValueError:
                rel = str(item["file"]).replace("\\", "/")
            mid = mutant_id(rel, edits)
            pinned = latest_planned.get((rel, mid))
            if pinned is None:
                missing_ids += 1
                continue
            mf = item.get("filter")
            if mf is not None:
                norm_mf = ",".join(p.strip() for p in str(mf).split(",") if p.strip())
                if norm_mf and pinned.get("raw") and norm_mf != pinned.get("raw"):
                    filter_mismatches += 1
        if missing_ids or filter_mismatches:
            parts = []
            if missing_ids:
                parts.append(f"{missing_ids} unfrozen mutant(s)")
            if filter_mismatches:
                parts.append(f"{filter_mismatches} changed filter(s)")
            modified.append((raw_path, ", ".join(parts)))
    return {"never_frozen": never_frozen, "modified": modified}


# ---------------------------------------------------------------------------
# 2 & 3A & 4. Reconciliation dispositions, run-only inclusion & escalation
# ---------------------------------------------------------------------------

def _is_unsubstantiated_reason(reason):
    """Require a concrete, non-boilerplate explanation for `equivalent`, `unbuildable` and `ub_only` reconciliations."""
    cleaned = re.sub(r"[.!?;:\s]+$", "", (reason or "").strip()).lower()
    if len(cleaned) < EQUIVALENT_REASON_MIN_LEN:
        return True
    words = re.findall(r"[a-z]{2,}", cleaned)
    if len(set(words)) < 2:
        return True
    if all(w in _GENERIC_EQUIV_WORDS for w in words):
        return True
    return False


def _mutant_metadata(data):
    """({(file, id): edits}, {(file, id): latest_outcome}, set_of_planned_keys) across all v4 runs and plans."""
    edits_map, outcomes_map = {}, {}
    planned_keys = set()
    for run in _v4_runs(data or {}):
        for r in run.get("mutants") or []:
            key = (r["file"], r["id"])
            if r.get("edits"):
                edits_map[key] = r["edits"]
            if r.get("outcome"):
                outcomes_map[key] = r["outcome"]
    for rev in (data or {}).get("plans") or []:
        for m in rev.get("mutants") or []:
            key = (m["file"], m["id"])
            planned_keys.add(key)
            if m.get("edits"):
                edits_map[key] = m["edits"]
    return edits_map, outcomes_map, planned_keys


def classify_reconciliation(tree, data, entry, *, edits=None, latest_outcome=None):
    """Determine the live `(disposition, match_state, detail)` of a reconciliation entry against `tree`.

    Dispositions:
      - `superseded`: mutated `old` text is no longer present in the current source (`absent`).
      - `equivalent`: mutated `old` text is still uniquely present (`unique`), not an invalid build, and has a concrete
        justification.
      - `unbuildable`: `old` text still uniquely present, the latest result an invalid build, and a concrete reason.
      - `ub_only`: `old` text still uniquely present, not an invalid build, and a concrete reason.
      - `unresolved`: ambiguous `old` text (`>1` matches), invalid build still uniquely matching source under any other
        disposition, contradictory `superseded` claim while `old` still uniquely matches, unknown/explicit `unresolved`,
        or unsubstantiated reason.

    Backwards compatible with older v4 stamps lacking a `disposition` field (inferred cleanly from live source state).
    """
    key = (entry["file"], entry["id"])
    if edits is None or latest_outcome is None:
        edits_map, outcomes_map, _ = _mutant_metadata(data)
        if edits is None:
            edits = entry.get("edits") or edits_map.get(key)
        if latest_outcome is None:
            latest_outcome = outcomes_map.get(key)
    match_state = tree.match_state(entry["file"], edits)
    explicit = entry.get("disposition")
    reason = (entry.get("reason") or "").strip()

    if match_state == "ambiguous":
        return "unresolved", match_state, "ambiguous old text (matches multiple locations in current source)"
    if match_state == "absent":
        return "superseded", match_state, reason or "old text no longer present in current source"
    if explicit == "unbuildable" and latest_outcome != "invalid":
        return "unresolved", match_state, "marked unbuildable, but its latest result isn't a failed build"
    if match_state == "unique" and latest_outcome == "invalid" and explicit != "unbuildable":
        return "unresolved", match_state, ("invalid build mutant still uniquely matches current source (rewrite it, or "
                                           "reconcile it with --disposition unbuildable and the reason)")
    if explicit == "unresolved":
        return "unresolved", match_state, reason or "marked unresolved"
    if explicit is not None and explicit not in DISPOSITIONS:
        return "unresolved", match_state, f"unknown disposition {explicit!r}"
    if match_state == "unique":
        if explicit == "superseded":
            return "unresolved", match_state, "marked superseded but old text still uniquely matches current source"
        kind = explicit or "equivalent"
        if _is_unsubstantiated_reason(reason):
            return "unresolved", match_state, f"missing or unsubstantiated {kind} justification"
        return kind, match_state, reason
    # match_state == "unknown" (no edits recorded in stamp): honor valid explicit disposition if justified.
    if explicit in ("superseded", "equivalent", "unbuildable", "ub_only") and not _is_unsubstantiated_reason(reason):
        return explicit, match_state, reason
    return "unresolved", match_state, "missing mutant edits and substantiated disposition"


def reconcile(tree, data, selectors, reason, time, *, disposition=None):
    """Take mutants out of what is expected: `selectors` are ids (6+ characters), names, or `gone` (every one whose
    edits no longer match). Optional `disposition` is one of DISPOSITIONS (inferred from the current source when None; an
    unbuildable or UB-only mutant must be called that). Returns the entries added; ValueError when a selector matches nothing or an
    explicit disposition contradicts the current source."""
    if disposition is not None and disposition not in DISPOSITIONS:
        raise ValueError(f"unknown disposition {disposition!r} (expected one of {', '.join(DISPOSITIONS)})")
    items = expected(data)
    _, outcomes_map, _ = _mutant_metadata(data)
    chosen = {}
    for sel in selectors:
        if sel == "gone":
            hit = [k for k, v in items.items()
                   if tree.match_state(k[0], v["info"].get("edits") or [["", ""]]) == "absent"]
        else:
            hit = [k for k, v in items.items()
                   if (len(sel) >= 6 and k[1].startswith(sel)) or
                   sel in (v["info"].get("name"), v["info"].get("display"))]
        if not hit:
            raise ValueError(f"--reconcile {sel!r} matches no expected mutant")
        if sel != "gone" and len(hit) > 1:
            listed = ", ".join(f"{i[:8]} ({f})" for f, i in hit[:6])
            if len(hit) > 6:
                listed += f" (+{len(hit) - 6})"
            raise ValueError(f"--reconcile {sel!r} is ambiguous: matches {len(hit)} expected mutants ({listed}); "
                             "pass the mutant's 8-character id")
        chosen.update(dict.fromkeys(hit))
    added = []
    for f, i in chosen:
        info = items[(f, i)]["info"]
        edits = info.get("edits")
        mstate = tree.match_state(f, edits)
        outcome = outcomes_map.get((f, i))
        if disposition == "superseded" and mstate == "unique":
            raise ValueError(f"--reconcile {info.get('name') or i[:8]}: cannot mark 'superseded' while its old text "
                             "still uniquely matches the current source (use --disposition equivalent or edit the source)")
        judged = disposition in ("equivalent", "unbuildable", "ub_only")
        if disposition == "unbuildable" and outcome != "invalid":
            raise ValueError(f"--reconcile {info.get('name') or i[:8]}: cannot mark 'unbuildable': its latest result is "
                             f"{outcome or 'not recorded'}, not a failed build")
        if judged and mstate == "absent":
            raise ValueError(f"--reconcile {info.get('name') or i[:8]}: cannot mark {disposition!r} because its old text "
                             "is absent from the current source (use --disposition superseded instead)")
        if judged and mstate == "ambiguous":
            raise ValueError(f"--reconcile {info.get('name') or i[:8]}: old text is ambiguous (matches multiple "
                             "locations in source); rewrite the mutant or mark --disposition unresolved")
        if disposition in ("equivalent", "ub_only") and mstate == "unique" and outcome == "invalid":
            raise ValueError(f"--reconcile {info.get('name') or i[:8]}: cannot mark {disposition!r} for an invalid build "
                             "mutant still matching current source (rewrite and rerun, or mark --disposition unbuildable)")
        if judged and _is_unsubstantiated_reason(reason):
            raise ValueError(f"--reconcile {info.get('name') or i[:8]}: cannot mark {disposition!r} without a "
                             "concrete, non-boilerplate justification: why it behaves the same, can't be built, or "
                             "differs by undefined behaviour only")
        if disposition is not None:
            eff_disp = disposition
        elif mstate == "absent":
            eff_disp = "superseded"
        elif mstate == "ambiguous" or (mstate == "unique" and outcome == "invalid"):
            eff_disp = "unresolved"
        elif mstate == "unique":
            eff_disp = "unresolved" if _is_unsubstantiated_reason(reason) else "equivalent"
        else:
            eff_disp = "unresolved"
        added.append({
            "file": f,
            "id": i,
            "name": info.get("name"),
            "reason": reason,
            "disposition": eff_disp,
            "match_state": mstate,
            "time": time,
            "plans": len(data.get("plans", [])),
        })
    data.setdefault("reconciled", []).extend(added)
    return added


def reconciliation_summary(tree, data, results=None):
    """Classify all active reconciliations (planned + run-only, deduplicated by `(file, id)`) into `superseded`,
    `equivalent`, and `unresolved`, and evaluate the coordinator escalation threshold:
      applicable_equivalents > 25% of applicable_total AND applicable_equivalents >= 5.

    `superseded` entries (old text absent from current source) are excluded from both numerator and denominator.
    Unreconciled fresh `survived` expected mutants whose edits still uniquely match are also counted as still-applicable
    equivalents so lanes cannot dodge the ratio check by leaving survivors unreconciled.
    """
    edits_map, outcomes_map, planned_keys = _mutant_metadata(data)
    active = reconciled(data)
    by_kind = {kind: [] for kind in DISPOSITIONS}
    entries = []
    for raw in active:
        key = (raw["file"], raw["id"])
        disp, mstate, detail = classify_reconciliation(
            tree, data, raw, edits=raw.get("edits") or edits_map.get(key), latest_outcome=outcomes_map.get(key)
        )
        in_plan = key in planned_keys
        enriched = {
            **raw,
            "disposition": disp,
            "match_state": mstate,
            "detail": detail,
            "in_plan": in_plan,
            "run_only": not in_plan,
            "latest_outcome": outcomes_map.get(key),
        }
        entries.append(enriched)
        by_kind[disp].append(enriched)
    superseded, equivalent, unresolved = by_kind["superseded"], by_kind["equivalent"], by_kind["unresolved"]

    if results is None:
        results = evaluate(tree, data) if enforced(data) else []
    unreconciled_survived = [
        r for r in results
        if r.status == "fresh" and r.record and r.record.get("outcome") == "survived"
        and tree.match_state(r.file, r.info.get("edits") or r.record.get("edits")) != "absent"
    ]
    applicable_equivalents = len(equivalent) + len(unreconciled_survived)
    applicable_total = len(results) + sum(len(items) for kind, items in by_kind.items() if kind != "superseded")
    escalate = (applicable_equivalents >= EQUIVALENT_ESCALATION_MIN
                and applicable_total > 0
                and applicable_equivalents * 4 > applicable_total)
    ratio = (applicable_equivalents / applicable_total) if applicable_total else 0.0
    planned_eq = sum(1 for e in equivalent if e["in_plan"])
    run_only_eq = sum(1 for e in equivalent if e["run_only"])
    escalation_message = None
    if escalate:
        extra = f", {len(unreconciled_survived)} unreconciled survived" if unreconciled_survived else ""
        escalation_message = (
            f"COORDINATOR ESCALATION REQUIRED: {applicable_equivalents} of {applicable_total} ({ratio * 100:.1f}%) "
            f"applicable mutants marked equivalent (exceeds >25% and >={EQUIVALENT_ESCALATION_MIN} threshold; "
            f"{planned_eq} planned, {run_only_eq} run-only{extra}, {len(superseded)} superseded excluded); "
            "lane cannot self-waive — blocks FINAL READY until mutation evidence is strengthened or the coordinator "
            "explicitly reviews and disposes it"
        )
    return {
        "entries": entries,
        "superseded": superseded,
        "equivalent": equivalent,
        "unbuildable": by_kind["unbuildable"],
        "ub_only": by_kind["ub_only"],
        "unresolved": unresolved,
        "unreconciled_survived": unreconciled_survived,
        "planned_equivalent": planned_eq,
        "run_only_equivalent": run_only_eq,
        "applicable_equivalents": applicable_equivalents,
        "applicable_total": applicable_total,
        "ratio": ratio,
        "escalate": escalate,
        "escalation_message": escalation_message,
    }


# ---------------------------------------------------------------------------
# 3B. notes/decisions.md citation validation (merge-base authority + exact matching)
# ---------------------------------------------------------------------------

_HEADING_RE = re.compile(r"^(#{1,6})\s+(.+?)\s*$", re.M)
_DATED_BULLET_RE = re.compile(r"^-\s+(?:\*\*)?([^:\n]*?\b(\d{4}-\d{2}-\d{2})\b[^:\n]*?)(?:\*\*)?:", re.M)
_BOLD_BULLET_RE = re.compile(r"^-\s+\*\*(.+?)\*\*", re.M)
_ISO_DATE_RE = re.compile(r"\b(\d{4}-\d{2}-\d{2})\b")
_DECISIONS_MENTION_RE = re.compile(r"\b(?:notes/)?decisions\.md\b", re.I)
_FWD_ANCHOR_RE = re.compile(r"^\s*#\s+([^\n);.\]]+)")
_FWD_HASH_SLUG_RE = re.compile(r"^#([A-Za-z0-9_.\-/]+)")
_FWD_QUOTED_RE = re.compile(r'^(?:\s*(?:,|:|\(|section|heading|entry)?\s*["\'])([^"\']{2,})["\']', re.I)
# Strict date-proximity patterns: only dates actually attached to the decisions.md mention.
_FWD_PAREN_DATES_RE = re.compile(
    r"^\s*\(\s*(?:(?:entry|section|heading|decision|dated|on|from)\s+)?"
    r"(\d{4}-\d{2}-\d{2}(?:\s*(?:,|/|and)\s*\d{4}-\d{2}-\d{2})*)\b[^)\n]{0,40}\)",
    re.I,
)
_FWD_INLINE_DATE_RE = re.compile(
    r"^\s*(?:[,:\-\u2014\u2013]\s*)?(?:(?:entry|section|heading|decision|dated|on|from)\s+)?"
    r"(\d{4}-\d{2}-\d{2}(?:\s*(?:,|/|and)\s*\d{4}-\d{2}-\d{2})*)\b",
    re.I,
)
_BACK_ATTACHED_DATE_RE = re.compile(
    r"\b(\d{4}-\d{2}-\d{2})(?:\s+(?:entry|decision|policy|rule|ruling))?"
    r"(?:\s+(?:in|of|from|per))?\s*(?:[,:\-\u2014\u2013]\s*)?\(?$",
    re.I,
)
_DATE_PREFIX_RE = re.compile(r"^\d{4}-\d{2}-\d{2}(?:\s*\([^)]*\))?\s*(?:[:\u2014\u2013\-]\s*|\s+)")


def _slugify_gfm(text):
    """Exact GitHub Flavored Markdown heading anchor slug."""
    s = re.sub(r"`([^`]*)`", r"\1", text.strip().lower())
    s = re.sub(r"[^a-z0-9\s-]", "", s)
    return re.sub(r"\s", "-", s.strip())


def _slugify(text):
    """Collapsed-hyphen GitHub-style heading anchor slug."""
    return re.sub(r"-{2,}", "-", _slugify_gfm(text)).strip("-")


def _norm_whole_heading(text):
    """Normalize a full heading for exact case-insensitive whole-heading comparison
    (strips leading markdown `#` markers, unwraps backticks, normalizes dashes and whitespace)."""
    s = re.sub(r"^#{1,6}\s+", "", (text or "").strip())
    s = re.sub(r"`([^`]*)`", r"\1", s)
    s = re.sub(r"[\u2014\u2013]", "-", s)
    s = s.rstrip(".: ")
    s = re.sub(r"\s+", " ", s).strip().lower()
    return s


def _strip_date_prefix(heading):
    return _DATE_PREFIX_RE.sub("", heading, count=1).strip()


def _parse_decisions_text(text):
    dates = set()
    headings = set()
    slugs = set()

    def register(raw):
        dates.update(_ISO_DATE_RE.findall(raw))
        gfm = _slugify_gfm(raw)
        col = _slugify(raw)
        if gfm:
            slugs.add(gfm)
        if col:
            slugs.add(col)
        whole = _norm_whole_heading(raw)
        if whole:
            headings.add(whole)
            stripped = _norm_whole_heading(_strip_date_prefix(re.sub(r"^#{1,6}\s+", "", raw.strip())))
            if stripped:
                headings.add(stripped)

    for _, title in _HEADING_RE.findall(text):
        register(title)
    for bullet_head, d in _DATED_BULLET_RE.findall(text):
        dates.add(d)
        register(bullet_head)
    for bold in _BOLD_BULLET_RE.findall(text):
        register(bold)
    return {"exists": True, "dates": dates, "headings": headings, "slugs": slugs}


def _load_decisions_text(root, *, ref=None, base="main", text=None, path=None):
    """Read authoritative `notes/decisions.md` text from the git merge base (`git show <mb>:notes/decisions.md`),
    never from the lane's own working tree or branch tip. Safe fallback to disk only when `text`/`path` is explicitly
    provided or `root` is not inside a git repository (unit tests)."""
    if text is not None:
        return True, text
    if path is not None:
        p = Path(path)
        if not p.is_file():
            return False, ""
        return True, p.read_text(encoding="utf-8", errors="replace")
    root_p = Path(root)
    if ref is not None:
        r = subprocess.run(
            ["git", "-c", "core.quotePath=false", "show", f"{ref}:notes/decisions.md"],
            cwd=root_p, capture_output=True, text=True, encoding="utf-8", errors="replace",
        )
        return (True, r.stdout) if r.returncode == 0 else (False, "")
    probe = subprocess.run(
        ["git", "rev-parse", "--is-inside-work-tree"],
        cwd=root_p, capture_output=True, text=True, encoding="utf-8", errors="replace",
    )
    if probe.returncode == 0 and probe.stdout.strip().lower() == "true":
        mb_r = subprocess.run(
            ["git", "-c", "core.quotePath=false", "merge-base", base, "HEAD"],
            cwd=root_p, capture_output=True, text=True, encoding="utf-8", errors="replace",
        )
        if mb_r.returncode != 0 or not mb_r.stdout.strip():
            return False, ""
        mb = mb_r.stdout.strip()
        show_r = subprocess.run(
            ["git", "-c", "core.quotePath=false", "show", f"{mb}:notes/decisions.md"],
            cwd=root_p, capture_output=True, text=True, encoding="utf-8", errors="replace",
        )
        return (True, show_r.stdout) if show_r.returncode == 0 else (False, "")
    disk = root_p / "notes/decisions.md"
    if not disk.is_file():
        return False, ""
    return True, disk.read_text(encoding="utf-8", errors="replace")


def decisions_index(root, *, ref=None, base="main", text=None, path=None):
    """Parse authoritative `notes/decisions.md` (from merge base when in git) into valid dates, exact whole headings,
    and exact GitHub-style markdown anchor slugs."""
    exists, content = _load_decisions_text(root, ref=ref, base=base, text=text, path=path)
    if not exists:
        return {"exists": False, "dates": set(), "headings": set(), "slugs": set()}
    return _parse_decisions_text(content)


def _anchor_matches(frag, index):
    """Exact GitHub-style slug match for `#anchor` fragments (no substring or prefix matching)."""
    cleaned = (frag or "").strip().lstrip("#").lower()
    if not cleaned:
        return False
    return cleaned in index["slugs"] or _slugify_gfm(cleaned) in index["slugs"]


def _heading_matches(ref, index):
    """Exact case-insensitive whole-heading match (stripped of leading `#`; matches either the exact full heading
    or the exact date-prefix-stripped heading registered in `index['headings']`). No substring or prefix matching."""
    raw = re.sub(r"^#{1,6}\s+", "", (ref or "").strip())
    if not raw:
        return False
    return _norm_whole_heading(raw) in index["headings"]


def _extract_forward_dates(after):
    """Extract ISO dates directly attached right after a `decisions.md` mention (or after its quoted title)."""
    pm = _FWD_PAREN_DATES_RE.match(after)
    if pm:
        return _ISO_DATE_RE.findall(pm.group(1))
    im = _FWD_INLINE_DATE_RE.match(after)
    if im:
        return _ISO_DATE_RE.findall(im.group(1))
    return []


def validate_decision_citations(root, text, *, index=None, ref=None, base="main"):
    """Validate every `notes/decisions.md` (or `decisions.md`) date or heading/anchor citation in `text`.
    Reads `notes/decisions.md` from merge base by default. Returns a list of problem strings."""
    if not text or "decisions.md" not in text.lower():
        return []
    if index is None:
        index = decisions_index(root, ref=ref, base=base)
    problems = []
    seen_problems = set()

    def add(msg):
        if msg not in seen_problems:
            seen_problems.add(msg)
            problems.append(msg)

    for m in _DECISIONS_MENTION_RE.finditer(text):
        after = text[m.end():]
        before = text[:m.start()]
        found_specific = False

        # 1. Exact `#slug` anchor immediately after decisions.md (e.g. notes/decisions.md#2026-12-21-...)
        hm = _FWD_HASH_SLUG_RE.match(after)
        if hm:
            found_specific = True
            frag = hm.group(1).rstrip(".,;:")
            if not index["exists"]:
                add(f"fabricated/nonexistent notes/decisions.md citation (#{frag}): notes/decisions.md not found")
                continue
            for d in _ISO_DATE_RE.findall(frag):
                if d not in index["dates"]:
                    add(f"fabricated/nonexistent notes/decisions.md citation: date {d} in #{frag} not found in notes/decisions.md")
            if not _anchor_matches(frag, index):
                add(f"fabricated/nonexistent notes/decisions.md citation: section #{frag} not found in notes/decisions.md")
            continue

        # 2. Spaced `# Heading` right after decisions.md (e.g. notes/decisions.md # Full Heading)
        am = _FWD_ANCHOR_RE.match(after)
        if am:
            found_specific = True
            frag = am.group(1).strip()
            if not index["exists"]:
                add(f"fabricated/nonexistent notes/decisions.md citation (# {frag}): notes/decisions.md not found")
                continue
            for d in _ISO_DATE_RE.findall(frag):
                if d not in index["dates"]:
                    add(f"fabricated/nonexistent notes/decisions.md citation: date {d} in '# {frag}' not found in notes/decisions.md")
            if not (_heading_matches(frag, index) or _anchor_matches(frag, index)):
                add(f"fabricated/nonexistent notes/decisions.md citation: section '# {frag}' not found in notes/decisions.md")
            continue

        # 3. Quoted heading right after decisions.md (e.g. notes/decisions.md ("Full Heading"))
        date_tail = after
        qm = _FWD_QUOTED_RE.match(after)
        if qm:
            found_specific = True
            title = qm.group(1).strip()
            date_tail = after[qm.end():].lstrip(" )")
            if not index["exists"]:
                add(f"fabricated/nonexistent notes/decisions.md citation ({title!r}): notes/decisions.md not found")
                continue
            for d in _ISO_DATE_RE.findall(title):
                if d not in index["dates"]:
                    add(f"fabricated/nonexistent notes/decisions.md citation: date {d} in {title!r} not found in notes/decisions.md")
            if not _heading_matches(title, index):
                add(f"fabricated/nonexistent notes/decisions.md citation: section {title!r} not found in notes/decisions.md")

        # 4. Forward date(s) directly attached after decisions.md (e.g. `decisions.md 2026-12-20`, `decisions.md (2026-12-20)`)
        fwd_dates = _extract_forward_dates(date_tail)
        if fwd_dates:
            found_specific = True
            for d in fwd_dates:
                if not index["exists"] or d not in index["dates"]:
                    add(f"fabricated/nonexistent notes/decisions.md citation: date {d} not found in notes/decisions.md")

        # 5. Backward date immediately attached to decisions.md (e.g. `2026-12-20 notes/decisions.md`)
        if not found_specific:
            bm = _BACK_ATTACHED_DATE_RE.search(before)
            if bm:
                d = bm.group(1)
                if not index["exists"] or d not in index["dates"]:
                    add(f"fabricated/nonexistent notes/decisions.md citation: date {d} not found in notes/decisions.md")

    return problems


def check_citation_sources(root, data=None, status_rows=(), *, ref=None, base="main", index=None):
    """Validate `notes/decisions.md` citations across active reconciliations and status rows against merge-base
    `notes/decisions.md`. Returns [(where, problem_message)]."""
    if index is None:
        index = decisions_index(root, ref=ref, base=base)
    findings = []
    if data:
        for r in reconciled(data):
            for prob in validate_decision_citations(root, r.get("reason", ""), index=index):
                findings.append((f"reconciled {r.get('file', '?')} {r.get('name') or r.get('id', '?')[:8]}", prob))
    for row in status_rows or ():
        for prob in validate_decision_citations(root, str(row.get("notes") or ""), index=index):
            findings.append((f"status {row.get('rva', '?')} {row.get('name', '')}".strip(), prob))
    return findings


# ---------------------------------------------------------------------------
# 5. Function-level implementation kill coverage on newly verified bodies
# ---------------------------------------------------------------------------

# Adapter/hook-wrapper qualifier patterns: plural `*Adapters` / `HookWrapper(s)` containers.
# Real game classes with singular `Adapter` (e.g. `cRZStdAdapter`, `cDisplayAdapter`) are NOT matched here.
_ADAPTER_SEG_RE = re.compile(r"(?:^|::)(?:\w*adapters|hook_?wrappers?)(?:$|::)", re.I)
_ADAPTER_NS_RE = re.compile(r"\bnamespace\s+(\w*adapters|hook_?wrappers?)\s*$", re.I)
_FASTCALL_RE = re.compile(r"\b__fastcall\b")
_FASTCALL_DUMMY_EDX_RE = re.compile(
    r"^(?:const\s+)?(?:void\s*\*|int|unsigned(?:\s+int)?|uint32_t|uintptr_t|size_t)(?:\s+(?:_?edx|_?unused\w*|dummy\w*))?$",
    re.I,
)
_DELETING_DTOR_RE = re.compile(r"\b(?:deleting\s+destructor|deletingdestructor)\b", re.I)
# Structural adjustor/vtordisp/thunk markers in status row `name` ONLY (never free-text `notes`).
_ADJUSTOR_THUNK_NAME_RE = re.compile(
    r"(?:\b(?:adjustor|vtordisp)\b|_vtordisp\b|\[thunk\]|\bthunk\s+(?:from|to)\b|\bthunk\s*\(shared_vf_[0-9a-fA-F]+\))",
    re.I,
)
_CONTROL_FLOW_RE = re.compile(r"\b(?:if|else|for|while|do|switch|case|try|catch|goto)\b|\?|&&|\|\|")
_COMPOUND_OR_CMP_OP_RE = re.compile(r"==|!=|<=|>=|<<|>>|\+=|-=|\*=|/=|%=|&=|\|=|\^=")
_BINARY_OP_RE = re.compile(r"(?:[A-Za-z0-9_)\]])\s*(?:\+|-|\*|/|%|&|\||\^|<|>)\s*(?=[A-Za-z0-9_(\"'*&!~-])")
_CAST_RE = re.compile(r"\b(?:static|reinterpret|const|dynamic)_cast\s*<[^<>]*>")
_RVA_LITERAL_RE = re.compile(r"\b0[xX]([0-9a-fA-F]{4,8})\b")


def is_adapter_qual(qual):
    """Whether a qualified C++ function name belongs to a plural `*Adapters` or `HookWrapper(s)` container."""
    if not qual:
        return False
    return bool(_ADAPTER_SEG_RE.search(qual))


def _adapter_namespace_spans(blanked):
    """[(open_brace, close_brace)] of `namespace *Adapters { ... }` blocks in `blanked` C++ text."""
    spans = []
    stack = []
    seg = 0
    for i, c in enumerate(blanked):
        if c == "{":
            header = blanked[seg:i].strip()
            is_adapter_ns = bool(_ADAPTER_NS_RE.search(header)) and "(" not in header
            stack.append((is_adapter_ns, i))
            seg = i + 1
        elif c == "}":
            if stack:
                is_adapter_ns, start = stack.pop()
                if is_adapter_ns:
                    spans.append((start, i))
            seg = i + 1
        elif c == ";":
            seg = i + 1
    return spans


def _is_thin_forwarding_body(blanked, blk):
    """Whether `blk`'s body is a thin forwarding wrapper (no control flow, <= 2 statements delegating via `->`,
    placement `::new`, or a direct forwarding call)."""
    body = blanked[blk.open + 1:blk.close].strip()
    if not body:
        return True
    if "{" in body or "}" in body or _CONTROL_FLOW_RE.search(body):
        return False
    stmts = [s.strip() for s in body.split(";") if s.strip()]
    if len(stmts) > 2:
        return False
    last = stmts[-1]
    return "->" in last or "::new" in last or bool(re.search(r"\b[A-Za-z_~]\w*\s*\(", last))


def is_adapter_block(text, blk, *, blanked=None, ns_spans=None):
    """Whether a C++ function block `blk` is a thin hook forwarding adapter rather than a real implementation body:
      1. It is a `__fastcall` hook wrapper taking a dummy EDX second parameter (`void *`, `int`, etc.) whose body is a
         thin forwarding thunk (regardless of enclosing class/struct/file name), OR
      2. Its qualified name is under a plural `*Adapters` / `HookWrapper(s)` struct or `namespace *Adapters` block AND
         it is either a thin forwarding thunk or a `__fastcall` hook wrapper.

    Real classes with `Adapter` in their name (e.g. `cRZStdAdapter::Write`, `cDisplayAdapter::Init`) or real
    implementation bodies living in `*Adapter*` files are NOT misclassified as adapters.
    """
    if blanked is None:
        import cppblocks
        blanked = cppblocks.blank(text)
    if ns_spans is None:
        ns_spans = _adapter_namespace_spans(blanked)
    header = blanked[blk.start:blk.open]
    is_fastcall = bool(_FASTCALL_RE.search(header))
    thin_body = _is_thin_forwarding_body(blanked, blk)
    if is_fastcall and thin_body:
        pm = re.search(r"\(([^)]*)\)", header)
        if pm:
            params = [p.strip() for p in pm.group(1).split(",") if p.strip()]
            if len(params) >= 2 and _FASTCALL_DUMMY_EDX_RE.search(params[1]):
                return True
    in_adapter_container = is_adapter_qual(blk.qual) or any(start < blk.open < end for start, end in ns_spans)
    if in_adapter_container and (thin_body or is_fastcall):
        return True
    return False


def is_trivial_body(text, blk, *, blanked=None):
    """Documented trivial-boilerplate rule for function-level kill coverage.

    A C++ function body is **trivial boilerplate** (exempt from requiring its own dedicated mutant kill) iff its
    comment-and-string-blanked body inside `{ ... }` has:
      - NO control flow or short-circuit logic (`if`, `else`, `for`, `while`, `do`, `switch`, `case`, `try`, `catch`,
        `goto`, `?`, `&&`, `||`) and NO nested `{ ... }` blocks; AND
      - EITHER:
        (a) empty body `{}` (no-ops, empty destructors, initializer-only constructors; one the .cpp writes as
            `Foo::Foo() = default;` has no block and is exempted the same way, `_defaulted_here`), OR
        (b) at most ONE statement (`<= 1` semicolon) with NO binary arithmetic, bitwise, shift, comparison, or compound
            assignment operators (so simple 1-line getters `return mX;`, setters `mX = v;`, constant returns
            `return true;`, refcount `return ++mRefCount;`, and 1-line pure forwarders `return Base::Foo(a);` are
            exempt, whereas `(mFlags & 4) != 0`, `a + b`, `mFlags |= 4`, multi-statement bodies, and any branch/loop
            are NONTRIVIAL and require >= 1 fresh implementation-level killed mutant).
    """
    if blanked is None:
        import cppblocks
        blanked = cppblocks.blank(text)
    body = blanked[blk.open + 1:blk.close].strip()
    if not body:
        return True
    if "{" in body or "}" in body:
        return False
    if _CONTROL_FLOW_RE.search(body):
        return False
    stmts = [s.strip() for s in body.split(";") if s.strip()]
    if len(stmts) > 1:
        return False
    stmt = stmts[0]
    # Remove leading `return`, cast template brackets, member arrows, scope operators, and unary ++/--
    # before checking binary operators (so `return -1;`, `return &mX;`, `return *p;` stay trivial).
    cleaned = re.sub(r"^\s*return\b", "", stmt)
    cleaned = _CAST_RE.sub("cast", cleaned)
    cleaned = cleaned.replace("->", ".").replace("::", "_").replace("++", " ").replace("--", " ")
    if _COMPOUND_OR_CMP_OP_RE.search(cleaned):
        return False
    if _BINARY_OP_RE.search(cleaned):
        return False
    return True


_DEFAULTED_RE = re.compile(r"((?:[A-Za-z_]\w*(?:<[^;{}()]*>)?\s*::\s*)+~?\s*[A-Za-z_]\w*)\s*\([^;{}()]*\)\s*"
                           r"(?:noexcept\b\s*(?:\([^;{}()]*\)\s*)?)?=\s*default\s*;")


def _defaulted_here(root, rel, quals, cache):
    """Whether `rel`, a .cpp, defines a constructor or destructor named by `quals` out of line as `Foo::Foo() = default;`:
    what `Foo::Foo() {}` is to is_trivial_body. An assignment operator so defined does work of its own, and doesn't count."""
    parsed = _parse_file_blocks(root, rel, cache) if rel.endswith((".cpp", ".cc", ".cxx")) else None
    if not parsed or not any(_special_member(q) for q in quals):
        return False
    names = (re.sub(r"\s+", "", m.group(1)) for m in _DEFAULTED_RE.finditer(parsed[1]))
    return any(_special_member(name) and _qual_matches(name, quals) for name in names)


def _row_sources(row):
    return [part.strip().replace("\\", "/") for part in re.split(r"[,;]", str(row.get("src") or "")) if part.strip()]


def _entry_quals(row):
    """Candidate qualified names for a status row (`cFoo::Bar (slot 3)` -> ['cFoo::Bar']; `cA::X/Y` -> ['cA::X', 'cA::Y'])."""
    head = re.split(r"\s*[(\[]", str(row.get("name") or ""), maxsplit=1)[0].strip()
    if not head:
        return []
    parts = [p.strip() for p in head.split("/") if p.strip()]
    out = [head] if "/" not in head else []
    prefix = head.rsplit("::", 1)[0] + "::" if "::" in head else ""
    for p in parts:
        q = p if ("::" in p or not prefix) else prefix + p
        if q not in out:
            out.append(q)
    return out


def _qual_matches(blk_qual, row_quals):
    if not blk_qual:
        return False
    for q in row_quals:
        if blk_qual == q or blk_qual.endswith("::" + q) or q.endswith("::" + blk_qual):
            return True
    return False


def _companion_headers(root, srcs):
    """Companion `.h`/`.hpp` files beside `.cpp` sources in `srcs` (for inline methods declared in the header)."""
    out = []
    root_p = Path(root)
    seen = set(srcs)
    for rel in srcs:
        p = Path(rel)
        if p.suffix.lower() in (".cpp", ".cc", ".cxx", ".c"):
            stem = p.name.split(".")[0]
            for ext in (".h", ".hpp"):
                cand = (p.parent / f"{stem}{ext}").as_posix()
                if cand not in seen and (root_p / cand).is_file():
                    seen.add(cand)
                    out.append(cand)
    return out


def _parse_file_blocks(root, rel, cache):
    """Cached `(text, blanked, [(blk, is_adapter, line)])` for `rel` under `root`."""
    if rel in cache:
        return cache[rel]
    import cppblocks
    path = Path(root) / rel
    try:
        text = path.read_bytes().decode("utf-8")
    except (OSError, UnicodeDecodeError):
        cache[rel] = None
        return None
    blanked = cppblocks.blank(text)
    ns_spans = _adapter_namespace_spans(blanked)
    items = []
    for blk in cppblocks.blocks(text):
        if blk.kind != "function":
            continue
        adapter = is_adapter_block(text, blk, blanked=blanked, ns_spans=ns_spans)
        line = text.count("\n", 0, blk.start) + 1
        items.append((blk, adapter, line))
    cache[rel] = (text, blanked, items)
    return cache[rel]


def adapter_target(root, target, cache=None):
    """Whether a mutation target (file, function) is a hook forwarding adapter and nothing else: False for a target
    outside a function, or when a real function in the file has the same qualified name."""
    rel, qual = target
    parsed = _parse_file_blocks(root, rel, {} if cache is None else cache)
    kinds = {adapter for blk, adapter, _ in parsed[2] if blk.qual == qual} if parsed and qual else set()
    return kinds == {True}


def _edit_blocks(root, rel, edits, cache):
    """Locate the enclosing `(blk, is_adapter)` for each edit of a mutant in `rel`."""
    parsed = _parse_file_blocks(root, rel, cache)
    if not parsed:
        return []
    text, _, items = parsed
    crlf = "\r\n" in text
    blks = [blk for blk, _, _ in items]
    by_span = {(blk.start, blk.close): (blk, adapter) for blk, adapter, _ in items}
    import cppblocks
    found = []
    work = text
    for old, new in _norm_edits(edits):
        if crlf and "\r" not in old:
            old = old.replace("\n", "\r\n")
            new = new.replace("\n", "\r\n")
        at = work.find(old) if old else -1
        if at >= 0:
            # Map offset in original text when possible (exact for single-edit mutants; close for multi-edit).
            orig_at = text.find(old)
            blk = cppblocks.enclosing(blks, orig_at if orig_at >= 0 else at)
            if blk is not None:
                found.append(by_span[(blk.start, blk.close)])
            work = work.replace(old, new, 1)
    return found


ATTRIBUTIONS = ("direct", "shared_overload", "defaulted_member", "caller_mediated")


def _special_member(qual):
    """Whether `cFoo::cFoo`, `cFoo::~cFoo` or `cFoo::operator=`: what the compiler can write itself."""
    parts = re.sub(r"<[^<>]*>", "", qual).split("::")
    return parts[-1].startswith("~") or parts[-1].replace(" ", "") == "operator=" or (
        len(parts) > 1 and parts[-1] == parts[-2])


def required_sources(root, changed_src, new_verified, structural, *, changed_tests=(), changed_verified=None, coverage=None):
    """(plan, standing), sorted: the sources a branch must have mutants for, as every gate asks (review_packet.py's
    --ready-to-freeze and --final, guard.py), so that what the first lets through the others don't refuse.

    plan       the active frozen plan must pin a mutant in each (or in a header it includes): the changed files with the
               newly verified nontrivial bodies, or named by a row no body was found for, and the `structural` ones
    standing   a fresh mutant result must exist for each: the `structural` ones and, with new verified rows, the .cpps of
               the verified rows the branch adds or edits (`changed_verified`, default the new ones) when it changes the
               .cpp or the row's test file"""
    changed, tests = set(changed_src), set(changed_tests)
    plan = set(structural)
    if not new_verified:
        return sorted(plan), sorted(plan)
    coverage = coverage or function_coverage(root, new_verified, data=None, results=[])
    for body in coverage["nontrivial_bodies"]:
        if body["file"] in changed:
            plan.add(body["file"])
        else:
            plan.update(src for row in new_verified if str(row.get("rva") or "").lower() in body["rvas"]
                        for src in _row_sources(row) if src in changed)
    plan.update(src for row in coverage["unmapped"] for src in _row_sources(row) if src in changed)
    rows = changed_verified if changed_verified is not None else new_verified
    standing = {src for row in rows for src in _row_sources(row)
                if src.endswith(".cpp") and (src in changed or row.get("test") in tests)}
    return sorted(plan), sorted(standing | set(structural))


def standing_missing(root, data, sources, *, proposed_files=()):
    """The `sources` no mutant result stands for: a .cpp none was run or planned in, a header neither mutated nor included
    by a mutated .cpp. (Unlike plan_file_coverage, a mutated header does not stand for the .cpp that includes it.)
    `proposed_files`: as there."""
    import mutate
    mutated = {norm_manifest(f) for f in proposed_files}
    if data:
        mutated |= {f for f, _ in expected(data)} if enforced(data) else set()
        mutated |= {f for run in data["runs"] if run.get("total", 0) > 0 for f in run.get("mutated_files", {})}
    out = [s for s in sorted({norm_manifest(s) for s in sources}) if s not in mutated]
    headers = [s for s in out if s.lower().endswith(mutate.HEADER_SUFFIXES)]
    if headers:
        cpps = [f for f in mutated if f.endswith(".cpp") and (Path(root) / f).is_file()]
        reached = {h.lower() for h in mutate.header_closure(Path(root), cpps)} if cpps else set()
        out = [s for s in out if s not in headers or s.lower() not in reached]
    return out


def uncovered_tag(body):
    """Why kills that exist don't cover a body of function_coverage()["uncovered"], for its line; empty without any."""
    if body.get("adapter_only_match"):
        return " (adapter-only match, needs implementation kill)"
    if body.get("supplemental_count"):
        return " (only crash/timeout kills: needs one by a failed comparison)"
    return " (adapter-only kill)" if body.get("adapter_only") else ""


def function_coverage(root, verified_rows, data=None, results=None, *, proposed_mutants=None):
    """Compute function-level implementation-level kill coverage for newly `verified` status rows.

    - In final mode (`proposed_mutants is None`): counts ONLY fresh kills in `results` (or evaluated from `data`).
    - In preflight mode (`proposed_mutants` is a list of mutant dicts): counts BOTH already-fresh kills from
      `data`/`results` AND proposed implementation-level mutants from `proposed_mutants` so preflight distinguishes
      already-killed bodies from bodies still needing a kill.

    A kill that counts is an ordinary one (ORDINARY_KILL: a test's comparison failed). One that only crashed the runner or
    timed out shows that the mutant did something, not that a test checks the result: it goes into "supplemental_count"
    and never covers a body by itself.

    Adapter-only kills (`*Adapters::*`, `namespace *Adapters`, thin `__fastcall` forwarding thunks) are tracked
    separately and NEVER satisfy coverage for a real nontrivial implementation body. Rows matching ONLY an adapter
    forwarding thunk (no real implementation body found) are marked `uncovered` (`adapter_only_match=True`) rather than
    silently skipped or unmapped.

    Every row credited or required through a nontrivial body is also attributed (each body's "attribution": {category:
    [rvas]}, and the totals in the result's "attribution"), as only the first kind shows that a kill is the row's own:
      direct            its name is that one body's
      shared_overload   its name is several overloads' ("overloads"; "overloads_killed" of them have a kill): the kill may
                        be another overload's
      defaulted_member  a constructor, destructor or assignment with no body of its own, matched by the RVA in another
                        body's comment
      caller_mediated   any other function matched so: inlined into, or folded with, the body that names its RVA

    Exemptions use ONLY structural facts: deleting destructors (row `name`), structural adjustor/vtordisp thunks (row
    `name`), `shared_vf_*` (row `name`), shared multi-face bodies, and `is_trivial_body` source inspection — NEVER
    free-text `notes` substrings. Rows that cannot be mapped to any C++ body and are not structurally exempt are
    returned in `unmapped` (surfaced in preflight and hard-blocking in `--final` and `guard.py`).
    """
    cache = {}
    root_p = Path(root)

    # 1. Collect fresh implementation-level kills and (in preflight) proposed implementation-level targets.
    impl_span_kills = {}          # (file, blk.start, blk.close) -> fresh kill count
    target_only_qual_kills = {}   # (file, blk.qual) -> fresh kill count (fallback when edits absent)
    other_span_kills, other_qual_kills = {}, {}  # the same for crash-only and timeout kills
    impl_span_proposed = {}       # (file, blk.start, blk.close) -> proposed mutant count
    adapter_methods = set()       # (file, bare_method_name) hit inside adapters

    def record_hit(rel, edits, targets, span_counts, qual_counts):
        hits = _edit_blocks(root_p, rel, edits, cache) if edits else []
        if hits:
            parsed = _parse_file_blocks(root_p, rel, cache)
            blanked = parsed[1] if parsed else ""
            for blk, adapter in hits:
                if adapter:
                    bare = blk.qual.rsplit("::", 1)[-1]
                    adapter_methods.add((rel, bare))
                    if blanked:
                        for called in re.findall(r"(?:->|\.)\s*([A-Za-z_~]\w*)\s*\(", blanked[blk.open:blk.close]):
                            adapter_methods.add((rel, called))
                else:
                    span = (rel, blk.start, blk.close)
                    span_counts[span] = span_counts.get(span, 0) + 1
            return
        for tf, tq in targets or ():
            if not tq:
                continue
            if is_adapter_qual(tq):
                adapter_methods.add((tf, tq.rsplit("::", 1)[-1]))
            elif qual_counts is not None:
                qkey = (tf, tq)
                qual_counts[qkey] = qual_counts.get(qkey, 0) + 1

    # Always inspect existing fresh kills when `results` or `data` is provided (both final and preflight).
    if results is None and data and enforced(data):
        results = evaluate(Tree(root_p), data)
    for r in results or ():
        if r.status != "fresh" or not r.record:
            continue
        kind = kill_class(r.record)
        if kind not in KILL_CLASSES:
            continue
        edits = r.record.get("edits") or (r.info.get("edits") if r.info else None)
        targets = r.record.get("targets") or (r.info.get("targets") if r.info else None)
        record_hit(r.file, edits, targets, *((impl_span_kills, target_only_qual_kills) if kind == ORDINARY_KILL else
                                             (other_span_kills, other_qual_kills)))

    if proposed_mutants is not None:
        for m in proposed_mutants:
            if not isinstance(m, dict) or not m.get("file"):
                continue
            try:
                rel = Path(os.path.relpath(root_p / m["file"], root_p)).as_posix()
            except ValueError:
                rel = str(m["file"]).replace("\\", "/")
            edits = m["edits"] if "edits" in m else ([{"old": m["old"], "new": m["new"]}] if "old" in m and "new" in m else [])
            record_hit(rel, edits, [], impl_span_proposed, None)

    # 2. Map each newly verified row to its C++ implementation body (deduplicated by shared body).
    bodies = {}  # body_key -> dict
    exempt = []
    unmapped = []
    shared_row_count = 0

    for row in verified_rows or ():
        if row.get("status") != "verified":
            continue
        rva = str(row.get("rva") or "").lower()
        name = str(row.get("name") or "")
        srcs = _row_sources(row)

        if _DELETING_DTOR_RE.search(name):
            exempt.append({"rva": rva, "name": name, "file": srcs[0] if srcs else "", "reason": "deleting destructor"})
            continue

        quals = _entry_quals(row)
        bare_quals = {q.rsplit("::", 1)[-1] for q in quals if q}
        search_files = [*srcs, *_companion_headers(root_p, srcs)]
        matched = []          # [(rel, blk, line, text, blanked)] non-adapter real bodies
        adapter_matched = []  # [(rel, blk, line)] adapter forwarding thunks only

        for rel in search_files:
            parsed = _parse_file_blocks(root_p, rel, cache)
            if not parsed:
                continue
            text, blanked, items = parsed
            for blk, adapter, line in items:
                if adapter:
                    bare_blk = blk.qual.rsplit("::", 1)[-1]
                    if _qual_matches(blk.qual, quals) or bare_blk in bare_quals:
                        adapter_matched.append((rel, blk, line))
                    continue
                if _qual_matches(blk.qual, quals):
                    matched.append((rel, blk, line, text, blanked))

        if not matched:  # a constructor or destructor the .cpp defines as `= default` is one with an empty body
            rel = next((rel for rel in srcs if _defaulted_here(root_p, rel, quals, cache)), None)
            if rel:
                exempt.append({"rva": rva, "name": name, "file": rel, "reason": "trivial boilerplate"})
                continue

        # Fallback: match a block whose leading comment mentions this row's RVA.
        by_comment = not matched
        if not matched and rva:
            try:
                norm_rva = hex(int(rva, 16))
            except ValueError:
                norm_rva = rva
            import cppblocks
            for rel in search_files:
                parsed = _parse_file_blocks(root_p, rel, cache)
                if not parsed:
                    continue
                text, blanked, items = parsed
                for blk, adapter, line in items:
                    cstart = cppblocks.leading_comment_start(text, blk.start)
                    head_text = text[cstart:blk.open]
                    if any(hex(int(h, 16)) == norm_rva for h in _RVA_LITERAL_RE.findall(head_text)):
                        if adapter:
                            adapter_matched.append((rel, blk, line))
                        else:
                            matched.append((rel, blk, line, text, blanked))

        if not matched:
            # Structural exemptions on `name` ONLY (never free-text `notes` substrings).
            if name.startswith("shared_vf_"):
                exempt.append({"rva": rva, "name": name, "file": srcs[0] if srcs else "", "reason": "shared_vf"})
            elif _ADJUSTOR_THUNK_NAME_RE.search(name):
                exempt.append({"rva": rva, "name": name, "file": srcs[0] if srcs else "", "reason": "adjustor/thunk"})
            elif adapter_matched:
                # Only an adapter forwarding thunk matched (no real implementation body found):
                # mark as uncovered ("needs implementation kill") rather than silently skipping or unmapping.
                rel, blk, line = adapter_matched[0]
                body_key = ("adapter", rel, blk.start, blk.close)
                if body_key in bodies:
                    shared_row_count += 1
                    entry = bodies[body_key]
                    if rva and rva not in entry["rvas"]:
                        entry["rvas"].append(rva)
                    if name and name not in entry["names"]:
                        entry["names"].append(name)
                else:
                    bodies[body_key] = {
                        "file": rel,
                        "qual": blk.qual,
                        "line": line,
                        "rvas": [rva] if rva else [],
                        "names": [name] if name else [],
                        "covered": False,
                        "kill_count": 0,
                        "supplemental_count": 0,
                        "proposed_count": 0,
                        "adapter_only": True,
                        "adapter_only_match": True,
                    }
            else:
                unmapped.append({"rva": rva, "name": name, "src": ", ".join(srcs)})
            continue

        # If all matched real blocks are trivial boilerplate, exempt the row.
        nontrivial_matches = [(rel, blk, line) for rel, blk, line, text, blanked in matched
                              if not is_trivial_body(text, blk, blanked=blanked)]
        if not nontrivial_matches:
            exempt.append({
                "rva": rva,
                "name": name,
                "file": matched[0][0],
                "reason": "trivial boilerplate",
            })
            continue

        # Single block match: exact span key. Multiple overloads with same qual: shared (file, qual) key.
        if len(nontrivial_matches) == 1:
            rel, blk, line = nontrivial_matches[0]
            body_key = ("span", rel, blk.start, blk.close)
            kill_count = (impl_span_kills.get((rel, blk.start, blk.close), 0)
                          + target_only_qual_kills.get((rel, blk.qual), 0))
            proposed_count = impl_span_proposed.get((rel, blk.start, blk.close), 0)
        else:
            rel, blk, line = nontrivial_matches[0]
            body_key = ("qual", rel, blk.qual)
            kill_count = (sum(impl_span_kills.get((r_, b_.start, b_.close), 0) for r_, b_, _ in nontrivial_matches)
                          + target_only_qual_kills.get((rel, blk.qual), 0))
            proposed_count = sum(impl_span_proposed.get((r_, b_.start, b_.close), 0) for r_, b_, _ in nontrivial_matches)

        attribution = ("shared_overload" if len(nontrivial_matches) > 1 and not by_comment else "direct" if not by_comment
                       else "defaulted_member" if any(_special_member(q) for q in quals) else "caller_mediated")
        covered = (kill_count > 0) if proposed_mutants is None else (kill_count > 0 or proposed_count > 0)
        bare = blk.qual.rsplit("::", 1)[-1]
        adapter_only = (not covered) and ((rel, bare) in adapter_methods)
        if body_key in bodies:
            shared_row_count += 1
            entry = bodies[body_key]
            if rva and rva not in entry["rvas"]:
                entry["rvas"].append(rva)
            if name and name not in entry["names"]:
                entry["names"].append(name)
        else:
            bodies[body_key] = {
                "file": rel,
                "qual": blk.qual,
                "line": line,
                "rvas": [rva] if rva else [],
                "names": [name] if name else [],
                "covered": covered,
                "kill_count": kill_count,
                "supplemental_count": (sum(other_span_kills.get((r_, b_.start, b_.close), 0)
                                           for r_, b_, _ in nontrivial_matches) + other_qual_kills.get((rel, blk.qual), 0)),
                "proposed_count": proposed_count,
                "adapter_only": adapter_only,
                "adapter_only_match": False,
                "attribution": {},
                "overloads": len(nontrivial_matches),
                "overloads_killed": sum(impl_span_kills.get((r_, b_.start, b_.close), 0) > 0
                                        for r_, b_, _ in nontrivial_matches),
            }
        bodies[body_key]["attribution"].setdefault(attribution, []).append(rva)

    attributed = dict.fromkeys(ATTRIBUTIONS, 0)
    for b in bodies.values():
        for kind, rvas in b.get("attribution", {}).items():
            attributed[kind] += len(rvas)
    nontrivial_list = sorted(bodies.values(), key=lambda b: (b["file"], b["line"], b["qual"]))
    uncovered = [b for b in nontrivial_list if not b["covered"]]
    return {
        "total_rows": sum(1 for r in (verified_rows or ()) if r.get("status") == "verified"),
        "nontrivial_bodies": nontrivial_list,
        "uncovered": uncovered,
        "exempt": exempt,
        "unmapped": unmapped,
        "shared_row_count": shared_row_count,
        "attribution": attributed,
    }
