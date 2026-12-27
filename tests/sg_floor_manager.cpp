// nTSSG::cFloorManager (lane 261209b, WL-FL2b) against the original, through the lotfx fixture (tests/lotfx.h) and
// our world database (lotfx::World, planted per side with the same random floor patterns, rotations, visibility,
// pool bytes and elevations).
//
// Floor_Manager: per seed, a manager from the original factory 0x30ef90 and one from ours, then the same random
// operations through their vtables (both faces): every cIFloorManager slot, QueryInterface and AddRef / Release on
// both faces, and DoMessage with every message it reads (pattern, ceiling pattern, elevation, visibility, support,
// wall added / removed, room, room above, pool added / removed, include ceilings, the three settings), one it does not,
// null and a message that is not standard; the final Release frees it. After each operation: the floors (which fake,
// its count), the rebuild sets, the pattern and rotation maps, the dirty tiles, the flags, the water offset, the
// count and the message ids. Logged: every call on the floors (fakes of ours deriving cIFloor, from the COM director's
// class 0xbaa2b693), the scene manager and its viewer, the settings, the catalog, the toolbar, the terrain's triangles,
// the partitions' room tiles, the curved pools, the object table and the stand-ins. 2000 seeds, the frees compared.
// Also reached: the constructor 0x30db70, the destructors 0x30dea0 / 0x30df70, QueryInterface 0x30f8c0, the +4 face's
// thunks, and the helpers: FloorManagerPatternMaterial 0x30ef50, AddFloorsToFrames 0x30df90, RemoveFloorsFromFrames
// 0x310260, IsCameraAboveLevel 0x30e050, AddFloorLevel 0x30e2e0, RemoveFloorLevel 0x310330, RebuildLevel 0x30f200,
// QueueTileRebuild 0x30f530, QueueCornerRebuild 0x30f550, RefreshNeighbours 0x30f920, FlushRebuildCells 0x30fa60,
// RefreshRoom 0x30ffe0, SetEmptyTile 0x3101a0, ApplyTile 0x310920, UpdateTile 0x310a00, IsEmptyPool 0x310e20,
// UpdateCeilings 0x310f60 and FlushDirtyTiles 0x3110d0.
// Stood in on both sides: StructureNear 0x7e1a00, DividesRoomKind1 0x7ef660, WithLevelAboveGround 0x7ddd60 (ours,
// tested on their own); 0x7e0920 and the reflection setting 0x3adf40 (not ours) are patched for both.
//
// Narrowing (docs/verification.md): what the game keeps true and neither side checks.
//  - Load runs with no floors, and the scene's frames are at most the floors (AddFloorsToFrames 0x30df90 indexes the
//    floors by frame unchecked).
//  - SetLevels runs loaded (with no floors it pops an empty deque, 0x310330), after the world's levels moved one end.
//  - RebuildAll, MarkTilesChanged and the elevation message run loaded with the world's levels (GetFloor unchecked in
//    0x30f200's corners, 0x30f570 and 0x30e470); every tile, corner and pool tile is inside the lot (the pool's
//    neighbourhood too).
//  - Shutdown runs unloaded, or loaded as the last operation; RefreshAll runs loaded, and RefreshTile runs loaded or
//    off the ground: UpdateTile 0x310a00 reaches the terrain on the ground unchecked, and Shutdown (0x310cb0) drops it.
//  - The floor grid setting carries a value whenever it carries data 2 (0x30e470 reads it unchecked).
//  - The property manager, the property set and the toolbar are present (used unchecked).
//  - The world's getters are not logged: which of them each side calls, how often and in what order is not compared
//    (the original asks some it does not use: GetMaxLevel in GetFloor 0x30eeb0, the bounds in FlushRebuildCells
//    0x30fa60, the pattern name twice in the pool case of 0x30e470, a dead stricmp in RebuildLevel 0x30f200).
//  - The levels shrink only after an Update has drained the queued tiles (ORIGINAL-BUG in SetLevels 0x3106c0: queued
//    tiles of a removed level reach a null floor in the next Update: ApplyTile 0x310920, SetEmptyTile 0x3101a0).
//  - MarkTilesChanged's entries (0x30f570): only x, y, level and mask are compared; the pad bytes after the mask
//    come out differently from run to run in the original.
#include "lotfx.h"

#include "free_recorder.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "rz/cRZMessage2Standard.h"
#include "sg/cFloor.h"
#include "sg/cFloorColorGrid.h"    // DiffusionTile
#include "sg/cFloorGeometryNode.h" // FloorTileMask
#include "sg/cFloorManager.h"
#include "sg/cWorldCurvedPoolQueries.h"
#include "vt_pairs.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldMessageData.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cRoomManager.h" // QuadrantList

#include <cstdio>
#include <cstring>
#include <random>

extern "C" const uint8_t ts2_cFloorManager_vftable;
extern "C" const uint8_t ts2_cFloorManager_target_vftable;
#pragma comment(linker, "/alternatename:_ts2_cFloorManager_vftable=??_7cFloorManager@nTSSG@@6BcIFloorManager@1@@")
#pragma comment(linker, "/alternatename:_ts2_cFloorManager_target_vftable=??_7cFloorManager@nTSSG@@6BcIGZMessageTarget2@@@")

