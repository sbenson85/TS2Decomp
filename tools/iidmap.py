#!/usr/bin/env python3
"""Interface ids from the image: which interface a QueryInterface id asks for.

    tools/py -I tools/iidmap.py                 # derive, print a summary, write db/interface-ids.jsonl
    tools/py -I tools/iidmap.py --check         # derive and compare with the file and with the ids our headers declare
    tools/py -I tools/iidmap.py 0x5386d516 ...  # look ids up in the file

Every COM class's QueryInterface (slot 0 of its vtables) compares the id it is given with constants, and answers the
base of that interface. The constants in one class's QueryInterface therefore name interfaces among that class's RTTI
bases (or the class itself), and an id seen in several classes names a base they all share. Per id: the classes whose
QueryInterface compares with it, the bases common to all of them, then elimination (an interface already given to
another id is no candidate; the root interface belongs to id 1). One candidate left: recorded as the id's interface
(`classes` = how many QueryInterfaces agree). Several left: recorded with `candidates`, no `interface`.

A fact about the image (ids and RTTI names), derived, never hand-edited. Used by tools/lanepack.py to say what an
out-pointer filled through QueryInterface / a class factory points at: a suggestion to check and annotate as tentative.
"""
import argparse
import json
import re
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "db" / "interface-ids.jsonl"
ROOT_INTERFACE = "cIGZUnknown"
NOT_IDS = {0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0x3FFFFFFF, 0x1FFFFFFF, 0x0FFFFFFF, 0x7F7FFFFF, 0xFF7FFFFF}  # bounds, not ids


def solve(seen):
    """seen: {iid: [set of candidate names, one set per class whose QueryInterface compares with iid]}.
    -> {iid: (interface or None, sorted candidates, class count)}."""
    cand = {}
    for iid, sets in seen.items():
        common = set.intersection(*sets) if sets else set()
        cand[iid] = set(common)
    if 1 in cand and ROOT_INTERFACE in cand[1]:
        cand[1] = {ROOT_INTERFACE}
    fixed = {}
    changed = True
    while changed:
        changed = False
        for iid in sorted(cand):
            if iid not in fixed and len(cand[iid]) == 1:
                fixed[iid] = next(iter(cand[iid]))
                changed = True
        taken = defaultdict(list)
        for iid, name in fixed.items():
            taken[name].append(iid)
        for iid in cand:
            if iid in fixed:
                continue
            less = {n for n in cand[iid] if n not in taken}
            if less != cand[iid]:
                cand[iid] = less
                changed = True
        if changed:
            continue
        # Only when elimination has no more to give: of several candidates, one interface name (cI...) among
        # concrete classes is the answer. One id at a time, so the elimination runs again before the next.
        for iid in sorted(cand):
            if iid in fixed or len(cand[iid]) < 2:
                continue
            faces = {n for n in cand[iid] if re.search(r"(^|::)cI[A-Z]", n)}
            contested = any(o != iid and o not in fixed and faces & cand[o] for o in cand)
            if len(faces) == 1 and not contested:  # another open id could be this interface's as well: no guess
                cand[iid] = faces
                changed = True
                break
    # Two ids that ended on the same name are not settled (one of them is another interface of the same classes).
    by_name = defaultdict(list)
    for iid, name in fixed.items():
        by_name[name].append(iid)
    out = {}
    for iid in seen:
        name = fixed.get(iid)
        if name and len(by_name[name]) > 1:
            out[iid] = (None, [name], len(seen[iid]))
        else:
            out[iid] = (name, sorted(cand[iid]), len(seen[iid]))
    return out


def immediates(img, rva, funcs, depth=1):
    """The 32-bit constants a QueryInterface body compares its argument with (cmp, and the sub chains of a switch)."""
    out = set()
    try:
        ins = img.instructions(rva)
    except Exception:  # noqa: BLE001 - undecodable: no evidence from this body
        return out
    if len(ins) > 400:
        return out  # not a QueryInterface
    for _, i in sorted(ins.items()):
        if i.mnemonic == "cmp" and "," in i.op_str:
            op = i.op_str.split(",")[-1].strip()
            if re.fullmatch(r"0x[0-9a-f]+|\d+", op):
                v = int(op, 0) & 0xFFFFFFFF
                if v == 1 or (v > 0xFFFFF and v not in NOT_IDS):
                    out.add(v)
    return out


