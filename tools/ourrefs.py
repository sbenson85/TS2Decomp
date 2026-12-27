"""Which game addresses our built code holds: a scan of the host executable we ship (build/Release/ts2host.exe, with
its linker map) for 32-bit values that point into the game image, for tools/callers.py.

Our code turns a game RVA into a pointer in several forms: GameAddress(kConst) links to the absolute address (game base
+ RVA, an immediate or a dword in data); a helper taking the RVA as an argument (VTableOf(rva)), a table of RVAs, a
constant computed from another (kBase + 8) hold the bare RVA. Source patterns miss some of these; the built code holds
them all as one of the two values. scan() looks for both, at every byte offset of every section, and keeps a hit unless
the bytes around it show it is not a value: in an executable section, a hit is dropped only when the instruction
covering it (decoded linearly from the nearest preceding map symbol) is a real instruction and the hit is not its 4-byte
immediate or displacement (a look-alike straddling instructions; about 1 in 5 code hits in our host); bytes the decoding
doesn't cover cleanly (data, jump tables) count. In data every hit counts except unaligned ones inside compiler or
linker metadata (byte-packed unwind maps, volatile metadata). Hits inside a third-party library we link (THIRD_PARTY,
by the map's `library:object` name) are dropped: that code knows nothing of the game, so its bytes only look like an
address (FreeType's af_blue_strings held 20 e0 a4 a0, read as 0xa0a4e020, 2026-10-28). The toolchain's static
libraries (libucrt, libcmt, libvcruntime, libcpmt) count as third-party the same way. Linker-synthesised PE metadata
ranges recorded in the executable's own directories — `IMAGE_DIRECTORY_ENTRY_DEBUG` payloads (such as the POGO section
contribution table, whose `.rsrc$01` RVA `0xd9e000` collided with `cVertexComponentArrayDX`'s vtable on 2026-12-21) and
`IMAGE_VOLATILE_METADATA` tables from the load config — are also dropped, as they carry RVAs of our own image with no
object-file relocations. Nothing else is left out by
object: the map can't say where a symbol-less object's bytes end. Hook rows and traps hold bare function RVAs and CRCs; callers.py drops hits on their
CRCs (scan's `ignore`).

A value inside our own image may be one of our addresses, not a game RVA: the host is linked fixed at 0x400000, and
since 2026-11-25 its data reaches the numbers the game's vtable RVAs have (std::ctype<char>::id at 0xd9bf80 read as
cDraw2D's vtable). The executable has no relocation table (/FIXED), so the object file decides: a hit is dropped when
the object's own relocations (ObjectRelocs, read from the build tree beside the exe) put an address relocation of a
symbol at that site: the linker wrote the value, the source never held it. A hit stays when the object or the symbol
can't be found, or when no relocation is there (a literal RVA that happens to lie in our image).

Usage: tools/py -I tools/ourrefs.py [--exe build/Release/ts2host.exe] 0xRVA...   (who in our binary holds each value)
"""
import argparse
import bisect
import re
import struct
import sys
from array import array
from itertools import compress, count
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

DEFAULT_EXE = "build/Release/ts2host.exe"
METADATA = re.compile(r"(unwindtable|tryblocktable|stateUnwindMap|ipToStateMap|catchsym|volatile_metadata)\b|"
                      r"(__tryblocktable|__unwindtable|__catchsym)\$")
# Our static libraries built from third-party sources (CMakeLists.txt), and the toolchain's own static libraries (CRT,
# vcruntime, STL): none of them knows the game (libucrt:input.obj held a look-alike of cGZSndEaRenderer's vtable slot 5
# as an operand, 2026-11-11). Templates instantiated in our objects stay attributed to our objects.
THIRD_PARTY = ("ts2freetype:", "ts2lua50:", "libucrt:", "libcmt:", "LIBCMT:", "libvcruntime:", "libcpmt:")
SYMBOL = re.compile(r"^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(?:[fi]\s+)*(\S+)\s*$", re.M)


def game_base():
    return int(re.search(r"kGameBase\s*=\s*(0x[0-9a-fA-F]+)", (tsdb.ROOT / "src/game/game.h").read_text()).group(1), 16)


def undecorate(name):
    """Readable enough for a report: ?Fn@Class@@... -> Class::Fn."""
    m = re.match(r"\?([^@?]+)@([^@?]+)@@", name)
    if m:
        return f"{m.group(2)}::{m.group(1)}"
    return name.lstrip("_?")


