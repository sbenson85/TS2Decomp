#!/usr/bin/env python3
"""What an interface method really returns, from the image: for every implementation of a vtable slot (db/classes.jsonl's
vtables), how eax (or st0) is left at each `ret`, with the address of the instruction that decided it, and the argument
bytes its `ret N` pops. The tool behind docs/orchestrator.md's "Virtual calls are dependencies like direct calls" for
return widths: a method fact (db/methods) that says bool, uint8_t, void or float while our calls read more is settled
here where the bodies decide it (lane 261130n did it by hand for the persistence interfaces).

  tools/py -I tools/retwidth.py method cIGZPersistDBSegment 22 [cTSObject 17 ...] [--json]
  tools/py -I tools/retwidth.py rva 0x99cf00 [...]                 # bodies by RVA
  tools/py -I tools/retwidth.py skipped SWEEP.txt [--json OUT] [--proposals OUT] [--settled OUT]
        SWEEP.txt: the output of `tools/slotsweep.py src --dry-run --skipped --receivers ...` (its `skip file:line:
        Iface::Method: the call returns R, the fact F` lines); per call, what the evidence settles (below).

Per body, eax at each ret by the last instruction that wrote it (paths followed as tools/arity.py does: conditional and
direct jumps, jump tables, tail jumps to a function start resolved as that function's verdict):
  full      the whole register set on every path: `mov eax, imm`, `xor eax, eax`, `movzx`, a 32-bit load, lea, arithmetic
            on eax, or a low-byte write over a register already zero above it (`xor eax, eax; setne al`). The range is
            kept: `0/1`, `byte`, `word` (zero above bit 8 / 16) or `dword`.
  low       only al (or ax) written on some path with the upper bytes left from before (setcc al, mov al, ...);
  mixed     full on some paths, low on others (the upper bytes are garbage on the low ones: a narrow return);
  void      eax not written on any path (or written only as a temporary: stored, pushed or a pointer, then the ret);
  x87       st0 holds a value at every ret (`f32` when each path's last x87 write is `fld dword ptr`: the value is a
            float exactly, so reading it as float or double gives the same number; otherwise the consumer decides);
  undecided an unresolved indirect call or jump as the last write, too many paths, no ret reached.
A body that reaches no ret at all (`_purecall`, an abstract slot) is listed as `noreturn` and left out of the vote. The
interface's verdict is the bodies' when they agree (ranges joined), else `mixed` / `undecided`.

Callers: the original's traced call sites of the slot (db/indirect-calls.jsonl, rows whose targets are implementations),
each read after the call as arity's width check does: `low` (only al / ax read), `full` (eax read or pushed), `dropped`,
`returned` (passed on untouched); for st0, the first x87 use (`fstp dword` float, `fstp qword` double, else used).

`skipped` decides each skipped call (the call's type R against the fact's F):
  convert   the bodies make R and F read the same value (F bool and every body sets the full word to 0/1, while the call
            reads uint32_t; F float and every body loads a float; F u8 / bool alike when every value is 0/1; ...) or the
            body sets only al and every traced original caller reads only al (the call's R is over-wide). The call can
            take the fact as is: `tools/slotsweep.py --widths SETTLED` converts these (with a cast to R).
  fact      the fact is wrong and every body says so: F void (or narrow) while every body sets the full word (and,
            narrow F, holds values wider than F: a widened fact), or F wider while every body sets only al. Written to
            --proposals as the corrected fact (facts format, addresses and verdicts in `source`); a lane applies them
            (db/methods is read by the build: tools/ifacegen.py generates src's interfaces from it, so a changed type is
            a source change that needs the suite and matchcheck drift).
  raw       the call is right to stay raw: the bodies set al only and a traced original caller reads eax (an original
            quirk, the site named), or the body leaves eax unwritten (void) while the call reads it.
  undecided anything else (mixed bodies, no traced caller where one is needed, double against a computed st0, ...).
No disassembly text is printed or written: addresses and verdicts only.
"""
import argparse
import collections
import json
import re
import sys
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
sys.path.insert(0, str(TOOLS))
import arity  # noqa: E402

RANGES = ("0/1", "byte?", "byte", "word", "dword")  # fits in 1, 8 (byte?: not known to exceed 1), 8 (some value
# known above 1: an immediate), 16, 32 bits, zero above
GPRS = ("eax", "ecx", "edx", "ebx", "esi", "edi", "ebp")
LOW8 = {"al": "eax", "cl": "ecx", "dl": "edx", "bl": "ebx"}
HIGH8 = {"ah": "eax", "ch": "ecx", "dh": "edx", "bh": "ebx"}
LOW16 = {"ax": "eax", "cx": "ecx", "dx": "edx", "bx": "ebx", "si": "esi", "di": "edi", "bp": "ebp"}
FPU_POP2 = {"fcompp", "fucompp"}
FPU_NOCHANGE = {"fst", "fist", "fcom", "fucom", "fcomi", "fucomi", "ftst", "fxam", "fnstsw", "fstsw", "fnstcw", "fstcw",
                "fldcw", "fnclex", "fclex", "fwait", "wait", "fninit", "finit", "ffree", "fnop", "fdecstp", "fincstp",
                "fnsave", "frstor", "fnstenv", "fldenv"}


