"""Image-free and clean-core measure: how much of our verified code could already link and run without the game image,
how much of that is also clean source, and what blocks the rest (notes/decisions.md 2026-11-09, lane 261217zd). Measures
for the dashboard and weekly reflection, never a target and never a lane picker (docs/roadmap.md, Metrics).

Usage: tools/py -I tools/imagefree.py [--build <dir>] [--config Release] [--top 30] [--json [<out>]] [--no-save]
                                      [--rva <rva>...] [--program <name>]... [--no-lower] [--allow-stale]

Reads our compiled objects (the build's ts2core and ts2hooktables object folders, plus the standalone/ objects that
define owned statics), src/ through tools/shape.py, and db/; no game bytes apart from the import directory's names. The
build is the main checkout's by default (tools/tsdb.py main_root()/build): it needs current ts2core and ts2hooktables
objects, which any build of ts2host or difftest leaves (`Invoke-Build ts2host`), and the objects of one standalone
program (`Invoke-Build render_object`): owned_statics.obj defines the owned statics, without it they count as image
references. Objects older than their sources, or sources with no object, are reported as stale (--allow-stale
silences the warning).

Byte figures are EA's own code, each byte once (tsdb.nested_ea_bytes, as status.py's). Every verified function is in
exactly one of:
  clean & image-free      located, no image reference in its closure, its own file shape.py-clean and no object in its
                          closure compiled from a shape-dirty file;
  image-free, dirty dep   located, no image reference, but dirty source somewhere in that closure;
  blocked                 located, reaches at least one image reference;
  unlocated               not found in our objects (never counted clean).
"Image-free" is the first two together. Orthogonal to that: "file-clean" is verified code whose src file and companion
header shape.py finds nothing in (raw slot, offset, vtable store, original call, placeholder, pointer word, free
"method", GameAddress). "No observed unresolved indirect calls" is image-free code whose closure holds no located verified function
with an observed indirect call (db/indirect-calls.jsonl) to a game function that is not ours yet (not verified,
replaced, absorbed or library). Only traced, located verified callers contribute: an unobserved call stays unknown,
and sub-5-byte leaves and jump stubs count as done.

--json prints one JSON object to stdout (with a path, writes it there); tools/dashboard.py reads it.

How it works (lane 261109t: object level, the linker's own model, rather than db/status original_calls):
  - Graph: one node per COMDAT section of every object (with /Gy every function, vtable, literal and template
    instance is one), one per symbol in a non-COMDAT data section; edges are the relocations, as /OPT:REF follows
    them. An associative COMDAT (EH tables, a template static's initialiser) hangs off its parent. External names
    resolve to every object's definition (the union of COMDAT copies: the linker keeps one, which one depends on link
    order, so the measure takes the worst); statics (unnamed-namespace helpers, one copy per object) resolve inside
    their object. A function inlined or folded into its callers has no node of its own: it is part of theirs.
    Debug, .drectve, .chks64 and .sxdata sections are not code paths.
  - Object coupling: a linked ts2core object always brings its non-COMDAT .CRT$X* sections (the dynamic
    initialisers of its globals run whenever the object is linked), so every node of the object reaches them. Hook
    table objects get none: their registrars are host glue, not part of the measure.
  - Image references (as tools/noimage.py reads them): `_ts2_rva_0` + addend (GameAddress, ImportFunction, the game
    vtables hook-shaped classes store, and GameBase() itself at RVA 0), `OriginalEntry<RVA>` (OriginalFunction), and
    an owned static `_ts2_rva_<hex>` no standalone/ object defines (a defined one resolves to that definition, whose
    own references count). A name no object defines is library (CRT, STL, Windows), not the image; /alternatename
    aliases resolve to their target, and so do weak externals nothing defines (MSVC's vector deleting destructor
    `??_E...`, whose default is the scalar `??_G...`): without that a vtable would have no edge to its destructor.
  - Dirty source: an object is shape-dirty when its own .cpp or its companion header has shape.py findings, and each
    finding file is kept as a cause. (--dirty-includes adds the headers it directly includes, a diagnostic: one large
    shared header marks most of the tree.) src/hook, src/game, src/standalone and owned_statics.obj are infrastructure
    and never dirty. A shared definition (inline, template) is one unit with its associative EH and unwind sections,
    dirty only when every object carrying a copy is; literal pools, the initialiser hubs and compiler EH data never
    carry a label. Sharing is read from the COFF symbols, never from display names.
  - Roots: a `verified` entry's RVA maps to our code by (1) the hook tables' kHooks relocations (the exact replacement
    or adapter; an adapter forwards, so its closure is the member's), else (2) a vtable tie: our vtable of the same
    class and subobject offset (RTTI name exact, or unique without namespaces, as matchcheck v8) and the original's
    slot count holds our function where the original vftable holds the RVA (dropped adapters, folded shared_vf
    bodies, adjustor thunks only in our vtables; several of our vtables: all of them), else (3) the definition the
    entry's optional "symbol" field names (a qualified C++ name or a decorated one; several entries may share it: the
    originals we merged into one function), else (4) a symbol match: the function its db/status name names, in the
    object compiled from its `src` file, only when exactly one defined function there matches that (1) and (2) gave to
    no other entry (adjustor thunks aside), and no other entry still without a function of that name has the name; when
    the object defines none, the only definition of that name in all core objects (a header's or a sibling file's),
    else (5) for the owned static initialisers, the row of src/app/StaticInit*.cpp that holds the RVA (table_rows).
    Entries none of these finds (inlined, folded, templates) are "not located": counted apart, outside the share.
  - A function is image-free when its closure reaches no image reference. Blockers: per image reference, the verified
    bytes whose closure reaches it ("any") and those for which it is the only one left ("only").
  - Lower bound (one line and one column): the same closure with an edge from every member function to its own
    class's vtables of ours, for slot calls through `this` that leave no relocation. It over-reaches (every slot of
    the class, and the class's whole vtable family), so it bounds the share from below; blockers, the saved run and
    --program use the static model.

--program <name> checks the model against a linked standalone program (render_object, gmdc_decode): its map
(<build>/<config>/<name>.map) says what it links, tools/noimage.py (run on the same map and objects) its image
references. Each verified function the program links must reach only references the program has and only external
symbols the program links; each linked verified function noimage names as a reference's owner must be blocked here.
--rva prints, for the given verified RVAs, how each maps to our code, its verdict and a reference path to each
blocker (for hand checks).
After the report, what changed against the previous run (build/imagefree.last.json of this checkout; --no-save
leaves it as it is).
"""
import argparse
import bisect
import json
import re
import struct
import subprocess
import sys
import tempfile
import time
from collections import Counter, defaultdict, deque
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import noimage  # noqa: E402
import origsyms  # noqa: E402
import tsdb  # noqa: E402

SKIP_SECTIONS = (".debug", ".drectve", ".chks64", ".sxdata", ".gfids", ".giats", ".gljmp", ".gehcont")
CODE_SECTION = 0x20  # IMAGE_SCN_CNT_CODE
COUPLED = ".CRT$X"  # non-COMDAT sections a linked object always brings
SEL_ASSOCIATIVE = 5
LITERALS = ("??_C@", "__real@", "__xmm@", "__ymm@")  # the compiler's constant pool
EH_SECTIONS = (".xdata", ".pdata")
EH_NAMES = ("__ehhandler$", "__ehfuncinfo$", "__unwindtable$", "__unwindfunclet$", "__sehtable$", "__tryblocktable$")
DIR32 = noimage.IMAGE_REL_I386_DIR32
HOOK_ENTRY = 20  # HookSpec (src/hook/hooks.h): {const char *name, uint32_t rva, checkLen, checkCrc, void *replacement}
IMAGE_OBJECTS = ("gamebase.obj", "origsyms.obj")  # the image's providers inside ts2core (ts2core_noimage drops them)
RTTI_PLAIN = re.compile(r"\.\?A([UV])(\w+)(?:@\w+)*@@")
# a non-static member function: ?name@<class scope>@@<access A E I M Q U>, or a constructor, destructor or operator,
# whose code the class scope follows directly: ??0<class scope>@@..., ??_G<class scope>@@...
MEMBER = re.compile(r"\?(?:\?[0-9A-Z]|\?_[0-9A-Z]|[^?@$][^@]*@)(.+?)@@[AEIMQU]")
METRIC_VERSION = tsdb.METRIC_VERSION
IMAGE_KINDS = ("address", "original")  # reference kinds that block; ("dirty", file) and ("virtual", rva) are labels
RAW = ("slot", "offset", "vtstore", "original")  # shape.py columns that make a file dirty
STRICT = ("ph_uses", "ptrword", "freefn", "gameaddr")
OWNED_PROVIDERS = ("owned_statics.obj", "owned_graphics.obj")  # standalone objects that define the owned statics
INFRA = ("src/hook/", "src/game/", "src/standalone/")
INCLUDE_RE = re.compile(r'^\s*#include\s+"([^"]+)"', re.M)
CLASSES = ("clean_image_free", "image_free_dirty_dep", "blocked", "unlocated")
CAVEATS = """caveats (what the number does and does not mean):
  - It is the static link closure of our code: what /OPT:REF would keep to link the function, read from relocations.
    A virtual call through an interface pointer is no reference: a slot call on an object the image creates is not
    seen (a vtable of ours that still holds image slots is: it references them). "Image-free" means the function
    links without the image, not that every object handed to it at run time is ours. The lower bound adds slot
    calls through `this` to the function's own class, over-reaching.
  - Owned statics count as ours only if a standalone program's objects are in the build (render_object).
  - Run-time addresses (GameBase() + computed offsets, lookups by name, pointers read from game data) show only as
    the GameBase() call itself (RVA 0x0).
  - COMDAT copies are united (the worst copy counts) and a linked object brings its dynamic initialisers: the
    measure errs towards "blocked".
  - "Only" bytes become image-free once that reference is ours only if the replacement adds no references itself.
  - Verified entries not located in our objects are outside the share (counted on their own line).
  - "No observed unresolved indirect calls" counts only calls the trace suite observed, in the original's copy of the
    functions located here: an unexercised slot, or a call in code inlined or absorbed elsewhere, is not seen. Calls
    made by closure members that are not located verified functions are not looked at.
  - Shape dirtiness is a source's own .cpp and companion header: a dirty header included by a clean source is not
    followed (--dirty-includes shows the direct-include reading), so "clean" over-reports against that reading."""


