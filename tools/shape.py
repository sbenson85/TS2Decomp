#!/usr/bin/env python3
"""Counts how far our C++ is from named, original-shaped source (user decision of 2026-11-21, notes/decisions.md): the
end-of-class and end-of-subsystem shape check, and the measure a conversion sweep or a scout lane is judged by.

  tools/py -I tools/shape.py                         # every subsystem, one line each, and the total
  tools/py -I tools/shape.py --subsystem animation   # that subsystem's source files, worst first
  tools/py -I tools/shape.py src/sg/cActiveAnimLoco.cpp src/sg/cLocoCycle.h   # files or directories
  tools/py -I tools/shape.py --classes src/sg        # grouped by class (file name up to the first `.`, part suffixes off)
  tools/py -I tools/shape.py --json ...              # one object per file
  tools/py -I tools/shape.py --check-waivers         # db/ptrword-waivers.jsonl against the tree (below)
  tools/py -I tools/shape.py --max-raw 0 --max-offset 0 src/sg/cLocoCycle*   # exit 1 when a total is over a limit

Per file, counted on code with comments and literals blanked; `offset` and `freefn` ask the parse tree
(tools/cpp_ast.py) what a textual match is:
  slot      vtable calls by slot number (tools/slotcalls.py's forms: RawSlot, VirtualCall, VirtualSlot, Call, local
            helpers); `name` of them could take a name today (receiver known, one method fact), `unnamed` have no fact
            at that slot on any interface;
  offset    reads and writes of an object by a literal offset: a helper called with a pointer and a hex literal
            (`At<T>(p, 0x34)`, `StoreWord(p, 0x10, v)`, `Field<T>(p, 0x8)`, ...) or a cast of `pointer + 0xNN`.
            Not counted: a method called on another object (`gfx->ToNative(0xff, 0xff, 0xff)`), a first argument that is
            a literal or a `kConstant`, a sum of plain numbers. Heuristic: a file-local accessor with another shape is
            missed, an attribute number passed to a free function (`Motive(person, 0x3a)`) is not;
  placeholder  identifiers named after an offset or a slot instead of a purpose (`mUnknown34`, `field_1c`, `Word18`,
            `Slot34`, `unk_40`): distinct names / uses;
  ptrword   conversions between a pointer and a 32-bit word (user decision of 2026-11-22: a smell to count and not add
            to, removed as classes become typed; 64-bit is not a goal of its own): `reinterpret_cast<uint32_t>(p)`,
            `uint32_t(reinterpret_cast<uintptr_t>(p))`, `reinterpret_cast<T *>(uintptr_t(word))` and the helpers named
            for it (ToPtr, AsPointer, PtrWord, PointerWord, AsWord, ToWord, FromWord); and, told by the operand and the
            use (tools/ptrword.py), `std::bit_cast<uint32_t>(p)` of a pointer and a `reinterpret_cast<uintptr_t>(p)` or
            `std::bit_cast<uintptr_t>(p)` that ends whole in a uint32_t / int32_t (also through a uintptr_t local). The bits
            of a float and address arithmetic that stays uintptr_t don't count. Heuristic: a pointer kept in a `uint32_t`
            member and converted elsewhere counts once per conversion, a GameAddress of an RVA never;
  vtstore   statements that store a vtable, vbtable or vtordisp word by hand (a Store*/Put*/Write* call, or an
            assignment, naming a VTable / VbTable / Vbt / Vtordisp identifier): a hand-built class the compiler should lay
            (docs/standalone-shape.md, "Converting a hand-built class to real inheritance"). Heuristic: a store through a
            helper named otherwise is missed;
  freefn    methods written as free (or static) functions that take the object as their first argument: a function
            DEFINITION whose name has no `Class::` and whose first parameter is a pointer called self, object, obj,
            instance, thisPtr, this_, pThis, that or me, or a `__fastcall` one whose second parameter is an unnamed
            `void *` (the edx filler of a hand-written thiscall). In original-shaped source these are member
            functions of the real class. Heuristic: a generic helper whose parameter really is "any object" counts
            too (rename the parameter or make it a template), an object parameter named otherwise is missed. Not
            counted: a definition with an attribute, `__declspec` or function-pointer template parameter before its
            name (UNCOUNTED_HEAD), a `__stdcall` function whose address the same file stores (a C function-pointer table's
            callback, whose object may be null: lane 261203b), and the static `__fastcall` forwarders of a
            `*Adapters` struct or namespace (hook-table glue of a real class: lanes 261202j, 261203a);
  original  OriginalFunction<> / OriginalAddress<> / OriginalEntry<> uses (callees not ours yet, called or taken by
            address: what the file still leans on; tools/imagefree.py counts it as dirt for Clean & image-free). ImportFunction<> / ImportSlot<> (Win32 imports
            read from the image's import table) are deliberately not counted here; tools/imagefree.py sees their image
            references in the compiled object;
  gameaddr  GameAddress(...) / GameAddressOpaque(...) / GameText(...) calls outside infrastructure and static-init files (src/hook/, src/game/,
            src/standalone/, *StaticInit*, RZCOMDllDirector.cpp): binary dependencies blocking standalone builds;
  ts2_rva   informational count of ts2_rva_<hex> names in code: uses of a variable or table by its place in the image (a
            standalone program needs a definition of each, standalone/owned_statics*). A TS2_OWNED_STATIC declaration
            itself, which gives the RVA without the name, is not one; does not make a file dirty;
  unknown   informational count of `// UNKNOWN:` markers (docs/style.md: genuinely unknown fields/IIDs deferred for
            later callers; does not make a file dirty);
  virtual   1 when the file declares a C++ virtual (a hand-laid class has none: its callers cannot call it by name).
The coordinator's waivers (db/ptrword-waivers.jsonl) take a line out of `ptrword`. A row has "file", "match" (text of the
line), "reason" and "decision"; it may add "count" (how many conversions it is for: further ones count again), "function"
(only inside that function, `cFoo::Bar` or its end) and "category" (`abi`: the game passes a pointer in a word; `id_log`: an
identity or address that is only logged or hashed; `quirk`: another thing the original does). --check-waivers lists waivers
nothing uses, those that match more than their count (or more than one conversion without giving one), and the gross,
waived and remaining conversions; tools/guard.py warns about the ones of the files a branch changes.
A file's subsystem is the one most of the functions its status entries give as `src` belong to (db/status,
db/subsystems.jsonl); files no status entry names are "(none)".
"""
import argparse
import collections
import concurrent.futures
import hashlib
import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import cpp_ast  # noqa: E402
import ptrword  # noqa: E402
import slotcalls  # noqa: E402
import tsdb  # noqa: E402

