// Differential tests for the block image's kernels (lane 261115c, scenegraph row LT3b3): the DXT3 / DXT5 colour decoders
// 0xbb34e0 / 0xbb3850, the mask kernels 0xbafd80 (ARGB32) and 0xbb0250 / 0xbb05d0 / 0xbb0950 (DXT1 / DXT3 / DXT5) and the
// DXT1 blend 0xbb1650 (src/sg/cCompositeBlocksKernels.cpp); lane 261115d's large blends 0xbb0cd0 / 0xbb2190 / 0xbb29b0
// (ARGB32 / DXT3 / DXT5 layers) and the masked blend's block reader 0xbb3b80. Each original at its RVA against ours.
//
// The world (tests/sg_diffuse_composited_fixture.h, shared with lane 261115b's tests): an image fake whose level data is a
// drawn buffer (ARGB rows with alpha 0 / 1 / 127 / 128 / 254 / 255 / any, pitches with pads, short of the blocks' width
// and negative; DXT blocks with equal endpoints, four- and three-colour order, indices all 3, all 0 or any) and a drawn
// block image (vectors with spare room, more blocks than counted, newer bits none / all / random / sparse / runs).
//
// Compared: the event log (each slot call with its level, in order), the block image (counts, each vector's size,
// capacity and contents) and the source buffer's hash (left untouched).
#include "difftest.h"
#include "sg_diffuse_composited_fixture.h"
#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "sg/cDiffuseCompositedTextureUpdateStrategy.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <utility>
#include <vector>

