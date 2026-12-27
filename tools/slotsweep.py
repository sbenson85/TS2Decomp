#!/usr/bin/env python3
"""Rewrites vtable calls by slot number into named interface calls, where tools/slotcalls.py knows the receiver and
exactly one method fact fits: `VirtualCall<Fn, 23>(p, a)` / `RawSlot<23, R>(p, a)` / `Call<R>(p, 23, a)` /
`NarrowCall<23>(p, a)` -> `As<ifaces::X>(p)->Name(a)`, with `#include "ifaces/X.h"` added. The conversion sweep of the
2026-11-21 plan (notes/decisions.md): the source is to read as named calls, not slot numbers.

  tools/py -I tools/slotsweep.py src/sg --dry-run            # what would change, and why the rest is skipped
  tools/py -I tools/slotsweep.py src/sg --journal local/sweep-sg.jsonl     # rewrite; the journal lists every edit
  tools/py -I tools/slotsweep.py --revert local/sweep-sg.jsonl --errors build.log   # undo the edits on lines the
                                                             # compiler complains about (MSVC `file(line): error`, or a
                                                             # conversion warning C4244 / C4242 / C4267 / C4305: a float argument to
                                                             # an integer parameter compiles, and converts the value).
                                                             # An edit is found at its journal line moved by the
                                                             # includes and line-count changes above it (a call over
                                                             # several lines becomes one), counted per run; any line
                                                             # it spans counts; an inner edit of an earlier run is
                                                             # undone with the outer one; an include the sweep added
                                                             # goes once no ifaces::X remains in the file
  tools/py -I tools/slotsweep.py --revert local/sweep-sg.jsonl --files src/sg/X.cpp # undo every edit in those files
  tools/py -I tools/slotsweep.py --revert local/sweep-sg.jsonl             # undo all of it

A call is converted only when all of these hold (anything else is listed as skipped, with the reason):
  receiver  known from its declared type, `this` in the class's own file, or a `// receiver: Class` comment
            (`--receivers FILE`: more pairs, one JSON object per line {"file", "object", "iface"}, e.g. a scout's
            list; `--by-name` also accepts a receiver guessed from its identifier: check those by hand). The same
            file may hold the line-keyed records of `tools/slotrecv.py receivers --out` ({"file", "line", "col",
            "slot", "iface"}: the classes the game runs saw there, one interface covering them all), matched by
            file, line and slot (and the call's column when a line has several): evidence "runtime", taken over
            a comment, a declared type or a scout's pair. Where they disagree, or a named view `As<X>` saw a class
            X has no fitting fact for, a `disagree` line is printed. Run it at the commit the traced build was
            made from (the records name lines), or pass `tools/slotrecv.py brief --json` (the records carried
            to this tree's lines) and run it here. A file-local `Call<kSlot>(object, args)` helper is never
            rewritten: slotcalls reads Call/PCall's slot from the arguments, so it would take the wrong one;
  method    one method name at that slot on the receiver's interfaces, with the call's argument count;
  result    the type the call returns today is known (RawSlot's R, an inline or file-local function-pointer type)
            and has the fact's width: the same scalar, pointers and 32-bit words (cast back to the call's
            type), or the call's `void`. A narrower or wider result would change what is read from eax (docs/lane/write.md,
            `A fact's ret decides the call form`): fix the fact or the call by hand. `--widths SETTLED` takes
            the rows tools/retwidth.py settled as over-wide calls (bodies set only al, every traced original
            caller reads al) and converts them too, cast back to the call's type;
  arguments a function-pointer type whose parameters have the fact's widths and float kinds (a fact's u16 where the
            call pushes a u32 would truncate the word). RawSlot takes its arguments' own types, which this tool
            cannot see: converted unless the fact has a float parameter, and only the tests say whether a width
            was cut. An argument written `Word(...)` (a pointer passed as a word) is never converted: the
            typed call would take the word where the fact has the pointer. An argument whose text shows its
            kind is checked against the fact's parameter: a pointer (&x, nullptr, this, a string, a pointer
            cast) for a non-pointer or a nonzero integer literal for a pointer would not compile, a float
            literal for an integer or an integer for a float would convert the value: skipped, the reason given.
The rewrite is text only. It is not verified by this tool: build, run the differential tests of every changed file
(and tools/archive/matchcheck.py: RawSlot is an out-of-line helper, a named call is inline, so a byte match can change either
way), and revert what fails. Tentative facts convert too (`--confirmed-only` to leave them).
"""
import argparse
import bisect
import collections
import json
import re
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import ifacegen  # noqa: E402
import slotcalls  # noqa: E402

