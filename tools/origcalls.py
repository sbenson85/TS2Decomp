"""Original functions our code still calls (OriginalFunction<Fn, 0xRVA>() in src/; src/game/original.h).

Usage: python -I tools/origcalls.py [--check] [-v]
  --check  only validate (exit 1 on problems)
  -v       list every call site

Rules (CLAUDE.md "Original callees"), checked for every use in src/:
  - the RVA is a hex literal and a function start (db/functions.jsonl and friends);
  - not library code (db/library-matches.jsonl, crt-equivalents): call the toolchain's instead;
  - not the calling function itself (no wrapping);
  - declared: some db/status entry whose "src" is that file lists the RVA in "original_calls", and
    every declared RVA is used in that file.
A callee that has a replacement by now is reported (warning): switch the call to ours.
--stale lists every status entry, in any group, whose original_calls still name an RVA that has a replacement by now
(status.py --check prints each as a note).
Without --check, prints each original callee with its size and the replacements that call it: the
binary dependencies left in code we own.
"""
import argparse
import json
import re
import subprocess
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

USE = re.compile(r"\bOriginal(?:Function|Address)\s*<")
SMALL_CALLEE_LIMIT = 400
UNCERTAIN_SUBSYSTEMS = frozenset({"", "other", "other-ts", "shared-utility", "mixed"})
CYCLE_WAIVERS_REL = "db/cycle-waivers.jsonl"
SUBSYSTEMS_REL = "db/subsystems.jsonl"
SUBSYSTEM_GROUPS_REL = "db/subsystem-groups.jsonl"
CONTRACTS_DIR_REL = "docs/contracts"
_CONTRACT_APPROVED_RE = re.compile(
    r"(?im)^(?![^\n]*(?:\b(?:not|never|no\s+longer|\w+n't)(?:\s+\w+){0,3}\s+approved\b|\b(?:un|dis)approved\b))"
    r"[^\n]*(?:\bContract:[^\n]*\bapproved\b|\bapproved\s+by\s+the\s+user\b)"
)
_CONTRACT_META_RE = re.compile(r"^\s*(?:\*{0,2}(?:Covered\s+RVAs|RVAs|Targets)\*{0,2}\s*:|#\s*Contract\s*:)", re.I)
_CONTRACT_SECTION_RE = re.compile(r"^\s*##\s+(?:Covered\s+RVAs|Targets|Replaced\s+RVAs)\b", re.I)
_HEX_RVA_RE = re.compile(r"\b0x[0-9a-fA-F]{4,8}\b")


def norm(rva):
    return hex(int(rva, 16))


def _row_sources(entry):
    return {part.strip().replace("\\", "/") for part in re.split(r"[,;]", str(entry.get("src") or "")) if part.strip()}


class _ThunkFollower:
    """Lazy, fail-safe jump/adjustor/vtordisp thunk follower backed by the unpacked image."""

    def __init__(self):
        self._ready = False
        self._pe = None
        self._md = None
        self._facedigest = None
        self._code_ranges = []
        self._unavailable_reason = None

    def _init(self):
        if self._ready:
            return
        self._ready = True
        try:
            if not tsdb.unpacked_exe().is_file():
                self._unavailable_reason = (
                    "unpacked image unavailable (local unpacked exe missing); "
                    "jump/adjustor/vtordisp thunk normalization inactive"
                )
                return
            pe = tsdb.open_image()
            self._pe = pe
            self._code_ranges = [
                (s.VirtualAddress, s.VirtualAddress + max(s.Misc_VirtualSize, s.SizeOfRawData))
                for s in pe.sections
                if s.Characteristics & 0x20000000  # IMAGE_SCN_MEM_EXECUTE
            ]
        except Exception as exc:
            self._pe = None
            self._unavailable_reason = (
                f"unpacked image could not be opened ({type(exc).__name__}: {exc}); "
                "jump/adjustor/vtordisp thunk normalization inactive"
            )
            return
        try:
            from capstone import CS_ARCH_X86, CS_MODE_32, Cs
            import facedigest
            self._md = Cs(CS_ARCH_X86, CS_MODE_32)
            self._facedigest = facedigest
        except Exception as exc:
            self._md = None
            self._facedigest = None
            self._unavailable_reason = (
                f"capstone/facedigest unavailable ({type(exc).__name__}); "
                "thunk normalization limited to direct adjustor/jmp thunks"
            )

    def is_available(self):
        self._init()
        return self._pe is not None

    def unavailable_reason(self):
        self._init()
        return self._unavailable_reason

    def _in_code(self, rva_int):
        return any(lo <= rva_int < hi for lo, hi in self._code_ranges)

    def step(self, rva_int, funcs=None):
        self._init()
        if self._pe is None or not self._in_code(rva_int):
            return None
        try:
            data = self._pe.get_data(rva_int, max(tsdb.ADJUSTOR_PREFIX, 24))
        except Exception:
            return None
        if not data:
            return None
        target = None
        if self._md is not None and self._facedigest is not None:
            try:
                ins = self._facedigest.decode(data, rva_int, self._md, limit=6)
                got = self._facedigest.thunk_step(ins)
                if got is not None:
                    target = got[2]
            except Exception:
                target = None
        if target is None:
            target = tsdb.parse_adjustor_thunk(rva_int, data[:tsdb.ADJUSTOR_PREFIX])
        if target is None:
            if len(data) >= 5 and data[0] == 0xE9:
                target = (rva_int + 5 + int.from_bytes(data[1:5], "little", signed=True)) & 0xFFFFFFFF
            elif len(data) >= 2 and data[0] == 0xEB:
                target = (rva_int + 2 + int.from_bytes(data[1:2], "little", signed=True)) & 0xFFFFFFFF
        if target is None:
            return None
        t_hex = hex(target)
        if funcs is not None and t_hex not in funcs:
            return None
        return t_hex