namespace blockkern_test {

using namespace diffcomp_test;
using lotimpdisp_test::Take;
using nTSSG::PixelBlock;
using LevelFn = void(__thiscall *)(Blocks *, cIImageData *, uint32_t);
using DecodeFn = void(__stdcall *)(PixelBlock *, const uint8_t *);

enum class Kernel { kMaskArgb32, kMaskDxt1, kMaskDxt3, kMaskDxt5, kBlendDxt1, kBlendArgb32, kBlendDxt3, kBlendDxt5 };

bool IsArgb(Kernel k) { return k == Kernel::kMaskArgb32 || k == Kernel::kBlendArgb32; }
bool IsLayerBlend(Kernel k) { return k == Kernel::kBlendArgb32 || k == Kernel::kBlendDxt3 || k == Kernel::kBlendDxt5; }

void Put16(uint8_t *p, uint32_t v) { p[0] = uint8_t(v), p[1] = uint8_t(v >> 8); }
void Put32(uint8_t *p, uint32_t v) { std::memcpy(p, &v, 4); }

uint8_t DrawAlpha(std::mt19937 &gen)
{
    static const uint8_t kAlphas[] = {0, 1, 127, 128, 254, 255};
    const unsigned k = gen() % 9;
    return k < 6 ? kAlphas[k] : uint8_t(gen());
}

// A DXT colour half (endpoints at +0 / +2, indices at +4): equal endpoints, either order, extremes; indices all 3
// (transparent in three-colour order), all 0 or any.
void DrawColours(std::mt19937 &gen, uint8_t *p)
{
    uint32_t c0 = gen() & 0xffff, c1 = gen() & 0xffff;
    switch (gen() % 7) {
    case 0: c1 = c0; break;
    case 1: if (c0 < c1) std::swap(c0, c1); break;
    case 2: if (c0 > c1) std::swap(c0, c1); break;
    case 3: c0 = 0xffff, c1 = 0; break;
    case 4: c0 = 0, c1 = gen() % 3 ? 0xffff : 0; break;
    default: break;
    }
    uint32_t indices = gen();
    switch (gen() % 6) {
    case 0: indices = 0xffffffffu; break;
    case 1: indices = 0; break;
    case 2: indices = gen() | gen(); break;
    default: break;
    }
    Put16(p, c0), Put16(p + 2, c1), Put32(p + 4, indices);
}

// A DXT3 alpha half (8 bytes): each word all 0, all 0xf nibbles or any.
void DrawAlphaHalf(std::mt19937 &gen, uint8_t *p)
{
    for (unsigned w = 0; w < 2; ++w) {
        const unsigned k = gen() % 4;
        Put32(p + 4 * w, k == 0 ? 0 : k == 1 ? 0xffffffffu : gen());
    }
}

// A DXT3 layer's alpha half for the blends: all 0xf (opaque), all 0 (transparent), one nibble off either, or as above.
void DrawBlendAlpha3(std::mt19937 &gen, uint8_t *p)
{
    const unsigned k = gen() % 6;
    if (k < 2) {
        const uint32_t fill = k == 0 ? 0xffffffffu : 0;
        Put32(p, fill), Put32(p + 4, fill);
        if (gen() % 3 == 0) p[gen() % 8] ^= uint8_t(gen() % 2 ? 0x0f : 0x10); // one nibble off
    } else {
        DrawAlphaHalf(gen, p);
    }
}

// A DXT5 layer's alpha half: the two alphas equal, in either order or at the extremes (0, 1, 254, 255); the 3-bit
// indices all one value (0, 1, 6 or 7: the endpoints, or 0 and 0x100 in the six-alpha form), from 0-3 or any.
void DrawBlendAlpha5(std::mt19937 &gen, uint8_t *p)
{
    static const uint8_t kEnds[] = {0, 1, 254, 255};
    uint32_t a0 = gen() & 0xff, a1 = gen() & 0xff;
    switch (gen() % 8) {
    case 0: a1 = a0; break;
    case 1: if (a0 < a1) std::swap(a0, a1); break;
    case 2: if (a0 > a1) std::swap(a0, a1); break;
    case 3: a0 = kEnds[gen() % 4]; break;
    case 4: a1 = kEnds[gen() % 4]; break;
    case 5: a0 = kEnds[gen() % 4], a1 = kEnds[gen() % 4]; break;
    default: break;
    }
    uint64_t indices = 0;
    const unsigned mode = gen() % 7;
    static const uint32_t kOne[] = {0, 1, 6, 7};
    for (unsigned i = 0; i < 16; ++i) {
        const uint32_t index = mode < 4 ? kOne[mode] : mode == 4 ? gen() % 4 : gen() % 8;
        indices |= uint64_t(index) << (3 * i);
    }
    if (mode < 4 && gen() % 4 == 0) indices ^= uint64_t(1 + gen() % 7) << (3 * (gen() % 16)); // one index off
    p[0] = uint8_t(a0), p[1] = uint8_t(a1);
    for (unsigned b = 0; b < 6; ++b) p[2 + b] = uint8_t(indices >> (8 * b));
}

// ---- the helpers (0xbb34e0, 0xbb3850): stdcall (out, block), ret 8 ----
void RunDecoder(difftest::Context &ctx, uint32_t rva, DecodeFn ours, uint32_t seeds)
{
    const auto original = ctx.Original<DecodeFn>(rva);
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 gen(seed * 2654435761u + rva);
        uint8_t block[16];
        DrawAlphaHalf(gen, block);
        DrawColours(gen, block + 8);
        PixelBlock fill[2];
        for (auto &b : fill)
            for (auto &px : b.pixels) px = gen();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            PixelBlock out[2] = {fill[0], fill[1]};
            uint8_t in[16];
            std::memcpy(in, block, sizeof in);
            ctx.Mark(side ? "ours" : "original");
            if (side) ours(&out[0], in);
            else original(&out[0], in);
            outcome[side].assign(out[0].pixels, out[0].pixels + 16);
            outcome[side].insert(outcome[side].end(), out[1].pixels, out[1].pixels + 16); // the guard block after it
            outcome[side].push_back(Fnv(in, sizeof in));
        }
        if (!Same(ctx, outcome[0], outcome[1], "decode", seed)) return;
    }
}

// ---- the kernels: thiscall (image, level), ret 8 ----
struct Draw {
    BlocksDraw blocks;
    ImageSpec spec;
    uint32_t level;
    std::vector<uint8_t> pattern;
};

