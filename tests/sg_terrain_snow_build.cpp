// nTSSG::cTerrainSnowGeometryNode snow-mesh builders (lane 261212b, WL-4Sb; src/sg/cTerrainSnowGeometryBuild.cpp)
// against the original.
//
//   SG_TerrainSnow_Generate      end-to-end differential test of Generate (slot 7, 0x321f3c -> 0x321f50 -> 0x320890)
//                                covering BuildGroundMesh (0x31f5b0), SnapBoundaryVertices (0x321f70),
//                                FindEdgeBoundaryPoint (0x3218f0), FindCornerBoundaryPoint (0x322940),
//                                RaiseWallSnow (0x322220), ComputeVertexNormals (0x31faf0), SmoothVertexNormals
//                                (0x320500), BuildCornerArcs (0x3221d0), BuildCornerArc (0x3226f0),
//                                BuildInnerCornerArc (0x31d110), BuildOuterCornerArc (0x31dc30),
//                                BuildCurvedPoolArcs (0x31cdc0), BuildCurvedPoolArc (0x31c9c0),
//                                CurvedPoolArcCenter (0x31fa00), and all four cell-triangle emitters
//                                (0x31c4c0/0x31e6a0, 0x31c4f0/0x31e750, 0x31c540/0x31e810, 0x31c570/0x31e8c0).
//   SG_TerrainSnow_BuildHelpers  direct differential tests of individual helpers across all corner quadrants (3, 6, 9,
//                                12), curved-pool directions (0, 2, 4, 6, invalid), OOB/room/deck guards, normal
//                                computation & smoothing, and edge/corner boundary edge cases (including closedCount == 3
//                                with all 4 blocked). RaiseWallSnow (0x322220) is exercised through SG_TerrainSnow_Generate
//                                with pinned/unpinned vertices and non-zero levels.
//
// Narrowings (with exact instruction RVAs):
// - Generate (0x321f3c) and BuildGroundMesh (0x31f5b0) are tested with non-negative integer lot sizes GetMaxXF/GetMaxYF
//   in [0, 4] (valid game lots are positive integer sizes; negative sizes would underflow the vector resize at
//   0x31f6d0).
// - BuildInnerCornerArc (0x31d110) and BuildOuterCornerArc (0x31dc30) are tested with valid corner quadrants (3, 6, 9,
//   12), the only values TileEdgeIterator::Get (0x7f1a40) yields; the original's default switch arm at 0x31d24c /
//   0x31dd92 reads uninitialised stack slots (UB).
// - GroundHeightAt (0x7e4680), IsLevelBelowDeckFoundation (0x7e0430), DividesRoomKind1 (0x7ef660), IsKind3 (0x7ef7b0),
//   HasSkyExemptObject (0x7dff80), and HasRoadOrSidewalkAt (0x7e1420) are stood in on both sides with deterministic
//   hashed answers (non-degenerate terrain heights so normal normalisation never divides by zero).
#include "sg_light_snow_fixture.h"

#include "sg/cTerrainSnowGeometryNode.h"
#include "sg/cWorldCurvedPoolQueries.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"

#include <bit>
#include <cstring>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;
using mgfx::FaceSlots;
using Node = nTSSG::cTerrainSnowGeometryNode;
using Face = nTSSG::cITerrainSnowGeometryNode;
using Vertex = nTSSG::TerrainSnowVertex;

constexpr uint32_t kFaceOffset = 0x178;
constexpr uint32_t kWorldCell2 = 0x10cc298;
constexpr uint32_t kWallPartitionsCell = 0x10cc2b0;

// ---- extended interface tables for terrain snow mesh building ----
constexpr std::array<Slot, 101> MakeBuildWorldSlots()
{
    auto s = lsfx::MakeWorldSlots();
    s[38] = {0, Ret::Int, true, "GetCurvedPools", ""};
    return s;
}
constexpr auto kBuildWorldSlots = MakeBuildWorldSlots();
constexpr drawfx::Iface kBuildWorld{"TerrainSnowWorldDB", 101, kBuildWorldSlots.data(), false, drawfx::kTestTable};

