// nTSSG::cTerrain (lane 261211p, WL-Ta) against the original, through the lotfx fixture (tests/lotfx.h).
//
// Terrain_Lifecycle: per seed, a terrain from the original factory 0x295800 and one from ours, both vtable words checked
// on the construct side, then the same random operations through their vtables (both faces): Init, Shutdown, Load (a
// stand-in that plants what the original's Load would: below), RebuildAll and the two height passes, ClearTileTriangles,
// both vertex height setters, the collision switch, the size getters, GetVertexNormal, GetWaterHeight, ShowLayer and
// ShowOverlay, the WL-Tb slots (stood in: their calls logged), QueryInterface and AddRef / Release on both faces, and
// DoMessage with both elevation changes, cutouts added and removed (objects of every kind: optional with each option
// bit, forwarding their primitives through a tracker's chain of hosts, with no tracker, missing), curved pools added
// and removed, a type it does not take, null and a message that is not standard; the final Release frees it. After each
// operation: the count, the flags, the message ids, which fake each reference is (the geometry data, the water builder
// and the compactor: present or not, the compactor's per-group reset), loaded, the planted sizes, the subset sets.
// Logged: every call on the fakes (the world, its terrain and curved pools, the ground node, the shapes, the tracker
// and its hosts, the message server, the framework), the game objects, and the stand-ins. 1500 seeds, frees compared.
// Also reached: the constructor 0x294670, the destructors 0x294940 / 0x294c00, QueryInterface 0x296220 and the +4
// face's thunks, DoMessage 0x295300 (db/status/cTerrain.jsonl).
//
// Stood in on both sides:
//  - LoadTunables 0x298050 (reads the ini files; ours, tested in sg_terrain_cliff / sg_terrain_water), logged;
//  - cRZRandom's constructor 0x1b8bc8 (the geometry data's and water builder's generators are seeded from the C
//    runtime's clock, which the harness never initialises), a fixed state written;
//  - the geometry data's SetVertexHeight 0x3b5080, SetCollisionEnabled 0x3b53d0, MarkTriangle 0x3b35e0 and
//    ClearTriangleSubsets 0x3b4da0, and the water builder's SetVertexHeight 0x3b9140, RemoveTriangle 0x3b6510,
//    GrowDirtyRect 0x3b7110 and GetVertexHeight 0x3b8e10 (ours, verified on their own): which object, the arguments;
//  - the WL-Tb bodies (Load 0x295eb0, Unload 0x2980d0, Update 0x295d60, RebuildTriangleMarks 0x296330,
//    AssignLotSubsets 0x296520, RedrawRegion 0x298390, InvalidateRegion 0x2982c0, UpdateTileTriangles 0x297cf0; the
//    original's and ours, tested in sg_terrain_builders): logged with their arguments. Unload also checks both vtable words: reached from the
//    destructor's Shutdown, that is the destroy side's check.
// The compactor (class 0xdcdda078) is our real cCompactorBuilder, handed out by the framework's class table: its
// interface is a virtual base, so a svcfx fake cannot stand in for it.
//
// Narrowing (docs/verification.md): what the game keeps true and neither side checks.
//  - The constructor 0x294670 leaves +0x60 .. +0x97 unset (ours: 0); they are read only after a Load planted them (the
//    range checks of 0x295aa0, 0x297460, 0x297a90, 0x296e20 compare against them).
//  - The geometry, water and world slots run initialised and loaded since the last Init: RebuildAll 0x2962a0 and the
//    height passes 0x2962c0 / 0x2964c0 use the world and its terrain unchecked, SetVertexHeight 0x297460,
//    SetWaterVertexHeight 0x297a90, ClearTileTriangles 0x295aa0 (past its geometry check) and GetWaterHeight 0x296e20
//    the water builder unchecked, GetVertexNormal 0x298090 the geometry's normals unchecked and unbounded (the vertex is
//    inside the planted grid), the curved pool messages the world (`mov ecx, [esi+0x1c]` at 0x29542b, unchecked).
//    SetCollisionEnabled 0x297190 runs initialised (the geometry data unchecked).
//  - ShowLayer's layer is 0 .. 2 (0x297150 indexes the flags and shapes unchecked).
//  - The elevation messages carry their data object (DoMessage 0x295300 uses the QueryInterface result unchecked).
//  - No tracker host is its own next host: the walk of 0x295510 .. 0x2955a1 (`test esi, esi; jne 0x295510`) never ends
//    on such a chain (on both sides); the chains end.
//  - Load runs initialised (case 3 skips it otherwise): Load 0x295eb0 calls the geometry data's Setup on +0x3c unchecked
//    (`mov ecx, [esi+0x3c]` at 0x2961da) before it sets +0x5c loaded (0x2961fa), and +0x3c is set only by Init
//    0x295b30 and cleared by Shutdown 0x297ed0 together with +0x0c. So loaded implies initialised, and Shutdown's
//    `if (!mInitialized) return` (0x297ed0) never meets a loaded terrain; the mutant sd_guard (`!mInitialized &&
//    !mLoaded`) is equivalent on every reachable state.
#include "lotfx.h"

