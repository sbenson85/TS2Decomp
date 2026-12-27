"""Container check: the node containers our class declares against the ones the image's destructor erases.

    tools/py -I tools/containercheck.py                      # every destructor with a status entry of ours
    tools/py -I tools/containercheck.py 0x34e770 [0x...]     # these destructors
    tools/py -I tools/containercheck.py --class nTSSG::cFoo --rva 0x34e770   # before the status entry exists
    tools/py -I tools/containercheck.py --branch main        # only destructors whose status line the tree adds or changes

A std::map / set / list / unordered container's value type decides what its destructor frees per node. The library
probes (db/names.jsonl, source "library") name the image's erase helpers by that shape: a std::string where a string
is freed, Blob4<24> for 24 plain bytes. For each destructor of ours (a status entry named `Class::~Class`, or one
given), the tool takes the image destructor's direct callees that are such helpers and the container members our
class and its bases declare in src/ (`std::map<K, V> mName;`), and matches them: a std::string against a string only,
plain bytes against a type of that size (sizes from scalars, `static_assert(sizeof(T) == N)` in src/, or
local/pdbfacts.jsonl). A member of ours that frees a string where the image's helper of the same shape keeps
plain bytes (or the reverse) is an ERROR (exit 1): our destructor would free a string out of plain bytes (lane
261113d: map<string, string> declared where the image keeps 24 plain bytes per key; the game crashed in the
destructor, the tests never filled the map). Everything else is listed for reading: `left` members are erased through
code that is not a library match (read that eraser: it says what the value's destructor does) or in a base's own
destructor; `image` helpers matched no std member of ours (older classes hold containers as hand-made structures). Facts only: names, RVAs and sizes.
"""
import argparse
import itertools
import json
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

ROOT = tsdb.ROOT
CONTAINERS = ("map", "multimap", "set", "multiset", "list", "unordered_map", "unordered_multimap", "unordered_set",
              "unordered_multiset")
SCALARS = {"char": 1, "bool": 1, "uint8_t": 1, "int8_t": 1, "unsigned char": 1, "signed char": 1,
           "short": 2, "unsigned short": 2, "uint16_t": 2, "int16_t": 2, "wchar_t": 2,
           "int": 4, "unsigned": 4, "unsigned int": 4, "long": 4, "unsigned long": 4, "uint32_t": 4, "int32_t": 4,
           "float": 4, "uintptr_t": 4, "size_t": 4, "double": 8, "uint64_t": 8, "int64_t": 8, "__int64": 8,
           "unsigned __int64": 8}
FIELD = re.compile(r"^\s*(?:mutable\s+)?std::(" + "|".join(CONTAINERS) + r")<(.*)>\s+(\w+)\s*(?:;|\{|=)")


def split_args(s):
    """Top-level template arguments of `a, b<c, d>, e`."""
    out, depth, cur = [], 0, ""
    for ch in s:
        if ch == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
            continue
        depth += ch in "<("
        depth -= ch in ">)"
        cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def inner(name, opener):
    """The balanced text after `opener` (which ends in '<') in name, or None."""
    at = name.find(opener)
    if at < 0:
        return None
    depth, start = 1, at + len(opener)
    for i in range(start, len(name)):
        depth += name[i] == "<"
        depth -= name[i] == ">"
        if depth == 0:
            return name[start:i]
    return None


def pad(n):
    return None if n is None else (n + 3) & ~3


def image_component(t):
    """(kind, size) of one type in a probe's name: ('string', 24), ('plain', n), ('other', None)."""
    t = re.sub(r"\s+const\s*$", "", t.strip())
    if t.startswith("std::basic_string<char"):
        return ("string", 24)
    if t.startswith("std::basic_string<"):
        return ("wstring", 24)
    m = re.match(r"Blob4?<(\d+)>$", t)
    if m:
        return ("plain", int(m.group(1)))
    if t.endswith("*"):
        return ("plain", 4)
    if t in SCALARS:
        return ("plain", SCALARS[t])
    return ("other", None)


def image_shape(name):
    """The element of the node container a library function works on, as a tuple of components; None if the name is
    not a node container's function."""
    for opener, take in (("_Tree_simple_types<", 1), ("_List_simple_types<", 1), ("_Tmap_traits<", 2), ("_Umap_traits<", 2),
                         ("_Tset_traits<", 1), ("_Uset_traits<", 1), ("_Tree_node<", 1), ("_List_node<", 1), ("std::list<", 1)):
        body = inner(name, opener)
        if body is None:
            continue
        args = split_args(body)[:take]
        if take == 1:
            pair = inner(args[0] + ">", "std::pair<") if args[0].startswith("std::pair<") else None
            args = split_args(pair) if pair is not None else args
        return tuple(image_component(a) for a in args)
    return None