constexpr std::array<Slot, 13> MakeBuildSupportSlots()
{
    auto s = FaceSlots<13>();
    s[10] = {1, Ret::Int, true, "IsOutside", "W3"};
    s[11] = {2, Ret::Int, true, "IsOpenFloorAt", "W3a"};
    s[12] = {2, Ret::Int, true, "IsOpenFloor", "W3a"};
    return s;
}
constexpr auto kBuildSupportSlots = MakeBuildSupportSlots();
constexpr drawfx::Iface kBuildSupport{"TerrainSnowOutsideSupport", 13, kBuildSupportSlots.data(), false,
                                      drawfx::kTestTable};

constexpr std::array<Slot, 81> MakeBuildPartitionSlots()
{
    auto s = FaceSlots<81>();
    s[50] = {1, Ret::Int, true, "GetWallId", "W6"};
    s[55] = {0, Ret::Int, true, "SegmentCount", ""};
    s[56] = {2, Ret::Int, true, "GetSegment", "au"};
    s[79] = {3, Ret::Int, true, "GetRoomAtTile", "W3uu"};
    s[80] = {3, Ret::Int, true, "GetRoomAtPosition", "W3uu"};
    return s;
}
constexpr auto kBuildPartitionSlots = MakeBuildPartitionSlots();
constexpr drawfx::Iface kBuildPartitions{"TerrainSnowPartitionManager", 81, kBuildPartitionSlots.data(), false,
                                         drawfx::kTestTable};

constexpr std::array<Slot, 12> MakeCurvedPoolSlots()
{
    auto s = FaceSlots<12>();
    s[10] = {1, Ret::Int, true, "GetPool", "u"};
    s[11] = {1, Ret::Int, true, "ListPools", "a"};
    return s;
}
constexpr auto kCurvedPoolSlots = MakeCurvedPoolSlots();
constexpr drawfx::Iface kCurvedPools{"TerrainSnowCurvedPools", 12, kCurvedPoolSlots.data(), false, drawfx::kTestTable};

constexpr std::array<Slot, 59> MakeBuildSystemSlots()
{
    auto s = FaceSlots<59>();
    s[48] = {0, Ret::Int, true, "GetLightMapManager", ""};
    s[58] = {0, Ret::Int, true, "GetRoofManager", ""};
    return s;
}
constexpr auto kBuildSystemSlots = MakeBuildSystemSlots();
constexpr drawfx::Iface kBuildSystem{"TerrainSnowTSSGSystem", 59, kBuildSystemSlots.data(), false, drawfx::kTestTable};

constexpr std::array<Slot, 12> MakeRoofManagerSlots()
{
    auto s = FaceSlots<12>();
    s[11] = {0, Ret::Int, true, "GetNoise", ""};
    return s;
}
constexpr auto kRoofManagerSlots = MakeRoofManagerSlots();
constexpr drawfx::Iface kRoofManager{"TerrainSnowRoofManager", 12, kRoofManagerSlots.data(), false, drawfx::kTestTable};

// cIPerlinNoise's own vtable starts at Init (slot 0); Fractal3 is slot 13 (+0x34).
constexpr std::array<Slot, 15> MakeNoiseSlots()
{
    std::array<Slot, 15> s{};
    s[13] = {6, Ret::Float, true, "Fractal3", "fffffu"};
    return s;
}
constexpr auto kNoiseSlots = MakeNoiseSlots();
constexpr drawfx::Iface kNoise{"TerrainSnowPerlinNoise", 15, kNoiseSlots.data(), false, drawfx::kTestTable};

struct BuildState {
    Fake curvedPools, roofManager, noise;
    int32_t maxX = 2, maxY = 2;
    bool nullCurvedPools = false;
    bool forceAllBlocked = false;
    uint32_t openAtPct = 65;
    uint32_t openTilePct = 55;
    uint32_t blockedPct = 60;
    uint32_t roomZeroPct = 75;
    uint32_t byteTilePct = 20;
    uint32_t belowDeckPct = 20;
    uint32_t skyExemptPct = 20;
    uint32_t roadPct = 20;
    std::vector<nTSSG::CurvedPoolRecord> pools;
    std::vector<nTSWorld::WallSegment> walls;
};
BuildState gBuild;