FORMS = ("VirtualCall", "RawSlot", "NarrowCall", "Call", "PCall")
FNPTR = r"(?P<ret>[^()]+?)\(\s*__(?:thiscall|stdcall|cdecl)\s*\*\s*\)\s*\((?P<params>[^()]*(?:\([^()]*\)[^()]*)*)\)"
WIDTH = {"bool": "b", "uint8_t": "1", "int8_t": "1", "char": "1", "uint16_t": "2", "int16_t": "2", "wchar_t": "2",
         "uint32_t": "4", "int32_t": "4", "int": "4", "unsigned": "4", "unsigned int": "4", "long": "4",
         "unsigned long": "4", "float": "f", "double": "d", "uint64_t": "8", "int64_t": "8", "void": "v"}


def kind(t):
    """Width class of a C++ type as a call result or argument: v, b, 1, 2, 4, 8, f, d, p (pointer), or None."""
    t = re.sub(r"\bconst\b|\bvolatile\b|\bstruct\b|\bclass\b", "", t).strip()
    if t.endswith("*") or t.endswith("&"):
        return "p"
    return WIDTH.get(" ".join(t.split()))


PTR_EXPR = re.compile(r"^(?:&(?!&)|nullptr\b|L?\"|this$|(?:reinterpret|static|const)_cast\s*<[^<>]*\*\s*>|"
                      r"\(\s*(?:const\s+)?[\w:]+(?:\s+const)?\s*\*+\s*\)\s*[\w&(])")
FLOAT_LIT = re.compile(r"^[-+]?(?:\d+\.\d*|\.\d+|\d+(?=[eE]))(?:[eE][-+]?\d+)?[fF]?$")
INT_LIT = re.compile(r"^[-+]?(?:0[xX][0-9a-fA-F]+|\d+)[uUlL]*$")
INT_CAST = re.compile(r"^(?:static_cast|reinterpret_cast)\s*<\s*(?:u?int(?:8|16|32)_t|int|unsigned(?: int)?|long|"
                      r"unsigned long|bool)\s*>")


def arg_kind(expr):
    """What an argument expression evidently is, from its text alone: p (a pointer: &x, nullptr, a string, this, a
    cast to a pointer), f (a float literal), 0 (the literal zero), i (another integer literal or a cast to an integer),
    or None (not evident: a name, a call, arithmetic)."""
    e = expr.strip()
    while e.startswith("(") and e.endswith(")") and _balanced(e[1:-1]):
        e = e[1:-1].strip()
    if PTR_EXPR.match(e):
        return "p"
    if FLOAT_LIT.match(e):
        return "f"
    if INT_LIT.match(e):
        return "0" if int(re.sub(r"[uUlL]+$", "", e).lstrip("+-"), 0) == 0 else "i"
    if INT_CAST.match(e):
        return "i"
    return None


def _balanced(s):
    depth = 0
    for ch in s:
        depth += {"(": 1, ")": -1}.get(ch, 0)
        if depth < 0:
            return False
    return depth == 0


