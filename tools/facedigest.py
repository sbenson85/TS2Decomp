#!/usr/bin/env python3
"""A class's or an interface's vtable faces, slot by slot, from the image's bodies: what a scout reads before reading
the slots one by one (docs/lane/understand.md), and tentative method facts for the slots whose shape settles them.

  tools/py -I tools/facedigest.py nGZSceneDBAnim::cLocoCycle --face 160      # one face of a class
  tools/py -I tools/facedigest.py cLocoCycle                                 # every vtable of the class
  tools/py -I tools/facedigest.py cIAnimTarget                               # an interface: each implementer's face
  tools/py -I tools/facedigest.py cIAnimTarget --slots 20-36 --json          # a range; machine-readable rows
  tools/py -I tools/facedigest.py cIAnimTarget --facts local/x.json          # an `annotate --apply` file (tentative)

Per slot: the vtable entry, the thunk that leads to the body (plain; adjustor `sub ecx, N`; vtordisp
`sub ecx, [ecx-4]`, whose adjustment is the object's vtordisp, 0 outside construction; or both), the body, its size,
`ret N` (argument words), whether it returns in ST0, the width it leaves in eax (al / ax / eax / `-` nothing / `?`:
tools/arity.py's analysis), whether the body is ours (db/status) or the image's, and its name.

Shapes of small bodies (SHAPES, a table over the decoded instructions): a field's getter (32-bit, byte, word,
zero/sign-extended, float, double, address-of), setter (stored width, float or integer argument, the argument's word),
constant store, add / or / and / inc / dec into a field, a constant or `this` returned, nothing done (`ret N`), an
element of a pointer array at a field (`[field + i*4]`), a vector's count (end - begin), a forward to a field's
(or an embedded object's, or this's) slot, AddRef / Release / QueryInterface, a tail jump; else `other`. Field offsets
are the complete object's (the face's offset plus the thunk's constant adjustment plus the body's displacement; `vtd`
marks a face whose adjustment also subtracts the vtordisp).

Names: a setter and a getter of the same field and width are one property. The field's name comes from our header
(tools/digest.py's compiled layout of src/.../<Class>.h, `mRate` -> Rate / SetRate) or a Ghidra structure of the
class (db/annotations.jsonl), unless it is an offset name (`mWord30`); else from its type and offset: Float3C, Double40,
Word18, Short1A, Flag40 (a byte), Ref10 (a pointer some body of the class Releases), Block54 (an address-of). Constants
and no-ops are named by slot (`Slot12ReturnsFalse`, `Slot7Noop`): their purpose is still unknown. Names are unique
within the interface (existing facts included).

--facts: one tentative fact per slot whose shape settles its signature (ret from the width and ST0 findings, params
from `ret N`, the setter's width and float kind), in the `annotate --apply` format (methods section, group = the
naming class's bare name: db/methods/<Class>.jsonl), `source: "facedigest: <shape> of +0xNN (0xRVA)"`. Slots with
a fact already are skipped (a
fact whose arity, float kind or width disagrees with the body is listed as a finding); `other`, forwards and tail
jumps get none (their signature is the callee's: a scout reads them); nor do bodies that are ours (tools/factgen.py
names those from our source). An interface's slot gets a fact only when every implementer's body agrees on it.
"""
import argparse
import json
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
PURECALL = "0x8261ba"
OURS = ("reimplemented", "verified", "trace-verified", "replaced")

# ---------------------------------------------------------------- operands

NUM = r"(?:0x[0-9a-f]+|\d+)"
# A memory operand on `this` (ecx at entry): width, sign, displacement.
FIELD = rf"(?P<{{n}}w>byte|word|dword|qword) ptr \[ecx(?: (?P<{{n}}s>[+-]) (?P<{{n}}o>{NUM}))?\]"
# A stack argument: [esp + 4] is the first word.
ARG = rf"(?P<{{n}}w>byte|word|dword|qword) ptr \[esp \+ (?P<{{n}}a>{NUM})\]"
WIDTH = {"byte": 8, "word": 16, "dword": 32, "qword": 64}
REG_WIDTH = {**{r: 32 for r in ("eax", "ecx", "edx", "ebx", "esi", "edi")},
             **{r: 16 for r in ("ax", "cx", "dx", "bx", "si", "di")},
             **{r: 8 for r in ("al", "cl", "dl", "bl", "ah", "ch", "dh", "bh")}}


def num(s):
    return int(s, 0)


def signed32(v):
    v &= 0xffffffff
    return v - (1 << 32) if v & 0x80000000 else v


def _tok(template):
    """A shape operand template to a regex: F (a field of this), A (a stack argument), R (a register), I (an
    immediate), X (an xmm register), S (a slot displacement), V / T (32-bit registers holding a vtable / a target);
    a digit after the letter tells repeats apart. The same letter in two instructions of a shape must capture the
    same text (match_shape checks it): one field, one register."""
    out = template
    out = re.sub(r"\bV\b", "(?P<v>e[a-d]x)", out)
    out = re.sub(r"\bT\b", "(?P<t>e[a-d]x)", out)
    out = re.sub(r"\bF(\d?)\b", lambda m: FIELD.format(n="f" + m.group(1)), out)
    out = re.sub(r"\bA(\d?)\b", lambda m: ARG.format(n="a" + m.group(1)), out)
    out = re.sub(r"\bR(\d?)\b", lambda m: rf"(?P<r{m.group(1)}>e[a-d]x|[a-d][lx])", out)
    out = re.sub(r"\bI(\d?)\b", lambda m: rf"(?P<i{m.group(1)}>-?{NUM})", out)
    out = re.sub(r"\bX(\d?)\b", lambda m: rf"(?P<x{m.group(1)}>xmm\d)", out)
    out = re.sub(r"\bS(\d?)\b", lambda m: rf"(?P<s{m.group(1)}>{NUM})", out)
    return re.compile("^" + out + "$")


def field_of(g, n="f"):
    """(displacement, width bits) of a matched field operand."""
    off = num(g[n + "o"]) if g.get(n + "o") else 0
    return (-off if g.get(n + "s") == "-" else off), WIDTH[g[n + "w"]]


def arg_of(g, n="a"):
    """(argument word index, width bits) of a matched stack argument."""
    return (num(g[n + "a"]) - 4) // 4, WIDTH[g[n + "w"]]


# ---------------------------------------------------------------- shapes

# Each shape: a name, the instructions (mnemonic regex, operand template) the whole body is, and a builder from the
# matched groups to the shape's facts. Every body ends in `ret [N]` unless the pattern ends in a jmp.
RET = ("ret", r"(?:S)?")


def _get(g):
    off, w = field_of(g)
    return {"field": off, "width": w, "ret": {8: "al", 16: "ax", 32: "eax"}[w], "type": {8: "u8", 16: "u16", 32: "u32"}[w]}


def _getx(g, m):
    off, w = field_of(g)
    return {"field": off, "width": w, "ret": "eax", "type": ("i32" if m == "movsx" else "u32"), "extended": m}


