#!/usr/bin/env python3
"""Method facts from what we already know: for each slot of an interface, the name our verified bodies give it and the
signature our source declares for them, checked against what the original's bodies pop (`ret N`), return in ST0 and
leave in eax. Writes the facts it can stand behind as an annotate file (tools/ghidra.py annotate --apply); lists the
slots it can't decide, and the disagreements that may be bugs in our code.

    tools/py -I tools/factgen.py cIGZDBSegmentPackedFile cGZPersistResourceManager   # these interfaces or classes
    tools/py -I tools/factgen.py --subsystem persist-dbpf --out local/factgen.json    # every interface a subsystem's
                                                                                      # classes implement
    tools/py -I tools/factgen.py --all --skip-subsystem animation --json report.json

An interface is an RTTI class other classes have as a base (tools/slotsig.py's implementers); a class nobody derives
from is handled the same way under its own name, unless it has a base at offset 0 (its slots are that base's). Per slot:

1. the bodies the implementers hold there (adjustor, vtordisp and forwarding thunks followed to their targets), which
   of them are ours (db/status: reimplemented, verified, trace-verified), and what our source declares for each (the
   hook table row's replacement, else a declaration whose comment names the RVA);
2. a fact is proposed when an ours body has a purpose name (not vfN, SlotN, sub_, FUN_, shared_vf_; not a name whose
   class is neither the implementer, one of its bases nor the interface: folded from elsewhere), every ours
   implementer that has one agrees on it, the declared stack words equal the image's `ret N` (consensus over every
   implementer), every declaration agrees on the count and float kind of the parameters and the return's kind, the
   return's kind agrees with the image (ST0 or not), and the return's width with what the original leaves in eax
   (tools/arity.py's analysis: a narrow declaration whose original loads a full word, or a 32-bit one whose original
   writes only al, is a finding). Only the implementers' own declarations count (the hook row's replacement, a
   declaration in their class chain or of the slot's name): a folded body's comments in other classes don't type it.
   The name must be a C++ identifier, and the declarations agree on pointer / integer / float for each type;
3. an existing fact always wins; a proposal that disagrees with it in name, arity or width is a finding;
4. a new interface whose name other facts already use as a pointer type (ifacegen would retype their `void *`), or
   that a `using namespace ifaces` file names, is left for a lane;
5. hand-written interfaces (a `cI*` class in src/ whose virtuals carry `// slot N` comments) are skipped and listed.

The facts are tentative, with `source: "factgen: Class::Name 0xRVA (status), N of M implementers ours and agreeing"`.
Run it after a class's virtuals are verified (docs/lane/write.md, the naming bar); apply its output with
`tools/ghidra.py annotate --apply FILE --tentative --lane LANE`, then `export --lane LANE`.
"""
import argparse
import json
import re
import sys
from collections import Counter, defaultdict, namedtuple
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import arity  # noqa: E402
import slotsig  # noqa: E402
import stackcheck as S  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
OURS = ("reimplemented", "verified", "trace-verified")
IDENT = re.compile(r"^[A-Za-z_]\w*$")
PLACEHOLDER = re.compile(r"^([Vv][Ff]\d+(_\d+)*|v?[Ss]lot\d+(_\d+)*|\w*Slot\d+(_\d+)*|sub_\w*|FUN_\w*|shared_vf_\w*|thunk_\w*|"
                         r"\w+_vf\d+\w*|vfunc\d+\w*|[Uu]nknown\d*\w*|Unk\d*\w*|func_\w*|nullsub\w*)$")
CPP_KEYWORDS = {"alignas", "alignof", "and", "asm", "auto", "bool", "break", "case", "catch", "char", "class", "const",
                "constexpr", "continue", "default", "delete", "do", "double", "else", "enum", "explicit", "export",
                "extern", "false", "float", "for", "friend", "goto", "if", "inline", "int", "long", "mutable",
                "namespace", "new", "noexcept", "not", "nullptr", "operator", "or", "private", "protected", "public",
                "register", "return", "short", "signed", "sizeof", "static", "struct", "switch", "template", "this",
                "throw", "true", "try", "typedef", "typeid", "typename", "union", "unsigned", "using", "virtual",
                "void", "volatile", "while", "xor", "int8_t", "uint8_t", "int16_t", "uint16_t", "int32_t", "uint32_t",
                "int64_t", "uint64_t"}
# C++ spellings slotsig.src_type doesn't know, as fact types.
EXTRA_TYPES = {"unsigned int": "u32", "unsigned long": "u32", "unsigned long int": "u32", "DWORD": "u32", "UINT": "u32",
               "ULONG": "u32", "uint": "u32", "long": "i32", "long int": "i32", "signed": "i32", "signed int": "i32",
               "LONG": "i32", "INT": "i32", "BOOL": "i32", "HRESULT": "i32", "BYTE": "u8", "UCHAR": "u8",
               "unsigned char": "u8", "signed char": "i8", "WORD": "u16", "USHORT": "u16", "unsigned short": "u16",
               "unsigned short int": "u16", "short": "i16", "short int": "i16", "signed short": "i16", "double": "f64",
               "__int64": "i64", "long long": "i64", "int64_t": "i64", "unsigned __int64": "u64",
               "unsigned long long": "u64", "uint64_t": "u64", "intptr_t": "i32", "uintptr_t": "u32",
               "ptrdiff_t": "i32", "WPARAM": "u32", "LPARAM": "i32", "LRESULT": "i32", "char16_t": "wchar",
               "HWND": "void*", "HANDLE": "void*", "HINSTANCE": "void*", "HMODULE": "void*", "HDC": "void*",
               "LPVOID": "void*", "PVOID": "void*", "LPCSTR": "char*", "LPSTR": "char*", "LPCWSTR": "wchar*",
               "LPWSTR": "wchar*"}