def rtti_bare(mangled):
    """matchcheck.rtti_bare (v8 class pairing): the RTTI name without its qualifiers, None for templates and anonymous
    namespaces. Repeated so this tool doesn't import matchcheck's disassembler stack."""
    m = RTTI_PLAIN.fullmatch(mangled)
    return f".?A{m.group(1)}{m.group(2)}@@" if m else None


class Graph:
    """Nodes (COMDAT sections, symbols of non-COMDAT sections), relocation edges, direct image references."""

    def __init__(self):
        self.obj, self.name, self.edges, self.refs = [], [], [], []  # per node
        self.objects = []  # object index -> (path, kind)
        self.obj_nodes = defaultdict(list)
        self.defs = defaultdict(list)  # external name -> nodes defining it
        self.aliases = {}  # /alternatename symbol -> target
        self.weak = {}  # weak external of a core object -> the default it names (link() makes them aliases)
        self.owned_aliases = set()  # image symbols a standalone object sends to code (ours, or a library's)
        self.locate = {}  # (object index, symbol index) -> node
        self.regions = {}  # (object index, non-COMDAT section number) -> (sorted starts, nodes)
        self.coupled = defaultdict(list)  # object index -> nodes the object always brings
        self.pending = []
        self.parsed = []  # object index -> (sections, symbols)
        self.external = set()  # names referenced and defined by no object (library)
        self.absent = []  # objects of the build manifest that do not exist
        self.hubs = {}  # name defined by several objects -> the one node that leads to every copy
        self.external_names = defaultdict(list)  # node -> the external (COFF class 2) symbols defined at it
        self.assoc_parent = {}  # node of an associative COMDAT section -> the node it is kept with
        self.section_of = {}  # node -> its section's name
        self.sections = {}  # (object index, COMDAT section number) -> its node
        self.synthetic = set()  # nodes that are no code or data of an object: the initialiser hubs

    def node(self, oi, name):
        self.obj.append(oi)
        self.name.append(name)
        self.edges.append(set())
        self.refs.append(set())
        n = len(self.obj) - 1
        self.obj_nodes[oi].append(n)
        return n

    def definitions(self, name):
        """What an edge to external `name` points at: its definition, or one hub node over every COMDAT copy."""
        nodes = self.defs[name]
        if len(nodes) == 1:
            return nodes
        hub = self.hubs.get(name)
        if hub is None:
            hub = self.hubs[name] = len(self.obj)
            self.obj.append(-1)
            self.name.append(f"<{name}>")
            self.edges.append(set(nodes))
            self.refs.append(set())
        return (hub,)

    def add_object(self, path, kind, data=None):
        """kind: core (ts2core), hooks (a hook table), owned (a standalone/ object: only its owned statics are
        exported, so its main() and helpers never stand in for ours)."""
        data = data if data is not None else Path(path).read_bytes()
        oi = len(self.objects)
        self.objects.append((str(path), kind))
        sections, symbols = noimage.read_coff_data(data)
        self.parsed.append((sections, symbols))
        if kind == "core":
            self.weak.update(noimage.weak_defaults(data))
        exported = set()  # an owned object's names besides its owned statics: what they alias
        for src, dst in noimage.aliases_in(data).items():
            # a standalone object's aliases that matter here are the owned statics it maps to code or data
            # (owned_statics.cpp: `_ts2_rva_d9b470` = its own rzface cRZString vtable)
            if kind != "owned" or noimage.is_image_symbol(src):
                self.aliases[src] = dst
                exported.add(dst)
                if kind == "owned" and dst != noimage.TRAP_SYMBOL:
                    self.owned_aliases.add(src)
        owners = noimage.owner_symbols(symbols)
        secnode = {}
        for si, sec in enumerate(sections, start=1):
            if sec["name"].startswith(SKIP_SECTIONS):
                continue
            own = [n for v, n in owners.get(si, ())]
            if "comdat" in sec:
                secnode[si] = self.node(oi, own[0] if own else sec["name"])
                self.section_of[secnode[si]] = sec["name"]
                self.sections[(oi, si)] = secnode[si]
                continue
            starts, nodes = [], []
            for value, n in owners.get(si, ()):
                if starts and starts[-1] == value:
                    continue
                starts.append(value)
                nodes.append(self.node(oi, n))
            if not starts or starts[0] > 0:
                starts.insert(0, 0)
                nodes.insert(0, self.node(oi, sec["name"]))
            self.regions[(oi, si)] = (starts, nodes)
            self.section_of.update((n, sec["name"]) for n in nodes)
            if sec["name"].startswith(COUPLED) and kind == "core":
                self.coupled[oi].extend(nodes)

        def at(si, offset):
            if si in secnode:
                return secnode[si]
            return self.at_offset(oi, si, offset)

        for idx, (name, value, secnum, typ, cls) in symbols.items():
            if secnum > 0:
                n = at(secnum, value)
                if n is None:
                    continue
                self.locate[(oi, idx)] = n
                if cls == 2:
                    self.external_names[n].append(name)
                if cls == 2 and (kind != "owned" or noimage.is_image_symbol(name) or name in exported):
                    self.defs[name].append(n)
        for si, sec in enumerate(sections, start=1):
            if sec["name"].startswith(SKIP_SECTIONS):
                continue
            sel = sec.get("comdat")
            if sel and sel[0] == SEL_ASSOCIATIVE:
                child, parent = at(si, 0), at(sel[1], 0)
                if parent is not None and sel[1] not in secnode:  # with a non-COMDAT section: kept with the object
                    if kind == "core":
                        self.coupled[oi].append(child)
                elif parent is not None:
                    self.edges[parent].add(child)
                if parent is not None and child is not None and child != parent:
                    self.assoc_parent[child] = parent
            for va, symidx, typ, addend in sec["relocs"]:
                target = symbols.get(symidx)
                src = at(si, va)
                if target is not None and src is not None:
                    self.pending.append((src, oi, symidx, target, addend, typ))
        return oi

    def at_offset(self, oi, si, offset):
        r = self.regions.get((oi, si))
        if r is None:
            return None
        starts, nodes = r
        return nodes[max(0, bisect.bisect_right(starts, offset) - 1)]

    def unit(self, n):
        """The node `n` is kept with: itself, or the head of its chain of associative COMDAT parents (a function's EH
        and unwind sections are one unit with it)."""
        seen = {n}
        while n in self.assoc_parent and self.assoc_parent[n] not in seen:
            n = self.assoc_parent[n]
            seen.add(n)
        return n

    def is_literal(self, n):
        """A constant in the compiler's pool (string, float and vector literals), by its COFF symbol."""
        return any(s.startswith(LITERALS) for s in self.external_names.get(n, ()))

    def is_shared(self, n):
        """Whether `n`'s unit is a definition several objects carry, from the COFF symbols and COMDAT selection alone
        (never the display name, which for an unnamed COMDAT is only its section)."""
        return any(len(self.defs.get(s, ())) > 1 for s in self.external_names.get(self.unit(n), ()))

    def link(self):
        """Resolve the relocations into edges and image references; add the object-coupling hubs."""
        for name, target in self.weak.items():
            if name not in self.defs:  # a definition wins over the default
                self.aliases.setdefault(name, target)
        owned_defined = {n for n in self.defs if noimage.OWNED_SYMBOL.match(n)}
        for src, oi, symidx, (name, value, secnum, typ_, cls), addend, typ in self.pending:
            if secnum > 0:
                if cls == 2 and name in self.defs:
                    self.edges[src].update(self.definitions(name))
                    continue
                sections = self.parsed[oi][0]
                if cls == 3 and value == 0 and name == sections[secnum - 1]["name"] and \
                        (oi, secnum) in self.regions:
                    dst = self.at_offset(oi, secnum, addend)  # a section symbol + addend: the symbol there
                else:
                    dst = self.locate.get((oi, symidx))
                if dst is not None:
                    self.edges[src].add(dst)
                continue
            if secnum < 0:
                continue  # absolute and debug symbols
            seen, first = set(), name
            while name not in self.defs and name in self.aliases and name not in seen:
                seen.add(name)
                name = self.aliases[name]
            if name in self.defs and name != noimage.GAME_BASE_SYMBOL:
                # ours, including an image symbol a standalone object provides (an owned static, a D3DX entry)
                self.edges[src].update(self.definitions(name))
                continue
            if first in self.owned_aliases:
                # a standalone object sends it to a library none of our objects define (owned_graphics.cpp: the
                # D3DX entries to the SDK's d3dx9.lib), as the image itself links that library
                self.external.add(name)
                continue
            key = image_key(first, addend, owned_defined)  # an alias nobody resolves leaves the symbol as it was
            if key is not None:
                self.refs[src].add(key)
            else:
                self.external.add(first)
        self.pending = None
        # An object comes into the link for a symbol only it defines (a COMDAT copy other objects also hold doesn't
        # bring it: the linker takes the copy of an object it already has), so those nodes, and the static ones
        # only its own code reaches, lead to its initialisers. Shared COMDATs (with their associative sections) and
        # literal pools never do.
        for oi, nodes in self.coupled.items():
            members = [n for n in self.obj_nodes[oi] if not self.is_shared(n) and not self.is_literal(n)]
            hub = self.node(oi, "<initialisers of the object>")
            self.synthetic.add(hub)
            self.edges[hub].update(nodes)
            nodeset = set(nodes)
            for n in members:
                if n not in nodeset:
                    self.edges[n].add(hub)

    def add_class_edges(self):
        """The pessimistic variant: a non-static member function may call any virtual of its own class through
        `this` (a slot call, no relocation), so when the class's vtable is ours the member reaches it, and every slot.
        Returns {node: the edges it gained}, for remove_edges."""
        vt = defaultdict(list)
        for name, nodes in self.defs.items():
            if name.startswith("??_7") and "@@6B" in name:
                vt[name[4:name.index("@@6B")]].extend(nodes)
        added = {}
        for v in range(len(self.name)):
            m = MEMBER.match(self.name[v])
            if m and m.group(1) in vt:
                new = set(vt[m.group(1)]) - self.edges[v]
                if new:
                    self.edges[v] |= new
                    added[v] = new
        return added

    def remove_edges(self, added):
        for v, new in added.items():
            self.edges[v] -= new

    def symbol_nodes(self, oi, symidx):
        """The nodes a symbol of object oi stands for: its own definition, else every definition of its name."""
        name, value, secnum, typ, cls = self.parsed[oi][1][symidx]
        if secnum > 0 and cls != 2:
            n = self.locate.get((oi, symidx))
            return [n] if n is not None else []
        seen = set()
        while name not in self.defs and name in self.aliases and name not in seen:
            seen.add(name)
            name = self.aliases[name]
        return list(self.defs.get(name, ()))


