// nTSWorld's lot-edge helper (lane 261209l): cLotEdgeHelper, 0x50 bytes. Differential tests of its constructor 0x81e800,
// its paint rotation 0x81f670 and its destructor 0x801530, original against ours, over the fixture's fake world database
// (bounds, levels, level height), neighbourhood, lot and base lot (rotation 0-3).
//
// Compared: all 0x50 bytes of the object (the world and lot references as pointer identities), the fakes' reference
// counts, the event log, and for the rotation every layer's and the paint's width, height, size and bytes.
//
// Narrowings (also on the status rows): the original leaves the rotation word (+0x20) and the strip walk (+0x34 - 0x4c) as
// stack garbage when the neighbourhood has no such lot or the base lot's rotation is above 3, so those bytes are compared
// only for rotations 0-3 (0x81e800); a lot without a base lot is not run (ORIGINAL-BUG: the base lot is used unchecked,
// 0x81e800); the rotation runs on layers of the paint's own size, as the game builds them (a layer of another size makes the
// original write out of bounds, 0x81f670); the allocation of the new arrays goes to the process allocator on both sides
// (the game's operator new, 0x824632, patched).
#include "lotfx.h"
#include "world_terrain_fx.h"

#include "world/ObjectPlacement.h"
#include "world/cLotEdgeHelper.h"

#include <cstring>
#include <memory>
#include <random>
#include <vector>