def arg_mismatch(args_text, fact_params):
    """Why the fact's parameter types do not take these arguments as written, or None: a pointer for a non-pointer
    parameter (no implicit conversion: the build fails), a nonzero integer for a pointer (likewise), a float literal
    for an integer parameter or an integer for a float one (it compiles and converts the value: the raw bits the slot
    call pushed are not what the typed call pushes)."""
    for n, (a, t) in enumerate(zip(args_text, fact_params), 1):
        ka, kf = arg_kind(a), kind(t)
        if ka is None or kf is None:
            continue
        if ka == "p" and kf != "p":
            return f"argument {n} ({a.strip()}) is a pointer, the fact's parameter {t}"
        if ka == "i" and kf == "p":
            return f"argument {n} ({a.strip()}) is an integer, the fact's parameter {t}"
        if ka == "f" and kf not in ("f", "d"):
            return f"argument {n} ({a.strip()}) is a float literal, the fact's parameter {t} (the value would convert)"
        if ka == "i" and kf in ("f", "d"):
            return f"argument {n} ({a.strip()}) is an integer, the fact's parameter {t} (the value would convert)"
    return None


def fn_type(name, text):
    """(ret, [param types]) of a function-pointer type written inline or aliased in the file, or None."""
    m = re.fullmatch(r"\s*" + FNPTR + r"\s*", name)
    if not m and re.fullmatch(r"\s*[\w:]+\s*", name):
        ident = re.escape(name.strip().split("::")[-1])
        m = re.search(r"\busing\s+" + ident + r"\s*=\s*" + FNPTR + r"\s*;", text)
        if not m:
            m = re.search(r"\btypedef\s+(?P<ret>[^();]+?)\(\s*__(?:thiscall|stdcall|cdecl)\s*\*\s*" + ident +
                          r"\s*\)\s*\((?P<params>[^()]*)\)\s*;", text)
    if not m:
        return None
    params = [p.strip() for p in slotcalls.call_args("(" + m.group("params") + ")", 0)[0] or []]
    params = [re.sub(r"\s*\b\w+$", "", p) if re.search(r"[*&\s]\w+$", p) and kind(p) is None else p for p in params]
    return m.group("ret").strip(), params[1:]  # without the receiver


def span(text, call):
    """(end, result type or None, param types or None) of the call expression starting at call['pos']."""
    form = call["form"]
    targs = []
    j = call["pos"] + len(re.match(r"\w+", text[call["pos"]:]).group())
    if j < len(text) and text[j] == "<":
        targs, j = slotcalls.template_args(text, j)
    if j >= len(text) or text[j] != "(":
        return None
    _, end = slotcalls.call_args(text, j)
    if form == "RawSlot":
        return end, (targs[1].strip() if len(targs) > 1 else "uint32_t"), None
    if form == "VirtualCall":
        ft = fn_type(targs[0], text)
        return (end, ft[0], ft[1]) if ft else (end, None, None)
    if form in ("Call", "PCall"):
        return end, (targs[0].strip() if targs else None), None
    return end, None, None  # NarrowCall: result type not visible here


def repo_rel(path):
    """A path as the receiver records name it: from the repository root, forward slashes."""
    p = Path(path)
    try:
        return p.resolve().relative_to(ROOT).as_posix()
    except ValueError:
        return p.as_posix()


# `Call<28>(this, 1u)`: a file-local helper taking its slot as the first template argument. slotcalls reads Call/PCall as
# `Call<R>(object, slot, args...)`, so it takes the first argument after the object for the slot: never rewrite these.
WORD_ARG = re.compile(r"\s*Word\s*\(")  # a file-local pointer-to-word helper (src/gz/cGZPersistResourceManager.cpp)
SLOT_TARG = re.compile(r"\s*(?:0x[0-9a-fA-F]+|\d+|k\w+)\s*")


def slot_template(text, call):
    j = call["pos"] + len(re.match(r"\w+", text[call["pos"]:]).group())
    if call["form"] not in ("Call", "PCall") or j >= len(text) or text[j] != "<":
        return False
    targs, _ = slotcalls.template_args(text, j)
    return bool(targs) and SLOT_TARG.fullmatch(targs[0]) is not None