_THUNK_FOLLOWER = _ThunkFollower()


def thunk_following_warning(thunk_map=None):
    """Return an explicit warning string when image/facedigest thunk-following is unavailable, or None."""
    if thunk_map is not None:
        return None
    return _THUNK_FOLLOWER.unavailable_reason()


def follow_thunk(rva, funcs=None, thunk_map=None, max_hops=8):
    """Normalize `rva` through jump/adjustor/vtordisp thunks: returns `(canonical_rva, hops)`.

    Uses `thunk_map` when given (for deterministic tests / offline callers), otherwise lazily inspects the unpacked
    image (via `facedigest.thunk_step` / `tsdb.parse_adjustor_thunk` / `jmp rel32|rel8`), gracefully returning
    `(norm(rva), [])` when no image is available.
    """
    cur = norm(rva)
    hops = []
    seen = {cur}
    norm_map = {norm(k): norm(v) for k, v in thunk_map.items()} if thunk_map is not None else None
    for _ in range(max_hops):
        if norm_map is not None:
            nxt = norm_map.get(cur)
        else:
            if funcs is not None and cur not in funcs:
                break
            nxt = _THUNK_FOLLOWER.step(int(cur, 16), funcs=funcs)
        if not nxt or nxt in seen:
            break
        hops.append(cur)
        seen.add(nxt)
        cur = nxt
    return cur, hops


def established_library_rvas():
    """Established library RVAs (db/library-matches.jsonl excluding ConcRT lookalikes, db/crt-equivalents.jsonl,
    and library/FID entries in db/names.jsonl). Never includes mere STL name hints."""
    return {norm(r) for r in tsdb.library_rvas()}


def _git_run(args, *, root=None, git_fn=None):
    if git_fn is not None:
        return git_fn(*args)
    return subprocess.run(
        ["git", "-C", str(root or tsdb.ROOT), *args],
        capture_output=True, text=True, check=True, encoding="utf-8", errors="replace",
    ).stdout


def _git_show(ref, rel_path, *, root=None, git_fn=None):
    if not ref:
        return None
    try:
        return _git_run(("show", f"{ref}:{rel_path}"), root=root, git_fn=git_fn)
    except (subprocess.CalledProcessError, RuntimeError, OSError):
        return None


def _git_list_dir(ref, rel_dir, *, root=None, git_fn=None):
    if not ref:
        return []
    try:
        out = _git_run(("ls-tree", "-r", "--name-only", ref, rel_dir), root=root, git_fn=git_fn)
    except (subprocess.CalledProcessError, RuntimeError, OSError):
        return []
    return [line.replace("\\", "/") for line in out.splitlines() if line.strip()]


def parse_contract_rvas(texts):
    """Extract target RVAs from approved `docs/contracts/*.md` document texts (headers & target sections only)."""
    out = set()
    for text in texts:
        if not text or not _CONTRACT_APPROVED_RE.search(text):
            continue
        in_section = False
        for line in text.splitlines():
            if _CONTRACT_SECTION_RE.match(line):
                in_section = True
                for m in _HEX_RVA_RE.finditer(line):
                    out.add(norm(m.group(0)))
                continue
            if in_section and re.match(r"^\s*##\s+", line):
                in_section = False
            if in_section or _CONTRACT_META_RE.match(line):
                for m in _HEX_RVA_RE.finditer(line):
                    out.add(norm(m.group(0)))
    return out


def load_status_entries(*, ref=None, root=None, git_fn=None):
    """Load `[(db/status/file.jsonl, row)]` from git `ref` (never working tree when `ref` is given) or explicit `root`."""
    if ref is None and root is None:
        raise ValueError("load_status_entries requires an explicit git ref (merge base) or root")
    out = []
    if ref is not None:
        for p in sorted(_git_list_dir(ref, "db/status/", root=root, git_fn=git_fn)):
            if not p.endswith(".jsonl"):
                continue
            text = _git_show(ref, p, root=root, git_fn=git_fn)
            if not text:
                continue
            for line in text.splitlines():
                if line.strip():
                    try:
                        out.append((p, json.loads(line)))
                    except ValueError:
                        continue
        return out
    status_dir = Path(root) / "db/status"
    if not status_dir.is_dir():
        return []
    for p in sorted(status_dir.glob("*.jsonl")):
        rel = p.relative_to(Path(root)).as_posix()
        try:
            text = p.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        for line in text.splitlines():
            if line.strip():
                try:
                    out.append((rel, json.loads(line)))
                except ValueError:
                    continue
    return out


