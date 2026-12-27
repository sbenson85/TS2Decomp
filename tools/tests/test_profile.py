#!/usr/bin/env python3
"""Tests for tools/profile.py (the host's sampling profile -> time by function, subsystem, module, phase). Run:

  tools/py -I tools/tests/test_profile.py

A synthetic profile (two threads, two phases, chain, gap and scan frames, DLL leaves named by export), a synthetic db
(functions, names, status, subsystems, library matches) and a synthetic host map.
"""
import io
import json
import shutil
import sys
import tempfile
from contextlib import redirect_stdout
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import profile as prof  # noqa: E402  (tools/profile.py, ahead of the standard library's profile on sys.path)

failures = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        failures.append(what)


def write_jsonl(path, rows):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8")


PROFILE = """# ts2profile 1
interval_us 2000
pick game
image a0000000 00e00000
host 00400000 00200000 stamp 11223344
started 2026-11-22 13:00:00.000 pid 42 process_ms 100
elapsed_ms 10000
stats ticks 5000 samples 100 failed 0 dropped 0 suspend_us 5000 stacks 5 writes 1 write_ms 3 write_failures 0
T 0 100 m H1000 samples 80
T 1 200 i 2000 samples 20 gone
D 77000000 00100000 ntdll.dll
P 0 start
P 4000 menu
X Mntdll.dll+1234 NtWaitForSingleObject+c
X Mntdll.dll+2000 NtReadFile+c
G 0 0
S 30 1010 2005 H1105~
S 10 Mntdll.dll+1234 1015* 2005*
G 0 1
S 20 Mntdll.dll+2000 2010
G 1 0
S 25 2015 2005
S 15 H1004 1020
end
"""

MAP = """ ts2host

 Timestamp is 11223344 (Sun Nov 22 13:00:00 2026)

 Preferred load address is 00400000

  Address         Publics by Value              Rva+Base       Lib:Object

 0001:00000000       ?Foo@ns@@YAXXZ             00401000 f   foo.obj
 0001:00000100       ?Bar@@YAXXZ                00401100 f   bar.obj
"""


def make(root):
    db = root / "db"
    write_jsonl(db / "functions.jsonl", [
        {"rva": "0x1000", "size": 0x20, "name": "FUN_a0001000"},
        {"rva": "0x2000", "size": 0x20, "name": "FUN_a0002000"},
        {"rva": "0x3000", "size": 0x20, "name": "FUN_a0003000"},
    ])
    write_jsonl(db / "names.jsonl", [{"rva": "0x1000", "name": "cLoader::Read"}, {"rva": "0x2000", "name": "cApp::Tick"}])
    write_jsonl(db / "status" / "Loader.jsonl", [{"rva": "0x1000", "status": "verified"}])
    write_jsonl(db / "subsystems.jsonl", [{"rva": "0x1000", "subsystem": "resources"}, {"rva": "0x2000", "subsystem": "framework-gz"}])
    write_jsonl(db / "library-matches.jsonl", [{"rva": "0x3000", "names": ["_memcpy"], "lib": ["crt"]}])
    p = root / "ts2profile-20261122-130000-42.txt"
    p.write_text(PROFILE, encoding="ascii")
    p.with_suffix(".map").write_text(MAP, encoding="latin-1")
    return db, p


def run(args):
    buf = io.StringIO()
    with redirect_stdout(buf):
        code = prof.main(args)
    return code, buf.getvalue()


def by_name(rows):
    return {r["name"]: r["samples"] for r in rows}


