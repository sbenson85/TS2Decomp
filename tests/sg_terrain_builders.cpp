// nTSSG::cTerrain Part 2 (lane 261211s, WL-Tb): the builders and helpers against the original, through the lotfx
// fixture (tests/lotfx.h).
//
// Terrain_Builders: per seed, a terrain from the original factory 0x295800 and one from ours, then the same random
// operations through their vtables: Init, Shutdown, Load (at random sizes; again while loaded: the Unload first),
// Unload, Update (the geometry data's cliff and subset flags and the water's dirty and subset flags set first),
// RebuildTriangleMarks, AssignLotSubsets, RedrawRegion, InvalidateRegion, UpdateTileTriangles, ShowLayer / ShowOverlay
// and AddRef / Release (a Release drops only a reference the test took: the strategies' references are theirs, and an
// Unload drops them); the final Release frees it (the paints' strategies, which hold the terrain, dropped first by an
// Unload). After each operation: the count, the flags, which fake each reference is, the planted sizes, every subset
// gene (its name, base, weight and flag), the paints' strategies (count, layer, dirty rectangle, clear flag, terrain),
// the texture ids, the alpha map and canvas names, the geometry data's triangle flags and change flags, the water's
// flags. Logged: every call on the fakes (the world, its terrain, partitions and curved pools, the catalogue and its
// paints, the material manager and definitions, the ground node, the shapes, the geometry nodes, the overlay managers
// and nodes, the scene manager, the texture manager and the procedural texture, the game objects and their tracker's
// hosts) and the stand-ins. 500 seeds, frees compared. Lots are now and then past 8 tiles a side, and the world's
// vertices per tile reach 8 (the material scales then need all six digits).
// Reached: Load 0x295eb0, Unload 0x2980d0, Update 0x295d60, RebuildTriangleMarks 0x296330, AssignLotSubsets 0x296520,
// RedrawRegion 0x298390, InvalidateRegion 0x2982c0, UpdateTileTriangles 0x297cf0 and their helpers BuildScene
// 0x294e90, TearDownScene 0x296ce0, BuildPaintMaterials 0x296920, BuildCanvasMaterials 0x296640, ApplyRenderGroups
// 0x2971a0, ApplyOverlayGroups 0x297330, AssignTileBaseSubsets 0x2970f0, AssignTileBaseSubset 0x296e60,
// UpdateTilePaintSubsets 0x297910, AssignTilePaintSubsets 0x2974c0, GetPaintLayerName 0x295ea0, RedrawPaintLayer
// 0x298200, BuildPaintTexture 0x294c90, TileHasCutout 0x295870; the strategy's constructor 0x2948a0, GrowDirty
// 0x297a30, Update 0x2984b0 and deleting destructor 0x294c30 (db/status/cTerrain.jsonl).
//
// Stood in on both sides:
//  - LoadTunables 0x298050 and cRZRandom's constructors, as in sg_terrain;
//  - the geometry data's Setup 0x3b3850 (the size and a triangle flag grid with random marks planted), UpdateCliffs
//    0x3b40c0, ClearSubsetsChanged 0x3b3cf0, MarkTriangle 0x3b35e0, UnmarkTriangle 0x3b5580, SetBaseSubsetByName
//    0x3b5030 and SetLayerSubsetsByNames 0x3b53e0; the water builder's Setup 0x3b6c50, Update 0x3b7850,
//    SetTriangleSubset 0x3b9060 and ClearSubsetsChanged 0x3b7190 (ours, verified on their own): logged, the flags they
//    own kept;
//  - the terrain geometry node: the original's constructor 0x3b97f0 (its block freed, a fake returned) and our
//    cTerrainGeometryNode::Create, which wraps the same construction: kind and data logged;
//  - SetFlagInTree 0xaeac50, the overlay node's constructor 0x3ae470, the overlay geometry's SetHelper 0x3afe20 and
//    BuildMasks 0x3b1a40 (as in sg_floor), NodeTransformChanged 0xa39690, and the tile's object 0x7e3690.
//
// Narrowing (docs/verification.md): what the game keeps true and neither side checks.
//  - The slots run initialised and loaded (they use the world, its terrain, the geometry data and the water builder
//    unchecked); Load runs initialised (as in sg_terrain). Init runs again only while unloaded: it replaces the
//    geometry data unconditionally (no Shutdown first, on both sides), and the game
//    initialises a terrain once per load cycle.
//  - The original's canvas prefixes "ter_canvas_" / "ter_canvas_cutout" are global strings its static initialisers
//    build (never run in the mapped image): built here as the game's start leaves them.
//  - Update's cliff and base passes run with both overlay nodes (0x295d87 calls GetNode on both unchecked); a system
//    without an overlay manager is drawn with neither flag set.
//  - The scene manager is there (0x2950fa, 0x296d2f), the catalogue's paints are there (0x2969a6), the procedural
//    texture the director makes is there (0x294de7) and hands out its procedural face (0x29828a), the world's
//    partitions and curved pools are there (0x296f3f, 0x296f82, 0x29758c, 0x297ad0).
//  - A forwarding object's tracker has a first host (0x295959 reads it unchecked) and no host chain loops.
#include "lotfx.h"

#include "free_recorder.h"
#include "rz/cRZRandom.h"
#include "sg/SGTreeCode.h"
#include "sg/SGUtilities.h"
#include "sg/cCompactorBuilder.h"
#include "sg/cGeometryNode.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cOverlayNode.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTSSGSystem.h"
#include "sg/cTerrain.h"
#include "sg/cTerrainGeometryNode.h"
#include "sg/cTerrainOverlayGeometry.h"
#include "sg/cTerrainPaintAlphaTextureUpdateStrategy.h"
#include "sg/cTextureManager.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cTSCatalog.h"
#include "vt_pairs.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

