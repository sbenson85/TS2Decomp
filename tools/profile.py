#!/usr/bin/env python3
"""Where the time goes: reads a sampling profile of the host (TS2HOST_PROFILE; host/shared/profiler.h, docs/coverage.md
"Where the time goes") and reports, overall and per phase (the host's `mark` control commands): wall time, samples per
thread, the top functions by self and by inclusive samples (name, status, module), self samples by subsystem and by
module, and the share of samples spent waiting (the leaf in a wait, sleep, file I/O or message-wait system call).

  tools/py -I tools/profile.py PROFILE [--map MAP] [--db DIR] [--phase NAME] [--thread main|image|other|TID]
                               [--top N] [--callers FUNC] [--json] [--collapsed OUT] [--chain-only]

PROFILE is ts2profile-<start>-<pid>.txt (tools/game.ps1 keeps it in local/profile/ with the host's linker map beside it
as the same name .map; --map names another). Image frames are named from db/ (functions.jsonl ranges; names.jsonl,
else Ghidra's; status from db/status/<group>.jsonl, "library" for db/library-matches.jsonl rows; subsystem from
db/subsystems.jsonl); host frames (H<offset>, our code) from the map, which must be the same link as the run's host (its
"Timestamp is" equals the profile's host stamp, or the tool refuses it); DLL frames by the nearest export the host
resolved at run time (X lines), else module+offset.

A caller frame is a return address: it is looked up at address - 1 (the call instruction). Frames found by the stack
scan rather than the frame-pointer chain (suffix ~ gap, * scan in the file) may include stale return addresses;
--chain-only drops them. A function is counted once per sample for inclusive time, however often it recurs.

--phase NAME     only that phase (its name from the mark, or its number; "start" is the first, "window" the host's own
                 when the game window appears)
--thread T       only samples of threads with that role (main, image: started in the image, other) or id
--callers FUNC   who calls FUNC (a name, a substring of one, or an image rva 0x...), by inclusive samples
--collapsed OUT  folded stacks (`thread;root;...;leaf count`) for flame graph tools
--json           the report as JSON
"""
import argparse
import bisect
import json
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
from espfind import MapFile, readable  # noqa: E402

ROLES = {"m": "main", "i": "image", "o": "other", "l": "listed"}

# The leaf (or the first named system frame near it) of a waiting thread: export names of ntdll, win32u, kernelbase.
WAIT_KINDS = [
    ("io", re.compile(r"^(Nt|Zw)(ReadFile|WriteFile|CreateFile|OpenFile|QueryAttributesFile|QueryFullAttributesFile|"
                      r"QueryDirectoryFile(Ex)?|QueryInformationFile|QueryVolumeInformationFile|SetInformationFile|"
                      r"FlushBuffersFile|FsControlFile|DeviceIoControlFile|ReadFileScatter|WriteFileGather|"
                      r"CreateSection|MapViewOfSection|UnmapViewOfSection(Ex)?|Close)$|^(ReadFile|WriteFile|CreateFile[AW2]?)$")),
    ("msg", re.compile(r"^NtUser(MsgWaitForMultipleObjectsEx|WaitMessage|GetMessage|WaitForInputIdle|RealInternalGetMessage)$|"
                       r"^(MsgWaitForMultipleObjects(Ex)?|WaitMessage|GetMessage[AW])$")),
    ("wait", re.compile(r"^(Nt|Zw)(WaitFor\w+|DelayExecution|RemoveIoCompletion(Ex)?|WaitForWorkViaWorkerFactory|"
                        r"WaitForAlertByThreadId|SignalAndWaitForSingleObject|ReplyWaitReceivePort(Ex)?|"
                        r"AlpcSendWaitReceivePort|WaitLowEventPair|WaitHighEventPair|Yield\w*)$|"
                        r"^(Sleep(Ex)?|WaitForSingleObject(Ex)?|WaitForMultipleObjects(Ex)?|SleepConditionVariable\w+|"
                        r"Rtl(Sleep\w+|Wait\w+|Acquire\w+|Enter\w+Section)|ZwDelayExecution)$")),
]
SYSTEM = {"ntdll.dll", "win32u.dll", "kernelbase.dll", "kernel32.dll", "user32.dll", "wow64.dll", "wow64cpu.dll"}


# ---- the profile ----

