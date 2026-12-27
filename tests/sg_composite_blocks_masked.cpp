// Differential tests for the block image's masked blends (lane 261115e, scenegraph row LT3b3): BlendDxt1Masked 0xbb17f0
// and BlendLayerMasked 0xbaec80 (src/sg/cCompositeBlocksMasked.cpp). Each original at its RVA against ours.
//
// The world is tests/sg_diffuse_composited_fixture.h's (shared with lanes 261115b-d): the layer is image fake fImage, the
// mask fImage + 1, each a drawn buffer; the block image is drawn (vectors with spare room, more blocks than counted,
// newer bits none / all / random / sparse / runs).
//
// Compared: the event log (each slot call with its level, in order, and the stand-in's call), the block image (counts,
// each vector's size, capacity and contents) and both buffers' hashes (left untouched).
#include "code_patch.h"
#include "difftest.h"
#include "sg_diffuse_composited_fixture.h"
#include "sg_lot_imposter_display_fakes.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "sg/cDiffuseCompositedTextureUpdateStrategy.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <utility>
#include <vector>

namespace blockmask_test {

using namespace diffcomp_test;
using lotimpdisp_test::Take;
using nTSSG::PixelBlock;
using Dxt1MaskedFn = void(__thiscall *)(Blocks *, cIImageData *, uint32_t, cIImageData *, uint32_t);
// The alpha byte passed as a whole word, so junk above it reaches both sides.
using LayerMaskedFn = void(__thiscall *)(Blocks *, cIImageData *, uint32_t, cIImageData *, uint32_t, uint32_t);

constexpr unsigned fMask = fImage + 1;

void Put16(uint8_t *p, uint32_t v) { p[0] = uint8_t(v), p[1] = uint8_t(v >> 8); }
void Put32(uint8_t *p, uint32_t v) { std::memcpy(p, &v, 4); }

uint32_t DrawAlpha(std::mt19937 &gen)
{
    static const uint32_t kAlphas[] = {0, 1, 127, 128, 254, 255};
    const unsigned k = gen() % 10;
    const uint32_t alpha = k < 6 ? kAlphas[k] : k == 6 ? 255 : gen() & 0xff;
    // Junk above the byte now and then (the caller passes a byte).
    return gen() % 4 == 0 ? alpha | (gen() & 0xffffff00u) : alpha;
}

// A DXT colour block (endpoints at +0 / +2, indices at +4): equal endpoints, either order, extremes; indices all 3, all 0
// or any.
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

// A DXT1 mask block aimed at the classifications: black (endpoints 0 / 1 with either, or 0 / 1 and indices 0, or
// colour1 0 / 1 and indices all 3), white (colour0 0xffff and indices 0, colour1 0xffff and indices all 3, both 0xffff),
// a near miss of each (2 for 1, 0xfffe for 0xffff, one index off) and drawn blocks.
void DrawMask(std::mt19937 &gen, uint8_t *p)
{
    uint32_t m0 = gen() & 0xffff, m1 = gen() & 0xffff, indices = gen();
    const unsigned kind = gen() % 12;
    switch (kind) {
    case 0: m0 = gen() % 2, m1 = gen() % 2; break;
    case 1: m0 = gen() % 2, indices = 0; break;
    case 2: m1 = gen() % 2, indices = 0xffffffffu; break;
    case 3: m0 = 0xffff, indices = 0; break;
    case 4: m1 = 0xffff, indices = 0xffffffffu; break;
    case 5: m0 = 0xffff, m1 = 0xffff; break;
    case 6: m0 = gen() % 3, m1 = gen() % 3, indices = gen() % 2 ? 0 : 0xffffffffu; break;
    case 7: m0 = 0xffff - gen() % 2, m1 = 0xffff - gen() % 2, indices = gen() % 2 ? 0 : 0xffffffffu; break;
    default: DrawColours(gen, p); return;
    }
    if (kind < 8 && gen() % 5 == 0) indices ^= 1u << (gen() % 32); // one index off
    Put16(p, m0), Put16(p + 2, m1), Put32(p + 4, indices);
}

void DrawBlocks(std::mt19937 &gen, BlocksDraw &bd, bool walk)
{
    bd.wide = gen() % 12 ? 1 + gen() % 8 : 0;
    bd.high = gen() % 12 ? 1 + gen() % 8 : 0;
    const uint32_t area = bd.wide * bd.high;
    // BlendDxt1Masked runs over the count; the walk over wide * high (the count drawn to differ now and then).
    bd.count = gen() % 4 == 0 ? gen() % (area + 1) : area;
    if (walk && gen() % 6 == 0) bd.count = area + gen() % 4;
    const uint32_t n = (area > bd.count ? area : bd.count) + gen() % 3;
    bd.nBlocks = bd.nPixels = n;
    bd.nNewer = (n + 31) / 32 + gen() % 2;
    bd.spare = gen() % 3 ? 0 : 1 + gen() % 4;
    bd.decoded = gen() % 80;
    bd.newerMode = gen() % 5;
    bd.seed = gen();
}

uint32_t DrawLevel(std::mt19937 &gen) { return gen() % 6 ? gen() % 4 : 0x80000000u | gen(); }

// An image of `format` whose level `at` holds the block image's wide x high blocks: DXT levels packed, ARGB32 / RGB24
// rows of 4 * wide pixels padded 0-15 bytes, one time in four bottom-up, a pixel in four now and then zero.
void DrawImage(std::mt19937 &gen, ImageSpec &spec, std::vector<uint8_t> &pattern, int32_t format, uint32_t at,
               uint32_t wide, uint32_t high, bool dxt1Mask)
{
    spec.levels = 4;
    spec.format = format;
    spec.total = kBuf;
    for (unsigned l = 0; l < 4; ++l) {
        spec.w[l] = int32_t(gen() % 64), spec.h[l] = int32_t(gen() % 64);
        spec.pitch[l] = int32_t(gen() % 512), spec.offset[l] = (gen() % 64) * 4;
    }
    pattern.resize(kBuf);
    for (auto &byte : pattern) byte = uint8_t(gen());
    // The level's size: (w + 3) >> 2 == wide (up to three short of 4 * wide; 0 to -3 when wide is 0).
    spec.w[at] = wide ? int32_t(4 * wide - gen() % 4) : -int32_t(gen() % 4);
    spec.h[at] = high ? int32_t(4 * high - gen() % 4) : -int32_t(gen() % 4);
    if (IsDxt(format)) {
        spec.offset[at] = (gen() % 16) * 8;
        spec.pitch[at] = int32_t(wide) * BlockBytes(format);
        for (uint32_t i = 0; i < wide * high; ++i) {
            uint8_t *const p = pattern.data() + spec.offset[at] + i * uint32_t(BlockBytes(format));
            if (format == 4) {
                if (dxt1Mask) DrawMask(gen, p);
                else DrawColours(gen, p);
            } else {
                for (unsigned w = 0; w < 2; ++w) {
                    const unsigned k = gen() % 4;
                    Put32(p + 4 * w, k == 0 ? 0 : k == 1 ? 0xffffffffu : gen());
                }
                DrawColours(gen, p + 8);
            }
        }
    } else {
        const int32_t bpp = format == 2 ? 3 : 4;
        const int32_t pitch = int32_t(4 * wide) * bpp + int32_t(gen() % 16);
        const uint32_t rows = 4 * high;
        const bool up = gen() % 4 == 0 && rows > 1;
        spec.pitch[at] = up ? -pitch : pitch;
        spec.offset[at] = (up ? (rows - 1) * uint32_t(pitch) : 0) + (gen() % 8) * 4;
        if (gen() % 2) {
            for (uint32_t r = 0; r < rows; ++r) {
                const uint32_t row = spec.offset[at] + uint32_t(int32_t(r) * spec.pitch[at]);
                for (uint32_t c = 0; c < 4 * wide; ++c)
                    if (gen() % 4 == 0) std::memset(&pattern[row + uint32_t(bpp) * c], 0, size_t(bpp));
            }
        }
    }
}

// ---- 0xbb17f0: thiscall (layer, level, mask, maskLevel), ret 16 ----
void RunDxt1Masked(difftest::Context &ctx, uint32_t seeds)
{
    const auto original = ctx.Original<Dxt1MaskedFn>(0xbb17f0);
    alignas(8) static unsigned char store[sizeof(Blocks)];
    // Mask blocks reached: black, each white form alone, blended; within white, the layer's opaque / transparent /
    // three-colour blocks; blended pixels skipped (layer zero), at weight 0, at 0x100, between.
    uint32_t paths[12] = {};
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xbb17f0u);
        BlocksDraw bd;
        DrawBlocks(gen, bd, false);
        const uint32_t level = DrawLevel(gen), maskLevel = DrawLevel(gen);
        ImageSpec layerSpec, maskSpec;
        std::vector<uint8_t> layerPattern, maskPattern;
        // Packed over the count (which may be short of wide * high, never past it for these blocks).
        DrawImage(gen, layerSpec, layerPattern, 4, Clamp(level), bd.wide, bd.high, false);
        DrawImage(gen, maskSpec, maskPattern, 4, Clamp(maskLevel), bd.wide, bd.high, true);
        const uint32_t layerHash = Fnv(layerPattern.data(), kBuf), maskHash = Fnv(maskPattern.data(), kBuf);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            SetImage(fImage), SetImage(fMask);
            gSpec[fImage] = layerSpec, gSpec[fMask] = maskSpec;
            std::memcpy(gBuf[fImage], layerPattern.data(), kBuf);
            std::memcpy(gBuf[fMask], maskPattern.data(), kBuf);
            Blocks *const b = BuildBlocks(bd, store);
            ctx.Mark(side ? "ours" : "original");
            if (side) b->BlendDxt1Masked(Image(fImage), level, Image(fMask), maskLevel);
            else original(b, Image(fImage), level, Image(fMask), maskLevel);
            outcome[side] = Take(0);
            DumpBlocks(outcome[side], b);
            outcome[side].push_back(Fnv(gBuf[fImage], kBuf));
            outcome[side].push_back(Fnv(gBuf[fMask], kBuf));
            if (side == 0) {
                if (Fnv(gBuf[fImage], kBuf) != layerHash || Fnv(gBuf[fMask], kBuf) != maskHash)
                    ctx.Fail("seed %u: a source image changed", seed);
                const uint8_t *const layer = gBuf[fImage] + layerSpec.offset[Clamp(level)];
                const uint8_t *const mask = gBuf[fMask] + maskSpec.offset[Clamp(maskLevel)];
                for (uint32_t i = 0; i < bd.count; ++i) {
                    const uint32_t m0 = Word(mask, 8 * i) & 0xffff, m1 = Word(mask, 8 * i) >> 16;
                    const uint32_t mi = Word(mask, 8 * i + 4);
                    const bool black = m0 <= 1 ? (m1 <= 1 || mi == 0) : (m1 <= 1 && mi == ~0u);
                    const bool w1 = m0 == 0xffff && mi == 0, w2 = m1 == 0xffff && mi == ~0u;
                    const bool w3 = m0 == 0xffff && m1 == 0xffff;
                    if (black) {
                        paths[0] += 1;
                    } else if (w1 || w2 || w3) {
                        paths[1] += w1 && !w2 && !w3, paths[2] += w2 && !w1 && !w3, paths[3] += w3 && !w1 && !w2;
                        const uint32_t c0 = Word(layer, 8 * i) & 0xffff, c1 = Word(layer, 8 * i) >> 16;
                        paths[c0 > c1 ? 5 : Word(layer, 8 * i + 4) == ~0u ? 6 : 7] += 1;
                    } else {
                        paths[4] += 1;
                        PixelBlock layerPixels, maskPixels;
                        Blocks::DecodeBlock(&layerPixels, reinterpret_cast<const nTSSG::Dxt1Block *>(layer + 8 * i));
                        Blocks::DecodeBlock(&maskPixels, reinterpret_cast<const nTSSG::Dxt1Block *>(mask + 8 * i));
                        for (unsigned k = 0; k < 16; ++k) {
                            const uint32_t g = (maskPixels.pixels[k] >> 8) & 0xff;
                            if (layerPixels.pixels[k] == 0) paths[8] += 1;
                            else paths[g == 0 ? 9 : g == 0xff ? 10 : 11] += 1;
                        }
                    }
                }
            }
            b->~Blocks();
        }
        if (!Same(ctx, outcome[0], outcome[1], "dxt1 masked", seed)) return;
    }
    for (unsigned k = 0; k < 12; ++k)
        if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
}