Node *NodeAt(uint8_t *base) { return static_cast<Node *>(lsfx::NodeOf(base)); }
Face *FaceAt(uint8_t *base) { return reinterpret_cast<Face *>(base + kFaceOffset); }

uint32_t HashWords(uint32_t tag, std::initializer_list<uint32_t> words) { return lsfx::Hash(tag + 40, words); }

// A C++ bool's word: 0 or 1 in the low byte (real C++ bool ABI), with junk in the upper 24 bits.
uint32_t BoolAnswer(uint32_t h, unsigned percent)
{
    const uint32_t junk = h & 0xffffff00u;
    return ((h >> 4) % 100 < percent) ? (junk | 1u) : junk;
}

uint32_t OpenFloorAt(Fake &, const uint32_t *a)
{
    const uint32_t *pt = lsfx::Words(a[0]);
    const uint32_t h = HashWords(1, {pt[0], pt[1], pt[2]});
    if (a[1]) {
        uint8_t *const blocked = reinterpret_cast<uint8_t *>(uintptr_t(a[1]));
        *blocked = (((h >> 16) % 100) < gBuild.blockedPct) ? 1u : 0u;
    }
    return BoolAnswer(h, gBuild.openAtPct);
}

uint32_t OpenFloor(Fake &, const uint32_t *a)
{
    const uint32_t *t = lsfx::Words(a[0]);
    const uint32_t q = t[3] & 0xff;
    drawfx::Note("openFloor q", q);
    const uint32_t h = HashWords(2, {t[0], t[1], t[2], q});
    if (a[1]) {
        uint8_t *const blocked = reinterpret_cast<uint8_t *>(uintptr_t(a[1]));
        *blocked = (gBuild.forceAllBlocked || (((h >> 16) % 100) < gBuild.blockedPct)) ? 1u : 0u;
    }
    return BoolAnswer(h, gBuild.openTilePct);
}

uint32_t ByteTileBuild(Fake &, const uint32_t *a)
{
    const uint32_t *t = lsfx::Words(a[0]);
    return BoolAnswer(HashWords(3, {t[0], t[1], t[2]}), gBuild.byteTilePct);
}

uint32_t RoomAtPos(Fake &, const uint32_t *a)
{
    const uint32_t *pt = lsfx::Words(a[0]);
    const uint32_t h = HashWords(4, {pt[0], pt[1], pt[2], a[1], a[2] & 0xff});
    const uint32_t room = ((h >> 4) % 100 < gBuild.roomZeroPct) ? 0u : (1u + (h % 5));
    return (h & 0xffff0000u) | room;
}

uint32_t SegmentCount(Fake &, const uint32_t *) { return uint32_t(gBuild.walls.size()); }

uint32_t GetSegment(Fake &, const uint32_t *a)
{
    auto *const out = reinterpret_cast<nTSWorld::WallSegment *>(uintptr_t(a[0]));
    *out = gBuild.walls[a[1] % gBuild.walls.size()];
    return a[0];
}

uint32_t GetWallId(Fake &, const uint32_t *a)
{
    const uint32_t *w = lsfx::Words(a[0]);
    return 100u + (HashWords(5, {w[0], w[1], w[2], w[3], w[4], w[5]}) % 20);
}

uint32_t GetCurvedPools(Fake &, const uint32_t *) { return gBuild.nullCurvedPools ? 0u : P(&gBuild.curvedPools); }

uint32_t ListPools(Fake &, const uint32_t *a)
{
    auto *const out = reinterpret_cast<nTSSG::CurvedPoolIds *>(uintptr_t(a[0]));
    for (const auto &p : gBuild.pools) out->push_back(p.mId);
    return 0;
}

uint32_t GetPool(Fake &, const uint32_t *a)
{
    const int32_t id = int32_t(a[0]);
    for (const auto &p : gBuild.pools)
        if (p.mId == id) return P(&p);
    return 0;
}

