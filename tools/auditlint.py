#!/usr/bin/env python3
"""Static lint for the bug classes the strict-core audits keep finding in src/ (lanes 261203-261204), so a lane sees
them before review. No build, no db/: each rule wants evidence, and stays quiet when unsure. A rule finds its candidates
by text and asks the parser (tools/cpp_ast.py) what one is, a function at a time; what it can't parse (a macro's body) it
judges by the text.

Rules:
  cctype      <cctype> classifiers / tolower / toupper given a plain or signed char: UB for bytes >= 0x80 (the argument
              must be an unsigned char value or EOF). Wants evidence the argument is a char: a dereference or index of
              a pointer/string that is not unsigned char / uint8_t, a `signed char` cast, or a name whose nearest
              visible declaration is `char`. Cast to unsigned char / uint8_t, literals, and names of other types pass.
  final       `class X final` / `struct X final` in src/: docs/standalone-shape.md forbids it (devirtualised self-calls
              skip the vtable that test fakes and hooks patch).
  boolcast    std::bit_cast<bool> / reinterpret_cast<bool...>: a bool whose byte is not 0 or 1 is UB; read the byte and
              compare `!= 0`.
  streamread  an uninitialised local scalar whose address goes to a stream GetUint*/GetSint*/GetInt*/GetFloat*/GetBool
              call whose result is discarded: a failed read leaves garbage that then sizes a loop or a resize.
  standalone  GameText(...) or a dereferenced GameAddress<...>(...) (game data, IAT cells) in a file with no raw slot,
              offset or OriginalFunction calls otherwise: the last things keeping it out of the standalone build's
              clean & image-free set (tools/imagefree.py). Not in tests/, which are never in that build.
  ptrptrpun   reinterpret_cast<... **>: pointer-to-pointer cast (strict-aliasing UB for typed out-parameters; use a
              void * local and static_cast after the call).
  nsrvref     namespace-scope reference bound to ts2_rva_<hex>: docs/style.md forbids global references to owned
              statics (bind inside functions instead).
  unknown_bare an // UNKNOWN: comment with no concrete evidence (no RVA, no class::method, no slot, and no reader/writer/caller/checked note).
  seedmod     tests/*.cpp only, advisory: a small power-of-two modulus on an LCG's raw output or a seed (`Next() % 4`,
              `rng % 2`: the low bits of an LCG have tiny periods), or the same `seed % N` (N 2-4) three times in one function (the
              flags it picks are correlated, so some combinations are never exercised). Shift first (`(x >> 16) % 4`),
              or draw each flag from its own bit, or enumerate the combinations. Generators are not banned.
  rawoffset   raw byte-pointer offset arithmetic (e.g. bytes + 0x58) that slips past cast-based offset checks. A name
              declared as a plain number (`uint32_t bytes`: a size) is no pointer.

Usage:
  tools/py -I tools/auditlint.py                      every .h/.cpp under src/
  tools/py -I tools/auditlint.py --files A.cpp B.h    those files (working tree)
  tools/py -I tools/auditlint.py --branch REF [--base main]   src/ files REF changes since its merge base, read from REF
  tools/py -I tools/auditlint.py --diff [BASE] [--branch REF] only newly-introduced findings vs merge-base(BASE, REF/HEAD)
  options: --rule R (repeatable), --summary (counts per rule, top files), --json, --top N
Always exits 0 unless --fail is given (then 1 when anything is found). tools/guard.py runs it on a branch's changed
src/ files and prints the findings the branch adds as warnings.
"""
import argparse
import json
import re
import subprocess
import sys
from collections import Counter, defaultdict
from functools import cached_property, lru_cache
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cpp_ast  # noqa: E402
import cppscan  # noqa: E402
import shape  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
RULES = ("cctype", "final", "boolcast", "streamread", "standalone",
         "ptrptrpun", "nsrvref", "unknown_bare", "rawoffset", "seedmod",
         "unqualified-virtual-dtor")
ERROR_RULES = frozenset({"unqualified-virtual-dtor"})


def line_of(text, pos):
    return text.count("\n", 0, pos) + 1


class Source:
    """One file under lint: `path` (repo-relative), `text`, `code` (comments and strings blanked, same offsets), and what
    the parser says about a place in it."""

    def __init__(self, path, text):
        self.path, self.text = path, text
        self.code = cpp_ast.blank_literals(text, chars=False)

    @cached_property
    def scopes(self):
        return cpp_ast.outline(self.text)

    @cached_property
    def outside(self):
        """`code` with the function bodies blanked: file-level declarations and class members."""
        out, at = [], 0
        for s in self.functions:
            out += [self.code[at:s.open], cpp_ast.spaces(self.code[s.open:s.close])]
            at = s.close
        return "".join(out) + self.code[at:]

    @cached_property
    def functions(self):
        return [s for s in self.scopes if s.kind in ("function", "macro", "lambda")]

    @cached_property
    def macros(self):
        return cpp_ast.macro_bodies(self.text) if "define" in self.code else []

    def span_at(self, pos):
        """(start, end) of what to parse to see the code at `pos`: the macro's body or the function it is in, else the
        whole file."""
        for start, end in self.macros:
            if start <= pos < end:
                return start, end
        for fn in self.functions:
            if fn.start <= pos <= fn.close:  # a `private:` before the function would spoil the parse
                return cpp_ast.after_access_labels(self.code, fn.start), fn.close + 1
        return 0, len(self.text)

    def piece_at(self, pos):
        return cpp_ast.Piece(self.text, *self.span_at(pos))

    def call_at(self, start):
        """The call_expression whose function starts at `start`, or None when it is no call (a declaration)."""
        piece = self.piece_at(start)
        node = piece.node_at(start, start + 1)
        while node is not None and node.type not in ("function_declarator", "compound_statement"):
            if node.type == "call_expression" and piece.pos(node) == start:
                return node
            node = node.parent
        return None


# ---------------------------------------------------------------- cctype

CCTYPE = re.compile(r"(?<![\w.>:])(?:std::)?(isspace|isdigit|isalpha|isalnum|isxdigit|tolower|toupper|isupper|islower|"
                    r"isprint|ispunct|iscntrl)\s*\(")
CCTYPE_HINT = re.compile(r"is(?:space|digit|alpha|alnum|xdigit|upper|lower|print|punct|cntrl)|to(?:lower|upper)")
UNSIGNED_BYTE = re.compile(r"\bunsigned\s+char\b|\bu?int8_t\b|\buint8\b|\bBYTE\b|&\s*0x[fF]{2}\b|\b(?:std::)?byte\b")
SIGNED_CHAR = re.compile(r"\bsigned\s+char\b")
INT_TYPE = re.compile(r"int|unsigned|unsigned\s+int|long|(?:std::)?u?int32_t")


