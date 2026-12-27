#!/usr/bin/env python3
"""Which lines of a src/ file did a difftest filter never run? Line coverage of our code under the differential tests.
(tools/coverage.py is a different thing: in-game coverage of the original.)

  tools/difftest.ps1 -Config RelWithDebInfo -BuildOnly         # once; 12 minutes cold, then incremental
  tools/py -I tools/coverage_lines.py src/ts/cTSEffectsManager.cpp  # auto-selects paired tests/ from db/status/
  tools/py -I tools/coverage_lines.py --filter ts_effects_manager src/ts/cTSEffectsManager.cpp
  ... --all                                                    # also the ranges hidden as destructors
  tools/py -I tools/coverage_lines.py --branch HEAD            # the src/*.cpp the branch changed (vs main), tested by
                                                               # the tests/ files it changed (or paired tests from db/status/)
  ... --skip-missing                                           # no OpenCppCoverage, build or PDB: say so, exit 0
  ... --selective                                              # build and run only the tests/ files the filter needs
  ... --no-selective                                           # the full runner in build/ (the default), built beforehand

--selective needs no earlier build: it builds difftest from those files alone (tools/covselect.py) in build-cov/, a tree
of its own sharing the compile cache, and leaves build/ alone. Only the measured src/*.cpp files are compiled with debug
info (/Z7, TS2_COV_SOURCES): everything else is the Release object another checkout already cached, and the PDB stays small.
A measured header puts it back on every object. A subset that fails to link for want of a class's
symbols (tests/vt_pairs.cpp names vtables that only the class's own tests emit) gets the tests/ files naming that class
added and is built again; they are remembered in build-cov/.cov-support.json. When the files can't be told from source,
the subset still doesn't link, or an expected test didn't run, it says why ("fallback: ...") and uses the full build/ difftest instead,
building it first. A --filter you gave is never the reason: when a part of it selects no test the tool stops (exit 2) before
building anything and names the part, since the full build costs over an hour and 12 GB; --no-selective asks for the full
runner. With --selective a failed test is exit 1 (and never a fallback). Its hit lines are the full runner's;
it can list more missed ones, functions no test refers to, which the full runner's link drops (build-cov/ links
/OPT:NOREF so that a function only tests outside the subset refer to stays listed).

Prints one line per function with missed lines (most missed first), then one line per missed range,
with the range's first source line (`fn` before it: from a function's opening brace,
so read it as "inlined or byte-matched?" first); a clean file prints only its totals. Runs
OpenCppCoverage (local/tools, checked against the pinned hash) over a RelWithDebInfo difftest.exe, whose code is Release's.
It reads missed lines, not missed branches: docs/lane/test/mutation-and-coverage.md, "Line coverage", has what a hit and a miss mean.
"""
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path, PurePosixPath

sys.path.insert(0, str(Path(__file__).resolve().parent))
import covselect  # noqa: E402
import testfilter  # noqa: E402
import testselect  # noqa: E402

OCC_RELATIVE = Path("local/tools/opencppcoverage-0.9.9.0/OpenCppCoverage.exe")
OCC_SHA256 = "81b901fd01bf8bcdc93b8622e2c2032225e465aeb30d33e8977e417388957acf"
BELOW_NORMAL_PRIORITY_CLASS = 0x4000


def main_root(here):
    out = subprocess.run(["git", "-C", str(here), "rev-parse", "--path-format=absolute", "--git-common-dir"],
                         capture_output=True, text=True, check=True).stdout.strip()
    return Path(out).parent


def parse_lines(xml_text, source):
    """{line: hits} for one source file (a path ending in `source`) of a cobertura report, the most hits of each line:
    a file can appear once per module. Cobertura's paths have no drive letter, so the match is on the path's end."""
    want = PurePosixPath(source.replace("\\", "/")).parts
    lines = {}
    for c in ET.fromstring(xml_text).iter("class"):
        parts = PurePosixPath(c.get("filename", "").replace("\\", "/")).parts
        if parts[-len(want):] != want:
            continue
        for line in c.iter("line"):
            n = int(line.get("number"))
            lines[n] = max(lines.get(n, 0), int(line.get("hits")))
    return lines