namespace {

using lotfx::F;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;
using Terrain = nTSSG::cTerrain;
using Geometry = nTSSG::cTerrainGeometryData;
using Water = nTSSG::cWaterGeometryBuilder;
using Strategy = nTSSG::cTerrainPaintAlphaTextureUpdateStrategy;
using nTSWorld::WorldTile;

constexpr uint32_t kTerrainTable = 0xdb2cc0, kTargetTable = 0xdb2d30; // registered by sg_terrain.cpp

// lotfx's fakes (its world helpers are not wired here, so their indices serve as this test's own).
enum : unsigned {
    kWorld = lotfx::kSettings, kWorldTerrain = lotfx::kTerrain, kCurved = lotfx::kCurved,
    kPartitions = lotfx::kPartitions, kTracker = lotfx::kLighting, kHostA = lotfx::kFirstFree, kHostB, kHostC,
};
static_assert(uint32_t(kHostC) < uint32_t(svcfx::kFakes), "fits");
constexpr unsigned kHosts[] = {kHostA, kHostB, kHostC};

// The test's own fakes.
enum : unsigned {
    kGround, kShape0, kShape1, kShape2, kOverlayShape, kLayerNode0, kLayerNode1, kWaterNode, kOverlayNode0,
    kOverlayNode1, kGraphNode0, kGraphNode1, kOverlayMgr0, kOverlayMgr1, kMaterials, kDefinition, kTexMgr, kProcedural,
    kFakeCount,
};
Obj gF[kFakeCount];
Obj &X(unsigned i) { return gF[i]; }
constexpr uint32_t kFakeTag = 0x75000000, kTerrainTag = 0x74000000;
constexpr uint32_t evText = 0x70, evStand = 0x73, evPaint = 0x78, evDump = 0x79;
constexpr uint32_t kTrackerIid = 0x5a6216f6;

std::mt19937 gRng; // the fakes' answers within a side (reseeded per side)
bool gSetUp;       // the geometry data set up (its flags written; the original constructor leaves some unset)

struct Counts {
    unsigned loads = 0, reloads = 0, unloads = 0, updates = 0, cliffs = 0, waterUpdates = 0, marks = 0, lotSubsets = 0,
             redraws = 0, invalidates = 0, tileUpdates = 0, textures = 0, hiddenPaints = 0, overlayNodes = 0,
             objects = 0, hostChecks = 0,
             destroyChecks = 0, freed = 0;
} *gCounts; // ours only
bool gOurs;
void Count(unsigned Counts::*field)
{
    if (gOurs) ++(gCounts->*field);
}

Terrain *gTerrain;  // the side's terrain
vtpair::Side gSide; // the side running
bool gDestroying;   // inside the final Release
unsigned gBadTables;
nGZSceneGraph::cCompactorBuilder *gCompactor; // the last compactor handed out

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

template <class T> T *Out(uint32_t a) { return reinterpret_cast<T *>(uintptr_t(a)); }
template <class M> unsigned SlotNo(M member)
{
    uint32_t offset = 0;
    if (!shape::VcallThunkOffset(shape::MemberCodeWord(member), &offset)) std::abort();
    return offset / 4;
}
void LogText(const char *text)
{
    Ev(evText);
    if (!text) return Ev(0xffffffff);
    const size_t n = std::strlen(text);
    Ev(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, text + i, n - i < 4 ? n - i : 4);
        Ev(w);
    }
}
void PushText(Blob &b, const char *text)
{
    const size_t n = std::strlen(text);
    b.push_back(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, text + i, n - i < 4 ? n - i : 4);
        b.push_back(w);
    }
}
void LogWords(const void *p, size_t words)
{
    uint32_t w[8];
    std::memcpy(w, p, words * 4);
    for (size_t i = 0; i < words; ++i) Ev(w[i]);
}
void LogTile(const WorldTile *tile)
{
    Ev(uint32_t(tile->x)), Ev(uint32_t(tile->y)), Ev(uint32_t(tile->level)), Ev(uint8_t(tile->segments));
}
template <class C> void LogCoord(uint32_t rva, const void *self, const C *c)
{
    Ev(evStand), Ev(rva), Ev(Which(self)), Ev(c->x), Ev(c->y), Ev(c->k);
}

// ---- the world's answers (drawn per side, the same on both) ----

struct World {
    uint32_t width, height, verticesPerTile, layers, paints, base;
    bool overlay[2];
} gWorld;
const char *const kLayerNames[] = {"lottexture-grass", "lottexture-sand_beach", "LOTTEXTURE-rock_Cliff", "terrain_dirt",
                                   "lottexture", "lottexture-cliffside"};
const char *const kBaseNames[] = {"desert", "grass_base", ""};
const char *const kPaintNames[] = {"grass01", "lottexture-sand_beach", "flowers", "LotTextureRock"};
constexpr uint32_t kRooms[] = {0, 1, 2, 0x7fff, 0x8000, 0xffff};

// A catalogue terrain paint: a real cITSProductTerrainPaint (its cIGZUnknown a virtual base, as the original's).
struct FakePaint final : public cITSProductTerrainPaint {
    uint32_t index = 0;
    int32_t refs = 0;
    uint8_t flags = 0;
    bool QueryInterface(uint32_t iid, void **out) override
    {
        Ev(evPaint), Ev(0), Ev(index), Ev(iid);
        if (out) *out = nullptr;
        return false;
    }
    uint32_t AddRef() override { return Ev(evPaint), Ev(1), Ev(index), uint32_t(++refs); }
    uint32_t Release() override { return Ev(evPaint), Ev(2), Ev(index), uint32_t(--refs); }
    void UnidentifiedPaintSlot0() override { std::abort(); }
    void UnidentifiedPaintSlot1() override { std::abort(); }
    void UnidentifiedPaintSlot2() override { std::abort(); }
    void UnidentifiedPaintSlot3() override { std::abort(); }
    const char *GetName() override { return Ev(evPaint), Ev(4), Ev(index), kPaintNames[index]; }
    void UnidentifiedPaintSlot5() override { std::abort(); }
    void UnidentifiedPaintSlot6() override { std::abort(); }
    bool TestFlags(uint8_t mask) override
    {
        Ev(evPaint), Ev(7), Ev(index), Ev(mask);
        if (mask & flags) Count(&Counts::hiddenPaints);
        return (flags & mask) != 0;
    }
};
FakePaint gPaints[4];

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