def image_key(name, addend, owned_defined):
    """(kind, rva) for an image symbol (noimage.is_image_symbol), None otherwise or for an owned static we define."""
    if name == noimage.GAME_BASE_SYMBOL:
        return ("address", addend & 0xFFFFFFFF)
    m = noimage.OWNED_SYMBOL.match(name)
    if m:
        # an owned static no standalone object defines is the image's address, as a GameAddress is
        return None if name in owned_defined else ("address", (int(m.group(1), 16) + addend) & 0xFFFFFFFF)
    rva = origsyms.decode(name)
    return ("original", rva) if rva is not None else None


def hook_targets(g):
    """{rva: set of nodes} from every hook table's kHooks array, and the RVAs whose entry has no static replacement
    (a dynamic initialiser fills it). The layout matchcheck.hook_entries reads."""
    targets, dynamic = defaultdict(set), set()
    for oi, (path, kind) in enumerate(g.objects):
        if kind != "hooks":
            continue
        sections, symbols = g.parsed[oi]
        for idx, (name, value, secnum, typ, cls) in symbols.items():
            if secnum <= 0 or not name.startswith("?kHooks@"):
                continue
            sec = sections[secnum - 1]
            raw, rel = sec["raw"], {va: (si, t, a) for va, si, t, a in sec["relocs"]}
            end = min((v for n, v, s, t, c in symbols.values() if s == secnum and v > value and c in (2, 3)),
                      default=len(raw))
            for k in range(value, end - HOOK_ENTRY + 1, HOOK_ENTRY):
                rva = struct.unpack_from("<I", raw, k + 4)[0]
                r = rel.get(k + 16)
                nodes = g.symbol_nodes(oi, r[0]) if r and r[1] == DIR32 and r[2] == 0 else []
                if nodes:
                    targets[rva].update(nodes)
                else:
                    dynamic.add(rva)
    return targets, dynamic - set(targets)


def our_vtables(g):
    """[(RTTI class name, subobject offset, [slot nodes])] for every vtable `??_7...` in ts2core objects: the locator
    in the word before it, slots up to the end of its COMDAT section (the layout matchcheck.Checker.our_vtable reads)."""
    out = []
    for oi, (path, kind) in enumerate(g.objects):
        if kind != "core":
            continue
        sections, symbols = g.parsed[oi]
        for idx, (name, value, secnum, typ, cls) in symbols.items():
            if secnum <= 0 or not name.startswith("??_7"):
                continue
            sec = sections[secnum - 1]
            rel = {va: (si, t) for va, si, t, a in sec["relocs"]}
            col = rel.get(value - 4)
            if not col or col[1] != DIR32:
                continue
            cname, cval, csec = symbols[col[0]][:3]
            if csec <= 0:
                continue
            craw = sections[csec - 1]["raw"]
            crel = {va: (si, t) for va, si, t, a in sections[csec - 1]["relocs"]}
            p = cval + struct.unpack_from("<I", sec["raw"], value - 4)[0]
            td = crel.get(p + 12)
            if not td or td[1] != DIR32 or symbols[td[0]][2] <= 0 or p + 8 > len(craw):
                continue
            tsym = symbols[td[0]]
            traw = sections[tsym[2] - 1]["raw"]
            q = tsym[1] + struct.unpack_from("<I", craw, p + 12)[0] + 8
            if b"\0" not in traw[q:]:
                continue
            mangled = traw[q:traw.index(b"\0", q)].decode("latin-1")
            offset = struct.unpack_from("<I", craw, p + 4)[0]
            end = len(sec["raw"]) if "comdat" in sec else \
                min((v for n, v, s, t, c in symbols.values() if s == secnum and v > value), default=len(sec["raw"]))
            slots = []
            for k in range(value, end - 3, 4):
                r = rel.get(k)
                if r is None or r[1] != DIR32 or struct.unpack_from("<I", sec["raw"], k)[0]:
                    break
                slots.append(g.symbol_nodes(oi, r[0]))
            out.append((mangled, offset, slots))
    return out


def vtable_ties(g, classes):
    """{rva: set of nodes}: for each of our vtables paired with an original vftable (same class by exact RTTI name or
    by a bare name unique on both sides; same subobject offset and slot count), slot k's function for the RVA in the
    original's slot k."""
    game = {(c["mangled"], v["offset"]): v["entries"] for c in classes for v in c["vftables"]}
    game_bare = defaultdict(set)
    for m, _ in game:
        if rtti_bare(m):
            game_bare[rtti_bare(m)].add(m)
    ours = our_vtables(g)
    our_bare = defaultdict(set)
    for m, _, _ in ours:
        if rtti_bare(m):
            our_bare[rtti_bare(m)].add(m)
    ties = defaultdict(set)
    for mangled, offset, slots in ours:
        gm = mangled
        if (gm, offset) not in game:
            b = rtti_bare(mangled)
            cands = game_bare.get(b, set()) if b else set()
            if len(cands) != 1 or len(our_bare[b]) != 1:
                continue
            gm = next(iter(cands))
        entries = game.get((gm, offset))
        if entries is None or len(entries) != len(slots):
            continue
        for rva, nodes in zip(entries, slots):
            ties[int(rva, 16)].update(nodes)
    return ties


COMPILE_EDGE = re.compile(r"^build (?P<out>(?:[^\s:$]|\$.)+\.obj)(?: [^:]*)?: \w*COMPILER\w* ", re.M)


def ninja_path(text):
    """A path of a .ninja file with its $-escapes resolved."""
    return re.sub(r"\$(.)", r"\1", text).replace("\\", "/")


def manifest_objects(build, config):
    """{object path: target directory name} of the objects the build tree's Ninja manifest compiles for `config`
    (the files its ts2core, ts2hooktables and standalone program targets link), or None without a manifest."""
    build = Path(build)
    if not (build / "build.ninja").is_file():
        return None
    text = ""
    for name in (f"CMakeFiles/impl-{config}.ninja", "build.ninja"):
        if (build / name).is_file():
            text += (build / name).read_text(encoding="utf-8", errors="replace")
    out = {}
    for m in COMPILE_EDGE.finditer(text):
        path = ninja_path(m.group("out"))
        parts = path.split("/")
        if len(parts) > 3 and parts[0] == "CMakeFiles" and parts[1].endswith(".dir") and parts[2] == config:
            out[build / path] = parts[1][:-4]
    return out


def is_standalone_object(path):
    """Whether an object is compiled from standalone/*.cpp or from a group's owned statics (standalone/owned_statics/*.cpp)."""
    folders = [p.name.lower() for p in path.parents][:2]
    return folders[:1] == ["standalone"] or folders == ["owned_statics", "standalone"]


def active_objects(build, config):
    """(core, hooks, owned): the object paths the active manifest names for the three kinds, each sorted; objects
    the manifest names but the tree lacks are returned as the fourth part (core and hook-table ones: a standalone
    program is optional). Without a manifest (a synthetic tree) the
    object folders are searched, as the layout of CMake's other generators keeps them."""
    manifest = manifest_objects(build, config)
    if manifest is None:
        core = tsdb.object_dir(build, "ts2core", config)
        hooks = tsdb.object_dir(build, "ts2hooktables", config)
        root = core.parent.parent
        return (sorted(core.rglob("*.obj")), sorted(hooks.rglob("*.obj")),
                sorted([*root.glob(f"*.dir/{config}/standalone/*.obj"),
                        *root.glob(f"*.dir/{config}/standalone/owned_statics/*.obj")]), [])
    core, hooks, owned, absent = [], [], [], []
    for p, target in sorted(manifest.items()):
        if target == "ts2core":
            kind = core
        elif target == "ts2hooktables":
            kind = hooks
        elif is_standalone_object(p):
            kind = owned
        else:
            continue
        (kind if p.is_file() else absent).append(p)
    return core, hooks, owned, [p for p in absent if not is_standalone_object(p)]


def build_graph(build, config):
    """The graph over the build's ts2core, hook table and owned-static objects."""
    g = Graph()
    core, hooks, owned, absent = active_objects(build, config)
    if not core or not hooks:
        raise SystemExit(f"imagefree: no ts2core / ts2hooktables objects under {build} ({config}); build ts2host first"
                         " (Invoke-Build ts2host)")
    for p in core:
        if p.name.lower() not in IMAGE_OBJECTS:
            g.add_object(p, "core")
    for p in hooks:
        g.add_object(p, "hooks")
    owned = [p for p in owned if p.name.lower() != noimage.TRAP_OBJECT]
    if not owned:
        print(f"imagefree: warning: no standalone program objects under {build}: owned statics count as image"
              " references (Invoke-Build render_object)", file=sys.stderr)
    for p in owned:
        g.add_object(p, "owned")
    g.absent = absent  # the manifest's own objects that are not built
    g.link()
    return g


def closures(g):
    """Per node, the bitset (int) of image references it reaches, and the key index. Tarjan's SCCs, iteratively: an SCC
    completes after everything it reaches, so its set is its own and its successors' (already final)."""
    keys = sorted({k for r in g.refs for k in r})
    bit = {k: 1 << i for i, k in enumerate(keys)}
    n = len(g.obj)
    own = [0] * n
    for v in range(n):
        for k in g.refs[v]:
            own[v] |= bit[k]
    index, low, onstack = [-1] * n, [0] * n, [False] * n
    comp_bits = [0] * n
    stack, counter = [], 0
    edges = [list(e) for e in g.edges]
    for start in range(n):
        if index[start] >= 0:
            continue
        work = [(start, 0)]
        while work:
            v, i = work[-1]
            if i == 0:
                index[v] = low[v] = counter
                counter += 1
                stack.append(v)
                onstack[v] = True
            if i < len(edges[v]):
                work[-1] = (v, i + 1)
                w = edges[v][i]
                if index[w] < 0:
                    work.append((w, 0))
                elif onstack[w]:
                    low[v] = min(low[v], index[w])
                continue
            work.pop()
            if work:
                u = work[-1][0]
                low[u] = min(low[u], low[v])
            if low[v] == index[v]:
                members = []
                while True:
                    w = stack.pop()
                    onstack[w] = False
                    members.append(w)
                    if w == v:
                        break
                bits = 0
                for w in members:
                    bits |= own[w]
                    for x in edges[w]:
                        if not onstack[x]:
                            bits |= comp_bits[x]
                for w in members:
                    comp_bits[w] = bits
    return comp_bits, keys