# Where an access by a literal offset could start, found by text so that only files holding one are parsed; offset_hits()
# asks the tree what it is. A call is a capitalised helper with a hex literal after its first argument, or a templated
# At / FieldAt / Field / PtrAt / RefAt / WordAt / DwordAt / ByteAt / FloatAt with a named-constant offset.
OFFSET_CALL = re.compile(
    r"\b[A-Z]\w*(?:<[^;(){}]*?>)?\(\s*[^;(),]+(?:\([^;()]*\))?\s*,\s*0x[0-9a-fA-F]{1,4}\s*[,)]"
    r"|\b(?:At|FieldAt|Field|PtrAt|RefAt|WordAt|DwordAt|ByteAt|FloatAt)<[^;(){}]*?>"
    r"\(\s*[^;(),]+(?:\([^;()]*\))?\s*,\s*(?:[A-Za-z_]\w*::)*[A-Za-z_]\w*"
    r"(?:\s*[+-]\s*(?:0x[0-9a-fA-F]+|\d+))?\s*[,)]")
OFFSET_SUM = re.compile(r"\+\s*(0x[0-9a-fA-F]{1,4})\s*\)")
NOT_ACCESS = re.compile(r"^(?:RawSlot|VirtualCall|VirtualSlot|NarrowCall|Call|PCall|OriginalFunction|OriginalAddress|OriginalEntry|GameAddress|GameAddressOpaque|"
                        r"static_assert|TS2_\w+|std|Hook\w*)\b")
PLACEHOLDER = re.compile(
    r"\b(?:[mkgs]_?)?(?:[Uu]nknown|[Uu]nk|[Ff]ield|[Ww]ord|[Dd]word|[Bb]yte|[Pp]ad|[Ff]lag|"
    r"[Mm]ember|[Ss]lot|[Vv]func|[Pp]tr|sub|FUN)_?(?:0x)?[0-9A-Fa-f]{2,}\b"
    r"|\bvf\d+(?:_\w+)?\b"
    r"|\bm(?:Words?|Dwords?|Bytes?|Ptrs?|Fields?|Unk|Unknown)[0-9a-fA-F]{1,4}\b"
    r"|\bm(?![0-4][0-4]\b|[23][dD]\b|D3D\b|Float(?:32|64)\b|(?:U?int|Int|Uint)(?:8|16|32|64)\b)(?:"
    r"(?=[0-9a-fA-F]{2,3}\b)(?=[0-9a-fA-F]*[0-9])[0-9a-fA-F]{2,3}"
    r"|[A-Z](?=[0-9a-fA-F]{2,3}\b)(?=[0-9a-fA-F]*[0-9])[0-9a-fA-F]{2,3}"
    r"|(?:[A-Z][a-z]+)?(?:Object|Bytes?|Words?|Dwords?|Floats?|Int|Ptrs?|Str|Vec|Flags?|Bool|Ref|Tick|Count|Value)"
    r"(?=[0-9a-fA-F]{2,3}\b)(?=[0-9a-fA-F]*[0-9])[0-9a-fA-F]{2,3})\b"
    r"|\b(?![m]?Unidentified)[A-Za-z_]\w*Slot\d+\w*\b")
UNKNOWN_MARKER = re.compile(r"//[^\n]*\bUNKNOWN\b")
PTR_WORD = re.compile(
    r"\breinterpret_cast<\s*(?:std::)?u?int32_t\s*>\(|"
    r"\b(?:static_cast<\s*(?:std::)?u?int32_t\s*>|(?:std::)?u?int32_t)\(\s*reinterpret_cast<\s*(?:std::)?u?intptr_t\s*>|"
    r"\breinterpret_cast<[^;(){}]*?\*\s*(?:const\s*)?>\(\s*(?:static_cast<\s*(?:std::)?u?intptr_t\s*>\s*\(|(?:std::)?u?intptr_t\s*[({])|"
    r"\b(?:ToPtr|AsPointer|PtrWord|PointerWord|AsWord|ToWord|FromWord)(?:<[^;(){}]*?>)?\(")
ORIGINAL = re.compile(r"\bOriginal(?:Function|Address|Entry)\s*<")
TS2_RVA = re.compile(r"\bts2_rva_[0-9a-fA-F]+\b")
GAME_ADDR = re.compile(r"\b(?:GameText|GameAddressOpaque|GameAddress)\s*(?:<[^;(){}]*?>)?\s*\(")
GAME_ADDR_EXEMPT_PREFIX = ("src/hook/", "src/game/", "src/standalone/")
GAME_ADDR_EXEMPT_NAME = ("StaticInit", "RZCOMDllDirector.cpp")
VT_NAME = re.compile(r"(?i:v[bt]?table|vtordisp)|[Vv]bt(?![a-z])")
VT_STORE_CALL = re.compile(r"\b(?:Store|Put|Write)\w*(?:<[^;(){}]*?>)?\(")
ASSIGN = re.compile(r"(?<![=!<>+\-*/%&|^])=(?!=)")
DECLARES = re.compile(r"\b(?:const|constexpr|auto|static|u?int\d+_t|void|int|unsigned)\b")