namespace {

const vtpair::Entry kPairs[] = {
    {"cFloorManager", 0xdb7b94, [] { return static_cast<const void *>(&ts2_cFloorManager_vftable); }},
    {"cFloorManager (message target)", 0xdb7bf8,
     [] { return static_cast<const void *>(&ts2_cFloorManager_target_vftable); }},
};
REGISTER_VT_PAIRS(kPairs);

using lotfx::F;
using nTSWorld::WorldTile;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;
using Manager = nTSSG::cFloorManager;

enum : unsigned { kTiles = lotfx::kFirstFree, kToolbar, kPattern, kOther };
static_assert(uint32_t(kOther) < uint32_t(svcfx::kFakes), "fits");
constexpr uint32_t kManagerTag = 0x6d000000;
constexpr uint32_t kFloorTag = 0x6c000000; // floor i: kFloorTag | i << 16
constexpr uint32_t kToolbarCell = 0x10cc28c;
constexpr uint32_t evText = 0x70, evWords = 0x71, evStep = 0x72, evStand = 0x73, evFloor = 0x74, evView = 0x75;

// The messages (the class's own constants are private to its file).
constexpr uint32_t kMsgRoomChanged = 0x2b4d18fb, kMsgRoomAboveChanged = 0xac2a4f4e, kMsgFloorPattern = 0x2b4cf327,
                   kMsgFloorElevation = 0xab4cf0b5, kMsgFloorVisibility = 0x2b4cf334, kMsgCeilingPattern = 0xd4c00c9b,
                   kMsgSupportChangedA = 0x6c7063af, kMsgSupportChangedB = 0x2c706877, kMsgWallAdded = 0x0b4cf313,
                   kMsgWallRemoved = 0x2b4cf319, kMsgPoolAdded = 0xec910cbc, kMsgPoolRemoved = 0xec910cc2,
                   kMsgIncludeCeilings = 0xe0, kSettingFloorGrid = 0x4c02f3fc, kSettingReflection = 0xec324b29,
                   kSettingIncludeCeilings = 0x8aeafa7a;

std::mt19937 gRng; // the fakes' answers within a side (reseeded per side)

struct Counts {
    unsigned loads = 0, added = 0, removed = 0, tiles = 0, emptied = 0, empties = 0, corners = 0, marks = 0,
             triangles = 0, cleared = 0, hidden = 0, reflections = 0, offsets = 0, pools = 0, walls = 0, supports = 0,
             rooms = 0, freed = 0, unloadedTiles = 0, loadedShutdowns = 0, grownTwo = 0;
} *gCounts; // ours only
bool gOurs;
void Count(unsigned Counts::*field)
{
    if (gOurs) ++(gCounts->*field);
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
void BlobText(Blob &b, const char *text)
{
    if (!text) return b.push_back(0xffffffff);
    const size_t n = std::strlen(text);
    b.push_back(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, text + i, n - i < 4 ? n - i : 4);
        b.push_back(w);
    }
}
uint32_t Bits(float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}
void LogTile(const WorldTile *t)
{
    Ev(evWords);
    Ev(uint32_t(t->x)), Ev(uint32_t(t->y)), Ev(uint32_t(t->level)), Ev(uint8_t(t->segments));
}
template <class T> T *At(uint32_t a) { return reinterpret_cast<T *>(uintptr_t(a)); }
uint32_t Refuse(uint32_t out) { return *At<void *>(out) = nullptr, 0; }

// ---- the floors: ours, so every call is seen with its arguments ----

class FakeFloor final : public nTSSG::cIFloor {
public:
    uint32_t index = 0;
    uint32_t refs = 0;
    int32_t width = 0, height = 0, level = 0;
    uint32_t node = 0; // GetNode's answer points here

