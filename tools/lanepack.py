"""The start-of-lane pack for a set of original functions: what each calls and where our side already has it.

For each target RVA: its size, name and status, then one line per callee (through thunks and tail calls) saying what
it is: ours (status, our declaration's file:line, its test file), library (never hooked or reimplemented: use our
toolchain's), or not ours yet (size, db name). Small callees that are not ours are expanded one level (--depth), so
a helper the scope missed shows up with its own callees. Ends with the undone callees by size (what the lane must
either take or call through OriginalFunction), apart from them the implementations only a traced virtual call reached
(not direct callees: nothing to take first), and the lines in src/ that still call a target as an original (the
callers to switch). Functions Ghidra missed (db/missed-functions.jsonl) count as callees of the records their call sites
lie in.

Usage: tools/py -I tools/lanepack.py 0x3ae3d0 0x3af6c0 0x3ae6d0        # targets
       tools/py -I tools/lanepack.py --group cLotSkirt --todo         # a status group's entries that are not ours yet
       tools/py -I tools/lanepack.py --class cLotSkirtOverlayGeometry  # a class's vtable functions (db/classes.jsonl)
  --depth N    expand callees that are not ours and at most --small bytes, N levels (default 3)
  --small B    the size up to which a callee is expanded (default 400)
  --max-callees N  cap transitive small-callee expansion, facts lines, and decomp/disasm materialization (default 40)
  --fakes      per callee that is ours, up to two tests/ files naming it (where a stand-in or fake may exist)
  --no-slots   skip the calls through vtable slots (asked of the shared Ghidra program; at most 40 targets)
  --dossier N  write to local/dossiers/N/ instead of printing: pack.txt, class.txt (with --class), decomp/<rva>.c for
               every target that is not ours and every small callee that is not ours, and a README.txt index. The
               coordinator runs it when writing the brief, so the lane starts by reading a folder

Facts only (db/ and our source index); it replaces the first round of callers.py / whereis.py / grep calls, not
reading the disassembly. Callee lists come from db/functions.jsonl (direct calls). Calls through vtable
slots come from the shared Ghidra program's pseudo-code: `slot` lines name the receiver, slot and method where the
receiver is typed (search the method with symfind); the `slot?` line counts the calls whose receiver is still untyped,
which need the disassembly. A receiver's type there is a working fact (ours or a lane's), not a checked one.
A `facts` line per target that is not ours says what the image settles before any reading: the stack bytes its rets
pop, whether it reads ecx before writing it, what it leaves in eax, its EH frame (states, what it catches, noexcept).
Library helpers print their C++ name with allocators dropped and the probes' Blob<N> as {N plain bytes}; a node
container's helper also says what it frees per node.
`iid` lines: an interface id the pseudo-code passes (QueryInterface, a class factory, a service lookup) and the
interface the image's QueryInterfaces answer for it (db/interface-ids.jsonl, tools/iidmap.py), with the out-pointer
local it fills when the call names one: the type of that local, and so the receiver of its slot calls.
`callers` lines (targets that are not ours yet) say what typed callers pass per argument position, ecx first when the
call passes it, and what they do with the result: suggestions to check, and to annotate as tentative.
"""
import argparse
import heapq
import json
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import containercheck  # noqa: E402
import stlhints  # noqa: E402
import symfind  # noqa: E402
import tsdb  # noqa: E402

ROOT = tsdb.ROOT
OURS = tsdb.OURS


def _jsonl_optional(name, root=ROOT):
    path = Path(root) / "db" / name
    if not path.exists():
        return []
    if Path(root) == tsdb.ROOT:
        return tsdb.jsonl(name)
    try:
        with open(path, encoding="utf-8") as fh:
            return [json.loads(l) for l in fh if l.strip()]
    except OSError:
        return []


