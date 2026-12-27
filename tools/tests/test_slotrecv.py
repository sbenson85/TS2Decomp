#!/usr/bin/env python3
"""Tests for tools/slotrecv.py (TS2_SLOTTRACE runs -> the interface each slot call's receivers share). Run:

  tools/py -I tools/tests/test_slotrecv.py

A synthetic tree: src/sub/Calls.cpp with slot calls, db/classes.jsonl with a few classes and vtables, db/methods with
facts, and trace files naming places in Calls.cpp with those vtables' rvas.
"""
import io
import json
import shutil
import sys
import tempfile
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from types import SimpleNamespace

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import slotrecv  # noqa: E402

failures = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        failures.append(what)


SOURCE = """#include "game/vtable.h"
void Run(void *one, void *many, void *apart, void *bare, void *twice, void *hex)
{
    VirtualCall<uint32_t(__thiscall *)(void *), 3>(one);
    RawSlot<4>(many, 1u);
    RawSlot<5>(apart);
    RawSlot<6>(bare);
    RawSlot<3>(twice); RawSlot<4>(twice, 2u);
    RawSlot<7>(Helper(RawSlot<8>(one)));
    As<ifaces::cIShape>(many)->Area();
    VirtualCall<uint32_t(__thiscall *)(void *, uint32_t), 4>(
        many, 3u);
    RawSlot<3>(hex);
}
"""
# the column of each call's object argument (what the recorder gives), and of the call itself
L_ONE, L_MANY, L_APART, L_BARE, L_TWICE, L_NEST, L_VIEW, L_MULTI, L_HEX = 4, 5, 6, 7, 8, 9, 10, 11, 13


def col(line, needle, nth=0):
    text = SOURCE.split("\n")[line - 1]
    at = -1
    for _ in range(nth + 1):
        at = text.index(needle, at + 1)
    return at + 1


CLASSES = [
    {"name": "cIShape", "bases": [], "base_offsets": [], "vftables": [{"rva": "0x100", "offset": 0}]},
    {"name": "cSquare", "bases": ["cIShape"], "base_offsets": [0], "vftables": [{"rva": "0x200", "offset": 0}]},
    {"name": "cCircle", "bases": ["cIShape"], "base_offsets": [0], "vftables": [{"rva": "0x300", "offset": 0}]},
    {"name": "cLamp", "bases": [], "base_offsets": [], "vftables": [{"rva": "0x400", "offset": 0}]},
    {"name": "cRock", "bases": [], "base_offsets": [], "vftables": [{"rva": "0x500", "offset": 0}]},
    # cStone's second face is a cIShape at offset 8: its vtable there is 0x608
    {"name": "cStone", "bases": ["cRock", "cIShape"], "base_offsets": [0, 8],
     "vftables": [{"rva": "0x600", "offset": 0}, {"rva": "0x608", "offset": 8}]},
    # cITile extends cIShape and has its own method at slot 3 too; cHex is a tile
    {"name": "cITile", "bases": ["cIShape"], "base_offsets": [0], "vftables": [{"rva": "0x700", "offset": 0}]},
    {"name": "cHex", "bases": ["cITile", "cIShape"], "base_offsets": [0, 0], "vftables": [{"rva": "0x800", "offset": 0}]},
]


def fact(iface, slot, name, cls=None, vtable=0):
    f = {"iface": iface, "slot": slot, "name": name, "ret": "u32", "params": []}
    if cls:
        f["class"] = cls
    if vtable:
        f["vtable"] = vtable
    return f


FACTS = {
    "cIShape": [fact("cIShape", 3, "Sides"), fact("cIShape", 4, "Scale"), fact("cIShape", 8, "Edges")],
    "cILamp": [fact("cILamp", 5, "Glow", cls="cLamp")],
    "cIRock": [fact("cIRock", 5, "Weigh", cls="cRock"), fact("cIRock", 7, "Crack", cls="cRock")],
    "cITile": [fact("cITile", 3, "Corners")],
}


def tree():
    root = Path(tempfile.mkdtemp(prefix="slotrecv-"))
    (root / "src" / "sub").mkdir(parents=True)
    (root / "src" / "sub" / "Calls.cpp").write_text(SOURCE, encoding="utf-8", newline="\n")
    (root / "db" / "methods").mkdir(parents=True)
    (root / "db" / "classes.jsonl").write_text("".join(json.dumps(c) + "\n" for c in CLASSES), encoding="utf-8")
    for name, rows in FACTS.items():
        (root / "db" / "methods" / f"{name}.jsonl").write_text("".join(json.dumps(r) + "\n" for r in rows),
                                                              encoding="utf-8")
    return root


