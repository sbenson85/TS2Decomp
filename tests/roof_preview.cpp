// Differential tests for the roof tool's preview shapes (src/world/RoofPreview.h, lane 261226c).
//
// 0x7a5612 narrowed: both sides of the grid are odd, as every roof has a vertex each half tile; for an even one 0x7a5846 reads
// past the curve. The other shapes are drawn on the same grids.
#include "fuzz_helpers.h"
#include "world_pagoda_settings.h"

#include "sg/cIndexedMeshBuilder.h"
#include "world/RoofPreview.h"

#include <algorithm>
#include <iterator>

namespace {

using namespace roofpreview;

uint32_t DrawSide(std::mt19937 &rng) { return 1 + 2 * (rng() % 12); }

using Heights = std::vector<float>;

// `build(function, heights)` on grids of the same size that hold the same numbers.
template <class Ours, class Build>
void CompareHeights(difftest::Context &ctx, uint32_t rva, Ours ours, uint32_t seed, uint32_t xs, uint32_t ys, Build build)
{
    const uint32_t count = (ys + 1) * xs; // a row more, which stays as it is
    Heights heights[2] = {Heights(count, -7.0f), Heights(count, -7.0f)};
    build(ctx.Original<Ours>(rva), &heights[0]);
    build(ours, &heights[1]);
    ++ctx.cases;
    for (uint32_t i = 0; i < count; ++i) {
        if (Bits(heights[0][i]) != Bits(heights[1][i]))
            return ctx.Fail("seed %u, %u by %u, vertex %u: %g / %g", seed, xs, ys, i, heights[0][i], heights[1][i]);
    }
}

} // namespace

DIFF_TEST(RoofPreview_BuildHipHeights, 0x7a5415)
{
    for (const uint32_t seed : fuzz::Seeds(500)) {
        std::mt19937 rng(seed);
        const uint32_t xs = DrawSide(rng), ys = DrawSide(rng);
        CompareHeights(ctx, 0x7a5415, &BuildHipHeights, seed, xs, ys,
                       [&](auto build, Heights *heights) { build(xs, ys, 0, heights); });
    }
}

DIFF_TEST(RoofPreview_BuildHippedPagodaHeights, 0x7a5612)
{
    const PagodaScope scope;
    uint32_t withSettings = 0, without = 0;
    for (const uint32_t seed : fuzz::Seeds(1500)) {
        std::mt19937 rng(seed);
        const uint32_t xs = DrawSide(rng), ys = DrawSide(rng);
        DrawPagodaWorld(rng);
        for (uint32_t &answer : gPagoda.answer) answer = Bits(float(rng() % 9) * 0.25f);
        Call calls[2][kMaxCalls] = {};
        int side = 0;
        CompareHeights(ctx, 0x7a5612, &BuildHippedPagodaHeights, seed, xs, ys, [&](auto build, Heights *heights) {
            gCallCount = 0;
            gPagoda.reads = gPagoda.releases = 0;
            build(xs, ys, 0, heights);
            std::copy(gCalls, gCalls + (std::min)(gCallCount, kMaxCalls), calls[side++]);
        });
        // The names asked for, with the defaults, and one release.
        if (!std::equal(std::begin(calls[0]), std::end(calls[0]), std::begin(calls[1])))
            ctx.Fail("seed %u: the settings are used otherwise", seed);
        ++(gPagoda.reads ? withSettings : without);
    }
    fuzz::RequireOccurred(ctx, "the settings were there", withSettings);
    fuzz::RequireOccurred(ctx, "there were no settings", without);
}

DIFF_TEST(RoofPreview_BuildHalfHipHeights, 0x7a52fe)
{
    for (const uint32_t seed : fuzz::Seeds(1000)) {
        std::mt19937 rng(seed);
        const uint32_t xs = DrawSide(rng), ys = DrawSide(rng);
        const bool alongX = rng() % 2 != 0, risesX = rng() % 2 != 0, risesY = rng() % 2 != 0;
        CompareHeights(ctx, 0x7a52fe, &BuildHalfHipHeights, seed, xs, ys, [&](auto build, Heights *heights) {
            build(xs, ys, alongX, heights, risesX, risesY);
        });
    }
}

namespace {

struct FakeMesh {
    void *const *vtable;
    std::vector<uint32_t> words;

    static void __fastcall AddTexCoord(FakeMesh *self, void *, const float *coord, uint32_t set)
    {
        self->words.insert(self->words.end(), {Bits(coord[0]), Bits(coord[1]), set});
    }
    nGZSceneGraph::cIIndexedMeshBuilder *Mesh() { return reinterpret_cast<nGZSceneGraph::cIIndexedMeshBuilder *>(this); }
};

} // namespace

DIFF_TEST(RoofPreview_AddTextureCorners, 0x7a30aa)
{
    void *slots[48] = {};
    slots[11] = reinterpret_cast<void *>(&FakeMesh::AddTexCoord);
    FakeMesh meshes[2] = {{slots, {}}, {slots, {}}};
    ctx.Original<decltype(&AddTextureCorners)>(0x7a30aa)(meshes[0].Mesh());
    AddTextureCorners(meshes[1].Mesh());
    ++ctx.cases;
    if (meshes[0].words.size() != 300 || meshes[0].words != meshes[1].words)
        ctx.Fail("%zu / %zu words", meshes[0].words.size(), meshes[1].words.size());
}