def short(mangled):
    """A rough readable form of a decorated name (Class::Member), enough to recognise it."""
    m = re.match(r"\?+([^@?$]*)@(?:((?:[^?$]|\?A0x)*?)@)?@", mangled)  # ?A0x...: an unnamed namespace, dropped
    if not m:
        return mangled.lstrip("_?")
    parts = [p for p in (m.group(2) or "").split("@") if p and not p.startswith("?A0x")]
    return "::".join(parts[::-1] + [m.group(1)]) if m.group(1) else "::".join(parts[::-1])


def direct_users(g):
    """{key: (number of our nodes referring to it directly, the most common user's readable name)}."""
    users = defaultdict(Counter)
    for v, refs in enumerate(g.refs):
        for k in refs:
            users[k][g.name[v]] += 1
    return {k: (sum(c.values()), short(max(c, key=lambda n: (c[n], -len(n))))) for k, c in users.items()}


def iter_bits(x):
    while x:
        low = x & -x
        yield low.bit_length() - 1
        x ^= low


class Db:
    """What the report names things with: sizes, names, status, subsystems, vtables, import slots."""

    def __init__(self):
        self.funcs = {int(f["rva"], 16): f for f in tsdb.functions()}
        self.names = {int(n["rva"], 16): n["name"] for n in tsdb.jsonl("names.jsonl")}
        self.status = {int(r, 16): e for r, e in tsdb.load_status().items()}
        self.library = {int(r, 16) for r in tsdb.library_rvas()}
        self.subsystem = {int(e["rva"], 16): e["subsystem"] for e in tsdb.jsonl("subsystems.jsonl")}
        self.classes = tsdb.jsonl("classes.jsonl")
        self.vtables = {int(v["rva"], 16): c["name"] for c in self.classes for v in c["vftables"]}
        self.imports = {}
        try:
            import pefile
            pe = pefile.PE(str(tsdb.unpacked_exe()), fast_load=True)
            pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IMPORT"]])
            base = pe.OPTIONAL_HEADER.ImageBase
            for d in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []):
                for i in d.imports:
                    nm = i.name.decode("latin-1") if i.name else f"#{i.ordinal}"
                    self.imports[i.address - base] = f"{d.dll.decode('latin-1')}!{nm}"
        except Exception:  # noqa: BLE001 (no unpacked exe: imports show as data)
            pass

    def size(self, rva):
        f = self.funcs.get(rva)
        return f["size"] if f else 0

    def fname(self, rva):
        return self.names.get(rva) or (self.funcs[rva].get("name") if rva in self.funcs else "") or ""

    def describe(self, key):
        """(kind, name, size, status text) of an image reference."""
        kind, rva = key
        st = self.status.get(rva)
        sttext = f"{st['status']} ({st['_file'].removesuffix('.jsonl')})" if st else "-"
        if kind == "original":
            return "function", self.fname(rva), self.size(rva), sttext
        if rva == 0:
            return "base", "game base (GameBase(), GameAddressOpaque)", 0, "-"
        if rva in self.vtables:
            return "vtable", f"vtable of {self.vtables[rva]}", 0, "-"
        if rva in self.imports:
            return "import", self.imports[rva], 0, "-"
        if rva in self.funcs:
            return "func-addr", self.fname(rva), self.size(rva), sttext
        return "data", self.names.get(rva, ""), 0, "-"


QUALIFIED = re.compile(r"(?:[A-Za-z_]\w*::)*~?[A-Za-z_]\w*")
OPERATOR = re.compile(r"((?:[A-Za-z_]\w*::)*)operator(?:\s*(new\[\]|delete\[\]|new\b|delete\b)|"
                      r"(\(\)|\[\]|->\*?|<<=|>>=|<<|>>|[-+*/%^&|=!<>]=|\+\+|--|&&|\|\||[-+*/%^&|~!=<>,]))")
DELETING = re.compile(r"((?:[A-Za-z_]\w*::)+)(?:`(?:scalar|vector)[ _]deleting[ _]destructor'|DeletingDestructor\b)")
PLACEHOLDER = re.compile(r"(?:vf\d+|FUN_\w+|sub_\w+)")


def glued_signature(rest):
    """(the text after a balanced `(args)` that starts `rest`, those arguments); (rest, "") when it starts with
    anything else, (None, "") when the brackets don't close."""
    if not rest.startswith("("):
        return rest, ""
    depth = 0
    for i, c in enumerate(rest):
        depth += (c == "(") - (c == ")")
        if not depth:
            return re.sub(r"^ const\b", "", rest[i + 1:]), rest[1:i]
    return None, ""


def status_target(name):
    """(qualified name parts, deleting destructor) for a db/status name we can look up as a symbol, None otherwise. The
    name may have its signature glued to it (`cFoo::Bar(int)`), be an operator (`cFoo::operator==`) or one of the
    spellings of a deleting destructor (`cFoo::`scalar deleting destructor'`, `cFoo::DeletingDestructor`, `cFoo::~cFoo
    (deleting ...)`); after it only a bracketed remark may follow. Templates, "vfN" placeholders, static initialisers
    and prose descriptions are never guessed at."""
    name = name or ""
    m, deleting = DELETING.match(name), False
    if m:
        scope = tuple(m.group(1).split("::")[:-1])
        parts, deleting = scope + ("~" + scope[-1],), True
    else:
        m = OPERATOR.match(name)
        if m:
            parts = tuple(m.group(1).split("::")[:-1]) + ("operator" + (" " + m.group(2) if m.group(2) else m.group(3)),)
        else:
            m = QUALIFIED.match(name)
            if not m:
                return None
            parts = tuple(m.group(0).split("::"))
    rest, args = glued_signature(name[m.end():])
    if rest is None or (rest and not rest.startswith(" ")):
        return None
    rest = rest.strip()
    if rest and not rest.startswith("("):
        return None
    if PLACEHOLDER.fullmatch(parts[-1]):
        return None
    return parts, deleting or parts[-1].startswith("~") and ("deleting" in rest or "deleting" in args)


# The codes of operator names in decorated functions: ??<code><scope>@@... (constructors, destructors and conversions
# are not in it; `??_7` and the other `??_` specials aren't either)
OPERATORS = dict(zip("23456789ACDEFGHIJKLMNOPQRSTUVWXYZ", (
    " new", " delete", "=", ">>", "<<", "!", "==", "!=", "[]", "->", "*", "++", "--", "-", "+", "&", "->*", "/", "%",
    "<", "<=", ">", ">=", ",", "()", "~", "^", "|", "&&", "||", "*=", "+=", "-=")))
OPERATORS.update({"_0": "/=", "_1": "%=", "_2": ">>=", "_3": "<<=", "_4": "&=", "_5": "|=", "_6": "^=",
                  "_U": " new[]", "_V": " delete[]"})
OPERATOR_CODE = re.compile(r"\?\?(_[0-6UV]|[2-9AC-Z])(?=[A-Za-z_@?])")


def symbol_target(mangled):
    """(qualified name parts, deleting destructor) of a decorated function name: plain names, operators, constructors
    and destructors of non-template scopes (unnamed namespaces dropped); None for anything else. An adjustor thunk has
    its function's name (is_thunk tells them apart)."""
    kind, operator = "", None
    body = mangled
    for prefix in ("??_G", "??_E", "??0", "??1"):
        if body.startswith(prefix):
            kind, body = prefix, body[len(prefix):]
            break
    else:
        m = OPERATOR_CODE.match(body)
        if m:
            operator, body = "operator" + OPERATORS[m.group(1)], body[m.end():]
        elif not body.startswith("?") or body.startswith("??"):
            return None
        else:
            body = body[1:]
    if operator and body.startswith("@"):
        return (operator,), False  # no scope: a free function
    end = body.find("@@")
    if end < 0:
        return None
    seen, parts = [], []
    for token in body[:end].split("@"):
        if token.startswith("?A0x"):
            continue
        if len(token) == 1 and token.isdigit():
            if int(token) >= len(seen):
                return None
            parts.append(seen[int(token)])
            continue
        if not re.fullmatch(r"[A-Za-z_]\w*", token):
            return None  # templates, local scopes
        seen.append(token)
        parts.append(token)
    if operator:
        return tuple(parts[::-1]) + (operator,), False
    if not parts:
        return None
    parts = tuple(parts[::-1])
    if kind == "??0":
        return parts + (parts[-1],), False
    if kind:
        return parts + ("~" + parts[-1],), kind != "??1"
    return parts, False


def is_thunk(mangled):
    """Whether a decorated function name symbol_target reads is an adjustor or vtordisp thunk: the function class after
    the scope is G, O or W (private, protected, public: thunk) or $ (vtordisp)."""
    end = mangled.find("@@")
    return end >= 0 and mangled[end + 2:end + 3] in ("G", "O", "W", "$")


def names_match(want, have):
    """Whether a status name (parts, deleting) is this symbol: equal, or a qualified name (Class::Method at least)
    that lacks outer namespaces the symbol has."""
    (w, wd), (h, hd) = want, have
    if wd != hd:
        return False
    return w == h or (len(w) >= 2 and h[-len(w):] == w)


def path_of(g, oi):
    """The repo source path a ts2core object was compiled from (from its own path), None if it has none."""
    m = re.search(r"(?:^|/)(src/.+)\.obj$", str(g.objects[oi][0]).replace("\\", "/"))
    return m.group(1) + ".cpp" if m else None


def source_objects(g):
    """{repo source path, lower case: object index} for ts2core objects."""
    return {p.lower(): oi for oi, (_, kind) in enumerate(g.objects) if kind == "core" and (p := path_of(g, oi))}


def entry_source(entry):
    return ((entry or {}).get("src") or "").split(":")[0].replace("\\", "/")


def source_object(objects, entry):
    """The index of the object an entry's `src` was compiled into (objects: source_objects), None without one; for a
    header, the class's own .cpp or .size.cpp."""
    src = entry_source(entry).lower()
    oi = objects.get(src) if src else None
    if oi is None and src:
        stem = re.sub(r"\.h$", "", src)
        found = [objects[c] for c in (stem + ".cpp", stem + ".size.cpp") if c in objects]
        oi = found[0] if len(found) == 1 else None
    return oi