Draw DrawWorld(std::mt19937 &gen, Kernel kernel)
{
    Draw d;
    BlocksDraw &bd = d.blocks;
    bd.wide = gen() % 12 ? 1 + gen() % 8 : 0;
    bd.high = gen() % 12 ? 1 + gen() % 8 : 0;
    const uint32_t area = bd.wide * bd.high;
    bd.count = area;
    if (!IsArgb(kernel) && gen() % 4 == 0) bd.count = gen() % (area + 1);
    const uint32_t n = (area > bd.count ? area : bd.count) + gen() % 3;
    bd.nBlocks = bd.nPixels = n;
    bd.nNewer = (n + 31) / 32 + gen() % 2;
    bd.spare = gen() % 3 ? 0 : 1 + gen() % 4;
    bd.decoded = gen() % 80;
    bd.newerMode = gen() % 5;
    bd.seed = gen();

    // The level asked for: one of four, now and then a junk value with the top bit set (the fake answers its last).
    d.level = gen() % 6 ? gen() % 4 : 0x80000000u | gen();
    const uint32_t at = Clamp(d.level);
    d.spec.levels = 4;
    d.spec.format = IsArgb(kernel) ? 1 : kernel == Kernel::kMaskDxt1 || kernel == Kernel::kBlendDxt1 ? 4 : 5;
    for (unsigned l = 0; l < 4; ++l) {
        d.spec.w[l] = int32_t(gen() % 64), d.spec.h[l] = int32_t(gen() % 64);
        d.spec.pitch[l] = int32_t(gen() % 512), d.spec.offset[l] = (gen() % 64) * 4;
    }
    d.pattern.resize(kBuf);
    for (auto &byte : d.pattern) byte = uint8_t(gen());
    if (IsArgb(kernel)) {
        // Width 4 * wide or up to 3 short of it, padded 0-3 pixels; one time in six bottom-up (negative pitch).
        const int32_t width = bd.wide ? int32_t(4 * bd.wide - gen() % 4) : int32_t(gen() % 4);
        const int32_t pitch = (width + int32_t(gen() % 4)) * 4;
        const uint32_t rows = 4 * bd.high;
        const bool up = gen() % 6 == 0 && rows > 1;
        d.spec.pitch[at] = up ? -pitch : pitch;
        d.spec.offset[at] = (up ? (rows - 1) * uint32_t(pitch) : 0) + (gen() % 8) * 4;
        d.spec.w[at] = width, d.spec.h[at] = int32_t(rows);
        // The alpha byte of every pixel the kernel can read; a layer's blocks now and then all 0xff or all 0 (one pixel
        // off at times).
        std::vector<uint8_t> blockMode(bd.wide * bd.high, 2);
        if (kernel == Kernel::kBlendArgb32)
            for (auto &m : blockMode) m = uint8_t(gen() % 6);
        for (uint32_t r = 0; r < rows; ++r) {
            const uint32_t row = d.spec.offset[at] + uint32_t(int32_t(r) * d.spec.pitch[at]);
            for (uint32_t c = 0; c < 4 * bd.wide; ++c) {
                const uint8_t m = blockMode[(r / 4) * bd.wide + c / 4];
                d.pattern[row + 4 * c + 3] = m == 0 ? 0xff : m == 1 ? 0 : DrawAlpha(gen);
                // Mode 5: black pixels of alpha 0 or 1 (the faintest layer the blend doesn't skip).
                if (m == 5) Put32(&d.pattern[row + 4 * c], (gen() % 2) << 24);
            }
        }
        if (kernel == Kernel::kBlendArgb32 && rows && bd.wide && gen() % 3 == 0) {
            const uint32_t r = gen() % rows, c = gen() % (4 * bd.wide);
            d.pattern[d.spec.offset[at] + uint32_t(int32_t(r) * d.spec.pitch[at]) + 4 * c + 3] = DrawAlpha(gen);
        }
    } else {
        const uint32_t stride = d.spec.format == 4 ? 8 : 16;
        d.spec.offset[at] = (gen() % 16) * 8;
        d.spec.pitch[at] = int32_t(bd.wide * stride);
        d.spec.w[at] = int32_t(4 * bd.wide), d.spec.h[at] = int32_t(4 * bd.high);
        for (uint32_t i = 0; i < bd.count; ++i) {
            uint8_t *const p = d.pattern.data() + d.spec.offset[at] + i * stride;
            if (stride == 8) {
                DrawColours(gen, p);
            } else {
                if (kernel == Kernel::kBlendDxt3) DrawBlendAlpha3(gen, p);
                else if (kernel == Kernel::kBlendDxt5) DrawBlendAlpha5(gen, p);
                else DrawAlphaHalf(gen, p);
                DrawColours(gen, p + 8);
            }
        }
    }
    d.spec.total = kBuf;
    return d;
}