def rjoin(*rs):
    return RANGES[max(RANGES.index(r) for r in rs)]


def imm_range(v):
    v &= 0xffffffff
    return "0/1" if v <= 1 else "byte" if v <= 0xff else "word" if v <= 0xffff else "dword"


def mask_range(v):
    """The range of x & v (a byte mask says nothing of the values under it)."""
    r = imm_range(v)
    return "byte?" if r == "byte" else r


def _imm(op):
    try:
        return int(op, 0)
    except ValueError:
        return None


# A register value: (kind, range, address) with kind full | low | low16 | entry | call:<hex> | icall | this.
ENTRY = ("entry", "dword", None)


def _src(op, regs, at):
    """The value an operand gives (as a 32-bit source)."""
    if op in regs:
        return regs[op]
    if op == "esp":
        return ("full", "dword", at)
    if "[" in op:
        w = "byte?" if op.startswith("byte") else "word" if op.startswith("word") else "dword"
        return ("full", w, at)
    v = _imm(op)
    return ("full", imm_range(v), at) if v is not None else ("full", "dword", at)


def _low_range(op, regs, at):
    """The range of an 8-bit source operand (al's value after `mov al, op`)."""
    if op in LOW8:
        k, r, _ = regs[LOW8[op]]
        return r if r in ("0/1", "byte?", "byte") else "byte?"
    v = _imm(op)
    return imm_range(v & 0xff) if v is not None else "byte?"


