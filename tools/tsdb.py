"""Shared loaders for db/ and paths, for the other tools (import with sys.path tweak, see below).

Status is kept one file per class or group (db/status/<group>.jsonl) so parallel pieces of work
never edit the same file. load_status() merges them and rejects an RVA listed twice.

    sys.path.insert(0, str(Path(__file__).resolve().parent)); import tsdb
"""
import bisect
import ctypes
import ctypes.wintypes
import json
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STATUSES = ("mapped", "reimplemented", "replaced", "trace-verified", "verified")
# Statuses whose code is ours (hooked replacements).
OURS = ("reimplemented", "replaced", "trace-verified", "verified")
# The bands of "no longer needs decompiling" (docs/roadmap.md, Metrics). "dead" is the recorded dead proofs
# (dead_proofs()), which are no status entries: headline_band() never returns it.
HEADLINE_BANDS = ("verified", "absorbed", "replaced", "dead", "trace-verified")
BELOW_NORMAL = 0x4000  # Windows' BELOW_NORMAL_PRIORITY_CLASS
# Convention of the byte figures (status.py, imagefree.py, the dashboard ledger's `metric_version`).
# 1 (or absent): gross sums of record sizes, library and third-party included. 2: EA's own code only, each byte once.
# 3: the same bytes as 2; the strict clean core is retired for the clean & image-free figures (tools/imagefree.py),
# which start at 3. file_clean / dirty_file bytes of 2 and 3 are comparable (3 also counts OriginalAddress and
# GameAddressOpaque as shape findings, which moved about 11 KB from clean to dirty).
# 4: ptrword expanded via tools/ptrword.py to catch std::bit_cast/uintptr_t ptr-to-32-bit-word casts, with
# coordinator-only db/ptrword-waivers.jsonl exempting genuine original-shaped EA 32-bit pointer-in-word interfaces.
# 5: tools/slotcalls.py no longer takes the methods cIGZLua5Thread::Call / PCall for slot calls (three Lua files become
# clean), and tools/imagefree.py locates about 150 KB more of the same verified code (weak externals, name rules, the
# static initialisers' lists). verified bytes are counted as in 4; the clean & image-free, file-clean, blocked and
# unlocated figures step at 5 without any source change.
METRIC_VERSION = 5


def object_dir(build, target, config="Release"):
    """A CMake target's object folder (searched with rglob: Ninja keeps the source's folders under it). A build tree
    stays with the generator it was configured with, so both layouts exist (tools/common.ps1, Invoke-Build)."""
    build = Path(build)
    return (build / "CMakeFiles" if (build / "build.ninja").exists() else build) / f"{target}.dir" / config


def main_root():
    """The main checkout (which holds local/ and .venv/), also when running in a git worktree."""
    try:
        common = subprocess.run(["git", "-C", str(ROOT), "rev-parse", "--path-format=absolute", "--git-common-dir"],
                                capture_output=True, text=True, check=True).stdout.strip()
        return Path(common).parent
    except (OSError, subprocess.CalledProcessError):
        return ROOT


def in_worktree():
    """True in a lane's git worktree (common.ps1's $isWorktree)."""
    return ROOT != main_root()


def lane_priority_flag():
    """Creation flag for a compiler or runner started here: below normal in a worktree, the parent's class on main."""
    return BELOW_NORMAL if in_worktree() else 0


def lower_lane_priority():
    """This process, and so its children, at below normal in a worktree (common.ps1's Set-LanePriority)."""
    if in_worktree():
        kernel32 = ctypes.windll.kernel32
        kernel32.SetPriorityClass.argtypes = (ctypes.wintypes.HANDLE, ctypes.wintypes.DWORD)
        kernel32.SetPriorityClass(ctypes.wintypes.HANDLE(-1), BELOW_NORMAL)  # -1: the current process


def unpacked_exe():
    return main_root() / "local/original/Sims2EP9.exe.unpacked.exe"


_images = {}  # path -> the parsed image


def open_image():
    """The unpacked image as a pefile.PE (fast_load: parse the directories you need), parsed once per process.
    Shared: don't modify the image (parsing data directories is fine)."""
    path = str(unpacked_exe())
    if path not in _images:
        import pefile
        _images[path] = pefile.PE(path, fast_load=True)
    return _images[path]