bool Newer(const std::vector<uint32_t> &bits, uint32_t i) { return bits[i >> 5] >> (i & 31) & 1; }

void RunKernel(difftest::Context &ctx, Kernel kernel, uint32_t rva, void (Blocks::*ours)(cIImageData *, uint32_t),
               uint32_t seeds)
{
    const auto original = ctx.Original<LevelFn>(rva);
    alignas(8) static unsigned char store[sizeof(Blocks)];
    uint32_t paths[8] = {};
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 gen(seed * 2654435761u + rva);
        const Draw d = DrawWorld(gen, kernel);
        const uint32_t patternHash = Fnv(d.pattern.data(), kBuf);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            SetImage(fImage);
            gSpec[fImage] = d.spec;
            std::memcpy(gBuf[fImage], d.pattern.data(), kBuf);
            Blocks *const b = BuildBlocks(d.blocks, store);
            const std::vector<uint32_t> newerBefore = b->mNewer;
            const std::vector<PixelBlock> pixelsBefore = b->mPixels;
            const auto blocksBefore = b->mBlocks;
            const uint32_t decodedBefore = b->mDecodedCount;
            cIImageData *const image = Image(fImage);
            ctx.Mark(side ? "ours" : "original");
            if (side) (b->*ours)(image, d.level);
            else original(b, image, d.level);
            outcome[side] = Take(0);
            DumpBlocks(outcome[side], b);
            outcome[side].push_back(Fnv(gBuf[fImage], kBuf));
            if (side == 0) {
                if (Fnv(gBuf[fImage], kBuf) != patternHash) ctx.Fail("seed %u: the source image changed", seed);
                // What the drawn inputs reached (the original's run).
                const uint32_t limit = IsArgb(kernel) ? d.blocks.wide * d.blocks.high : d.blocks.count;
                paths[0] += b->mDecodedCount > decodedBefore;
                if (kernel == Kernel::kBlendDxt1) {
                    const uint8_t *const source = gBuf[fImage] + d.spec.offset[Clamp(d.level)];
                    for (uint32_t i = 0; i < limit; ++i) {
                        const uint32_t c0 = Word(source, 8 * i) & 0xffff, c1 = Word(source, 8 * i) >> 16;
                        const uint32_t indices = Word(source, 8 * i + 4);
                        const bool newer = Newer(newerBefore, i);
                        if (c0 > c1) paths[newer ? 1 : 2] += 1;
                        else if (indices == 0xffffffffu) paths[3] += 1;
                        else paths[newer ? 4 : 5] += 1;
                        paths[6] += c0 == c1 && indices != 0xffffffffu;
                    }
                    paths[7] += b->mDecodedCount < decodedBefore;
                } else if (IsLayerBlend(kernel)) {
                    const uint8_t *const source = gBuf[fImage] + d.spec.offset[Clamp(d.level)];
                    const int32_t pitch = d.spec.pitch[Clamp(d.level)];
                    for (uint32_t i = 0; i < limit; ++i) {
                        const bool before = Newer(newerBefore, i), after = Newer(b->mNewer, i);
                        const bool pixelsChanged =
                            std::memcmp(&pixelsBefore[i], &b->mPixels[i], sizeof(PixelBlock)) != 0;
                        const bool blockChanged = std::memcmp(&blocksBefore[i], &b->mBlocks[i], 8) != 0;
                        if (before && !after) paths[1] += 1;                      // opaque DXT over a newer block
                        else if (!before && !after && blockChanged) paths[2] += 1; // opaque DXT over a stale one
                        else if (!before && after) paths[3] += 1;                 // ARGB opaque, or partial, over stale
                        else if (before && pixelsChanged) paths[4] += 1;          // opaque ARGB or partial over newer
                        else if (!pixelsChanged && !blockChanged) paths[5] += 1;  // skipped
                        // The source's own classes: all opaque (6) and all transparent (7) for ARGB / DXT3; the DXT5
                        // eight-alpha (6) and six-alpha (7) forms.
                        uint32_t all = ~0u, any = 0;
                        for (unsigned k = 0; k < 16; ++k) {
                            uint32_t a;
                            if (kernel == Kernel::kBlendArgb32) {
                                const uint32_t x = i % d.blocks.wide, y = i / d.blocks.wide;
                                a = source[int32_t(4 * y + k / 4) * pitch + int32_t(16 * x + 4 * (k % 4) + 3)];
                            } else {
                                a = (Word(source, 16 * i + (k / 8) * 4) >> (4 * (k % 8)) & 0xf) * 0x11;
                            }
                            all &= a, any |= a;
                        }
                        if (kernel == Kernel::kBlendDxt5) {
                            paths[source[16 * i] > source[16 * i + 1] ? 6 : 7] += 1;
                        } else {
                            paths[6] += all == 0xff;
                            paths[7] += any == 0;
                        }
                    }
                } else {
                    for (uint32_t i = 0; i < limit; ++i) {
                        if (!Newer(newerBefore, i)) continue;
                        paths[1] += 1;
                        for (unsigned k = 0; k < 16; ++k) {
                            const uint32_t was = pixelsBefore[i].pixels[k], now = b->mPixels[i].pixels[k];
                            if (was == now) paths[2] += 1;
                            else if ((now >> 24) == 0) paths[3] += 1;
                            else paths[4] += 1;
                        }
                    }
                }
            }
            b->~Blocks();
        }
        if (!Same(ctx, outcome[0], outcome[1], "kernel", seed)) return;
    }
    // A DXT1 mask's alpha is 0 or 0xff (no partly scaled pixels); a DXT5 mask scales nothing (every pixel left as it
    // was), so it reaches only the first three.
    const unsigned checked = kernel == Kernel::kBlendDxt1   ? 8
                             : kernel == Kernel::kMaskDxt5 ? 3
                             : kernel == Kernel::kMaskDxt1 ? 4
                                                            : 5;
    if (IsLayerBlend(kernel) && kernel != Kernel::kBlendDxt1) {
        // An ARGB layer never replaces a DXT1 block (paths 1 and 2 are the DXT blends' opaque ones).
        const uint32_t floors = kernel == Kernel::kBlendArgb32 ? 0xf9u : 0xffu;
        for (unsigned k = 0; k < 8; ++k)
            if ((floors >> k & 1) && paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
        if (kernel == Kernel::kBlendArgb32 && (paths[1] || paths[2])) ctx.Fail("ARGB paths 1/2 hit %u/%u", paths[1], paths[2]);
    } else {
        for (unsigned k = 0; k < checked; ++k)
            if (paths[k] < 10) ctx.Fail("path %u hit %u times", k, paths[k]);
    }
}

