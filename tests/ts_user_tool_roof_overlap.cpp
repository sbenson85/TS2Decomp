// Differential tests for whether two roofs would cover the same ground (src/world/RoofOverlap.h).
//
// 0x7ff6c0 narrowed: quads with an extent, which go round the way that roofplacement::RoofFootprint and
//   roofgeometry::RoofOutline give them. A roof without an extent is refused before anything asks (0x6a2a35).
#include "difftest.h"
#include "fuzz_helpers.h"

#include "world/RoofHelpers.h"
#include "world/RoofOverlap.h"

#include <cstdint>
#include <random>

namespace {

using Quad = float[roofoverlap::kQuadCorners][2];

// The ground of a roof on the grid, now and then on half tiles; straight or, for the diagonal types, a diamond.
void DrawFootprint(std::mt19937 &rng, Quad &quad)
{
    const uint32_t type = rng() % 2 ? 12 : 5;
    float x = float(rng() % 12), y = float(rng() % 12);
    const float width = float(1 + rng() % 8), depth = float(1 + rng() % 8);
    if (rng() % 5 == 0) x += 0.5f;
    if (rng() % 5 == 0) y += 0.5f;
    roofplacement::RoofFootprint(x, x + width, y, y + depth, type, quad);
}

} // namespace

DIFF_TEST(RoofOverlap_ConvexQuadsOverlap, 0x7ff6c0)
{
    const auto original = ctx.Original<bool(__cdecl *)(const Quad, const Quad)>(0x7ff6c0);
    uint32_t overlapping = 0, apart = 0;
    for (const uint32_t seed : fuzz::Seeds(20000)) {
        std::mt19937 rng(seed);
        Quad a, b;
        DrawFootprint(rng, a);
        DrawFootprint(rng, b);
        const bool expected = original(a, b);
        ++(expected ? overlapping : apart);
        ++ctx.cases;
        if (roofoverlap::ConvexQuadsOverlap(a, b) != expected) ctx.Fail("seed %u: the original answers %d", seed, expected);
    }
    fuzz::RequireOccurred(ctx, "quads overlap", overlapping, 1000);
    fuzz::RequireOccurred(ctx, "quads are apart", apart, 1000);
}
DIFF_TEST(RoofOverlap_FurthestCorner, 0x7ffb30)
{
    const auto original = ctx.Original<int32_t(__cdecl *)(const Quad, const float *)>(0x7ffb30);
    uint32_t seen[roofoverlap::kQuadCorners] = {};
    for (const uint32_t seed : fuzz::Seeds(20000)) {
        std::mt19937 rng(seed);
        Quad quad;
        DrawFootprint(rng, quad);
        const float direction[] = {float(int32_t(rng() % 17) - 8), float(int32_t(rng() % 17) - 8)};
        const int32_t expected = original(quad, direction);
        ++seen[expected];
        ++ctx.cases;
        const int32_t corner = roofoverlap::FurthestCorner(quad, direction);
        if (corner != expected) ctx.Fail("seed %u: corner %d, ours %d", seed, expected, corner);
    }
    for (const uint32_t count : seen) fuzz::RequireOccurred(ctx, "a corner was the furthest", count, 100);
}
DIFF_TEST(RoofOverlap_MiddleCorner, 0x7ffc30)
{
    const auto original = ctx.Original<int32_t(__cdecl *)(int32_t, int32_t, int32_t)>(0x7ffc30);
    for (int32_t count = 1; count <= 9; ++count) {
        for (int32_t from = 0; from < count; ++from) {
            for (int32_t to = 0; to < count; ++to) {
                const int32_t expected = original(from, to, count);
                ++ctx.cases;
                const int32_t corner = roofoverlap::MiddleCorner(from, to, count);
                if (corner != expected) ctx.Fail("from %d to %d of %d: %d, ours %d", from, to, count, expected, corner);
            }
        }
    }
}
