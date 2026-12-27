// Differential tests for gzpixel::PixelFormatConverter (0x9cea90) and gzpixel::CountTrailingZeros (0x9cf2f0).
// Compares all 4x256 lookup table entries, the source/destination byte-width words at +0x1000/+0x1004, and surrounding
// guard words across standard 16/24/32-bit RGB/RGBA/alpha-less/zero-mask formats and random bitmasks.
#include "difftest.h"
#include "gz/PixelFormatConverter.h"
#include "gz/cIGZBuffer.h"

#include <cstring>
#include <iterator>
#include <random>
#include <vector>

namespace {

struct GuardedConverter {
    uint32_t guardBefore[4];
    gzpixel::PixelFormatConverter conv;
    uint32_t guardAfter[4];
};

constexpr gzpixel::PixelFormatDesc kStandardFormats[] = {
    {32, {0xff000000u, 0x00ff0000u, 0x0000ff00u, 0x000000ffu}}, // ARGB8888
    {32, {0x00000000u, 0x00ff0000u, 0x0000ff00u, 0x000000ffu}}, // XRGB8888 (no alpha)
    {32, {0xff000000u, 0x000000ffu, 0x0000ff00u, 0x00ff0000u}}, // ABGR8888
    {32, {0x000000ffu, 0xff000000u, 0x00ff0000u, 0x0000ff00u}}, // RGBA8888
    {24, {0x00000000u, 0x00ff0000u, 0x0000ff00u, 0x000000ffu}}, // RGB888
    {24, {0x00000000u, 0x000000ffu, 0x0000ff00u, 0x00ff0000u}}, // BGR888
    {16, {0x00000000u, 0x0000f800u, 0x000007e0u, 0x0000001fu}}, // RGB565
    {16, {0x00008000u, 0x00007c00u, 0x000003e0u, 0x0000001fu}}, // ARGB1555
    {16, {0x00000000u, 0x00007c00u, 0x000003e0u, 0x0000001fu}}, // XRGB1555
    {16, {0x0000f000u, 0x00000f00u, 0x000000f0u, 0x0000000fu}}, // ARGB4444
    {8, {0x000000ffu, 0x00000000u, 0x00000000u, 0x00000000u}},  // A8
    {0, {0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u}},  // all-zero masks
    {32, {0xffffffffu, 0x00000000u, 0x00000000u, 0x00000000u}}, // full 32-bit mask
    {15, {0x80000000u, 0x00000001u, 0x00000000u, 0x00010000u}}, // 1-bit & high-bit masks, odd bits
};

uint32_t RandomMask(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return 0u;
    case 1: return 1u << (rng() % 32);
    case 2: {
        const unsigned width = 1 + rng() % 10;
        const unsigned shift = rng() % (33 - width);
        return ((1u << width) - 1u) << shift;
    }
    case 3: return 0xffffffffu;
    case 4: return 0x80000000u | (rng() & 0xffu);
    default: return rng();
    }
}

void CheckPair(difftest::Context &ctx,
               void(__thiscall *orig)(void *, const gzpixel::PixelFormatDesc *, const gzpixel::PixelFormatDesc *),
               const gzpixel::PixelFormatDesc &dst, const gzpixel::PixelFormatDesc &src, const char *label)
{
    GuardedConverter a, b;
    std::memset(&a, 0x5a, sizeof(a));
    std::memset(&b, 0x5a, sizeof(b));
    orig(&a.conv, &dst, &src);
    b.conv.Build(&dst, &src);
    ++ctx.cases;
    if (std::memcmp(&a, &b, sizeof(GuardedConverter)) != 0) {
        for (int lane = 0; lane < 4; ++lane) {
            for (int e = 0; e < 256; ++e) {
                if (a.conv.mTables[lane][e] != b.conv.mTables[lane][e]) {
                    ctx.Fail("%s: table[%d][%d] orig=%08x ours=%08x", label, lane, e, a.conv.mTables[lane][e],
                             b.conv.mTables[lane][e]);
                    return;
                }
            }
        }
        ctx.Fail("%s: widths/guards differ (src %u/%u, dst %u/%u)", label, a.conv.mSrcBytesPerPixel,
                 b.conv.mSrcBytesPerPixel, a.conv.mDstBytesPerPixel, b.conv.mDstBytesPerPixel);
    }
}

} // namespace

DIFF_TEST(PixelFormatConverter_CountTrailingZeros, 0x9cf2f0)
{
    auto orig = ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0x9cf2f0);
    auto check = [&](uint32_t mask) {
        const uint32_t want = orig(mask);
        const uint32_t got = gzpixel::CountTrailingZeros(mask);
        ++ctx.cases;
        if (want != got) ctx.Fail("CountTrailingZeros(0x%08x): orig=%u ours=%u", mask, want, got);
    };
    check(0u);
    check(0xffffffffu);
    for (unsigned bit = 0; bit < 32; ++bit) {
        check(1u << bit);
        check(0xffffffffu << bit);
    }
    std::mt19937 rng(0x9cf2f0);
    for (int i = 0; i < 512; ++i) check(rng());
}