#include "free_recorder.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZRandom.h"
#include "sg/cCompactorBuilder.h"
#include "sg/cGeometryNode.h"
#include "sg/cOverlayNode.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTSSGSystem.h"
#include "sg/cTerrain.h"
#include "sg/cWorldCurvedPoolQueries.h"
#include "vt_pairs.h"
#include "world/WorldMessageData.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <random>

extern "C" const uint8_t ts2_cTerrain_vftable;
extern "C" const uint8_t ts2_cTerrain_target_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTerrain_vftable=??_7cTerrain@nTSSG@@6BcITerrain@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTerrain_target_vftable=??_7cTerrain@nTSSG@@6BcIGZMessageTarget2@@@")

namespace {

constexpr uint32_t kTerrainTable = 0xdb2cc0, kTargetTable = 0xdb2d30;
const vtpair::Entry kPairs[] = {
    {"cTerrain", kTerrainTable, [] { return static_cast<const void *>(&ts2_cTerrain_vftable); }},
    {"cTerrain (message target)", kTargetTable, [] { return static_cast<const void *>(&ts2_cTerrain_target_vftable); }},
};
REGISTER_VT_PAIRS(kPairs);

using lotfx::F;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;
using Terrain = nTSSG::cTerrain;
// Our body of a cTerrain virtual, read from our vtable (the WL-Tb slots stood in here; tested in sg_terrain_builders).
template <class M> void *OurBody(M member)
{
    return shape::VirtualMemberCode(member, static_cast<void *const *>(static_cast<const void *>(&ts2_cTerrain_vftable)));
}
using Geometry = nTSSG::cTerrainGeometryData;
using Water = nTSSG::cWaterGeometryBuilder;

// The fakes: lotfx's world helpers are not wired here (no lotfx::World), so their indices serve as this test's own.
enum : unsigned {
    kWorld = lotfx::kSettings, kWorldTerrain = lotfx::kTerrain, kCurved = lotfx::kCurved, kGround = lotfx::kRoofs,
    kShapeA = lotfx::kPools, kShapeB = lotfx::kPartitions, kShapeC = lotfx::kOutside, kOverlay = lotfx::kWallGraph,
    kTracker = lotfx::kLighting, kHostA = lotfx::kFirstFree, kHostB, kHostC, kOther,
};
static_assert(uint32_t(kOther) < uint32_t(svcfx::kFakes), "fits");
constexpr unsigned kHosts[] = {kHostA, kHostB, kHostC};
constexpr unsigned kShapes[] = {kShapeA, kShapeB, kShapeC};
constexpr uint32_t kTerrainTag = 0x74000000;
constexpr uint32_t evText = 0x70, evStand = 0x73, evLoad = 0x74, evForward = 0x75, evGeometry = 0x76, evQuery = 0x77;

constexpr uint32_t kMsgTerrainElevation = 0xcb6afc7c, kMsgWaterElevation = 0xcb7042a4, kMsgPoolAdded = 0xec910cbc,
                   kMsgPoolRemoved = 0xec910cc2, kMsgCutoutRemoved = 0x118ad189, kMsgCutoutAdded = 0x118853d9;
constexpr uint32_t kCompactorIid = 0x1cdda073, kTrackerIid = 0x5a6216f6, kEffectMapIid = 0x2c2a7106;

std::mt19937 gRng; // the stand-ins' answers within a side (reseeded per side)

struct Counts {
    unsigned inits = 0, loads = 0, rebuilds = 0, heights = 0, grown = 0, waterHeights = 0, triangles = 0, normals = 0,
             waterReads = 0, collisions = 0, shapesMoved = 0, effectMaps = 0, cutouts = 0, optional = 0, hosts = 0,
             emptyCutouts = 0, pools = 0, elevations = 0, destroyChecks = 0, freed = 0, loadedDestroys = 0;
} *gCounts; // ours only
bool gOurs;
void Count(unsigned Counts::*field)
{
    if (gOurs) ++(gCounts->*field);
}
uint32_t Bits(float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}
float Hash(uint32_t a, uint32_t b) { return float(int32_t((a * 2654435761u ^ b * 40503u) % 97) - 30) / 8.0f; }

Terrain *gTerrain;              // the side's terrain (for the stand-ins' identity checks)
vtpair::Side gSide;             // the side running
bool gDestroying;               // inside the final Release
unsigned gBadTables;            // vtable words found wrong (construct or destroy side)
nGZSceneGraph::cCompactorBuilder *gCompactor; // the last compactor handed out

// Which of the terrain's objects `self` is: 1 the geometry data, 2 the water builder.
uint32_t Which(const void *self)
{
    if (gTerrain && self == gTerrain->mGeometry.Get()) return 1;
    if (gTerrain && self == gTerrain->mWater.Get()) return 2;
    return 0xff;
}
void CheckTables(const Terrain *t)
{
    const void *words[2];
    std::memcpy(words, t, sizeof words);
    if (!vtpair::IsTableOf(words[0], gSide, kTerrainTable) || !vtpair::IsTableOf(words[1], gSide, kTargetTable))
        ++gBadTables;
}

// ---- the stand-ins ----

bool __cdecl StandTunables() { return Ev(evStand), Ev(0x8050), true; }

cRZRandom *__fastcall StandRandom(cRZRandom *self, void *, uint32_t seed)
{
    Ev(evStand), Ev(0x8bc8), Ev(seed);
    self->mIntegerSeed = 0x2468ace0;
    self->mRealSeed = 0x2468ace0;
    self->mUnknown = 0;
    return self;
}
cRZRandom *__fastcall StandRandomAt(cRZRandom *self, void *, uint32_t seed, uint32_t)
{
    return StandRandom(self, nullptr, seed);
}

void LogCoord(uint32_t rva, const void *self, const uint32_t *xyk)
{
    Ev(evGeometry), Ev(rva), Ev(Which(self)), Ev(xyk[0]), Ev(xyk[1]), Ev(xyk[2]);
}
bool __fastcall StandSetHeight(void *self, void *, uint32_t x, uint32_t y, float z)
{
    Ev(evGeometry), Ev(0x5080), Ev(Which(self)), Ev(x), Ev(y), Ev(Bits(z));
    Count(&Counts::heights);
    return gRng() % 3 != 0;
}
void __fastcall StandCollision(void *self, void *, bool enabled)
{
    Ev(evGeometry), Ev(0x53d0), Ev(Which(self)), Ev(enabled);
    Count(&Counts::collisions);
}
void __fastcall StandMark(void *self, void *, const Geometry::TriangleCoord *c)
{
    LogCoord(0x35e0, self, &c->x);
    Count(&Counts::triangles);
}
void __fastcall StandClearSubsets(void *self, void *, const Geometry::TriangleCoord *c) { LogCoord(0x4da0, self, &c->x); }
void __fastcall StandWaterSetHeight(void *self, void *, uint32_t x, uint32_t y, float z)
{
    Ev(evGeometry), Ev(0x9140), Ev(Which(self)), Ev(x), Ev(y), Ev(Bits(z));
    Count(&Counts::waterHeights);
}
void __fastcall StandRemoveTriangle(void *self, void *, const Water::TriangleCoord *c) { LogCoord(0x6510, self, &c->x); }
void __fastcall StandGrow(void *self, void *, int32_t x, int32_t y)
{
    Ev(evGeometry), Ev(0x7110), Ev(Which(self)), Ev(uint32_t(x)), Ev(uint32_t(y));
    Count(&Counts::grown);
}
float __fastcall StandWaterHeight(void *self, void *, uint32_t x, uint32_t y)
{
    Ev(evGeometry), Ev(0x8e10), Ev(Which(self)), Ev(x), Ev(y);
    Count(&Counts::waterReads);
    return Hash(x + 7, y);
}

// Load 0x295eb0, stood in: it plants what the original's Load sets that the WL-Ta slots read (the references to the
// world, its terrain, the ground and the shapes; the size, the lot's and vertex rectangles, the paint grid; the geometry
// data's normals) and some lot subsets, and marks the terrain loaded.
void __fastcall StandLoad(Terrain *t, void *, int32_t width, int32_t height)
{
    Ev(evLoad), Ev(svcfx::Norm(P(t))), Ev(uint32_t(width)), Ev(uint32_t(height));
    Count(&Counts::loads);
    t->mWorld = reinterpret_cast<nTSWorld::cIWorldDB *>(&F(kWorld));
    t->mWorldTerrain = reinterpret_cast<nTSWorld::cIWorldTerrain *>(&F(kWorldTerrain));
    if (gRng() % 6) t->mGround = reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&F(kGround));
    for (int32_t layer = 0; layer < Terrain::kLayerCount; ++layer)
        if (gRng() % 4) t->mLayerShapes[layer] = reinterpret_cast<nGZSceneGraph::cIShape *>(&F(kShapes[layer]));
    if (gRng() % 3) t->mOverlayShape = reinterpret_cast<nGZSceneGraph::cIShape *>(&F(kOverlay));
    t->mWidth = width, t->mHeight = height;
    t->mLotMinX = gRng() % 2, t->mLotMinY = gRng() % 2;
    t->mLotMaxX = uint32_t(width) - 1 - gRng() % 2, t->mLotMaxY = uint32_t(height) - 1 - gRng() % 2;
    t->mVertexMinX = gRng() % 2, t->mVertexMinY = gRng() % 2;
    t->mVertexMaxX = uint32_t(width) - gRng() % 2, t->mVertexMaxY = uint32_t(height) - gRng() % 2;
    t->mPaintWidth = uint32_t(width) * 4 + 1, t->mPaintHeight = uint32_t(height) * 4 + 1;
    t->mPaintTextureWidth = 32, t->mPaintTextureHeight = 32;
    Geometry *const g = t->mGeometry.Get();
    g->mStride = 2 * height + 2;
    g->mNormals.resize(size_t(g->mStride) * size_t(width + 1));
    for (size_t i = 0; i < g->mNormals.size(); ++i)
        g->mNormals[i] = {Hash(uint32_t(i), 1), Hash(uint32_t(i), 2), Hash(uint32_t(i), 3)};
    for (int32_t layer = 0; layer < Terrain::kLayerCount; ++layer)
        if (gRng() % 3 == 0) {
            nTSSG::TerrainGene gene;
            gene.mName = "lot";
            gene.mBase = "base";
            gene.mWeight = int32_t(gRng() % 4);
            t->mLayerSubsets[layer].insert(gene);
        }
    t->mLoaded = true;
}
// Unload 0x2980d0, stood in: logged, both vtable words checked (from the destructor's Shutdown: the destroy side), and
// the terrain marked unloaded.
void __fastcall StandUnload(Terrain *t, void *)
{
    Ev(evForward), Ev(0x80d0), Ev(svcfx::Norm(P(t)));
    CheckTables(t);
    if (gDestroying) Count(&Counts::destroyChecks);
    t->mLoaded = false;
}
template <uint32_t Rva> void __fastcall StandForward(Terrain *t, void *) { Ev(evForward), Ev(Rva), Ev(svcfx::Norm(P(t))); }
void LogRect(const int32_t *r)
{
    if (!r) return Ev(0xffffffff);
    for (int i = 0; i < 4; ++i) Ev(uint32_t(r[i]));
}
void __fastcall StandRedraw(Terrain *t, void *, const int32_t *tiles, const int32_t *paint)
{
    Ev(evForward), Ev(0x8390), Ev(svcfx::Norm(P(t)));
    LogRect(tiles), LogRect(paint);
}
void __fastcall StandInvalidate(Terrain *t, void *, const int32_t *rect)
{
    Ev(evForward), Ev(0x82c0), Ev(svcfx::Norm(P(t)));
    LogRect(rect);
}
void __fastcall StandTileTriangles(Terrain *t, void *, const nTSWorld::WorldTile *tile)
{
    Ev(evForward), Ev(0x7cf0), Ev(svcfx::Norm(P(t)));
    Ev(uint32_t(tile->x)), Ev(uint32_t(tile->y)), Ev(uint32_t(tile->level)), Ev(uint8_t(tile->segments));
}

