// Differential tests for the deck-foundation leaves of the world helper module (lane 261210d): 0x7e0380 (the tile
// quadrant is inside the lot and its deck foundation is of kind 3 or 5), 0x7e0430 (the same one level lower) and 0x7e0470
// (the whole tile one level lower). Both sides run against one fake cIWorldDB (worldfx, the cell 0x10cc45c): slot 71
// IsInside and slot 58 GetDeckFoundation answer from a hash of the tile, and every tile they are asked about is logged by
// value (x, y, level, quadrant byte) so the order and arguments of the calls are compared, with the result's low byte.
#include "difftest.h"
#include "worldfx.h"

#include "code_patch.h"

#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

using nTSWorld::WorldTile;

std::vector<int32_t> gCalls;
uint32_t gSalt;

uint32_t Hash(const WorldTile *t)
{
    uint32_t h = gSalt * 2654435761u;
    for (uint32_t v : {uint32_t(t->x), uint32_t(t->y), uint32_t(t->level), uint32_t(uint8_t(t->segments))})
        h = (h ^ v) * 16777619u + (h >> 13);
    return h;
}

void Log(int32_t slot, const WorldTile *t)
{
    gCalls.insert(gCalls.end(), {slot, t->x, t->y, t->level, int32_t(uint8_t(t->segments))});
}

uint32_t StandIsInside(worldfx::Fake *, const uint32_t *args)
{
    const auto *t = reinterpret_cast<const WorldTile *>(args[0]);
    Log(71, t);
    return (Hash(t) >> 7) % 4 != 0; // 3 in 4 inside
}

uint32_t StandDeckFoundation(worldfx::Fake *, const uint32_t *args)
{
    const auto *t = reinterpret_cast<const WorldTile *>(args[0]);
    Log(58, t);
    return (Hash(t) >> 11) % 8; // kinds 0-7: 3 and 5 are the decks
}

// The key's deck foundation is of kind 3 or 5 (0x7e24f0) or kind 4 (0x7e2520): the key is the kind slot 58
// answered; one in three / four keys answers true. Logged so the keys asked about are compared.
bool __cdecl StandIsDeck(const uint32_t *key)
{
    gCalls.insert(gCalls.end(), {24, int32_t(*key)});
    return *key % 3 == 0;
}

bool __cdecl StandIsDeckKind4(const uint32_t *key)
{
    gCalls.insert(gCalls.end(), {25, int32_t(*key)});
    return *key % 4 == 0;
}

struct Run {
    uint8_t result;
    std::vector<int32_t> calls;
};

worldfx::Fake gDb;

template <class Fn, class Arg> Run Call(Fn fn, const Arg *arg)
{
    gCalls.clear();
    const bool r = fn(arg);
    return {uint8_t(r), gCalls};
}

template <class Fn, class Arg> void Compare(difftest::Context &ctx, const char *what, Fn orig, Fn ours, const Arg *arg, int i)
{
    ++ctx.cases;
    const Run a = Call(orig, arg);
    const Run b = Call(ours, arg);
    if (a.result != b.result) ctx.Fail("%s (case %d): result %u / %u", what, i, a.result, b.result);
    if (a.calls != b.calls) ctx.Fail("%s (case %d): world DB calls differ (%zu / %zu words)", what, i, a.calls.size(), b.calls.size());
}

struct Plug {
    worldfx::Scope scope;
    shape::StandIn isDeck{0x7e24f0u, &worldcatalog::IsDeckFoundation, &StandIsDeck};
    shape::StandIn isDeck4{0x7e2520u, &worldcatalog::IsDeckFoundationKind4, &StandIsDeckKind4};
    Plug()
    {
        gDb.Reset(700);
        gDb.Set(71, 1, 0, &StandIsInside);
        gDb.Set(58, 1, 0, &StandDeckFoundation);
        worldfx::gLogging = false;
        scope.Set(worldfx::kWorldDbCell, &gDb);
    }
    ~Plug() { worldfx::gLogging = true; }
};

} // namespace

DIFF_TEST(World_IsDeckFoundationTile, 0x7e0380)
{
    using Fn = bool(__cdecl *)(const worldmath::TileQuadrant *);
    Plug plug;
    const Fn orig = ctx.Original<Fn>(0x7e0380);
    std::mt19937 gen(31);
    for (int i = 0; i < 4000; ++i) {
        gSalt = gen() % 7;
        const worldmath::TileQuadrant t{int32_t(gen() % 64) - 8, int32_t(gen() % 64) - 8, int32_t(gen() % 6) - 1,
                                        uint8_t(1u << (gen() % 4) | (i % 5 == 0 ? 0xfu : 0u))};
        Compare(ctx, "IsDeckFoundationTile", orig, &worldheights::IsDeckFoundationTile, &t, i);
    }
}

DIFF_TEST(World_IsLevelBelowDeckFoundation, 0x7e0430)
{
    using Fn = bool(__cdecl *)(const worldmath::TileQuadrant *);
    Plug plug;
    const Fn orig = ctx.Original<Fn>(0x7e0430);
    std::mt19937 gen(37);
    for (int i = 0; i < 4000; ++i) {
        gSalt = gen() % 7;
        const worldmath::TileQuadrant t{int32_t(gen() % 64) - 8, int32_t(gen() % 64) - 8, int32_t(gen() % 6) - 1,
                                        uint8_t(1u << (gen() % 4))};
        Compare(ctx, "IsLevelBelowDeckFoundation", orig, &worldheights::IsLevelBelowDeckFoundation, &t, i);
    }
}

DIFF_TEST(World_IsSunkenTile, 0x7e0470)
{
    using Fn = bool(__cdecl *)(const int32_t *);
    Plug plug;
    const Fn orig = ctx.Original<Fn>(0x7e0470);
    std::mt19937 gen(41);
    for (int i = 0; i < 4000; ++i) {
        gSalt = gen() % 7;
        const int32_t t[3] = {int32_t(gen() % 64) - 8, int32_t(gen() % 64) - 8, int32_t(gen() % 6) - 1};
        Compare(ctx, "IsSunkenTile", orig, &worldheights::IsSunkenTile, t, i);
    }
}

DIFF_TEST(World_IsDeckFoundationKind4Tile, 0x7e0920)
{
    using Fn = bool(__cdecl *)(const worldmath::TileQuadrant *);
    Plug plug;
    const Fn orig = ctx.Original<Fn>(0x7e0920);
    std::mt19937 gen(43);
    for (int i = 0; i < 4000; ++i) {
        gSalt = gen() % 7;
        const worldmath::TileQuadrant t{int32_t(gen() % 64) - 8, int32_t(gen() % 64) - 8, int32_t(gen() % 6) - 1,
                                        uint8_t(1u << (gen() % 4) | (i % 5 == 0 ? 0xfu : 0u))};
        Compare(ctx, "IsDeckFoundationKind4Tile", orig, &worldheights::IsDeckFoundationKind4Tile, &t, i);
    }
}