def last_decl(code, name):
    """The type words of name's last declaration in `code` (`char`, `unsigned char *`, `int`...), or None."""
    pat = re.compile(r"((?:\b(?:const|unsigned|signed|std::|u?int\d+_t|char|wchar_t|int|short|long|auto|size_t|"
                     r"std::string|string|BYTE|uint8)\b\s*)+)(\*?\s*(?:const\s*)?\*?\s*&?)\s*" + re.escape(name)
                     + r"\b(?!\s*\()")
    best = None
    for m in pat.finditer(code):
        best = (m.group(1) + m.group(2)).strip()
    return best


def type_seen(src, node, name):
    """The type of `name` where `node` stands: its declaration in the function, else one at file level or in a class."""
    local = cpp_ast.local_type(node, name)
    return " ".join(local).strip() if local else last_decl(src.outside, name)


def char_evidence(src, arg):
    """Why the argument node `arg` is a (possibly negative) char, or None when it is safe or unknown."""
    arg = cpp_ast.unwrap(arg)
    cast = cpp_ast.cast_type(arg)
    if cast is None and arg.type == "call_expression" and cpp_ast.call_name(arg) == "int":
        cast = "int"
    if cast is not None:
        if SIGNED_CHAR.search(cast):
            return "cast to signed char"
        value = arg.child_by_field_name("value") if arg.type == "cast_expression" else (cpp_ast.call_args(arg) or [None])[0]
        return char_evidence(src, value) if value is not None and INT_TYPE.fullmatch(cast.strip()) else None
    if cpp_ast.operator_of(arg) not in ("", "&"):
        return char_evidence(src, arg.child_by_field_name("left"))
    if arg.type == "identifier":
        name = cpp_ast.text_of(arg)
        decl = type_seen(src, arg, name)
        return f"{name} is a char" if decl and re.fullmatch(r"(?:const\s+)?char(?:\s*const)?\s*&?", decl) else None
    if arg.type == "pointer_expression" and arg.children[0].type == "*":
        verb, base = "dereferences", arg.child_by_field_name("argument")
    elif arg.type == "subscript_expression":
        verb, base = "indexes", arg.child_by_field_name("argument")
    else:
        return None
    base = cpp_ast.unwrap(base)
    while base.type in ("update_expression", "binary_expression"):  # *p++, *(p + 1)
        base = cpp_ast.unwrap(base.child_by_field_name("argument") or base.child_by_field_name("left"))
    if base.type != "identifier":
        return None
    name = cpp_ast.text_of(base)
    decl = type_seen(src, base, name)
    if not decl or UNSIGNED_BYTE.search(decl) or not re.search(r"\bchar\b|\bstring\b", decl):
        return None  # no visible declaration, unsigned bytes, or a wider element type (wchar_t, int...)
    return f"{verb} {name} ({decl})"


def rule_cctype(src):
    if not CCTYPE_HINT.search(src.code):
        return
    for m in CCTYPE.finditer(src.code):
        call = src.call_at(m.start())
        args = cpp_ast.call_args(call) if call is not None else []
        if len(args) != 1:
            continue  # a declaration of the name itself, or a locale overload (std::isspace(c, loc)): no UB
        why = char_evidence(src, args[0])
        if why:
            yield m.start(), f"{m.group(1)}() of a char that may be negative ({why}): cast to unsigned char"


# ---------------------------------------------------------------- final

FINAL = re.compile(r"\b(class|struct)\s+(?:(?:alignas\s*\([^)]*\)|__declspec\s*\([^)]*\))\s*)*([A-Za-z_][\w:]*(?:<[^;{}()]*>)?)\s+final\b(?=\s*[:{])")


def rule_final(src):
    code = src.code
    if "final" not in code:
        return
    for m in FINAL.finditer(code):
        yield m.start(), f"{m.group(1)} {m.group(2)} is final (docs/standalone-shape.md: never final)"


# ---------------------------------------------------------------- boolcast

BOOLCAST = re.compile(r"\b(?:std::)?bit_cast\s*<\s*(?:const\s+)?bool\s*>|\breinterpret_cast\s*<\s*(?:const\s+|volatile\s+)*bool\b"
                      r"\s*(?:const\s*)?[*&]?\s*>")


def rule_boolcast(src):
    code = src.code
    if "bool" not in code or "_cast" not in code:
        return
    for m in BOOLCAST.finditer(code):
        cast = re.sub(r"\s+", "", m.group())
        yield m.start(), f"{cast}: a bool byte other than 0/1 is UB; read the byte and compare != 0"


# ---------------------------------------------------------------- streamread

SCALAR = re.compile(r"(?:std::)?(?:u?int(?:8|16|32|64)_t|unsigned(?:\s+(?:int|short|long|char))?|int|short|long|float|"
                    r"double|bool|uint32|int32|uint16|int16|uint8)")
STREAM_HINT = re.compile(r"Get(?:Uint|Sint|Int|Float|Bool)\d*\s*\(\s*&")
STREAM_GET = re.compile(r"Get(?:Uint|Sint|Int|Float|Bool)\d*")


def stream_read(call):
    """The variable that `x->GetUint32(&name)` reads into, or ""."""
    fn, args = call.child_by_field_name("function"), cpp_ast.call_args(call)
    if (fn.type != "field_expression" or not STREAM_GET.fullmatch(cpp_ast.call_name(call)) or len(args) != 1
            or args[0].type != "pointer_expression" or args[0].children[0].type != "&"):
        return ""
    return cpp_ast.base_name(args[0].child_by_field_name("argument"))


def result_discarded(call):
    """Whether a call is a statement of its own: `f(x);`, `(void)f(x);`."""
    up = call.parent
    while up is not None and up.type in ("parenthesized_expression", "cast_expression"):
        up = up.parent
    return up is not None and up.type == "expression_statement"


def rule_streamread(src):
    for span in sorted({src.span_at(m.start()) for m in STREAM_HINT.finditer(src.code)}):
        piece = cpp_ast.Piece(src.text, *span)
        reads = [(c, stream_read(c)) for c in cpp_ast.nodes(piece.src.root, "call_expression")]
        for decl in cpp_ast.nodes(piece.src.root, "declaration"):
            kind = decl.child_by_field_name("type")
            if (kind is None or not SCALAR.fullmatch(cpp_ast.text_of(kind))
                    or any(c.type in ("storage_class_specifier", "type_qualifier") for c in decl.children)):
                continue
            for var in decl.children_by_field_name("declarator"):
                if var.type != "identifier":
                    continue  # initialised, a pointer or an array
                name = cpp_ast.text_of(var)
                first = next((c for c, into in reads
                              if into == name and decl.end_byte <= c.start_byte < decl.parent.end_byte), None)
                if first is not None and result_discarded(first):
                    yield piece.pos(first), (
                        f"{name} is read by {cpp_ast.call_name(first)} into an uninitialised local, "
                        "result unchecked: a failed read leaves garbage (initialise it, or check the read)")