// The geometry data's: the size and the triangle flags (some triangles marked) planted.
void __fastcall StandSetup(Geometry *self, void *, cIGZUnknown *terrain, uint32_t width, uint32_t height)
{
    Ev(evStand), Ev(0x3850), Ev(Which(self)), Ev(svcfx::Norm(P(terrain))), Ev(width), Ev(height);
    self->mWidth = width;
    self->mHeight = height;
    self->mTriangleFlags.assign(size_t(width) * height * 4, 0);
    for (uint8_t &changed : self->mSubsetsChanged) changed = 0; // as the real Setup's Clear 0x3b4e70
    self->mCliffsDirty = 0;
    gSetUp = true;
    for (uint8_t &flags : self->mTriangleFlags)
        if (gRng() % 4 == 0) flags = Geometry::kMarked;
}
void __fastcall StandCliffs(Geometry *self, void *)
{
    Ev(evStand), Ev(0x40c0), Ev(Which(self));
    self->mCliffsDirty = 0;
    Count(&Counts::cliffs);
}
void __fastcall StandClearChanged(Geometry *self, void *, int32_t kind)
{
    Ev(evStand), Ev(0x3cf0), Ev(Which(self)), Ev(uint32_t(kind));
    self->mSubsetsChanged[kind] = 0;
}
void __fastcall StandMark(Geometry *self, void *, const Geometry::TriangleCoord *c)
{
    LogCoord(0x35e0, self, c);
    self->mTriangleFlags[self->TriangleNumber(*c)] |= Geometry::kMarked;
}
void __fastcall StandUnmark(Geometry *self, void *, const Geometry::TriangleCoord *c)
{
    LogCoord(0x5580, self, c);
    self->mTriangleFlags[self->TriangleNumber(*c)] &= uint8_t(~Geometry::kMarked);
}
void __fastcall StandBaseSubset(Geometry *self, void *, const Geometry::TriangleCoord *c, const char *name)
{
    LogCoord(0x5030, self, c);
    LogText(name);
}
void __fastcall StandLayerSubsets(Geometry *self, void *, const Geometry::TriangleCoord *c,
                                  const std::vector<cRZString> *names)
{
    LogCoord(0x53e0, self, c);
    Ev(uint32_t(names->size()));
    for (const cRZString &name : *names) LogText(name.ToChar());
}

// The water builder's.
void __fastcall StandWaterSetup(Water *self, void *, uint32_t width, uint32_t height, void *terrain)
{
    Ev(evStand), Ev(0x6c50), Ev(Which(self)), Ev(width), Ev(height), Ev(svcfx::Norm(P(terrain)));
    self->mDirty = 0, self->mSubsetsChanged = 0; // as the real Setup's Clear
}
void __fastcall StandWaterUpdate(Water *self, void *)
{
    Ev(evStand), Ev(0x7850), Ev(Which(self));
    self->mDirty = 0;
    Count(&Counts::waterUpdates);
}
void __fastcall StandWaterSubset(Water *self, void *, const Water::TriangleCoord *c, const char *name)
{
    LogCoord(0x9060, self, c);
    LogText(name);
}
void __fastcall StandWaterClear(Water *self, void *)
{
    Ev(evStand), Ev(0x7190), Ev(Which(self));
    self->mSubsetsChanged = 0;
}

// The terrain geometry nodes: the original's constructor (its block freed) and our factory, a fake per kind.
void *__fastcall StandNodeConstructor(void *self, void *, int32_t kind, void *data, int32_t flag)
{
    Ev(evStand), Ev(0x97f0), Ev(uint32_t(kind)), Ev(Which(data));
    if (flag != 1) std::abort(); // BuildScene's constant (0x294f67)
    ::operator delete(self);
    return &X(kLayerNode0 + unsigned(kind));
}
nTSSG::cTerrainGeometryNode *__cdecl StandCreateNode(int32_t kind, nTSSG::cTerrainGeometryData *data)
{
    Ev(evStand), Ev(0x97f0), Ev(uint32_t(kind)), Ev(Which(data));
    return reinterpret_cast<nTSSG::cTerrainGeometryNode *>(&X(kLayerNode0 + unsigned(kind)));
}

void __cdecl StandFlag(nGZSceneGraph::cICompositionTreeNode *node, uint32_t bit, uint32_t value)
{
    Ev(evStand), Ev(0xaeac50), Ev(svcfx::Norm(P(node))), Ev(bit), Ev(value & 0xff);
}
void __cdecl StandMoved(nGZSceneGraph::cICompositionTreeNode *node)
{
    Ev(evStand), Ev(0xa39690), Ev(svcfx::Norm(P(node)));
}
constexpr size_t kNodeFace = 0x7c; // cOverlayNode's cIOverlayNode face
unsigned gNextNode;                // the overlay node the next construction hands out (the manager's index)
nTSSG::cOverlayNode *__fastcall StandNode(void *memory, void *)
{
    Ev(evStand), Ev(0x3ae470);
    ::operator delete(memory);
    Count(&Counts::overlayNodes);
    return reinterpret_cast<nTSSG::cOverlayNode *>(reinterpret_cast<uint8_t *>(&X(kOverlayNode0 + gNextNode)) - kNodeFace);
}
nTSSG::cTerrainOverlayGeometry *gOverlayGeometry;
void __fastcall StandHelper(nTSSG::cTerrainOverlayGeometry *self, void *, nTSSG::cITerrainData *helper)
{
    gOverlayGeometry = self;
    const bool geometry = gTerrain && helper == static_cast<nTSSG::cITerrainData *>(gTerrain->mGeometry.Get());
    Ev(evStand), Ev(0x3afe20), Ev(uint32_t(geometry));
}
void __fastcall StandMasks(nTSSG::cTerrainOverlayGeometry *self, void *)
{
    Ev(evStand), Ev(0x3b1a40), Ev(uint32_t(self == gOverlayGeometry));
}
void *__cdecl StandTileObject(int32_t index, const WorldTile *tile, int32_t footprints)
{
    Ev(evStand), Ev(0x3690), Ev(uint32_t(index)), Ev(uint32_t(footprints));
    LogTile(tile);
    if (gRng() % 4 == 0) return nullptr;
    Count(&Counts::objects);
    return &lotfx::GameObject(gRng() % 4);
}

// ---- the fakes' customs ----