// ---- 0xbaec80: thiscall (layer, level, mask, maskLevel, alpha), ret 20; 0xbb17f0 stood in on both sides ----
uint32_t gStands;
void __fastcall Dxt1MaskedStand(Blocks *self, void *, cIImageData *layer, uint32_t level, cIImageData *mask,
                                uint32_t maskLevel)
{
    ++gStands;
    Ev(0xbb17f0u), Ev(P(self)), Ev(P(layer)), Ev(level), Ev(P(mask)), Ev(maskLevel);
    self->mDecodedCount ^= 0x5a5a0000u ^ level ^ (maskLevel << 8);
}

void RunLayerMasked(difftest::Context &ctx, uint32_t seeds)
{
    const auto original = ctx.Original<LayerMaskedFn>(0xbaec80);
    const auto ours = reinterpret_cast<LayerMaskedFn>(shape::CodeOf(&Blocks::BlendLayerMasked));
    shape::StandIn stand{0xbb17f0u, &Blocks::BlendDxt1Masked, &Dxt1MaskedStand};
    alignas(8) static unsigned char store[sizeof(Blocks)];
    static const int32_t kFormats[] = {1, 2, 4, 5, 8};
    // Each check failing first (layer width, height, mask width, height), the stand-in, the walk; blocks changed or not;
    // walks at alpha 0xff and below; per format pair, walks.
    uint32_t paths[10] = {}, pairs[25] = {};
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xbaec80u);
        BlocksDraw bd;
        DrawBlocks(gen, bd, true);
        const uint32_t level = DrawLevel(gen), maskLevel = DrawLevel(gen);
        const uint32_t alpha = DrawAlpha(gen);
        unsigned layerPick = gen() % 5, maskPick = gen() % 5;
        if (gen() % 5 == 0) layerPick = maskPick = 2; // both DXT1
        ImageSpec layerSpec, maskSpec;
        std::vector<uint8_t> layerPattern, maskPattern;
        DrawImage(gen, layerSpec, layerPattern, kFormats[layerPick], Clamp(level), bd.wide, bd.high, false);
        DrawImage(gen, maskSpec, maskPattern, kFormats[maskPick], Clamp(maskLevel), bd.wide, bd.high, gen() % 2);
        // One check in three broken: a size off by a multiple of four, or any.
        if (gen() % 3 == 0) {
            const unsigned which = gen() % 4;
            ImageSpec &spec = which < 2 ? layerSpec : maskSpec;
            int32_t &size = (which % 2 ? spec.h : spec.w)[Clamp(which < 2 ? level : maskLevel)];
            const unsigned how = gen() % 3;
            size = how == 0 ? size + 4 * int32_t(1 + gen() % 3) : how == 1 ? size - 4 * int32_t(1 + gen() % 3) : int32_t(gen());
        }
        const uint32_t layerHash = Fnv(layerPattern.data(), kBuf), maskHash = Fnv(maskPattern.data(), kBuf);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            gStands = 0;
            SetImage(fImage), SetImage(fMask);
            gSpec[fImage] = layerSpec, gSpec[fMask] = maskSpec;
            std::memcpy(gBuf[fImage], layerPattern.data(), kBuf);
            std::memcpy(gBuf[fMask], maskPattern.data(), kBuf);
            Blocks *const b = BuildBlocks(bd, store);
            const std::vector<PixelBlock> pixelsBefore = b->mPixels;
            ctx.Mark(side ? "ours" : "original");
            if (side) ours(b, Image(fImage), level, Image(fMask), maskLevel, alpha);
            else original(b, Image(fImage), level, Image(fMask), maskLevel, alpha);
            outcome[side] = Take(0);
            DumpBlocks(outcome[side], b);
            outcome[side].push_back(Fnv(gBuf[fImage], kBuf));
            outcome[side].push_back(Fnv(gBuf[fMask], kBuf));
            outcome[side].push_back(gStands);
            if (side == 0) {
                if (Fnv(gBuf[fImage], kBuf) != layerHash || Fnv(gBuf[fMask], kBuf) != maskHash)
                    ctx.Fail("seed %u: a source image changed", seed);
                const auto fits = [&](int32_t size, uint32_t blocks) { return ((uint32_t(size) + 3) >> 2) == blocks; };
                const uint32_t la = Clamp(level), ma = Clamp(maskLevel);
                if (!fits(layerSpec.w[la], bd.wide)) paths[0] += 1;
                else if (!fits(layerSpec.h[la], bd.high)) paths[1] += 1;
                else if (!fits(maskSpec.w[ma], bd.wide)) paths[2] += 1;
                else if (!fits(maskSpec.h[ma], bd.high)) paths[3] += 1;
                else if (gStands) paths[4] += 1;
                else if (bd.wide && bd.high) {
                    paths[5] += 1;
                    pairs[layerPick * 5 + maskPick] += 1;
                    // Blocks whose pixels changed (6) and those left as they were (7: alpha 0, layer all zero).
                    for (uint32_t i = 0; i < bd.wide * bd.high; ++i) {
                        const bool changed = std::memcmp(&pixelsBefore[i], &b->mPixels[i], sizeof(PixelBlock)) != 0;
                        paths[changed ? 6 : 7] += 1;
                    }
                    paths[(alpha & 0xff) == 0xff ? 8 : 9] += 1;
                }
            }
            b->~Blocks();
        }
        if (!Same(ctx, outcome[0], outcome[1], "layer masked", seed)) return;
    }
    for (unsigned k = 0; k < 10; ++k)
        if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
    for (unsigned k = 0; k < 25; ++k)
        if (pairs[k] < 20) ctx.Fail("formats %d / %d walked %u times", kFormats[k / 5], kFormats[k % 5], pairs[k]);
}

} // namespace blockmask_test

using namespace blockmask_test;

// SG_CompositeBlocks_BlendDxt1Masked (0xbb17f0, thiscall (layer, level, mask, maskLevel), ret 16): count DXT1 layer
// blocks (opaque, all transparent, three-colour) under DXT1 mask blocks drawn at each classification (black, each white
// form, near misses, any), over the block image.
DIFF_TEST(SG_CompositeBlocks_BlendDxt1Masked, 0xbb17f0) { RunDxt1Masked(ctx, 3000); }
// SG_CompositeBlocks_BlendLayerMasked (0xbaec80, thiscall (layer, level, mask, maskLevel, alpha), ret 20): a layer and a
// mask in every pair of the formats the block reader knows (ARGB32, RGB24, DXT1, DXT3, DXT5), sized to the block image or
// off in each of the four checks, alpha 0 / 1 / 127 / 128 / 254 / 255 / any (junk above the byte at times); 0xbb17f0
// stood in on both sides (both DXT1 at alpha 0xff).
DIFF_TEST(SG_CompositeBlocks_BlendLayerMasked, 0xbaec80) { RunLayerMasked(ctx, 4000); }