class Functions:
    """The function symbols of the core objects, by object and by name."""

    def __init__(self, g):
        self.g = g
        self._of = {}
        self._named = None

    def of(self, oi):
        """[(symbol_target, decorated name, node, storage class)] of one object's defined functions, thunks left out."""
        if oi not in self._of:
            g, rows = self.g, []
            for idx, (name, value, secnum, typ, cls) in g.parsed[oi][1].items():
                if secnum > 0 and typ == 0x20 and (oi, idx) in g.locate:
                    have = symbol_target(name)
                    if have and not is_thunk(name):
                        rows.append((have, name, g.locate[(oi, idx)], cls))
            self._of[oi] = rows
        return self._of[oi]

    def candidates(self, want, oi):
        """The nodes object oi defines under the wanted name."""
        return {n for have, _, n, _ in self.of(oi) if names_match(want, have)}

    def copies(self, nodes):
        """The nodes with every other copy of a definition several objects carry (a reference to it reaches them all)."""
        g = self.g
        return nodes | {c for n in nodes for s in g.external_names.get(n, ()) if len(g.defs.get(s, ())) > 1
                        for c in g.defs[s]}

    def everywhere(self, want):
        """The nodes of the one definition any core object has under the wanted name: every copy of the only decorated
        spelling, set() when there are several spellings (or same-named statics of several objects)."""
        if self._named is None:
            self._named = defaultdict(list)
            for oi, (_, kind) in enumerate(self.g.objects):
                if kind == "core":
                    for row in self.of(oi):
                        self._named[row[0][0][-1]].append(row)
        rows = [r for r in self._named.get(want[0][-1], ()) if names_match(want, r[0])]
        nodes = {r[2] for r in rows}
        if len({r[1] for r in rows}) != 1 or (len(nodes) > 1 and any(r[3] != 2 for r in rows)):
            return set()
        return nodes

    def names(self, node, want):
        """Whether the node holds a symbol of the wanted name."""
        return any(have and names_match(want, have)
                   for have in map(symbol_target, {self.g.name[node], *self.g.external_names.get(node, ())}))


def symbol_matches(g, status, wanted, taken, located=None):
    """{rva: {node}} for the verified RVAs in `wanted` whose name is exactly one function in its source's object, else
    exactly one definition in all core objects. `taken`: nodes a hook or vtable tie already located (another function's
    code); located: {rva: nodes} of the entries they located."""
    objects = source_objects(g)
    functions = Functions(g)
    located = located or {}
    claims, anywhere = Counter(), Counter()  # status entries that may own the name, in one object and in all
    target = {}
    for r, e in status.items():
        t = status_target(e.get("name"))
        if not t:
            continue
        # An entry already located on a symbol of this name has its own: it is no competitor for the others. Located
        # elsewhere (an adapter), or not verified, it still may be the one the name means.
        competes = not any(functions.names(n, t) for n in located.get(r, ()))
        anywhere[(t[0][-2:], t[1])] += competes
        oi = source_object(objects, e)
        if oi is not None:
            claims[(oi, t[0][-2:], t[1])] += competes
            target[r] = (oi, t)
    out = {}
    for r in wanted:
        if r not in target:
            continue
        oi, t = target[r]
        if claims[(oi, t[0][-2:], t[1])] != 1:
            continue
        nodes = functions.candidates(t, oi)
        if nodes:
            nodes -= taken
            if len(nodes) != 1:
                continue
            nodes = functions.copies(nodes)
        elif anywhere[(t[0][-2:], t[1])] == 1:  # defined in a header or a sibling file
            nodes = functions.everywhere(t)
        if nodes and not nodes & taken:
            out[r] = nodes
    # two RVAs naming one definition from different sources: neither
    users = Counter(n for ns in out.values() for n in ns)
    return {r: ns for r, ns in out.items() if all(users[n] == 1 for n in ns)}


def explicit_target(symbol):
    """What a status entry's "symbol" field names: the decorated name itself (`?...`), or status_target's reading of a
    qualified C++ name; None when it is neither."""
    if not isinstance(symbol, str):
        return None
    if symbol.startswith("?"):
        return symbol if re.fullmatch(r"\?[!-~]+", symbol) else None
    return status_target(symbol)


def explicit_nodes(g, entry, objects=None, functions=None):
    """The nodes of the definition an entry's "symbol" field names, in its source's object first, else in all core
    objects; set() when nothing or more than one definition has that name."""
    want = explicit_target(entry.get("symbol"))
    if want is None:
        return set()
    if isinstance(want, str):
        return {n for n in g.defs.get(want, ()) if g.objects[g.obj[n]][1] == "core"}
    functions = functions or Functions(g)
    oi = source_object(source_objects(g) if objects is None else objects, entry)
    nodes = functions.candidates(want, oi) if oi is not None else set()
    return functions.copies(nodes) if len(nodes) == 1 else set() if nodes else functions.everywhere(want)


def symbol_problems(entries, build=None, config="Release"):
    """(malformed, unresolved): what is wrong with the "symbol" fields of status entries [(file, entry)], one line each.
    unresolved needs a build (default: this checkout's, else the main one's); without core objects it is None."""
    named = [(f"{f}: {e.get('rva')} {str(e.get('name'))[:60]}", e) for f, e in entries if "symbol" in e]
    malformed = [f"{where}: \"symbol\" {e['symbol']!r} is neither a qualified C++ name nor a decorated one"
                 for where, e in named if explicit_target(e["symbol"]) is None]
    named = [(where, e) for where, e in named if explicit_target(e["symbol"]) is not None]
    if not named:
        return malformed, []
    core = []
    for root in [build] if build else [ROOT / "build", tsdb.main_root() / "build"]:
        core = core or active_objects(root, config)[0]
    if not core:
        return malformed, None
    g = Graph()
    for p in core:
        if p.name.lower() not in IMAGE_OBJECTS:
            g.add_object(p, "core")
    objects, functions = source_objects(g), Functions(g)
    return malformed, [f"{where}: \"symbol\" {e['symbol']!r} names no single function defined in our objects"
                       for where, e in named if not explicit_nodes(g, e, objects, functions)]


def explicit_matches(g, status, wanted):
    """{rva: nodes} for the RVAs in `wanted` with a "symbol" field. Unlike a name match, several entries may share the
    definition (originals we merged into one function) and it may be another entry's."""
    named = [r for r in wanted if status[r].get("symbol")]
    if not named:
        return {}
    objects, functions = source_objects(g), Functions(g)
    found = {r: explicit_nodes(g, status[r], objects, functions) for r in named}
    return {r: ns for r, ns in found.items() if ns}


OWNED_ROWS = re.compile(r"src/app/staticinit[\w.]*\.cpp")  # the lists of static initialisers our build owns
OWNED_LIST = "@UOwnedInitialiser@winmainstart@@"  # in the decorated name of an array of the runner's rows


def table_rows(g, status, wanted):
    """{rva: {node}} for the RVAs in `wanted` whose source is a list of owned static initialisers
    (src/app/StaticInit*.cpp): the data node of its object that holds the RVA as a 32-bit constant, and whose
    relocations lead to the constructor, name and destructor the row uses. The RVA is normally in two: the readable
    table and the runner's list built from it (winmainstart::OwnedInitialiser {slot, image RVA, function, argument});
    the runner's list decides, being what runs in place of the image's initialiser (it points at the other as its
    argument). Otherwise only a constant found in exactly one data node counts."""
    objects = source_objects(g)
    by_object = defaultdict(set)
    for r in wanted:
        src = entry_source(status[r]).lower()
        if OWNED_ROWS.fullmatch(src) and src in objects:
            by_object[objects[src]].add(r)
    out = {}
    for oi, rvas in by_object.items():
        holders, run = defaultdict(set), defaultdict(set)
        for si, sec in enumerate(g.parsed[oi][0], start=1):
            if sec["chars"] & CODE_SECTION or sec["name"].startswith(SKIP_SECTIONS + EH_SECTIONS):
                continue
            relocated = {va for va, *_ in sec["relocs"]}
            for at in range(0, len(sec["raw"]) - 3, 4):
                value = struct.unpack_from("<I", sec["raw"], at)[0]
                if value not in rvas or at in relocated:
                    continue
                n = g.sections.get((oi, si), g.at_offset(oi, si, at))
                if n is not None:
                    holders[value].add(n)
                    if OWNED_LIST in g.name[n] and at + 4 in relocated:
                        run[value].add(n)
        for r, nodes in holders.items():
            nodes = run.get(r) or nodes
            if len(nodes) == 1:
                out[r] = nodes
    return out


def locate(g, db):
    """Map verified RVAs to nodes: (verified, {rva: nodes}, {rva: how})."""
    hooks, dynamic = hook_targets(g)
    ties = vtable_ties(g, db.classes)
    verified = sorted(r for r, e in db.status.items() if e["status"] == "verified" and r not in db.library)
    roots, how = {}, {}
    for r in verified:
        nodes, h = hooks.get(r), "hook"
        if not nodes:
            nodes, h = ties.get(r), "vtable tie"
        if nodes:
            roots[r], how[r] = nodes, h

    def add(found, h):
        for r, nodes in found.items():
            roots[r], how[r] = nodes, h

    def unlocated():
        return [r for r in verified if r not in roots]

    taken = {n for ns in roots.values() for n in ns}
    add(explicit_matches(g, db.status, unlocated()), "symbol field")
    add(symbol_matches(g, db.status, unlocated(), taken, dict(roots)), "symbol")
    add(table_rows(g, db.status, unlocated()), "table row")
    for r in verified:
        if r not in how:
            how[r] = "dynamic hook entry" if r in dynamic else "not located"
    return verified, roots, how


def analyse(g, db, comp_bits, located=None):
    """locate() plus per RVA its blocker bitset (None: not located)."""
    verified, roots, how = located or locate(g, db)
    bits = {}
    for r in verified:
        if r not in roots:
            bits[r] = None
            continue
        b = 0
        for n in roots[r]:
            b |= comp_bits[n]
        bits[r] = b
    return verified, roots, how, bits


def shape_rows(root=ROOT):
    text = subprocess.run([sys.executable, "-I", str(root / "tools/shape.py"), "--json", "src"], cwd=root,
                          capture_output=True, text=True, check=True).stdout
    return {r["file"]: r for r in map(json.loads, filter(None, text.splitlines()))}


def companion_header(f):
    """The header whose counts a source file's row carries: X.cpp / X.size.cpp -> X.h; None for a header."""
    stem = re.sub(r"(?:\.size)?\.cpp$", "", f)
    return stem + ".h" if stem != f else None


def merged_row(shape, f):
    """The file's shape row with its companion header's counts added (a class is one thing)."""
    row = shape.get(f)
    if row is None:
        return None
    h = shape.get(companion_header(f) or "")
    return row if h is None else {**row, **{k: row.get(k, 0) + h.get(k, 0) for k in RAW + STRICT}}