unsigned gShapes; // the shapes handed out since the ground node
uint32_t ClassObject(Obj *self, uint32_t *a)
{
    unsigned which;
    switch (a[0]) {
    case nGZSceneGraph::cCompactorBuilder::kClassId: {
        auto *const builder = new nGZSceneGraph::cCompactorBuilder;
        gCompactor = builder;
        Ev(a[1]);
        return builder->QueryInterface(a[1], Out<void *>(a[2]));
    }
    case 0x65245517: which = kGround, gShapes = 0; break;
    case nGZSceneGraph::cShape::kClassId: which = gShapes < 3 ? kShape0 + gShapes++ : kOverlayShape; break;
    case nGZSceneGraph::cGeometryNode::kTypeId: which = kWaterNode; break;
    case nGZSceneGraph::cMaterialDefinition::kClassId: which = kDefinition; break;
    case 0x6b81dfe9: which = kProcedural; break;
    default: return lotfx::ClassObject(self, a);
    }
    Ev(a[1]);
    ++X(which).refs;
    *Out<void *>(a[2]) = &X(which);
    return 1;
}
uint32_t Text0(Obj *, uint32_t *a) { return LogText(Out<const char>(a[0])), 0; }
uint32_t Text1(Obj *, uint32_t *a) { return LogText(Out<const char>(a[1])), 0; }
uint32_t Text01(Obj *, uint32_t *a) { return LogText(Out<const char>(a[0])), LogText(Out<const char>(a[1])), 0; }

// The water node's parts: 1 the water builder, 2 the compactor.
uint32_t Part(Obj *, uint32_t *a)
{
    const auto *const part = Out<nGZSceneGraph::cIGeometryBuilder>(a[0]);
    uint32_t which = 0xff;
    if (gTerrain && part == static_cast<nGZSceneGraph::cIGeometryBuilder *>(gTerrain->mWater.Get())) which = 1;
    else if (gCompactor && part == static_cast<nGZSceneGraph::cIGeometryBuilder *>(
                                       static_cast<nGZSceneGraph::cICompactorBuilder *>(gCompactor)))
        which = 2;
    return Ev(which), 0;
}
uint32_t SetGeometry(Obj *, uint32_t *a) { return Ev(uint32_t(Out<void>(a[0]) != nullptr)), 0; }
uint32_t OverlayManager(Obj *, uint32_t *a)
{
    const unsigned index = a[0] & 1;
    gNextNode = index;
    return gWorld.overlay[index] ? P(&X(kOverlayMgr0 + index)) : 0;
}
uint32_t RemoveNode(Obj *, uint32_t *a)
{
    Ev(a[1]);
    if (gDestroying && gTerrain) {
        CheckTables(gTerrain); // the destroy side: the destructor's Shutdown, Unload, TearDownScene
        Count(&Counts::destroyChecks);
    }
    return 0;
}
// The procedural texture's own face handed out.
uint32_t SelfQuery(Obj *self, uint32_t *a)
{
    Ev(a[0]);
    ++self->refs;
    *Out<void *>(a[1]) = self;
    return 1;
}
uint32_t CreateClosest(Obj *, uint32_t *a)
{
    const auto *const strategy = Out<Strategy>(a[0]);
    Ev(strategy->mLayer), Ev(strategy->mTerrain.Get() == gTerrain), Ev(strategy->mRefs);
    Count(&Counts::textures);
    return 1;
}
uint32_t gNextId; // the texture manager's next id
uint32_t AddTexture(Obj *, uint32_t *a) { return LogText(Out<const char>(a[1])), gNextId++; }
uint32_t GetTexture(Obj *, uint32_t *) { return gRng() % 5 ? P(&X(kProcedural)) : 0; }

uint32_t FloorVisible(Obj *, uint32_t *a)
{
    LogTile(Out<const WorldTile>(a[0]));
    Ev(a[1]);
    return gRng() % 3 == 0;
}
uint32_t CountObjects(Obj *, uint32_t *a) { return LogTile(Out<const WorldTile>(a[0])), gRng() % 3; }
uint32_t LayerName(Obj *, uint32_t *a)
{
    Ev(a[0] & 0xff); // a uint8_t: the upper bits are not the argument's
    Out<cIGZString>(a[1])->FromChar(kLayerNames[(a[0] & 0xff) % std::size(kLayerNames)]);
    return 0;
}
uint32_t BaseName(Obj *, uint32_t *a) { return Out<cIGZString>(a[0])->FromChar(kBaseNames[gWorld.base]), 0; }
uint32_t Normalize(Obj *, uint32_t *a) { return LogWords(Out<const void>(a[0]), 4), 0; }
uint32_t TileLayers(Obj *, uint32_t *a)
{
    LogWords(Out<const void>(a[0]), 2);
    auto &layers = *Out<nTSWorld::TerrainList<uint8_t>>(a[1]);
    Ev(uint32_t(layers.size()));
    layers.clear();
    const unsigned n = gRng() % 4;
    for (unsigned i = 0; i < n; ++i) layers.push_back(uint8_t(gRng() % 6));
    return 0;
}
uint32_t PaintAt(Obj *, uint32_t *a) { return P(static_cast<cITSProductTerrainPaint *>(&gPaints[a[0] & 3])); }
uint32_t Room(Obj *, uint32_t *a)
{
    LogWords(Out<const void>(a[0]), 3);
    Ev(a[2] & 0xff);
    return kRooms[gRng() % std::size(kRooms)];
}
uint32_t FindPool(Obj *, uint32_t *) { return gRng() % 5 == 0; }

uint32_t gHostObject[svcfx::kFakes]; // a host fake's main object
uint32_t MainObject(Obj *self, uint32_t *) { return gHostObject[self - svcfx::gObjs]; }

// The game objects: whether each forwards its primitives (slot 104), has a tracker, and its flags (slot 25).
bool gForwards[lotfx::kObjects], gTracked[lotfx::kObjects];
uint32_t gFlags[lotfx::kObjects];
uint32_t __fastcall ObjectQuery(lotfx::Object *self, void *, uint32_t iid, void **out)
{
    Ev(lotfx::evObjectQuery), Ev(self->index), Ev(iid);
    if (iid == kTrackerIid && gTracked[self->index]) return lotfx::HandOut(P(out), F(kTracker));
    *out = nullptr;
    return 0;
}
uint8_t __fastcall ObjectFlags(lotfx::Object *self, void *, uint32_t mask)
{
    Ev(0x19), Ev(self->index), Ev(mask);
    if (mask == 0x10000) Count(&Counts::hostChecks);
    return (gFlags[self->index] & mask) != 0;
}
uint32_t __fastcall ObjectForwards(lotfx::Object *self, void *)
{
    Ev(0x68), Ev(self->index);
    return gForwards[self->index];
}
struct ObjectSlots {
    void **table = lotfx::detail::ObjectTable();
    void *saved[3] = {table[0], table[25], table[104]};
    ObjectSlots()
    {
        table[0] = reinterpret_cast<void *>(&ObjectQuery);
        table[25] = reinterpret_cast<void *>(&ObjectFlags);
        table[104] = reinterpret_cast<void *>(&ObjectForwards);
    }
    ~ObjectSlots() { table[0] = saved[0], table[25] = saved[1], table[104] = saved[2]; }
};