class Profile:
    def __init__(self, path):
        self.path = Path(path)
        self.head = {}
        self.threads = {}   # index -> {"tid", "role", "start", "samples", "gone"}
        self.modules = []   # (base, size, name)
        self.phases = []    # (ms, name)
        self.exports = {}   # token -> "name+delta"
        self.stacks = []    # (phase, thread index, count, [token])
        self.complete = False
        phase = thread = 0
        with open(self.path, encoding="ascii", errors="replace") as f:
            for line in f:
                parts = line.split()
                if not parts:
                    continue
                kind = parts[0]
                if kind == "S":
                    self.stacks.append((phase, thread, int(parts[1]), parts[2:]))
                elif kind == "G":
                    phase, thread = int(parts[1]), int(parts[2])
                elif kind == "X":
                    self.exports[parts[1]] = parts[2]
                elif kind == "P":
                    self.phases.append((int(parts[1]), parts[2] if len(parts) > 2 else "?"))
                elif kind == "T":
                    self.threads[int(parts[1])] = {"tid": int(parts[2]), "role": ROLES.get(parts[3], parts[3]),
                                                   "start": parts[4], "samples": int(parts[6]) if len(parts) > 6 else 0,
                                                   "gone": "gone" in parts[7:]}
                elif kind == "D":
                    self.modules.append((int(parts[1], 16), int(parts[2], 16), parts[3]))
                elif kind == "end":
                    self.complete = True
                elif kind == "#":
                    self.head["format"] = " ".join(parts[1:])
                else:
                    self.head[kind] = parts[1:]
        if not self.head.get("format", "").startswith("ts2profile"):
            raise SystemExit(f"{path}: not a ts2profile file")
        if not self.phases:
            self.phases = [(0, "start")]
        self.elapsed_ms = int(self.head.get("elapsed_ms", ["0"])[0])
        self.host_stamp = None
        host = self.head.get("host", [])
        if "stamp" in host:
            self.host_stamp = int(host[host.index("stamp") + 1], 16)
        self.stats = {}
        st = self.head.get("stats", [])
        for k, v in zip(st[::2], st[1::2]):
            self.stats[k] = int(v)

    def phase_wall_ms(self, index):
        start = self.phases[index][0]
        end = self.phases[index + 1][0] if index + 1 < len(self.phases) else self.elapsed_ms
        return max(0, end - start)


# ---- names ----

def jsonl(path):
    if not Path(path).exists():
        return []
    with open(path, encoding="utf-8") as f:
        return [json.loads(line) for line in f if line.strip()]


class Db:
    """The image's functions: ranges, names, status, group, subsystem (whatever of db/ exists)."""

    def __init__(self, db):
        db = Path(db)
        self.funcs = {}
        for row in jsonl(db / "functions.jsonl"):
            self.funcs[int(row["rva"], 16)] = (row.get("size") or 1, row.get("name"))
        self.starts = sorted(self.funcs)
        self.names = {int(r["rva"], 16): r["name"] for r in jsonl(db / "names.jsonl") if r.get("rva") and r.get("name")}
        self.library = {}
        for r in jsonl(db / "library-matches.jsonl"):
            if r.get("rva"):
                self.library[int(r["rva"], 16)] = (r.get("names") or ["?"])[0]
        self.status, self.group = {}, {}
        status_dir = db / "status"
        for p in sorted(status_dir.glob("*.jsonl")) if status_dir.is_dir() else []:
            for r in jsonl(p):
                rva = int(r["rva"], 16)
                self.status[rva] = r.get("status", "?")
                self.group[rva] = p.stem
        self.subsystem = {int(r["rva"], 16): r["subsystem"] for r in jsonl(db / "subsystems.jsonl") if r.get("rva")}

    def containing(self, rva):
        i = bisect.bisect_right(self.starts, rva) - 1
        if i >= 0:
            start = self.starts[i]
            if rva < start + self.funcs[start][0]:
                return start
        return None

    def describe(self, start):
        name = self.names.get(start) or self.library.get(start) or self.funcs.get(start, (0, None))[1] or "FUN_%08x" % (0xa0000000 + start)
        status = self.status.get(start) or ("library" if start in self.library else "-")
        return name, status, self.subsystem.get(start, "?"), self.group.get(start, "")