SCALAR_CPP = {"i8": "int8_t", "u8": "uint8_t", "i16": "int16_t", "u16": "uint16_t", "i32": "int32_t", "u32": "uint32_t",
              "i64": "int64_t", "u64": "uint64_t", "f32": "float", "f64": "double", "bool": "bool", "char": "char",
              "wchar": "wchar_t", "void": "void"}
FLOATS = ("f32", "f64")
NARROW_FACT = ("bool", "u8", "i8", "char", "u16", "i16", "wchar")

# One declaration's signature as a fact: name (the C++ function's), cls, ret (fact type), params [(fact type, name,
# cpp text or None)], words (stack words), narrow ((bits, signed) or None), where (path:line), why (None, or the reason
# it can't become a fact), hooked (a hook table row's replacement for the RVA, not a comment naming it).
Sig = namedtuple("Sig", "name cls ret params words narrow where why ret_text hooked", defaults=(False,))


# ---------------------------------------------------------------- names

def bare(name):
    """`nGZSceneGraph::cFoo` -> `cFoo`; a template's outer name."""
    return re.sub(r"<.*", "", name).split("::")[-1] if not name.startswith(".?A") else ""


def _strip_templates(s):
    out, depth = [], 0
    for ch in s:
        if ch == "<":
            depth += 1
        elif ch == ">":
            depth = max(0, depth - 1)
        elif not depth:
            out.append(ch)
    return "".join(out)


def parse_name(full):
    """(class part or None, method name or None) of a status name: `cFoo::Bar (+4 adjustor thunk)` -> (cFoo, Bar);
    `nX::cFoo::vf12 (GetHelp)` -> (cFoo, GetHelp); a destructor of any spelling -> DeletingDestructor; a placeholder
    (vfN, SlotN, sub_..) -> (class, None)."""
    if not full:
        return None, None
    s = _strip_templates(full.strip())
    m = re.match(r"([\w:~`' ]*?\w)(?=$|\s*[(:]\s|\s*\(|\s+\w)", s) or re.match(r"[\w:]+", s)
    head = m.group(1) if m and m.groups() else (m.group(0) if m else s)
    tail = s[len(head):] if m else ""
    head = head.strip()
    parts = [p for p in head.split("::") if p]
    cls = parts[-2] if len(parts) > 1 else None
    method = parts[-1] if parts else ""
    if len(parts) == 1 and not PLACEHOLDER.match(method):  #`cFoo deleting destructor (...)`: a class name, no method
        cls, method = method, "vf0"
    # a destructor: the method's own name says so, or a placeholder's (or bare class's) description starts with it;
    # a description that merely mentions one (`Release (at zero the inline destructor)`) is not
    desc = tail.strip().lstrip(":(").strip()
    if "~" in method or re.search(r"destructor", method, re.I) or re.search(r"::`[^']*destructor'", s) or (
            PLACEHOLDER.match(method) and
            re.match(r"(the\s+)?((scalar|vector)\s+)?(deleting\s+)?destructor\b(?!\s+body)", desc, re.I)):
        return cls, "DeletingDestructor"
    if " " in method or not IDENT.match(method):
        return cls, None
    if PLACEHOLDER.match(method):
        t = tail.strip().lstrip(":").strip()
        p = re.fullmatch(r"\(\s*([A-Z]\w*)\s*\)|([A-Z]\w*)", t)
        name = (p.group(1) or p.group(2)) if p else None
        if name and PLACEHOLDER.match(name):
            name = None
        return cls, name
    return cls, method


# ---------------------------------------------------------------- types

def fact_type(text, depth=0):
    """(fact type, cpp text or None) for a C++ parameter or return type (its name and default dropped), or None when it
    can't be one: a struct by value, a function pointer, an unknown type."""
    t = re.sub(r"=.*$", "", text).strip()
    if "(" in t or "[" in t or "..." in t or depth > 6:
        return None
    t = re.sub(r"\b(const|volatile|struct|class|enum|union|typename)\b", " ", t).replace("&", "*")
    stars = t.count("*")
    base = re.sub(r"\s+", " ", t.replace("*", " ")).strip()
    base = re.sub(r"^(std)?::", "", base)
    if "<" in base:
        return ("void*", None) if stars else None
    last = base.split("::")[-1]
    alias = S.TYPE_ALIASES.get(base) or S.TYPE_ALIASES.get(last)
    if alias and alias not in (base, last):
        r = fact_type(alias + " " + "*" * stars, depth + 1)
        return r
    if last in arity.ENUMS:
        scalar = "u32"
    elif base in EXTRA_TYPES:
        scalar = EXTRA_TYPES[base]
    elif last in EXTRA_TYPES:
        scalar = EXTRA_TYPES[last]
    elif base in slotsig.SRC_TYPES or last in slotsig.SRC_TYPES:
        scalar = slotsig.SRC_TYPES.get(base) or slotsig.SRC_TYPES[last]
    elif base == "void":
        scalar = "void"
    elif stars and IDENT.match(last):
        scalar = last + "*" if stars == 1 else "void*"
        return (scalar, None) if stars == 1 or stars == 2 else None
    else:
        return None  # a struct by value, or a type we don't know
    if scalar.endswith("*"):  # an alias of a pointer (HWND, LPCSTR)
        scalar, stars = scalar[:-1], stars + 1
    if stars == 0:
        return scalar, None
    if stars == 1:
        return scalar + "*", None
    if stars == 2:
        return "void*", f"{SCALAR_CPP.get(scalar, 'void')} **"
    return None