// ---- the fakes' customs ----

// The framework's class table: the compactor is our real builder (its interface a virtual base), the rest lotfx's.
uint32_t ClassObject(Obj *self, uint32_t *a)
{
    if (a[0] != nGZSceneGraph::cCompactorBuilder::kClassId) return lotfx::ClassObject(self, a);
    auto *const builder = new nGZSceneGraph::cCompactorBuilder;
    gCompactor = builder;
    Ev(a[1]);
    void *const out = reinterpret_cast<void *>(uintptr_t(a[2]));
    return builder->QueryInterface(a[1], static_cast<void **>(out));
}
float __fastcall GroundElevation(Obj *self, void *, int32_t x, int32_t y)
{
    Ev(svcfx::evCall), Ev(self->id), Ev(64), Ev(uint32_t(x)), Ev(uint32_t(y));
    return Hash(uint32_t(x), uint32_t(y) + 3);
}
nTSSG::CurvedPoolRecord gPool;
uint32_t GetPool(Obj *, uint32_t *a)
{
    Ev(a[0]);
    if (gRng() % 5 == 0) return 0;
    gPool.mId = int32_t(a[0]);
    gPool.mTile[0] = int32_t(gRng() % 6) - 1;
    gPool.mTile[1] = int32_t(gRng() % 6) - 1;
    gPool.mTile[2] = 0;
    gPool.mDirection = 2 * (gRng() % 4);
    Count(&Counts::pools);
    return P(&gPool);
}
uint32_t gHostObject[svcfx::kFakes]; // a host fake's main object
uint32_t MainObject(Obj *self, uint32_t *)
{
    Count(&Counts::hosts);
    return gHostObject[self - svcfx::gObjs];
}