uint32_t GetRoofManager(Fake &, const uint32_t *) { return P(&gBuild.roofManager); }
uint32_t GetNoise(Fake &, const uint32_t *) { return P(&gBuild.noise); }

uint32_t Fractal3(Fake &, const uint32_t *a)
{
    const uint32_t h = HashWords(6, {a[0], a[1], a[2], a[3], a[4], a[5]});
    const float v = float(int(h % 201) - 100) / 100.0f;
    return std::bit_cast<uint32_t>(v);
}

// ---- stand-ins (cdecl, both sides) ----
double __cdecl StandGroundHeightAt(const nTSWorld::WorldPoint *pt)
{
    const uint32_t bx = std::bit_cast<uint32_t>(pt->x);
    const uint32_t by = std::bit_cast<uint32_t>(pt->y);
    const uint32_t h = HashWords(7, {bx, by, uint32_t(pt->level)});
    // Use prime modulus (61) so integer-valued floats don't collapse.
    const float base = float(int(h % 61) - 30) / 16.0f;
    const double r = double(base + pt->x * 0.125f - pt->y * 0.0625f);
    return r;
}

bool __cdecl StandBelowDeck(const worldmath::TileQuadrant *q)
{
    drawfx::Note("belowDeck", {uint32_t(q->x), uint32_t(q->y), uint32_t(q->level), uint32_t(q->quadrant)});
    const uint32_t h = HashWords(8, {uint32_t(q->x), uint32_t(q->y), uint32_t(q->level), uint32_t(q->quadrant)});
    return (h % 100) < gBuild.belowDeckPct;
}

uint32_t __cdecl StandSkyExempt(const nTSWorld::WorldTile *t)
{
    drawfx::Note("skyExempt", {uint32_t(t->x), uint32_t(t->y), uint32_t(t->level)});
    return BoolAnswer(HashWords(9, {uint32_t(t->x), uint32_t(t->y), uint32_t(t->level)}), gBuild.skyExemptPct);
}

uint32_t __cdecl StandRoadFlags(const float *pt, uint32_t flags)
{
    const uint32_t *w = reinterpret_cast<const uint32_t *>(pt);
    drawfx::Note("roadFlags", {w[0], w[1], w[2], flags});
    return BoolAnswer(HashWords(10, {w[0], w[1], w[2], flags}), gBuild.roadPct);
}

uint8_t __cdecl StandDividesRoomKind1(const uint32_t *id)
{
    drawfx::Note("divRoom1", *id);
    return uint8_t((*id) & 1);
}

uint8_t __cdecl StandIsKind3(const uint32_t *id)
{
    drawfx::Note("isKind3", *id);
    return uint8_t(((*id) >> 1) & 1);
}

struct BuildScope {
    mgfx::Scope base;
    shape::StandIn groundHeight{0x7e4680u, &worldheights::GroundHeightAt, &StandGroundHeightAt};
    shape::StandIn belowDeck{0x7e0430u, &worldheights::IsLevelBelowDeckFoundation, &StandBelowDeck};
    shape::StandIn skyExempt{0x7dff80u, &worldobjects::TileHasSkyExemptObject, &StandSkyExempt};
    shape::StandIn roadFlags{0x7e1420u, &worldheights::IsPointInLotRoadZone, reinterpret_cast<const void *>(&StandRoadFlags)};
    shape::StandIn divRoom1{0x7ef660u, &worldcatalog::DividesRoomKind1, &StandDividesRoomKind1};
    shape::StandIn isKind3{0x7ef7b0u, &worldcatalog::IsKind3, &StandIsKind3};
};

