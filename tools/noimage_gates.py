"""The image-free programs' no-image gates against their expected counts (lane 261127i): a merge check.

Usage: noimage_gates.py [--no-build] [--config Release] [--expected tools/noimage_gates.json]
                        [--program NAME ...] [--receipt build/noimage_gates.json]
       noimage_gates.py --self-test

Every program CMakeLists.txt links against ts2core_noimage (gmdc_decode, render_object, ...) is built, all of them in
one ninja run (Invoke-Build noimage_gates_all; a --program run builds only what it names). Then each program's gate is
read on its own with `noimage.py --gate <program>`: the distinct image references left in linked code and whether the
trap is linked. When the one run succeeds, every program it covers is up to date. When it fails, a program that wrote a
new map is read from it (a build its own gate fails still writes the map), and each of the others is built by itself,
which tells one that was up to date from one that doesn't build. A program without a map from that, or that reads as
clean but has no exe, fails.
Each is compared with tools/noimage_gates.json (committed: the ratchet is about our build, not a fact about the game,
so it sits with the tools rather than in db/). Exit 1 when a count rises, the trap is newly linked, a program has no
expected entry (add it), or a build fails before writing a fresh map (a compile or link error, not the gate). A count
that falls is reported (lower the file in the same commit); it never fails.
An entry with "trap": true is a program that still refers to the image (boot_check, boot_window): its count is held at most at its
entry's, and it must have an exe, since no gate of its own deletes that. Every other entry must be at 0 refs without the
trap for the receipt to say `passed` (holds()).
"unwired_factories" there is no program: it holds the number of COM class factories that are still the game's
(gen_com_factories.py --stats, "open"), which no reference count shows, since a standalone exe registers a stand-in for them
(standalone/unbuilt_factories.cpp). A full run fails when it rises, and says when it can be lowered.
--no-build reads the maps already in build/ (a dry run: what the last builds say, no build cost; a stale map is
flagged). --self-test checks the comparison and the parsing on made-up results, with no build and no map.
For one program's references by function: noimage.py --gate <program> --by-function --no-save.
"""
import argparse
import datetime
import hashlib
import json
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import activebuilds  # noqa: E402
import gen_com_factories  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
EXPECTED = ROOT / "tools" / "noimage_gates.json"
AGGREGATE = "noimage_gates_all"  # the CMake target of every program, and the library they all link
LIBRARY = "ts2core_noimage_lib"
MAX_READERS = 4  # gates read at once (each reads the map's objects, a few seconds of one thread)
RECEIPT_VERSION = 1
FACTORIES = "unwired_factories"
TRIGGER_PATHS = ("standalone/owned_statics.cpp", "src/game/import_slots.h")
PROGRAM = re.compile(r"target_link_libraries\(\s*(\w+)\s+PRIVATE\s+ts2core_noimage\b")
GATE = re.compile(r"^noimage gate (\S+): (\d+) image reference\(s\).*; the trap (is|is not) linked\s*$", re.M)


def programs(root=None):
    base = Path(root) if root is not None else ROOT
    cm = base / "CMakeLists.txt"
    if not cm.is_file():
        return []
    return PROGRAM.findall(cm.read_text(encoding="utf-8", errors="replace"))


def _sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def _git_head(root):
    try:
        r = subprocess.run(["git", "rev-parse", "HEAD"], cwd=root, capture_output=True, text=True, timeout=10)
        return r.stdout.strip() if r.returncode == 0 and r.stdout.strip() else None
    except (OSError, subprocess.SubprocessError):
        return None


def input_fingerprints(root=None):
    """SHA-256 map of inputs that invalidate a no-image gate receipt (sorted POSIX repo-relative paths)."""
    base = Path(root) if root is not None else ROOT
    paths = set()
    for rel in (*TRIGGER_PATHS, "CMakeLists.txt", "tools/noimage_gates.json"):
        p = base / rel
        if p.is_file():
            paths.add(rel)
    standalone = base / "standalone"
    if standalone.is_dir():
        for p in standalone.rglob("*"):
            if p.is_file():
                paths.add(p.relative_to(base).as_posix())
    return {rel: _sha256(base / rel) for rel in sorted(paths)}