// The game objects: whether each forwards its primitives (slot 104) and has a tracker (its QueryInterface).
bool gForwards[lotfx::kObjects], gTracked[lotfx::kObjects];
uint32_t __fastcall ObjectQuery(lotfx::Object *self, void *, uint32_t iid, void **out)
{
    Ev(lotfx::evObjectQuery), Ev(self->index), Ev(iid);
    if (iid == kTrackerIid && gTracked[self->index]) return lotfx::HandOut(P(out), F(kTracker));
    *out = nullptr;
    return 0;
}
uint32_t __fastcall ObjectForwards(lotfx::Object *self, void *)
{
    Ev(0x68), Ev(self->index);
    return gForwards[self->index];
}
// The objects' slots 0 and 104 for the test, lotfx's back afterwards.
struct ObjectSlots {
    void **table = lotfx::detail::ObjectTable();
    void *saved[2] = {table[0], table[104]};
    ObjectSlots()
    {
        table[0] = reinterpret_cast<void *>(&ObjectQuery);
        table[104] = reinterpret_cast<void *>(&ObjectForwards);
    }
    ~ObjectSlots() { table[0] = saved[0], table[104] = saved[1]; }
};

// ---- one side ----

void BuildSide(uint32_t seed)
{
    gRng.seed(seed * 2654435761u + 17);
    lotfx::Build();
    std::mt19937 rng(seed * 31 + 5); // the side's world, the same on both sides
    lotfx::ResetObjects(4);
    for (unsigned i = 0; i < 4; ++i) {
        lotfx::Object &o = lotfx::GameObject(i);
        const uint32_t kind = rng() % 4;
        o.attributes[0x3b] = uint16_t(kind == 0 ? 0x9c : kind == 1 ? 0x9b : 0);
        for (int k = 0; k < 3; ++k) {
            const float v = float(int32_t(rng() % 64) - 8) / 4.0f;
            std::memcpy(&o.tile[k], &v, 4);
        }
        gForwards[i] = rng() % 3 == 0;
        gTracked[i] = rng() % 4 != 0;
    }
    gCompactor = nullptr;
    F(lotfx::kFramework).Set(3, "ddp", 0, &ClassObject);
    F(kWorld).Set(38, 0, &F(kCurved));
    F(kWorld).Set(64, "dd");
    F(kWorld).table[64] = reinterpret_cast<void *>(&GroundElevation);
    F(kWorldTerrain).Set(12, "dd");
    F(kWorldTerrain).table[12] = reinterpret_cast<void *>(&lotfx::TerrainHeight);
    lotfx::gTerrainHeight = [](int32_t x, int32_t y) { return Hash(uint32_t(x) + 11, uint32_t(y)); };
    F(kCurved).Set(10, "x", 0, &GetPool);
    F(kGround).Set(94, "p");
    F(kGround).Set(95, "p");
    // The tracker's chain of hosts: a random order of some of the three, each ending (never itself next).
    unsigned order[3] = {0, 1, 2};
    std::shuffle(order, order + 3, rng);
    const unsigned chain = rng() % 4;
    F(kTracker).Set(6, 0, chain ? &F(kHosts[order[0]]) : nullptr);
    for (unsigned i = 0; i < 3; ++i) {
        const unsigned h = kHosts[order[i]];
        F(h).Set(7, 0, i + 1 < chain ? &F(kHosts[order[i + 1]]) : nullptr);
        gHostObject[h] = P(&lotfx::GameObject(rng() % 4));
        F(h).Set(11, 0, 0, &MainObject);
    }
    F(kOther).Set(0, "dx", 0, [](Obj *, uint32_t *a) {
        void *const out = reinterpret_cast<void *>(uintptr_t(a[1]));
        *static_cast<void **>(out) = nullptr;
        return 0u;
    });
    lotfx::Scope::SetOptions(rng() % 4 == 0 ? 0 : (rng() % 2 ? 0x40u : 0) | (rng() % 2 ? 0x400u : 0));
}

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

