"""Owned-statics check: the image-free definitions in standalone/owned_*.cpp and standalone/owned_statics/*.cpp against
the image's bytes at the same RVA.

    tools/py -I tools/ownedcheck.py [--verbose] [files...]
    tools/py -I tools/ownedcheck.py --add RVA TYPE [--group NAME]    # into owned_statics/NAME.cpp (made when missing)
    tools/py -I tools/ownedcheck.py --diff-base main                  # the branch's new class-valued definitions

An owned static (`TS2_OWNED_STATIC(type, rva) = ...;`, game/owned.h) is the image's data in a hooked build and our
definition in an image-free one, so the two must hold the same value. Checked, per definition:
  - a string (`const char name[] = "..."`): the bytes and the terminator equal the image's at the RVA. A definition
    marked `// own text` on its line is a message in our own wording (the original's text is not copied): there the
    printf conversions (in order), a leading '*' or newline and a trailing newline must match the image's instead;
  - a text cell (`const char *` = "..."): the image's cell points at the same text; `= ts2_rva_X`: at RVA X;
  - an import slot (`void *` = reinterpret_cast<void *>(::Name)): the image's import table has Name at that slot;
    a pointer cell `= &ts2_rva_X` holds X's address;
  - integers, integer arrays and GUIDs given as literals: the same little-endian bytes;
  - `{}` (zeroed) integer, byte and char scalars and arrays: the image's bytes are zero there (initialised data or
    .bss, which loads as zero);
  - a static the game fills at start-up (db/initializers.jsonl: a name's hash, a value, a computed one), which no
    image-free program runs: the definition holds what the initialiser leaves there, computed from the tables in
    src/app/StaticInit*.cpp. `{}` is right only on a line marked `// runtime-null: <reason>`.
Anything else (class objects, initialisers naming constants, function results) is counted as not checked and listed
with --verbose. Also: no RVA twice among the files one program links (conflicts()). Exits 1 on any mismatch. Facts only:
reads the image, prints RVAs and lengths, never its text.
"""
import argparse
import bisect
import json
import math
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cppscan  # noqa: E402
import tsdb  # noqa: E402

MACRO_START = re.compile(r"\bTS2_OWNED_STATIC\(")
DIMS_RE = re.compile(r"\s*(?P<dims>(?:\[[^\]]*\])*)")
RVA_RE = re.compile(r"[0-9a-fA-F]+")


class OwnedMatch:
    """Match-like object for TS2_OWNED_STATIC(type, rva)[dims], supporting commas inside template/paren args."""

    def __init__(self, start, end, typ, rva, dims):
        self._start, self._end = start, end
        self._groups = {"type": typ, "rva": rva, "dims": dims}

    def start(self):
        return self._start

    def end(self):
        return self._end

    def group(self, name):
        return self._groups[name]


def iter_owned_statics(text):
    """Yield OwnedMatch for each TS2_OWNED_STATIC(type, rva)[dims], splitting at the last top-level comma."""
    for m in MACRO_START.finditer(text):
        i = m.end()
        depth_angle = depth_paren = depth_bracket = 0
        last_comma = -1
        while i < len(text):
            c = text[i]
            if c == "<":
                depth_angle += 1
            elif c == ">" and depth_angle > 0:
                depth_angle -= 1
            elif c == "(":
                depth_paren += 1
            elif c == ")":
                if depth_paren == 0 and depth_angle == 0 and depth_bracket == 0:
                    break
                depth_paren = max(0, depth_paren - 1)
            elif c == "[":
                depth_bracket += 1
            elif c == "]" and depth_bracket > 0:
                depth_bracket -= 1
            elif c == "," and depth_angle == 0 and depth_paren == 0 and depth_bracket == 0:
                last_comma = i
            i += 1
        if i >= len(text) or last_comma < 0:
            continue
        typ = text[m.end():last_comma].strip()
        rva = text[last_comma + 1:i].strip()
        if not typ or not RVA_RE.fullmatch(rva):
            continue
        dm = DIMS_RE.match(text, i + 1)
        yield OwnedMatch(m.start(), dm.end(), typ, rva, dm.group("dims"))


# The files that hold the image-free programs' owned statics. Every program links owned_statics.cpp and each group's file
# in owned_statics/ (CMakeLists.txt, OWNED_STATICS_EXTRA); the other .cpp files in standalone/, owned_graphics.cpp too, go
# into some of them.
OWNED_STATICS = "standalone/owned_statics.cpp"
OWNED_GRAPHICS = "standalone/owned_graphics.cpp"
OWNED_EXTRA = re.compile(r"standalone/owned_statics/(?!owned_(?:statics|graphics)\.)[A-Za-z0-9_][\w.-]*\.cpp")
ALTERNATE = re.compile(r"/alternatename:_?ts2_rva_([0-9a-fA-F]+)=([^\s\"]+)")
# What some programs define in their own .cpp because the others must not have it.
BANNED = {"10faf74": "standalone/hood_load.cpp, lot_tick.cpp and boot_check.cpp define it themselves"}


def rva_key(text):
    """The hex digits of an RVA as every check here compares them: lower case, no 0x, no leading zeros."""
    return text.strip().lower().removeprefix("0x").lstrip("0") or "0"


def is_owned_file(path):
    """Whether a repo path is one of the owned-statics files linked beside the programs."""
    return path in (OWNED_STATICS, OWNED_GRAPHICS) or bool(OWNED_EXTRA.fullmatch(path))


def owned_files(root=None):
    """The owned-statics files of a checkout: standalone/owned_*.cpp and standalone/owned_statics/*.cpp."""
    folder = Path(root or tsdb.ROOT) / "standalone"
    return sorted(folder.glob("owned_*.cpp")) + sorted((folder / "owned_statics").glob("*.cpp"))


def standalone_texts(root=None):
    """{repo path: text} of every .cpp that can define an owned static: standalone/*.cpp and owned_statics/*.cpp."""
    root = Path(root or tsdb.ROOT)
    files = sorted((root / "standalone").glob("*.cpp")) + sorted((root / "standalone/owned_statics").glob("*.cpp"))
    return {f.relative_to(root).as_posix(): f.read_text(encoding="utf-8", errors="replace") for f in files}


