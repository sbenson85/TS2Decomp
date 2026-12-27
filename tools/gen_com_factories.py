"""Wires the COM directors' class factories (src/rz/COMDirectorData.cpp) to our C++ symbols.

    tools/py -I tools/gen_com_factories.py --write     fill in the factories we own, regenerate their cells
    tools/py -I tools/gen_com_factories.py --check     exit 1 when --write would change something, or a factory that is
                                                       verified or replaced can't be wired
    tools/py -I tools/gen_com_factories.py --stats     wired and open factories per director, and why each hooked one is
                                                       open (--open lists every open factory)

The rows of kSteps and kAudioClasses in COMDirectorData.cpp are the source: their order, class ids and factory RVAs came
from the game's constructors and are never changed here. Only the last field of a factory row is generated:

    {kAddCls, 0x9d332114, 0x98c0a0, OURS(nGZNumerics::cPerlinNoise::Create)},    ours: registered directly
    {kAddCls, 0x7c4db529, 0x5c2686, nullptr},                                    still the game's: its address is

A factory is ours when db/status has it `verified`, or `replaced` under a contract (docs/contracts/), and a hook table
(src/hook/tables/) names its replacement. The symbol is the hook's target, so the hook has to name the factory itself: a
function of the table's own that calls it is in no header (--stats says so).

No file can include the several hundred class headers at once, and a second, partial definition of a class would break the
one-definition rule. So a row points at a cell, a constant that holds the factory's address: src/rz/COMFactories.h declares
the cells, each in a namespace that spells its class (comdir::ours::nGZNumerics::cPerlinNoise::Create), and one generated
file per director, src/rz/factories/<director>.cpp, includes its classes' own headers and defines them. A header that
changed can't leave a cell behind: the file no longer compiles until the tool runs again. COMDirectors_WiredFactories
compares each cell with its hook's target.

The open rows go to standalone/unbuilt_factories_table.h: without the game's image there is no factory at their address, and
standalone/unbuilt_factories.cpp registers one that says which class is missing. The class names are db/annotations.jsonl's
(the factory's name there without its last part). tools/noimage_gates.py holds the number of open rows down
("unwired_factories" in tools/noimage_gates.json).
"""
import argparse
import json
import re
import sys
from collections import namedtuple
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cpp_ast  # noqa: E402
from cppscan import strip_comments  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
DATA = "src/rz/COMDirectorData.cpp"
CELLS = "src/rz/COMFactories.h"
SHARDS = "src/rz/factories"
UNBUILT = "standalone/unbuilt_factories_table.h"
ANNOTATIONS = "db/annotations.jsonl"
AUDIO = "cTSAudioCOMDirector"
# The classes of the factories that Ghidra has no function for, or knows by a name without a class: annotations can't give
# them. Each is the class whose vtable the factory stores.
CLASSES = {
    0x416180: "cTSPersistResourceT<cEdithObjectDefinition>",
    0x5ec872: "nTSUICAS::cTSUICASComponentClothing",
    0x68465b: "cTSUserToolDebug",
    0x699b49: "cTSUserToolFloorVisibility",
    0x6ab0c0: "cTSUserToolRoofPattern",
    0x74107c: "cTSWinReiaPlayer",
    0xb027e0: "nGZCommandParser::cBaseParser",
}

