#!/usr/bin/env python3
"""Tests for tools/slotsweep.py's runtime receivers (tools/slotrecv.py's line-keyed records as --receivers input) and
its Call<kSlot> guard. Run:

  tools/py -I tools/tests/test_slotsweep_runtime.py
"""
import io
import json
import shutil
import sys
import tempfile
from contextlib import redirect_stdout
from pathlib import Path
from types import SimpleNamespace

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import slotsweep  # noqa: E402

failures = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        failures.append(what)


def fact(iface, slot, name, nparams=0):
    return {"iface": iface, "slot": slot, "name": name, "ret": "u32",
            "params": [{"type": "u32", "name": f"p{i}"} for i in range(nparams)]}


FACTS = [fact("cIShape", 3, "Sides"), fact("cIShape", 4, "Scale", 1), fact("cIRock", 3, "Crack"),
         fact("cIRock", 1, "Roll")]

SOURCE = """void Run(void *a, void *b, void *c, cIRock *rock)
{
    RawSlot<3>(a);
    RawSlot<3>(b); // receiver: cIRock
    RawSlot<3>(c); RawSlot<3>(a);
    Call<28>(rock, 1u);
    RawSlot<4>(a, 2u);
    RawSlot<3>(b); RawSlot<3>(c);
    RawSlot<3>(rock);
}
"""


def col(line, needle, nth=0):
    text = SOURCE.split("\n")[line - 1]
    at = -1
    for _ in range(nth + 1):
        at = text.index(needle, at + 1)
    return at + 1


def facts_triple():
    by_slot, by_iface = {}, {}
    for f in FACTS:
        by_slot.setdefault(f["slot"], []).append(f)
        by_iface.setdefault(f["iface"], []).append(f)
    return by_slot, by_iface, {}


def main():
    tmp = Path(tempfile.mkdtemp(prefix="slotsweep-"))
    try:
        path = tmp / "Calls.cpp"
        path.write_text(SOURCE, encoding="utf-8", newline="\n")
        rel = slotsweep.repo_rel(path)
        rec = lambda line, slot, iface, c=None, classes=("cSquare",): {  # noqa: E731
            "file": rel, "line": line, "slot": slot, "iface": iface, "classes": list(classes),
            **({"col": c} if c is not None else {})}
        rows = [rec(3, 3, "cIShape", col(3, "RawSlot")),                    # unknown receiver: runtime names it
                rec(4, 3, "cIShape", col(4, "RawSlot")),                    # the comment says cIRock: disagreement
                rec(5, 3, "cIShape", col(5, "RawSlot", 1)),                 # two on a line: only the second
                rec(6, 1, "cIRock", col(6, "Call")),                        # Call<28>: read as slot 1, never rewritten
                rec(7, 5, "cIShape", col(7, "RawSlot")),                    # another slot than the source's: not used
                rec(8, 3, "cIShape"), rec(8, 3, "cIRock"),                  # no columns, two calls: ambiguous
                rec(9, 3, "cIShape", 99)]                                   # the line's only call: column not needed
        rfile = tmp / "recv.jsonl"
        rfile.write_text("".join(json.dumps(r) + "\n" for r in rows) +
                         json.dumps({"file": rel, "line": 3, "col": 5, "slot": -1, "view": "cIRock",
                                     "classes": ["cSquare"], "fits": False}) + "\n" +
                         json.dumps({"file": "src/x.cpp", "object": "p", "iface": "cIRock"}) + "\n", encoding="utf-8")
        extra, runtime, views = slotsweep.read_receivers(str(rfile))
        check(extra == {("src/x.cpp", "p"): "cIRock"} and len(views) == 1 and len(runtime) == 7,
              "read_receivers: a scout's pairs, line-keyed records and views apart")

        args = SimpleNamespace(by_name=False, confirmed_only=False)
        notes = []
        text, edits, skipped = slotsweep.plan(path, facts_triple(), {}, extra, args, runtime, notes)
        by_line = {}
        for e in edits:
            by_line.setdefault(e["line"], []).append(e)
        why = dict(skipped)

        e = by_line.get(3, [None])[0]
        check(e and e["by"] == "runtime" and e["new"] == "As<ifaces::cIShape>(a)->Sides()",
              "an unknown receiver: converted on the runtime record")
        e = by_line.get(4, [None])[0]
        check(e and e["by"] == "runtime" and e["iface"] == "cIShape", "runtime over a comment")
        check(any(line == 4 and "comment says cIRock" in n and "cSquare (cIShape)" in n for line, n in notes),
              "runtime against a comment: a disagreement")
        e5 = by_line.get(5, [])
        check(len(e5) == 1 and e5[0]["old"] == "RawSlot<3>(a)", "two calls on a line: the column picks the one")
        check(6 not in by_line and "Call<slot>" in why.get(6, ""), "a Call<kSlot> helper is skipped")
        check(7 not in by_line, "a record with another slot is not used")
        check(8 not in by_line and any(line == 8 and "no column ties" in n for line, n in notes),
              "records with no column on a line of two calls: ambiguous, a note")
        e = by_line.get(9, [None])[0]
        check(e and e["iface"] == "cIShape" and any(line == 9 and "type says cIRock" in n for line, n in notes),
              "the line's only call takes its record whatever the column; the declared type disagrees")

        # without the records, nothing on the unknown receivers moves
        text, edits0, _ = slotsweep.plan(path, facts_triple(), {}, {}, args)
        check({e["line"] for e in edits0} == {4, 9}, "without records: only the comment and the typed receiver")

        # main prints the views that do not fit
        buf = io.StringIO()
        old = sys.argv
        sys.argv = ["slotsweep.py", str(path), "--dry-run", "--receivers", str(rfile)]
        try:
            with redirect_stdout(buf):
                slotsweep.main()
        finally:
            sys.argv = old
        check(f"disagree {rel}:3:5: the named call As<cIRock> saw cSquare" in buf.getvalue(),
              "a named view seeing a class it does not fit: a disagreement")
        check(path.read_text(encoding="utf-8") == SOURCE, "--dry-run leaves the file")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print(f"{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