    void Call(uint32_t slot) const { Ev(evFloor), Ev(index), Ev(slot); }


    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override { return --refs; }
    void Init(int32_t w, int32_t h, int32_t l) override
    {
        Call(3), Ev(uint32_t(w)), Ev(uint32_t(h)), Ev(uint32_t(l));
        width = w, height = h, level = l;
    }
    void Shutdown() override { Call(4); }
    void SetTileSide(bool floorSide, const char *material, const WorldTile *tile, uint16_t rotation, bool pool) override
    {
        Call(5), Ev(floorSide), LogText(material), LogTile(tile), Ev(rotation), Ev(pool);
    }
    void SetTile(const char *floorMaterial, const char *ceilingMaterial, uint16_t floorRotation, uint16_t ceilingRotation,
                 const WorldTile *tile, bool pool) override
    {
        Call(6), LogText(floorMaterial), LogText(ceilingMaterial), Ev(floorRotation), Ev(ceilingRotation), LogTile(tile),
            Ev(pool);
        Count(&Counts::tiles);
        if (floorMaterial && !std::strcmp(floorMaterial, "tileshaderempty")) Count(&Counts::empties);
    }
    void SetFloor(const char *material, const WorldTile *tile, uint16_t rotation, bool pool) override
    {
        Call(7), LogText(material), LogTile(tile), Ev(rotation), Ev(pool);
    }
    void SetCeiling(const char *material, const WorldTile *tile, uint16_t rotation, bool pool) override
    {
        Call(8), LogText(material), LogTile(tile), Ev(rotation), Ev(pool);
    }
    void RemoveTile(const WorldTile *tile) override
    {
        Call(9), LogTile(tile);
        Count(&Counts::emptied);
    }
    void SetCornerHeight(int32_t x, int32_t y, float h) override
    {
        Call(10), Ev(uint32_t(x)), Ev(uint32_t(y)), Ev(Bits(h));
        Count(&Counts::corners);
    }
    void SetThickness(bool thick, bool deferred) override { Call(11), Ev(thick), Ev(deferred); }
    void ShowCeiling(bool show) override { Call(12), Ev(show); }
    void ShowWaterCanvas(bool show) override { Call(13), Ev(show); }
    void SetWaterCanvasMaterial(const char *name) override { Call(14), LogText(name); }
    void SetWaterCanvasScale(float scale) override { Call(15), Ev(Bits(scale)); }
    void SetWaterCanvasOffset(float x, float y) override
    {
        Call(16), Ev(Bits(x)), Ev(Bits(y));
        Count(&Counts::offsets);
    }
    void Update() override { Call(17); }
    void ShowReflection(bool show) override
    {
        Call(18), Ev(show);
        Count(&Counts::reflections);
    }
    void MarkTilesChanged(const std::vector<nTSSG::FloorTileMask> *tiles) override
    {
        Call(19), Ev(uint32_t(tiles->size()));
        // The pad bytes after the mask are not reliably set by the original (they differ run to run), so only the
        // fields are logged.
        for (const nTSSG::FloorTileMask &t : *tiles) Ev(uint32_t(t.x)), Ev(uint32_t(t.y)), Ev(uint32_t(t.level)), Ev(t.mask);
        Count(&Counts::marks);
    }
    int32_t GetLevel() override { return Call(20), level; }
    nGZSceneGraph::cICompositionTreeNode *GetNode() override
    {
        Call(21);
        return reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(&node);
    }
    int32_t GetWidth() override { return Call(22), width; }
    int32_t GetHeight() override { return Call(23), height; }
    nGZSceneGraph::cICompositionTreeNode *GetReflectionCamera() override { std::abort(); }
    cITSOverlayManager *GetOverlayManager() override { std::abort(); }
};

constexpr unsigned kFloorPool = 64;
FakeFloor gFloors[kFloorPool];
unsigned gNextFloor;

uint32_t ClassObject(Obj *self, uint32_t *a)
{
    if (a[0] != nTSSG::cFloor::kClassId) return lotfx::ClassObject(self, a);
    if (gNextFloor == kFloorPool) std::abort(); // a test bug: more floors than the pool
    FakeFloor &floor = gFloors[gNextFloor++];
    Ev(a[1]);
    floor.AddRef();
    *At<void *>(a[2]) = static_cast<nTSSG::cIFloor *>(&floor);
    return 1;
}

// ---- the other fakes' customs ----

const char *const kNames[] = {"wood", "tile_b", "carpet_long_name_past_any_small_buffer", "xmissing", ""};
const char *const kMaterials[] = {"mat_wood", "mat_tile", "mat_carpet", "mat_other"};
const char *gFound; // the last pattern the catalog found
uint32_t FindPattern(Obj *, uint32_t *a)
{
    const char *const name = At<char>(a[1]);
    LogText(name);
    if (!name || name[0] == 'x' || gRng() % 16 == 0) return 0;
    gFound = name;
    return P(&F(kPattern));
}
uint32_t MaterialName(Obj *, uint32_t *)
{
    for (unsigned i = 0; i < 3; ++i)
        if (!std::strcmp(gFound, kNames[i])) return P(kMaterials[i]);
    return P(kMaterials[3]);
}

uint32_t TerrainTile(Obj *, uint32_t *a)
{
    LogTile(At<WorldTile>(a[0]));
    return 0;
}

const char *KeyText(uint32_t key) { return At<GZServiceString>(key)->c_str(); }
void LogAny(uint32_t value)
{
    Ev(value != 0);
    if (value) Ev(At<gz::AnyBoolean>(value)->mValue);
}
uint32_t SetProperty(Obj *, uint32_t *a) { return LogText(KeyText(a[0])), LogAny(a[1]), 1; }
uint32_t AddNotification(Obj *, uint32_t *a) { return LogText(KeyText(a[2])), LogAny(a[3]), 1; }
uint32_t RemoveNotification(Obj *, uint32_t *a) { return LogText(KeyText(a[2])), 1; }
uint32_t GetPropertyValue(Obj *, uint32_t *a)
{
    LogText(KeyText(a[0]));
    At<gz::AnyBoolean>(a[1])->mValue = uint8_t(gRng() % 3 == 0 ? 0 : 1);
    return 1;
}

uint32_t LowByte(Obj *, uint32_t *a) { return Ev(a[0] & 0xff), 0; }
uint32_t FrameFlag(Obj *, uint32_t *a) { return Ev(a[0]), gRng() % 2; }
uint32_t SetFrameFlag(Obj *, uint32_t *a) { return Ev(a[0]), Ev(a[1] & 0xff), 0; }
uint32_t SetBoundFlag(Obj *, uint32_t *a) { return Ev(a[0]), Ev(a[1] & 0xff), Ev(a[2]), 0; }

int32_t gMinLevel, gMaxLevel; // the world's levels
uint32_t RoomTiles(Obj *, uint32_t *a)
{
    Ev(a[0] & 0xffff), Ev(a[2]);
    auto *const out = At<nTSWorld::QuadrantList>(a[1]);
    Ev(uint32_t(out->size()));
    for (unsigned n = gRng() % 5; n > 0; --n) {
        worldmath::TileQuadrant q{};
        q.x = int32_t(gRng() % 4);
        q.y = int32_t(gRng() % 4);
        q.level = gMinLevel + int32_t(gRng() % uint32_t(gMaxLevel - gMinLevel + 1));
        q.quadrant = uint8_t(gRng() % 3 ? 1u << (gRng() % 4) : 0xf);
        out->push_back(q);
    }
    return 0;
}

nTSSG::CurvedPoolRecord gPool;
uint32_t GetPool(Obj *, uint32_t *a)
{
    Ev(a[0]);
    if (gRng() % 5 == 0) return 0;
    gPool.mId = int32_t(a[0]);
    gPool.mTile[0] = 1 + int32_t(gRng() % 2);
    gPool.mTile[1] = 1 + int32_t(gRng() % 2);
    gPool.mTile[2] = 0;
    gPool.mDirection = 2 * (gRng() % 4);
    return P(&gPool);
}

// The viewer the scene manager hands out (GetView is slot 140, past svcfx's fakes).
uint32_t __fastcall GetView(void *, void *, float *out, uint32_t index)
{
    Ev(evView), Ev(index);
    for (int i = 0; i < 7; ++i) out[i] = float(int32_t(gRng() % 64) - 16) / 4.0f;
    return P(out);
}
void __fastcall ViewerUnexpected(void *, void *) { std::abort(); }
struct Viewer {
    void **vt;
} gViewer;
void *gViewerTable[141];

// ---- the stand-ins ----

bool __cdecl StandStructureNear(const WorldTile *tile, uint32_t object)
{
    Ev(evStand), Ev(0x1a00), LogTile(tile), Ev(svcfx::Norm(object));
    return gRng() % 2 != 0;
}
uint8_t __cdecl StandDividesRoom(const uint32_t *id)
{
    Ev(evStand), Ev(0xf660), Ev(*id);
    return uint8_t(gRng() % 4 != 0);
}
int32_t *__cdecl StandAboveGround(int32_t *out, const float *in)
{
    Ev(evStand), Ev(0xdd60), Ev(Bits(in[0])), Ev(Bits(in[1])), Ev(Bits(in[2]));
    out[0] = int32_t(gRng() % 4);
    out[1] = int32_t(gRng() % 4);
    out[2] = gMinLevel + int32_t(gRng() % 4);
    return out;
}
uint8_t __cdecl StandKeepGround(const worldmath::TileQuadrant *q)
{
    Ev(evStand), Ev(0x0920), Ev(uint32_t(q->x)), Ev(uint32_t(q->y)), Ev(uint32_t(q->level)), Ev(q->quadrant);
    return uint8_t(gRng() % 3 == 0);
}
void __cdecl StandReflection(bool shown) { Ev(evStand), Ev(0xdf40), Ev(shown); }

// ---- one side ----

void SetFrames(std::mt19937 &rng, unsigned floors)
{
    // At most the floors (AddFloorsToFrames' narrowing); sometimes none.
    lotfx::SetFirstFrame(gMinLevel);
    const int32_t span = floors ? int32_t(rng() % (floors + 1)) - 1 : -1 - int32_t(rng() % 2);
    F(lotfx::kSceneManager).Set(20, 0, uint32_t(gMinLevel + span));
}

void BuildSide(uint32_t seed, lotfx::World &world, std::mt19937 &rng)
{
    gRng.seed(seed * 2654435761u + 17);
    gNextFloor = 0;
    gFound = kNames[0];
    lotfx::Build();
    lotfx::World::Wire();
    for (unsigned i = 0; i < kFloorPool; ++i) {
        FakeFloor &floor = gFloors[i];
        floor.index = i, floor.refs = 0, floor.width = floor.height = floor.level = 0;
        svcfx::AddRange(&floor, sizeof floor, kFloorTag | i << 16);
    }
    gMinLevel = rng() % 4 ? 0 : -1;
    gMaxLevel = gMinLevel + 1 + int32_t(rng() % 2);
    lotfx::Lot lot;
    lot.minLevel = gMinLevel;
    lot.maxLevel = gMaxLevel;
    if (!world.Plant(lot)) std::abort();
    nTSWorld::cIWorldDB *const db = world.Face();
    for (int32_t level = gMinLevel; level <= gMaxLevel; ++level)
        for (int32_t x = 0; x < 4; ++x)
            for (int32_t y = 0; y < 4; ++y)
                for (int8_t q = 1; q <= 8; q = int8_t(q << 1)) {
                    const WorldTile tile{x, y, level, q, {}};
                    if (rng() % 3) {
                        const nTSWorld::WorldName name{kNames[rng() % 5]};
                        db->SetFloorPattern(&name, &tile);
                    }
                    if (rng() % 3) {
                        const nTSWorld::WorldName name{kNames[rng() % 5]};
                        db->SetFloorPatternB(&name, &tile);
                    }
                    const uint16_t rotation = uint16_t(rng() % 4), rotationB = uint16_t(rng() % 4);
                    db->SetFloorRotation(&rotation, &tile);
                    db->SetFloorRotationB(&rotationB, &tile);
                    if (rng() % 5 == 0) db->SetFloorVisibility(0, &tile);
                    if (rng() % 6 == 0) db->SetByteTile(1, &tile);
                }
    for (int32_t level = gMinLevel; level <= gMaxLevel; ++level)
        for (int32_t x = 0; x <= 4; ++x)
            for (int32_t y = 0; y <= 4; ++y)
                if (rng() % 4 == 0) {
                    const WorldTile corner{x, y, level, 0, {}};
                    db->SetFloorElevation(float(rng() % 16) / 4.0f, &corner);
                }

    F(lotfx::kFramework).Set(3, "ddp", 0, &ClassObject);
    F(lotfx::kCatalog).Set(42, "dxd", 0, &FindPattern);
    F(kPattern).Set(8, 0, 0, &MaterialName);
    F(lotfx::kStateService).Set(39, 0, &F(kTiles));
    F(kTiles).Set(15, "x", 0, &TerrainTile);
    F(kTiles).Set(16, "x", 0, &TerrainTile);
    F(kToolbar).Set(26, 0, uint32_t(gMinLevel + int32_t(rng() % 3)));
    F(kToolbar).Set(55, 0, rng() % 4 == 0);
    F(lotfx::kSettings).Set(3, "xx", 0, &SetProperty);
    F(lotfx::kSettings).Set(4, "pdxx", 0, &AddNotification);
    F(lotfx::kSettings).Set(5, "pdx", 0, &RemoveNotification);
    F(lotfx::kSettings).Set(9, "xx", 0, &GetPropertyValue);
    F(lotfx::kSceneManager).Set(12, "xx", 0, &SetFrameFlag);
    F(lotfx::kSceneManager).Set(13, "xxx", 0, &SetBoundFlag);
    F(lotfx::kSceneManager).Set(14, "x", 0, &LowByte);
    F(lotfx::kSceneManager).Set(18, 0, &gViewer);
    F(lotfx::kSceneManager).Set(22, "x", 0, &FrameFlag);
    F(lotfx::kPartitions).Set(76, "xxx", 0, &RoomTiles);
    F(lotfx::kCurved).Set(10, "x", 0, &GetPool);
    F(kOther).Set(0, "dx", 0, [](Obj *, uint32_t *a) { return Refuse(a[1]); });
    lotfx::ResetObjects(3);
    *GameAddress<void *>(kToolbarCell) = &F(kToolbar);
    SetFrames(rng, 0);
}

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

void DumpManager(Blob &b, const Manager *m)
{
    b.push_back(uint32_t(m->mFloors.size()));
    for (const auto &floor : m->mFloors) {
        b.push_back(svcfx::Norm(P(floor.Get())));
        b.push_back(static_cast<const FakeFloor *>(floor.Get())->refs);
    }
    b.push_back(svcfx::Norm(P(m->mSystem.Get())));
    b.push_back(svcfx::Norm(P(m->mTerrain.Get())));
    auto cell = [&b](const worlditer::TileCoord &c) {
        b.push_back(uint32_t(c.x)), b.push_back(uint32_t(c.y)), b.push_back(uint32_t(c.level));
    };
    auto tile = [&b](const WorldTile &t) {
        b.push_back(uint32_t(t.x)), b.push_back(uint32_t(t.y)), b.push_back(uint32_t(t.level));
        b.push_back(uint8_t(t.segments));
    };
    b.push_back(uint32_t(m->mRebuildTiles.size()));
    for (const auto &c : m->mRebuildTiles) cell(c);
    b.push_back(uint32_t(m->mRebuildCorners.size()));
    for (const auto &c : m->mRebuildCorners) cell(c);
    for (const auto *names : {&m->mFloorPatterns, &m->mCeilingPatterns}) {
        b.push_back(uint32_t(names->size()));
        for (const auto &entry : *names) tile(entry.first), BlobText(b, entry.second);
    }
    for (const auto *rotations : {&m->mFloorRotations, &m->mCeilingRotations}) {
        b.push_back(uint32_t(rotations->size()));
        for (const auto &entry : *rotations) tile(entry.first), b.push_back(entry.second);
    }
    b.push_back(uint32_t(m->mDirty.size()));
    for (const auto &t : m->mDirty) tile(t);
    b.push_back(m->mLoaded), b.push_back(m->mGridShown);
    b.push_back(m->mWaterOffsetSet);
    b.push_back(uint32_t(m->mWaterOffsetLevel));
    b.push_back(m->mCeilingsAbove), b.push_back(m->mIncludeCeilings), b.push_back(m->mCeilingsPending);
    b.push_back(m->mRefCount);
    b.push_back(uint32_t(m->mMessageIds.size()));
    for (uint32_t id : m->mMessageIds) b.push_back(id);
}

Blob RunSide(difftest::Context &ctx, uint32_t seed, bool original)
{
    gOurs = !original;
    std::mt19937 rng(seed * 7 + 3);
    lotfx::World world;
    BuildSide(seed, world, rng);
    Blob b;
    Manager *m = original ? ctx.Original<Manager *(__cdecl *)()>(0x30ef90)() : Manager::Create();
    b.push_back(m != nullptr);
    svcfx::AddRange(m, Manager::kSize, kManagerTag);
    void *const face0 = m;
    void *const face4 = reinterpret_cast<uint8_t *>(m) + 4;
    b.push_back(Slot<uint32_t>(face0, 1));
    const bool extra = seed % 2 != 0;
    if (extra) b.push_back(Slot<uint32_t>(face4, 1));
    DumpManager(b, m);
    if (rng() % 8) b.push_back(uint8_t(Slot<bool>(face0, 3))); // Init
    if (rng() % 6) {                                           // Load
        Count(&Counts::loads);
        Slot<void>(face0, 5, 4, 4);
    }

    auto someTile = [&](bool whole) {
        const int8_t q = whole || rng() % 3 == 0 ? int8_t(0xf) : int8_t(1 << (rng() % 4));
        return WorldTile{int32_t(rng() % 4), int32_t(rng() % 4),
                         gMinLevel + int32_t(rng() % uint32_t(gMaxLevel - gMinLevel + 1)), q, {}};
    };
    auto send = [&](uint32_t type, uint32_t d1, cIGZUnknown *data, void *void2, bool hasVoid2) {
        auto *message = new cRZMessage2Standard;
        message->AddRef();
        message->SetType(type);
        message->SetData1(d1);
        if (hasVoid2) message->SetVoid2(void2);
        if (data) message->SetIGZUnknown(data);
        const bool r = Slot<bool>(face4, 3, static_cast<void *>(message));
        message->Release();
        return uint32_t(uint8_t(r));
    };
    // A message's data object: ours, counted once by the test, released after the message.
    auto sendData = [&](uint32_t type, nTSWorld::cWorldDBMessageData *data) {
        data->AddRef();
        const uint32_t r = send(type, 0, data, nullptr, false);
        b.push_back(data->Release());
        return r;
    };
    static const char *const kPatternNames[] = {"wood", "carpet_long_name_past_any_small_buffer", "xmissing", "", nullptr};

    for (unsigned step = 0, steps = 8 + rng() % 24; step < steps; ++step) {
        Ev(evStep);
        Ev(step);
        uint32_t r = 0;
        const bool loaded = m->mLoaded;
        const unsigned floors = unsigned(m->mFloors.size());
        if (rng() % 3 == 0) SetFrames(rng, floors);
        if (rng() % 4 == 0) F(kToolbar).Set(26, 0, uint32_t(gMinLevel - 1 + int32_t(rng() % 4)));
        if (rng() % 4 == 0) F(kToolbar).Set(55, 0, rng() % 3 == 0);
        switch (rng() % 34) {
        case 0: r = uint8_t(Slot<bool>(face0, 3)); break; // Init
        case 1:                                           // Shutdown
            if (!loaded) r = uint8_t(Slot<bool>(face0, 4));
            break;
        case 2: // Load
            if (floors) break;
            SetFrames(rng, unsigned(gMaxLevel - gMinLevel + 1));
            Count(&Counts::loads);
            Slot<void>(face0, 5, int32_t(rng() % 3 + 3), int32_t(rng() % 3 + 3));
            break;
        case 3: { // SetLevels: the world's levels moved at one end first
            if (!loaded || !floors) break;
            int32_t low = gMinLevel, high = gMaxLevel;
            const unsigned pick = rng() % 7;
            if (pick == 0 && low > -1) --low;
            else if (pick == 1 && low < high) ++low;
            else if (pick == 2 && high < 3) ++high;
            else if (pick == 3 && high > low) --high;
            else if (pick == 5 && high < 2) high += 2; // two levels at once: each added level is numbered on its own
            else if (pick == 6 && low > 0) low -= 2;
            if (!original) {
                if (low < gMinLevel || high > gMaxLevel) ++gCounts->added;
                if (low > gMinLevel || high < gMaxLevel) ++gCounts->removed;
                if (high - gMaxLevel >= 2 || gMinLevel - low >= 2) ++gCounts->grownTwo;
            }
            // ORIGINAL-BUG: SetLevels keeps queued tiles of a removed level, and the next Update applies them to
            // a null floor. The queues are drained first, as the game's per-frame Update would have.
            if (low > gMinLevel || high < gMaxLevel) Slot<void>(face0, 15);
            world.Face()->SetLevels(low, high);
            gMinLevel = low, gMaxLevel = high;
            Slot<void>(face0, 6, low, high);
            break;
        }
        case 4:
        case 5: { // SetFloorPattern / SetCeilingPattern
            const WorldTile tile = someTile(false);
            const char *const name = kPatternNames[rng() % 5];
            Slot<void>(face0, rng() % 2 ? 7 : 8, &name, &tile, uint16_t(rng() % 5));
            break;
        }
        case 6: Slot<void>(face0, 9, gMinLevel - 1 + int32_t(rng() % 5)); break; // ShowActiveLevel
        case 7: Slot<void>(face0, 10, rng() % 3 != 0, rng() % 2 != 0, float(rng() % 8) / 2.0f); break; // ShowGrid
        case 8: // RebuildAll
            if (loaded && rng() % 2) Slot<void>(face0, 11);
            break;
        case 9: // Clear
            if (rng() % 3 == 0) Slot<void>(face0, 12);
            break;
        case 10: // RefreshAll
            if (loaded && rng() % 2) Slot<void>(face0, 13);
            break;
        case 11: { // RefreshTile
            if (!loaded) {
                // Unloaded, a tile off the ground stops in ApplyTile (0x310920) before it asks for its floor.
                if (gMaxLevel < 1) break;
                const WorldTile tile{int32_t(rng() % 4), int32_t(rng() % 4), 1 + int32_t(rng() % uint32_t(gMaxLevel)),
                                     int8_t(0xf), {}};
                Count(&Counts::unloadedTiles);
                Slot<void>(face0, 14, &tile, static_cast<void *>(nullptr));
                break;
            }
            const WorldTile tile = someTile(false);
            void *const object = rng() % 3 ? nullptr : &lotfx::GameObject(rng() % 3);
            Slot<void>(face0, 14, &tile, object);
            break;
        }
        case 12:
        case 13: Slot<void>(face0, 15); break; // Update
        case 14: { // SetWaterOffset
            const nTSSG::WaterOffsetPoint point{float(rng() % 9) / 2.0f, float(rng() % 9) / 2.0f,
                                                gMinLevel - 1 + int32_t(rng() % 5)};
            Slot<void>(face0, 16, &point);
            break;
        }
        case 15: Slot<void>(face0, 17); break; // ResetWaterOffset
        case 16: { // MarkTilesChanged
            if (!loaded) break;
            std::vector<nTSSG::DiffusionTile> tiles;
            for (unsigned n = rng() % 6; n > 0; --n) {
                const WorldTile t = someTile(false);
                tiles.push_back({{uint32_t(t.x), uint32_t(t.y), uint32_t(t.level), rng()}});
            }
            Slot<void>(face0, 18, &tiles);
            break;
        }
        case 17: { // GetFloor
            nTSSG::cIFloor *const floor = Slot<nTSSG::cIFloor *>(face0, 19, gMinLevel - 1 + int32_t(rng() % 5));
            r = svcfx::Norm(P(floor));
            break;
        }
        case 18: Slot<void>(face0, 21, rng() % 2 != 0); break; // ShowCeilings
        case 19: Slot<void>(face0, 22, gMinLevel - 1 + int32_t(rng() % 5), rng() % 2 != 0); break;
        case 20: Slot<void>(face0, 23, gMinLevel - 1 + int32_t(rng() % 5), rng() % 2 != 0); break;
        case 21: { // QueryInterface on either face
            static constexpr uint32_t kIids[] = {1, Manager::kIid, Manager::kMessageTargetIid, 0x452294ab, 0};
            void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
            void *const face = rng() % 2 ? face4 : face0;
            const uint32_t iid = kIids[rng() % 5];
            const bool noOut = rng() % 8 == 0;
            r = uint8_t(Slot<bool>(face, 0, iid, noOut ? nullptr : &out));
            b.push_back(r ? svcfx::Norm(P(out)) : P(out));
            if (r) b.push_back(Slot<uint32_t>(out, 2));
            break;
        }
        case 22: { // AddRef and Release on either face
            void *const face = rng() % 2 ? face4 : face0;
            b.push_back(Slot<uint32_t>(face, 1));
            r = Slot<uint32_t>(face, 2);
            break;
        }
        case 23: r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(nullptr))); break; // DoMessage: null
        case 24: r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(&F(kOther)))); break; // not standard
        case 25: { // the settings, and a message the manager does not read
            static constexpr uint32_t kTypes[] = {kSettingFloorGrid, kSettingReflection, kSettingIncludeCeilings,
                                                  kMsgIncludeCeilings, 0x1234};
            const uint32_t type = kTypes[rng() % 5];
            gz::AnyBoolean value(uint8_t(rng() % 2));
            const bool hasVoid2 = rng() % 4 != 0;
            void *const void2 = type == kSettingFloorGrid || rng() % 3 ? &value : nullptr;
            r = send(type, rng() % 3, nullptr, void2, hasVoid2);
            break;
        }
        case 26: { // a floor or ceiling pattern painted
            if (!loaded) break;
            auto *change = new nTSWorld::cFloorPatternChange;
            change->mName = kPatternNames[rng() % 4];
            change->mTile = someTile(false);
            r = sendData(rng() % 2 ? kMsgFloorPattern : kMsgCeilingPattern, change);
            break;
        }
        case 27: { // a corner's height
            if (!loaded) break;
            auto *change = new nTSWorld::cFloorElevationChange;
            change->mHeight = float(rng() % 20) / 4.0f;
            change->mX = int32_t(rng() % 5);
            change->mY = int32_t(rng() % 5);
            change->mLevel = gMinLevel + int32_t(rng() % uint32_t(gMaxLevel - gMinLevel + 1));
            r = sendData(kMsgFloorElevation, change);
            break;
        }
        case 28: { // a tile's visibility
            if (!loaded) break;
            auto *change = new nTSWorld::cFloorVisibilityChange;
            change->mTile = someTile(false);
            if (rng() % 2) change->mTile.level = 0;
            if (change->mTile.level < gMinLevel || change->mTile.level > gMaxLevel) change->mTile.level = gMinLevel;
            r = sendData(kMsgFloorVisibility, change);
            break;
        }
        case 29: { // a tile's support
            if (!loaded) break;
            const WorldTile t = someTile(false);
            auto *change = new nTSWorld::cSupportChanged(rng() % 2 != 0, int32_t(rng() % 4), t.x, t.y, t.level,
                                                         uint8_t(t.segments), int32_t(rng() % 5) - 1);
            Count(&Counts::supports);
            r = sendData(rng() % 2 ? kMsgSupportChangedA : kMsgSupportChangedB, change);
            break;
        }
        case 30: { // a wall added or removed
            if (!loaded) break;
            worldstructure::WallSegment segment;
            const int32_t x = int32_t(rng() % 4), y = int32_t(rng() % 4);
            const bool across = rng() % 2 != 0;
            segment.from = {float(x), float(y), gMinLevel + int32_t(rng() % uint32_t(gMaxLevel - gMinLevel + 1))};
            segment.to = {float(x + (across ? 1 : 0)), float(y + (across ? 0 : 1)), segment.from.level};
            if (rng() % 2) std::swap(segment.from, segment.to);
            Count(&Counts::walls);
            if (rng() % 2) {
                auto *spec = new nTSWorld::cWallAddSpec;
                spec->mId = rng() % 7;
                spec->mNameA = "wallA";
                spec->mNameB = "wallB";
                spec->mSegment = segment;
                r = sendData(kMsgWallAdded, spec);
            } else {
                auto *spec = new nTSWorld::cWallRemoveSpec;
                spec->mId = rng() % 7;
                spec->mSegment = segment;
                r = sendData(kMsgWallRemoved, spec);
            }
            break;
        }
        case 31: // a room's tiles
            Count(&Counts::rooms);
            r = send(rng() % 2 ? kMsgRoomChanged : kMsgRoomAboveChanged, rng() % 0x20000, nullptr, nullptr, false);
            break;
        default: // a pool added or removed
            Count(&Counts::pools);
            r = send(rng() % 2 ? kMsgPoolAdded : kMsgPoolRemoved, rng() % 9, nullptr, nullptr, false);
            break;
        }
        b.push_back(r);
        DumpManager(b, m);
    }
    if (m->mLoaded && rng() % 2) { // Shutdown loaded, as the game's last step: nothing reaches the terrain after it
        Count(&Counts::loadedShutdowns);
        b.push_back(uint8_t(Slot<bool>(face0, 4)));
        DumpManager(b, m);
    }
    if (extra) b.push_back(Slot<uint32_t>(face4, 2));
    {
        svcfx::gEv.reserve(svcfx::gEv.size() + 4096); // the log's own growth is not a free of the code under test
        difftest::FreeRecorder freed;
        b.push_back(Slot<uint32_t>(face0, 2)); // the last count: the deleting destructor
        freed.Stop();
        const bool gone = freed.Freed(m);
        b.push_back(gone);
        if (!original && gone) ++gCounts->freed;
        size_t sizes[256];
        const size_t n = freed.SortedSizes(sizes, 256);
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    }
    b.push_back(gNextFloor);
    for (unsigned i = 0; i < gNextFloor; ++i) b.push_back(gFloors[i].refs);
    lotfx::DumpObjects(b);
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(Floor_Manager, 0x30ef90)
{
    // Also reached: the constructor 0x30db70, destructors 0x30dea0 / 0x30df70, QueryInterface 0x30f8c0, Init 0x30f090,
    // Shutdown 0x310cb0, Load 0x30e0f0, SetLevels 0x3106c0, SetFloorPattern 0x3104b0, SetCeilingPattern 0x3103f0,
    // ShowActiveLevel 0x310870, ShowGrid 0x310ba0, RebuildAll 0x30f4a0, Clear 0x310ef0, RefreshAll 0x30ff50, RefreshTile
    // 0x30fe40, Update 0x30f860, SetWaterOffset 0x310450, ResetWaterOffset 0x310160, MarkTilesChanged 0x30f570,
    // GetFloor 0x30eeb0, ShowCeilings 0x310510, ShowLevelCeiling 0x310630, HideLevelCeiling 0x30f000, DoMessage
    // 0x30e470 and the helpers (db/status/cFloorManager.jsonl).
    lotfx::Scope scope;
    svcfx::Globals cells;
    cells.SetWord(kToolbarCell, 0);
    for (void *&slot : gViewerTable) slot = reinterpret_cast<void *>(&ViewerUnexpected);
    gViewerTable[140] = reinterpret_cast<void *>(&GetView);
    gViewer.vt = gViewerTable;
    shape::StandIn structure{0x7e1a00u, &worldstructure::StructureNear, &StandStructureNear};
    shape::StandIn divides{0x7ef660u, &worldcatalog::DividesRoomKind1, &StandDividesRoom};
    shape::StandIn above{0x7ddd60u, &worldheights::WithLevelAboveGround, &StandAboveGround};
    shape::StandIn keep{0x7e0920u, &worldheights::IsDeckFoundationKind4Tile, shape::CodeOf(&StandKeepGround)};
    shape::StandIn reflection{0x3adf40u, &nTSSG::SetReflectionFloorsEnabled, shape::CodeOf(&StandReflection)};
    // The hooked constructor entry (0x30db70) builds our manager in the caller's memory.
    {
        lotfx::Build();
        alignas(Manager) static unsigned char memory[Manager::kSize];
        Manager *const made = nTSSG::cFloorManagerAdapters::Construct(memory, nullptr);
        if (static_cast<void *>(made) != memory || made->mRefCount != 0 || made->mLoaded || !made->mFloors.empty() ||
            made->mSystem.Get() != static_cast<void *>(&F(lotfx::kStateService)) || made->mMessageIds.size() != 13)
            ctx.Fail("construct: the manager is not built in place");
        made->~cFloorManager();
        if (nTSSG::FloorManagerClassId() != Manager::kClassId ||
            ctx.Original<uint32_t(__cdecl *)()>(0x30eff0)() != Manager::kClassId)
            ctx.Fail("class id");
    }
    Counts counts;
    gCounts = &counts;
    constexpr uint32_t kSeeds = 2000;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunSide(ctx, seed, true);
        std::snprintf(mark, sizeof mark, "seed %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunSide(ctx, seed, false);
        if (!svcfx::Same(ctx, a, b, "manager", seed)) break;
    }
    std::printf("floor manager: loads %u added %u removed %u tiles %u emptied %u empties %u corners %u marks %u "
                "offsets %u reflections %u pools %u walls %u supports %u rooms %u freed %u "
                "two-level %u unloaded-tiles %u loaded-shutdowns %u\n",
                counts.loads, counts.added, counts.removed, counts.tiles, counts.emptied, counts.empties, counts.corners,
                counts.marks, counts.offsets, counts.reflections, counts.pools, counts.walls, counts.supports,
                counts.rooms, counts.freed, counts.grownTwo, counts.unloadedTiles, counts.loadedShutdowns);
    // About half of what the 2000 seeds reach.
    if (counts.loads < 900 || counts.added < 150 || counts.removed < 150 || counts.tiles < 100000 ||
        counts.emptied < 60000 || counts.empties < 60000 || counts.corners < 25000 || counts.marks < 600 ||
        counts.offsets < 300 || counts.reflections < 100 || counts.pools < 1000 || counts.walls < 400 ||
        counts.supports < 400 || counts.rooms < 500 || counts.freed < kSeeds || counts.grownTwo < 40 ||
        counts.unloadedTiles < 100 || counts.loadedShutdowns < 390)
        ctx.Fail("coverage (above)");
}
