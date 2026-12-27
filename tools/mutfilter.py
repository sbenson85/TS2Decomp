"""A --filter for a mutants file: the tests/ file stems whose status entries pair with the mutated src files.
    tools/py -I tools/mutfilter.py mutants.json        prints one comma list (stdout), per-file detail on stderr
For each mutated file, the tests are the `test` fields of db/status entries whose `src` is that file or one of the
same stem (Foo.h / Foo.cpp / Foo.size.cpp); a file with none falls back to tests/ files that include its header.
A file that still finds nothing is named on stderr (its mutants would run against no test).
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def stem_key(path):
    p = Path(path)
    return (p.parent.as_posix(), re.sub(r"\.size$", "", p.stem))


def main():
    mutants = json.load(open(sys.argv[1], encoding="utf-8"))
    files = sorted({m["file"].replace("\\", "/") for m in mutants})
    by_key = {}
    for status in (ROOT / "db" / "status").glob("*.jsonl"):
        for line in status.read_text(encoding="utf-8").splitlines():
            if '"test"' not in line or '"src"' not in line:
                continue
            try:
                e = json.loads(line)
            except ValueError:
                continue
            srcs = e.get("src") if isinstance(e.get("src"), list) else [e.get("src")]
            tests = e.get("test") if isinstance(e.get("test"), list) else [e.get("test")]
            for s in srcs:
                if isinstance(s, str):
                    by_key.setdefault(stem_key(s), set()).update(Path(t).stem for t in tests if isinstance(t, str))
    test_texts = None
    stems = set()
    for f in files:
        found = set(by_key.get(stem_key(f), ()))
        if not found:
            if test_texts is None:
                test_texts = {p.stem: p.read_text(encoding="utf-8", errors="replace")
                              for p in (ROOT / "tests").glob("*.cpp")}
            key = stem_key(f)
            inc = '"%s/%s.h"' % (key[0].split("/", 1)[-1], key[1])
            found = {stem for stem, text in test_texts.items() if inc in text}
        print(f"{f}: {', '.join(sorted(found)) or 'NO TEST FOUND'}", file=sys.stderr)
        stems |= found
    print(",".join(sorted(stems)))


if __name__ == "__main__":
    main()
