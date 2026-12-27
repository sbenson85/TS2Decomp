#!/usr/bin/env python3
"""Recognise MSVC STL throw stubs: `push "<STL message>"; call std::_X<error>` and nothing else (10 bytes), such as
std::bitset::_Xran. tools/libmatch.py cannot accept them: with the relocations masked, dozens of library bodies have
these bytes. Here the two masked words are checked instead, so a stub is accepted only if all of this holds:

  - a db function starts there, its size is 10, and it is int3 padded (or the next function starts) at +10;
  - the pushed pointer is a NUL-terminated string in read-only data that is exactly one of MESSAGES (the literals of
    the MSVC STL headers);
  - the call target is a library-matches row whose names include the thrower that message is thrown with, and whose
    body constructs and throws exactly that exception: thrower -> constructor -> vtable, the vtable's class taken from
    the image's RTTI (db/classes.jsonl). The three throwers are byte-identical once masked, so their row names alone
    do not tell them apart.

An rva that db/status or db/crt-equivalents.jsonl already owns gets no row: one owner per rva (claimed_rvas).
The pushed ThrowInfo is not checked; the constructor's vtable decides the class.

A `push; jmp` form is rejected: the callee would read the string as its return address.

libmatch's full run adds these rows again (method "stl-throw-stub"), so they survive a rebuild.
  tools/py -I tools/stlthrowstubs.py            list the stubs not yet in db/library-matches.jsonl
  tools/py -I tools/stlthrowstubs.py --write    add them to it (additive, rows sorted by rva)
"""
import json
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

METHOD = "stl-throw-stub"
STUB_SIZE = 10
# message -> (std exception class, name for the row)
MESSAGES = {
    "invalid bitset position": ("out_of_range", "std::bitset::_Xran"),
    "invalid deque<T> subscript": ("out_of_range", "std::deque::_Xran"),
    "invalid vector subscript": ("out_of_range", "std::vector::_Xrange"),
    "invalid vector<bool> subscript": ("out_of_range", "std::vector<bool>::_Xrange"),
    "invalid string position": ("out_of_range", "std::basic_string::_Xran"),
    "invalid string_view position": ("out_of_range", "std::basic_string_view::_Xran"),
    "vector too long": ("length_error", "std::vector::_Xlength"),
    "vector<bool> too long": ("length_error", "std::vector<bool>::_Xlen"),
    "vector<T> too long": ("length_error", "std::vector::_Xlength"),
    "deque<T> too long": ("length_error", "std::deque::_Xlen"),
    "list too long": ("length_error", "std::list::_Xlength"),
    "list<T> too long": ("length_error", "std::list::_Xlength"),
    "map/set too long": ("length_error", "std::_Tree::_Xlength"),
    "map/set<T> too long": ("length_error", "std::_Tree::_Xlength"),
    "string too long": ("length_error", "std::basic_string::_Xlen"),
}
THROWER = {"out_of_range": "?_Xout_of_range@std@@YAXPBD@Z", "length_error": "?_Xlength_error@std@@YAXPBD@Z"}

# push ebp; mov ebp,esp; sub esp,0xc; lea ecx,[ebp-0xc]; push [ebp+8]; call ctor; push ThrowInfo;
# lea eax,[ebp-0xc]; push eax; call _CxxThrowException
_THROWER_BODY = re.compile(rb"\x55\x8b\xec\x83\xec\x0c\x8d\x4d\xf4\xff\x75\x08\xe8(.{4})\x68.{4}\x8d\x45\xf4\x50\xe8.{4}",
                           re.S)
# ... mov esi,ecx; mov [ebp-4],esi; call std::exception::exception; mov [esi],vtable; mov eax,esi; pop esi; leave; ret 4
_CTOR_BODY = re.compile(rb"\x55\x8b\xec\x51\x56\xff\x75\x08\x8b\xf1\x89\x75\xfc\xe8.{4}\xc7\x06(.{4})"
                        rb"\x8b\xc6\x5e\xc9\xc2\x04\x00", re.S)


class Image:
    """The mapped image with what the matcher needs: data (indexed by rva), base, and the read-only data ranges."""

    def __init__(self, data, base, rdata):
        self.data, self.base, self.rdata = data, base, rdata

    def call_target(self, at):
        """Target rva of the rel32 call/jmp whose operand starts at rva `at`."""
        return at + 4 + struct.unpack_from("<i", self.data, at)[0]

    def va_to_rva(self, at):
        return struct.unpack_from("<I", self.data, at)[0] - self.base

    def string(self, rva):
        """The NUL-terminated string at rva if it lies in read-only data, else None."""
        for lo, hi in self.rdata:
            if lo <= rva < hi:
                end = self.data.find(b"\0", rva, min(hi, rva + 128))
                return None if end < 0 else self.data[rva:end].decode("latin-1")
        return None