# ---------------------------------------------------------------- standalone

GAMETEXT = re.compile(r"\bGameText\s*\(")
GAME_DEREF = re.compile(r"\*\s*(?:\w+::)*GameAddress\s*<[^;]*?>\s*\(")
# Raw slot and original calls (tools/shape.py's slot and original columns, approximated by text).
RAW = re.compile(r"\b(?:RawSlot|VirtualCall|VirtualSlot|NarrowCall|SlotCall|VCall)\s*<|\bV\s*<\s*\d+\s*[,>]|"
                 r"\bOriginalFunction\s*<|\bReadAt\s*<|\bWriteAt\s*<|\bFieldAt\s*<")
INFRASTRUCTURE = ("src/game/", "src/hook/", "src/standalone/")


def has_raw_calls(src):
    return bool(RAW.search(src.code) or shape.offset_hits(cpp_ast.blank_literals(src.text), src.text))


def rule_standalone(src):
    if src.path.startswith("tests/"):  # never in the standalone build
        return
    code = src.code
    if not GAMETEXT.search(code) and not GAME_DEREF.search(code):
        return
    if (src.path.startswith(INFRASTRUCTURE) or any(tok in src.path for tok in ("StaticInit", "RZCOMDllDirector.cpp"))
            or has_raw_calls(src)):
        return
    for m in GAMETEXT.finditer(code):
        scopes = cpp_ast.enclosing_scopes(src.scopes, m.start())
        if (not scopes or scopes[-1].kind not in ("function", "macro", "lambda")) and re.search(
                r"\b(?:char|auto)\s*\*?\s*(?:\w+::)*$", code[max(0, m.start() - 60):m.start()]):
            continue  # its definition or declaration
        yield m.start(), "GameText(): reads the game's string table: blocks the standalone build (the file is otherwise clean)"
    for m in GAME_DEREF.finditer(code):
        yield m.start(), ("*GameAddress<...>(): reads a game data or import cell: blocks the standalone build (the file is "
                          "otherwise clean)")


# ---------------------------------------------------------------- ptrptrpun / nsrvref / unknown_rva / rawoffset

PTRPTR_CAST = re.compile(r"\breinterpret_cast\s*<[^;(){}]*?\*\s*(?:const\s*)?\*\s*(?:const\s*)?>")
NS_RVAREF = re.compile(r"&\s*[A-Za-z_]\w*\s*(?:=|\{)\s*ts2_rva_[0-9a-fA-F]+\b")
UNKNOWN_MARKER = re.compile(r"//[^\n]*\bUNKNOWN\s*:")
UNKNOWN_EVIDENCE = re.compile(r"\b0x[0-9a-fA-F]{4,8}\b|::|\bslots?\s*\d|\b(?:reader|writer|caller|callee|checked|constructor|ctor|dtor|destructor|read\s+by|written\s+by|passed\s+to|calls?\s+\w+|never\s+(?:read|written|accessed|touched)|alignment|padding)\b", re.I)
RAW_OFFSET_ADD = re.compile(r"\b(bytes|raw|rawBytes|rawSelf|selfBytes|objBytes|mem|buf)\s*\+\s*(?:0x[0-9a-fA-F]{1,4}|[1-9]\d*)\b")
NUMBER_TYPE = re.compile(r"(?:const\s+)?(?:(?:std::)?(?:u?int(?:8|16|32|64)_t|u?intptr_t|size_t|ptrdiff_t)|DWORD|UINT|"
                         r"(?:unsigned|signed|int|short|long|float|double)(?:\s+(?:int|short|long|char))*)")


def rule_ptrptrpun(src):
    if "reinterpret_cast" not in src.code:
        return
    for m in PTRPTR_CAST.finditer(src.code):
        call = src.call_at(m.start())
        args = cpp_ast.template_args(call) if call is not None else []
        if args and args[0].type == "type_descriptor" and cpp_ast.pointer_depth(args[0]) < 2:
            continue
        cast = re.sub(r"\s+", " ", m.group())
        yield m.start(), f"{cast}: pointer-to-pointer reinterpret_cast (strict-aliasing risk; use a void * local + static_cast)"


def rule_nsrvref(src):
    code, seen = src.code, set()
    for m in NS_RVAREF.finditer(code):
        around = cpp_ast.enclosing_scopes(src.scopes, m.start())
        since = around[-1].open + 1 if around else 0
        if any(s.kind not in ("namespace", "linkage") for s in around) or code.count("{", since, m.start()) != code.count(
                "}", since, m.start()):
            continue  # in a function, a class, or a lambda
        line_start = code.rfind("\n", 0, m.start()) + 1
        if line_start in seen:
            continue  # `T &a = ts2_rva_1, &b = ts2_rva_2;`: one declaration
        seen.add(line_start)
        yield line_start, (
            "namespace-scope reference to ts2_rva_*: docs/style.md forbids global references to owned statics; bind locally")


def rule_unknown_bare(src):
    text = src.text
    if "UNKNOWN:" not in text:
        return
    lines = text.splitlines(keepends=True)
    off = 0
    for idx, line in enumerate(lines):
        m = UNKNOWN_MARKER.search(line)
        if m:
            block = line[m.end():]
            j = idx + 1
            while j < len(lines) and lines[j].lstrip().startswith("//"):
                block += lines[j]
                j += 1
            if not UNKNOWN_EVIDENCE.search(block):
                yield off + m.start(), "bare UNKNOWN: marker without RVA, class::method, slot, or reader/writer evidence (docs/style.md)"
        off += len(line)


def is_sum(node):
    return cpp_ast.operator_of(node) in ("+", "-")


def is_number(node):
    """Whether `node` is visibly a plain number: a literal, a product, a cast to a number, or a name declared as one, or a
    sum of such."""
    node = cpp_ast.unwrap(node)
    if node.type in ("number_literal", "sizeof_expression"):
        return True
    if node.type == "binary_expression":
        return not is_sum(node) or (is_number(node.child_by_field_name("left"))
                                    and is_number(node.child_by_field_name("right")))
    cast = cpp_ast.cast_type(node)
    if cast is not None:
        return bool(NUMBER_TYPE.fullmatch(cast.strip()))
    local = cpp_ast.local_type(node, cpp_ast.text_of(node)) if node.type == "identifier" else None
    return local is not None and local[1] in ("", "&") and bool(NUMBER_TYPE.fullmatch(local[0]))


def is_size(src, m):
    """Whether RAW_OFFSET_ADD match `m` is part of a sum of plain numbers (`uint32_t bytes; Allocate(bytes + 8)`)."""
    node = src.piece_at(m.start()).node_at(*m.span(1))
    if node is None or node.type != "identifier":
        return False
    if cpp_ast.operator_of(node.parent) in ("*", "/", "%"):
        node = node.parent
    while is_sum(node.parent):
        node = node.parent
    return is_sum(node) and is_number(node)


