#!/usr/bin/env python3
"""Argument-count check: vtable calls in our source, and method facts, whose stack words disagree with what the real
callee in the image pops (its `ret N`).

  tools/py -I tools/aritycheck.py calls RUN.txt... [--rev REV | --root DIR]   # calls the traced runs saw
  tools/py -I tools/aritycheck.py facts                                       # db/methods facts vs implementers
  tools/py -I tools/aritycheck.py nested [RUN.txt...] [--rev REV]             # the bug's shape, a reading queue
  tools/py -I tools/aritycheck.py all RUN.txt... [--rev REV]                  # the three
  options: --all (also the ok / unknown lines), --json FILE (every row)

Why: the original pushes an outer call's arguments before it makes an inner call (`push 1; call [inner]; push eax;
call [outer]`), and a lane that reads the pushes as the inner call's gets `RawSlot<10>(t, RawSlot<6>(o, 1u))` where
the original is `RawSlot<10>(t, RawSlot<6>(o), 1u)`. Total pops balance, so the /O2 build works by its stack layout and
the difftest's fakes (copied from the same reading) agree; another layout (TS2_SLOTTRACE, TS2_ESPCHECK) crashes. The
callee's `ret N` decides (docs/lane/understand.md). tools/slotarity.py checks the same from the source alone, with the
receiver's class from declared types or inference; this tool takes the receivers a traced game run saw.

calls: the runs are ts2slottrace-*.txt files of a TS2_SLOTTRACE build (src/hook/slottrace.h; tools/slotrecv.py reads
them). A record's place is a line and column in the source the build was made from: pass `--rev` (a commit; its src/
is read from git) or `--root` (a tree) for that source, else this checkout's. Each record maps to one of our slot calls
(slotrecv's mapping, with this tool's own call list: slotcalls' forms, plus file-local `Call<kSlot>(obj, args...)`
templates, which slotcalls misreads). Per call and per vtable seen there, the callee is the image function at
vtable[slot]; a named view `As<ifaces::X>(p)->Name(args)` is checked the same way with the fact's slot and parameters.
  The callee's words (callee_words): thunks are followed (a body that is only `jmp target`, or `sub/add ecx, N;
  jmp target`); then every `ret` reachable from the entry (tools/stackcheck.py's decoder: conditional and direct jumps,
  a direct tail jump into another function is followed, jump tables) must agree, and N / 4 is the count. No `ret` with
  a tail jump through a pointer or a vtable (`jmp [eax+8]`): `unknown` (the target depends on the object). A plain `ret`
  (0) counts as 0 words only when the body reads no stack argument: the esp depth is tracked through push / pop /
  sub / add esp, a call's pushes are taken as its arguments (gone after it, or after the `add esp, N` that follows a
  cdecl call), a `push ebp; mov ebp, esp` frame (or an __EH_prolog-style helper's) makes [ebp+8] and up arguments;
  a read or `lea` of [esp + d] at or past the return address, or of an [ebp] argument, makes the callee `cdecl-like`
  (caller-cleaned arguments: not compared); an esp-relative access where the depth is lost (after `and esp`, an
  alloca-style helper, a join of paths with different depths) makes it `undecided`. Both are counted in the summary.
  Our words: RawSlot / VirtualCall / VirtualSlot as tools/slotarity.py sizes them (VirtualCall / VirtualSlot from the
  Fn's parameter types: 8-byte types two words, a struct by value its size; RawSlot from the arguments as the
  template deduces them); every other form (Call, PCall, file-local helpers, NarrowCall) from its arguments the same
  way; NarrowSlot<N, R, A...> from A. An argument whose size the source does not settle counts one word and makes the
  line `approximate` (exact lines are listed first). A result returned through a hidden pointer is a pushed word: it is
  in our count when the result type is a class; when that type's kind is unknown and the callee pops exactly one word
  more, the line is not reported. Receivers whose vtable is ours (in the host: a format 3 run's H lines, named through
  the run's map by tools/slotrecv.py) are checked against the facts at the slot that fit them (slotrecv.host_face: the
  database class of the same name, or the base interface the vtable is for): the callee's words are the fact's
  parameter words. They are marked `ours` and counted on their own summary line; with no fitting fact, not checked.

facts: every method fact (all have a parameter list) against each class implementing it: the fact's class at its
vtable offset, and every class with that class (or, for a fact without a class, the interface) as an RTTI base, at the
base's subobject offset plus the fact's vtable offset (slotrecv's fit). One line per (interface, slot) where some
implementer's callee pops another count; `WRONG FOR EVERY IMPLEMENTER` when no decided implementer agrees.

nested: source only. A slot call that is an argument (or the object) of another slot call, or whose result is stored
in a local the next statement passes to a slot call, where the inner call has arguments of its own. Each with the
inner callee's count when a receiver is known (from the runs given, or a fact the receiver's declared type / receiver
comment / `this` names) and whether our count agrees; mismatches first, then by subsystem.
"""
import argparse
import collections
import io
import json
import re
import subprocess
import sys
import tarfile
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import arity as A  # noqa: E402
import ifacegen  # noqa: E402
import slotarity as SA  # noqa: E402
import slotcalls as SC  # noqa: E402
import slotrecv  # noqa: E402
import stackcheck as S  # noqa: E402

PURECALL = 0x8261ba
# Every interface's first three slots (cIGZUnknown, src/gz/cIGZUnknown.h; no db/methods facts): a named view's call of
# one of them with no fact of its own.
UNKNOWN_SLOTS = {"QueryInterface": {"iface": "cIGZUnknown", "slot": 0, "name": "QueryInterface", "ret": "bool",
                                    "params": [{"type": "u32"}, {"type": "void**"}]},
                 "AddRef": {"iface": "cIGZUnknown", "slot": 1, "name": "AddRef", "ret": "u32", "params": []},
                 "Release": {"iface": "cIGZUnknown", "slot": 2, "name": "Release", "ret": "u32", "params": []}}
EIGHT_FACT = {"i64", "u64", "f64"}


# ---------------------------------------------------------------------------------------------------------- the image

class _Bytes:
    """pefile's get_data over a dict of byte blocks (MemoryImage)."""

    def __init__(self, blocks):
        self.blocks = sorted(blocks.items())

    def get_data(self, rva, n):
        for start, data in self.blocks:
            if start <= rva < start + len(data):
                return bytes(data[rva - start:rva - start + n])
        return b""


class MemoryImage(S.Image):
    """stackcheck's Image over byte blocks {rva: bytes} instead of a PE file (the tests' synthetic images). `code`:
    the blocks that are code (default: all)."""

    def __init__(self, blocks, base=0x400000, code=None):
        import capstone
        self.pe = _Bytes(blocks)
        self.base = base
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        self.cache, self.complete, self.tables, self.esp_cache, self.systems, self.call_pops_cache = {}, {}, {}, {}, {}, {}
        self.text = [(a, a + len(b)) for a, b in blocks.items() if code is None or a in code]
        self.game = None
        self.known_noreturn = set()


def ins_at(img, rva):
    return next(img.md.disasm(img.pe.get_data(rva, 16), img.base + rva), None)


