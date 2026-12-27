#!/usr/bin/env python3
"""Slot audit of a class converted to real C++ inheritance: every vtable slot where the image's class has a body of its
own (the slot's final target differs from the nearest base's), and whether our sources account for it.

  tools/py -I tools/slotaudit.py cChannelUberOutletAttribute      # one class (or several)
  tools/py -I tools/slotaudit.py --all                            # every real C++ class under src/ the db knows
  tools/py -I tools/slotaudit.py --all --errors                   # only the unaccounted slots
  tools/py -I tools/slotaudit.py --files src/sg/X.h --json        # the classes those files declare (tools/guard.py)

Why: a converted class gets its vtables from our compiler, so a slot the class does not override carries the base's
body. If the image's class has its own body in that slot, our objects run the base's instead (lane 261122s: the
attribute outlet's cIExtension slot 21, 0x9ee9a0, ran the base's SetOwner 0xa27be0; found in game).

What it compares (the db's facts, `tools/classinfo.py <class>`): each vtable (face) of the class, each slot's final
target (the entry followed through its thunks: vtordisp `sub ecx, [ecx-4]`, adjustor `sub ecx, N`, plain `jmp`), against
the same slot of the face of the nearest base that has that face. Bases are tried in the RTTI's order (the nearest
first; an ancestor of a base already tried is skipped, its faces being that base's); a base's faces are paired with the class's faces in order (a DP alignment: a pair needs the class's face at
least as long as the base's, and scores the slots whose targets agree; the class's own new faces pair with nothing).
Base faces whose every slot is _purecall pair with nothing (an interface's table tells nothing). Skipped, with no
finding: a slot the base leaves pure (the compiler refuses a concrete class that does not override it), a slot past the
base face's length (a new virtual, declared by the class or the compiler refuses the class's table), a new face.

A finding is accounted for when one of these holds, else it is an ERROR (exit 1):
  - hook: a row of src/hook/tables/*.cpp hooks the target (or the entry) and its replacement names the class
    (`Class::`, `ClassAdapters::`, `ClassThunks::`, a face helper `Class...Face::`, `AN_Class_`; a row may wrap
    over lines);
  - source: the class's files (the src/ files declaring `class Class` or defining `Class::` members) name the target's
    RVA on an `override` line, a `virtual` line (a face table written out in our source, such as the cRZIStream face
    of src/gz/cGZPersistDBSerialRecordFaces.cpp) or an `OriginalFunction<..., 0xRVA>`, or within 3 lines of an override declaration or a
    `Class::Member(` definition (the comment above a definition);
  - override: the base's body in the slot has a db name `...::Member` (not FUN_/shared_vf_/vfN) and the class's own
    declaration has `Member(...) override`; for a deleting-destructor slot (either body's name), `~Class(`.
The source check is textual: it shows that the slot's body was looked at, not that the override sits in the right
slot; the slots test (both tables, every slot) is what checks that.

`--all` finds the classes in src/: a `class` or `struct` declaration with a base list whose body has an `override`,
whose name resolves to one class of db/classes.jsonl with vtables (`tsdb.resolve_class`; the file's namespace settles
an ambiguous short name). A class declared through a function-like macro of its own file (`#define CMD(cls) class cls :
public cBase {...}`, then `CMD(cFoo);`) counts as declared where the macro is used (expand_class_macros).
"""
import argparse
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
PURECALL = 0x8261ba


# ---------------------------------------------------------------- faces and findings

def is_pure_face(bodies, pure):
    return bool(bodies) and all(pure(b) for b in bodies)