def rule_rawoffset(src):
    if src.path.startswith(INFRASTRUCTURE):
        return
    for m in RAW_OFFSET_ADD.finditer(src.code):
        if not is_size(src, m):
            yield m.start(), f"raw byte-offset arithmetic `{m.group()}`: use typed struct/base members instead"


POW2_MOD = r"%\s*(?:2|4|8|16|32|64)\b(?!\s*\w*\s*\()"


def lcg_names(src):
    """Names of the raw LCG outputs in code: the state variable an LCG step advances and the function that steps it,
    when no right shift sits next to the step (a shifted output has good low bits)."""
    code, names = src.code, set()
    for m in LCG_EVIDENCE.finditer(code):
        lo, hi = code.rfind("\n", 0, max(0, m.start() - 200)) + 1, code.find("\n", m.end() + 200)
        near = code[lo:hi if hi >= 0 else len(code)]
        if ">>" in near:
            continue
        names.add(m.group(1) or re.search(r"(\w+)\s*\*=", m.group()).group(1))
        fn = next((s for s in src.functions if s.open < m.start() < s.close), None)
        if fn and code.count("\n", fn.open, m.start()) < 12:
            names.add(fn.name.split("::")[-1])
    return names


SEED_MOD = re.compile(r"\b(\w*seed\w*)\s*%\s*([2-4])\b(?!\d)")


# State advanced by the multiplier of a common LCG (glibc/ANSI C, MSVC, Numerical Recipes, Borland, MMIX, java.util.Random,
# 69069): the low-bit warning only makes sense in a file that steps one, since a generator merely seeded through such a
# multiplier (mt19937, xorshift, PCG) has no such trap.
_LCG_MULT = r"(?:1103515245|214013|1664525|22695477|6364136223846793005|0x5DEECE66D|69069)(?:u|ul|ull)?\b"
LCG_EVIDENCE = re.compile(r"\b(\w+)\s*=\s*\1\s*\*\s*" + _LCG_MULT + r"|\b\w+\s*\*=\s*" + _LCG_MULT, re.I)


def rule_seedmod(src):
    if not src.path.startswith("tests/"):
        return
    code = src.code
    names = lcg_names(src)
    low = re.compile(r"(?<![\w>)\]])(?:(?:" + "|".join(map(re.escape, names)) + r")\s*(?:\(\s*\))?)\s*" + POW2_MOD) if names else None
    for m in (low.finditer(code) if low else ()):
        yield m.start(), (f"`{m.group().strip()}`: the low bits of an LCG repeat with a tiny period; shift before the "
                          "modulus (`(x >> 16) % N`) or take each flag from its own bit")
    uses = list(SEED_MOD.finditer(code))
    for fn in src.functions if len(uses) > 2 else ():
        seen = Counter()
        for m in uses:
            if not fn.start <= m.start() < fn.close:
                continue
            seen[m.groups()] += 1
            if seen[m.groups()] == 3:
                yield m.start(), (f"`{m.group()}` is the third use in this function: flags drawn from the same "
                                  "modulus are correlated, so some combinations are never exercised")


# ---------------------------------------------------------------- class hierarchy & unqualified-virtual-dtor

_HOOK_ROW_RE = re.compile(r'\{\s*"([^"]+)"\s*,([^{}]*)\}', re.S)
_HOOK_ADDR_RE = re.compile(r"&\s*(?:::)?([A-Za-z_][\w:]*)\b")
_DTOR_HINT_RE = re.compile(r"destruct|dtor|~", re.I)
_NS_ALIAS_RE = re.compile(r"\bnamespace\s+([A-Za-z_]\w*)\s*=\s*(?:::)?([A-Za-z_][\w:]*)\s*;")
_USING_TYPE_ALIAS_RE = re.compile(r"\busing\s+(?!namespace\b)([A-Za-z_]\w*)\s*=\s*(?:::)?([A-Za-z_][\w:]*)\s*(?:<[^;]*>)?\s*;")
_TYPEDEF_HOOK_ALIAS_RE = re.compile(r"\btypedef\s+(?:(?:class|struct)\s+)?(?:::)?([A-Za-z_][\w:]*)\s*(?:<[^;]*>)?\s+([A-Za-z_]\w*)\s*;")
_USING_NS_RE = re.compile(r"\busing\s+namespace\s+(?:::)?([A-Za-z_][\w:]*)\s*;")
_UNQUAL_DTOR_RE = re.compile(r"(?:->|(?<!\.)\.)\s*~\s*([A-Za-z_]\w*)\s*(?:<[^;(){}]*>\s*)?\(\s*\)")
_ADAPTERS_RE = re.compile(r"\b(?:struct|class)\s+(\w*Adapters)\b[^;{(]*\{")


def type_aliases(code):
    """[(offset, alias, class name)] of the `using A = ns::cX;` and `typedef ns::cX A;` lines of comment-free code; the
    class by its own name, without namespaces or template arguments."""
    out = [(m.start(), m.group(1), m.group(2).split("::")[-1]) for m in _USING_TYPE_ALIAS_RE.finditer(code)]
    out += [(m.start(), m.group(2), m.group(1).split("::")[-1]) for m in _TYPEDEF_HOOK_ALIAS_RE.finditer(code)]
    return sorted(out)


def adapter_aliases(text):
    """{(adapters class, alias): class name} of a header: `struct cXAdapters { using Self = cX; ... };`, whose bodies in the
    .cpp then say `self->~Self()`."""
    if "Adapters" not in text:
        return {}
    code, out = cppscan.strip_comments(text), {}
    for m in _ADAPTERS_RE.finditer(code):
        depth, end = 1, m.end()
        while end < len(code) and depth:
            depth += {"{": 1, "}": -1}.get(code[end], 0)
            end += 1
        for _, alias, target in type_aliases(code[m.end():end]):
            out[(m.group(1), alias)] = target
    return out
_KNOWN_PURE_IFACE_BASE = re.compile(r"^(?:ifaces::|(?:\w+::)*cI[A-Z]\w*$)")


def _norm_operator(raw):
    raw = re.sub(r"\s+", " ", raw.strip())
    if re.match(r"^operator\s+(?:new|delete)\b", raw):
        return re.sub(r"\s*\[\s*\]", "[]", raw)
    return "operator" + raw[len("operator"):].replace(" ", "")


def parse_class_decls(text, path=""):
    """Parse C++ class/struct definitions from `text`.

    Returns a list of dicts:
      {"qual", "name", "ns", "bases", "methods": {name: [(path, line, is_virtual, is_static, sig)]},
       "has_virtual", "path", "line"}
    Read them only: a second call with the same text gives the same dicts.
    """
    return list(_class_decls(text, path))