def _param_split(p):
    """(type text, name or None) of one parameter's text."""
    p = re.sub(r"=.*$", "", p).strip()
    m = re.match(r"^(.*?[\s*&])(\w+)$", p)
    if m and m.group(2) not in CPP_KEYWORDS and m.group(1).strip() and \
            not re.fullmatch(r"(unsigned|signed|long|short|const|volatile)", m.group(2)):
        return m.group(1).strip(), m.group(2)
    return p, None


def _words(p):
    try:
        sz = S.type_size(p, {})
    except RecursionError:
        return None
    if sz is None:
        words = re.sub(r"\s+", " ", S.QUAL.sub("", p)).strip().split(" ")
        if any(w.split("::")[-1] in arity.ENUMS for w in words[:2]):
            sz = 4
    return None if sz is None else (sz + 3) // 4


def signature(d):
    """Sig for a Decl (tools/arity.py) standing for a vtable slot's body: the stack parameters after this (thiscall
    members; static adapters taking self in ecx: thiscall, or fastcall with self and edx)."""
    where = f"{d.path}:{d.line}"
    conv, ret, params = d.fn
    member = d.cls is not None and not d.static

    def bad(why):
        return Sig(d.name, d.cls, None, (), None, None, where, why, ret)
    if member:
        if conv != "thiscall":
            return bad(f"declared __{conv}")
        stack = params[1:]
    elif conv == "thiscall":
        stack = params[1:]
    elif conv == "fastcall":
        if len(params) < 2 or _words(params[0]) != 1 or _words(params[1]) != 1:
            return bad("a __fastcall adapter without (self, edx)")
        stack = params[2:]
    else:
        return bad(f"declared __{conv} (not a slot's convention)")
    if any(p.strip() == "..." for p in stack):
        return bad("varargs")
    hidden = arity.hidden_return(ret, True)
    if hidden is None:
        return bad(f"return type {ret} unknown")
    if hidden:
        return bad(f"returns {ret} by value (hidden pointer)")
    rt = fact_type(ret)
    if rt is None:
        return bad(f"return type {ret} has no fact type")
    out, words, used = [], 0, set()
    for i, p in enumerate(stack):
        ty, nm = _param_split(p)
        ft = fact_type(ty)
        w = _words(p)
        if ft is None or w is None or ft[0] == "void":
            return bad(f"parameter {p.strip()!r} has no fact type")
        words += w
        nm = nm if nm and nm not in used else f"a{i + 1}"
        used.add(nm)
        out.append((ft[0], nm, ft[1]))
    return Sig(d.name, d.cls, rt[0], tuple(out), words, arity.narrow_type(ret), where, None, ret)


def source_sigs(files):
    """{rva: [Sig]} from our source [(path, text)]: each hook table row's replacement, else declarations whose comment
    names the RVA."""
    aliases, _ = arity.prepare_types(files)
    by_name = defaultdict(list)
    named = defaultdict(list)
    for p, t in files:
        for d in arity.declarations(p, t):
            if d.fn is None or d.ctor or d.template:
                continue
            by_name[(d.cls, d.name)].append(d)
            if d.rva is not None:
                named[d.rva].append(d)
    hooked = defaultdict(list)
    for p, t in files:
        if not p.startswith("src/hook/tables/"):
            continue
        for _, _, _, rva, target, _ in arity.hook_entries(p, t, S.TYPE_ALIASES):
            if target is None:
                continue
            cls, name = target
            cands = by_name.get((cls, name), [])
            if not cands:
                cands = [d for d in by_name.get((None, name), []) if (d.ns == cls if cls else True)
                         and (d.path.endswith(".h") or d.path == p)]
            hooked[rva] += cands
    out = {}
    for rva in set(hooked) | set(named):
        ds = hooked.get(rva) or named.get(rva) or []
        seen, sigs = set(), []
        for d in ds:
            if (d.path, d.line) not in seen:
                seen.add((d.path, d.line))
                sigs.append(signature(d)._replace(hooked=rva in hooked))
        out[rva] = sigs
    return out