def align_faces(dfaces, bfaces, pure):
    """Pairs (i, j) of the class's faces dfaces[i] with a base's faces bfaces[j], order-preserving, maximising the
    agreeing slots. Each face is a list of final targets. A pair needs len(dfaces[i]) >= len(bfaces[j]); all-pure base
    faces pair with nothing."""
    n, m = len(dfaces), len(bfaces)
    NEG = float("-inf")
    best = [[0.0] * (m + 1) for _ in range(n + 1)]
    move = [[None] * (m + 1) for _ in range(n + 1)]

    def score(i, j):
        d, b = dfaces[i], bfaces[j]
        if len(d) < len(b) or not b or is_pure_face(b, pure):
            return NEG
        agree = sum(1 for x, y in zip(d, b) if x == y or pure(y))
        # A pair is worth more than no pair; equal lengths break ties between candidates of the same agreement.
        return 1 + agree / len(b) + (0.25 if len(d) == len(b) else 0)

    for i in range(n - 1, -1, -1):
        for j in range(m - 1, -1, -1):
            options = [(best[i + 1][j], "d"), (best[i][j + 1], "b")]
            s = score(i, j)
            if s != NEG:
                options.append((s + best[i + 1][j + 1], "p"))
            best[i][j], move[i][j] = max(options, key=lambda o: o[0])
    pairs, i, j = [], 0, 0
    while i < n and j < m:
        mv = move[i][j]
        if mv == "p":
            pairs.append((i, j))
            i, j = i + 1, j + 1
        elif mv == "d":
            i += 1
        else:
            j += 1
    return pairs


def class_findings(cls, classes, body_of, pure):
    """(faces, findings) for db class `cls`: faces = [{offset, rva, base, base_offset, base_rva}] per face of the
    class (base None for a new face); findings = slots whose final target differs from the nearest base face's."""
    c = classes[cls]
    dvts = c["vftables"]
    dfaces = [[body_of(int(e, 16)) for e in vt["entries"]] for vt in dvts]
    paired = {}
    seen = {cls}
    for base in c.get("bases", []):
        if base in seen or base not in classes or not classes[base].get("vftables"):
            continue
        # The RTTI lists every ancestor: one reached through a base already tried had its faces compared there (its
        # faces are that base's), so it is not a nearer base for a face the tried base left unpaired.
        seen.add(base)
        seen.update(classes[base].get("bases", []))
        bvts = classes[base]["vftables"]
        bfaces = [[body_of(int(e, 16)) for e in vt["entries"]] for vt in bvts]
        for i, j in align_faces(dfaces, bfaces, pure):
            if i not in paired:
                paired[i] = (base, bvts[j], bfaces[j])
    faces, findings = [], []
    for i, vt in enumerate(dvts):
        face = {"offset": vt["offset"], "rva": vt["rva"], "base": None}
        faces.append(face)
        if i not in paired:
            continue
        base, bvt, bface = paired[i]
        face.update(base=base, base_offset=bvt["offset"], base_rva=bvt["rva"])
        for s, (target, btarget) in enumerate(zip(dfaces[i], bface)):
            if target == btarget or pure(btarget):
                continue
            findings.append({"class": cls, "face": vt["offset"], "vtable": vt["rva"], "slot": s,
                             "entry": int(vt["entries"][s], 16), "target": target, "base": base,
                             "base_face": bvt["offset"], "base_target": btarget})
    return faces, findings


# ---------------------------------------------------------------- our sources

ROW = re.compile(r'\{\s*"([^"]*)",\s*(0x[0-9a-fA-F]+)\s*,[^,]*,[^,]*,\s*(.*)\}\s*,?\s*(?://.*)?$')
ROW_START = re.compile(r'\s*\{\s*"[^"]*",\s*0x[0-9a-fA-F]+\s*,')


def hook_rows(texts):
    """(name, rva, replacement, path) of every hook row in the given {path: text} of src/hook/tables/*.cpp."""
    out = []
    for path, text in texts.items():
        lines = text.splitlines()
        k = 0
        while k < len(lines):
            line = lines[k]
            # a row wrapped over lines (`{"name", 0xRVA, size, crc,` then the replacement): joined up to its `},`
            if ROW_START.match(line) and not ROW.search(line):
                j = k
                while j + 1 < len(lines) and j - k < 4 and not re.search(r"\}\s*,?\s*(?://.*)?$", lines[j]):
                    j += 1
                    line += " " + lines[j].strip()
                k = j
            m = ROW.search(line)
            if m:
                out.append((m.group(1), int(m.group(2), 16), m.group(3), path))
            k += 1
    return out