def load_method_facts(db=None):
    """(file name, record) for every line of db/methods/*.jsonl (the hand-kept vtable slot facts), files in name
    order. db defaults to this checkout's."""
    out = []
    for p in sorted((Path(db or ROOT / "db") / "methods").glob("*.jsonl")):
        with open(p, encoding="utf-8") as lines:
            out += [(p.name, json.loads(l)) for l in lines if l.strip()]
    return out


def jsonl(name):
    return [json.loads(l) for l in open(ROOT / "db" / name, encoding="utf-8") if l.strip()]


def functions():
    """db/functions.jsonl plus the static initialisers Ghidra didn't find (db/static-initializers.jsonl,
    tools/initializers.py) and the functions it missed or cut short (db/missed-functions.jsonl,
    tools/missedfuncs.py), in the same shape, so tools see all the code."""
    funcs = jsonl("functions.jsonl")
    known = {f["rva"] for f in funcs}
    path = ROOT / "db/static-initializers.jsonl"
    if path.exists():
        for e in jsonl("static-initializers.jsonl"):
            if e["rva"] not in known:
                funcs.append({"rva": e["rva"], "size": e["size"], "name": f"static_init_{e['rva'][2:]}",
                              "namespace": "Global", "source": "initializers", "cc": "unknown", "thunk": False,
                              "callees": e["callees"]})
    # Functions Ghidra missed and records it cut short (db/missed-functions.jsonl, tools/missedfuncs.py).
    path = ROOT / "db/missed-functions.jsonl"
    if path.exists():
        by_rva = {f["rva"]: f for f in funcs}
        for e in jsonl("missed-functions.jsonl"):
            if e["kind"] == "resized" and e["rva"] in by_rva:
                f = by_rva[e["rva"]]
                f["size"] = e["size"]
                f["callees"] = sorted(set(f.get("callees", [])) | set(e["callees"]))
            elif e["kind"] == "missed" and e["rva"] not in by_rva:
                f = {"rva": e["rva"], "size": e["size"], "name": f"FUN_a0{int(e['rva'], 16):06x}", "namespace": "Global",
                     "source": "missedfuncs", "cc": "unknown", "thunk": False, "callees": e["callees"]}
                funcs.append(f)
                by_rva[e["rva"]] = f
    # Indirect calls seen in the DynamoRIO traces (db/indirect-calls.jsonl, tools/drfacts.py --write-edges): a row
    # with any gets "indirect_callees" {target rva: calls}. Evidence of what the traced sessions ran, not the full set:
    # a function without the key has no traced indirect call, which is "unknown", not "none".
    per = indirect_callees()
    if per:
        for f in funcs:
            got = per.get(f["rva"])
            if got:
                f["indirect_callees"] = dict(got)
    return funcs


def missed_call_edges(funcs, missed):
    """{caller rva: {missed rva}} (ints) for the direct calls db/missed-functions.jsonl knows and no caller's record
    lists. Ghidra has no function at a missed start, so the callers' `callees` leave it out; the missed row has the call
    sites instead (`callers`), and each belongs to the record whose range holds it. funcs: {rva int: record}, missed: the
    file's rows. A site past its record's end (a record Ghidra cut short) is left out: its function is not certain."""
    starts = sorted(funcs)
    out = {}
    for e in missed:
        if e.get("kind") != "missed":
            continue
        target = int(e["rva"], 16)
        for site in e.get("callers", ()):
            at = int(site, 16)
            i = bisect.bisect_right(starts, at) - 1
            if i < 0:
                continue
            fn = starts[i]
            if at < fn + funcs[fn].get("size", 0) and fn != target and e["rva"] not in funcs[fn].get("callees", ()):
                out.setdefault(fn, set()).add(target)
    return out


INDIRECT_CALLS = "indirect-calls.jsonl"


def indirect_calls():
    """The rows of db/indirect-calls.jsonl (one per traced indirect call site; drfacts.py's docstring has the fields),
    [] when the file is absent. Shared: don't change them."""
    path = ROOT / "db" / INDIRECT_CALLS
    if not path.exists():
        return []
    return _once("indirect", lambda: jsonl(INDIRECT_CALLS), INDIRECT_CALLS)


def indirect_callees():
    """function rva -> {target rva: calls}, summed over its traced indirect call sites (image targets only)."""
    def build():
        out = {}
        for r in indirect_calls():
            fn = r.get("function")
            if not fn:
                continue
            d = out.setdefault(fn, {})
            for t, n in r["targets"].items():
                d[t] = d.get(t, 0) + n
        return out
    if not (ROOT / "db" / INDIRECT_CALLS).exists():
        return {}
    return _once("indirect_callees", build, INDIRECT_CALLS)


