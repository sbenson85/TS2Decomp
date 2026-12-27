"""Reads the game's window-tree dumps (ts2wintree.txt; the "wintree" control command, docs/ui-testing.md).

  tools/py -I tools/wintree.py FILE                         list the dumps (header lines)
  tools/py -I tools/wintree.py FILE LABEL [--all]           the shown windows of dump LABEL (effectively visible: the
                                                            window and every parent), with their id path and client box
  tools/py -I tools/wintree.py FILE LABEL --at X,Y          the shown windows under client point X,Y, deepest last
  tools/py -I tools/wintree.py FILE LABEL --id ID[/ID...]   the windows a clickwin/press/whenwin path names

Client coordinates: each area is relative to its parent; the root's area is the UI's size, which the game scales to the
window's client area (2560x1361 at -w on this desktop: 1738x924 * 1.473). --client WxH sets the client size (default
2560x1361). The paths printed are what the host's clickwin/press/whenwin take (host/control_ui.cpp): ids joined by '/',
each one a child of the one before, the first one anywhere in the tree.
"""
import argparse
import re
import sys

LINE = re.compile(r'^( *)(\S+) id=([0-9a-f]+) area=(-?\d+),(-?\d+),(-?\d+),(-?\d+) (vis|hid) (ena|dis) children=(\d+)(?: text="(.*)")?')


def dumps(path):
    out, cur = [], None
    with open(path, encoding='latin-1') as f:
        for raw in f:
            raw = raw.rstrip('\n')
            if raw.startswith('wintree '):
                parts = raw.split()
                cur = {'frame': int(parts[1]), 'label': parts[2], 'header': raw, 'windows': []}
                out.append(cur)
                continue
            m = LINE.match(raw)
            if cur is None or not m:
                continue
            ind, cls, wid, l, t, r, b, vis, ena, n, text = m.groups()
            cur['windows'].append({'depth': len(ind) // 2, 'class': cls, 'id': int(wid, 16), 'area': tuple(map(int, (l, t, r, b))),
                                   'vis': vis == 'vis', 'ena': ena == 'ena', 'text': text or ''})
    return out


def resolve(windows, client):
    """Adds abs (UI units), shown, path (ids from the root's child) and client box to each window."""
    stack = []
    scale = None
    for w in windows:
        while stack and stack[-1]['depth'] >= w['depth']:
            stack.pop()
        parent = stack[-1] if stack else None
        l, t, r, b = w['area']
        if parent is None:
            w['abs'] = (0, 0, r - l, b - t)
            w['shown'] = w['vis']
            w['path'] = []
            scale = (client[0] / max(1, r - l), client[1] / max(1, b - t))
        else:
            px, py = parent['abs'][0], parent['abs'][1]
            w['abs'] = (px + l, py + t, px + r, py + b)
            w['shown'] = parent['shown'] and w['vis']
            w['path'] = parent['path'] + [w['id']]
        a = w['abs']
        w['client'] = (round(a[0] * scale[0]), round(a[1] * scale[1]), round(a[2] * scale[0]), round(a[3] * scale[1]))
        stack.append(w)


def fmt(w):
    c = w['client']
    centre = ((c[0] + c[2]) // 2, (c[1] + c[3]) // 2)
    path = '/'.join('%x' % i for i in w['path'])
    text = ' "%s"' % w['text'] if w['text'] else ''
    state = ('' if w['shown'] else ' hidden') + ('' if w['ena'] else ' disabled')
    return '%s%s %s client=%d,%d-%d,%d centre=%d,%d%s%s' % ('  ' * w['depth'], w['class'], path or '(root)', c[0], c[1], c[2], c[3],
                                                          centre[0], centre[1], state, text)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('file')
    ap.add_argument('label', nargs='?')
    ap.add_argument('--all', action='store_true', help='hidden windows too')
    ap.add_argument('--at', help='X,Y client point')
    ap.add_argument('--id', help='ID[/ID...] path (hex)')
    ap.add_argument('--client', default='2560x1361')
    args = ap.parse_args()
    client = tuple(int(v) for v in args.client.lower().split('x'))
    all_dumps = dumps(args.file)
    if not args.label:
        for d in all_dumps:
            print(d['header'])
        return 0
    chosen = [d for d in all_dumps if d['label'] == args.label]
    if not chosen:
        print('no dump labelled %s' % args.label, file=sys.stderr)
        return 1
    windows = chosen[-1]['windows']
    resolve(windows, client)
    if args.at:
        x, y = (int(v) for v in args.at.split(','))
        for w in windows:
            c = w['client']
            if w['shown'] and c[0] <= x < c[2] and c[1] <= y < c[3]:
                print(fmt(w))
        return 0
    if args.id:
        want = [int(v, 16) for v in args.id.split('/')]
        for w in windows:
            p = w['path']
            if len(p) >= len(want) and p[-len(want):] == want:
                print(fmt(w))
        return 0
    for w in windows:
        if args.all or w['shown']:
            print(fmt(w))
    return 0


if __name__ == '__main__':
    sys.exit(main())
