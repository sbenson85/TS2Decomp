#pragma once
// Pixel format lookup-table converter (used by cGZPersistBufferResource::ReadTgaRecord and other image loaders).
// Builds four 256-entry byte-lane tables mapping a 1..4 byte source pixel format to a destination pixel format,
// plus the source and destination byte widths at +0x1000 / +0x1004. RVAs are 1.18.0.187.
#include <cstddef>
#include <cstdint>

struct cGZColorType;

namespace gzpixel {

// Five-word pixel format descriptor: bits per pixel, then the four channel masks (alpha, red, green, blue).
struct PixelFormatDesc {
    uint32_t bits;
    uint32_t masks[4];

    // 0x9cd6a0 (__thiscall, ret 4): the format of a buffer colour type: formats 3/7 are 4444, 4 is 1555 with no alpha,
    // 5 is 565, 6 is 1555, 8 is 888 and 9 is 8888; any other gives all zeros. Returns this.
    PixelFormatDesc *Assign(const cGZColorType *type);
};
static_assert(sizeof(PixelFormatDesc) == 0x14, "PixelFormatDesc layout");

// 0x9cf2f0 (__cdecl): index of the lowest set bit of `mask` (0..31), or 0 when `mask` is 0.
uint32_t __cdecl CountTrailingZeros(uint32_t mask);

// Four 256-entry byte-lane conversion tables followed by source and destination bytes-per-pixel.
struct PixelFormatConverter {
    uint32_t mTables[4][256];     // +0x0000: mTables[byteIndex][byteValue]
    uint32_t mSrcBytesPerPixel;   // +0x1000: src.bits >> 3
    uint32_t mDstBytesPerPixel;   // +0x1004: dst.bits >> 3

    // 0x9cea90 (__thiscall, ret 8): populates the 4x256 lookup tables to convert pixels from `src` to `dst`,
    // filling destination channels absent in `src` with all-ones in byte-lane 0, and records the byte widths.
    void Build(const PixelFormatDesc *dst, const PixelFormatDesc *src);

    // 0x9cd890 (__thiscall, ret 0x18): `rows` rows of `width` pixels, each pixel the sum of the four lane tables over its
    // source bytes, stored in the low destination-width bytes. Rows are `srcStride` / `dstStride` bytes apart. Does
    // nothing for a source width other than 2 to 4 bytes or a destination width other than 2 to 4.
    void Convert(uint8_t *dst, int32_t dstStride, const uint8_t *src, int32_t srcStride, uint32_t width, uint32_t rows) const;
};
static_assert(offsetof(PixelFormatConverter, mSrcBytesPerPixel) == 0x1000, "mSrcBytesPerPixel offset");
static_assert(offsetof(PixelFormatConverter, mDstBytesPerPixel) == 0x1004, "mDstBytesPerPixel offset");
static_assert(sizeof(PixelFormatConverter) == 0x1008, "PixelFormatConverter size");

} // namespace gzpixel
