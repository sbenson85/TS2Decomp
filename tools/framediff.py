#!/usr/bin/env python3
"""Compare two frame captures pixel by pixel: how much differs, where, and in what colours.

    tools/py -I tools/framediff.py A.png B.png [--threshold 32] [--cell 32] [--out diff.png] [--json]

Inputs: PNG (8-bit greyscale, grey+alpha, RGB, RGBA or palette; not interlaced), as tools/scenario.ps1's frame: steps
write them (local/screenshots/<stamp>-NAME.png), or the host's 24/32-bit BMP (ts2frame-*.bmp) directly. Pure Python
(the venv has no Pillow): a 1280x1024 pair takes a few seconds.

A pixel differs when any of its red, green or blue values differs by more than --threshold (0-255; alpha is ignored).
The image is cut into --cell x --cell cells; cells holding a differing pixel are joined (8-neighbours) into regions,
each reported with its bounding box in pixels, its differing pixel count and the mean colour of those pixels in A and
in B, with a coarse colour name, so "red in A, brown in B" reads from the text:

    size 1280x1024, 3.12% of pixels differ (40,883 of 1,310,720; threshold 32, cells 32 px)
    region 1: x 384-543 y 160-255 (160x96), 12,001 px differ; A mean #c81e1e (red), B mean #6e4b32 (brown)

--out writes a picture of the differences: B in dim grey, differing pixels in magenta, region boxes in yellow.
--json prints the same facts as one JSON object. Exit code: 0 no pixel differs, 1 some differ, 2 the inputs can't be
compared (unreadable, or different sizes).
"""
import argparse
import colorsys
import json
import struct
import sys
import zlib


class ImageError(Exception):
    pass


class Image:
    """width, height and rows of RGB bytes (3 bytes per pixel, top row first)."""

    def __init__(self, width, height, rows):
        self.width, self.height, self.rows = width, height, rows


# ---- PNG ----

PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"


def _unfilter(data, width, height, bpp):
    """The raw scanlines of a non-interlaced 8-bit image: filter bytes removed, filters undone."""
    stride = width * bpp
    rows = []
    prev = bytearray(stride)
    pos = 0
    for _ in range(height):
        if pos + 1 + stride > len(data):
            raise ImageError("PNG: image data too short")
        ftype = data[pos]
        line = bytearray(data[pos + 1:pos + 1 + stride])
        pos += 1 + stride
        if ftype == 0:
            pass
        elif ftype == 1:  # Sub
            for i in range(bpp, stride):
                line[i] = (line[i] + line[i - bpp]) & 255
        elif ftype == 2:  # Up
            for i in range(stride):
                line[i] = (line[i] + prev[i]) & 255
        elif ftype == 3:  # Average
            for i in range(stride):
                left = line[i - bpp] if i >= bpp else 0
                line[i] = (line[i] + ((left + prev[i]) >> 1)) & 255
        elif ftype == 4:  # Paeth
            for i in range(stride):
                a = line[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pred = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                line[i] = (line[i] + pred) & 255
        else:
            raise ImageError(f"PNG: unknown filter type {ftype}")
        rows.append(line)
        prev = line
    return rows


def read_png(blob):
    if not blob.startswith(PNG_SIGNATURE):
        raise ImageError("not a PNG")
    pos = len(PNG_SIGNATURE)
    header = None
    palette = None
    idat = []
    while pos + 8 <= len(blob):
        length, kind = struct.unpack(">I4s", blob[pos:pos + 8])
        body = blob[pos + 8:pos + 8 + length]
        pos += 12 + length
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", body)
        elif kind == b"PLTE":
            palette = body
        elif kind == b"IDAT":
            idat.append(body)
        elif kind == b"IEND":
            break
    if header is None:
        raise ImageError("PNG: no IHDR")
    width, height, depth, colour, _compression, _filter, interlace = header
    if depth != 8:
        raise ImageError(f"PNG: bit depth {depth} not supported (8 only)")
    if interlace:
        raise ImageError("PNG: interlaced images not supported")
    bpp = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(colour)
    if bpp is None:
        raise ImageError(f"PNG: colour type {colour} not supported")
    if colour == 3 and palette is None:
        raise ImageError("PNG: palette image without PLTE")
    lines = _unfilter(zlib.decompress(b"".join(idat)), width, height, bpp)
    rows = []
    for line in lines:
        if colour == 2:
            rows.append(bytes(line))
        elif colour == 6:
            out = bytearray(width * 3)
            out[0::3], out[1::3], out[2::3] = line[0::4], line[1::4], line[2::4]
            rows.append(bytes(out))
        elif colour in (0, 4):
            grey = line[0::bpp]
            out = bytearray(width * 3)
            out[0::3] = out[1::3] = out[2::3] = grey
            rows.append(bytes(out))
        else:  # palette
            rows.append(b"".join(palette[3 * i:3 * i + 3] for i in line))
    return Image(width, height, rows)


def _chunk(kind, body):
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)