def run_file(root, name, records, path=r"C:\build\..\src\sub\Calls.cpp", dropped=0):
    lines = [f"# ts2slottrace 2 tuples {9:10} foreign {2:10} dropped {dropped:10} table 131072 max 65536",
             f"F 0 {path}", "F 1 C:\\sdk\\include\\xmemory"]
    lines += [f"C 0 {line} {c} {slot} {rva:x}" for line, c, slot, rva in records]
    lines += ["C 1 10 5 3 200", "C 0 4"]  # the last line cut short (a crash mid-flush)
    p = root / f"{name}.txt"
    p.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return str(p)


def by_place(sites):
    return {(s["line"], s["slot"]): s for s in sites}


# Host receivers (format 3, H lines): calls in another file (src/our/, so the sub/ summary counts stay), receivers of our
# own classes named by a linker map kept with the run.
OURS_SRC = """#include "game/vtable.h"
void Mine(void *a, void *b, void *c, void *d, void *e)
{
    RawSlot<3>(a);
    RawSlot<8>(b);
    RawSlot<6>(c);
    As<ifaces::cIShape>(d)->Sides();
    RawSlot<5>(e);
}
"""
O_A, O_B, O_C, O_D, O_E = 4, 5, 6, 7, 8
STAMP = 0x6b023c04
# offsets from the host base (map address - preferred base 0x400000)
H_SQUARE, H_STONE_SHAPE, H_ONLY, H_LONELY, H_TEMPLATE, H_NOSYM = 0x1000, 0x1010, 0x1020, 0x1030, 0x1040, 0x1234
MAP_SYMBOLS = [
    (H_SQUARE, "??_7cSquare@@6B@"),                          # our cSquare (a database class): its own vtable
    (H_STONE_SHAPE, "??_7cStone@@6BcIShape@@@"),             # our cStone's vtable for its base cIShape (offset 8)
    (H_ONLY, "??_7cOurOnly@nOurs@@6BcIShape@@@"),            # a class only we have, for its base cIShape
    (H_LONELY, "??_7cOurLonely@@6B@"),                       # a class only we have, no base: no fact fits
    (H_TEMPLATE, "??_7?$cT@H@nOurs@@6BcIShape@@@"),          # a template's: shown mangled
    (0x1050, "??_7cBox@nOurs@@6BcIBox@1@@"),                 # a back reference to nOurs
    (0x1060, "??_7cMyLamp@@6BcILamp@@@"),                   # ours for cILamp, whose facts name the class cLamp
]


def ours_tree(root):
    (root / "src" / "our").mkdir(parents=True, exist_ok=True)
    (root / "src" / "our" / "Ours.cpp").write_text(OURS_SRC, encoding="utf-8", newline="\n")


def ours_col(line, needle):
    return OURS_SRC.split("\n")[line - 1].index(needle) + 1


def map_text(stamp=STAMP, functions=True):
    lines = [" ts2host", "", f" Timestamp is {stamp:08x} (Sun Nov 22 00:49:08 2026)", "",
             " Preferred load address is 00400000", "",
             "  Address         Publics by Value              Rva+Base       Lib:Object", ""]
    if functions:
        lines.append(" 0001:00000010       ?Run@@YAXPAX0000@Z         00401010 f   ts2core:Calls.obj")
    for off, sym in MAP_SYMBOLS:
        lines.append(f" 0002:{off:08x}       {sym}     {0x400000 + off:08x}     Ours.obj")
    return "\n".join(lines) + "\n"


def host_run(root, name, records, stamp=STAMP, map_stamp=STAMP, with_map=True):
    lines = [f"# ts2slottrace 3 tuples {len(records):10} foreign {5:10} dropped {0:10} table 524288 max 262144 "
             f"host {stamp:08x}", r"F 3 C:\build\..\src\our\Ours.cpp"]
    lines += [f"{kind} 3 {line} {c} {slot} {off:x}" for kind, line, c, slot, off in records]
    p = root / f"{name}.txt"
    p.write_text("\n".join(lines) + "\n", encoding="utf-8")
    if with_map:
        (root / f"{name}.map").write_text(map_text(map_stamp, functions=name != "hostA"), encoding="latin-1")
    return str(p)


