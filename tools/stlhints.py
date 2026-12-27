"""Fast, db-only heuristic tagging of unverified non-library RVAs that look like MSVC STL template instantiations.

Reads only existing db/ jsonl files (zero Ghidra calls; ~2.5s load / ~0.2s classify over the full db). Missing db
files are treated as empty; corrupt or malformed db JSON raises normally. Used by
tools/lanepack.py (and thus tools/dossier.py) to emit `[STL-likely: <reason>]` tags so lanes spot STL helpers before
decompiling them.

A function that only inlines STL code is not tagged: see STL_MAX_BYTES and STL_MAX_GAME_CALLEES.

API:
  classify_stl_likely(rva_set, root=None) -> dict[rva, reason]
    Keys in the returned dict preserve the type/format of elements in rva_set (either int or "0x..." hex strings).
"""
import json
import re
from pathlib import Path

import tsdb

# High-signal MSVC STL internal helpers (checked against decorated/plain names in db/library-matches.jsonl).
# Deliberately excludes generic functions ordinary game code calls directly (operator new/delete, std::string::assign).
STL_INTERNAL_CALLEES = (
    ("_Xlength_error", "calls _Xlength_error"),
    ("_Xlen_string", "calls _Xlen_string"),
    ("_Xout_of_range", "calls _Xout_of_range"),
    ("_Xran", "calls _Xran"),
    ("_Throw_bad_array_new_length", "calls _Throw_bad_array_new_length"),
    ("_Adjust_manually_vector_aligned", "calls _Adjust_manually_vector_aligned"),
    ("_Allocate_manually_vector_aligned", "calls _Allocate_manually_vector_aligned"),
    ("_Free_non_head", "calls _Free_non_head"),
    ("_Erase_tree", "calls _Erase_tree"),
    ("_Insert_node", "calls _Insert_node"),
    ("_Forced_rehash", "calls _Forced_rehash"),
    ("_Reallocate_grow_by", "calls _Reallocate_grow_by"),
    ("_Pop_heap_hole_by_index", "calls _Pop_heap_hole_by_index"),
    ("_Sort_unchecked", "calls _Sort_unchecked"),
    ("_Guess_median_unchecked", "calls _Guess_median_unchecked"),
    ("_Partition_by_median_guess_unchecked", "calls _Partition_by_median_guess_unchecked"),
    ("_Destroy_range", "calls _Destroy_range"),
    ("_Uninitialized_", "calls _Uninitialized_*"),
)

# The callee rule holds only for a body that can be a helper: game code inlines std::map and vector operations and then
# calls the same internals. The 1438 library-matched functions that call one of them (2026-12) are at most 915 bytes and
# make at most 4 distinct calls to non-library code (an element's constructor, destructor or comparison); the game
# functions it used to flag are larger or call more (0x5e4ef6: 529 B, 8 such calls; 0xce3f40: 1606 B, 5).
STL_MAX_BYTES = 1024
STL_MAX_GAME_CALLEES = 4

_STL_NAME_PREFIXES = ("std::", "stdext::", "_Tree", "_Hash", "_List_node", "vector<", "basic_string<")
_STL_NAME_QUAL = re.compile(r"(?:^|::)(?:_Tree|_Hash|_List_node)\b|\bSTL\b")
_GENERIC_NAME_PREFIXES = ("FUN_", "thunk_FUN_", "shared_vf_", "?")


def _jsonl_optional(name, root):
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


def _to_int(rva):
    return rva if isinstance(rva, int) else int(rva, 16)


def _stl_name_reason(name):
    """Short reason if `name` clearly names an STL-owned function (not a game class taking std:: args), else None."""
    if not name:
        return None
    head = name.split("(", 1)[0].strip()
    if head.startswith(_STL_NAME_PREFIXES) or _STL_NAME_QUAL.search(head):
        short = head[:40]
        return f"named {short}"
    return None


def _allows_callee_heuristic(name):
    """True when `name` is unnamed/generic or already looks STL-related (not an explicit game class/method name)."""
    if not name or name.startswith(_GENERIC_NAME_PREFIXES):
        return True
    return _stl_name_reason(name) is not None


def _stl_callee_tag(names_list):
    """If any symbol in `names_list` matches a high-signal STL internal helper, return its short reason; else None."""
    for sym in names_list:
        for token, reason in STL_INTERNAL_CALLEES:
            if token in sym:
                return reason
    return None


