"""Post-build check of the game-base symbols and the fixed image.

Usage: checkgamebase.py <map file | exe | object directory (<build>/*.dir/<config>)> [...]
(exit 1, with the offending symbols, on any mismatch)

For every linker map:
  - every `ts2_rva_<hex>` symbol resolves to game base + <hex> (and at least one is linked at all);
  - every `OriginalEntry<RVA>` symbol (the targets of OriginalFunction<Fn, 0xRVA>(), src/game/original.h,
    named by tools/origsyms.py) is absolute and equals game base + RVA - the executable's preferred load
    address: a rel32 reference to an absolute symbol lands at the symbol's value plus the image base (the linker
    treats it as image-relative), so that is the value that makes the call reach game base + RVA.
    A map written by lld-link (difftest.exe's fast link: CMakeLists.txt TS2_DIFFTEST_LINKER) is link.exe's layout with
    16-digit addresses, its preferred load address among them; lld-link resolves a rel32 reference to an absolute
    symbol at the symbol's value, so there each OriginalEntry symbol must equal game base + RVA itself
    (tools/origsyms.py --out-lld).
For every exe: the image is fixed (relocations stripped, no ASLR), because calls to original code are
`call rel32` to absolute addresses that a load at another base would break.
For every object directory: no object references an OriginalEntry symbol other than by rel32 (a call or jump),
since any other reference (taking the address) would get the image-relative value, off by the image base;
src/game/original.h is built so that doesn't happen, and this fails the build if it does.
The game base is kGameBase in src/game/game.h. Reads names, addresses, PE flags and object relocations only; no
game bytes."""
import json
import os
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import origsyms  # noqa: E402

OBJ_CACHE_VERSION = 1

BASE = int(re.search(r"kGameBase\s*=\s*(0x[0-9a-fA-F]+)", (ROOT / "src/game/game.h").read_text()).group(1), 16)
# A symbol's value (Rva+Base) is 8 hex digits in link.exe's map, 16 in lld-link's.
LINE = re.compile(r"^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+_ts2_rva_([0-9a-fA-F]+)\s+((?:[0-9a-f]{8}){1,2})\s+<absolute>", re.M)
ENTRY = re.compile(r"^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\?\?\$OriginalEntry@\S*)\s+((?:[0-9a-f]{8}){1,2})\s+(\S+)", re.M)
PREFERRED = re.compile(r"Preferred load address is ([0-9a-fA-F]+)")
LLD_ADDRESS_DIGITS = 16  # lld-link writes the preferred load address (and every value) in 16 digits, link.exe in 8
IMAGE_REL_I386_REL32 = 0x14
IMAGE_SCN_LNK_NRELOC_OVFL = 0x01000000
IMAGE_FILE_RELOCS_STRIPPED = 0x0001
IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE = 0x0040


def check_map(path):
    text = Path(path).read_text(errors="replace")
    bad = 0
    m = PREFERRED.search(text)
    if not m:
        print(f"checkgamebase: {path}: no preferred load address in the map", file=sys.stderr)
        return 1
    exe_base = int(m.group(1), 16)
    lld = len(m.group(1)) == LLD_ADDRESS_DIGITS
    # The value a rel32 call needs: image-relative for link.exe, the address itself for lld-link (see above).
    rel32_bias = 0 if lld else exe_base
    found = LINE.findall(text)
    if not found:
        print(f"checkgamebase: {path}: no ts2_rva symbol linked", file=sys.stderr)
        bad += 1
    for rva, value in found:
        if int(value, 16) != BASE + int(rva, 16):
            print(f"checkgamebase: {path}: ts2_rva_{rva} = {value}, expected {BASE + int(rva, 16):08x}", file=sys.stderr)
            bad += 1
    entries = ENTRY.findall(text)
    for name, value, kind in entries:
        rva = origsyms.decode(name)
        want = None if rva is None else (BASE + rva - rel32_bias) & 0xFFFFFFFF
        if rva is None:
            print(f"checkgamebase: {path}: {name}: not a name tools/origsyms.py generates", file=sys.stderr)
            bad += 1
        elif kind != "<absolute>" or int(value, 16) != want:
            print(f"checkgamebase: {path}: {name} = {value} {kind}, expected absolute {want:08x} "
                  f"(RVA {rva:#x}, image base {exe_base:#x}, {'lld-link' if lld else 'link.exe'})", file=sys.stderr)
            bad += 1
    print(f"checkgamebase: {path}: {len(found)} ts2_rva symbol(s), {len(entries)} original-function symbol(s) checked"
          f"{' (lld-link map)' if lld else ''}")
    return bad


