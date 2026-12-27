"""What is left to do that still runs in OUR build: every function without a finished status, classified LIVE, DEAD or
UNKNOWN by reachability from the roots of our build (lane 261126x, 2026-11-26). A planning tool: it answers "which undone
bodies are real work" before a lane is launched, and it nominates candidates for the `recorded dead` column. It is never
evidence on its own: a dead proof is callers.py's cut plus the trap (docs/verification.md, "Recorded dead").

Usage: tools/py -I tools/liveleft.py [--subsystem a,b] [--range 0xA-0xB] [--class NAME] [--rva 0x..,0x..]
                                     [--verdict LIVE|DEAD|UNKNOWN] [--rows] [--json] [--min-size N] [--no-binary]
  (no filter: the whole image's summary). --rows lists each row: verdict, size, rva, subsystem, class or ~owner,
  ran (in the reference coverage runs, docs/coverage.md), name, and why (LIVE: who reaches it; DEAD: a hint;
  UNKNOWN: what keeps it open). --class matches the class or ~owner guess (substring, case-insensitive).

Undone: status not verified / replaced / trace-verified / absorbed_by; not library (tsdb.library_rvas); not third-party;
not a leaf under 5 B; not a jump stub whose final target is done (tsdb.resolve_done); not a fused vtordisp record (a
done status entry inside its first 16 bytes). shared_vf_* bodies are classified too and marked "shared".

The model. A function's original body RUNS when something running reaches it and it is not hooked (src/hook/tables)
and not replaced through its callers (status ours with "in_effect": "callers", or absorbed_by: the trap stops it).
Reached means:
  roots    the PE entry and exports; the XC initialiser table's slots (the CRT's _initterm runs them); every original
           our code names (src/ OriginalFunction / OriginalAddress / hex literals outside src/hook, GameAddress, the
           status entries' original_calls), the host names (host/*.cpp hex literals) or our built host holds
           (tools/ourrefs.py binary scan, as callers.py Db does), and every vtable, static object or declared data
           table our code holds;
  edges    from a running body: its call edges (db/functions.jsonl callees, db/tail-calls.jsonl), its rel32 branches
           decoded as instructions, and every relocated word inside it: a function start (address taken: a callback,
           a thread proc), a vtable (stored: objects carry it), a constant-initialised static object
           (callers.static_objects), a declared data table (db/data-tables.jsonl), an EH FuncInfo record, or other
           data (a guessed table: the words from that address up to the next referenced address, at most 4 KB);
           from a carried vtable, a live static object or table: every function its slots hold. Code outside any
           known function (EH handler stubs, unwind and catch funclets) is split into chunks at the relocated
           addresses that point into it (at most 512 B each); a chunk is reached like a function, and its branches
           count when they decode as instructions. EH FuncInfo records (magic 0x1993052x) are parsed exactly: the
           record reaches its unwind actions and catch handlers, so a destructor called only from the unwind
           funclets of dead functions is dead too.
LIVE is reached from the strong roots over these edges. Then a second, weaker pass adds as roots the relocated words
the analysis cannot attribute (code outside any chunk, data with no referenced address in the 4 KB before it), data
addresses our code names, and rel32 byte matches that do not decode as instructions; its guessed tables span the whole
4 KB from a reached address (across later referenced addresses): what that pass reaches beyond LIVE is UNKNOWN.
A row neither pass reaches is checked one by one against callers.py's own reference finder (Checker.references: rel32
and rel8 branches, relocations, PE, src/, host/, our binary): it is DEAD only when it has at least one reference and
every one is code of a body that does not run, code in a chunk neither pass reaches, a slot of a vtable no running
code stores and our code doesn't hold, a word of an unreached EH record, or a data word inside the 4 KB window of a
referenced address the weak pass never reaches. Any other reference (src/host/PE, a reached table or window, an
unconfirmed byte match in running code, data with nothing referenced before it, none at all) makes it UNKNOWN.

Limits: addresses computed at run time (base + offset, lookups by name, GetProcAddress-style tables) and vtable
pointers copied at run time from game objects into ours are unseen, as in callers.py; a carried vtable makes every
slot LIVE whether or not anything calls it; data reached only by an address computed from a table more than 4 KB
before it is unseen. Hooks are taken as installed (the default build); hooks an ini switch turns off are not
modelled. The binary scan reads the main checkout's build/Release/ts2host.exe: when it is older than src/, hex
literals in src/ stand in (conservative: more LIVE). About two minutes for the whole image.
"""
import argparse
import bisect
import json
import re
import struct
import sys
import time
from collections import defaultdict, deque
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import callers  # noqa: E402
import coverage  # noqa: E402
import tsdb  # noqa: E402

