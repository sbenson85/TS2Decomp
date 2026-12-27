#!/usr/bin/env python3
"""Self-contained HTML progress dashboard: accounted / verified / file-clean / clean & image-free curves over time, the
image-free breakdown, a Hilbert-curve map of the .text code (when the unpacked exe is present), a per-subsystem %
trend chart and table, and rendered snapshots of notes/plan.md, notes/questions.md and the tail of notes/log.md.

Pure standard library; the page is one HTML file (inline CSS + SVG, a little vanilla JS for tooltips and sorting, no
network), so it works offline and behind any private web server.

    tools/py -I tools/dashboard.py                       render local/dashboard.html from the history ledger
    tools/py -I tools/dashboard.py --record [--build <dir>]  first add a snapshot of HEAD to the ledger
    tools/py -I tools/dashboard.py --backfill            sample older first-parent commits into the ledger (resumable)
    tools/py -I tools/dashboard.py --upload [--dry-run]  push the page to the web host through WSL scp/ssh, atomically

The ledger, local/metrics-history.jsonl (or $TS2_LOCAL/metrics-history.jsonl), has one compact JSON object per commit,
keyed by `sha` and sorted by `ts` (the commit time, UTC). A field that could not be measured at an older commit is null
and the charts skip it.

Units: `status.py --metrics --json` and `imagefree.py --json`, exact bytes of EA's own code, each byte once. --record
refuses when imagefree.py fails, reports stale (older than sources or headers), absent or incomplete objects, was
run with another metric_version, or disagrees with status.py's verified bytes (--allow-stale records anyway, except
the two version checks). The build root and the measured source root must agree unless --build names the build
explicitly (a lane worktree measuring the main build). The ledger row keeps the build's provenance (config, object
count, owned-static providers) and the top dirty-source blockers. imagefree reads the main checkout's build/ by
default, so --backfill never runs it: a backfilled row has no image-free or file-clean figures.

`metric_version` (tsdb.METRIC_VERSION; a row without it is 1) names the byte convention: 1 gross sums of record sizes;
2 and 3 each byte once (3 replaced the retired strict core by clean & image-free). File-clean and dirty-file figures
are never subtracted across the two conventions, and the chart marks the change.
"""
import argparse
import base64
import datetime as dt
import html
import json
import os
import re
import shlex
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tsdb  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_REMOTE_HOST = "bridge-island.exe.xyz"
DEFAULT_REMOTE_DIR = "/srv/hermes-pages/ts2-ghost"
DEFAULT_REMOTE_FILE = "progress-graph.html"
DEFAULT_REMOTE_URL = "http://127.0.0.1:8000"
TOOL_TIMEOUT = 1800


# --------------------------------------------------------------------------------------------------------- paths

def local_dir():
    """$TS2_LOCAL, else the main checkout's local/ (also from a worktree)."""
    env = os.environ.get("TS2_LOCAL")
    return Path(env) if env else tsdb.main_root() / "local"


def default_history():
    return local_dir() / "metrics-history.jsonl"


def to_wsl_path(path):
    """A Windows path (C:\\a\\b, C:/a/b, or Git Bash /c/a/b) as the path WSL sees it (/mnt/c/a/b)."""
    p = str(path)
    m = re.match(r"^([A-Za-z]):[\\/]*(.*)$", p)
    if m:
        return "/mnt/%s/%s" % (m.group(1).lower(), m.group(2).replace("\\", "/"))
    m = re.match(r"^/([A-Za-z])(?:/(.*))?$", p)
    if m and not p.startswith("/mnt/"):
        return "/mnt/%s/%s" % (m.group(1).lower(), m.group(2) or "")
    return p.replace("\\", "/")


# ------------------------------------------------------------------------------------------------ output parsers

def _int(s):
    return int(s.replace(",", ""))


def parse_status_metrics(text):
    """The numbers of `status.py --metrics` that the ledger keeps (missing ones are None)."""
    r = {k: None for k in ("ea_total_bytes", "verified_bytes", "verified_fns", "verified_fns_gross", "accounted_bytes", "no_orig_bytes",
                           "no_orig_fns", "classes_done", "classes_total")}
    m = re.search(r"EA's own code: ([\d,]+) bytes, verified ([\d,]+)", text)
    if m:
        r["ea_total_bytes"], r["verified_bytes"] = _int(m.group(1)), _int(m.group(2))
    m = re.search(r"no longer needs decompiling[^:]*: ([\d,]+) bytes of EA's own ([\d,]+)", text)
    if m:
        r["accounted_bytes"] = _int(m.group(1))
        r["ea_total_bytes"] = r["ea_total_bytes"] or _int(m.group(2))
    m = re.search(r"verified, no known original calls[^:]*: ([\d,]+) bytes \(([\d,]+) functions\)", text)
    if m:
        r["no_orig_bytes"], r["no_orig_fns"] = _int(m.group(1)), _int(m.group(2))
    m = re.search(r"classes with every virtual done: ([\d,]+) of ([\d,]+)", text)
    if m:
        r["classes_done"], r["classes_total"] = _int(m.group(1)), _int(m.group(2))
    for line in text.splitlines():  # the table's `total` row; the last column is `verified`
        if line.startswith("total"):
            nums = re.findall(r"\d[\d,]*", line)
            if nums:
                r["verified_fns"] = _int(nums[-1])
            break
    return r


def _json_object(text):
    try:
        data = json.loads(text)
    except ValueError:
        return None
    return data if isinstance(data, dict) else None


# The figures whose byte convention metric_version names; the others (verified, accounted) kept theirs.
VERSIONED_KEYS = ("file_clean_bytes", "dirty_file_bytes")


def metric_version(row):
    return row.get("metric_version") or 1


def byte_convention(row):
    """1: gross record sums; 2: EA's own code, each byte once (metric versions 2 and later)."""
    return min(metric_version(row), 2)


def comparable(key, old, new):
    """Whether the key's values of two snapshots may be subtracted (or joined by a line)."""
    return key not in VERSIONED_KEYS or byte_convention(old) == byte_convention(new)


def read_status_metrics(text):
    """The ledger's status fields from `status.py --metrics --json`; the text report of a commit that predates --json
    for --metrics (it ignores the flag) is parsed instead."""
    data = _json_object(text)
    if data is None:
        return parse_status_metrics(text)
    return {k: data.get(k) for k in parse_status_metrics("")}


def parse_subsystems(text):
    """`subsystems.py --summary --no-write` table -> {subsystem: {total_bytes, verified_bytes}}."""
    out = {}
    for line in text.splitlines():
        m = re.match(r"^([a-z][a-z0-9-]*)\s+(\d+)\s+(\d+)\s+[\d.]+\s+(\d+)\s+\d+\s+\d+\s+\d+\s*$", line)
        if m and m.group(1) != "subsystem":
            out[m.group(1)] = {"total_bytes": int(m.group(3)), "verified_bytes": int(m.group(4))}
    return out


# The figures of `imagefree.py --json` the ledger keeps, each as <name>_bytes and <name>_fns.
IMAGEFREE_FIGURES = ("clean_image_free", "image_free_dirty_dep", "image_free", "blocked", "unlocated", "file_clean",
                     "dirty_file", "virtual_ready", "image_free_virtual_ready")
LEDGER_BLOCKERS = 8
PROVENANCE_FIELDS = ("config", "objects", "owned_providers", "build", "source_root")


def run_imagefree(root, build=None):
    """The `imagefree.py --json` report of the checkout at root (measuring `build`, default the main checkout's), or
    None when the tool fails (no build objects)."""
    args = ["--json", "--no-save", "--no-lower"] + (["--build", str(build)] if build else [])
    rc, out = run_tool(root, "imagefree.py", *args)
    report = _json_object(out) if rc == 0 else None
    return report if report and "clean_image_free_bytes" in report else None


def same_path(a, b):
    try:
        return Path(a).resolve() == Path(b).resolve()
    except (OSError, TypeError, ValueError):
        return False


def imagefree_problem(report, allow_other_root=False):
    """Why a report should not be recorded ('' when it may be). A report measured from one checkout's sources against
    another checkout's objects (the shape and status of one tree, the build of the other) is refused unless
    allow_other_root (an explicit --build, --allow-stale)."""
    if report is None:
        return "imagefree.py failed (are the build's objects there? Invoke-Build ts2host)"
    prov = report.get("provenance") or {}
    if prov.get("stale"):
        return ("the build's objects are stale (newer sources: %s; newer headers: %s; sources with no object: %s; "
                "objects not built: %s)") % (
            ", ".join(prov.get("newer_sources") or []) or "-", ", ".join(prov.get("newer_headers") or []) or "-",
            ", ".join(prov.get("missing_sources") or []) or "-", prov.get("absent_objects") or 0)
    if (not allow_other_root and prov.get("measured_root") and prov.get("source_root")
            and not same_path(prov["source_root"], prov["measured_root"])):
        return ("the objects were built from %s but the figures measure %s (record from the checkout that owns the "
                "build, or pass --build)") % (prov["source_root"], prov["measured_root"])
    if not prov.get("owned_statics"):
        return "the build has no owned_statics.obj (Invoke-Build render_object)"
    if prov.get("missing_owned"):
        return "the build lacks %s (Invoke-Build render_object lot_geometry)" % ", ".join(prov["missing_owned"])
    return ""


def imagefree_fields(report):
    """The ledger fields of one imagefree report."""
    r = {name + suffix: report.get(name + suffix) for name in IMAGEFREE_FIGURES for suffix in ("_bytes", "_fns")}
    r["unknown_markers"] = report.get("unknown_markers")
    r["link_blockers"] = [{k: b.get(k) for k in ("ref", "name", "rva", "any", "only")}
                          for b in report.get("link_blockers", [])[:LEDGER_BLOCKERS]]
    r["virtual_blockers"] = [{k: b.get(k) for k in ("name", "rva", "hits", "any", "only")}
                             for b in report.get("virtual_blockers", [])[:LEDGER_BLOCKERS]]
    r["dirty_blockers"] = [{k: b.get(k) for k in ("file", "any", "only")}
                           for b in report.get("dirty_blockers", [])[:LEDGER_BLOCKERS]]
    prov = report.get("provenance") or {}
    r["imagefree_build"] = {k: prov.get(k) for k in PROVENANCE_FIELDS}
    if imagefree_problem(report, allow_other_root=True):
        r["imagefree_stale"] = True
    return r


