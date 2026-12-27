#!/usr/bin/env python3
"""Tier A golden suite: runs the headless standalone programs on the real game assets and compares what they answer,
item by item, with a recorded baseline (docs/post-vanilla.md, 2.2).

  tools/py -I tools/golden_suite.py --list
  tools/py -I tools/golden_suite.py --record [--out FILE]   into local/baselines/golden-tier-a.json
  tools/py -I tools/golden_suite.py --check [FILE]
  options: --filter NAME (repeatable), --game-dir DIR, --config Release, --exe-dir DIR, --float-tol X, --pixel-tol N

The programs must be built already (build/<config>/): this tool never builds. It needs neither the game's executable nor
anything outside the standard library. The game folder is only read; the programs run in a temporary folder.

A baseline holds what the programs said about the game's assets (names, numbers, rendered pixels), so it is never
committed: --record refuses a path that git would track.

Every line a program prints becomes one or more items, each of a kind that says how it is compared:
  exact   counts, hashes, names, exit codes, whole lines: equal or not. Hashes and raw float bits printed as hex are
          exact too: no tolerance can be applied to them.
  float   numbers printed as decimals: equal within --float-tol, relative to the larger one (absolute below 1).
  pixels  a rendered picture: the same size, and no channel of any pixel further off than --pixel-tol (0 to 255).
Both tolerances are 0 unless given: the same build on the same machine repeats itself exactly.

Exit code: 0 when everything matches, 1 on a divergence, 2 when the suite could not run (no program, asset or baseline).
"""
import argparse
import base64
import contextlib
import ctypes
import dataclasses
import datetime
import hashlib
import json
import math
import os
import re
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SCHEMA = 1
EXACT, FLOAT, PIXELS = "exact", "float", "pixels"


class SuiteError(Exception):
    """The suite cannot run or the baseline cannot be used (exit code 2)."""


# ---- the programs ----------------------------------------------------------------------------------------------------

@dataclasses.dataclass(frozen=True)
class Run:
    """One command line. {game} is the game folder, {out} the temporary folder the program runs in."""
    name: str
    args: tuple = ()
    images: tuple = ()  # the BMP files it writes in {out}


@dataclasses.dataclass(frozen=True)
class Harness:
    name: str
    about: str
    runs: tuple
    rules: tuple        # how its lines become items (Rule); a line no rule knows is kept whole
    inputs: tuple = ()  # what it reads under the game folder; a plain path must exist, a pattern may match nothing


class Rule:
    """A line's pattern and the key of its items. A named group used in the key is part of it; every other group is an
    item, `<key>.<group>`, or just `<key>` for the group `value`. A group ending in _f holds floats, and `sections` the
    summaries' `<section><count>:<hash>` words. The keys of a `child` line go under the last `parent` line's."""

    def __init__(self, pattern, key, parent=False, child=False):
        self.pattern = re.compile(pattern)
        self.key, self.parent, self.child = key, parent, child

    def line_key(self, match):
        return self.key.format(**{k: v or "" for k, v in match.groupdict().items()})

    def items(self, line):
        match = self.pattern.fullmatch(line)
        if not match:
            return None
        key, out = self.line_key(match), []
        for group, text in match.groupdict().items():
            if text is None or "{" + group + "}" in self.key:
                continue
            if group == "sections":
                out += section_items(key, text)
            elif group == "value":
                out.append(exact(key, text))
            elif group.endswith("_f"):
                out.append(item(f"{key}.{group[:-2]}", FLOAT, parse_floats(text)))
            else:
                out.append(exact(f"{key}.{group}", text))
        return out


def item(key, kind, value):
    return {"key": key, "kind": kind, "value": value}


def exact(key, text):
    """An exact item: a number when the text is a plain decimal integer, so that a report can give the difference."""
    return item(key, EXACT, int(text) if re.fullmatch(r"-?(0|[1-9]\d{0,17})", text) else text)


def section_items(key, text):
    out = []
    for word in text.split():
        name, _, digest = word.partition(":")
        section, count = re.fullmatch(r"([A-Za-z]+)(\d*)", name).groups()
        if count:
            out.append(exact(f"{key}.{section}.count", count))
        out.append(item(f"{key}.{section}.hash", EXACT, digest))
    return out


def parse_float(word):
    """A number as printf's %g writes it (the Windows runtime's "-nan(ind)" and "inf" included)."""
    word = word.lower()
    if "nan" in word:
        return math.nan
    return float(word)


def parse_floats(text):
    return [parse_float(word) for word in text.split()]