def _vt_store_positions(code):
    """Character positions in `code` (comments and literals blanked) that store a vtable / vbtable / vtordisp word."""
    hits = []
    if not VT_NAME.search(code):
        return hits
    pos = 0
    for stmt in re.split(r"[;{}]", code):
        stmt_start = pos
        pos += len(stmt) + 1
        if not VT_NAME.search(stmt):
            continue
        call = VT_STORE_CALL.search(stmt)
        if call and VT_NAME.search(stmt[call.end():]):
            hits.append(stmt_start + call.start())
            continue
        a = ASSIGN.search(stmt)
        # mVTable = &ts2_rva_...: the member's name says what the store is, whatever the right side is called
        # (outside review 2026-12-01: eight hook-shaped classes had scored 0).
        if a and not VT_NAME.search(stmt[a.end():]):
            lhs = stmt[:a.start()].strip()
            last = re.split(r"->|\.|::", lhs)[-1].strip()
            if not DECLARES.search(lhs) and re.fullmatch(r"m\w*", last) and VT_NAME.search(last):
                hits.append(stmt_start + a.start())
            continue
        if a and VT_NAME.search(stmt[a.end():]):
            lhs = stmt[:a.start()].strip()
            member = re.fullmatch(r"[\w.]+", lhs) and VT_NAME.search(lhs)  # mVTable = ...
            if lhs.startswith("*") or (not DECLARES.search(lhs) and (member or re.search(r"\]$|->\s*\w+$|\)$", lhs))):
                hits.append(stmt_start + a.start())
    # A constructor's initialiser (": mVTable(&ts2_rva_...)") and a vtable word declared as a data member
    # ("const void *mVTable;"): the class is hook-shaped, not a real class, whatever its statements look like.
    hits.extend(m.start() for m in VT_INIT.finditer(code))
    hits.extend(m.start() for m in VT_FIELD.finditer(code))
    return hits


def vt_stores(code):
    """Statements in `code` (comments and literals blanked) that store a vtable / vbtable / vtordisp word by hand."""
    return len(_vt_store_positions(code))
VT_INIT = re.compile(r"[:,]\s*m\w*(?i:v[bt]?table)\w*\s*[({]")
VT_FIELD = re.compile(r"^[ \t]*(?:const\s+)?(?:void|\w+)\s*(?:const\s*)?\*+\s*(?:const\s+)?m\w*(?i:v[bt]?table)\w*\s*(?:=[^;]*)?;", re.M)
# A header declaring virtuals: `virtual`, or members marked `override` / `final` (a derived class that only overrides).
VIRTUAL = re.compile(r"\bvirtual\b|\)\s*(?:const\s*)?(?:noexcept\s*)?(?:override|final)\b")
PART = re.compile(r"(Build|Step|Tail|Outlet|Load|Save|Init|Update|Part\d*|_\w+)$")
KEYS = ("slot", "name", "unnamed", "offset", "ph_names", "ph_uses", "ptrword", "vtstore", "original", "freefn", "gameaddr", "ts2_rva", "unknown")
# The start of a function (or call) that takes an object first or is a __fastcall: free_fn_hits() asks the tree which are
# definitions of free functions.
SELF_NAMES = r"(?:self|object|obj|instance|thisPtr|this_|pThis|that|me)"
FREE_FN = re.compile(rf"\b(?<!::)(?P<name>[A-Za-z_]\w*)\((?=\s*(?:const\s+)?[\w:<>]+\s*\*+\s*(?:const\s+)?{SELF_NAMES}\s*[,)]"
                     r"|[^()]*?\*[^,()]*,\s*void\s*\*\s*[,)])")
SELF_PARAM = re.compile(rf"(?:const\s+)?[\w:<>]+\s*\*+\s*(?:const\s+)?{SELF_NAMES}\s*")
# What the freefn column has never counted: a definition whose line has an attribute, a `__declspec(...)`, a parenthesised
# or a variadic template parameter before the name. The parser sees them, but counting them moves Clean & image-free
# (tools/imagefree.py), so they stay uncounted for metric continuity pending a decision (notes/feedback/261222d.md lists
# them). To adopt them, delete this rule and its use.
UNCOUNTED_HEAD = re.compile(r"[^\w:<>,*&\s]")
AFTER_PARAMS = re.compile(r"[;{]")
EDX_FILLER = re.compile(r"void\s*\*\s*")
CLASS_BODIES = {"class_specifier", "struct_specifier", "union_specifier"}


QUALIFIED_ADDR = re.compile(r"&\s*(?:\w+::)+([A-Za-z_]\w*)\b(?!\s*\()")


def _sibling_table_callbacks(path, dir_memo):
    """Set of function names whose qualified address (`&ns::Name`) is stored in a sibling .cpp file in `path.parent`."""
    if not path or not path.parent.is_dir():
        return frozenset()
    dkey = str(path.parent.resolve())
    by_file = dir_memo.get(dkey)
    if by_file is None:
        by_file = {}
        for sib in sorted(path.parent.glob("*.cpp")):
            try:
                text = sib.read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            names = frozenset(QUALIFIED_ADDR.findall(text))
            names = names and frozenset(QUALIFIED_ADDR.findall(strip(text)))  # those outside comments
            if names:
                by_file[sib.name] = names
        dir_memo[dkey] = by_file
    out = set()
    for name, names in by_file.items():
        if name != path.name:
            out.update(names)
    return frozenset(out)