def thunk_target(img, rva):
    """An adjustor thunk (`sub/add ecx, N; jmp X`) or a plain `jmp X` at rva -> X's RVA, else rva."""
    for _ in range(3):
        try:
            ins = sorted(img.instructions(rva).items())
        except Exception:  # noqa: BLE001
            return rva
        ops = [i for _, i in ins[:3]]
        if ops and ops[0].mnemonic == "jmp" and len(ins) == 1:
            t = img.callee(ops[0].address) if hasattr(img, "callee") else None
        elif len(ops) >= 2 and ops[0].mnemonic in ("sub", "add") and ops[0].op_str.startswith("ecx,") and ops[1].mnemonic == "jmp":
            t = img.callee(ops[1].address) if hasattr(img, "callee") else None
        else:
            return rva
        if not t:
            return rva
        rva = t
    return rva


def derive():
    import arity
    img = arity.original_image()
    funcs = tsdb.functions()
    funcs = funcs if isinstance(funcs, dict) else {f["rva"]: f for f in funcs}
    seen = defaultdict(list)
    bodies = {}
    classes = 0
    for c in tsdb.jsonl("classes.jsonl"):
        if ROOT_INTERFACE not in c.get("bases", []) or not c.get("vftables"):
            continue
        name = c["name"]
        if name.startswith(".?A"):
            continue
        own = set()
        for v in c["vftables"]:
            if not v.get("entries") or not v["entries"][0]:
                continue
            q = thunk_target(img, int(v["entries"][0], 16))
            if q not in bodies:
                bodies[q] = immediates(img, q, funcs)
            own |= bodies[q]
        if not own:
            continue
        classes += 1
        names = set(c["bases"]) | {name}
        for iid in own:
            seen[iid].append(names)
    return solve(seen), classes


def rows(solved):
    out = []
    for iid in sorted(solved):
        name, cands, n = solved[iid]
        row = {"iid": f"{iid:#010x}"}
        if name:
            row["interface"] = name
        else:
            row["candidates"] = cands[:8]
        row["classes"] = n
        out.append(row)
    return out


def load():
    if not OUT.exists():
        return {}
    return {int(r["iid"], 16): r for r in (json.loads(l) for l in OUT.open(encoding="utf-8") if l.strip())}


def declared():
    """{iid: class} from our headers' `kIID = 0x...` / `kIid = 0x...` members."""
    out = {}
    for path in (ROOT / "src").rglob("*.h"):
        text = path.read_text(encoding="utf-8", errors="replace")
        for m in re.finditer(r"^(?:class|struct)\s+(c[A-Z]\w+)[^;{]*\{", text, re.M):
            end = text.find("\n};", m.end())
            body = text[m.end():end if end > 0 else len(text)]
            k = re.search(r"\bkI[Ii][Dd]\s*=\s*(0x[0-9a-fA-F]+)", body)
            if k:
                out.setdefault(int(k.group(1), 16), m.group(1))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("iids", nargs="*")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    if a.iids:
        table = load()
        for x in a.iids:
            r = table.get(int(x, 16))
            print(f"{x}: " + (r.get("interface") or ("one of " + ", ".join(r["candidates"]) if r and r.get("candidates") else "no candidate left")
                              if r else "not compared with by any QueryInterface found"))
        return 0
    solved, classes = derive()
    new = rows(solved)
    named = sum(1 for r in new if r.get("interface"))
    print(f"iidmap: {classes} classes with a QueryInterface read, {len(new)} ids, {named} with one interface, "
          f"{sum(1 for r in new if r.get('candidates'))} with several candidates")
    ours = declared()
    def same(a, b):  # our concrete class declares its interface's id: cFoo against cIFoo is no disagreement
        a, b = (re.sub(r"^cI(?=[A-Z])", "c", x.split("::")[-1]) for x in (a, b))
        return a == b

    agree = [i for i, c in ours.items() if solved.get(i, (None,))[0] and same(solved[i][0], c)]
    differ = [(i, c, solved[i][0]) for i, c in ours.items() if solved.get(i, (None,))[0] and not same(solved[i][0], c)]
    print(f"   ids our headers declare: {len(ours)}; same interface {len(agree)}, another {len(differ)}, "
          f"not settled or not seen {len(ours) - len(agree) - len(differ)}")
    for i, c, n in differ[:20]:
        print(f"   differs: {i:#010x} ours {c}, the image's QueryInterfaces say {n}")
    text = "".join(json.dumps(r) + "\n" for r in new)
    if a.check:
        same = OUT.exists() and OUT.read_text(encoding="utf-8") == text
        print("   db/interface-ids.jsonl is " + ("current" if same else "stale: run tools/iidmap.py"))
        return 0 if same else 1
    OUT.write_text(text, encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
