#pragma once
// An image for the tests of what the mouse hits (cGZRegion, cTSWinBMP, cTSWinBtn): its pixels are real, its slots fakes
// that log what changes something. Over the worlds of tests/user_tool_undoable_fx.h.
#include "user_tool_undoable_fx.h"

#include "gz/cGZRegion.h"
#include "gz/cIGZBuffer.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace hitfx {

using namespace madefx;

struct FakeImage {
    void **vt;
    Counted count;
    uint32_t format, bits, stride; // the format's number is cGZColorType's
    cGZRect bounds;
    bool noLock;
    int locks;
    bool hasTransparent;
    uint32_t transparent;
    std::vector<uint8_t> pixels;

    uint32_t Width() const { return uint32_t(bounds.right - bounds.left); }
    uint32_t Height() const { return uint32_t(bounds.bottom - bounds.top); }
    uint8_t *At(uint32_t x, uint32_t y) { return pixels.data() + size_t(y) * stride + size_t(x) * (bits / 8); }
    cIGZBuffer *Buffer() { return reinterpret_cast<cIGZBuffer *>(this); }
};

inline void LogRect(const char *what, const cGZRect *rect)
{
    if (rect) Log("%s %d %d %d %d", what, rect->left, rect->top, rect->right, rect->bottom);
    else Log("%s none", what);
}
inline void LogRegion(const cGZRegion &region)
{
    Log("%zu runs", region.mSpans.size());
    for (const PolygonSpan &span : region.mSpans) Log("row %d: %d to %d", span.y, span.x0, span.x1);
}

inline Table &ImageTable()
{
    static Table table;
    static const bool filled = [] {
        table.On(1, [](FakeImage *self, void *) -> uint32_t { return self->count.Add(); })
            .On(2, [](FakeImage *self, void *) -> uint32_t { return self->count.Drop(); })
            .On(6, [](FakeImage *self, void *, uint32_t flags) -> bool {
                Log("%s lock %#x", Name(self).c_str(), flags);
                if (self->noLock) return false;
                ++self->locks;
                return true;
            })
            .On(7, [](FakeImage *self, void *, uint32_t flags) -> bool {
                Log("%s unlock %#x", Name(self).c_str(), flags);
                --self->locks;
                return true;
            })
            .On(9, [](FakeImage *self, void *) -> uint32_t { return self->Width(); })
            .On(10, [](FakeImage *self, void *) -> uint32_t { return self->Height(); })
            .On(12, [](FakeImage *self, void *) -> const cGZRect * { return &self->bounds; })
            .On(15, [](FakeImage *self, void *, uint32_t *out) -> void * {
                *out = self->format;
                return out;
            })
            .On(16, [](FakeImage *self, void *) -> uint32_t { return self->bits; })
            .On(18, [](FakeImage *self, void *, uint32_t value, const cGZRect *clip) -> bool {
                Log("%s filled with %#x", Name(self).c_str(), value);
                LogRect("clip", clip);
                std::memset(self->pixels.data(), int(value & 0xff), self->pixels.size());
                return true;
            })
            .On(21, [](FakeImage *self, void *, uint32_t x, uint32_t y) -> uint32_t {
                if (!self->locks) Die("image", "a pixel without a lock");
                if (x >= self->Width() || y >= self->Height()) Die("image", "a pixel outside");
                uint32_t pixel = 0;
                std::memcpy(&pixel, self->At(x, y), self->bits / 8);
                return pixel;
            })
            .On(23, [](FakeImage *self, void *, uint32_t colour) -> void {
                Log("%s transparent colour %#x", Name(self).c_str(), colour);
                self->hasTransparent = true;
                self->transparent = colour;
            })
            .On(26, [](FakeImage *self, void *, uint32_t *colour) -> bool {
                if (self->hasTransparent) *colour = self->transparent;
                return self->hasTransparent;
            })
            .On(29, [](FakeImage *self, void *, const void *source, const cGZRect *from, const cGZRect *to,
                       const cGZRect *clip) -> bool {
                Log("%s gets %s", Name(self).c_str(), Name(source).c_str());
                LogRect("from", from);
                LogRect("to", to);
                LogRect("clip", clip);
                return true;
            })
            .On(30, [](FakeImage *self, void *, uint32_t r, uint32_t g, uint32_t b) -> uint32_t {
                return (r & 0xff) << 16 | (g & 0xff) << 8 | (b & 0xff) | self->format << 24;
            })
            .On(34, [](FakeImage *self, void *) -> void * {
                if (!self->locks) Die("image", "bits without a lock");
                return self->pixels.data();
            })
            .On(35, [](FakeImage *self, void *) -> uint32_t { return self->stride; });
        return true;
    }();
    (void)filled;
    return table;
}

inline uint32_t BitsOf(uint32_t format) { return format == 9 ? 32 : format == 8 ? 24 : 16; }

// An image of the format and size: pixels of its transparent colour, all but of it, and of a few alphas (all opaque in some
// images); what is right of a row is noise.
inline void PlaceImage(Rng &rng, FakeImage &image, const char *kind, int id, uint32_t format, uint32_t bits, uint32_t width,
                       uint32_t height)
{
    image.vt = ImageTable().Slots();
    Register(&image, &image.count, kind, id);
    image.format = format;
    image.bits = bits;
    image.noLock = rng.Chance(8);
    image.locks = 0;
    const int32_t left = int32_t(rng.Below(4)), top = int32_t(rng.Below(4));
    image.bounds = {left, top, left + int32_t(width), top + int32_t(height)};
    image.stride = width * (bits / 8) + rng.Below(5);
    image.pixels.assign(size_t(image.stride) * height + 8, 0);
    for (uint8_t &byte : image.pixels) byte = uint8_t(rng.Next());
    image.hasTransparent = rng.Chance(70);
    image.transparent = rng.Next() ^ rng.Next() << 16;
    if (rng.Chance(50) && bits < 32) image.transparent &= (1u << bits) - 1;

    static constexpr uint8_t kAlphas[] = {0, 7, 8, 9, 0x0f, 0x10, 0x7f, 0x80, 0xff, 0xff};
    const bool isOpaque = rng.Chance(40);
    const uint32_t likeTransparent = isOpaque ? 0 : rng.Below(80);
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            uint8_t *const pixel = image.At(x, y);
            if (rng.Chance(likeTransparent)) {
                const uint32_t value = rng.Chance(80) ? image.transparent : image.transparent ^ 1u << rng.Below(bits);
                std::memcpy(pixel, &value, bits / 8);
            } else {
                pixel[bits / 8 - 1] = isOpaque ? uint8_t(0xff) : rng.Pick(kAlphas);
            }
        }
    }
}

// Runs in rows, in order; a few of a row touch.
inline cGZRegion MakeRegion(Rng &rng)
{
    cGZRegion region;
    int32_t y = int32_t(rng.Below(3)) - 1;
    for (uint32_t rows = rng.Below(5); rows; --rows, y += int32_t(1 + rng.Below(2))) {
        int32_t x = int32_t(rng.Below(6)) - 2;
        for (uint32_t runs = rng.Below(5); runs; --runs) {
            const int32_t end = x + 1 + int32_t(rng.Below(4));
            region.mSpans.push_back({y, int16_t(x), int16_t(end)});
            x = end + (rng.Chance(8) ? 0 : 1 + int32_t(rng.Below(4)));
        }
    }
    return region;
}

} // namespace hitfx
