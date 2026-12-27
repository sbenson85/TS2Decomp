#!/usr/bin/env python3
"""Interfaces declared more than once: does each copy have the same slots? Read-only; reads src/**/*.h and, for --views,
db/methods/*.jsonl.

A COM interface is known by its IID, so two classes with one IID are two views of the same vtable. When their slots
differ, a call through one view passes the wrong arguments or reads a result that isn't there, and no compiler sees it
because the views are different types (or, under one name, two definitions the linker merges without a word).

    tools/py -I tools/iface_audit.py                    # the summary and every group with an ABI difference
    tools/py -I tools/iface_audit.py --all              # also the others that differ, and placeholder slots
    tools/py -I tools/iface_audit.py --filter Fresh     # groups with a class, file or IID matching the text
    tools/py -I tools/iface_audit.py --json
    tools/py -I tools/iface_audit.py --views            # results a generated view declares wider than src/ does

Two kinds of group: classes with one IID (`static constexpr uint32_t kIid / kIID / kInterfaceId = 0x...` in the class),
and classes of one qualified name defined in several headers. A class counts as a view only when it declares slots of its
own (a virtual that is no `override`), so an implementation that repeats its interface's IID is left out.

Differences, worst first:
  arguments   the slot takes a different number of stack bytes
  result      void against a value, a different width (bool against a 32-bit value: the upper bytes are junk) or register
  slots       one view declares fewer slots. An unfinished tail is safe to call through, so it is no ABI difference
  type        same bytes, other types (`const uint32_t *` against `const cGZPersistResourceKey &`)
  unnamed     one view has only a placeholder there (`virtual void UnidentifiedSlot6() = 0;`): nothing can call through
              it, but the other view knows the slot
tools/guard.py refuses a branch that adds a duplicate (new_duplicates below); those already on the base stay until a lane
unifies them.

--views compares the generated caller views (`ifaces::X`, tools/ifacegen.py from db/methods/) with the interfaces of the
same vtable in src/: the one of the same name, and those of the primary base chain of the class whose vtable the fact
describes. A result wider in the view than in src/ is a bug in waiting: our method writes `al`, the caller tests `eax`, and
the junk above it reads as true. The right width is what the original's callers and callee do (tools/retwidth.py); correct
the fact with tools/ghidra.py annotate. Exits 1 for a wider result that is not in KNOWN_WIDER, and for a row there that is
no longer wider.

A by-value type of unknown size (a class, an enum) is compared by its name only. Slots are counted as MSVC lays them out:
after the first base's slots (3 of cIGZUnknown; none after a virtual base), overloads of one name together in reverse order; where every slot of a view
has a `// N` comment, the comments are used.
"""
import argparse
import functools
import json
import os
import re
import sys
from collections import defaultdict, namedtuple
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cpp_ast  # noqa: E402
import ifacegen  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IID = re.compile(r"\b(?:kIid|kIID|kInterfaceId|kInterfaceID)\s*=\s*(0x[0-9a-fA-F]+)")
SLOT_COMMENT = re.compile(r"//[^\S\n]*(?:slot[^\S\n]+)?(\d+)\b")
ROOT_SLOTS = {"cIGZUnknown": 3}  # it may be only forward-declared in what is scanned
KINDS = ("arguments", "result", "slots", "type", "unnamed")
ABI = ("arguments", "result")

SIZES = {"bool": 1, "char": 1, "int8_t": 1, "uint8_t": 1, "short": 2, "int16_t": 2, "uint16_t": 2, "wchar_t": 2,
         "char16_t": 2, "int": 4, "long": 4, "unsigned": 4, "int32_t": 4, "uint32_t": 4, "size_t": 4, "intptr_t": 4,
         "uintptr_t": 4, "HRESULT": 4, "float": 4, "double": 8, "int64_t": 8, "uint64_t": 8, "void": 0}

PLACEHOLDER = re.compile(r"(?:Unidentified|Unknown|Slot|Reserved)\w*$")

