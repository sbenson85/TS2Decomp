// Differential tests for the awning edge builders in src/world/WorldLotQueries.cpp:
// 0x7f2df0 TileHasAwningKind7, 0x7f2e40 TileHasTwoAdjacentKind8Awnings, 0x7f2ea0 CountAdjacentKind8Awnings,
// 0x7f2f50 AwningEdgeCase9, 0x7f3340 AwningEdgeCase8, 0x7f3950 AwningEdgeCase5, 0x7f4300 FilterAwningCase5Corners.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <map>
#include <random>
#include <tuple>
#include <vector>

namespace world_awning_test {

using nTSWorld::LayerVertex;
using nTSWorld::WorldPair;
using nTSWorld::WorldTile;
using worldstructure::WallSegment;

static uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }

static void *__cdecl GameNew(size_t n) { return ::operator new(n); }
static void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// Minimal fake partition manager: only slot 50 (GetWallId) is called by 0x7f2f50 and 0x7f4300.
struct FakePartitions {
    void **vt;
    std::vector<uint32_t> answers;
    size_t cursor = 0;
    std::vector<uint32_t> log;
};

static uint32_t __fastcall FakeGetWallId(FakePartitions *self, void *, const WallSegment *seg)
{
    difftest::NotCounted nc;
    self->log.push_back(Bits(seg->from.x));
    self->log.push_back(Bits(seg->from.y));
    self->log.push_back(static_cast<uint32_t>(seg->from.level));
    self->log.push_back(Bits(seg->to.x));
    self->log.push_back(Bits(seg->to.y));
    self->log.push_back(static_cast<uint32_t>(seg->to.level));
    const uint32_t ans = self->answers.empty() ? 0u : self->answers[self->cursor % self->answers.size()];
    ++self->cursor;
    return ans;
}

static void *gPartVT[52];
static void InitPartVT()
{
    static bool done = false;
    if (done) return;
    done = true;
    std::memset(gPartVT, 0, sizeof(gPartVT));
    gPartVT[50] = reinterpret_cast<void *>(&FakeGetWallId);
}

// Minimal fake world DB: slot 39 (GetPartitions) and slot 60 (GetAwningPair).
struct FakeWorld {
    void **vt;
    FakePartitions *partitions = nullptr;
    std::map<std::tuple<int32_t, int32_t, int32_t>, WorldPair> grid;
    WorldPair fallback = {0xffffffffu, 0xffffffffu};
    std::vector<uint32_t> log;
};

static FakePartitions *__fastcall FakeGetPartitions(FakeWorld *self, void *)
{
    difftest::NotCounted nc;
    self->log.push_back(39u);
    return self->partitions;
}

static WorldPair *__fastcall FakeGetAwningPair(FakeWorld *self, void *, WorldPair *out, const WorldTile *tile)
{
    difftest::NotCounted nc;
    self->log.push_back(60u);
    self->log.push_back(static_cast<uint32_t>(tile->x));
    self->log.push_back(static_cast<uint32_t>(tile->y));
    self->log.push_back(static_cast<uint32_t>(tile->level));
    auto it = self->grid.find({tile->x, tile->y, tile->level});
    *out = (it != self->grid.end()) ? it->second : self->fallback;
    return out;
}

static void *gWorldVT[64];
static void InitWorldVT()
{
    static bool done = false;
    if (done) return;
    done = true;
    std::memset(gWorldVT, 0, sizeof(gWorldVT));
    gWorldVT[39] = reinterpret_cast<void *>(&FakeGetPartitions);
    gWorldVT[60] = reinterpret_cast<void *>(&FakeGetAwningPair);
}

static WorldPair DrawPair(std::mt19937 &gen)
{
    const uint32_t pick = gen() % 10;
    if (pick == 0) return {0xffffffffu, gen() % 40};
    if (pick <= 3) return {1u, 20u + (gen() % 4)};  // kind 7 (indices 20..23)
    if (pick <= 6) return {1u, 24u + (gen() % 4)};  // kind 8 (indices 24..27)
    if (pick <= 8) return {1u, 14u + (gen() % 4)};  // kind 5 (indices 14..17)
    return {1u, gen() % 40};
}