def missed_ranges(lines):
    """(first, last) of each run of missed lines; a line with no code between two missed lines doesn't end a run."""
    ranges = []
    for n in sorted(lines):
        if lines[n]:
            continue
        if ranges and not any(k in lines for k in range(ranges[-1][1] + 1, n)):
            ranges[-1] = (ranges[-1][0], n)
        else:
            ranges.append((n, n))
    return ranges


def is_destructor(source_lines, first, last):
    """A range inside a destructor's definition: the compiler's exception-unwind copy of an inlined destructor has line
    entries of its own and runs only if something throws, so these read as missed even when the destructor ran."""
    return last - first < 12 and any("~" in text for text in source_lines[max(first - 3, 0):first])


def is_whole_function(source_lines, first):
    """A range from a function's opening brace: nothing of that function's own copy ran. Often the code did run, inlined
    into an adapter or a caller; or the row is a byte match and has no test."""
    return any(text == "{" for text in source_lines[max(first - 2, 0):first])


def snippet(source_lines, first, last):
    """The first line of the range with code on it."""
    for text in source_lines[first - 1:last]:
        text = text.strip()
        if text not in ("", "{", "}"):
            return text
    return ""


def report(source, lines, source_lines, show_all=False, width=90):
    """The text for one file: a totals line, then a line per range (destructor ranges counted unless show_all)."""
    ranges = missed_ranges(lines)
    missed = sum(1 for hits in lines.values() if not hits)
    out = [f"{source}: {len(lines)} lines with code, {missed} missed"]
    if missed == len(lines):
        return out + ["  the filter never reaches this file"]
    for name, m, t in function_summary(lines, source_lines):
        out.append(f"  in {name}: {m} of {t} lines missed")
    hidden = 0
    for first, last in ranges:
        if not show_all and is_destructor(source_lines, first, last):
            hidden += 1
            continue
        where = f"{first}" if first == last else f"{first}-{last}"
        tag = "fn " if is_whole_function(source_lines, first) else ""
        out.append(f"  {where:<11} {tag}{snippet(source_lines, first, last)[:width]}")
    if hidden:
        out.append(f"  ({hidden} destructor range(s) hidden, usually exception-unwind copies; --all shows them)")
    return out


NOT_FUNCTION_NAMES = {"__declspec", "alignas", "decltype", "__attribute__"}  # name( ... ) before the function's
FUNCTION_NAME = re.compile(r"(~?[A-Za-z_]\w*(?:::~?[A-Za-z_]\w*)*(?:::operator\s*[^\s(]+)?)\s*\(")


def function_spans(source_lines):
    """[(first, last, name)] of the functions defined at column 0, from the signature's first line: a body opens with a line
    that is exactly `{` or a signature line ending in `{` at column 0, and closes at the next line that is exactly `}`.
    The name is the first qualified identifier before a `(` in the signature lines above the brace."""
    spans = []
    i = 0
    n = len(source_lines)
    while i < n:
        text = source_lines[i]
        opens = text == "{" or (text.endswith("{") and not text[:1].isspace() and "(" in text
                                and not text.startswith(("namespace", "struct", "class", "enum", "union", "extern")))
        if not opens:
            i += 1
            continue
        sig = [] if text == "{" else [text]
        k = i - 1
        while text == "{" and k >= 0 and source_lines[k].strip() and not source_lines[k].startswith(("}", "//", "#")):
            sig.insert(0, source_lines[k])
            if "(" in source_lines[k] and not source_lines[k][:1].isspace():
                break
            k -= 1
        names = [m for m in FUNCTION_NAME.findall(" ".join(sig)) if m not in NOT_FUNCTION_NAMES]
        end = i + 1
        while end < n and source_lines[end] != "}":
            end += 1
        if names:
            spans.append((i + 1 - (len(sig) if text == "{" else 0), end + 1, names[0]))
        i = end + 1
    return spans


