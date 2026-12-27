// Differential tests for the plain (square) roof types (lane 261211g; src/world/cPlainRoofTypes.{h,cpp} and the gables'
// constructors and destructors in src/world/cBaseRoofType.cpp): the ten classes' constructors and destructors, the
// hipped, half hipped and mansard slots 6 and 11 to 14, the round types' slots 7, 9 and 10, the glass gable's slots 8,
// 14 and 20, and the free functions 0x7f6660, 0x7ffd50 and 0x7fda60. The fixture (tests/world_roof_fixture.h): both
// sides on 0x50-byte objects with the same bytes, a copy of the class's image vtable whose slots 13, 14 and 20 may be
// logging fakes, the vertex counts fakes. The world database the round types ask is a fake in the cached cell 0x10cc45c:
// the extent (slots 75 to 78), the elevation under a tile (62) and the roofs layer (36) whose slot 25 answers a record.
// The shared bodies (shared_vf_7fd600, 7f8300, 7fc860, 3ec350) are not hooked: their tests run the image's body at its
// RVA against our member.
// Narrowings (docs/verification.md, docs/lane/test/floats.md): the octogonal's InterpolatedHeight NaNs are folded to
// one payload on both sides (which NaN the x87 keeps is not matched); the half hipped's HipEdges and BuildHeights take
// finite corners within +-12 tiles, so every span converts to an int in range (the out-of-range _ftol3 result is not
// matched); the half hipped's BuildHeights leaves out the cells 0x7f62c0 reads past its scratch grid (see that test);
// the destructors and slot 3 accept any roof-object table left at +8 (tests/roof_type_code.h, IsRoofObjectTable),
// because the original leaves the table there as it was and ours stores a base roof-object table; nothing dispatches
// through a destroyed object.
#include "roof_type_code.h"
#include "world_pagoda_settings.h" // the roof fixture, and the pagoda builders' settings world

#include "shape.h"
#include "vt_pairs.h"
#include "world/WorldService.h"
#include "world/cPlainRoofTypes.h"
#include "world/cWorldDB.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cGableRoofType_vftable=??_7cGableRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cGableRoofType_roof_vftable=??_7cGableRoofType@nTSWorld@@6BtRoofObject@1@@")
#pragma comment(linker, "/alternatename:_ts2_cHalfGableRoofType_vftable=??_7cHalfGableRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cHalfGableRoofType_roof_vftable=??_7cHalfGableRoofType@nTSWorld@@6BtRoofObject@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTallGableRoofType_vftable=??_7cTallGableRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTallGableRoofType_roof_vftable=??_7cTallGableRoofType@nTSWorld@@6BtRoofObject@1@@")
#pragma comment(linker, "/alternatename:_ts2_cHippedRoofType_vftable=??_7cHippedRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cHippedRoofType_roof_vftable=??_7cHippedRoofType@nTSWorld@@6BtRoofObject@1@@")
#pragma comment(linker, "/alternatename:_ts2_cHalfHippedRoofType_vftable=??_7cHalfHippedRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cHalfHippedRoofType_roof_vftable=??_7cHalfHippedRoofType@nTSWorld@@6BtRoofObject@1@@")
#pragma comment(linker, "/alternatename:_ts2_cMansardRoofType_vftable=??_7cMansardRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cMansardRoofType_roof_vftable=??_7cMansardRoofType@nTSWorld@@6BtRoofObject@1@@")
#pragma comment(linker, "/alternatename:_ts2_cConicalRoofType_vftable=??_7cConicalRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cConicalRoofType_roof_vftable=??_7cConicalRoofType@nTSWorld@@6BtRoofObject@1@@")
#pragma comment(linker, "/alternatename:_ts2_cDomeRoofType_vftable=??_7cDomeRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cDomeRoofType_roof_vftable=??_7cDomeRoofType@nTSWorld@@6BtRoofObject@1@@")
#pragma comment(linker, "/alternatename:_ts2_cOctogonalRoofType_vftable=??_7cOctogonalRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cOctogonalRoofType_roof_vftable=??_7cOctogonalRoofType@nTSWorld@@6BtRoofObject@1@@")
#pragma comment(linker, "/alternatename:_ts2_cGlassGableRoofType_vftable=??_7cGlassGableRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cGlassGableRoofType_roof_vftable=??_7cGlassGableRoofType@nTSWorld@@6BtRoofObject@1@@")
extern "C" const void *const ts2_cGableRoofType_vftable[];
extern "C" const void *const ts2_cGableRoofType_roof_vftable[];
extern "C" const void *const ts2_cHalfGableRoofType_vftable[];
extern "C" const void *const ts2_cHalfGableRoofType_roof_vftable[];
extern "C" const void *const ts2_cTallGableRoofType_vftable[];
extern "C" const void *const ts2_cTallGableRoofType_roof_vftable[];
extern "C" const void *const ts2_cHippedRoofType_vftable[];
extern "C" const void *const ts2_cHippedRoofType_roof_vftable[];
extern "C" const void *const ts2_cHalfHippedRoofType_vftable[];
extern "C" const void *const ts2_cHalfHippedRoofType_roof_vftable[];
extern "C" const void *const ts2_cMansardRoofType_vftable[];
extern "C" const void *const ts2_cMansardRoofType_roof_vftable[];
extern "C" const void *const ts2_cConicalRoofType_vftable[];
extern "C" const void *const ts2_cConicalRoofType_roof_vftable[];
extern "C" const void *const ts2_cDomeRoofType_vftable[];
extern "C" const void *const ts2_cDomeRoofType_roof_vftable[];
extern "C" const void *const ts2_cOctogonalRoofType_vftable[];
extern "C" const void *const ts2_cOctogonalRoofType_roof_vftable[];
extern "C" const void *const ts2_cGlassGableRoofType_vftable[];
extern "C" const void *const ts2_cGlassGableRoofType_roof_vftable[];

namespace {

#define PLAIN_PAIR(cls)                                                                                                \
    {#cls, nTSWorld::cls::kVTable, [] { return static_cast<const void *>(ts2_##cls##_vftable); }},                    \
    {                                                                                                                  \
        #cls "_roof", nTSWorld::cls::kRoofVTable, [] { return static_cast<const void *>(ts2_##cls##_roof_vftable); }  \
    }

// The roof classes' compiler tables, paired with the game's.
const vtpair::Entry kPlainRoofPairs[] = {
    PLAIN_PAIR(cGableRoofType),   PLAIN_PAIR(cHalfGableRoofType), PLAIN_PAIR(cTallGableRoofType),
    PLAIN_PAIR(cHippedRoofType),  PLAIN_PAIR(cHalfHippedRoofType), PLAIN_PAIR(cMansardRoofType),
    PLAIN_PAIR(cConicalRoofType), PLAIN_PAIR(cDomeRoofType),       PLAIN_PAIR(cOctogonalRoofType),
    PLAIN_PAIR(cGlassGableRoofType),
};
REGISTER_VT_PAIRS(kPlainRoofPairs);

#undef PLAIN_PAIR

using namespace nTSWorld;

// The ten classes, in this order throughout.
enum Class { kGable, kHalfGable, kTallGable, kHipped, kHalfHipped, kMansard, kConical, kDome, kOctogonal, kGlass, kClasses };
const char *const kNames[kClasses] = {"gable",   "half gable", "tall gable", "hipped",    "half hipped",
                                      "mansard", "conical",    "dome",       "octogonal", "glass gable"};
const uint32_t kCtors[kClasses] = {0x7f4ed0, 0x7f50c0, 0x7f57c0, 0x7f52a0, 0x7f5240,
                                   0x7f5420, 0x7f4770, 0x7f4d30, 0x7f5460, 0x7f5050};
const uint32_t kDtors[kClasses] = {0x7f5a30, 0x7f5a70, 0x7f5b10, 0x7f5ab0, 0x7f5a90,
                                   0x7f5ad0, 0x7f5950, 0x7f5a10, 0x7f5af0, 0x7f5a50};
const uint32_t kDeletings[kClasses] = {0x7f5cb0, 0x7f5cf0, 0x7f5d90, 0x7f5d30, 0x7f5d10,
                                       0x7f5d50, 0x7f5b80, 0x7f5c90, 0x7f5d70, 0x7f5cd0};
const uint32_t kVTables[kClasses] = {cGableRoofType::kVTable,      cHalfGableRoofType::kVTable, cTallGableRoofType::kVTable,
                                     cHippedRoofType::kVTable,     cHalfHippedRoofType::kVTable, cMansardRoofType::kVTable,
                                     cConicalRoofType::kVTable,    cDomeRoofType::kVTable,      cOctogonalRoofType::kVTable,
                                     cGlassGableRoofType::kVTable};

uint8_t gEdges = 0; // slot 13's answer
float gRidge = 0;   // slot 14's answer

uint8_t __fastcall FakeEdges(void *self, void *, float x, float y)
{
    Log(13, self, Bits(x), Bits(y));
    return gEdges;
}

float __fastcall FakeRidge(void *self, void *)
{
    Log(14, self);
    return gRidge;
}

// The class's vtable copied, slots 13, 14 and 20 the fakes where asked.
void UseVTable(difftest::Context &ctx, uint32_t vtable, bool fakeEdges, bool fakeRidge, bool fakeVertex)
{
    std::memcpy(gTypeVTable, ctx.image.At(vtable), sizeof gTypeVTable);
    if (fakeEdges) gTypeVTable[13] = reinterpret_cast<void *>(&FakeEdges);
    if (fakeRidge) gTypeVTable[14] = reinterpret_cast<void *>(&FakeRidge);
    if (fakeVertex) gTypeVTable[20] = reinterpret_cast<void *>(&FakeVertexHeight);
}

uint32_t Count(std::mt19937 &rng, uint32_t lo) { return lo + rng() % (14 - lo); }

// Both sides' objects with the same bytes and each its own heights vector of `size` equal random floats.
struct Pair {
    Object o[2];
    void Build(std::mt19937 &rng, size_t size, bool special)
    {
        RandomObject(rng, o[0]);
        std::vector<float> values(size);
        for (float &v : values) v = special ? RandomHeight(rng) : static_cast<float>(rng() % 9);
        std::memcpy(o[1].raw, o[0].raw, sizeof o[0].raw);
        for (Object &side : o) new (&side.Heights()) std::vector<float>(values);
    }
    void Free()
    {
        for (Object &side : o) side.Heights().~vector();
    }
    bool SameOutside() const // every byte but the vector's three words
    {
        Object &a = const_cast<Object &>(o[0]), &b = const_cast<Object &>(o[1]);
        return std::memcmp(a.raw, b.raw, 0x40) == 0 && Bits(a.Elevation()) == Bits(b.Elevation());
    }
    // The bytes besides the vector's three words, and the heights.
    bool Same() const
    {
        if (!SameOutside()) return false;
        const auto &a = const_cast<Object &>(o[0]).Heights(), &b = const_cast<Object &>(o[1]).Heights();
        return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * 4) == 0);
    }
};