// ---- 0xbb3b80: thiscall (image, level, x, y, out), ret 20 ----
using ReadBlockFn = void(__thiscall *)(Blocks *, cIImageData *, uint32_t, uint32_t, uint32_t, PixelBlock *);

void RunReadBlock(difftest::Context &ctx, uint32_t seeds)
{
    const auto original = ctx.Original<ReadBlockFn>(0xbb3b80);
    alignas(8) static unsigned char store[sizeof(Blocks)];
    static const int32_t kFormats[] = {1, 2, 4, 5, 8, 0, 3, 6, 7, 9};
    uint32_t reached[10] = {}, upward = 0;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xbb3b80u);
        const unsigned pick = gen() % 12;
        const unsigned which = pick < 10 ? pick : gen() % 5;
        Draw d;
        BlocksDraw &bd = d.blocks;
        bd.wide = 1 + gen() % 8, bd.high = 1 + gen() % 8;
        bd.count = bd.wide * bd.high;
        bd.nBlocks = bd.nPixels = bd.count + gen() % 3;
        bd.nNewer = (bd.nBlocks + 31) / 32;
        bd.spare = gen() % 3 ? 0 : 1 + gen() % 4;
        bd.decoded = gen() % 80;
        bd.newerMode = gen() % 5;
        bd.seed = gen();
        d.level = gen() % 6 ? gen() % 4 : 0x80000000u | gen();
        const uint32_t at = Clamp(d.level);
        d.spec.levels = 4;
        d.spec.format = kFormats[which];
        for (unsigned l = 0; l < 4; ++l) {
            d.spec.w[l] = int32_t(gen() % 64), d.spec.h[l] = int32_t(gen() % 64);
            d.spec.pitch[l] = int32_t(gen() % 512), d.spec.offset[l] = (gen() % 64) * 4;
        }
        // Rows of 4 * wide pixels (4 or 3 bytes each) padded 0-15 bytes, one time in four bottom-up; DXT levels packed.
        const int32_t bpp = d.spec.format == 2 ? 3 : 4;
        const int32_t pitch = int32_t(4 * bd.wide) * bpp + int32_t(gen() % 16);
        const uint32_t rows = 4 * bd.high;
        const bool up = gen() % 4 == 0;
        if (IsDxt(d.spec.format)) {
            d.spec.offset[at] = (gen() % 16) * 8;
            d.spec.pitch[at] = int32_t(bd.wide) * BlockBytes(d.spec.format);
        } else {
            d.spec.pitch[at] = up ? -pitch : pitch;
            d.spec.offset[at] = (up ? (rows - 1) * uint32_t(pitch) : 0) + (gen() % 8) * 4;
        }
        d.spec.w[at] = int32_t(4 * bd.wide), d.spec.h[at] = int32_t(rows);
        d.spec.total = kBuf;
        d.pattern.resize(kBuf);
        for (auto &byte : d.pattern) byte = uint8_t(gen());
        if (IsDxt(d.spec.format)) {
            for (uint32_t i = 0; i < bd.count; ++i) {
                uint8_t *const p = d.pattern.data() + d.spec.offset[at] + i * uint32_t(BlockBytes(d.spec.format));
                if (d.spec.format == 4) {
                    DrawColours(gen, p);
                } else {
                    DrawAlphaHalf(gen, p);
                    DrawColours(gen, p + 8);
                }
            }
        }
        const uint32_t x = gen() % bd.wide, y = gen() % bd.high;
        PixelBlock fill[2];
        for (auto &b : fill)
            for (auto &px : b.pixels) px = gen();
        const uint32_t patternHash = Fnv(d.pattern.data(), kBuf);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            SetImage(fImage);
            gSpec[fImage] = d.spec;
            std::memcpy(gBuf[fImage], d.pattern.data(), kBuf);
            Blocks *const b = BuildBlocks(d.blocks, store);
            PixelBlock out[2] = {fill[0], fill[1]};
            cIImageData *const image = Image(fImage);
            ctx.Mark(side ? "ours" : "original");
            if (side) b->ReadImageBlock(image, d.level, x, y, &out[0]);
            else original(b, image, d.level, x, y, &out[0]);
            outcome[side] = Take(0);
            DumpBlocks(outcome[side], b);
            outcome[side].insert(outcome[side].end(), out[0].pixels, out[0].pixels + 16);
            outcome[side].insert(outcome[side].end(), out[1].pixels, out[1].pixels + 16); // the guard block after it
            outcome[side].push_back(Fnv(gBuf[fImage], kBuf));
            if (side == 0) {
                if (Fnv(gBuf[fImage], kBuf) != patternHash) ctx.Fail("seed %u: the source image changed", seed);
                reached[which] += std::memcmp(&out[0], &fill[0], sizeof(PixelBlock)) != 0 || which >= 5;
                upward += up && !IsDxt(d.spec.format) && which < 2;
            }
            b->~Blocks();
        }
        if (!Same(ctx, outcome[0], outcome[1], "read", seed)) return;
    }
    // Each handled format wrote the block; each other format drawn (nothing written) and bottom-up rows.
    for (unsigned k = 0; k < 10; ++k)
        if (reached[k] < 40) ctx.Fail("format %d reached %u times", kFormats[k], reached[k]);
    if (upward < 40) ctx.Fail("bottom-up rows %u times", upward);
}

} // namespace blockkern_test