class Db:
    def __init__(self, root=None):
        root = tsdb.ROOT if root is None else Path(root)
        self.root = root
        self._stl_hints = None
        use_tsdb = root == tsdb.ROOT
        self._use_tsdb = use_tsdb
        self._thunks = None
        funcs = tsdb.shared_functions() if use_tsdb else _jsonl_optional("functions.jsonl", root)
        self.functions = {int(e["rva"], 16): e for e in funcs}
        missed = _jsonl_optional("missed-functions.jsonl", root)
        if not use_tsdb:  # tsdb.functions() has merged them already
            for e in missed:
                if e.get("kind") == "missed":
                    self.functions.setdefault(int(e["rva"], 16), dict(e, name=f"FUN_a0{int(e['rva'], 16):06x}"))
        self.missed_callees = tsdb.missed_call_edges(self.functions, missed)
        self.names = {}
        for e in _jsonl_optional("names.jsonl", root):
            self.names.setdefault(int(e["rva"], 16), e)
        self.library = {int(e["rva"], 16): e for e in _jsonl_optional("library-matches.jsonl", root)}
        for e in _jsonl_optional("crt-equivalents.jsonl", root):
            self.library.setdefault(int(e["rva"], 16), {"names": [e.get("name", "")], "lib": ["crt"]})
        self.not_library = {int(e["rva"], 16) for e in _jsonl_optional("library-exclusions.jsonl", root)}
        self.tails = {int(e["rva"], 16): [int(t, 16) for t in e.get("targets", [])]
                      for e in _jsonl_optional("tail-calls.jsonl", root)}
        self.status = {}
        if use_tsdb:
            for rva, e in tsdb.load_status().items():
                row = dict(e)
                row["group"] = Path(e["_file"]).stem
                self.status[int(rva, 16)] = row
        else:
            for f in sorted((root / "db/status").glob("*.jsonl")):
                with open(f, encoding="utf-8") as fh:
                    for l in fh:
                        if l.strip():
                            e = json.loads(l)
                            e["group"] = f.stem
                            self.status[int(e["rva"], 16)] = e
        self.classes = _jsonl_optional("classes.jsonl", root)
        self.indirect = {}  # function rva -> its traced indirect call sites (db/indirect-calls.jsonl)
        indirect_rows = tsdb.indirect_calls() if use_tsdb else _jsonl_optional("indirect-calls.jsonl", root)
        for e in indirect_rows:
            if e.get("function"):
                self.indirect.setdefault(int(e["function"], 16), []).append(e)
        self.annotated = {}
        for e in _jsonl_optional("annotations.jsonl", root):
            if e.get("kind") == "name" and e.get("rva"):
                self.annotated[int(e["rva"], 16)] = e["name"] + (" (tentative)" if e.get("tentative") else "")

    def size(self, rva):
        return self.functions.get(rva, {}).get("size", 0)

    def name(self, rva):
        s = self.status.get(rva)
        if s:
            return s["name"].split(" (")[0]
        if rva in self.annotated:
            return self.annotated[rva]
        n = self.names.get(rva)
        if n:
            return n["name"]
        return self.functions.get(rva, {}).get("name", "?")

    def is_library(self, rva):
        if rva in self.not_library:
            return False
        n = self.names.get(rva)
        return rva in self.library or bool(n and n.get("source") == "library")

    def kind(self, rva):
        """'ours' | 'mapped' | 'library' | 'open' | 'unknown' (not a function start in db/functions.jsonl)."""
        s = self.status.get(rva)
        if s and s["status"] in OURS:
            return "ours"
        if self.is_library(rva):
            return "library"
        if s:
            return "mapped"
        return "open" if rva in self.functions else "unknown"

    @property
    def thunks(self):
        """{rva: target rva} from image jump stubs and adjustor/vtordisp thunks (lazy; empty without image)."""
        if self._thunks is None:
            loaded = {}
            if self._use_tsdb:
                try:
                    fdict = {f["rva"]: f for f in self.functions.values()}
                    for src in (tsdb.thunk_targets(fdict), tsdb.adjustor_thunk_targets(fdict)):
                        for r, tgt in src.items():
                            loaded[int(r, 16)] = int(tgt, 16)
                except (FileNotFoundError, OSError):
                    pass
                except Exception as ex:  # noqa: BLE001 - surface unexpected thunk-loader failures
                    print(f"lanepack: warning: failed to load image thunks ({type(ex).__name__}: {ex})",
                          file=sys.stderr)
            self._thunks = loaded
        return self._thunks

    @thunks.setter
    def thunks(self, value):
        self._thunks = dict(value) if value is not None else None

    def resolve(self, rva):
        """Through jump stubs, adjustor/vtordisp thunks, or a single tail-call-only stub: (final rva, [hops])."""
        hops = []
        seen = set()
        thunks = self.thunks
        while len(hops) < 5:
            f = self.functions.get(rva)
            if not f or self.kind(rva) in ("ours", "library"):
                break
            nxt = thunks.get(rva)
            if nxt is None:
                callees = [c for c in f.get("callees", []) if "!" not in c]
                tails = self.tails.get(rva, [])
                if f.get("thunk") and len(callees) == 1:
                    nxt = int(callees[0], 16)
                elif f.get("thunk") and not callees and len(tails) == 1:
                    nxt = tails[0]
                elif f.get("size", 99) <= 8 and len(tails) == 1 and not callees:
                    nxt = tails[0]
            if nxt is None or nxt == rva or nxt in seen:
                break
            seen.add(rva)
            hops.append(rva)
            rva = nxt
        return rva, hops

    def callees(self, rva):
        f = self.functions.get(rva, {})
        out = [int(c, 16) for c in f.get("callees", []) if "!" not in c]
        out += self.tails.get(rva, [])
        out += self.missed_callees.get(rva, ())
        return sorted(set(out))

    def stl_hint(self, rva):
        if self._stl_hints is None:
            self._stl_hints = stlhints.StlHints(self.root)
        return self._stl_hints.hint(rva)


def our_decl(index, db, rva):
    """'path:line  signature' of our declaration for an RVA that is ours, or the status entry's src."""
    e = db.status.get(rva)
    head = e["name"].split(" (")[0].split(" ")[0] if e else ""
    if "::" in head or head:
        for path, d in symfind.find_qualified(index, head)[:1]:
            return f"{path}:{d['line']}"
    return (e or {}).get("src", "") or ""


def test_files(index, rva, limit=2):
    seen = []
    for path, decls in index.items():
        if path.startswith("tests/") and any(rva in t[6] for t in decls):
            seen.append(path)
    return seen[:limit]


def line_for(db, index, rva, fakes=False):
    final, hops = db.resolve(rva)
    via = "".join(f"{h:#x} -> " for h in hops)
    k = db.kind(final)
    name = db.name(final)[:70]
    if k == "ours":
        e = db.status[final]
        s = f"ours     {via}{final:#x}  {name}  [{e['status']}, {e['group']}]  {our_decl(index, db, final)}"
        if e.get("test"):
            s += f"  test {e['test']}"
        if fakes:
            t = [p for p in test_files(index, final, 3) if p != e.get("test")][:2]
            if t:
                s += "  also in " + ", ".join(t)
        return k, final, s
    if k == "library":
        lib = db.library.get(final, {})
        full = db.name(final)
        cxx = full and not full.startswith(("FUN_", "?")) and any(c in full for c in ("::", "<", "`", "operator"))
        what = readable(full) if cxx else ", ".join(lib.get("names", [])[:1]) or name
        note = ""
        for cand in lib.get("names", [])[:1] + [full]:
            note = note or containercheck.erase_note(cand)
        note = f"  [{note}]" if note else ""
        return k, final, f"library  {via}{final:#x}  {what[:110]}  ({', '.join(lib.get('lib', [])[:1]) or 'library'}){note}"
    if k == "mapped":
        e = db.status[final]
        hint = db.stl_hint(final)
        htag = f"  [STL-likely: {hint}]" if hint else ""
        return k, final, f"mapped   {via}{final:#x}  {db.size(final)} B  {name}  [{e['group']}]{htag}"
    if k == "unknown":
        return k, final, f"unknown  {via}{final:#x}  (no function starts here in db/functions.jsonl: a data address or a mid-body target)"
    hint = db.stl_hint(final)
    htag = f"  [STL-likely: {hint}]" if hint else ""
    return k, final, f"OPEN     {via}{final:#x}  {db.size(final)} B  {name}{htag}"