def artifact_fingerprint(root, name, config):
    """SHA-256 of one built gate's exe/map files when present."""
    base = Path(root)
    exe = base / "build" / config / f"{name}.exe"
    mp = base / "build" / config / f"{name}.map"
    return {
        "exe_sha256": _sha256(exe) if exe.is_file() else None,
        "map_sha256": _sha256(mp) if mp.is_file() else None,
    }


def artifact_fingerprints(root, names, config):
    """SHA-256 of built gate exe/map files when present (so later rebuilds without rerunning gates are detectable)."""
    return {name: artifact_fingerprint(root, name, config) for name in names}


def holds(result):
    """Whether a gate's receipt entry is good: 0 refs with the trap not linked, or, for a program expected to link the trap
    ("trap": true in noimage_gates.json), no more refs than its entry allows."""
    if not isinstance(result, dict) or result.get("failed") is not False or result.get("stale"):
        return False
    refs = result.get("refs")
    if result.get("expected_trap") is True:
        return isinstance(refs, int) and refs <= (result.get("expected_refs") or 0)
    return refs == 0 and result.get("trap") is False


def build_receipt(root, config, expected_gates, gate_results, full, no_build, failed, exit_code,
                  inputs=None, artifacts=None):
    """Build a deterministic JSON receipt dict for a noimage_gates run.
    `passed` requires a full run with 0 failed and every configured gate as it should be (holds()).
    Pass `inputs` captured before the gate loop and per-gate `artifacts` captured right after each gate()
    call so mid-run edits never masquerade as matching the tested build."""
    base = Path(root)
    all_hold = bool(gate_results) and all(holds(g) for g in gate_results.values())
    passed = bool(full) and failed == 0 and exit_code == 0 and all_hold and set(expected_gates) <= set(gate_results)
    return {
        "version": RECEIPT_VERSION,
        "timestamp": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "head": _git_head(base),
        "config": config,
        "full": bool(full),
        "no_build": bool(no_build),
        "passed": passed,
        "failed": int(failed),
        "exit_code": int(exit_code),
        "expected_gates": list(expected_gates),
        "gates": dict(sorted(gate_results.items())),
        "inputs": inputs if inputs is not None else input_fingerprints(base),
        "artifacts": dict(sorted((artifacts if artifacts is not None else artifact_fingerprints(base, sorted(gate_results), config)).items())),
    }


def write_receipt(path, receipt):
    """Atomically write receipt JSON."""
    target = Path(path)
    target.parent.mkdir(parents=True, exist_ok=True)
    tmp = target.with_name(f"{target.name}.{os.getpid()}.tmp")
    try:
        tmp.write_text(json.dumps(receipt, indent=2, sort_keys=True) + "\n", encoding="utf-8")
        os.replace(tmp, target)
    except Exception:
        tmp.unlink(missing_ok=True)
        raise


def parse_gate(text):
    """noimage.py --gate's last line -> (refs, trap linked), or None."""
    m = GATE.search(text)
    return (int(m.group(2)), m.group(3) == "is") if m else None


def compare(name, got, expected):
    """-> (failed, line). got: (refs, trap) or None; expected: {"refs", "trap"} or None."""
    if got is None:
        return True, f"{name}: no gate result"
    refs, trap = got
    now = f"{refs} ref(s), trap {'linked' if trap else 'not linked'}"
    if expected is None:
        return True, f"{name}: {now}; no entry in {EXPECTED.name} (add one)"
    want_refs, want_trap = expected["refs"], expected["trap"]
    if refs > want_refs:
        return True, f"{name}: {now}; ROSE from {want_refs} (noimage.py --gate {name} --by-function --no-save)"
    if trap and not want_trap:
        return True, f"{name}: {now}; the trap is newly linked (expected not)"
    if refs < want_refs or (want_trap and not trap):
        return False, f"{name}: {now}; better than expected {want_refs}: lower {EXPECTED.name} in this commit"
    return False, f"{name}: {now}; as expected"