def step(i, st, at, base):
    """The path state after instruction i at rva `at`. st: (regs tuple over GPRS, temp flag, fpu (depth, kind, addr))."""
    regs = dict(zip(GPRS, st[0]))
    temp, fpu = st[1], st[2]
    m = i.mnemonic.split(" ")[-1] if i.mnemonic.startswith(("rep", "lock")) else i.mnemonic
    ops = arity._operands(i.op_str)
    wrote_eax = False

    def put(r, v):
        nonlocal wrote_eax
        regs[r] = v
        wrote_eax |= r == "eax"

    def done():
        t = (temp or bool(arity.eax_uses(m, ops) & {"stored", "pushed", "storebase", "loadbase"})) and not wrote_eax
        return tuple(regs[r] for r in GPRS), t, fpu

    # x87
    if m.startswith("f") and m not in ("fnstsw", "fstsw") or m in ("fnstsw", "fstsw") and ops and ops[0] != "ax":
        d, kind, _ = fpu
        if m in ("fld", "fild", "fbld") or m.startswith("fld") and m not in ("fldcw", "fldenv"):
            src = i.op_str
            kind = ("f32" if src.startswith("dword") else "f64" if src.startswith("qword") else "f80"
                    if src.startswith("tbyte") else "st") if m == "fld" else "int" if m in ("fild", "fbld") else "const"
            fpu = (min(d + 1, 8) if isinstance(d, int) else 1, kind, at)
        elif m in FPU_POP2:
            fpu = (max(d - 2, 0) if isinstance(d, int) else 0, "arith", at)
        elif m.endswith("p") and m not in ("fnop",) or m in ("fistp", "fisttp", "fbstp"):
            fpu = (max(d - 1, 0) if isinstance(d, int) else 0, "arith" if m not in ("fstp", "fistp", "fisttp", "fbstp",
                                                                                      "fcomp", "fucomp", "fcomip",
                                                                                      "fucomip") else kind, at)
            if m == "fstp" and ops and ops[0].startswith("st(") and ops[0] != "st(0)":
                fpu = (fpu[0], "arith", at)  # fstp st(1): the top moves down, now a computed copy
        elif m not in FPU_NOCHANGE:
            fpu = (d, "arith", at)  # fadd / fmul / fchs / fxch ...: st0 computed
        return done()
    if m == "call":
        v = _imm(i.op_str)
        c = (f"call:{v - base:x}", "dword", at) if v is not None else ("icall", "dword", at)
        put("eax", c)
        put("ecx", ("full", "dword", at))
        put("edx", ("full", "dword", at))
        fpu = ("call", c[0], at) if fpu[0] in (0, "call") else fpu
        return done()
    if m in ("mul", "div", "idiv") or m == "imul" and len(ops) == 1:
        put("eax", ("full", "dword", at))
        put("edx", ("full", "dword", at))
        return done()
    if m in ("cwde", "cbw", "cdq", "cwd", "lahf"):
        if m in ("cdq", "cwd"):
            put("edx", ("full", "dword", at))
        elif m == "cwde":
            put("eax", ("full", "dword", at))
        else:
            put("eax", ("low16", "word", at))
        return done()
    if m in ("fnstsw", "fstsw"):  # fnstsw ax
        put("eax", ("low16", "word", at) if regs["eax"][0] != "full" or regs["eax"][1] == "dword"
            else ("full", "word", at))
        return done()
    if m.startswith(("lods", "movs", "stos", "cmps", "scas")) and ("es:[edi]" in i.op_str or "[esi]" in i.op_str):
        if m.startswith("lods"):
            put("eax", ("low", "byte?", at) if "byte" in i.op_str or m == "lodsb" else ("full", "dword", at))
        for r in ("ecx", "esi", "edi"):
            put(r, ("full", "dword", at))
        return done()
    if m == "leave":
        put("ebp", ("full", "dword", at))
        return done()
    if not ops:
        return done()
    d = ops[0]
    if m in ("xchg", "xadd") and len(ops) == 2:
        a, b = ops
        if a in regs and b in regs:
            va, vb = regs[a], regs[b]
            put(a, vb if m == "xchg" else ("full", "dword", at))
            put(b, va if m == "xchg" else ("full", "dword", at))
        else:
            for r in (a, b):
                if r in regs:
                    put(r, ("full", "dword", at))
                elif r in LOW8 or r in LOW16 or r in HIGH8:
                    put((LOW8.get(r) or LOW16.get(r) or HIGH8.get(r)), ("low", "byte?", at))
        return done()
    if m in arity.READS_ONLY or m.startswith(("cmp", "test")):
        return done()
    src = ops[1] if len(ops) > 1 else ""
    if d in LOW8 or d in HIGH8 or d in LOW16:
        r = LOW8.get(d) or HIGH8.get(d) or LOW16.get(d)
        prev = regs[r]
        if m.startswith("set"):
            new = "0/1"
        elif m in ("mov", "movzx", "movsx") and d in LOW8:
            new = _low_range(src, regs, at)
        elif m in ("xor", "sub") and src == d:
            new = "0/1"
        elif m == "and" and _imm(src) is not None and d in LOW8:
            new = mask_range(_imm(src) & 0xff)
            if prev[0] == "full" and prev[1] in ("0/1", "byte?", "byte"):
                new = RANGES[min(RANGES.index(new), RANGES.index(prev[1]))]
        elif d in LOW16:
            new = "word"
        elif d in HIGH8:
            new = "word"
        else:
            new = "byte?"
        if prev[0] == "full" and RANGES.index(prev[1]) <= RANGES.index("byte" if d in LOW8 else "word") \
                and prev[1] != "dword":
            put(r, ("full", rjoin(prev[1], new), at))  # xor eax, eax; setne al: zero above, a full 0/1
        else:
            put(r, ("low16" if d in LOW16 or d in HIGH8 else "low", new, at))
        return done()
    if d not in regs:
        return done()
    prev = regs[d]
    if m.startswith("set"):
        return done()
    if m.startswith("cmov"):
        s = _src(src, regs, at)
        if s[0] == prev[0] == "full":
            put(d, ("full", rjoin(s[1], prev[1]), at))
        else:
            put(d, s if s == prev else ("mixed", "dword", at))
    elif m == "pop":
        put(d, ("full", "dword", at))
    elif m == "lea":
        put(d, ("full", "dword", at))
    elif m == "mov":
        if src == d:
            return done()
        s = _src(src, regs, at)
        put(d, (s[0], s[1], at) if src in regs else s)
    elif m == "movzx":
        if src in LOW8:
            r = regs[LOW8[src]][1]
            put(d, ("full", r if r in ("0/1", "byte?", "byte") else "byte?", at))
        elif src in LOW16 or src.startswith("word"):
            put(d, ("full", "word", at))
        else:
            put(d, ("full", "byte?", at))
    elif m == "movsx":
        put(d, ("full", "dword", at))
    elif m in ("xor", "sub") and src == d:
        put(d, ("full", "0/1", at))
    elif m == "sbb" and src == d:
        put(d, ("full", "mask", at) if False else ("mask", "dword", at))
    else:
        v = _imm(src) if src else None
        if m == "and" and v is not None:
            r = mask_range(v)
            if prev[0] == "full":
                r = RANGES[min(RANGES.index(r), RANGES.index(prev[1]))]
            put(d, ("full", r, at))
        elif m in ("neg", "inc") and prev[0] == "mask":
            put(d, ("full", "0/1", at))  # sbb eax, eax; neg eax
        elif m == "shr" and v is not None and v >= 31:
            put(d, ("full", "0/1", at))
        elif m == "shr" and v is not None and prev[0] == "full":
            put(d, ("full", "byte?" if v >= 24 else "word" if v >= 16 else "dword", at))
        else:
            put(d, ("full", "dword", at))  # arithmetic on the whole register: full width, any value
    return done()