class Sizes:
    """Sizes of our types by name: scalars, static_assert(sizeof(T) == N) anywhere in src/, then local/pdbfacts.jsonl."""

    def __init__(self, root):
        self.known = {}
        for path in list((root / "src").rglob("*.h")) + list((root / "src").rglob("*.cpp")):
            try:
                text = path.read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            for m in re.finditer(r"sizeof\(\s*([\w:]+)\s*\)\s*==\s*(0x[0-9a-fA-F]+|\d+)", text):
                self.known.setdefault(m.group(1).split("::")[-1], int(m.group(2), 0))
        self.pdb = {}
        facts = tsdb.main_root() / "local/pdbfacts.jsonl"
        if facts.exists():
            for line in facts.open(encoding="utf-8", errors="replace"):
                if line.startswith('{"udt"'):
                    m = re.match(r'\{"udt":"([^"]+)","kind":"[^"]*","size":(\d+)', line)
                    if m:
                        self.pdb.setdefault(m.group(1).split("::")[-1], int(m.group(2)))

    def component(self, t):
        t = re.sub(r"^const\s+|\s+const$", "", t.strip())
        if t in ("std::string", "string"):
            return ("string", 24)
        if t in ("std::wstring", "wstring"):
            return ("wstring", 24)
        if t.endswith("*"):
            return ("plain", 4)
        if t in SCALARS:
            return ("plain", SCALARS[t])
        bare = re.sub(r"<.*", "", t).split("::")[-1]
        size = self.known.get(bare) if "<" not in t else None
        if size is None and "<" not in t:
            size = self.pdb.get(bare)
        return ("udt", size)


def our_shape(kind, args, sizes):
    args = split_args(args)
    take = 2 if kind.endswith("map") else 1
    args = args[:take]
    if take == 1 and args and args[0].startswith("std::pair<"):
        args = split_args(inner(args[0] + ">", "std::pair<") or args[0])
    return tuple(sizes.component(a) for a in args)


def total(shape):
    sizes = [pad(s) for _, s in shape]
    return None if any(s is None for s in sizes) else sum(sizes)


def fits(image, ours):
    """'yes' when our element type frees what the image's helper frees, 'size' when only the sizes say so, else None."""
    if len(image) == len(ours):
        grade = "yes"
        for (ik, isize), (ok, osize) in zip(image, ours):
            if ik in ("string", "wstring"):
                if ok != ik:
                    return None
            elif ik == "plain":
                if ok in ("string", "wstring"):
                    return None
                if osize is None:
                    grade = "size"
                elif pad(osize) != pad(isize):
                    return None
            elif ok != "udt":  # the image's value has a destructor of its own
                return None
        return grade
    if len(image) == 1 and image[0][0] == "plain" and total(ours) is not None and total(ours) == pad(image[0][1]):
        return "size"  # a family label: the helper matched probes of that payload size
    return None


def show(shape):
    def one(c):
        kind, size = c
        if kind in ("string", "wstring"):
            return "std::" + kind
        return (f"{size} plain bytes" if kind == "plain" else "a class" + (f" ({size} B)" if size else "")) if size or kind != "plain" else "plain"
    return "<" + ", ".join(one(c) for c in shape) + ">"


def match(erasers, fields):
    """The assignment of erasers (rva, name, shape) to distinct fields with the fewest unmatched erasers, then the most
    full fits: ({eraser index: (field index, grade)}, unmatched eraser indexes)."""
    best, best_key = {}, None
    n = len(fields)
    if len(erasers) > 7 or n > 9:  # too many to permute: greedy
        used, out = set(), {}
        for i, e in enumerate(erasers):
            for j, f in enumerate(fields):
                g = fits(e[2], f[2])
                if g and j not in used:
                    used.add(j)
                    out[i] = (j, g)
                    break
        return out, [i for i in range(len(erasers)) if i not in out]
    slots = list(range(n)) + [None] * len(erasers)
    for perm in set(itertools.permutations(slots, len(erasers))):
        out = {}
        for i, j in enumerate(perm):
            if j is not None:
                g = fits(erasers[i][2], fields[j][2])
                if g:
                    out[i] = (j, g)
        key = (len(out), sum(1 for v in out.values() if v[1] == "yes"))
        if best_key is None or key > best_key:
            best, best_key = out, key
    return best, [i for i in range(len(erasers)) if i not in best]