namespace {

using lotfx::F;
using nTSWorld::c2DArray;
using nTSWorld::cLotEdgeHelper;
using nTSWorld::cWorldTerrain;
using nTSWorld::tVertPaintInfo;
using svcfx::Blob;

constexpr uint32_t kCtor = 0x81e800, kRotate = 0x81f670, kDtor = 0x801530;

struct Bounds {
    float minX, minY, maxX, maxY, levelHeight;
    uint32_t minLevel, maxLevel;
} gB;

// The getters log their call, so the order they run in is compared.
float __fastcall MinXF(void *, void *) { return svcfx::Ev(0x7e75), gB.minX; }
float __fastcall MinYF(void *, void *) { return svcfx::Ev(0x7e76), gB.minY; }
float __fastcall MaxXF(void *, void *) { return svcfx::Ev(0x7e77), gB.maxX; }
float __fastcall MaxYF(void *, void *) { return svcfx::Ev(0x7e78), gB.maxY; }
float __fastcall LevelHeight(void *, void *) { return svcfx::Ev(0x7e94), gB.levelHeight; }
uint32_t __fastcall MinLevel(void *, void *) { return svcfx::Ev(0x7e88), gB.minLevel; }
uint32_t __fastcall MaxLevel(void *, void *) { return svcfx::Ev(0x7e89), gB.maxLevel; }

float RandomCoordinate(std::mt19937 &rng)
{
    // Whole and fractional values, either sign (the original truncates toward zero), and a few large ones.
    const int32_t whole = static_cast<int32_t>(rng() % 400) - 200;
    static const float kFractions[] = {0.0f, 0.25f, 0.5f, 0.75f, 0.999f};
    float f = static_cast<float>(whole) + kFractions[rng() % 5];
    if (rng() % 16 == 0) f = static_cast<float>(static_cast<int32_t>(rng() % 100000)) - 50000.0f;
    return f;
}

void Wire(std::mt19937 &rng, uint32_t rotation, bool hasLot)
{
    terrainfx::Build();
    gB = {RandomCoordinate(rng), RandomCoordinate(rng), RandomCoordinate(rng), RandomCoordinate(rng),
          static_cast<float>(rng() % 9) * 0.5f, static_cast<uint32_t>(rng() % 5) - 2, static_cast<uint32_t>(rng() % 9) - 3};
    F(terrainfx::kWorld).table[75] = reinterpret_cast<void *>(&MinXF);
    F(terrainfx::kWorld).table[76] = reinterpret_cast<void *>(&MinYF);
    F(terrainfx::kWorld).table[77] = reinterpret_cast<void *>(&MaxXF);
    F(terrainfx::kWorld).table[78] = reinterpret_cast<void *>(&MaxYF);
    F(terrainfx::kWorld).table[94] = reinterpret_cast<void *>(&LevelHeight);
    F(terrainfx::kWorld).table[88] = reinterpret_cast<void *>(&MinLevel);
    F(terrainfx::kWorld).table[89] = reinterpret_cast<void *>(&MaxLevel);
    F(lotfx::kHolder).Set(57, "d", hasLot ? &F(lotfx::kLotLink) : nullptr);
    F(lotfx::kLot).Set(10, 0, rotation);
}

nTSWorld::cIWorldDB *World() { return terrainfx::World(); }

// The object as words, its two references as the fakes' identities.
void DumpObject(Blob &b, const uint8_t *object, bool strip)
{
    uint32_t words[0x50 / 4];
    std::memcpy(words, object, sizeof words);
    // +0x00 world, +0x24 lot: pointers to fakes
    words[0] = svcfx::Norm(words[0]);
    words[0x24 / 4] = svcfx::Norm(words[0x24 / 4]);
    // The vector's three pointers (+0x28 - 0x30): empty on both sides.
    for (unsigned i = 0; i < 0x50 / 4; ++i) {
        const bool rotationOrStrip = i == 0x20 / 4 || (i >= 0x34 / 4 && i < 0x50 / 4);
        b.push_back(rotationOrStrip && !strip ? 0u : words[i]);
    }
}

void DumpRefs(Blob &b)
{
    for (unsigned id : {unsigned(terrainfx::kWorld), unsigned(lotfx::kLot), unsigned(lotfx::kLotLink), unsigned(lotfx::kHolder)})
        b.push_back(static_cast<uint32_t>(F(id).refs));
}

void Finish(Blob &b)
{
    b.push_back(static_cast<uint32_t>(svcfx::gEv.size()));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    DumpRefs(b);
}

// ---- constructor and destructor ----

DIFF_TEST(world_lot_edge_helper_build, kCtor)
{
    lotfx::Scope scope;
    for (uint32_t seed = 1; seed <= 4000; ++seed) {
        Blob blobs[2];
        for (int ours = 0; ours < 2; ++ours) {
            std::mt19937 rng(seed);
            const uint32_t rotation = rng() % 4;
            const bool hasLot = rng() % 8 != 0;
            Wire(rng, rotation, hasLot);
            svcfx::gEv.clear();
            Blob &b = blobs[ours];
            alignas(8) uint8_t buffer[sizeof(cLotEdgeHelper)];
            std::memset(buffer, 0xcd, sizeof buffer); // the original leaves some words as they were
            if (ours) {
                auto *helper = ::new (buffer) cLotEdgeHelper(World(), static_cast<int32_t>(rng() % 50) - 5);
                DumpObject(b, buffer, hasLot);
                DumpRefs(b);
                helper->~cLotEdgeHelper();
            } else {
                ctx.Original<void *(__thiscall *)(void *, void *, int32_t)>(kCtor)(buffer, World(),
                                                                                      static_cast<int32_t>(rng() % 50) - 5);
                DumpObject(b, buffer, hasLot);
                DumpRefs(b);
                ctx.Original<void(__thiscall *)(void *)>(kDtor)(buffer);
            }
            Finish(b);
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "lot-edge helper build", seed)) return;
    }
}

// ---- the paint rotation ----

struct Arrays {
    std::vector<cWorldTerrain::PaintLayer> layers;
    c2DArray<tVertPaintInfo> paint;
};

void Fill(Arrays &a, std::mt19937 &rng, uint32_t width, uint32_t height, uint32_t layerCount)
{
    a.paint.Resize(width, height);
    for (auto &cell : a.paint.mData) {
        for (auto &p : cell.mPaint) p = static_cast<uint8_t>(rng());
        cell.mFlag = static_cast<uint8_t>(rng() % 3);
    }
    a.layers.clear();
    a.layers.reserve(layerCount);
    for (uint32_t i = 0; i < layerCount; ++i) {
        a.layers.emplace_back();
        a.layers.back().mWeights.Resize(width, height);
        for (auto &w : a.layers.back().mWeights.mData) w = static_cast<uint8_t>(rng());
    }
}

template <class T> void DumpArray(Blob &b, const c2DArray<T> &array)
{
    b.push_back(array.mRefCount);
    b.push_back(array.mWidth);
    b.push_back(array.mHeight);
    b.push_back(static_cast<uint32_t>(array.mData.size()));
    for (const T &cell : array.mData) {
        uint32_t word = 0;
        std::memcpy(&word, &cell, sizeof(T) < 4 ? sizeof(T) : 4);
        b.push_back(word);
    }
}

