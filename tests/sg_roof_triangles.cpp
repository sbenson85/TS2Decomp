// Differential tests for the roof triangles (src/sg/RoofTriangles.h, row LT3i): the constructors (cBasePolygon, the four
// base triangles, the four gables, the four half gables) on a 0x78-byte block of drawn bytes, and Emit with its owner
// helpers. Each compares the block's bytes, the result, every owner call in order (AddRef through the virtual base,
// the face's slots) and the reference count.
#include "difftest.h"
#include "sg/RoofTriangles.h"
#include "sg_roof_triangles_ours.h"
#include "sg_roof_triangles_fixture.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <random>
#include <vector>

namespace {

using namespace roof_tri;

constexpr int kCases = 6000;

struct Args {
    uint32_t id;
    void *owner;
    int32_t flipped;
    uint32_t xs, ys;
    int32_t column, row, first;
    Grid grid;
    uint32_t unidentified3c, mirrored;
    bool hasEdges;
    uint8_t edges[0x18];
    uint32_t count;
};

int32_t DrawCoordinate(std::mt19937 &rng, int32_t limit)
{
    switch (rng() % 16) {
    case 0: return (std::numeric_limits<int32_t>::min)();
    case 1: return (std::numeric_limits<int32_t>::min)() + 1;
    case 2: return (std::numeric_limits<int32_t>::max)();
    case 3: return static_cast<int32_t>(rng());
    case 4: return limit + static_cast<int32_t>(rng() % 5) - 2; // around the far edge
    case 5: return static_cast<int32_t>(rng() % 5);            // around the near edge (0..4)
    default: return static_cast<int32_t>(rng() % static_cast<uint32_t>(limit < 0 ? 10 : limit + 10)) - 5;
    }
}

const float *Shift(const float *p, int64_t bytes)
{
    return reinterpret_cast<const float *>(reinterpret_cast<uintptr_t>(p) + static_cast<uintptr_t>(bytes));
}

// The grid record and the cell. Half the cases hold exactly (xs - 4) * (ys - 4) heights (the clamped cell, any
// column and row); the others a different count (column and row placed so that the four corners lie in gGrid).
void DrawFreeCell(std::mt19937 &rng, Args &a, const float *begin);

void DrawCell(std::mt19937 &rng, Args &a)
{
    const float *begin = &gGrid[kGridMiddle + static_cast<int32_t>(rng() % 101) - 50];
    a.grid.begin = begin;
    if (rng() % 2 == 0) {
        const int32_t w = static_cast<int32_t>(rng() % 45) - 4, h = static_cast<int32_t>(rng() % 45) - 4;
        a.xs = static_cast<uint32_t>(w + 4);
        a.ys = static_cast<uint32_t>(h + 4);
        const int64_t bytes = static_cast<int64_t>(w) * h * 4 + (rng() % 4 == 0 ? rng() % 4 : 0);
        a.grid.end = Shift(begin, bytes);
        if (rng() % 8 == 0) { // one count off: the cell as given, near the grid
            a.grid.end = Shift(a.grid.end, rng() % 2 ? 4 : -4);
            a.column = static_cast<int32_t>(rng() % 60) - 10;
            a.row = static_cast<int32_t>(rng() % 60) - 10;
        } else {
            a.column = DrawCoordinate(rng, w);
            a.row = DrawCoordinate(rng, h);
        }
    } else {
        DrawFreeCell(rng, a, begin);
    }
}

// A cell off the clamped path, the four corners in gGrid: any row, a stride of up to 3000 either way.
void DrawFreeCell(std::mt19937 &rng, Args &a, const float *begin)
{
    const int32_t stride = rng() % 2 ? static_cast<int32_t>(rng() % 41) : static_cast<int32_t>(rng() % 6001) - 3000;
    a.xs = static_cast<uint32_t>(stride);
    a.ys = rng() % 2 ? rng() : rng() % 50;
    a.row = rng() % 2 ? static_cast<int32_t>(rng()) : static_cast<int32_t>(rng() % 50) - 10;
    const int32_t target = static_cast<int32_t>(rng() % 8001) - 4000;
    a.column = static_cast<int32_t>(static_cast<uint32_t>(target) -
                                    static_cast<uint32_t>(a.row) * static_cast<uint32_t>(stride));
    a.grid.end = Shift(begin, rng() % 2 ? static_cast<int64_t>(rng() % 20000) - 10000 : static_cast<int32_t>(rng()));
    // Kept off the clamped path (whose cell would leave gGrid at this stride).
    const int32_t count =
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(a.grid.end) - reinterpret_cast<uintptr_t>(begin)) >> 2;
    const uint32_t inner = (a.ys - 4u) * (a.xs - 4u);
    if (static_cast<int32_t>(inner) == count) a.grid.end = Shift(a.grid.end, 4);
}