@lru_cache(maxsize=None)  # guard builds four hierarchies from mostly the same headers
def _class_decls(text, path):
    code = cpp_ast.blank_code(text)
    scopes = cpp_ast.outline(text, code)
    quals = []  # the namespaces and classes around and including each scope: "a::cFoo"
    classes = {}  # scope index -> its dict
    for i, s in enumerate(scopes):
        ns = quals[s.parent] if s.parent is not None else ""
        name = s.name if s.kind in ("namespace", "class") else ""
        quals.append("::".join(p for p in (ns, name) if p))
        if s.kind == "class" and name:
            header = code[s.start:s.open]
            classes[i] = {
                "qual": f"{ns}::{name}" if ns and "::" not in name else name,
                "name": name.split("::")[-1],
                "ns": ns,
                "bases": list(s.bases),
                "methods": {},
                "has_virtual": False,
                "path": path,
                "line": line_of(code, s.start + max(0, max(header.rfind("class "), header.rfind("struct ")))),
            }
        cls = classes.get(s.parent)
        if cls is None or s.kind in ("namespace", "class", "union"):
            continue
        end = s.close if s.open is None else s.open
        method = cpp_ast.member_function(code[s.start:end], s.open is not None)
        if method is None:
            continue
        at = cpp_ast.after_access_labels(code, s.start)
        sig = re.sub(r"\s+", " ", code[at:end]).strip()[:140]
        name = re.sub(r"^operator(new|delete)\b", r"operator \1", method.name)  # as _norm_operator spells them
        cls["methods"].setdefault(name, []).append((path, line_of(code, at), method.virtual, method.static, sig))
        cls["has_virtual"] |= method.virtual
    return tuple(classes.values())


class ClassHierarchy:
    """Resolved C++ class/inheritance/virtual-method index built from header texts."""

    def __init__(self, header_texts=None):
        self.classes = []          # list of cls_info dicts (index = class id)
        self.by_qual = defaultdict(list)
        self.by_bare = defaultdict(list)
        self.bases_of = defaultdict(set)    # cid -> set of parent cids
        self.derived_of = defaultdict(set)  # cid -> set of child cids
        self._poly_cache = {}
        self._vdtor_cache = {}
        self._vmethods_cache = {}
        self.aliases = {}          # (adapters class, alias) -> class name (adapter_aliases)
        if header_texts:
            for path, text in header_texts.items():
                self.add_text(text, path)
            self.finalize()

    def add_text(self, text, path=""):
        self.aliases.update(adapter_aliases(text))
        for cls in parse_class_decls(text, path):
            cid = len(self.classes)
            self.classes.append(cls)
            self.by_qual[cls["qual"]].append(cid)
            self.by_bare[cls["name"]].append(cid)

    def resolve_ids(self, name, ns=""):
        """Return matching class ids for `name` (qualified or bare), preferring `ns` scope."""
        q = name.lstrip(":")
        if not q:
            return []
        if ns and "::" not in q:
            scoped = f"{ns}::{q}"
            if scoped in self.by_qual:
                return list(self.by_qual[scoped])
        if q in self.by_qual:
            return list(self.by_qual[q])
        suffix = "::" + q
        suf_hits = [cid for k, cids in self.by_qual.items() if k.endswith(suffix) for cid in cids]
        if suf_hits:
            return suf_hits
        bare = q.split("::")[-1]
        return list(self.by_bare.get(bare, ()))

    def finalize(self):
        self.bases_of.clear()
        self.derived_of.clear()
        self._poly_cache.clear()
        self._vdtor_cache.clear()
        self._vmethods_cache.clear()
        for cid, cls in enumerate(self.classes):
            for base in cls["bases"]:
                for pid in self.resolve_ids(base, cls["ns"]):
                    if pid != cid:
                        self.bases_of[cid].add(pid)
                        self.derived_of[pid].add(cid)

    def ancestors(self, cid):
        seen, stack = {cid}, [cid]
        while stack:
            cur = stack.pop()
            for pid in self.bases_of.get(cur, ()):
                if pid not in seen:
                    seen.add(pid)
                    stack.append(pid)
        return seen

    def derived_closure(self, root_ids):
        seen, stack = set(root_ids), list(root_ids)
        while stack:
            cur = stack.pop()
            for child in self.derived_of.get(cur, ()):
                if child not in seen:
                    seen.add(child)
                    stack.append(child)
        return seen

    def is_polymorphic_id(self, cid):
        if cid in self._poly_cache:
            return self._poly_cache[cid]
        poly = False
        for aid in self.ancestors(cid):
            cls = self.classes[aid]
            if cls["has_virtual"]:
                poly = True
                break
            # An unresolved pure-virtual interface base (ifaces::* or cI[A-Z]*) is polymorphic.
            for base in cls["bases"]:
                if not self.resolve_ids(base, cls["ns"]) and _KNOWN_PURE_IFACE_BASE.match(base):
                    poly = True
                    break
            if poly:
                break
        self._poly_cache[cid] = poly
        return poly

    def is_polymorphic(self, name):
        cids = self.resolve_ids(name)
        return any(self.is_polymorphic_id(cid) for cid in cids)

    def polymorphic_names(self):
        out = set()
        for cid, cls in enumerate(self.classes):
            if self.is_polymorphic_id(cid):
                out.add(cls["qual"])
                out.add(cls["name"])
        return out

    def has_virtual_dtor_id(self, cid):
        """True iff `cid` directly declares a virtual destructor (`virtual ~C()` / `~C() override|final`) or inherits
        from a base class with a virtual destructor. Having other virtual methods with a non-virtual destructor is False."""
        if cid in self._vdtor_cache:
            return self._vdtor_cache[cid]
        has_vdtor = False
        for aid in self.ancestors(cid):
            cls = self.classes[aid]
            if any(
                mname.startswith("~") and any(d[2] for d in decls)
                for mname, decls in cls["methods"].items()
            ):
                has_vdtor = True
                break
        self._vdtor_cache[cid] = has_vdtor
        return has_vdtor

    def has_virtual_dtor(self, name):
        cids = self.resolve_ids(name)
        return any(self.has_virtual_dtor_id(cid) for cid in cids)

    def virtual_dtor_names(self):
        """The classes with a virtual destructor, qualified and bare, and `cXAdapters=>Self` for an alias of one in an
        adapters class (only good in that class, so it is spelled as no C++ name is)."""
        out = {f"{scope}=>{alias}" for (scope, alias), target in self.aliases.items() if self.has_virtual_dtor(target)}
        for cid, cls in enumerate(self.classes):
            if self.has_virtual_dtor_id(cid):
                out.add(cls["qual"])
                out.add(cls["name"])
        return out

    def virtual_methods_of_id(self, cid):
        """Return `{method_name: (origin_qual, path, line, sig)}` for every virtual method on `cid` or any base."""
        if cid in self._vmethods_cache:
            return self._vmethods_cache[cid]
        out = {}
        # Visit self first, then bases so direct declarations win as origin when both exist.
        seen, queue = {cid}, [cid]
        while queue:
            cur = queue.pop(0)
            cls = self.classes[cur]
            for mname, decls in cls["methods"].items():
                if mname in out:
                    continue
                for path, ln, is_virt, _, sig in decls:
                    if is_virt:
                        out[mname] = (cls["qual"], path, ln, sig)
                        break
            for pid in self.bases_of.get(cur, ()):
                if pid not in seen:
                    seen.add(pid)
                    queue.append(pid)
        self._vmethods_cache[cid] = out
        return out