def check_exe(path):
    data = Path(path).read_bytes()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        print(f"checkgamebase: {path}: not a PE file", file=sys.stderr)
        return 1
    characteristics = struct.unpack_from("<H", data, pe + 22)[0]
    opt = pe + 24
    dll_characteristics = struct.unpack_from("<H", data, opt + 70)[0]
    bad = 0
    if not characteristics & IMAGE_FILE_RELOCS_STRIPPED:
        print(f"checkgamebase: {path}: relocations are not stripped (link with /FIXED)", file=sys.stderr)
        bad += 1
    if dll_characteristics & IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE:
        print(f"checkgamebase: {path}: DYNAMICBASE is set (link with /DYNAMICBASE:NO)", file=sys.stderr)
        bad += 1
    return bad


def non_rel32_refs(data):
    """[(section name, relocation type)] for every relocation in the COFF object `data` that targets an
    OriginalEntry symbol and isn't REL32."""
    if b"OriginalEntry" not in data:
        return []
    nsec = struct.unpack_from("<H", data, 2)[0]
    symptr, nsyms = struct.unpack_from("<II", data, 8)
    optsz = struct.unpack_from("<H", data, 16)[0]
    strings = symptr + nsyms * 18
    wanted, i = set(), 0
    while i < nsyms:
        rec = symptr + i * 18
        if data[rec:rec + 4] == b"\0\0\0\0":
            off = struct.unpack_from("<I", data, rec + 4)[0]
            name = data[strings + off:data.index(b"\0", strings + off)]
        else:
            name = data[rec:rec + 8].rstrip(b"\0")
        if name.startswith(b"??$OriginalEntry@"):
            wanted.add(i)
        i += 1 + data[rec + 17]
    out = []
    for s in range(nsec):
        sh = 20 + optsz + 40 * s
        sname = data[sh:sh + 8].rstrip(b"\0").decode(errors="replace")
        relptr = struct.unpack_from("<I", data, sh + 24)[0]
        nreloc = struct.unpack_from("<H", data, sh + 32)[0]
        chars = struct.unpack_from("<I", data, sh + 36)[0]
        first = 0
        if nreloc == 0xFFFF and chars & IMAGE_SCN_LNK_NRELOC_OVFL:  # the real count is in the first entry
            nreloc = struct.unpack_from("<I", data, relptr)[0]
            first = 1
        for r in range(first, nreloc):
            _, symidx, typ = struct.unpack_from("<IIH", data, relptr + 10 * r)
            if symidx in wanted and typ != IMAGE_REL_I386_REL32:
                out.append((sname, typ))
    return out


def check_objects(directory):
    base_dir = Path(directory)
    cache_path = base_dir / ".checkgamebase-cache.json"
    tool_mtime = Path(__file__).stat().st_mtime_ns
    cached = {}
    if cache_path.exists():
        try:
            raw = json.loads(cache_path.read_text(encoding="utf-8"))
            if raw.get("v") == OBJ_CACHE_VERSION and raw.get("tool") == tool_mtime:
                cached = raw.get("ok", {})
        except (OSError, ValueError):
            cached = {}

    objs = []
    stack = [("", str(base_dir))]
    while stack:
        rel_dir, full_dir = stack.pop()
        with os.scandir(full_dir) as it:
            for de in it:
                name = de.name
                rel = f"{rel_dir}/{name}" if rel_dir else name
                if de.is_dir(follow_symlinks=False):
                    stack.append((rel, de.path))
                elif name.lower().endswith(".obj"):
                    st = de.stat(follow_symlinks=False)
                    objs.append((rel, de.path, st.st_mtime_ns, st.st_size))
    objs.sort(key=lambda e: e[0])

    bad = scanned = 0
    new_ok = {}
    dirty = len(cached) != len(objs)
    for rel, full_path, mtime_ns, size in objs:
        hit = cached.get(rel)
        if hit is not None and hit[0] == mtime_ns and hit[1] == size:
            new_ok[rel] = hit
            continue
        scanned += 1
        dirty = True
        refs = non_rel32_refs(Path(full_path).read_bytes())
        if refs:
            for sec, typ in refs:
                print(f"checkgamebase: {full_path}: section {sec}: relocation type {typ:#x} against an OriginalEntry symbol "
                      f"(only a call or jump, rel32, reaches the right address)", file=sys.stderr)
                bad += 1
        else:
            new_ok[rel] = [mtime_ns, size]

    if dirty:
        try:
            tmp = cache_path.with_suffix(f".tmp.{os.getpid()}")
            tmp.write_text(json.dumps({"v": OBJ_CACHE_VERSION, "tool": tool_mtime, "ok": new_ok}), encoding="utf-8")
            os.replace(tmp, cache_path)
        except OSError:
            pass

    print(f"checkgamebase: {directory}: {len(objs)} object(s) checked ({scanned} scanned) for non-rel32 references to original functions")
    return bad


def main(paths):
    bad = 0
    for p in paths:
        if Path(p).is_dir():
            bad += check_objects(p)
        elif p.lower().endswith(".map"):
            bad += check_map(p)
        else:
            bad += check_exe(p)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