def walk(ins, entry, succ, base, tail=None, budget=60000):
    """[(ret rva, eax value, temp, fpu)] over the paths from entry; a tail jump (tail(pc, i) -> rva) ends a path with
    eax = call:<rva>; an indirect jump that is no jump table ends one with icall. None past the budget."""
    start = (tuple(("this", "dword", None) if r == "ecx" else ENTRY for r in GPRS), False, (0, None, None))
    seen = collections.defaultdict(set)
    todo = [(entry, start)]
    found = set()
    while todo:
        budget -= 1
        if budget <= 0:
            return None
        pc, st = todo.pop()
        if pc not in ins or st in seen[pc]:
            continue
        seen[pc].add(st)
        i = ins[pc]
        if i.mnemonic in ("ret", "retn"):
            found.add((pc, st[0][0], st[1], st[2]))
            continue
        t = tail(pc, i) if tail is not None else None
        if t is not None:
            found.add((pc, (f"call:{t:x}", "dword", pc), False, ("call", f"call:{t:x}", pc)))
            continue
        if i.mnemonic == "jmp" and _imm(i.op_str) is None and "*" not in i.op_str:
            found.add((pc, ("icall", "dword", pc), False, ("call", "icall", pc)))
            continue
        st2 = step(i, st, pc, base)
        for n in succ(pc, i):
            todo.append((n, st2))
    return sorted(found, key=lambda x: (x[0], str(x[1:])))


def classify(paths, callee=None):
    """(verdict, range or precision, [(kind, evidence rva)]) for walk()'s paths. callee(rva) -> a called function's
    (verdict, range): a path whose last write is a direct call or tail jump takes it."""
    if paths is None:
        return "undecided", None, [("too many paths", None)]
    if not paths:
        return "noreturn", None, []
    out, evid = [], []
    for ret, (k, r, a), temp, fpu in paths:
        if isinstance(fpu[0], int) and fpu[0] > 0:
            out.append(("x87", "f32" if fpu[1] == "f32" else "st0"))
            evid.append(("x87:" + (fpu[1] or "?"), fpu[2]))
            continue
        if temp:
            out.append(("void", None))
            evid.append(("temp", a))
            continue
        if k.startswith("call:") or k == "icall":
            v = callee(k, a) if callee else ("undecided", None)
            if v[0] in ("x87", "full", "low", "void", "mixed", "lowish", "partvoid"):
                out.append(v)
            elif v[0] == "noreturn":
                continue
            else:
                out.append(("undecided", None))
            evid.append((k + "->" + v[0], a))
            continue
        if k == "entry":
            out.append(("void", None))
            evid.append(("void" if k == "entry" else "temp", a if k != "entry" else ret))
        elif k == "this":
            out.append(("full", "dword"))
            evid.append(("full:this", ret))
        elif k == "full":
            out.append(("full", r))
            evid.append((f"full:{r}", a))
        elif k in ("low", "low16"):
            out.append(("low", r))
            evid.append((f"{k}:{r}", a))
        elif k == "mask":
            out.append(("full", "dword"))
            evid.append(("full:mask", a))
        else:
            out.append(("mixed", None))
            evid.append((k, a))
    if not out:
        return "noreturn", None, evid
    kinds = {k for k, _ in out}
    if "undecided" in kinds:
        if kinds & {"low", "lowish", "mixed"} and kinds <= {"low", "lowish", "mixed", "full", "undecided"}:
            return "lowish", None, evid  # some path leaves only al set; the others are not decided
        return "undecided", None, evid
    if kinds == {"x87"}:
        return "x87", "f32" if all(r == "f32" for _, r in out) else "st0", evid
    if kinds == {"full"}:
        return "full", rjoin(*[r for _, r in out]), evid
    if kinds == {"low"}:
        return "low", rjoin(*[r for _, r in out]), evid
    if kinds == {"void"}:
        return "void", None, evid
    if kinds <= {"full", "low", "mixed"}:
        rs = [r for _, r in out if r]
        return "mixed", rjoin(*rs) if rs else None, evid
    if "lowish" in kinds and kinds <= {"low", "lowish", "mixed", "full"}:
        return "lowish", None, evid
    if "void" in kinds and kinds <= {"void", "full", "low", "mixed", "partvoid"}:
        return "partvoid", None, evid  # eax left unwritten on some path, set on others
    return "undecided", None, evid


def join(verdicts):
    """(verdict, range) of several bodies [(verdict, range)] that may run at one place: theirs when they agree (ranges
    joined; noreturn bodies left out), mixed for full / low / mixed together, else undecided."""
    vs = [(v, r) for v, r in verdicts if v != "noreturn"]
    kinds = {v for v, _ in vs}
    if not vs:
        return "noreturn", None
    rs = [r for _, r in vs if r]
    if len(kinds) == 1:
        v = kinds.pop()
        if v == "x87":
            return v, "f32" if all(r == "f32" for r in rs) else "st0"
        return v, rjoin(*rs) if rs else None
    if kinds <= {"full", "low", "mixed"}:
        return "mixed", rjoin(*rs)
    if kinds & {"low", "lowish", "mixed"} and kinds <= {"low", "lowish", "mixed", "full", "undecided"}:
        return "lowish", None
    if kinds & {"void", "partvoid"} and kinds <= {"void", "full", "low", "mixed", "partvoid"}:
        return "partvoid", None
    return "undecided", None