// ---- the world database fake ----

struct Face {
    void **table;
};
void *gWorldTable[80];
void *gRoofsTable[26];
Face gWorld{gWorldTable};
Face gRoofs{gRoofsTable};
float gExtent[4];  // GetMinXF, GetMinYF, GetMaxXF, GetMaxYF
float gElevation;  // GetElevation's answer
bool gHasRecord;   // GetRoof answers gRecord, else null
alignas(16) uint8_t gRecord[0x38];

template <int Slot> float __fastcall FakeExtent(void *self, void *)
{
    Log(Slot, self);
    return gExtent[Slot - 75];
}

float __fastcall FakeElevation(void *self, void *, const WorldTile *tile)
{
    // The tile's segments byte is the original's stack garbage; the database does not read it.
    Log(62, self, static_cast<uint32_t>(tile->x), static_cast<uint32_t>(tile->y), static_cast<uint32_t>(tile->level));
    return gElevation;
}

void *__fastcall FakeGetRoofs(void *self, void *)
{
    Log(36, self);
    return &gRoofs;
}

void *__fastcall FakeGetRoof(void *self, void *, int32_t id)
{
    Log(25, self, static_cast<uint32_t>(id));
    return gHasRecord ? gRecord : nullptr;
}

// The fake in the cached world DB cell for the scope.
struct WorldScope {
    svcfx::Globals globals;
    WorldScope()
    {
        gWorldTable[36] = reinterpret_cast<void *>(&FakeGetRoofs);
        gWorldTable[62] = reinterpret_cast<void *>(&FakeElevation);
        gWorldTable[75] = reinterpret_cast<void *>(&FakeExtent<75>);
        gWorldTable[76] = reinterpret_cast<void *>(&FakeExtent<76>);
        gWorldTable[77] = reinterpret_cast<void *>(&FakeExtent<77>);
        gWorldTable[78] = reinterpret_cast<void *>(&FakeExtent<78>);
        gRoofsTable[25] = reinterpret_cast<void *>(&FakeGetRoof);
        globals.Set(worldsvc::kWorldDbCell, &gWorld);
    }
};

void RandomBytes(std::mt19937 &rng, uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; ++i) p[i] = static_cast<uint8_t>(rng());
}

// A corner: (x, y, level), any bits for the level.
void RandomCorner(std::mt19937 &rng, float *c, const float *other)
{
    c[0] = other && rng() % 6 == 0 ? other[0] : RandomCoordinate(rng);
    c[1] = other && rng() % 6 == 0 ? other[1] : RandomCoordinate(rng);
    if (other && rng() % 10 == 0) c[0] = -other[0]; // -0 against 0 too
    const uint32_t level = rng() % 3 == 0 ? rng() : rng() % 4;
    std::memcpy(&c[2], &level, 4);
}

bool SameVectors(Object &a, Object &b)
{
    const std::vector<float> &h0 = a.Heights(), &h1 = b.Heights();
    return h0.size() == h1.size() && h0.capacity() == h1.capacity() &&
           (h0.empty() || std::memcmp(h0.data(), h1.data(), h0.size() * 4) == 0);
}

bool SameOutside(Object &a, Object &b) // every byte but the vector's three words
{
    return vtpair::SameBytes(a.raw, b.raw, 0x40) && Bits(a.Elevation()) == Bits(b.Elevation());
}

// ---- the hipped pagoda's settings world (as tests/world_diagonal_roof_heights.cpp draws it) ----

// An odd vertex count (an even one reads past the pagoda's samples, an original bug).
uint32_t PagodaCount(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return 4 * (rng() % 13) + 1;
    case 1: return 37 + 2 * (rng() % 4);
    default: return 1 + 2 * (rng() % 20);
    }
}

// Whether the pagoda's lift index (the eave setting doubled past the middle row's start) stays inside the heights: the
// original does not bound it (an original bug), so the settings world is redrawn until it does.
bool LiftInside(uint32_t xs, uint32_t ys)
{
    const bool service = !gPagoda.serviceNull && gPagoda.handOut;
    float eave = 3.0f;
    if (service && gPagoda.write[3]) std::memcpy(&eave, &gPagoda.answer[3], 4);
    const double at = (static_cast<double>(eave) + static_cast<double>(eave)) + static_cast<double>((ys >> 1) * xs);
    if (!(at > -9.3e18 && at < 9.3e18)) return true;
    const int32_t k = static_cast<int32_t>(static_cast<int64_t>(at));
    return k >= 0 && static_cast<uint32_t>(k) < xs * ys;
}

void DrawPagodaWorldFor(std::mt19937 &rng, uint32_t xs, uint32_t ys)
{
    do DrawPagodaWorld(rng);
    while (!LiftInside(xs, ys));
}

} // namespace

