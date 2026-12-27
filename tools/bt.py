"""Build and test in one call: starts tools/difftest.ps1 (or any long command) in the background of this worktree,
waits for it, and prints a digest instead of the raw output. Calling it again while the run is still going waits on
the same run, so "start, poll the log, grep the log" becomes one or two calls with no patterns to get wrong.
    tools/py -I tools/bt.py                         build + the whole suite
    tools/py -I tools/bt.py -Filter rz_string,RZLock   any tools/difftest.ps1 arguments (-Summary is added)
    tools/py -I tools/bt.py -Filter "rz_*stream*,RZLock"   a part with * or ? is a glob (see -Filter globs below)
    tools/py -I tools/bt.py --job mut -- tools/py -I tools/mutate.py m.json --filter rz_lock
                                                    any other command as a named job: its last lines when it ends
    tools/py -I tools/bt.py --status                what is running or last ran here, without waiting
    tools/py -I tools/bt.py --stop                  kill the running job (its process tree). A stopped mutate.py job's
                                                    mutant is taken out of the sources again, and whenever a mutation
                                                    run's backup is left, it says whether src/ still holds a mutant
  --wait N     seconds to wait in this call (default 220: under the 4-minute limit between tool calls); when the run
               is still going after that, one progress line is printed and the exit code is 9: call again to go on
               waiting (without --job, the arguments are ignored while a run is going)
  --job NAME   a name can be used again: the same command again waits on the run, prints its result once, and after that
               starts a new run, so a result already given is never given for a new call. While the job runs, another
               command under its name is refused (exit 3). `--job NAME` alone prints its last result again
  --tail N     with --job: how many last lines to print (default 30)
  --raw        print the whole log instead of the digest
The digest: build errors grouped by cause (the same error code and message once, with how many times, in how many
files, and the first places as path:line), linker errors by symbol; failing tests grouped by their first failure
line; a runner that died; the totals line; elapsed time; the exit code (this command's own exit code too).
-Filter globs: a comma part with `*` or `?` is expanded before the run against the stems of tests/**/*.cpp (any case,
as difftest.ps1 matches stems) and the names of DIFF_TEST(name, ...) registrations (case-sensitive): the matching
stems, then the matching names not registered in one of those files. Other parts pass through as they are (test-name
substrings, file stems), and so does an @file. A glob that matches nothing stops the call with exit 3 before anything
is built; names a macro builds (`LotInfo_##Name`) aren't seen, so glob their file stem instead. An expanded name is
still a substring filter to the runner, so it also runs tests whose names contain it.
Logs and state are in build/bt/ (<job>.log, <job>.json); the default job is named `test`.
"""
import argparse
import ctypes
import json
import os
import re
import subprocess
import sys
import time
from collections import OrderedDict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import testfilter  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
STATE = ROOT / "build" / "bt"
STILL_RUNNING = 9

# the file of a linker error may be a library's member: `ts2core.lib(cFoo.obj) : error LNK2019: ...`
BUILD_ERROR = re.compile(r"^\s*(?:\d+>)?(?P<file>[^(\n]+?(?:\([^()\n]*\.(?:obj|o)\))?)(?:\((?P<line>\d+)(?:,\d+)?\))?\s*:\s*(?:fatal )?"
                         r"error (?P<code>[A-Z]+\d+)\s*:\s*(?P<msg>.*?)(?:\s*\[[^\]]*\.vcxproj\])?\s*$")
LLD_ERROR = re.compile(r"^\s*lld-link(?:\.exe)?: error: (?P<msg>.+?)\s*$")  # difftest.exe's Release linker; it has no codes
LLD_UNDEFINED = "undefined symbol: "
LLD_PLACE = re.compile(r"^\s*>>> (?:referenced by|defined (?:at|in)) (?P<place>.+?)\s*$")
UNRESOLVED = re.compile(r"unresolved external symbol (?P<sym>.+?) referenced in function (?P<fn>.+)$")
RESULT = re.compile(r"^\[(fail|error)\] (\S+)")
TOTALS = re.compile(r"^\d+ run, \d+ failed$")