DIFF_TEST(PixelFormatConverter_Build, 0x9cea90)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, const gzpixel::PixelFormatDesc *, const gzpixel::PixelFormatDesc *)>(0x9cea90);
    for (const auto &dst : kStandardFormats) {
        for (const auto &src : kStandardFormats) {
            CheckPair(ctx, orig, dst, src, "standard");
        }
    }
    std::mt19937 rng(0x9cea90);
    constexpr uint32_t kBits[] = {0, 7, 8, 15, 16, 24, 31, 32, 0xffffffffu};
    for (int i = 0; i < 200; ++i) {
        gzpixel::PixelFormatDesc dst, src;
        dst.bits = kBits[rng() % std::size(kBits)];
        src.bits = kBits[rng() % std::size(kBits)];
        for (int c = 0; c < 4; ++c) {
            dst.masks[c] = RandomMask(rng);
            src.masks[c] = RandomMask(rng);
        }
        CheckPair(ctx, orig, dst, src, "random");
    }
}

DIFF_TEST(PixelFormatDesc_Assign, 0x9cd6a0)
{
    auto orig = ctx.Original<void *(__thiscall *)(void *, const cGZColorType *)>(0x9cd6a0);
    for (uint32_t format = 0; format < 14; ++format) {
        for (uint32_t bits : {0u, 16u, 32u}) {
            const cGZColorType type(format, bits);
            gzpixel::PixelFormatDesc a, b;
            std::memset(&a, 0x5a, sizeof(a));
            std::memset(&b, 0x5a, sizeof(b));
            void *const ra = orig(&a, &type);
            const void *const rb = b.Assign(&type);
            ++ctx.cases;
            if (ra != &a || rb != &b) ctx.Fail("format %u: return value is not the record", format);
            if (std::memcmp(&a, &b, sizeof(a)) != 0)
                ctx.Fail("format %u: orig bits=%u masks %08x/%08x/%08x/%08x, ours bits=%u masks %08x/%08x/%08x/%08x", format,
                         a.bits, a.masks[0], a.masks[1], a.masks[2], a.masks[3], b.bits, b.masks[0], b.masks[1], b.masks[2],
                         b.masks[3]);
        }
    }
}

DIFF_TEST(PixelFormatConverter_Convert, 0x9cd890)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, void *, int32_t, const void *, int32_t, uint32_t, uint32_t)>(0x9cd890);
    std::mt19937 rng(0x9cd890);
    constexpr uint32_t kWidths[] = {0, 1, 2, 3, 4, 5, 8};
    for (int seed = 0; seed < 3000; ++seed) {
        gzpixel::PixelFormatConverter conv;
        for (auto &lane : conv.mTables)
            for (auto &entry : lane) entry = rng();
        conv.mSrcBytesPerPixel = rng() % 7;
        conv.mDstBytesPerPixel = rng() % 7;
        if (seed % 4 != 0) { // mostly the supported widths 2..4
            conv.mSrcBytesPerPixel = 2 + rng() % 3;
            conv.mDstBytesPerPixel = 2 + rng() % 3;
        }
        const uint32_t width = kWidths[rng() % std::size(kWidths)];
        const uint32_t rows = rng() % 5;
        const bool flip = (rng() & 1) != 0;
        const int32_t srcRow = static_cast<int32_t>(width * conv.mSrcBytesPerPixel + rng() % 4);
        const int32_t dstRow = static_cast<int32_t>(width * conv.mDstBytesPerPixel + rng() % 4);
        const size_t srcSize = static_cast<size_t>(srcRow) * (rows + 1) + 8;
        const size_t dstSize = static_cast<size_t>(dstRow) * (rows + 1) + 16;
        std::vector<uint8_t> src(srcSize), outA(dstSize, 0xa5), outB(dstSize, 0xa5);
        for (auto &v : src) v = static_cast<uint8_t>(rng());
        const uint8_t *from = src.data() + 4;
        int32_t step = srcRow;
        if (flip && rows != 0) {
            from += static_cast<ptrdiff_t>(srcRow) * (rows - 1);
            step = -srcRow;
        }
        orig(&conv, outA.data() + 8, dstRow, from, step, width, rows);
        conv.Convert(outB.data() + 8, dstRow, from, step, width, rows);
        ++ctx.cases;
        if (outA != outB)
            ctx.Fail("seed %d (src %u dst %u width %u rows %u step %d): output differs", seed, conv.mSrcBytesPerPixel,
                     conv.mDstBytesPerPixel, width, rows, step);
    }
}