def read_map(path, stamp):
    """The host's map (espfind.MapFile), refused when its "Timestamp is" isn't the run's host stamp."""
    text = Path(path).read_text(encoding="latin-1")
    m = re.search(r"Timestamp is ([0-9a-fA-F]+)", text)
    if stamp is not None and (not m or int(m.group(1), 16) != stamp):
        raise SystemExit("%s is not the run's host map (stamp %s, the profile's host %08x): pass the map of the same link, "
                         "or --no-map" % (path, m.group(1) if m else "missing", stamp))
    return MapFile(text)


class Namer:
    """Frame token -> function key, and function key -> facts (name, module, status, subsystem)."""

    def __init__(self, profile, db, host_map):
        self.profile, self.db, self.map = profile, db, host_map
        self.cache = {}
        self.facts = {}

    def function(self, token, leaf):
        key = (token, leaf)
        if key in self.cache:
            return self.cache[key]
        out = self._function(token, leaf)
        self.cache[key] = out
        return out

    def _function(self, token, leaf):
        back = 0 if leaf else 1
        if token[0] == "H":
            off = int(token[1:], 16)
            found = self.map.find(off - back) if self.map else None
            if found:
                mangled, obj, _ = found
                name = readable(mangled) or mangled
                fid = "host:" + mangled
                self.facts.setdefault(fid, {"name": name, "module": "host", "status": "ours", "subsystem": "host (ours)",
                                            "group": obj})
            else:
                fid = "host:+%x" % off
                self.facts.setdefault(fid, {"name": "ours+0x%x" % off, "module": "host", "status": "ours",
                                            "subsystem": "host (ours)", "group": ""})
            return fid
        if token[0] == "M":
            module, _, off = token[1:].rpartition("+")
            export = self.profile.exports.get(token)
            if export:
                name = export.rpartition("+")[0] or export
                fid = "%s!%s" % (module.lower(), name)
                label = "%s!%s" % (module, name)
            else:
                fid = "%s+%s" % (module.lower(), off)
                label = fid
            self.facts.setdefault(fid, {"name": label, "module": module.lower(), "status": "dll", "subsystem": "dll:" + module.lower(),
                                        "group": "", "export": name if export else None})
            return fid
        if token[0] == "?":
            fid = "?"
            self.facts.setdefault(fid, {"name": "? (no module)", "module": "?", "status": "-", "subsystem": "?", "group": ""})
            return fid
        rva = int(token, 16)
        start = self.db.containing(rva - back) if self.db else None
        if start is None:
            fid = "image:?%x" % rva
            self.facts.setdefault(fid, {"name": "image+0x%x (no function)" % rva, "module": "image", "status": "-",
                                        "subsystem": "?", "group": ""})
            return fid
        fid = "image:%x" % start
        if fid not in self.facts:
            name, status, subsystem, group = self.db.describe(start)
            self.facts[fid] = {"name": name, "module": "image", "status": status, "subsystem": subsystem, "group": group,
                               "rva": "0x%x" % start}
        return fid


def wait_kind(namer, fids):
    """'wait', 'io' or 'msg' when the first system frames (leaf first, at most 3) name a waiting call; else None."""
    for fid in fids[:3]:
        f = namer.facts[fid]
        if f["module"] not in SYSTEM:
            return None
        name = f.get("export")
        if not name:
            continue
        for kind, pattern in WAIT_KINDS:
            if pattern.match(name):
                return kind
    return None


# ---- the report ----

def thread_matches(profile, index, want):
    if want is None:
        return True
    t = profile.threads.get(index, {})
    return want == t.get("role") or want == str(t.get("tid"))


def phase_index(profile, want):
    if want is None:
        return None
    for i, (_, name) in enumerate(profile.phases):
        if name == want:
            return i
    if want.isdigit() and int(want) < len(profile.phases):
        return int(want)
    raise SystemExit("no phase %r (phases: %s)" % (want, ", ".join(n for _, n in profile.phases)))


def samples_of(profile, namer, phase=None, thread=None, chain_only=False):
    """[(phase, thread, count, [fid] leaf first)] after the filters."""
    out = []
    for ph, th, count, tokens in profile.stacks:
        if phase is not None and ph != phase:
            continue
        if not thread_matches(profile, th, thread):
            continue
        fids = []
        for i, tok in enumerate(tokens):
            method = tok[-1] if tok[-1] in "~*" else ""
            if method and chain_only:
                continue
            fids.append(namer.function(tok.rstrip("~*"), i == 0))
        out.append((ph, th, count, fids))
    return out