def c_table_callback(name, code, sibling_callbacks=None):
    """Whether the __stdcall function `name` is a C callback: the same file (or a sibling .cpp in the same directory via
    `&ns::Name`, e.g. gimex's codec rows in Gimex.size.cpp for GimexBmp/GimexTga) stores its address (`&Name` not
    called). An ordinary object-taking function is neither __stdcall nor stored by address."""
    if re.search(rf"&\s*(?:\w+::)*{re.escape(name)}\b(?!\s*\()", code) is not None:
        return True
    if callable(sibling_callbacks):
        sibling_callbacks = sibling_callbacks()
    return bool(sibling_callbacks and name in sibling_callbacks)


def in_adapters(fn, static):
    """Whether a __fastcall function definition is hook-table glue of a real class (the cRZLock recipe of lanes 261202j /
    261203a: forwarders that call the class's members qualified): inside an `XAdapters` namespace, or a static member of
    an `XAdapters` struct or class. Those exist for the hook ABI, not as methods missing from the class."""
    for up in cpp_ast.ancestors(fn):
        if up.type == "namespace_definition" or (up.type in CLASS_BODIES and static):
            if cpp_ast.base_name(up.child_by_field_name("name")).endswith("Adapters"):
                return True
    return False


def free_fn_hits(code, text=None, sibling_callbacks=None):
    """[(position of the name, name)] of the function definitions that take their object as the first argument. `code`
    is `text` with comments and literals blanked. Left out: C callbacks stored in a function-pointer table
    (c_table_callback), the static __fastcall forwarders of a `*Adapters` struct or namespace (in_adapters), and ordinary
    methods defined inside a class body that merely have a parameter named like an object (static and friend functions
    still count). sibling_callbacks: a set of names, or a function giving one."""
    hits = []
    for m in FREE_FN.finditer(code):
        after = AFTER_PARAMS.search(code, m.end())
        if after is None or after.group() == ";":
            continue  # a declaration
        src = cpp_ast.parse_cpp(code if text is None else text)
        declarator = src.node_at(m.start("name"), m.end("name")).parent
        if declarator is None or declarator.type != "function_declarator":
            continue  # a call, a qualified member's name, ...
        fn = declarator.parent
        while fn is not None and fn.type in ("pointer_declarator", "reference_declarator"):
            fn = fn.parent
        if fn is None or fn.type != "function_definition" or fn.child_by_field_name("body") is None:
            continue
        head = code[src.byte_to_char(fn.start_byte):m.start("name")]
        convention = re.search(r"\b__(fastcall|stdcall)\s*$", head)
        convention = convention.group(1) if convention else ""
        params = [code[slice(*src.span(p))] for p in cpp_ast.named(declarator.child_by_field_name("parameters"))]
        if not params:
            continue
        filler = convention == "fastcall" and "*" in params[0] and len(params) > 1 and EDX_FILLER.fullmatch(params[1])
        if not (SELF_PARAM.fullmatch(params[0]) or filler):
            continue
        name = m.group("name")
        if UNCOUNTED_HEAD.search(code, code.rfind("\n", 0, m.start()) + 1, m.start()):
            continue
        if convention == "stdcall" and c_table_callback(name, code, sibling_callbacks):
            continue
        static = any(c.type == "storage_class_specifier" and c.text == b"static" for c in fn.children)
        if convention == "fastcall":  # the hook ABI's shape, wherever it sits
            if in_adapters(fn, static):
                continue
        else:
            scope = fn.parent
            while scope is not None and scope.type == "template_declaration":
                scope = scope.parent
            if scope is not None and scope.type == "field_declaration_list" and not static:
                continue
        hits.append((m.start("name"), name))
    return hits


def free_fns(code, sibling_callbacks=None):
    """How many methods `code` (comments and literals blanked) writes as free functions: see free_fn_hits."""
    return len(free_fn_hits(code, None, sibling_callbacks))


def names_object(node):
    """Whether a helper's first argument could be an object to reach into: no literal and no constant (`kChannel`)."""
    node = cpp_ast.unwrap(node)
    if node.type in ("number_literal", "string_literal", "char_literal", "true", "false", "null", "concatenated_string"):
        return False
    return not re.match(r"k[A-Z]", cpp_ast.base_name(node))


def is_offset_call(src, m):
    """Whether OFFSET_CALL match `m` reads as `Helper(object, 0xNN)`. A method called on another object
    (`gfx.Get()->ConvertRGBToNative(0xff, 0xff, 0xff)`) isn't a helper reaching into its argument."""
    call = src.node_at(m.start(), m.end())
    name_at = src.char_to_byte(m.start())
    while call is not None and not (call.type == "call_expression" and call.child_by_field_name("function") is not None
                                    and call.child_by_field_name("function").end_byte > name_at):
        call = call.parent
    if call is None:
        return True  # not parsed as a call (inside a macro): the text's word for it
    args = cpp_ast.call_args(call)
    return call.child_by_field_name("function").type != "field_expression" and (not args or names_object(args[0]))


def pointer_cast(node):
    kind = cpp_ast.cast_type(node)
    return kind is not None and kind.rstrip().endswith(("*", "&", "const"))


def is_offset_sum(src, m):
    """Whether `X + 0xNN)` (OFFSET_SUM match `m`) steps from an object by a literal offset: X is a pointer cast, or the sum
    is what a cast turns into a pointer. A mask test or a sum of plain numbers is neither."""
    literal = src.node_at(*m.span(1))
    total = literal.parent
    if total is None or total.type != "binary_expression" or total.child_by_field_name("right") != literal:
        return False
    left = total.child_by_field_name("left")
    while left is not None:
        left = cpp_ast.unwrap(left)
        if pointer_cast(left):
            return True
        left = left.child_by_field_name("left") if left.type == "binary_expression" else None
    for up in cpp_ast.ancestors(total):
        if pointer_cast(up):
            return True
        if up.type not in ("argument_list", "parenthesized_expression", "pointer_expression"):
            return False
    return False