def runtime_for(runtime, rel, call, text, alone):
    """The receiver record of tools/slotrecv.py for this call ({iface, method, classes, ...}), matched by file, line and
    slot. When the line has one call with this slot (`alone`) and one record, that is it, whatever its column says;
    else the record at the call's column (slotrecv gives the call's own start). None when there is none; "ambiguous"
    when the line's records cannot be told apart."""
    recs = runtime.get((rel, call["line"], call["slot"])) if runtime else None
    if not recs:
        return None
    if alone and len(recs) == 1:
        return recs[0]
    col = call["pos"] - (text.rfind("\n", 0, call["pos"]) + 1) + 1
    at = [r for r in recs if r.get("col") == col]
    if at:
        return at[0]
    return "ambiguous" if any(r.get("col") is None for r in recs) or alone else None


def plan(path, facts, ifaces, extra, args, runtime=None, notes=None):
    """([edit], [(line, reason)]) for one file; an edit is {pos, end, old, new, iface, line}. `runtime`: the line-keyed
    receiver records of tools/slotrecv.py, {(file, line, slot): [record]}; `notes` collects (line, text) disagreements
    between them and a comment or the receiver's declared type."""
    with open(path, encoding="utf-8", errors="replace", newline="") as fh:  # line endings kept as they are
        text = fh.read()
    edits, skipped = [], []
    notes = [] if notes is None else notes
    by_slot, facts_by_iface, _ = facts
    rel = path.as_posix()
    root_rel = repo_rel(path)
    calls = slotcalls.analyse(path, facts, text)
    per_line = collections.Counter((c["line"], c["slot"]) for c in calls)
    for c in calls:
        if c["form"] not in FORMS:
            continue
        how, cands = c["by"], c["candidates"]
        forced = extra.get((rel, c["obj"])) or extra.get((root_rel, c["obj"]))
        if forced:
            how, cands = "receivers", [f for f in by_slot.get(c["slot"], []) if f["iface"] == forced
                                       and (c["nargs"] is None or len(f["params"]) == c["nargs"])]
        seen = runtime_for(runtime, root_rel, c, text, per_line[(c["line"], c["slot"])] == 1)
        if seen == "ambiguous":
            notes.append((c["line"], f"slot {c['slot']}: runtime records on this line that no column ties to this call"))
        elif seen:
            # the receivers seen in game runs: stronger than a comment, a declared type or a scout's statement
            if how.split(",")[0] in ("type", "this", "comment", "receivers", "name") and cands and \
                    seen["iface"] not in {f["iface"] for f in cands}:
                notes.append((c["line"], f"slot {c['slot']}: the {how} says {', '.join(sorted({f['iface'] for f in cands}))}"
                                         f", the runs saw {', '.join(seen.get('classes', []))} ({seen['iface']})"))
            how, cands = "runtime", [f for f in by_slot.get(c["slot"], []) if f["iface"] == seen["iface"]
                                     and (c["nargs"] is None or len(f["params"]) == c["nargs"])]
            if not cands:
                skipped.append((c["line"], f"runtime: {seen['iface']} has no method at slot {c['slot']} taking "
                                           f"{c['nargs']} arguments"))
                continue
        ok_by = ("type", "this", "comment", "receivers", "runtime") + (("name",) if args.by_name else ())
        if how not in ok_by:
            if how.startswith(("type", "this", "comment")):
                skipped.append((c["line"], f"{how}: no method of the receiver takes {c['nargs']} arguments"))
            continue  # receiver not known: not this tool's business
        if slot_template(text, c):
            skipped.append((c["line"], "a Call<slot> helper: slotcalls reads its slot from the arguments"))
            continue
        if args.confirmed_only:
            cands = [f for f in cands if not f.get("tentative")]
        names = {f["name"] for f in cands}
        if len(names) != 1:
            skipped.append((c["line"], f"slot {c['slot']}: {len(names)} method names fit ({', '.join(sorted(names)[:4])})"))
            continue
        fact = sorted(cands, key=lambda f: (bool(f.get("tentative")), not f["iface"].startswith("cI"), f["iface"]))[0]
        sp = span(text, c)
        if sp is None or c["args"] is None:
            skipped.append((c["line"], "call form not parsed"))
            continue
        end, ret, params = sp
        fact_ret = fact.get("cpp_ret") or ifacegen.cpp_type(fact["ret"], ifaces)
        fact_params = [p.get("cpp") or ifacegen.cpp_type(p["type"], ifaces) for p in fact["params"]]
        if ret is None:
            skipped.append((c["line"], f"{fact['iface']}::{fact['name']}: the call's result type is not visible "
                            f"(fact returns {fact_ret})"))
            continue
        kr, kf = kind(ret), kind(fact_ret)
        # tools/retwidth.py settled this call: the bodies set only al and every original caller reads al, so the
        # call's word is over-wide and the fact's narrow result, cast back to the call's type, reads what matters
        settled = (root_rel, c["line"], fact["iface"], fact["name"]) in (getattr(args, "widths", None) or ())
        if not settled and (kr is None or kf is None or (kr != kf and kr != "v" and {kr, kf} != {"p", "4"})):
            skipped.append((c["line"], f"{fact['iface']}::{fact['name']}: the call returns {ret}, the fact {fact_ret}"))
            continue
        floats = lambda ts: [kind(t) in ("f", "d") for t in ts]  # noqa: E731
        # a parameter's width counts too: a fact's u16 where the call pushes a u32 truncates what the callee (or a
        # recording fake) sees (trial of 2026-11-21: cITSNeighbor::SetAttribute, the family id cut to 16 bits)
        words = lambda ts: [{"p": "4", "b": "1"}.get(kind(t), kind(t)) for t in ts]  # noqa: E731
        if params is not None and (len(params) != len(fact_params) or words(params) != words(fact_params)):
            skipped.append((c["line"], f"{fact['iface']}::{fact['name']}: parameters differ ({', '.join(params)} "
                            f"against {', '.join(fact_params)})"))
            continue
        if params is None and any(floats(fact_params)):
            skipped.append((c["line"], f"{fact['iface']}::{fact['name']}: a float parameter and argument types not visible"))
            continue
        new = f"As<ifaces::{fact['iface']}>({c['obj_text']})->{fact['name']}({', '.join(c['args_text'])})" \
            if "obj_text" in c else None
        obj = raw_args(text, c)
        if obj is None:
            skipped.append((c["line"], "arguments not parsed"))
            continue
        if any(WORD_ARG.match(a) for a in obj[1]):
            # `Word(&obj)` passes a pointer as a 32-bit word to a call typed for words; the fact's parameter is the
            # pointer (or its own word), so the named call would type the argument wrongly: fix the call by hand
            skipped.append((c["line"], f"{fact['iface']}::{fact['name']}: an argument is a Word(...) cast "
                                       f"(a pointer passed as a word)"))
            continue
        bad_arg = arg_mismatch(obj[1], fact_params)
        if bad_arg:
            skipped.append((c["line"], f"{fact['iface']}::{fact['name']}: {bad_arg}"))
            continue
        new = f"As<ifaces::{fact['iface']}>({obj[0]})->{fact['name']}({', '.join(obj[1])})"
        same = re.sub(r"\s+|\bconst\b", "", ret) == re.sub(r"\s+|\bconst\b", "", fact_ret)
        if kr != "v" and not same:
            new = f"reinterpret_cast<{ret}>({new})" if "p" in (kr, kf) else f"static_cast<{ret}>({new})"
        edits.append({"file": rel, "line": c["line"], "pos": c["pos"], "end": end, "old": text[c["pos"]:end], "new": new,
                      "iface": fact["iface"], "method": fact["name"], "by": how, "tentative": bool(fact.get("tentative"))})
    return text, edits, skipped