SECTIONS = r"(?P<sections>\S+:[0-9a-f]{16}(?: \S+:[0-9a-f]{16})*)"
# A line of the loading programs' --answers.
ANSWER = Rule(r"(?P<section>[A-Z]) (?P<what>[^:]*): ?(?P<value>.*)", "{section} {what}")

GMDC_RULES = (
    Rule(r".*: (?P<value>\d+) GMDC resources", "resources"),
    Rule(r"GMDC (?P<value>group .*)", "key"),
    Rule(r"(?P<what>elements|linkages|groups|transforms|name pairs): (?P<value>\d+)", "{what}"),
    Rule(r"  \[(?P<n>\d+)\] (?P<identity>identity .*): (?P<bytes>\d+) bytes, (?P<indices>\d+) indices", "element {n}",
         parent=True),
    Rule(r"      (?P<vertices>\d+) vertices, bounds \((?P<low_f>.*)\) - \((?P<high_f>.*)\)", "positions",
         child=True),
    Rule(r'  \[(?P<n>\d+)\] "(?P<name>.*)" prim (?P<prim>\d+), (?P<indices>\d+) indices, link (?P<link>\d+), '
         r"(?P<bones>\d+) bones", "group {n}"),
    Rule(r"subset meshes: (?P<subsets>\d+), bounding mesh: (?P<bounding>\w+)", "meshes"),
    Rule(r"summary " + SECTIONS, "summary"),
)


class ChannelRule(Rule):
    """anim_eval's channel line: its name and type, then a group of floats for each time it was evaluated at, with a
    "!" after a group the channel did not answer."""

    def __init__(self):
        super().__init__(r'    channel (?P<n>\d+) (?P<id>".*" type 0x[0-9a-f]{8}):(?P<samples>(?: \((?: \S+)* \)!?)*)',
                         "channel {n}", child=True)

    def items(self, line):
        match = self.pattern.fullmatch(line)
        if not match:
            return None
        key, samples = self.line_key(match), re.findall(r" \(((?: \S+)*?) \)(!?)", match["samples"])
        out = [exact(f"{key}.id", match["id"]),
               item(f"{key}.answered", EXACT, "".join("n" if failed else "y" for _, failed in samples))]
        return out + [item(f"{key}.sample {i}", FLOAT, parse_floats(text)) for i, (text, _) in enumerate(samples)]


ANIM_RULES = (
    Rule(r"(?P<value>\d+) animation resources", "resources"),
    # One item per resource (a package holds thousands); a report names the section that differs.
    Rule(r"(?P<key>group \S+ instance \S+ resource \S+) summary (?P<value>.*)", "{key}"),
    Rule(r"total (?P<resources>\d+) resources, (?P<failed>\d+) failed: (?P<counts>.*) all:(?P<hash>\w+)", "total"),
    Rule(r'(?P<name>".*"): length (?P<length_f>\S+), (?P<targets>\d+) targets, (?P<events>\d+) event keys',
         "animation"),
    Rule(r"  target (?P<n>\d+) (?P<value>.*)", "target {n}", parent=True),
    Rule(r"    chain (?P<n>\d+) (?P<value>.*)", "chain {n}", child=True),
    ChannelRule(),
)

PICTURE_RULE = Rule(r"wrote (?P<file>.*) \((?P<value>\d+x\d+)\)", "wrote {file}")

LOT_GEOMETRY_RULES = (
    PICTURE_RULE,
    Rule(r"lot (?P<package>\S.*): (?P<value>\d+ x \d+) tiles", "size of {package}"),
    Rule(r"lot geometry summary: lot (?P<lot>\d+) world (?P<world>\S+) levels (?P<levels>\d+) floors (?P<floors>\d+) "
         r"hash (?P<hash>\w+)", "world"),
    Rule(r"lot geometry scene: nodes (?P<nodes>\d+) depth (?P<depth>\d+) shapes (?P<shapes>\d+) "
         r"geometry nodes (?P<geometry>\d+) placement (?P<placement>\w+)", "scene"),
    Rule(r"lot geometry (?P<surface>[^:]+): nodes (?P<nodes>\d+) subsets (?P<subsets>\d+) vertices (?P<vertices>\d+) "
         r"drawn (?P<drawn>\d+) hash (?P<drawhash>\w+)(?:; triangles (?P<triangles>\d+) hash (?P<meshhash>\w+))?"
         r"; box (?P<low_f>.*) to (?P<high_f>.*)", "{surface}"),
)