def readable(name):
    """A library helper's name as a lane reads it: allocator arguments dropped, the probes' Blob<N> as N plain bytes."""
    prev = None
    while prev != name:
        prev = name
        name = re.sub(r",\s*std::allocator<(?:[^<>]|<(?:[^<>]|<[^<>]*>)*>)*>\s*", "", name)
    name = re.sub(r"\bBlob\d*<(\d+)>", lambda m: f"{{{m.group(1)} plain bytes}}", name)
    name = re.sub(r"\s+>", ">", name)
    return name.replace("std::basic_string<char,std::char_traits<char>>", "std::string")


_FACTS = {}


def facts(rva):
    """One line of what the image says about a function that is not ours yet: stack bytes popped, whether it takes
    ecx, what it leaves in eax, its EH frame. Returns '(facts not read: ...)' when the image cannot be read
    (cached after the first initialization failure)."""
    if "error" in _FACTS:
        return _FACTS["error"]
    try:
        if not _FACTS:
            import arity
            import ehinfo
            img = arity.original_image()
            _FACTS.update(img=img, arity=arity, ehinfo=ehinfo, eax=arity.original_eax(img))
        img, arity = _FACTS["img"], _FACTS["arity"]
        parts = []
        rets = sorted(r for r in img.rets(rva) if r is not None) if img.rets(rva) else []
        if rets:
            parts.append("pops " + " / ".join(f"{r} B" + (f" ({r // 4} stack words)" if r else "") for r in rets)
                         + ("" if img.complete.get(rva) else " (decoding incomplete)"))
        first = arity.ecx_first(img, rva)
        parts.append(f"reads ecx first at {first[1].split(':')[0]} (takes this or a register argument)" if first
                     else "writes ecx before reading it (no this)")
        verdict, detail = _FACTS["eax"](rva)
        parts.append({"strong": "returns a value in eax", "weak": "eax at its rets may be a result (check the callers)",
                      "none": "returns nothing in eax"}.get(verdict, verdict) + (f" [{detail[:90]}]" if detail and verdict == "weak" else ""))
        f = _FACTS["ehinfo"].frame(rva)
        if f and "error" not in f:
            catches = ", ".join(sorted({t[2] for t in f["tries"]}))
            parts.append(f"EH frame: {f['states']} states" + (f", catches {catches}" if catches else ", no try block")
                         + (", noexcept" if f["noexcept"] else ""))
        elif f is None:
            parts.append("no EH frame")
        return "; ".join(parts)
    except Exception as ex:  # a fact sheet never stops the pack
        msg = f"(facts not read: {type(ex).__name__}: {ex})"
        if "img" not in _FACTS:
            _FACTS["error"] = msg
        return msg


def _collect_plan(db, targets, depth, small, max_callees):
    """Deterministically plan which <= small open/mapped direct callees to expand across `targets`.

    Orders candidates by (hop, size, rva) via BFS so multi-hop small helper chains are expanded up to `depth`
    and capped at `max_callees` total expanded callees, matching `walk()`. Traced indirect targets are recorded at
    hop 1 in `min_hop` for ranking (`facts` / materialization) without expanding their callees.
    Returns (to_expand, min_hop, truncated_count)."""
    tset = set(targets)
    resolve = db.resolve if hasattr(db, "resolve") else (lambda r: (r, []))
    min_hop = {}
    heap = []
    queued = set()

    def record_hop(final, hop):
        if final in tset:
            return False
        if db.kind(final) not in ("open", "mapped"):
            return False
        prev = min_hop.get(final)
        if prev is None or hop < prev:
            min_hop[final] = hop
        return True

    def consider(final, hop):
        if not record_hop(final, hop):
            return
        if hop <= depth and db.size(final) <= small and final not in queued:
            queued.add(final)
            heapq.heappush(heap, (hop, db.size(final), final))

    for t in targets:
        if t not in db.functions:
            continue
        for c in db.callees(t):
            final, _ = resolve(c)
            consider(final, 1)
        for s in db.indirect.get(t, []):
            for r_str in s.get("targets", {}):
                final, _ = resolve(int(r_str, 16))
                record_hop(final, 1)

    to_expand = set()
    truncated = 0
    cap = max_callees
    while heap:
        hop, _sz, rva = heapq.heappop(heap)
        if hop > depth:
            continue
        if cap is not None and len(to_expand) >= cap:
            truncated += 1
            continue
        to_expand.add(rva)
        if rva in db.functions:
            for c in db.callees(rva):
                final, _ = resolve(c)
                consider(final, hop + 1)
    return to_expand, min_hop, truncated


def rank_small_callees(db, targets, small_rvas, *, depth=3, small=400, min_hop=None, size_map=None, virtual=()):
    """Order `<= small` open/mapped callee RVAs deterministically by (hop, size, rva), those in `virtual` (reached only
    by a traced virtual call) after every direct callee.

    Shared by `pack()` (for `facts` lines) and `write_pack()` (for decomp/disasm materialization) so both select
    the exact same top-`max_callees` set."""
    if min_hop is None:
        _, min_hop, _ = _collect_plan(db, targets, depth, small, max_callees=None)
    sizes = size_map or {}
    return sorted(small_rvas, key=lambda r: (r in virtual, min_hop.get(r, 99), db.size(r) if r in db.functions else sizes.get(r, 0), r))