def _resolve_hook_aliases(sym, aliases):
    cur = sym.lstrip(":")
    for _ in range(4):
        if cur in aliases and aliases[cur] != cur:
            cur = aliases[cur]
            continue
        parts = cur.split("::", 1)
        if len(parts) == 2 and parts[0] in aliases and aliases[parts[0]] != parts[0]:
            cur = aliases[parts[0]] + "::" + parts[1]
            continue
        break
    return cur


def extract_hook_table_targets(text):
    """Qualified target function names (or bare names only for free functions) registered as destructor hooks in a
    hook table (`src/hook/tables/*.cpp`), resolving local `using` / `namespace` / `typedef` aliases.

    Never strips qualified targets like `cFooAdapters::Destruct` down to bare `Destruct`, so unrelated classes with a
    `Destruct` method are never falsely treated as hooked.
    """
    code = cpp_ast.blank_literals(text, strings=False, chars=False)
    aliases = {}
    for m in _NS_ALIAS_RE.finditer(code):
        aliases[m.group(1)] = m.group(2).lstrip(":")
    for m in _USING_TYPE_ALIAS_RE.finditer(code):
        aliases[m.group(1)] = m.group(2).lstrip(":")
    for m in _TYPEDEF_HOOK_ALIAS_RE.finditer(code):
        aliases[m.group(2)] = m.group(1).lstrip(":")
    using_ns = [m.group(1).lstrip(":") for m in _USING_NS_RE.finditer(code)]
    out = set()
    for m in _HOOK_ROW_RE.finditer(code):
        hook_name, body = m.group(1), m.group(2)
        addrs = list(_HOOK_ADDR_RE.finditer(body))
        if not addrs:
            continue
        sym = _resolve_hook_aliases(addrs[-1].group(1), aliases)
        bare = sym.split("::")[-1]
        if not (_DTOR_HINT_RE.search(hook_name) or _DTOR_HINT_RE.search(bare)):
            continue
        out.add(sym)
        if "::" not in sym:
            for ns in using_ns:
                out.add(f"{ns}::{sym}")
    return out


_TREE_POLY_CACHE = {}  # str(root) -> (vdtor_names, hooked_funcs)


def _tree_poly_context(root=None):
    key = str(Path(root or ROOT).resolve())
    if key in _TREE_POLY_CACHE:
        return _TREE_POLY_CACHE[key]
    base = Path(key)
    headers = {}
    src_dir = base / "src"
    if src_dir.is_dir():
        for p in sorted(src_dir.rglob("*")):
            if p.suffix in (".h", ".hpp") and p.is_file():
                try:
                    headers[p.relative_to(base).as_posix()] = p.read_text(encoding="utf-8", errors="replace")
                except OSError:
                    continue
    hier = ClassHierarchy(headers)
    vdtor = hier.virtual_dtor_names()
    hooked = set()
    tables_dir = src_dir / "hook" / "tables"
    if tables_dir.is_dir():
        for p in sorted(tables_dir.glob("*.cpp")):
            try:
                hooked |= extract_hook_table_targets(p.read_text(encoding="utf-8", errors="replace"))
            except OSError:
                continue
    _TREE_POLY_CACHE[key] = (vdtor, hooked)
    return vdtor, hooked


def _enclosing_func_and_scopes(src, pos):
    """Return `(enclosing_scopes, func_qual_name)` for offset `pos`: the names of the namespaces and classes around it, and
    of its function with them."""
    around = cpp_ast.enclosing_scopes(src.scopes, pos)
    scopes = [s.name for s in around if s.kind in ("namespace", "class", "union") and s.name]
    func = next((cpp_ast.without_template_args(s.name) for s in around if s.kind in ("function", "macro", "lambda")), "")
    prefix = "::".join(scopes)
    if not func or not prefix or func.startswith(prefix + "::"):
        return scopes, func
    return scopes, f"{prefix}::{func}"


def _matches_hooked_target(func_qual, hooked_funcs):
    """Match an enclosing function against registered destructor hook targets without bare-name collisions."""
    if not func_qual or not hooked_funcs:
        return False
    fq = func_qual.lstrip(":")
    if fq in hooked_funcs:
        return True
    if "::" in fq:
        for h in hooked_funcs:
            hq = h.lstrip(":")
            if "::" in hq and (fq.endswith("::" + hq) or hq.endswith("::" + fq)):
                return True
    return False


def _is_destructor_helper(src, m, func_qual):
    """Whether match `m` is a `p->~X()` in a __fastcall function whose name says it destroys (`DeletingDestruct`,
    `DestroyEntry`): the body of a hook row, with the game's thiscall convention, wherever it is declared. `member.~X()`
    is not: a member's destructor is called directly."""
    around = [s for s in cpp_ast.enclosing_scopes(src.scopes, m.start()) if s.kind == "function"]
    return (bool(around) and m.group().startswith("->") and "__fastcall" in src.code[around[-1].start:around[-1].open]
            and bool(re.search(r"destr[uo]|dtor|delet", func_qual.split("::")[-1], re.I)))


def _is_adapter_or_dtor_hook_context(path, scopes, func_qual, hooked_funcs):
    norm_path = path.replace("\\", "/")
    if norm_path.startswith("src/hook/tables/"):
        return True
    if any(s.endswith("Adapters") for s in scopes):
        return True
    if "Adapters::" in func_qual:
        return True
    if hooked_funcs and _matches_hooked_target(func_qual, hooked_funcs):
        return True
    return False


