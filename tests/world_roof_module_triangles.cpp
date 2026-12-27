// Differential tests for the roof module's triangles (src/world/RoofModuleTriangles.h, lane 261215h).
//
// A slot's body is run on every class of the family whose game vtable holds it, at that slot: the original on a block
// of drawn bytes carrying the game's vtable, ours on the same bytes carrying the vtable our compiler made for the
// class, each called through the vtable (ours every other time through the hook table's replacement for the body, as the
// game enters it). So the slots a body calls are the original's on one side and ours on the other. Compared: the result, the object's bytes, the calls on the owner (a fake mesh builder,
// tests/sg_roof_triangles_fixture.h) and its reference count.
//
// Narrowed to what the builders (0x7a5968, 0x7a5d29, 0x7a6422) make: the flags are bools, the owner is there, and where
// a body reads the height grid the cell lies inside it. A face normal worked out from NaN heights may be another NaN.
#include "difftest.h"
#include "hook/hooks.h"
#include "sg_roof_triangles_fixture.h"
#include "vt_pairs.h"
#include "world/RoofModuleTriangles.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <random>
#include <utility>
#include <vector>

#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cBaseEvenTriangleFirst_vftable=" \
                        "??_7cBaseEvenTriangleFirst@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cBaseEvenTriangleSecond_vftable=" \
                        "??_7cBaseEvenTriangleSecond@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cBaseOddTriangleFirst_vftable=" \
                        "??_7cBaseOddTriangleFirst@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cBaseOddTriangleSecond_vftable=" \
                        "??_7cBaseOddTriangleSecond@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cEvenTriangleFirstGable_vftable=" \
                        "??_7?$tTriangleGable@VcBaseEvenTriangleFirst@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cEvenTriangleSecondGable_vftable=" \
                        "??_7?$tTriangleGable@VcBaseEvenTriangleSecond@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cOddTriangleFirstGable_vftable=" \
                        "??_7?$tTriangleGable@VcBaseOddTriangleFirst@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cOddTriangleSecondGable_vftable=" \
                        "??_7?$tTriangleGable@VcBaseOddTriangleSecond@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cEvenTriangleFirstHipped_vftable=" \
                        "??_7?$tTriangleHipped@VcBaseEvenTriangleFirst@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cEvenTriangleSecondHipped_vftable=" \
                        "??_7?$tTriangleHipped@VcBaseEvenTriangleSecond@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cOddTriangleFirstHipped_vftable=" \
                        "??_7?$tTriangleHipped@VcBaseOddTriangleFirst@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cOddTriangleSecondHipped_vftable=" \
                        "??_7?$tTriangleHipped@VcBaseOddTriangleSecond@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cEvenTriangleFirstMansard_vftable=" \
                        "??_7?$tTriangleMansard@VcBaseEvenTriangleFirst@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cEvenTriangleSecondMansard_vftable=" \
                        "??_7?$tTriangleMansard@VcBaseEvenTriangleSecond@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cOddTriangleFirstMansard_vftable=" \
                        "??_7?$tTriangleMansard@VcBaseOddTriangleFirst@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cOddTriangleSecondMansard_vftable=" \
                        "??_7?$tTriangleMansard@VcBaseOddTriangleSecond@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cEvenTriangleFirstHalfGable_vftable=" \
                        "??_7?$tTriangleHalfGable@VcBaseEvenTriangleFirst@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cEvenTriangleSecondHalfGable_vftable=" \
                        "??_7?$tTriangleHalfGable@VcBaseEvenTriangleSecond@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cOddTriangleFirstHalfGable_vftable=" \
                        "??_7?$tTriangleHalfGable@VcBaseOddTriangleFirst@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cOddTriangleSecondHalfGable_vftable=" \
                        "??_7?$tTriangleHalfGable@VcBaseOddTriangleSecond@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cEvenTriangleFirstHalfHipped_vftable=" \
                        "??_7?$tTriangleHalfHipped@VcBaseEvenTriangleFirst@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cEvenTriangleSecondHalfHipped_vftable=" \
                        "??_7?$tTriangleHalfHipped@VcBaseEvenTriangleSecond@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cOddTriangleFirstHalfHipped_vftable=" \
                        "??_7?$tTriangleHalfHipped@VcBaseOddTriangleFirst@nTSRoofModule@@@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nTSRoofModule_cOddTriangleSecondHalfHipped_vftable=" \
                        "??_7?$tTriangleHalfHipped@VcBaseOddTriangleSecond@nTSRoofModule@@@nTSRoofModule@@6B@")

extern "C" const uint8_t ts2_nTSRoofModule_cBaseEvenTriangleFirst_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cBaseEvenTriangleSecond_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cBaseOddTriangleFirst_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cBaseOddTriangleSecond_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cEvenTriangleFirstGable_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cEvenTriangleSecondGable_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cOddTriangleFirstGable_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cOddTriangleSecondGable_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cEvenTriangleFirstHipped_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cEvenTriangleSecondHipped_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cOddTriangleFirstHipped_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cOddTriangleSecondHipped_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cEvenTriangleFirstMansard_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cEvenTriangleSecondMansard_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cOddTriangleFirstMansard_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cOddTriangleSecondMansard_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cEvenTriangleFirstHalfGable_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cEvenTriangleSecondHalfGable_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cOddTriangleFirstHalfGable_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cOddTriangleSecondHalfGable_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cEvenTriangleFirstHalfHipped_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cEvenTriangleSecondHalfHipped_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cOddTriangleFirstHalfHipped_vftable;
extern "C" const uint8_t ts2_nTSRoofModule_cOddTriangleSecondHalfHipped_vftable;

