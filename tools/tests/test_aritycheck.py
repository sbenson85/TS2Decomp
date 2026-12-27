#!/usr/bin/env python3
"""Tests for tools/aritycheck.py (our slot calls and method facts against the `ret N` of the image's callee). Run:

  tools/py -I tools/tests/test_aritycheck.py

A synthetic image (aritycheck.MemoryImage: code bytes and two vtables), a synthetic tree src/sub/Calls.cpp, db/classes
and db/methods, and trace files naming places in Calls.cpp with the vtables' rvas.
"""
import json
import shutil
import struct
import sys
import tempfile
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import aritycheck as AC  # noqa: E402

failures = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        failures.append(what)


BASE = 0x400000


def jmp(src, dst):
    return b"\xe9" + struct.pack("<i", dst - (src + 5))


# ---- the image's functions (rva: bytes)
F_RET8, THUNK, ADJUST, MIXED, TAILDIRECT, SELFTAIL, FIELDTAIL, GETTER, CDECL, LOCALS, FRAME, RET12, RET4, RET0, RET6 = (
    0x1000, 0x1010, 0x1020, 0x1030, 0x1040, 0x1050, 0x1060, 0x1070, 0x1080, 0x1090, 0x10a0, 0x10b0, 0x10c0, 0x10d0,
    0x10e0)
CODE = {
    F_RET8: b"\x8b\x44\x24\x04" + b"\xc2\x08\x00",                 # mov eax, [esp+4]; ret 8
    THUNK: jmp(THUNK, F_RET8),                                    # jmp F_RET8
    ADJUST: b"\x83\xe9\x04" + jmp(ADJUST + 3, F_RET8),            # sub ecx, 4; jmp F_RET8
    MIXED: b"\x85\xc9\x74\x03\xc2\x04\x00\xc2\x08\x00",           # test ecx, ecx; je +3; ret 4; ret 8
    TAILDIRECT: b"\x31\xc0" + jmp(TAILDIRECT + 2, F_RET8),        # xor eax, eax; jmp F_RET8
    SELFTAIL: b"\x8b\x01\xff\x60\x34",                            # mov eax, [ecx]; jmp [eax+0x34] (this's slot 13)
    FIELDTAIL: b"\x8b\x49\x08\x8b\x01\xff\x60\x08",               # mov ecx, [ecx+8]; mov eax, [ecx]; jmp [eax+8]
    GETTER: b"\x8b\x41\x04\xc3",                                  # mov eax, [ecx+4]; ret
    CDECL: b"\x8b\x44\x24\x04\xc3",                               # mov eax, [esp+4]; ret (reads an argument)
    LOCALS: b"\x56\x8b\x04\x24\x5e\xc3",                          # push esi; mov eax, [esp]; pop esi; ret
    FRAME: b"\x55\x8b\xec\x8b\x45\x08\x5d\xc3",                   # push ebp; mov ebp, esp; mov eax, [ebp+8]; ...; ret
    RET12: b"\xc2\x0c\x00",                                       # ret 0xc
    RET4: b"\xc2\x04\x00",                                        # ret 4
    RET0: b"\xc3",                                                # ret
    RET6: b"\xc2\x06\x00",                                        # ret 6
}
# slot -> function of Klass's vtable (0x2000); Derived's (0x2100) differs at slot 9 (ret 4)
KLASS = [F_RET8, THUNK, ADJUST, MIXED, TAILDIRECT, SELFTAIL, FIELDTAIL, GETTER, CDECL, F_RET8, RET12, RET12, F_RET8,
         RET0, RET4, LOCALS, FRAME]
DERIVED = list(KLASS)
DERIVED[9] = RET4
VT_K, VT_D = 0x2000, 0x2100


def image():
    code = bytearray(b"\xcc" * 0x100)
    for rva, b in CODE.items():
        code[rva - 0x1000:rva - 0x1000 + len(b)] = b
    data = bytearray(0x200)
    for k, f in enumerate(KLASS):
        struct.pack_into("<I", data, 4 * k, BASE + f)
    for k, f in enumerate(DERIVED):
        struct.pack_into("<I", data, 0x100 + 4 * k, BASE + f)
    return AC.MemoryImage({0x1000: bytes(code), 0x2000: bytes(data)}, BASE, code={0x1000})