def rule_unqualified_virtual_dtor(src, poly_classes=None, hooked_funcs=None):
    """Flag unqualified `ptr->~ClassName()` / `obj.~ClassName()` / `(*p).~ClassName()` on classes with a virtual
    destructor inside hook adapters (`*Adapters::`), `src/hook/tables/*.cpp`, __fastcall destructor helpers, or
    registered destructor hooks: virtual dispatch there causes infinite recursion / double-free; must qualify as
    `ClassName::~ClassName()`. A name that is an alias (`self->~Self()`) counts as the class it stands for."""
    code, path = src.code, src.path
    if "~" not in code or not _UNQUAL_DTOR_RE.search(code):
        return
    if path.startswith("tests/"):
        return
    local_hier = None
    tree_vdtor = None
    tree_hooked = None
    for m in _UNQUAL_DTOR_RE.finditer(code):
        cls_name = m.group(1)
        scopes, func_qual = _enclosing_func_and_scopes(src, m.start())
        eff_hooked = hooked_funcs
        if eff_hooked is None and poly_classes is None:
            if tree_hooked is None:
                tree_vdtor, tree_hooked = _tree_poly_context()
            eff_hooked = tree_hooked
        if not (_is_adapter_or_dtor_hook_context(path, scopes, func_qual, eff_hooked)
                or _is_destructor_helper(src, m, func_qual)):
            continue
        if local_hier is None:
            local_hier = ClassHierarchy({path or "<inline>": src.text})
            aliases = type_aliases(code)
        poly = poly_classes
        if poly is None:
            if tree_vdtor is None:
                tree_vdtor, tree_hooked = _tree_poly_context()
            poly = tree_vdtor
        named = [t for at, alias, t in aliases if alias == cls_name and at < m.start()]
        target = named[-1] if named else cls_name
        within = {part for name in (*scopes, func_qual) for part in name.split("::")}
        if (local_hier.has_virtual_dtor(target) or target in poly or any(p.endswith("::" + target) for p in poly)
                or any(f"{scope}=>{cls_name}" in names for scope in within
                       for names in (poly, local_hier.virtual_dtor_names()))):
            op = "->" if m.group(0).lstrip().startswith("->") else "."
            ctx_label = func_qual or "::".join(scopes) or Path(path).name
            yield m.start(), (
                f"unqualified virtual destructor call `{op}~{cls_name}()` in hook adapter/destructor `{ctx_label}`: "
                f"dispatches virtually (infinite recursion / double-free); qualify as `{op}{cls_name}::~{cls_name}()`"
            )


# ---------------------------------------------------------------- driver

def lint_text(path, text, rules=RULES, *, poly_classes=None, hooked_funcs=None):
    """[(line, rule, message, source line)] for one file's text."""
    # Callers pass repo-relative paths; only an absolute one is made relative (never against the cwd).
    src = Source(rel(path) if Path(path).is_absolute() else path.replace("\\", "/"), text)
    lines = text.splitlines()
    out = []
    for rule in rules:
        if rule == "final" and "src/" not in path.replace("\\", "/"):
            continue
        if rule == "unqualified-virtual-dtor":
            found = rule_unqualified_virtual_dtor(src, poly_classes=poly_classes, hooked_funcs=hooked_funcs)
        else:
            found = globals()["rule_" + rule](src)
        for pos, msg in found:
            n = line_of(text, pos)
            out.append((n, rule, msg, lines[n - 1].strip() if n <= len(lines) else ""))
    return sorted(out)


def rel(path):
    p = Path(path)
    try:
        return p.resolve().relative_to(ROOT).as_posix()
    except ValueError:
        return p.as_posix()


def git(*a):
    return subprocess.run(["git", "-C", str(ROOT), *a], capture_output=True, text=True, encoding="utf-8",
                          errors="replace", check=True).stdout


def branch_files(ref, base):
    mb = git("merge-base", base, ref).strip()
    out = []
    for line in git("diff", "--name-status", mb, ref).splitlines():
        st, *paths = line.split("\t")
        p = paths[-1].replace("\\", "/")
        if not st.startswith("D") and p.startswith("src/") and p.endswith((".h", ".hpp", ".cpp")):
            out.append((p, git("show", f"{ref}:{p}")))
    return out


def tree_files():
    return [(p.relative_to(ROOT).as_posix(), p.read_text(encoding="utf-8", errors="replace"))
            for p in sorted((ROOT / "src").rglob("*")) if p.suffix in (".h", ".hpp", ".cpp") and p.is_file()]


def new_findings(path, old_text, new_text, rules=RULES, *, poly_classes=None, hooked_funcs=None,
                 old_hooked_funcs=None, old_path=None):
    """The findings of new_text that old_text does not have (matched by rule and source line), for tools/guard.py."""
    prior_hooked = hooked_funcs if old_hooked_funcs is None else old_hooked_funcs
    prior_path = old_path or path
    old = (Counter((r, s) for _, r, _, s in lint_text(prior_path, old_text, rules,
                                                      poly_classes=poly_classes, hooked_funcs=prior_hooked))
           if old_text else Counter())
    out = []
    for f in lint_text(path, new_text, rules, poly_classes=poly_classes, hooked_funcs=hooked_funcs):
        key = (f[1], f[3])
        if old[key]:
            old[key] -= 1
        else:
            out.append(f)
    return out


def summary(results, top):
    by_rule = defaultdict(Counter)
    for path, line, rule, msg, src in results:
        by_rule[rule][path] += 1
    lines = ["| rule | findings | files | top files |", "|---|---:|---:|---|"]
    for rule in RULES:
        c = by_rule.get(rule, Counter())
        tops = ", ".join(f"{Path(p).name} ({n})" for p, n in c.most_common(top))
        lines.append(f"| {rule} | {sum(c.values())} | {len(c)} | {tops} |")
    return "\n".join(lines)


def branch_poly_context(ref, *, changed_tables=None, old_table_targets=None):
    """(vdtor_names, branch_hooked, mb_hooked) read from git revision `ref`."""
    headers = {}
    for p in git("ls-tree", "-r", "--name-only", ref, "src/").splitlines():
        p = p.replace("\\", "/")
        if p.endswith((".h", ".hpp")):
            try:
                headers[p] = git("show", f"{ref}:{p}")
            except subprocess.CalledProcessError:
                continue
    hier = ClassHierarchy(headers)
    vdtor = hier.virtual_dtor_names()
    changed_tables = changed_tables or set()
    unchanged_hooked = set()
    changed_hooked = set()
    for p in git("ls-tree", "-r", "--name-only", ref, "src/hook/tables/").splitlines():
        p = p.replace("\\", "/")
        if p.endswith(".cpp"):
            try:
                targets = extract_hook_table_targets(git("show", f"{ref}:{p}"))
            except subprocess.CalledProcessError:
                continue
            if p in changed_tables:
                changed_hooked |= targets
            else:
                unchanged_hooked |= targets
    branch_hooked = unchanged_hooked | changed_hooked
    mb_hooked = unchanged_hooked | (old_table_targets if old_table_targets is not None else changed_hooked)
    return vdtor, branch_hooked, mb_hooked


def _tree_hooked_split(root, changed_tables, old_table_targets):
    """(branch_hooked, mb_hooked) from working tree, replacing changed tables' targets with `old_table_targets`."""
    tables_dir = Path(root or ROOT) / "src" / "hook" / "tables"
    unchanged_hooked = set()
    changed_hooked = set()
    if tables_dir.is_dir():
        for p in sorted(tables_dir.glob("*.cpp")):
            rel_p = p.relative_to(Path(root or ROOT)).as_posix()
            try:
                targets = extract_hook_table_targets(p.read_text(encoding="utf-8", errors="replace"))
            except OSError:
                continue
            if rel_p in changed_tables:
                changed_hooked |= targets
            else:
                unchanged_hooked |= targets
    return unchanged_hooked | changed_hooked, unchanged_hooked | old_table_targets