Method = namedtuple("Method", "name result params line pure", defaults=(False,))
View = namedtuple("View", "name path line iid slots first")  # slots: {slot: Method}, of the class itself
Difference = namedtuple("Difference", "kind slot text")


def _type_text(node, declarator_of):
    """A parameter's or method's type without its name: `const cGZPersistResourceKey &`, `uint32_t`."""
    words = [cpp_ast.text_of(c) for c in node.children if c.type == "type_qualifier"]
    kind = node.child_by_field_name("type")
    words.append(re.sub(r"^(?:class|struct|enum)\s+", "", cpp_ast.text_of(kind)) if kind is not None else "?")
    around, at = "", declarator_of
    while at is not None and at.type not in ("function_declarator", "abstract_function_declarator"):
        around += "".join(c.type for c in at.children if c.type in ("*", "&", "&&", "["))
        at = (at.child_by_field_name("declarator")
              or next((c for c in at.named_children if c.type.endswith("declarator")), None))
    if at is not None and declarator_of is not None and node.type.endswith("parameter_declaration"):
        around += "*"  # a function pointer, or a function that decays to one
    text = " ".join(" ".join(words).split()) + (" " + around.replace("[", "*") if around else "")
    return re.sub(r"\s*::\s*", "::", text)


def size_of(type_text):
    """The bytes of a type, or None where only its declaration could tell."""
    if type_text.endswith(("*", "&")):
        return 4
    words = [w for w in type_text.replace("std::", "").split() if w not in ("const", "volatile", "signed")]
    if words[:1] == ["unsigned"] and len(words) > 1:
        words = words[1:]
    if words[:2] == ["long", "long"]:
        return 8
    return SIZES.get(words[0]) if words else None


def _methods(src, body, text):
    """([Method] of the class's own new slots in declaration order, [the slot in each one's comment or None])."""
    methods, comments = [], []
    for member in body.named_children:
        if member.type not in ("field_declaration", "declaration", "function_definition"):
            continue
        words = [c.type for c in member.children]
        if "virtual" not in words and not any(cpp_ast.text_of(c) == "virtual" for c in member.children[:3]):
            continue
        start, end = src.span(member)
        if re.search(r"\b(?:override|final)\b", cpp_ast.blank_literals(text[start:end])):
            continue
        declarator = member.child_by_field_name("declarator")
        function = next(iter(cpp_ast.nodes(member, "function_declarator")), None)
        if function is None:
            continue
        name = cpp_ast.function_name(function)
        params = tuple(_type_text(p, p.child_by_field_name("declarator")) if p.type != "variadic_parameter" else "..."
                       for p in cpp_ast.named(function.child_by_field_name("parameters")))
        params = () if params == ("void",) else params
        result = "" if name.startswith("~") else _type_text(member, declarator)
        pure = re.search(r"=\s*0\s*;?\s*$", cpp_ast.blank_literals(text[start:end])) is not None
        methods.append(Method(name, result, params, src.row_of(start) + 1, pure))
        line_end = text.find("\n", end)
        found = SLOT_COMMENT.search(text[end:line_end if line_end >= 0 else len(text)])
        comments.append(int(found.group(1)) if found else None)
    return methods, comments


def _msvc_order(methods):
    """Overloads of one name stand together where the first is declared, the last declared first."""
    groups = {}
    for m in methods:
        groups.setdefault(m.name, []).insert(0, m)
    return [m for group in groups.values() for m in group]


def _scope(node):
    names = []
    for up in cpp_ast.ancestors(node):
        if up.type in ("namespace_definition", "class_specifier", "struct_specifier"):
            name = up.child_by_field_name("name")
            names.append(cpp_ast.spelled(name) if name is not None else "")
    return "::".join(n for n in reversed(names) if n)


