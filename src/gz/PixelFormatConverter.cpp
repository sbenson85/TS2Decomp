// Pixel format lookup-table converter (0x9cea90, 0x9cf2f0): see gz/PixelFormatConverter.h.
#include "gz/PixelFormatConverter.h"

#include "gz/cIGZBuffer.h"

#include <cstring>

namespace gzpixel {
namespace {

// Count of leading zeros in `mask` (0..31), or 0 when `mask` is 0.
uint32_t CountLeadingZeros(uint32_t mask)
{
    uint32_t highBit = 31;
    if (mask != 0) {
        while (static_cast<int32_t>(mask) >= 0) {
            --highBit;
            mask <<= 1;
        }
    }
    return 31u - highBit;
}

} // namespace

PixelFormatDesc *PixelFormatDesc::Assign(const cGZColorType *type)
{
    switch (type->format) {
    case 3:
    case 7: *this = {16, {0xf000, 0x0f00, 0x00f0, 0x000f}}; break;
    case 4: *this = {16, {0, 0x7c00, 0x03e0, 0x001f}}; break;
    case 5: *this = {16, {0, 0xf800, 0x07e0, 0x001f}}; break;
    case 6: *this = {16, {0x8000, 0x7c00, 0x03e0, 0x001f}}; break;
    case 8: *this = {32, {0, 0xff0000, 0xff00, 0xff}}; break;
    case 9: *this = {32, {0xff000000, 0xff0000, 0xff00, 0xff}}; break;
    default: *this = {0, {0, 0, 0, 0}}; break;
    }
    return this;
}

void PixelFormatConverter::Convert(uint8_t *dst, int32_t dstStride, const uint8_t *src, int32_t srcStride, uint32_t width,
                                   uint32_t rows) const
{
    const uint32_t outBytes = mDstBytesPerPixel, inBytes = mSrcBytesPerPixel;
    if (outBytes < 2 || outBytes > 4 || inBytes < 2 || inBytes > 4) return;
    for (; rows != 0; --rows, src += srcStride, dst += dstStride) {
        const uint8_t *in = src;
        uint8_t *out = dst;
        for (uint32_t x = 0; x < width; ++x, in += inBytes, out += outBytes) {
            uint32_t pixel = 0;
            for (uint32_t lane = 0; lane < inBytes; ++lane) pixel += mTables[lane][in[lane]];
            std::memcpy(out, &pixel, outBytes);
        }
    }
}

uint32_t __cdecl CountTrailingZeros(uint32_t mask)
{
    uint32_t shift = 0;
    if (mask != 0) {
        while ((mask & 1u) == 0) {
            mask >>= 1;
            ++shift;
        }
    }
    return shift;
}

void PixelFormatConverter::Build(const PixelFormatDesc *dst, const PixelFormatDesc *src)
{
    uint32_t srcShift[4];
    uint32_t scale[4];
    uint32_t dstShift[4];
    uint32_t missingFill = 0;

    for (int c = 0; c < 4; ++c) {
        srcShift[c] = CountTrailingZeros(src->masks[c]);
        scale[c] = src->masks[c] != 0 ? (0xffffffffu / (src->masks[c] >> srcShift[c])) : 0u;
        dstShift[c] = CountLeadingZeros(dst->masks[c]);
        if (src->masks[c] == 0) missingFill += dst->masks[c];
    }

    uint32_t step = 1;
    for (int lane = 0; lane < 4; ++lane) {
        uint32_t value = 0;
        for (int entry = 0; entry < 256; ++entry) {
            uint32_t out = missingFill;
            for (int c = 0; c < 4; ++c) {
                const uint32_t scaled = ((value & src->masks[c]) >> srcShift[c]) * scale[c];
                out += (scaled >> dstShift[c]) & dst->masks[c];
            }
            mTables[lane][entry] = out;
            value += step;
        }
        step <<= 8;
        missingFill = 0;
    }

    mSrcBytesPerPixel = src->bits >> 3;
    mDstBytesPerPixel = dst->bits >> 3;
}

} // namespace gzpixel