class Binary:
    """Our built executable and its map: symbols by address, section bytes."""

    _detail = None  # the capstone decoder for operand fields, made on first use

    def __init__(self, exe, mapfile=None):
        import pefile
        self.exe = Path(exe)
        self.map = Path(mapfile) if mapfile else self.exe.with_suffix(".map")
        pe = pefile.PE(str(self.exe), fast_load=True)
        self.base = pe.OPTIONAL_HEADER.ImageBase
        self.sections = []  # (name, va, executable, bytes)
        for s in pe.sections:
            data = pe.get_data(s.VirtualAddress, s.Misc_VirtualSize)
            self.sections.append((s.Name.rstrip(b"\0").decode(errors="replace"), self.base + s.VirtualAddress,
                                  bool(s.Characteristics & 0x20000000), data))
        self.symbols = []  # sorted (va, name, object)
        for _, _, name, va, obj in SYMBOL.findall(self.map.read_text(errors="replace")):
            v = int(va, 16)
            if obj != "<absolute>" and self.base <= v < self.base + pe.OPTIONAL_HEADER.SizeOfImage:
                self.symbols.append((v, name, obj))
        self.symbols.sort()
        self._starts = [s[0] for s in self.symbols]
        self._decoded = {}
        self.end = self.base + pe.OPTIONAL_HEADER.SizeOfImage
        self.pe_metadata = []  # (start_va, end_va) of linker-synthesised PE metadata (debug, imports/IAT, volatile)
        pe.parse_data_directories(directories=[
            pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_DEBUG"],
            pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG"],
            pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IMPORT"],
            pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IAT"],
            pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXPORT"],
            pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT"],
        ])
        for dir_name in ("IMAGE_DIRECTORY_ENTRY_IMPORT", "IMAGE_DIRECTORY_ENTRY_IAT",
                         "IMAGE_DIRECTORY_ENTRY_EXPORT", "IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT"):
            dd = pe.OPTIONAL_HEADER.DATA_DIRECTORY[pefile.DIRECTORY_ENTRY[dir_name]]
            if dd.VirtualAddress and dd.Size:
                self.pe_metadata.append((self.base + dd.VirtualAddress, self.base + dd.VirtualAddress + dd.Size))
        for imp in getattr(pe, "DIRECTORY_ENTRY_IMPORT", ()):
            tbl_sz = (len(imp.imports) + 1) * 4
            for rva in (imp.struct.OriginalFirstThunk, imp.struct.FirstThunk):
                if rva:
                    self.pe_metadata.append((self.base + rva, self.base + rva + tbl_sz))
        for d in getattr(pe, "DIRECTORY_ENTRY_DEBUG", ()):
            rva, sz = d.struct.AddressOfRawData, d.struct.SizeOfData
            if rva and sz:
                self.pe_metadata.append((self.base + rva, self.base + rva + sz))
        lc = getattr(pe, "DIRECTORY_ENTRY_LOAD_CONFIG", None)
        vmp = getattr(getattr(lc, "struct", None), "VolatileMetadataPointer", 0)
        if vmp and self.base <= vmp < self.end:
            try:
                sz, _, acc_rva, acc_sz, rng_rva, rng_sz = struct.unpack_from("<6I", pe.get_data(vmp - self.base, 24))
                if sz >= 24:
                    self.pe_metadata.append((vmp, vmp + sz))
                    if acc_rva and acc_sz:
                        self.pe_metadata.append((self.base + acc_rva, self.base + acc_rva + acc_sz))
                    if rng_rva and rng_sz:
                        self.pe_metadata.append((self.base + rng_rva, self.base + rng_rva + rng_sz))
            except (struct.error, pefile.PEFormatError):
                pass
        self.relocs = ObjectRelocs(self.exe)

    def symbol_at(self, va):
        i = bisect.bisect_right(self._starts, va) - 1
        return self.symbols[i] if i >= 0 else (self.base, "?", "?")

    def symbols_at(self, sym_va):
        """All map symbols sharing exact VA `sym_va` (e.g. /ALTERNATENAME aliases or /OPT:ICF COMDAT folds)."""
        lo = bisect.bisect_left(self._starts, sym_va)
        hi = bisect.bisect_right(self._starts, sym_va)
        return self.symbols[lo:hi]

    def operand_check(self, sym_va, data, sec_va, site):
        """True when `site` is an immediate or displacement of an instruction decoded linearly from sym_va, False when
        it lies inside an instruction elsewhere (opcode or ModRM bytes, a field straddling two instructions), True
        (unknown: keep it) when the decoding doesn't cover it cleanly."""
        if sym_va not in self._decoded:
            import capstone
            md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
            md.skipdata = True
            nxt = bisect.bisect_right(self._starts, sym_va)
            end = self._starts[nxt] if nxt < len(self._starts) else sec_va + len(data)
            end = min(end, sec_va + len(data))
            # Boundaries first, cheaply, for the whole symbol; the operand fields only of the instruction a site is in.
            self._decoded[sym_va] = [(address, address + size, name != ".byte")  # (start, end, real instruction)
                                     for address, size, name, _ in md.disasm_lite(data[sym_va - sec_va:end - sec_va], sym_va)]
        spans = self._decoded[sym_va]
        i = bisect.bisect_right(spans, (site, float("inf"))) - 1
        if i < 0 or not spans[i][2] or not (spans[i][0] <= site < spans[i][1]):
            return True
        return site in self.operand_fields(spans[i][0], data[spans[i][0] - sec_va:spans[i][1] - sec_va])

    def operand_fields(self, address, code):
        """Where one instruction (its bytes `code`) holds an address: its 32-bit immediate and displacement, by site.
        Everything when capstone can't say, as the caller keeps a site then."""
        import capstone
        if self._detail is None:
            self._detail = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
            self._detail.detail = True
        fields = set()
        try:
            for ins in self._detail.disasm(code, address, 1):
                # A relative call/jmp/jcc's rel32 is a displacement, not an address: its bytes can equal a game address
                # by chance (a call into the image at 0x5bc524 read as 0xa05b72e7).
                relative = ins.group(capstone.CS_GRP_CALL) or ins.group(capstone.CS_GRP_JUMP)
                if ins.imm_size == 4 and not relative:
                    fields.add(ins.address + ins.imm_offset)
                if ins.disp_size == 4:
                    fields.add(ins.address + ins.disp_offset)
        except capstone.CsError:
            return range(address, address + len(code))
        return fields

    def scan(self, values, ignore=None):
        """{value: [(site va, symbol, object, in code)]} for every 32-bit occurrence of a value in `values`; ignore(value,
        symbol, object, in code) -> True drops a hit the caller knows is something else (a hook row's CRC)."""
        values = set(values)
        out = {}
        for _, sec_va, executable, data in self.sections:
            for shift in range(4):
                n = (len(data) - shift) // 4
                words = array("I", data[shift:shift + 4 * n])
                if sys.byteorder != "little":
                    words.byteswap()
                for k in compress(count(), map(values.__contains__, words)):
                    w = words[k]
                    site = sec_va + shift + 4 * k
                    sym_va, name, obj = self.symbol_at(site)
                    if obj.startswith(THIRD_PARTY) or obj.lower().endswith(".dll"):
                        continue  # third-party library bytes or linker-generated DLL import thunks / IAT slots
                    pe_meta = getattr(self, "pe_metadata", ())
                    if not executable and any(lo <= site < hi for lo, hi in pe_meta):
                        continue  # linker-synthesised PE metadata (debug payloads e.g. POGO, volatile metadata)
                    if not executable and site % 4 and (obj == "<linker-defined>" or METADATA.match(name)):
                        continue  # byte-packed compiler / linker metadata (unwind maps, volatile metadata)
                    if executable and not self.operand_check(sym_va, data, sec_va, site):
                        continue
                    if ignore and ignore(w, name, obj, executable):
                        continue
                    relocs = getattr(self, "relocs", None)
                    if (relocs is not None and self.base <= w < getattr(self, "end", 0)
                            and (any(relocs.relocated(s_obj, s_name, site - sym_va)
                                     for _, s_name, s_obj in self.symbols_at(sym_va))
                                 or (not executable and any(relocs.relocated(s_obj, s_name, -4)
                                                            for _, s_name, s_obj in self.symbols_at(site + 4))))):
                        continue  # an address of ours the linker wrote there (including vtable RTTI slot -1 at sym-4)
                    out.setdefault(w, []).append((site, name, obj, executable))
        return out