def approved_contract_rvas(*, ref=None, root=None, base_entries=None, git_fn=None):
    """RVAs covered by a merge-base-approved `replaced` contract: explicit target RVAs listed in approved
    `docs/contracts/*.md` headers/target sections read from `ref` (or explicit `root` in offline unit tests), plus
    `status == 'replaced'` rows present in merge-base `base_entries`.

    Requires an explicit git `ref` (merge base) or explicit `root` so callers cannot accidentally fall back to
    working-tree authority.
    """
    if ref is None and root is None:
        raise ValueError("approved_contract_rvas requires an explicit git ref (merge base) or root")
    out = set()
    if base_entries is not None:
        for _, e in base_entries:
            if e.get("status") == "replaced" and e.get("rva"):
                out.add(norm(e["rva"]))
    texts = []
    if ref is not None:
        for p in sorted(_git_list_dir(ref, CONTRACTS_DIR_REL + "/", root=root, git_fn=git_fn)):
            if p.endswith(".md"):
                t = _git_show(ref, p, root=root, git_fn=git_fn)
                if t is not None:
                    texts.append(t)
    else:
        contracts_dir = Path(root) / CONTRACTS_DIR_REL
        if contracts_dir.is_dir():
            for p in sorted(contracts_dir.glob("*.md")):
                try:
                    texts.append(p.read_text(encoding="utf-8", errors="replace"))
                except OSError:
                    continue
    out |= parse_contract_rvas(texts)
    return out


def parse_cycle_waivers(text):
    """Parse structured coordinator cycle waivers from JSONL text (`db/cycle-waivers.jsonl`).

    Each valid row must specify `canonical_callee_rva`, at least one of `caller_file` or `caller_rva`, plus non-empty
    `reason`, `follow_up`, and `decision`. Incomplete or malformed rows are ignored (never grant a waiver).
    """
    if not text:
        return []
    waivers = []
    for line in text.splitlines():
        line = line.strip()
        if not line:
            continue
        try:
            row = json.loads(line)
        except ValueError:
            continue
        if not isinstance(row, dict):
            continue
        callee = row.get("canonical_callee_rva")
        caller_file = str(row.get("caller_file") or "").strip().replace("\\", "/")
        caller_rva_raw = row.get("caller_rva")
        reason = str(row.get("reason") or "").strip()
        follow_up = str(row.get("follow_up") or "").strip()
        decision = str(row.get("decision") or "").strip()
        if not callee or (not caller_file and not caller_rva_raw):
            continue
        if not (reason and follow_up and decision):
            continue
        try:
            callee_norm = norm(str(callee))
            caller_rva = norm(str(caller_rva_raw)) if caller_rva_raw else None
        except ValueError:
            continue
        waivers.append({
            "caller_file": caller_file or None,
            "caller_rva": caller_rva,
            "canonical_callee_rva": callee_norm,
            "reason": reason,
            "follow_up": follow_up,
            "decision": decision,
        })
    return waivers


def load_cycle_waivers(*, ref=None, root=None, git_fn=None):
    """Load `db/cycle-waivers.jsonl` from explicit git `ref` (merge base) or explicit `root` (offline unit tests)."""
    if ref is None and root is None:
        raise ValueError("load_cycle_waivers requires an explicit git ref (merge base) or root")
    if ref is not None:
        return parse_cycle_waivers(_git_show(ref, CYCLE_WAIVERS_REL, root=root, git_fn=git_fn) or "")
    path = Path(root) / CYCLE_WAIVERS_REL
    if not path.is_file():
        return []
    try:
        return parse_cycle_waivers(path.read_text(encoding="utf-8", errors="replace"))
    except OSError:
        return []


def parse_subsystems_map(text):
    """Parse `{norm_rva: row}` from `db/subsystems.jsonl` text."""
    out = {}
    if not text:
        return out
    try:
        for line in text.splitlines():
            if line.strip():
                row = json.loads(line)
                if row.get("rva"):
                    out[norm(row["rva"])] = row
    except ValueError:
        return {}
    return out


def load_subsystems_map(*, ref=None, root=None, git_fn=None):
    """{norm_rva: row} from `db/subsystems.jsonl` at explicit git `ref` (merge base) or explicit `root`."""
    if ref is None and root is None:
        raise ValueError("load_subsystems_map requires an explicit git ref (merge base) or root")
    if ref is not None:
        return parse_subsystems_map(_git_show(ref, SUBSYSTEMS_REL, root=root, git_fn=git_fn) or "")
    path = Path(root) / SUBSYSTEMS_REL
    if not path.is_file():
        return {}
    try:
        return parse_subsystems_map(path.read_text(encoding="utf-8", errors="replace"))
    except OSError:
        return {}


def parse_subsystem_groups(text):
    """Parse `{group_name: subsystem}` from `db/subsystem-groups.jsonl` text."""
    out = {}
    if not text:
        return out
    try:
        for line in text.splitlines():
            if line.strip():
                row = json.loads(line)
                if row.get("group") and row.get("subsystem"):
                    out[row["group"]] = row["subsystem"]
    except ValueError:
        return {}
    return out


