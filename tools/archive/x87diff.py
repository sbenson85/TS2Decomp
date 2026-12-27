"""x87 against SSE: which instruction set each side uses for its float steps (lane 261121c; docs/lane/test/floats.md,
"x87 against SSE scan").

    tools/py -I tools/x87diff.py                      # src/sg/ and the animation groups, table in build/x87-scan.md
    tools/py -I tools/x87diff.py --all                # every reimplemented / verified entry with a src
    tools/py -I tools/x87diff.py --group AnimKeys --rva 0xa2dd20 --flagged

For each status entry of `reimplemented` or `verified` in scope, counts the float instructions of OUR compiled body
(the build's objects: the hook's replacement symbol from the compiled kHooks tables, as tools/matchcheck.py finds it,
else a function of ours named like the entry, Class::Member) and of the ORIGINAL body (the unpacked exe, the size
from db/functions.jsonl), and flags the functions where the two use a different instruction set for float work. It
prints counts and RVAs only: never instructions or bytes.

Counted per side:
  x87A  x87 rounding arithmetic: fadd/fsub/fsubr/fmul/fdiv/fdivr (and p / integer forms), fsqrt, fprem, frndint,
        fscale, transcendentals (fsin, fcos, fpatan, fyl2x ...)
  x87N  x87 narrowing stores: fst/fstp dword whose st0 did not come from a same-width load (a rounding point under
        the x87 control word), and fist/fistp (integer conversion in the x87 rounding mode); fld1/fldz are exact
  x87R  fst/fstp dword of a callee's st0 right after the call: rounds only when the callee returned a wider value
        (MSVC does x87 arithmetic on a float returned in st0 by a function it did not inline: read these)
  x87P plumbing: fstp qword/tword of a callee's st0 (exact), fld of the value returned just before ret, fld/fstp
        copies; not rounding
  x87C  x87 compares (fcom, fucomi ...: exact)
  sseA  scalar SSE arithmetic (addss/sd, subss/sd, mulss/sd, divss/sd, sqrtss/sd, min/max, rcp/rsqrt)
  sseV  SSE conversions (cvtss2sd, cvtsd2ss, cvtpd2ps, cvtps2pd, cvt(t)ss2si, cvtsi2ss ...): rounding points under
        MXCSR
  sseP  packed SSE float arithmetic (addps, mulps ...)
Flags: SET (one side has x87 arithmetic, the other none but SSE arithmetic), NARROW (one side narrows on the x87 and
the other has no x87 narrowing but SSE conversions), INT (x87 fist/fistp on one side, SSE cvt*2si on the other), MIX
(both sides use both, x87 arithmetic counts differ by 2 and 30 % or more). "model" is added (score halved) when ours
reads the x87 control word (fnstcw) more often than the original: ours likely models the x87 step (src/misc/X87.h,
uber::X87*); check the model covers each step and the test sweeps the x87 and MXCSR modes independently.
Totals: functions with float work scanned, flagged, byte-match skipped, without float instructions on either side,
and with float work in the original but no body of ours found. --mnemonics prints mnemonic counts per side (no
operands); --ran FILE marks functions seen in game (lines "S <rva> ours").

Limits:
- Our body is the replacement plus the functions of ours it calls directly (depth 3) that are not themselves the
  replacement of another entry; the original's is its own body plus its direct callees whose status entry is in
  effect through callers (bodies our code absorbs). Calls through vtables or function pointers are not followed on
  either side; library code (CRT) is never ours to count.
- Counts are static: a step on a cold path counts like a hot one; a flag is a place to read both sides, never a
  verdict. A step whose instruction sets differ but whose result is exact (a load and store of the same width,
  compares) is not flagged; one whose operands are exact in both (an integer converted, a power of two) still is.
- Byte-match entries ("verify": "match") are skipped: the same bytes use the same instructions.
- The x87 stack is tracked roughly (the last st0 producer before a store); a narrowing store after fxch or a
  register move may be misfiled between x87N and x87P.
- Entries with no body of ours found (absorbed into a caller with a different name, a lambda, a template) are listed
  as "no body" at the end; read them by hand from the caller.
"""
import argparse
import json
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tools/archive"))
import tsdb  # noqa: E402
import matchcheck as mc  # noqa: E402

import capstone  # noqa: E402
from capstone import x86_const as X86  # noqa: E402

ANIM_GROUPS = ("AnimKeys", "AnimChannels", "AnimEvents", "cIKChain", "AnimBlend", "AnimPaths", "AnimResources",
               "cAnimResourceConst", "cAnimResource")