def indirect_sites(fn_rva):
    """The db/indirect-calls.jsonl rows of one function (rva as "0x..."), by site."""
    def build():
        out = {}
        for r in indirect_calls():
            out.setdefault(r.get("function"), []).append(r)
        return out
    if not (ROOT / "db" / INDIRECT_CALLS).exists():
        return []
    return _once("indirect_by_fn", build, INDIRECT_CALLS).get(fn_rva, [])


DEAD_PROOFS = "dead.jsonl"


def dead_proofs():
    """The recorded dead proofs (db/dead.jsonl, generated by tools/callers.py --write-dead: {"rva", "trap", "check",
    "hooks"}, docs/verification.md "Recorded dead"); [] while the file is missing or empty."""
    return jsonl(DEAD_PROOFS) if (ROOT / "db" / DEAD_PROOFS).exists() else []


def status_entries():
    """(file, entry) for every line of db/status/*.jsonl."""
    out = []
    for p in sorted((ROOT / "db/status").glob("*.jsonl")):
        with open(p, encoding="utf-8") as lines:
            out += [(p.name, json.loads(l)) for l in lines if l.strip()]
    return out


def headline_band(entry):
    """The status entry's band of "no longer needs decompiling", None when it has none (bare reimplemented, mapped)."""
    if entry["status"] in ("verified", "replaced", "trace-verified"):
        return entry["status"]
    return "absorbed" if "absorbed_by" in entry else None


def load_status():
    """rva -> status entry, merged across db/status/*.jsonl."""
    merged = {}
    for f, e in status_entries():
        if e["rva"] in merged:
            raise SystemExit(f"db/status: {e['rva']} listed twice ({merged[e['rva']]['_file']} and {f})")
        merged[e["rva"]] = dict(e, _file=f)
    return merged


def covered_bytes(funcs, rvas):
    """The bytes the records cover, each byte once: a record the db still fuses with the body after it (a vtordisp
    thunk whose body has its own entry through db/missed-functions.jsonl) overlaps that body. RVAs without a record
    in funcs are ignored."""
    total, end = 0, 0
    for start, stop in sorted((int(r, 16), int(r, 16) + funcs[r]["size"]) for r in rvas if r in funcs):
        total += max(0, stop - max(start, end))
        end = max(end, stop)
    return total


def third_party_entries(library):
    """The third-party rows of db/subsystems.jsonl that aren't already library."""
    if not (ROOT / "db/subsystems.jsonl").exists():
        return set()
    return {e["rva"] for e in jsonl("subsystems.jsonl") if e["subsystem"] == "third-party"} - library


def ea_own_rvas(funcs, library, third_party):
    """The RVAs of `funcs` that are EA's own code: neither library nor third-party."""
    return set(funcs) - set(library) - set(third_party)


def ea_covered_bytes(funcs, own, rvas):
    """covered_bytes of the EA-owned (`own`, from ea_own_rvas) part of `rvas`: the one byte convention of the
    headline metrics."""
    return covered_bytes(funcs, set(rvas) & own)


def nested_ea_bytes(funcs, own, *levels):
    """EA-only unique bytes of nested RVA sets, smallest first (e.g. core, clean-file, verified): the first set's bytes,
    then for each next set what its union adds. The results sum to ea_covered_bytes of the last set, exactly, even
    where records overlap across sets."""
    out, seen, before = [], set(), 0
    for level in levels:
        seen |= set(level)
        total = ea_covered_bytes(funcs, own, seen)
        out.append(total - before)
        before = total
    return out


def class_outer(name):
    """A class name's own (unqualified, untemplated) part: `nGZSceneGraph::cViewer_LEGACY` -> `cViewer_LEGACY`,
    a mangled template `.?AV?$cBoundedNodeT@VcIFoo@ns@@...` -> `cBoundedNodeT`."""
    if name.startswith(".?A"):
        return name[6:].split("@")[0] if name.startswith(".?AV?$") or name.startswith(".?AU?$") else name[4:].split("@")[0]
    return name.split("<")[0].split("::")[-1]


def resolve_class(query, names):
    """(name, candidates): the class `query` names among `names` (classes.jsonl names): the exact name, else the one
    class whose qualified name ends in `::query` or whose template's outer name is `query`. With no single match, name
    is None and candidates lists the near matches (several of the above, else names containing `query`)."""
    if query in names:
        return query, []
    hits = [n for n in names if n.endswith("::" + query) or class_outer(n) == query]
    if len(hits) == 1:
        return hits[0], []
    return None, hits or [n for n in names if query.lower() in n.lower()]