def host_tests(root, db):
    # the map's symbol forms
    check(slotrecv.vtable_symbol("??_7cSquare@@6B@") == ("cSquare", None), "map symbol: a class's own vtable")
    check(slotrecv.vtable_symbol("??_7cStone@@6BcIShape@@@") == ("cStone", "cIShape"), "map symbol: the vtable for a base")
    check(slotrecv.vtable_symbol("??_7cSGResource@nGZSceneGraph@@6BcISGResource@1@@") ==
          ("nGZSceneGraph::cSGResource", "nGZSceneGraph::cISGResource"), "map symbol: namespaces and a back reference")
    check(slotrecv.vtable_symbol("??_7exception@std@@6B@") == ("std::exception", None), "map symbol: a namespace")
    t = slotrecv.vtable_symbol("??_7?$cT@H@nOurs@@6BcIShape@@@")
    check(t is not None and t[0].startswith("?$cT@") and t[1] == "cIShape", "map symbol: a template class kept mangled")
    check(slotrecv.vtable_symbol("?Run@@YAXPAX0000@Z") is None, "map symbol: not a vtable")
    mp = slotrecv.HostMap(map_text())
    check(mp.stamp == STAMP and mp.base == 0x400000 and set(mp.vtables) == {o for o, _ in MAP_SYMBOLS},
          "map: stamp, base, every vtable symbol at its offset (function symbols left out)")

    ours_tree(root)
    recs = [
        ("H", O_A, ours_col(O_A, "a)"), 3, H_SQUARE),       # ours cSquare: resolved like the database's cSquare
        ("H", O_A, ours_col(O_A, "a)"), 3, H_ONLY),         # and a class only we have, for its base cIShape
        ("H", O_B, ours_col(O_B, "b)"), 8, H_STONE_SHAPE),  # cStone's vtable for cIShape: face 8
        ("H", O_C, ours_col(O_C, "c)"), 6, H_LONELY),       # no fact: the scout queue names our class
        ("H", O_D, ours_col(O_D, "d)"), -1, H_STONE_SHAPE),  # a view of ours that fits
        ("H", O_E, ours_col(O_E, "e)"), 5, 0x1060),         # the interface's own vtable: cILamp::Glow fits
        ("H", O_C, ours_col(O_C, "c)"), 6, 0x1060),         # and at a slot with no fact: queued by our name
        ("H", O_C, ours_col(O_C, "c)"), 6, H_NOSYM),        # an offset at no vtable symbol: counted
        ("C", O_B, ours_col(O_B, "b)"), 8, 0x608),          # an image cStone at the same call
    ]
    a = host_run(root, "hostA", recs)
    b = host_run(root, "hostB", recs[:2], with_map=False)       # no map kept: refused
    c = host_run(root, "hostC", recs[:2], map_stamp=STAMP + 1)  # another build's map: refused
    old = run_file(root, "old2", [(L_ONE, col(L_ONE, "(one)") + 1, 3, 0x200)])  # a version 2 run beside them
    sites, findings, counts = slotrecv.resolve([a, b, c, old], db, root=root)
    p = {(s["file"], s["line"], s["slot"]): s for s in sites}
    ca = counts["hostA"]
    check(ca.get("host") == 8 and ca.get("host_named") == 7 and ca.get("host_nosym") == 1 and ca.get("host_refused") == 0,
          f"host records: named through the map, one at no symbol ({ca})")
    check(counts["hostB"].get("host_refused") == 2 and "no map" in counts["hostB"].get("host_why", ""),
          "a run without its map: host records refused, and why")
    check(counts["hostC"].get("host_refused") == 2 and "another build" in counts["hostC"].get("host_why", ""),
          "a run with another build's map: refused")
    check("host" not in counts["old2"] and counts["old2"]["tuples"] == 9, "a version 2 run: read as before")

    s = p.get(("src/our/Ours.cpp", O_A, 3))
    check(s and s["state"] == "resolved" and s["iface"] == "cIShape" and s["method"] == "Sides",
          "ours: our database-named class and our own class for a base resolve to the interface")
    check(s and s["runs"] == ["hostA"] and s["ours"] == {"cIShape": ["nOurs::cOurOnly{for cIShape}"],
                                                         "cSquare": ["cSquare"]},
          f"ours: marked with our class names, from the run with its map only ({s and s['ours']})")
    s = p.get(("src/our/Ours.cpp", O_B, 8))
    check(s and s["state"] == "resolved" and s["method"] == "Edges" and s["classes"] == ["cStone@8"] and
          s["ours"] == {"cStone@8": ["cStone{for cIShape}"]},
          "ours: the vtable for a base checked at that base's offset (merged with the image's class there)")
    s = p.get(("src/our/Ours.cpp", O_C, 6))
    check(s and s["state"] == "no fact", "ours: a class with no fact")
    v = p.get(("src/our/Ours.cpp", O_D, -1))
    check(v and v["fits"] is True, "ours: a view that fits")

    buf = io.StringIO()
    with redirect_stdout(buf):
        slotrecv.summary(sites, 10, root=root)
    check("ours cOurLonely: slots 6" in buf.getvalue() and "ours cMyLamp{for cILamp}: slots 6" in buf.getvalue(),
          "summary: the scout queue names our class (and the base its vtable was for)")
    s = p.get(("src/our/Ours.cpp", O_E, 5))
    check(s and s["state"] == "resolved" and s["iface"] == "cILamp" and s["method"] == "Glow",
          "ours: a vtable for an interface whose facts name an implementing class: the interface's slot")
    out = root / "recv-host.jsonl"
    buf = io.StringIO()
    with redirect_stdout(buf):
        slotrecv.main(["receivers", a, b, c, "--out", str(out), "--db", str(db), "--root", str(root)])
    text = buf.getvalue()
    check("run hostB" in text and "REFUSED: no map" in text and "run hostC" in text and "another build" in text,
          "receivers: runs with refused host records are named")
    rows = [json.loads(line) for line in out.read_text(encoding="utf-8").splitlines()]
    r = next((r for r in rows if (r["line"], r["slot"]) == (O_A, 3)), None)
    check(r and r["iface"] == "cIShape" and r["ours"]["cSquare"] == ["cSquare"], "receivers --out: ours on a row")