def dirt(row):
    return sum(row.get(k, 0) for k in RAW + STRICT)


def dirty_sources(shape, sources, root=ROOT, includes=False):
    """{source path: [the dirty files that make it dirty]} for the given .cpp paths: the .cpp itself and its companion
    header, which it owns. includes (a diagnostic, --dirty-includes) adds the other headers it directly includes (not
    headers those include). Infrastructure is never dirty."""
    out = {}
    for src in sources:
        if src.startswith(INFRA):
            continue
        causes = [f for f in (src, companion_header(src)) if f and f in shape and dirt(shape[f])]
        path = root / src
        if includes and path.is_file():
            for inc in INCLUDE_RE.findall(path.read_text(encoding="utf-8", errors="replace")):
                for base in (path.parent, root / "src"):
                    h = (base / inc).resolve()
                    if not h.is_file():
                        continue
                    if not h.is_relative_to(root.resolve()):
                        break
                    rel = h.relative_to(root.resolve()).as_posix()
                    if not rel.startswith(INFRA) and rel in shape and dirt(shape[rel]) and rel not in causes:
                        causes.append(rel)
                    break
        if causes:
            out[src] = causes
    return out


def label_dirty(g, dirty_objects):
    """Put a ("dirty", file) label, one per cause, on the nodes of a dirty object ({object index: [files]}). A shared
    definition is one unit with its associative EH and unwind sections, and is dirty only when every object carrying
    a copy is. Literal pools, synthetic hubs and compiler EH data never carry a label of their own: they are no
    source's shape (what reaches an associative section has already reached its parent)."""
    for v, oi in enumerate(g.obj):
        if (oi not in dirty_objects or v in g.synthetic or v in g.assoc_parent or g.is_literal(v)
                or g.section_of.get(v, "").startswith(EH_SECTIONS) or g.name[v].startswith(EH_NAMES)):
            continue
        copies = [n for s in g.external_names.get(v, ()) if len(g.defs.get(s, ())) > 1 for n in g.defs[s]]
        if not all(g.obj[n] in dirty_objects for n in copies):
            continue
        g.refs[v].update(("dirty", f) for f in dirty_objects[oi])


def indirect_targets(rows, done, funcs):
    """{function rva: {target rva: hits}} of observed indirect calls to game functions that are not ours yet."""
    out = defaultdict(Counter)
    for row in rows:
        if "function" not in row:  # a call site outside every known function
            continue
        for target, hits in row.get("targets", {}).items():
            if target in funcs and target not in done:
                out[int(row["function"], 16)][int(target, 16)] += hits
    return out


def virtual_inputs(db, funcs):
    """indirect_targets over db/indirect-calls.jsonl."""
    import status
    status.with_tail_calls(funcs)
    ours = {hex(r) for r, e in db.status.items() if e["status"] in ("verified", "replaced") or "absorbed_by" in e}
    done = tsdb.resolve_done(ours | {hex(r) for r in db.library}, funcs)
    return indirect_targets(tsdb.jsonl("indirect-calls.jsonl"), done, funcs)


def classify(verified, image_bits, dirty_bits, own_clean):
    """{rva: one of CLASSES}."""
    out = {}
    for r in verified:
        if image_bits[r] is None:
            out[r] = "unlocated"
        elif image_bits[r]:
            out[r] = "blocked"
        elif r in own_clean and not dirty_bits[r]:
            out[r] = "clean_image_free"
        else:
            out[r] = "image_free_dirty_dep"
    return out


def tally(funcs, own, verified, cls, own_clean, ready):
    """The byte (EA's own code, each byte once) and function counts of one set of verified RVAs (ints). The four
    classes add up to verified, and so do file_clean + dirty_file."""
    def hexed(rs):
        return {hex(r) for r in rs}

    out = {}

    def put(name, rvas, nbytes):
        out[name + "_bytes"], out[name + "_fns"] = nbytes, len(rvas & own)

    sets = [hexed(r for r in verified if cls[r] == c) for c in CLASSES]
    for name, rvas, nbytes in zip(CLASSES, sets, tsdb.nested_ea_bytes(funcs, own, *sets)):
        put(name, rvas, nbytes)
    free = sets[0] | sets[1]
    put("image_free", free, tsdb.ea_covered_bytes(funcs, own, free))
    clean = hexed(r for r in verified if r in own_clean)
    everything = hexed(verified)
    a, b = tsdb.nested_ea_bytes(funcs, own, clean, everything)
    put("file_clean", clean, a)
    put("dirty_file", everything - clean, b)
    put("verified", everything, a + b)
    for name, base in (("virtual_ready", sets[0]), ("image_free_virtual_ready", free)):
        rvas = base & hexed(ready)
        put(name, rvas, tsdb.ea_covered_bytes(funcs, own, rvas))
    return out


def missing_objects(tracked, objects):
    """The tracked sources ts2core compiles (src/**.cpp outside src/hook/, as CMakeLists.txt globs them) with no
    object: calls into them would read as library and count as image-free."""
    built = set()
    for p in objects:
        m = re.search(r"(?:^|/)(src/[^:]+)\.obj$", p.as_posix())
        if m:
            built.add(m.group(1).lower())
    return sorted(t for t in tracked if t.startswith("src/") and t.endswith(".cpp") and not t.startswith("src/hook/")
                  and t[:-4].lower() not in built)


def read_deps_log(path):
    """{object path (as the manifest spells it, '/'-separated, lower case): [dependency paths]} of a .ninja_deps file
    (the headers each object was compiled with, last record wins); {} when it is absent or of a format not known."""
    try:
        data = Path(path).read_bytes()
    except OSError:
        return {}
    if not data.startswith(b"# ninjadeps\n") or len(data) < 16:
        return {}
    version = struct.unpack_from("<i", data, 12)[0]
    if version not in (3, 4):
        return {}
    paths, deps, pos = [], {}, 16
    while pos + 4 <= len(data):
        head = struct.unpack_from("<I", data, pos)[0]
        size, is_deps = head & 0x7FFFFFFF, bool(head & 0x80000000)
        body = data[pos + 4:pos + 4 + size]
        if len(body) < size:
            break  # a truncated tail
        pos += 4 + size
        if is_deps:
            words = struct.unpack_from(f"<{size // 4}i", body)
            skip = 3 if version == 4 else 2  # output id and the mtime (two words from version 4)
            deps[words[0]] = list(words[skip:])
        else:
            paths.append(body[:size - 4].rstrip(b"\0").decode("utf-8", errors="replace"))
    out = {}
    for oid, ids in deps.items():
        if 0 <= oid < len(paths):
            out[paths[oid].replace("\\", "/").lower()] = [paths[i] for i in ids if 0 <= i < len(paths)]
    return out


def header_newer(build, objs, mtimes, source_root):
    """The files of the source tree that an object was compiled with (its .ninja_deps entry) and that changed after it,
    {file: newest}; headers outside the source tree (the toolchain, the build's own) are not compared."""
    log = read_deps_log(Path(build) / ".ninja_deps")
    root = str(source_root.resolve()).replace("\\", "/").lower().rstrip("/") + "/"
    newer = {}
    for p in objs:
        try:
            rel = p.resolve().relative_to(Path(build).resolve()).as_posix().lower()
        except ValueError:
            continue
        for dep in log.get(rel, ()):
            # relative entries ("../src/x.h") are against the build directory: resolve before comparing roots
            d = (Path(build) / dep).resolve()
            norm = str(d).replace("\\", "/").lower()
            if not norm.startswith(root) or norm.startswith(str(Path(build).resolve()).replace("\\", "/").lower() + "/"):
                continue
            try:
                if d.stat().st_mtime > mtimes[p]:
                    newer[d.relative_to(source_root.resolve()).as_posix()] = d.stat().st_mtime
            except (OSError, ValueError):
                newer.setdefault(dep, float("inf"))
    return newer


# src/hook/*.cpp that CMakeLists.txt does not compile into ts2hooks: registry.cpp is also a ts2hooktables source and
# slottrace.cpp joins ts2core when the recorder is on. The rest (trap_table.cpp, hooks.cpp, ...) is ts2hooks, which
# this graph never reads, so regenerating it must not make the measured objects stale.
HOOKS_TARGET_EXEMPT = {"registry.cpp", "slottrace.cpp"}


def measured_source(path):
    """Whether a tracked file is part of what the measured objects (ts2core, ts2hooktables, owned providers) are built
    from: everything under src/ except the ts2hooks-only files directly in src/hook/."""
    parts = path.replace("\\", "/").split("/")
    if len(parts) == 3 and parts[:2] == ["src", "hook"] and parts[2].endswith(".cpp"):
        return parts[2].lower() in HOOKS_TARGET_EXEMPT
    return True


def provenance(build, config, source_root, g):
    """Where the objects came from, whether a tracked source or a header an object was compiled with is newer than the
    object, and whether a source has no object at all."""
    objs = [(Path(p), kind) for p, kind in g.objects]
    mtimes = {p: p.stat().st_mtime for p, _ in objs}
    newest = max(mtimes.values(), default=0)
    try:
        tracked = subprocess.run(["git", "-C", str(source_root), "ls-files", "src", "standalone/owned_statics.cpp",
                                 "standalone/owned_graphics.cpp", "standalone/owned_statics/*.cpp"],
                                 capture_output=True, text=True, check=True).stdout.splitlines()
    except (OSError, subprocess.CalledProcessError):
        tracked = []
    source_time = {t: (source_root / t).stat().st_mtime for t in tracked
                   if measured_source(t) and (source_root / t).is_file()}
    by_lower = {t.lower(): t for t in source_time}
    newer = {t for t, m in source_time.items() if m > newest}
    for p, _ in objs:
        m = re.search(r"(?:^|/)((?:src|standalone)/[^:]+)\.obj$", p.as_posix())
        t = by_lower.get((m.group(1) + ".cpp").lower()) if m else None
        if t and source_time[t] > mtimes[p]:
            newer.add(t)
    missing = missing_objects(source_time, [p for p, kind in objs if kind == "core"])
    headers = header_newer(build, [p for p, _ in objs], mtimes, source_root)
    providers = sorted(p.parent.parent.parent.name[:-4] for p, kind in objs if kind == "owned"
                       and p.name.lower() == "owned_statics.obj" and p.parent.parent.parent.name.endswith(".dir"))
    owned_names = {p.name.lower() for p, kind in objs if kind == "owned"}
    missing_owned = [n for n in OWNED_PROVIDERS if n not in owned_names]
    stale_files = {**{t: source_time[t] for t in newer}, **headers}
    return {"build": str(build), "config": config, "source_root": str(source_root), "measured_root": str(ROOT),
            "objects": len(objs), "newest_object_mtime": int(newest), "owned_statics": bool(providers) or any(
                p.name.lower() == "owned_statics.obj" for p, _ in objs),
            "owned_providers": providers, "owned_graphics": "owned_graphics.obj" in owned_names,
            "missing_owned": missing_owned,
            "stale": bool(newer) or bool(headers) or bool(missing) or bool(g.absent) or not tracked,
            "missing_objects": len(missing), "missing_sources": missing[:5], "absent_objects": len(g.absent),
            "newer_sources": sorted(newer, key=lambda t: -source_time[t])[:5],
            "newer_headers": sorted(headers, key=lambda t: -headers[t])[:5],
            "stale_files": len(stale_files)}