DIFF_TEST(world_lot_edge_helper_rotate_paint, kRotate)
{
    lotfx::Scope scope;
    static const uint32_t kSizes[] = {1, 2, 3, 4, 5, 7, 8, 13, 17};
    for (uint32_t seed = 1; seed <= 6000; ++seed) {
        Blob blobs[2];
        for (int ours = 0; ours < 2; ++ours) {
            std::mt19937 rng(seed);
            const uint32_t rotation = rng() % 4;
            Wire(rng, rotation, true);
            svcfx::gEv.clear();
            const uint32_t width = kSizes[rng() % 9], height = kSizes[rng() % 9];
            const uint32_t layerCount = rng() % 4;
            Arrays arrays;
            Fill(arrays, rng, width, height, layerCount);
            Blob &b = blobs[ours];
            alignas(8) uint8_t buffer[sizeof(cLotEdgeHelper)];
            if (ours) {
                auto *helper = ::new (buffer) cLotEdgeHelper(World(), 0);
                helper->RotatePaint(&arrays.paint, &arrays.layers);
                helper->~cLotEdgeHelper();
            } else {
                std::memset(buffer, 0, sizeof buffer);
                ctx.Original<void *(__thiscall *)(void *, void *, int32_t)>(kCtor)(buffer, World(), 0);
                ctx.Original<void(__thiscall *)(void *, void *, void *)>(kRotate)(buffer, &arrays.paint, &arrays.layers);
                ctx.Original<void(__thiscall *)(void *)>(kDtor)(buffer);
            }
            DumpArray(b, arrays.paint);
            b.push_back(static_cast<uint32_t>(arrays.layers.size()));
            for (const auto &layer : arrays.layers) DumpArray(b, layer.mWeights);
            Finish(b);
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "lot-edge helper rotate paint", seed)) return;
    }
}

// ---- PlaceEdgeObjects (0x81ea20) ----

struct StandaloneFake {
    void **vt;
};
void *gDefTableVt[32] = {};
void *gObjVt[224] = {};
void *gNhoodTerrainVt[32] = {};
void *gWorldTerrainVt[32] = {};
StandaloneFake gDefTableFake{gDefTableVt};
StandaloneFake gObjFake{gObjVt};
StandaloneFake gNhoodTerrainFake{gNhoodTerrainVt};
StandaloneFake gWorldTerrainFake{gWorldTerrainVt};

uint32_t gPlaceSeed = 0;
uint32_t gCreateSeq = 0;
uint32_t gValidateSeq = 0;

void *__fastcall FindRecordFake(void *, void *, uint32_t guid)
{
    svcfx::Ev(0x7d14u);
    svcfx::Ev(guid);
    return reinterpret_cast<void *>(uintptr_t(guid ^ 0x11110000u));
}

uint32_t CreateObjectFake(svcfx::Obj *, uint32_t *a)
{
    svcfx::Ev(0x7d16u);
    svcfx::Ev(a[0]);
    svcfx::Ev(a[1]);
    svcfx::Ev(a[2]);
    svcfx::Ev(a[3]);
    // Mix positive and negative int16_t values with junk upper 16 bits to verify cwde sign-extension.
    const uint16_t id16 = static_cast<uint16_t>((++gCreateSeq % 3 == 0 ? 0xff80u : 0x0010u) + gCreateSeq);
    return 0x5a5a0000u | id16;
}

uint32_t LookupObjectFake(svcfx::Obj *, uint32_t *a)
{
    svcfx::Ev(0x7d30u);
    svcfx::Ev(a[0]);
    return svcfx::P(&gObjFake);
}

void __fastcall ObjBeginPlacement(void *self, void *)
{
    svcfx::Ev(0x7e215u);
    svcfx::Ev(self == &gObjFake ? 1u : 0u);
}

void __fastcall ObjEndPlacement(void *self, void *)
{
    svcfx::Ev(0x7e216u);
    svcfx::Ev(self == &gObjFake ? 1u : 0u);
}