class Source:
    """Class bodies in src/ headers: container members and bases."""

    def __init__(self, root):
        self.root = root
        self.texts = None

    def load(self):
        if self.texts is None:
            self.texts = {}
            for path in (self.root / "src").rglob("*.h"):
                try:
                    self.texts[path.relative_to(self.root).as_posix()] = path.read_text(encoding="utf-8", errors="replace")
                except OSError:
                    pass
        return self.texts

    def body(self, cls):
        """(file, head, body lines) of `class cls ... { ... }` in src/, or None."""
        bare = cls.split("::")[-1]
        pat = re.compile(r"^[ \t]*(?:class|struct)\s+" + re.escape(bare) + r"\b([^;{]*)\{", re.M)
        for rel, text in self.load().items():
            m = pat.search(text)
            if not m:
                continue
            depth, i = 1, m.end()
            while i < len(text) and depth:
                depth += text[i] == "{"
                depth -= text[i] == "}"
                i += 1
            return rel, m.group(1), text[m.end():i - 1], text.count("\n", 0, m.end()) + 1
        return None

    def fields(self, cls, sizes, seen=None):
        """[(Class::member, 'std::map<...>', shape, file:line)] of cls and the bases src/ declares."""
        seen = seen if seen is not None else set()
        bare = cls.split("::")[-1]
        if bare in seen:
            return []
        seen.add(bare)
        found = self.body(cls)
        if not found:
            return []
        rel, head, body, line0 = found
        out, depth = [], 0
        for n, line in enumerate(body.split("\n")):
            code = line.split("//")[0]
            if depth == 0:
                m = FIELD.match(code)
                if m:
                    out.append((f"{bare}::{m.group(3)}", f"std::{m.group(1)}<{m.group(2)}>", our_shape(m.group(1), m.group(2), sizes),
                                f"{rel}:{line0 + n}"))
            depth += code.count("{") - code.count("}")
        if ":" in head:
            for base in split_args(head.split(":", 1)[1]):
                base = re.sub(r"\b(public|protected|private|virtual)\b", "", base).strip()
                base = re.sub(r"<.*", "", base)
                if base:
                    out += self.fields(base, sizes, seen)
        return out


def check(cls, rva, funcs, names, thunks, source, sizes, library=frozenset()):
    """(lines, errors) for one destructor."""
    f = funcs.get(rva)
    if f is None:
        return [f"{rva} {cls}: not a function in db/functions.jsonl"], 0
    erasers = []
    custom = []
    for c in f.get("callees", []):
        c = thunks.get(c, c)
        name = names.get(c)
        shape = image_shape(name) if name else None
        if shape:
            erasers.append((c, name, shape))
        elif name is None and c not in library and c in funcs and funcs[c].get("size", 0) <= 400:
            custom.append(c)
    fields = source.fields(cls, sizes)
    if not erasers and not fields:
        return [], 0
    lines = [f"{rva} {cls}: {len(erasers)} library erase helper(s) in the image's destructor, {len(fields)} container member(s) of ours"]
    assigned, unmatched = match(erasers, fields)
    taken = set()
    for i, (j, grade) in sorted(assigned.items()):
        taken.add(j)
        lines.append(f"   ok      {erasers[i][0]} {show(erasers[i][2])}  =  {fields[j][0]}  {fields[j][1]}"
                     + ("  (by size only)" if grade == "size" else ""))
    # An ERROR is the one disagreement the names settle: a string of ours where the image's helper (of the same shape
    # otherwise) keeps plain bytes, or the reverse. Our destructor then frees a string out of plain bytes, or leaks one.
    # Everything else is listed: many older classes of ours hold their containers as hand-made structures, and a
    # helper matched as a family (one plain size for the whole node) says nothing about its parts.
    errors = 0
    conflicts = {}
    for j, fld in enumerate(fields):
        if j in taken:
            continue
        for i in unmatched:
            image = erasers[i][2]
            if len(image) != len(fld[2]):
                continue
            # Position by position: the same, except where ours is a std::string and the image keeps 24 plain bytes.
            differs = 0
            for (ik, isize), (ok, osize) in zip(image, fld[2]):
                if ok in ("string", "wstring") and ik == "plain" and pad(isize) == 24:
                    differs += 1
                elif not fits(((ik, isize),), ((ok, osize),)):
                    differs = 0
                    break
            if differs:
                conflicts.setdefault(j, []).append(i)
    for j, fld in enumerate(fields):
        if j in taken:
            continue
        if j in conflicts:
            errors += 1
            theirs = "; ".join(f"{erasers[i][0]} erases {show(erasers[i][2])}" for i in conflicts[j])
            lines.append(f"   ERROR   {fld[0]}  {fld[1]}  ({fld[3]}) frees {show(fld[2])} per node, the image's helper keeps plain "
                         f"bytes where ours has a string: {theirs}")
        else:
            where = ("; callees that are no library match: " + ", ".join(custom)) if custom else ""
            lines.append(f"   left    {fld[0]}  {fld[1]}  {show(fld[2])}  ({fld[3]}): erased by other code or a base's "
                         f"destructor: read its eraser{where}")
    for i in unmatched:
        lines.append(f"   image   {erasers[i][0]} erases {show(erasers[i][2])} per node: no std container member of ours "
                     f"matched (a hand-made structure, a typedef, or a family label)")
    return lines, errors