def check_factories(root, expected):
    """-> (failed, line) for the number of class factories still the game's, or None when the expected file doesn't hold it."""
    if expected is None:
        return None
    try:
        now = gen_com_factories.open_count(Path(root))
    except (OSError, ValueError) as ex:
        return True, f"{FACTORIES}: no count ({ex})"
    if now > expected:
        return True, f"{FACTORIES}: {now}; ROSE from {expected} (gen_com_factories.py --stats --open)"
    if now < expected:
        return False, f"{FACTORIES}: {now}; better than expected {expected}: lower {EXPECTED.name} in this commit"
    return False, f"{FACTORIES}: {now}; as expected"


def has_map(name, config, since=0.0):
    """Whether the program has a map with something in it, written at or after `since`."""
    mapfile = ROOT / "build" / config / f"{name}.map"
    return mapfile.exists() and mapfile.stat().st_size > 0 and mapfile.stat().st_mtime >= since


def invoke_build(name, config, log):
    """Invoke-Build of one CMake target (it registers with activebuilds.py and keeps to its share); True when it
    succeeded."""
    cmd = (f". .\\tools\\common.ps1; try {{ Invoke-Build '{name}' -Config {config}; 'NOIMAGE-GATES BUILD OK' }} "
           f"catch {{ \"NOIMAGE-GATES BUILD FAILED: $_\" }}")
    r = subprocess.run(["powershell", "-NoProfile", "-Command", cmd], cwd=ROOT, capture_output=True, text=True,
                       errors="replace")
    with open(log, "a", encoding="utf-8", errors="replace") as out:
        out.write(f"==== {name}\n{r.stdout}{r.stderr}")
    return "NOIMAGE-GATES BUILD OK" in r.stdout


def build(name, config, log):
    """True when the build succeeded (an up-to-date program writes no new map) or failed after writing a fresh map (the
    gate deleted the exe: the count is read from the map)."""
    start = time.time()
    return has_map(name, config, 0.0 if invoke_build(name, config, log) else start - 1)


def aggregate_members():
    """The programs the aggregate target builds, as the last configure wrote them."""
    try:
        return set((ROOT / "build" / f"{AGGREGATE}.txt").read_text(encoding="utf-8").split())
    except OSError:
        return set()


def build_all(names, config, log):
    """Builds the programs in one ninja run -> {name: whether its map is that of the current sources}."""
    start = time.time()
    ok = invoke_build(AGGREGATE, config, log)
    members = aggregate_members()  # after the build, which configures when CMakeLists.txt changed
    built = {name: name in members and has_map(name, config, 0.0 if ok else start - 1) for name in names}
    rest = [name for name in names if not built[name]]
    if not rest:
        return built
    # A stale map must not pass for an up-to-date one: ask each program's own build. When the library they all link
    # doesn't build, none of them does.
    if not ok and len(rest) > 1 and not invoke_build(LIBRARY, config, log):
        return built
    for name in rest:
        built[name] = build(name, config, log)
    return built


def readers():
    """How many gates to read at once: this machine's share for one of the active builds, at most MAX_READERS."""
    try:
        active = len(activebuilds.live(activebuilds.registry()))
    except OSError:
        return 1
    return min(MAX_READERS, activebuilds.share(active + 1))


def read_gate(name, config):
    """(the gate's result, its artifacts' fingerprints right after it)."""
    got = gate(name, config)
    try:
        return got, artifact_fingerprint(ROOT, name, config)
    except OSError:
        return got, {"exe_sha256": None, "map_sha256": None}


def gate(name, config):
    r = subprocess.run([sys.executable, "-I", str(ROOT / "tools" / "noimage.py"), "--gate", name, "--config", config,
                        "--no-save"], cwd=ROOT, capture_output=True, text=True, errors="replace")
    return parse_gate(r.stdout)