DONE = ("verified", "replaced", "trace-verified")
BLOB_MAX = 0x1000
X_MAX = 0x200  # longest outside-code chunk (EH handler stub or funclet) taken to belong to one entry
LIB_CALLEE_NAMES = re.compile(r"operator new|operator delete|_Xlength_error|_Xout_of_range|_Xbad_alloc|memmove|memcpy|"
                              r"memset|_invalid_parameter|free|malloc|_CxxThrowException|__security_check_cookie")


def h(x):
    return f"{x:#x}"


class Analysis:
    def __init__(self, binary=None, runs=True, quiet=False):
        t0 = time.time()
        say = (lambda *a: None) if quiet else (lambda *a: print(*a, file=sys.stderr))
        self.facts = F = coverage.Facts()
        self.image = img = callers.Image()
        if binary is None:
            exe = tsdb.main_root() / "build/Release/ts2host.exe"
            binary = exe if exe.exists() else False
        self.db = db = callers.Db(binary=binary, image=img, funcs=tsdb.shared_functions())
        self.binary_note = db.binary_note
        self.chk = callers.Checker(img, db)
        say(f"(liveleft: db loaded {time.time() - t0:.0f}s)")
        self.funcs = db.funcs  # int -> row
        self.starts = db.starts
        self.status = {int(r, 16): e for r, e in F.status.items()}
        self.library = {int(r, 16) for r in F.library}
        self.third = {int(r, 16) for r, s in F.subsystem.items() if s == "third-party"}
        self.shared = {int(n["rva"], 16) for n in tsdb.jsonl("names.jsonl") if n["name"].startswith("shared_vf_")}
        self.hooked = db.hooked
        relocs = img.relocations()
        self.reloc_at = {}  # site -> value
        for value, sites in relocs.items():
            for s in sites:
                self.reloc_at[s] = value
        self.reloc_sites = sorted(self.reloc_at)
        self.data_targets = sorted(v for v in relocs if self._is_data(v))
        self.executed = set()
        if runs:
            try:
                paths = coverage.resolve_runs([], quiet=True)
                self.executed = {int(r, 16) for r in coverage.load_runs(paths)["executed"]}
            except SystemExit:
                pass
        say(f"(liveleft: edges...)")
        self._edges()
        say(f"(liveleft: edges {time.time() - t0:.0f}s; passes...)")
        self._passes()
        self._undone()
        say(f"(liveleft: classified {time.time() - t0:.0f}s)")

    # ---- facts -------------------------------------------------------------------------------------------------
    def _is_data(self, v):
        sec = self.image.section_of(v)
        if sec is None:
            return False
        for name, start, size, ex, _ in self.image.sections:
            if start <= v < start + size:
                return not ex and self.db.vtable_at(v) is None and self.db.function_at(v) is None
        return False

    def runs_body(self, f):
        """The original body runs when reached: not hooked, not replaced through its callers, not absorbed."""
        if f in self.hooked:
            return False
        e = self.status.get(f, {})
        if e.get("absorbed_by"):
            return False
        if e.get("in_effect") == "callers" and e.get("status") in tsdb.OURS:
            return False
        return True

    def _is_exec(self, v):
        return any(s <= v < s + z and e for _, s, z, e, _ in self.image.sections)

    def _outside_entries(self):
        """Entry points into code outside any known function: relocated values there (EH handler stubs, unwind and
        catch funclets, which the FuncInfo tables point at)."""
        starts = sorted(self.funcs)
        self._fstarts = starts
        self.x_entries = sorted(v for v in set(self.reloc_at.values())
                                if v not in self.funcs and self._is_exec(v) and self.db.function_at(v) is None)
        self._x_set = set(self.x_entries)

    def x_at(self, site):
        """The outside-code chunk a site sits in: the nearest entry at or before it, at most X_MAX before, with no
        function start in between; None when there is none (the site stays a weak root)."""
        i = bisect.bisect_right(self.x_entries, site) - 1
        if i < 0 or site - self.x_entries[i] >= X_MAX:
            return None
        e = self.x_entries[i]
        j = bisect.bisect_right(self._fstarts, e)
        if j < len(self._fstarts) and self._fstarts[j] <= site:
            return None
        return e

    def _eh_tables(self):
        """MSVC C++ EH FuncInfo records (magic 0x1993052x) among the referenced data addresses, parsed exactly:
        ("eh", FuncInfo) -> every unwind action and catch handler it holds. The words of the FuncInfo, its unwind
        map, try-block map and handler arrays belong to that node, not to the guessed tables around them."""
        img = self.image
        self.eh, self.eh_site = {}, {}  # FuncInfo -> [targets]; word site -> FuncInfo
        for v in self.data_targets:
            raw = img.bytes_at(v, 20)
            if len(raw) < 20:
                continue
            magic, max_state, _, n_try, _ = struct.unpack("<5I", raw)
            if magic not in (0x19930520, 0x19930521, 0x19930522) or max_state > 0x4000 or n_try > 0x400:
                continue
            words = list(range(v, v + 36, 4))
            targets = []
            unwind = self.reloc_at.get(v + 8)
            if unwind is not None:
                for k in range(max_state):
                    words += [unwind + 8 * k, unwind + 8 * k + 4]
                    a = self.reloc_at.get(unwind + 8 * k + 4)
                    if a is not None:
                        targets.append(a)
            trymap = self.reloc_at.get(v + 16)
            if trymap is not None:
                for k in range(n_try):
                    e = trymap + 20 * k
                    words += list(range(e, e + 20, 4))
                    n_catch = struct.unpack("<I", img.bytes_at(e + 12, 4) or bytes(4))[0]
                    arr = self.reloc_at.get(e + 16)
                    if arr is None or n_catch > 0x100:
                        continue
                    for c in range(n_catch):
                        words += list(range(arr + 16 * c, arr + 16 * c + 16, 4))
                        a = self.reloc_at.get(arr + 16 * c + 12)
                        if a is not None:
                            targets.append(a)
            self.eh[v] = targets
            for w in words:
                self.eh_site.setdefault(w, v)

    def x_instructions(self, e):
        """Instruction starts of an outside-code chunk, decoded linearly from its entry to the next entry or
        function start (at most X_MAX)."""
        if not hasattr(self, "_xdec"):
            import capstone
            self._xdec, self._md = {}, capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
            self._md.skipdata = True
        if e not in self._xdec:
            i = bisect.bisect_right(self.x_entries, e)
            j = bisect.bisect_right(self._fstarts, e)
            end = min(e + X_MAX, self.x_entries[i] if i < len(self.x_entries) else e + X_MAX,
                      self._fstarts[j] if j < len(self._fstarts) else e + X_MAX)
            self._xdec[e] = {a for a, *_ in self._md.disasm_lite(self.image.bytes_at(e, end - e), e)}
        return self._xdec[e]

    def node_of(self, v):
        """The node an address reached from code or our build stands for: ('f', start) / ('vt', start) /
        ('obj', base) / ('tab', start) / ('x', outside-code entry) / ('blob', addr) / None."""
        if v in self.funcs:
            return ("f", v)
        if v in self._x_set:
            return ("x", v)
        vt = self.db.vtable_at(v)
        if vt:
            return ("vt", vt[0])
        o = self._obj_at(v)
        if o is not None:
            return ("obj", o)
        t = self._table_at(v)
        if t is not None:
            return ("tab", t)
        if v in self.eh:
            return ("eh", v)
        if self._is_data(v):
            return ("blob", v)
        return None

    def _statics(self):
        if not hasattr(self, "_st"):
            self._st = callers.static_objects(self.image, self.db)
            self._obj_ranges = sorted((b, e, vt) for vt, b, e in self._st.values())
            self._obj_vts = defaultdict(set)
            for vt, b, e in self._st.values():
                self._obj_vts[b].add(vt)
            tables, _ = callers.data_tables(self.image, self.db)
            self._tabs = sorted((t.start, t.end, t) for t in tables)
        return self._st

    def _obj_at(self, v):
        self._statics()
        i = bisect.bisect_right(self._obj_ranges, (v, float("inf"))) - 1
        if i >= 0 and self._obj_ranges[i][0] <= v < self._obj_ranges[i][1]:
            return self._obj_ranges[i][0]
        return None

    def _table_at(self, v):
        self._statics()
        for s, e, t in self._tabs:
            if s <= v < e:
                return s
        return None

    def _sites_in(self, a, b):
        i = bisect.bisect_left(self.reloc_sites, a)
        while i < len(self.reloc_sites) and self.reloc_sites[i] < b:
            yield self.reloc_sites[i]
            i += 1

    # ---- edges -------------------------------------------------------------------------------------------------
    def _edges(self):
        db, img = self.db, self.image
        self.out = defaultdict(set)  # node -> {(node, strong)}
        for r, f in self.funcs.items():
            for c in f.get("callees", []):
                if c.startswith("0x") and int(c, 16) in self.funcs:
                    self.out[("f", r)].add((("f", int(c, 16)), True))
        for e in tsdb.jsonl("tail-calls.jsonl"):
            for t in e["targets"]:
                if int(t, 16) in self.funcs:
                    self.out[("f", int(e["rva"], 16))].add((("f", int(t, 16)), True))
        # rel32 branch patterns to function starts, confirmed by decoding the function holding them
        img.branch_sites([])
        self._outside_entries()
        self.outside_code = defaultdict(set)  # target -> sites in code outside any function and any chunk (weak roots)
        for dest, sites in img._branches.items():
            if dest not in self.funcs:
                continue
            for site, kind in sites:
                owner = db.function_at(site)
                if owner is None:
                    x = self.x_at(site)
                    if x is None:
                        self.outside_code[dest].add(site)
                    else:  # a funclet or handler stub: strong when the site decodes as an instruction
                        self.out[("x", x)].add((("f", dest), site in self.x_instructions(x)))
                    continue
                if owner == dest:
                    continue
                strong = site in self.chk.instruction_starts(owner)
                self.out[("f", owner)].add((("f", dest), strong))
        # relocated words: inside functions, vtables, static objects, tables, other data
        self.weak_roots = set()
        self._eh_tables()
        for fi, targets in self.eh.items():
            for a in targets:
                node = self.node_of(a)
                if node:
                    self.out[("eh", fi)].add((node, True))
        for site, value in self.reloc_at.items():
            if site in self.eh_site:
                continue
            node = self.node_of(value)
            if node is None:
                continue
            owner = db.function_at(site)
            vt = db.vtable_at(site)
            if vt:
                self.out[("vt", vt[0])].add((node, True))
            elif owner is not None:
                self.out[("f", owner)].add((node, True))
            else:
                o = self._obj_at(site)
                t = self._table_at(site)
                if t is not None:
                    self.out[("tab", t)].add((node, True))
                elif o is not None:
                    self.out[("obj", o)].add((node, True))
                else:
                    sec = img.section_of(site)
                    if self._is_exec(site):
                        x = self.x_at(site)
                        if x is not None:
                            self.out[("x", x)].add((node, True))
                        else:
                            self.weak_roots.add((node, f"code outside any function at {site:#x}"))
                    elif self.head_before(site) is None:
                        self.weak_roots.add((node, f"data word at {site:#x} ({sec}), no referenced address before it"))
        for dest, sites in self.outside_code.items():
            self.weak_roots.add((("f", dest), f"branch in code outside any function at {min(sites):#x}"))
        # static objects carry their vtables
        for site, (vt, base, end) in self._statics().items():
            self.out[("obj", base)].add((("vt", vt), True))

    def head_before(self, site):
        """The nearest referenced data address at or before a data word, at most BLOB_MAX before it, with no vtable
        or function between: the guessed table the weak pass attributes the word to."""
        i = bisect.bisect_right(self.data_targets, site) - 1
        if i < 0 or site - self.data_targets[i] >= BLOB_MAX:
            return None
        if not hasattr(self, "_barrier"):  # per relocated word: the last vtable / code word at or before it
            self._barrier, last = [], -1
            for s in self.reloc_sites:
                if self.db.vtable_at(s) or self.db.function_at(s) is not None or self._is_exec(s):
                    last = s
                self._barrier.append(last)
        k = bisect.bisect_right(self.reloc_sites, site) - 1
        if k >= 0 and self._barrier[k] >= self.data_targets[i]:
            return None  # window_words from that address would stop before this word
        return self.data_targets[i]

    def window_words(self, a):
        """The weak pass's guessed table at a: every relocated word in the BLOB_MAX bytes from a (across later
        referenced addresses), up to a vtable or a function."""
        for s in self._sites_in(a, a + BLOB_MAX):
            if self.db.vtable_at(s) or self.db.function_at(s) is not None or self._is_exec(s):
                break
            if s not in self.eh_site:
                yield s

    def blob_words(self, a):
        """The relocated words of a guessed data table at a: up to the next referenced data address (BLOB_MAX)."""
        i = bisect.bisect_right(self.data_targets, a)
        end = self.data_targets[i] if i < len(self.data_targets) else a + BLOB_MAX
        end = min(end, a + BLOB_MAX)
        for s in self._sites_in(a, end):
            if self.db.vtable_at(s) or self.db.function_at(s) is not None:
                break
            node = self.node_of(self.reloc_at[s])
            if node:
                yield s, node

    def roots(self):
        """[(node, why)]: what our build starts from."""
        db, img = self.db, self.image
        out = [(("f", img.entry), "the PE entry point")]
        out += [(("f", r), f"export {n}") for n, r in img.exports if r in self.funcs]
        for s in self._sites_in(*callers.XC_TABLE):
            v = self.reloc_at[s]
            if v in self.funcs:
                out.append((("f", v), f"XC initialiser slot {s:#x}"))

        self.data_roots = []

        def add(v, why):
            node = self.node_of(v)
            if node and node[0] != "blob":
                out.append((node, why))
            elif node:  # data our code names: a weak root (the table's extent is a guess)
                self.data_roots.append((node, why))

        for v, refs in db.src_refs.items():
            p, l, how = refs[0]
            add(v, f"src {p}:{l} ({how})")
        for v, refs in db.game_address_uses.items():
            add(v, f"src {refs[0][0]}:{refs[0][1]} (GameAddress)")
        for v, files in db.host_refs.items():
            add(v, f"host {sorted(files)[0]}")
        for v, where in db.bin_refs.items():
            add(v, "our binary holds its address")
        for v, where in db.vtable_uses.items():
            out.append((("vt", v), f"our code holds the vtable ({where[0][:70]})"))
        for v, where in getattr(db, "object_uses", {}).items():
            add(v, "our binary holds the static object / table")
        for r, e in self.status.items():
            for c in e.get("original_calls", []):
                add(int(c, 16), f"original_calls of {r:#x}")
        return out

    def _walk(self, roots, weak):
        """{node: (predecessor node or None, why)} reached from roots, following strong edges (and weak ones too)."""
        seen = {}
        q = deque()
        for node, why in roots:
            if node not in seen:
                seen[node] = (None, why)
                q.append(node)
        while q:
            n = q.popleft()
            kind, at = n
            if kind == "f" and not self.runs_body(at):
                continue
            if kind == "blob" and weak:
                succ = []
                for s in self.window_words(at):
                    if s in self.maybe_sites:
                        continue
                    self.maybe_sites.add(s)
                    node = self.node_of(self.reloc_at[s])
                    if node:
                        succ.append((node, True, f"guessed table {at:#x} word {s:#x}"))
            elif kind == "blob":
                succ = [(node, True, f"guessed table {at:#x} word {s:#x}") for s, node in self.blob_words(at)]
            else:
                succ = [(node, st, None) for node, st in self.out.get(n, ())]
            for node, st, why in succ:
                if (st or weak) and node not in seen:
                    seen[node] = (n, why)
                    q.append(node)
        return seen

    def _passes(self):
        r = self.roots()
        self.strong = self._walk(r, weak=False)
        self.maybe_sites = set()  # data words the weak pass attributed to a reached guessed table
        self.maybe = self._walk(r + sorted(self.weak_roots, key=str) + self.data_roots, weak=True)

    # ---- rows --------------------------------------------------------------------------------------------------
    def _undone(self):
        F = self.facts
        funcs_hex = F.funcs
        done = {int(r, 16) for r, e in F.status.items() if e["status"] in DONE or e.get("absorbed_by")}
        done |= self.library | self.third
        targets = {r: t for r, t in F.thunks.items()}
        done_hex = tsdb.resolve_done({h(x) for x in done}, funcs_hex, targets)
        done = {int(r, 16) for r in done_hex}
        status_rvas = sorted(int(r, 16) for r, e in F.status.items() if e["status"] in DONE or e.get("absorbed_by"))
        self.rows = []
        for r, f in self.funcs.items():
            if r in done or f["size"] < 5:
                continue
            i = bisect.bisect_right(status_rvas, r)
            if i < len(status_rvas) and status_rvas[i] < r + 16 and status_rvas[i] not in self.funcs:
                continue  # a fused vtordisp record: its body's status entry sits inside its first 16 bytes
            self.rows.append(r)
        self.verdicts = {}
        for r in self.rows:
            self.verdicts[r] = self.classify(r)

    def chain(self, node, seen):
        out, n = [], node
        for _ in range(4):
            p, why = seen.get(n, (None, None))
            if p is None:
                out.append(why or "root")
                break
            out.append(self.label(p) + (f" [{why}]" if why else ""))
            n = p
        return " <- ".join(out)

    def label(self, node):
        kind, at = node
        if kind == "f":
            return f"{at:#x} {self.facts.names.get(h(at), ('?', ''))[0][:40]}"
        if kind == "vt":
            vt = self.db.vtable_at(at)
            return f"vtable {at:#x} {tsdb.pretty_class(vt[2])[:40] if vt else ''}"
        return f"{kind} {at:#x}"

    def classify(self, r):
        n = ("f", r)
        if n in self.strong:
            return "LIVE", "via " + self.chain(n, self.strong)
        if n in self.maybe:
            return "UNKNOWN", "only a weak path: " + self.chain(n, self.maybe)
        refs = self.chk.references(r)
        if not refs:
            return "UNKNOWN", "no visible reference (an address computed at run time, or unreferenced in the original)"
        why = []
        for site, what, owner, kind in refs:
            at = int(site.split(":")[1], 16) if site.startswith(("code:", "abs:")) else None
            if kind in ("code", "data") and owner is None and at is not None:
                if self._is_exec(at):
                    x = self.x_at(at)
                    if x is None:
                        return "UNKNOWN", f"{site}: {what[:60]} (no EH table or handler points at that code)"
                    if ("x", x) in self.maybe:
                        return "UNKNOWN", f"{site} in outside-code chunk {x:#x}, which the weak pass reaches"
                    why.append(x)
                    continue
                if kind == "data" and at in self.eh_site:
                    if ("eh", self.eh_site[at]) in self.maybe:
                        return "UNKNOWN", f"{site}: in EH FuncInfo {self.eh_site[at]:#x}, which the weak pass reaches"
                    why.append(at)
                    continue
                if kind == "data":
                    o, tb = self._obj_at(at), self._table_at(at)
                    holder = ("obj", o) if o is not None else ("tab", tb) if tb is not None else None
                    if at in self.maybe_sites or (holder and holder in self.maybe):
                        return "UNKNOWN", f"{site}: {what[:60]}, which the weak pass reaches"
                    if holder is None and self.head_before(at) is None:
                        return "UNKNOWN", f"{site}: {what[:60]} (no referenced address before it)"
                    why.append(at)
                    continue
            if kind == "code" and owner is not None:
                if owner == r:
                    continue
                if "not confirmed" in what and ("f", owner) in self.maybe and self.runs_body(owner):
                    return "UNKNOWN", f"unconfirmed byte match {site} in running {owner:#x}"
                if ("f", owner) in self.maybe and self.runs_body(owner):
                    return "UNKNOWN", f"{site} in {owner:#x}, which runs (an edge this tool's passes missed)"
                why.append(owner)
            elif kind == "vtable":
                if ("vt", owner[0]) in self.maybe:
                    return "UNKNOWN", f"slot in vtable {owner[0]:#x}, which is carried (an edge the passes missed)"
                why.append(owner[0])
            else:
                return "UNKNOWN", f"{site}: {what[:80]}"
        return "DEAD", ""

    # ---- hints -------------------------------------------------------------------------------------------------
    def dead_hint(self, r):
        F = self.facts
        lib = F.library_instance(h(r))
        if lib:
            return f"STL-like ({lib})"
        name = F.names.get(h(r), ("", ""))[0]
        if re.search(r"std::|_Tree|_Vector|_Deque|_Hash|_List|allocator|_Uninit|_Insertion_sort|_Med3|_Unguarded|"
                     r"_Pop_heap|_Push_heap|_Adjust_heap|lower_bound|upper_bound|equal_range", name):
            return "STL-like (name)"
        callees = [int(c, 16) for c in self.funcs[r].get("callees", []) if c.startswith("0x")]
        if callees and all(c in self.library or LIB_CALLEE_NAMES.search(F.names.get(h(c), ("", ""))[0])
                           or (c in self.verdicts and self.verdicts[c][0] == "DEAD" and self.dead_hint_simple(c))
                           for c in callees):
            return "STL-like (library callees only)"
        if not callees and self.funcs[r]["size"] < 64:
            return "small leaf"
        twins = self.twins().get(self.funcs[r]["size"], ())
        if len(twins) > 1:
            return f"equal-size twin of {', '.join(h(t) for t in twins if t != r)[:40]}"
        return "game code"

    def dead_hint_simple(self, c):
        return self.facts.library_instance(h(c)) != "" or not self.funcs[c].get("callees")

    def twins(self):
        if not hasattr(self, "_tw"):
            self._tw = defaultdict(list)
            for r in self.rows:
                if self.verdicts[r][0] == "DEAD" and self.funcs[r]["size"] >= 32:
                    self._tw[self.funcs[r]["size"]].append(r)
        return self._tw

    def row(self, r):
        F = self.facts
        v, why = self.verdicts[r]
        if v == "DEAD":
            why = self.dead_hint(r)
        st = self.status.get(r, {}).get("status", "none")
        return {"rva": h(r), "size": self.funcs[r]["size"], "verdict": v, "subsystem": F.sub(h(r), guesses=True),
                "owner": F.owner(h(r)), "name": F.names.get(h(r), ("?", ""))[0], "status": st,
                "ran": r in self.executed, "shared": r in self.shared, "why": why}