static void FillGrid(FakeWorld &w, int32_t cx, int32_t cy, int32_t level, std::mt19937 &gen)
{
    w.grid.clear();
    for (int32_t dx = -3; dx <= 3; ++dx)
        for (int32_t dy = -3; dy <= 3; ++dy) w.grid[{cx + dx, cy + dy, level}] = DrawPair(gen);
    w.fallback = {0xffffffffu, 0u};
}

static void PushVertices(std::vector<uint32_t> &out, const LayerVertex *pts, int32_t count)
{
    out.push_back(static_cast<uint32_t>(count));
    for (int32_t i = 0; i < count; ++i) {
        out.push_back(Bits(pts[i].x));
        out.push_back(Bits(pts[i].y));
        out.push_back(static_cast<uint32_t>(pts[i].level));
    }
}

} // namespace world_awning_test

DIFF_TEST(WorldLot_TileHasAwningKind7, 0x7f2df0)
{
    using namespace world_awning_test;
    InitWorldVT();
    using Fn = uint8_t(__cdecl *)(const WorldTile *, nTSWorld::cIWorldDB *);
    const Fn orig = ctx.Original<Fn>(0x7f2df0);

    FakeWorld world{gWorldVT};
    auto *const worldPtr = reinterpret_cast<nTSWorld::cIWorldDB *>(&world);
    const WorldTile tile{3, -2, 1, 0, {}};
    int hitTrue = 0, hitFalse = 0;

    for (uint32_t idx = 0; idx < 42; ++idx) {
        world.fallback = (idx < 40) ? WorldPair{1u, idx} : WorldPair{0xffffffffu, idx == 40 ? 20u : 0u};
        const bool a = orig(&tile, worldPtr) != 0;
        const bool b = worldlot::TileHasAwningKind7(&tile, worldPtr);
        ++ctx.cases;
        if (a != b) {
            ctx.Fail("idx %u: orig=%d ours=%d", idx, int(a), int(b));
            return;
        }
        if (a) ++hitTrue;
        else ++hitFalse;
    }
    if (hitTrue != 4 || hitFalse != 38) ctx.Fail("coverage: true=%d false=%d", hitTrue, hitFalse);
}

DIFF_TEST(WorldLot_CountAdjacentKind8Awnings, 0x7f2ea0)
{
    using namespace world_awning_test;
    InitWorldVT();
    using Fn = int32_t(__cdecl *)(const int32_t *, const uint32_t *, nTSWorld::cIWorldDB *);
    const Fn orig = ctx.Original<Fn>(0x7f2ea0);

    std::mt19937 gen(0x7f2ea0u);
    int counts[3] = {};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        FakeWorld world{gWorldVT};
        const int32_t tile[3] = {int32_t(gen() % 11) - 5, int32_t(gen() % 11) - 5, int32_t(gen() % 4)};
        const uint32_t turns = (seed < 24) ? seed : (gen() % 16);
        FillGrid(world, tile[0], tile[1], tile[2], gen);

        auto *const worldPtr = reinterpret_cast<nTSWorld::cIWorldDB *>(&world);
        world.log.clear();
        const int32_t a = orig(tile, &turns, worldPtr);
        const auto logA = world.log;
        world.log.clear();
        const int32_t b = worldlot::CountAdjacentKind8Awnings(tile, &turns, worldPtr);
        ++ctx.cases;
        if (a != b || logA != world.log) {
            ctx.Fail("seed %u (turns=%u): orig=%d ours=%d", seed, turns, a, b);
            return;
        }
        if (a >= 0 && a <= 2) ++counts[a];
    }
    if (counts[0] < 20 || counts[1] < 20 || counts[2] < 10)
        ctx.Fail("coverage: counts=[%d,%d,%d]", counts[0], counts[1], counts[2]);
}