void __fastcall ObjSetPosition(void *self, void *, const float *pos, uint32_t word, uint32_t flags)
{
    svcfx::Ev(0x7e171u);
    svcfx::Ev(self == &gObjFake ? 1u : 0u);
    for (int i = 0; i < 3; ++i) svcfx::Ev(terrainfx::Bits(pos[i]));
    svcfx::Ev(word);
    svcfx::Ev(flags);
}

void __fastcall ObjSetFacing(void *self, void *, const int32_t *facing, uint32_t flag)
{
    svcfx::Ev(0x7e170u);
    svcfx::Ev(self == &gObjFake ? 1u : 0u);
    svcfx::Ev(static_cast<uint32_t>(*facing));
    svcfx::Ev(flag);
}

bool __cdecl ValidateStandIn(void *obj, const float *pos, const int32_t *facing, float s1, float s2, uint32_t w1,
                             uint32_t w2)
{
    svcfx::Ev(0x7e8c60u);
    svcfx::Ev(obj == &gObjFake ? 1u : 0u);
    for (int i = 0; i < 3; ++i) svcfx::Ev(terrainfx::Bits(pos[i]));
    svcfx::Ev(static_cast<uint32_t>(*facing));
    svcfx::Ev(terrainfx::Bits(s1));
    svcfx::Ev(terrainfx::Bits(s2));
    svcfx::Ev(w1);
    svcfx::Ev(w2);
    return ((++gValidateSeq + gPlaceSeed) % 3) != 0;
}

DIFF_TEST(world_lot_edge_helper_place_edge_objects, 0x81ea20)
{
    lotfx::Scope scope;
    shape::StandIn validatePatch(0x7e8c60, &ObjectPlacement::Validate, &ValidateStandIn);
    gDefTableVt[14] = reinterpret_cast<void *>(&FindRecordFake);
    gObjVt[215] = reinterpret_cast<void *>(&ObjBeginPlacement);
    gObjVt[216] = reinterpret_cast<void *>(&ObjEndPlacement);
    gObjVt[171] = reinterpret_cast<void *>(&ObjSetPosition);
    gObjVt[170] = reinterpret_cast<void *>(&ObjSetFacing);
    for (uint32_t seed = 1; seed <= 1200; ++seed) {
        Blob blobs[2];
        for (int ours = 0; ours < 2; ++ours) {
            std::mt19937 rng(seed);
            const uint32_t rotation = rng() % 4;
            Wire(rng, rotation, true);
            // Keep lot spans moderate (0..25 tiles) so both loops hit empty, 1-tile, and multi-iteration cases.
            const int32_t minX = static_cast<int32_t>(rng() % 5) - 2;
            const int32_t minY = static_cast<int32_t>(rng() % 5) - 2;
            static const int32_t kSpans[] = {0, 1, 2, 5, 12, 22};
            gB.minX = static_cast<float>(minX);
            gB.maxX = static_cast<float>(minX + kSpans[rng() % 6]);
            gB.minY = static_cast<float>(minY);
            gB.maxY = static_cast<float>(minY + kSpans[rng() % 6]);

            F(lotfx::kApp).Set(26, 0, &F(lotfx::kObjectTable));
            F(lotfx::kApp).Set(24, 0, &gDefTableFake);
            F(lotfx::kObjectTable).Set(16, "dddd", 0, &CreateObjectFake);
            F(lotfx::kObjectTable).Set(30, "d", 0, &LookupObjectFake);

            gPlaceSeed = seed;
            gCreateSeq = 0;
            gValidateSeq = 0;
            svcfx::gEv.clear();

            Blob &b = blobs[ours];
            alignas(8) uint8_t buffer[sizeof(cLotEdgeHelper)];
            if (ours) {
                auto *helper = ::new (buffer) cLotEdgeHelper(World(), 1);
                helper->PlaceEdgeObjects();
                helper->~cLotEdgeHelper();
            } else {
                std::memset(buffer, 0, sizeof buffer);
                ctx.Original<void *(__thiscall *)(void *, void *, int32_t)>(kCtor)(buffer, World(), 1);
                ctx.Original<void(__thiscall *)(void *)>(0x81ea20)(buffer);
                ctx.Original<void(__thiscall *)(void *)>(kDtor)(buffer);
            }
            Finish(b);
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "lot-edge helper place edge objects", seed)) return;
    }
}

// ---- BuildEdgeTerrain (0x81ee30), SetVertexHeight (0x81fa90), LotCellToNeighborhood (0x81fb40) ----

