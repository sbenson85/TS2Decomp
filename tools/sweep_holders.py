#!/usr/bin/env python3
"""Post-structuring holder sweep: the mechanical two-phase sites left once a class is a real C++ class, rewritten to
plain C++ where that is provably the same program, and every other site listed with its reason.

  tools/py -I tools/sweep_holders.py                         # --dry-run (default): what would change, what is left
  tools/py -I tools/sweep_holders.py --kind msg2std src/sg   # one kind, one folder
  tools/py -I tools/sweep_holders.py --apply --kind rzstring # rewrite in place (then build and run the suite)
  tools/py -I tools/sweep_holders.py --skips-only            # only the SKIP lines and the counts (a follow-up's list)

Kinds (--kind, a comma list; default all):
  msg2std     RZMemory::Malloc(kSize) + `memory ? static_cast<cRZMessage2Standard *>(memory)->Construct() : nullptr`
              (or `if (void *memory = Malloc(..)) x = ...->Construct();`) -> `new cRZMessage2Standard`. The class's
              operator new is noexcept (RZMemory, null on failure), so the new-expression keeps the original's null
              test of the block; `new (std::nothrow)` would pick the global allocator and is never written.
  rzstring    a raw-byte local (`alignas(cRZString) char s[sizeof(cRZString)]`, a `reinterpret_cast` pointer,
  rzfilename  `p->Construct(..)` ... `p->Destruct()`) -> a plain local `cRZString p(..)` (cRZFileName likewise), uses
              of the pointer rewritten (`p->` to `p.`, `*p` to `p`, `p` to `&p`). Also reports tools/twophase.py's
              locals (`cRZString v; v.Construct(..)`): its convertible ones are rewritten by it, its LEFT ones listed.
  autoref     RZAutoRef / RZRefField holders: inventory only (their release frames are noexcept or swallow C++
              exceptions, and the held type is unknown), never rewritten.

Never rewritten (SKIP path:line kind: reason): a block or storage used for anything else, a target not known to be
null before the if-init form, a Construct that is not the statement after the declaration or is nested, a Destruct
that is nested without a return after it, a return path without a Destruct (the original leaks there), break,
continue, goto, throw or a lambda in the object's lifetime, a switch body, several raw objects in one scope (their
destruction order), member storage in a struct/union, a one-argument cRZString Construct whose argument type picks
the overload, objects destroyed by a member destructor, and any site in a function with a `verify: match` status row
(the byte match could be lost; --include-matched rewrites those too). Reuses tools/twophase.py's scope helpers.
"""
import argparse
import json
import re
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import twophase  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
KINDS = ("msg2std", "rzstring", "rzfilename", "autoref")
KIND_CLASS = {"rzstring": "cRZString", "rzfilename": "cRZFileName"}
EXCLUDE = ("src/hook/tables/", "src/rz/cRZMessage2Standard.", "src/rz/cRZString.h", "src/rz/cRZFileName.h",
           "src/rz/RZAutoRef.")


@dataclass
class Site:
    kind: str
    path: str
    line: int
    action: str  # rewrite, skip, inventory
    reason: str
    edits: list = field(default_factory=list)  # (start, end, replacement) in the LF text


# ---------------------------------------------------------------- text helpers

def line_at(t, pos):
    return t.count("\n", 0, pos) + 1


def line_start(t, pos):
    return t.rfind("\n", 0, pos) + 1


def line_end(t, pos):
    """The position after the newline of the line holding pos."""
    k = t.find("\n", pos)
    return len(t) if k < 0 else k + 1


CODE_SPLIT = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)


def code_only(s):
    """s with comments and string/char literals blanked (same length), so scans see only code."""
    return CODE_SPLIT.sub(lambda m: re.sub(r"[^\n]", " ", m.group(0)), s)


def sub_code(s, fn):
    """fn applied to the code parts of s (comments and literals kept as they are)."""
    out, k = [], 0
    for m in CODE_SPLIT.finditer(s):
        out.append(fn(s[k:m.start()]))
        out.append(m.group(0))
        k = m.end()
    out.append(fn(s[k:]))
    return "".join(out)


_CODE_CACHE = {}


def code_of(t):
    """code_only(t), cached for the text last asked about."""
    if _CODE_CACHE.get("t") is not t:
        _CODE_CACHE.update(t=t, code=code_only(t))
    return _CODE_CACHE["code"]