def _getf(g):
    off, w = field_of(g)
    return {"field": off, "width": w, "ret": "st0", "type": "f64" if w == 64 else "f32", "float": True}


def _set(g):
    off, w = field_of(g)
    idx, aw = arg_of(g)
    return {"field": off, "width": w, "arg": idx, "ptype": {8: "u8", 16: "u16", 32: "u32"}[w], "ret": "-"}


def _setf(g):
    off, w = field_of(g)
    idx, aw = arg_of(g)
    return {"field": off, "width": w, "arg": idx, "ptype": "f64" if w == 64 else "f32", "float": True, "ret": "-"}


def _setconst(g):
    off, w = field_of(g)
    return {"field": off, "width": w, "value": signed32(num(g["i"])), "ret": "-"}


def _rmw(op):
    def build(g):
        off, w = field_of(g)
        out = {"field": off, "width": w, "op": op, "ret": "-"}
        if g.get("i") is not None:
            out["value"] = signed32(num(g["i"]))
        if g.get("aa") is not None:
            out["arg"], _ = arg_of(g)
            out["ptype"] = {8: "u8", 16: "u16", 32: "u32"}[w]
        return out
    return build


def _const(g, width):
    v = 0 if g.get("i") is None else signed32(num(g["i"]))
    return {"value": v, "ret": {8: "al", 32: "eax"}[width], "type": ("bool" if width == 8 and v in (0, 1) else
                                                                      "u8" if width == 8 else "i32" if v < 0 else "u32")}