def alive(pid):
    handle = ctypes.windll.kernel32.OpenProcess(0x1000, False, int(pid))  # PROCESS_QUERY_LIMITED_INFORMATION
    if not handle:
        return False
    code = ctypes.c_ulong()
    ctypes.windll.kernel32.GetExitCodeProcess(handle, ctypes.byref(code))
    ctypes.windll.kernel32.CloseHandle(handle)
    return code.value == 259  # STILL_ACTIVE


def short(path):
    """A path as the lane would type it: relative to the worktree, forward slashes."""
    p = path.strip().replace("\\", "/")
    root = str(ROOT).replace("\\", "/")
    if p.lower().startswith(root.lower() + "/"):
        p = p[len(root) + 1:]
    return p


def build_errors(lines):
    """Groups of identical build errors: [(code, message, [(file, line)...])], in order of first appearance. lld-link's
    have the code "lld-link", and the places its `>>>` lines name."""
    groups = OrderedDict()
    places = None  # the last lld-link error's
    for l in lines:
        m = LLD_ERROR.match(l)
        if m:
            msg = m.group("msg")
            if msg.startswith(LLD_UNDEFINED):
                msg = "unresolved external symbol " + msg[len(LLD_UNDEFINED):]
            places = groups.setdefault(("lld-link", msg), [])
            continue
        m = LLD_PLACE.match(l)
        if m and places is not None:
            place = m.group("place")
            inside = re.match(r"\S+\.(?:obj|lib)\S*:\((.+)\)$", place)  # `x.obj:(the function)`
            site = (inside.group(1) if inside else short(place), "")
            if site not in places:
                places.append(site)
            continue
        m = BUILD_ERROR.match(l)
        if not m:
            continue
        places = None
        code, msg = m.group("code"), m.group("msg").strip()
        site = (short(m.group("file")), m.group("line") or "")
        u = UNRESOLVED.search(msg)
        if u:  # one group per missing symbol; the sites are the functions that want it
            msg, site = "unresolved external symbol " + u.group("sym"), (u.group("fn").strip(), "")
        sites = groups.setdefault((code, msg), [])
        if site not in sites:
            sites.append(site)
    return [(code, msg, sites) for (code, msg), sites in groups.items()]


def failures(lines):
    """Failing tests grouped by their first failure line: [(first line, [test names], [the first test's lines])]."""
    groups = OrderedDict()
    name, detail = None, []

    def close():
        if name:
            key = re.sub(r"0x[0-9a-fA-F]+|\d+", "N", detail[0].strip()) if detail else "(no failure line)"
            g = groups.setdefault(key, ([], list(detail)))
            g[0].append(name)

    for l in lines:
        m = RESULT.match(l)
        if m:
            close()
            name, detail = m.group(2), []
        elif name and l[:1].isspace() and l.strip():
            detail.append(l.rstrip())
        elif name and not l[:1].isspace():
            close()
            name, detail = None, []
    close()
    return [(key, names, detail) for key, (names, detail) in groups.items()]


def digest(lines, max_groups=25, max_sites=4):
    """The digest of a tools/difftest.ps1 -Summary log, as a list of lines."""
    out = []
    errors = build_errors(lines)
    if errors:
        total = sum(len(s) or 1 for _, _, s in errors)
        files = {f for _, _, sites in errors for f, _ in sites}
        out.append(f"BUILD FAILED: {total} error site(s) in {len(files)} place(s), {len(errors)} distinct cause(s)")
        for code, msg, sites in errors[:max_groups]:
            where = ", ".join(f + (":" + n if n else "") for f, n in sites[:max_sites])
            more = f" (+{len(sites) - max_sites} more)" if len(sites) > max_sites else ""
            out.append(f"  {code} x{len(sites) or 1}: {msg[:240]}")
            if where:
                out.append(f"      {where}{more}")
        if len(errors) > max_groups:
            out.append(f"  ... {len(errors) - max_groups} more causes (often consequences of the first ones)")
    died = [l.rstrip() for l in lines if l.startswith("DIED ") or l.startswith("difftest.exe died")
            or l.startswith("difftest.exe ended") or l.startswith("a runner died")]
    fails = failures(lines)
    if fails:
        count = sum(len(names) for _, names, _ in fails)
        out.append(f"TESTS FAILED: {count} test(s), {len(fails)} distinct first failure line(s)")
        for _, names, detail in fails[:max_groups]:
            shown = ", ".join(names[:6]) + (f" (+{len(names) - 6} more)" if len(names) > 6 else "")
            out.append(f"  x{len(names)}: {shown}")
            out.extend("    " + d.strip()[:240] for d in detail[:5])
        if len(fails) > max_groups:
            out.append(f"  ... {len(fails) - max_groups} more groups (build\\difftest.out.txt)")
    out.extend(died[:12])
    for l in lines:
        s = l.rstrip()
        if (TOTALS.match(s) or s.startswith("NO TESTS") or s.startswith("FILTER PART") or s.startswith("repeat: ")
                or s.startswith(("difftest: SKIPPED SIBLINGS", "difftest: selective", "difftest: WARNING")) or "compiler warning lines" in s or "stderr lines in" in s or s.startswith("difftest: shard")
                and "restarted" in s):
            out.append(s)
    if not out:
        out.extend(l.rstrip() for l in lines[-12:])
    return out