void SetupBuildWorld(uint32_t seed, drawfx::Cells &cells)
{
    lsfx::Build(seed, cells);
    std::mt19937 rng(seed * 1664525u + 1013904223u);

    gBuild.maxX = (rng() % 16 == 0) ? 0 : int32_t(1 + rng() % 4);
    gBuild.maxY = (rng() % 16 == 0) ? 0 : int32_t(1 + rng() % 4);
    gBuild.nullCurvedPools = (rng() % 6 == 0);
    gBuild.forceAllBlocked = false;
    gBuild.openAtPct = 40 + (rng() % 50);
    gBuild.openTilePct = 35 + (rng() % 50);
    gBuild.blockedPct = 35 + (rng() % 50);
    gBuild.roomZeroPct = 50 + (rng() % 45);
    gBuild.byteTilePct = rng() % 40;
    gBuild.belowDeckPct = rng() % 35;
    gBuild.skyExemptPct = rng() % 35;
    gBuild.roadPct = rng() % 35;

    lsfx::s.world.Reset<kBuildWorld>(800);
    lsfx::s.world.On(38, &GetCurvedPools);
    lsfx::s.world.Returns(39, &lsfx::s.partitions);
    lsfx::s.world.Returns(100, &lsfx::s.support);
    lsfx::s.world.On(57, &ByteTileBuild);
    lsfx::s.world.Returns(75, std::bit_cast<uint32_t>(0.0f));
    lsfx::s.world.Returns(76, std::bit_cast<uint32_t>(0.0f));
    lsfx::s.world.Returns(77, std::bit_cast<uint32_t>(float(gBuild.maxX)));
    lsfx::s.world.Returns(78, std::bit_cast<uint32_t>(float(gBuild.maxY)));
    lsfx::s.world.Returns(91, std::bit_cast<uint32_t>(10.0f));
    lsfx::s.world.Returns(92, std::bit_cast<uint32_t>(0.0f));

    lsfx::s.support.Reset<kBuildSupport>(801);
    lsfx::s.support.On(10, &lsfx::Outside);
    lsfx::s.support.On(11, &OpenFloorAt);
    lsfx::s.support.On(12, &OpenFloor);

    lsfx::s.partitions.Reset<kBuildPartitions>(802);
    lsfx::s.partitions.On(50, &GetWallId);
    lsfx::s.partitions.On(55, &SegmentCount);
    lsfx::s.partitions.On(56, &GetSegment);
    lsfx::s.partitions.On(79, &lsfx::Partition);
    lsfx::s.partitions.On(80, &RoomAtPos);

    gBuild.curvedPools.Reset<kCurvedPools>(840);
    gBuild.curvedPools.On(10, &GetPool);
    gBuild.curvedPools.On(11, &ListPools);

    lsfx::s.system.Reset<kBuildSystem>(803);
    lsfx::s.system.On(48, &lsfx::LightMapManager);
    lsfx::s.system.On(58, &GetRoofManager);

    gBuild.roofManager.Reset<kRoofManager>(841);
    gBuild.roofManager.On(11, &GetNoise);

    gBuild.noise.Reset<kNoise>(842);
    gBuild.noise.On(13, &Fractal3);

    // Populate curved pools with tile coordinates inside [1, maxX-1] x [1, maxY-1] so arc endpoints stay in grid.
    gBuild.pools.clear();
    if (gBuild.maxX >= 2 && gBuild.maxY >= 2) {
        static constexpr uint32_t kDirs[] = {0, 2, 4, 6};
        const unsigned poolCount = rng() % 4;
        for (unsigned i = 0; i < poolCount; ++i) {
            nTSSG::CurvedPoolRecord rec{};
            rec.mId = int32_t(i + 1);
            rec.mTile[0] = 1 + int32_t(rng() % (gBuild.maxX - 1));
            rec.mTile[1] = 1 + int32_t(rng() % (gBuild.maxY - 1));
            rec.mTile[2] = 0;
            rec.mDirection = (rng() % 12 == 0) ? 1u : kDirs[rng() % 4];
            gBuild.pools.push_back(rec);
        }
    }

    // Populate wall segments (mix of level 0 and non-zero level, endpoints on integer tile coordinates in [0, maxX/Y]).
    gBuild.walls.clear();
    if (gBuild.maxX >= 1 && gBuild.maxY >= 1) {
        const unsigned wallCount = rng() % 6;
        for (unsigned i = 0; i < wallCount; ++i) {
            nTSWorld::WallSegment seg{};
            const int32_t level = (rng() % 4 == 0) ? 1 : 0;
            seg.from.x = float(rng() % (gBuild.maxX + 1));
            seg.from.y = float(rng() % (gBuild.maxY + 1));
            seg.from.level = level;
            seg.to.x = float(rng() % (gBuild.maxX + 1));
            seg.to.y = float(rng() % (gBuild.maxY + 1));
            seg.to.level = level;
            gBuild.walls.push_back(seg);
        }
    }

    cells.Set(lsfx::kWorldCell, &lsfx::s.world);
    cells.Set(kWorldCell2, &lsfx::s.world);
    cells.Set(kWallPartitionsCell, &lsfx::s.partitions);
    cells.Set(lsfx::kSystemCell, &lsfx::s.system);
}