STEP_ROW = re.compile(r"^(    \{(kAddCls\w*), (0x[0-9a-f]+), (0x[0-9a-f]+), )([^\n]*?)(\},)$", re.M)
AUDIO_ROW = re.compile(r"^(    \{(0x[0-9a-f]+), (0x[0-9a-f]+), )([^\n]*?)(\},)$", re.M)
STEP = re.compile(r"^    \{kAdd\w+, ", re.M)
SPEC = re.compile(r'^    \{"([\w:]+)", (?:\w+, ){6}(\d+), (\d+), ', re.M)
HOOK_ROW = re.compile(r'\{\s*"([^"]+)",\s*(0x[0-9a-fA-F]+),\s*\d+,\s*0x[0-9a-fA-F]+,(.*?)\}\s*(?=[,}])', re.S)
TARGET = re.compile(r"&\s*((?:::)?[A-Za-z_]\w*(?:::[A-Za-z_]\w*)*)")
USING_NAMESPACE = re.compile(r"\busing\s+namespace\s+([\w:]+)\s*;")
USING_NAME = re.compile(r"\busing\s+((?:\w+::)+(\w+))\s*;")
ALIAS = re.compile(r"\b(?:using|namespace)\s+(\w+)\s*=\s*([\w:]+)\s*;")
Row = namedtuple("Row", "director direct clsid rva field")            # direct: a creating function (iid, out)
Hook = namedtuple("Hook", "name target table")
# scope: the names of the namespaces and the class around it; header: the file under src/ that declares it (for a class that
# is an alias of a template's instance, `using cChannelTypeF1 = cChannelTypeF<1>;`, the alias).
Factory = namedtuple("Factory", "scope name header")


class Unresolved(Exception):
    """Why a factory can't be wired, in words for --stats."""


# ---------------------------------------------------------------- what we read

def parse_rows(text):
    """[Row] of COMDirectorData.cpp's factories, in file order."""
    spans = []
    for name, first, count in SPEC.findall(text):
        spans.append((int(first), int(first) + int(count), name))
    starts = [m.start() for m in STEP.finditer(text)]
    index = {at: i for i, at in enumerate(starts)}
    rows = []
    for m in STEP_ROW.finditer(text):
        at = index[m.start()]
        director = next((name for first, end, name in spans if first <= at < end), None)
        if director is None:
            raise ValueError(f"{DATA}: step {at} belongs to no director of kDirectorSpecs")
        rows.append(Row(director, m[2] == "kAddClsDirect", int(m[3], 16), int(m[4], 16), m[5]))
    rows += [Row(AUDIO, False, int(m[2], 16), int(m[3], 16), m[4]) for m in AUDIO_ROW.finditer(text)]
    if len({r.rva for r in rows}) != len(rows):
        raise ValueError(f"{DATA}: a factory is registered twice")
    return rows


OURS_STATUSES = ("verified", "replaced")  # reimplemented alone is not enough: nothing has tested it


def ours_rvas(root):
    """The RVAs whose status makes a replacement ours to register: verified, or replaced under a contract."""
    out = set()
    for f in sorted((root / "db/status").glob("*.jsonl")):
        for line in f.read_text(encoding="utf-8").splitlines():
            if line.strip():
                row = json.loads(line)
                if row.get("status") in OURS_STATUSES:
                    out.add(int(row["rva"], 16))
    return out


def read_hooks(root):
    """{rva: Hook} of the hook tables' rows. A target is the last `&name` of the row's replacement."""
    out = {}
    for f in sorted((root / "src/hook/tables").glob("*.cpp")):
        text = strip_comments(f.read_text(encoding="utf-8", errors="replace"), keep_strings=True)
        for m in HOOK_ROW.finditer(text):
            names = TARGET.findall(m[3])
            out[int(m[2], 16)] = Hook(m[1], names[-1] if names else None, f)
    return out