namespace {

using namespace nTSRoofModule;
using roof_tri::Call;
using roof_tri::DrawFacing;
using roof_tri::DrawHeight;
using roof_tri::DrawSize;
using roof_tri::gCalls;
using roof_tri::gFace;

// cBasePolygon's own table (it is abstract): read in the constructor of a second base, which runs after cBasePolygon's
// and before the probe's own table is stored.
const void *BasePolygonVTable()
{
    static const void *const table = [] {
        struct Capture {
            explicit Capture(const void *polygon) { std::memcpy(&word, polygon, sizeof(word)); }
            const void *word;
        };
        struct Probe : cBasePolygon, Capture {
            Probe() : cBasePolygon(0, nullptr), Capture(static_cast<const cBasePolygon *>(this)) {}
            void AddPositionIndices() override {}
            void AddTexCoordIndices() override {}
        };
        return Probe().word;
    }();
    return table;
}

const vtpair::Entry kPairs[] = {
    {"nTSRoofModule::cBasePolygon", 0xdfe830u, &BasePolygonVTable},
    {"nTSRoofModule::cBaseEvenTriangleFirst", 0xdfe83cu,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cBaseEvenTriangleFirst_vftable); }},
    {"nTSRoofModule::cBaseEvenTriangleSecond", 0xdfe874u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cBaseEvenTriangleSecond_vftable); }},
    {"nTSRoofModule::cBaseOddTriangleFirst", 0xdfe8acu,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cBaseOddTriangleFirst_vftable); }},
    {"nTSRoofModule::cBaseOddTriangleSecond", 0xdfe8e4u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cBaseOddTriangleSecond_vftable); }},
    {"nTSRoofModule::cEvenTriangleFirstGable", 0xdfe848u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cEvenTriangleFirstGable_vftable); }},
    {"nTSRoofModule::cEvenTriangleSecondGable", 0xdfe880u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cEvenTriangleSecondGable_vftable); }},
    {"nTSRoofModule::cOddTriangleFirstGable", 0xdfe8b8u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cOddTriangleFirstGable_vftable); }},
    {"nTSRoofModule::cOddTriangleSecondGable", 0xdfe8f0u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cOddTriangleSecondGable_vftable); }},
    {"nTSRoofModule::cEvenTriangleFirstHipped", 0xdfe91cu,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cEvenTriangleFirstHipped_vftable); }},
    {"nTSRoofModule::cEvenTriangleSecondHipped", 0xdfe954u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cEvenTriangleSecondHipped_vftable); }},
    {"nTSRoofModule::cOddTriangleFirstHipped", 0xdfe98cu,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cOddTriangleFirstHipped_vftable); }},
    {"nTSRoofModule::cOddTriangleSecondHipped", 0xdfe9c4u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cOddTriangleSecondHipped_vftable); }},
    {"nTSRoofModule::cEvenTriangleFirstMansard", 0xdfe9fcu,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cEvenTriangleFirstMansard_vftable); }},
    {"nTSRoofModule::cEvenTriangleSecondMansard", 0xdfea34u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cEvenTriangleSecondMansard_vftable); }},
    {"nTSRoofModule::cOddTriangleFirstMansard", 0xdfea6cu,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cOddTriangleFirstMansard_vftable); }},
    {"nTSRoofModule::cOddTriangleSecondMansard", 0xdfeaa4u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cOddTriangleSecondMansard_vftable); }},
    {"nTSRoofModule::cEvenTriangleFirstHalfGable", 0xdfeadcu,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cEvenTriangleFirstHalfGable_vftable); }},
    {"nTSRoofModule::cEvenTriangleSecondHalfGable", 0xdfeb08u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cEvenTriangleSecondHalfGable_vftable); }},
    {"nTSRoofModule::cOddTriangleFirstHalfGable", 0xdfeb34u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cOddTriangleFirstHalfGable_vftable); }},
    {"nTSRoofModule::cOddTriangleSecondHalfGable", 0xdfeb60u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cOddTriangleSecondHalfGable_vftable); }},
    {"nTSRoofModule::cEvenTriangleFirstHalfHipped", 0xdfeb8cu,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cEvenTriangleFirstHalfHipped_vftable); }},
    {"nTSRoofModule::cEvenTriangleSecondHalfHipped", 0xdfebc4u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cEvenTriangleSecondHalfHipped_vftable); }},
    {"nTSRoofModule::cOddTriangleFirstHalfHipped", 0xdfebfcu,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cOddTriangleFirstHalfHipped_vftable); }},
    {"nTSRoofModule::cOddTriangleSecondHalfHipped", 0xdfec34u,
     [] { return static_cast<const void *>(&ts2_nTSRoofModule_cOddTriangleSecondHalfHipped_vftable); }},
};
REGISTER_VT_PAIRS(kPairs);

const void *OurVTable(uint32_t gameRva)
{
    for (const vtpair::Entry &pair : kPairs)
        if (pair.gameRva == gameRva) return pair.ours();
    return nullptr;
}

// ---- the family ----

template <class T> constexpr int kSlotCount = 10;
template <class Base> constexpr int kSlotCount<tTriangleHipped<Base>> = 13;
template <class Base> constexpr int kSlotCount<tTriangleHalfHipped<Base>> = 13;
template <class Base> constexpr int kSlotCount<tTriangleMansard<Base>> = 13;