def pack(db, index, targets, depth=3, small=400, fakes=False, slots=None, passed=None, sheet=False, max_callees=40):
    out, undone, virtual = [], {}, {}
    tset = set(targets)
    to_expand, min_hop, expansion_truncated = _collect_plan(db, targets, depth, small, max_callees)
    for t in targets:
        e = db.status.get(t)
        st = f"{e['status']}, {e['group']}" if e else "no status entry"
        out.append(f"== {t:#x}  {db.size(t)} B  {db.name(t)}  [{st}]")
        tname = db.name(t)
        if "::" in tname and not tname.startswith(("FUN_", "thunk_")):
            cls_prefix = tname.rsplit("::", 1)[0] + "::"
            cls_rows = [r for r in db.status.values() if (r.get("name") or "").startswith(cls_prefix)]
            if cls_rows:
                n_ver = sum(1 for r in cls_rows if r.get("status") == "verified")
                groups = sorted({r.get("group", "") for r in cls_rows if r.get("group")})
                out.append(f"   class    {cls_prefix[:-2]}: {n_ver}/{len(cls_rows)} verified in {', '.join(groups[:3])}")
        if tname.split("::")[-1].startswith("shared_vf_"):
            out.append("   hint     folded shared_vf_* body: never hook if shared across unrelated classes (check callers.py; single-family exception in docs/verification.md)")
        elif db.is_library(t):
            out.append("   hint     already classified as library/CRT: do not reimplement or hook")
        if t not in db.functions:
            out.append("   (not a function start in db/functions.jsonl)")
            continue
        if sheet and db.kind(t) != "ours":
            f = facts(t)
            if f:
                out.append(f"   facts    {f}")

        def walk(rva, level, seen):
            for c in db.callees(rva):
                k, final, text = line_for(db, index, c, fakes)
                if final in tset:
                    text = f"target   {final:#x}  {db.name(final)[:70]}  (in this pack)"
                    k = "target"
                out.append("   " + "  " * level + text)
                if k in ("OPEN", "open", "mapped"):
                    undone.setdefault(final, set()).add(t)
                    if level < depth and final in to_expand and db.size(final) <= small and final not in seen:
                        seen.add(final)
                        walk(final, level + 1, seen)

        walk(t, 0, {t})
        if not db.callees(t):
            out.append("   (no direct calls)")
        out += traced_lines(db, t, virtual, tset=tset)
        if slots and t in slots:
            out += slot_lines(slots[t])
        if passed and passed.get(t):
            out += passed[t]
    if undone:
        facts_callees = set()
        if sheet:
            small_cands = [r for r in undone if db.size(r) <= small and r in db.functions]
            ranked_small = rank_small_callees(db, targets, small_cands, depth=depth, small=small, min_hop=min_hop)
            facts_callees = set(ranked_small if max_callees is None else ranked_small[:max_callees])
        out.append("== not ours yet (take them, or call through OriginalFunction and list in original_calls), by size")
        for r in sorted(undone, key=lambda r: -db.size(r)):
            users = ", ".join(f"{u:#x}" for u in sorted(undone[r]))
            tags = []
            if db.name(r).split("::")[-1].startswith("shared_vf_"):
                tags.append("[folded: check single-family vs never-hook]")
            hint = db.stl_hint(r)
            if hint:
                tags.append(f"[STL-likely: {hint}]")
            tag = ("  " + "  ".join(tags)) if tags else ""
            out.append(f"   {r:#x}  {db.size(r)} B  {db.name(r)[:60]}  <- {users}{tag}")
            if sheet and r in facts_callees:
                f = facts(r)
                if f:
                    out.append(f"      facts    {f}")
        out.append(f"   total {sum(db.size(r) for r in undone)} B in {len(undone)} functions")
        if expansion_truncated:
            out.append(f"   (transitive expansion capped at max_callees={max_callees}: "
                       f"{expansion_truncated} more <= {small} B callee(s) not expanded; pass --max-callees N to raise)")
    virtual = {r: users for r, users in virtual.items() if r not in undone}
    if virtual:
        out.append(f"{VIRTUAL_HEAD} (seen only through traced virtual calls: implementations a receiver may have, not "
                   "direct callees), by size")
        for r in sorted(virtual, key=lambda r: -db.size(r)):
            users = ", ".join(f"{u:#x}" for u in sorted(virtual[r]))
            out.append(f"   {r:#x}  {db.size(r)} B  {db.name(r)[:60]}  <- vcall in {users}")
    calls = symfind.original_calls(tset)
    lines = [f"   {t:#x}  {w}" for t in targets for w in calls[t]]
    if lines:
        out.append("== src/ lines that call a target as an original (switch them when the target is ours)")
        out += lines
    return out


DIRECT_HEAD = "== not ours yet"
VIRTUAL_HEAD = "== virtual-call targets not ours yet"

NAMED_SLOT = re.compile(r"([A-Za-z_][\w.]*(?:->[A-Za-z_]\w*)*)->vt(?:_(\d+))?->s(\d+)_(\w+)")
RAW_SLOT = re.compile(r"\(\*\*\(code \*\*\)\((.{1,60}?) \+ (0x[0-9a-f]+|\d+)\)\)|\(\*\*\(code \*\*\)(\*?\w[^)]{0,40})\)")
DECL = re.compile(r"^\s+([A-Za-z_][\w:]*) \*+(\w+);$")


_IIDS = None
HEX_CONST = re.compile(r"\b0x[0-9a-f]{6,8}\b")


def interface_ids():
    """{id: db/interface-ids.jsonl row} (tools/iidmap.py)."""
    global _IIDS
    if _IIDS is None:
        _IIDS = {int(r["iid"], 16): r for r in _jsonl_optional("interface-ids.jsonl", ROOT)}
    return _IIDS


def iid_notes(line, table):
    """[(id, interface text, out variable or '')] for the interface ids a pseudo-code line passes."""
    out = []
    for m in HEX_CONST.finditer(line):
        r = table.get(int(m.group(0), 16))
        if not r:
            continue
        what = r.get("interface") or ("one of " + ", ".join(r.get("candidates", [])[:3]) if r.get("candidates") else "")
        if not what:
            continue
        var = re.search(r"&(\w+)\s*\)", line[m.end():])
        if var or r.get("interface"):  # an unsettled id with no out-pointer beside it is as likely a plain constant
            out.append((m.group(0), what, var.group(1) if var else ""))
    return out