def opener(t, brace):
    """The code (comments and literals blanked) between the statement end before `brace` and the brace."""
    code = code_of(t)
    j = brace
    while j > 0 and code[j - 1] not in ";}{":
        j -= 1
    return code[j:brace]


CONTROL = {"if", "for", "while", "switch", "catch", "do", "else", "try", "return", "sizeof", "alignas", "decltype"}


def enclosing_function(t, pos):
    """The name before the parameter list of the function whose body holds pos (`cFoo::Bar`, `NewMessage`), or None.
    The outermost brace scope whose opener reads as a signature wins (lambdas and control blocks are skipped)."""
    found = None
    p = pos
    while True:
        sc = twophase.scope_of(t, p)
        if not sc:
            return found
        op = opener(t, sc[0])
        if re.search(r"\b(struct|class|union|enum|namespace)\b", op) and "(" not in op:
            return found
        m = re.search(r"([~\w:]+)\s*\(", op)
        if m and m.group(1).split("::")[-1] not in CONTROL and "]" not in op[:m.start()]:
            found = m.group(1)
        p = sc[0]


def is_constructor(t, pos, func):
    """True when `func` (the enclosing function of pos) is a constructor: `X::X`, or `X` inside `struct X`."""
    parts = func.split("::")
    if len(parts) >= 2 and parts[-1] == parts[-2]:
        return True
    p = pos
    while True:
        sc = twophase.scope_of(t, p)
        if not sc:
            return False
        op = opener(t, sc[0])
        k = re.search(r"\b(?:struct|class)\s+(\w+)", op)
        if k and "(" not in op:
            return k.group(1) == parts[-1]
        p = sc[0]


def matched_rows(root=ROOT):
    """{src path: [row label]} of the db/status rows with verify: match."""
    out = defaultdict(list)
    for f in sorted((Path(root) / "db/status").glob("*.jsonl")):
        for line in f.read_text(encoding="utf-8").splitlines():
            if '"match"' not in line:
                continue
            try:
                row = json.loads(line)
            except ValueError:
                continue
            if row.get("verify") == "match" and row.get("src"):
                out[row["src"]].append(re.split(r"\s+\(|:\s", row.get("name", ""), maxsplit=1)[0].strip())
    return out


def function_matched(func, labels):
    """True when one of `labels` (status row names) names the function `func` (qualified: the label ends with it;
    unqualified: the label's last part is it)."""
    if not func:
        return False
    for label in labels:
        if "::" in func and (label == func or label.endswith("::" + func) or label.endswith(func)):
            return True
        if label.split("::")[-1] == func.split("::")[-1] and ("::" not in func or "::" not in label):
            return True
    return False


# ---------------------------------------------------------------- msg2std

MSG = r"(?:::)?cRZMessage2Standard"
SIZE = r"(?:cRZMessage2Standard::kSize|0x2c|sizeof\(cRZMessage2Standard\))"
BLOCK_DECL = re.compile(
    r"^([ \t]*)(?:void\s*\*\s*(?:const\s+)?|auto\s*\*\s*(?:const\s+)?)(\w+)\s*=\s*"
    rf"(?:RZMemory::Malloc\({SIZE}\)|static_cast<{MSG}\s*\*>\(RZMemory::Malloc\({SIZE}\)\));[ \t]*(//[^\n]*)?\n",
    re.M)
IF_INIT = re.compile(
    rf"^([ \t]*)if \(void\s*\*\s*(?:const\s+)?(\w+)\s*=\s*RZMemory::Malloc\({SIZE}\)\)\s*"
    r"([\w.]+(?:->\w+)?)\s*=\s*([^;]*);[ \t]*(//[^\n]*)?\n", re.M)
ANY_CONSTRUCT = re.compile(rf"static_cast<{MSG}\s*\*>\((\w+)\)->Construct\(\)|\b(\w+)->Construct\(\)")
NEW = "new cRZMessage2Standard"