def read_lines(path):
    try:
        return path.read_text(encoding="utf-8", errors="replace").splitlines()
    except OSError:
        return []


def run_job(job):
    """The detached runner: runs the job's command with its output in the log, then records the exit code."""
    state_path = STATE / f"{job}.json"
    state = json.loads(state_path.read_text())
    with open(STATE / f"{job}.log", "w", encoding="utf-8", errors="replace") as log:
        try:
            p = subprocess.Popen(state["command"], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT,
                                 stdin=subprocess.DEVNULL, creationflags=0x08000000)  # CREATE_NO_WINDOW
            state["child"] = p.pid
            state_path.write_text(json.dumps(state))
            code = p.wait()
        except OSError as e:
            log.write(f"bt: could not start: {e}\n")
            code = 127
    state = json.loads(state_path.read_text())
    state["exit"] = code
    state["end"] = time.time()
    state_path.write_text(json.dumps(state))


def load(job):
    try:
        return json.loads((STATE / f"{job}.json").read_text())
    except (OSError, ValueError):
        return None


def running(state):
    return bool(state) and "exit" not in state and alive(state.get("pid", 0))


def start(job, command, kind):
    STATE.mkdir(parents=True, exist_ok=True)
    for old in (f"{job}.json", f"{job}.log"):  # the last run's exit code and log must not be taken for this run's
        (STATE / old).unlink(missing_ok=True)
    state = {"job": job, "command": command, "kind": kind, "start": time.time()}
    (STATE / f"{job}.json").write_text(json.dumps(state))
    p = subprocess.Popen([sys.executable, "-I", str(Path(__file__).resolve()), "--_run", job], cwd=ROOT,
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                         creationflags=0x08000000 | 0x00000200)  # CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP
    state["pid"] = p.pid
    # The runner rewrites the file once its child is up; write the pid only if it has not got there first.
    current = load(job) or state
    current["pid"] = p.pid
    (STATE / f"{job}.json").write_text(json.dumps(current))
    return current


def report(job, state, raw, tail):
    if "exit" in state and not state.get("reported"):  # given once: the same command under this name now runs again
        (STATE / f"{job}.json").write_text(json.dumps({**state, "reported": True}))
    lines = read_lines(STATE / f"{job}.log")
    elapsed = state.get("end", time.time()) - state["start"]
    code = state.get("exit")
    if code is None:
        code = 1
        print("bt: the job's runner is gone without an exit code (killed?); what its log has:")
    if raw:
        print("\n".join(lines))
    elif state.get("kind") == "difftest":
        print("\n".join(digest(lines)))
    else:
        print("\n".join(l.rstrip() for l in lines[-tail:]))
    print(f"== {job}: exit {code} after {elapsed:.0f} s ({'PASS' if code == 0 else 'FAIL'}); "
          f"log {short(str(STATE / (job + '.log')))}")
    return code


GLOB_CHARS = testfilter.GLOB_CHARS
FILTER_LIMIT = 6000  # characters of an expanded -Filter: under the command-line limit, with room for the rest
test_index = testfilter.test_index