def slot_calls(targets, runner=None, iids=None):
    """Per target, the calls through vtable slots as the shared Ghidra program's pseudo-code shows them: named ones
    (receiver expression, its declared type when it is a local, slot, method) and how many are still raw offsets.
    {} when the server cannot be asked (the pack is still complete for direct calls)."""
    import subprocess
    if runner is None:
        def runner(rvas):
            return subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "ghidra.py"), "decompile", *rvas],
                                  capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=300).stdout
    try:
        text = runner([f"{t:#x}" for t in targets])
    except Exception:  # noqa: BLE001 - no server, a timeout: the caller prints a note
        return {}
    out, cur, types = {}, None, {}
    for line in text.splitlines():
        m = re.match(r"// .* at RVA (0x[0-9a-f]+), \d+ bytes", line)
        if m:
            cur, types = out.setdefault(int(m.group(1), 16), {"named": {}, "raw": {}, "iids": {}}), {}
            continue
        if cur is None:
            continue
        d = DECL.match(line)
        if d:
            types[d.group(2)] = d.group(1).replace("__", "::")
        for m in NAMED_SLOT.finditer(line):
            recv = m.group(1)
            kind = types.get(recv)
            key = (recv + (f" ({kind})" if kind else ""), int(m.group(3)), m.group(4), m.group(2))
            cur["named"][key] = cur["named"].get(key, 0) + 1
        for m in RAW_SLOT.finditer(line):
            key = f"{m.group(1).strip()} + {m.group(2)}" if m.group(2) else m.group(3).strip()
            cur["raw"][key] = cur["raw"].get(key, 0) + 1
        for note in iid_notes(line, interface_ids() if iids is None else iids):
            cur["iids"][note] = cur["iids"].get(note, 0) + 1
    return out


def caller_types(targets, runner=None):
    """Per target, what its callers pass and do with the result (tools/ghidra.py argtypes): tentative suggestions for
    the parameter types, from callers whose values are already typed. {} when the server cannot be asked."""
    import subprocess
    if runner is None:
        def runner(rvas):
            return subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "ghidra.py"), "argtypes", *rvas],
                                  capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=600).stdout
    try:
        text = runner([f"{t:#x}" for t in targets])
    except Exception:  # noqa: BLE001
        return {}
    out, cur = {}, None
    for line in text.splitlines():
        m = re.match(r"== (0x[0-9a-f]+) ", line)
        if m:
            cur = out.setdefault(int(m.group(1), 16), [])
        elif cur is not None and re.match(r"   (arg \d+|result used as)", line):
            cur.append("   callers  " + line.strip().replace(" (ecx first when the call passes it)", "") + "  (tentative)")
    return out


def traced_lines(db, t, undone, sites=None, limit=12, tset=None):
    """The target's indirect calls the DynamoRIO traces saw (db/indirect-calls.jsonl; tools/vcallees.py has the full
    view): per site the receiver class, the declaring interface's method and the implementations reached. All
    thunk-resolved open/mapped implementations across every site and target join `undone` (pack keeps these apart from
    the direct callees), even past display truncation (`limit` sites, top 4 targets per site). Evidence from the traced sessions only: a site no trace ran
    is unknown, not "no virtual callee"."""
    if sites is None:
        sites = db.indirect.get(t, [])
    skip = set(tset) if tset is not None else set()
    out = []
    resolve = db.resolve if hasattr(db, "resolve") else (lambda r: (r, []))
    for idx, s in enumerate(sites):
        targets_map = s.get("targets", {})
        if idx >= limit:
            for r_str in targets_map:
                final, _hops = resolve(int(r_str, 16))
                if db.kind(final) in ("open", "mapped") and final not in skip:
                    undone.setdefault(final, set()).add(t)
            continue
        ranked = sorted(targets_map.items(), key=lambda kv: -kv[1])
        impls = []
        for t_idx, (r_str, _n) in enumerate(ranked):
            r = int(r_str, 16)
            final, _hops = resolve(r)
            k = db.kind(final)
            if k in ("open", "mapped") and final not in skip:
                undone.setdefault(final, set()).add(t)
            if t_idx < 4:
                label = f"{r:#x}->{final:#x}" if final != r else f"{final:#x}"
                impls.append(f"{label} {k}")
        rec = s.get("receiver") or "?"
        decl = s.get("declares")
        what = rec + (f" (declared by {decl})" if decl and decl != rec else "")
        slot = f"slot {s['slot']}" if s.get("slot") is not None else s["shape"]
        meth = s.get("method") or "?"
        more = len(ranked) - 4
        tail = (", ..." if more > 0 else "") + (", our classes" if s.get("host") else "")
        out.append(f"   vcall    {s['site']} {slot} on {what}: {meth}{'' if s.get('certain') else ' (receiver uncertain)'}"
                   f" -> {', '.join(impls) or 'no image target'}{tail}")
    if len(sites) > limit:
        out.append(f"   vcall    ... {len(sites) - limit} more traced sites (tools/vcallees.py {t:#x})")
    return out


def slot_lines(calls):
    lines = []
    for (recv, slot, name, face), n in sorted(calls["named"].items(), key=lambda kv: (kv[0][0], kv[0][1])):
        lines.append(f"   slot     {recv}  slot {slot}{' (face +' + face + ')' if face else ''}  {name}" + (f"  x{n}" if n > 1 else ""))
    for (iid, what, var), n in sorted(calls.get("iids", {}).items()):
        lines.append(f"   iid      {iid} asks for {what}" + (f": `{var}` is then that interface's pointer" if var else "")
                     + "  (from the image's QueryInterfaces; annotate the local as tentative once checked)")
    if calls["raw"]:
        raw = ", ".join(f"[{k}]" + (f" x{n}" if n > 1 else "") for k, n in sorted(calls["raw"].items()))
        lines.append(f"   slot?    {sum(calls['raw'].values())} call(s) through an untyped receiver (work these out from the disassembly): {raw}"[:400])
    return lines