void NoteMesh(const char *label, const Node *n)
{
    difftest::NotCounted bookkeeping;
    std::vector<uint32_t> words{uint32_t(n->mGround.mVertices.size()), uint32_t(n->mGround.mIndices.size()),
                                uint32_t(n->mPinnedVertices.size()), uint32_t(n->mPendingIndices.size()),
                                uint32_t(n->mElements.size()), uint32_t(n->mSubsets.size())};
    for (const Vertex &v : n->mGround.mVertices) mgfx::Bits(words, &v, sizeof v);
    words.push_back(0xeeee0001u);
    for (uint16_t idx : n->mGround.mIndices) words.push_back(idx);
    words.push_back(0xeeee0002u);
    for (uint32_t idx : n->mPinnedVertices) words.push_back(idx);
    words.push_back(0xeeee0003u);
    for (uint16_t idx : n->mPendingIndices) words.push_back(idx);
    mgfx::EmitChunks(label, words);
}

uint8_t *MakeNode(difftest::Context &ctx, bool original)
{
    using Factory = Face *(__cdecl *)();
    Face *const face = original ? ctx.Original<Factory>(0x320810)() : Node::Create();
    uint8_t *const base = reinterpret_cast<uint8_t *>(face) - kFaceOffset;
    drawfx::AddRange(base, Node::kSize, sgfx::kNodeTag);
    lsfx::gNode = base;
    NodeAt(base)->mIndexBase = 0x1b1b1b1b;
    face->AddRef();
    return base;
}

} // namespace

DIFF_TEST(SG_TerrainSnow_Generate, 0x321f3c)
{
    BuildScope scope;
    unsigned zeroLotHits = 0, poolHits = 0, wallHits = 0, nonEmptyIndexHits = 0, extraArcVertHits = 0;
    sgfx::CheckSides(ctx, "generate", 128, SetupBuildWorld, [&](bool original, std::mt19937 &) {
        uint8_t *const base = MakeNode(ctx, original);
        Node *const n = NodeAt(base);

        // Seed stale ground & built element state to verify Reset + clear in Generate / BuildGroundMesh.
        n->mGround.mVertices.push_back(Vertex{{1, 2, 3}, {0, 0, 1}, {0, 0}, {0, 0}});
        n->mGround.mIndices.push_back(0);
        n->mGround.mIndices.push_back(0);
        n->mGround.mIndices.push_back(0);
        n->cTerrainSnowGeometryNode::BuildElements();

        FaceAt(base)->Generate();

        if (!original) {
            if (gBuild.maxX == 0 || gBuild.maxY == 0) ++zeroLotHits;
            if (!gBuild.nullCurvedPools && !gBuild.pools.empty()) ++poolHits;
            if (!gBuild.walls.empty()) ++wallHits;
            if (!n->mGround.mIndices.empty()) ++nonEmptyIndexHits;
            const size_t baseGrid = size_t(gBuild.maxX * 2 + 1) * size_t(gBuild.maxY * 2 + 1);
            if (n->mGround.mVertices.size() > baseGrid) ++extraArcVertHits;
        }
        NoteMesh("generated", n);
        FaceAt(base)->Release();
    });
    mgfx::w.manager.Drop();
    if (zeroLotHits < 4 || poolHits < 30 || wallHits < 50 || nonEmptyIndexHits < 60 || extraArcVertHits < 30)
        ctx.Fail("coverage: zeroLot=%u pools=%u walls=%u indices=%u arcVerts=%u", zeroLotHits, poolHits, wallHits,
                 nonEmptyIndexHits, extraArcVertHits);
}