def raw_args(text, call):
    """(object text, [argument texts]) as written (slotcalls normalises spaces)."""
    j = call["pos"] + len(re.match(r"\w+", text[call["pos"]:]).group())
    if text[j] == "<":
        _, j = slotcalls.template_args(text, j)
    a, _ = slotcalls.call_args(text, j)
    if not a:
        return None
    if call["form"] in ("Call", "PCall"):
        return (a[0], a[2:]) if len(a) >= 2 else None
    return a[0], a[1:]


def apply(path, text, edits):
    """The file rewritten: edits innermost first (a nested call inside an argument is converted in the same pass by
    working from the end of the file), includes added after the last #include."""
    done = []
    for e in sorted(edits, key=lambda e: -e["pos"]):
        inner = [d for d in done if e["pos"] < d["pos"] < e["end"]]
        if inner:  # the outer call's text changed under it: leave it for the next run
            e["deferred"] = True
            continue
        text = text[:e["pos"]] + e["new"] + text[e["end"]:]
        done.append(e)
    need = sorted({e["iface"] for e in done})
    add = [f'#include "ifaces/{i}.h"' for i in need if f'ifaces/{i}.h"' not in text]
    if add:
        incs = list(re.finditer(r"^#include[^\n]*\n", text, re.M))
        at = incs[-1].end() if incs else 0
        nl = "\r\n" if "\r\n" in text else "\n"
        text = text[:at] + "".join(a + nl for a in add) + text[at:]
    return text, done