def defined_rvas(text):
    """The RVAs a file defines, as rva_key()s in order; `TS2_OWNED_STATIC(T, rva);` alone only declares one."""
    code = cppscan.strip_comments(text, keep_strings=True)
    return [rva_key(m.group("rva")) for _, m, body, _ in statements(code) if body.strip()]


def conflicts(files):
    """[message] for owned statics a program would link twice, or that no shared file may define. files: {repo path:
    text} (standalone_texts). Among the files every program links (owned_statics.cpp, owned_statics/) an RVA is defined
    once and aliased to one target; none of the others defines it again (two programs may each define the same one)."""
    shared, aliases, own, out = {}, {}, {}, []
    for path, text in sorted(files.items()):
        code = cppscan.strip_comments(text, keep_strings=True)
        everywhere = is_owned_file(path) and path != OWNED_GRAPHICS
        for rva in defined_rvas(code):
            (shared if everywhere else own).setdefault(rva, []).append(path)
        if everywhere:
            for m in ALTERNATE.finditer(code):
                aliases.setdefault(rva_key(m.group(1)), {}).setdefault(m.group(2), path)
    for rva, paths in sorted(shared.items()):
        if len(paths) > 1:
            out.append(f"0x{rva} is defined {len(paths)} times: {', '.join(paths)}")
        if rva in own:
            out.append(f"0x{rva} is defined in {paths[0]}, which every program links, and in {', '.join(own[rva])}")
        if rva in aliases:
            out.append(f"0x{rva} is defined in {paths[0]} and aliased in {', '.join(sorted(aliases[rva].values()))}")
    for rva, targets in sorted(aliases.items()):
        if len(targets) > 1:
            out.append(f"0x{rva} is aliased to {len(targets)} targets: "
                       + ", ".join(f"{t} ({p})" for t, p in sorted(targets.items())))
    for rva, why in BANNED.items():
        for path in shared.get(rva, []) + sorted(set(aliases.get(rva, {}).values())):
            out.append(f"0x{rva} may not be defined in {path}: {why}")
    return out


INT_TYPES = {"uint8_t": (1, False), "int8_t": (1, True), "char": (1, True), "uint16_t": (2, False),
             "int16_t": (2, True), "uint32_t": (4, False), "int32_t": (4, True), "int": (4, True),
             "unsigned": (4, False), "DWORD": (4, False), "uint64_t": (8, False), "int64_t": (8, True)}
PRIMITIVE_SCALARS = frozenset({
    *INT_TYPES,
    "bool", "float", "double", "long", "unsigned long", "short", "unsigned short",
    "signed char", "unsigned char", "wchar_t", "char16_t", "char32_t",
    "size_t", "ptrdiff_t", "uintptr_t", "intptr_t",
    "WORD", "BYTE", "BOOL", "LONG", "ULONG", "ULONGLONG", "LONGLONG",
    "HMODULE", "HWND", "HANDLE", "HINSTANCE", "HDC", "HICON", "HCURSOR",
    "FARPROC", "PROC", "LPVOID", "LPCVOID", "LPSTR", "LPCSTR", "LPWSTR", "LPCWSTR",
    "rz::Proc",
})
FLOAT_LITERAL = re.compile(r"^-?\s*(?:\d+\.\d*|\.\d+|\d+)(?:[eE][-+]?\d+)?[fFlL]?$")
INT_LITERAL = re.compile(r"^-?\s*(0[xX][0-9a-fA-F]+|\d+)[uUlL]*$")
CONVERSION = re.compile(r"%[-+ #0]*(\*|\d+)?(\.(\*|\d+))?(hh|h|ll|l|L|I64|I32|I|z|j|t)?[diouxXeEfgGaAcspn%]")


class Image:
    def __init__(self, path):
        import pefile  # lazy: pure-text checks don't need pefile
        self.pe = pefile.PE(str(path), fast_load=True)
        self.pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IMPORT"]])
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.imports = {}
        for entry in getattr(self.pe, "DIRECTORY_ENTRY_IMPORT", []):
            for imp in entry.imports:
                if imp.name: self.imports[imp.address - self.base] = imp.name.decode("ascii", "replace")

    def read(self, rva, size):
        """The bytes at rva as loaded: raw data, zero beyond a section's raw size; None outside every section."""
        for s in self.pe.sections:
            start, vsize = s.VirtualAddress, max(s.Misc_VirtualSize, s.SizeOfRawData)
            if start <= rva and rva + size <= start + vsize:
                off = rva - start
                raw = s.get_data()[off:off + size] if off < s.SizeOfRawData else b""
                return raw + b"\0" * (size - len(raw))
        return None

    def cstring(self, rva, limit=0x10000):
        data = self.read(rva, 1)
        if data is None: return None
        out = bytearray()
        while len(out) < limit:
            b = self.read(rva + len(out), 1)
            if b is None or b == b"\0": break
            out += b
        return bytes(out)


def statements(text):
    """Each `TS2_OWNED_STATIC(...)...;` definition: (line number, OwnedMatch, body, comment)."""
    for m in iter_owned_statics(text):
        start, i, depth, in_str = m.start(), m.end(), 0, None
        line_start = text.rfind("\n", 0, start) + 1
        if text[line_start:start].strip().startswith("//"): continue
        while i < len(text):
            c = text[i]
            if in_str:
                if c == "\\": i += 1
                elif c == in_str: in_str = None
            elif c in "\"'": in_str = c
            elif c == "/" and text.startswith("//", i): i = text.find("\n", i) - 1
            elif c in "({[": depth += 1
            elif c in ")}]": depth -= 1
            elif c == ";" and depth == 0: break
            i += 1
        body = text[m.end():i]
        end_line = text.find("\n", i)
        comment = text[i + 1:end_line if end_line >= 0 else len(text)]
        yield text.count("\n", 0, start) + 1, m, body, comment