UI_RULES = (
    Rule(r"  (?P<result>OK|FAIL) (?P<id>0x\w+) (?P<value>.*)", "script {id} {result}"),
    Rule(r"script (?P<id>0x\w+): (?P<value>.*)", "script {id}"),
    Rule(r"ui_tree --all: total=(?P<total>\d+) standard=(?P<ok>\d+)/(?P<standard>\d+) ok \(nodes=(?P<nodes>\d+), .*\) "
         r"custom_with_missing_clsid=(?P<custom>\d+) failed=(?P<failed>\d+)", "all"),
    Rule(r"unregistered custom class ids \((?P<count>\d+)\): (?P<ids>.*)", "custom classes"),
)


class ScenarioRule(Rule):
    """bhav_run's scenario line: `[n] <the tree>: name=answer name=answer ...`, an item for each answer."""

    def __init__(self):
        super().__init__(r"  \[(?P<n>\d+)\] (?P<tree>.*?): (?P<answers>[^\s=]+=.*)", "scenario {n}")

    def items(self, line):
        match = self.pattern.fullmatch(line)
        if not match:
            return None
        key = self.line_key(match)
        answers = re.findall(r"([^\s=]+)=(\([^)]*\)|\[[^\]]*\]|\S+)", match["answers"])
        return [exact(f"{key}.tree", match["tree"])] + [exact(f"{key}.{name}", value) for name, value in answers]


BHAV_RULES = (
    ScenarioRule(),
    Rule(r"bhav_run: package=(?P<value>.*)", "package"),
    Rule(r"bhav_run scenarios: (?P<passed>\d+)/(?P<total>\d+) passed, deterministic_repeat=(?P<repeat>\w+)",
         "scenarios"),
    Rule(r"bhav_run bulk parse: (?P<trees>\d+) BHAVs parsed \((?P<nodes>\d+) nodes\), failed=(?P<failed>\d+) -> "
         r"(?P<result>\w+)", "bulk parse"),
)

ROUTE_RULES = (
    ANSWER,
    Rule(r"lot \d+: summary " + SECTIONS, "summary"),
    Rule(r"lot \d+: (?P<what>paths|plans) (?P<value>.*)", "{what}"),
)

TICK_RULES = (
    Rule(r"lot \d+: (?P<answers>\d+) answers, digest (?P<digest>\w+); (?P<choice>.*)", "summary"),
    Rule(r"deterministic_repeat=(?P<value>\w+)", "repeat"),
    Rule(r"(?P<what>[^:]+): ?(?P<value>.*)", "{what}"),
)

SIMS3D = "Base/TSData/Res/Sims3D"
HOOD = "Base/TSData/Res/UserData/Neighborhoods/N001"
LOT = 16
LOT_INPUTS = (  # what the programs that load a lot read, from every installed product
    f"{HOOD}/N001_Neighborhood.package", f"{HOOD}/Lots/N001_Lot{LOT}.package",
    "*/TSData/Res/Catalog/Patterns/*.package", "*/TSData/Res/Catalog/Materials/*.package",
    "*/TSData/Res/Catalog/Scripts/**/*", "*/TSData/Res/Config/*.txt", "*/TSData/Sys/*.ini",
)
GMDC_KEYS = (  # resources across the sizes, skinned ones among them: (package, instance)
    ("LightRigs", "ffe3c36b"), ("CASFace", "ff0fe939"), ("CASFace", "ff8ed2de"), ("Objects03", "ff6861b9"),
    ("Objects03", "ff4dfa7c"), ("Objects03", "ffd92cf4"), ("Sims03", "ffa34b22"), ("Sims03", "ff6e9c8f"),
)