// The ten constructors (gable 0x7f4ed0, half gable 0x7f50c0, tall gable 0x7f57c0, hipped 0x7f52a0, half hipped 0x7f5240,
// mansard 0x7f5420, conical 0x7f4770, dome 0x7f4d30, octogonal 0x7f5460, glass gable 0x7f5050) on random bytes, random
// corners (NaNs, -0, equal, any levels), types (the pagoda types half the time where the class reads the eave settings),
// the settings world, the world's extent and roof record (the octogonal's clamp byte any value, ids -1 or any, the record
// there or not), at both x87 precisions. Compared: the result, the object's bytes, the heights vector, every call (the
// settings reads, the world's), the blocks allocated and freed. Paths: per class the +0x2d flag where set, the eave
// reads, the octogonal's four ways.
DIFF_TEST(PlainRoofTypes_Construct, 0x7f52a0)
{
    std::mt19937 rng(0x4c543501);
    PagodaScope scope;
    WorldScope world;
    using Fn4 = void *(__thiscall *)(void *, uint32_t, const float *, const float *, int32_t);
    using Fn3 = void *(__thiscall *)(void *, uint32_t, const float *, const float *);
    using FnOct = void *(__thiscall *)(void *, uint32_t, const float *, const float *, uint32_t, int32_t);
    const int32_t pagoda[kClasses] = {0x11, 0x12, -1, 0x10, -1, -1, -1, -1, -1, -1};
    static const int32_t kTypes[] = {0x10, 0x11, 0x12, 5, 1, 0, 2, 9, 0x16, 4};
    int flags[kClasses][2] = {}, reads[3][2] = {}, octo[4] = {};
    for (int i = 0; i < 30000; ++i) {
        const int which = i % kClasses;
        Object o[2];
        RandomBytes(rng, o[0].raw, sizeof o[0].raw);
        std::memcpy(o[1].raw, o[0].raw, sizeof o[0].raw);
        float c0[3], c1[3];
        RandomCorner(rng, c0, nullptr);
        RandomCorner(rng, c1, c0);
        const uint32_t id = rng() % 3 == 0 ? 0xffffffffu : rng() % 2 ? rng() % 50 : rng();
        tRoofCorner k0, k1; // the same three words, as ours take them
        std::memcpy(&k0, c0, sizeof k0);
        std::memcpy(&k1, c1, sizeof k1);
        int32_t type = rng() % 8 == 0 ? static_cast<int32_t>(rng()) : kTypes[rng() % 10];
        if (pagoda[which] >= 0 && rng() % 2) type = pagoda[which];
        const uint32_t clamp = rng() % 2 ? 0u : rng() % 2 ? 1u : rng(); // any high bytes
        for (float &e : gExtent) e = rng() % 8 == 0 ? SpecialFloat(rng) : RandomCoordinate(rng);
        gHasRecord = rng() % 3 != 0;
        RandomBytes(rng, gRecord, sizeof gRecord);
        DrawPagodaWorld(rng);
        svcfx::gAllocated.clear();
        const PagodaWorld settings = gPagoda;
        const bool single = rng() % 4 == 0;
        Run run[2];
        void *r[2];
        size_t allocations[2], frees[2];
        for (int side = 0; side < 2; ++side) {
            gPagoda = settings;
            difftest::X87Precision precision(single ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
            difftest::AllocationCounter counter;
            run[side] = Logged(o[side], [&] {
                uint8_t *p = o[side].raw;
                if (side == 0) {
                    if (which == kOctogonal) r[0] = ctx.Original<FnOct>(kCtors[which])(p, id, c0, c1, clamp, type);
                    else if (pagoda[which] >= 0) r[0] = ctx.Original<Fn4>(kCtors[which])(p, id, c0, c1, type);
                    else r[0] = ctx.Original<Fn3>(kCtors[which])(p, id, c0, c1);
                    return;
                }
                switch (which) {
                case kGable: r[1] = ::new (p) cGableRoofType(id, k0, k1, type); break;
                case kHalfGable: r[1] = ::new (p) cHalfGableRoofType(id, k0, k1, type); break;
                case kTallGable: r[1] = ::new (p) cTallGableRoofType(id, k0, k1); break;
                case kHipped: r[1] = ::new (p) cHippedRoofType(id, k0, k1, type); break;
                case kHalfHipped: r[1] = ::new (p) cHalfHippedRoofType(id, k0, k1); break;
                case kMansard: r[1] = ::new (p) cMansardRoofType(id, k0, k1); break;
                case kConical: r[1] = ::new (p) cConicalRoofType(id, k0, k1); break;
                case kDome: r[1] = ::new (p) cDomeRoofType(id, k0, k1); break;
                case kOctogonal: r[1] = ::new (p) cOctogonalRoofType(id, k0, k1, static_cast<uint8_t>(clamp), type); break;
                default: r[1] = ::new (p) cGlassGableRoofType(id, k0, k1); break;
                }
            });
            counter.Stop();
            allocations[side] = counter.Allocations();
            frees[side] = counter.Frees();
        }
        ++ctx.cases;
        if (r[0] != o[0].raw || r[1] != o[1].raw || !SameRuns(run[0], run[1]) || !SameOutside(o[0], o[1]) ||
            !SameVectors(o[0], o[1]) || allocations[0] != allocations[1] || frees[0] != frees[1])
            ctx.Fail("%s case %d type %#x id %08x clamp %08x (%s): corners (%08x %08x) (%08x %08x): calls %d / %d, "
                     "blocks %zu-%zu / %zu-%zu, or bytes differ",
                     kNames[which], i, type, id, clamp, single ? "24-bit" : "53-bit", Bits(c0[0]), Bits(c0[1]), Bits(c1[0]),
                     Bits(c1[1]), run[0].count, run[1].count, allocations[0], frees[0], allocations[1], frees[1]);
        ++flags[which][o[0].raw[0x2d] != 0];
        const int reader = which == kGable ? 0 : which == kHalfGable ? 1 : which == kHipped ? 2 : -1;
        if (reader >= 0) ++reads[reader][type == pagoda[which]];
        if (which == kOctogonal)
            ++octo[(clamp & 0xff) != 0 ? 0 : id == 0xffffffffu ? 1 : gHasRecord ? 3 : 2];
        for (Object &side : o) side.Heights().~vector();
    }
    for (int k : {kGable, kHalfGable, kTallGable, kHipped, kHalfHipped, kGlass}) CheckCounts(ctx, kNames[k], flags[k], 2);
    for (auto &k : reads) CheckCounts(ctx, "eave settings", k, 2);
    CheckCounts(ctx, "octogonal (clamp, no id, no record, record)", octo, 4);
}

// The ten destructors (0x7f5a30...) and deleting destructors (slot 3, 0x7f5cb0...) on objects with heights (none, a
// few, past 0x1000 bytes) and any flags: the object's words after, which blocks were deleted (the heights, the object)
// and with what size, how many deletes, and the result. Paths: per class, destructor / without / with delete.
DIFF_TEST(PlainRoofTypes_Destroy, 0x7f5d30)
{
    std::mt19937 rng(0x4c543502);
    int paths[kClasses][3] = {};
    shape::DeleteRecorder deletes;
    for (int i = 0; i < 9000; ++i) {
        const int which = i % kClasses;
        const int kind = static_cast<int>(rng() % 3); // 0 the destructor, 1 slot 3 without delete, 2 with
        const uint32_t flags = kind == 2 ? (1u | (rng() & ~1u)) : kind == 1 ? (rng() & ~1u) : 0;
        uint8_t seed[0x50];
        RandomBytes(rng, seed, sizeof seed);
        const size_t count = rng() % 3 == 0 ? 0 : rng() % 2 ? rng() % 20 : 1024 + rng() % 600;
        Object *o[2];
        const void *buffers[2];
        for (int side = 0; side < 2; ++side) {
            o[side] = static_cast<Object *>(::operator new(sizeof(Object)));
            std::memcpy(o[side]->raw, seed, sizeof seed);
            new (&o[side]->Heights()) std::vector<float>(count, 1.5f);
            buffers[side] = o[side]->Heights().data();
        }
        void *r[2] = {};
        uint8_t after[2][0x50];
        int deleted[2][3];
        uint32_t sizes[2];
        for (int side = 0; side < 2; ++side) {
            uint8_t *p = o[side]->raw;
            deletes.Begin();
            if (side == 0) {
                if (kind == 0) ctx.Original<void(__thiscall *)(void *)>(kDtors[which])(p);
                else r[0] = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kDeletings[which])(p, flags);
            } else if (kind == 0) {
                // The object is the game's bytes, never constructed as ours (as the game's own roof types are, which
                // our destructors run on in place): each class's destructor runs on it by name, and the block is freed
                // by hand below.
                switch (which) {
                case kGable: o[1]->As<cGableRoofType>()->cGableRoofType::~cGableRoofType(); break;
                case kHalfGable: o[1]->As<cHalfGableRoofType>()->cHalfGableRoofType::~cHalfGableRoofType(); break;
                case kTallGable: o[1]->As<cTallGableRoofType>()->cTallGableRoofType::~cTallGableRoofType(); break;
                case kHipped: o[1]->As<cHippedRoofType>()->cHippedRoofType::~cHippedRoofType(); break;
                case kHalfHipped: o[1]->As<cHalfHippedRoofType>()->cHalfHippedRoofType::~cHalfHippedRoofType(); break;
                case kMansard: o[1]->As<cMansardRoofType>()->cMansardRoofType::~cMansardRoofType(); break;
                case kConical: o[1]->As<cConicalRoofType>()->cConicalRoofType::~cConicalRoofType(); break;
                case kDome: o[1]->As<cDomeRoofType>()->cDomeRoofType::~cDomeRoofType(); break;
                case kOctogonal: o[1]->As<cOctogonalRoofType>()->cOctogonalRoofType::~cOctogonalRoofType(); break;
                default: o[1]->As<cGlassGableRoofType>()->cGlassGableRoofType::~cGlassGableRoofType(); break;
                }
            } else {
                r[1] = OurDeletingDestructor(kVTables[which], p, flags);
            }
            deletes.End();
            std::memcpy(after[side], p, sizeof after[side]);
            vtpair::ToGameWords(after[side], sizeof after[side]); // the destructed base's own table (a vtable pair)
            if (side) roofcode::AcceptDestroyedTable(seed, after[0], after[1]);
            deleted[side][0] = buffers[side] && deletes.Deleted(const_cast<void *>(buffers[side]));
            deleted[side][1] = deletes.Deleted(o[side]);
            deleted[side][2] = deletes.Count();
            sizes[side] = 0;
            for (int k = 0; k < deletes.Count(); ++k)
                if (deletes.At(k).block == o[side]) sizes[side] = deletes.At(k).size;
            deletes.Release();
            if (!deleted[side][1]) ::operator delete(o[side]);
        }
        ++ctx.cases;
        ++paths[which][kind];
        const bool sameResult = kind == 0 || (r[0] == o[0] && r[1] == o[1]);
        if (!sameResult || std::memcmp(after[0], after[1], sizeof after[0]) != 0 || deleted[0][0] != deleted[1][0] ||
            deleted[0][1] != deleted[1][1] || deleted[0][2] != deleted[1][2] || sizes[0] != sizes[1])
            ctx.Fail("%s case %d kind %d count %zu: originals deleted heights %d object %d (%d deletes, size %u), "
                     "ours %d %d (%d, %u), or the words after differ",
                     kNames[which], i, kind, count, deleted[0][0], deleted[0][1], deleted[0][2], sizes[0], deleted[1][0],
                     deleted[1][1], deleted[1][2], sizes[1]);
    }
    for (auto &k : paths) CheckCounts(ctx, "destroy", k, 3);
}