class Image:
    """The original image, its function starts and vtables, with memoised body verdicts."""

    def __init__(self, img=None, classes=None, facts=None, calls=None):
        import tsdb
        self.img = img or arity.original_image()
        self.classes = arity.load_classes() if classes is None else classes
        self.starts = arity.function_starts()
        self.memo = {}
        if facts is None:
            import ifacegen
            facts = ifacegen.load(ROOT / "db")
        self.facts = facts
        self._calls = calls
        self._tsdb = tsdb

    def tail(self, entry):
        def t(pc, i):
            if i.mnemonic != "jmp":
                return None
            v = _imm(i.op_str)
            if v is None:
                return None
            v -= self.img.base
            return v if v != entry and v in self.starts else None
        return t

    def body(self, rva, depth=0):
        """(verdict, range, evidence, pops) of the function at rva."""
        if rva in self.memo:
            return self.memo[rva]
        self.memo[rva] = ("undecided", None, [("recursive", None)], None)
        try:
            ins = self.img.instructions(rva)
        except Exception:  # noqa: BLE001 - not code
            self.memo[rva] = ("undecided", None, [("not decoded", None)], None)
            return self.memo[rva]
        paths = walk(ins, rva, lambda pc, i: arity.eax_successors(self.img, i, pc, rva), self.img.base,
                     tail=self.tail(rva))

        def callee(k, at):
            if depth >= 6:
                return ("undecided", None)
            if k.startswith("call:"):
                v = self.body(int(k[5:], 16), depth + 1)
                return v[0], v[1]
            # an indirect call or tail jump: the targets the traces saw at that site (db/indirect-calls.jsonl)
            targets = self.site_targets().get(at)
            if not targets:
                return ("undecided", None)
            return join([self.body(t, depth + 1)[:2] for t in targets])
        v, r, evid = classify(paths, callee)
        rets = self.img.rets(rva)
        pops = sorted(rets)[0] if len(rets) == 1 else (None if not rets else "differ")
        self.memo[rva] = (v, r, evid, pops)
        return self.memo[rva]

    def implementations(self, iface, slot):
        """[(class@face, rva)]: slot `slot` of every vtable that has `iface` at its start (the class itself, or a class
        with it as an RTTI base at that offset); for an interface known only by its facts' class/vtable, the vtables of
        that class (and of the classes deriving from it) at the facts' offset."""
        out = []
        for cls, rva in arity.implementations(self.classes, iface, slot):
            out.append((cls, rva))
        if not out:
            anchors = {(f["class"], f.get("vtable", 0)) for f in self.facts
                       if f.get("iface") == iface and f.get("class") and "alias_of" not in f}
            for anchor, voff in sorted(anchors):
                for c in self.classes:
                    offs = [0] if c["name"] == anchor else []
                    offs += [o for b, o in zip(c.get("bases", []), c.get("base_offsets", [])) if b == anchor and o is not None]
                    for o in sorted(set(offs)):
                        vt = next((v for v in c.get("vftables", []) if v.get("offset", 0) == o + voff), None)
                        if vt and slot < len(vt.get("entries", [])):
                            out.append((f"{c['name']}@{o + voff}" if o + voff else c["name"], int(vt["entries"][slot], 16)))
        return sorted(set(out))

    def calls(self):
        if self._calls is None:
            self._calls = list(self._tsdb.jsonl("indirect-calls.jsonl"))
        return self._calls

    def site_targets(self):
        """{site rva: [target rva]} of the traced indirect calls whose targets are all in the image."""
        if not hasattr(self, "_sites"):
            self._sites = {}
            for row in self.calls():
                ts = list(row.get("targets", {}))
                if ts and not row.get("host") and not row.get("other") and all(re.fullmatch(r"(0x)?[0-9a-f]+", t)
                                                                               for t in ts):
                    self._sites[int(row["site"], 16)] = [int(t, 16) for t in ts]
        return self._sites

    def calls_by_slot(self):
        if not hasattr(self, "_by_slot"):
            self._by_slot = collections.defaultdict(list)
            for row in self.calls():
                self._by_slot[row.get("slot")].append(row)
        return self._by_slot

    def callers(self, rvas, slot):
        """[(site rva, how)]: the traced original call sites of `slot` whose targets are among rvas, each read after
        the call: low / full / dropped / returned, and the first x87 use (f32 / f64 / used) as `+x87:...`."""
        rvas = {f"0x{r:x}" for r in rvas}
        out = []
        for row in self.calls_by_slot().get(slot, ()):
            if row.get("shape") != "mem" or not row.get("function") or not set(row.get("targets", {})) & rvas:
                continue
            site, fn = int(row["site"], 16), int(row["function"], 16)
            try:
                ins = self.img.instructions(fn)
            except Exception:  # noqa: BLE001
                continue
            i = ins.get(site)
            if i is None:
                continue
            succ = lambda pc, x, c=fn: arity.eax_successors(self.img, x, pc, c)  # noqa: E731
            how = arity.eax_width_read_after(ins, site + i.size, succ, 8)
            out.append((site, how, x87_use(ins, site + i.size, succ)))
        return out


