"""Every place a class is used the hook-shaped way, in one call: where it is built or destroyed by hand, where its
vtable word is stored or named, where raw storage stands in for it, where it is cast to or reached through a generated
view, what derives from it, and where it is declared as a member, local or parameter. Read this instead of grepping
for each pattern in turn (lanes spent 16-27% of their cost on those greps, 2026-12-01).
    tools/py -I tools/sites.py cRZCriticalSection                 the table of kinds, then sites per kind (capped)
    tools/py -I tools/sites.py cRZString --kind construct,vtable  only those kinds, every site
    tools/py -I tools/sites.py cRZString --paths src/sg tests     only under those paths (default: src tests standalone)
    tools/py -I tools/sites.py cRZString --lines                  one line per site with its source text
    tools/py -I tools/sites.py --two-phase [--paths src/sg]       every x.Construct()/x.Destruct() call, by receiver type
Kinds (a line can have several):
  construct  X::Construct( / XAdapters::Construct( / v.Construct( / v->Construct( with v declared X in that file or
             its same-named header, and the same for ConstructInPlace
  destruct   the same for Destruct( and explicit v.~X()
  new        new X / placement new of X
  vtable     X::kVTable, an `mVTable` read or write on an X, or one of the class's vtable RVAs (db/classes.jsonl) as a
             hex literal or ts2_rva_ name
  storage    Manual<X>, sizeof(X) / alignof(X) (raw buffers standing in for an X)
  cast       reinterpret_cast / static_cast / const_cast to X * or X &
  view       ifaces::X (a generated caller view of the class)
  freefn     a function taking X *self / X &self (a method written as a free function)
  derives    class or struct deriving from X
  member     X or X * / X & declared at class scope in a header (name ends up as `mName`)
  decl       any other declaration of an X variable or parameter
Receiver types are found by declaration in the same file and the header of the same stem; a receiver declared
elsewhere (a member of a class in another header) is reported under --two-phase as type `?` with its name.
"""
import argparse
import json
import re
import sys
from collections import OrderedDict, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KINDS = ["construct", "destruct", "new", "vtable", "storage", "cast", "view", "freefn", "derives", "member", "decl"]
SUFFIXES = (".h", ".cpp", ".inl")
TWO_PHASE = re.compile(r"\b(\w+)\s*(?:\[[^\]]*\]\s*)?(?:\.|->)\s*(Construct(?:InPlace)?|Destruct)\s*\(")


def vtable_rvas(cls):
    """The class's vtable RVAs from db/classes.jsonl, as lower-case hex without 0x."""
    out = []
    path = ROOT / "db" / "classes.jsonl"
    if path.is_file():
        needle = '"name": "%s"' % cls
        with open(path, encoding="utf-8") as f:
            for line in f:
                if needle in line:
                    out += [v["rva"][2:].lower() for v in json.loads(line).get("vftables", [])]
    return out


def strip_comment(line):
    i = line.find("//")
    return line if i < 0 else line[:i]


def declared_names(text, cls):
    """Names declared with type cls (by value, pointer or reference, arrays, Manual<cls>) in a file's text."""
    c = re.escape(cls)
    names = set(re.findall(r"(?<![\w:])(?:Manual<\s*)?(?:\w+::)*" + c + r"\s*>?\s*(?:const\s*)?[*&]*\s*(\w+)\s*(?=[;,=\[\)({])",
                           text))
    return names - {"const", "operator", cls}