// Slot 6 (build the heights): hipped 0x7f6530 (the hip, or the hipped pagoda for type 0x10, its count odd and the
// settings world drawn so the lift stays inside), half hipped 0x7f62c0 (a hip twice as long along the ridge, on a
// scratch grid sized from the corners, half of it copied; corners in quarter steps, the counts up to the grid's half),
// mansard 0x7f6580 (BuildMansardHeights). Compared: the calls (counts, settings), the object, the heights, the blocks.
// The half hipped's far half reads one column (ridge along x) or row (along y) past its scratch grid at the high end (an
// original bug): 0x7f62c0 starts the far half at (w >> 1) + 1 (or (h >> 1) + 1; the inc at 0x7f63b9 / 0x7f63c8) and
// copies each row with no bound, the loads at 0x7f6450 to 0x7f6468 (four a pass) and 0x7f6498 (the rest) reading the
// scratch vector's heap block past its end on the last row. Those cells are heap bytes, not heights, so they are left
// out of the compare (narrowing: docs/verification.md). Paths: per class, its two ways.
DIFF_TEST(PlainRoofTypes_BuildHeights, 0x7f6530)
{
    std::mt19937 rng(0x4c543503);
    PagodaScope scope;
    using Fn = void(__thiscall *)(void *);
    const Fn originals[3] = {ctx.Original<Fn>(0x7f6530), ctx.Original<Fn>(0x7f62c0), ctx.Original<Fn>(0x7f6580)};
    const uint32_t vtables[3] = {cHippedRoofType::kVTable, cHalfHippedRoofType::kVTable, cMansardRoofType::kVTable};
    int paths[3][2] = {}, ends[2] = {}, skipped = 0;
    for (int i = 0; i < 15000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        const int which = (i >> 1) % 3;
        UseVTable(ctx, vtables[which], false, false, false);
        Object seed;
        RandomObject(rng, seed);
        tRoofObject &roof = seed.Roof();
        bool pagoda = false;
        uint32_t w = 0, h = 0, column = 0, row = 0;
        if (which == 0) {
            pagoda = rng() % 2 == 0;
            gCounts[0] = static_cast<int32_t>(pagoda ? PagodaCount(rng) : 1 + rng() % 40);
            gCounts[1] = static_cast<int32_t>(pagoda ? PagodaCount(rng) : 1 + rng() % 40);
            if (pagoda) roof.mType = 0x10;
            else if (roof.mType == 0x10) roof.mType = 5;
        } else if (which == 1) {
            // Corners in quarter steps (spans up to 12), the scratch grid as the builder sizes it.
            roof.mX0 = static_cast<float>(static_cast<int32_t>(rng() % 97) - 48) * 0.25f;
            roof.mX1 = roof.mX0 + static_cast<float>(static_cast<int32_t>(rng() % 97) - 48) * 0.125f;
            roof.mY0 = static_cast<float>(static_cast<int32_t>(rng() % 97) - 48) * 0.25f;
            roof.mY1 = roof.mY0 + static_cast<float>(static_cast<int32_t>(rng() % 97) - 48) * 0.125f;
            const float more = roof.mHasEaves != 0 ? 1.0f : 0.0f;
            w = static_cast<uint32_t>(static_cast<int32_t>(std::fabs(roof.mX0 - roof.mX1) + more)) * 2 + 1;
            h = static_cast<uint32_t>(static_cast<int32_t>(std::fabs(roof.mY0 - roof.mY1) + more)) * 2 + 1;
            const uint32_t halfW = w, halfH = h; // the counts the game's corners give are at most a half
            if (roof.mRidgeAlongX != 0) {
                w = w * 2 - 1;
                if (roof.mNoEavesX == 0) column = (w >> 1) + 1;
            } else {
                h = h * 2 - 1;
                if (roof.mNoEavesY == 0) row = (h >> 1) + 1;
            }
            const uint32_t limitX = roof.mRidgeAlongX != 0 ? halfW : w, limitY = roof.mRidgeAlongX != 0 ? h : halfH;
            gCounts[0] = static_cast<int32_t>(rng() % 3 == 0 ? limitX : 1 + rng() % limitX);
            gCounts[1] = static_cast<int32_t>(rng() % 3 == 0 ? limitY : 1 + rng() % limitY);
        } else {
            gCounts[0] = static_cast<int32_t>(1 + rng() % 40);
            gCounts[1] = static_cast<int32_t>(1 + rng() % 40);
        }
        const uint32_t xs = static_cast<uint32_t>(gCounts[0]), ys = static_cast<uint32_t>(gCounts[1]);
        Pair p;
        std::memcpy(p.o[0].raw, seed.raw, sizeof seed.raw);
        std::memcpy(p.o[1].raw, seed.raw, sizeof seed.raw);
        {
            std::vector<float> values(static_cast<size_t>(xs) * ys);
            for (float &v : values) v = FromBits(rng());
            for (Object &side : p.o) new (&side.Heights()) std::vector<float>(values);
        }
        if (pagoda) DrawPagodaWorldFor(rng, xs, ys);
        else DrawPagodaWorld(rng);
        svcfx::gAllocated.clear();
        const PagodaWorld world = gPagoda;
        Run run[2];
        size_t allocations[2], frees[2];
        for (int side = 0; side < 2; ++side) {
            gPagoda = world;
            difftest::AllocationCounter counter;
            run[side] = Logged(p.o[side], [&] {
                if (side == 0) originals[which](p.o[0].raw);
                else if (which == 0) p.o[1].As<cHippedRoofType>()->cHippedRoofType::BuildHeights();
                else if (which == 1) p.o[1].As<cHalfHippedRoofType>()->cHalfHippedRoofType::BuildHeights();
                else p.o[1].As<cMansardRoofType>()->cMansardRoofType::BuildHeights();
            });
            counter.Stop();
            allocations[side] = counter.Allocations();
            frees[side] = counter.Frees();
        }
        ++ctx.cases;
        bool same = p.SameOutside() && p.o[0].Heights().size() == p.o[1].Heights().size();
        if (same) {
            const std::vector<float> &a = p.o[0].Heights(), &b = p.o[1].Heights();
            for (uint32_t r = 0; r < ys && same; ++r)
                for (uint32_t k = 0; k < xs; ++k) {
                    if (which == 1 && static_cast<size_t>(row + r) * w + column + k >= static_cast<size_t>(w) * h) {
                        ++skipped; // read past the scratch grid
                        continue;
                    }
                    if (Bits(a[r * xs + k]) != Bits(b[r * xs + k])) {
                        same = false;
                        break;
                    }
                }
        }
        if (!same || !SameRuns(run[0], run[1]) || allocations[0] != allocations[1] || frees[0] != frees[1])
            ctx.Fail("%s case %d type %#x flags %02x %02x %02x %02x counts %u %u: calls %d / %d, blocks %zu-%zu / %zu-%zu, "
                     "or object or heights differ",
                     kNames[kHipped + which], i, roof.mType, roof.mHasEaves, roof.mRidgeAlongX, roof.mNoEavesX,
                     roof.mNoEavesY, xs, ys, run[0].count, run[1].count, allocations[0], frees[0], allocations[1], frees[1]);
        if (which == 0) ++paths[0][pagoda];
        else if (which == 1) {
            ++paths[1][roof.mRidgeAlongX != 0];
            ++ends[column != 0 || row != 0];
        } else ++paths[2][xs == ys];
        p.Free();
    }
    CheckCounts(ctx, "hipped (hip, pagoda)", paths[0], 2);
    CheckCounts(ctx, "half hipped (along y, along x)", paths[1], 2);
    CheckCounts(ctx, "half hipped (near half, far half)", ends, 2);
    CheckCounts(ctx, "mansard (counts differ, equal)", paths[2], 2);
    if (skipped == 0) ctx.Fail("the half hipped's read past its grid never reached");
}