def handwritten(files):
    """Names of the hand-written interface classes in src/: a `cI*` class whose virtuals carry `// slot N`."""
    out = {}
    for p, t in files:
        if not p.endswith(".h"):
            continue
        for m in re.finditer(r"\b(?:class|struct)\s+(?:__declspec\s*\([^)]*\)\s*)?(cI[A-Z]\w*)\b[^;{]*\{", t):
            depth, i = 1, m.end()
            while depth and i < len(t):
                depth += {"{": 1, "}": -1}.get(t[i], 0)
                i += 1
            if re.search(r"virtual[^;{}]*;[ \t]*//\s*slot\s+\d+", t[m.end():i]):
                out.setdefault(m.group(1), p)
    return out


# ---------------------------------------------------------------- the image

class Image:
    """The original exe's answers factgen needs (tests substitute a fake): target(rva) through thunks,
    consensus(tables, n) [(slot, Counter of (words, kind))], width(rva, bits, signed) -> (verdict, detail)."""

    def __init__(self, classes_list):
        import pefile
        import tsdb
        from capstone import CS_ARCH_X86, CS_MODE_32, Cs
        self.pe = pefile.PE(str(tsdb.unpacked_exe()), fast_load=True)
        self.md = Cs(CS_ARCH_X86, CS_MODE_32)
        self.funcs = {f["rva"]: f for f in tsdb.functions()}
        self.classes_list = classes_list
        self._width = None
        self._targets = {}

    def target(self, rva):
        """The body a vtable entry reaches: adjustor (`add/sub/lea ecx`), vtordisp (`sub ecx, [ecx-4]`) and forwarding
        (`jmp imm`) thunks followed, up to 4 hops."""
        if rva in self._targets:
            return self._targets[rva]
        cur = rva
        for _ in range(4):
            start = int(cur, 16)
            nxt = None
            for k, ins in enumerate(self.md.disasm(self.pe.get_data(start, 32), start)):
                if k < 3 and ins.mnemonic in ("add", "sub", "lea") and ins.op_str.startswith("ecx, "):
                    continue
                if ins.mnemonic == "jmp" and ins.op_str.startswith("0x"):
                    nxt = hex(int(ins.op_str, 16))
                break
            if nxt is None or nxt == cur:
                break
            cur = nxt
        self._targets[rva] = cur
        return cur

    def consensus(self, tables, n):
        return [(s, v) for s, v, _, _ in slotsig.consensus(tables, 0, n - 1, self.funcs, self.pe, self.md, {})]

    def width(self, rva, bits, signed):
        if self._width is None:
            self._width = arity.original_width(None, self.classes_list)
        return self._width(int(rva, 16), bits, signed)


# ---------------------------------------------------------------- the generator

class Ctx:
    """Everything factgen reads: classes {name: row}, status {rva: entry with _file}, sigs {rva int: [Sig]}, image,
    facts [existing method fact lines], handwritten {name: path}, subsystems {rva: subsystem}."""

    def __init__(self, classes, status, sigs, image, facts, handwritten, subsystems=None, function_sigs=None,
                 shared=frozenset(), ns_idents=frozenset()):
        self.classes, self.status, self.sigs, self.image = classes, status, sigs, image
        # the identifiers of the src files that say `using namespace ifaces` (a new ifaces::X makes X ambiguous there)
        self.ns_idents = ns_idents
        # db/annotations.jsonl's function signatures {rva: (ret, param count, where)}; bodies annotate never types
        self.function_sigs, self.shared = function_sigs or {}, shared
        self.facts, self.handwritten, self.subsystems = facts, handwritten, subsystems or {}
        self.by_bare = defaultdict(list)
        for n in classes:
            self.by_bare[bare(n)].append(n)
        self.iface_facts = defaultdict(dict)  # iface -> slot -> fact
        self.iface_file = {}
        self.extends, self.aliases = {}, set()
        for f in facts:
            if "extends" in f:
                self.extends[f["iface"]] = f["extends"]
            elif "alias_of" in f:
                self.aliases.add(f["iface"])
            elif "slot" in f:
                self.iface_facts[f["iface"]][f["slot"]] = f
                self.iface_file.setdefault(f["iface"], f.get("_file"))
        self.made_up = self._map_made_up()

    def ours(self, rva):
        e = self.status.get(rva)
        return e is not None and e["status"] in OURS

    def tables(self, name):
        return slotsig.implementers(name, self.classes)

    def length(self, name):
        """The interface's slot count: its shortest implementer, or its own run of _purecall entries."""
        tables = self.tables(name)
        if not tables:
            return 0, tables
        n = min(len(t[2]) for t in tables)
        for vt in self.classes[name]["vftables"]:
            run = next((i for i, e in enumerate(vt["entries"]) if e != slotsig.PURECALL), len(vt["entries"]))
            if run and vt["offset"] == 0:
                n = min(n, run)
        return n, tables

    def _map_made_up(self):
        """{class name T: [made-up iface]}: an existing iface whose name is no class, mapped through its facts' class
        and vtable to the class in that table's chain with the fewest slots that still holds its highest slot."""
        out = defaultdict(list)
        for iface, slots in self.iface_facts.items():
            if self.by_bare.get(iface):
                continue
            where = Counter((f.get("class"), f.get("vtable") or 0) for f in slots.values() if f.get("class"))
            if not where:
                continue
            (cls, off), _ = where.most_common(1)[0]
            c = self.classes.get(cls)
            if c is None:
                continue
            top = max(slots)
            chain = ([cls] if off == 0 else []) + [b for b, o in zip(c["bases"], c["base_offsets"]) if o == off]
            best = None
            for t in dict.fromkeys(chain):
                if t not in self.classes:
                    continue
                n, _ = self.length(t)
                if n > top and (best is None or n <= best[0]):
                    best = (n, t)
            if best:
                out[best[1]].append(iface)
        return out