def load_subsystem_groups(*, ref=None, root=None, git_fn=None):
    """{group_name: subsystem} from `db/subsystem-groups.jsonl` at explicit git `ref` (merge base) or explicit `root`."""
    if ref is None and root is None:
        raise ValueError("load_subsystem_groups requires an explicit git ref (merge base) or root")
    if ref is not None:
        return parse_subsystem_groups(_git_show(ref, SUBSYSTEM_GROUPS_REL, root=root, git_fn=git_fn) or "")
    path = Path(root) / SUBSYSTEM_GROUPS_REL
    if not path.is_file():
        return {}
    try:
        return parse_subsystem_groups(path.read_text(encoding="utf-8", errors="replace"))
    except OSError:
        return {}


def uses(text):
    """[(line, rva or None)] for every OriginalFunction<Fn, 0xRVA>() in text. The template arguments may
    themselves contain angle brackets and commas, so the matching '>' and the top-level comma are found
    by counting. rva is None when the last argument isn't a hex literal or the call has no '()'
    (including the old OriginalFunction<Fn>(0xRVA) form)."""
    out = []
    for m in USE.finditer(text):
        i, depth, last_comma = m.end(), 1, None
        nest = 0  # (), [] nesting
        while i < len(text) and depth:
            c = text[i]
            if c in "([":
                nest += 1
            elif c in ")]":
                nest -= 1
            elif nest == 0:
                if c == "<":
                    depth += 1
                elif c == ">":
                    depth -= 1
                elif c == "," and depth == 1:
                    last_comma = i
            i += 1
        rva = None
        if last_comma is not None and depth == 0:
            arg = re.fullmatch(r"\s*(0x[0-9a-fA-F]+)\s*", text[last_comma + 1:i - 1])
            if arg and re.match(r"\s*\(\s*\)", text[i:]):
                rva = norm(arg.group(1))
        out.append((text.count("\n", 0, m.start()) + 1, rva))
    return out


THIRD_PARTY_WRAPPERS = ()


def scan(files):
    """files: {path: text}. Returns {path: [(line, rva or None)]} for files that use OriginalFunction."""
    found = {}
    tp = None
    for path, text in files.items():
        norm_path = path.replace("\\", "/")
        if norm_path in ("src/game/original.h", "src/game/d3dx9.h"):
            continue
        u = uses(text)
        if norm_path in THIRD_PARTY_WRAPPERS and u:
            if tp is None:
                tp = {norm(r) for r in tsdb.third_party_rvas()}
            u = [(ln, rva) for ln, rva in u if rva is None or norm(rva) not in tp]
        if u:
            found[norm_path] = u
    return found


def shared_vf_rvas():
    """RVAs of folded shared_vf_* bodies (db/names.jsonl): identical code folded across unrelated classes.
    Recording one class's unhooked override as verified (docs/verification.md) does not replace unrelated callers."""
    return {norm(n["rva"]) for n in tsdb.jsonl("names.jsonl") if n.get("name", "").startswith("shared_vf_")}


def check(found, entries, funcs=None, library=None, shared_vf=None, thunk_map=None):
    """Problems and warnings for call sites `found` against status entries [(file, entry)]."""
    funcs = funcs if funcs is not None else {f["rva"]: f for f in tsdb.shared_functions()}
    library = library if library is not None else tsdb.library_rvas() - tsdb.third_party_rvas()
    shared_vf = shared_vf if shared_vf is not None else shared_vf_rvas()
    problems, warnings = [], []
    declared = defaultdict(set)    # src file -> declared rvas
    replaced = {}
    for f, e in entries:
        src = e.get("src", "").replace("\\", "/")
        if e.get("status") in tsdb.OURS:
            replaced[norm(e["rva"])] = e
        calls = e.get("original_calls", [])
        if not isinstance(calls, list):
            problems.append(f"{f}: {e['rva']}: original_calls must be a list of RVAs")
            continue
        for c in calls:
            c = norm(c)
            declared[src].add(c)
            if c == norm(e["rva"]):
                problems.append(f"{f}: {e['rva']} {e.get('name')}: declares a call to its own original (wrapping)")
    for path, sites in sorted(found.items()):
        used = set()
        for line, rva in sites:
            where = f"{path}:{line}"
            if rva is None:
                problems.append(f"{where}: OriginalFunction needs a hex literal RVA")
                continue
            used.add(rva)
            if rva not in funcs:
                problems.append(f"{where}: {rva} is not a function start")
            canon, hops = follow_thunk(rva, funcs=funcs, thunk_map=thunk_map) if rva in funcs else (rva, [])
            if rva in library:
                problems.append(f"{where}: {rva} is library code: call the toolchain's function instead")
            elif canon != rva and canon in library:
                problems.append(f"{where}: {rva} (thunk -> {canon}) is library code: call the toolchain's function instead")
            if rva in replaced:
                if replaced[rva].get("src", "").replace("\\", "/") == path:
                    problems.append(f"{where}: {rva} is implemented in this file: call ours (no wrapping)")
                elif rva not in shared_vf:
                    warnings.append(f"{where}: {rva} {replaced[rva]['name']} is {replaced[rva]['status']} now "
                                    f"({replaced[rva]['src']}): switch to it")
            elif canon != rva and canon in replaced:
                if replaced[canon].get("src", "").replace("\\", "/") == path:
                    problems.append(f"{where}: {rva} (thunk -> {canon}) is implemented in this file: call ours (no wrapping)")
                elif canon not in shared_vf and rva not in shared_vf:
                    warnings.append(f"{where}: {rva} (thunk -> {canon}) {replaced[canon]['name']} is "
                                    f"{replaced[canon]['status']} now ({replaced[canon]['src']}): switch to it")
            if rva not in declared[path]:
                problems.append(f"{where}: {rva} not declared in original_calls of a status entry with src {path}")
        for rva in sorted(declared[path] - used):
            problems.append(f"{path}: original_calls declares {rva} but the file never calls it")
    for path in sorted(set(declared) - set(found)):
        for rva in sorted(declared[path]):
            problems.append(f"{path}: original_calls declares {rva} but the file never calls it")
    return problems, warnings