// Slot 11 (the surface normal at a point, within a margin): hipped 0x7fa3c0, half hipped 0x7f8ad0, mansard 0x7fb090;
// slot 13 a fake (the ridge test), the counts fakes. Points around the extents, the margins (negative too). Compared:
// the result, the normal (filled with the same random bits first), the calls, the object. Paths: per class, outside or
// no face, on the ridge, and each slope by its signs.
DIFF_TEST(PlainRoofTypes_SurfaceNormal, 0x7fa3c0)
{
    std::mt19937 rng(0x4c543504);
    using Fn = bool(__thiscall *)(void *, float, float, float *, float);
    const Fn originals[3] = {ctx.Original<Fn>(0x7fa3c0), ctx.Original<Fn>(0x7f8ad0), ctx.Original<Fn>(0x7fb090)};
    const uint32_t vtables[3] = {cHippedRoofType::kVTable, cHalfHippedRoofType::kVTable, cMansardRoofType::kVTable};
    int paths[3][6] = {};
    for (int i = 0; i < 90000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        const int which = (i >> 1) % 3;
        UseVTable(ctx, vtables[which], true, false, false);
        gEdges = rng() % 5 == 0 ? static_cast<uint8_t>(rng() % 2 ? 3 : rng()) : 0;
        gCounts[0] = static_cast<int32_t>(rng() % 10 == 0 ? rng() : Count(rng, 0));
        gCounts[1] = static_cast<int32_t>(rng() % 10 == 0 ? rng() : Count(rng, 0));
        Object o[2];
        RandomObject(rng, o[0]);
        std::memcpy(o[1].raw, o[0].raw, sizeof o[0].raw);
        const tRoofObject &roof = o[0].Roof();
        const float margin = RandomMargin(rng);
        const float x = Around(rng, std::fmin(roof.mX0, roof.mX1), std::fmax(roof.mX0, roof.mX1), margin);
        const float y = Around(rng, std::fmin(roof.mY0, roof.mY1), std::fmax(roof.mY0, roof.mY1), margin);
        float normal[2][3];
        for (float &v : normal[0]) v = FromBits(rng());
        std::memcpy(normal[1], normal[0], sizeof normal[0]);
        bool r[2];
        const Run a = Logged(o[0], [&] { r[0] = originals[which](o[0].raw, x, y, normal[0], margin); });
        const Run b = Logged(o[1], [&] {
            if (which == 0) r[1] = o[1].As<cHippedRoofType>()->cHippedRoofType::SurfaceNormal(x, y, normal[1], margin);
            else if (which == 1) r[1] = o[1].As<cHalfHippedRoofType>()->cHalfHippedRoofType::SurfaceNormal(x, y, normal[1], margin);
            else r[1] = o[1].As<cMansardRoofType>()->cMansardRoofType::SurfaceNormal(x, y, normal[1], margin);
        });
        ++ctx.cases;
        if (r[0] != r[1]) ctx.Fail("%s case %d: original %d, ours %d", kNames[kHipped + which], i, r[0], r[1]);
        if (std::memcmp(normal[0], normal[1], sizeof normal[0]) != 0)
            ctx.Fail("%s case %d: point (%08x %08x) margin %08x: normal (%08x %08x %08x) against (%08x %08x %08x)",
                     kNames[kHipped + which], i, Bits(x), Bits(y), Bits(margin), Bits(normal[0][0]), Bits(normal[0][1]),
                     Bits(normal[0][2]), Bits(normal[1][0]), Bits(normal[1][1]), Bits(normal[1][2]));
        if (!SameRuns(a, b)) ctx.Fail("%s case %d: calls differ (%d / %d)", kNames[kHipped + which], i, a.count, b.count);
        if (std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0) ctx.Fail("%s case %d: object differs", kNames[kHipped + which], i);
        int path;
        if (!r[0]) path = 0;
        else if (normal[0][2] == 1.0f) path = 1;
        else path = normal[0][0] < 0 ? 2 : normal[0][0] > 0 ? 3 : normal[0][1] < 0 ? 4 : 5;
        ++paths[which][path];
    }
    for (int k = 0; k < 2; ++k) CheckCounts(ctx, kNames[kHipped + k], paths[k], 6);
    // The mansard never faces +x (its high x side reports +y, an original bug), so path 3 stays empty.
    CheckCounts(ctx, kNames[kMansard], paths[2], 3);
    const int facingY[2] = {paths[2][4], paths[2][5]};
    CheckCounts(ctx, kNames[kMansard], facingY, 2);
    if (paths[2][3] != 0) ctx.Fail("mansard: faced +x %d times", paths[2][3]);
}