def scan_msg2std(path, t, matched):
    sites, covered = [], set()
    for m in BLOCK_DECL.finditer(t):
        v = m.group(2)
        sc = twophase.scope_of(t, m.start())
        hi = sc[1] if sc else len(t)
        nxt = t.find(";", m.end())
        stmt = t[m.end():nxt + 1]
        tern = re.search(rf"\b{v}\s*(?:!=\s*nullptr\s*)?\?\s*(?P<cast>reinterpret_cast<[^;?()]*>\()?"
                         rf"(?:static_cast<{MSG}\s*\*>\({v}\)|{v})->Construct\(\)(?(cast)\))\s*:\s*nullptr", stmt)
        line = line_at(t, m.start())
        cpos = m.end() + (tern.start() if tern else 0)
        covered.add(line_at(t, cpos))
        uses = len(re.findall(rf"\b{v}\b", code_only(t[m.end():hi])))
        if not tern:
            if "Construct" in stmt:
                sites.append(Site("msg2std", path, line, "skip", "block constructed in an unrecognised expression"))
            continue
        covered.add(line_at(t, cpos))
        if uses != len(re.findall(rf"\b{v}\b", tern.group(0))):
            sites.append(Site("msg2std", path, line, "skip", f"block `{v}` used after the construction"))
            continue
        if function_matched(enclosing_function(t, m.start()), matched):
            sites.append(Site("msg2std", path, line, "skip", "function has a verify: match row (byte match)"))
            continue
        s = m.end() + tern.start()
        e = m.end() + tern.end()
        ls = line_start(t, s)
        if ls > 0 and not t[ls:s].strip():
            # The ternary alone on a continuation line: join it back onto the `(` line when that fits.
            k = ls - 1
            while k > 0 and t[k - 1] in " \t":
                k -= 1
            new = f"{tern.group('cast')}{NEW})" if tern.group("cast") else NEW
            if t[k - 1] in "(=" and len(t[line_start(t, k - 1):k] + " " + new + t[e:line_end(t, e)].rstrip("\n")) <= 120:
                s, new = k, (" " + new if t[k - 1] == "=" else new)
        else:
            new = f"{tern.group('cast')}{NEW})" if tern.group("cast") else NEW
        sites.append(Site("msg2std", path, line, "rewrite", f"`{v} ? ...->Construct() : nullptr` -> `{new.strip()}`",
                          [(m.start(), m.end(), f"{m.group(1)}{m.group(3)}\n" if m.group(3) else ""), (s, e, new)]))
    for m in IF_INIT.finditer(t):
        indent, v, lhs, expr, comment = m.groups()
        line = line_at(t, m.start())
        covered.update({line, line_at(t, m.end() - 1)})
        call = re.search(rf"static_cast<{MSG}\s*\*>\({v}\)->Construct\(\)", expr)
        if not call or len(re.findall(rf"\b{v}\b", expr)) != 1:
            sites.append(Site("msg2std", path, line, "skip", "if-init with an unrecognised assignment"))
            continue
        sc = twophase.scope_of(t, m.start())
        before = t[sc[0]:m.start()] if sc else t[:m.start()]
        locals_ = list(re.finditer(rf"^([ \t]*)([\w:<>]+\s*\*\s*(?:const\s+)?)?{re.escape(lhs)}\s*=\s*nullptr\s*;"
                                   r"[ \t]*(//[^\n]*)?\n", before, re.M))
        local = locals_[-1] if locals_ else None
        func = enclosing_function(t, m.start())
        in_ctor = bool(func) and "." not in lhs and "->" not in lhs and is_constructor(t, m.start(), func) and \
            re.search(rf"(?:\*|\s){re.escape(lhs)}\s*(?:=\s*nullptr|\{{\s*(?:nullptr)?\s*\}})\s*;", t)
        if local:
            between = code_only(before[local.end():])
            if re.search(rf"(?<![\w.>]){re.escape(lhs)}\s*(?:=(?!=)|\+\+|--)|&\s*{re.escape(lhs)}\b", between):
                sites.append(Site("msg2std", path, line, "skip", f"`{lhs}` assigned before the if-init"))
                continue
        elif not in_ctor:
            sites.append(Site("msg2std", path, line, "skip", f"`{lhs}` not known to be null before the if-init"))
            continue
        if function_matched(func, matched):
            sites.append(Site("msg2std", path, line, "skip", "function has a verify: match row (byte match)"))
            continue
        new_expr = expr[:call.start()] + NEW + expr[call.end():]
        tail = (f" {comment}" if comment else "") + "\n"
        base = sc[0] if sc else 0
        if local and local.group(2) and not code_only(before[local.end():]).strip():
            # `T *x = nullptr;` right before: one declaration with the new-expression.
            note = " ".join(x for x in (local.group(3), comment) if x)
            stmt = f"{local.group(1)}{local.group(2)}{lhs} = {new_expr};"
            if note and len(stmt) + 1 + len(note) > 120:
                repl = f"{local.group(1)}{note}\n{stmt}\n"  # the comment above when the line would run long
            else:
                repl = stmt + (f" {note}" if note else "") + "\n"
            edits = [(base + local.start(), m.end(), repl)]
        else:
            edits = [(m.start(), m.end(), f"{indent}{lhs} = {new_expr};" + tail)]
        sites.append(Site("msg2std", path, line, "rewrite", f"if-init -> `{lhs} = {NEW}`", edits))
    code = code_only(t)
    for m in re.finditer(r"->Construct\(\)", code):
        line = line_at(t, m.start())
        if line in covered:
            continue
        ls = t[line_start(t, m.start()):line_end(t, m.start())]
        prev = t[line_start(t, max(0, line_start(t, m.start()) - 2)):line_start(t, m.start())]
        if "cRZMessage2Standard" not in ls and "cRZMessage2Standard" not in prev:
            continue
        why = "allocated with ::operator new, not RZMemory" if "operator new" in prev + ls else \
            "a Construct helper or unrecognised shape"
        sites.append(Site("msg2std", path, line, "skip", why))
    return sites


