#include "gz/cGZRegion.h"

#include <algorithm>
#include <cstring>
#include <tuple>

namespace {

constexpr uint32_t kReadPixels = 0x8040; // Lock's flags

using SpanIterator = std::vector<PolygonSpan>::const_iterator;

bool Precedes(const PolygonSpan &left, const PolygonSpan &right)
{
    return std::tie(left.y, left.x0, left.x1) < std::tie(right.y, right.x0, right.x1);
}

// Extends `span` with those from `next` on that overlap or touch it, and moves `next` past them. Whether there was one.
bool Absorb(PolygonSpan &span, SpanIterator &next, SpanIterator end)
{
    const SpanIterator first = next;
    for (; next != end && next->y == span.y && next->x0 <= span.x1; ++next) span.x1 = std::max(span.x1, next->x1);
    return next != first;
}

// The runs of pixels other than `transparent` in rows of pixels of kPixelBytes bytes.
template <class Pixel, uint32_t kPixelBytes = sizeof(Pixel)>
void AppendSolidRuns(std::vector<PolygonSpan> &spans, const uint8_t *row, uint32_t stride, uint32_t width, uint32_t height,
                     Pixel transparent)
{
    for (uint32_t y = 0; y < height; ++y, row += stride) {
        const auto isSolid = [&](uint32_t x) {
            Pixel pixel = 0;
            std::memcpy(&pixel, row + x * kPixelBytes, kPixelBytes);
            return pixel != transparent;
        };
        for (uint32_t x = 0; x < width;) {
            if (!isSolid(x)) {
                ++x;
                continue;
            }
            const uint32_t start = x;
            while (x < width && isSolid(x)) ++x;
            spans.push_back({static_cast<int32_t>(y), static_cast<int16_t>(start), static_cast<int16_t>(x)});
        }
    }
}

} // namespace

// 0x9cf240
void cGZRegion::SetRect(const cGZRect &rect)
{
    mSpans.clear();
    if (rect.bottom <= rect.top || rect.right <= rect.left) return;
    mSpans.reserve(static_cast<size_t>(rect.bottom - rect.top));
    for (int32_t y = rect.top; y < rect.bottom; ++y) {
        mSpans.push_back({y, static_cast<int16_t>(rect.left), static_cast<int16_t>(rect.right)});
    }
}

// 0x9ced00
void cGZRegion::SetSolidPixels(cIGZBuffer *image)
{
    mSpans.clear();
    const cGZRect &bounds = *image->GetBoundsPtr();
    const int32_t width = bounds.right - bounds.left;
    const int32_t height = bounds.bottom - bounds.top;
    uint32_t transparent;
    if (!image->GetTransparentColor(&transparent)) {
        SetRect({0, 0, width, height});
        return;
    }
    if (!image->Lock(kReadPixels)) return;
    const uint32_t stride = image->GetColorSurfaceStride();
    const uint8_t *const bits = static_cast<const uint8_t *>(image->GetColorSurfaceBits());
    switch (image->GetBitsPerPixel()) {
    case 8: AppendSolidRuns(mSpans, bits, stride, width, height, static_cast<uint8_t>(transparent)); break;
    case 16: AppendSolidRuns(mSpans, bits, stride, width, height, static_cast<uint16_t>(transparent)); break;
    case 24: AppendSolidRuns<uint32_t, 3>(mSpans, bits, stride, width, height, transparent); break;
    case 32: AppendSolidRuns(mSpans, bits, stride, width, height, transparent); break;
    }
    image->Unlock(kReadPixels);
}

// 0x9ce3a0
void cGZRegion::SetUnion(const cGZRegion &first, const cGZRegion &second)
{
    mSpans.clear();
    SpanIterator nextFirst = first.mSpans.begin(), nextSecond = second.mSpans.begin();
    const SpanIterator endFirst = first.mSpans.end(), endSecond = second.mSpans.end();
    while (nextFirst != endFirst && nextSecond != endSecond) {
        const bool startsInSecond = Precedes(*nextSecond, *nextFirst);
        PolygonSpan span = startsInSecond ? *nextSecond++ : *nextFirst++;
        // What touches it, from each region in turn, until one has nothing more.
        bool fromFirst = startsInSecond;
        while (fromFirst ? Absorb(span, nextFirst, endFirst) : Absorb(span, nextSecond, endSecond)) fromFirst = !fromFirst;
        mSpans.push_back(span);
    }
    mSpans.insert(mSpans.end(), nextFirst, endFirst);
    mSpans.insert(mSpans.end(), nextSecond, endSecond);
}

// 0x9ce2f0
bool cGZRegion::Contains(int32_t x, int32_t y) const
{
    // The first span that starts right of the point; the one before it is the only one that can hold the point.
    const int16_t right = static_cast<int16_t>(x + 1);
    auto span = std::lower_bound(mSpans.begin(), mSpans.end(), PolygonSpan{y, right, right}, Precedes);
    // ORIGINAL-BUG: a point in the region's last span has none after it, so it is taken to be outside (0x9ce367).
    if (span == mSpans.end()) return false;
    if (span != mSpans.begin()) --span;
    return span->y == y && span->x0 <= x && x < span->x1;
}