def class_targets(db, name):
    out = []
    for c in db.classes:
        if c.get("name", "").split("::")[-1] == name or c.get("name") == name:
            for v in c.get("vftables", []):
                out += [int(r, 16) for r in v.get("entries", []) if r]
    return sorted(set(out))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("rvas", nargs="*")
    ap.add_argument("--group")
    ap.add_argument("--class", dest="cls")
    ap.add_argument("--todo", action="store_true")
    ap.add_argument("--depth", type=int, default=3)
    ap.add_argument("--small", type=int, default=400)
    ap.add_argument("--max-callees", type=int, default=40,
                    help="cap transitive <= --small callee expansion, facts lines, and decomp/disasm materialization (default 40)")
    ap.add_argument("--fakes", action="store_true")
    ap.add_argument("--no-slots", action="store_true", help="skip the vtable-slot calls (they need the Ghidra server)")
    ap.add_argument("--no-facts", action="store_true", help="skip the fact line per target (it reads the image)")
    ap.add_argument("--dossier", metavar="NAME", help="write the pack, the targets' pseudo-code and the class listing "
                    "to local/dossiers/NAME/ instead of printing (the coordinator, before the lane starts)")
    args = ap.parse_args(argv)
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(encoding="utf-8", errors="replace")
    db = Db()
    targets = []
    for r in args.rvas:
        if not re.fullmatch(r"0[xX][0-9a-fA-F]+", r):
            raise SystemExit(f"{r}: not an RVA (0x...)")
        targets.append(int(r, 16))
    if args.group:
        targets += sorted(r for r, e in db.status.items() if e["group"] == args.group)
    if args.cls:
        found = class_targets(db, args.cls)
        if not found:
            raise SystemExit(f"{args.cls}: no vtable functions in db/classes.jsonl (tools/classinfo.py {args.cls}?)")
        targets += found
    if args.todo:
        targets = [t for t in targets if db.kind(t) != "ours"]
    targets = list(dict.fromkeys(targets))
    if not targets:
        raise SystemExit("no targets (RVAs, --group or --class; --todo left none)")
    lines, slots_unavailable = build_pack(db, targets, depth=args.depth, small=args.small, fakes=args.fakes,
                                          no_slots=args.no_slots, no_facts=args.no_facts,
                                          max_callees=args.max_callees)
    if slots_unavailable:
        print("(vtable-slot calls not listed: the Ghidra server did not answer; direct calls only)")
    if args.dossier:
        dossier(db, args.dossier, targets, lines, args.cls, args.small, depth=args.depth, max_callees=args.max_callees)
        return
    for l in lines:
        print(l)


def tool_output(tool, *args, timeout=300):
    r = subprocess.run([sys.executable, "-I", str(ROOT / "tools" / tool), *args], capture_output=True, text=True,
                       encoding="utf-8", errors="replace", timeout=timeout)
    return r.returncode, r.stdout


def parse_not_ours_yet(pack_lines, targets=()):
    """Parse `== not ours yet` lines from `pack_lines` -> [(rva, size, name, detail)], excluding `targets` (and the
    targets of virtual calls, which have their own heading).
    Ignores indented sub-lines such as `facts ...` and summary/truncation notes."""
    target_set = set(targets)
    out, on = [], False
    for line in pack_lines:
        if line.startswith("== "):
            on = line.startswith(DIRECT_HEAD)
            continue
        if not on:
            continue
        if line.lstrip().startswith(("facts ", "total ", "(")):
            continue
        m = re.match(r"\s+(0x[0-9a-fA-F]+)\s+(\d+)\s+B\s+(\S+)(?:\s+(.*))?$", line)
        if not m:
            continue
        rva = int(m.group(1), 16)
        if rva in target_set:
            continue
        out.append((rva, int(m.group(2)), m.group(3), (m.group(4) or "").strip()))
    return out


def bottom_up_summary(open_bases=(), not_ours=(), *, top=8, small=400, materialized=None, plain=False,
                      tiny=()):
    """Return (report_lines, stdout_lines) warning when open ancestor-base slots or unowned callees exist.
    Distinguishes small callees (<= small B, tagged [in decomp/ + disasm/] when materialized else [<=<small> B])
    from larger callees (> small B, which likely belong in a prerequisite lane). Pass plain=True for .txt output."""
    if not open_bases and not not_ours:
        return [], []
    mat = set(materialized) if materialized is not None else set()
    heading = ("Bottom-up check (WARNING: unowned bases / direct callees)" if plain
               else "## Bottom-up check (WARNING: unowned bases / direct callees)")
    report = ["", heading] if plain else ["", heading, ""]
    out = []
    if open_bases:
        plain_parts = ", ".join(f"{b} ({n} open, {sz} B)" for b, n, sz in open_bases)
        if plain:
            report.append(f"  Open ancestor-base slots outside this dossier: {plain_parts}")
        else:
            md_parts = ", ".join(f"`{b}` ({n} open, {sz} B)" for b, n, sz in open_bases)
            report.append(f"- **Open ancestor-base slots outside this dossier:** {md_parts}")
        out.append(f"WARNING (bottom-up): open ancestor-base slots outside this dossier: {plain_parts}")
    if not_ours:
        total_b = sum(sz for _, sz, _, _ in not_ours)
        small_rows = [r for r in not_ours if r[1] <= small]
        large_rows = [r for r in not_ours if r[1] > small]
        small_b = sum(sz for _, sz, _, _ in small_rows)
        large_b = sum(sz for _, sz, _, _ in large_rows)
        mat_count = sum(1 for rva, _, _, _ in small_rows if rva in mat)
        breakdown = f"{len(small_rows)} small <={small} B ({small_b} B"
        if materialized is not None:
            breakdown += f", {mat_count} in decomp/ + disasm/"
        breakdown += f"), {len(large_rows)} large >{small} B ({large_b} B)"
        if plain:
            report.append(f"  Unimplemented direct callees in pack.txt ('not ours yet'): {len(not_ours)} function(s), "
                          f"{total_b} B -- {breakdown}")
        else:
            report.append(f"- **Unimplemented direct callees in `pack.txt` (`not ours yet`):** {len(not_ours)} function(s), "
                          f"{total_b} B — {breakdown}")
        out.append(f"WARNING (bottom-up): {len(not_ours)} unimplemented direct callee(s) ({total_b} B) in pack.txt "
                   f"('not ours yet'): {breakdown}")
        for rva, sz, name, detail in not_ours[:top]:
            if sz <= small:
                tag = "[in disasm/]" if rva in tiny else "[in decomp/ + disasm/]" if rva in mat else f"[<={small} B]"
            else:
                tag = f"[>{small} B: prereq lane candidate]"
            parts = [p for p in (detail, tag) if p]
            suffix = f"  {'  '.join(parts)}" if parts else ""
            if plain:
                report.append(f"    {rva:#x}  {sz:5d} B  {name}{suffix}")
            else:
                report.append(f"  - `{rva:#x}` ({sz} B) `{name}`{suffix}")
            out.append(f"  {rva:#x}  {sz:5d} B  {name}{suffix}")
        if len(not_ours) > top:
            if plain:
                report.append(f"    ... +{len(not_ours) - top} more in pack.txt ('== not ours yet')")
            else:
                report.append(f"  - +{len(not_ours) - top} more in `pack.txt` (`== not ours yet`)")
            out.append(f"  ... +{len(not_ours) - top} more in pack.txt ('== not ours yet')")
    advice = ("Think very hard before launching this lane ahead of the bases/functions it calls: "
              "either pull small same-subsystem callees into this dossier or process those callees/bases first "
              "so this lane lands with original_calls: [].")
    report.append(f"  Action: {advice}" if plain else f"- **Action:** {advice}")
    out.append(f"WARNING (bottom-up): {advice}")
    return report, out