HARNESSES = (
    Harness("gmdc_decode", "meshes read from their packages: elements, groups, bounds",
            tuple(Run(f"{package}-{instance}", (f"{{game}}/{SIMS3D}/{package}.package", instance))
                  for package, instance in GMDC_KEYS),
            GMDC_RULES, tuple(f"{SIMS3D}/{p}.package" for p in ("LightRigs", "CASFace", "Objects03", "Sims03"))),
    Harness("render_object", "one object drawn by Direct3D, with the base game's and the newest pack's shader scripts",
            (Run("base", (f"{{game}}/{SIMS3D}", "sculptureChinaVase_cres", "{out}/base.bmp"), ("base.bmp",)),
             Run("newest", (f"{{game}}/{SIMS3D}", "sculptureChinaVase_cres", "{out}/newest.bmp",
                            "{game}/EP9/TSData/Res/Materials/Materials.package"), ("newest.bmp",))),
            (Rule(r"CRES (?P<name>[^:]+): (?P<value>.*)", "{name}"), PICTURE_RULE),
            (f"{SIMS3D}/Textures.package", "Base/TSData/Res/Materials/Materials.package",
             "EP9/TSData/Res/Materials/Materials.package", f"{SIMS3D}/Objects0*.package")),
    Harness("lot_geometry", "a saved lot built and drawn from its four corners",
            (Run("lot", ("{game}/EP9", f"{{game}}/{HOOD}", str(LOT), "{out}/lot.bmp", "--diag"),
                 tuple(f"lot-{yaw}.bmp" for yaw in (45, 135, 225, 315))),),
            LOT_GEOMETRY_RULES,
            LOT_INPUTS + ("EP9/TSData/Res/Materials/Materials.package", "*/TSData/Res/Sims3D/*.package",
                          "*/TSData/Res/3D/*.package", "*/TSData/Res/Lights/**/*", "*/TSData/Res/Lighting/**/*",
                          "*/TSData/Res/Cameras/**/*", "*/TSData/Res/Terrain/**/*")),
    Harness("anim_eval", "every animation of two packages evaluated, two of them value by value",
            (Run("Objects00", (f"{{game}}/{SIMS3D}/Objects00.package", "--all")),
             Run("Sims00", (f"{{game}}/{SIMS3D}/Sims00.package", "--all")),
             Run("Objects00-0", (f"{{game}}/{SIMS3D}/Objects00.package", "--index", "0")),
             Run("Sims00-100", (f"{{game}}/{SIMS3D}/Sims00.package", "--index", "100"))),
            ANIM_RULES, (f"{SIMS3D}/Objects00.package", f"{SIMS3D}/Sims00.package")),
    Harness("lot_route", "the routing questions asked on a saved lot",
            (Run("lot", ("{game}/EP9", f"{{game}}/{HOOD}", str(LOT), "--answers")),), ROUTE_RULES, LOT_INPUTS),
    Harness("hood_load", "a saved neighbourhood loaded and questioned",
            (Run("N001", ("{game}/Base", f"{{game}}/{HOOD}", "--answers")),),
            (ANSWER, Rule(r"N001: summary " + SECTIONS, "summary")),
            (f"{HOOD}/N001_Neighborhood.package", f"{HOOD}/**/*.package", "Base/TSData/Sys/*.ini")),
    Harness("ui_tree", "every interface script built into a window tree",
            (Run("smoke", ("{game}/Base/TSData/Res/UI/ui.package",)),
             Run("all", ("{game}/Base/TSData/Res/UI/ui.package", "--all", "--verbose"))),
            UI_RULES, ("Base/TSData/Res/UI/ui.package",)),
    Harness("bhav_run", "shipped behaviour trees run, every shipped tree parsed",
            (Run("shipped", ("{game}/Base/TSData/Res/Objects/objects.package",)),),
            BHAV_RULES, ("Base/TSData/Res/Objects/objects.package",)),
    Harness("lot_tick", "a Sim on a saved lot choosing what to do",
            (Run("lot", ("{game}/EP9", f"{{game}}/{HOOD}", str(LOT), "--answers")),), TICK_RULES,
            LOT_INPUTS + ("EP9/TSData/Res/Objects/objects.package",)),
    Harness("lua_run", "the script interpreter's scripts (no game files)", (Run("scripts"),),
            (Rule(r"(?P<steps>\d+) steps, (?P<failures>\d+) failures", "totals"),)),
)


# ---- from a program's output to items --------------------------------------------------------------------------------

class Items:
    """A run's items in order, under unique keys (a key seen before gets #2, #3, ...)."""

    def __init__(self, prefix):
        self.prefix, self.list, self.seen = prefix, [], {}

    def add(self, entry):
        key = f"{self.prefix}: {entry['key']}"
        self.seen[key] = count = self.seen.get(key, 0) + 1
        self.list.append({**entry, "key": key if count == 1 else f"{key} #{count}"})


def normalise(text, places):
    """The machine's folders replaced by their placeholders ({"<game>": folder}), and the separators after them made
    '/', so that the same answer reads the same wherever it was recorded."""
    for name, folder in places.items():
        spelled = r"[\\/]".join(re.escape(part) for part in re.split(r"[\\/]", str(folder).rstrip("\\/")))
        text = re.sub(spelled + r"(?![^\\/:\"'\s])", lambda _, name=name: name, text, flags=re.IGNORECASE)
    names = "|".join(map(re.escape, places))
    return re.sub(rf"(?:{names})[\\/][^<:\"\r\n]*", lambda m: m[0].replace("\\", "/"), text)


def parse_output(rules, stdout, items):
    parent = ""
    for number, line in enumerate(stdout.splitlines(), 1):
        for rule in rules:
            found = rule.items(line)
            if found is None:
                continue
            if rule.parent:
                parent = rule.line_key(rule.pattern.fullmatch(line)) + " / "
            for entry in found:
                items.add({**entry, "key": parent + entry["key"]} if rule.child else entry)
            break
        else:
            if line.strip():
                items.add(item(f"line {number}", EXACT, line))


