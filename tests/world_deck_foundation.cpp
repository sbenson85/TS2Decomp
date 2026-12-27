// The level-of-ground queries (0x7e28d0, 0x7e2cc0) and the deck-foundation tests (0x7e2630, 0x7e2050) against the
// originals, over the grid world of worldgrid.h with GetDeckFoundation (slot 58) programmed per tile quadrant. Return
// values and the fake's call log (slot, tile; the quadrant byte of slot 58 in a side log) are compared.

#include "difftest.h"
#include "worldgrid.h"

#include "world/WorldHeights.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

using namespace worldgrid;

namespace {

std::vector<uint32_t> gQuadrants;
uint32_t gSalt = 0, gDensity = 4;

uint32_t DeckFoundation(Fake *, const uint32_t *a)
{
    const int32_t *t = LoggedTile(a);
    const uint32_t quadrant = reinterpret_cast<const uint8_t *>(t)[12];
    gQuadrants.push_back(quadrant);
    const uint32_t h = uint32_t(t[0] * 73856093) ^ uint32_t(t[1] * 19349663) ^ uint32_t(t[2] * 83492791) ^ (quadrant * 2654435761u) ^ gSalt;
    return h % gDensity == 0 ? 4u : (h >> 8) % 4 == 0 ? 3u : 5u;
}

// A position whose height sits on, beside or half way between the grounds of the levels.
void RandomPosition(std::mt19937 &r, float (&position)[3])
{
    position[0] = RandomCoord(r);
    position[1] = RandomCoord(r);
    const nTSWorld::WorldPoint point{position[0], position[1], gWorld.minLevel + int32_t(r() % 4)};
    const float ground = static_cast<float>(worldheights::GroundHeightAt(&point));
    const float offsets[] = {0.0f, 0.01f, -0.01f, -0.0101f, -0.0099f, 0.001f, -0.001f, gWorld.wall * 0.5f, -gWorld.wall * 0.5f,
                             gWorld.wall * 0.51f, gWorld.wall * 0.49f, 100.0f, -100.0f};
    position[2] = r() % 8 == 0 ? RandomCoord(r) : ground + offsets[r() % 13];
    if (r() % 5 == 0) { // exactly half way between two levels' grounds
        const nTSWorld::WorldPoint over{position[0], position[1], point.level + 1};
        position[2] = (static_cast<float>(worldheights::GroundHeightAt(&over)) + ground) * 0.5f;
    }
}

void LevelCases(difftest::Context &ctx, uint32_t rva, int32_t(__cdecl *ours)(const float *))
{
    worldfx::Scope scope;
    ProgramWorld();
    scope.Set(worldfx::kWorldDbCell, &gWorldDb);
    auto original = ctx.Original<int32_t(__cdecl *)(const float *)>(rva);
    std::mt19937 r(rva);
    for (int i = 0; i < 20000; ++i) {
        RandomWorld(r);
        gWorld.rough = r() % 3 == 0;
        float position[3];
        RandomPosition(r, position);
        const Outcome a = Run([&](uint32_t *) { return uint32_t(original(position)); });
        const Outcome b = Run([&](uint32_t *) { return uint32_t(ours(position)); });
        CHECK_SAME(a, b, "case %d: %08x %08x %08x: %d vs %d", i, Bits(position[0]), Bits(position[1]), Bits(position[2]),
                   int(a.ret), int(b.ret));
    }
    gWorld.rough = false;
}

} // namespace

DIFF_TEST(WorldDeck_LevelOfGround, 0x7e28d0) { LevelCases(ctx, 0x7e28d0, &worldheights::LevelOfGround); }
DIFF_TEST(WorldDeck_NearestGroundLevel, 0x7e2cc0) { LevelCases(ctx, 0x7e2cc0, &worldheights::NearestGroundLevel); }

DIFF_TEST(WorldDeck_VertexTouchesDeckFoundation, 0x7e2630)
{
    worldfx::Scope scope;
    ProgramWorld();
    gWorldDb.Set(58, 1, 0, &DeckFoundation);
    scope.Set(worldfx::kWorldDbCell, &gWorldDb);
    auto original = ctx.Original<bool(__cdecl *)(const int32_t *)>(0x7e2630);
    std::mt19937 r(0x7e2630);
    int found = 0;
    for (int i = 0; i < 12000; ++i) {
        RandomWorld(r);
        gSalt = r();
        gDensity = 2 + r() % 12;
        const int32_t vertex[3] = {int32_t(r() % (gWorld.size + 4)) - 2, int32_t(r() % (gWorld.size + 4)) - 2,
                                   gWorld.minLevel - 1 + int32_t(r() % 6)};
        gQuadrants.clear();
        const Outcome a = Run([&](uint32_t *) { return uint32_t(original(vertex)); });
        const std::vector<uint32_t> originalQuadrants = gQuadrants;
        gQuadrants.clear();
        const Outcome b = Run([&](uint32_t *) { return uint32_t(worldheights::VertexTouchesDeckFoundation(vertex)); });
        CHECK_SAME(a, b, "case %d: %d %d %d: %d vs %d", i, vertex[0], vertex[1], vertex[2], int(a.ret), int(b.ret));
        if (originalQuadrants != gQuadrants) ctx.Fail("case %d: quadrants asked differ", i);
        found += a.ret & 1;
    }
    if (found < 1000 || found > 11000) ctx.Fail("%d of 12000 vertices touched: one answer is barely exercised", found);
}

DIFF_TEST(WorldDeck_SegmentOnDeckFoundation, 0x7e2050)
{
    worldfx::Scope scope;
    ProgramWorld();
    gWorldDb.Set(58, 1, 0, &DeckFoundation);
    scope.Set(worldfx::kWorldDbCell, &gWorldDb);
    auto original = ctx.Original<bool(__cdecl *)(const float *)>(0x7e2050);
    std::mt19937 r(0x7e2050);
    int found = 0;
    for (int i = 0; i < 12000; ++i) {
        RandomWorld(r);
        gSalt = r();
        gDensity = 2 + r() % 8;
        float segment[6];
        for (int end = 0; end < 2; ++end) {
            const int32_t level = gWorld.minLevel + int32_t(r() % 4);
            for (int axis = 0; axis < 2; ++axis)
                segment[end * 3 + axis] = float(int32_t(r() % uint32_t(2 * gWorld.size + 4)) - 2) * 0.5f +
                                          float(int32_t(r() % 3) - 1) * 0.001f;
            std::memcpy(&segment[end * 3 + 2], &level, sizeof(level));
        }
        gQuadrants.clear();
        const Outcome a = Run([&](uint32_t *) { return uint32_t(original(segment)); });
        const std::vector<uint32_t> originalQuadrants = gQuadrants;
        gQuadrants.clear();
        const Outcome b = Run([&](uint32_t *) { return uint32_t(worldheights::SegmentOnDeckFoundation(segment)); });
        CHECK_SAME(a, b, "case %d: %d vs %d", i, int(a.ret), int(b.ret));
        if (originalQuadrants != gQuadrants) ctx.Fail("case %d: quadrants asked differ", i);
        found += a.ret & 1;
    }
    if (found < 500 || found > 11500) ctx.Fail("%d of 12000 segments on a deck: one answer is barely exercised", found);
}