# ---------------------------------------------------------------- raw-storage cRZString / cRZFileName

def storage_re(cls):
    return re.compile(rf"^([ \t]*)alignas\((?:{cls}|4)\)\s+(?:char|unsigned char|uint8_t)\s+(\w+)\[sizeof\({cls}\)\];"
                      r"[ \t]*(//[^\n]*)?\n", re.M)


def cast_re(cls, storage):
    return re.compile(rf"[ \t]*(?:auto|(?:::)?{cls})\s*\*\s*(?:const\s+)?(\w+)\s*=\s*reinterpret_cast<(?:::)?{cls}"
                      rf"\s*\*>\({storage}\);[ \t]*(//[^\n]*)?\n")


TEXT_ARG = re.compile(r'^(?:"(?:\\.|[^"\\])*"|.*(?:\.c_str\(\)|ToChar\(\)|\.data\(\))|\*.*AsInterface\(\)|'
                      r'GameAddress<const char>\(.*\))$')
NPOS = re.compile(r",\s*0u?,\s*(?:0x[fF]{8}u?|std::string::npos|-1)$")


def constructor_args(cls, method, args):
    """The constructor arguments for `p->method(args)`, or (None, reason)."""
    args = args.strip()
    if cls == "cRZFileName":
        if method == "ConstructEmpty" and not args:
            return "", None
        if method == "Construct" and args:
            return (args[1:].strip() if args.startswith("&") else f"*{args}"), None
        return None, f"{cls}::{method}({args}) has no constructor form"
    if method != "Construct":
        return None, f"{cls}::{method} has no constructor form"
    if not args:
        return "", None
    parts = [a for a in re.split(r",(?![^()]*\))", args)]
    if len(parts) == 3:
        return NPOS.sub("", args), None
    if len(parts) == 1 and TEXT_ARG.match(args):
        return args, None
    return None, "one-argument Construct: the argument type picks cIGZString vs cRZString; check by hand"


def rewrite_uses(region, p):
    """The region with pointer uses of `p` turned into object uses."""
    def fn(s):
        # `*p` and `p->` become a placeholder first so the last step's `p` -> `&p` cannot touch them.
        s = re.sub(rf"(?<![\w)\]])\*\s*{p}\b(?!\s*(?:->|\.|\[|\())", "\x00", s)
        s = re.sub(rf"(?<![\w.>:]){p}->", "\x01", s)
        s = re.sub(rf"(?<![\w.>:&]){p}\b(?!\s*\.)", f"&{p}", s)
        return s.replace("\x00", p).replace("\x01", f"{p}.")
    return sub_code(region, fn)


