#!/usr/bin/env python3
"""Tests for tools/recvfacts.py (slot trace queue -> proposed method facts). Run:

  tools/py -I tools/tests/test_recvfacts.py

Synthetic classes (cBase <- cMid <- cLeaf, all at face 0), facts and fake body verdicts: placement on the introducing
base, an existing spanning interface, hand-written interfaces skipped, recorded facts never overwritten (a confirmed one
not even with --redo), return/argument types, names, the queue and the facts file.
"""
import sys
from pathlib import Path
from types import SimpleNamespace

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import recvfacts  # noqa: E402
import retwidth  # noqa: E402

failures = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        failures.append(what)


def vt(n, offset=0):
    return {"offset": offset, "entries": [f"0x{0x1000 + i:x}" for i in range(n)]}


CLASSES = [
    {"name": "cBase", "bases": [], "base_offsets": [], "vftables": [vt(5)]},
    {"name": "cMid", "bases": ["cBase"], "base_offsets": [0], "vftables": [vt(8)]},
    {"name": "cLeaf", "bases": ["cMid", "cBase"], "base_offsets": [0, 0], "vftables": [vt(10)]},
    {"name": "cOther", "bases": [], "base_offsets": [], "vftables": [vt(3)]},
]


def fact(iface, cls, slot, name, ret="u32", tentative=False, lane="old", source="by hand"):
    return {"iface": iface, "class": cls, "vtable": 0, "slot": slot, "name": name, "ret": ret, "params": [],
            "tentative": tentative, "lane": lane, "source": source}


def world(facts=(), hand=None, **kw):
    return recvfacts.World(CLASSES, list(facts), hand or {}, **kw)


def test_place():
    w = world()
    p = w.place("cLeaf", 0, 2)
    check(p.get("iface") == "cBase" and p["new"] and p["class"] == "cBase",
          f"a slot of the shortest base goes on that base, not the derived class ({p})")
    p = w.place("cLeaf", 0, 6)
    check(p.get("iface") == "cMid" and "extends" not in p, f"slot 6 is introduced by cMid ({p})")
    p = w.place("cLeaf", 0, 9)
    check(p.get("iface") == "cLeaf", f"slot 9 only cLeaf holds ({p})")
    p = w.place("cLeaf", 0, 12)
    check("skip" in p, "a slot past every table is skipped")

    w = world([fact("cBase", "cBase", 1, "Known")])
    p = w.place("cLeaf", 0, 6)
    check(p.get("iface") == "cMid" and p.get("extends") == "cBase",
          f"a new interface extends the base interface with facts ({p})")
    p = w.place("cMid", 0, 3)
    check(p.get("iface") == "cBase" and not p["new"], f"a base slot lands on the existing base interface ({p})")

    w = world([fact("cITSMid", "cMid", 5, "Known")])
    p = w.place("cLeaf", 0, 6)
    check(p.get("iface") == "cITSMid" and not p["new"] and p["class"] == "cMid",
          f"an existing interface anchored on a base that spans the slot wins ({p})")
    p = w.place("cOther", 0, 1)
    check(p.get("iface") == "cOther", f"an interface of an unrelated table does not cover the slot ({p})")

    w = world(hand={"cBase": "src/x/cBase.h"})
    p = w.place("cLeaf", 0, 2)
    check("skip" in p and p.get("hand") == "cBase", f"an interface declared by hand is skipped ({p})")
    check("iface" in w.place("cLeaf", 0, 6), "a slot past the hand-written one still goes on cMid")

    w = world(ns_idents={"cMid"})
    check("skip" in w.place("cLeaf", 0, 6), "a new interface name used under `using namespace ifaces` is skipped")
    w = world([fact("cX", "cOther", 0, "Get", ret="cMid*")])
    check("skip" in w.place("cLeaf", 0, 6), "a new interface would retype another fact's pointer: skipped")


class FakeImg:
    def instructions(self, rva):
        raise ValueError("no code")


def fake_mv(verdict="full", rng=None, pops=8):
    return {"bodies": [{"verdict": verdict, "range": rng, "pops": pops, "rva": "0x1006", "classes": ["cLeaf"]}],
            "callers": []}


def run_propose(w, slot, mv, **kw):
    queue = {"cLeaf": {"sites": 1, "slots": {str(slot): 3}, "faces": [["cLeaf", 0]], "files": 1}}
    old = retwidth.method_verdict
    retwidth.method_verdict = lambda image, name, s: mv
    try:
        return recvfacts.propose(w, SimpleNamespace(img=FakeImg()), queue, **kw)
    finally:
        retwidth.method_verdict = old