// ---- one side ----

void Wire()
{
    for (unsigned i = 0; i < kFakeCount; ++i) {
        X(i).Reset(0x300 + i);
        svcfx::AddRange(&X(i), sizeof(Obj), kFakeTag | i << 16);
    }
    using Ref = nGZSceneGraph::cIShapeRefNode;
    using Shape = nGZSceneGraph::cIShape;
    using Overlay = nTSSG::cIOverlayNode;
    using Definition = nGZSceneGraph::cIMaterialDefinition;
    X(kGround).Set(SlotNo(&Ref::AddShape), "p");
    X(kGround).Set(SlotNo(&Ref::RemoveShape), "p"); // ShowLayer / ShowOverlay hiding a shape
    X(kGround).Set(SlotNo(&Ref::SetShapeFlags), "d");
    X(kGround).Set(SlotNo(&Ref::RemoveLayerBits), "d");
    X(kGround).Set(SlotNo(&Ref::AddLayer), "x", 0, &Text0);
    for (unsigned i = kShape0; i <= kOverlayShape; ++i) {
        X(i).Set(SlotNo(&Shape::AddPart), "pd");
        X(i).Set(SlotNo(&Shape::BindMaterial), "xx", 0, &Text01);
        X(i).Set(SlotNo(&Shape::SetSubsetWord), "dx", 0, &Text1);
        X(i).Set(SlotNo(&Shape::ClearRenderGroupMask), "dx", 0, &Text1);
        X(i).Set(SlotNo(&Shape::AddRenderGroup), "xx", 0, &Text01);
    }
    for (unsigned i = kLayerNode0; i <= kWaterNode; ++i) X(i).Set(34, 0); // Rebuild
    X(kWaterNode).Set(32, "x", 0, &Part);                                  // AddPart
    X(kWaterNode).Set(33, 0);                                              // ClearParts
    for (unsigned i = 0; i < 2; ++i) {
        X(kOverlayNode0 + i).Set(SlotNo(&Overlay::Init), 0, 1);
        X(kOverlayNode0 + i).Set(SlotNo(&Overlay::Shutdown), 0, 1);
        X(kOverlayNode0 + i).Set(SlotNo(&Overlay::UnidentifiedSlot7), "d");
        X(kOverlayNode0 + i).Set(SlotNo(&Overlay::SetGeometry), "x", 0, &SetGeometry);
        X(kOverlayNode0 + i).Set(SlotNo(&Overlay::SetGenerator), "p");
        X(kOverlayNode0 + i).Set(SlotNo(&Overlay::GetNode), 0, &X(kGraphNode0 + i));
    }
    X(kMaterials).Set(SlotNo(&nGZSceneGraph::cIMaterialManager::AddMaterial), "pd", 77);
    X(kDefinition).Set(SlotNo(&Definition::SetMaterialName), "x", 0, &Text0);
    X(kDefinition).Set(SlotNo(&Definition::SetMaterialType), "x", 0, &Text0);
    X(kDefinition).Set(SlotNo(&Definition::SetProperty), "xx", 0, &Text01);
    X(kTexMgr).Set(18, "d"); // AddRefId
    X(kTexMgr).Set(19, "d"); // ReleaseId
    X(kTexMgr).Set(20, "pxd", 0, &AddTexture);
    X(kTexMgr).Set(23, "d", 0, &GetTexture);
    X(kProcedural).Set(0, "dx", 0, &SelfQuery);
    X(kProcedural).Set(10, "xdddddd", 0, &CreateClosest);
    X(kProcedural).Set(12, 0); // Redraw
}