@functools.lru_cache(maxsize=None)
def read_header(path, text):
    """[(qualified name, bases, iid or None, line, [Method], [comment slot])] of the classes `text` defines."""
    out = []
    if "virtual" not in text and not IID.search(text):
        return out
    src = cpp_ast.parse_cpp(text)
    for node in cpp_ast.nodes(src.root, "class_specifier", "struct_specifier"):
        body, name = node.child_by_field_name("body"), node.child_by_field_name("name")
        if body is None or name is None:
            continue
        iid = None
        for member in body.named_children:
            found = IID.search(cpp_ast.text_of(member)) if member.type in ("field_declaration", "declaration") else None
            if found:
                iid = int(found.group(1), 16)
                break
        methods, comments = _methods(src, body, text)
        scope = _scope(node)
        bases = cpp_ast.base_classes(node)
        clause = next((c for c in node.children if c.type == "base_class_clause"), None)
        if clause is not None and re.match(r":\s*(?:public\s+)?virtual\b", cpp_ast.text_of(clause)):
            bases = ("", *bases)  # its own slots are a vtable of their own
        out.append((f"{scope}::{cpp_ast.spelled(name)}" if scope else cpp_ast.spelled(name), bases,
                    iid, src.row_of(src.span(node)[0]) + 1, methods, comments))
    return out


Declared = namedtuple("Declared", "name path line iid bases abstract")


def declared(path, text):
    """[Declared] of the classes in a header that declare slots of their own: what counts as a view of an interface."""
    return [Declared(name, path, line, iid, bases, any(m.pure for m in methods))
            for name, bases, iid, line, methods, _ in read_header(path, text) if methods]


def _short(name):
    return name.rsplit("::", 1)[-1]


def is_interface(name):
    return re.match(r"cI[A-Z]", _short(name)) is not None


# IIDs that the original game genuinely reuses across distinct interfaces with different vtables/slots.
REUSED_IIDS = {
    0x0C8E6AC0: frozenset({"cITSWinProcLotCatalog", "cITSWinProcFamilyCatalog"}),
    0xAC8D4D7C: frozenset({"cITSWinProcLotThumbnail", "cITSWinProcFamilyThumbnail"}),
    0x0CAA12A8: frozenset({"cITSWinProcInterestThumbnail", "cITSWinProcEnthusiasmThumbnail"}),
}


def same_interface(a, b, game_names=frozenset()):
    """Why two classes are views of one interface ("IID 0x...", "name cIFoo"), or None. One interface name in two scopes is
    one interface, unless `game_names` (the RTTI names, db/classes.jsonl) has both: the game has a cIShape in nGZCompGeom and
    in nGZSceneGraph, but no jewelry::cITSShoppingCart. Implementations are not views, though they repeat the IID: a class that
    derives from the other, or one with an IID but no pure slot (cHitResourceFactory and cTSResourceFactoryStringSet)."""
    if _short(a.name) in map(_short, b.bases) or _short(b.name) in map(_short, a.bases):
        return None
    if a.iid is not None and a.iid == b.iid and (a.abstract and b.abstract or _short(a.name) == _short(b.name)):
        reused = REUSED_IIDS.get(a.iid)
        if reused and _short(a.name) != _short(b.name) and {_short(a.name), _short(b.name)} <= reused:
            return None
        return f"IID 0x{a.iid:08x}"
    if is_interface(a.name) and _short(a.name) == _short(b.name) and \
            (a.name == b.name or not {a.name, b.name} <= game_names):
        return f"name {_short(a.name)}"
    return None