Args DrawArgs(std::mt19937 &rng)
{
    Args a{};
    a.id = rng() % 2 ? rng() % 4 : rng();
    a.owner = rng() % 4 == 0 ? nullptr : static_cast<void *>(&gFace);
    a.flipped = rng() % 3 == 0 ? static_cast<int32_t>(rng()) : static_cast<int32_t>(rng() % 2);
    a.first = rng() % 2 ? static_cast<int32_t>(rng()) : static_cast<int32_t>(rng() % 5000);
    DrawCell(rng, a);
    a.unidentified3c = rng() % 2 ? 0 : rng();
    a.mirrored = rng() % 2 ? 0 : rng();
    a.hasEdges = rng() % 4 != 0;
    for (uint8_t &b : a.edges) b = static_cast<uint8_t>(rng());
    a.count = rng() % 2 ? rng() % 4 : rng();
    return a;
}

using BaseCtor = void *(__thiscall *)(void *, uint32_t, void *, int32_t, uint32_t, uint32_t, int32_t, int32_t, int32_t,
                                      const Grid *);
using GableCtor = void *(__thiscall *)(void *, uint32_t, void *, int32_t, uint32_t, uint32_t, int32_t, int32_t, int32_t,
                                       const Grid *, uint32_t, uint32_t, const void *, uint32_t);

struct Side {
    alignas(16) uint8_t block[0x78];
    void *result;
    std::vector<Call> calls;
    int32_t refs;
};

// One constructor against its original: `run(side, block, args)` calls one side's constructor on the block.
template <class Run> void RunCtor(difftest::Context &ctx, uint32_t seed, Run run)
{
    std::mt19937 rng(seed);
    InstallFace();
    FillGrid(rng);
    bool failed = false;
    for (int i = 0; i < kCases && !failed; ++i) {
        if (i % 64 == 63) FillGrid(rng);
        const Args a = DrawArgs(rng);
        Side side[2];
        for (uint8_t &b : side[0].block) b = static_cast<uint8_t>(rng());
        std::memcpy(side[1].block, side[0].block, sizeof side[0].block);
        for (int s = 0; s < 2; ++s) {
            gCalls.clear();
            gFace.base.refs = 1;
            side[s].result = run(s, side[s].block, a);
            side[s].calls = gCalls;
            side[s].refs = gFace.base.refs;
        }
        ++ctx.cases;
        const bool sameResult = (side[0].result == side[0].block) == (side[1].result == side[1].block);
        // The table word: the game's on the original side, the class's own (its vt_pairs partner) on ours.
        const size_t at = vtpair::FirstDiffBytes(side[0].block, side[1].block, sizeof side[0].block);
        if (!sameResult || side[0].calls != side[1].calls || side[0].refs != side[1].refs || at != sizeof side[0].block) {
            ctx.Fail("case %d: xs %u ys %u column %d row %d count %d owner %d: first byte differing +0x%zx, calls %zu / "
                     "%zu, refs %d / %d, result same %d",
                     i, a.xs, a.ys, a.column, a.row,
                     static_cast<int32_t>(reinterpret_cast<uintptr_t>(a.grid.end) -
                                          reinterpret_cast<uintptr_t>(a.grid.begin)) >> 2,
                     a.owner != nullptr, at, side[0].calls.size(), side[1].calls.size(), side[0].refs, side[1].refs,
                     sameResult);
            failed = true;
        }
    }
}

template <class T> void RunBase(difftest::Context &ctx, uint32_t rva, uint32_t seed)
{
    auto orig = ctx.Original<BaseCtor>(rva);
    RunCtor(ctx, seed, [&](int s, uint8_t *block, const Args &a) -> void * {
        auto *grid = reinterpret_cast<const nTSSG::tRoofHeightGrid *>(&a.grid);
        if (s == 0) return orig(block, a.id, a.owner, a.flipped, a.xs, a.ys, a.column, a.row, a.first, &a.grid);
        return ::new (block) T(a.id, static_cast<nTSSG::cIIndexedMeshBuilder *>(a.owner), a.flipped, a.xs, a.ys, a.column,
                               a.row, a.first, grid);
    });
}