def _width_finding(sig, bodies, image):
    """A finding (text) when the declared return's width isn't what the original bodies leave, else None."""
    if sig.ret == "void" or sig.ret in FLOATS:
        return None
    if sig.narrow:
        bits, signed = sig.narrow
        for b in bodies:
            v, detail = image.width(b, bits, signed)
            if v == "strong":
                return f"declared {sig.ret_text} but {b} leaves a full-width eax: {detail}"
        return None
    if sig.ret in ("u32", "i32") or sig.ret.endswith("*"):
        for b in bodies:
            v, detail = image.width(b, 8, False)
            if v != "strong" and arity.WIDTH_FINE["low"] in detail:
                return f"declared {sig.ret_text} but {b} writes only al on some path: {detail}"
    return None


def _ret_class(t):
    return "void" if t == "void" else "float" if t in FLOATS else "narrow" if t in NARROW_FACT else "wide"


def _kinds(sig):
    """What two declarations of one slot must agree on: the parameter count, which are floats, and the return's
    class (void, float, narrow, full width)."""
    return (len(sig.params), tuple(t in FLOATS for t, _, _ in sig.params), _ret_class(sig.ret))


def _coarse(t):
    """A fact type up to signedness and pointee: `ptr`, f32, f64, void, or an integer's byte size."""
    return "ptr" if t.endswith("*") else t if t in FLOATS or t == "void" else SIZES.get(t, t)


def process(name, ctx, skip_subsystems=()):
    """One interface (or class) T: {"iface", "class", "slots", "facts": [new facts with "_file"], "existing",
    "skipped": Counter, "findings": [text], "why": reason T was skipped whole or None}."""
    rep = dict(target=name, iface=None, slots=0, facts=[], existing=0, skipped=Counter(), findings=[], why=None,
               slot_reasons={})
    b = bare(name)
    if not b or not IDENT.match(b):
        rep["why"] = "a template (no identifier name)"
        return rep
    if b in ctx.handwritten:
        rep["why"] = f"hand-written ({ctx.handwritten[b]})"
        return rep
    if len(ctx.by_bare[b]) > 1:
        rep["why"] = f"name clash: {', '.join(sorted(ctx.by_bare[b]))}"
        return rep
    c = ctx.classes[name]
    n, tables = ctx.length(name)
    others = [t for t in tables if t[0] != name]
    if not tables:
        rep["why"] = "no implementing vtable"
        return rep
    if not others:  # a class nobody derives from: its own slots, unless a base at offset 0 holds them
        holders = [x for x, o in zip(c["bases"], c["base_offsets"]) if o == 0 and bare(x) not in ctx.handwritten
                   and x != name]
        if holders:
            rep["why"] = f"its slots are its base's ({holders[0]})"
            return rep
    # the interface's name
    mapped = ctx.made_up.get(name, [])
    iface = b
    if b in ctx.aliases:
        rep["why"] = f"{b} is an alias in db/methods"
        return rep
    if not ctx.iface_facts.get(b) and len(mapped) == 1:
        iface = mapped[0]
    elif not ctx.iface_facts.get(b) and len(mapped) > 1:
        rep["why"] = f"several made-up interfaces map to it: {', '.join(sorted(mapped))}"
        return rep
    rep["iface"], rep["slots"] = iface, n
    if skip_subsystems:
        where = home(ctx, name)
        if where in skip_subsystems or (re.match(r"nGZSceneDBAnim::", name) and "animation" in skip_subsystems):
            rep["why"] = f"left to another lane ({where})"
            return rep
    existing = dict(ctx.iface_facts.get(iface, {}))
    for e in mapped:
        if e != iface:
            for s, f in ctx.iface_facts[e].items():
                existing.setdefault(s, f)
    lo = 0
    if iface in ctx.extends:
        base = ctx.extends[iface]
        lo = max(ctx.iface_facts.get(base, {0: None}).keys(), default=-1) + 1
    taken = {f["name"]: s for s, f in ctx.iface_facts.get(iface, {}).items()}
    rows = dict(ctx.image.consensus(tables, n)) if n else {}
    bases_of = {t[0]: {bare(x) for x in ctx.classes[t[0]]["bases"]} | {bare(t[0])} for t in tables}
    files = Counter()
    for slot in range(n):
        reason, fact, finding = _slot(slot, iface, name, tables, rows.get(slot), bases_of, ctx, b)
        if slot < lo and fact:
            reason, fact = "below the extended base", None
        if slot in existing:
            rep["existing"] += 1
            if fact:
                old = existing[slot]
                diffs = []
                if old["name"] != fact["name"]:
                    diffs.append(f"name {old['name']} vs ours {fact['name']}")
                if len(old.get("params", [])) != len(fact["params"]):
                    diffs.append(f"{len(old.get('params', []))} params vs ours {len(fact['params'])}")
                if (old.get("ret") in NARROW_FACT) != (fact["ret"] in NARROW_FACT):
                    diffs.append(f"ret {old.get('ret')} vs ours {fact['ret']}")
                if diffs:
                    rep["findings"].append(f"{iface} slot {slot}: the existing fact ({old.get('_file', '?')}) "
                                           f"disagrees: {'; '.join(diffs)}")
            continue
        if finding:
            rep["findings"].append(f"{iface} slot {slot}: {finding}")
        if fact is None:
            rep["skipped"][reason] += 1
            rep["slot_reasons"][slot] = reason
            continue
        if fact["name"] in taken:
            rep["skipped"]["name taken"] += 1
            rep["slot_reasons"][slot] = f"name taken ({fact['name']} at slot {taken[fact['name']]})"
            continue
        taken[fact["name"]] = slot
        files[fact.pop("_group")] += 1
        rep["facts"].append(fact)
    group = ctx.iface_file.get(iface) or (files.most_common(1)[0][0] if files else None)
    for f in rep["facts"]:
        f["_file"] = group
    return rep