def names_class(replacement, short):
    # `ClassAdapters::`, or a face helper of a class not converted (`ClassFace::`, `ClassUnknownFace::`: the image's
    # tables stay in effect and the row is what replaces the slot), or the bodies of a class written in parts
    # before its declaration (`ClassSkinBodies::`, `ClassBonesBodies::`).
    # `ClassThunks::` holds the adjustor-face entries of a class converted with its faces written out
    # (cGZPersistDBSerialRecordThunks::SetGZStr).
    return bool(re.search(rf"(?<![\w]){re.escape(short)}(Adapters|Thunks|\w*Face|\w*Bodies)?\s*::", replacement)
                or re.search(rf"AN_{re.escape(short)}_", replacement))


def short_name(cls):
    # A class in an anonymous namespace keeps its mangled RTTI name (.?AVName@?A0x...@@): the class is Name.
    m = re.match(r"\.\?A[VU]([A-Za-z_]\w*)@", cls)
    if m:
        return m.group(1)
    return cls.rsplit("::", 1)[-1]


def class_files(short, texts):
    """The src/ files (of {path: text}) declaring `class short` (with a body) or defining `short::` members."""
    decl = re.compile(rf"\b(?:class|struct)\s+{re.escape(short)}\b[^;{{]*\{{")
    member = re.compile(rf"(?<![\w:]){re.escape(short)}::~?\w+\s*\(")
    return [p for p, t in texts.items() if decl.search(t) or member.search(t)]


def rva_pattern(rva):
    return re.compile(rf"\b0x0*{rva:x}\b", re.I)


VIRTUAL = re.compile(r"^\s*virtual\b")


def source_account(rvas, short, files, texts):
    """'file:line' where a file of the class names one of `rvas` at an override (see the module doc), else None."""
    anchor = re.compile(rf"\boverride\b|(?<![\w:]){re.escape(short)}::~?\w+\s*\(")
    pats = [rva_pattern(r) for r in rvas]
    for path in files:
        lines = texts[path].splitlines()
        anchors = [k for k, line in enumerate(lines) if anchor.search(line)]
        for k, line in enumerate(lines):
            if not any(p.search(line) for p in pats):
                continue
            # a face table written out in our source (a `final` face class standing for one of the image's tables,
            # src/gz/cGZPersistDBSerialRecordFaces.cpp's cRZIStream face) names a slot's body on its `virtual` line
            if "override" in line or "OriginalFunction" in line or VIRTUAL.search(line) or \
                    any(abs(a - k) <= 3 for a in anchors):
                return f"{path}:{k + 1}"
    return None


DTOR = re.compile(r"deleting.destructor|DeletingDestructor", re.I)


def member_of(name):
    """The member a db name gives a body (`ns::cClass<...>::Member (note)` -> Member), or None for an unnamed one
    (FUN_, shared_vf_, vfN) or a deleting destructor."""
    if not name or DTOR.search(name):
        return None
    name = re.sub(r"\s*\(.*$", "", name)
    while "<" in name:
        stripped = re.sub(r"<[^<>]*>", "", name)
        if stripped == name:
            break
        name = stripped
    last = name.rsplit("::", 1)[-1]
    if not re.fullmatch(r"[A-Za-z_]\w*", last) or re.match(r"(FUN_|shared_vf_|vf\d+$|thunk_)", last):
        return None
    return last


def override_account(f, short, files, texts, name_of):
    """'file:line' where the class declares the override of the member the base's body in the slot is (by its db
    name), or its destructor for a deleting-destructor slot; else None."""
    if "base_target" not in f:
        return None
    base_name, own_name = name_of(f["base_target"]), name_of(f["target"])
    if DTOR.search(base_name or "") or DTOR.search(own_name or ""):
        pat = re.compile(rf"~{re.escape(short)}\s*\(")
    else:
        member = member_of(base_name)
        if not member:
            return None
        pat = re.compile(rf"\b{re.escape(member)}\s*\([^;{{]*\)\s*(?:const\s*)?override\b")
    # Only inside the class's own declaration (a file of the class can name another class's members).
    for path in files:
        text = texts[path]
        for name, _, body, start in class_bodies(text, with_start=True):
            if name != short:
                continue
            m = pat.search(body)
            if m:
                return f"{path}:{text.count(chr(10), 0, start + m.start()) + 1}"
    return None