def byte_measure(funcs, own):
    """rvas -> tsdb.ea_covered_bytes of them, quickly: only records that overlap another need the interval merge."""
    spans = sorted((int(h, 16), int(h, 16) + funcs[h]["size"], h) for h in own)
    overlapping, end, holder = set(), 0, None
    for start, stop, h in spans:
        if start < end:
            overlapping.update((h, holder))
        if stop > end:
            end, holder = stop, h

    def covered(rvas):
        hexed = [hex(r) for r in rvas]
        plain = sum(funcs[h]["size"] for h in hexed if h in own and h not in overlapping)
        return plain + tsdb.ea_covered_bytes(funcs, own, [h for h in hexed if h in overlapping])

    return covered


def attribute(bits, covered):
    """Per blocker index: 'any' (bytes of the functions whose closure reaches it) and 'only' (bytes of the functions
    it alone blocks, which become image-free once it goes). bits: {rva: bitset or None (not located)}; covered:
    rvas -> the unique bytes they cover (byte_measure)."""
    by_set = defaultdict(list)  # functions with the same blocker set share one walk over its bits
    for r, b in bits.items():
        if b:
            by_set[b].append(r)
    reach, alone = defaultdict(list), defaultdict(list)
    for b, rvas in by_set.items():
        idx = list(iter_bits(b))
        for i in idx:
            reach[i] += rvas
        if len(idx) == 1:
            alone[idx[0]] += rvas
    return ({i: covered(rs) for i, rs in reach.items()},
            defaultdict(int, {i: covered(rs) for i, rs in alone.items()}))


def blocker_rows(db, keys, anyb, only, users, limit):
    rows = []
    for i in sorted(anyb, key=lambda i: (-anyb[i], -only[i], keys[i]))[:limit]:
        kind, name, sz, st = db.describe(keys[i])
        nu, eg = users.get(keys[i], (0, ""))
        rows.append({"ref": keys[i][0], "rva": hex(keys[i][1]), "kind": kind, "size": sz, "status": st,
                     "name": name or f"(used by {nu} of ours, e.g. {eg[:60]})", "any": anyb[i], "only": only[i]})
    return rows


def label_rows(keys, anyb, only, limit, describe):
    order = sorted(anyb, key=lambda i: (-only[i], -anyb[i], keys[i]))[:limit]
    return [{**describe(keys[i]), "any": anyb[i], "only": only[i]} for i in order]


def measure(db, funcs, keys, verified, how, bits, shape, hits, users, top, lower=None):
    """Everything the report and --json show, from the closures over the labelled graph."""
    def part(kinds):
        mask = sum(1 << i for i, k in enumerate(keys) if k[0] in kinds)
        return {r: None if bits[r] is None else bits[r] & mask for r in verified}

    ibits, dbits, vbits = part(IMAGE_KINDS), part(("dirty",)), part(("virtual",))
    library = tsdb.library_rvas()
    own = tsdb.ea_own_rvas(funcs, library, tsdb.third_party_entries(library))
    own_clean = set()
    for r in verified:
        row = merged_row(shape, entry_source(db.status[r]))
        if row is not None and not dirt(row):
            own_clean.add(r)
    cls = classify(verified, ibits, dbits, own_clean)
    ready = {r for r in verified if vbits[r] == 0}
    out = {"metric_version": METRIC_VERSION, **tally(funcs, own, verified, cls, own_clean, ready)}
    located = [r for r in verified if bits[r] is not None]
    out["located_bytes"] = tsdb.ea_covered_bytes(funcs, own, {hex(r) for r in located})
    out["located_by"] = dict(Counter(how[r] for r in located if hex(r) in own))
    if lower is not None:
        out["image_free_lower_bytes"] = tsdb.ea_covered_bytes(funcs, own, {hex(r) for r in located if not lower[r]})
    out["unknown_markers"] = sum(row.get("unknown", 0) for p, row in shape.items() if not p.startswith(INFRA))

    by_sub = defaultdict(list)
    for r in verified:
        by_sub[db.subsystem.get(r, "unassigned")].append(r)
    subs = {name: tally(funcs, own, rs, cls, own_clean, ready) for name, rs in by_sub.items()}
    out["subsystems"] = {n: t for n, t in sorted(subs.items()) if t["verified_bytes"]}
    totals = defaultdict(set)  # every subsystem's EA code, verified or not: the denominator of its percentages
    for h in own:
        totals[db.subsystem.get(int(h, 16), "unassigned")].add(h)
    out["subsystem_totals"] = {n: tsdb.ea_covered_bytes(funcs, own, hs) for n, hs in sorted(totals.items())}

    covered = byte_measure(funcs, own)
    anyb, only = attribute(ibits, covered)
    out["link_blockers"] = blocker_rows(db, keys, anyb, only, users, top)
    out["link_blocker_count"] = len(anyb)
    anyb, only = attribute({r: dbits[r] for r in verified if cls[r] == "image_free_dirty_dep"}, covered)
    out["dirty_blockers"] = label_rows(keys, anyb, only, top, lambda k: {"file": k[1]})
    anyb, only = attribute({r: vbits[r] for r in verified if cls[r] in CLASSES[:2]}, covered)
    traced = Counter()
    for r in located:
        traced.update(hits.get(r, {}))
    out["virtual_blockers"] = label_rows(keys, anyb, only, top,
                                         lambda k: {"rva": hex(k[1]), "name": db.fname(k[1]), "hits": traced[k[1]]})
    codes = {"clean_image_free": "c", "image_free_dirty_dep": "d", "unlocated": "u"}
    marked = defaultdict(list)
    for r in verified:
        code = codes.get(cls[r]) or ("f" if cls[r] == "blocked" and r in own_clean else "v")
        marked[code].append(hex(r))
    out["map"] = dict(marked)
    out["_classes"] = cls
    return out


def report(m, top):
    """The text report of measure()'s result."""
    v = m["verified_bytes"]

    def row(label, key):
        print(f"  {label:36} {m[key + '_bytes']:11,} B {m[key + '_fns']:7,} functions "
              f"{100 * m[key + '_bytes'] / v if v else 0:5.1f}% of verified")

    print("image-free indicator (tools/imagefree.py): EA's own verified code, each byte once")
    row("verified", "verified")
    print(f"  {'located in our objects':36} {m['located_bytes']:11,} B "
          f"({', '.join(f'{n:,} by {k}' for k, n in m['located_by'].items())})")
    row("CLEAN & IMAGE-FREE", "clean_image_free")
    row("image-free, dirty dependency", "image_free_dirty_dep")
    row("image-free (all)", "image_free")
    row("blocked (image references)", "blocked")
    row("unlocated", "unlocated")
    row("file-clean", "file_clean")
    row("dirty file", "dirty_file")
    print("  overlays (they overlap the classes above): no observed unresolved indirect calls; only traced, located")
    print("  callers count, so calls never observed are unknown")
    row("  of clean & image-free", "virtual_ready")
    row("  of image-free", "image_free_virtual_ready")
    if "image_free_lower_bytes" in m:
        print(f"  lower bound, members also reaching their class's vtable: image-free {m['image_free_lower_bytes']:,} B")
    print(f"  UNKNOWN markers in src/: {m['unknown_markers']:,}")
    print(f"\n  {'subsystem':20} {'verified B':>11} {'clean+free':>11} {'file-clean':>11} {'image-free':>11} "
          f"{'blocked':>11} {'unlocated':>11}")
    for name, t in sorted(m["subsystems"].items(), key=lambda kv: -kv[1]["verified_bytes"]):
        print(f"  {name:20} {t['verified_bytes']:11,} {t['clean_image_free_bytes']:11,} {t['file_clean_bytes']:11,} "
              f"{t['image_free_bytes']:11,} {t['blocked_bytes']:11,} {t['unlocated_bytes']:11,}")
    print(f"\n  top link blockers ({len(m['link_blockers'])} of {m['link_blocker_count']}; 'any': bytes reaching it,"
          f" 'only': bytes it alone blocks)")
    for b in m["link_blockers"]:
        print(f"  {b['any']:9,} {b['only']:8,}  {b['ref']:8} {b['rva']:>9} {b['kind']:9} {b['name'][:70]}")
    print("\n  top dirty-shape dependencies (image-free code they keep from being clean)")
    for b in m["dirty_blockers"][:min(top, 15)]:
        print(f"  {b['any']:9,} {b['only']:8,}  {b['file']}")
    print("\n  top observed virtual blockers (image-free code reaching a caller of an unimplemented target)")
    for b in m["virtual_blockers"][:min(top, 15)]:
        print(f"  {b['any']:9,} {b['only']:8,}  {b['rva']:>9} {b['hits']:11,} hits  {b['name'][:70]}")
    print()
    print(CAVEATS)


def compare(summary, last):
    """The "against the previous run" line."""
    if not last.exists():
        print(f"\nagainst the previous run: none at {last} (this run is the baseline)")
        return
    before = json.loads(last.read_text())
    bf, nf = set(before["free_rvas"]), set(summary["free_rvas"])
    gone = set(before["blockers"]) - set(summary["blockers"])
    new = set(summary["blockers"]) - set(before["blockers"])
    print(f"\nagainst the previous run ({last}): image-free {before['free']:,} -> {summary['free']:,} bytes"
          f" (verified {before['verified']:,} -> {summary['verified']:,}); {len(nf - bf)} functions newly image-free,"
          f" {len(bf - nf)} no longer; blockers {len(before['blockers'])} -> {len(summary['blockers'])}"
          f" ({len(gone)} gone, {len(new)} new)")
    for label, ks in (("gone", gone), ("new", new)):
        src = before if label == "gone" else summary
        for k in sorted(ks, key=lambda k: -src["blockers"][k][0])[:5]:
            print(f"  {label:4} {k} ({src['blockers'][k][0]:,} bytes reached it)")