ESCAPES = {"n": 10, "t": 9, "r": 13, "0": 0, "\\": 92, "\"": 34, "'": 39, "a": 7, "b": 8, "f": 12, "v": 11, "?": 63}


def string_literals(expr):
    """The bytes of a run of adjacent string literals (with the terminator), or None when expr is anything else."""
    expr = cppscan.strip_comments(expr, keep_strings=True).strip()
    out, i = bytearray(), 0
    if not expr.startswith('"'): return None
    while i < len(expr):
        if expr[i].isspace():
            i += 1; continue
        if expr[i] != '"': return None
        i += 1
        while i < len(expr) and expr[i] != '"':
            c = expr[i]
            if c == "\\":
                n = expr[i + 1]
                if n == "x":
                    j = i + 2
                    while j < len(expr) and expr[j] in "0123456789abcdefABCDEF": j += 1
                    out.append(int(expr[i + 2:j], 16) & 0xff); i = j; continue
                if n in "01234567":
                    j = i + 1
                    while j < len(expr) and j < i + 4 and expr[j] in "01234567": j += 1
                    out.append(int(expr[i + 1:j], 8) & 0xff); i = j; continue
                if n not in ESCAPES: return None
                out.append(ESCAPES[n]); i += 2; continue
            out += c.encode("latin-1"); i += 1
        i += 1
    return bytes(out) + b"\0"


def int_literal(s):
    s = s.strip()
    if not INT_LITERAL.match(s): return None
    neg = s.startswith("-")
    s = s.lstrip("-").strip().rstrip("uUlL")
    v = int(s, 0)
    return -v if neg else v


def pack(value, size):
    return (value & ((1 << (8 * size)) - 1)).to_bytes(size, "little")


def conversions(b):
    text = b.decode("latin-1")
    return [m.group(0) for m in CONVERSION.finditer(text)]


def shape(b):
    """What an own-wording text must keep: the conversions, the first character when it is '*' or a newline, a
    trailing newline."""
    body = b.rstrip(b"\0")
    return conversions(body), body[:1] if body[:1] in (b"*", b"\n") else b"", body.endswith(b"\n")


# ---- Statics the game's initialisers fill at start-up ----

# The initialisers that only store plain data. One with a constructor belongs to an object, which ours constructs itself.
FILLING_KINDS = ("key-hash", "value", "computed", "class-inline")
# The element (size, count, struct format) of the aggregates owned statics are declared with.
AGGREGATES = {"audioambience::NameHash": (4, 2, "I"), "math::Quaternion": (4, 4, "f")}
KEY_TAG = 0xff000000


def _crc_table(polynomial, shift, top):
    out = []
    for i in range(256):
        v = i << shift
        for _ in range(8):
            carry = v & top
            v = (v << 1) & 0xffffffff
            if carry: v ^= polynomial
        out.append(v)
    return out


CRC24_TABLE = _crc_table(0x1864cfb, 16, 0x800000)
CRC32_TABLE = _crc_table(0x4c11db7, 24, 0x80000000)


def crc24(name, lower):
    """rz::Crc24 (src/rz/StringKeyParser.cpp) of an ASCII name, its capitals made small with `lower`."""
    h = 0xb704ce
    for c in (name.lower() if lower else name).encode("ascii"):
        h = ((h << 8) ^ CRC24_TABLE[((h >> 16) ^ c) & 0xff]) & 0xffffffff
    return h & 0xffffff


def crc32(name, lower):
    """rz::Crc32 of an ASCII name (no final inversion), its capitals made small with `lower`."""
    h = 0xffffffff
    for c in (name.lower() if lower else name).encode("ascii"):
        h = ((h << 8) & 0xffffffff) ^ CRC32_TABLE[((h >> 24) ^ c) & 0xff]
    return h