def x87_use(ins, start, succ, limit=40):
    """The first x87 instruction after a call: f32 (fstp dword), f64 (fstp qword), used (anything else), or None."""
    pc, n = start, 0
    while n < limit:
        n += 1
        i = ins.get(pc)
        if i is None or i.mnemonic in ("ret", "retn", "call"):
            return None
        if i.mnemonic.startswith("f") and i.mnemonic not in ("fnstsw", "fstsw"):
            if i.mnemonic in ("fstp", "fst"):
                return "f32" if i.op_str.startswith("dword") else "f64" if i.op_str.startswith("qword") else "used"
            return "used"
        nxt = succ(pc, i)
        if len(nxt) != 1:
            return None
        pc = nxt[0]
    return None


def method_verdict(image, iface, slot):
    """{iface, slot, verdict, range, bodies: [{class, rva, verdict, range, evidence, pops}], callers: [...]}."""
    impls = image.implementations(iface, slot)
    bodies, seen = [], {}
    for cls, rva in impls:
        if rva not in seen:
            v, r, evid, pops = image.body(rva)
            seen[rva] = {"rva": f"0x{rva:x}", "classes": [], "verdict": v, "range": r, "pops": pops,
                         "evidence": [f"{k}@0x{a:x}" if a is not None else k for k, a in evid]}
            bodies.append(seen[rva])
        seen[rva]["classes"].append(cls)
    voting = [b for b in bodies if b["verdict"] != "noreturn"]
    v, r = join([(b["verdict"], b["range"]) for b in voting]) if voting else ("undecided", None)
    pops = sorted({str(b["pops"]) for b in voting})
    callers = image.callers([int(b["rva"], 16) for b in voting], slot) if voting else []
    return {"iface": iface, "slot": slot, "verdict": v, "range": r, "pops": pops, "bodies": bodies,
            "callers": [{"site": f"0x{s:x}", "eax": how, "x87": x} for s, how, x in callers]}


# ---------------------------------------------------------------- the skipped calls of a slotsweep dry run

SKIP = re.compile(r"^skip (?P<file>\S+?):(?P<line>\d+): (?P<iface>[\w:]+)::(?P<name>\w+): "
                  r"(?:the call returns (?P<ret>.+), the fact (?P<fact>.+)|the call's result type is not visible "
                  r"\(fact returns (?P<fact2>.+)\))$")
KIND = {"bool": "b", "uint8_t": "1", "int8_t": "1s", "char": "1s", "uint16_t": "2", "int16_t": "2s", "wchar_t": "2",
        "uint32_t": "4", "int32_t": "4s", "int": "4s", "unsigned": "4", "void": "v", "float": "f", "double": "d"}
FACT_OF_RANGE = {"0/1": "bool", "byte?": "u8", "byte": "u8", "word": "u16", "dword": "u32"}
RANGE_OF = {"b": "0/1", "1": "byte", "2": "word", "4": "dword"}


def typed(kr, r):
    """The fact type to propose for values of range r read by a call of kind kr: the call's own type when it holds
    them (the call's author read it so), else the range's unsigned type."""
    own = {"b": "bool", "1": "u8", "2": "u16", "4": "u32", "4s": "i32", "2s": "i16", "1s": "i8"}.get(kr)
    if own and kr != "p" and RANGES.index(r) <= RANGES.index(RANGE_OF[kr[0]]):
        return own
    return FACT_OF_RANGE[r]


def ckind(t):
    t = " ".join(re.sub(r"\bconst\b", "", t).split())
    if t.endswith("*"):
        return "p"
    return KIND.get(t)


