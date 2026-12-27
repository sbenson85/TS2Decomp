// Differential tests for awning index & wall mask helpers (lane 261213t):
//   0x7f2880 worldlot::GetOrComputeAwningIndex
//   0x7f28d0 worldlot::ComputeAwningIndex
//   0x7f2bb0 worldlot::ComputeAwningWallMask
#include "difftest.h"
#include "world/WorldLotQueries.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <random>
#include <tuple>
#include <vector>

namespace {

using SegKey = std::tuple<int32_t, int32_t, int32_t, int32_t, int32_t, int32_t>;
using TileKey = std::tuple<int32_t, int32_t, int32_t>;

struct LogItem {
    uint32_t kind;
    int32_t a, b, c, d;
    bool operator==(const LogItem &o) const { return kind == o.kind && a == o.a && b == o.b && c == o.c && d == o.d; }
};

std::vector<LogItem> gLog;

void __fastcall UnexpectedSlot(void *, void *) { gLog.push_back({0xdead, 0, 0, 0, 0}); }

// ---- Fake cIPartitionManager (slot 50: GetWallId) ----

struct FakePartitions {
    void **vt;
    std::map<SegKey, uint32_t> walls;
};

uint32_t __fastcall PartGetWallId(FakePartitions *self, void *, const worldstructure::WallSegment *seg)
{
    const SegKey key{
        static_cast<int32_t>(seg->from.x), static_cast<int32_t>(seg->from.y), seg->from.level,
        static_cast<int32_t>(seg->to.x),   static_cast<int32_t>(seg->to.y),   seg->to.level,
    };
    gLog.push_back({1, std::get<0>(key), std::get<1>(key), std::get<3>(key), std::get<4>(key)});
    const auto it = self->walls.find(key);
    return it != self->walls.end() ? it->second : 0u;
}

void *gPartVtbl[56];

// ---- Fake cIWorldDB (slot 31: SetAwningPair, slot 39: GetPartitions, slot 59: GetAwning, slot 60: GetAwningPair) ----

struct FakeWorldDB {
    void **vt;
    FakePartitions *partitions = nullptr;
    std::map<TileKey, uint32_t> awnings;
    nTSWorld::WorldPair pair{0, 0};
    bool setCalled = false;
    nTSWorld::WorldPair setPair{0, 0};
};

void __fastcall WorldSetAwningPair(FakeWorldDB *self, void *, const nTSWorld::AwningTile *value,
                                   const nTSWorld::WorldTile *tile)
{
    const auto *p = reinterpret_cast<const nTSWorld::WorldPair *>(value);
    self->setCalled = true;
    self->setPair = *p;
    gLog.push_back({2, static_cast<int32_t>(p->first), static_cast<int32_t>(p->second), tile->x, tile->y});
}

void *__fastcall WorldGetPartitions(FakeWorldDB *self, void *) { return self->partitions; }

uint32_t __fastcall WorldGetAwning(FakeWorldDB *self, void *, const nTSWorld::WorldTile *tile)
{
    gLog.push_back({3, tile->x, tile->y, tile->level, 0});
    const auto it = self->awnings.find(TileKey{tile->x, tile->y, tile->level});
    return it != self->awnings.end() ? it->second : 0xffffffffu;
}

nTSWorld::WorldPair *__fastcall WorldGetAwningPair(FakeWorldDB *self, void *, nTSWorld::WorldPair *out,
                                                   const nTSWorld::WorldTile *tile)
{
    gLog.push_back({4, tile->x, tile->y, tile->level, 0});
    *out = self->pair;
    return out;
}

void *gWorldVtbl[64];

void InitVtables()
{
    for (auto &s : gPartVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gPartVtbl[50] = reinterpret_cast<void *>(&PartGetWallId);

    for (auto &s : gWorldVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gWorldVtbl[31] = reinterpret_cast<void *>(&WorldSetAwningPair);
    gWorldVtbl[39] = reinterpret_cast<void *>(&WorldGetPartitions);
    gWorldVtbl[59] = reinterpret_cast<void *>(&WorldGetAwning);
    gWorldVtbl[60] = reinterpret_cast<void *>(&WorldGetAwningPair);
}

DIFF_TEST(WorldLot_AwningIndexHelpers, 0x7f2880)
{
    // Also reached: worldlot::ComputeAwningIndex (0x7f28d0), worldlot::ComputeAwningWallMask (0x7f2bb0).
    InitVtables();
    auto origGetOrCompute =
        ctx.Original<uint32_t(__cdecl *)(const nTSWorld::WorldTile *, nTSWorld::cIWorldDB *)>(0x7f2880);
    auto origComputeIndex =
        ctx.Original<uint32_t(__cdecl *)(const nTSWorld::WorldTile *, nTSWorld::cIWorldDB *)>(0x7f28d0);
    auto origWallMask =
        ctx.Original<uint32_t(__cdecl *)(const nTSWorld::WorldTile *, nTSWorld::cIPartitionManager *)>(0x7f2bb0);

    static constexpr int32_t kAllSegs[12][4] = {
        {0, 0, 0, 1}, {0, 0, 1, 0}, {1, 0, 1, 1}, {1, 1, 0, 1},
        {0, 0, -1, 0}, {0, 0, 0, -1}, {1, 0, 2, 0}, {1, 0, 1, -1},
        {1, 1, 2, 1}, {1, 1, 1, 2}, {0, 1, -1, 1}, {0, 1, 0, 2},
    };
    static constexpr int32_t kNeighbors[8][2] = {
        {-1, 1}, {0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0},
    };
    static constexpr uint32_t kWallChoices[] = {0u, 1u, 2u, 3u, 4u, 0xffffffffu};

    std::mt19937 rng(0x7f2880);
    uint32_t matchedCount = 0;
    uint32_t unmatchedCount = 0;
    uint32_t cachedCount = 0;

    for (int trial = 0; trial < 2000; ++trial) {
        const int32_t tx = static_cast<int32_t>(rng() % 20) - 5;
        const int32_t ty = static_cast<int32_t>(rng() % 20) - 5;
        const int32_t tl = static_cast<int32_t>(rng() % 4) - 1;
        const nTSWorld::WorldTile tile{tx, ty, tl, 0, {}};

        FakePartitions parts{gPartVtbl, {}};
        for (const auto &s : kAllSegs) {
            const uint32_t w = kWallChoices[rng() % 6];
            if (w != 0u) parts.walls[{tx + s[0], ty + s[1], tl, tx + s[2], ty + s[3], tl}] = w;
        }

        // 1) ComputeAwningWallMask (0x7f2bb0)
        {
            gLog.clear();
            const uint32_t ma = origWallMask(&tile, reinterpret_cast<nTSWorld::cIPartitionManager *>(&parts));
            const auto logA = gLog;
            gLog.clear();
            const uint32_t mb = worldlot::ComputeAwningWallMask(&tile, reinterpret_cast<nTSWorld::cIPartitionManager *>(&parts));
            const auto logB = gLog;
            ++ctx.cases;
            if (ma != mb || logA != logB) {
                ctx.Fail("0x7f2bb0 mismatch trial=%d orig=%#x ours=%#x", trial, ma, mb);
                break;
            }
        }

        FakeWorldDB world{gWorldVtbl, &parts, {}, {0, 0}, false, {0, 0}};
        for (const auto &n : kNeighbors) {
            if (rng() % 2 == 0) world.awnings[{tx + n[0], ty + n[1], tl}] = rng() % 10;
        }

        // 2) ComputeAwningIndex (0x7f28d0)
        uint32_t computedIdx = 0;
        {
            gLog.clear();
            const uint32_t ia = origComputeIndex(&tile, reinterpret_cast<nTSWorld::cIWorldDB *>(&world));
            const auto logA = gLog;
            gLog.clear();
            const uint32_t ib = worldlot::ComputeAwningIndex(&tile, reinterpret_cast<nTSWorld::cIWorldDB *>(&world));
            const auto logB = gLog;
            ++ctx.cases;
            if (ia != ib || logA != logB) {
                ctx.Fail("0x7f28d0 mismatch trial=%d orig=%u ours=%u", trial, ia, ib);
                break;
            }
            computedIdx = ia;
            if (ia < 40u) ++matchedCount;
            else ++unmatchedCount;
        }

        // 3) GetOrComputeAwningIndex (0x7f2880)
        {
            const uint32_t initFirst = rng();
            uint32_t initSecond;
            if (trial % 5 == 0) initSecond = rng() % 40;
            else if (trial % 5 == 1) initSecond = 40u;
            else initSecond = 0xffffffffu;
            if (initSecond < 40u) ++cachedCount;

            FakeWorldDB wA = world;
            FakeWorldDB wB = world;
            wA.pair = {initFirst, initSecond};
            wB.pair = {initFirst, initSecond};
            gLog.clear();
            const uint32_t ra = origGetOrCompute(&tile, reinterpret_cast<nTSWorld::cIWorldDB *>(&wA));
            const auto logA = gLog;
            gLog.clear();
            const uint32_t rb = worldlot::GetOrComputeAwningIndex(&tile, reinterpret_cast<nTSWorld::cIWorldDB *>(&wB));
            const auto logB = gLog;
            ++ctx.cases;
            if (ra != rb || wA.setCalled != wB.setCalled ||
                wA.setPair.first != wB.setPair.first || wA.setPair.second != wB.setPair.second || logA != logB) {
                ctx.Fail("0x7f2880 mismatch trial=%d init=%u comp=%u orig=%u ours=%u", trial, initSecond, computedIdx,
                         ra, rb);
                break;
            }
        }
    }
    if (matchedCount < 100 || unmatchedCount < 100 || cachedCount < 100) {
        ctx.Fail("insufficient awning coverage matched=%u unmatched=%u cached=%u", matchedCount, unmatchedCount,
                 cachedCount);
    }
}

} // namespace