def select(a, args):
    rows = a.rows
    F = a.facts
    if args.rva:
        want = {int(x, 16) for x in re.split(r"[,\s]+", args.rva) if x}
        missing = sorted(want - set(rows))
        for m in missing:
            st = a.status.get(m, {}).get("status")
            note = ("not a function start" if m not in a.funcs else
                    f"done ({st or 'library/third-party/leaf/stub'})")
            print(f"  {m:#x}: not an undone row: {note}" + (
                f"; reached in our build: {'yes' if ('f', m) in a.strong else 'no'}" if m in a.funcs else ""))
        rows = [r for r in rows if r in want]
    if args.subsystem:
        subs = set(args.subsystem.split(","))
        rows = [r for r in rows if F.sub(h(r), guesses=True) in subs or F.sub(h(r)) in subs]
    if args.range:
        lo, hi = (int(x, 16) for x in args.range.split("-"))
        rows = [r for r in rows if lo <= r < hi]
    if args.cls:
        q = args.cls.lower()
        rows = [r for r in rows if q in F.owner(h(r)).lower()]
    if args.min_size:
        rows = [r for r in rows if a.funcs[r]["size"] >= args.min_size]
    return rows


def summary(a, rows, label):
    tot = defaultdict(lambda: [0, 0])
    ran = defaultdict(lambda: [0, 0])
    for r in rows:
        v = a.verdicts[r][0]
        if v == "UNKNOWN" and a.verdicts[r][1].startswith("no visible"):
            v = "UNKNOWN (no ref)"
        tot[v][0] += a.funcs[r]["size"]
        tot[v][1] += 1
        if r in a.executed:
            ran[v][0] += a.funcs[r]["size"]
            ran[v][1] += 1
    print(f"{label}: {sum(t[0] for t in tot.values()):,} B in {sum(t[1] for t in tot.values())} undone bodies")
    for v in ("LIVE", "DEAD", "UNKNOWN", "UNKNOWN (no ref)"):
        if v in tot:
            print(f"  {v:<17} {tot[v][0]:>10,} B {tot[v][1]:>6}   ran in reference runs: {ran[v][0]:>9,} B {ran[v][1]:>5}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--subsystem")
    ap.add_argument("--range")
    ap.add_argument("--class", dest="cls")
    ap.add_argument("--rva")
    ap.add_argument("--verdict")
    ap.add_argument("--min-size", type=int, default=0)
    ap.add_argument("--rows", action="store_true")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--no-binary", action="store_true", help="skip the scan of our built host (hex literals instead)")
    ap.add_argument("--binary", help="our built host (default: the main checkout's build/Release/ts2host.exe)")
    args = ap.parse_args()
    tsdb.lower_lane_priority()
    a = Analysis(binary=False if args.no_binary else (Path(args.binary) if args.binary else None))
    if a.binary_note:
        print(f"(note: {a.binary_note})", file=sys.stderr)
    rows = select(a, args)
    if args.verdict:
        rows = [r for r in rows if a.verdicts[r][0] == args.verdict.upper()]
    if args.json:
        for r in sorted(rows):
            print(json.dumps(a.row(r)))
        return
    summary(a, rows, "selection" if any((args.rva, args.subsystem, args.range, args.cls)) else "whole image")
    if args.rows:
        for r in sorted(rows):
            x = a.row(r)
            print(f"{x['verdict']:<7} {x['size']:>6} {x['rva']:>9} {x['subsystem'][:12]:<12} {x['owner'][:28]:<28} "
                  f"{'ran' if x['ran'] else '   '} {'shared ' if x['shared'] else ''}{x['status'][:5]:<5} "
                  f"{x['name'][:40]:<40} {x['why'][:150]}")


if __name__ == "__main__":
    main()