DIFF_TEST(SG_TerrainSnow_BuildHelpers, 0x31f5b0)
{
    BuildScope scope;
    unsigned innerHits = 0, outerHits = 0, poolCenterHits = 0, edgeHits = 0, cornerHits = 0, allBlockedHits = 0;
    sgfx::CheckSides(ctx, "helpers", 96, SetupBuildWorld, [&](bool original, std::mt19937 &rng) {
        uint8_t *const base = MakeNode(ctx, original);
        Node *const n = NodeAt(base);

        // 1. CurvedPoolArcCenter (0x31fa00) across all directions (0, 2, 4, 6, invalid) and non-zero levels.
        {
            static constexpr uint32_t kDirs[] = {0, 2, 4, 6, 1, 7};
            using Fn = void(__fastcall *)(const nTSSG::CurvedPoolRecord *, void *, float *);
            const Fn origFn = ctx.Original<Fn>(0x31fa00);
            for (uint32_t dir : kDirs) {
                nTSSG::CurvedPoolRecord rec{1, {int32_t(rng() % 7) - 2, int32_t(rng() % 7) - 2, int32_t(rng() % 3)},
                                            dir};
                float out[3] = {-99.0f, -99.0f, -99.0f};
                if (original) origFn(&rec, nullptr, out);
                else Node::CurvedPoolArcCenter(rec, out);
                std::vector<uint32_t> bits;
                mgfx::Bits(bits, out, sizeof out);
                mgfx::EmitChunks("poolCenter", bits);
                if (!original) ++poolCenterHits;
            }
        }

        // 2. Build a 5x5 grid (maxX=2, maxY=2 -> gridW=5, gridH=5) for direct helper tests.
        const int32_t gridW = 5, gridH = 5;
        n->mGround.mVertices.resize(size_t(gridW) * size_t(gridH));
        for (int32_t gy = 0; gy < gridH; ++gy) {
            for (int32_t gx = 0; gx < gridW; ++gx) {
                Vertex &v = n->mGround.mVertices[size_t(gy) * size_t(gridW) + size_t(gx)];
                v.pos[0] = float(gx) * 0.5f;
                v.pos[1] = float(gy) * 0.5f;
                v.pos[2] = float(int(rng() % 21) - 10) / 8.0f;
                v.normal[0] = float(int(rng() % 11) - 5) / 10.0f;
                v.normal[1] = float(int(rng() % 11) - 5) / 10.0f;
                v.normal[2] = 1.0f;
                v.uv0[0] = 1.0f;
                v.uv0[1] = 0.0f;
                v.uv1[0] = v.pos[0];
                v.uv1[1] = v.pos[1];
            }
        }

        // 3. FindEdgeBoundaryPoint (0x3218f0) across border & interior points, both alongY=false and true.
        {
            using Fn = bool(__fastcall *)(Node *, void *, int32_t, int32_t, int32_t, int32_t, uint32_t, float *);
            const Fn origFn = ctx.Original<Fn>(0x3218f0);
            for (int32_t gy : {0, 1, 2, 4}) {
                for (int32_t gx : {0, 1, 2, 4}) {
                    for (uint32_t alongY : {0u, 1u}) {
                        float out[3] = {-7.0f, -7.0f, -7.0f};
                        const bool hit = original ? origFn(n, nullptr, gx, gy, gridW, gridH, alongY, out)
                                                  : n->FindEdgeBoundaryPoint(gx, gy, gridW, gridH, alongY != 0, out);
                        std::vector<uint32_t> bits{uint32_t(hit)};
                        mgfx::Bits(bits, out, sizeof out);
                        mgfx::EmitChunks("edgePt", bits);
                        if (!original && hit) ++edgeHits;
                    }
                }
            }
        }

        // 4. FindCornerBoundaryPoint (0x322940), including closedCount==3 with all 4 blocked.
        {
            using Fn = bool(__fastcall *)(Node *, void *, int32_t, int32_t, int32_t, int32_t, float *);
            const Fn origFn = ctx.Original<Fn>(0x322940);
            for (int pass = 0; pass < 2; ++pass) {
                gBuild.forceAllBlocked = (pass == 1);
                for (int32_t gy : {0, 2, 4}) {
                    for (int32_t gx : {0, 2, 4}) {
                        float out[3] = {-5.0f, -5.0f, -5.0f};
                        const bool hit = original ? origFn(n, nullptr, gx, gy, gridW, gridH, out)
                                                  : n->FindCornerBoundaryPoint(gx, gy, gridW, gridH, out);
                        std::vector<uint32_t> bits{uint32_t(hit)};
                        mgfx::Bits(bits, out, sizeof out);
                        mgfx::EmitChunks("cornerPt", bits);
                        if (!original && hit) {
                            ++cornerHits;
                            if (pass == 1 && out[0] == -5.0f) ++allBlockedHits;
                        }
                    }
                }
            }
            gBuild.forceAllBlocked = false;
        }

        // 5. ComputeVertexNormals (0x31faf0) + SmoothVertexNormals (0x320500).
        {
            using ComputeFn = void(__fastcall *)(Node *, void *, int32_t, int32_t, std::vector<nGZCompGeom::Vec3> *);
            using SmoothFn = void(__stdcall *)(int32_t, int32_t, const std::vector<nGZCompGeom::Vec3> *,
                                               std::vector<nGZCompGeom::Vec3> *);
            std::vector<nGZCompGeom::Vec3> normA, normB;
            if (original) {
                ctx.Original<ComputeFn>(0x31faf0)(n, nullptr, gridW, gridH, &normA);
                ctx.Original<SmoothFn>(0x320500)(gridW, gridH, &normA, &normB);
            } else {
                n->ComputeVertexNormals(gridW, gridH, normA);
                Node::SmoothVertexNormals(gridW, gridH, normA, normB);
            }
            std::vector<uint32_t> bits;
            mgfx::Bits(bits, normA.data(), normA.size() * sizeof(nGZCompGeom::Vec3));
            bits.push_back(0xeeeeu);
            mgfx::Bits(bits, normB.data(), normB.size() * sizeof(nGZCompGeom::Vec3));
            mgfx::EmitChunks("normals", bits);
        }

        // 6. BuildInnerCornerArc (0x31d110) and BuildOuterCornerArc (0x31dc30) across all 4 quadrants + OOB guard.
        {
            static constexpr uint8_t kQuads[] = {3, 6, 9, 12};
            using ArcFn = void(__fastcall *)(Node *, void *, const float *, const worldmath::TileQuadrant *, int32_t,
                                             int32_t, int32_t);
            const ArcFn origInner = ctx.Original<ArcFn>(0x31d110);
            const ArcFn origOuter = ctx.Original<ArcFn>(0x31dc30);
            for (uint8_t q : kQuads) {
                const int32_t gx = (rng() % 5 == 0) ? 0 : 2; // gx==0 exercises OOB guard on west/south indices
                const int32_t gy = (rng() % 5 == 0) ? 0 : 2;
                const float cpos[3] = {float(gx) * 0.5f, float(gy) * 0.5f, 0.0f};
                const worldmath::TileQuadrant tq{gx / 2, gy / 2, 0, q};
                if (original) origInner(n, nullptr, cpos, &tq, gx, gy, gridW);
                else n->BuildInnerCornerArc(cpos, &tq, gx, gy, gridW);
                if (!original) ++innerHits;

                if (original) origOuter(n, nullptr, cpos, &tq, gx, gy, gridW);
                else n->BuildOuterCornerArc(cpos, &tq, gx, gy, gridW);
                if (!original) ++outerHits;
            }
        }

        NoteMesh("helpersEnd", n);
        FaceAt(base)->Release();
    });
    mgfx::w.manager.Drop();
    if (innerHits < 100 || outerHits < 100 || poolCenterHits < 100 || edgeHits < 100 || cornerHits < 100 ||
        allBlockedHits < 1)
        ctx.Fail("helper hits: inner=%u outer=%u poolCenter=%u edge=%u corner=%u allBlocked=%u", innerHits, outerHits,
                 poolCenterHits, edgeHits, cornerHits, allBlockedHits);
}