// visit(a null T *, the RVA of T's game vtable) for each of the twenty concrete classes.
template <class Visit> void ForEachClass(Visit visit)
{
    visit(static_cast<cEvenTriangleFirstGable *>(nullptr), 0xdfe848u);
    visit(static_cast<cEvenTriangleSecondGable *>(nullptr), 0xdfe880u);
    visit(static_cast<cOddTriangleFirstGable *>(nullptr), 0xdfe8b8u);
    visit(static_cast<cOddTriangleSecondGable *>(nullptr), 0xdfe8f0u);
    visit(static_cast<cEvenTriangleFirstHipped *>(nullptr), 0xdfe91cu);
    visit(static_cast<cEvenTriangleSecondHipped *>(nullptr), 0xdfe954u);
    visit(static_cast<cOddTriangleFirstHipped *>(nullptr), 0xdfe98cu);
    visit(static_cast<cOddTriangleSecondHipped *>(nullptr), 0xdfe9c4u);
    visit(static_cast<cEvenTriangleFirstMansard *>(nullptr), 0xdfe9fcu);
    visit(static_cast<cEvenTriangleSecondMansard *>(nullptr), 0xdfea34u);
    visit(static_cast<cOddTriangleFirstMansard *>(nullptr), 0xdfea6cu);
    visit(static_cast<cOddTriangleSecondMansard *>(nullptr), 0xdfeaa4u);
    visit(static_cast<cEvenTriangleFirstHalfGable *>(nullptr), 0xdfeadcu);
    visit(static_cast<cEvenTriangleSecondHalfGable *>(nullptr), 0xdfeb08u);
    visit(static_cast<cOddTriangleFirstHalfGable *>(nullptr), 0xdfeb34u);
    visit(static_cast<cOddTriangleSecondHalfGable *>(nullptr), 0xdfeb60u);
    visit(static_cast<cEvenTriangleFirstHalfHipped *>(nullptr), 0xdfeb8cu);
    visit(static_cast<cEvenTriangleSecondHalfHipped *>(nullptr), 0xdfebc4u);
    visit(static_cast<cOddTriangleFirstHalfHipped *>(nullptr), 0xdfebfcu);
    visit(static_cast<cOddTriangleSecondHalfHipped *>(nullptr), 0xdfec34u);
}

// ---- the objects ----

constexpr size_t kBlockSize = 0x60; // the half hipped triangles' size, the largest

struct Block {
    alignas(8) uint8_t bytes[kBlockSize];

    template <class V> void Put(size_t at, const V &value) { std::memcpy(bytes + at, &value, sizeof value); }
};

struct Side {
    Block block;
    uint32_t result = 0;
    std::vector<Call> calls;
    int32_t refs = 0;
};

bool Coin(std::mt19937 &rng, unsigned oneIn = 2) { return rng() % oneIn == 0; }

// A cell of a small grid, often on one of the lines that leave the grid's corners at 45 degrees, its heights near one
// of the values the spans give for the grid (so that none, some or all of the corners reach the ridge).
tRoofCell DrawCell(std::mt19937 &rng, std::vector<float> &heights)
{
    tRoofCell cell{};
    cell.id = rng();
    cell.owner = reinterpret_cast<cIIndexedMeshBuilder *>(&gFace);
    cell.flipped = Coin(rng, 3) ? static_cast<int32_t>(rng()) : static_cast<int32_t>(rng() % 2);
    cell.columns = 2 + rng() % 24;
    cell.rows = 2 + rng() % 24;
    cell.column = rng() % (cell.columns - 1);
    cell.row = rng() % (cell.rows - 1);
    const uint32_t fromLine = rng() % 3 - 1; // -1, 0 or 1
    const uint32_t onLine = Coin(rng) ? cell.column + fromLine : cell.rows - 1 - cell.column + fromLine;
    if (!Coin(rng, 4) && onLine < cell.rows - 1) cell.row = onLine;
    cell.firstVertex = rng();

    const uint32_t halfLess = std::min(cell.columns / 2, cell.rows / 2);
    const uint32_t halfMore = std::max(cell.columns / 2, cell.rows / 2);
    const uint32_t depth = std::min(cell.columns, cell.rows) - 1;
    const float spans[] = {static_cast<float>(halfLess), static_cast<float>(halfMore), static_cast<float>(depth),
                           static_cast<float>(std::min(halfMore, depth)),
                           static_cast<float>(std::min(static_cast<int32_t>(halfLess) - 1, 6))};
    const float span = spans[rng() % 5];
    const uint32_t bias = rng() % 4; // how many of the corners are put at the ridge for certain, roughly
    const auto height = [&]() -> float {
        if (rng() % 4 < bias) return Coin(rng, 4) ? span + 1.0f : span;
        switch (rng() % 6) {
        case 0: return std::nextafter(span, -1.0e9f);
        case 1: return std::nextafter(span, 1.0e9f);
        case 2: return span - 1.0f;
        case 3: return 0.0f;
        case 4: return DrawHeight(rng);
        default: return static_cast<float>(rng() % 12);
        }
    };
    heights.assign(static_cast<size_t>(cell.columns) * cell.rows, 0.0f);
    for (float &h : heights) h = height();
    cell.heights = &heights;
    return cell;
}

