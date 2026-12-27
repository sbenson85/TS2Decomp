#!/usr/bin/env python3
"""Tests for tools/espfind.py (TS2_ESPCHECK host-log findings named from the linker map and grouped). Run:

  tools/py -I tools/tests/test_espfind.py

A synthetic linker map (publics and statics, a template instance, espcheck's reporter, the CRT's RTC failure path) and
a synthetic host log whose reports wrap over two lines, as the real ones do.
"""
import contextlib
import io
import sys
import tempfile
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import espfind as E  # noqa: E402

failures = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        failures.append(what)


MAP = """ ts2host

 Timestamp is 00000000

 Preferred load address is 00400000

 Start         Length     Name                   Class
 0001:00000000 00100000H .text                   CODE

  Address         Publics by Value              Rva+Base       Lib:Object

 0000:00000000       ___safe_se_handler_count   00000000     <absolute>
 0001:00000000       ?Report@espcheck@@YAXHPBD@Z 00401000 f   espcheck.obj
 0001:00000100       __RTC_Failure              00401100 f   MSVCRTD:error.obj
 0001:00000180       ?failwithmessage@@YAXPAXHHPBD@Z 00401180 f   MSVCRTD:error.obj
 0001:00000200       ??$RawSlot@$01X$$V@hook@@YAXPAX@Z 00401200 f i cActiveAnimSkeletal.obj
 0001:00000300       ?Update@cActiveAnimSkeletal@nTSSG@@QAE_NXZ 00401300 f   cActiveAnimSkeletal.obj
 0001:00000400       ??0cActiveAnimSkeletal@nTSSG@@QAE@XZ 00401400 f   cActiveAnimSkeletal.obj
 0001:00000480       ??1cActiveAnimSkeletal@nTSSG@@UAE@XZ 00401480 f   cActiveAnimSkeletal.obj
 0001:00000500       ?Tick@cWorld@@QAEXXZ       00401500 f   cWorld.obj
 0001:00000600       ??$VirtualCall@P6EXPAX@Z$0BC@@@YAXPAX@Z 00401600 f i PrimW.obj

 entry point at        0001:00000000

 Static symbols

 0001:00000700       ?Helper@?A0x1234abcd@nTSSG@@YAXXZ 00401700 f   cActiveAnimSkeletal.obj
 0001:00000800       ?StepJob@@YAXPAX@Z         00401800 f   cTSCASSystem.obj
"""

REASON = ("Run-Time Check Failure #0 - The value of ESP was not properly saved across a function call.  This is "
          "usually a result of calling a function declared with one calling convention with a function pointer "
          "declared with a different calling convention.")


def report(frames):
    return f"00:35:35.737 espcheck: RTC error 1 ({REASON}\n); stack: {frames}\n"


LOG = (
    "00:35:35.700 something else\n"
    # reporter, RTC path, the slot-call template, then the author: grouped under cActiveAnimSkeletal::Update
    + report("ours+0x1010 ours+0x1190 ours+0x1210 ours+0x1320 ours+0x1504")
    + report("ours+0x1010 ours+0x1210 ours+0x1330 ours+0x1504")
    # an anonymous-namespace static as the author
    + report("ours+0x1010 ours+0x1704 ours+0x1504")
    # another template instance (VirtualCall) is a helper too: author is the static StepJob
    + report("ours+0x1010 ours+0x1608 ours+0x1820 image+0x255250")
    # past the last symbol is still that symbol; no frames but helpers before an image frame: the image frame
    + report("ours+0x1010 image+0x52fbe0 ours+0x1804")
    + "00:35:35.800 done\n"
)


