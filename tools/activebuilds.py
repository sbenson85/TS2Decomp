"""Which builds and test runs are active on this machine, across worktrees, and each one's share of its threads.

Every checkout used to cap itself alone (ninja -j 6, half the threads for test shards), so eight lanes could start 48
compilers on 16 threads. Now each registers while it works, and takes at most its share:

    share = max(floor, (logical processors - 2) // active builds)        floor 2 (a full suite's shards: 4)

Nobody waits for anybody, so nothing can deadlock. A share is taken when a build or test run starts: one already running
keeps what it has, so lanes that start one after another add up to more than the budget until their next step.

The registry is <main>/local/locks/active-builds/, one file per process, `<pid>-<process creation time>.build`. The name
alone says whether the owner is alive (a reused pid has another creation time), so a file left by a killed process is
seen as stale and deleted by whoever looks next, and a half-written file can't mislead. The content is for people.

Each job that registers also leaves a line in <main>/local/build-queue-telemetry.jsonl when it starts and one when it ends
("event": start, end, or lost: found dead by a later reader), to see what the machine was doing and what it waited for:
"time" (UTC), "name" (as above; joins the lines of one job), "kind" (build, difftest, mutate, validate: anything in the
validation worktree), "what", "root", "active" (jobs running, this one included) and on a start "threads" (its share; null
where builds aren't limited) and "wait_s" (how long it waited for the suite lease or a validation first; null: not
measured), on the others "seconds" since the start. A line that can't be written is left out: no build stops for it.

A child of a registered process (mutate.py's difftest.ps1) inherits TS2_ACTIVE_BUILD=<file name>; it counts as the same
build and registers nothing.

  activebuilds.py join --pid N --what W [--floor F] [--waited S]   registers N; prints `<file name, or - if nested> <active> <share>`
  activebuilds.py leave --name F
  activebuilds.py list

PowerShell uses these through tools/common.ps1 (Enter-ActiveBuild, Exit-ActiveBuild); Python uses active(). The main
checkout and the validation worktree (TS2_NO_YIELD) register, so lanes make room for them, but are not limited themselves.
"""
import argparse
import contextlib
import ctypes
import ctypes.wintypes
import datetime
import json
import os
import re
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

ENV = "TS2_ACTIVE_BUILD"
NAME = re.compile(r"(\d+)-(\d+)\.build")
RESERVED_THREADS = 2  # left to the desktop, the agents and Ghidra
FLOOR = 2
TELEMETRY = "build-queue-telemetry.jsonl"
TELEMETRY_MAX = 32 << 20  # bytes; then it is moved to <name>.old (a mutation run leaves two lines per test run)
MAX_AGE_S = 12 * 3600  # an entry this old was leaked by a long-lived shell that was stopped between join and leave


def created(pid):
    """When the running process `pid` was created (a FILETIME), or None if there is none (or it isn't ours to ask)."""
    kernel = ctypes.WinDLL("kernel32")
    kernel.OpenProcess.restype = ctypes.wintypes.HANDLE
    handle = kernel.OpenProcess(0x1000, False, int(pid))  # PROCESS_QUERY_LIMITED_INFORMATION
    if not handle:
        return None
    handle = ctypes.wintypes.HANDLE(handle)
    try:
        code = ctypes.wintypes.DWORD()
        times = [ctypes.c_ulonglong() for _ in range(4)]
        if not kernel.GetExitCodeProcess(handle, ctypes.byref(code)) or code.value != 259:  # STILL_ACTIVE
            return None
        if not kernel.GetProcessTimes(handle, *(ctypes.byref(t) for t in times)):
            return None
        return times[0].value
    finally:
        kernel.CloseHandle(handle)


def registry(local=None):
    return Path(local or tsdb.main_root() / "local") / "locks" / "active-builds"


def job_kind(what):
    """build, difftest, mutate or validate, of a job registered as `what` in this checkout."""
    if os.environ.get("TS2_NO_YIELD"):
        return "validate"
    return {"mutate.py": "mutate", "difftest": "difftest"}.get(what.split(" ", 1)[0], "build")


def record(event, name, local=None, **fields):
    """Appends one line to the telemetry; never raises for a file it can't write."""
    path = Path(local or tsdb.main_root() / "local") / TELEMETRY
    row = {"event": event, "time": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%S.%fZ"),
           "name": name, **fields}
    with contextlib.suppress(OSError, ValueError):
        if path.exists() and path.stat().st_size > TELEMETRY_MAX:
            path.replace(path.with_suffix(".jsonl.old"))
        with open(path, "ab", buffering=0) as f:  # one write per line: jobs end at the same time
            f.write((json.dumps(row) + "\n").encode("utf-8"))


