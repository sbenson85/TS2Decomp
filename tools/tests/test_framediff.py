#!/usr/bin/env python3
"""Tests for tools/framediff.py (frame capture comparison) on synthetic images: the PNG reader (every filter type,
RGBA, greyscale, palette), the BMP reader (the host's bottom-up 24-bit layout with row padding, a top-down one),
the difference share, the cell regions with their boxes and mean colours, the colour names, the difference picture,
and the exit codes.

Run: tools/py -I tools/tests/test_framediff.py
"""
import io
import os
import struct
import sys
import tempfile
import unittest
import zlib
from contextlib import redirect_stdout, redirect_stderr

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import framediff  # noqa: E402


def solid(w, h, rgb):
    return framediff.Image(w, h, [bytes(rgb) * w for _ in range(h)])


def paint(image, x0, y0, x1, y1, rgb):
    """A copy of image with the box [x0, x1) x [y0, y1) in rgb."""
    rows = [bytearray(r) for r in image.rows]
    for y in range(y0, y1):
        for x in range(x0, x1):
            rows[y][3 * x:3 * x + 3] = bytes(rgb)
    return framediff.Image(image.width, image.height, [bytes(r) for r in rows])


def filtered_png(width, height, rows, colour, bpp, filters, palette=None):
    """A PNG whose scanline y uses filter filters[y % len(filters)] (encoded here independently of the reader)."""
    raw = bytearray()
    prev = bytes(width * bpp)
    for y, line in enumerate(rows):
        f = filters[y % len(filters)]
        out = bytearray()
        for i, v in enumerate(line):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if f == 0:
                pred = 0
            elif f == 1:
                pred = a
            elif f == 2:
                pred = b
            elif f == 3:
                pred = (a + b) // 2
            else:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pred = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
            out.append((v - pred) & 255)
        raw += bytes([f]) + out
        prev = line
    blob = framediff.PNG_SIGNATURE + framediff._chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, colour, 0, 0, 0))
    if palette:
        blob += framediff._chunk(b"PLTE", palette)
    # Two IDAT chunks: the reader must join them.
    data = zlib.compress(bytes(raw))
    blob += framediff._chunk(b"IDAT", data[:5]) + framediff._chunk(b"IDAT", data[5:]) + framediff._chunk(b"IEND", b"")
    return blob


def bmp24(width, height, rows_rgb, top_down=False):
    """A 24-bit BMP laid out as the host's encoder writes it (src/hook/frameshot.h EncodeBmp)."""
    stride = (width * 3 + 3) & ~3
    pixels = bytearray()
    order = range(height) if top_down else range(height - 1, -1, -1)
    for y in order:
        line = bytearray()
        row = rows_rgb[y]
        for x in range(width):
            r, g, b = row[3 * x:3 * x + 3]
            line += bytes([b, g, r])
        line += b"\xee" * (stride - len(line))  # padding bytes the reader must skip
        pixels += line
    header = b"BM" + struct.pack("<IHHI", 54 + len(pixels), 0, 0, 54)
    info = struct.pack("<IiiHHIIiiII", 40, width, -height if top_down else height, 1, 24, 0, len(pixels), 2835, 2835, 0, 0)
    return header + info + bytes(pixels)


