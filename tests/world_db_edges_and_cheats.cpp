// Differential tests for:
// 1. nTSWorld::LotEdges::MarkRoadSide (0xd16a90) and its 7 helpers (0xd15ea0, 0xd16570, 0xd15790, 0xd158c0,
//    0xd15b10, 0xd15c60, 0xd169a0, 0xd15f60) in src/world/cWorldDB.cpp.
// 2. cHighestAllowedLevelCheat (0xd14ed0, 0xd15060, 0xd14ec0) and cRoofSlopeFactorCheat (0xd14f50, 0xd15070,
//    shared_vf_774210) through their real compiler vtables.
// 3. The 4 change-record classes (cFloorPatternChange 0xebb6cc, cFloorElevationChange 0xebb6dc,
//    cTerrainElevationChange 0xebb6ec, cFloorVisibilityChange 0xebb6fc) through their real compiler vtables.
//
// Narrowings:
// - In MarkRoadSide (0xd16a90), when FindOccupantsInRect returns != 1 occupant or QI(0xabd4c3f4) fails, the original
//   leaves `isIntersection` uninitialised on the stack (0xd16c17, ORIGINAL-BUG); the test ensures the first tile of a
//   side returns a valid road occupant so both sides have a defined `isIntersection`, while also testing 0/2-occupant
//   and failed-QI cases on subsequent tiles after `isIntersection` is set, and tests all 16 connection masks, all 4
//   sides, all 4 rotations, european vs non-european, visited-bit skipping, IsInside true/false, and FindPattern null
//   vs non-null.
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "rz/cRZString.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhood.h"
#include "world/WorldMessageData.h"
#include "world/cWorldDB.h"

#include <cmath>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using nTSWorld::LotEdges;
using nTSWorld::WorldName;
using nTSWorld::WorldTile;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

uint32_t Bits(float f)
{
    uint32_t b;
    std::memcpy(&b, &f, sizeof b);
    return b;
}

void LogStr(const char *s)
{
    if (!s) {
        Ev(0xffffffffu);
        return;
    }
    const size_t n = std::strlen(s);
    Ev(static_cast<uint32_t>(n));
    for (size_t i = 0; i < n; ++i) Ev(static_cast<uint8_t>(s[i]));
}

// ---- LotEdges::MarkRoadSide (0xd16a90 + 7 helpers) ----

enum : unsigned {
    kCatalog = 0,
    kNeighborhood,
    kOccupantMgr,
    kLot,
    kBaseLot,
    kWorld,
    kOcc1,
    kOcc2,
    kRoadFace,
};

struct FakeProduct {
    void **vt;
    unsigned idx;
};
constexpr unsigned kMaxProducts = 40;
void *gProductVTable[8] = {};
FakeProduct gProducts[kMaxProducts] = {};

struct RoadEnv {
    uint32_t seed = 0;
    int32_t bounds[4] = {};
    int32_t maxX = 0, maxY = 0;
    uint32_t rotation = 0;
    bool european = false;
    uint32_t connMask = 0; // 4 bits per tile
    uint32_t tileSeq = 0;
    bool allowNullPattern = false;
    std::vector<std::string> productNames;
} gRoad;

uint32_t __fastcall FakeFindOccupants(void *, void *, const int32_t *rect, uint8_t typeMask, void *outVec)
{
    Ev(0x100au);
    for (int i = 0; i < 4; ++i) Ev(static_cast<uint32_t>(rect[i]));
    Ev(typeMask);
    auto *vec = static_cast<std::vector<void *, GZServiceAllocator<void *>> *>(outVec);
    const uint32_t seq = gRoad.tileSeq++;
    // First tile on a side always returns 1 occupant so original's `isIntersection` is initialised.
    const uint32_t mode = seq == 0 ? 1u : ((gRoad.seed + seq * 7u) % 6u);
    if (mode == 0) {
        // 0 occupants
    } else if (mode == 5) {
        // 2 occupants
        ++F(kOcc1).refs;
        ++F(kOcc2).refs;
        vec->push_back(&F(kOcc1));
        vec->push_back(&F(kOcc2));
    } else {
        // 1 occupant
        ++F(kOcc1).refs;
        vec->push_back(&F(kOcc1));
    }
    return 1u;
}