def summarize(profile, namer, rows, top):
    total = sum(c for _, _, c, _ in rows)
    self_, incl, subsystems, modules, waits = Counter(), Counter(), Counter(), Counter(), Counter()
    per_thread = Counter()
    per_thread_wait = Counter()
    for _, th, count, fids in rows:
        per_thread[th] += count
        if not fids:
            continue
        leaf = fids[0]
        self_[leaf] += count
        for fid in set(fids):
            incl[fid] += count
        f = namer.facts[leaf]
        subsystems[f["subsystem"]] += count
        modules[f["module"]] += count
        w = wait_kind(namer, fids)
        if w:
            waits[w] += count
            per_thread_wait[th] += count

    def rows_of(counter):
        return [dict(namer.facts[fid], id=fid, samples=n, share=round(n / total, 4) if total else 0) for fid, n in counter.most_common(top)]

    threads = []
    for th, n in per_thread.most_common():
        t = profile.threads.get(th, {})
        threads.append({"index": th, "tid": t.get("tid"), "role": t.get("role"), "start": t.get("start"), "samples": n,
                        "waiting": per_thread_wait[th]})
    return {
        "samples": total,
        "threads": threads,
        "self": rows_of(self_),
        "inclusive": rows_of(incl),
        "subsystems": [{"subsystem": k, "samples": n, "share": round(n / total, 4) if total else 0} for k, n in subsystems.most_common()],
        "modules": [{"module": k, "samples": n, "share": round(n / total, 4) if total else 0} for k, n in modules.most_common()],
        "waiting": {k: waits[k] for k in ("wait", "io", "msg")},
        "waiting_share": round(sum(waits.values()) / total, 4) if total else 0,
    }


def callers(namer, rows, func, db):
    """Who calls FUNC: the next frame up from FUNC's first (innermost) appearance, by samples."""
    want_rva = None
    if re.fullmatch(r"0x[0-9a-fA-F]+", func):
        want_rva = int(func, 16)

    def matches(fid):
        f = namer.facts[fid]
        if want_rva is not None:
            return f.get("rva") is not None and int(f["rva"], 16) == want_rva
        return fid == func or f["name"] == func or func.lower() in f["name"].lower()

    found, total, names = Counter(), 0, set()
    for _, _, count, fids in rows:
        for i, fid in enumerate(fids):
            if matches(fid):
                names.add(namer.facts[fid]["name"])
                total += count
                found[fids[i + 1] if i + 1 < len(fids) else "(top of the stack)"] += count
                break
    return total, sorted(names), found


def report(profile, namer, args):
    phase = phase_index(profile, args.phase)
    out = {"file": str(profile.path), "complete": profile.complete, "elapsed_ms": profile.elapsed_ms,
           "interval_us": int(profile.head.get("interval_us", ["0"])[0]), "stats": profile.stats,
           "started": " ".join(profile.head.get("started", [])), "phases": []}
    for i, (ms, name) in enumerate(profile.phases):
        if phase is not None and i != phase:
            continue
        rows = samples_of(profile, namer, i, args.thread, args.chain_only)
        entry = {"index": i, "name": name, "start_ms": ms, "wall_ms": profile.phase_wall_ms(i)}
        entry.update(summarize(profile, namer, rows, args.top))
        out["phases"].append(entry)
    if phase is None:
        out["overall"] = summarize(profile, namer, samples_of(profile, namer, None, args.thread, args.chain_only), args.top)
        out["overall"]["wall_ms"] = profile.elapsed_ms
    return out


def pct(n, total):
    return "%5.1f%%" % (100.0 * n / total) if total else "    -"


def print_section(title, s, top):
    total = s["samples"]
    print("== %s: %s ms wall, %d samples, waiting %s (wait %d, io %d, msg %d)" % (
        title, s["wall_ms"], total, pct(sum(s["waiting"].values()), total), s["waiting"]["wait"], s["waiting"]["io"], s["waiting"]["msg"]))
    print("  threads:")
    for t in s["threads"]:
        print("    %-6s tid %-6s %7d samples  waiting %s  start %s" % (t["role"], t["tid"], t["samples"], pct(t["waiting"], t["samples"]), t["start"]))
    for key, label in (("self", "self"), ("inclusive", "inclusive")):
        print("  top %d by %s:" % (top, label))
        for r in s[key]:
            print("    %s %7d  %-12s %-14s %-18s %s" % (pct(r["samples"], total), r["samples"], r["module"][:12], r["status"][:14],
                                                    r["subsystem"][:18], r["name"]))
    print("  self by subsystem:")
    for r in s["subsystems"][:top]:
        print("    %s %7d  %s" % (pct(r["samples"], total), r["samples"], r["subsystem"]))
    print("  self by module:")
    for r in s["modules"][:top]:
        print("    %s %7d  %s" % (pct(r["samples"], total), r["samples"], r["module"]))