uint32_t Fake(const void *p) { return p ? svcfx::Norm(P(p)) : 0; }

void DumpTerrain(Blob &b, const Terrain *t, bool planted)
{
    b.push_back(t->mRefCount);
    b.push_back(uint32_t{t->mInitialized} | t->mGroundInScene << 1 | t->mLayerShown[0] << 2 | t->mLayerShown[1] << 3 |
                t->mLayerShown[2] << 4 | t->mOverlayShown << 5 | t->mLoaded << 6);
    b.push_back(uint32_t(t->mMessageIds.size()));
    for (uint32_t id : t->mMessageIds) b.push_back(id);
    b.push_back(Fake(t->mWorld.Get())), b.push_back(Fake(t->mSystem.Get())), b.push_back(Fake(t->mWorldTerrain.Get()));
    b.push_back(Fake(t->mGround.Get())), b.push_back(Fake(t->mOverlayShape.Get()));
    for (const auto &shape : t->mLayerShapes) b.push_back(Fake(shape.Get()));
    for (const auto &node : t->mLayerNodes) b.push_back(node.Get() != nullptr);
    for (const auto &node : t->mOverlayNodes) b.push_back(node.Get() != nullptr);
    b.push_back(t->mGeometry.Get() != nullptr), b.push_back(t->mWater.Get() != nullptr);
    b.push_back(t->mCompactor.Get() != nullptr);
    if (t->mCompactor) b.push_back(gCompactor->mPerGroupReset);
    if (planted) {
        for (uint32_t w : {uint32_t(t->mWidth), uint32_t(t->mHeight), t->mLotMinX, t->mLotMinY, t->mLotMaxX, t->mLotMaxY,
                           t->mVertexMinX, t->mVertexMinY, t->mVertexMaxX, t->mVertexMaxY, t->mPaintWidth,
                           t->mPaintHeight, t->mPaintTextureWidth, t->mPaintTextureHeight})
            b.push_back(w);
    }
    for (const auto &subsets : t->mLayerSubsets) {
        b.push_back(uint32_t(subsets.size()));
        for (const nTSSG::TerrainGene &gene : subsets) b.push_back(uint32_t(gene.mWeight));
    }
    b.push_back(uint32_t(t->mPaints.size())), b.push_back(uint32_t(t->mPaintTextures.size()));
    b.push_back(uint32_t(t->mPaintNames.size()));
    b.push_back(uint32_t(t->mCanvasMaterialName.Strlen())), b.push_back(uint32_t(t->mCutoutCanvasMaterialName.Strlen()));
}