uint32_t FakeOccQI(Obj *, uint32_t *a)
{
    Ev(0x1000u);
    Ev(a[0]);
    if (a[0] != 0xabd4c3f4u) return 0u;
    // Fail QI on some later tiles after isIntersection is already set.
    if (gRoad.tileSeq > 1 && ((gRoad.seed + gRoad.tileSeq) % 7u) == 0) return 0u;
    ++F(kRoadFace).refs;
    void *face = &F(kRoadFace);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &face, sizeof face);
    return 1u;
}

uint32_t FakeHasRoadConn(Obj *, uint32_t *a)
{
    Ev(0x1012u);
    Ev(a[0]);
    const uint32_t bit = (gRoad.connMask >> ((a[0] + gRoad.tileSeq) & 3u)) & 1u;
    return 0x5a5a5a00u | bit;
}

WorldName *__fastcall FakeEmptyPattern(void *, void *, WorldName *out)
{
    Ev(0x1028u);
    out->text = "empty_floor";
    return out;
}

uint32_t __fastcall FakeIsInside(void *, void *, const WorldTile *tile)
{
    Ev(0x1047u);
    Ev(static_cast<uint32_t>(tile->x));
    Ev(static_cast<uint32_t>(tile->y));
    Ev(static_cast<uint32_t>(tile->level));
    const bool inside = tile->x >= 0 && tile->x <= gRoad.maxX && tile->y >= 0 && tile->y <= gRoad.maxY;
    return 0x5a5a5a00u | (inside ? 1u : 0u);
}

void __fastcall FakeSetFloorPatternQuiet(void *, void *, const WorldName *name, const WorldTile *tile)
{
    Ev(0x1011u);
    LogStr(name ? name->text : nullptr);
    Ev(static_cast<uint32_t>(tile->x));
    Ev(static_cast<uint32_t>(tile->y));
    Ev(static_cast<uint32_t>(tile->level));
    Ev(static_cast<uint8_t>(tile->segments));
}

void __fastcall FakeSetByteTile(void *, void *, uint8_t value, const WorldTile *tile)
{
    Ev(0x101cu);
    Ev(value);
    Ev(static_cast<uint32_t>(tile->x));
    Ev(static_cast<uint32_t>(tile->y));
    Ev(static_cast<uint32_t>(tile->level));
    Ev(static_cast<uint8_t>(tile->segments));
}

const char *__fastcall FakeProductPatternName(FakeProduct *self, void *)
{
    Ev(0x1070u);
    Ev(self->idx);
    return gRoad.productNames[self->idx].c_str();
}

void *__fastcall FakeFindPattern(void *, void *, uint32_t type, const char *name, bool orDefault)
{
    Ev(0x102au);
    Ev(type);
    LogStr(name);
    Ev(orDefault ? 1u : 0u);
    if (gRoad.allowNullPattern && name && std::strstr(name, "incorner")) return nullptr;
    for (size_t i = 0; i < gRoad.productNames.size(); ++i) {
        if (gRoad.productNames[i] == name) return &gProducts[i];
    }
    if (gRoad.productNames.size() < kMaxProducts) {
        const unsigned idx = static_cast<unsigned>(gRoad.productNames.size());
        gRoad.productNames.emplace_back(name ? name : "");
        gProductVTable[7] = reinterpret_cast<void *>(&FakeProductPatternName);
        gProducts[idx] = {gProductVTable, idx};
        return &gProducts[idx];
    }
    return &gProducts[0];
}

int __cdecl StubAtexit(void(__cdecl *)()) { return 0; }
void *__cdecl EdgeGameNew(size_t n) { return ::operator new(n); }
void __cdecl EdgeGameDelete(void *p) { ::operator delete(p); }