using namespace blockkern_test;

// SG_CompositeBlocks_DecodeDxt3Block (0xbb34e0, stdcall (out, block) ret 8): a drawn DXT3 block (alpha nibbles 0, 0xf or
// any; colour half as in DrawColours) over a drawn output and the block after it.
DIFF_TEST(SG_CompositeBlocks_DecodeDxt3Block, 0xbb34e0) { RunDecoder(ctx, 0xbb34e0, &Blocks::DecodeDxt3Block, 20000); }
// SG_CompositeBlocks_DecodeDxt5Colours (0xbb3850, stdcall (out, block) ret 8): the DXT5 block's colour half.
DIFF_TEST(SG_CompositeBlocks_DecodeDxt5Colours, 0xbb3850) { RunDecoder(ctx, 0xbb3850, &Blocks::DecodeDxt5Colours, 20000); }
// The mask kernels (thiscall (image, level), ret 8): an ARGB32 level whose rows are the block rows' (pitch short of the
// blocks' width, padded, or negative), or count DXT1 / DXT3 / DXT5 blocks.
DIFF_TEST(SG_CompositeBlocks_MaskArgb32, 0xbafd80) { RunKernel(ctx, Kernel::kMaskArgb32, 0xbafd80, &Blocks::MaskArgb32, 3000); }
DIFF_TEST(SG_CompositeBlocks_MaskDxt1, 0xbb0250) { RunKernel(ctx, Kernel::kMaskDxt1, 0xbb0250, &Blocks::MaskDxt1, 3000); }
DIFF_TEST(SG_CompositeBlocks_MaskDxt3, 0xbb05d0) { RunKernel(ctx, Kernel::kMaskDxt3, 0xbb05d0, &Blocks::MaskDxt3, 3000); }
DIFF_TEST(SG_CompositeBlocks_MaskDxt5, 0xbb0950) { RunKernel(ctx, Kernel::kMaskDxt5, 0xbb0950, &Blocks::MaskDxt5, 3000); }
// SG_CompositeBlocks_BlendDxt1 (0xbb1650, thiscall (image, level), ret 8): count DXT1 layer blocks (opaque over newer and
// stale blocks, all transparent, three-colour) over the block image.
DIFF_TEST(SG_CompositeBlocks_BlendDxt1, 0xbb1650) { RunKernel(ctx, Kernel::kBlendDxt1, 0xbb1650, &Blocks::BlendDxt1, 3000); }
// The large blends (thiscall (image, level), ret 8): an ARGB32 layer (opaque, transparent or partial blocks, rows as in
// the ARGB mask), or count DXT3 / DXT5 layer blocks (opaque, transparent, partial; DXT5 in both alpha forms), over newer
// and stale blocks.
DIFF_TEST(SG_CompositeBlocks_BlendArgb32, 0xbb0cd0) { RunKernel(ctx, Kernel::kBlendArgb32, 0xbb0cd0, &Blocks::BlendArgb32, 3000); }
DIFF_TEST(SG_CompositeBlocks_BlendDxt3, 0xbb2190) { RunKernel(ctx, Kernel::kBlendDxt3, 0xbb2190, &Blocks::BlendDxt3, 3000); }
DIFF_TEST(SG_CompositeBlocks_BlendDxt5, 0xbb29b0) { RunKernel(ctx, Kernel::kBlendDxt5, 0xbb29b0, &Blocks::BlendDxt5, 3000); }
// SG_CompositeBlocks_ReadImageBlock (0xbb3b80, thiscall (image, level, x, y, out), ret 20): block (x, y) of a drawn level
// in each format the image knows (ARGB32 / RGB24 rows padded, top-down or bottom-up; DXT1 / DXT3 / DXT5 packed) and in
// formats it doesn't (out left as drawn), into a drawn output and the block after it.
DIFF_TEST(SG_CompositeBlocks_ReadImageBlock, 0xbb3b80) { RunReadBlock(ctx, 4000); }