def _slot(slot, iface, name, tables, row, bases_of, ctx, b):
    """(skip reason, fact or None, finding text or None) for one slot."""
    votes = Counter()
    givers = {}
    folded = 0
    ours_tables = 0
    bodies = []
    for cls, _, entries in tables:
        e = entries[slot]
        if e == slotsig.PURECALL:
            continue
        t = ctx.image.target(e)
        if t not in bodies:
            bodies.append(t)
        rva = t if ctx.ours(t) else (e if ctx.ours(e) else None)
        if rva is None:
            continue
        ours_tables += 1
        ncls, method = parse_name(ctx.status[rva]["name"])
        if method is None:
            for s in ctx.sigs.get(int(rva, 16), []):
                if s.cls and bare(s.cls) in bases_of[cls] | {b} and not PLACEHOLDER.match(s.name):
                    ncls, method = s.cls, s.name
                    break
        if method is None:
            continue
        if ncls and bare(ncls) not in bases_of[cls] | {b}:
            folded += 1
            continue
        votes[method] += 1
        givers.setdefault(method, (rva, cls, ncls or bare(cls)))
    if not bodies:
        return "pure", None, None
    if not ours_tables:
        return "not ours", None, None
    if not votes:
        return ("folded" if folded else "placeholder name"), None, None
    if len(votes) > 1:
        return "names disagree", None, ", ".join(f"names disagree: {n} x{k}" for n, k in votes.most_common())
    (method, agree), = votes.items()
    if not IDENT.match(method) or method in CPP_KEYWORDS:
        return "not an identifier", None, None  # `operator=` and the like: ifacegen can't name a slot that
    rva, giver_cls, name_cls = givers[method]
    # the image
    variants = row or Counter()
    known = [k for k in variants if k[0] is not None]
    if len(known) != 1:
        return "arity", None, (f"the image's implementers disagree: {dict(variants)}" if len(known) > 1 else None)
    words, kind = known[0]
    # our declarations, of every ours body at this slot
    sigs = []
    for cls, _, entries in tables:
        e = entries[slot]
        t = ctx.image.target(e)
        r = t if ctx.ours(t) else (e if ctx.ours(e) else None)
        if r is not None:
            sigs += ctx.sigs.get(int(r, 16), [])
    good = [s for s in sigs if s.why is None]
    if not good:
        return ("no declaration" if not sigs else "type"), None, None
    # a folded body is named by many classes' comments: only the implementers' own declarations (a hook row's
    # replacement, their class chain, the slot's name, or a free function) give the slot's types
    mine = set().union(*bases_of.values()) | {b}
    good = [s for s in good if s.hooked or s.cls is None or s.name == method or bare(s.cls) in mine]
    if not good:
        return "no declaration of its own", None, None
    if len({_kinds(s) for s in good}) > 1:
        return "declarations disagree", None, "our declarations disagree: " + "; ".join(
            f"{s.where} {s.name}({', '.join(t for t, _, _ in s.params)}) -> {s.ret}" for s in dict.fromkeys(good))
    if len({tuple(map(_coarse, (s.ret,) + tuple(t for t, _, _ in s.params))) for s in good}) > 1:
        return "declared types differ", None, None  # a pointer in one, an integer or double in another
    sig = Counter(good).most_common(1)[0][0]
    if sig.words != words:
        bad = [s for s in good if s.words != words]
        return "arity", None, (f"declared {sig.words} stack words, the original pops {words}: " +
                               "; ".join(f"{s.where} {s.name}" for s in bad[:3]))
    if (sig.ret in FLOATS) != (kind == "float"):
        return "float", None, (f"declared return {sig.ret_text}, the original returns "
                               f"{'in ST0' if kind == 'float' else 'no float'}: {sig.where} {sig.name}")
    w = _width_finding(sig, bodies[:8], ctx.image)
    if w:
        return "width", None, f"{w} ({sig.where} {sig.name})"
    status = ctx.status[rva]
    fact = {"iface": iface, "class": None, "vtable": 0, "slot": slot, "name": method, "ret": sig.ret,
            "params": [dict(type=t, name=n, **({"cpp": c} if c else {})) for t, n, c in sig.params],
            "tentative": True,
            "source": f"factgen: {name_cls}::{method} {rva} ({status['status']}), {agree} of {len(tables)} "
                      f"implementers ours and agreeing",
            "_group": Path(status["_file"]).stem}
    # where the fact sits: the interface's own table, else the implementer that gave the name
    cls_row = ctx.classes.get(name)
    if cls_row and any(vt["offset"] == 0 for vt in cls_row["vftables"]):
        fact["class"], fact["vtable"] = name, 0
    else:
        off = 0
        g = ctx.classes[giver_cls]
        if giver_cls != name and name in g["bases"]:
            off = g["base_offsets"][g["bases"].index(name)]
        fact["class"], fact["vtable"] = giver_cls, off
    old = ctx.iface_facts.get(iface)
    if old:
        where = Counter((f.get("class"), f.get("vtable") or 0) for f in old.values() if f.get("class"))
        if where:
            (fact["class"], fact["vtable"]), _ = where.most_common(1)[0]
    return None, fact, None