def new_duplicates(before, after, tip, game_names=frozenset()):
    """[(Declared, Declared, why)]: the interface declarations a branch adds, each with one of the same interface in another
    header. `before` and `after`: {path: text} of the headers it changes at its merge base and on the branch (a renamed one
    under its new path in both); `tip`: the base's headers now, at least those that mention an interface the branch declares.
    Only a class that is new in its header counts, and only when the merge leaves more headers with the interface than the base
    has: duplicates already there, and one moved between headers, are not the branch's."""
    base = [d for path, text in sorted(tip.items()) for d in declared(path, text)]
    ours = [d for path, text in sorted(after.items()) for d in declared(path, text)]
    gone = set(after) | {path for path in before if path not in after}
    merged = [d for d in base if d.path not in gone] + ours
    out = []
    for new in ours:
        was = [d for d in declared(new.path, before.get(new.path, "")) if d.name == new.name]
        if any(d.iid is None or d.iid == new.iid for d in was):
            continue
        others = [(d, why) for d in merged if d.path != new.path and (why := same_interface(new, d, game_names))]
        had = {d.path for d in base if d.name == new.name or same_interface(new, d, game_names)}
        if others and len({d.path for d, _ in others}) + 1 > len(had):
            out.append((new, *others[0]))
    return out


def views(headers):
    """[View] of the classes with slots of their own in `headers` ({path: text})."""
    raw = [(path, *cls) for path, text in sorted(headers.items()) for cls in read_header(path, text)]
    by_name = defaultdict(list)
    for row in raw:
        by_name[row[1].rsplit("::", 1)[-1]].append(row)

    def slot_count(name, path, seen=()):
        """The slots of the primary vtable of a class as seen from `path`, or None when a base isn't known."""
        short = name.rsplit("::", 1)[-1]
        if short in ROOT_SLOTS:
            return ROOT_SLOTS[short]
        rows = by_name.get(short, ())
        rows = [r for r in rows if r[0] == path] or rows
        if not rows or short in seen:
            return None
        _, _, bases, _, _, methods, _ = rows[0]
        first = slot_count(bases[0], rows[0][0], (*seen, short)) if bases[:1] not in ((), ("",)) else 0
        return first + len(methods) if first is not None else None

    out = []
    for path, name, bases, iid, line, methods, comments in raw:
        if not methods:
            continue
        first = slot_count(bases[0], path) if bases[:1] not in ((), ("",)) else 0
        if None not in comments and len(set(comments)) == len(comments):
            slots = dict(zip(comments, methods))
        elif first is not None:
            slots = dict(enumerate(_msvc_order(methods), first))
        elif comments[0] is not None:
            slots = dict(enumerate(_msvc_order(methods), comments[0]))
        else:
            continue  # an unknown base: nothing to number the slots from
        out.append(View(name, path, line, iid, slots, min(slots)))
    return out


def _stack_bytes(params):
    sizes = [size_of(p) for p in params]
    return None if None in sizes or "..." in params else sum((s + 3) & ~3 for s in sizes)


def _register(type_text):
    return "st0" if type_text.split()[-1:] in (["float"], ["double"]) else "eax"


def _placeholder(method):
    """What a made-up method doesn't know: its result, its arguments."""
    made_up = PLACEHOLDER.match(method.name) is not None
    return made_up and method.result == "void", made_up and not method.params


def compare(a, b):
    """[Difference] between two views of one interface, over the slots both declare and then their counts."""
    out = []
    for slot in sorted(set(a.slots) & set(b.slots)):
        x, y = a.slots[slot], b.slots[slot]
        where = f"slot {slot} {x.name} / {y.name}"
        no_result, no_params = (any(pair) for pair in zip(_placeholder(x), _placeholder(y)))
        if x.params != y.params:
            sizes = _stack_bytes(x.params), _stack_bytes(y.params)
            text = f"{where}: ({', '.join(x.params)}) / ({', '.join(y.params)})"
            # Different counts of parameters whose sizes aren't all known are still a difference to look at.
            differs = sizes[0] != sizes[1] if None not in sizes else len(x.params) != len(y.params)
            kind = "unnamed" if no_params else "arguments" if differs else "type"
            out.append(Difference(kind, slot, text))
        if x.result != y.result:
            sizes = size_of(x.result), size_of(y.result)
            differs = None not in sizes and (sizes[0] != sizes[1] or _register(x.result) != _register(y.result))
            differs = differs or "void" in (x.result, y.result) or "" in (x.result, y.result)
            out.append(Difference("unnamed" if no_result else "result" if differs else "type", slot,
                                  f"{where}: returns {x.result or 'nothing (destructor)'} / "
                                  f"{y.result or 'nothing (destructor)'}"))
    if max(a.slots) != max(b.slots):
        out.append(Difference("slots", None, f"slots {a.first}-{max(a.slots)} / {b.first}-{max(b.slots)}"))
    return sorted(out, key=lambda d: (KINDS.index(d.kind), d.slot or 0))