// The fields common to the classes, over drawn bytes.
void DrawTriangle(std::mt19937 &rng, Block &block, const tRoofCell &cell)
{
    for (uint8_t &byte : block.bytes) byte = static_cast<uint8_t>(rng());
    block.Put(4, cell); // +4..+0x27: the members follow the cell's order
    for (size_t at : {0x28u, 0x2cu, 0x30u, 0x50u, 0x54u, 0x58u}) block.Put(at, DrawFacing(rng));
    if (Coin(rng)) block.Put(0x34, static_cast<uint32_t>(rng() % 0x64));
    for (size_t at : {0x38u, 0x40u, 0x42u, 0x5cu, 0x5du}) block.Put(at, static_cast<uint8_t>(rng() % 2));
    if (!Coin(rng, 4)) block.Put(0x3c, static_cast<uint32_t>(rng() % 2));
}

// Where two blocks differ from `from` on; the block's size when nowhere.
size_t FirstDifference(const Block &a, const Block &b, size_t from, size_t to = kBlockSize)
{
    size_t at = from;
    while (at < to && a.bytes[at] == b.bytes[at]) ++at;
    return at;
}

bool SameEffects(difftest::Context &ctx, int i, const char *what, uint32_t rva, const Side (&side)[2])
{
    ++ctx.cases;
    const size_t at = FirstDifference(side[0].block, side[1].block, 4);
    if (side[0].result == side[1].result && side[0].calls == side[1].calls && side[0].refs == side[1].refs &&
        at == kBlockSize)
        return true;
    ctx.Fail("case %d, %s 0x%x: result %x / %x, first byte differing +0x%zx, calls %zu / %zu, refs %d / %d", i, what,
             rva, side[0].result, side[1].result, at, side[0].calls.size(), side[1].calls.size(), side[0].refs,
             side[1].refs);
    return false;
}

// What the hook table installs over `body`, an address in the original image; null when it isn't hooked.
void *HookReplacement(difftest::Context &ctx, const void *body)
{
    for (const HookSpec *hook : RegisteredHooks())
        if (ctx.Original<const void *>(hook->rva) == body) return hook->replacement;
    return nullptr;
}

// Calls a body of slot kSlot on the object in the block.
template <int kSlot> uint32_t CallSlot(void *body, Block &block, const float (&normal)[3])
{
    if constexpr (kSlot == 2) {
        reinterpret_cast<void(__fastcall *)(void *, void *, float, float, float)>(body)(block.bytes, nullptr, normal[0],
                                                                                      normal[1], normal[2]);
        return 0;
    } else if constexpr (kSlot == 8 || kSlot == 10) {
        return reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(body)(block.bytes, nullptr);
    } else if constexpr (kSlot == 9) {
        return roof_tri::Bits(reinterpret_cast<float(__fastcall *)(void *, void *)>(body)(block.bytes, nullptr));
    } else {
        reinterpret_cast<void(__fastcall *)(void *, void *)>(body)(block.bytes, nullptr);
        return 0;
    }
}

template <int kSlot> bool RunSlot(difftest::Context &ctx, std::mt19937 &rng, uint32_t tableRva)
{
    constexpr int kCases = 2500;
    std::vector<float> heights;
    void *const *const tables[2] = {ctx.Original<void *const *>(tableRva),
                                    static_cast<void *const *>(OurVTable(tableRva))};
    void *const replacement = HookReplacement(ctx, tables[0][kSlot]);
    if (!replacement) {
        ctx.Fail("vtable 0x%x: the body of slot %d is not hooked", tableRva, kSlot);
        return false;
    }
    for (int i = 0; i < kCases; ++i) {
        tRoofCell cell = DrawCell(rng, heights);
        // The bodies that read no height take any grid.
        const bool readsHeights = kSlot == 1 || kSlot == 3 || kSlot == 8 || kSlot == 11 || kSlot == 12;
        if (!readsHeights && Coin(rng)) {
            cell.columns = DrawSize(rng);
            cell.rows = DrawSize(rng);
            cell.column = DrawSize(rng);
            cell.row = Coin(rng) ? cell.column : DrawSize(rng);
        }
        Side side[2];
        DrawTriangle(rng, side[0].block, cell);
        side[1].block = side[0].block;
        const float normal[3] = {DrawHeight(rng), DrawHeight(rng), DrawHeight(rng)};
        for (int s = 0; s < 2; ++s) {
            side[s].block.Put(0, tables[s]);
            gCalls.clear();
            gFace.base.refs = 1;
            void *const body = s == 1 && i % 2 != 0 ? replacement : tables[s][kSlot];
            side[s].result = CallSlot<kSlot>(body, side[s].block, normal);
            side[s].calls = gCalls;
            side[s].refs = gFace.base.refs;
        }
        if (!SameEffects(ctx, i, "vtable", tableRva, side)) return false;
    }
    return true;
}

// The body at `rva`, on every class and at every slot that holds it.
void RunBody(difftest::Context &ctx, uint32_t rva)
{
    std::mt19937 rng(rva);
    roof_tri::InstallFace();
    const void *const body = ctx.Original<const void *>(rva);
    int uses = 0;
    bool same = true;
    ForEachClass([&]<class T>(T *, uint32_t tableRva) {
        const void *const *const table = ctx.Original<const void *const *>(tableRva);
        [&]<int... kSlots>(std::integer_sequence<int, kSlots...>) {
            ((same = same && (table[kSlots] != body || (++uses, RunSlot<kSlots>(ctx, rng, tableRva)))), ...);
        }(std::make_integer_sequence<int, kSlotCount<T>>{});
    });
    if (uses == 0) ctx.Fail("no vtable of the family holds 0x%x", rva);
}