// Restores the image's static cRZString at 0x1107e24 ("european_", normally built by XC init 0x140f00) and the
// 0xd15f60 magic-static block (0x1107e50..0x1107ff4) after the test.
struct RoadStaticsScope {
    uint8_t saved[0x1d4];
    RoadStaticsScope()
    {
        std::memcpy(saved, GameAddress<void>(0x1107e24), sizeof saved);
        auto *euro = GameAddress<cRZString>(0x1107e24);
        euro->Construct("european_");
    }
    ~RoadStaticsScope()
    {
        // Destroy any allocated strings in the static block before restoring original zero bytes.
        for (uint32_t rva : {0x1107e24u, 0x1107e50u, 0x1107e70u, 0x1107e90u, 0x1107eb0u, 0x1107ed4u, 0x1107ef8u,
                             0x1107f1cu, 0x1107f40u, 0x1107f64u, 0x1107f88u, 0x1107facu, 0x1107fd0u}) {
            auto *s = GameAddress<cRZString>(rva);
            if (*reinterpret_cast<uint32_t *>(s) != 0) s->Destruct();
        }
        std::memcpy(GameAddress<void>(0x1107e24), saved, sizeof saved);
    }
};

DIFF_TEST(WorldDB_LotEdges_MarkRoadSide, 0xd16a90)
{
    // Covers 0xd16a90 and its 7 helpers: 0xd15ea0, 0xd16570, 0xd15790, 0xd158c0, 0xd15b10, 0xd15c60, 0xd169a0, 0xd15f60.
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    for (uint32_t cell : {svcfx::kAppCell, 0x10cc45cu}) globals.SetWord(cell, 0);
    shape::CodePatch atexitPatch(0x824cbe, shape::CodeOf(&StubAtexit));
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&EdgeGameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&EdgeGameDelete));
    shape::CodePatch gameDeleteUnsized(0x82540f, shape::CodeOf(&EdgeGameDelete));
    RoadStaticsScope roadStatics;

    // Run 64 deterministic cases covering all 16 connection masks, all 4 sides, all 4 rotations, european true/false,
    // and multi-side visited-bit overlap.
    for (uint32_t seed = 0; seed < 64; ++seed) {
        Blob blobs[2];
        for (int ours = 0; ours < 2; ++ours) {
            svcfx::ResetAll();
            gRoad = {};
            gRoad.seed = seed;
            gRoad.bounds[0] = static_cast<int32_t>((seed >> 2) & 3u);
            gRoad.bounds[1] = static_cast<int32_t>((seed >> 4) & 3u);
            gRoad.bounds[2] = gRoad.bounds[0] + 1 + static_cast<int32_t>(seed % 3u);
            gRoad.bounds[3] = gRoad.bounds[1] + 1 + static_cast<int32_t>((seed / 3u) % 3u);
            gRoad.maxX = (gRoad.bounds[2] - gRoad.bounds[0]) * 10 - 1;
            gRoad.maxY = (gRoad.bounds[3] - gRoad.bounds[1]) * 10 - 1;
            // Shrink maxX/maxY on some seeds so IsInside returns false on edge tiles.
            if (seed % 5 == 0) gRoad.maxX = (std::max)(0, gRoad.maxX - 3);
            gRoad.rotation = seed & 3u;
            gRoad.european = (seed & 1u) != 0;
            gRoad.connMask = seed & 0xfu;
            gRoad.allowNullPattern = (seed % 7u) == 0;

            F(kOccupantMgr).table[10] = reinterpret_cast<void *>(&FakeFindOccupants);
            F(kOcc1).Set(0, "dp", 0, &FakeOccQI);
            F(kRoadFace).Set(18, "d", 0, &FakeHasRoadConn);
            F(kWorld).table[40] = reinterpret_cast<void *>(&FakeEmptyPattern);
            F(kWorld).table[71] = reinterpret_cast<void *>(&FakeIsInside);
            F(kWorld).table[17] = reinterpret_cast<void *>(&FakeSetFloorPatternQuiet);
            F(kWorld).table[28] = reinterpret_cast<void *>(&FakeSetByteTile);
            F(kCatalog).table[42] = reinterpret_cast<void *>(&FakeFindPattern);

            // Build LotEdges directly (constructor fields set identically on both sides).
            alignas(8) uint8_t storage[sizeof(LotEdges)];
            std::memset(storage, 0, sizeof storage);
            auto *edges = reinterpret_cast<LotEdges *>(storage);
            // Placement-construct std::vector<bool> at +0x38.
            ::new (&edges->mVisited) std::vector<bool>(
                static_cast<size_t>((gRoad.bounds[3] - gRoad.bounds[1]) * (gRoad.bounds[2] - gRoad.bounds[0])), false);
            edges->mCatalog.Assign(reinterpret_cast<cITSCatalog *>(&F(kCatalog)));
            edges->mNeighborhood.Assign(reinterpret_cast<cITSNeighborhood *>(&F(kNeighborhood)));
            edges->mObjectQuery.Assign(reinterpret_cast<cIGZUnknown *>(&F(kOccupantMgr)));
            edges->mLot.Assign(reinterpret_cast<cITSLotInfo *>(&F(kLot)));
            edges->mWorld.Assign(reinterpret_cast<nTSWorld::cIWorldDB *>(&F(kWorld)));
            edges->mEuropean = gRoad.european;
            for (int i = 0; i < 4; ++i) edges->mBounds[i] = gRoad.bounds[i];
            edges->mWorldMaxX = gRoad.maxX;
            edges->mWorldMaxY = gRoad.maxY;
            edges->mNeighborhoodWidth = 64;
            edges->mNeighborhoodHeight = 64;
            edges->mRotation = gRoad.rotation;

            svcfx::gEv.clear();
            const int32_t sideA = static_cast<int32_t>(seed % 4u);
            const int32_t sideB = static_cast<int32_t>((seed + 1u) % 4u);
            if (ours) {
                edges->MarkRoadSide(sideA);
                if (seed % 2 == 0) {
                    gRoad.tileSeq = 0;
                    edges->MarkRoadSide(sideB); // hits mVisited[bitIdx] == true at shared corner
                }
            } else {
                auto orig = ctx.Original<void(__thiscall *)(void *, int32_t)>(0xd16a90);
                orig(edges, sideA);
                if (seed % 2 == 0) {
                    gRoad.tileSeq = 0;
                    orig(edges, sideB);
                }
            }

            Blob &b = blobs[ours];
            b.push_back(static_cast<uint32_t>(svcfx::gEv.size()));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            for (size_t i = 0; i < edges->mVisited.size(); ++i) b.push_back(edges->mVisited[i] ? 1u : 0u);
            for (unsigned id : {kCatalog, kNeighborhood, kOccupantMgr, kLot, kWorld, kOcc1, kOcc2, kRoadFace})
                b.push_back(static_cast<uint32_t>(F(id).refs));

            edges->~LotEdges();
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "LotEdges::MarkRoadSide", seed)) return;
    }
}