void BuildSide(uint32_t seed)
{
    gRng.seed(seed * 2654435761u + 29);
    lotfx::Build();
    Wire();
    std::mt19937 rng(seed * 31 + 7); // the side's world, the same on both sides
    gWorld.width = 2 + rng() % 5, gWorld.height = 2 + rng() % 5;
    gWorld.verticesPerTile = 2 + rng() % 7; // up to 8: scales such as 7/64 need all six digits
    gWorld.layers = rng() % 4, gWorld.paints = rng() % 5, gWorld.base = rng() % 3;
    gWorld.overlay[0] = rng() % 4 != 0, gWorld.overlay[1] = rng() % 4 != 0;
    for (uint32_t i = 0; i < 4; ++i) {
        gPaints[i].index = i;
        gPaints[i].refs = 0;
        gPaints[i].flags = uint8_t(rng() % 5 == 0 ? 1 : rng() % 3 == 0 ? 6 : 0);
    }
    lotfx::ResetObjects(4);
    for (unsigned i = 0; i < 4; ++i) {
        lotfx::Object &o = lotfx::GameObject(i);
        o.attributes[0x3b] = uint16_t(rng() % 3 ? 0x9c : 0x9b);
        gForwards[i] = rng() % 3 == 0;
        gTracked[i] = rng() % 4 != 0;
        gFlags[i] = (rng() % 4 == 0 ? 0x20000u : 0) | (rng() % 4 == 0 ? 0x10000u : 0);
    }
    gCompactor = nullptr;
    gOverlayGeometry = nullptr;
    gShapes = 0;
    gNextNode = 0;
    gNextId = 0x100;
    gSetUp = false;

    F(lotfx::kFramework).Set(3, "ddx", 0, &ClassObject);
    lotfx::ProvideService(0x4a037ee3, kWorld);
    F(lotfx::kApp).Set(23, 0, 0u); // GetGameStateController (asked for, not used)
    F(lotfx::kStateService).Set(45, "d", 0, &OverlayManager);
    F(lotfx::kSceneManager).Set(10, "px", 0, &RemoveNode);
    F(lotfx::kCatalog).Set(48, 0, gWorld.paints);
    F(lotfx::kCatalog).Set(49, "d", 0, &PaintAt);

    using Db = nTSWorld::cIWorldDB;
    using Ground = nTSWorld::cIWorldTerrain;
    F(kWorld).Set(SlotNo(&Db::GetTerrain), 0, &F(kWorldTerrain));
    F(kWorld).Set(SlotNo(&Db::GetCurvedPools), 0, &F(kCurved));
    F(kWorld).Set(SlotNo(&Db::GetPartitions), 0, &F(kPartitions));
    F(kWorld).Set(SlotNo(&Db::GetFloorVisibility), "xx", 0, &FloorVisible);
    F(kWorld).Set(SlotNo(&Db::CountObjects), "x", 0, &CountObjects);
    F(kWorld).Set(SlotNo(&Db::GetWidth), 0, gWorld.width);
    F(kWorld).Set(SlotNo(&Db::GetHeight), 0, gWorld.height);
    F(kWorldTerrain).Set(SlotNo(&Ground::GetPaintLayerName), "xx", 0, &LayerName);
    F(kWorldTerrain).Set(SlotNo(&Ground::GetPaintLayerCount), 0, gWorld.layers);
    F(kWorldTerrain).Set(SlotNo(&Ground::GetVerticesPerTile), 0, gWorld.verticesPerTile);
    F(kWorldTerrain).Set(SlotNo(&Ground::NormalizePaint), "x", 0, &Normalize);
    F(kWorldTerrain).Set(SlotNo(&Ground::GetTileLayers), "xx", 0, &TileLayers);
    F(kWorldTerrain).Set(SlotNo(&Ground::GetBasePaintName), "x", 0, &BaseName);
    F(kPartitions).Set(SlotNo(&nTSWorld::cIPartitionManager::GetRoomAtPosition), "xdx", 0, &Room);
    F(kCurved).Set(SlotNo(&nTSWorld::cIWorldCurvedPool::FindPoolAt), "ddp", 0, &FindPool);

    // The tracker's chain of hosts: a random order of one to three, each ending (never itself next).
    unsigned order[3] = {0, 1, 2};
    std::shuffle(order, order + 3, rng);
    const unsigned chain = 1 + rng() % 3;
    F(kTracker).Set(6, 0, &F(kHosts[order[0]]));
    for (unsigned i = 0; i < 3; ++i) {
        const unsigned h = kHosts[order[i]];
        F(h).Set(7, 0, i + 1 < chain ? &F(kHosts[order[i + 1]]) : nullptr);
        gHostObject[h] = P(&lotfx::GameObject(rng() % 4));
        F(h).Set(11, 0, 0, &MainObject);
    }
}

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}
uint32_t Fake(const void *p) { return p ? svcfx::Norm(P(p)) : 0; }

void DumpTerrain(Blob &b, const Terrain *t)
{
    b.push_back(evDump);
    b.push_back(t->mRefCount);
    b.push_back(t->mInitialized | t->mGroundInScene << 1 | t->mLayerShown[0] << 2 | t->mLayerShown[1] << 3 |
                t->mLayerShown[2] << 4 | t->mOverlayShown << 5 | t->mLoaded << 6);
    b.push_back(Fake(t->mWorld.Get())), b.push_back(Fake(t->mWorldTerrain.Get())), b.push_back(Fake(t->mGround.Get()));
    for (const auto &shape : t->mLayerShapes) b.push_back(Fake(shape.Get()));
    b.push_back(Fake(t->mOverlayShape.Get()));
    for (const auto &node : t->mLayerNodes) b.push_back(Fake(node.Get()));
    for (const auto &node : t->mOverlayNodes) b.push_back(Fake(node.Get()));
    b.push_back(t->mGeometry.Get() != nullptr), b.push_back(t->mWater.Get() != nullptr);
    if (t->mLoaded) {
        for (uint32_t w : {uint32_t(t->mWidth), uint32_t(t->mHeight), t->mLotMinX, t->mLotMinY, t->mLotMaxX, t->mLotMaxY,
                           t->mVertexMinX, t->mVertexMinY, t->mVertexMaxX, t->mVertexMaxY, t->mPaintWidth,
                           t->mPaintHeight, t->mPaintTextureWidth, t->mPaintTextureHeight})
            b.push_back(w);
    }
    for (const auto &subsets : t->mLayerSubsets) {
        b.push_back(uint32_t(subsets.size()));
        for (const nTSSG::TerrainGene &gene : subsets) {
            PushText(b, gene.mName.ToChar());
            PushText(b, gene.mBase.ToChar());
            b.push_back(uint32_t(gene.mWeight)), b.push_back(gene.mFlag);
        }
    }
    b.push_back(uint32_t(t->mPaints.size()));
    for (const auto &paint : t->mPaints) {
        const Strategy *const s = paint.Get();
        b.push_back(s != nullptr);
        if (!s) continue;
        b.push_back(s->mRefs), b.push_back(s->mLayer), b.push_back(s->mTerrain.Get() == t);
        b.push_back(s->mDirty), b.push_back(s->mClear);
        if (s->mDirty)
            for (int32_t w : {s->mDirtyRect.x0, s->mDirtyRect.y0, s->mDirtyRect.x1, s->mDirtyRect.y1}) b.push_back(uint32_t(w));
    }
    b.push_back(uint32_t(t->mPaintTextures.size()));
    for (const auto &texture : t->mPaintTextures) b.push_back(texture.mId);
    b.push_back(uint32_t(t->mPaintNames.size()));
    for (const cRZString &name : t->mPaintNames) PushText(b, name.ToChar());
    PushText(b, t->mCanvasMaterialName.ToChar());
    PushText(b, t->mCutoutCanvasMaterialName.ToChar());
    if (const Geometry *const g = gSetUp ? t->mGeometry.Get() : nullptr) { // its flags are set by Setup
        b.push_back(g->mWidth), b.push_back(g->mHeight), b.push_back(g->mCliffsDirty);
        for (uint8_t changed : g->mSubsetsChanged) b.push_back(changed);
        b.push_back(uint32_t(g->mTriangleFlags.size()));
        uint32_t marks = 0, hash = 0;
        for (size_t i = 0; i < g->mTriangleFlags.size(); ++i) {
            marks += (g->mTriangleFlags[i] & Geometry::kMarked) != 0;
            hash = hash * 31 + g->mTriangleFlags[i];
        }
        b.push_back(marks), b.push_back(hash);
    }
    if (const Water *const w = gSetUp ? t->mWater.Get() : nullptr) b.push_back(w->mDirty), b.push_back(w->mSubsetsChanged);
}