class Headers:
    """The class definitions of src/'s headers, found by name; a file is parsed when a name first leads to it."""

    def __init__(self, root):
        self.src = root / "src"
        self.files = {}
        for f in sorted((root / "src").rglob("*.h")):
            self.files[f] = f.read_text(encoding="utf-8", errors="replace")
        self.outlines = {}
        self.words = {}
        for f, text in self.files.items():
            for m in re.finditer(r"\b(?:class|struct)\s+(\w+)", text):
                self.words.setdefault(m[1], []).append(f)

    def path(self, f):
        """How an #include names the header."""
        return f.relative_to(self.src).as_posix()

    def outline(self, f):
        if f not in self.outlines:
            text = self.files[f]
            code = cpp_ast.blank_code(text)
            self.outlines[f] = (code, cpp_ast.outline(text, code))
        return self.outlines[f]

    def scopes_of(self, scopes, i):
        """((kind, name)...) of the namespaces and classes around scope `i`, outermost first."""
        out = []
        i = scopes[i].parent
        while i is not None:
            if scopes[i].kind != "linkage":
                out += [("namespace", n) if scopes[i].kind == "namespace" else (scopes[i].kind, n)
                        for n in reversed(scopes[i].name.split("::"))]
            i = scopes[i].parent
        return tuple(reversed(out))

    def classes(self, name):
        """[(qualified name, scope, key, file, index in the outline)] of the definitions of class `name`."""
        out = []
        for f in dict.fromkeys(self.words.get(name, ())):
            code, scopes = self.outline(f)
            for i, s in enumerate(scopes):
                if s.kind == "class" and s.name == name:
                    header = code[cpp_ast.after_access_labels(code, s.start):s.open]
                    key = re.search(rf"\b(class|struct)\b[^<>:]*\b{name}\b", header)[1]
                    scope = self.scopes_of(scopes, i) + ((key, name),)
                    out.append(("::".join(n for _, n in scope), scope, key, f, i))
        return out

    def instances(self, name):
        """[(namespace, template name, arguments, file)] of `using name = cFoo<...>;` at namespace level."""
        out = []
        for f, text in self.files.items():
            if name in text:
                code, scopes = self.outline(f)
                for m in re.finditer(rf"\busing\s+{name}\s*=\s*(\w+)\s*<([\w, ]+)>\s*;", code):
                    around = cpp_ast.enclosing_scopes(scopes, m.start())
                    if all(s.kind == "namespace" for s in around):
                        out.append(("::".join(s.name for s in around), m[1], m[2], f))
        return out


# ---------------------------------------------------------------- from a hook's target to a declaration

def follow(target, table):
    """The names target `target` of a hook table can mean, most specific first: through its aliases and its using
    directives."""
    head, _, rest = target.lstrip(":").partition("::")
    for name, full in ALIAS.findall(table) + [(m[1], m[0]) for m in USING_NAME.findall(table)]:
        if name == head:
            head = full
    target = f"{head}::{rest}" if rest else head
    return [target] + [f"{ns}::{target}" for ns in USING_NAMESPACE.findall(table)]


def access_at(code, scope, start, key):
    """`public`, `protected` or `private` at offset `start` of class `scope`."""
    access = "public" if key == "struct" else "private"
    body = list(code[scope.open + 1:cpp_ast.after_access_labels(code, start)])
    depth = 0
    for i, c in enumerate(body):
        depth -= c == "}"
        if depth:
            body[i] = " "
        depth += c == "{"
    for m in re.finditer(r"\b(public|protected|private)\s*:(?!:)", "".join(body)):
        access = m[1]
    return access


def parameters_match(params, direct):
    params = " ".join(params.split())
    if direct:
        return re.fullmatch(r"(?:uint32_t|unsigned)(?: \w+)?, void ?\*\*(?: ?\w+)?", params) is not None
    return params in ("", "void")