def revert(journal, errors, files):
    rows = [json.loads(line) for line in Path(journal).read_text(encoding="utf-8").splitlines() if line.strip()]
    bad = None
    if errors:
        bad = collections.defaultdict(set)
        for m in re.finditer(r"([\w./\\:-]+\.(?:cpp|h))\((\d+)(?:,\d+)?\)\s*:\s*(?:(?:fatal )?error|warning C(?:4244|4242|4267|4305))", Path(errors).read_text(
                encoding="utf-8", errors="replace")):
            p = Path(m.group(1).replace("\\", "/"))  # MSVC prints paths relative to the build directory
            p = p if p.is_absolute() else (ROOT / "build" / p)
            try:
                p = p.resolve().relative_to(ROOT).as_posix()
            except ValueError:
                continue
            bad[p].add(int(m.group(2)))
        # a conversion warning inside a template (game/vtable.h's helpers) names the header; the call that
        # instantiated it is in the notes that follow ("see reference to function template instantiation")
        warned = False
        for line in Path(errors).read_text(encoding="utf-8", errors="replace").splitlines():
            if re.search(r"warning C(?:4244|4242|4267|4305)", line):
                warned = True
                continue
            m = re.match(r"\s*([\w./\\:-]+\.(?:cpp|h))\((\d+)(?:,\d+)?\)\s*:\s*note: (.*)", line)
            if not m:
                warned = False
                continue
            if warned and "see reference to" in m.group(3):
                p = Path(m.group(1).replace("\\", "/"))
                p = p if p.is_absolute() else (ROOT / "build" / p)
                try:
                    bad[p.resolve().relative_to(ROOT).as_posix()].add(int(m.group(2)))
                except ValueError:
                    pass
    only = {Path(f).as_posix() for f in files or []}
    n = 0
    for f in sorted({r["file"] for r in rows}):
        if only and f not in only:
            continue
        path = ROOT / f
        with open(path, encoding="utf-8", newline="") as fh:
            text = fh.read()
        text, k = revert_file(f, text, [r for r in rows if r["file"] == f], bad)
        n += k
        with open(path, "w", encoding="utf-8", newline="") as fh:
            fh.write(text)
    print(f"{n} edit(s) reverted (the journal is unchanged)")


def _lines(s):
    return s.count("\n")