def destructors(entries, only=None):
    out = []
    for e in entries:
        m = re.match(r"((?:[\w]+::)*)(\w+)::~(\w+)", e.get("name", ""))
        if m and m.group(2) == m.group(3) and e.get("status") in tsdb.OURS and (only is None or e["rva"] in only):
            out.append((m.group(1) + m.group(2), e["rva"]))
    return out


def changed_rvas(base):
    r = subprocess.run(["git", "diff", "-U0", base, "--", "db/status"], capture_output=True, text=True, cwd=ROOT)
    return set(re.findall(r'^\+\{"rva": "(0x[0-9a-f]+)"', r.stdout, re.M))


def branch_check(branch, base, root):
    """For tools/guard.py: (errors, notes) for the destructors whose status line `branch` adds or changes against
    its merge base with `base`, read against the sources under `root` (the branch's checkout)."""
    r = subprocess.run(["git", "diff", "-U0", f"{base}...{branch}", "--", "db/status"], capture_output=True, text=True,
                       cwd=ROOT, check=True)
    entries = []
    for line in r.stdout.splitlines():
        if line.startswith('+{'):
            try:
                entries.append(json.loads(line[1:]))
            except ValueError:
                pass
    todo = destructors(entries)
    if not todo:
        return [], []
    funcs = tsdb.functions()
    funcs = funcs if isinstance(funcs, dict) else {f["rva"]: f for f in funcs}
    names = {n["rva"]: n["name"] for n in tsdb.jsonl("names.jsonl") if n.get("source") == "library"}
    thunks = tsdb.thunk_targets(funcs)
    source, sizes, library = Source(Path(root)), Sizes(Path(root)), set(tsdb.library_rvas())
    errors, notes = [], []
    for cls, rva in todo:
        lines, _ = check(cls, rva, funcs, names, thunks, source, sizes, library)
        for l in lines[1:]:
            if l.startswith("   ERROR"):
                errors.append(f"{cls}::~{cls.split('::')[-1]} ({rva}): {l.split(None, 1)[1]}")
            elif l.startswith(("   left", "   image")):
                notes.append(f"{cls} ({rva}): {l.strip()}")
    return errors, notes


# --- allocator-boundary advisory -------------------------------------------------------------------------------------
# A std::vector<T> (CRT std::allocator) on a game-layout struct or interface where the original allocates and frees
# through GZServiceAllocator (GeneralAllocator) is a heap mismatch that only a populated container shows (lanes CP#65 and
# CP#68 crashed 0/5 smoke runs that way). It is never a ban: cITSSlotLoader.h mixes both families on purpose. The
# advisory only asks the lane and the reviewer to say which family each new container is.
SEQ_OR_NODE = r"(?:vector|list|deque|map|multimap|set|multiset|unordered_map|unordered_multimap|unordered_set|unordered_multiset)"
STD_CONTAINER = re.compile(r"std::" + SEQ_OR_NODE + r"\s*<")
ADDED_FIELD = re.compile(r"^\s*(?:mutable\s+|static\s+)?std::" + SEQ_OR_NODE + r"\s*<.*>\s+\w+\s*(?:;|\{|=|\[)")
ADDED_ALIAS = re.compile(r"^\s*(?:using\s+\w+\s*=|typedef\b).*std::" + SEQ_OR_NODE + r"\s*<")
OUT_PARAM = re.compile(r"std::" + SEQ_OR_NODE + r"\s*<[^()]*>\s*(?:const\s*)?[&*]\s*\w*\s*[,)=]")
ALLOCATOR_QUESTIONS = ("allocation site, destruction site, allocator family (CRT std::allocator vs GZServiceAllocator), "
                       "and a populated lifetime test that fills the container and destroys it (tests/ts_slot_loader_services.cpp, "
                       "BuildSlots lists: real GZServiceAllocator lists destructed on both sides)")