template <class T> void RunGable(difftest::Context &ctx, uint32_t rva, uint32_t seed)
{
    auto orig = ctx.Original<GableCtor>(rva);
    RunCtor(ctx, seed, [&](int s, uint8_t *block, const Args &a) -> void * {
        auto *grid = reinterpret_cast<const nTSSG::tRoofHeightGrid *>(&a.grid);
        const void *edges = a.hasEdges ? a.edges : nullptr;
        if (s == 0)
            return orig(block, a.id, a.owner, a.flipped, a.xs, a.ys, a.column, a.row, a.first, &a.grid, a.unidentified3c,
                        a.mirrored, edges, a.count);
        return ::new (block) T(a.id, static_cast<nTSSG::cIIndexedMeshBuilder *>(a.owner), a.flipped, a.xs, a.ys, a.column,
                               a.row, a.first, grid, a.unidentified3c, a.mirrored,
                               static_cast<const nTSSG::tTriangleEdge *>(edges), a.count);
    });
}

// The half hipped constructors (lane 261117f): the gable's arguments with the two rise bytes after the heights, each
// drawn with junk upper bits (only the low byte is stored).
using HalfHippedCtor = void *(__thiscall *)(void *, uint32_t, void *, int32_t, uint32_t, uint32_t, int32_t, int32_t,
                                            int32_t, const Grid *, uint32_t, uint32_t, uint32_t, uint32_t, const void *,
                                            uint32_t);

template <class T> void RunHalfHipped(difftest::Context &ctx, uint32_t rva, uint32_t seed)
{
    auto orig = ctx.Original<HalfHippedCtor>(rva);
    std::mt19937 rises(seed ^ 0x5a5a5a5au);
    RunCtor(ctx, seed, [&](int s, uint8_t *block, const Args &a) -> void * {
        static uint32_t risesX, risesY;
        if (s == 0) {
            risesX = rises() % 3 == 0 ? rises() : rises() % 2;
            risesY = rises() % 3 == 0 ? rises() : rises() % 2;
        }
        auto *grid = reinterpret_cast<const nTSSG::tRoofHeightGrid *>(&a.grid);
        const void *edges = a.hasEdges ? a.edges : nullptr;
        if (s == 0)
            return orig(block, a.id, a.owner, a.flipped, a.xs, a.ys, a.column, a.row, a.first, &a.grid, risesX, risesY,
                        a.unidentified3c, a.mirrored, edges, a.count);
        return ::new (block) T(a.id, static_cast<nTSSG::cIIndexedMeshBuilder *>(a.owner), a.flipped, a.xs, a.ys, a.column,
                               a.row, a.first, grid, risesX, risesY, a.unidentified3c, a.mirrored,
                               static_cast<const nTSSG::tTriangleEdge *>(edges), a.count);
    });
}

} // namespace

DIFF_TEST(RoofTriangle_EvenFirstHipped_Construct, 0x412b90)
{
    RunGable<nTSSG::cEvenTriangleFirstHipped>(ctx, 0x412b90, 0x5254001a);
}
DIFF_TEST(RoofTriangle_EvenSecondHipped_Construct, 0x412da0)
{
    RunGable<nTSSG::cEvenTriangleSecondHipped>(ctx, 0x412da0, 0x5254001b);
}
DIFF_TEST(RoofTriangle_OddFirstHipped_Construct, 0x412fb0)
{
    RunGable<nTSSG::cOddTriangleFirstHipped>(ctx, 0x412fb0, 0x5254001c);
}
DIFF_TEST(RoofTriangle_OddSecondHipped_Construct, 0x4131c0)
{
    RunGable<nTSSG::cOddTriangleSecondHipped>(ctx, 0x4131c0, 0x5254001d);
}

// The mansard triangles (lane 261126ad): the hipped constructor, then their own vtable.
DIFF_TEST(RoofTriangle_EvenFirstMansard_Construct, 0x412be0)
{
    RunGable<nTSSG::cEvenTriangleFirstMansard>(ctx, 0x412be0, 0x5254003a);
}
DIFF_TEST(RoofTriangle_EvenSecondMansard_Construct, 0x412df0)
{
    RunGable<nTSSG::cEvenTriangleSecondMansard>(ctx, 0x412df0, 0x5254003b);
}
DIFF_TEST(RoofTriangle_OddFirstMansard_Construct, 0x413000)
{
    RunGable<nTSSG::cOddTriangleFirstMansard>(ctx, 0x413000, 0x5254003c);
}
DIFF_TEST(RoofTriangle_OddSecondMansard_Construct, 0x413210)
{
    RunGable<nTSSG::cOddTriangleSecondMansard>(ctx, 0x413210, 0x5254003d);
}