Blob RunSide(difftest::Context &ctx, uint32_t seed, bool original)
{
    gOurs = !original;
    gSide = original ? vtpair::Side::Original : vtpair::Side::Ours;
    gBadTables = 0;
    gDestroying = false;
    BuildSide(seed);
    std::mt19937 rng(seed * 7 + 5);
    Blob b;
    Terrain *const t = original ? ctx.Original<Terrain *(__cdecl *)()>(0x295800)() : Terrain::Create();
    gTerrain = t;
    svcfx::AddRange(t, Terrain::kSize, kTerrainTag);
    void *const face0 = t;
    uint32_t refs = Slot<uint32_t>(face0, 1);
    b.push_back(refs);
    unsigned extraRefs = 0; // the strategies' references are theirs: Unload drops them
    DumpTerrain(b, t);
    auto rect = [&](int32_t limit) { return int32_t(rng() % uint32_t(limit + 3)) - 1; };

    const unsigned ops = 8 + rng() % 16;
    for (unsigned op = 0; op < ops; ++op) {
        const uint32_t pick = rng() % 18;
        b.push_back(0xaa000000 | pick);
        uint32_t r = 0;
        switch (pick) {
        case 0: // Init (sometimes again, while not loaded: Init replaces the geometry data)
            if (t->mLoaded || (t->mInitialized && rng() % 4)) break;
            gSetUp = false; // a new geometry data
            r = Slot<bool>(face0, 3);
            break;
        case 1: // Shutdown
            if (rng() % 3) break;
            Slot<void>(face0, 4);
            gSetUp = false;
            break;
        case 2:
        case 3: { // Load (again while loaded: the Unload first)
            if (!t->mInitialized || (t->mLoaded && rng() % 3)) break;
            Count(t->mLoaded ? &Counts::reloads : &Counts::loads);
            // Now and then a lot past 8 tiles a side: the paint subsets' names carry the tile's x >> 3 and y >> 3.
            const bool wide = rng() % 4 == 0;
            const int32_t width = wide ? int32_t(8 + rng() % 9) : int32_t(2 + rng() % 5);
            const int32_t height = wide ? int32_t(8 + rng() % 9) : int32_t(2 + rng() % 5);
            Slot<void>(face0, 5, width, height);
            break;
        }
        case 4: // Unload
            if (rng() % 2) break;
            if (t->mLoaded) Count(&Counts::unloads);
            Slot<void>(face0, 6);
            break;
        case 5:
        case 6: { // Update, the flags set first
            if (t->mLoaded) {
                Geometry *const g = t->mGeometry.Get();
                Water *const w = t->mWater.Get();
                const bool overlays = t->mOverlayNodes[0] && t->mOverlayNodes[1];
                g->mCliffsDirty = uint8_t(overlays && rng() % 3 == 0);
                g->mSubsetsChanged[Geometry::kBaseKind] = uint8_t(overlays && rng() % 2);
                g->mSubsetsChanged[Geometry::kLayerKind] = uint8_t(rng() % 2);
                w->mDirty = uint8_t(rng() % 3 == 0);
                w->mSubsetsChanged = uint8_t(rng() % 2);
                Count(&Counts::updates);
            }
            Slot<void>(face0, 7);
            break;
        }
        case 7:
        case 8: // the marks made again
            if (!t->mLoaded) break;
            Count(&Counts::marks);
            Slot<void>(face0, 11);
            break;
        case 9: // the lot's water subsets
            if (!t->mLoaded) break;
            Count(&Counts::lotSubsets);
            Slot<void>(face0, 12);
            break;
        case 10:
        case 11: { // a region redrawn
            if (!t->mLoaded) break;
            Count(&Counts::redraws);
            const nTSSG::TerrainTileRect tiles{rect(t->mWidth), rect(t->mHeight), rect(t->mWidth), rect(t->mHeight)};
            const int32_t pw = int32_t(t->mPaintWidth), ph = int32_t(t->mPaintHeight);
            const nTSWorld::TerrainRect paint{rect(pw), rect(ph), rect(pw), rect(ph)};
            Slot<void>(face0, 13, &tiles, &paint);
            break;
        }
        case 12: { // a region invalidated
            if (!t->mLoaded) break;
            Count(&Counts::invalidates);
            const nTSSG::TerrainTileRect tiles{rect(t->mWidth), rect(t->mHeight), rect(t->mWidth), rect(t->mHeight)};
            Slot<void>(face0, 14, &tiles);
            break;
        }
        case 13:
        case 14: { // a tile's triangles updated
            if (!t->mLoaded) break;
            Count(&Counts::tileUpdates);
            const WorldTile tile{rect(t->mWidth), rect(t->mHeight), int32_t(rng() % 2), int8_t(rng() % 16), {}};
            Slot<void>(face0, 16, &tile);
            break;
        }
        case 15: // a layer or the overlay shown or hidden (what BuildScene adds to the ground)
            if (rng() % 4 == 0) Slot<void>(face0, 25, bool(rng() % 2));
            else Slot<void>(face0, 24, int32_t(rng() % nTSSG::cTerrain::kLayerCount), bool(rng() % 2));
            break;
        default: // AddRef / Release
            if (extraRefs && rng() % 2) --extraRefs, r = Slot<uint32_t>(face0, 2); // only a reference this test took
            else ++extraRefs, r = Slot<uint32_t>(face0, 1);
            break;
        }
        b.push_back(r);
        DumpTerrain(b, t);
    }
    // The paints' strategies hold the terrain: dropped first (else the last Release would not be the last).
    const bool painted = std::any_of(t->mPaints.begin(), t->mPaints.end(), [](const auto &p) { return p.Get(); });
    if (painted) Slot<void>(face0, 6);
    if (rng() % 3 == 0) Slot<void>(face0, 4); // Shutdown before the last Release (else the destructor's)
    refs = t->mRefCount;
    while (refs > 1) refs = Slot<uint32_t>(face0, 2);
    for (unsigned i = 0; i < kFakeCount; ++i) b.push_back(uint32_t(X(i).refs));
    for (const FakePaint &paint : gPaints) b.push_back(uint32_t(paint.refs));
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
    for (unsigned i = 0; i < kFakeCount; ++i) b.push_back(uint32_t(X(i).refs));
    if (gBadTables) ctx.Fail(original ? "the original's vtable words" : "our vtable words (destroy side)");
    lotfx::DumpObjects(b);
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(Terrain_Builders, 0x295eb0)
{
    // Also reached: the WL-Tb slots and helpers listed at the top (db/status/cTerrain.jsonl).
    lotfx::Scope scope;
    scope.globals.Set(worldsvc::kWorldDbCell, &F(kWorld));
    scope.globals.Set(0x10f8fcc, &X(kMaterials)); // GetCachedQueriedObject: the material manager
    scope.globals.Set(0x10f8f94, &X(kTexMgr));    // TextureManager()
    // The original's canvas prefixes are global cRZStrings (their std::strings at 0xffa3e0 and 0x10d8ddc) built by the
    // static initialisers 0x138950 and 0x1388f0 (slots 139, 140, src/app/StaticInitRZStrings.cpp), which the mapped
    // image never ran: built here (an MSVC std::string: the buffer or pointer, the size +0x10, the capacity +0x14).
    static const char kCutoutPrefix[] = "ter_canvas_cutout";
    uint32_t prefix[6] = {0, 0, 0, 0, 11, 15};
    std::memcpy(prefix, "ter_canvas_", 12);
    for (uint32_t i = 0; i < 6; ++i) scope.globals.SetWord(0xffa3e0 + 4 * i, prefix[i]);
    const uint32_t cutout[6] = {P(kCutoutPrefix), 0, 0, 0, 17, 31};
    for (uint32_t i = 0; i < 6; ++i) scope.globals.SetWord(0x10d8ddc + 4 * i, cutout[i]);
    ObjectSlots objectSlots;
    shape::StandIn tunables{0x298050u, &Terrain::LoadTunables, &StandTunables};
    shape::StandIn random{0x1b8bc8u, &cRZRandom::Construct, &StandRandom};
    shape::CodePatch randomAt{shape::CodeOf(&cRZRandom::ConstructAt), shape::CodeOf(&StandRandomAt)};
    shape::StandIn setup{0x3b3850u, &Geometry::Setup, &StandSetup};
    shape::StandIn cliffs{0x3b40c0u, &Geometry::UpdateCliffs, &StandCliffs};
    shape::StandIn clearChanged{0x3b3cf0u, &Geometry::ClearSubsetsChanged, &StandClearChanged};
    shape::StandIn mark{0x3b35e0u, &Geometry::MarkTriangle, &StandMark};
    shape::StandIn unmark{0x3b5580u, &Geometry::UnmarkTriangle, &StandUnmark};
    shape::StandIn baseSubset{0x3b5030u, &Geometry::SetBaseSubsetByName, &StandBaseSubset};
    shape::StandIn layerSubsets{0x3b53e0u, &Geometry::SetLayerSubsetsByNames, &StandLayerSubsets};
    shape::StandIn waterSetup{0x3b6c50u, &Water::Setup, &StandWaterSetup};
    shape::StandIn waterUpdate{0x3b7850u, &Water::Update, &StandWaterUpdate};
    shape::StandIn waterSubset{0x3b9060u, &Water::SetTriangleSubset, &StandWaterSubset};
    shape::StandIn waterClear{0x3b7190u, &Water::ClearSubsetsChanged, &StandWaterClear};
    shape::CodePatch nodeConstructor{0x3b97f0u, shape::CodeOf(&StandNodeConstructor)};
    shape::CodePatch nodeCreate{shape::CodeOf(&nTSSG::cTerrainGeometryNode::Create), shape::CodeOf(&StandCreateNode)};
    shape::StandIn flag{0xaeac50u, &nGZSceneGraph::SetFlagInTree, &StandFlag};
    shape::StandIn moved{0xa39690u, &nGZSceneGraph::NodeTransformChanged, &StandMoved};
    shape::StandIn node{0x3ae470u, &nTSSG::cOverlayNodeAdapters::Construct, &StandNode};
    shape::StandIn helper{0x3afe20u, &nTSSG::cTerrainOverlayGeometry::SetHelper, &StandHelper};
    shape::StandIn masks{0x3b1a40u, &nTSSG::cTerrainOverlayGeometry::BuildMasks, &StandMasks};
    shape::StandIn tileObject{0x7e3690u, &worldobjects::TileObject, &StandTileObject};
    Counts counts;
    gCounts = &counts;
    constexpr uint32_t kSeeds = 500;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char text[64];
        std::snprintf(text, sizeof text, "seed %u original", seed);
        ctx.Mark(text);
        const Blob a = RunSide(ctx, seed, true);
        std::snprintf(text, sizeof text, "seed %u ours", seed);
        ctx.Mark(text);
        const Blob b = RunSide(ctx, seed, false);
        if (!svcfx::Same(ctx, a, b, "terrain builders", seed)) break;
    }
    std::printf("terrain builders: loads %u reloads %u unloads %u updates %u cliffs %u water-updates %u marks %u "
                "lot-subsets %u redraws %u invalidates %u tile-updates %u textures %u hidden-paints %u overlay-nodes %u "
                "objects %u host-checks %u destroy-checks %u freed %u\n",
                counts.loads, counts.reloads, counts.unloads, counts.updates, counts.cliffs, counts.waterUpdates,
                counts.marks, counts.lotSubsets, counts.redraws, counts.invalidates, counts.tileUpdates,
                counts.textures, counts.hiddenPaints, counts.overlayNodes, counts.objects, counts.hostChecks,
                counts.destroyChecks, counts.freed);
    const unsigned least[] = {counts.loads, counts.reloads, counts.unloads, counts.updates, counts.cliffs,
                              counts.waterUpdates, counts.marks, counts.lotSubsets, counts.redraws, counts.invalidates,
                              counts.tileUpdates, counts.textures, counts.hiddenPaints, counts.objects,
                              counts.hostChecks, counts.destroyChecks};
    if (counts.freed < kSeeds || *std::min_element(std::begin(least), std::end(least)) < 20) ctx.Fail("coverage");
}