def member_factories(names, direct, headers):
    """[(Factory, inline)] of static member `names[k]` with a factory's parameters."""
    out = []
    for target in names:
        owner, _, name = target.rpartition("::")
        if not owner:
            continue
        space, _, last = owner.rpartition("::")
        classes = [(c, c[3]) for c in headers.classes(last) if c[0] == owner]
        if not classes:
            for around, template, _, alias in headers.instances(last):
                if around == space:
                    classes += [(c, alias) for c in headers.classes(template) if c[0] == f"{space}::{template}".lstrip(":")]
        for (full, scope, key, f, i), header in classes:
            code, scopes = headers.outline(f)
            for s in scopes:
                if s.parent != i or s.kind not in ("member", "function"):
                    continue
                start = cpp_ast.after_access_labels(code, s.start)
                text = re.sub(r"\b__declspec\s*\(\s*\w+\s*\)", " ", code[start:s.close if s.open is None else s.open])
                m = re.fullmatch(rf"((?:[^()]|\[\[[^\]]*\]\])*?)\b{name}\s*\(([^()]*)\)\s*(?:noexcept\s*)?", text)
                if not m or not re.search(r"\bstatic\b", m[1]) or not parameters_match(m[2], direct):
                    continue
                if any(kind != "namespace" for kind, _ in scope[:-1]):
                    raise Unresolved(f"{full} is a class inside a class")
                inline = s.kind == "function" or re.search(
                    rf"\binline\b[^;{{}}()]*\b{last}::{name}\s*\(", code) is not None
                if access_at(code, scopes[i], s.start, key) != "public":
                    raise Unresolved(f"{full}::{name} is not public")
                out.append((Factory(tuple(n for _, n in scope[:-1]) + (last,), name, headers.path(header)), inline))
        if out:
            break
    return out


def free_factories(names, direct, headers):
    out = []
    for target in names:
        around, _, name = target.rpartition("::")
        for f, text in headers.files.items():
            if name not in text:
                continue
            code, scopes = headers.outline(f)
            for m in re.finditer(rf"(?<=[;}}\n])([ \t]*(?:[\w:]+[ \t]+)*[\w:]+[ \t]*\**[ \t]*(?:__cdecl[ \t]+)?)\b{name}\s*"
                                 r"\(([^()]*)\)\s*([;{])", code):
                scope = cpp_ast.enclosing_scopes(scopes, m.start(2))
                if any(s.kind not in ("namespace", "linkage") for s in scope) or not parameters_match(m[2], direct):
                    continue
                if "::".join(s.name for s in scope if s.kind == "namespace") != around or "return" in m[1].split():
                    continue
                out.append((Factory(tuple(n for n in around.split("::") if n), name, headers.path(f)), m[3] == "{"))
        if out:
            break
    return out


def resolve(hook, direct, headers):
    """The Factory a hook's target names, or Unresolved."""
    if hook.target is None:
        raise Unresolved(f"hook {hook.name}: no `&function` in its replacement")
    table = strip_comments(hook.table.read_text(encoding="utf-8", errors="replace"), keep_strings=True)
    names = follow(hook.target, table)
    found = member_factories(names, direct, headers) or free_factories(names, direct, headers)
    if not found:
        raise Unresolved(f"{hook.target} ({hook.table.name}): no header of src/ declares it as a factory")
    where = {factory.header for factory, _ in found}
    if len(where) > 1:
        raise Unresolved(f"{hook.target} ({hook.table.name}): declared in several headers: {', '.join(sorted(where))}")
    if any(inline for _, inline in found):
        raise Unresolved(f"{hook.target}: defined in its header, so no object file is sure to hold it")
    return found[0][0]


def wire(rows, root, headers=None):
    """({rva: Factory}, {rva: why a hooked factory is open})"""
    headers = headers or Headers(root)
    ours, hooks = ours_rvas(root), read_hooks(root)
    wired, reasons = {}, {}
    for row in rows:
        hook = hooks.get(row.rva)
        if row.rva not in ours:
            if hook:
                reasons[row.rva] = f"hooked ({hook.table.name}) but neither verified nor replaced in db/status"
            continue
        if not hook:
            reasons[row.rva] = "verified or replaced but in no hook table, so nothing names its symbol"
            continue
        try:
            wired[row.rva] = resolve(hook, row.direct, headers)
        except Unresolved as e:
            reasons[row.rva] = str(e)
    return wired, reasons


# ---------------------------------------------------------------- what we write

def qualified(factory):
    return "::".join([*factory.scope, factory.name])


