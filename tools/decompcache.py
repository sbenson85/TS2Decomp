#!/usr/bin/env python3
"""A conservative cache of tools/ghidra.py's `decompile --callees` text for tools/dossier.py.

  local/decomp-cache/<ledger version>/<rva>.c     in the main checkout, shared by its worktrees; never committed

An entry is reused only while nothing the text depends on has changed. The ledger version is a SHA-256 over
  - this checkout's facts: db/annotations.jsonl, names.jsonl, functions.jsonl, methods/, and db/status/ (the callee list
    prints each callee's name and status);
  - tools/ghidra.py, which formats the text;
  - the running Ghidra server's state: its process, its own ledger version and its facts file. Any lane's `annotate`
    changes the shared program before the fact reaches anyone's db/, so db/ alone would serve stale names.
With no server answering there is no version, so nothing is read or written. An answer that arrives after the server's
state moved is not stored. Versions unused for KEEP_DAYS are deleted when a cache is opened.
"""
import hashlib
import os
import re
import shutil
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import tsdb  # noqa: E402

LEDGER_FILES = ("db/annotations.jsonl", "db/names.jsonl", "db/functions.jsonl")
LEDGER_DIRS = ("db/methods", "db/status")
FORMATTER = Path(__file__).resolve().parent / "ghidra.py"
KEEP_DAYS = 7
VERSION_DIR = re.compile(r"[0-9a-f]{64}")
NO_FUNCTION = "Decompile: no function at"


def ledger_inputs(root):
    """The db/ files that decide the text, in a fixed order; the ones that don't exist are left out."""
    root = Path(root)
    files = [root / name for name in LEDGER_FILES]
    for folder in LEDGER_DIRS:
        files += sorted((root / folder).glob("*.jsonl"))
    return [f for f in files if f.is_file()]


def ledger_version(root=None, server_state=""):
    """SHA-256 of the ledger inputs (each file's path and contents), the formatter and the server's state."""
    root = Path(tsdb.ROOT if root is None else root)
    h = hashlib.sha256()
    for path in ledger_inputs(root):
        h.update(path.relative_to(root).as_posix().encode() + b"\0")
        h.update(hashlib.sha256(path.read_bytes()).digest())
    h.update(FORMATTER.read_bytes())
    h.update(f"\0{server_state}".encode())
    return h.hexdigest()


def server_state():
    """What identifies the annotated program the shared server holds now, or None when no server answers."""
    import ghidra
    s = ghidra.running()
    if not s:
        return None
    try:
        facts = os.stat(s.get("facts") or "").st_mtime_ns
    except OSError:
        facts = 0
    return f"pid {s.get('pid')} ledger {s.get('ledger_version')} facts {facts}"


class DecompCache:
    """The entries of one ledger version. `state` is asked again before each store."""

    def __init__(self, folder, version, state=None, probe=None):
        self.base = Path(folder)
        self.folder = self.base / version
        self.state = state
        self.probe = probe

    def path(self, rva):
        return self.folder / f"{rva:#x}.c"

    def get(self, rva):
        try:
            return self.path(rva).read_text(encoding="utf-8") or None
        except (OSError, UnicodeDecodeError):
            return None

    def put(self, rva, text):
        """Stores a complete answer. Returns whether it did: not for an empty or no-function answer, one given by a
        server whose state has moved on, or when the folder can't be written."""
        if not text.strip() or NO_FUNCTION in text:
            return False
        if self.probe is not None and self.probe() != self.state:
            return False
        path = self.path(rva)
        part = path.with_name(f"{path.name}.{os.getpid()}.part")
        try:
            path.parent.mkdir(parents=True, exist_ok=True)
            part.write_text(text, encoding="utf-8")
            os.replace(part, path)
        except OSError:
            part.unlink(missing_ok=True)
            return False
        return True

    def prune(self, now=None, keep_days=KEEP_DAYS):
        """Marks this version as used and deletes the other versions not used for keep_days."""
        now = time.time() if now is None else now
        if self.folder.is_dir():
            os.utime(self.folder)
        for d in self.base.iterdir() if self.base.is_dir() else ():
            if d != self.folder and VERSION_DIR.fullmatch(d.name) and now - d.stat().st_mtime > keep_days * 86400:
                shutil.rmtree(d, ignore_errors=True)


def open_cache(root=None, folder=None, probe=server_state):
    """The cache for this checkout's facts and the server's program, or None when no server answers."""
    state = probe()
    if state is None:
        return None
    folder = tsdb.main_root() / "local" / "decomp-cache" if folder is None else Path(folder)
    cache = DecompCache(folder, ledger_version(root, state), state, probe)
    cache.prune()
    return cache