def f32(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


def rotation(axis, half_angle):
    """math::Quaternion::FromAxisHalfAngle, rounded to float after every operation as there: (x, y, z, w)."""
    length = f32(math.sqrt(f32(f32(f32(axis[0] * axis[0]) + f32(axis[1] * axis[1])) + f32(axis[2] * axis[2]))))
    inverse, s = f32(1 / length), f32(math.sin(half_angle))
    return tuple(f32(f32(a * inverse) * s) for a in axis) + (f32(math.cos(half_angle)),)


def rotation_product(a, b):
    """math::Quaternion::PreMultiplyNormalised: a * b, normalised."""
    def total(first, *rest):
        for r in rest: first = f32(first + r)
        return first
    (bx, by, bz, bw), (ax, ay, az, aw) = a, b
    m = lambda p, q: f32(p * q)  # noqa: E731
    x = total(m(bx, aw), m(bw, ax), m(by, az), -m(bz, ay))
    y = total(m(by, aw), m(bw, ay), m(bz, ax), -m(bx, az))
    z = total(m(bz, aw), m(bw, az), m(bx, ay), -m(by, ax))
    w = total(m(bw, aw), -m(bx, ax), -m(by, ay), -m(bz, az))
    inverse = f32(1 / f32(math.sqrt(total(m(x, x), m(y, y), m(z, z), m(w, w)))))
    return tuple(m(inverse, v) for v in (x, y, z, w))


NAME_ROW = re.compile(r'\{\s*(\d+),\s*0x[0-9a-fA-F]+,\s*(0x[0-9a-fA-F]+),\s*"([^"]*)"\s*\}')
VALUE_ROW = re.compile(r"\{\s*(\d+),\s*0x[0-9a-fA-F]+,\s*(0x[0-9a-fA-F]+),\s*(\w+),\s*ValueOp::(\w+),\s*(\w+)\s*\}")
ROTATION_ROW = re.compile(r"\{\s*(\d+),\s*0x[0-9a-fA-F]+,\s*(0x[0-9a-fA-F]+),\s*K::Rotation,")
CONSTANT = re.compile(r"\b(kRotation\w+) = (0x[0-9a-fA-F]+)")


def _table(text, name):
    m = re.search(rf"\b{name}\[\] = \{{(.*?)^\}};", text, re.S | re.M)
    return cppscan.strip_comments(m.group(1), keep_strings=True) if m else ""


def expected_values(sources, image):
    """{rva: bytes} of what the start-up tables (`sources`: StaticInit.cpp, StaticInitValues.cpp, StaticInitH5.h
    and StaticInitH5.cpp joined) store, one entry per row. Rows whose value is an address or needs another initialiser's result are left out."""
    out = {}
    for _, rva, name in NAME_ROW.findall(_table(sources, "kNameKeys")):
        out[int(rva, 16)] = struct.pack("<I", crc24(name, True) | KEY_TAG)
    for _, rva, name in NAME_ROW.findall(_table(sources, "kNameKeyPairs")):
        out[int(rva, 16)] = struct.pack("<2I", crc24(name, False) | KEY_TAG, crc32(name, True))
    for _, rva, source, op, constant in VALUE_ROW.findall(_table(sources, "kValues")):
        rva, source, constant = int(rva, 16), int(source, 0), int(constant, 0)
        negate = lambda b: bytes(v ^ (0x80 if i % 4 == 3 else 0) for i, v in enumerate(b))  # noqa: E731
        if op == "StoreConstant": out[rva] = struct.pack("<I", constant)
        elif op == "Copy": out[rva] = image.read(source, 4 * constant)
        elif op == "Negate": out[rva] = negate(image.read(source, 4 * constant))
        elif op == "CopyAndNegateTriples":
            triples = [image.read(source + 12 * t, 12) for t in range(constant)]
            out[rva] = b"".join(t + negate(t) for t in triples)
        elif op == "Length":
            out[rva] = struct.pack("<I", len(image.cstring(struct.unpack("<I", image.read(source, 4))[0] - image.base)))
        elif op == "Box":
            a, b = image.read(source, 12), image.read(source + 0x18, 12)
            out[rva] = b + a + struct.pack("<3f", *(v * 0.5 for v in struct.unpack("<3f", b)))
    at = {name: int(rva, 16) for name, rva in CONSTANT.findall(sources)}
    for _, rva in ROTATION_ROW.findall(sources):
        a, b = (rotation(struct.unpack("<3f", image.read(at[f"kRotationAxis{k}"], 12)),
                         struct.unpack("<d", image.read(at[f"kRotationHalfAngle{k}"], 8))[0]) for k in "AB")
        out[int(rva, 16)] = struct.pack("<4f", *rotation_product(a, b))
    return out


class StartupStatics:
    """What the game's static initialisers leave in the image's data: `writes`, {rva: (slot, initialiser)} of every
    store of plain data, and `values`, expected_values()."""

    def __init__(self, rows, values):
        self.values = values
        self.writes = {}
        for row in rows:
            if row["kind"] in FILLING_KINDS and not row["ctors"]:
                for w in row["writes"]: self.writes[int(w, 16)] = (row["slot"], row["rva"])
        self.starts = sorted(self.writes)

    @classmethod
    def load(cls, image, root=None):
        root = Path(root or tsdb.ROOT)
        lines = (root / "db/initializers.jsonl").read_text(encoding="utf-8").splitlines()
        sources = "\n".join((root / "src/app" / name).read_text(encoding="utf-8")
                            for name in ("StaticInit.cpp", "StaticInitValues.cpp", "StaticInitH5.h", "StaticInitH5.cpp"))
        return cls([json.loads(line) for line in lines if line.strip()], expected_values(sources, image))

    def writer(self, rva, size):
        """(slot, initialiser) of the first store into the range, or None."""
        i = bisect.bisect_left(self.starts, rva)
        return self.writes[self.starts[i]] if i < len(self.starts) and self.starts[i] < rva + size else None

    def expected(self, rva, size):
        """The range's bytes after start-up, or None when no table row covers all of it."""
        for start, data in self.values.items():
            if start <= rva and rva + size <= start + len(data): return data[rva - start:rva - start + size]
        return None


def plain_layout(base_type, dims):
    """(element size, element count, struct format) of a definition of plain data, None for anything else."""
    count = 1
    if dims:
        count = int_literal(dims.strip("[]")) if dims.count("[") == 1 else None
        if not count: return None
    if base_type in AGGREGATES:
        size, n, code = AGGREGATES[base_type]
        return size, n * count, code
    if base_type.endswith("*") or base_type == "FARPROC": return 4, count, "I"
    if base_type == "float": return 4, count, "f"
    if base_type == "bool": return 1, count, "I"
    if base_type in INT_TYPES: return INT_TYPES[base_type][0], count, "I"
    return None


def literal_bytes(layout, body):
    """The bytes a definition of plain_layout() `layout` has with this initialiser; None when it isn't all literals."""
    size, count, code = layout
    expr = cppscan.strip_comments(body.strip().removeprefix("="), keep_strings=True).strip()
    if expr.startswith("{") and expr.endswith("}"): expr = expr[1:-1]
    parts = [p.strip() for p in expr.split(",") if p.strip()]
    if len(parts) > count: return None
    out = b""
    for p in parts:
        if code == "f":
            if not FLOAT_LITERAL.match(p): return None
            out += struct.pack("<f", float(p.rstrip("fFlL").replace(" ", "")))
        else:
            v = {"nullptr": 0, "false": 0, "true": 1}.get(p, int_literal(p))
            if v is None: return None
            out += pack(v, size)
    return out + b"\0" * (size * (count - len(parts)))


def startup_check(startup, rva, base_type, dims, body, comment):
    """How a definition stands to the initialiser that fills it: None (none does, or it isn't plain data with a literal
    value), ("ok", ""), ("unchecked", why) or ("fail", message)."""
    layout = plain_layout(base_type, dims)
    if not layout: return None
    size = layout[0] * layout[1]
    writer = startup.writer(rva, size)
    if not writer: return None
    ours = literal_bytes(layout, body)
    if ours is None: return None
    by = f"start-up slot {writer[0]} ({writer[1]})"
    reason = re.search(r"runtime-null:\s*(\S.*)", comment)
    if reason and not any(ours): return "unchecked", f"null on purpose ({by}): {reason.group(1).strip()}"
    expected = startup.expected(rva, size)
    if expected is None:
        if any(ours): return "unchecked", f"{by} fills it with a value this check doesn't know"
        return "fail", f"zeroed here, but {by} fills it (give its value, or say why not: `// runtime-null: <reason>`)"
    if ours == expected: return "ok", ""
    if layout[2] == "f": want = ", ".join(f"{v:.9g}f" for v in struct.unpack(f"<{layout[1]}f", expected))
    else:
        want = ", ".join(f"{int.from_bytes(expected[i:i + layout[0]], 'little'):#0{2 + 2 * layout[0]}x}"
                         for i in range(0, size, layout[0]))
    return "fail", f"{by} fills it with {{{want}}}"


def check(image, path, results, verbose, startup=None):
    text = path.read_text(encoding="utf-8")
    rel = path.relative_to(tsdb.ROOT).as_posix()
    for line, m, body, comment in statements(text):
        rva = int(m.group("rva"), 16)
        typ = " ".join(m.group("type").split())
        base_type = typ.replace("const ", "").strip()
        dims = m.group("dims")
        own_text = "own text" in comment
        where = f"{rel}:{line} {rva:#x}"

        def fail(msg):
            results["fail"].append(f"{where}: {msg}")

        def unchecked(why):
            results["unchecked"].append(f"{where}: {why}")

        body = body.strip()
        verdict = startup_check(startup, rva, base_type, dims, body, comment) if startup else None
        if verdict:
            if verdict[0] == "ok": results["ok"] += 1
            else: results[verdict[0]].append(f"{where}: {verdict[1]}")
            continue
        if body in ("{}", "{ }"):
            n = 1
            if dims:
                inner = dims.strip("[]")
                n = int_literal(inner) if dims.count("[") == 1 else None
                if n is None:
                    unchecked("zeroed array of no literal length"); continue
            if base_type.endswith("*") or base_type in ("FARPROC", "float"): unit = 4
            elif base_type == "bool": unit = 1
            elif base_type in INT_TYPES: unit = INT_TYPES[base_type][0]
            else:
                unchecked(f"zeroed {typ}"); continue
            size = unit * n
            data = image.read(rva, size)
            if data is None: fail(f"{size} bytes outside the image")
            elif any(data): fail(f"zeroed here, the image's {size} bytes are not all zero")
            else: results["ok"] += 1
            continue
        if not body.startswith("="):
            unchecked(f"initialiser of {typ}"); continue
        expr = cppscan.strip_comments(body[1:], keep_strings=True).strip()

        if base_type == "char" and dims == "[]":
            ours = string_literals(expr)
            if ours is None:
                unchecked("char array not given as string literals"); continue
            theirs = image.read(rva, len(ours))
            if theirs is None:
                fail("outside the image"); continue
            if own_text:
                img = image.cstring(rva) + b"\0"
                if shape(ours) != shape(img):
                    fail(f"own text: its conversions, leading or trailing character {shape(ours)} are not the "
                         f"image's {shape(img)}")
                elif ours == img:
                    fail("marked own text, but the text is the image's (drop the marker)")
                else: results["ok"] += 1
            elif theirs != ours:
                at = next(i for i in range(len(ours)) if ours[i] != theirs[i])
                fail(f"text differs from the image's at byte {at} of {len(ours)} (own wording: mark the line `// own text`)")
            else: results["ok"] += 1
            continue

        if base_type == "char *" and not dims:
            cell = image.read(rva, 4)
            if cell is None:
                fail("outside the image"); continue
            target = struct.unpack("<I", cell)[0] - image.base
            ours = string_literals(expr)
            ref = re.fullmatch(r"&?\s*ts2_rva_([0-9a-fA-F]+)", expr)
            if ours is not None:
                if image.cstring(target) + b"\0" != ours: fail("the image's cell points at other text")
                else: results["ok"] += 1
            elif ref:
                if target != int(ref.group(1), 16): fail(f"the image's cell points at {target:#x}, ours at {ref.group(1)}")
                else: results["ok"] += 1
            else: unchecked("text cell of no literal")
            continue

        if base_type in ("void *", "FARPROC") and not dims:
            imp = re.fullmatch(r"reinterpret_cast<\s*(void \*|FARPROC)\s*>\(\s*&?\s*::(\w+)\s*\)", expr)
            ref = re.fullmatch(r"&\s*ts2_rva_([0-9a-fA-F]+)", expr)
            if imp:
                name = image.imports.get(rva)
                if name is None: fail(f"no import slot at {rva:#x} (ours: {imp.group(2)})")
                elif name != imp.group(2): fail(f"the image's import slot is {name}, ours {imp.group(2)}")
                else: results["ok"] += 1
            elif ref:
                cell = image.read(rva, 4)
                value = struct.unpack("<I", cell)[0] if cell else None
                if value == 0: unchecked("pointer cell the image sets at run time (zero at load)")
                elif value is None or value - image.base != int(ref.group(1), 16):
                    fail(f"the image's cell holds {value and hex(value - image.base)}, ours {ref.group(1)}")
                else: results["ok"] += 1
            else: unchecked(f"pointer initialiser {expr[:40]}")
            continue

        if base_type in INT_TYPES:
            size, _ = INT_TYPES[base_type]
            if not dims:
                values = [int_literal(expr)]
            elif dims.count("[") == 1 and expr.startswith("{") and expr.endswith("}"):
                values = [int_literal(v) for v in expr[1:-1].split(",") if v.strip()]
                n = int_literal(dims.strip("[]")) if dims != "[]" else len(values)
                if n is not None and len(values) < n: values += [0] * (n - len(values))
            else: values = [None]
            if any(v is None for v in values):
                unchecked(f"{typ}{dims} not given as integer literals"); continue
            ours = b"".join(pack(v, size) for v in values)
            theirs = image.read(rva, len(ours))
            if theirs is None: fail("outside the image")
            elif theirs != ours and not any(theirs):
                unchecked(f"{typ}{dims} the image sets at run time (zero at load)")
            elif theirs != ours: fail(f"{len(ours)} bytes differ from the image's")
            else: results["ok"] += 1
            continue

        if base_type == "IID" and not dims:
            nums = [int_literal(v) for v in re.split(r"[{},]", expr) if v.strip()]
            if len(nums) != 11 or any(v is None for v in nums):
                unchecked("GUID not given as literals"); continue
            ours = struct.pack("<IHH8B", *nums)
            if image.read(rva, 16) != ours: fail("GUID differs from the image's")
            else: results["ok"] += 1
            continue

        unchecked(f"{typ}{dims}")


SORTED_HEADER = "// ---- RVA-sorted owned statics (tools/py -I tools/ownedcheck.py --add; keep sorted by RVA) ----"


GROUP_HEADER = """// Owned statics of {group} (standalone/owned_statics/README.md).
#include "game/owned.h"
"""


def add_owned_static(rva_text, typ, dims, init, comment, target_path):
    """Insert a TS2_OWNED_STATIC definition in RVA-sorted order in standalone/owned_statics.cpp or in a group's file
    under standalone/owned_statics/, which is made when it doesn't exist."""
    rva_hex = rva_key(rva_text)
    rva_int = int(rva_hex, 16)
    new_file = not target_path.exists()
    text = GROUP_HEADER.format(group=target_path.stem) if new_file else target_path.read_text(encoding="utf-8")
    if rva_hex in BANNED:
        print(f"ownedcheck --add: 0x{rva_hex} is not for the shared files: {BANNED[rva_hex]}", file=sys.stderr)
        return 1
    folder = target_path.parent if target_path.parent.name != "owned_statics" else target_path.parent.parent
    siblings = sorted(folder.glob("*.cpp")) + sorted((folder / "owned_statics").glob("*.cpp"))
    for f in siblings:
        if rva_hex in defined_rvas(f.read_text(encoding="utf-8")):
            print(f"ownedcheck --add: 0x{rva_hex} is already defined in {f.name}", file=sys.stderr)
            return 1
    dims_str = dims.strip() if dims else ""
    init_str = f" = {init.strip()}" if init else "{}"
    cmt_str = f" // {comment.strip()}" if comment else ""
    new_line = f"TS2_OWNED_STATIC({typ.strip()}, {rva_hex}){dims_str}{init_str};{cmt_str}"
    lines = text.splitlines()
    if SORTED_HEADER not in lines:
        lines.extend(["", SORTED_HEADER, new_line])
    else:
        hdr_idx = lines.index(SORTED_HEADER)
        insert_at = len(lines)
        for i in range(hdr_idx + 1, len(lines)):
            m = next(iter_owned_statics(lines[i]), None)
            if m and int(m.group("rva"), 16) > rva_int:
                insert_at = i
                break
        lines.insert(insert_at, new_line)
    target_path.parent.mkdir(parents=True, exist_ok=True)
    target_path.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print(f"added to {target_path.name}: {new_line}")
    return 0


def parse_definitions(text):
    """All TS2_OWNED_STATIC(...) definitions in `text`, without needing the PE image."""
    out = []
    for line, m, body, comment in statements(text):
        rva_raw = m.group("rva")
        rva_key = rva_raw.lower().lstrip("0") or "0"
        typ = " ".join(m.group("type").split())
        base_type = re.sub(r"\b(?:const|volatile)\b", "", typ)
        base_type = " ".join(base_type.split())
        dims = m.group("dims")
        body_clean = body.strip()
        sig_body = "{}" if body_clean == "{ }" else body_clean
        out.append({
            "line": line,
            "rva": int(rva_raw, 16),
            "rva_key": rva_key,
            "type": typ,
            "base_type": base_type,
            "dims": dims,
            "body": body_clean,
            "comment": comment.strip(),
            "signature": (typ, dims, sig_body),
        })
    return out


def _strip_template_args(name):
    out, depth = [], 0
    for ch in name:
        if ch == "<":
            depth += 1
        elif ch == ">":
            depth = max(0, depth - 1)
        elif depth == 0:
            out.append(ch)
    return "".join(out)


def unqualified_outer_type(base_type):
    """Unqualified outer identifier of a C++ type, e.g. 'gz::cCTGFramework' -> 'cCTGFramework'."""
    cleaned = _strip_template_args(base_type).strip().rstrip("*& ")
    return cleaned.split("::")[-1].strip() if cleaned else ""


def is_pointer_type(base_type):
    return base_type.rstrip().endswith("*")


def is_primitive_or_pointer(base_type):
    return is_pointer_type(base_type) or base_type in PRIMITIVE_SCALARS


def _is_literal_scalar_init(base_type, body):
    """True for primitive/pointer literal initialisers that are not class-valued (e.g. '= nullptr', '{1.0f}')."""
    if body in ("{}", "{ }"):
        return True
    if body.startswith("{") and body.endswith("}"):
        inner = body[1:-1].strip()
        if not inner:
            return True
        parts = [p.strip() for p in inner.split(",") if p.strip()]
        return all(int_literal(p) is not None or FLOAT_LITERAL.match(p) or p in ("true", "false", "nullptr", "NULL")
                   for p in parts)
    if body.startswith("="):
        expr = cppscan.strip_comments(body[1:], keep_strings=True).strip()
        if is_pointer_type(base_type):
            return (expr in ("nullptr", "NULL", "0")
                    or string_literals(expr) is not None
                    or re.fullmatch(r"&?\s*ts2_rva_[0-9a-fA-F]+", expr) is not None
                    or re.fullmatch(r"reinterpret_cast<\s*(?:void \*|FARPROC)\s*>\(\s*&?\s*::\w+\s*\)", expr) is not None)
        if base_type in ("float", "double"):
            return FLOAT_LITERAL.match(expr) is not None
        if base_type == "bool":
            return expr in ("true", "false", "0", "1")
        if base_type in INT_TYPES:
            return int_literal(expr) is not None
    return False


def is_checked_shape(defn):
    """True when ownedcheck.check() verifies this definition against the image bytes (not 'unchecked')."""
    base_type, dims, body = defn["base_type"], defn["dims"], defn["body"]
    if body in ("{}", "{ }"):
        if dims:
            if dims.count("[") != 1 or int_literal(dims.strip("[]")) is None:
                return False
        return (is_pointer_type(base_type) or base_type in ("FARPROC", "float", "bool")
                or base_type in INT_TYPES)
    if not body.startswith("="):
        return False
    expr = cppscan.strip_comments(body[1:], keep_strings=True).strip()
    if base_type == "char" and dims == "[]":
        return string_literals(expr) is not None
    if base_type == "char *" and not dims:
        return (string_literals(expr) is not None
                or re.fullmatch(r"&?\s*ts2_rva_[0-9a-fA-F]+", expr) is not None)
    if base_type in ("void *", "FARPROC") and not dims:
        return (re.fullmatch(r"reinterpret_cast<\s*(?:void \*|FARPROC)\s*>\(\s*&?\s*::\w+\s*\)", expr) is not None
                or re.fullmatch(r"&\s*ts2_rva_[0-9a-fA-F]+", expr) is not None)
    if base_type in INT_TYPES:
        if not dims:
            return int_literal(expr) is not None
        if dims.count("[") == 1 and expr.startswith("{") and expr.endswith("}"):
            values = [int_literal(v) for v in expr[1:-1].split(",") if v.strip()]
            return all(v is not None for v in values)
        return False
    if base_type == "IID" and not dims:
        nums = [int_literal(v) for v in re.split(r"[{},]", expr) if v.strip()]
        return len(nums) == 11 and all(v is not None for v in nums)
    return False


def _extract_brace_body(text, open_brace):
    depth, i = 0, open_brace
    while i < len(text):
        c = text[i]
        if c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                return text[open_brace + 1:i]
        i += 1
    return ""


def build_type_kind_lookup(type_names, header_texts):
    """Map unqualified type name -> 'union' | 'class' | 'struct' | 'pod_struct' by scanning header texts."""
    wanted = {n for n in type_names if n}
    found = {}
    if not wanted:
        return found
    decl_re = re.compile(
        r"\b(enum\s+(?:class|struct)|union|class|struct)\s+(?:__declspec\([^)]*\)\s+)?(\w+)\b"
        r"(?:\s+final\b)?\s*(:[^{;]*)?(?=\{|;)"
    )
    for text in header_texts:
        stripped = cppscan.strip_comments(text, keep_strings=False)
        for m in decl_re.finditer(stripped):
            kw, name, tail = m.group(1), m.group(2), m.group(3) or ""
            if kw.startswith("enum"):
                continue  # enum class / enum struct are scalar enumerations, not class-valued objects
            if name not in wanted:
                continue
            pos = m.end()
            if pos >= len(stripped) or stripped[pos] != "{":
                continue  # forward declaration
            if kw == "union":
                found[name] = "union"
            elif kw == "class":
                found[name] = "class"
            else:
                body = _extract_brace_body(stripped, pos)
                has_base = ":" in tail
                has_nontrivial = (
                    has_base
                    or bool(re.search(rf"\bvirtual\b|~\s*{re.escape(name)}\s*\(|\b{re.escape(name)}\s*\(", body))
                    or bool(re.search(r"\b(?:std|stdext)::|\bc[A-Z]\w*\s+\w+\s*[;\[={]", body))
                )
                found[name] = "struct" if has_nontrivial else "pod_struct"
    return found


def is_storage_slot_type(base_type, type_kind=None):
    """True for inactive union storage slots (declared union, or *StorageSlot naming convention)."""
    outer = unqualified_outer_type(base_type)
    kind = (type_kind or {}).get(outer)
    if kind == "union":
        return True
    if kind in ("class", "struct"):
        return False
    return outer.endswith("StorageSlot")


def is_class_valued_storage(defn, type_kind=None):
    """True for newly added/changed class-valued storage definitions needing explicit lifetime review."""
    base_type = defn["base_type"]
    if is_primitive_or_pointer(base_type):
        return False
    if is_storage_slot_type(base_type, type_kind):
        return False
    outer = unqualified_outer_type(base_type)
    kind = (type_kind or {}).get(outer)
    if kind == "pod_struct":
        return False
    if kind in ("class", "struct"):
        return True
    if re.search(r"(?:^|::)(?:std|stdext)::", base_type) or re.match(r"^c[A-Z]", outer):
        return True
    return False


def changed_definitions(old_text, new_text):
    """[(change, defn)] for definitions in `new_text` added or changed relative to `old_text`."""
    old_by_rva = {}
    for d in parse_definitions(old_text):
        old_by_rva.setdefault(d["rva_key"], []).append(d["signature"])
    out = []
    for d in parse_definitions(new_text):
        prev = old_by_rva.get(d["rva_key"])
        if prev is None:
            out.append(("added", d))
        elif d["signature"] not in prev:
            out.append(("changed", d))
    return out


def diagnose_changed_definitions(old_text, new_text, path=OWNED_STATICS, type_kind=None):
    """Inspect only added/changed TS2_OWNED_STATIC definitions and return structured diagnostics.

    Untouched existing definitions, checked primitives/pointers/arrays, and union storage slots (*StorageSlot or
    types declared `union`) are intentionally silent so union storage-slot fixes produce zero false-positive noise.
    """
    items = []
    for change, d in changed_definitions(old_text, new_text):
        if is_checked_shape(d):
            continue
        if is_storage_slot_type(d["base_type"], type_kind):
            continue
        if is_primitive_or_pointer(d["base_type"]) and _is_literal_scalar_init(d["base_type"], d["body"]):
            continue
        rva_text = f"0x{d['rva_key']}"
        typ_full = f"{d['type']}{d['dims']}"
        if is_class_valued_storage(d, type_kind):
            msg = (f"{path}:{d['line']} {rva_text} ({change}): CLASS-VALUED TS2_OWNED_STATIC({typ_full}) "
                   f"init={d['body']!r} -- review lifetime: prefer aligned byte storage or an inactive storage union "
                   "(e.g. *StorageSlot) when constructed lazily so unrelated standalone gates do not pull CRT static "
                   "constructors")
            items.append({"kind": "class-valued", "change": change, "path": path, "line": d["line"],
                          "rva": rva_text, "type": d["type"], "dims": d["dims"], "init": d["body"], "message": msg})
        else:
            msg = (f"{path}:{d['line']} {rva_text} ({change}): unchecked TS2_OWNED_STATIC({typ_full}) "
                   f"init={d['body']!r}")
            items.append({"kind": "unchecked", "change": change, "path": path, "line": d["line"],
                          "rva": rva_text, "type": d["type"], "dims": d["dims"], "init": d["body"], "message": msg})
    return items


def diff_base_check(base_ref, target_path=None):
    """Run changed-definition diagnostics on owned_statics.cpp and owned_statics/*.cpp (or one file) against git
    `base_ref` (no PE needed). A definition that only moved from one of the files to another counts as unchanged."""
    import subprocess
    root = tsdb.ROOT
    if target_path:
        targets = [Path(target_path)]
    else:
        targets = [root / OWNED_STATICS, *sorted((root / "standalone/owned_statics").glob("*.cpp"))]
    try:
        mb = subprocess.run(["git", "merge-base", base_ref, "HEAD"], cwd=root, capture_output=True, text=True,
                            check=True).stdout.strip()
    except subprocess.CalledProcessError as ex:
        err = (ex.stderr or str(ex)).strip().splitlines()[0] if (ex.stderr or str(ex)).strip() else str(ex)
        print(f"ownedcheck --diff-base {base_ref}: git merge-base failed: {err}", file=sys.stderr)
        return 2

    def base_text(rel):
        proc = subprocess.run(["git", "show", f"{mb}:{rel}"], cwd=root, capture_output=True, text=True,
                              encoding="utf-8", errors="replace")
        return proc.stdout if proc.returncode == 0 else ""

    rels = [t.resolve().relative_to(root.resolve()).as_posix() for t in targets]
    old_text = "\n".join(base_text(r) for r in dict.fromkeys([*rels, OWNED_STATICS]))
    new_texts = {r: t.read_text(encoding="utf-8") for r, t in zip(rels, targets) if t.exists()}
    changed = [c for text in new_texts.values() for c in changed_definitions(old_text, text)]
    wanted = {unqualified_outer_type(d["base_type"]) for _, d in changed if not is_primitive_or_pointer(d["base_type"])}
    header_texts = []
    if wanted:
        for h in (root / "src").rglob("*"):
            if h.suffix not in (".h", ".hpp", ".inl") or not h.is_file():
                continue
            try:
                t = h.read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            if any(w in t for w in wanted):
                header_texts.append(t)
    type_kind = build_type_kind_lookup(wanted, header_texts)
    items = [i for r, text in new_texts.items()
             for i in diagnose_changed_definitions(old_text, text, path=r, type_kind=type_kind)]
    for item in items:
        prefix = "WARNING" if item["kind"] == "class-valued" else "unchecked"
        print(f"{prefix}: {item['message']}")
    n_cls = sum(1 for i in items if i["kind"] == "class-valued")
    print(f"ownedcheck --diff-base {base_ref}: {len(changed)} added/changed, {n_cls} class-valued, "
          f"{len(items) - n_cls} other unchecked")
    return 0


def main():
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="replace")
    if hasattr(sys.stderr, "reconfigure"):
        sys.stderr.reconfigure(errors="replace")
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("files", nargs="*", help="default: standalone/owned_*.cpp and standalone/owned_statics/*.cpp")
    ap.add_argument("--verbose", action="store_true", help="list what is not checked")
    ap.add_argument("--diff-base", metavar="REF",
                    help="report added/changed unchecked and class-valued TS2_OWNED_STATIC definitions vs git REF (no image needed)")
    ap.add_argument("--add", nargs=2, metavar=("RVA", "TYPE"),
                    help="insert TS2_OWNED_STATIC(TYPE, RVA) into standalone/owned_statics.cpp in RVA-sorted order")
    ap.add_argument("--group", help="with --add: into standalone/owned_statics/<GROUP>.cpp instead, made when missing")
    ap.add_argument("--dims", default="", help="array dimensions for --add, e.g. '[4]'")
    ap.add_argument("--init", default="", help="initialiser for --add (default: '{}' zero-init)")
    ap.add_argument("--comment", default="", help="trailing comment for --add")
    args = ap.parse_args()
    if args.diff_base:
        target = args.files[0] if args.files else None
        return diff_base_check(args.diff_base, target)
    if args.group and (not args.add or not OWNED_EXTRA.fullmatch(f"standalone/owned_statics/{args.group}.cpp")):
        ap.error("--group goes with --add and is a plain file name other than owned_statics and owned_graphics")
    if args.add:
        target = tsdb.ROOT / (f"standalone/owned_statics/{args.group}.cpp" if args.group else OWNED_STATICS)
        return add_owned_static(args.add[0], args.add[1], args.dims, args.init, args.comment, target)
    files = [Path(f).resolve() for f in args.files] or owned_files()
    image = Image(tsdb.unpacked_exe())
    results = {"ok": 0, "fail": [], "unchecked": []}
    startup = StartupStatics.load(image)
    for f in files: check(image, f, results, args.verbose, startup)
    if not args.files: results["fail"] += conflicts(standalone_texts())
    for line in results["fail"]: print("FAIL " + line)
    if args.verbose:
        for line in results["unchecked"]: print("not checked " + line)
    print(f"ownedcheck: {results['ok']} match the image, {len(results['fail'])} differ, "
          f"{len(results['unchecked'])} not checked")
    return 1 if results["fail"] else 0


if __name__ == "__main__":
    sys.exit(main())