def fill_rows(text, wired):
    """COMDirectorData.cpp with the last field of every factory row filled in."""
    def field(rva):
        return f"OURS({qualified(wired[rva])})" if rva in wired else "nullptr"

    text = STEP_ROW.sub(lambda m: m[1] + field(int(m[4], 16)) + m[6], text)
    return AUDIO_ROW.sub(lambda m: m[1] + field(int(m[3], 16)) + m[5], text)


GENERATED = "// Generated by tools/gen_com_factories.py --write; do not edit.\n"

CELLS_HEAD = GENERATED + """\
//
// The class factories COMDirectorData.cpp registers: for each, a constant with its address, named as the factory with its
// class a namespace here. A row can so point at a factory whose class it doesn't see; src/rz/factories/ defines them, one
// file per director, each with the classes' own headers.
#pragma once
#include <cstdint>

namespace comdir {

// What kAddCls registers, and kAddClsDirect; of an overloaded name, the one of that form.
template <class T> constexpr T *(*Factory(T *(*create)()))() { return create; }
template <class T> constexpr T (*DirectFactory(T (*create)(uint32_t iid, void **out)))(uint32_t, void **) { return create; }

} // namespace comdir

namespace comdir::ours {

"""


def cells(wired):
    """COMFactories.h: the cells, by scope."""
    by_scope = {}
    for factory in wired.values():
        by_scope.setdefault("::".join(factory.scope), []).append(f"extern void *const {factory.name};")
    lines = [line for line in sorted(by_scope.pop("", ()))]
    lines += [f"namespace {scope} {{ {' '.join(sorted(names))} }}" for scope, names in sorted(by_scope.items())]
    return CELLS_HEAD + "\n".join(lines) + "\n\n} // namespace comdir::ours\n"


DEFINES = {
    kind: f"#define {kind}(function) void *const ours::function = reinterpret_cast<void *>({take}(&::function))"
    for kind, take in (("FACTORY", "Factory"), ("DIRECT_FACTORY", "DirectFactory"))}


def shards(rows, wired):
    """{path: text} of src/rz/factories/: a director's wired factories, in the order of its rows."""
    by_director = {}
    for row in rows:
        if row.rva in wired:
            by_director.setdefault(row.director, []).append(("DIRECT_FACTORY" if row.direct else "FACTORY", wired[row.rva]))
    return {f"{SHARDS}/{director.replace('::', '_')}.cpp": "\n".join([
        f"{GENERATED}// The factories {director} registers (COMFactories.h).", '#include "rz/COMFactories.h"', "",
        *(f'#include "{header}"' for header in sorted({f.header for _, f in factories})), "",
        *(DEFINES[kind] for kind in sorted({kind for kind, _ in factories}, reverse=True)), "",
        "namespace comdir {", "", *(f"{kind}({qualified(f)});" for kind, f in factories), "", "} // namespace comdir", ""])
        for director, factories in by_director.items()}


def open_count(root=ROOT):
    """How many factory rows are still the game's, as COMDirectorData.cpp has them now (--check says whether that is
    current). ValueError when the file has no such row at all."""
    rows = parse_rows((root / DATA).read_text(encoding="utf-8"))
    if not rows:
        raise ValueError(f"{DATA}: no factory rows")
    return sum(row.field == "nullptr" for row in rows)


def class_names(root):
    """{rva: class} of the functions db/annotations.jsonl names as members (`cFoo::Create`), and CLASSES."""
    names = {}
    path = root / ANNOTATIONS
    for line in path.read_text(encoding="utf-8").splitlines() if path.exists() else ():
        row = json.loads(line) if line.strip() else {}
        owner = (row.get("name") or "").rpartition("::")[0]
        if row.get("kind") in ("name", "function") and owner:
            names[int(row["rva"], 16)] = owner
    return {**CLASSES, **names}