def scan_raw(path, t, cls, kind, matched):
    sites = []
    cands = defaultdict(list)
    for m in storage_re(cls).finditer(t):
        indent, store, comment = m.groups()
        line = line_at(t, m.start())
        sc = twophase.scope_of(t, m.start())
        if not sc or re.search(r"\b(struct|class|union)\b", opener(t, sc[0])):
            sites.append(Site(kind, path, line, "skip", "member storage (needs a real member, by hand)"))
            continue
        c = cast_re(cls, store).match(t, m.end())
        if not c:
            sites.append(Site(kind, path, line, "skip", "storage not wrapped by one local pointer (built by a callee?)"))
            continue
        cands[sc].append((m, c))
    for (lo, hi), group in cands.items():
        if len(group) > 1:
            for m, _ in group:
                sites.append(Site(kind, path, line_at(t, m.start()), "skip",
                                  "several raw objects in one scope (destruction order)"))
            continue
        m, c = group[0]
        site = raw_site(path, t, cls, kind, lo, hi, m, c, matched)
        sites.append(site)
    return sites


def raw_site(path, t, cls, kind, lo, hi, m, c, matched):
    indent, store, scomment = m.groups()
    p, ccomment = c.group(1), c.group(2)
    line = line_at(t, m.start())

    def skip(why):
        return Site(kind, path, line, "skip", why)

    body = t[c.end():hi - 1]
    code = code_only(body)
    if re.search(rf"\b{store}\b", code_only(t[lo:m.start()]) + code):
        return skip(f"storage `{store}` used besides the cast")
    if re.search(rf"\b{p}\s*(?:=(?!=)|\+\+|--)|&\s*{p}\b|\b{p}\s*[!=]=|if\s*\(\s*!?\s*{p}\s*\)", code):
        return skip(f"pointer `{p}` reassigned, tested or its address taken")
    if re.search(rf"\b{p}->(?:mString\.)?~", code):
        return skip("destroyed by a member destructor")
    cons = list(re.finditer(rf"\b{p}->(Construct\w*)\(", code))
    if len(cons) != 1:
        return skip(f"{len(cons)} Construct calls")
    cm = re.compile(rf"^[ \t]*{p}->(Construct\w*)\(([^;]*)\);[ \t]*(//[^\n]*)?\n", re.M).match(body, line_start(
        body, cons[0].start()))
    if not cm or cm.start() != line_start(body, cons[0].start()):
        return skip("Construct is not a whole statement (its result used?)")
    if code_only(body[:cm.start()]).strip():
        return skip("Construct is not the statement after the declaration")
    args, why = constructor_args(cls, cm.group(1), cm.group(2))
    if why:
        return skip(why)
    dess = [d for d in re.finditer(rf"^[ \t]*{p}->Destruct\(\);[ \t]*(//[^\n]*)?\n", body, re.M)]
    if len(dess) != len(re.findall(rf"\b{p}->Destruct\b", code)):
        return skip("Destruct not a whole statement")
    if not dess:
        return skip("never destroyed (a destructor would be added)")
    final = dess[-1]
    rest = code_only(body[final.end():]).strip()
    if rest and not (re.fullmatch(r"return\b[^;]*;", rest) and not re.search(rf"\b{p}\b", rest)):
        return skip("code after the last Destruct (destruction would move later)")
    if twophase.depth_of(body, -1, final.start()) != 0:
        return skip("last Destruct nested")
    life = code[cm.end():final.start()]
    if re.search(r"\b(?:goto|break|continue|throw|longjmp)\b", life):
        return skip("break/continue/goto/throw in the object's lifetime")
    if re.search(r"\[[^\]\n]*\]\s*\(", life):
        return skip("lambda in the object's lifetime")
    if re.search(r"^\s*(?:case\b[^:]*|default\s*):", code_only(t[lo:hi]), re.M):
        return skip("in a switch body")
    for d in dess[:-1]:
        after = code_only(body[d.end():]).lstrip()
        r = re.match(r"return\b[^;]*;", after)
        if not r or re.search(rf"\b{p}\b", r.group(0)):
            return skip("early Destruct not followed by a return")
    early = {d.end() for d in dess[:-1]}
    for r in re.finditer(r"\breturn\b", code[:final.start()]):
        if r.start() < cm.end():
            continue
        k = r.start()
        prev = body.rfind("\n", 0, body.rfind("\n", 0, k) + 1)
        if not any(code_only(body[e:k]).strip() == "" for e in early):
            return skip("a return path without Destruct (the original leaks there)")
    if function_matched(enclosing_function(t, m.start()), matched):
        return skip("function has a verify: match row (byte match)")
    # Edits: the declaration pair becomes the object, the Construct and Destruct statements go, uses are rewritten.
    note = " ".join(x for x in (scomment, ccomment) if x)
    decl = f"{indent}{cls} {p}" + (f"({args})" if args else "") + ";" + (f" {note}" if note else "") + "\n"
    edits = [(m.start(), c.end(), decl)]
    base = c.end()
    cut = [(cm.start(), cm.end())] + [(d.start(), d.end()) for d in dess]
    k = 0
    for s, e in sorted(cut):
        if s > k:
            seg = body[k:s]
            new = rewrite_uses(seg, p)
            if new != seg:
                edits.append((base + k, base + s, new))
        edits.append((base + s, base + e, ""))
        k = e
    seg = body[k:]
    new = rewrite_uses(seg, p)
    if new != seg:
        edits.append((base + k, base + len(body), new))
    return Site(kind, path, line, "rewrite", f"raw {cls} `{p}` -> `{cls} {p}" + (f"({args})" if args else "") + "`",
                edits)