def decide(call_ret, fact_ret, mv):
    """(decision, why, proposed fact ret or None) for a call reading `call_ret` of a method whose fact returns
    `fact_ret`, given method_verdict() mv."""
    kr, kf = ckind(call_ret) if call_ret else None, ckind(fact_ret)
    v, r = mv["verdict"], mv["range"]
    reads = {c["eax"] for c in mv["callers"]}
    full_site = next((c["site"] for c in mv["callers"] if c["eax"] == "full"), None)
    if kr is None or kf is None:
        return "undecided", f"types not classified ({call_ret} / {fact_ret}); bodies {v}", None
    if v == "undecided" or v == "noreturn":
        return "undecided", "the bodies do not decide (" + v + ")", None
    if kf == "f" and kr == "d":
        if v == "x87" and r == "f32":
            return "convert", "every body loads a float into st0: float and double read the same value", None
        uses = {c["x87"] for c in mv["callers"]} - {None}
        if v == "x87" and uses == {"f32"}:
            return "convert", "computed st0, but every traced original caller stores it as a float", None
        return "undecided", f"bodies {v}{'/' + r if r else ''}: the consumer decides float against double", None
    if kf in ("f", "d") or kr in ("f", "d"):
        return "undecided", f"float/int mix ({call_ret} against {fact_ret}); bodies {v}", None
    if v == "x87":
        return "undecided", "the bodies return in st0, the types are integers", None
    if kf == "v":
        if v == "full":
            return "fact", f"every body sets the whole of eax ({r}): the method returns a value", typed(kr, r)
        if v == "low":
            return "fact", f"every body sets only al ({r}): the method returns a byte", "bool" if r == "0/1" else "u8"
        if v == "void":
            return "raw", "every body leaves eax unwritten (void): the call reads a leftover", None
        if v == "partvoid":
            return "raw", "eax is left unwritten on some body path: the fact's void stands, the call reads a " \
                          "leftover there", None
        return "undecided", f"bodies {v}", None
    if kr == "v":
        return "convert", "the call reads nothing", None
    if kr == "p" or kf == "p":
        return "undecided", f"pointer against {call_ret if kf == 'p' else fact_ret}", None
    fr = RANGE_OF.get(kf[0])
    cr = RANGE_OF.get(kr[0])
    signed = kr.endswith("s") or kf.endswith("s")
    if v == "void":
        return "raw", "every body leaves eax unwritten while the fact says " + fact_ret, None
    if v == "full":
        if signed and r == "dword":
            return "undecided", "signed types and a full-range value", None
        if RANGES.index(r) <= min(RANGES.index(fr), RANGES.index(cr)):
            return "convert", f"every body sets the whole of eax to a {r} value: {call_ret} and {fact_ret} read the same", None
        if RANGES.index(r) > RANGES.index(fr):
            if kr == "4" and kf in ("b", "1", "2"):
                return "fact", f"every body sets the whole of eax to a {r} value, wider than {fact_ret}", typed(kr, r)
            if kf == "b" and kr == "1" and r == "byte":
                return "fact", "every body returns byte values, not 0/1", "u8"
            return "undecided", f"values wider ({r}) than both {call_ret} and {fact_ret}", None
        return "undecided", f"the call ({call_ret}) is narrower than the values ({r})", None
    if v in ("low", "mixed", "lowish"):
        # only al is meaningful on some path (lowish: the other paths are not decided)
        if RANGES.index(cr) <= RANGES.index("byte") and RANGES.index(fr) <= RANGES.index("byte"):
            if v == "lowish":
                return "undecided", "some body paths set only al, the others are not decided", None
            if r == "0/1" or (r in ("byte?", "byte") and kf == "1" and kr == "1"):
                return "convert", f"al holds 0/1 on every path ({v}): {call_ret} and {fact_ret} read the same", None
            if kf == "b" and r == "byte":
                return "fact", "al holds byte values, not 0/1", "u8"
            return "undecided", f"al holds {r} values; {call_ret} against {fact_ret}", None
        if RANGES.index(fr) <= RANGES.index("byte") < RANGES.index(cr):
            # the call reads eax of an al-only body
            if full_site:
                return "raw", f"bodies set only al and the original caller at {full_site} reads eax (an original quirk)", None
            if mv["callers"] and reads <= {"low", "dropped"}:
                return "convert", f"bodies set only al; every traced original caller ({len(mv['callers'])}) reads al: " \
                                  f"the call's {call_ret} is over-wide", None
            return "undecided", "bodies set only al; no traced original caller says how eax is read", None
        if RANGES.index(cr) <= RANGES.index("byte") < RANGES.index(fr) and v == "low":
            return "fact", f"every body sets only al ({r}): the fact's {fact_ret} is too wide", \
                "bool" if r == "0/1" else "u8"
        if RANGES.index(cr) <= RANGES.index("byte") < RANGES.index(fr) and not full_site:
            # some path leaves only al: the upper bytes the fact promises are garbage there, and no traced original
            # caller reads them. The narrow type is the call's (the bodies do not settle 0/1 against a byte).
            return "fact", f"some body paths set only al ({v}) and no traced original caller reads eax: the fact's " \
                           f"{fact_ret} is too wide", typed(kr, "0/1")
        return "undecided", f"bodies {v} ({r}); {call_ret} against {fact_ret}", None
    return "undecided", f"bodies {v}", None


def load_facts():
    import ifacegen
    return ifacegen.load(ROOT / "db")


def fact_for(facts, iface, name):
    return next((f for f in facts if f.get("iface") == iface and f.get("name") == name and "slot" in f), None)


def skipped(sweep_text, image, facts):
    """[row] for every typed skip line of a slotsweep dry run: {file, line, iface, method, slot, call_ret, fact_ret,
    verdict, range, decision, why, propose}."""
    rows, cache = [], {}
    for line in sweep_text.splitlines():
        m = SKIP.match(line.strip())
        if not m:
            continue
        f = fact_for(facts, m["iface"], m["name"])
        if f is None:
            continue
        key = (f["iface"], f["slot"])
        if key not in cache:
            cache[key] = method_verdict(image, *key)
        mv = cache[key]
        fact_ret = m["fact"] or m["fact2"]
        if m["ret"]:
            d, why, prop = decide(m["ret"], fact_ret, mv)
        else:
            d, why, prop = "undecided", f"the call's result type is not visible (bodies {mv['verdict']})", None
        rows.append({"file": m["file"], "line": int(m["line"]), "iface": f["iface"], "method": f["name"],
                     "slot": f["slot"], "call_ret": m["ret"], "fact_ret": fact_ret, "verdict": mv["verdict"],
                     "range": mv["range"], "decision": d, "why": why, "propose": prop})
    return rows, cache