def account(f, short, files, texts, rows, name_of=lambda rva: None):
    rvas = {f["target"], f["entry"]}
    for name, rva, repl, path in rows:
        if rva in rvas and names_class(repl, short):
            return f"hook row {name} ({path})"
    where = source_account(rvas, short, files, texts)
    if where:
        return f"named at {where}"
    where = override_account(f, short, files, texts, name_of)
    return f"override of the base's member at {where}" if where else None


def class_bodies(text, with_start=False):
    """(short name, namespace guess, body text[, the body's start in text]) of each class/struct declaration with a
    base list in `text`."""
    out = []
    for m in re.finditer(r"\b(?:class|struct)\s+(\w+)\s*(?:final\s*)?:\s*[^;{]*\{", text):
        depth, k = 1, m.end()
        while k < len(text) and depth:
            depth += {"{": 1, "}": -1}.get(text[k], 0)
            k += 1
        spaces = re.findall(r"\bnamespace\s+(\w+)\s*\{", text[:m.start()])
        out.append((m.group(1), spaces, text[m.end():k]) + ((m.end(),) if with_start else ()))
    return out


DEFINE = re.compile(r"^[ \t]*#[ \t]*define[ \t]+(\w+)\(([^)]*)\)((?:[^\n]*\\\n)*[^\n]*)", re.M)


def _call_args(text, k):
    """(args, end) of the parenthesised argument list opening at text[k] == '(' (top-level commas), None if open."""
    depth, start, args = 0, k + 1, []
    for j in range(k, len(text)):
        ch = text[j]
        if ch in "(<[{":
            depth += 1
        elif ch in ")>]}":
            depth -= 1
            if depth == 0:
                args.append(text[start:j].strip())
                return args, j + 1
        elif ch == "," and depth == 1:
            args.append(text[start:j].strip())
            start = j + 1
    return None


def expand_class_macros(text):
    """`text` with each use of a function-like macro of the file that declares a class with a base list
    (`#define CMD(cls) class cls : public cBase { ... }`, then `CMD(cFoo);`) replaced by its expansion, so the class
    scans see `class cFoo : public cBase {...}` (lane 261202c's NGZ_COMMAND_CLASS). The expansion stays on the use's
    lines (its newlines kept after it), so every line number of the file is unchanged. Only the file's own macros,
    plain parameter substitution and `##` pasting: a macro from another header or a nested macro is not expanded."""
    macros = {}
    for m in DEFINE.finditer(text):
        params = [p.strip() for p in m.group(2).split(",") if p.strip()]
        body = re.sub(r"\s+", " ", re.sub(r"\\\n", " ", m.group(3))).strip()
        if params and re.search(r"\b(?:class|struct)\s+[^;{]*:[^;{]*\{", body) and \
                any(re.search(rf"\b(?:class|struct)\s+(?:\w+\s*##\s*)?{re.escape(p)}\b", body) for p in params):
            macros[m.group(1)] = (params, body, m.span())
    if not macros:
        return text
    defines = [span for _, _, span in macros.values()]
    out, last = [], 0
    for m in re.finditer(rf"\b({'|'.join(map(re.escape, macros))})\s*\(", text):
        if m.start() < last or any(a <= m.start() < b for a, b in defines):
            continue
        params, body, _ = macros[m.group(1)]
        got = _call_args(text, m.end() - 1)
        if not got or len(got[0]) != len(params):
            continue
        args, end = got
        expansion = body
        for p, a in zip(params, args):
            expansion = re.sub(rf"(?<![\w]){re.escape(p)}(?![\w])", lambda _m, a=a: a, expansion)
        expansion = re.sub(r"\s*##\s*", "", expansion)
        out.append(text[last:m.start()])
        out.append(expansion + "\n" * text.count("\n", m.start(), end))
        last = end
    out.append(text[last:])
    return "".join(out)


def real_classes(texts, classes):
    """db class names declared in the src/ texts with a base list and an `override` in the body."""
    found = []
    for path, text in sorted(texts.items()):
        for short, spaces, body in class_bodies(text):
            if not re.search(r"\boverride\b", body):
                continue
            name, cands = tsdb.resolve_class(short, classes)
            if not name and cands:
                hits = [c for c in cands if c.endswith("::" + short) and any(f"{s}::" in c for s in spaces)]
                name = hits[0] if len(hits) == 1 else None
            if name and classes[name].get("vftables") and name not in found:
                found.append(name)
    return found