def stale_declarations(entries, shared_vf=None, funcs=None, thunk_map=None):
    """Declared original_calls (in any group) naming an RVA (directly or via a jump/adjustor thunk) that has a
    replacement by now (status reimplemented, replaced, trace-verified or verified): [(file, entry, rva, replacement entry)].
    The entry should call ours. Folded shared_vf_* bodies are skipped: one class's unhooked override cannot replace
    unrelated callers."""
    shared_vf = shared_vf if shared_vf is not None else shared_vf_rvas()
    replaced = {norm(e["rva"]): e for _, e in entries
                if e.get("status") in tsdb.OURS and e.get("rva") and norm(e["rva"]) not in shared_vf}
    can_follow = (thunk_map is not None) or _THUNK_FOLLOWER.is_available()
    funcs_lookup = funcs
    loaded_funcs = funcs is not None
    out = []
    for f, e in entries:
        calls = e.get("original_calls", [])
        if not isinstance(calls, list):
            continue
        own = norm(e["rva"])
        for c in calls:
            cn = norm(c)
            r = replaced.get(cn)
            if r is not None and cn != own:
                out.append((f, e, cn, r))
                continue
            if not can_follow or cn in shared_vf:
                continue
            if thunk_map is None and int(cn, 16) < 0x1000:
                continue
            if not loaded_funcs and thunk_map is None:
                loaded_funcs = True
                try:
                    funcs_lookup = {norm(fn["rva"]): fn for fn in tsdb.shared_functions()}
                except (OSError, ValueError):
                    funcs_lookup = {}
            canon, _ = follow_thunk(cn, funcs=funcs_lookup, thunk_map=thunk_map)
            if canon != cn:
                r = replaced.get(canon)
                if r is not None and canon != own:
                    out.append((f, e, cn, r))
    return out


def incoming_declarations(entries, targets, shared_vf=None, funcs=None, thunk_map=None):
    """The status entries (any group) whose original_calls name one of `targets`, directly or via a thunk, by the rule
    --stale applies: what it will list once the targets have replacements. [(file, entry, declared rva, target rva)]."""
    wanted = {norm(t) if isinstance(t, str) else hex(t) for t in targets}
    done = [("", {"rva": t, "status": "verified"}) for t in sorted(wanted)]
    return [(f, e, c, norm(r["rva"]))
            for f, e, c, r in stale_declarations(list(entries) + done, shared_vf, funcs, thunk_map)
            if norm(r["rva"]) in wanted]


def stale_lines(entries, shared_vf=None, funcs=None, thunk_map=None):
    lines = []
    for f, e, c, r in stale_declarations(entries, shared_vf=shared_vf, funcs=funcs, thunk_map=thunk_map):
        target_rva = norm(r["rva"]) if r.get("rva") else c
        via = f" (thunk -> {target_rva})" if target_rva != c else ""
        lines.append(
            f"{f}: {e['rva']} {e.get('name')} declares original_calls {c}{via}, now {r['status']} as {r.get('name')} "
            f"({r.get('src')}): call ours and drop the declaration"
        )
    return lines


def _rule_subsystem(text):
    """Match a non-STL class/group name against tools/subsystems.py's established RULES."""
    if not text:
        return None
    import subsystems
    if subsystems.is_stl(text):
        return None
    for rx, sub in subsystems.RULES:
        if rx.search(text):
            return None if sub in UNCERTAIN_SUBSYSTEMS else sub
    return None


def _entry_subsystem(status_file, entry, subsystems_map, subsystem_groups, *, is_base=False):
    """Resolve an established concrete subsystem for a status entry, or None.

    Only merge-base-authoritative sources are trusted: `subsystems_map` (db/subsystems.jsonl at merge base),
    `subsystem_groups` (db/subsystem-groups.jsonl at merge base), and — strictly when `is_base=True` (the status row
    itself existed at merge base) — rule fallback on the merge-base row's name/group stem. Branch-written row names
    and branch-created status file stems are never trusted to override or invent a subsystem.
    """
    rva = norm(entry["rva"]) if entry.get("rva") else None
    if rva and rva in subsystems_map:
        sub = subsystems_map[rva].get("subsystem", "")
        if sub not in UNCERTAIN_SUBSYSTEMS:
            return sub
    group = Path(status_file).stem if status_file else ""
    if group and group in subsystem_groups:
        sub = subsystem_groups[group]
        if sub not in UNCERTAIN_SUBSYSTEMS:
            return sub
    if not is_base:
        return None
    name = str(entry.get("name") or "")
    import subsystems
    cls = subsystems.name_class(name)
    if cls:
        sub = _rule_subsystem(cls)
        if sub:
            return sub
    if group and not subsystems.stl_named(name):
        sub = _rule_subsystem(group)
        if sub:
            return sub
    return None


