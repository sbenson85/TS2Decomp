// The frame capture's BMP encoder (src/hook/frameshot.h, the "frameshot" control command): headers, bottom-up row
// order, row padding for widths not divisible by 4, the back buffer formats, and the label clean-up. Not a differential
// test (no original function): rva 0. The Direct3D side runs only in the game.
#include "difftest.h"
#include "hook/frameshot.h"

#include <cstdint>
#include <vector>

namespace {

uint32_t U32(const std::vector<uint8_t> &b, size_t at)
{
    return b[at] | (b[at + 1] << 8) | (b[at + 2] << 16) | (static_cast<uint32_t>(b[at + 3]) << 24);
}

// The BMP pixel at (x, y), y counted from the top of the image, as 0xRRGGBB.
uint32_t PixelAt(const std::vector<uint8_t> &b, uint32_t x, uint32_t y)
{
    const uint32_t width = U32(b, 18), height = U32(b, 22), row = (width * 3 + 3) & ~3u;
    const size_t at = U32(b, 10) + static_cast<size_t>(row) * (height - 1 - y) + x * 3;
    return (b[at + 2] << 16) | (b[at + 1] << 8) | b[at];
}

} // namespace

DIFF_TEST(HookFrameshot_Bmp, 0)
{
    using frameshot::PixelFormat;
    // 3 x 2, X8R8G8B8, a pitch wider than the row (16 bytes for 12): top row red, green, blue; bottom row white, black,
    // grey. The padding dwords hold garbage that must not show.
    {
        const uint32_t src[8] = {0xffff0000, 0x0000ff00, 0x000000ff, 0xdeadbeef, 0x00ffffff, 0x00000000, 0x00808080, 0xdeadbeef};
        std::vector<uint8_t> b;
        if (!frameshot::EncodeBmp(reinterpret_cast<const uint8_t *>(src), 16, 3, 2, PixelFormat::X8R8G8B8, b)) ctx.Fail("3x2 refused");
        const uint32_t row = 12; // 9 bytes padded to 12
        if (b.size() != 54 + row * 2) ctx.Fail("3x2 size %zu", b.size());
        if (b[0] != 'B' || b[1] != 'M' || U32(b, 2) != b.size() || U32(b, 10) != 54 || U32(b, 14) != 40)
            ctx.Fail("3x2 headers");
        if (U32(b, 18) != 3 || U32(b, 22) != 2 || (b[26] | b[27] << 8) != 1 || (b[28] | b[29] << 8) != 24 || U32(b, 30) != 0 ||
            U32(b, 34) != row * 2)
            ctx.Fail("3x2 info header: %u x %u", U32(b, 18), U32(b, 22));
        const uint32_t want[2][3] = {{0xff0000, 0x00ff00, 0x0000ff}, {0xffffff, 0x000000, 0x808080}};
        for (uint32_t y = 0; y < 2; ++y)
            for (uint32_t x = 0; x < 3; ++x)
                if (PixelAt(b, x, y) != want[y][x]) ctx.Fail("3x2 pixel (%u,%u) %06x, want %06x", x, y, PixelAt(b, x, y), want[y][x]);
        // The file's first row is the image's bottom row (white first), and the padding bytes are zero.
        if (b[54] != 0xff || b[55] != 0xff || b[56] != 0xff) ctx.Fail("3x2 first stored row isn't the bottom one");
        if (b[54 + 9] || b[54 + 10] || b[54 + 11]) ctx.Fail("3x2 padding not zero");
    }
    // A8R8G8B8: alpha ignored.
    {
        const uint32_t src[1] = {0x12345678};
        std::vector<uint8_t> b;
        if (!frameshot::EncodeBmp(reinterpret_cast<const uint8_t *>(src), 4, 1, 1, PixelFormat::A8R8G8B8, b) || PixelAt(b, 0, 0) != 0x345678)
            ctx.Fail("A8R8G8B8 1x1");
        if (b.size() != 54 + 4) ctx.Fail("1x1 row not padded to 4 (%zu)", b.size());
    }
    // R5G6B5, 5 x 1 (15 bytes padded to 16): full red, full green, full blue, white, one step of each.
    {
        const uint16_t src[5] = {0xf800, 0x07e0, 0x001f, 0xffff, (1 << 11) | (1 << 5) | 1};
        std::vector<uint8_t> b;
        if (!frameshot::EncodeBmp(reinterpret_cast<const uint8_t *>(src), 10, 5, 1, PixelFormat::R5G6B5, b)) ctx.Fail("R5G6B5 refused");
        if (b.size() != 54 + 16) ctx.Fail("R5G6B5 size %zu", b.size());
        const uint32_t want[5] = {0xff0000, 0x00ff00, 0x0000ff, 0xffffff, 0x080408};
        for (uint32_t x = 0; x < 5; ++x)
            if (PixelAt(b, x, 0) != want[x]) ctx.Fail("R5G6B5 pixel %u %06x, want %06x", x, PixelAt(b, x, 0), want[x]);
    }
    // X1R5G5B5 and A2R10G10B10.
    {
        const uint16_t src[2] = {0x7c00, 0x83e0};
        std::vector<uint8_t> b;
        if (!frameshot::EncodeBmp(reinterpret_cast<const uint8_t *>(src), 4, 2, 1, PixelFormat::X1R5G5B5, b) || PixelAt(b, 0, 0) != 0xff0000 ||
            PixelAt(b, 1, 0) != 0x00ff00)
            ctx.Fail("X1R5G5B5");
        const uint32_t wide[1] = {(3u << 30) | (1023u << 20) | (512u << 10) | 4u};
        if (!frameshot::EncodeBmp(reinterpret_cast<const uint8_t *>(wide), 4, 1, 1, PixelFormat::A2R10G10B10, b) || PixelAt(b, 0, 0) != 0xff8001)
            ctx.Fail("A2R10G10B10 %06x", PixelAt(b, 0, 0));
    }
    // Refusals: unsupported format, empty image; the format table.
    {
        const uint32_t src[1] = {0};
        std::vector<uint8_t> b;
        if (frameshot::EncodeBmp(reinterpret_cast<const uint8_t *>(src), 4, 1, 1, PixelFormat::Unsupported, b) ||
            frameshot::EncodeBmp(reinterpret_cast<const uint8_t *>(src), 4, 0, 1, PixelFormat::X8R8G8B8, b) || !b.empty())
            ctx.Fail("refusals");
        if (frameshot::FromD3DFormat(22) != PixelFormat::X8R8G8B8 || frameshot::FromD3DFormat(23) != PixelFormat::R5G6B5 ||
            frameshot::FromD3DFormat(20) != PixelFormat::Unsupported)
            ctx.Fail("FromD3DFormat");
    }
    // Labels.
    if (frameshot::SafeLabel("hood-1_a.b") != "hood-1_a.b" || frameshot::SafeLabel("a b/c:\\d") != "a_b_c__d" || frameshot::SafeLabel("") != "frame")
        ctx.Fail("SafeLabel");
}