SOURCE = """#include "game/vtable.h"
struct Big { uint32_t a; uint32_t b; uint32_t c; };
template <int kSlot, typename R = uint32_t, typename... A> R Call(SlotObject object, A... args)
{
    return VirtualCall<R(__thiscall *)(void *, A...), kSlot>(object, args...);
}
template <int S, int T> uint32_t Twice(void *o, uint32_t a) { return RawSlot<S>(o, a) + RawSlot<T>(o); }
constexpr int kSeven = 7;
template <int S> void Fixed(void *o) { RawSlot<S>(o, 1u); RawSlot<kSeven>(o); }
template <class... A> void Forward(void *o, A... args) { RawSlot<0>(o, args...); }
void Run(void *o, uint64_t wide, void *t)
{
    RawSlot<0>(o, 1u, 2u);
    RawSlot<0>(o, 1u);
    RawSlot<1>(o, 1u, 2u);
    RawSlot<2>(o, 1u);
    RawSlot<3>(o, 1u);
    RawSlot<4>(o, 1u, 2u);
    RawSlot<5>(o, 1u);
    RawSlot<6>(o);
    RawSlot<7>(o);
    RawSlot<8>(o, 1u);
    RawSlot<9>(o, wide);
    RawSlot<10, Big>(o, 1u, 2u);
    RawSlot<11>(o, Mystery(), 1u);
    RawSlot<12, Opaque>(o, 1u);
    Call<0>(o, 9u);
    Twice<0, 7>(o, 1u);
    RawSlot<15>(o);
    RawSlot<16>(o);
    VirtualCall<void(__cdecl *)(void *, uint32_t), 13>(o, 1u);
    VirtualCall<void(__cdecl *)(void *, uint32_t), 14>(o, 1u);
    RawSlot<9>(t, RawSlot<13>(o, 1u));
    const uint32_t v = RawSlot<13>(o, 2u);
    RawSlot<9>(t, v);
    RawSlot<7>(o, RawSlot<13>(o));
    As<ifaces::cIShape>(o)->Two(1u, 2u);
}
"""
LINE = {}
for n, text in enumerate(SOURCE.split("\n"), 1):
    LINE.setdefault(text.strip(), n)


def place(stmt, needle="(o", nth=0):
    """(line, column of the object argument) of the statement's call (the recorder's place)."""
    n = LINE[stmt]
    text = SOURCE.split("\n")[n - 1]
    at = -1
    for _ in range(nth + 1):
        at = text.index(needle, at + 1)
    return n, at + 2


CLASSES = [
    {"name": "Klass", "bases": ["cIShape"], "base_offsets": [0],
     "vftables": [{"rva": hex(VT_K), "offset": 0, "entries": [hex(f) for f in KLASS]}]},
    {"name": "Derived", "bases": ["Klass", "cIShape"], "base_offsets": [0, 0],
     "vftables": [{"rva": hex(VT_D), "offset": 0, "entries": [hex(f) for f in DERIVED]}]},
]
FACTS = [
    {"iface": "cIShape", "class": "Klass", "slot": 0, "name": "Two", "ret": "void",
     "params": [{"type": "u32"}, {"type": "u32"}]},
    {"iface": "cIShape", "class": "Klass", "slot": 9, "name": "Wide", "ret": "void", "params": [{"type": "u32"}]},
    {"iface": "cIShape", "class": "Klass", "slot": 10, "name": "Pair", "ret": "void",
     "params": [{"type": "u32"}, {"type": "u32"}]},
    {"iface": "cIShape", "class": "Klass", "slot": 12, "name": "Long", "ret": "void", "params": [{"type": "f64"}]},
    {"iface": "cIShape", "class": "Klass", "slot": 11, "name": "Key", "ret": "u32", "cpp_ret": "struct Key8",
     "params": [{"type": "u32"}, {"type": "u32"}]},
]


def tree(source=SOURCE):
    root = Path(tempfile.mkdtemp(prefix="aritycheck-"))
    (root / "src" / "sub").mkdir(parents=True)
    (root / "src" / "sub" / "Calls.cpp").write_text(source, encoding="utf-8", newline="\n")
    (root / "db" / "methods").mkdir(parents=True)
    (root / "db" / "classes.jsonl").write_text("".join(json.dumps(c) + "\n" for c in CLASSES), encoding="utf-8")
    (root / "db" / "methods" / "cIShape.jsonl").write_text("".join(json.dumps(r) + "\n" for r in FACTS),
                                                           encoding="utf-8")
    return root


def run_file(root, name, records):
    lines = [f"# ts2slottrace 2 tuples {len(records):10} foreign {5:10} dropped {0:10} table 131072 max 65536",
             r"F 0 C:\build\..\src\sub\Calls.cpp"]
    lines += [f"C 0 {line} {c} {slot} {rva:x}" for line, c, slot, rva in records]
    p = root / f"{name}.txt"
    p.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return str(p)