Blob RunSide(difftest::Context &ctx, uint32_t seed, bool original)
{
    gOurs = !original;
    gSide = original ? vtpair::Side::Original : vtpair::Side::Ours;
    gBadTables = 0;
    gDestroying = false;
    BuildSide(seed);
    std::mt19937 rng(seed * 7 + 3);
    Blob b;
    Terrain *const t = original ? ctx.Original<Terrain *(__cdecl *)()>(0x295800)() : Terrain::Create();
    gTerrain = t;
    b.push_back(t != nullptr);
    svcfx::AddRange(t, Terrain::kSize, kTerrainTag);
    CheckTables(t); // the construct side
    void *const face0 = t;
    void *const face4 = reinterpret_cast<uint8_t *>(t) + 4;
    uint32_t refs = Slot<uint32_t>(face0, 1);
    b.push_back(refs);
    bool planted = false, live = false; // live: initialised and loaded since the last Init
    DumpTerrain(b, t, planted);

    auto send = [&](uint32_t type, uint32_t d1, cIGZUnknown *data) {
        auto *message = new cRZMessage2Standard;
        message->AddRef();
        message->SetType(type);
        message->SetData1(d1);
        if (data) message->SetIGZUnknown(data);
        const bool r = Slot<bool>(face4, 3, static_cast<void *>(message));
        message->Release();
        return uint32_t(uint8_t(r));
    };
    auto sendData = [&](uint32_t type, nTSWorld::cWorldDBMessageData *data) {
        data->AddRef();
        const uint32_t r = send(type, 0, data);
        b.push_back(data->Release());
        return r;
    };
    auto vertex = [&](bool x) { return uint32_t(rng() % uint32_t((x ? t->mWidth : t->mHeight) + 3)); };

    const unsigned ops = 20 + rng() % 40;
    for (unsigned op = 0; op < ops; ++op) {
        const uint32_t pick = rng() % 30;
        b.push_back(0xaa000000 | pick);
        uint32_t r = 0;
        switch (pick) {
        case 0:
        case 1: // Init (sometimes again)
            if (t->mInitialized && rng() % 4) break;
            Count(&Counts::inits);
            r = Slot<bool>(face0, 3);
            live = false;
            break;
        case 2: // Shutdown
            r = (Slot<void>(face0, 4), 0);
            live = false;
            break;
        case 3:
        case 4: // Load (stood in)
            if (!t->mInitialized || t->mLoaded) break;
            Slot<void>(face0, 5, int32_t(2 + rng() % 5), int32_t(2 + rng() % 5));
            planted = live = true;
            break;
        case 5: // Unload (stood in)
            if (!t->mLoaded) break;
            Slot<void>(face0, 6);
            break;
        case 6: // RebuildAll, or a height pass
            if (!live) break;
            Count(&Counts::rebuilds);
            Slot<void>(face0, 8 + rng() % 3);
            break;
        case 7: { // a tile's triangles cleared
            if (!live) break;
            const nTSWorld::WorldTile tile{int32_t(vertex(true)), int32_t(vertex(false)), int32_t(rng() % 2),
                                           int8_t(rng() % 16), {}};
            Slot<void>(face0, 15, &tile);
            break;
        }
        case 8: // a vertex's height
            if (!live) break;
            Slot<void>(face0, 17, vertex(true), vertex(false), float(int32_t(rng() % 40) - 10) / 4.0f);
            break;
        case 9: // a water vertex's height
            if (!live) break;
            Slot<void>(face0, 18, vertex(true), vertex(false), float(int32_t(rng() % 40) - 10) / 4.0f);
            break;
        case 10: // collision
            if (!t->mInitialized) break;
            Slot<void>(face0, 19, bool(rng() % 2));
            break;
        case 11: // the size
            if (!planted) break;
            r = uint32_t(Slot<int32_t>(face0, 20)) ^ uint32_t(Slot<int32_t>(face0, 21)) << 8;
            break;
        case 12: { // a vertex's normal (inside the grid)
            if (!live) break;
            Count(&Counts::normals);
            const uint32_t x = rng() % uint32_t(t->mWidth + 1), y = rng() % uint32_t(t->mHeight + 1);
            nGZCompGeom::Vec3 n{9, 9, 9};
            auto fn = reinterpret_cast<nGZCompGeom::Vec3 *(__thiscall *)(void *, nGZCompGeom::Vec3 *, uint32_t, uint32_t)>(
                (*static_cast<void ***>(face0))[22]);
            const nGZCompGeom::Vec3 *const out = fn(face0, &n, x, y);
            b.push_back(out == &n), b.push_back(Bits(n.x)), b.push_back(Bits(n.y)), b.push_back(Bits(n.z));
            break;
        }
        case 13: // a water height
            if (!live) break;
            r = Bits(Slot<float>(face0, 23, vertex(true), vertex(false)));
            break;
        case 14: { // a layer shown or hidden
            const int32_t layer = int32_t(rng() % 3);
            const bool show = rng() % 2 != 0;
            if (t->mGround && t->mLayerShapes[layer] && t->mLayerShown[layer] != show) Count(&Counts::shapesMoved);
            Slot<void>(face0, 24, layer, show);
            break;
        }
        case 15: // the overlay shown or hidden
            Slot<void>(face0, 25, bool(rng() % 2));
            break;
        case 16: { // QueryInterface on a face
            static const uint32_t kIids[] = {1, nTSSG::cITerrain::kIid, Terrain::kMessageTargetIid, kEffectMapIid, 0x1234};
            const uint32_t iid = kIids[rng() % 5];
            void *const face = rng() % 2 ? face4 : face0;
            if (rng() % 8 == 0) {
                r = Slot<bool>(face, 0, iid, static_cast<void **>(nullptr));
                break;
            }
            void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            r = Slot<bool>(face, 0, iid, &out);
            uint32_t which = 0xee;
            if (out == nullptr) which = 0;
            else if (out == reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e))) which = 0x5e;
            else if (out == face0) which = 1;
            else if (out == face4) which = 2;
            else if (t->mGeometry && out == static_cast<cITSEffectMap *>(t->mGeometry.Get())) which = 3;
            b.push_back(evQuery), b.push_back(which);
            if (which == 3) Count(&Counts::effectMaps);
            if (r && which != 0x5e && which != 0) b.push_back(Slot<uint32_t>(out, 2));
            break;
        }
        case 17: // AddRef / Release on a face
            if (refs > 1 && rng() % 2) refs = r = Slot<uint32_t>(rng() % 2 ? face4 : face0, 2);
            else refs = r = Slot<uint32_t>(rng() % 2 ? face4 : face0, 1);
            break;
        case 18: // Update, the marks, the lot subsets (stood in)
            {
            static const unsigned kSlots[] = {7, 11, 12};
            Slot<void>(face0, kSlots[rng() % 3]);
        }
            break;
        case 19: { // the redraws (stood in)
            const int32_t tiles[4] = {int32_t(rng() % 4), 1, 2, 3}, paint[4] = {4, 5, int32_t(rng() % 9), 7};
            if (rng() % 2) Slot<void>(face0, 13, tiles, rng() % 2 ? paint : nullptr);
            else Slot<void>(face0, 14, reinterpret_cast<const nTSSG::TerrainTileRect *>(tiles));
            break;
        }
        case 20: { // a tile's triangles updated (stood in)
            const nTSWorld::WorldTile tile{int32_t(rng() % 4), int32_t(rng() % 4), 0, int8_t(rng() % 16), {}};
            Slot<void>(face0, 16, &tile);
            break;
        }
        case 21:
        case 22: { // a terrain or water elevation
            if (!live) break;
            Count(&Counts::elevations);
            const int32_t x = int32_t(vertex(true)), y = int32_t(vertex(false));
            const float h = float(int32_t(rng() % 40) - 10) / 4.0f;
            if (rng() % 2) r = sendData(kMsgTerrainElevation, new nTSWorld::cTerrainElevationChange(x, y, h));
            else r = sendData(kMsgWaterElevation, new nTSWorld::cWaterElevationChange(x, y, h));
            break;
        }
        case 23:
        case 24:
        case 25: { // a cutout added or removed
            Count(&Counts::cutouts);
            static const uint32_t kIds[] = {1, 2, 3, 4, 9, 0x10002, 0xffff};
            const uint32_t id = kIds[rng() % 7];
            const int16_t sid = int16_t(id);
            if (sid >= 1 && sid <= 4) {
                const unsigned i = unsigned(sid - 1);
                if (lotfx::GameObject(i).attributes[0x3b] == 0x9c) Count(&Counts::optional);
                if (gForwards[i] && !gTracked[i]) Count(&Counts::emptyCutouts);
            }
            r = send(rng() % 2 ? kMsgCutoutAdded : kMsgCutoutRemoved, id, nullptr);
            break;
        }
        case 26: // a curved pool added or removed
            if (!live) break;
            r = send(rng() % 2 ? kMsgPoolAdded : kMsgPoolRemoved, rng() % 9, nullptr);
            break;
        case 27: // a message it does not take
            r = send(0x12345678, rng() % 3, nullptr);
            break;
        case 28: // null
            r = Slot<bool>(face4, 3, static_cast<void *>(nullptr));
            break;
        default: // a message that is not standard
            r = Slot<bool>(face4, 3, static_cast<void *>(&F(kOther)));
            break;
        }
        b.push_back(r);
        DumpTerrain(b, t, planted);
    }
    if (rng() % 3 == 0) Slot<void>(face0, 4); // Shutdown before the last Release (else the destructor's)
    if (t->mInitialized && t->mLoaded) Count(&Counts::loadedDestroys);
    while (refs > 1) refs = Slot<uint32_t>(face0, 2);
    {
        svcfx::gEv.reserve(svcfx::gEv.size() + 4096); // the log's own growth is not a free of the code under test
        gDestroying = true;
        difftest::FreeRecorder freed;
        b.push_back(Slot<uint32_t>(face0, 2)); // the last count: the deleting destructor
        freed.Stop();
        gDestroying = false;
        const bool gone = freed.Freed(t);
        b.push_back(gone);
        if (gOurs && gone) ++gCounts->freed;
        size_t sizes[256];
        const size_t n = freed.SortedSizes(sizes, 256);
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    }
    gTerrain = nullptr;
    if (gBadTables) ctx.Fail(original ? "the original's vtable words" : "our vtable words (construct or destroy side)");
    lotfx::DumpObjects(b);
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(Terrain_Lifecycle, 0x295800)
{
    // Also reached: the constructor 0x294670, the destructors 0x294940 / 0x294c00, QueryInterface 0x296220 (+4 thunk
    // 0x296290), Init 0x295b30, Shutdown 0x297ed0, RebuildAll 0x2962a0, UpdateGeometryHeights 0x2962c0,
    // UpdateWaterHeights 0x2964c0, ClearTileTriangles 0x295aa0, SetVertexHeight 0x297460, SetWaterVertexHeight
    // 0x297a90, SetCollisionEnabled 0x297190, GetVertexNormal 0x298090, GetWaterHeight 0x296e20, ShowLayer 0x297150,
    // ShowOverlay 0x2957c0 and DoMessage 0x295300 (db/status/cTerrain.jsonl).
    lotfx::Scope scope;
    ObjectSlots objectSlots;
    shape::StandIn tunables{0x298050u, &Terrain::LoadTunables, &StandTunables};
    shape::StandIn random{0x1b8bc8u, &cRZRandom::Construct, &StandRandom};
    shape::CodePatch randomAt{shape::CodeOf(&cRZRandom::ConstructAt), shape::CodeOf(&StandRandomAt)};
    shape::StandIn setHeight{0x3b5080u, &Geometry::SetVertexHeight, &StandSetHeight};
    shape::StandIn collision{0x3b53d0u, &Geometry::SetCollisionEnabled, &StandCollision};
    shape::StandIn mark{0x3b35e0u, &Geometry::MarkTriangle, &StandMark};
    shape::StandIn clearSubsets{0x3b4da0u, &Geometry::ClearTriangleSubsets, &StandClearSubsets};
    shape::StandIn waterSetHeight{0x3b9140u, &Water::SetVertexHeight, &StandWaterSetHeight};
    shape::StandIn removeTriangle{0x3b6510u, &Water::RemoveTriangle, &StandRemoveTriangle};
    shape::StandIn grow{0x3b7110u, &Water::GrowDirtyRect, &StandGrow};
    shape::StandIn waterHeight{0x3b8e10u, &Water::GetVertexHeight, &StandWaterHeight};
    shape::CodePatch load{0x295eb0u, shape::CodeOf(&StandLoad)};
    shape::CodePatch loadOurs{OurBody(&Terrain::Load), shape::CodeOf(&StandLoad)};
    shape::CodePatch unload{0x2980d0u, shape::CodeOf(&StandUnload)};
    shape::CodePatch unloadOurs{OurBody(&Terrain::Unload), shape::CodeOf(&StandUnload)};
    shape::CodePatch update{0x295d60u, shape::CodeOf(&StandForward<0x5d60>)};
    shape::CodePatch updateOurs{OurBody(&Terrain::Update), shape::CodeOf(&StandForward<0x5d60>)};
    shape::CodePatch marks{0x296330u, shape::CodeOf(&StandForward<0x6330>)};
    shape::CodePatch marksOurs{OurBody(&Terrain::RebuildTriangleMarks), shape::CodeOf(&StandForward<0x6330>)};
    shape::CodePatch subsets{0x296520u, shape::CodeOf(&StandForward<0x6520>)};
    shape::CodePatch subsetsOurs{OurBody(&Terrain::AssignLotSubsets), shape::CodeOf(&StandForward<0x6520>)};
    shape::CodePatch redraw{0x298390u, shape::CodeOf(&StandRedraw)};
    shape::CodePatch redrawOurs{OurBody(&Terrain::RedrawRegion), shape::CodeOf(&StandRedraw)};
    shape::CodePatch invalidate{0x2982c0u, shape::CodeOf(&StandInvalidate)};
    shape::CodePatch invalidateOurs{OurBody(&Terrain::InvalidateRegion), shape::CodeOf(&StandInvalidate)};
    shape::CodePatch tileTriangles{0x297cf0u, shape::CodeOf(&StandTileTriangles)};
    shape::CodePatch tileTrianglesOurs{OurBody(&Terrain::UpdateTileTriangles), shape::CodeOf(&StandTileTriangles)};
    Counts counts;
    gCounts = &counts;
    constexpr uint32_t kSeeds = 1500;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char label[64];
        std::snprintf(label, sizeof label, "seed %u original", seed);
        ctx.Mark(label);
        const Blob a = RunSide(ctx, seed, true);
        std::snprintf(label, sizeof label, "seed %u ours", seed);
        ctx.Mark(label);
        const Blob b = RunSide(ctx, seed, false);
        if (!svcfx::Same(ctx, a, b, "terrain", seed)) break;
    }
    std::printf("terrain: inits %u loads %u rebuilds %u heights %u grown %u water-heights %u triangles %u normals %u "
                "water-reads %u collisions %u shapes-moved %u effect-maps %u cutouts %u optional %u hosts %u "
                "empty-cutouts %u pools %u elevations %u destroy-checks %u loaded-destroys %u freed %u\n",
                counts.inits, counts.loads, counts.rebuilds, counts.heights, counts.grown, counts.waterHeights,
                counts.triangles, counts.normals, counts.waterReads, counts.collisions, counts.shapesMoved,
                counts.effectMaps, counts.cutouts, counts.optional, counts.hosts, counts.emptyCutouts, counts.pools,
                counts.elevations, counts.destroyChecks, counts.loadedDestroys, counts.freed);
    if (counts.loads < 500 || counts.heights < 2000 || counts.grown < 100 || counts.waterHeights < 2000 ||
        counts.triangles < 50 || counts.normals < 200 || counts.waterReads < 60 || counts.collisions < 200 ||
        counts.shapesMoved < 100 || counts.effectMaps < 100 || counts.cutouts < 2000 || counts.optional < 300 ||
        counts.hosts < 300 || counts.emptyCutouts < 50 || counts.pools < 100 || counts.elevations < 200 ||
        counts.destroyChecks < 100 || counts.freed < kSeeds)
        ctx.Fail("coverage");
}