def offset_hits(code, text=None):
    """[position] of the reads and writes of an object by a literal offset. `code` is `text` with comments and literals
    blanked."""
    calls = [m for m in OFFSET_CALL.finditer(code) if not NOT_ACCESS.match(m.group())]
    sums = list(OFFSET_SUM.finditer(code))
    if not calls and not sums:
        return []
    src = cpp_ast.parse_cpp(code if text is None else text)
    return [m.start() for m in calls if is_offset_call(src, m)] + [m.start() for m in sums if is_offset_sum(src, m)]


def strip(text):
    """`text` with comments and literals blanked (newlines kept, so offsets stay line-true)."""
    return cpp_ast.blank_literals(text)


def _is_game_addr_exempt(path):
    norm = path.as_posix().replace("\\", "/")
    return (any(norm.startswith(p) or ("/" + p) in norm for p in GAME_ADDR_EXEMPT_PREFIX)
            or any(n in path.name for n in GAME_ADDR_EXEMPT_NAME))


def game_addrs(path, code):
    """Count GameAddress(...) / GameAddressOpaque(...) / GameText(...) calls outside infrastructure and static-init files."""
    if _is_game_addr_exempt(path):
        return 0
    return len(GAME_ADDR.findall(code))


SLOT_WORDS = re.compile(r"Call[<(]|Slot<")  # in every form of slotcalls.FORMS: finds a file without them fast
_READ = {}
_HELPERS = {}


def _read(path):
    """slotcalls.read_file, remembered: the same few hundred headers are included by thousands of files."""
    key = str(path)
    if key not in _READ:
        _READ[key] = slotcalls.read_file(path)
    return _READ[key]


def _slot_helpers(path, text):
    """slotcalls.file_helpers, remembered per header text and helpers known before it."""
    helpers = dict(slotcalls.shared_helpers())
    for t in slotcalls.included(path, text, _read) + [text]:
        if "template" not in t:
            continue
        key = (t, tuple(helpers))
        if key not in _HELPERS:
            _HELPERS[key] = slotcalls.helper_defs(t, helpers)
        helpers = _HELPERS[key]
    return helpers


def slot_calls(path, facts, text, code):
    """The slot calls of a file outside comments and literals: slotcalls.analyse's, or without `facts` only where they are
    (its narrowing of the receivers is most of the cost). Asked only when the code names a form or a helper."""
    if not (SLOT_WORDS.search(code) and any(pat.search(code) for _, pat in slotcalls.FORMS)):
        helpers = _slot_helpers(path, text)
        if not re.search(r"\b(?:" + "|".join(map(re.escape, helpers)) + r")\s*<", code):
            return []
    if facts is None:
        calls = slotcalls.find_calls(text, slotcalls.constants(path, text, _read), _slot_helpers(path, text))
    else:
        calls = slotcalls.analyse(path, facts, text, _read)
    return [c for c in calls if not code[c["pos"]].isspace()]


def ptr_words(path, code, text):
    """[position] of the pointer / 32-bit word conversions: PTR_WORD's, and those only their operands or uses show,
    minus coordinator-waived EA 32-bit pointer-in-word ABI sites in db/ptrword-waivers.jsonl."""
    positions = all_ptr_words(path, code, text)
    waivers = _ptrword_waivers_for(path)
    return split_waived(positions, code, text, waivers)[0] if waivers and positions else positions


def all_ptr_words(path, code, text):
    """ptr_words before the waivers."""
    spans = [m.span() for m in PTR_WORD.finditer(code)]
    more = ptrword.hidden(code, text, lambda: slotcalls.included(path, text, _read))
    return sorted([a for a, _ in spans] + [p for p in more if not any(a <= p < b for a, b in spans)])


WAIVER_CATEGORIES = ("abi", "id_log", "quirk")
UNCATEGORISED = "uncategorised"


def split_waived(positions, code, text, waivers):
    """(positions no waiver covers, [positions each of `waivers` covers], [positions each one matches]). The first waiver
    that matches a position and has some of its "count" left covers it."""
    functions = None
    kept, covered, matched = [], [[] for _ in waivers], [[] for _ in waivers]
    for pos in positions:
        start = text.rfind("\n", 0, pos) + 1
        end = text.find("\n", pos)
        line = text[start:] if end < 0 else text[start:end]
        home = None
        for i, waiver in enumerate(waivers):
            if waiver["match"] not in line:
                continue
            if want := waiver.get("function"):
                if functions is None:
                    functions = [s for s in cpp_ast.outline(text, code) if s.kind == "function"]
                if home is None:
                    inside = [f for f in functions if f.start <= pos <= f.close]
                    home = "::" + (max(inside, key=lambda f: f.start).name if inside else "")
                if not home.endswith("::" + want):
                    continue
            matched[i].append(pos)
        taker = next((i for i in range(len(waivers)) if matched[i][-1:] == [pos]
                      and len(covered[i]) < waivers[i].get("count", len(positions))), None)
        (kept if taker is None else covered[taker]).append(pos)
    return kept, covered, matched