UNBUILT_HEAD = GENERATED + """\
//
// The class factories that are still the game's (the rows of rz/COMDirectorData.cpp without one of ours), in the directors'
// order: what standalone/unbuilt_factories.cpp registers in their place.
#pragma once
#include <cstdint>

namespace unbuilt {

struct Class {
    uint32_t factoryRva;
    uint32_t clsid;
    bool direct; // registered with AddClsDirect: a creating function (iid, out)
    const char *director;
    const char *name;
};

inline constexpr Class kClasses[] = {
"""


def unbuilt_table(rows, wired, names):
    """standalone/unbuilt_factories_table.h: the open rows. The last row is no class: an array can't be empty."""
    lines = [f'    {{{row.rva:#x}, {row.clsid:#010x}, {"true" if row.direct else "false"}, "{row.director}", '
             f'"{names.get(row.rva, "a class with no recorded name")}"}},' for row in rows if row.rva not in wired]
    return (UNBUILT_HEAD + "\n".join([*lines, "    {},"]) +
            f"\n}};\ninline constexpr unsigned kClassCount = {len(lines)};\n\n}} // namespace unbuilt\n")


def generate(root):
    """({path: new text, or None for a file to delete}, rows, wired, reasons)"""
    text = (root / DATA).read_text(encoding="utf-8")
    rows = parse_rows(text)
    wired, reasons = wire(rows, root)
    files = {f"{SHARDS}/{f.name}": None for f in sorted((root / SHARDS).glob("*.cpp"))}  # a director with none any more
    files.update({DATA: fill_rows(text, wired), CELLS: cells(wired), **shards(rows, wired),
                  UNBUILT: unbuilt_table(rows, wired, class_names(root))})
    return files, rows, wired, reasons


def stats(rows, wired, reasons, list_open=False):
    """The table of --stats, in the directors' order, and the reasons."""
    counts = {}
    for row in rows:
        entry = counts.setdefault(row.director, [0, 0])
        entry[row.rva not in wired] += 1
    width = max(map(len, counts))
    lines = [f"{'director':{width}} {'wired':>6} {'open':>6} {'total':>6}"]
    lines += [f"{name:{width}} {w:>6} {o:>6} {w + o:>6}" for name, (w, o) in counts.items()]
    total = [sum(c[i] for c in counts.values()) for i in (0, 1)]
    lines.append(f"{'total':{width}} {total[0]:>6} {total[1]:>6} {sum(total):>6}")
    if reasons:
        lines += ["", "Open although hooked, verified or replaced:"]
        lines += [f"  {row.rva:#x} {row.director}: {reasons[row.rva]}" for row in rows if row.rva in reasons]
    if list_open:
        lines += ["", "Open:"]
        lines += [f"  {row.rva:#x} {row.director} class {row.clsid:#010x}" for row in rows if row.rva not in wired]
    return "\n".join(lines)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--write", action="store_true")
    mode.add_argument("--check", action="store_true")
    mode.add_argument("--stats", action="store_true")
    parser.add_argument("--open", action="store_true", help="with --stats: list every open factory")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args(argv)
    files, rows, wired, reasons = generate(args.root)
    if args.stats:
        print(stats(rows, wired, reasons, args.open))
        return 0
    stale = []
    for path, text in files.items():
        target = args.root / path
        if (target.read_text(encoding="utf-8") if target.exists() else None) != text:
            stale.append(path)
            if args.write and text is None:
                target.unlink()
            elif args.write:
                target.parent.mkdir(exist_ok=True)
                target.write_text(text, encoding="utf-8", newline="\n")
    ours = ours_rvas(args.root)
    awkward = [row.rva for row in rows if row.rva in reasons and row.rva in ours]
    print(f"{len(wired)} of {len(rows)} factories wired; " + (", ".join(stale) or "nothing") +
          (" rewritten" if args.write else " out of date"))
    for rva in awkward:
        print(f"  {rva:#x} is verified or replaced but not wired: {reasons[rva]}")
    return 1 if awkward or (stale and args.check) else 0


if __name__ == "__main__":
    sys.exit(main())