def main():
    mp = E.MapFile(MAP)
    check(mp.base == 0x400000, "the preferred load address is the base")
    check(mp.find(0x1320)[:2] == ("?Update@cActiveAnimSkeletal@nTSSG@@QAE_NXZ", "cActiveAnimSkeletal.obj")
          and mp.find(0x1320)[2] == 0x20, "a frame is named by the nearest symbol at or below it, with its offset")
    check(mp.find(0x1300)[2] == 0, "a frame at a symbol's own address is that symbol")
    check(mp.find(0x1700)[0].startswith("?Helper@"), "statics are read too")
    check(mp.find(0x0f00) is None, "a frame below every symbol has no name")
    check(mp.find(0x1100)[1] == "MSVCRTD:error.obj", "the Lib:Object column is kept")

    check(E.readable("?Update@cActiveAnimSkeletal@nTSSG@@QAE_NXZ") == "nTSSG::cActiveAnimSkeletal::Update",
          "readable: a member")
    check(E.readable("??0cActiveAnimSkeletal@nTSSG@@QAE@XZ") == "nTSSG::cActiveAnimSkeletal::cActiveAnimSkeletal",
          "readable: a constructor")
    check(E.readable("??1cActiveAnimSkeletal@nTSSG@@UAE@XZ") == "nTSSG::cActiveAnimSkeletal::~cActiveAnimSkeletal",
          "readable: a destructor")
    check(E.readable("??$RawSlot@$01X$$V@hook@@YAXPAX@Z") == "RawSlot<...>", "readable: a template instance")
    check(E.readable("?Helper@?A0x1234abcd@nTSSG@@YAXXZ") == "nTSSG::`anonymous'::Helper",
          "readable: an anonymous namespace")
    check(E.readable("?StepJob@@YAXPAX@Z") == "StepJob", "readable: a free function")
    check(E.readable("??Hcls@@QAE@XZ") is None, "readable: an operator is left mangled")

    check(E.is_helper("?Report@espcheck@@YAXHPBD@Z", "espcheck.obj"), "helper: espcheck's own frames")
    check(E.is_helper("__RTC_Failure", "MSVCRTD:error.obj"), "helper: the RTC failure path")
    check(E.is_helper("?failwithmessage@@YAXPAXHHPBD@Z", "MSVCRTD:error.obj"), "helper: failwithmessage")
    check(E.is_helper("??$RawSlot@$01X$$V@hook@@YAXPAX@Z", "x.obj"), "helper: a RawSlot instance")
    check(E.is_helper("??$VirtualCall@P6EXPAX@Z$0BC@@@YAXPAX@Z", "x.obj"), "helper: a VirtualCall instance")
    check(not E.is_helper("??$Find@H@@YAHXZ", "x.obj"), "helper: another template is not")
    check(not E.is_helper("?Update@cActiveAnimSkeletal@nTSSG@@QAE_NXZ", "x.obj"), "helper: a member is not")

    reps = E.reports(LOG.replace("\n", "\r\n"))
    check(len(reps) == 5, f"five reports, each joined over its two lines (got {len(reps)})")
    check(reps and reps[0][0] == 1 and reps[0][1].startswith("Run-Time Check Failure #0")
          and reps[0][1].endswith("calling convention."), "the error number and message")
    check(reps and reps[0][2][:2] == [("ours", 0x1010), ("ours", 0x1190)] and len(reps[0][2]) == 5,
          "the frames, in order")
    check(len(reps) > 3 and reps[3][2][-1] == ("image", 0x255250), "image frames are kept")

    groups = E.group(reps, mp)
    keys = {k: len(v) for k, v in groups.items()}
    check(keys.get(("ours", "?Update@cActiveAnimSkeletal@nTSSG@@QAE_NXZ")) == 2,
          f"grouped by the first frame that is not a helper (got {keys})")
    check(keys.get(("ours", "?Helper@?A0x1234abcd@nTSSG@@YAXXZ")) == 1, "a static author")
    check(keys.get(("ours", "?StepJob@@YAXPAX@Z")) == 1, "a VirtualCall instance frame is skipped")
    check(keys.get(("image", 0x52fbe0)) == 1, "an image frame before any author is the group")

    with tempfile.TemporaryDirectory() as d:
        (Path(d) / "ts2host.map").write_text(MAP, encoding="latin-1")
        (Path(d) / "ts2host.log").write_bytes(LOG.encode("utf-8"))
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            rc = E.main([str(Path(d) / "ts2host.log"), "--map", str(Path(d) / "ts2host.map")])
        text = out.getvalue()
        lines = text.splitlines()
        check(rc == 0, "main returns 0")
        check(lines and lines[0].startswith("   2  ?Update@cActiveAnimSkeletal@nTSSG@@QAE_NXZ")
              and "(nTSSG::cActiveAnimSkeletal::Update)" in lines[0], "the largest group first, readable name beside")
        check(len(lines) > 1 and lines[1].strip().startswith("ours+0x1320 ?Update@")
              and "+0x20" in lines[1], "the group's frame under it")
        check(lines and lines[-1] == "5 espcheck report(s) in 4 group(s)", "the summary line")
        check("ours+0x1504" not in text, "without --all, only the author frame")
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            E.main([str(Path(d) / "ts2host.log"), "--map", str(Path(d) / "ts2host.map"), "--all"])
        check("ours+0x1504 ?Tick@cWorld@@QAEXXZ+0x4 (cWorld::Tick)" in out.getvalue(),
              "--all shows the frames after the author")

    print(f"{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