// ---- World Cheats (0xd14ed0, 0xd15060, 0xd14ec0, 0xd14f50, 0xd15070, shared_vf_774210) ----

enum : unsigned {
    kArgs = 0,
    kParser,
    kCheatWorld,
    kCheatRoofs,
    kCheatParts,
};

const char *gCheatArgStr = "45";
int32_t gParsedInt = 5;
float gParsedFloat = 45.0f;
bool gHasRoofs = true;

const char *const *__fastcall FakePositionalExactly(void *, void *, uint32_t count)
{
    Ev(0x200bu);
    Ev(count);
    return &gCheatArgStr;
}

int32_t __fastcall FakeEvalInt(void *, void *, const char *text)
{
    Ev(0x2020u);
    LogStr(text);
    return gParsedInt;
}

float __fastcall FakeEvalFloat(void *, void *, const char *text)
{
    Ev(0x201fu);
    LogStr(text);
    return gParsedFloat;
}

void __fastcall FakeSetMinGrade(void *, void *, int32_t value)
{
    Ev(0x20200u);
    Ev(static_cast<uint32_t>(value));
}

void *__fastcall FakeGetRoofs(void *, void *)
{
    Ev(0x2024u);
    return gHasRoofs ? &F(kCheatRoofs) : nullptr;
}

void *__fastcall FakeGetPartitions(void *, void *)
{
    Ev(0x2027u);
    return &F(kCheatParts);
}

