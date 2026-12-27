#pragma once
// The part of an image or a window that the mouse hits, as runs of pixels in rows (RVAs are 1.18.0.187; the image has no
// RTTI for it, so the name is ours).
#include "gz/GZScanConvert.h" // PolygonSpan
#include "gz/cIGZBuffer.h"

#include <cstdint>
#include <vector>

struct cGZRegion {
    std::vector<PolygonSpan> mSpans; // by row, then from left to right; those of a row do not touch

    void Clear() { mSpans.clear(); }
    bool IsEmpty() const { return mSpans.empty(); }

    // 0x9cf240 (thiscall, ret 4): the rectangle, its right and bottom edges not included. An empty one gives no pixels.
    void SetRect(const cGZRect &rect);
    // 0x9ced00 (thiscall, ret 4): the pixels of the image that are not of its transparent colour, all of them when it has
    // none. Nothing when the image can't be locked.
    void SetSolidPixels(cIGZBuffer *image);
    // 0x9ce3a0 (thiscall, ret 8): the pixels of both. Neither may be this region.
    void SetUnion(const cGZRegion &first, const cGZRegion &second);
    // 0x9ce2f0 (thiscall, ret 8)
    bool Contains(int32_t x, int32_t y) const;
};
static_assert(sizeof(cGZRegion) == 0xc, "cGZRegion size");