def function_summary(lines, source_lines):
    """[(name, missed, total)] of each function with a missed line, most missed first (lines outside the functions
    function_spans finds, such as in-class bodies, are left to the range lines)."""
    spans = function_spans(source_lines)
    counts = {}
    for n, hits in lines.items():
        name = next((nm for first, last, nm in spans if first <= n <= last), None)
        if name is None:
            continue
        missed, total = counts.get(name, (0, 0))
        counts[name] = (missed + (0 if hits else 1), total + 1)
    rows = [(name, m, t) for name, (m, t) in counts.items() if m]
    return sorted(rows, key=lambda r: (-r[1], r[0]))


def summary_line(output):
    """The runner's totals line, or None if the run never reached it."""
    found = re.findall(r"^\d+ run, \d+ failed.*$", output, re.M)
    return found[-1] if found else None


def branch_selection(names):
    """(sources, filter stems) from a branch's changed paths: src/ .cpp files (headers carry little line data) and the
    stems of the tests/ .cpp files, which difftest's --filter takes as a comma list."""
    sources = sorted(p for p in names if p.startswith("src/") and p.endswith(".cpp") and not p.startswith("src/hook/tables/"))
    stems = sorted({PurePosixPath(p).stem for p in names if p.startswith("tests/") and p.endswith(".cpp")})
    return sources, stems


def auto_filter_stems(entries, sources):
    """Test file stems paired with `sources` in db/status/*.jsonl (by source unit, e.g. Foo.size.cpp -> Foo)."""
    stems = set()
    for src in sources:
        unit = testselect.unit_of(src)
        for entry in testselect.entries_of(entries, unit):
            for part in re.split(r"[,;]", entry.get("test") or ""):
                part = part.strip().replace("\\", "/")
                if part.startswith("tests/") and part.endswith(".cpp"):
                    stems.add(PurePosixPath(part).stem)
    return sorted(stems)


def changed_paths(root, branch, base="main"):
    """Files the branch changed and still has (git diff --diff-filter=d base...branch)."""
    out = subprocess.run(["git", "-C", str(root), "diff", "--name-only", "--diff-filter=d", f"{base}...{branch}"],
                         capture_output=True, text=True, check=True).stdout
    return [line.strip() for line in out.splitlines() if line.strip()]


class Fallback(Exception):
    """A selective run can't stand for the full one: use the full runner."""


class NothingRan(Fallback):
    """The filter selected no test in the selective runner."""


class BadFilter(Exception):
    """The filter the user gave selects no test: stop, building nothing."""


def filter_hint(parts, root):
    """What the unmatched filter parts may have meant: the stems a prefix or glob stands for, else similar names."""
    out = []
    for part in parts[:5]:
        try:
            got = testfilter.expansion(part, root)
        except OSError:
            continue
        group = got["groups"][0] if got["groups"] else {"kind": "plain", "members": []}
        members = [m for m in group["members"] if m != part] if group["kind"] != "plain" else []
        if members:
            out.append(f"  {part!r} is a {group['kind']}, and coverage needs whole names: --filter {','.join(members)}")
        else:
            out += [f"  {line.removeprefix('-Filter ')}" for line in got["suggestions"]]
    return out


def occ_problem(occ):
    if not occ.exists():
        return f"no {occ} (the pinned OpenCppCoverage 0.9.9.0; docs/lane/test/mutation-and-coverage.md)"
    if hashlib.sha256(occ.read_bytes()).hexdigest() != OCC_SHA256:
        return f"{occ} is not the pinned build"
    return None


def preflight(occ, exe, images):
    """The first reason coverage can't run here, or None."""
    why = occ_problem(occ)
    if why:
        return why
    if not exe.exists():
        return "no RelWithDebInfo build: tools/difftest.ps1 -Config RelWithDebInfo -BuildOnly (or pass --selective)"
    if not exe.with_suffix(".pdb").exists():
        return f"no {exe.with_suffix('.pdb').name} beside {exe} (OpenCppCoverage needs the PDB): rebuild RelWithDebInfo"
    if not images:
        return "no unpacked image in local/original"
    return None


