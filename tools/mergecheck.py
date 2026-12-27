#!/usr/bin/env python3
"""The coordinator's static and hygiene checks on a merge, in one command.

  tools/py -I tools/mergecheck.py                               # HEAD is the merge: against its first parent
  tools/py -I tools/mergecheck.py --base <commit before it>     # a merge plus fix-ups, or several merges
  tools/py -I tools/mergecheck.py --filter cFoo,cBar --noimage  # also run those difftests and the image-free gates
  tools/py -I tools/mergecheck.py --diff-only                   # only the checks of what base..HEAD changed

  check        what fails it
  weakening    tools/testweaken.py HEAD --base B: candidates, other than exactly --weaken-ok N read and accepted ones
  annotations  tools/annotations_check.py --merge HEAD --base B
  shape        tools/shape.py --lines on the changed src/ files: only its own failure. The hits on lines the diff adds
               are listed as a warning, to be read: some are legitimate
  origcalls    tools/origcalls.py --stale (whole tree)
  traps        tools/traps.py --sync --check (whole tree; needs this checkout's ts2host built)
  difftest     tools/difftest.ps1 -Filter F -Summary, with --filter
  noimage      tools/noimage_gates.py, with --noimage

Every check runs even when an earlier one failed. Prints a summary table, then the output's end for each check that failed
or warned. Exit 1 when any failed; 2 when the base is no commit HEAD descends from. weakening, annotations and the diff
read commits; the others read the working tree, so uncommitted changes to tracked files are pointed out. It writes nothing
itself. The merge itself, the build, status.py --check and the validation queue stay with tools/mergelane.sh.
"""
import argparse
import re
import subprocess
import sys
import time
from collections import namedtuple
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

ROOT = tsdb.ROOT
PASS, WARN, FAIL = "ok", "warn", "FAIL"
TAIL = 15
SOURCES = (".h", ".hpp", ".inl", ".cpp", ".cc")
Result = namedtuple("Result", "name state seconds summary output")


def run(cmd):
    """(exit code, stdout and stderr together) of a command in the checkout."""
    r = subprocess.run([str(c) for c in cmd], cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                       encoding="utf-8", errors="replace")
    return r.returncode, r.stdout


def tool(name, *args):
    return [sys.executable, "-I", ROOT / "tools" / name, *args]


def last_line(text):
    return next((line.strip() for line in reversed(text.splitlines()) if line.strip()), "")


def by_exit_code(code, out):
    return (FAIL if code else PASS), last_line(out)


def weakening_verdict(accepted):
    def verdict(code, out):
        m = re.search(r"^(\d+) test-weakening candidates?$", out, re.M)
        if code or not m:
            return FAIL, last_line(out)
        n = int(m[1])
        return (PASS if n == accepted else FAIL), f"{n} candidate(s), {accepted} accepted"
    return verdict


def stale_verdict(code, out):
    """The count, which a warning on stderr may follow."""
    m = re.search(r"^\d+ stale original_calls declaration\(s\)$", out, re.M)
    return (PASS if code == 0 and m else FAIL), (m[0] if m else last_line(out))


def added_lines(diff):
    """{path: the line numbers a `git diff -U0` adds}."""
    out, path = {}, None
    for line in diff.splitlines():
        if line.startswith("+++ "):
            path = line[6:].rstrip("\t") if line.startswith("+++ b/") else None
        m = re.match(r"@@ -\S+ \+(\d+)(?:,(\d+))? @@", line)
        if m and path:
            out.setdefault(path, set()).update(range(int(m[1]), int(m[1]) + int(m[2] or 1)))
    return out


def shape_verdict(added):
    def verdict(code, out):
        if code:
            return FAIL, last_line(out)
        hits = [m for m in re.finditer(r"^(\S.*?):(\d+): (\w+): .*$", out, re.M) if int(m[2]) in added.get(m[1], ())]
        kinds = {}
        for m in hits:
            kinds[m[3]] = kinds.get(m[3], 0) + 1
        text = ", ".join(f"{k} {n}" for k, n in sorted(kinds.items()))
        return (WARN if hits else PASS), f"{len(hits)} hit(s) on added lines" + (f": {text}" if text else "")
    return verdict


def shape_output(added, out):
    """shape.py's lines on added lines only."""
    return "\n".join(m[0] for m in re.finditer(r"^(\S.*?):(\d+): \w+: .*$", out, re.M) if int(m[2]) in added.get(m[1], ()))