def read_bmp(data):
    """(width, height, rows of RGB bytes top to bottom) of an uncompressed 24- or 32-bit BMP."""
    if len(data) < 54 or data[:2] != b"BM":
        raise SuiteError("not a BMP file")
    offset, = struct.unpack_from("<I", data, 10)
    width, height, _, bits, compression = struct.unpack_from("<iiHHI", data, 18)
    if bits not in (24, 32) or compression != 0 or width <= 0 or height == 0:
        raise SuiteError(f"unsupported BMP: {width}x{height}, {bits} bits, compression {compression}")
    step, rows = bits // 8, abs(height)
    pitch = (width * step + 3) & ~3
    if len(data) < offset + pitch * rows:
        raise SuiteError("the BMP file is cut short")
    pixels = bytearray(width * rows * 3)
    for y in range(rows):
        start = offset + pitch * (rows - 1 - y if height > 0 else y)
        row = data[start:start + width * step]
        out = y * width * 3
        for channel in range(3):  # stored blue, green, red
            pixels[out + channel:out + width * 3:3] = row[2 - channel::step]
    return width, rows, bytes(pixels)


def picture(width, height, pixels):
    """A picture's value: its size, checksum, mean of each channel, and the pixels (a tolerance needs them)."""
    count = width * height
    return {"width": width, "height": height, "sha256": hashlib.sha256(pixels).hexdigest(),
            "mean": [round(sum(pixels[c::3]) / count, 4) for c in range(3)],
            "zlib": base64.b64encode(zlib.compress(pixels, 9)).decode("ascii")}


def picture_pixels(value):
    pixels = zlib.decompress(base64.b64decode(value["zlib"]))
    if len(pixels) != value["width"] * value["height"] * 3 or hashlib.sha256(pixels).hexdigest() != value["sha256"]:
        raise SuiteError("a picture's pixels do not match its checksum")
    return pixels


# ---- running ---------------------------------------------------------------------------------------------------------