def scan_twophase(path, cls, kind, root=None):
    """tools/twophase.py's verdicts for the file's `cls v; v.Construct(..)` locals: (would convert, [skip Sites])."""
    twophase.set_class(cls)
    n, left = twophase.process(str(Path(root or ROOT) / path), True)
    return n, [Site(kind, path, line, "skip", f"twophase local `{v}`: {why}") for line, v, why in left]


def scan_heap(path, t, cls, kind):
    out = []
    for m in re.finditer(rf"static_cast<(?:::)?{cls}\s*\*>\(\w+\)->Construct\w*\(", code_only(t)):
        out.append(Site(kind, path, line_at(t, m.start()), "skip", f"heap two-phase {cls} (allocator, ownership)"))
    return out


# ---------------------------------------------------------------- autoref (inventory)

AUTOREF = [
    (re.compile(r"reinterpret_cast<RZAutoRef\s*\*>"), "cast to RZAutoRef (a hook-shaped view of a field)"),
    (re.compile(r"^\s*RZAutoRef\s+\w+\s*(?:\{[^}]*\})?\s*;", re.M), "RZAutoRef holder (type unknown; noexcept release)"),
    (re.compile(r"\bRZRefField<"), "RZRefField owner view"),
    (re.compile(r"\bRZAutoRef\s*\*"), "RZAutoRef pointer (helper signature)"),
]


def scan_autoref(path, t):
    out, seen = [], set()
    code = code_only(t)
    for rx, what in AUTOREF:
        for m in rx.finditer(code):
            line = line_at(t, m.start() + (len(m.group(0)) - len(m.group(0).lstrip())))
            if line in seen:
                continue
            seen.add(line)
            out.append(Site("autoref", path, line, "inventory", what))
    return out


# ---------------------------------------------------------------- driver

def apply_edits(t, edits):
    for s, e, r in sorted(edits, key=lambda x: (x[0], x[1]), reverse=True):
        t = t[:s] + r + t[e:]
    return t


def disjoint(sites):
    """The sites (in order) whose edit spans overlap no earlier chosen site's; the rest wait for a rescan."""
    chosen, spans = [], []
    for s in sorted(sites, key=lambda s: min(e[0] for e in s.edits)):
        lo, hi = min(e[0] for e in s.edits), max(e[1] for e in s.edits)
        if all(hi <= a or lo >= b for a, b in spans):
            chosen.append(s)
            spans.append((lo, hi))
    return chosen


def scan_file(path, t, kinds, matched):
    """[Site] for one file's LF text (twophase verdicts not included)."""
    sites = []
    labels = matched.get(path, [])
    if "msg2std" in kinds and "cRZMessage2Standard" in t:
        sites += scan_msg2std(path, t, labels)
    for kind in ("rzstring", "rzfilename"):
        cls = KIND_CLASS[kind]
        if kind in kinds and cls in t:
            sites += scan_raw(path, t, cls, kind, labels)
            sites += scan_heap(path, t, cls, kind)
    if "autoref" in kinds and ("RZAutoRef" in t or "RZRefField" in t):
        sites += scan_autoref(path, t)
    return sites