DIFF_TEST(WorldLot_TileHasTwoAdjacentKind8Awnings, 0x7f2e40)
{
    using namespace world_awning_test;
    InitWorldVT();
    using Fn = uint8_t(__cdecl *)(const WorldTile *, nTSWorld::cIWorldDB *);
    const Fn orig = ctx.Original<Fn>(0x7f2e40);

    std::mt19937 gen(0x7f2e40u);
    int hitTrue = 0, hitFalse = 0;
    for (uint32_t seed = 0; seed < 300; ++seed) {
        FakeWorld world{gWorldVT};
        const WorldTile tile{int32_t(gen() % 7) - 3, int32_t(gen() % 7) - 3, 0, 0, {}};
        FillGrid(world, tile.x, tile.y, tile.level, gen);
        if (seed % 5 == 0) world.grid[{tile.x, tile.y, tile.level}] = {0xffffffffu, 24u};

        auto *const worldPtr = reinterpret_cast<nTSWorld::cIWorldDB *>(&world);
        world.log.clear();
        const bool a = orig(&tile, worldPtr) != 0;
        const auto logA = world.log;
        world.log.clear();
        const bool b = worldlot::TileHasTwoAdjacentKind8Awnings(&tile, worldPtr);
        ++ctx.cases;
        if (a != b || logA != world.log) {
            ctx.Fail("seed %u: orig=%d ours=%d", seed, int(a), int(b));
            return;
        }
        if (a) ++hitTrue;
        else ++hitFalse;
    }
    if (hitTrue < 15 || hitFalse < 15) ctx.Fail("coverage: true=%d false=%d", hitTrue, hitFalse);
}

DIFF_TEST(WorldLot_AwningEdgeCase9, 0x7f2f50)
{
    using namespace world_awning_test;
    InitPartVT();
    InitWorldVT();
    using Fn = int32_t(__cdecl *)(const int32_t *, const uint32_t *, nTSWorld::cIWorldDB *, LayerVertex *);
    const Fn orig = ctx.Original<Fn>(0x7f2f50);

    static const uint32_t kTurns[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 99};
    static const uint32_t kWalls[] = {0, 1, 2, 3, 4, 0xffffffffu};
    std::mt19937 gen(0x7f2f50u);
    int hitZero = 0, hitTwo = 0;

    for (uint32_t seed = 0; seed < 240; ++seed) {
        const int32_t tile[3] = {int32_t(gen() % 13) - 6, int32_t(gen() % 13) - 6, int32_t(gen() % 5) - 1};
        const uint32_t turns = kTurns[seed % std::size(kTurns)];
        const uint32_t wallId = kWalls[(seed / std::size(kTurns)) % std::size(kWalls)];

        FakePartitions parts{gPartVT, {wallId}};
        FakeWorld world{gWorldVT, &parts};
        auto *const worldPtr = reinterpret_cast<nTSWorld::cIWorldDB *>(&world);

        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            parts.cursor = 0;
            parts.log.clear();
            world.log.clear();
            LayerVertex pts[2];
            std::memset(pts, 0x5a, sizeof(pts));
            const int32_t n = side == 0 ? orig(tile, &turns, worldPtr, pts)
                                        : worldlot::AwningEdgeCase9(tile, &turns, worldPtr, pts);
            PushVertices(out[side], pts, (turns == 0 || turns == 2 || turns == 4 || turns == 6) ? n : 0);
            out[side].push_back(static_cast<uint32_t>(n));
            out[side].insert(out[side].end(), world.log.begin(), world.log.end());
            out[side].insert(out[side].end(), parts.log.begin(), parts.log.end());
            if (side == 0) {
                if (n == 0) ++hitZero;
                else if (n == 2) ++hitTwo;
            }
        }
        ++ctx.cases;
        if (out[0] != out[1]) {
            ctx.Fail("seed %u (turns=%u wall=%u): mismatch", seed, turns, wallId);
            return;
        }
    }
    if (hitZero < 30 || hitTwo < 30) ctx.Fail("coverage: zero=%d two=%d", hitZero, hitTwo);
}