void __fastcall FakeSetPitch(void *, void *, float pitch)
{
    Ev(0x2011u);
    Ev(Bits(pitch));
}

void __fastcall FakeRepostWalls(void *, void *, int32_t kind)
{
    Ev(0x2056u);
    Ev(static_cast<uint32_t>(kind));
}

template <class T> void RunCheatSlots(difftest::Context &ctx, uint32_t execRva, uint32_t nameRva, uint32_t descRva,
                                      bool testNullWorld, bool testNullRoofs)
{
    svcfx::Globals globals;
    globals.SetWord(0x10c9378u, 0); // no framework when world is null

    // Verify GetName and GetDescription through our vtable vs original RVAs.
    {
        T oursObj;
        auto *cmd = static_cast<nGZCommandParser::cICommand *>(&oursObj);
        const char *oursName = cmd->GetName();
        const char *origName = ctx.Original<const char *(__thiscall *)(void *)>(nameRva)(&oursObj);
        ++ctx.cases;
        if (std::strcmp(oursName, origName) != 0)
            ctx.Fail("GetName mismatch: orig '%s' vs ours '%s'", origName, oursName);

        const char *oursDesc = cmd->GetHelp(0); // calls virtual slot 10 GetDescription()
        const char *origDesc = ctx.Original<const char *(__thiscall *)(void *)>(descRva)(&oursObj);
        ++ctx.cases;
        // Both cheats' descriptions are sentences of our own (DEVIATION(prose)): there is one, other than the game's, and a
        // leading "[level]" syntax is kept.
        const size_t syntax = origDesc[0] == '[' ? std::strcspn(origDesc, "]") + 1 : 0;
        if (!oursDesc[0] || std::strcmp(oursDesc, origDesc) == 0 || std::strncmp(oursDesc, origDesc, syntax) != 0)
            ctx.Fail("GetDescription: orig '%s' vs ours '%s'", origDesc, oursDesc);

        // Verify base cCheatCommand slots through our vtable (QI, AddRef, Release, SetContext, GetParser).
        void *out = nullptr;
        ++ctx.cases;
        if (!cmd->QueryInterface(cCheatCommand::kIid, &out) || out != cmd || oursObj.mRefCount != 1)
            ctx.Fail("QI(kIid) failed");
        if (cmd->QueryInterface(0xdeadbeefu, &out)) ctx.Fail("QI(unknown) succeeded");
        cmd->SetContext(reinterpret_cast<nGZCommandParser::cIBaseParser *>(&F(kParser)), nullptr);
        if (oursObj.GetParser() != &F(kParser)) ctx.Fail("SetContext/GetParser mismatch");
        if (cmd->ChecksSwitches() || cmd->GetLevelOffset() != 0) ctx.Fail("ChecksSwitches/GetLevelOffset mismatch");
        // Verify AddRef/Release lifecycle on heap instance.
        auto *heapCmd = new T();
        heapCmd->AddRef();
        heapCmd->AddRef();
        if (heapCmd->Release() != 1 || heapCmd->Release() != 0) ctx.Fail("AddRef/Release lifecycle failed");
    }

    // Verify Execute across edge and random values.
    static const int32_t kIntCases[] = {-5, 0, 3, 4, 5, 16, 255};
    static const float kFloatCases[] = {-10.0f, 0.0f, 14.9f, 15.0f, 22.5f, 45.0f, 60.0f, 75.0f, 75.1f, 120.0f};
    const int nCases = testNullWorld ? 12 : 7;
    for (int i = 0; i < nCases; ++i) {
        Blob blobs[2];
        for (int ours = 0; ours < 2; ++ours) {
            svcfx::ResetAll();
            gParsedInt = kIntCases[i % 7];
            gParsedFloat = kFloatCases[i % 10];
            gHasRoofs = !(testNullRoofs && i == 11);
            const bool nullWorld = testNullWorld && i == 10;

            F(kArgs).table[11] = reinterpret_cast<void *>(&FakePositionalExactly);
            F(kParser).table[32] = reinterpret_cast<void *>(&FakeEvalInt);
            F(kParser).table[31] = reinterpret_cast<void *>(&FakeEvalFloat);
            F(kCheatWorld).table[32] = reinterpret_cast<void *>(&FakeSetMinGrade);
            F(kCheatWorld).table[36] = reinterpret_cast<void *>(&FakeGetRoofs);
            F(kCheatWorld).table[39] = reinterpret_cast<void *>(&FakeGetPartitions);
            F(kCheatRoofs).table[17] = reinterpret_cast<void *>(&FakeSetPitch);
            F(kCheatParts).table[86] = reinterpret_cast<void *>(&FakeRepostWalls);

            globals.SetWord(0x10cc45cu, nullWorld ? 0u : P(&F(kCheatWorld)));
            svcfx::gEv.clear();

            T obj;
            obj.SetContext(reinterpret_cast<nGZCommandParser::cIBaseParser *>(&F(kParser)), nullptr);
            auto *args = reinterpret_cast<nGZCommandParser::cIArguments *>(&F(kArgs));
            if (ours) {
                static_cast<nGZCommandParser::cICommand *>(&obj)->Execute(args);
            } else {
                // Original calls slot 11 (GetParser) through this->vtable, which is valid on our object too.
                ctx.Original<void(__thiscall *)(void *, void *)>(execRva)(&obj, args);
            }
            blobs[ours].push_back(static_cast<uint32_t>(svcfx::gEv.size()));
            blobs[ours].insert(blobs[ours].end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "WorldDB cheat Execute", static_cast<uint32_t>(i))) return;
    }
}