def build_difftest(root, selection=None):
    """tools/difftest.ps1 -BuildOnly, RelWithDebInfo: build-cov/ for a selection script, else build/. The error lines
    when it failed, else None."""
    env = dict(os.environ)
    for name in ("TS2_COV_SELECTION", "TS2_SEL_SELECTION", "TS2_SLOTTRACE", "TS2_ESPCHECK", "TS2_ENTRYTRACE"):  # build/ or build-cov/ only
        env.pop(name, None)
    if selection:
        env["TS2_COV_SELECTION"] = str(selection)
    run = subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                          str(root / "tools" / "difftest.ps1"), "-Config", "RelWithDebInfo", "-BuildOnly"],
                         env=env, capture_output=True, text=True, errors="replace")
    if not run.returncode:
        return None
    lines = (run.stdout + run.stderr).splitlines()
    errors = [x for x in lines if re.search(r"\berror (C|LNK)\d+|^FAILED: |CMake Error", x)]
    return "\n".join(dict.fromkeys(errors or lines[-8:]))


def debug_sources(root, paths):
    """The files to compile with /Z7 (TS2_COV_SOURCES) so that every line of `paths` can be reported: a .cpp's lines come
    from its own object only. [] (every object, as in build/) when one is not a .cpp: a header's lines are spread over
    whichever objects use it."""
    names = [path.relative_to(root).as_posix() for path in paths]
    return sorted(set(names)) if all(name.endswith(".cpp") for name in names) else []


def build_selection(root, files, chosen, sources=()):
    """Build build-cov/ from `chosen`, /Z7 on `sources` alone (none: on everything), adding the files a failed link asks
    for; Fallback when it can't."""
    build = root / "build-cov"
    wanted = build / ".cov-selection.cmake"

    def script(support):
        selected = sorted(set(chosen) | support)
        return covselect.cmake_selection(selected, sources), selected

    errors = covselect.build_subset(root, files, wanted, build / ".cov-support.json", script,
                                    lambda: build_difftest(root, wanted))
    if errors:
        raise Fallback("the selective build failed:\n" + "\n".join(errors.splitlines()[:8]))


def run_coverage(occ, exe, image, root, paths, filt, timeout, json_path=None):
    """(completed process, cobertura text or None) of difftest under OpenCppCoverage."""
    env = dict(os.environ, DIFFTEST_NO_MONITOR="1")
    env["_NO_DEBUG_HEAP"] = "1"  # under a debugger Windows' debug heap fills memory, and some tests depend on what's there
    with tempfile.TemporaryDirectory(prefix="coverage_lines_") as tmp:  # OpenCppCoverage leaves its log in the cwd
        xml_path = Path(tmp) / "coverage.xml"
        cmd = [str(occ), "--quiet", "--export_type", f"cobertura:{xml_path}", "--modules", "difftest.exe",
               "--continue_after_cpp_exception"]
        for path in paths:  # a substring of the PDB's path: an absolute one never matches the worktrees' build
            cmd += ["--sources", str(path.relative_to(root))]
        cmd += ["--", str(exe), "--image", str(image), "--filter", filt]
        if json_path:
            cmd += ["--json", str(json_path)]
        try:
            run = subprocess.run(cmd, cwd=tmp, env=env, capture_output=True, text=True, errors="replace",
                                 timeout=timeout, creationflags=BELOW_NORMAL_PRIORITY_CLASS)
        except subprocess.TimeoutExpired:
            sys.exit(f"coverage_lines: no result in {timeout} s: narrow the filter or raise --timeout")
        xml_text = xml_path.read_text(encoding="utf-8", errors="replace") if xml_path.exists() else None
    return run, xml_text


def selective_verdict(output, result, expected):
    """True when a selective run had a failed test (a failure whatever else is wrong: never a fallback). Fallback when it
    ran no failing test and yet can't stand for the full run. `result` is the runner's JSON text, written only by a run
    that reached its end, else None."""
    if re.search(r"^\[(fail|error)\]", output, re.M):
        return True
    if result is None:
        if re.search(r"^NO TESTS MATCHED", output, re.M):
            raise NothingRan("the selective runner matched no test")
        return True  # the runner died in a test
    data = json.loads(result)
    ran = {t["name"] for t in data["tests"]}
    missing = sorted(expected - ran)
    if missing:
        raise Fallback(f"{len(missing)} expected test(s) not registered in the selective runner: {', '.join(missing[:5])}")
    return bool(data["failed"])