DIFF_TEST(WorldLot_AwningEdgeCase8, 0x7f3340)
{
    using namespace world_awning_test;
    InitWorldVT();
    svcfx::Globals globals;
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};

    using Fn = int32_t(__cdecl *)(const int32_t *, const uint32_t *, LayerVertex *);
    const Fn orig = ctx.Original<Fn>(0x7f3340);

    std::mt19937 gen(0x7f3340u);
    int counts[4] = {};

    for (uint32_t seed = 0; seed < 500; ++seed) {
        FakeWorld world{gWorldVT};
        const int32_t tile[3] = {int32_t(gen() % 9) - 4, int32_t(gen() % 9) - 4, int32_t(gen() % 3)};
        const uint32_t turns = (seed % 10 == 0) ? (gen() % 16) : ((gen() % 4) * 2u);
        FillGrid(world, tile[0], tile[1], tile[2], gen);
        globals.Set(worldsvc::kWorldDbCell, &world);

        std::vector<uint32_t> out[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            world.log.clear();
            LayerVertex pts[4];
            std::memset(pts, 0x3c, sizeof(pts));
            difftest::AllocationCounter counter;
            const int32_t n = side == 0 ? orig(tile, &turns, pts) : worldlot::AwningEdgeCase8(tile, &turns, pts);
            blocks[side] = counter.Blocks();
            difftest::NotCounted nc;
            PushVertices(out[side], pts, n);
            out[side].insert(out[side].end(), world.log.begin(), world.log.end());
            if (side == 0 && n >= 0 && n <= 3) ++counts[n];
        }
        ++ctx.cases;
        if (out[0] != out[1] || blocks[0] != blocks[1]) {
            ctx.Fail("seed %u (turns=%u): out mismatch or blocks %lld vs %lld", seed, turns, blocks[0], blocks[1]);
            return;
        }
    }
    if (counts[0] < 10 || counts[1] < 20 || counts[2] < 20 || counts[3] < 20)
        ctx.Fail("coverage: counts=[%d,%d,%d,%d]", counts[0], counts[1], counts[2], counts[3]);
}

DIFF_TEST(WorldLot_FilterAwningCase5Corners, 0x7f4300)
{
    using namespace world_awning_test;
    InitPartVT();
    InitWorldVT();
    using Fn = int32_t(__cdecl *)(const int32_t *, const uint8_t *, const WallSegment *, nTSWorld::cIWorldDB *,
                                  LayerVertex *);
    const Fn orig = ctx.Original<Fn>(0x7f4300);

    static const uint8_t kDirPairs[4][2] = {{8, 4}, {4, 2}, {2, 1}, {1, 8}};
    static const uint32_t kWalls[] = {0, 1, 2, 3, 4};
    std::mt19937 gen(0x7f4300u);
    int counts[3] = {};

    for (uint32_t seed = 0; seed < 600; ++seed) {
        const int32_t tile[3] = {int32_t(gen() % 9) - 4, int32_t(gen() % 9) - 4, int32_t(gen() % 3)};
        const uint8_t *const dirs = kDirPairs[(seed >> 4) % 4];
        const bool wallBlocked = (seed % 5 == 0);
        FakePartitions parts{gPartVT};
        if (wallBlocked) {
            parts.answers = {kWalls[gen() % 5], kWalls[gen() % 5], kWalls[gen() % 5]};
        } else {
            parts.answers = {0, 2, 4};
        }
        FakeWorld world{gWorldVT, &parts};
        // Exhaustively bias kinds[0..3] to hit all 16 combinations of kind==5 vs kind!=5.
        const uint32_t mask = seed & 0xfu;
        int32_t n[4][3];
        worldmath::NeighbourTile(n[0], tile, dirs[0]);
        worldmath::NeighbourTile(n[1], tile, dirs[1]);
        worldmath::NeighbourTile(n[2], n[0], dirs[0]);
        worldmath::NeighbourTile(n[3], n[1], dirs[1]);
        for (int i = 0; i < 4; ++i) {
            const uint32_t awningIdx = ((mask >> i) & 1u) ? (14u + (gen() % 4)) : (gen() % 14u);
            world.grid[{n[i][0], n[i][1], n[i][2]}] = {1u, awningIdx};
        }

        const WallSegment segs[3] = {
            {{1.0f, 2.0f, tile[2]}, {3.0f, 4.0f, tile[2]}},
            {{5.0f, 6.0f, tile[2]}, {7.0f, 8.0f, tile[2]}},
            {{9.0f, 10.0f, tile[2]}, {11.0f, 12.0f, tile[2]}},
        };
        auto *const worldPtr = reinterpret_cast<nTSWorld::cIWorldDB *>(&world);

        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            parts.cursor = 0;
            parts.log.clear();
            world.log.clear();
            LayerVertex pts[2] = {{10.5f, 20.5f, 1}, {30.5f, 40.5f, 2}};
            const int32_t c = side == 0 ? orig(tile, dirs, segs, worldPtr, pts)
                                        : worldlot::FilterAwningCase5Corners(tile, dirs, segs, worldPtr, pts);
            PushVertices(out[side], pts, 2);
            out[side].push_back(static_cast<uint32_t>(c));
            out[side].insert(out[side].end(), world.log.begin(), world.log.end());
            out[side].insert(out[side].end(), parts.log.begin(), parts.log.end());
            if (side == 0 && c >= 0 && c <= 2) ++counts[c];
        }
        ++ctx.cases;
        if (out[0] != out[1]) {
            ctx.Fail("seed %u (mask=%u): mismatch", seed, mask);
            return;
        }
    }
    if (counts[0] < 20 || counts[1] < 50 || counts[2] < 30)
        ctx.Fail("coverage: counts=[%d,%d,%d]", counts[0], counts[1], counts[2]);
}