def test_propose():
    new, extends, rows = run_propose(world(), 6, fake_mv())
    f = new.get("cMid", {}).get(6)
    check(f is not None and f["ret"] == "u32" and [p["type"] for p in f["params"]] == ["u32", "u32"]
          and f["tentative"] and f["name"] == "vf6_cMid", f"ret 8 is two dword parameters, a full eax u32 ({f})")

    # confirmed, though this lane's recvfacts made it: never proposed again
    confirmed = world([fact("cMid", "cMid", 6, "Keep", lane="L", source="recvfacts: x")])
    for redo in (False, True):
        new, _, rows = run_propose(confirmed, 6, fake_mv(), lane="L", redo=redo)
        item = rows[0]["slots"][0]
        check(not new.get("cMid") and "confirmed" in item.get("skip", ""),
              f"a confirmed fact is never overwritten (redo={redo}: {item})")
    ours = world([fact("cMid", "cMid", 6, "vf6_cMid", tentative=True, lane="L", source="recvfacts: x")])
    new, _, _ = run_propose(ours, 6, fake_mv(), lane="L")
    check(not new.get("cMid"), "this lane's own tentative fact is kept without --redo")
    new, _, _ = run_propose(ours, 6, fake_mv(), lane="L", redo=True)
    check(6 in new.get("cMid", {}), "--redo proposes this lane's own tentative fact again")
    other = world([fact("cMid", "cMid", 6, "Theirs", tentative=True, lane="M", source="recvfacts: x")])
    new, _, _ = run_propose(other, 6, fake_mv(), lane="L", redo=True)
    check(not new.get("cMid"), "--redo leaves another lane's tentative fact alone")

    new, _, rows = run_propose(world(), 6, fake_mv(pops=6))
    check(not new.get("cMid") and "ret N" in rows[0]["slots"][0].get("skip", ""), "ret 6 (not whole words) is skipped")
    new, _, rows = run_propose(world(), 6, fake_mv(verdict="undecided"))
    check(not new.get("cMid"), "an undecided return is skipped")


def test_ret_type():
    def mv(*vs, callers=()):
        return {"bodies": [{"verdict": v, "range": r} for v, r in vs], "callers": list(callers)}
    check(recvfacts.ret_type(mv(("void", None), ("void", None)))[0] == "void", "no body sets eax: void")
    check(recvfacts.ret_type(mv(("full", None)))[0] == "u32", "full eax: u32")
    check(recvfacts.ret_type(mv(("low", "0/1")))[0] == "bool", "al 0/1: bool")
    check(recvfacts.ret_type(mv(("low", "byte")))[0] == "u8", "al wider than 0/1: u8")
    check(recvfacts.ret_type(mv(("x87", "f32")))[0] == "f32", "st0 loaded as f32: f32")
    check(recvfacts.ret_type(mv(("x87", "st0"), callers=[{"x87": "f64"}]))[0] == "f64", "st0 stored as f64: f64")
    check(recvfacts.ret_type(mv(("x87", "st0")))[0] is None, "st0 of unknown width: skipped")
    ret, note = recvfacts.ret_type(mv(("full", None), ("void", None)))
    check(ret == "u32" and "stub" in note, "a stub that leaves eax unset does not change the others' u32 (noted)")
    check(recvfacts.ret_type(mv(("full", None), ("low", "0/1")))[0] is None, "full and al bodies (mixed): skipped")
    check(recvfacts.ret_type(mv(("noreturn", None)))[0] is None, "only noreturn bodies: skipped")


def ins_map(lines):
    out, pc = {}, 0x100
    for m, op in lines:
        out[pc] = SimpleNamespace(mnemonic=m, op_str=op, size=3)
        pc += 3
    return out


def test_arg_floats():
    ins = ins_map([("fld", "dword ptr [esp + 8]"), ("ret", "8")])
    check(recvfacts.arg_floats(ins, 0x100, 2) == {1: "f32"}, "fld [esp+8] at entry reads the second word as f32")
    ins = ins_map([("push", "ebp"), ("mov", "ebp, esp"), ("fld", "qword ptr [ebp + 0xc]"), ("ret", "0xc")])
    check(recvfacts.arg_floats(ins, 0x100, 3) == {1: "f64"}, "an ebp frame: qword [ebp+0xc] is a double at word 1")
    ins = ins_map([("push", "esi"), ("movss", "xmm0, dword ptr [esp + 8]"), ("ret", "4")])
    check(recvfacts.arg_floats(ins, 0x100, 1) == {0: "f32"}, "after a push, [esp+8] is word 0")
    ins = ins_map([("mov", "eax, dword ptr [esp + 4]"), ("call", "0x200"), ("fld", "dword ptr [esp + 4]")])
    check(recvfacts.arg_floats(ins, 0x100, 1) == {}, "nothing after the first call; an integer read is not a float")