def write_png(path, image):
    raw = b"".join(b"\x00" + bytes(row) for row in image.rows)
    blob = (PNG_SIGNATURE + _chunk(b"IHDR", struct.pack(">IIBBBBB", image.width, image.height, 8, 2, 0, 0, 0)) +
            _chunk(b"IDAT", zlib.compress(raw, 6)) + _chunk(b"IEND", b""))
    with open(path, "wb") as f:
        f.write(blob)


# ---- BMP (the host's ts2frame-*.bmp: 24-bit; 32-bit read too) ----

def read_bmp(blob):
    if blob[:2] != b"BM" or len(blob) < 54:
        raise ImageError("not a BMP")
    offset = struct.unpack_from("<I", blob, 10)[0]
    width, height = struct.unpack_from("<ii", blob, 18)
    bits, compression = struct.unpack_from("<HI", blob, 28)
    if bits not in (24, 32) or compression not in (0, 3):
        raise ImageError(f"BMP: {bits}-bit, compression {compression} not supported (24/32-bit uncompressed only)")
    bottom_up = height > 0
    height = abs(height)
    bpp = bits // 8
    stride = (width * bpp + 3) & ~3
    rows = []
    for y in range(height):
        start = offset + stride * ((height - 1 - y) if bottom_up else y)
        line = blob[start:start + width * bpp]
        if len(line) < width * bpp:
            raise ImageError("BMP: pixel data too short")
        out = bytearray(width * 3)
        out[0::3], out[1::3], out[2::3] = line[2::bpp], line[1::bpp], line[0::bpp]
        rows.append(bytes(out))
    return Image(width, height, rows)


def read_image(path):
    with open(path, "rb") as f:
        blob = f.read()
    if blob.startswith(PNG_SIGNATURE):
        return read_png(blob)
    if blob[:2] == b"BM":
        return read_bmp(blob)
    raise ImageError(f"{path}: neither PNG nor BMP")


# ---- comparison ----

def colour_name(rgb):
    """A coarse name for a mean colour (enough to tell red from brown from grey)."""
    r, g, b = (c / 255 for c in rgb)
    h, s, v = colorsys.rgb_to_hsv(r, g, b)
    if v < 0.15:
        return "black"
    if s < 0.18:
        return "white" if v > 0.85 else ("light grey" if v > 0.6 else ("grey" if v > 0.3 else "dark grey"))
    deg = h * 360
    if deg < 15 or deg >= 345:
        name = "red" if v > 0.45 else "dark red"
    elif deg < 45:
        name = "orange" if v > 0.7 else "brown"
    elif deg < 70:
        name = "yellow" if v > 0.6 else "olive"
    elif deg < 160:
        name = "green"
    elif deg < 200:
        name = "cyan"
    elif deg < 255:
        name = "blue"
    elif deg < 290:
        name = "purple"
    else:
        name = "magenta" if v > 0.5 else "dark magenta"
    if s < 0.35 and name not in ("brown",):
        name = "greyish " + name
    return name


def _hex(rgb):
    return "#%02x%02x%02x" % rgb