# ---------------------------------------------------------------- selection, output

def home(ctx, name):
    """The subsystem (db/subsystems.jsonl) most of an interface's ours bodies are in: those named for the implementer
    holding them (not a base's or a folded body's), else every ours body in its implementers' tables; None if none."""
    n, tables = ctx.length(name)
    own, every = Counter(), Counter()
    for cls, _, entries in tables:
        for e in entries[:n]:
            t = ctx.image.target(e)
            if not ctx.ours(t) or t not in ctx.subsystems:
                continue
            every[ctx.subsystems[t]] += 1
            if parse_name(ctx.status[t]["name"])[0] == bare(cls):
                own[ctx.subsystems[t]] += 1
    pick = own or every
    return pick.most_common(1)[0][0] if pick else None


def subsystem_targets(ctx, subsystems):
    """The interfaces and classes whose home() is one of `subsystems`."""
    return sorted(n for n in ctx.classes if home(ctx, n) in subsystems)


SIZES = {"void": 0, "bool": 1, "u8": 1, "i8": 1, "char": 1, "u16": 2, "i16": 2, "wchar": 2, "u32": 4, "i32": 4,
         "f32": 4, "u64": 8, "i64": 8, "f64": 8}


def _size(t):
    return 4 if t.endswith("*") else SIZES.get(t)


def _entry(ctx, f):
    """The vtable entry a fact with a class sits on, or None."""
    c = ctx.classes.get(f.get("class"))
    if c is None or "slot" not in f:
        return None
    vt = next((v for v in c["vftables"] if v["offset"] == (f.get("vtable") or 0)), None)
    return vt["entries"][f["slot"]] if vt and f["slot"] < len(vt["entries"]) else None


def body_conflicts(reports, ctx):
    """tools/annotate.py --check's rule, applied before annotate: every fact (and annotation signature) on one body
    has one parameter count and one return size. A proposal that breaks it against an existing fact on another
    interface (or an earlier proposal) is dropped and listed as a finding: the existing one wins."""
    index = dict(ctx.function_sigs)
    for f in ctx.facts:
        if "extends" in f or "alias_of" in f:
            continue
        rva = _entry(ctx, f)
        if rva and rva not in ctx.shared:
            index.setdefault(rva, (f["ret"], len(f.get("params", [])), f"{f.get('_file')} {f['iface']}::{f['name']}"))
    for r in reports:
        if r["why"]:
            continue
        keep = []
        for f in r["facts"]:
            rva = _entry(ctx, f)
            if rva and rva not in ctx.shared:
                ret, n, where = index.setdefault(rva, (f["ret"], len(f["params"]), f"factgen {f['iface']}::{f['name']}"))
                if n != len(f["params"]) or _size(ret) != _size(f["ret"]):
                    r["skipped"]["body has another fact"] += 1
                    r["slot_reasons"][f["slot"]] = "body has another fact"
                    r["findings"].append(f"{f['iface']} slot {f['slot']}: {rva} has {where}: {ret} with {n} params; "
                                         f"ours {f['name']}: {f['ret']} with {len(f['params'])}")
                    continue
            keep.append(f)
        r["facts"] = keep


def _pointee_types(facts):
    return {t[:-1].strip() for f in facts if "slot" in f
            for t in [f.get("ret", "")] + [p["type"] for p in f.get("params", [])] if t.endswith("*")}


def retype_conflicts(reports, ctx):
    """A new interface X turns every `X*` in other facts from `void *` into `ifaces::X *` (tools/ifacegen.py's
    cpp_type), which breaks the converted call sites passing our own X (or a void *); and in a file that says `using
    namespace ifaces`, X becomes ambiguous with our class. Such an interface is left for a lane to introduce."""
    used = _pointee_types(ctx.facts)
    for r in reports:
        if r["why"] or not r["facts"] or r["iface"] in ctx.iface_facts:
            continue
        other = used | _pointee_types(f for o in reports if o is not r and not o["why"] for f in o["facts"])
        if r["iface"] in other:
            r["why"] = f"a new interface {r['iface']} would retype the {r['iface']}* of other facts"
        elif r["iface"] in ctx.ns_idents:
            r["why"] = f"a new interface {r['iface']} would be ambiguous where src says `using namespace ifaces`"
        else:
            continue
        r["facts"] = []