# ---------------------------------------------------------------- main

def read_texts(globs):
    out = {}
    for g in globs:
        for p in sorted(ROOT.glob(g)):
            out[p.relative_to(ROOT).as_posix()] = p.read_text(encoding="utf-8", errors="replace")
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("classes", nargs="*")
    ap.add_argument("--all", action="store_true", help="every real C++ class under src/ the db knows")
    ap.add_argument("--errors", action="store_true", help="print only unaccounted slots")
    ap.add_argument("--files", nargs="+", default=[], metavar="SRC",
                    help="also the real C++ classes these src/ files declare (tools/guard.py: a branch's changed files)")
    ap.add_argument("--json", action="store_true",
                    help="print {classes, unaccounted: [{class, face, slot, target, base_target}]} instead")
    args = ap.parse_args(argv)
    if not args.classes and not args.all and not args.files:
        ap.error("name a class, or --files, or --all")

    import facedigest
    img = facedigest.Image()
    classes = {c["name"]: c for c in tsdb.jsonl("classes.jsonl")}
    library = tsdb.library_rvas()
    cache = {}

    def body_of(rva):
        if rva not in cache:
            cache[rva] = facedigest.follow(img, rva)[3]
        return cache[rva]

    def pure(rva):
        return rva == PURECALL or (img.name(rva) or "") == "_purecall"

    src = read_texts(["src/**/*.h", "src/**/*.cpp"])
    tables = {p: t for p, t in src.items() if p.startswith("src/hook/tables/")}
    rows = hook_rows(tables)
    code = {p: expand_class_macros(t) for p, t in src.items() if not p.startswith("src/hook/tables/")}

    names = []
    for q in args.classes:
        name, cands = tsdb.resolve_class(q, classes)
        if not name:
            print(f"{q}: no single class; candidates: {cands[:10]}")
            return 2
        names.append(name)
    if args.all:
        names += [n for n in real_classes(code, classes) if n not in names]
    if args.files:
        picked = {p.replace("\\", "/"): code[p.replace("\\", "/")] for p in args.files if p.replace("\\", "/") in code}
        names += [n for n in real_classes(picked, classes) if n not in names]

    errors = 0
    unaccounted = []
    for cls in names:
        short = short_name(cls)
        files = class_files(short, code)
        faces, findings = class_findings(cls, classes, body_of, pure)
        lines = []
        for f in findings:
            why = account(f, short, files, code, rows, img.name)
            if not why:
                errors += 1
                unaccounted.append({"class": cls, "face": f["face"], "slot": f["slot"], "target": f"{f['target']:#x}",
                                    "base_target": f"{f['base_target']:#x}", "target_name": img.name(f["target"])})
            if args.json:
                continue
            if why and args.errors:
                continue
            lines.append(f"  {'ok   ' if why else 'ERROR'} face +{f['face']} ({f['vtable']}) slot {f['slot']}: "
                         f"{f['target']:#x} ({img.name(f['target']) or '?'}), entry {f['entry']:#x}; "
                         f"{short_name(f['base'])} +{f['base_face']} has {f['base_target']:#x} "
                         f"({img.name(f['base_target']) or '?'})" + (f": {why}" if why else ": unaccounted"))
        if args.json or (args.errors and not lines):
            continue
        print(f"{cls}: {len(findings)} own slot(s), files {', '.join(files) or '(none found)'}")
        if not args.errors:
            for face in faces:
                pair = (f"{short_name(face['base'])} +{face['base_offset']} ({face['base_rva']})" if face["base"]
                        else "no base face (new; pure interface slots)")
                print(f"  face +{face['offset']} ({face['rva']}) <- {pair}")
        for line in lines:
            print(line)
    if args.json:
        print(json.dumps({"classes": names, "unaccounted": unaccounted}))
    else:
        print(f"slotaudit: {len(names)} class(es), {errors} unaccounted slot(s)")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