def test_pick_name():
    w = world(names={0x1006: "cLeaf::DoThing"}, iface_slots={"cMid": ["a", "b", "c", "d", "e", "f", "Listed"]})
    place = {"intro": "cMid", "class": "cMid", "vtable": 0}
    check(recvfacts.pick_name(w, "cMid", 6, place, [("cLeaf", 0x1006)], set()) == ("DoThing", "db name"),
          "a unanimous db name of an implementation")
    check(recvfacts.pick_name(w, "cMid", 6, place, [("cLeaf", 0x1006)], {"DoThing"})[0] == "Listed",
          "a taken db name falls to the interface slot list")
    w = world(names={0x1006: "cLeaf::vf6", 0x1007: "cOther::Elsewhere"})
    check(recvfacts.pick_name(w, "cMid", 6, place, [("cLeaf", 0x1006), ("cMid", 0x1007)], set())
          == ("vf6_cMid", "no name known"), "placeholders and other classes' names give the vf placeholder")
    w = world(names={0x1006: "cLeaf::One", 0x1007: "cMid::Two"})
    name, how = recvfacts.pick_name(w, "cMid", 6, place, [("cLeaf", 0x1006), ("cMid", 0x1007)], set())
    check(name == "vf6_cMid" and "differ" in how, "differing db names give the placeholder")


def test_queue_and_file():
    sites = [
        {"state": "no fact", "classes": ["cLeaf", "cMid@4"], "ours": {}, "slot": 6, "file": "src/a.cpp", "line": 3,
         "col": 5},
        {"state": "no fact", "classes": [".?AVanon@?A0x1@@"], "ours": {}, "slot": 2, "file": "src/b.cpp", "line": 9,
         "col": 1},
        {"state": "no fact", "classes": ["cLeaf"], "ours": {"cLeaf": ["cLeafOurs"]}, "slot": 7, "file": "src/c.cpp",
         "line": 1, "col": 1},
        {"state": "named", "classes": ["cLeaf"], "ours": {}, "slot": 1, "file": "src/a.cpp", "line": 4, "col": 1},
        {"state": "no fact", "view": True, "classes": ["cLeaf"], "ours": {}, "slot": 1, "file": "src/a.cpp", "line": 5,
         "col": 1},
    ]
    q = recvfacts.queue_from_sites(sites)
    check(set(q) == {"cLeaf", "cMid@4", ".?AVanon@?A0x1@@", "ours cLeafOurs"}, f"queue keys ({sorted(q)})")
    check(q["cMid@4"]["faces"] == [["cMid", 4]], "a face after the last @ is split off")
    check(q[".?AVanon@?A0x1@@"]["faces"] == [[".?AVanon@?A0x1@@", 0]], "a mangled name's own @ is not a face")
    check(q["cLeaf"]["slots"] == {"6": 1} and q["cLeaf"]["where"] == {"6": [["src/a.cpp", 3, 5]]},
          "named sites and views are left out; where keeps file, line and column")
    out = recvfacts.facts_file({"cMid": {7: {"slot": 7}, 6: {"slot": 6}}}, [{"iface": "cMid", "extends": "cBase"}],
                               "G")
    check(out == {"methods": {"G": [{"iface": "cMid", "extends": "cBase"}, {"slot": 6}, {"slot": 7}]}},
          "the facts file: one group, extends lines first, slots in order")


def test_src_results(tmp):
    src = tmp / "src" / "x"
    src.mkdir(parents=True)
    (src / "a.cpp").write_text("void f(void *p)\n{\n    void *r = RawSlot<6, void *>(p, 1, 2);\n"
                               "    uint32_t n = RawSlot<7, uint32_t>(p);\n}\n", encoding="utf-8", newline="\n")
    got = recvfacts.src_results(tmp, [["src/x/a.cpp", 3, 15], ["src/x/a.cpp", 4, 18], ["src/x/gone.cpp", 1, 1]])
    check(len(got) == 3 and got[0] and got[0].replace(" ", "") == "void*" and got[1] == "uint32_t" and got[2] is None,
          f"src_results reads each call's declared result ({got})")


def main():
    import tempfile
    test_place()
    test_propose()
    test_ret_type()
    test_arg_floats()
    test_pick_name()
    test_queue_and_file()
    with tempfile.TemporaryDirectory() as d:
        test_src_results(Path(d))
    print(f"{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