DIFF_TEST(WorldLot_AwningEdgeCase5, 0x7f3950)
{
    using namespace world_awning_test;
    InitPartVT();
    InitWorldVT();
    svcfx::Globals globals;

    using Fn = int32_t(__cdecl *)(const int32_t *, const uint32_t *, LayerVertex *);
    const Fn orig = ctx.Original<Fn>(0x7f3950);

    static const uint32_t kTurns[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 99};
    static const uint32_t kWalls[] = {0, 1, 2, 3, 4};
    std::mt19937 gen(0x7f3950u);
    int counts[3] = {};

    for (uint32_t seed = 0; seed < 600; ++seed) {
        const int32_t tile[3] = {int32_t(gen() % 11) - 5, int32_t(gen() % 11) - 5, int32_t(gen() % 5) - 1};
        const uint32_t turns = kTurns[seed % std::size(kTurns)];
        FakePartitions parts{gPartVT};
        parts.answers = {kWalls[gen() % 5], kWalls[gen() % 5], kWalls[gen() % 5]};
        if (seed % 3 != 0) parts.answers = {0, 2, 4};
        FakeWorld world{gWorldVT, &parts};
        FillGrid(world, tile[0], tile[1], tile[2], gen);
        globals.Set(worldsvc::kWorldDbCell, &world);

        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            parts.cursor = 0;
            parts.log.clear();
            world.log.clear();
            LayerVertex pts[2];
            std::memset(pts, 0x7e, sizeof(pts));
            const int32_t c = side == 0 ? orig(tile, &turns, pts) : worldlot::AwningEdgeCase5(tile, &turns, pts);
            PushVertices(out[side], pts, (turns == 0 || turns == 2 || turns == 4 || turns == 6) ? 2 : 0);
            out[side].push_back(static_cast<uint32_t>(c));
            out[side].insert(out[side].end(), world.log.begin(), world.log.end());
            out[side].insert(out[side].end(), parts.log.begin(), parts.log.end());
            if (side == 0 && c >= 0 && c <= 2) ++counts[c];
        }
        ++ctx.cases;
        if (out[0] != out[1]) {
            ctx.Fail("seed %u (turns=%u): mismatch", seed, turns);
            return;
        }
    }
    if (counts[0] < 30 || counts[1] < 30 || counts[2] < 30)
        ctx.Fail("coverage: counts=[%d,%d,%d]", counts[0], counts[1], counts[2]);
}