DIFF_TEST(WorldDB_Cheats, 0xd14ed0)
{
    // Covers 0xd14ed0, 0xd15060, 0xd14ec0 (cHighestAllowedLevelCheat) and 0xd14f50, 0xd15070, 0x774210
    // (cRoofSlopeFactorCheat).
    RunCheatSlots<cHighestAllowedLevelCheat>(ctx, 0xd14ed0, 0xd15060, 0xd14ec0, false, false);
    RunCheatSlots<cRoofSlopeFactorCheat>(ctx, 0xd14f50, 0xd15070, 0x774210, true, true);
}

// ---- Change-record classes through real vtables ----

template <class T> void CheckChangeRecord(difftest::Context &ctx, uint32_t expectedVTableRva, uint32_t iid)
{
    auto *rec = new T();
    const uint32_t vtWord = vtpair::WordAt(rec, 0);
    ++ctx.cases;
    if (!vtpair::IsTableOf(vtWord, vtpair::Side::Ours, expectedVTableRva))
        ctx.Fail("vtable for 0x%x not registered in vt_pairs", expectedVTableRva);
    void *out = nullptr;
    if (!rec->QueryInterface(iid, &out) || out != rec || rec->mRefCount != 1) ctx.Fail("QI(own) failed");
    out = nullptr;
    if (!rec->QueryInterface(1u, &out) || out != rec || rec->mRefCount != 2) ctx.Fail("QI(cIGZUnknown) failed");
    if (rec->QueryInterface(0xdeadbeefu, &out)) ctx.Fail("QI(unknown) succeeded");
    if (rec->Release() != 1 || rec->Release() != 0) ctx.Fail("Release failed");
}

DIFF_TEST(WorldDB_ChangeRecords, 0xd112a0)
{
    // Covers our real compiler vtables for 0xebb6cc (0xd112a0), 0xebb6dc (0xd11260), 0xebb6ec (0xd11320),
    // 0xebb6fc (0xd112e0).
    CheckChangeRecord<nTSWorld::cFloorPatternChange>(ctx, 0xebb6cc, nTSWorld::cFloorPatternChange::kIid);
    CheckChangeRecord<nTSWorld::cFloorElevationChange>(ctx, 0xebb6dc, nTSWorld::cFloorElevationChange::kIid);
    CheckChangeRecord<nTSWorld::cTerrainElevationChange>(ctx, 0xebb6ec, nTSWorld::cTerrainElevationChange::kIid);
    CheckChangeRecord<nTSWorld::cFloorVisibilityChange>(ctx, 0xebb6fc, nTSWorld::cFloorVisibilityChange::kIid);
}

} // namespace