def revert_file(f, text, rows, bad):
    """(text, edits reverted) for one file's journal rows. Every edit is found in the text as it is now (the build the
    log came from), then the chosen ones are undone from the end of the file up, so no position moves under another.
    An edit is looked for at its journal line moved by what came above it since: the includes the sweep added and the
    line counts its edits changed (a call written over several lines becomes one line) in its own run and later ones
    (rows of one run share `run`; a journal without it is one run). The same new text can stand for different old
    texts, so an edit is found by its line, never by its text alone. With `bad` (a build log's {file: lines}), an edit
    goes back when any line it spans is one the log names. A revert takes out the `#include "ifaces/X.h"` the sweep
    added once nothing in the file names ifaces::X any more."""
    order = sorted(range(len(rows)), key=lambda i: (str(rows[i].get("run", "")), i))
    run_rank = {}
    for i in order:
        run_rank.setdefault(str(rows[i].get("run", "")), len(run_rank))
    rank = [run_rank[str(r.get("run", ""))] for r in rows]
    added = {i for r in rows for i in r.get("added", ())}
    present = {i for i in added if f'#include "ifaces/{i}.h"' in text}

    def incs(k):  # the includes added by run k and later ones: a later run's lines already count the earlier ones'
        return len(present & {i for j, r in enumerate(rows) if rank[j] >= k for i in r.get("added", ())})
    starts = [0] + [m.end() for m in re.finditer(r"\n", text)]

    def line_at(pos):
        return bisect.bisect_right(starts, pos)

    found, claimed = {}, set()
    # latest run first, bottom up: a later run's edit may hold an earlier one's text in its arguments
    for i in sorted(range(len(rows)), key=lambda i: (-rank[i], -rows[i]["line"])):
        r = rows[i]
        shift = incs(rank[i]) + sum(_lines(s["new"]) - _lines(s["old"]) for j, s in enumerate(rows)
                           if j != i and rank[j] >= rank[i] and s["line"] < r["line"])
        want = r["line"] + shift
        at = [a for a in (m.start() for m in re.finditer(re.escape(r["new"]), text))
              if abs(line_at(a) - want) <= 1 and a not in claimed]
        if not at:
            continue
        a = min(at, key=lambda a: abs(line_at(a) - want))
        if bad is not None:
            spanned = range(line_at(a), line_at(a + len(r["new"])) + 1)
            if not any(x in bad.get(f, ()) for x in spanned):
                continue
        claimed.add(a)
        found[i] = a
    # undo from the end up; an edit inside a later one's new text (its argument) is undone inside that one's old text
    done = []  # (start, end in the text as found, replacement, row index)
    for i in sorted(found, key=lambda i: (-found[i], rank[i])):
        r, a = rows[i], found[i]
        e = a + len(r["new"])
        old = r["old"]
        inner = [d for d in done if a <= d[0] and d[1] <= e]
        for d in sorted(inner, key=lambda d: -d[0]):
            k = old.find(rows[d[3]]["new"])
            if k >= 0:
                old = old[:k] + rows[d[3]]["old"] + old[k + len(rows[d[3]]["new"]):]
        done = [d for d in done if d not in inner] + [(a, e, old, i)]
    n = 0
    for a, e, old, i in sorted(done, key=lambda d: -d[0]):
        text = text[:a] + old + text[e:]
    for i in sorted(found, key=lambda i: found[i]):
        n += 1
        print(f"reverted {f}:{line_at(found[i])} {rows[i]['iface']}::{rows[i]['method']}")
    for iface in sorted(added):
        if not re.search(rf"\bifaces::{re.escape(iface)}\b", text):
            text = re.sub(rf'^#include "ifaces/{re.escape(iface)}\.h"[ \t]*\r?\n', "", text, count=1, flags=re.M)
    return text, n


def read_widths(path):
    """--widths FILE: {(file, line, iface, method)} of tools/retwidth.py's settled (convert) rows."""
    out = set()
    if not path:
        return out
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        if line.strip():
            r = json.loads(line)
            out.add((Path(r["file"]).as_posix(), int(r["line"]), r["iface"], r["method"]))
    return out