struct TerrainEnv {
    int32_t originX, originY, width, depth;
    float elevation, waterLevel;
    uint32_t stitchFlag;
    uint8_t relRot;
    uint32_t elevMatchMask;
} gT;

float __fastcall FakeCellSize(void *, void *) { return svcfx::Ev(0x7c50u), 10.0f; }
float __fastcall FakeWaterLevel(void *, void *) { return svcfx::Ev(0x7c16u), gT.waterLevel; }
float __fastcall FakeLotElevation(void *, void *) { return svcfx::Ev(0x7c10u), gT.elevation; }
float __fastcall FakeWallHeight(void *, void *) { return svcfx::Ev(0x7c95u), 3.0f; }
float __fastcall FakeTileSize(void *, void *) { return svcfx::Ev(0x7c87u), 1.0f; }

void __fastcall FakeLotOrigin(void *, void *, int32_t *x, int32_t *y)
{
    svcfx::Ev(0x7c0au);
    *x = gT.originX;
    *y = gT.originY;
}

void __fastcall FakeBaseSize(void *, void *, int32_t *w, int32_t *d)
{
    svcfx::Ev(0x7c05u);
    *w = gT.width;
    *d = gT.depth;
}

float __fastcall FakeNhoodHeightAt(void *, void *, int32_t x, int32_t y)
{
    svcfx::Ev(0x7c0bu);
    svcfx::Ev(static_cast<uint32_t>(x));
    svcfx::Ev(static_cast<uint32_t>(y));
    const volatile float h = static_cast<float>((x * 7 + y * 13) % 19) * 0.375f + 5.0f;
    return h;
}

void __fastcall FakeSetFloorElevation(void *, void *, float height, const nTSWorld::WorldTile *tile)
{
    svcfx::Ev(0x7c12u);
    svcfx::Ev(terrainfx::Bits(height));
    svcfx::Ev(static_cast<uint32_t>(tile->x));
    svcfx::Ev(static_cast<uint32_t>(tile->y));
    svcfx::Ev(static_cast<uint32_t>(tile->level));
}

float __fastcall FakeGetElevation(void *, void *, const nTSWorld::WorldTile *tile)
{
    svcfx::Ev(0x7c3eu);
    svcfx::Ev(static_cast<uint32_t>(tile->x));
    svcfx::Ev(static_cast<uint32_t>(tile->y));
    svcfx::Ev(static_cast<uint32_t>(tile->level));
    const uint32_t idx = static_cast<uint32_t>(tile->x * 3 + tile->y * 5) & 7u;
    if (gT.elevMatchMask & (1u << idx)) {
        // Match the computed neighbourhood height so the skip-stitch branch is exercised.
        int32_t n[2] = {};
        cLotEdgeHelper::LotCellToNeighborhood(reinterpret_cast<cITSLotInfo *>(&F(lotfx::kLotLink)), tile->x / 10,
                                              tile->y / 10, n);
        const volatile float h = static_cast<float>((n[0] * 7 + n[1] * 13) % 19) * 0.375f + 5.0f;
        return static_cast<float>(static_cast<double>(h) - gT.elevation);
    }
    return -999.0f;
}

void __fastcall FakeUpdateWater(void *, void *, const nTSWorld::TerrainList<nTSWorld::TerrainPoint> &points,
                                bool flatten, nTSWorld::TerrainList<nTSWorld::TerrainHeightChange> &changes)
{
    svcfx::Ev(0x7c11u);
    svcfx::Ev(static_cast<uint32_t>(points.size()));
    svcfx::Ev(flatten ? 1u : 0u);
    for (const auto &pt : points) {
        svcfx::Ev(static_cast<uint32_t>(pt.x));
        svcfx::Ev(static_cast<uint32_t>(pt.y));
    }
    changes.push_back(nTSWorld::TerrainHeightChange{1, 2, 3.0f, 4.0f});
}

