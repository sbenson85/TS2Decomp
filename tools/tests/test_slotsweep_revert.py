#!/usr/bin/env python3
"""Tests for tools/slotsweep.py's revert step on a build log. Run:

  tools/py -I tools/tests/test_slotsweep_revert.py

A temporary tree with one swept file and a journal; the log names an error at one edit, a conversion warning inside a
template header whose "see reference" note names another edit, and a note that follows no warning.
"""
import json
import shutil
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import slotsweep  # noqa: E402

failures = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        failures.append(what)


def main():
    root = Path(tempfile.mkdtemp(prefix="sweeprevert"))
    keep = slotsweep.ROOT
    try:
        slotsweep.ROOT = root
        (root / "src").mkdir()
        (root / "build").mkdir()
        lines = ["// l1", "int a = NEW_A(x);", "// l3", "int b = NEW_B(x);", "// l5", "int c = NEW_C(x);", "// l7",
                 "int d = NEW_D(x);", ""]
        (root / "src" / "a.cpp").write_text("\n".join(lines), encoding="utf-8", newline="")
        rows = [{"file": "src/a.cpp", "line": n, "old": f"OLD_{k}(x)", "new": f"NEW_{k}(x)", "iface": "cIThing",
                 "method": "M" + k} for n, k in ((2, "A"), (4, "B"), (6, "C"), (8, "D"))]
        journal = root / "j.jsonl"
        journal.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8")
        log = root / "build.log"
        log.write_text(
            "..\\src\\a.cpp(2): error C2664: cannot convert argument 1\n"
            "..\\src\\game/vtable.h(92): warning C4244: 'argument': conversion from 'int' to 'uint8_t'\n"
            "..\\src\\game/vtable.h(92): note: the template instantiation context (the oldest one first) is\n"
            "..\\src\\a.cpp(4): note: see reference to function template instantiation 'bool VirtualCall<F,3>' being compiled\n"
            "cl : Command line warning D9025 : overriding '/Oy-' with '/Oy'\n"
            "..\\src\\a.cpp(6): note: see reference to function template instantiation 'unrelated' being compiled\n"
            "..\\src\\other.h(1): warning C5205: delete of an abstract class\n"
            "..\\src\\a.cpp(8): note: see reference to class template instantiation 'X' being compiled\n",
            encoding="utf-8")
        slotsweep.revert(str(journal), str(log), None)
        text = (root / "src" / "a.cpp").read_text(encoding="utf-8")
        check("OLD_A(x)" in text, "an error at the edit's line reverts it")
        check("OLD_B(x)" in text, "a conversion warning in a template header reverts the call its note names")
        check("NEW_C(x)" in text, "a note after an unrelated line reverts nothing")
        check("NEW_D(x)" in text, "a note after another kind of warning reverts nothing")
    finally:
        slotsweep.ROOT = keep
        shutil.rmtree(root, ignore_errors=True)
    print(f"{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