// ---- construction ----

// Floats as bits, every NaN alike.
void UnifyNaN(Block &block, size_t at)
{
    float value;
    std::memcpy(&value, block.bytes + at, sizeof value);
    if (std::isnan(value)) block.Put(at, 0x7fc00000u);
}

// `construct(side, memory, cell)` on drawn memory; `size` bytes compared, the vtable word against `tableRva`'s.
template <class Construct>
void RunConstructor(difftest::Context &ctx, uint32_t seed, uint32_t tableRva, size_t size, Construct construct)
{
    std::mt19937 rng(seed);
    roof_tri::InstallFace();
    std::vector<float> heights;
    for (int i = 0; i < 6000; ++i) {
        tRoofCell cell = DrawCell(rng, heights);
        if (Coin(rng, 3))
            for (float &h : heights) h = DrawHeight(rng);
        if (Coin(rng, 8)) cell.owner = nullptr;
        Side side[2];
        for (uint8_t &byte : side[0].block.bytes) byte = static_cast<uint8_t>(rng());
        side[1].block = side[0].block;
        const uint32_t drawn = rng();
        for (int s = 0; s < 2; ++s) {
            gCalls.clear();
            gFace.base.refs = 1;
            const void *made = construct(s, side[s].block.bytes, cell, drawn);
            side[s].result = made == side[s].block.bytes;
            side[s].calls = gCalls;
            side[s].refs = gFace.base.refs;
        }
        const void *const tables[2] = {ctx.Original<const void *>(tableRva), OurVTable(tableRva)};
        for (int s = 0; s < 2; ++s) {
            const void *word;
            std::memcpy(&word, side[s].block.bytes, sizeof word);
            if (size == kBlockSize && word != tables[s])
                return ctx.Fail("case %d: side %d stores vtable %p", i, s, word);
            for (size_t at : {0x28u, 0x2cu, 0x30u, 0x50u, 0x54u, 0x58u}) UnifyNaN(side[s].block, at);
            std::memset(side[s].block.bytes + size, 0, kBlockSize - size);
        }
        if (!SameEffects(ctx, i, "constructor of", tableRva, side)) return;
    }
}

template <class T> struct Constructor {
    using Fn = T *(__fastcall *)(void *, void *, tRoofCell, uint32_t, bool, bool);
    static constexpr Fn kOurs = &RoofModuleGableAdapters<T>::Construct;
    static T *Call(Fn fn, void *memory, const tRoofCell &cell, uint32_t variant, uint32_t flags)
    {
        return fn(memory, nullptr, cell, variant, flags & 1, flags & 2);
    }
};
template <class T> struct HippedConstructor {
    using Fn = T *(__fastcall *)(void *, void *, tRoofCell, uint32_t, bool);
    static constexpr Fn kOurs = &RoofModuleHippedAdapters<T>::Construct;
    static T *Call(Fn fn, void *memory, const tRoofCell &cell, uint32_t variant, uint32_t flags)
    {
        return fn(memory, nullptr, cell, variant, flags & 1);
    }
};
template <class Base> struct Constructor<tTriangleHalfGable<Base>> : HippedConstructor<tTriangleHalfGable<Base>> {};
template <class Base> struct Constructor<tTriangleHipped<Base>> : HippedConstructor<tTriangleHipped<Base>> {};
template <class Base> struct Constructor<tTriangleMansard<Base>> : HippedConstructor<tTriangleMansard<Base>> {};
template <class Base> struct Constructor<tTriangleHalfHipped<Base>> {
    using T = tTriangleHalfHipped<Base>;
    using Fn = T *(__fastcall *)(void *, void *, tRoofCell, bool, bool, uint32_t, bool);
    static constexpr Fn kOurs = &RoofModuleHalfHippedAdapters<T>::Construct;
    static T *Call(Fn fn, void *memory, const tRoofCell &cell, uint32_t variant, uint32_t flags)
    {
        return fn(memory, nullptr, cell, flags & 4, flags & 2, variant, flags & 1);
    }
};

template <class T> uint32_t TableOf()
{
    uint32_t rva = 0;
    ForEachClass([&]<class U>(U *, uint32_t tableRva) {
        if constexpr (std::is_same_v<T, U>) rva = tableRva;
    });
    return rva;
}

template <class T> void RunConstructorOf(difftest::Context &ctx, uint32_t rva)
{
    using C = Constructor<T>;
    const typename C::Fn fns[2] = {ctx.Original<typename C::Fn>(rva), C::kOurs};
    RunConstructor(ctx, rva, TableOf<T>(), kBlockSize, [&](int s, void *memory, const tRoofCell &cell, uint32_t drawn) {
        const uint32_t variant = drawn >> 8 & 1 ? drawn >> 9 : drawn >> 9 & 1;
        return static_cast<const void *>(C::Call(fns[s], memory, cell, variant, drawn));
    });
}