def allocator_findings(diff_text):
    """[(path, line, kind, text)] for the added lines of a `git diff -U0` that declare a std container: a field (headers
    only: in a source file the same text is a local), a nested alias, or an output parameter. Containers that name a
    GZServiceAllocator already say their family and are left out."""
    out, path, line = [], None, 0
    for raw in diff_text.splitlines():
        if raw.startswith("+++ "):
            path = raw[6:] if raw.startswith("+++ b/") else None
            continue
        m = re.match(r"@@ -\S+ \+(\d+)", raw)
        if m:
            line = int(m.group(1))
            continue
        if not raw.startswith("+") or raw.startswith("+++") or not path or not path.startswith("src/"):
            continue
        text, here = raw[1:], line
        line += 1
        code = text.split("//", 1)[0]
        if not STD_CONTAINER.search(code) or "GZServiceAllocator" in code:
            continue
        header = path.endswith((".h", ".hpp", ".inl"))
        if ADDED_ALIAS.match(code):
            kind = "alias"
        elif OUT_PARAM.search(code):
            kind = "output parameter"
        elif header and ADDED_FIELD.match(code):
            kind = "field"
        else:
            continue
        out.append((path, here, kind, text.strip()))
    return out


def allocator_check(base, branch="HEAD", root=None):
    """For tools/guard.py: advisory lines for the std containers `branch` adds under src/ against its merge base with
    `base`; [] when it adds none."""
    r = subprocess.run(["git", "diff", "-U0", f"{base}...{branch}", "--", "src"], capture_output=True, text=True,
                       cwd=root or ROOT, check=True)
    found = allocator_findings(r.stdout)
    if not found:
        return []
    lines = [f"{len(found)} std container(s) added in src/ (CRT allocator). Where the original frees through "
             f"GZServiceAllocator this crashes only once populated: the lane and the reviewer confirm {ALLOCATOR_QUESTIONS}:"]
    lines += [f"  {p}:{n}: {k}: {t[:110]}" for p, n, k, t in found[:15]]
    if len(found) > 15:
        lines.append(f"  ... and {len(found) - 15} more (tools/containercheck.py --allocators {base})")
    return lines


def erase_note(name):
    """For tools/lanepack.py: what a library container helper of this name frees per node, in words, or ''."""
    shape = image_shape(name or "")
    return f"per node: {show(shape)}" if shape else ""


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("rvas", nargs="*", help="destructor RVAs with a status entry (default: all of ours)")
    ap.add_argument("--class", dest="cls", help="with --rva: check this class against that image destructor")
    ap.add_argument("--rva", help="the image destructor for --class")
    ap.add_argument("--branch", metavar="BASE", help="only destructors whose status line differs from BASE")
    ap.add_argument("--allocators", metavar="BASE", help="only the allocator-boundary advisory for src/ containers "
                    "this tree adds against BASE")
    ap.add_argument("-q", "--quiet", action="store_true", help="print only classes with an ERROR or a member left over")
    a = ap.parse_args()
    if a.allocators:
        print("\n".join(allocator_check(a.allocators) or ["containercheck: no std containers added in src/"]))
        return 0
    funcs = tsdb.functions()
    funcs = funcs if isinstance(funcs, dict) else {f["rva"]: f for f in funcs}
    names = {n["rva"]: n["name"] for n in tsdb.jsonl("names.jsonl") if n.get("source") == "library"}
    thunks = tsdb.thunk_targets(funcs)
    source, sizes = Source(ROOT), Sizes(ROOT)
    library = set(tsdb.library_rvas())
    if a.cls:
        if not a.rva:
            ap.error("--class needs --rva")
        todo = [(a.cls, a.rva)]
    else:
        only = set(a.rvas) if a.rvas else None
        if a.branch:
            changed = changed_rvas(a.branch)
            only = changed if only is None else only & changed
        todo = destructors([e for _, e in tsdb.status_entries()], only)
    errors = checked = 0
    for cls, rva in todo:
        lines, bad = check(cls, rva, funcs, names, thunks, source, sizes, library)
        errors += bad
        checked += bool(lines)
        if lines and not (a.quiet and not any(l.startswith(("   ERROR", "   left")) for l in lines)):
            print("\n".join(lines))
    print(f"containercheck: {len(todo)} destructor(s), {checked} with node containers, {errors} error(s)")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