def main():
    root = Path(tempfile.mkdtemp(prefix="test_profile_"))
    try:
        db, p = make(root)
        code, text = run([str(p), "--db", str(db), "--json"])
        out = json.loads(text)
        o = out["overall"]
        check(code == 0 and out["complete"], "reads the file to its end line")
        check(o["samples"] == 100, "overall samples: %d" % o["samples"])
        check([(x["name"], x["wall_ms"]) for x in out["phases"]] == [("start", 4000), ("menu", 6000)], "phase wall times from P lines and elapsed_ms")
        check([x["samples"] for x in out["phases"]] == [60, 40], "samples per phase")
        self_ = by_name(o["self"])
        check(self_ == {"cLoader::Read": 30, "cApp::Tick": 25, "ntdll.dll!NtReadFile": 20, "ns::Foo": 15,
                        "ntdll.dll!NtWaitForSingleObject": 10}, "self by function (leaf exact, DLL leaves by export, host by map): %s" % self_)
        incl = by_name(o["inclusive"])
        check(incl.get("cApp::Tick") == 85, "inclusive counts a function once per sample (recursion in one stack): %s" % incl.get("cApp::Tick"))
        check(incl.get("cLoader::Read") == 55 and incl.get("Bar") == 30 and incl.get("ns::Foo") == 15,
              "inclusive: callers looked up at the return address - 1, host callers by map: %s" % incl)
        rows = {r["name"]: r for r in o["self"]}
        check(rows["cLoader::Read"]["status"] == "verified" and rows["cLoader::Read"]["subsystem"] == "resources"
              and rows["cLoader::Read"]["group"] == "Loader", "status, group and subsystem from db")
        check(rows["cApp::Tick"]["status"] == "-" and rows["ns::Foo"]["module"] == "host", "no status: '-'; host frames in module host")
        check(by_name([dict(name=r["subsystem"], samples=r["samples"]) for r in o["subsystems"]]) ==
              {"resources": 30, "framework-gz": 25, "dll:ntdll.dll": 30, "host (ours)": 15}, "self by subsystem")
        check({r["module"]: r["samples"] for r in o["modules"]} == {"image": 55, "ntdll.dll": 30, "host": 15}, "self by module")
        check(o["waiting"] == {"wait": 10, "io": 20, "msg": 0} and abs(o["waiting_share"] - 0.3) < 1e-9, "waiting: %s" % o["waiting"])
        th = {t["role"]: (t["samples"], t["waiting"]) for t in o["threads"]}
        check(th == {"main": (80, 10), "image": (20, 20)}, "samples and waiting per thread: %s" % th)

        code, text = run([str(p), "--db", str(db), "--json", "--chain-only"])
        incl = by_name(json.loads(text)["overall"]["inclusive"])
        check(incl.get("cLoader::Read") == 45 and incl.get("cApp::Tick") == 75 and "Bar" not in incl, "--chain-only drops gap and scan frames: %s" % incl)

        code, text = run([str(p), "--db", str(db), "--json", "--phase", "menu"])
        out = json.loads(text)
        check(len(out["phases"]) == 1 and out["phases"][0]["samples"] == 40 and "overall" not in out, "--phase NAME")
        code, text = run([str(p), "--db", str(db), "--json", "--phase", "0"])
        check(json.loads(text)["phases"][0]["name"] == "start", "--phase by number")
        code, text = run([str(p), "--db", str(db), "--json", "--thread", "image"])
        check(json.loads(text)["overall"]["samples"] == 20, "--thread by role")
        code, text = run([str(p), "--db", str(db), "--json", "--thread", "100"])
        check(json.loads(text)["overall"]["samples"] == 80, "--thread by id")

        code, text = run([str(p), "--db", str(db), "--json", "--callers", "cLoader::Read"])
        c = json.loads(text)
        callers = {r["name"]: r["samples"] for r in c["callers"]}
        check(c["samples"] == 55 and callers == {"cApp::Tick": 40, "(top of the stack)": 15}, "--callers: %s" % callers)
        code, text = run([str(p), "--db", str(db), "--json", "--callers", "0x2000"])
        c = json.loads(text)
        check(c["samples"] == 85, "--callers by rva: %d" % c["samples"])

        folded = root / "folded.txt"
        code, text = run([str(p), "--db", str(db), "--collapsed", str(folded), "--top", "3"])
        lines = folded.read_text(encoding="utf-8").splitlines()
        check("main-100;Bar;cApp::Tick;cLoader::Read 30" in lines and "image-200;cApp::Tick;ntdll.dll!NtReadFile 20" in lines
              and "main-100;cApp::Tick;cApp::Tick 25" in lines, "--collapsed: root first, leaf last, counts: %s" % lines)
        check(sum(int(l.rsplit(" ", 1)[1]) for l in lines) == 100, "--collapsed keeps every sample")
        check("== overall" in text and "phase 1 menu" in text and "cLoader::Read" in text, "text report has overall and phase sections")

        # A map of another link is refused; --no-map names host frames by offset.
        other = root / "other.map"
        other.write_text(MAP.replace("11223344", "55667788"), encoding="latin-1")
        try:
            run([str(p), "--db", str(db), "--map", str(other)])
            refused = False
        except SystemExit as e:
            refused = "not the run's host map" in str(e)
        check(refused, "a map with another stamp is refused")
        code, text = run([str(p), "--db", str(db), "--json", "--no-map"])
        check("ours+0x1004" in by_name(json.loads(text)["overall"]["self"]), "--no-map: host frames by offset")

        d = prof.Db(db)
        check(d.describe(0x3000)[:2] == ("_memcpy", "library"), "library matches: name and status 'library'")
        check(d.containing(0x2020) is None and d.containing(0x201f) == 0x2000, "function ranges end at start + size")

        # An unfinished file (killed run, no end line) is still read and flagged.
        cut = root / "cut.txt"
        cut.write_text(PROFILE.replace("end\n", ""), encoding="ascii")
        code, text = run([str(cut), "--db", str(db), "--no-map"])
        check("INCOMPLETE" in text, "a file without its end line is reported incomplete")
        try:
            bad = root / "bad.txt"
            bad.write_text("hello\n", encoding="ascii")
            prof.Profile(bad)
            rejected = False
        except SystemExit:
            rejected = True
        check(rejected, "a file that isn't a profile is rejected")
    finally:
        shutil.rmtree(root, ignore_errors=True)
    print("%d failure(s)" % len(failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