def brief_tests(root):
    """brief: rows of an older tree carried to today's file: moved lines kept, changed and named ones gone."""
    rel = "src/sub/Calls.cpp"
    old = "void A(void *p)\n{\n    RawSlot<3>(p);\n    RawSlot<4>(p, 1u);\n    RawSlot<5>(p);\n}\n"
    new = ("// a line added above\nvoid A(void *p)\n{\n    RawSlot<3>(p);\n    RawSlot<4>(p, 2u);\n"
           "    As<ifaces::cIShape>(p)->Area();\n}\n")
    path = root / rel
    keep = path.read_text(encoding="utf-8")
    path.write_text(new, encoding="utf-8", newline="\n")
    try:
        row = {"file": rel, "col": 5, "iface": "cIShape", "classes": ["cSquare"], "runs": ["r"]}
        rows = [row | {"line": 3, "slot": 3, "method": "Sides"}, row | {"line": 4, "slot": 4, "method": "Grow"},
                row | {"line": 5, "slot": 5, "method": "Area"}, {"file": rel, "line": 6, "col": 5, "slot": -1}]
        files = slotrecv.brief(rows, root, since="c0", read_old=lambda r, c, f: old if f == rel else None)
        f = files[0] if files else {}
        calls = f.get("calls", [])
        check(len(files) == 1 and [c["line"] for c in calls] == [4] and calls[0]["method"] == "Sides",
              "brief: an unchanged line moves with the file")
        check(f.get("gone") == 2, "brief: a changed line and a call named since are gone")
        check(calls and calls[0]["form"] == "RawSlot" and calls[0]["runs"] == 1, "brief: today's form and run count")
        none = slotrecv.brief(rows, root, since="c0", only={"src/other"}, read_old=lambda r, c, f: old)
        check(none == [], "brief: only the files asked for")
        # brief --json: stdout is the document alone (tools/slotsweep.py --receivers reads it), the note on stderr
        recv = root / "brief-rows.jsonl"
        recv.write_text(json.dumps(rows[0] | {"commit": "c" * 40}) + "\n", encoding="utf-8")
        real, out, err = slotrecv.brief, io.StringIO(), io.StringIO()
        slotrecv.brief = lambda rows, root, since, only: files
        try:
            with redirect_stdout(out), redirect_stderr(err):
                slotrecv.cmd_brief(SimpleNamespace(receivers=str(recv), since=None, root=str(root), files=[],
                                                   json=True))
        finally:
            slotrecv.brief = real
        try:
            doc = json.loads(out.getvalue())
        except ValueError:
            doc = None
        check(doc == files and "rows taken at" in err.getvalue(), "brief --json: stdout holds only the JSON")
    finally:
        path.write_text(keep, encoding="utf-8", newline="\n")


