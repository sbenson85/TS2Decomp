#!/usr/bin/env python3
"""Tests for tools/slotsweep.py's argument check, its revert over several runs and its brief-JSON receivers. Run:

  tools/py -I tools/tests/test_slotsweep_args.py

A temporary tree with one file swept twice (the second run converts the outer call the first deferred): calls written
over two and three lines, an argument spanning two lines, a pointer passed where the fact has a u32, an include that
was there before. A build log names lines of the swept text; the revert must find the edits there, undo the nested pair
to the original text, keep the sweep's include while a named call remains and drop it once none does.
"""
import json
import shutil
import sys
import tempfile
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import slotsweep  # noqa: E402

failures = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        failures.append(what)


FACTS = [{"iface": "cIRock", "slot": 3, "name": "Weigh", "ret": "u32", "params": [{"type": "u32", "name": "key"}]},
         {"iface": "cIRock", "slot": 4, "name": "Count", "ret": "u32", "params": [{"type": "u32", "name": "how"}]}]

SOURCE = """#include "game/vtable.h"
#include "ifaces/cIOld.h"

void F(cIRock *r, int key)
{
    uint32_t a = RawSlot<3, uint32_t>(
        r,
        1u);
    uint32_t b = RawSlot<3, uint32_t>(r, 2u);
    uint32_t c = RawSlot<3, uint32_t>(r, Mix(1,
                                             2));
    uint32_t d = RawSlot<3, uint32_t>(r, RawSlot<4, uint32_t>(r, 0u));
    uint32_t e = RawSlot<3, uint32_t>(r, &key);
    uint32_t g = RawSlot<3, uint32_t>(r, 3u);
}
"""


def facts_triple():
    by_slot, by_iface = {}, {}
    for f in FACTS:
        by_slot.setdefault(f["slot"], []).append(f)
        by_iface.setdefault(f["iface"], []).append(f)
    return by_slot, by_iface, {}


def sweep(path, rel, run):
    """One sweep of the file as main does it: (journal rows, skipped)."""
    text, edits, skipped = slotsweep.plan(path, facts_triple(), {}, {}, SimpleNamespace(by_name=False,
                                                                                       confirmed_only=False))
    new_text, done = slotsweep.apply(path, text, edits)
    rows = []
    for e in done:
        rows.append({k: e[k] for k in ("line", "old", "new", "iface", "method", "by", "tentative")})
        rows[-1].update(file=rel, run=run,
                        added=sorted(x["iface"] for x in done if f'ifaces/{x["iface"]}.h"' not in text))
    path.write_text(new_text, encoding="utf-8", newline="")
    return rows, skipped


def unit_checks():
    ak = slotsweep.arg_kind
    check([ak(x) for x in ("&key", "nullptr", '"abc"', "this", "(this)", "reinterpret_cast<void *>(x)",
                           "(cFoo *)p")] == ["p"] * 7, "arg_kind: &x, nullptr, a string, this, pointer casts are pointers")
    check([ak(x) for x in ("1.5f", "0.0", "2e3")] == ["f"] * 3, "arg_kind: float literals")
    check([ak(x) for x in ("0", "0u", "(0)")] == ["0"] * 3, "arg_kind: the literal zero")
    check([ak(x) for x in ("7u", "0x10", "-1", "static_cast<uint32_t>(p)")] == ["i"] * 4,
          "arg_kind: integer literals and integer casts")
    check([ak(x) for x in ("key", "a && b", "Get()", "x + 1", "n")] == [None] * 5,
          "arg_kind: names, calls and arithmetic are not evident")
    am = slotsweep.arg_mismatch
    check("is a pointer" in (am(["&key"], ["uint32_t"]) or ""), "a pointer for a u32 parameter is rejected")
    check(am(["&key"], ["void *"]) is None and am(["nullptr"], ["cIFoo *"]) is None, "a pointer for a pointer passes")
    check("is an integer" in (am(["5u"], ["void *"]) or ""), "a nonzero integer for a pointer is rejected")
    check(am(["0"], ["void *"]) is None, "the literal zero for a pointer passes (a null pointer constant)")
    check("would convert" in (am(["1.5f"], ["uint32_t"]) or ""), "a float literal for an integer is rejected")
    check("would convert" in (am(["1u"], ["float"]) or ""), "an integer literal for a float is rejected")
    check(am(["key", "1u"], ["uint32_t", "uint32_t"]) is None, "names and matching literals pass")
    check((am(["1u", "&key"], ["uint32_t", "uint32_t"]) or "").startswith("argument 2"),
          "the reason names the argument")