def build_pack(db, targets, *, depth=3, small=400, fakes=False, no_slots=False, no_facts=False,
               max_callees=40, index=None, slot_runner=None, caller_runner=None):
    """Build pack lines for `targets`. Returns (lines, slots_unavailable)."""
    slots = None
    slots_unavailable = False
    if not no_slots and len(targets) <= 40:
        slots = slot_calls(targets, runner=slot_runner)
        if not slots:
            slots_unavailable = True
    passed = caller_types([t for t in targets if db.kind(t) != "ours"], runner=caller_runner) if slots else None
    idx = symfind.load_index() if index is None else index
    lines = pack(db, idx, targets, depth, small, fakes, slots, passed, sheet=not no_facts, max_callees=max_callees)
    return lines, slots_unavailable


def tiny_note(limit):
    return f"[<{limit} B: disassembly only, skipped Ghidra decomp]"


def tiny_facts(db, rva):
    """What stands in for the pseudo-code of a function too short to be worth a decompiler call: the annotated name and
    status, the image's facts and the direct callees."""
    out = []
    if rva in db.annotated:
        out.append(f"  annotated: {db.annotated[rva]}")
    row = db.status.get(rva)
    if row:
        out.append(f"  status: {row.get('status')} {row.get('name')}")
    text = facts(rva)
    if text:
        out.append(f"  facts: {text}")
    callees = db.callees(rva)
    if callees:
        out.append("  callees: " + ", ".join(f"{c:#x} {db.name(c)[:60]}" for c in callees))
    return out


LISTING = re.compile(r"^disassembly of (0x[0-9a-f]+) ", re.M)
LISTINGS_PER_CALL = 40


def disassemble(runner, rvas):
    """{rva: listing} from tools/disasm.py. It spends its time loading db/ (5 s a run in 2026-12), so it is asked for many
    functions at once; the ones a batch gave no listing for are asked for alone."""
    out = {}
    for at in range(0, len(rvas), LISTINGS_PER_CALL):
        batch = rvas[at:at + LISTINGS_PER_CALL]
        if len(batch) > 1:
            rc, text = runner("disasm.py", *(f"{r:#x}" for r in batch))
            heads = list(LISTING.finditer(text)) if rc == 0 else []
            for head, after in zip(heads, [*heads[1:], None]):
                out[int(head[1], 16)] = text[head.start():after.start() if after else len(text)].strip("\n") + "\n"
        for r in batch:
            if r not in out:
                rc, text = runner("disasm.py", f"{r:#x}")
                if rc == 0 and text.strip():
                    out[r] = text
    return out