def _callee_subsystem(rva, canon, subsystems_map, base_entries_by_rva, subsystem_groups):
    """(concrete_subsystem or None, evidence_string) for a canonical callee RVA (merge-base authority only)."""
    row = subsystems_map.get(canon) or subsystems_map.get(rva)
    if row:
        sub = str(row.get("subsystem") or "")
        basis = row.get("basis", "?")
        if sub not in UNCERTAIN_SUBSYSTEMS:
            return sub, f"db/subsystems.jsonl ({basis})"
        guess = row.get("guess")
        ev = f"subsystem={sub!r}, basis={basis}" + (f", guess={guess!r}" if guess else "")
        return None, ev
    pair = base_entries_by_rva.get(canon) or base_entries_by_rva.get(rva)
    if pair is not None:
        sf, entry = pair
        sub = _entry_subsystem(sf, entry, subsystems_map, subsystem_groups, is_base=True)
        if sub:
            return sub, f"merge-base status entry {sf}"
    return None, "missing from db/subsystems.jsonl"


def _caller_subsystems(path, rva, entries_by_src, base_entries_by_rva, subsystems_map, subsystem_groups):
    """(set of concrete subsystems, evidence string, set of caller RVAs) for a caller source file."""
    candidates = list(entries_by_src.get(path, ()))
    if not candidates and path.endswith((".h", ".hpp")):
        cpp_peer = str(Path(path).with_suffix(".cpp")).replace("\\", "/")
        candidates = list(entries_by_src.get(cpp_peer, ()))
    declaring = [pair for pair in candidates
                 if rva in {norm(c) for c in pair[1].get("original_calls", []) if isinstance(c, str)}]
    chosen = declaring or candidates
    subs = set()
    caller_rvas = set()
    for sf, e in chosen:
        rn = norm(e["rva"]) if e.get("rva") else None
        if rn:
            caller_rvas.add(rn)
        base_pair = base_entries_by_rva.get(rn) if rn else None
        if base_pair is not None:
            sub = _entry_subsystem(base_pair[0], base_pair[1], subsystems_map, subsystem_groups, is_base=True)
        else:
            sub = _entry_subsystem(sf, e, subsystems_map, subsystem_groups, is_base=False)
        if sub:
            subs.add(sub)
    if subs:
        return subs, ", ".join(sorted(subs)), caller_rvas
    if not chosen:
        return set(), f"no status entry for {path}", caller_rvas
    return set(), f"uncertain for {path} ({len(chosen)} status row(s) unplaced)", caller_rvas


def _match_cycle_waiver(waivers, path, caller_rvas, canon):
    for w in waivers:
        if w["canonical_callee_rva"] != canon:
            continue
        if w["caller_file"] and w["caller_file"] != path:
            continue
        if w["caller_rva"] and w["caller_rva"] not in caller_rvas:
            continue
        return w
    return None