def expand_filter(text, stems, names):
    """(-Filter text with each glob part expanded, [the glob parts that matched nothing]): tools/testfilter.py's glob
    rules. Other parts (stem prefixes too: difftest.ps1 expands those itself), and an @file, stay as they are."""
    if text.startswith("@"):
        return text, []
    groups = testfilter.expand_groups(text, stems, names, prefixes=False)
    out = []
    for g in groups:
        out += [m for m in g["members"] if m not in out]
    return ",".join(out), [g["part"] for g in groups if g["kind"] == "glob" and not g["members"]]


def expand_filter_args(argv, root=None):
    """(difftest arguments with any -Filter value's globs expanded, [unmatched globs]). Takes `-Filter X` and
    `-Filter:X` in any case; the tests/ scan runs only when some value has a glob."""
    out, unmatched, index = list(argv), [], None
    for i, a in enumerate(out):
        low = a.lower()
        if low.startswith("-filter:"):
            head, value, at = a[:8], a[8:], i
        elif low == "-filter" and i + 1 < len(out):
            head, value, at = None, out[i + 1], i + 1
        else:
            continue
        if value.startswith("@") or not GLOB_CHARS.search(value):
            continue
        index = index or test_index(root)
        new, missed = expand_filter(value, *index)
        unmatched += missed
        out[at] = head + new if head else new
    return out, unmatched


def is_mutation(command):
    return any(re.split(r"[\\/]", str(part))[-1] == "mutate.py" for part in command or [])


def source_state(stopped):
    """After --stop: the lines saying whether a mutation run left a mutant in the sources. `stopped`: the command this call
    killed, None if none ran. A mutate.py it killed can't restore its files, so that is done here (what they held is
    copied to build/mutate-conflict/); a backup some other run left is only reported, since the files may have been edited
    since."""
    import checkout_lock
    import mutate
    ours = is_mutation(stopped)
    if not mutate.BACKUP.exists():
        return ["bt: no mutant was applied: the sources are as the run found them"] if ours else []
    restore = "tools/py -I tools/mutate.py --restore (tools\\py.cmd from PowerShell)"
    lock = checkout_lock.read()
    if lock and alive(lock.get("pid") or 0) and "mutate" in (lock.get("what") or ""):
        return [f"bt: WARNING: another mutation run is going, {checkout_lock.describe(lock)}: src/ may hold its mutant until "
                "it ends. Don't edit, build or restore while it runs"]
    try:
        changed = [short(str(path)) for path, _ in mutate.backup_changes()]
        if ours:
            mutate.restore_backup(aside=True)
    except (OSError, ValueError) as exc:
        return [f"bt: WARNING: a stopped mutation run may have left a mutant in the sources, and they could not be checked "
                f"or restored ({exc}). Before anything else: {restore}"]
    if ours:
        if not changed:
            return ["bt: the stopped mutation run left no mutant in the sources"]
        return [f"bt: the stopped mutation run had a mutant applied; restored {', '.join(changed)} (the mutated copy: "
                "build/mutate-conflict/). Results of the mutants that finished are in build/.mutate-stamp.json"]
    if not changed:
        return [f"bt: note: build/mutate-backup.json is left from a stopped mutation run, but the sources match it. "
                f"Clear it: {restore}"]
    return [f"bt: WARNING: MODIFIED SOURCES: {', '.join(changed)} differ from the backup of a stopped mutation run "
            "(build/mutate-backup.json) and probably hold a mutant.",
            f"bt: to put them back: {restore}. That overwrites edits made to them since; copy the files first if you made "
            "any. Never `git checkout` them"]