def main():
    img = image()
    callees = AC.Callees(img)

    # ---- callee words
    w = {name: callees.words(rva) for name, rva in (("ret8", F_RET8), ("thunk", THUNK), ("adjust", ADJUST),
                                                     ("mixed", MIXED), ("taildirect", TAILDIRECT),
                                                     ("fieldtail", FIELDTAIL), ("getter", GETTER), ("cdecl", CDECL),
                                                     ("locals", LOCALS), ("frame", FRAME), ("ret12", RET12))}
    check(w["ret8"].words == 2, "a `ret 8` callee pops two words")
    check(w["thunk"].words == 2 and w["thunk"]["final"] == F_RET8, "a thunk (only `jmp`) is followed")
    check(w["adjust"].words == 2 and w["adjust"]["final"] == F_RET8, "an adjustor thunk (sub ecx; jmp) is followed")
    check(w["mixed"].words is None and w["mixed"]["state"].startswith("mixed"), "rets that disagree: unknown")
    check(w["taildirect"].words == 2, "a direct tail jump takes the target's count")
    check(w["fieldtail"].words is None and "tail jump" in w["fieldtail"]["state"],
          "a tail jump through a field's vtable: unknown")
    check(w["getter"].words == 0 and w["getter"]["state"] == "ret", "a plain ret reading no argument: 0 words")
    check(w["cdecl"].words is None and w["cdecl"]["state"].startswith("cdecl"),
          "a plain ret reading [esp+4]: cdecl-like, not counted")
    check(w["locals"].words == 0, "a plain ret reading its own pushes ([esp] after a push): 0 words")
    check(w["frame"].words is None and w["frame"]["state"].startswith("cdecl"), "a plain ret reading [ebp+8]: cdecl-like")
    check(w["ret12"].words == 3, "ret 0xc: three words")
    r6 = callees.words(RET6)
    check(r6.words is None and r6["state"].startswith("ret 6"), "ret 6 (not whole words): unknown")
    t, v = callees.at(VT_K, 5)
    check(t == SELFTAIL and v.words == 0 and "slot 13" in v["note"],
          "a tail jump through this object's own vtable takes that slot's count")
    check(callees.at(VT_K, 6)[1].words is None, "the field's tail jump stays unknown through at()")

    root = tree()
    try:
        rows_classes = AC.load_classes(root / "db")
        facts = AC.load_facts(root / "db")
        ours = AC.Ours(root, rows_classes, facts)
        calls = ours.calls("src/sub/Calls.cpp")
        call0 = [c for c in calls if c["form"] == "Call"]
        check(len(call0) == 1 and call0[0]["slot"] == 0 and call0[0]["args"] == ["9u"],
              "Call<kSlot>(o, 9u): a template-slot Call reads slot 0 with one argument (not slot 9)")

        check("Fixed" in ours.multi.get("src/sub/Calls.cpp", ()),
              "a helper calling a template-parameter slot and a constant slot is a multi-slot helper")

        recs = []
        stmts = {
            "RawSlot<0>(o, 1u, 2u);": (0, "ok"),
            "RawSlot<0>(o, 1u);": (0, "mismatch"),
            "RawSlot<1>(o, 1u, 2u);": (1, "ok"),
            "RawSlot<2>(o, 1u);": (2, "mismatch"),
            "RawSlot<3>(o, 1u);": (3, "unknown"),
            "RawSlot<4>(o, 1u, 2u);": (4, "ok"),
            "RawSlot<5>(o, 1u);": (5, "mismatch"),
            "RawSlot<6>(o);": (6, "unknown"),
            "RawSlot<7>(o);": (7, "ok"),
            "RawSlot<8>(o, 1u);": (8, "unknown"),
            "RawSlot<9>(o, wide);": (9, "ok"),
            "RawSlot<10, Big>(o, 1u, 2u);": (10, "ok"),
            "RawSlot<11>(o, Mystery(), 1u);": (11, "mismatch"),
            "RawSlot<12, Opaque>(o, 1u);": (12, "hidden"),
            "Call<0>(o, 9u);": (0, "mismatch"),
            "Twice<0, 7>(o, 1u);": (0, "unknown"),
            "RawSlot<15>(o);": (15, "ok"),
            "RawSlot<16>(o);": (16, "unknown"),
            "VirtualCall<void(__cdecl *)(void *, uint32_t), 13>(o, 1u);": (13, "ok"),
            "VirtualCall<void(__cdecl *)(void *, uint32_t), 14>(o, 1u);": (14, "mismatch"),
        }
        for stmt, (slot, _) in stmts.items():
            line, c = place(stmt)
            recs.append((line, c, slot, VT_K))
        line, c = place("As<ifaces::cIShape>(o)->Two(1u, 2u);")
        recs.append((line, c, -1, VT_K))
        run = run_file(root, "run1", recs)
        rows, stats, counts = AC.run_calls([run], ours, callees, rows_classes, facts)
        got = {}
        for r in rows:
            got.setdefault(r["line"], set()).add(r["verdict"])
        for stmt, (slot, want) in stmts.items():
            check(got.get(LINE[stmt]) == {want}, f"{stmt} -> {want} (got {got.get(LINE[stmt])})")
        row = {r["line"]: r for r in rows}
        check(row[LINE["RawSlot<11>(o, Mystery(), 1u);"]]["approx"], "an argument of unknown size: approximate")
        check(not row[LINE["RawSlot<0>(o, 1u);"]]["approx"], "literal arguments: exact")
        check(row[LINE["RawSlot<0>(o, 1u);"]]["ours"] == 1 and row[LINE["RawSlot<0>(o, 1u);"]]["callee_words"] == 2,
              "the mismatch line says what we pass and what the callee pops")
        check(row[LINE["RawSlot<9>(o, wide);"]]["ours"] == 2, "a uint64_t argument is two words")
        check(row[LINE["RawSlot<10, Big>(o, 1u, 2u);"]]["ours"] == 3, "a struct result adds the hidden pointer word")
        check(got.get(LINE["As<ifaces::cIShape>(o)->Two(1u, 2u);"]) == {"ok"},
              "a named view's call is checked with its fact's slot and parameters")
        check(row[LINE["RawSlot<0>(o, 1u);"]]["class"] == "Klass", "the receiver's class is named")

        # printing: exact mismatches before approximate ones
        import io
        from contextlib import redirect_stdout
        buf = io.StringIO()
        with redirect_stdout(buf):
            AC.print_calls(rows, stats, counts, False, {})
        out = buf.getvalue()
        check(out.index("o, 1u);") < out.index("Mystery()"), "exact mismatches are listed before approximate ones")
        check("MISMATCH approximate" in out and "6 mismatch(es) (5 exact, 1 approximate)" in out,
              "the summary counts exact and approximate mismatches")
        check("outside the image" in out, "the summary says receivers of our own vtables are outside the report")

        # receivers of our own classes (a format 3 run's H lines, named by the run's map): the fact's words, marked ours
        hrecs = [("RawSlot<0>(o, 1u, 2u);", 0, 0x100),   # our Klass (a database class): fact Two, two words: ok
                 ("RawSlot<0>(o, 1u);", 0, 0x100),       # one word: mismatch
                 ("RawSlot<9>(o, wide);", 9, 0x110),     # our own class's vtable for cIShape: fact Wide (one word)
                 ("RawSlot<15>(o);", 15, 0x100)]         # no fact at slot 15: not checked, counted
        lines = [f"# ts2slottrace 3 tuples {len(hrecs):10} foreign {5:10} dropped {0:10} table 1 max 1 host 0000abcd",
                 r"F 0 C:\build\..\src\sub\Calls.cpp"]
        for stmt, slot, off in hrecs:
            ln, cc = place(stmt)
            lines.append(f"H 0 {ln} {cc} {slot} {off:x}")
        hrun = root / "hostrun.txt"
        hrun.write_text("\n".join(lines) + "\n", encoding="utf-8")
        (root / "hostrun.map").write_text(
            " Timestamp is 0000abcd (x)\n Preferred load address is 00400000\n"
            " 0002:00000100       ??_7Klass@@6B@     00400100     a.obj\n"
            " 0002:00000110       ??_7cMine@@6BcIShape@@@     00400110     a.obj\n", encoding="latin-1")
        hrows, hstats, hcounts = AC.run_calls([str(hrun)], ours, callees, rows_classes, facts)
        hv = {r["line"]: r for r in hrows}
        check(all(r.get("receiver") == "ours" for r in hrows) and len(hrows) == 3, "host receivers: rows marked ours")
        r = hv.get(LINE["RawSlot<0>(o, 1u, 2u);"])
        check(r and r["verdict"] == "ok" and r["callee_words"] == 2 and "Two" in r["callee_state"],
              "host receiver: the fact's words decide (ok)")
        r = hv.get(LINE["RawSlot<0>(o, 1u);"])
        check(r and r["verdict"] == "mismatch" and r["class"] == "Klass (ours)", "host receiver: a mismatch")
        r = hv.get(LINE["RawSlot<9>(o, wide);"])
        check(r and r["verdict"] == "mismatch" and r["callee_words"] == 1 and r["class"] == "cMine{for cIShape} (ours)",
              "host receiver: a class of ours for a base, the interface's fact")
        check(hstats.ours["no fact"] == 1 and hstats.ours["ok"] == 1 and hstats.ours["mismatch"] == 2,
              "host receivers: their own counts")
        buf = io.StringIO()
        with redirect_stdout(buf):
            AC.print_calls(hrows, hstats, hcounts, False, {})
        hout = buf.getvalue()
        check("MISMATCH ours" in hout and "3 (call, class) pair(s): 1 ok, 2 mismatch(es)" in hout and
              "1 with no fact" in hout and "calls: 0 call site(s), 0 (call, vtable) pair(s): 0 ok, 0 mismatch(es)" in hout,
              "host receivers: listed, and counted apart from the image's")

        # a run built from another version of the file: its records are skipped, not mapped to wrong calls
        bad = [(LINE["RawSlot<0>(o, 1u, 2u);"] + k, 5, 40 + k, VT_K) for k in range(6)]
        run2 = run_file(root, "run2", bad + recs[:1])
        rows2, stats2, _ = AC.run_calls([run2], ours, callees, rows_classes, facts)
        check(not rows2 and stats2.stale, "records that do not fit the source mark the file stale and are skipped")

        # ---- facts
        frows = AC.run_facts(facts, rows_classes, callees)
        by = {r["name"]: r for r in frows}
        check(not by["Two"]["disagree"] and set(by["Two"]["agree"]) == {"Klass", "Derived"}, "a right fact: every "
              "implementer agrees")
        check(by["Wide"]["disagree"] and not by["Wide"]["every"] and by["Wide"]["agree"] == ["Derived"],
              "a fact one implementer disagrees with, another agrees: not wrong for every implementer")
        check(by["Pair"]["every"], "a fact every implementer disagrees with: WRONG FOR EVERY IMPLEMENTER")
        check(not by["Long"]["disagree"], "an f64 parameter is two words")
        check(not by["Key"]["disagree"], "a struct returned by value adds the hidden pointer word")

        # ---- nested
        nrows = AC.run_nested(ours, callees, rows_classes, None, [run_file(root, "run3", [
            place("RawSlot<9>(t, RawSlot<13>(o, 1u));", "(o") + (13, VT_K),
            place("const uint32_t v = RawSlot<13>(o, 2u);", "(o") + (13, VT_K)])], rels=["src/sub/Calls.cpp"])
        nb = {r["line"]: r for r in nrows}
        n1 = nb.get(LINE["RawSlot<9>(t, RawSlot<13>(o, 1u));"])
        check(n1 is not None and n1["verdict"] == "MISMATCH" and n1["shape"] == "argument",
              "nested: an inner call with an argument whose callee pops none is a mismatch")
        n2 = nb.get(LINE["const uint32_t v = RawSlot<13>(o, 2u);"])
        check(n2 is not None and n2["shape"] == "stored in v" and n2["verdict"] == "MISMATCH",
              "nested: a result stored in a local the next statement's slot call takes")
        check(LINE["RawSlot<7>(o, RawSlot<13>(o));"] not in nb, "nested: an inner call without arguments is not listed")
        check(nrows[0]["verdict"] == "MISMATCH", "nested: mismatches first")
        check(LINE["Twice<0, 7>(o, 1u);"] not in nb, "nested: a call that is not inside another is not listed")
        # compare: only exactly one extra word can be a hidden result pointer; two extra is a mismatch.
        two = AC.Verdict(words=3, state="ret", final=0, note="")
        one = AC.Verdict(words=2, state="ret", final=0, note="")
        check(AC.compare({"lo": 4}, one) == "hidden", "compare: one extra word may be a hidden result")
        check(AC.compare({"lo": 4}, two) == "mismatch", "compare: two extra words are a mismatch")
        check(AC.compare({"lo": 4, "hidden": False}, one) == "mismatch", "compare: no hidden result possible is a mismatch")
    finally:
        shutil.rmtree(root, ignore_errors=True)

    print(f"{len(failures)} failure(s)")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