def classify_new_dependencies(
    branch_found,
    base_found,
    entries,
    *,
    base_entries=None,
    base_ref=None,
    git_fn=None,
    funcs=None,
    subsystems_map=None,
    subsystem_groups=None,
    library_rvas=None,
    shared_vf=None,
    contract_rvas=None,
    cycle_waivers=None,
    thunk_map=None,
    small_limit=SMALL_CALLEE_LIMIT,
    root=None,
):
    """Classify newly introduced OriginalFunction / OriginalAddress edges in `branch_found` vs `base_found`.

    Authoritative inputs (`subsystems_map`, `subsystem_groups`, `contract_rvas`, `cycle_waivers`, `base_entries`) must
    come from the merge base (`base_ref` or pre-loaded arguments; explicit `root=` only for offline unit tests).
    Branch-authored `status == "replaced"` rows and branch-authored contract edits never self-exempt.

    Returns a list of finding dicts with keys:
      kind: 'error' | 'warning' | 'advisory' | 'exempt' | 'grandfathered' | 'stale'
      path, line, rva, canonical_rva, hops, size, name, caller_subsystems, callee_subsystem,
      callee_evidence, reason, message
    """
    funcs = funcs if funcs is not None else {norm(f["rva"]): f for f in tsdb.shared_functions()}
    funcs = {norm(k): v for k, v in funcs.items()}
    if base_entries is None and base_ref is not None:
        base_entries = load_status_entries(ref=base_ref, root=root, git_fn=git_fn)
    if subsystems_map is None:
        subsystems_map = load_subsystems_map(ref=base_ref, root=root, git_fn=git_fn)
    else:
        subsystems_map = {norm(k): v for k, v in subsystems_map.items()}
    if subsystem_groups is None:
        subsystem_groups = load_subsystem_groups(ref=base_ref, root=root, git_fn=git_fn)
    if library_rvas is None:
        library_rvas = established_library_rvas()
    else:
        library_rvas = {norm(r) for r in library_rvas}
    if shared_vf is None:
        shared_vf = shared_vf_rvas()
    else:
        shared_vf = {norm(r) for r in shared_vf}
    if contract_rvas is None:
        contract_rvas = approved_contract_rvas(ref=base_ref, root=root, base_entries=base_entries, git_fn=git_fn)
    else:
        contract_rvas = {norm(r) for r in contract_rvas}
    if cycle_waivers is None:
        cycle_waivers = load_cycle_waivers(ref=base_ref, root=root, git_fn=git_fn)

    # Pre-existing per-file call-site counts keyed by canonical callee RVA (normalizing thunks so thunk->body rewrites
    # stay grandfathered up to the merge-base count, while any excess call site in the same file is treated as new).
    base_counts = defaultdict(Counter)
    for path, sites in (base_found or {}).items():
        np = path.replace("\\", "/")
        for _, brva in sites:
            if not brva:
                continue
            bn = norm(brva)
            bcanon, _ = follow_thunk(bn, funcs=funcs, thunk_map=thunk_map) if (bn in funcs or thunk_map) else (bn, [])
            base_counts[np][bcanon] += 1

    base_entries_by_rva = {}
    base_replaced_rvas = set()
    for sf, e in (base_entries or ()):
        rva_raw = e.get("rva")
        if rva_raw:
            rn = norm(rva_raw)
            base_entries_by_rva[rn] = (sf, e)
            if e.get("status") == "replaced":
                base_replaced_rvas.add(rn)

    entries_by_src = defaultdict(list)
    ours_by_rva = {}
    non_replaced_ours = set(tsdb.OURS) - {"replaced"}
    for sf, e in entries:
        rva_raw = e.get("rva")
        if rva_raw:
            rn = norm(rva_raw)
            # Never let a branch-authored `status == "replaced"` row skip the blocker via `ours_by_rva`:
            # only merge-base `replaced` rows and merge-base approved contracts exempt a target.
            if e.get("status") in non_replaced_ours:
                ours_by_rva[rn] = e
        for src in _row_sources(e):
            entries_by_src[src].append((sf, e))
    all_contract_rvas = contract_rvas | base_replaced_rvas

    findings = []
    if branch_found:
        thunk_warn = thunk_following_warning(thunk_map=thunk_map)
        if thunk_warn:
            findings.append({
                "kind": "warning",
                "path": "",
                "line": 0,
                "rva": "",
                "canonical_rva": "",
                "hops": [],
                "size": None,
                "name": "",
                "caller_subsystems": [],
                "callee_subsystem": None,
                "callee_evidence": "",
                "reason": "thunk-following-unavailable",
                "message": f"origcalls: thunk-following note: {thunk_warn}",
            })

    for path, sites in sorted((branch_found or {}).items()):
        np = path.replace("\\", "/")
        remaining = Counter(base_counts.get(np, ()))
        for line, rva in sites:
            if not rva:
                continue
            rn = norm(rva)
            canon, hops = follow_thunk(rn, funcs=funcs, thunk_map=thunk_map) if (rn in funcs or thunk_map) else (rn, [])
            fn = funcs.get(canon) or funcs.get(rn)
            size = fn.get("size") if fn else None
            name = (fn or {}).get("name", "?")
            target_desc = f"{rn} (thunk -> {canon})" if canon != rn else rn
            size_str = f"{size} B" if isinstance(size, int) else "? B"

            def emit(kind, reason, message, caller_subs=(), callee_sub=None, callee_ev=""):
                findings.append({
                    "kind": kind,
                    "path": np,
                    "line": line,
                    "rva": rn,
                    "canonical_rva": canon,
                    "hops": list(hops),
                    "size": size,
                    "name": name,
                    "caller_subsystems": sorted(caller_subs),
                    "callee_subsystem": callee_sub,
                    "callee_evidence": callee_ev,
                    "reason": reason,
                    "message": message,
                })

            if remaining[canon] > 0:
                remaining[canon] -= 1
                emit("grandfathered", "pre-existing",
                     f"{np}:{line}: calls original {target_desc} ({size_str}, {name}) [grandfathered]")
                continue
            if rn in shared_vf or canon in shared_vf:
                emit("exempt", "shared_vf",
                     f"{np}:{line}: calls original {target_desc} ({size_str}, {name}) [exempt: folded shared_vf]")
                continue
            if rn in base_replaced_rvas or canon in base_replaced_rvas:
                emit("exempt", "replaced-contract",
                     f"{np}:{line}: calls original {target_desc} ({size_str}, {name}) [exempt: replaced contract]")
                continue
            if rn in all_contract_rvas or canon in all_contract_rvas:
                emit("exempt", "approved-contract",
                     f"{np}:{line}: calls original {target_desc} ({size_str}, {name}) [exempt: approved contract]")
                continue
            if rn in ours_by_rva or canon in ours_by_rva:
                target_entry = ours_by_rva.get(canon) or ours_by_rva.get(rn)
                emit("stale", f"already {target_entry.get('status')}",
                     f"{np}:{line}: calls original {target_desc} ({target_entry.get('name', name)} is already "
                     f"{target_entry.get('status')} in {target_entry.get('src', '?')})")
                continue
            if rn in library_rvas or canon in library_rvas:
                emit("exempt", "established-library",
                     f"{np}:{line}: calls original {target_desc} ({size_str}, {name}) [exempt: established library match]")
                continue
            if fn is None:
                continue  # origcalls.check already flags "not a function start"

            caller_subs, caller_ev, caller_rvas = _caller_subsystems(
                np, rn, entries_by_src, base_entries_by_rva, subsystems_map, subsystem_groups
            )
            waiver = _match_cycle_waiver(cycle_waivers, np, caller_rvas, canon)
            if waiver is not None:
                emit("exempt", "cycle-waiver",
                     f"{np}:{line}: calls original {target_desc} ({size_str}, {name}) "
                     f"[exempt: cycle waiver ({waiver['decision']}; follow-up: {waiver['follow_up']})]",
                     caller_subs=caller_subs)
                continue

            callee_sub, callee_ev = _callee_subsystem(rn, canon, subsystems_map, base_entries_by_rva, subsystem_groups)
            is_small = (size is None) or (size <= small_limit)
            if callee_sub is None or not caller_subs:
                if is_small:
                    emit("warning", "uncertain-subsystem",
                         f"{np}:{line}: new small original_calls dependency {target_desc} ({size_str}, {name}) "
                         f"has missing/uncertain subsystem (caller: {caller_ev}; callee: {callee_ev}): "
                         "verify subsystem and implement bottom-up if same-subsystem",
                         caller_subs=caller_subs, callee_sub=callee_sub, callee_ev=callee_ev)
                else:
                    emit("advisory", "large-uncertain",
                         f"{np}:{line}: calls original {target_desc} ({size_str}, {name}) "
                         f"[advisory: > {small_limit} B, subsystem uncertain ({callee_ev})]",
                         caller_subs=caller_subs, callee_sub=callee_sub, callee_ev=callee_ev)
            elif callee_sub in caller_subs:
                if is_small:
                    emit("error", "small-same-subsystem",
                         f"{np}:{line}: new small same-subsystem original_calls dependency {target_desc} "
                         f"({size_str} <= {small_limit} B, subsystem {callee_sub}, {name}): "
                         "implement bottom-up before callers (or obtain a coordinator waiver in db/cycle-waivers.jsonl)",
                         caller_subs=caller_subs, callee_sub=callee_sub, callee_ev=callee_ev)
                else:
                    emit("advisory", "large-same-subsystem",
                         f"{np}:{line}: calls original {target_desc} ({size_str}, {name}) "
                         f"[advisory: same-subsystem > {small_limit} B ({callee_sub})]",
                         caller_subs=caller_subs, callee_sub=callee_sub, callee_ev=callee_ev)
            else:
                emit("advisory", "cross-subsystem",
                     f"{np}:{line}: calls original {target_desc} ({size_str}, {name}) "
                     f"[advisory: cross-subsystem {'/'.join(sorted(caller_subs))} -> {callee_sub}]",
                     caller_subs=caller_subs, callee_sub=callee_sub, callee_ev=callee_ev)
    return findings