def audit(headers):
    """[{key, views, pairs: [(View, View, [Difference])]}], the worst groups first. The first view (the one with most
    slots) is compared with each other one, so a group of n gives n - 1 pairs."""
    groups = defaultdict(list)
    found = views(headers)
    for view in found:
        if view.iid is not None:
            groups[f"iid 0x{view.iid:08x}"].append(view)
    for view in found:
        groups[f"name {view.name}"].append(view)
    out, seen = [], set()
    for key, members in groups.items():
        identity = frozenset((v.path, v.line) for v in members)
        if len(members) < 2 or any(identity <= other for other in seen):
            continue
        seen.add(identity)
        members = sorted(members, key=lambda v: (-len(v.slots), v.path, v.line))
        out.append({"key": key, "views": members,
                    "pairs": [(members[0], other, compare(members[0], other)) for other in members[1:]]})
    return sorted(out, key=lambda g: ([-n for n in counts(g)], g["key"]))


def counts(group):
    """The differences of a group by KINDS."""
    kinds = [d.kind for _, _, differences in group["pairs"] for d in differences]
    return [kinds.count(k) for k in KINDS]


def report(groups, everything=False):
    lines = []
    with_abi = [g for g in groups if any(counts(g)[:len(ABI)])]
    other = [g for g in groups if g not in with_abi and any(counts(g))]
    totals = [sum(c) for c in zip(*map(counts, groups))] or [0] * len(KINDS)
    lines.append(f"{len(groups)} interfaces declared more than once: {len(with_abi)} with ABI differences, {len(other)} "
                 f"that differ in declared slots, type names or placeholders only, {len(groups) - len(with_abi) - len(other)} the same")
    lines.append("differences: " + ", ".join(f"{n} {k}" for k, n in zip(KINDS, totals)))
    for group in with_abi + (other if everything else []):
        lines.append(f"\n{group['key']}: " + ", ".join(f"{n} {k}" for k, n in zip(KINDS, counts(group)) if n))
        for a, b, differences in group["pairs"]:
            shown = [d for d in differences if everything or d.kind != "unnamed"]
            if not shown:
                continue
            lines.append(f"  {a.name} {a.path}:{a.line}")
            lines.append(f"  {b.name} {b.path}:{b.line}")
            lines += [f"    {d.kind:<9}  {d.text}" for d in shown]
    return "\n".join(lines)


Wider = namedtuple("Wider", "view slot name result where src src_name src_result path line")

# The rows --views finds and nobody has judged yet: (view, slot). Every call through them casts, masks or drops the result.
# Correct the fact, then delete the row; never add one for a new fact.
KNOWN_WIDER = frozenset((view, slot) for view, slots in {
    "cGZBufferFontRenderer": (5, 6), "cIGZAny": (1,), "cIGZPersistDBRecord": (11,), "cIGZWin": (168,),
    "cIPartitionManager": (79, 80), "cITSBehaviorNode": (13,), "cITSCatalogResource": (8,), "cITSNHoodOccupant": (3,),
    "cITSObjectGroup": (7,), "cITSRelationshipTable": (3, 4), "cITSUIThumbnailService": (14, 15, 17, 31, 36, 63),
    "cITSWantInstance": (0,), "cLocomotable": (40,), "cTSObject": (152, 182),
}.items() for slot in slots)