def write_pack(db, out, targets, pack_lines, *, cls=None, depth=3, small=400, no_decomp=False, max_callees=40,
               tool_runner=None, tiny=0, cache=None):
    """Write pack.txt, optional class.txt, and (unless no_decomp) decomp/<rva>.c + disasm/<rva>.txt into `out`.
    Small open/mapped callees are ordered deterministically by (hop, size, rva), virtual-call targets last, and capped
    at `max_callees`.
    A function under `tiny` bytes gets no pseudo-code: its disasm/<rva>.txt carries the listing, the image's facts and
    the annotated name instead. `cache` (tools/decompcache.py) answers for pseudo-code already fetched.
    Returns a summary dict for README.txt (lanepack --dossier) or README.md (dossier.py)."""
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    runner = tool_output if tool_runner is None else tool_runner
    (out / "pack.txt").write_text("\n".join(pack_lines) + "\n", encoding="utf-8")
    class_txt = False
    if cls:
        rc, text = runner("classinfo.py", cls)
        if rc == 0 and text.strip():
            (out / "class.txt").write_text(text, encoding="utf-8")
            class_txt = True
    target_set = set(targets)
    small_callees, size_map, virtual = [], {}, set()
    on = False
    for l in pack_lines:
        if l.startswith("== "):
            on = l.startswith((DIRECT_HEAD, VIRTUAL_HEAD))
            is_virtual = l.startswith(VIRTUAL_HEAD)
        elif on:
            if l.lstrip().startswith(("facts ", "total ", "(")):
                continue
            m = re.match(r"\s+(0x[0-9a-fA-F]+)\s+(\d+) B", l)
            if m and int(m.group(2)) <= small:
                rva = int(m.group(1), 16)
                size_map[rva] = int(m.group(2))
                if rva not in target_set and rva not in small_callees and db.kind(rva) not in ("ours", "library"):
                    small_callees.append(rva)
                    if is_virtual:
                        virtual.add(rva)
    small_callees = rank_small_callees(db, targets, small_callees, depth=depth, small=small, size_map=size_map,
                                       virtual=virtual)
    capped_callees = 0
    if max_callees is not None and len(small_callees) > max_callees:
        capped_callees = len(small_callees) - max_callees
        small_callees = small_callees[:max_callees]
    wanted = [t for t in targets if db.kind(t) not in ("ours", "library")] + small_callees
    decomp_files = []
    missing = 0
    disasm_count = 0
    decomp_written, disasm_written = set(), set()
    tiny_rvas = []
    cache_hits = 0
    if not no_decomp and wanted:
        (out / "disasm").mkdir(exist_ok=True)
        listings = disassemble(runner, wanted)
        for r in wanted:
            if r in listings:
                text = listings[r]
                if 0 < db.size(r) < tiny:
                    tiny_rvas.append(r)
                    text = "\n".join([tiny_note(tiny), text.strip("\n"), *tiny_facts(db, r)]) + "\n"
                (out / "disasm" / f"{r:#x}.txt").write_text(text, encoding="utf-8")
                disasm_written.add(r)
                disasm_count += 1
        (out / "decomp").mkdir(exist_ok=True)
        for r in wanted:
            if r in tiny_rvas:  # without a listing (no image here) it is decompiled like the others
                continue
            text = cache.get(r) if cache is not None else None
            if text is not None:
                cache_hits += 1
            else:
                rc, text = runner("ghidra.py", "decompile", "--callees", f"{r:#x}")
                if rc != 0 or not text.strip():
                    missing += 1
                    continue
                if cache is not None:
                    cache.put(r, text)
            (out / "decomp" / f"{r:#x}.c").write_text(text, encoding="utf-8")
            decomp_written.add(r)
            kind = "target" if r in target_set else "callee"
            decomp_files.append((r, kind, db.size(r), text.count("\n"), db.name(r)[:70]))
    readable_rvas = decomp_written | set(tiny_rvas)
    materialized_callees = sorted(r for r in small_callees if r in readable_rvas and r in disasm_written)
    return {
        "targets": list(targets),
        "total_bytes": sum(db.size(t) for t in targets),
        "pack_lines": len(pack_lines),
        "class_txt": class_txt,
        "wanted": wanted,
        "decomp_files": decomp_files,
        "missing_decomp": missing,
        "tiny": tiny_rvas,
        "tiny_limit": tiny,
        "cache_hits": cache_hits,
        "disasm_count": disasm_count,
        "no_decomp": no_decomp,
        "materialized_callees": materialized_callees,
        "capped_callees": capped_callees,
        "max_callees": max_callees,
        "small": small,
    }


def dossier(db, name, targets, pack_lines, cls, small, *, depth=3, no_decomp=False, max_callees=40,
            tool_runner=None, out_dir=None):
    """Writes the pack and the reading it leads to into local/dossiers/<name>/ of the main checkout, before the lane
    starts: the pseudo-code of every target that is not ours and of the small callees the pack lists as not ours, the
    class listing, and an index. Decompiler output stays in local/ (never committed, never copied into src/)."""
    if out_dir is None:
        if not re.fullmatch(r"[\w.-]+", name):
            raise SystemExit(f"--dossier {name}: a folder name (letters, digits, . _ -)")
        out = tsdb.main_root() / "local" / "dossiers" / name
    else:
        out = Path(out_dir)
    info = write_pack(db, out, targets, pack_lines, cls=cls, depth=depth, small=small, no_decomp=no_decomp,
                      max_callees=max_callees, tool_runner=tool_runner)
    not_ours = parse_not_ours_yet(pack_lines, targets)
    bu_txt, bu_stdout = bottom_up_summary(
        (), not_ours, small=small,
        materialized=None if info["no_decomp"] else info["materialized_callees"],
        plain=True)
    index = [f"Dossier {name}: {len(targets)} targets, {info['total_bytes']} B. Facts for reading only:",
             "nothing here is committed or copied into src/. Regenerate a file with the tool named beside it.", "",
             "pack.txt        each target's callees, slot calls, image facts and the callers to switch (tools/lanepack.py)"]
    if info["class_txt"]:
        index.append(f"class.txt       {cls}: bases, every vtable slot with size, name and status (tools/classinfo.py {cls})")
    if bu_txt:
        index += bu_txt
    index += ["", "decomp/<rva>.c  annotated pseudo-code with the callee list (tools/ghidra.py decompile --callees <rva>).",
              "                Read the ones you are about to write; the disassembly settles what the pseudo-code leaves open."]
    for r, kind, sz, nlines, rname in info["decomp_files"]:
        index.append(f"  {r:#x}.c  {kind}  {sz:5} B  {nlines:4} lines  {rname}")
    if info["missing_decomp"]:
        index.append(f"  ({info['missing_decomp']} of {len(info['wanted'])} not written: the Ghidra server did not answer for them)")
    if info.get("capped_callees"):
        index.append(f"  (small-callee materialization capped at {info['max_callees']}: "
                     f"{info['capped_callees']} more <= {small} B callee(s) omitted; pass --max-callees N to raise)")
    if info["wanted"]:
        index += ["", "disasm/<rva>.txt  instructions, calls and jumps named (tools/disasm.py <rva>) for each target and",
                  "                small open callee: for float order (x87 vs SSE), branch shapes and argument bytes (ret N)."]
    (out / "README.txt").write_text("\n".join(index) + "\n", encoding="utf-8")
    print(f"dossier: {out} ({len(info['decomp_files'])} pseudo-code files"
          + (f", {info['missing_decomp']} missing" if info["missing_decomp"] else "") + ")")
    for line in bu_stdout:
        print(line)


if __name__ == "__main__":
    main()