def read_receivers(path):
    """--receivers FILE: ({(file, object): iface} a scout's statements, {(file, line, slot): [record]} tools/slotrecv.py's
    line-keyed records, [view records]). Both kinds may share a file."""
    extra, runtime, views = {}, collections.defaultdict(list), []
    if not path:
        return extra, runtime, views
    text = Path(path).read_text(encoding="utf-8")
    if text.lstrip().startswith("["):
        # `tools/slotrecv.py brief --json`: the rows carried to this tree, [{file, calls: [{line, col, slot, iface,
        # method, classes, ...}], gone}]; its lines are this tree's, so the sweep runs here, not at the traced commit
        rows = [dict(c, file=f["file"]) for f in json.loads(text) for c in f.get("calls", [])]
    else:
        rows = [json.loads(line) for line in text.splitlines() if line.strip()]
    for r in rows:
        if "object" in r:
            extra[(Path(r["file"]).as_posix(), " ".join(r["object"].split()))] = r["iface"]
        elif r.get("slot") == -1:
            views.append(r)
        elif "line" in r and "iface" in r:
            runtime[(Path(r["file"]).as_posix(), int(r["line"]), int(r["slot"]))].append(r)
    return extra, runtime, views


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("files", nargs="*")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--journal", help="write every edit here (JSON lines); needed to revert")
    ap.add_argument("--receivers", help="JSON lines {file, object, iface}: receivers stated by a scout; and/or "
                                        "tools/slotrecv.py's line-keyed records {file, line, col, slot, iface}")
    ap.add_argument("--by-name", action="store_true", help="also receivers guessed from the identifier")
    ap.add_argument("--confirmed-only", action="store_true")
    ap.add_argument("--skipped", action="store_true", help="list every skipped call with its reason")
    ap.add_argument("--widths", metavar="SETTLED", help="tools/retwidth.py skipped --settled rows: calls whose result "
                    "width retwidth settled (bodies set only al, every original caller reads al); converted with a "
                    "cast back to the call's type")
    ap.add_argument("--revert", metavar="JOURNAL")
    ap.add_argument("--errors", help="with --revert: a build log; only edits on its error lines are undone")
    ap.add_argument("--only", nargs="*", dest="only_files", help="with --revert: only these files")
    args = ap.parse_args()
    if args.revert:
        return revert(args.revert, args.errors, args.only_files)
    if not args.files:
        ap.error("files or directories to sweep")
    args.widths = read_widths(args.widths)
    facts = slotcalls.load_facts(ROOT / "db")
    all_facts = ifacegen.load(ROOT / "db")
    ifaces = {f["iface"]: f.get("alias_of", f["iface"]) for f in all_facts if "iface" in f}
    extra, runtime, views = read_receivers(args.receivers)
    for v in views:
        if not v.get("fits", True):
            print(f"disagree {v['file']}:{v['line']}:{v['col']}: the named call As<{v['view']}> saw "
                  f"{', '.join(v.get('classes', []))}, which it has no fitting fact for")
    journal, reasons, changed = [], collections.Counter(), 0
    # one sweep: --revert finds its edits by the lines they had before it
    run = time.strftime("%Y%m%d-%H%M%S") + f".{time.time_ns() // 1000 % 1000000:06d}"
    for path in slotcalls.expand(args.files):
        if "ifaces" in path.parts:
            continue
        notes = []
        text, edits, skipped = plan(path, facts, ifaces, extra, args, runtime, notes)
        for line, why in notes:
            print(f"disagree {path.as_posix()}:{line}: {why}")
        for line, why in skipped:
            reasons[re.sub(r"^[\w:]+::\w+: |^slot \d+: \d+ |\(.*\)", "", why).strip()] += 1
            if args.skipped:
                print(f"skip {path.as_posix()}:{line}: {why}")
        if not edits:
            continue
        new_text, done = apply(path, text, edits)
        changed += 1
        for e in done:
            journal.append({k: e[k] for k in ("file", "line", "old", "new", "iface", "method", "by", "tentative")})
            journal[-1]["added"] = sorted(e["iface"] for e in done if f'ifaces/{e["iface"]}.h"' not in text)
            journal[-1]["run"] = run
            if args.dry_run:
                print(f"{e['file']}:{e['line']}: {e['old'][:90]!r} -> {e['new'][:110]!r}")
        if not args.dry_run:
            path.write_text(new_text, encoding="utf-8", newline="")
    if args.journal and not args.dry_run:
        with open(args.journal, "a", encoding="utf-8") as f:
            for j in journal:
                f.write(json.dumps(j) + "\n")
    print(f"{len(journal)} call(s) {'would be ' if args.dry_run else ''}converted in {changed} file(s) "
          f"({sum(j['tentative'] for j in journal)} on tentative facts); skipped with a known receiver: {sum(reasons.values())}")
    for why, n in reasons.most_common(8):
        print(f"  {n:>5}  {why}")


if __name__ == "__main__":
    main()