def compare(a, b, threshold=32, cell=32):
    """The facts framediff prints, as a dict; mask[y] is a bytearray of 0/1 per pixel."""
    if (a.width, a.height) != (b.width, b.height):
        raise ImageError(f"sizes differ: {a.width}x{a.height} and {b.width}x{b.height}")
    w, h = a.width, a.height
    cols, rowsn = (w + cell - 1) // cell, (h + cell - 1) // cell
    cells = {}  # (cx, cy) -> [count, sumA r,g,b, sumB r,g,b]
    mask = []
    total = 0
    for y in range(h):
        ra, rb = a.rows[y], b.rows[y]
        m = bytearray(w)
        if ra != rb:
            cy = y // cell
            for x in range(w):
                i = 3 * x
                ar, ag, ab_ = ra[i], ra[i + 1], ra[i + 2]
                br, bg, bb = rb[i], rb[i + 1], rb[i + 2]
                if abs(ar - br) > threshold or abs(ag - bg) > threshold or abs(ab_ - bb) > threshold:
                    m[x] = 1
                    total += 1
                    key = (x // cell, cy)
                    c = cells.get(key)
                    if c is None:
                        c = cells[key] = [0, 0, 0, 0, 0, 0, 0]
                    c[0] += 1
                    c[1] += ar
                    c[2] += ag
                    c[3] += ab_
                    c[4] += br
                    c[5] += bg
                    c[6] += bb
        mask.append(m)
    # Regions: 8-connected groups of differing cells.
    seen = set()
    regions = []
    for start in sorted(cells, key=lambda k: (k[1], k[0])):
        if start in seen:
            continue
        stack = [start]
        seen.add(start)
        members = []
        while stack:
            cx, cy = stack.pop()
            members.append((cx, cy))
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    n = (cx + dx, cy + dy)
                    if n in cells and n not in seen:
                        seen.add(n)
                        stack.append(n)
        sums = [sum(cells[k][i] for k in members) for i in range(7)]
        count = sums[0]
        mean_a = tuple(round(s / count) for s in sums[1:4])
        mean_b = tuple(round(s / count) for s in sums[4:7])
        x0 = min(k[0] for k in members) * cell
        y0 = min(k[1] for k in members) * cell
        x1 = min(w, (max(k[0] for k in members) + 1) * cell) - 1
        y1 = min(h, (max(k[1] for k in members) + 1) * cell) - 1
        regions.append({"x0": x0, "y0": y0, "x1": x1, "y1": y1, "cells": len(members), "pixels": count,
                        "mean_a": _hex(mean_a), "name_a": colour_name(mean_a),
                        "mean_b": _hex(mean_b), "name_b": colour_name(mean_b)})
    regions.sort(key=lambda r: (-r["pixels"], r["y0"], r["x0"]))
    return {"width": w, "height": h, "threshold": threshold, "cell": cell, "differing": total,
            "share": total / (w * h) if w * h else 0.0, "grid": [cols, rowsn], "regions": regions}, mask


def diff_picture(b, mask, regions):
    """B in dim grey, differing pixels magenta, region boxes yellow."""
    rows = []
    for y in range(b.height):
        src, m = b.rows[y], mask[y]
        out = bytearray(b.width * 3)
        for x in range(b.width):
            if m[x]:
                out[3 * x:3 * x + 3] = b"\xff\x00\xff"
            else:
                i = 3 * x
                g = (src[i] * 77 + src[i + 1] * 150 + src[i + 2] * 29) >> 10  # a quarter of the luminance
                out[i] = out[i + 1] = out[i + 2] = g
        rows.append(out)
    for r in regions:
        for x in range(r["x0"], r["x1"] + 1):
            for y in (r["y0"], r["y1"]):
                rows[y][3 * x:3 * x + 3] = b"\xff\xff\x00"
        for y in range(r["y0"], r["y1"] + 1):
            for x in (r["x0"], r["x1"]):
                rows[y][3 * x:3 * x + 3] = b"\xff\xff\x00"
    return Image(b.width, b.height, rows)


def report_lines(facts, max_regions):
    w, h = facts["width"], facts["height"]
    lines = [f"size {w}x{h}, {100 * facts['share']:.2f}% of pixels differ ({facts['differing']:,} of {w * h:,}; "
             f"threshold {facts['threshold']}, cells {facts['cell']} px)"]
    regions = facts["regions"]
    for n, r in enumerate(regions[:max_regions], 1):
        lines.append(f"region {n}: x {r['x0']}-{r['x1']} y {r['y0']}-{r['y1']} ({r['x1'] - r['x0'] + 1}x{r['y1'] - r['y0'] + 1}), "
                     f"{r['pixels']:,} px differ; A mean {r['mean_a']} ({r['name_a']}), B mean {r['mean_b']} ({r['name_b']})")
    if len(regions) > max_regions:
        rest = sum(r["pixels"] for r in regions[max_regions:])
        lines.append(f"... {len(regions) - max_regions} more regions ({rest:,} px); --max-regions to see them")
    return lines


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("a")
    ap.add_argument("b")
    ap.add_argument("--threshold", type=int, default=32, help="per-channel difference that counts (default 32)")
    ap.add_argument("--cell", type=int, default=32, help="grid cell size in pixels (default 32)")
    ap.add_argument("--max-regions", type=int, default=20)
    ap.add_argument("--out", help="write a difference picture (PNG)")
    ap.add_argument("--json", action="store_true", help="print the facts as JSON")
    args = ap.parse_args(argv)
    if args.cell < 1 or not 0 <= args.threshold <= 255:
        ap.error("--cell must be >= 1 and --threshold 0-255")
    try:
        a, b = read_image(args.a), read_image(args.b)
        facts, mask = compare(a, b, args.threshold, args.cell)
    except (ImageError, OSError, zlib.error, struct.error) as e:
        print(f"framediff: {e}", file=sys.stderr)
        return 2
    if args.out:
        write_png(args.out, diff_picture(b, mask, facts["regions"]))
    if args.json:
        print(json.dumps(facts, indent=1))
    else:
        print("\n".join(report_lines(facts, args.max_regions)))
        if args.out:
            print(f"difference picture: {args.out}")
    return 1 if facts["differing"] else 0


if __name__ == "__main__":
    sys.exit(main())