def wider_results(facts, headers):
    """[Wider] of the method facts (ifacegen.load) whose result is wider than the same slot's in `headers`."""
    by_name, bases_of = defaultdict(list), {}
    for view in views(headers):
        by_name[_short(view.name)].append(view)
    for path, text in sorted(headers.items()):
        for name, bases, *_ in read_header(path, text):
            if bases[:1] not in ((), ("",)):
                bases_of.setdefault(_short(name), _short(bases[0]))
    names = {f["iface"]: f["iface"] for f in facts}
    names.update(ifacegen.aliases_of(facts))
    out = {}
    for f in facts:
        if "slot" not in f:
            continue
        found = list(by_name[_short(f["iface"])])
        cls = _short(f["class"]) if f.get("class") and not f.get("vtable", 0) else None
        chain = set()
        while cls and cls not in chain:  # each class of the chain declares its own slots of the one vtable
            chain.add(cls)
            found += by_name[cls]
            cls = bases_of.get(cls)
        result, _ = ifacegen.signature(f, names)
        for view in found:
            ours = view.slots.get(f["slot"])
            if ours is None or _placeholder(ours)[0]:
                continue
            sizes = size_of(result), size_of(ours.result)
            if None in sizes or 0 in sizes or sizes[0] <= sizes[1] or _register(result) != _register(ours.result):
                continue
            if _register(result) == "st0":
                continue  # float and double come back in the same register
            out.setdefault((f["iface"], f["slot"], view.path, view.line),
                           Wider(f["iface"], f["slot"], f["name"], result, f["_where"], view.name, ours.name, ours.result,
                                 view.path, ours.line))
    return [out[key] for key in sorted(out)]


def judge_wider(rows, known=KNOWN_WIDER):
    """(new rows, keys of `known` that nothing backs any more)."""
    return [r for r in rows if (r.view, r.slot) not in known], sorted(known - {(r.view, r.slot) for r in rows})


def report_views(rows, known=KNOWN_WIDER):
    new, stale = judge_wider(rows, known)
    lines = [f"{'known ' if (r.view, r.slot) in known else 'WIDER '}ifaces::{r.view} slot {r.slot} {r.name}: {r.result} "
             f"(db/methods/{r.where}), {r.src}::{r.src_name}: {r.src_result} ({r.path}:{r.line})" for r in rows]
    lines += [f"STALE KNOWN_WIDER ({view}, {slot}): the view is no longer wider, delete the row" for view, slot in stale]
    lines.append(f"{len(rows)} results wider in a generated view than in src/: {len(new)} new, {len(rows) - len(new)} known"
                 + (f"; {len(stale)} stale known rows" if stale else ""))
    return "\n".join(lines)


def load_headers(root=ROOT):
    out = {}
    for folder, _, files in os.walk(os.path.join(root, "src")):
        for name in files:
            if name.endswith((".h", ".hpp")):
                path = os.path.join(folder, name)
                with open(path, encoding="utf-8-sig", errors="replace") as f:
                    out[os.path.relpath(path, root).replace("\\", "/")] = f.read()
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--all", action="store_true", help="also show differences that change no bytes")
    ap.add_argument("--filter", help="only groups with this text in their IID, a class or a file")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--views", action="store_true", help="results wider in a generated view than in src/ (exit 1 if new)")
    args = ap.parse_args()
    if args.views:
        rows = wider_results(ifacegen.load(Path(ROOT) / "db"), load_headers())
        print(report_views(rows))
        return 1 if any(judge_wider(rows)) else 0
    groups = audit(load_headers())
    if args.filter:
        want = args.filter.lower()
        groups = [g for g in groups
                  if want in " ".join([g["key"], *(f"{v.name} {v.path}" for v in g["views"])]).lower()]
    if args.json:
        print(json.dumps([{"key": g["key"], "views": [f"{v.path}:{v.line} {v.name}" for v in g["views"]],
                           "pairs": [{"a": f"{a.path}:{a.line}", "b": f"{b.path}:{b.line}",
                                      "differences": [d._asdict() for d in ds]} for a, b, ds in g["pairs"]]}
                          for g in groups], indent=1))
    else:
        print(report(groups, args.all))
    return 0


if __name__ == "__main__":
    sys.exit(main())