class Readers(unittest.TestCase):
    def setUp(self):
        # 5 x 4 with varied values so every filter's predictor matters.
        self.w, self.h = 5, 4
        self.rgb = [bytes(((x * 53 + y * 17 + k * 91) % 256) for x in range(self.w) for k in range(3)) for y in range(self.h)]

    def test_png_rgb_every_filter(self):
        for filters in ([0], [1], [2], [3], [4], [0, 1, 2, 3, 4]):
            image = framediff.read_png(filtered_png(self.w, self.h, self.rgb, 2, 3, filters))
            self.assertEqual((image.width, image.height), (self.w, self.h))
            self.assertEqual(image.rows, self.rgb, f"filters {filters}")

    def test_png_rgba_grey_palette(self):
        rgba = [bytes(v for x in range(self.w) for v in (*row[3 * x:3 * x + 3], 0x80)) for row in self.rgb]
        self.assertEqual(framediff.read_png(filtered_png(self.w, self.h, rgba, 6, 4, [4, 1])).rows, self.rgb)
        grey = [bytes([10, 20, 30, 40, 50])] * 2
        image = framediff.read_png(filtered_png(5, 2, grey, 0, 1, [2]))
        self.assertEqual(image.rows[1], bytes(v for g in (10, 20, 30, 40, 50) for v in (g, g, g)))
        palette = bytes([255, 0, 0, 0, 255, 0, 0, 0, 255])
        image = framediff.read_png(filtered_png(3, 1, [bytes([2, 0, 1])], 3, 1, [0], palette))
        self.assertEqual(image.rows[0], bytes([0, 0, 255, 255, 0, 0, 0, 255, 0]))

    def test_png_refusals(self):
        blob = framediff.PNG_SIGNATURE + framediff._chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 16, 2, 0, 0, 0))
        with self.assertRaises(framediff.ImageError):
            framediff.read_png(blob)
        blob = framediff.PNG_SIGNATURE + framediff._chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 2, 0, 0, 1))
        with self.assertRaises(framediff.ImageError):
            framediff.read_png(blob)

    def test_png_round_trip(self):
        image = framediff.Image(self.w, self.h, self.rgb)
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "x.png")
            framediff.write_png(path, image)
            self.assertEqual(framediff.read_image(path).rows, self.rgb)

    def test_bmp_bottom_up_and_top_down_with_padding(self):
        for top_down in (False, True):
            image = framediff.read_bmp(bmp24(self.w, self.h, self.rgb, top_down))  # 15-byte rows padded to 16
            self.assertEqual((image.width, image.height), (self.w, self.h))
            self.assertEqual(image.rows, self.rgb, f"top_down {top_down}")

    def test_read_image_rejects_other_files(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "x.png")
            with open(path, "wb") as f:
                f.write(b"GIF89a....")
            with self.assertRaises(framediff.ImageError):
                framediff.read_image(path)


class Compare(unittest.TestCase):
    def test_identical(self):
        a = solid(64, 64, (10, 20, 30))
        facts, _ = framediff.compare(a, a)
        self.assertEqual(facts["differing"], 0)
        self.assertEqual(facts["regions"], [])

    def test_threshold(self):
        a = solid(8, 8, (100, 100, 100))
        self.assertEqual(framediff.compare(a, solid(8, 8, (132, 100, 100)), threshold=32)[0]["differing"], 0)
        self.assertEqual(framediff.compare(a, solid(8, 8, (133, 100, 100)), threshold=32)[0]["differing"], 64)
        self.assertEqual(framediff.compare(a, solid(8, 8, (100, 100, 67)), threshold=32)[0]["differing"], 64)
        self.assertEqual(framediff.compare(a, solid(8, 8, (100, 133, 100)), threshold=32)[0]["differing"], 64)
        self.assertEqual(framediff.compare(a, solid(8, 8, (100, 132, 100)), threshold=32)[0]["differing"], 0)

    def test_two_regions_boxes_and_colours(self):
        base = solid(128, 96, (90, 120, 60))
        # A: a red patch at x 10-29, y 40-49 and a blue patch at x 100-109, y 0-4; B: brown and the plain background.
        a = paint(paint(base, 10, 40, 30, 50, (210, 30, 30)), 100, 0, 110, 5, (20, 20, 220))
        b = paint(base, 10, 40, 30, 50, (110, 70, 40))
        facts, mask = framediff.compare(a, b, threshold=32, cell=32)
        self.assertEqual(facts["differing"], 200 + 50)
        self.assertAlmostEqual(facts["share"], 250 / (128 * 96))
        self.assertEqual(len(facts["regions"]), 2)
        big, small = facts["regions"]
        # x 10-29 spans cell column 0; y 40-49 spans cell row 1: box x 0-31, y 32-63.
        self.assertEqual((big["x0"], big["y0"], big["x1"], big["y1"], big["pixels"]), (0, 32, 31, 63, 200))
        self.assertEqual((big["mean_a"], big["name_a"]), ("#d21e1e", "red"))
        self.assertEqual((big["mean_b"], big["name_b"]), ("#6e4628", "brown"))
        self.assertEqual((small["x0"], small["y0"], small["x1"], small["y1"], small["pixels"]), (96, 0, 127, 31, 50))
        self.assertEqual(small["name_a"], "blue")
        self.assertEqual(sum(sum(m) for m in mask), 250)
        self.assertEqual(mask[40][10], 1)
        self.assertEqual(mask[39][10], 0)

    def test_neighbouring_cells_join_and_edges_clip(self):
        base = solid(100, 40, (0, 0, 0))
        # Diagonal neighbours (cells (0,0) and (1,1)) join; cell (3,0), two columns away, doesn't; the last column of
        # cells is only 4 px wide and the last row 8 px high.
        b = paint(paint(paint(base, 0, 0, 2, 2, (255, 255, 255)), 33, 33, 35, 35, (255, 255, 255)), 98, 0, 100, 1, (255, 255, 255))
        facts, _ = framediff.compare(base, b, cell=32)
        boxes = sorted((r["x0"], r["y0"], r["x1"], r["y1"], r["cells"]) for r in facts["regions"])
        self.assertEqual(boxes, [(0, 0, 63, 39, 2), (96, 0, 99, 31, 1)])

    def test_sizes_differ(self):
        with self.assertRaises(framediff.ImageError):
            framediff.compare(solid(4, 4, (0, 0, 0)), solid(4, 5, (0, 0, 0)))

    def test_colour_names(self):
        cases = {(200, 30, 30): "red", (110, 70, 40): "brown", (240, 150, 30): "orange", (30, 160, 40): "green",
                 (20, 20, 220): "blue", (5, 5, 5): "black", (128, 128, 128): "grey", (250, 250, 250): "white",
                 (230, 220, 40): "yellow", (200, 40, 200): "magenta"}
        for rgb, name in cases.items():
            self.assertEqual(framediff.colour_name(rgb), name, rgb)