def classify(line, cls, names, rvas, in_header):
    c = re.escape(cls)
    s = strip_comment(line)
    kinds = []
    recv = "|".join(sorted(map(re.escape, names))) if names else None
    own = r"(?<![\w])(?:\w+::)*" + c + r"(?:Adapters|Thunks)?::"
    if re.search(own + r"Construct(?:InPlace)?\s*\(", s) or (
            recv and re.search(r"\b(?:" + recv + r")\s*(?:\[[^\]]*\]\s*)?(?:\.|->)\s*Construct(?:InPlace)?\s*\(", s)):
        kinds.append("construct")
    if re.search(own + r"Destruct\s*\(", s) or re.search(r"(?:\.|->)\s*(?:\w+::)*~" + c + r"\s*\(", s) or (
            recv and re.search(r"\b(?:" + recv + r")\s*(?:\[[^\]]*\]\s*)?(?:\.|->)\s*Destruct\s*\(", s)):
        kinds.append("destruct")
    if re.search(r"\bnew\s*(?:\([^)]*\)\s*)?(?:\w+::)*" + c + r"\b(?!\s*\*)", s):
        kinds.append("new")
    if (re.search(r"\b" + c + r"(?:Adapters)?::kVTable\w*", s)
            or (recv and re.search(r"\b(?:" + recv + r")\s*(?:\.|->)\s*mVTable\b", s))
            or any(re.search(r"(?:0x0*|ts2_rva_0*)" + r + r"\b", s, re.I) for r in rvas)):
        kinds.append("vtable")
    if re.search(r"\bManual<\s*(?:\w+::)*" + c + r"\s*>|\b(?:sizeof|alignof)\s*\(\s*(?:\w+::)*" + c + r"\s*\)", s):
        kinds.append("storage")
    if re.search(r"\b(?:reinterpret|static|const)_cast<\s*(?:const\s+)?(?:\w+::)*" + c + r"\s*(?:const\s*)?[*&]", s):
        kinds.append("cast")
    if re.search(r"\bifaces::" + c + r"\b", s):
        kinds.append("view")
    if re.search(r"\(\s*(?:const\s+)?(?:\w+::)*" + c + r"\s*[*&]\s*(?:self|thiz|object|obj|that)\b", s):
        kinds.append("freefn")
    if re.search(r"\b(?:class|struct)\s+\w+[^;{]*[:,]\s*(?:public|protected|private)?\s*(?:virtual\s+)?(?:\w+::)*" + c
                 + r"\b(?!\s*<)", s):
        kinds.append("derives")
    if not kinds or kinds == ["storage"]:
        m = re.match(r"\s*(?:mutable\s+|static\s+|const\s+)*(?:Manual<\s*)?(?:\w+::)*" + c
                     + r"\s*>?\s*(?:const\s*)?[*&]*\s*(\w+)\s*(?:\[[^\]]*\])?\s*(?:=[^;]*|\{[^;]*\})?;", s)
        if m:
            kinds.append("member" if in_header and re.match(r"m[A-Z_]", m.group(1)) else "decl")
        elif re.search(r"[(,]\s*(?:const\s+)?(?:\w+::)*" + c + r"\s*(?:const\s*)?[*&]+\s*\w+\s*[,)]", s):
            kinds.append("decl")
    return kinds


def source_files(paths):
    for p in paths:
        base = ROOT / p
        if base.is_file():
            yield base
        elif base.is_dir():
            yield from sorted(f for f in base.rglob("*") if f.suffix in SUFFIXES and f.is_file())


def read(path):
    try:
        return path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""


def find_sites(cls, paths):
    """{kind: OrderedDict(file -> [(line number, text)])} for one class."""
    rvas = vtable_rvas(cls)
    word = re.compile(r"\b" + re.escape(cls) + r"\b")
    found = {k: OrderedDict() for k in KINDS}
    for path in source_files(paths):
        text = read(path)
        rva_hit = any(r in text.lower() for r in rvas)
        if not word.search(text) and not rva_hit:
            continue
        names = declared_names(text, cls)
        if path.suffix == ".cpp":
            names |= declared_names(read(path.with_suffix(".h")), cls)
        rel = path.relative_to(ROOT).as_posix()
        for n, line in enumerate(text.splitlines(), 1):
            if not (word.search(line) or rva_hit or (names and ("Construct" in line or "Destruct" in line
                                                               or "mVTable" in line))):
                continue
            for k in classify(line, cls, names, rvas, path.suffix == ".h"):
                found[k].setdefault(rel, []).append((n, line.strip()))
    return found, rvas


SCALARS = {"void", "auto", "const", "char", "byte", "uint8_t", "uint32_t", "int", "unsigned", "std::byte", "static",
           "return", "delete", "new", "else", "case", "typename", "int32_t", "uintptr_t"}