def self_test():
    cases = [
        ((0, False), {"refs": 0, "trap": False}, False, "as expected"),
        ((15, True), {"refs": 0, "trap": False}, True, "ROSE"),
        ((2, True), {"refs": 2, "trap": True}, False, "as expected"),
        ((1, True), {"refs": 2, "trap": True}, False, "better"),
        ((0, False), {"refs": 2, "trap": True}, False, "better"),
        ((0, True), {"refs": 0, "trap": False}, True, "newly linked"),
        ((0, False), None, True, "no entry"),
        (None, {"refs": 0, "trap": False}, True, "no gate result"),
    ]
    bad = 0
    for got, want, fail, word in cases:
        f, line = compare("p", got, want)
        if f != fail or word not in line:
            bad += 1
            print(f"SELF-TEST FAIL: {got} vs {want}: {f} {line!r} (wanted {fail}, '{word}')")
    for text, want in (("x\nnoimage gate gmdc_decode: 0 image reference(s); the trap is not linked\n", (0, False)),
                       ("noimage gate render_object: 2 image reference(s) at 0x0, 0xe7c7f4; the trap is linked", (2, True)),
                       ("noimage gate x: no map at build/Release/x.map", None)):
        if parse_gate(text) != want:
            bad += 1
            print(f"SELF-TEST FAIL: parse {text!r} -> {parse_gate(text)}, wanted {want}")
    ok, ratcheted = {"failed": False, "stale": False}, {"expected_refs": 2, "expected_trap": True}
    clean = {"expected_refs": 0, "expected_trap": False}
    receipts = [
        ({**ok, **clean, "refs": 0, "trap": False}, True),
        ({**ok, **clean, "refs": 1, "trap": True}, False),
        ({**ok, **clean, "refs": 0, "trap": True}, False),
        ({**ok, **clean, "expected_refs": 1, "refs": 1, "trap": False}, False),
        ({**ok, **ratcheted, "refs": 2, "trap": True}, True),
        ({**ok, **ratcheted, "refs": 0, "trap": False}, True),
        ({**ok, **ratcheted, "refs": 3, "trap": True}, False),
        ({**ok, **ratcheted, "refs": 2, "trap": True, "stale": True}, False),
        ({**ok, **ratcheted, "refs": None, "trap": None}, False),
    ]
    for result, want in receipts:
        if holds(result) != want:
            bad += 1
            print(f"SELF-TEST FAIL: holds({result}) is not {want}")
    found = programs()
    if "gmdc_decode" not in found:
        bad += 1
        print(f"SELF-TEST FAIL: CMakeLists.txt programs {found} lack gmdc_decode")
    print(f"noimage gates self-test: {len(cases) + len(receipts) + 4} checks, {bad} failed")
    return 1 if bad else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--no-build", action="store_true", help="read the maps in build/ without building (dry run)")
    ap.add_argument("--config", default="Release")
    ap.add_argument("--expected", default=str(EXPECTED))
    ap.add_argument("--log", default=str(ROOT / "build" / "noimage_gates-build.out"), help="the builds' output")
    ap.add_argument("--program", action="append", default=[], help="check only named gate program(s) (partial run)")
    ap.add_argument("--receipt", help="write JSON receipt here (default build/noimage_gates.json on full runs)")
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args()
    if args.self_test:
        return self_test()
    expected = {k: v for k, v in json.loads(Path(args.expected).read_text(encoding="utf-8")).items() if not k.startswith("_")}
    factories = expected.pop(FACTORIES, None)
    all_names = programs()
    requested = [p.strip() for item in args.program for p in item.split(",") if p.strip()]
    if requested:
        unknown = [p for p in requested if p not in all_names]
        if unknown:
            print(f"noimage gates: unknown program(s): {', '.join(unknown)} (known: {', '.join(all_names)})")
            return 2
        names = list(dict.fromkeys(requested))
        is_full = set(names) == set(all_names)
    else:
        names = all_names
        is_full = True
    if not args.no_build:
        Path(args.log).parent.mkdir(exist_ok=True)
        Path(args.log).write_text("", encoding="utf-8")
    failed = 0
    any_stale = False
    gate_results = {}
    gate_artifacts = {}
    start_inputs = input_fingerprints(ROOT)
    built = {}
    if not args.no_build:
        t = time.time()
        if is_full:
            built = build_all(names, args.config, args.log)
        else:
            built = {name: build(name, args.config, args.log) for name in names}
        print(f"noimage gates: built in {time.time() - t:.0f} s", flush=True)
    to_read = [name for name in names if args.no_build or built[name]]
    with ThreadPoolExecutor(max_workers=readers()) as pool:
        results = dict(zip(to_read, pool.map(lambda name: read_gate(name, args.config), to_read)))
    for name in names:
        stale = False
        note = ""
        if args.no_build:
            mapfile = ROOT / "build" / args.config / f"{name}.map"
            # noimage.py reads the objects as they are now: one rebuilt since the link (a difftest build) makes the
            # map and the objects disagree.
            objs = ROOT / "build" / "CMakeFiles" / "ts2core.dir" / args.config
            newest = max((p.stat().st_mtime for p in [*objs.rglob("*.obj"), *(ROOT / "standalone").rglob("*.cpp")]),
                         default=0)
            stale = mapfile.exists() and newest > mapfile.stat().st_mtime
            if stale:
                any_stale = True
            note = " (stale: sources or ts2core objects newer than the map; build it for a true count)" if stale else ""
        else:
            if not built[name]:
                failed += 1
                gate_results[name] = {
                    "refs": None,
                    "trap": None,
                    "expected_refs": expected.get(name, {}).get("refs"),
                    "expected_trap": expected.get(name, {}).get("trap"),
                    "failed": True,
                    "stale": False,
                }
                print(f"{name}: the build wrote no fresh map (a compile or link error: {args.log})")
                continue
        got, gate_artifacts[name] = results[name]
        f, line = compare(name, got, expected.get(name))
        if not args.no_build and got == (0, False) and gate_artifacts[name]["exe_sha256"] is None:
            f, line = True, f"{name}: the map is clean but there is no exe: its link or map check failed ({args.log})"
        elif not args.no_build and expected.get(name, {}).get("trap") and gate_artifacts[name]["exe_sha256"] is None:
            f, line = True, f"{name}: there is no exe: its link failed ({args.log})"
        failed += f
        gate_results[name] = {
            "refs": got[0] if got is not None else None,
            "trap": got[1] if got is not None else None,
            "expected_refs": expected.get(name, {}).get("refs"),
            "expected_trap": expected.get(name, {}).get("trap"),
            "failed": bool(f),
            "stale": bool(stale),
        }
        print(line + note)
    for name in sorted(expected.keys() - set(all_names)):
        print(f"{name}: in {Path(args.expected).name} but no longer a program in CMakeLists.txt (remove it)")
    factory_line = check_factories(ROOT, factories) if is_full else None
    if factory_line:
        failed += factory_line[0]
        print(factory_line[1])
    exit_code = 1 if failed else 0
    write_default = is_full and args.config == "Release"
    if write_default or args.receipt:
        receipt_path = Path(args.receipt) if args.receipt else (ROOT / "build" / "noimage_gates.json")
        # On a --no-build run with stale maps, record passed=False so stale maps never masquerade as fresh.
        effective_rc = 1 if (exit_code or any_stale) else 0
        receipt = build_receipt(
            ROOT, args.config, all_names, gate_results, is_full, args.no_build, failed, effective_rc,
            inputs=start_inputs, artifacts=gate_artifacts,
        )
        try:
            write_receipt(receipt_path, receipt)
        except OSError as ex:
            print(f"noimage gates: WARNING could not write receipt {receipt_path}: {ex}")
    elif not is_full:
        print("noimage gates: partial run; full receipt not updated")
    else:
        print(f"noimage gates: non-Release config ({args.config}); full Release receipt not updated")
    print(f"noimage gates: {len(names)} program(s){' and the factory count' if factory_line else ''}, {failed} failed")
    return exit_code


if __name__ == "__main__":
    sys.exit(main())