class ObjectRelocs:
    """Where our object files have address relocations (IMAGE_REL_I386_DIR32 / DIR32NB): the sites the linker filled
    with an address of ours. Objects are found in the build tree by the map's `library:object` name."""

    def __init__(self, exe):
        exe = Path(exe)
        self.root, self.config = exe.parent.parent / "CMakeFiles", exe.parent.name
        self._paths = None
        self._objs = {}

    def candidates(self, obj):
        if self._paths is None:
            self._paths = {}
            for p in self.root.glob(f"*.dir/{self.config}/**/*.obj") if self.root.is_dir() else ():
                self._paths.setdefault(p.name, []).append(p)
        lib, _, name = obj.rpartition(":")
        paths = self._paths.get(name, [])
        return [p for p in paths if p.relative_to(self.root).parts[0] == lib + ".dir"] if lib else paths

    @staticmethod
    def parse(path):
        """(symbols {name: [(section, value)]}, relocs {section: offsets carrying an address relocation})."""
        d = Path(path).read_bytes()
        if d[:4] == bytes((0, 0, 255, 255)) and struct.unpack_from("<H", d, 4)[0] >= 2:  # bigobj
            nsec, symptr, nsym = struct.unpack_from("<III", d, 44)
            sec_at, symsize, symfmt = 56, 20, "<8sIiHBB"
        else:
            machine, nsec, _, symptr, nsym, optsize = struct.unpack_from("<HHIIIH", d, 0)
            if machine != 0x14c:
                raise ValueError("not an x86 COFF object")
            sec_at, symsize, symfmt = 20 + optsize, 18, "<8sIhHBB"
        strtab = symptr + nsym * symsize
        relocs = {}
        for i in range(nsec):
            _, _, _, _, _, relptr, _, nrel, _, flags = struct.unpack_from("<8sIIIIIIHHI", d, sec_at + 40 * i)
            if flags & 0x01000000 and nrel == 0xFFFF:  # IMAGE_SCN_LNK_NRELOC_OVFL: the first record holds the count
                nrel = struct.unpack_from("<I", d, relptr)[0]
            sites = set()
            for k in range(nrel):
                va, _, kind = struct.unpack_from("<IIH", d, relptr + 10 * k)
                if kind in (6, 7):  # DIR32, DIR32NB
                    sites.add(va)
            relocs[i + 1] = sites
        symbols, k = {}, 0
        while k < nsym:
            raw, value, section, _, _, aux = struct.unpack_from(symfmt, d, symptr + symsize * k)
            if raw[:4] == bytes(4):
                at = strtab + struct.unpack_from("<I", raw, 4)[0]
                name = d[at:d.index(bytes(1), at)].decode(errors="replace")
            else:
                name = raw.rstrip(bytes(1)).decode(errors="replace")
            if section > 0:
                symbols.setdefault(name, []).append((section, value))  # a static name can be defined twice
                # (MSVC names a static's dynamic initialiser stub and its atexit destructor alike)
            k += 1 + aux
        return symbols, relocs

    def relocated(self, obj, symbol, offset):
        """True when some object file named `obj` defines `symbol` and has an address relocation `offset` bytes in."""
        for p in self.candidates(obj):
            if p not in self._objs:
                try:
                    self._objs[p] = self.parse(p)
                except (OSError, ValueError, struct.error):
                    self._objs[p] = ({}, {})
            symbols, relocs = self._objs[p]
            if any(value + offset in relocs.get(section, ()) for section, value in symbols.get(symbol, ())):
                return True
        return False


