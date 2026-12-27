"""Scripted sweep: a function local built in two phases becomes a plain C++ local.
    X v;                     X v(args);
    v.Construct(args);  ->   ...
    ...                      }            (the destructor runs where v.Destruct() stood: at the end of the scope)
    v.Destruct();
    }
Only the cases where that is the same program are rewritten: Construct directly after the declaration (only other
such declarations between), every Destruct at the scope's own depth, the Destruct group last in the scope (only
returns, breaks and plain assignments after it) and in reverse declaration order. Everything else is left and listed
as `LEFT path:line name: reason`, which is the work list for a person or a lane.
    tools/py -I tools/twophase.py --class cRZFileName --dry src          what would change, and what is left
    tools/py -I tools/twophase.py --class cRZFileName src/gz src/sg      rewrite (then build and run the suite)
    tools/py -I tools/twophase.py --class cRZString --dry @files.txt     paths from a file
The class must have a real constructor and destructor that do what Construct()/Destruct() did (check the header
first: a class whose Construct() is still the only thing that stores its vtable is not ready). Default --class
cRZString (its trailing `, 0, 0xffffffffu` default arguments are dropped). First written by lane 261201t.
"""
import collections
import re
import sys
from pathlib import Path

CLS = "cRZString"
DECL = None


def set_class(name):
    global CLS, DECL
    CLS = name
    DECL = re.compile(r'^([ \t]+)(?:::)?' + re.escape(name) + r'[ \t]+(\w+);[ \t]*(//[^\n]*)?$', re.M)




def balanced(t, i):
    d = 1
    while d and i < len(t):
        c = t[i]
        if c == '{':
            d += 1
        elif c == '}':
            d -= 1
        i += 1
    return i


def strip_comments(s):
    return re.sub(r'//[^\n]*', '', s)


def scope_of(t, pos):
    d = 0
    i = pos
    while i > 0:
        i -= 1
        if t[i] == '}':
            d += 1
        elif t[i] == '{':
            if d == 0:
                return i, balanced(t, i + 1)
            d -= 1
    return None


def opener_text(t, brace):
    j = brace
    while j > 0 and t[j - 1] not in ';}{':
        j -= 1
    return t[j:brace]


def depth_of(t, lo, pos):
    # brace depth of pos relative to the scope opened at lo
    d = 0
    for c in t[lo + 1:pos]:
        if c == '{':
            d += 1
        elif c == '}':
            d -= 1
    return d