def waiver_audit(root=None, files=None):
    """(findings, {category: conversions waived}) of the waivers in the checkout at `root` (default: this one) for `files`
    (default: all). A finding is one line."""
    root = Path(root or ROOT)
    findings, waived = [], collections.Counter()
    for name, waivers in sorted(_load_ptrword_waivers(root / PTRWORD_WAIVERS.relative_to(ROOT)).items()):
        if files is not None and name not in files:
            continue
        path = root / name
        try:
            text = path.read_text(encoding="utf-8", errors="replace")
        except OSError:
            findings.append(f"{name}: {len(waivers)} waiver(s) for a file that isn't there")
            continue
        code = strip(text)
        _, covered, matched = split_waived(all_ptr_words(path, code, text), code, text, waivers)
        for waiver, mine, every in zip(waivers, covered, matched):
            what = f"{name}: waiver `{waiver['match'][:70]}`"
            category, count = waiver.get("category") or UNCATEGORISED, waiver.get("count")
            waived[category] += len(mine)
            if category not in (*WAIVER_CATEGORIES, UNCATEGORISED):
                findings.append(f"{what} has an unknown category {category!r} ({', '.join(WAIVER_CATEGORIES)})")
            if not mine:
                findings.append(f"{what} is unused: " + ("its conversions are another waiver's" if every else
                                                         "no conversion matches it; delete it"))
            elif count is None and len(every) > 1:
                lines = ", ".join(str(text.count("\n", 0, pos) + 1) for pos in every)
                findings.append(f"{what} matches {len(every)} conversions without a \"count\" (lines {lines})")
            elif count is not None and len(every) != count:
                findings.append(f"{what} is for {count} conversion(s) and matches {len(every)}"
                                + ("; the rest count as findings" if len(every) > count else ""))
    return findings, dict(waived)


PTRWORD_WAIVERS = ROOT / "db" / "ptrword-waivers.jsonl"
_WAIVER_CACHE = None  # (path, mtime_ns, size, {rel_posix: [row, ...]})


def _load_ptrword_waivers(waiver_path=None):
    """{source file: its rows of the waiver file} (rows without a "file" or a "match" waive nothing)."""
    global _WAIVER_CACHE
    wp = Path(waiver_path) if waiver_path is not None else PTRWORD_WAIVERS
    try:
        st = wp.stat()
    except OSError:
        return {}
    key = (str(wp), st.st_mtime_ns, st.st_size)
    if _WAIVER_CACHE is not None and _WAIVER_CACHE[:3] == key:
        return _WAIVER_CACHE[3]
    by_file = {}
    for raw in wp.read_text(encoding="utf-8", errors="replace").splitlines():
        raw = raw.strip()
        if not raw:
            continue
        row = json.loads(raw)
        f = row.get("file", "").replace("\\", "/")
        if f and row.get("match"):
            by_file.setdefault(f, []).append(row)
    _WAIVER_CACHE = (*key, by_file)
    return by_file


def _ptrword_waivers_for(path):
    table = _load_ptrword_waivers()
    if not table:
        return ()
    p = Path(path)
    try:
        rel = p.resolve().relative_to(ROOT.resolve()).as_posix()
    except ValueError:
        rel = p.as_posix().replace("\\", "/")
    return table.get(rel, ())


def scan(path, facts, dir_memo=None):
    """(text, code, slot calls, {column: [(position, label)]}) of a file: everything measure() and detail_hits() report."""
    text = path.read_text(encoding="utf-8", errors="replace")
    code = strip(text)
    memo = dir_memo if dir_memo is not None else {}

    def matches(pattern, *needles):  # most files hold none of a column's words: a plain search says so fastest
        return pattern.finditer(code) if any(n in code for n in needles) else ()

    free = ()
    if "*" in code:
        free = free_fn_hits(code, text, lambda: _sibling_table_callbacks(path, memo))
    return text, code, slot_calls(path, facts, text, code), {
        "offset": [(pos, "offset") for pos in offset_hits(code, text)],
        "placeholder": [(m.start(), f"placeholder({m.group()})") for m in PLACEHOLDER.finditer(code)],
        "ptrword": [(pos, "ptrword") for pos in ptr_words(path, code, text)],
        "vtstore": [(pos, "vtstore") for pos in _vt_store_positions(code)],
        "original": [(m.start(), "original") for m in matches(ORIGINAL, "Original")],
        "freefn": [(pos, f"freefn({name})") for pos, name in free],
        "gameaddr": [] if _is_game_addr_exempt(path) else
                    [(m.start(), "gameaddr") for m in matches(GAME_ADDR, "GameText", "GameAddress")]}


def measure(path, facts, dir_memo=None):
    text, code, calls, hits = scan(path, facts, dir_memo)
    counts = slotcalls.file_counts(calls)
    n = {k: len(v) for k, v in hits.items()}
    return {"file": path.as_posix(), "slot": counts["calls"], "name": counts["nameable"], "unnamed": counts["unnamed"],
            "offset": n["offset"], "ph_names": len({label for _, label in hits["placeholder"]}), "ph_uses": n["placeholder"],
            "ptrword": n["ptrword"], "vtstore": n["vtstore"], "original": n["original"],
            "freefn": n["freefn"], "gameaddr": n["gameaddr"], "ts2_rva": len(TS2_RVA.findall(code)), "unknown": len(UNKNOWN_MARKER.findall(text)),
            "virtual": int(bool(VIRTUAL.search(code))), "lines": text.count("\n")}


def detail_hits(path, facts=None, dir_memo=None):
    """[(line_no, kind, snippet)] for every strict shape finding in `path` (`facts` isn't needed: see slot_calls)."""
    text, code, calls, columns = scan(path, None, dir_memo)
    raw_lines = text.splitlines()
    found = [(c["pos"], f"slot({c['slot']})") for c in calls] + [h for column in columns.values() for h in column]
    hits = []
    for pos, kind in found:
        lno = code.count("\n", 0, pos) + 1
        hits.append((lno, kind, raw_lines[lno - 1].strip()[:120] if lno <= len(raw_lines) else ""))
    hits.sort(key=lambda x: (x[0], x[1]))
    return hits