def git(*args):
    code, out = run(["git", *args])
    return out if code == 0 else None


def resolve_base(base):
    """The full hash of the base, or None when it is no ancestor of HEAD. Without one: HEAD's first parent."""
    sha = git("rev-parse", "--verify", "--quiet", (base or "HEAD^1") + "^{commit}")
    if not sha or git("merge-base", "--is-ancestor", sha.strip(), "HEAD") is None:
        return None
    return sha.strip()


def plan(a, base, changed, added):
    """[(name, command, verdict)] for the arguments; a None command is a check with nothing to do."""
    src = [p for p in changed if p.startswith("src/") and p.endswith(SOURCES)]
    checks = [
        ("weakening", tool("testweaken.py", "HEAD", "--base", base), weakening_verdict(a.weaken_ok)),
        ("annotations", tool("annotations_check.py", "--merge", "HEAD", "--base", base), by_exit_code),
        ("shape", tool("shape.py", "--lines", *src) if src else None, shape_verdict(added)),
    ]
    if not a.diff_only:
        checks += [("origcalls", tool("origcalls.py", "--stale"), stale_verdict),
                   ("traps", tool("traps.py", "--sync", "--check"), by_exit_code)]
    if a.filter:
        checks.append(("difftest", ["powershell", "-NoProfile", "-File", ROOT / "tools" / "difftest.ps1", "-Filter",
                                    a.filter, "-Summary"], by_exit_code))
    if a.noimage:
        checks.append(("noimage", tool("noimage_gates.py"), by_exit_code))
    return checks


def execute(checks, runner, added):
    results = []
    for name, cmd, verdict in checks:
        if cmd is None:
            results.append(Result(name, PASS, 0.0, "no changed src/ file", ""))
            continue
        start = time.time()
        try:
            code, out = runner(cmd)
            state, summary = verdict(code, out)
        except OSError as ex:
            state, summary, out = FAIL, f"could not run: {ex}", ""
        if name == "shape" and state == WARN:
            out = shape_output(added, out)
        results.append(Result(name, state, time.time() - start, summary, out))
    return results


def report(results, tail=TAIL):
    width = max(len(r.name) for r in results)
    lines = [f"{r.name:{width}}  {r.state:4}  {r.seconds:6.1f} s  {r.summary[:150]}" for r in results]
    for r in results:
        body = [line for line in r.output.splitlines() if line.strip()]
        if r.state != PASS and body:
            left = len(body) - tail
            lines += ["", f"-- {r.name}" + (f" (last {tail} of {len(body)} lines)" if left > 0 else "")]
            lines += [f"   {line[:240]}" for line in body[-tail:]]
    failed = [r.name for r in results if r.state == FAIL]
    lines += ["", f"mergecheck: {len(results)} check(s), {len(failed)} failed" + (f": {', '.join(failed)}" if failed else "")]
    return lines


def main(argv=None, runner=run):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--base", help="the commit before the merge (default: HEAD's first parent)")
    ap.add_argument("--filter", help="also run tools/difftest.ps1 with this -Filter")
    ap.add_argument("--noimage", action="store_true", help="also build and check the image-free gates")
    ap.add_argument("--diff-only", action="store_true", help="skip the whole-tree checks (origcalls, traps)")
    ap.add_argument("--weaken-ok", type=int, default=0, metavar="N",
                    help="accept exactly N test-weakening candidates, each read and judged not to be one")
    a = ap.parse_args(argv)
    base = resolve_base(a.base)
    if base is None:
        print(f"mergecheck: --base {a.base or 'HEAD^1'}: no commit that HEAD descends from", file=sys.stderr)
        return 2
    changed = (git("diff", "--name-only", "--diff-filter=d", base, "HEAD") or "").splitlines()
    added = added_lines(git("diff", "-U0", "--no-color", "--no-ext-diff", base, "HEAD", "--", "src/") or "")
    print(f"mergecheck: {base[:9]}..{(git('rev-parse', 'HEAD') or '?')[:9]}, {len(changed)} changed file(s)")
    if (git("status", "--porcelain", "--untracked-files=no") or "").strip():
        print("note: tracked files have uncommitted changes, which some checks see and others don't")
    results = execute(plan(a, base, changed, added), runner, added)
    print("\n".join(report(results)))
    return 1 if any(r.state == FAIL for r in results) else 0


if __name__ == "__main__":
    sys.exit(main())