DIFF_TEST(RoofTriangle_EvenFirstHalfHipped_Construct, 0x412b30)
{
    RunHalfHipped<nTSSG::cEvenTriangleFirstHalfHipped>(ctx, 0x412b30, 0x5254002a);
}
DIFF_TEST(RoofTriangle_EvenSecondHalfHipped_Construct, 0x412d40)
{
    RunHalfHipped<nTSSG::cEvenTriangleSecondHalfHipped>(ctx, 0x412d40, 0x5254002b);
}
DIFF_TEST(RoofTriangle_OddFirstHalfHipped_Construct, 0x412f50)
{
    RunHalfHipped<nTSSG::cOddTriangleFirstHalfHipped>(ctx, 0x412f50, 0x5254002c);
}
DIFF_TEST(RoofTriangle_OddSecondHalfHipped_Construct, 0x413160)
{
    RunHalfHipped<nTSSG::cOddTriangleSecondHalfHipped>(ctx, 0x413160, 0x5254002d);
}

namespace {

// cBasePolygon is abstract: ours runs under a probe whose second (empty) base copies the block as the polygon's
// constructor left it, before the probe stores its own table; the test then puts that copy back in the block.
uint8_t gPolygonBlock[0x78];

struct PolygonCapture {
    explicit PolygonCapture(const void *polygon) { std::memcpy(gPolygonBlock, polygon, sizeof gPolygonBlock); }
};

struct PolygonProbe : nTSSG::cBasePolygon, PolygonCapture {
    PolygonProbe(uint32_t id, nTSSG::cIIndexedMeshBuilder *owner)
        : cBasePolygon(id, owner), PolygonCapture(static_cast<const nTSSG::cBasePolygon *>(this))
    {
    }
    void AddPositionIndices() override {}
    void AddTexCoordIndices() override {}
};

} // namespace

DIFF_TEST(RoofTriangle_Polygon_Construct, 0x4129e0)
{
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t, void *)>(0x4129e0);
    RunCtor(ctx, 0x52540001, [&](int s, uint8_t *block, const Args &a) -> void * {
        if (s == 0) return orig(block, a.id, a.owner);
        void *result = ::new (block) PolygonProbe(a.id, static_cast<nTSSG::cIIndexedMeshBuilder *>(a.owner));
        std::memcpy(block, gPolygonBlock, sizeof gPolygonBlock);
        return result;
    });
}

DIFF_TEST(RoofTriangle_EvenFirst_Construct, 0x4125a0)
{
    RunBase<nTSSG::cBaseEvenTriangleFirst>(ctx, 0x4125a0, 0x52540002);
}
DIFF_TEST(RoofTriangle_EvenSecond_Construct, 0x4126b0)
{
    RunBase<nTSSG::cBaseEvenTriangleSecond>(ctx, 0x4126b0, 0x52540003);
}
DIFF_TEST(RoofTriangle_OddFirst_Construct, 0x4127c0)
{
    RunBase<nTSSG::cBaseOddTriangleFirst>(ctx, 0x4127c0, 0x52540004);
}
DIFF_TEST(RoofTriangle_OddSecond_Construct, 0x4128d0)
{
    RunBase<nTSSG::cBaseOddTriangleSecond>(ctx, 0x4128d0, 0x52540005);
}

DIFF_TEST(RoofTriangle_EvenFirstGable_Construct, 0x412a20)
{
    RunGable<nTSSG::cEvenTriangleFirstGable>(ctx, 0x412a20, 0x52540006);
}
DIFF_TEST(RoofTriangle_EvenSecondGable_Construct, 0x412c30)
{
    RunGable<nTSSG::cEvenTriangleSecondGable>(ctx, 0x412c30, 0x52540007);
}
DIFF_TEST(RoofTriangle_OddFirstGable_Construct, 0x412e40)
{
    RunGable<nTSSG::cOddTriangleFirstGable>(ctx, 0x412e40, 0x52540008);
}
DIFF_TEST(RoofTriangle_OddSecondGable_Construct, 0x413050)
{
    RunGable<nTSSG::cOddTriangleSecondGable>(ctx, 0x413050, 0x52540009);
}

DIFF_TEST(RoofTriangle_EvenFirstHalfGable_Construct, 0x412ae0)
{
    RunGable<nTSSG::cEvenTriangleFirstHalfGable>(ctx, 0x412ae0, 0x5254000a);
}
DIFF_TEST(RoofTriangle_EvenSecondHalfGable_Construct, 0x412cf0)
{
    RunGable<nTSSG::cEvenTriangleSecondHalfGable>(ctx, 0x412cf0, 0x5254000b);
}
DIFF_TEST(RoofTriangle_OddFirstHalfGable_Construct, 0x412f00)
{
    RunGable<nTSSG::cOddTriangleFirstHalfGable>(ctx, 0x412f00, 0x5254000c);
}
DIFF_TEST(RoofTriangle_OddSecondHalfGable_Construct, 0x413110)
{
    RunGable<nTSSG::cOddTriangleSecondHalfGable>(ctx, 0x413110, 0x5254000d);
}