def u32(img, rva):
    b = img.pe.get_data(rva, 4)
    return int.from_bytes(b, "little") if len(b) == 4 else None


MEM = re.compile(r"\[(esp|ebp)(?: ([+-]) (0x[0-9a-f]+|\d+))?\]")
IMM = r"(0x[0-9a-f]+|\d+)"


class Verdict(dict):
    """{words (int or None), state, final (rva after thunks), note}."""

    @property
    def words(self):
        return self["words"]


class Callees:
    """The words each image function pops (callee_words), memoised."""

    def __init__(self, img, rets=None):
        self.img = img
        self.rets = rets or img.rets
        self.memo = {}

    def slot_target(self, vtable, slot):
        """The function at vtable[slot] (rva), or None when the word is not code."""
        w = u32(self.img, vtable + 4 * slot)
        if w is None:
            return None
        rva = (w - self.img.base) & 0xFFFFFFFF
        return rva if self.img.is_code(rva) else None

    def follow(self, rva):
        """(final rva, chain): thunks `jmp target` and adjustor thunks `sub/add ecx, N; jmp target` followed."""
        chain = []
        for _ in range(8):
            a = ins_at(self.img, rva)
            if a is None:
                break
            target = None
            if a.mnemonic == "jmp" and re.fullmatch(r"0x[0-9a-f]+", a.op_str):
                target = int(a.op_str, 16)
            elif a.mnemonic in ("sub", "add") and re.fullmatch(r"ecx, " + IMM, a.op_str):
                b = ins_at(self.img, rva + a.size)
                if b is not None and b.mnemonic == "jmp" and re.fullmatch(r"0x[0-9a-f]+", b.op_str):
                    target = int(b.op_str, 16)
            if target is None:
                break
            nxt = (target - self.img.base) & 0xFFFFFFFF
            if not self.img.is_code(nxt) or nxt in chain or nxt == rva:
                break
            chain.append(rva)
            rva = nxt
        return rva, chain

    def at(self, vtable, slot, depth=0):
        """(target rva or None, Verdict) for slot `slot` of the vtable at `vtable`. A body that only tail-jumps through
        its own object's vtable (`mov r, [ecx]; jmp [r + off]`, `this` untouched and no adjustor on the way: the same
        vtable) takes that slot's verdict."""
        target = self.slot_target(vtable, slot)
        if target is None:
            return None, None
        v = self.words(target)
        if v.words is None and depth < 4 and not self.adjusts(target):
            off = self.self_tail(v["final"])
            if off is not None and off % 4 == 0:
                _, w = self.at(vtable, off // 4, depth + 1)
                if w is not None:
                    w = Verdict(w)
                    w["note"] = f"tail jump to this object's slot {off // 4}" + (f"; {w['note']}" if w["note"] else "")
                    return target, w
        return target, v

    def adjusts(self, rva):
        """True when the thunk chain from rva adjusts `this` (sub / add ecx)."""
        for _ in range(8):
            a = ins_at(self.img, rva)
            if a is None or a.mnemonic != "jmp" and not (a.mnemonic in ("sub", "add") and a.op_str.startswith("ecx,")):
                return False
            if a.mnemonic in ("sub", "add"):
                return True
            try:
                rva = (int(a.op_str, 16) - self.img.base) & 0xFFFFFFFF
            except ValueError:
                return False
        return False

    def self_tail(self, rva):
        """off when the body at rva is `mov r, dword ptr [ecx]; jmp dword ptr [r + off]`, else None."""
        a = ins_at(self.img, rva)
        m = a and re.fullmatch(r"(e[a-d]x|e[sd]i), dword ptr \[ecx\]", a.op_str) if a and a.mnemonic == "mov" else None
        if not m:
            return None
        b = ins_at(self.img, rva + a.size)
        if b is None or b.mnemonic != "jmp":
            return None
        n = re.fullmatch(r"dword ptr \[%s(?: \+ (0x[0-9a-f]+|\d+))?\]" % m.group(1), b.op_str)
        return int(n.group(1) or "0", 0) if n else None

    def words(self, rva):
        if rva not in self.memo:
            self.memo[rva] = self._words(rva)
        return self.memo[rva]

    def _words(self, rva):
        final, chain = self.follow(rva)
        v = Verdict(words=None, state="", final=final, note="thunk " + " -> ".join(f"0x{c:x}" for c in chain)
                    if chain else "")
        if final == PURECALL:
            v["state"] = "purecall"
            return v
        rets = set(self.rets(final))
        if len(rets) > 1:
            v["state"] = "mixed rets " + "/".join(str(r) for r in sorted(rets))
            return v
        if not rets:
            v["state"] = "tail jump through a pointer" if self.tail_indirect(final) else "no ret found"
            return v
        n = rets.pop()
        if n % 4:
            v["state"] = f"ret {n} (not whole words)"
            return v
        if n == 0:
            reads = self.reads_stack_args(final)
            if reads is True:
                v["state"] = "cdecl-like (plain ret, reads stack arguments)"
                return v
            if reads is None:
                v["state"] = "undecided (plain ret, stack depth lost)"
                return v
        v["words"], v["state"] = n // 4, "ret"
        if self.tail_indirect(final):
            v["note"] = (v["note"] + "; " if v["note"] else "") + "also a tail jump through a pointer"
        return v

    def tail_indirect(self, rva):
        ins = self.img.instructions(rva)
        return any(i.mnemonic == "jmp" and not re.fullmatch(r"0x[0-9a-f]+", i.op_str) and "*4" not in
                   i.op_str.replace(" ", "") for i in ins.values())

    def reads_stack_args(self, rva):
        """True: the body reads (or takes the address of) a stack argument; False: it reads none; None: an
        esp-relative access where the depth was lost. Addresses in order; after a ret / jmp, the depth a forward
        branch to the address recorded (else lost)."""
        ins = self.img.instructions(rva)
        order = sorted(ins)
        # state: depth (bytes below the return address; None: lost), pending pushes since the last call, the ebp
        # offset at and above which an [ebp + d] is an argument (None: ebp is no frame pointer)
        at = {}
        depth, pending, ebp_arg = 0, 0, None
        flow = True
        lost_access = False
        prev_end = None
        for k, a in enumerate(order):
            i = ins[a]
            if prev_end is not None and (a != prev_end or not flow):
                if a in at:
                    depth, pending, ebp_arg = at[a]
                elif not flow or a != prev_end:
                    depth, pending = None, 0
            flow = True
            m_, ops = i.mnemonic, i.op_str
            for mm in MEM.finditer(ops):
                d = int(mm.group(3), 0) * (-1 if mm.group(2) == "-" else 1) if mm.group(3) else 0
                if mm.group(1) == "esp":
                    if depth is None:
                        lost_access = True
                    elif d >= depth + 4:
                        return True
                elif ebp_arg is not None and d >= ebp_arg:
                    return True
            # depth updates
            if depth is not None:
                if m_ == "push":
                    depth += 4
                    pending += 4
                elif m_ == "pop":
                    if ops == "ebp" and ebp_arg is not None:
                        pass
                    depth -= 4
                elif m_ in ("pushal", "pushad"):
                    depth += 32
                elif m_ in ("popal", "popad"):
                    depth -= 32
                elif m_ in ("pushfd", "pushf"):
                    depth += 4
                elif m_ in ("popfd", "popf"):
                    depth -= 4
                elif re.fullmatch(r"esp, " + IMM, ops) and m_ in ("sub", "add"):
                    n = int(ops.split(", ")[1], 0)
                    depth += n if m_ == "sub" else -n
                    if m_ == "add":
                        pending = 0
                elif m_ == "mov" and ops == "ebp, esp":
                    ebp_arg = depth + 4
                elif m_ == "leave" or (m_ == "mov" and ops == "esp, ebp"):
                    depth = None if ebp_arg is None else ebp_arg - 4 - (4 if m_ == "leave" else 0)
                elif ops.startswith("esp,") or m_ in ("xchg",) and "esp" in ops:
                    depth = None
                elif m_ == "call":
                    target = None
                    if re.fullmatch(r"0x[0-9a-f]+", ops):
                        target = (int(ops, 16) - self.img.base) & 0xFFFFFFFF
                    if target is not None and self.img.is_code(target) and self.img.moves_esp(target):
                        depth = None
                        ebp_arg = 8  # __EH_prolog-style frames: [ebp+8] is the first argument
                    else:
                        nxt = ins.get(a + i.size)
                        if not (nxt is not None and nxt.mnemonic == "add" and re.fullmatch(r"esp, " + IMM, nxt.op_str)):
                            depth -= pending
                        pending = 0
            elif m_ == "mov" and ops == "ebp, esp":
                ebp_arg = None  # a frame set up where the depth is unknown
            elif m_ == "call" and re.fullmatch(r"0x[0-9a-f]+", ops):
                target = (int(ops, 16) - self.img.base) & 0xFFFFFFFF
                if self.img.is_code(target) and self.img.moves_esp(target):
                    ebp_arg = 8
            if m_ in ("ret", "retn", "int3", "hlt", "ud2") or m_ == "jmp":
                flow = False
            if m_.startswith("j"):
                try:
                    t = (int(ops, 16) - self.img.base) & 0xFFFFFFFF
                    if t > a and t not in at:
                        at[t] = (depth, pending, ebp_arg)
                except ValueError:
                    pass
            prev_end = a + i.size
        return None if lost_access else False


# ----------------------------------------------------------------------------------------------------------- our side

TSLOT_DECL = re.compile(r"[^;{}()=]*?\b(P?Call)\s*\(")


def template_slot_calls(texts):
    """{name: (slot tparam index, result tparam index or None, result default)} for file-local `Call` / `PCall`
    templates taking the slot as a template parameter (`template <int kSlot, typename R = uint32_t, typename... A> R
    Call(SlotObject object, A... args)`)."""
    out = {}
    for t in texts:
        for m in re.finditer(r"\btemplate\s*<", t):
            targs, i = SC.template_args(t, m.end() - 1)
            if not targs:
                continue
            d = TSLOT_DECL.match(t, i)
            if not d:
                continue
            ints = [k for k, p in enumerate(targs) if SC.INT_TPARAM.fullmatch(p.strip())]
            if not ints:
                continue
            r, default = None, "uint32_t"
            for k, p in enumerate(targs):
                pm = re.fullmatch(r"(?:typename|class)\s+(\w+)\s*(?:=\s*(.+))?", p.strip(), re.S)
                if pm and "..." not in p:
                    r, default = k, (pm.group(2) or "").strip() or None
                    break
            out.setdefault(d.group(1), (ints[0], r, default))
    return out


def multi_slot_helpers(texts, helpers, consts=None):
    """Names of the slot-call helpers whose body makes more than one slot call by a template parameter (each records
    at the helper's call place with its own slot, so the arguments slotcalls reads, the first call's, need not be the
    recorded one's)."""
    out = set()
    for t in texts:
        for m in re.finditer(r"\btemplate\s*<", t):
            targs, i = SC.template_args(t, m.end() - 1)
            if not targs:
                continue
            d = re.compile(r"[^;{}()=]*?\b(\w+)\s*\(").match(t, i)
            if not d or d.group(1) not in helpers:
                continue
            _, j = SC.call_args(t, d.end() - 1)
            b = re.compile(r"[\s\w]*\{").match(t, j)
            if not b:
                continue
            depth, k = 0, b.end() - 1
            while k < len(t):
                depth += {"{": 1, "}": -1}.get(t[k], 0)
                if depth == 0:
                    break
                k += 1
            tparams = [(SC.INT_TPARAM.fullmatch(p.strip()) or [None, None])[1] for p in targs]
            local = dict(consts or {})
            local.update({n: ("tparam", x) for x, n in enumerate(tparams) if n})
            inner = SC.find_calls(t[b.end() - 1:k + 1], local, helpers)
            if any(isinstance(c["slot"], tuple) for c in inner) and len({c["slot"] for c in inner}) > 1:
                out.add(d.group(1))
    return out


class Ours:
    """Our slot calls (per file) and the stack words each passes."""

    def __init__(self, root, classes_rows, facts):
        self.root = Path(root)
        files = A.source_files(self.root)
        self.aliases, self.per_file_alias = A.prepare_types(files)
        self.src = SA.Source(files, A.ENUMS)
        self.vt = SA.Vtables(classes_rows, lambda r: set())
        self.sites = SA.Sites(self.src, self.vt, facts, self.aliases, self.per_file_alias)
        self.cache, self.site_cache, self.specs, self.helpers, self.multi = {}, {}, {}, {}, {}
        # classes and structs our source defines (a member function returns one by value through a hidden pointer)
        self.records = set()
        for p in self.src.files:
            for m in re.finditer(r"\b(?:class|struct)\s+(?:__declspec\s*\([^)]*\)\s*)?(\w+)\s*(?:final\s*)?(?::[^;{]*)?\{",
                                 self.src.blank(p)):
                self.records.add(m.group(1))

    def hidden(self, ret):
        """True when a member returning `ret` returns it through a hidden pointer, False when in registers, None when
        the source does not say (arity.hidden_return, then the classes and structs our source defines)."""
        h = A.hidden_return(ret, True)
        if h is None:
            bare = re.sub(r"^(?:const\s+|struct\s+|class\s+)+", "", ret.strip()).split("::")[-1]
            if bare in self.records and bare not in A.ENUMS:
                return True
        return h

    def calls(self, rel):
        """[call dict]: pos, end (of the argument list), form, slot, obj, args (the slot's arguments), targs, line."""
        if rel in self.cache:
            return self.cache[rel]
        raw = self.src.files.get(rel)
        if raw is None:
            self.cache[rel] = None
            return None
        text = self.src.blank(rel)
        path = self.root / rel
        consts = SC.constants(path, raw)
        helpers = SC.file_helpers(path, raw)
        found = SC.find_calls(text, consts, helpers)
        tslot = template_slot_calls([raw] + SC.included(path, raw))
        self.specs[rel] = (tslot, consts)
        self.helpers[rel] = helpers
        self.multi[rel] = multi_slot_helpers([raw] + SC.included(path, raw), helpers, consts)
        out = []
        for c in found:
            if c["form"] in ("Call", "PCall") and tslot.get(c["form"]) and self._is_tslot(text, c["pos"], tslot[c["form"]], consts):
                continue
            out.append(c)
        for name, spec in tslot.items():
            for m in re.finditer(rf"\b{name}\s*<", text):
                if text[max(0, m.start() - 1)] in ":.>" or text[max(0, m.start() - 2):m.start()] == "->":
                    continue
                targs, i = SC.template_args(text, m.end() - 1)
                if not targs or len(targs) <= spec[0] or i >= len(text) or text[i] != "(":
                    continue
                slot = SC.slot_value(targs[spec[0]], consts)
                if slot is None:
                    continue
                args, _ = SC.call_args(text, i)
                if not args:
                    continue
                ret = targs[spec[1]] if spec[1] is not None and spec[1] < len(targs) else spec[2]
                out.append({"pos": m.start(), "form": name, "slot": slot, "obj": " ".join(args[0].split()),
                            "nargs": len(args) - 1, "args": args[1:], "ret": ret, "tslot": True})
        for c in out:
            c["line"] = text.count("\n", 0, c["pos"]) + 1
            c["end"] = slotrecv.call_end(text, c["pos"])
            if "ret" not in c:
                c["ret"] = self._ret(text, c)
        out.sort(key=lambda c: c["pos"])
        self.cache[rel] = out
        return out

    @staticmethod
    def _is_tslot(text, pos, spec, consts):
        j = text.find("<", pos)
        if j < 0 or text[pos:j].strip() not in ("Call", "PCall"):
            return False
        targs, _ = SC.template_args(text, j)
        return bool(targs) and len(targs) > spec[0] and SC.slot_value(targs[spec[0]], consts) is not None

    @staticmethod
    def _ret(text, c):
        """The result type text of a Call<R>(obj, N, ...) / NarrowSlot / RawSlot call, else None."""
        j = c["pos"] + len(re.match(r"\w+", text[c["pos"]:]).group())
        rest = text[j:j + 400]
        if c["form"] in ("Call", "PCall"):
            if rest.lstrip().startswith("<"):
                targs, _ = SC.template_args(text, text.index("<", j))
                return targs[0] if targs else None
            return "uint32_t"
        if c["form"] == "RawSlot":
            targs, _ = SC.template_args(text, text.index("<", j))
            return targs[1] if targs and len(targs) > 1 else "uint32_t"
        return None

    def _sites(self, rel):
        if rel not in self.site_cache:
            self.site_cache[rel] = {s["pos"]: s for s in self.sites.find(rel)}
        return self.site_cache[rel]

    def arg_bytes(self, e, rel, pos):
        """(lo, hi) bytes of one argument expression (by value, as a template deduces it)."""
        e2 = SA.split_parens(e)
        m = re.match(r"(P?Call)\s*<", e2)
        if m:  # a nested Call<...>(...): its result type (RawSlot / VirtualCall are slotarity's)
            targs, j = SC.template_args(e2, m.end() - 1)
            if targs and j < len(e2) and e2[j] == "(" and SC.call_args(e2, j)[1] == len(e2):
                tslot, consts = self.specs.get(rel, ({}, {}))
                spec = tslot.get(m.group(1))
                if spec and len(targs) > spec[0] and SC.slot_value(targs[spec[0]], consts) is not None:
                    ret = targs[spec[1]] if spec[1] is not None and spec[1] < len(targs) else spec[2]
                else:
                    ret = targs[0]
                if ret:
                    return self.sites.type_bytes(ret)
        m = re.match(r"((?:std::)?(?:u?int(?:8|16|32|64)_t|uintptr_t|size_t|float|double|bool|char|int|unsigned|"
                     r"long|short|BYTE|WORD|DWORD))\s*\(", e2)
        if m and SC.call_args(e2, m.end() - 1)[1] == len(e2):  # a functional cast: uint32_t(value)
            return self.sites.type_bytes(m.group(1))
        return self.sites.arg_bytes(e, rel, pos)

    def words(self, rel, c):
        """{lo, hi (bytes; hi None: unbounded), approx, hidden (True / False / None: unknown kind), how}."""
        def unknown(how):
            return {"lo": None, "hi": None, "approx": True, "hidden": None, "how": how, "cdecl": False}

        args = c.get("args")
        if any(re.search(r"\.\.\.\s*$", a) for a in args or ()):
            return unknown("a pack expansion (its count is the instantiation's)")
        tparams = self.template_params(rel, c["pos"])
        s = self._sites(rel).get(c["pos"]) if c["form"] in ("RawSlot", "VirtualCall", "VirtualSlot") else None
        if s is not None:
            lo, hi, how = self.sites.want(s)
            ret = s.get("ret") if s["form"] == "RawSlot" else (s["fn"][1] if s.get("fn") else None)
            if lo is not None and ret is not None and ret.strip() in tparams:
                # a template parameter's result: its kind is the instantiation's; want() may have counted a hidden
                # pointer from a same-named alias elsewhere
                if A.hidden_return(ret, True):
                    lo, hi = lo - 4, (None if hi is None else hi - 4)
                return {"lo": lo, "hi": hi, "approx": hi != lo, "hidden": None, "how": how, "cdecl": how == "cdecl"}
            if lo is not None:
                # want() counted a hidden result pointer (the result type's kind is known when it answers)
                return {"lo": lo, "hi": hi, "approx": hi != lo, "hidden": False, "how": how, "cdecl": how == "cdecl"}
            if s["form"] != "RawSlot":
                return unknown(how)
        h = self.helpers.get(rel, {}).get(c["form"])
        if h is not None and c["form"] != "RawSlot":
            if c["form"] in self.multi.get(rel, ()):
                return unknown(f"helper {c['form']} makes several slot calls (which one ran is not recorded)")
            return self.helper_words(rel, c, h)
        if c["form"] == "NarrowSlot":
            text = self.src.blank(rel)
            targs, _ = SC.template_args(text, text.index("<", text.index("NarrowSlot", c["pos"])))
            lo = hi = 0
            for t in targs[2:]:
                x, y = self.sites.type_bytes(t)
                lo += x
                hi = None if hi is None or y is None else hi + y
            return {"lo": lo, "hi": hi, "approx": hi != lo, "hidden": False, "how": "NarrowSlot types", "cdecl": False}
        if args is None:
            return unknown("arguments not read")
        lo = hi = 0
        for a in args:
            x, y = self.arg_bytes(a, rel, c["pos"])
            lo += x
            hi = None if hi is None or y is None else hi + y
        ret = (c.get("ret") or "").strip()
        hidden = None if ret in tparams else self.hidden(ret) if ret else False
        if hidden:
            lo += 4
            hi = None if hi is None else hi + 4
        return {"lo": lo, "hi": hi, "approx": hi != lo, "hidden": hidden, "how": f"{len(args)} argument(s)",
                "cdecl": False}

    def template_params(self, rel, pos):
        """Names of the template parameters of the template definition the call is in ({} outside one): the last
        `template <...>` before pos, unless a top-level `}` (a column-0 brace) closes a definition in between."""
        text = self.src.blank(rel)
        last = None
        for m in re.finditer(r"\btemplate\s*<", text[:pos]):
            last = m
        if last is None:
            return set()
        if re.search(r"\n\}", text[last.end():pos]):
            return set()
        targs, _ = SC.template_args(text, last.end() - 1)
        out = set()
        for p in targs or ():
            pm = re.search(r"(\w+)\s*(?:=.*)?$", p.strip(), re.S)
            if pm:
                out.add(pm.group(1))
        return out

    def helper_words(self, rel, c, h):
        """Words a file-local slot-call helper passes on to its slot: its inner call's arguments, a pack parameter
        expanded to the caller's arguments in its place, a parameter to the caller's argument at that place (sized by
        the caller's expression), anything else of the helper's own one word (approximate)."""
        args = c.get("args") or []
        params = [p for k, p in enumerate(h["params"]) if k != h["obj_param"]]
        if h["inner"] is None:
            return {"lo": None, "hi": None, "approx": True, "hidden": None, "how": f"helper {c['form']} not read",
                    "cdecl": False}
        lo = hi = 0
        approx = False
        for t in h["inner"]:
            t = t.strip()
            pm = re.fullmatch(r"(\w+)\s*\.\.\.", t)
            if h["pack"] and pm and pm.group(1) == h["pack"]:
                k = params.index(h["pack"]) if h["pack"] in params else len(params) - 1
                vals = args[k:]
            elif t in params:
                k = params.index(t)
                vals = args[k:k + 1]
                if not vals:  # a defaulted parameter the caller left out
                    approx = True
                    lo += 4
                    hi = None if hi is None else hi + 4
                    continue
            else:
                approx = True
                lo += 4
                hi = None if hi is None else hi + 4
                continue
            for a in vals:
                x, y = self.arg_bytes(a, rel, c["pos"])
                lo += x
                hi = None if hi is None or y is None else hi + y
        return {"lo": lo, "hi": hi, "approx": approx or hi != lo, "hidden": None if approx else False,
                "how": f"helper {c['form']}: {len(h['inner'])} inner argument(s)", "cdecl": False}


class TraceSource(slotrecv.Source):
    """slotrecv's record -> call mapping over this tool's call list (Ours.calls)."""

    def __init__(self, ours):
        super().__init__(None, ours.root)
        self.ours = ours

    def file(self, rel):
        if rel not in self.cache:
            text = self.ours.src.files.get(rel)
            calls, views = [], []
            if text is not None:
                for c in self.ours.calls(rel) or []:
                    calls.append((c["pos"], c["end"], c))
                blank = self.ours.src.blank(rel)
                for m in slotrecv.VIEW_CALL.finditer(blank):
                    targs, j = SC.template_args(blank, m.end() - 1)
                    if targs and j < len(blank) and blank[j] == "(":
                        _, end = SC.call_args(blank, j)
                        views.append((m.start(), end, targs[0].strip().split("::")[-1]))
            self.cache[rel] = (text, calls, views)
        return self.cache[rel]

    def view_call(self, rel, line, col):
        """(name, args, pos) of `As<X>(p)->Name(args)` whose As starts at line:col, else None."""
        text = self.ours.src.blank(rel)
        at = slotrecv.offset_of(text, line, col)
        if at is None:
            return None
        m = slotrecv.VIEW_CALL.match(text, at)
        if not m:
            return None
        targs, j = SC.template_args(text, m.end() - 1)
        _, end = SC.call_args(text, j)
        n = re.compile(r"\s*->\s*(\w+)\s*\(").match(text, end)
        if not n:
            return None
        args, _ = SC.call_args(text, n.end() - 1)
        return n.group(1), args or [], at


# ----------------------------------------------------------------------------------------------------------- the db

def load_classes(db):
    with open(Path(db) / "classes.jsonl", encoding="utf-8") as f:
        return [json.loads(line) for line in f if line.strip()]


def load_facts(db):
    return [f for f in ifacegen.load(Path(db)) if "slot" in f and "params" in f and "alias_of" not in f
            and "extends" not in f]


def fact_words(f):
    """Stack words a fact's method passes (with a hidden result pointer for a struct returned by value)."""
    n = sum(2 if p.get("type") in EIGHT_FACT else 1 for p in f["params"])
    r = f.get("cpp_ret") or f.get("ret") or "void"
    if re.match(r"\s*(?:struct|class)\s+\w", r) and "*" not in r and "&" not in r:
        n += 1
    return n


def vtable_names(rows):
    """{vtable rva: 'Class' or 'Class@off'}."""
    out = {}
    for c in rows:
        for vt in c.get("vftables", []):
            out.setdefault(int(vt["rva"], 16), c["name"] + (f"@{vt['offset']}" if vt.get("offset") else ""))
    return out


def implementers(fact, rows):
    """[(class label, vtable rva)] implementing a fact: its class at its vtable offset, and each class with that
    class (or the interface, for a fact without a class) as an RTTI base at base offset + the fact's offset."""
    k = fact.get("class") or fact["iface"]
    v = fact.get("vtable", 0)
    out = []
    for c in rows:
        want = set()
        if slotrecv.same_name(c["name"], k):
            want.add(v)
        offs = c.get("base_offsets") or []
        for i, b in enumerate(c.get("bases", [])):
            if slotrecv.same_name(b, k) and i < len(offs) and offs[i] is not None:
                want.add(v + offs[i])
        for vt in c.get("vftables", []):
            if vt.get("offset", 0) in want:
                out.append((c["name"] + (f"@{vt['offset']}" if vt.get("offset") else ""), int(vt["rva"], 16)))
    return out


# -------------------------------------------------------------------------------------------------------- the reports

def subsystem(rel):
    return slotrecv.subsystem(rel)


def source_line(ours, rel, line):
    raw = ours.src.files.get(rel) or ""
    lines = raw.split("\n")
    return lines[line - 1].strip() if 0 < line <= len(lines) else ""


def compare(ours_w, callee):
    """'ok' / 'mismatch' / 'hidden' (one more word, a result of unknown kind) / 'unknown'."""
    if callee.words is None or ours_w["lo"] is None:
        return "unknown"
    if ours_w.get("cdecl"):
        return "ok" if callee.words == 0 else "mismatch"
    mine = ours_w["lo"] // 4
    if mine == callee.words:
        return "ok"
    if ours_w.get("hidden") is None and callee.words == mine + 1:
        return "hidden"
    return "mismatch"


STALE_MIN, STALE_SHARE = 3, 0.1


def read_checked_runs(runs, src, ours):
    """slotrecv.read_runs, without the files of a run whose records do not fit the source given (a run built from
    another version of the file: its places would map to the wrong calls). A file is stale in a run when at least
    STALE_MIN of its records, and STALE_SHARE of them, land on a call with another slot or where the source has no
    view (multi-slot helpers excepted). Returns (places, counts, [(run, file, bad, total)])."""
    places, counts, stale = collections.defaultdict(lambda: collections.defaultdict(set)), {}, []
    for p in runs:
        name = Path(p).stem
        recs, counts[name] = slotrecv.read_run(p)
        per = collections.defaultdict(lambda: [0, 0])
        for (rel, line, col, slot), rvas in recs.items():
            if not rel.startswith("src/"):
                continue
            kind, detail = src.site(rel, line, col, slot)
            per[rel][1] += 1
            if kind == "finding" and ("reads slot" in detail or "has no As<" in detail) and not any(
                    f"source's {h} here" in detail for h in ours.multi.get(rel, ())):
                per[rel][0] += 1
        bad = {rel for rel, (b, n) in per.items() if b >= STALE_MIN and b >= STALE_SHARE * n}
        stale += [(name, rel, per[rel][0], per[rel][1]) for rel in sorted(bad)]
        for key, rvas in recs.items():
            if key[0] in bad:
                continue
            for rva in rvas:
                places[key][rva].add(name)
    return places, counts, stale


def run_calls(runs, ours, callees, rows, facts):
    """[row] per (call, vtable) the runs saw; and counts."""
    src = TraceSource(ours)
    places, counts, stale = read_checked_runs(runs, src, ours)
    names = vtable_names(rows)
    host_classes = slotrecv.Classes(rows)
    by_name = collections.defaultdict(list)
    for f in facts:
        by_name[(f["iface"], f["name"])].append(f)
    out, stats = [], collections.Counter()
    stats.ours = collections.Counter()  # receivers of our own classes: their own count
    misses = stats.misses = []  # records this report could not check, for --all
    stats.stale = stale
    seen = set()
    for (rel, line, col, slot), rvas in sorted(places.items()):
        if not rel.startswith("src/"):
            continue
        kind, detail = src.site(rel, line, col, slot)
        if kind == "finding":
            stats["record not mapped to a call"] += len(rvas)
            misses.append(f"{rel}:{line}:{col} slot {slot}: {detail}")
            continue
        if kind == "view":
            iface, vl, vc = detail
            vcall = src.view_call(rel, vl, vc)
            fs = by_name.get((iface, vcall[0]), []) if vcall else []
            if vcall and not fs and vcall[0] in UNKNOWN_SLOTS:
                fs = [UNKNOWN_SLOTS[vcall[0]]]
            if not vcall or len({f["slot"] for f in fs}) != 1:
                stats["view without one named call after it"] += len(rvas)
                misses.append(f"{rel}:{vl}:{vc} As<{iface}>: " + ("no `->Name(` after it" if not vcall else
                                                                  f"{len(fs)} fact(s) named {vcall[0]}"))
                continue
            f = fs[0]
            c = {"pos": vcall[2], "form": f"As<{iface}>->{vcall[0]}", "slot": f["slot"], "line": vl,
                 "args": vcall[1]}
            w = {"lo": 4 * fact_words(f), "hi": 4 * fact_words(f), "approx": False, "hidden": False, "how": "fact",
                 "cdecl": False}
            col_out = vc
        else:
            c, cl, col_out = detail
            w = ours.words(rel, c)
        for rva in rvas:
            key = (rel, c["pos"], c["slot"], rva)
            if key in seen:
                continue
            seen.add(key)
            if isinstance(rva, slotrecv.HostVtable):
                row = ours_call(rel, c, col_out, w, rva, facts, host_classes, stats.ours)
                if row:
                    out.append(dict(row, source=source_line(ours, rel, c["line"])))
                continue
            target, v = callees.at(rva, c["slot"])
            if target is None:
                stats["vtable slot not code"] += 1
                continue
            verdict = compare(w, v)
            stats[verdict] += 1
            if v.words is None:
                stats["callee " + v["state"].split(" (")[0]] += 1
            if verdict != "unknown" and w["approx"]:
                stats[verdict + " (approximate)"] += 1
            out.append({"file": rel, "line": c["line"], "col": col_out, "slot": c["slot"], "form": c["form"],
                        "class": names.get(rva, f"?{rva:x}"), "vtable": f"0x{rva:x}", "callee": f"0x{target:x}",
                        "callee_final": f"0x{v['final']:x}", "callee_words": v.words, "callee_state": v["state"],
                        "ours": None if w["lo"] is None else w["lo"] // 4, "ours_how": w["how"],
                        "approx": bool(w["approx"]), "verdict": verdict, "subsystem": subsystem(rel),
                        "source": source_line(ours, rel, c["line"])})
    return out, stats, counts


class FactCallee(dict):
    """A host receiver's callee as the fact for its slot declares it: words from the parameter list (fact_words)."""

    def __init__(self, words, state):
        super().__init__(state=state, final=0)
        self.words = words


def ours_call(rel, c, col_out, w, hv, facts, classes, counter):
    """The row of a call whose receiver was one of our own classes (a host vtable the run's map named): checked as
    slotrecv checks it (host_face), its callee's words those of the facts at the slot that fit it, when they agree."""
    cls, face = slotrecv.host_face(hv, classes)
    fs = [f for f in facts if f["slot"] == c["slot"] and slotrecv.fits(f, cls, face, classes) is not None]
    if not fs:
        counter["no fact"] += 1
        return None
    counts = sorted({fact_words(f) for f in fs})
    names = "/".join(sorted({f"{f['iface']}::{f['name']}" for f in fs}))
    v = FactCallee(counts[0], "ours: fact " + names) if len(counts) == 1 else \
        FactCallee(None, "ours: facts disagree (" + names + ")")
    verdict = compare(w, v)
    counter[verdict] += 1
    return {"file": rel, "line": c["line"], "col": col_out, "slot": c["slot"], "form": c["form"],
            "class": f"{slotrecv.ours_name(hv)} (ours)", "vtable": hv.symbol, "callee": "fact", "callee_final": "0x0",
            "callee_words": v.words, "callee_state": v["state"], "ours": None if w["lo"] is None else w["lo"] // 4,
            "ours_how": w["how"], "approx": bool(w["approx"]), "verdict": verdict, "subsystem": subsystem(rel),
            "receiver": "ours"}


def fn_names():
    try:
        return {int(n["rva"], 16): n["name"] for n in map(json.loads, open(ROOT / "db/names.jsonl", encoding="utf-8"))}
    except OSError:
        return {}


def print_calls(rows, stats, counts, every=False, names=None):
    names = names or {}
    bad = [r for r in rows if r["verdict"] == "mismatch"]
    bad.sort(key=lambda r: (r["approx"], r["subsystem"], r["file"], r["line"], r["col"]))
    for r in bad + ([r for r in rows if r["verdict"] != "mismatch"] if every else []):
        tag = "MISMATCH" if r["verdict"] == "mismatch" else r["verdict"]
        if r["verdict"] == "mismatch" and r["approx"]:
            tag += " approximate"
        if r.get("receiver") == "ours":
            tag += " ours"
        callee = int(r["callee_final"], 16)
        cw = "?" if r["callee_words"] is None else r["callee_words"]
        print(f"{r['file']}:{r['line']}:{r['col']} slot {r['slot']} {tag}: {r['class']} callee {r['callee_final']} "
              f"{names.get(callee, '')} pops {cw} word(s) ({r['callee_state']}), ours {r['ours']} ({r['ours_how']})"
              f"\n    {r['source'][:160]}")
    if every:
        for m in getattr(stats, "misses", ()):
            print(f"not checked: {m}")
    mine = [r for r in rows if r.get("receiver") == "ours"]
    rows = [r for r in rows if r.get("receiver") != "ours"]
    bad = [r for r in bad if r.get("receiver") != "ours"]
    exact = sum(1 for r in bad if not r["approx"])
    sites = {(r["file"], r["line"], r["col"], r["slot"]) for r in rows}
    print(f"calls: {len(sites)} call site(s), {len(rows)} (call, vtable) pair(s): {stats['ok']} ok, "
          f"{len(bad)} mismatch(es) ({exact} exact, {len(bad) - exact} approximate), {stats['hidden']} one more word "
          f"with a result of unknown kind (hidden pointer, not reported), {stats['unknown']} unknown")
    for k in sorted(stats):
        if k.startswith("callee ") or k.startswith("record") or k.startswith("view") or k.startswith("vtable"):
            print(f"  {k}: {stats[k]}")
    for run, rel, b, n in getattr(stats, "stale", ()):
        print(f"  skipped {rel} in run {run}: {b} of its {n} records do not fit this source (built from another "
              f"version of the file: pass the build's commit with --rev, or its tree with --root)")
    oc = getattr(stats, "ours", collections.Counter())
    print(f"  receivers of our own classes (host vtables; the callee's words from the fact at the slot): "
          f"{len(mine)} (call, class) pair(s): {oc['ok']} ok, {oc['mismatch']} mismatch(es), {oc['hidden']} hidden, "
          f"{oc['unknown']} unknown; {oc['no fact']} with no fact (not checked)")
    refused = sum(c.get("host_refused", 0) for c in counts.values())
    if refused:
        print(f"  host records refused (a run without its map, or another build's: tools/slotrecv.py report names "
              f"them): {refused}")
    foreign = sum(c.get("foreign", 0) for c in counts.values())
    print(f"  receivers outside the image and the host (not recorded, outside this report): {foreign} call(s) "
          f"counted by the runs")


def run_facts(facts, rows, callees):
    """[row] per (iface, slot): the fact's words, agreeing and disagreeing implementers."""
    by = collections.defaultdict(list)
    for f in facts:
        by[(f["iface"], f["slot"])].append(f)
    out = []
    for (iface, slot), fs in sorted(by.items()):
        for f in fs:
            want = fact_words(f)
            agree, disagree, unknown = [], [], []
            for label, vt in implementers(f, rows):
                t, v = callees.at(vt, slot)
                if t is None:
                    continue
                if v.words is None:
                    if v["state"] != "purecall":
                        unknown.append((label, v["state"]))
                elif v.words == want or (v.words == want + 1 and f.get("ret") not in ("void",) and
                                         (f.get("cpp_ret") or "").startswith("struct")):
                    agree.append(label)
                else:
                    disagree.append((label, v.words, v["final"]))
            out.append({"iface": iface, "slot": slot, "name": f["name"], "fact_words": want,
                        "class": f.get("class"), "vtable": f.get("vtable", 0), "tentative": bool(f.get("tentative")),
                        "agree": agree, "disagree": disagree, "unknown": unknown,
                        "every": bool(disagree) and not agree,
                        "where": f.get("_where", "")})
    return out


def print_facts(rows, every=False, names=None):
    names = names or {}
    bad = [r for r in rows if r["disagree"]]
    bad.sort(key=lambda r: (not r["every"], r["iface"], r["slot"]))
    for r in bad + ([r for r in rows if not r["disagree"]] if every else []):
        tag = "WRONG FOR EVERY IMPLEMENTER" if r["every"] else ("disagree" if r["disagree"] else "ok")
        dis = ", ".join(f"{c} pops {w} (0x{rva:x} {names.get(rva, '')})".replace(" )", ")")
                        for c, w, rva in r["disagree"][:6])
        more = f" +{len(r['disagree']) - 6} more" if len(r["disagree"]) > 6 else ""
        agr = ", ".join(r["agree"][:4]) + (f" +{len(r['agree']) - 4} more" if len(r["agree"]) > 4 else "")
        print(f"{r['iface']}::{r['name']} slot {r['slot']} {tag}: fact {r['fact_words']} word(s)"
              f"{' (tentative)' if r['tentative'] else ''} [{r['where']}]; disagree: {dis}{more}"
              + (f"; agree: {agr}" if r["agree"] else ""))
    impl = sum(1 for r in rows if r["agree"] or r["disagree"])
    print(f"facts: {len(rows)} fact(s), {impl} with a decided implementer, {len(bad)} with a disagreeing implementer, "
          f"{sum(1 for r in bad if r['every'])} wrong for every implementer; "
          f"{sum(1 for r in rows if not r['agree'] and not r['disagree'])} with no decided implementer")


# ---- nested

def nested_items(ours, rels):
    """[item]: inner call (with arguments) inside another slot call's arguments or object, or stored in a local the
    next statement passes to a slot call."""
    items = []
    for rel in rels:
        calls = ours.calls(rel)
        if not calls:
            continue
        text = ours.src.blank(rel)
        for inner in calls:
            if not inner.get("args"):
                continue
            outer = None
            for o in calls:
                if o is inner or not (o["pos"] < inner["pos"] < o["end"]):
                    continue
                if outer is None or o["pos"] > outer["pos"]:
                    outer = o
            if outer is not None:
                paren = text.find("(", outer["pos"] + len(re.match(r"\w+", text[outer["pos"]:]).group()))
                # skip the template argument list
                lt = text.find("<", outer["pos"])
                if 0 <= lt < paren:
                    _, after = SC.template_args(text, lt)
                    paren = text.find("(", after)
                comma = first_comma(text, paren)
                where = "object" if comma is None or inner["pos"] < comma else "argument"
                items.append({"file": rel, "inner": inner, "outer": outer, "shape": where})
                continue
            fed = fed_local(text, inner, calls)
            if fed:
                items.append({"file": rel, "inner": inner, "outer": fed[1], "shape": f"stored in {fed[0]}"})
    return items


def first_comma(text, paren):
    depth = 0
    i = paren
    while i < len(text):
        ch = text[i]
        if ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
            if depth == 0:
                return None
        elif ch == "<" and i > 0 and (text[i - 1].isalnum() or text[i - 1] == "_"):
            targs, j = SC.template_args(text, i)
            if targs is not None and re.match(r"\s*(?:\(|::|\*|>|&)", text[j:j + 3]):
                i = j
                continue
        elif ch == "," and depth == 1:
            return i
        i += 1
    return None


def fed_local(text, inner, calls):
    """(local name, the slot call of the next statement taking it) when `T name = <inner>;`, else None."""
    start = max(text.rfind(";", 0, inner["pos"]), text.rfind("{", 0, inner["pos"]), text.rfind("}", 0, inner["pos"]))
    head = text[start + 1:inner["pos"]]
    m = re.search(r"\b(\w+)\s*=\s*(?:\(\s*[\w:\s*]+\)\s*|static_cast\s*<[^>]*>\s*\(\s*)?$", head)
    if not m or "==" in head[m.start():]:
        return None
    tail = text[inner["end"]:inner["end"] + 40]
    if not re.match(r"\s*\)?\s*;", tail):
        return None
    semi = text.find(";", inner["end"])
    nxt = text.find(";", semi + 1)
    if nxt < 0:
        return None
    name = m.group(1)
    for o in calls:
        if semi < o["pos"] < nxt:
            for a in o.get("args") or []:
                if re.search(rf"(?<![\w.>]){re.escape(name)}\b", a):
                    return name, o
    return None


def receiver_fact(ours, rel, c, facts_triple):
    """A fact's words for a call whose receiver the source names (comment, declared type, this), or None."""
    by_slot, by_iface, cwf = facts_triple
    path = ours.root / rel
    how, ifaces = SC.receiver(c["obj"], ours.src.files[rel], c["pos"], path, by_iface, cwf)
    if how not in ("comment", "type", "this") or not ifaces:
        return None
    fs = [f for f in by_slot.get(c["slot"], []) if f["iface"] in ifaces and "params" in f]
    ws = {fact_words(f) for f in fs}
    if len(ws) != 1:
        return None
    f = fs[0]
    return next(iter(ws)), f"{f['iface']}::{f['name']} ({how})"


def run_nested(ours, callees, rows_classes, facts, runs=(), rels=None):
    facts_triple = SC.load_facts(ROOT / "db") if facts is None else facts
    rels = rels or sorted(p for p in ours.src.files if p.startswith("src/") and not p.endswith("game/vtable.h"))
    items = nested_items(ours, rels)
    runtime = collections.defaultdict(set)  # (rel, pos) -> {vtable}
    if runs:
        places, _ = slotrecv.read_runs(runs)
        src = TraceSource(ours)
        for (rel, line, col, slot), rvas in places.items():
            if not rel.startswith("src/") or slot < 0:
                continue
            kind, detail = src.site(rel, line, col, slot)
            if kind == "call":
                runtime[(rel, detail[0]["pos"])] |= set(rvas)
    names = vtable_names(rows_classes)
    out = []
    for it in items:
        rel, inner = it["file"], it["inner"]
        w = ours.words(rel, inner)
        mine = None if w["lo"] is None else w["lo"] // 4
        known, verdict = [], "receiver unknown"
        for rva in sorted(runtime.get((rel, inner["pos"]), ())):
            t, v = callees.at(rva, inner["slot"])
            if t is None:
                continue
            known.append(f"{names.get(rva, hex(rva))}: {'?' if v.words is None else v.words} ({v['state']})")
            vv = compare(w, v)
            if vv == "mismatch":
                verdict = "MISMATCH"
            elif vv == "ok" and verdict != "MISMATCH":
                verdict = "ok (runtime)"
        if not known:
            rf = receiver_fact(ours, rel, inner, facts_triple)
            if rf:
                known.append(f"fact {rf[1]}: {rf[0]}")
                verdict = "ok (fact)" if mine == rf[0] else "MISMATCH (fact)"
        out.append({"file": rel, "line": inner["line"], "slot": inner["slot"], "form": inner["form"],
                    "shape": it["shape"], "outer_line": it["outer"]["line"], "outer_slot": it["outer"]["slot"],
                    "ours": mine, "approx": bool(w["approx"]), "known": known, "verdict": verdict,
                    "subsystem": subsystem(rel), "source": source_line(ours, rel, inner["line"])})
    order = {"MISMATCH": 0, "MISMATCH (fact)": 1, "receiver unknown": 2, "ok (fact)": 3, "ok (runtime)": 4}
    out.sort(key=lambda r: (order.get(r["verdict"], 5), r["subsystem"], r["file"], r["line"]))
    return out


def print_nested(rows, every=False):
    shown = [r for r in rows if every or not r["verdict"].startswith("ok")]
    for r in shown:
        print(f"{r['file']}:{r['line']} {r['verdict']}: inner {r['form']} slot {r['slot']} passes {r['ours']}"
              f"{' (approximate)' if r['approx'] else ''} word(s), {r['shape']} of slot {r['outer_slot']} "
              f"(line {r['outer_line']}); callee: {'; '.join(r['known']) or '-'}\n    {r['source'][:160]}")
    c = collections.Counter(r["verdict"] for r in rows)
    print(f"nested: {len(rows)} inner call(s) with arguments: " + ", ".join(f"{v} {n}" for v, n in sorted(c.items())))


# ---------------------------------------------------------------------------------------------------------------- main

def tree_at(rev, keep):
    """A temporary directory holding src/ of commit `rev` (read from git)."""
    data = subprocess.run(["git", "-C", str(ROOT), "archive", "--format=tar", rev, "src"], capture_output=True,
                          check=True).stdout
    d = tempfile.TemporaryDirectory(prefix="aritycheck-")
    keep.append(d)
    with tarfile.open(fileobj=io.BytesIO(data)) as t:
        t.extractall(d.name)  # our own repository's archive of src/
    return Path(d.name)


def real_callees():
    rets = A.original_rets()
    return Callees(A.original_image(), rets)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    ps = {}
    for name, runs in (("calls", "+"), ("facts", None), ("nested", "*"), ("all", "*")):
        p = sub.add_parser(name)
        if runs:
            p.add_argument("runs", nargs=runs)
        p.add_argument("--db", default=str(ROOT / "db"))
        p.add_argument("--root", help="the source tree the runs were built from (default: this checkout)")
        p.add_argument("--rev", help="a commit whose src/ the runs were built from (read from git)")
        p.add_argument("--all", action="store_true", help="also the ok / unknown lines")
        p.add_argument("--json", help="write every row as JSON lines here")
        ps[name] = p
    args = ap.parse_args(argv)
    keep = []
    root = Path(args.root) if args.root else (tree_at(args.rev, keep) if args.rev else ROOT)
    rows_classes = load_classes(args.db)
    facts = load_facts(args.db)
    callees = real_callees()
    names = fn_names()
    out = []
    ours = None
    if args.cmd in ("calls", "nested", "all"):
        ours = Ours(root, rows_classes, facts)
    if args.cmd in ("calls", "all") and getattr(args, "runs", None):
        rows, stats, counts = run_calls(args.runs, ours, callees, rows_classes, facts)
        print_calls(rows, stats, counts, args.all, names)
        out += [dict(r, report="calls") for r in rows]
    if args.cmd in ("facts", "all"):
        rows = run_facts(facts, rows_classes, callees)
        print_facts(rows, args.all, names)
        out += [dict(r, report="facts") for r in rows]
    if args.cmd in ("nested", "all"):
        rows = run_nested(ours, callees, rows_classes, None, getattr(args, "runs", None) or ())
        print_nested(rows, args.all)
        out += [dict(r, report="nested") for r in rows]
    if args.json:
        with open(args.json, "w", encoding="utf-8", newline="\n") as f:
            for r in out:
                f.write(json.dumps(r, default=str) + "\n")
    for d in keep:
        d.cleanup()
    return 0


if __name__ == "__main__":
    sys.exit(main())