def pretty_class(name):
    """A readable form of a mangled template class name: `.?AV?$cBoundedNodeT@VcIFoo@ns@@VcFooImpl@2@@ns@@` ->
    `cBoundedNodeT<cIFoo,cFooImpl>` (the outer name and its class arguments; other names unchanged)."""
    if not name.startswith(".?AV?$") and not name.startswith(".?AU?$"):
        return name
    import re
    body = name[6:]
    outer, rest = body.split("@", 1)
    args = re.findall(r"(?:^|@)[VU]([A-Za-z_]\w*)@", rest)
    return f"{outer}<{','.join(args)}>"


def lookalike(match):
    """A library-matches row that is game code of the same shape, not library code: family_likely (the relocation
    targets are game code) with every name a Concurrency Runtime member, e.g. COM director destructors matching
    ThreadInternalContext::~ThreadInternalContext. The game doesn't use ConcRT (coordinator, 2026-10-19, lane HW's
    review): these stay game functions, named and verified as such."""
    # Lane IF's review (2026-10-19): any row whose names are all ConcRT (members, ConcRT template arguments, the C-named
    # _concrt* helpers), and any family_likely row with a ConcRT name at all.
    # Only rows whose relocations reach code no library match confirms (family flags or "calls"): genuine ConcRT
    # library code (std::mutex internals) calls its own library bodies and stays library.
    concrt = ["Concurrency@" in n or n.lstrip("_").startswith("concrt") for n in match["names"]]
    foreign = bool(match.get("family") or match.get("family_likely") or match.get("calls"))
    return (all(concrt) and foreign) or (bool(match.get("family_likely")) and any(concrt))


_shared = {}  # what -> (the identity of the files it came from, the rows)


def _once(what, load, *names):
    """load() once per process while the files db/<names> stay as they are, for tools that read them several times."""
    key = []
    for name in names:
        path = ROOT / "db" / name
        s = path.stat() if path.exists() else None
        key.append((str(path), s and s.st_size, s and s.st_mtime_ns))
    if what not in _shared or _shared[what][0] != key:
        _shared[what] = (key, load())
    return _shared[what][1]


def shared_functions():
    """functions(), for readers: the rows are shared, so don't change them."""
    return _once("functions", functions, "functions.jsonl", "static-initializers.jsonl", "missed-functions.jsonl")


def library_matches():
    """The rows of db/library-matches.jsonl, shared likewise."""
    return _once("library", lambda: jsonl("library-matches.jsonl"), "library-matches.jsonl")


def library_rvas():
    """Functions provided by our toolchain, never reimplemented: byte-matched library code
    (library-matches.jsonl, names from library/FID) plus CRT functions identified by structure or
    behaviour where EA's CRT version differs from ours (crt-equivalents.jsonl)."""
    rvas = {m["rva"] for m in library_matches() if not lookalike(m)}
    rvas |= {n["rva"] for n in jsonl("names.jsonl") if n["source"] in ("library", "ghidra-fid")}
    rvas |= {e["rva"] for e in jsonl("crt-equivalents.jsonl")}
    return rvas


def third_party_rvas():
    """Library matches from third-party libraries (libjpeg, libpng, zlib, Lua, OpenSSL, D3DX...: `lib` not a toolchain
    .lib or an stlprobe object). Not our toolchain's: the standalone build links the tools/thirdparty.ps1 rebuilds of
    the same versions, so until then a replacement may call them through OriginalFunction."""
    def third(m):
        lib = (m.get("lib") or ["?"])[0]
        return not (lib.endswith(".lib") or lib.startswith("probe"))
    return {m["rva"] for m in library_matches() if third(m) and not lookalike(m)}


def thunk_targets(funcs):
    """rva -> target rva for jump stubs (`jmp rel32` at the start of a function marked thunk)."""
    pe = open_image()
    out = {}
    for rva, f in funcs.items():
        if not f["thunk"]:
            continue
        code = pe.get_data(int(rva, 16), 5)
        if code[0] == 0xE9:
            out[rva] = hex((int(rva, 16) + 5 + int.from_bytes(code[1:5], "little", signed=True)) & 0xFFFFFFFF)
    return out