def commit_tests(root):
    # lane 261201b: tools/game.ps1 heads the kept map with the build's source commit, so brief needs no --since
    sha, other = "a" * 40, "b" * 40
    check(slotrecv.map_commit(f"Source commit is {sha}\n ts2\n") == (sha, False), "map commit: a clean build")
    check(slotrecv.map_commit(f"Source commit is {sha} dirty\n") == (sha, True), "map commit: a dirty build")
    check(slotrecv.map_commit(" ts2\n") == (None, False), "map commit: an older map has none")
    runs = []
    for name, head in (("cmA", f"Source commit is {sha}\n"), ("cmB", f"Source commit is {sha}\n"),
                       ("cmC", f"Source commit is {other}\n"), ("cmD", f"Source commit is {sha} dirty\n"),
                       ("cmE", "")):
        (root / f"{name}.txt").write_text("# ts2slottrace\n", encoding="utf-8")
        (root / f"{name}.map").write_text(head + " ts2\n", encoding="latin-1")
        runs.append(str(root / f"{name}.txt"))
    (root / "cmF.txt").write_text("# ts2slottrace\n", encoding="utf-8")
    a, b, c, d, e = runs
    check(slotrecv.runs_commit([a, b]) == (sha, None), "runs commit: two runs of one clean build")
    got = slotrecv.runs_commit([a, c])
    check(got[0] is None and "different commits" in got[1], "runs commit: two commits refuse")
    got = slotrecv.runs_commit([a, d])
    check(got[0] is None and "uncommitted" in got[1], "runs commit: a dirty build refuses")
    got = slotrecv.runs_commit([a, e])
    check(got[0] is None and "names no source commit" in got[1], "runs commit: an older map refuses")
    got = slotrecv.runs_commit([a, str(root / "cmF.txt")])
    check(got[0] is None and "has no map" in got[1], "runs commit: a run with no map refuses")
    check(slotrecv.rows_commit([{"commit": sha}, {"commit": sha}]) == sha, "rows commit: one commit")
    check(slotrecv.rows_commit([{"commit": sha}, {}]) is None, "rows commit: a row without one gives none")