def _load_db(root):
    root = tsdb.ROOT if root is None else Path(root)
    use_tsdb = root == tsdb.ROOT
    funcs_list = tsdb.shared_functions() if use_tsdb else _jsonl_optional("functions.jsonl", root)
    funcs = {int(f["rva"], 16): f for f in funcs_list}

    tails = {}
    for e in _jsonl_optional("tail-calls.jsonl", root):
        tails[int(e["rva"], 16)] = [int(t, 16) for t in e.get("targets", ())]

    exclusions = {int(e["rva"], 16) for e in _jsonl_optional("library-exclusions.jsonl", root) if e.get("rva")}

    lib_rvas = set()
    stl_helpers = {}  # int rva -> short reason
    for m in _jsonl_optional("library-matches.jsonl", root):
        r = int(m["rva"], 16)
        if r in exclusions:
            continue
        lib_rvas.add(r)
        if m.get("kind") != "inside":
            tag = _stl_callee_tag(m.get("names_by_relocs") or m.get("names") or ())
            if tag:
                stl_helpers[r] = tag
    for e in _jsonl_optional("crt-equivalents.jsonl", root):
        r = int(e["rva"], 16)
        if r not in exclusions:
            lib_rvas.add(r)

    names = {}
    for e in _jsonl_optional("names.jsonl", root):
        r = int(e["rva"], 16)
        names.setdefault(r, e.get("name", ""))
        if e.get("source") == "library" and r not in exclusions:
            lib_rvas.add(r)
            if r not in stl_helpers:
                tag = _stl_callee_tag([e.get("name", "")])
                if tag:
                    stl_helpers[r] = tag

    annotations = {}
    for e in _jsonl_optional("annotations.jsonl", root):
        if e.get("kind") == "name" and e.get("rva"):
            annotations[int(e["rva"], 16)] = e.get("name", "")

    status = {}
    if use_tsdb:
        for rva, e in tsdb.load_status().items():
            status[int(rva, 16)] = e.get("status", "")
    else:
        status_dir = root / "db/status"
        if status_dir.is_dir():
            for p in sorted(status_dir.glob("*.jsonl")):
                with open(p, encoding="utf-8") as fh:
                    for l in fh:
                        if l.strip():
                            e = json.loads(l)
                            status[int(e["rva"], 16)] = e.get("status", "")

    # Resolve 1-hop jump thunks to stl_helpers so calls through a thunk still trigger.
    thunk_targets = {}
    for r, f in funcs.items():
        if f.get("thunk") and len(f.get("callees", ())) == 1 and "!" not in f["callees"][0]:
            thunk_targets[r] = int(f["callees"][0], 16)
        elif f.get("size", 99) <= 8 and len(tails.get(r, ())) == 1 and not f.get("callees"):
            thunk_targets[r] = tails[r][0]

    return funcs, tails, lib_rvas, stl_helpers, names, annotations, status, thunk_targets


class StlHints:
    """Loaded db-only STL hint classifier; construct once per tool run and call .hint(rva) or .classify(rvas)."""

    def __init__(self, root=None):
        (self.funcs, self.tails, self.lib_rvas, self.stl_helpers,
         self.names, self.annotations, self.status, self.thunk_targets) = _load_db(root)

    def _resolve_thunk(self, r):
        seen = set()
        while r in self.thunk_targets and r not in seen:
            seen.add(r)
            r = self.thunk_targets[r]
        return r

    def hint(self, rva):
        """Return a short reason string if `rva` (int or '0x...') looks like an unverified non-library STL body, else None."""
        r = _to_int(rva)
        if r in self.lib_rvas or self.status.get(r) in tsdb.OURS:
            return None
        effective_name = self.annotations.get(r) or self.names.get(r) or ""
        if _allows_callee_heuristic(effective_name):
            f = self.funcs.get(r)
            if f:
                callees = [int(c, 16) for c in f.get("callees", ()) if "!" not in c]
                callees += self.tails.get(r, ())
                callees = [self._resolve_thunk(c) for c in callees]
                game = {c for c in callees if c not in self.lib_rvas}
                if f.get("size", 0) <= STL_MAX_BYTES and len(game) <= STL_MAX_GAME_CALLEES:
                    for tgt in callees:
                        if tgt in self.stl_helpers:
                            return self.stl_helpers[tgt]
        return _stl_name_reason(effective_name)

    def classify(self, rva_set):
        """Return {key: reason} for each flagged element in `rva_set`, preserving the caller's int or hex-str keys."""
        out = {}
        for key in rva_set:
            reason = self.hint(key)
            if reason is not None:
                out[key] = reason
        return out


def classify_stl_likely(rva_set, root=None):
    """Classify unverified, non-library RVAs in `rva_set` that look like MSVC STL instantiations.

    Returns dict mapping each flagged element (preserving caller's int or hex-str representation) to a short reason.
    """
    if not rva_set:
        return {}
    return StlHints(root).classify(rva_set)