def file_subsystems():
    """{src path: subsystem} by majority over the status entries naming the file."""
    sub = {}
    for line in (ROOT / "db" / "subsystems.jsonl").read_text(encoding="utf-8").splitlines():
        if line.strip():
            r = json.loads(line)
            sub[int(r["rva"], 16)] = r["subsystem"]
    votes = collections.defaultdict(collections.Counter)
    for p in sorted((ROOT / "db" / "status").glob("*.jsonl")):
        for line in p.read_text(encoding="utf-8").splitlines():
            if not line.strip():
                continue
            r = json.loads(line)
            srcs = r.get("src") or []
            for s in ([srcs] if isinstance(srcs, str) else srcs):
                votes[s.split(":")[0].replace("\\", "/")][sub.get(int(r["rva"], 16), "(none)")] += 1
    out = {f: c.most_common(1)[0][0] for f, c in votes.items()}
    for f in list(out):  # a .cpp's header and its part files follow it
        h = f[:-4] + ".h"
        if f.endswith(".cpp"):
            out.setdefault(h, out[f])
    return out


def class_of(path):
    stem = Path(path).name.split(".")[0]
    while True:
        cut = PART.sub("", stem)
        if cut == stem or len(cut) < 4:
            return stem
        stem = cut


def total(rows):
    t = {k: sum(r[k] for r in rows) for k in KEYS + ("lines",)}
    t["files"] = len(rows)
    t["novirtual"] = sum(1 for r in rows if r["file"].endswith(".h") and not r["virtual"])
    return t


def fmt(label, t, width):
    return (f"{label:<{width}} slot {t['slot']:>5} (nameable {t['name']:>4}, unnamed {t['unnamed']:>4})  "
            f"offset {t['offset']:>5}  placeholder {t['ph_names']:>4} / {t['ph_uses']:>5}  ptrword {t['ptrword']:>4}  vtstore {t['vtstore']:>4}  original {t['original']:>4}  freefn {t['freefn']:>4}  gameaddr {t['gameaddr']:>4}  ts2_rva {t['ts2_rva']:>4}  unknown {t['unknown']:>3}")


INCLUDE_RE = re.compile(r'#include\s+"([^"]+)"')


def _hash_bytes(path, memo):
    key = str(path)
    if key in memo:
        return memo[key]
    try:
        data = path.read_bytes()
    except OSError:
        memo[key] = None
        return None
    h = hashlib.blake2b(data, digest_size=16).hexdigest()
    memo[key] = (h, data)
    return memo[key]


def _env_key(memo):
    h = hashlib.blake2b(digest_size=16)
    deps = [
        Path(__file__).resolve(),
        Path(slotcalls.__file__).resolve(),
        Path(cpp_ast.__file__).resolve(),
        Path(ptrword.__file__).resolve(),
        PTRWORD_WAIVERS,
        ROOT / "src" / "game" / "vtable.h",
        *sorted((ROOT / "db" / "methods").glob("*.jsonl")),
    ]
    for p in deps:
        res = _hash_bytes(p, memo)
        h.update(p.name.encode("utf-8"))
        h.update(b"\0")
        h.update((res[0] if res else "missing").encode("ascii"))
        h.update(b"\0")
    return h.hexdigest()


def _file_cache_key(path, memo, dir_memo=None):
    res = _hash_bytes(path, memo)
    if not res:
        return None
    file_hash, data = res
    text = data.decode("utf-8", errors="replace")
    h = hashlib.blake2b(digest_size=16)
    h.update(path.stem.split(".")[0].encode("utf-8"))
    h.update(b"\0")
    h.update(file_hash.encode("ascii"))
    if "__stdcall" in text and dir_memo is not None:
        sib = sorted(_sibling_table_callbacks(path, dir_memo))
        h.update(b"\0sib=")
        h.update(",".join(sib).encode("utf-8"))
    bases = [path.parent] + [p for p in path.parents if p.name == "src"][:1]
    if len(bases) == 1:
        bases += [p for p in path.resolve().parents if p.name == "src"][:1]
    for inc in INCLUDE_RE.findall(text):
        for base in bases:
            ih = _hash_bytes(base / inc, memo)
            if ih is not None:
                h.update(b"\0")
                h.update(inc.encode("utf-8"))
                h.update(b"=")
                h.update(ih[0].encode("ascii"))
                break
    return h.hexdigest()


def _load_cache(cache_path, env_key):
    try:
        obj = json.loads(cache_path.read_text(encoding="utf-8"))
        if isinstance(obj, dict) and obj.get("env") == env_key and isinstance(obj.get("rows"), dict):
            return obj["rows"]
    except (OSError, ValueError):
        pass
    return {}


def _save_cache(cache_path, env_key, rows):
    try:
        cache_path.parent.mkdir(parents=True, exist_ok=True)
        tmp = cache_path.with_name(f"{cache_path.name}.{os.getpid()}.tmp")
        tmp.write_text(json.dumps({"env": env_key, "rows": rows}, separators=(",", ":")), encoding="utf-8")
        os.replace(tmp, cache_path)
        # Keep only the newest 20 per-environment cache files so concurrent worktrees never thrash each other.
        entries = sorted(cache_path.parent.glob("*.json"), key=lambda p: p.stat().st_mtime, reverse=True)
        for stale in entries[20:]:
            try:
                stale.unlink()
            except OSError:
                pass
    except OSError:
        pass


_WORKER = {}  # what one process keeps between files
_DETAIL_MEMO = {}


def _measure_one(path):
    if not _WORKER:
        _WORKER.update(facts=slotcalls.load_facts(ROOT / "db"), memo={})
    return measure(path, _WORKER["facts"], _WORKER["memo"])


def _detail_one(path):
    return detail_hits(path, None, _DETAIL_MEMO)