// A base triangle alone: abstract, so ours is made as the base of a probe (whose own vtable is the one difference).
template <class Base> void RunBaseConstructor(difftest::Context &ctx, uint32_t rva, uint32_t tableRva)
{
    struct Probe : Base {
        explicit Probe(const tRoofCell &cell) : Base(cell) {}
        void AddTexCoordIndices() override {}
    };
    static_assert(sizeof(Probe) == 0x34);
    const auto original = ctx.Original<void *(__fastcall *)(void *, void *, tRoofCell)>(rva);
    RunConstructor(ctx, rva, tableRva, sizeof(Probe), [&](int s, void *memory, const tRoofCell &cell, uint32_t) {
        return s == 0 ? static_cast<const void *>(original(memory, nullptr, cell)) : ::new (memory) Probe(cell);
    });
}

} // namespace

// ---- the slots ----

#define ROOF_SLOT_TEST(name, rva)                                                                                      \
    DIFF_TEST(name, rva) { RunBody(ctx, rva); }
ROOF_SLOT_TEST(RoofModule_EvenTriangleFirst_AddPositionIndices, 0x413540)
ROOF_SLOT_TEST(RoofModule_OddTriangleFirst_AddPositionIndices, 0x4136a0)
ROOF_SLOT_TEST(RoofModule_BaseEvenTriangleSecond_AddPositionIndices, 0x7a2c06)
ROOF_SLOT_TEST(RoofModule_BaseOddTriangleSecond_AddPositionIndices, 0x7a2cb8)
ROOF_SLOT_TEST(RoofModule_Gable_AddTexCoordIndices, 0x7a3022)
ROOF_SLOT_TEST(RoofModule_Gable_SetTileNormal, 0x7a8bd3)
ROOF_SLOT_TEST(RoofModule_Gable_ChooseTile, 0x7a52b1)
ROOF_SLOT_TEST(RoofModule_Hipped_ChooseTile, 0x7a52d8)
ROOF_SLOT_TEST(RoofModule_EvenTriangleFirstGable_Span, 0x7a7906)
ROOF_SLOT_TEST(RoofModule_EvenTriangleSecondGable_Span, 0x7a7a63)
ROOF_SLOT_TEST(RoofModule_HalfGable_Span, 0x7a795e)
ROOF_SLOT_TEST(RoofModule_HalfHipped_Span, 0x7a79a8)
ROOF_SLOT_TEST(RoofModule_Mansard_Span, 0x7a7a32)
ROOF_SLOT_TEST(RoofModule_EvenTriangleFirstGable_AddTileFacingXNegative, 0x7a8be4)
ROOF_SLOT_TEST(RoofModule_EvenTriangleSecondGable_AddTileFacingXNegative, 0x7a8c4e)
ROOF_SLOT_TEST(RoofModule_OddTriangleFirstGable_AddTileFacingXNegative, 0x7a8cb8)
ROOF_SLOT_TEST(RoofModule_OddTriangleSecondGable_AddTileFacingXNegative, 0x7a8d22)
ROOF_SLOT_TEST(RoofModule_EvenTriangleFirstGable_AddTileFacingXPositive, 0x7a8eca)
ROOF_SLOT_TEST(RoofModule_EvenTriangleSecondGable_AddTileFacingXPositive, 0x7a8f34)
ROOF_SLOT_TEST(RoofModule_OddTriangleFirstGable_AddTileFacingXPositive, 0x7a8f9e)
ROOF_SLOT_TEST(RoofModule_EvenTriangleFirstGable_AddTileFacingYNegative, 0x7a8d8c)
ROOF_SLOT_TEST(RoofModule_EvenTriangleSecondGable_AddTileFacingYNegative, 0x7a8df6)
ROOF_SLOT_TEST(RoofModule_OddTriangleFirstGable_AddTileFacingYNegative, 0x7a8e60)
ROOF_SLOT_TEST(RoofModule_EvenTriangleFirstGable_AddTileFacingYPositive, 0x7a9008)
ROOF_SLOT_TEST(RoofModule_OddTriangleFirstGable_AddTileFacingYPositive, 0x7a9072)
ROOF_SLOT_TEST(RoofModule_EvenTriangleFirstGable_CountRidgeCorners, 0x7a9754)
ROOF_SLOT_TEST(RoofModule_EvenTriangleSecondGable_CountRidgeCorners, 0x7a97e7)
ROOF_SLOT_TEST(RoofModule_OddTriangleFirstGable_CountRidgeCorners, 0x7a987c)
ROOF_SLOT_TEST(RoofModule_OddTriangleSecondGable_CountRidgeCorners, 0x7a9910)
ROOF_SLOT_TEST(RoofModule_EvenTriangleFirstHipped_CountHipCorners, 0x7a917a)
ROOF_SLOT_TEST(RoofModule_EvenTriangleSecondHipped_CountHipCorners, 0x7a9318)
ROOF_SLOT_TEST(RoofModule_OddTriangleFirstHipped_CountHipCorners, 0x7a94b4)
ROOF_SLOT_TEST(RoofModule_OddTriangleSecondHipped_CountHipCorners, 0x7a9650)
ROOF_SLOT_TEST(RoofModule_EvenTriangleFirstMansard_CountHipCorners, 0x7a91fa)
ROOF_SLOT_TEST(RoofModule_EvenTriangleSecondMansard_CountHipCorners, 0x7a9398)
ROOF_SLOT_TEST(RoofModule_OddTriangleFirstMansard_CountHipCorners, 0x7a9532)
ROOF_SLOT_TEST(RoofModule_OddTriangleSecondMansard_CountHipCorners, 0x7a96d2)
ROOF_SLOT_TEST(RoofModule_EvenTriangleFirstHalfHipped_CountHipCorners, 0x7a90dc)
ROOF_SLOT_TEST(RoofModule_EvenTriangleSecondHalfHipped_CountHipCorners, 0x7a927a)
ROOF_SLOT_TEST(RoofModule_OddTriangleFirstHalfHipped_CountHipCorners, 0x7a9418)
ROOF_SLOT_TEST(RoofModule_OddTriangleSecondHalfHipped_CountHipCorners, 0x7a95b0)
ROOF_SLOT_TEST(RoofModule_EvenTriangleFirstHipped_ChooseOneHipTile, 0x7a99a4)
ROOF_SLOT_TEST(RoofModule_EvenTriangleSecondHipped_ChooseOneHipTile, 0x7a9a23)
ROOF_SLOT_TEST(RoofModule_OddTriangleFirstHipped_ChooseOneHipTile, 0x7a9aa5)
ROOF_SLOT_TEST(RoofModule_OddTriangleSecondHipped_ChooseOneHipTile, 0x7a9b29)
ROOF_SLOT_TEST(RoofModule_EvenTriangleFirstHipped_ChooseTwoHipsTile, 0x7a9b9f)
ROOF_SLOT_TEST(RoofModule_EvenTriangleSecondHipped_ChooseTwoHipsTile, 0x7a9bd4)
ROOF_SLOT_TEST(RoofModule_OddTriangleFirstHipped_ChooseTwoHipsTile, 0x7a9c09)
ROOF_SLOT_TEST(RoofModule_OddTriangleSecondHipped_ChooseTwoHipsTile, 0x7a9c3e)
#undef ROOF_SLOT_TEST