def collapsed(profile, namer, rows, out):
    folded = Counter()
    for _, th, count, fids in rows:
        t = profile.threads.get(th, {})
        names = ["%s-%s" % (t.get("role", "thread"), t.get("tid", th))]
        names += [re.sub(r"[;\s]", "_", namer.facts[fid]["name"]) for fid in reversed(fids)]
        folded[";".join(names)] += count
    with open(out, "w", encoding="utf-8") as f:
        for stack, n in sorted(folded.items()):
            f.write("%s %d\n" % (stack, n))
    return len(folded)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("profile")
    ap.add_argument("--map", help="the host's linker map of the same link (default: PROFILE with .map, if there)")
    ap.add_argument("--no-map", action="store_true", help="name host frames by offset only")
    ap.add_argument("--db", default=str(ROOT / "db"))
    ap.add_argument("--phase")
    ap.add_argument("--thread", help="main, image, other, listed, or a thread id")
    ap.add_argument("--top", type=int, default=20)
    ap.add_argument("--callers", metavar="FUNC")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--collapsed", metavar="OUT")
    ap.add_argument("--chain-only", action="store_true", help="drop frames found by the stack scan (~ gap, * scan)")
    args = ap.parse_args(argv)

    profile = Profile(args.profile)
    host_map = None
    if not args.no_map:
        path = Path(args.map) if args.map else profile.path.with_suffix(".map")
        if path.exists():
            host_map = read_map(path, profile.host_stamp)
        elif args.map:
            raise SystemExit("no map %s" % path)
    db = Db(args.db) if Path(args.db).is_dir() else None
    namer = Namer(profile, db, host_map)

    if args.callers:
        phase = phase_index(profile, args.phase)
        rows = samples_of(profile, namer, phase, args.thread, args.chain_only)
        total, names, found = callers(namer, rows, args.callers, db)
        if args.json:
            json.dump({"function": args.callers, "matched": names, "samples": total,
                       "callers": [dict(namer.facts.get(k, {"name": k}), id=k, samples=n) for k, n in found.most_common(args.top)]},
                      sys.stdout, indent=1)
            print()
            return 0
        print("%s: %d samples (inclusive) in %s" % (args.callers, total, ", ".join(names) or "nothing"))
        for k, n in found.most_common(args.top):
            f = namer.facts.get(k, {"name": k, "module": "", "status": ""})
            print("  %s %7d  %-12s %-14s %s" % (pct(n, total), n, f["module"][:12], f["status"][:14], f["name"]))
        return 0

    if args.collapsed:
        phase = phase_index(profile, args.phase)
        n = collapsed(profile, namer, samples_of(profile, namer, phase, args.thread, args.chain_only), args.collapsed)
        print("%d folded stacks written to %s" % (n, args.collapsed), file=sys.stderr)

    out = report(profile, namer, args)
    if args.json:
        json.dump(out, sys.stdout, indent=1)
        print()
        return 0
    st = profile.stats
    print("%s: %s, %d ms, interval %d us, %d samples (%d ticks, %d failed, %d dropped: table full), threads held %d ms "
          "suspended, map %s%s" % (profile.path.name, out["started"], profile.elapsed_ms, out["interval_us"], st.get("samples", 0),
                                   st.get("ticks", 0), st.get("failed", 0), st.get("dropped", 0), st.get("suspend_us", 0) // 1000,
                                   "yes" if host_map else "no", "" if profile.complete else " (INCOMPLETE: no end line)"))
    print("phases: " + ", ".join("%s %d ms" % (p["name"], p["wall_ms"]) for p in out["phases"]))
    if "overall" in out:
        print_section("overall", out["overall"], args.top)
    for p in out["phases"]:
        print_section("phase %d %s (from %d ms)" % (p["index"], p["name"], p["start_ms"]), p, args.top)
    return 0


if __name__ == "__main__":
    sys.exit(main())