def default_exe():
    return tsdb.ROOT / DEFAULT_EXE


def references(rvas, exe=None, encodings=("abs", "rva")):
    """{rva: [description]} for each RVA our binary holds as game base + RVA ("abs") or as the bare RVA ("rva")."""
    b = Binary(exe or default_exe())
    gb = game_base()
    want = {}
    for r in rvas:
        if "abs" in encodings:
            want.setdefault((gb + r) & 0xFFFFFFFF, []).append((r, "game address"))
        if "rva" in encodings:
            want.setdefault(r, []).append((r, "RVA"))
    out = {}
    for value, hits in b.scan(want).items():
        for r, how in want[value]:
            for site, name, obj, code in hits:
                out.setdefault(r, []).append(f"{b.exe.name} {site:#x} in {undecorate(name)} ({obj}): "
                                             f"{'operand' if code else 'data'} holds the {how} {value:#x}")
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("rvas", nargs="+")
    ap.add_argument("--exe", default=None)
    args = ap.parse_args()
    found = references([int(r, 16) for r in args.rvas], args.exe)
    for r in args.rvas:
        hits = found.get(int(r, 16), [])
        print(f"{r}: {len(hits)} reference(s) in our binary")
        for h in hits:
            print(f"  {h}")


if __name__ == "__main__":
    main()