def _entry(path):
    """{key: value} of a registry file; {} for one that is gone or half-written."""
    try:
        return dict(line.split("=", 1) for line in path.read_text(encoding="utf-8").splitlines() if "=" in line)
    except (OSError, ValueError):
        return {}


def _ended(event, name, entry, folder, active):
    """The telemetry line of a job that is over; `entry`: what its registry file said."""
    try:
        seconds = round(time.time() - float(entry["start"]), 1)
    except (KeyError, ValueError):
        seconds = None
    record(event, name, folder.parents[1], kind=entry.get("kind"), what=entry.get("what"), root=entry.get("root"),
           active=active, seconds=seconds)


def live(folder, now=None):
    """The names of the active builds' files; stale ones are deleted."""
    names, lost = [], []
    for path in sorted(folder.glob("*.build")):
        m = NAME.fullmatch(path.name)
        if not m:
            continue
        try:
            fresh = (now or time.time()) - path.stat().st_mtime < MAX_AGE_S
            if fresh and created(int(m.group(1))) == int(m.group(2)):
                names.append(path.name)
            else:
                entry = _entry(path)
                path.unlink()
                lost.append((path.name, entry))
        except OSError:  # its owner, or another reader, has just deleted it
            pass
    for name, entry in lost:
        _ended("lost", name, entry, folder, len(names))
    return names


def share(active, floor=FLOOR, cpus=None):
    """The threads one of `active` builds may use."""
    budget = (cpus or os.cpu_count() or 8) - RESERVED_THREADS
    return max(floor, budget // max(1, active))


def join(what, pid=None, local=None, *, floor=FLOOR, waited=None):
    """Registers `pid` (default: this process). Returns (its file's name, or None when it already counts as part of a
    registered build; how many builds are active, this one included). `floor` and `waited` (seconds): for the telemetry."""
    folder = registry(local)
    folder.mkdir(parents=True, exist_ok=True)
    pid = int(pid or os.getpid())
    start = created(pid)
    if start is None:
        raise ValueError(f"no process {pid} to register")
    name = f"{pid}-{start}.build"
    names = live(folder)
    if os.environ.get(ENV) in names or name in names:
        return None, len(names)
    since = datetime.datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    kind = job_kind(what)
    (folder / name).write_text(f"what={what}\nroot={tsdb.ROOT}\nsince={since}\nkind={kind}\nstart={time.time():.3f}\n",
                               encoding="utf-8")
    count = len(live(folder))  # counted after registering: of two that start at once, both see both
    record("start", name, local, kind=kind, what=what, root=str(tsdb.ROOT), active=count,
           threads=share(count, floor) if limited() else None, wait_s=waited)
    return name, count


def leave(name, local=None):
    if name and NAME.fullmatch(name):
        folder = registry(local)
        entry = _entry(folder / name)
        with contextlib.suppress(OSError):
            (folder / name).unlink()
            _ended("end", name, entry, folder, len(list(folder.glob("*.build"))) + 1)


def limited():
    """Whether this checkout's builds keep to their share: a lane's do."""
    return tsdb.in_worktree() and not os.environ.get("TS2_NO_YIELD")


@contextlib.contextmanager
def active(what, local=None):
    """Registers this process for the block, and its children through the environment; gives the number of active builds.
    A registry that can't be written never stops a build: it then counts as the only one."""
    previous = os.environ.get(ENV)
    try:
        name, count = join(what, local=local)
    except (OSError, ValueError):
        name, count = None, 1
    if name:
        os.environ[ENV] = name
    try:
        yield count
    finally:
        if name:
            leave(name, local)
            if previous is None:
                os.environ.pop(ENV, None)
            else:
                os.environ[ENV] = previous


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--local", help="another local/ folder (tests)")
    sub = ap.add_subparsers(dest="cmd", required=True)
    j = sub.add_parser("join")
    j.add_argument("--pid", type=int, required=True)
    j.add_argument("--what", required=True)
    j.add_argument("--floor", type=int, default=FLOOR)
    j.add_argument("--waited", type=float, help="seconds it waited before it could start (telemetry)")
    sub.add_parser("leave").add_argument("--name", required=True)
    sub.add_parser("list")
    args = ap.parse_args(argv)
    if args.cmd == "join":
        name, count = join(args.what, args.pid, args.local, floor=args.floor, waited=args.waited)
        print(name or "-", count, share(count, args.floor))
    elif args.cmd == "leave":
        leave(args.name, args.local)
    else:
        folder = registry(args.local)
        names = live(folder)
        for name in names:
            with contextlib.suppress(OSError):
                print(name, (folder / name).read_text(encoding="utf-8").replace("\n", "  "))
        print(f"{len(names)} active; the next lane build would get {share(len(names) + 1)} threads")
    return 0


if __name__ == "__main__":
    sys.exit(main())