X87_ARITH = {"fadd", "faddp", "fiadd", "fsub", "fsubp", "fsubr", "fsubrp", "fisub", "fisubr", "fmul", "fmulp",
             "fimul", "fdiv", "fdivp", "fdivr", "fdivrp", "fidiv", "fidivr", "fsqrt", "fprem", "fprem1", "frndint",
             "fscale", "fsin", "fcos", "fsincos", "fptan", "fpatan", "f2xm1", "fyl2x", "fyl2xp1"}
X87_STORE = {"fst", "fstp"}
X87_INT_STORE = {"fist", "fistp", "fisttp"}
X87_LOAD = {"fld", "fild", "fld1", "fldz", "fldpi", "fldl2e", "fldl2t", "fldlg2", "fldln2"}
X87_CMP = {"fcom", "fcomp", "fcompp", "fucom", "fucomp", "fucompp", "fcomi", "fcomip", "fucomi", "fucomip", "ftst",
           "ficom", "ficomp"}
SSE_ARITH = {f"{op}{t}" for op in ("add", "sub", "mul", "div", "sqrt", "min", "max") for t in ("ss", "sd")} | \
    {"rcpss", "rsqrtss"}
SSE_CVT = {"cvtss2sd", "cvtsd2ss", "cvtpd2ps", "cvtps2pd", "cvtsi2ss", "cvtsi2sd", "cvttss2si", "cvttsd2si",
           "cvtss2si", "cvtsd2si", "cvtdq2ps", "cvtdq2pd", "cvtps2dq", "cvttps2dq", "cvtpd2dq", "cvttpd2dq"}
SSE_CVT_INT = {"cvttss2si", "cvttsd2si", "cvtss2si", "cvtsd2si", "cvtps2dq", "cvttps2dq", "cvtpd2dq", "cvttpd2dq"}
SSE_PACKED = {f"{op}{t}" for op in ("add", "sub", "mul", "div", "sqrt", "min", "max") for t in ("ps", "pd")} | \
    {"rcpps", "rsqrtps"}
KEYS = ("x87A", "x87N", "x87R", "x87P", "x87C", "sseA", "sseV", "sseP", "fist", "cvti", "cw")

_cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
_cs.detail = True


def mem_size(insn):
    for op in insn.operands:
        if op.type == X86.X86_OP_MEM:
            return op.size
    return 0


def count(code, hist=None):
    """Counts of KEYS for one body (bytes; relocated fields hold anything)."""
    c = dict.fromkeys(KEYS, 0)
    last = None  # what produced st0: "call", ("load", size), "arith", None
    insns = list(_cs.disasm(code, 0))
    for k, i in enumerate(insns):
        m = i.mnemonic
        if hist is not None and (m.startswith("f") or m in SSE_ARITH | SSE_CVT | SSE_PACKED):
            hist[m + (f" m{mem_size(i) * 8}" if mem_size(i) else "")] += 1
        if m == "call":
            last = "call"
        elif m in X87_ARITH:
            c["x87A"] += 1
            last = "arith"
        elif m in X87_LOAD:
            size = mem_size(i)
            last = ("load", 4, "fld") if m in ("fld1", "fldz") else ("load", size or (10 if m == "fld" else 0), m)
            # fld of the value returned: only stack/register clean-up between it and ret
            rest = insns[k + 1:k + 6]
            if any(r.mnemonic == "ret" for r in rest) and all(
                    r.mnemonic in ("ret", "pop", "add", "mov", "leave", "lea") or r.mnemonic.startswith("fstp")
                    for r in rest[:next(n for n, r in enumerate(rest) if r.mnemonic == "ret")]):
                c["x87P"] += 1
        elif m in X87_INT_STORE:
            c["fist"] += 1
            c["x87N"] += 1
        elif m in X87_STORE:
            size = mem_size(i)
            if size == 0:  # fstp st(i): stack shuffling
                continue
            if size == 4 and last == "call":
                c["x87R"] += 1  # a callee's st0 stored to a float: rounds when the callee returned a wider value
            elif size == 4 and not (isinstance(last, tuple) and last[1] == 4 and last[2] == "fld"):
                c["x87N"] += 1  # narrowing: arithmetic, a double/extended load, an int load
            else:
                c["x87P"] += 1
            if m == "fstp":
                last = None
        elif m in X87_CMP:
            c["x87C"] += 1
        elif m in ("fnstcw", "fstcw"):
            c["cw"] += 1  # reads the x87 control word: ours models the x87 (X87.h, uber::X87*) or converts
        elif m in SSE_ARITH:
            c["sseA"] += 1
        elif m in SSE_CVT:
            c["sseV"] += 1
            if m in SSE_CVT_INT:
                c["cvti"] += 1
        elif m in SSE_PACKED:
            c["sseP"] += 1
    return c


def add(a, b):
    return {k: a[k] + b[k] for k in KEYS}


