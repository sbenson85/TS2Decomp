#!/usr/bin/env python3
"""The esp-check findings of a TS2_ESPCHECK run, named and grouped.

  tools/py -I tools/espfind.py HOSTLOG --map build-espcheck/Release/ts2host.map [--frames N] [--all]

A TS2_ESPCHECK build (/Od /RTCs, build-espcheck; tools/common.ps1 TS2_ESPCHECK=1) reports each call after which esp
was not where the caller left it (a callee popping another count than our call passed: tools/aritycheck.py's subject)
as one host-log line (src/game/espcheck.cpp): `espcheck: RTC error N (message); stack: ours+0x... image+0x...`. The
message holds a newline, so a report spans two log lines; they are joined here.

Each `ours+0xRVA` frame is named from the linker map of the same build: the map's "Preferred load address" is the exe
base (0x400000), the symbol table (publics and statics, `Rva+Base` column) sorted by address, the nearest symbol at or
below the frame. Names are shown mangled, with a readable `ns::Class::Method` beside them when the mangling is a plain
function or member (`?Name@Class@ns@@...`, `??0Class@@` constructor, `??1Class@@` destructor, `??$Name@...` a
template instance, its arguments left out). `image+0x...` frames are the game's (named from db/names.jsonl when it has
the rva).

Grouped by the first frame that is not a helper: espcheck's own reporter (espcheck.obj), the C runtime's run-time
check (`_RTC_*`, failwithmessage: the RTC objects of the CRT), and the slot-call templates (VirtualCall, RawSlot,
Call, PCall, CallSlot, VirtualSlot, NarrowCall instances), whose frame is the call's own place, not its author's.
One line per group: the count, the function, and its frame (with the frames after it under --all).
"""
import argparse
import bisect
import collections
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

SYMBOL = re.compile(r"^\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+(\S+)\s+([0-9a-fA-F]{8})\s+f\s+(?:i\s+)?(\S+)?", re.M)
HELPER_TEMPLATES = ("VirtualCall", "RawSlot", "Call", "PCall", "CallSlot", "VirtualSlot", "NarrowCall")
RTC_NAMES = re.compile(r"_RTC_|failwithmessage|RTC_CheckEsp|_RTC_Failure")


class MapFile:
    """A linker map's function symbols: rva (address - preferred base) -> (mangled name, object)."""

    def __init__(self, text):
        m = re.search(r"Preferred load address is ([0-9a-fA-F]+)", text)
        self.base = int(m.group(1), 16) if m else 0x400000
        syms = {}
        for s in SYMBOL.finditer(text):
            rva = int(s.group(2), 16) - self.base
            syms.setdefault(rva, (s.group(1), s.group(3) or ""))  # folded bodies: the first name the map lists
        self.rvas = sorted(syms)
        self.syms = syms

    @staticmethod
    def load(path):
        return MapFile(Path(path).read_text(encoding="latin-1"))

    def find(self, rva):
        """(mangled name, object, offset) of the symbol at or below rva, or None."""
        k = bisect.bisect_right(self.rvas, rva) - 1
        if k < 0:
            return None
        at = self.rvas[k]
        name, obj = self.syms[at]
        return name, obj, rva - at


def readable(mangled):
    """`ns::Class::Method` for a plain MSVC-mangled function or member, else None (cheap: no types, no operators but
    constructors and destructors; a template instance's arguments are left out)."""
    m = re.match(r"\?\?\$(\w+)@", mangled)
    if m:
        return m.group(1) + "<...>"
    m = re.match(r"\?\?([01])((?:\w+@)+)@", mangled)
    if m:
        parts = [p for p in m.group(2).split("@") if p]
        cls = "::".join(reversed(parts))
        return f"{cls}::{'~' if m.group(1) == '1' else ''}{parts[0]}"
    m = re.match(r"\?(\w+)@((?:[\w?$]+@)*)@", mangled)
    if not m:
        return None
    scopes = [p for p in m.group(2).split("@") if p]
    scopes = ["`anonymous'" if p.startswith("?A0x") else p for p in scopes]
    if any(p.startswith("?") or p.startswith("$") for p in scopes):
        return None
    return "::".join(list(reversed(scopes)) + [m.group(1)])


def is_helper(name, obj):
    if obj.endswith("espcheck.obj") or RTC_NAMES.search(name):
        return True
    m = re.match(r"\?\?\$(\w+)@", name)
    return bool(m and m.group(1) in HELPER_TEMPLATES)


REPORT = re.compile(r"espcheck: RTC error (\d+) \((.*?)\); stack:((?: (?:ours|image)\+0x[0-9a-fA-F]+)*)", re.S)


def reports(text):
    """[(error number, message, [(where, rva)])] of a host log's espcheck lines (a wrapped report joined)."""
    text = text.replace("\r", "")
    out = []
    for m in REPORT.finditer(text):
        frames = [(f.split("+")[0], int(f.split("+")[1], 16)) for f in m.group(3).split()]
        out.append((int(m.group(1)), " ".join(m.group(2).split()), frames))
    return out


def image_names():
    try:
        with open(ROOT / "db" / "names.jsonl", encoding="utf-8") as f:
            return {int(n["rva"], 16): n["name"] for n in map(json.loads, f) if n.get("rva")}
    except OSError:
        return {}


def frame_text(where, rva, mp, names):
    if where == "image":
        return f"image+0x{rva:x} {names.get(rva, '')}".rstrip()
    hit = mp.find(rva)
    if hit is None:
        return f"ours+0x{rva:x} ?"
    name, obj, off = hit
    r = readable(name)
    return f"ours+0x{rva:x} {name}+0x{off:x}" + (f" ({r})" if r and r != name else "")


def group(reps, mp):
    """{key frame text or '(only helpers)': [report]} by the first frame that is not a helper."""
    groups = collections.OrderedDict()
    for rep in reps:
        key = None
        for where, rva in rep[2]:
            if where != "ours":
                key = ("image", rva)
                break
            hit = mp.find(rva)
            if hit is None:
                key = ("ours?", rva)
                break
            if not is_helper(hit[0], hit[1]):
                key = ("ours", hit[0])
                break
        groups.setdefault(key, []).append(rep)
    return groups


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("log", help="the TS2_ESPCHECK run's ts2host.log")
    ap.add_argument("--map", required=True, help="the linker map of the same build (build-espcheck/Release/ts2host.map)")
    ap.add_argument("--all", action="store_true", help="every frame of each group's first report")
    args = ap.parse_args(argv)
    mp = MapFile.load(args.map)
    names = image_names()
    reps = reports(Path(args.log).read_bytes().decode("utf-8", errors="replace"))
    groups = group(reps, mp)
    for key, rs in sorted(groups.items(), key=lambda kv: -len(kv[1])):
        first = rs[0]
        if key is None:
            title = "(only helper frames)"
        elif key[0] == "ours":
            r = readable(key[1])
            title = key[1] + (f" ({r})" if r and r != key[1] else "")
        elif key[0] == "image":
            title = frame_text("image", key[1], mp, names)
        else:
            title = f"ours+0x{key[1]:x} (no symbol)"
        print(f"{len(rs):>4}  {title}")
        frames = first[2]
        k = 0
        for k, (where, rva) in enumerate(frames):
            hit = mp.find(rva) if where == "ours" else None
            if key is None or where != "ours" or hit is None or not is_helper(hit[0], hit[1]):
                break
        shown = frames[k:] if args.all else frames[k:k + 1]
        for where, rva in shown:
            print(f"        {frame_text(where, rva, mp, names)}")
    print(f"{len(reps)} espcheck report(s) in {len(groups)} group(s)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
