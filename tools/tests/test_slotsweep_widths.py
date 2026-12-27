#!/usr/bin/env python3
"""Tests for tools/slotsweep.py's --widths rows (tools/retwidth.py's settled over-wide calls) and its Word(...) guard.
Run:

  tools/py -I tools/tests/test_slotsweep_widths.py
"""
import json
import shutil
import sys
import tempfile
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


FACTS = [{"iface": "cIRock", "slot": 2, "name": "IsHard", "ret": "bool", "params": [{"type": "u32", "name": "how"}]},
         {"iface": "cIRock", "slot": 3, "name": "Weigh", "ret": "u32", "params": [{"type": "u32", "name": "key"}]}]

SOURCE = """void Run(cIRock *rock, void *key)
{
    uint32_t a = RawSlot<2, uint32_t>(rock, 1u);
    uint32_t b = RawSlot<2, uint32_t>(rock, 2u);
    uint32_t c = RawSlot<3, uint32_t>(rock, Word(key));
    uint32_t d = RawSlot<3, uint32_t>(rock, 3u);
}
"""


def facts_triple():
    by_slot, by_iface = {}, {}
    for f in FACTS:
        by_slot.setdefault(f["slot"], []).append(f)
        by_iface.setdefault(f["iface"], []).append(f)
    return by_slot, by_iface, {}


def main():
    tmp = Path(tempfile.mkdtemp(prefix="slotsweep-widths-"))
    try:
        path = tmp / "Calls.cpp"
        path.write_text(SOURCE, encoding="utf-8", newline="\n")
        rel = slotsweep.repo_rel(path)
        settled = tmp / "settled.jsonl"
        settled.write_text(json.dumps({"file": rel, "line": 3, "iface": "cIRock", "method": "IsHard", "slot": 2,
                                       "call_ret": "uint32_t", "fact_ret": "bool", "why": "test"}) + "\n",
                           encoding="utf-8")
        widths = slotsweep.read_widths(str(settled))
        check(widths == {(rel, 3, "cIRock", "IsHard")}, "read_widths: keyed by file, line, interface and method")

        args = SimpleNamespace(by_name=False, confirmed_only=False)
        _, edits, skipped = slotsweep.plan(path, facts_triple(), {}, {}, args)
        lines = {e["line"] for e in edits}
        why = dict(skipped)
        check(3 not in lines and "the call returns uint32_t, the fact bool" in why.get(3, ""),
              "without --widths: the over-wide call is skipped")
        check(5 not in lines and "Word(...)" in why.get(5, ""), "an argument written Word(...) is skipped")
        check(6 in lines, "the same method without Word(...) converts")

        args.widths = widths
        _, edits, skipped = slotsweep.plan(path, facts_triple(), {}, {}, args)
        by_line = {e["line"]: e for e in edits}
        e = by_line.get(3)
        check(e is not None and e["new"] == "static_cast<uint32_t>(As<ifaces::cIRock>(rock)->IsHard(1u))",
              "a settled row converts, cast back to the call's type")
        check(4 not in by_line, "an unsettled line of the same method stays skipped")
        check(5 not in by_line, "--widths does not lift the Word(...) guard")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print(f"{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
