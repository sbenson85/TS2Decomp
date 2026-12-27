import re, subprocess, sys

# Resolve append-only conflicts (both sides added lines at the same place): main's side first, then the lane's.
# Run in a lane worktree after `git merge main` stopped: resolve_append.py <file>... (mergelane.sh prep does, for
# status files and hook tables only; any other conflicted file is resolved by hand).


def drop_stale(f, t):
    # A line one side changed sits inside the conflict with the other side's untouched copy, so both are kept above.
    # Where an rva then has two lines, drop the copy that is the merge base's (the side that did not change it); if
    # neither is, both sides changed the line: a real conflict, resolved by hand.
    import json
    base = subprocess.run(["git", "merge-base", "HEAD", "MERGE_HEAD"], capture_output=True, text=True, check=True).stdout.strip()
    old = subprocess.run(["git", "show", f"{base}:{f}"], capture_output=True).stdout.decode("utf-8", "replace")
    old = {l.strip() for l in old.splitlines() if l.strip()}
    nl = "\r\n" if "\r\n" in t else "\n"
    lines = [l for l in t.split(nl) if l.strip()]
    by = {}
    for l in lines:
        by.setdefault(json.loads(l)["rva"], []).append(l)
    out, done, dropped = [], set(), 0
    for l in lines:
        rva = json.loads(l)["rva"]
        if rva in done:
            continue
        done.add(rva)
        versions = list(dict.fromkeys(by[rva]))  # distinct texts, in file order
        if len(versions) > 1:
            versions = [v for v in versions if v.strip() not in old]
            assert len(versions) == 1, f"{f}: {rva} changed on both sides: resolve by hand"
        dropped += len(by[rva]) - 1
        out.append(versions[0])
    if dropped:
        print(f, "dropped", dropped, "stale or repeated cop(ies) of lines the other side changed")
    return nl.join(out) + nl


for f in sys.argv[1:]:
    t = open(f, encoding="utf-8", newline="").read()
    n = t.count("<<<<<<<")
    t = re.sub(r"<<<<<<< [^\n]*\n(.*?)=======\r?\n(.*?)>>>>>>> [^\n]*\n", lambda m: m.group(2) + m.group(1), t, flags=re.S)
    assert "<<<<<<<" not in t and ">>>>>>>" not in t, f
    if f.endswith(".jsonl"):
        t = drop_stale(f, t)
    open(f, "w", encoding="utf-8", newline="").write(t)
    subprocess.check_call(["git", "add", f])
    print(f, n, "conflict(s): main's side first, then the lane's")