namespace {

// Emit and its helpers on a block of drawn bytes: the owner the face or null; the vtable the logging one, or (with the
// face) one of the base triangles' own (the image's slots 0-2, which hand the corners to the face).
void RunEmit(difftest::Context &ctx, uint32_t rva, uint32_t seed, void (nTSSG::cRoofTriangle::*member)())
{
    std::mt19937 rng(seed);
    InstallFace();
    InstallTriangle();
    auto orig = ctx.Original<void(__thiscall *)(void *)>(rva);
    const uint32_t kBaseVTables[4] = {0xdc25d4, 0xdc263c, 0xdc26a4, 0xdc270c};
    bool failed = false;
    for (int i = 0; i < kCases && !failed; ++i) {
        Side side[2];
        for (uint8_t &b : side[0].block) b = static_cast<uint8_t>(rng());
        const bool real = rng() % 2 == 0;
        void *owner = real || rng() % 3 != 0 ? static_cast<void *>(&gFace) : nullptr;
        const void *vtable = real ? ctx.Original<const void *>(kBaseVTables[rng() % 4]) : gTriangleVT;
        std::memcpy(side[0].block, &vtable, 4);
        std::memcpy(side[0].block + 8, &owner, 4);
        if (rng() % 2) std::memset(side[0].block + 0xc, 0, 4); // flipped 0 half the time
        if (rng() % 2) std::memset(side[0].block + 4, 0, 4);   // id 0 half the time
        std::memcpy(side[1].block, side[0].block, sizeof side[0].block);
        for (int s = 0; s < 2; ++s) {
            gCalls.clear();
            gFace.base.refs = 1;
            if (s == 0)
                orig(side[s].block);
            else
                (reinterpret_cast<nTSSG::cRoofTriangle *>(side[s].block)->*member)();
            side[s].calls = gCalls;
            side[s].refs = gFace.base.refs;
        }
        ++ctx.cases;
        // The receivers: the blocks differ per side, so a call on a block is compared by its offset in it.
        for (int s = 0; s < 2; ++s)
            for (Call &c : side[s].calls)
                if (c.self == side[s].block) c.self = nullptr;
        if (side[0].calls != side[1].calls || side[0].refs != side[1].refs ||
            std::memcmp(side[0].block, side[1].block, sizeof side[0].block) != 0) {
            ctx.Fail("case %d: real vtable %d owner %d: calls %zu / %zu, refs %d / %d", i, real, owner != nullptr,
                     side[0].calls.size(), side[1].calls.size(), side[0].refs, side[1].refs);
            failed = true;
        }
    }
}

} // namespace

DIFF_TEST(RoofTriangle_Emit, 0x413510)
{
    RunEmit(ctx, 0x413510, 0x5254000e, &nTSSG::cBasePolygon::Emit);
}
DIFF_TEST(RoofTriangle_BeginGroup, 0x413e20)
{
    RunEmit(ctx, 0x413e20, 0x5254000f, &nTSSG::cRoofTriangle::BeginGroup);
}
DIFF_TEST(RoofTriangle_EndGroup, 0x4145e0)
{
    RunEmit(ctx, 0x4145e0, 0x52540010, &nTSSG::cRoofTriangle::EndGroup);
}

// The snow triangles (lane 261117j): the base constructor, then their own vtable.
DIFF_TEST(RoofTriangle_SnowEvenFirst_Construct, 0x413260)
{
    RunBase<nTSSG::cSnowEvenTriangleFirst>(ctx, 0x413260, 0x5254003a);
}
DIFF_TEST(RoofTriangle_SnowEvenSecond_Construct, 0x4132a0)
{
    RunBase<nTSSG::cSnowEvenTriangleSecond>(ctx, 0x4132a0, 0x5254003b);
}
DIFF_TEST(RoofTriangle_SnowOddFirst_Construct, 0x4132e0)
{
    RunBase<nTSSG::cSnowOddTriangleFirst>(ctx, 0x4132e0, 0x5254003c);
}
DIFF_TEST(RoofTriangle_SnowOddSecond_Construct, 0x413320)
{
    RunBase<nTSSG::cSnowOddTriangleSecond>(ctx, 0x413320, 0x5254003d);
}