def run(names, ctx, skip_subsystems=()):
    reports = [process(n, ctx, skip_subsystems) for n in names]
    # one interface name per run: the first target that maps to it wins
    seen = {}
    for r in reports:
        if r["iface"] and r["why"] is None:
            if r["iface"] in seen:
                r["why"] = f"{r['iface']} already generated from {seen[r['iface']]}"
                r["facts"] = []
            else:
                seen[r["iface"]] = r["target"]
    retype_conflicts(reports, ctx)
    body_conflicts(reports, ctx)
    return reports


def facts_file(reports):
    """The annotate --apply file: {"methods": {group: [facts]}}."""
    out = defaultdict(list)
    for r in reports:
        if r["why"]:
            continue
        for f in r["facts"]:
            g = f["_file"]
            out[Path(g).stem if g else "factgen"].append({k: v for k, v in f.items() if not k.startswith("_")})
    return {"methods": dict(out)}


def print_report(reports, verbose=False):
    total = Counter()
    for r in reports:
        if r["why"]:
            total["interfaces skipped"] += 1
            if verbose or r["why"].startswith("hand-written"):
                print(f"{r['target']}: skipped, {r['why']}")
            continue
        total["interfaces"] += 1
        total["proposed"] += len(r["facts"])
        total["existing"] += r["existing"]
        sk = ", ".join(f"{k} {v}" for k, v in r["skipped"].most_common())
        print(f"{r['iface']} ({r['target']}): {r['slots']} slots, {len(r['facts'])} proposed, {r['existing']} already "
              f"facts" + (f"; skipped: {sk}" if sk else ""))
        if verbose:
            for f in r["facts"]:
                print(f"    + {f['slot']}: {f['ret']} {f['name']}({', '.join(p['type'] + ' ' + p['name'] for p in f['params'])})")
            for s, why in sorted(r["slot_reasons"].items()):
                print(f"    - {s}: {why}")
        for x in r["findings"]:
            print(f"    finding: {x}")
            total["findings"] += 1
        for k, v in r["skipped"].items():
            total["skipped: " + k] += v
    print("total: " + ", ".join(f"{k} {v}" for k, v in sorted(total.items())))


def load_context():
    import tsdb
    classes_list = tsdb.jsonl("classes.jsonl")
    classes = {c["name"]: c for c in classes_list}
    files = arity.source_files(ROOT)
    sigs = source_sigs(files)
    facts = []
    for p in sorted((ROOT / "db/methods").glob("*.jsonl")):
        for line in open(p, encoding="utf-8"):
            if line.strip():
                facts.append(dict(json.loads(line), _file=p.stem))
    subsystems = {r["rva"]: r["subsystem"] for r in tsdb.jsonl("subsystems.jsonl")}
    function_sigs = {a["rva"]: (a["ret"], len(a["params"]), "db/annotations.jsonl")
                     for a in tsdb.jsonl("annotations.jsonl") if a.get("kind") == "function"}
    shared = {m["rva"] for m in tsdb.jsonl("library-matches.jsonl")}  # as tools/annotate.py's shared_implementations
    shared |= {n["rva"] for n in tsdb.jsonl("names.jsonl") if n["name"].startswith("shared_vf_")}
    ns_idents = {w for p, t in files if re.search(r"using\s+namespace\s+ifaces\s*;", t)
                 for w in re.findall(r"\b[A-Za-z_]\w*\b", t)}
    return Ctx(classes, tsdb.load_status(), sigs, Image(classes_list), facts, handwritten(files), subsystems,
               function_sigs, shared, ns_idents)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("names", nargs="*", help="interfaces or classes (qualified, or a unique bare name)")
    ap.add_argument("--subsystem", action="append", default=[], help="every interface this subsystem's classes implement")
    ap.add_argument("--skip-subsystem", action="append", default=[],
                    help="leave interfaces whose ours bodies are mostly in this subsystem (another lane's)")
    ap.add_argument("--all", action="store_true", help="every class")
    ap.add_argument("--out", help="write the proposed facts here (the annotate --apply format)")
    ap.add_argument("--json", help="write the full report here")
    ap.add_argument("-v", action="store_true", help="list each proposed fact and each skipped slot's reason")
    a = ap.parse_args()
    import tsdb
    ctx = load_context()
    names = []
    for q in a.names:
        n, cands = tsdb.resolve_class(q, list(ctx.classes))
        if n is None:
            sys.exit(f"{q}: no single class ({', '.join(cands[:6])})")
        names.append(n)
    if a.subsystem:
        names += [n for n in subsystem_targets(ctx, set(a.subsystem)) if n not in names]
    if a.all:
        names = sorted(ctx.classes)
    if not names:
        ap.error("give interfaces, --subsystem or --all")
    reports = run(names, ctx, set(a.skip_subsystem))
    print_report(reports, a.v)
    if a.out:
        Path(a.out).write_text(json.dumps(facts_file(reports), indent=1), encoding="utf-8")
    if a.json:
        Path(a.json).write_text(json.dumps([dict(r, skipped=dict(r["skipped"])) for r in reports], indent=1,
                                           default=str), encoding="utf-8")


if __name__ == "__main__":
    main()