def gather(paths, root=ROOT):
    files = []
    for a in paths:
        p = Path(a) if Path(a).is_absolute() else Path(root) / a
        if p.is_dir():
            files += sorted(f for f in p.rglob("*") if f.suffix in (".cpp", ".h"))
        elif p.exists():
            files.append(p)
    out = []
    for f in files:
        rel = f.resolve().relative_to(Path(root).resolve()).as_posix()
        if not any(rel.startswith(x) for x in EXCLUDE):
            out.append(rel)
    return sorted(set(out))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("paths", nargs="*", default=["src"])
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--dry-run", action="store_true", help="report only (the default)")
    mode.add_argument("--apply", action="store_true", help="rewrite the files in place")
    ap.add_argument("--kind", default="all", help=f"comma list of {', '.join(KINDS)} (default all)")
    ap.add_argument("--include-matched", action="store_true",
                    help="also rewrite sites in functions with a verify: match row")
    ap.add_argument("--skips-only", action="store_true", help="print only SKIP lines and the counts")
    ap.add_argument("--root", default=str(ROOT), help="tree to scan (default this checkout; paths are relative to it)")
    ap.add_argument("--no-inventory", action="store_true", help="leave out the autoref INVENTORY lines")
    args = ap.parse_args(argv)
    kinds = set(KINDS) if args.kind == "all" else {k.strip() for k in args.kind.split(",") if k.strip()}
    bad = kinds - set(KINDS)
    if bad:
        print(f"sweep_holders: unknown kind(s) {sorted(bad)}; known: {', '.join(KINDS)}", file=sys.stderr)
        return 2
    root = Path(args.root).resolve()
    matched = {} if args.include_matched else matched_rows(root)
    counts = Counter()
    for rel in gather(args.paths, root):
        with open(root / rel, encoding="utf-8", errors="replace", newline="") as fh:
            raw = fh.read()
        crlf = "\r\n" in raw
        t = raw.replace("\r\n", "\n")
        sites = scan_file(rel, t, kinds, matched)
        two = {}
        for kind in ("rzstring", "rzfilename"):
            if kind in kinds and re.search(rf"^[ \t]+(?:::)?{KIND_CLASS[kind]}[ \t]+\w+;", t, re.M):
                n, left = scan_twophase(rel, KIND_CLASS[kind], kind, root)
                two[kind] = n
                sites += left
                counts[(kind, "rewrite")] += n
        for s in sorted(sites, key=lambda s: (s.line, s.kind)):
            counts[(s.kind, s.action)] += 1
            if args.skips_only and s.action != "skip":
                continue
            if args.no_inventory and s.action == "inventory":
                continue
            print(f"{s.action.upper():9} {rel}:{s.line} {s.kind}: {s.reason}")
        for kind, n in two.items():
            if n and not args.skips_only:
                print(f"REWRITE   {rel} {kind}: {n} twophase local(s) (tools/twophase.py --class {KIND_CLASS[kind]})")
        if args.apply:
            new = t
            for _ in range(8):  # nested sites overlap: apply the disjoint ones, rescan, repeat
                todo = [s for s in scan_file(rel, new, kinds, matched) if s.action == "rewrite"]
                chosen = disjoint(todo)
                if not chosen:
                    break
                new = apply_edits(new, [e for s in chosen for e in s.edits])
            if new != t:
                with open(root / rel, "w", encoding="utf-8", newline="") as fh:
                    fh.write(new.replace("\n", "\r\n") if crlf else new)
            for kind, n in two.items():
                if n:
                    twophase.set_class(KIND_CLASS[kind])
                    twophase.process(str(root / rel), False)
    print(f"== {'applied' if args.apply else 'dry run'}: per kind rewrite / skip / inventory")
    for kind in KINDS:
        if kind in kinds:
            print(f"   {kind:<10} {counts[(kind, 'rewrite')]:4} rewrite  {counts[(kind, 'skip')]:4} skip  "
                  f"{counts[(kind, 'inventory')]:4} inventory")
    return 0


if __name__ == "__main__":
    sys.exit(main())