def add_subsystem_figures(subs, report):
    """Add the report's per-subsystem unique EA bytes to subsystems.py's entries (whose total_bytes and verified_bytes
    are gross record bytes, kept for the history of the trend chart)."""
    totals = report.get("subsystem_totals") or {}
    figures = report.get("subsystems") or {}
    for name, entry in subs.items():
        if name not in totals:
            continue
        f = figures.get(name, {})
        entry["ea_total_bytes"] = totals[name]
        for key, source in (("ea_verified_bytes", "verified_bytes"), ("file_clean_bytes", "file_clean_bytes"),
                            ("clean_image_free_bytes", "clean_image_free_bytes")):
            entry[key] = f.get(source, 0)


def noimage_counts(path):
    """(gates, clean gates) of tools/noimage_gates.json: a gate is clean at 0 refs with its trap not linked."""
    try:
        data = json.loads(Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None, None
    gates = [v for k, v in data.items() if isinstance(v, dict) and not k.startswith("_")]
    return len(gates), sum(1 for g in gates if g.get("refs") == 0 and not g.get("trap"))


# ------------------------------------------------------------------------------------------------------- ledger

def read_history(path):
    rows = []
    try:
        with open(path, encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if line:
                    try:
                        rows.append(json.loads(line))
                    except ValueError:
                        pass
    except OSError:
        pass
    return sort_dedupe(rows)


def sort_dedupe(rows):
    """One row per sha (the last one given wins), sorted by ts."""
    by_sha = {}
    for r in rows:
        if r.get("sha"):
            by_sha[r["sha"]] = r
    return sorted(by_sha.values(), key=lambda r: (r.get("ts") or "", r["sha"]))


def upsert_history(path, row):
    """Add or replace row (by sha) and rewrite the ledger atomically, sorted and deduplicated."""
    path = Path(path)
    rows = read_history(path) + [row]
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + ".tmp")
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        for r in sort_dedupe(rows):
            f.write(json.dumps(r, separators=(",", ":"), sort_keys=False) + "\n")
    os.replace(tmp, path)


# ------------------------------------------------------------------------------------------------- collection

def git(root, *args, check=True):
    p = subprocess.run(["git", "-C", str(root), *args], capture_output=True, text=True, encoding="utf-8",
                       errors="replace")
    if check and p.returncode:
        raise RuntimeError("git %s failed: %s" % (" ".join(args), p.stderr.strip()))
    return p.stdout


def utc_iso(s):
    """An ISO-8601 timestamp with offset as UTC `YYYY-MM-DDTHH:MM:SSZ`."""
    d = dt.datetime.fromisoformat(s.strip().replace("Z", "+00:00"))
    if d.tzinfo is None:
        d = d.replace(tzinfo=dt.timezone.utc)
    return d.astimezone(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def run_tool(root, script, *args):
    """(returncode, stdout) of `python -I <root>/tools/<script> args` run in root."""
    cmd = [sys.executable, "-I", str(Path(root) / "tools" / script), *args]
    try:
        p = subprocess.run(cmd, cwd=str(root), capture_output=True, text=True, encoding="utf-8", errors="replace",
                           timeout=TOOL_TIMEOUT)
    except (OSError, subprocess.TimeoutExpired):
        return 1, ""
    return p.returncode, p.stdout


def collect_snapshot(root, sha=None, with_subsystems=True, report=None):
    """A ledger row for the commit checked out at root (HEAD of root by default). report: run_imagefree's, for the
    commit whose objects are built."""
    sha = sha or git(root, "rev-parse", "HEAD").strip()
    ts, subject = git(root, "show", "-s", "--format=%cI%n%s", sha).split("\n", 1)
    row = {"ts": utc_iso(ts), "sha": sha, "subject": subject.strip()[:160]}
    rc, out = run_tool(root, "status.py", "--metrics", "--json")
    if rc:  # an older commit's status.py has no --json
        rc, out = run_tool(root, "status.py", "--metrics")
    status = read_status_metrics(out) if rc == 0 else {}
    if not status or status.get("verified_bytes") is None:
        raise RuntimeError("status.py --metrics gave nothing usable at " + sha[:9])
    row.update(status)
    row["metric_version"] = metric_version(_json_object(out) or {})  # a text report predates the version
    if report:
        row.update(imagefree_fields(report))
    row["noimage_gates_total"], row["noimage_gates_clean"] = noimage_counts(Path(root) / "tools" / "noimage_gates.json")
    if with_subsystems:
        rc, out = run_tool(root, "subsystems.py", "--summary", "--no-write")
        subs = parse_subsystems(out) if rc == 0 else {}
        if subs:
            if report:
                add_subsystem_figures(subs, report)
            row["subsystems"] = subs
    return row


def record(history, root=ROOT, report=None, allow_stale=False, build=None):
    """Add a snapshot of HEAD to the ledger. Refuses, unless allow_stale, when imagefree (run here when report
    is None) fails, reads stale or incomplete objects, or measured another checkout's sources than the build's
    (an explicit `build` or allow_stale accepts that). Always refuses a report of another metric version or whose
    verified bytes differ from status.py's: the two tools then measure different things."""
    report = report or run_imagefree(root, build)
    problem = imagefree_problem(report, allow_other_root=allow_stale or bool(build))
    if problem and not allow_stale:
        raise RuntimeError("not recording: %s; --allow-stale records anyway" % problem)
    if report is not None:
        if report.get("metric_version") != tsdb.METRIC_VERSION:
            raise RuntimeError("not recording: imagefree reports metric_version %r, this tree is %r" % (
                report.get("metric_version"), tsdb.METRIC_VERSION))
    row = collect_snapshot(root, report=report)
    if report is not None and report.get("verified_bytes") != row.get("verified_bytes"):
        raise RuntimeError("not recording: imagefree measured %s verified bytes, status.py %s (different trees or "
                           "databases)" % (report.get("verified_bytes"), row.get("verified_bytes")))
    upsert_history(history, row)
    return row


# ------------------------------------------------------------------------------------------------------ backfill

def log_checkpoint_shas(log_path, root):
    """Full shas of the commits that notes/log.md's checkpoint headings say were validated (`validated at <sha>`)."""
    shas = []
    try:
        with open(log_path, encoding="utf-8", errors="replace") as f:
            for line in f:
                if line.startswith("## ") and "alidated at" in line:
                    m = re.search(r"alidated at `([0-9a-f]{7,40})`", line)
                    if m:
                        full = git(root, "rev-parse", "--verify", "--quiet", m.group(1) + "^{commit}", check=False).strip()
                        if full:
                            shas.append(full)
    except OSError:
        pass
    return shas


def pick_targets(commits, known, step_hours, max_commits, since=None, extra=()):
    """commits: [(sha, iso ts)] newest first. Every step_hours of history one commit (the newest of its slot), plus the
    `extra` shas; commits already in `known` or before `since` (YYYY-MM-DD) are skipped. At most max_commits."""
    picked, last = [], None
    extra = set(extra)
    for sha, ts in commits:
        if since and ts[:10] < since:
            continue
        t = dt.datetime.fromisoformat(ts.replace("Z", "+00:00")).timestamp()
        if sha in extra or last is None or last - t >= step_hours * 3600:
            if sha not in known:
                picked.append(sha)
            if sha not in extra:
                last = t
        if len(picked) >= max_commits:
            break
    return picked


def backfill(history, step_hours=12.0, max_commits=40, since=None, checkpoints=False, root=ROOT, branch="main",
             log=print):
    known = {r["sha"] for r in read_history(history)}
    out = git(root, "log", "--first-parent", branch, "--format=%H %cI")
    commits = [(a.split()[0], utc_iso(a.split()[1])) for a in out.splitlines() if a.strip()]
    extra = log_checkpoint_shas(root / "notes" / "log.md", root) if checkpoints else []
    targets = pick_targets(commits, known, step_hours, max_commits, since, extra)
    log("backfill: %d commit(s) to measure (%d already in the ledger)" % (len(targets), len(known)))
    for i, sha in enumerate(targets, 1):
        tmp = tempfile.mkdtemp(prefix="ts2-dash-")
        wt = os.path.join(tmp, "wt")
        try:
            git(root, "worktree", "add", "--detach", wt, sha)
            row = collect_snapshot(wt, sha)
            upsert_history(history, row)
            log("  [%d/%d] %s %s: verified %s B" % (i, len(targets), sha[:9], row["ts"], row.get("verified_bytes")))
        except Exception as e:  # noqa: BLE001 - one bad commit must not end the run
            log("  [%d/%d] %s skipped: %s" % (i, len(targets), sha[:9], e))
        finally:
            subprocess.run(["git", "-C", str(root), "worktree", "remove", "--force", wt], capture_output=True)
            subprocess.run(["git", "-C", str(root), "worktree", "prune"], capture_output=True)
            try:
                os.rmdir(tmp)
            except OSError:
                pass
    return targets


# --------------------------------------------------------------------------------------------------- markdown

def _inline(text):
    parts = re.split(r"(`[^`]+`)", text)
    out = []
    for i, part in enumerate(parts):
        if i % 2:
            out.append("<code>%s</code>" % html.escape(part[1:-1]))
            continue
        s = html.escape(part)
        s = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", s)
        s = re.sub(r"(?<![\w*])\*(?![\s*])(.+?)(?<![\s*])\*(?![\w*])", r"<em>\1</em>", s)

        def link(m):
            url = html.unescape(m.group(2))
            if not re.match(r"^(https?://|#|[\w./-]+$)", url):
                return m.group(0)
            return '<a href="%s">%s</a>' % (html.escape(url), m.group(1))

        s = re.sub(r"\[([^\]]+)\]\(([^)\s]+)\)", link, s)
        out.append(s)
    return "".join(out)


def _table_cells(line):
    line = line.strip()
    if line.startswith("|"):
        line = line[1:]
    if line.endswith("|"):
        line = line[:-1]
    return [c.strip() for c in re.split(r"(?<!\\)\|", line)]


def render_markdown(text):
    """A small, safe Markdown subset -> HTML: headings, paragraphs, bold/italic/code/links, bullet and numbered lists
    (nested by indentation), fenced code, block quotes, tables and rules. All text is HTML-escaped."""
    lines = text.splitlines()
    out, i, n = [], 0, len(lines)
    para = []

    def flush():
        if para:
            out.append("<p>%s</p>" % _inline(" ".join(p.strip() for p in para)))
            para.clear()

    list_item = re.compile(r"^(\s*)([-*+]|\d+[.)])\s+(.*)$")
    while i < n:
        line = lines[i]
        if line.strip().startswith("```"):
            flush()
            i += 1
            code = []
            while i < n and not lines[i].strip().startswith("```"):
                code.append(lines[i])
                i += 1
            i += 1
            out.append("<pre><code>%s</code></pre>" % html.escape("\n".join(code)))
            continue
        m = re.match(r"^(#{1,6})\s+(.*?)\s*#*\s*$", line)
        if m:
            flush()
            lvl = min(len(m.group(1)) + 1, 6)  # the page owns h1
            out.append("<h%d>%s</h%d>" % (lvl, _inline(m.group(2)), lvl))
            i += 1
            continue
        if re.match(r"^\s*([-*_])(\s*\1){2,}\s*$", line):
            flush()
            out.append("<hr>")
            i += 1
            continue
        if line.lstrip().startswith("|") and i + 1 < n and re.match(r"^\s*\|?\s*:?-+:?\s*(\|\s*:?-+:?\s*)*\|?\s*$",
                                                                     lines[i + 1]):
            flush()
            head = _table_cells(line)
            i += 2
            rows = []
            while i < n and lines[i].lstrip().startswith("|"):
                rows.append(_table_cells(lines[i]))
                i += 1
            t = "<table class='md'><thead><tr>%s</tr></thead><tbody>" % "".join("<th>%s</th>" % _inline(c) for c in head)
            for r in rows:
                t += "<tr>%s</tr>" % "".join("<td>%s</td>" % _inline(c) for c in r)
            out.append(t + "</tbody></table>")
            continue
        if line.lstrip().startswith(">"):
            flush()
            quote = []
            while i < n and lines[i].lstrip().startswith(">"):
                quote.append(re.sub(r"^\s*>\s?", "", lines[i]))
                i += 1
            out.append("<blockquote>%s</blockquote>" % render_markdown("\n".join(quote)))
            continue
        m = list_item.match(line)
        if m:
            flush()
            stack = []  # (indent, tag)
            html_parts = []
            while i < n:
                lm = list_item.match(lines[i])
                if lm:
                    indent = len(lm.group(1).expandtabs(4))
                    tag = "ol" if lm.group(2)[0].isdigit() else "ul"
                    while stack and indent < stack[-1][0]:
                        html_parts.append("</li></%s>" % stack.pop()[1])
                    if stack and indent == stack[-1][0]:
                        html_parts.append("</li><li>")
                    else:
                        stack.append((indent, tag))
                        html_parts.append("<%s><li>" % tag)
                    html_parts.append(_inline(lm.group(3)))
                    i += 1
                elif lines[i].strip() and lines[i].startswith((" ", "\t")):  # continuation of the item
                    html_parts.append(" " + _inline(lines[i].strip()))
                    i += 1
                else:
                    break
            while stack:
                html_parts.append("</li></%s>" % stack.pop()[1])
            out.append("".join(html_parts))
            continue
        if not line.strip():
            flush()
        else:
            para.append(line)
        i += 1
    flush()
    return "\n".join(out)


def read_tail(path, max_bytes=262144, hard_limit=8 * 1024 * 1024):
    """Text of the last max_bytes of a file (grown until `min_sections` is the caller's problem), whole if smaller."""
    size = os.path.getsize(path)
    with open(path, "rb") as f:
        start = max(0, size - max_bytes)
        f.seek(start)
        data = f.read()
    text = data.decode("utf-8", errors="replace")
    if start:
        text = text.split("\n", 1)[-1]  # drop the cut first line
    return text, start > 0 and max_bytes < hard_limit


def log_tail_sections(path, count=7):
    """The last `count` dated `## ` sections of notes/log.md, reading only the end of the file (grown until enough
    sections are in it)."""
    max_bytes = 262144
    try:
        while True:
            text, more = read_tail(path, max_bytes)
            heads = [m.start() for m in re.finditer(r"^## ", text, re.M)]
            if len(heads) > count or not more:
                break
            max_bytes *= 4
    except OSError:
        return ""
    if not heads:
        return ""
    return text[heads[-count]:] if len(heads) >= count else text[heads[0]:]


def read_text(path):
    try:
        return Path(path).read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""


def open_questions(text):
    """The open-question body of notes/questions.md, or '' when it says none are open."""
    body = text.split("\n", 1)[1] if text.startswith("# ") else text
    body = "\n".join(l for l in body.splitlines()
                     if not l.startswith(("Only open questions", "When one is answered")))
    body = body.strip()
    if not body or re.fullmatch(r"\(?\s*none open\.?\s*\)?", body, re.I):
        return ""
    return body


# --------------------------------------------------------------------------------------------------------- svg

SERIES = [  # (key, label, colour class, "pct of ea" basis)
    ("accounted_bytes", "Accounted for", "s1"),
    ("verified_bytes", "EA verified", "s2"),
    ("file_clean_bytes", "File-clean verified", "s3"),
    ("clean_image_free_bytes", "Clean & image-free", "s4"),
]


def _ts_num(ts):
    return dt.datetime.fromisoformat(ts.replace("Z", "+00:00")).timestamp()


def _nice_ticks(hi, count=5):
    if hi <= 0:
        return [0, 1]
    raw = hi / count
    mag = 10 ** int(len(str(int(raw))) - 1) if raw >= 1 else 10 ** -1
    for mult in (1, 2, 2.5, 5, 10):
        step = mult * mag
        if step * count >= hi:
            break
    ticks, v = [], 0.0
    while v < hi + step * 0.999:
        ticks.append(round(v, 6))
        v += step
        if len(ticks) > 12:
            break
    return ticks


def _fmt_kb(b):
    return "%s KB" % format(round(b / 1024), ",")


def svg_chart(rows, series, pct=True, title="", width=900, height=330):
    """An inline SVG line chart over time. pct: y in % of each commit's EA total, else KB. Zero, one or many rows."""
    ml, mr, mt, mb = 56, 16, 14, 34
    pw, ph = width - ml - mr, height - mt - mb
    pts = {}
    for key, label, cls in series:
        pts[key] = []
        for r in rows:
            v, ea = r.get(key), r.get("ea_total_bytes")
            if v is None or not r.get("ts") or (pct and not ea):
                continue
            pts[key].append((_ts_num(r["ts"]), (100.0 * v / ea) if pct else v / 1024.0, r, v))
    allp = [p for ps in pts.values() for p in ps]
    head = '<svg class="chart" viewBox="0 0 %d %d" role="img" aria-label="%s">' % (width, height, html.escape(title))
    if not allp:
        return head + '<text x="%d" y="%d" class="empty" text-anchor="middle">No history yet: run with --record or ' \
                      '--backfill</text></svg>' % (width // 2, height // 2)
    t0, t1 = min(p[0] for p in allp), max(p[0] for p in allp)
    if t1 - t0 < 1:
        t0, t1 = t0 - 43200, t1 + 43200  # a single point: centre it in a day
    ticks = _nice_ticks(max(p[1] for p in allp) * 1.05)
    ymax = ticks[-1]

    def X(t):
        return ml + (t - t0) / (t1 - t0) * pw

    def Y(v):
        return mt + ph - v / ymax * ph

    g = [head]
    # A line per run of one metric_version, and a marker where the versioned figures change convention.
    measured = sorted((r for r in rows if r.get("ts") and any(r.get(k) is not None for k, _l, _c in series
                                                               if k in VERSIONED_KEYS)), key=lambda r: _ts_num(r["ts"]))
    for old, new in zip(measured, measured[1:]):
        if byte_convention(old) != byte_convention(new):
            x = X(_ts_num(new["ts"]))
            note = "metric v%d" % metric_version(new)
            tip = "%s from here: %s use another byte convention, not comparable with earlier values" % (
                note, ", ".join(label for k, label, _c in series if k in VERSIONED_KEYS))
            g.append('<line class="vmark" x1="%.1f" x2="%.1f" y1="%d" y2="%d" data-tip="%s"/>' % (
                x, x, mt, mt + ph, html.escape(tip, quote=True)))
            g.append('<text class="axis vlabel" x="%.1f" y="%d" text-anchor="end">%s ▸</text>' % (x - 3, mt + 10, note))
    for tv in ticks:
        g.append('<line class="grid" x1="%d" x2="%d" y1="%.1f" y2="%.1f"/>' % (ml, ml + pw, Y(tv), Y(tv)))
        label = ("%g%%" % tv) if pct else format(int(tv), ",")
        g.append('<text class="axis" x="%d" y="%.1f" text-anchor="end">%s</text>' % (ml - 6, Y(tv) + 4, label))
    g.append('<text class="axis" x="12" y="%d" transform="rotate(-90 12 %d)" text-anchor="middle">%s</text>' % (
        mt + ph // 2, mt + ph // 2, "% of EA's own code" if pct else "KB"))
    nx = 6
    for k in range(nx + 1):
        t = t0 + (t1 - t0) * k / nx
        d = dt.datetime.fromtimestamp(t, dt.timezone.utc)
        g.append('<line class="tick" x1="%.1f" x2="%.1f" y1="%d" y2="%d"/>' % (X(t), X(t), mt + ph, mt + ph + 4))
        g.append('<text class="axis" x="%.1f" y="%d" text-anchor="middle">%s</text>' % (
            X(t), mt + ph + 18, d.strftime("%m-%d %H:%M" if t1 - t0 < 4 * 86400 else "%b %d")))
    for key, label, cls in series:
        ps = pts[key]
        runs = []
        for p in ps:
            if not runs or not comparable(key, runs[-1][-1][2], p[2]):
                runs.append([])
            runs[-1].append(p)
        for run in runs:
            if len(run) > 1:
                g.append('<polyline class="line %s" points="%s"/>' % (cls, " ".join(
                    "%.1f,%.1f" % (X(p[0]), Y(p[1])) for p in run)))
        for t, v, r, raw in ps:
            tip = "%s | %s | %s: %s (%s)" % (r["ts"][:16].replace("T", " "), r["sha"][:9], label, _fmt_kb(raw),
                                              ("%.2f%%" % v) if pct else "%.2f%% of EA" % (
                                                  100.0 * raw / r["ea_total_bytes"] if r.get("ea_total_bytes") else 0))
            g.append('<circle class="pt %s" cx="%.1f" cy="%.1f" r="%d" data-tip="%s"/>' % (
                cls, X(t), Y(v), 4 if len(ps) < 60 else 2, html.escape(tip, quote=True)))
    g.append("</svg>")
    return "".join(g)


def legend(series):
    return '<div class="legend">%s</div>' % "".join(
        '<span><i class="sw %s"></i>%s</span>' % (cls, html.escape(label)) for _k, label, cls in series)


# ---------------------------------------------------------------------------------------------------- the code map

# (key, RGB, legend), in legend order. Colours are fixed: they read on the light and the dark card alike.
MAP_CATEGORIES = [
    ("clean", (16, 185, 129), "clean & image-free"),
    ("freedirty", (34, 190, 225), "image-free (dirty dependency)"),
    ("blocked", (245, 165, 20), "image-blocked (file-clean)"),
    ("blockeddirty", (232, 120, 60), "image-blocked (dirty source)"),
    ("unlocated", (180, 120, 214), "verified, not in our objects"),
    ("verified", (139, 108, 214), "verified (not measured)"),
    ("done", (105, 108, 158), "library / replaced"),
    ("open", (214, 96, 88), "open"),
    ("unlisted", (140, 144, 152), "unlisted code / padding"),
]
MAP_ORDER = 9  # the square's side is 2**MAP_ORDER pixels


def text_sections(header):
    """[(rva, virtual size)] of the .text sections, from a PE file's first bytes. (The image's other executable
    section, .bind, is the store's loader stub, not game code.)"""
    pe = struct.unpack_from("<I", header, 0x3c)[0]
    count = struct.unpack_from("<H", header, pe + 6)[0]
    table = pe + 24 + struct.unpack_from("<H", header, pe + 20)[0]
    out = []
    for i in range(count):
        o = table + 40 * i
        vsize, rva = struct.unpack_from("<II", header, o + 8)
        if header[o:o + 8] == b".text\0\0\0":
            out.append((rva, vsize))
    return sorted(out)


def map_categories(rvas, report, status, library):
    """{rva: category key} for the functions `rvas` (hex strings). report: `imagefree.py --json` (None: no build
    objects, so every verified function is one category); status: {rva: status entry}; library: library and
    third-party rvas."""
    marks = (report or {}).get("map", {})
    codes = {}
    for code, key in (("c", "clean"), ("d", "freedirty"), ("f", "blocked"), ("v", "blockeddirty"),
                      ("u", "unlocated")):
        codes.update(dict.fromkeys(marks.get(code, []), key))
    out = {}
    for r in rvas:
        e = status.get(r) or {}
        if r in library:  # first: a library or third-party function is no progress of ours, whatever its status says
            out[r] = "done"
        elif r in codes:
            out[r] = codes[r]
        elif e.get("status") == "verified" and "absorbed_by" not in e:
            out[r] = "verified"
        elif e.get("status") in ("replaced", "trace-verified") or "absorbed_by" in e:
            out[r] = "done"
        else:
            out[r] = "open"
    return out


def paint_map(sections, functions, order=MAP_ORDER):
    """The code sections, end to end, along a Hilbert curve. sections: [(rva, size)]; functions: [(rva, size,
    category key)] (ints). Returns ({category: bytes}, pixel list in curve order of (r, g, b))."""
    keys = [k for k, _c, _l in MAP_CATEGORIES]
    functions = sorted(functions, key=lambda f: -keys.index(f[2]))  # where records overlap, the legend's first wins
    total = sum(size for _r, size in sections)
    code = bytearray([keys.index("unlisted")]) * total
    bases, offset = [], 0
    for rva, size in sections:
        bases.append((rva, rva + size, offset))
        offset += size
    for rva, size, key in functions:
        for lo, hi, base in bases:
            if lo <= rva < hi:
                n = min(size, hi - rva)
                code[base + rva - lo:base + rva - lo + n] = bytes([keys.index(key)]) * n
                break
    counts = {k: code.count(i) for i, k in enumerate(keys)}
    per_pixel = max(1, -(-total // (1 << 2 * order)))
    pixels = []
    for start in range(0, total, per_pixel):
        chunk = code[start:start + per_pixel]
        n = [chunk.count(i) for i in range(len(keys))]
        pixels.append(tuple(sum(n[i] * MAP_CATEGORIES[i][1][ch] for i in range(len(keys))) // len(chunk)
                            for ch in range(3)))
    return counts, pixels


def hilbert(n, d):
    """Distance d along a Hilbert curve filling an n x n square (n a power of two) -> (x, y)."""
    x = y = 0
    s = 1
    while s < n:
        rx = 1 & (d // 2)
        ry = 1 & (d ^ rx)
        if ry == 0:
            if rx == 1:
                x, y = s - 1 - x, s - 1 - y
            x, y = y, x
        x += s * rx
        y += s * ry
        d //= 4
        s *= 2
    return x, y


def map_png(pixels, order=MAP_ORDER):
    """An RGBA PNG of the curve; the pixels past the last one stay transparent."""
    side = 1 << order
    img = bytearray(side * side * 4)
    for d, rgb in enumerate(pixels):
        x, y = hilbert(side, d)
        o = (y * side + x) * 4
        img[o:o + 4] = bytes(rgb) + b"\xff"
    rows = b"".join(b"\0" + bytes(img[y * side * 4:(y + 1) * side * 4]) for y in range(side))

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xffffffff)

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", side, side, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def map_card(png, counts, source=""):
    """source: where the categories were measured (build tree, objects), or '' when they were not."""
    total = sum(counts.values()) or 1
    keys = "".join('<li><i class="sw" style="background:rgb(%d,%d,%d)"></i>%s <span class="mute">%.1f%% · %s</span></li>'
                   % (*colour, html.escape(label), 100.0 * counts.get(key, 0) / total, kb(counts.get(key, 0)))
                   for key, colour, label in MAP_CATEGORIES if counts.get(key, 0))
    return ('<section class="card" id="map"><h2>Code map</h2><p class="mute">The game\'s code section only, end to end along '
            'a Hilbert curve, so neighbouring addresses form blobs. Shares are of <code>.text</code> bytes. %s</p>'
            '<div class="codemap"><img width="512" height="512" alt="Map of the code by progress category" '
            'src="data:image/png;base64,%s"><ul>%s</ul></div></section>') % (
                html.escape(source), base64.b64encode(png).decode("ascii"), keys)


def map_source(report):
    """The measurement state of a map's categories, for its caption."""
    if not report:
        return "Not measured against build objects: every verified function is one colour."
    prov = report.get("provenance") or {}
    return "Measured from %s objects (%s)%s; only EA-owned verified code is coloured by image-freedom." % (
        _count(prov.get("objects")), prov.get("config") or "?", ", STALE" if prov.get("stale") else "")


def map_library():
    """The functions the code map never paints as progress: library code, and third-party code both matched
    (tsdb.third_party_rvas) and listed in db/subsystems.jsonl."""
    library = tsdb.library_rvas()
    return library | tsdb.third_party_rvas() | tsdb.third_party_entries(library)


def build_map(root=ROOT, report=None):
    """The code map card of the checkout at root, or "" when it cannot be drawn (no unpacked exe, as in CI). Without
    build objects the image-free categories are merged into "verified"."""
    exe = tsdb.unpacked_exe()
    if not exe.exists():
        return ""
    report = report or run_imagefree(root)
    if report is None:
        print("dashboard: code map without image-free categories: imagefree.py --json failed", file=sys.stderr)
    with open(exe, "rb") as f:
        sections = text_sections(f.read(4096))
    funcs = {f["rva"]: f["size"] for f in tsdb.functions()}
    library = map_library()
    cats = map_categories(funcs, report, tsdb.load_status(), library)
    counts, pixels = paint_map(sections, [(int(r, 16), size, cats[r]) for r, size in funcs.items()])
    return map_card(map_png(pixels), counts, map_source(report))


# ---------------------------------------------------------------------------------------------------- the page

CSS = """
:root{--bg:#f7f8fa;--card:#fff;--fg:#1c2330;--mute:#6a7385;--line:#e3e6ec;--s1:#2a6fdb;--s2:#d97b00;--s3:#12926a;
--s4:#8b4fd6;--bad:#c8372d;--good:#12926a;
--c1:#257de0;--c2:#f47230;--c3:#00b894;--c4:#f2a600;--c5:#ee7fac;--c6:#008a17;--c7:#6a4ce2;--c8:#ec4647}
@media (prefers-color-scheme:dark){:root{--bg:#10141b;--card:#181e28;--fg:#e6e9ef;--mute:#98a1b3;--line:#2a3140;
--s1:#6aa3ff;--s2:#f0a63c;--s3:#3fcf9f;--s4:#b88aff;--bad:#ff7a70;--good:#3fcf9f;
--c1:#338ced;--c2:#e76624;--c3:#00a888;--c4:#d28e05;--c5:#e24d8b;--c6:#0aac23;--c7:#9887ef;--c8:#eb6263}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.5 system-ui,Segoe UI,sans-serif}
main{max-width:1100px;margin:0 auto;padding:16px}h1{font-size:22px;margin:0}h2{font-size:17px;margin:0 0 10px}
header{display:flex;flex-wrap:wrap;gap:6px 18px;align-items:baseline;justify-content:space-between;margin-bottom:12px}
.sub,.mute{color:var(--mute)}nav a{margin-right:12px}a{color:var(--s1)}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:14px 16px;margin:14px 0}
.kpis{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:10px}
.side{grid-column:1/-1;display:flex;flex-wrap:wrap;gap:10px}.side .kpi{flex:1}
@media (max-width:880px){.kpis{grid-template-columns:repeat(2,minmax(0,1fr))}}
@media (max-width:520px){.kpis{grid-template-columns:minmax(0,1fr)}}
details.fold>summary{cursor:pointer;display:flex;flex-wrap:wrap;gap:6px 14px;align-items:baseline;font-size:17px;font-weight:700}
details.fold[open]>summary{margin-bottom:10px}details.fold>summary .mute{font-size:13px;font-weight:400}
.cols{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,460px),1fr));gap:14px}.cols table{font-size:13px}
.cols td.name{overflow-wrap:anywhere}
.kpi{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:10px 14px}
.kpi .l{font-size:12px;color:var(--mute);text-transform:uppercase;letter-spacing:.04em}
.kpi .v{font-size:24px;font-weight:650;font-variant-numeric:tabular-nums}.kpi .d{font-size:13px;color:var(--mute)}
.kpi.prog .v{font-size:32px}.kpi .v small{font-size:12px;font-weight:400;color:var(--mute)}
.rates{margin-top:8px;padding-top:6px;border-top:1px solid var(--line);font-size:12px;font-variant-numeric:tabular-nums}
.rates>div{display:grid;grid-template-columns:3.6em 1fr 1fr;gap:4px}.rates .w{color:var(--mute)}
.up{color:var(--good)}.down{color:var(--bad)}
.alert{border-left:5px solid var(--s2)}.quiet{padding:6px 14px}
.badge{display:inline-block;border:1px solid var(--line);border-radius:99px;padding:1px 10px;font-size:12px;color:var(--mute)}
svg.chart{width:100%;height:auto;display:block}.grid{stroke:var(--line);stroke-width:1}.tick{stroke:var(--mute)}
.axis{fill:var(--mute);font-size:11px}.vmark{stroke:var(--mute);stroke-width:1.5;stroke-dasharray:4 3}.empty{fill:var(--mute);font-size:14px}
.line{fill:none;stroke-width:2.2}.s1{stroke:var(--s1);fill:var(--s1)}.s2{stroke:var(--s2);fill:var(--s2)}
.s3{stroke:var(--s3);fill:var(--s3)}.s4{stroke:var(--s4);fill:var(--s4)}.line.s1,.line.s2,.line.s3,.line.s4{fill:none}
.pt{stroke:var(--card);stroke-width:1}.pt:hover{r:6;cursor:pointer}
.codemap{display:flex;flex-wrap:wrap;gap:16px;align-items:flex-start}
.codemap img{max-width:100%;height:auto;image-rendering:pixelated}
.codemap ul{list-style:none;margin:0;padding:0;font-size:13px;line-height:2}
.legend{display:flex;flex-wrap:wrap;gap:4px 16px;font-size:13px;margin:4px 0 0 56px}
.sw{display:inline-block;width:12px;height:12px;border-radius:3px;margin-right:6px;vertical-align:-1px}
.sw.s1{background:var(--s1)}.sw.s2{background:var(--s2)}.sw.s3{background:var(--s3)}.sw.s4{background:var(--s4)}
table{border-collapse:collapse;width:100%;font-size:14px}th,td{padding:5px 8px;border-bottom:1px solid var(--line);
text-align:left}td.n,th.n{text-align:right;font-variant-numeric:tabular-nums}th{cursor:pointer;white-space:nowrap}
.bar{height:10px;background:var(--line);border-radius:5px;overflow:hidden;display:flex;min-width:120px}
.bar i{display:block;height:100%}.bar .b2{background:var(--s2)}.bar .b4{background:var(--s4)}
.scroll{overflow-x:auto}.md pre,pre{background:var(--bg);padding:10px;border-radius:6px;overflow-x:auto;font-size:13px}
code{background:var(--bg);padding:0 4px;border-radius:4px;font-size:.92em}pre code{padding:0}
.md table{font-size:13px}.logbox{max-height:560px;overflow:auto}h3,h4{margin:14px 0 6px}
blockquote{margin:8px 0;padding:2px 12px;border-left:3px solid var(--line);color:var(--mute)}
#tip{position:fixed;display:none;pointer-events:none;background:#222;color:#fff;padding:5px 9px;border-radius:6px;
font-size:12px;max-width:340px;z-index:9}
#tip .row{display:flex;gap:12px;justify-content:space-between}#tip .row i{display:inline-block;width:10px;height:3px;
margin-right:6px;vertical-align:3px}
.toggle{display:flex;flex-wrap:wrap;gap:4px;justify-content:flex-end;margin-bottom:6px}
.toggle button,.chip{font:inherit;font-size:13px;color:var(--fg);background:var(--card);border:1px solid var(--line);
border-radius:99px;padding:2px 10px;cursor:pointer}.toggle #movers{margin-left:10px}
.toggle button[aria-pressed=true]{border-color:var(--fg);font-weight:650}
.chips{display:flex;flex-wrap:wrap;gap:5px;margin-top:8px}.chip[aria-pressed=false]{color:var(--mute);opacity:.6}
.chip .sw{background:var(--line)}
svg .off{display:none}.sub polyline{fill:none;stroke:var(--k);stroke-width:2;stroke-linejoin:round}
.sub circle{fill:var(--k);stroke:var(--card);stroke-width:2}.sub.dash1 polyline{stroke-dasharray:7 4}
.sub.dash2 polyline{stroke-dasharray:2 4}.chip[aria-pressed=true] .sw{background:var(--k)}
.chip.dash1,.chip.dash2{border-style:dashed}.cross{stroke:var(--mute);visibility:hidden}
.c1{--k:var(--c1)}.c2{--k:var(--c2)}.c3{--k:var(--c3)}.c4{--k:var(--c4)}.c5{--k:var(--c5)}.c6{--k:var(--c6)}.c7{--k:var(--c7)}.c8{--k:var(--c8)}
"""

JS = """
(function(){var t=document.getElementById('tip');
document.addEventListener('mousemove',function(e){var el=e.target;
if(el&&el.closest&&el.closest('#subsvg'))return;
if(el&&el.getAttribute&&el.getAttribute('data-tip')){t.textContent=el.getAttribute('data-tip');t.style.display='block';
t.style.left=Math.min(e.clientX+14,innerWidth-360)+'px';t.style.top=(e.clientY+14)+'px'}else t.style.display='none'});
document.querySelectorAll('table.sortable th').forEach(function(th){th.addEventListener('click',function(){
var i=th.cellIndex,tb=th.closest('table').tBodies[0],rows=[].slice.call(tb.rows),dir=th.dataset.dir=(th.dataset.dir=='1'?'-1':'1');
rows.sort(function(a,b){var x=a.cells[i].dataset.v||a.cells[i].textContent,y=b.cells[i].dataset.v||b.cells[i].textContent,
nx=parseFloat(x),ny=parseFloat(y);var c=(isNaN(nx)||isNaN(ny))?x.localeCompare(y):nx-ny;return c*dir});
rows.forEach(function(r){tb.appendChild(r)})})});
var box=document.getElementById('trendbox');if(!box)return;
var data=JSON.parse(document.getElementById('subdata').textContent),svg=document.getElementById('subsvg'),
cross=svg.querySelector('.cross'),chips=[].slice.call(box.querySelectorAll('.chip')),mode='verified',used={};
function cls(n){return 'c'+(n%8+1)+(n>=8?' dash'+Math.floor(n/8):'')}
function paint(chip,c){chip.className='chip '+c;chip.setAttribute('aria-pressed',c?'true':'false');
svg.querySelectorAll('g.sub').forEach(function(g){if(g.dataset.sub===chip.dataset.sub)
g.setAttribute('class','sub '+(c||'off'))})}
function reset(){used={};chips.forEach(function(chip){var d=chip.dataset.default;paint(chip,d);
if(d)used[chip.dataset.sub]=Number(d.slice(1))-1})}
reset();
box.addEventListener('click',function(e){var b=e.target.closest('button');if(!b)return;
if(b.id==='movers'){reset();return}
if(b.dataset.mode){mode=b.dataset.mode;box.querySelectorAll('.toggle [data-mode]').forEach(function(o){
o.setAttribute('aria-pressed',o===b?'true':'false')});svg.querySelectorAll('g[data-mode]').forEach(function(g){
g.setAttribute('class',g.dataset.mode===mode?'':'off')});return}
var name=b.dataset.sub;if(name in used){delete used[name];paint(b,'');return}
var taken=Object.keys(used).map(function(k){return used[k]}),n=0;while(taken.indexOf(n)>=0)n++;
used[name]=n;paint(b,cls(n))});
function el(tag,text,parent){var x=document.createElement(tag);x.textContent=text;parent.appendChild(x);return x}
svg.addEventListener('mousemove',function(e){var r=svg.getBoundingClientRect(),
x=(e.clientX-r.left)/r.width*svg.viewBox.baseVal.width,i=0;
data.x.forEach(function(v,k){if(Math.abs(v-x)<Math.abs(data.x[i]-x))i=k});
cross.setAttribute('x1',data.x[i]);cross.setAttribute('x2',data.x[i]);cross.style.visibility='visible';
var list=chips.filter(function(c){return c.dataset.sub in used&&data.v[mode][c.dataset.sub][i]!==null});
list.sort(function(a,b){return data.v[mode][b.dataset.sub][i]-data.v[mode][a.dataset.sub][i]});
t.textContent='';el('div',data.label[i],t);list.forEach(function(c){var row=el('div','',t);row.className='row';
var name=el('span','',row),key=el('i','',name);key.style.background=getComputedStyle(c).getPropertyValue('--k');
name.appendChild(document.createTextNode(c.dataset.sub));
el('span',data.v[mode][c.dataset.sub][i].toFixed(1)+'%',row)});
t.style.display='block';t.style.left=Math.max(4,Math.min(e.clientX+14,innerWidth-t.offsetWidth-8))+'px';
t.style.top=Math.max(4,Math.min(e.clientY+14,innerHeight-t.offsetHeight-8))+'px'});
svg.addEventListener('mouseleave',function(){t.style.display='none';cross.style.visibility='hidden'})})();
"""


def pct(a, b, digits=1):
    return "—" if a is None or not b else ("%.*f%%" % (digits, 100.0 * a / b))


def mb(b):
    return "—" if b is None else "%.2f MB" % (b / 1048576.0)


def kb(b):
    return "—" if b is None else "%s KB" % format(round(b / 1024), ",")


def kpi(label, value, detail=""):
    return '<div class="kpi"><div class="l">%s</div><div class="v">%s</div><div class="d">%s</div></div>' % (
        html.escape(label), value, detail)


# ---------------------------------------------------------------------------------------------- rates of change

HOUR, DAY = 3600.0, 86400.0


def pick_baselines(rows, valid=lambda r: True):
    """The snapshots the last row is compared with: [(window, elapsed seconds, row)], at most "24h" then "7d".

    "24h": the snapshot closest to a day before the latest, between 1 h and 48 h old (a shorter gap would blow up a
    daily rate, a longer one is not a day's rate). "7d": the snapshot closest to a week before, at least 12 h old and
    older than the 24h one, so a young history falls back to its earliest snapshot."""
    if not rows or not rows[-1].get("ts") or not valid(rows[-1]):
        return []
    now = _ts_num(rows[-1]["ts"])
    older = [(now - _ts_num(r["ts"]), r) for r in rows[:-1] if r.get("ts") and valid(r)]
    out = []
    day = [c for c in older if HOUR <= c[0] <= 2 * DAY]
    if day:
        out.append(("24h",) + min(day, key=lambda c: abs(c[0] - DAY)))
    floor = out[0][1] if out else 0
    week = [c for c in older if c[0] >= 12 * HOUR and c[0] > floor]
    if week:
        out.append(("7d",) + min(week, key=lambda c: abs(c[0] - 7 * DAY)))
    return out


def span_label(window, elapsed):
    """The window's name when the baseline is near it, else the real span, so a rate never claims another period."""
    target, slack = (DAY, 4 * HOUR) if window == "24h" else (7 * DAY, 12 * HOUR)
    if abs(elapsed - target) <= slack:
        return window
    if elapsed < 2 * DAY and (window == "24h" or elapsed < DAY):
        return "%.1fh" % (elapsed / HOUR)
    return "%.1fd" % (elapsed / DAY)


def daily_rates(rows, key):
    """Change per day of one byte count against the baselines: [{label, kb, pts}] (pts: points of EA's own code per
    day, None when either end has no EA total)."""
    out = []
    for window, elapsed, ref in pick_baselines(
            rows, lambda r: r.get(key) is not None and comparable(key, r, rows[-1])):
        new, days = rows[-1], elapsed / DAY
        pts = None
        if new.get("ea_total_bytes") and ref.get("ea_total_bytes"):
            pts = 100.0 * (new[key] / new["ea_total_bytes"] - ref[key] / ref["ea_total_bytes"]) / days
        out.append({"label": span_label(window, elapsed), "kb": (new[key] - ref[key]) / 1024.0 / days, "pts": pts})
    return out


def _signed(v, digits):
    """(css class, text) of a signed rate; a value that rounds to zero is neutral."""
    text = format(abs(v), ",.%df" % digits)
    if not float(text.replace(",", "")):
        return "", "±" + text
    return ("up", "+" + text) if v > 0 else ("down", "−" + text)


def no_rate_note(rows, key):
    """Why there is no daily rate, when a metric_version change is the reason ('' otherwise)."""
    if key in VERSIONED_KEYS and any(r.get(key) is not None and not comparable(key, r, rows[-1]) for r in rows[:-1]):
        return "n/a: not enough metric v%d snapshots yet" % metric_version(rows[-1])
    return ""


def rates_html(rates, note=""):
    if not rates:
        return '<div class="rates mute">%s</div>' % html.escape(note or "no daily rate yet")
    lines = []
    for r in rates:
        kb_cls, kb_text = _signed(r["kb"], 0 if abs(r["kb"]) >= 10 else 1)
        pts = ""
        if r["pts"] is not None:
            cls, text = _signed(r["pts"], 2)
            pts = '<span class="%s">%s pts/d</span>' % (cls, text)
        lines.append('<span class="w">%s</span><span class="%s">%s KB/d</span>%s' % (
            html.escape(r["label"]), kb_cls, kb_text, pts or "<span></span>"))
    return '<div class="rates" title="average change per day since the snapshot that far back">%s</div>' % "".join(
        "<div>%s</div>" % line for line in lines)


def _count(n):
    return "—" if n is None else format(n, ",")


def progress_card(label, value, detail, rates, hover="", note=""):
    return ('<div class="kpi prog"%s><div class="l">%s</div><div class="v">%s <small>of EA\'s own</small></div>'
            '<div class="d">%s</div>%s</div>') % (
        ' title="%s"' % html.escape(hover) if hover else "", html.escape(label), value, detail,
        rates_html(rates, note))


def kpi_cards(r, rows=None):
    """The top cards of the latest snapshot r; rows (the ledger, r last) give the daily rates."""
    rows = rows or [r]
    ea = r.get("ea_total_bytes")
    free, ver, acc = r.get("clean_image_free_bytes"), r.get("verified_bytes"), r.get("accounted_bytes")
    fc, dirty = r.get("file_clean_bytes"), r.get("dirty_file_bytes")
    gates = ("%s/%s" % (r["noimage_gates_clean"], r["noimage_gates_total"])
             if r.get("noimage_gates_total") is not None else "—")
    acc_note = "" if acc is None else " · Accounted for %s" % pct(acc, ea)
    acc_hover = "" if acc is None else "Accounted for (needs no more decompiling): %s of %s (%s)" % (
        kb(acc), kb(ea), pct(acc, ea))
    cards = [
        progress_card("Clean & image-free", pct(free, ea), "%s · %s fns" % (
            kb(free), _count(r.get("clean_image_free_fns"))), daily_rates(rows, "clean_image_free_bytes"),
            "Verified code whose whole compiled closure references nothing in the original image and comes from "
            "shape-clean files"),
        progress_card("File-clean verified", pct(fc, ea), "%s · %s fns" % (kb(fc), _count(r.get("file_clean_fns"))),
                      daily_rates(rows, "file_clean_bytes"),
                      "" if dirty is None else "Verified code in files with raw calls, not counted here: %s (%s fns)."
                      " Snapshots from version 3 also count OriginalAddress and GameAddressOpaque (a step of about "
                      "11 KB)" % (kb(dirty), _count(r.get("dirty_file_fns"))),
                      no_rate_note(rows, "file_clean_bytes")),
        progress_card("EA verified", pct(ver, ea), "%s · %s fns%s" % (kb(ver), _count(r.get("verified_fns")), acc_note),
                      daily_rates(rows, "verified_bytes"), acc_hover),
    ]
    small = [
        kpi("Standalone no-image gates", gates, "gates at 0 refs, trap not linked"),
        kpi("Classes, every virtual done", "—" if r.get("classes_done") is None else
            "%s / %s" % (_count(r["classes_done"]), _count(r.get("classes_total"))),
            pct(r.get("classes_done"), r.get("classes_total"))),
    ]
    return '<div class="kpis">%s<div class="side">%s</div></div>' % ("".join(cards), "".join(small))


# The four classes partition the verified code (they add up to it); the overlays each cut across them.
BREAKDOWN = (  # (label, ledger figure)
    ("Clean &amp; image-free", "clean_image_free"),
    ("Image-free (dirty dependency)", "image_free_dirty_dep"),
    ("Blocked (image references)", "blocked"),
    ("Unlocated in our objects", "unlocated"),
)
OVERLAYS = (
    ("Image-free, clean or dirty", "image_free"),
    ("File-clean (any closure)", "file_clean"),
    ("No observed unresolved indirect calls, of clean &amp; image-free", "virtual_ready"),
    ("No observed unresolved indirect calls, of image-free", "image_free_virtual_ready"),
)
OVERLAY_NOTE = ("Only calls the trace suite observed from located verified callers count; a call it never made is "
                "unknown, not absent. Leaves under 5 bytes and jump stubs count as done (tsdb.resolve_done).")


def blocker_table(title, rows, columns):
    """columns: (heading, key or keys tried in order, numeric)."""
    head = "".join('<th%s>%s</th>' % (' class="n"' if n else "", t) for t, _k, n in columns)
    body = []
    for b in rows:
        cells = []
        for _t, key, numeric in columns:
            if not numeric:
                text = next((b[k] for k in key.split("|") if b.get(k)), "?")
                cells.append('<td class="name">%s</td>' % html.escape(str(text)))
            else:
                v = b.get(key) or 0
                cells.append('<td class="n" data-v="%d">%s</td>' % (v, _count(v) if key == "hits" else kb(v)))
        body.append("<tr>%s</tr>" % "".join(cells))
    return ('<div><h3>%s</h3><div class="scroll"><table class="sortable"><thead><tr>%s</tr></thead><tbody>%s</tbody>'
            '</table></div></div>') % (title, head, "".join(body))


def breakdown_card(r):
    """The image-free split of the latest snapshot and its top blockers."""
    if r.get("image_free_bytes") is None:
        return ('<section class="card" id="breakdown"><h2>Image-free breakdown</h2><p class="mute">No figures in the '
                'latest snapshot (record one from a current build).</p></section>')
    ea, ver = r.get("ea_total_bytes"), r.get("verified_bytes")

    def rows_of(spec):
        return "".join('<tr><td>%s</td><td class="n">%s</td><td class="n">%s</td><td class="n">%s</td>'
                       '<td class="n">%s</td></tr>' % (
                           label, kb(r.get(key + "_bytes")), pct(r.get(key + "_bytes"), ea),
                           pct(r.get(key + "_bytes"), ver), _count(r.get(key + "_fns"))) for label, key in spec)

    head = ('<thead><tr><th>%s</th><th class="n">Bytes</th><th class="n">of EA</th><th class="n">of verified</th>'
            '<th class="n">Functions</th></tr></thead>')
    build = r.get("imagefree_build") or {}
    where = (' <span class="mute">%s objects, %s</span>' % (_count(build.get("objects")), html.escape(
        str(build.get("config") or "?")))) if build.get("objects") else ""
    stale = ' <span class="mute">(recorded from stale or incomplete objects)</span>' if r.get("imagefree_stale") else ""
    tables = []
    if r.get("link_blockers"):
        tables.append(blocker_table("Top link blockers", r["link_blockers"], (
            ("Reference", "name|ref|rva", False), ("Reaching", "any", True), ("Only blocker", "only", True))))
    if r.get("dirty_blockers"):
        tables.append(blocker_table("Top dirty-source blockers", r["dirty_blockers"], (
            ("Source", "file", False), ("Reaching", "any", True), ("Only", "only", True))))
    if r.get("virtual_blockers"):
        tables.append(blocker_table("Top observed virtual blockers", r["virtual_blockers"], (
            ("Target", "name|rva", False), ("Hits", "hits", True), ("Reaching", "any", True),
            ("Only", "only", True))))
    glance = '<span class="mute">%s image-free · %s blocked · %s unlocated (of verified)</span>' % (
        pct(r.get("image_free_bytes"), ver), pct(r.get("blocked_bytes"), ver), pct(r.get("unlocated_bytes"), ver))
    return ('<section class="card" id="breakdown"><details class="fold"><summary>Image-free breakdown%s %s</summary>'
            '<p class="mute">Verified code by what its compiled closure references. The four classes add up to the '
            'verified code%s.</p>'
            '<div class="scroll"><table>%s<tbody>%s</tbody></table></div>'
            '<h3>Overlays <span class="mute">(cut across the classes; do not add)</span></h3>'
            '<p class="mute">%s</p><div class="scroll"><table>%s<tbody>%s</tbody></table></div>'
            '<div class="cols">%s</div></details></section>') % (stale, glance, where, head % "Class", rows_of(BREAKDOWN),
                                                                OVERLAY_NOTE, head % "Overlay", rows_of(OVERLAYS),
                                                                "".join(tables))


# ------------------------------------------------------------------------------------------ per-subsystem trend

# (mode, bytes key, total key, label). Verified % is gross record bytes (continuous history); clean & image-free is
# unique EA bytes over the subsystem's unique EA total, from metric version 3 on.
MODES = [("verified", "verified_bytes", "total_bytes", "Verified %"),
         ("clean", "clean_image_free_bytes", "ea_total_bytes", "Clean &amp; image-free %")]
TOP_MOVERS = 6
MAX_MOVERS = 8
MOVER_MIN_BYTES = 32 * 1024  # smaller subsystems swing by whole percents on one function
COLOURS = 8


def subsystem_values(row):
    """{name: {"verified": (pct, bytes) | None, "clean": ...}} of one snapshot, subsystems with code only."""
    out = {}
    for name, s in (row.get("subsystems") or {}).items():
        if not s.get("total_bytes"):
            continue
        entry = {}
        for mode, key, total_key, _label in MODES:
            v, total = s.get(key), s.get(total_key)
            entry[mode] = None if v is None or not total else (100.0 * v / total, v)
        out[name] = entry
    return out


def top_movers(rows, count=TOP_MOVERS):
    """The subsystems drawn by default: the largest movers of the 24h and 7d windows, taken in turn. Ranked by the
    change in percentage points (bytes break ties) in either mode. With no movement at all, the largest unfinished."""
    rows = [r for r in rows if r.get("subsystems") and r.get("ts")]
    if not rows:
        return []
    count = max(0, min(count, MAX_MOVERS))
    latest = subsystem_values(rows[-1])
    size = {n: rows[-1]["subsystems"][n]["total_bytes"] for n in latest}
    ranked = []
    for _window, _elapsed, ref in pick_baselines(rows):
        old, scores = subsystem_values(ref), []
        for name, now in latest.items():
            if size[name] < MOVER_MIN_BYTES or name not in old:
                continue
            moves = [(abs(now[m][0] - old[name][m][0]), abs(now[m][1] - old[name][m][1]))
                     for m, _k, _t, _l in MODES if now[m] and old[name][m]]
            score = max(moves, default=(0, 0))
            if score > (1e-9, 0):
                scores.append((score, name))
        ranked.append([name for _score, name in sorted(scores, key=lambda x: (-x[0][0], -x[0][1], x[1]))])
    picked = []
    for i in range(max((len(r) for r in ranked), default=0)):
        for names in ranked:
            if i < len(names) and names[i] not in picked:
                picked.append(names[i])
    if not picked:
        unfinished = [n for n, v in latest.items() if not v["verified"] or v["verified"][0] < 100]
        picked = sorted(unfinished, key=lambda n: (-size[n], n))
    return picked[:count]


def _colour_class(slot):
    """Classes of the slot-th visible line: eight hues in fixed order, then the same hues dashed."""
    return "c%d%s" % (slot % COLOURS + 1, " dash%d" % (slot // COLOURS) if slot >= COLOURS else "")


def subsystem_chart(rows, width=900, height=360):
    """The per-subsystem % over time: both modes drawn as SVG (one shown), chips to show and hide subsystems."""
    rows = [r for r in rows if r.get("subsystems") and r.get("ts")]
    values = [subsystem_values(r) for r in rows]
    names = sorted({n for v in values for n in v})
    if not names:
        return '<p class="mute">No per-subsystem history yet.</p>'
    movers = top_movers(rows)
    names = movers + [n for n in names if n not in movers]
    slots = {n: _colour_class(i) for i, n in enumerate(movers)}
    ml, mr, mt, mb = 56, 16, 14, 34
    pw, ph = width - ml - mr, height - mt - mb
    times = [_ts_num(r["ts"]) for r in rows]
    t0, t1 = min(times), max(times)
    if t1 - t0 < 1:
        t0, t1 = t0 - 43200, t1 + 43200

    def X(t):
        return ml + (t - t0) / (t1 - t0) * pw

    def Y(v):
        return mt + ph - min(max(v, 0.0), 100.0) / 100.0 * ph

    g = ['<svg class="chart" id="subsvg" viewBox="0 0 %d %d" role="img" aria-label="Progress per subsystem over time">'
         % (width, height)]
    for tv in range(0, 101, 20):
        g.append('<line class="grid" x1="%d" x2="%d" y1="%.1f" y2="%.1f"/>' % (ml, ml + pw, Y(tv), Y(tv)))
        g.append('<text class="axis" x="%d" y="%.1f" text-anchor="end">%d%%</text>' % (ml - 6, Y(tv) + 4, tv))
    for k in range(7):
        t = t0 + (t1 - t0) * k / 6
        d = dt.datetime.fromtimestamp(t, dt.timezone.utc)
        g.append('<line class="tick" x1="%.1f" x2="%.1f" y1="%d" y2="%d"/>' % (X(t), X(t), mt + ph, mt + ph + 4))
        g.append('<text class="axis" x="%.1f" y="%d" text-anchor="middle">%s</text>' % (
            X(t), mt + ph + 18, d.strftime("%m-%d %H:%M" if t1 - t0 < 4 * 86400 else "%b %d")))
    g.append('<line class="cross" x1="0" x2="0" y1="%d" y2="%d"/>' % (mt, mt + ph))
    for mode, _key, _total, _label in MODES:
        g.append('<g data-mode="%s"%s>' % (mode, "" if mode == MODES[0][0] else ' class="off"'))
        for name in names:
            runs, run = [], []
            for t, v in zip(times, values):
                point = v.get(name, {}).get(mode)
                if point:
                    run.append((X(t), Y(point[0])))
                elif run:
                    runs.append(run)
                    run = []
            if run:
                runs.append(run)
            g.append('<g class="sub %s" data-sub="%s">' % (slots.get(name, "off"), html.escape(name)))
            for run in runs:
                if len(run) > 1:
                    g.append('<polyline points="%s"/>' % " ".join("%.1f,%.1f" % p for p in run))
                g.append('<circle cx="%.1f" cy="%.1f" r="4"/>' % run[-1])
            g.append("</g>")
        g.append("</g>")
    g.append("</svg>")
    data = {"x": [round(X(t), 1) for t in times],
            "label": ["%s | %s" % (r["ts"][:16].replace("T", " "), r["sha"][:9]) for r in rows],
            "v": {mode: {n: [round(v[n][mode][0], 2) if v.get(n, {}).get(mode) else None for v in values]
                         for n in names} for mode, _k, _t, _l in MODES}}
    toggle = "".join('<button type="button" data-mode="%s" aria-pressed="%s">%s</button>' % (
        mode, "true" if mode == MODES[0][0] else "false", label) for mode, _key, _total, label in MODES)
    chips = "".join('<button type="button" class="chip %s" data-sub="%s" data-default="%s" aria-pressed="%s">'
                    '<i class="sw"></i>%s</button>' % (
                        slots.get(n, ""), html.escape(n), slots.get(n, ""), "true" if n in slots else "false",
                        html.escape(n)) for n in names)
    return ('<div id="trendbox"><div class="toggle">%s<button type="button" id="movers">Top movers</button></div>%s'
            '<div class="chips">%s</div><script type="application/json" id="subdata">%s</script></div>') % (
        toggle, "".join(g), chips, json.dumps(data, separators=(",", ":")).replace("<", "\\u003c"))


NOT_EA_SUBSYSTEMS = ("third-party",)


def subsystem_table(subs):
    if not subs:
        return '<p class="mute">No per-subsystem figures in the latest snapshot.</p>'
    head = ("Subsystem", "Total", "Verified", "Verified %", "File-clean %", "Clean & image-free %", "Progress")

    def cell(val, text):
        return '<td class="n" data-v="%s">%s</td>' % ("" if val is None else "%.4f" % val, text)

    rows, apart = [], []
    for name, s in sorted(subs.items(), key=lambda kv: -kv[1].get("total_bytes", 0)):
        if name in NOT_EA_SUBSYSTEMS:  # exclusions, not campaigns: outside the EA denominator
            apart.append("%s %s" % (html.escape(name), kb(s.get("total_bytes"))))
            continue
        # unique EA bytes where the snapshot has them, else the gross record bytes of an older one (no clean figures)
        unique = s.get("ea_total_bytes") is not None
        t = s.get("ea_total_bytes") if unique else s.get("total_bytes")
        v = s.get("ea_verified_bytes") if unique else s.get("verified_bytes")
        fc, c = s.get("file_clean_bytes"), s.get("clean_image_free_bytes")
        vp = 100.0 * v / t if t and v is not None else 0
        cp = 100.0 * c / t if t and c is not None else 0
        bar = '<div class="bar" title="verified %.1f%%, of which clean &amp; image-free %.1f%%"><i class="b4" ' \
              'style="width:%.2f%%"></i><i class="b2" style="width:%.2f%%"></i></div>' % (vp, cp, cp, max(vp - cp, 0))

        def share(val):
            return cell(100.0 * val / t if t and val is not None else None, pct(val, t))

        rows.append("<tr><td>%s</td>%s%s%s%s%s<td>%s</td></tr>" % (
            html.escape(name), cell(t, kb(t)), cell(v, kb(v)), share(v), share(fc), share(c), bar))
    note = ('<p class="mute">Not EA code, left out of the figures above: %s.</p>' % ", ".join(apart)) if apart else ""
    return '<div class="scroll"><table class="sortable"><thead><tr>%s</tr></thead><tbody>%s</tbody></table></div>%s' % (
        "".join("<th%s>%s</th>" % (' class="n"' if 0 < i < 6 else "", html.escape(h)) for i, h in enumerate(head)),
        "".join(rows), note)


def merges_table(merges):
    if not merges:
        return '<p class="mute">No git history available.</p>'
    return '<table><thead><tr><th>Commit</th><th>Date</th><th>Subject</th></tr></thead><tbody>%s</tbody></table>' % "".join(
        "<tr><td><code>%s</code></td><td>%s</td><td>%s</td></tr>" % tuple(html.escape(x) for x in m) for m in merges)


def recent_merges(root, count=15):
    try:
        out = git(root, "log", "-n", str(count), "--first-parent", "--format=%h%x09%cs%x09%s")
    except RuntimeError:
        return []
    return [tuple(l.split("\t", 2)) for l in out.splitlines() if l.count("\t") == 2]


def render_page(rows, plan_md, questions_md, log_md, merges, head, generated=None, code_map=""):
    """The whole dashboard as one HTML string. rows: ledger rows (sorted); head: (sha, subject)."""
    latest = rows[-1] if rows else {}
    generated = generated or dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%d %H:%M UTC")
    openq = open_questions(questions_md)
    if openq:
        qcard = '<section class="card alert" id="questions"><h2>Open questions</h2>%s</section>' % render_markdown(openq)
    else:
        qcard = '<section class="card quiet" id="questions"><span class="badge">None open</span> <span class="mute">' \
                'notes/questions.md</span></section>'
    pct_series = SERIES
    snap = ("Snapshot %s (%s)" % (latest["sha"][:9], latest["ts"][:16].replace("T", " ") + " UTC")) if latest else "no snapshot"
    return """<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>TS2 reimplementation progress</title><style>%s</style></head><body><main>
<header><div><h1>TS2 reimplementation progress</h1><div class="sub">Generated %s · HEAD <code>%s</code> %s</div></div>
<nav><a href="#breakdown">Image-free</a><a href="#chart">Chart</a>%s<a href="#trend">Trend</a><a href="#subsystems">Subsystems</a><a href="#plan">Plan</a><a href="#log">Log</a><a href="#merges">Merges</a></nav></header>
%s
%s
%s
<section class="card" id="chart"><h2>Progress over time <span class="mute" style="font-weight:400">· %d snapshot(s) · %s</span></h2>
%s%s</section>
%s
<section class="card" id="trend"><h2>Progress per subsystem</h2><p class="mute">Share of each subsystem's bytes (verified: record bytes; clean &amp; image-free: EA's own, each once). Shown first: the biggest movers of the last day and week. Click a name to add or remove its line.</p>%s</section>
<section class="card" id="subsystems"><h2>Subsystems</h2><p class="mute">Share of each subsystem's EA code, each byte once. Bar: clean &amp; image-free (purple) and other verified code (orange). Click a header to sort.</p>%s</section>
<section class="card" id="plan"><h2>Current plan</h2>%s</section>
<section class="card" id="log"><h2>Recent log</h2><div class="logbox">%s</div></section>
<section class="card" id="merges"><h2>Recent merges</h2><div class="scroll">%s</div></section>
</main><div id="tip"></div><script>%s</script></body></html>
""" % (CSS, html.escape(generated), html.escape(head[0][:9]), html.escape(head[1]),
       '<a href="#map">Code map</a>' if code_map else "", kpi_cards(latest, rows) if latest else
       '<p class="mute">No snapshot in the ledger yet: run with --record.</p>', breakdown_card(latest), qcard,
       len(rows), html.escape(snap),
       svg_chart(rows, pct_series, True, "Progress as % of EA's own code"), legend(pct_series),
       code_map, subsystem_chart(rows),
       subsystem_table(latest.get("subsystems")), render_markdown(plan_md) or '<p class="mute">No plan.</p>',
       render_markdown(log_md) or '<p class="mute">No log.</p>', merges_table(merges), JS)


def write_atomic(path, text):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + ".tmp")
    tmp.write_text(text, encoding="utf-8", newline="\n")
    os.replace(tmp, path)


# -------------------------------------------------------------------------------------------------------- upload

def upload_commands(local_path, host, remote_dir, remote_file, url_base=DEFAULT_REMOTE_URL):
    """The two WSL commands (argv lists) of the atomic upload: scp to <file>.next, then ssh: chmod, mv -T, curl check."""
    wsl_local = to_wsl_path(Path(local_path).resolve())
    nxt = remote_file + ".next"
    url = "%s/%s/%s" % (url_base.rstrip("/"), remote_dir.rstrip("/").rsplit("/", 1)[-1], remote_file)
    remote = "cd %s && chmod 644 %s && mv -T %s %s && curl -fsSI %s" % tuple(
        shlex.quote(x) for x in (remote_dir, nxt, nxt, remote_file, url))
    scp_cmd = "scp -o BatchMode=yes %s %s" % (
        shlex.quote(wsl_local), shlex.quote("%s:%s/%s" % (host, remote_dir.rstrip("/"), nxt)))
    ssh_cmd = "ssh -o BatchMode=yes %s %s" % (shlex.quote(host), shlex.quote(remote))
    return [
        ["wsl.exe", "bash", "-lc", scp_cmd],
        ["wsl.exe", "bash", "-lc", ssh_cmd],
    ]


def upload(local_path, host, remote_dir, remote_file, dry_run=False, out=print):
    cmds = upload_commands(local_path, host, remote_dir, remote_file)
    for c in cmds:
        out("$ " + " ".join(shlex.quote(a) for a in c))
        if not dry_run:
            rc = subprocess.run(c).returncode
            if rc:
                raise RuntimeError("upload step failed (exit %d): %s" % (rc, c[1]))
    return cmds


# ---------------------------------------------------------------------------------------------------------- main

def build_page(history, root=ROOT, report=None):
    rows = read_history(history)
    sha = git(root, "rev-parse", "HEAD", check=False).strip() or "unknown"
    subject = git(root, "show", "-s", "--format=%s", "HEAD", check=False).strip()
    return render_page(rows, read_text(root / "notes" / "plan.md"), read_text(root / "notes" / "questions.md"),
                       log_tail_sections(root / "notes" / "log.md"), recent_merges(root), (sha, subject),
                       code_map=build_map(root, report))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--out", help="HTML output path (default: local/dashboard.html)")
    ap.add_argument("--history", help="ledger path (default: local/metrics-history.jsonl)")
    ap.add_argument("--record", action="store_true", help="add a snapshot of HEAD to the ledger first")
    ap.add_argument("--allow-stale", action="store_true",
                    help="with --record: record even when imagefree fails or its objects are stale")
    ap.add_argument("--build", help="with --record: measure this build tree (default: the main checkout's build/); "
                    "also accepts a build of another checkout than this one")
    ap.add_argument("--backfill", action="store_true", help="measure older first-parent commits into the ledger")
    ap.add_argument("--step-hours", type=float, default=12.0, help="backfill: spacing of sampled commits (12)")
    ap.add_argument("--max-commits", type=int, default=40, help="backfill: most commits to measure (40)")
    ap.add_argument("--since", help="backfill: skip commits before YYYY-MM-DD")
    ap.add_argument("--checkpoints", action="store_true", help="backfill: also the commits notes/log.md validated")
    ap.add_argument("--upload", action="store_true", help="copy the page to the web host through WSL, atomically")
    ap.add_argument("--dry-run", action="store_true", help="with --upload: print the commands, run nothing")
    ap.add_argument("--remote-host", default=DEFAULT_REMOTE_HOST)
    ap.add_argument("--remote-dir", default=DEFAULT_REMOTE_DIR)
    ap.add_argument("--remote-file", default=DEFAULT_REMOTE_FILE)
    a = ap.parse_args(argv)
    history = Path(a.history) if a.history else default_history()
    out = Path(a.out) if a.out else local_dir() / "dashboard.html"
    if a.backfill:
        backfill(history, a.step_hours, a.max_commits, a.since, a.checkpoints)
    report = None
    if a.record:
        report = run_imagefree(ROOT, a.build)
        row = record(history, report=report, allow_stale=a.allow_stale, build=a.build)
        print("recorded %s: verified %s B, clean & image-free %s B" % (row["sha"][:9], row["verified_bytes"],
                                                                       row.get("clean_image_free_bytes")))
    write_atomic(out, build_page(history, report=report))
    print("wrote %s (%d snapshot(s))" % (out, len(read_history(history))))
    if a.upload:
        upload(out, a.remote_host, a.remote_dir, a.remote_file, a.dry_run)
    return 0


if __name__ == "__main__":
    sys.exit(main())
