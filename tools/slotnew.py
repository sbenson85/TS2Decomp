"""Slot calls newly reached per scenario phase, against a baseline of traced runs (docs/coverage.md, "Runtime receivers
of slot calls"; lane 261201c).

    tools/py -I tools/slotnew.py --base local/slottrace/261130/*.txt --base-root DIR --cuts CUT.txt...

--base: the baseline's ts2slottrace-*.txt runs (with their .map files); --base-root: a tree of the commit they were
traced at (its src/ at least, e.g. `git archive <commit> src` unpacked), since a record's place is a line of that tree.
--cuts: copies of one run's growing ts2slottrace file taken at its phase marks, in phase order (each holds everything
before it: the recorder appends a place the first time it sees it), traced from this tree (or --root). Prints, per cut,
the slot calls seen so far, those first seen in that phase, and of those the ones the baseline never saw; then the
totals. Baseline calls whose line changed since the trace can't be carried to this tree and are counted apart (a call
there may show as new).
"""
import argparse
import collections
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import slotcalls  # noqa: E402
import slotrecv  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent


def keys(paths, db, root):
    """{(file, line, col, slot)} of the slot calls (not views) the runs reached, as of tree `root`."""
    sites, _, _ = slotrecv.resolve(paths, db, root=Path(root))
    return {(s["file"], s["line"], s["col"], s["slot"]) for s in sites if not s["view"]}


def carried(base, base_root, root):
    """The baseline's keys carried to tree `root` (unchanged lines only), and how many could not be."""
    per = collections.defaultdict(list)
    for k in base:
        per[k[0]].append(k)
    out, lost = set(), 0
    for rel, ks in per.items():
        old_p, new_p = Path(base_root) / rel, Path(root) / rel
        if not (old_p.is_file() and new_p.is_file()):
            lost += len(ks)
            continue
        lines = slotrecv.carry(slotcalls.read_file(old_p), slotcalls.read_file(new_p))
        for f, line, col, slot in ks:
            if line in lines:
                out.add((f, lines[line], col, slot))
            else:
                lost += 1
    return out, lost


def in_src(root):
    n = 0
    for p in slotcalls.expand([str(Path(root) / "src")]):
        text = slotcalls.read_file(p)
        n += len(slotcalls.find_calls(text, slotcalls.constants(p, text), slotcalls.file_helpers(p, text)))
    return n


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--base", nargs="+", required=True)
    ap.add_argument("--base-root", required=True)
    ap.add_argument("--cuts", nargs="+", required=True)
    ap.add_argument("--root", default=str(ROOT))
    ap.add_argument("--db", default=str(ROOT / "db"))
    a = ap.parse_args(argv)
    base_keys = keys(a.base, a.db, a.base_root)
    base, lost = carried(base_keys, a.base_root, a.root)
    total = in_src(a.root)
    print(f"slot calls in src: {total}; baseline saw {len(base_keys)} ({len(base)} carried to this tree, {lost} on "
          f"changed lines)")
    print(f"{'phase':<28} {'seen':>6} {'first here':>11} {'not in base':>12}  by subsystem (not in base)")
    prev, fresh_all = set(), set()
    for cut in a.cuts:
        now = keys([cut], a.db, a.root)
        here = now - prev
        fresh = here - base
        fresh_all |= fresh
        subs = collections.Counter(slotrecv.subsystem(k[0]) for k in fresh)
        name = Path(cut).stem
        print(f"{name:<28} {len(now):>6} {len(here):>11} {len(fresh):>12}  "
              + ", ".join(f"{s} {n}" for s, n in subs.most_common(6)))
        prev |= now
    union = base | prev
    print(f"cuts saw {len(prev)}, {len(fresh_all)} not in the baseline; baseline and cuts together {len(union)} of "
          f"{total} ({100 * len(union) / max(total, 1):.1f}%)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