def parse_adjustor_thunk(rva_int, code):
    """Return target RVA int if `code` is an MSVC x86 this-adjustor / vtordisp thunk, else None.
    Matches optional `sub ecx, [ecx+disp8/disp32]`, optional `sub/add ecx, imm8/imm32`, then `jmp rel32`/`rel8`."""
    i, n, adjusted = 0, len(code), False
    if i + 3 <= n and code[i] == 0x2B and code[i + 1] == 0x49:  # sub ecx, [ecx + disp8]
        i += 3
        adjusted = True
    elif i + 6 <= n and code[i] == 0x2B and code[i + 1] == 0x89:  # sub ecx, [ecx + disp32]
        i += 6
        adjusted = True
    if i + 3 <= n and code[i] == 0x83 and code[i + 1] in (0xE9, 0xC1):  # sub/add ecx, imm8
        i += 3
        adjusted = True
    elif i + 6 <= n and code[i] == 0x81 and code[i + 1] in (0xE9, 0xC1):  # sub/add ecx, imm32
        i += 6
        adjusted = True
    if not adjusted:
        return None
    if i + 5 <= n and code[i] == 0xE9:
        return (rva_int + i + 5 + int.from_bytes(code[i + 1 : i + 5], "little", signed=True)) & 0xFFFFFFFF
    if i + 2 <= n and code[i] == 0xEB:
        return (rva_int + i + 2 + int.from_bytes(code[i + 1 : i + 2], "little", signed=True)) & 0xFFFFFFFF
    return None


# The longest thunk parse_adjustor_thunk accepts: sub ecx,[ecx+disp32] (6) + sub ecx,imm32 (6) + jmp rel32 (5).
ADJUSTOR_PREFIX = 17


def adjustor_thunk_targets(funcs, read=None):
    """rva -> target rva for MSVC this-adjustor and vtordisp thunks (`sub ecx, ...; jmp body`).
    Only a bounded prefix of each record is parsed (ADJUSTOR_PREFIX bytes, within the record and short of the next
    known function start), so a thunk in a larger record (fused with the body after it, or padded) is still seen.
    The code after the leading `jmp` is unreachable from the record's start. read(rva, n) -> bytes defaults to the
    unpacked image."""
    if read is None:
        read = open_image().get_data
    starts = sorted(int(rva, 16) for rva in funcs)
    out = {}
    for rva, f in funcs.items():
        rva_int = int(rva, 16)
        n = min(f.get("size", 0), ADJUSTOR_PREFIX)
        after = bisect.bisect_right(starts, rva_int)
        if after < len(starts):
            n = min(n, starts[after] - rva_int)
        if n < 5:
            continue
        tgt = parse_adjustor_thunk(rva_int, read(rva_int, n))
        if tgt is not None:
            t_hex = hex(tgt)
            if t_hex in funcs:
                out[rva] = t_hex
    return out


def find_import_thunks(funcs, read, import_slots, image_base):
    """The functions that are `jmp dword ptr [slot]` (FF 25 imm32, 6 bytes) through an import address table slot.
    read(rva, n) -> bytes; import_slots: the RVAs of the import table's slots."""
    out = set()
    for rva, f in funcs.items():
        if f.get("size") != 6:
            continue
        code = read(int(rva, 16), 6)
        if code[:2] == b"\xff\x25" and int.from_bytes(code[2:6], "little") - image_base in import_slots:
            out.add(rva)
    return out


def import_thunks(funcs):
    """Import thunks in the image (find_import_thunks over its import directory): the DLL calls our exe makes the same
    way, so the metrics count them as done by rule, like library code."""
    import pefile
    pe = open_image()
    pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IMPORT"]])
    base = pe.OPTIONAL_HEADER.ImageBase
    slots = {i.address - base for d in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []) for i in d.imports}
    return find_import_thunks(funcs, pe.get_data, slots, base)


def resolve_done(done, funcs, targets=None):
    """`done` plus jump stubs whose final target is in it (calling a stub is calling its target), plus
    leaf functions under 5 bytes (`ret 4`, `xor eax, eax; ret`, field getters): they can never be
    hooked, and a replacement reproduces their effect inline instead of calling them. targets (rva -> jump
    target) defaults to the image's (thunk_targets)."""
    targets = thunk_targets(funcs) if targets is None else targets
    out = set(done) | {rva for rva, f in funcs.items() if f["size"] < 5 and not f["callees"] and not f["thunk"]}
    for rva in targets:
        seen, t = set(), rva
        while t in targets and t not in seen:
            seen.add(t)
            t = targets[t]
        if t in done:
            out.add(rva)
    return out