def main():
    argv = sys.argv[1:]
    if argv[:1] == ["--_run"]:
        run_job(argv[1])
        return 0
    own, rest = argv, []
    if "--" in argv:
        own, rest = argv[:argv.index("--")], argv[argv.index("--") + 1:]
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--job")
    ap.add_argument("--wait", type=float, default=220)
    ap.add_argument("--tail", type=int, default=30)
    ap.add_argument("--raw", action="store_true")
    ap.add_argument("--status", action="store_true")
    ap.add_argument("--stop", action="store_true")
    ap.add_argument("--rerun", action="store_true", help="with --job: start a new run even when the last one's result was not printed yet")
    args, difftest_args = ap.parse_known_args(own)
    job = args.job or "test"
    if not re.fullmatch(r"[A-Za-z0-9_.-]+", job):
        ap.error("--job takes a plain name")
    if rest and rest[0].replace("\\", "/").lstrip("./") in ("tools/py", "tools/py.cmd"):
        rest = [sys.executable] + rest[1:]
    state = load(job)

    if args.stop:
        stopped = None
        if running(state):
            stopped = state["command"]
            subprocess.run(["taskkill", "/F", "/T", "/PID", str(state["pid"])], capture_output=True)
            pids = [state.get("pid"), state.get("child")]
            if is_mutation(stopped):  # the run itself is a child of the venv's python.exe: its lock names it
                import checkout_lock
                pids.append((checkout_lock.read() or {}).get("pid"))
            deadline = time.time() + 10  # until it is gone, it could still write a source file
            while time.time() < deadline and any(alive(pid) for pid in pids if pid):
                time.sleep(0.1)
            print(f"bt: stopped {job} (pid {state['pid']})" if not alive(state["pid"]) else
                  f"bt: WARNING: {job} (pid {state['pid']}) is still running: taskkill could not end it")
        else:
            print(f"bt: no {job} job is running here")
        for line in source_state(stopped):
            print(line)
        return 0
    if args.status:
        if not state:
            print(f"bt: no {job} job has run here")
            return 0
        if running(state):
            print(f"bt: {job} running for {time.time() - state['start']:.0f} s: {' '.join(state['command'])[:200]}")
            return STILL_RUNNING
        return report(job, state, args.raw, args.tail)

    if running(state):
        if args.job and rest and state.get("command") != rest:
            print(f"bt: {job} is running another command: {' '.join(state['command'])[:200]}")
            print(f"bt: nothing started. Use another --job name, wait for it (--job {job}), or end it (--job {job} --stop)")
            return 3
        print(f"bt: waiting on the {job} job started {time.time() - state['start']:.0f} s ago "
              f"(arguments of this call ignored)")
    else:
        if args.job and not rest:
            if state:
                return report(job, state, args.raw, args.tail)
            ap.error("--job needs a command after --")
        if args.job and rest:
            command, kind = rest, "job"
            if (state and "exit" in state and state.get("command") == command and not state.get("reported")
                    and not args.rerun):
                now = time.time()
                print(f"bt: nothing started: this is the {job} run started {now - state['start']:.0f} s ago, ended "
                      f"{now - state.get('end', now):.0f} s ago, not reported until now. The same command again starts a new run")
                return report(job, state, args.raw, args.tail)
        else:
            difftest_args, unmatched = expand_filter_args(difftest_args + rest)
            rest = []
            if unmatched:
                print(f"bt: -Filter glob(s) matched no tests/ file stem or DIFF_TEST name: {', '.join(unmatched)} "
                      "(names are case-sensitive; macro-built names aren't seen: glob the file stem). Nothing built.")
                return 3
            too_long = next((a for a in difftest_args if len(a) > FILTER_LIMIT), None)
            if too_long:
                print(f"bt: the expanded -Filter is {len(too_long)} characters (over {FILTER_LIMIT}); narrow the "
                      "glob. Nothing built.")
                return 3
            command = ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                       str(ROOT / "tools" / "difftest.ps1"), "-Summary"] + difftest_args + rest
            kind = "difftest"
        state = start(job, command, kind)

    deadline = time.time() + args.wait
    while time.time() < deadline:
        state = load(job) or state
        if "exit" in state or not alive(state.get("pid", 0)):
            break
        time.sleep(1.0)
    state = load(job) or state
    if "exit" not in state and alive(state.get("pid", 0)):
        lines = read_lines(STATE / f"{job}.log")
        last = next((l.strip() for l in reversed(lines) if l.strip()), "(no output yet)")
        errors = sum(1 for l in lines if BUILD_ERROR.match(l) or LLD_ERROR.match(l))
        print(f"bt: {job} still running after {time.time() - state['start']:.0f} s"
              + (f", {errors} build error line(s) so far" if errors else "") + f"; last line: {last[:160]}")
        print(f"bt: run the same command again (or --job {job} --wait {int(args.wait)}) to keep waiting"
              if args.job else "bt: run the same command again to keep waiting")
        return STILL_RUNNING
    return report(job, state, args.raw, args.tail)


if __name__ == "__main__":
    sys.exit(main())