def flags(o, m):
    out = []
    for x, y in ((o, m), (m, o)):
        if x["x87A"] and not y["x87A"] and (y["sseA"] or y["sseP"]):
            out.append("SET")
        if x["x87N"] - x["fist"] > 0 and not (y["x87N"] - y["fist"]) and y["sseV"] - y["cvti"] > 0:
            out.append("NARROW")
        if x["fist"] and not y["fist"] and y["cvti"]:
            out.append("INT")
    if o["x87A"] and m["x87A"]:
        d = abs(o["x87A"] - m["x87A"])
        if d >= 2 and d >= 0.3 * max(o["x87A"], m["x87A"]):
            out.append("MIX")
    return sorted(set(out))


def score(o, m, fl):
    s = 0
    if "SET" in fl:
        s += 100 + abs(o["x87A"] - m["x87A"])
    if "NARROW" in fl:
        s += 50 + abs(o["x87N"] - m["x87N"])
    if "INT" in fl:
        s += 30
    if "MIX" in fl:
        s += 10 + abs(o["x87A"] - m["x87A"])
    return s


class Ours:
    """Our compiled functions: decorated name -> (Obj, section, offset), from ts2core's objects."""

    def __init__(self):
        objdir = tsdb.object_dir(ROOT / "build", "ts2core")
        tabdir = tsdb.object_dir(ROOT / "build", "ts2hooktables")
        objs = sorted(objdir.rglob("*.obj"))
        if not objs:
            sys.exit(f"no objects in {objdir}: build first (tools/difftest.ps1 -BuildOnly)")
        self.funcs, self.objs = {}, {}
        for p in objs:
            o = mc.Obj(p)
            self.objs[p] = o
            for name, (sec, off) in o.functions().items():
                self.funcs.setdefault(name, (o, sec, off))
        tables = {p: mc.Obj(p) for p in sorted(tabdir.rglob("*.obj"))}
        for o in tables.values():  # adapters defined in the hook tables themselves
            for name, (sec, off) in o.functions().items():
                self.funcs.setdefault(name, (o, sec, off))
        self.targets, self.ambiguous, _ = mc.resolve_hooks(tables)
        self.replacements = set(self.targets.values())
        self._plain = None

    def plain(self):
        """'Class::Member' (last two components of the undecorated name) -> [decorated]."""
        if self._plain is None:
            self._plain = defaultdict(list)
            for name in self.funcs:
                if name.startswith("?"):
                    parts = mc.undecorate(name).split("::")
                    self._plain["::".join(parts[-2:])].append(name)
        return self._plain

    def body(self, name):
        o, sec, off = self.funcs[name]
        s = o.sections[sec]
        end = min((v for n, v, sc, c, t in o.symbols.values() if sc == sec and v > off and (t & 0xF0) == 0x20),
                  default=len(s["raw"]))
        return o, sec, off, s["raw"][off:end]

    def callees(self, name):
        """Direct REL32 call/jmp targets of a function of ours that are functions of ours."""
        o, sec, off, code = self.body(name)
        out = []
        for va, si, typ in o.sections[sec]["relocs"]:
            if typ == mc.REL32 and off <= va < off + len(code):
                n = o.symbols[si][0]
                if n in self.funcs and n != name:
                    out.append(n)
        return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--all", action="store_true", help="every reimplemented / verified entry with a src")
    ap.add_argument("--group", nargs="+", default=[], help="only these status groups")
    ap.add_argument("--rva", nargs="+", default=[], help="only these RVAs")
    ap.add_argument("--flagged", action="store_true", help="the table lists flagged functions only")
    ap.add_argument("--mnemonics", action="store_true",
                    help="per function, the float mnemonics and memory widths of each side, counted (use with --rva)")
    ap.add_argument("--out", default=str(ROOT / "build/x87-scan.md"))
    ap.add_argument("--ran", default=str(tsdb.main_root() / "local/argclass/run5-all.txt"),
                    help="a run's site list (S <rva> <state>): RVAs whose replacement ran in game")
    args = ap.parse_args()

    status = tsdb.load_status()
    funcs = {f["rva"]: f for f in tsdb.functions()}
    want = {hex(int(r, 16)) for r in args.rva}
    entries = []
    for rva, e in status.items():
        if e["status"] not in ("reimplemented", "verified") or not e.get("src"):
            continue
        group = e["_file"][:-6]
        srcs = e["src"] if isinstance(e["src"], list) else [e["src"]]
        if args.group and group not in args.group:
            continue
        if want and rva not in want:
            continue
        if not (args.all or args.group or want or group in ANIM_GROUPS or any(s.startswith("src/sg/") for s in srcs)):
            continue
        entries.append((rva, group, e))

    ran = set()
    if Path(args.ran).exists():
        for line in open(args.ran, encoding="utf-8", errors="replace"):
            p = line.split()
            if len(p) >= 3 and p[0] == "S" and p[2] == "ours":
                ran.add(hex(int(p[1], 16)))

    ours = Ours()
    orig = mc.Original()
    callers_entries = {r for r, e in status.items() if e.get("in_effect") == "callers"}
    rows, nobody, skipped, nofloat = [], [], 0, 0
    for rva, group, e in entries:
        if e.get("verify") == "match":
            skipped += 1
            continue
        f = funcs.get(rva)
        if f is None:
            nobody.append((rva, group, e["name"], "not in db/functions.jsonl"))
            continue
        hm, ho = Counter(), Counter()
        # original: its body plus absorbed callees (in effect through callers)
        theirs = count(orig.read(int(rva, 16), f["size"]), ho)
        for c in f.get("callees", []):
            if c in callers_entries and c in funcs and c != rva:
                theirs = add(theirs, count(orig.read(int(c, 16), funcs[c]["size"]), ho))
        # ours
        name = ours.targets.get(rva)
        how = "hook"
        if name is None or name not in ours.funcs:
            cands = ours.plain().get("::".join(e["name"].split("::")[-2:]), [])
            if len(cands) == 1:
                name, how = cands[0], "name"
            else:
                if any(ho.values()):  # only bodies with float work matter here
                    nobody.append((rva, group, e["name"], f"{len(cands)} functions of ours named like it"
                                   if cands else "no hook target, no function of ours named like it"))
                else:
                    nofloat += 1
                continue
        mine, seen, todo = dict.fromkeys(KEYS, 0), set(), [(name, 0)]
        while todo:
            n, d = todo.pop()
            if n in seen:
                continue
            seen.add(n)
            mine = add(mine, count(ours.body(n)[3], hm))
            if d < 3:
                todo += [(c, d + 1) for c in ours.callees(n) if c not in ours.replacements]
        if not any(ho.values()) and not any(hm.values()):
            nofloat += 1
            continue
        if args.mnemonics:  # mnemonic counts only (no operands, no bytes)
            print(f"{rva} {e['name']}\n  original: {dict(sorted(ho.items()))}\n  ours:     {dict(sorted(hm.items()))}")
        fl = flags(theirs, mine)
        sc = score(theirs, mine, fl)
        if fl and mine["cw"] > theirs["cw"]:  # ours reads the x87 control word: a model of the x87 step, likely
            fl, sc = fl + ["model"], sc // 2
        rows.append(dict(rva=rva, group=group, name=e["name"], status=e["status"], size=f["size"], how=how,
                         ran=rva in ran, orig=theirs, ours=mine, flags=fl, score=sc,
                         helpers=len(seen) - 1))

    rows.sort(key=lambda r: (-r["score"], not r["ran"], r["rva"]))
    flagged = [r for r in rows if r["flags"]]

    def cells(c):
        return "/".join(str(c[k]) for k in ("x87A", "x87N", "x87R", "x87P", "sseA", "sseV", "sseP"))

    lines = ["# x87 against SSE scan (tools/x87diff.py)", "",
             f"{len(rows)} functions with float work scanned, {len(flagged)} flagged, {skipped} byte-match entries "
             f"skipped, {nofloat} without float instructions, {len(nobody)} with float work and no body of ours found. "
             "Cells: x87A/x87N/x87R/x87P/sseA/sseV/sseP (tools/x87diff.py header).", "",
             "| score | flags | ran | RVA | size | group | name | original | ours | how |", "|---|---|---|---|---|---|---|---|---|---|"]
    for r in (flagged if args.flagged else rows):
        lines.append(f"| {r['score']} | {','.join(r['flags'])} | {'yes' if r['ran'] else ''} | {r['rva']} | {r['size']} | "
                     f"{r['group']} | {r['name'].split('::', 1)[-1][:60]} | {cells(r['orig'])} | {cells(r['ours'])} | "
                     f"{r['how']}{'+' + str(r['helpers']) if r['helpers'] else ''} |")
    if nobody:
        lines += ["", "## No body of ours found", ""] + [f"- {r} {g} {n}: {why}" for r, g, n, why in nobody]
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8")
    for r in flagged:
        print(f"{r['score']:4} {','.join(r['flags']):12} {'ran' if r['ran'] else '   '} {r['rva']} {r['size']:5} "
              f"{r['group']:20} {r['name'].split('::', 1)[-1][:50]:50} orig {cells(r['orig'])}  ours {cells(r['ours'])}")
    print(f"x87diff: {len(rows)} with float work scanned, {len(flagged)} flagged, {skipped} byte-match skipped, "
          f"{nofloat} without floats, {len(nobody)} with floats and no body of ours (table: {args.out})")


if __name__ == "__main__":
    main()