def path_to(g, starts, key):
    """A shortest reference chain from the start nodes to a node holding `key`, as node names."""
    prev = {s: None for s in starts}
    q = deque(starts)
    while q:
        v = q.popleft()
        if key in g.refs[v]:
            chain = []
            while v is not None:
                if g.obj[v] >= 0:  # not a hub over a name's copies
                    chain.append(f"{g.name[v]} [{Path(g.objects[g.obj[v]][0]).name}]")
                v = prev[v]
            return chain[::-1]
        for w in g.edges[v]:
            if w not in prev:
                prev[w] = v
                q.append(w)
    return []


def show_rvas(g, db, keys, rvas, roots, how, bits):
    for r in rvas:
        print(f"\n{r:#x} {db.fname(r)} ({db.size(r)} B, {db.status.get(r, {}).get('status', 'no status')}): "
              f"{how.get(r, 'not verified')}")
        if r not in roots:
            continue
        for n in sorted(roots[r])[:4]:
            print(f"  ours: {g.name[n]} [{Path(g.objects[g.obj[n]][0]).name}]")
        b = [i for i in iter_bits(bits[r]) if keys[i][0] in IMAGE_KINDS]
        print(f"  {'IMAGE-FREE' if not b else f'blocked by {len(b)} image reference(s)'}")
        for i in b[:12]:
            kind, name, sz, st = db.describe(keys[i])
            print(f"   - {keys[i][0]} {keys[i][1]:#x} {kind} {name[:60]} ({st})")
            for step in path_to(g, list(roots[r]), keys[i]):
                print(f"       {step[:150]}")


def check_program(g, db, build, config, program, roots, bits, keys, comp_bits):
    """--program: the model against a linked program's map and noimage's reading of it."""
    mp = Path(build) / config / f"{program}.map"
    if not mp.exists():
        print(f"\nprogram {program}: no map at {mp} (Invoke-Build {program})")
        return 1
    tmp = tempfile.TemporaryDirectory()  # the build tree is only read
    out = Path(tmp.name) / f"{program}.noimage.jsonl"
    dirs = [str(tsdb.object_dir(build, t, config)) for t in ("ts2core", program)]
    subprocess.run([sys.executable, "-I", str(ROOT / "tools/noimage.py"), str(mp), *dirs, "--no-save", "--json",
                    str(out)], check=True, capture_output=True)
    nrefs = [json.loads(l) for l in out.read_text().splitlines() if l.strip()]
    tmp.cleanup()
    theirs = {("original" if r["ref"] == "original" else "address", int(r["rva"], 16)) for r in nrefs}
    owners = {u.split(":", 1)[1] for r in nrefs for u in r["users"]}
    linked = {name for name, obj in noimage.MAP_LINE.findall(mp.read_text(errors="replace"))}
    ext = {n for n in g.defs}
    image = sum(1 << i for i, k in enumerate(keys) if k[0] in IMAGE_KINDS)
    # a root with several of our functions (a folded original body): the ones the program links
    linked_roots = {r: [n for n in ns if g.name[n] in linked] for r, ns in roots.items()}
    in_prog = [r for r in roots if linked_roots[r]]
    extra_refs, over, missed = defaultdict(list), defaultdict(list), []
    pbits = {}
    for r in in_prog:
        b = 0
        for n in linked_roots[r]:
            b |= comp_bits[n] & image
        pbits[r] = b
        for i in iter_bits(b):
            k = keys[i]
            k2 = ("address", k[1]) if k[0] == "owned" else k
            if k2 not in theirs:
                extra_refs[k].append(r)
        if any(g.name[n] in owners for n in roots[r]) and not bits[r]:
            missed.append(r)
    came = {}  # one search from all of them; each node credited to the first root that reaches it
    q = deque()
    for r in in_prog:
        for n in linked_roots[r]:
            if n not in came:
                came[n] = r
                q.append(n)
    while q:
        v = q.popleft()
        nm = g.name[v]
        if nm in ext and nm not in linked and g.obj[v] >= 0 and g.objects[g.obj[v]][1] == "core":
            over[nm].append(came[v])
        for w in g.edges[v]:
            if w not in came:
                came[w] = came[v]
                q.append(w)
    free = sum(1 for r in in_prog if not pbits[r])
    print(f"\nprogram {program}: noimage finds {len(theirs)} image reference(s); it links {len(in_prog)} verified"
          f" functions, {free} image-free here ({sum(db.size(r) for r in in_prog if not pbits[r]):,} bytes)")
    print(f"  references our closures reach that the program lacks: {len(extra_refs)}"
          + "".join(f"\n    {k[0]} {k[1]:#x} <- {', '.join(hex(r) for r in v[:4])}" for k, v in
                    sorted(extra_refs.items())[:10]))
    folded = {n for n in over if n.startswith("??$") or "@std@@" in n}  # /OPT:ICF folds most of these away
    rest = sorted(n for n in over if n not in folded)
    print(f"  external symbols our closures reach that the program's map doesn't name: {len(over)}"
          f" ({len(folded)} templates and STL, which /OPT:ICF folds under another name; the others:)"
          + "".join(f"\n    {n[:100]} <- {over[n][0]:#x}" for n in rest[:12]))
    print(f"  noimage owners we call image-free: {len(missed)}"
          + "".join(f"\n    {r:#x} {db.fname(r)}" for r in missed[:10]))
    return 1 if extra_refs or missed else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--build", help="build tree (default: the main checkout's build/)")
    ap.add_argument("--config", default="Release")
    ap.add_argument("--top", type=int, default=30, help="blockers to list (default 30)")
    ap.add_argument("--json", nargs="?", const="-", help="print the result as JSON (or write it to this file)")
    ap.add_argument("--no-save", action="store_true", help="don't save this run as the previous one")
    ap.add_argument("--rva", nargs="+", default=[], help="show mapping, verdict and reference paths for these RVAs")
    ap.add_argument("--program", action="append", default=[],
                    help="check the model against a linked program's map (repeatable)")
    ap.add_argument("--no-lower", action="store_true",
                    help="skip the lower bound (member functions tied to their class's vtables; never in --json)")
    ap.add_argument("--allow-stale", action="store_true", help="don't warn about objects older than their sources")
    ap.add_argument("--dirty-includes", action="store_true",
                    help="diagnostic: also count an object dirty for a dirty header it directly includes")
    args = ap.parse_args()
    if args.json == "-" and (args.program or args.rva):
        ap.error("--json to stdout cannot be combined with --program or --rva")
    t0 = time.time()
    quiet = args.json == "-"
    build = Path(args.build) if args.build else tsdb.main_root() / "build"
    g = build_graph(build, args.config)
    source_root = build.parent if (build.parent / "src").is_dir() else ROOT
    prov = provenance(build, args.config, source_root, g)
    prov["explicit_build"] = bool(args.build)
    if not args.allow_stale and (prov["stale"] or not prov["owned_statics"] or prov["missing_owned"]):
        print(f"imagefree: WARNING: the objects under {build} are {'STALE' if prov['stale'] else 'incomplete'}"
              f" (owned_statics: {prov['owned_statics']}; missing providers: {', '.join(prov['missing_owned']) or '-'}; newer sources: {', '.join(prov['newer_sources']) or '-'};"
              f" newer headers: {', '.join(prov['newer_headers']) or '-'}; objects missing: {prov['absent_objects']};"
              f" sources with no object: {prov['missing_objects']} {', '.join(prov['missing_sources'])})."
              " Rebuild (Invoke-Build ts2host, render_object) before trusting these figures.", file=sys.stderr)
    db = Db()
    funcs = {f["rva"]: f for f in tsdb.functions()}
    located = locate(g, db)
    verified, roots, how = located
    users = direct_users(g)
    shape = shape_rows()
    core = [(oi, p) for oi, (_, kind) in enumerate(g.objects) if kind == "core" and (p := path_of(g, oi))]
    by_dirty = dirty_sources(shape, [p for _, p in core], includes=args.dirty_includes)
    label_dirty(g, {oi: by_dirty[p] for oi, p in core if p in by_dirty})
    hits = virtual_inputs(db, funcs)
    for r, nodes in roots.items():
        for target in hits.get(r, ()):
            for n in nodes:
                g.refs[n].add(("virtual", target))
    comp_bits, keys = closures(g)
    bits = analyse(g, db, comp_bits, located)[3]
    image = sum(1 << i for i, k in enumerate(keys) if k[0] in IMAGE_KINDS)
    lower = None
    if not args.no_lower and not args.json:
        added = g.add_class_edges()
        low_bits, _ = closures(g)
        lower = {r: any(low_bits[n] & image for n in ns) for r, ns in roots.items()}
        g.remove_edges(added)  # the rest (program checks, paths) is of the static model
        del low_bits
    m = measure(db, funcs, keys, verified, how, bits, shape, hits, users, args.top, lower)
    cls = m.pop("_classes")
    m["provenance"] = prov
    ibits = {r: None if b is None else b & image for r, b in bits.items()}
    rc = 0
    if not quiet:
        report(m, args.top)
    for p in args.program:
        rc |= check_program(g, db, build, args.config, p, roots, ibits, keys, comp_bits)
    if args.rva:
        show_rvas(g, db, keys, [int(r, 16) for r in args.rva], roots, how, ibits)
    last = ROOT / "build" / "imagefree.last.json"
    summary = {"free": m["image_free_bytes"], "verified": m["verified_bytes"],
               "free_rvas": sorted(hex(r) for r, c in cls.items() if c in CLASSES[:2]),
               "blockers": {f"{b['ref']}:{b['rva']}": [b["any"], b["only"]] for b in m["link_blockers"]}}
    if quiet:
        print(json.dumps(m))
    else:
        compare(summary, last)
        if args.json:
            Path(args.json).write_text(json.dumps(m), encoding="utf-8")
    if not args.no_save:
        last.parent.mkdir(exist_ok=True)
        last.write_text(json.dumps(summary))
    if not quiet:
        print(f"\n({len(g.objects)} objects, {len(g.obj):,} nodes, {len(keys):,} distinct references and labels;"
              f" build {build}; {time.time() - t0:.1f} s)")
    return rc


if __name__ == "__main__":
    sys.exit(main())