def _fwd(where):
    def build(g):
        out = {"slot": num(g.get("s") or "0") // 4, "ret": "?"}
        if where == "field":
            out["field"], _ = field_of(g)
            out["via"] = "field"
        elif where == "embedded":
            out["field"], _ = field_of(g)
            out["via"] = "embedded"
            add = num(g["i"]) if g.get("i") else 0
            if signed32(add) != out["field"]:
                return None
        else:
            out["via"] = "this"
        return out
    return build


def _elem(g):
    off, _ = field_of(g)
    idx, _ = arg_of(g)
    return {"field": off, "arg": idx, "ptype": "u32", "ret": "eax", "type": "u32"}


def _count(g):
    end, _ = field_of(g, "f1")
    begin, _ = field_of(g, "f2")
    if end - begin != 4:
        return None
    return {"field": begin, "scale": 1 << num(g.get("i") or "0"), "ret": "eax", "type": "u32"}


def _addref(g):
    off, _ = field_of(g)
    return {"field": off, "ret": "eax", "type": "u32"}


SHAPES = [
    # getters
    ("get", [("mov", "(?P<r>eax|al|ax), F"), RET], lambda g, m: _get(g) if REG_WIDTH[g["r"]] == field_of(g)[1] else None),
    ("get", [("movzx|movsx", "eax, F"), RET], lambda g, m: _getx(g, m[0])),
    ("get", [("fld", "F"), RET], lambda g, m: _getf(g)),
    ("addr", [("lea", r"eax, \[ecx(?: (?P<fs>[+-]) (?P<fo>" + NUM + r"))?\]"), RET],
     lambda g, m: {"field": field_of(dict(g, fw="dword"))[0], "ret": "eax", "type": "void*"}),
    ("this", [("mov", "eax, ecx"), RET], lambda g, m: {"ret": "eax", "type": "void*"}),
    # constants
    ("const", [("mov", "eax, I"), RET], lambda g, m: _const(g, 32)),
    ("const", [("xor", "eax, eax"), RET], lambda g, m: _const(g, 32)),
    ("const", [("or", "eax, 0xffffffff"), RET], lambda g, m: {"value": -1, "ret": "eax", "type": "i32"}),
    ("const", [("mov", "al, I"), RET], lambda g, m: _const(g, 8)),
    ("const", [("xor", "al, al"), RET], lambda g, m: _const(g, 8)),
    ("const", [("fldz", ""), RET], lambda g, m: {"value": 0.0, "ret": "st0", "type": "f32", "float": True}),
    ("const", [("fld1", ""), RET], lambda g, m: {"value": 1.0, "ret": "st0", "type": "f32", "float": True}),
    ("const", [("fld", rf"(?P<cw>dword|qword) ptr \[(?P<ca>{NUM})\]"), RET],
     lambda g, m: {"value": "[" + g["ca"] + "]", "ret": "st0", "type": "f64" if g["cw"] == "qword" else "f32",
                   "float": True}),
    ("noop", [RET], lambda g, m: {"ret": "-"}),
    # setters
    ("set", [("mov", "R, A"), ("mov", "F, R"), RET],
     lambda g, m: _set(g) if REG_WIDTH[g["r"]] == field_of(g)[1] == arg_of(g)[1] else None),
    ("set", [("fld", "A"), ("fstp", "F"), RET], lambda g, m: _setf(g) if field_of(g)[1] == arg_of(g)[1] else None),
    ("set", [("movss|movsd", "X, A"), ("movss|movsd", "F, X"), RET],
     lambda g, m: _setf(g) if field_of(g)[1] == arg_of(g)[1] else None),
    ("setconst", [("mov", "F, I"), RET], lambda g, m: _setconst(g)),
    # read-modify-write
    ("add", [("mov", "R, A"), ("add", "F, R"), RET], lambda g, m: _rmw("add")(g)),
    ("add", [("add", "F, I"), RET], lambda g, m: _rmw("add")(g)),
    ("sub", [("mov", "R, A"), ("sub", "F, R"), RET], lambda g, m: _rmw("sub")(g)),
    ("or", [("mov", "R, A"), ("or", "F, R"), RET], lambda g, m: _rmw("or")(g)),
    ("or", [("or", "F, I"), RET], lambda g, m: _rmw("or")(g)),
    ("and", [("and", "F, I"), RET], lambda g, m: _rmw("and")(g)),
    ("inc", [("inc", "F"), RET], lambda g, m: _rmw("inc")(g)),
    ("dec", [("dec", "F"), RET], lambda g, m: _rmw("dec")(g)),
    # reference counts: AddRef returns the new count
    ("addref", [("mov", "eax, F"), ("inc", "eax"), ("mov", "F, eax"), RET], lambda g, m: _addref(g)),
    ("addref", [("inc", "F"), ("mov", "eax, F"), RET], lambda g, m: _addref(g)),
    ("addref", [("mov", "eax, F"), ("add", "eax, 1"), ("mov", "F, eax"), RET], lambda g, m: _addref(g)),
    # containers
    ("elem", [("mov", "ecx, F"), ("mov", "eax, A"), ("mov", r"eax, dword ptr \[ecx \+ eax\*4\]"), RET],
     lambda g, m: _elem(g)),
    ("elem", [("mov", "eax, A"), ("mov", "ecx, F"), ("mov", r"eax, dword ptr \[ecx \+ eax\*4\]"), RET],
     lambda g, m: _elem(g)),
    ("count", [("mov", "eax, F1"), ("sub", "eax, F2"), ("sar", "eax, I"), RET], lambda g, m: _count(g)),
    ("count", [("mov", "eax, F1"), ("sub", "eax, F2"), RET], lambda g, m: _count(g)),
    # forwards: a field's object, an embedded object's, or this's own slot
    ("fwd", [("mov", "ecx, F"), ("mov", r"V, dword ptr \[ecx\]"), ("jmp", r"dword ptr \[V(?: \+ S)?\]")],
     lambda g, m: _fwd("field")(g)),
    ("fwd", [("mov", "ecx, F"), ("mov", r"V, dword ptr \[ecx\]"), ("mov", r"T, dword ptr \[V(?: \+ S)?\]"),
             ("jmp", "T")], lambda g, m: _fwd("field")(g)),
    ("fwd", [("mov", "V, F"), ("add", "ecx, I"), ("jmp", r"dword ptr \[V(?: \+ S)?\]")],
     lambda g, m: _fwd("embedded")(g)),
    ("fwd", [("mov", "V, F"), ("lea", r"ecx, \[ecx (?P<ls>[+-]) (?P<lo>0x[0-9a-f]+|\d+)\]"),
             ("jmp", r"dword ptr \[V(?: \+ S)?\]")],
     lambda g, m: _fwd("embedded")(dict(g, i=str(num(g["lo"]) * (-1 if g["ls"] == "-" else 1))))),
    ("fwd", [("mov", r"V, dword ptr \[ecx\]"), ("jmp", r"dword ptr \[V(?: \+ S)?\]")],
     lambda g, m: _fwd("this")(g)),
]
SHAPES = [(name, [(re.compile("^(?:" + mn + ")$"), _tok(ops)) for mn, ops in pat], build) for name, pat, build in SHAPES]
PADDING = ("int3", "nop")


def strip_padding(ins):
    out = list(ins)
    while out and out[-1].mnemonic in PADDING:
        out.pop()
    return out


def match_shape(ins):
    """The first SHAPES entry the whole instruction list `ins` (objects with .mnemonic, .op_str) matches: (name,
    facts dict) or None. A group named in two instructions must capture the same text in both (the same field)."""
    ins = strip_padding(ins)
    for name, pat, build in SHAPES:
        if len(pat) != len(ins):
            continue
        groups, mnems, ok = {}, [], True
        for (mre, ore), i in zip(pat, ins):
            if not mre.match(i.mnemonic):
                ok = False
                break
            m = ore.match(i.op_str)
            if not m:
                ok = False
                break
            for k, v in m.groupdict().items():
                if v is None:
                    continue
                if k in groups and groups[k] is not None and groups[k] != v:
                    ok = False
                    break
                groups[k] = v
            if not ok:
                break
            mnems.append(i.mnemonic)
        if not ok:
            continue
        groups["_ops"] = [i.op_str for i in ins]
        if ins[-1].mnemonic == "ret":
            words = num(ins[-1].op_str) // 4 if ins[-1].op_str else 0
        else:
            words = None
        try:
            out = build(groups, mnems)
        except (KeyError, ValueError):
            out = None
        if out is None:
            continue
        out["words"] = words
        return name, out
    return None


def reference_shape(ins):
    """Release and QueryInterface, recognised by their parts rather than one exact sequence: (name, facts) or None.
    Release: a count at a field decremented and stored, a branch, a deleting call through the vtable (`push 1`),
    `ret`. QueryInterface: `ret 8`, the first argument compared with 32-bit constants, a store through the second."""
    ins = strip_padding(ins)
    if not ins:
        return None
    text = [f"{i.mnemonic} {i.op_str}".strip() for i in ins]
    rets = [i for i in ins if i.mnemonic == "ret"]
    fld = re.compile(FIELD.format(n="f"))
    if rets and all(not r.op_str for r in rets) and len(ins) <= 24:
        dec = None
        for a, b in zip(text, text[1:] + [""]):
            m = re.match(r"^(?:dec|sub) (" + fld.pattern + r")(?:, 1)?$", a)
            if m and (a.startswith("dec") or a.endswith(", 1")):
                dec = fld.match(m.group(1))
                break
            m = re.match(r"^mov eax, (.+)$", a)
            if m and fld.match(m.group(1)) and re.match(r"^(?:dec eax|sub eax, 1|add eax, -1|add eax, 0xffffffff)$", b):
                dec = fld.match(m.group(1))
                break
            m = re.match(r"^lock xadd (.+), (e[a-d]x)$", a)
            if m and fld.match(m.group(1)):
                dec = fld.match(m.group(1))
                break
        if dec and any(t == "push 1" for t in text) and any(i.mnemonic.startswith("j") and i.mnemonic != "jmp"
                                                            for i in ins):
            return "release", {"field": field_of(dec.groupdict())[0], "ret": "eax", "type": "u32", "words": 0}
    if rets and all(r.op_str == "8" for r in rets):
        cmps = [t for t in text if re.match(r"^cmp e[a-d]x, 0x[0-9a-f]{5,8}$", t)]
        arg1 = any(re.search(r"\[esp \+ 4\]|\[ebp \+ 8\]", t) for t in text)
        arg2 = any(re.search(r"\[esp \+ 8\]|\[ebp \+ 0xc\]", t) for t in text)
        if cmps and arg1 and arg2:
            return "qi", {"ret": "al", "type": "bool", "words": 2,
                          "params": [("u32", "iid"), ("void*", "out")]}
    # a std::string member's c_str(): capacity compared with 15, the inline buffer's address, else the heap pointer
    if len(ins) == 5 and [i.mnemonic for i in ins] == ["cmp", "lea", "jbe", "mov", "ret"] and \
            ins[1].op_str.startswith("eax, [ecx") and ins[3].op_str == "eax, dword ptr [eax]" and not ins[4].op_str:
        cap = fld.match(ins[0].op_str.split(", ")[0])
        buf = re.match(r"^eax, \[ecx(?: ([+-]) (" + NUM + r"))?\]$", ins[1].op_str)
        if cap and buf and ins[0].op_str.endswith(", 0xf"):
            off = num(buf.group(2) or "0") * (-1 if buf.group(1) == "-" else 1)
            if field_of(cap.groupdict())[0] - off == 0x14:
                return "cstr", {"field": off, "ret": "eax", "type": "char*", "words": 0}
    # a forward through a pointer field checked for null (0 when null), the object's vbtable possibly adjusting ecx
    if len(ins) >= 5 and ins[0].mnemonic == "mov" and re.match(r"^ecx, " + fld.pattern + "$", ins[0].op_str) \
            and text[1] == "test ecx, ecx" and ins[2].mnemonic == "je":
        jmp = next((i for i in ins if i.mnemonic == "jmp"), None)
        m = jmp and re.match(r"^dword ptr \[e[a-d]x(?: \+ (" + NUM + r"))?\]$", jmp.op_str)
        if m and any(t == "xor eax, eax" for t in text) and any(i.mnemonic == "ret" for i in ins):
            g = fld.match(ins[0].op_str[5:]).groupdict()
            vb = any(re.match(r"^mov e[a-d]x, dword ptr \[e[a-d]x \+ 4\]$", t) for t in text[3:])
            return "fwd", {"field": field_of(g)[0], "via": "field, null-checked" + (", vbase" if vb else ""),
                           "slot": num(m.group(1) or "0") // 4, "ret": "?",
                           "words": num(rets[0].op_str) // 4 if rets and rets[0].op_str else 0}
    return None


# ---------------------------------------------------------------- thunks and bodies

class Ins:
    """An instruction as the classifier reads it (also built from text in the tests)."""
    __slots__ = ("address", "mnemonic", "op_str", "size")

    def __init__(self, address, mnemonic, op_str, size):
        self.address, self.mnemonic, self.op_str, self.size = address, mnemonic, op_str, size

    def __repr__(self):
        return f"{self.address:#x}: {self.mnemonic} {self.op_str}"


def decode(code, address, md, limit=48):
    """Instructions of `code` (bytes) at `address`, up to the first ret / jmp / int3 run past `limit` instructions."""
    out = []
    for i in md.disasm(code, address):
        out.append(Ins(i.address, i.mnemonic, i.op_str, i.size))
        if len(out) >= limit:
            break
    return out


def linear(ins):
    """The body's straight-line prefix up to its first ret or jmp (inclusive); None when a conditional jump or a
    call comes first (not a one-path body)."""
    out = []
    for i in ins:
        out.append(i)
        if i.mnemonic in ("ret", "jmp"):
            return out
        if i.mnemonic.startswith("j") or i.mnemonic in ("call", "int3"):
            return None
    return None


VTORDISP = re.compile(r"^ecx, dword ptr \[ecx - (" + NUM + r")\]$")


def thunk_step(ins):
    """One thunk hop at the start of `ins`: (vtordisp displacement or None, constant adjustment, jump target) when
    the instructions are only ecx adjustments then a direct jmp; else None."""
    vtd, adj = None, 0
    for k, i in enumerate(ins[:4]):
        m, ops = i.mnemonic, i.op_str
        if m == "sub" and VTORDISP.match(ops):
            vtd = num(VTORDISP.match(ops).group(1))
            continue
        if m in ("sub", "add") and re.match(rf"^ecx, -?{NUM}$", ops):
            v = signed32(num(ops.split(", ")[1]))
            adj += -v if m == "sub" else v
            continue
        mm = re.match(rf"^ecx, \[ecx ([+-]) ({NUM})\]$", ops)
        if m == "lea" and mm:
            adj += num(mm.group(2)) * (1 if mm.group(1) == "+" else -1)
            continue
        if m == "jmp" and re.match(rf"^{NUM}$", ops):
            return vtd, adj, num(ops)
        return None
    return None


class Image:
    """The unpacked image's bytes and the db facts the digest needs (loaded once)."""

    def __init__(self):
        import pefile
        from capstone import CS_ARCH_X86, CS_MODE_32, Cs
        self.pe = pefile.PE(str(tsdb.unpacked_exe()), fast_load=True)
        self.md = Cs(CS_ARCH_X86, CS_MODE_32)
        self.funcs = {f["rva"]: f for f in tsdb.functions()}
        self.names = {n["rva"]: n["name"] for n in tsdb.jsonl("names.jsonl")}
        self.status = tsdb.load_status()
        self._width = None
        self._arity_img = None

    def code(self, rva, n):
        return self.pe.get_data(rva, n)

    def size(self, rva):
        return self.funcs.get(hex(rva), {}).get("size")

    def name(self, rva):
        s = self.status.get(hex(rva))
        return (s.get("name") if s else None) or self.names.get(hex(rva)) or self.funcs.get(hex(rva), {}).get("name")

    def owner(self, rva):
        s = self.status.get(hex(rva), {}).get("status")
        return "ours" if s in OURS else "image"

    def decode(self, rva, limit=48):
        size = self.size(rva) or 64
        return decode(self.code(rva, max(size, 16) + 16), rva, self.md, limit)

    def width(self, rva):
        """What the body leaves in eax at its rets (tools/arity.py's analysis, a byte-sized declaration's view):
        'al' (only the low byte written), 'ax', 'eax' (a full-width value: a load, this, an address, a wide
        constant, an extended byte), '-' (eax never written), '?' (a call's result, a computed value, mixed)."""
        import arity
        if self._arity_img is None:
            self._arity_img = arity.original_image()
        img = self._arity_img
        try:
            ins = img.instructions(rva)
        except Exception:  # noqa: BLE001 (a body arity can't decode: say unknown)
            return "?"
        at = arity.width_at_rets(ins, rva, lambda pc, i: arity.eax_successors(img, i, pc, rva), 8, False, img.base,
                                 budget=20000)
        return summarise_width(at)


def summarise_width(at):
    """'al' / 'ax' / 'eax' / '-' / '?' from arity.width_at_rets()'s classes (8-bit unsigned view)."""
    if not at:
        return "?"
    classes = {c for cs in at.values() for c in cs}
    strong = {"load", "this", "lea", "wideconst", "mask", "widezext", "bounded"}
    if classes <= {"entry"}:
        return "-"
    if classes & strong or any(c.startswith("const:") for c in classes) and not classes & {"low", "wide"}:
        if classes <= strong | {c for c in classes if c.startswith("const:")}:
            return "eax"
        return "?"
    if classes <= {"low"} or classes <= {"low"} | {c for c in classes if c.startswith("const:")}:
        return "al" if "low" in classes else "eax"
    if classes <= {"low", "wide"}:
        return "ax"
    return "?"


def follow(img, rva):
    """(thunk kind text, vtordisp present, constant adjustment, body rva, hops) from a vtable entry."""
    vtd, adj, hops, body = False, 0, [], rva
    for _ in range(5):
        step = thunk_step(img.decode(body, 6))
        if not step:
            break
        d, a, target = step
        vtd |= d is not None
        adj += a
        hops.append(body)
        body = target
    kind = "plain" if not hops else " ".join(x for x in ("vtd" if vtd else "", f"adj{adj:+#x}" if adj else "") if x) \
        or "jmp"
    return kind, vtd, adj, body, hops


def body_shape(img, body):
    """(shape name, facts) for the body at rva: SHAPES on its straight-line prefix when that is the whole body, else
    the reference-count shapes, else a tail jump, else ('other', {})."""
    ins = img.decode(body, 40)
    size = img.size(body)
    lin = linear(ins)
    if lin:
        end = lin[-1].address + lin[-1].size - body
        whole = size is None or end >= size or all(i.mnemonic in PADDING for i in ins[len(lin):len(lin) + 1])
        if whole:
            got = match_shape(lin)
            if got:
                return got
            last = lin[-1]
            if last.mnemonic == "jmp" and re.match(rf"^{NUM}$", last.op_str) and len(lin) <= 6:
                return "tail", {"target": num(last.op_str), "ret": "?", "words": None,
                                "setup": "; ".join(f"{i.mnemonic} {i.op_str}" for i in lin[:-1])}
    if size and size <= 96:
        full = [i for i in ins if i.address < body + size]
        got = reference_shape(full)
        if got:
            return got
    return "other", {}


# ---------------------------------------------------------------- faces

def iface_faces(cls, classes):
    """{vtable offset: interface name} for the faces of class `cls` that carry one of its interface bases: a base at a
    known offset is the vtable there; a virtual base's face is the one vtable (not at +0) as long as the base's own
    vtable; ambiguous ones are left out."""
    c = classes[cls]
    tables = {v["offset"]: v for v in c["vftables"]}
    out, taken = {}, set()
    bases = list(zip(c["bases"], c.get("base_offsets") or [None] * len(c["bases"])))
    for b, off in bases:
        bc = classes.get(b)
        if not bc or not bc["vftables"] or not b.split("::")[-1].startswith("cI"):
            continue
        own = next((v for v in bc["vftables"] if v["offset"] == 0), None)
        if own is None:
            continue
        n = len(own["entries"])
        if off is not None:
            if off in tables and off not in out:
                out[off] = b
            continue
        cands = [o for o, v in tables.items() if o != 0 and len(v["entries"]) == n and o not in taken]
        if len(cands) == 1:
            out[cands[0]] = b
            taken.add(cands[0])
    return out


def is_interface(name, classes, derived=True):
    """An abstract class: every slot of its own vtable pure (with `derived`, also some class's base)."""
    c = classes[name]
    if not c["vftables"]:
        return False
    own = next((v for v in c["vftables"] if v["offset"] == 0), None)
    return bool(own) and all(e == PURECALL for e in own["entries"]) and \
        (not derived or any(name in x["bases"] for x in classes.values()))


def implementers(iface, classes):
    """(class, face offset) of every class with `iface` among its bases, fewest bases first (the base-most class
    names the fields)."""
    out = []
    for c in classes.values():
        if iface in c["bases"] and not is_interface(c["name"], classes, derived=False):
            faces = iface_faces(c["name"], classes)
            for off, b in faces.items():
                if b == iface:
                    out.append((c["name"], off))
    out.sort(key=lambda t: (len(classes[t[0]]["bases"]), t[0]))
    return out


def short(name):
    return name.split("::")[-1]


# ---------------------------------------------------------------- field names

def is_offset_name(name, off):
    """True for a name that only says where the field is: it ends in the field's offset in hex (mWord30, mFloats34,
    anim0c, sideAnim14, mField820) or says nothing (mUnknownVTable, mPad56)."""
    n = re.sub(r"^(m_|m(?=[A-Z])|_)", "", name).lower()
    if re.match(r"^(unknown|pad|unk)", n):
        return True
    return any(n.endswith(f"{off:0{k}x}") and len(n) > k for k in (1, 2, 3, 4))


def pretty(name):
    n = re.sub(r"^(m_|m(?=[A-Z])|_)", "", name)
    return n[:1].upper() + n[1:]


def header_fields(cls):
    """({start offset: (name, end offset)}, reason or None) from our header's compiled layout (tools/digest.py): the
    class's own members; a member runs to the next one (the report gives no scalar types, so an array shows as a
    member longer than its accesses)."""
    try:
        import digest
        import symfind
        index = symfind.load_index()
        header, qual, _ = digest.find_class(short(cls), index)
        text, err = digest.compile_layouts(header)
        layouts = digest.parse_layouts(text) if text else {}
        key = digest.layout_key(layouts, qual)
        if key is None:
            return {}, err or "no layout"
        rows = [e for e in digest.layout_entries(layouts[key])
                if e["kind"] == "member" and e["offset"] is not None and not e["within"] and e["depth"] == 1]
        rows.sort(key=lambda e: e["offset"])
        size = layouts[key].get("size") or (rows[-1]["offset"] + 4 if rows else 0)
        out = {}
        for k, e in enumerate(rows):
            end = rows[k + 1]["offset"] if k + 1 < len(rows) else size
            out[e["offset"]] = (e["name"], end)
        return out, None
    except SystemExit as e:
        return {}, str(e)
    except Exception as e:  # noqa: BLE001 (no header or no compiler: names fall back to offsets)
        return {}, f"{type(e).__name__}: {e}"


def ghidra_fields(cls):
    """{offset: (name, type)} from db/annotations.jsonl's struct / fields entries named after the class."""
    out = {}
    names = {cls, short(cls)}
    for a in tsdb.jsonl("annotations.jsonl"):
        if a.get("kind") in ("struct", "fields") and a.get("name") in names:
            for f in a.get("fields", []):
                out.setdefault(f["off"], (f["name"], f.get("type") or ""))
    return out


def field_name(off, width, fields_h, fields_g):
    """(name, source) for the field at `off` accessed `width` bytes wide, or (None, None): a header member that is
    just that field, else a Ghidra structure field at that offset, else an element of a header member longer than the
    access (an array: `Instances1`); offset names (is_offset_name) don't count."""
    width = max(width, 1)
    elem = None
    for start, (name, end) in fields_h.items():
        if not start <= off < end or is_offset_name(name, start):
            continue
        if start == off and end - start <= max(width, 4):
            return pretty(name), "header"
        if (off - start) % width == 0:
            elem = (pretty(name).rstrip("s") or pretty(name)) + str((off - start) // width)
    g = fields_g.get(off)
    if g and not is_offset_name(g[0], off):
        return pretty(g[0]), "ghidra"
    if elem:
        return elem, "header"
    return None, None


def ghidra_pointer(off, fields_g):
    """True when the Ghidra structure types the field at `off` as a pointer."""
    g = fields_g.get(off)
    return bool(g) and g[1].rstrip().endswith("*")


# ---------------------------------------------------------------- released fields

def released_fields(img, cls, classes):
    """Complete-object offsets of fields some vtable body of the class loads a pointer from and calls slot 2
    (Release) of: those pointers are counted references."""
    out = set()
    for vt in classes[cls]["vftables"]:
        for e in vt["entries"]:
            if e == PURECALL:
                continue
            _, _, adj, body, _ = follow(img, int(e, 16))
            base = vt["offset"] + adj
            derived = {}
            for i in img.decode(body, 200)[:200]:
                ops = [o.strip() for o in i.op_str.split(",")] if i.op_str else []
                if i.mnemonic in ("ret", "int3"):
                    break
                if i.mnemonic in ("mov", "lea") and len(ops) == 2 and re.match(r"^e[a-ds][xip]$", ops[0]):
                    m = re.match(FIELD.format(n="f").replace("ecx", "(?P<b>e[a-ds][xip])"), ops[1]) if "ptr" in ops[1] else None
                    if i.mnemonic == "mov" and m and m.group("b") in ("ecx", "esi", "edi", "ebx") and \
                            derived.get(m.group("b")) == "this" and m.group("fw") == "dword":
                        off = num(m.group("fo") or "0") * (-1 if m.group("fs") == "-" else 1)
                        derived[ops[0]] = base + off
                        continue
                    src = re.findall(r"e[a-ds][xip]", ops[1])
                    if src and src[0] in derived:
                        derived[ops[0]] = derived[src[0]] if not ("ptr" in ops[1] and derived[src[0]] == "this") \
                            else "load"
                        continue
                    derived.pop(ops[0], None)
                    continue
                if i.mnemonic in ("call", "jmp") and re.match(r"^dword ptr \[e[a-d]x \+ 8\]$", i.op_str):
                    f = derived.get("ecx")
                    if isinstance(f, int):
                        out.add(f)
                if i.mnemonic == "call":
                    derived = {k: v for k, v in derived.items() if k in ("esi", "edi", "ebx")}
                if not derived:
                    derived = {}
                if i is not None and not derived and i.address == body:
                    pass
                if i.address == body:
                    derived.setdefault("ecx", "this")
            # ecx is this at entry
    return out


# ---------------------------------------------------------------- digest rows

def digest_face(img, cls, off, entries, released=frozenset()):
    """Per slot of one face: a dict with the entry, thunk, body, size, owner, name, words, st0, width and shape."""
    import slotsig
    rows = []
    for s, e in enumerate(entries):
        rva = int(e, 16)
        row = {"slot": s, "entry": e, "class": cls, "face": off}
        if e == PURECALL:
            row.update(shape="pure", kind="plain", body=e)
            rows.append(row)
            continue
        kind, vtd, adj, body, hops = follow(img, rva)
        shape, facts = body_shape(img, body)
        words, fkind, note, _ = slotsig.body_sig(hex(body), img.funcs, img.pe, img.md)
        row.update(kind=kind, vtd=vtd, adjust=adj, body=hex(body), size=img.size(body), owner=img.owner(body),
                   name=img.name(body), words=words if facts.get("words") is None else facts["words"],
                   st0=(facts.get("ret") == "st0") if shape not in ("other", "fwd", "tail") else fkind == "float",
                   shape=shape)
        if "field" in facts:
            facts = dict(facts, field=off + adj + facts["field"])
            if facts.get("type") == "u32" and shape == "get" and facts["field"] in released:
                facts["type"] = "void*"
                facts["counted"] = True
        if "target" in facts:
            facts["target_name"] = img.name(facts["target"])
            facts["target"] = hex(facts["target"])
        row["facts"] = facts
        row["width"] = facts.get("ret") if facts.get("ret") not in (None, "?") else (
            "st0" if row["st0"] else img.width(body))
        rows.append(row)
    return rows


TYPE_WORD = {"f32": "Float", "f64": "Double", "u32": "Word", "i32": "Word", "u16": "Short", "u8": "Flag",
             "void*": "Ref", "bool": "Flag"}


def base_name(row, fields_h, fields_g):
    """The property's name: the field's own (field_name), else its type word and offset (`Float3C`)."""
    f = row["facts"]
    # a vector's begin pointer (an element or a count): the member is the whole vector
    width = 12 if row["shape"] in ("elem", "count") else 24 if row["shape"] == "cstr" else (f.get("width") or 32) // 8
    named, _ = field_name(f["field"], width, fields_h, fields_g)
    if named:
        return named
    hexoff = f"{f['field']:02X}" if f["field"] >= 0 else f"M{-f['field']:02X}"
    if row["shape"] == "addr":
        return "Block" + hexoff
    t = f.get("type") or f.get("ptype") or {8: "u8", 16: "u16", 32: "u32", 64: "f64"}.get(f.get("width"), "u32")
    if f.get("float"):
        t = "f64" if f.get("width") == 64 else "f32"
    if f.get("extended"):
        t = "u8" if f["width"] == 8 else "u16"
    return TYPE_WORD.get(t, "Word") + hexoff


def sig_key(ret, params, wild=False):
    """A signature's register-level form: 32-bit pointers and integers alike, bool as a byte; with `wild` (a no-op
    body: its argument types are unknown) only the argument words count."""
    norm = lambda t: "u32" if t.endswith("*") or t in ("i32", "u32") else "u8" if t in ("bool", "i8", "u8") else t
    words = sum(2 if t in ("f64", "i64", "u64") else 1 for t, _ in params)
    return (norm(ret), words if wild else tuple(norm(t) for t, _ in params))


def agrees(prop, row, fields_h, fields_g):
    """Whether another implementer's body at the slot fits the proposed signature: a settled shape with the same
    register-level signature (a no-op: the same argument words and a void return), or an unsettled one (other, a
    forward, pure) popping the same words."""
    if row["shape"] == "pure":
        return True
    if row["shape"] in ("other", "fwd", "tail"):
        return row.get("words") is None or row["words"] == sig_key(prop[1], prop[2], True)[1]
    q = propose([row], fields_h, fields_g, include_ours=True)
    if row["slot"] not in q:
        return False
    if row["shape"] == "noop":
        return prop[1] == "void" and sig_key(*q[row["slot"]][1:3], True) == sig_key(prop[1], prop[2], True)
    return sig_key(*q[row["slot"]][1:3]) == sig_key(prop[1], prop[2])


def propose(rows, fields_h, fields_g, taken=None, include_ours=False):
    """{slot: (name, ret, params, source)} for the rows whose shape settles a signature, names unique within the
    interface: `taken` maps the slots that have facts to their names (a slot's own fact doesn't block its name)."""
    taken = taken or {}
    used = set()
    out = {}
    # properties: a getter and a setter of one field and width share a base name
    for r in rows:
        sh, f = r["shape"], r.get("facts", {})
        if sh in ("other", "pure", "fwd", "tail") or r.get("owner") == "ours" and not include_ours:
            continue
        slot = r["slot"]
        words = r.get("words") or 0
        params = []
        if sh in ("get", "addr", "elem", "count", "cstr"):
            base = base_name(r, fields_h, fields_g)
            name = {"get": base, "addr": base, "cstr": base, "elem": base + "At", "count": base + "Count"}[sh]
            ret = f["type"]
            if ret == "u32" and sh == "get" and ghidra_pointer(f["field"], fields_g):
                ret = "void*"
            if sh == "elem":
                params = [("u32", "index")]
        elif sh in ("set", "setconst", "add", "sub", "or", "and", "inc", "dec"):
            base = base_name(r, fields_h, fields_g)
            if sh == "set":
                name = "Set" + base
                params = [(f["ptype"], base[:1].lower() + base[1:])] if f.get("arg") == 0 else []
            elif sh == "setconst":
                name = ("Clear" + base) if f["value"] == 0 else f"Set{base}To{f['value'] if f['value'] >= 0 else 'M' + str(-f['value'])}"
            else:
                name = {"add": "AddTo", "sub": "SubtractFrom", "or": "SetBits", "and": "MaskBits", "inc": "Increment",
                        "dec": "Decrement"}[sh] + base
                if f.get("arg") == 0:
                    params = [(f["ptype"], "value")]
            ret = "void"
        elif sh == "const":
            v = f["value"]
            word = {0: "Zero", 1: "One", -1: "MinusOne"}.get(v, None) if not f.get("float") else None
            if f.get("type") == "bool":
                word = "True" if v else "False"
            if word is None:
                word = (f"{v:#x}" if isinstance(v, int) else str(v)).replace("-", "M").replace(".", "_").replace(
                    "[", "Const").replace("]", "")
            name = f"Slot{slot}Returns{word[:1].upper() + word[1:]}"
            ret = f["type"]
        elif sh == "this":
            name, ret = f"Slot{slot}ReturnsThis", "void*"
        elif sh == "noop":
            name, ret = f"Slot{slot}Noop", "void"
        elif sh == "addref":
            name, ret = "AddRef", "u32"
        elif sh == "release":
            name, ret = "Release", "u32"
        elif sh == "qi":
            name, ret = "QueryInterface", "bool"
            params = list(f["params"])
        else:
            continue
        # fill the words `ret N` pops beyond the named parameters
        have = sum(2 if t in ("f64", "i64", "u64") else 1 for t, _ in params)
        if sh == "set" and f.get("arg", 0) > 0:
            params = [("u32", f"unused{k}") for k in range(f["arg"])] + [(f["ptype"], "value")]
            have = sum(2 if t in ("f64", "i64", "u64") else 1 for t, _ in params)
        while have < words:
            params.append(("u32", f"unused{len(params)}"))
            have += 1
        if have > words:
            continue  # a signature the body contradicts: no fact
        name = unique(name, used | {n for s, n in taken.items() if s != slot}, r)
        used.add(name)
        where = f" of +{f['field']:#x}" if "field" in f else ""
        out[slot] = (name, ret, params, f"facedigest: {sh}{where} ({r['body']})")
    return out


def unique(name, used, row):
    """`name`, else `name_<slot>` (then `name_<slot>3`, ...) when the interface already uses it."""
    if name not in used:
        return name
    k = 2
    while f"{name}_{row['slot']}" + ("" if k == 2 else str(k)) in used:
        k += 1
    return f"{name}_{row['slot']}" + ("" if k == 2 else str(k))


def fact_entry(iface, cls, off, slot, prop):
    """The tentative method fact (db/methods format) for a proposal (name, ret, params, source) at `slot`."""
    name, ret, params, src = prop
    return {"iface": short(iface), "class": cls, "vtable": off, "slot": slot, "name": name, "ret": ret,
            "params": [{"type": t, "name": p} for t, p in params], "tentative": True, "source": src}


# ---------------------------------------------------------------- existing facts

WORDS = {"f64": 2, "i64": 2, "u64": 2}


def fact_words(fact):
    return sum(WORDS.get(p.get("type"), 1) for p in fact.get("params", []))


def fact_findings(fact, row):
    """Where an existing fact disagrees with the body: arity, float kind, width."""
    out = []
    if row.get("words") is not None and fact_words(fact) != row["words"]:
        out.append(f"arity: the fact takes {fact_words(fact)} words, the body pops {row['words']}")
    ret = fact.get("ret", "")
    if (ret in ("f32", "f64")) != bool(row.get("st0")) and row["shape"] not in ("fwd", "tail"):
        out.append(f"float: the fact returns {ret}, the body {'returns in ST0' if row.get('st0') else 'not in ST0'}")
    w = row.get("width")
    if ret in ("u8", "i8", "bool", "u16", "i16") and w == "eax" and row["shape"] not in ("fwd", "tail"):
        out.append(f"width: the fact returns {ret}, the body leaves a full-width eax")
    if ret in ("u32", "i32") or ret.endswith("*"):
        if w in ("al", "ax"):
            out.append(f"width: the fact returns {ret}, the body writes only {w}")
    if ret == "void" and row["shape"] in ("get", "addr", "this", "const", "elem", "count"):
        out.append(f"void: the fact returns nothing, the body is a {row['shape']}")
    f = row.get("facts", {})
    for i, p in enumerate(fact.get("params", [])):
        if f.get("float") and row["shape"] == "set" and i == f.get("arg") and p.get("type") not in ("f32", "f64"):
            out.append(f"param {i}: the fact says {p.get('type')}, the body stores a float")
        if row["shape"] == "set" and not f.get("float") and i == f.get("arg") and p.get("type") in ("f32", "f64"):
            out.append(f"param {i}: the fact says {p.get('type')}, the body stores it as an integer ({f['width']} bits)")
    return out


def load_facts(iface):
    import ifacegen
    out = {}
    for f in ifacegen.load(ROOT / "db"):
        if f.get("iface") == short(iface) and "slot" in f:
            out[f["slot"]] = f
    return out


# ---------------------------------------------------------------- text

def sig_text(ret, params):
    return f"{ret} ({', '.join(t for t, _ in params)})"


def shape_text(row):
    sh, f = row["shape"], row.get("facts", {})
    fo = f" +{f['field']:#x}" if "field" in f else ""
    if sh == "get":
        t = f.get("type")
        return f"get {t}{fo}" + (" (zx)" if f.get("extended") == "movzx" else " (sx)" if f.get("extended") else "")
    if sh == "set":
        return f"set {f['ptype']}{fo}" + (f" arg{f['arg']}" if f.get("arg") else "")
    if sh == "setconst":
        return f"store {f['value']}{fo}"
    if sh in ("add", "sub", "or", "and", "inc", "dec"):
        return f"{sh}{fo}" + (f" {f['value']:#x}" if isinstance(f.get("value"), int) else " arg" if "arg" in f else "")
    if sh == "const":
        v = f["value"]
        return f"const {v:#x}" if isinstance(v, int) else f"const {v}"
    if sh == "fwd":
        return f"fwd {f['via']}{fo} slot {f['slot']}"
    if sh == "tail":
        return f"tail {f['target']} {(f.get('target_name') or '')[:30]}"
    if sh == "elem":
        return f"elem{fo}[i]"
    if sh == "count":
        return f"count{fo}"
    if sh in ("addref", "release"):
        return f"{sh}{fo}"
    if sh == "other":
        return f"other {row.get('size') or '?'}B"
    return sh + fo


WIDTH_COLS = 159


def row_text(row, prop, fact, note=None):
    """One slot's line (under 160 columns): slot, shape, argument words, eax width, the fact or the proposal, the
    thunk and the body (`ours` when db/status says it is reimplemented), its name; a finding or a disagreement on
    the next line."""
    if row["shape"] == "pure":
        return f"  [{row['slot']:3}] pure"
    shape = shape_text(row)
    words = "?" if row.get("words") is None else row["words"]
    left = f"  [{row['slot']:3}] {shape:24.24} w{words} {row.get('width') or '?':3}"
    if fact:
        sig = f"fact {fact['name']}: {sig_text(fact.get('ret'), [(p.get('type'), '') for p in fact.get('params', [])])}"
    elif prop:
        sig = f"new  {prop[0]}: {sig_text(prop[1], prop[2])}"
    else:
        sig = ""
    owner = "ours " if row.get("owner") == "ours" else ""
    tail = f"{row['kind']} {row['body']} {owner}{row.get('name') or ''}"
    line = f"{left} {sig:44.44} {tail}"[:WIDTH_COLS]
    if note:
        line += "\n" + ("        !! " + "; ".join(note))[:WIDTH_COLS]
    return line


# ---------------------------------------------------------------- main

def parse_slots(spec, n):
    if not spec:
        return 0, n - 1
    a, _, b = spec.partition("-")
    return int(a), min(int(b or a), n - 1)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("name", help="a class or an interface (cFoo, ns::cFoo)")
    ap.add_argument("--face", type=lambda s: int(s, 0), help="the vtable at this subobject offset only")
    ap.add_argument("--slots", help="a range, e.g. 3-48")
    ap.add_argument("--facts", metavar="OUT", help="write tentative facts in the annotate --apply format")
    ap.add_argument("--json", action="store_true", help="one JSON object per slot instead of text")
    args = ap.parse_args(argv)

    classes = {c["name"]: c for c in tsdb.jsonl("classes.jsonl")}
    name, similar = tsdb.resolve_class(args.name, classes)
    if not name:
        sys.exit(f"no single class {args.name}; candidates: {similar[:12]}")
    img = Image()

    # (class, face offset, interface or None) to digest
    if is_interface(name, classes) and args.face is None:
        faces = [(c, off, name) for c, off in implementers(name, classes)]
        if not faces:
            sys.exit(f"{name}: no implementer's face found (give a class and --face)")
    else:
        known = iface_faces(name, classes)
        offs = [args.face] if args.face is not None else [v["offset"] for v in classes[name]["vftables"]]
        faces = [(name, o, known.get(o)) for o in offs]
        if args.face is not None and not any(v["offset"] == args.face for v in classes[name]["vftables"]):
            sys.exit(f"{name} has no vtable at +{args.face}: " + ", ".join(f"+{v['offset']} ({len(v['entries'])} slots)"
                                                                        for v in classes[name]["vftables"]))

    fact_file = {"methods": {}}
    report = []
    by_iface = defaultdict(list)
    for cls, off, iface in faces:
        vt = next(v for v in classes[cls]["vftables"] if v["offset"] == off)
        by_iface[iface].append((cls, off, vt))

    for iface, group in by_iface.items():
        existing = load_facts(iface) if iface else {}
        per_class = []
        for cls, off, vt in group:
            released = released_fields(img, cls, classes)
            rows = digest_face(img, cls, off, vt["entries"], released)
            fh, why = header_fields(cls)
            fg = ghidra_fields(cls)
            per_class.append((cls, off, vt, rows, fh, fg, why))
        # the base-most implementer names; the others must agree on the signature
        cls0, off0, vt0, rows0, fh0, fg0, why0 = per_class[0]
        n = min(len(p[3]) for p in per_class)
        if iface and iface in classes:
            own = next((v for v in classes[iface]["vftables"] if v["offset"] == 0), None)
            if own:
                n = min(n, len(own["entries"]))
        lo, hi = parse_slots(args.slots, n)
        taken = {s: f["name"] for s, f in existing.items()}
        props = propose(rows0[:n], fh0, fg0, taken)
        agreed = {}
        disagree = {}
        for s, p in props.items():
            why = [f"{short(cls)}: {shape_text(rows[s])}" for cls, off, vt, rows, fh, fg, _ in per_class[1:]
                   if not agrees(p, rows[s], fh, fg)]
            if why:
                disagree[s] = why
            else:
                agreed[s] = p
        settled = Counter()
        findings = {}
        for s in range(n):
            r = rows0[s]
            settled["other" if r["shape"] in ("other", "pure") else
                    "forward" if r["shape"] in ("fwd", "tail") else "settled"] += 1
            if s in existing and r["shape"] != "pure":
                bad = fact_findings(existing[s], r)
                if bad:
                    findings[s] = bad

        title = (f"{iface or '(no interface)'}: " if iface else "") + \
            "; ".join(f"{c} +{o} ({v['rva']}, {len(v['entries'])} slots)" for c, o, v, *_ in per_class)
        if args.json:
            for cls, off, vt, rows, *_ in per_class:
                for r in rows[lo:hi + 1]:
                    out = dict(r)
                    out["iface"] = iface
                    if cls == cls0 and r["slot"] in props:
                        out["proposed"] = {"name": props[r["slot"]][0], "ret": props[r["slot"]][1],
                                           "params": props[r["slot"]][2], "agreed": r["slot"] in agreed}
                    if r["slot"] in existing and cls == cls0:
                        out["fact"] = {k: existing[r["slot"]][k] for k in ("name", "ret", "params")}
                        out["findings"] = findings.get(r["slot"], [])
                    print(json.dumps(out))
        else:
            print(title)
            if why0:
                print(f"  (header names: {why0})")
            print(f"  shapes: {settled['settled']} settled, {settled['forward']} forwards / tail jumps, "
                  f"{settled['other']} other, of {n}; {len(existing)} slots have facts, "
                  f"{len(set(agreed) - set(existing))} new facts proposed"
                  + (f", {len(findings)} facts disagree with their bodies" if findings else ""))
            for s in range(lo, hi + 1):
                note = findings.get(s) or ([f"implementers differ: {'; '.join(disagree[s])}"]
                                           if s in disagree and s not in existing else None)
                print(row_text(rows0[s], agreed.get(s) if s not in existing else None, existing.get(s), note))
                for cls, off, vt, rows, *_ in per_class[1:]:
                    if s < len(rows) and rows[s]["body"] != rows0[s]["body"]:
                        print(("        " + f"{short(cls)}: " + row_text(rows[s], None, None).strip()[6:])[:WIDTH_COLS])
        if args.facts and iface:
            group_name = short(cls0)  # the facts file of the class that names the slots (db/methods/<class>.jsonl)
            for s in range(lo, hi + 1):
                if s in existing or s not in agreed:
                    continue
                fact_file["methods"].setdefault(group_name, []).append(fact_entry(iface, cls0, off0, s, agreed[s]))
    if args.facts:
        Path(args.facts).parent.mkdir(parents=True, exist_ok=True)
        Path(args.facts).write_text(json.dumps(fact_file, indent=1) + "\n", encoding="utf-8")
        print(f"wrote {sum(len(v) for v in fact_file['methods'].values())} facts to {args.facts}", file=sys.stderr)


if __name__ == "__main__":
    main()