def selective_run(occ, image, root, paths, args):
    """(completed process, cobertura text, failed) from a difftest of only the needed test files, or Fallback."""
    build = root / "build-cov"
    try:
        files = covselect.scan(root, cache=build / ".cov-scan.json")
        selection = covselect.select(files, args.filter, root)
    except covselect.NoMatch as e:
        if not args.explicit_filter:
            raise Fallback(str(e)) from None
        raise BadFilter("\n".join([str(e), *filter_hint(e.parts, root)])) from None
    except covselect.Unresolved as e:
        raise Fallback(str(e)) from None
    print(f"selective: {len(selection.files)} of {len(files)} test files, {len(selection.expected)} expected test(s)")
    sources = debug_sources(root, paths)
    if not sources:
        print("selective: a header is measured, so every object is compiled with /Z7 (slow when cold): name .cpp files only "
              "if you can")
    build_selection(root, files, selection.files, sources)
    result = build / "difftest-cov.json"
    result.unlink(missing_ok=True)
    run, xml_text = run_coverage(occ, build / "RelWithDebInfo" / "difftest.exe", image, root, paths, args.filter,
                                 args.timeout, result)
    text = result.read_text(encoding="utf-8", errors="replace") if result.exists() else None
    try:
        failed = selective_verdict(run.stdout, text, selection.expected)
    except NothingRan as e:
        if args.explicit_filter:
            raise BadFilter(str(e)) from None
        raise
    if not failed and xml_text is not None:
        unlinked = [s for s, path in zip(args.sources, paths)
                    if s.endswith(".cpp") and not parse_lines(xml_text, path.relative_to(root).as_posix())]
        if unlinked:  # its object may only be linked for a test outside the subset
            raise Fallback(f"no line data in the selective runner for {', '.join(unlinked)}")
    return run, xml_text, failed


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("sources", nargs="*", help="src/ files to report")
    ap.add_argument("--filter", help="difftest filter: test names, tests/ file stems (comma list), or 'auto' (default when omitted)")
    ap.add_argument("--branch", help="report the src/*.cpp this branch changed against --base; the filter defaults "
                                     "to the stems of the tests/*.cpp it changed (falling back to db/status/ pairing)")
    ap.add_argument("--base", default="main", help="base for --branch (default main)")
    ap.add_argument("--skip-missing", action="store_true",
                    help="exit 0 with a 'coverage skipped' line when OpenCppCoverage, the build or its PDB is missing")
    ap.add_argument("--all", action="store_true", help="also show ranges inside destructors")
    ap.add_argument("--selective", action=argparse.BooleanOptionalAction, default=False,
                    help="build and run only the tests/ files the filter needs, in build-cov/ (falls back to build/, but "
                         "stops with exit 2 when a given --filter selects no test); --no-selective, the default: the "
                         "full runner in build/")
    ap.add_argument("--timeout", type=int, default=1200, help="seconds (default 1200)")
    args = ap.parse_args(argv)

    root = Path(__file__).resolve().parents[1]
    args.explicit_filter = bool(args.filter) and args.filter != "auto"  # not one the tool derived
    if args.branch:
        changed = changed_paths(root, args.branch, args.base)
        sources, stems = branch_selection(changed)
        args.sources = args.sources or sources
        if not args.filter and stems:
            args.filter = ",".join(stems)
        print(f"--branch {args.branch}: {len(args.sources)} source(s), filter {args.filter or '(auto)'}")
        if not args.sources:
            if args.branch == "HEAD":
                dirty = subprocess.run(["git", "-C", str(root), "status", "--porcelain", "--", "src"],
                                       capture_output=True, text=True).stdout.strip()
                if dirty:
                    print("note: --branch HEAD reads committed changes only; uncommitted edits in src/ were not seen")
            print("coverage_lines: the branch changed no src/*.cpp: nothing to measure")
            return 0
    if not args.sources:
        ap.error("name src/ files, or --branch")
    if not args.filter or args.filter == "auto":
        stems = auto_filter_stems(testselect.load_entries(root), [s.replace("\\", "/") for s in args.sources])
        if stems:
            args.filter = ",".join(stems)
            print(f"auto-filter: {args.filter}")
        else:
            args.filter = ""
    if not args.filter:
        msg = "no --filter, and no tests/*.cpp paired with these sources in db/status/: name the test stems with --filter"
        if args.skip_missing:
            print(f"coverage skipped: {msg}")
            return 0
        sys.exit(f"coverage_lines: {msg}")
    if args.filter.startswith("@"):  # the runner is started in a temporary folder
        args.filter = "@" + str((root / args.filter[1:]).resolve())
    main_dir = main_root(root)
    occ = main_dir / OCC_RELATIVE
    exe = root / "build" / "RelWithDebInfo" / "difftest.exe"
    images = sorted((main_dir / "local" / "original").glob("*.unpacked.exe"))
    if args.selective:
        why = occ_problem(occ) or (None if images else "no unpacked image in local/original")
    else:
        why = preflight(occ, exe, images)
    if why:
        if args.skip_missing:
            print(f"coverage skipped: {why}")
            return 0
        sys.exit(f"coverage_lines: {why}")
    paths = [(root / s).resolve() for s in args.sources]
    for s, path in zip(args.sources, paths):
        if not path.exists():
            sys.exit(f"coverage_lines: no {s}")

    run = xml_text = None
    failed = selected = False
    if args.selective:
        try:
            run, xml_text, failed = selective_run(occ, images[0], root, paths, args)
            selected = True
        except BadFilter as e:
            print(f"coverage_lines: --filter {args.filter!r}: {e}\nstopped without the full build: name tests/ file stems or test "
                  "names (a name made at run time: its file's stem), or --filter auto. The full runner (over an hour and "
                  "12 GB cold) is never built for this: tools/difftest.ps1 -Config RelWithDebInfo -BuildOnly, then "
                  "--no-selective", file=sys.stderr)
            return 2
        except Fallback as e:
            print(f"fallback: {e}\nfallback: using the full runner in build/", flush=True)
            errors = build_difftest(root)
            if errors is not None:
                sys.exit("coverage_lines: the full build failed:\n" + "\n".join(errors.splitlines()[:8]))
            why = preflight(occ, exe, images)
            if why:
                sys.exit(f"coverage_lines: {why}")
    if run is None:
        for s, path in zip(args.sources, paths):
            if path.stat().st_mtime > exe.stat().st_mtime:
                print(f"warning: {s} is newer than difftest.exe (the line numbers may be off); rebuild first")
        run, xml_text = run_coverage(occ, exe, images[0], root, paths, args.filter, args.timeout)
        failed = args.selective and bool(re.search(r"^\[(fail|error)\]", run.stdout, re.M))

    totals = summary_line(run.stdout)
    print(totals or f"the run stopped early (exit {run.returncode}); lines after it read as missed")
    if totals and totals.startswith("0 run"):
        sys.exit(f"coverage_lines: --filter {args.filter} selected no test")
    for line in run.stdout.splitlines():
        if line.startswith(("[fail]", "[error]")):
            print(line[:100])
    if xml_text is None:
        sys.exit(f"coverage_lines: no report (exit {run.returncode}): {run.stderr.strip()[:200]}")
    if selected:
        print("selective: missed lines can include functions no test refers to (the full runner's link drops those)")
    for s, path in zip(args.sources, paths):
        lines = parse_lines(xml_text, path.relative_to(root).as_posix())
        if not lines:
            print(f"{s}: no line data (a header inlined everywhere, or the wrong path)")
            continue
        source_lines = path.read_text(encoding="utf-8", errors="replace").split("\n")
        print("\n".join(report(s, lines, source_lines, args.all)))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