def run_harness(harness, exe, game, timeout):
    """The items of every run of a program."""
    out = []
    for run in harness.runs:
        items = Items(run.name)
        with tempfile.TemporaryDirectory(prefix="golden-") as folder:
            work = Path(folder).resolve()
            places = {"<game>": game, "<out>": work}
            args = [arg.format(game=game.as_posix(), out=work.as_posix()) for arg in run.args]
            items.add(item("arguments", EXACT, " ".join(normalise(arg, places) for arg in args)))
            try:
                done = subprocess.run([str(exe), *args], cwd=work, stdin=subprocess.DEVNULL, capture_output=True,
                                      timeout=timeout, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
                code, stdout, stderr = done.returncode, done.stdout, done.stderr
            except subprocess.TimeoutExpired as expired:
                code, stdout, stderr = f"none after {timeout} s", expired.stdout or b"", expired.stderr or b""
            items.add(item("exit code", EXACT, code))
            parse_output(harness.rules, normalise(stdout.decode("utf-8", "backslashreplace"), places), items)
            for line in normalise(stderr.decode("utf-8", "backslashreplace"), places).splitlines():
                items.add(item("stderr", EXACT, line))
            for image in run.images:
                path = work / image
                if path.is_file():
                    items.add(item(image, PIXELS, picture(*read_bmp(path.read_bytes()))))
        out += items.list
    return out


class Inputs:
    """The game files the programs read: their SHA-256, each file read once, and proof that no run changed one."""

    def __init__(self, game):
        self.game, self.hashes, self.stamps = game, {}, {}

    def of(self, harness):
        files = set()
        for pattern in harness.inputs:
            found = [p for p in self.game.glob(pattern) if p.is_file()]
            if not found and "*" not in pattern:
                raise SuiteError(f"{harness.name}: the game folder has no {pattern}")
            files.update(found)
        return {path.relative_to(self.game).as_posix(): self._hash(path) for path in sorted(files)}

    def _hash(self, path):
        if path not in self.hashes:
            self.stamps[path] = self._stamp(path)
            self.hashes[path] = file_hash(path)
        return self.hashes[path]

    @staticmethod
    def _stamp(path):
        stat = path.stat()
        return stat.st_size, stat.st_mtime_ns

    def verify_untouched(self):
        changed = [path for path, stamp in self.stamps.items() if not path.exists() or self._stamp(path) != stamp]
        if changed:
            raise SuiteError(f"game files changed while the suite ran: {', '.join(map(str, changed[:5]))}")


def file_hash(path):
    digest = hashlib.sha256()
    with open(path, "rb") as file:
        while block := file.read(1 << 20):
            digest.update(block)
    return digest.hexdigest()


# ---- comparing -------------------------------------------------------------------------------------------------------

@dataclasses.dataclass(frozen=True)
class Divergence:
    program: str
    key: str
    expected: str
    actual: str
    delta: str


def shorten(text, limit=160):
    return text if len(text) <= limit else f"{text[:limit]}... ({len(text)} characters)"


def compare_exact(expected, actual):
    """None when equal, else (expected, actual, delta) for a report: of long answers, the first word that differs."""
    if type(expected) is type(actual) and expected == actual:
        return None
    if type(expected) is int and type(actual) is int:
        return str(expected), str(actual), f"{actual - expected:+d}"
    if not isinstance(expected, str) or not isinstance(actual, str):
        return repr(expected), repr(actual), "another type"
    old, new = expected.split(), actual.split()
    if len(old) < 2 or len(new) < 2:
        return shorten(expected), shorten(actual), "text differs"
    differ = [i for i in range(max(len(old), len(new))) if old[i:i + 1] != new[i:i + 1]]
    if not differ:
        return repr(shorten(expected)), repr(shorten(actual)), "the spacing differs"
    first = differ[0]
    word = f"word {first + 1}: {(old[first:first + 1] or ['(none)'])[0]} -> {(new[first:first + 1] or ['(none)'])[0]}"
    lengths = "" if len(old) == len(new) else f", {len(old)} words -> {len(new)}"
    return shorten(expected), shorten(actual), f"{word}; {len(differ)} words differ{lengths}"


def float_error(a, b):
    """How far apart two numbers are, relative to the larger (absolute below 1); infinite when only one is a number."""
    if a == b or (math.isnan(a) and math.isnan(b)):
        return 0.0
    if not math.isfinite(a) or not math.isfinite(b):
        return math.inf
    return abs(a - b) / max(1.0, abs(a), abs(b))


def compare_floats(expected, actual, tolerance):
    if len(expected) != len(actual):
        return str(expected), str(actual), f"{len(expected)} values -> {len(actual)}"
    errors = [float_error(a, b) for a, b in zip(expected, actual)]
    worst = max(errors, default=0.0)
    if worst <= tolerance:
        return None
    at = errors.index(worst)
    return (str(expected), str(actual),
            f"value {at + 1}: {expected[at]:g} -> {actual[at]:g}, error {worst:.3g} (tolerance {tolerance:g})")


def compare_pictures(expected, actual, tolerance):
    size = [f"{p['width']}x{p['height']}" for p in (expected, actual)]
    if size[0] != size[1]:
        return *size, "the size differs"
    if expected["sha256"] == actual["sha256"]:
        return None
    old, new = picture_pixels(expected), picture_pixels(actual)
    differences = [abs(a - b) for a, b in zip(old, new)]
    worst = max(differences)
    if worst <= tolerance:
        return None
    pixels = len(old) // 3
    changed = sum(1 for i in range(0, len(old), 3) if old[i:i + 3] != new[i:i + 3])
    mean = [sum(differences[c::3]) / pixels for c in range(3)]
    y, x = divmod(differences.index(worst) // 3, expected["width"])
    means = [f"{size[0]}, mean RGB " + " ".join(f"{m:g}" for m in p["mean"]) for p in (expected, actual)]
    return (*means, f"largest difference {worst} at {x},{y} (tolerance {tolerance}); "
                    f"{changed} of {pixels} pixels differ; mean difference RGB " + " ".join(f"{m:.4g}" for m in mean))


def compare_item(expected, actual, float_tol, pixel_tol):
    if expected["kind"] != actual["kind"]:
        return expected["kind"], actual["kind"], "another kind of item"
    if expected["kind"] == FLOAT:
        return compare_floats(expected["value"], actual["value"], float_tol)
    if expected["kind"] == PIXELS:
        return compare_pictures(expected["value"], actual["value"], pixel_tol)
    return compare_exact(expected["value"], actual["value"])


def describe(entry):
    value = entry["value"]
    return f"{value['width']}x{value['height']} picture" if entry["kind"] == PIXELS else shorten(str(value))


def compare_items(program, expected, actual, float_tol=0.0, pixel_tol=0):
    """Every divergence, in the baseline's order; items the baseline has not come last."""
    found, new, old_keys = [], {entry["key"]: entry for entry in actual}, {entry["key"] for entry in expected}
    for entry in expected:
        other = new.get(entry["key"])
        if other is None:
            found.append(Divergence(program, entry["key"], describe(entry), "(missing)",
                                    "the program no longer says this"))
        elif (difference := compare_item(entry, other, float_tol, pixel_tol)) is not None:
            found.append(Divergence(program, entry["key"], *difference))
    found += [Divergence(program, entry["key"], "(none)", describe(entry), "not in the baseline")
              for entry in actual if entry["key"] not in old_keys]
    return found


def compare_inputs(program, expected, actual):
    return [Divergence(program, f"game file {name}", expected.get(name, "(none)"), actual.get(name, "(missing)"),
                       "not the file the baseline was recorded from")
            for name in sorted(expected.keys() | actual.keys()) if expected.get(name) != actual.get(name)]


def report(program, divergences, total, show):
    lines = [f"[FAIL] {program}: {len(divergences)} divergence(s), {total} items in the baseline"]
    for number, d in enumerate(divergences[:max(1, show)]):
        lines += [f"  {'first divergence' if number == 0 else 'then'}: {d.program} / {d.key}",
                  f"    expected {d.expected}", f"    actual   {d.actual}", f"    delta    {d.delta}"]
    if len(divergences) > max(1, show):
        lines.append(f"  ... and {len(divergences) - max(1, show)} more (--show N)")
    return "\n".join(lines)


# ---- the baseline file -----------------------------------------------------------------------------------------------

def git(*args, cwd=ROOT):
    """git's answer, or None when it has none (not a repository, no git)."""
    try:
        done = subprocess.run(["git", "-C", str(cwd), *args], capture_output=True, text=True)
    except OSError:
        return None
    return done.stdout.strip() if done.returncode == 0 else None


def local_folder():
    """The main checkout's local/ (worktrees share it, as in tools/common.ps1)."""
    common = git("rev-parse", "--path-format=absolute", "--git-common-dir")
    return (Path(common).parent if common else ROOT) / "local"


def refuse_tracked(path, game):
    """A baseline describes the game's assets: it must not land where git would pick it up, nor in the game folder."""
    path = path.resolve()
    if path.is_relative_to(game):
        raise SuiteError(f"{path} is inside the game folder, which is only read")
    folder = next(p for p in path.parents if p.is_dir())
    if git("rev-parse", "--is-inside-work-tree", cwd=folder) == "true" and \
            git("check-ignore", str(path), cwd=folder) is None:
        raise SuiteError(f"{path} is not ignored by git: a baseline holds game data and must never be committed")


def load_baseline(path):
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except OSError as error:
        raise SuiteError(f"cannot read the baseline {path}: {error.strerror} (record one with --record)") from None
    except ValueError as error:
        raise SuiteError(f"{path} is not a baseline: {error}") from None
    if not isinstance(data, dict) or not isinstance(data.get("programs"), dict):
        raise SuiteError(f"{path} is not a baseline")
    if data.get("schema") != SCHEMA:
        raise SuiteError(f"{path} has schema {data.get('schema')}, this tool reads {SCHEMA}: record it again")
    return data


def write_baseline(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    partial = path.with_name(path.name + ".partial")
    partial.write_text(json.dumps(data, indent=1) + "\n", encoding="utf-8", newline="\n")
    os.replace(partial, path)


def manifest(config, programs):
    changes = git("status", "--porcelain", "--untracked-files=no")
    return {"schema": SCHEMA, "recorded": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"),
            "git_head": git("rev-parse", "HEAD"), "git_modified": None if changes is None else bool(changes),
            "config": config, "programs": programs}


# ---- the command line ------------------------------------------------------------------------------------------------

def select(filters):
    chosen = [h for h in HARNESSES if not filters or any(f in h.name for f in filters)]
    if not chosen:
        raise SuiteError(f"no program matches {', '.join(filters)} (see --list)")
    return chosen


def executables(harnesses, folder):
    exes = {h.name: folder / f"{h.name}.exe" for h in harnesses}
    missing = [name for name, exe in exes.items() if not exe.is_file()]
    if missing:
        raise SuiteError(f"not built in {folder}: {', '.join(missing)}")
    return exes


def record(harnesses, exes, inputs, args, out):
    refuse_tracked(out, inputs.game)
    if out.exists():
        # Recording a few programs must not lose the others' baseline.
        lost = sorted(load_baseline(out)["programs"].keys() - {h.name for h in harnesses})
        if lost:
            raise SuiteError(f"{out} also holds {', '.join(lost)}: give this recording another --out")
    programs, failed = {}, []
    for harness in harnesses:
        files = inputs.of(harness)
        items = run_harness(harness, exes[harness.name], inputs.game, args.timeout)
        bad = [e for e in items if e["key"].endswith(": exit code") and e["value"] != 0]
        for entry in bad:
            print(f"[FAIL] {harness.name} / {entry['key']}: {entry['value']}")
        failed += bad
        if not bad:
            print(f"[RECORDED] {harness.name}: {len(items)} items, {len(files)} game files", flush=True)
        programs[harness.name] = {"exe_sha256": file_hash(exes[harness.name]), "inputs": files, "items": items}
    inputs.verify_untouched()
    if failed:
        print("golden_suite: nothing recorded, a program failed")
        return 1
    write_baseline(out, manifest(args.config, programs))
    print(f"golden_suite: {len(programs)} program(s) recorded in {out}")
    return 0


def check(harnesses, exes, inputs, args, path):
    baseline = load_baseline(path)
    print(f"golden_suite: against {path} "
          f"({baseline['recorded']}, {str(baseline['git_head'])[:10]}, {baseline['config']})")
    failed = 0
    for harness in harnesses:
        old = baseline["programs"].get(harness.name)
        if old is None:
            failed += 1
            print(f"[FAIL] {harness.name}: not in the baseline (record it, or leave it out with --filter)")
            continue
        divergences = compare_inputs(harness.name, old["inputs"], inputs.of(harness))
        if not divergences:  # on other game files the answers say nothing
            items = run_harness(harness, exes[harness.name], inputs.game, args.timeout)
            divergences = compare_items(harness.name, old["items"], items, args.float_tol, args.pixel_tol)
        if divergences:
            failed += 1
            print(report(harness.name, divergences, len(old["items"]), args.show), flush=True)
        else:
            print(f"[PASS] {harness.name}: {len(old['items'])} items", flush=True)
    inputs.verify_untouched()
    print(f"golden_suite: {len(harnesses) - failed}/{len(harnesses)} program(s) match")
    return 1 if failed else 0


def tolerance(kind, highest):
    def parse(text):
        value = kind(text)
        if not 0 <= value <= highest:  # also refuses nan
            raise ValueError(text)
        return value
    parse.__name__ = f"tolerance from 0 to {highest}"
    return parse


def parse_arguments(argv):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--list", action="store_true", help="the programs and their command lines")
    action.add_argument("--record", action="store_true", help="run the programs and write a baseline")
    action.add_argument("--check", nargs="?", const="", metavar="FILE", help="run the programs and compare")
    parser.add_argument("--out", type=Path, help="where --record writes (default: local/baselines/golden-tier-a.json)")
    parser.add_argument("--filter", action="append", default=[], metavar="NAME",
                        help="only programs whose name has NAME (repeatable)")
    parser.add_argument("--game-dir", type=Path, help="the game folder, only read (default: local/game)")
    parser.add_argument("--config", default="Release", help="the build configuration (default: Release)")
    parser.add_argument("--exe-dir", type=Path, help="where the programs are (default: build/<config>)")
    parser.add_argument("--no-build", action="store_true",
                        help="what it always does; accepted as in golden.ps1")
    parser.add_argument("--float-tol", type=tolerance(float, 1.0), default=0.0, metavar="X", help="default 0")
    parser.add_argument("--pixel-tol", type=tolerance(int, 255), default=0, metavar="N", help="default 0")
    parser.add_argument("--show", type=int, default=5, metavar="N", help="divergences printed per program (default 5)")
    parser.add_argument("--timeout", type=float, default=300, metavar="S", help="seconds for one run (default 300)")
    args = parser.parse_args(argv)
    if args.out and not args.record:
        parser.error("--out goes with --record")
    return args


def main(argv=None):
    args = parse_arguments(argv)
    try:
        harnesses = select(args.filter)
        if args.list:
            for harness in harnesses:
                print(f"{harness.name}: {harness.about}")
                for run in harness.runs:
                    print("  " + " ".join((run.name + ":", harness.name, *run.args)))
            return 0
        local = local_folder()
        game = (args.game_dir or local / "game").resolve()
        if not game.is_dir():
            raise SuiteError(f"no game folder {game} (--game-dir)")
        exes = executables(harnesses, (args.exe_dir or ROOT / "build" / args.config).resolve())
        baseline = local / "baselines" / "golden-tier-a.json"
        if os.name == "nt":
            # The programs inherit it: a crash ends with its exit code instead of waiting in an error window.
            with contextlib.suppress(OSError):
                ctypes.windll.kernel32.SetErrorMode(0x8003)
        if args.record:
            return record(harnesses, exes, Inputs(game), args, (args.out or baseline).resolve())
        return check(harnesses, exes, Inputs(game), args, Path(args.check).resolve() if args.check else baseline)
    except SuiteError as error:
        print(f"golden_suite: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