// Slot 12 (the hip edges at the vertex under a point): hipped 0x7fd080 (RoofHipEdges), half hipped 0x7fcf00
// (RoofHalfHipEdges, the grid from the corners), mansard 0x7fd160 (MansardHipEdges); points around the extents (vertex
// indices outside the grid too), the counts fakes, both x87 precisions. Compared: the result, the calls, the object.
// Paths: per class, no edge or some. The half hipped's corners are always finite and small (see the header).
DIFF_TEST(PlainRoofTypes_HipEdges, 0x7fd080)
{
    std::mt19937 rng(0x4c543505);
    using Fn = uint8_t(__thiscall *)(void *, float, float);
    const Fn originals[3] = {ctx.Original<Fn>(0x7fd080), ctx.Original<Fn>(0x7fcf00), ctx.Original<Fn>(0x7fd160)};
    const uint32_t vtables[3] = {cHippedRoofType::kVTable, cHalfHippedRoofType::kVTable, cMansardRoofType::kVTable};
    int paths[3][2] = {};
    for (int i = 0; i < 60000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        const int which = (i >> 1) % 3;
        UseVTable(ctx, vtables[which], false, false, false);
        Object o[2];
        RandomObject(rng, o[0]);
        tRoofObject &roof = o[0].Roof();
        // Small grids in half steps, so the vertices span them; always for the half hipped, whose grid comes from the
        // corners (finite and in range: see the header).
        if (which == 1 || rng() % 2) {
            roof.mX0 = static_cast<float>(rng() % 20) * 0.5f;
            roof.mX1 = roof.mX0 + static_cast<float>(rng() % 20) * 0.5f;
            roof.mY0 = static_cast<float>(rng() % 20) * 0.5f;
            roof.mY1 = roof.mY0 + static_cast<float>(rng() % 20) * 0.5f;
        }
        gCounts[0] = static_cast<int32_t>(rng() % 8 == 0 ? rng() : rng() % 2 ? 2 * std::fabs(roof.mX1 - roof.mX0) + 1 : Count(rng, 0));
        gCounts[1] = static_cast<int32_t>(rng() % 8 == 0 ? rng() : rng() % 2 ? 2 * std::fabs(roof.mY1 - roof.mY0) + 1 : Count(rng, 0));
        std::memcpy(o[1].raw, o[0].raw, sizeof o[0].raw);
        const float x = Around(rng, std::fmin(roof.mX0, roof.mX1), std::fmax(roof.mX0, roof.mX1), 0.25f);
        const float y = Around(rng, std::fmin(roof.mY0, roof.mY1), std::fmax(roof.mY0, roof.mY1), 0.25f);
        uint8_t r[2];
        const Run a = Logged(o[0], [&] { r[0] = originals[which](o[0].raw, x, y); });
        const Run b = Logged(o[1], [&] {
            if (which == 0) r[1] = o[1].As<cHippedRoofType>()->cHippedRoofType::HipEdges(x, y);
            else if (which == 1) r[1] = o[1].As<cHalfHippedRoofType>()->cHalfHippedRoofType::HipEdges(x, y);
            else r[1] = o[1].As<cMansardRoofType>()->cMansardRoofType::HipEdges(x, y);
        });
        ++ctx.cases;
        if (r[0] != r[1] || !SameRuns(a, b) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
            ctx.Fail("%s case %d: point (%08x %08x) counts %d %d: original %u, ours %u, calls %d / %d, or object differs",
                     kNames[kHipped + which], i, Bits(x), Bits(y), gCounts[0], gCounts[1], r[0], r[1], a.count, b.count);
        ++paths[which][r[0] != 0];
    }
    for (int k = 0; k < 3; ++k) CheckCounts(ctx, kNames[kHipped + k], paths[k], 2);
}

// Slot 13 (the ridge's edges at a point): the mansard's 0x7fd890 (on the flat top, its border's edges), and the
// hipped's and half hipped's shared_vf_7fd600 (the gable's: 12 or 3 by direction); slots 20 and 14 fakes (the vertex
// at the ridge's height within a few floats, further, or anything), the counts fakes. Compared: the result, the calls,
// the object. Paths: per class, off the ridge, and on it (the mansard: each border bit).
DIFF_TEST(PlainRoofTypes_RidgeEdges, 0x7fd890)
{
    std::mt19937 rng(0x4c543506);
    using Fn = uint8_t(__thiscall *)(void *, float, float);
    const Fn originals[3] = {ctx.Original<Fn>(0x7fd600), ctx.Original<Fn>(0x7fd600), ctx.Original<Fn>(0x7fd890)};
    const uint32_t vtables[3] = {cHippedRoofType::kVTable, cHalfHippedRoofType::kVTable, cMansardRoofType::kVTable};
    int paths[3][2] = {}, bits[5][2] = {};
    for (int i = 0; i < 60000; ++i) {
        const int which = i % 3;
        UseVTable(ctx, vtables[which], false, true, true);
        Object o[2];
        RandomObject(rng, o[0]);
        tRoofObject &roof = o[0].Roof();
        if (rng() % 2) {
            roof.mX0 = static_cast<float>(rng() % 20) * 0.5f;
            roof.mX1 = roof.mX0 + static_cast<float>(rng() % 30) * 0.5f;
            roof.mY0 = static_cast<float>(rng() % 20) * 0.5f;
            roof.mY1 = roof.mY0 + static_cast<float>(rng() % 30) * 0.5f;
        }
        gCounts[0] = static_cast<int32_t>(rng() % 8 == 0 ? rng() : rng() % 2 ? 2 * std::fabs(roof.mX1 - roof.mX0) + 1 : Count(rng, 0));
        gCounts[1] = static_cast<int32_t>(rng() % 8 == 0 ? rng() : rng() % 2 ? 2 * std::fabs(roof.mY1 - roof.mY0) + 1 : Count(rng, 0));
        std::memcpy(o[1].raw, o[0].raw, sizeof o[0].raw);
        const float x = Around(rng, std::fmin(roof.mX0, roof.mX1), std::fmax(roof.mX0, roof.mX1), 0.25f);
        const float y = Around(rng, std::fmin(roof.mY0, roof.mY1), std::fmax(roof.mY0, roof.mY1), 0.25f);
        const float height = rng() % 5 == 0 ? (rng() % 2 ? 0.0f : -1.5f) : RandomHeight(rng);
        for (float &v : gVertexHeights) v = height;
        switch (rng() % 4) {
        case 0: gRidge = height; break;
        case 1: gRidge = FromBits(Bits(height) + static_cast<uint32_t>(static_cast<int32_t>(rng() % 80) - 40)); break;
        case 2: gRidge = std::nextafter(height, rng() % 2 ? INFINITY : -INFINITY); break;
        default: gRidge = RandomHeight(rng); break;
        }
        uint8_t r[2];
        const Run a = Logged(o[0], [&] { r[0] = originals[which](o[0].raw, x, y); });
        const Run b = Logged(o[1], [&] {
            if (which == 0) r[1] = o[1].As<cHippedRoofType>()->cHippedRoofType::RidgeEdges(x, y);
            else if (which == 1) r[1] = o[1].As<cHalfHippedRoofType>()->cHalfHippedRoofType::RidgeEdges(x, y);
            else r[1] = o[1].As<cMansardRoofType>()->cMansardRoofType::RidgeEdges(x, y);
        });
        ++ctx.cases;
        if (r[0] != r[1] || !SameRuns(a, b) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
            ctx.Fail("%s case %d: point (%08x %08x) counts %d %d: original %02x, ours %02x, calls %d / %d, or object differs",
                     kNames[kHipped + which], i, Bits(x), Bits(y), gCounts[0], gCounts[1], r[0], r[1], a.count, b.count);
        ++paths[which][r[0] != 0];
        if (which == 2 && r[0] != 0) {
            const uint8_t kBits[5] = {0x10, 1, 2, 4, 8};
            for (int k = 0; k < 5; ++k) ++bits[k][(r[0] & kBits[k]) != 0];
        }
    }
    for (int k = 0; k < 3; ++k) CheckCounts(ctx, kNames[kHipped + k], paths[k], 2);
    const int flatTopSet[1] = {bits[0][1]}; // the flat top's bit is set on every edge hit
    CheckCounts(ctx, "mansard 0x10 set", flatTopSet, 1);
    for (int k = 1; k < 5; ++k) CheckCounts(ctx, "mansard border bit", bits[k], 2);
}

// Slot 14 (the ridge's height): half hipped 0x7f8490, mansard 0x7f85c0 (its flat top), glass gable 0x7f8380 (half the
// count across, lifted), and the hipped's shared_vf_7f8300 (the middle height); random heights (NaNs too), pitches,
// eaves, counts (huge too), both x87 precisions. Compared: the result's bits, the calls, the object. Paths: per class,
// the pitch under or over the eaves limit.
DIFF_TEST(PlainRoofTypes_RidgeHeight, 0x7f8490)
{
    std::mt19937 rng(0x4c543507);
    using Fn = float(__thiscall *)(void *);
    const Fn originals[4] = {ctx.Original<Fn>(0x7f8300), ctx.Original<Fn>(0x7f8490), ctx.Original<Fn>(0x7f85c0),
                             ctx.Original<Fn>(0x7f8380)};
    const uint32_t vtables[4] = {cHippedRoofType::kVTable, cHalfHippedRoofType::kVTable, cMansardRoofType::kVTable,
                                 cGlassGableRoofType::kVTable};
    int drops[4][2] = {}, caps[2] = {};
    for (int i = 0; i < 40000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        const int which = (i >> 1) % 4;
        UseVTable(ctx, vtables[which], false, false, false);
        gCounts[0] = static_cast<int32_t>(rng() % 6 == 0 ? rng() : rng() % 2 ? 1 + rng() % 40 : Count(rng, 0));
        gCounts[1] = static_cast<int32_t>(rng() % 6 == 0 ? rng() : rng() % 2 ? 1 + rng() % 40 : Count(rng, 0));
        Pair p;
        p.Build(rng, 1 + rng() % 30, rng() % 2 != 0);
        p.o[1].Elevation() = p.o[0].Elevation() = RandomHeight(rng);
        float r[2];
        const Run a = Logged(p.o[0], [&] { r[0] = originals[which](p.o[0].raw); });
        const Run b = Logged(p.o[1], [&] {
            if (which == 0) r[1] = p.o[1].As<cHippedRoofType>()->cHippedRoofType::RidgeHeight();
            else if (which == 1) r[1] = p.o[1].As<cHalfHippedRoofType>()->cHalfHippedRoofType::RidgeHeight();
            else if (which == 2) r[1] = p.o[1].As<cMansardRoofType>()->cMansardRoofType::RidgeHeight();
            else r[1] = p.o[1].As<cGlassGableRoofType>()->cGlassGableRoofType::RidgeHeight();
        });
        ++ctx.cases;
        const char *name = kNames[which == 3 ? kGlass : kHipped + which];
        if (Bits(r[0]) != Bits(r[1])) ctx.Fail("%s case %d: counts %d %d: original %08x, ours %08x", name, i, gCounts[0], gCounts[1], Bits(r[0]), Bits(r[1]));
        if (!SameRuns(a, b)) ctx.Fail("%s case %d: calls differ (%d / %d)", name, i, a.count, b.count);
        if (!p.Same()) ctx.Fail("%s case %d: object differs", name, i);
        float pitch;
        std::memcpy(&pitch, &p.o[0].Roof().mPitch, 4);
        ++drops[which][0.499f > pitch];
        if (which == 2) {
            const uint32_t smaller = (std::min)(static_cast<uint32_t>(gCounts[0]), static_cast<uint32_t>(gCounts[1]));
            ++caps[(smaller >> 1) > 8];
        }
        p.Free();
    }
    for (auto &k : drops) CheckCounts(ctx, "drop", k, 2);
    CheckCounts(ctx, "mansard top (under the cap, at it)", caps, 2);
}

// Slot 7 of the round types: shared_vf_7fc860 (the cone's and dome's: the floor under the first corner's tile) and the
// octogonal's 0x7fc8e0 (under the middle tile, rounded to even); corners of any value (NaNs, huge: the conversions'
// indefinite), any level, the elevation any bits, both x87 precisions. Compared: the object (the elevation at +0x4c),
// the calls (the tile). Paths: per class.
DIFF_TEST(RoundRoofTypes_ResizeHeights, 0x7fc8e0)
{
    std::mt19937 rng(0x4c543508);
    WorldScope world;
    using Fn = void(__thiscall *)(void *);
    const Fn originals[3] = {ctx.Original<Fn>(0x7fc860), ctx.Original<Fn>(0x7fc860), ctx.Original<Fn>(0x7fc8e0)};
    const uint32_t vtables[3] = {cConicalRoofType::kVTable, cDomeRoofType::kVTable, cOctogonalRoofType::kVTable};
    int paths[3] = {}, halves[2] = {};
    for (int i = 0; i < 30000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        const int which = (i >> 1) % 3;
        UseVTable(ctx, vtables[which], false, false, false);
        Object o[2];
        RandomObject(rng, o[0]);
        tRoofObject &roof = o[0].Roof();
        if (rng() % 3 == 0) { // ties: the middle on a half
            roof.mX0 = static_cast<float>(static_cast<int32_t>(rng() % 41) - 20) * 0.5f;
            roof.mX1 = static_cast<float>(static_cast<int32_t>(rng() % 41) - 20) * 0.5f;
            roof.mY0 = static_cast<float>(static_cast<int32_t>(rng() % 41) - 20) * 0.5f;
            roof.mY1 = static_cast<float>(static_cast<int32_t>(rng() % 41) - 20) * 0.5f;
        }
        if (rng() % 10 == 0) roof.mX0 = FromBits(0x4f000000u + rng() % 0x20000000u); // past int range
        roof.mLevel = rng() % 3 == 0 ? rng() : rng() % 4;
        std::memcpy(o[1].raw, o[0].raw, sizeof o[0].raw);
        gElevation = rng() % 4 == 0 ? SpecialFloat(rng) : RandomHeight(rng);
        const Run a = Logged(o[0], [&] { originals[which](o[0].raw); });
        const Run b = Logged(o[1], [&] {
            if (which == 0) o[1].As<cConicalRoofType>()->cConicalRoofType::ResizeHeights();
            else if (which == 1) o[1].As<cDomeRoofType>()->cDomeRoofType::ResizeHeights();
            else o[1].As<cOctogonalRoofType>()->cOctogonalRoofType::ResizeHeights();
        });
        ++ctx.cases;
        if (!SameRuns(a, b) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
            ctx.Fail("%s case %d: corners (%08x %08x) (%08x %08x): calls %d / %d (tile %d %d / %d %d), or object differs",
                     kNames[kConical + which], i, Bits(roof.mX0), Bits(roof.mY0), Bits(roof.mX1), Bits(roof.mY1), a.count,
                     b.count, static_cast<int32_t>(a.calls[0].a), static_cast<int32_t>(a.calls[0].b),
                     static_cast<int32_t>(b.calls[0].a), static_cast<int32_t>(b.calls[0].b));
        ++paths[which];
        if (which == 2) {
            const float middle = (roof.mX1 + roof.mX0) * 0.5f;
            ++halves[middle - std::floor(middle) == 0.5f];
        }
    }
    CheckCounts(ctx, "round types", paths, 3);
    CheckCounts(ctx, "octogonal middle (whole or other, a half)", halves, 2);
}

// Slot 9 of the round types (the height at a point, within a margin): conical 0x7fbf50, dome 0x7fc130, octogonal
// 0x7fc330; points around the extents, margins (negative too), pitches and floors of any value, both x87 precisions.
// Compared: the result's bits (the octogonal's NaNs folded), the calls, the object. Paths: per class, outside (the
// lowest float), or a height.
DIFF_TEST(RoundRoofTypes_InterpolatedHeight, 0x7fbf50)
{
    std::mt19937 rng(0x4c543509);
    using Fn = float(__thiscall *)(void *, float, float, float);
    const Fn originals[3] = {ctx.Original<Fn>(0x7fbf50), ctx.Original<Fn>(0x7fc130), ctx.Original<Fn>(0x7fc330)};
    const uint32_t vtables[3] = {cConicalRoofType::kVTable, cDomeRoofType::kVTable, cOctogonalRoofType::kVTable};
    int paths[3][3] = {};
    for (int i = 0; i < 90000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        const int which = (i >> 1) % 3;
        UseVTable(ctx, vtables[which], false, false, false);
        Object o[2];
        RandomObject(rng, o[0]);
        tRoofObject &roof = o[0].Roof();
        o[0].Elevation() = RandomHeight(rng);
        if (rng() % 2) { // a square, as the game builds them
            const float side = static_cast<float>(1 + rng() % 12);
            roof.mX1 = roof.mX0 + (rng() % 2 ? side : -side);
            roof.mY1 = roof.mY0 + (rng() % 2 ? side : -side);
        }
        std::memcpy(o[1].raw, o[0].raw, sizeof o[0].raw);
        const float margin = RandomMargin(rng);
        const float x = Around(rng, std::fmin(roof.mX0, roof.mX1), std::fmax(roof.mX0, roof.mX1), margin);
        const float y = Around(rng, std::fmin(roof.mY0, roof.mY1), std::fmax(roof.mY0, roof.mY1), margin);
        float r[2];
        const Run a = Logged(o[0], [&] { r[0] = originals[which](o[0].raw, x, y, margin); });
        difftest::FillStackBelow(4096); // ours must not find the original's triangle weights left on the stack
        const Run b = Logged(o[1], [&] {
            if (which == 0) r[1] = o[1].As<cConicalRoofType>()->cConicalRoofType::InterpolatedHeight(x, y, margin);
            else if (which == 1) r[1] = o[1].As<cDomeRoofType>()->cDomeRoofType::InterpolatedHeight(x, y, margin);
            else r[1] = o[1].As<cOctogonalRoofType>()->cOctogonalRoofType::InterpolatedHeight(x, y, margin);
        });
        ++ctx.cases;
        // The octogonal's NaNs folded on both sides (see the header): which of two NaNs its x87 sums keep is not
        // observable.
        const auto folded = [which](float v) { return which == 2 && v != v ? 0x7fc00000u : Bits(v); };
        if (folded(r[0]) != folded(r[1]) || !SameRuns(a, b) || std::memcmp(o[0].raw, o[1].raw, sizeof o[0].raw) != 0)
            ctx.Fail("%s case %d: corners (%08x %08x) (%08x %08x) point (%08x %08x) margin %08x: original %08x, ours %08x, "
                     "calls %d / %d, or object differs",
                     kNames[kConical + which], i, Bits(roof.mX0), Bits(roof.mY0), Bits(roof.mX1), Bits(roof.mY1), Bits(x),
                     Bits(y), Bits(margin), Bits(r[0]), Bits(r[1]), a.count, b.count);
        ++paths[which][r[0] == -FLT_MAX ? 0 : Bits(r[0]) == Bits(o[0].Elevation()) ? 1 : 2];
    }
    for (int k = 0; k < 3; ++k) CheckCounts(ctx, kNames[kConical + k], paths[k], 3);
}

// Slot 10 of the round types, shared_vf_3ec350 (no cell height: 0), against the three members; any point and margin.
DIFF_TEST(RoundRoofTypes_CellHeight, 0x3ec350)
{
    std::mt19937 rng(0x4c54350a);
    auto orig = ctx.Original<float(__thiscall *)(void *, float, float, float)>(0x3ec350);
    for (int i = 0; i < 3000; ++i) {
        Object o;
        RandomObject(rng, o);
        const float x = RandomCoordinate(rng), y = RandomCoordinate(rng), margin = RandomMargin(rng);
        const float want = orig(o.raw, x, y, margin);
        const float got[3] = {o.As<cConicalRoofType>()->cConicalRoofType::CellHeight(x, y, margin),
                              o.As<cDomeRoofType>()->cDomeRoofType::CellHeight(x, y, margin),
                              o.As<cOctogonalRoofType>()->cOctogonalRoofType::CellHeight(x, y, margin)};
        ++ctx.cases;
        for (int k = 0; k < 3; ++k)
            if (Bits(got[k]) != Bits(want)) ctx.Fail("%s case %d: original %08x, ours %08x", kNames[kConical + k], i, Bits(want), Bits(got[k]));
    }
}

// The glass gable's slot 8 (0x7fe620: the pitch is always 0.5) and slot 20 (0x7f7c20: the vertex's height lifted by
// 0.1, 0 off the grid): random objects, pitches, vertex indices inside and past the counts (the counts fakes, huge too),
// heights of any bits, both x87 precisions. Compared: the result's bits, the calls, the object and heights. Paths: on
// the grid or off it; the pitch under or over the eaves limit.
DIFF_TEST(GlassGableRoofType_Slots, 0x7f7c20)
{
    std::mt19937 rng(0x4c54350b);
    auto setPitch = ctx.Original<void(__thiscall *)(void *, float)>(0x7fe620);
    auto vertex = ctx.Original<float(__thiscall *)(void *, uint32_t, uint32_t)>(0x7f7c20);
    UseVTable(ctx, cGlassGableRoofType::kVTable, false, false, false);
    int grid[2] = {}, drops[2] = {};
    for (int i = 0; i < 30000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        const uint32_t xs = Count(rng, 0), ys = Count(rng, 0);
        gCounts[0] = static_cast<int32_t>(rng() % 10 == 0 ? rng() | 0x80000000u : xs);
        gCounts[1] = static_cast<int32_t>(rng() % 10 == 0 ? rng() | 0x80000000u : ys);
        Pair p;
        p.Build(rng, static_cast<size_t>(xs) * ys, rng() % 2 != 0);
        if (i % 4 == 0) { // slot 8
            const float pitch = RandomHeight(rng);
            const Run a = Logged(p.o[0], [&] { setPitch(p.o[0].raw, pitch); });
            const Run b = Logged(p.o[1], [&] { p.o[1].As<cGlassGableRoofType>()->cGlassGableRoofType::SetPitch(pitch); });
            ++ctx.cases;
            if (!SameRuns(a, b) || !p.Same()) ctx.Fail("SetPitch case %d (%08x): calls or object differ", i, Bits(pitch));
            p.Free();
            continue;
        }
        const bool inside = rng() % 4 != 0;
        const uint32_t vi = inside && xs ? rng() % xs : rng() % 3 == 0 ? rng() : xs + rng() % 3;
        const uint32_t vj = inside && ys ? rng() % ys : rng() % 3 == 0 ? rng() : ys + rng() % 3;
        const bool onGrid = vi < static_cast<uint32_t>(gCounts[0]) && vj < static_cast<uint32_t>(gCounts[1]);
        if (onGrid && (gCounts[0] != static_cast<int32_t>(xs) || gCounts[1] != static_cast<int32_t>(ys))) {
            p.Free(); // a huge count would index past the heights
            continue;
        }
        float r[2];
        const Run a = Logged(p.o[0], [&] { r[0] = vertex(p.o[0].raw, vi, vj); });
        const Run b = Logged(p.o[1], [&] { r[1] = p.o[1].As<cGlassGableRoofType>()->cGlassGableRoofType::VertexHeight(vi, vj); });
        ++ctx.cases;
        if (Bits(r[0]) != Bits(r[1]) || !SameRuns(a, b) || !p.Same())
            ctx.Fail("VertexHeight case %d (%u, %u of %d by %d): original %08x, ours %08x, calls %d / %d, or object differs", i,
                     vi, vj, gCounts[0], gCounts[1], Bits(r[0]), Bits(r[1]), a.count, b.count);
        ++grid[onGrid];
        if (onGrid) {
            float pitch;
            std::memcpy(&pitch, &p.o[0].Roof().mPitch, 4);
            ++drops[0.499f > pitch];
        }
        p.Free();
    }
    CheckCounts(ctx, "glass vertex (off, on the grid)", grid, 2);
    CheckCounts(ctx, "glass vertex drop", drops, 2);
}

// 0x7f6660 (__cdecl, the mansard's heights): every count from 1 to 40 either way (the cap at 7 reached), and huge-ish
// grids; the vector filled with the same random bits first. Compared: every height. Paths: the cap reached or not.
DIFF_TEST(MansardHeights, 0x7f6660)
{
    std::mt19937 rng(0x4c54350c);
    auto orig = ctx.Original<void(__cdecl *)(uint32_t, uint32_t, std::vector<float> *)>(0x7f6660);
    int caps[2] = {};
    for (int i = 0; i < 6000; ++i) {
        const uint32_t xs = i < 1600 ? 1 + i % 40 : 1 + rng() % 70, ys = i < 1600 ? 1 + i / 40 : 1 + rng() % 70;
        std::vector<float> h[2];
        h[0].resize(static_cast<size_t>(xs) * ys);
        for (float &v : h[0]) v = FromBits(rng());
        h[1] = h[0];
        orig(xs, ys, &h[0]);
        BuildMansardHeights(xs, ys, &h[1]);
        ++ctx.cases;
        if (std::memcmp(h[0].data(), h[1].data(), h[0].size() * 4) != 0) ctx.Fail("%u by %u: heights differ", xs, ys);
        ++caps[((std::min)(xs, ys) >> 1) > 8];
    }
    CheckCounts(ctx, "mansard heights cap", caps, 2);
}

// 0x7ffd50 (__cdecl, the mansard's hip edges at a vertex): every vertex of every grid up to 24 by 24 (one past its
// edges too), and random words. Compared: the result. Paths: no edge, each answer.
DIFF_TEST(MansardHipEdges, 0x7ffd50)
{
    std::mt19937 rng(0x4c54350d);
    auto orig = ctx.Original<uint8_t(__cdecl *)(uint32_t, uint32_t, uint32_t, uint32_t)>(0x7ffd50);
    int answers[256] = {};
    auto check = [&](uint32_t i, uint32_t j, uint32_t xs, uint32_t ys) {
        const uint8_t a = orig(i, j, xs, ys), b = MansardHipEdges(i, j, xs, ys);
        ++ctx.cases;
        if (a != b) ctx.Fail("(%u, %u) of %u by %u: original %02x, ours %02x", i, j, xs, ys, a, b);
        ++answers[a];
    };
    for (uint32_t xs = 0; xs <= 24; ++xs)
        for (uint32_t ys = 0; ys <= 24; ++ys)
            for (uint32_t j = 0; j <= ys; ++j)
                for (uint32_t i = 0; i <= xs; ++i) check(i, j, xs, ys);
    for (int k = 0; k < 20000; ++k) check(rng() % 2 ? rng() : rng() % 64, rng() % 2 ? rng() : rng() % 64, rng() % 2 ? rng() : rng() % 64, rng() % 2 ? rng() : rng() % 64);
    const int kAnswers[5] = {0, 5, 6, 9, 10};
    for (int a : kAnswers)
        if (answers[a] == 0) ctx.Fail("answer %02x never given", a);
}

// 0x7fda60 (__cdecl, the point in a quad split along its 0-2 diagonal): random quads (squares, skewed, degenerate,
// specials), points on the corners and edges, inside, outside, both x87 precisions. Compared: the result. Paths: in or
// out.
DIFF_TEST(RoofQuadHolds, 0x7fda60)
{
    std::mt19937 rng(0x4c54350e);
    auto orig = ctx.Original<bool(__cdecl *)(const float *, const std::vector<tRoofPoint> *)>(0x7fda60);
    int paths[2] = {};
    for (int i = 0; i < 60000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        std::vector<tRoofPoint> quad(4);
        if (rng() % 2) {
            const float x0 = RandomCoordinate(rng), y0 = RandomCoordinate(rng);
            const float w = static_cast<float>(rng() % 9) * 0.5f, h = static_cast<float>(rng() % 9) * 0.5f;
            quad = {{x0, y0}, {x0 + w, y0}, {x0 + w, y0 + h}, {x0, y0 + h}};
            if (rng() % 2) std::reverse(quad.begin(), quad.end());
            if (rng() % 3 == 0) quad[rng() % 4].x += static_cast<float>(static_cast<int32_t>(rng() % 9) - 4) * 0.25f;
        } else {
            for (tRoofPoint &c : quad) c = {RandomCoordinate(rng), RandomCoordinate(rng)};
        }
        float point[2];
        switch (rng() % 4) {
        case 0: {
            const tRoofPoint &c = quad[rng() % 4];
            point[0] = c.x;
            point[1] = c.y;
            break;
        }
        case 1: { // on an edge's middle
            const int k = static_cast<int>(rng() % 4);
            point[0] = (quad[k].x + quad[(k + 1) % 4].x) * 0.5f;
            point[1] = (quad[k].y + quad[(k + 1) % 4].y) * 0.5f;
            break;
        }
        case 2: // somewhere between the corners
            point[0] = (quad[0].x + quad[2].x) * (static_cast<float>(rng() % 9) / 8.0f);
            point[1] = (quad[1].y + quad[3].y) * (static_cast<float>(rng() % 9) / 8.0f);
            break;
        default:
            point[0] = RandomCoordinate(rng);
            point[1] = RandomCoordinate(rng);
            break;
        }
        if (rng() % 6 == 0) point[rng() % 2] = std::nextafter(point[0], rng() % 2 ? INFINITY : -INFINITY);
        const bool a = orig(point, &quad), b = RoofQuadHolds(point, &quad);
        ++ctx.cases;
        if (a != b)
            ctx.Fail("case %d: point (%08x %08x) quad (%08x %08x) (%08x %08x) (%08x %08x) (%08x %08x): original %d, ours %d", i,
                     Bits(point[0]), Bits(point[1]), Bits(quad[0].x), Bits(quad[0].y), Bits(quad[1].x), Bits(quad[1].y),
                     Bits(quad[2].x), Bits(quad[2].y), Bits(quad[3].x), Bits(quad[3].y), a, b);
        ++paths[a];
    }
    CheckCounts(ctx, "quad (out, in)", paths, 2);
}