def proposals(rows, cache, facts):
    """Corrected facts where every skipped call of a method agrees on one proposed type (and none says raw)."""
    by = collections.defaultdict(list)
    for r in rows:
        by[(r["iface"], r["slot"])].append(r)
    out = []
    for key, rs in sorted(by.items()):
        props = {r["propose"] for r in rs if r["decision"] == "fact"}
        if props == {"bool", "u8"} and cache[key]["range"] not in ("byte", "word", "dword"):
            props = {"bool"}  # calls reading al as bool and as uint8_t; no body shows a value above 1
        if len(props) != 1 or any(r["decision"] == "raw" for r in rs):
            continue
        new = props.pop()
        f = next(x for x in facts if x.get("iface") == key[0] and x.get("slot") == key[1] and "name" in x)
        mv = cache[key]
        g = {k: v for k, v in f.items() if not k.startswith("_")}
        old = g.get("ret")
        g["ret"] = new
        g.pop("cpp_ret", None)
        ev = "; ".join(f"{b['rva']} {b['verdict']}{'/' + b['range'] if b['range'] else ''} "
                       f"({', '.join(b['evidence'][:2])})" for b in mv["bodies"] if b["verdict"] != "noreturn")
        g["source"] = (g.get("source", "") + f"; lane 261201b retwidth: ret {old} -> {new}: {ev}").lstrip("; ")
        g["tentative"] = True
        g["lane"] = "261201b"
        out.append({"group": f["_where"].split(".jsonl")[0], "fact": g, "calls": len(rs)})
    return out


def print_method(mv):
    print(f"{mv['iface']}:{mv['slot']}  {mv['verdict']}" + (f" ({mv['range']})" if mv["range"] else "") +
          f"  ret pops {'/'.join(mv['pops'])}")
    for b in mv["bodies"]:
        cls = ", ".join(b["classes"][:3]) + (f" +{len(b['classes']) - 3}" if len(b["classes"]) > 3 else "")
        print(f"  {b['rva']:>9} {b['verdict']:<9} {b['range'] or '':<6} pops {b['pops']}  {' '.join(b['evidence'][:4])}"
              f"  [{cls}]")
    if mv["callers"]:
        c = collections.Counter(x["eax"] for x in mv["callers"])
        print("  traced original callers: " + ", ".join(f"{k} {n}" for k, n in sorted(c.items())) +
              "".join(f"; reads eax at {x['site']}" for x in mv["callers"][:1] if x["eax"] == "full"))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    a = sub.add_parser("method")
    a.add_argument("pairs", nargs="+", help="Iface slot [Iface slot ...]")
    a.add_argument("--json", action="store_true")
    b = sub.add_parser("rva")
    b.add_argument("rvas", nargs="+")
    c = sub.add_parser("skipped")
    c.add_argument("sweep", help="slotsweep --dry-run --skipped output")
    c.add_argument("--json", help="write every row here (JSON lines)")
    c.add_argument("--proposals", help="write corrected facts here (JSON lines {group, fact, calls})")
    c.add_argument("--settled", help="write the convert rows here, for slotsweep --widths")
    args = ap.parse_args(argv)
    image = Image()
    if args.cmd == "method":
        if len(args.pairs) % 2:
            ap.error("give Iface slot pairs")
        out = [method_verdict(image, args.pairs[k], int(args.pairs[k + 1], 0)) for k in range(0, len(args.pairs), 2)]
        for mv in out:
            print(json.dumps(mv)) if args.json else print_method(mv)
        return 0
    if args.cmd == "rva":
        for r in args.rvas:
            v, rg, evid, pops = image.body(int(r, 16))
            print(f"0x{int(r, 16):x} {v}" + (f" ({rg})" if rg else "") + f" pops {pops}  " +
                  " ".join(f"{k}@0x{x:x}" if x is not None else k for k, x in evid))
        return 0
    facts = load_facts()
    rows, cache = skipped(Path(args.sweep).read_text(encoding="utf-8", errors="replace"), image, facts)
    if args.json:
        with open(args.json, "w", encoding="utf-8", newline="\n") as fh:
            for r in rows:
                fh.write(json.dumps(r) + "\n")
    props = proposals(rows, cache, facts)
    if args.proposals:
        with open(args.proposals, "w", encoding="utf-8", newline="\n") as fh:
            for p in props:
                fh.write(json.dumps(p) + "\n")
    if args.settled:
        with open(args.settled, "w", encoding="utf-8", newline="\n") as fh:
            for r in rows:
                if r["decision"] == "convert":
                    fh.write(json.dumps({k: r[k] for k in ("file", "line", "iface", "method", "slot", "call_ret",
                                                           "fact_ret", "why")}) + "\n")
    count = collections.Counter(r["decision"] for r in rows)
    print(f"{len(rows)} typed skipped call(s) on {len(cache)} method(s): " +
          ", ".join(f"{k} {count[k]}" for k in ("convert", "fact", "raw", "undecided")))
    why = collections.Counter((r["decision"], re.sub(r"0x[0-9a-f]+|\(\d+\)", "", r["why"])) for r in rows)
    for (d, w), n in why.most_common(25):
        print(f"  {n:>5}  {d:<9} {w}")
    print(f"{len(props)} corrected fact(s) proposed, covering {sum(p['calls'] for p in props)} call(s)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
