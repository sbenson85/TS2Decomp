"""Phase times of a scenario run from its host log's "control: mark NAME" lines (docs/ui-testing.md, "Tours").

    tools/py -I tools/phases.py LOG [LOG...]          one row per mark: wall seconds, frames, simulator frames
    tools/py -I tools/phases.py LOG... --table        a markdown table, one column of seconds per log

The first phase starts at the log's first line (the host's start); the last ends at the log's last line.
"""
import re
import sys
from datetime import datetime, timedelta

MARK = re.compile(r"^(\d\d:\d\d:\d\d\.\d{3}) control: mark (\S+) \(frame (\d+), sim frame (\d+)\)")
STAMP = re.compile(r"^(\d\d:\d\d:\d\d\.\d{3}) ")


def seconds(stamp):
    return datetime.strptime(stamp, "%H:%M:%S.%f")


def elapsed(a, b):
    d = seconds(b) - seconds(a)
    if d < timedelta(0):  # past midnight
        d += timedelta(days=1)
    return d.total_seconds()


def phases(path):
    """[(name, start stamp, frame, sim frame)], with "start" first and "end" last."""
    rows, first, last = [], None, None
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            m = STAMP.match(line)
            if not m:
                continue
            first = first or m.group(1)
            last = m.group(1)
            mk = MARK.match(line)
            if mk:
                rows.append((mk.group(2), mk.group(1), int(mk.group(3)), int(mk.group(4))))
    if first is None:
        return []
    return [("start", first, 0, 0)] + rows + [("end", last, None, None)]


def main(argv):
    table = "--table" in argv
    logs = [a for a in argv if a != "--table"]
    if not logs:
        print(__doc__.strip())
        return 2
    runs = [phases(p) for p in logs]
    if not table:
        for path, rows in zip(logs, runs):
            print(path)
            for (name, at, frame, sim), nxt in zip(rows, rows[1:]):
                total = elapsed(rows[0][1], at)
                print(f"  {name:<16} {elapsed(at, nxt[1]):7.1f} s  (at {total:6.1f} s, frame {frame}, sim frame {sim})")
            if rows:
                print(f"  {'total':<16} {elapsed(rows[0][1], rows[-1][1]):7.1f} s")
        return 0
    names = []
    for rows in runs:
        for name, *_ in rows[:-1]:
            if name not in names:
                names.append(name)
    print("| Phase | " + " | ".join(f"run {i + 1} (s)" for i in range(len(runs))) + " |")
    print("|---|" + "---:|" * len(runs))
    for name in names:
        cells = []
        for rows in runs:
            at = [i for i, r in enumerate(rows[:-1]) if r[0] == name]
            cells.append(f"{elapsed(rows[at[0]][1], rows[at[0] + 1][1]):.1f}" if at else "")
        print(f"| {name} | " + " | ".join(cells) + " |")
    print("| total | " + " | ".join(f"{elapsed(r[0][1], r[-1][1]):.1f}" if r else "" for r in runs) + " |")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