def type_of(name, texts):
    """The declared class of a receiver: its declaration's type, or for a raw buffer / auto / void * the class named
    by sizeof(X), a cast to X or As<X> on the declaring line; `?` when neither is found."""
    decl = re.compile(r"(?<![\w:])((?:Manual<\s*)?(?:\w+::)*[A-Za-z_]\w*)\s*>?\s*(?:const\s*)?[*&]*\s*" + re.escape(name)
                      + r"\s*(?:\[[^\]]*\])?\s*(?:=[^;]*|\{[^;]*\})?[;,)]")
    hint = re.compile(r"(?:sizeof\s*\(|_cast<\s*(?:const\s+)?|\bAs<\s*)(?:\w+::)*([A-Za-z_]\w*)")
    for text in texts:
        if name not in text:
            continue
        for line in text.splitlines():
            if name not in line:
                continue
            m = decl.search(strip_comment(line))
            if not m:
                continue
            t = re.sub(r"^Manual<\s*", "", m.group(1)).split("::")[-1]
            if t not in SCALARS and not t.endswith("_t"):
                return t
            h = hint.search(line)
            if h and h.group(1) not in SCALARS:
                return h.group(1)
    return "?"



def two_phase(paths, show):
    by_type = defaultdict(lambda: defaultdict(list))
    for path in source_files(paths):
        text = read(path)
        if "Construct" not in text and "Destruct" not in text:
            continue
        texts = [text] + ([read(path.with_suffix(".h"))] if path.suffix == ".cpp" else [])
        rel = path.relative_to(ROOT).as_posix()
        cache = {}
        for n, line in enumerate(text.splitlines(), 1):
            for name, _ in TWO_PHASE.findall(strip_comment(line)):
                if name not in cache:
                    cache[name] = type_of(name, texts)
                key = cache[name] if cache[name] != "?" else "? " + name
                by_type[key][rel].append(n)
    rows = sorted(by_type.items(), key=lambda kv: -sum(len(v) for v in kv[1].values()))
    total = sum(len(v) for _, files in rows for v in files.values())
    print(f"{total} x.Construct()/x.Destruct() calls, {len(rows)} receiver types (`? name`: declared in another header)")
    for t, files in rows[:show]:
        count = sum(len(v) for v in files.values())
        some = ", ".join(f"{f}:{','.join(map(str, ls[:3]))}{'..' if len(ls) > 3 else ''}" for f, ls in list(files.items())[:3])
        print(f"  {count:4}  {t:34} {len(files):3} files  {some}{' ...' if len(files) > 3 else ''}")
    if len(rows) > show:
        print(f"  ... {len(rows) - show} more types (--max)")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cls", nargs="?")
    ap.add_argument("--kind", help="comma list of kinds: every site of those")
    ap.add_argument("--paths", nargs="+", default=["src", "tests", "standalone"])
    ap.add_argument("--lines", action="store_true", help="one line per site with its text")
    ap.add_argument("--max", type=int, default=12, help="files shown per kind (default 12); types with --two-phase (40)")
    ap.add_argument("--two-phase", action="store_true")
    args = ap.parse_args()
    if args.two_phase:
        two_phase(args.paths, args.max if args.max != 12 else 40)
        return 0
    if not args.cls:
        ap.error("a class name, or --two-phase")
    kinds = [k.strip() for k in args.kind.split(",")] if args.kind else KINDS
    bad = [k for k in kinds if k not in KINDS]
    if bad:
        ap.error(f"unknown kind {bad[0]} (kinds: {', '.join(KINDS)})")
    found, rvas = find_sites(args.cls, args.paths)
    print(f"{args.cls}: vtable RVA(s) {', '.join('0x' + r for r in rvas) or 'none in db/classes.jsonl'}")
    print("  " + "  ".join(f"{k} {sum(len(v) for v in found[k].values())}/{len(found[k])}f" for k in KINDS
                          if found[k]) + "   (sites/files)")
    limit = None if args.kind else args.max
    for k in kinds:
        files = found[k]
        if not files:
            continue
        print(f"{k}:")
        for f, sites in list(files.items())[:limit]:
            if args.lines:
                for n, text in sites:
                    print(f"  {f}:{n}: {text[:150]}")
            else:
                print(f"  {f}:{','.join(str(n) for n, _ in sites)}")
        if limit is not None and len(files) > limit:
            print(f"  ... {len(files) - limit} more files (--kind {k})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