class CommandLine(unittest.TestCase):
    def run_main(self, *args):
        out, err = io.StringIO(), io.StringIO()
        with redirect_stdout(out), redirect_stderr(err):
            code = framediff.main(list(args))
        return code, out.getvalue(), err.getvalue()

    def test_report_exit_codes_and_picture(self):
        base = solid(64, 32, (90, 120, 60))
        a = paint(base, 4, 4, 8, 8, (210, 30, 30))
        with tempfile.TemporaryDirectory() as d:
            pa, pb, pc, diff = (os.path.join(d, n) for n in ("a.png", "b.bmp", "c.png", "diff.png"))
            framediff.write_png(pa, a)
            with open(pb, "wb") as f:
                f.write(bmp24(base.width, base.height, base.rows))
            framediff.write_png(pc, solid(10, 10, (0, 0, 0)))

            code, out, _ = self.run_main(pa, pb, "--out", diff)
            self.assertEqual(code, 1)
            self.assertIn("size 64x32, 0.78% of pixels differ (16 of 2,048", out)
            self.assertIn("region 1: x 0-31 y 0-31 (32x32), 16 px differ; A mean #d21e1e (red), B mean #5a783c", out)
            picture = framediff.read_image(diff)
            self.assertEqual(picture.rows[5][3 * 5:3 * 5 + 3], b"\xff\x00\xff")  # a differing pixel
            self.assertEqual(picture.rows[0][0:3], b"\xff\xff\x00")  # the region box's corner
            self.assertEqual(picture.rows[20][3 * 40:3 * 40 + 3], bytes([26, 26, 26]))  # B outside the box: a quarter of its luminance

            code, out, _ = self.run_main(pa, pa)
            self.assertEqual(code, 0)
            self.assertIn("0.00% of pixels differ", out)

            code, out, _ = self.run_main(pa, pb, "--json")
            self.assertEqual(code, 1)
            self.assertIn('"differing": 16', out)

            code, _, err = self.run_main(pa, pc)
            self.assertEqual(code, 2)
            self.assertIn("sizes differ", err)


if __name__ == "__main__":
    unittest.main()