def diff_results(base, ref, rules):
    """[(path, line, rule, msg, src)] for newly-introduced findings in src/ (and tests/ for non-final rules) vs merge-base."""
    target = ref or "HEAD"
    mb = git("merge-base", base, target).strip()
    diff_args = ["diff", "--name-status", mb, ref] if ref else ["diff", "--name-status", mb]
    paths_seen = set()
    entries = []  # (path, old_path, old_text, new_text)
    for line in git(*diff_args).splitlines():
        st, *paths = line.split("\t")
        if st.startswith("D"):
            continue
        p = paths[-1].replace("\\", "/")
        if not p.endswith((".h", ".hpp", ".cpp")) or not p.startswith(("src/", "tests/")):
            continue
        if p in paths_seen:
            continue
        paths_seen.add(p)
        old_p = paths[0].replace("\\", "/") if st.startswith("R") else p
        try:
            old_text = git("show", f"{mb}:{old_p}")
        except subprocess.CalledProcessError:
            old_text = ""
        if ref:
            new_text = git("show", f"{ref}:{p}")
        else:
            fp = ROOT / p
            if not fp.is_file():
                continue
            new_text = fp.read_text(encoding="utf-8", errors="replace")
        entries.append((p, old_p, old_text, new_text))
    if not ref:
        for p in git("ls-files", "--others", "--exclude-standard", "src/", "tests/").splitlines():
            p = p.replace("\\", "/")
            if p.endswith((".h", ".hpp", ".cpp")) and p not in paths_seen and (ROOT / p).is_file():
                paths_seen.add(p)
                entries.append((p, p, "", (ROOT / p).read_text(encoding="utf-8", errors="replace")))

    added_dtor_targets = set()
    old_table_targets = set()
    changed_tables = set()
    for p, old_p, ot, nt in entries:
        if p.startswith("src/hook/tables/") and p.endswith(".cpp"):
            changed_tables.add(p)
            old_t = extract_hook_table_targets(ot)
            new_t = extract_hook_table_targets(nt)
            old_table_targets |= old_t
            added_dtor_targets |= (new_t - old_t)

    poly, hooked, old_hooked = (None, None, None)
    if "unqualified-virtual-dtor" in rules and (
        added_dtor_targets
        or any(
            _UNQUAL_DTOR_RE.search(cppscan.strip_comments(nt)) or _UNQUAL_DTOR_RE.search(cppscan.strip_comments(ot))
            for _, _, ot, nt in entries
        )
    ):
        if ref:
            poly, hooked, old_hooked = branch_poly_context(
                ref, changed_tables=changed_tables, old_table_targets=old_table_targets
            )
        else:
            poly, _ = _tree_poly_context()
            hooked, old_hooked = _tree_hooked_split(ROOT, changed_tables, old_table_targets)
        if added_dtor_targets:
            needles = {sym.split("::")[-1] for sym in added_dtor_targets}
            extra_paths = set()
            if ref:
                for needle in sorted(needles):
                    try:
                        out_g = git("grep", "-l", "-F", needle, ref, "--", "src")
                        for gline in out_g.splitlines():
                            gp = gline.split(":", 1)[1] if gline.startswith(ref + ":") else gline
                            gp = gp.replace("\\", "/")
                            if gp.endswith((".cpp", ".h", ".hpp")) and gp not in paths_seen:
                                extra_paths.add(gp)
                    except subprocess.CalledProcessError:
                        continue
            else:
                for fp in sorted((ROOT / "src").rglob("*")):
                    if fp.suffix in (".cpp", ".h", ".hpp") and fp.is_file():
                        gp = fp.relative_to(ROOT).as_posix()
                        if gp in paths_seen:
                            continue
                        try:
                            txt = fp.read_text(encoding="utf-8", errors="replace")
                        except OSError:
                            continue
                        if any(n in txt for n in needles) and _UNQUAL_DTOR_RE.search(cppscan.strip_comments(txt)):
                            entries.append((gp, gp, txt, txt))
                            paths_seen.add(gp)
            for gp in sorted(extra_paths):
                try:
                    txt = git("show", f"{ref}:{gp}")
                except subprocess.CalledProcessError:
                    continue
                if _UNQUAL_DTOR_RE.search(cppscan.strip_comments(txt)):
                    entries.append((gp, gp, txt, txt))
                    paths_seen.add(gp)

    out = []
    for p, old_p, old_text, new_text in entries:
        for f in new_findings(p, old_text, new_text, rules, poly_classes=poly, hooked_funcs=hooked,
                              old_hooked_funcs=old_hooked, old_path=old_p):
            out.append((p, *f))
    return out, len(entries)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--files", nargs="+")
    ap.add_argument("--branch")
    ap.add_argument("--base", default="main")
    ap.add_argument("--diff", nargs="?", const="main", metavar="BASE",
                    help="show only newly-introduced findings vs merge-base(BASE, --branch or working tree)")
    ap.add_argument("--rule", action="append", choices=RULES)
    ap.add_argument("--summary", action="store_true")
    ap.add_argument("--top", type=int, default=5)
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--fail", action="store_true", help="exit 1 when anything is found")
    a = ap.parse_args(argv)
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="replace")
    rules = tuple(a.rule) if a.rule else RULES
    if a.diff is not None:
        results, nfiles = diff_results(a.diff, a.branch, rules)
    else:
        if a.files:
            files = [(rel(f), Path(f).read_text(encoding="utf-8", errors="replace")) for f in a.files]
        elif a.branch:
            files = branch_files(a.branch, a.base)
        else:
            files = tree_files()
        nfiles = len(files)
        poly, hooked = (None, None)
        if a.branch and "unqualified-virtual-dtor" in rules and any(
            _UNQUAL_DTOR_RE.search(cppscan.strip_comments(t)) for _, t in files
        ):
            poly, hooked, _ = branch_poly_context(a.branch)
        results = [(p, *f) for p, text in files
                   for f in lint_text(p, text, rules, poly_classes=poly, hooked_funcs=hooked)]
    if a.json:
        print(json.dumps([dict(zip(("file", "line", "rule", "message", "source"), r)) for r in results], indent=1))
    elif a.summary:
        print(summary(results, a.top))
        print(f"\n{len(results)} finding(s) in {len({r[0] for r in results})} of {nfiles} file(s)")
    else:
        for p, n, rule, msg, src in results:
            print(f"{p}:{n}: [{rule}] {msg}\n    {src[:140]}")
        print(f"{len(results)} finding(s) in {nfiles} file(s)")
    return 1 if a.fail and results else 0


if __name__ == "__main__":
    sys.exit(main())