def receivers_checks(tmp):
    brief = [{"file": "src/a.cpp", "calls": [{"line": 12, "col": 5, "slot": 3, "iface": "cIRock", "method": "Weigh",
                                               "classes": ["cRock"]}], "gone": []},
             {"file": "src/b.cpp", "calls": [], "gone": [{"line": 4}]}]
    p = tmp / "brief.json"
    p.write_text(json.dumps(brief, indent=1), encoding="utf-8")
    extra, runtime, views = slotsweep.read_receivers(str(p))
    recs = runtime.get(("src/a.cpp", 12, 3)) or []
    check(not extra and not views and len(runtime) == 1 and recs and recs[0]["iface"] == "cIRock"
          and recs[0]["file"] == "src/a.cpp", "--receivers reads slotrecv brief --json as line-keyed records")
    p.write_text(json.dumps({"file": "src/a.cpp", "line": 12, "col": 5, "slot": 3, "iface": "cIRock"}) + "\n"
                 + json.dumps({"file": "src/a.cpp", "object": "r", "iface": "cIRock"}) + "\n", encoding="utf-8")
    extra, runtime, _ = slotsweep.read_receivers(str(p))
    check(extra == {("src/a.cpp", "r"): "cIRock"} and ("src/a.cpp", 12, 3) in runtime,
          "--receivers still reads JSON lines")


def main():
    unit_checks()
    root = Path(tempfile.mkdtemp(prefix="sweepargs"))
    keep = slotsweep.ROOT
    try:
        receivers_checks(root)
        slotsweep.ROOT = root
        (root / "src").mkdir()
        (root / "build").mkdir()
        path = root / "src" / "X.cpp"
        path.write_text(SOURCE, encoding="utf-8", newline="")
        rel = "src/X.cpp"
        rows1, skipped = sweep(path, rel, "20261201-000000.000001")
        why = dict(skipped)
        check("argument 1 (&key) is a pointer" in why.get(13, ""), "plan skips a pointer argument for the fact's u32")
        rows2, _ = sweep(path, rel, "20261201-000001.000001")
        rows = rows1 + rows2
        check(len(rows1) == 5 and len(rows2) == 1, f"two runs: five edits, then the deferred outer call ({len(rows1)}, "
                                                  f"{len(rows2)})")
        swept = path.read_text(encoding="utf-8")
        lines = swept.split("\n")
        at = {k: next((n for n, l in enumerate(lines, 1) if f"uint32_t {k} =" in l), 0) for k in "abcdeg"}
        check(lines[2] == '#include "ifaces/cIRock.h"' and at == {"a": 7, "b": 8, "c": 9, "d": 11, "e": 12, "g": 13},
              f"the swept file's layout ({at})")
        check(swept.count("ifaces::cIRock") == 6, "every call but the pointer one is named")
        journal = root / "j.jsonl"
        journal.write_text("".join(json.dumps(r) + "\n" for r in rows), encoding="utf-8")
        log = root / "build.log"
        # b moved up one line (the include down one, a's three lines up two); c's error is on its second line
        log.write_text("..\\src\\X.cpp(8): error C2664: 'Weigh': cannot convert argument 1\n"
                       "..\\src\\X.cpp(10): error C2660: 'Mix': function does not take 2 arguments\n"
                       "..\\src\\X.cpp(11): error C2664: 'Weigh': cannot convert argument 1\n", encoding="utf-8")
        slotsweep.revert(str(journal), str(log), None)
        text = path.read_text(encoding="utf-8")
        src = SOURCE.split("\n")
        check(src[8] in text, "an error on a line moved by the edits above reverts that edit")
        check("\n".join(src[9:11]) in text, "an error on the second line of an edit reverts it")
        check(src[11] in text, "the nested pair of two runs goes back to the original text")
        check("->Weigh(1u)" in text and "->Weigh(3u)" in text, "edits the log does not name stay")
        check('#include "ifaces/cIRock.h"' in text, "the include stays while a named call remains")
        slotsweep.revert(str(journal), None, None)
        text = path.read_text(encoding="utf-8")
        check(text == SOURCE, "reverting the rest gives the original file back, its own include kept, the sweep's gone")
    finally:
        slotsweep.ROOT = keep
        shutil.rmtree(root, ignore_errors=True)
    print(f"{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