def main():
    root = tree()
    try:
        db = root / "db"
        a = run_file(root, "runA", [
            (L_ONE, col(L_ONE, "(one)") + 1, 3, 0x200),          # one class
            (L_MANY, col(L_MANY, "many"), 4, 0x200),             # two classes sharing cIShape
            (L_APART, col(L_APART, "apart"), 5, 0x400),          # cLamp and cRock: no shared interface
            (L_APART, col(L_APART, "apart"), 5, 0x500),
            (L_BARE, col(L_BARE, "bare"), 6, 0x200),             # no fact at slot 6
            (L_TWICE, col(L_TWICE, "twice"), 3, 0x300),          # two calls on one line
            (L_TWICE, col(L_TWICE, "twice", 1), 4, 0x300),
            (L_NEST, col(L_NEST, "one"), 8, 0x608),              # inner call, through a base at offset 8
            (L_NEST, col(L_NEST, "Helper"), 7, 0x600),           # outer call
            (L_VIEW, col(L_VIEW, "many"), -1, 0x200),            # a view that fits
            (L_VIEW, col(L_VIEW, "many"), -1, 0x400),            # and a class it does not fit
            (L_MULTI, col(L_MULTI + 1, "many"), 4, 0x300),       # object on the next line: that line's column
            (L_ONE, col(L_ONE, "VirtualCall"), 9, 0x200),        # slot the source does not read here
            (2, 1, 3, 0x200),                                    # no slot call at all
            (L_HEX, col(L_HEX, "hex"), 3, 0x800),                # cIShape and cITile both cover it
        ])
        b = run_file(root, "runB", [
            (L_MANY, col(L_MANY, "many"), 4, 0x300),
            (L_ONE, col(L_ONE, "(one)") + 1, 3, 0x200),          # same place, same class, another run
        ], dropped=4)
        sites, findings, counts = slotrecv.resolve([a, b], db, root=root)
        p = by_place(sites)
        why = [f["why"] for f in findings]

        check(counts["runA"] == {"tuples": 9, "foreign": 2, "dropped": 0}, "the run's last counts are read")
        check(not any(s["file"] != "src/sub/Calls.cpp" for s in sites), "records outside src/ are left out")

        s = p.get((L_ONE, 3))
        check(s and s["state"] == "resolved" and s["iface"] == "cIShape" and s["method"] == "Sides",
              "one class: resolved to its base's interface")
        check(s and s["col"] == col(L_ONE, "VirtualCall") and s["runs"] == ["runA", "runB"] and s["classes"] == ["cSquare"],
              "one class: the call's own column, both runs, one class")

        s = p.get((L_MANY, 4))
        check(s and s["state"] == "resolved" and s["iface"] == "cIShape" and s["classes"] == ["cCircle", "cSquare"],
              "several classes sharing an interface: resolved")

        s = p.get((L_HEX, 3))
        check(s and s["state"] == "resolved" and s["iface"] == "cIShape" and s["method"] == "Sides",
              "two interfaces cover the call: the base one (the derived one is not a base of the other)")

        s = p.get((L_APART, 5))
        check(s and s["state"] == "no shared interface" and s["iface"] is None, "no shared interface: not resolved")
        check(any("share no interface" in w and "cLamp: cILamp" in w and "cRock: cIRock" in w for w in why),
              "no shared interface: a finding naming each class's interfaces")

        s = p.get((L_BARE, 6))
        check(s and s["state"] == "no fact", "no fact: its own state")

        s3, s4 = p.get((L_TWICE, 3)), p.get((L_TWICE, 4))
        check(s3 and s4 and s3["col"] == col(L_TWICE, "RawSlot") and s4["col"] == col(L_TWICE, "RawSlot", 1),
              "the same line twice: two calls, each at its own column")
        check(s3 and s4 and s3["method"] == "Sides" and s4["method"] == "Scale", "the same line twice: each its slot")

        s7, s8 = p.get((L_NEST, 7)), p.get((L_NEST, 8))
        check(s8 and s8["iface"] == "cIShape" and s8["col"] == col(L_NEST, "RawSlot", 1),
              "nested calls: the inner one (a base at offset 8 matches the face)")
        check(s7 and s7["iface"] == "cIRock" and s7["method"] == "Crack" and s7["col"] == col(L_NEST, "RawSlot"),
              "nested calls: the outer one")

        v = p.get((L_VIEW, -1))
        check(v and v["view"] == "cIShape" and v["fits"] is False and v["col"] == col(L_VIEW, "As"),
              "a view: its interface and column")
        check(any("As<cIShape>" in w and "cLamp" in w and "cSquare" not in w.split(":")[-1] for w in why),
              "a view seeing a class it does not fit: a finding naming that class only")

        s = p.get((L_MULTI, 4))
        check(s and s["iface"] == "cIShape" and s["col"] == col(L_MULTI, "VirtualCall"),
              "a call over two lines: the call's line with the object's column")

        check(any("reads slot 3, the run called slot 9" in w for w in why), "a slot the source reads otherwise: finding")
        check(any("no slot call" in w for w in why), "a place with no slot call: finding")

        out = root / "recv.jsonl"
        buf = io.StringIO()
        with redirect_stdout(buf):
            slotrecv.main(["receivers", a, b, "--out", str(out), "--db", str(db), "--root", str(root)])
        check("runB: 9 tuples, 2 foreign, 4 dropped (TRUNCATED" in buf.getvalue() and "run runA" not in buf.getvalue(),
              "receivers: a truncated run is named")
        rows = [json.loads(line) for line in out.read_text(encoding="utf-8").splitlines()]
        keys = {(r["line"], r["slot"]) for r in rows}
        check((L_ONE, 3) in keys and (L_MANY, 4) in keys and (L_APART, 5) not in keys and (L_BARE, 6) not in keys,
              "receivers --out: resolved calls only")
        check(any(r["slot"] == -1 and r["view"] == "cIShape" and r["fits"] is False for r in rows),
              "receivers --out: views with their fit")
        r = next(r for r in rows if (r["line"], r["slot"]) == (L_ONE, 3))
        check(r["file"] == "src/sub/Calls.cpp" and r["iface"] == "cIShape" and r["method"] == "Sides" and
              r["col"] == col(L_ONE, "VirtualCall"), "receivers --out: a row's fields")

        buf = io.StringIO()
        with redirect_stdout(buf):
            slotrecv.summary(sites, 10, root=root)
        text = buf.getvalue()
        line = next((ln for ln in text.splitlines() if ln.startswith("sub ")), "")
        check(line.split()[1:] == ["10", "10", "8"], f"summary: in src, seen, resolved ({line!r})")
        check("cSquare: slots 6" in text, "summary: the scout queue names the class with no fact")

        host_tests(root, db)
        brief_tests(root)
        commit_tests(root)
    finally:
        shutil.rmtree(root, ignore_errors=True)
    print(f"{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