DIFF_TEST(world_lot_edge_helper_build_edge_terrain, 0x81ee30)
{
    // Also covers 0x81fa90 (SetVertexHeight) and 0x81fb40 (LotCellToNeighborhood).
    lotfx::Scope scope;
    for (uint32_t seed = 1; seed <= 800; ++seed) {
        Blob blobs[2];
        for (int ours = 0; ours < 2; ++ours) {
            std::mt19937 rng(seed);
            const uint32_t rotation = rng() % 4;
            Wire(rng, rotation, true);
            // Multiples of 10 so the stitch loops (across != mEdge, along != mAlongTo, step 10) terminate cleanly.
            static const int32_t kMultiples[] = {0, 10, 20, 30};
            const int32_t w = kMultiples[rng() % 4];
            const int32_t d = kMultiples[rng() % 4];
            gB.minX = 0.0f;
            gB.minY = 0.0f;
            gB.maxX = static_cast<float>(w);
            gB.maxY = static_cast<float>(d);
            gB.levelHeight = (rng() % 2 == 0) ? 0.1875f : 0.25f;

            gT.originX = static_cast<int32_t>(rng() % 20);
            gT.originY = static_cast<int32_t>(rng() % 20);
            gT.width = w / 10;
            gT.depth = d / 10;
            gT.elevation = static_cast<float>(rng() % 11) * 0.5f;
            gT.waterLevel = static_cast<float>(rng() % 25) * 0.5f + 2.0f;
            gT.stitchFlag = (rng() % 3 != 0) ? 1u : 0u;
            gT.relRot = static_cast<uint8_t>(rng() % 4); // GetRelativeRotation is modulo 4 (0..3)
            gT.elevMatchMask = static_cast<uint32_t>(rng());

            gNhoodTerrainVt[16] = reinterpret_cast<void *>(&FakeWaterLevel);
            gNhoodTerrainVt[10] = reinterpret_cast<void *>(&FakeNhoodHeightAt);
            gWorldTerrainVt[17] = reinterpret_cast<void *>(&FakeUpdateWater);

            F(lotfx::kApp).Set(11, 0, &gNhoodTerrainFake);
            F(lotfx::kHolder).table[50] = reinterpret_cast<void *>(&FakeCellSize);
            F(lotfx::kLotLink).table[10] = reinterpret_cast<void *>(&FakeLotOrigin);
            F(lotfx::kLotLink).table[16] = reinterpret_cast<void *>(&FakeLotElevation);
            F(lotfx::kLotLink).Set(23, 0, 0x5a5a5a00u | gT.relRot);
            F(lotfx::kLot).table[5] = reinterpret_cast<void *>(&FakeBaseSize);
            F(lotfx::kLot).Set(24, "d", gT.stitchFlag);
            F(terrainfx::kWorld).table[95] = reinterpret_cast<void *>(&FakeWallHeight);
            F(terrainfx::kWorld).table[87] = reinterpret_cast<void *>(&FakeTileSize);
            F(terrainfx::kWorld).table[18] = reinterpret_cast<void *>(&FakeSetFloorElevation);
            F(terrainfx::kWorld).table[62] = reinterpret_cast<void *>(&FakeGetElevation);
            F(terrainfx::kWorld).Set(35, 0, &gWorldTerrainFake);

            svcfx::gEv.clear();
            Blob &b = blobs[ours];
            alignas(8) uint8_t buffer[sizeof(cLotEdgeHelper)];
            if (ours) {
                auto *helper = ::new (buffer) cLotEdgeHelper(World(), 1);
                helper->BuildEdgeTerrain();
                b.push_back(static_cast<uint32_t>(helper->mVertices.size()));
                for (const auto &v : helper->mVertices) {
                    b.push_back(static_cast<uint32_t>(v.x));
                    b.push_back(static_cast<uint32_t>(v.y));
                }
                helper->~cLotEdgeHelper();
            } else {
                std::memset(buffer, 0, sizeof buffer);
                ctx.Original<void *(__thiscall *)(void *, void *, int32_t)>(kCtor)(buffer, World(), 1);
                ctx.Original<void(__thiscall *)(void *)>(0x81ee30)(buffer);
                auto *helper = reinterpret_cast<cLotEdgeHelper *>(buffer);
                b.push_back(static_cast<uint32_t>(helper->mVertices.size()));
                for (const auto &v : helper->mVertices) {
                    b.push_back(static_cast<uint32_t>(v.x));
                    b.push_back(static_cast<uint32_t>(v.y));
                }
                ctx.Original<void(__thiscall *)(void *)>(kDtor)(buffer);
            }
            Finish(b);
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "lot-edge helper build edge terrain", seed)) return;
    }
}

} // namespace