def check_new_dependencies(branch_found, base_found, entries, **kwargs):
    """Return `(errors, warnings, advisories)` for newly introduced OriginalFunction edges."""
    findings = classify_new_dependencies(branch_found, base_found, entries, **kwargs)
    errors = [f["message"] for f in findings if f["kind"] == "error"]
    warnings = [f["message"] for f in findings if f["kind"] == "warning"]
    advisories = [f["message"] for f in findings if f["kind"] in ("advisory", "exempt", "grandfathered")]
    return errors, warnings, advisories


def source_files(root=None):
    root = Path(root or tsdb.ROOT)
    return {str(p.relative_to(root)).replace("\\", "/"): p.read_text(encoding="utf-8", errors="replace")
            for p in (root / "src").rglob("*") if p.suffix in (".cpp", ".h")}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    ap.add_argument("-v", action="store_true")
    ap.add_argument("--stale", action="store_true",
                    help="list status entries (any group) whose original_calls name an RVA that has a replacement")
    args = ap.parse_args()
    entries = tsdb.status_entries()
    thunk_warn = thunk_following_warning()
    if thunk_warn:
        print("warning: origcalls: " + thunk_warn, file=sys.stderr)
    if args.stale:
        lines = stale_lines(entries)
        for line in lines:
            print(line)
        print(f"{len(lines)} stale original_calls declaration(s)")
        sys.exit(1 if lines else 0)
    funcs = {f["rva"]: f for f in tsdb.functions()}
    found = scan(source_files())
    problems, warnings = check(found, entries, funcs)
    for w in warnings:
        print("warning: " + w, file=sys.stderr)
    for p in problems:
        print("problem: " + p, file=sys.stderr)
    if not args.check:
        names = {n["rva"]: n["name"] for n in tsdb.jsonl("names.jsonl")}
        callers = defaultdict(set)
        for path, sites in found.items():
            for line, rva in sites:
                if rva:
                    callers[rva].add(path if not args.v else f"{path}:{line}")
        total = sum(funcs.get(r, {}).get("size", 0) for r in callers)
        print(f"{len(callers)} original functions called from src/ ({total:,} bytes of original code)")
        for rva in sorted(callers, key=lambda r: -funcs.get(r, {}).get("size", 0)):
            f = funcs.get(rva, {})
            print(f"  {rva:>9}  {f.get('size', 0):6}B  {names.get(rva, f.get('name', '?'))[:50]:50}  "
                  f"<- {', '.join(sorted(callers[rva]))[:90]}")
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()