def thrown_class(image, thrower, vtables):
    """The std class the function at rva `thrower` constructs and throws, or None. vtables: rva -> class name."""
    m = _THROWER_BODY.match(image.data, thrower)
    if not m:
        return None
    c = _CTOR_BODY.match(image.data, image.call_target(m.start(1)))
    if not c:
        return None
    return vtables.get(image.va_to_rva(c.start(1)))


def match(image, rva, size, starts, throwers, vtables):
    """(thrower rva, message) if the db function at rva (of db size `size`) is a throw stub, else None.
    starts: all db function starts; throwers: rva -> decorated names of its library-matches row."""
    data = image.data
    if size != STUB_SIZE or data[rva] != 0x68 or data[rva + 5] != 0xE8:
        return None
    if data[rva + STUB_SIZE] != 0xCC and rva + STUB_SIZE not in starts:
        return None
    message = image.string(image.va_to_rva(rva + 1))
    if message not in MESSAGES:
        return None
    kind = MESSAGES[message][0]
    target = image.call_target(rva + 6)
    if THROWER[kind] not in throwers.get(target, ()):
        return None
    if thrown_class(image, target, vtables) != "std::" + kind:
        return None
    return target, message


def stub_rows(image, funcs, lines, vtables, excluded=()):
    """New library-matches rows for the throw stubs among funcs that no row of `lines` covers. funcs: tsdb.functions()
    rows; lines: library-matches rows."""
    covered = {int(m["rva"], 16) for m in lines}
    throwers = {int(m["rva"], 16): m["names"] for m in lines if m.get("kind") != "inside"}
    sizes = {int(f["rva"], 16): f["size"] for f in funcs}
    out = []
    for rva in sorted(sizes):
        if rva in covered or rva in excluded:
            continue
        hit = match(image, rva, sizes[rva], sizes, throwers, vtables)
        if hit:
            target, message = hit
            out.append({"rva": hex(rva), "names": [MESSAGES[message][1]], "lib": ["libcpmt.lib"],
                        "objects": [METHOD], "size": STUB_SIZE, "method": METHOD,
                        "calls": [{"off": "0x5", "target": hex(target), "symbols": [THROWER[MESSAGES[message][0]]]}],
                        "note": f'push "{message}"; call std::_X{MESSAGES[message][0]}: verified by string and by the '
                                "vtable the thrower's exception constructor stores (tools/stlthrowstubs.py)"})
    return out


def claimed_rvas(db=tsdb.ROOT / "db"):
    """RVAs that already have an owner: a db/status entry or a db/crt-equivalents.jsonl row."""
    files = [db / "crt-equivalents.jsonl", *sorted((db / "status").glob("*.jsonl"))]
    return {int(json.loads(line)["rva"], 16) for f in files if f.is_file()
            for line in f.read_text(encoding="utf-8-sig").splitlines() if line.strip()}


def load_image():
    import pefile
    pe = pefile.PE(str(tsdb.unpacked_exe()), fast_load=True)
    rdata = [(s.VirtualAddress, s.VirtualAddress + s.Misc_VirtualSize) for s in pe.sections
             if not s.Characteristics & (0x20000000 | 0x80000000)]  # neither executable nor writable
    return Image(pe.get_memory_mapped_image(), pe.OPTIONAL_HEADER.ImageBase, rdata)


def vtable_classes():
    out = {}
    for c in tsdb.jsonl("classes.jsonl"):
        for v in c.get("vftables", ()):
            rva = int(v["rva"], 16)
            out[rva] = c["name"] if out.get(rva, c["name"]) == c["name"] else None  # two classes: proves neither
    return out


def main():
    path = tsdb.ROOT / "db/library-matches.jsonl"
    text = path.read_text().splitlines()
    lines = [json.loads(line) for line in text]
    from libmatch import load_exclusions
    new = stub_rows(load_image(), tsdb.functions(), lines, vtable_classes(), set(load_exclusions()) | claimed_rvas())
    for row in new:
        print(row["rva"], row["names"][0], "->", row["calls"][0]["target"])
    print(f"{len(new)} new throw stub(s)")
    if "--write" in sys.argv[1:] and new:
        # Existing lines are kept byte for byte.
        merged = [(int(m["rva"], 16), line) for m, line in zip(lines, text)]
        merged += [(int(m["rva"], 16), json.dumps(m)) for m in new]
        merged.sort(key=lambda p: p[0])
        with open(path, "w", newline="\n") as out:
            out.writelines(line + "\n" for _, line in merged)


if __name__ == "__main__":
    main()