def over_files(fn, paths):
    """[fn(path)] in order; many files (a cold cache over src/) are shared out over a few processes."""
    if len(paths) < 200:
        return [fn(p) for p in paths]
    with concurrent.futures.ProcessPoolExecutor(min(8, os.cpu_count() or 1)) as pool:
        return list(pool.map(fn, paths, chunksize=8))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("files", nargs="*", help="source files or directories (default: src, by subsystem)")
    ap.add_argument("--subsystem", help="the files of one subsystem, worst first")
    ap.add_argument("--classes", action="store_true", help="group the files by class")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--lines", action="store_true", help="print exact file:line:kind hits for each file")
    ap.add_argument("--no-cache", action="store_true", help="ignore and do not update local/shape-cache.json")
    ap.add_argument("--check-waivers", action="store_true",
                    help="only check db/ptrword-waivers.jsonl against src/: unused waivers, those matching more than their "
                         "count, and the ptrword totals before and after them (warnings: always exit 0)")
    ap.add_argument("--max", type=int, default=40, help="rows shown (default 40)")
    ap.add_argument("--max-raw", type=int, help="exit 1 when the slot-call total exceeds this")
    ap.add_argument("--max-offset", type=int, help="exit 1 when the offset-access total exceeds this")
    ap.add_argument("--max-placeholder", type=int, help="exit 1 when the placeholder-name total exceeds this")
    ap.add_argument("--max-ptrword", type=int, help="exit 1 when the pointer/word conversion total exceeds this")
    ap.add_argument("--max-gameaddr", type=int, help="exit 1 when the GameAddress/GameText total exceeds this")
    args = ap.parse_args()
    if args.check_waivers and (args.files or args.subsystem):
        ap.error("--check-waivers is about the whole of src/")

    subs = file_subsystems()
    paths = slotcalls.expand(args.files or ["src"])
    paths = [p for p in paths if "ifaces" not in p.parts]  # generated
    rel = lambda p: (p.resolve().relative_to(ROOT) if p.is_absolute() or p.exists() else p).as_posix()  # noqa: E731
    if args.subsystem:
        paths = [p for p in paths if subs.get(rel(p)) == args.subsystem]
        if not paths:
            sys.exit(f"no source file of subsystem {args.subsystem!r} (names: {', '.join(sorted(set(subs.values())))})")

    if args.lines:
        total_hits = 0
        for p, hits in zip(paths, over_files(_detail_one, paths)):
            rp = rel(p)
            for lno, kind, snip in hits:
                print(f"{rp}:{lno}: {kind}: {snip}")
            total_hits += len(hits)
        print(f"({total_hits} finding(s) across {len(paths)} file(s))")
        return
    if args.no_cache:
        rows = over_files(_measure_one, paths)
    else:
        memo, dir_memo = {}, {}
        env_key = _env_key(memo)
        cache_path = tsdb.main_root() / "local" / "shape-cache" / f"{env_key}.json"
        cached = _load_cache(cache_path, env_key)
        keys = [_file_cache_key(p, memo, dir_memo) for p in paths]
        missing = [(ck, p) for ck, p in zip(keys, paths) if ck not in cached]
        fresh = {}
        for (ck, p), row in zip(missing, over_files(_measure_one, [p for _, p in missing])):
            stored = {k: v for k, v in row.items() if k != "file"}
            fresh[p] = stored
            if ck:
                cached[ck] = stored
        if any(ck for ck, _ in missing):
            _save_cache(cache_path, env_key, cached)
        rows = [{"file": p.as_posix(), **(fresh[p] if p in fresh else cached[ck])} for ck, p in zip(keys, paths)]
    for r, p in zip(rows, paths):
        r["subsystem"] = subs.get(rel(p), "(none)")
        r["class"] = class_of(r["file"])
    if args.check_waivers:
        findings, waived = waiver_audit()
        for line in findings:
            print(f"warning: {line}")
        rest, taken = sum(r["ptrword"] for r in rows), sum(waived.values())
        print(f"ptrword: {rest + taken} gross, {taken} waived ("
              + ", ".join(f"{n} {kind}" for kind, n in sorted(waived.items())) + f"), {rest} residual; "
              f"{sum(map(len, _load_ptrword_waivers().values()))} waivers, {len(findings)} warning(s)")
        return
    if args.json:
        for r in rows:
            print(json.dumps(r))
    else:
        weight = lambda t: t["slot"] + t["offset"] + t["ph_names"] + t["ptrword"] + t["vtstore"] + t["freefn"] + t["gameaddr"]  # noqa: E731
        if args.classes or (not args.files and not args.subsystem):
            key = "class" if args.classes else "subsystem"
            groups = collections.defaultdict(list)
            for r in rows:
                groups[r[key]].append(r)
            lines = sorted(((k, total(v)) for k, v in groups.items()), key=lambda kv: -weight(kv[1]))
        else:
            lines = sorted(((r["file"], r) for r in rows), key=lambda kv: -weight(kv[1]))
        shown = [kv for kv in lines if weight(kv[1])][: args.max]
        width = max([len(k) for k, _ in shown] + [5])
        for k, t in shown:
            print(fmt(k, t, width))
        if len(lines) > len(shown):
            print(f"({len(lines) - len(shown)} more rows: clean, or past --max {args.max})")
    t = total(rows)
    if not args.json:
        print(fmt("TOTAL", t, 5) + f"  | {t['files']} files, {t['lines']} lines, {t['novirtual']} headers with no virtual")
    over = [f"{n} {t[k]} > {lim}" for n, k, lim in (("slot calls", "slot", args.max_raw), ("offset accesses", "offset",
            args.max_offset), ("placeholder names", "ph_names", args.max_placeholder), ("pointer/word conversions", "ptrword",
            args.max_ptrword), ("GameAddress/GameText calls", "gameaddr", args.max_gameaddr)) if lim is not None and t[k] > lim]
    if over:
        sys.exit("shape: " + "; ".join(over))


if __name__ == "__main__":
    main()