def process(f, dry):
    raw = open(f, encoding='utf-8', newline='').read()
    crlf = '\r\n' in raw
    t = raw.replace('\r\n', '\n')
    left = []
    edits = []  # (start, end, repl)
    scopes = collections.OrderedDict()
    for m in DECL.finditer(t):
        sc = scope_of(t, m.start())
        if not sc:
            continue
        op = opener_text(t, sc[0])
        if re.search(r'\b(struct|class|union|enum|namespace)\b', op):
            continue
        scopes.setdefault(sc, []).append(m)
    nconv = 0
    for (lo, hi), decls in scopes.items():
        body = t[lo:hi]
        info = []
        for m in decls:
            v = m.group(2)
            cons = list(re.finditer(r'^[ \t]*\b' + v + r'\.Construct\(([^;]*)\);[ \t]*(//[^\n]*)?\n?', t[lo:hi], re.M))
            cons = [(lo + c.start(), lo + c.end(), c) for c in cons]
            dess = [(lo + c.start(), lo + c.end()) for c in re.finditer(r'^[ \t]*\b' + v + r'\.Destruct\(\);[ \t]*(//[^\n]*)?\n?', t[lo:hi], re.M)]
            anyd = len(re.findall(r'\b' + v + r'\.Destruct\(', t[lo:hi]))
            anyc = len(re.findall(r'\b' + v + r'\.Construct\(', t[lo:hi]))
            info.append((m, v, cons, dess, anyd, anyc))
        for m, v, cons, dess, anyd, anyc in info:
            line = t.count('\n', 0, m.start()) + 1
            if anyd == 0 and anyc == 0:
                continue
        # candidate check
        cands = []
        for m, v, cons, dess, anyd, anyc in info:
            line = t.count('\n', 0, m.start()) + 1
            if anyd == 0 and anyc == 0:
                continue
            why = None
            if anyc > 1 or len(cons) != anyc:
                why = 'Construct count/shape'
            elif anyc == 1:
                cs, ce, c = cons[0]
                gap = strip_comments(t[m.end():cs]).strip()
                # between decl and Construct only other declarations of this kind or nothing
                if gap and not re.fullmatch(r'(?:(?:::)?' + re.escape(CLS) + r'\s+\w+;\s*)+', gap):
                    why = 'Construct not next to declaration'
                elif depth_of(t, lo, cs) != 0:
                    why = 'Construct nested'
            if not why and len(dess) != anyd:
                why = 'Destruct shape'
            if not why and any(depth_of(t, lo, ds) != 0 for ds, de in dess):
                why = 'Destruct in nested block'
            if not why and anyd == 0 and anyc == 1:
                why = 'never destroyed'
            if why:
                left.append((line, v, why))
            else:
                cands.append((m, v, cons, dess))
        if not cands:
            continue
        withd = [c for c in cands if c[3]]
        if withd:
            first = min(d[0] for c in withd for d in c[3])
            tail = strip_comments(t[first:hi - 1])
            names = re.findall(r'(\w+)\.Destruct\(\);', tail)
            rest = re.sub(r'\w+\.Destruct\(\);', '', tail)
            rest = rest.strip()
            declorder = [c[1] for c in withd]
            ok = True
            why = None
            simple = re.sub(r'if \(\w+\) (?:break|continue);|return\b[^;{}()]*;|\w+ = [\w>.-]+;|(?:break|continue);', '', rest).strip()
            if rest and not re.fullmatch(r'return\b[^;{}]*;', rest) and simple:
                ok = False
                why = 'code after the Destruct group'
            elif names != declorder[::-1]:
                ok = False
                why = 'Destruct order differs from reverse declaration order (or non-candidate in the group)'
            if not ok:
                for c in withd:
                    left.append((t.count('\n', 0, c[0].start()) + 1, c[1], why))
                cands = [c for c in cands if not c[3]]
        for m, v, cons, dess in cands:
            ins = ''
            if cons:
                cs, ce, c = cons[0]
                args = c.group(1).strip()
                if CLS == 'cRZString':
                    args = re.sub(r',\s*0,\s*0xffffffffu$', '', args)
                tail_comment = c.group(2) or ''
                edits.append((cs, ce, ''))
                newdecl = m.group(1) + CLS + ' ' + v + ('(' + args + ')' if args else '') + ';'
                if m.group(3):
                    newdecl += ' ' + m.group(3)
                edits.append((m.start(), m.end(), newdecl))
            for ds, de in dess:
                edits.append((ds, de, ''))
            nconv += 1
    if not dry and edits:
        for s_, e_, r in sorted(edits, reverse=True):
            t = t[:s_] + r + t[e_:]
        if crlf:
            t = t.replace('\n', '\r\n')
        open(f, 'w', encoding='utf-8', newline='').write(t)
    return nconv, left




def main():
    dry = '--dry' in sys.argv
    argv = [a for a in sys.argv[1:] if a != '--dry']
    cls = 'cRZString'
    if '--class' in argv:
        i = argv.index('--class')
        cls = argv[i + 1]
        del argv[i:i + 2]
    if not argv or any(a.startswith('--') for a in argv):
        print(__doc__)
        return 2
    set_class(cls)
    files = []
    for a in argv:
        for item in (open(a[1:]).read().split() if a.startswith('@') else [a]):
            path = Path(item)
            files += sorted(str(f) for f in path.rglob('*') if f.suffix in ('.cpp', '.h')) if path.is_dir() else [item]
    converted = left_count = 0
    for f in files:
        n, left = process(f.replace('\\', '/'), dry)
        converted += n
        left_count += len(left)
        if n or left:
            print(f'{f}: {"would convert" if dry else "converted"} {n}')
            for line, v, why in left:
                print(f'  LEFT {f}:{line} {v}: {why}')
    print(f'== {cls}: {"would convert" if dry else "converted"} {converted} local(s), left {left_count}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