// ---- the constructors ----

#define ROOF_CONSTRUCTOR_TEST(T, rva)                                                                                  \
    DIFF_TEST(RoofModule_Construct_##T, rva) { RunConstructorOf<T>(ctx, rva); }
ROOF_CONSTRUCTOR_TEST(cEvenTriangleFirstGable, 0x7a24c5)
ROOF_CONSTRUCTOR_TEST(cEvenTriangleSecondGable, 0x7a2641)
ROOF_CONSTRUCTOR_TEST(cOddTriangleFirstGable, 0x7a27bd)
ROOF_CONSTRUCTOR_TEST(cOddTriangleSecondGable, 0x7a2939)
ROOF_CONSTRUCTOR_TEST(cEvenTriangleFirstHalfGable, 0x7a253d)
ROOF_CONSTRUCTOR_TEST(cEvenTriangleSecondHalfGable, 0x7a26b9)
ROOF_CONSTRUCTOR_TEST(cOddTriangleFirstHalfGable, 0x7a2835)
ROOF_CONSTRUCTOR_TEST(cOddTriangleSecondHalfGable, 0x7a29b1)
ROOF_CONSTRUCTOR_TEST(cEvenTriangleFirstHalfHipped, 0x7a257c)
ROOF_CONSTRUCTOR_TEST(cEvenTriangleSecondHalfHipped, 0x7a26f8)
ROOF_CONSTRUCTOR_TEST(cOddTriangleFirstHalfHipped, 0x7a2874)
ROOF_CONSTRUCTOR_TEST(cOddTriangleSecondHalfHipped, 0x7a29f0)
ROOF_CONSTRUCTOR_TEST(cEvenTriangleFirstHipped, 0x7a25c5)
ROOF_CONSTRUCTOR_TEST(cEvenTriangleSecondHipped, 0x7a2741)
ROOF_CONSTRUCTOR_TEST(cOddTriangleFirstHipped, 0x7a28bd)
ROOF_CONSTRUCTOR_TEST(cOddTriangleSecondHipped, 0x7a2a39)
ROOF_CONSTRUCTOR_TEST(cEvenTriangleFirstMansard, 0x7a2604)
ROOF_CONSTRUCTOR_TEST(cEvenTriangleSecondMansard, 0x7a2780)
ROOF_CONSTRUCTOR_TEST(cOddTriangleFirstMansard, 0x7a28fc)
ROOF_CONSTRUCTOR_TEST(cOddTriangleSecondMansard, 0x7a2a78)
#undef ROOF_CONSTRUCTOR_TEST

DIFF_TEST(RoofModule_Construct_cBaseEvenTriangleFirst, 0x7a21d0)
{
    RunBaseConstructor<cBaseEvenTriangleFirst>(ctx, 0x7a21d0, 0xdfe83c);
}
DIFF_TEST(RoofModule_Construct_cBaseEvenTriangleSecond, 0x7a2273)
{
    RunBaseConstructor<cBaseEvenTriangleSecond>(ctx, 0x7a2273, 0xdfe874);
}
DIFF_TEST(RoofModule_Construct_cBaseOddTriangleFirst, 0x7a2329)
{
    RunBaseConstructor<cBaseOddTriangleFirst>(ctx, 0x7a2329, 0xdfe8ac);
}
DIFF_TEST(RoofModule_Construct_cBaseOddTriangleSecond, 0x7a23e1)
{
    RunBaseConstructor<cBaseOddTriangleSecond>(ctx, 0x7a23e1, 0xdfe8e4);
}

DIFF_TEST(RoofModule_Construct_cBasePolygon, 0x7a2490)
{
    struct Probe : cBasePolygon {
        using cBasePolygon::cBasePolygon;
        void AddPositionIndices() override {}
        void AddTexCoordIndices() override {}
    };
    const auto original = ctx.Original<void *(__fastcall *)(void *, void *, uint32_t, void *)>(0x7a2490);
    RunConstructor(ctx, 0x7a2490, 0xdfe830, sizeof(Probe), [&](int s, void *memory, const tRoofCell &cell, uint32_t) {
        return s == 0 ? static_cast<const void *>(original(memory, nullptr, cell.id, cell.owner))
                      : ::new (memory) Probe(cell.id, cell.owner);
    });
}

// ---- Emit and the helpers ----

// The whole triangle to the owner, for each class.
DIFF_TEST(RoofModule_BasePolygon_Emit, 0x7a2bd5)
{
    std::mt19937 rng(0x7a2bd5);
    roof_tri::InstallFace();
    using Fn = void(__fastcall *)(void *, void *);
    const Fn emit[2] = {ctx.Original<Fn>(0x7a2bd5), reinterpret_cast<Fn>(MemberAddress(&cBasePolygon::Emit))};
    std::vector<float> heights;
    ForEachClass([&]<class T>(T *, uint32_t tableRva) {
        const void *const tables[2] = {ctx.Original<const void *>(tableRva), OurVTable(tableRva)};
        for (int i = 0; i < 500; ++i) {
            const tRoofCell cell = DrawCell(rng, heights);
            Side side[2];
            DrawTriangle(rng, side[0].block, cell);
            side[1].block = side[0].block;
            for (int s = 0; s < 2; ++s) {
                side[s].block.Put(0, tables[s]);
                gCalls.clear();
                gFace.base.refs = 1;
                emit[s](side[s].block.bytes, nullptr);
                side[s].calls = gCalls;
                side[s].refs = gFace.base.refs;
            }
            if (!SameEffects(ctx, i, "Emit, vtable", tableRva, side)) return;
        }
    });
}

DIFF_TEST(RoofModule_MirrorCorner, 0x7a7b92)
{
    std::mt19937 rng(0x7a7b92);
    using Fn = uint32_t(__fastcall *)(const cRoofTriangle *, void *, uint32_t, bool);
    const auto original = ctx.Original<Fn>(0x7a7b92);
    for (uint32_t i = 0; i < 4000; ++i) {
        const uint32_t corner = i < 64 ? i / 2 : rng();
        const bool mirrored = i % 2 != 0;
        ++ctx.cases;
        const uint32_t a = original(nullptr, nullptr, corner, mirrored);
        const uint32_t b = RoofModuleTriangleAdapters::MirrorCorner(nullptr, nullptr, corner, mirrored);
        if (a != b) return ctx.Fail("corner %u, mirrored %d: %u / %u", corner, mirrored, a, b);
    }
}

namespace {

// Every vertex of every small grid (and just outside it), then any four words.
template <class Compare> void ForEachVertex(uint32_t seed, Compare compare)
{
    for (uint32_t columns = 0; columns < 22; ++columns)
        for (uint32_t rows = 0; rows < 22; ++rows)
            for (uint32_t x = 0; x < columns + 2; ++x)
                for (uint32_t y = 0; y < rows + 2; ++y)
                    if (!compare(x, y, columns, rows)) return;
    std::mt19937 rng(seed);
    for (int i = 0; i < 50000; ++i) {
        const uint32_t columns = DrawSize(rng), rows = DrawSize(rng);
        const uint32_t x = Coin(rng) ? columns - rng() % 12 : DrawSize(rng);
        const uint32_t y = Coin(rng) ? rows - (columns - x) : Coin(rng) ? x : DrawSize(rng);
        if (!compare(x, y, columns, rows)) return;
    }
}

void RunHipLine(difftest::Context &ctx, uint32_t rva, bool(__cdecl *ours)(uint32_t, uint32_t, uint32_t, uint32_t))
{
    const auto original = ctx.Original<decltype(ours)>(rva);
    ForEachVertex(rva, [&](uint32_t x, uint32_t y, uint32_t columns, uint32_t rows) {
        ++ctx.cases;
        const bool a = original(x, y, columns, rows), b = ours(x, y, columns, rows);
        if (a != b) ctx.Fail("(%u, %u) of %u * %u: %d / %d", x, y, columns, rows, a, b);
        return a == b;
    });
}

} // namespace

DIFF_TEST(RoofModule_OnHipLine, 0x7a7ca1) { RunHipLine(ctx, 0x7a7ca1, &OnHipLine); }
DIFF_TEST(RoofModule_OnMansardHipLine, 0x7a7cf5) { RunHipLine(ctx, 0x7a7cf5, &OnMansardHipLine); }
DIFF_TEST(RoofModule_OnHalfHipLine, 0x7a7c44)
{
    const auto original = ctx.Original<decltype(&OnHalfHipLine)>(0x7a7c44);
    ForEachVertex(0x7a7c44, [&](uint32_t x, uint32_t y, uint32_t columns, uint32_t rows) {
        for (int rises = 0; rises < 4; ++rises) {
            const bool risesX = rises & 1, risesY = rises & 2;
            ++ctx.cases;
            const bool a = original(x, y, columns, rows, risesX, risesY);
            const bool b = OnHalfHipLine(x, y, columns, rows, risesX, risesY);
            if (a != b) {
                ctx.Fail("(%u, %u) of %u * %u, rises %d %d: %d / %d", x, y, columns, rows, risesX, risesY, a, b);
                return false;
            }
        }
        return true;
    });
}
